// 메뉴에 손대기 (input.hpp). 웹의 pointer, click, focus 사건과 같은 차례로 알린다
#include "input.hpp"
#include "draw.hpp"
#include "order.hpp"
#include "select.hpp"

extern double (*nowMs)();
namespace Ui {
void *window = nullptr;
void (*heard)(El *, int, Event &, bool) = nullptr;
namespace {
using namespace Order;
struct Ear { int id; string type; Hear f; bool first; };
vector<Ear> ears;
int nextId = 1;

// ------------------------------------------------ 마우스 아래의 요소. 칠하는 차례를 거꾸로 짚는다
struct Pt2 { double x, y; };
bool within(const El &e, Pt2 p) { const Spot o = at(e); return p.x >= o.x && p.y >= o.y && p.x < o.x + e.w && p.y < o.y + e.h; }
bool within2(const El &e, Pt2 p) { // 모서리의 둥근 곳과 오려 낸 곳은 뺀다
  if (!within(e, p)) return false;
  const Spot o = at(e);
  const Look &l = e.l();
  const double x = p.x - o.x, y = p.y - o.y;
  for (int i = 0; i < 4; i++) {
    const double rx = std::min(l.rad[i].at(e.w), e.w / 2), ry = std::min(l.rad[i].at(e.h), e.h / 2);
    if (rx <= 0 || ry <= 0) continue;
    const double u = (i == 0 || i == 3 ? rx - x : x - (e.w - rx)) / rx, v = (i < 2 ? ry - y : y - (e.h - ry)) / ry;
    if (u > 0 && v > 0 && u * u + v * v > 1) return false;
  }
  if (!l.clip.empty()) {
    bool in = false;
    for (size_t i = 0, j = l.clip.size() - 1; i < l.clip.size(); j = i++) {
      const double xi = l.clip[i].first.at(e.w), yi = l.clip[i].second.at(e.h), xj = l.clip[j].first.at(e.w), yj = l.clip[j].second.at(e.h);
      if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) in = !in;
    }
    if (!in) return false;
  }
  return true;
}
bool takes(const El &e) { return e.l().events && e.l().visible; }
El *whole(El &e) { El *q = &e; while (q && (q->tag == "#anon" || q->tag == "#text" || q->tag.starts_with("::"))) q = q->parent; return q; }
El *stackAt(El &e, Pt2 p);
El *solidAt(El &e, Pt2 p);
El *linesAt(El &e, Pt2 p, El *only) {
  if (e.line.empty()) return nullptr;
  Spot o = at(e);
  o.y -= e.scroll;
  for (size_t i = e.line.size(); i--;) {
    const Piece &q = e.line[i];
    if (only && !q.el->inside(only)) continue;
    if (!q.run) { if (!lifted(*q.el)) if (El *f = solidAt(*q.el, p)) return f; continue; }
    El *t = q.el->parent;
    bool lift = false;
    for (El *u = t; u && u != &e && u != only; u = u->parent) if (u->now && u->tag != "#anon" && !u->boxed && lifted(*u)) lift = true;
    if (lift || !t || !t->now || !takes(*t)) continue;
    const Metrics m = metrics(q.el->f());
    if (p.x >= o.x + q.x && p.x < o.x + q.x + q.w && p.y >= o.y + q.base - m.asc && p.y < o.y + q.base + m.desc) return whole(*t);
  }
  const std::function<El *(El &)> marks = [&](El &k) -> El * { // 줄 안 요소의 상자
    if (k.isText() || !alive(k) || k.boxed || !k.shown || (&k != only && lifted(k))) return nullptr;
    for (size_t i = k.kids.size(); i--;) if (El *f = marks(*k.kids[i])) return f;
    if (takes(k)) for (const Rect &b : k.boxes) if (Rect{o.x + b.x, o.y + b.y, b.w, b.h}.has(p.x, p.y)) return whole(k);
    return nullptr;
  };
  if (only) return marks(*only);
  for (size_t i = e.kids.size(); i--;) if (El *f = marks(*e.kids[i])) return f;
  return nullptr;
}
El *flowAt(El &e, Pt2 p) {
  if (clips(e) && e.boxed && !within(e, p)) return nullptr;
  if (El *f = linesAt(e, p, nullptr)) return f;
  if (e.tag == "svg") return nullptr;
  vector<El *> list;
  const std::function<void(El &)> each = [&](El &q) { kidsOf(q, [&](El &k) { if (!alive(k)) return; if (k.f().disp == Disp::contents) return each(k); if (!lifted(k) && k.boxed && !inlineBox(k, q)) list.push_back(&k); }); };
  each(e);
  for (size_t i = list.size(); i--;) if (El *f = solidAt(*list[i], p)) return f;
  return nullptr;
}
El *solidAt(El &e, Pt2 p) {
  if (!e.shown) return nullptr;
  if (El *f = flowAt(e, p)) return f;
  return e.boxed && takes(e) && within2(e, p) ? whole(e) : nullptr;
}
El *ownAt(El &e, Pt2 p) {
  if (e.boxed) return solidAt(e, p);
  return e.op ? linesAt(*e.op, p, &e) : nullptr;
}
El *layAt(El &k, El &root, Pt2 p) {
  if (!k.shown) return nullptr;
  for (El *q = k.op; q && q->inside(&root); q = q->op) { if (clips(*q) && !within(*q, p)) return nullptr; if (q == &root) break; }
  return heap(k) ? stackAt(k, p) : ownAt(k, p);
}
El *stackAt(El &e, Pt2 p) {
  if (!e.shown) return nullptr;
  if (warped(e)) { // 화면의 점을 요소의 자리로 되돌린다
    const Spot o = at(e);
    const auto m = flat(e);
    const double d = m[0] * m[3] - m[1] * m[2], x = p.x - o.x - m[4], y = p.y - o.y - m[5];
    if (std::fabs(d) < 1e-9) return nullptr;
    p = {o.x + (m[3] * x - m[2] * y) / d, o.y + (m[0] * y - m[1] * x) / d};
  }
  if (!e.l().clip.empty() && !within2(e, p)) return nullptr;
  vector<Lay> up;
  if (e.tag != "svg") collect(e, up);
  std::stable_sort(up.begin(), up.end(), [](const Lay &a, const Lay &b) { return a.z < b.z; });
  size_t i = up.size();
  for (; i && up[i - 1].z >= 0; i--) if (El *f = layAt(*up[i - 1].e, e, p)) return f;
  if (El *f = e.boxed ? flowAt(e, p) : e.op ? linesAt(*e.op, p, &e) : nullptr) return f;
  for (; i; i--) if (El *f = layAt(*up[i - 1].e, e, p)) return f;
  return e.boxed && takes(e) && within2(e, p) ? whole(e) : nullptr;
}
} // namespace
El *pick(double x, double y) { settle(); return stackAt(*doc.html, {x, y}); }

// ------------------------------------------------ 알리기
static bool hears(const string &type, bool first, Event &ev) {
  for (size_t i = 0; i < ears.size() && !ev.halted; i++) if (ears[i].first == first && ears[i].type == type) { const Hear f = ears[i].f; f(ev); }
  return !ev.halted;
}
int listen(string_view type, Hear f, bool first) { ears.push_back({nextId, string(type), std::move(f), first}); return nextId++; }
void unlisten(int id) { std::erase_if(ears, [&](const Ear &e) { return e.id == id; }); }
bool fire(El *e, Event &ev) {
  if (!ev.target) ev.target = e;
  vector<ElP> path; // 듣는 동안 지워져도 살아 있게
  for (El *q = e; q; q = q->parent) path.push_back(q->shared_from_this());
  if (ev.type == "click") for (const ElP &q : path) if (q->disabled) return false;
  const auto tellJs = [&](El *at, int where, bool capture) { if (heard && !ev.stopped && !ev.halted) ev.at = at, heard(at, where, ev, capture); };
  tellJs(nullptr, 2, true), tellJs(nullptr, 1, true);
  for (size_t i = path.size(); i--;) tellJs(path[i].get(), 0, true);
  for (const ElP &q : path) tellJs(q.get(), 0, false);
  tellJs(nullptr, 1, false), tellJs(nullptr, 2, false);
  ev.at = nullptr;
  if (!ev.stopped && !ev.halted) hears(ev.type, false, ev);
  return !ev.prevented;
}
void shout(Event &ev) { if (heard) heard(nullptr, 2, ev, true), heard(nullptr, 2, ev, false); hears(ev.type, false, ev); }
static void tellWith(El &e, Event &ev) {
  ev.target = ev.at = &e;
  const ElP hold = e.shared_from_this();
  if (heard) heard(&e, 0, ev, false);
  for (size_t i = 0; i < e.ears.size(); i++) if (e.ears[i].first == ev.type) { const Hear f = e.ears[i].second; f(ev); }
}
void tell(El &e, const char *type, double x, double y) { Event ev; ev.type = type, ev.x = x, ev.y = y, tellWith(e, ev); }

// ------------------------------------------------ 마우스
namespace {
struct { double x = -1, y = -1; int held = 0; bool in = false; vector<ElP> hot; ElP down, range, bar, drag, over; double grab = 0, px = 0, py = 0; bool dragging = false, welcome = false; bool text = false; string cur = "auto"; } M;
ElP lock(El *e) { return e ? e->shared_from_this() : nullptr; }
Event event(const char *type, int button = 0) { Event e; e.type = type, e.x = M.x, e.y = M.y, e.button = button, e.buttons = M.held, e.shift = GetKeyState(VK_SHIFT) < 0, e.ctrl = GetKeyState(VK_CONTROL) < 0, e.alt = GetKeyState(VK_MENU) < 0; return e; }
bool Rules_hovers(const El &e) { return Rules::hovers(e); }
void rehover(El *t, bool pointer) {
  vector<ElP> now;
  for (El *q = t; q; q = q->parent) now.push_back(q->shared_from_this());
  if (now == M.hot) return;
  const auto old = std::move(M.hot);
  M.hot = now;
  if (pointer) { // 번지는 것: pointerout, pointerover
    const ElP a = old.empty() ? nullptr : old[0], b = now.empty() ? nullptr : now[0];
    if (a) { Event ev = event("pointerout"); ev.other = b.get(), fire(a.get(), ev); }
    if (b) { Event ev = event("pointerover"); ev.other = a.get(), fire(b.get(), ev); }
  }
  const auto in = [](const vector<ElP> &v, const ElP &e) { return std::find(v.begin(), v.end(), e) != v.end(); };
  for (const ElP &e : old) if (!in(now, e)) { e->hover = false; if (Rules_hovers(*e)) e->touch(); if (pointer) for (const char *n : {"pointerleave", "mouseleave"}) { Event ev = event(n); ev.other = t, tellWith(*e, ev); } }
  for (size_t i = now.size(); i--;) if (!in(old, now[i])) { now[i]->hover = true; if (Rules_hovers(*now[i])) now[i]->touch(); if (pointer) for (const char *n : {"pointerenter", "mouseenter"}) { Event ev = event(n); tellWith(*now[i], ev); } }
}
void unpress() { if (!M.down) return; for (El *q = M.down.get(); q; q = q->parent) if (q->active) { q->active = false; if (Rules::hovers(*q)) q->touch(); } M.down = nullptr; }
void drop(bool take) { // 끌던 것을 놓는다
  if (!M.dragging) return;
  M.dragging = false;
  const ElP from = std::move(M.drag), to = std::move(M.over);
  M.drag = M.over = nullptr;
  if (take && M.welcome && to) { Event e = event("drop"); fire(to.get(), e); }
  Event e = event("dragend");
  if (from) fire(from.get(), e);
}

// 굴림
double most(const El &e) { return std::max(0.0, e.inH - (e.h - e.bor[0] - e.bor[2])); }
struct Glide { std::weak_ptr<El> e; double to; };
vector<Glide> glides;
void scrollTo(El &e, double y) {
  y = clampd(y, 0, most(e));
  if (std::fabs(y - e.scroll) < 1e-3) return;
  e.scroll = y, stain(inkOf(e));
}
Rect railOf(const El &e) { const Spot p = at(e); return {p.x + e.w - e.bor[1] - e.barW, p.y + e.bor[0], e.barW, e.h - e.bor[0] - e.bor[2]}; }
double thumbOf(const El &e, const Rect &t) { return std::max(17.0, (t.h - 24) * t.h / e.inH); }

// 글 칸
struct { int a = -1, b = -1; } made; // 짓고 있는 한글이 놓인 곳
double startOf(const El &e, const Shaped &s) { const Rect in = innerOf(e); return in.x + (e.f().align == 1 ? std::max(0.0, (in.w - s.w) / 2) : 0) - e.scroll; }
double caretX(const Shaped &s, int at) { for (const auto &[i, x] : s.stops) if ((int)i >= at) return x; return s.w; }
int nearest(const El &e, double x) {
  if (e.value.empty()) return 0;
  const auto s = written(e);
  x -= startOf(e, *s);
  int best = (int)e.value.size();
  double d = std::fabs(s->w - x);
  for (const auto &[i, q] : s->stops) if (const double k = std::fabs(q - x); k < d) d = k, best = (int)i;
  return best;
}
void showCaret(El &e) { // 글자 막대가 칸 밖으로 나가면 글을 민다
  doc.blink = true;
  const auto s = written(e);
  const double w = innerOf(e).w, x = caretX(*s, doc.pickB);
  if (s->w <= w) e.scroll = 0; else e.scroll = clampd(e.scroll, std::max(0.0, x - w + 2), std::min(x, s->w - w + 2));
  e.paint();
}
double gripOf(const El &e) { const ElP &p = e.parts[1]; if (!p || !p->now) return 16; const double v = p->f().w.at(100); return v == v ? v : 16; }
void slide(El &e, double x) { // 막대를 끈다
  const Rect in = innerOf(e);
  const double lo = atof(e.attr("min").c_str()), hi = e.attr("max").empty() ? 100 : atof(e.attr("max").c_str()), step = e.attr("step").empty() ? 1 : atof(e.attr("step").c_str());
  const double v = clampd(lo + jround(clampd((x - in.x - gripOf(e) / 2) / std::max(1.0, in.w - gripOf(e))) * (hi - lo) / step) * step, lo, hi);
  char b[32];
  snprintf(b, sizeof b, "%.6g", v);
  if (e.value == b) return;
  e.value = b, e.paint();
  Event ev = event("input");
  fire(&e, ev);
}
bool texty(const El &e) { return e.edit || (e.tag == "input" && e.attr("type") != "range" && e.attr("type") != "checkbox"); }
bool plain(const El &e) { return e.attr("type") == "password" || e.hasAttr("data-plain"); }
size_t units(string_view s) { size_t n = 0; for (size_t i = 0; i < s.size();) n += decode(s, i) >= 0x10000 ? 2 : 1; return n; }
void insert(El &e, const string &s, bool making) { // 고른 곳을 s 로 바꾼다
  int a = std::min(doc.pickA, doc.pickB), b = std::max(doc.pickA, doc.pickB);
  if (made.a >= 0) a = made.a, b = made.b;
  a = std::min<int>(a, (int)e.value.size()), b = std::min<int>(b, (int)e.value.size());
  string put = s;
  if (plain(e)) std::erase_if(put, [](char c) { return c <= 32 || c > 126; }); // 아이디와 비밀번호에는 영문과 숫자, 기호만
  if (const int cap = atoi(e.attr("maxlength").c_str()); cap > 0) while (!put.empty() && units(e.value) - units(string_view(e.value).substr(a, b - a)) + units(put) > (size_t)cap) { size_t i = put.size() - 1; while (i && ((u8)put[i] & 0xC0) == 0x80) i--; put.resize(i); }
  e.value = e.value.substr(0, a) + put + e.value.substr(b);
  if (e.edit) e.say(e.value), settle();
  doc.pickA = doc.pickB = a + (int)put.size();
  if (making && !put.empty()) made = {a, a + (int)put.size()}; else made = {-1, -1};
  if (e.f().fitText) e.fresh = true, e.stir(), settle(); // 글을 따라 넓어지는 칸
  showCaret(e);
  Event ev = event("input");
  fire(&e, ev);
}
string narrow(const std::wstring &w) { string s(WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), (int)s.size(), nullptr, nullptr); return s; }
std::wstring widen(const string &s) { std::wstring w(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), (int)w.size()); return w; }
int step(const string &s, int i, int by) { i += by; while (i > 0 && i < (int)s.size() && ((u8)s[i] & 0xC0) == 0x80) i += by; return std::clamp(i, 0, (int)s.size()); }
string was; // 글 칸에 들어올 때의 값
} // namespace

double mouseX() { return M.x; }
double mouseY() { return M.y; }
int buttons() { return M.held; }
const string &cursor() { return M.cur; }
void focus(El *e, bool ring) {
  if (doc.focus == e) return;
  if (El *old = doc.focus) {
    doc.focus = nullptr, made = {-1, -1}, old->focus = old->ring = false, old->touch(), old->paint();
    const ElP hold = old->shared_from_this();
    if (texty(*old)) { old->scroll = 0; if (old->value != was) { Event c = event("change"); fire(old, c); } }
    tell(*old, "blur");
    { Event ev = event("focusout"); ev.other = e, fire(old, ev); }
  }
  if (!e || e->disabled) return;
  doc.focus = e, e->focus = true, e->ring = ring || texty(*e), e->touch(), e->paint();
  if (e->edit) e->value = e->words();
  if (texty(*e)) was = e->value, doc.pickA = doc.pickB = (int)e->value.size(), doc.blink = true;
  const ElP hold = e->shared_from_this();
  tell(*e, "focus");
  Event ev = event("focusin");
  fire(e, ev);
}
void pickAll(El &e) { focus(&e), doc.pickA = 0, doc.pickB = (int)e.value.size(), e.paint(); }
void put(El &e, string_view v) { if (e.value == v) return; e.value = v; if (doc.focus == &e) doc.pickA = doc.pickB = (int)e.value.size(), made = {-1, -1}; e.scroll = 0, e.fresh = true, e.stir(), e.paint(); }

void moved(double x, double y, double dx, double dy) {
  M.x = x, M.y = y, M.in = true;
  if (M.range) return slide(*M.range, x);
  if (M.bar) { const Rect t = railOf(*M.bar); const double room = t.h - 24 - thumbOf(*M.bar, t); return scrollTo(*M.bar, room > 0 ? (y - M.grab - t.y - 12) / room * most(*M.bar) : 0); }
  if (M.text && doc.focus) { doc.pickB = nearest(*doc.focus, x), showCaret(*doc.focus); return; }
  if (M.drag && !M.dragging && (M.held & 1) && hypot(x - M.px, y - M.py) > 4) { // 끌기 (draggable)
    Event ev = event("dragstart");
    ev.x = M.px, ev.y = M.py;
    if (!fire(M.drag.get(), ev)) M.drag = nullptr;
    else { M.dragging = true, M.welcome = false, unpress(); Event c = event("pointercancel"); fire(M.drag.get(), c); }
  }
  if (M.dragging) {
    Event g = event("drag");
    fire(M.drag.get(), g);
    M.over = lock(pick(x, y));
    Event ev = event("dragover");
    M.welcome = M.over && !fire(M.over.get(), ev);
    return;
  }
  El *t = pick(x, y);
  rehover(t, true);
  if (!t) return;
  ElP hold = lock(t);
  for (const char *n : {"pointermove", "mousemove"}) { Event ev = event(n); ev.dx = dx, ev.dy = dy, fire(t, ev); }
}
static El *barAt(El *t, double x, double y) { for (El *q = t; q; q = q->parent) if (q->barW > 0 && railOf(*q).has(x, y)) return q; return nullptr; }
void pressed(int b, double x, double y, int clicks) {
  M.x = x, M.y = y, M.held |= b == 0 ? 1 : b == 2 ? 2 : 4;
  Event ev = event("pointerdown", b);
  ev.clicks = clicks;
  const ElP t = lock(pick(x, y));
  if (!t) return;
  rehover(t.get(), true);
  if (b == 0) if (El *q = barAt(t.get(), x, y)) { // 굴림 막대
    const Rect r = railOf(*q);
    const double room = r.h - 24 - thumbOf(*q, r), top = r.y + 12 + room * (most(*q) > 0 ? q->scroll / most(*q) : 0);
    std::erase_if(glides, [&](const Glide &g) { return g.e.lock().get() == q; });
    if (y >= top && y < top + thumbOf(*q, r)) M.bar = lock(q), M.grab = y - top; else glides.push_back({q->weak_from_this(), clampd(q->scroll + (y < top ? -0.875 : 0.875) * r.h, 0, most(*q))});
    return;
  }
  if (b == 0) {
    unpress(), M.down = t, M.px = x, M.py = y, M.drag = nullptr;
    for (El *q = t.get(); q; q = q->parent) { q->active = true; if (Rules::hovers(*q)) q->touch(); }
    for (El *q = t.get(); q; q = q->parent) if (q->tag != "#text" && q->attr("draggable") == "true") { M.drag = lock(q); break; }
  }
  fire(t.get(), ev);
  Event md = event("mousedown", b);
  md.clicks = clicks;
  const bool ok = fire(t.get(), md);
  if (b != 0) return;
  El *f = t->up("input");
  if (!f) for (El *q = t.get(); q; q = q->parent) if (q->edit) { f = q; break; }
  if (ok) { El *b2 = f ? f : t->up("button, [tabindex]"); focus(b2 && !b2->disabled ? b2 : nullptr); }
  if (!f || f->disabled || doc.focus != f) return;
  if (f->attr("type") == "range") M.range = lock(f), slide(*f, x);
  else if (texty(*f)) { if (clicks > 1) doc.pickA = 0, doc.pickB = (int)f->value.size(); else doc.pickA = doc.pickB = nearest(*f, x), M.text = true; showCaret(*f); }
}
void released(int b, double x, double y) {
  M.x = x, M.y = y, M.held &= ~(b == 0 ? 1 : b == 2 ? 2 : 4);
  if (b == 0) {
    M.text = false;
    if (M.dragging) return drop(true);
    M.drag = nullptr;
    if (M.bar) { M.bar = nullptr; return; }
    if (M.range) { const ElP r = std::move(M.range); M.range = nullptr; Event c = event("change"); fire(r.get(), c); }
  }
  Event ev = event("pointerup", b);
  const ElP t = lock(pick(x, y)), d = M.down;
  if (b == 0) unpress();
  if (!t) return;
  fire(t.get(), ev);
  { Event mu = event("mouseup", b); fire(t.get(), mu); }
  if (b == 2) { Event c = event("contextmenu", 2); fire(t.get(), c); }
  if (b != 0 || !d) return;
  El *both = d.get(); // 누른 곳과 뗀 곳을 함께 품은 요소를 누른 것이다
  while (both && !t->inside(both)) both = both->parent;
  if (!both || !both->inside(doc.html.get())) return;
  Event c = event("click");
  if (!fire(both, c)) return;
  if (El *f = both->up("input"); f && f->attr("type") == "checkbox" && !f->disabled) { f->checked = !f->checked, f->touch(), f->paint(); Event q = event("change"); fire(f, q); }
}
void turned(double delta) {
  const ElP t = lock(pick(M.x, M.y));
  Event ev = event("wheel");
  ev.wheel = delta;
  if (t && !fire(t.get(), ev)) return;
  for (El *q = t.get(); q; q = q->parent) {
    if (q->f().ovY != 2 || most(*q) <= 0) continue;
    double from = q->scroll;
    for (const Glide &g : glides) if (g.e.lock().get() == q) from = g.to;
    const double to = clampd(from + delta, 0, most(*q));
    if (to == from) continue;
    std::erase_if(glides, [&](const Glide &g) { return g.e.lock().get() == q; });
    glides.push_back({q->weak_from_this(), to});
    return;
  }
}
void away() {
  drop(false), M.drag = nullptr;
  if (M.held && M.hot.size()) { const ElP t = M.hot[0]; Event ev = event("pointercancel"); fire(t.get(), ev); }
  M.in = false, M.held = 0, M.text = false, M.range = M.bar = nullptr, unpress(), rehover(nullptr, true);
}

bool dragging() { return M.dragging; }

// ------------------------------------------------ 글 넣기
bool writing() { return doc.focus && texty(*doc.focus); }
bool hangul() { return writing() && !plain(*doc.focus); }
bool caret(double &x, double &y, double &h) {
  if (!writing()) return false;
  const El &e = *doc.focus;
  const auto s = written(e);
  const Rect in = innerOf(e);
  x = startOf(e, *s) + caretX(*s, doc.pickB), y = in.y, h = in.h;
  return true;
}
void typed(const std::wstring &w) { if (!writing()) return; std::wstring s; for (const wchar_t c : w) if (c >= 32 && c != 127) s += c; if (!s.empty() || made.a >= 0) insert(*doc.focus, narrow(s), false); }
void composed(const std::wstring &w) { if (writing()) insert(*doc.focus, narrow(w), true); }
string clipboard() {
  string s;
  if (!OpenClipboard((HWND)window)) return s;
  if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (const wchar_t *p = (const wchar_t *)GlobalLock(h)) s = narrow(p), GlobalUnlock(h);
  CloseClipboard();
  return s;
}
bool clipboard(const string &s) {
  const std::wstring w = widen(s);
  if (!OpenClipboard((HWND)window)) return false;
  EmptyClipboard();
  HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * 2);
  memcpy(GlobalLock(h), w.c_str(), (w.size() + 1) * 2), GlobalUnlock(h);
  const bool ok = SetClipboardData(CF_UNICODETEXT, h) != nullptr;
  CloseClipboard();
  return ok;
}
static void collectStops(El &e, vector<El *> &out) { for (const ElP &k : e.kids) if (!k->isText() && k->shown) { if ((k->tag == "button" || k->tag == "input" || k->attr("tabindex") == "0") && !k->disabled && k->l().visible) out.push_back(k.get()); collectStops(*k, out); } }
bool keyed(bool down, const string &code, bool repeat, bool shift, bool ctrl, bool alt) {
  Event ev = event(down ? "keydown" : "keyup");
  ev.code = code, ev.repeat = repeat, ev.shift = shift, ev.ctrl = ctrl, ev.alt = alt, ev.making = made.a >= 0;
  ev.key = code == "NumpadEnter" ? "Enter" : code == "Space" ? " " : code.size() == 4 && code.starts_with("Key") ? string(1, shift ? code[3] : (char)(code[3] + 32)) : code.size() == 6 && code.starts_with("Digit") ? code.substr(5) : code.size() == 7 && code.starts_with("Numpad") ? code.substr(6) : code == "Slash" ? (shift ? "?" : "/") : code == "Minus" ? "-" : code == "Equal" ? (shift ? "+" : "=") : code;
  if (M.dragging && down && code == "Escape") { drop(false); return true; }
  const ElP t = lock(doc.focus ? doc.focus : doc.body.get());
  if (!fire(t.get(), ev)) return false;
  if (!down) return true;
  if (code == "Tab") { // 다음 단추로
    vector<El *> v;
    El *box = doc.body.get();
    collectStops(*box, v);
    if (v.empty()) return true;
    const auto i = std::find(v.begin(), v.end(), doc.focus);
    const int n = (int)v.size(), k = i == v.end() ? (shift ? n - 1 : 0) : ((int)(i - v.begin()) + (shift ? n - 1 : 1)) % n;
    El *to = v[k];
    focus(to, true);
    if (texty(*to)) doc.pickA = 0, doc.pickB = (int)to->value.size();
    return true;
  }
  El *f = doc.focus;
  if (!f) return true;
  if (f->tag != "input") { if (!repeat && (code == "Enter" || code == "Space")) { Event c = event("click"); fire(f, c); } return true; }
  if (f->attr("type") == "checkbox") { if (code == "Space" && !repeat) { f->checked = !f->checked, f->touch(), f->paint(); Event q = event("change"); fire(f, q); } return true; }
  if (!texty(*f)) return true;
  string &v = f->value;
  const int a = std::min(doc.pickA, doc.pickB), b = std::max(doc.pickA, doc.pickB);
  const auto go = [&](int to) { doc.pickB = to; if (!shift) doc.pickA = to; showCaret(*f); };
  if (ctrl) {
    if (code == "KeyA") doc.pickA = 0, doc.pickB = (int)v.size(), f->paint();
    else if ((code == "KeyC" || code == "KeyX") && a != b) { clipboard(v.substr(a, b - a)); if (code == "KeyX") insert(*f, "", false); }
    else if (code == "KeyV") { string s = clipboard(); std::erase_if(s, [](char c) { return c == '\r' || c == '\n'; }); insert(*f, s, false); }
    return true;
  }
  if (code == "ArrowLeft") go(!shift && a != b ? a : step(v, doc.pickB, -1));
  else if (code == "ArrowRight") go(!shift && a != b ? b : step(v, doc.pickB, 1));
  else if (code == "Home" || code == "ArrowUp") go(0);
  else if (code == "End" || code == "ArrowDown") go((int)v.size());
  else if (code == "Backspace") { if (a == b) doc.pickA = step(v, b, -1), doc.pickB = b; if (doc.pickA != doc.pickB) insert(*f, "", false); }
  else if (code == "Delete") { if (a == b) doc.pickA = a, doc.pickB = step(v, a, 1); if (doc.pickA != doc.pickB) insert(*f, "", false); }
  return true;
}

// ------------------------------------------------ 타이머
namespace {
struct Timer { int id; double at, gap; std::function<void()> f; };
vector<Timer> timers;
vector<std::function<void()>> nexts;
double lastPulse = 0, blinkAt = 0;
} // namespace
double upcoming() { double t = nexts.empty() ? 1e18 : 0; for (const Timer &q : timers) t = std::min(t, q.at); return t; }
bool gliding() { return !glides.empty(); }
int after(double ms, std::function<void()> f) { timers.push_back({nextId, nowMs() + std::max(0.0, ms), 0, std::move(f)}); return nextId++; }
int every(double ms, std::function<void()> f) { timers.push_back({nextId, nowMs() + ms, ms, std::move(f)}); return nextId++; }
void cancel(int id) { std::erase_if(timers, [&](const Timer &t) { return t.id == id; }); }
void soon(std::function<void()> f) { nexts.push_back(std::move(f)); }
void pulse(double now) {
  const double dt = std::min(0.1, (now - lastPulse) / 1000);
  lastPulse = now;
  for (int n = 0; n < 200; n++) { // 때가 된 것을 이른 것부터
    int best = -1;
    for (int i = 0; i < (int)timers.size(); i++) if (timers[i].at <= now && (best < 0 || timers[i].at < timers[best].at || (timers[i].at == timers[best].at && timers[i].id < timers[best].id))) best = i;
    if (best < 0) break;
    const auto f = timers[best].f;
    if (timers[best].gap > 0) timers[best].at = std::max(timers[best].at + timers[best].gap, now + 1); else timers.erase(timers.begin() + best);
    f();
  }
  const auto list = std::move(nexts);
  nexts.clear();
  for (const auto &f : list) f();
  for (size_t i = 0; i < glides.size();) {
    const ElP e = glides[i].e.lock();
    const double to = glides[i].to;
    if (!e || !e->shown) { glides.erase(glides.begin() + i); continue; }
    const double y = mix(e->scroll, to, 1 - exp(-dt * 16));
    scrollTo(*e, std::fabs(y - to) < 0.5 ? to : y);
    if (std::fabs(e->scroll - to) < 0.5 || (to > most(*e) && e->scroll >= most(*e) - 0.5)) glides.erase(glides.begin() + i); else i++;
  }
  if (writing() && now - blinkAt > 530) blinkAt = now, doc.blink = !doc.blink, doc.focus->paint();
  if (!M.in) { M.cur = "auto"; return; }
  if (!M.range && !M.bar && !M.text) rehover(pick(M.x, M.y), false); // 화면이 바뀌어 마우스 아래의 것이 달라졌는지
  M.cur = M.hot.empty() ? "auto" : M.hot[0]->l().cursor;
}
} // namespace Ui
