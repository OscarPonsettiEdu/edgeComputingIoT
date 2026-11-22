// Runs one training the way the board does, on the computer: the tap detector
// and the metrics engine of the firmware on a raw stream of int16 samples
// (ax ay az gx gy gz, 500 Hz, no header). Built and run by check_taps.py.
//
//   training_sim <file> <wait> <tapend>
//     wait=1    nothing reaches the metrics before three toe taps (Start on the page)
//     tapend=1  three more toe taps end the training
//
// Prints START <sample>, one EV <kind> <t_s> per event (t from the start of
// the training), END <sample> when taps end it or EOF <sample>, then COUNTS.
#include <cstdint>
#include <cstdio>

#include "icesense/engine.h"
#include "icesense/tap.h"

namespace {

const char* kindName(icesense::EventKind kind) {
  switch (kind) {
    case icesense::EventKind::Pause: return "pause";
    case icesense::EventKind::Spin: return "spin";
    case icesense::EventKind::Jump: return "jump";
    case icesense::EventKind::Fall: return "fall";
  }
  return "?";
}

void drain(icesense::Engine& engine) {
  icesense::Event event;
  while (engine.takeEvent(event)) {
    float t = 0;
    switch (event.kind) {
      case icesense::EventKind::Pause: t = event.pause.t; break;
      case icesense::EventKind::Spin: t = event.spin.t; break;
      case icesense::EventKind::Jump: t = event.jump.t; break;
      case icesense::EventKind::Fall: t = event.fall.t; break;
    }
    std::printf("EV %s %.2f\n", kindName(event.kind), t);
  }
}

}  // namespace

static icesense::Engine gEngine;  // large: keep it off the stack

int main(int argc, char** argv) {
  if (argc != 4) {
    std::fprintf(stderr, "usage: training_sim <file> <wait 0|1> <tapend 0|1>\n");
    return 2;
  }
  FILE* file = std::fopen(argv[1], "rb");
  if (!file) {
    std::fprintf(stderr, "cannot open %s\n", argv[1]);
    return 2;
  }
  bool waiting = argv[2][0] == '1';
  const bool tapEnd = argv[3][0] == '1';
  icesense::TapDetector taps;
  gEngine.reset();
  long index = 0;
  int16_t raw[6];
  bool ended = false;
  if (!waiting) {
    std::printf("START 0\n");
  }
  while (!ended && std::fread(raw, sizeof(int16_t), 6, file) == 6) {
    icesense::Sample sample;
    sample.ax = raw[0] / 2048.f;
    sample.ay = raw[1] / 2048.f;
    sample.az = raw[2] / 2048.f;
    sample.gx = raw[3] / 16.384f;
    sample.gy = raw[4] / 16.384f;
    sample.gz = raw[5] / 16.384f;
    sample.gyroSat = raw[3] >= 32767 || raw[3] <= -32767 || raw[4] >= 32767 || raw[4] <= -32767 ||
                     raw[5] >= 32767 || raw[5] <= -32767;
    const icesense::TapSample tap{sample.ax, sample.ay, sample.az, sample.gx, sample.gy, sample.gz};
    if (waiting) {
      if (taps.feed(tap)) {
        taps.reset();
        waiting = false;
        std::printf("START %ld\n", index + 1);
      }
      ++index;
      continue;
    }
    gEngine.feed(sample);
    drain(gEngine);
    if (tapEnd && taps.feed(tap)) {
      // Same cut as the firmware: the strides confirmed from the first tap on go.
      const int first = gEngine.sampleCount() - 1 - taps.sinceFirst();
      gEngine.dropStridesFrom(first - icesense::TapDetector::kCutMargin);
      std::printf("END %ld\n", index + 1);
      ended = true;
    }
    ++index;
  }
  std::fclose(file);
  if (!ended) {
    std::printf("EOF %ld\n", index);
  }
  gEngine.finish();
  drain(gEngine);
  const icesense::Report& r = gEngine.report();
  std::printf("COUNTS jumps=%d spins=%d falls=%d pauses=%d strides=%d dur=%.2f\n", r.jumpCount, r.spinCount,
              r.fallCount, r.pauseCount, r.strides, r.durationS);
  return 0;
}
