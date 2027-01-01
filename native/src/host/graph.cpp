// 소리의 그물이 하는 셈
#include "graph.hpp"
#include <complex>
#include <mutex>

namespace Graph {
// ------------------------------------------------ 시간에 따라 변하는 값
void Param::put(const Event &e) {
  size_t k = ev.size();
  while (k && ev[k - 1].t > e.t) k--;
  ev.insert(ev.begin() + (ptrdiff_t)k, e), i = 0;
}
bool Param::fill(float *o, int64_t at) {
  const double t = (double)at;
  const int k = BLOCK, n = (int)ev.size();
  bool flat = true;
  for (int q = 0; q < k;) {
    const double x = t + q;
    while ((int)i < n && ev[i].t <= x) i++;
    const double v0 = i ? ev[i - 1].v : base, t0 = i ? ev[i - 1].t : 0;
    if ((int)i == n) { std::fill(o + q, o + k, (float)v0); flat &= !q || o[0] == (float)v0; break; }
    const int m = std::min(k - q, std::max(1, (int)std::ceil(ev[i].t - x)));
    const double span = ev[i].t - t0, v1 = ev[i].v;
    if (ev[i].how == 's' || v0 == v1 || (ev[i].how == 'e' && v0 * v1 <= 0)) { std::fill(o + q, o + q + m, (float)v0); flat &= !q || o[0] == (float)v0; }
    else if (ev[i].how == 'l') { const double d = (v1 - v0) / span; double v = v0 + d * (x - t0); for (int j = 0; j < m; j++, v += d) o[q + j] = (float)v; flat = false; }
    else { const double r = std::pow(v1 / v0, 1 / span); double v = v0 * std::pow(v1 / v0, (x - t0) / span); for (int j = 0; j < m; j++, v *= r) o[q + j] = (float)v; flat = false; }
    q += m;
  }
  now = o[k - 1];
  if (!in.empty()) {
    float l[BLOCK], r[BLOCK];
    bool two = false;
    if (!Node::mix(in, at, l, r, two)) { for (int j = 0; j < k; j++) o[j] += two ? (l[j] + r[j]) * 0.5f : l[j]; flat = false; }
  }
  return flat;
}

// ------------------------------------------------ 푸리에 변환
using Cf = std::complex<float>;
struct Fft {
  int n;
  vector<Cf> w;
  vector<int> rev;
  explicit Fft(int size) : n(size), w(size / 2), rev(size) {
    for (int i = 0; i < n / 2; i++) w[i] = Cf((float)std::cos(TAU * i / n), (float)-std::sin(TAU * i / n));
    for (int i = 0, j = 0; i < n; i++) { rev[i] = j; int b = n >> 1; while (j & b) j ^= b, b >>= 1; j |= b; }
  }
  void run(Cf *a, bool back) const {
    for (int i = 0; i < n; i++) if (i < rev[i]) std::swap(a[i], a[rev[i]]);
    for (int len = 2; len <= n; len <<= 1) {
      const int h = len / 2, step = n / len;
      for (int i = 0; i < n; i += len) for (int j = 0; j < h; j++) {
        const Cf &t = w[j * step];
        const float wr = t.real(), wi = back ? -t.imag() : t.imag(), br = a[i + j + h].real(), bi = a[i + j + h].imag(), xr = br * wr - bi * wi, xi = br * wi + bi * wr, ar = a[i + j].real(), ai = a[i + j].imag();
        a[i + j] = Cf(ar + xr, ai + xi), a[i + j + h] = Cf(ar - xr, ai - xi);
      }
    }
    if (back) for (int i = 0; i < n; i++) a[i] /= (float)n;
  }
};

// ------------------------------------------------ 진동자: 높이마다 배음을 덜어 낸 표
constexpr int TABLE = 4096, RANGES = 36;
static vector<float> tables[4]; // RANGES * (TABLE + 1)
static void waves() {
  const Fft f(TABLE);
  vector<Cf> a(TABLE);
  for (int w = 0; w < 4; w++) {
    tables[w].assign(RANGES * (TABLE + 1), 0);
    double scale = 1;
    for (int r = 0; r < RANGES; r++) {
      const int most = std::min((int)(std::pow(2.0, -r * 400.0 / 1200) * (TABLE / 2)), TABLE / 2 - 1);
      std::fill(a.begin(), a.end(), Cf(0, 0));
      for (int n = 1; n <= std::max(1, most); n++) {
        const double k = 2 / (n * PI);
        const double b = w == Sine ? n == 1 : w == Saw ? k * (n & 1 ? 1 : -1) : w == Square ? (n & 1 ? 2 * k : 0) : n & 1 ? 2 * k * k * (((n - 1) >> 1) & 1 ? -1 : 1) : 0;
        a[n] = Cf(0, (float)(-b * TABLE / 2)), a[TABLE - n] = Cf(0, (float)(b * TABLE / 2));
      }
      f.run(a.data(), true);
      float *o = &tables[w][(size_t)r * (TABLE + 1)];
      if (!r) { float top = 0; for (const Cf &c : a) top = std::max(top, std::fabs(c.real())); scale = 1 / top; }
      for (int i = 0; i < TABLE; i++) o[i] = (float)(a[i].real() * scale);
      o[TABLE] = o[0];
    }
  }
}
/** 높이가 f[i] 헤르츠인 소리를 o 에 만든다 */
static void sing(Wave w, double &pos, float *o, const float *f, int n) {
  const double top = SR / 2.0, mid = std::min(top, (double)std::fabs(f[n / 2]));
  const double at = std::clamp(1 + std::log2(std::max(1e-3, mid) / (top / (TABLE / 2))) * 3, 0.0, RANGES - 1.0);
  const int r = (int)at, r2 = std::min(r + 1, RANGES - 1);
  const float k = (float)(at - r), *a = &tables[w][(size_t)r * (TABLE + 1)], *b = &tables[w][(size_t)r2 * (TABLE + 1)];
  const double step = (double)TABLE / SR, most = TABLE / 2.0;
  double p = pos;
  for (int i = 0; i < n; i++) {
    const int q = (int)p;
    const float t = (float)(p - q), x = a[q] + (a[q + 1] - a[q]) * t, y = b[q] + (b[q + 1] - b[q]) * t;
    o[i] = x + (y - x) * k;
    p += std::min(most, step * f[i]);
    if (p >= TABLE) p -= TABLE; else if (p < 0) p += TABLE;
  }
  pos = p;
}

// ------------------------------------------------ 잔향: 앞 1024 표본은 128 씩, 그 뒤는 1024 씩 나누어 곱한다
struct Parts { // 고르게 나눈 겹침 더하기
  int size, count;
  Fft fft;
  vector<float> hr[2], hi[2], xr[2], xi[2], last[2];
  vector<Cf> tmp;
  int at = 0;
  Parts(int n, const vector<float> (&ir)[2], size_t from, size_t to) : size(n), count((int)((to - from + n - 1) / n)), fft(2 * n), tmp(2 * n) {
    for (int c = 0; c < 2; c++) {
      hr[c].assign((size_t)count * (n + 1), 0), hi[c] = xr[c] = xi[c] = hr[c], last[c].assign(n, 0);
      for (int p = 0; p < count; p++) {
        std::fill(tmp.begin(), tmp.end(), Cf(0, 0));
        for (int i = 0; i < n; i++) if (const size_t q = from + (size_t)p * n + i; q < to) tmp[i] = ir[c][q];
        fft.run(tmp.data(), false);
        for (int i = 0; i <= n; i++) hr[c][(size_t)p * (n + 1) + i] = tmp[i].real(), hi[c][(size_t)p * (n + 1) + i] = tmp[i].imag();
      }
    }
  }
  /** 표본 size 개를 넣고 그 자리부터의 size 개를 받는다 */
  void run(const float *const in[2], float *const out[2]) {
    const int n = size, w = n + 1;
    vector<float> sr(w), si(w);
    for (int c = 0; c < 2; c++) {
      for (int i = 0; i < n; i++) tmp[i] = last[c][i], tmp[n + i] = in[c][i], last[c][i] = in[c][i];
      fft.run(tmp.data(), false);
      float *ar = &xr[c][(size_t)at * w], *ai = &xi[c][(size_t)at * w];
      for (int i = 0; i < w; i++) ar[i] = tmp[i].real(), ai[i] = tmp[i].imag();
      std::fill(sr.begin(), sr.end(), 0.f), std::fill(si.begin(), si.end(), 0.f);
      for (int p = 0; p < count; p++) {
        const size_t q = (size_t)((at - p + count) % count) * w, h = (size_t)p * w;
        const float *__restrict pr = &xr[c][q], *__restrict pi = &xi[c][q], *__restrict qr = &hr[c][h], *__restrict qi = &hi[c][h];
        float *__restrict zr = sr.data(), *__restrict zi = si.data();
        for (int i = 0; i < w; i++) zr[i] += pr[i] * qr[i] - pi[i] * qi[i], zi[i] += pr[i] * qi[i] + pi[i] * qr[i];
      }
      for (int i = 0; i < w; i++) tmp[i] = Cf(sr[i], si[i]);
      for (int i = 1; i < n; i++) tmp[2 * n - i] = std::conj(tmp[i]);
      fft.run(tmp.data(), true);
      for (int i = 0; i < n; i++) out[c][i] = tmp[n + i].real();
    }
    at = (at + 1) % count;
  }
};
struct Hall {
  static constexpr int BIG = 1024;
  Parts head, tail;
  vector<float> in[2], out[2];
  int at = 0;
  int64_t quiet = 1 << 30, length;
  /** 울림의 세기를 고른 것 */
  static std::unique_ptr<Hall> of(const Synth::Clip &c) {
    vector<float> ir[2] = {c.d[0], c.d[1].empty() ? c.d[0] : c.d[1]};
    const size_t len = ir[0].size();
    if (len <= (size_t)BIG) return nullptr;
    double power = 0;
    for (auto &d : ir) for (float x : d) power += (double)x * x;
    const float scale = (float)(1 / std::max(0.000125, std::sqrt(power / (2.0 * (double)len))) * 0.00125 * 44100 / SR);
    for (auto &d : ir) for (float &x : d) x *= scale;
    return std::make_unique<Hall>(ir);
  }
  explicit Hall(const vector<float> (&ir)[2]) : head(BLOCK, ir, 0, BIG), tail(BIG, ir, BIG, ir[0].size()), length((int64_t)ir[0].size() + 2 * BIG) { for (int c = 0; c < 2; c++) in[c].assign(BIG, 0), out[c].assign(BIG, 0); }
  /** 고요하면 false */
  bool run(const float *const x[2], float *const o[2], bool still) {
    quiet = still ? quiet + BLOCK : 0;
    if (quiet > length && !at) return false; // 남은 울림이 없다
    head.run(x, o);
    for (int c = 0; c < 2; c++) for (int i = 0; i < BLOCK; i++) o[c][i] += out[c][at + i], in[c][at + i] = x[c][i];
    if ((at += BLOCK) < BIG) return true;
    at = 0;
    const float *const p[2] = {in[0].data(), in[1].data()};
    float *const q[2] = {out[0].data(), out[1].data()};
    tail.run(p, q);
    return true;
  }
};

// ------------------------------------------------ 누르개: 큰 소리를 부드럽게 누른다 (크롬의 DynamicsCompressor)
static float dB(float v) { return v ? 20 * std::log10(v) : -1000; }
static float lin(float d) { return std::pow(10.f, 0.05f * d); }
struct Press {
  float threshold, knee, ratio, attack, release;
  float linear, kneeAt, kneeDb, kneeY, slope, k, post, detect = 1, gain = 1, most = -1; // detect: 크롬은 0 에서 시작해 켠 직후의 첫 소리가 눌린다. 한참 켜 둔 상태로 시작한다
  float line[2][1024] = {};
  int in = (int)(0.006 * SR), out = 0;
  float bend(float x, float q) const { return x < linear ? x : linear + (1 - std::exp(-q * (x - linear))) / q; }
  float shape(float x) const { return x < kneeAt ? bend(x, k) : lin(kneeY + slope * (dB(x) - kneeDb)); }
  explicit Press(const float *v) : threshold(v[0]), knee(v[1]), ratio(v[2]), attack(v[3]), release(v[4]) {
    linear = lin(threshold), slope = 1 / ratio, kneeDb = threshold + knee, kneeAt = lin(kneeDb);
    float lo = 0.1f, hi = 10000;
    k = 5;
    for (int i = 0; i < 15; i++) {
      const float x = kneeAt, x2 = x * 1.001f, m = x < linear ? 1 : (dB(bend(x2, k)) - dB(bend(x, k))) / (dB(x2) - dB(x));
      m < slope ? hi = k : lo = k, k = std::sqrt(lo * hi);
    }
    kneeY = dB(bend(kneeAt, k)), post = std::pow(1 / shape(1), 0.6f);
  }
  void run(float *l, float *r, int n) {
    const float af = std::max(0.001f, attack) * SR, rf = SR * release, sat = 0.0025f * SR;
    const float y1 = rf * 0.09f, y2 = rf * 0.16f, y3 = rf * 0.42f, y4 = rf * 0.98f;
    const float a = 0.9999999999999998f * y1 + 1.8432219684323923e-16f * y2 - 1.9373394351676423e-16f * y3 + 8.824516011816245e-18f * y4;
    const float b = -1.5788320352845888f * y1 + 2.3305837032074286f * y2 - 0.9141194204840429f * y3 + 0.1623677525612032f * y4;
    const float c = 0.5334142869106424f * y1 - 1.272736789213631f * y2 + 0.9258856042207512f * y3 - 0.18656310191776226f * y4;
    const float d = 0.08783463138207234f * y1 - 0.1694162967925622f * y2 + 0.08588057951595272f * y3 - 0.00429891410546283f * y4;
    const float e = -0.042416883008123074f * y1 + 0.1115693827987602f * y2 - 0.09764676325265872f * y3 + 0.028494263462021576f * y4;
    for (int at = 0; at < n; at += 32) {
      const float want = std::asin(std::min(1.f, detect)) / (float)(PI / 2);
      const bool easing = want > gain;
      float diff = want == 0 ? (easing ? -1 : 1) : dB(gain / want), rate;
      if (easing) {
        most = -1;
        const float x = 0.25f * (std::clamp(diff, -12.f, 0.f) + 12), x2 = x * x;
        rate = lin(5 / (a + b * x + c * x2 + d * x2 * x + e * x2 * x2));
      } else {
        if (most == -1 || most < diff) most = diff;
        rate = 1 - std::pow(0.25f / std::max(0.5f, most), 1 / af);
      }
      for (int i = at; i < at + 32; i++) {
        line[0][in] = l[i], line[1][in] = r[i];
        const float x = std::max(std::fabs(l[i]), std::fabs(r[i])), held = x <= 0.0001f ? 1 : shape(x) / x;
        const float back = lin(std::max(2.f, -dB(held)) / sat) - 1;
        detect = std::min(1.f, detect + (held - detect) * (held > detect ? back : 1));
        if (detect != detect) detect = 1;
        if (rate < 1) gain += (want - gain) * rate; else gain = std::min(1.f, gain * rate);
        const float g = post * std::sin((float)(PI / 2) * gain);
        l[i] = line[0][out] * g, r[i] = line[1][out] * g;
        in = (in + 1) & 1023, out = (out + 1) & 1023;
      }
    }
  }
};

// ------------------------------------------------ 마디
void hallOf(Node &n, const Synth::Clip &c) { n.hall = Hall::of(c); }
Node::Node(Kind k) : kind(k) {
  const auto add = [&](float v) { p.push_back(std::make_unique<Param>(v)); };
  switch (k) {
    case Kind::Gain: case Kind::Buffer: add(1); break; // gain | playbackRate
    case Kind::Osc: add(440), add(0); break;           // frequency detune
    case Kind::Filter: add(350), add(0), add(1); break; // frequency detune Q
    case Kind::Pan: case Kind::Delay: add(0); break;   // pan | delayTime
    default: break;
  }
}
Node::~Node() = default;
bool Node::gone() const {
  if (kind == Kind::Out) return false;
  if (kind == Kind::Osc || kind == Kind::Buffer) return over || (start == NEVER && !held);
  return in.empty() && !held && still;
}
static vector<NodeP> trash; // 소리의 실에서 모으고, 게임의 실에서 지운다
bool Node::mix(vector<NodeP> &from, int64_t t, float *l, float *r, bool &wide) {
  bool any = false;
  wide = false;
  for (size_t k = 0; k < from.size();) {
    Node &n = *from[k];
    n.pull(t);
    if (n.gone() && n.still) { trash.push_back(std::move(from[k])), from.erase(from.begin() + (ptrdiff_t)k); continue; }
    k++;
    if (n.still) continue;
    if (!any) { any = true, wide = n.two, std::copy(n.out[0], n.out[0] + BLOCK, l); if (wide) std::copy(n.out[1], n.out[1] + BLOCK, r); continue; }
    if (n.two && !wide) std::copy(l, l + BLOCK, r), wide = true;
    for (int i = 0; i < BLOCK; i++) l[i] += n.out[0][i];
    if (wide) { const float *s = n.out[n.two]; for (int i = 0; i < BLOCK; i++) r[i] += s[i]; }
  }
  return !any;
}
void Node::pull(int64_t t) {
  if (done == t) return;
  done = t;
  float *l = out[0], *r = out[1];
  if (kind == Kind::Osc || kind == Kind::Buffer) {
    still = true, two = false;
    if (over || start == NEVER) return;
    const int a = (int)std::clamp(std::ceil(start - (double)t), 0.0, (double)BLOCK), b = (int)std::clamp(std::ceil(stop - (double)t), 0.0, (double)BLOCK);
    if (b <= a) { if (stop <= (double)t || b < a) over = true; return; }
    const int n = b - a;
    if (a) std::fill(l, l + a, 0.f);
    if (b < BLOCK) std::fill(l + b, l + BLOCK, 0.f);
    float f[BLOCK], d[BLOCK];
    if (kind == Kind::Osc) {
      p[0]->fill(f, t);
      if (p[1]->fill(d, t)) { if (d[0]) { const float k = std::exp2(d[0] / 1200); for (float &x : f) x *= k; } }
      else for (int i = 0; i < BLOCK; i++) f[i] *= std::exp2(d[i] / 1200);
      sing(wave, pos, l + a, f + a, n);
    } else {
      if (!clip) { over = true; return; }
      const size_t size = clip->d[0].size();
      if (!begun) pos = std::min(offset * SR, (double)size);
      p[0]->fill(f, t);
      const double rate = f[0];
      two = !clip->d[1].empty();
      for (int c = 0; c <= (int)two; c++) {
        const float *s = clip->d[c].data();
        float *o = out[c] + a;
        if (c && a) std::fill(r, r + a, 0.f);
        if (c && b < BLOCK) std::fill(r + b, r + BLOCK, 0.f);
        double x = pos;
        for (int i = 0; i < n; i++, x += rate) {
          if (loop) while (x >= (double)size) x -= (double)size;
          else if (x >= (double)size) { std::fill(o + i, o + n, 0.f); break; }
          const size_t q = (size_t)x, w = q + 1 < size ? q + 1 : loop ? 0 : q;
          o[i] = s[q] + (s[w] - s[q]) * (float)(x - (double)q);
        }
      }
      pos += rate * n;
      if (loop) while (pos >= (double)size) pos -= (double)size;
      else if (pos >= (double)size) over = true;
    }
    begun = true, still = false;
    if (stop <= (double)(t + BLOCK)) over = true;
    return;
  }
  const bool none = mix(in, t, l, r, two);
  switch (kind) {
    case Kind::Out: still = none; break;
    case Kind::Gain: {
      if ((still = none)) break;
      float g[BLOCK];
      if (p[0]->fill(g, t)) { const float k = g[0]; if (k == 0) still = true; else if (k != 1) for (int c = 0; c <= (int)two; c++) for (float &x : out[c]) x *= k; }
      else for (int c = 0; c <= (int)two; c++) for (int i = 0; i < BLOCK; i++) out[c][i] *= g[i];
      break;
    }
    case Kind::Filter: {
      const double left = std::fabs(y1[0]) + std::fabs(y2[0]) + std::fabs(y1[1]) + std::fabs(y2[1]);
      if (none && left < 1e-7) { still = true; for (int k = 0; k < 2; k++) x1[k] = x2[k] = y1[k] = y2[k] = 0; break; }
      if (none) { two = y1[1] || y2[1]; std::fill(l, l + BLOCK, 0.f), std::fill(r, r + BLOCK, 0.f); }
      still = false;
      float f[BLOCK], d[BLOCK], qs[BLOCK];
      const bool flat = p[0]->fill(f, t), level = p[1]->fill(d, t);
      p[2]->fill(qs, t);
      const auto tune = [&](double at) {
        if (at == hz && qs[0] == q) return;
        hz = at, q = qs[0];
        const double x = std::clamp(at / (SR / 2.0), 0.0, 1.0), w = PI * x, s = std::sin(w), k = std::cos(w);
        if (pass != Band && x >= 1) { c[0] = pass == Low, c[1] = c[2] = c[3] = c[4] = 0; return; }
        const double al = pass == Band ? s / (2 * q) : s / (2 * std::pow(10.0, q / 20)), a0 = 1 / (1 + al);
        if (pass == Band) c[0] = al * a0, c[1] = 0, c[2] = -al * a0;
        else if (pass == Low) c[0] = c[2] = (1 - k) / 2 * a0, c[1] = 2 * c[0];
        else c[0] = c[2] = (1 + k) / 2 * a0, c[1] = -2 * c[0];
        c[3] = -2 * k * a0, c[4] = (1 - al) * a0;
      };
      const int step = flat && level ? BLOCK : 8; // 높이가 움직이면 여덟 표본마다 다시 맞춘다
      for (int i = 0; i < BLOCK; i += step) {
        const double at = (f[i] + f[i + step - 1]) * 0.5, by = (d[i] + d[i + step - 1]) * 0.5;
        tune(by ? at * std::exp2(by / 1200) : at);
        for (int k = 0; k <= (int)two; k++) {
          double a1 = x1[k], a2 = x2[k], b1 = y1[k], b2 = y2[k];
          for (int j = i; j < i + step; j++) { const double x = out[k][j], y = c[0] * x + c[1] * a1 + c[2] * a2 - c[3] * b1 - c[4] * b2; a2 = a1, a1 = x, b2 = b1, b1 = y, out[k][j] = (float)y; }
          x1[k] = a1, x2[k] = a2, y1[k] = b1, y2[k] = b2;
        }
      }
      break;
    }
    case Kind::Pan: {
      if ((still = none)) break;
      float v[BLOCK];
      const bool flat = p[0]->fill(v, t);
      float cs = 0, sn = 0;
      for (int i = 0; i < BLOCK; i++) {
        const float q = std::clamp(v[i], -1.f, 1.f);
        if (!i || !flat) { const float x = (float)((two ? (q <= 0 ? q + 1 : q) : (q + 1) / 2) * PI / 2); cs = std::cos(x), sn = std::sin(x); }
        const float L = l[i], R = two ? r[i] : L;
        if (!two) l[i] = L * cs, r[i] = L * sn;
        else if (q <= 0) l[i] = L + R * cs, r[i] = R * sn;
        else l[i] = L * cs, r[i] = R + L * sn;
      }
      two = true;
      break;
    }
    case Kind::Shape: {
      if ((still = none) || curve.empty()) break;
      const float top = (float)(curve.size() - 1);
      for (int k = 0; k <= (int)two; k++) for (float &x : out[k]) { const float v = std::clamp((x + 1) * 0.5f * top, 0.f, top); const size_t q = (size_t)v, w = std::min(q + 1, curve.size() - 1); x = curve[q] + (curve[w] - curve[q]) * (v - (float)q); }
      break;
    }
    case Kind::Delay: {
      if (line[0].empty()) line[0].assign(SR, 0), line[1].assign(SR, 0);
      quiet = none ? quiet + BLOCK : 0;
      if ((still = quiet > SR)) break;
      if (none) std::fill(l, l + BLOCK, 0.f), std::fill(r, r + BLOCK, 0.f), two = true; else if (!two) std::copy(l, l + BLOCK, r), two = true;
      float d[BLOCK];
      p[0]->fill(d, t);
      for (int i = 0; i < BLOCK; i++, at = (at + 1) % SR) {
        line[0][(size_t)at] = l[i], line[1][(size_t)at] = r[i];
        double x = at - std::clamp((double)d[i], 0.0, 0.9) * SR;
        if (x < 0) x += SR;
        const size_t q = (size_t)x % SR, w = (q + 1) % SR;
        const float k = (float)(x - std::floor(x));
        l[i] = line[0][q] + (line[0][w] - line[0][q]) * k, r[i] = line[1][q] + (line[1][w] - line[1][q]) * k;
      }
      break;
    }
    case Kind::Press: {
      quiet = none ? quiet + BLOCK : 0;
      if ((still = quiet > SR)) break; // 1초면 누르개도 제자리로 돌아와 있다
      if (none) std::fill(l, l + BLOCK, 0.f), std::fill(r, r + BLOCK, 0.f); else if (!two) std::copy(l, l + BLOCK, r);
      two = true;
      if (!press) press = std::make_unique<Graph::Press>(set);
      press->run(l, r, BLOCK);
      break;
    }
    case Kind::Hall: {
      if (none) std::fill(l, l + BLOCK, 0.f), std::fill(r, r + BLOCK, 0.f); else if (!two) std::copy(l, l + BLOCK, r);
      float x[2][BLOCK];
      std::copy(l, l + BLOCK, x[0]), std::copy(r, r + BLOCK, x[1]);
      const float *const from[2] = {x[0], x[1]};
      float *const to[2] = {l, r};
      two = true, still = !hall || !hall->run(from, to, none);
      break;
    }
    default: break;
  }
}

// ------------------------------------------------ 두 실이 만나는 곳
NodeP out;
static std::mutex gate;
struct Batch { vector<Order> v; int64_t origin; };
static vector<Batch> coming;
static std::atomic<int64_t> made{0};
static vector<NodeP> waste; // gate 가 지킨다
int64_t frame() { return made; }
void open() { waves(), out = std::make_shared<Node>(Kind::Out); }
void send(vector<Order> &&v, int64_t origin) {
  std::lock_guard<std::mutex> l(gate);
  coming.push_back({std::move(v), origin});
}
void sweepTrash() {
  vector<NodeP> v;
  { std::lock_guard<std::mutex> l(gate); v.swap(waste); }
}
static void apply(Batch &b, int64_t at) {
  const double by = (double)std::max<int64_t>(0, at - b.origin);
  for (Order &o : b.v) switch (o.what) {
    case Order::Fresh: for (auto &p : o.a->p) p->shift(by); if (o.a->start != NEVER) o.a->start += by; if (o.a->stop != NEVER) o.a->stop += by; break;
    case Order::Link: (o.param < 0 ? o.b->in : o.b->p[(size_t)o.param]->in).push_back(std::move(o.a)); break;
    case Order::Event: o.e.t += by, o.a->p[(size_t)o.param]->put(o.e); break;
    case Order::Base: { Param &p = *o.a->p[(size_t)o.param]; if (p.ev.empty()) p.base = (float)o.e.v; else p.put({(double)at, o.e.v, 's'}); break; }
    case Order::Start: if (o.a->start == NEVER) o.a->start = o.e.t + by, o.a->offset = o.e.v; break;
    case Order::Stop: o.a->stop = o.e.t + by; break;
  }
}
void render(float *o, int n) {
  static vector<Batch> now;
  for (int i = 0; i < n; i += BLOCK) {
    const int64_t at = made;
    if (gate.try_lock()) {
      now.swap(coming);
      if (!trash.empty()) for (NodeP &p : trash) waste.push_back(std::move(p));
      trash.clear(), gate.unlock();
    }
    for (Batch &b : now) apply(b, at);
    now.clear();
    out->pull(at);
    if (out->still) std::fill(o + i * 2, o + (i + BLOCK) * 2, 0.f);
    else { const float *l = out->out[0], *r = out->out[out->two]; for (int k = 0; k < BLOCK; k++) o[(i + k) * 2] = l[k], o[(i + k) * 2 + 1] = r[k]; }
    made = at + BLOCK;
  }
}
} // namespace Graph
