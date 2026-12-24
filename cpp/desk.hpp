// 테이블 왼쪽에 놓인 것들: 공용 원판(wheel.hpp), 보유 구슬 받침, 구슬 주머니. 판과 같은 카메라로 그린다.
// 누르는 단추는 HTML 그대로다. 여기서 화면 자리를 알려 주면 src/desk3d.js 가 단추를 그 자리에 붙인다.
#pragma once
#include "hall.hpp"
#include "wheel.hpp"
#include "desk_shaders.hpp"

namespace desk {
using wh::Cam;
constexpr float DESK_X = -8.65f;
/** 놓인 자리와 배율. 그림자(hall_shaders.hpp 의 TABLE_FS)도 같은 자리를 쓴다 */
constexpr float WHEEL_K = 2.10f, TRAY_K = 1.63f, BAG_K = .97f;
static const V3 WHEEL_AT = {DESK_X, TAB_Y + .2325f * WHEEL_K, -2.20f}, TRAY_AT = {DESK_X, TAB_Y + .170f * TRAY_K, 1.36f}, BAG_AT = {DESK_X, TAB_Y, 3.52f};
constexpr int HAND = 6;
constexpr float PITCH = .509f, SOCK_Z = .118f; // 받침의 홈 간격, 앞뒤 자리 (WH_FS 의 재질 12 와 같은 값)
static bool on = false;
static Model mTray, mDish, mBag;
static wh::Prog pBag;

// ---------------------------------------------------------------- 도형
/** 모서리를 자른 네모의 둘레를 따라 옆면을 두른다. p = 바깥으로 나온 폭, 높이 */
inline void skirt(Builder& b, float X, float Z, float C, float zc, const V2* p, const float* mat, int n) {
  auto at = [&](int i, V2 q) -> V3 {
    float x = X + q.x, z = Z + q.x, c = C + q.x * .586f;
    const V2 o[8] = {{x - c, -z}, {x, c - z}, {x, z - c}, {x - c, z}, {c - x, z}, {-x, z - c}, {-x, c - z}, {c - x, -z}};
    return {o[i & 7].x, q.y, o[i & 7].y + zc};
  };
  for (int k = 0; k < n - 1; k++)
    for (int i = 0; i < 8; i++) {
      V3 a = at(i, p[k]), c = at(i + 1, p[k]), d = at(i, p[k + 1]), e = at(i + 1, p[k + 1]);
      V3 u = norm(cross(c - a, d - a));
      if (dot(u, V3{a.x + c.x, .4f, a.z + c.z - 2 * zc}) < 0) u = u * -1.f;
      int s = b.m.nv;
      float L = len(c - a);
      b.vtx(a, 0, 0, mat[k], 9, 1, u), b.vtx(c, L, 0, mat[k], 9, 1, u), b.vtx(d, 0, 1, mat[k], 9, 1, u), b.vtx(e, L, 1, mat[k], 9, 1, u);
      b.quad(s, s + 1, s + 3, s + 2);
    }
}
/** 보유 구슬 받침: 칠을 올린 흑단 판, 금테, 구슬이 앉는 그릇 여섯 */
inline void buildTray(Builder& b) {
  constexpr float X = 1.585f, Z = .475f, C = .09f, ZC = -.025f;
  int s = b.vtx({0, 0, ZC}, 0, 0, wh::W_TRAY, 9, 1, {0, 1, 0});
  const V2 o[8] = {{X - C, -Z}, {X, C - Z}, {X, Z - C}, {X - C, Z}, {C - X, Z}, {-X, Z - C}, {-X, C - Z}, {C - X, -Z}};
  for (V2 q : o) b.vtx({q.x, 0, q.y + ZC}, 0, 0, wh::W_TRAY, 9, 1, {0, 1, 0});
  for (int i = 0; i < 8; i++) b.tri(s, s + 1 + i, s + 1 + (i + 1) % 8);
  const V2 p[] = {{-.012f, -.004f}, {-.012f, .012f}, {.004f, .019f}, {.018f, .008f}, {.022f, -.014f}, {.014f, -.026f}, {.020f, -.118f}, {.040f, -.124f}, {.046f, -.142f}, {.040f, -.170f}};
  const float m[] = {wh::W_GOLD, wh::W_GOLD, wh::W_GOLD, wh::W_GOLD, wh::W_GOLD, wh::W_STONE, wh::W_GOLD, wh::W_GOLD, wh::W_GOLD};
  skirt(b, X, Z, C, ZC, p, m, 10);
  for (int i = 0; i < HAND; i++) {
    V3 c = {(i - 2.5f) * PITCH, 0, SOCK_Z};
    wh::torus(b, c + V3{0, .015f, 0}, wh::RING_R, .020f, wh::W_GOLD, 72, 14, (float)i, 1.15f);
    V2 q[14];
    for (int k = 0; k < 14; k++) { float t = k / 13.f; q[k] = {wh::BOWL_R * t, .010f - .135f * sqrtf(fmaxf(1 - t * t, 0))}; }
    q[0].x = .0005f;
    wh::bowl(b, c, q, 14, wh::W_BOWL, 48, (float)i, wh::BOWL_R);
  }
  for (int i = 0; i < 4; i++) { // 앞뒤 옆면의 별과 보석
    float sx = i & 1 ? 1.f : -1.f, sz = i & 2 ? 1.f : -1.f;
    b.octa({sx * 1.440f, .010f, ZC + sz * .315f - .02f}, {.034f, .024f, .034f}, wh::W_GEM);
    wh::torus(b, {sx * 1.440f, .006f, ZC + sz * .315f - .02f}, .043f, .009f, wh::W_GOLD, 28, 8);
  }
  b.star({0, -.070f, Z + ZC + .020f}, .16f, .052f, .026f, wh::W_GOLD, 0);
  for (float x : (const float[]){-.95f, .95f}) b.star({x, -.070f, Z + ZC + .020f}, .10f, .038f, .020f, wh::W_GOLD, 0);
}
/** 주머니가 앉은 두 단 접시와 앞의 명패 */
inline void buildDish(Builder& b) {
  auto stone = [&](const V2* p, int n) { int s = b.m.nv; wh::bowl(b, {0, 0, 0}, p, n, wh::W_STONE, 120, 9, 1); return s; };
  { V2 p[] = {{.001f, .118f}, {.60f, .118f}, {.82f, .118f}, {.93f, .118f}, {1.02f, .116f}};
    int s = stone(p, 5);
    for (int i = s; i < b.m.nv; i++) { float r = sqrtf(b.m.v[i].p.x * b.m.v[i].p.x + b.m.v[i].p.z * b.m.v[i].p.z); b.m.v[i].ao = mixf(.16f, 1.f, smooth(.74f, 1.02f, r)); } }
  wh::torus(b, {0, .110f, 0}, 1.022f, .018f, wh::W_GOLD, 140, 12);
  wh::ringPlate(b, 1.042f, 1.128f, .084f, wh::W_RUNE, 140, 2);
  wh::torus(b, {0, .080f, 0}, 1.140f, .015f, wh::W_GOLD, 140, 12);
  { V2 p[] = {{1.150f, .078f}, {1.200f, .070f}, {1.255f, .050f}}; stone(p, 3); }
  wh::torus(b, {0, .048f, 0}, 1.258f, .013f, wh::W_BEAD, 140, 8);
  { V2 p[] = {{1.268f, .040f}, {1.272f, .012f}, {1.285f, 0}}; wh::bowl(b, {0, 0, 0}, p, 3, wh::W_SIDE, 140, 9, 1.285f); }
  int s = b.m.nv;
  wh::plaque(b, 1.150f, .186f, .030f, .055f, wh::W_SIGN);
  wh::place(b, s, {0, .150f, 1.415f}, -.80f);
}
inline void buildBag(Builder& b) {
  { // 천
    constexpr int NU = 181, NV = 64;
    int s = b.m.nv;
    for (int j = 0; j < NV; j++)
      for (int i = 0; i < NU; i++) b.vtx({0, 0, 0}, (float)i / (NU - 1), (float)j / (NV - 1), 0);
    b.grid(s, NU, NV);
  }
  for (float h : (const float[]){-.022f, .026f}) { // 목을 두른 끈 두 줄
    int s = b.m.nv;
    for (int j = 0; j <= 10; j++)
      for (int i = 0; i <= 120; i++) b.vtx({0, 0, .034f}, (float)i / 120, 2 * PI * j / 10, 1, h);
    b.grid(s, 121, 11);
  }
  for (float side : (const float[]){-1.f, 1.f}) { // 앞으로 늘어진 끈과 술
    constexpr int NT = 40;
    int s = b.m.nv;
    for (int j = 0; j <= NT; j++)
      for (int i = 0; i <= 10; i++) {
        float t = (float)j / NT, u = fminf(t / .74f, 1), a = side * (.05f + .56f * sinf(u * PI * .5f) + .04f * sinf(u * 9)), v = mixf(.655f, .31f, u) - .085f * clampf((t - .74f) / .26f, 0, 1);
        float r = t < .70f ? .019f : t < .755f ? mixf(.019f, .044f, sinf((t - .70f) / .055f * PI)) : mixf(.022f, .052f, powf((t - .755f) / .245f, .7f));
        if (j == NT) r = .004f;
        b.vtx({a, v, r}, t, 2 * PI * i / 10, 3);
      }
    b.grid(s, 11, NT + 1);
  }
  // 목 앞의 금 고리와 보석
  int s = b.m.nv;
  wh::torus(b, {0, 0, 0}, .088f, .020f, 2, 40, 12);
  { V2 p[] = {{.001f, .012f}, {.05f, .010f}, {.088f, 0}}; wh::bowl(b, {0, 0, 0}, p, 3, 2, 32, 9, 1); }
  for (int i = s; i < b.m.nv; i++) b.m.v[i].edge = 0;
  wh::place(b, s, {0, .036f, .030f}, .86f);
  s = b.m.nv;
  b.octa({0, 0, 0}, {.066f, .060f, .066f}, 4);
  wh::place(b, s, {0, .050f, .042f}, .86f);
}

// ---------------------------------------------------------------- 상태
enum { H_SEL = 1, H_HOVER = 2, H_LOCK = 4, H_AWAY = 8 }; // 고름, 마우스를 올림, 지금은 못 씀, 자리를 비움 (끄는 중이거나 날아오는 중)
struct Held { int key = 0, type = -1, flags = 0; float x = 0, from = 0, move = 1, k = 0, drop = 0, vy = 0, sel = 0, hov = 0, lock = 0, away = 0; };
static Held hand[HAND], was[HAND];
static float bagOpen = 0, bagPress = 0, bagGlow = 0, dimTo[3] = {1, 1, 1}, dim[3] = {1, 1, 1}, bagHi = 0, bagHiTo = 0;
static int bagLeft = 0;

EXPORT(desk_hand_begin) void hand_begin() {
  memcpy(was, hand, sizeof hand);
  for (Held& h : hand) h = Held();
}
/** 받침의 slot 번째 홈에 놓인 구슬. key = 구슬마다 다른 번호 (자리를 옮기면 굴러간다). snap = 움직임 없이 */
EXPORT(desk_hand) void hand_put(int slot, int key, int type, int snap) {
  if (slot < 0 || slot >= HAND) return;
  Held& h = hand[slot];
  float x = (slot - 2.5f) * PITCH;
  for (const Held& w : was)
    if (w.key == key && w.type == type) {
      h = w;
      if (h.x != x) h.from = mixf(w.from, w.x, w.move), h.move = snap ? 1.f : 0.f, h.x = x;
      return;
    }
  h.key = key, h.type = type, h.x = h.from = x, h.k = snap ? 1.f : 0.f, h.drop = snap ? 0 : .42f;
}
EXPORT(desk_mark) void hand_mark(int slot, int flags) {
  Held& h = hand[slot];
  if ((h.flags & H_AWAY) && !(flags & H_AWAY)) h.k = 1, h.away = 0; // 날아온 구슬은 그 자리에 바로 놓인다
  h.flags = flags;
}
/** 주머니: 입구가 벌어진 정도, 눌린 정도, 안에서 새는 빛, 남은 구슬 수, 강조(마우스를 올림 / 뽑을 수 있음) */
EXPORT(desk_bag) void bag(float open, float press, float glow, int left, float hi) { bagOpen = open, bagPress = press, bagGlow = glow, bagLeft = left, bagHiTo = hi; }
/** 안내할 때 원판 / 받침 / 주머니를 어둡게 */
EXPORT(desk_dim) void set_dim(float wheel, float tray, float pouch) { dimTo[0] = wheel, dimTo[1] = tray, dimTo[2] = pouch; }

inline void warm() { wh::warm(), pBag.load(BAG_VS, BAG_FS); }
inline void init(int tile) {
  if (on) return;
  on = true;
  wh::unit = 9, wh::linear = 1, wh::ground = -.2318f;
  wh::init(tile);
  Builder b;
  buildTray(b), mTray.upload(b, 0);
  b = Builder(), buildDish(b), mDish.upload(b, 0);
  b = Builder(), buildBag(b), mBag.upload(b, 0);
  pBag.make(BAG_VS, BAG_FS);
}

static bool moving = false;
inline float ease(float v, float goal, float dt, float speed) {
  float n = v + (goal - v) * (1 - expf(-dt * speed));
  if (fabsf(goal - n) > .008f) { moving = true; return n; }
  return goal;
}
inline bool step(float dt) {
  moving = wh::step(dt);
  for (Held& h : hand) {
    if (h.type < 0) continue;
    if (h.move < 1) moving = true, h.move = fminf(1, h.move + dt / .34f);
    if (h.k < 1) moving = true, h.k = fminf(1, h.k + dt * 5);
    if (h.drop > 0 || h.vy) { moving = true, h.vy -= 7 * dt, h.drop += h.vy * dt; if (h.drop <= 0) h.drop = 0, h.vy = h.vy < -.5f ? -h.vy * .22f : 0; }
    h.sel = ease(h.sel, h.flags & H_SEL ? 1.f : 0.f, dt, 12), h.hov = ease(h.hov, h.flags & H_HOVER ? 1.f : 0.f, dt, 12);
    h.lock = ease(h.lock, h.flags & H_LOCK ? 1.f : 0.f, dt, 9), h.away = h.flags & H_AWAY ? 1.f : ease(h.away, 0, dt, 14);
  }
  for (int i = 0; i < 3; i++) dim[i] = ease(dim[i], dimTo[i], dt, 8);
  bagHi = ease(bagHi, bagHiTo, dt, 8);
  return moving;
}

// ---------------------------------------------------------------- 그리기
/** 주머니에 수북이 쌓인 구슬: 천과 봉우리 안에 공을 부어 쌓아 본 자리. 아래에서 위로. 겉에 보이는 것만 */
constexpr int HEAP = 19, LOW = 6;
constexpr float HEAP_R = .200f, HEAP_Y = .86f, HEAP_RE = .93f;
static const V3 PILE[HEAP] = {{.000f, 1.130f, .000f}, {.030f, 1.130f, .360f}, {.000f, 1.130f, -.330f}, {.360f, 1.130f, .000f}, {-.330f, 1.130f, .000f}, {-.360f, 1.130f, -.210f}, {.540f, 1.301f, -.146f}, {-.557f, 1.307f, -.060f}, {.321f, 1.310f, -.459f}, {-.151f, 1.313f, .539f}, {-.461f, 1.316f, .318f}, {.227f, 1.319f, .512f}, {-.391f, 1.322f, -.401f}, {-.050f, 1.325f, -.558f}, {.507f, 1.328f, .239f}, {-.177f, 1.518f, .200f}, {-.185f, 1.519f, -.181f}, {.197f, 1.527f, -.182f}, {.199f, 1.536f, .190f}};
static const int PILE_TYPE[HEAP] = {4, 9, 1, 12, 6, 10, 0, 3, 8, 7, 2, 11, 5, 6, 1, 9, 3, 0, 4};
constexpr float YAW = .62f; // 문장이 보는 사람 쪽을 향하게 몸을 돌린 각

inline void still(const wh::Prog& p) { glUniform4f(p.u[wh::U_Run], 0, 0, 0, -1), glUniform4f(p.u[wh::U_Ring], 0, 0, 0, 0), glUniform3f(p.u[wh::U_Glow], 0, 0, 0); }
inline void drawTray(const Cam& cam, const M4& I) {
  using namespace wh;
  float hole[HOLES][4] = {}, glow[HOLES][4] = {}, col[HOLES][4] = {}, x[HAND], y[HAND], show[HAND];
  for (int i = 0; i < HAND; i++) {
    const Held& h = hand[i];
    float e = h.move * h.move * (3 - 2 * h.move), home = (i - 2.5f) * PITCH;
    x[i] = mixf(h.from, h.x, e), show[i] = h.type < 0 ? 0 : h.k * (1 - h.away);
    y[i] = ORB_Y + h.drop + .20f * h.sel + .055f * h.hov * (1 - h.sel) + .16f * sinf(PI * h.move) * (h.move < 1) + .010f * h.sel * sinf(now * 3.2f);
    hole[i][0] = home, hole[i][1] = SOCK_Z, hole[i][3] = y[i];
    hole[i][2] = show[i] * (1 - .55f * clampf((y[i] - ORB_Y) * 4, 0, 1)) * (fabsf(x[i] - home) < .2f ? 1.f : 0.f);
    if (h.type >= 0) for (int k = 0; k < 3; k++) col[i][k] = tint[h.type][k] * (1 - .55f * h.lock);
    float g = 1.35f * h.sel + .30f * h.hov;
    glow[i][0] = 1, glow[i][1] = .5f, glow[i][2] = .1f, glow[i][3] = g;
  }
  hole[6][2] = 0, hole[6][3] = -9;
  wh::dim = dim[1];
  common(pMesh, cam, I), putHoles(pMesh, hole, glow, col), still(pMesh);
  mTray.draw(1);
  glEnable(GL_BLEND), common(pOrb, cam, I), glBindVertexArray(emptyVao);
  if (orbTex)
    for (int i = 0; i < HAND; i++) {
      const Held& h = hand[i];
      if (show[i] < .01f) continue;
      glUniform1f(pOrb.u[U_Gray], h.lock);
      const float* t = tint[h.type];
      sprite(0, {x[i], y[i], SOCK_Z}, ORB_R * (.7f + .3f * h.k), show[i], t[0] + .4f * h.sel, t[1] + .3f * h.sel, t[2] + .2f * h.sel, .30f * h.sel + .16f * h.hov, h.type);
    }
  glUniform1f(pOrb.u[U_Gray], 0);
  glDepthMask(0);
  for (int i = 0; i < HAND; i++)
    if (hand[i].sel > .01f) sprite(1, {x[i], y[i], SOCK_Z}, .42f, 1, 1.f, .60f, .20f, .34f * hand[i].sel);
  glDepthMask(1), glDisable(GL_BLEND);
}
/** 보일 구슬 수: 언제나 수북하게, 마지막 세 개부터는 남은 만큼만 */
inline int heapCount() { return bagLeft > 3 ? HEAP : bagLeft; }
inline void drawPouch(const Cam& cam, const M4& I) {
  using namespace wh;
  wh::dim = dim[2];
  common(pOrb, cam, I), glBindVertexArray(emptyVao), glEnable(GL_BLEND), glDepthMask(0);
  if (bagHi > .01f) sprite(1, {0, .02f, 0}, 2.0f, 1, 1.f, .56f, .20f, .20f * bagHi * (.8f + .2f * sinf(now * 2.8f)));
  glDepthMask(1), glDisable(GL_BLEND);
  float none[HOLES][4] = {};
  for (float(&h)[4] : none) h[3] = -9;
  common(pMesh, cam, I), putHoles(pMesh, none, none, none), still(pMesh);
  glUniform4f(pMesh.u[U_Ring], 0, 0, 0, .35f * bagHi);
  mDish.draw(1);
  common(pBag, cam, I);
  glUniform4f(pBag.u[U_Bag], bagOpen, bagPress, bagGlow, YAW);
  mBag.draw(1);
  if (!orbTex) return;
  common(pOrb, cam, I), glBindVertexArray(emptyVao), glEnable(GL_BLEND);
  // 수북한 구슬: 뒤에서 앞으로 그린다. 입구가 열리면 가운데가 갈라져 뽑히는 구슬이 나올 틈이 생긴다
  int n = heapCount(), ord[HEAP];
  float sink = n ? fminf(PILE[n - 1].y + HEAP_R + .02f - HEAP_Y - HEAP_RE, 0) : 0; // 몇 개 안 남으면 더미도 낮다
  V3 at[HEAP];
  for (int i = 0; i < n; i++) {
    const V3& p = PILE[i];
    float in = i < LOW ? 0.f : clampf(1.9f - sqrtf(p.x * p.x + p.z * p.z) * 3.6f, 0, 1), k = 1 + bagOpen * (.17f + .52f * in);
    at[i] = {p.x * k, p.y * (1 - .13f * bagPress) + bagOpen * (.05f * in - .03f) + .05f * fmaxf(-bagPress, 0) * (1 + sinf(i * 2.4f)), p.z * k};
    int j = i;
    for (float d = len(at[i] - cam.eye); j > 0 && len(at[ord[j - 1]] - cam.eye) < d; j--) ord[j] = ord[j - 1];
    ord[j] = i;
  }
  for (int k = 0; k < n; k++) {
    int i = ord[k];
    const float* t = tint[PILE_TYPE[i]];
    glUniform4f(pOrb.u[U_Heap], HEAP_Y + sink - .06f * bagOpen, HEAP_RE + .06f * bagOpen, .55f * sinf(i * 2.4f + .6f), 1);
    sprite(0, at[i], HEAP_R, 1, t[0] + bagGlow * .5f, t[1] + bagGlow * .3f, t[2] + bagGlow * .1f, .06f + .30f * bagGlow, PILE_TYPE[i]);
  }
  glUniform4f(pOrb.u[U_Heap], 0, 0, 0, 0);
  glDepthMask(0);
  sprite(1, {0, 1.50f, 0}, .95f, 1, 1.f, .56f, .22f, .10f + .05f * sinf(now * 1.7f) + .34f * bagGlow + .10f * bagHi);
  glDepthMask(1), glDisable(GL_BLEND);
}
inline void draw(const M4& VP, const M4& V, V3 eye) {
  M4 I = M4::zero();
  I.m[0] = I.m[5] = I.m[10] = I.m[15] = 1;
  wh::dim = dim[0];
  wh::draw(wh::camAt(VP, V, eye, WHEEL_AT, WHEEL_K));
  glDisable(GL_BLEND);
  drawTray(wh::camAt(VP, V, eye, TRAY_AT, TRAY_K), I);
  drawPouch(wh::camAt(VP, V, eye, BAG_AT, BAG_K), I);
  wh::dim = 1;
  glDepthMask(1), glEnable(GL_DEPTH_TEST), glDisable(GL_BLEND);
}

// ---------------------------------------------------------------- 화면 자리
/** 구슬 더미 가운데의 틈 (뽑히는 구슬이 솟고, 버린 구슬이 들어가는 곳) */
inline V3 gap(float a, float r) { return {sinf(a) * r, 1.46f * (1 - .13f * bagPress), cosf(a) * r}; }
constexpr int RIM = 41;
static float at[HAND * 3 + 12 + RIM * 2];
/** 캔버스에 대한 비율: 홈마다 x, y, 반지름(폭 기준) / 주머니와 접시를 두른 상자 x0, y0, x1, y1 / 구슬 더미의 틈 가운데 x, y, 구슬 하나의 반지름 / 명패 x0, y0, x1, y1 / 빈칸 / 틈의 앞쪽 가장자리 점들 */
inline float* places(const M4& VP, const M4& V, V3 eye) {
  using namespace wh;
  Cam t = camAt(VP, V, eye, TRAY_AT, TRAY_K), c = camAt(VP, V, eye, BAG_AT, BAG_K);
  V3 rt = {V.m[0], V.m[4], V.m[8]};
  for (int i = 0; i < HAND; i++) {
    V3 p = {(i - 2.5f) * PITCH, ORB_Y, SOCK_Z};
    V2 a = onScreen(t, p), b = onScreen(t, p + rt * ORB_R);
    at[i * 3] = a.x, at[i * 3 + 1] = a.y, at[i * 3 + 2] = b.x - a.x;
  }
  float* o = at + HAND * 3;
  o[0] = o[1] = 9, o[2] = o[3] = -9;
  auto box = [&](float* q, V3 p) { V2 s = onScreen(c, p); q[0] = fminf(q[0], s.x), q[1] = fminf(q[1], s.y), q[2] = fmaxf(q[2], s.x), q[3] = fmaxf(q[3], s.y); };
  for (int i = 0; i < 16; i++) { float a = i * PI / 8; box(o, {sinf(a) * 1.285f, .02f, cosf(a) * 1.285f}), box(o, {sinf(a) * .60f, 1.62f, cosf(a) * .60f}); }
  V2 m = onScreen(c, gap(0, 0)), n = onScreen(c, gap(0, 0) + rt * HEAP_R);
  o[4] = m.x, o[5] = m.y, o[6] = n.x - m.x;
  o[7] = o[8] = 9, o[9] = o[10] = -9;
  for (int i = 0; i < 4; i++) box(o + 7, {(i & 1 ? 1.f : -1.f) * 1.15f, .150f + (i & 2 ? .130f : -.130f), 1.415f + (i & 2 ? -.133f : .133f)});
  float az = atan2f(V.m[2], V.m[10]);
  for (int i = 0; i < RIM; i++) { V2 q = onScreen(c, gap(az + ((float)i / (RIM - 1) - .5f) * PI, .30f)); o[12 + i * 2] = q.x, o[13 + i * 2] = q.y; }
  return at;
}
} // namespace desk
