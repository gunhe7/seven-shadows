// 게임이 벌어지는 방: 밤의 성소. 기둥이 늘어선 회랑 한가운데의 테이블 위에 판이 놓여 있다 (모두 코드로 생성)
// 좌표는 판과 같다 (칸 폭 = 1, 판 윗면 y = 0). 바닥은 y = FLOOR
#pragma once
#include "mesh.hpp"

constexpr float FLOOR = -4.7f;
constexpr float COL_X = 16.5f, COL_GAP = 8.f, WALL_X = 25.f, BACK_Z = -27.f, FRONT_Z = 29.f; // 기둥 줄, 기둥 간격, 옆벽, 뒷벽(제단), 앞벽
constexpr int COLS = 7;                                                                      // 한 줄의 기둥 수
constexpr float SPRING = 12.6f;                                                             // 아치가 시작되는 높이 (바닥에서)
constexpr float DAIS = 2.7f, DAIS_Z = -20.4f;                                               // 제단의 높이와 앞면
constexpr float TAB_L = -11.70f, TAB_R = 6.42f, TAB_B = -6.05f, TAB_F = 5.30f, TAB_Y = SLAB_Y - SLAB_H; // 테이블 왼쪽 / 오른쪽 / 뒤 / 앞 끝, 윗면. 판은 오른쪽에, 원판과 구슬은 왼쪽에 놓인다

/** 방의 재질 (HALL_FS 와 같은 값) */
enum HallMat { H_WALL = 0, H_COL = 1, H_GOLD = 2, H_FLOOR = 3, H_WINDOW = 4, H_LAMP = 5, H_BANNER = 6, H_STATUE = 7, H_PORTAL = 8, H_STEP = 9, H_ROSE = 10, H_RIB = 11, H_ARCADE = 12, H_DARK = 13, H_LIGHT = 14, H_WAX = 15 };
/** 테이블과 그 위 물건의 재질 (TABLE_FS 와 같은 값) */
enum TableMat { T_WOOD = 0, T_GOLD = 1, T_CLOTH = 2, T_WAX = 3, T_LEATHER = 4, T_PAPER = 5, T_SILVER = 6, T_GEM = 7, T_APRON = 8 };

inline void prismFace(Builder& b, float a0, float a1, V2 p, V2 r, float mat, int i, float side, float squash) {
  V3 q[4] = {{sinf(a0) * p.x, p.y, cosf(a0) * p.x * squash}, {sinf(a1) * p.x, p.y, cosf(a1) * p.x * squash}, {sinf(a1) * r.x, r.y, cosf(a1) * r.x * squash}, {sinf(a0) * r.x, r.y, cosf(a0) * r.x * squash}};
  V3 n = cross(q[1] - q[0], q[3] - q[0]);
  if (len(n) < 1e-7f) n = cross(q[2] - q[1], q[3] - q[1]);
  n = norm(n);
  float w = fmaxf(p.x, r.x) * side;
  int s = b.vtx(q[0], i * w, q[0].y, mat, w * .5f, 1, n);
  b.vtx(q[1], (i + 1) * w, q[1].y, mat, w * .5f, 1, n), b.vtx(q[2], (i + 1) * w, q[2].y, mat, w * .5f, 1, n), b.vtx(q[3], i * w, q[3].y, mat, w * .5f, 1, n);
  b.quad(s, s + 1, s + 2, s + 3);
}
/** 각기둥: 옆모습을 면마다 납작하게 돌린다. half = 네모기둥처럼 모서리가 비스듬히 서게 */
inline void prism(Builder& b, const V2* p, const float* mats, int n, int seg, float turn = 0, float squash = 1) {
  float side = 2 * sinf(PI / seg);
  for (int i = 0; i < seg; i++) {
    float a0 = turn + 2 * PI * i / seg, a1 = turn + 2 * PI * (i + 1) / seg;
    for (int k = 0; k < n - 1; k++) {
      const int cut = (int)ceilf(fabsf(p[k + 1].y - p[k].y) / 1.25f - .01f); // 긴 면은 잘게
      if (cut > 1) {
        V2 sub[2];
        for (int c = 0; c < cut; c++) {
          float t0 = (float)c / cut, t1 = (float)(c + 1) / cut;
          sub[0] = {mixf(p[k].x, p[k + 1].x, t0), mixf(p[k].y, p[k + 1].y, t0)}, sub[1] = {mixf(p[k].x, p[k + 1].x, t1), mixf(p[k].y, p[k + 1].y, t1)};
          prismFace(b, a0, a1, sub[0], sub[1], mats[k], i, side, squash);
        }
        continue;
      }
      prismFace(b, a0, a1, p[k], p[k + 1], mats[k], i, side, squash);
    }
  }
}
inline void quadAt(Builder& b, V3 o, V3 x, V3 y, V2 uv0, V2 uv1, float mat, float edge = 9, float cell = 1.7f) {
  int nx = (int)ceilf(len(x) / cell), ny = (int)ceilf(len(y) / cell);
  V3 n = norm(cross(x, y));
  int s = b.m.nv;
  for (int j = 0; j <= ny; j++)
    for (int i = 0; i <= nx; i++) {
      float u = (float)i / nx, v = (float)j / ny;
      b.vtx(o + x * u + y * v, mixf(uv0.x, uv1.x, u), mixf(uv0.y, uv1.y, v), mat, edge, 1, n);
    }
  b.grid(s, nx + 1, ny + 1);
}
inline void boxAt(Builder& b, V3 lo, V3 hi, float mat) {
  V3 d = hi - lo;
  quadAt(b, {lo.x, lo.y, hi.z}, {d.x, 0, 0}, {0, d.y, 0}, {lo.x, lo.y}, {hi.x, hi.y}, mat);
  quadAt(b, {hi.x, lo.y, lo.z}, {-d.x, 0, 0}, {0, d.y, 0}, {hi.x, lo.y}, {lo.x, hi.y}, mat);
  quadAt(b, {hi.x, lo.y, hi.z}, {0, 0, -d.z}, {0, d.y, 0}, {hi.z, lo.y}, {lo.z, hi.y}, mat);
  quadAt(b, {lo.x, lo.y, lo.z}, {0, 0, d.z}, {0, d.y, 0}, {lo.z, lo.y}, {hi.z, hi.y}, mat);
  quadAt(b, {lo.x, hi.y, hi.z}, {d.x, 0, 0}, {0, 0, -d.z}, {lo.x, hi.z}, {hi.x, lo.z}, mat);
}

/** 길을 따라 단면을 늘인다. p = 자리, o = 바깥쪽, b = 옆쪽 */
struct Frame { V3 p, o, b; };
inline void sweep(Builder& b, const Frame* f, int n, const V2* sec, const float* mats, int m) {
  for (int k = 0; k < m - 1; k++) {
    b.part();
    int is = b.m.ni, s = b.m.nv;
    float L = 0;
    for (int i = 0; i < n; i++) {
      if (i) L += len(f[i].p - f[i - 1].p);
      for (int j = 0; j < 2; j++) b.vtx(f[i].p + f[i].o * sec[k + j].x + f[i].b * sec[k + j].y, L, (float)j, mats[k]);
    }
    b.grid(s, 2, n);
    b.smoothNormals(is);
  }
}
/** 뾰족 아치의 길. o = 아치가 시작되는 높이의 가운데, x = 가로쪽, side = 두께 쪽, a = 반폭, h = 솟은 높이, leg = 아래로 내린 다리 */
inline int archPath(Frame* f, V3 o, V3 x, V3 side, float a, float h, float leg, int seg) {
  float d = (h * h - a * a) / (2 * a), R = a + d, top = acosf(clampf(d / R, -1, 1));
  int n = 0;
  auto put = [&](float px, float py, float nx, float ny) { f[n++] = {o + x * px + V3{0, py, 0}, x * nx + V3{0, ny, 0}, side}; };
  if (leg > 0) put(a, -leg, 1, 0);
  for (int i = 0; i <= seg; i++) {
    float t = top * i / seg;
    if (i == seg) put(0, h, 0, 1 / fmaxf(sinf(top), .3f));
    else put(-d + R * cosf(t), R * sinf(t), cosf(t), sinf(t));
  }
  for (int i = seg - 1; i >= 0; i--) {
    float t = top * i / seg;
    put(d - R * cosf(t), R * sinf(t), -cosf(t), sinf(t));
  }
  if (leg > 0) put(-a, -leg, -1, 0);
  return n;
}
/** 아치 하나: 두께가 있는 돌테와 안쪽의 가는 금선 */
inline void arch(Builder& b, V3 o, V3 x, V3 side, float a, float h, float leg, float w, float t, float mat, bool gold) {
  static Frame f[64];
  int n = archPath(f, o, x, side, a, h, leg, a > 6 ? 14 : 8);
  V2 sec[] = {{0, -t}, {0, -t * .42f}, {w * .22f, -t * .25f}, {w * .22f, t * .25f}, {0, t * .42f}, {0, t}, {w * .30f, t * 1.18f}, {w * .62f, t * 1.18f}, {w, t}, {w, -t}, {w * .62f, -t * 1.18f}, {w * .30f, -t * 1.18f}, {0, -t}};
  float g = gold ? (float)H_GOLD : mat;
  float m[] = {mat, mat, H_DARK, mat, mat, mat, g, mat, mat, mat, g, mat};
  sweep(b, f, n, sec, m, 13);
}

/** 묶음 기둥: 바닥에서 아치가 시작되는 높이까지. 각진 몸통 둘레에 가는 기둥 여덟 */
inline void buildColumn(Builder& b) {
  V2 foot[] = {{1.98f, 0}, {1.98f, 1.15f}, {1.86f, 1.26f}, {1.70f, 1.30f}};
  float fm[] = {H_COL, H_GOLD, H_COL};
  prism(b, foot, fm, 4, 4, PI / 4);
  V2 base[] = {{1.42f, 1.30f}, {1.50f, 1.38f}, {1.50f, 1.50f}, {1.36f, 1.60f}, {1.30f, 1.72f}, {1.38f, 1.84f}, {1.34f, 1.98f}, {1.12f, 2.16f}, {1.00f, 2.30f}};
  float bm[] = {H_COL, H_GOLD, H_GOLD, H_COL, H_COL, H_GOLD, H_GOLD, H_COL};
  prism(b, base, bm, 9, 8, PI / 8);
  V2 body[] = {{.94f, 2.30f}, {.90f, 6.f}, {.88f, SPRING - 1.7f}};
  float sm[] = {H_COL, H_COL};
  prism(b, body, sm, 3, 8, PI / 8);
  for (int i = 0; i < 8; i++) { // 가는 기둥
    float a = i * PI / 4;
    int s = b.m.nv;
    V2 q[8];
    float m[7];
    for (int j = 0; j < 8; j++) q[j] = {.165f, mixf(2.30f, SPRING - 1.6f, j / 7.f)}, m[j < 7 ? j : 6] = H_COL;
    b.lathe(q, m, 8, 7);
    for (int k = s; k < b.m.nv; k++) b.m.v[k].p.x += sinf(a) * .97f, b.m.v[k].p.z += cosf(a) * .97f;
  }
  V2 ring[] = {{1.10f, 6.9f}, {1.24f, 7.0f}, {1.24f, 7.12f}, {1.10f, 7.22f}};
  float rm[] = {H_GOLD, H_GOLD, H_GOLD};
  b.lathe(ring, rm, 4, 16);
  V2 cap[] = {{1.08f, SPRING - 1.75f}, {1.22f, SPRING - 1.66f}, {1.22f, SPRING - 1.54f}, {1.08f, SPRING - 1.46f}, {1.20f, SPRING - .95f}, {1.62f, SPRING - .42f}, {1.74f, SPRING - .36f}, {1.74f, SPRING - .20f}, {1.56f, SPRING - .12f}, {1.56f, SPRING}, {0, SPRING}};
  float cm[] = {H_GOLD, H_GOLD, H_GOLD, H_COL, H_COL, H_GOLD, H_GOLD, H_GOLD, H_COL, H_COL};
  prism(b, cap, cm, 11, 8, PI / 8);
}
/** 등불 집: 여덟 면의 유리와 금 기둥 */
inline void lampHouse(Builder& b) {
  V2 glass[] = {{.98f, 6.26f}, {.98f, 8.10f}};
  float gm[] = {H_LAMP};
  prism(b, glass, gm, 2, 8, PI / 8);
  for (int i = 0; i < 8; i++) {
    float a = PI / 8 + i * PI / 4;
    int s = b.m.nv;
    V2 q[] = {{.13f, 6.24f}, {.10f, 6.40f}, {.075f, 6.50f}, {.075f, 7.86f}, {.11f, 7.96f}, {.13f, 8.10f}};
    float m[] = {H_GOLD, H_GOLD, H_GOLD, H_GOLD, H_GOLD};
    b.lathe(q, m, 6, 6);
    for (int k = s; k < b.m.nv; k++) b.m.v[k].p.x += sinf(a) * 1.08f, b.m.v[k].p.z += cosf(a) * 1.08f;
  }
}
/** 바닥에 놓는 등불. 높이는 큰 등불과 같은 좌표(유리 6.26~8.10)이고 놓을 때 줄이고 내린다 */
constexpr float FLAMP_LOW = 5.30f, FLAMP_K = .62f;
inline void buildFloorLamp(Builder& b) {
  V2 foot[] = {{1.50f, 5.30f}, {1.50f, 5.50f}, {1.36f, 5.60f}, {1.36f, 5.82f}, {1.20f, 5.92f}, {1.20f, 6.08f}, {1.30f, 6.14f}, {1.30f, 6.26f}, {0, 6.26f}};
  float fm[] = {H_DARK, H_GOLD, H_DARK, H_GOLD, H_DARK, H_GOLD, H_GOLD, H_DARK};
  prism(b, foot, fm, 9, 8, PI / 8);
  lampHouse(b);
  V2 top[] = {{1.18f, 8.08f}, {1.42f, 8.18f}, {1.54f, 8.32f}, {1.54f, 8.46f}, {1.28f, 8.58f}, {.90f, 8.92f}, {.52f, 9.24f}, {.40f, 9.34f}, {.40f, 9.44f}, {.20f, 9.54f}, {.30f, 9.70f}, {.22f, 9.86f}, {0, 10.15f}};
  float tm[] = {H_DARK, H_GOLD, H_GOLD, H_GOLD, H_DARK, H_DARK, H_GOLD, H_GOLD, H_GOLD, H_GOLD, H_GOLD, H_GOLD};
  prism(b, top, tm, 13, 8, PI / 8);
}
/** 등불 기둥: 세로 홈이 팬 어두운 기둥 위의 등불 집. 꼭대기에 두건 쓴 석상이 선다 */
constexpr float LAMP_Y = 7.15f, LAMP_TOP = 9.55f; // 등불 가운데 높이, 석상 발밑 (바닥에서)
inline void buildLantern(Builder& b) {
  V2 foot[] = {{1.90f, 0}, {1.90f, .42f}, {1.72f, .52f}, {1.72f, .92f}, {1.52f, 1.04f}, {1.52f, 1.16f}, {1.40f, 1.24f}, {1.40f, 1.50f}, {1.26f, 1.60f}, {1.02f, 1.78f}};
  float fm[] = {H_DARK, H_GOLD, H_DARK, H_GOLD, H_GOLD, H_DARK, H_DARK, H_GOLD, H_GOLD};
  prism(b, foot, fm, 10, 8, PI / 8);
  { // 홈 팬 몸통
    b.part();
    int is = b.m.ni, s = b.m.nv;
    const int nu = 97;
    for (int j = 0; j < 4; j++)
      for (int i = 0; i < nu; i++) {
        float a = 2 * PI * i / (nu - 1), r = .92f + .085f * fabsf(cosf(a * 8));
        b.vtx({sinf(a) * r, mixf(1.78f, 5.15f, j / 3.f), cosf(a) * r}, a * r, mixf(1.78f, 5.15f, j / 3.f), H_DARK, 9, .35f + .65f * fabsf(cosf(a * 8)));
      }
    b.grid(s, nu, 4);
    b.smoothNormals(is, nu);
  }
  V2 mid[] = {{1.04f, 5.10f}, {1.18f, 5.20f}, {1.18f, 5.32f}, {1.04f, 5.42f}, {1.16f, 5.70f}, {1.52f, 5.98f}, {1.64f, 6.02f}, {1.64f, 6.16f}, {1.30f, 6.26f}, {0, 6.26f}};
  float mm[] = {H_GOLD, H_GOLD, H_GOLD, H_DARK, H_DARK, H_GOLD, H_GOLD, H_DARK, H_DARK};
  prism(b, mid, mm, 10, 8, PI / 8);
  lampHouse(b);
  V2 top[] = {{1.20f, 8.08f}, {1.52f, 8.18f}, {1.66f, 8.34f}, {1.66f, 8.50f}, {1.46f, 8.60f}, {1.30f, 8.84f}, {1.22f, 9.14f}, {1.40f, 9.28f}, {1.40f, 9.42f}, {1.26f, LAMP_TOP}, {0, LAMP_TOP}};
  float tm[] = {H_DARK, H_GOLD, H_GOLD, H_GOLD, H_DARK, H_DARK, H_GOLD, H_GOLD, H_DARK, H_DARK};
  prism(b, top, tm, 11, 8, PI / 8);
  // 깃발: 앞면(+z)에 걸린 뾰족한 천과 금 장대
  {
    b.part();
    int is = b.m.ni, s = b.m.nv;
    const int nu = 15, nv = 13;
    const float W = .98f, L = 4.1f, Y = 5.05f, Z = 1.30f;
    for (int j = 0; j < nv; j++)
      for (int i = 0; i < nu; i++) {
        float x = (float)i / (nu - 1) * 2 - 1, v = (float)j / (nv - 1), drop = v * (1 + .20f * (1 - fabsf(x)));
        b.vtx({x * W, Y - drop * L * .84f, Z + .045f * sinf(x * 5.2f + v * 1.5f) * v + .05f * v}, x * W, drop * .84f * L, H_BANNER, fminf(W * (1 - fabsf(x)), (1 - v) * L * .84f), 1);
      }
    b.grid(s, nu, nv);
    b.smoothNormals(is);
    s = b.m.nv;
    V2 rod[] = {{0, -1.28f}, {.07f, -1.24f}, {.10f, -1.16f}, {.05f, -1.08f}, {.05f, 1.08f}, {.10f, 1.16f}, {.07f, 1.24f}, {0, 1.28f}};
    float m[] = {H_GOLD, H_GOLD, H_GOLD, H_GOLD, H_GOLD, H_GOLD, H_GOLD};
    b.lathe(rod, m, 8, 8);
    for (int k = s; k < b.m.nv; k++) {
      Vtx& q = b.m.v[k];
      q.p = rotZ(q.p, PI / 2) + V3{0, Y + .04f, Z}, q.n = rotZ(q.n, PI / 2);
    }
    b.star({0, Y + .34f, Z + .02f}, .22f, .42f, .12f, H_GOLD, 0);
  }
}

/** 제단 계단 양쪽 끝의 초: 불꽃이 앉는 자리 */
constexpr int STEP_CANDLES = 10;
inline V3 stepCandle(int i) {
  int k = i % 5, step = k % 3;
  float side = i < 5 ? -1.f : 1.f, h = .42f + .22f * ((k * 3 + 1) % 4);
  return {side * (5.6f + k * .42f), FLOOR + DAIS * (1 + step) / 6 + h, DAIS_Z + (5 - step) - .32f - .12f * (k & 1)};
}
/** 바닥, 벽, 창, 아치, 천장, 제단 */
inline void buildHall(Builder& b) {
  const float F = FLOOR, S = FLOOR + SPRING;
  const V3 X = {1, 0, 0}, Z = {0, 0, 1};
  quadAt(b, {-WALL_X, F, FRONT_Z}, {2 * WALL_X, 0, 0}, {0, 0, BACK_Z - FRONT_Z}, {-WALL_X, FRONT_Z}, {WALL_X, BACK_Z}, H_FLOOR);
  for (int sx = -1; sx <= 1; sx += 2) {
    float x = sx * WALL_X;
    quadAt(b, {x, F, FRONT_Z}, {0, 0, BACK_Z - FRONT_Z}, {0, SPRING + 7, 0}, {FRONT_Z, 0}, {BACK_Z, SPRING + 7}, H_WALL);
    // 옆벽의 창: 기둥 사이마다 하나
    for (int k = 0; k < COLS - 1; k++) {
      float z = BACK_Z + 8.f + k * COL_GAP;
      quadAt(b, {x - sx * .10f, F + 2.4f, z + 2.2f * sx}, {0, 0, -4.4f * sx}, {0, 9.6f, 0}, {-2.2f, 0}, {2.2f, 9.6f}, H_WINDOW, (float)k);
      arch(b, {x - sx * .22f, F + 8.6f, z}, Z, X, 1.72f, 2.75f, 6.2f, .42f, .20f, H_RIB, true);
    }
  }
  // 기둥 줄: 세로로 이어지는 아치와 그 위의 벽, 회랑을 가로지르는 아치
  for (int sx = -1; sx <= 1; sx += 2)
    for (int k = 0; k < COLS; k++) {
      float z = BACK_Z + 4.f + k * COL_GAP, x = sx * COL_X;
      if (k < COLS - 1) {
        arch(b, {x, S, z + COL_GAP * .5f}, Z, X, COL_GAP * .5f - .95f, 4.7f, 0, .60f, .62f, H_RIB, true);
        quadAt(b, {x - sx * .55f, S, z}, {0, 0, COL_GAP}, {0, 9.f, 0}, {-COL_GAP * .5f, 0}, {COL_GAP * .5f, 9.f}, H_ARCADE);
      }
      arch(b, {sx * (COL_X + WALL_X) * .5f, S, z}, X, Z, (WALL_X - COL_X) * .5f - .6f, 4.4f, 0, .5f, .42f, H_RIB, false);
    }
  for (int k = 0; k < COLS; k++) arch(b, {0, S, BACK_Z + 4.f + k * COL_GAP}, X, Z, COL_X - 1.0f, 17.4f, 0, .95f, .58f, H_RIB, true);
  { // 천장: 뾰족한 둥근 천장
    b.part();
    int is = b.m.ni, s = b.m.nv;
    static Frame f[64];
    int n = archPath(f, {0, S, 0}, X, Z, COL_X - .1f, 18.7f, 0, 14);
    const int nz = 9;
    for (int j = 0; j < nz; j++)
      for (int i = 0; i < n; i++) b.vtx({f[i].p.x, f[i].p.y, mixf(BACK_Z, FRONT_Z, (float)j / (nz - 1))}, f[i].p.x, mixf(BACK_Z, FRONT_Z, (float)j / (nz - 1)), H_WALL, 9, .55f);
    b.grid(s, n, nz);
    b.smoothNormals(is);
    for (int sx = -1; sx <= 1; sx += 2) quadAt(b, {sx * COL_X, S + 5.4f, FRONT_Z}, {0, 0, BACK_Z - FRONT_Z}, {sx * (WALL_X - COL_X), 0, 0}, {FRONT_Z, 0}, {BACK_Z, 8}, H_WALL);
  }
  // 뒷벽과 제단
  quadAt(b, {-WALL_X, F, BACK_Z}, {2 * WALL_X, 0, 0}, {0, 33, 0}, {-WALL_X, 0}, {WALL_X, 33}, H_WALL);
  for (int sx = -1; sx <= 1; sx += 2) { // 제단 양옆의 창
    quadAt(b, {sx * 11.f - 2.2f, F + 4.6f, BACK_Z + .12f}, {4.4f, 0, 0}, {0, 9.6f, 0}, {-2.2f, 0}, {2.2f, 9.6f}, H_WINDOW, 8);
    arch(b, {sx * 11.f, F + 10.8f, BACK_Z + .22f}, X, Z, 1.72f, 2.75f, 6.2f, .42f, .20f, H_RIB, true);
  }
  const int STEPS = 6;
  for (int i = 0; i < STEPS; i++) {
    float h = DAIS * (i + 1) / STEPS, z = DAIS_Z + (STEPS - 1 - i) * 1.0f, w = 5.9f + (STEPS - 1 - i) * .5f;
    boxAt(b, {-w, i ? F + DAIS * i / STEPS - .02f : F, BACK_Z}, {w, F + h, z}, H_STEP);
  }
  const float P = F + DAIS;
  for (int i = 0; i < STEP_CANDLES; i++) { // 계단 양쪽의 초
    V3 q = stepCandle(i);
    float h = q.y - (F + DAIS * (1 + (i % 5) % 3) / STEPS), r = .11f + .02f * (i % 3);
    int s = b.m.nv;
    V2 w[] = {{r * 1.5f, 0}, {r * 1.2f, h * .12f}, {r, h * .3f}, {r, h * .92f}, {r * .8f, h}, {0, h * .96f}};
    float m[] = {H_WAX, H_WAX, H_WAX, H_WAX, H_WAX};
    b.lathe(w, m, 6, 10);
    for (int k = s; k < b.m.nv; k++) b.m.v[k].edge = b.m.v[k].p.y / h, b.m.v[k].p = b.m.v[k].p + V3{q.x, q.y - h, q.z};
  }
  arch(b, {0, P + 5.4f, BACK_Z + 1.5f}, X, Z, 4.9f, 7.0f, 5.4f, .95f, .85f, H_RIB, true);
  arch(b, {0, P + 5.0f, BACK_Z + .95f}, X, Z, 3.6f, 5.4f, 5.0f, .70f, .55f, H_RIB, true);
  arch(b, {0, P + 4.6f, BACK_Z + .45f}, X, Z, 2.5f, 4.0f, 4.6f, .55f, .35f, H_RIB, true);
  quadAt(b, {-3.2f, P, BACK_Z + .14f}, {6.4f, 0, 0}, {0, 9.6f, 0}, {-3.2f, 0}, {3.2f, 9.6f}, H_PORTAL);
  for (int k = 0; k < 2; k++) b.star({0, F + 13.7f, BACK_Z + 2.4f}, .95f, 2.1f, k ? -.30f : .30f, H_LIGHT, 0);
  // 앞벽: 들어온 문 위의 장미창
  quadAt(b, {WALL_X, F, FRONT_Z}, {-2 * WALL_X, 0, 0}, {0, 33, 0}, {WALL_X, 0}, {-WALL_X, 33}, H_WALL);
  quadAt(b, {5.2f, F + 8.8f, FRONT_Z - .12f}, {-10.4f, 0, 0}, {0, 10.4f, 0}, {5.2f, -5.2f}, {-5.2f, 5.2f}, H_ROSE);
  arch(b, {0, F + 4.6f, FRONT_Z - .3f}, X, Z, 2.6f, 3.4f, 4.6f, .7f, .3f, H_RIB, true);
}

// ---------------------------------------------------------------- 테이블
/** 촛불 자리 (x, 불꽃 높이, z). 앞의 둘은 큰 촛대, 나머지는 낮은 초. 끝의 셋은 왼쪽 뒤 모서리 */
constexpr int CANDLES = 11;
static const V3 CANDLE[CANDLES] = {{-5.98f, TAB_Y + 2.42f, -5.62f}, {5.98f, TAB_Y + 2.42f, -5.62f}, {-6.32f, TAB_Y + 2.08f, -5.50f}, {-5.64f, TAB_Y + 2.08f, -5.74f}, {6.32f, TAB_Y + 2.08f, -5.50f}, {5.64f, TAB_Y + 2.08f, -5.74f}, {-4.72f, TAB_Y + .86f, -5.60f}, {4.60f, TAB_Y + .70f, -5.62f}, {-10.98f, TAB_Y + .94f, -5.44f}, {-10.52f, TAB_Y + .62f, -5.62f}, {-11.26f, TAB_Y + .46f, -5.02f}};

inline void shift(Builder& b, int from, V3 at, float yaw = 0) {
  for (int k = from; k < b.m.nv; k++) b.m.v[k].p = rotY(b.m.v[k].p, yaw) + at, b.m.v[k].n = rotY(b.m.v[k].n, yaw);
}
inline void candle(Builder& b, V3 at, float r, float h, float seed) { // at = 초의 밑, 녹아내린 옆모습
  int s = b.m.nv;
  V2 p[] = {{r * 1.16f, 0}, {r * 1.08f, h * .10f}, {r, h * .30f}, {r * .97f, h * .90f}, {r * .99f, h * .97f}, {r * .86f, h}, {r * .52f, h * .985f}, {0, h * .975f}};
  float m[] = {T_WAX, T_WAX, T_WAX, T_WAX, T_WAX, T_WAX, T_WAX};
  b.lathe(p, m, 8, 14);
  for (int k = s; k < b.m.nv; k++) b.m.v[k].edge = b.m.v[k].p.y / h, b.m.v[k].u += seed;
  shift(b, s, at);
}
inline void bookAt(Builder& b, V3 at, V3 size, float yaw, float seed) {
  int s = b.m.nv;
  V3 h = {size.x * .5f, 0, size.z * .5f};
  float t = size.y, c = t * .17f;
  boxAt(b, {-h.x, 0, -h.z}, {h.x, c, h.z}, T_LEATHER), boxAt(b, {-h.x, t - c, -h.z}, {h.x, t, h.z}, T_LEATHER);
  boxAt(b, {-h.x, c, -h.z}, {-h.x + .05f, t - c, h.z}, T_LEATHER);
  boxAt(b, {-h.x + .05f, c, -h.z + .05f}, {h.x - .05f, t - c, h.z - .05f}, T_PAPER);
  for (int i = 0; i < 4; i++) { // 금 모서리
    float x = i & 1 ? h.x : -h.x, z = i & 2 ? h.z : -h.z, w = .11f;
    boxAt(b, {fminf(x, x - (i & 1 ? w : -w)) - .006f, t - c - .004f, fminf(z, z - (i & 2 ? w : -w)) - .006f}, {fmaxf(x, x - (i & 1 ? w : -w)) + .006f, t + .010f, fmaxf(z, z - (i & 2 ? w : -w)) + .006f}, T_GOLD);
  }
  for (int k = s; k < b.m.nv; k++) b.m.v[k].edge = seed;
  shift(b, s, at, yaw);
}

/** 판을 받치는 큰 탁자와 그 위의 촛대, 책, 잔, 금화 */
inline void buildTable(Builder& b) {
  const float X = (TAB_R - TAB_L) * .5f, xc = (TAB_R + TAB_L) * .5f, Y = TAB_Y, C = .62f, zc = (TAB_F + TAB_B) * .5f, hz = (TAB_F - TAB_B) * .5f;
  // 상판: 모서리를 깎은 팔각. ring = 바깥으로 나간 폭과 높이
  auto pt = [&](int i, float out) -> V2 {
    float x = X + out, z = hz + out, c = C + out * .586f;
    const V2 p[8] = {{x - c, z}, {x, z - c}, {x, -z + c}, {x - c, -z}, {-x + c, -z}, {-x, -z + c}, {-x, z - c}, {-x + c, z}};
    return {p[i & 7].x + xc, p[i & 7].y + zc};
  };
  {
    b.part();
    int c = b.vtx({xc, Y, zc}, 0, 0, T_WOOD, 0, 1, {0, 1, 0}), s = b.m.nv;
    for (int i = 0; i < 8; i++) b.vtx({pt(i, 0).x, Y, pt(i, 0).y}, 0, 0, T_WOOD, 0, 1, {0, 1, 0});
    for (int i = 0; i < 8; i++) b.tri(c, s + i, s + (i + 1) % 8);
  }
  struct { float out, y, mat; } ring[] = {{0, 0, T_WOOD}, {.035f, -.012f, T_GOLD}, {.05f, -.05f, T_GOLD}, {.035f, -.09f, T_WOOD}, {.035f, -.30f, T_WOOD}, {.0f, -.34f, T_GOLD}, {-.02f, -.38f, T_GOLD}, {-.05f, -.42f, T_WOOD}, {-.20f, -.56f, T_WOOD}, {-.34f, -.62f, T_APRON}, {-.34f, -1.72f, T_WOOD}, {-.26f, -1.80f, T_GOLD}, {-.26f, -1.90f, T_WOOD}, {-.40f, -2.00f, T_WOOD}};
  const int R = 14;
  for (int i = 0; i < 8; i++)
    for (int k = 0; k < R - 1; k++) {
      V2 a0 = pt(i, ring[k].out), a1 = pt(i + 1, ring[k].out), c0 = pt(i, ring[k + 1].out), c1 = pt(i + 1, ring[k + 1].out);
      V3 q[4] = {{a0.x, Y + ring[k].y, a0.y}, {a1.x, Y + ring[k].y, a1.y}, {c1.x, Y + ring[k + 1].y, c1.y}, {c0.x, Y + ring[k + 1].y, c0.y}};
      V3 n = norm(cross(q[2] - q[0], q[1] - q[3]));
      float L = len(q[1] - q[0]);
      int s = b.vtx(q[0], -L * .5f, ring[k].y, ring[k].mat, L * .5f, 1, n);
      b.vtx(q[1], L * .5f, ring[k].y, ring[k].mat, L * .5f, 1, n), b.vtx(q[2], L * .5f, ring[k + 1].y, ring[k].mat, L * .5f, 1, n), b.vtx(q[3], -L * .5f, ring[k + 1].y, ring[k].mat, L * .5f, 1, n);
      b.quad(s, s + 1, s + 2, s + 3);
    }
  // 다리 여섯과 가운데 받침 둘
  const float G = FLOOR - Y; // 바닥까지 (음수)
  V2 leg[] = {{.46f, -1.95f}, {.56f, -2.10f}, {.50f, -2.22f}, {.36f, -2.34f}, {.44f, -2.62f}, {.54f, -2.86f}, {.40f, -3.12f}, {.30f, G + .62f}, {.40f, G + .50f}, {.56f, G + .36f}, {.62f, G + .16f}, {.62f, G}};
  float lm[] = {T_WOOD, T_GOLD, T_WOOD, T_WOOD, T_WOOD, T_WOOD, T_WOOD, T_GOLD, T_WOOD, T_WOOD, T_WOOD};
  for (int i = 0; i < 6; i++) {
    int s = b.m.nv;
    b.lathe(leg, lm, 12, 20);
    shift(b, s, {xc + (i % 3 - 1) * (X - 1.05f), Y, i > 2 ? TAB_F - 1.05f : TAB_B + 1.05f});
  }
  V2 mid[] = {{1.5f, -1.9f}, {1.1f, -2.3f}, {.9f, -3.0f}, {1.3f, G + .5f}, {1.9f, G + .2f}, {1.9f, G}};
  float mm[] = {T_WOOD, T_WOOD, T_WOOD, T_GOLD, T_WOOD};
  for (int i = -1; i <= 1; i += 2) {
    int s = b.m.nv;
    prism(b, mid, mm, 6, 8, PI / 8);
    shift(b, s, {xc + i * 4.4f, Y, 0});
  }
  for (int k = 0; k < b.m.nv; k++)
    if (b.m.v[k].mat == (float)T_WOOD && b.m.v[k].p.y < Y - 1.9f) b.m.v[k].ao = .7f;
  // 판 밑에 깐 우단: 금실 테두리, 앞뒤로 살짝 늘어진다
  {
    b.part();
    int s = b.m.nv;
    const float cx = 5.94f, cb = -5.24f, cf = 5.16f;
    const int nu = 33, nv = 29;
    for (int j = 0; j < nv; j++)
      for (int i = 0; i < nu; i++) {
        float u = (float)i / (nu - 1) * 2 - 1, v = (float)j / (nv - 1), x = u * cx, z = mixf(cb, cf, v);
        float e = fminf(cx - fabsf(x), fminf(z - cb, cf - z)), w = clampf(1 - e / .55f, 0, 1);
        b.vtx({x, Y + .012f + .010f * w * (sinf(x * 5.1f + z * 1.7f) * sinf(z * 4.3f) + 1), z}, x, z, T_CLOTH, e, 1, norm({-.05f * w * cosf(x * 5.1f), 1, -.05f * w * cosf(z * 4.3f)}));
      }
    b.grid(s, nu, nv, true);
  }
  // 양쪽 뒤 모서리: 세 갈래 촛대
  for (int sx = -1; sx <= 1; sx += 2) {
    V3 at = {sx * 5.98f, Y, -5.62f};
    int s = b.m.nv;
    V2 p[] = {{.36f, 0}, {.38f, .04f}, {.34f, .09f}, {.20f, .13f}, {.10f, .22f}, {.075f, .34f}, {.12f, .44f}, {.13f, .52f}, {.07f, .62f}, {.055f, .92f}, {.10f, 1.02f}, {.11f, 1.10f}, {.06f, 1.20f}, {.055f, 1.44f}, {.16f, 1.52f}, {.18f, 1.58f}, {.10f, 1.60f}, {0, 1.60f}};
    float m[17];
    for (float& q : m) q = T_GOLD;
    b.lathe(p, m, 18, 22);
    shift(b, s, at);
    for (int k = -1; k <= 1; k += 2) { // 옆으로 휘어 오른 팔
      static Frame f[12];
      V3 side = norm({k * .34f, 0, -k * sx * -.12f});
      for (int i = 0; i < 11; i++) {
        float t = i / 10.f, a = PI * t;
        V3 q = side * (.36f * .5f * (1 - cosf(a)) ) + V3{0, 1.06f - .20f * sinf(a) + .12f * t * t, 0};
        f[i] = {at + q, {0, 1, 0}, cross(side, {0, 1, 0})};
      }
      V2 sec[] = {{.035f, 0}, {.025f, .025f}, {0, .035f}, {-.025f, .025f}, {-.035f, 0}, {-.025f, -.025f}, {0, -.035f}, {.025f, -.025f}, {.035f, 0}};
      float sm[] = {T_GOLD, T_GOLD, T_GOLD, T_GOLD, T_GOLD, T_GOLD, T_GOLD, T_GOLD};
      sweep(b, f, 11, sec, sm, 9);
      s = b.m.nv;
      V2 cup[] = {{.03f, 0}, {.05f, .05f}, {.14f, .11f}, {.155f, .16f}, {.10f, .18f}, {0, .18f}};
      b.lathe(cup, sm, 6, 16);
      V3 tip = at + side * .36f + V3{0, 1.18f, 0};
      shift(b, s, tip);
      candle(b, tip + V3{0, .17f, 0}, .072f, .60f, k * .3f);
    }
    candle(b, at + V3{0, 1.59f, 0}, .082f, .70f, sx * .2f);
  }
  // 왼쪽 뒤: 책 두 권과 그 위의 초
  bookAt(b, {-4.72f, Y, -5.60f}, {.86f, .19f, .66f}, .16f, .15f);
  bookAt(b, {-4.70f, Y + .19f, -5.60f}, {.72f, .15f, .56f}, -.24f, .62f);
  candle(b, {-4.72f, Y + .34f, -5.60f}, .105f, .40f, .7f);
  // 왼쪽 뒤 모서리: 굵기가 다른 초 셋
  candle(b, {-10.98f, Y, -5.44f}, .19f, .82f, .3f);
  candle(b, {-10.52f, Y, -5.62f}, .145f, .50f, .8f);
  candle(b, {-11.26f, Y, -5.02f}, .16f, .34f, .1f);
  // 오른쪽 뒤: 굵은 초와 은잔
  candle(b, {4.60f, Y, -5.62f}, .15f, .58f, .4f);
  candle(b, {4.98f, Y, -5.50f}, .12f, .30f, .9f);
  {
    int s = b.m.nv;
    V2 p[] = {{.17f, 0}, {.18f, .025f}, {.10f, .06f}, {.035f, .12f}, {.055f, .19f}, {.035f, .26f}, {.10f, .33f}, {.165f, .44f}, {.175f, .58f}, {.165f, .60f}, {.150f, .58f}, {.13f, .45f}, {0, .40f}};
    float m[] = {T_SILVER, T_GOLD, T_SILVER, T_SILVER, T_GOLD, T_SILVER, T_SILVER, T_SILVER, T_GOLD, T_GOLD, T_SILVER, T_GEM};
    b.lathe(p, m, 13, 24);
    shift(b, s, {3.86f, Y, -5.56f});
  }
  rngState = 90417;
  for (int i = 0; i < 22; i++) { // 흩어진 금화
    bool pile = i < 13;
    float cx = pile ? 6.14f + rnd(-.13f, .13f) : (i & 1 ? 6.18f : -11.42f) + rnd(-.12f, .12f), cz = pile ? -4.42f + rnd(-.24f, .24f) : rnd(-3.6f, 3.9f);
    int s = b.m.nv;
    V2 p[] = {{.100f, 0}, {.106f, .008f}, {.106f, .020f}, {.100f, .028f}, {.082f, .028f}, {.078f, .022f}, {0, .022f}};
    float m[] = {T_GOLD, T_GOLD, T_GOLD, T_GOLD, T_GOLD, T_GOLD};
    b.lathe(p, m, 7, 16);
    shift(b, s, {cx, Y + (pile ? (i % 4) * .028f : 0), cz}, rnd(0, 6));
  }
}
