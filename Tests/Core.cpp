#include "../Core/Core.h"
#include "../Core/Reference.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
int main(int argc, char **) {
  for (int k = 0; k < 20; k++)
    assert(bool(sceneAvailable(k)) == (k == 0 || k == 1 || k == 4));
  assert(!Reference::escapes(0, 0) && !Reference::escapes(-1, 0) &&
         Reference::escapes(1, 1));
  for (int i = 0; i < 80; i++) {
    Reference r(i / 80.f);
    assert(!Reference::escapes(r.real, r.imag));
    for (auto p : r.orbit)
      assert(std::isfinite(p.x) && std::isfinite(p.y) &&
             p.x * p.x + p.y * p.y < 4.001f);
  }
  assert(sampleArt(0, 0, -0.13f / 2.3f, 0, 0) < 0.04f);
  assert(sampleArt(0, 2, 0, 0, 0) > 0.04f);
  // At zero time and seed the cubic is z^3-1 and the scale is 2.16.
  assert(sampleArt(4, 0, 0, 0, 0) == 0);
  assert(fabs(sampleArt(4, 1.f / 2.16f, 0, 0, 0) - 0.11f) < 1.e-5f);
  assert(fabs(sampleArt(4, -0.5f / 2.16f, 0.8660254f / 2.16f, 0, 0) -
              0.11f * 0.68f) < 1.e-5f);
  assert(fabs(sampleArt(4, -0.5f / 2.16f, -0.8660254f / 2.16f, 0, 0) -
              0.11f * 0.43f) < 1.e-5f);
  assert(!sceneAvailable(6) && !sceneAvailable(18));
  assert(discover(1u << 6, nullptr, 0, nullptr, 0, 1).kind == 0);
  // A centered quadratic Julia set is invariant under z -> -z.
  for (float seed : {.07f, .32f, .57f, .7366667f, .98f}) {
    float motion = 0, step = 0;
    for (int y = 0; y < 60; y++)
      for (int x = 0; x < 96; x++) {
        float u = (x - 48) / 60.f, v = (y - 30) / 60.f;
        auto sample = [&](float t) { return sampleArt(1, u, v, t, seed); };
        float a = sample(0);
        assert(a == sampleArt(1, -u, -v, 0, seed));
        step += fabs(a - sample(1.f / 24.f));
        motion += fabs(a - sample(30));
      }
    assert(motion > 5 && step < motion * .1f);
    assert(sampleArt(1, 0.8f, 0.45f, 0, seed) < .2f);
    assert(sampleArt(1, 0.8f, 0.45f, 300, seed) < .2f);
  }
  std::vector<Scene> history;
  for (int k : {0, 4, 1}) {
    Scene s = discover(1u << k, nullptr, 0, nullptr, 0, 567);
    assert(s.kind == k && std::isfinite(s.score));
    for (int i = 0; i < (argc > 1 ? 80000 : 4000); i++) {
      float v = sampleArt(k, i % 100 * 0.016f - 0.8f, i / 100 * 0.025f - 0.5f,
                          i * 0.2f, s.seed);
      assert(std::isfinite(v) && v >= -0.1f && v <= 1.1f);
    }
    printf("%s %.2f\n", sceneName(k), s.score);
    Scene a =
        discover(BLOOM_MASK, history.data(), history.size(), nullptr, 0, k);
    assert(sceneAvailable(a.kind));
    for (int i = std::max(0, int(history.size()) - 2); i < int(history.size());
         i++)
      assert(history[i].kind != a.kind);
    history.push_back(a);
  }
}
