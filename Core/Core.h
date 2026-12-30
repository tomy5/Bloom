#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// Keep the original IDs so older favorites never change formula.
#define BLOOM_MASK 0x13u
int sceneAvailable(int kind);
typedef struct {
  int kind;
  float seed;
  float score;
  uint64_t hash;
} Scene;
Scene discover(unsigned mask, const Scene *past, int count,
               const Scene *excluded, int bans, uint32_t entropy);
float sampleArt(int kind, float x, float y, float t, float seed);
const char *sceneName(int kind);
const float *paletteAt(int i);
#ifdef __cplusplus
}
#endif
