#include "Core.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>
using namespace std;
using float2 = float __attribute__((ext_vector_type(2)));
using float3 = float __attribute__((ext_vector_type(3)));
static float dot(float2 a, float2 b) { return a.x * b.x + a.y * b.y; }
static float dot(float3 a, float3 b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}
template <class T> static float length(T a) { return sqrt(dot(a, a)); }
static float3 normalize(float3 a) { return a / length(a); }
static float3 cross(float3 a, float3 b) {
  return a.yzx * b.zxy - a.zxy * b.yzx;
}
static float3 clamp(float3 a, float l, float h) {
  return {clamp(a.x, l, h), clamp(a.y, l, h), clamp(a.z, l, h)};
}
static float2 floor(float2 a) { return {floor(a.x), floor(a.y)}; }
static float2 sin(float2 a) { return {sin(a.x), sin(a.y)}; }
static float2 abs(float2 a) { return {abs(a.x), abs(a.y)}; }
#define float2(...)                                                            \
  float2 { __VA_ARGS__ }
#define float3(...)                                                            \
  float3 { __VA_ARGS__ }
#include "Fields.inc"
#undef float2
#undef float3
float sampleArt(int k, float x, float y, float t, float seed) {
  return art(float2{x, y}, k, t, seed);
}
const char *sceneName(int k) {
  static const char *names[] = {
      "Mandelbrot",   "Julia",      "Multibrot",
      "Burning Ship", "Newton",     "Tricorn",
      "Mandelbulb",   "Mandelbox",  "Apollonian Gasket",
      "Lorenz",       "Clifford",   "Peter de Jong",
      "Thomas",       "Lissajous",  "Double Pendulum",
      "Gray-Scott",   "Flow Field", "Fluid",
      "Voronoi",      "Penrose",    "Domain Coloring"};
  return k >= 0 && k < 21 ? names[k] : "";
}
int worldSize(int k) {
  return k == 15 || k == 17 ? 192 : k == 19 || (k >= 9 && k <= 16) ? 768 : 0;
}

struct World {
  int k, n;
  float seed, time = 0, carry = 0;
  bool dirty = true;
  mt19937 rng;
  vector<unsigned char> image;
  vector<float> density, pressure, temp;
  vector<float3> grid, next;
  float3 state = {1, 1, 1};
  vector<float2> particles;
  using Phase = double __attribute__((ext_vector_type(4)));
  Phase angles;
  float random01() { return float(rng()) / 4294967296.f; }
  int idx(int x, int y) const { return ((y + n) % n) * n + (x + n) % n; }
  void spot(float2 point, float weight) {
    auto q = (point + 0.5f) * float(n);
    if (!(q.x >= 0 && q.y >= 0 && q.x < n - 1 && q.y < n - 1))
      return;
    int x = int(q.x), y = int(q.y), i = x + n * y;
    float a = q.x - x, b = q.y - y;
    density[i] += weight * (1 - a) * (1 - b);
    density[i + 1] += weight * a * (1 - b);
    density[i + n] += weight * (1 - a) * b;
    density[i + n + 1] += weight * a * b;
  }
  void line(float2 a, float2 b, float w) {
    int count = 1 + int(length(b - a) * n * 1.25f);
    for (int i = 0; i < count; i++)
      spot(a + (b - a) * (float(i) / count), w);
  }
  // Two Robinson triangle substitution rules, matching arrows by vertex order.
  void tile(int depth, bool blue, float2 a, float2 b, float2 c) {
    if (!depth) {
      line(a, b, blue ? 1.1f : 0.5f);
      line(a, c, blue ? 1.1f : 0.5f);
      return;
    }
    constexpr float g = 0.618033989f;
    if (!blue) {
      auto p = a + (b - a) * g;
      tile(depth - 1, false, c, p, b);
      tile(depth - 1, true, p, c, a);
    } else {
      auto q = b + (a - b) * g, r = b + (c - b) * g;
      tile(depth - 1, true, r, c, a);
      tile(depth - 1, true, q, r, b);
      tile(depth - 1, false, r, q, a);
    }
  }
  World(int id, float s)
      : k(id), n(worldSize(k)), seed(s), rng(unsigned(s * 1e8f)), image(n * n),
        density(n * n), angles{2 + s, 1.2 + s, 0, 0} {
    if (k == 15 || k == 17) {
      grid.resize(n * n);
      next.resize(n * n);
      pressure.resize(n * n);
      temp.resize(n * n);
      if (k == 15) {
        fill(grid.begin(), grid.end(), float3{1, 0, 0});
        for (int j = 0; j < 65; j++) {
          int x = rng() % n, y = rng() % n;
          for (int a = -4; a <= 4; a++)
            for (int b = -4; b <= 4; b++)
              grid[idx(x + a, y + b)] = {0.45f, 0.35f, 0};
        }
      }
    }
    if (k == 16)
      for (int i = 0; i < 3900; i++)
        particles.push_back(float2{random01(), random01()});
    if (k == 12)
      state = {1.1f, -0.7f, 0.3f + s};
  }
  void reaction() {
    float feed = 0.028f + seed * 0.008f, kill = 0.059f + 0.003f * seed;
    for (int y = 0; y < n; y++)
      for (int x = 0; x < n; x++) {
        int i = y * n + x;
        auto a = grid[i];
        auto lap = grid[idx(x - 1, y)] + grid[idx(x + 1, y)] +
                   grid[idx(x, y - 1)] + grid[idx(x, y + 1)] - 4.f * a;
        float uvv = a.x * a.y * a.y;
        next[i] =
            clamp(a + float3{0.16f * lap.x - uvv + feed * (1 - a.x),
                             0.08f * lap.y + uvv - (feed + kill) * a.y, 0},
                  0, 1);
      }
    grid.swap(next);
  }
  void fluid() {
    // Periodic semi-Lagrangian advection, then project velocity onto a
    // divergence-free field.
    for (int y = 0; y < n; y++)
      for (int x = 0; x < n; x++) {
        int i = y * n + x;
        auto p = float2{float(x), float(y)} - grid[i].xy;
        int a = int(floor(p.x)), b = int(floor(p.y));
        float dx = p.x - a, dy = p.y - b;
        auto flow =
            ((1 - dx) * grid[idx(a, b)] + dx * grid[idx(a + 1, b)]) * (1 - dy) +
            ((1 - dx) * grid[idx(a, b + 1)] + dx * grid[idx(a + 1, b + 1)]) *
                dy;
        flow *= float3{0.995f, 0.995f, 0.989f};
        for (int j = 0; j < 4; j++) {
          float t = time * 0.39f + seed * 6 + j * 1.57f;
          float2 d = float2{float(x), float(y)} -
                     float(n) * (0.5f + 0.32f * float2{sin(t), cos(t * 1.7f)});
          float r = dot(d, d);
          if (r < 360) {
            float w = exp(-r / 90);
            flow += w * float3{-d.y * 0.064f, d.x * 0.064f, 0.108f};
          }
        }
        next[i] = clamp(flow, -6, 6);
      }
    grid.swap(next);
    for (int y = 0; y < n; y++)
      for (int x = 0; x < n; x++) {
        int i = y * n + x;
        density[i] = grid[i].x - grid[idx(x - 1, y)].x + grid[i].y -
                     grid[idx(x, y - 1)].y;
      }
    for (int j = 0; j < 14; j++) {
      for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
          int i = y * n + x;
          temp[i] =
              (pressure[idx(x - 1, y)] + pressure[idx(x + 1, y)] +
               pressure[idx(x, y - 1)] + pressure[idx(x, y + 1)] - density[i]) *
              0.25f;
        }
      pressure.swap(temp);
    }
    for (int y = 0; y < n; y++)
      for (int x = 0; x < n; x++) {
        int i = y * n + x;
        grid[i].xy -= float2{pressure[idx(x + 1, y)], pressure[idx(x, y + 1)]} -
                      pressure[i];
      }
  }
  void pendulum() {
    // Equal masses, equal lengths. Solve the coupled accelerations before
    // integration.
    auto rates = [](Phase q) -> Phase {
      double d = q.x - q.y, c = cos(d), s = sin(d);
      double a = -2 * 9.81 * sin(q.x) - q.w * q.w * s,
             b = -9.81 * sin(q.y) + q.z * q.z * s;
      return Phase{q.z, q.w, (a - b * c) / (2 - c * c),
                   (2 * b - a * c) / (2 - c * c)};
    };
    constexpr double h = 0.001;
    auto a = rates(angles), b = rates(angles + a * (h / 2)),
         c = rates(angles + b * (h / 2)), d = rates(angles + c * h);
    angles += (a + 2 * b + 2 * c + d) * (h / 6);
    double theta = angles.x, phi = angles.y;
    spot({float(sin(theta) + sin(phi)) * 0.232f,
          float(cos(theta) + cos(phi)) * 0.232f},
         2.4f);
  }
  void trace() {
    float a = seed * 6.28f + time * 0.08f;
    if (k != 19)
      for (auto &x : density)
        x *= k == 14 ? 0.993f : 0.93f;
    if (k == 19) {
      fill(density.begin(), density.end(), 0.f);
      for (int i = 0; i < 10; i++) {
        auto b = turn(float2{0.84f, 0}, a * 0.19f + (2 * i - 1) * 0.31415927f);
        auto c = turn(float2{0.84f, 0}, a * 0.19f + (2 * i + 1) * 0.31415927f);
        if (i % 2 == 0)
          swap(b, c);
        tile(6, false, float2{0, 0}, b, c);
      }
    } else if (k == 16) {
      for (auto &p : particles) {
        auto b = p;
        float t =
            sin(8 * p.x + a) + cos(7 * p.y - a) + 0.45f * sin(15 * (p.x + p.y));
        p += 0.0025f * float2{cos(t * 3), sin(t * 3)};
        line(b - 0.5f, p - 0.5f, 0.65f);
        p -= floor(p);
        if (random01() < 0.004f)
          p = {random01(), random01()};
      }
    } else if (k == 14) {
      for (int i = 0; i < 50; i++)
        pendulum();
      double theta = angles.x, phi = angles.y;
      auto joint = float2{float(sin(theta)), float(cos(theta))} * 0.232f;
      spot(joint + float2{float(sin(phi)), float(cos(phi))} * 0.232f, 25.f);
    } else if (k == 13) {
      for (int i = 0; i < 9000; i++) {
        float x = 6.2831853f * i / 9000;
        spot({0.45f * sin((3 + int(seed * 4)) * x + a), 0.43f * sin(5 * x)},
             0.32f);
      }
    } else
      for (int j = 0; j < 6500; j++) {
        float x = state.x, y = state.y, z = state.z;
        float2 q;
        if (k == 10) {
          state = {sin(-1.4f * y) + cos(-1.4f * x) * (1.f + 0.13f * sin(a)),
                   sin(1.6f * x) + 0.7f * cos(1.6f * y), 0};
          q = state.xy * 0.21f;
        } else if (k == 11) {
          state = {sin(1.4f * y) - cos(-2.3f * x),
                   sin(2.4f * x) - cos((1.8f + 0.18f * sin(a)) * y), 0};
          q = state.xy * 0.225f;
        } else {
          auto derivative = [&](float3 p) -> float3 {
            if (k == 9)
              return {10 * (p.y - p.x), p.x * (27.f + seed * 3 - p.z) - p.y,
                      p.x * p.y - 8 * p.z / 3};
            return float3{sin(p.y), sin(p.z), sin(p.x)} -
                   (0.18f + 0.023f * seed) * p;
          };
          float h = k == 9 ? 0.008f : 0.065f;
          state += h * derivative(state + 0.5f * h * derivative(state));
          auto r = turn(float2{x, y}, a * 0.55f);
          q = k == 9 ? float2{r.x, (25 - z)} * 0.016f : float2{r.x, z} * 0.106f;
        }
        spot(q, 0.8f);
      }
  }
  void advance() {
    dirty = true;
    time += 0.05f;
    if (k == 15) {
      for (int j = 0; j < 5; j++)
        reaction();
    } else if (k == 17)
      fluid();
    else
      trace();
  }
  void update(float dt) {
    if (time == 0)
      for (int i = 0; i < (k == 15   ? 42
                           : k == 17 ? 32
                           : k == 14 ? 90
                           : k == 19 ? 1
                                     : 12);
           i++)
        advance();
    if (isfinite(dt))
      carry += clamp(dt, 0.f, 0.3f);
    while (carry >= 0.05f) {
      advance();
      carry -= 0.05f;
    }
    if (!dirty)
      return;
    dirty = false;
    for (int i = 0; i < n * n; i++) {
      float v = k == 15 ? grid[i].y * 2.3f : k == 17 ? grid[i].z : density[i];
      if (k != 15 && k != 17) {
        if (i >= n && i < n * n - n)
          v += 0.35f * (density[i - 1] + density[i + 1] + density[i - n] +
                        density[i + n]);
        v = v / (1.f + v);
      }
      image[i] = isfinite(v) ? uint8_t(clamp(v, 0.f, 1.f) * 255) : 0;
    }
  }
};
World *worldCreate(int k, float s) {
  return worldSize(k) && isfinite(s) && s >= 0 && s <= 1 ? new World(k, s)
                                                         : nullptr;
}
int worldFinite(const World *w) {
  if (!w || !isfinite(dot(w->state, w->state)))
    return 0;
  for (int i = 0; i < 4; i++)
    if (!isfinite(w->angles[i]))
      return 0;
  for (auto x : w->grid)
    if (!isfinite(dot(x, x)))
      return 0;
  for (auto x : w->density)
    if (!isfinite(x))
      return 0;
  return 1;
}
void worldFree(World *w) { delete w; }
const unsigned char *worldStep(World *w, float dt) {
  w->update(dt);
  return w->image.data();
}

// A compact 8x8 average hash, plus bounded preferences for detail and contrast.
static Scene evaluate(int k, float seed) {
  Scene s{k, seed, 0, 0};
  World *w = worldCreate(k, seed);
  if (w)
    w->update(0);
  float blocks[64] = {}, prev[32] = {};
  float mean = 0, squares = 0, edge = 0;
  for (int j = 0; j < 32; j++)
    for (int i = 0; i < 32; i++) {
      float x = (i + 0.5f) / 32 - 0.5f, y = (j + 0.5f) / 32 - 0.5f;
      float v = w ? w->image[(j * w->n / 32) * w->n + i * w->n / 32] / 255.f
                  : art(float2{x * 1.6f, y}, k, 0, seed);
      if (!isfinite(v))
        v = 0;
      if (j)
        edge += abs(v - prev[i]);
      prev[i] = v;
      mean += v;
      squares += v * v;
      blocks[j / 4 * 8 + i / 4] += v;
    }
  delete w;
  mean /= 1024;
  float contrast = sqrt(max(0.f, squares / 1024 - mean * mean));
  for (int i = 0; i < 64; i++)
    if (blocks[i] > 16 * mean)
      s.hash |= uint64_t(1) << i;
  s.score = 1 - abs(contrast - 0.22f) - abs(edge / 1024 - 0.12f) -
            abs(mean - 0.36f) * 0.35f;
  return s;
}
Scene discover(unsigned mask, const Scene *past, int count,
               const Scene *excluded, int bans, uint32_t entropy) {
  mt19937 gen(entropy);
  vector<int> pool;
  for (int k = 0; k < 21; k++)
    if (mask & (1u << k))
      pool.push_back(k);
  if (pool.empty())
    pool.push_back(0);
  int avoid = min(int(pool.size()) - 1, min(count, 12));
  for (int i = 0; i < avoid; i++)
    pool.erase(remove(pool.begin(), pool.end(), past[count - 1 - i].kind),
               pool.end());
  shuffle(pool.begin(), pool.end(), gen);
  Scene winner{-1, 0, -100, 0};
  for (int trial = 0; trial < 4; trial++) {
    int k = pool[trial % pool.size()];
    float seed = 0;
    for (int retry = 0; retry < 24; retry++) {
      seed = generate_canonical<float, 24>(gen);
      if (!bans || none_of(excluded, excluded + bans, [&](Scene avoided) {
            return avoided.kind == k && abs(seed - avoided.seed) < 0.025f;
          }))
        break;
    }
    Scene s = evaluate(k, seed);
    for (int i = 0; i < bans; i++)
      if (excluded[i].kind == k && abs(s.seed - excluded[i].seed) < 0.025f)
        s.score -= 5;
    int nearest = 64;
    for (int i = 0; i < count; i++) {
      if (past[i].kind == k)
        s.score -= 0.07f;
      if (i >= count - 8)
        nearest = min(nearest, __builtin_popcountll(s.hash ^ past[i].hash));
    }
    s.score -= max(0, 18 - nearest) * 0.024f;
    if (s.score > winner.score)
      winner = s;
  }
  return winner;
}
#define P(...) {__VA_ARGS__},
static const float colors[][9] = {
#include "Palette.inc"
};
#undef P
const float *paletteAt(int i) { return colors[i % 6]; }
