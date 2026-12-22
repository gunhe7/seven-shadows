// 구슬 스킬 장면: 카메라가 판 위로 날아 들어가 말을 가까이 잡고, 구슬마다 다른 움직임을 보여 준 뒤 제자리로 돌아온다.
// engine.cpp 가운데(장면 상태와 입자 도구 다음)에 끼워 넣는 파일이다.
//
// 흐름: cine_arm(정보를 받고 판의 변화를 붙잡아 둔다) -> cine_play(시작) -> 결과가 드러나는 순간(beat) -> 돌아오기 -> 끝.
// 비밀 정보는 게임 쪽(ui.js)이 걸러서 넘긴다. res / real 이 -1 이면 '모른다'이고, 그때의 장면은 어느 경우든 똑같다.
#pragma once

enum { C_SCAN, C_LINE, C_ZONE, C_SONAR, C_COMPARE, C_CHAIN, C_PIN, C_SWAP, C_REMOTE, C_SHOCK, C_SMOKE, C_TRACK, C_BARRIER, C_KINDS };
static const V3 CCOL[C_KINDS] = {{.22f, .62f, 1.f}, {.20f, .95f, .92f}, {.32f, 1.f, .36f}, {1.f, .62f, .14f}, {.42f, .52f, 1.f}, {.20f, 1.f, .72f}, {1.f, .24f, .14f},
                                 {.52f, .36f, 1.f}, {.86f, .36f, 1.f}, {1.f, .50f, .12f}, {.62f, .66f, .92f}, {.35f, 1.f, .62f}, {.50f, .26f, 1.f}};
constexpr float C_IN = .85f, C_ORB = .95f, C_OUT = .75f;
static const float CBEAT[C_KINDS] = {2.25f, 2.45f, 2.20f, 2.50f, 2.15f, 2.15f, 2.35f, 2.45f, 2.80f, 2.15f, 1.95f, 1.45f, 1.60f};
static const float CHOLD[C_KINDS] = {.85f, .75f, .85f, .85f, .90f, .85f, 1.05f, .65f, .60f, .70f, .90f, .90f, .75f}; // 결과를 보여 주는 시간

struct Shot { V3 at; float dist, az, el; };
/** 말 하나에 얹는 연기. gold / ghost 는 -1 이면 원래 값 그대로 */
struct Act { V3 off{}; float yaw = 0, leanX = 0, leanZ = 0, glow = 0, gold = -1, ghost = -1, dis = 0, tag = 1, size = 1; };
static Act act[MAXU];
constexpr int MAXCELL = 24;
static struct Cine {
  bool on = false, play = false, freed = false; // freed = 붙잡아 둔 변화(옮긴 말, 장애물, 연막 등)를 놓아 주었다
  int kind = 0, team = 0, res = -1, real = -1, n = 0, nc = 0, id[MAXU]{};
  V3 cell[MAXCELL]{}, mid{};
  float t = 0, beat = 0, end = 0, k = 0, shake = 0, spread = 0, side = 1, peak = 1;
  Shot shot{{0, 0, 0}, 25, 0, 1};
  bool cut = false, fired[40]{}; // cut = 건너뛰는 중: 카메라를 그 자리에서 바로 되돌린다
} cine;

static float ease(float x) { return x = clampf(x, 0, 1), x * x * x * (x * (x * 6 - 15) + 10); }
static float seg(float a, float b) { return clampf((cine.t - a) / (b - a), 0, 1); }
static float hump(float x) { return sinf(PI * clampf(x, 0, 1)); }
static bool once(int i, float at) { return cine.t >= at && !cine.fired[i] ? cine.fired[i] = true : false; }
static bool held() { return cine.on && !cine.freed; }
static V3 up(float y) { return {0, y, 0}; }
static V3 flat(V3 p) { return {p.x, 0, p.z}; }
/** 이 말이 장면에서 서 있는 자리. 충격파로 옮겨질 말은 아직 떠나지 않은 자리 */
static V3 home(int i) { return flat(cine.kind == C_SHOCK && i == cine.id[0] && held() ? units[i].from : units[i].to); }
static V3 who(int j) { return home(cine.id[j]); }

// ---------------------------------------------------------------- 그리는 도구
static void quad(V3 p, float size, V3 c, float a, float kind, float rot = 0, float seed = 0, float thin = 0) {
  if (nQ < MAXQ && a > .003f) quads[nQ++] = {{p.x, p.y, p.z, size}, {c.x, c.y, c.z, a}, {kind, rot, seed, thin}};
}
static void glow(V3 p, float size, V3 c, float a) { quad(p, size, c, a, 0); }
/** 두 점을 잇는 빛줄기 */
static void streak(V3 a, V3 b, V3 c, float w, float alpha) {
  V3 d = b - a;
  float X = dot(d, camRight), Y = dot(d, camUp), L = sqrtf(X * X + Y * Y) * .5f + w;
  quad((a + b) * .5f, L, c, alpha, 3, atan2f(Y, X), 0, w / L);
}
static float hashf(int n) {
  uint32_t h = (uint32_t)n * 2654435761u;
  h ^= h >> 15, h *= 2246822519u, h ^= h >> 13;
  return (h & 0xFFFF) / 32768.f - 1;
}
/** 꺾이며 떨리는 번개 */
static void bolt(V3 a, V3 b, V3 c, float w, float alpha, int seed) {
  const int K = 8;
  int f = (int)(now * 24) * 131 + seed * 977;
  float amp = .045f + .05f * len(b - a);
  V3 p = a;
  for (int i = 1; i <= K; i++) {
    V3 q = mix3(a, b, (float)i / K);
    if (i < K) q = q + V3{hashf(f + i * 3), hashf(f + i * 3 + 1), hashf(f + i * 3 + 2)} * amp;
    streak(p, q, c, w, alpha), streak(p, q, {1, 1, 1}, w * .35f, alpha * .8f);
    p = q;
  }
}
/** 말 앞쪽까지 감싸는 고리 (말보다 나중에 그린다) */
static void air(V3 p, float size, V3 c, float a, int kind, float born = 1, float seed = 0) {
  if (nA < MAXA && a > .003f) airs[nA++] = {{p.x, p.y, p.z, size}, {c.x, c.y, c.z, a}, {(float)kind, born, seed, 0}};
}
static void dust(V3 p, int n, float r, float alpha) {
  for (int k = 0; k < n; k++) {
    float a = rnd(0, 2 * PI);
    smoke(p + V3{cosf(a) * r, .06f, sinf(a) * r}, {cosf(a) * rnd(.4f, 1.3f), rnd(.1f, .4f), sinf(a) * rnd(.4f, 1.3f)}, {.12f, .095f, .19f}, rnd(.14f, .26f), .42f, rnd(.6f, 1.2f), alpha);
  }
}
/** 결과가 드러나는 순간의 색: 있음 = 금색, 없음 = 식은 회청색, 모름 = 구슬 색 */
static V3 verdict() { return cine.res > 0 ? V3{1.f, .74f, .26f} : cine.res == 0 ? V3{.34f, .40f, .58f} : CCOL[cine.kind]; }

/** 장면의 주인공인가 (가리는 말을 숨길 때와 빛낼 때 쓴다) */
static float lineOff(V3 p) {
  V3 a = cine.cell[0], d = norm(cine.cell[cine.nc - 1] - a), q = p - a;
  return len(q - d * dot(q, d));
}
static bool starring(int i) {
  for (int j = 0; j < cine.n; j++)
    if (cine.id[j] == i) return true;
  V3 p = flat(units[i].to);
  if (cine.kind == C_LINE) return cine.nc > 1 && lineOff(p) < .55f;
  if (cine.kind == C_ZONE) return cine.nc && len(p - cine.cell[0]) < 2.3f;
  return false;
}
/** 카메라와 주인공 사이를 막고 선 말인가 */
static bool blocking(int i) {
  if (!cine.play || cine.k < .25f || starring(i)) return false;
  V3 c = flat(units[i].to) + up(.5f);
  if (len(c - eye) < 2.1f) return true;
  auto between = [&](V3 f) {
    V3 d = f - eye;
    float s = dot(c - eye, d) / dot(d, d);
    if (s < .02f || s > .95f) return false;
    V3 q = eye + d * s - c;
    q.y *= .55f;
    return len(q) < .62f;
  };
  if (cine.kind == C_SONAR && cine.t > C_ORB + .5f) return false; // 뒤로 물러난 뒤에는 모두 보여야 한다
  if (cine.n > 6) return false;
  for (int j = 0; j < cine.n; j++)
    if (between(who(j) + up(.6f)) || between(who(j) + act[cine.id[j]].off + up(.6f))) return true;
  if (cine.kind != C_ZONE)
    for (int j = 0; j < cine.nc; j++)
      if (between(cine.cell[j] + up(.5f))) return true;
  return false;
}
/** 새로 생긴 스캔 흔적 / 장애물을 지금 보여 줘도 되는가 */
static bool markReady(V3 p) {
  if (!held()) return true;
  if (!cine.play) return false;
  if (cine.kind == C_LINE && cine.nc > 1) {
    V3 a = cine.cell[0], b = cine.cell[cine.nc - 1];
    return dot(p - a, norm(b - a)) < ease(seg(C_ORB - .1f, cine.beat)) * (len(b - a) + 1.2f) - .6f;
  }
  if (cine.kind == C_ZONE) return cine.t > C_ORB + .1f + len(p - cine.cell[0]) * .28f;
  return false;
}
static bool barReady(V3 p) {
  if (!held() || cine.kind != C_BARRIER) return true;
  if (!cine.play) return false;
  for (int j = 0; j < cine.nc; j++)
    if (len(p - cine.cell[j]) < .2f) return cine.t > C_ORB + .1f + j * .34f;
  return true;
}

// ---------------------------------------------------------------- 받는 정보
EXPORT(cine_arm) void cine_arm(int kind, int team, int res, int real) {
  cine = Cine();
  if (kind < 0 || kind >= C_KINDS) return;
  cine.on = true, cine.kind = kind, cine.team = team & 1, cine.res = res, cine.real = real;
  cine.beat = CBEAT[kind], cine.end = CBEAT[kind] + CHOLD[kind];
}
EXPORT(cine_unit) void cine_unit(int i) {
  if (i >= 0 && i < MAXU && units[i].used && cine.n < MAXU) cine.id[cine.n++] = i;
}
EXPORT(cine_cell) void cine_cell(int r, int c) {
  if (cine.nc < MAXCELL) cine.cell[cine.nc++] = cellPos(r, c);
}
EXPORT(cine_play) int cine_play() {
  if (!cine.on || cine.n + cine.nc == 0) return cine.on = false;
  V3 m{};
  for (int j = 0; j < cine.n; j++) m = m + who(j);
  for (int j = 0; j < cine.nc; j++) m = m + cine.cell[j];
  cine.mid = m * (1.f / (cine.n + cine.nc));
  for (int j = 0; j < cine.n; j++) cine.spread = fmaxf(cine.spread, len(who(j) - cine.mid));
  cine.side = cine.mid.x > .3f ? -1.f : 1.f;
  cine.play = true;
  return 1;
}
/** 바로 돌아오기. 붙잡아 둔 변화는 이때 한꺼번에 보여 준다 */
EXPORT(cine_skip) void cine_skip() {
  if (cine.play && cine.t < cine.end) cine.peak = cine.k, cine.cut = true, cine.t = cine.end;
  else if (!cine.play) cine.on = false;
}
/** 0 = 없음, 1 = 대기, 2 = 진행, 3 = 결과가 드러남, 4 = 돌아오는 중 */
EXPORT(cine_state) int cine_state() { return !cine.on ? 0 : !cine.play ? 1 : cine.t < cine.beat ? 2 : cine.t < cine.end ? 3 : 4; }

// ---------------------------------------------------------------- 구슬별 연기
static void sceneScan(V3 col) {
  float p = cine.t / cine.end, after = expf(-fmaxf(0, cine.t - cine.beat) * 1.6f);
  cine.shot = {cine.mid + up(.55f), clampf(4.5f + 1.75f * cine.spread, 4.7f, 12.f) * (1 - .10f * p), cine.side * (.52f - .62f * p), .50f};
  for (int j = 0; j < cine.n; j++) {
    V3 u = who(j);
    float a = C_ORB + j * .33f, s = seg(a, a + .62f), y = 1.32f * s;
    if (once(j, a)) sparks(u, col, 10, .9f, 2.f, .035f);
    if (s <= 0) continue;
    Act& q = act[cine.id[j]];
    q.glow = 1.5f * hump(s) + (cine.t > cine.beat ? 2.2f * after * (cine.res != 0) : .35f);
    if (s < 1) {
      air(u + up(y), .66f, col, 1.2f * hump(s) + .2f, 13), air(u + up(fmaxf(0, y - .16f)), .60f, col, .45f * hump(s), 13);
      streak(u, u + up(2.1f), col, .42f, .34f * hump(s));
      for (int k = 0; k < 4; k++) { // 네 모서리의 조준선
        V3 e = u + rotY({.56f, 0, 0}, PI * .25f + k * PI * .5f);
        streak(e, e + up(1.45f), col, .022f, .9f * hump(s));
      }
    }
    decal(u + up(.014f), .68f, cine.t > cine.beat ? verdict() : col, .8f * (cine.t > cine.beat ? after : 1), 13);
    if (cine.t > cine.beat && cine.res > 0) streak(u, u + up(2.6f), verdict(), .34f, .55f * after);
  }
  if (once(20, cine.beat))
    for (int j = 0; j < cine.n; j++) wave(who(j), verdict(), .8f, 1.5f), sparks(who(j) + up(.5f), verdict(), cine.res == 0 ? 6 : 22, 1.5f, 2.6f, .045f);
}
static void sceneLine(V3 col) {
  if (cine.nc < 2) return;
  V3 a = cine.cell[0], b = cine.cell[cine.nc - 1], d = norm(b - a), n = {-d.z, 0, d.x};
  if (n.z < 0) n = n * -1;
  float s = ease(seg(C_ORB - .1f, cine.beat)), L = len(b - a) + 1.2f, fade = 1 - seg(cine.beat - .05f, cine.beat + .3f), on = seg(C_ORB - .25f, C_ORB);
  V3 h = a + d * (s * L - .6f), e = n * .80f - d * .60f, hot = mix3(col, {1, 1, 1}, .4f);
  cine.shot = {mix3(a, b, .12f + .76f * s) + up(.42f), 5.9f - .5f * s, atan2f(e.x, e.z), .42f};
  float al = on * fade;
  V3 l = h - n * .60f, r = h + n * .60f;
  streak(l, l + up(1.75f), col, .06f, al), streak(r, r + up(1.75f), col, .06f, al), streak(l + up(1.75f), r + up(1.75f), hot, .05f, al), streak(l + up(.03f), r + up(.03f), hot, .07f, al);
  for (int k = 1; k < 6; k++) streak(l + up(.29f * k), r + up(.29f * k), col, .018f, al * (.35f + .3f * sinf(now * 17 + k * 2))); // 훑는 빛의 막
  streak(h, h + up(1.7f), col, .62f, .30f * al);
  streak(a - d * .5f + up(.03f), h + up(.03f), cine.t > cine.beat ? verdict() : col, .10f, .7f * on * (1 - seg(cine.end - .2f, cine.end + .3f)));
  decal(h + up(.016f), 1.1f, col, .9f * al, 8);
  if (al > .3f && rnd() < .7f) spark(h + n * rnd(-.6f, .6f) + up(rnd(0, 1.6f)), d * rnd(-1.6f, -.3f) + up(rnd(0, .7f)), hot, rnd(.02f, .045f), rnd(.3f, .7f), -.6f);
  for (int i = 0; i < MAXU; i++) {
    if (!units[i].used || units[i].gone || lineOff(flat(units[i].to)) > .55f) continue;
    float x = dot(flat(units[i].to) - h, d), after = cine.t > cine.beat ? expf(-(cine.t - cine.beat) * 2.f) : 0;
    act[i].glow = 2.4f * expf(-x * x * 3.5f) * al + (cine.res != 0 ? 1.5f * after : 0);
    if (fabsf(x) < .12f && once(i, 0)) wave(flat(units[i].to), col, .5f, .95f);
  }
  if (once(36, cine.beat))
    for (int j = 0; j < cine.nc; j++) wave(cine.cell[j], verdict(), .8f, cine.res == 0 ? .8f : 1.1f), sparks(cine.cell[j], verdict(), cine.res == 0 ? 1 : 5, .8f, 2.2f, .04f);
}
static void sceneZone(V3 col) {
  V3 c = cine.cell[0];
  float p = cine.t / cine.end, a = cine.t - C_ORB, fade = 1 - seg(cine.beat + .2f, cine.end);
  cine.shot = {c + up(.35f), 8.6f - 1.5f * p, cine.side * (.95f - 1.25f * p), .74f - .16f * p};
  if (once(30, C_ORB)) wave(c, col, 1.f, 3.4f), sparks(c + up(.3f), col, 40, 2.6f, 2.4f, .05f), cine.shake = .05f;
  for (int j = 0; j < cine.nc; j++) {
    V3 q = cine.cell[j];
    float s = (a - len(q - c) * .28f) / .7f;
    if (s <= 0) continue;
    if (s < 1) streak(q, q + up(.5f + 1.1f * hump(s)), col, .17f, .85f * (1 - s)), decal(q + up(.015f), .75f, col, 1.1f * (1 - s), 8);
    if (cine.t > cine.beat && cine.res > 0) streak(q, q + up(1.1f), verdict(), .10f, .6f * expf(-(cine.t - cine.beat) * 2.2f));
  }
  for (int j = 0; j < 4; j++) { // 둥근 지붕처럼 떠오르는 고리
    float h = fmodf(fmaxf(0, a) * .62f + j * .25f, 1.f), r = 2.5f * sqrtf(1 - h * h * .92f);
    if (a > .15f) air(c + up(.05f + 2.0f * h), r / .93f, col, .55f * hump(h) * seg(C_ORB + .15f, C_ORB + .5f) * fade, 15);
  }
  for (int i = 0; i < MAXU; i++)
    if (units[i].used && !units[i].gone && starring(i)) {
      float s = (a - len(flat(units[i].to) - c) * .28f) / .7f, after = cine.t > cine.beat ? expf(-(cine.t - cine.beat) * 2.f) : 0;
      act[i].glow = 1.8f * hump(s) + (cine.res != 0 ? 1.6f * after : 0);
    }
  if (once(31, cine.beat)) wave(c, verdict(), 1.f, 3.2f), sparks(c + up(.2f), verdict(), cine.res == 0 ? 10 : 46, 2.6f, 2.6f, .05f);
}
static void sceneSonar(V3 col) {
  V3 u = who(0);
  bool known = cine.res > 0;
  float R = known ? (float)cine.res : 7.5f, pull = ease(seg(C_ORB + .15f, cine.beat)), a = cine.t - C_ORB;
  cine.shot = {mix3(u, V3{0, 0, 0}, .30f * pull) + up(.62f * (1 - pull)), mixf(4.3f, clampf(5.5f + 1.25f * R, 8.f, 13.5f), pull), cine.side * (.42f - .42f * pull), mixf(.30f, .82f, pull)};
  Act& q = act[cine.id[0]];
  q.off.y = .10f * fabsf(sinf(a * 9)) * expf(-fmaxf(0, a) * 1.3f) * (a > 0), q.glow = 1.4f * expf(-fmaxf(0, a) * .8f);
  for (int j = 0; j < 4; j++) {
    float r = (a - j * .28f) * 5.4f, lim = known ? R : 9.f;
    if (r <= 0) continue;
    if (once(j, C_ORB + j * .28f)) sparks(u + up(.6f), col, 8, 1.1f, 1.6f, .035f);
    if (r > lim) continue;
    decal(u + up(.018f + j * .001f), r / .93f, col, 1.25f * (1 - .75f * r / lim), 15);
    for (int i = 0; i < MAXU; i++) // 물결이 지나가는 말은 모두 똑같이 반짝인다
      if (units[i].used && !units[i].gone && i != cine.id[0]) {
        float x = (len(flat(units[i].to) - u) - r) * 2.4f;
        act[i].glow = fmaxf(act[i].glow, 1.5f * expf(-x * x));
      }
  }
  if (cine.t < cine.beat) return;
  float after = 1 - seg(cine.end - .1f, cine.end + .4f), beat = expf(-(cine.t - cine.beat) * 2.5f);
  if (once(20, cine.beat)) wave(u, verdict(), .9f, known ? R * 1.15f : 2.f), sparks(u + up(.5f), verdict(), 20, 1.4f, 2.6f, .045f);
  if (known) decal(u + up(.02f), R / .93f, verdict(), (.9f + 1.4f * beat) * after, 15), decal(u + up(.019f), R / .86f, verdict(), .5f * after, 13);
}
static void sceneCompare(V3 col) {
  if (cine.n < 2) return;
  V3 a = who(0), b = who(1), d = b - a, n = norm({-d.z, 0, d.x});
  if (n.z < 0) n = n * -1;
  float p = cine.t / cine.end, L = len(d), lift = ease(seg(C_ORB - .1f, C_ORB + .4f)) * (1 - ease(seg(cine.end - .35f, cine.end + .15f))), after = expf(-fmaxf(0, cine.t - cine.beat) * 1.5f);
  cine.shot = {cine.mid + up(.70f), clampf(4.3f + 1.0f * L, 4.8f, 12.5f), atan2f(n.x, n.z) + .26f - .42f * p, .33f};
  V3 A = a + up(.98f + .34f * lift), B = b + up(.98f + .34f * lift), M = (A + B) * .5f + up(.15f);
  for (int j = 0; j < 2; j++) {
    Act& q = act[cine.id[j]];
    q.off.y = .34f * lift + .02f * sinf(now * 3 + j * 2), q.glow = .8f * lift + (cine.t > cine.beat && cine.res != 0 ? 2.f * after : 0);
    decal(who(j) + up(.014f), .74f, cine.t > cine.beat ? verdict() : col, .9f * lift, 13);
  }
  float s = ease(seg(C_ORB, C_ORB + .5f));
  if (cine.t < cine.beat) {
    bolt(A, mix3(A, M, s), col, .035f, .9f * lift, 1), bolt(B, mix3(B, M, s), col, .035f, .9f * lift, 2);
    glow(M, .30f + .06f * sinf(now * 21), col, 1.2f * s);
  } else if (cine.res == 0) { // 다르다: 이어진 빛이 끊어진다
    float k = 1 - seg(cine.beat, cine.beat + .4f);
    bolt(A, mix3(A, M, k * .8f), {1.f, .28f, .20f}, .03f, k, 1), bolt(B, mix3(B, M, k * .8f), {1.f, .28f, .20f}, .03f, k, 2);
  } else {
    V3 c = cine.res > 0 ? verdict() : col;
    streak(A, B, c, .09f, after * 1.2f), streak(A, B, {1, 1, 1}, .025f, after);
  }
  if (once(20, cine.beat)) {
    V3 c = cine.res == 0 ? V3{1.f, .28f, .20f} : verdict();
    sparks(M, c, 34, 2.f, 1.8f, .045f);
    if (cine.res != 0) wave(a, c, .8f, 1.5f), wave(b, c, .8f, 1.5f);
  }
}
static void sceneChain(V3 col) {
  V3 t = who(0);
  float p = cine.t / cine.end, after = expf(-fmaxf(0, cine.t - cine.beat) * 1.6f), live = 1 - seg(cine.beat + .1f, cine.beat + .5f);
  cine.shot = {t + up(.55f), 6.2f - .7f * p, cine.side * (.95f - 1.35f * p), .50f - .08f * p};
  V3 T = t + up(1.05f);
  act[cine.id[0]].off.y = .16f * ease(seg(C_ORB - .1f, C_ORB + .3f)) * (1 - ease(seg(cine.end - .3f, cine.end + .1f)));
  act[cine.id[0]].glow = 1.1f * seg(C_ORB, C_ORB + .1f) * live;
  decal(t + up(.014f), .74f, col, .9f * seg(C_ORB, C_ORB + .2f) * live, 13);
  if (once(0, C_ORB)) sparks(T, col, 22, 1.8f, 1.8f, .04f);
  for (int j = 1; j < cine.n; j++) {
    float a0 = C_ORB + .1f + (j - 1) * .13f, s = seg(a0, a0 + .13f);
    if (s <= 0) continue;
    V3 u = who(j), U = u + up(.95f);
    float fl = cine.t < a0 + .3f ? 1.f : .55f + .3f * sinf(now * 31 + j * 2);
    bolt(T, mix3(T, U, s), col, .034f, fl * live, j + 3);
    if (once(j, a0 + .13f)) wave(u, col, .5f, 1.1f), sparks(U, col, 12, 1.5f, 1.4f, .035f), cine.shake = fmaxf(cine.shake, .03f);
    act[cine.id[j]].glow = 1.5f * s * live + (cine.t > cine.beat && cine.res != 0 ? 2.f * after : 0);
    if (s >= 1) decal(u + up(.014f), .68f, cine.t > cine.beat ? verdict() : col, .8f * live, 13);
  }
  if (cine.n < 2 && cine.t > C_ORB && live > 0)
    for (int k = 0; k < 3; k++) bolt(T, t + rotY({1.0f, .05f, 0}, now * 2 + k * 2.1f), col, .024f, .7f * live, k);
  if (once(20, cine.beat))
    for (int j = 1; j < cine.n; j++) wave(who(j), verdict(), .8f, 1.4f), sparks(who(j) + up(.5f), verdict(), cine.res == 0 ? 4 : 18, 1.4f, 2.6f, .045f);
}
static void scenePin(V3 col) {
  V3 u = who(0);
  float p = cine.t / cine.end, lift = ease(seg(C_ORB - .15f, C_ORB + .45f)) * (1 - ease(seg(cine.end - .3f, cine.end + .2f))), show = seg(cine.beat - .05f, cine.beat + .18f) * (1 - ease(seg(cine.end, cine.end + .5f)));
  cine.shot = {u + up(.84f), mixf(3.9f, 2.9f, ease(p)), cine.side * (.42f - .62f * p), .20f};
  Act& q = act[cine.id[0]];
  q.off.y = .24f * lift, q.yaw = 2 * PI * ease(seg(C_ORB, C_ORB + 1.15f)), q.glow = .7f * lift;
  for (int j = 0; j < 3; j++) { // 위아래로 조여 드는 고리
    float a0 = C_ORB + .1f + j * .2f, s = ease(seg(a0, a0 + .7f)), gone = 1 - seg(cine.beat, cine.beat + .25f);
    air(u + up(.28f + .46f * j + .24f * lift), mixf(1.9f, .66f - .07f * j, s), col, 1.1f * s * gone, 13, 1, j * 2.f);
  }
  float look = seg(C_ORB, C_ORB + .3f) * (1 - seg(cine.beat - .05f, cine.beat + .1f));
  streak(u + up(2.05f), u + V3{0, .95f, .25f}, col, .10f + .02f * sinf(now * 40), .9f * look), glow(u + V3{0, 1.0f, .32f}, .28f, col, .9f * look);
  if (once(20, cine.beat)) {
    cine.shake = .05f;
    wave(u, verdict(), .9f, 1.9f), sparks(u + up(.7f), verdict(), cine.res == 0 ? 12 : 52, 2.2f, 3.f, .05f);
    if (cine.res == 0) dust(u + up(.3f), 12, .3f, .6f);
  }
  if (cine.res > 0) q.gold = show, q.glow += 1.2f * show, streak(u, u + up(3.4f), verdict(), .40f, .50f * show), decal(u + up(.015f), 1.0f, verdict(), show, 5);
  if (cine.res == 0) q.ghost = .95f * show;
}
/** 진짜로 바꾼 말의 금빛은 두 말이 겹쳐 안 보이는 순간에 옮긴다 */
static void settleReal() {
  for (int j = 0; j < cine.n; j++) units[cine.id[j]].real = units[cine.id[j]].flags & F_REAL ? 1.f : 0.f;
}
static void sceneSwap(V3 col) {
  if (cine.n < 2) return;
  V3 a = who(0), b = who(1), m = cine.mid, n = norm({a.z - b.z, 0, b.x - a.x});
  if (n.z < 0) n = n * -1;
  float p = cine.t / cine.end, s = ease(seg(C_ORB - .05f, cine.beat)), h = hump(s);
  cine.shot = {m + up(.68f + .28f * h), 5.2f - .3f * h, atan2f(n.x, n.z) + cine.side * (.75f - .95f * p), .36f};
  // 야바위처럼 서로를 돌아 자리를 바꾼다. 바꾸는 척만 한 것을 아는 사람(real = 0)에게는 제자리로 돌아온다
  float turn = PI * (cine.real == 0 ? 4.f : 3.f) * s, tag = clampf(1 - smooth(.02f, .12f, s) + smooth(.93f, .995f, s), 0, 1);
  if (cine.t < cine.beat && s > 0) {
    for (int j = 0; j < 2; j++) {
      V3 o = who(j) - m, q = m + rotY(o, turn) * (1 + .75f * h);
      q.y = h * (.62f + .26f * (j ? 1 : -1) * sinf(turn * .5f));
      Act& w = act[cine.id[j]];
      w.off = q - who(j), w.yaw = turn * 1.5f, w.glow = 1.1f * h, w.tag = tag, w.dis = .40f * h * h, w.leanX = .25f * h;
      V3 tc = TEAM[cine.team];
      if (h > .1f) {
        spark(q + up(rnd(.1f, 1.1f)), V3{rnd(-.3f, .3f), rnd(-.2f, .5f), rnd(-.3f, .3f)}, rnd() < .5f ? tc : col, rnd(.03f, .07f), rnd(.35f, .75f), 0);
        if (rnd() < .6f) smoke(q + up(rnd(.1f, .8f)), {rnd(-.2f, .2f), rnd(0, .3f), rnd(-.2f, .2f)}, {.055f, .035f, .12f}, .22f, .30f, rnd(.4f, .8f), .55f);
      }
      glow(q + up(.55f), .85f, tc, .35f * h);
    }
    for (int k = 0; k < 3; k++) air(m + up(.15f + .5f * k + .3f * h), 1.15f + .25f * h + .1f * k, col, .75f * h, 13, 1, turn + k);
    glow(m + up(.8f), .75f, col, .55f * h * h);
  } else if (s <= 0) act[cine.id[0]].glow = act[cine.id[1]].glow = .8f * seg(C_IN - .3f, C_ORB);
  if (once(20, cine.beat)) {
    settleReal(), cine.shake = .06f;
    for (V3 q : (const V3[]){a, b}) wave(q, TEAM[cine.team], .8f, 1.6f), wave(q, col, .6f, 1.1f), sparks(q + up(.3f), col, 24, 1.5f, 2.6f, .045f), dust(q, 7, .3f, .5f);
    for (int j = 0; j < 2; j++) units[cine.id[j]].land = 0;
  }
  if (cine.t > cine.beat) act[cine.id[0]].glow = act[cine.id[1]].glow = 1.8f * expf(-(cine.t - cine.beat) * 2.2f);
}
static void sceneRemote(V3 col) {
  if (cine.n < 2) return;
  V3 a = who(0), b = who(1), d = b - a, n = norm({-d.z, 0, d.x});
  float sink = ease(seg(C_ORB - .05f, C_ORB + .5f)), f = seg(C_ORB + .42f, cine.beat - .42f), rise = ease(seg(cine.beat - .45f, cine.beat + .12f)), fe = ease(f);
  cine.shot = {mix3(a, b, fe) + up(.62f + .55f * hump(f)), 4.9f + clampf(len(d) * .32f, .4f, 2.2f) * hump(f), cine.side * (.45f - .55f * cine.t / cine.end), .36f + .08f * hump(f)};
  if (n.z < 0) n = n * -1;
  if (once(10, C_ORB + .5f)) settleReal();
  float open = seg(C_ORB - .35f, C_ORB) * (1 - seg(cine.beat + .1f, cine.beat + .5f)), down = sink * (1 - rise);
  for (int j = 0; j < 2; j++) {
    V3 u = who(j);
    Act& w = act[cine.id[j]];
    w.off.y = -1.55f * down, w.dis = .75f * down, w.tag = clampf(1 - down * 3, 0, 1), w.yaw = 5.f * down, w.glow = 1.f * open;
    decal(u + up(.012f), .92f, {0, 0, 0}, .95f * open, 9), decal(u + up(.015f), 1.05f, col, 1.2f * open, 14, 1, now * 1.6f * (j ? -1 : 1)), air(u + up(.05f), .72f, TEAM[cine.team], open, 13);
    streak(u, u + up(2.2f), col, .30f, .5f * open * (.4f + hump(sink) + hump(rise)));
    if (open > .3f && rnd() < .5f) spark(u + rotY({rnd(.2f, .75f), .02f, 0}, rnd(0, 2 * PI)), up(rnd(.6f, 1.9f)), col, rnd(.025f, .05f), rnd(.4f, .8f), 0);
    if (f > 0 && f < 1) { // 두 그림자가 엇갈려 날아간다
      V3 from = j ? b : a, to = j ? a : b, q = mix3(from, to, fe) + n * ((j ? -.75f : .75f) * hump(fe)) + up(.35f + 1.15f * hump(fe));
      glow(q, .62f, TEAM[cine.team], .9f), glow(q, .30f, col, 1.2f), glow(q, .12f, {1, 1, 1}, 1.2f);
      for (int k = 0; k < 2; k++) smoke(q + V3{rnd(-.1f, .1f), rnd(-.1f, .1f), rnd(-.1f, .1f)}, {rnd(-.2f, .2f), rnd(-.1f, .2f), rnd(-.2f, .2f)}, {.07f, .04f, .15f}, .20f, .22f, rnd(.35f, .7f), .6f);
      spark(q, {rnd(-.5f, .5f), rnd(-.3f, .5f), rnd(-.5f, .5f)}, col, rnd(.03f, .06f), rnd(.3f, .7f), 0);
    }
  }
  if (once(20, cine.beat)) {
    cine.shake = .05f;
    for (V3 q : (const V3[]){a, b}) wave(q, col, .8f, 1.6f), sparks(q + up(.3f), col, 26, 1.5f, 2.8f, .045f), dust(q, 6, .3f, .45f);
  }
}
static void sceneShock(V3 col) {
  Unit& u = units[cine.id[0]];
  V3 from = flat(u.from), to = flat(u.to), K = cine.n > 1 ? who(1) : from + V3{0, 0, .9f}, d = norm(from - K);
  float launch = C_ORB + .28f, q = seg(launch, cine.beat), L = len(to - from), high = clampf(1.1f + .32f * L, 1.4f, 3.f), p = cine.t / cine.end;
  V3 at = mix3(from, to, q * (1.25f - .25f * q));
  if (q >= 1) at = to;
  float y = hump(q) * high;
  cine.shot = {mix3(at, cine.t < launch ? (from + K) * .5f : at, 1) + up(.62f + y * .62f), 5.0f + 1.5f * hump(q), cine.side * (.62f - .60f * p), .34f};
  if (cine.n > 1) { // 때리는 쪽: 몸을 뒤로 당겼다가 내지른다
    float back = ease(seg(C_IN - .2f, launch - .05f)), hit = seg(launch - .05f, launch + .06f), rest = ease(seg(launch + .15f, launch + .6f));
    Act& c = act[cine.id[1]];
    c.off = d * ((-.20f * back + .50f * hit) * (1 - rest)), c.glow = 1.8f * back * (1 - rest), c.leanX = d.z * .35f * hit * (1 - rest), c.leanZ = -d.x * .35f * hit * (1 - rest);
    if (back > .2f && hit <= 0) glow(K + up(.7f) + d * .3f, .30f + .35f * back, col, .9f * back);
  }
  if (once(0, launch)) {
    cine.shake = .13f;
    V3 c = (from + K) * .5f;
    wave(c, col, .8f, 2.6f), wave(from, {1, .8f, .5f}, .5f, 1.5f), sparks(from + up(.5f), {1.f, .66f, .26f}, 60, 3.2f, 3.f, .055f), dust(from, 12, .3f, .6f);
  }
  Act& w = act[cine.id[0]];
  if (cine.t < cine.beat) {
    w.off = at - from + up(y), w.yaw = q * 5 * PI, w.leanX = d.z * .9f * hump(q) + .3f * sinf(q * 19) * hump(q), w.leanZ = -d.x * .9f * hump(q), w.glow = 1.2f * hump(q), w.tag = clampf(1 - q * 6, 0, 1) + clampf((q - .9f) * 10, 0, 1);
    if (q > 0) {
      V3 b = at + up(y + .5f);
      spark(b + V3{rnd(-.25f, .25f), rnd(-.4f, .4f), rnd(-.25f, .25f)}, {rnd(-.3f, .3f), rnd(-.2f, .3f), rnd(-.3f, .3f)}, col, rnd(.03f, .07f), rnd(.3f, .7f), 0);
      smoke(b + up(-.3f), {rnd(-.2f, .2f), rnd(-.1f, .2f), rnd(-.2f, .2f)}, {.11f, .085f, .17f}, .18f, .30f, rnd(.4f, .8f), .45f);
      glow(b, .7f, col, .35f * hump(q)), decal(to + up(.014f), .80f - .12f * q, col, 1.2f * q, 7); // 떨어질 자리
    }
  }
  if (once(20, cine.beat)) {
    u.t = 1, u.pos = u.from = u.to, u.land = 0, cine.shake = .17f;
    wave(to, col, .8f, 2.4f), wave(to, {1, .85f, .55f}, .5f, 1.4f), sparks(to + up(.1f), {1.f, .60f, .22f}, 54, 3.f, 2.8f, .05f), dust(to, 16, .32f, .65f);
  }
}
static void sceneSmoke() {
  float p = cine.t / cine.end, pour = seg(C_ORB - .1f, C_ORB + .2f) * (1 - seg(cine.end - .5f, cine.end - .1f));
  auto fog = [&](V3 at, float r) {
    float a = rnd(0, 2 * PI), h = rnd();
    smoke(at + V3{cosf(a) * r, .05f + h * .9f, sinf(a) * r}, {-sinf(a) * .75f - cosf(a) * .18f, rnd(.12f, .5f), cosf(a) * .75f - sinf(a) * .18f}, mix3({.13f, .11f, .22f}, {.36f, .34f, .50f}, rnd()), rnd(.22f, .38f), .34f, rnd(1.1f, 1.9f), .50f);
  };
  static float due = 0;
  if (cine.n > 1) { // 누구에게 씌웠는지 모르는 쪽: 진영 전체를 안개가 훑고 지나간다
    float x0 = 9, x1 = -9, z = 0;
    for (int j = 0; j < cine.n; j++) x0 = fminf(x0, who(j).x), x1 = fmaxf(x1, who(j).x), z += who(j).z / cine.n;
    float k = ease(p);
    cine.shot = {{mixf(x0 * .75f, x1 * .75f, k) * cine.side, .45f, z}, 6.6f - .5f * p, cine.side * (.35f - .5f * p), .38f};
    for (due += pour * 1.6f; due >= 1; due -= 1) fog(who((int)(rnd() * cine.n) % cine.n), rnd(.2f, .8f));
    for (int j = 0; j < cine.n; j++) act[cine.id[j]].ghost = .85f * hump(seg(C_ORB, cine.end + .4f));
    return;
  }
  V3 u = who(0);
  cine.shot = {u + up(.66f), 4.5f - .7f * p, cine.side * (.80f - 1.45f * p), .25f};
  for (due += pour * 1.1f; due >= 1; due -= 1) fog(u, rnd(.38f, .62f));
  act[cine.id[0]].glow = .7f * seg(C_ORB, C_ORB + .2f) * (1 - seg(cine.beat, cine.beat + .4f));
  for (int k = 0; k < 2; k++) air(u + up(.3f + .55f * k), .82f, CCOL[C_SMOKE], .5f * hump(seg(C_ORB + k * .15f, cine.beat + .2f)), 13, 1, k * 3.f);
  if (once(20, cine.beat)) wave(u, CCOL[C_SMOKE], .9f, 1.8f), dust(u, 14, .35f, .6f);
}
static void sceneTrack(V3 col) {
  V3 u = who(0);
  float p = cine.t / cine.end, q = seg(C_ORB - .30f, cine.beat), y = 3.6f * (1 - q * q * q), jolt = cine.t > cine.beat ? expf(-(cine.t - cine.beat) * 6.f) : 0;
  cine.shot = {u + up(.62f + .55f * (1 - ease(q))), 4.9f - .8f * p, cine.side * (.52f - .62f * p), .42f - .10f * p};
  if (cine.t < cine.beat && q > 0) {
    float r = mixf(1.6f, .68f, q);
    air(u + up(y + .03f), r, col, 1.6f, 10), air(u + up(y + .10f), r * .74f, col, .9f, 13, 1, now * 3);
    for (int k = 0; k < 6; k++) {
      V3 e = rotY({r * .74f, 0, 0}, k * PI / 3 + now * .8f);
      streak(u + e + up(y), u + e + up(y + .9f * q), col, .018f, .8f * q);
    }
    streak(u + up(.02f), u + up(y), col, .05f, .5f * q), decal(u + up(.014f), .7f, col, .7f * q, 8);
  }
  if (once(20, cine.beat)) cine.shake = .09f, wave(u, col, .8f, 2.f), wave(u, {1, 1, 1}, .4f, 1.1f), sparks(u + up(.1f), col, 46, 2.3f, 2.6f, .045f), units[cine.id[0]].land = 0;
  Act& w = act[cine.id[0]];
  w.leanX = .16f * jolt * sinf(now * 55), w.leanZ = .16f * jolt * cosf(now * 47), w.glow = 2.2f * jolt;
  if (cine.t > cine.beat) streak(u, u + up(2.4f), col, .22f, .6f * expf(-(cine.t - cine.beat) * 2.5f));
}
static void sceneBarrier(V3 col) {
  float p = cine.t / cine.end;
  cine.shot = {cine.mid + up(.50f), 5.7f - .8f * p, cine.side * (.62f - .60f * p), .26f + .10f * p};
  for (int j = 0; j < cine.nc; j++) {
    V3 q = cine.cell[j];
    float a0 = C_ORB + .1f + j * .34f, warn = seg(C_ORB - .4f, a0), after = cine.t > a0 ? expf(-(cine.t - a0) * 2.f) : 1;
    decal(q + up(.012f), .95f, col, 1.5f * warn * after, 14, 1, now * (j ? -1.2f : 1.2f)), decal(q + up(.016f), .9f, col, 1.1f * warn * after, 8);
    if (warn > .2f && cine.t < a0 && rnd() < .6f) spark(q + V3{rnd(-.4f, .4f), .02f, rnd(-.35f, .35f)}, up(rnd(.7f, 1.9f)), col, rnd(.025f, .05f), rnd(.3f, .6f), 0);
    if (once(j, a0)) cine.shake = .11f, sparks(q, col, 34, 2.f, 3.f, .05f), dust(q, 14, .35f, .65f), wave(q, col, .8f, 1.9f);
    if (cine.t > a0) streak(q, q + up(2.5f), col, .28f, .7f * after);
  }
}

/** 장면 한 걸음. stepUnits 보다 먼저 부른다 */
static void stepCine(float dt) {
  for (Act& q : act) q = Act();
  if (!cine.play) return void(cine.k = 0);
  busy = true;
  cine.t += dt;
  float back = cine.cut ? C_OUT * .6f : C_OUT;
  cine.k = cine.t < cine.end ? ease(cine.t / C_IN) : cine.peak * (1 - ease((cine.t - cine.end) / back));
  Shot was = cine.shot;
  cine.shake *= expf(-dt * 7.f);
  V3 col = CCOL[cine.kind];
  // 구슬: 주인공 위에 떠올라 빛나다가 터지며 스킬이 시작된다
  V3 f = cine.kind == C_SMOKE && cine.n > 1 ? cine.mid : cine.n ? cine.kind == C_SCAN || cine.kind == C_COMPARE || cine.kind == C_SWAP ? cine.mid : who(0) : cine.kind == C_LINE ? cine.cell[0] : cine.kind == C_ZONE ? cine.cell[0] : cine.mid;
  if (cine.kind == C_SHOCK && cine.n > 1) f = who(1);
  float pop = seg(.18f, .55f), dive = seg(C_ORB - .22f, C_ORB), stay = cine.kind == C_PIN && cine.t < cine.beat ? 1.f : 0.f;
  float oy = 1.78f + .05f * sinf(now * 3) - (stay > 0 ? 0 : .60f * dive * dive), os = .40f * pop * (1 + .5f * hump(pop)) * (stay > 0 ? .8f : 1 - .55f * dive);
  if (cine.t < C_ORB || stay > 0) {
    V3 o = f + up(oy);
    glow(o, os * 2.6f, col, .34f * pop + .9f * dive * dive * (1 - stay));
    if (orbTex) quad(o, os, {1, 1, 1}, fminf(1, pop * 2), 2, 0, (float)cine.kind);
    if (rnd() < .5f) spark(o + V3{rnd(-.4f, .4f), rnd(-.4f, .4f), rnd(-.2f, .2f)}, V3{rnd(-.2f, .2f), rnd(-.1f, .4f), 0}, col, rnd(.02f, .05f), rnd(.3f, .7f), 0);
  }
  if (cine.t < cine.end && once(39, C_ORB)) sparks(f + up(1.15f), col, 34, 2.2f, 1.6f, .045f), wave(f, col, .7f, 1.7f);
  float flash = cine.t > C_ORB ? expf(-(cine.t - C_ORB) * 9.f) : 0;
  glow(f + up(1.15f), 1.5f, mix3(col, {1, 1, 1}, .4f), 1.3f * flash);
  // 발밑의 마법진
  float circle = seg(.35f, .95f) * (1 - seg(cine.beat + .15f, cine.beat + .65f));
  if (cine.kind != C_LINE && cine.kind != C_BARRIER && cine.kind != C_REMOTE && cine.kind != C_ZONE && !(cine.kind == C_SMOKE && cine.n > 1))
    decal(f + up(.010f), cine.kind == C_SWAP ? 1.75f : 1.45f, col, .85f * circle, 14, ease(seg(.35f, .95f)), now * .55f);
  switch (cine.kind) {
    case C_SCAN: sceneScan(col); break;
    case C_LINE: sceneLine(col); break;
    case C_ZONE: sceneZone(col); break;
    case C_SONAR: sceneSonar(col); break;
    case C_COMPARE: sceneCompare(col); break;
    case C_CHAIN: sceneChain(col); break;
    case C_PIN: scenePin(col); break;
    case C_SWAP: sceneSwap(col); break;
    case C_REMOTE: sceneRemote(col); break;
    case C_SHOCK: sceneShock(col); break;
    case C_SMOKE: sceneSmoke(); break;
    case C_TRACK: sceneTrack(col); break;
    case C_BARRIER: sceneBarrier(col); break;
  }
  if (cine.kind != C_ZONE) cine.shot.at.y += .42f * (1 - ease(seg(C_ORB - .1f, C_ORB + .55f))); // 처음에는 떠오른 구슬이 보이게 조금 위를 본다
  if (cine.cut && cine.peak > 0) cine.shot = was;
  if (cine.t >= cine.beat) cine.freed = true;
  if (cine.t >= cine.end + back) cine = Cine();
}
