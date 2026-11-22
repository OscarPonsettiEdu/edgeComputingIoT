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

void setPush(Biquad& b, int which) {
  // butter(2, [0.5, 5], bandpass, fs=500), scipy sos
  if (which == 0) {
    b.set(7.6851165467e-04f, 1.5370233093e-03f, 7.6851165467e-04f, -1.9277693004e+00f,
          9.3098913282e-01f);
  } else {
    b.set(1.f, -2.f, 1.f, -1.9915249935e+00f, 9.9157152241e-01f);
  }
}

void setLand(Biquad& b, int which) {
  // butter(4, [5, 20], bandpass, fs=500)
  if (which == 0) {
    b.set(6.2386983548e-05f, 1.2477396710e-04f, 6.2386983548e-05f, -1.7596400194e+00f,
          7.8922316625e-01f);
  } else if (which == 1) {
    b.set(1.f, 2.f, 1.f, -1.8368156946e+00f, 8.9285602060e-01f);
  } else if (which == 2) {
    b.set(1.f, -2.f, 1.f, -1.8859590516e+00f, 8.9310439911e-01f);
  } else {
    b.set(1.f, -2.f, 1.f, -1.9659944388e+00f, 9.7012331939e-01f);
  }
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
  report_.biasX = biasX_;
  report_.biasY = biasY_;
  report_.biasZ = biasZ_;
  std::memset(ring_, 0, sizeof(ring_));
  std::memset(ma_, 0, sizeof(ma_));
  maPos_ = 0;
  maCount_ = 0;
  maSum_ = 0;
  for (int i = 0; i < 2; ++i) {
    setPush(push_[i], i);
    push_[i].reset();
    setHp(hp_[i], i);
    hp_[i].reset();
  }
  for (int i = 0; i < 4; ++i) {
    setLand(land_[i], i);
    land_[i].reset();
  }
  prevBp_ = prev2Bp_ = prevA_ = prev2A_ = 0;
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
  lastPush_ = -100000;
  bucketN_ = 0;
  bucketLen_ = kCadenceN;
  bucketPushes_ = 0;
  report_.cadenceS = kCadenceN / kFsF;
  suppressPush_ = 0;
  inSpin_ = false;
  spinStart_ = spinOn_ = spinBelow_ = 0;
  spinWMax_ = 0;
  spinSx_ = spinSy_ = spinSz_ = 0;
  spinBlockN_ = 0;
  spinTurnSum_ = 0;
  spinSat_ = false;
  pendingN_ = 0;
  lastImpact_ = -100000;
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
    report_.biasX = biasX_;
    report_.biasY = biasY_;
    report_.biasZ = biasZ_;
  }
  if (active) {
    report_.activeS += 2.f;
    if (inactive_ >= kStillWindows) {
      const float duration = inactive_ * 2.f;
      report_.stillS += duration;
      if (report_.pauseCount < kMaxPauses) {
        Pause& pause = report_.pauses[report_.pauseCount++];
        pause.t = pauseStart_;
        pause.duration = duration;
      }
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

void Engine::onPush(int index) {
  if (!heldActive_ || index < suppressPush_ || index - lastPush_ < kPushDistance) {
    return;
  }
  if (inSpin_ && spinOn_ >= kSpinOnN) {
    return;
  }
  lastPush_ = index;
  ++report_.pushes;
  ++bucketPushes_;
}

void Engine::closeBucket() {
  report_.cadence[report_.cadenceN++] = static_cast<uint16_t>(bucketPushes_);
  bucketN_ = 0;
  bucketPushes_ = 0;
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
  if (end <= start || spinOn_ < kSpinOnN || report_.spinCount >= kMaxSpins) {
    inSpin_ = false;
    return;
  }
  Spin& spin = report_.spins[report_.spinCount++];
  spin.t = start / kFsF;
  spin.duration = (end - start) / kFsF;
  spin.wMax = spinWMax_;
  const double last = std::sqrt(spinSx_ * spinSx_ + spinSy_ * spinSy_ + spinSz_ * spinSz_);
  spin.turns = static_cast<float>((spinTurnSum_ + last) / kFsF / 360.0);
  spin.rpm = spin.duration > 0 ? 60.f * spin.turns / spin.duration : 0;
  spin.rpmPeak = spinWMax_ / 6.f;
  spin.saturated = spinSat_;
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
  for (int i = 0; i < report_.spinCount; ++i) {
    const Spin& spin = report_.spins[i];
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

void Engine::describeJump(int impact, int landLimit, Jump& jump) const {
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

  // The landing window stops before the next takeoff of a combination, or
  // the next jump would count as a bad landing of this one.
  const int a1 = landLimit < impact + kLandEnd ? landLimit : impact + kLandEnd;
  const int a0 = a1 - (impact + kLandStart) >= kFs / 10 ? impact + kLandStart : impact + kFs / 5;
  jump.landWinS = a1 > a0 ? (a1 - a0) / kFsF : 0;
  double sum = 0, sumSq = 0, energy = 0;
  int used = 0, peaks = 0, lastPeak = -100000;
  float prev = 0, prev2 = 0;
  for (int i = a0; i < a1; ++i) {
    Hist hist;
    if (!recall(i, hist)) {
      continue;
    }
    sum += hist.w;
    sumSq += static_cast<double>(hist.w) * hist.w;
    energy += static_cast<double>(hist.bp) * hist.bp;
    ++used;
    if (prev > prev2 && prev >= hist.a && prev > kJumpG && i - 1 - lastPeak >= kLandPeakDistance) {
      ++peaks;
      lastPeak = i - 1;
    }
    prev2 = prev;
    prev = hist.a;
  }
  if (used > 1) {
    const double mean = sum / used;
    double var = sumSq / used - mean * mean;
    if (var < 0) {
      var = 0;
    }
    jump.landStdW = static_cast<float>(std::sqrt(var));
    jump.landEnergy = static_cast<float>(energy / used);
  }
  jump.landPeaks = static_cast<float>(peaks);
}

void Engine::onImpact(int index) {
  lastImpact_ = index;
  if (nearSpin(index / kFsF)) {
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
  if (angle < kJumpAngleMinB || angle > kJumpAngleMax) {
    return;
  }
  Hist at;
  if (!recall(index, at)) {
    return;
  }
  // Only a blade hitting the ice counts. The centripetal |a| of a spin
  // crosses kJumpG with no high-frequency content.
  float sharp = 0;
  for (int i = index - kImpactSharpN; i <= index; ++i) {
    Hist hist;
    if (recall(i, hist) && std::fabs(hist.hp) > sharp) {
      sharp = std::fabs(hist.hp);
    }
  }
  if (sharp < kImpactSharpG) {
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
  if (pendingN_ > 0) {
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
        prev.takeoff = land - air;
        if (landing) {
          suppressPush_ = index + 2 * kFs;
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
  added.takeoff = land - air;
  added.described = false;
  ++pendingN_;
  if (landing) {
    suppressPush_ = index + 2 * kFs;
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
      if (report_.fallCount < kMaxFalls) {
        report_.falls[report_.fallCount++].t = t;
      }
      continue;
    }
    if (nearSpin(t)) {
      continue;
    }
    if (!pending.described) {
      // The landing window is complete: describe now, while the takeoff is
      // still in the history ring.
      if (!pending.landing) {
        continue;
      }
      int limit = pending.index + kLandEnd;
      for (int k = 0; k < pendingN_; ++k) {
        const Pending& next = pending_[k];
        if (next.landing && next.index > pending.index) {
          int stop = next.takeoff - kFs / 20;
          stop = stop > pending.index + 3 * kFs / 10 ? stop : pending.index + 3 * kFs / 10;
          limit = stop < limit ? stop : limit;
        }
      }
      describeJump(pending.index, limit, pending.jump);
      pending.described = true;
    }
    if (!force && heldBySpinRun(t)) {
      pending_[kept++] = pending;
      continue;
    }
    if (report_.jumpCount < kMaxJumps) {
      report_.jumps[report_.jumpCount++] = pending.jump;
    }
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
  float bp = a;
  for (int i = 0; i < 2; ++i) {
    bp = push_[i].step(bp);
  }
  float hp = a;
  for (int i = 0; i < 2; ++i) {
    hp = hp_[i].step(hp);
  }
  float land = a;
  for (int i = 0; i < 4; ++i) {
    land = land_[i].step(land);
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
  }
  uint8_t up = 255;
  const float lpN = mag3(lpX_, lpY_, lpZ_);
  const float upNorm = mag3(upX_, upY_, upZ_);
  if (upN_ >= kUpWarmN && lpN > 0.3f && upNorm > 0.3f) {
    float c = (lpX_ * upX_ + lpY_ * upY_ + lpZ_ * upZ_) / (lpN * upNorm);
    c = c < 0 ? 0 : c > 1 ? 1 : c;
    up = static_cast<uint8_t>(c * 255.f);
  }
  Hist hist{a, w, gx, gy, gz, hp, land, static_cast<uint8_t>(sample.gyroSat ? 1 : 0), up};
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
    if (++spinBlockN_ == kSpinBlockN) {
      spinTurnSum_ += std::sqrt(spinSx_ * spinSx_ + spinSy_ * spinSy_ + spinSz_ * spinSz_);
      spinSx_ = spinSy_ = spinSz_ = 0;
      spinBlockN_ = 0;
    }
    spinSat_ = spinSat_ || sample.gyroSat;
  } else {
    ++spinBelow_;
    if (spinBelow_ >= kSpinOffN) {
      emitSpin(spinStart_, index - spinBelow_ + 1);
    }
  }

  const bool pushPeak = prevBp_ > prev2Bp_ && prevBp_ >= bp && prevBp_ >= kPushProminence;
  prev2Bp_ = prevBp_;
  prevBp_ = bp;

  const bool impact = prevA_ > prev2A_ && prevA_ >= a && prevA_ > kJumpG &&
                      index - 1 - lastImpact_ >= kJumpDistance;
  prev2A_ = prevA_;
  prevA_ = a;
  if (impact) {
    onImpact(index - 1);
  }
  if (pushPeak) {
    onPush(index - 1);
  }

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

void Engine::score() {
  double qSum = 0, qSq = 0, qX = 0, qY = 0, qXY = 0, qX2 = 0;
  double hSum = 0, hSq = 0, hX = 0, hY = 0, hXY = 0, hX2 = 0;
  int qN = 0, hN = 0;
  for (int i = 0; i < report_.jumpCount; ++i) {
    Jump& jump = report_.jumps[i];
    // Landing quality: how much the rotation still swings after the landing.
    // A clean landing checks the rotation and glides out on one edge. In the
    // session 1 and 2 notes the two-footed waltz and the bad flip have the two
    // highest values of 40 jumps; impact counts ranked them among the best.
    const float index = jump.landStdW;
    jump.landIndex = index;
    const float x = static_cast<float>(qN + 1);
    qSum += index;
    qSq += static_cast<double>(index) * index;
    qX += x;
    qY += index;
    qXY += static_cast<double>(x) * index;
    qX2 += static_cast<double>(x) * x;
    ++qN;
    if (jump.caseAb == 'A' && jump.heightOk) {
      const float hx = static_cast<float>(hN + 1);
      hSum += jump.heightCm;
      hSq += static_cast<double>(jump.heightCm) * jump.heightCm;
      hX += hx;
      hY += jump.heightCm;
      hXY += static_cast<double>(hx) * jump.heightCm;
      hX2 += static_cast<double>(hx) * hx;
      ++hN;
    }
  }
  report_.qualityN = qN;
  report_.heightN = hN;
  if (qN > 0) {
    report_.qualityMean = static_cast<float>(qSum / qN);
  }
  if (qN > 1) {
    const double v = (qSq - qSum * qSum / qN) / (qN - 1);
    report_.qualityStd = static_cast<float>(v > 0 ? std::sqrt(v) : 0);
    const double den = qN * qX2 - qX * qX;
    if (std::fabs(den) > 1e-6) {
      report_.qualitySlope = static_cast<float>((qN * qXY - qX * qY) / den);
    }
  }
  if (hN > 0) {
    report_.heightMean = static_cast<float>(hSum / hN);
  }
  if (hN > 1) {
    const double v = (hSq - hSum * hSum / hN) / (hN - 1);
    report_.heightStd = static_cast<float>(v > 0 ? std::sqrt(v) : 0);
    const double den = hN * hX2 - hX * hX;
    if (std::fabs(den) > 1e-6) {
      report_.heightSlope = static_cast<float>((hN * hXY - hX * hY) / den);
    }
  }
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
    if (report_.pauseCount < kMaxPauses) {
      Pause& pause = report_.pauses[report_.pauseCount++];
      pause.t = pauseStart_;
      pause.duration = duration;
    }
  }
  inactive_ = 0;
  finalizeDue(n_, true);
  if (bucketN_ > 0) {
    closeBucket();
  }
  report_.durationS = n_ / kFsF;
  if (report_.activeS > 1.f && report_.pushes > 0) {
    report_.pushPerMin = report_.pushes * 60.f / report_.activeS;
  }
  score();
  report_.closed = true;
  finished_ = true;
}

int reportWriteJson(const Report& report, char* dest, int capacity) {
  JsonBuf buf{dest, capacity, 0, false};
  buf.add("{\"closed\":%s,\"active_s\":%.2f,\"still_s\":%.2f,\"bias\":[%.2f,%.2f,%.2f],",
          report.closed ? "true" : "false", report.activeS, report.stillS, report.biasX, report.biasY,
          report.biasZ);
  buf.add("\"dur_s\":%.2f,\"pushes\":%d,\"push_per_min\":%.1f,\"cadence\":{\"s\":%.0f,\"n\":[",
          report.durationS, report.pushes, report.pushPerMin, report.cadenceS);
  for (int i = 0; i < report.cadenceN; ++i) {
    buf.add("%s%u", i ? "," : "", static_cast<unsigned>(report.cadence[i]));
  }
  buf.add("]},");
  buf.add("\"pauses\":[");
  for (int i = 0; i < report.pauseCount; ++i) {
    buf.add("%s{\"t\":%.2f,\"dur\":%.2f}", i ? "," : "", report.pauses[i].t, report.pauses[i].duration);
  }
  buf.add("],\"spins\":[");
  for (int i = 0; i < report.spinCount; ++i) {
    const Spin& spin = report.spins[i];
    buf.add("%s{\"t\":%.2f,\"dur\":%.2f,\"w_max\":%.0f,\"turns\":%.2f,\"rpm\":%.0f,\"rpm_peak\":%.0f,\"sat\":%s}",
            i ? "," : "", spin.t, spin.duration, spin.wMax, spin.turns, spin.rpm, spin.rpmPeak,
            spin.saturated ? "true" : "false");
  }
  buf.add("],\"jumps\":[");
  for (int i = 0; i < report.jumpCount; ++i) {
    const Jump& jump = report.jumps[i];
    buf.add(
        "%s{\"t\":%.2f,\"case\":\"%c\",\"skate_air_s\":%.3f,\"air_cap\":%s,\"flight_s\":%.3f,"
        "\"height_cm\":%.1f,\"height_ok\":%s,\"turns\":%.2f,\"turns_pre\":%.2f,\"sat\":%s,"
        "\"land_std_w\":%.2f,\"land_energy\":%.4f,\"land_peaks\":%.0f,\"land_index\":%.2f,"
        "\"land_win_s\":%.2f}",
        i ? "," : "", jump.t, jump.caseAb, jump.skateAir, jump.skateAirCapped ? "true" : "false",
        jump.flight, jump.heightCm, jump.heightOk ? "true" : "false", jump.turns, jump.turnsPre,
        jump.saturated ? "true" : "false", jump.landStdW, jump.landEnergy, jump.landPeaks, jump.landIndex,
        jump.landWinS);
  }
  buf.add("],\"falls\":[");
  for (int i = 0; i < report.fallCount; ++i) {
    buf.add("%s{\"t\":%.2f}", i ? "," : "", report.falls[i].t);
  }
  buf.add("],");
  buf.add(
      "\"consistency\":{\"height_mean\":%.2f,\"height_std\":%.2f,\"height_slope\":%.3f,"
      "\"quality_mean\":%.2f,\"quality_std\":%.2f,\"quality_slope\":%.3f,\"height_n\":%d,\"quality_n\":%d}}",
      report.heightMean, report.heightStd, report.heightSlope, report.qualityMean, report.qualityStd,
      report.qualitySlope, report.heightN, report.qualityN);
  if (buf.overflow) {
    return -1;
  }
  return buf.used;
}

}  // namespace icesense
