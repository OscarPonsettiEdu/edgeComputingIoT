#include "icesense/tap.h"

#include <cmath>

namespace icesense {

TapDetector::TapDetector() { reset(); }

void TapDetector::reset() {
  biasX_ = -13.2f;
  biasY_ = -12.2f;
  biasZ_ = -15.0f;
  pos_ = 0;
  count_ = 0;
  n_ = 0;
  prevA_ = 0;
  prev2A_ = 0;
  tapCount_ = 0;
  armed_ = false;
  fired_ = false;
}

void TapDetector::setBias(float x, float y, float z) {
  biasX_ = x;
  biasY_ = y;
  biasZ_ = z;
}

float TapDetector::at(const float* ring, int index) const {
  const int age = n_ - 1 - index;
  int slot = pos_ - 1 - age;
  while (slot < 0) {
    slot += kRing;
  }
  return ring[slot % kRing];
}

bool TapDetector::still(int begin, int end) const {
  if (begin < 0 || end - begin < kStillN / 2 || end > n_) {
    return false;
  }
  double sum = 0;
  double sumSq = 0;
  double sumW = 0;
  int used = 0;
  for (int i = begin; i < end; ++i) {
    if (i < n_ - count_) {
      return false;
    }
    const float a = at(a_, i);
    const float w = at(w_, i);
    sum += a;
    sumSq += static_cast<double>(a) * a;
    sumW += w;
    ++used;
  }
  if (used < kStillN / 2) {
    return false;
  }
  const double mean = sum / used;
  const double var = sumSq / used - mean * mean;
  const float stdA = static_cast<float>(var > 0 ? std::sqrt(var) : 0);
  const float meanW = static_cast<float>(sumW / used);
  return stdA < kStillStd && meanW < kStillW;
}

bool TapDetector::pushTap(int index) {
  if (tapCount_ == 0) {
    if (!still(index - kStillN - kMargin, index - kMargin)) {
      return false;
    }
    taps_[0] = index;
    tapCount_ = 1;
    return true;
  }
  const int gap = index - taps_[tapCount_ - 1];
  if (gap < kMinGap || gap > kMaxGap) {
    tapCount_ = 0;
    armed_ = false;
    return pushTap(index);
  }
  const int from = taps_[tapCount_ - 1] + kMargin;
  const int to = index - kMargin;
  if (to > from) {
    double sumW = 0;
    int used = 0;
    for (int i = from; i < to; ++i) {
      sumW += at(w_, i);
      ++used;
    }
    if (used > 0 && sumW / used > kBetweenW) {
      tapCount_ = 0;
      armed_ = false;
      return pushTap(index);
    }
  }
  taps_[tapCount_++] = index;
  if (tapCount_ == 3) {
    armed_ = true;
  }
  return true;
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
  a_[pos_] = a;
  w_[pos_] = w;
  pos_ = (pos_ + 1) % kRing;
  if (count_ < kRing) {
    ++count_;
  }
  const int index = n_;
  ++n_;

  const bool peak = prevA_ > prev2A_ && prevA_ >= a && prevA_ >= kImpactG;
  prev2A_ = prevA_;
  prevA_ = a;
  if (peak) {
    const int atIndex = index - 1;
    if (armed_) {
      tapCount_ = 0;
      armed_ = false;
    } else if (tapCount_ < 3) {
      pushTap(atIndex);
    }
  }

  if (!armed_) {
    return false;
  }
  const int since = n_ - 1 - taps_[2];
  if (since > 2 * kStillN) {
    armed_ = false;
    tapCount_ = 0;
    return false;
  }
  if (since >= kStillN && still(n_ - kStillN, n_)) {
    fired_ = true;
    armed_ = false;
    return true;
  }
  return false;
}

}  // namespace icesense
