#include "icesense/engine.h"

#include <cstdarg>
#include <cstdio>
#include <cmath>
#include <cstring>

namespace icesense {
namespace {

float mag3(float x, float y, float z) { return std::sqrt(x * x + y * y + z * z); }

float turnsFrom(double sx, double sy, double sz, int samples) {
  if (samples <= 0) {
    return 0;
  }
  const double length = std::sqrt(sx * sx + sy * sy + sz * sz);
  return static_cast<float>(length / kFsF / 360.0);
}

void setHp(Biquad& b, int which) {
  // butter(4, 50, highpass, fs=500)
  if (which == 0) {
    b.set(4.3284664499e-01f, -8.6569328998e-01f, 4.3284664499e-01f, -1.0485995764e+00f,
          2.9614035756e-01f);
  } else {
    b.set(1.f, -2.f, 1.f, -1.3209134308e+00f, 6.3273879289e-01f);
  }
}

struct JsonBuf {
  char* dest;
  int cap;
  int used;
  bool overflow;

  void add(const char* fmt, ...) {
    if (overflow || dest == nullptr || cap <= 0) {
      overflow = true;
      return;
    }
    va_list args;
    va_start(args, fmt);
    const int room = cap - used;
    const int wrote = vsnprintf(dest + used, static_cast<size_t>(room), fmt, args);
    va_end(args);
    if (wrote < 0 || wrote >= room) {
      overflow = true;
      dest[cap - 1] = '\0';
      return;
    }
    used += wrote;
  }
};

}  // namespace

Engine::Engine() { reset(); }

void Engine::reset() {
  std::memset(&report_, 0, sizeof(report_));
  finished_ = false;
  n_ = 0;
  biasX_ = kBiasX;
  biasY_ = kBiasY;
  biasZ_ = kBiasZ;
  std::memset(ring_, 0, sizeof(ring_));
  std::memset(ma_, 0, sizeof(ma_));
  maPos_ = 0;
  maCount_ = 0;
  maSum_ = 0;
  for (int i = 0; i < 2; ++i) {
    setHp(hp_[i], i);
    hp_[i].reset();
  }
  prevA_ = prev2A_ = 0;
  contactEnv_ = 0;
  onIce_ = false;
  lowN_ = 0;
  contactStart_ = 0;
  liftAt_ = -100000;
  strokeOk_ = false;
  strokeSpin_ = false;
  strokeAt_ = 0;
  strokeDown_ = 0;
  confirmAt_ = -1;
  lastLanding_ = -100000;
  airWMax_ = 0;
  winN_ = 0;
  aSum_ = aSq_ = wSum_ = gxSum_ = gySum_ = gzSum_ = 0;
  gxSq_ = gySq_ = gzSq_ = 0;
  lpX_ = lpY_ = lpZ_ = 0;
  upX_ = upY_ = upZ_ = 0;
  upN_ = 0;
  winIndex_ = 0;
  inactive_ = 0;
  pauseStart_ = 0;
  heldActive_ = false;
  lastStride_ = -100000;
  recentStrideN_ = 0;
  bucketN_ = 0;
  bucketLen_ = kCadenceN;
  bucketStrides_ = 0;
  report_.cadenceS = kCadenceN / kFsF;
  suppressStride_ = 0;
  inSpin_ = false;
  spinStart_ = spinOn_ = spinBelow_ = 0;
  spinWMax_ = 0;
  spinSx_ = spinSy_ = spinSz_ = 0;
  spinBlockN_ = 0;
  spinTurnSum_ = 0;
  spinSat_ = false;
  spinUpSum_ = 0;
  spinUpN_ = 0;
  calmX_ = calmY_ = calmZ_ = 0;
  calmN_ = 0;
  spinBlocks_ = 0;
  blockAxisSum_ = 0;
  blockAxisN_ = 0;
  outHead_ = 0;
  outN_ = 0;
  recentN_ = 0;
  pendingN_ = 0;
  lastImpact_ = -100000;
  lastFall_ = -100000;
}

void Engine::emit(const Event& event) {
  if (outN_ == kOutbox) {
    // Not taken in time: the oldest is lost from the list, the totals stay right.
    outHead_ = (outHead_ + 1) % kOutbox;
    --outN_;
  }
  outbox_[(outHead_ + outN_) % kOutbox] = event;
  ++outN_;
}

bool Engine::takeEvent(Event& out) {
  if (outN_ == 0) {
    return false;
  }
  out = outbox_[outHead_];
  outHead_ = (outHead_ + 1) % kOutbox;
  --outN_;
  return true;
}

void Engine::feed(const Sample* samples, int count) {
  for (int i = 0; i < count; ++i) {
    feed(samples[i]);
  }
}

void Engine::remember(const Hist& hist) { ring_[n_ % kHist] = hist; }

bool Engine::recall(int index, Hist& hist) const {
  if (index < 0 || index >= n_ || n_ - index > kHist) {
    return false;
  }
  hist = ring_[index % kHist];
  return true;
}

void Engine::closeWindow() {
  const float meanA = static_cast<float>(aSum_ / kWindowN);
  double var = aSq_ / kWindowN - static_cast<double>(meanA) * meanA;
  if (var < 0) {
    var = 0;
  }
  const float stdA = static_cast<float>(std::sqrt(var));
  const float meanW = static_cast<float>(wSum_ / kWindowN);
  // A steady spin keeps |a| flat, so the accelerometer alone must not
  // pull the rotation into the bias. A slow glide or turn can pass both
  // tests too, so every gyro axis must also be steady.
  auto axisStd = [](double sum, double sq) {
    const double mean = sum / kWindowN;
    const double v = sq / kWindowN - mean * mean;
    return static_cast<float>(v > 0 ? std::sqrt(v) : 0);
  };
  const bool steady = axisStd(gxSum_, gxSq_) < kBiasStdDps && axisStd(gySum_, gySq_) < kBiasStdDps &&
                      axisStd(gzSum_, gzSq_) < kBiasStdDps;
  const bool biasWindow = stdA < kActiveStdA && meanW < kBiasMeanW && steady;
  // Still means standing, not gliding: a glide without pushes keeps |a|
  // flat but the skate still turns. meanW uses the old bias, so a window
  // that learns a new one is still by the per-axis test instead.
  const bool active = stdA > kActiveStdA || (meanW > kStillMeanW && !biasWindow);
  if (biasWindow) {
    biasX_ = static_cast<float>(gxSum_ / kWindowN);
    biasY_ = static_cast<float>(gySum_ / kWindowN);
    biasZ_ = static_cast<float>(gzSum_ / kWindowN);
  }
  if (active) {
    report_.activeS += 2.f;
    report_.stridesPerMin = report_.strides * 60.f / report_.activeS;
    if (inactive_ >= kStillWindows) {
      const float duration = inactive_ * 2.f;
      report_.stillS += duration;
      ++report_.pauseCount;
      Event event{};
      event.kind = EventKind::Pause;
      event.pause.t = pauseStart_;
      event.pause.duration = duration;
      emit(event);
    }
    inactive_ = 0;
  } else {
    if (inactive_ == 0) {
      pauseStart_ = winIndex_ * 2.f;
    }
    ++inactive_;
  }
  heldActive_ = active;
  report_.durationS = n_ / kFsF;
  ++winIndex_;
  winN_ = 0;
  aSum_ = aSq_ = wSum_ = gxSum_ = gySum_ = gzSum_ = 0;
  gxSq_ = gySq_ = gzSq_ = 0;
}

void Engine::onStride(int index, int setDown) {
  if (!heldActive_ || index < suppressStride_ || index - lastStride_ < kStrideDistance) {
    return;
  }
  if (inSpin_ && spinOn_ >= kSpinOnN) {
    return;
  }
  lastStride_ = index;
  ++report_.strides;
  ++bucketStrides_;
  // dropStridesFrom() goes by the set-down: the first toe tap is the set-down
  // that would confirm the lift-off before the taps.
  recentStride_[recentStrideN_ % kRecentStrides] = setDown;
  ++recentStrideN_;
}

// The skate is on the ice while the blade rattles. A stride is a contact of
// at least kStrokeMinContact that ends with the push and the skate lifted,
// followed by a set-down within kStrokeMaxAir. It counts kStrokeConfirm after the set-down,
// at the lift-off sample, unless a jump landed in between or a spin ran.
void Engine::trackContact(int index, float hp, float w) {
  contactEnv_ += kContactAlpha * (std::fabs(hp) - contactEnv_);
  if (inSpin_ && spinOn_ >= kSpinOnN) {
    strokeSpin_ = true;
  }
  if (onIce_) {
    if (contactEnv_ >= kContactOffG) {
      lowN_ = 0;
    } else if (++lowN_ == kContactLiftN) {
      onIce_ = false;
      liftAt_ = index - kContactLiftN + 1;
      strokeOk_ = liftAt_ - contactStart_ >= kStrokeMinContact;
      airWMax_ = 0;
    }
  } else if (w > airWMax_) {
    airWMax_ = w;
  }
  if (!onIce_ && contactEnv_ > kContactOnG) {
    onIce_ = true;
    lowN_ = 0;
    contactStart_ = index;
    if (strokeOk_ && !strokeSpin_ && index - liftAt_ <= kStrokeMaxAir && airWMax_ >= kStrokeAirW) {
      strokeAt_ = liftAt_;
      strokeDown_ = index;
      confirmAt_ = index + kStrokeConfirm;
    }
    strokeOk_ = false;
    strokeSpin_ = false;
  }
  if (confirmAt_ >= 0 && index >= confirmAt_) {
    confirmAt_ = -1;
    if (lastLanding_ < strokeAt_) {
      onStride(strokeAt_, strokeDown_);
    }
  }
}

void Engine::dropStridesFrom(int index) {
  const int open = n_ - bucketN_;  // first sample of the bucket still open
  const int kept = recentStrideN_ < kRecentStrides ? recentStrideN_ : kRecentStrides;
  for (int k = 0; k < kept; ++k) {
    const int at = recentStride_[(recentStrideN_ - 1 - k) % kRecentStrides];
    if (at < index) {
      break;
    }
    --report_.strides;
    if (at >= open && bucketStrides_ > 0) {
      --bucketStrides_;
    } else if (report_.cadenceN > 0 && report_.cadence[report_.cadenceN - 1] > 0) {
      --report_.cadence[report_.cadenceN - 1];
    }
  }
  recentStrideN_ = 0;
}

void Engine::closeBucket() {
  report_.cadence[report_.cadenceN++] = static_cast<uint16_t>(bucketStrides_);
  bucketN_ = 0;
  bucketStrides_ = 0;
  if (report_.cadenceN == kMaxCadence) {
    for (int i = 0; i < kMaxCadence / 2; ++i) {
      report_.cadence[i] = static_cast<uint16_t>(report_.cadence[2 * i] + report_.cadence[2 * i + 1]);
    }
    report_.cadenceN = kMaxCadence / 2;
    report_.cadenceS *= 2;
    bucketLen_ *= 2;
  }
}

void Engine::emitSpin(int start, int end) {
  if (end <= start || spinOn_ < kSpinOnN) {
    inSpin_ = false;
    return;
  }
  Event event{};
  event.kind = EventKind::Spin;
  Spin& spin = event.spin;
  spin.t = start / kFsF;
  spin.duration = (end - start) / kFsF;
  const double last = std::sqrt(spinSx_ * spinSx_ + spinSy_ * spinSy_ + spinSz_ * spinSz_);
  spin.turns = static_cast<float>((spinTurnSum_ + last) / kFsF / 360.0);
  spin.rpm = spin.duration > 0 ? 60.f * spin.turns / spin.duration : 0;
  spin.rpmPeak = spinWMax_ / 6.f;
  spin.saturated = spinSat_;
  spin.type = spinUpN_ > 0 && spinUpSum_ / spinUpN_ >= kSitUpCos ? 'S' : 'U';
  if (spin.type == 'S') {
    // The core of the spin: blocks 20-80 %, or all of them on a short spin.
    const int from = static_cast<int>(spinBlocks_ * 0.2f + 0.5f);
    const int to = static_cast<int>(spinBlocks_ * 0.8f + 0.5f);
    double sum = 0;
    int count = 0;
    for (int b = from; b < to; ++b) {
      sum += spinAxisSum_[b];
      count += spinAxisN_[b];
    }
    if (count == 0) {
      for (int b = 0; b < spinBlocks_; ++b) {
        sum += spinAxisSum_[b];
        count += spinAxisN_[b];
      }
    }
    if (count > 0 && sum / count >= kWideCos) {
      spin.type = 'U';
    }
  }
  ++report_.spinCount;
  emit(event);
  if (recentN_ == kRecentSpins) {
    for (int i = 1; i < kRecentSpins; ++i) {
      recentSpins_[i - 1] = recentSpins_[i];
    }
    --recentN_;
  }
  recentSpins_[recentN_++] = spin;
  inSpin_ = false;
  for (int i = 0; i < pendingN_;) {
    const float t = pending_[i].index / kFsF;
    if (nearSpin(t)) {
      pending_[i] = pending_[pendingN_ - 1];
      --pendingN_;
    } else {
      ++i;
    }
  }
}

bool Engine::nearSpin(float t) const {
  for (int i = 0; i < recentN_; ++i) {
    const Spin& spin = recentSpins_[i];
    if (t >= spin.t - kSpinExcludePre && t <= spin.t + spin.duration + kSpinExcludePost) {
      return true;
    }
  }
  // An open run counts only after it has already qualified as a spin.
  // A jump sits above the 360 dps edge for under a second and must not be
  // swallowed by that run.
  if (inSpin_ && spinOn_ >= kSpinOnN) {
    const float start = spinStart_ / kFsF;
    if (t >= start - kSpinExcludePre && t <= n_ / kFsF) {
      return true;
    }
  }
  return false;
}

// Only the window after a finished spin, at least kSpinPostGap past its end:
// not inside a spin, not inside a run that already qualified.
bool Engine::afterSpinOnly(float t) const {
  if (inSpin_ && spinOn_ >= kSpinOnN && t >= spinStart_ / kFsF - kSpinExcludePre) {
    return false;
  }
  bool after = false;
  for (int i = 0; i < recentN_; ++i) {
    const Spin& spin = recentSpins_[i];
    const float end = spin.t + spin.duration;
    if (t >= spin.t - kSpinExcludePre && t <= end) {
      return false;
    }
    if (t > end && t <= end + kSpinExcludePost) {
      if (t < end + kSpinPostGap / kFsF) {
        return false;
      }
      after = true;
    }
  }
  return after;
}

float Engine::sharpness(int index) const {
  float sharp = 0;
  for (int i = index - kImpactSharpN; i <= index; ++i) {
    Hist hist;
    if (recall(i, hist) && std::fabs(hist.hp) > sharp) {
      sharp = std::fabs(hist.hp);
    }
  }
  return sharp;
}

void Engine::addFallCandidate(int index, float peak, float angle) {
  if (peak < kFallImpactG || sharpness(index) < kImpactSharpG || pendingN_ >= kMaxPending) {
    return;
  }
  Pending& fall = pending_[pendingN_++];
  fall.index = index;
  fall.angle = angle;
  fall.peak = peak;
  fall.landing = false;
  fall.described = false;
  fall.fallOnly = true;
  fall.afterSpin = false;
}

// A rotation run that has not yet qualified may still become a spin. A jump
// it covers waits: in session 3 the spin entries qualified up to 2.2 s after
// their jump was due, and the jump escaped the spin.
bool Engine::heldBySpinRun(float t) const {
  return inSpin_ && spinOn_ < kSpinOnN && t >= spinStart_ / kFsF - kSpinExcludePre;
}

bool Engine::isFall(int impact) const {
  int seen = 0;
  int tilted = 0;
  const auto limit = static_cast<uint8_t>(kFallTiltCos * 255.f);
  for (int i = impact + kFallFrom; i < impact + kFallTo; ++i) {
    Hist hist;
    if (!recall(i, hist)) {
      continue;
    }
    ++seen;
    if (hist.up < limit) {
      ++tilted;
    }
  }
  return seen > 0 && tilted >= kFallFraction * (kFallTo - kFallFrom);
}

float Engine::smoothW(int index) const {
  double sum = 0;
  int used = 0;
  const int half = kTakeSmooth / 2;
  for (int i = index - half; i <= index + half; ++i) {
    Hist hist;
    if (!recall(i, hist)) {
      continue;
    }
    sum += hist.w;
    ++used;
  }
  return used == 0 ? 0 : static_cast<float>(sum / used);
}

float Engine::envelope(int index) const {
  double sum = 0;
  int used = 0;
  for (int i = index - 9; i <= index; ++i) {
    Hist hist;
    if (!recall(i, hist)) {
      continue;
    }
    sum += std::fabs(hist.hp);
    ++used;
  }
  return used == 0 ? 0 : static_cast<float>(sum / used);
}

// Samples the instrumented skate spent off the ice before the impact: back
// from the landing (start of the run above kLandPeakG) until the blade last
// rattled on the ice. The 30 ms before the landing hold the impact ramp.
int Engine::airtime(int impact, int& land) const {
  const int landLo = impact - 6 * kFs / 5;
  land = landLo;
  for (int i = landLo; i < impact; ++i) {
    Hist hist;
    if (!recall(i, hist)) {
      continue;
    }
    if (hist.a <= kLandPeakG) {
      land = i + 1;
    }
  }
  int air = land - 15;
  while (air > land - kAirLook && envelope(air) <= kTakeContactG) {
    --air;
  }
  return land - air - 1;
}

void Engine::describeJump(int impact, Jump& jump) const {
  std::memset(&jump, 0, sizeof(jump));
  jump.t = impact / kFsF;
  jump.caseAb = 'B';
  jump.heightOk = false;
  int land = 0;
  const int airN = airtime(impact, land);
  const int air = land - airN - 1;
  jump.skateAir = airN / kFsF;
  jump.skateAirCapped = airN >= kAirLook - 1;
  // Waltz and salchow: the instrumented skate is the free leg at the takeoff,
  // so it leaves the ice early and only its airtime is known. The takeoff
  // happens on the other skate and cannot be timed from here.
  if (airN > kAirMaxA) {
    jump.caseAb = 'B';
  } else {
    jump.caseAb = 'A';
    // Toe loop: the skate leaves first and the other skate's pick last, so
    // the skate stays in the air longer than on a loop (kToeAirN).
    jump.type = airN > kToeAirN ? 'T' : 'L';
    // The takeoff is where the rotation of the jump starts: the run of
    // smoothed |w| above half its peak that ends in the peak. Taking the first
    // crossing in the window instead let the rotation of the approach start
    // the flight up to 0.3 s early. Checked on video: loop of log 7 at
    // 37.98 s, 0.29-0.30 s on screen, 0.29 s here.
    const int from = land - kTakeLook;
    const int to = land - 15;
    int peak = from;
    float peakW = -1;
    for (int i = from; i < to; ++i) {
      const float speed = smoothW(i);
      if (speed > peakW) {
        peakW = speed;
        peak = i;
      }
    }
    int take = air + 1;
    if (peakW > 0) {
      int rotation = peak;
      while (rotation > from && smoothW(rotation - 1) > 0.5f * peakW) {
        --rotation;
      }
      // The blade cannot be in the air before its last contact, give or take
      // the envelope lag.
      take = rotation > air + 1 - kTakeGap ? rotation : air + 1 - kTakeGap;
    }
    // Toe loop: the flight starts when the other skate's pick lets go, at the
    // dip of |w| right after the peak of the skate leaving the ice. On video
    // (session 3 log 7, 48.55 s) the pick leaves 0.29 s before the landing and
    // the dip is at 0.30 s; the rule above gave 0.46 s. The other three toe
    // loops of sessions 2 and 3 dip at 0.30-0.32 s, like the loops.
    if (airN > kToeAirN) {
      // The peak of the skate leaving sits 0.03 s before to 0.11 s after the
      // blade's last contact; later peaks are the rotation in the air.
      const int lo = air + 1 - kTakeSmooth;
      const int late = land - 3 * kFs / 20;
      const int hi = air + 1 + kToePeakN < late ? air + 1 + kToePeakN : late;
      int toePeak = lo;
      float toePeakW = -1;
      for (int i = lo; i < hi; ++i) {
        const float speed = smoothW(i);
        if (speed > toePeakW) {
          toePeakW = speed;
          toePeak = i;
        }
      }
      int valley = toePeak;
      while (valley < toePeak + kToeValleyN && valley < land - 15 && smoothW(valley + 1) <= smoothW(valley)) {
        ++valley;
      }
      if (toePeakW > 0 && valley > toePeak) {
        take = valley;
      }
    }
    if (take < land) {
      jump.flight = (land - take) / kFsF;
      jump.heightCm = 100.f * kGravity * jump.flight * jump.flight / 8.f;
      jump.heightOk = jump.flight >= kFlightMinS && jump.flight <= kFlightMaxS;
      double sx = 0, sy = 0, sz = 0;
      bool sat = false;
      for (int i = take; i < land; ++i) {
        Hist hist;
        if (!recall(i, hist)) {
          continue;
        }
        sx += hist.gx;
        sy += hist.gy;
        sz += hist.gz;
        sat = sat || hist.sat != 0;
      }
      jump.turns = turnsFrom(sx, sy, sz, land - take);
      jump.saturated = sat;
      // The 0.8 s on the ice before the blade leaves. The flight is not included.
      double px = 0, py = 0, pz = 0;
      bool preSat = false;
      for (int i = take - kJumpAngleN; i < take; ++i) {
        Hist hist;
        if (!recall(i, hist)) {
          continue;
        }
        px += hist.gx;
        py += hist.gy;
        pz += hist.gz;
        preSat = preSat || hist.sat != 0;
      }
      jump.turnsPre = turnsFrom(px, py, pz, kJumpAngleN);
      jump.saturated = jump.saturated || preSat;
    }
  }
}

// A case B "landing" that is a step onto the skate: the free skate never felt
// the body fly (|a| stays above kStepMinA) and the body turned slowly.
bool Engine::isStep(int impact) const {
  int land = 0;
  airtime(impact, land);
  double wSum = 0;
  int wN = 0;
  float aMin = 1e9f;
  for (int i = land - kStepLook; i < land - 5; ++i) {
    Hist hist;
    if (!recall(i, hist)) {
      continue;
    }
    wSum += hist.w;
    ++wN;
    double aSum = 0;
    int aN = 0;
    for (int k = i - kStepMeanN / 2; k <= i + kStepMeanN / 2; ++k) {
      Hist near;
      if (recall(k, near)) {
        aSum += near.a;
        ++aN;
      }
    }
    if (aN > 0 && aSum / aN < aMin) {
      aMin = static_cast<float>(aSum / aN);
    }
  }
  return wN > 0 && aMin > kStepMinA && wSum / wN < kStepMaxW;
}

void Engine::onImpact(int index) {
  lastImpact_ = index;
  const float t = index / kFsF;
  const bool afterSpin = nearSpin(t) && afterSpinOnly(t);
  if (nearSpin(t) && !afterSpin) {
    Hist hit;
    if (recall(index, hit)) {
      addFallCandidate(index, hit.a, 0);
    }
    return;
  }
  double sum = 0;
  int used = 0;
  for (int i = index - kJumpAngleN; i < index; ++i) {
    Hist hist;
    if (!recall(i, hist)) {
      continue;
    }
    sum += hist.w;
    ++used;
  }
  if (used < kJumpAngleN / 2) {
    return;
  }
  const float angle = static_cast<float>(sum / kFsF);
  Hist at;
  if (!recall(index, at)) {
    return;
  }
  if (afterSpin) {
    // Only a case A landing counts here; the foot put down out of the spin
    // has the skate in the air for the whole spin, case B.
    int land = 0;
    const int air = airtime(index, land);
    if (angle >= kJumpAngleMin && angle <= kJumpAngleMax && air >= static_cast<int>(kAirMinS * kFsF) &&
        air <= kAirMaxA && sharpness(index) >= kImpactSharpG && pendingN_ < kMaxPending) {
      Pending& jump = pending_[pendingN_++];
      jump.index = index;
      jump.angle = angle;
      jump.peak = at.a;
      jump.landing = true;
      jump.described = false;
      jump.fallOnly = false;
      jump.afterSpin = true;
      suppressStride_ = index + 2 * kFs;
      lastLanding_ = index;
      return;
    }
    addFallCandidate(index, at.a, angle);
    return;
  }
  if (angle < kJumpAngleMinB || angle > kJumpAngleMax) {
    addFallCandidate(index, at.a, angle);
    return;
  }
  // Only a blade hitting the ice counts. The centripetal |a| of a spin
  // crosses kJumpG with no high-frequency content.
  if (sharpness(index) < kImpactSharpG) {
    return;
  }
  // A landing ends a stretch with the skate off the ice. Takeoff hits and the
  // run-out have the blade on the ice right before; they stay candidates only
  // for the fall check.
  int land = 0;
  const int air = airtime(index, land);
  // The lower floor holds only for a case B landing: long airtime before it.
  // An impact that fails it stays a candidate for the fall check only.
  const bool landing = air >= static_cast<int>(kAirMinS * kFsF) && (angle >= kJumpAngleMin || air > kAirMaxA);
  if (pendingN_ > 0 && !pending_[pendingN_ - 1].fallOnly && !pending_[pendingN_ - 1].afterSpin) {
    Pending& prev = pending_[pendingN_ - 1];
    const int gap = index - prev.index;
    // A combination: this landing has its own flight, and the skate went back
    // on the ice after the previous landing before taking off again.
    const bool combo = landing && prev.landing && land - air - prev.index >= kComboIceN;
    if (gap < kJumpCluster && !combo) {
      // One jump. A landing beats a hit without airtime, whatever the peak.
      // Between two of the same kind the stronger hit wins.
      const bool better = landing != prev.landing ? landing : at.a > prev.peak;
      if (!prev.described && better) {
        prev.index = index;
        prev.angle = angle;
        prev.peak = at.a;
        prev.landing = landing;
        if (landing) {
          suppressStride_ = index + 2 * kFs;
          lastLanding_ = index;
        }
      }
      return;
    }
  }
  if (pendingN_ >= kMaxPending) {
    return;
  }
  Pending& added = pending_[pendingN_];
  added.index = index;
  added.angle = angle;
  added.peak = at.a;
  added.landing = landing;
  added.described = false;
  added.fallOnly = false;
  added.afterSpin = false;
  ++pendingN_;
  if (landing) {
    suppressStride_ = index + 2 * kFs;
    lastLanding_ = index;
  }
}

void Engine::finalizeDue(int index, bool force) {
  int kept = 0;
  for (int i = 0; i < pendingN_; ++i) {
    Pending pending = pending_[i];
    if (!force && index - pending.index < kJumpDelay - 1) {
      pending_[kept++] = pending;
      continue;
    }
    const float t = pending.index / kFsF;
    // A fall counts even next to a spin: falling out of one is common.
    if (!pending.described && isFall(pending.index)) {
      // The impacts of one fall: the body, the skate, the hands.
      if (pending.index - lastFall_ < kFallGap) {
        continue;
      }
      lastFall_ = pending.index;
      ++report_.fallCount;
      Event event{};
      event.kind = EventKind::Fall;
      event.fall.t = t;
      emit(event);
      continue;
    }
    if (pending.fallOnly || (nearSpin(t) && !pending.afterSpin)) {
      continue;
    }
    if (!pending.described) {
      // The jump window is complete: describe now, while the takeoff is
      // still in the history ring.
      if (!pending.landing) {
        continue;
      }
      describeJump(pending.index, pending.jump);
      if (pending.jump.caseAb == 'B') {
        pending.jump.type = pending.angle >= kSalchowDeg ? 'S' : 'W';
        if (pending.jump.type == 'W' && isStep(pending.index)) {
          continue;
        }
      }
      pending.described = true;
    }
    if (!force && heldBySpinRun(t)) {
      pending_[kept++] = pending;
      continue;
    }
    ++report_.jumpCount;
    Event event{};
    event.kind = EventKind::Jump;
    event.jump = pending.jump;
    emit(event);
  }
  pendingN_ = kept;
}

void Engine::feed(const Sample& sample) {
  if (finished_) {
    return;
  }
  const float gx = sample.gx - biasX_;
  const float gy = sample.gy - biasY_;
  const float gz = sample.gz - biasZ_;
  const float a = mag3(sample.ax, sample.ay, sample.az);
  const float w = mag3(gx, gy, gz);
  float hp = a;
  for (int i = 0; i < 2; ++i) {
    hp = hp_[i].step(hp);
  }
  // Gravity in the skate frame, and the skate up direction learnt on calm
  // samples. The mount moves between sessions, so up is not a constant.
  lpX_ += kLpAlpha * (sample.ax - lpX_);
  lpY_ += kLpAlpha * (sample.ay - lpY_);
  lpZ_ += kLpAlpha * (sample.az - lpZ_);
  if (a > kUpCalmLo && a < kUpCalmHi && w < kUpCalmW) {
    const float k = upN_ < kUpWarmN ? 1.f / static_cast<float>(upN_ + 1) : kUpBeta;
    upX_ += k * (sample.ax - upX_);
    upY_ += k * (sample.ay - upY_);
    upZ_ += k * (sample.az - upZ_);
    if (upN_ < kUpWarmN) {
      ++upN_;
    }
    if (!inSpin_) {
      calmX_ += sample.ax;
      calmY_ += sample.ay;
      calmZ_ += sample.az;
      ++calmN_;
    }
  }
  uint8_t up = 255;
  const float lpN = mag3(lpX_, lpY_, lpZ_);
  const float upNorm = mag3(upX_, upY_, upZ_);
  if (upN_ >= kUpWarmN && lpN > 0.3f && upNorm > 0.3f) {
    float c = (lpX_ * upX_ + lpY_ * upY_ + lpZ_ * upZ_) / (lpN * upNorm);
    c = c < 0 ? 0 : c > 1 ? 1 : c;
    up = static_cast<uint8_t>(c * 255.f);
  }
  Hist hist{a, w, gx, gy, gz, hp, static_cast<uint8_t>(sample.gyroSat ? 1 : 0), up};
  remember(hist);
  const int index = n_;
  ++n_;

  if (maCount_ == kSpinSmoothN) {
    maSum_ -= ma_[maPos_];
  } else {
    ++maCount_;
  }
  ma_[maPos_] = w;
  maSum_ += w;
  maPos_ = (maPos_ + 1) % kSpinSmoothN;
  const float smooth = maSum_ / static_cast<float>(maCount_);

  if (!inSpin_) {
    if (smooth > kSpinOffDps) {
      inSpin_ = true;
      spinStart_ = index;
      spinOn_ = 0;
      spinBelow_ = 0;
      spinWMax_ = smooth;
      spinSx_ = spinSy_ = spinSz_ = 0;
      spinBlockN_ = 0;
      spinTurnSum_ = 0;
      spinSat_ = sample.gyroSat;
      spinUpSum_ = 0;
      spinUpN_ = 0;
      spinBlocks_ = 0;
      blockAxisSum_ = 0;
      blockAxisN_ = 0;
    }
  } else if (smooth > (spinOn_ >= kSpinOnN ? kSpinStayDps : kSpinOffDps)) {
    // Once the run is a spin it holds on to a lower rate: sit spins slow down
    // to 280-350 dps before the exit and are still spins.
    spinBelow_ = 0;
    if (smooth > kSpinOnDps) {
      ++spinOn_;
    }
    if (smooth > spinWMax_) {
      spinWMax_ = smooth;
    }
    // Turns add up block by block, about one turn each: the spin axis drifts
    // in the skate frame as the foot tilts, and one vector over the whole
    // spin lost up to half the turns.
    spinSx_ += gx;
    spinSy_ += gy;
    spinSz_ += gz;
    if (w > kWideMinW && calmN_ > 0) {
      const double mx = calmX_ / calmN_, my = calmY_ / calmN_, mz = calmZ_ / calmN_;
      const double norm = std::sqrt(mx * mx + my * my + mz * mz);
      if (norm > 0) {
        blockAxisSum_ += std::fabs(gx * mx + gy * my + gz * mz) / (w * norm);
        ++blockAxisN_;
      }
    }
    if (spinBlockN_ + 1 == kSpinBlockN) {
      if (spinBlocks_ < kMaxSpinBlocks) {
        spinAxisSum_[spinBlocks_] = static_cast<float>(blockAxisSum_);
        spinAxisN_[spinBlocks_] = blockAxisN_;
        ++spinBlocks_;
      }
      blockAxisSum_ = 0;
      blockAxisN_ = 0;
    }
    if (++spinBlockN_ == kSpinBlockN) {
      spinTurnSum_ += std::sqrt(spinSx_ * spinSx_ + spinSy_ * spinSy_ + spinSz_ * spinSz_);
      spinSx_ = spinSy_ = spinSz_ = 0;
      spinBlockN_ = 0;
    }
    spinSat_ = spinSat_ || sample.gyroSat;
    spinUpSum_ += up / 255.0;
    ++spinUpN_;
  } else {
    ++spinBelow_;
    if (spinBelow_ >= kSpinOffN) {
      emitSpin(spinStart_, index - spinBelow_ + 1);
    }
  }

  const bool impact = prevA_ > prev2A_ && prevA_ >= a && prevA_ > kJumpG &&
                      index - 1 - lastImpact_ >= kJumpDistance;
  prev2A_ = prevA_;
  prevA_ = a;
  if (impact) {
    onImpact(index - 1);
  }
  trackContact(index, hp, w);

  ++winN_;
  aSum_ += a;
  aSq_ += static_cast<double>(a) * a;
  wSum_ += w;
  gxSum_ += sample.gx;
  gySum_ += sample.gy;
  gzSum_ += sample.gz;
  gxSq_ += static_cast<double>(sample.gx) * sample.gx;
  gySq_ += static_cast<double>(sample.gy) * sample.gy;
  gzSq_ += static_cast<double>(sample.gz) * sample.gz;
  if (winN_ == kWindowN) {
    closeWindow();
  }

  if (++bucketN_ == bucketLen_) {
    closeBucket();
  }

  finalizeDue(index, false);
}

void Engine::finish() {
  if (finished_) {
    return;
  }
  if (inSpin_) {
    const int end = spinBelow_ > 0 ? n_ - spinBelow_ : n_;
    emitSpin(spinStart_, end);
  }
  if (inactive_ >= kStillWindows) {
    const float duration = inactive_ * 2.f;
    report_.stillS += duration;
    ++report_.pauseCount;
    Event event{};
    event.kind = EventKind::Pause;
    event.pause.t = pauseStart_;
    event.pause.duration = duration;
    emit(event);
  }
  inactive_ = 0;
  finalizeDue(n_, true);
  if (bucketN_ > 0) {
    closeBucket();
  }
  report_.durationS = n_ / kFsF;
  if (report_.activeS > 1.f && report_.strides > 0) {
    report_.stridesPerMin = report_.strides * 60.f / report_.activeS;
  }
  report_.closed = true;
  finished_ = true;
}

int reportWriteJson(const Report& report, uint32_t sid, int events, char* dest, int capacity) {
  JsonBuf buf{dest, capacity, 0, false};
  buf.add("{\"sid\":%lu,\"closed\":%s,\"dur_s\":%.2f,\"active_s\":%.2f,\"still_s\":%.2f,",
          static_cast<unsigned long>(sid), report.closed ? "true" : "false", report.durationS,
          report.activeS, report.stillS);
  buf.add("\"strides\":%d,\"strides_per_min\":%.1f,\"cadence\":{\"s\":%.0f,\"n\":[", report.strides,
          report.stridesPerMin, report.cadenceS);
  for (int i = 0; i < report.cadenceN; ++i) {
    buf.add("%s%u", i ? "," : "", static_cast<unsigned>(report.cadence[i]));
  }
  buf.add("]},\"counts\":{\"pauses\":%d,\"spins\":%d,\"jumps\":%d,\"falls\":%d},\"events\":%d}",
          report.pauseCount, report.spinCount, report.jumpCount, report.fallCount, events);
  return buf.overflow ? -1 : buf.used;
}

namespace {

const char* jumpType(char type) {
  switch (type) {
    case 'L': return "loop";
    case 'T': return "toe_loop";
    case 'W': return "waltz";
    case 'S': return "salchow";
    default: return "";
  }
}

}  // namespace

int eventWriteJson(const Event& event, bool withKind, char* dest, int capacity) {
  JsonBuf buf{dest, capacity, 0, false};
  const char* b[2] = {"false", "true"};
  switch (event.kind) {
    case EventKind::Pause:
      buf.add("{%s\"t\":%.2f,\"dur\":%.2f}", withKind ? "\"k\":\"p\"," : "", event.pause.t,
              event.pause.duration);
      break;
    case EventKind::Spin: {
      const Spin& spin = event.spin;
      buf.add("{%s\"t\":%.2f,\"dur\":%.2f,\"type\":\"%s\",\"turns\":%.2f,\"rpm\":%.0f,\"rpm_peak\":%.0f,"
              "\"sat\":%s}",
              withKind ? "\"k\":\"s\"," : "", spin.t, spin.duration, spin.type == 'S' ? "sit" : "upright",
              spin.turns, spin.rpm, spin.rpmPeak, b[spin.saturated]);
      break;
    }
    case EventKind::Jump: {
      const Jump& jump = event.jump;
      buf.add(
          "{%s\"t\":%.2f,\"case\":\"%c\",\"type\":\"%s\",\"skate_air_s\":%.3f,\"air_cap\":%s,\"flight_s\":%.3f,"
          "\"height_cm\":%.1f,\"height_ok\":%s,\"turns\":%.2f,\"turns_pre\":%.2f,\"sat\":%s}",
          withKind ? "\"k\":\"j\"," : "", jump.t, jump.caseAb, jumpType(jump.type), jump.skateAir, b[jump.skateAirCapped],
          jump.flight, jump.heightCm, b[jump.heightOk], jump.turns, jump.turnsPre, b[jump.saturated]);
      break;
    }
    case EventKind::Fall:
      buf.add("{%s\"t\":%.2f}", withKind ? "\"k\":\"f\"," : "", event.fall.t);
      break;
    default:
      return -1;
  }
  return buf.overflow ? -1 : buf.used;
}

}  // namespace icesense
