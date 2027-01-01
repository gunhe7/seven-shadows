// 도형 만들기: 육각 돌판, 석판 받침, 수정 장애물과 장식 (모두 코드로 생성). 말은 블렌더에서 깎아 온다 (tools/piece/, src/piece.js)
#pragma once
#include "math3d.hpp"

/** 말 / 장식 재질 번호 (셰이더의 MAT_* 와 같은 값) */
enum Mat {
  M_CLOTH = 0, M_ROBE = 1, M_GOLD = 2, M_GEM = 3, M_VOID = 4, M_EYE = 5, M_RIBBON = 6, M_BASE = 7, M_CROWN = 8,
  M_CRYSTAL = 9, M_ROCK = 10, M_FLOAT = 11, M_STOLE = 12, M_IRON = 13, M_SEAL = 14, M_SEALRIM = 15, M_TAG = 16, M_TAGRIM = 17, M_FANG = 18
};

struct Vtx {
  V3 p, n;
  float u, v;
  float mat, edge, ao; // edge = 천 가장자리까지의 거리(금테 폭 계산용)
};

constexpr int MAXV = 80000, MAXI = 260000;
struct Mesh {
  Vtx* v;
  uint32_t* idx;
  int nv = 0, ni = 0;
};
static Vtx vbuf[MAXV];
static uint32_t ibuf[MAXI];

struct Builder {
  Mesh m{vbuf, ibuf};
  int base = 0; // 이번 부품의 시작 정점

  void part() { base = m.nv; }
  int vtx(V3 p, float u, float v, float mat, float edge = 9, float ao = 1, V3 n = {0, 0, 0}) {
    m.v[m.nv] = {p, n, u, v, mat, edge, ao};
    return m.nv++;
  }
  void tri(int a, int b, int c) {
    m.idx[m.ni++] = a, m.idx[m.ni++] = b, m.idx[m.ni++] = c;
  }
  void quad(int a, int b, int c, int d) { tri(a, b, c), tri(a, c, d); }
  /** nu x nv 격자: 이미 추가된 정점(행 우선)을 면으로 잇는다 */
  void grid(int start, int nu, int nv, bool flip = false) {
    for (int j = 0; j < nv - 1; j++)
      for (int i = 0; i < nu - 1; i++) {
        int a = start + j * nu + i, b = a + 1, c = a + nu, d = c + 1;
        if (flip) quad(a, c, d, b);
        else quad(a, b, d, c);
      }
  }
  /** 이번 부품의 법선을 면 넓이 비율로 부드럽게. wrapNu > 0 이면 격자의 첫 열과 끝 열을 맞붙인다 */
  void smoothNormals(int istart, int wrapNu = 0) {
    for (int i = base; i < m.nv; i++) m.v[i].n = {0, 0, 0};
    for (int i = istart; i < m.ni; i += 3) {
      Vtx &a = m.v[m.idx[i]], &b = m.v[m.idx[i + 1]], &c = m.v[m.idx[i + 2]];
      V3 n = cross(b.p - a.p, c.p - a.p);
      a.n = a.n + n, b.n = b.n + n, c.n = c.n + n;
    }
    if (wrapNu)
      for (int i = base; i + wrapNu <= m.nv; i += wrapNu) {
        V3 n = m.v[i].n + m.v[i + wrapNu - 1].n;
        m.v[i].n = m.v[i + wrapNu - 1].n = n;
      }
    for (int i = base; i < m.nv; i++) m.v[i].n = norm(m.v[i].n);
  }
  /** 정점을 공유하지 않는 각진 면 (보석, 바위) */
  void facet(V3 a, V3 b, V3 c, float mat, float ua = 0, float ub = 1, float uc = .5f, float ao = 1) {
    V3 n = norm(cross(b - a, c - a));
    int i = vtx(a, ua, a.y, mat, 9, ao, n);
    vtx(b, ub, b.y, mat, 9, ao, n);
    vtx(c, uc, c.y, mat, 9, ao, n);
    tri(i, i + 1, i + 2);
  }
  /** 회전체: 옆모습 점들을 y축 둘레로 돌린다. 점마다 재질을 따로 준다 */
  void lathe(const V2* prof, const float* mats, int n, int seg, float ao = 1) {
    for (int k = 0; k < n - 1; k++) {
      part();
      int is = m.ni, s = m.nv;
      for (int j = 0; j < 2; j++)
        for (int i = 0; i <= seg; i++) {
          float a = 2 * PI * i / seg;
          V2 q = prof[k + j];
          vtx({sinf(a) * q.x, q.y, cosf(a) * q.x}, (float)i / seg, q.y, mats[k], 9, ao);
        }
      grid(s, seg + 1, 2);
      smoothNormals(is, seg + 1);
    }
  }
  /** 위아래로 뾰족한 팔면체 보석 */
  void octa(V3 c, V3 r, float mat, float pitch = 0) {
    V3 p[6] = {{0, r.y, 0}, {0, -r.y, 0}, {r.x, 0, 0}, {0, 0, r.z}, {-r.x, 0, 0}, {0, 0, -r.z}};
    for (V3& q : p) q = rotX(q, pitch) + c;
    for (int i = 0; i < 4; i++) {
      V3 a = p[2 + i], b = p[2 + (i + 1) % 4];
      facet(p[0], b, a, mat), facet(p[1], a, b, mat);
    }
  }
  /** 네 갈래 별: 가운데가 솟은 각진 금 장식. rx, ry = 뾰족한 끝까지, t = 두께 */
  void star(V3 c, float rx, float ry, float t, float mat, float pitch) {
    V3 out[8];
    for (int i = 0; i < 8; i++) {
      float a = i * PI / 4;
      float k = i & 1 ? .24f : 1.f;
      out[i] = {sinf(a) * rx * k, cosf(a) * ry * k, 0};
    }
    V3 top = rotX({0, 0, t}, pitch) + c;
    for (V3& q : out) q = rotX(q, pitch) + c;
    for (int i = 0; i < 8; i++) facet(top, out[(i + 1) % 8], out[i], mat);
  }
};

inline V3 catmull(V3 a, V3 b, V3 c, V3 d, float t) {
  float t2 = t * t, t3 = t2 * t;
  auto f = [&](float p0, float p1, float p2, float p3) {
    return .5f * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (3 * p1 - p0 - 3 * p2 + p3) * t3);
  };
  return {f(a.x, b.x, c.x, d.x), f(a.y, b.y, c.y, d.y), f(a.z, b.z, c.z, d.z)};
}

// ---------------------------------------------------------------- 두건 (홈의 문지기 석상이 쓴다: gate.hpp)
/** 두건 고리 하나: 위 꼭짓점 -> 오른쪽 -> 아래 가운데 (왼쪽은 거울) */
constexpr int HK = 7;
struct HoodRing { V3 k[HK]; };
inline V3 hoodRingAt(const HoodRing& r, float t) { // t: 0 = 위, .5 = 아래, 1 = 다시 위
  bool left = t > .5f;
  float s = (left ? 1 - t : t) * 2 * (HK - 1);
  int i = (int)s;
  if (i > HK - 2) i = HK - 2;
  auto at = [&](int j) -> V3 {
    if (j < 0) return {-r.k[-j].x, r.k[-j].y, r.k[-j].z};
    if (j > HK - 1) { int q = 2 * (HK - 1) - j; return {-r.k[q].x, r.k[q].y, r.k[q].z}; }
    return r.k[j];
  };
  V3 p = catmull(at(i - 1), at(i), at(i + 1), at(i + 2), s - i);
  if (left) p.x = -p.x;
  return p;
}

// ---------------------------------------------------------------- 마지막 장면의 큰 금관
/** 두 겹 테, 여덟 갈래 백합 뿔, 구슬과 보석. 바닥이 y = .11 (그 아래는 셰이더가 받침으로 본다) */
inline void buildCrown(Builder& b) {
  constexpr float Y = .11f, R = .25f;
  auto ring = [&](float y, float r, float w, float h) { // 둥근 테 하나
    V2 p[9];
    float m[8];
    for (int i = 0; i < 9; i++) p[i] = {r + w * cosf(-i * PI / 4), y + h * sinf(-i * PI / 4)};
    for (float& q : m) q = M_GOLD;
    b.lathe(p, m, 9, 56);
  };
  ring(Y + .020f, R + .006f, .020f, .018f), ring(Y + .108f, R + .012f, .013f, .012f);
  // 테 사이의 띠: 안팎 두 겹
  V2 band[] = {{R - .004f, Y + .10f}, {R + .006f, Y + .10f}, {R + .001f, Y + .03f}, {R - .010f, Y + .03f}, {R - .004f, Y + .10f}};
  float bm[] = {M_GOLD, M_GOLD, M_GOLD, M_GOLD};
  b.lathe(band, bm, 5, 56);
  for (int i = 0; i < 8; i++) {
    float a = i * PI / 4, big = i & 1 ? .66f : 1.f;
    V3 out = {sinf(a), 0, cosf(a)}, side = {cosf(a), 0, -sinf(a)};
    // 뿔: 아래가 넓고 잘록해졌다가 창끝처럼 솟는다. 살짝 바깥으로 벌어진다
    const float hs[] = {.0f, .16f, .34f, .50f, .66f, .82f, 1.f}, ws[] = {.078f, .046f, .026f, .040f, .046f, .024f, .001f};
    for (int sgn : (const int[]){1, -1}) {
      b.part();
      int is = b.m.ni, st = b.m.nv;
      for (int j = 0; j < 7; j++)
        for (int k = 0; k < 3; k++) {
          float h = hs[j] * .27f * big, w = ws[j] * (i & 1 ? .85f : 1.f) * (k - 1), lean = .010f + .060f * hs[j] * hs[j];
          b.vtx(out * (R + lean + (k == 1 ? .017f * sgn * (1 - hs[j] * .8f) : 0)) + side * w + V3{0, Y + .112f + h, 0}, k * .5f, hs[j], M_GOLD);
        }
      b.grid(st, 3, 7, sgn < 0);
      b.smoothNormals(is);
    }
    float top = Y + .112f + .27f * big;
    b.octa(out * (R + .070f) + V3{0, top + .022f, 0}, {.020f, .030f, .020f}, M_GOLD);
    b.octa(out * (R + .030f) + V3{0, Y + .112f + .165f * big, 0}, {.018f, .028f * big + .006f, .018f}, M_GEM);
    float a2 = a + PI / 8; // 테에 박힌 보석
    b.octa({sinf(a2) * (R + .010f), Y + .066f, cosf(a2) * (R + .010f)}, {.022f, .026f, .022f}, i & 1 ? M_GOLD : M_GEM);
  }
}

// ---------------------------------------------------------------- 장애물: 솟아오른 흑수정 무리
inline void crystal(Builder& b, V3 foot, V3 dir, float h, float r, float mat, int seg, float twist) {
  dir = norm(dir);
  V3 x = norm(cross({0.3f, .1f, 1}, dir)), z = cross(x, dir);
  V3 lo[8], hi[8], tip = foot + dir * h;
  for (int i = 0; i < seg; i++) {
    float a = twist + 2 * PI * i / seg, k = 1 + .18f * sinf(i * 2.4f + twist * 5);
    V3 o = x * (cosf(a) * r * k) + z * (sinf(a) * r * k);
    lo[i] = foot + o * .82f;
    hi[i] = foot + o * 1.04f + dir * (h * (.62f + .06f * sinf(i * 3.1f + twist)));
  }
  for (int i = 0; i < seg; i++) {
    int j = (i + 1) % seg;
    b.facet(lo[i], hi[i], hi[j], mat, 0, 0, 1);
    b.facet(lo[i], hi[j], lo[j], mat, 0, 1, 1);
    b.facet(hi[i], tip, hi[j], mat, 0, .5f, 1);
  }
}
inline void buildBarrier(Builder& b) {
  rngState = 77123;
  crystal(b, {.0f, -.05f, -.04f}, {.05f, 1, -.06f}, 1.0f, .15f, M_CRYSTAL, 6, .3f);
  crystal(b, {-.17f, -.05f, .05f}, {-.34f, 1, .1f}, .68f, .105f, M_CRYSTAL, 6, 1.1f);
  crystal(b, {.19f, -.05f, .03f}, {.38f, 1, .06f}, .74f, .11f, M_CRYSTAL, 6, 2.0f);
  crystal(b, {.05f, -.05f, .19f}, {.12f, 1, .42f}, .46f, .085f, M_CRYSTAL, 5, .7f);
  crystal(b, {-.08f, -.05f, -.21f}, {-.2f, 1, -.42f}, .6f, .09f, M_CRYSTAL, 5, 2.6f);
  crystal(b, {-.24f, -.05f, -.12f}, {-.7f, 1, -.2f}, .38f, .06f, M_CRYSTAL, 5, .2f);
  crystal(b, {.25f, -.05f, -.12f}, {.75f, 1, -.25f}, .36f, .06f, M_CRYSTAL, 5, 1.7f);
  for (int i = 0; i < 16; i++) {
    float a = i * 2 * PI / 16 + rnd(-.12f, .12f), r = rnd(.27f, .4f), s = rnd(.045f, .1f);
    crystal(b, {sinf(a) * r, -.03f, cosf(a) * r}, {rnd(-.8f, .8f), 1, rnd(-.8f, .8f)}, s * 1.5f, s, M_ROCK, 5, rnd(0, 6));
  }
}

// ---------------------------------------------------------------- 네 모서리 장식: 금 받침 위에 떠 있는 수정
/** 함정의 쇠이빨 하나 (높이 1): 뿌리는 원점, 끝은 안쪽(-z)으로 휜다. 네 모서리가 선 각진 칼날이고, 어깨에 미늘이 하나 있다. u = 모서리(0 등, .25 옆, .5 배), v = 높이 */
inline void buildFang(Builder& b) {
  constexpr int K = 8;
  V3 q[K][4];
  for (int j = 0; j < K; j++) {
    float t = (float)j / (K - 1), r = (j == 1 ? 1.28f : 1) * powf(1 - t, .92f), y = t - .06f, z = .05f * sinf(PI * t) - .30f * t * t;
    q[j][0] = {0, y, z + .155f * r}, q[j][1] = {.115f * r, y, z}, q[j][2] = {0, y, z - .085f * r}, q[j][3] = {-.115f * r, y, z};
  }
  const float U[5] = {0, .25f, .5f, .75f, 1};
  for (int j = 0; j < K - 1; j++)
    for (int i = 0; i < 4; i++) {
      V3 a = q[j][i], c = q[j][(i + 1) % 4], d = q[j + 1][i], e = q[j + 1][(i + 1) % 4];
      float ao = .5f + .5f * smooth(0, 2.f, (float)j);
      b.facet(a, c, e, M_FANG, U[i], U[i + 1], U[i + 1], ao);
      if (j < K - 2) b.facet(a, e, d, M_FANG, U[i], U[i + 1], U[i], ao);
    }
}

inline void buildOrnament(Builder& b) {
  V2 p[] = {{.30f, -.05f}, {.33f, -.03f}, {.33f, .0f}, {.30f, .02f}, {.24f, .035f}, {.22f, .06f}, {.15f, .1f}, {.11f, .17f}, {.15f, .22f}, {.21f, .26f}, {.21f, .285f}, {.17f, .285f}, {.11f, .22f}, {.0f, .2f}};
  float m[] = {M_GOLD, M_GOLD, M_GOLD, M_IRON, M_GOLD, M_IRON, M_IRON, M_IRON, M_GOLD, M_GOLD, M_GOLD, M_BASE, M_BASE};
  b.lathe(p, m, 14, 28);
  for (int i = 0; i < 4; i++) { // 수정을 감싸는 발톱
    float a = i * PI / 2 + PI / 4;
    b.part();
    int is = b.m.ni, s = b.m.nv;
    for (int j = 0; j < 8; j++)
      for (int k = 0; k < 5; k++) {
        float v = j / 7.f, q = k * PI / 2, w = .02f * (1 - v * .8f);
        float r = .19f + .07f * sinf(v * 2.6f), y = .27f + .3f * v;
        V3 c = {sinf(a) * r, y, cosf(a) * r}, side = {cosf(a), 0, -sinf(a)}, out = {sinf(a), 0, cosf(a)};
        b.vtx(c + side * (cosf(q) * w) + out * (sinf(q) * w), v, k / 4.f, M_GOLD);
      }
    b.grid(s, 5, 8, true);
    b.smoothNormals(is, 5);
  }
  b.octa({0, .62f, 0}, {.12f, .26f, .12f}, M_FLOAT);
}

// ---------------------------------------------------------------- 번호 명패: 받침 앞에 붙는 금테 칠보판 (글자는 셰이더가 새긴다)
/** 눕힌 채로 만든다: 앞면이 +y, 글자의 위쪽이 -z. 세우는 일은 PIECE_VS 가 맡는다. 앞면의 uv 는 글자 그림 한 칸 */
inline void buildTag(Builder& b) {
  const float W = .252f, H = .114f, C = .048f, FW = .224f, FH = .112f;
  static const V2 ring[] = {{.014f, -.034f}, {0, -.016f}, {0, .010f}, {.011f, .026f}, {.021f, .026f}, {.033f, .007f}}; // 안쪽으로 들어온 폭, 높이
  auto pt = [&](int i, V2 q) -> V3 {
    float w = W - q.x, h = H - q.x, c = C - q.x * .586f;
    const float X[8] = {w - c, w, w, w - c, c - w, -w, -w, c - w}, Z[8] = {-h, c - h, h - c, h, h, h - c, c - h, -h};
    return {X[i & 7], q.y, Z[i & 7]};
  };
  for (int k = 0; k < 5; k++)
    for (int i = 0; i < 8; i++) {
      V3 a = pt(i, ring[k]), e = pt(i + 1, ring[k]), c = pt(i, ring[k + 1]), d = pt(i + 1, ring[k + 1]);
      b.facet(a, c, e, M_TAGRIM), b.facet(e, c, d, M_TAGRIM);
    }
  int s = b.vtx({0, ring[5].y, 0}, .5f, .5f, M_TAG, 9, 1, {0, 1, 0});
  for (int i = 0; i < 8; i++) {
    V3 p = pt(i, ring[5]);
    b.vtx(p, .5f + p.x / (2 * FW), .5f + p.z / (2 * FH), M_TAG, 9, 1, {0, 1, 0});
  }
  for (int i = 0; i < 8; i++) b.tri(s, s + 1 + (i + 1) % 8, s + 1 + i);
  for (int k = -1; k <= 1; k += 2) b.octa({k * W, .010f, 0}, {.030f, .026f, .044f}, M_TAGRIM); // 양 끝의 금 못
}

// ---------------------------------------------------------------- 메모 인장: 말의 가슴에 달리는 금테 브로치 (글자는 셰이더가 새긴다)
/** 눕힌 채로 만든다: 앞면이 +y, 글자의 위쪽이 -z. 세우고 돌리는 일은 PIECE_VS 가 맡는다 */
inline void buildSeal(Builder& b) {
  const float R = .160f; // 글자가 새겨진 앞면의 반지름
  V2 p[] = {{.0f, -.030f}, {.168f, -.030f}, {.200f, -.012f}, {.206f, .010f}, {.196f, .030f}, {.180f, .036f}, {.166f, .028f}, {R, .010f}};
  float m[] = {M_SEALRIM, M_SEALRIM, M_SEALRIM, M_SEALRIM, M_SEALRIM, M_SEALRIM, M_SEALRIM};
  b.lathe(p, m, 8, 44);
  { // 앞면: 가운데가 살짝 솟은 원판
    b.part();
    const int seg = 44, ring = 5;
    int s = b.m.nv;
    for (int j = 0; j < ring; j++)
      for (int i = 0; i <= seg; i++) {
        float a = 2 * PI * i / seg, k = 1 - (float)j / (ring - 1), x = sinf(a) * k, z = cosf(a) * k;
        b.vtx({x * R, .010f + .014f * (1 - k * k), z * R}, x, -z, M_SEAL, 9, 1, norm({x * .17f, 1, z * .17f}));
      }
    b.grid(s, seg + 1, ring);
  }
  // 대각선 네 방향으로 뻗은 뾰족한 금 장식 (얼굴과 이름표를 가리지 않게)
  auto face = [&](V3 a, V3 q, V3 c, float up) {
    if (cross(q - a, c - a).y * up < 0) b.facet(a, c, q, M_SEALRIM);
    else b.facet(a, q, c, M_SEALRIM);
  };
  for (int i = 0; i < 4; i++) {
    float a = i * PI / 2 + PI / 4;
    V3 d = {sinf(a), 0, -cosf(a)}, t = {cosf(a), 0, sinf(a)};
    V3 l = d * .186f - t * .056f, r = d * .186f + t * .056f, tip = d * .285f;
    for (int side = 0; side < 2; side++) {
      float up = side ? -1.f : 1.f;
      V3 top = d * .200f + V3{0, .030f * up, 0};
      face(top, l, tip, up), face(top, tip, r, up);
    }
  }
}

// ---------------------------------------------------------------- 판: 육각 돌 81개 + 석판 받침
constexpr int N = 9;
constexpr float ROW = .8660254f;
constexpr float SLAB_X = 5.46f, SLAB_Z = 4.80f, SLAB_CUT = .42f, SLAB_H = .62f, SLAB_Y = -.06f;
inline float cellX(int r, float c) { return c + .5f * (r & 1) - 4.25f; }
inline float cellZ(float r) { return (r - 4) * ROW; }

inline void buildBoard(Builder& b) {
  rngState = 4242;
  // 돌판: 모서리를 둥글린 육각기둥 (mat 0, edge = 칸 난수)
  for (int r = 0; r < N; r++)
    for (int c = 0; c < N; c++) {
      float cx = cellX(r, c), cz = cellZ(r), seed = rnd();
      float h = -.016f * rnd(), tx = rnd(-.011f, .011f), tz = rnd(-.011f, .011f);
      const float R = .57735f * .962f;
      struct { float r, y; } ring[] = {{R, -.12f}, {R, -.034f}, {R - .006f, -.014f}, {R - .022f, -.003f}, {R - .05f, 0}};
      b.part();
      int s = b.m.nv;
      const int K = 18;
      for (int j = 0; j < 5; j++)
        for (int i = 0; i <= K; i++) {
          int q = (i % K) / 3, w = (i % K) % 3 - 1; // 꼭짓점마다 점 3개로 살짝 둥글린다
          float a = q * PI / 3, rr = ring[j].r, off = w * .05f;
          V3 corner = {sinf(a) * rr, 0, cosf(a) * rr};
          V3 tan = {cosf(a), 0, -sinf(a)};
          float in = w ? .0287f : .012f;
          V3 p = corner + tan * off - V3{sinf(a), 0, cosf(a)} * in;
          static const float ny[] = {0, .1f, .55f, .9f, 1};
          V3 out = {sinf(a + w * .35f), 0, cosf(a + w * .35f)};
          V3 n = norm(out * sqrtf(1 - ny[j] * ny[j]) + V3{tx, ny[j], tz});
          b.vtx({cx + p.x, h + ring[j].y, cz + p.z}, seed, 0, 0, seed, 1, n);
        }
      b.grid(s, K + 1, 5);
      int ctr = b.vtx({cx, h, cz}, seed, 0, 0, seed, 1, norm({tx, 1, tz}));
      for (int i = 0; i < K; i++) b.tri(s + 4 * (K + 1) + i, s + 4 * (K + 1) + i + 1, ctr);
    }
  // 석판: 모서리를 잘라낸 팔각 판. mat 1 = 윗면(구운 재질), 2 = 옆면
  auto oct = [&](float in, int i) -> V2 {
    float X = SLAB_X - in, Z = SLAB_Z - in, C = SLAB_CUT - in * .586f;
    V2 p[8] = {{X - C, Z}, {X, Z - C}, {X, -Z + C}, {X - C, -Z}, {-X + C, -Z}, {-X, -Z + C}, {-X, Z - C}, {-X + C, Z}};
    return p[i & 7];
  };
  {
    b.part();
    int ctr = b.vtx({0, SLAB_Y, 0}, 0, 0, 1, 0, 1, {0, 1, 0}), s = b.m.nv;
    for (int i = 0; i < 8; i++) b.vtx({oct(0, i).x, SLAB_Y, oct(0, i).y}, 0, 0, 1, 0, 1, {0, 1, 0});
    for (int i = 0; i < 8; i++) b.tri(ctr, s + i, s + (i + 1) % 8);
  }
  struct { float in, y, ny; } side[] = {{0, SLAB_Y, 1}, {-.03f, SLAB_Y - .012f, .7f}, {-.045f, SLAB_Y - .045f, 0}, {-.045f, SLAB_Y - .1f, 0}, {-.02f, SLAB_Y - .12f, -.5f}, {.0f, SLAB_Y - .14f, .0f}, {.0f, SLAB_Y - .44f, .0f}, {-.03f, SLAB_Y - .46f, .6f}, {-.05f, SLAB_Y - .5f, .1f}, {-.05f, SLAB_Y - .56f, 0}, {.0f, SLAB_Y - SLAB_H, -.6f}};
  for (int i = 0; i < 8; i++) {
    V2 a = oct(0, i), c = oct(0, i + 1);
    V3 out = norm({c.y - a.y, 0, -(c.x - a.x)});
    if (out.x * (a.x + c.x) + out.z * (a.y + c.y) < 0) out = out * -1.f;
    float L = len(V3{c.x - a.x, 0, c.y - a.y});
    b.part();
    int s = b.m.nv;
    for (auto& q : side)
      for (int k = 0; k < 2; k++) {
        V2 p = oct(q.in, i + k);
        b.vtx({p.x, q.y, p.y}, k * L, q.y - SLAB_Y, 2, i, 1, norm(out * sqrtf(1 - q.ny * q.ny) + V3{0, q.ny, 0}));
      }
    b.grid(s, 2, 11, true);
  }
}
