// One training run the way the sensor board runs it on the ice, on the
// computer, with the firmware's own tap detector and metrics engine. Besides
// the final report it prints what the page would see live: the summary the
// board publishes every 0.4 s and each event at the sample it is confirmed.
//
//   live_replay <raw 500 Hz int16 file> <wait 0|1> <tapend 0|1> <sid>
//     wait=1    the training starts after three toe taps (Start on the page)
//     tapend=1  three more toe taps end it, as on the board
//
// Output, one line each (samples count from the start of the log):
//   START <log sample>                    the training starts here
//   SNAP <log sample> <summary json>      the live summary (/report)
//   EV <log sample> <event json>          an event confirmed (/events)
//   END <log sample> taps|eof
//   FULL <report json>                    the full report (report.json)
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "icesense/engine.h"
#include "icesense/tap.h"

namespace {

constexpr int kSnapEvery = 200;  // 0.4 s at 500 Hz, as publishLive on the board

icesense::Engine gEngine;  // large: keep it off the stack
std::vector<icesense::Event> gEvents;

void drain(long at) {
  icesense::Event event;
  while (gEngine.takeEvent(event)) {
    gEvents.push_back(event);
    char one[512];
    if (icesense::eventWriteJson(event, true, one, sizeof(one)) >= 0) {
      std::printf("EV %ld %s\n", at, one);
    }
  }
}

void snap(long at, uint32_t sid) {
  char json[4096];
  if (icesense::reportWriteJson(gEngine.report(), sid, static_cast<int>(gEvents.size()), json, sizeof(json)) >= 0) {
    std::printf("SNAP %ld %s\n", at, json);
  }
}

// Same as writeFullReport on the M7: the summary, then the events by kind.
void full(uint32_t sid) {
  char json[4096];
  const int n = icesense::reportWriteJson(gEngine.report(), sid, static_cast<int>(gEvents.size()), json, sizeof(json));
  if (n <= 0) {
    return;
  }
  std::string out(json, static_cast<size_t>(n));
  while (!out.empty() && out.back() != '}') {
    out.pop_back();
  }
  out.pop_back();
  const char* names[4] = {"pauses", "spins", "jumps", "falls"};
  for (int kind = 1; kind <= 4; ++kind) {
    out += ",\"";
    out += names[kind - 1];
    out += "\":[";
    bool first = true;
    for (const icesense::Event& event : gEvents) {
      if (static_cast<int>(event.kind) != kind) {
        continue;
      }
      char one[512];
      if (icesense::eventWriteJson(event, false, one, sizeof(one)) < 0) {
        continue;
      }
      if (!first) {
        out += ",";
      }
      out += one;
      first = false;
    }
    out += "]";
  }
  out += "}";
  std::printf("FULL %s\n", out.c_str());
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 5) {
    std::fprintf(stderr, "usage: live_replay <file> <wait 0|1> <tapend 0|1> <sid>\n");
    return 2;
  }
  FILE* file = std::fopen(argv[1], "rb");
  if (!file) {
    std::fprintf(stderr, "cannot open %s\n", argv[1]);
    return 2;
  }
  bool waiting = argv[2][0] == '1';
  const bool tapEnd = argv[3][0] == '1';
  const uint32_t sid = static_cast<uint32_t>(std::atoi(argv[4]));
  icesense::TapDetector taps;
  gEngine.reset();
  long index = 0;
  long fed = 0;
  int16_t raw[6];
  bool ended = false;
  if (!waiting) {
    std::printf("START 0\n");
    snap(0, sid);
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
    ++index;
    if (waiting) {
      if (taps.feed(tap)) {
        taps.reset();
        waiting = false;
        std::printf("START %ld\n", index);
        snap(index, sid);
      }
      continue;
    }
    gEngine.feed(sample);
    ++fed;
    drain(index);
    if (tapEnd && taps.feed(tap)) {
      const int first = gEngine.sampleCount() - 1 - taps.sinceFirst();
      gEngine.dropStridesFrom(first - icesense::TapDetector::kCutMargin);
      ended = true;
      break;
    }
    if (fed % kSnapEvery == 0) {
      snap(index, sid);
    }
  }
  std::fclose(file);
  gEngine.finish();
  drain(index);
  snap(index, sid);
  std::printf("END %ld %s\n", index, ended ? "taps" : "eof");
  full(sid);
  return 0;
}
