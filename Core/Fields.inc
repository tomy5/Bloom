// Compiled as Metal, HLSL and Clang C++ (small scouting previews).
#ifndef BLOOM_CPU
// Interpolate adjacent mineral tones with soft transitions.
float3 mandelColor(float v, float seconds, float natural, float3 low,
                   float3 mid, float3 high) {
  float3 fixedTone = low + (mid - low) * smoothstep(0.f, 0.60f, v);
  fixedTone += (high - fixedTone) * smoothstep(0.52f, 0.96f, v);
  if (natural < 0.5f)
    return fixedTone;
  float drift = sin(0.033f * seconds);
  float x = v + 0.24f * drift * v * (1.f - v);
  float3 rgb = float3(0.012f, 0.014f, 0.052f);
  rgb += (float3(0.14f, 0.075f, 0.36f) - rgb) * smoothstep(0.f, 0.23f, x);
  rgb += (float3(0.13f, 0.32f, 0.74f) - rgb) * smoothstep(0.17f, 0.40f, x);
  rgb += (float3(0.035f, 0.76f, 0.74f) - rgb) * smoothstep(0.34f, 0.59f, x);
  rgb += (float3(1.f, 0.53f, 0.36f) - rgb) * smoothstep(0.54f, 0.76f, x);
  rgb += (float3(1.f, 0.89f, 0.57f) - rgb) * smoothstep(0.72f, 0.90f, x);
  rgb += (float3(1.f, 0.98f, 0.90f) - rgb) * smoothstep(0.87f, 0.99f, x);
  return rgb * 0.87f + fixedTone * 0.13f;
}
#endif

float2 newtonMul(float2 a, float2 b) {
  return float2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x);
}

// Newton iteration on (z-a)(z-b)(z-c). Each channel represents one basin.
float3 newtonBasin(float2 z, float2 a, float2 b, float2 c) {
  for (int i = 0; i < 40; ++i) {
    float2 u = z - a, v = z - b, w = z - c;
    float da = dot(u, u), db = dot(v, v), dc = dot(w, w);
    float d = min(da, min(db, dc));
    if (d < 1.e-5f) {
      // Near a simple root the number of accurate digits doubles per step.
      float n = max(0.f, float(i) - log2(-log(max(d, 1.e-14f)) / 11.512925f));
      float light = 0.11f + 0.89f * (1.f - exp(-0.099f * n)) *
                                (0.78f + 0.22f * cos(1.65f * n));
      if (d == da)
        return float3(light, 0.f, 0.f);
      if (d == db)
        return float3(0.f, light, 0.f);
      return float3(0.f, 0.f, light);
    }
    float2 uv = newtonMul(u, v);
    float2 df = uv + newtonMul(u + v, w);
    float denom = dot(df, df);
    if (denom < 1.e-13f || denom > 1.e25f)
      break;
    z -= newtonMul(newtonMul(uv, w), float2(df.x, -df.y)) / denom;
  }
  return float3(0.f, 0.f, 0.f);
}
float3 newtonField(float2 p, float t, float seed) {
  float phase = 6.2831853f * seed;
  float angle = phase + t * 0.023f;
  float2 z = newtonMul(p, float2(cos(angle), sin(angle))) *
             (1.62f + 0.54f * cos(phase + t * 0.043f));
  float2 a = float2(1.f + 0.19f * sin(phase + t * 0.061f),
                    0.3f * sin(phase + t * 0.049f));
  float2 b = float2(-0.5f + 0.26f * sin(phase * 2.f - t * 0.053f),
                    0.8660254f + 0.16f * sin(phase + t * 0.071f));
  float2 c = float2(-0.5f + 0.21f * sin(phase + t * 0.037f),
                    -0.8660254f + 0.2f * sin(phase * 3.f - t * 0.041f));
  return newtonBasin(z, a, b, c);
}
#ifndef BLOOM_CPU
// Extra subpixel samples along slow-converging filaments.
float3 newtonFiltered(float2 p, float t, float seed, float pixelSize) {
  float3 w = newtonField(p, t, seed);
  if (w.x + w.y + w.z < 0.49f)
    return w;
  float2 d = float2(0.32f, 0.16f) * pixelSize;
  float2 e = float2(-d.y, d.x);
  return (w + newtonField(p + d, t, seed) + newtonField(p - d, t, seed) +
          newtonField(p + e, t, seed) + newtonField(p - e, t, seed)) *
         0.2f;
}
float3 newtonColor(float3 w, float natural, float3 low, float3 mid,
                   float3 high) {
  float l = w.x + w.y + w.z;
  float3 base = w.x * float3(0.04f, 0.86f, 0.99f) +
                w.y * float3(0.64f, 0.32f, 1.f) +
                w.z * float3(1.f, 0.45f, 0.19f);
  float3 themed = mid * (w.x + 0.5f * w.y) + high * (w.z + 0.5f * w.y);
  float3 glow = natural * float3(0.88f, 0.96f, 1.f) + (1.f - natural) * high;
  return low * 0.3f +
         (natural * base + (1.f - natural) * themed) * (0.43f + l * 0.76f) +
         glow * (0.53f * smoothstep(0.6f, 1.f, l));
}
#endif

// Keep the image plane fixed. Move c near the main cardioid or the period-2
// bulb.
float2 juliaParameter(float t, float seed) {
  float phase = 6.2831853f * seed;
  float u = phase + t * .018f, v = phase * 3.f + t * .013f;
  if (seed < .5f) {
    float theta = 2.40f + .10f * sin(u) + .045f * cos(v);
    float2 m = (.971f + .028f * sin(v)) * float2(cos(theta), sin(theta));
    return .5f * m - .25f * newtonMul(m, m);
  }
  float theta = .45f + .18f * sin(u) + .06f * sin(v);
  return float2(-1.f, 0.f) +
         (.246f + .0045f * sin(v)) * float2(cos(theta), sin(theta));
}

float juliaValue(float2 z, float2 c) {
  float nearest = dot(z, z);
  for (int i = 0; i < 128; i++) {
    z = newtonMul(z, z) + c;
    float r = dot(z, z);
    nearest = min(nearest, r);
    if (r > 64.f) {
      float n = max(0.f, float(i) + 2.f - log2(.5f * log(r)));
      float x = log(1.f + n);
      float glow =
          (1.f - exp(-.112f * n)) * (.73f + .27f * cos(5.3f * x + .7f));
      float fade = min(1.f, max(0.f, (128.f - n) / 18.f));
      return glow * fade + .26f * exp(-12.f * nearest) * (1.f - fade);
    }
  }
  return .26f * exp(-12.f * nearest);
}

#ifndef BLOOM_CPU
float juliaFiltered(float2 p, float ratio, float pixel, float t, float seed) {
  float2 z = ratio < 1.f ? float2(p.y - .085f, -p.x) * 4.18f : p * 2.15f;
  float2 c = juliaParameter(t, seed);
  float l = juliaValue(z, c);
  if (l < .32f)
    return l;
  float2 d = float2(.31f, .15f) * pixel * (ratio < 1.f ? 4.18f : 2.15f);
  float2 e = float2(-d.y, d.x);
  return (l + juliaValue(z + d, c) + juliaValue(z - d, c) +
          juliaValue(z + e, c) + juliaValue(z - e, c)) *
         .2f;
}

float3 juliaColor(float l, float t, float seed, float natural, float3 low,
                  float3 mid, float3 high) {
  if (natural < .5f) {
    float3 base = low + (mid - low) * smoothstep(0.f, .47f, l);
    return base + (high - base) * smoothstep(.4f, .92f, l);
  }
  float a = .5f + .5f * sin(.024f * t + 6.2831853f * seed);
  float3 dusk = float3(.155f, .095f, .365f) + a * float3(-.09f, .09f, .04f);
  float3 sea = float3(.12f, .79f, .80f) + a * float3(.54f, -.4f, .08f);
  float3 rgb = float3(.009f, .018f, .063f);
  rgb += (dusk - rgb) * smoothstep(.035f, .28f, l);
  rgb += (sea - rgb) * smoothstep(.21f, .47f, l);
  rgb += (float3(1.f, .46f, .39f) - rgb) * smoothstep(.51f, .72f, l);
  rgb += (float3(1.f, .86f, .57f) - rgb) * smoothstep(.68f, .85f, l);
  return rgb + (float3(.99f, .99f, .94f) - rgb) * smoothstep(.8f, 1.f, l);
}
#endif

float art(float2 p, int k, float t, float seed) {
#ifdef BLOOM_CPU
  if (k == 1)
    return juliaValue(p * 2.15f, juliaParameter(t, seed));
  if (k == 4) {
    float3 w = newtonField(p, t, seed);
    return w.x + 0.68f * w.y + 0.43f * w.z;
  }
#endif
  float a = seed * 6.2831853f + t * 0.036f;
  float2 c = p * (2.3f * exp(-0.03719f * t)) + float2(-0.74f, 0.13f);
  float2 z = float2(0.f, 0.f);
  for (int i = 0; i < 144; i++) {
    z = float2(z.x * z.x - z.y * z.y, 2.f * z.x * z.y) + c;
    float r = dot(z, z);
    if (r > 64.f) {
      float n = float(i) + 2.f - log2(0.5f * log(r));
      return 0.46f + 0.28f * cos(2.9f * log(1.f + n) + a) +
             0.18f * cos(0.43f * n + a * 0.3f);
    }
  }
  return 0.035f;
}
