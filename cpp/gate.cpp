// SHADOWS 홈 화면: 차원문이 열린 회랑을 실시간으로 그린다. 게임이 시작되면 카메라가 회랑을 달려 차원문 속으로 들어간다.
// 빌드: npm run build:3d gate  (결과물 src/gate.wasm 은 저장소에 함께 둔다). 부르는 쪽은 src/gate3d.js.
// 공간의 모양은 gate.hpp, 재질과 빛은 gate_shaders.hpp.
#include <string.h>
#include "gl.hpp"
#include "render.hpp"
#include "gate.hpp"
#include "gate_shaders.hpp"

#ifndef EXPORT
#define EXPORT(name) extern "C" __attribute__((export_name(#name)))
#endif

// ---------------------------------------------------------------- 셰이더 프로그램
enum Uni { U_VP, U_Eye, U_Time, U_Mirror, U_Refl, U_ReflOn, U_Res, U_Go, U_Tile, U_Right, U_Up, U_T, U_Px, U_First, U_K, U_Bloom, U_Shaft, U_C, U_Exposure, U_Flash, U_Blur, U_COUNT };
static const char* const UNAME[U_COUNT] = {"uVP", "uEye", "uTime", "uMirror", "uRefl", "uReflOn", "uRes", "uGo", "uTile", "uRight", "uUp", "uT", "uPx", "uFirst", "uK", "uBloom", "uShaft", "uC", "uExposure", "uFlash", "uBlur"};
struct Prog {
  int id = 0, u[U_COUNT];
  void make(const char* vs, const char* fs) { // 이름 찾기는 처음 쓸 때: 여러 개를 한꺼번에 맡겨 두면 드라이버가 동시에 준비한다
    int v = glCreateShader(GL_VERTEX_SHADER), f = glCreateShader(GL_FRAGMENT_SHADER), h = (int)strlen(HEAD);
    glShaderSource(v, HEAD, h, vs, (int)strlen(vs)), glShaderSource(f, HEAD, h, fs, (int)strlen(fs));
    id = glCreateProgram(v, f);
  }
  void find() {
    for (int i = 0; i < U_COUNT; i++) u[i] = glUniformLocation(id, UNAME[i], (int)strlen(UNAME[i]));
  }
  void use() const { glUseProgram(id); }
};
static Prog pGate, pGlow, pMist, pDown, pUp, pShaft, pFinal, pTile;
constexpr int NL = 15;
static int uLp[NL], uLc[NL];

struct Quad { float pos[4], col[4], s[4]; };
constexpr int MAXQ = 320;
static Quad quads[MAXQ], flipped[MAXQ];
static int nQ = 0, quadVao = 0, quadBuf = 0, emptyVao = 0;
static void drawQuads(const Quad* q, int k) {
  glBindVertexArray(quadVao), glBindBuffer(GL_ARRAY_BUFFER, quadBuf);
  glBufferSubData(GL_ARRAY_BUFFER, 0, q, k * (int)sizeof(Quad));
  glDrawArraysInstanced(5 /* TRIANGLE_STRIP */, 0, 4, k);
}

// ---------------------------------------------------------------- 상태
constexpr int BLOOM = 5, FLAGS = 8;
static struct { int w = 0, h = 0, msFbo = 0, msColor = 0, msDepth = 0, fbo = 0, reflFbo = 0, reflDepth = 0, shaftFbo = 0, bloomFbo[BLOOM] = {}; Tex color, refl, shaft, bloom[BLOOM]; } rt;
static int quality = 2, samples = 4;
static Tex tileTex;
static Model mNave, mPillar, mBrazier, mBanner, mEmblem, mGuard, mMist;
static struct { float w = 1, h = 1, cx = .5f, f = 1, hy = .636f; } view; // 화면 크기, 가운데 자리(비율), 초점 거리(px), 눈높이가 놓이는 자리(비율)
static float now = 0, go = 0, charge = 0, lookX = 0, lookY = 0;
static V3 eye, camRight, camUp;
static M4 VP;
static float gateAt[2];                 // 차원문 가운데의 화면 자리
static V3 lp[NL], lc[NL];
static float lr[NL];
static const V3 BLUE = {.10f, .40f, 1.75f}, RED = {1.9f, .085f, .14f}, VIO = {.50f, .22f, 1.35f}, HOT = {.88f, .56f, 1.6f};
constexpr float GUARD_YAW = .52f;
static V3 onGuard(int s, V3 p) { return rotY(p, -s * GUARD_YAW) + V3{s * STAT_X, STAT_Y, STAT_Z}; } // s = -1 왼쪽(파랑), 1 오른쪽(빨강)

// ---------------------------------------------------------------- 안개 띠
static void ribbon(Builder& b, const V3* k, int n, float w0, float w1, float seed, float power, V3 across) {
  const int seg = 40;
  int s = b.m.nv;
  float L = 0;
  V3 last = k[0];
  for (int i = 0; i <= seg; i++) {
    float t = (float)i / seg * (n - 1);
    int j = (int)t > n - 2 ? n - 2 : (int)t;
    auto at = [&](int q) { return q < 0 ? k[0] * 2 - k[1] : q > n - 1 ? k[n - 1] * 2 - k[n - 2] : k[q]; };
    V3 p = catmull(at(j - 1), at(j), at(j + 1), at(j + 2), t - j);
    L += len(p - last), last = p;
    float w = mixf(w0, w1, (float)i / seg);
    for (int c = 0; c < 2; c++) b.vtx(p + across * (w * (c * 2 - 1)), L * .16f, (float)c, seed, (float)i / seg, power, {0, 1, 0});
  }
  b.grid(s, 2, seg + 1);
}
static void buildMist(Builder& b) {
  for (int s = -1; s <= 1; s += 2) {
    const float q = s * .37f + .5f;
    V3 a[] = {{s * 1.f, .5f, -53}, {s * 6.f, .9f, -51.5f}, {s * 10.5f, 3.4f, -49}, {s * 13.f, 8.f, -46}, {s * 12.f, 13.f, -43}};
    ribbon(b, a, 5, .7f, 1.5f, .11f + q, 1.5f, norm({s * .35f, 1, .2f}));
    V3 a2[] = {{-s * 3.f, .4f, -52.6f}, {s * 3.f, .3f, -50.f}, {s * 8.f, .8f, -45}, {s * 12.f, 2.f, -36}, {s * 15.f, 4.5f, -28}};
    ribbon(b, a2, 5, .5f, 2.0f, .23f + q, 1.25f, norm({s * .25f, 1, .1f}));
    V3 c[] = {{s * 21.f, 8.6f, -17}, {s * 14.5f, 5.6f, -13.6f}, {s * 10.2f, 3.5f, -11.6f}, {s * 7.2f, 1.7f, -10.6f}, {s * 4.4f, .95f, -11.5f}, {s * 2.f, .7f, -15}};
    ribbon(b, c, 6, 1.0f, .55f, .37f + q, 1.05f, norm({s * -.30f, 1, 0}));
    V3 d[] = {{s * 15.f, 2.5f, -9}, {s * 9.6f, 1.9f, -8.f}, {s * 6.6f, 1.15f, -7.6f}, {s * 4.2f, .62f, -8.2f}, {s * 1.f, .42f, -9.6f}};
    ribbon(b, d, 5, .75f, .35f, .53f + q, .95f, norm({s * -.15f, 1, 0}));
    V3 e[] = {{s * 20.f, 4.2f, -26}, {s * 15.f, 3.4f, -21}, {s * 10.f, 1.9f, -18}, {s * 6.5f, .8f, -19}, {s * 3.f, .4f, -25}, {s * 1.f, .3f, -34}};
    ribbon(b, e, 6, 1.5f, .8f, .71f + q, 1.0f, norm({s * -.2f, 1, 0}));
    V3 f[] = {{s * 10.4f, 2.6f, -31.5f}, {s * 12.6f, 4.9f, -28.5f}, {s * 14.8f, 7.4f, -27.9f}, {s * 18.f, 10.5f, -27.5f}};
    ribbon(b, f, 4, 1.1f, 1.9f, .87f + q, .8f, norm({s * -.5f, 1, 0}));
  }
}

// ---------------------------------------------------------------- 화면 버퍼
static void freeTargets() {
  if (!rt.w) return;
  glDeleteFramebuffer(rt.msFbo), glDeleteFramebuffer(rt.fbo), glDeleteFramebuffer(rt.reflFbo), glDeleteFramebuffer(rt.shaftFbo);
  glDeleteRenderbuffer(rt.msColor), glDeleteRenderbuffer(rt.msDepth), glDeleteRenderbuffer(rt.reflDepth);
  glDeleteTexture(rt.color.id), glDeleteTexture(rt.refl.id), glDeleteTexture(rt.shaft.id);
  for (int i = 0; i < BLOOM; i++) glDeleteTexture(rt.bloom[i].id), glDeleteFramebuffer(rt.bloomFbo[i]);
}
static Tex target(int w, int h, int minf = GL_LINEAR) { return makeTex(w, h, colorFmt, GL_RGBA, colorType, minf, GL_LINEAR); }
static bool reflStale = true; // 비친 그림을 새로 그려야 한다
static void makeTargets(int w, int h) {
  freeTargets(), reflStale = true;
  rt.w = w, rt.h = h;
  rt.msFbo = glCreateFramebuffer(), glBindFramebuffer(GL_FRAMEBUFFER, rt.msFbo);
  rt.msColor = glCreateRenderbuffer(), rt.msDepth = glCreateRenderbuffer();
  glRenderbufferStorage(rt.msColor, samples, colorFmt, w, h), glRenderbufferStorage(rt.msDepth, samples, GL_DEPTH_COMPONENT24, w, h);
  glFramebufferRenderbuffer(GL_COLOR_ATTACHMENT0, rt.msColor), glFramebufferRenderbuffer(GL_DEPTH_ATTACHMENT, rt.msDepth);
  rt.color = target(w, h), rt.fbo = makeFbo(rt.color);
  int bw = w, bh = h;
  for (int i = 0; i < BLOOM; i++) {
    bw = bw > 3 ? bw / 2 : 2, bh = bh > 3 ? bh / 2 : 2;
    rt.bloom[i] = target(bw, bh), rt.bloomFbo[i] = makeFbo(rt.bloom[i]);
  }
  rt.shaft = target(w / 4 + 1, h / 4 + 1), rt.shaftFbo = makeFbo(rt.shaft);
  int d = quality == 2 ? 2 : 3;
  rt.refl = target(w / d + 1, h / d + 1, GL_LINEAR_MIPMAP_LINEAR), glGenerateMipmap(), rt.reflFbo = makeFbo(rt.refl);
  rt.reflDepth = glCreateRenderbuffer(), glRenderbufferStorage(rt.reflDepth, 0, GL_DEPTH_COMPONENT16, rt.refl.w, rt.refl.h), glFramebufferRenderbuffer(GL_DEPTH_ATTACHMENT, rt.reflDepth);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ---------------------------------------------------------------- 시작
/** 모양을 올리고 셰이더를 맡긴다. 화면이 멎지 않게 셰이더가 준비된 뒤에 ready() 를 부른다 */
EXPORT(init) void init(int q, int hasFloat) {
  quality = q, samples = q ? 4 : 0;
  if (!hasFloat) colorFmt = GL_RGBA8, colorType = GL_UNSIGNED_BYTE;
  pGate.make(GATE_VS, GATE_FS), pGlow.make(PART_VS, GLOW_FS), pMist.make(MIST_VS, MIST_FS);
  pDown.make(BAKE_VS, DOWN_FS), pUp.make(BAKE_VS, UP_FS), pShaft.make(BAKE_VS, SHAFT_FS), pFinal.make(BAKE_VS, GATE_FINAL_FS), pTile.make(BAKE_VS, TILE_FS);
  Builder b;
  buildNave(b), mNave.upload(b, 1);
  b = Builder(), buildPillar(b), mPillar.upload(b, PILS * 2);
  b = Builder(), buildBrazier(b), mBrazier.upload(b, BRAZIERS);
  b = Builder(), buildBanner(b), mBanner.upload(b, FLAGS);
  b = Builder(), buildEmblem(b), mEmblem.upload(b, 1);
  b = Builder(), buildGuard(b), mGuard.upload(b, 2);
  b = Builder(), buildMist(b), mMist.upload(b, 0);
  static Inst I[16];
  auto at = [](V3 p, float size, float yaw, float seed, V3 col = {1, 1, 1}, float glow = 1) -> Inst { return {{p.x, p.y, p.z, size}, {yaw, seed, 1, 1}, {col.x, col.y, col.z, glow}, {0, 0, 0, 0}}; };
  I[0] = at({0, 0, 0}, 1, 0, .3f, {1.0f, .74f, 1.9f}, 1.35f), mNave.fill(I, 1);
  for (int i = 0; i < PILS * 2; i++) I[i] = at({i & 1 ? PIL_X : -PIL_X, 0, pilZ(i >> 1)}, 1, i * .7f * 0, i * .37f);
  mPillar.fill(I, PILS * 2);
  for (int i = 0; i < BRAZIERS; i++) I[i] = at({BRAZ[i].x, 0, BRAZ[i].z}, BRAZ[i].k, 0, i * .41f);
  mBrazier.fill(I, BRAZIERS);
  const V3 blue = {.050f, .085f, .46f}, red = {.40f, .020f, .050f}, vio = {.115f, .055f, .36f}, deep = {.060f, .050f, .34f};
  I[0] = at({-10.1f, 16.2f, -16.2f}, 1.02f, .16f, .1f, blue), I[1] = at({10.1f, 16.2f, -16.2f}, 1.02f, -.16f, .6f, red);
  I[2] = at({-13.5f, 13.4f, -30.2f}, .93f, .22f, .3f, deep), I[3] = at({13.5f, 13.4f, -30.2f}, .93f, -.22f, .8f, vio);
  I[4] = at({-14.1f, 13.2f, -38.6f}, .90f, .22f, .45f, vio), I[5] = at({14.1f, 13.2f, -38.6f}, .90f, -.22f, .95f, vio);
  I[6] = at({-20.6f, 13.6f, -21.4f}, 1.0f, .7f, .55f, deep), I[7] = at({20.6f, 13.6f, -21.4f}, 1.0f, -.7f, .15f, vio);
  mBanner.fill(I, FLAGS);
  quadVao = glCreateVertexArray(), quadBuf = glCreateBuffer(), emptyVao = glCreateVertexArray();
  glBindVertexArray(quadVao), glBindBuffer(GL_ARRAY_BUFFER, quadBuf), glBufferData(GL_ARRAY_BUFFER, nullptr, MAXQ * (int)sizeof(Quad), GL_DYNAMIC_DRAW);
  for (int i = 0; i < 3; i++) glVertexAttrib(4 + i, 4, sizeof(Quad), i * 16, 1);
  glBindVertexArray(0);
}
EXPORT(ready) void ready() {
  for (Prog* p : (Prog* const[]){&pGate, &pGlow, &pMist, &pDown, &pUp, &pShaft, &pFinal, &pTile}) p->find();
  for (int i = 0; i < NL; i++) {
    char s[] = "uLp[00]";
    int n = 4;
    if (i > 9) s[n++] = '1';
    s[n++] = (char)('0' + i % 10), s[n++] = ']';
    uLp[i] = glUniformLocation(pGate.id, s, n), s[2] = 'c', uLc[i] = glUniformLocation(pGate.id, s, n);
  }
  tileTex = makeTex(1024, 1024, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
  glTexParam(GL_TEXTURE_WRAP_S, GL_REPEAT), glTexParam(GL_TEXTURE_WRAP_T, GL_REPEAT);
  int f = makeFbo(tileTex);
  glDisable(GL_BLEND), glDisable(GL_DEPTH_TEST), glViewport(1024, 1024);
  pTile.use(), glBindVertexArray(emptyVao), glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
  glBindTexture(GL_TEXTURE_2D, tileTex.id), glGenerateMipmap(), glTexAniso(8);
  glBindFramebuffer(GL_FRAMEBUFFER, 0), glDeleteFramebuffer(f);
}
/** 캔버스 크기(px)와, 장면의 한가운데가 놓일 자리: cx = 가로 비율, room = 가리지 않은 폭(px) */
EXPORT(resize) void resize(int w, int h, float cx, float room) {
  view.w = (float)w, view.h = (float)h, view.cx = cx;
  view.f = fminf(.894f * h, .482f * room);
  if (w != rt.w || h != rt.h) makeTargets(w, h);
}
/** 느린 기기: 표본과 반사를 줄인다 */
EXPORT(set_quality) void set_quality(int q) {
  quality = q, samples = q == 2 ? 4 : 0;
  if (rt.w) makeTargets(rt.w, rt.h);
}

// ---------------------------------------------------------------- 매 장면
static float flick(float s) { return .82f + .18f * sinf(now * (5.3f + s) + s * 9) * sinf(now * (3.1f + s * .7f) + s * 5) + .06f * sinf(now * 13 + s * 3); }
static void light(int i, V3 p, float r, V3 c, float k) { lp[i] = p, lr[i] = r, lc[i] = c * k; }
static void put(V3 p, float size, V3 c, float a, int kind, float tall = 0, float seed = 0, float rot = 0) {
  if (nQ < MAXQ) quads[nQ++] = {{p.x, p.y, p.z, size}, {c.x, c.y, c.z, a}, {(float)kind, rot, seed, tall}};
}
static void camera() {
  // 달리기: 처음에는 천천히, 끝에서는 빨려 들어간다
  float g = clampf(go, 0, 1), z = -53.2f * (.10f * g + .90f * powf(g, 2.7f)), up = smooth(.30f, .92f, g);
  float idle = 1 - smooth(0, .25f, g);
  eye = {lookX * .62f * idle + .10f * sinf(now * .23f) * idle, mixf(1.7f, 10.3f, up) + (lookY * .30f + .05f * sinf(now * .19f + 1)) * idle + .25f * sinf(PI * smooth(0, .30f, g)) * -1.f, z};
  V3 at = {lookX * .15f * idle, eye.y + mixf(0, (10.6f - eye.y), smooth(.05f, .55f, g)), fminf(z - 16, GATE_Z)};
  float roll = .10f * smooth(.45f, 1, g) * sinf(g * 5.f);
  M4 V = lookAt(eye, at, norm({sinf(roll), cosf(roll), 0}));
  camRight = {V.m[0], V.m[4], V.m[8]}, camUp = {V.m[1], V.m[5], V.m[9]};
  float f = view.f * mixf(1, .62f, smooth(.45f, 1, g)), mid = smooth(.05f, .75f, g);
  M4 P = M4::zero();
  const float n = .12f, F = 160;
  P.m[0] = 2 * f / view.w, P.m[5] = 2 * f / view.h, P.m[8] = -(mixf(view.cx, .5f, mid) * 2 - 1), P.m[9] = -(1 - 2 * mixf(view.hy, .5f, mid));
  P.m[10] = (F + n) / (n - F), P.m[11] = -1, P.m[14] = 2 * F * n / (n - F);
  VP = P * V;
  V4 q = mul(VP, {0, GATE_Y - 2.f, GATE_Z});
  gateAt[0] = q.w > .1f ? clampf(q.x / q.w * .5f + .5f, -.5f, 1.5f) : .5f, gateAt[1] = q.w > .1f ? clampf(q.y / q.w * .5f + .5f, -.5f, 1.5f) : .5f;
}
static void lights() {
  const float hum = .93f + .07f * sinf(now * .8f) + .30f * charge;
  light(0, {0, 11, -53.0f}, 7, VIO, 470 * hum), light(1, {0, 2.2f, -51.5f}, 2.6f, HOT, 80 * hum);
  for (int i = 0; i < 4; i++) light(2 + i, {BRAZ[i].x, BRAZ_H + 1.3f, BRAZ[i].z}, .7f, {.70f, .27f, 1.45f}, 30 * flick(i * .7f));
  for (int k = 0; k < 2; k++) {
    int s = k ? 1 : -1;
    float beat = .85f + .15f * sinf(now * 1.3f + k * 2) + .9f * charge;
    light(6 + k, onGuard(s, {0, 5.36f, 1.95f}), .35f, k ? RED : BLUE, 1.9f * beat), light(8 + k, onGuard(s, {0, 2.1f, 2.0f}), .8f, k ? RED : BLUE, 2.2f * beat);
  }
  for (int i = 0; i < 3; i++) light(10 + i, {0, 19.5f, -8.f - 17 * i}, 4, {.48f, .22f, 1.20f}, i ? 20 : 34);
  for (int i = 0; i < 2; i++) light(13 + i, {i ? 8.5f : -8.5f, .95f, -11.3f}, .22f, {1.45f, .90f, .62f}, 4.2f + .5f * sinf(now * .9f + i * 2)); // 금 턱과 단의 모서리에 맺히는 따뜻한 빛
}
static void glows() {
  nQ = 0;
  const float g = go;
  put({0, GATE_Y, GATE_Z + 1.5f}, 17, VIO, .055f + .06f * charge, 0), put({0, 1.0f, GATE_Z + 2.2f}, 11, HOT, .20f + .20f * charge, 0, .28f);
  put({0, .55f, GATE_Z + 2.6f}, 6.5f, {1.2f, .95f, 1.8f}, .75f + .15f * sinf(now * 1.7f), 2, .45f);
  put({0, 12.4f, -49.5f}, 2.6f, {.95f, .70f, 1.8f}, .34f, 4, 5.f, .3f);
  { // 문 앞의 별: 달려가면 한 점으로 모였다가 터지고, 고리는 문만큼 벌어진다
    float k = 1 - smooth(.50f, .80f, g);
    put({0, GATE_Y, -50.4f}, 6.2f, VIO, .14f * k + .05f, 0), put({0, GATE_Y, -49.4f}, 3.6f + 3 * charge, {1.3f, 1.05f, 1.9f}, (.20f + .06f * sinf(now * 1.1f)) * mixf(1, 1.7f, charge) * k, 2, 1.25f);
  }
  for (int i = 0; i < BRAZIERS; i++) {
    float k = BRAZ[i].k, y = BRAZ_H * k, a = flick(i * .7f);
    V3 p = {BRAZ[i].x, y, BRAZ[i].z};
    put(p + V3{0, 1.1f * k, 0}, 4.2f * k, {.58f, .26f, 1.45f}, .16f * a, 0);
    for (int j = 0; j < 3; j++) {
      float s = (j ? 1.02f : 1.42f) * k, tall = j ? 1.12f : 1.38f;
      put(p + V3{(j == 1 ? -.46f : j == 2 ? .50f : 0) * k, s * tall - .30f * k, (j ? .3f : 0) * k}, s, {1, 1, 1}, (j ? .75f : 1.f) * a, 1, tall, i * .37f + j * .21f);
    }
    for (int j = 0; j < 7; j++) { // 튀는 불티
      float s = fmodf(j * .618f + i * .37f, 1), t = fmodf(now * (.28f + .16f * s) + s * 7, 1);
      put(p + V3{(s - .5f) * 1.6f * k + .5f * sinf(now * 1.3f + j * 2) * t, (.7f + 4.6f * t) * k, .3f * cosf(now + j)}, .075f * k + .02f, {.95f, .55f, 1.7f}, (1 - t) * 1.5f, 5);
    }
  }
  for (int k = 0; k < 2; k++) {
    int s = k ? 1 : -1;
    const V3 c = k ? RED : BLUE, w = k ? V3{1.7f, .85f, .85f} : V3{.85f, 1.15f, 1.8f};
    float beat = .85f + .15f * sinf(now * 1.3f + k * 2) + .8f * charge;
    V3 gem = onGuard(s, {0, 5.34f, 1.52f});
    put(gem, 1.9f, c, .20f * beat, 0), put(gem, 1.0f, w, .30f * beat, 2, 1.3f);
    for (int i = 0; i < 4; i++) put(onGuard(s, {0, 3.1f - i * .8f, 1.6f}), .85f, c, .07f * beat, 0, 1.2f);
    put(onGuard(s, {0, 3.62f, 1.6f}), .55f, w, .30f * beat, 2);
    if (charge > .01f) // 문이 열리면 두 문지기가 눈을 뜬다
      for (int e = -1; e <= 1; e += 2) put(onGuard(s, {e * .27f, 7.08f, 1.02f}), .26f, w, 1.25f * smooth(0, .5f, charge), 6, .5f, 0, e * .25f);
  }
  const V3 tips[] = {{0, 22.4f, pilZ(1) + 1.2f}, {0, 22.4f, pilZ(2) + 1.2f}, {0, 23.8f, -49.0f}, {0, GATE_Y + GATE_R + .5f, GATE_Z + 1.9f}};
  for (int i = 0; i < 4; i++) put(tips[i], 1.5f + .25f * i, {1.35f, .95f, 1.5f}, .55f + .30f * sinf(now * 1.2f + i * 1.7f), 2);
  for (int i = 0; i < 4; i++) { // 금 턱과 나침반을 따라 흐르는 윤기
    float t = fmodf(now * .07f + i * .25f, 1), d = mixf(3.5f, 50, t * t), u = (d - 35) / (d < 35 ? 37.2f : 80.f), x = 8.95f * sqrtf(1 - u * u);
    put({(i & 1 ? 1.f : -1.f) * x, .30f, -d}, .9f, {1.5f, .95f, .55f}, .55f * sinf(PI * t), 2, .5f);
  }
  { float a = now * .32f; put({sinf(a) * 4.2f, .06f, -9.9f + cosf(a) * 4.2f}, .75f, {1.5f, .95f, .60f}, .5f, 2, .45f), put({-sinf(a) * 4.2f, .06f, -9.9f - cosf(a) * 4.2f}, .75f, {1.5f, .95f, .60f}, .5f, 2, .45f); }
  put({0, .10f, -9.9f}, 2.6f, {.70f, .46f, 1.6f}, .22f + .06f * sinf(now), 0, .22f);
  for (int i = 0; i < 16; i++) { // 바닥에 깔린 안개 뭉치
    float s = fmodf(i * .6180340f + .1f, 1), s2 = fmodf(i * .7548777f, 1), side = i & 1 ? 1.f : -1.f, d = mixf(7, 52, s2);
    put({side * mixf(6.5f, 15, s) + 1.3f * sinf(now * .11f + i), .9f + 1.4f * s, -d}, mixf(3.2f, 7.5f, s2), {.36f, .20f, 1.05f}, .19f + .05f * sinf(now * .3f + i), 3, .5f, s);
  }
  for (int i = 0; i < 74; i++) { // 떠다니는 빛가루
    float s = fmodf(i * .6180340f, 1), s2 = fmodf(i * .7548777f, 1), s3 = fmodf(i * .5698403f, 1), t = fmodf(now * (.020f + .026f * s2) + s3, 1);
    V3 p = {(s * 2 - 1) * 12.5f + .9f * sinf(now * .29f + i), .3f + t * 15, mixf(-3.5f, -50, s2) + .9f * cosf(now * .23f + i * 2)};
    bool warm = i % 7 == 0;
    put(p, warm ? .075f : .062f, warm ? V3{1.6f, .95f, .55f} : V3{.80f, .56f, 1.75f}, (.75f + .45f * sinf(now * 1.9f + i * 4)) * sinf(PI * t), 5);
  }
}
static void solid(float mirror) {
  glUniform1f(pGate.u[U_Mirror], mirror);
  mGuard.draw(2), mBrazier.draw(BRAZIERS), mPillar.draw(PILS * 2), mBanner.draw(FLAGS), mEmblem.draw(1), mNave.draw(1); // 앞의 것부터
}
static void fullscreen(int fbo, int w, int h) { glBindFramebuffer(GL_FRAMEBUFFER, fbo), glViewport(w, h), glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1); }
static void tile(const Prog& p) { glActiveTexture(3), glBindTexture(GL_TEXTURE_2D, tileTex.id), glUniform1i(p.u[U_Tile], 3); }
static void glowPass(const Quad* q, V3 up) {
  pGlow.use(), tile(pGlow);
  glUniformMatrix(pGlow.u[U_VP], VP.m), glUniform1f(pGlow.u[U_Time], now), glUniform3f(pGlow.u[U_Right], camRight.x, camRight.y, camRight.z), glUniform3f(pGlow.u[U_Up], up.x, up.y, up.z);
  drawQuads(q, nQ);
}
/**
 * 한 장면. progress = 차원문으로 달려가는 정도 0..1 (0 = 홈), power = 문이 달아오른 정도 0..1, mx my = 마우스 (-1..1), flash = 화면을 덮는 빛
 */
EXPORT(frame) void frame(float t, float progress, float power, float mx, float my, float flash) {
  now = t, go = progress, charge = power, lookX = mx, lookY = my;
  camera(), lights(), glows();
  static Inst I[2];
  { // 별과 고리
    float open = smooth(.42f, .86f, go), shut = 1 - smooth(.55f, .80f, go), turn = .16f * sinf(now * .5f);
    I[0] = {{0, GATE_Y + .14f * sinf(now * .7f), -50, 1}, {turn + smooth(.1f, .8f, go) * 9.f, 0, shut * (1 + .5f * smooth(.35f, .55f, go)), 1 + 1.55f * open}, {1, 1, 1, .92f + .10f * sinf(now * 1.1f) + .5f * charge}, {0, 0, 0, 0}};
    mEmblem.fill(I, 1);
    for (int k = 0; k < 2; k++) {
      int s = k ? 1 : -1;
      const V3 c = k ? RED : BLUE;
      I[k] = {{s * STAT_X, STAT_Y, STAT_Z, 1}, {-s * GUARD_YAW, k * .5f, 1, 1}, {c.x, c.y, c.z, (.92f + .14f * sinf(now * 1.3f + k * 2)) * (1 + .8f * charge)}, {0, 0, 0, 0}};
    }
    mGuard.fill(I, 2);
  }
  glEnable(GL_DEPTH_TEST), glDisable(GL_BLEND), glDepthMask(1), glDisable(GL_CULL_FACE);
  pGate.use(), tile(pGate);
  glUniformMatrix(pGate.u[U_VP], VP.m), glUniform3f(pGate.u[U_Eye], eye.x, eye.y, eye.z), glUniform1f(pGate.u[U_Time], now), glUniform1f(pGate.u[U_Go], go), glUniform2f(pGate.u[U_Res], (float)rt.w, (float)rt.h), glUniform1i(pGate.u[U_Refl], 2);
  for (int i = 0; i < NL; i++) glUniform4f(uLp[i], lp[i].x, lp[i].y, lp[i].z, lr[i]), glUniform3f(uLc[i], lc[i].x, lc[i].y, lc[i].z);
  // 1) 바닥에 비친 회랑. 흐리게 비치므로 가만히 있을 때는 한 장 걸러 그린다
  static unsigned beat = 0;
  if (reflStale || go > 0 || charge > .02f || (++beat & 1)) {
    reflStale = false;
    glActiveTexture(2), glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, rt.reflFbo), glViewport(rt.refl.w, rt.refl.h), glClear(0, 0, 0, 1, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUniform1f(pGate.u[U_ReflOn], 0), solid(1);
    glEnable(GL_BLEND), glBlendFunc(GL_ONE, GL_ONE), glDepthMask(0);
    for (int i = 0; i < nQ; i++) flipped[i] = quads[i], flipped[i].pos[1] = -quads[i].pos[1];
    glowPass(flipped, camUp * -1.f);
    glDisable(GL_BLEND), glDepthMask(1);
    glActiveTexture(2), glBindTexture(GL_TEXTURE_2D, rt.refl.id), glGenerateMipmap();
  }
  glActiveTexture(2), glBindTexture(GL_TEXTURE_2D, rt.refl.id);
  // 2) 본 장면
  glBindFramebuffer(GL_FRAMEBUFFER, rt.msFbo), glViewport(rt.w, rt.h), glClear(.01f, .005f, .03f, 1, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  pGate.use(), glUniform1f(pGate.u[U_ReflOn], 1), solid(0);
  glEnable(GL_BLEND), glBlendFunc(GL_ONE, GL_ONE), glDepthMask(0);
  pMist.use(), tile(pMist), glUniformMatrix(pMist.u[U_VP], VP.m), glUniform1f(pMist.u[U_Time], now), glUniform1f(pMist.u[U_Go], go), glUniform3f(pMist.u[U_Eye], eye.x, eye.y, eye.z);
  mMist.draw(1);
  glowPass(quads, camUp);
  // 3) 빛 번짐과 빛살
  glDisable(GL_BLEND), glDisable(GL_DEPTH_TEST), glDepthMask(1);
  glBlit(rt.msFbo, rt.fbo, rt.w, rt.h);
  glBindVertexArray(emptyVao), glActiveTexture(0);
  pDown.use(), glUniform1i(pDown.u[U_T], 0);
  for (int i = 0; i < BLOOM; i++) {
    const Tex& s = i ? rt.bloom[i - 1] : rt.color;
    glBindTexture(GL_TEXTURE_2D, s.id), glUniform2f(pDown.u[U_Px], 1.f / s.w, 1.f / s.h), glUniform1f(pDown.u[U_First], i ? 0.f : 1.f);
    fullscreen(rt.bloomFbo[i], rt.bloom[i].w, rt.bloom[i].h);
  }
  pShaft.use(), glUniform1i(pShaft.u[U_T], 0), glUniform2f(pShaft.u[U_C], gateAt[0], gateAt[1]), glUniform1f(pShaft.u[U_K], .86f);
  glBindTexture(GL_TEXTURE_2D, rt.bloom[2].id), fullscreen(rt.shaftFbo, rt.shaft.w, rt.shaft.h);
  glEnable(GL_BLEND), glBlendFunc(GL_ONE, GL_ONE);
  pUp.use(), glUniform1i(pUp.u[U_T], 0), glUniform1f(pUp.u[U_K], .82f);
  for (int i = BLOOM - 1; i > 0; i--) glBindTexture(GL_TEXTURE_2D, rt.bloom[i].id), glUniform2f(pUp.u[U_Px], .5f / rt.bloom[i].w, .5f / rt.bloom[i].h), fullscreen(rt.bloomFbo[i - 1], rt.bloom[i - 1].w, rt.bloom[i - 1].h);
  glDisable(GL_BLEND);
  // 4) 화면으로
  pFinal.use();
  glUniform1i(pFinal.u[U_T], 0), glUniform1i(pFinal.u[U_Bloom], 1), glUniform1i(pFinal.u[U_Shaft], 2), glUniform1f(pFinal.u[U_Time], now), glUniform2f(pFinal.u[U_C], gateAt[0], gateAt[1]), glUniform2f(pFinal.u[U_Res], (float)rt.w, (float)rt.h);
  glUniform1f(pFinal.u[U_Exposure], 1 + .08f * charge), glUniform1f(pFinal.u[U_Flash], flash), glUniform1f(pFinal.u[U_Blur], .34f * smooth(.25f, .95f, go));
  glBindTexture(GL_TEXTURE_2D, rt.color.id), glActiveTexture(1), glBindTexture(GL_TEXTURE_2D, rt.bloom[0].id), glActiveTexture(2), glBindTexture(GL_TEXTURE_2D, rt.shaft.id);
  fullscreen(0, rt.w, rt.h);
  glBindVertexArray(0);
}
