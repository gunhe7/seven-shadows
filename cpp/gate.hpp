// 홈 화면의 공간: 차원문이 열린 회랑 (모두 코드로 생성). 셰이더는 gate_shaders.hpp, 그리는 곳은 gate.cpp
// 좌표: 바닥 y = 0, 보는 사람은 z = 0 에서 -z 를 본다. 차원문은 z = GATE_Z.
#pragma once
#include "hall.hpp"

/** 재질 (GATE_FS 와 같은 값) */
enum GateMat {
  G_STONE = 0, G_MARBLE = 1, G_GOLD = 2, G_FLOOR = 3, G_GLASS = 4, G_CLOTH = 5, G_BANNER = 6, G_ROBE = 7, G_VOID = 8, G_GEM = 9, G_BLADE = 10,
  G_SKY = 11, G_EMBLEM = 12, G_VAULT = 13, G_HAND = 14, G_COAL = 15, G_PLINTH = 16, G_WALL = 17, G_RIM = 18, G_KERB = 19
};
constexpr float GATE_Z = -55.f, GATE_Y = 10.6f, GATE_R = 11.4f;                     // 차원문 가운데와 반지름 (아래쪽은 바닥에 살짝 잠긴다)
constexpr float ARCH_Y = 8.6f, ARCH_R = 13.4f;                                      // 회랑을 가로지르는 둥근 아치의 가운데 높이와 안쪽 반지름
constexpr float PIL_X = 13.9f, CAP_Y = 13.2f;                                       // 기둥 줄과 기둥머리 높이
constexpr int PILS = 4;                                                             // 한 줄의 기둥 수
inline float pilZ(int k) { return -17.f - 8.4f * k; }
constexpr float DAIS_Y = 1.8f, STAT_X = 11.5f, STAT_Z = -14.4f, STAT_Y = DAIS_Y + .62f; // 석상이 선 단과 자리
struct Brazier { float x, z, k; };
constexpr int BRAZIERS = 6;
static const Brazier BRAZ[BRAZIERS] = {{-13.1f, -23.6f, 1}, {13.1f, -23.6f, 1}, {-13.1f, -40.f, 1}, {13.1f, -40.f, 1}, {-10.3f, -52.6f, .56f}, {10.3f, -52.6f, .56f}};
constexpr float BRAZ_H = 4.75f; // 화로 입구 높이

/** 원호를 따라가는 길: a0, a1 = 꼭대기에서 잰 각 */
inline int ringPath(Frame* f, float cy, float R, float z, float a0, float a1, int seg) {
  for (int i = 0; i <= seg; i++) {
    float a = mixf(a0, a1, (float)i / seg);
    V3 o = {sinf(a), cosf(a), 0};
    f[i] = {V3{0, cy, z} + o * R, o, {0, 0, 1}};
  }
  return seg + 1;
}
/** z 를 따라 뻗은 곧은 막대. 단면은 o / 옆 방향 */
inline void beamZ(Builder& b, V3 p, V3 o, float z0, float z1, const V2* sec, const float* m, int n) {
  V3 side = norm(cross(o, {0, 0, 1}));
  Frame f[2] = {{{p.x, p.y, z0}, o, side}, {{p.x, p.y, z1}, o, side}};
  sweep(b, f, 2, sec, m, n);
}
inline void flatBox(Builder& b, V3 lo, V3 hi, float mat) { // boxAt 과 같지만 나누지 않는다 (빛은 화소마다 셈하므로)
  V3 d = hi - lo;
  const float C = 1e6f;
  quadAt(b, {lo.x, lo.y, hi.z}, {d.x, 0, 0}, {0, d.y, 0}, {lo.x, lo.y}, {hi.x, hi.y}, mat, 9, C);
  quadAt(b, {hi.x, lo.y, lo.z}, {-d.x, 0, 0}, {0, d.y, 0}, {hi.x, lo.y}, {lo.x, hi.y}, mat, 9, C);
  quadAt(b, {hi.x, lo.y, hi.z}, {0, 0, -d.z}, {0, d.y, 0}, {hi.z, lo.y}, {lo.z, hi.y}, mat, 9, C);
  quadAt(b, {lo.x, lo.y, lo.z}, {0, 0, d.z}, {0, d.y, 0}, {lo.z, lo.y}, {hi.z, hi.y}, mat, 9, C);
  quadAt(b, {lo.x, hi.y, hi.z}, {d.x, 0, 0}, {0, 0, -d.z}, {lo.x, hi.z}, {hi.x, lo.z}, mat, 9, C);
}
/** 회랑을 가로지르는 아치: 앞면은 안쪽의 넓은 금띠와 바깥의 돌띠 */
inline void crossArch(Builder& b, float z, float cy, float R, float half, bool grand) {
  static Frame f[80];
  int n = ringPath(f, cy, R, z, -half, half, 60);
  const float t = .62f, g = grand ? .62f : .46f;
  V2 sec[] = {{.10f, -t}, {0, -t * .7f}, {0, t * .55f}, {.05f, t}, {.12f, t + .10f}, {g - .06f, t + .10f}, {g, t}, {g + .05f, t - .08f}, {g + .52f, t - .08f}, {g + .56f, t + .02f}, {g + .70f, t + .02f}, {g + .74f, t - .10f}, {g + 1.3f, t - .10f}, {g + 1.3f, -t}, {.10f, -t}};
  float m[] = {G_MARBLE, G_MARBLE, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_MARBLE, G_GOLD, G_GOLD, G_GOLD, G_MARBLE, G_MARBLE, G_MARBLE};
  sweep(b, f, n, sec, m, 15);
  b.octa({0, cy + R + .16f, z + t + .20f}, {.50f, .95f, .30f}, G_GOLD), b.octa({0, cy + R + .16f, z + t + .34f}, {.24f, .50f, .28f}, G_GEM); // 머릿돌의 보석
}

inline void buildNave(Builder& b) {
  const float C = 1e6f;
  quadAt(b, {-26, 0, 9}, {52, 0, 0}, {0, 0, GATE_Z - 9.4f}, {-26, 9}, {26, GATE_Z - .4f}, G_FLOOR, 9, C);
  static Frame f[96];
  for (int s = -1; s <= 1; s += 2) {
    const float x0 = s < 0 ? -26.f : 0, x1 = s < 0 ? 0 : 26.f;
    auto box = [&](float in, float out, float y0, float y1, float zf, float zb, float mat) { flatBox(b, {s < 0 ? -out : in, y0, zb}, {s < 0 ? -in : out, y1, zf}, mat); };
    (void)x0, (void)x1;
    // 석상이 선 단, 그 뒤로 낮은 단: 윗모서리에 금띠
    box(9.75f, 26, 0, DAIS_Y - .22f, 9, -18.2f, G_PLINTH), box(9.55f, 26, DAIS_Y - .22f, DAIS_Y, 9, -18.4f, G_GOLD), box(9.66f, 26, .0f, .34f, 9, -18.3f, G_PLINTH);
    box(9.95f, 26, DAIS_Y - .02f, DAIS_Y + .012f, 9, -18.0f, G_PLINTH);
    box(15.6f, 26, 0, 1.45f, -18.3f, GATE_Z, G_PLINTH), box(15.45f, 26, 1.45f, 1.62f, -18.3f, GATE_Z, G_GOLD), box(15.7f, 26, 1.60f, 1.64f, -18.3f, GATE_Z, G_PLINTH);
    // 옆 회랑의 벽과 천장, 기둥머리를 잇는 들보
    quadAt(b, {s * 22.5f, 0, s < 0 ? 9.f : GATE_Z}, {0, 0, s < 0 ? GATE_Z - 9 : 9 - GATE_Z}, {0, 15, 0}, {s < 0 ? 9.f : GATE_Z, 0}, {s < 0 ? GATE_Z : 9.f, 15}, G_WALL, 9, C);
    quadAt(b, {s * 26.f, 14.7f, 9}, {-s * 12.4f, 0, 0}, {0, 0, GATE_Z - 9}, {0, 9}, {1.38f, GATE_Z}, G_VAULT, 9, C);
    box(13.1f, 14.7f, CAP_Y + .15f, CAP_Y + 1.35f, 9, GATE_Z, G_STONE), box(13.0f, 14.6f, CAP_Y + 1.18f, CAP_Y + 1.38f, 9, GATE_Z, G_GOLD);
    // 길 양쪽의 금 턱: 길게 휜 타원
    const int N = 72;
    for (int i = 0; i <= N; i++) {
      float d = mixf(-2.0f, 53.4f, powf((float)i / N, 1.5f)), u = (d - 35) / (d < 35 ? 37.2f : 80.f), x = 8.95f * sqrtf(fmaxf(1 - u * u, .0f));
      f[i] = {{s * x, 0, -d}, {0, 1, 0}, {}};
    }
    for (int i = 0; i <= N; i++) {
      V3 t = norm(f[i < N ? i + 1 : N].p - f[i ? i - 1 : 0].p);
      f[i].b = norm(cross({0, 1, 0}, t));
    }
    V2 sec[] = {{0, -.50f}, {.17f, -.47f}, {.22f, -.42f}, {.22f, -.30f}, {.265f, -.26f}, {.265f, .26f}, {.22f, .30f}, {.22f, .42f}, {.17f, .47f}, {0, .50f}};
    float m[] = {G_KERB, G_KERB, G_KERB, G_KERB, G_KERB, G_KERB, G_KERB, G_KERB, G_KERB};
    sweep(b, f, N + 1, sec, m, 10);
  }
  // 둥근 천장과 그 위를 달리는 들보, 빛이 드는 유리
  const float VR = ARCH_R + 1.15f, side = asinf((PIL_X - .2f) / VR);
  {
    b.part();
    int is = b.m.ni, s = b.m.nv;
    const int nu = 49;
    for (int j = 0; j < 2; j++)
      for (int i = 0; i < nu; i++) {
        float a = mixf(-side, side, (float)i / (nu - 1)), z = j ? GATE_Z : 9.f;
        b.vtx({sinf(a) * VR, ARCH_Y + cosf(a) * VR, z}, a, z, G_VAULT);
      }
    b.grid(s, nu, 2);
    b.smoothNormals(is);
  }
  for (float a : (const float[]){-.86f, -.37f, .37f, .86f}) {
    V3 o = {-sinf(a), -cosf(a), 0};
    V2 sec[] = {{0, -.34f}, {.30f, -.34f}, {.36f, -.28f}, {.36f, -.16f}, {.44f, -.12f}, {.44f, .12f}, {.36f, .16f}, {.36f, .28f}, {.30f, .34f}, {0, .34f}};
    float m[] = {G_STONE, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_STONE};
    beamZ(b, {sinf(a) * VR, ARCH_Y + cosf(a) * VR, 0}, o, 9, GATE_Z, sec, m, 10);
  }
  for (int k = 0; k <= PILS; k++) { // 유리 지붕: 아치와 아치 사이
    float z0 = (k ? pilZ(k - 1) : 6.f) - 1.1f, z1 = (k < PILS ? pilZ(k) : -50.5f) + 1.1f;
    b.part();
    int s = b.m.nv, is = b.m.ni;
    const int nu = 13;
    for (int j = 0; j < 2; j++)
      for (int i = 0; i < nu; i++) {
        float a = mixf(-.335f, .335f, (float)i / (nu - 1)), R = VR - .06f;
        b.vtx({sinf(a) * R, ARCH_Y + cosf(a) * R, j ? z1 : z0}, a * R, j ? z1 : z0, G_GLASS, (float)(j ? 1 : 0), 1);
      }
    b.grid(s, nu, 2);
    b.smoothNormals(is);
  }
  const float half = asinf((PIL_X - .75f) / ARCH_R);
  for (int k = 0; k < PILS; k++) crossArch(b, pilZ(k), ARCH_Y, ARCH_R, half, k == 2);
  // 끝 벽: 차원문이 뚫려 있다. 큰 금 아치와 문틀
  quadAt(b, {-26, -1, GATE_Z}, {52, 0, 0}, {0, 27, 0}, {-26, -1 - GATE_Y}, {26, 26 - GATE_Y}, G_WALL, 1, C);
  crossArch(b, -50.4f, 8.8f, 14.7f, 1.27f, true);
  for (int s = -1; s <= 1; s += 2) {
    flatBox(b, {s < 0 ? -15.6f : 13.5f, 0, -51.4f}, {s < 0 ? -13.5f : 15.6f, 13.4f, -49.6f}, G_MARBLE);
    flatBox(b, {s < 0 ? -15.8f : 13.3f, 12.9f, -51.5f}, {s < 0 ? -13.3f : 15.8f, 13.5f, -49.4f}, G_GOLD);
  }
  int n = ringPath(f, GATE_Y, GATE_R, GATE_Z + .3f, -PI, PI, 94);
  V2 sec[] = {{-.42f, -.4f}, {-.42f, .18f}, {-.34f, .30f}, {-.20f, .30f}, {-.12f, .46f}, {.30f, .56f}, {.42f, .50f}, {.50f, .34f}, {.84f, .34f}, {.92f, .46f}, {1.14f, .46f}, {1.22f, .30f}, {1.22f, -.3f}};
  float m[] = {G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_MARBLE, G_GOLD, G_GOLD, G_GOLD, G_GOLD};
  sweep(b, f, n, sec, m, 13);
  n = ringPath(f, GATE_Y, GATE_R - .82f, GATE_Z + .2f, -PI, PI, 94);
  V2 thin[] = {{-.07f, 0}, {0, .07f}, {.07f, 0}, {0, -.07f}, {-.07f, 0}};
  float tm[] = {G_RIM, G_RIM, G_RIM, G_RIM};
  sweep(b, f, n, thin, tm, 5);
  b.octa({0, GATE_Y + GATE_R + .5f, GATE_Z + 1.f}, {.55f, 1.0f, .32f}, G_GOLD), b.octa({0, GATE_Y + GATE_R + .5f, GATE_Z + 1.16f}, {.26f, .52f, .30f}, G_GEM);
  quadAt(b, {-13, -2.4f, GATE_Z - .6f}, {26, 0, 0}, {0, 26, 0}, {-13, -2.4f - GATE_Y}, {13, 23.6f - GATE_Y}, G_SKY, 9, C);
}

/** 둥근 대리석 기둥: 금 고리를 두른 받침과 기둥머리 */
inline void buildPillar(Builder& b) {
  V2 foot[] = {{2.35f, 0}, {2.35f, 1.10f}, {2.22f, 1.22f}, {2.22f, 1.50f}, {2.05f, 1.62f}};
  float fm[] = {G_PLINTH, G_GOLD, G_GOLD, G_PLINTH};
  prism(b, foot, fm, 5, 4, PI / 4);
  V2 p[] = {{1.62f, 1.62f}, {1.70f, 1.74f}, {1.70f, 1.96f}, {1.60f, 2.10f}, {1.42f, 2.18f}, {1.38f, 2.40f}, {1.46f, 2.56f}, {1.42f, 2.74f}, {1.24f, 2.90f}, {1.18f, 3.3f}, {1.16f, 7.f}, {1.13f, 11.86f},
            {1.20f, 11.92f}, {1.36f, 12.00f}, {1.40f, 12.12f}, {1.34f, 12.24f}, {1.24f, 12.30f}, {1.24f, 12.66f}, {1.34f, 12.74f}, {1.50f, 12.84f}, {1.54f, 12.96f}, {1.50f, 13.08f}, {1.38f, 13.12f}, {1.36f, 13.16f}, {1.36f, CAP_Y}, {0, CAP_Y}};
  float m[] = {G_GOLD, G_GOLD, G_GOLD, G_MARBLE, G_MARBLE, G_GOLD, G_GOLD, G_GOLD, G_MARBLE, G_MARBLE, G_MARBLE, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_MARBLE, G_GOLD, G_GOLD, G_GOLD, G_MARBLE};
  b.lathe(p, m, 26, 40);
}

/** 화로: 네모난 돌기둥 위의 넓은 돌 접시 */
inline void buildBrazier(Builder& b) {
  const float q = 1.41421f;
  V2 p[] = {{1.62f * q, 0}, {1.62f * q, .34f}, {1.54f * q, .44f}, {1.40f * q, .50f}, {1.36f * q, .62f}, {1.18f * q, .84f}, {1.14f * q, 3.10f}, {1.26f * q, 3.20f}, {1.32f * q, 3.28f}, {1.32f * q, 3.46f}, {1.22f * q, 3.56f}, {1.30f * q, 3.72f}, {1.62f * q, 4.14f}, {1.86f * q, 4.32f}, {1.94f * q, 4.40f}, {1.94f * q, 4.68f}, {1.86f * q, BRAZ_H}, {1.52f * q, BRAZ_H}, {1.40f * q, 4.46f}, {0, 4.40f}};
  float m[] = {G_GOLD, G_GOLD, G_PLINTH, G_GOLD, G_PLINTH, G_PLINTH, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_PLINTH, G_PLINTH, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_PLINTH, G_COAL, G_COAL};
  prism(b, p, m, 20, 4, PI / 4);
  for (int s = 0; s < 4; s++) { // 네 면의 별 장식과 가는 금 테
    int k = b.m.nv;
    b.star({0, 2.02f, 1.17f}, .30f, .62f, .10f, G_GOLD, 0);
    for (int e = -1; e <= 1; e += 2) flatBox(b, {e * .92f - .022f, 1.02f, 1.10f}, {e * .92f + .022f, 2.94f, 1.20f}, G_GOLD);
    flatBox(b, {-.92f, 2.90f, 1.10f}, {.92f, 2.945f, 1.19f}, G_GOLD), flatBox(b, {-.92f, 1.0f, 1.10f}, {.92f, 1.045f, 1.215f}, G_GOLD);
    shift(b, k, {0, 0, 0}, s * PI / 2);
  }
}

/** 깃발: 끝이 뾰족한 긴 천과 금 장대. 폭 2, 길이 10 */
constexpr float FLAG_W = 1.f, FLAG_L = 9.2f, FLAG_TIP = 1.5f;
inline void buildBanner(Builder& b) {
  b.part();
  int is = b.m.ni, s = b.m.nv;
  const int nu = 13, nv = 25;
  for (int j = 0; j < nv; j++)
    for (int i = 0; i < nu; i++) {
      float x = (float)i / (nu - 1) * 2 - 1, v = (float)j / (nv - 1), y = v * (FLAG_L - FLAG_TIP + FLAG_TIP * (1 - fabsf(x)));
      b.vtx({x * FLAG_W, -y, .10f * sinf(x * 4.6f + v * 2.f) * (.25f + v)}, x * FLAG_W, y, G_BANNER, fminf(FLAG_W * (1 - fabsf(x)), FLAG_L - FLAG_TIP * fabsf(x) - y), 1);
    }
  b.grid(s, nu, nv);
  b.smoothNormals(is);
  s = b.m.nv;
  V2 rod[] = {{0, -1.38f}, {.09f, -1.34f}, {.13f, -1.24f}, {.06f, -1.12f}, {.06f, 1.12f}, {.13f, 1.24f}, {.09f, 1.34f}, {0, 1.38f}};
  float m[] = {G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD};
  b.lathe(rod, m, 8, 10);
  for (int k = s; k < b.m.nv; k++) b.m.v[k].p = rotZ(b.m.v[k].p, PI / 2) + V3{0, .05f, 0}, b.m.v[k].n = rotZ(b.m.v[k].n, PI / 2);
}

/** 차원문 앞에 떠 있는 별과 고리 (가운데가 원점) */
inline void buildEmblem(Builder& b) {
  for (int k = 0; k < 2; k++) {
    V3 out[8];
    for (int i = 0; i < 8; i++) {
      float a = i * PI / 4, q = i & 1 ? .20f : 1.f;
      out[i] = {sinf(a) * 3.15f * q, cosf(a) * 4.35f * q, 0};
    }
    V3 top = {0, 0, k ? -.7f : .7f};
    for (int i = 0; i < 8; i++) k ? b.facet(top, out[i], out[(i + 1) % 8], G_EMBLEM) : b.facet(top, out[(i + 1) % 8], out[i], G_EMBLEM);
  }
  static Frame f[96];
  for (int k = 0; k < 2; k++) {
    float R = k ? 3.72f : 4.05f, t = k ? .028f : .085f;
    int n = ringPath(f, 0, R, 0, -PI, PI, 80);
    V2 sec[] = {{-t, 0}, {0, t}, {t, 0}, {0, -t}, {-t, 0}};
    float m[] = {G_RIM, G_RIM, G_RIM, G_RIM};
    sweep(b, f, n, sec, m, 5);
  }
}

// ---------------------------------------------------------------- 문지기 석상: 두건 쓴 거인이 검을 짚고 섰다. 키 8, +z 를 본다
inline void ellipsoid(Builder& b, V3 c, V3 r, float mat, float roll, float pitch, int nu = 13, int nv = 9) {
  b.part();
  int s = b.m.nv;
  for (int j = 0; j < nv; j++)
    for (int i = 0; i < nu; i++) {
      float a = 2 * PI * i / (nu - 1), t = PI * j / (nv - 1);
      V3 n = {sinf(t) * sinf(a), cosf(t), sinf(t) * cosf(a)};
      b.vtx(rotX(rotZ({n.x * r.x, n.y * r.y, n.z * r.z}, roll), pitch) + c, n.x, n.y, mat, 9, 1, rotX(rotZ(norm({n.x / r.x, n.y / r.y, n.z / r.z}), roll), pitch));
    }
  b.grid(s, nu, nv, true);
}
/** 늘어진 천: 옆모습(반지름, 높이, 앞뒤 납작함)을 앞이 벌어진 채로 두른다. g0, g1 = 위와 아래에서 벌어진 각, dip = 앞 모서리가 아래로 뾰족해지는 정도 */
struct Drop { float r, y, z; };
inline void drape(Builder& b, const Drop* d, int nd, float g0, float g1, int nu, int nv, float fold, int waves, float span, float mat, float dip) {
  b.part();
  int is = b.m.ni, s = b.m.nv;
  for (int j = 0; j < nv; j++) {
    float v = (float)j / (nv - 1), w = v * (nd - 1);
    int k = (int)w > nd - 2 ? nd - 2 : (int)w;
    auto at = [&](int q) -> V3 { return q < 0 ? V3{d[0].r * 2 - d[1].r, d[0].y * 2 - d[1].y, d[0].z} : q > nd - 1 ? V3{d[nd - 1].r * 2 - d[nd - 2].r, d[nd - 1].y * 2 - d[nd - 2].y, d[nd - 1].z} : V3{d[q].r, d[q].y, d[q].z}; };
    V3 q = catmull(at(k - 1), at(k), at(k + 1), at(k + 2), w - k);
    float gap = mixf(g0, g1, powf(v, .8f)), low = smooth(.05f, 1, v);
    for (int i = 0; i < nu; i++) {
      float t = (float)i / (nu - 1), a = gap + t * (2 * PI - 2 * gap), front = powf(fmaxf(cosf(a * .5f) * cosf(a * .5f), 0), 3);
      float f = (sinf(a * waves + .9f + v * .6f) * .62f + .28f * sinf(a * (waves * 2 + 1) + 1.7f - v) + .13f * sinf(a * (waves * 5) + v * 3)) * low;
      float r = q.x + fold * f, e = fminf(t, 1 - t) * (2 * PI - 2 * gap) * r;
      b.vtx({sinf(a) * r, q.y - dip * front * v * v, cosf(a) * r * q.z + .10f * front * v}, a, v, mat, fminf(e, (1 - v) * span), clampf(.66f + .60f * f, .14f, 1));
    }
  }
  b.grid(s, nu, nv, true);
  b.smoothNormals(is);
}
inline void buildGuard(Builder& b) {
  // 안쪽 옷
  {
    b.part();
    int is = b.m.ni, s = b.m.nv;
    const int nu = 121, nv = 13;
    for (int j = 0; j < nv; j++)
      for (int i = 0; i < nu; i++) {
        float a = 2 * PI * i / (nu - 1), v = (float)j / (nv - 1), waist = expf(-powf((v - .34f) / .16f, 2)) * .10f;
        float r = mixf(.78f, 1.36f, powf(v, .9f)) - waist + v * (.130f * sinf(a * 9 + .4f) + .050f * sinf(a * 19 + 1 + v * 2));
        b.vtx({sinf(a) * r, mixf(6.1f, .0f, v), cosf(a) * r * .74f}, a, v, G_ROBE, 9, mixf(.55f, .85f, v) * (.62f + .38f * sinf(a * 9 + .4f)));
      }
    b.grid(s, nu, nv, true);
    b.smoothNormals(is, nu);
  }
  // 바깥 망토: 어깨에서 떨어져 바닥에 닿는다. 앞은 벌어져 있다
  static const Drop CLOAK[] = {{.48f, 6.40f, .92f}, {1.08f, 5.98f, .66f}, {1.42f, 5.30f, .64f}, {1.52f, 4.40f, .68f}, {1.52f, 3.20f, .75f}, {1.58f, 2.00f, .81f}, {1.70f, .95f, .85f}, {1.82f, .015f, .88f}};
  drape(b, CLOAK, 8, .60f, .50f, 141, 33, .190f, 7, 9.f, G_CLOTH, 0);
  // 어깨 덮개: 두 겹
  static const Drop CAPE[] = {{.50f, 6.56f, .95f}, {.94f, 6.36f, .76f}, {1.34f, 6.00f, .66f}, {1.62f, 5.40f, .64f}, {1.74f, 4.80f, .66f}, {1.79f, 4.20f, .68f}};
  drape(b, CAPE, 6, .34f, .86f, 121, 19, .105f, 8, 2.f, G_CLOTH, .10f);
  static const Drop COLLAR[] = {{.58f, 6.78f, .95f}, {.96f, 6.60f, .80f}, {1.28f, 6.26f, .70f}, {1.50f, 5.80f, .68f}, {1.60f, 5.42f, .70f}};
  drape(b, COLLAR, 5, .16f, .52f, 101, 15, .050f, 11, 1.3f, G_CLOTH, .42f);
  // 두건: 챙이 앞으로 드리워 얼굴은 어둠뿐이다
  const V3 pivot = {0, 6.40f, .06f};
  auto place = [&](V3 p) { return rotX({p.x * 3.62f, (p.y - .70f) * 3.75f, p.z * 3.6f}, .22f) + pivot; };
  {
    static const HoodRing R[5] = {
        {{{0, 1.040f, .372f}, {.060f, 1.005f, .352f}, {.128f, .915f, .305f}, {.182f, .785f, .245f}, {.168f, .680f, .215f}, {.090f, .610f, .215f}, {0, .585f, .218f}}},
        {{{0, 1.165f, .215f}, {.085f, 1.105f, .195f}, {.185f, .970f, .155f}, {.262f, .790f, .110f}, {.238f, .660f, .105f}, {.125f, .600f, .125f}, {0, .580f, .140f}}},
        {{{0, 1.215f, .020f}, {.105f, 1.140f, .005f}, {.215f, .985f, -.020f}, {.290f, .800f, -.045f}, {.255f, .655f, -.05f}, {.125f, .600f, -.035f}, {0, .585f, -.02f}}},
        {{{0, 1.160f, -.165f}, {.085f, 1.100f, -.165f}, {.17f, .97f, -.18f}, {.220f, .82f, -.185f}, {.18f, .69f, -.17f}, {.09f, .645f, -.155f}, {0, .635f, -.15f}}},
        {{{0, 1.04f, -.275f}, {0, 1.02f, -.275f}, {0, .96f, -.275f}, {0, .88f, -.27f}, {0, .80f, -.26f}, {0, .76f, -.255f}, {0, .74f, -.25f}}},
    };
    b.part();
    int is = b.m.ni, s = b.m.nv;
    const int nu = 81, nv = 29;
    for (int j = 0; j < nv; j++)
      for (int i = 0; i < nu; i++) {
        float t = (float)i / (nu - 1), w = (float)j / (nv - 1) * 4;
        int k = (int)w > 3 ? 3 : (int)w;
        V3 q[4];
        for (int d = 0; d < 4; d++) {
          int kk = k - 1 + d;
          if (kk < 0) q[d] = hoodRingAt(R[0], t) * 2 - hoodRingAt(R[1], t);
          else q[d] = hoodRingAt(R[kk > 4 ? 3 : kk], t);
          if (kk > 4) q[d].x = -q[d].x;
        }
        V3 p = catmull(q[0], q[1], q[2], q[3], w - k);
        float wr = (.008f * sinf(t * 2 * PI * 5 + w * 1.7f) + .005f * sinf(t * 2 * PI * 11 - w * 2.3f)) * smooth(.25f, 1.4f, w) * smooth(4.f, 3.3f, w);
        p.x += wr * (p.x > 0 ? 1.f : -1.f), p.y += wr;
        b.vtx(place(p), t * 2 * PI, w * .25f, G_CLOTH, fminf(w * .27f, 3), clampf(.85f + wr * 24, .4f, 1));
      }
    b.grid(s, nu, nv);
    b.smoothNormals(is, nu);
  }
  ellipsoid(b, pivot + V3{0, .56f, .14f}, {.80f, .92f, .74f}, G_VOID, 0, .13f, 25, 15);
  ellipsoid(b, pivot + V3{0, -.32f, .18f}, {.62f, .60f, .62f}, G_VOID, 0, 0, 17, 9);
  // 넓은 소매: 어깨에서 팔꿈치, 가운데로 모은 손목까지. 끝은 길게 늘어진다
  for (int s = -1; s <= 1; s += 2) {
    const V3 K[7] = {{s * .85f, 5.9f, -.1f}, {s * 1.10f, 5.34f, .05f}, {s * 1.34f, 4.74f, .22f}, {s * 1.30f, 4.22f, .56f}, {s * .92f, 4.06f, .96f}, {s * .50f, 4.12f, 1.17f}, {s * .1f, 4.2f, 1.3f}};
    b.part();
    int is = b.m.ni, st = b.m.nv;
    const int nu = 41, nv = 29;
    for (int j = 0; j < nv; j++) {
      float w = (float)j / (nv - 1) * 4;
      int k = (int)w > 3 ? 3 : (int)w;
      float u = w - k, v = w * .25f;
      V3 c = catmull(K[k], K[k + 1], K[k + 2], K[k + 3], u), d = norm(catmull(K[k], K[k + 1], K[k + 2], K[k + 3], u + .02f) - c);
      V3 side = norm(cross({0, 1, 0}, d)), up = norm(cross(d, side));
      float r = mixf(.46f, .42f, v) + .06f * sinf(PI * v), hang = powf(clampf((v - .44f) / .56f, 0, 1), 1.6f) * 1.75f;
      for (int i = 0; i < nu; i++) {
        float a = 2 * PI * i / (nu - 1), dn = fmaxf(-cosf(a), 0), narrow = 1 - .42f * dn * hang;
        float fold = .042f * sinf(a * 6 + v * 6) + .016f * sinf(a * 11 - v * 7);
        V3 p = c + side * (sinf(a) * (r + fold) * narrow) + up * (cosf(a) * (r + fold)) + V3{0, -hang * powf(dn, .9f), 0};
        b.vtx(p, a, v, G_CLOTH, (1 - v) * 3.0f, clampf(.8f + fold * 6, .35f, 1));
      }
    }
    b.grid(st, nu, nv, s < 0);
    b.smoothNormals(is, nu);
    ellipsoid(b, {s * .56f, 4.08f, 1.12f}, {.10f, .30f, .28f}, G_VOID, 0, 0); // 소매 속의 어둠
    // 장갑 낀 손: 손목, 손등, 자루를 감아쥔 네 손가락과 엄지. 오른손이 위
    const float hy = s > 0 ? 4.40f : 3.98f, hz = 1.38f;
    ellipsoid(b, {s * .50f, hy - .02f, hz - .20f}, {.27f, .135f, .145f}, G_HAND, s * -.10f, 0);
    ellipsoid(b, {s * .245f, hy, hz - .02f}, {.135f, .215f, .175f}, G_HAND, s * .10f, 0);
    static Frame g[16];
    for (int k = 0; k < 5; k++) {
      const float y = k < 4 ? hy + .150f - k * .103f : hy + .245f, R = k < 4 ? .172f : .150f, r = k < 4 ? .056f - .004f * k : .058f, a0 = 1.9f, a1 = k < 4 ? -1.05f + .10f * k : -.1f;
      for (int i = 0; i < 14; i++) {
        float t = i / 13.f, a = mixf(a0, a1, t), kn = R + .030f * expf(-powf((t - .36f) / .10f, 2)) + .018f * expf(-powf((t - .70f) / .08f, 2)); // 마디
        g[i] = {{s * sinf(a) * kn, y - .035f * t, hz + cosf(a) * kn}, {s * sinf(a), 0, cosf(a)}, {0, 1, 0}};
      }
      b.part();
      int fi = b.m.ni, fs = b.m.nv;
      for (int i = 0; i < 14; i++)
        for (int j = 0; j < 9; j++) {
          float q = 2 * PI * j / 8, w = r * (i == 13 ? .15f : i == 12 ? .72f : 1.f);
          b.vtx(g[i].p + g[i].o * (cosf(q) * w) + g[i].b * (sinf(q) * w), (float)i, q, G_HAND, 9, .8f + .2f * cosf(q));
        }
      b.grid(fs, 9, 14);
      b.smoothNormals(fi, 9);
    }
  }
  // 검: 자루 끝, 자루, 휜 코등이, 빛나는 날
  const float SZ = 1.38f;
  {
    int s = b.m.nv;
    V2 p[] = {{0, 4.82f}, {.08f, 4.80f}, {.13f, 4.74f}, {.13f, 4.68f}, {.09f, 4.62f}, {.075f, 4.58f}, {.075f, 3.74f}, {.11f, 3.68f}};
    V2 q[8];
    for (int i = 0; i < 8; i++) q[i] = p[7 - i];
    float m[] = {G_GOLD, G_HAND, G_GOLD, G_GOLD, G_GOLD, G_GOLD, G_GOLD};
    b.lathe(q, m, 8, 14);
    shift(b, s, {0, 0, SZ});
  }
  for (int s = -1; s <= 1; s += 2) {
    static Frame f[8];
    for (int i = 0; i < 7; i++) {
      float t = i / 6.f;
      f[i] = {{s * t * .84f, 3.66f + .10f * t * t, SZ}, {0, 1, 0}, {0, 0, (float)s}};
    }
    for (int i = 0; i < 6; i++) { // 끝으로 갈수록 넓어지는 막대
      Frame g[2] = {f[i], f[i + 1]};
      float h = .085f + .045f * (i / 6.f) * (i / 6.f), z = .13f;
      V2 sec[] = {{-h, -z}, {-h * .4f, z * 1.2f}, {h * .4f, z * 1.2f}, {h, -z}, {-h, -z}};
      float m[] = {G_GOLD, G_GOLD, G_GOLD, G_GOLD};
      sweep(b, g, 2, sec, m, 5);
    }
    ellipsoid(b, {s * .88f, 3.78f, SZ}, {.10f, .13f, .14f}, G_GOLD, 0, 0);
  }
  b.octa({0, 3.62f, SZ + .10f}, {.20f, .30f, .16f}, G_GOLD);
  {
    const float w = .185f, t = .085f, y0 = 3.56f, y1 = .62f, y2 = .10f;
    for (int s = -1; s <= 1; s += 2)
      for (int k = -1; k <= 1; k += 2) {
        V3 a = {0, y0, SZ + k * t}, e = {s * w, y0, SZ}, a1 = {0, y1, SZ + k * t}, e1 = {s * w * .90f, y1, SZ}, tip = {0, y2, SZ};
        V3 n = norm(V3{s * t, 0, k * w});
        int i = b.vtx(a, 0, y0, G_BLADE, 9, 1, n);
        b.vtx(e, 1, y0, G_BLADE, 9, 1, n), b.vtx(e1, 1, y1, G_BLADE, 9, 1, n), b.vtx(a1, 0, y1, G_BLADE, 9, 1, n), b.vtx(tip, 0, y2, G_BLADE, 9, 1, n);
        b.quad(i, i + 1, i + 2, i + 3), b.tri(i + 3, i + 2, i + 4);
      }
  }
  // 가슴의 보석과 금 받침, 이마의 작은 장식
  b.octa({0, 5.34f, 1.10f}, {.33f, .60f, .12f}, G_GOLD), b.octa({0, 5.34f, 1.18f}, {.29f, .54f, .22f}, G_GEM);
  // 받침돌
  flatBox(b, {-2.0f, -.62f, -1.75f}, {2.0f, -.20f, 2.15f}, G_PLINTH), flatBox(b, {-2.12f, -.20f, -1.85f}, {2.12f, -.0f, 2.27f}, G_GOLD), flatBox(b, {-2.02f, -.01f, -1.75f}, {2.02f, .012f, 2.17f}, G_PLINTH), flatBox(b, {-2.1f, -.62f, -1.8f}, {2.1f, -.50f, 2.25f}, G_GOLD);
}
