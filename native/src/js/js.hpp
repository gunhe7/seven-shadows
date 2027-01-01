// 옮긴 게임 코드(build/gen)가 딛고 서는 바탕: 값(V), 물건들, 기다리기(await), 메모리 청소
// 옮기는 도구는 native/tools/js2cpp.mjs. 여기의 이름과 뜻은 그 도구와 짝이다.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include "atoms.gen.hpp"

constexpr double JS_PI = 3.141592653589793, JS_NAN = std::numeric_limits<double>::quiet_NaN(), JS_INF = std::numeric_limits<double>::infinity();

// ------------------------------------------------ 물건
enum class Kind : uint8_t { str, obj, arr, fn, map, set, box, promise, bytes, typed, regex, host };
struct Marker;
/** 청소부가 돌보는 모든 것. 아무도 붙잡지 않으면 저절로 사라진다 */
extern const char *dustA, *dustB; // 아직 치우지 않은 칸들. 여기에 새로 놓은 것은 표시해 두어야 함께 치워지지 않는다
struct Cell {
  const Kind kind;
  bool mark, forever = false;
  explicit Cell(Kind k) : kind(k), mark(reinterpret_cast<const char *>(this) >= dustA && reinterpret_cast<const char *>(this) < dustB) {}
  virtual ~Cell() = default;
  virtual void trace(Marker &) {}
  Cell(const Cell &) = delete;
  Cell &operator=(const Cell &) = delete;
};
void *gcAlloc(size_t n);
void gcExtra(size_t n); // 물건 밖에 따로 잡은 메모리 (큰 배열)
template <class T, class... X> T *cell(X &&...x) { return new (gcAlloc(sizeof(T))) T(std::forward<X>(x)...); }

// ------------------------------------------------ 값 하나 (8바이트)
struct V {
  uint64_t b;
  static constexpr uint64_t TAG = 0xFFFAull << 48, UNDEF = 0xFFF9ull << 48, NUL = UNDEF | 1, NO = UNDEF | 2, YES = UNDEF | 3, LOW = (1ull << 48) - 1;
  constexpr V() : b(UNDEF) {}
  V(double d) { std::memcpy(&b, &d, 8); }
  V(int d) : V(double(d)) {}
  V(unsigned d) : V(double(d)) {}
  V(long long d) : V(double(d)) {}
  V(unsigned long long d) : V(double(d)) {}
  template <class T, std::enable_if_t<std::is_same_v<T, bool>, int> = 0> constexpr V(T y) : b(y ? YES : NO) {} // 다른 것(포인터)이 몰래 참거짓이 되지 않게
  constexpr V(std::nullptr_t) : b(NUL) {}
  V(Cell *c) : b(c ? TAG | reinterpret_cast<uint64_t>(c) : NUL) {}
  V(const char *s);
  V(const std::string &s);
  V(std::string_view s);
  bool isNum() const { return b < UNDEF; }
  bool isCell() const { return (b >> 48) == 0xFFFA; }
  bool isBool() const { return b == YES || b == NO; }
  double d() const { double x; std::memcpy(&x, &b, 8); return x; }
  Cell *c() const { return reinterpret_cast<Cell *>(b & LOW); }
  bool is(Kind k) const { return isCell() && c()->kind == k; }
};
static_assert(sizeof(V) == 8);
struct Marker {
  std::vector<Cell *> todo;
  void c(Cell *q) { if (q && !q->mark) q->mark = true, todo.push_back(q); }
  void v(const V &x) { if (x.isCell()) c(x.c()); }
  void words(const void *p, size_t n); // 무엇이 들었는지 모르는 곳: 물건처럼 보이는 것은 모두 살린다
};
/** 함수 밖에 두는 값. 청소부가 늘 살려 둔다 */
struct Global : V {
  Global();
  Global(const V &v) : Global() { b = v.b; }
  Global &operator=(const V &v) { b = v.b; return *this; }
  Global &operator=(const Global &v) { b = v.b; return *this; }
};
/** C++ 쪽의 물건이 값을 붙잡을 때 */
class Keep {
  V v;
  Keep *prev = nullptr, *next = nullptr;
  void hook();
  friend void markKeeps(Marker &);
public:
  Keep() { hook(); }
  Keep(const V &x) : v(x) { hook(); }
  Keep(const Keep &o) : v(o.v) { hook(); }
  Keep &operator=(const Keep &o) { v = o.v; return *this; }
  Keep &operator=(const V &x) { v = x; return *this; }
  ~Keep();
  operator const V &() const { return v; }
  const V &get() const { return v; }
};

/** 함수에 넘긴 것들 */
struct List;
struct A {
  const V *p = nullptr;
  uint32_t n = 0;
  A() = default;
  A(std::initializer_list<V> l) : p(l.begin()), n((uint32_t)l.size()) {}
  A(const V *p, size_t n) : p(p), n((uint32_t)n) {}
  A(const List &l);
  V operator[](uint32_t i) const { return i < n ? p[i] : V(); }
};
/** 펼침(...)이 든 목록을 모으는 곳 */
struct List {
  std::vector<V> v;
  void one(const V &x) { v.push_back(x); }
  void all(const V &x);
};
inline A::A(const List &l) : p(l.v.data()), n((uint32_t)l.v.size()) {}
struct Throw { V v; };
[[noreturn]] void throw_(const V &v);
[[noreturn]] void typeError(const std::string &why);

// ------------------------------------------------ 갖가지 물건
struct Str final : Cell {
  std::string s; // UTF-8
  Atom atom = 0;
  bool ascii;
  std::unique_ptr<std::u16string> w;
  explicit Str(std::string q);
  const std::u16string &wide();
  size_t size() { return ascii ? s.size() : wide().size(); }
};
struct Prop { V v; Atom k; };
struct Obj final : Cell {
  std::vector<Prop> p;
  std::unique_ptr<uint16_t[]> table; // 여덟이 넘으면 찾기 쉽게 표를 둔다 (번호 + 1)
  uint32_t mask = 0;
  Atom cls = 0; // 오류의 갈래 (Error, SyntaxError ...)
  Obj() : Cell(Kind::obj) {}
  void trace(Marker &m) override { for (const Prop &q : p) m.v(q.v); }
  V *find(Atom k) {
    if (!table) { for (Prop &q : p) if (q.k == k) return &q.v; return nullptr; }
    for (uint32_t i = k * 2654435761u >> 7;; i++) { const uint16_t at = table[i & mask]; if (!at) return nullptr; if (p[at - 1].k == k) return &p[at - 1].v; }
  }
  void put(Atom k, const V &v);
  bool drop(Atom k);
  void index();
};
struct Arr final : Cell {
  std::vector<V> v;
  Obj *props = nullptr; // 목록에 이름을 붙여 둔 것
  Arr() : Cell(Kind::arr) {}
  void trace(Marker &m) override { for (const V &q : v) m.v(q); m.c(props); }
};
struct Fn : Cell {
  Obj *props = nullptr;
  Fn() : Cell(Kind::fn) {}
  virtual V call(const A &a) = 0;
  void trace(Marker &m) override { m.c(props); }
};
template <class F> struct FnOf final : Fn {
  F f;
  explicit FnOf(F &&q) : f(std::move(q)) {}
  V call(const A &a) override { return f(a); }
  void trace(Marker &m) override { m.c(props); if constexpr (sizeof(F) >= 8) m.words(&f, sizeof(F)); }
};
struct BoxCell final : Cell { V v; BoxCell() : Cell(Kind::box) {} void trace(Marker &m) override { m.v(v); } };
/** 여러 함수가 함께 보고 바꾸는 지역 변수 */
struct Box { BoxCell *c; V &operator*() const { return c->v; } };
inline Box box() { return {cell<BoxCell>()}; }
inline Box box(const V &v) { BoxCell *c = cell<BoxCell>(); c->v = v; return {c}; }
struct Table final : Cell { // Map 과 Set. 지운 자리는 비워 두었다가 나중에 모은다
  struct Row { V k, v; bool gone = false; };
  std::vector<Row> rows;
  std::vector<uint32_t> slots;
  uint32_t live = 0;
  explicit Table(Kind k) : Cell(k) {}
  void trace(Marker &m) override { for (const Row &r : rows) if (!r.gone) m.v(r.k), m.v(r.v); }
  int find(const V &k) const;
  void put(const V &k, const V &v);
  bool drop(const V &k);
  void clear() { rows.clear(), slots.clear(), live = 0; }
  void rebuild();
};
struct Bytes final : Cell { // ArrayBuffer
  uint8_t *p;
  size_t n;
  bool own;
  explicit Bytes(size_t n);
  Bytes(uint8_t *p, size_t n) : Cell(Kind::bytes), p(p), n(n), own(false) {}
  ~Bytes() override;
};
enum class Ty : uint8_t { u8, u8c, i8, u16, i16, u32, i32, f32, f64, view };
struct Typed final : Cell {
  Bytes *buf;
  uint8_t *p;
  size_t n;
  Ty t;
  Typed(Ty t, Bytes *b, uint8_t *p, size_t n) : Cell(Kind::typed), buf(b), p(p), n(n), t(t) {}
  void trace(Marker &m) override { m.c(buf); }
  static size_t wide(Ty t);
  double get(size_t i) const;
  void set(size_t i, double v);
};
struct Fiber;
struct Promise final : Cell {
  struct Then { V ok, no; Promise *next = nullptr; Fiber *fiber = nullptr; bool fin = false; };
  uint8_t state = 0; // 0 기다림 1 됨 2 안 됨
  bool heard = false;
  V v;
  std::vector<Then> then;
  Promise() : Cell(Kind::promise) {}
  void trace(Marker &m) override { m.v(v); for (const Then &t : then) m.v(t.ok), m.v(t.no), m.c(t.next); }
};
/** 바깥 세상의 물건: 문서의 요소, 소리, 그림판 ... */
struct Host : Cell {
  Obj *extra = nullptr; // 게임이 마음대로 붙인 값
  Host() : Cell(Kind::host) {}
  void trace(Marker &m) override { m.c(extra); }
  virtual const char *name() const { return "Object"; }
  virtual V get(Atom k);
  virtual void set(Atom k, const V &v);
  virtual V call(Atom k, const A &a);
  virtual bool can(Atom k); // 그런 함수가 있는지
  virtual bool drop(Atom k) { return extra && extra->drop(k); } // delete
  virtual bool holds(Atom k) { return can(k) || (extra && extra->find(k)); } // k in o
  virtual V self(const A &a); // 물건을 함수처럼 부를 때
  virtual V make(const A &a); // new
};

// ------------------------------------------------ 값 다루기
inline bool isUndef(const V &v) { return v.b == V::UNDEF; }
inline bool isNull(const V &v) { return v.b == V::NUL; }
inline bool nullish(const V &v) { return v.b == V::UNDEF || v.b == V::NUL; }
double numSlow(const V &v);
inline double num(const V &v) { return v.isNum() ? v.d() : numSlow(v); }
inline bool yes(double d) { return d != 0 && d == d; }
bool truthySlow(const V &v);
inline bool truthy(const V &v) { return v.isNum() ? yes(v.d()) : v.b == V::YES ? true : v.isCell() ? truthySlow(v) : false; }
bool sameStr(const V &a, const V &b);
inline bool same(const V &a, const V &b) {
  if (a.isNum() && b.isNum()) return a.d() == b.d();
  if (a.b == b.b) return true;
  return a.isCell() && b.isCell() && a.c()->kind == Kind::str && b.c()->kind == Kind::str && sameStr(a, b);
}
std::string str(const V &v); // String(v)
std::string numStr(double d);
V typeOf(const V &v);
V addSlow(const V &a, const V &b);
inline V add(const V &a, const V &b) { return a.isNum() && b.isNum() ? V(a.d() + b.d()) : addSlow(a, b); }
int order(const V &a, const V &b); // -1 0 1, 견줄 수 없으면 2
inline bool lt(const V &a, const V &b) { return a.isNum() && b.isNum() ? a.d() < b.d() : order(a, b) == -1; }
inline bool gt(const V &a, const V &b) { return a.isNum() && b.isNum() ? a.d() > b.d() : order(a, b) == 1; }
inline bool le(const V &a, const V &b) { if (a.isNum() && b.isNum()) return a.d() <= b.d(); const int o = order(a, b); return o == -1 || o == 0; }
inline bool ge(const V &a, const V &b) { if (a.isNum() && b.isNum()) return a.d() >= b.d(); const int o = order(a, b); return o == 1 || o == 0; }
V cat(std::initializer_list<V> l);
inline int toInt(double d) { if (d >= -2147483648.0 && d <= 2147483647.0) return (int)d; if (!std::isfinite(d)) return 0; const double m = std::fmod(std::trunc(d), 4294967296.0); return (int)(unsigned)(long long)(m < 0 ? m + 4294967296.0 : m); }
inline double jsMod(double a, double b) { return std::fmod(a, b); }
double jsPow(double a, double b);
inline double jsRound(double x) { const double f = std::floor(x); return x - f >= 0.5 ? f + 1 : f; }
inline double jsSign(double x) { return x > 0 ? 1 : x < 0 ? -1 : x; }
inline double jsMax(double a, double b) { return a != a || b != b ? JS_NAN : a > b ? a : b; }
inline double jsMin(double a, double b) { return a != a || b != b ? JS_NAN : a < b ? a : b; }
double jsHypot(std::initializer_list<double> l);
double jsMaxOf(const A &a), jsMinOf(const A &a), jsHypotOf(const A &a);
double jsRandom();
extern double (*luck)(); // 시험할 때 주사위를 바꿔 끼운다
double js_parseInt(const V &v, const V &radix = V()), js_parseFloat(const V &v);

// ------------------------------------------------ 물건 다루기
V getSlow(const V &o, Atom k);
inline V get(const V &o, Atom k) { if (o.is(Kind::obj)) { const V *q = static_cast<Obj *>(o.c())->find(k); return q ? *q : V(); } return getSlow(o, k); }
V setSlow(const V &o, Atom k, const V &v);
inline V set(const V &o, Atom k, const V &v) { if (o.is(Kind::obj)) { Obj *q = static_cast<Obj *>(o.c()); if (V *at = q->find(k)) *at = v; else q->put(k, v); return v; } return setSlow(o, k, v); }
V idxSlow(const V &o, double i);
inline V idx(const V &o, double i) {
  if (const size_t k = (size_t)i; i >= 0 && (double)k == i && o.isCell()) {
    if (o.c()->kind == Kind::arr) { const auto &v = static_cast<Arr *>(o.c())->v; if (k < v.size()) return v[k]; }
    else if (o.c()->kind == Kind::typed) if (const Typed *t = static_cast<Typed *>(o.c()); k < t->n) switch (t->t) {
      case Ty::u8: case Ty::u8c: return V((double)t->p[k]);
      case Ty::f32: { float x; std::memcpy(&x, t->p + k * 4, 4); return V((double)x); }
      default: return V(t->get(k));
    }
  }
  return idxSlow(o, i);
}
V setIdxSlow(const V &o, double i, const V &v);
inline V setIdx(const V &o, double i, const V &v) {
  if (const size_t k = (size_t)i; i >= 0 && (double)k == i && o.isCell()) {
    if (o.c()->kind == Kind::arr) { auto &l = static_cast<Arr *>(o.c())->v; if (k < l.size()) return l[k] = v; }
    else if (o.c()->kind == Kind::typed && v.isNum()) if (Typed *t = static_cast<Typed *>(o.c()); k < t->n) {
      const double d = v.d();
      if (t->t == Ty::f32) { const float x = (float)d; std::memcpy(t->p + k * 4, &x, 4); }
      else if (t->t == Ty::u8 && d > -2e9 && d < 2e9) t->p[k] = (uint8_t)(int32_t)d;
      else t->set(k, d);
      return v;
    }
  }
  return setIdxSlow(o, i, v);
}
V at(const V &o, const V &k);
V setAt(const V &o, const V &k, const V &v);
double len(const V &o);
Atom atomOf(const V &k);
Atom atomOf(std::string_view s);
V atomName(Atom k);
bool del(const V &o, Atom k);
bool hasKey(const V &o, Atom k);
bool instanceOf(const V &v, const V &type);
V call(const V &f, const A &a);
V inv(const V &o, Atom k, const A &a);
V invAt(const V &o, const V &k, const A &a);
bool able(const V &o, Atom k); // o.k?.() 를 불러도 되는지
V make(const V &type, const A &a);
V obj();
V obj(std::initializer_list<std::pair<Atom, V>> l);
V arr();
V arr(std::initializer_list<V> l);
V arr(std::vector<V> &&l);
V arrOf(List &l);
V rest(const A &a, uint32_t from);
V tail(const V &list, uint32_t from);
V without(const V &o, std::initializer_list<Atom> k);
V listOf(const V &v); // 배열로 (배열이면 그대로)
void spreadInto(const V &to, const V &from);
inline void need(const V &v) { if (nullish(v)) typeError("없는 값을 풀 수 없습니다"); }
V regex(const char *src, const char *flags);
V lasting(const char *s, size_t n); // 끝까지 남는 글
template <class F> V fn(F f) { return V(static_cast<Cell *>(cell<FnOf<F>>(std::move(f)))); }
inline V fn(V (*f)(const A &)) { return V(static_cast<Cell *>(cell<FnOf<V (*)(const A &)>>(std::move(f)))); }
V error(Atom cls, const std::string &why);

/** for (const x of ...) */
struct Iter {
  V v, list;
  size_t i = 0;
  explicit Iter(const V &src);
  bool next();
};
/** finally 가 붙은 try 의 끝: 그냥 끝났는지, 값을 돌려주는지, 오류가 났는지 */
struct Done {
  bool out = false, bad = false;
  V v;
  Done() = default;
  Done(const V &v) : out(true), v(v) {}
  void again() const { if (bad) throw_(v); }
};
template <class F> Done tried(F f) { Done d; try { d = f(); } catch (Throw &t) { d.v = t.v, d.bad = true; } return d; }

// ------------------------------------------------ 기다리기
V await_(const V &v);
Promise *promise();
void settle(Promise *p, const V &v), reject(Promise *p, const V &v);
V resolved(const V &v);
V then(const V &p, const V &ok, const V &no = V());
struct AsyncJob { void (*run)(AsyncJob *, V &out); };
V asyncRun(AsyncJob *j);
/** async 함수: 제 줄기(fiber)에서 첫 기다림까지 달리고, 약속(Promise)을 돌려준다 */
template <class F> V async_(const A &a, F f) {
  struct Job : AsyncJob { F *f; const A *a; } j;
  j.f = &f, j.a = &a;
  j.run = [](AsyncJob *q, V &out) {
    F g = std::move(*static_cast<Job *>(q)->f); // 부른 쪽이 먼저 떠나므로 제 줄기로 옮겨 둔다
    const A &from = *static_cast<Job *>(q)->a;
    V few[6];
    V more;
    A mine;
    if (from.n <= 6) { for (uint32_t i = 0; i < from.n; i++) few[i] = from.p[i]; mine = A(few, from.n); }
    else more = rest(from, 0), mine = A(static_cast<Arr *>(more.c())->v.data(), from.n);
    out = g(mine);
  };
  return asyncRun(&j);
}

// ------------------------------------------------ 바깥과 잇는 곳
V globalNamed(Atom k);                      // 게임이 쓰는 바깥 이름 (document, fetch ...). host.cpp 나 시험이 채운다
void openLib();                             // 기본 것들 (Object, Map, JSON ...) 을 편다
void offer(const char *name, const V &v);   // globalNamed 가 돌려줄 것을 둔다
void openGlobals();                         // 만들어진 파일: 바깥 이름들을 잇는다
void startGame();                           // 만들어진 파일: 모듈을 차례로 켠다
void drain();                               // 밀린 약속들을 모두 치른다
void guarded(const char *where, const V &f, const A &a = {}); // 불러 보고, 오류는 적어만 둔다
extern void (*complain)(const char *where, const std::string &what);
/** 게임 코드가 쉬고 있을 때만 부른다. 살릴 것을 한 번에 가리고, 버리는 일은 부를 때마다 조금씩 나누어 한다 */
bool sweepIfNeeded(size_t limit = 48u << 20);
void sweep(); // 끝까지 한 번에
bool dying(const Cell *c); // 버리기로 했지만 아직 치우지 않은 것인지
struct GcStat { size_t cells, bytes, runs; double lastMs, worstMs; }; // ms 는 한 번에 멈춘 시간
GcStat gcStat();
extern std::vector<void (*)(Marker &)> gcRoots; // 더 살필 곳
V jsonParse(std::string_view s);
std::string jsonText(const V &v, int indent = 0);
inline Str *S(const V &v) { return static_cast<Str *>(v.c()); }
inline Arr *R(const V &v) { return static_cast<Arr *>(v.c()); }
inline Obj *O(const V &v) { return static_cast<Obj *>(v.c()); }
template <class T> T *hostOf(const V &v) { return v.is(Kind::host) ? dynamic_cast<T *>(static_cast<Host *>(v.c())) : nullptr; }
