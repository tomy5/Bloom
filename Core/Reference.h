#pragma once
#include <cmath>
// Bounded double precision path for D3D11. Bracket the escape-time boundary
// along a seeded ray from a point inside the set.
struct Reference {
  struct Point {
    float x, y, pad0, pad1;
  };
  Point orbit[385] = {};
  double real = 0, imag = 0;
  static bool escapes(double x, double y) {
    double a = 0, b = 0;
    for (int i = 0; i < 384; i++) {
      double u = a * a - b * b + x;
      b = 2 * a * b + y;
      a = u;
      if (a * a + b * b > 4)
        return true;
    }
    return false;
  }
  explicit Reference(float seed) {
    double angle = seed * 6.283185307179586;
    double dx = std::cos(angle), dy = std::sin(angle);
    double lo = 0, hi = 3;
    for (int i = 0; i < 48; i++) {
      double r = (lo + hi) * 0.5;
      if (escapes(-0.52 + dx * r, dy * r))
        hi = r;
      else
        lo = r;
    }
    real = -0.52 + dx * lo;
    imag = dy * lo;
    double a = 0, b = 0;
    for (int i = 1; i <= 384; i++) {
      double u = a * a - b * b + real;
      b = 2 * a * b + imag;
      a = u;
      orbit[i] = {float(a), float(b), 0, 0};
    }
  }
};
