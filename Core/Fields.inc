// Compiled as Metal, HLSL and Clang C++ (small scouting previews).
// A stream function: the field (dPsi/dy,-dPsi/dx) is tangent to its contours.
float streamPhase(float2 p, float t, float seed) {
  float a = t * 0.105f + seed * 6.283185f;
  float x = p.x, y = p.y;
  y += 0.085f * sin(5.f * x + a) + 0.044f * sin(11.f * x - 0.8f * a);
  x += 0.116f * sin(6.4f * y - 0.72f * a) + 0.042f * sin(13.f * y + a);
  y += 0.075f * sin(7.f * x + 1.3f * a);
  x += 0.051f * sin(8.3f * y + 0.78f * a) +
       0.022f * sin(17.3f * y + 4.f * x - a);
  return 82.f * x + 0.45f * sin(4.f * y - a);
}

// Deform a translucent dye sheet by successive area-preserving shears.
float smoke(float2 uv, float clock, float seed, float dye) {
  float a = clock * 0.32f + seed * 6.28f;
  float u = uv.x;
  float x = u, y = uv.y - 0.5f;
  float b = clamp((u - 0.11f) * 1.34f, 0.f, 1.f);
  y += 0.055f * sin(x * 7.f - a) * b + 0.075f * b * dye;
  x += 0.16f * b * sin(10.f * y + a * 0.65f);
  y += b * (0.13f * sin(11.f * x - a) + 0.058f * sin(23.f * x - a * 1.6f));
  x += 0.048f * b * sin(27.f * y - a * 0.8f + 4.f * dye);
  y += 0.045f * b * sin(27.f * x - a * 1.25f);
  x += 0.021f * b * sin(52.f * y + a * 0.55f);
  y += 0.018f * b * sin(52.f * x - a * 1.5f);
  float turbulence = clamp((u - 0.16f) * 1.65f, 0.f, 1.f);
  x += 0.022f * turbulence * sin(46.f * y - a * 1.1f + sin(19.f * x - a));
  y += 0.021f * turbulence * sin(38.f * x - a * 2.f + sin(48.f * y + a));
  float opacity = 0.f;
  for (int i = 0; i < 8; i++) {
    float z = float(i) / 7.f;
    float r = 0.174f * (1.f - 0.72f * b) * (1.f + 0.12f * sin(11.f * x - a));
    float h = y + z * b *
                      (0.22f * sin(15.f * x - a + z * 2.f) +
                       0.042f * cos(39.f * x - 1.6f * a + z * 2.f));
    float dist = abs(h) / r;
    float rim = abs(dist - 1.f);
    float edge = 0.15f * exp(-rim * 40.f) + 0.048f * exp(-rim * 6.f);
    opacity += edge + 0.031f * clamp(1.f - dist, 0.f, 1.f);
  }
  float mouth = (u - 0.11f) / 0.061f;
  float opening = mouth * mouth + y * y / 0.0303f;
  float mask = clamp((u - 0.091f) * 45.f, 0.f, 1.f);
  opacity *= mask * (0.28f + 0.72f * clamp((opening - 0.9f) * 6.f, 0.f, 1.f));
  opacity += (0.15f + 0.19f * mask) * exp(-abs(opening - 1.f) * 25.f) +
             0.065f * clamp(1.f - opening, 0.f, 1.f);
  return clamp(opacity * (1.04f + 1.48f * b) *
                   (1.f - clamp((u - 0.72f) * 4.f, 0.f, 1.f)),
               0.f, 1.f);
}

#ifndef BLOOM_CPU
// Compose at output resolution so subpixel contours do not shimmer on zoom.
float3 atmosphere(float2 uv, float kind, float value, float age, float seed,
                  float3 mid, float3 high, float natural) {
  float3 tint;
  float gain;
  if (kind == 16.f) {
    float width = clamp(fwidth(value), 0.018f, 0.48f);
    float dist = abs(value - floor(value + 0.5f));
    float lineWeight = exp(-dist * dist / (width * width * 0.46f));
    float halo = 0.14f * exp(-dist * dist / (width * width * 6.f));
    gain = (lineWeight + halo) *
           (0.62f + 0.17f * cos(value * 0.34f + uv.y * 5.f - age * 0.17f));
    float blend = 0.5f + 0.5f * sin(8.f * uv.y + value * 0.056f + age * 0.075f +
                                    seed * 5.f);
    tint = float3(0.56f, 0.30f, 0.98f) * (1.f - blend) +
           float3(1.f, 0.69f, 0.33f) * blend;
  } else {
    gain = smoke(uv, age, seed, value);
    float blend =
        smoothstep(0.18f, 0.72f, uv.x + 0.09f * sin(7.f * uv.y + age * 0.1f));
    tint = float3(0.89f, 0.24f, 0.94f) * (1.f - blend) +
           float3(0.12f, 0.64f, 1.f) * blend;
  }
  float3 base = tint * natural + mid * (1.f - natural);
  float highlight = smoothstep(0.32f, 0.98f, gain);
  float3 glow = high * (1.f - natural) + float3(0.9f, 0.94f, 1.f) * natural;
  return float3(0.009f, 0.008f, 0.019f) +
         gain * (base + (glow - base) * highlight * 0.85f);
}
#endif

float art(float2 p, int k, float t, float seed) {
  if (k == 16)
    return 0.5f + 0.5f * cos(6.283185f * streamPhase(p, t, seed));
  float a = seed * 6.2831853f + t * 0.036f;
  if (k == 18) {
    float2 u = p * 6.f + float2(t * 0.055f, seed * 42.f);
    float first = 100.f, second = 100.f;
    for (int i = -2; i <= 2; i++)
      for (int j = -2; j <= 2; j++) {
        float2 g = floor(u) + float2(float(i), float(j));
        float phase = dot(g, float2(71.7f, 33.1f));
        float2 v = g + 0.5f + 0.42f * sin(float2(phase, phase * 1.73f) + a) - u;
        float r = dot(v, v);
        second = min(second, max(first, r));
        first = min(first, r);
      }
    float gap = sqrt(second) - sqrt(first);
    return 0.14f + 0.37f * exp(-first * 4.f) + 0.39f * exp(-gap * 24.f);
  }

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
