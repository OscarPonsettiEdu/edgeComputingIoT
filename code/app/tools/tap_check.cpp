// Feeds an ICESLOG1 file to the firmware TapDetector at 500 Hz and prints the
// time of every third tap it accepts. Built and run by check_taps.py.
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "icesense/tap.h"

int main(int argc, char** argv) {
  for (int arg = 1; arg < argc; ++arg) {
    FILE* file = std::fopen(argv[arg], "rb");
    if (!file) {
      std::printf("%s\tERR open\n", argv[arg]);
      continue;
    }
    unsigned char header[64];
    if (std::fread(header, 1, 64, file) != 64 || std::memcmp(header, "ICESLOG1", 8) != 0) {
      std::printf("%s\tERR header\n", argv[arg]);
      std::fclose(file);
      continue;
    }
    const int odr = header[12] | (header[13] << 8);
    const int stride = odr / icesense::TapDetector::kRateHz;
    if (stride < 1 || stride * icesense::TapDetector::kRateHz != odr) {
      std::printf("%s\tERR odr %d\n", argv[arg], odr);
      std::fclose(file);
      continue;
    }
    icesense::TapDetector taps;
    int16_t raw[6];
    long index = 0;
    long fed = 0;
    std::printf("%s", argv[arg]);
    while (std::fread(raw, sizeof(int16_t), 6, file) == 6) {
      if (index++ % stride != 0) {
        continue;
      }
      const icesense::TapSample sample{raw[0] / 2048.f, raw[1] / 2048.f, raw[2] / 2048.f,
                                       raw[3] / 16.384f, raw[4] / 16.384f, raw[5] / 16.384f};
      ++fed;
      if (taps.feed(sample)) {
        const double third = static_cast<double>(fed - 1 - taps.sinceFire()) / icesense::TapDetector::kRateHz;
        std::printf("\t%.2f", third);
        taps.reset();
      }
    }
    std::printf("\n");
    std::fclose(file);
  }
  return 0;
}
