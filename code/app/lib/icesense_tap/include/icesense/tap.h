#pragma once

namespace icesense {

struct TapSample {
  float ax;
  float ay;
  float az;
  float gx;
  float gy;
  float gz;
};

// Three impacts above about 12 g, 0.3 to 0.8 s apart, while the skate is still
// for about 1 s before the first and after the last. A glide into three toe
// stops does not match the still check, so it does not end the training.
class TapDetector {
 public:
  TapDetector();
  void reset();
  void setBias(float x, float y, float z);
  // True once, when the third tap has been followed by a second of stillness.
  bool feed(const TapSample& sample);

 private:
  bool still(int begin, int end) const;
  float at(const float* ring, int index) const;
  bool pushTap(int index);

  static constexpr int kRing = 700;
  static constexpr float kImpactG = 12.f;
  static constexpr int kMinGap = 150;   // 0.3 s
  static constexpr int kMaxGap = 400;   // 0.8 s
  static constexpr int kStillN = 500;   // 1 s
  static constexpr int kMargin = 25;    // 50 ms ignored around the impact
  static constexpr float kStillStd = 0.05f;
  static constexpr float kStillW = 40.f;
  static constexpr float kBetweenW = 80.f;

  float biasX_;
  float biasY_;
  float biasZ_;
  float a_[kRing];
  float w_[kRing];
  int pos_;
  int count_;
  int n_;
  float prevA_;
  float prev2A_;
  int taps_[3];
  int tapCount_;
  bool armed_;
  bool fired_;
};

}  // namespace icesense
