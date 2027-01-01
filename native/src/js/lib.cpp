// 자바스크립트에 원래 있는 것들: 배열, 글, 수, Map, JSON, 정규식 ... (게임이 쓰는 만큼)
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <functional>
#include <unordered_map>
#include "js.hpp"

std::string narrow(std::u16string_view s);
V promiseCall(Promise *p, Atom k, const A &a);
static V strv(std::u16string_view s) { return V(narrow(s)); }
static std::string nameOf(Atom k) { return str(atomName(k)); }

// ------------------------------------------------ 정규식: 되돌아가며 맞춰 보는 작은 것
namespace {
struct Node {
  enum K : uint8_t { Ch, Any, Set, Start, End, Group, Look, Word } k;
  char16_t ch = 0;
  bool no = false, lazy = false;
  int cap = -1, lo = 1, hi = 1; // hi -1: 끝없이
  std::vector<std::pair<char16_t, char16_t>> set;
  std::vector<std::vector<Node>> alts;
};
struct Rx { std::vector<std::vector<Node>> alts; int caps = 1; bool g = false, i = false, m = false; std::string src; };
struct Regex final : Cell { const Rx *rx; double last = 0; explicit Regex(const Rx *r) : Cell(Kind::regex), rx(r) {} };
char16_t low(char16_t c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
struct Parser {
  std::u16string s;
  Rx &rx;
  size_t i = 0;
  static void cls(Node &n, char16_t c) {
    const auto add = [&](std::initializer_list<std::pair<char16_t, char16_t>> l) { n.set.insert(n.set.end(), l); };
    if (c == 'd') add({{'0', '9'}});
    else if (c == 'w') add({{'0', '9'}, {'A', 'Z'}, {'a', 'z'}, {'_', '_'}});
    else if (c == 's') add({{9, 13}, {' ', ' '}, {0xA0, 0xA0}, {0x2028, 0x2029}, {0x3000, 0x3000}, {0xFEFF, 0xFEFF}});
    else if (c == 'D') add({{0, '0' - 1}, {'9' + 1, 0xFFFF}});
    else if (c == 'W') add({{0, '0' - 1}, {'9' + 1, 'A' - 1}, {'Z' + 1, '_' - 1}, {'_' + 1, 'a' - 1}, {'z' + 1, 0xFFFF}});
    else if (c == 'S') add({{0, 8}, {14, 31}, {33, 0x9F}, {0xA1, 0x2027}, {0x202A, 0x2FFF}, {0x3001, 0xFEFE}, {0xFF00, 0xFFFF}});
  }
  char16_t hex(int n) { int v = 0; while (n--) { const char16_t c = low(s[i++]); v = v * 16 + (c <= '9' ? c - '0' : c - 'a' + 10); } return (char16_t)v; }
  char16_t esc(char16_t c) { switch (c) { case 'n': return '\n'; case 't': return '\t'; case 'r': return '\r'; case 'x': return hex(2); case 'u': return hex(4); default: return c; } }
  std::vector<std::vector<Node>> alts() {
    std::vector<std::vector<Node>> out(1);
    while (i < s.size() && s[i] != ')') {
      if (s[i] == '|') { i++, out.emplace_back(); continue; }
      Node n;
      const char16_t c = s[i++];
      if (c == '.') n.k = Node::Any;
      else if (c == '^') n.k = Node::Start;
      else if (c == '$') n.k = Node::End;
      else if (c == '(') {
        n.k = Node::Group;
        if (s[i] == '?' && s[i + 1] == ':') i += 2;
        else if (s[i] == '?' && (s[i + 1] == '=' || s[i + 1] == '!')) n.k = Node::Look, n.no = s[i + 1] == '!', i += 2;
        else n.cap = rx.caps++;
        n.alts = alts(), i++;
      } else if (c == '[') {
        n.k = Node::Set;
        if (s[i] == '^') n.no = true, i++;
        while (s[i] != ']') {
          char16_t a = s[i++];
          if (a == '\\') { a = s[i++]; if (std::u16string_view(u"dwsDWS").find(a) != std::u16string_view::npos) { cls(n, a); continue; } a = esc(a); }
          char16_t b = a;
          if (s[i] == '-' && s[i + 1] != ']') { i++, b = s[i++]; if (b == '\\') b = esc(s[i++]); }
          n.set.emplace_back(a, b);
        }
        i++;
      } else if (c == '\\') {
        const char16_t e = s[i++];
        if (std::u16string_view(u"dwsDWS").find(e) != std::u16string_view::npos) n.k = Node::Set, cls(n, e);
        else if (e == 'b' || e == 'B') n.k = Node::Word, n.no = e == 'B';
        else n.k = Node::Ch, n.ch = esc(e);
      } else n.k = Node::Ch, n.ch = c;
      if (i < s.size()) {
        const char16_t q = s[i];
        if (q == '*') n.lo = 0, n.hi = -1, i++;
        else if (q == '+') n.lo = 1, n.hi = -1, i++;
        else if (q == '?') n.lo = 0, n.hi = 1, i++;
        else if (q == '{' && s[i + 1] >= '0' && s[i + 1] <= '9') {
          i++;
          const auto dec = [&] { int v = 0; while (s[i] >= '0' && s[i] <= '9') v = v * 10 + (s[i++] - '0'); return v; };
          n.lo = n.hi = dec();
          if (s[i] == ',') { i++; n.hi = s[i] == '}' ? -1 : dec(); }
          i++;
        }
        if ((n.lo != 1 || n.hi != 1) && i < s.size() && s[i] == '?') n.lazy = true, i++;
      }
      out.back().push_back(std::move(n));
    }
    return out;
  }
};
struct Match {
  const Rx &rx;
  std::u16string_view s;
  std::vector<int> cap;
  using Next = const std::function<bool(size_t)> &;
  bool one(const Node &n, size_t i) const {
    if (i >= s.size()) return false;
    const char16_t c = s[i];
    if (n.k == Node::Any) return c != '\n' && c != '\r';
    if (n.k == Node::Ch) return rx.i ? low(c) == low(n.ch) : c == n.ch;
    bool in = false;
    for (const auto &[a, b] : n.set) if ((c >= a && c <= b) || (rx.i && ((low(c) >= a && low(c) <= b) || (c >= 'a' && c <= 'z' && c - 32 >= a && c - 32 <= b)))) { in = true; break; }
    return in != n.no;
  }
  bool seq(const std::vector<Node> &l, size_t at, size_t i, Next k) {
    if (at == l.size()) return k(i);
    const Node &n = l[at];
    if (n.k <= Node::Set) {
      int most = 0;
      while ((n.hi < 0 || most < n.hi) && one(n, i + most)) { most++; if (n.lazy && most >= n.lo) break; }
      if (most < n.lo) return false;
      if (n.lazy) { for (int q = n.lo;; q++) { if (seq(l, at + 1, i + q, k)) return true; if ((n.hi >= 0 && q >= n.hi) || !one(n, i + q)) return false; } }
      for (int q = most; q >= n.lo; q--) if (seq(l, at + 1, i + q, k)) return true;
      return false;
    }
    if (n.k == Node::Start) return (i == 0 || (rx.m && s[i - 1] == '\n')) && seq(l, at + 1, i, k);
    if (n.k == Node::End) return (i == s.size() || (rx.m && s[i] == '\n')) && seq(l, at + 1, i, k);
    if (n.k == Node::Word) { const auto w = [&](size_t q) { return q < s.size() && ((s[q] >= '0' && s[q] <= '9') || (low(s[q]) >= 'a' && low(s[q]) <= 'z') || s[q] == '_'); }; return ((i > 0 && w(i - 1)) != w(i)) != n.no && seq(l, at + 1, i, k); }
    if (n.k == Node::Look) { const auto keep = cap; bool ok = false; for (const auto &a : n.alts) if (seq(a, 0, i, [](size_t) { return true; })) { ok = true; break; } if (ok == n.no) { cap = keep; return false; } return seq(l, at + 1, i, k); }
    return group(l, at, i, 0, k);
  }
  bool group(const std::vector<Node> &l, size_t at, size_t i, int done, Next k) {
    const Node &n = l[at];
    const auto more = [&] {
      if (n.hi >= 0 && done >= n.hi) return false;
      for (const auto &a : n.alts) {
        const auto keep = cap;
        if (seq(a, 0, i, [&](size_t e) { if (e == i && done >= n.lo) return false; int p = -1, q = -1; if (n.cap > 0) p = cap[n.cap * 2], q = cap[n.cap * 2 + 1], cap[n.cap * 2] = (int)i, cap[n.cap * 2 + 1] = (int)e; if (group(l, at, e, done + 1, k)) return true; if (n.cap > 0) cap[n.cap * 2] = p, cap[n.cap * 2 + 1] = q; return false; })) return true;
        cap = keep;
      }
      return false;
    };
    if (done < n.lo) return more();
    return n.lazy ? seq(l, at + 1, i, k) || more() : more() || seq(l, at + 1, i, k);
  }
  bool from(size_t i) {
    for (; i <= s.size(); i++) {
      cap.assign(rx.caps * 2, -1);
      for (const auto &a : rx.alts) if (seq(a, 0, i, [&](size_t e) { cap[0] = (int)i, cap[1] = (int)e; return true; })) return true;
    }
    return false;
  }
  V part(int c) const { return cap[c * 2] < 0 ? V() : strv(s.substr(cap[c * 2], cap[c * 2 + 1] - cap[c * 2])); }
  V list() const { std::vector<V> v; for (int c = 0; c < rx.caps; c++) v.push_back(part(c)); return arr(std::move(v)); }
};
Regex *rxOf(const V &v) { return v.is(Kind::regex) ? static_cast<Regex *>(v.c()) : nullptr; }
} // namespace
V regex(const char *src, const char *flags) {
  static std::unordered_map<std::string, std::unique_ptr<Rx>> made;
  auto &r = made[std::string(flags) + "/" + src];
  if (!r) {
    r = std::make_unique<Rx>(), r->src = src;
    for (const char *f = flags; *f; f++) (*f == 'g' ? r->g : *f == 'i' ? r->i : r->m) = true;
    Str t{std::string(src)};
    Parser p{t.wide(), *r};
    p.s += u'\0', p.s.pop_back();
    r->alts = p.alts();
  }
  return V(static_cast<Cell *>(cell<Regex>(r.get())));
}

// ------------------------------------------------ 글
static V strSlice(Str *s, double a, double b) {
  const double n = (double)s->size();
  a = jsMax(0, jsMin(a, n)), b = jsMax(0, jsMin(b, n));
  if (a >= b) return V("");
  if (s->ascii) return V(std::string_view(s->s).substr((size_t)a, (size_t)(b - a)));
  return strv(std::u16string_view(s->wide()).substr((size_t)a, (size_t)(b - a)));
}
static double whole(const V &v, double none) { if (isUndef(v)) return none; const double d = num(v); return d != d ? 0 : std::trunc(d); }
static V expand(const Match &m, const std::string &t) { // $1 $& 를 채운다
  std::string o;
  for (size_t i = 0; i < t.size(); i++) {
    if (t[i] != '$' || i + 1 >= t.size()) { o += t[i]; continue; }
    const char c = t[i + 1];
    if (c == '$') o += '$', i++;
    else if (c == '&') o += str(m.part(0)), i++;
    else if (c >= '1' && c <= '9' && c - '0' < m.rx.caps) { const V p = m.part(c - '0'); if (!isUndef(p)) o += str(p); i++; }
    else o += '$';
  }
  return V(o);
}
static V replaceIn(Str *s, const V &what, const V &with, bool all) {
  const bool call1 = with.is(Kind::fn) || with.is(Kind::host);
  if (Regex *r = rxOf(what)) {
    const std::u16string &w = s->wide();
    Match m{*r->rx, w, {}};
    std::string o;
    size_t at = 0;
    for (size_t from = 0; from <= w.size() && m.from(from);) {
      o += narrow(std::u16string_view(w).substr(at, m.cap[0] - at));
      if (call1) { V l = m.list(); R(l)->v.push_back(V((double)m.cap[0])), R(l)->v.push_back(V(s)); o += str(call(with, A(R(l)->v.data(), R(l)->v.size()))); }
      else o += str(expand(m, str(with)));
      at = m.cap[1], from = m.cap[1] > m.cap[0] ? at : at + 1;
      if (!r->rx->g) break;
    }
    return V(o + narrow(std::u16string_view(w).substr(std::min(at, w.size()))));
  }
  const std::string q = str(what);
  std::string o;
  size_t at = 0;
  for (size_t i; (i = s->s.find(q, at)) != std::string::npos;) {
    o.append(s->s, at, i - at), o += str(call1 ? call(with, {what, V((double)i), V(s)}) : with), at = i + q.size();
    if (!all || q.empty()) break;
  }
  return V(o.append(s->s, at));
}
static int rankOf(char16_t c) { return c >= 0xAC00 && c <= 0xD7A3 ? 2 : (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ? 3 : c >= '0' && c <= '9' ? 1 : c < 128 ? 0 : 4; } // 한국어 순서: 기호, 숫자, 한글, 영문
static V strCall(Str *s, Atom k, const A &a) {
  const double n = (double)s->size();
  const V me(s);
  switch (k) {
    case A_toString: case A_valueOf: return me;
    case A_slice: { double x = whole(a[0], 0), y = whole(a[1], n); return strSlice(s, x < 0 ? x + n : x, y < 0 ? y + n : y); }
    case A_substring: { double x = whole(a[0], 0), y = whole(a[1], n); return strSlice(s, jsMin(jsMax(x, 0), jsMax(y, 0)), jsMax(x, y)); }
    case A_charAt: return strSlice(s, whole(a[0], 0), whole(a[0], 0) + 1);
    case A_at: { const double i = whole(a[0], 0); return strSlice(s, i < 0 ? i + n : i, (i < 0 ? i + n : i) + 1); }
    case A_charCodeAt: case A_codePointAt: { const double i = whole(a[0], 0); if (i < 0 || i >= n) return k == A_charCodeAt ? V(JS_NAN) : V(); return s->ascii ? V((double)(unsigned char)s->s[(size_t)i]) : V((double)s->wide()[(size_t)i]); }
    case A_indexOf: case A_includes: case A_lastIndexOf: {
      const std::string q = str(a[0]);
      size_t i = k == A_lastIndexOf ? s->s.rfind(q) : s->s.find(q, s->ascii ? (size_t)jsMax(0, whole(a[1], 0)) : 0);
      if (k == A_includes) return i != std::string::npos;
      if (i == std::string::npos) return -1.;
      if (!s->ascii) { Str t(s->s.substr(0, i)); return (double)t.wide().size(); }
      return (double)i;
    }
    case A_startsWith: return s->s.compare(0, str(a[0]).size(), str(a[0])) == 0;
    case A_endsWith: { const std::string q = str(a[0]); return q.size() <= s->s.size() && s->s.compare(s->s.size() - q.size(), q.size(), q) == 0; }
    case A_trim: case A_trimEnd: case A_trimStart: { size_t x = 0, y = s->s.size(); if (k != A_trimEnd) while (x < y && (unsigned char)s->s[x] <= ' ') x++; if (k != A_trimStart) while (y > x && (unsigned char)s->s[y - 1] <= ' ') y--; return V(std::string_view(s->s).substr(x, y - x)); }
    case A_padStart: case A_padEnd: { const std::string f = isUndef(a[1]) ? " " : str(a[1]); std::string p; for (double i = n; i < num(a[0]); i++) p += f[p.size() % f.size()]; return V(k == A_padStart ? p + s->s : s->s + p); }
    case A_repeat: { std::string o; for (double i = 0; i < num(a[0]); i++) o += s->s; return V(o); }
    case A_toUpperCase: case A_toLowerCase: { std::string o = s->s; for (char &c : o) if (k == A_toUpperCase ? c >= 'a' && c <= 'z' : c >= 'A' && c <= 'Z') c ^= 32; return V(o); }
    case A_split: {
      std::vector<V> v;
      if (isUndef(a[0])) return arr({me});
      if (Regex *r = rxOf(a[0])) {
        const std::u16string &w = s->wide();
        Match m{*r->rx, w, {}};
        size_t at = 0;
        for (size_t from = 0; from < w.size() && m.from(from);) { if (m.cap[1] == m.cap[0]) { from = m.cap[1] + 1; continue; } v.push_back(strv(std::u16string_view(w).substr(at, m.cap[0] - at))); for (int c = 1; c < r->rx->caps; c++) v.push_back(m.part(c)); at = from = m.cap[1]; }
        v.push_back(strv(std::u16string_view(w).substr(at)));
        return arr(std::move(v));
      }
      const std::string q = str(a[0]);
      if (q.empty()) { if (s->ascii) for (char c : s->s) v.push_back(V(std::string(1, c))); else for (char16_t c : s->wide()) v.push_back(strv(std::u16string_view(&c, 1))); return arr(std::move(v)); }
      size_t at = 0;
      for (size_t i; (i = s->s.find(q, at)) != std::string::npos; at = i + q.size()) v.push_back(V(std::string_view(s->s).substr(at, i - at)));
      v.push_back(V(std::string_view(s->s).substr(at)));
      if (!isUndef(a[1]) && v.size() > num(a[1])) v.resize((size_t)num(a[1]));
      return arr(std::move(v));
    }
    case A_replace: return replaceIn(s, a[0], a[1], false);
    case A_replaceAll: return replaceIn(s, a[0], a[1], true);
    case A_match: case A_matchAll: {
      Regex *r = rxOf(a[0]);
      if (!r) typeError("match 에는 정규식이 필요합니다");
      const std::u16string &w = s->wide();
      Match m{*r->rx, w, {}};
      if (!r->rx->g) return m.from(0) ? m.list() : V(nullptr);
      std::vector<V> v;
      for (size_t from = 0; from <= w.size() && m.from(from); from = m.cap[1] > m.cap[0] ? m.cap[1] : m.cap[1] + 1) v.push_back(k == A_match ? m.part(0) : m.list());
      return v.empty() && k == A_match ? V(nullptr) : arr(std::move(v));
    }
    case A_search: { Regex *r = rxOf(a[0]); Match m{*r->rx, s->wide(), {}}; return m.from(0) ? (double)m.cap[0] : -1.; }
    case A_concat: { std::string o = s->s; for (uint32_t i = 0; i < a.n; i++) o += str(a.p[i]); return V(o); }
    case A_normalize: return me;
    case A_localeCompare: {
      Str t(str(a[0]));
      const std::u16string &x = s->wide(), &y = t.wide();
      for (size_t i = 0; i < std::min(x.size(), y.size()); i++) { const char16_t p = low(x[i]), q = low(y[i]); if (p == q) continue; const int c = rankOf(p), d = rankOf(q); return c != d ? (c < d ? -1. : 1.) : p < q ? -1. : 1.; }
      return x.size() == y.size() ? (x == y ? 0. : x > y ? -1. : 1.) : x.size() < y.size() ? -1. : 1.;
    }
  }
  typeError("글." + nameOf(k) + " 은 없습니다");
}
static V numCall(double d, Atom k, const A &a) {
  if (k == A_toFixed) {
    const int n = (int)whole(a[0], 0);
    if (!std::isfinite(d)) return V(numStr(d));
    char b[400];
    std::snprintf(b, sizeof b, "%.*f", n, d); // 이진수의 참값을 그대로 반올림한다. 딱 가운데일 때만 위로
    std::string o(b);
    if (n < 15) { char more[400]; std::snprintf(more, sizeof more, "%.*f", n + 30, d); const char *dot = std::strchr(more, '.'); if (dot && dot[1 + n] == '5' && std::strspn(dot + 2 + n, "0") == std::strlen(dot + 2 + n)) { const double up = std::pow(10., -n); std::snprintf(b, sizeof b, "%.*f", n, d + (d < 0 ? -up : up) * 0.1); o = b; } }
    if (o[0] == '-' && o.find_first_not_of("-0.") == std::string::npos && d == 0) o.erase(0, 1);
    return V(o);
  }
  if (k == A_toString) {
    const int r = isUndef(a[0]) ? 10 : toInt(num(a[0]));
    if (r == 10) return V(numStr(d));
    std::string o;
    double w = std::floor(std::fabs(d)), f = std::fabs(d) - w;
    do { o.insert(o.begin(), "0123456789abcdefghijklmnopqrstuvwxyz"[(int)std::fmod(w, r)]); w = std::floor(w / r); } while (w > 0);
    if (f > 0) { o += '.'; for (int i = 0; i < 52 && f > 0; i++) { f *= r; o += "0123456789abcdefghijklmnopqrstuvwxyz"[(int)f]; f -= std::floor(f); } }
    return V(d < 0 ? "-" + o : o);
  }
  if (k == A_toLocaleString) { std::string o = numStr(std::fabs(d)), t; const size_t dot = o.find('.'), w = dot == std::string::npos ? o.size() : dot; for (size_t i = 0; i < w; i++) { if (i && (w - i) % 3 == 0) t += ','; t += o[i]; } return V((d < 0 ? "-" : "") + t + o.substr(w)); }
  if (k == A_valueOf) return d;
  typeError("수." + nameOf(k) + " 은 없습니다");
}

// ------------------------------------------------ 배열
static void sortBy(std::vector<V> &v, const V &f) {
  const auto before = [&](const V &a, const V &b) { // b 가 a 보다 앞이면 참
    if (isUndef(a) || isUndef(b)) return isUndef(a) && !isUndef(b);
    if (isUndef(f)) { const std::string x = str(a), y = str(b); return y < x; }
    return num(call(f, {a, b})) > 0;
  };
  std::vector<V> t(v.size());
  for (size_t w = 1; w < v.size(); w *= 2) { // 아래에서부터 합치기 (순서가 같은 것은 제자리)
    for (size_t i = 0; i < v.size(); i += 2 * w) {
      size_t a = i, am = std::min(i + w, v.size()), b = am, bm = std::min(i + 2 * w, v.size()), o = i;
      while (a < am && b < bm) t[o++] = before(v[a], v[b]) ? v[b++] : v[a++];
      while (a < am) t[o++] = v[a++];
      while (b < bm) t[o++] = v[b++];
    }
    v.swap(t);
  }
}
static void flatInto(std::vector<V> &o, const std::vector<V> &v, double deep) { for (const V &x : v) if (x.is(Kind::arr) && deep >= 1) flatInto(o, R(x)->v, deep - 1); else o.push_back(x); }
static V arrCall(Arr *q, Atom k, const A &a) {
  std::vector<V> &v = q->v;
  const V me(q), f = a[0];
  const auto ask = [&](size_t i) { const V x = v[i]; return call(f, {x, V((double)i), me}); };
  const double n = (double)v.size();
  const auto from = [&](const V &x, double none) { const double d = whole(x, none); return (size_t)(d < 0 ? jsMax(0, d + n) : jsMin(d, n)); };
  switch (k) {
    case A_push: for (uint32_t i = 0; i < a.n; i++) v.push_back(a.p[i]); gcExtra(8); return (double)v.size();
    case A_pop: { if (v.empty()) return V(); const V x = v.back(); v.pop_back(); return x; }
    case A_shift: { if (v.empty()) return V(); const V x = v.front(); v.erase(v.begin()); return x; }
    case A_unshift: v.insert(v.begin(), a.p, a.p + a.n); return (double)v.size();
    case A_map: { std::vector<V> o(v.size()); const V r = arr(std::move(o)); for (size_t i = 0; i < v.size() && i < R(r)->v.size(); i++) { const V x = ask(i); R(r)->v[i] = x; } return r; }
    case A_filter: { std::vector<V> o; for (size_t i = 0; i < v.size(); i++) { const V x = v[i]; if (truthy(call(f, {x, V((double)i), me}))) o.push_back(x); } return arr(std::move(o)); }
    case A_forEach: for (size_t i = 0; i < v.size(); i++) ask(i); return V();
    case A_some: for (size_t i = 0; i < v.size(); i++) if (truthy(ask(i))) return true; return false;
    case A_every: for (size_t i = 0; i < v.size(); i++) if (!truthy(ask(i))) return false; return true;
    case A_find: for (size_t i = 0; i < v.size(); i++) { const V x = v[i]; if (truthy(call(f, {x, V((double)i), me}))) return x; } return V();
    case A_findLast: for (size_t i = v.size(); i--;) { const V x = v[i]; if (truthy(call(f, {x, V((double)i), me}))) return x; } return V();
    case A_findIndex: for (size_t i = 0; i < v.size(); i++) if (truthy(ask(i))) return (double)i; return -1.;
    case A_findLastIndex: for (size_t i = v.size(); i--;) if (truthy(ask(i))) return (double)i; return -1.;
    case A_includes: for (const V &x : v) if (same(x, f) || (x.isNum() && f.isNum() && x.d() != x.d() && f.d() != f.d())) return true; return false;
    case A_indexOf: for (size_t i = from(a[1], 0); i < v.size(); i++) if (same(v[i], f)) return (double)i; return -1.;
    case A_lastIndexOf: for (size_t i = v.size(); i--;) if (same(v[i], f)) return (double)i; return -1.;
    case A_join: { const std::string s = isUndef(f) ? "," : str(f); std::string o; for (size_t i = 0; i < v.size(); i++) { if (i) o += s; if (!nullish(v[i])) { if (v[i].is(Kind::str)) o += S(v[i])->s; else o += str(v[i]); } } return V(o); }
    case A_slice: { const size_t x = from(a[0], 0), y = from(a[1], n); return x < y ? arr(std::vector<V>(v.begin() + x, v.begin() + y)) : arr(); }
    case A_splice: { const size_t x = from(a[0], 0); const size_t c = a.n < 2 ? v.size() - x : (size_t)jsMax(0, jsMin(whole(a[1], 0), (double)(v.size() - x))); const V r = arr(std::vector<V>(v.begin() + x, v.begin() + x + c)); v.erase(v.begin() + x, v.begin() + x + c); if (a.n > 2) v.insert(v.begin() + x, a.p + 2, a.p + a.n); return r; }
    case A_concat: { std::vector<V> o = v; for (uint32_t i = 0; i < a.n; i++) if (a.p[i].is(Kind::arr)) { const auto &x = R(a.p[i])->v; o.insert(o.end(), x.begin(), x.end()); } else o.push_back(a.p[i]); return arr(std::move(o)); }
    case A_reverse: std::reverse(v.begin(), v.end()); return me;
    case A_sort: { std::vector<V> t = v; sortBy(t, f); v = std::move(t); return me; }
    case A_toSorted: { std::vector<V> t = v; sortBy(t, f); return arr(std::move(t)); }
    case A_reduce: case A_reduceRight: { const bool back = k == A_reduceRight; size_t i = 0; V x; if (a.n > 1) x = a[1]; else { if (v.empty()) typeError("빈 배열의 reduce"); x = back ? v.back() : v[0], i = 1; } for (; i < v.size(); i++) { const size_t w = back ? v.size() - 1 - i : i; const V y = v[w]; x = call(f, {x, y, V((double)w), me}); } return x; }
    case A_flat: { std::vector<V> o; flatInto(o, v, whole(a[0], 1)); return arr(std::move(o)); }
    case A_flatMap: { std::vector<V> o; for (size_t i = 0; i < v.size(); i++) { const V x = ask(i); if (x.is(Kind::arr)) o.insert(o.end(), R(x)->v.begin(), R(x)->v.end()); else o.push_back(x); } return arr(std::move(o)); }
    case A_fill: for (size_t i = from(a[1], 0), e = from(a[2], n); i < e; i++) v[i] = f; return me;
    case A_at: { const double i = whole(f, 0); return idx(me, i < 0 ? i + n : i); }
    case A_keys: { std::vector<V> o; for (size_t i = 0; i < v.size(); i++) o.push_back((double)i); return arr(std::move(o)); }
    case A_values: return arr(std::vector<V>(v));
    case A_entries: { std::vector<V> o; for (size_t i = 0; i < v.size(); i++) o.push_back(arr({V((double)i), v[i]})); return arr(std::move(o)); }
    case A_toString: return V(str(me));
    case A_item: return idx(me, num(f));
  }
  typeError("배열." + nameOf(k) + " 은 없습니다");
}
static V pairOf(const Table::Row &r, Kind k) { return k == Kind::set ? arr({r.k, r.k}) : arr({r.k, r.v}); }
static V tableCall(Table *t, Atom k, const A &a) {
  const V me(t);
  const bool set = t->kind == Kind::set;
  switch (k) {
    case A_get: { const int i = t->find(a[0]); return i < 0 ? V() : t->rows[i].v; }
    case A_has: return t->find(a[0]) >= 0;
    case A_set: t->put(a[0], a[1]); return me;
    case A_add: t->put(a[0], a[0]); return me;
    case A_delete: return t->drop(a[0]);
    case A_clear: t->clear(); return V();
    case A_forEach: for (size_t i = 0; i < t->rows.size(); i++) if (!t->rows[i].gone) { const Table::Row r = t->rows[i]; call(a[0], {set ? r.k : r.v, r.k, me}); } return V();
    case A_keys: case A_values: case A_entries: { std::vector<V> o; for (const auto &r : t->rows) if (!r.gone) o.push_back(k == A_entries ? pairOf(r, t->kind) : k == A_keys || set ? r.k : r.v); return arr(std::move(o)); }
  }
  typeError("Map." + nameOf(k) + " 은 없습니다");
}
static V typedOf(Ty t, const V &a, const V &b, const V &c) {
  const size_t w = Typed::wide(t);
  if (a.is(Kind::bytes)) { Bytes *s = static_cast<Bytes *>(a.c()); const size_t off = (size_t)whole(b, 0), n = isUndef(c) ? (s->n - off) / w : (size_t)num(c); return V(static_cast<Cell *>(cell<Typed>(t, s, s->p + off, n))); }
  if (a.isNum() || isUndef(a)) { const size_t n = (size_t)whole(a, 0); Bytes *s = cell<Bytes>(n * w); return V(static_cast<Cell *>(cell<Typed>(t, s, s->p, n))); }
  const V l = a.is(Kind::typed) ? a : listOf(a);
  const size_t n = (size_t)len(l);
  Bytes *s = cell<Bytes>(n * w);
  Typed *o = cell<Typed>(t, s, s->p, n);
  for (size_t i = 0; i < n; i++) o->set(i, num(idx(l, (double)i)));
  return V(static_cast<Cell *>(o));
}
static V typedCall(Typed *t, Atom k, const A &a) {
  const V me(t);
  const double n = (double)t->n;
  const auto from = [&](const V &x, double none) { const double d = whole(x, none); return (size_t)(d < 0 ? jsMax(0, d + n) : jsMin(d, n)); };
  const size_t w = Typed::wide(t->t);
  if (t->t == Ty::view) { // DataView
    const size_t at = (size_t)num(a[0]);
    const std::string q = nameOf(k);
    const bool put = q[0] == 's', little = truthy(a[put ? 2 : 1]);
    const std::string_view ty = std::string_view(q).substr(3);
    const Ty e = ty == "Uint8" ? Ty::u8 : ty == "Int8" ? Ty::i8 : ty == "Uint16" ? Ty::u16 : ty == "Int16" ? Ty::i16 : ty == "Uint32" ? Ty::u32 : ty == "Int32" ? Ty::i32 : ty == "Float32" ? Ty::f32 : Ty::f64;
    const size_t z = Typed::wide(e);
    if (at + z > t->n) throw_(error(A_RangeError, "DataView 밖"));
    uint8_t b[8];
    Typed one(e, nullptr, b, 1);
    if (put) { one.set(0, num(a[1])); if (!little) std::reverse(b, b + z); std::memcpy(t->p + at, b, z); return V(); }
    std::memcpy(b, t->p + at, z);
    if (!little) std::reverse(b, b + z);
    return one.get(0);
  }
  switch (k) {
    case A_fill: for (size_t i = from(a[1], 0), e = from(a[2], n); i < e; i++) t->set(i, num(a[0])); return me;
    case A_set: { const size_t off = (size_t)whole(a[1], 0); if (a[0].is(Kind::typed)) { Typed *s = static_cast<Typed *>(a[0].c()); if (s->t == t->t) { std::memmove(t->p + off * w, s->p, std::min(s->n, t->n - off) * w); return V(); } } const size_t m = (size_t)len(a[0]); for (size_t i = 0; i < m && i + off < t->n; i++) t->set(i + off, num(idx(a[0], (double)i))); return V(); }
    case A_subarray: { const size_t x = from(a[0], 0), y = from(a[1], n); return V(static_cast<Cell *>(cell<Typed>(t->t, t->buf, t->p + x * w, y > x ? y - x : 0))); }
    case A_slice: { const size_t x = from(a[0], 0), y = from(a[1], n), m = y > x ? y - x : 0; Bytes *s = cell<Bytes>(m * w); std::memcpy(s->p, t->p + x * w, m * w); return V(static_cast<Cell *>(cell<Typed>(t->t, s, s->p, m))); }
    case A_map: { Bytes *s = cell<Bytes>(t->n * w); Typed *o = cell<Typed>(t->t, s, s->p, t->n); const V r(o); for (size_t i = 0; i < t->n; i++) o->set(i, num(call(a[0], {V(t->get(i)), V((double)i), me}))); return r; }
  }
  const V l = listOf(me);
  return arrCall(R(l), k, a);
}
static V rxCall(Regex *r, Atom k, const A &a) {
  Str s(str(a[0]));
  Match m{*r->rx, s.wide(), {}};
  const bool ok = m.from(r->rx->g ? (size_t)r->last : 0);
  if (r->rx->g) r->last = ok ? m.cap[1] : 0;
  if (k == A_test) return ok;
  if (k == A_exec) return ok ? m.list() : V(nullptr);
  typeError("정규식." + nameOf(k) + " 은 없습니다");
}

// ------------------------------------------------ 속을 읽고 쓰고 부르기
V getSlow(const V &o, Atom k) {
  if (o.isNum() || o.isBool()) return V();
  if (!o.isCell()) typeError(str(o) + " 에서 " + nameOf(k) + " 을 읽을 수 없습니다");
  switch (o.c()->kind) {
    case Kind::host: return static_cast<Host *>(o.c())->get(k);
    case Kind::str: if (k == A_length) return (double)S(o)->size(); { const std::string n = nameOf(k); if (n[0] >= '0' && n[0] <= '9') return idxSlow(o, std::atof(n.c_str())); } return V();
    case Kind::arr: if (k == A_length) return (double)R(o)->v.size(); { const std::string n = nameOf(k); if (n[0] >= '0' && n[0] <= '9') return idx(o, std::atof(n.c_str())); } if (Obj *p = R(o)->props) if (const V *v = p->find(k)) return *v; return V();
    case Kind::map: case Kind::set: return k == A_size ? V((double)static_cast<Table *>(o.c())->live) : V();
    case Kind::typed: { Typed *t = static_cast<Typed *>(o.c()); return k == A_length ? V((double)t->n) : k == A_buffer ? V(t->buf) : k == A_byteOffset ? V((double)(t->p - t->buf->p)) : k == A_byteLength ? V((double)(t->n * Typed::wide(t->t))) : V(); }
    case Kind::bytes: return k == A_byteLength ? V((double)static_cast<Bytes *>(o.c())->n) : V();
    case Kind::fn: { Obj *p = static_cast<Fn *>(o.c())->props; const V *v = p ? p->find(k) : nullptr; return v ? *v : V(); }
    case Kind::regex: return k == A_source ? V(static_cast<Regex *>(o.c())->rx->src) : k == A_lastIndex ? V(static_cast<Regex *>(o.c())->last) : V();
    default: return V();
  }
}
V setSlow(const V &o, Atom k, const V &v) {
  if (!o.isCell()) typeError(str(o) + " 에 " + nameOf(k) + " 을 적을 수 없습니다");
  if (o.is(Kind::host)) static_cast<Host *>(o.c())->set(k, v);
  else if (o.is(Kind::fn)) { Fn *f = static_cast<Fn *>(o.c()); if (!f->props) f->props = O(obj()); f->props->put(k, v); }
  else if (o.is(Kind::arr) && k == A_length) R(o)->v.resize((size_t)num(v));
  else if (o.is(Kind::arr)) { Arr *l = R(o); const std::string n = nameOf(k); if (n[0] >= '0' && n[0] <= '9') return setIdx(o, std::atof(n.c_str()), v); if (!l->props) l->props = O(obj()); l->props->put(k, v); }
  else if (o.is(Kind::regex) && k == A_lastIndex) static_cast<Regex *>(o.c())->last = num(v);
  else typeError(nameOf(k) + " 을 적을 수 없는 물건입니다");
  return v;
}
V idxSlow(const V &o, double i) {
  if (o.is(Kind::arr)) return V();
  if (o.is(Kind::typed)) { Typed *t = static_cast<Typed *>(o.c()); return i >= 0 && i < (double)t->n && i == std::floor(i) ? V(t->get((size_t)i)) : V(); }
  if (o.is(Kind::str)) { if (!(i >= 0 && i < (double)S(o)->size() && i == std::floor(i))) return V(); return strSlice(S(o), i, i + 1); }
  return at(o, V(i));
}
V setIdxSlow(const V &o, double i, const V &v) {
  if (o.is(Kind::arr) && i >= 0 && i == std::floor(i)) { auto &l = R(o)->v; const size_t k = (size_t)i; if (k >= l.size()) l.resize(k + 1), gcExtra(8); l[k] = v; return v; }
  if (o.is(Kind::typed)) { Typed *t = static_cast<Typed *>(o.c()); if (i >= 0 && i < (double)t->n) t->set((size_t)i, num(v)); return v; }
  return set(o, atomOf(V(i)), v);
}
V at(const V &o, const V &k) {
  if (k.isNum() && (o.is(Kind::arr) || o.is(Kind::typed) || o.is(Kind::str))) return idx(o, k.d());
  if (nullish(o)) typeError(str(o) + " 에서 " + str(k) + " 을 읽을 수 없습니다");
  return get(o, atomOf(k));
}
V setAt(const V &o, const V &k, const V &v) { if (k.isNum() && !o.is(Kind::obj)) return setIdx(o, k.d(), v); return set(o, atomOf(k), v); }
double len(const V &o) {
  if (o.is(Kind::arr)) return (double)R(o)->v.size();
  if (o.is(Kind::str)) return (double)S(o)->size();
  return num(get(o, A_length));
}
bool del(const V &o, Atom k) { if (o.is(Kind::obj)) O(o)->drop(k); else if (o.is(Kind::host)) static_cast<Host *>(o.c())->drop(k); return true; }
bool hasKey(const V &o, Atom k) {
  if (o.is(Kind::obj)) return O(o)->find(k);
  if (o.is(Kind::arr)) { const std::string n = nameOf(k); return n[0] >= '0' && n[0] <= '9' && std::atof(n.c_str()) < (double)R(o)->v.size(); }
  if (o.is(Kind::host)) { Host *h = static_cast<Host *>(o.c()); return h->holds(k) || !isUndef(h->get(k)); }
  return false;
}
static bool strHas(Atom k) { switch (k) { case A_slice: case A_split: case A_replace: case A_trim: case A_toString: case A_indexOf: case A_includes: case A_startsWith: case A_padStart: case A_localeCompare: case A_match: case A_toUpperCase: return true; } return false; }
static bool arrHas(Atom k) { switch (k) { case A_push: case A_map: case A_filter: case A_forEach: case A_slice: case A_join: case A_some: case A_every: case A_find: case A_includes: case A_indexOf: case A_reduce: case A_sort: case A_concat: case A_findIndex: case A_flatMap: case A_splice: case A_pop: case A_shift: return true; } return false; }
bool able(const V &o, Atom k) {
  if (nullish(o)) typeError(str(o) + " 에서 " + nameOf(k) + " 을 읽을 수 없습니다");
  if (!o.isCell()) return o.isNum() && (k == A_toFixed || k == A_toString);
  switch (o.c()->kind) {
    case Kind::obj: return !nullish(get(o, k));
    case Kind::host: return static_cast<Host *>(o.c())->can(k) || !nullish(static_cast<Host *>(o.c())->get(k));
    case Kind::str: return strHas(k);
    case Kind::arr: return arrHas(k);
    case Kind::fn: return k == A_call || k == A_apply || !nullish(get(o, k));
    default: return true;
  }
}
V inv(const V &o, Atom k, const A &a) {
  if (!o.isCell()) { if (o.isNum()) return numCall(o.d(), k, a); if (o.isBool() && k == A_toString) return V(str(o)); typeError(str(o) + " 의 " + nameOf(k) + " 을 부를 수 없습니다"); }
  Cell *c = o.c();
  switch (c->kind) {
    case Kind::obj: {
      if (const V *f = static_cast<Obj *>(c)->find(k); f && !nullish(*f)) { const V g = *f; return call(g, a); }
      if (k == A_hasOwnProperty) return hasKey(o, atomOf(a[0]));
      if (k == A_toString) return V(str(o));
      typeError(nameOf(k) + " 은 함수가 아닙니다");
    }
    case Kind::arr: return arrCall(static_cast<Arr *>(c), k, a);
    case Kind::str: return strCall(static_cast<Str *>(c), k, a);
    case Kind::fn: {
      Fn *f = static_cast<Fn *>(c);
      if (f->props) if (const V *p = f->props->find(k)) { const V g = *p; return call(g, a); }
      if (k == A_call) return f->call(a.n ? A(a.p + 1, a.n - 1) : A());
      if (k == A_apply) { const V l = listOf(a[1]); return f->call(A(R(l)->v.data(), R(l)->v.size())); }
      typeError("함수." + nameOf(k) + " 은 없습니다");
    }
    case Kind::map: case Kind::set: return tableCall(static_cast<Table *>(c), k, a);
    case Kind::promise: return promiseCall(static_cast<Promise *>(c), k, a);
    case Kind::typed: return typedCall(static_cast<Typed *>(c), k, a);
    case Kind::bytes: { Bytes *b = static_cast<Bytes *>(c); if (k == A_slice) { const size_t x = (size_t)jsMin(whole(a[0], 0), (double)b->n), y = (size_t)jsMin(whole(a[1], (double)b->n), (double)b->n); Bytes *n = cell<Bytes>(y - x); std::memcpy(n->p, b->p + x, y - x); return V(n); } break; }
    case Kind::regex: return rxCall(static_cast<Regex *>(c), k, a);
    case Kind::host: return static_cast<Host *>(c)->call(k, a);
    default: break;
  }
  typeError(nameOf(k) + " 을 부를 수 없습니다");
}
V invAt(const V &o, const V &k, const A &a) { if (k.isNum() && !o.is(Kind::obj)) return call(idx(o, k.d()), a); return inv(o, atomOf(k), a); }

// ------------------------------------------------ 차례로 꺼내기
Iter::Iter(const V &src) : list(src) { if (!(src.is(Kind::arr) || src.is(Kind::map) || src.is(Kind::set))) list = listOf(src); }
bool Iter::next() {
  if (list.is(Kind::arr)) { const auto &l = R(list)->v; if (i >= l.size()) return false; v = l[i++]; return true; }
  Table *t = static_cast<Table *>(list.c());
  while (i < t->rows.size() && t->rows[i].gone) i++;
  if (i >= t->rows.size()) return false;
  const Table::Row &r = t->rows[i++];
  v = t->kind == Kind::set ? r.k : pairOf(r, t->kind);
  return true;
}
V listOf(const V &v) {
  if (v.is(Kind::arr)) return v;
  std::vector<V> o;
  if (v.is(Kind::map) || v.is(Kind::set)) return tableCall(static_cast<Table *>(v.c()), v.is(Kind::set) ? A_values : A_entries, {});
  if (v.is(Kind::str)) { Str *s = S(v); if (s->ascii) for (char c : s->s) o.push_back(V(std::string(1, c))); else for (size_t i = 0; i < s->s.size();) { const unsigned char c = s->s[i]; const size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4; o.push_back(V(std::string_view(s->s).substr(i, n))), i += n; } return arr(std::move(o)); }
  if (v.is(Kind::typed)) { Typed *t = static_cast<Typed *>(v.c()); for (size_t i = 0; i < t->n; i++) o.push_back(t->get(i)); return arr(std::move(o)); }
  if (v.is(Kind::host) && static_cast<Host *>(v.c())->can(A_entries)) return inv(v, A_entries, {});
  typeError(str(typeOf(v)) + " 은 차례로 꺼낼 수 없습니다");
}
void List::all(const V &x) { const V l = listOf(x); v.insert(v.end(), R(l)->v.begin(), R(l)->v.end()); }
void spreadInto(const V &to, const V &from) {
  if (from.is(Kind::obj)) { if (O(to) == O(from)) return; for (const Prop &q : O(from)->p) set(to, q.k, q.v); }
  else if (from.is(Kind::arr)) for (size_t i = 0; i < R(from)->v.size(); i++) set(to, atomOf(V((double)i)), R(from)->v[i]);
  else if (from.is(Kind::host) && static_cast<Host *>(from.c())->extra) for (const Prop &q : static_cast<Host *>(from.c())->extra->p) set(to, q.k, q.v);
}

// ------------------------------------------------ JSON
static void quote(std::string &o, std::string_view s) {
  o += '"';
  for (const char c : s) {
    if (c == '"' || c == '\\') o += '\\', o += c;
    else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else if (c == '\t') o += "\\t";
    else if ((unsigned char)c < 32) { char b[8]; std::snprintf(b, 8, "\\u%04x", c); o += b; }
    else o += c;
  }
  o += '"';
}
/** 정수로 된 이름은 작은 것부터, 나머지는 적은 차례로 (자바스크립트의 순서) */
static std::vector<const Prop *> ordered(const Obj *o) {
  std::vector<const Prop *> l;
  std::vector<std::pair<double, const Prop *>> n;
  for (const Prop &q : o->p) {
    const std::string &s = S(atomName(q.k))->s;
    if (!s.empty() && s.size() < 10 && s.find_first_not_of("0123456789") == std::string::npos && (s.size() == 1 || s[0] != '0')) n.emplace_back(std::atof(s.c_str()), &q); else l.push_back(&q);
  }
  if (n.empty()) return l;
  std::sort(n.begin(), n.end());
  std::vector<const Prop *> r;
  for (const auto &q : n) r.push_back(q.second);
  r.insert(r.end(), l.begin(), l.end());
  return r;
}
static bool writeJson(std::string &o, const V &v, int ind, int deep) {
  const auto line = [&](int d) { if (ind) o += '\n', o.append((size_t)(d * ind), ' '); };
  if (v.isNum()) { o += std::isfinite(v.d()) ? numStr(v.d()) : "null"; return true; }
  if (isUndef(v) || v.is(Kind::fn)) return false;
  if (!v.isCell()) { o += str(v); return true; }
  if (deep > 60) typeError("JSON 이 너무 깊습니다");
  switch (v.c()->kind) {
    case Kind::str: quote(o, S(v)->s); return true;
    case Kind::arr: { o += '['; bool first = true; for (const V &q : R(v)->v) { if (!first) o += ','; first = false, line(deep + 1); if (!writeJson(o, q, ind, deep + 1)) o += "null"; } if (!first) line(deep); o += ']'; return true; }
    case Kind::obj: {
      o += '{';
      bool first = true;
      for (const Prop *q : ordered(O(v))) { const size_t was = o.size(); if (!first) o += ','; line(deep + 1), quote(o, S(atomName(q->k))->s), o += ind ? ": " : ":"; if (!writeJson(o, q->v, ind, deep + 1)) o.resize(was); else first = false; }
      if (!first) line(deep);
      o += '}';
      return true;
    }
    default: o += "{}"; return true;
  }
}
std::string jsonText(const V &v, int ind) { std::string o; return writeJson(o, v, ind, 0) ? o : ""; }
namespace {
struct Json {
  std::string_view s;
  size_t i = 0;
  [[noreturn]] void bad() { throw_(error(A_SyntaxError, "JSON 을 읽을 수 없습니다 (" + std::to_string(i) + ")")); }
  void ws() { while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) i++; }
  std::string text() {
    std::string o;
    for (i++; i < s.size() && s[i] != '"'; i++) {
      if (s[i] != '\\') { if ((unsigned char)s[i] < 32) bad(); o += s[i]; continue; }
      if (++i >= s.size()) bad();
      switch (s[i]) {
        case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break; case 'b': o += '\b'; break; case 'f': o += '\f'; break;
        case 'u': {
          const auto four = [&]() -> unsigned { unsigned u = 0; if (i + 4 >= s.size() || std::from_chars(s.data() + i + 1, s.data() + i + 5, u, 16).ptr != s.data() + i + 5) bad(); i += 4; return u; };
          std::u16string w(1, (char16_t)four());
          if (w[0] >= 0xD800 && w[0] < 0xDC00 && i + 2 < s.size() && s[i + 1] == '\\' && s[i + 2] == 'u') i += 2, w += (char16_t)four();
          o += narrow(w);
          break;
        }
        default: o += s[i];
      }
    }
    if (i >= s.size()) bad();
    i++;
    return o;
  }
  V value(int deep) {
    ws();
    if (i >= s.size() || deep > 200) bad();
    const char c = s[i];
    if (c == '"') return V(text());
    if (c == '{') {
      const V o = obj();
      i++, ws();
      if (i < s.size() && s[i] == '}') { i++; return o; }
      for (;;) { ws(); if (i >= s.size() || s[i] != '"') bad(); const Atom k = atomOf(std::string_view(text())); ws(); if (i >= s.size() || s[i++] != ':') bad(); O(o)->put(k, value(deep + 1)); ws(); if (i >= s.size()) bad(); if (s[i] == ',') { i++; continue; } if (s[i++] == '}') return o; bad(); }
    }
    if (c == '[') {
      std::vector<V> l;
      i++, ws();
      if (i < s.size() && s[i] == ']') { i++; return arr(); }
      for (;;) { l.push_back(value(deep + 1)); ws(); if (i >= s.size()) bad(); if (s[i] == ',') { i++; continue; } if (s[i++] == ']') return arr(std::move(l)); bad(); }
    }
    for (const auto &[w, v] : std::initializer_list<std::pair<std::string_view, V>>{{"true", V(true)}, {"false", V(false)}, {"null", V(nullptr)}}) if (s.substr(i, w.size()) == w) { i += w.size(); return v; }
    double d;
    const auto r = std::from_chars(s.data() + i, s.data() + s.size(), d);
    if (r.ec != std::errc() || !(c == '-' || (c >= '0' && c <= '9'))) bad();
    i = r.ptr - s.data();
    return d;
  }
};
} // namespace
V jsonParse(std::string_view s) { Json j{s}; const V v = j.value(0); j.ws(); if (j.i != s.size()) j.bad(); return v; }

// ------------------------------------------------ 이름으로 부르는 것들
namespace {
struct Type final : Host {
  const char *n;
  V (*st)(Atom, const A &), (*mk)(const A &), (*fn)(const A &);
  bool (*has)(Atom);
  Type(const char *n, V (*st)(Atom, const A &), V (*mk)(const A &) = nullptr, V (*fn)(const A &) = nullptr, bool (*has)(Atom) = nullptr) : n(n), st(st), mk(mk), fn(fn), has(has) {}
  const char *name() const override { return n; }
  V call(Atom k, const A &a) override { if (extra) if (const V *f = extra->find(k)) return ::call(*f, a); if (st) return st(k, a); return Host::call(k, a); }
  bool can(Atom k) override { return !k ? fn || mk : has ? has(k) : false; }
  V self(const A &a) override { return fn ? fn(a) : Host::self(a); }
  V make(const A &a) override { return mk ? mk(a) : Host::make(a); }
};
std::unordered_map<std::string, Keep> &offers() { static std::unordered_map<std::string, Keep> m; return m; }
[[noreturn]] void none(const char *o, Atom k) { typeError(std::string(o) + "." + nameOf(k) + " 은 없습니다"); }
std::vector<std::pair<V, V>> pairs(const V &o) {
  std::vector<std::pair<V, V>> l;
  if (o.is(Kind::obj)) for (const Prop *q : ordered(O(o))) l.emplace_back(atomName(q->k), q->v);
  else if (o.is(Kind::arr)) for (size_t i = 0; i < R(o)->v.size(); i++) l.emplace_back(V(numStr((double)i)), R(o)->v[i]);
  else if (nullish(o)) typeError("없는 값의 속을 볼 수 없습니다");
  return l;
}
V objectCall(Atom k, const A &a) {
  const V o = a[0];
  switch (k) {
    case A_assign: for (uint32_t i = 1; i < a.n; i++) if (!nullish(a.p[i])) spreadInto(o, a.p[i]); return o;
    case A_keys: { std::vector<V> l; for (const auto &q : pairs(o)) l.push_back(q.first); return arr(std::move(l)); }
    case A_values: { std::vector<V> l; for (const auto &q : pairs(o)) l.push_back(q.second); return arr(std::move(l)); }
    case A_entries: { std::vector<V> l; for (const auto &q : pairs(o)) l.push_back(arr({q.first, q.second})); return arr(std::move(l)); }
    case A_fromEntries: { const V r = obj(); for (Iter i(o); i.next();) setAt(r, V(str(idx(i.v, 0))), idx(i.v, 1)); return r; }
    case A_freeze: return o;
    case A_is: return o.b == a[1].b || same(o, a[1]);
  }
  none("Object", k);
}
V arrayCall(Atom k, const A &a) {
  if (k == A_isArray) return a[0].is(Kind::arr);
  if (k == A_of) return rest(a, 0);
  if (k == A_from) {
    std::vector<V> l;
    if (a[0].is(Kind::obj)) { const double n = num(get(a[0], A_length)); for (double i = 0; i < n; i++) l.push_back(get(a[0], atomOf(V(i)))); }
    else { const V s = listOf(a[0]); l = R(s)->v; }
    const V r = arr(std::move(l));
    if (!nullish(a[1])) for (size_t i = 0; i < R(r)->v.size(); i++) { const V x = R(r)->v[i]; const V y = call(a[1], {x, V((double)i)}); R(r)->v[i] = y; }
    return r;
  }
  none("Array", k);
}
V promiseMake(const A &a) {
  Promise *p = promise();
  const V keep(p), no = fn([p](const A &q) -> V { reject(p, q[0]); return V(); }), ok = fn([p](const A &q) -> V { settle(p, q[0]); return V(); });
  try { call(a[0], {ok, no}); } catch (Throw &t) { reject(p, t.v); }
  return keep;
}
V promiseStatic(Atom k, const A &a) {
  if (k == A_resolve) return resolved(a[0]);
  if (k == A_reject) { Promise *p = promise(); reject(p, a[0]); return V(p); }
  Promise *p = promise();
  const V out(p), l = arr(std::vector<V>(R(listOf(a[0]))->v)), left = arr({V((double)R(l)->v.size())});
  const size_t n = R(l)->v.size();
  const V got = arr(std::vector<V>(n));
  if (!n && k != A_race) settle(p, got);
  for (size_t i = 0; i < n; i++) {
    const V take = fn([=](const A &q) -> V { if (k == A_race) { settle(static_cast<Promise *>(out.c()), q[0]); return V(); } R(got)->v[i] = k == A_allSettled ? obj({{A_status, V("fulfilled")}, {A_value, q[0]}}) : q[0]; if ((R(left)->v[0] = num(R(left)->v[0]) - 1).d() == 0) settle(static_cast<Promise *>(out.c()), got); return V(); });
    const V fail = fn([=](const A &q) -> V { if (k == A_allSettled) { R(got)->v[i] = obj({{A_status, V("rejected")}, {A_reason, q[0]}}); if ((R(left)->v[0] = num(R(left)->v[0]) - 1).d() == 0) settle(static_cast<Promise *>(out.c()), got); } else reject(static_cast<Promise *>(out.c()), q[0]); return V(); });
    then(R(l)->v[i], take, fail);
  }
  if (k != A_all && k != A_race && k != A_allSettled) none("Promise", k);
  return out;
}
V clone(const V &v) {
  if (v.is(Kind::arr)) { const V r = arr(); for (const V &q : R(v)->v) R(r)->v.push_back(clone(q)); return r; }
  if (v.is(Kind::obj)) { const V r = obj(); for (const Prop &q : O(v)->p) O(r)->put(q.k, clone(q.v)); return r; }
  if (v.is(Kind::map) || v.is(Kind::set)) { Table *t = static_cast<Table *>(v.c()), *r = cell<Table>(t->kind); for (const auto &q : t->rows) if (!q.gone) r->put(clone(q.k), clone(q.v)); return V(r); }
  return v;
}
template <Kind K> V tableMake(const A &a) { Table *t = cell<Table>(K); const V me(t); if (!nullish(a[0])) for (Iter i(a[0]); i.next();) { if constexpr (K == Kind::set) t->put(i.v, i.v); else t->put(idx(i.v, 0), idx(i.v, 1)); } return me; }
template <Ty T> V typedMake(const A &a) { return typedOf(T, a[0], a[1], a[2]); }
double wallMs() { return (double)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }
V show(const A &a) { for (uint32_t i = 0; i < a.n; i++) std::printf(i ? " %s" : "%s", a.p[i].is(Kind::str) ? S(a.p[i])->s.c_str() : a.p[i].isCell() && !(a.p[i].is(Kind::obj) && O(a.p[i])->cls) ? jsonText(a.p[i]).c_str() : str(a.p[i]).c_str()); std::printf("\n"), std::fflush(stdout); return V(); }
} // namespace
void offer(const char *name, const V &v) { offers()[name] = v; }
V globalNamed(Atom k) { const auto it = offers().find(nameOf(k)); return it == offers().end() ? V() : it->second.get(); }
static V typeV(Type *t) { return V(static_cast<Cell *>(t)); }
template <Atom C> static V errorMake(const A &a) { return error(C, isUndef(a[0]) ? "" : str(a[0])); }
void openLib() {
  offer("undefined", V());
  offer("Object", typeV(cell<Type>("Object", objectCall)));
  offer("Array", typeV(cell<Type>("Array", arrayCall, [](const A &a) -> V { return a.n == 1 && a[0].isNum() ? arr(std::vector<V>((size_t)num(a[0]))) : rest(a, 0); }, [](const A &a) -> V { return a.n == 1 && a[0].isNum() ? arr(std::vector<V>((size_t)num(a[0]))) : rest(a, 0); })));
  offer("Promise", typeV(cell<Type>("Promise", promiseStatic, promiseMake)));
  offer("Map", typeV(cell<Type>("Map", nullptr, tableMake<Kind::map>)));
  offer("Set", typeV(cell<Type>("Set", nullptr, tableMake<Kind::set>)));
  offer("Error", typeV(cell<Type>("Error", nullptr, errorMake<A_Error>, errorMake<A_Error>)));
  offer("TypeError", typeV(cell<Type>("TypeError", nullptr, errorMake<A_TypeError>, errorMake<A_TypeError>)));
  offer("SyntaxError", typeV(cell<Type>("SyntaxError", nullptr, errorMake<A_SyntaxError>, errorMake<A_SyntaxError>)));
  offer("String", typeV(cell<Type>("String", [](Atom k, const A &a) -> V { if (k != A_fromCharCode && k != A_fromCodePoint) none("String", k); std::u16string s; for (uint32_t i = 0; i < a.n; i++) s += (char16_t)toInt(num(a.p[i])); return strv(s); }, nullptr, [](const A &a) -> V { return V(a.n ? str(a[0]) : ""); })));
  offer("Number", typeV(cell<Type>("Number", [](Atom k, const A &a) -> V {
    const V v = a[0];
    if (k == A_isFinite) return v.isNum() && std::isfinite(v.d());
    if (k == A_isInteger || k == A_isSafeInteger) return v.isNum() && std::isfinite(v.d()) && v.d() == std::trunc(v.d());
    if (k == A_isNaN) return v.isNum() && v.d() != v.d();
    if (k == A_parseInt) return js_parseInt(v, a[1]);
    if (k == A_parseFloat) return js_parseFloat(v);
    none("Number", k);
  }, nullptr, [](const A &a) -> V { return a.n ? num(a[0]) : 0; })));
  offer("Boolean", typeV(cell<Type>("Boolean", nullptr, nullptr, [](const A &a) -> V { return truthy(a[0]); })));
  offer("parseInt", fn([](const A &a) -> V { return js_parseInt(a[0], a[1]); }));
  offer("parseFloat", fn([](const A &a) -> V { return js_parseFloat(a[0]); }));
  offer("isNaN", fn([](const A &a) -> V { const double d = num(a[0]); return d != d; }));
  offer("structuredClone", fn([](const A &a) -> V { return clone(a[0]); }));
  offer("Date", typeV(cell<Type>("Date", [](Atom k, const A &a) -> V {
    if (k == A_now) return wallMs();
    if (k != A_parse) none("Date", k);
    std::tm t{};
    double s = 0;
    const std::string q = str(a[0]); // 2026-12-26T12:34:56.789Z
    if (std::sscanf(q.c_str(), "%d-%d-%dT%d:%d:%lf", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min, &s) < 3) return JS_NAN;
    t.tm_year -= 1900, t.tm_mon--, t.tm_sec = (int)s;
    return (double)_mkgmtime64(&t) * 1000 + std::floor((s - (int)s) * 1000 + 1e-6);
  })));
  offer("JSON", typeV(cell<Type>("JSON", [](Atom k, const A &a) -> V { if (k == A_parse) return jsonParse(str(a[0])); if (k == A_stringify) { const std::string s = jsonText(a[0], isUndef(a[2]) ? 0 : (int)num(a[2])); return s.empty() ? V() : V(s); } none("JSON", k); })));
  offer("Math", typeV(cell<Type>("Math", [](Atom k, const A &a) -> V {
    switch (k) { case A_max: return jsMaxOf(a); case A_min: return jsMinOf(a); case A_abs: return std::fabs(num(a[0])); case A_round: return jsRound(num(a[0])); case A_floor: return std::floor(num(a[0])); case A_random: return jsRandom(); case A_sin: return std::sin(num(a[0])); case A_cos: return std::cos(num(a[0])); }
    none("Math", k);
  }, nullptr, nullptr, [](Atom k) { return k == A_max || k == A_min || k == A_abs || k == A_round || k == A_floor || k == A_random || k == A_sin || k == A_cos; })));
  offer("Uint8Array", typeV(cell<Type>("Uint8Array", arrayCall, typedMake<Ty::u8>)));
  offer("Uint8ClampedArray", typeV(cell<Type>("Uint8ClampedArray", arrayCall, typedMake<Ty::u8c>)));
  offer("Uint16Array", typeV(cell<Type>("Uint16Array", arrayCall, typedMake<Ty::u16>)));
  offer("Uint32Array", typeV(cell<Type>("Uint32Array", arrayCall, typedMake<Ty::u32>)));
  offer("Int16Array", typeV(cell<Type>("Int16Array", arrayCall, typedMake<Ty::i16>)));
  offer("Int32Array", typeV(cell<Type>("Int32Array", arrayCall, typedMake<Ty::i32>)));
  offer("Float32Array", typeV(cell<Type>("Float32Array", arrayCall, typedMake<Ty::f32>)));
  offer("Float64Array", typeV(cell<Type>("Float64Array", arrayCall, typedMake<Ty::f64>)));
  offer("DataView", typeV(cell<Type>("DataView", nullptr, typedMake<Ty::view>)));
  offer("TextEncoder", typeV(cell<Type>("TextEncoder", nullptr, [](const A &) -> V { return obj({{A_encode, fn([](const A &a) -> V { const std::string s = str(a[0]); Bytes *b = cell<Bytes>(s.size()); std::memcpy(b->p, s.data(), s.size()); return V(static_cast<Cell *>(cell<Typed>(Ty::u8, b, b->p, b->n))); })}}); })));
  offer("TextDecoder", typeV(cell<Type>("TextDecoder", nullptr, [](const A &) -> V { return obj({{A_decode, fn([](const A &a) -> V { const V v = a[0]; if (v.is(Kind::bytes)) { Bytes *b = static_cast<Bytes *>(v.c()); return V(std::string_view((const char *)b->p, b->n)); } Typed *t = static_cast<Typed *>(v.c()); return V(std::string_view((const char *)t->p, t->n * Typed::wide(t->t))); })}}); })));
  const V con = obj();
  for (const Atom k : {A_log, A_warn, A_error, A_info, A_debug}) O(con)->put(k, fn(show));
  offer("console", con);
}
