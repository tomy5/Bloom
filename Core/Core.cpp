#include "Core.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>
using namespace std;
using float2 = float __attribute__((ext_vector_type(2)));
using float3 = float __attribute__((ext_vector_type(3)));
static float dot(float2 a, float2 b) { return a.x * b.x + a.y * b.y; }
static float2 floor(float2 a) { return {floor(a.x), floor(a.y)}; }
static float2 sin(float2 a) { return {sin(a.x), sin(a.y)}; }
#define float2(...)                                                            \
  float2 { __VA_ARGS__ }
#define float3(...)                                                            \
  float3 { __VA_ARGS__ }
#define BLOOM_CPU
#include "Fields.inc"
#undef float2
#undef float3
float sampleArt(int k, float x, float y, float t, float seed) {
  return art(float2{x, y}, k, t, seed);
}
int sceneAvailable(int k) {
  return k >= 0 && k < 19 && (BLOOM_MASK & (1u << k));
}
const char *sceneName(int k) {
  switch (k) {
  case 0:
    return "Mandelbrot";
  case 16:
    return "Flow Field";
  case 17:
    return "Fluid";
  case 18:
    return "Voronoi";
  default:
    return "";
  }
}
int worldSize(int k) { return k == 17 ? 192 : 0; }
struct World {
  static constexpr int n = 192;
  float seed, time = 0, carry = 0;
  vector<unsigned char> image;
  vector<float> density, pressure, temp;
  vector<float3> grid, next;
  int idx(int x, int y) const { return ((y + n) % n) * n + (x + n) % n; }
  World(int, float s)
      : seed(s), image(n * n), density(n * n), pressure(n * n), temp(n * n),
        grid(n * n), next(n * n) {}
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
        next[i] = float3{clamp(flow.x, -6.f, 6.f), clamp(flow.y, -6.f, 6.f),
                         clamp(flow.z, 0.f, 6.f)};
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
  void update(float dt) {
    if (time == 0)
      carry = 1.65f;
    if (isfinite(dt))
      carry += clamp(dt, 0.f, 0.3f);
    if (carry < 0.05f)
      return;
    while (carry >= 0.05f) {
      time += 0.05f;
      fluid();
      carry -= 0.05f;
    }
    for (int i = 0; i < n * n; i++) {
      float d = grid[i].z;
      image[i] = isfinite(d) ? uint8_t(clamp(d, 0.f, 1.f) * 255) : 0;
    }
  }
};
World *worldCreate(int k, float s) {
  return worldSize(k) && isfinite(s) && s >= 0 && s <= 1 ? new World(k, s)
                                                         : nullptr;
}
int worldFinite(const World *w) {
  if (!w)
    return 0;
  for (auto x : w->grid)
    if (!isfinite(x.x) || !isfinite(x.y) || !isfinite(x.z))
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
      float v =
          w ? smoke(float2{x + 0.5f, y + 0.5f}, 0, seed,
                    w->image[(j * w->n / 32) * w->n + i * w->n / 32] / 255.f)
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
  for (int k = 0; k < 19; k++)
    if (sceneAvailable(k) && (mask & (1u << k)))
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
