#include "../Core/Core.h"
#include "../Core/Reference.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
int main(int argc, char **) {
  int iterations = argc > 1 ? 2000 : 100;
  assert(!worldCreate(17, NAN));
  assert(!worldCreate(17, INFINITY));
  assert(!worldCreate(17, -1));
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
  assert(!sceneAvailable(6));
  assert(discover(1u << 6, nullptr, 0, nullptr, 0, 1).kind == 0);
  std::vector<Scene> history;
  for (int k : {0, 16, 17, 18}) {
    Scene s = discover(1u << k, nullptr, 0, nullptr, 0, 567);
    assert(s.kind == k && std::isfinite(s.score));
    int n = worldSize(k);
    if (n) {
      World *w = worldCreate(k, s.seed);
      std::vector<unsigned char> start;
      for (int i = 0; i < iterations; i++) {
        auto p = worldStep(w, 0.05f);
        if (!i)
          start.assign(p, p + n * n);
        if (i % 50 == 0)
          assert(worldFinite(w));
        if (i == iterations - 1) {
          assert(worldFinite(w));
          assert(*std::max_element(p, p + n * n) > 40);
          assert(!std::equal(start.begin(), start.end(), p));
        }
      }
      worldFree(w);
    } else
      for (int i = 0; i < 4000; i++) {
        float v = sampleArt(k, i % 100 * 0.016f - 0.8f, i / 100 * 0.025f - 0.5f,
                            i * 0.2f, s.seed);
        assert(std::isfinite(v) && v >= -0.1f && v <= 1.1f);
      }
    printf("%s %.2f\n", sceneName(k), s.score);
    Scene a =
        discover(BLOOM_MASK, history.data(), history.size(), nullptr, 0, k);
    assert(sceneAvailable(a.kind));
    for (int i = std::max(0, int(history.size()) - 3); i < int(history.size());
         i++)
      assert(history[i].kind != a.kind);
    history.push_back(a);
  }
}
