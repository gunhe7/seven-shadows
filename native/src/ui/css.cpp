// 스타일: CSS 파일을 읽고, 요소마다 맞는 규칙을 골라 값을 셈하고, 움직임(transition, animation)을 섞는다
#include <algorithm>
#include "select.hpp"

namespace Ui {
double Len::at(double base) const {
  if (k != Val) return NAN;
  double v = px + (pct ? pct * base / 100 : 0);
  if (ex) { double m = NAN; for (const Len &q : ex->a) { const double p = q.at(base); if (p != p) return NAN; if (m != m || (ex->most ? p > m : p < m)) m = p; } v += m; }
  return v;
}

namespace {
struct Ctx { const Style *up; double em, vw, vh, cqw, cqh; const Flow *font = nullptr; };
using Decl = Say;
using Block = vector<Decl>;
struct Rule { Rules::Complex sel; std::shared_ptr<const Block> body; int order, cond; bool fickle = false, rolls = false; std::array<unsigned long long, 4> need{}; vector<string> reads; bool mimics = false; }; // need: 윗사람에게 있어야 하는 이름들. reads: 읽는 변수들. mimics: 물려받지 않는 것을 부모에게서 가져온다(inherit). fickle: 속성의 값을 읽는다. rolls: --이름 을 천천히 바꾼다
struct Cond { string say; bool yes = true; };
vector<Rule> rules;
vector<Cond> conds;
std::unordered_map<string, vector<int>> index, pseudos; // 마지막 이름 -> 규칙들
std::unordered_map<string, vector<Key>> frames; // @keyframes
struct Own { bool passes = true; string first; }; // @property 로 알린 이름
std::unordered_map<string, Own> known;
struct Watch { Rules::Compound who, what; }; // :has 가 붙은 도막
vector<Watch> watches;
vector<Rules::Compound> hoverers; // :hover 가 붙은 도막들

string_view trim(string_view s) { while (!s.empty() && isspace((u8)s.front())) s.remove_prefix(1); while (!s.empty() && isspace((u8)s.back())) s.remove_suffix(1); return s; }
/** 괄호와 따옴표 밖에서만 나눈다 */
vector<string_view> split(string_view s, char by) {
  vector<string_view> v;
  int d = 0;
  char q = 0;
  size_t a = 0;
  for (size_t i = 0; i <= s.size(); i++) {
    if (i == s.size() || (!d && !q && s[i] == by)) { v.push_back(trim(s.substr(a, i - a))), a = i + 1; continue; }
    if (q) { if (s[i] == q) q = 0; } else if (s[i] == '"' || s[i] == '\'') q = s[i]; else if (s[i] == '(') d++; else if (s[i] == ')') d--;
  }
  return v;
}
/** 빈칸으로 나눈 낱말. / 는 따로 한 낱말 */
vector<string_view> words(string_view s) {
  vector<string_view> v;
  int d = 0;
  char q = 0;
  size_t a = 0;
  const auto cut = [&](size_t i) { if (i > a) v.push_back(s.substr(a, i - a)); a = i + 1; };
  for (size_t i = 0; i < s.size(); i++) {
    if (q) { if (s[i] == q) q = 0; } else if (s[i] == '"' || s[i] == '\'') q = s[i]; else if (s[i] == '(') d++; else if (s[i] == ')') d--;
    else if (!d && isspace((u8)s[i])) cut(i);
    else if (!d && s[i] == '/') cut(i), v.push_back(s.substr(i, 1));
  }
  cut(s.size());
  return v;
}

// ------------------------------------------------ 셈
struct Num { double v = 0, pct = 0; char unit = 0; std::shared_ptr<const Expr> ex; }; // unit: 0 수, p 길이, d 각도, s 시간
Len toLen(const Num &n) { Len l = Len::of(n.v, n.pct); l.ex = n.ex; return l; }
struct Calc {
  string_view s;
  const Ctx &c;
  size_t i = 0;
  void gap() { while (i < s.size() && isspace((u8)s[i])) i++; }
  Num sum() {
    Num a = prod();
    for (;;) {
      gap();
      if (i + 1 >= s.size() || (s[i] != '+' && s[i] != '-') || !isspace((u8)s[i + 1])) return a;
      const double k = s[i++] == '+' ? 1 : -1;
      const Num b = prod();
      a.v += k * b.v, a.pct += k * b.pct;
      if (b.unit) a.unit = b.unit;
      if (b.ex) a.ex = b.ex;
    }
  }
  Num prod() {
    Num a = one();
    for (;;) {
      gap();
      if (i >= s.size() || (s[i] != '*' && s[i] != '/')) return a;
      const bool mul = s[i++] == '*';
      Num b = one();
      if (mul && !a.unit) std::swap(a, b);
      const double k = mul ? b.v : 1 / b.v;
      a.v *= k, a.pct *= k;
      if (a.ex) { auto e = std::make_shared<Expr>(*a.ex); if (k < 0) e->most = !e->most; for (Len &l : e->a) l.px *= k, l.pct *= k; a.ex = e; }
    }
  }
  Num one() {
    gap();
    if (i >= s.size()) return {};
    if (s[i] == '(') { i++; const Num n = sum(); gap(), i++; return n; }
    if (isalpha((u8)s[i])) {
      size_t a = i;
      while (i < s.size() && (isalpha((u8)s[i]) || s[i] == '-')) i++;
      const string_view f = s.substr(a, i - a);
      if (i >= s.size() || s[i] != '(') return {};
      i++;
      vector<Num> v;
      for (;;) { v.push_back(sum()), gap(); if (i >= s.size() || s[i++] != ',') break; }
      if (f == "calc") return v[0];
      const auto pickOne = [&](bool most, vector<Num> l) {
        bool rel = false;
        char u = 0;
        for (const Num &n : l) rel |= n.pct != 0 || n.ex, u = n.unit ? n.unit : u;
        if (!rel) { Num m = l[0]; for (const Num &n : l) if (most ? n.v > m.v : n.v < m.v) m = n; m.unit = u; return m; }
        auto e = std::make_shared<Expr>();
        e->most = most;
        for (const Num &n : l) e->a.push_back(toLen(n));
        Num m;
        m.unit = 'p', m.ex = e;
        return m;
      };
      if (f == "clamp" && v.size() == 3) return pickOne(true, {v[0], pickOne(false, {v[1], v[2]})});
      return pickOne(f == "max", v);
    }
    char *end;
    char buf[32];
    size_t n = 0;
    for (size_t k = i; k < s.size() && n < 31 && (isdigit((u8)s[k]) || s[k] == '.' || s[k] == '-' || s[k] == '+' || (s[k] == 'e' && k + 1 < s.size() && (isdigit((u8)s[k + 1]) || s[k + 1] == '-'))); k++) { if (n && (s[k] == '-' || s[k] == '+') && buf[n - 1] != 'e') break; buf[n++] = s[k]; }
    buf[n] = 0;
    const double v = std::strtod(buf, &end);
    if (!n) { i++; return {}; }
    i += n;
    size_t a = i;
    while (i < s.size() && (isalpha((u8)s[i]) || s[i] == '%')) i++;
    const string_view u = s.substr(a, i - a);
    if (u.empty()) return {v};
    if (u == "px") return {v, 0, 'p'};
    if (u == "%") return {0, v, 'p'};
    if (u == "em") return {v * c.em, 0, 'p'};
    if (u == "ch") return {v * (c.font ? widthOf(*shape(*c.font, "0")) : c.em / 2), 0, 'p'};
    if (u == "rem") return {v * 16, 0, 'p'};
    if (u == "vw" || u == "dvw") return {v * c.vw / 100, 0, 'p'};
    if (u == "vh" || u == "dvh") return {v * c.vh / 100, 0, 'p'};
    if (u == "vmin") return {v * std::min(c.vw, c.vh) / 100, 0, 'p'};
    if (u == "vmax") return {v * std::max(c.vw, c.vh) / 100, 0, 'p'};
    if (u == "cqw") return {v * c.cqw / 100, 0, 'p'};
    if (u == "cqh") return {v * c.cqh / 100, 0, 'p'};
    if (u == "deg") return {v, 0, 'd'};
    if (u == "turn") return {v * 360, 0, 'd'};
    if (u == "ms") return {v / 1000, 0, 's'};
    if (u == "s") return {v, 0, 's'};
    if (u == "fr") return {v, 0, 'f'};
    return {v};
  }
};
Num num(string_view s, const Ctx &c) { Calc q{trim(s), c}; return q.sum(); }
double px(string_view s, const Ctx &c) { return num(s, c).v; }
bool isNum(string_view s) { return !s.empty() && (isdigit((u8)s[0]) || s[0] == '.' || s[0] == '-' || s[0] == '+' || s.starts_with("calc(") || s.starts_with("min(") || s.starts_with("max(") || s.starts_with("clamp(")); }
Len len(string_view s, const Ctx &c) {
  s = trim(s);
  Len l;
  if (s == "auto" || s == "none" || s == "normal" || s.empty()) return l;
  if (s == "min-content") return l.k = Len::MinC, l;
  if (s == "max-content") return l.k = Len::MaxC, l;
  if (s == "fit-content") return l.k = Len::Fit, l;
  return toLen(num(s, c));
}

// ------------------------------------------------ 색, 그림, 그림자
string_view inside(string_view s) { const size_t a = s.find('('); return s.substr(a + 1, s.rfind(')') - a - 1); }
Color color(string_view s, const Color &cur, const Ctx &c) {
  s = trim(s);
  if (s == "currentColor" || s == "currentcolor") return cur;
  if (s.starts_with("rgb") && s.find(',') == s.npos) { // rgb(1 2 3 / 40%)
    const auto w = words(inside(s));
    const auto f = [&](size_t i) { const Num n = i < w.size() ? num(w[i], c) : Num{}; return n.pct ? n.pct / 100 : n.v / 255; };
    double a = 1;
    if (w.size() > 4) { const Num n = num(w[4], c); a = n.pct ? n.pct / 100 : n.v; }
    return {clampd(f(0)), clampd(f(1)), clampd(f(2)), clampd(a)};
  }
  if (s.starts_with("color-mix(")) {
    const auto v = split(inside(s), ',');
    Color q[2];
    double p[2] = {-1, -1};
    for (int i = 0; i < 2; i++) { const auto w = words(v[i + 1]); q[i] = color(w[0], cur, c); if (w.size() > 1) p[i] = num(w[1], c).pct / 100; }
    if (p[0] < 0 && p[1] < 0) p[0] = p[1] = 0.5; else if (p[0] < 0) p[0] = 1 - p[1]; else if (p[1] < 0) p[1] = 1 - p[0];
    const double sum = p[0] + p[1], a = p[0] / sum, b = p[1] / sum, al = q[0].a * a + q[1].a * b;
    if (al <= 0) return {0, 0, 0, 0};
    const auto ch = [&](double x, double y) { return (x * q[0].a * a + y * q[1].a * b) / al; };
    return {ch(q[0].r, q[1].r), ch(q[0].g, q[1].g), ch(q[0].b, q[1].b), al * std::min(1.0, sum)};
  }
  if (s == "gold") return css("#ffd700");
  if (s == "red") return css("#f00");
  return css(s);
}
bool isColor(string_view s) { return !s.empty() && (s[0] == '#' || s.starts_with("rgb") || s.starts_with("color-mix(") || s == "transparent" || s == "currentColor" || s == "white" || s == "black" || s == "red" || s == "gold"); }
Len place(string_view s, const Ctx &c) { return s == "left" || s == "top" ? Len::of(0) : s == "right" || s == "bottom" ? Len::of(0, 100) : s == "center" ? Len::of(0, 50) : len(s, c); }
void places(const vector<string_view> &w, size_t a, size_t n, Len &x, Len &y, const Ctx &c) {
  if (!n) return;
  if (n == 1) { const bool v = w[a] == "top" || w[a] == "bottom"; x = v ? Len::of(0, 50) : place(w[a], c), y = v ? place(w[a], c) : Len::of(0, 50); return; }
  if (n > 2) { // right 3px bottom 3px: 그 변에서 떨어진 만큼
    x = y = Len::of(0, 50);
    for (size_t i = a; i < a + n; i++) {
      const bool far = w[i] == "right" || w[i] == "bottom", tall = w[i] == "top" || w[i] == "bottom";
      if (w[i] == "center") continue;
      Len &q = tall ? y : x;
      q = place(w[i], c);
      if (i + 1 < a + n && isNum(w[i + 1])) { const Len d = len(w[++i], c); q = far ? Len::of(-d.px, 100 - d.pct) : d; }
    }
    return;
  }
  const bool swap = w[a] == "top" || w[a] == "bottom" || w[a + 1] == "left" || w[a + 1] == "right";
  x = place(w[a + swap], c), y = place(w[a + !swap], c);
}
Image image(string_view s, const Color &cur, const Ctx &c) {
  Image g;
  if (s.starts_with("url(")) { string_view u = inside(s); if (u[0] == '"' || u[0] == '\'') u = u.substr(1, u.size() - 2); while (u.starts_with("../")) u.remove_prefix(3); g.k = Image::Url, g.url = u; return g; }
  if (s.starts_with("repeating-")) g.repeat = true, s.remove_prefix(10);
  g.k = s.starts_with("linear") ? Image::Linear : s.starts_with("radial") ? Image::Radial : s.starts_with("conic") ? Image::Conic : Image::None;
  if (g.k == Image::None) return g;
  auto v = split(inside(s), ',');
  const auto odd = [&](string_view why) { if (proof) fprintf(stderr, "이상한 그림(%.*s): %.*s\n", (int)why.size(), why.data(), (int)s.size(), s.data()); return Image{}; }; // 크롬처럼 없는 것으로 친다
  if (v.empty()) return odd("빈 것");
  const auto head = words(v[0]);
  if (head.empty()) return odd("첫 칸");
  size_t from = 0;
  if (g.k == Image::Linear) {
    if (head[0] == "to") { from = 1, g.side = 0; for (const auto &q : head) g.side |= q == "top" ? 1 : q == "right" ? 2 : q == "bottom" ? 4 : q == "left" ? 8 : 0; }
    else if (const Num n = isNum(head[0]) ? num(head[0], c) : Num{}; n.unit == 'd') g.angle = n.v, from = 1;
  } else if (!isColor(head[0])) {
    from = 1;
    size_t at = 0;
    while (at < head.size() && head[at] != "at") at++;
    if (at < head.size()) places(head, at + 1, head.size() - at - 1, g.cx, g.cy, c);
    vector<string_view> sz;
    for (size_t i = 0; i < at; i++) { if (head[i] == "circle") g.circle = true; else if (head[i] == "closest-side") g.closest = true; else if (head[i] == "from") g.angle = num(head[++i], c).v; else if (isNum(head[i])) sz.push_back(head[i]); }
    if (sz.size() == 1) g.circle = true, g.rx = g.ry = len(sz[0], c);
    if (sz.size() == 2) g.rx = len(sz[0], c), g.ry = len(sz[1], c);
  }
  if (g.k == Image::Conic && !from) g.angle = 0;
  if (g.k == Image::Conic && from && g.angle == 180) g.angle = 0;
  for (size_t i = from; i < v.size(); i++) {
    const auto w = words(v[i]);
    if (w.empty()) return odd("빈 칸");
    const Color q = color(w[0], cur, c);
    const auto stop = [&](string_view t) { const Num n = num(t, c); return n.unit == 'd' ? Len::of(0, n.v / 3.6) : toLen(n); };
    if (w.size() == 1) g.stops.push_back({q, {}, false});
    for (size_t j = 1; j < w.size(); j++) g.stops.push_back({q, stop(w[j]), true});
  }
  return g;
}
Shadow shadow(string_view s, const Color &cur, const Ctx &c) {
  Shadow o;
  o.c = cur;
  float *f[4] = {&o.x, &o.y, &o.blur, &o.spread};
  int n = 0;
  for (const auto &w : words(s)) if (w == "inset") o.inset = true; else if (isNum(w) && n < 4) *f[n++] = (float)px(w, c); else o.c = color(w, cur, c);
  return o;
}
vector<Shadow> shadows(string_view s, const Color &cur, const Ctx &c) { vector<Shadow> v; if (s != "none") for (const auto &q : split(s, ',')) v.push_back(shadow(q, cur, c)); return v; }
Layer layer(string_view s, Color &bg, const Color &cur, const Ctx &c) {
  Layer l;
  vector<string_view> at, size;
  bool slash = false;
  for (const auto &w : words(s)) {
    if (w == "/") slash = true;
    else if (w.starts_with("url(") || w.find("gradient(") != w.npos) l.img = image(w, cur, c);
    else if (w == "no-repeat") l.repeat = false;
    else if (w == "repeat") l.repeat = true;
    else if (w == "padding-box" || w == "border-box") l.inner = w == "padding-box";
    else if (isColor(w)) bg = color(w, cur, c);
    else if (w == "none") continue;
    else (slash ? size : at).push_back(w);
  }
  places(at, 0, at.size(), l.x, l.y, c);
  if (!size.empty()) { if (size[0] == "cover") l.fit = 1; else if (size[0] == "contain") l.fit = 2; else l.w = len(size[0], c), l.h = size.size() > 1 ? len(size[1], c) : Len{}; }
  return l;
}
Ease ease(string_view s) {
  if (s == "linear") return {0, 0, 1, 1};
  if (s == "ease-in") return {0.42f, 0, 1, 1};
  if (s == "ease-out") return {0, 0, 0.58f, 1};
  if (s == "ease-in-out") return {0.42f, 0, 0.58f, 1};
  if (s.starts_with("step")) { if (s == "step-start") return {9, 1, 1, 0}; if (s == "step-end") return {9, 1, 0, 0}; const auto v = split(inside(s), ','); return {9, std::max(1.f, std::strtof(string(v[0]).c_str(), nullptr)), v.size() > 1 && (v[1] == "start" || v[1] == "jump-start") ? 1.f : 0.f, 0}; }
  if (!s.starts_with("cubic")) return {0.25f, 0.1f, 0.25f, 1};
  Ease e{};
  int i = 0;
  for (const auto &q : split(inside(s), ',')) if (i < 4) e[i++] = std::strtof(string(q).c_str(), nullptr);
  return e;
}
bool isEase(string_view s) { return s.starts_with("cubic") || s.starts_with("step") || s == "linear" || s.starts_with("ease"); }
Track track(string_view s, const Ctx &c) {
  Track t;
  const auto one = [&](string_view q, bool hi) { if (const Num n = isNum(q) ? num(q, c) : Num{}; n.unit == 'f') { if (hi) t.fr = (float)n.v; return Len{}; } return len(q, c); };
  if (s.starts_with("minmax(")) { const auto v = split(inside(s), ','); t.lo = one(v[0], false), t.hi = one(v[1], true); } else t.lo = t.hi = one(s, true);
  return t;
}
Tracks tracks(string_view s, const Ctx &c) {
  Tracks t;
  if (s != "none") for (const auto &w : words(s)) {
    if (!w.starts_with("repeat(")) { t.v.push_back(track(w, c)); continue; }
    const auto v = split(inside(w), ',');
    string_view rest = trim(inside(w).substr(v[0].size() + 1));
    if (rest[0] == ',') rest = trim(rest.substr(1));
    if (v[0].starts_with("auto")) { t.filled = true, t.fill = track(rest, c); continue; }
    for (int n = (int)num(v[0], c).v; n-- > 0;) for (const auto &q : words(rest)) t.v.push_back(track(q, c));
  }
  return t;
}
Cells cells(string_view a, string_view b, const Ctx &c) {
  Cells o;
  const auto one = [&](string_view s, int &line) { if (s.starts_with("span")) o.span = std::max(1, atoi(string(s.substr(4)).c_str())); else if (isNum(s)) line = (int)num(s, c).v; };
  one(a, o.a), one(b, o.b);
  return o;
}
At at(string_view s) {
  static const std::unordered_map<string_view, At> M = {{"stretch", At::stretch}, {"start", At::start}, {"flex-start", At::start}, {"left", At::start}, {"center", At::center}, {"end", At::end}, {"flex-end", At::end}, {"right", At::end}, {"baseline", At::baseline}, {"space-between", At::between}, {"space-around", At::around}, {"space-evenly", At::evenly}};
  const auto f = M.find(s);
  return f == M.end() ? At::normal : f->second;
}
void fontOf(Style &s, string_view v, const Ctx &c) {
  if (v == "inherit") { const Flow &p = c.up->f; s.f.family = p.family, s.f.fs = p.fs, s.f.weight = p.weight, s.f.italic = p.italic, s.f.lhNum = p.lhNum, s.f.lhPx = p.lhPx; return; }
  s.f.weight = 400, s.f.italic = false, s.f.lhNum = s.f.lhPx = 0;
  const auto w = words(v);
  size_t i = 0;
  for (; i < w.size(); i++) { if (w[i] == "bold") s.f.weight = 700; else if (w[i] == "italic") s.f.italic = true; else if (w[i].size() == 3 && isdigit((u8)w[i][0]) && isdigit((u8)w[i][2])) s.f.weight = atoi(string(w[i]).c_str()); else if (w[i] != "normal") break; }
  if (i >= w.size()) return;
  const Num n = num(w[i], c);
  s.f.fs = (float)(n.pct ? n.pct * c.em / 100 : n.v), i++;
  if (i + 1 < w.size() && w[i] == "/") { Ctx in = c; in.em = s.f.fs; const Num l = num(w[i + 1], in); l.unit ? s.f.lhPx = (float)l.v : s.f.lhNum = (float)l.v; i += 2; }
  if (i < w.size()) s.f.family = string(w[i].data(), v.data() + v.size() - w[i].data());
}

// ------------------------------------------------ 이름마다 하는 일
using Put = void (*)(Style &, string_view, const Ctx &);
#define P [](Style & s, string_view v, const Ctx &c)
template <class F> void four(string_view v, F put) { const auto w = words(v); if (w.empty()) return; put(0, w[0]), put(1, w[w.size() > 1 ? 1 : 0]), put(2, w[w.size() > 2 ? 2 : 0]), put(3, w[w.size() > 3 ? 3 : w.size() > 1 ? 1 : 0]); }
float thin(double w) { const double k = doc.ratio; return (float)(w > 0 && w * k < 1 ? 1 / k : floor(w * k + 1e-6) / k); } // 테두리는 화면의 점에 맞춘다
void line(Style &s, int i, string_view v, const Ctx &c) { // border-top 같은 한 변
  float n = 3;
  u8 solid = 0;
  Color q = s.l.color;
  for (const auto &w : words(v)) if (w == "solid") solid = 1; else if (w == "dashed" || w == "dotted") solid = 2; else if (w == "none") n = 0; else if (isNum(w)) n = (float)px(w, c); else q = color(w, s.l.color, c);
  s.f.bor[i] = thin(n), s.l.borS[i] = solid, s.l.borC[i] = q;
}
const std::unordered_map<string_view, Put> &props() {
  static const std::unordered_map<string_view, Put> M = {
      {"display", P { static const std::unordered_map<string_view, Disp> D = {{"none", Disp::none}, {"block", Disp::block}, {"-webkit-box", Disp::block}, {"list-item", Disp::block}, {"inline", Disp::inl}, {"inline-block", Disp::inlineBlock}, {"flex", Disp::flex}, {"inline-flex", Disp::inlineFlex}, {"grid", Disp::grid}, {"inline-grid", Disp::inlineGrid}, {"contents", Disp::contents}, {"table", Disp::table}}; if (const auto f = D.find(v); f != D.end()) s.f.disp = f->second; }},
      {"position", P { s.f.pos = v == "relative" || v == "sticky" ? Pos::relative : v == "absolute" ? Pos::absolute : v == "fixed" ? Pos::fixed : Pos::flow; }},
      {"top", P { s.f.in[0] = len(v, c); }}, {"right", P { s.f.in[1] = len(v, c); }}, {"bottom", P { s.f.in[2] = len(v, c); }}, {"left", P { s.f.in[3] = len(v, c); }},
      {"inset", P { four(v, [&](int i, string_view q) { s.f.in[i] = len(q, c); }); }},
      {"width", P { s.f.w = len(v, c); }}, {"height", P { s.f.h = len(v, c); }}, {"min-width", P { s.f.minW = len(v, c); }}, {"min-height", P { s.f.minH = len(v, c); }}, {"max-width", P { s.f.maxW = len(v, c); }}, {"max-height", P { s.f.maxH = len(v, c); }},
      {"aspect-ratio", P { if (v == "auto") { s.f.ratio = 0; return; } const auto w = words(v); s.f.ratio = (float)(num(w[0], c).v / (w.size() > 2 ? num(w[2], c).v : 1)); }},
      {"box-sizing", P { s.f.content = v == "content-box"; }},
      {"margin", P { four(v, [&](int i, string_view q) { s.f.mar[i] = len(q, c); }); }},
      {"margin-top", P { s.f.mar[0] = len(v, c); }}, {"margin-right", P { s.f.mar[1] = len(v, c); }}, {"margin-bottom", P { s.f.mar[2] = len(v, c); }}, {"margin-left", P { s.f.mar[3] = len(v, c); }},
      {"padding", P { four(v, [&](int i, string_view q) { s.f.pad[i] = len(q, c); }); }},
      {"padding-top", P { s.f.pad[0] = len(v, c); }}, {"padding-right", P { s.f.pad[1] = len(v, c); }}, {"padding-bottom", P { s.f.pad[2] = len(v, c); }}, {"padding-left", P { s.f.pad[3] = len(v, c); }},
      {"border", P { for (int i = 0; i < 4; i++) line(s, i, v, c); s.l.edge = {}; }},
      {"border-top", P { line(s, 0, v, c); }}, {"border-right", P { line(s, 1, v, c); }}, {"border-bottom", P { line(s, 2, v, c); }}, {"border-left", P { line(s, 3, v, c); }},
      {"margin-inline", P { const auto w = words(v); s.f.mar[3] = len(w[0], c), s.f.mar[1] = len(w[w.size() > 1], c); }}, {"margin-block", P { const auto w = words(v); s.f.mar[0] = len(w[0], c), s.f.mar[2] = len(w[w.size() > 1], c); }},
      {"padding-inline", P { const auto w = words(v); s.f.pad[3] = len(w[0], c), s.f.pad[1] = len(w[w.size() > 1], c); }}, {"padding-block", P { const auto w = words(v); s.f.pad[0] = len(w[0], c), s.f.pad[2] = len(w[w.size() > 1], c); }},
      {"border-block", P { line(s, 0, v, c), line(s, 2, v, c); }},
      {"border-width", P { four(v, [&](int i, string_view q) { s.f.bor[i] = thin(px(q, c)); }); }},
      {"border-bottom-width", P { s.f.bor[2] = thin(px(v, c)); }}, {"border-top-width", P { s.f.bor[0] = thin(px(v, c)); }}, {"border-right-width", P { s.f.bor[1] = thin(px(v, c)); }}, {"border-left-width", P { s.f.bor[3] = thin(px(v, c)); }},
      {"border-style", P { for (int i = 0; i < 4; i++) s.l.borS[i] = v == "solid" ? 1 : v == "dashed" || v == "dotted" ? 2 : 0; }},
      {"border-color", P { four(v, [&](int i, string_view q) { s.l.borC[i] = color(q, s.l.color, c); }); }}, {"border-top-color", P { s.l.borC[0] = color(v, s.l.color, c); }}, {"border-right-color", P { s.l.borC[1] = color(v, s.l.color, c); }}, {"border-bottom-color", P { s.l.borC[2] = color(v, s.l.color, c); }}, {"border-left-color", P { s.l.borC[3] = color(v, s.l.color, c); }},
      {"border-image", P {
         s.l.edge = {};
         if (v == "none") return;
         int part = 0, n[2] = {};
         string_view q[2][4];
         for (const auto &w : words(v)) { if (w == "/") part++; else if (w.starts_with("url(") || w.find("gradient(") != w.npos) s.l.edge.img = image(w, s.l.color, c); else if (w == "fill") s.l.edge.fill = true; else if (part < 2 && n[part] < 4 && isNum(w)) q[part][n[part]++] = w; }
         const auto get = [&](int p, int i) { return n[p] > i ? q[p][i] : i == 3 && n[p] > 1 ? q[p][1] : i > 0 && n[p] ? q[p][0] : string_view("1"); };
         for (int i = 0; i < 4; i++) { s.l.edge.slice[i] = (float)num(get(0, i), c).v; if (n[1]) { const Num m = num(get(1, i), c); if (m.unit || m.v == 0) s.l.edge.w[i] = toLen(m); else s.l.edge.scale[i] = (float)m.v; } }
       }},
      {"border-image-source", P { s.l.edge.img = image(v, s.l.color, c); }},
      {"border-image-width", P { four(v, [&](int i, string_view q) { s.l.edge.w[i] = len(q, c); }); }},
      {"border-radius", P { if (v == "inherit") { for (int i = 0; i < 4; i++) s.l.rad[i] = c.up->l.rad[i]; return; } four(v, [&](int i, string_view q) { s.l.rad[i] = len(q, c); }); }},
      {"border-bottom-right-radius", P { s.l.rad[2] = len(v, c); }}, {"border-top-left-radius", P { s.l.rad[0] = len(v, c); }}, {"border-top-right-radius", P { s.l.rad[1] = len(v, c); }}, {"border-bottom-left-radius", P { s.l.rad[3] = len(v, c); }},
      {"border-collapse", P { s.f.merged = v == "collapse"; }},
      {"background", P { if (v == "inherit") { s.l.bgs = c.up->l.bgs, s.l.bg = c.up->l.bg; return; } s.l.bgs.clear(), s.l.bg = {0, 0, 0, 0}, s.l.clipText = false; for (const auto &q : split(v, ',')) { Layer l = layer(q, s.l.bg, s.l.color, c); if (l.img.k || l.fit || q.find(' ') != q.npos) s.l.bgs.push_back(std::move(l)); } }}, // 그림 없는 겹도 자리와 크기는 남긴다: 그림만 나중에 정하는 곳이 있다
      {"background-repeat", P { for (Layer &l : s.l.bgs) l.repeat = v == "repeat"; }},
      {"background-color", P { s.l.bg = color(v, s.l.color, c); }},
      {"background-image", P { const auto was = std::move(s.l.bgs); s.l.bgs.clear(); size_t i = 0; for (const auto &q : split(v, ',')) { Layer l = was.empty() ? Layer{} : was[i++ % was.size()]; l.img = image(q, s.l.color, c); if (l.img.k) s.l.bgs.push_back(l); } }},
      {"background-position", P { const auto q = split(v, ','); for (size_t i = 0; i < s.l.bgs.size(); i++) { const auto w = words(q[i % q.size()]); places(w, 0, w.size(), s.l.bgs[i].x, s.l.bgs[i].y, c); } }},
      {"background-position-x", P { for (Layer &l : s.l.bgs) l.x = place(v, c); }}, {"background-position-y", P { for (Layer &l : s.l.bgs) l.y = place(v, c); }},
      {"background-size", P { const auto w = words(v); for (Layer &l : s.l.bgs) { l.fit = v == "cover" ? 1 : v == "contain" ? 2 : 0; if (!l.fit) l.w = len(w[0], c), l.h = w.size() > 1 ? len(w[1], c) : Len{}; } }},
      {"background-clip", P { s.l.clipText = v == "text"; for (Layer &l : s.l.bgs) l.inner = v == "padding-box"; }}, {"-webkit-background-clip", P { s.l.clipText = v == "text"; }},
      {"mask", P { s.l.mask.clear(); Color none; if (v != "none") for (const auto &q : split(v, ',')) s.l.mask.push_back(layer(q, none, s.l.color, c)); }},
      {"mask-image", P { s.l.mask.clear(); if (v != "none") for (const auto &q : split(v, ',')) { Layer l; l.img = image(q, s.l.color, c); s.l.mask.push_back(l); } }},
      {"-webkit-mask", P { s.l.mask.clear(); Color none; if (v != "none") for (const auto &q : split(v, ',')) s.l.mask.push_back(layer(q, none, s.l.color, c)); }}, {"-webkit-mask-image", P { s.l.mask.clear(); if (v != "none") for (const auto &q : split(v, ',')) { Layer l; l.img = image(q, s.l.color, c); s.l.mask.push_back(l); } }},
      {"mask-composite", P { s.l.both = v == "intersect"; }},
      {"color", P { s.l.color = v == "inherit" ? c.up->l.color : color(v, c.up->l.color, c); }},
      {"opacity", P { s.l.opacity = (float)clampd(num(v, c).v); }},
      {"visibility", P { s.l.visible = v != "hidden"; }}, {"pointer-events", P { s.l.events = v != "none"; }},
      {"font", P { fontOf(s, v, c); }},
      {"font-size", P { const Num n = num(v, c); s.f.fs = (float)(n.v + n.pct * c.em / 100); }},
      {"font-weight", P { s.f.weight = v == "bold" ? 700 : v == "normal" ? 400 : v == "inherit" ? c.up->f.weight : atoi(string(v).c_str()); }},
      {"font-family", P { s.f.family = v == "inherit" ? c.up->f.family : string(v); }},
      {"font-style", P { s.f.italic = v == "italic"; }},
      {"line-height", P { s.f.lhNum = s.f.lhPx = 0; if (v == "normal") return; const Num n = num(v, c); if (!n.unit) s.f.lhNum = (float)n.v; else s.f.lhPx = (float)(n.v + n.pct * c.em / 100); }},
      {"letter-spacing", P { s.f.ls = v == "normal" ? 0 : (float)px(v, c); }},
      {"text-indent", P { s.f.indent = len(v, c); }},
      {"text-align", P { s.f.align = v == "center" ? 1 : v == "right" || v == "end" ? 2 : 0; }},
      {"white-space", P { s.f.white = v == "nowrap" ? 1 : v == "pre-line" ? 2 : 0; }},
      {"word-break", P { s.f.keep = v == "keep-all"; }}, {"overflow-wrap", P { s.f.anywhere = v == "anywhere"; }},
      {"vertical-align", P { s.f.va = v == "middle" ? 1 : v == "top" || v == "text-top" ? 2 : v == "bottom" || v == "text-bottom" ? 3 : 0; s.f.vaPx = isNum(v) ? (float)px(v, c) : v == "super" ? s.f.fs / 3 : 0; }},
      {"text-transform", P { s.f.upper = v == "uppercase" ? 1 : v == "lowercase" ? 2 : 0; }}, {"writing-mode", P { s.f.vert = v.starts_with("vertical") ? 1 : 0; }}, {"text-orientation", P { if (s.f.vert && v == "upright") s.f.vert = 2; }},
      {"-webkit-line-clamp", P { s.f.most = atoi(string(v).c_str()); }},
      {"text-overflow", P { s.f.dots = v == "ellipsis"; }}, {"font-variant-numeric", P { s.f.tnum = v == "tabular-nums"; }},
      {"text-decoration", P { s.l.under = v.starts_with("underline"); for (const auto &w : words(v)) if (isColor(w)) s.l.hasUnder = true, s.l.underC = color(w, s.l.color, c); }}, {"text-decoration-color", P { s.l.hasUnder = true, s.l.underC = color(v, s.l.color, c); }}, {"text-decoration-thickness", P { s.l.underW = (float)px(v, c); }}, {"text-underline-offset", P { s.l.underO = (float)px(v, c); }},
      {"-webkit-text-fill-color", P { s.l.hasInk = true, s.l.ink = color(v, s.l.color, c); }},
      {"text-shadow", P { s.l.text = shadows(v, s.l.color, c); }}, {"box-shadow", P { s.l.box = shadows(v, s.l.color, c); }},
      {"filter", P {
         s.l.filter.clear();
         if (v == "none") return;
         for (const auto &w : words(v)) {
           Filter f{};
           const string_view in = inside(w);
           if (w.starts_with("drop-shadow")) f.k = Filter::Drop, f.s = shadow(in, s.l.color, c);
           else { const Num n = num(in, c); f.v = (float)(n.v + n.pct / 100), f.k = w.starts_with("bright") ? Filter::Bright : w.starts_with("gray") ? Filter::Gray : w.starts_with("satur") ? Filter::Saturate : w.starts_with("contr") ? Filter::Contrast : w.starts_with("sepia") ? Filter::Sepia : w.starts_with("hue") ? Filter::Hue : w.starts_with("opac") ? Filter::Fade : Filter::Blur; if (in.empty()) f.v = f.k == Filter::Blur || f.k == Filter::Hue ? 0.f : 1.f; }
           s.l.filter.push_back(f);
         }
       }},
      {"backdrop-filter", P { s.l.back = v.starts_with("blur") ? (float)px(inside(v), c) : 0; }},
      {"transform", P {
         s.l.xf.clear();
         if (v == "none") return;
         for (const auto &w : words(v)) {
           const string_view n = w.substr(0, w.find('('));
           const auto a = split(inside(w), ',');
           const auto val = [&](size_t i) { const Num q = num(a[i], c); return (float)q.v; };
           Xf x{};
           if (n == "translate") x.k = Xf::Move, x.x = len(a[0], c), x.y = a.size() > 1 ? len(a[1], c) : Len::of(0);
           else if (n == "translateX") x.k = Xf::Move, x.x = len(a[0], c), x.y = Len::of(0);
           else if (n == "translateY") x.k = Xf::Move, x.x = Len::of(0), x.y = len(a[0], c);
           else if (n == "translateZ") x.k = Xf::Move, x.x = x.y = Len::of(0), x.a = val(0);
           else if (n == "scale") x.k = Xf::Scale, x.a = val(0), x.b = a.size() > 1 ? val(1) : x.a;
           else if (n == "scaleX") x.k = Xf::Scale, x.a = val(0), x.b = 1;
           else if (n == "scaleY") x.k = Xf::Scale, x.a = 1, x.b = val(0);
           else if (n == "rotate" || n == "rotateZ") x.k = Xf::Turn, x.a = val(0);
           else if (n == "skewX" || n == "skew") x.k = Xf::Skew, x.a = val(0), x.b = a.size() > 1 ? val(1) : 0;
           else if (n == "skewY") x.k = Xf::Skew, x.b = val(0);
           else if (n == "translate3d") x.k = Xf::Move, x.x = len(a[0], c), x.y = len(a[1], c), x.a = val(2);
           else if (n == "rotateX") x.k = Xf::TurnX, x.a = val(0);
           else if (n == "rotateY") x.k = Xf::TurnY, x.a = val(0);
           else if (n == "perspective") x.k = Xf::Persp, x.a = val(0);
           else if ((n == "matrix3d" && a.size() == 16) || (n == "matrix" && a.size() == 6)) {
             auto m = std::make_shared<std::array<float, 16>>(std::array<float, 16>{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
             if (a.size() == 16) for (int i = 0; i < 16; i++) (*m)[i] = val(i); else (*m)[0] = val(0), (*m)[1] = val(1), (*m)[4] = val(2), (*m)[5] = val(3), (*m)[12] = val(4), (*m)[13] = val(5);
             x.k = Xf::Mat, x.m = m;
           }
           else continue;
           s.l.xf.push_back(x);
         }
       }},
      {"translate", P { if (v == "none") { s.l.tx = s.l.ty = Len::of(0); return; } const auto w = words(v); s.l.tx = len(w[0], c), s.l.ty = w.size() > 1 ? len(w[1], c) : Len::of(0); }},
      {"scale", P { if (v == "none") { s.l.sx = s.l.sy = 1; return; } const auto w = words(v); s.l.sx = (float)num(w[0], c).v, s.l.sy = w.size() > 1 ? (float)num(w[1], c).v : s.l.sx; }},
      {"rotate", P { s.l.rot = v == "none" ? 0 : (float)num(v, c).v; }},
      {"transform-origin", P { const auto w = words(v); places(w, 0, w.size(), s.l.ox, s.l.oy, c); }},
      {"perspective", P { s.l.persp = v == "none" ? 0 : (float)px(v, c); }},
      {"transform-box", P { s.l.fillBox = v == "fill-box"; }}, {"isolation", P { s.l.alone = v == "isolate"; }},
      {"z-index", P { s.l.zAuto = v == "auto", s.l.z = atoi(string(v).c_str()); }},
      {"clip-path", P { s.l.clip.clear(); if (v.starts_with("inset(")) { Len q[4]; four(inside(v), [&](int i, string_view t) { q[i] = len(t, c); }); const Len r = Len::of(-q[1].px, 100 - q[1].pct), b = Len::of(-q[2].px, 100 - q[2].pct); s.l.clip = {{q[3], q[0]}, {r, q[0]}, {r, b}, {q[3], b}}; return; } if (!v.starts_with("polygon(")) return; for (const auto &q : split(inside(v), ',')) { const auto w = words(q); s.l.clip.emplace_back(len(w[0], c), len(w[1], c)); } }},
      {"mix-blend-mode", P { s.l.screen = v == "screen"; }},
      {"fill", P { s.l.noFill = v == "none", s.l.fillRef.clear(); if (v.starts_with("url(")) { string_view u = inside(v); while (!u.empty() && (u[0] == '"' || u[0] == '\'' || u[0] == '#')) u.remove_prefix(1); while (!u.empty() && (u.back() == '"' || u.back() == '\'')) u.remove_suffix(1); s.l.fillRef = u; } else if (v != "none") s.l.fill = color(v, s.l.color, c); }},
      {"stroke", P { s.l.noStroke = v == "none", s.l.strokeRef.clear(); if (v.starts_with("url(")) { string_view u = inside(v); while (!u.empty() && (u[0] == '"' || u[0] == '\'' || u[0] == '#')) u.remove_prefix(1); while (!u.empty() && (u.back() == '"' || u.back() == '\'')) u.remove_suffix(1); s.l.strokeRef = u; } else if (v != "none") s.l.stroke = color(v, s.l.color, c); }},
      {"stroke-width", P { const Num n = num(v, c); s.l.strokeW = (float)(n.pct ? -n.pct : n.v); }}, {"stroke-opacity", P { s.l.strokeA = (float)num(v, c).v; }}, {"fill-opacity", P { s.l.fillA = (float)num(v, c).v; }},
      {"stroke-dasharray", P { s.l.dash.clear(); if (v != "none") { string t(v); std::replace(t.begin(), t.end(), ',', ' '); for (const auto &w : words(t)) s.l.dash.push_back((float)num(w, c).v); } }}, {"stroke-dashoffset", P { s.l.dashOff = (float)num(v, c).v; }}, {"stroke-linecap", P { s.l.roundCap = v == "round"; }}, {"stroke-linejoin", P { s.l.roundJoin = v == "round"; }},
      {"outline", P { s.l.outW = 0; if (v == "none") return; s.l.outC = s.l.color; for (const auto &w : words(v)) if (isNum(w)) s.l.outW = thin(px(w, c)); else if (isColor(w)) s.l.outC = color(w, s.l.color, c); }},
      {"outline-offset", P { s.l.outOff = (float)px(v, c); }},
      {"object-position", P { const auto w = words(v); places(w, 0, w.size(), s.l.px, s.l.py, c); }},
      {"object-fit", P { s.l.fit = v == "cover" ? 1 : v == "contain" ? 2 : 0; }},
      {"overflow", P { s.f.ovX = s.f.ovY = v == "hidden" ? 1 : v == "auto" || v == "scroll" ? 2 : 0; }}, {"overflow-y", P { s.f.ovY = v == "hidden" ? 1 : v == "auto" || v == "scroll" ? 2 : 0; if (s.f.ovY && !s.f.ovX) s.f.ovX = 2; }},
      {"overflow-x", P { s.f.ovX = v == "hidden" ? 1 : v == "auto" || v == "scroll" ? 2 : 0; if (s.f.ovX && !s.f.ovY) s.f.ovY = 2; }},
      {"scrollbar-width", P { s.f.bar = v == "thin" ? 10 : v == "none" ? 0 : 15; }},
      {"scrollbar-color", P { const auto w = words(v); if (w.size() > 1) s.l.thumb = color(w[0], s.l.color, c), s.l.rail = color(w[1], s.l.color, c); }},
      {"flex", P { if (v == "none") { s.f.grow = s.f.shrink = 0, s.f.basis = {}; return; } if (v == "auto") { s.f.grow = s.f.shrink = 1, s.f.basis = {}; return; } const auto w = words(v); s.f.grow = (float)num(w[0], c).v, s.f.shrink = w.size() > 1 ? (float)num(w[1], c).v : 1, s.f.basis = w.size() > 2 ? len(w[2], c) : Len::of(0, 0); }},
      {"flex-basis", P { s.f.basis = len(v, c); }}, {"flex-grow", P { s.f.grow = (float)num(v, c).v; }}, {"flex-shrink", P { s.f.shrink = (float)num(v, c).v; }},
      {"flex-direction", P { s.f.dir = v == "row-reverse" ? 1 : v == "column" ? 2 : v == "column-reverse" ? 3 : 0; }}, {"flex-wrap", P { s.f.wrap = v == "wrap"; }},
      {"order", P { s.f.order = atoi(string(v).c_str()); }},
      {"gap", P { const auto w = words(v); s.f.gapR = (float)px(w[0], c), s.f.gapC = w.size() > 1 ? (float)px(w[1], c) : s.f.gapR; }}, {"column-gap", P { s.f.gapC = (float)px(v, c); }}, {"row-gap", P { s.f.gapR = (float)px(v, c); }},
      {"align-items", P { s.f.ai = at(v); }}, {"align-self", P { s.f.as = at(v); }}, {"align-content", P { s.f.ac = at(v); }}, {"justify-content", P { s.f.jc = at(v); }}, {"justify-items", P { s.f.ji = at(v); }}, {"justify-self", P { s.f.js = at(v); }},
      {"place-content", P { const auto w = words(v); s.f.ac = at(w[0]), s.f.jc = at(w[w.size() > 1]); }}, {"place-self", P { const auto w = words(v); s.f.as = at(w[0]), s.f.js = at(w[w.size() > 1]); }}, {"grid-auto-flow", P { s.f.across = v.starts_with("column"); }},
      {"place-items", P { const auto w = words(v); s.f.ai = at(w[0]), s.f.ji = at(w[w.size() > 1]); }},
      {"grid-template-columns", P { s.f.cols = tracks(v, c); }}, {"grid-template-rows", P { s.f.rows = tracks(v, c); }},
      {"grid-template", P { const auto q = split(v, '/'); s.f.rows = tracks(q[0], c); if (q.size() > 1) s.f.cols = tracks(q[1], c); }},
      {"grid-column", P { const auto q = split(v, '/'); s.f.col = cells(q[0], q.size() > 1 ? q[1] : "", c); }}, {"grid-row", P { const auto q = split(v, '/'); s.f.row = cells(q[0], q.size() > 1 ? q[1] : "", c); }},
      {"grid-area", P { const auto q = split(v, '/'); const auto g = [&](size_t i) { return i < q.size() ? q[i] : string_view(); }; s.f.row = cells(g(0), g(2), c), s.f.col = cells(g(1), g(3), c); }},
      {"container-type", P { s.f.sized = v == "size"; }}, {"field-sizing", P { s.f.fitText = v == "content"; }},
      {"content", P { s.f.noText = v == "none" || v == "normal", s.f.text.clear(); if (v[0] == '\'' || v[0] == '"') s.f.text = v.substr(1, v.size() - 2); }},
      {"cursor", P { s.l.cursor = v; }}, {"user-select", P { s.l.select = v != "none"; }},
      {"transition", P {
         s.trans.clear();
         if (v == "none") return;
         for (const auto &q : split(v, ',')) { Trans t; int n = 0; for (const auto &w : words(q)) if (isEase(w)) t.ease = ease(w); else if (isNum(w)) (n++ ? t.delay : t.dur) = (float)num(w, c).v; else t.prop = w; s.trans.push_back(t); }
       }},
      {"animation", P {
         s.anims.clear();
         if (v == "none") return;
         for (const auto &q : split(v, ',')) {
           Anim t;
           int n = 0;
           for (const auto &w : words(q)) if (isEase(w)) t.ease = ease(w); else if (isNum(w)) { const Num m = num(w, c); if (m.unit) (n++ ? t.delay : t.dur) = (float)m.v; else t.times = (float)m.v; } else if (w == "infinite") t.times = 1e9f; else if (w == "alternate") t.dir = 1; else if (w == "reverse") t.dir = 2; else if (w == "alternate-reverse") t.dir = 3; else if (w == "paused") t.held = true; else if (w == "running" || w == "normal") continue; else if (w == "backwards") t.before = true; else if (w == "forwards") t.after = true; else if (w == "both") t.before = t.after = true; else t.name = w;
           s.anims.push_back(t);
         }
       }},
      {"animation-name", P { if (s.anims.empty()) s.anims.push_back({}); for (Anim &a : s.anims) a.name = v; if (v == "none") s.anims.clear(); }}, {"animation-direction", P { for (Anim &a : s.anims) a.dir = v == "alternate" ? 1 : v == "reverse" ? 2 : v == "alternate-reverse" ? 3 : 0; }}, {"animation-play-state", P { for (Anim &a : s.anims) a.held = v == "paused"; }}, {"animation-timing-function", P { for (Anim &a : s.anims) a.ease = ease(v); }},
      {"transition-duration", P { for (Trans &t : s.trans) t.dur = (float)num(v, c).v; }}, {"transition-delay", P { for (Trans &t : s.trans) t.delay = (float)num(v, c).v; }},
      {"animation-delay", P { for (Anim &a : s.anims) a.delay = (float)num(v, c).v; }}, {"animation-duration", P { for (Anim &a : s.anims) a.dur = (float)num(v, c).v; }},
  };
  return M;
}
#undef P
bool first(string_view p) { return p == "font" || p == "font-size" || p == "color"; }

// ------------------------------------------------ 변수
string subst(string_view v, const Vars &vars, int deep = 0) {
  const size_t a = v.find("var(");
  if (a == v.npos || deep > 20) return string(v);
  int d = 1;
  size_t e = a + 4;
  while (e < v.size() && d) { if (v[e] == '(') d++; if (v[e] == ')') d--; e++; }
  const string_view in = v.substr(a + 4, e - a - 5);
  const size_t k = in.find(',');
  const string *f = vars.find(string(trim(in.substr(0, k))));
  string mid = f ? *f : k == in.npos ? "" : subst(trim(in.substr(k + 1)), vars, deep + 1);
  return string(v.substr(0, a)) + mid + subst(v.substr(e), vars, deep + 1);
}

// ------------------------------------------------ 브라우저가 원래 주는 모습
bool drawn(const string &t) { static const std::unordered_set<string> S = {"path", "circle", "g", "rect", "ellipse", "line", "polygon", "polyline", "image", "text", "use"}; return S.contains(t); }
void plain(Style &s, const El &e) {
  static const std::unordered_set<string> BLOCK = {"html", "body", "div", "p", "h1", "h2", "h3", "h4", "main", "section", "header", "footer", "aside", "nav", "ul", "ol", "li", "dl", "dt", "dd", "figure", "figcaption", "article", "label-block", "hr", "form"};
  const string &t = e.tag;
  if (BLOCK.contains(t)) s.f.disp = Disp::block;
  const float em0 = s.f.fs;
  const auto gaps = [&](double k) { s.f.mar[0] = s.f.mar[2] = Len::of(em0 * k); };
  if (t == "p" || t == "ul" || t == "ol" || t == "dl") gaps(1); else if (t == "h1") gaps(1.34); else if (t == "h2") gaps(1.245); else if (t == "h3") gaps(1.17); else if (t == "h4") gaps(1.33); else if (t == "figure") gaps(1), s.f.mar[1] = s.f.mar[3] = Len::of(40); else if (t == "dd") s.f.mar[3] = Len::of(40);
  if (t == "h1") s.f.fs *= 2, s.f.weight = 700;
  else if (t == "h2") s.f.fs *= 1.5f, s.f.weight = 700;
  else if (t == "h3") s.f.fs *= 1.17f, s.f.weight = 700;
  else if (t == "h4" || t == "b" || t == "strong") s.f.weight = 700;
  else if (t == "small") s.f.fs *= 1 / 1.2f;
  else if (t == "kbd" || t == "code") s.f.family = "monospace", s.f.fs *= 13 / 16.f;
  else if (t == "head" || t == "style" || t == "script" || t == "title" || t == "defs" || t == "template") s.f.disp = Disp::none;
  else if (t == "i" || t == "em") s.f.italic = true;
  else if (t == "u") s.l.under = true;
  else if (t == "ul" || t == "ol") s.f.pad[3] = Len::of(40);
  else if (t == "button") { s.f.disp = Disp::inlineBlock, s.f.align = 1, s.f.content = false, s.f.ls = 0, s.f.indent = Len::of(0), s.l.text.clear(), s.f.family = "sans-serif", s.f.fs = 13.3333f, s.f.weight = 400, s.f.lhNum = s.f.lhPx = 0, s.l.color = {1, 1, 1, 1}, s.f.upper = 0; for (int i = 0; i < 4; i++) s.f.pad[i] = Len::of(i % 2 ? 6 : 1); }
  else if (t == "input") { s.f.disp = Disp::inlineBlock, s.f.align = 0, s.f.ls = 0, s.l.text.clear(), s.l.select = true; if (e.attr("type") == "checkbox") s.f.content = false, s.f.w = s.f.h = Len::of(13); else if (e.attr("type") == "range") s.f.w = Len::of(129), s.f.h = Len::of(16); s.f.family = "sans-serif", s.f.fs = 13.3333f, s.f.weight = 400, s.f.lhNum = s.f.lhPx = 0, s.l.color = {1, 1, 1, 1}, s.f.upper = 0; }
  else if (t == "table") s.f.disp = Disp::table, s.f.content = false;
  else if (t == "thead" || t == "tbody") s.f.disp = Disp::rows;
  else if (t == "tr") s.f.disp = Disp::row;
  else if (t == "td" || t == "th") { s.f.disp = Disp::cell; for (Len &p : s.f.pad) p = Len::of(1); if (t == "th") s.f.weight = 700, s.f.align = 1; }
  else if (drawn(t)) s.f.disp = Disp::block;
  else if (t == "svg") s.f.ovX = s.f.ovY = 1;
}
Style inherit(const Style &p) {
  Style s;
  Flow &f = s.f;
  const Flow &q = p.f;
  f.family = q.family, f.fs = q.fs, f.lhNum = q.lhNum, f.lhPx = q.lhPx, f.ls = q.ls, f.weight = q.weight, f.italic = q.italic, f.indent = q.indent, f.align = q.align, f.white = q.white, f.keep = q.keep, f.anywhere = q.anywhere, f.tnum = q.tnum, f.bar = q.bar, f.upper = q.upper, f.vert = q.vert;
  Look &l = s.l;
  const Look &m = p.l;
  l.color = m.color, l.visible = m.visible, l.events = m.events, l.text = m.text, l.cursor = m.cursor, l.fill = m.fill, l.stroke = m.stroke, l.noFill = m.noFill, l.noStroke = m.noStroke, l.strokeW = m.strokeW, l.roundCap = m.roundCap, l.roundJoin = m.roundJoin, l.select = m.select, l.thumb = m.thumb, l.rail = m.rail, l.hasInk = m.hasInk, l.ink = m.ink, l.dash = m.dash, l.dashOff = m.dashOff, l.fillRef = m.fillRef, l.strokeRef = m.strokeRef, l.fillA = m.fillA, l.strokeA = m.strokeA;
  s.vars = p.vars;
  return s;
}

// ------------------------------------------------ 고르기
void dot(std::array<unsigned long long, 4> &to, char kind, const string &name) { const size_t h = std::hash<string>{}(name) * 31 + (size_t)kind; const size_t n = (h ^ h >> 17 ^ h >> 37) & 255; to[n >> 6] |= 1ull << (n & 63); }
std::array<unsigned long long, 4> kinOf(const El *up) { // 부모까지의 이름들
  std::array<unsigned long long, 4> k{};
  if (!up) return k;
  k = up->kin;
  if (!up->id.empty()) dot(k, '#', up->id);
  for (const string &c : up->cls) dot(k, '.', c);
  return k;
}
/** 규칙이 맞으려면 윗사람이 가져야 하는 이름들. 형제(+ ~)로 이어진 것은 윗사람이 아니다 */
std::array<unsigned long long, 4> needOf(const Rules::Complex &c) {
  std::array<unsigned long long, 4> k{};
  for (size_t i = 0; i + 1 < c.parts.size(); i++) if (const char by = c.parts[i + 1].comb; by == ' ' || by == '>') { if (!c.parts[i].id.empty()) dot(k, '#', c.parts[i].id); for (const string &q : c.parts[i].cls) dot(k, '.', q); }
  return k;
}
bool mayHit(const El &e, const Rule &r) {
  for (int i = 0; i < 4; i++) if (r.need[i] & ~e.kin[i]) { if (proof && Rules::hits(e, r.sel)) fprintf(stderr, "잘못 거른 규칙: %s .%s\n", e.tag.c_str(), e.cls.empty() ? "" : e.cls[0].c_str()); return false; }
  return true;
}
void gather(const El &e, const string &pseudo, vector<std::pair<i64, const Rule *>> &out) {
  const auto look = [&](const string &k) {
    const auto &from = pseudo.empty() ? index : pseudos;
    const auto f = from.find(k);
    if (f == from.end()) return;
    for (const int i : f->second) { const Rule &r = rules[i]; if ((r.cond < 0 || conds[r.cond].yes) && r.sel.pseudo == pseudo && mayHit(e, r) && Rules::hits(e, r.sel)) out.emplace_back((i64)r.sel.weight << 24 | r.order, &r); }
  };
  look("*"), look(e.tag);
  if (!e.id.empty()) look("#" + e.id);
  for (const string &c : e.cls) look("." + c);
  std::sort(out.begin(), out.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
}
const El *box(const El &e) { for (const El *q = e.parent; q; q = q->parent) if (q->now && q->f().sized) return q; return nullptr; }
Ctx context(const El &e, const Style &up, double em) { const El *b = box(e); return {&up, em, doc.w, doc.h, b ? b->cqw : doc.w, b ? b->cqh : doc.h}; }
enum : u8 { Fresh, Plain, First, Var, Unknown }; // Say::sort
u8 sortOf(const Decl &d) {
  if (d.sort) return d.sort;
  if (d.prop.starts_with("--")) return d.sort = Var;
  const auto f = props().find(d.prop);
  if (f == props().end()) return d.sort = Unknown;
  d.how = &f->second, d.vars = d.val.find("var(") != d.val.npos || d.prop == "content";
  return d.sort = first(d.prop) ? First : Plain;
}
void put(Style &s, const Decl &d, const Ctx &c, const El &e) {
  if (const u8 k = sortOf(d); k != Plain && k != First) return;
  const Put &f = *(const Put *)d.how;
  if (!d.vars) { if (const string_view t = trim(d.val); !t.empty()) f(s, t, c); return; }
  string v = subst(d.val, *s.vars);
  if (d.prop == "content" && v.starts_with("attr(")) v = "'" + e.attr(inside(v)) + "'";
  const string_view t = trim(v);
  if (!t.empty()) f(s, t, c);
}
double curve(const Ease &e, double x) {
  if (e[0] == 9) return x >= 1 ? 1 : clampd((floor(x * e[1]) + e[2]) / std::max(1.f, e[1]));
  if (x <= 0 || x >= 1) return x <= 0 ? 0 : 1;
  if (e[0] == e[1] && e[2] == e[3]) return x;
  const auto f = [](double a, double b, double t) { return ((1 - 3 * b + 3 * a) * t + (3 * b - 6 * a)) * t * t + 3 * a * t; };
  double lo = 0, hi = 1, t = x;
  for (int i = 0; i < 40; i++) { const double v = f(e[0], e[2], t); if (std::fabs(v - x) < 1e-6) break; (v < x ? lo : hi) = t, t = (lo + hi) / 2; }
  return f(e[1], e[3], t);
}
using Hits = vector<std::pair<i64, const Rule *>>;
string degrees(double v) { char b[40]; snprintf(b, sizeof b, "%.5gdeg", v); return b; }
vector<std::weak_ptr<El>> rollers;
/** @property 로 알린 각도를 천천히 바꾼다 (--spin, --a) */
void roll(El &e, Style &s, const Hits &hit, const std::function<void(const string &, const string &)> &set) {
  const Decl *t = nullptr;
  for (const auto &[w, r] : hit) if (r->rolls) for (const Decl &d : *r->body) if (d.prop == "transition") t = &d;
  if (!t && e.rolls.empty()) return;
  if (t && s.vars) {
    Style q;
    const Ctx c = {&s, 16, doc.w, doc.h, doc.w, doc.h};
    props().find("transition")->second(q, subst(t->val, *s.vars), c);
    for (const Trans &k : q.trans) {
      if (!k.prop.starts_with("--")) continue;
      const string *f = s.vars->find(k.prop);
      if (!f) continue;
      const double to = num(*f, c).v;
      Roll *r = nullptr;
      for (Roll &x : e.rolls) if (x.name == k.prop) r = &x;
      if (!r) { e.rolls.push_back({k.prop, to, to, -1e9, 0, 0, k.ease}); continue; }
      if (r->to == to) continue;
      const double at = r->dur > 0 ? r->from + (r->to - r->from) * curve(r->ease, clampd((doc.time - r->t0 - r->delay) / r->dur)) : r->to;
      r->from = e.shown && !doc.still ? at : to, r->to = to, r->t0 = doc.time, r->dur = k.dur, r->delay = k.delay, r->ease = k.ease;
    }
  }
  bool going = false;
  for (Roll &r : e.rolls) if (r.dur > 0 && r.from != r.to) {
    const double k = (doc.time - r.t0 - r.delay) / r.dur;
    if (k >= 1) { r.dur = 0, r.from = r.to; continue; }
    going = true, set(r.name, degrees(r.from + (r.to - r.from) * (k <= 0 ? 0 : curve(r.ease, k))));
  }
  if (going) rollers.push_back(e.weak_from_this());
}
StyleP compute(El &e, const Style &up, const string &pseudo, const Hits &hit) {
  if (!pseudo.empty() && hit.empty()) return nullptr;
  auto s = std::make_shared<Style>(inherit(up));
  std::shared_ptr<Vars::Map> own;
  const auto mineToo = [&] { if (!own) own = std::make_shared<Vars::Map>(), s->vars = std::make_shared<const Vars>(Vars{own, s->vars}); };
  const auto var = [&](const string &k, const string &v) { mineToo(); (*own)[k] = subst(v, *s->vars); };
  for (const auto &[k, o] : known) { // 물려받지 않는 이름과, 아무도 적지 않은 이름의 첫 값
    const string *f = s->vars ? s->vars->find(k) : nullptr;
    if (!f || (!o.passes && pseudo.empty() && *f != o.first)) mineToo(), (*own)[k] = o.first;
  }
  for (const auto &[w, r] : hit) for (const Decl &d : *r->body) if (sortOf(d) == Var) var(d.prop, d.val);
  Block mine;
  if (pseudo.empty()) for (const auto &[k, v] : e.inl) k.starts_with("--") ? var(k, v) : mine.push_back({k, v, false});
  if (pseudo.empty() && !known.empty()) roll(e, *s, hit, var);
  if (!s->vars) { static const auto none = std::make_shared<const Vars>(); s->vars = none; }
  if (pseudo.empty()) plain(*s, e);
  if (pseudo.empty() && (e.tag == "svg" || drawn(e.tag))) { // 속성으로 적은 모습
    const Ctx c = context(e, up, up.f.fs);
    for (const auto &[k, v] : e.attrs) if (k == "fill" || k.starts_with("stroke") || k == "opacity" || k == "fill-opacity" || k == "color") if (const auto f = props().find(k); f != props().end()) f->second(*s, v, c);
  }
  const Ctx place = context(e, up, up.f.fs);
  const auto pass = [&](bool imp, bool early) {
    Ctx c = place;
    c.em = early ? up.f.fs : s->f.fs, c.font = &s->f;
    const auto each = [&](const Decl &d) { if (d.imp != imp) return; const u8 k = sortOf(d); if (k == First || (k == Plain && !early)) put(*s, d, k == First ? place : c, e); };
    for (const auto &[w, r] : hit) for (const Decl &d : *r->body) each(d);
    for (const Decl &d : mine) each(d);
  };
  pass(false, true), pass(false, false), pass(true, false);
  if (!s->anims.empty()) for (const auto &[w, r] : hit) for (const Decl &d : *r->body) if (d.imp && std::find(s->firm.begin(), s->firm.end(), d.prop) == s->firm.end()) s->firm.push_back(d.prop);
  if (s->l.hasInk && s->l.ink.a <= 0 && s->l.clipText) s->l.hasInk = false, s->l.color.a = 0;
  if (pseudo.empty() && e.hidden) s->f.disp = Disp::none;
  for (int i = 0; i < 4; i++) if (!s->l.borS[i]) s->f.bor[i] = 0;
  // 띄운 것과 flex, grid 의 아이는 상자가 된다
  const bool out = s->f.pos >= Pos::absolute, item = up.f.disp >= Disp::flex && up.f.disp <= Disp::inlineGrid;
  if (out) s->f.inlineOnce = s->f.disp == Disp::inl || s->f.disp == Disp::inlineBlock || s->f.disp == Disp::inlineFlex || s->f.disp == Disp::inlineGrid;
  if ((out || item) && s->f.disp != Disp::none) s->f.disp = s->f.disp == Disp::inl || s->f.disp == Disp::inlineBlock ? Disp::block : s->f.disp == Disp::inlineFlex ? Disp::flex : s->f.disp == Disp::inlineGrid ? Disp::grid : s->f.disp;
  return s;
}

// ------------------------------------------------ 나눠 쓰기
bool alike(const Style &a, const Style &b);
/** 규칙과 부모의 모습이 같은 것들(열두 말의 이름표, 다시 지은 목록 같은 것)은 한 번만 셈한다 */
struct Twin { vector<const Rule *> hits; StyleP up, s; string self; double cw, ch; };
std::unordered_map<size_t, vector<Twin>> twins;
size_t twinCount = 0;
int twinEra = -1;
void forgetTwins() { twins.clear(), twinCount = 0, twinEra = doc.era; }
StyleP share(El &e, const StyleP &up, const string &pseudo, const Hits &hit) {
  const bool main = pseudo.empty();
  if (!main && hit.empty()) return nullptr;
  bool own = main && (!e.inl.empty() || !e.rolls.empty());
  for (const auto &[w, r] : hit) own |= r->fickle || r->rolls;
  if (own) return compute(e, *up, pseudo, hit);
  if (twinEra != doc.era || twinCount > 6000) forgetTwins();
  static string self;
  self = pseudo;
  if (main) {
    self = e.tag, self += e.hidden ? '-' : '+';
    if (e.tag == "input") self += e.attr("type");
    if (e.tag == "svg" || drawn(e.tag)) for (const auto &[k, v] : e.attrs) if (k == "fill" || k.starts_with("stroke") || k == "opacity" || k == "fill-opacity" || k == "color") self += k, self += '=', self += v, self += ';';
  } else self += ':';
  const El *b = box(e);
  const double cw = b ? b->cqw : doc.w, ch = b ? b->cqh : doc.h;
  size_t h = std::hash<string>{}(self) ^ (size_t)up.get() >> 4;
  for (const auto &[w, r] : hit) h = h * 1099511628211ull + ((size_t)r >> 3);
  vector<Twin> &list = twins[h];
  for (const Twin &t : list) {
    if (t.up != up || t.cw != cw || t.ch != ch || t.self != self || t.hits.size() != hit.size()) continue;
    bool same = true;
    for (size_t i = 0; i < hit.size() && same; i++) same = t.hits[i] == hit[i].second;
    if (!same) continue;
    if (proof && !alike(*compute(e, *up, pseudo, hit), *t.s)) fprintf(stderr, "나눠 쓴 꼴이 다름: %s .%s %s\n", e.tag.c_str(), e.cls.empty() ? "" : e.cls[0].c_str(), pseudo.c_str());
    return t.s;
  }
  Twin t{{}, up, compute(e, *up, pseudo, hit), self, cw, ch};
  for (const auto &[w, r] : hit) t.hits.push_back(r);
  twinCount++, list.push_back(t);
  return t.s;
}

// ------------------------------------------------ 섞기
struct End { std::weak_ptr<El> e; string name; std::shared_ptr<Act> act; };
vector<End> finished; // 끝난 움직임. 걸음이 끝난 뒤에 알린다
float lerp(float a, float b, double k) { return (float)(a + (b - a) * k); }
Len lerp(const Len &a, const Len &b, double k) { if (a.k != Len::Val || b.k != Len::Val || a.ex || b.ex) return k < 1 ? a : b; return Len::of(a.px + (b.px - a.px) * k, a.pct + (b.pct - a.pct) * k); }
Color lerp(const Color &a, const Color &b, double k) { const double al = a.a + (b.a - a.a) * k; if (al <= 0) return {0, 0, 0, 0}; const auto c = [&](double x, double y) { return clampd((x * a.a + (y * b.a - x * a.a) * k) / al); }; return {c(a.r, b.r), c(a.g, b.g), c(a.b, b.b), clampd(al)}; }
Shadow lerp(const Shadow &a, const Shadow &b, double k) { Shadow s = b; s.x = lerp(a.x, b.x, k), s.y = lerp(a.y, b.y, k), s.blur = std::max(0.f, lerp(a.blur, b.blur, k)), s.spread = lerp(a.spread, b.spread, k), s.c = lerp(a.c, b.c, k); return s; }
Filter lerp(const Filter &a, const Filter &b, double k) { if (a.k != b.k) return k < 0.5 ? a : b; Filter f = b; f.v = lerp(a.v, b.v, k), f.s = lerp(a.s, b.s, k); return f; }
Xf lerp(const Xf &a, const Xf &b, double k) { if (a.k != b.k) return k < 0.5 ? a : b; Xf x = b; x.x = lerp(a.x, b.x, k), x.y = lerp(a.y, b.y, k), x.a = lerp(a.a, b.a, k), x.b = lerp(a.b, b.b, k); return x; }
template <class T, class N> vector<T> pairUp(const vector<T> &a, const vector<T> &b, double k, N none) { vector<T> v; for (size_t i = 0; i < std::max(a.size(), b.size()); i++) v.push_back(lerp(i < a.size() ? a[i] : none(b[i]), i < b.size() ? b[i] : none(a[i]), k)); return v; }
Filter noFilter(const Filter &f) { Filter n = f; n.v = f.k == Filter::Blur || f.k == Filter::Gray ? 0 : 1; if (f.k == Filter::Drop) n.s = {0, 0, 0, 0, {0, 0, 0, 0}}; return n; }
Xf noXf(const Xf &x) { Xf n = x; n.x = n.y = Len::of(0), n.a = n.b = x.k == Xf::Scale ? 1.f : 0.f; if (x.k == Xf::Persp) n.a = x.a; if (x.k == Xf::Mat) n = x; return n; }
Shadow noShadow(const Shadow &s) { Shadow n; n.c = {0, 0, 0, 0}, n.inset = s.inset; return n; }
/** 이름 하나의 값을 a 와 b 사이로. o 가 없으면 다른지만 본다. slow: transition 이라 사이가 없는 값은 바로 바뀐다 */
bool blend(Style *o, const Style &a, const Style &b, double k, const string &p, bool slow = false) {
#define ON(name, field) if (p == name) { if (a.field == b.field) { if (o) o->field = b.field; return false; } if (o) o->field = lerp(a.field, b.field, k); return true; }
#define HOP(name, field) if (p == name) { if (a.field == b.field || slow) { if (o) o->field = b.field; return false; } if (o) o->field = k < 0.5 ? a.field : b.field; return true; }
  ON("opacity", l.opacity)
  if (p == "transform") { if (o) o->l.xf = pairUp(a.l.xf, b.l.xf, k, noXf); return a.l.xf != b.l.xf; }
  if (p == "filter") { if (o) o->l.filter = pairUp(a.l.filter, b.l.filter, k, noFilter); return a.l.filter != b.l.filter; }
  ON("rotate", l.rot)
  if (p == "translate") { if (o) o->l.tx = lerp(a.l.tx, b.l.tx, k), o->l.ty = lerp(a.l.ty, b.l.ty, k); return a.l.tx != b.l.tx || a.l.ty != b.l.ty; }
  if (p == "scale") { if (o) o->l.sx = lerp(a.l.sx, b.l.sx, k), o->l.sy = lerp(a.l.sy, b.l.sy, k); return a.l.sx != b.l.sx || a.l.sy != b.l.sy; }
  if (p == "box-shadow") { if (o) o->l.box = pairUp(a.l.box, b.l.box, k, noShadow); return a.l.box != b.l.box; }
  if (p == "text-shadow") { if (o) o->l.text = pairUp(a.l.text, b.l.text, k, noShadow); return a.l.text != b.l.text; }
  const auto spots = [&](bool y) { bool d = false; for (size_t i = 0; i < std::min(a.l.bgs.size(), b.l.bgs.size()); i++) { d |= a.l.bgs[i].x != b.l.bgs[i].x || (y && a.l.bgs[i].y != b.l.bgs[i].y); if (o && i < o->l.bgs.size()) { o->l.bgs[i].x = lerp(a.l.bgs[i].x, b.l.bgs[i].x, k); if (y) o->l.bgs[i].y = lerp(a.l.bgs[i].y, b.l.bgs[i].y, k); } } return d; };
  if (p == "background-position") return spots(true);
  if (p == "background-position-x") return spots(false);
  if (p == "background") {
    if (o) { o->l.bg = lerp(a.l.bg, b.l.bg, k); if (!slow && a.l.bgs != b.l.bgs) o->l.bgs = k < 0.5 ? a.l.bgs : b.l.bgs; }
    return !(a.l.bg == b.l.bg) || (!slow && a.l.bgs != b.l.bgs);
  }
  if (p == "visibility") { if (o) o->l.visible = k <= 0 ? a.l.visible : k >= 1 ? b.l.visible : a.l.visible || b.l.visible; return a.l.visible != b.l.visible; }
  if (p == "inset") { bool d = false; for (int i = 0; i < 4; i++) { d |= a.f.in[i] != b.f.in[i]; if (o) o->f.in[i] = lerp(a.f.in[i], b.f.in[i], k); } return d; }
  if (p == "border-color") { bool d = false; for (int i = 0; i < 4; i++) { d |= !(a.l.borC[i] == b.l.borC[i]); if (o) o->l.borC[i] = lerp(a.l.borC[i], b.l.borC[i], k); } return d; }
  if (p == "clip-path") { const bool same = a.l.clip.size() == b.l.clip.size() && !a.l.clip.empty(); if (o) { if (same) { o->l.clip = b.l.clip; for (size_t i = 0; i < a.l.clip.size(); i++) o->l.clip[i] = {lerp(a.l.clip[i].first, b.l.clip[i].first, k), lerp(a.l.clip[i].second, b.l.clip[i].second, k)}; } else o->l.clip = k < 0.5 && !slow ? a.l.clip : b.l.clip; } return a.l.clip != b.l.clip && (same || !slow); }
  ON("background-color", l.bg)
  ON("color", l.color)
  ON("-webkit-text-fill-color", l.ink)
  ON("width", f.w)
  ON("height", f.h)
  ON("max-width", f.maxW)
  ON("max-height", f.maxH)
  ON("min-width", f.minW)
  ON("min-height", f.minH)
  ON("top", f.in[0])
  ON("right", f.in[1])
  ON("bottom", f.in[2])
  ON("left", f.in[3])
  ON("margin-top", f.mar[0])
  ON("margin-right", f.mar[1])
  ON("margin-bottom", f.mar[2])
  ON("margin-left", f.mar[3])
  ON("letter-spacing", f.ls)
  ON("font-size", f.fs)
  ON("fill", l.fill)
  ON("stroke", l.stroke)
  ON("stroke-width", l.strokeW)
  ON("stroke-opacity", l.strokeA)
  ON("stroke-dashoffset", l.dashOff)
  ON("outline-offset", l.outOff)
  HOP("z-index", l.z)
  HOP("background-image", l.bgs)
  HOP("display", f.disp)
#undef ON
#undef HOP
  return false;
}
/** 물려주는 값이 같은지 */
bool gives(const Style &a, const Style &b) {
  return a.l.color == b.l.color && a.l.visible == b.l.visible && a.f.ls == b.f.ls && a.f.fs == b.f.fs && a.l.hasInk == b.l.hasInk && a.l.ink == b.l.ink && a.l.fill == b.l.fill && a.l.stroke == b.l.stroke && a.l.strokeW == b.l.strokeW && a.l.dashOff == b.l.dashOff && a.l.strokeA == b.l.strokeA && a.l.text == b.l.text && a.l.events == b.l.events;
}
const StyleP &passing(const El &e) { return e.now == e.base || gives(*e.now, *e.base) ? e.base : e.now; }
/** !important 는 @keyframes 를 이긴다. 줄여 쓴 이름(background)은 거기에 딸린 것(background-color)까지 */
bool firmOn(const Style &s, const string &p) {
  for (const string &q : s.firm) if (p.starts_with(q) && (p.size() == q.size() || p[q.size()] == '-')) return true;
  return false;
}
/** 움직임 하나를 s 에 섞는다. 끝났으면 거짓 */
bool play(El &e, Style &s, const Anim &a, Playing &p, const vector<Key> &f, double rate, bool &any) {
  const double all = (double)a.dur * a.times, t = (doc.time - p.t0) * rate - a.delay;
  const bool on = t < all;
  if ((t < 0 && !a.before) || (t >= all && !a.after) || f.empty()) return on;
  double n = a.dur > 0 ? clampd(t, 0, all) / a.dur : a.times, k = n - floor(n);
  if (t >= all && a.dur > 0 && k == 0 && n > 0) k = 1, n -= 1;
  if (a.dur <= 0) k = 1, n -= 1;
  if (const bool odd = (i64)floor(n) % 2; a.dir == 1 ? odd : a.dir == 2 ? true : a.dir == 3 ? !odd : false) k = 1 - k;
  const Style &base = *e.base;
  if (p.of != e.base) { // 이정표마다의 모습
    p.of = e.base, p.keys.clear(), p.props.clear();
    const El *who = e.tag.starts_with("::") && e.parent ? e.parent : &e; // ::before 의 것은 주인에게서 잰다
    const StyleP up = who->parent && who->parent->now ? who->parent->now : e.base;
    const Ctx c = context(*who, *up, base.f.fs);
    for (const Key &key : f) {
      auto q = std::make_shared<Style>(base);
      vector<string> names;
      for (const Decl &d : key.say) put(*q, d, c, e), names.push_back(d.prop);
      p.keys.emplace_back(key.at, q), p.props.push_back(names);
    }
  }
  static vector<const string *> done;
  done.clear();
  for (const auto &l : p.props) for (const string &q : l) {
    if (std::any_of(done.begin(), done.end(), [&](const string *d) { return *d == q; }) || firmOn(base, q)) continue;
    done.push_back(&q);
    const Style *from = &base, *to = &base;
    double x = 0, y = 1;
    const Ease *own = nullptr;
    for (size_t j = 0; j < p.keys.size(); j++) {
      if (std::find(p.props[j].begin(), p.props[j].end(), q) == p.props[j].end()) continue;
      if (p.keys[j].first <= k) { from = p.keys[j].second.get(), x = p.keys[j].first; if (f[j].ease[0] != 9 || f[j].ease[1] > 0) own = &f[j].ease; } else { to = p.keys[j].second.get(), y = p.keys[j].first; break; }
    }
    if (x >= 1) to = from; // 마지막 이정표
    blend(&s, *from, *to, to == from ? 1 : curve(own ? *own : a.ease, (k - x) / (y - x)), q), any = true;
  }
  return on;
}
/** 움직임을 섞은 지금의 모습 */
StyleP mixed(El &e) {
  e.live = false;
  if (doc.still || (e.moves.empty() && e.acts.empty() && e.base->anims.empty())) return e.base;
  auto s = std::make_shared<Style>(*e.base);
  bool any = false;
  for (size_t i = 0; i < e.moves.size();) {
    Moving &m = e.moves[i];
    const double t = doc.time - m.t0 - m.delay;
    if (t >= m.dur) { e.moves.erase(e.moves.begin() + i); continue; }
    blend(s.get(), *m.from, *e.base, t <= 0 ? 0 : curve(m.ease, t / m.dur), m.prop, true), any = e.live = true, i++;
  }
  for (size_t i = 0; i < e.base->anims.size() && i < e.plays.size(); i++) {
    const Anim &a = e.base->anims[i];
    const auto f = frames.find(a.name);
    if (f == frames.end()) continue;
    if (play(e, *s, a, e.plays[i], f->second, 1, any)) e.live = true;
    else if (e.plays[i].t0 > -1e8 && !e.plays[i].told) e.plays[i].told = true, finished.push_back({e.tag.starts_with("::") && e.parent ? e.parent->weak_from_this() : e.weak_from_this(), a.name, nullptr});
  }
  for (size_t i = 0; i < e.acts.size();) {
    const auto x = e.acts[i];
    if (play(e, *s, x->a, x->p, x->keys, x->rate, any)) e.live = true;
    else { if (!x->done) x->done = true, finished.push_back({e.weak_from_this(), "", x}); if (!x->a.after) { e.acts.erase(e.acts.begin() + i); continue; } }
    i++;
  }
  return any ? s : e.base;
}
vector<std::weak_ptr<El>> lives;

// ------------------------------------------------ 입히기
/** 선 그림 속의 요소이면 그것을 담은 svg */
El *sheetOf(const El &e) { if (!drawn(e.tag)) return nullptr; for (El *q = e.parent; q; q = q->parent) if (q->tag == "svg") return q; return nullptr; }
/** 바탕이나 글의 빛깔처럼 제 몸에만 드는 것이 달라졌으면 그 자리만 더럽힌다. 속의 것들은 저마다 제 것을 챙긴다. 그 밖의 것이 달라졌으면 거짓 */
bool lone(El &e, const Look &a, const Look &b) {
  if (e.tag == "svg" || e.tag == "img" || e.tag == "canvas" || e.tag == "input" || drawn(e.tag)) return false;
  Look x = a;
  x.color = b.color, x.ink = b.ink, x.hasInk = b.hasInk, x.underC = b.underC, x.cursor = b.cursor, x.events = b.events, x.select = b.select;
  const bool body = !(x == b);
  if (body) { x.bg = b.bg, x.bgs = b.bgs, x.edge = b.edge, x.outC = b.outC, x.thumb = b.thumb, x.rail = b.rail; for (int i = 0; i < 4; i++) x.borC[i] = b.borC[i], x.borS[i] = b.borS[i]; if (!(x == b)) return false; }
  for (const El *q = &e; q; q = q->parent) if (q->now && !q->isText() && (!q->l().filter.empty() || q->l().persp || std::any_of(q->l().xf.begin(), q->l().xf.end(), [](const Xf &x) { return x.k >= Xf::TurnX && x.k != Xf::Mat; }))) return false;
  if (body || a.clipText || b.clipText) stain(e.mine);
  if (!(a.color == b.color) || !(a.ink == b.ink) || a.hasInk != b.hasInk || !(a.underC == b.underC)) for (const ElP &k : e.kids) if (k->isText()) { stain(k->mine); if (k->anon) stain(k->anon->ink); }
  return true;
}
void wear(El &e, const StyleP &was) {
  const Style &s = *e.now;
  if (was && (was == e.now || (was->f == s.f && was->l == s.l))) return;
  if (El *g = sheetOf(e)) { if (g->shown) stain(g->ink); return; }
  if (!was || !(was->f == s.f)) { const bool out = !was || was->f.disp != s.f.disp || was->f.pos != s.f.pos || s.f.pos < Pos::absolute; if (out && e.op) e.op->stir(); if (out && e.parent) e.parent->stir(); else e.stir(); }
  if (!e.shown || (was && was->f == s.f && lone(e, was->l, s.l))) return;
  stain(e.ink);
  if (was && was->f == s.f) { // 모습만 달라졌으면 잉크가 드는 자리만 다시 잰다
    stain(inkOf(e));
    for (El *p = e.parent; p; p = p->parent) if (p->shown) p->ink = unite(p->ink, e.ink);
  } else e.stir();
}
bool kept(El &at, const Hits &hit, const StyleP &up) { // 지난번과 같은 규칙, 같은 부모인지
  if (!at.base || at.hitEra != doc.era || at.hitUp != up || at.hits.size() != hit.size() || !at.rolls.empty()) return false;
  for (size_t i = 0; i < hit.size(); i++) if (at.hits[i] != hit[i].second || hit[i].second->fickle) return false;
  return true;
}
void remember(El &at, const Hits &hit, const StyleP &up) { at.hits.clear(); for (const auto &[w, r] : hit) at.hits.push_back(r); at.hitUp = up, at.hitEra = doc.era; }
/** 두 묶음에서 값이 다른 이름들 */
void odds(const Vars *a, const Vars *b, vector<string> &out) {
  if (a == b) return;
  if (a && b && a->own && b->own && (a->own == b->own || *a->own == *b->own)) { // 제 것은 같고 물려받은 것만 다르다
    const size_t n = out.size();
    odds(a->up.get(), b->up.get(), out);
    for (size_t i = n; i < out.size();) if (a->own->contains(out[i])) out.erase(out.begin() + (i64)i); else i++;
    return;
  }
  const Vars::Map x = a ? a->flat() : Vars::Map{}, y = b ? b->flat() : Vars::Map{};
  for (const auto &[k, v] : y) if (const auto f = x.find(k); f == x.end() || f->second != v) out.push_back(k);
  for (const auto &[k, v] : x) if (!y.contains(k)) out.push_back(k);
}
/** 아이가 셈할 때 부모에게서 보는 것이 모두 같은지 */
bool bears(const Style &a, const Style &b) { const Style x = inherit(a), y = inherit(b); return x.f == y.f && x.l == y.l && a.f.disp == b.f.disp && a.f.sized == b.f.sized; }
/** 부모에게서 물려받은 변수만 달라졌고 그 변수를 읽지 않으면, 지난번의 값에 변수만 갈아 끼운다. 그럴 수 없으면 빈 것 */
StyleP shifted(const El &at, const Hits &hit, const StyleP &up, bool main) {
  static StyleP a, b; // 지난번에 견준 두 부모. 형제들은 같은 둘을 견준다
  static vector<string> differ;
  static bool same = false;
  if (!at.base || !at.hitUp || at.hitUp == up || at.hitEra != doc.era || at.hits.size() != hit.size() || !at.rolls.empty() || !at.base->vars) return nullptr;
  const bool own = at.base->vars != at.hitUp->vars; // 제 변수를 가졌다
  if (own && at.base->vars->up != at.hitUp->vars) return nullptr;
  for (size_t i = 0; i < hit.size(); i++) if (const Rule &r = *hit[i].second; at.hits[i] != &r || r.fickle || r.rolls || r.mimics) return nullptr;
  if (main) for (const auto &[k, v] : at.inl) if (v.find("var(") != string::npos || v.find("inherit") != string::npos) return nullptr;
  if (a != at.hitUp || b != up) {
    a = at.hitUp, b = up, differ.clear();
    if ((same = a->vars && b->vars && bears(*a, *b))) {
      odds(a->vars.get(), b->vars.get(), differ);
      for (const string &k : differ) if (known.contains(k)) same = false;
    }
  }
  if (!same) return nullptr;
  for (const string &k : differ) for (const auto &[w, r] : hit) if (std::find(r->reads.begin(), r->reads.end(), k) != r->reads.end()) return nullptr;
  if (at.hitUp->vars == up->vars) return at.base;
  auto s = std::make_shared<Style>(*at.base);
  s->vars = own ? std::make_shared<const Vars>(Vars{at.base->vars->own, up->vars}) : up->vars;
  return s;
}
bool alike(const Style &a, const Style &b) { return a.f == b.f && a.l == b.l && a.anims == b.anims && a.trans == b.trans && a.firm == b.firm && a.vars->flat() == b.vars->flat(); }
StyleP settledOn(const StyleP &was, const StyleP &s) { // 값이 모두 같으면 예전 것을 그대로 쓴다. 자식들이 다시 셈하지 않는다
  return was && was->f == s->f && was->l == s->l && was->anims == s->anims && was->trans == s->trans && was->firm == s->firm && (was->vars == s->vars || *was->vars == *s->vars) ? was : s;
}
void begin(El &e, const Style &s, bool anew) { // 새로 걸린 움직임
  const bool same = !anew && e.base && e.plays.size() == s.anims.size() && [&] { for (size_t i = 0; i < s.anims.size(); i++) if (e.plays[i].name != s.anims[i].name) return false; return true; }();
  if (!same) { auto old = std::move(e.plays); e.plays.clear(); for (const Anim &a : s.anims) { Playing n{a.name, doc.time}; for (const Playing &p : old) if (p.name == a.name) n.t0 = p.t0, n.told = p.told; e.plays.push_back(n); } }
  if (e.base && e.shown && !doc.still && e.base.get() != &s) for (const Trans &t : s.trans) if (t.dur + t.delay > 0 && blend(nullptr, *e.base, s, 0, t.prop, true)) { std::erase_if(e.moves, [&](const Moving &m) { return m.prop == t.prop; }); e.moves.push_back({t.prop, e.now, doc.time, t.dur, t.delay, t.ease}); }
  if (!e.moves.empty()) std::erase_if(e.moves, [&](const Moving &m) { for (const Trans &t : s.trans) if (t.prop == m.prop) return false; return true; });
}
void pseudo(El &e, ElP &at, const char *name) {
  static Hits hit;
  hit.clear(), gather(e, name, hit);
  if (hit.empty() && !at) return;
  const StyleP up = passing(e);
  const bool same = at && kept(*at, hit, up);
  StyleP s = same ? at->base : nullptr;
  if (!same && at && e.now == e.base) { s = shifted(*at, hit, up, false); if (proof && s && !alike(*compute(e, *e.now, name, hit), *s)) fprintf(stderr, "갈아 끼운 꼴이 다름: %s .%s ::%s\n", e.tag.c_str(), e.cls.empty() ? "" : e.cls[0].c_str(), name); }
  if (!s) s = e.now == e.base ? share(e, e.now, name, hit) : compute(e, *e.now, name, hit);
  if (!s || s->f.noText || s->f.disp == Disp::none || e.f().disp == Disp::none) { if (at) at->paint(), std::erase(doc.stirred, at.get()), at = nullptr, e.stir(); return; }
  if (!at) at = std::make_shared<El>(string("::") + name), at->parent = &e, e.stir();
  remember(*at, hit, up);
  if (same) { if (at->live || at->now != at->base) return; }
  s = settledOn(at->base, s);
  if (at->kids.empty() ? !s->f.text.empty() : at->kids[0]->data != s->f.text) { at->paint(), at->kids.clear(); if (!s->f.text.empty()) { const ElP t = std::make_shared<El>("#text"); t->data = s->f.text, t->parent = at.get(), at->kids.push_back(t); } at->stir(); }
  const StyleP was = at->now;
  begin(*at, *s, false);
  at->base = s, at->now = mixed(*at);
  if (at->live) lives.push_back(at);
  for (const ElP &k : at->kids) k->base = k->now = at->now;
  wear(*at, was);
}
void dress(El &e, const StyleP &up, bool off) {
  e.dirty = false;
  static thread_local vector<Hits> pool;
  Hits hit;
  if (!pool.empty()) hit = std::move(pool.back()), pool.pop_back();
  e.kin = kinOf(e.parent);
  hit.clear(), gather(e, "", hit);
  const StyleP was = e.now;
  StyleP s;
  if (kept(e, hit, up)) s = e.base;
  else if (StyleP q = shifted(e, hit, up, true)) { if (proof && !alike(*compute(e, *up, "", hit), *q)) fprintf(stderr, "갈아 끼운 꼴이 다름: %s .%s\n", e.tag.c_str(), e.cls.empty() ? "" : e.cls[0].c_str()); s = q, remember(e, hit, up); }
  else s = settledOn(e.base, share(e, up, "", hit)), remember(e, hit, up);
  pool.push_back(std::move(hit));
  off |= s->f.disp == Disp::none;
  if (off) e.plays.clear(), e.moves.clear();
  else begin(e, *s, false);
  e.base = s, e.now = off ? s : mixed(e);
  if (e.live) lives.push_back(e.weak_from_this());
  if (e.now->l.back > 0 && !e.mist) e.mist = true, doc.mists.push_back(e.weak_from_this());
  wear(e, was);
  const StyleP give = passing(e);
  if (!pseudos.empty() && !drawn(e.tag)) pseudo(e, e.before, "before"), pseudo(e, e.after, "after");
  if (e.tag == "input") { // 빈 칸의 도움말, 밀대의 홈과 손잡이
    const auto part = [&](const char *name) { Hits h; gather(e, name, h); return compute(e, *e.now, name, h); };
    if (!e.anon) e.anon = std::make_shared<El>("::placeholder"), e.anon->parent = &e;
    StyleP h = part("placeholder");
    if (!h) { auto q = std::make_shared<Style>(inherit(*e.now)); q->l.color = ::css("#757575"), h = q; }
    e.anon->base = e.anon->now = h;
    if (e.attr("type") == "range") for (int i = 0; i < 2; i++) { if (!e.parts[i]) e.parts[i] = std::make_shared<El>("::part"); if (const StyleP q = part(i ? "-webkit-slider-thumb" : "-webkit-slider-runnable-track")) e.parts[i]->base = e.parts[i]->now = q; }
  }
  for (const ElP &k : e.kids) {
    if (!k->isText()) { dress(*k, give, off); continue; }
    k->base = k->now = e.now, k->dirty = false;
    const bool item = e.f().disp >= Disp::flex && e.f().disp <= Disp::inlineGrid && k->data.find_first_not_of(" \t\r\n") != string::npos;
    if (!item) { if (k->anon) std::erase(doc.stirred, k->anon.get()), k->anon = nullptr; continue; }
    if (!k->anon) k->anon = std::make_shared<El>("#anon");
    auto q = std::make_shared<Style>(inherit(*e.now));
    std::fill(q->f.bor, q->f.bor + 4, 0.f), q->f.disp = Disp::block, k->anon->parent = &e, k->anon->now = k->anon->base = q, k->now = q;
  }
}
/** 스타일이 낡은 곳을 찾아 내려간다 */
const StyleP top = [] { auto s = std::make_shared<Style>(); s->vars = std::make_shared<const Vars>(); return s; }();
void walk(El &e, bool off) {
  if (e.dirty || !e.now) return dress(e, e.parent ? passing(*e.parent) : top, off);
  off |= e.f().disp == Disp::none;
  for (const ElP &k : e.kids) if (!k->isText()) walk(*k, off); else if (k->dirty) { k->dirty = false; if (k->base != e.now || !k->now) { e.dirty = true; return walk(e, off); } }
}
/** :has 의 답이 달라진 요소만 다시 입힌다 */
void recheck(El &e, bool &past) {
  unsigned long long b = 0;
  for (size_t i = 0; i < watches.size() && i < 64; i++) if (Rules::hitsOne(e, watches[i].who) && Rules::hitsOne(e, watches[i].what)) b |= 1ull << i;
  if (b != e.hasBits) e.hasBits = b, e.touch(), past = true;
  bool mine = false;
  for (const ElP &k : e.kids) if (!k->isText()) { if (mine) k->touch(); recheck(*k, mine); }
}
bool mediaOne(string_view s) { // (max-height: 640px) 같은 조건 하나
  const size_t a = s.find('('), k = s.find(':', a);
  if (a == s.npos || k == s.npos) return s.find("print") == s.npos;
  const string_view n = trim(s.substr(a + 1, k - a - 1)), w = trim(s.substr(k + 1, s.rfind(')') - k - 1));
  const double v = atof(string(w).c_str());
  if (n == "prefers-reduced-motion") return w != "reduce";
  if (n == "hover" || n == "any-hover") return w == "hover";
  if (n == "pointer" || n == "any-pointer") return w == "fine";
  if (n == "orientation") return (w == "landscape") == (doc.w >= doc.h);
  return n == "max-height" ? doc.h <= v : n == "max-width" ? doc.w <= v : n == "min-width" ? doc.w >= v : n == "min-height" ? doc.h >= v : false;
}
bool mediaHit(string_view s) {
  if (s.starts_with("@media")) s.remove_prefix(6);
  for (const auto &q : split(s, ',')) {
    bool all = true;
    for (size_t i = 0; i < q.size();) { const size_t e = std::min(q.find(" and ", i), q.size()); all &= mediaOne(q.substr(i, e - i)), i = e + 5; }
    if (all) return true;
  }
  return false;
}
void note(const Rules::Complex &c) { // ~ 와 :has 에 나오는 이름을 적어 둔다
  const auto names = [](const Rules::Compound &q, std::unordered_set<string> &to, auto &self) -> void { for (const string &s : q.cls) to.insert("." + s); if (!q.id.empty()) to.insert("#" + q.id); for (const auto &a : q.attrs) to.insert("[" + a.key); for (const auto &p : q.pseudos) for (const auto &o : p.of) for (const auto &r : o.parts) self(r, to, self); };
  for (size_t i = 0; i < c.parts.size(); i++) {
    if (c.parts[i].comb == '~' || c.parts[i].comb == '+') names(c.parts[i - 1], Rules::sideNames, names);
    bool hover = false;
    const std::function<void(const Rules::Pseudo &)> has = [&](const Rules::Pseudo &p) {
      if (p.name == "has") { Watch w; w.who = c.parts[i], w.who.pseudos.clear(), w.who.pseudo.clear(), w.what.pseudos.push_back(p), watches.push_back(w); }
      else for (const auto &o : p.of) for (const auto &r : o.parts) for (const auto &x : r.pseudos) has(x);
    };
    for (const auto &p : c.parts[i].pseudos) has(p);
    for (const auto &p : c.parts[i].pseudos) { if (p.name == "has") for (const auto &o : p.of) for (const auto &r : o.parts) names(r, Rules::hasNames, names); if (p.name == "empty") Rules::empties = true; hover |= p.name == "hover" || p.name == "active"; if (p.name == "is" || p.name == "not") for (const auto &o : p.of) for (const auto &r : o.parts) for (const auto &x : r.pseudos) hover |= x.name == "hover" || x.name == "active"; }
    if (hover) { Rules::Compound q = c.parts[i]; std::erase_if(q.pseudos, [](const auto &p) { return p.name == "is" || p.name == "not"; }); hoverers.push_back(q); }
  }
}
} // namespace

vector<std::pair<string, string>> Rules::pairs(string_view body) {
  vector<std::pair<string, string>> v;
  for (const auto &q : split(body, ';')) { const size_t k = q.find(':'); if (k != q.npos) v.emplace_back(trim(q.substr(0, k)), trim(q.substr(k + 1))); }
  return v;
}
bool media(string_view s) { return mediaHit(s); }
bool Rules::hovers(const El &e) { for (const Compound &c : hoverers) if (hitsOne(e, c, true)) return true; return false; }

// ------------------------------------------------ CSS 파일
void sheet(string_view text) {
  string s;
  for (size_t i = 0; i < text.size();) if (text.substr(i, 2) == "/*") i = text.find("*/", i) + 2; else s += text[i++];
  static int order = 0;
  size_t i = 0;
  const auto close = [&](size_t a) { int d = 1; char q = 0; while (a < s.size() && d) { const char c = s[a]; if (q) { if (c == q) q = 0; } else if (c == '"' || c == '\'') q = c; else if (c == '{') d++; else if (c == '}') d--; a++; } return a - 1; };
  const auto block = [](string_view b) { auto v = std::make_shared<Block>(); for (auto &[k, w] : Rules::pairs(b)) { bool imp = false; string val = w; if (const size_t e = val.rfind('!'); e != val.npos && val.substr(e) == "!important") imp = true, val = string(trim(val.substr(0, e))); v->push_back({k, val, imp}); } return v; };
  const std::function<void(size_t, int)> run = [&](size_t end, int cond) {
    while (i < end) {
      while (i < end && isspace((u8)s[i])) i++;
      if (i >= end) return;
      size_t j = i;
      char q = 0;
      while (j < end && (q || (s[j] != '{' && s[j] != ';'))) { if (q) { if (s[j] == q) q = 0; } else if (s[j] == '"' || s[j] == '\'') q = s[j]; j++; }
      const string_view head = trim(string_view(s).substr(i, j - i));
      if (j >= end) return;
      if (s[j] == ';') { i = j + 1; continue; }
      const size_t e = close(j + 1);
      i = j + 1;
      if (head.starts_with("@media")) conds.push_back({string(head), media(head)}), run(e, (int)conds.size() - 1);
      else if (head.starts_with("@supports")) run(e, cond);
      else if (head.starts_with("@keyframes")) {
        auto &f = frames[string(trim(head.substr(10)))];
        f.clear();
        while (i < e) {
          const size_t a = s.find('{', i);
          if (a == s.npos || a > e) break;
          const size_t b = close(a + 1);
          const auto body = block(string_view(s).substr(a + 1, b - a - 1));
          for (const auto &k : split(string_view(s).substr(i, a - i), ',')) { Key n{k == "from" ? 0.f : k == "to" ? 1.f : std::strtof(string(k).c_str(), nullptr) / 100, {}}; for (const Decl &d : *body) if (d.prop == "animation-timing-function") n.ease = ease(d.val); else n.say.push_back(d); f.push_back(std::move(n)); }
          i = b + 1;
        }
        std::stable_sort(f.begin(), f.end(), [](const auto &a, const auto &b) { return a.at < b.at; });
      } else if (head.starts_with("@property")) {
        Own o;
        for (const Decl &d : *block(string_view(s).substr(j + 1, e - j - 1))) if (d.prop == "inherits") o.passes = d.val == "true"; else if (d.prop == "initial-value") o.first = d.val;
        known[string(trim(head.substr(9)))] = o;
      } else if (head[0] != '@') {
        const auto body = block(string_view(s).substr(j + 1, e - j - 1));
        for (auto &c : Rules::parseList(head)) {
          note(c);
          const auto &l = c.parts.back();
          const auto nameOf = [](const Rules::Compound &l) { return !l.id.empty() ? "#" + l.id : !l.cls.empty() ? "." + l.cls.back() : !l.tag.empty() ? l.tag : string("*"); };
          vector<string> keys{nameOf(l)};
          if (keys[0] == "*") for (const auto &p : l.pseudos) if ((p.name == "is" || p.name == "where") && !p.of.empty()) { keys.clear(); for (const auto &o : p.of) if (const string k = nameOf(o.parts.back()); std::find(keys.begin(), keys.end(), k) == keys.end()) keys.push_back(k); break; }
          for (const string &k : keys) (c.pseudo.empty() ? index : pseudos)[k].push_back((int)rules.size());
          rules.push_back({std::move(c), body, order++, cond});
        }
      }
      i = e + 1;
    }
  };
  run(s.size(), -1);
  forgetTwins();
  for (Rule &r : rules) {
    r.reads.clear(), r.mimics = false;
    for (const Decl &d : *r.body) r.mimics |= d.val.find("inherit") != string::npos;
    for (const Decl &d : *r.body) for (size_t a = 0; (a = d.val.find("--", a)) != string::npos;) { size_t b = a; while (b < d.val.size() && (isalnum((u8)d.val[b]) || d.val[b] == '-' || d.val[b] == '_')) b++; r.reads.push_back(d.val.substr(a, b - a)), a = b; }
    r.need = needOf(r.sel), r.fickle = r.rolls = false; for (const Decl &d : *r.body) r.fickle |= d.val.find("attr(") != string::npos, r.rolls |= d.prop == "transition" && d.val.find("--") != string::npos; }
}

// ------------------------------------------------ 새로 고치기
void restyle(El &e) { e.touch(); }
std::function<void(El &, Act &)> acted;
std::function<void(El &, const char *, const string &)> ended;
bool awake = false;
Ease easeOf(string_view s) { return ease(s); }
void act(El &e, std::shared_ptr<Act> a) { a->p.t0 = doc.time, e.acts.push_back(std::move(a)); if (e.base) e.live = true, lives.push_back(e.weak_from_this()); }
void size(double w, double h) {
  if (doc.w == w && doc.h == h && !doc.mediaDirty) return;
  doc.w = w, doc.h = h, doc.mediaDirty = false, doc.era++;
  for (Cond &c : conds) c.yes = mediaHit(c.say);
  if (doc.html) doc.html->touch(), doc.html->stir(), stain({0, 0, w, h});
}
static bool contained(El &e) { // cqw, cqh 의 기준이 달라졌으면 그 속을 다시 입힌다
  bool any = false;
  for (const ElP &k : e.kids) if (!k->isText() && k->shown) any |= contained(*k);
  if (e.f().sized && e.shown) if (const double w = e.w - e.pad[1] - e.pad[3] - e.bor[1] - e.bor[3], h = e.h - e.pad[0] - e.pad[2] - e.bor[0] - e.bor[2]; std::fabs(w - e.cqw) > 0.01 || std::fabs(h - e.cqh) > 0.01) { e.cqw = w, e.cqh = h, any = true; for (const ElP &k : e.kids) k->isText() ? void() : k->touch(); }
  return any;
}
void settle() {
  if (doc.mediaDirty) size(doc.w, doc.h);
  for (int n = 0; n < 4 && (doc.styleDirty || !doc.stirred.empty()); n++) {
    doc.news++;
    if (doc.hasDirty && !watches.empty()) { bool past = false; doc.hasDirty = false, recheck(*doc.html, past); }
    if (doc.styleDirty) doc.styleDirty = false, walk(*doc.html, false);
    if (!doc.stirred.empty()) layout(), contained(*doc.html);
  }
}
void tick(double time) {
  doc.time = time;
  if (!rollers.empty()) { const auto r = std::move(rollers); rollers.clear(); for (const auto &w : r) if (const ElP e = w.lock()) e->touch(); }
  settle();
  auto list = std::move(lives);
  lives.clear();
  std::unordered_set<El *> seen;
  for (const auto &w : list) {
    const ElP e = w.lock();
    if (!e || !e->live || !e->base || !e->shown || !seen.insert(e.get()).second) { if (e && e->live && !seen.contains(e.get())) lives.push_back(e); continue; }
    const StyleP was = e->now;
    e->now = mixed(*e);
    if (e->live) lives.push_back(e);
    for (const ElP &k : e->kids) if (k->isText() && !k->anon) k->now = e->now;
    if (was != e->now && !e->tag.starts_with("::") && !gives(*was, *e->now)) for (const ElP &k : e->kids) if (!k->isText()) k->touch();
    if (was == e->now || (was->f == e->now->f && was->l == e->now->l)) continue;
    if (was->f == e->now->f && lone(*e, was->l, e->now->l)) continue;
    if (was->f == e->now->f && !drawn(e->tag)) stain(e->ink), e->ink = inkOf(*e), stain(e->ink); else wear(*e, was);
  }
  settle();
  awake = !lives.empty() || !rollers.empty();
  if (!finished.empty()) { const auto list = std::move(finished); finished.clear(); for (const End &f : list) if (const ElP e = f.e.lock()) { if (f.act) { if (acted) acted(*e, *f.act); } else if (ended) ended(*e, "animationend", f.name); } }
}
bool runs(const El &e) { return e.live; }
static const Style &base() { static const Style s; return s; }
Color colorOf(string_view s) { return color(s, {0, 0, 0, 1}, {&base(), 16, doc.w, doc.h, doc.w, doc.h}); }
Flow fontFlow(string_view font) { Style s; fontOf(s, trim(font), {&base(), 10, doc.w, doc.h, doc.w, doc.h}); return s.f; }
string told(El &e, string_view p) {
  settle();
  if (!e.now) return "";
  const Flow &f = e.f();
  const Look &l = e.l();
  char b[96];
  const auto px = [&](double v) { snprintf(b, sizeof b, "%.6gpx", v); return string(b); };
  const auto hue = [&](const Color &c) { if (c.a >= 1) snprintf(b, sizeof b, "rgb(%d, %d, %d)", (int)jround(c.r * 255), (int)jround(c.g * 255), (int)jround(c.b * 255)); else snprintf(b, sizeof b, "rgba(%d, %d, %d, %.3g)", (int)jround(c.r * 255), (int)jround(c.g * 255), (int)jround(c.b * 255), c.a); return string(b); };
  if (p == "font-size") return px(f.fs);
  if (p == "font-family") return f.family;
  if (p == "font-weight") return std::to_string(f.weight);
  if (p == "letter-spacing") return f.ls ? px(f.ls) : "normal";
  if (p == "line-height") return f.lhPx ? px(f.lhPx) : f.lhNum ? px(f.lhNum * f.fs) : "normal";
  if (p == "color") return hue(l.color);
  if (p == "background-color") return hue(l.bg);
  if (p == "fill") return !l.fillRef.empty() ? "url(" + l.fillRef + ")" : l.noFill ? "none" : hue(l.fill);
  if (p == "stroke") return !l.strokeRef.empty() ? "url(" + l.strokeRef + ")" : l.noStroke ? "none" : hue(l.stroke);
  if (p == "stroke-width") return px(l.strokeW);
  if (p == "opacity") { snprintf(b, sizeof b, "%.6g", l.opacity); return b; }
  if (p == "visibility") return l.visible ? "visible" : "hidden";
  if (p == "display") { static const char *N[] = {"none", "block", "inline", "inline-block", "flex", "inline-flex", "grid", "inline-grid", "contents", "table", "table-row-group", "table-row", "table-cell"}; for (const El *q = &e; q; q = q->parent) if (q->now && q->f().disp == Disp::none) return q == &e ? "none" : N[(int)f.disp]; return N[(int)f.disp]; }
  if (p == "width") return px(e.w - (f.content ? e.pad[1] + e.pad[3] + e.bor[1] + e.bor[3] : 0));
  if (p == "height") return px(e.h - (f.content ? e.pad[0] + e.pad[2] + e.bor[0] + e.bor[2] : 0));
  if (p == "cursor") return l.cursor;
  if (p.starts_with("--") && e.now->vars) { const string *i = e.now->vars->find(string(p)); return i ? *i : ""; }
  return "";
}
} // namespace Ui
