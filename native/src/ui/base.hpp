// 바탕: 계산 도구(js/util.js 와 같은 식), 꾸러미 읽기, JSON
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

using std::string;
using std::vector;
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;

constexpr double PI = 3.141592653589793, TAU = PI * 2;

// 윈도우의 atan2 와 asin 은 윈도우의 판과 CPU 에 따라 끝자리가 다를 수 있다. 두 컴퓨터가 같은 대전을 되짚어 견주려면 똑같아야 하므로 스스로 셈한다 (sin, cos, exp 는 이미 프로그램에 들어 있다)
// 아래 세 함수의 식과 수: FDLIBM. Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved. Developed at SunSoft, a Sun Microsystems, Inc. business.
// Permission to use, copy, modify, and distribute this software is freely granted, provided that this notice is preserved.
namespace Exact {
inline u32 high(double x) { uint64_t b; std::memcpy(&b, &x, 8); return (u32)(b >> 32); }
inline u32 low(double x) { uint64_t b; std::memcpy(&b, &x, 8); return (u32)b; }
inline double chop(double x) { uint64_t b; std::memcpy(&b, &x, 8), b &= 0xFFFFFFFF00000000ull; std::memcpy(&x, &b, 8); return x; }
inline double atan(double x) {
  constexpr double hi[] = {4.63647609000806093515e-01, 7.85398163397448278999e-01, 9.82793723247329054082e-01, 1.57079632679489655800e+00}, lo[] = {2.26987774529616870924e-17, 3.06161699786838301793e-17, 1.39033110312309984516e-17, 6.12323399573676603587e-17};
  constexpr double T[] = {3.33333333333329318027e-01, -1.99999999998764832476e-01, 1.42857142725034663711e-01, -1.11111104054623557880e-01, 9.09088713343650656196e-02, -7.69187620504482999495e-02, 6.66107313738753120669e-02, -5.83357013379057348645e-02, 4.97687799461593236017e-02, -3.65315727442169155270e-02, 1.62858201153657823623e-02};
  const u32 h = high(x), i = h & 0x7fffffff;
  if (x != x) return x;
  if (i >= 0x44100000) return h >> 31 ? -hi[3] - lo[3] : hi[3] + lo[3];
  int k = -1;
  if (i < 0x3fdc0000) { if (i < 0x3e200000) return x; }
  else {
    x = std::fabs(x);
    if (i < 0x3ff30000) { if (i < 0x3fe60000) k = 0, x = (2.0 * x - 1) / (2.0 + x); else k = 1, x = (x - 1) / (x + 1); }
    else if (i < 0x40038000) k = 2, x = (x - 1.5) / (1 + 1.5 * x);
    else k = 3, x = -1.0 / x;
  }
  const double z = x * x, w = z * z, s1 = z * (T[0] + w * (T[2] + w * (T[4] + w * (T[6] + w * (T[8] + w * T[10]))))), s2 = w * (T[1] + w * (T[3] + w * (T[5] + w * (T[7] + w * T[9]))));
  if (k < 0) return x - x * (s1 + s2);
  const double r = hi[k] - ((x * (s1 + s2) - lo[k]) - x);
  return h >> 31 ? -r : r;
}
inline double atan2(double y, double x) {
  constexpr double pi = 3.1415926535897931160E+00, tail = 1.2246467991473531772E-16;
  if (x != x || y != y) return x + y;
  const u32 hx = high(x), hy = high(y), ix = hx & 0x7fffffff, iy = hy & 0x7fffffff;
  if (x == 1) return Exact::atan(y);
  const int m = (int)(hy >> 31) | (int)(hx >> 30 & 2);
  if (y == 0) return m < 2 ? y : m == 2 ? pi : -pi;
  if (x == 0) return hy >> 31 ? -pi / 2 : pi / 2;
  if (ix == 0x7ff00000 && !low(x)) { if (iy == 0x7ff00000 && !low(y)) return m == 0 ? pi / 4 : m == 1 ? -pi / 4 : m == 2 ? 3 * pi / 4 : -3 * pi / 4; return m == 0 ? 0.0 : m == 1 ? -0.0 : m == 2 ? pi : -pi; }
  if (iy == 0x7ff00000 && !low(y)) return hy >> 31 ? -pi / 2 : pi / 2;
  const int k = ((int)iy - (int)ix) >> 20;
  const double z = k > 60 ? pi / 2 + 0.5 * tail : hx >> 31 && k < -60 ? 0 : Exact::atan(std::fabs(y / x));
  return m == 0 ? z : m == 1 ? -z : m == 2 ? pi - (z - tail) : (z - tail) - pi;
}
inline double asin(double x) {
  constexpr double hi = 1.57079632679489655800e+00, lo = 6.12323399573676603587e-17, q = 7.85398163397448278999e-01;
  constexpr double P[] = {1.66666666666666657415e-01, -3.25565818622400915405e-01, 2.01212532134862925881e-01, -4.00555345006794114027e-02, 7.91534994289814532176e-04, 3.47933107596021167570e-05}, Q[] = {-2.40339491173441421878e+00, 2.02094576023350569471e+00, -6.88283971605453293030e-01, 7.70381505559019352791e-02};
  const u32 h = high(x), i = h & 0x7fffffff;
  if (i >= 0x3ff00000) return i == 0x3ff00000 && !low(x) ? x * hi + x * lo : (x - x) / (x - x);
  const auto ratio = [&](double t) { return t * (P[0] + t * (P[1] + t * (P[2] + t * (P[3] + t * (P[4] + t * P[5]))))) / (1 + t * (Q[0] + t * (Q[1] + t * (Q[2] + t * Q[3])))); };
  if (i < 0x3fe00000) return i < 0x3e400000 ? x : x + x * ratio(x * x);
  const double t = (1 - std::fabs(x)) * 0.5, s = std::sqrt(t), r = ratio(t);
  double o;
  if (i >= 0x3FEF3333) o = hi - (2.0 * (s + s * r) - lo);
  else { const double w = chop(s), c = (t - w * w) / (s + w); o = q - ((2.0 * s * r - (lo - 2.0 * c)) - (q - 2.0 * w)); }
  return h >> 31 ? -o : o;
}
} // namespace Exact
// 규칙이 쓰는 셈. 마지막 자리가 크롬과 다를 수 있어, 견주는 시험(TRACE)에서는 두 쪽 모두 같은 눈금으로 끊는다
#ifdef TRACE
inline double grid(double v) { return std::floor(v * 67108864.0 + 0.5) / 67108864.0; }
#else
inline double grid(double v) { return v; }
#endif
inline double msin(double a) { return grid(std::sin(a)); }
inline double mcos(double a) { return grid(std::cos(a)); }
inline double masin(double a) { return grid(Exact::asin(a)); }
inline double matan2(double a, double b) { return grid(Exact::atan2(a, b)); }
inline double mexp(double a) { return grid(std::exp(a)); }
inline double clampd(double x, double a = 0, double b = 1) { return x < a ? a : x > b ? b : x; }
inline double mix(double a, double b, double t) { return a + (b - a) * t; }
inline double smooth(double a, double b, double x) { const double t = clampd((x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline double damp(double a, double b, double k, double dt) { return a + (b - a) * (1 - mexp(-k * dt)); }
inline double angDiff(double a, double b) { double d = std::fmod(b - a, TAU); if (d > PI) d -= TAU; if (d < -PI) d += TAU; return d; }
inline double dampAng(double a, double b, double k, double dt) { return a + angDiff(a, b) * (1 - mexp(-k * dt)); }
/** 자바스크립트의 Math.round */
inline double jround(double x) { const double f = std::floor(x); return x - f >= 0.5 ? f + 1 : f; }
/** 자바스크립트의 Math.hypot (크롬의 셈 그대로: 가장 큰 값으로 나누어 오차를 모아 더한다) */
template <class... A> inline double hypotv(A... a) {
  const double v[] = {std::fabs((double)a)...};
  double m = 0;
  for (double x : v) if (x > m) m = x;
  if (m == 0) return 0;
  double sum = 0, c = 0;
  for (double x : v) { const double n = x / m, y = n * n - c, t = sum + y; c = (t - sum) - y; sum = t; }
  return std::sqrt(sum) * m;
}

struct V3 {
  double x = 0, y = 0, z = 0;
  double &operator[](int i) { return (&x)[i]; }
  double operator[](int i) const { return (&x)[i]; }
};
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline V3 norm(V3 a) { const double l = hypotv(a.x, a.y, a.z); return l > 1e-8 ? V3{a.x / l, a.y / l, a.z / l} : V3{0, 1, 0}; }
inline V3 rx(V3 p, double a) { const double c = std::cos(a), s = std::sin(a); return {p.x, p.y * c - p.z * s, p.y * s + p.z * c}; }
inline V3 ry(V3 p, double a) { const double c = std::cos(a), s = std::sin(a); return {p.x * c + p.z * s, p.y, -p.x * s + p.z * c}; }
inline V3 rz(V3 p, double a) { const double c = std::cos(a), s = std::sin(a); return {p.x * c - p.y * s, p.x * s + p.y * c, p.z}; }

/** 열 우선 4x4 행렬. 셈은 double 로 하고 float 로 담는다 */
struct M4 {
  float m[16]{};
  float operator[](int i) const { return m[i]; }
  float &operator[](int i) { return m[i]; }
};
inline M4 mul(const M4 &a, const M4 &b) {
  M4 r;
  for (int c = 0; c < 4; c++)
    for (int i = 0; i < 4; i++) {
      double s = 0;
      for (int k = 0; k < 4; k++) s += (double)a[k * 4 + i] * (double)b[c * 4 + k];
      r[c * 4 + i] = (float)s;
    }
  return r;
}
inline M4 perspective(double fovy, double aspect, double n, double f) {
  M4 r;
  const double t = 1 / std::tan(fovy / 2);
  r[0] = (float)(t / aspect), r[5] = (float)t, r[10] = (float)((f + n) / (n - f)), r[11] = -1, r[14] = (float)((2 * f * n) / (n - f));
  return r;
}
inline M4 ortho(double w, double h, double n, double f) {
  M4 r;
  r[0] = (float)(1 / w), r[5] = (float)(1 / h), r[10] = (float)(2 / (n - f)), r[14] = (float)((f + n) / (n - f)), r[15] = 1;
  return r;
}
inline M4 lookAt(V3 eye, V3 at, V3 up) {
  const V3 z = norm(eye - at), x = norm(cross(up, z)), y = cross(z, x);
  const double v[16] = {x.x, y.x, z.x, 0, x.y, y.y, z.y, 0, x.z, y.z, z.z, 0, -dot(x, eye), -dot(y, eye), -dot(z, eye), 1};
  M4 r;
  for (int i = 0; i < 16; i++) r[i] = (float)v[i];
  return r;
}
/** 화면의 자리로. z 에는 w 가 담긴다 */
inline V3 project(const M4 &m, V3 p) {
  const double w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
  return {(m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12]) / w, (m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13]) / w, w};
}

// ------------------------------------------------ JSON
struct Json {
  enum Kind { Null, Bool, Num, Str, Arr, Obj } kind = Null;
  double num = 0;
  string str;
  vector<Json> arr;
  vector<std::pair<string, Json>> obj;

  Json() = default;
  Json(double n) : kind(Num), num(n) {}
  Json(int n) : kind(Num), num(n) {}
  Json(bool b) : kind(Bool), num(b) {}
  Json(const char *s) : kind(Str), str(s) {}
  Json(string s) : kind(Str), str(std::move(s)) {}
  static Json array(vector<Json> a = {}) { Json j; j.kind = Arr, j.arr = std::move(a); return j; }
  static Json object() { Json j; j.kind = Obj; return j; }

  const Json *find(std::string_view k) const { for (const auto &[n, v] : obj) if (n == k) return &v; return nullptr; }
  const Json &operator[](std::string_view k) const { static const Json none; const Json *f = find(k); return f ? *f : none; }
  const Json &operator[](const char *k) const { return (*this)[std::string_view(k)]; }
  const Json &operator[](size_t i) const { static const Json none; return i < arr.size() ? arr[i] : none; }
  const Json &operator[](int i) const { return (*this)[(size_t)i]; }
  Json &set(string k, Json v) { kind = Obj; for (auto &[n, x] : obj) if (n == k) return x = std::move(v); obj.emplace_back(std::move(k), std::move(v)); return obj.back().second; }
  size_t size() const { return kind == Obj ? obj.size() : arr.size(); }
  bool has(std::string_view k) const { return find(k) != nullptr; }
  explicit operator bool() const { return kind == Bool || kind == Num ? num != 0 && num == num : kind == Str ? !str.empty() : kind != Null; }
  double n(double other = 0) const { return kind == Num || kind == Bool ? num : other; }
  int i(int other = 0) const { return kind == Num || kind == Bool ? (int)num : other; }
  V3 v3() const { return {(*this)[0].n(), (*this)[1].n(), (*this)[2].n()}; }

  static Json parse(std::string_view s) { size_t p = 0; Json j = value(s, p, 0); return j; }
  string dump() const { string o; write(o); return o; }

private:
  static char at(std::string_view s, size_t p) { return p < s.size() ? s[p] : 0; }
  static void skip(std::string_view s, size_t &p) { while (p < s.size() && (u8)s[p] <= 32) p++; }
  static void utf8(string &o, u32 c) {
    if (c < 0x80) o += (char)c;
    else if (c < 0x800) o += (char)(0xC0 | c >> 6), o += (char)(0x80 | (c & 63));
    else if (c < 0x10000) o += (char)(0xE0 | c >> 12), o += (char)(0x80 | ((c >> 6) & 63)), o += (char)(0x80 | (c & 63));
    else o += (char)(0xF0 | c >> 18), o += (char)(0x80 | ((c >> 12) & 63)), o += (char)(0x80 | ((c >> 6) & 63)), o += (char)(0x80 | (c & 63));
  }
  static string text(std::string_view s, size_t &p) {
    string o;
    for (p++; p < s.size() && s[p] != '"'; p++) {
      if (s[p] != '\\') { o += s[p]; continue; }
      switch (at(s, ++p)) {
        case 'n': o += '\n'; break;
        case 't': o += '\t'; break;
        case 'r': o += '\r'; break;
        case 'b': o += '\b'; break;
        case 'f': o += '\f'; break;
        case 'u': {
          auto hex = [&](size_t q) { u32 v = 0; if (q + 4 <= s.size()) std::from_chars(s.data() + q, s.data() + q + 4, v, 16); return v; };
          u32 c = hex(p + 1); p += 4;
          if (c >= 0xD800 && c < 0xDC00 && p + 6 < s.size() && s[p + 1] == '\\') c = 0x10000 + ((c - 0xD800) << 10) + (hex(p + 3) - 0xDC00), p += 6;
          utf8(o, c); break;
        }
        case 0: break;
        default: o += s[p];
      }
    }
    p++;
    return o;
  }
  static Json value(std::string_view s, size_t &p, int deep) {
    skip(s, p);
    if (p >= s.size()) return {};
    if (deep > 100) return p = s.size(), Json();
    const char c = s[p];
    if (c == '{') {
      Json j = object();
      for (p++, skip(s, p); p < s.size() && s[p] != '}'; skip(s, p)) { string k = text(s, p); skip(s, p), p++; j.obj.emplace_back(std::move(k), value(s, p, deep + 1)); skip(s, p); if (at(s, p) == ',') p++; }
      p++;
      return j;
    }
    if (c == '[') {
      Json j = array();
      for (p++, skip(s, p); p < s.size() && s[p] != ']'; skip(s, p)) { j.arr.push_back(value(s, p, deep + 1)); skip(s, p); if (at(s, p) == ',') p++; }
      p++;
      return j;
    }
    if (c == '"') return Json(text(s, p));
    if (c == 't') return p += 4, Json(true);
    if (c == 'f') return p += 5, Json(false);
    if (c == 'n') return p += 4, Json();
    char *end = nullptr;
    const string cut(s.substr(p, 40));
    const double v = std::strtod(cut.c_str(), &end);
    p += std::max<size_t>(1, end - cut.c_str());
    return Json(v);
  }
  void write(string &o) const {
    switch (kind) {
      case Null: o += "null"; break;
      case Bool: o += num ? "true" : "false"; break;
      case Num: { // 자바스크립트가 적는 그대로: 되읽으면 같은 값이 되는 가장 짧은 글
        if (!std::isfinite(num)) { o += "null"; break; }
        if (num == 0) { o += '0'; break; }
        char b[48];
        const double a = std::fabs(num);
        const bool plain = a >= 1e-6 && a < 1e21;
        string s(b, std::to_chars(b, b + 48, num, plain ? std::chars_format::fixed : std::chars_format::scientific).ptr);
        if (const size_t e = s.find('e'); e != string::npos && s[e + 2] == '0') s.erase(e + 2, 1);
        o += s;
        break;
      }
      case Str: o += '"'; for (char c : str) { if (c == '"' || c == '\\') o += '\\', o += c; else if (c == '\n') o += "\\n"; else if ((u8)c < 32) { char b[8]; snprintf(b, 8, "\\u%04x", c); o += b; } else o += c; } o += '"'; break;
      case Arr: o += '['; for (size_t i = 0; i < arr.size(); i++) { if (i) o += ','; arr[i].write(o); } o += ']'; break;
      case Obj: o += '{'; for (size_t i = 0; i < obj.size(); i++) { if (i) o += ','; Json(obj[i].first).write(o); o += ':'; obj[i].second.write(o); } o += '}'; break;
    }
  }
};

// ------------------------------------------------ 꾸러미
/** deflate 풀기 */
inline bool inflateRaw(const u8 *in, size_t n, u8 *out, size_t m) {
  size_t ip = 0, op = 0;
  uint64_t bits = 0;
  int have = 0;
  auto need = [&](int k) { while (have < k) bits |= (uint64_t)(ip < n ? in[ip] : 0) << have, ip++, have += 8; };
  auto take = [&](int k) { need(k); const u32 v = (u32)(bits & ((1ull << k) - 1)); bits >>= k, have -= k; return v; };
  struct Table { u16 count[16], symbol[288]; };
  auto build = [](Table &t, const u8 *len, int k) {
    std::memset(t.count, 0, sizeof t.count);
    for (int i = 0; i < k; i++) t.count[len[i]]++;
    t.count[0] = 0;
    u16 at[16] = {};
    for (int i = 1; i < 16; i++) at[i] = at[i - 1] + t.count[i - 1];
    for (int i = 0; i < k; i++) if (len[i]) t.symbol[at[len[i]]++] = (u16)i;
  };
  auto decode = [&](const Table &t) {
    int code = 0, first = 0, index = 0;
    need(15);
    for (int l = 1; l < 16; l++) {
      code |= (int)(bits & 1), bits >>= 1, have--;
      const int c = t.count[l];
      if (code - c < first) return (int)t.symbol[index + code - first];
      index += c, first = (first + c) << 1, code <<= 1;
    }
    return -1;
  };
  static const u16 LB[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258}, LX[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const u16 DB[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577}, DX[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  for (bool last = false; !last;) {
    last = take(1);
    const u32 type = take(2);
    if (type == 0) {
      bits >>= have & 7, have -= have & 7;
      const u32 k = take(16); take(16);
      for (u32 i = 0; i < k; i++) { if (op >= m) return false; out[op++] = (u8)take(8); }
      continue;
    }
    Table L, D;
    u8 len[320] = {};
    if (type == 1) {
      for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
      build(L, len, 288), std::memset(len, 5, 30), build(D, len, 30);
    } else {
      static const u8 ORDER[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
      const int nl = take(5) + 257, nd = take(5) + 1, nc = take(4) + 4;
      u8 cl[19] = {};
      for (int i = 0; i < nc; i++) cl[ORDER[i]] = (u8)take(3);
      Table C;
      build(C, cl, 19);
      for (int i = 0; i < nl + nd;) {
        const int s = decode(C);
        if (s < 0) return false;
        if (s < 16) { len[i++] = (u8)s; continue; }
        const u8 v = s == 16 && i ? len[i - 1] : 0;
        for (int r = s == 16 ? 3 + take(2) : s == 17 ? 3 + take(3) : 11 + take(7); r-- && i < 320;) len[i++] = v;
      }
      u8 dl[32] = {};
      std::memcpy(dl, len + nl, nd), build(L, len, nl), build(D, dl, nd);
    }
    for (;;) {
      const int s = decode(L);
      if (s < 0 || ip > n + 8) return false;
      if (s < 256) { if (op >= m) return false; out[op++] = (u8)s; continue; }
      if (s == 256) break;
      const u32 k = LB[s - 257] + take(LX[s - 257]);
      const int ds = decode(D);
      if (ds < 0) return false;
      const u32 d = DB[ds] + take(DX[ds]);
      if (d > op || op + k > m) return false;
      for (u32 i = 0; i < k; i++, op++) out[op] = out[op - d];
    }
  }
  return op == m;
}

inline vector<u8> readFile(const std::wstring &path) {
  FILE *f = _wfopen(path.c_str(), L"rb");
  if (!f) return {};
  std::fseek(f, 0, SEEK_END);
  vector<u8> d((size_t)std::ftell(f));
  std::fseek(f, 0, SEEK_SET);
  d.resize(std::fread(d.data(), 1, d.size(), f));
  std::fclose(f);
  return d;
}

struct Pack {
  struct Item { u32 at, packed, size; };
  vector<u8> file;
  std::unordered_map<string, Item> items;
  bool open(const std::wstring &path) {
    file = readFile(path);
    if (file.size() < 8 || std::memcmp(file.data(), "SOSP", 4)) return false;
    size_t o = 4;
    auto u = [&](int n) { u32 v = 0; std::memcpy(&v, &file[o], n), o += n; return v; };
    for (u32 n = u(4); n--;) { const u32 l = u(2); string name((char *)&file[o], l); o += l; Item i; i.at = u(4), i.packed = u(4), i.size = u(4); items.emplace(std::move(name), i); }
    return true;
  }
  bool has(const string &name) const { return items.count(name) != 0; }
  /** 곧 쓸 것들을 여러 가닥에서 미리 풀어 둔다. get 이 하나씩 가져간다 (둘 다 게임의 가닥에서만 부른다) */
  void ahead(const std::function<bool(const string &)> &want) {
    using Job = std::pair<string, std::promise<vector<u8>>>;
    auto list = std::make_shared<vector<Job>>();
    auto next = std::make_shared<std::atomic<size_t>>(0);
    for (const auto &[name, i] : items) if (want(name)) list->emplace_back(name, std::promise<vector<u8>>());
    std::sort(list->begin(), list->end(), [&](const Job &a, const Job &b) { return items[a.first].size > items[b.first].size; });
    for (Job &j : *list) coming.emplace(j.first, j.second.get_future());
    for (int i = 0; i < 4; i++) std::thread([this, list, next] { for (size_t k; (k = (*next)++) < list->size();) { Job &j = (*list)[k]; try { j.second.set_value(raw(j.first)); } catch (...) { j.second.set_exception(std::current_exception()); } } }).detach();
  }
  vector<u8> get(const string &name) const {
    if (const auto f = coming.find(name); f != coming.end()) { auto d = f->second.get(); coming.erase(f); return d; }
    return raw(name);
  }
  /** 바로 푼다. 어느 가닥에서 불러도 된다 */
  vector<u8> raw(const string &name) const {
    const auto f = items.find(name);
    if (f == items.end()) throw std::runtime_error("꾸러미에 없음: " + name);
    vector<u8> d(f->second.size);
    if (!inflateRaw(&file[f->second.at], f->second.packed, d.data(), d.size())) throw std::runtime_error("꾸러미가 깨짐: " + name);
    return d;
  }
  Json json(const string &name) const { const auto d = get(name); return Json::parse({(const char *)d.data(), d.size()}); }

private:
  mutable std::unordered_map<string, std::future<vector<u8>>> coming;
};
