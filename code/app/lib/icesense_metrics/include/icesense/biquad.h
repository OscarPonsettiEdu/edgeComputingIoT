#pragma once

namespace icesense {

struct Biquad {
  float b0 = 0;
  float b1 = 0;
  float b2 = 0;
  float a1 = 0;
  float a2 = 0;
  float x1 = 0;
  float x2 = 0;
  float y1 = 0;
  float y2 = 0;

  void set(float nb0, float nb1, float nb2, float na1, float na2) {
    b0 = nb0;
    b1 = nb1;
    b2 = nb2;
    a1 = na1;
    a2 = na2;
  }

  void reset() {
    x1 = x2 = y1 = y2 = 0;
  }

  float step(float x) {
    const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1;
    x1 = x;
    y2 = y1;
    y1 = y;
    return y;
  }
};

}  // namespace icesense
