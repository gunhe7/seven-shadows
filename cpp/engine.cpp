// SHADOWS 3D 판: C++ 로 짠 작은 렌더러. WebAssembly 로 빌드해 WebGL2 로 그린다.
// 빌드: npm run build:3d  (결과물 src/board3d.wasm 은 저장소에 함께 둔다)
//
// 좌표: 칸 폭 = 1, x 오른쪽 / y 위 / z 보는 사람 쪽. 판의 윗면이 y = 0.
// 판을 180도 돌려 보는 경우(uFlip = -1)에는 판 좌표에 -1 을 곱해 놓고 카메라와 빛은 그대로 둔다.
#include <string.h>
#include "gl.hpp"
#include "math3d.hpp"
#include "mesh.hpp"
#include "shaders.hpp"

#define EXPORT(name) extern "C" __attribute__((export_name(#name)))

// ---------------------------------------------------------------- 셰이더 프로그램
enum Uni {
  U_VP, U_Flip, U_Eye, U_KeyPos, U_LightVP, U_Shadow, U_Env, U_Time, U_EnvOn, U_ShadowPx, U_Taps, U_A, U_B, U_Refl, U_Ext, U_Res, U_ReflOn,
  U_Mirror, U_Right, U_Up, U_T, U_Px, U_First, U_K, U_Bloom, U_Exposure, U_Slab, U_Cut, U_Tag, U_COUNT
};
static const char* const UNAME[U_COUNT] = {"uVP", "uFlip", "uEye", "uKeyPos", "uLightVP", "uShadow", "uEnv", "uTime", "uEnvOn", "uShadowPx", "uTaps", "uA", "uB", "uRefl", "uExt", "uRes", "uReflOn",
                                           "uMirror", "uRight", "uUp", "uT", "uPx", "uFirst", "uK", "uBloom", "uExposure", "uSlab", "uCut", "uTag"};
struct Prog {
  int id = 0, u[U_COUNT];
  void make(const char* vs, const char* fs) {
    int v = glCreateShader(GL_VERTEX_SHADER), f = glCreateShader(GL_FRAGMENT_SHADER), h = (int)strlen(HEAD);
    glShaderSource(v, HEAD, h, vs, (int)strlen(vs));
    glShaderSource(f, HEAD, h, fs, (int)strlen(fs));
    id = glCreateProgram(v, f);
    for (int i = 0; i < U_COUNT; i++) u[i] = glUniformLocation(id, UNAME[i], (int)strlen(UNAME[i]));
  }
  void use() const { glUseProgram(id); }
};
static Prog pBoard, pPiece, pDepth, pDecal, pPart, pDown, pUp, pFinal;

// ---------------------------------------------------------------- 화면 버퍼
struct Tex { int id = 0, w = 0, h = 0; };
static int colorFmt = GL_RGBA16F, colorType = GL_HALF_FLOAT;
static Tex makeTex(int w, int h, int ifmt, int fmt, int type, int minf, int magf) {
  Tex t{glCreateTexture(), w, h};
  glBindTexture(GL_TEXTURE_2D, t.id);
  glTexImage(0, ifmt, w, h, fmt, type);
  glTexParam(GL_TEXTURE_MIN_FILTER, minf);
  glTexParam(GL_TEXTURE_MAG_FILTER, magf);
  glTexParam(GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParam(GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return t;
}
static int makeFbo(const Tex& t) {
  int f = glCreateFramebuffer();
  glBindFramebuffer(GL_FRAMEBUFFER, f);
  glFramebufferTexture(GL_COLOR_ATTACHMENT0, t.id);
  return f;
}
constexpr int BLOOM = 5;
static struct {
  int w = 0, h = 0;
  int msFbo = 0, msColor = 0, msDepth = 0, fbo = 0;
  Tex color, bloom[BLOOM], refl;
  int bloomFbo[BLOOM] = {}, reflFbo = 0, reflDepth = 0;
} rt;
static int quality = 2; // 2 = PC, 1 = 휴대폰, 0 = 느린 기기
static Tex shadowTex, texA, texB;
static int shadowFbo = 0, envTex = 0, tagTex = 0, emptyVao = 0;
static bool envReady = false;

// ---------------------------------------------------------------- 도형 버퍼
struct Inst { float pos[4], a[4], b[4], c[4]; };
struct Model {
  int vao = 0, ibuf = 0, n = 0, cap = 0;
  void upload(const Builder& b, int maxInst) {
    vao = glCreateVertexArray();
    glBindVertexArray(vao);
    int vb = glCreateBuffer(), ib = glCreateBuffer();
    glBindBuffer(GL_ARRAY_BUFFER, vb);
    glBufferData(GL_ARRAY_BUFFER, b.m.v, b.m.nv * (int)sizeof(Vtx), GL_STATIC_DRAW);
    const int st = sizeof(Vtx);
    glVertexAttrib(0, 3, st, 0, 0);
    glVertexAttrib(1, 3, st, 12, 0);
    glVertexAttrib(2, 2, st, 24, 0);
    glVertexAttrib(3, 3, st, 32, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, b.m.idx, b.m.ni * 4, GL_STATIC_DRAW);
    n = b.m.ni;
    if (maxInst) instances(maxInst);
    glBindVertexArray(0);
  }
  void instances(int maxInst) {
    ibuf = glCreateBuffer(), cap = maxInst;
    glBindBuffer(GL_ARRAY_BUFFER, ibuf);
    glBufferData(GL_ARRAY_BUFFER, nullptr, maxInst * (int)sizeof(Inst), GL_DYNAMIC_DRAW);
    for (int i = 0; i < 4; i++) glVertexAttrib(4 + i, 4, sizeof(Inst), i * 16, 1);
  }
  void fill(const Inst* p, int k) const {
    if (!k) return;
    glBindBuffer(GL_ARRAY_BUFFER, ibuf);
    glBufferSubData(GL_ARRAY_BUFFER, 0, p, k * (int)sizeof(Inst));
  }
  void draw(int k) const {
    if (!k) return;
    glBindVertexArray(vao);
    glDrawElementsInstanced(GL_TRIANGLES, n, GL_UNSIGNED_INT, 0, k);
  }
};
static Model mBoard, mPiece, mBarrier, mOrn, mSeal, mTag;
struct Quads { // 점 4개 + 인스턴스 자료
  int vao = 0, buf = 0;
  void make(int maxInst) {
    vao = glCreateVertexArray(), buf = glCreateBuffer();
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    glBufferData(GL_ARRAY_BUFFER, nullptr, maxInst * 48, GL_DYNAMIC_DRAW);
    for (int i = 0; i < 3; i++) glVertexAttrib(4 + i, 4, 48, i * 16, 1);
    glBindVertexArray(0);
  }
  void draw(const float* p, int k) const {
    if (!k) return;
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    glBufferSubData(GL_ARRAY_BUFFER, 0, p, k * 48);
    glDrawArraysInstanced(5 /* TRIANGLE_STRIP */, 0, 4, k);
  }
};
static Quads qDecal, qPart;
struct Quad { float pos[4], col[4], s[4]; };

// ---------------------------------------------------------------- 장면 상태
constexpr int MAXU = 32, MAXB = 24, MAXMARK = 200, MAXP = 420, MAXD = 420;
enum { F_ALIVE = 1, F_REAL = 2, F_EXPOSED = 4, F_SMOKED = 8, F_TRACKED = 16, F_SELECTED = 32, F_PICK = 64, F_TARGET = 128, F_MEMO = 256 /* 비트 8, 9 = 메모 0..3 */ };
struct Unit {
  bool used = false, gone = false;
  int r = 0, c = 0, team = 0, flags = 0;
  V3 from{}, to{}, pos{};
  float t = 1, dur = .4f, hop = 0, land = 9, wait = 0;
  float sel = 0, pick = 0, targ = 0, ghost = 0, real = 0, dis = 1, leanX = 0, leanZ = 0, phase = 0, smokeT = 0;
  int memo = 0;                               // 지금 보이는 메모 글자
  float memoK = 0, memoTurn = 1, memoLit = 0; // 크기, 뒤집힌 정도, 번쩍임
};
static Unit units[MAXU];
struct Barrier { bool used, keep; int r, c; float k, phase; };
static Barrier bars[MAXB];
struct Mark { int r, c, kind, team; float born; bool keep; };
static Mark marks[MAXMARK];
static int nMarks = 0;
struct Part { V3 p, v, col; float size, grow, life, max, alpha, rot, vr, grav, seed; int kind; };
static Part parts[MAXP];
struct Wave { V3 p, col; float t, dur, size; };
static Wave waves[24];

static float now = 0, flip = 1;
static M4 VP, lightVP;
static V3 eye, camRight, camUp;
static const V3 KEY = {-4.6f, 9.2f, -6.9f};
static float camElev = 52.f * PI / 180, camFov = 24.f * PI / 180, camDist = 25.f;
static float boxRatio = .75f;
static float outBuf[16], unitOut[MAXU * 6];
static struct { int w = 1, h = 1; float bx = 0, by = 0, bw = 1, bh = 1; } view;

static V3 cellPos(int r, int c) { return {cellX(r, (float)c) * flip, 0, cellZ((float)r) * flip}; }
static const V3 TEAM[2] = {{.16f, .36f, 1.f}, {1.f, .12f, .10f}};
static const V3 GOLDC = {1.f, .72f, .28f};
static const V3 MEMOC[4] = {{0, 0, 0}, {.50f, .66f, 1.f}, {.66f, .26f, 1.f}, {1.f, .50f, .10f}};
static const V3 SEAL_AT = {0, .675f, .44f}; // 말 발밑에서 가슴 앞 인장까지

static Part* spawn() {
  static int at = 0;
  for (int i = 0; i < MAXP; i++) {
    at = (at + 1) % MAXP;
    if (parts[at].life <= 0) return &parts[at];
  }
  return nullptr;
}
static void spark(V3 p, V3 v, V3 col, float size, float life, float grav, float alpha = 1) {
  if (Part* q = spawn()) *q = {p, v, col, size, 0, life, life, alpha, 0, 0, grav, rnd(), 0};
}
static void smoke(V3 p, V3 v, V3 col, float size, float grow, float life, float alpha) {
  if (Part* q = spawn()) *q = {p, v, col, size, grow, life, life, alpha, rnd(0, 6), rnd(-.5f, .5f), 0, rnd(), 1};
}
static void wave(V3 p, V3 col, float dur, float size) {
  Wave* w = &waves[0];
  for (Wave& q : waves)
    if (q.t >= q.dur) { w = &q; break; }
  *w = {{p.x, .02f, p.z}, col, 0, dur, size};
}
static void sparks(V3 p, V3 col, int n, float sp, float up, float size) {
  for (int i = 0; i < n; i++) {
    float a = rnd(0, 2 * PI), s = sp * rnd(.25f, 1);
    spark(p, {cosf(a) * s, up * rnd(.3f, 1), sinf(a) * s}, col, size * rnd(.5f, 1.2f), rnd(.45f, 1.1f), -3.4f);
  }
}

// ---------------------------------------------------------------- 카메라: 석판의 화면 크기가 지정한 상자에 꼭 맞게
static struct { V3 eye, at; float fov = 0; } freeCam; // fov = 0 이면 쓰지 않는다
static void updateCamera() {
  M4 LV = lookAt(KEY, {0, 0, .2f}, {0, 0, -1});
  lightVP = perspective(66.f * PI / 180, 1.12f, 5, 21) * LV;
  if (freeCam.fov > 0) {
    M4 V = lookAt(eye = freeCam.eye, freeCam.at, {0, 1, 0});
    camRight = {V.m[0], V.m[4], V.m[8]}, camUp = {V.m[1], V.m[5], V.m[9]};
    VP = perspective(freeCam.fov, (float)view.w / view.h, .8f, 60) * V;
    return;
  }
  V3 at = {0, 0, .1f};
  eye = at + V3{0, sinf(camElev), cosf(camElev)} * camDist;
  M4 V = lookAt(eye, at, {0, 1, 0}), P = perspective(camFov, 1, 8, 60), B = P * V;
  camRight = {V.m[0], V.m[4], V.m[8]}, camUp = {V.m[1], V.m[5], V.m[9]};
  float x0 = 9, x1 = -9, y0 = 9, y1 = -9;
  auto add = [&](V3 p) {
    V4 q = mul(B, p);
    float x = q.x / q.w, y = q.y / q.w;
    x0 = fminf(x0, x), x1 = fmaxf(x1, x), y0 = fminf(y0, y), y1 = fmaxf(y1, y);
  };
  for (int i = 0; i < 4; i++) {
    float sx = i & 1 ? 1.f : -1.f, sz = i & 2 ? 1.f : -1.f;
    add({sx * SLAB_X, SLAB_Y, sz * (SLAB_Z - SLAB_CUT)}), add({sx * (SLAB_X - SLAB_CUT), SLAB_Y, sz * SLAB_Z});
    add({sx * (SLAB_X - SLAB_CUT), SLAB_Y - SLAB_H, sz * SLAB_Z});
  }
  add({0, .98f, cellZ(0)}); // 맨 뒷줄 말의 머리
  boxRatio = (y1 - y0) / (x1 - x0);
  float k = fminf(view.bw / (x1 - x0), view.bh / (y1 - y0));
  float W = (float)view.w, H = (float)view.h;
  float sx = 2 * k / W, sy = 2 * k / H;
  float tx = ((view.bx + view.bw * .5f) / W * 2 - 1) - (x0 + x1) * .5f * sx;
  float ty = (1 - (view.by + view.bh * .5f) / H * 2) - (y0 + y1) * .5f * sy;
  M4 F = M4::zero();
  F.m[0] = sx, F.m[5] = sy, F.m[10] = 1, F.m[15] = 1, F.m[12] = tx, F.m[13] = ty;
  VP = F * B;
}

static void freeTargets() {
  if (!rt.w) return;
  glDeleteFramebuffer(rt.msFbo), glDeleteFramebuffer(rt.fbo), glDeleteFramebuffer(rt.reflFbo);
  glDeleteRenderbuffer(rt.msColor), glDeleteRenderbuffer(rt.msDepth), glDeleteRenderbuffer(rt.reflDepth);
  glDeleteTexture(rt.color.id), glDeleteTexture(rt.refl.id);
  for (int i = 0; i < BLOOM; i++) glDeleteTexture(rt.bloom[i].id), glDeleteFramebuffer(rt.bloomFbo[i]);
}
static void makeTargets(int w, int h) {
  freeTargets();
  rt.w = w, rt.h = h;
  int samples = quality >= 1 ? 4 : 0;
  rt.msFbo = glCreateFramebuffer();
  glBindFramebuffer(GL_FRAMEBUFFER, rt.msFbo);
  rt.msColor = glCreateRenderbuffer(), rt.msDepth = glCreateRenderbuffer();
  glRenderbufferStorage(rt.msColor, samples, colorFmt, w, h);
  glRenderbufferStorage(rt.msDepth, samples, GL_DEPTH_COMPONENT24, w, h);
  glFramebufferRenderbuffer(GL_COLOR_ATTACHMENT0, rt.msColor);
  glFramebufferRenderbuffer(GL_DEPTH_ATTACHMENT, rt.msDepth);
  rt.color = makeTex(w, h, colorFmt, GL_RGBA, colorType, GL_LINEAR, GL_LINEAR);
  rt.fbo = makeFbo(rt.color);
  int bw = w, bh = h;
  for (int i = 0; i < BLOOM; i++) {
    bw = bw > 3 ? bw / 2 : 2, bh = bh > 3 ? bh / 2 : 2;
    rt.bloom[i] = makeTex(bw, bh, colorFmt, GL_RGBA, colorType, GL_LINEAR, GL_LINEAR);
    rt.bloomFbo[i] = makeFbo(rt.bloom[i]);
  }
  int d = quality == 2 ? 2 : 3;
  rt.refl = makeTex(w / d + 1, h / d + 1, colorFmt, GL_RGBA, colorType, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
  glGenerateMipmap();
  rt.reflFbo = makeFbo(rt.refl);
  rt.reflDepth = glCreateRenderbuffer();
  glRenderbufferStorage(rt.reflDepth, 0, GL_DEPTH_COMPONENT16, rt.refl.w, rt.refl.h);
  glFramebufferRenderbuffer(GL_DEPTH_ATTACHMENT, rt.reflDepth);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ---------------------------------------------------------------- 시작
constexpr float EXT_X = 5.76f, EXT_Z = 5.04f;
static void bakeStone() {
  int S = quality == 2 ? 2048 : 1024, T = S * 7 / 8;
  Prog p1, p2;
  p1.make(BAKE_VS, BAKE_FS), p2.make(BAKE_VS, BAKE2_FS);
  texA = makeTex(S, T, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
  Tex tmp = makeTex(S, T, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST, GL_NEAREST);
  texB = makeTex(S, T, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
  int f = makeFbo(texA);
  glFramebufferTexture(GL_COLOR_ATTACHMENT0 + 1, tmp.id);
  glDrawBuffers(2);
  glViewport(S, T);
  glBindVertexArray(emptyVao);
  p1.use();
  glUniform2f(p1.u[U_Ext], EXT_X, EXT_Z), glUniform2f(p1.u[U_Slab], SLAB_X, SLAB_Z), glUniform1f(p1.u[U_Cut], SLAB_CUT);
  glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
  int f2 = makeFbo(texB);
  p2.use();
  glActiveTexture(0), glBindTexture(GL_TEXTURE_2D, tmp.id);
  glUniform1i(p2.u[U_T], 0), glUniform2f(p2.u[U_Ext], EXT_X, EXT_Z);
  glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
  for (int id : (const int[]){texA.id, texB.id}) glBindTexture(GL_TEXTURE_2D, id), glGenerateMipmap(), glTexAniso(quality == 2 ? 8 : 4);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glDeleteFramebuffer(f), glDeleteFramebuffer(f2), glDeleteTexture(tmp.id);
}

EXPORT(init) void init(int q, int hasFloat) {
  quality = q;
  if (!hasFloat) colorFmt = GL_RGBA8, colorType = GL_UNSIGNED_BYTE;
  emptyVao = glCreateVertexArray();
  Builder b;
  buildBoard(b), mBoard.upload(b, 0);
  b = Builder(), buildPiece(b), mPiece.upload(b, MAXU);
  b = Builder(), buildBarrier(b), mBarrier.upload(b, MAXB);
  b = Builder(), buildOrnament(b), mOrn.upload(b, 4);
  b = Builder(), buildSeal(b), mSeal.upload(b, MAXU);
  b = Builder(), buildTag(b), mTag.upload(b, MAXU);
  qDecal.make(MAXD), qPart.make(MAXP);
  pBoard.make(BOARD_VS, BOARD_FS), pPiece.make(PIECE_VS, PIECE_FS), pDepth.make(PIECE_VS, DEPTH_FS);
  pDecal.make(DECAL_VS, DECAL_FS), pPart.make(PART_VS, PART_FS);
  pDown.make(BAKE_VS, DOWN_FS), pUp.make(BAKE_VS, UP_FS), pFinal.make(BAKE_VS, FINAL_FS);
  bakeStone();
  int S = q == 2 ? 2048 : 1024;
  shadowTex = makeTex(S, S, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_LINEAR, GL_LINEAR);
  glTexParam(GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
  shadowFbo = glCreateFramebuffer();
  glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
  glFramebufferTexture(GL_DEPTH_ATTACHMENT, shadowTex.id);
  glDrawBuffers(0);
  Tex e = makeTex(1, 1, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST, GL_NEAREST);
  envTex = e.id;
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  updateCamera();
}
/** 배경 그림(이미 올린 텍스처)을 반사에 쓴다 */
EXPORT(set_env) void set_env(int tex) { envTex = tex, envReady = true; }
/** 번호 명패의 글자 그림 (8 x 4 칸, i번째 말 = i번째 칸. R = 글자, G = 번진 높이) */
EXPORT(set_tags) void set_tags(int tex) { tagTex = tex; }
/** 낮출 때만 부른다: 그림자 표본 수와 반사를 줄인다 */
EXPORT(set_quality) void set_quality(int q) {
  quality = q;
  if (rt.w) makeTargets(rt.w, rt.h);
}
/** 캔버스 크기(px)와 그 안에서 판이 들어갈 상자 */
EXPORT(resize) void resize(int w, int h, float bx, float by, float bw, float bh) {
  view.w = w, view.h = h, view.bx = bx, view.by = by, view.bw = bw, view.bh = bh;
  if (w != rt.w || h != rt.h) makeTargets(w, h);
  updateCamera();
}
/** 그림 굽기용 카메라 (tools/bake-guide.html): 판 전체 대신 원하는 자리에서 본다. fov(도) = 0 이면 원래대로 */
EXPORT(look) void look(float ex, float ey, float ez, float ax, float ay, float az, float fov) {
  freeCam.eye = {ex, ey, ez}, freeCam.at = {ax, ay, az}, freeCam.fov = fov * PI / 180;
  updateCamera();
}
EXPORT(aspect) float aspect() { return boxRatio; }
EXPORT(set_flip) void set_flip(int f) {
  float n = f ? -1.f : 1.f;
  if (n == flip) return;
  flip = n;
  for (Unit& u : units)
    if (u.used) u.t = 1, u.pos = u.from = u.to = cellPos(u.r, u.c);
}

// ---------------------------------------------------------------- 게임에서 받는 상태
EXPORT(reset) void reset() {
  for (Unit& u : units) u = Unit();
  for (Barrier& b : bars) b.used = false;
  for (Part& p : parts) p.life = 0;
  nMarks = 0;
}
EXPORT(set_unit) void set_unit(int i, int r, int c, int team, int flags) {
  if (i < 0 || i >= MAXU) return;
  Unit& u = units[i];
  if (!u.used) {
    if (!(flags & F_ALIVE)) return;
    u = Unit();
    u.used = true, u.phase = rnd(), u.wait = .15f + i * .028f;
    u.pos = u.from = u.to = cellPos(r, c), u.r = r, u.c = c;
  } else if ((u.r != r || u.c != c) && !u.gone) {
    u.from = u.pos, u.from.y = 0, u.to = cellPos(r, c), u.r = r, u.c = c;
    float d = len(u.to - u.from);
    u.t = 0, u.dur = clampf(.34f + d * .085f, .4f, .85f), u.hop = clampf(.20f + d * .13f, .3f, 1.15f);
  }
  if ((u.flags & F_ALIVE) && !(flags & F_ALIVE)) { // 처단: 타오르며 흩어진다
    wave(u.pos, {1.f, .3f, .12f}, .8f, 1.7f);
    sparks(u.pos + V3{0, .5f, 0}, {1.f, .45f, .15f}, 46, 2.3f, 3.2f, .05f);
    for (int k = 0; k < 8; k++) smoke(u.pos + V3{rnd(-.2f, .2f), rnd(.1f, .8f), rnd(-.2f, .2f)}, {rnd(-.3f, .3f), rnd(.3f, .8f), rnd(-.3f, .3f)}, {.05f, .035f, .09f}, .22f, .5f, rnd(.8f, 1.5f), .55f);
  }
  u.team = team, u.flags = flags;
}
EXPORT(marks_begin) void marks_begin() {
  for (int i = 0; i < nMarks; i++) marks[i].keep = false;
}
EXPORT(mark) void mark(int r, int c, int kind, int team) {
  for (int i = 0; i < nMarks; i++)
    if (marks[i].r == r && marks[i].c == c && marks[i].kind == kind && marks[i].team == team) return void(marks[i].keep = true);
  if (nMarks < MAXMARK) marks[nMarks++] = {r, c, kind, team, 0, true};
}
EXPORT(marks_end) void marks_end() {
  int k = 0;
  for (int i = 0; i < nMarks; i++)
    if (marks[i].keep) marks[k++] = marks[i];
  nMarks = k;
}
EXPORT(barriers_begin) void barriers_begin() {
  for (Barrier& b : bars) b.keep = false;
}
EXPORT(barrier) void barrier(int r, int c) {
  Barrier* slot = nullptr;
  for (Barrier& b : bars) {
    if (b.used && b.r == r && b.c == c) return void(b.keep = true);
    if (!b.used && !slot) slot = &b;
  }
  if (!slot) return;
  *slot = {true, true, r, c, 0, rnd()};
  V3 p = cellPos(r, c);
  wave(p, {.55f, .25f, 1.f}, .7f, 1.3f);
  sparks(p, {.55f, .3f, 1.f}, 16, 1.6f, 2.2f, .045f);
  for (int k = 0; k < 6; k++) smoke(p + V3{rnd(-.3f, .3f), .08f, rnd(-.3f, .3f)}, {rnd(-.5f, .5f), .25f, rnd(-.5f, .5f)}, {.10f, .08f, .15f}, .2f, .45f, rnd(.6f, 1.1f), .5f);
}
/** 0 = 처형 타격, 1 = 스캔 파동, 2 = 치환 */
EXPORT(burst) void burst(int r, int c, int kind, int team) {
  V3 p = cellPos(r, c), col = kind == 0 ? V3{1.f, .4f, .12f} : TEAM[team & 1];
  if (kind == 0) wave(p, col, .7f, 1.5f), sparks(p + V3{0, .55f, 0}, {1.f, .62f, .25f}, 40, 2.8f, 2.8f, .05f);
  else if (kind == 1) wave(p, col, .9f, 1.05f), sparks(p, col, 5, .5f, 1.5f, .035f);
  else wave(p, col, .9f, 1.35f), sparks(p + V3{0, .2f, 0}, col, 22, 1.1f, 3.f, .045f);
}

// ---------------------------------------------------------------- 매 장면 계산
static Inst instP[MAXU], instB[MAXB], instO[4], instS[MAXU], instT[MAXU];
static Quad decals[MAXD], quads[MAXP];
static int nP = 0, nB = 0, nD = 0, nQ = 0, nS = 0;
static bool busy = false;

static void decal(V3 p, float size, V3 col, float alpha, int kind, float born = 1, float seed = 0) {
  if (nD < MAXD) decals[nD++] = {{p.x, p.y, p.z, size}, {col.x, col.y, col.z, alpha}, {(float)kind, born, seed, 0}};
}
static float toward(float v, float goal, float dt, float speed) {
  float k = 1 - expf(-dt * speed), n = v + (goal - v) * k;
  if (fabsf(goal - n) > .01f) busy = true;
  return fabsf(goal - n) < .002f ? goal : n;
}
/** 메모 인장: 찍으면 튀어나오고, 바꾸면 동전처럼 뒤집히며 글자가 바뀌고, 지우면 줄어든다 */
static void stepSeal(Unit& u, V3 at, float dt) {
  int want = u.flags & F_ALIVE ? u.flags / F_MEMO & 3 : 0;
  V3 p = at + SEAL_AT + V3{0, .010f * sinf(now * 1.9f + u.phase * 17), 0};
  auto flash = [&](int n) { u.memoLit = 1, sparks(p, MEMOC[u.memo], n, .7f, 1.3f, .026f); };
  if (want && !u.memo) u.memo = want, u.memoK = 0, u.memoTurn = 1, flash(9);
  if (want && want != u.memo && u.memoTurn >= 1) u.memoTurn = 0;
  if (u.memoTurn < 1) {
    busy = true;
    float was = u.memoTurn;
    u.memoTurn = fminf(1, was + dt / .38f);
    if (was < .5f && u.memoTurn >= .5f && want) u.memo = want, flash(7);
  }
  u.memoK = toward(u.memoK, want ? 1.f : 0.f, dt, want ? 9.f : 13.f), u.memoLit = toward(u.memoLit, 0, dt, 5);
  if (!want && u.memoK < .02f) u.memo = 0, u.memoK = 0;
  if (!u.memo) return;
  float e = u.memoTurn * u.memoTurn * (3 - 2 * u.memoTurn), k = 1.15f * u.memoK * (1 + .45f * sinf(PI * u.memoK)) * (1 - .12f * sinf(PI * e));
  instS[nS++] = {{p.x, p.y, p.z, 1}, {0, 0, 0, u.phase}, {(float)u.memo, u.memoLit, 0, 0}, {e < .5f ? e * PI : (e - 1) * PI, k, 0, 0}};
  // 인장 뒤로 번지는 빛 (인장보다 살짝 뒤라 앞면을 덮지 않는다)
  V3 back = p - V3{0, .62f, .78f} * .09f, col = MEMOC[u.memo];
  if (nQ < MAXP) quads[nQ++] = {{back.x, back.y, back.z, .55f * k}, {col.x, col.y, col.z, (u.memo == 1 ? .30f : .55f) + .5f * u.memoLit}, {0, 0, 0, 0}};
}
static void stepUnits(float dt) {
  nP = nS = 0;
  for (int i = 0; i < MAXU; i++) {
    Unit& u = units[i];
    if (!u.used || u.gone) continue;
    bool alive = u.flags & F_ALIVE;
    if (alive && u.dis > 0) { // 등장: 어둠에서 맺힌다
      busy = true;
      if (u.wait > 0) u.wait -= dt;
      else u.dis = fmaxf(0, u.dis - dt * 1.5f);
    }
    if (!alive) {
      busy = true;
      u.dis += dt * .95f;
      if (rnd() < dt * 60) spark(u.pos + V3{rnd(-.25f, .25f), clampf(1 - u.dis, 0, 1) * 1.1f, rnd(-.2f, .2f)}, {rnd(-.2f, .2f), rnd(.5f, 1.3f), rnd(-.2f, .2f)}, {1.f, .42f, .12f}, rnd(.02f, .05f), rnd(.5f, 1.2f), .3f);
      if (u.dis > 1.15f) { u.gone = true; continue; }
    }
    V3 prev = u.pos;
    float air = 0;
    if (u.t < 1) {
      busy = true;
      u.t = fminf(1, u.t + dt / u.dur);
      float e = u.t * u.t * (3 - 2 * u.t);
      u.pos = mix3(u.from, u.to, e);
      air = sinf(PI * u.t) * u.hop;
      if (u.t >= 1) {
        u.land = 0;
        for (int k = 0; k < 7; k++) {
          float a = rnd(0, 2 * PI);
          smoke(u.to + V3{cosf(a) * .3f, .05f, sinf(a) * .3f}, {cosf(a) * .7f, .12f, sinf(a) * .7f}, {.09f, .07f, .14f}, .12f, .35f, rnd(.4f, .7f), .4f);
        }
        wave(u.to, TEAM[u.team & 1], .5f, .95f);
      }
    }
    if (u.land < 1.2f) busy = true, u.land += dt;
    V3 vel = (u.pos - prev) * (1 / fmaxf(dt, .001f));
    u.leanX = toward(u.leanX, clampf(vel.z * .09f, -.4f, .4f), dt, 12), u.leanZ = toward(u.leanZ, clampf(-vel.x * .09f, -.4f, .4f), dt, 12);
    u.sel = toward(u.sel, u.flags & F_SELECTED ? 1.f : 0.f, dt, 10), u.pick = toward(u.pick, u.flags & F_PICK ? 1.f : 0.f, dt, 8);
    u.targ = toward(u.targ, u.flags & F_TARGET ? 1.f : 0.f, dt, 10), u.real = toward(u.real, u.flags & F_REAL ? 1.f : 0.f, dt, 7);
    u.ghost = toward(u.ghost, u.flags & F_SMOKED ? 1.f : u.flags & F_EXPOSED ? .55f : 0.f, dt, 6);
    float squash = 1 - .20f * sinf(clampf(u.land * 3.2f, 0, 1) * PI) * expf(-u.land * 2.f);
    float y = air + u.sel * (.17f + .022f * sinf(now * 3.1f)), dis = clampf(u.dis, 0, 1.2f);
    Inst& q = instP[nP++];
    q = {{u.pos.x, y, u.pos.z, 1.f}, {(float)(u.team & 1), u.real, dis, u.phase}, {u.sel, u.pick, u.targ, u.ghost}, {0, squash, u.leanX, u.leanZ}};
    instT[nP - 1] = {{q.pos[0], q.pos[1], q.pos[2], 1}, {q.a[0], q.a[1], q.a[2], q.a[3]}, {q.b[0], q.b[1], q.b[2], q.b[3]}, {(float)i, 0, 0, 0}};
    stepSeal(u, {u.pos.x, y, u.pos.z}, dt);
    // 바닥: 닿은 그림자 + 팀 색 빛 웅덩이
    float vis = 1 - clampf(dis, 0, 1), up = 1 / (1 + y * 2.2f);
    V3 foot = {u.pos.x, .004f, u.pos.z};
    decal(foot, .66f, {0, 0, 0}, .85f * vis * up, 9);
    V3 glow = mix3(TEAM[u.team & 1], GOLDC, u.real * .8f);
    decal({foot.x, .006f, foot.z}, .92f + .25f * u.sel, glow, (.20f + .26f * u.sel + .12f * u.real) * vis, 8);
    if (u.sel > .02f) decal({foot.x, .012f, foot.z}, .62f, {1.f, .84f, .5f}, u.sel, 6, 1, u.phase * 9);
    if (u.targ > .02f) decal({foot.x, .013f, foot.z}, .64f, {1.f, .16f, .10f}, u.targ, 7, 1, u.phase * 9);
    if (u.flags & F_TRACKED && alive) decal({foot.x, .010f, foot.z}, .62f, {.35f, 1.f, .62f}, .8f, 10, 1, u.phase * 9);
    if (u.flags & F_SMOKED && alive) {
      u.smokeT -= dt;
      if (u.smokeT <= 0) {
        u.smokeT = .16f;
        float a = rnd(0, 2 * PI);
        smoke(u.pos + V3{cosf(a) * .28f, rnd(.05f, .5f), sinf(a) * .28f}, {-sinf(a) * .22f, rnd(.08f, .25f), cosf(a) * .22f}, {.13f, .11f, .20f}, .24f, .16f, rnd(1.4f, 2.4f), .34f);
      }
    }
  }
}
static void stepScene(float dt) {
  nD = nQ = nB = 0;
  busy = false;
  stepUnits(dt);
  for (Barrier& b : bars) {
    if (!b.used) continue;
    b.k = toward(b.k, b.keep ? 1.f : 0.f, dt, b.keep ? 7.f : 9.f);
    if (!b.keep && b.k < .02f) { b.used = false; continue; }
    V3 p = cellPos(b.r, b.c);
    instB[nB++] = {{p.x, (b.k - 1) * 1.15f, p.z, 1.f}, {0, 0, 0, b.phase}, {0, 0, 0, 0}, {b.phase * 6.f, 1, 0, 0}};
    decal({p.x, .004f, p.z}, .7f, {0, 0, 0}, .8f * b.k, 9), decal({p.x, .006f, p.z}, .95f, {.42f, .14f, 1.f}, .55f * b.k, 8);
  }
  for (int i = 0; i < nMarks; i++) {
    Mark& m = marks[i];
    if (m.born < 1) busy = true, m.born = fminf(1, m.born + dt * 3.2f);
    V3 p = cellPos(m.r, m.c), col = GOLDC;
    if (m.kind == 1 || m.kind == 2) col = TEAM[m.team & 1];
    if (m.kind == 3) col = {.75f, .55f, 1.f};
    p.y = .008f + m.kind * .0004f;
    decal(p, m.kind == 5 ? .72f : .575f, col, m.kind == 1 ? .8f * m.born : m.born, m.kind, m.born, (m.r * 3 + m.c) * .7f);
  }
  for (Wave& w : waves)
    if (w.t < w.dur) busy = true, w.t += dt, decal(w.p, w.size, w.col, 1, 11, w.t / w.dur);
  // 떠다니는 먼지
  static float motes = 0;
  motes += dt * (quality == 2 ? 9.f : 4.f);
  while (motes > 1) {
    motes -= 1;
    bool warm = rnd() < .3f;
    V3 col = warm ? V3{1.f, .62f, .26f} : V3{.62f, .45f, 1.f};
    spark({rnd(-5.4f, 5.4f), rnd(.05f, 1.4f), rnd(-4.8f, 4.6f)}, {rnd(-.10f, .10f), rnd(.05f, .22f), rnd(-.06f, .06f)}, col, rnd(.014f, .036f), rnd(3.f, 6.5f), 0, rnd(.35f, .9f));
  }
  for (Part& p : parts) {
    if (p.life <= 0) continue;
    p.life -= dt;
    if (p.life <= 0) continue;
    p.v.y += p.grav * dt;
    if (p.kind == 1) p.v = p.v * expf(-dt * 1.8f);
    p.p = p.p + p.v * dt, p.size += p.grow * dt, p.rot += p.vr * dt;
    if (p.grav < 0 && p.p.y < .02f) p.p.y = .02f, p.v = {p.v.x * .5f, -p.v.y * .35f, p.v.z * .5f};
    float k = p.life / p.max, a = p.alpha * smooth(0, .35f, k) * smooth(1, .85f, k);
    if (p.grav < 0) a = p.alpha * smooth(0, .5f, k), busy = true;
    if (nQ < MAXP) quads[nQ++] = {{p.p.x, p.p.y, p.p.z, p.size}, {p.col.x, p.col.y, p.col.z, a}, {(float)p.kind, p.rot, p.seed, 0}};
  }
  for (int i = 0; i < 4; i++) {
    float sx = i & 1 ? 1.f : -1.f, sz = i & 2 ? 1.f : -1.f;
    instO[i] = {{sx * (SLAB_X - .41f), SLAB_Y, sz * (SLAB_Z - .41f), .9f}, {0, 0, 0, i * .27f}, {0, 0, 0, 0}, {0, 1, 0, 0}};
    decal({sx * (SLAB_X - .41f), SLAB_Y + .004f, sz * (SLAB_Z - .41f)}, .40f, {.45f, .20f, 1.f}, .5f + .12f * sinf(now * 1.3f + i), 8);
  }
}

static void lightUniforms(const Prog& p, bool withShadow) {
  glUniform3f(p.u[U_Eye], eye.x, eye.y, eye.z), glUniform3f(p.u[U_KeyPos], KEY.x, KEY.y, KEY.z);
  glUniformMatrix(p.u[U_LightVP], lightVP.m);
  glUniform1f(p.u[U_Time], now), glUniform1f(p.u[U_EnvOn], envReady ? 1.f : 0.f);
  glUniform1f(p.u[U_ShadowPx], 1.f / shadowTex.w), glUniform1f(p.u[U_Taps], quality == 2 ? 10.f : quality == 1 ? 5.f : 3.f);
  glUniform1i(p.u[U_Shadow], 0), glUniform1i(p.u[U_Env], 1), glUniform1i(p.u[U_Tag], 6);
  glActiveTexture(0), glBindTexture(GL_TEXTURE_2D, withShadow ? shadowTex.id : 0);
  glActiveTexture(1), glBindTexture(GL_TEXTURE_2D, envTex);
  glActiveTexture(6), glBindTexture(GL_TEXTURE_2D, tagTex);
}
static void drawPieces(const Prog& p, const M4& vp, float mirror) {
  glUniformMatrix(p.u[U_VP], vp.m), glUniform1f(p.u[U_Mirror], mirror), glUniform1f(p.u[U_Time], now);
  mPiece.draw(nP), mBarrier.draw(nB), mOrn.draw(4), mSeal.draw(nS), mTag.draw(tagTex ? nP : 0);
}
static void fullscreen(int fbo, int w, int h) {
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glViewport(w, h);
  glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
}

/** 한 장면 그리기. 움직임이 있으면 1 (다음 장면을 바로 그려야 한다) */
EXPORT(frame) int frame(float t, float dt) {
  now = t;
  stepScene(clampf(dt, 0, .25f));
  mPiece.fill(instP, nP), mBarrier.fill(instB, nB), mOrn.fill(instO, 4), mSeal.fill(instS, nS), mTag.fill(instT, nP);
  // 1) 그림자 지도
  glEnable(GL_DEPTH_TEST), glDisable(GL_BLEND), glDepthMask(1), glDisable(GL_CULL_FACE);
  glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo), glViewport(shadowTex.w, shadowTex.h);
  glClear(0, 0, 0, 0, GL_DEPTH_BUFFER_BIT);
  glEnable(GL_POLYGON_OFFSET_FILL), glPolygonOffset(1.6f, 3.f);
  pDepth.use();
  drawPieces(pDepth, lightVP, -1);
  glDisable(GL_POLYGON_OFFSET_FILL);
  // 2) 바닥에 비친 말 (위아래를 뒤집어 그려 돌판이 읽는다)
  bool refl = quality >= 1;
  if (refl) {
    glBindFramebuffer(GL_FRAMEBUFFER, rt.reflFbo), glViewport(rt.refl.w, rt.refl.h);
    glClear(0, 0, 0, 0, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    pPiece.use(), lightUniforms(pPiece, true);
    drawPieces(pPiece, VP, 1);
    glActiveTexture(2), glBindTexture(GL_TEXTURE_2D, rt.refl.id), glGenerateMipmap();
  }
  // 3) 본 장면
  glBindFramebuffer(GL_FRAMEBUFFER, rt.msFbo), glViewport(rt.w, rt.h);
  glClear(0, 0, 0, 0, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glEnable(GL_BLEND), glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA), glDepthMask(0);
  pDecal.use();
  glUniformMatrix(pDecal.u[U_VP], VP.m), glUniform1f(pDecal.u[U_Time], now);
  Quad under = {{0, SLAB_Y - SLAB_H, .25f, 6.4f}, {0, 0, 0, 1}, {12, 1, 0, 0}};
  qDecal.draw(&under.pos[0], 1);
  glDisable(GL_BLEND), glDepthMask(1);
  pBoard.use(), lightUniforms(pBoard, true);
  glUniformMatrix(pBoard.u[U_VP], VP.m), glUniform1f(pBoard.u[U_Flip], flip);
  glUniform2f(pBoard.u[U_Ext], EXT_X, EXT_Z), glUniform2f(pBoard.u[U_Res], (float)rt.w, (float)rt.h), glUniform1f(pBoard.u[U_ReflOn], refl ? 1.f : 0.f);
  glUniform1i(pBoard.u[U_A], 3), glUniform1i(pBoard.u[U_B], 4), glUniform1i(pBoard.u[U_Refl], 2);
  glActiveTexture(3), glBindTexture(GL_TEXTURE_2D, texA.id);
  glActiveTexture(4), glBindTexture(GL_TEXTURE_2D, texB.id);
  mBoard.draw(1);
  glEnable(GL_BLEND), glDepthMask(0);
  pDecal.use();
  qDecal.draw(&decals[0].pos[0], nD);
  glDisable(GL_BLEND), glDepthMask(1);
  pPiece.use(), lightUniforms(pPiece, true);
  drawPieces(pPiece, VP, 0);
  glEnable(GL_BLEND), glDepthMask(0);
  pPart.use();
  glUniformMatrix(pPart.u[U_VP], VP.m);
  glUniform3f(pPart.u[U_Right], camRight.x, camRight.y, camRight.z), glUniform3f(pPart.u[U_Up], camUp.x, camUp.y, camUp.z);
  qPart.draw(&quads[0].pos[0], nQ);
  // 4) 빛 번짐
  glDisable(GL_BLEND), glDisable(GL_DEPTH_TEST);
  glBlit(rt.msFbo, rt.fbo, rt.w, rt.h);
  glBindVertexArray(emptyVao);
  glActiveTexture(0);
  pDown.use(), glUniform1i(pDown.u[U_T], 0);
  for (int i = 0; i < BLOOM; i++) {
    const Tex& s = i ? rt.bloom[i - 1] : rt.color;
    glBindTexture(GL_TEXTURE_2D, s.id);
    glUniform2f(pDown.u[U_Px], 1.f / s.w, 1.f / s.h), glUniform1f(pDown.u[U_First], i ? 0.f : 1.f);
    fullscreen(rt.bloomFbo[i], rt.bloom[i].w, rt.bloom[i].h);
  }
  glEnable(GL_BLEND), glBlendFunc(GL_ONE, GL_ONE);
  pUp.use(), glUniform1i(pUp.u[U_T], 0), glUniform1f(pUp.u[U_K], .82f);
  for (int i = BLOOM - 1; i > 0; i--) {
    glBindTexture(GL_TEXTURE_2D, rt.bloom[i].id);
    glUniform2f(pUp.u[U_Px], .5f / rt.bloom[i].w, .5f / rt.bloom[i].h);
    fullscreen(rt.bloomFbo[i - 1], rt.bloom[i - 1].w, rt.bloom[i - 1].h);
  }
  glDisable(GL_BLEND);
  // 5) 화면으로
  pFinal.use();
  glUniform1i(pFinal.u[U_T], 0), glUniform1i(pFinal.u[U_Bloom], 5), glUniform1f(pFinal.u[U_Time], now), glUniform1f(pFinal.u[U_Exposure], 1.f);
  glBindTexture(GL_TEXTURE_2D, rt.color.id);
  glActiveTexture(5), glBindTexture(GL_TEXTURE_2D, rt.bloom[0].id);
  fullscreen(0, rt.w, rt.h);
  glBindVertexArray(0);
  return busy;
}

// ---------------------------------------------------------------- 화면 위치 계산 (글자 / 클릭)
/** 판 좌표(칸 폭 1, 왼쪽 위 0) -> 캔버스 비율(0..1) 투영 행렬 3x3 (행 우선) */
EXPORT(homography) float* homography() {
  const float* m = VP.m;
  const float ox = 4.75f, oz = 4.f * ROW + .57735f;
  auto row = [&](int i, float* q) {
    q[0] = flip * m[i], q[1] = flip * m[8 + i], q[2] = m[12 + i] - flip * (ox * m[i] + oz * m[8 + i]);
  };
  float x[3], y[3], w[3];
  row(0, x), row(1, y), row(3, w);
  for (int i = 0; i < 3; i++) outBuf[i] = .5f * (x[i] + w[i]), outBuf[3 + i] = .5f * (w[i] - y[i]), outBuf[6 + i] = w[i];
  return outBuf;
}
/** 말마다 [발 u, 발 v, 머리 u, 머리 v, 칸 폭(u), 보임] */
EXPORT(unit_screen) float* unit_screen() {
  for (int i = 0; i < MAXU; i++) {
    Unit& u = units[i];
    float* o = &unitOut[i * 6];
    o[5] = u.used && !u.gone && (u.flags & F_ALIVE) ? 1.f - clampf(u.dis, 0, 1) : 0.f;
    float lift = u.sel * .17f + (u.t < 1 ? sinf(PI * u.t) * u.hop : 0);
    V4 a = mul(VP, {u.pos.x, lift, u.pos.z + .34f}), b = mul(VP, {u.pos.x, lift + 1.19f, u.pos.z - .18f}), c = mul(VP, {u.pos.x + 1, lift, u.pos.z + .34f});
    o[0] = a.x / a.w * .5f + .5f, o[1] = .5f - a.y / a.w * .5f;
    o[2] = b.x / b.w * .5f + .5f, o[3] = .5f - b.y / b.w * .5f;
    o[4] = (c.x / c.w - a.x / a.w) * .5f;
  }
  return unitOut;
}
/** 판 위 한 점의 화면 위치 (장애물 숫자 등): 결과는 homography 와 같은 버퍼 */
EXPORT(point) float* point(int r, int c, float y) {
  V3 p = cellPos(r, c);
  p.y = y;
  V4 q = mul(VP, p);
  outBuf[0] = q.x / q.w * .5f + .5f, outBuf[1] = .5f - q.y / q.w * .5f;
  return outBuf;
}
