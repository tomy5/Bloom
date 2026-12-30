#include "Core.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>
using namespace std;
using float2 = float __attribute__((ext_vector_type(2)));
using float3 = float __attribute__((ext_vector_type(3)));
static float dot(float2 a, float2 b) { return a.x * b.x + a.y * b.y; }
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
  return k >= 0 && k < 20 && (BLOOM_MASK & (1u << k));
}
const char *sceneName(int k) {
  switch (k) {
  case 0:
    return "Mandelbrot";
  case 1:
    return "Julia";
  case 4:
    return "Newton";
  default:
    return "";
  }
}
// A compact 8x8 average hash, plus bounded preferences for detail and contrast.
static Scene evaluate(int k, float seed) {
  Scene s{k, seed, 0, 0};
  float blocks[64] = {}, prev[32] = {};
  float mean = 0, squares = 0, edge = 0;
  for (int j = 0; j < 32; j++)
    for (int i = 0; i < 32; i++) {
      float x = (i + 0.5f) / 32 - 0.5f, y = (j + 0.5f) / 32 - 0.5f;
      float v = art(float2{x * 1.6f, y}, k, 0, seed);
      if (!isfinite(v))
        v = 0;
      if (j)
        edge += abs(v - prev[i]);
      prev[i] = v;
      mean += v;
      squares += v * v;
      blocks[j / 4 * 8 + i / 4] += v;
    }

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
  for (int k = 0; k < 20; k++)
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
