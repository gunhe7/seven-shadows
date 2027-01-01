// 값과 물건의 바탕, 메모리 청소, 기다리기 (js.hpp)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#undef min
#undef max
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <unordered_map>
#include "js.hpp"

// ------------------------------------------------ 메모리: 같은 크기끼리 64KB 칸에 모아 둔다
namespace {
constexpr size_t BLOCK = 65536, MOST = 4096, SPACE = 16ull << 30;
struct Block {
  uint32_t size, count, first;
  uint64_t used[65536 / 32 / 64]; // 자리마다 물건이 있는지
  char *at(uint32_t i) { return reinterpret_cast<char *>(this) + first + size_t(i) * size; }
};
struct Free { Free *next; };
char *space = nullptr;
size_t blocks = 0;
Free *frees[MOST / 16 + 1];
size_t fresh = 0, total = 0, runs = 0, cells = 0; // fresh: 지난 청소 뒤에 새로 쓴 크기
double lastMs = 0, worstMs = 0;
std::vector<Global *> &globals() { static std::vector<Global *> g; return g; }
Keep *keeps = nullptr;

void grow(size_t cls) {
  if (!space) space = static_cast<char *>(VirtualAlloc(nullptr, SPACE, MEM_RESERVE, PAGE_READWRITE));
  char *m = space + blocks * BLOCK;
  if (!space || (blocks + 1) * BLOCK > SPACE || !VirtualAlloc(m, BLOCK, MEM_COMMIT, PAGE_READWRITE)) std::abort();
  blocks++;
  Block *b = reinterpret_cast<Block *>(m);
  b->size = (uint32_t)cls * 16, b->first = (uint32_t)((sizeof(Block) + 15) & ~15ull), b->count = (uint32_t)((BLOCK - b->first) / b->size);
  for (uint32_t i = b->count; i--;) { Free *f = reinterpret_cast<Free *>(b->at(i)); f->next = frees[cls], frees[cls] = f; }
}
inline Block *blockOf(const void *p) { return reinterpret_cast<Block *>(space + ((static_cast<const char *>(p) - space) & ~(BLOCK - 1))); }
/** 아무 수나 받아 정말 물건을 가리키는지 본다 (속을 가리켜도 된다) */
Cell *cellAt(uint64_t w) {
  const char *p = reinterpret_cast<const char *>((w >> 48) == 0xFFFA ? w & V::LOW : w);
  if (p < space || p >= space + blocks * BLOCK) return nullptr;
  Block *b = blockOf(p);
  const size_t off = p - reinterpret_cast<char *>(b);
  if (off < b->first) return nullptr;
  const uint32_t i = (uint32_t)((off - b->first) / b->size);
  if (i >= b->count || !(b->used[i / 64] >> (i % 64) & 1)) return nullptr;
  return reinterpret_cast<Cell *>(b->at(i));
}
} // namespace
void *gcAlloc(size_t n) {
  const size_t cls = (n + 15) / 16;
  if (n > MOST) std::abort();
  if (!frees[cls]) grow(cls);
  Free *f = frees[cls];
  frees[cls] = f->next;
  Block *b = blockOf(f);
  const uint32_t i = (uint32_t)((reinterpret_cast<char *>(f) - reinterpret_cast<char *>(b) - b->first) / b->size);
  b->used[i / 64] |= 1ull << (i % 64);
  fresh += cls * 16 + 32, cells++;
  return f;
}
void gcExtra(size_t n) { fresh += n; }
void Marker::words(const void *p, size_t n) {
  const uint64_t *w = static_cast<const uint64_t *>(p);
  for (n /= 8; n--; w++) c(cellAt(*w));
}
Global::Global() { globals().push_back(this); }
void Keep::hook() { next = keeps; if (keeps) keeps->prev = this; keeps = this; }
Keep::~Keep() { (prev ? prev->next : keeps) = next; if (next) next->prev = prev; }
void markKeeps(Marker &m) { for (Keep *k = keeps; k; k = k->next) m.v(k->v); }
std::vector<void (*)(Marker &)> gcRoots;

// ------------------------------------------------ 줄기: 기다리는 함수마다 제 쌓임판(stack)을 갖는다
struct Fiber {
  void *h = nullptr, *back = nullptr;
  char *base = nullptr, *sp = nullptr;
  AsyncJob *job = nullptr;
  Promise *mine = nullptr, *on = nullptr;
  bool busy = false;
};
namespace {
std::vector<Fiber *> fibers, idle;
Fiber *now = nullptr;
struct Task { enum K : uint8_t { Call, Wake } k; V f, arg; Promise *next; Fiber *fiber; bool bad, fin; };
std::deque<Task> tasks;
void *home() { static void *h = ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH); return h; }
void CALLBACK loop(void *p) {
  Fiber *f = static_cast<Fiber *>(p);
  f->base = static_cast<char *>(reinterpret_cast<NT_TIB *>(NtCurrentTeb())->StackBase); // 쌓임판의 꼭대기. 여기를 넘겨 읽으면 죽는다
  for (;;) {
    {
      V out;
      bool bad = false;
      try { f->job->run(f->job, out); } catch (Throw &t) { out = t.v, bad = true; }
      bad ? reject(f->mine, out) : settle(f->mine, out);
    }
    f->busy = false, f->mine = nullptr, idle.push_back(f);
    void *back = f->back;
    now = nullptr;
    SwitchToFiber(back);
  }
}
void enter(Fiber *f) {
  Fiber *was = now;
  f->back = GetCurrentFiber(), now = f;
  CONTEXT c; // 레지스터에만 있는 값도 쌓임판에서 보이게 적어 둔다 (부른 쪽도 기다리는 줄기일 수 있다)
  RtlCaptureContext(&c);
  if (was) was->sp = reinterpret_cast<char *>(&c);
  SwitchToFiber(f->h);
  now = was;
}
} // namespace
V asyncRun(AsyncJob *j) {
  home();
  Fiber *f;
  if (idle.empty()) { f = new Fiber, f->h = CreateFiberEx(32768, 1 << 20, FIBER_FLAG_FLOAT_SWITCH, loop, f), fibers.push_back(f); if (!f->h) std::abort(); }
  else f = idle.back(), idle.pop_back();
  Promise *p = promise();
  f->job = j, f->mine = p, f->busy = true;
  enter(f);
  return V(p);
}
V await_(const V &v) {
  Fiber *f = now;
  if (!f) typeError("async 밖의 await");
  Promise *p = v.is(Kind::promise) ? static_cast<Promise *>(v.c()) : static_cast<Promise *>(resolved(v).c());
  p->heard = true;
  if (p->state) tasks.push_back({Task::Wake, V(), V(), nullptr, f, false, false});
  else { Promise::Then t; t.fiber = f; p->then.push_back(t); }
  f->on = p;
  CONTEXT c;
  RtlCaptureContext(&c);
  f->sp = reinterpret_cast<char *>(&c);
  now = nullptr;
  SwitchToFiber(f->back);
  Promise *q = f->on;
  f->on = nullptr;
  if (q->state == 2) throw_(q->v);
  return q->v;
}

// ------------------------------------------------ 약속
Promise *promise() { return cell<Promise>(); }
static void react(Promise *p, const Promise::Then &t) {
  if (t.fiber) return tasks.push_back({Task::Wake, V(), V(), nullptr, t.fiber, false, false});
  tasks.push_back({Task::Call, p->state == 1 ? t.ok : t.no, p->v, t.next, nullptr, p->state == 2, t.fin});
}
static std::vector<Keep> unheard;
static void finish(Promise *p, uint8_t state, const V &v) {
  if (p->state) return;
  p->state = state, p->v = v;
  if (state == 2 && !p->heard) unheard.emplace_back(V(p));
  std::vector<Promise::Then> t;
  t.swap(p->then);
  for (const auto &q : t) react(p, q);
}
void settle(Promise *p, const V &v) {
  if (!v.is(Kind::promise)) return finish(p, 1, v);
  Promise *q = static_cast<Promise *>(v.c()); // 약속이 약속으로 끝나면 그것을 따른다
  q->heard = true;
  Promise::Then t;
  t.next = p;
  if (q->state) react(q, t); else q->then.push_back(t);
}
void reject(Promise *p, const V &v) { finish(p, 2, v); }
V resolved(const V &v) { if (v.is(Kind::promise)) return v; Promise *p = promise(); finish(p, 1, v); return V(p); }
static V chain(Promise *p, const V &ok, const V &no, bool fin) {
  Promise::Then t;
  t.ok = ok, t.no = no, t.next = promise(), t.fin = fin;
  p->heard = true;
  if (p->state) react(p, t); else p->then.push_back(t);
  return V(t.next);
}
V then(const V &p, const V &ok, const V &no) { return chain(static_cast<Promise *>(resolved(p).c()), ok, no, false); }
V promiseCall(Promise *p, Atom k, const A &a) {
  if (k == A_then) return chain(p, a[0], a[1], false);
  if (k == A_catch) return chain(p, V(), a[0], false);
  if (k == A_finally) return chain(p, a[0], a[0], true);
  typeError("Promise." + str(atomName(k)) + " 은 없습니다");
}
void (*complain)(const char *, const std::string &) = [](const char *where, const std::string &what) { std::fprintf(stderr, "[%s] %s\n", where, what.c_str()); };
static std::string whyOf(const V &v) { if (v.is(Kind::obj)) { const V m = get(v, A_message); if (!isUndef(m)) return str(get(v, A_name)) + ": " + str(m); } return str(v); }
void drain() {
  home();
  while (!tasks.empty()) {
    Task t = tasks.front();
    tasks.pop_front();
    if (t.k == Task::Wake) { enter(t.fiber); continue; }
    if (nullish(t.f)) { if (t.bad) reject(t.next, t.arg); else settle(t.next, t.arg); continue; }
    try {
      const V v = t.fin ? call(t.f, {}) : call(t.f, {t.arg});
      if (!t.fin) settle(t.next, v);
      else if (v.is(Kind::promise)) { const V keep = t.arg; const bool bad = t.bad; settle(t.next, then(v, fn([keep, bad](const A &) -> V { if (bad) throw_(keep); return keep; }))); }
      else if (t.bad) reject(t.next, t.arg); else settle(t.next, t.arg);
    } catch (Throw &x) { reject(t.next, x.v); }
  }
  for (size_t i = 0; i < unheard.size(); i++) { const V p = unheard[i]; if (!static_cast<Promise *>(p.c())->heard) complain("약속", whyOf(static_cast<Promise *>(p.c())->v)); }
  unheard.clear();
}
void guarded(const char *where, const V &f, const A &a) {
  try { call(f, a); } catch (Throw &t) { complain(where, whyOf(t.v)); }
}

// ------------------------------------------------ 청소: 게임 코드가 모두 쉬는 때에만 한다
static std::unordered_map<std::string_view, Atom> &names() { static std::unordered_map<std::string_view, Atom> m; return m; }
static std::vector<Str *> &texts() { static std::vector<Str *> t; return t; }
const char *dustA = nullptr, *dustB = nullptr;
bool dying(const Cell *c) { const char *p = reinterpret_cast<const char *>(c); return p >= dustA && p < dustB && !c->mark && !c->forever; }
/** 맨 앞의 칸 하나를 치운다 */
static void dust() {
  Block *b = reinterpret_cast<Block *>(const_cast<char *>(dustA));
  Free *&head = frees[b->size / 16];
  for (uint32_t i = (b->count + 63) / 64; i--;) for (uint64_t u = b->used[i]; u;) {
    const uint32_t bit = 63 - (uint32_t)__builtin_clzll(u), k = i * 64 + bit;
    u &= ~(1ull << bit);
    Cell *c = reinterpret_cast<Cell *>(b->at(k));
    if (c->mark || c->forever) { c->mark = false, cells++, total += b->size; continue; }
    c->~Cell(), b->used[i] &= ~(1ull << bit);
    Free *f = reinterpret_cast<Free *>(c);
    f->next = head, head = f;
  }
  dustA += BLOCK;
  if (dustA >= dustB) dustA = dustB = nullptr;
}
static double since(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }
/** 살릴 것에 모두 표시한다 */
static void markAll() {
  while (dustA) dust();
  const auto t0 = std::chrono::steady_clock::now();
  Marker m;
  for (Global *g : globals()) m.v(*g);
  markKeeps(m);
  for (const Task &t : tasks) m.v(t.f), m.v(t.arg), m.c(t.next);
  for (Fiber *f : fibers) if (f->busy) {
    m.c(f->mine), m.c(f->on);
    if (f->sp) m.words(f->sp, f->base - f->sp);
  }
  for (auto *r : gcRoots) r(m);
  while (!m.todo.empty()) { Cell *c = m.todo.back(); m.todo.pop_back(); c->trace(m); }
  cells = total = fresh = 0, runs++;
  if (blocks) dustA = space, dustB = space + blocks * BLOCK;
  lastMs = since(t0), worstMs = std::max(worstMs, lastMs);
}
void sweep() { markAll(); while (dustA) dust(); }
bool sweepIfNeeded(size_t limit) {
  if (now) return false;
  if (dustA) { for (const auto t0 = std::chrono::steady_clock::now(); dustA && since(t0) < 0.6;) dust(); return true; }
  if (fresh < limit) return false;
  markAll();
  return true;
}
GcStat gcStat() { return {cells, total + fresh, runs, lastMs, worstMs}; }

// ------------------------------------------------ 글과 이름표
static std::u16string widen(std::string_view s) {
  std::u16string o;
  o.reserve(s.size());
  for (size_t i = 0; i < s.size();) {
    const unsigned char c = s[i];
    uint32_t u = c;
    int n = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
    if (n) u = c & (0x3F >> n);
    for (i++; n-- && i < s.size(); i++) u = u << 6 | (s[i] & 0x3F);
    if (u < 0x10000) o += (char16_t)u; else u -= 0x10000, o += (char16_t)(0xD800 + (u >> 10)), o += (char16_t)(0xDC00 + (u & 0x3FF));
  }
  return o;
}
std::string narrow(std::u16string_view s) {
  std::string o;
  o.reserve(s.size() * 3);
  for (size_t i = 0; i < s.size(); i++) {
    uint32_t u = s[i];
    if (u >= 0xD800 && u < 0xDC00 && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] < 0xE000) u = 0x10000 + ((u - 0xD800) << 10) + (s[++i] - 0xDC00);
    if (u < 0x80) o += (char)u;
    else if (u < 0x800) o += (char)(0xC0 | u >> 6), o += (char)(0x80 | (u & 63));
    else if (u < 0x10000) o += (char)(0xE0 | u >> 12), o += (char)(0x80 | (u >> 6 & 63)), o += (char)(0x80 | (u & 63));
    else o += (char)(0xF0 | u >> 18), o += (char)(0x80 | (u >> 12 & 63)), o += (char)(0x80 | (u >> 6 & 63)), o += (char)(0x80 | (u & 63));
  }
  return o;
}
Str::Str(std::string q) : Cell(Kind::str), s(std::move(q)) { ascii = true; for (const char c : s) if (c & 0x80) { ascii = false; break; } if (s.size() > 22) gcExtra(s.size()); }
const std::u16string &Str::wide() { if (!w) w = std::make_unique<std::u16string>(widen(s)); return *w; }
V::V(const char *s) : V(static_cast<Cell *>(cell<Str>(std::string(s)))) {}
V::V(const std::string &s) : V(static_cast<Cell *>(cell<Str>(s))) {}
V::V(std::string_view s) : V(static_cast<Cell *>(cell<Str>(std::string(s)))) {}
V lasting(const char *s, size_t n) { Str *q = cell<Str>(std::string(s, n)); q->forever = true; return V(q); }
extern const char *const atomNames[];
static Atom addAtom(std::string_view s) {
  auto &t = texts();
  if (t.empty()) {
    t.push_back(nullptr);
    for (Atom i = 1; i < A__count; i++) { Str *q = cell<Str>(std::string(atomNames[i])); q->forever = true, q->atom = i, t.push_back(q), names().emplace(q->s, i); }
    if (const auto it = names().find(s); it != names().end()) return it->second;
  }
  Str *q = cell<Str>(std::string(s));
  q->forever = true, q->atom = (Atom)t.size(), t.push_back(q), names().emplace(q->s, q->atom);
  return q->atom;
}
Atom atomOf(std::string_view s) { const auto it = names().find(s); return it != names().end() ? it->second : addAtom(s); }
Atom atomOf(const V &k) {
  if (k.is(Kind::str)) { Str *s = S(k); return s->atom ? s->atom : (s->atom = atomOf(std::string_view(s->s))); }
  if (k.isNum()) { static std::vector<Atom> few; const double d = k.d(); const int i = d >= 0 && d < 256 ? (int)d : -1; if (i >= 0 && i == d) { if (few.empty()) for (int q = 0; q < 256; q++) few.push_back(atomOf(std::string_view(std::to_string(q)))); return few[i]; } }
  return atomOf(std::string_view(str(k)));
}
V atomName(Atom k) { if (texts().empty()) addAtom("length"); return V(texts()[k]); }
bool sameStr(const V &a, const V &b) { const Str *x = S(a), *y = S(b); return x->atom && y->atom ? x->atom == y->atom : x->s == y->s; }

// ------------------------------------------------ 값을 바꾸기
std::string numStr(double d) {
  if (d != d) return "NaN";
  if (std::isinf(d)) return d < 0 ? "-Infinity" : "Infinity";
  if (d == 0) return "0";
  char b[64];
  if (std::fabs(d) < 1e15 && d == std::trunc(d)) { const auto r = std::to_chars(b, b + 64, (long long)d); return std::string(b, r.ptr); }
  const auto r = std::to_chars(b, b + 64, d, std::chars_format::scientific); // 가장 짧은 자리로
  std::string m(b, r.ptr), o = d < 0 ? "-" : "";
  if (m[0] == '-') m.erase(0, 1);
  const size_t e = m.find('e');
  const int x = std::atoi(m.c_str() + e + 1);
  std::string g = m.substr(0, e);
  if (g.size() > 1) g.erase(1, 1);
  const int n = (int)g.size(), pt = x + 1;
  if (pt > 21 || pt < -5) { o += g[0]; if (n > 1) o += "." + g.substr(1); return o + "e" + (x < 0 ? "-" : "+") + std::to_string(std::abs(x)); }
  if (pt <= 0) return o + "0." + std::string(-pt, '0') + g;
  if (pt >= n) return o + g + std::string(pt - n, '0');
  return o + g.substr(0, pt) + "." + g.substr(pt);
}
std::string str(const V &v) {
  if (v.isNum()) return numStr(v.d());
  if (!v.isCell()) return v.b == V::UNDEF ? "undefined" : v.b == V::NUL ? "null" : v.b == V::YES ? "true" : "false";
  switch (v.c()->kind) {
    case Kind::str: return S(v)->s;
    case Kind::arr: { std::string o; const auto &l = R(v)->v; for (size_t i = 0; i < l.size(); i++) { if (i) o += ','; if (!nullish(l[i])) o += str(l[i]); } return o; }
    case Kind::obj: if (O(v)->cls) { const std::string m = str(get(v, A_message)); return str(get(v, A_name)) + (m.empty() ? "" : ": " + m); } return "[object Object]";
    case Kind::fn: return "function";
    case Kind::host: return std::string("[object ") + static_cast<Host *>(v.c())->name() + "]";
    case Kind::typed: { std::string o; Typed *t = static_cast<Typed *>(v.c()); for (size_t i = 0; i < t->n; i++) { if (i) o += ','; o += numStr(t->get(i)); } return o; }
    default: return "[object]";
  }
}
static double parseNum(std::string_view s, bool part) {
  size_t a = 0, b = s.size();
  while (a < b && (unsigned char)s[a] <= ' ') a++;
  while (b > a && (unsigned char)s[b - 1] <= ' ') b--;
  if (a == b) return part ? JS_NAN : 0;
  s = s.substr(a, b - a);
  if (!part && s.size() > 2 && s[0] == '0' && (s[1] | 32) == 'x') { unsigned long long x = 0; const auto r = std::from_chars(s.data() + 2, s.data() + s.size(), x, 16); return r.ptr == s.data() + s.size() ? (double)x : JS_NAN; }
  const bool neg = s[0] == '-';
  std::string_view q = s[0] == '-' || s[0] == '+' ? s.substr(1) : s;
  if (q.substr(0, 8) == "Infinity" && (part || q.size() == 8)) return neg ? -JS_INF : JS_INF;
  if (q.empty() || !((q[0] >= '0' && q[0] <= '9') || q[0] == '.')) return JS_NAN;
  double d = 0;
  std::string z = q[0] == '.' ? "0" + std::string(q) : std::string(q);
  const auto r = std::from_chars(z.data(), z.data() + z.size(), d);
  if (r.ec != std::errc() && r.ec != std::errc::result_out_of_range) return JS_NAN;
  const char *end = r.ptr;
  if (end < z.data() + z.size() && *end == '.' ) end++;
  if (!part && end != z.data() + z.size()) return JS_NAN;
  return neg ? -d : d;
}
double numSlow(const V &v) {
  if (v.isNum()) return v.d();
  if (!v.isCell()) return v.b == V::UNDEF ? JS_NAN : v.b == V::YES ? 1 : 0;
  if (v.is(Kind::str)) return parseNum(S(v)->s, false);
  if (v.is(Kind::arr)) return parseNum(str(v), false);
  return JS_NAN;
}
double js_parseFloat(const V &v) { return parseNum(str(v), true); }
double js_parseInt(const V &v, const V &radix) {
  const std::string s = str(v);
  size_t i = 0;
  while (i < s.size() && (unsigned char)s[i] <= ' ') i++;
  const bool neg = i < s.size() && s[i] == '-';
  if (i < s.size() && (s[i] == '-' || s[i] == '+')) i++;
  int r = isUndef(radix) ? 10 : toInt(num(radix));
  if ((isUndef(radix) || r == 16) && i + 1 < s.size() && s[i] == '0' && (s[i + 1] | 32) == 'x') r = 16, i += 2;
  double x = 0;
  const size_t from = i;
  for (; i < s.size(); i++) { const char c = s[i]; const int q = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'z' ? (c | 32) - 'a' + 10 : 99; if (q >= r) break; x = x * r + q; }
  return i == from ? JS_NAN : neg ? -x : x;
}
bool truthySlow(const V &v) { return !v.is(Kind::str) || !S(v)->s.empty(); }
V typeOf(const V &v) {
  static const V u = lasting("undefined", 9), n = lasting("number", 6), b = lasting("boolean", 7), s = lasting("string", 6), f = lasting("function", 8), o = lasting("object", 6);
  if (v.isNum()) return n;
  if (!v.isCell()) return v.b == V::UNDEF ? u : v.b == V::NUL ? o : b;
  if (v.c()->kind == Kind::host) return static_cast<Host *>(v.c())->can(0) ? f : o; // 0: 그 자체를 부를 수 있는지
  return v.c()->kind == Kind::str ? s : v.c()->kind == Kind::fn ? f : o;
}
V addSlow(const V &a, const V &b) {
  const auto texty = [](const V &v) { return v.isCell(); };
  if (!texty(a) && !texty(b)) return num(a) + num(b);
  return cat({a, b});
}
V cat(std::initializer_list<V> l) {
  std::string o;
  size_t n = 0;
  for (const V &v : l) n += v.is(Kind::str) ? S(v)->s.size() : 8;
  o.reserve(n);
  for (const V &v : l) { if (v.is(Kind::str)) o += S(v)->s; else o += str(v); }
  return V(static_cast<Cell *>(cell<Str>(std::move(o))));
}
int order(const V &a, const V &b) {
  if (a.is(Kind::str) && b.is(Kind::str)) { const int c = S(a)->s.compare(S(b)->s); return c < 0 ? -1 : c > 0; }
  const double x = num(a), y = num(b);
  return x != x || y != y ? 2 : x < y ? -1 : x > y;
}
double jsPow(double a, double b) { return b == 2 ? a * a : b != b || (std::fabs(a) == 1 && std::isinf(b)) ? JS_NAN : std::pow(a, b); }
double jsHypot(std::initializer_list<double> l) { // 크롬의 셈 그대로: 가장 큰 값으로 나누어 오차를 모아 더한다
  double m = 0;
  for (double x : l) { if (x != x) return JS_NAN; m = std::max(m, std::fabs(x)); }
  if (m == 0) return 0;
  double sum = 0, c = 0;
  for (double x : l) { const double n = std::fabs(x) / m, y = n * n - c, t = sum + y; c = (t - sum) - y; sum = t; }
  return std::sqrt(sum) * m;
}
double jsMaxOf(const A &a) { double m = -JS_INF; for (uint32_t i = 0; i < a.n; i++) m = jsMax(m, num(a.p[i])); return m; }
double jsMinOf(const A &a) { double m = JS_INF; for (uint32_t i = 0; i < a.n; i++) m = jsMin(m, num(a.p[i])); return m; }
double jsHypotOf(const A &a) { double s = 0; for (uint32_t i = 0; i < a.n; i++) s += num(a.p[i]) * num(a.p[i]); return std::sqrt(s); }
static double dice() {
  static uint64_t a = (uint64_t)std::chrono::high_resolution_clock::now().time_since_epoch().count() * 0x9E3779B97F4A7C15ull ^ (uint64_t)GetCurrentProcessId() << 32, b = a ^ 0xD1B54A32D192ED03ull;
  uint64_t x = a;
  const uint64_t y = b;
  a = y, x ^= x << 23, b = x ^ y ^ (x >> 17) ^ (y >> 26);
  return (double)((b + y) >> 11) * 0x1p-53;
}
double (*luck)() = dice;
double jsRandom() { return luck(); }
[[noreturn]] void throw_(const V &v) { throw Throw{v}; }
V error(Atom cls, const std::string &why) { const V e = obj({{A_name, atomName(cls)}, {A_message, V(why)}}); O(e)->cls = cls; return e; }
[[noreturn]] void typeError(const std::string &why) { throw_(error(A_TypeError, why)); }

// ------------------------------------------------ 물건
void Obj::index() {
  uint32_t cap = 32;
  while (cap < p.size() * 2) cap *= 2;
  table = std::make_unique<uint16_t[]>(cap), mask = cap - 1;
  for (size_t i = 0; i < p.size(); i++) { uint32_t h = p[i].k * 2654435761u >> 7; while (table[h & mask]) h++; table[h & mask] = (uint16_t)(i + 1); }
}
void Obj::put(Atom k, const V &v) {
  if (V *at = find(k)) { *at = v; return; }
  p.push_back({v, k});
  if (p.size() > 8 && p.size() < 65000) { if (!table || p.size() * 2 > mask) index(); else { uint32_t h = k * 2654435761u >> 7; while (table[h & mask]) h++; table[h & mask] = (uint16_t)p.size(); } }
}
bool Obj::drop(Atom k) {
  for (size_t i = 0; i < p.size(); i++) if (p[i].k == k) { p.erase(p.begin() + i); if (table) { table.reset(); if (p.size() > 8) index(); } return true; }
  return false;
}
static uint64_t hashOf(const V &k) { uint64_t h = k.is(Kind::str) ? std::hash<std::string_view>()(S(k)->s) : k.isNum() && k.d() == 0 ? 0 : k.b; h ^= h >> 29; return h * 0xBF58476D1CE4E5B9ull >> 16; }
static bool sameKey(const V &a, const V &b) { return same(a, b) || (a.isNum() && b.isNum() && a.d() != a.d() && b.d() != b.d()); }
int Table::find(const V &k) const {
  if (rows.size() <= 8) { for (size_t i = 0; i < rows.size(); i++) if (!rows[i].gone && sameKey(rows[i].k, k)) return (int)i; return -1; }
  for (uint64_t h = hashOf(k);; h++) { const uint32_t at = slots[h & (slots.size() - 1)]; if (!at) return -1; if (!rows[at - 1].gone && sameKey(rows[at - 1].k, k)) return (int)at - 1; }
}
void Table::rebuild() {
  size_t cap = 32;
  while (cap < rows.size() * 2 + 2) cap *= 2;
  slots.assign(cap, 0);
  for (size_t i = 0; i < rows.size(); i++) if (!rows[i].gone) { uint64_t h = hashOf(rows[i].k); while (slots[h & (cap - 1)]) h++; slots[h & (cap - 1)] = (uint32_t)i + 1; }
}
void Table::put(const V &k, const V &v) {
  const int i = find(k);
  if (i >= 0) { rows[i].v = v; return; }
  // 지운 자리가 너무 쌓이면 모은다
  if (rows.size() > 4096 && (size_t)live * 4 < rows.size()) { std::erase_if(rows, [](const Row &r) { return r.gone; }); if (rows.size() > 8) rebuild(); }
  rows.push_back({k, v}), live++, gcExtra(24);
  // 여덟 개까지는 표 없이 찾으므로, 아홉째가 들어올 때는 늘 표를 새로 짠다
  if (rows.size() > 8) { if (rows.size() == 9 || slots.size() < rows.size() * 2) rebuild(); else { uint64_t h = hashOf(k); while (slots[h & (slots.size() - 1)]) h++; slots[h & (slots.size() - 1)] = (uint32_t)rows.size(); } }
}
bool Table::drop(const V &k) {
  const int i = find(k);
  if (i < 0) return false;
  rows[i].gone = true, rows[i].k = rows[i].v = V(), live--;
  while (!rows.empty() && rows.back().gone) { rows.pop_back(); if (rows.size() >= 8) rebuild(); }
  return true;
}
Bytes::Bytes(size_t n) : Cell(Kind::bytes), p(static_cast<uint8_t *>(std::calloc(n + 8, 1))), n(n), own(true) { gcExtra(n); }
Bytes::~Bytes() { if (own) std::free(p); }
size_t Typed::wide(Ty t) { switch (t) { case Ty::u16: case Ty::i16: return 2; case Ty::u32: case Ty::i32: case Ty::f32: return 4; case Ty::f64: return 8; default: return 1; } }
double Typed::get(size_t i) const {
  const auto as = [&]<class T>(T x) { std::memcpy(&x, p + i * sizeof(T), sizeof(T)); return (double)x; };
  switch (t) { case Ty::i8: return as(int8_t()); case Ty::u16: return as(uint16_t()); case Ty::i16: return as(int16_t()); case Ty::u32: return as(uint32_t()); case Ty::i32: return as(int32_t()); case Ty::f32: return as(float()); case Ty::f64: return as(double()); default: return p[i]; }
}
void Typed::set(size_t i, double v) {
  const auto as = [&]<class T>(T x) { std::memcpy(p + i * sizeof(T), &x, sizeof(T)); };
  switch (t) { case Ty::u8c: p[i] = (uint8_t)(v != v ? 0 : std::nearbyint(std::clamp(v, 0., 255.))); break; case Ty::u16: as((uint16_t)toInt(v)); break; case Ty::i16: as((int16_t)toInt(v)); break; case Ty::u32: as((uint32_t)toInt(v)); break; case Ty::i32: as((int32_t)toInt(v)); break; case Ty::f32: as((float)v); break; case Ty::f64: as(v); break; default: p[i] = (uint8_t)toInt(v); }
}
V Host::get(Atom k) { if (extra) if (const V *v = extra->find(k)) return *v; if (k && can(k)) { Host *h = this; return fn([h, k](const A &a) -> V { return h->call(k, a); }); } return V(); }
void Host::set(Atom k, const V &v) { if (!extra) extra = O(obj()); extra->put(k, v); }
V Host::call(Atom k, const A &a) { if (extra) if (const V *f = extra->find(k)) return ::call(*f, a); typeError(std::string(name()) + "." + str(atomName(k)) + " 은 부를 수 없습니다"); }
bool Host::can(Atom) { return false; }
V Host::self(const A &) { typeError(std::string(name()) + " 은 부를 수 없습니다"); }
V Host::make(const A &) { typeError(std::string(name()) + " 은 만들 수 없습니다"); }

V obj() { return V(static_cast<Cell *>(cell<Obj>())); }
V obj(std::initializer_list<std::pair<Atom, V>> l) { Obj *o = cell<Obj>(); o->p.reserve(l.size()), gcExtra(l.size() * 16); for (const auto &[k, v] : l) o->put(k, v); return V(static_cast<Cell *>(o)); }
V arr() { return V(static_cast<Cell *>(cell<Arr>())); }
V arr(std::initializer_list<V> l) { Arr *a = cell<Arr>(); a->v = l, gcExtra(l.size() * 8); return V(static_cast<Cell *>(a)); }
V arr(std::vector<V> &&l) { Arr *a = cell<Arr>(); gcExtra(l.size() * 8), a->v = std::move(l); return V(static_cast<Cell *>(a)); }
V arrOf(List &l) { return arr(std::move(l.v)); }
V rest(const A &a, uint32_t from) { std::vector<V> v; for (uint32_t i = from; i < a.n; i++) v.push_back(a.p[i]); return arr(std::move(v)); }
V tail(const V &l, uint32_t from) { const auto &v = R(l)->v; return from < v.size() ? arr(std::vector<V>(v.begin() + from, v.end())) : arr(); }
V without(const V &o, std::initializer_list<Atom> k) { const V r = obj(); if (o.is(Kind::obj)) for (const Prop &q : O(o)->p) if (std::find(k.begin(), k.end(), q.k) == k.end()) O(r)->put(q.k, q.v); return r; }
bool instanceOf(const V &v, const V &type) {
  if (!v.isCell() || !type.is(Kind::host)) return false;
  const std::string t = static_cast<Host *>(type.c())->name();
  if (v.is(Kind::obj)) return t == "Object" || (O(v)->cls && (t == "Error" || t == str(atomName(O(v)->cls))));
  if (v.is(Kind::host)) return t == static_cast<Host *>(v.c())->name();
  return (v.is(Kind::arr) && t == "Array") || (v.is(Kind::map) && t == "Map") || (v.is(Kind::set) && t == "Set") || (v.is(Kind::promise) && t == "Promise");
}
V call(const V &f, const A &a) {
  if (f.is(Kind::fn)) return static_cast<Fn *>(f.c())->call(a);
  if (f.is(Kind::host)) return static_cast<Host *>(f.c())->self(a);
  typeError(str(typeOf(f)) + " 은 함수가 아닙니다");
}
V make(const V &type, const A &a) { if (type.is(Kind::host)) return static_cast<Host *>(type.c())->make(a); typeError("만들 수 없는 것입니다"); }
