// SHADOWS 3D 판: C++ 로 짠 작은 렌더러. WebAssembly 로 빌드해 WebGL2 로 그린다.
// 빌드: npm run build:3d  (결과물 src/board3d.wasm 은 저장소에 함께 둔다)
//
// 좌표: 칸 폭 = 1, x 오른쪽 / y 위 / z 보는 사람 쪽. 판의 윗면이 y = 0.
// 판을 180도 돌려 보는 경우(uFlip = -1)에는 판 좌표에 -1 을 곱해 놓고 카메라와 빛은 그대로 둔다.
#include <string.h>
#include "gl.hpp"
#include "math3d.hpp"
#include "mesh.hpp"
#include "render.hpp"
#include "hall.hpp"
#include "shaders.hpp"
#include "piece_shaders.hpp"
#include "hall_shaders.hpp"

#ifndef EXPORT
#define EXPORT(name) extern "C" __attribute__((export_name(#name)))
#endif
#include "desk.hpp"

// ---------------------------------------------------------------- 셰이더 프로그램
enum Uni {
  U_VP, U_Flip, U_Eye, U_KeyPos, U_LightVP, U_Shadow, U_Env, U_Time, U_EnvOn, U_ShadowPx, U_Taps, U_A, U_B, U_Refl, U_Ext, U_Res, U_ReflOn,
  U_Mirror, U_Right, U_Up, U_T, U_Px, U_First, U_K, U_Bloom, U_Exposure, U_Slab, U_Cut, U_Tag, U_ScanA, U_ScanB, U_ScanC, U_ScanD, U_Tile, U_Relief, U_COUNT
};
static const char* const UNAME[U_COUNT] = {"uVP", "uFlip", "uEye", "uKeyPos", "uLightVP", "uShadow", "uEnv", "uTime", "uEnvOn", "uShadowPx", "uTaps", "uA", "uB", "uRefl", "uExt", "uRes", "uReflOn",
                                           "uMirror", "uRight", "uUp", "uT", "uPx", "uFirst", "uK", "uBloom", "uExposure", "uSlab", "uCut", "uTag", "uScanA", "uScanB", "uScanC", "uScanD", "uTile", "uRelief"};
struct Prog {
  int id = 0, u[U_COUNT];
  /** 컴파일을 맡긴다 (기다리지 않는다) */
  void load(const char* vs, const char* fs) {
    if (id) return;
    int v = glCreateShader(GL_VERTEX_SHADER), f = glCreateShader(GL_FRAGMENT_SHADER), h = (int)strlen(HEAD);
    glShaderSource(v, HEAD, h, vs, (int)strlen(vs));
    glShaderSource(f, HEAD, h, fs, (int)strlen(fs));
    id = glCreateProgram(v, f);
  }
  /** 쓸 준비를 끝낸다 (맡긴 것이 덜 됐으면 여기서 기다린다) */
  void make(const char* vs, const char* fs) {
    load(vs, fs);
    for (int i = 0; i < U_COUNT; i++) u[i] = glUniformLocation(id, UNAME[i], (int)strlen(UNAME[i]));
  }
  void use() const { glUseProgram(id); }
};
static Prog pBoard, pPiece, pDepth, pSculpt, pSculptD, pRelief, pDecal, pPart, pBeam, pDown, pUp, pFinal, pHall, pBack, pTable, pTableD, pStone, pStone2, pTile;
static int uCandle[CANDLES];

// ---------------------------------------------------------------- 화면 버퍼
constexpr int BLOOM = 5;
static struct {
  int w = 0, h = 0;
  int msFbo = 0, msColor = 0, msDepth = 0, fbo = 0;
  Tex color, bloom[BLOOM], refl, hall;
  int bloomFbo[BLOOM] = {}, reflFbo = 0, reflDepth = 0, hallFbo = 0;
} rt;
static int quality = 2; // 2 = PC, 1 = 휴대폰, 0 = 느린 기기
static Tex shadowTex, texA, texB, tileTex, reliefTex;
static int shadowFbo = 0, envTex = 0, tagTex = 0, rimTex = 0, orbTex = 0, emptyVao = 0;
static bool envReady = false;

// ---------------------------------------------------------------- 도형
/** 말은 촘촘함이 세 단계다: 0 = 가까이 볼 때, 1 = 평소 판, 2 = 그림자와 돌판에 비친 모습 */
static Model mPiece[3], mFang, mBoard, mBarrier, mOrn, mSeal, mTag, mCrown, mHall, mColumn, mLantern, mFloorLamp, mStatue, mTable;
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
static Quads qDecal, qPart, qBeam;
struct Quad { float pos[4], col[4], s[4]; };

// ---------------------------------------------------------------- 장면 상태
constexpr int MAXU = 32, MAXB = 24, MAXMARK = 200, MAXP = 700, MAXQ = 1400, MAXD = 420, MAXA = 96, MAXL = 24, MAXF = 128;
enum { F_ALIVE = 1, F_REAL = 2, F_EXPOSED = 4, F_SMOKED = 8, F_TRACKED = 16, F_SELECTED = 32, F_PICK = 64, F_TARGET = 128, F_MEMO = 256 /* 비트 8, 9 = 메모 0..3 */,
       F_TRAP = 1024 /* 내 함정 */, F_CAUGHT = 2048 /* 모두에게 드러난 함정 */, F_SHIELD = 4096, F_GUISE = 8192 };
struct Unit {
  bool used = false, gone = false;
  int r = 0, c = 0, team = 0, flags = 0;
  V3 from{}, to{}, pos{};
  float t = 1, dur = .4f, hop = 0, land = 9, wait = 0, hide = 0; // hide = 스킬 장면에서 카메라를 가려 잠시 사라진 정도
  float sel = 0, pick = 0, targ = 0, ghost = 0, real = 0, dis = 1, leanX = 0, leanZ = 0, phase = 0, smokeT = 0, fog = 0; // fog = 연막 표시가 드러난 정도
  float face = 0; // 바라보는 쪽 (0 = 보는 사람 쪽, PI = 판 건너편)
  float lift = 0, drop = 0;                   // 손에 들린 높이, 놓은 순간의 높이
  float snare = 0, bite = 0, guard = 0, mask = 0; // 함정의 이빨이 솟은 정도, 이빨이 오므라든 정도, 보호막, 위장 표시
  int memo = 0;                               // 지금 보이는 메모 글자
  float memoK = 0, memoTurn = 1, memoLit = 0; // 크기, 뒤집힌 정도, 번쩍임
};
static Unit units[MAXU];
/** 파랑은 언제나 화면 아래쪽에 앉은 사람의 말: 판 건너의 상대를 바라본다 */
static float ahead(int team) { return team & 1 ? 0 : PI; }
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
constexpr float ELEV = 52.f * PI / 180, camFov = 24.f * PI / 180, camDist = 25.f;
static float boxRatio = .75f;
/** 사람이 고른 시점: 기울기, 좌우 돌림, 확대, 옮김(상자 크기에 대한 비율). seen 이 want 를 부드럽게 따라간다 */
struct View { float el = ELEV, az = 0, zoom = 1, px = 0, py = 0; };
static View seen, want;
static float outBuf[16], unitOut[MAXU * 6];
static struct { int w = 1, h = 1; float bx = 0, by = 0, bw = 1, bh = 1; } view;

static V3 cellPos(int r, int c) { return {cellX(r, (float)c) * flip, 0, cellZ((float)r) * flip}; }
static const V3 TEAM[2] = {{.16f, .36f, 1.f}, {1.f, .12f, .10f}};
static const V3 GOLDC = {1.f, .72f, .28f};
static const V3 MEMOC[4] = {{0, 0, 0}, {.50f, .66f, 1.f}, {.66f, .26f, 1.f}, {1.f, .50f, .10f}};
static const V3 TRAPC = {1.f, .075f, .14f}; // 함정의 색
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

static Inst instF[MAXF];
static int nF = 0;
/** 둥글게 둘러선 쇠이빨. rise = 땅에서 솟은 정도, tilt = 벌어진 각도(+ = 바깥), gap = 앞쪽(z+)에 비워 둘 각도 */
static void fangs(V3 at, float R, int n, float size, float rise, float tilt, float glow, float dis = 0, float seed = 0, float gap = 0) {
  if (rise <= .01f || dis >= 1.15f) return;
  for (int k = 0; k < n && nF < MAXF; k++) {
    float a = gap > 0 ? gap + k * (2 * PI - 2 * gap) / (n - 1) : seed + 2 * PI * k / n, s = size * (.88f + .24f * fmodf(k * .618f + seed, 1.f));
    instF[nF++] = {{at.x + sinf(a) * R, at.y + (rise - 1) * s * 1.05f, at.z + cosf(a) * R, s}, {0, glow, dis, fmodf(k * .37f + seed, 1.f)}, {0, 0, 0, 0}, {a, 1, tilt, 0}};
  }
}
static Inst instP[MAXU], instB[MAXB], instO[4], instS[MAXU], instT[MAXU], instC[2];
static Quad decals[MAXD], quads[MAXQ], airs[MAXA]; // 바닥 문양, 떠 있는 빛과 연기, 말을 감싸는 고리
static int nP = 0, nB = 0, nD = 0, nQ = 0, nS = 0, nA = 0, nC = 0;
static bool busy = false;
/** 레이저 (라인 스캔): 광선과 빛의 막, 그리고 말과 판에 닿은 빛 */
static Quad beams[MAXL];
static int nL = 0;
static struct Scan { V3 a, b, c, d; } scan;
/** 두 점을 잇는 광선. kind: 0 굵은 광선, 1 가는 유도선, 3 빛의 막 (a = 꼭대기, b = 바닥, w = 바닥 반폭) */
static void beam(V3 a, V3 b, V3 col, float w, float alpha, int kind) {
  if (nL < MAXL && alpha > .003f) beams[nL++] = {{a.x, a.y, a.z, w}, {col.x, col.y, col.z, alpha}, {b.x, b.y, b.z, (float)kind}};
}
/** 마우스로 집어 든 말. r, c = 지금 놓으면 들어갈 칸(-1 = 놓을 수 없는 곳), other = 자리를 맞바꿀 말 */
static struct Grab { int i = -1, r = -1, c = -1, other = -1; V3 at{}; float k = 0; } grab;
static void decal(V3 p, float size, V3 col, float alpha, int kind, float born = 1, float seed = 0) {
  if (nD < MAXD) decals[nD++] = {{p.x, p.y, p.z, size}, {col.x, col.y, col.z, alpha}, {(float)kind, born, seed, 0}};
}

#include "cine.hpp"

// ---------------------------------------------------------------- 방: 판 뒤에 까는 성소
// 방은 따로 그려 두고(시점이 바뀔 때만 다시) 뒤에 깐다. 판, 테이블과 똑같은 카메라로 보므로 테이블은 언제나 바닥에 그대로 서 있다.
static bool hallOn = false, hallDirty = true, hallSharp = false;
static M4 hallVP; // 깊이 범위만 다를 뿐 VP 와 같은 투영
static float hallScale = 1;
constexpr int LAMPS = 4, FLAMPS = 4;
static const V3 LAMP[LAMPS] = {{-11.2f, 0, -17}, {11.2f, 0, -17}, {-13.2f, 0, 11.6f}, {13.2f, 0, 11.6f}};
static const V3 FLAMP[FLAMPS] = {{-8.1f, 0, -12.2f}, {8.1f, 0, -12.2f}, {-14.1f, 0, -8.4f}, {10.6f, 0, 3.2f}}; // 바닥에 놓인 등불. 자리는 HALL_LIGHT 의 LP 와 같다
constexpr int FARQ = 120;
static Quad farq[FARQ];
static int nFar = 0;
/** 방 안에서 살아 움직이는 빛: 등불의 일렁임, 제단의 별, 떠다니는 불티 */
static void stepHall() {
  nFar = 0;
  auto put = [&](V3 p, float size, V3 c, float a, float kind = 0, float seed = 0, float tall = 0) { farq[nFar++] = {{p.x, p.y, p.z, size}, {c.x, c.y, c.z, a}, {kind, 0, seed, tall}}; };
  auto flick = [](float s) { return .5f + .5f * sinf(now * (5.1f + s) + s * 9) * sinf(now * (3.3f + s * .7f) + s * 5) ; };
  for (int i = 0; i < LAMPS; i++) put({LAMP[i].x, FLOOR + LAMP_Y - .1f, LAMP[i].z + .9f}, 2.1f, {1.f, .44f, .12f}, .20f + .12f * flick(i * .7f));
  for (int i = 0; i < FLAMPS; i++) put({FLAMP[i].x, FLOOR + (LAMP_Y - FLAMP_LOW) * FLAMP_K, FLAMP[i].z + .5f}, 1.7f, {1.f, .44f, .12f}, .24f + .14f * flick(i * .9f + 3));
  for (int i = 0; i < STEP_CANDLES; i++) {
    V3 c = stepCandle(i);
    put(c + V3{0, .19f, 0}, .27f, {1, 1, 1}, .9f + .1f * flick(i * .4f), 6, i * .29f + .2f, 1.9f), put(c + V3{0, .2f, 0}, .85f, {1.f, .42f, .13f}, .18f + .06f * flick(i * .4f));
  }
  { // 제단 앞 바닥에 새긴 별의 빛
    V3 s = {0, FLOOR + .25f, -12.6f};
    put(s, 2.3f, {.50f, .30f, 1.5f}, .34f + .10f * sinf(now * .9f + 1)), put(s, .62f, {1.f, .9f, 1.3f}, .55f + .25f * sinf(now * 1.7f + 1));
  }
  V3 star = {0, FLOOR + DAIS + 4.75f, BACK_Z + .5f};
  put(star, 3.4f, {.50f, .30f, 1.5f}, .26f + .10f * sinf(now * .9f)), put(star, .9f, {1.f, .9f, 1.3f}, .30f + .22f * sinf(now * 1.7f));
  V3 high = {0, FLOOR + 13.7f, BACK_Z + 2.6f};
  put(high, 5.2f, {.44f, .26f, 1.35f}, .20f + .06f * sinf(now * .7f + 1)), put(high, 1.3f, {1.f, .82f, 1.1f}, .26f + .16f * sinf(now * 1.3f + 2));
  for (int i = 0; i < 46; i++) { // 떠오르는 불티와 먼지
    float s = fmodf(i * .6180340f, 1.f), s2 = fmodf(i * .7548777f, 1.f), s3 = fmodf(i * .5698403f, 1.f), life = fmodf(now * (.018f + .020f * s2) + s3, 1.f);
    bool warm = i % 3 == 0;
    V3 p = {(s * 2 - 1) * 16 + .8f * sinf(now * .31f + i), FLOOR + .5f + life * 13, mixf(-22, 6, s2) + .8f * cosf(now * .27f + i * 2)};
    put(p, warm ? .085f : .065f, warm ? V3{1.f, .50f, .16f} : V3{.55f, .40f, 1.4f}, (1.0f + .5f * sinf(now * 2.1f + i * 4)) * sinf(PI * life));
  }
}
static float candleLit(int i) { return .84f + .16f * sinf(now * (6.3f + i) + i * 2.1f) * sinf(now * (2.7f + i * .4f) + i); }
/** 테이블 위 촛불의 불꽃 */
static void flames() {
  for (int i = 0; i < CANDLES && nQ < MAXQ; i++) {
    float s = i < 2 ? .155f : i < 6 ? .130f : .140f, k = candleLit(i);
    quads[nQ++] = {{CANDLE[i].x, CANDLE[i].y + s * .70f, CANDLE[i].z, s}, {1, 1, 1, .9f * k}, {6, 0, i * .37f + .1f, 1.9f}};
    if (nQ < MAXQ) quads[nQ++] = {{CANDLE[i].x, CANDLE[i].y + .10f, CANDLE[i].z, i < 6 ? .62f : .52f}, {1.f, .42f, .13f, .16f * k}, {0, 0, 0, 0}};
  }
}

// ---------------------------------------------------------------- 카메라: 석판의 화면 크기가 지정한 상자에 꼭 맞게
static struct { V3 eye, at; float fov = 0; } freeCam; // fov = 0 이면 쓰지 않는다
static M4 viewM, baseV; // 지금 카메라의 회전과 자리, 사람이 고른 시점의 것
static V3 baseEye;
static M4 baseVP; // 사람이 고른 시점 그대로의 투영. 스킬 장면으로 카메라가 떠나 있어도 클릭과 이름표는 이것을 쓴다
/** 게임을 시작할 때 방에 들어서는 걸음: 0 = 문 안쪽, 1 = 테이블 앞 (평소 시점) */
static float walk = 1;
static V3 around(V3 at, float dist, float az, float el) { return at + V3{sinf(az) * cosf(el), sinf(el), cosf(az) * cosf(el)} * dist; }
static void updateCamera() {
  M4 LV = lookAt(KEY, {0, 0, .2f}, {0, 0, -1});
  lightVP = perspective(66.f * PI / 180, 1.12f, 5, 21) * LV;
  if (freeCam.fov > 0) {
    M4 V = viewM = baseV = lookAt(eye = baseEye = freeCam.eye, freeCam.at, {0, 1, 0});
    camRight = {V.m[0], V.m[4], V.m[8]}, camUp = {V.m[1], V.m[5], V.m[9]};
    VP = baseVP = perspective(freeCam.fov, (float)view.w / view.h, .8f, 60) * V;
    hallVP = perspective(freeCam.fov, (float)view.w / view.h, .5f, 110) * V, hallDirty = true;
    return;
  }
  V3 at = {0, 0, .1f};
  eye = around(at, camDist, seen.az, seen.el);
  M4 V = viewM = baseV = lookAt(baseEye = eye, at, {0, 1, 0}), P = perspective(camFov, 1, 8, 60), B = P * V;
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
  float side = fabsf(seen.az) > .001f ? 4.2f : 0; // 맨 뒷줄 말의 머리
  add({side, .98f, cellZ(0)}), add({-side, .98f, cellZ(0)});
  if (seen.el == ELEV && seen.az == 0) boxRatio = (y1 - y0) / (x1 - x0);
  float k = fminf(view.bw / (x1 - x0), view.bh / (y1 - y0));
  float W = (float)view.w, H = (float)view.h;
  float sx = 2 * k / W * seen.zoom, sy = 2 * k / H * seen.zoom;
  float tx = ((view.bx + view.bw * .5f) / W * 2 - 1) - (x0 + x1) * .5f * sx + seen.px * 2 * view.bw / W;
  float ty = (1 - (view.by + view.bh * .5f) / H * 2) - (y0 + y1) * .5f * sy - seen.py * 2 * view.bh / H;
  M4 F = M4::zero();
  F.m[0] = sx, F.m[5] = sy, F.m[10] = 1, F.m[15] = 1, F.m[12] = tx, F.m[13] = ty;
  VP = baseVP = F * B;
  hallVP = F * perspective(camFov, 1, .5f, 110) * V, hallDirty = true;
  if (walk < 1 && cine.k <= 0) {
    // 문에서 낮게 걸어 들어와, 테이블이 가까워지면 위로 떠올라 판을 내려다본다
    float t = walk, near = sinf(fminf(t / .60f, 1) * PI * .5f), up = smooth(.26f, 1, t), wide = 1 - smooth(.30f, 1, t);
    V3 to = mix3(V3{0, 1.5f, -7}, at, smooth(0, .74f, t));
    eye = around(to, mixf(mixf(33.4f, 14.5f, near), camDist, smooth(.42f, 1, t)), seen.az * up - .10f * sinf(PI * fminf(t * 1.15f, 1)), mixf(.035f, seen.el, up));
    V = viewM = lookAt(eye, to, {0, 1, 0});
    camRight = {V.m[0], V.m[4], V.m[8]}, camUp = {V.m[1], V.m[5], V.m[9]};
    F.m[0] = mixf(sx, H / W, wide), F.m[5] = mixf(sy, 1, wide), F.m[12] = mixf(tx, 0, wide), F.m[13] = mixf(ty, 0, wide);
    float fov = mixf(camFov, 54.f * PI / 180, wide);
    VP = F * perspective(fov, 1, .5f, 70) * V, hallVP = F * perspective(fov, 1, .4f, 110) * V;
    return;
  }
  if (cine.k <= 0) return;
  // 스킬 장면: 지금 시점에서 장면의 시점까지 거리(로그), 각도, 화각을 함께 옮긴다
  float q = cine.k, jx = cine.shake * sinf(now * 61), jy = cine.shake * sinf(now * 73 + 1);
  V3 to = mix3(at, cine.shot.at, q) + V3{jx, jy, 0};
  eye = around(to, expf(mixf(logf(camDist), logf(cine.shot.dist), q)), mixf(seen.az, cine.shot.az, q), mixf(seen.el, cine.shot.el, q));
  if (eye.y < .35f) eye.y = .35f;
  V = viewM = lookAt(eye, to, {0, 1, 0});
  camRight = {V.m[0], V.m[4], V.m[8]}, camUp = {V.m[1], V.m[5], V.m[9]};
  F.m[0] = mixf(sx, H / W, q), F.m[5] = mixf(sy, 1, q), F.m[12] = mixf(tx, 0, q), F.m[13] = mixf(ty, .07f, q);
  VP = F * perspective(mixf(camFov, 36.f * PI / 180, q), 1, .5f, 60) * V;
  hallVP = F * perspective(mixf(camFov, 36.f * PI / 180, q), 1, .5f, 110) * V;
}

static void freeTargets() {
  if (!rt.w) return;
  glDeleteFramebuffer(rt.msFbo), glDeleteFramebuffer(rt.fbo), glDeleteFramebuffer(rt.reflFbo);
  glDeleteRenderbuffer(rt.msColor), glDeleteRenderbuffer(rt.msDepth), glDeleteRenderbuffer(rt.reflDepth);
  glDeleteTexture(rt.color.id), glDeleteTexture(rt.refl.id);
  if (rt.hallFbo) glDeleteTexture(rt.hall.id), glDeleteFramebuffer(rt.hallFbo), rt.hallFbo = 0;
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
  if (hallOn) rt.hall = makeTex(w, h, colorFmt, GL_RGBA, colorType, GL_LINEAR, GL_LINEAR), rt.hallFbo = makeFbo(rt.hall), hallDirty = true;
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
  texA = makeTex(S, T, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
  Tex tmp = makeTex(S, T, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST, GL_NEAREST);
  texB = makeTex(S, T, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
  int f = makeFbo(texA);
  glFramebufferTexture(GL_COLOR_ATTACHMENT0 + 1, tmp.id);
  glDrawBuffers(2);
  glViewport(S, T);
  glBindVertexArray(emptyVao);
  pStone.use();
  glUniform2f(pStone.u[U_Ext], EXT_X, EXT_Z), glUniform2f(pStone.u[U_Slab], SLAB_X, SLAB_Z), glUniform1f(pStone.u[U_Cut], SLAB_CUT);
  glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
  int f2 = makeFbo(texB);
  pStone2.use();
  glActiveTexture(0), glBindTexture(GL_TEXTURE_2D, tmp.id);
  glUniform1i(pStone2.u[U_T], 0), glUniform2f(pStone2.u[U_Ext], EXT_X, EXT_Z);
  glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
  for (int id : (const int[]){texA.id, texB.id}) glBindTexture(GL_TEXTURE_2D, id), glGenerateMipmap(), glTexAniso(quality == 2 ? 8 : 4);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glDeleteFramebuffer(f), glDeleteFramebuffer(f2), glDeleteTexture(tmp.id);
}

/** 셰이더 전부에 같은 일을 시킨다: load = 맡기기, make = 쓸 준비 */
static void programs(void (Prog::*go)(const char*, const char*), bool hall) {
  if (!hall) {
    (pBoard.*go)(BOARD_VS, BOARD_FS), (pPiece.*go)(PIECE_VS, PIECE_FS), (pDepth.*go)(PIECE_VS, DEPTH_FS);
    (pSculpt.*go)(SCULPT_VS, SCULPT_FS), (pSculptD.*go)(SCULPT_VS, SCULPT_DEPTH_FS), (pRelief.*go)(BAKE_VS, RELIEF_FS);
    (pDecal.*go)(DECAL_VS, DECAL_FS), (pPart.*go)(PART_VS, PART_FS), (pBeam.*go)(BEAM_VS, BEAM_FS);
    (pDown.*go)(BAKE_VS, DOWN_FS), (pUp.*go)(BAKE_VS, UP_FS), (pFinal.*go)(BAKE_VS, FINAL_FS);
    (pStone.*go)(BAKE_VS, BAKE_FS), (pStone2.*go)(BAKE_VS, BAKE2_FS);
    return;
  }
  (pHall.*go)(HALL_VS, HALL_FS), (pBack.*go)(BAKE_VS, BACK_FS), (pTable.*go)(TABLE_VS, TABLE_FS), (pTableD.*go)(TABLE_VS, VOID_FS), (pTile.*go)(BAKE_VS, TILE_FS);
}
/** init 전에 부르면 셰이더를 미리 맡겨 둔다. 여러 개를 드라이버가 동시에 준비하는 동안 화면은 멎지 않는다 */
EXPORT(warm) void warm(int hall) {
  programs(&Prog::load, false);
  if (hall) programs(&Prog::load, true), desk::warm();
}
EXPORT(init) void init(int q, int hasFloat) {
  quality = q;
  if (!hasFloat) colorFmt = GL_RGBA8, colorType = GL_UNSIGNED_BYTE;
  emptyVao = glCreateVertexArray();
  Builder b;
  buildBoard(b), mBoard.upload(b, 0);
  b = Builder(), buildBarrier(b), mBarrier.upload(b, MAXB);
  b = Builder(), buildFang(b), mFang.upload(b, MAXF);
  b = Builder(), buildOrnament(b), mOrn.upload(b, 4);
  b = Builder(), buildSeal(b), mSeal.upload(b, MAXU);
  b = Builder(), buildTag(b), mTag.upload(b, MAXU);
  b = Builder(), buildCrown(b), mCrown.upload(b, 2);
  qDecal.make(MAXD), qPart.make(MAXQ), qBeam.make(MAXL);
  programs(&Prog::make, false);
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
/** 블렌더에서 깎은 말의 도형 (단계마다 한 번). 버퍼는 src/piece.js 가 올려 둔 것 */
EXPORT(set_piece) void set_piece(int level, int vb, int ib, int count) { mPiece[level].adopt(vb, ib, count, MAXU); }
/** 등불 위의 석상: 같은 모양을 보통 정점으로 (hall_on 보다 먼저) */
EXPORT(set_statue) void set_statue(int vb, int ib, int count) { mStatue.adoptPlain(vb, ib, count, LAMPS); }
/** 말의 돋을새김 그림. 네 칸짜리 회색 그림을 한 장으로 모아 둔다 (준 그림은 더 쓰지 않는다) */
EXPORT(set_relief) void set_relief(int tex, int size) {
  reliefTex = makeTex(size, size, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
  glTexParam(GL_TEXTURE_WRAP_S, GL_REPEAT);
  int f = makeFbo(reliefTex);
  glDisable(GL_BLEND), glDisable(GL_DEPTH_TEST), glViewport(size, size);
  pRelief.use(), glUniform1i(pRelief.u[U_T], 0), glActiveTexture(0), glBindTexture(GL_TEXTURE_2D, tex);
  glBindVertexArray(emptyVao), glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1), glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, reliefTex.id), glGenerateMipmap(), glTexAniso(quality == 2 ? 8 : 4);
  glBindFramebuffer(GL_FRAMEBUFFER, 0), glDeleteFramebuffer(f);
}
/** 방과 테이블을 켠다 (캔버스가 화면 전체를 덮는 게임 화면에서만. 그림을 굽는 도구는 판만 그린다) */
EXPORT(hall_on) void hall_on() {
  if (hallOn) return;
  hallOn = true;
  Builder b;
  buildHall(b), mHall.upload(b, 1);
  b = Builder(), buildColumn(b), mColumn.upload(b, COLS * 2);
  b = Builder(), buildLantern(b), mLantern.upload(b, LAMPS);
  b = Builder(), buildFloorLamp(b), mFloorLamp.upload(b, FLAMPS);
  b = Builder(), buildTable(b), mTable.upload(b, 0);
  static Inst q[16];
  auto at = [](V3 p, float size, float yaw, float statue, float seed) -> Inst { return {{p.x, p.y, p.z, size}, {yaw, statue, seed, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}; };
  q[0] = at({0, 0, 0}, 1, 0, 0, 0), mHall.fill(q, 1);
  for (int i = 0; i < COLS * 2; i++) q[i] = at({i & 1 ? COL_X : -COL_X, FLOOR, BACK_Z + 4 + (i >> 1) * COL_GAP}, 1, 0, 0, i * .37f);
  mColumn.fill(q, COLS * 2);
  for (int i = 0; i < FLAMPS; i++) q[i] = at({FLAMP[i].x, FLOOR - FLAMP_LOW * FLAMP_K, FLAMP[i].z}, FLAMP_K, i * .4f, 0, i * .43f);
  mFloorLamp.fill(q, FLAMPS);
  for (int i = 0; i < LAMPS; i++) q[i] = at({LAMP[i].x, FLOOR, LAMP[i].z}, 1, LAMP[i].x > 0 ? -.34f : .34f, 0, i * .61f);
  mLantern.fill(q, LAMPS);
  for (int i = 0; i < LAMPS; i++) q[i] = at({LAMP[i].x, FLOOR + LAMP_TOP, LAMP[i].z}, 2.75f, LAMP[i].x > 0 ? -.62f : .62f, 1, i * .23f);
  if (mStatue.n) mStatue.fill(q, LAMPS);
  programs(&Prog::make, true);
  for (int i = 0; i < CANDLES; i++) {
    char s[] = "uCandle[00]";
    int n = 8;
    if (i > 9) s[n++] = (char)('0' + i / 10);
    s[n++] = (char)('0' + i % 10), s[n++] = ']';
    uCandle[i] = glUniformLocation(pTable.id, s, n);
  }
  tileTex = makeTex(1024, 1024, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
  glTexParam(GL_TEXTURE_WRAP_S, GL_REPEAT), glTexParam(GL_TEXTURE_WRAP_T, GL_REPEAT);
  int f = makeFbo(tileTex);
  glDisable(GL_BLEND), glDisable(GL_DEPTH_TEST), glViewport(1024, 1024);
  pTile.use(), glBindVertexArray(emptyVao), glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
  glBindTexture(GL_TEXTURE_2D, tileTex.id), glGenerateMipmap(), glTexAniso(4);
  glBindFramebuffer(GL_FRAMEBUFFER, 0), glDeleteFramebuffer(f);
  if (rt.w) makeTargets(rt.w, rt.h);
  updateCamera();
}
/** 배경 그림(이미 올린 텍스처)을 반사에 쓴다 */
EXPORT(set_env) void set_env(int tex) { envTex = tex, envReady = true; }
/** 번호 명패의 글자 그림 (8 x 4 칸, i번째 말 = i번째 칸. R = 글자, G = 번진 높이) */
EXPORT(set_tags) void set_tags(int tex) { tagTex = tex; }
/** 석판 테두리에 새길 좌표 글자 (9 x 2 칸: A-I, 1-9. R = 글자, G = 번진 높이) */
EXPORT(set_rim) void set_rim(int tex) { rimTex = tex; }
/** 구슬 17종 그림 (6 x 3 칸, 순서는 orbart.js 의 ORB_ORDER) */
EXPORT(set_orbs) void set_orbs(int tex) { orbTex = wh::orbTex = tex, wh::orbCols = 6, wh::orbRows = 3; }
/** 테이블 왼쪽에 원판, 보유 구슬 받침, 주머니를 놓는다 (hall_on 다음에) */
EXPORT(desk_on) void desk_on() { if (hallOn) desk::init(tileTex.id); }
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
/** 사람이 고른 시점. 각도는 도, px / py 는 상자 크기에 대한 비율. snap = 1 이면 바로 옮긴다 */
EXPORT(view) void set_view(float el, float az, float zoom, float px, float py, int snap) {
  want.el = fabsf(el - 52) < .05f ? ELEV : el * PI / 180, want.az = az * PI / 180, want.zoom = zoom, want.px = px, want.py = py;
  if (snap) seen = want, updateCamera();
}
/** 방에 들어서는 걸음을 옮긴다 (0..1). 이름표와 클릭 자리는 처음부터 평소 시점에 맞춰져 있다 */
EXPORT(walk_in) void walk_in(float k) { walk = clampf(k, 0, 1), updateCamera(); }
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
  cine = Cine(), grab = Grab();
}
EXPORT(set_unit) void set_unit(int i, int r, int c, int team, int flags) {
  if (i < 0 || i >= MAXU) return;
  Unit& u = units[i];
  if (!u.used) {
    if (!(flags & F_ALIVE)) return;
    u = Unit();
    u.used = true, u.phase = rnd(), u.wait = .15f + i * .028f, u.face = ahead(team);
    u.pos = u.from = u.to = cellPos(r, c), u.r = r, u.c = c;
  } else if ((u.r != r || u.c != c) && !u.gone) {
    u.from = u.pos, u.from.y = 0, u.to = cellPos(r, c), u.r = r, u.c = c;
    float d = len(u.to - u.from);
    u.t = 0, u.dur = clampf(.34f + d * .085f, .4f, .85f), u.hop = clampf(.20f + d * .13f, .3f, 1.15f);
    if (u.lift > .05f) u.drop = u.lift, u.hop = 0, u.dur = clampf(.17f + d * .16f, .19f, .55f); // 손에서 내려놓은 말은 그 높이에서 떨어진다
  }
  if ((u.flags & F_ALIVE) && !(flags & F_ALIVE) && !fallen(i)) { // 처단: 타오르며 흩어진다
    wave(u.pos, {1.f, .3f, .12f}, .8f, 1.7f);
    sparks(u.pos + V3{0, .5f, 0}, {1.f, .45f, .15f}, 46, 2.3f, 3.2f, .05f);
    for (int k = 0; k < 8; k++) smoke(u.pos + V3{rnd(-.2f, .2f), rnd(.1f, .8f), rnd(-.2f, .2f)}, {rnd(-.3f, .3f), rnd(.3f, .8f), rnd(-.3f, .3f)}, {.05f, .035f, .09f}, .22f, .5f, rnd(.8f, 1.5f), .55f);
  }
  if (u.team != team) u.face = ahead(team);
  u.team = team, u.flags = flags;
}
/** 말을 집어 든다 / 끌고 다닌다. bx, by = 마우스가 가리키는 판 좌표 (칸 폭 1, 왼쪽 위 0) */
EXPORT(hold) void hold(int i, float bx, float by, int r, int c, int other) {
  if (i < 0 || i >= MAXU || !units[i].used) return;
  if (grab.i != i) { // 집는 순간
    grab.k = 0;
    V3 p = units[i].pos;
    wave(p, TEAM[units[i].team & 1], .45f, 1.0f);
    for (int k = 0; k < 5; k++) smoke(p + V3{rnd(-.25f, .25f), .06f, rnd(-.25f, .25f)}, {rnd(-.5f, .5f), rnd(.1f, .3f), rnd(-.5f, .5f)}, {.09f, .07f, .14f}, .12f, .3f, rnd(.4f, .7f), .35f);
  } else if (grab.r != r || grab.c != c) grab.k = 0;
  grab.i = i, grab.r = r, grab.c = c, grab.other = other;
  grab.at = {clampf(bx - 4.75f, -5.3f, 5.3f) * flip, 0, clampf(by - (4.f * ROW + .57735f), -4.7f, 4.7f) * flip};
}
/** 손을 놓는다: 자리가 바뀌지 않았으면 원래 칸으로 돌아간다 */
EXPORT(let_go) void let_go() {
  if (grab.i < 0) return;
  Unit& u = units[grab.i];
  u.from = u.pos, u.from.y = 0, u.t = 0, u.drop = u.lift, u.hop = 0;
  u.dur = clampf(.17f + len(u.to - u.from) * .16f, .19f, .55f);
  grab = Grab();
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
  if (slot) *slot = {true, true, r, c, 0, rnd()};
}
/** 장애물이 솟는 순간의 빛과 먼지 */
static void raised(V3 p) {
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

static float toward(float v, float goal, float dt, float speed) {
  float k = 1 - expf(-dt * speed), n = v + (goal - v) * k;
  if (fabsf(goal - n) > .01f) busy = true;
  return fabsf(goal - n) < .002f ? goal : n;
}
/** 메모 인장: 찍으면 튀어나오고, 바꾸면 동전처럼 뒤집히며 글자가 바뀌고, 지우면 줄어든다 */
static void stepSeal(Unit& u, V3 at, float dt, float shown) {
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
  float e = u.memoTurn * u.memoTurn * (3 - 2 * u.memoTurn), k = 1.15f * shown * u.memoK * (1 + .45f * sinf(PI * u.memoK)) * (1 - .12f * sinf(PI * e));
  instS[nS++] = {{p.x, p.y, p.z, 1}, {0, 0, 0, u.phase}, {(float)u.memo, u.memoLit, 0, 0}, {e < .5f ? e * PI : (e - 1) * PI, k, 0, 0}};
  // 인장 뒤로 번지는 빛 (인장보다 살짝 뒤라 앞면을 덮지 않는다)
  V3 back = p - V3{0, .62f, .78f} * .09f, col = MEMOC[u.memo];
  if (nQ < MAXQ) quads[nQ++] = {{back.x, back.y, back.z, .55f * k}, {col.x, col.y, col.z, (u.memo == 1 ? .30f : .55f) + .5f * u.memoLit}, {0, 0, 0, 0}};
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
    if (!alive && !fallen(i)) {
      busy = true;
      u.dis += dt * .95f;
      if (rnd() < dt * 60) spark(u.pos + V3{rnd(-.25f, .25f), clampf(1 - u.dis, 0, 1) * 1.1f, rnd(-.2f, .2f)}, {rnd(-.2f, .2f), rnd(.5f, 1.3f), rnd(-.2f, .2f)}, {1.f, .42f, .12f}, rnd(.02f, .05f), rnd(.5f, 1.2f), .3f);
      if (u.dis > 1.15f) { u.gone = true; continue; }
    }
    V3 prev = u.pos;
    float air = 0;
    const Act& play = act[i];
    bool mine = held() && starring(i) && cine.kind != C_LINE && cine.kind != C_ZONE && cine.kind != C_TRAPS; // 이 말의 변화는 장면이 보여 줄 때까지 붙잡아 둔다
    bool gripped = grab.i == i && alive;
    if (mine && carried(i)) u.pos = u.from;
    else if (gripped) {
      u.t = 1, u.land = 9;
      u.pos = mix3(u.pos, grab.at, 1 - expf(-dt * 24.f));
      u.lift = toward(u.lift, .58f + .03f * sinf(now * 3.4f), dt, 13);
    }
    else if (u.t < 1) {
      busy = true;
      u.t = fminf(1, u.t + dt / u.dur);
      float e = u.t * u.t * (3 - 2 * u.t);
      u.pos = mix3(u.from, u.to, e);
      air = sinf(PI * u.t) * u.hop, u.lift = u.drop * (1 - u.t * u.t);
      if (u.t >= 1) {
        u.land = 0;
        for (int k = 0; k < 7; k++) {
          float a = rnd(0, 2 * PI);
          smoke(u.to + V3{cosf(a) * .3f, .05f, sinf(a) * .3f}, {cosf(a) * .7f, .12f, sinf(a) * .7f}, {.09f, .07f, .14f}, .12f, .35f, rnd(.4f, .7f), .4f);
        }
        wave(u.to, TEAM[u.team & 1], .5f, .95f);
        if (u.drop > 0) wave(u.to, {1.f, .74f, .30f}, .6f, 1.35f), sparks(u.to + up(.05f), {1.f, .70f, .28f}, 16, 1.7f, 1.7f, .034f), u.drop = u.lift = 0; // 돌판에 쿵
      }
    }
    if (u.land < 1.2f) busy = true, u.land += dt;
    V3 vel = (u.pos - prev) * (1 / fmaxf(dt, .001f));
    u.leanX = toward(u.leanX, clampf(vel.z * .09f, -.4f, .4f), dt, 12), u.leanZ = toward(u.leanZ, clampf(-vel.x * .09f, -.4f, .4f), dt, 12);
    u.sel = toward(u.sel, u.flags & F_SELECTED ? 1.f : 0.f, dt, 10), u.pick = toward(u.pick, u.flags & F_PICK ? 1.f : 0.f, dt, 8);
    u.targ = toward(u.targ, u.flags & F_TARGET ? 1.f : 0.f, dt, 10), u.real = (mine && (cine.kind == C_SWAP || cine.kind == C_REMOTE)) || (held() && cine.kind == C_FINALE) ? u.real : toward(u.real, u.flags & F_REAL ? 1.f : 0.f, dt, 7);
    bool smoked = u.flags & F_SMOKED && !(mine && cine.kind == C_SMOKE), tracked = u.flags & F_TRACKED && !(mine && cine.kind == C_TRACK);
    bool snared = alive && (u.flags & F_TRAP || (u.flags & F_CAUGHT && !(mine && cine.kind == C_SHOCK))), caught = snared && u.flags & F_CAUGHT && !(mine && cine.kind == C_SHOCK);
    bool shielded = alive && u.flags & F_SHIELD && !(mine && cine.kind == C_SHIELD), guised = alive && u.flags & F_GUISE && !(mine && cine.kind == C_GUISE);
    u.snare = toward(u.snare, snared ? 1.f : 0.f, dt, 6), u.bite = toward(u.bite, caught ? 1.f : 0.f, dt, 9), u.guard = toward(u.guard, shielded ? 1.f : 0.f, dt, 6), u.mask = toward(u.mask, guised ? 1.f : 0.f, dt, 6);
    u.fog = toward(u.fog, smoked && alive ? 1.f : 0.f, dt, 6);
    u.ghost = toward(u.ghost, smoked ? .5f : u.flags & F_EXPOSED ? .55f : 0.f, dt, 6);
    u.hide = toward(u.hide, blocking(i) ? 1.12f : 0.f, dt, 9);
    // 바라보는 쪽: 평소에는 상대 진영, 스킬 장면의 주인공이면 카메라나 때릴 말 쪽으로 돌아선다
    float goal = facing(i);
    goal += 2 * PI * roundf((u.face - goal) / (2 * PI));
    u.face = toward(u.face, goal, dt, 7);
    float cf = cosf(u.face), sf = sinf(u.face), lx = u.leanX + play.leanX - .13f, lz = u.leanZ + play.leanZ; // .13 = 셰이더가 늘 주는 기울기. 어느 쪽을 보든 화면에서 같은 쪽으로 기운다
    float squash = 1 - .20f * sinf(clampf(u.land * 3.2f, 0, 1) * PI) * expf(-u.land * 2.f);
    float y = air + u.lift + (grab.other == i ? .10f + .02f * sinf(now * 5) : 0) + u.sel * (.17f + .022f * sinf(now * 3.1f)), dis = clampf(fmaxf(fmaxf(u.dis, play.dis), u.hide), 0, 1.2f);
    V3 at = {u.pos.x + play.off.x, y + play.off.y, u.pos.z + play.off.z};
    y = fmaxf(at.y, 0);
    float real = play.gold < 0 ? u.real : fmaxf(u.real, play.gold), ghost = play.ghost < 0 ? u.ghost : fmaxf(u.ghost, play.ghost);
    Inst& q = instP[nP++];
    q = {{at.x, at.y, at.z, play.size}, {(float)(u.team & 1), cine.play && cine.kind == C_FINALE && starring(i) ? 2 + real : real, dis, u.phase}, {u.sel + play.glow + (grab.other == i ? .8f : 0), u.pick, u.targ, ghost}, {play.yaw + u.face, squash, lx * cf - lz * sf + .13f, lx * sf + lz * cf}};
    instT[nP - 1] = {{q.pos[0], q.pos[1], q.pos[2], 1}, {q.a[0], q.a[1], fmaxf(q.a[2], 1.2f * (1 - play.tag)), q.a[3]}, {q.b[0], q.b[1], q.b[2], q.b[3]}, {(float)i, 0, 0, 0}};
    stepSeal(u, at, dt, play.tag * (1 - clampf(u.hide, 0, 1)));
    // 바닥: 닿은 그림자 + 팀 색 빛 웅덩이
    float vis = 1 - clampf(dis, 0, 1), up = 1 / (1 + y * 2.2f);
    V3 foot = {at.x, .004f, at.z};
    decal(foot, .66f, {0, 0, 0}, .85f * vis * up, 9);
    V3 pool = mix3(TEAM[u.team & 1], GOLDC, real * .8f);
    decal({foot.x, .006f, foot.z}, .92f + .25f * u.sel, pool, (.20f + .26f * u.sel + .12f * real) * vis, 8);
    if (u.sel > .02f) decal({foot.x, .012f, foot.z}, .62f, {1.f, .84f, .5f}, u.sel, 6, 1, u.phase * 9);
    if (u.targ > .02f) decal({foot.x, .013f, foot.z}, .64f, {1.f, .16f, .10f}, u.targ, 7, 1, u.phase * 9);
    if (tracked && alive && !play.dis) { // 추적 표식: 머리 위의 조준 문양 + 몸을 감싸는 고리 + 받침 밖으로 넓은 바닥 고리
      V3 c = {.30f, 1.f, .56f};
      float beat = .5f + .5f * sinf(now * 3.4f + u.phase * 6), show = vis;
      V3 top = at + V3{0, 1.60f + .035f * sinf(now * 2.1f + u.phase * 6), 0};
      quad(top, .250f + .012f * beat, c, show, 4, now * .55f);
      streak(at + V3{0, 1.16f, 0}, top - V3{0, .22f, 0}, c, .020f, (.55f + .3f * beat) * show);
      ::air(at + V3{0, .50f, 0}, .60f, c, .85f * show, 13, 1, now * .4f);
      decal({foot.x, .010f, foot.z}, .86f, c, 1.15f * show, 10, 1, u.phase * 9);
    }
    float own = at.y - air - u.lift; // 이빨은 땅에 박혀 있다: 말을 들어 올릴 때만 함께 들린다
    if (u.snare > .02f && !play.dis) { // 함정: 받침을 둘러싼 쇠이빨 + 머리 위의 이빨 문양 + 바닥의 핏빛 고리
      float beat = .5f + .5f * sinf(now * 2.1f + u.phase * 6), show = vis * u.snare;
      fangs({at.x, fmaxf(0, at.y - fmaxf(0, own)) * .9f, at.z}, .475f + .02f * u.bite, 8, .27f + .10f * u.bite, show, .62f - .62f * u.bite, .22f + .10f * beat + .55f * u.bite, dis, u.phase, .86f);
      quad(at + V3{0, 1.56f + .03f * sinf(now * 1.9f + u.phase * 6), 0}, (.205f + .055f * u.bite) * (.7f + .3f * u.snare), TRAPC, show, 9, 0, now * (.03f + .05f * u.bite)); // 이빨은 똑바로, 고리만 돈다
      decal({foot.x, .010f, foot.z}, .84f + .08f * u.bite, TRAPC, (.55f + .55f * u.bite + .15f * beat) * show, 10, 1, u.phase * 9);
    }
    if (u.mask > .02f && !play.dis) { // 위장: 머리 위의 가면 + 몸을 도는 금빛 고리
      float bob = sinf(now * 1.8f + u.phase * 6), show = vis * u.mask;
      quad(at + V3{0, 1.60f + (tracked ? .52f : 0) + .03f * bob, 0}, .275f * (.7f + .3f * u.mask), {1.f, .50f, .78f}, show, 8, 0, now * .05f);
      ::air(at + V3{0, .30f + .28f * bob * bob, 0}, .64f, {1.f, .62f, .30f}, .70f * show, 13, 1, now * .5f), ::air(at + V3{0, .80f - .22f * bob, 0}, .50f, {1.f, .50f, .78f}, .45f * show, 13, 1, -now * .4f);
    }
    if (u.guard > .02f && !play.dis) bubble(at, u.guard * vis, 0, u.phase);
    if (u.fog > .02f && !play.dis) { // 연막: 머리 위의 구름 문양 + 몸을 감싸고 도는 안개 고리 + 발밑의 안개
      V3 c = {.40f, .30f, 1.f}, mist = {.20f, .16f, .42f};
      float show = vis * u.fog, bob = sinf(now * 1.7f + u.phase * 6);
      V3 top = at + V3{0, 1.60f + .28f * real + (tracked ? .52f : 0) + .03f * bob, 0}; // 왕관이나 추적 표식과 겹치지 않게
      quad(top, .285f * (.7f + .3f * u.fog), c, show, 5, 0, now + u.phase * 9);
      decal({foot.x, .011f, foot.z}, 1.02f, mist, 1.1f * show, 16, 1, u.phase * 9);
      ::air(at + V3{0, .16f, 0}, .84f, mist, 1.0f * show, 16, 1, u.phase * 7 + 2), ::air(at + V3{0, .46f + .03f * bob, 0}, .70f, mist, .85f * show, 16, 1, u.phase * 5 + 4);
      u.smokeT -= dt;
      if (u.smokeT <= 0 && smoked) {
        u.smokeT = .13f;
        float a = rnd(0, 2 * PI);
        smoke(u.pos + V3{cosf(a) * .36f, rnd(.05f, .35f), sinf(a) * .36f}, {-sinf(a) * .30f, rnd(.10f, .30f), cosf(a) * .30f}, {.27f, .25f, .40f}, .20f, .15f, rnd(1.3f, 2.2f), .30f);
      }
    }
  }
}
/** 집어 든 말과 놓을 자리의 빛 */
static void drawGrab(float dt) {
  if (grab.i < 0) return;
  Unit& u = units[grab.i];
  busy = true;
  grab.k = toward(grab.k, 1, dt, 14);
  float pop = grab.k * (1 + .35f * sinf(PI * grab.k)), show = clampf(u.lift * 2.4f, 0, 1);
  V3 home = cellPos(u.r, u.c), foot = {u.pos.x, 0, u.pos.z}, gold = {1.f, .74f, .30f}, tc = TEAM[u.team & 1];
  bool ok = grab.r >= 0, moved = ok && (grab.r != u.r || grab.c != u.c);
  streak(foot + up(.02f), foot + up(u.lift + .1f), ok ? tc : V3{1.f, .16f, .10f}, .15f, .30f * show);
  if (moved) decal(home + up(.011f), .62f, tc, .75f * show, 13, 1, now * .5f);
  if (!ok) return decal(foot + up(.013f), .66f, {1.f, .16f, .10f}, 1.1f * show, 7);
  V3 p = cellPos(grab.r, grab.c);
  decal(p + up(.012f), 1.02f * pop, gold, .50f * show, 14, 1, now * .7f), decal(p + up(.014f), .62f, gold, .60f * show * grab.k, 6, 1, now);
  streak(p, p + up(1.9f), gold, .36f, .16f * show * grab.k);
  if (rnd() < .35f) spark(p + V3{rnd(-.4f, .4f), .03f, rnd(-.36f, .36f)}, up(rnd(.4f, 1.1f)), gold, rnd(.016f, .032f), rnd(.4f, .8f), 0);
  if (grab.other < 0) return;
  V3 o = flat(units[grab.other].pos), a = o + up(.5f), b = home + up(.15f); // 맞바꿀 말이 옮겨 갈 길
  for (int k = 0; k < 9; k++) {
    float f = fmodf(k / 9.f + now * .45f, 1.f);
    glow(mix3(a, b, f) + up(.55f * sinf(PI * f)), .075f, tc, .9f * sinf(PI * f) * show);
  }
}
static void stepScene(float dt) {
  nD = nQ = nB = nA = nC = nL = nF = 0;
  scan = Scan();
  busy = false;
  stepCine(dt);
  stepUnits(dt);
  drawGrab(dt);
  for (Barrier& b : bars) {
    if (!b.used) continue;
    if (b.keep && b.k == 0) {
      if (!barReady(cellPos(b.r, b.c))) continue;
      if (!cine.play) raised(cellPos(b.r, b.c)); // 장면 안에서는 장면이 직접 터뜨린다
    }
    b.k = toward(b.k, b.keep ? 1.f : 0.f, dt, b.keep ? 7.f : 9.f);
    if (!b.keep && b.k < .02f) { b.used = false; continue; }
    V3 p = cellPos(b.r, b.c);
    instB[nB++] = {{p.x, (b.k - 1) * 1.15f, p.z, 1.f}, {0, 0, 0, b.phase}, {0, 0, 0, 0}, {b.phase * 6.f, 1, 0, 0}};
    decal({p.x, .004f, p.z}, .7f, {0, 0, 0}, .8f * b.k, 9), decal({p.x, .006f, p.z}, .95f, {.42f, .14f, 1.f}, .55f * b.k, 8);
  }
  for (int i = 0; i < nMarks; i++) {
    Mark& m = marks[i];
    V3 p = cellPos(m.r, m.c), col = GOLDC;
    if ((m.kind == 1 || (m.kind == 5 && held() && cine.kind == C_FINALE)) && m.born == 0 && !markReady(p)) continue;
    if (m.born < 1) busy = true, m.born = fminf(1, m.born + dt * 3.2f);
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
    if (nQ < MAXQ) quads[nQ++] = {{p.p.x, p.p.y, p.p.z, p.size}, {p.col.x, p.col.y, p.col.z, a}, {(float)p.kind, p.rot, p.seed, 0}};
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
static void scanUniforms(const Prog& p) {
  const V3* v = &scan.a;
  for (int i = 0; i < 4; i++) glUniform3f(p.u[U_ScanA + i], v[i].x, v[i].y, v[i].z);
}
static void drawPieces(const Prog& p, const M4& vp, float mirror) {
  glUniformMatrix(p.u[U_VP], vp.m), glUniform1f(p.u[U_Mirror], mirror), glUniform1f(p.u[U_Time], now);
  mBarrier.draw(nB), mOrn.draw(4), mSeal.draw(nS), mTag.draw(tagTex ? nP : 0), mCrown.draw(nC), mFang.draw(nF);
}
static Inst instNear[MAXU], instFar[MAXU];
static int nNear = 0, nFarP = 0;
/** 화면에 크게 보이는 말은 촘촘한 도형으로, 나머지는 판에서 쓰는 도형으로. 화면 밖의 말은 뺀다 */
static void sortPieces() {
  static float big[MAXU]; // 한 칸이 화면에서 차지하는 크기 (px)
  nNear = nFarP = 0;
  for (int i = 0; i < nP; i++) {
    V3 p = {instP[i].pos[0], instP[i].pos[1] + .6f, instP[i].pos[2]};
    V4 a = mul(VP, p), b = mul(VP, p + camUp);
    float px = 1e9f;
    if (a.w > .2f && b.w > .2f) {
      float dx = (a.x / a.w - b.x / b.w) * rt.w * .5f, dy = (a.y / a.w - b.y / b.w) * rt.h * .5f;
      px = sqrtf(dx * dx + dy * dy);
      float mx = 1.1f * px * 2 / rt.w, my = 1.1f * px * 2 / rt.h;
      if (fabsf(a.x / a.w) > 1 + mx || fabsf(a.y / a.w) > 1 + my) continue;
    } else if (a.w < -1.5f) continue;
    big[nFarP] = px, instFar[nFarP++] = instP[i];
  }
  for (; nNear < 3; nNear++) { // 가장 크게 보이는 셋까지
    int best = -1;
    for (int i = 0; i < nFarP; i++)
      if (big[i] > 400 && (best < 0 || big[i] > big[best])) best = i;
    if (best < 0) break;
    instNear[nNear] = instFar[best], instFar[best] = instFar[--nFarP], big[best] = big[nFarP];
  }
}
enum { SHOW, CAST, REFLECT }; // 본 장면, 그림자, 돌판에 비친 모습
static void drawSculpts(const Prog& p, const M4& vp, int pass) {
  p.use(), glUniformMatrix(p.u[U_VP], vp.m), glUniform1f(p.u[U_Mirror], pass == REFLECT ? 1.f : pass == CAST ? -1.f : 0.f), glUniform1f(p.u[U_Time], now);
  if (pass != CAST) lightUniforms(p, true), scanUniforms(p), glActiveTexture(9), glBindTexture(GL_TEXTURE_2D, reliefTex.id), glUniform1i(p.u[U_Relief], 9);
  if (pass == SHOW) mPiece[0].draw(nNear), mPiece[1].draw(nFarP);
  else mPiece[2].draw(nP);
}
static void fullscreen(int fbo, int w, int h) {
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glViewport(w, h);
  glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
}

static void bindTile(const Prog& p) { glActiveTexture(8), glBindTexture(GL_TEXTURE_2D, tileTex.id), glUniform1i(p.u[U_Tile], 8); }
/** 방을 그려 둔다. 움직이는 동안에는 작게, 멈추면 또렷하게 한 번 더 */
static void drawHall(bool still) {
  if (!hallDirty && (hallSharp || !still)) return;
  hallDirty = false, hallSharp = still;
  hallScale = still ? 1 : fminf(1, sqrtf((quality == 2 ? 1.25e6f : .6e6f) / ((float)rt.w * rt.h)));
  int w = (int)(rt.w * hallScale), h = (int)(rt.h * hallScale);
  hallScale = (float)w / rt.w;
  glEnable(GL_DEPTH_TEST), glDisable(GL_BLEND), glDepthMask(1), glDisable(GL_CULL_FACE);
  pHall.use();
  glUniformMatrix(pHall.u[U_VP], hallVP.m), glUniform3f(pHall.u[U_Eye], eye.x, eye.y, eye.z);
  glUniform1i(pHall.u[U_Refl], 2), glUniform2f(pHall.u[U_Res], (float)rt.w, (float)rt.h);
  bindTile(pHall);
  auto all = [&]() { mFloorLamp.draw(FLAMPS), mLantern.draw(LAMPS), mStatue.draw(mStatue.n ? LAMPS : 0), mColumn.draw(COLS * 2), mHall.draw(1); }; // 앞의 것부터: 가려진 곳은 칠하지 않는다
  bool refl = quality >= 1;
  if (refl) { // 바닥에 비친 방
    glActiveTexture(2), glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, rt.reflFbo), glViewport((int)(rt.refl.w * hallScale), (int)(rt.refl.h * hallScale));
    glClear(0, 0, 0, 1, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUniform1f(pHall.u[U_Mirror], 1), all();
    glBindTexture(GL_TEXTURE_2D, rt.refl.id), glGenerateMipmap();
  }
  glBindFramebuffer(GL_FRAMEBUFFER, rt.msFbo), glViewport(w, h);
  glClear(.02f, .01f, .05f, 1, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glUniform1f(pHall.u[U_Mirror], 0), glUniform1f(pHall.u[U_ReflOn], refl ? 1.f : 0.f), all();
  glBlit(rt.msFbo, rt.hallFbo, w, h);
}
/** 그려 둔 방을 깔고 그 위에 살아 있는 빛을 얹는다 */
static void drawBack() {
  glDisable(GL_DEPTH_TEST), glDisable(GL_BLEND), glDepthMask(0);
  pBack.use(), bindTile(pBack);
  glActiveTexture(0), glBindTexture(GL_TEXTURE_2D, rt.hall.id);
  float dim = cine.on ? mixf(1, .62f, clampf(cine.k, 0, 1)) : 1;
  glUniform1i(pBack.u[U_T], 0), glUniform2f(pBack.u[U_Px], 1.f / rt.w, 1.f / rt.h), glUniform2f(pBack.u[U_Ext], hallScale, hallScale);
  glUniform1f(pBack.u[U_K], clampf(cine.k, 0, 1) * rt.h * .0062f * hallScale), glUniform1f(pBack.u[U_Time], now), glUniform1f(pBack.u[U_Exposure], dim);
  glBindVertexArray(emptyVao), glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
  glEnable(GL_BLEND), glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  pPart.use();
  glUniformMatrix(pPart.u[U_VP], hallVP.m), glUniform1f(pPart.u[U_Time], now);
  glUniform3f(pPart.u[U_Right], camRight.x, camRight.y, camRight.z), glUniform3f(pPart.u[U_Up], camUp.x, camUp.y, camUp.z);
  for (int i = 0; i < nFar; i++) farq[i].col[3] *= dim;
  qPart.draw(&farq[0].pos[0], nFar);
  glEnable(GL_DEPTH_TEST);
}
static void drawTable() {
  pTable.use(), lightUniforms(pTable, true), bindTile(pTable);
  glUniformMatrix(pTable.u[U_VP], VP.m), glUniform2f(pTable.u[U_Slab], SLAB_X, SLAB_Z), glUniform1f(pTable.u[U_Cut], SLAB_CUT);
  for (int i = 0; i < CANDLES; i++) glUniform4f(uCandle[i], CANDLE[i].x, CANDLE[i].y + .12f, CANDLE[i].z, candleLit(i) * (i < 2 ? .85f : i < 6 ? .45f : i < 8 ? .60f : .50f));
  mTable.draw(1);
}

/** 고른 시점을 부드럽게 따라간다. 움직였으면 true */
static bool stepView(float dt) {
  float k = 1 - expf(-dt * 16), far = 0;
  float *a = &seen.el, *b = &want.el;
  for (int i = 0; i < 5; i++) far = fmaxf(far, fabsf(b[i] - a[i]));
  if (far == 0) return false;
  for (int i = 0; i < 5; i++) a[i] = far < .0006f ? b[i] : a[i] + (b[i] - a[i]) * k;
  return true;
}
/** 한 장면 그리기. 비트 0 = 움직임이 있어 다음 장면을 바로 그려야 한다, 비트 1 = 시점이 바뀌었다(이름표를 다시 놓는다) */
EXPORT(frame) int frame(float t, float dt) {
  now = t;
  dt = clampf(dt, 0, .25f);
  bool moved = stepView(dt), was = cine.k > 0;
  stepScene(dt);
  if (hallOn) flames(), stepHall();
  if (desk::on && desk::step(dt)) busy = true;
  if (moved || was || cine.k > 0 || walk < 1) updateCamera();
  sortPieces(), mPiece[0].fill(instNear, nNear), mPiece[1].fill(instFar, nFarP), mPiece[2].fill(instP, nP);
  mBarrier.fill(instB, nB), mOrn.fill(instO, 4), mSeal.fill(instS, nS), mTag.fill(instT, nP), mCrown.fill(instC, nC), mFang.fill(instF, nF);
  // 1) 그림자 지도
  glEnable(GL_DEPTH_TEST), glDisable(GL_BLEND), glDepthMask(1), glDisable(GL_CULL_FACE);
  glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo), glViewport(shadowTex.w, shadowTex.h);
  glClear(0, 0, 0, 0, GL_DEPTH_BUFFER_BIT);
  glEnable(GL_POLYGON_OFFSET_FILL), glPolygonOffset(1.6f, 3.f);
  pDepth.use(), drawPieces(pDepth, lightVP, -1);
  drawSculpts(pSculptD, lightVP, CAST);
  if (hallOn) pTableD.use(), glUniformMatrix(pTableD.u[U_VP], lightVP.m), mTable.draw(1);
  glDisable(GL_POLYGON_OFFSET_FILL);
  if (hallOn) drawHall(!moved && cine.k <= 0 && walk >= 1);
  // 2) 바닥에 비친 말 (위아래를 뒤집어 그려 돌판이 읽는다)
  bool refl = quality >= 1;
  if (refl) {
    glBindFramebuffer(GL_FRAMEBUFFER, rt.reflFbo), glViewport(rt.refl.w, rt.refl.h);
    glClear(0, 0, 0, 0, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    pPiece.use(), lightUniforms(pPiece, true), scanUniforms(pPiece);
    drawPieces(pPiece, VP, 1);
    drawSculpts(pSculpt, VP, REFLECT);
    glActiveTexture(2), glBindTexture(GL_TEXTURE_2D, rt.refl.id), glGenerateMipmap();
  }
  // 3) 본 장면
  glBindFramebuffer(GL_FRAMEBUFFER, rt.msFbo), glViewport(rt.w, rt.h);
  glClear(0, 0, 0, 0, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  if (hallOn) drawBack();
  glEnable(GL_BLEND), glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA), glDepthMask(0);
  pDecal.use();
  glUniformMatrix(pDecal.u[U_VP], VP.m), glUniform1f(pDecal.u[U_Time], now);
  Quad under = {{0, SLAB_Y - SLAB_H, .25f, 6.4f}, {0, 0, 0, 1}, {12, 1, 0, 0}};
  if (!hallOn) qDecal.draw(&under.pos[0], 1);
  glDisable(GL_BLEND), glDepthMask(1);
  if (hallOn) drawTable();
  if (desk::on) desk::draw(VP, viewM, eye);
  pBoard.use(), lightUniforms(pBoard, true), scanUniforms(pBoard);
  glUniformMatrix(pBoard.u[U_VP], VP.m), glUniform1f(pBoard.u[U_Flip], flip);
  glUniform2f(pBoard.u[U_Ext], EXT_X, EXT_Z), glUniform2f(pBoard.u[U_Res], (float)rt.w, (float)rt.h), glUniform1f(pBoard.u[U_ReflOn], refl ? 1.f : 0.f);
  glUniform1i(pBoard.u[U_A], 3), glUniform1i(pBoard.u[U_B], 4), glUniform1i(pBoard.u[U_Refl], 2);
  glActiveTexture(3), glBindTexture(GL_TEXTURE_2D, texA.id);
  glActiveTexture(4), glBindTexture(GL_TEXTURE_2D, texB.id);
  glActiveTexture(6), glBindTexture(GL_TEXTURE_2D, rimTex);
  mBoard.draw(1);
  glEnable(GL_BLEND), glDepthMask(0);
  pDecal.use();
  qDecal.draw(&decals[0].pos[0], nD);
  glDisable(GL_BLEND), glDepthMask(1);
  pPiece.use(), lightUniforms(pPiece, true);
  drawPieces(pPiece, VP, 0);
  drawSculpts(pSculpt, VP, SHOW);
  glEnable(GL_BLEND), glDepthMask(0);
  if (nA) {
    pDecal.use();
    qDecal.draw(&airs[0].pos[0], nA);
  }
  pPart.use();
  glActiveTexture(7), glBindTexture(GL_TEXTURE_2D, orbTex), glUniform1i(pPart.u[U_T], 7);
  glUniformMatrix(pPart.u[U_VP], VP.m), glUniform1f(pPart.u[U_Time], now);
  glUniform3f(pPart.u[U_Right], camRight.x, camRight.y, camRight.z), glUniform3f(pPart.u[U_Up], camUp.x, camUp.y, camUp.z);
  qPart.draw(&quads[0].pos[0], nQ);
  if (nL) {
    pBeam.use(), scanUniforms(pBeam);
    glUniformMatrix(pBeam.u[U_VP], VP.m), glUniform1f(pBeam.u[U_Time], now), glUniform3f(pBeam.u[U_Eye], eye.x, eye.y, eye.z);
    qBeam.draw(&beams[0].pos[0], nL);
  }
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
  glUniform1i(pFinal.u[U_T], 0), glUniform1i(pFinal.u[U_Bloom], 5), glUniform1f(pFinal.u[U_Time], now), glUniform1f(pFinal.u[U_Exposure], cine.on ? mixf(1, cine.lum, clampf(cine.k * 3, 0, 1)) : 1.f);
  glBindTexture(GL_TEXTURE_2D, rt.color.id);
  glActiveTexture(5), glBindTexture(GL_TEXTURE_2D, rt.bloom[0].id);
  fullscreen(0, rt.w, rt.h);
  glBindVertexArray(0);
  return (busy || moved) | moved << 1;
}

// ---------------------------------------------------------------- 화면 위치 계산 (글자 / 클릭)
/** 판 좌표(칸 폭 1, 왼쪽 위 0) -> 캔버스 비율(0..1) 투영 행렬 3x3 (행 우선) */
EXPORT(homography) float* homography() {
  const float* m = baseVP.m;
  const float ox = 4.75f, oz = 4.f * ROW + .57735f;
  auto row = [&](int i, float* q) {
    q[0] = flip * m[i], q[1] = flip * m[8 + i], q[2] = m[12 + i] - flip * (ox * m[i] + oz * m[8 + i]);
  };
  float x[3], y[3], w[3];
  row(0, x), row(1, y), row(3, w);
  for (int i = 0; i < 3; i++) outBuf[i] = .5f * (x[i] + w[i]), outBuf[3 + i] = .5f * (w[i] - y[i]), outBuf[6 + i] = w[i];
  return outBuf;
}
/** 원판의 칸들 / 받침의 홈과 주머니의 화면 자리 (캔버스에 대한 비율) */
EXPORT(wh_places) float* wh_places() { return wh::places(wh::camAt(baseVP, baseV, baseEye, desk::WHEEL_AT, desk::WHEEL_K), (float)view.h / view.w); }
EXPORT(desk_places) float* desk_places() { return desk::places(baseVP, baseV, baseEye); }
/** 말마다 [발 u, 발 v, 머리 u, 머리 v, 칸 폭(u), 보임] */
EXPORT(unit_screen) float* unit_screen() {
  for (int i = 0; i < MAXU; i++) {
    Unit& u = units[i];
    float* o = &unitOut[i * 6];
    o[5] = u.used && !u.gone && (u.flags & F_ALIVE) ? 1.f - clampf(u.dis, 0, 1) : 0.f;
    float lift = u.sel * .17f + u.lift + (u.t < 1 ? sinf(PI * u.t) * u.hop : 0);
    V4 a = mul(baseVP, {u.pos.x, lift, u.pos.z + .34f}), b = mul(baseVP, {u.pos.x, lift + 1.19f, u.pos.z - .18f}), c = mul(baseVP, {u.pos.x + 1, lift, u.pos.z + .34f});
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
  V4 q = mul(baseVP, p);
  outBuf[0] = q.x / q.w * .5f + .5f, outBuf[1] = .5f - q.y / q.w * .5f;
  return outBuf;
}
