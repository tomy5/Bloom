// Compiled as Metal, HLSL and Clang C++ (small scouting previews).
float2 product(float2 a, float2 b) {
  return float2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x);
}
float2 turn(float2 p, float a) { return product(p, float2(cos(a), sin(a))); }
float2 quotient(float2 a, float2 b) {
  return product(a, float2(b.x, -b.y)) / max(1e-14f, dot(b, b));
}
float distance3(float3 p, int k) {
  float3 z = p;
  float dr = 1.f, r = 0.f;
  for (int j = 0; j < 10; j++) {
    r = max(length(z), 1e-7f);
    if (r > 8.f)
      break;
    if (k == 6) {
      float a = 8.f * atan2(z.y, z.x),
            b = 8.f * acos(clamp(z.z / r, -1.f, 1.f));
      float r2 = r * r, r7 = r2 * r2 * r2 * r;
      dr = 8.f * r7 * dr + 1.f;
      z = p + r7 * r * float3(sin(b) * cos(a), sin(b) * sin(a), cos(b));
    } else {
      z = 2.f * clamp(z, -1.f, 1.f) - z;
      float s = -1.65f / clamp(dot(z, z), 0.25f, 1.f);
      z = z * s + p;
      dr = dr * abs(s) + 1.f;
    }
  }
  if (k == 6)
    return 0.5f * log(r) * r / dr;
  return length(z) / dr;
}
float solid(float2 p, int k, float a) {
  float3 eye = float3(cos(a), 0.38f + 0.35f * sin(a * 0.7f), sin(a));
  float3 f = -normalize(eye),
         right = normalize(cross(f, float3(0.f, 1.f, 0.f)));
  float3 ray = normalize(f * 1.48f + right * p.x + cross(right, f) * p.y);
  eye = -f * (k == 6 ? 3.7f : 12.6f);
  float travel = 0.f, epsilon = k == 6 ? 0.0014f : 0.004f;
  for (int j = 0; j < 90; j++) {
    float3 x = eye + ray * travel;
    float d = distance3(x, k);
    if (d < epsilon) {
      float3 e = float3(epsilon, 0.f, 0.f);
      float3 n = float3(distance3(x + e, k), distance3(x + e.yxy, k),
                        distance3(x + e.yyx, k)) -
                 d;
      n = n / max(1e-7f, length(n));
      float diffuse =
          max(0.f, dot(n, normalize(float3(-0.5f, 1.f, 0.6f) - ray)));
      return (0.27f + 0.63f * diffuse + 0.1f * (1.f - abs(dot(n, ray)))) *
             exp(-0.012f * float(j));
    }
    travel += d * 0.85f;
    if (travel > 18.f)
      break;
  }
  return 0.06f + 0.13f * exp(-dot(p, p) * 5.f);
}
float art(float2 p, int k, float t, float seed) {
  float a = seed * 6.2831853f + t * 0.036f;
  if (k == 6 || k == 7)
    return solid(p, k, a);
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
  p = turn(p, a * 0.32f);
  if (k == 20) {
    float2 z = p * 3.8f;
    float2 w = quotient(product(product(z, z), z) - turn(float2(1.f, 0.f), a),
                        product(z, z) + float2(0.65f, 0.f));
    float m = log(max(length(w), 1e-7f)), arg = atan2(w.y, w.x);
    return 0.43f + 0.24f * cos(arg + a) + 0.13f * cos(9.f * m) +
           0.1f * cos(12.f * arg);
  }
  if (k == 8) {
    // Descartes reflection in curvature/bend-center coordinates.
    float2 q = p * (2.22f + 0.38f * sin(a));
    float3 c[4];
    c[0] = float3(-1.f, 0.f, 0.f);
    c[1] = float3(2.f, 1.f, 0.f);
    c[2] = float3(2.f, -1.f, 0.f);
    c[3] = float3(3.f, 0.f, 2.f);
    if (length(q) > 1.f)
      return 0.07f;
    for (int step = 0; step < 32; step++) {
      float worst = -1e9f;
      int replace = 0;
      for (int i = 0; i < 4; i++) {
        float d = length(q * c[i].x - c[i].yz);
        if (c[i].x > 0.f && d <= 1.f)
          return 0.12f + 0.15f * cos(log(c[i].x) * 2.f + a) + 0.25f * d +
                 0.46f * exp(-18.f * (1.f - d));
        float gap = (d * d - 1.f) / c[i].x;
        if (gap > worst) {
          worst = gap;
          replace = i;
        }
      }
      float3 sum = c[0] + c[1] + c[2] + c[3];
      c[replace] = 2.f * sum - 3.f * c[replace];
    }
    return 0.74f;
  }
  float2 z = float2(0.f, 0.f), c = p * 2.6f;
  if (k == 1) {
    z = p * 2.9f;
    c = float2(-0.76f + 0.08f * sin(a), 0.14f + 0.12f * cos(a * 0.83f));
  }
  if (k == 0)
    c = p * (1.2f + 1.1f * cos(t * 0.034f)) + float2(-0.74f, 0.13f);
  if (k == 3)
    c = p * (1.45f + 1.35f * sin(a)) + float2(-1.35f, 0.065f);
  if (k == 4) {
    z = p * 3.3f;
    float2 root = turn(float2(1.f, 0.f), a);
    for (int i = 0; i < 42; i++) {
      float2 z2 = product(z, z), res = product(z2, z) - root;
      if (dot(res, res) < 0.01f) {
        float smoothN =
            float(i) -
            log2(max(1.f, -log(max(1e-14f, dot(res, res))) / 4.60517f));
        return 0.45f + 0.23f * cos(atan2(z.y, z.x) + a) +
               0.22f * cos(0.47f * smoothN);
      }
      if (dot(z, z) < 1e-10f)
        break;
      z -= quotient(res, 3.f * z2);
    }
    return 0.f;
  }
  if (k == 2 || k == 5)
    c *= 0.78f + 0.28f * sin(a);
  for (int i = 0; i < 144; i++) {
    if (k == 3)
      z = abs(z);
    if (k == 5)
      z.y = -z.y;
    float2 v = product(z, z);
    z = (k == 2 ? product(v, z) : v) + c;
    float r = dot(z, z);
    if (r > 64.f) {
      float n = float(i) + 2.f - log(0.5f * log(r)) / log(k == 2 ? 3.f : 2.f);
      return 0.46f + 0.28f * cos(2.9f * log(1.f + n) + a) +
             0.18f * cos(0.43f * n + a * 0.3f);
    }
  }
  return 0.035f;
}
