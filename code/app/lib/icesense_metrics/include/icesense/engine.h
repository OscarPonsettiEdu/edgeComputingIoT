#pragma once

#include <stdint.h>

#include "icesense/biquad.h"
#include "icesense/config.h"

namespace icesense {

struct Sample {
  float ax;
  float ay;
  float az;
  float gx;
  float gy;
  float gz;
  bool gyroSat;
};

struct Pause {
  float t;
  float duration;
};

struct Spin {
  float t;
  float duration;
  float wMax;
  float turns;
  float rpm;
  float rpmPeak;
  bool saturated;
};

struct Jump {
  float t;
  char caseAb;
  float flight;
  float heightCm;
  bool heightOk;
  float turns;
  float turnsPre;
  bool saturated;
  float landStdW;
  float landEnergy;
  float landPeaks;
  float landIndex;
};

struct Report {
  float activeS;
  float stillS;
  int pauseCount;
  Pause pauses[kMaxPauses];
  int pushes;
  float pushPerMin;
  float pushLastPerMin;
  int spinCount;
  Spin spins[kMaxSpins];
  int jumpCount;
  Jump jumps[kMaxJumps];
  int chatterWindows;
  float chatterMedian;
  float chatterP25;
  float chatterP75;
  uint16_t chatterHist[kChatterBins];
  float heightMean;
  float heightStd;
  float heightSlope;
  float qualityMean;
  float qualityStd;
  float qualitySlope;
  int heightN;
  int qualityN;
  float biasX;
  float biasY;
  float biasZ;
  bool closed;
};

// Streaming metrics. The object is about 100 KB; keep it in static storage,
// not on a thread stack. feed() is causal. finish() closes open events,
// the landing impact count and the consistency lines.
class Engine {
 public:
  Engine();
  void reset();
  void feed(const Sample& sample);
  void feed(const Sample* samples, int count);
  void finish();
  const Report& report() const { return report_; }
  int sampleCount() const { return n_; }

 private:
  struct Hist {
    float a;
    float w;
    float gx;
    float gy;
    float gz;
    float hp;
    float bp;
    uint8_t sat;
  };
  struct Pending {
    int index;
    float angle;
  };

  void remember(const Hist& hist);
  bool recall(int index, Hist& hist) const;
  void closeWindow();
  void onPush(int index);
  void onImpact(int index);
  void finalizeDue(int index, bool force);
  void emitSpin(int start, int end);
  bool nearSpin(float t) const;
  void describeJump(int impact, Jump& jump) const;
  float envelope(int index) const;
  float smoothW(int index) const;
  void score() ;
  float percentile(float fraction) const;

  Report report_;
  bool finished_;
  int n_;
  float biasX_;
  float biasY_;
  float biasZ_;
  Hist ring_[kHist];

  float ma_[kSpinSmoothN];
  int maPos_;
  int maCount_;
  float maSum_;

  Biquad push_[2];
  Biquad land_[4];
  Biquad hp_[2];
  float prevBp_;
  float prev2Bp_;
  float prevA_;
  float prev2A_;

  int winN_;
  double aSum_;
  double aSq_;
  double wSum_;
  double gxSum_;
  double gySum_;
  double gzSum_;
  int winIndex_;
  int inactive_;
  float pauseStart_;
  bool heldActive_;
  int lastPush_;
  int pushAt_[8];
  int pushAtN_;
  int bucketN_;
  int bucketPushes_;
  int suppressPush_;

  bool inSpin_;
  int spinStart_;
  int spinOn_;
  int spinBelow_;
  float spinWMax_;
  double spinSx_;
  double spinSy_;
  double spinSz_;
  bool spinSat_;

  Pending pending_[kMaxPending];
  int pendingN_;
  int lastImpact_;

  int chatN_;
  double chatSq_;
  float chatWMax_;
};

int reportWriteJson(const Report& report, char* dest, int capacity);

}  // namespace icesense
