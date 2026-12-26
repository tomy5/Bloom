#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// Keep the original IDs so older favorites never change formula.
#define BLOOM_MASK 0x70001u
int sceneAvailable(int kind);
typedef struct {
  int kind;
  float seed;
  float score;
  uint64_t hash;
} Scene;
typedef struct World World;
World *worldCreate(int kind, float seed);
int worldFinite(const World *);
void worldFree(World *);
const unsigned char *worldStep(World *, float dt);
int worldSize(int kind);
Scene discover(unsigned mask, const Scene *past, int count,
               const Scene *excluded, int bans, uint32_t entropy);
float sampleArt(int kind, float x, float y, float t, float seed);
const char *sceneName(int kind);
const float *paletteAt(int i);
#ifdef __cplusplus
}
#endif
