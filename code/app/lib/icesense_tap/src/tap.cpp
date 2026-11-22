#include "icesense/tap.h"

#include <cmath>

namespace icesense {

namespace {
// The 20 ms before an impact are the foot swinging down onto the pick.
constexpr int kSwing = 10;
}  // namespace

TapDetector::TapDetector() { reset(); }

void TapDetector::reset() {
  biasX_ = -13.2f;
  biasY_ = -12.2f;
  biasZ_ = -15.0f;
  n_ = 0;
  lastLoud_ = -1000000;
  tapCount_ = 0;
  fired_ = false;
}

void TapDetector::setBias(float x, float y, float z) {
  biasX_ = x;
  biasY_ = y;
  biasZ_ = z;
}

float TapDetector::at(const float* ring, int index) const { return ring[index % kRing]; }

float TapDetector::meanW(int begin, int end) const {
  if (end <= begin) {
    return 0;
  }
  double sum = 0;
  for (int i = begin; i < end; ++i) {
    sum += at(w_, i);
  }
  return static_cast<float>(sum / (end - begin));
}

// No impact and little rotation in [begin, end). False when that stretch is
// not all in the ring, for example right after reset().
bool TapDetector::calm(int begin, int end, float maxW) const {
  if (begin < 0 || begin < n_ - kRing || end > n_ || end <= begin) {
    return false;
  }
  for (int i = begin; i < end; ++i) {
    if (at(a_, i) >= kCalmPeakG) {
      return false;
    }
  }
  return meanW(begin, end) < maxW;
}

void TapDetector::startWith(int index) {
  tapCount_ = 0;
  if (calm(index - kSwing - kCalmN, index - kSwing, kCalmW)) {
    taps_[0] = index;
    tapCount_ = 1;
  }
}

void TapDetector::onImpact(int index) {
  if (tapCount_ == 0 || tapCount_ == 3) {
    startWith(index);
    return;
  }
  const int last = taps_[tapCount_ - 1];
  const int gap = index - last;
  if (gap < kMinGap || gap > kMaxGap) {
    startWith(index);
    return;
  }
  if (tapCount_ == 2) {
    const int first = taps_[1] - taps_[0];
    const float longer = static_cast<float>(gap > first ? gap : first);
    const float shorter = static_cast<float>(gap > first ? first : gap);
    if (longer > kGapRatio * shorter) {
      startWith(index);
      return;
    }
  }
  if (meanW(last + kRingDown, index - kSwing) >= kBetweenW) {
    startWith(index);
    return;
  }
  taps_[tapCount_++] = index;
}

bool TapDetector::feed(const TapSample& sample) {
  if (fired_) {
    return false;
  }
  const float gx = sample.gx - biasX_;
  const float gy = sample.gy - biasY_;
  const float gz = sample.gz - biasZ_;
  const float a = std::sqrt(sample.ax * sample.ax + sample.ay * sample.ay + sample.az * sample.az);
  const float w = std::sqrt(gx * gx + gy * gy + gz * gz);
  const int index = n_;
  a_[index % kRing] = a;
  w_[index % kRing] = w;
  ++n_;

  // One tap rings above 12 g several times: only the first sample after
  // 60 ms without any counts as a new impact.
  if (a >= kImpactG) {
    if (index - lastLoud_ > kRingDown) {
      onImpact(index);
    }
    lastLoud_ = index;
  }

  if (tapCount_ == 3 && index == taps_[2] + kRingDown + kCalmN - 1) {
    if (calm(taps_[2] + kRingDown, index + 1, kCalmW)) {
      fired_ = true;
      return true;
    }
    tapCount_ = 0;
  }
  return false;
}

}  // namespace icesense
