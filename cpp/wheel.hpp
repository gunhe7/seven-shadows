// SHADOWS 공용 원판의 몸: 금테를 두른 흑요석 원반, 구슬이 앉는 그릇 일곱 개, 구슬을 무는 발톱, 움직이지 않는 돌 받침.
// 게임 화면에서는 판 엔진(engine.cpp)이 테이블 위에 올려 그리고, 설명 화면에서는 wheel.cpp 가 혼자 그린다.
//
// 좌표: 원판 반지름 = 1, x 오른쪽 / y 위 / z 보는 사람 쪽. 12시는 -z. 칸 h 의 각도는 12시에서 시계 방향으로 h * 360/7 도.
#pragma once
#include <string.h>
#include "gl.hpp"
#include "math3d.hpp"
#include "mesh.hpp"
#include "render.hpp"
#include "hall_shaders.hpp" // 구운 잡음 그림 (TILE_FN, TILE_FS)
#include "wheel_shaders.hpp"

namespace wh {
enum Uni {
  U_VP, U_Turn, U_View, U_Eye, U_Key, U_D, U_Time, U_Sweep, U_Alpha, U_Run, U_Ring, U_Glow, U_Lit, U_Tag, U_Hub, U_Tex, U_Pos, U_A, U_B, U_Type, U_Tile, U_Lin, U_Sign, U_Dim, U_Gray, U_Bag, U_Heap, U_Hole, U_Hi = U_Hole + 7, U_Col = U_Hi + 7, U_COUNT = U_Col + 7
};
static const char* const UNAME[] = {"uVP", "uTurn", "uView", "uEye", "uKey", "uD", "uTime", "uSweep", "uAlpha", "uRun", "uRing", "uGlow", "uLit", "uTag", "uHub", "uTex", "uPos", "uA", "uB", "uType", "uTile", "uLin", "uSign", "uDim", "uGray", "uBag", "uHeap"};
struct Prog {
  int id = 0, u[U_COUNT];
  /** 컴파일을 맡긴다 (기다리지 않는다) */
  void load(const char* vs, const char* fs) {
    if (id) return;
    int v = glCreateShader(GL_VERTEX_SHADER), f = glCreateShader(GL_FRAGMENT_SHADER), h = (int)strlen(HEAD);
    glShaderSource(v, HEAD, h, vs, (int)strlen(vs)), glShaderSource(f, HEAD, h, fs, (int)strlen(fs));
    id = glCreateProgram(v, f);
  }
  void make(const char* vs, const char* fs) {
    load(vs, fs);
    for (int i = 0; i < U_Hole; i++) u[i] = glUniformLocation(id, UNAME[i], (int)strlen(UNAME[i]));
    char s[] = "uHole[0]", t[] = "uHi[0]", c[] = "uCol[0]";
    for (int i = 0; i < 7; i++) {
      s[6] = t[4] = c[5] = (char)('0' + i);
      u[U_Hole + i] = glUniformLocation(id, s, 8), u[U_Hi + i] = glUniformLocation(id, t, 6), u[U_Col + i] = glUniformLocation(id, c, 7);
    }
  }
};
static Prog pMesh, pClaw, pOrb;
static int unit = 0; // 쓰기 시작하는 텍스처 자리 (판 엔진은 다른 그림이 놓인 자리를 피한다)
static Model mTurn, mBase, mClaw;
static int emptyVao = 0, tagTex = 0, hubTex = 0, signTex = 0, orbTex = 0, tileTex = 0, orbCols = 1, orbRows = 1;

enum WheelMat { W_GOLD = 0, W_MARBLE = 1, W_RUNE = 2, W_BOWL = 3, W_SIDE = 4, W_BASE = 5, W_HUB = 6, W_STUD = 7, W_PLAQUE = 8, W_GEM = 9, W_ROPE = 10, W_BEAD = 11, W_TRAY = 12, W_STONE = 13, W_SIGN = 14 };
constexpr int HOLES = 7;
constexpr float SLOT_R = .585f, RING_R = .232f, BOWL_R = .215f, ORB_R = .207f, ORB_Y = .080f, STEP = 2 * PI / HOLES;

// ---------------------------------------------------------------- 도형
/** 고리. u = 둘레(0~1), v = 단면의 각. id = 칸 번호 (9 = 칸과 상관없음) */
inline void torus(Builder& b, V3 c, float R, float r, float mat, int seg, int sides, float id = 9, float flat = 1) {
  int s = b.m.nv;
  for (int j = 0; j <= sides; j++)
    for (int i = 0; i <= seg; i++) {
      float a = 2 * PI * i / seg, k = 2 * PI * j / sides, w = R + cosf(k) * r;
      b.vtx({c.x + sinf(a) * w, c.y + sinf(k) * r * flat, c.z - cosf(a) * w}, (float)i / seg, k, mat, id, 1, norm({sinf(a) * cosf(k), sinf(k), -cosf(a) * cosf(k)}));
    }
  b.grid(s, seg + 1, sides + 1);
}
/** 납작한 고리판: 안쪽 r0 -> 바깥쪽 r1. v = 0..1 */
inline void ringPlate(Builder& b, float r0, float r1, float y, float mat, int seg, int rows) {
  int s = b.m.nv;
  for (int j = 0; j <= rows; j++)
    for (int i = 0; i <= seg; i++) {
      float a = 2 * PI * i / seg, w = mixf(r0, r1, (float)j / rows);
      b.vtx({sinf(a) * w, y, -cosf(a) * w}, (float)i / seg, (float)j / rows, mat, 9, 1, {0, 1, 0});
    }
  b.grid(s, seg + 1, rows + 1);
}
/** 회전체의 매끈한 면. p 는 (반지름, 높이), 법선은 이웃 점에서 */
inline void bowl(Builder& b, V3 c, const V2* p, int n, float mat, int seg, float id, float maxR) {
  int s = b.m.nv;
  for (int j = 0; j < n; j++) {
    V2 a = p[j ? j - 1 : 0], q = p[j < n - 1 ? j + 1 : n - 1], d = {q.x - a.x, q.y - a.y};
    for (int i = 0; i <= seg; i++) {
      float t = 2 * PI * i / seg;
      b.vtx({c.x + sinf(t) * p[j].x, c.y + p[j].y, c.z - cosf(t) * p[j].x}, (float)i / seg, p[j].x / maxR, mat, id, 1, norm({sinf(t) * -d.y, d.x, -cosf(t) * -d.y}));
    }
  }
  b.grid(s, seg + 1, n);
}
/** 방금 만든 정점들을 옮기고 돌린다 (x 축 둘레로 숙이기) */
inline void place(Builder& b, int from, V3 at, float pitch, float yaw = 0) {
  for (int i = from; i < b.m.nv; i++) b.m.v[i].p = rotY(rotX(b.m.v[i].p, pitch), yaw) + at, b.m.v[i].n = rotY(rotX(b.m.v[i].n, pitch), yaw);
}
/** 끝이 비스듬히 깎인 판: 앞면(+z)에 그림, 둘레는 금 */
inline void plaque(Builder& b, float w, float h, float t, float cut, float mat) {
  V2 o[8] = {{-w + cut, -h}, {w - cut, -h}, {w, -h + cut}, {w, h - cut}, {w - cut, h}, {-w + cut, h}, {-w, h - cut}, {-w, -h + cut}};
  auto at = [&](int i, float in, float z) -> V3 { V2 q = o[i & 7]; float k = 1 - in / h; return {q.x - in * (q.x > 0 ? 1 : -1), q.y * k, z}; };
  for (int i = 0; i < 8; i++) {
    V3 a = at(i, 0, -t), c = at(i + 1, 0, -t), d = at(i, .012f, t * .6f), e = at(i + 1, .012f, t * .6f), f = at(i, .030f, t), g = at(i + 1, .030f, t), k = at(i, .036f, t * .55f), l = at(i + 1, .036f, t * .55f);
    b.facet(a, c, e, W_GOLD), b.facet(a, e, d, W_GOLD), b.facet(d, e, g, W_GOLD), b.facet(d, g, f, W_GOLD), b.facet(f, g, l, W_GOLD), b.facet(f, l, k, W_GOLD);
    V3 z = {0, 0, t * .55f}, q[3] = {z, k, l};
    int s = b.m.nv;
    for (V3 p : q) b.vtx(p, p.x / (w * 2) + .5f, .5f - p.y / (h * 2), mat, 9, 1, {0, 0, 1});
    b.tri(s, s + 1, s + 2);
  }
  for (int i = 0; i < b.m.nv; i++) if (b.m.v[i].mat == (float)W_GOLD && b.m.v[i].edge > 8) b.m.v[i].edge = 9;
}
inline V3 slotAt(int h) { return {sinf(h * STEP) * SLOT_R, 0, -cosf(h * STEP) * SLOT_R}; }

inline void buildTurn(Builder& b) {
  // 바깥 테: 꼬아 엮은 금 고리 / 룬이 도는 홈 / 안쪽 금 고리
  torus(b, {0, .020f, 0}, .970f, .026f, W_ROPE, 240, 12);
  torus(b, {0, .020f, 0}, .942f, .007f, W_BEAD, 220, 8);
  ringPlate(b, .872f, .942f, .012f, W_RUNE, 168, 2);
  torus(b, {0, .016f, 0}, .862f, .017f, W_GOLD, 200, 12);
  ringPlate(b, .28f, .85f, 0, W_MARBLE, 160, 12);
  // 옆벽과 아래쪽 금 테
  { V2 p[] = {{.994f, .015f}, {.986f, -.03f}, {.978f, -.09f}}; bowl(b, {0, 0, 0}, p, 3, W_SIDE, 200, 9, 1); }
  torus(b, {0, -.095f, 0}, .976f, .016f, W_GOLD, 180, 10);
  for (int h = 0; h < HOLES; h++) {
    V3 c = slotAt(h);
    torus(b, c + V3{0, .016f, 0}, RING_R, .022f, W_GOLD, 72, 14, (float)h, 1.15f);
    V2 p[14];
    for (int i = 0; i < 14; i++) { float k = (float)i / 13; p[i] = {BOWL_R * k, .010f - .135f * sqrtf(fmaxf(1 - k * k, 0))}; }
    p[0].x = .0005f;
    bowl(b, c, p, 14, W_BOWL, 48, (float)h, BOWL_R);
  }
  torus(b, {0, .018f, 0}, .300f, .020f, W_GOLD, 90, 12, 9, 1.2f);
}

inline void buildBase(Builder& b) {
  // 가운데 축: 원판이 돌아도 숫자는 바로 서 있다
  { V2 p[10];
    for (int i = 0; i < 10; i++) { float k = (float)i / 9; p[i] = {.288f * k, .014f + .036f * (1 - k * k)}; }
    p[0].x = .0005f, bowl(b, {0, 0, 0}, p, 10, W_HUB, 64, 9, .288f); }
  // 돌 받침
  { V2 p[] = {{1.0f, -.105f}, {1.05f, -.100f}, {1.105f, -.104f}}; bowl(b, {0, 0, 0}, p, 3, W_BASE, 180, 9, 1.105f); }
  { V2 p[] = {{1.122f, -.12f}, {1.122f, -.19f}, {1.138f, -.215f}}; bowl(b, {0, 0, 0}, p, 3, W_SIDE, 200, 9, 1.138f); }
  torus(b, {0, -.108f, 0}, 1.112f, .019f, W_GOLD, 200, 12);
  torus(b, {0, -.098f, 0}, 1.012f, .008f, W_BEAD, 200, 8);
  torus(b, {0, -.215f, 0}, 1.132f, .017f, W_GOLD, 180, 10);
  // 남은 턴 숫자 단추 여섯 개 (칸 1..6 옆, 보는 사람 쪽으로 살짝 숙인다)
  for (int i = 1; i < HOLES; i++) {
    int s = b.m.nv;
    torus(b, {0, 0, 0}, .078f, .013f, W_GOLD, 40, 10);
    V2 p[6];
    for (int k = 0; k < 6; k++) { float q = k / 5.f; p[k] = {.074f * q + .0003f, .004f + .016f * (1 - q * q)}; }
    int t = b.m.nv;
    bowl(b, {0, 0, 0}, p, 6, W_STUD, 32, (float)(HOLES - i - 1), .074f);
    for (int k = t; k < b.m.nv; k++) b.m.v[k].u = b.m.v[k].p.x / .074f, b.m.v[k].v = b.m.v[k].p.z / .074f;
    float back = cosf(i * STEP) > .3f ? 1.f : 0.f, R = 1.062f + .022f * back; // 뒤쪽 두 개는 원판 테에 가리지 않게 올린다
    place(b, s, {sinf(i * STEP) * R, -.062f + .072f * back, -cosf(i * STEP) * R}, .42f);
  }
  // 별 장식 셋, 작은 보석 넷 (단추 사이)
  const float ST = -57 * PI / 180;
  for (int i = 0; i < 3; i++) {
    float a = (i == 0 ? 1.5f : i == 1 ? 3.5f : 5.5f) * STEP;
    b.star({sinf(a) * 1.085f, -.062f, -cosf(a) * 1.085f}, .115f, .115f, .048f, W_GOLD, ST);
    b.star({sinf(a) * 1.085f, -.040f, -cosf(a) * 1.085f + .010f}, .036f, .044f, .040f, W_GEM, ST);
  }
  for (float k = .5f; k < 7; k += 2) b.octa({sinf(k * STEP) * 1.056f, -.074f, -cosf(k * STEP) * 1.056f}, {.026f, .030f, .026f}, W_GEM);
  // 12시: 발동 명패와, 칸을 가리키는 수정 화살촉
  int s = b.m.nv;
  plaque(b, .215f, .088f, .022f, .040f, W_PLAQUE);
  place(b, s, {0, .085f, -1.075f}, -.62f);
  s = b.m.nv;
  { V3 t = {0, -.115f, .004f}, l = {-.058f, .010f, 0}, r = {.058f, .010f, 0}, u = {0, .040f, 0}, f = {0, -.010f, .034f};
    b.facet(f, l, t, W_GEM), b.facet(f, t, r, W_GEM), b.facet(f, u, l, W_GEM), b.facet(f, r, u, W_GEM); }
  place(b, s, {0, .085f, -.955f}, -.80f);
}

/** 발톱 하나: x = 옆, y = 위, z = 칸 바깥쪽 (경첩이 원점) */
inline void buildClaw(Builder& b) {
  const V2 k[4] = {{.004f, -.012f}, {.006f, .042f}, {-.010f, .082f}, {-.036f, .124f}};
  constexpr int N = 11;
  V3 ring[N][4];
  for (int i = 0; i < N; i++) {
    float t = (float)i / (N - 1), u = 1 - t, a = u * u * u, c = 3 * u * u * t, d = 3 * u * t * t, e = t * t * t;
    V2 p = {a * k[0].x + c * k[1].x + d * k[2].x + e * k[3].x, a * k[0].y + c * k[1].y + d * k[2].y + e * k[3].y};
    float w = mixf(.024f, .002f, powf(t, 1.4f)), th = mixf(.017f, .003f, t);
    ring[i][0] = {0, p.y, p.x + th}, ring[i][1] = {w, p.y, p.x}, ring[i][2] = {0, p.y, p.x - th * .5f}, ring[i][3] = {-w, p.y, p.x};
  }
  for (int f = 0; f < 4; f++) {
    b.part();
    int is = b.m.ni, s = b.m.nv;
    for (int i = 0; i < N; i++)
      for (int j = 0; j < 2; j++) b.vtx(ring[i][(f + j) & 3], (float)j, (float)i / N, W_GOLD, 9, i < 2 ? .6f : 1);
    b.grid(s, 2, N);
    b.smoothNormals(is);
  }
}

// ---------------------------------------------------------------- 상태
struct Orb { int type = -1; float k = 0, y = 0, vy = 0; }; // k = 보이는 정도, y = 제자리에서 떠 있는 높이
static Orb orbs[HOLES];
struct Gone { int type; int hole; float t; };
static Gone gone[4];
static int nGone = 0;
struct Claw { float ext = .3f, open = .3f, twist = 0; };
static Claw claws[HOLES];
static float hi[HOLES][4], hiT[HOLES][4], tint[20][3];
static float spin = 0, spinFrom = 0, spinTo = 0, spinT = 1, spinDur = .9f, spinWait = 0, flare = 0;
static float lit = 0, litT = 0, live = 0, now = 0;
static int liveHole = -1, seatHole = -1;
static float seatT = -1;
static V3 seatGlow;
static float out[HOLES * 3 + 8 + 18];

inline float easeIO(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
inline float span(float a, float b) { return clampf((seatT - a) / (b - a), 0, 1); }
/** CSS 의 cubic-bezier(.34, 1.2, .5, 1) 과 같은 움직임: 살짝 지나쳤다 돌아온다 */
inline float swing(float x) {
  float lo = 0, hi2 = 1;
  auto f = [](float t, float a, float b) { float u = 1 - t; return 3 * u * u * t * a + 3 * u * t * t * b + t * t * t; };
  for (int i = 0; i < 18; i++) { float m = (lo + hi2) * .5f; (f(m, .34f, .5f) < x ? lo : hi2) = m; }
  return f((lo + hi2) * .5f, 1.2f, 1);
}
inline V3 holeW(int h) { // 도는 각도를 더한 칸 가운데
  float a = h * STEP + spin;
  return {sinf(a) * SLOT_R, 0, -cosf(a) * SLOT_R};
}
inline float dip() { // 구슬이 꽂히고 잠길 때 원판이 눌리는 정도
  if (seatHole < 0) return 0;
  float a = seatT > .5f ? expf(-(seatT - .5f) / .105f) * cosf((seatT - .5f) / .017f) : 0, b = seatT > .7f ? expf(-(seatT - .7f) / .12f) * cosf((seatT - .7f) / .013f) : 0;
  return .020f * a + .009f * b;
}

/** 물건 하나를 보는 시점: 물건 좌표 -> 화면, 월드 -> 보는 사람 기준 회전, 그 기준에서 본 눈의 자리 */
struct Cam { M4 VP, R; V3 eye; };
/** 월드의 at 에 k 배로 놓인 물건을 보는 시점 */
inline Cam camAt(const M4& VP, const M4& V, V3 from, V3 at, float k) {
  M4 M = M4::zero();
  M.m[0] = M.m[5] = M.m[10] = k, M.m[12] = at.x, M.m[13] = at.y, M.m[14] = at.z, M.m[15] = 1;
  Cam c = {VP * M, V, {0, 0, 0}};
  c.R.m[12] = c.R.m[13] = c.R.m[14] = 0;
  V4 e = mul(c.R, (from - at) * (1 / k));
  c.eye = {e.x, e.y, e.z};
  return c;
}
/** 물건 좌표의 점 -> 화면 비율 */
inline V2 onScreen(const Cam& c, V3 p) { V4 q = mul(c.VP, p); return {q.x / q.w * .5f + .5f, .5f - q.y / q.w * .5f}; }

inline void warm() { pMesh.load(WH_VS, WH_FS), pClaw.load(WH_CLAW_VS, WH_FS), pOrb.load(WH_ORB_VS, WH_ORB_FS); }
/** tile = 이미 구운 잡음 그림이 있으면 그 번호 (0 이면 새로 굽는다) */
inline void init(int tile) {
  emptyVao = glCreateVertexArray();
  Builder b;
  buildTurn(b), mTurn.upload(b, 0);
  b = Builder(), buildBase(b), mBase.upload(b, 0);
  b = Builder(), buildClaw(b), mClaw.upload(b, HOLES * 6);
  if (!tile) { // 돌결과 금의 얼룩을 매 장면 계산하지 않게
    Prog p;
    p.make(BAKE_VS, TILE_FS);
    Tex t = makeTex(512, 512, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
    glTexParam(GL_TEXTURE_WRAP_S, GL_REPEAT), glTexParam(GL_TEXTURE_WRAP_T, GL_REPEAT);
    int f = makeFbo(t);
    glDisable(GL_BLEND), glDisable(GL_DEPTH_TEST), glViewport(512, 512), glUseProgram(p.id), glBindVertexArray(emptyVao), glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
    glBindTexture(GL_TEXTURE_2D, t.id), glGenerateMipmap(), glBindFramebuffer(GL_FRAMEBUFFER, 0), glDeleteFramebuffer(f);
    tile = t.id;
  }
  tileTex = tile;
  pMesh.make(WH_VS, WH_FS), pClaw.make(WH_CLAW_VS, WH_FS), pOrb.make(WH_ORB_VS, WH_ORB_FS);
}
EXPORT(wh_textures) void textures(int orb, int cols, int rows, int tag, int hub, int sign) { if (orb) orbTex = orb, orbCols = cols, orbRows = rows; if (tag) tagTex = tag; if (hub) hubTex = hub; if (sign) signTex = sign; }
EXPORT(wh_color) void color(int type, float r, float g, float b) { tint[type][0] = r, tint[type][1] = g, tint[type][2] = b; }
/** 각도(라디안)로 돌아간다. wait = 그만큼 기다렸다가. dur = 0 이면 바로 */
EXPORT(wh_spin_to) void spin_to(float a, float wait, float dur) {
  if (dur <= 0) { spin = spinTo = a, spinT = 1; return; }
  if (a == spinTo) return;
  spinFrom = spin, spinTo = a, spinT = 0, spinDur = dur, spinWait = wait;
}
/** 칸 h 의 구슬. type < 0 = 없음. how: 0 = 바로, 1 = 살짝 위에서 내려앉는다, 2 = (없앨 때) 솟으며 사라진다 */
EXPORT(wh_orb) void orb(int h, int type, int how) {
  Orb& o = orbs[h];
  if (o.type == type) return;
  if (o.type >= 0 && how == 2 && nGone < 4) gone[nGone++] = {o.type, h, 0};
  o.type = type, o.k = how == 1 ? 0 : 1, o.y = how == 1 ? .45f : 0, o.vy = 0;
}
EXPORT(wh_clear_gone) void clear_gone() { nGone = 0; }
/** 칸의 강조 빛 */
EXPORT(wh_glow) void glow(int h, float r, float g, float b, float a, int snap) {
  float v[4] = {r, g, b, a};
  for (int i = 0; i < 4; i++) { if (a > 0 || i == 3) hiT[h][i] = v[i]; if (snap || (a > 0 && hi[h][3] < .02f && i < 3)) hi[h][i] = v[i]; }
}
EXPORT(wh_state) void state(int hole, int on) { liveHole = hole, litT = on ? 1.f : 0.f; }
/** 구슬을 끼우는 장면의 시각 (ms). 음수면 끝. 마디는 src/socket.js 의 SEAT 와 같다 */
EXPORT(wh_seat) void seat(int h, float ms, float r, float g, float b) { seatHole = ms < 0 ? -1 : h, seatT = ms / 1000, seatGlow = {r, g, b}; }

static float dim = 1, ground = -.235f; // 전체 밝기, 받침이 닿은 바닥의 높이
static float linear = 0; // 0 = 바로 화면에 보일 색, 1 = 빛의 세기 그대로 (판 엔진이 나중에 한꺼번에 색을 맞춘다)
inline void common(const Prog& p, const Cam& cam, const M4& turn) {
  glUseProgram(p.id);
  glUniformMatrix(p.u[U_VP], cam.VP.m), glUniformMatrix(p.u[U_View], cam.R.m), glUniformMatrix(p.u[U_Turn], turn.m);
  glUniform3f(p.u[U_Eye], cam.eye.x, cam.eye.y, cam.eye.z), glUniform3f(p.u[U_Key], -1.25f, 1.55f, 1.85f), glUniform4f(p.u[U_D], 0, 0, 0, .16f);
  glUniform1f(p.u[U_Time], now), glUniform1f(p.u[U_Alpha], 1), glUniform1f(p.u[U_Lit], lit), glUniform1f(p.u[U_Lin], linear), glUniform1f(p.u[U_Dim], dim), glUniform1f(p.u[U_Gray], 0);
  float ph = fmodf(now, 7.5f) / 2.1f;
  glUniform1f(p.u[U_Sweep], ph > 1 ? 9.f : -1.3f + 2.6f * ph);
  glUniform1i(p.u[U_Tex], unit), glUniform1i(p.u[U_Tag], unit + 1), glUniform1i(p.u[U_Hub], unit + 2), glUniform1i(p.u[U_Tile], unit + 3), glUniform1i(p.u[U_Sign], unit + 4);
}
inline void bindAll() {
  const int t[] = {orbTex, tagTex, hubTex, tileTex, signTex};
  for (int i = 0; i < 5; i++) glActiveTexture(unit + i), glBindTexture(GL_TEXTURE_2D, t[i]);
}
/** 칸마다: hole = 가운데 xz, 구슬이 있는 정도, 구슬의 높이 / hi = 강조 빛 / col = 구슬 빛깔, 발동 중인 정도 */
inline void putHoles(const Prog& p, const float (*hole)[4], const float (*glow)[4], const float (*col)[4]) {
  for (int h = 0; h < HOLES; h++) {
    glUniform4f(p.u[U_Hole + h], hole[h][0], hole[h][1], hole[h][2], hole[h][3]);
    glUniform4f(p.u[U_Hi + h], glow[h][0], glow[h][1], glow[h][2], glow[h][3]);
    glUniform4f(p.u[U_Col + h], col[h][0], col[h][1], col[h][2], col[h][3]);
  }
}
inline void effects(const Prog& p, float drop) {
  float hole[HOLES][4], col[HOLES][4];
  for (int h = 0; h < HOLES; h++) {
    V3 c = holeW(h);
    const Orb& o = orbs[h];
    bool on = o.type >= 0;
    const float* t = tint[on ? o.type : 0];
    hole[h][0] = c.x, hole[h][1] = c.z, hole[h][2] = on ? o.k * (1 - .6f * clampf(o.y * 3, 0, 1)) : 0, hole[h][3] = ORB_Y + o.y - drop;
    col[h][0] = t[0], col[h][1] = t[1], col[h][2] = t[2], col[h][3] = h == liveHole ? live : 0;
  }
  putHoles(p, hole, hi, col);
  float a = 0, run0 = 0, run1 = -1, e = 0, amp = 0;
  if (seatHole >= 0) {
    a = seatHole * STEP + spin;
    float r = span(.70f, .90f), hum = span(.88f, .90f) * (1 - span(.90f, 1.24f)), sw = span(.74f, 1.21f);
    if (r > 0 && r < 1) run0 = mixf(SLOT_R - RING_R, .30f, easeIO(r)), run1 = mixf(SLOT_R - RING_R, .30f, easeIO(r - .38f));
    e = easeIO(sw) * PI, amp = sw > 0 && sw < 1 ? sinf(PI * fminf(1, sw * 1.05f)) : 0;
    amp = fmaxf(amp, hum);
  }
  glUniform4f(p.u[U_Run], sinf(a), -cosf(a), run0, run1), glUniform4f(p.u[U_Ring], a, e, amp, flare), glUniform3f(p.u[U_Glow], seatGlow.x, seatGlow.y, seatGlow.z);
}
inline void sprite(int type, V3 c, float r, float alpha, float cr = 0, float cg = 0, float cb = 0, float ca = 0, int cell = 0) {
  glUniform1i(pOrb.u[U_Type], type), glUniform4f(pOrb.u[U_Pos], c.x, c.y, c.z, r), glUniform1f(pOrb.u[U_Alpha], alpha), glUniform4f(pOrb.u[U_B], cr, cg, cb, ca);
  glUniform4f(pOrb.u[U_A], (float)(cell % orbCols), (float)(cell / orbCols), (float)orbCols, (float)orbRows);
  glDrawArraysInstanced(5 /* TRIANGLE_STRIP */, 0, 4, 1);
}
/** 시간을 dt 만큼 보낸다. 움직이는 중이면 true */
inline bool step(float dt) {
  now += dt;
  bool moving = seatHole >= 0 || nGone > 0;
  // 회전
  if (spinT < 1) {
    moving = true;
    if (spinWait > 0) spinWait -= dt;
    else spinT = fminf(1, spinT + dt / spinDur), spin = mixf(spinFrom, spinTo, swing(spinT));
    if (spinT >= 1) spin = spinTo;
  }
  bool turning = spinT < 1 && spinWait <= 0;
  flare += ((turning ? .9f : 0) - flare) * fminf(1, dt * (turning ? 12 : 3));
  lit += (litT - lit) * fminf(1, dt * 7);
  // 12시로 갈 구슬은 원판이 돌기 시작한 뒤에 빛난다
  live += ((litT > 0 && (spinT >= 1 || spinWait <= 0) ? .55f + .45f * sinf(now * 4.5f) : 0) - live) * fminf(1, dt * 8);
  for (int h = 0; h < HOLES; h++) {
    Orb& o = orbs[h];
    if (o.type >= 0 && (o.k < 1 || o.y > 0 || o.vy)) {
      o.k = fminf(1, o.k + dt * 5), o.vy -= 7 * dt, o.y += o.vy * dt;
      if (o.y <= 0) o.y = 0, o.vy = o.vy < -.5f ? -o.vy * .22f : 0;
      moving = true;
    }
    Claw& c = claws[h];
    float ext = .30f, open = .34f, tw = 0, k = 9;
    if (h == seatHole) {
      if (seatT < .5f) ext = 1.12f, open = .95f, tw = -.42f * easeIO(span(.09f, .33f)), k = seatT < .09f ? 0 : 16;
      else if (seatT < .575f) ext = 1.12f, open = -.10f, tw = -.42f, k = 42;
      else ext = 1.04f, open = -.04f, tw = seatT < .70f ? .12f : 0, k = 24;
    } else if (o.type >= 0) ext = 1, open = 0;
    float f = 1 - expf(-dt * k), d = fabsf(ext - c.ext) + fabsf(open - c.open) + fabsf(tw - c.twist);
    c.ext += (ext - c.ext) * f, c.open += (open - c.open) * f, c.twist += (tw - c.twist) * f;
    if (d > .004f) moving = true;
    for (int i = 0; i < 4; i++) { float q = hiT[h][i] - hi[h][i]; hi[h][i] += q * fminf(1, dt * 10); if (i == 3 && fabsf(q) > .01f) moving = true; }
  }
  for (int i = 0; i < nGone; i++) gone[i].t += dt / .5f;
  for (int i = 0; i < nGone;) if (gone[i].t >= 1) gone[i] = gone[--nGone]; else i++;
  return moving;
}
/** 켜져 있는 화면 버퍼에 원판을 그린다 */
inline void draw(const Cam& cam) {
  bindAll();
  glDisable(GL_CULL_FACE), glEnable(GL_DEPTH_TEST);
  M4 I = M4::zero(), T = M4::zero();
  I.m[0] = I.m[5] = I.m[10] = I.m[15] = 1;
  float dp = dip(), cs = cosf(spin), sn = sinf(spin);
  T.m[0] = cs, T.m[2] = sn, T.m[5] = 1, T.m[8] = -sn, T.m[10] = cs, T.m[13] = -dp, T.m[15] = 1; // 위에서 볼 때 시계 방향
  glEnable(GL_BLEND), glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  common(pOrb, cam, I);
  glBindVertexArray(emptyVao);
  glDepthMask(0), sprite(2, {.02f, ground, .05f}, 1.62f, 1), glDepthMask(1);
  glDisable(GL_BLEND);
  common(pMesh, cam, T), effects(pMesh, dp), mTurn.draw(1);
  glUniformMatrix(pMesh.u[U_Turn], I.m), mBase.draw(1);
  // 발톱
  static Inst q[HOLES * 6];
  int n = 0;
  for (int h = 0; h < HOLES; h++)
    for (int i = 0; i < 6; i++) {
      V3 c = slotAt(h);
      q[n++] = {{c.x, c.z, h * STEP + (i + .5f) * PI / 3 + claws[h].twist, claws[h].open}, {claws[h].ext, (float)h, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};
    }
  mClaw.fill(q, n);
  common(pClaw, cam, T), effects(pClaw, dp), mClaw.draw(n);
  // 구슬과 빛
  glEnable(GL_BLEND);
  common(pOrb, cam, I);
  glBindVertexArray(emptyVao);
  if (orbTex)
    for (int h = 0; h < HOLES; h++) {
      const Orb& o = orbs[h];
      if (o.type < 0) continue;
      V3 c = holeW(h);
      c.y = ORB_Y + o.y - dp;
      const float* t = tint[o.type];
      float lv = h == liveHole ? live : 0;
      sprite(0, c, ORB_R * (.7f + .3f * o.k), o.k, t[0] + .35f * lv, t[1] + .28f * lv, t[2] + .2f * lv, .55f * lv + hi[h][3] * .12f, o.type);
    }
  for (int i = 0; i < nGone; i++) {
    Gone& g = gone[i];
    float e = clampf(g.t, 0, 1);
    V3 c = holeW(g.hole);
    c.y = ORB_Y + .55f * e * (2 - e);
    if (orbTex && e < 1) sprite(0, c, ORB_R * (1 + .15f * e), 1 - e * e, 0, 0, 0, 0, g.type);
  }
  glDisable(GL_DEPTH_TEST);
  if (liveHole >= 0 && live > .01f && orbs[liveHole].type >= 0) { V3 c = holeW(liveHole); const float* t = tint[orbs[liveHole].type]; sprite(1, {c.x, ORB_Y, c.z}, .46f, 1, t[0] * .8f + .3f, t[1] * .8f + .24f, t[2] * .8f + .12f, .42f * live); }
  if (lit > .01f) sprite(1, {0, .10f, -1.12f}, .40f, 1, 1.f, .52f, .16f, .30f * lit * (.8f + .2f * sinf(now * 2.6f)));
  sprite(1, {0, .05f, 0}, .42f, 1, .32f, .18f, .85f, .20f + .05f * sinf(now * 1.6f) + .25f * flare);
  glEnable(GL_DEPTH_TEST);
}
/** 화면 자리 (캔버스에 대한 비율): 칸마다 구슬 가운데 x, y, 반지름(폭 기준) / 축 가운데 x, y, 축 반지름, 룬 고리 반지름, 세로로 눌린 비율, 빈칸 셋 / 숫자 단추 여섯 개 x, y, 반지름. tall = 캔버스의 세로 / 가로 */
inline float* places(const Cam& cam, float tall) {
  auto at = [&](V3 p) { return onScreen(cam, p); };
  V3 rt = {cam.R.m[0], cam.R.m[4], cam.R.m[8]}, fw = {-rt.z, 0, rt.x}; // 화면의 오른쪽, 보는 사람 쪽 (옆으로 돌려 봐도 크기가 맞게)
  for (int h = 0; h < HOLES; h++) {
    V3 c = holeW(h);
    c.y = ORB_Y;
    V2 a = at(c), b = at(c + rt * ORB_R);
    out[h * 3] = a.x, out[h * 3 + 1] = a.y, out[h * 3 + 2] = b.x - a.x;
  }
  float* o = out + HOLES * 3;
  const V3 y4 = {0, .04f, 0}, y2 = {0, .02f, 0};
  V2 a = at(y4), b = at(y4 + rt * .288f), c = at(y2 + rt * .907f), t = at(y2 - fw * .907f), u = at(y2 + fw * .907f);
  for (int i = 1; i < HOLES; i++) {
    float back = cosf(i * STEP) > .3f ? 1.f : 0.f, R = 1.062f + .022f * back, *s = o + 8 + (i - 1) * 3;
    V3 p = {sinf(i * STEP) * R, -.050f + .072f * back, -cosf(i * STEP) * R};
    V2 q = at(p), r = at(p + rt * .090f);
    s[0] = q.x, s[1] = q.y, s[2] = r.x - q.x;
  }
  o[0] = a.x, o[1] = a.y, o[2] = b.x - a.x, o[3] = c.x - a.x, o[4] = (u.y - t.y) * tall / (2 * (c.x - a.x));
  return out;
}
} // namespace wh
