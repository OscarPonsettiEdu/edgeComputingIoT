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
  float turns;
  float rpm;
  float rpmPeak;
  bool saturated;
  char type;  // 'U' upright, 'S' sit
};

// Case A: flight, height and turns come from the instrumented skate.
// Case B: that skate was in the air before the takeoff, so flight, height
// and turns are not measured and stay 0. skateAir is stored for both.
struct Jump {
  float t;
  char caseAb;
  char type;  // 'L' loop, 'T' toe loop (case A); 'W' waltz, 'S' salchow (case B)
  float skateAir;
  bool skateAirCapped;  // reached the 1.4 s search limit: a lower bound
  float flight;
  float heightCm;
  bool heightOk;
  float turns;
  float turnsPre;
  bool saturated;
};

struct Fall {
  float t;
};

enum class EventKind : uint8_t { Pause = 1, Spin = 2, Jump = 3, Fall = 4 };

// One finished event. The engine hands each one out once, through takeEvent(),
// and keeps only the totals. The firmware appends the events to flash, so a
// training has no limit on its length or on the number of events.
struct Event {
  EventKind kind;
  union {
    Pause pause;
    Spin spin;
    Jump jump;
    Fall fall;
  };
};

struct Report {
  float durationS;
  float activeS;
  float stillS;
  int pushes;  // pushes of the instrumented skate only, the other skate is not seen
  float pushPerMin;
  // Pushes in each bucket of cadenceS seconds from the start. The last bucket
  // may be shorter: it ends at durationS. Pairs merge when the array is full,
  // so any length fits.
  uint16_t cadence[kMaxCadence];
  int cadenceN;
  float cadenceS;
  // Totals of the whole training, never capped.
  int pauseCount;
  int spinCount;
  int jumpCount;
  int fallCount;
  bool closed;
};

// Streaming metrics. The object is about 100 KB; keep it in static storage,
// not on a thread stack. feed() is causal. finish() closes the open events.
class Engine {
 public:
  Engine();
  void reset();
  void feed(const Sample& sample);
  void feed(const Sample* samples, int count);
  void finish();
  // Three toe taps that end a training also pass the push filter. Call
  // before finish() with the sample of the first tap: the pushes from there
  // on are taken out of the total and of the cadence.
  void dropPushesFrom(int index);
  const Report& report() const { return report_; }
  // The next finished event, oldest first. Call after every feed and after
  // finish(): the outbox holds kOutbox events.
  bool takeEvent(Event& out);
  int sampleCount() const { return n_; }

 private:
  struct Hist {
    float a;
    float w;
    float gx;
    float gy;
    float gz;
    float hp;
    uint8_t sat;
    uint8_t up;  // cos of the tilt from the skate up direction, 0-255
  };
  // An impact waits kJumpDelay for its landing window. Once described it can
  // still wait while a rotation run that may become a spin covers it.
  struct Pending {
    int index;
    float angle;
    float peak;
    bool landing;
    bool described;
    Jump jump;
  };

  void remember(const Hist& hist);
  bool recall(int index, Hist& hist) const;
  void closeWindow();
  void onPush(int index);
  void closeBucket();
  void onImpact(int index);
  void finalizeDue(int index, bool force);
  void emit(const Event& event);
  void emitSpin(int start, int end);
  bool nearSpin(float t) const;
  bool heldBySpinRun(float t) const;
  bool isFall(int impact) const;
  int airtime(int impact, int& land) const;
  void describeJump(int impact, Jump& jump) const;
  float envelope(int index) const;
  float smoothW(int index) const;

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
  double gxSq_;
  double gySq_;
  double gzSq_;

  float lpX_;
  float lpY_;
  float lpZ_;
  float upX_;
  float upY_;
  float upZ_;
  int upN_;
  int winIndex_;
  int inactive_;
  float pauseStart_;
  bool heldActive_;
  int lastPush_;
  // The last pushes, for dropPushesFrom(). Three taps last about 1.5 s.
  static constexpr int kRecentPushes = 8;
  int recentPush_[kRecentPushes];
  int recentPushN_;
  int bucketN_;
  int bucketLen_;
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
  int spinBlockN_;
  double spinTurnSum_;
  bool spinSat_;
  double spinUpSum_;
  int spinUpN_;

  Event outbox_[kOutbox];
  int outHead_;
  int outN_;
  Spin recentSpins_[kRecentSpins];
  int recentN_;

  Pending pending_[kMaxPending];
  int pendingN_;
  int lastImpact_;

};

// The report without the events, plus the training id and the number of
// events stored, for the page to fetch the new ones.
int reportWriteJson(const Report& report, uint32_t sid, int events, char* dest, int capacity);
// One event as a JSON object. withKind adds "k": p, s, j or f.
int eventWriteJson(const Event& event, bool withKind, char* dest, int capacity);

}  // namespace icesense
