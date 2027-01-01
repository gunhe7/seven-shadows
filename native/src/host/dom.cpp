// 문서: document, window, 요소, 사건, 타이머, 살피는 이들
#include "host.hpp"
#include "../ui/draw.hpp"
#include "../ui/input.hpp"
#include "../ui/select.hpp"
#include <chrono>
#include <mutex>

using Ui::El;
using Ui::ElP;
double (*nowMs)() = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
namespace Web {
// ------------------------------------------------ 드나들기
static int depth = 0; // 게임 코드 안에 들어와 있는 깊이
void (*wake)() = nullptr;
bool idle() { return depth == 0; }
static void records();
void (*rested)() = nullptr;
void flush() { if (depth) return; depth++, drain(), records(), drain(), depth--; if (rested) rested(); }
void run(const char *where, const V &f, const A &a) {
  depth++, guarded(where, f, a), depth--;
  flush();
}
static std::mutex gate;
static vector<std::function<void()>> mail;
void post(std::function<void()> f) { { std::lock_guard<std::mutex> l(gate); mail.push_back(std::move(f)); } if (wake) wake(); }
static void letters() {
  for (int i = 0; i < 50; i++) { // 하나가 끝나며 다음 것을 맡기기도 한다
    vector<std::function<void()>> v;
    { std::lock_guard<std::mutex> l(gate); v.swap(mail); }
    if (v.empty()) return;
    for (const auto &f : v) { try { f(); } catch (const std::exception &e) { slip(e.what()); } flush(); }
  }
}
static void plain(const char *what) { fprintf(stderr, "%s\n", what); }
void (*slip)(const char *) = plain;
void maker(const char *name, std::function<V(const A &)> mk, std::function<V(const A &)> fn, std::function<V(Atom, const A &)> st) { offer(name, V(static_cast<Cell *>(cell<Maker>(name, std::move(mk), std::move(fn), std::move(st))))); }
V bytesOf(const void *p, size_t n) { Bytes *b = cell<Bytes>(n); if (n && p) memcpy(b->p, p, n); return V(static_cast<Cell *>(b)); }
bool spanOf(const V &v, const uint8_t *&p, size_t &n) {
  if (v.is(Kind::bytes)) { const Bytes *b = static_cast<Bytes *>(v.c()); p = b->p, n = b->n; return true; }
  if (v.is(Kind::typed)) { const Typed *t = static_cast<Typed *>(v.c()); p = t->p, n = t->n * Typed::wide(t->t); return true; }
  return false;
}
Promise *promised(V &out) { Promise *p = promise(); out = V(static_cast<Cell *>(p)); return p; }

static int earId = 1;
void Ears::add(const A &a) {
  if (nullish(a[1])) return;
  const string t = str(a[0]);
  bool first = false, once = false;
  if (a[2].isBool()) first = truthy(a[2]); else if (!nullish(a[2])) first = truthy(get(a[2], A_capture)), once = truthy(get(a[2], A_once));
  for (const Ear &e : v) if (e.type == t && e.first == first && same(e.f, a[1])) return;
  v.push_back({t, a[1], first, once, earId++});
}
void Ears::drop(const A &a) {
  const string t = str(a[0]);
  const bool first = a[2].isBool() ? truthy(a[2]) : !nullish(a[2]) && truthy(get(a[2], A_capture));
  std::erase_if(v, [&](const Ear &e) { return e.type == t && e.first == first && same(e.f, a[1]); });
}
void Ears::tell(const string &type, const V &ev, int phase, const bool *halt) {
  if (v.empty()) return;
  vector<std::pair<int, V>> list;
  for (const Ear &e : v) if (e.type == type && (!phase || e.first == (phase == 1))) list.emplace_back(e.id, e.f);
  for (const auto &[id, f] : list) {
    const auto at = std::find_if(v.begin(), v.end(), [&](const Ear &e) { return e.id == id; });
    if (at == v.end()) continue; // 앞의 것이 지웠다
    if (at->once) v.erase(at);
    run(type.c_str(), f, {ev});
    if (halt && *halt) return;
  }
}

// ------------------------------------------------ 요소의 짝
static Node *nodeOf(El *e) { return (Node *)e->js; }
V wrap(El *e) { if (!e) return nullptr; if (e->js && dying(nodeOf(e))) nodeOf(e)->leave(); if (!e->js) e->js = cell<Node>(e->shared_from_this()); return V(static_cast<Cell *>(nodeOf(e))); }
V wrap(const ElP &e) { return wrap(e.get()); }
El *elOf(const V &v) { Node *n = hostOf<Node>(v); return n ? n->e.get() : nullptr; }
Node::~Node() { leave(); }
void Node::leave() { if (e->js != this) return; e->js = nullptr; if (Board *b = (Board *)e->canvas) b->of = nullptr; e->canvas = nullptr, e->hold = nullptr, e->glass = 0; }
static std::unordered_set<El *> walked;
static void markTree(Marker &m, El &e) { if (e.js) m.c(nodeOf(&e)); for (const ElP &k : e.kids) markTree(m, *k); }
void Node::trace(Marker &m) {
  Host::trace(m), ears.trace(m), m.v(style), m.v(data), m.v(cls), m.v(ctx), m.v(load), m.v(fail), m.v(click);
  El *top = e.get();
  while (top->parent) top = top->parent;
  if (top != Ui::doc.html.get() && (top != e.get() || !top->kids.empty()) && walked.insert(top).second) markTree(m, *top); // 떨어져 있는 나무는 하나라도 잡혀 있으면 통째로 산다
}

string kebab(const string &s) { string o; for (const char c : s) if (c >= 'A' && c <= 'Z') o += '-', o += (char)(c + 32); else o += c; return o; }
static string nameOf(Atom k) { return str(atomName(k)); }
static string worded(const V &v) { return v.isNum() ? numStr(v.d()) : str(v); }

// ------------------------------------------------ 바뀐 것을 살피는 이들 (MutationObserver)
namespace {
struct Mutant final : Host {
  V f;
  struct Look { std::weak_ptr<El> at; bool sub, kids, attrs; vector<string> only; };
  vector<Look> looks;
  vector<V> notes;
  void trace(Marker &m) override { Host::trace(m), m.v(f); for (const V &v : notes) m.v(v); }
  bool can(Atom k) override { return k == A_observe || k == A_disconnect; }
  V call(Atom k, const A &a) override;
};
vector<Mutant *> mutants;
V Mutant::call(Atom k, const A &a) {
  if (k == A_disconnect) { looks.clear(), notes.clear(), std::erase(mutants, this); return V(); }
  El *e = elOf(a[0]);
  if (!e) return V();
  Look l{e->weak_from_this(), truthy(::get(a[1], A_subtree)), truthy(::get(a[1], A_childList)), truthy(::get(a[1], A_attributes)), {}};
  if (const V only = ::get(a[1], A_attributeFilter); only.is(Kind::arr)) for (const V &v : R(only)->v) l.only.push_back(str(v));
  looks.push_back(l);
  if (std::find(mutants.begin(), mutants.end(), this) == mutants.end()) mutants.push_back(this);
  return V();
}
void changed(El &at, const char *attr, const vector<V> &in = {}, const vector<V> &out = {}) {
  for (Mutant *q : mutants) for (const auto &l : q->looks) {
    const ElP top = l.at.lock();
    if (!top || (attr ? !l.attrs : !l.kids) || (l.sub ? !at.inside(top.get()) : top.get() != &at)) continue;
    if (attr && !l.only.empty() && std::find(l.only.begin(), l.only.end(), attr) == l.only.end()) continue;
    q->notes.push_back(obj({{A_type, V(attr ? "attributes" : "childList")}, {A_target, wrap(&at)}, {A_addedNodes, arr(vector<V>(in))}, {A_removedNodes, arr(vector<V>(out))}}));
    break;
  }
}
} // namespace
static void records() {
  for (size_t i = 0; i < mutants.size(); i++) if (Mutant *q = mutants[i]; !q->notes.empty()) { const V list = arr(std::move(q->notes)); q->notes.clear(); guarded("MutationObserver", q->f, {list}); }
}

// ------------------------------------------------ 크기를 살피는 이들 (ResizeObserver)
namespace {
struct Sizer final : Host {
  V f;
  struct Look { std::weak_ptr<El> at; double w = -1, h = -1; };
  vector<Look> looks;
  void trace(Marker &m) override { Host::trace(m), m.v(f); }
  bool can(Atom k) override { return k == A_observe || k == A_disconnect || k == A_unobserve; }
  V call(Atom k, const A &a) override;
};
vector<Sizer *> sizers;
V Sizer::call(Atom k, const A &a) {
  if (k == A_disconnect) { looks.clear(), std::erase(sizers, this); return V(); }
  El *e = elOf(a[0]);
  if (!e) return V();
  std::erase_if(looks, [&](const Look &l) { const ElP q = l.at.lock(); return !q || q.get() == e; });
  if (k == A_unobserve) return V();
  looks.push_back({e->weak_from_this()});
  if (std::find(sizers.begin(), sizers.end(), this) == sizers.end()) sizers.push_back(this);
  return V();
}
} // namespace
void observe() {
  for (int n = 0; n < 4; n++) {
    Ui::settle();
    bool any = false;
    const auto list = sizers;
    for (Sizer *s : list) {
      vector<V> who;
      for (auto &l : s->looks) if (const ElP e = l.at.lock()) {
        const double w = e->shown ? e->w - e->pad[1] - e->pad[3] - e->bor[1] - e->bor[3] : 0, h = e->shown ? e->h - e->pad[0] - e->pad[2] - e->bor[0] - e->bor[2] : 0;
        if (std::fabs(w - l.w) < 0.01 && std::fabs(h - l.h) < 0.01) continue;
        l.w = w, l.h = h, who.push_back(obj({{A_target, wrap(e)}, {A_contentRect, obj({{A_width, V(w)}, {A_height, V(h)}})}}));
      }
      if (!who.empty() && std::find(sizers.begin(), sizers.end(), s) != sizers.end()) any = true, run("ResizeObserver", s->f, {arr(std::move(who))});
    }
    if (!any) return;
  }
}

// ------------------------------------------------ 사건
namespace {
struct Ev final : Host {
  Ui::Event s;
  V target, at, other, drag;
  void trace(Marker &m) override { Host::trace(m), m.v(target), m.v(at), m.v(other), m.v(drag); }
  const char *name() const override { return "Event"; }
  bool can(Atom k) override { return k == A_preventDefault || k == A_stopPropagation || k == A_stopImmediatePropagation; }
  V call(Atom k, const A &a) override {
    if (k == A_preventDefault) return s.prevented = true, V();
    if (k == A_stopPropagation) return s.stopped = true, V();
    if (k == A_stopImmediatePropagation) return s.stopped = s.halted = true, V();
    return Host::call(k, a);
  }
  V get(Atom k) override {
    switch (k) {
      case A_type: return V(s.type);
      case A_target: return target;
      case A_currentTarget: return at;
      case A_relatedTarget: return other;
      case A_clientX: case A_x: case A_pageX: return s.x;
      case A_clientY: case A_y: case A_pageY: return s.y;
      case A_movementX: return s.dx;
      case A_movementY: return s.dy;
      case A_deltaY: return s.wheel;
      case A_deltaX: case A_deltaMode: return 0;
      case A_button: return s.button;
      case A_buttons: return s.buttons;
      case A_detail: return s.clicks;
      case A_pointerId: return 1;
      case A_pointerType: return V("mouse");
      case A_isPrimary: return true;
      case A_key: return V(s.key);
      case A_code: return V(s.code);
      case A_shiftKey: return s.shift;
      case A_ctrlKey: return s.ctrl;
      case A_altKey: return s.alt;
      case A_metaKey: return s.meta;
      case A_repeat: return s.repeat;
      case A_isComposing: return s.making;
      case A_defaultPrevented: return s.prevented;
      case A_cancelable: return true;
      case A_animationName: return V(s.name);
      case A_dataTransfer: return drag;
      case A_touches: case A_changedTouches: return arr();
      default: return Host::get(k);
    }
  }
};
struct Word final : Host { // 글 요소가 아닌 것들: document 와 window 의 귀
  Ears ears;
  void trace(Marker &m) override { Host::trace(m), ears.trace(m); }
};
Word *docEars, *winEars;
Obj *dragBox = nullptr; // 끄는 동안 함께 가는 것 (dataTransfer)
void heard(El *at, int where, Ui::Event &ev, bool capture) {
  Ears *ears = where == 1 ? &docEars->ears : where == 2 ? &winEars->ears : at->js ? &nodeOf(at)->ears : nullptr;
  if (!ears || !ears->has(ev.type)) return;
  Ev *e = (Ev *)ev.js;
  if (!e) {
    e = cell<Ev>(), ev.js = e, e->s = ev, e->target = ev.target ? wrap(ev.target) : V(nullptr), e->other = ev.other ? wrap(ev.other) : V(nullptr);
    if (ev.type.starts_with("drag") || ev.type == "drop") {
      if (ev.type == "dragstart" || !dragBox) dragBox = O(obj({{A_effectAllowed, V("all")}, {A_dropEffect, V("none")}, {A_setData, fn([](const A &) -> V { return V(); })}, {A_getData, fn([](const A &) -> V { return V(""); })}, {A_setDragImage, fn([](const A &) -> V { return V(); })}}));
      e->drag = V(static_cast<Cell *>(dragBox));
    }
  }
  e->at = at ? wrap(at) : V(nullptr);
  ears->tell(ev.type, V(static_cast<Cell *>(e)), capture ? 1 : 2, &e->s.halted);
  ev.prevented = e->s.prevented, ev.stopped = e->s.stopped, ev.halted = e->s.halted;
}
} // namespace
V eventOf(const char *type, const V &target) { Ev *e = cell<Ev>(); e->s.type = type, e->target = e->at = target; return V(static_cast<Cell *>(e)); }

// ------------------------------------------------ 스타일, dataset, classList
namespace {
struct StyleOf final : Host {
  ElP e;
  explicit StyleOf(ElP e) : e(std::move(e)) {}
  string at(const string &k) const { for (const auto &[n, v] : e->inl) if (n == k) { const size_t i = v.find("!important"); return i == v.npos ? v : v.substr(0, v.find_last_not_of(" ", i ? i - 1 : 0) + 1); } return ""; }
  bool can(Atom k) override { return k == A_setProperty || k == A_removeProperty || k == A_getPropertyValue; }
  V get(Atom k) override {
    if (can(k)) return Host::get(k);
    if (k == A_cssText) { string s; for (const auto &[n, v] : e->inl) s += n + ": " + v + "; "; return V(s); }
    return V(at(kebab(nameOf(k))));
  }
  void put(const string &k, const V &v) { e->style(k, nullish(v) ? "" : worded(v)); }
  void set(Atom k, const V &v) override {
    if (k == A_cssText) { auto want = Ui::Rules::pairs(str(v)); if (want != e->inl) e->inl = std::move(want), e->touch(); return; }
    put(kebab(nameOf(k)), v);
  }
  V call(Atom k, const A &a) override {
    const string n = str(a[0]);
    if (k == A_setProperty) return put(n, a.n > 2 && truthy(a[2]) ? V(worded(a[1]) + " !important") : a[1]), V();
    if (k == A_removeProperty) return e->style(n, ""), V();
    if (k == A_getPropertyValue) return V(at(n));
    return Host::call(k, a);
  }
};
struct DataOf final : Host {
  ElP e;
  explicit DataOf(ElP e) : e(std::move(e)) {}
  V get(Atom k) override { const string n = "data-" + kebab(nameOf(k)); return e->hasAttr(n) ? V(e->attr(n)) : V(); }
  void set(Atom k, const V &v) override { const string n = "data-" + kebab(nameOf(k)); if (isUndef(v) && !e->hasAttr(n)) return; e->attr(n, worded(v)), changed(*e, n.c_str()); }
  bool can(Atom k) override { return k == A_entries; }
  bool drop(Atom k) override { e->dropAttr("data-" + kebab(nameOf(k))); return true; }
  bool holds(Atom k) override { return e->hasAttr("data-" + kebab(nameOf(k))); }
};
struct ClassOf final : Host {
  ElP e;
  explicit ClassOf(ElP e) : e(std::move(e)) {}
  bool can(Atom k) override { return k == A_add || k == A_remove || k == A_toggle || k == A_contains || k == A_replace || k == A_entries || k == A_forEach; }
  V get(Atom k) override { if (k == A_length) return (double)e->cls.size(); if (k == A_value) return V(e->attr("class")); return Host::get(k); }
  void put(const string &c, bool yes) { if (e->has(c) != yes) e->on(c, yes), changed(*e, "class"); }
  V call(Atom k, const A &a) override {
    switch (k) {
      case A_contains: return e->has(str(a[0]));
      case A_add: for (uint32_t i = 0; i < a.n; i++) put(str(a[i]), true); return V();
      case A_remove: for (uint32_t i = 0; i < a.n; i++) put(str(a[i]), false); return V();
      case A_toggle: { const string c = str(a[0]); const bool yes = a.n > 1 && !isUndef(a[1]) ? truthy(a[1]) : !e->has(c); put(c, yes); return yes; }
      case A_replace: { const string c = str(a[0]); if (!e->has(c)) return false; put(c, false), put(str(a[1]), true); return true; }
      case A_entries: { vector<V> v; for (const string &c : e->cls) v.push_back(V(c)); return arr(std::move(v)); }
      case A_forEach: { const V l = call(A_entries, {}); return inv(l, A_forEach, a); }
      default: return Host::call(k, a);
    }
  }
};

// ------------------------------------------------ element.animate
struct Play final : Host {
  ElP e;
  std::shared_ptr<Ui::Act> act; // 없으면 스타일의 움직임들
  V onfinish, oncancel;
  Promise *over = nullptr;
  void trace(Marker &m) override { Host::trace(m), m.v(onfinish), m.v(oncancel), m.c(over); }
  bool can(Atom k) override { return k == A_cancel || k == A_finish || k == A_play || k == A_pause; }
  V get(Atom k) override {
    if (k == A_onfinish) return onfinish;
    if (k == A_finished) { if (!over) { over = promise(); if (!act || act->done) settle(over, V()); } return V(static_cast<Cell *>(over)); }
    if (k == A_playState) return V(act && !act->done ? "running" : "finished");
    return Host::get(k);
  }
  void set(Atom k, const V &v) override { if (k == A_onfinish) onfinish = v; else Host::set(k, v); }
  V call(Atom k, const A &a) override;
};
vector<Play *> plays; // 아직 끝나지 않은 것
V Play::call(Atom k, const A &a) {
  if (k == A_cancel) { if (act) std::erase(e->acts, act), act->done = true, e->touch(), std::erase(plays, this); return V(); }
  if (k == A_finish) {
    if (act) { act->p.t0 = Ui::doc.time - 1e6, e->touch(); return V(); }
    e->moves.clear();
    for (auto &p : e->plays) p.t0 = Ui::doc.time - 1e6;
    e->touch();
    return V();
  }
  return k == A_play || k == A_pause ? V() : Host::call(k, a);
}
V animate(El &e, const V &frames, const V &opt) {
  auto act = std::make_shared<Ui::Act>();
  Ui::Anim &a = act->a;
  a.ease = {0, 0, 1, 1};
  const auto secs = [](const V &v, double none) { const double d = num(v); return (float)(nullish(v) || d != d ? none : d / 1000); };
  if (opt.isNum()) a.dur = (float)(opt.d() / 1000);
  else if (!nullish(opt)) {
    a.dur = secs(get(opt, A_duration), 0), a.delay = secs(get(opt, A_delay), 0);
    if (const V n = get(opt, A_iterations); !nullish(n)) a.times = (float)std::min(1e9, num(n));
    if (const V n = get(opt, A_easing); !nullish(n)) a.ease = Ui::easeOf(str(n));
    if (const V n = get(opt, A_fill); !nullish(n)) { const string f = str(n); a.before = f == "both" || f == "backwards", a.after = f == "both" || f == "forwards"; }
    if (const V n = get(opt, A_direction); !nullish(n)) { const string d = str(n); a.dir = d == "alternate" ? 1 : d == "reverse" ? 2 : d == "alternate-reverse" ? 3 : 0; }
  }
  const auto says = [](Ui::Key &k, const Prop &q) {
    const string n = nameOf(q.k);
    if (n == "offset" || n == "easing" || n == "composite") return;
    k.say.push_back({kebab(n), worded(q.v), false});
  };
  if (frames.is(Kind::arr)) {
    const auto &list = R(frames)->v;
    vector<double> at(list.size(), -1);
    for (size_t i = 0; i < list.size(); i++) if (const V o = get(list[i], A_offset); !nullish(o)) at[i] = num(o);
    if (!at.empty()) { if (at[0] < 0) at[0] = list.size() > 1 ? 0 : 1; if (at.back() < 0) at.back() = 1; }
    for (size_t i = 1; i < at.size(); i++) if (at[i] < 0) { size_t j = i; while (at[j] < 0) j++; const double from = at[i - 1], to = at[j]; for (size_t k = i; k < j; k++) at[k] = from + (to - from) * double(k - i + 1) / double(j - i + 1); }
    for (size_t i = 0; i < list.size(); i++) {
      Ui::Key k;
      k.at = (float)at[i];
      if (const V n = get(list[i], A_easing); !nullish(n)) k.ease = Ui::easeOf(str(n));
      for (const Prop &q : O(list[i])->p) says(k, q);
      act->keys.push_back(std::move(k));
    }
  } else if (frames.is(Kind::obj)) { // { 이름: [값, 값] }
    size_t n = 0;
    for (const Prop &q : O(frames)->p) if (q.v.is(Kind::arr)) n = std::max(n, R(q.v)->v.size());
    act->keys.resize(n);
    for (size_t i = 0; i < n; i++) act->keys[i].at = n > 1 ? (float)((double)i / double(n - 1)) : 1;
    for (const Prop &q : O(frames)->p) if (q.v.is(Kind::arr)) { const auto &l = R(q.v)->v; for (size_t i = 0; i < l.size(); i++) says(act->keys[l.size() > 1 ? i * (n - 1) / (l.size() - 1) : n - 1], {l[i], q.k}); }
  }
  Play *p = cell<Play>();
  p->e = e.shared_from_this(), p->act = act, plays.push_back(p), Ui::act(e, act), e.touch();
  return V(static_cast<Cell *>(p));
}

// ------------------------------------------------ 글자의 자리 (Range, TreeWalker, Selection)
struct RangeOf final : Host {
  V node;
  int from = 0, to = 0;
  void trace(Marker &m) override { Host::trace(m), m.v(node); }
  bool can(Atom k) override { return k == A_setStart || k == A_setEnd || k == A_getBoundingClientRect || k == A_selectNodeContents; }
  V call(Atom k, const A &a) override;
};
struct Walker final : Host {
  vector<ElP> list;
  size_t i = 0;
  bool can(Atom k) override { return k == A_nextNode; }
  V call(Atom k, const A &a) override { if (k != A_nextNode) return Host::call(k, a); while (i < list.size()) { const ElP e = list[i++]; if (e->parent) return wrap(e); } return nullptr; }
};
V rectV(const Ui::Rect &r) { return obj({{A_left, V(r.x)}, {A_top, V(r.y)}, {A_right, V(r.x + r.w)}, {A_bottom, V(r.y + r.h)}, {A_width, V(r.w)}, {A_height, V(r.h)}, {A_x, V(r.x)}, {A_y, V(r.y)}}); }
V RangeOf::call(Atom k, const A &a) {
  if (k == A_setStart) return node = a[0], from = to = (int)num(a[1]), V();
  if (k == A_setEnd) return to = (int)num(a[1]), V();
  if (k == A_selectNodeContents) return node = a[0], from = 0, to = 1 << 30, V();
  if (k != A_getBoundingClientRect) return Host::call(k, a);
  El *e = elOf(node);
  if (!e || !e->isText()) return rectV(e ? e->rect() : Ui::Rect{});
  Ui::Rect r;
  const std::u16string w = e->data.empty() ? std::u16string() : S(V(e->data))->wide();
  int nth = 0; // 빈칸이 아닌 글자 가운데 몇째
  for (int i = 0; i < (int)w.size() && i < to; i++) {
    if (w[i] == ' ' || w[i] == '\n' || w[i] == '\t' || w[i] == '\r') continue;
    if (i >= from) { Ui::Rect q; if (Ui::letterAt(*e, nth, q)) r = r.w > 0 ? Ui::unite(r, q) : q; }
    nth++;
  }
  return rectV(r);
}
} // namespace

// ------------------------------------------------ 요소
static void serial(const El &e, string &o) {
  if (e.isText()) { o += Ui::esc(e.data); return; }
  if (e.tag.starts_with("#") || e.tag.starts_with("::")) { for (const ElP &k : e.kids) serial(*k, o); return; }
  o += "<" + e.tag;
  if (!e.id.empty()) o += " id=\"" + Ui::esc(e.id) + "\"";
  if (!e.cls.empty()) o += " class=\"" + Ui::esc(e.attr("class")) + "\"";
  for (const auto &[k, v] : e.attrs) if (k != "id" && k != "class") o += " " + k + "=\"" + Ui::esc(v) + "\"";
  if (!e.inl.empty()) { o += " style=\""; for (const auto &[k, v] : e.inl) o += Ui::esc(k + ": " + v + ";"); o += "\""; }
  o += ">";
  for (const ElP &k : e.kids) serial(*k, o);
  o += "</" + e.tag + ">";
}
static int placeOf(const El &e) { const auto &k = e.parent->kids; for (size_t i = 0; i < k.size(); i++) if (k[i].get() == &e) return (int)i; return -1; }
static ElP wordy(const V &v) { if (Node *n = hostOf<Node>(v)) return n->e; const ElP t = std::make_shared<El>("#text"); t->data = str(v); return t; }
static void removed(El &e) { if (El *p = e.parent) { const V me = mutants.empty() ? V() : wrap(&e); e.remove(); if (!mutants.empty()) changed(*p, nullptr, {}, {me}); } }
static void insert(El &to, const vector<ElP> &list, int at) {
  vector<V> in;
  for (const ElP &e : list) {
    if (e->parent == &to && at >= 0 && placeOf(*e) < at) at--;
    removed(*e), to.append(e, at);
    if (at >= 0) at++;
    if (!mutants.empty()) in.push_back(wrap(e));
  }
  if (!mutants.empty()) changed(to, nullptr, in);
}
static El *sib(const El &e, int by, bool real) { if (!e.parent) return nullptr; const auto &k = e.parent->kids; for (int i = placeOf(e) + by; i >= 0 && i < (int)k.size(); i += by) if (!real || !k[i]->isText()) return k[i].get(); return nullptr; }
static El *offsetOf(const El &e) { for (El *q = e.parent; q; q = q->parent) if (q->now && (q->f().pos != Ui::Pos::flow || q->tag == "body")) return q; return nullptr; }
static double rnd(double v) { return std::floor(v + 0.5); }
static void settled() { Ui::settle(); }
static V many(const vector<El *> &v) { vector<V> o; for (El *e : v) o.push_back(wrap(e)); return arr(std::move(o)); }
/** 그림을 불러온 셈 친다: 다음 차례에 onload */
static void pictured(Node &n) {
  n.coming++;
  const Keep me = V(static_cast<Cell *>(&n));
  const auto done = [me] {
    Node *n = hostOf<Node>(me.get());
    n->coming--;
    for (const Keep &k : std::exchange(n->after, {})) settle(static_cast<Promise *>(k.get().c()), V());
    int w, h;
    const bool ok = Draw::sizeOf(n->e->attr("src"), w, h);
    const V ev = eventOf(ok ? "load" : "error", me.get());
    if (const V f = ok ? n->load : n->fail; !nullish(f)) run("onload", f, {ev});
    n->ears.tell(ok ? "load" : "error", ev, 0);
  };
  int w, h;
  if (const string s = n.e->attr("src"); Draw::sizeOf(s, w, h) && !s.starts_with("blob:")) Draw::soon(s, done); else post(done);
}
static bool isPic(const El &e) { return e.tag == "img"; }
static void cloned(const El &from, El &to) {
  to.id = from.id, to.cls = from.cls, to.attrs = from.attrs, to.inl = from.inl, to.data = from.data, to.value = from.value, to.disabled = from.disabled, to.checked = from.checked, to.hidden = from.hidden;
  for (const ElP &k : from.kids) { const ElP q = std::make_shared<El>(k->tag); cloned(*k, *q), to.append(q); }
}

V Node::get(Atom k) {
  El &q = *e;
  switch (k) {
    case A_style: if (nullish(style)) style = V(static_cast<Cell *>(cell<StyleOf>(e))); return style;
    case A_dataset: if (nullish(data)) data = V(static_cast<Cell *>(cell<DataOf>(e))); return data;
    case A_classList: if (nullish(cls)) cls = V(static_cast<Cell *>(cell<ClassOf>(e))); return cls;
    case A_id: return V(q.id);
    case A_className: return V(q.attr("class"));
    case A_tagName: case A_nodeName: { string t = q.tag; if (q.isText()) return V("#text"); for (const El *p = &q; p; p = p->parent) if (p->tag == "svg") return V(t); for (char &c : t) c = (char)toupper(c); return V(t); }
    case A_localName: return V(q.tag);
    case A_nodeType: return q.isText() ? 3 : 1;
    case A_innerHTML: { string s; for (const ElP &c : q.kids) serial(*c, s); return V(s); }
    case A_outerHTML: { string s; serial(q, s); return V(s); }
    case A_textContent: case A_innerText: return V(q.words());
    case A_data: if (q.isText()) return V(q.data); return Host::get(k);
    case A_value: if (q.tag == "input" || q.tag == "select" || q.tag == "textarea") return V(q.value); return q.hasAttr("value") ? V(q.attr("value")) : Host::get(k);
    case A_checked: return q.checked;
    case A_disabled: return q.disabled;
    case A_hidden: return q.hidden;
    case A_title: case A_href: case A_type: case A_placeholder: case A_name: case A_alt: case A_min: case A_max: case A_step: return V(q.attr(nameOf(k)));
    case A_src: return V(q.attr("src"));
    case A_htmlFor: return V(q.attr("for"));
    case A_tabIndex: return q.hasAttr("tabindex") ? atof(q.attr("tabindex").c_str()) : q.tag == "button" || q.tag == "input" ? 0 : -1;
    case A_draggable: return q.attr("draggable") == "true";
    case A_isContentEditable: return q.edit;
    case A_contentEditable: return V(q.edit ? "true" : "inherit");
    case A_parentElement: case A_parentNode: return wrap(q.parent);
    case A_ownerDocument: return globalNamed(A_document);
    case A_isConnected: return q.inside(Ui::doc.html.get());
    case A_children: { vector<V> v; for (const ElP &c : q.kids) if (!c->isText()) v.push_back(wrap(c)); return arr(std::move(v)); }
    case A_childNodes: { vector<V> v; for (const ElP &c : q.kids) v.push_back(wrap(c)); return arr(std::move(v)); }
    case A_childElementCount: return q.count();
    case A_firstChild: return q.kids.empty() ? V(nullptr) : wrap(q.kids[0]);
    case A_lastChild: return q.kids.empty() ? V(nullptr) : wrap(q.kids.back());
    case A_firstElementChild: for (const ElP &c : q.kids) if (!c->isText()) return wrap(c); return nullptr;
    case A_lastElementChild: for (size_t i = q.kids.size(); i--;) if (!q.kids[i]->isText()) return wrap(q.kids[i]); return nullptr;
    case A_nextSibling: return wrap(sib(q, 1, false));
    case A_previousSibling: return wrap(sib(q, -1, false));
    case A_nextElementSibling: return wrap(sib(q, 1, true));
    case A_previousElementSibling: return wrap(sib(q, -1, true));
    case A_attributes: { vector<V> v; for (const auto &[n, t] : q.attrs) v.push_back(obj({{A_name, V(n)}, {A_value, V(t)}})); return arr(std::move(v)); }
    case A_width: if (canvas || q.tag == "canvas") { const Board *b = (Board *)q.canvas; return b ? b->w : q.hasAttr("width") ? atoi(q.attr("width").c_str()) : 300; } if (isPic(q)) { int w = 0, h = 0; Draw::sizeOf(q.attr("src"), w, h); return w; } return Host::get(k);
    case A_height: if (canvas || q.tag == "canvas") { const Board *b = (Board *)q.canvas; return b ? b->h : q.hasAttr("height") ? atoi(q.attr("height").c_str()) : 150; } if (isPic(q)) { int w = 0, h = 0; Draw::sizeOf(q.attr("src"), w, h); return h; } return Host::get(k);
    case A_naturalWidth: { int w = 0, h = 0; Draw::sizeOf(q.attr("src"), w, h); return w; }
    case A_naturalHeight: { int w = 0, h = 0; Draw::sizeOf(q.attr("src"), w, h); return h; }
    case A_complete: { int w = 0, h = 0; return q.attr("src").empty() || Draw::sizeOf(q.attr("src"), w, h); }
    case A_onload: return load;
    case A_onclick: return click;
    case A_onerror: return fail;
    case A_offsetWidth: return settled(), q.shown ? rnd(q.w) : 0;
    case A_offsetHeight: return settled(), q.shown ? rnd(q.h) : 0;
    case A_clientWidth: return settled(), &q == Ui::doc.html.get() ? Ui::doc.w : q.shown ? rnd(q.w - q.bor[1] - q.bor[3] - q.barW) : 0;
    case A_clientHeight: return settled(), &q == Ui::doc.html.get() ? Ui::doc.h : q.shown ? rnd(q.h - q.bor[0] - q.bor[2]) : 0;
    case A_clientLeft: return settled(), q.bor[3];
    case A_clientTop: return settled(), q.bor[0];
    case A_offsetParent: { settled(); if (!q.shown || (q.now && q.f().pos == Ui::Pos::fixed)) return nullptr; return wrap(offsetOf(q)); }
    case A_offsetLeft: case A_offsetTop: {
      settled();
      if (!q.shown) return 0;
      double x = q.x, y = q.y;
      const El *to = offsetOf(q);
      for (const El *p = q.op; p && p != to; p = p->op) x += p->x, y += p->y;
      if (to) x -= to->bor[3], y -= to->bor[0];
      return rnd(k == A_offsetLeft ? x : y);
    }
    case A_scrollTop: return q.tag == "input" ? 0 : q.scroll;
    case A_scrollLeft: return 0;
    case A_scrollHeight: settled(); return rnd(std::max(q.inH, q.h - q.bor[0] - q.bor[2]));
    case A_scrollWidth: settled(); return rnd(std::max(q.inW, q.w - q.bor[1] - q.bor[3]));
    default: return Host::get(k);
  }
}
void Node::set(Atom k, const V &v) {
  El &q = *e;
  switch (k) {
    case A_id: q.attr("id", str(v)); return;
    case A_className: if (q.attr("class") != str(v)) q.setClass(str(v)), changed(q, "class"); return;
    case A_innerHTML: {
      const string s = nullish(v) ? "" : str(v);
      if (q.kids.empty() && s.empty()) return;
      q.html(s);
      if (!mutants.empty()) { vector<V> in; for (const ElP &c : q.kids) in.push_back(wrap(c)); changed(q, nullptr, in); }
      return;
    }
    case A_outerHTML: if (El *p = q.parent) { const int at = placeOf(q); const auto list = Ui::parse(str(v)); removed(q), insert(*p, list, at); } return;
    case A_textContent: case A_innerText: {
      const string s = nullish(v) ? "" : str(v);
      if (q.kids.size() == 1 && q.kids[0]->isText() && q.kids[0]->data == s) return;
      q.say(s);
      if (q.edit) q.value = s;
      if (!mutants.empty()) changed(q, nullptr);
      return;
    }
    case A_data: if (q.isText()) { q.data = str(v), q.fresh = true, q.stir(); return; } break;
    case A_value: if (q.tag == "input") Ui::put(q, str(v)); else q.attr("value", str(v)); return;
    case A_checked: if (q.checked != truthy(v)) q.checked = truthy(v), q.touch(), q.paint(); return;
    case A_disabled: q.able(!truthy(v)), changed(q, "disabled"); return;
    case A_hidden: q.hide(truthy(v)), changed(q, "hidden"); return;
    case A_title: case A_href: case A_type: case A_placeholder: case A_name: case A_alt: case A_min: case A_max: case A_step: q.attr(nameOf(k), worded(v)); return;
    case A_htmlFor: q.attr("for", str(v)); return;
    case A_tabIndex: q.attr("tabindex", worded(v)); return;
    case A_draggable: q.attr("draggable", truthy(v) ? "true" : "false"); return;
    case A_contentEditable: { const string s = str(v); q.edit = s != "false" && s != "inherit"; if (q.edit) q.value = q.words(); q.attr("contenteditable", q.edit ? s : "false"); return; }
    case A_style: ::set(get(A_style), A_cssText, v); return;
    case A_src: q.attr("src", str(v)); if (isPic(q)) q.fresh = true, q.stir(), pictured(*this); return;
    case A_onload: load = v; return;
    case A_onclick: { V two[2] = {V("click"), click}; if (!nullish(click)) ears.drop({two, 2}); click = two[1] = v, ears.add({two, 2}); return; }
    case A_onerror: fail = v; return;
    case A_width: case A_height:
      if (q.tag == "canvas") {
        const int n = std::max(0, toInt(num(v)));
        q.attr(nameOf(k), std::to_string(n));
        if (Board *b = (Board *)q.canvas) b->size(k == A_width ? n : b->w, k == A_height ? n : b->h);
        q.fresh = true, q.stir();
        return;
      }
      q.attr(nameOf(k), worded(v));
      return;
    case A_scrollTop: { settled(); const double most = std::max(0.0, q.inH - (q.h - q.bor[0] - q.bor[2])), y = clampd(num(v), 0, most); if (y != q.scroll) q.scroll = y, q.paint(); return; }
    default: break;
  }
  Host::set(k, v);
}
bool Node::can(Atom k) {
  switch (k) {
    case A_addEventListener: case A_removeEventListener: case A_click: case A_focus: case A_blur: case A_select: case A_remove: case A_append: case A_appendChild: case A_prepend: case A_before: case A_after: case A_insertBefore: case A_replaceWith: case A_replaceChildren: case A_removeChild: case A_cloneNode:
    case A_querySelector: case A_querySelectorAll: case A_closest: case A_matches: case A_contains: case A_getAttribute: case A_setAttribute: case A_removeAttribute: case A_hasAttribute: case A_toggleAttribute: case A_getBoundingClientRect: case A_getClientRects: case A_insertAdjacentHTML:
    case A_animate: case A_getAnimations: case A_scrollIntoView: case A_setPointerCapture: case A_releasePointerCapture: case A_requestFullscreen: return !e->isText() || k == A_remove;
    case A_getCTM: return e->tag != "svg";
    case A_getContext: case A_toBlob: return e->tag == "canvas";
    case A_decode: return e->tag == "img";
    default: return false;
  }
}
V Node::call(Atom k, const A &a) {
  El &q = *e;
  const auto nodes = [&](uint32_t from = 0) { vector<ElP> v; for (uint32_t i = from; i < a.n; i++) v.push_back(wordy(a[i])); return v; };
  switch (k) {
    case A_addEventListener: ears.add(a); return V();
    case A_removeEventListener: ears.drop(a); return V();
    case A_click: { Ui::Event ev; ev.type = "click", ev.clicks = 0; Ui::fire(&q, ev); return V(); }
    case A_focus: settled(), Ui::focus(&q); return V();
    case A_blur: if (Ui::doc.focus == &q) Ui::focus(nullptr); return V();
    case A_select: Ui::pickAll(q); return V();
    case A_remove: removed(q); return V();
    case A_append: insert(q, nodes(), -1); return V();
    case A_appendChild: insert(q, nodes(), -1); return a[0];
    case A_prepend: insert(q, nodes(), 0); return V();
    case A_before: if (q.parent) insert(*q.parent, nodes(), placeOf(q)); return V();
    case A_after: if (q.parent) insert(*q.parent, nodes(), placeOf(q) + 1); return V();
    case A_insertBefore: { El *to = elOf(a[1]); insert(q, {wordy(a[0])}, to && to->parent == &q ? placeOf(*to) : -1); return a[0]; }
    case A_replaceWith: if (El *p = q.parent) { const int at = placeOf(q); const auto v = nodes(); removed(q), insert(*p, v, at); } return V();
    case A_replaceChildren: q.clear(), insert(q, nodes(), -1); return V();
    case A_removeChild: if (El *c = elOf(a[0])) removed(*c); return a[0];
    case A_cloneNode: { const ElP c = std::make_shared<El>(q.tag); if (truthy(a[0])) cloned(q, *c); else { c->id = q.id, c->cls = q.cls, c->attrs = q.attrs, c->inl = q.inl; } return wrap(c); }
    case A_querySelector: return wrap(q.find(str(a[0])));
    case A_querySelectorAll: return many(q.all(str(a[0])));
    case A_closest: return wrap(q.up(str(a[0])));
    case A_matches: return q.is(str(a[0]));
    case A_contains: { El *c = elOf(a[0]); return c && c->inside(&q); }
    case A_getAttribute: { const string n = str(a[0]); if (n == "style") return ::get(get(A_style), A_cssText); if (n == "class") return q.cls.empty() ? V(nullptr) : V(q.attr("class")); return q.hasAttr(n) ? V(q.attr(n)) : V(nullptr); }
    case A_hasAttribute: { const string n = str(a[0]); return n == "disabled" ? q.disabled : n == "hidden" ? q.hidden : n == "class" ? !q.cls.empty() : q.hasAttr(n); }
    case A_setAttribute: { const string n = str(a[0]), v = worded(a[1]); if (n == "class") set(A_className, V(v)); else q.attr(n, v), changed(q, n.c_str()); if (n == "contenteditable") q.edit = v != "false"; return V(); }
    case A_removeAttribute: { const string n = str(a[0]); if (n == "class") q.setClass(""); else if (n == "style") ::set(get(A_style), A_cssText, V("")); else if (n == "disabled") q.able(true); else if (n == "hidden") q.hide(false); else q.dropAttr(n); changed(q, n.c_str()); return V(); }
    case A_toggleAttribute: { const string n = str(a[0]); const bool yes = a.n > 1 ? truthy(a[1]) : !truthy(call(A_hasAttribute, {a[0]})); return yes ? call(A_setAttribute, {a[0], V("")}) : call(A_removeAttribute, {a[0]}), V(yes); }
    case A_getBoundingClientRect: return rectV(q.rect());
    case A_getClientRects: settled(); return q.shown ? arr({rectV(q.rect())}) : arr();
    case A_insertAdjacentHTML: {
      const string where = str(a[0]);
      const auto list = Ui::parse(str(a[1]));
      if (where == "beforeend") insert(q, list, -1); else if (where == "afterbegin") insert(q, list, 0); else if (q.parent) insert(*q.parent, list, placeOf(q) + (where == "afterend"));
      return V();
    }
    case A_animate: return animate(q, a[0], a[1]);
    case A_getAnimations: { settled(); if (q.moves.empty() && q.plays.empty() && q.acts.empty()) return arr(); Play *p = cell<Play>(); p->e = e; return arr({V(static_cast<Cell *>(p))}); }
    case A_scrollIntoView: { // 가장 가까운 굴리는 상자 안에서 보이는 데까지만
      settled();
      const Ui::Rect r = q.rect();
      for (El *p = q.parent; p; p = p->parent) if (p->now && p->f().ovY == 2 && p->inH > p->h) {
        const Ui::Rect b = p->rect();
        const bool mid = a[0].is(Kind::obj) && str(::get(a[0], A_block)) == "center";
        const double by = mid ? r.y + r.h / 2 - b.y - b.h / 2 : r.y < b.y ? r.y - b.y : r.y + r.h > b.y + b.h ? r.y + r.h - b.y - b.h : 0;
        ::set(wrap(p), A_scrollTop, V(p->scroll + by));
        break;
      }
      return V();
    }
    case A_setPointerCapture: case A_releasePointerCapture: return V();
    case A_requestFullscreen: return resolved(V());
    case A_getCTM: { float m[6]; if (!Ui::ctm(q, m)) return nullptr; return obj({{A_a, V(m[0])}, {A_b, V(m[1])}, {A_c, V(m[2])}, {A_d, V(m[3])}, {A_e, V(m[4])}, {A_f, V(m[5])}}); }
    case A_getContext: {
      if (!nullish(ctx)) return ctx;
      return ctx = str(a[0]) == "2d" ? context2d(*this, a[1]) : str(a[0]) == "webgl2" ? contextGl(*this, a[1]) : V(nullptr);
    }
    case A_toBlob: { const V f = a[0]; Board *b = (Board *)q.canvas; if (!b) return V(); const Keep done = f, blob = blobOf(b->w, b->h, b->pixels()); post([done, blob] { run("toBlob", done, {blob.get()}); }); return V(); }
    case A_decode: { int w, h; V out; Promise *p = promised(out); if (Draw::sizeOf(q.attr("src"), w, h)) { if (coming) after.emplace_back(out); else settle(p, V()); } else reject(p, error(A_Error, "그림이 없습니다: " + q.attr("src"))); return out; }
    default: return Host::call(k, a);
  }
}

// ------------------------------------------------ document 와 window
namespace {
bool dark = false; // 창이 가려졌는지
V loaded() { return resolved(arr()); }
struct Document final : Host {
  bool can(Atom k) override {
    switch (k) { case A_createElement: case A_createElementNS: case A_createTextNode: case A_querySelector: case A_querySelectorAll: case A_getElementById: case A_elementFromPoint: case A_createTreeWalker: case A_createRange: case A_addEventListener: case A_removeEventListener: case A_exitFullscreen: case A_getSelection: return true; default: return false; }
  }
  V get(Atom k) override {
    switch (k) {
      case A_body: return wrap(Ui::doc.body);
      case A_documentElement: return wrap(Ui::doc.html);
      case A_head: return wrap(Ui::doc.html->find("head"));
      case A_hidden: return dark;
      case A_visibilityState: return V(dark ? "hidden" : "visible");
      case A_activeElement: return wrap(Ui::doc.focus ? Ui::doc.focus : Ui::doc.body.get());
      case A_baseURI: return V("https://shadows.game/");
      case A_readyState: return V("complete");
      case A_fullscreenElement: return nullptr;
      default: return Host::get(k);
    }
  }
  V call(Atom k, const A &a) override {
    switch (k) {
      case A_createElement: return wrap(std::make_shared<El>(str(a[0])));
      case A_createElementNS: return wrap(std::make_shared<El>(str(a[1])));
      case A_createTextNode: { const ElP t = std::make_shared<El>("#text"); t->data = str(a[0]); return wrap(t); }
      case A_querySelector: { const string s = str(a[0]); if (s == "html") return wrap(Ui::doc.html); return wrap(Ui::$(s)); }
      case A_querySelectorAll: return many(Ui::$$(str(a[0])));
      case A_getElementById: return wrap(Ui::$("#" + str(a[0])));
      case A_elementFromPoint: return wrap(Ui::pick(num(a[0]), num(a[1])));
      case A_createRange: return V(static_cast<Cell *>(cell<RangeOf>()));
      case A_createTreeWalker: {
        Walker *w = cell<Walker>();
        const std::function<void(const ElP &)> go = [&](const ElP &e) { for (const ElP &q : e->kids) { if (q->isText()) w->list.push_back(q); else go(q); } };
        if (El *e = elOf(a[0])) go(e->shared_from_this());
        return V(static_cast<Cell *>(w));
      }
      case A_addEventListener: docEars->ears.add(a); return V();
      case A_removeEventListener: docEars->ears.drop(a); return V();
      case A_exitFullscreen: return resolved(V());
      case A_getSelection: return nullptr;
      default: return Host::call(k, a);
    }
  }
};
struct Window final : Host {
  bool can(Atom k) override { if (k == A_addEventListener || k == A_removeEventListener) return true; const V g = globalNamed(k); return g.is(Kind::fn) || (g.is(Kind::host) && static_cast<Host *>(g.c())->can(0)); }
  V get(Atom k) override {
    if (k == A_window || k == A_globalThis || k == A_self) return V(static_cast<Cell *>(this));
    if (extra) if (const V *v = extra->find(k)) return *v;
    if (const V g = globalNamed(k); !isUndef(g)) return g;
    return Host::get(k);
  }
  V call(Atom k, const A &a) override {
    if (k == A_addEventListener) return winEars->ears.add(a), V();
    if (k == A_removeEventListener) return winEars->ears.drop(a), V();
    if (const V g = get(k); !nullish(g)) return ::call(g, a);
    return Host::call(k, a);
  }
};

// ------------------------------------------------ 타이머와 장면
struct Shot { int id; V f; };
vector<Shot> shots, running;
int shotId = 1;
double began = 0;
std::unordered_map<int, V> waits; // 타이머가 붙잡은 함수
V later(const A &a, bool again) {
  const V f = a[0];
  const double ms = a.n > 1 && !isUndef(a[1]) ? num(a[1]) : 0;
  auto id = std::make_shared<int>(0);
  const auto go = [id, again] { const auto i = waits.find(*id); if (i == waits.end()) return; const V f = i->second; if (!again) waits.erase(i); run("타이머", f); };
  *id = again ? Ui::every(std::max(1.0, ms == ms ? ms : 0), go) : Ui::after(ms == ms ? ms : 0, go);
  waits[*id] = f;
  return *id;
}
V dropped(const A &a) { if (a[0].isNum()) Ui::cancel(toInt(a[0].d())), waits.erase(toInt(a[0].d())); return V(); }
} // namespace
double upcoming() { return Ui::upcoming(); }
bool busy() { return !shots.empty(); }
void frame(double ms, bool seen) {
  letters();
  Ui::pulse(ms);
  if (!seen) return;
  running = std::move(shots), shots.clear();
  while (!running.empty()) { const Shot s = running.front(); running.erase(running.begin()), run("장면", s.f, {V(ms - began)}); }
}
void hidden(bool yes) {
  if (dark == yes) return;
  dark = yes;
  Ui::Event e;
  e.type = "visibilitychange", heard(nullptr, 1, e, true), heard(nullptr, 1, e, false);
}
void resized() {
  offer("innerWidth", V(Ui::doc.w)), offer("innerHeight", V(Ui::doc.h)), offer("devicePixelRatio", V(Ui::doc.ratio));
  offer("screen", obj({{A_width, V(Ui::doc.w)}, {A_height, V(Ui::doc.h)}}));
  openGlobals();
  Ui::Event e;
  e.type = "resize", heard(nullptr, 2, e, false);
}

static bool calm = false;
void openDom() {
  began = nowMs();
  Ui::parted = [](El &e, const ElP &root) { nodeOf(&e)->root = root.get() == &e ? nullptr : root; };
  docEars = cell<Word>(), winEars = cell<Word>(), docEars->forever = winEars->forever = true;
  gcRoots.push_back([](Marker &m) {
    walked.clear();
    m.c(docEars), m.c(winEars), m.c(dragBox);
    if (Ui::doc.html) markTree(m, *Ui::doc.html);
    for (const auto *l : {&shots, &running}) for (const Shot &s : *l) m.v(s.f);
    for (const auto &[i, f] : waits) m.v(f);
    for (Mutant *q : mutants) m.c(q);
    for (Sizer *q : sizers) m.c(q);
    for (Play *q : plays) m.c(q);
  });
  Ui::heard = heard;
  Ui::acted = [](El &, Ui::Act &a) {
    for (size_t i = 0; i < plays.size(); i++) if (plays[i]->act.get() == &a) {
      Play *p = plays[i];
      plays.erase(plays.begin() + i);
      const Keep me = V(static_cast<Cell *>(p));
      if (p->over) settle(p->over, V()), flush();
      if (!nullish(p->onfinish)) run("onfinish", p->onfinish);
      return;
    }
  };
  Ui::ended = [](El &e, const char *type, const string &name) { Ui::Event ev; ev.type = type, ev.name = name; Ui::fire(&e, ev); };

  const V win = V(static_cast<Cell *>(cell<Window>()));
  offer("window", win), offer("globalThis", win);
  offer("document", V(static_cast<Cell *>(cell<Document>())));
  set(globalNamed(A_document), A_fonts, obj({{A_load, fn([](const A &) -> V { return loaded(); })}, {A_ready, loaded()}}));
  offer("addEventListener", fn([](const A &a) -> V { winEars->ears.add(a); return V(); }));
  offer("removeEventListener", fn([](const A &a) -> V { winEars->ears.drop(a); return V(); }));
  offer("setTimeout", fn([](const A &a) -> V { return later(a, false); }));
  offer("setInterval", fn([](const A &a) -> V { return later(a, true); }));
  offer("clearTimeout", fn(dropped)), offer("clearInterval", fn(dropped));
  offer("requestAnimationFrame", fn([](const A &a) -> V { shots.push_back({shotId, a[0]}); return shotId++; }));
  offer("cancelAnimationFrame", fn([](const A &a) -> V { if (!a[0].isNum()) return V(); const int id = toInt(a[0].d()); for (auto *l : {&shots, &running}) std::erase_if(*l, [&](const Shot &s) { return s.id == id; }); return V(); }));
  offer("performance", obj({{A_now, fn([](const A &) -> V { return nowMs() - began; })}}));
  offer("getSelection", fn([](const A &) -> V { // 고치는 이름의 글을 고른다
    return obj({{A_removeAllRanges, fn([](const A &) -> V { return V(); })}, {A_selectAllChildren, fn([](const A &a) -> V { if (El *e = elOf(a[0]); e && Ui::doc.focus == e) Ui::pickAll(*e); return V(); })}, {A_collapseToEnd, fn([](const A &) -> V { Ui::doc.pickA = Ui::doc.pickB; return V(); })}});
  }));
  offer("getComputedStyle", fn([](const A &a) -> V {
    struct Told final : Host { ElP e; explicit Told(ElP e) : e(std::move(e)) {} bool can(Atom k) override { return k == A_getPropertyValue; } V get(Atom k) override { return can(k) ? Host::get(k) : V(Ui::told(*e, kebab(nameOf(k)))); } V call(Atom k, const A &a) override { return k == A_getPropertyValue ? V(Ui::told(*e, str(a[0]))) : Host::call(k, a); } };
    El *e = elOf(a[0]);
    if (!e) typeError("getComputedStyle: 요소가 아닙니다");
    return V(static_cast<Cell *>(cell<Told>(e->shared_from_this())));
  }));
  offer("matchMedia", fn([](const A &a) -> V {
    const string q = str(a[0]);
    const bool hit = q.find("prefers-reduced-motion") != q.npos ? calm : q.find("display-mode") != q.npos ? true : Ui::media(q);
    return obj({{A_matches, V(hit)}, {A_addEventListener, fn([](const A &) -> V { return V(); })}, {A_addListener, fn([](const A &) -> V { return V(); })}});
  }));
  maker("ResizeObserver", [](const A &a) { Sizer *s = cell<Sizer>(); s->f = a[0]; return V(static_cast<Cell *>(s)); });
  maker("MutationObserver", [](const A &a) { Mutant *s = cell<Mutant>(); s->f = a[0]; return V(static_cast<Cell *>(s)); });
  maker("Image", [](const A &) { return wrap(std::make_shared<El>("img")); });
  offer("NodeFilter", obj({{A_SHOW_TEXT, V(4)}}));
  offer("location", obj({{A_href, V("https://shadows.game/")}, {A_origin, V("https://gunhe7.github.io")}, {A_pathname, V("/seven-shadows/")}, {A_search, V("")}, {A_hash, V("")}, {A_reload, fn([](const A &) -> V { return V(); })}}));
  offer("navigator", obj({{A_onLine, V(true)}, {A_userAgent, V("SHADOWS")}, {A_platform, V("Win32")}, {A_language, V("ko-KR")}, {A_maxTouchPoints, V(0)}, {A_clipboard, obj({{A_writeText, fn([](const A &a) -> V {
    V out;
    Promise *p = promised(out);
    if (Ui::clipboard(str(a[0]))) settle(p, V()); else reject(p, error(A_Error, "클립보드를 열 수 없습니다"));
    return out;
  })}})}}));
  BOOL moves = TRUE;
  SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0), calm = !moves && !getenv("SHADOWS_TEST");
}
} // namespace Web
