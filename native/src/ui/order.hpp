// 요소가 쌓이는 차례. 칠할 때(draw.cpp)와 마우스 아래의 요소를 찾을 때(input.cpp)가 함께 쓴다
#pragma once
#include "dom.hpp"

namespace Ui::Order {
struct Spot { double x = 0, y = 0; };
/** 변형 없이 잰 화면의 자리. 크롬처럼 64분의 1점 단위로 */
inline Spot at(const El &e) { Spot p; for (const El *q = &e; q; q = q->op) p.x += q->x, p.y += q->y - (q->op ? q->op->scroll : 0); return {floor(p.x * 64 + 0.05) / 64, floor(p.y * 64 + 0.05) / 64}; }
inline bool deepXf(const El &e) { for (const Xf &x : e.l().xf) if (x.k >= Xf::TurnX) return true; return false; }
inline bool item(const El &e) { return e.parent && e.parent->now && e.parent->f().disp >= Disp::flex && e.parent->f().disp <= Disp::inlineGrid; }
inline bool zed(const El &e) { return !e.l().zAuto && (e.f().pos != Pos::flow || item(e)); }
/** 쌓임 맥락을 만드는지 */
inline bool heap(const El &e) { const Look &l = e.l(); return zed(e) || l.opacity < 1 || warped(e) || !l.filter.empty() || !l.mask.empty() || !l.clip.empty() || l.screen || l.alone || l.persp || l.back || e.f().pos == Pos::fixed; }
inline bool lifted(const El &e) { return e.f().pos != Pos::flow || heap(e); }
inline bool clips(const El &e) { return e.f().ovX || e.f().ovY; }
inline bool alive(const El &k) { return k.now && k.gen != -1 && k.f().disp != Disp::none; }
template <class F> void kidsOf(El &e, F f) {
  if (e.before) f(*e.before);
  for (const ElP &k : e.kids) k->isText() ? (void)(k->anon && k->anon->shown ? f(*k->anon) : (void)0) : (void)f(*k);
  if (e.after) f(*e.after);
}
inline bool inlineBox(const El &k, const El &e) { for (const Piece &p : e.line) if (p.el == &k) return true; return false; }
struct Lay { El *e; int z; };
inline void collect(El &e, vector<Lay> &out) {
  kidsOf(e, [&](El &k) {
    if (!alive(k) || k.tag == "svg") { if (k.now && alive(k) && lifted(k)) out.push_back({&k, zed(k) ? k.l().z : 0}); return; }
    const bool up = k.f().disp != Disp::contents && lifted(k);
    if (up) out.push_back({&k, zed(k) ? k.l().z : 0});
    if (!up || !heap(k)) collect(k, out);
  });
}
} // namespace Ui::Order
