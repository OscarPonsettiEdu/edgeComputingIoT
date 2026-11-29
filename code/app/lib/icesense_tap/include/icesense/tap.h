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

// Three toe taps at 500 Hz. Each tap is an impact of at least 12 g; on the
// real logs it saturates the 16 g range and rings for about 30 ms, so one tap
// gives several peaks and the 60 ms after an impact are ignored. The taps are
// 0.3 to 0.9 s apart with a steady rhythm. Before the first one the skate has
// no other impact for 0.5 s, between them it barely turns, and after the
// third it stays calm for 0.5 s. A fourth impact in that half second cancels
// the sequence. Pushes, jumps, spins, falls and toe stops do not match.
// Checked on log/firstRealLog: the taps at 36.1 s of session3/"session 1-2.bin"
// (confirmed on video), at 10.7 s of session1 and at 33.6 s of session2, and
// nothing else in about 17 minutes of skating.
class TapDetector {
 public:
  TapDetector();
  void reset();
  void setBias(float x, float y, float z);
  // True once, half a second after the third tap. reset() arms it again.
  bool feed(const TapSample& sample);
  // Samples fed since the third tap of the last sequence that fired.
  int sinceFire() const { return fired_ ? n_ - 1 - taps_[2] : -1; }
  // Samples fed since the first tap of the last sequence that fired.
  int sinceFirst() const { return fired_ ? n_ - 1 - taps_[0] : -1; }
  // The pushes can peak a little before the impact of the first tap.
  static constexpr int kCutMargin = 50;  // 0.1 s

  static constexpr int kRateHz = 500;

 private:
  float at(const float* ring, int index) const;
  bool calm(int begin, int end, float maxW) const;
  float meanW(int begin, int end) const;
  void onImpact(int index);
  void startWith(int index);

  static constexpr int kRing = 512;           // about 1 s
  static constexpr float kImpactG = 12.f;
  static constexpr int kRingDown = 30;        // 60 ms of ringing after an impact
  static constexpr int kMinGap = 150;         // 0.3 s
  static constexpr int kMaxGap = 450;         // 0.9 s
  static constexpr float kGapRatio = 1.4f;    // longer gap / shorter gap
  static constexpr int kCalmN = 250;          // 0.5 s before the first, after the third
  static constexpr float kCalmPeakG = 6.f;    // no impact in a calm window
  static constexpr float kCalmW = 200.f;      // dps, mean, bias removed; real taps 20-91
  // dps, mean. Real taps 82-107 (bench session 31 too); the closest non-taps
  // are skating at 75.1 s of session2 (153) and floor hops of session 31
  // (151). 130 is the middle.
  static constexpr float kBetweenW = 130.f;

  float biasX_;
  float biasY_;
  float biasZ_;
  float a_[kRing];
  float w_[kRing];
  int n_;
  int lastLoud_;
  int taps_[3];
  int tapCount_;
  bool fired_;
};

}  // namespace icesense
