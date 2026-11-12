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
  winIndex_ = 0;
  inactive_ = 0;
  pauseStart_ = 0;
  heldActive_ = false;
  lastPush_ = -100000;
  std::memset(pushAt_, 0, sizeof(pushAt_));
  pushAtN_ = 0;
  bucketN_ = 0;
  bucketPushes_ = 0;
  suppressPush_ = 0;
  inSpin_ = false;
  spinStart_ = spinOn_ = spinBelow_ = 0;
  spinWMax_ = 0;
  spinSx_ = spinSy_ = spinSz_ = 0;
  spinSat_ = false;
  pendingN_ = 0;
  lastImpact_ = -100000;
  chatN_ = 0;
  chatSq_ = 0;
  chatWMax_ = 0;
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
  const bool active = stdA > kActiveStdA || meanW > kActiveMeanW;
  // A steady spin keeps |a| flat, so the accelerometer alone must not
  // pull the rotation into the bias.
  if (stdA < kActiveStdA && meanW < kActiveMeanW) {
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
  ++winIndex_;
  winN_ = 0;
  aSum_ = aSq_ = wSum_ = gxSum_ = gySum_ = gzSum_ = 0;
}

void Engine::onPush(int index) {
  if (!heldActive_ || index < suppressPush_ || index - lastPush_ < kPushDistance) {
    return;
  }
  if (inSpin_ && spinOn_ >= kSpinOnN) {
    return;
  }
  lastPush_ = index;
  pushAt_[pushAtN_ % 8] = index;
  ++pushAtN_;
  ++report_.pushes;
  ++bucketPushes_;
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
  spin.turns = turnsFrom(spinSx_, spinSy_, spinSz_, end - start);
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

void Engine::describeJump(int impact, Jump& jump) const {
  std::memset(&jump, 0, sizeof(jump));
  jump.t = impact / kFsF;
  jump.caseAb = 'B';
  jump.heightOk = false;
  const int landLo = impact - 6 * kFs / 5;
  int land = landLo;
  for (int i = landLo; i < impact; ++i) {
    Hist hist;
    if (!recall(i, hist)) {
      continue;
    }
    if (hist.a <= kLandPeakG) {
      land = i + 1;
    }
  }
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
  int rotation = peak;
  if (peakW > 0) {
    for (int i = from; i <= peak; ++i) {
      if (smoothW(i) > 0.5f * peakW) {
        rotation = i;
        break;
      }
    }
  }
  bool contact = false;
  for (int i = rotation - 3 * kFs / 10; i < rotation; ++i) {
    if (envelope(i) > kTakeContactG) {
      contact = true;
      break;
    }
  }
  jump.caseAb = contact ? 'A' : 'B';
  int take = -1;
  if (contact) {
    // The last blade contact can sit just before the rotation, outside the
    // one-second window used to find the rotation peak.
    const int scan = rotation - 3 * kFs / 10;
    for (int i = scan; i < peak; ++i) {
      if (envelope(i) > kTakeContactG) {
        take = i;
      }
    }
    // A push still rattles the blade. If that hit ended well before the
    // rotation, the flight starts when the rotation does.
    if (take >= 0 && rotation - take > kTakeGap) {
      take = rotation;
    }
  } else {
    take = rotation;
  }
  if (take >= 0 && take < land) {
    jump.flight = (land - take) / kFsF;
    jump.heightCm = 100.f * kGravity * jump.flight * jump.flight / 8.f;
    jump.heightOk = contact;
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
  }
  double px = 0, py = 0, pz = 0;
  bool preSat = false;
  const int pre = land - kJumpAngleN;
  for (int i = pre; i < land; ++i) {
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

  const int a0 = impact + kLandStart;
  const int a1 = impact + kJumpDelay;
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
    if (prev > prev2 && prev >= hist.a && prev > kLandPeakG && i - 1 - lastPeak >= kLandPeakDistance) {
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
  if (angle < kJumpAngleMin || angle > kJumpAngleMax) {
    return;
  }
  if (pendingN_ > 0) {
    Pending& prev = pending_[pendingN_ - 1];
    const int gap = index - prev.index;
    if (gap < kJumpCluster) {
      if (gap > kJumpReplace && angle > prev.angle) {
        prev.index = index;
        prev.angle = angle;
      }
      return;
    }
  }
  if (pendingN_ >= kMaxPending) {
    return;
  }
  pending_[pendingN_].index = index;
  pending_[pendingN_].angle = angle;
  ++pendingN_;
  suppressPush_ = index + 2 * kFs;
}

void Engine::finalizeDue(int index, bool force) {
  int kept = 0;
  for (int i = 0; i < pendingN_; ++i) {
    const Pending pending = pending_[i];
    if (!force && index - pending.index < kJumpDelay - 1) {
      pending_[kept++] = pending;
      continue;
    }
    if (nearSpin(pending.index / kFsF) || report_.jumpCount >= kMaxJumps) {
      continue;
    }
    describeJump(pending.index, report_.jumps[report_.jumpCount]);
    ++report_.jumpCount;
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
  Hist hist{a, w, gx, gy, gz, hp, land, static_cast<uint8_t>(sample.gyroSat ? 1 : 0)};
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
      spinSat_ = sample.gyroSat;
    }
  } else if (smooth > kSpinOffDps) {
    spinBelow_ = 0;
    if (smooth > kSpinOnDps) {
      ++spinOn_;
    }
    if (smooth > spinWMax_) {
      spinWMax_ = smooth;
    }
    spinSx_ += gx;
    spinSy_ += gy;
    spinSz_ += gz;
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
  if (winN_ == kWindowN) {
    closeWindow();
  }

  ++bucketN_;
  if (bucketN_ == 10 * kFs) {
    report_.pushLastPerMin = bucketPushes_ * 6.f;
    bucketN_ = 0;
    bucketPushes_ = 0;
  }

  ++chatN_;
  chatSq_ += static_cast<double>(hp) * hp;
  if (w > chatWMax_) {
    chatWMax_ = w;
  }
  if (chatN_ == kChatterN) {
    bool pushed = false;
    const int blockEnd = index + 1;
    const int blockStart = blockEnd - kChatterN;
    const int look = pushAtN_ < 8 ? pushAtN_ : 8;
    for (int i = 0; i < look; ++i) {
      const int at = pushAt_[(pushAtN_ - 1 - i) % 8];
      if (at > blockStart - kChatterGap && at < blockEnd) {
        pushed = true;
      }
    }
    if (heldActive_ && !pushed && chatWMax_ < kChatterMaxW && !inSpin_) {
      const float rms = static_cast<float>(std::sqrt(chatSq_ / kChatterN));
      int bin = static_cast<int>(rms / kChatterBinWidth);
      if (bin >= kChatterBins) {
        bin = kChatterBins - 1;
      }
      if (bin < 0) {
        bin = 0;
      }
      ++report_.chatterHist[bin];
      ++report_.chatterWindows;
    }
    chatN_ = 0;
    chatSq_ = 0;
    chatWMax_ = 0;
  }

  finalizeDue(index, false);
}

void Engine::score() {
  float mean[2][3] = {};
  float var[2][3] = {};
  int count[2] = {};
  for (int i = 0; i < report_.jumpCount; ++i) {
    const int which = report_.jumps[i].caseAb == 'A' ? 0 : 1;
    const float v[3] = {report_.jumps[i].landStdW, report_.jumps[i].landEnergy,
                        report_.jumps[i].landPeaks};
    ++count[which];
    for (int k = 0; k < 3; ++k) {
      mean[which][k] += v[k];
    }
  }
  for (int which = 0; which < 2; ++which) {
    if (count[which] == 0) {
      continue;
    }
    for (int k = 0; k < 3; ++k) {
      mean[which][k] /= static_cast<float>(count[which]);
    }
  }
  for (int i = 0; i < report_.jumpCount; ++i) {
    const int which = report_.jumps[i].caseAb == 'A' ? 0 : 1;
    const float v[3] = {report_.jumps[i].landStdW, report_.jumps[i].landEnergy,
                        report_.jumps[i].landPeaks};
    if (count[which] > 0) {
      for (int k = 0; k < 3; ++k) {
        const float d = v[k] - mean[which][k];
        var[which][k] += d * d;
      }
    }
  }
  for (int which = 0; which < 2; ++which) {
    if (count[which] == 0) {
      continue;
    }
    for (int k = 0; k < 3; ++k) {
      var[which][k] = std::sqrt(var[which][k] / static_cast<float>(count[which]));
    }
  }
  double qSum = 0, qSq = 0, qX = 0, qY = 0, qXY = 0, qX2 = 0;
  double hSum = 0, hSq = 0, hX = 0, hY = 0, hXY = 0, hX2 = 0;
  int qN = 0, hN = 0;
  for (int i = 0; i < report_.jumpCount; ++i) {
    Jump& jump = report_.jumps[i];
    const int which = jump.caseAb == 'A' ? 0 : 1;
    const float v[3] = {jump.landStdW, jump.landEnergy, jump.landPeaks};
    float index = 0;
    if (count[which] > 1) {
      for (int k = 0; k < 3; ++k) {
        if (var[which][k] > 1e-6f) {
          index += (v[k] - mean[which][k]) / var[which][k];
        }
      }
    }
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

float Engine::percentile(float fraction) const {
  if (report_.chatterWindows <= 0) {
    return 0;
  }
  int need = static_cast<int>(std::ceil(fraction * report_.chatterWindows));
  if (need < 1) {
    need = 1;
  }
  int cum = 0;
  for (int i = 0; i < kChatterBins; ++i) {
    cum += report_.chatterHist[i];
    if (cum >= need) {
      return (static_cast<float>(i) + 0.5f) * kChatterBinWidth;
    }
  }
  return kChatterBins * kChatterBinWidth;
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
  if (report_.activeS > 1.f && report_.pushes > 0) {
    report_.pushPerMin = report_.pushes * 60.f / report_.activeS;
  }
  report_.chatterMedian = percentile(0.5f);
  report_.chatterP25 = percentile(0.25f);
  report_.chatterP75 = percentile(0.75f);
  score();
  report_.closed = true;
  finished_ = true;
}

int reportWriteJson(const Report& report, char* dest, int capacity) {
  JsonBuf buf{dest, capacity, 0, false};
  buf.add("{\"closed\":%s,\"active_s\":%.2f,\"still_s\":%.2f,\"bias\":[%.2f,%.2f,%.2f],",
          report.closed ? "true" : "false", report.activeS, report.stillS, report.biasX, report.biasY,
          report.biasZ);
  buf.add("\"pushes\":%d,\"push_per_min\":%.1f,\"push_last_per_min\":%.1f,", report.pushes,
          report.pushPerMin, report.pushLastPerMin);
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
        "%s{\"t\":%.2f,\"case\":\"%c\",\"flight_s\":%.3f,\"height_cm\":%.1f,\"height_ok\":%s,"
        "\"turns\":%.2f,\"turns_pre\":%.2f,\"sat\":%s,\"land_std_w\":%.2f,\"land_energy\":%.4f,"
        "\"land_peaks\":%.0f,\"land_index\":%.2f}",
        i ? "," : "", jump.t, jump.caseAb, jump.flight, jump.heightCm, jump.heightOk ? "true" : "false",
        jump.turns, jump.turnsPre, jump.saturated ? "true" : "false", jump.landStdW, jump.landEnergy,
        jump.landPeaks, jump.landIndex);
  }
  buf.add("],\"chatter\":{\"windows\":%d,\"median\":%.4f,\"p25\":%.4f,\"p75\":%.4f,\"hist\":[",
          report.chatterWindows, report.chatterMedian, report.chatterP25, report.chatterP75);
  for (int i = 0; i < kChatterBins; ++i) {
    buf.add("%s%u", i ? "," : "", static_cast<unsigned>(report.chatterHist[i]));
  }
  buf.add("]},");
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
