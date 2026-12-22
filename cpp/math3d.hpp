// 벡터 / 행렬 / 난수
#pragma once
#include <math.h>
#include <stdint.h>

constexpr float PI = 3.14159265358979f;

struct V2 { float x, y; };
struct V3 {
  float x, y, z;
  V3 operator+(V3 b) const { return {x + b.x, y + b.y, z + b.z}; }
  V3 operator-(V3 b) const { return {x - b.x, y - b.y, z - b.z}; }
  V3 operator*(float s) const { return {x * s, y * s, z * s}; }
};
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return sqrtf(dot(a, a)); }
inline V3 norm(V3 a) {
  float l = len(a);
  return l > 1e-8f ? a * (1.f / l) : V3{0, 1, 0};
}
inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
inline V3 mix3(V3 a, V3 b, float t) { return a + (b - a) * t; }
inline float smooth(float a, float b, float x) {
  float t = clampf((x - a) / (b - a), 0, 1);
  return t * t * (3 - 2 * t);
}
inline V3 rotX(V3 p, float a) {
  float c = cosf(a), s = sinf(a);
  return {p.x, p.y * c - p.z * s, p.y * s + p.z * c};
}
inline V3 rotY(V3 p, float a) {
  float c = cosf(a), s = sinf(a);
  return {p.x * c + p.z * s, p.y, -p.x * s + p.z * c};
}
inline V3 rotZ(V3 p, float a) {
  float c = cosf(a), s = sinf(a);
  return {p.x * c - p.y * s, p.x * s + p.y * c, p.z};
}

/** 열 우선 4x4 */
struct M4 {
  float m[16];
  static M4 zero() {
    M4 r;
    for (float& f : r.m) f = 0;
    return r;
  }
};
inline M4 operator*(const M4& a, const M4& b) {
  M4 r;
  for (int c = 0; c < 4; c++)
    for (int i = 0; i < 4; i++) {
      float s = 0;
      for (int k = 0; k < 4; k++) s += a.m[k * 4 + i] * b.m[c * 4 + k];
      r.m[c * 4 + i] = s;
    }
  return r;
}
struct V4 { float x, y, z, w; };
inline V4 mul(const M4& a, V3 p) {
  const float* m = a.m;
  return {m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12], m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
          m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14], m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15]};
}
inline M4 perspective(float fovy, float aspect, float n, float f) {
  M4 r = M4::zero();
  float t = 1.f / tanf(fovy * .5f);
  r.m[0] = t / aspect;
  r.m[5] = t;
  r.m[10] = (f + n) / (n - f);
  r.m[11] = -1;
  r.m[14] = 2 * f * n / (n - f);
  return r;
}
inline M4 lookAt(V3 eye, V3 at, V3 up) {
  V3 z = norm(eye - at), x = norm(cross(up, z)), y = cross(z, x);
  M4 r = M4::zero();
  r.m[0] = x.x, r.m[4] = x.y, r.m[8] = x.z, r.m[12] = -dot(x, eye);
  r.m[1] = y.x, r.m[5] = y.y, r.m[9] = y.z, r.m[13] = -dot(y, eye);
  r.m[2] = z.x, r.m[6] = z.y, r.m[10] = z.z, r.m[14] = -dot(z, eye);
  r.m[15] = 1;
  return r;
}

inline uint32_t rngState = 0x9E3779B9u;
inline float rnd() {
  rngState ^= rngState << 13;
  rngState ^= rngState >> 17;
  rngState ^= rngState << 5;
  return (rngState & 0xFFFFFF) / 16777216.f;
}
inline float rnd(float a, float b) { return a + (b - a) * rnd(); }
