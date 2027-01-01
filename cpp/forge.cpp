// SHADOWS 대장간: 홈 화면의 제목 / 글씨 / 버튼, 능력 발동 카드, 동전, 구슬을 그리는 C++ 렌더러.
// 빌드: npm run build:3d  (결과물 src/forge.wasm 은 저장소에 함께 둔다)
//
// 원리: 글자와 문양은 브라우저가 흑백 그림(마스크)으로만 넘겨준다. 여기서 정확한 거리장을 계산해
// 깎아 낸 높이와 기울기를 만들고, 금속 / 칠보 / 흑요석 / 양피지 / 유리 재질로 빛을 계산한다.
// 좌표: 1 = CSS 1px, 캔버스 가운데가 원점, x 오른쪽 / y 위 / z 보는 사람 쪽.
#include <stdlib.h>
#include <string.h>
#include "gl.hpp"
#include "math3d.hpp"
#include "forge_shaders.hpp"

#ifndef EXPORT
#define EXPORT(name) extern "C" __attribute__((export_name(#name)))
#endif
JS(texFloat) void glTexFloat(int ifmt, int w, int h, const float* p);
JS(uniformMatrices) void glUniformMatrices(int u, const float* m, int n);

// ---------------------------------------------------------------- 셰이더
enum Uni { U_VP, U_M, U_Pos, U_Half, U_Eye, U_Key, U_Tint, U_Hot2, U_A, U_B, U_C, U_D, U_Time, U_Sweep, U_Hot, U_Alpha, U_Tex, U_Tex2, U_Rot, U_Type, U_COUNT };
static const char* const UNAME[U_COUNT] = {"uVP", "uM", "uPos", "uHalf", "uEye", "uKey", "uTint", "uHotC", "uA", "uB", "uC", "uD", "uTime", "uSweep", "uHot", "uAlpha", "uTex", "uTex2", "uRot[0]", "uType"};
struct Prog {
  int id = 0, u[U_COUNT];
  bool asked = false;
  void make(const char* fs) {
    int v = glCreateShader(GL_VERTEX_SHADER), f = glCreateShader(GL_FRAGMENT_SHADER), h = (int)strlen(HEAD);
    glShaderSource(v, HEAD, h, FG_VS, (int)strlen(FG_VS));
    glShaderSource(f, HEAD, h, fs, (int)strlen(fs));
    id = glCreateProgram(v, f);
  }
  /** 처음 쓸 때 (준비가 덜 됐으면 여기서 기다린다) */
  void ask() {
    asked = true;
    for (int i = 0; i < U_COUNT; i++) u[i] = glUniformLocation(id, UNAME[i], (int)strlen(UNAME[i]));
  }
};
enum Kind { K_RELIEF, K_PLATE, K_GLOW, K_BAND, K_COIN, K_ORB, K_INTRO, K_LOGO, K_COUNT };
static Prog prog[K_COUNT];
static const char* const SRC[K_COUNT] = {FG_RELIEF, FG_PLATE, FG_GLOW, FG_BAND, FG_COIN, FG_ORB, FG_INTRO, FG_LOGO};
static int emptyVao = 0;
EXPORT(init) void init() { emptyVao = glCreateVertexArray(); }
/** 셰이더 하나를 컴파일하도록 맡긴다 (처음 쓸 때, 또는 미리). 기다리지 않는다 */
EXPORT(warm) void warm(int k) {
  if (!prog[k].id) prog[k].make(SRC[k]);
}

// ---------------------------------------------------------------- 돋을새김: 흑백 그림 -> 거리장 -> 높이와 기울기
static uint8_t* maskBuf = nullptr;
static int maskW = 0, maskH = 0;
EXPORT(mask) uint8_t* mask(int w, int h) {
  free(maskBuf);
  maskW = w, maskH = h;
  return maskBuf = (uint8_t*)malloc(w * h);
}
/** 0..n 을 나누어 한다: 윈도우 프로그램은 여러 코어가 함께(MANY), 웹은 차례로 */
template <class F>
static void spread(int n, int grain, F f) {
#ifdef MANY
  MANY(n, grain, [](void* p, int a, int b) { (*(F*)p)(a, b); }, &f);
#else
  for (int a = 0; a < n; a += grain) f(a, a + grain < n ? a + grain : n);
#endif
}
/** 1차원 제곱 거리 변환 (Felzenszwalb & Huttenlocher) */
static void edtLine(float* d, int n, float* f, int* v, float* z) {
  bool flat = true;
  for (int q = 0; q < n; q++) f[q] = d[q], flat &= d[q] == d[0];
  if (flat) return;
  int k = 0;
  v[0] = 0, z[0] = -1e20f, z[1] = 1e20f;
  for (int q = 1; q < n; q++) {
    float s;
    do {
      int r = v[k];
      s = (f[q] - f[r] + (float)(q * q - r * r)) / (float)(2 * (q - r));
    } while (s <= z[k] && --k > -1);
    k++;
    v[k] = q, z[k] = s, z[k + 1] = 1e20f;
  }
  k = 0;
  for (int q = 0; q < n; q++) {
    while (z[k + 1] < q) k++;
    float dx = (float)(q - v[k]);
    d[q] = dx * dx + f[v[k]];
  }
}
/** 모든 세로줄, 그다음 모든 가로줄에 line(줄, 길이, 쓸 칸) 을 한다. 세로줄은 몇 개씩 눕혀 놓고 한다 */
template <class F>
static void lines(float* d, int w, int h, F line) {
  constexpr int SET = 16;
  int m = w > h ? w : h;
  spread(w, SET * 2, [=](int from, int to) {
    float *t = (float*)malloc((m * 3 + 4) * 4), *s = (float*)malloc(h * SET * 4);
    for (int x = from; x < to; x += SET) {
      int c = to - x < SET ? to - x : SET;
      for (int y = 0; y < h; y++)
        for (int i = 0; i < c; i++) s[i * h + y] = d[y * w + x + i];
      for (int i = 0; i < c; i++) line(s + i * h, h, t, m);
      for (int y = 0; y < h; y++)
        for (int i = 0; i < c; i++) d[y * w + x + i] = s[i * h + y];
    }
    free(t), free(s);
  });
  spread(h, 32, [=](int from, int to) {
    float* t = (float*)malloc((m * 3 + 4) * 4);
    for (int y = from; y < to; y++) line(d + y * w, w, t, m);
    free(t);
  });
}
static void edt(float* d, int w, int h) {
  lines(d, w, h, [](float* l, int n, float* t, int m) { edtLine(l, n, t, (int*)(t + m), t + m * 2); });
}
static void blur(float* d, int w, int h) {
  lines(d, w, h, [](float* l, int n, float* t, int) {
    for (int i = 0; i < n; i++) t[i] = l[i];
    for (int i = 0; i < n; i++) {
      float a = t[i ? i - 1 : 0], b = t[i], c = t[i < n - 1 ? i + 1 : n - 1];
      l[i] = a * .25f + b * .5f + c * .25f;
    }
  });
}
/** 마스크를 텍스처로: r = 부호 있는 거리(px, + 안쪽), gb = 기울기, a = 높이(0~1). bevel = 빗각 폭(px), soft = 둥글림 횟수, unit > 0 이면 거리를 그 값으로 나눈다(구슬 문양) */
EXPORT(relief) int relief(float bevel, int soft, float unit) {
  int w = maskW, h = maskH, n = w * h;
  float *in = (float*)malloc(n * 4), *out = (float*)malloc(n * 4), *px = (float*)malloc(n * 16);
  constexpr float INF = 1e12f;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      float a = maskBuf[(h - 1 - y) * w + x] / 255.f, e = .5f - a;
      int i = y * w + x;
      out[i] = a >= .999f ? 0 : a <= .001f ? INF : e > 0 ? e * e : 0;
      in[i] = a >= .999f ? INF : a <= .001f ? 0 : e < 0 ? e * e : 0;
    }
  edt(out, w, h), edt(in, w, h);
  for (int i = 0; i < n; i++) {
    float d = sqrtf(in[i]) - sqrtf(out[i]);
    px[i * 4] = d;
    in[i] = bevel > 0 ? clampf(d / bevel, 0, 1) * bevel : 0; // 지붕처럼 깎은 높이
  }
  for (int k = 0; k < soft; k++) blur(in, w, h);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      int i = y * w + x;
      px[i * 4 + 1] = (in[x < w - 1 ? i + 1 : i] - in[x ? i - 1 : i]) * .5f;
      px[i * 4 + 2] = (in[y < h - 1 ? i + w : i] - in[y ? i - w : i]) * .5f;
      px[i * 4 + 3] = bevel > 0 ? in[i] / bevel : 0;
      if (unit > 0) px[i * 4] = -px[i * 4] / unit;
    }
  int t = glCreateTexture();
  glActiveTexture(0);
  glBindTexture(GL_TEXTURE_2D, t);
  glTexFloat(GL_RGBA16F, w, h, px);
  glTexParam(GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParam(GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParam(GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParam(GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  free(in), free(out), free(px), free(maskBuf);
  maskBuf = nullptr;
  return t;
}
EXPORT(drop) void drop(int t) { glDeleteTexture(t); }

// ---------------------------------------------------------------- 장면
/** 조각이 어디에 붙어 움직이는지 */
enum Group { G_FIX, G_FRONT, G_BACK, G_BEHIND, G_SLIDE, G_BAND, G_SLAB, G_RING };
enum Scene { S_FLAT, S_CARD, S_COIN };
struct Piece {
  float kind, tex, group, type;
  float x, y, z, bill;
  float hw, hh, alpha, delay;
  float a[4], b[4], c[4], d[4];
  float tint[4], hot2[4];
  float hot, hotT, pulse, pad;
};
constexpr int MAXP = 160, NF = sizeof(Piece) / 4;
static Piece pieces[MAXP], slot;
static int nPieces = 0, scene = S_FLAT;
static float W = 1, H = 1, eyeD = 1500, T = 0, leaveAt = 1e9f;
static V3 key = {-260, 260, 340}, keyT = key;
static float tiltX = 0, tiltY = 0, tiltXT = 0, tiltYT = 0, cardX = 0, cardY = 0, lite = 0;
static M4 VP, I4;

struct Spark { V3 p, v; float life, max, size; bool on; };
static Spark sparks[110];
static V3 sparkTint, sparkHot;

EXPORT(begin) void begin(int kind, float w, float h, int phone) {
  scene = kind, W = w, H = h, nPieces = 0, T = 0, leaveAt = 1e9f, lite = phone;
  eyeD = kind == S_COIN ? 700 : kind == S_CARD ? 1300 : 1700;
  float n = eyeD * .25f, f = eyeD * 3;
  VP = perspective(2 * atanf(h * .5f / eyeD), w / h, n, f) * lookAt({0, 0, eyeD}, {0, 0, 0}, {0, 1, 0});
  I4 = M4::zero();
  I4.m[0] = I4.m[5] = I4.m[10] = I4.m[15] = 1;
  key = keyT = kind == S_FLAT ? V3{-w * .22f, h * .34f, 330} : V3{-240, 300, 420};
  tiltX = tiltY = tiltXT = tiltYT = 0;
  for (Spark& s : sparks) s.on = false;
}
EXPORT(params) float* params() {
  memset(&slot, 0, sizeof slot);
  return (float*)&slot;
}
EXPORT(add) int add() {
  if (nPieces >= MAXP) return -1;
  pieces[nPieces] = slot;
  return nPieces++;
}
/** 이미 놓은 조각의 값을 그대로 고친다 */
EXPORT(piece) float* piece(int i) { return (float*)&pieces[i]; }
EXPORT(hot) void hot(int i, float v) { pieces[i].hotT = v; }
EXPORT(light) void light(float x, float y, float z) { keyT = {x, y, z}; }
EXPORT(tilt) void tilt(float x, float y) { tiltXT = x, tiltYT = y; }
EXPORT(card_at) void card_at(float x, float y) { cardX = x, cardY = y; }
EXPORT(spark_color) void spark_color(float r, float g, float b, float r2, float g2, float b2) { sparkTint = {r, g, b}, sparkHot = {r2, g2, b2}; }
EXPORT(leave) void leave() { leaveAt = T; }

static float easeOut(float t) { t = clampf(t, 0, 1); return 1 - powf(1 - t, 3); }
static float backOut(float t) { t = clampf(t, 0, 1) - 1; return 1 + 2.1f * t * t * t + 1.1f * t * t; }
static M4 rigid(V3 p, float rx, float ry, float s) {
  M4 m = M4::zero();
  V3 ax[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  for (int i = 0; i < 3; i++) {
    V3 q = rotY(rotX(ax[i], rx), ry) * s;
    m.m[i * 4] = q.x, m.m[i * 4 + 1] = q.y, m.m[i * 4 + 2] = q.z;
  }
  m.m[12] = p.x, m.m[13] = p.y, m.m[14] = p.z, m.m[15] = 1;
  return m;
}
constexpr float FLY = .62f; // 카드가 날아와 멈추기까지
static M4 cardM;
static bool frontOn = true;
static float landed = -1;
static void burst(int n, float hw, float hh) {
  for (int k = 0; k < n; k++)
    for (Spark& s : sparks)
      if (!s.on) {
        float a = rnd(0, 2 * PI), c = cosf(a), q = sinf(a), v = rnd(90, 520);
        s = {{cardX + c * hw * rnd(.7f, 1.05f), cardY + q * hh * rnd(.7f, 1.05f), 30}, {c * v, q * v + 60, rnd(-60, 160)}, 0, rnd(.5f, 1.3f), rnd(3, 9), true};
        break;
      }
}
static void stepCard(float dt) {
  float u = clampf(T / FLY, 0, 1), e = backOut(u), inv = 1 - easeOut(u);
  tiltX += (tiltXT - tiltX) * fminf(1, dt * 6), tiltY += (tiltYT - tiltY) * fminf(1, dt * 6);
  float sway = smooth(FLY, FLY + .5f, T);
  float ry = -(1 - e) * 2 * PI * 1.02f - 1.2f * inv + sway * (.20f * sinf(T * 1.35f - .8f) + tiltX), rx = .35f * inv + sway * (.075f * cosf(T * 1.1f) + tiltY);
  float out = leaveAt < T ? clampf((T - leaveAt) / .26f, 0, 1) : 0;
  V3 p = {cardX + inv * W * .42f, cardY - inv * 60 + sway * 3.5f * sinf(T * 1.8f), -520 * inv + 260 * out * out};
  cardM = rigid(p, rx, ry, 1 + .10f * out);
  V3 n = {cardM.m[8], cardM.m[9], cardM.m[10]};
  frontOn = dot(n, V3{0, 0, eyeD} - p) > 0;
  if (landed < 0 && T >= FLY * .86f) landed = T, burst(lite ? 34 : 80, 150, 215);
  for (Spark& s : sparks)
    if (s.on) {
      s.life += dt;
      if (s.life > s.max) s.on = false;
      s.v = s.v * expf(-2.6f * dt), s.v.y += 46 * dt;
      s.p = s.p + s.v * dt;
    }
  if (landed > 0 && !lite && rnd() < dt * 26) burst(1, 150, 215);
}

static int cur = -1;
static V3 keyNow;
static float sweepNow;
static void bindProg(int k, const M4& m) {
  warm(k);
  if (!prog[k].asked) prog[k].ask();
  const Prog& p = prog[k];
  if (cur != k) {
    cur = k;
    glUseProgram(p.id);
    glUniformMatrix(p.u[U_VP], VP.m);
    glUniform3f(p.u[U_Eye], 0, 0, eyeD);
    glUniform3f(p.u[U_Key], keyNow.x, keyNow.y, keyNow.z);
    glUniform1f(p.u[U_Time], T);
    glUniform1f(p.u[U_Sweep], sweepNow);
    glUniform1i(p.u[U_Tex], 0);
    glUniform1i(p.u[U_Tex2], 1);
  }
  glUniformMatrix(p.u[U_M], m.m);
}
static void drawPiece(const Piece& q, const M4& m, float alpha, float dx = 0, float dy = 0) {
  int k = (int)q.kind;
  bindProg(k, m);
  const Prog& p = prog[k];
  glUniform4f(p.u[U_Pos], q.x + dx, q.y + dy, q.z, q.bill);
  glUniform2f(p.u[U_Half], q.hw, q.hh);
  glUniform4f(p.u[U_A], q.a[0], q.a[1], q.a[2], q.a[3]);
  glUniform4f(p.u[U_B], q.b[0], q.b[1], q.b[2], q.b[3]);
  glUniform4f(p.u[U_C], q.c[0], q.c[1], q.c[2], q.c[3]);
  glUniform4f(p.u[U_D], q.d[0], q.d[1], q.d[2], q.d[3]);
  glUniform3f(p.u[U_Tint], q.tint[0], q.tint[1], q.tint[2]);
  glUniform3f(p.u[U_Hot2], q.hot2[0], q.hot2[1], q.hot2[2]);
  glUniform1f(p.u[U_Hot], q.hot);
  glUniform1f(p.u[U_Alpha], alpha);
  glUniform1i(p.u[U_Type], (int)q.type);
  if (q.tex > 0) {
    glActiveTexture(0);
    glBindTexture(GL_TEXTURE_2D, (int)q.tex);
  }
  glDrawArraysInstanced(5 /* TRIANGLE_STRIP */, 0, 4, 1);
}

/** 한 장면. pw, ph = 캔버스 px */
EXPORT(frame) void frame(float dt, int pw, int ph) {
  T += dt;
  float k = fminf(1, dt * 5);
  key = key + (keyT - key) * k;
  keyNow = key + V3{34 * sinf(T * .53f), 22 * sinf(T * .71f), 0};
  // 빛줄기: 한 번 훑고 한참 쉰다
  float period = scene == S_CARD ? 2.3f : 6.5f, sp = scene == S_CARD ? T - FLY * .9f : T + 4.9f;
  float ph1 = sp < 0 ? 9 : fmodf(sp, period) / (scene == S_CARD ? 1.1f : 1.9f);
  sweepNow = ph1 > 1 ? 9.f : -1.25f + 2.5f * ph1;
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(pw, ph);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glClear(0, 0, 0, 0, GL_COLOR_BUFFER_BIT);
  glBindVertexArray(emptyVao);
  cur = -1;
  if (scene == S_CARD) stepCard(dt);
  float gone = leaveAt < T ? 1 - clampf((T - leaveAt) / .24f, 0, 1) : 1;
  int slabs = 0;
  for (int i = 0; i < nPieces; i++) slabs += (int)pieces[i].group == G_SLAB;
  int si = 0;
  for (int i = 0; i < nPieces; i++) {
    Piece& q = pieces[i];
    q.hot += (q.hotT - q.hot) * fminf(1, dt * 9);
    float age = T - q.delay, al = q.alpha * gone;
    if (age < 0) continue;
    switch ((int)q.group) {
      case G_FIX: drawPiece(q, I4, al * easeOut(age / .35f), 0, (1 - easeOut(age / .45f)) * -10.f); break;
      case G_FRONT: if (frontOn) drawPiece(q, cardM, al); break;
      case G_BACK: if (!frontOn) drawPiece(q, cardM, al); break;
      case G_SLAB: { // 옆면: 얇은 판을 쌓는다. 보이는 쪽이 나중에 오도록
        Piece s = q;
        s.z = frontOn ? -(float)(slabs - 1 - si) * q.pulse : -(float)si * q.pulse;
        s.d[0] = (float)(si & 1), si++;
        drawPiece(s, cardM, al);
        break;
      }
      case G_BEHIND: {
        M4 m = rigid({cardM.m[12], cardM.m[13], -60}, 0, 0, 1);
        drawPiece(q, m, al * smooth(0, .5f, age));
        break;
      }
      case G_SLIDE: {
        float e = easeOut(age / .45f);
        drawPiece(q, I4, al * e, (1 - e) * -110.f);
        break;
      }
      case G_BAND: q.a[2] = backOut(age / .34f) * (leaveAt < T ? gone : 1); drawPiece(q, I4, al); break;
      case G_RING: {
        float t = (T - FLY * .86f - q.pulse) / .62f;
        if (t > 0 && t < 1) q.a[1] = easeOut(t), drawPiece(q, rigid({cardX, cardY, -20}, 0, 0, 1), al);
        break;
      }
    }
  }
  if (scene == S_CARD) {
    Piece s{};
    s.kind = K_GLOW, s.a[0] = 4;
    s.tint[0] = sparkTint.x, s.tint[1] = sparkTint.y, s.tint[2] = sparkTint.z, s.hot2[0] = sparkHot.x, s.hot2[1] = sparkHot.y, s.hot2[2] = sparkHot.z;
    for (const Spark& p : sparks)
      if (p.on) {
        float u = p.life / p.max;
        s.x = p.p.x, s.y = p.p.y, s.z = p.p.z, s.hw = s.hh = p.size * (1.1f - .6f * u);
        drawPiece(s, I4, gone * (1 - u * u) * (.75f + .25f * sinf(p.life * 40 + p.size)));
      }
  }
}

// ---------------------------------------------------------------- 시작 로고
/** t = 시작한 뒤 초, hit = 타격 순간, swell = 음악이 다시 차오르는 순간, light = 전체 밝기(끝날 때 0 으로). hw, hh = 로고 그림 반크기(px), k = 자료 배율, split = 부제 경계 */
EXPORT(intro) void intro(float t, float dt, float hit, float swell, float light, int tex, float hw, float hh, float k, float split, int pw, int ph) {
  float u = t - hit;
  bool on = u > 0;
  float in = clampf(t / hit, 0, 1), glide = in * in * (3 - 2 * in), shake = on ? 7 * expf(-6 * u) : 0;
  T = t;
  float u2 = t - swell, rise = expf(-u2 * u2 * (u2 < 0 ? 5.f : 2.6f)); // 두 번째 물결: 차오를 때 더 가파르다
  sweepNow = u2 > -.55f ? -1.25f + 2.5f * (u2 + .55f) / 1.15f : u > .55f ? -1.25f + 2.5f * (u - .55f) / 1.35f : 9.f;
  float walk = easeOut(u / 2.4f);
  keyNow = {W * mixf(-.34f, .16f, walk), H * .30f, 300};
  Piece q{};
  q.kind = K_INTRO, q.tex = (float)tex, q.hw = W * .5f, q.hh = H * .5f;
  q.a[0] = hw, q.a[1] = hh, q.a[2] = k, q.a[3] = H * .02f + shake * sinf(u * 71);
  q.b[0] = smooth(.10f, hit * .8f, t) * (on ? .42f + .9f * expf(-u * 2.2f) + .62f * rise : 1);
  q.b[1] = on ? easeOut(u / .7f) : 0, q.b[2] = on ? expf(-u * 5.f) + .10f * rise : 0, q.b[3] = easeOut((u - .35f) / .9f);
  q.c[0] = W * mixf(-.36f, .02f, glide) + (on ? 40 * sinf(u * .9f) : 0), q.c[1] = H * (.02f + .10f * sinf(PI * in));
  q.c[2] = on ? 1.f + .05f * (1 - easeOut(u / .28f)) + .010f * u : 1.05f + .05f * (1 - in), q.c[3] = light;
  q.d[0] = on ? u : 0, q.d[1] = split, q.d[3] = .0000022f;
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(pw, ph);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glClear(0, 0, 0, 1, GL_COLOR_BUFFER_BIT);
  glBindVertexArray(emptyVao);
  cur = -1;
  drawPiece(q, I4, 1);
  // 불티: 타격 순간 글자에서 튀고, 그 뒤로는 아래에서 천천히 오른다
  auto spawn = [&](V3 p, V3 v, float life, float size) {
    for (Spark& s : sparks)
      if (!s.on) return void(s = {p, v, 0, life, size, true});
  };
  if (on && u - dt <= 0)
    for (int i = 0; i < 84; i++) {
      float x = rnd(-1, 1);
      spawn({x * hw * .94f, rnd(-.25f, .35f) * hh, 20}, {x * 300 + rnd(-160, 160), rnd(-60, 420), rnd(-60, 160)}, rnd(.6f, 1.7f), rnd(2.4f, 6.5f));
    }
  if (on && rnd() < dt * (22 + 70 * rise)) spawn({rnd(-.5f, .5f) * W, rnd(-.42f, -.05f) * H, 20}, {rnd(-20, 20), rnd(40, 110), 0}, rnd(1.2f, 2.6f), rnd(1.8f, 4.f));
  Piece s{};
  s.kind = K_GLOW, s.a[0] = 4, s.tint[0] = 1, s.tint[1] = .36f, s.tint[2] = .07f, s.hot2[0] = 1, s.hot2[1] = .84f, s.hot2[2] = .52f;
  for (Spark& p : sparks) {
    if (!p.on) continue;
    p.life += dt;
    if (p.life > p.max) { p.on = false; continue; }
    p.v = p.v * expf(-1.5f * dt), p.v.y -= 60 * dt * (p.size > 4 ? 1.f : -.2f), p.p = p.p + p.v * dt;
    float w = p.life / p.max;
    s.x = p.p.x, s.y = p.p.y, s.z = p.p.z, s.hw = s.hh = p.size * (1.2f - .6f * w);
    drawPiece(s, I4, light * (1 - w * w) * (.75f + .25f * sinf(p.life * 40 + p.size)));
  }
}

// ---------------------------------------------------------------- 동전
static float rot[8 * 16];
/** 자세 하나: 각도는 CSS 와 같은 뜻(도), x, y 는 px(위가 +), rad 는 반지름 px */
EXPORT(coin_pose) void coin_pose(int i, float rx, float ry, float rz, float x, float y, float rad) {
  const float D = PI / 180;
  float* m = rot + i * 16;
  V3 ax[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  for (int k = 0; k < 3; k++) {
    V3 q = rotZ(rotX(rotY(ax[k], ry * D), -rx * D), -rz * D);
    m[k * 4] = q.x, m[k * 4 + 1] = q.y, m[k * 4 + 2] = q.z, m[k * 4 + 3] = 0;
  }
  m[12] = x, m[13] = y, m[14] = 0, m[15] = rad;
}
EXPORT(coin_draw) void coin_draw(float t, int n, int texA, int texB, float glow, float pxSize, int pw, int ph) {
  T = t;
  keyNow = {-190, 260, 380};
  sweepNow = 9;
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(pw, ph);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glClear(0, 0, 0, 0, GL_COLOR_BUFFER_BIT);
  glBindVertexArray(emptyVao);
  cur = -1;
  bindProg(K_COIN, I4);
  const Prog& p = prog[K_COIN];
  glUniformMatrices(p.u[U_Rot], rot, n);
  glActiveTexture(1);
  glBindTexture(GL_TEXTURE_2D, texB);
  slot.kind = K_COIN, slot.tex = (float)texA, slot.hw = W * .5f, slot.hh = H * .5f;
  slot.a[0] = (float)n, slot.a[1] = .105f, slot.a[2] = pxSize, slot.a[3] = glow, slot.d[3] = .000004f;
  drawPiece(slot, I4, 1);
}

// ---------------------------------------------------------------- 구슬 한 알 (굽기: tools/bake-orbs.html, 뽑기 장면: src/pouch.js)
static void orbAlone(int type, int tex, float t, float jx, float jy, float jit, int size, int steps, float octaves, float hot, float edge, const M4& turn) {
  begin(S_FLAT, (float)size, (float)size, 0);
  Piece q = slot;
  q.kind = K_ORB, q.type = (float)type, q.tex = (float)tex, q.hw = q.hh = size * .545f; // 유리 공이 칸을 거의 꽉 채운다
  q.a[0] = (float)steps, q.a[1] = jit, q.a[2] = 1, q.a[3] = octaves, q.b[0] = jx, q.b[1] = jy, q.c[0] = edge;
  q.bill = 1, q.hot = hot;
  T = t, sweepNow = 9, keyNow = {-240, 300, 420};
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(size, size);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glClear(0, 0, 0, 0, GL_COLOR_BUFFER_BIT);
  glBindVertexArray(emptyVao);
  cur = -1;
  drawPiece(q, turn, 1);
}
EXPORT(orb_shot) void orb_shot(int type, int tex, float t, float jx, float jy, float jit, int size) { orbAlone(type, tex, t, jx, jy, jit, size, 64, 5, .7f, .005f, I4); }
/** 도는 구슬: 속과 문양이 yaw(좌우), tilt(앞뒤) 만큼 돌아간다 */
EXPORT(orb_spin) void orb_spin(int type, int tex, float t, int size, float yaw, float tilt, float hot) { orbAlone(type, tex, t, 0, 0, .5f, size, 34, 4, hot, 2.6f / size, rigid({0, 0, 0}, tilt, yaw, 1)); }
