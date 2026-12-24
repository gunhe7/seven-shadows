// 구슬 스킬 장면: 카메라가 판 위로 날아 들어가 말을 가까이 잡고, 구슬마다 다른 움직임을 보여 준 뒤 제자리로 돌아온다.
// engine.cpp 가운데(장면 상태와 입자 도구 다음)에 끼워 넣는 파일이다.
//
// 흐름: cine_arm(정보를 받고 판의 변화를 붙잡아 둔다) -> cine_play(시작) -> 결과가 드러나는 순간(beat) -> 돌아오기 -> 끝.
// 비밀 정보는 게임 쪽(ui.js)이 걸러서 넘긴다. res / real 이 -1 이면 '모른다'이고, 그때의 장면은 어느 경우든 똑같다.
#pragma once

enum { C_SCAN, C_LINE, C_ZONE, C_SONAR, C_COMPARE, C_CHAIN, C_PIN, C_SWAP, C_REMOTE, C_SHOCK, C_SMOKE, C_TRACK, C_BARRIER, C_TRAPS, C_GUISE, C_SHIELD, C_MARCH, C_FINALE, C_SPRUNG, C_SLAY, C_KINDS };
static const V3 CCOL[C_KINDS] = {{.22f, .62f, 1.f}, {.20f, .95f, .92f}, {.32f, 1.f, .36f}, {1.f, .62f, .14f}, {.42f, .52f, 1.f}, {.20f, 1.f, .72f}, {1.f, .24f, .14f},
                                 {.52f, .36f, 1.f}, {.86f, .36f, 1.f}, {1.f, .50f, .12f}, {.62f, .66f, .92f}, {.35f, 1.f, .62f}, {.50f, .26f, 1.f},
                                 {.80f, 1.f, .16f}, {1.f, .46f, .76f}, {.46f, .86f, 1.f}, {1.f, .56f, .26f}, {1.f, .74f, .28f}, {1.f, .075f, .14f}, {1.f, .74f, .28f}};
constexpr float C_IN = .85f, C_ORB = .95f, C_OUT = .75f;
static const float CBEAT[C_KINDS] = {2.25f, 2.45f, 2.20f, 2.50f, 2.15f, 2.15f, 2.35f, 2.45f, 2.80f, 2.15f, 1.95f, 1.45f, 1.60f, 2.15f, 2.15f, 1.85f, 2.20f, 2.2f, 2.45f, 2.15f};
static const float CHOLD[C_KINDS] = {.85f, 1.05f, .85f, .85f, .90f, .85f, 1.05f, .65f, .60f, .70f, .90f, .90f, .75f, .95f, .95f, .85f, .60f, 3.8f, 1.05f, 1.55f}; // 결과를 보여 주는 시간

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
  int stars = 0;                                   // 마지막 장면: 드러낼 본체 수 (id 의 앞쪽). 나머지는 처형한 말
  float hit = 0, title = 0, lum = 1;               // 마지막 장면: 처형 순간, 큰 글씨가 나오는 순간, 화면 밝기
  bool cut = false, fired[96]{}; // cut = 건너뛰는 중: 카메라를 그 자리에서 바로 되돌린다
} cine;

static float ease(float x) { return x = clampf(x, 0, 1), x * x * x * (x * (x * 6 - 15) + 10); }
static float seg(float a, float b) { return clampf((cine.t - a) / (b - a), 0, 1); }
static float hump(float x) { return sinf(PI * clampf(x, 0, 1)); }
static bool once(int i, float at) { return cine.t >= at && !cine.fired[i] ? cine.fired[i] = true : false; }
static bool held() { return cine.on && !cine.freed; }
static V3 up(float y) { return {0, y, 0}; }
static V3 flat(V3 p) { return {p.x, 0, p.z}; }
/** 장면이 옮겨 줄 말인가: 충격파에 날아갈 말(함정이면 res = 1 이고 꿈쩍하지 않는다), 행군하는 말 */
static bool carried(int i) {
  if (cine.kind == C_SHOCK) return cine.res <= 0 && i == cine.id[0];
  if (cine.kind == C_MARCH)
    for (int j = 0; j < cine.n; j++)
      if (cine.id[j] == i) return true;
  return false;
}
/** 이 말이 장면에서 서 있는 자리. 장면이 옮겨 줄 말은 아직 떠나지 않은 자리 */
static V3 home(int i) { return flat(held() && carried(i) ? units[i].from : units[i].to); }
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
static void crownAt(V3 p, float size, float yaw, float tx = 0, float tz = 0);
static void dust(V3 p, int n, float r, float alpha) {
  for (int k = 0; k < n; k++) {
    float a = rnd(0, 2 * PI);
    smoke(p + V3{cosf(a) * r, .06f, sinf(a) * r}, {cosf(a) * rnd(.4f, 1.3f), rnd(.1f, .4f), sinf(a) * rnd(.4f, 1.3f)}, {.12f, .095f, .19f}, rnd(.14f, .26f), .42f, rnd(.6f, 1.2f), alpha);
  }
}
/** 결과가 드러나는 순간의 색: 있음 = 금색, 없음 = 식은 회청색, 모름 = 구슬 색 */
static V3 verdict() { return cine.res == 2 || (cine.res > 0 && cine.kind == C_TRAPS) ? TRAPC : cine.res > 0 ? V3{1.f, .74f, .26f} : cine.res == 0 ? V3{.34f, .40f, .58f} : CCOL[cine.kind]; }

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
  if (cine.kind == C_ZONE || cine.kind == C_TRAPS) return cine.nc && len(p - cine.cell[0]) < (cine.kind == C_ZONE ? 2.3f : 1.3f);
  return false;
}
/** 장면이 보여 줄 때까지 서 있어야 하는, 방금 사라진 말인가 (함정 장면은 함정과 함께 사라질 본체, 마지막 장면은 처형된 본체) */
static bool fallen(int i) {
  if (cine.on && cine.kind == C_SLAY) return i == cine.id[0];
  if (cine.on && cine.kind == C_SPRUNG) return i == cine.id[0] || (cine.n > 2 && i == cine.id[2]);
  return cine.play && cine.kind == C_FINALE && cine.real == 1 && i == cine.id[0];
}
constexpr float S_HIT = .95f; // 함정 장면: 처형하는 칼이 닿는 순간
constexpr float K_HIT = 1.02f, K_PAST = .92f; // 첫 본체 장면: 스쳐 지나가며 베는 순간, 베고 나서 멈춰 서는 자리 (맞은 말에서)
/** 상대가 숨긴 대상(연막 / 추적 표식 / 위장): 누구인지 모르므로 진영 전체가 주인공이다 */
static bool hidden() { return (cine.kind == C_SMOKE || cine.kind == C_TRACK || cine.kind == C_GUISE) && cine.n > 1; }
/** 이 말이 바라볼 쪽 (y축 각도). 때리는 말은 맞는 말을, 주인공은 카메라를 본다. 누구인지 모르는 장면에서는 아무도 움직이지 않는다 */
static float facing(int i) {
  float rest = ahead(units[i].team);
  bool crowd = hidden(), hit = cine.kind == C_SHOCK || cine.kind == C_SPRUNG || cine.kind == C_SLAY || (cine.kind == C_FINALE && cine.real == 1);
  if (!cine.play || cine.t >= cine.end || crowd) return rest;
  for (int j = 0; j < cine.n; j++) {
    if (cine.id[j] != i) continue;
    if (cine.kind == C_MARCH) { // 걷는 말은 가는 쪽을 본다
      V3 d = flat(units[i].to) - flat(units[i].from);
      return cine.t < C_ORB - .3f || cine.t > cine.beat ? rest : atan2f(d.x, d.z);
    }
    if (j != 1 || !hit) return 0;
    V3 d = (cine.kind == C_SHOCK && cine.res <= 0 ? flat(units[cine.id[0]].from) : who(0)) - who(1);
    return cine.t > (cine.kind == C_SHOCK ? cine.beat : cine.kind == C_SPRUNG ? S_HIT + .45f : cine.kind == C_SLAY ? cine.end : cine.hit + .45f) ? rest : atan2f(d.x, d.z);
  }
  return rest;
}
/** 카메라와 주인공 사이를 막고 선 말인가 */
static bool blocking(int i) {
  if (!cine.play || cine.k < .25f || starring(i)) return false;
  V3 c = flat(units[i].to) + up(.5f);
  if (len(c - eye) < 2.1f) return true;
  if (cine.kind == C_SLAY && cine.n > 1 && cine.t > .3f) { // 스쳐 지나가 멈춰 설 자리와, 쓰러지는 본체의 앞을 비운다
    V3 u = who(0), d = norm(u - who(1)), q = flat(units[i].to) - u;
    if (len(q - d * K_PAST) < .74f || (cine.t > K_HIT && len(q) < 1.9f && dot(norm(q), norm(flat(eye - u))) > .25f)) return true;
  }
  if (cine.kind == C_FINALE) { // 본체 둘레는 비운다: 앞과 옆에 선 말은 잠시 사라진다
    if (cine.t > cine.hit + .35f && len(c - eye) < 3.7f) return true;
    for (int j = 0; j < cine.stars; j++) {
      V3 d = flat(units[i].to) - who(j), e = norm(flat(eye - who(j)));
      if (cine.real != 1 && cine.t > cine.hit + .35f && dot(d, e) > .4f) return true; // 숨은 본체를 보여 줄 때는 카메라 앞을 모두 비운다
      if (cine.t > cine.hit + .35f && (len(d) < 1.8f || (len(d) < 3.2f && dot(d, e) > -.2f))) return true;
    }
  }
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
  if (cine.kind != C_ZONE && cine.kind != C_TRAPS)
    for (int j = 0; j < cine.nc; j++)
      if (between(cine.cell[j] + up(.5f))) return true;
  return false;
}
static float sweep();
/** 새로 생긴 스캔 흔적 / 장애물을 지금 보여 줘도 되는가 */
static bool markReady(V3 p) {
  if (!held()) return true;
  if (!cine.play) return false;
  if (cine.kind == C_LINE && cine.nc > 1) {
    V3 a = cine.cell[0], b = cine.cell[cine.nc - 1];
    return dot(p - a, norm(b - a)) < sweep() * (len(b - a) + 1.2f) - .95f;
  }
  if (cine.kind == C_ZONE || cine.kind == C_TRAPS) return cine.t > C_ORB + .1f + len(p - cine.cell[0]) * .28f;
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
// 마지막 장면의 시각 (초). src/sound.js 의 finaleSound 와 src/ui.js 가 같은 값을 쓴다
constexpr float F_HIT = 1.15f, F_BEAT[2] = {2.75f, 2.35f}, F_NEXT = 1.25f, F_TITLE = 1.55f, F_END = 2.6f; // F_BEAT[1] = 처형으로 끝난 판
static void armFinale() {
  bool kill = cine.real == 1;
  cine.stars = kill ? 1 : cine.n > 2 ? 2 : cine.n;
  cine.hit = kill ? F_HIT : .95f, cine.beat = F_BEAT[kill], cine.title = cine.beat + F_TITLE + (cine.stars > 1 ? F_NEXT : 0), cine.end = cine.title + F_END;
  for (int j = 0; j < cine.stars; j++) units[cine.id[j]].real = 0; // 드러나는 순간까지는 여느 말과 똑같이
  if (!kill) return;
  Unit& u = units[cine.id[0]];
  u.gone = false, u.dis = 0;
  for (Part& p : parts) p.life = 0; // 판에서 막 시작된 처형 불꽃은 장면이 다시 보여 준다
  for (Wave& w : waves) w.t = w.dur;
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
  if (cine.kind == C_FINALE) armFinale();
  if (cine.kind == C_SPRUNG || cine.kind == C_SLAY)
    for (int j = 0; j < cine.n; j++) // 다른 장면을 기다리는 사이 이미 무너지던 말도 장면이 처음부터 보여 준다
      if (fallen(cine.id[j])) units[cine.id[j]].gone = false, units[cine.id[j]].dis = 0;
  return 1;
}
/** 마지막 장면이 지나온 신호 수: 1 = 처형, 2 = 본체가 드러남, 3 = 두 번째 본체, 4 = 큰 글씨. 첫 본체 장면: 1 = 베는 순간, 2 = 산산조각 */
EXPORT(cine_cue) int cine_cue() {
  if (cine.play && cine.kind == C_SLAY) return cine.t >= cine.beat ? 2 : cine.t >= K_HIT;
  if (!cine.play || cine.kind != C_FINALE) return 0;
  return cine.t >= cine.title ? 4 : cine.stars > 1 && cine.t >= cine.beat + F_NEXT ? 3 : cine.t >= cine.beat ? 2 : cine.t >= cine.hit;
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
/** 라인 스캔의 구슬: 줄 위를 날며 빛의 막을 드리우고, 끝에서 가슴 높이로 내려와 줄 전체를 꿰뚫는 한 발을 쏜다 */
static float sweep() { return ease(seg(C_ORB - .1f, cine.beat - .12f)); }
static V3 scanner() {
  V3 a = cine.cell[0], b = cine.cell[cine.nc - 1], d = norm(b - a);
  float s = sweep(), L = len(b - a) + 1.2f, dive = ease(seg(cine.beat - .34f, cine.beat - .02f));
  return a + d * (s * L - .6f * ease(seg(.45f, C_ORB))) + d * (.35f * dive) + up(mixf(1.86f + .03f * sinf(now * 3), .64f, dive));
}
static void sceneLine(V3 col) {
  if (cine.nc < 2) return;
  V3 a = cine.cell[0], b = cine.cell[cine.nc - 1], d = norm(b - a), n = {-d.z, 0, d.x}, side = n.z < 0 ? n * -1 : n;
  float s = sweep(), L = len(b - a) + 1.2f, B = cine.beat, W = .50f, close = ease(seg(B - .30f, B - .08f));
  float lit = seg(C_ORB - .22f, C_ORB) * (1 - close), t = cine.t - B, wide = ease(seg(B - .30f, B + .40f));
  V3 o = scanner(), h = flat(a + d * (s * L - .6f)), hot = mix3(col, {1, 1, 1}, .45f), v = verdict(), start = a - d * .6f;
  V3 e = side * mixf(.80f, .90f, wide) - d * mixf(.60f, .42f, wide);
  cine.shot = {mix3(mix3(a, b, .10f + .80f * s), (a + b) * .5f, .62f * wide) + up(mixf(.84f, .52f, wide)), mixf(6.9f - .4f * s, clampf(4.6f + .42f * L, 6.6f, 9.2f), wide), atan2f(e.x, e.z), mixf(.40f, .34f, wide)};
  scan.a = {d.x, d.z, dot(h, d)}, scan.b = {dot(a, n), W, 0};
  scan.c = col * (.95f * lit), scan.d = mix3(col, v, seg(B, B + .15f)) * (.80f * seg(C_ORB - .1f, C_ORB + .1f) * (1 - seg(B + .15f, cine.end)));
  // 1) 바닥의 유도선 두 줄이 끝까지 먼저 달려간다
  float rail = 1 - powf(1 - seg(.42f, .84f), 3), rl = rail * L, ra = .85f * (1 - seg(B + .1f, B + .6f));
  for (int k = -1; k <= 1; k += 2) {
    V3 q = start + n * (W * k) + up(.028f);
    beam(q, q + d * rl, mix3(col, v, seg(B, B + .12f)), .046f, ra * seg(.42f, .5f), 1);
    if (rail > 0 && rail < 1) glow(q + d * rl, .17f, hot, 1.1f), spark(q + d * rl, d * rnd(-1.4f, -.2f) + up(rnd(.1f, .8f)), hot, rnd(.016f, .032f), rnd(.2f, .5f), -1.5f);
    for (V3 c : (const V3[]){q, q + d * L}) streak(c, c + up(.42f), col, .035f, .7f * ra * (dot(c - q, d) > .1f ? seg(.80f, .88f) : seg(.42f, .5f)));
  }
  // 2) 구슬에서 드리운 빛의 막이 줄을 훑는다
  if (lit > 0) {
    beam(o - up(.25f), h + up(.012f), col, W, 1.05f * lit, 3);
    float buzz = .85f + .15f * sinf(now * 61);
    glow(o - up(.26f), .24f, col, .8f * lit * buzz), glow(o - up(.27f), .10f, {1, 1, 1}, 1.4f * lit * buzz);
    streak(o - up(.26f) - camRight * .8f, o - up(.26f) + camRight * .8f, hot, .022f, .40f * lit * buzz);
    decal(h + up(.016f), .95f, col, .34f * lit, 8);
    for (int k = -1; k <= 1; k += 2) glow(h + n * (W * k) + up(.03f), .12f, hot, .9f * lit * buzz); // 막의 두 모서리가 바닥에 닿은 점
    if (rnd() < .75f) spark(h + n * rnd(-W, W) + up(rnd(0, 1.2f)), d * rnd(-1.1f, -.2f) + up(rnd(0, .6f)), hot, rnd(.012f, .028f), rnd(.3f, .8f), -.4f);
  }
  float ring = seg(.5f, .8f) * (1 - seg(B + .25f, B + .6f)); // 구슬을 감싸고 도는 고리
  air(o, .50f, col, 1.1f * ring, 13, 1, now * 5), air(o - up(.10f), .37f, hot, .7f * ring, 13, 1, -now * 7);
  // 3) 말을 지나는 순간
  for (int i = 0; i < MAXU; i++) {
    if (!units[i].used || units[i].gone || lineOff(flat(units[i].to)) > .55f) continue;
    V3 u = flat(units[i].to);
    float x = dot(u - h, d), after = t > 0 ? expf(-t * 2.f) : 0;
    act[i].glow = .9f * expf(-x * x * 6.f) * lit + (cine.res != 0 ? 1.5f : .35f) * after;
    if (x < .05f && lit > .5f && once(i, 0)) wave(u, col, .45f, .85f), sparks(u + up(.9f), hot, 7, 1.f, 1.4f, .024f);
    if (t > 0) for (int k = -1; k <= 1; k += 2) glow(u + d * (.30f * k) + up(.64f), .22f, v, .6f * after); // 광선이 드나드는 자리
  }
  // 4) 판정: 끝에서 되쏜 굵은 광선이 줄 전체를 꿰뚫는다
  float charge = seg(B - .34f, B);
  if (t < 0 && charge > 0) {
    glow(o, .25f + .75f * charge, col, .9f * charge * charge), glow(o, .22f * charge, {1, 1, 1}, 1.6f * charge);
    for (int k = 0; k < 2; k++) { V3 r = norm(V3{rnd(-1, 1), rnd(-.4f, 1), rnd(-1, 1)}) * rnd(.6f, 1.1f); spark(o + r, r * -3.2f, hot, rnd(.016f, .034f), .26f, 0); }
  }
  if (t >= 0) {
    float run = 1 - powf(1 - clampf(t / .13f, 0, 1), 2), gone = 1 - ease(seg(B + .22f, cine.end + .1f)), kick = expf(-t * 7.f), big = cine.res == 0 ? .72f : 1.f;
    V3 tip = o - d * (run * (L + .9f));
    beam(o, tip, v, (.21f + .15f * kick) * big * (.45f + .55f * gone), (.50f + .55f * kick) * gone, 0);
    glow(o, .50f + .4f * kick, v, (.55f + .8f * kick) * gone), glow(o - d * .30f, .16f, {1, 1, 1}, 1.1f * gone);
    streak(o - camRight * 1.5f, o + camRight * 1.5f, v, .034f, (.35f + .9f * kick) * gone);
    if (run < 1) glow(tip, .5f, {1, 1, 1}, 1.f);
   if (gone > .15f) for (int k = 0; k < 2; k++) spark(mix3(o, tip, rnd()) + up(rnd(-.08f, .08f)), {rnd(-.35f, .35f), rnd(-.15f, .55f), rnd(-.35f, .35f)}, v, rnd(.012f, .030f), rnd(.4f, .9f), -.3f);
  }
  if (once(36, B)) {
    cine.shake = cine.res == 0 ? .04f : .08f;
    wave(o, v, .7f, 1.8f), wave(start, v, .8f, 1.6f), sparks(start + up(.6f), v, cine.res == 0 ? 10 : 30, 2.f, 1.8f, .036f);
    for (int j = 0; j < cine.nc; j++) sparks(cine.cell[j] + up(.6f), v, cine.res == 0 ? 2 : 6, 1.f, 1.6f, .030f);
  }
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
/** 함정 탐지: 일곱 칸을 둘러싼 거대한 쇠이빨이 땅에서 솟는다. 함정이 있으면 덥석 물고, 없으면 녹슬어 부서진다 */
static void sceneTraps(V3 col) {
  V3 c = cine.cell[0], v = verdict();
  float p = cine.t / cine.end, a = cine.t - C_ORB, t = cine.t - cine.beat, rise = ease(seg(C_ORB - .05f, C_ORB + .55f)), quit = ease(seg(cine.end - .25f, cine.end + .3f));
  cine.shot = {c + up(.40f), 7.0f - 1.1f * p, cine.side * (.85f - 1.15f * p), .66f - .20f * p};
  float shut = t < 0 ? 0 : cine.res > 0 ? 1 - powf(1 - clampf(t / .13f, 0, 1), 3) : cine.res == 0 ? 0 : .45f * ease(clampf(t / .5f, 0, 1)), shiver = seg(cine.beat - .5f, cine.beat) * (t < 0) * .05f * sinf(now * 63);
  float gone = cine.res == 0 && t > 0 ? 1.2f * clampf(t / .75f, 0, 1) : 0;
  fangs(c, 1.60f - .12f * shut, 14, .92f, rise * (1 - quit), .80f + shiver - (cine.res > 0 ? 1.32f : 1.f) * shut, .30f + .5f * hump(seg(C_ORB, cine.beat)) + (cine.res > 0 ? 1.1f * expf(-fmaxf(0, t) * 1.2f) * (t > 0) : 0), gone, .1f);
  decal(c + up(.013f), 2.0f, t > 0 ? v : col, 1.0f * seg(C_ORB - .4f, C_ORB + .1f) * (1 - quit), 14, ease(seg(C_ORB - .4f, C_ORB + .3f)), now * .5f);
  if (once(30, C_ORB)) wave(c, col, .9f, 2.6f), sparks(c + up(.3f), col, 30, 2.2f, 2.2f, .045f), cine.shake = .06f;
  for (int k = 0; k < 14; k++) // 솟는 이빨마다 흙먼지
    if (once(50 + k, C_ORB + .02f + (k % 5) * .06f)) dust(c + rotY({0, 0, 1.6f}, 2 * PI * k / 14), 3, .14f, .5f);
  for (int j = 0; j < cine.nc; j++) {
    V3 q = cine.cell[j];
    float s = (a - .15f - len(q - c) * .22f) / .7f;
    if (s > 0 && s < 1) streak(q, q + up(.4f + .8f * hump(s)), col, .13f, .8f * (1 - s)), decal(q + up(.015f), .72f, col, 1.f * (1 - s), 8);
    if (t > 0 && cine.res > 0) streak(q, q + up(1.2f), v, .12f, .7f * expf(-t * 2.4f));
  }
  for (int k = 0; k < 2; k++) { // 땅속을 더듬는 물결
    float r = fmodf(fmaxf(0, a) * 1.1f + k * .5f, 1.f);
    if (a > .1f && t < 0) decal(c + up(.017f), 1.7f * r / .93f, col, .9f * (1 - r), 15);
  }
  for (int i = 0; i < MAXU; i++)
    if (units[i].used && !units[i].gone && starring(i)) act[i].glow = .7f * hump(clampf((a - len(flat(units[i].to) - c) * .22f) / .7f, 0, 1)) + (t > 0 && cine.res != 0 ? 1.3f * expf(-t * 2.f) : 0);
  if (once(31, cine.beat)) {
    wave(c, v, .9f, 2.8f), sparks(c + up(.6f), v, cine.res == 0 ? 10 : 60, 2.6f, 2.6f, .05f);
    if (cine.res > 0) cine.shake = .17f, wave(c, {1, .8f, .7f}, .5f, 1.8f), dust(c, 16, 1.3f, .6f);
    if (cine.res == 0) dust(c, 14, 1.5f, .5f);
  }
}
/** 말을 감싼 둥근 보호막. k = 펼쳐진 정도, lit = 번쩍임 */
static void bubble(V3 at, float k, float lit, float seed) {
  V3 c = at + up(.56f), d = norm(eye - c);
  float grow = k * (1 + .18f * sinf(PI * clampf(k, 0, 1)));
  quad(c + d * .50f, .74f * grow, {.36f, .78f, 1.f}, (.95f + 1.6f * lit) * k, 7, 0, seed);
  decal(flat(at) + up(.0125f), .80f * grow, {.36f, .78f, 1.f}, (.75f + lit) * k, 15), decal(flat(at) + up(.012f), .86f * grow, {.20f, .50f, 1.f}, .40f * k, 8);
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
  if (cine.res == 2) { // 함정: 쇠이빨이 말을 에워싸며 드러난다
    float snap = 1 - powf(1 - clampf((cine.t - cine.beat) / .14f, 0, 1), 3), hold = 1 - ease(seg(cine.end, cine.end + .45f));
    fangs(u, .62f, 10, .62f, seg(cine.beat - .12f, cine.beat + .02f) * hold, .85f - 1.15f * snap, 1.0f, 0, .2f);
    q.glow += .7f * show, streak(u, u + up(3.4f), TRAPC, .36f, .42f * show), decal(u + up(.015f), 1.05f, TRAPC, 1.2f * show, 14, 1, now * .5f);
    if (once(21, cine.beat + .1f)) cine.shake = .12f, dust(u, 12, .5f, .6f);
  }
  if (cine.res == 1) q.gold = show, q.glow += 1.2f * show, streak(u, u + up(3.4f), verdict(), .40f, .50f * show), decal(u + up(.015f), 1.0f, verdict(), show, 5);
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
      w.off = q - who(j), w.yaw = 6 * PI * s, w.glow = 1.1f * h, w.tag = tag, w.dis = .40f * h * h, w.leanX = .25f * h;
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
/** 충격파를 맞은 말이 함정이었다: 꿈쩍도 하지 않고, 숨어 있던 쇠이빨이 솟아 정체를 드러낸다 */
static void sceneStuck(V3 col) {
  V3 u = who(0), K = cine.n > 1 ? who(1) : u + V3{0, 0, .9f}, d = norm(u - K);
  float launch = C_ORB + .28f, p = cine.t / cine.end, t = cine.t - launch, B = cine.beat, snap = seg(B - .10f, B + .04f), quit = ease(seg(cine.end, cine.end + .4f));
  cine.shot = {mix3((u + K) * .5f, u, ease(seg(launch, B))) + up(.60f), 5.0f - 1.2f * ease(seg(launch, B)), cine.side * (.62f - .75f * p), .30f - .06f * p};
  if (cine.n > 1) {
    float back = ease(seg(C_IN - .2f, launch - .05f)), hit = seg(launch - .05f, launch + .06f), rest = ease(seg(launch + .12f, launch + .55f)), rec = hump(seg(launch + .06f, launch + .55f));
    Act& c = act[cine.id[1]];
    c.off = d * ((-.20f * back + .50f * hit) * (1 - rest) - .16f * rec), c.glow = 1.8f * back * (1 - rest), c.leanX = d.z * (.35f * hit * (1 - rest) - .3f * rec), c.leanZ = -d.x * (.35f * hit * (1 - rest) - .3f * rec); // 되튕겨 비틀거린다
    if (back > .2f && hit <= 0) glow(K + up(.7f) + d * .3f, .30f + .35f * back, col, .9f * back);
  }
  Act& w = act[cine.id[0]];
  float jolt = t > 0 ? expf(-t * 5.f) : 0;
  w.leanX = d.z * .26f * jolt * cosf(t * 26), w.leanZ = -d.x * .26f * jolt * cosf(t * 26), w.glow = 1.4f * jolt + 1.0f * snap * (1 - quit);
  if (once(0, launch)) cine.shake = .15f, wave((u + K) * .5f, col, .8f, 2.6f), wave(u, {1, .8f, .5f}, .5f, 1.5f), sparks(u + up(.5f) - d * .3f, {1.f, .66f, .26f}, 64, 3.f, 2.6f, .05f), dust(u, 14, .3f, .6f);
  // 밀리는 대신 땅이 갈라지고 이빨이 솟는다
  float rise = ease(seg(launch + .18f, B - .12f));
  fangs(u, .66f, 11, .66f, rise * (1 - quit), .95f - 1.25f * snap + .04f * (1 - snap) * sinf(now * 57), .35f + .9f * snap, 0, .15f);
  decal(u + up(.014f), 1.25f, TRAPC, 1.2f * rise * (1 - quit), 14, rise, now * .45f);
  for (int k = 0; k < 5; k++) { // 말을 땅에 묶은 사슬빛
    V3 g = u + rotY({.95f, .02f, 0}, k * 2 * PI / 5 + .3f);
    if (rise > .1f) bolt(g, u + up(.55f), TRAPC, .020f, .75f * rise * (1 - snap), k);
  }
  if (once(20, B)) cine.shake = .16f, wave(u, TRAPC, .9f, 2.6f), wave(u, {1, .75f, .7f}, .45f, 1.5f), sparks(u + up(.5f), TRAPC, 58, 2.6f, 2.8f, .05f), dust(u, 14, .5f, .65f);
  if (cine.t > B) streak(u, u + up(3.0f), TRAPC, .34f, .55f * expf(-(cine.t - B) * 1.8f));
}
static void sceneShock(V3 col) {
  if (cine.res > 0) return sceneStuck(col);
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
    w.off = at - from + up(y), w.yaw = q * 4 * PI, w.leanX = d.z * .9f * hump(q) + .3f * sinf(q * 19) * hump(q), w.leanZ = -d.x * .9f * hump(q), w.glow = 1.2f * hump(q), w.tag = clampf(1 - q * 6, 0, 1) + clampf((q - .9f) * 10, 0, 1);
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
/** 위장: 금빛 비단이 발끝부터 감아올라 분신을 본체처럼 물들이고, 가짜 금관이 내려앉는다 */
static void sceneGuise(V3 col) {
  float p = cine.t / cine.end;
  V3 gold = {1.f, .72f, .26f};
  auto drape = [&](int i, V3 u, float s, float k) { // s = 감아올린 정도
    if (s <= 0 || s >= 1) return;
    float y = 1.30f * s;
    air(u + up(y), .62f - .14f * s, gold, 1.3f * hump(s) * k, 13, 1, now * 3), air(u + up(fmaxf(0, y - .13f)), .64f - .14f * s, col, .9f * hump(s) * k, 13, 1, -now * 3);
    for (int m = 0; m < 5; m++) { // 비단 자락
      V3 e = u + rotY({.52f - .10f * s, 0, 0}, now * 2.6f + m * 2 * PI / 5);
      streak(e + up(fmaxf(0, y - .55f)), e + up(y), mix3(gold, col, m * .22f), .05f, .75f * hump(s) * k);
    }
    if (rnd() < .6f * k) spark(u + rotY({.5f, y, 0}, rnd(0, 2 * PI)), {rnd(-.1f, .1f), rnd(.1f, .6f), rnd(-.1f, .1f)}, rnd() < .5f ? gold : col, rnd(.015f, .035f), rnd(.3f, .8f), 0);
  };
  if (cine.n > 1) { // 어느 말인지 모르는 쪽: 모든 말이 차례로 똑같이 금빛으로 물들었다가 돌아온다
    float x0 = 9, x1 = -9, z = 0, k = ease(p);
    for (int j = 0; j < cine.n; j++) x0 = fminf(x0, who(j).x), x1 = fmaxf(x1, who(j).x), z += who(j).z / cine.n;
    cine.shot = {{mixf(x0 * .55f, x1 * .55f, k) * cine.side, .45f, z}, 6.9f - .5f * p, cine.side * (.32f - .46f * p), .40f};
    for (int j = 0; j < cine.n; j++) {
      float far = (who(j).x * cine.side - x0) / fmaxf(1, x1 - x0), s = seg(C_ORB + .55f * fabsf(far), C_ORB + .55f * fabsf(far) + .75f), lit = hump(seg(C_ORB + .55f * fabsf(far) + .3f, C_ORB + .55f * fabsf(far) + 1.5f));
      drape(cine.id[j], who(j), s, .55f), act[cine.id[j]].gold = .85f * lit, act[cine.id[j]].glow = .5f * lit;
    }
    return;
  }
  V3 u = who(0);
  float s = seg(C_ORB, cine.beat - .1f), lit = ease(seg(C_ORB + .3f, cine.beat)), t = cine.t - cine.beat, out = ease(seg(cine.end - .30f, cine.end + .15f));
  cine.shot = {u + up(.74f), 4.4f - .6f * p, cine.side * (.75f - 1.30f * p), .22f};
  Act& q = act[cine.id[0]];
  drape(cine.id[0], u, s, 1), drape(cine.id[0], u, seg(C_ORB + .35f, cine.beat + .2f), .7f);
  q.gold = lit * (1 - out), q.glow = .9f * hump(s) + 1.6f * (t > 0 ? expf(-t * 2.5f) : 0), q.yaw = 2 * PI * ease(s);
  float down = seg(cine.beat - .55f, cine.beat + .05f);
  if (down > 0 && nC < 2) { // 가짜 금관: 내려앉는 순간 번쩍이고, 자세히 보면 일렁인다
    float y = mixf(2.7f, 1.33f, 1 - powf(1 - down, 3)), dis = t > .25f ? .22f + .16f * sinf(now * 9) * sinf(now * 23) + 1.1f * out : 0;
    crownAt(u + up(y), 1.05f, now * .8f), instC[nC - 1].a[2] = fmaxf(0, dis);
  }
  if (once(20, cine.beat)) cine.shake = .05f, wave(u, gold, .8f, 1.8f), wave(u, col, .6f, 1.2f), sparks(u + up(1.3f), gold, 34, 1.3f, 1.6f, .04f), sparks(u + up(.5f), col, 18, 1.4f, 2.4f, .04f);
  if (t > 0) streak(u, u + up(2.9f), gold, .30f, .45f * expf(-t * 1.8f));
}
/** 보호막: 사방에서 날아든 빛 조각이 말을 둘러 육각 막을 짜 올린다 */
static void sceneShield(V3 col) {
  V3 u = who(0), c = u + up(.56f);
  float p = cine.t / cine.end, B = cine.beat, t = cine.t - B, knit = ease(seg(C_ORB + .15f, B));
  cine.shot = {u + up(.60f), 4.7f - .6f * p, cine.side * (.70f - 1.10f * p), .26f};
  Act& q = act[cine.id[0]];
  q.off.y = .05f * hump(seg(C_ORB, B)), q.glow = .9f * hump(seg(C_ORB, B)) + 1.3f * (t > 0 ? expf(-t * 3.f) : 0);
  for (int k = 0; k < 22; k++) { // 날아드는 조각
    float a0 = C_ORB - .25f + k * .035f, s = seg(a0, a0 + .48f);
    if (s <= 0 || s >= 1) continue;
    V3 d = norm(V3{hashf(k * 5 + 1), .15f + .85f * fabsf(hashf(k * 5 + 2)), hashf(k * 5 + 3)}), e = c + rotY(d, (1 - s) * 2.2f) * mixf(2.6f, .74f, ease(s));
    streak(e, e + rotY(d, (1 - s) * 2.2f + .35f) * .34f, col, .035f, 1.1f * hump(s)), glow(e, .13f, {1, 1, 1}, .9f * s);
    if (once(40 + k, a0 + .46f)) sparks(e, col, 3, .7f, .8f, .022f);
  }
  for (int k = 0; k < 4; k++) { // 위로 짜 올라가는 고리
    float h = fmodf(knit * 1.6f + k * .25f, 1.f), r = .74f * sqrtf(fmaxf(.02f, 1 - (h * 1.5f - .75f) * (h * 1.5f - .75f)));
    if (cine.t > C_ORB && t < 0) air(u + up(.05f + 1.15f * h), r / .86f, col, .8f * hump(h) * knit, 13, 1, now * 2 + k);
  }
  if (t < 0) { if (knit > .02f) bubble(u, knit, .15f, units[cine.id[0]].phase); }
  if (once(20, B)) {
    units[cine.id[0]].guard = 1, cine.shake = .08f;
    wave(u, col, .8f, 2.3f), wave(u, {1, 1, 1}, .4f, 1.3f), sparks(c, col, 44, 2.2f, 2.f, .04f);
  }
  if (t > 0) glow(c, 1.3f, col, .9f * expf(-t * 5.f)), streak(u, u + up(2.8f), col, .32f, .5f * expf(-t * 2.2f)), air(u + up(.56f), .9f + 1.1f * clampf(t / .5f, 0, 1), col, 1.2f * (1 - clampf(t / .5f, 0, 1)), 15);
}
/** 행군: 고른 말들이 차례로 두 걸음에 한 칸씩 나아간다 */
static void sceneMarch(V3 col) {
  float p = cine.t / cine.end;
  V3 m{};
  for (int j = 0; j < cine.n; j++) m = m + (flat(units[cine.id[j]].from) + flat(units[cine.id[j]].to)) * (.5f / cine.n);
  if (cine.t < cine.beat) cine.cell[0] = m; // 자리를 옮긴 뒤에도 같은 곳을 본다
  cine.shot = {cine.cell[0] + up(.45f), clampf(4.7f + 1.75f * cine.spread, 4.9f, 12.f) * (1 - .08f * p), cine.side * (.60f - .70f * p), .42f};
  for (int j = 0; j < cine.n && cine.t < cine.beat; j++) {
    Unit& w = units[cine.id[j]];
    V3 a = flat(w.from), b = flat(w.to), d = norm(b - a);
    float a0 = C_ORB + .02f + j * .24f, s = seg(a0, a0 + .56f), e = s * s * (3 - 2 * s), step = fabsf(sinf(2 * PI * s)), way = seg(C_ORB - .35f + j * .12f, C_ORB + j * .12f), done = seg(a0 + .5f, a0 + .8f);
    Act& q = act[cine.id[j]];
    q.off = (b - a) * e + up(.17f * step), q.leanX = d.z * .34f * hump(s), q.leanZ = -d.x * .34f * hump(s), q.glow = .5f * way * (1 - done) + .8f * hump(s);
    beam(a + up(.03f), a + (b - a) * way + up(.03f), col, .060f, .95f * way * (1 - done), 1); // 나아갈 길
    decal(b + up(.014f), .66f, col, 1.f * way * (1 - done), 13, 1, now), streak(b, b + up(1.5f), col, .16f, .32f * way * (1 - done));
    for (int k = 0; k < 2; k++)
      if (once(j * 2 + k, a0 + .28f * (k + 1))) dust(mix3(a, b, .5f * (k + 1)), 6, .22f, .55f), wave(mix3(a, b, .5f * (k + 1)), col, .45f, k ? 1.3f : .8f), cine.shake = fmaxf(cine.shake, k ? .055f : .03f), sparks(mix3(a, b, .5f * (k + 1)) + up(.05f), {1.f, .70f, .34f}, k ? 14 : 5, 1.3f, 1.4f, .03f);
  }
  if (once(20, cine.beat))
    for (int j = 0; j < cine.n; j++) {
      Unit& w = units[cine.id[j]];
      w.t = 1, w.pos = w.from = w.to, w.land = 9, wave(w.to, TEAM[cine.team], .7f, 1.4f);
    }
}
static void sceneTrack(V3 col) {
  float p = cine.t / cine.end, q = seg(C_ORB - .30f, cine.beat);
  if (cine.n > 1) { // 누구에게 붙었는지 모르는 쪽: 모든 말 위로 똑같은 조준 고리가 내려왔다가 함께 사라진다
    float x0 = 9, x1 = -9, z = 0, k = ease(p), fade = cine.t > cine.beat ? expf(-(cine.t - cine.beat) * 5.f) : 1;
    for (int j = 0; j < cine.n; j++) x0 = fminf(x0, who(j).x), x1 = fmaxf(x1, who(j).x), z += who(j).z / cine.n;
    cine.shot = {{mixf(x0 * .45f, x1 * .45f, k) * cine.side, .45f, z}, 7.0f - .5f * p, cine.side * (.30f - .42f * p), .42f};
    for (int j = 0; j < cine.n && q > 0; j++) {
      V3 u = who(j);
      float y = 2.4f * (1 - q * q * q);
      air(u + up(y + .03f), mixf(1.2f, .66f, q), col, 1.3f * fade * q, 10), decal(u + up(.014f), .7f, col, .7f * q * fade, 8, 1, now * .8f);
      streak(u + up(.02f), u + up(y + .25f), col, .04f, .45f * q * fade);
      act[cine.id[j]].glow = .55f * fade * q;
    }
    if (once(20, cine.beat)) cine.shake = .05f;
    return;
  }
  V3 u = who(0);
  float y = 3.6f * (1 - q * q * q), jolt = cine.t > cine.beat ? expf(-(cine.t - cine.beat) * 6.f) : 0;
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

// ---------------------------------------------------------------- 마지막 장면: 본체가 드러나고 승패가 갈린다
/** 승자가 보면 금빛, 패자가 보면 핏빛 */
static V3 fate() { return cine.res ? V3{1.f, .74f, .28f} : V3{1.f, .13f, .09f}; }
static void crownAt(V3 p, float size, float yaw, float tx, float tz) {
  if (nC < 2 && size > .01f) instC[nC++] = {{p.x, p.y - .11f * size, p.z, size}, {cine.res ? 0.f : 1.f, cine.res ? 1.f : 0.f, 0, .3f}, {0, 0, 0, 0}, {yaw, 1, .13f + tx, tz}};
}
/** 본체 하나가 드러나는 순간과 그 뒤. b = 드러나는 시각 */
static void unveil(int j, float b) {
  int i = cine.id[j];
  bool kill = cine.real == 1;
  V3 u = who(j), col = fate(), gold = {1.f, .74f, .28f};
  Act& q = act[i];
  float t = cine.t, charge = seg(b - 1.05f, b), lift = ease(seg(b - .8f, b)), after = t > b ? t - b : 0, lit = seg(b - .06f, b + .14f), end = seg(cine.end, cine.end + .45f);
  float fall = kill ? seg(cine.title - .15f, cine.title + 1.05f) : 0; // 처형된 본체는 큰 글씨와 함께 무너진다
  float tall = !kill && !cine.res ? ease(seg(cine.title - .4f, cine.title + .9f)) : 0; // 못 찾은 상대 본체: 비웃듯 커진다
  q.off.y = (.26f * lift + .10f * tall) * (1 - ease(end)) - .25f * fall * fall, q.yaw = 2 * PI * ease(seg(b - .95f, b + .25f)) + .10f * sinf(after * 1.3f), q.glow = 1.6f * charge * charge * (1 - lit) + .30f * lit * (1 - fall) * (1 - end);
  q.gold = cine.res || kill ? lit : 0, q.size = 1 + .24f * tall * (1 - ease(end)), q.leanX = .10f * tall * (1 - end);
  if (charge > 0 && charge < 1) q.leanZ = .05f * charge * sinf(now * 57), q.leanX += .05f * charge * cosf(now * 49);
  V3 c = u + up(q.off.y), chest = c + up(.62f);
  // 껍데기가 갈라지며 새어 나오는 빛
  for (int k = 0; k < 11 && t < b + .5f; k++) {
    float a0 = b - .95f + k * .075f, g = seg(a0, a0 + .30f) * (1 - seg(b, b + .45f));
    V3 d = norm(V3{hashf(k * 7 + 1), .25f + .75f * hashf(k * 7 + 2), hashf(k * 7 + 3)});
    streak(chest + d * .12f, chest + d * (.5f + 1.5f * g + 2.f * seg(b - .1f, b + .3f)), mix3(col, {1, 1, 1}, .25f), .05f + .03f * g, .85f * g);
  }
  if (charge > .25f && charge < 1 && rnd() < .55f) bolt(u + rotY({rnd(.7f, 1.25f), .02f, 0}, rnd(0, 2 * PI)), chest + V3{rnd(-.15f, .15f), rnd(-.3f, .3f), rnd(-.1f, .15f)}, col, .020f, .8f * charge, (int)(rnd() * 90));
  for (int k = 0; k < 3; k++) { // 발밑에서 솟아 조여 드는 고리
    float s = clampf(seg(b - .95f + k * .16f, b - .15f + k * .05f), 0, 1);
    air(u + up(.10f + (.45f + .42f * k) * ease(s)), mixf(1.7f, .70f - .05f * k, ease(s)), col, 1.1f * hump(s), 13, 1, now * (k & 1 ? -2.f : 2.f));
  }
  decal(u + up(.012f), 1.95f, col, .95f * seg(b - 1.f, b - .5f) * (1 - end) * (1 - .4f * fall), 14, ease(seg(b - 1.f, b - .2f)), now * .35f);
  glow(chest, .9f + .5f * charge, col, .55f * charge * charge * (1 - lit));
  if (once(20 + j, b)) {
    cine.shake = .13f;
    wave(u, V3{1, .95f, .8f} * .5f, .5f, 1.6f), wave(u, col * .40f, .9f, 2.9f), wave(u, col * .16f, 1.5f, 4.4f);
    sparks(chest, mix3(col, {1, 1, 1}, .2f), 84, 3.1f, 3.6f, .055f), dust(u, 22, .45f, .6f);
  }
  if (t > b) {
    float hold = (1 - fall) * (1 - end), flash = expf(-after * 6);
    glow(chest, 2.1f, {1.f, .88f, .66f}, 1.1f * flash);
    V3 far = u - norm(flat(eye - u)) * .42f; // 하늘까지 닿는 기둥: 말 뒤에 세워 몸을 덮지 않는다
    streak(far, far + up(7.f), col, .95f, .42f * hold + .8f * flash), streak(far, far + up(7.f), mix3(col, {1, 1, 1}, .45f), .30f, .50f * hold + flash);
    decal(u + up(.016f), 1.05f, gold, .55f * hold, 5);
    if (rnd() < .75f * hold) spark(u + rotY({rnd(.15f, .8f), rnd(0, .3f), 0}, rnd(0, 2 * PI)), {rnd(-.08f, .08f), rnd(.5f, 1.5f), rnd(-.08f, .08f)}, col, rnd(.018f, .045f), rnd(.9f, 1.8f), 0);
  }
  // 금관: 하늘에서 내려와 머리 위에 멈춘다
  float down = seg(b - .30f, b + .42f), y0 = 1.33f + .10f * tall;
  if (down > 0) {
    float y = mixf(3.6f, y0 * q.size, 1 - (1 - down) * (1 - down) * (1 - down)) + q.off.y + .018f * sinf(now * 2), size = 1.08f;
    if (fall > 0 && cine.res) y = mixf(y, 1.02f, ease(fall)), size += .55f * ease(fall); // 승자: 전리품으로 남는다
    if (fall > 0 && !cine.res) { // 패자: 굴러떨어진다
      float s = cine.t - cine.title + .15f, g = 1.55f - 2.6f * s * s;
      V3 o = {cine.side * .34f * fminf(s, 1.1f), 0, .55f * fminf(s, 1.1f)};
      if (g < .10f) g = .10f + .16f * fabsf(sinf((s - .75f) * 7)) * expf(-(s - .75f) * 4);
      crownAt(u + o + up(g), size * (1 - end), now * .1f + fminf(s, 1.f) * 2, fminf(s * 1.9f, 1.25f), cine.side * -.5f * fminf(s, .8f));
      if (once(30, cine.title + .60f)) sparks(u + o, gold, 14, 1.f, 1.2f, .03f);
    } else crownAt(u + up(y), size * (1 - end), now * .7f);
    if (once(24 + j, b + .30f)) wave(u, gold, .5f, 1.2f), sparks(u + up(y0 + .1f + q.off.y), gold, 20, .9f, 1.1f, .03f);
  }
  if (fall > 0) {
    q.dis = 1.2f * fall;
    if (once(31, cine.title - .10f)) sparks(chest, col, 60, 2.6f, 2.4f, .05f), dust(u, 18, .4f, .7f);
    if (fall < .95f) {
      for (int k = 0; k < 2; k++) spark(c + V3{rnd(-.25f, .25f), clampf(1 - fall, 0, 1) * 1.15f, rnd(-.2f, .2f)}, {rnd(-.3f, .3f), rnd(.5f, 1.5f), rnd(-.3f, .3f)}, col, rnd(.02f, .05f), rnd(.6f, 1.4f), .2f);
      smoke(c + V3{rnd(-.25f, .25f), rnd(.1f, .9f), rnd(-.2f, .2f)}, {rnd(-.3f, .3f), rnd(.2f, .7f), rnd(-.3f, .3f)}, {.05f, .03f, .08f}, .2f, .45f, rnd(.9f, 1.6f), .5f);
    }
  }
  if (tall > 0 && rnd() < .8f * (1 - end)) { // 검은 기운이 피어오른다
    float a = rnd(0, 2 * PI);
    smoke(u + V3{cosf(a) * .5f, .05f, sinf(a) * .5f}, {-sinf(a) * .5f, rnd(.35f, .9f), cosf(a) * .5f}, rnd() < .3f ? V3{.30f, .03f, .04f} : V3{.05f, .03f, .09f}, .26f, .5f, rnd(1.1f, 1.9f), .5f);
    glow(c + V3{0, 1.02f * q.size, .30f}, .30f, col, .5f * tall);
  }
}
static void sceneFinale() {
  bool kill = cine.real == 1;
  float t = cine.t, B = cine.beat, H = cine.hit, tail = seg(cine.title - .2f, cine.title + 1.f), drift = fmaxf(0, t - B);
  V3 u = who(0);
  auto log = [](float a, float b, float k) { return expf(mixf(logf(a), logf(b), k)); };
  if (kill) {
    // 1) 처형하는 말과 본체를 옆에서 잡고, 2) 본체로 파고든다
    V3 a = cine.n > 1 ? who(1) : u + V3{0, 0, 1}, d = norm(u - a), n = {d.z, 0, -d.x};
    if (n.z < 0) n = n * -1;
    float in = ease(seg(H + .12f, B)), strike = seg(H - .30f, H), back = ease(seg(H + .05f, H + .65f));
    cine.shot = {mix3((a + u) * .5f + up(.55f), u + up(1.02f - .50f * tail), in), log(4.7f - .7f * seg(0, H), 4.5f + .5f * tail, in), mixf(atan2f(n.x, n.z) * .8f, cine.side * (.38f - .11f * drift), in), mixf(.17f, .10f, in)};
    if (cine.n > 1) {
      Act& w = act[cine.id[1]];
      float s = strike * strike * strike * (1 - back);
      w.off = d * (.46f * s) + up(.16f * hump(strike)), w.leanX = .38f * d.z * s, w.leanZ = -.38f * d.x * s, w.glow = 1.2f * strike * (1 - back);
    }
    float cutA = t - H, fade = cutA > 0 ? expf(-cutA * 5.5f) : 0;
    if (cine.n < 2) { // 함정에 걸려 사라지는 마지막 본체: 칼 대신 쇠이빨이 문다
      float snap = 1 - powf(1 - clampf(cutA / .14f, 0, 1), 3), sink = ease(seg(B + .1f, B + .7f));
      fangs(u, .68f, 11, .74f, ease(seg(H - .55f, H - .1f)) * (1 - sink), .95f - 1.28f * (cutA > 0 ? snap : 0), .5f + .9f * fade, 0, .15f);
      decal(u + up(.013f), 1.35f, TRAPC, 1.2f * seg(H - .6f, H - .2f) * (1 - sink), 14, 1, now * .5f);
    } else if (cutA > 0) for (int k = 0; k < 2; k++) { // 엇갈린 칼자국
      float s = seg(H + k * .07f, H + k * .07f + .12f), g = k ? -1.f : 1.f;
      V3 p0 = u + n * (.72f * g) + up(1.25f) + d * -.1f, p1 = u - n * (.72f * g) + up(.12f) + d * -.1f;
      streak(p0, mix3(p0, p1, s), {1.f, .55f, .25f}, .085f, 1.5f * fade), streak(p0, mix3(p0, p1, s), {1, 1, 1}, .030f, 1.8f * fade);
    }
    if (once(10, H)) cine.shake = .17f, wave(u, {1.f, .42f, .14f}, .8f, 2.6f), sparks(u + up(.65f), {1.f, .60f, .24f}, 74, 3.1f, 2.8f, .05f), dust(u, 12, .3f, .55f);
    act[cine.id[0]].leanX = -.22f * d.z * fade, act[cine.id[0]].leanZ = .22f * d.x * fade;
    unveil(0, B);
  } else {
    // 1) 진영을 내려다보는 사이 가짜가 하나씩 무너지고, 2) 남은 본체로 날아든다
    int team = units[cine.id[0]].team, m = 0;
    V3 mid{};
    for (int i = 0; i < MAXU; i++)
      if (units[i].used && units[i].flags & F_ALIVE && units[i].team == team) mid = mid + flat(units[i].to), m++;
    if (m) mid = mid * (1.f / m);
    for (int i = 0; i < MAXU; i++) {
      Unit& w = units[i];
      if (!w.used || !(w.flags & F_ALIVE) || w.team != team) continue;
      bool star = false;
      for (int j = 0; j < cine.stars; j++) star |= cine.id[j] == i;
      if (star) continue;
      float a0 = H + .95f * w.phase, g = seg(a0, a0 + .60f) * (1 - seg(cine.end, cine.end + .6f));
      act[i].dis = 1.2f * g, act[i].ghost = .8f * seg(.45f, H), act[i].tag = 1 - g;
      V3 p = flat(w.to);
      if (once(40 + i, a0)) wave(p, {.45f, .36f, .75f}, .6f, 1.2f), sparks(p + up(.5f), {.62f, .52f, 1.f}, 12, 1.4f, 1.8f, .035f), dust(p, 9, .28f, .6f);
      if (g > 0 && g < 1 && rnd() < .5f) smoke(p + V3{rnd(-.2f, .2f), rnd(.1f, 1.f), rnd(-.2f, .2f)}, {rnd(-.3f, .3f), rnd(.3f, .8f), rnd(-.3f, .3f)}, {.09f, .07f, .16f}, .2f, .5f, rnd(.7f, 1.3f), .5f);
    }
    float in = ease(seg(H + .75f, B - .15f)), next = cine.stars > 1 ? ease(seg(B + .75f, B + F_NEXT - .1f)) : 0, low = cine.res ? 0 : tail;
    V3 f = cine.stars > 1 ? mix3(u, who(1), next) : u;
    if (cine.stars > 1) f = mix3(f, (u + who(1)) * .5f, .85f * tail); // 끝에는 두 본체를 함께 담는다
    float wide = cine.stars > 1 ? len(u - who(1)) * .85f * tail : 0;
    cine.shot = {mix3(mid + up(.2f), f + up(1.02f - (cine.res ? .56f : .34f) * tail), in), log(8.2f - .6f * seg(0, H), 4.4f + (cine.res ? .6f : 1.3f) * tail + wide, in), mixf(cine.side * .30f, cine.side * (.40f - .10f * drift), in), mixf(.52f, .11f - .07f * low, in)};
    for (int j = 0; j < cine.stars; j++) unveil(j, B + j * F_NEXT);
  }
  // 빛: 어둠이 깔렸다가 드러나는 순간 터진다
  float dark = mixf(1, .46f, seg(.1f, .8f)), pop = 0;
  if (kill) pop += .9f * (t > H ? expf(-(t - H) * 7) : 0);
  for (int j = 0; j < cine.stars; j++) if (t > B + j * F_NEXT) pop += 1.f * expf(-(t - B - j * F_NEXT) * 4.5f);
  cine.lum = mixf(dark, cine.res ? .96f : .70f, seg(B - .05f, B + .3f)) + pop;
  if (cine.res && tail > 0) // 승리: 금가루가 쏟아진다
    for (int k = 0; k < 2; k++) spark(cine.shot.at + V3{rnd(-2.4f, 2.4f), rnd(1.4f, 2.6f), rnd(-1.4f, 1.2f)}, {rnd(-.15f, .15f), rnd(-.9f, -.35f), rnd(-.1f, .1f)}, rnd() < .25f ? V3{1, .95f, .8f} : V3{1.f, .70f, .24f}, rnd(.014f, .034f), rnd(1.4f, 2.4f), 0);
  if (!cine.res && tail > 0 && rnd() < .8f) // 패배: 재가 가라앉는다
    smoke(cine.shot.at + V3{rnd(-2.2f, 2.2f), rnd(1.0f, 2.2f), rnd(-1.2f, 1.f)}, {rnd(-.12f, .12f), rnd(-.45f, -.2f), 0}, {.20f, .17f, .19f}, rnd(.012f, .030f), 0, rnd(1.6f, 2.6f), .9f);
}

// ---------------------------------------------------------------- 함정이 터지는 장면: 처형한 사람의 본체 하나가 함께 사라진다
/** id = 처형된 함정, 처형한 말, 함께 사라질 본체 */
static void sceneSprung() {
  float t = cine.t, H = S_HIT, B = cine.beat, after = fmaxf(0, t - B);
  V3 u = who(0), a = cine.n > 1 ? who(1) : u + V3{0, 0, 1}, v = cine.n > 2 ? who(2) : u, d = norm(u - a), n = {d.z, 0, -d.x}, gold = {1.f, .74f, .28f};
  if (n.z < 0) n = n * -1;
  auto log = [](float x, float y, float k) { return expf(mixf(logf(x), logf(y), k)); };
  float in = ease(seg(H + .42f, B - .22f)), strike = seg(H - .30f, H), back = ease(seg(H + .05f, H + .6f)), hop = hump(in);
  cine.shot = {mix3((a + u) * .5f + up(.55f), v + up(.66f), in), log(4.6f - .5f * seg(0, H), 4.3f - .5f * seg(B, cine.end), in) * (1 + .55f * hop), mixf(atan2f(n.x, n.z) * .8f, cine.side * (.40f - .25f * seg(B, cine.end)), in), mixf(.20f, .20f, in) + .30f * hop};
  if (cine.n > 1) {
    Act& w = act[cine.id[1]];
    float s = strike * strike * strike * (1 - back), rec = hump(seg(H + .1f, H + .7f));
    w.off = d * (.46f * s - .14f * rec) + up(.14f * hump(strike)), w.leanX = d.z * (.38f * s - .25f * rec), w.leanZ = -d.x * (.38f * s - .25f * rec), w.glow = 1.1f * strike * (1 - back);
  }
  // 1) 칼이 닿자 함정이 이빨을 드러낸다
  float cutA = t - H, fade = cutA > 0 ? expf(-cutA * 5.f) : 0, snap = 1 - powf(1 - clampf((cutA - .06f) / .14f, 0, 1), 3);
  if (cutA > 0) {
    V3 p0 = u + n * .72f + up(1.25f) - d * .1f, p1 = u - n * .72f + up(.12f) - d * .1f;
    streak(p0, mix3(p0, p1, seg(H, H + .12f)), {1.f, .55f, .25f}, .085f, 1.5f * fade), streak(p0, mix3(p0, p1, seg(H, H + .12f)), {1, 1, 1}, .030f, 1.7f * fade);
  }
  if (once(10, H)) cine.shake = .15f, wave(u, {1.f, .42f, .14f}, .7f, 2.2f), sparks(u + up(.65f), {1.f, .60f, .24f}, 44, 2.7f, 2.4f, .05f);
  if (once(11, H + .16f)) cine.shake = .15f, wave(u, TRAPC, .8f, 2.6f), sparks(u + up(.5f), TRAPC, 54, 2.6f, 2.8f, .05f), dust(u, 14, .5f, .6f);
  float die = seg(H + .35f, H + 1.15f);
  act[cine.id[0]].dis = 1.2f * die, act[cine.id[0]].glow = 1.4f * fade, act[cine.id[0]].tag = 1 - die;
  fangs(u, .66f, 11, .70f, seg(H - .02f, H + .08f) * (1 - ease(seg(H + .7f, H + 1.2f))), .95f - 1.28f * snap, 1.1f, 0, .15f);
  decal(u + up(.013f), 1.35f, TRAPC, 1.2f * seg(H, H + .2f) * (1 - seg(H + .8f, H + 1.3f)), 14, 1, now * .6f);
  // 2) 핏빛 줄기가 처형한 사람의 본체까지 땅을 가르며 달려간다
  float run = ease(seg(H + .30f, B - .20f)), trail = 1 - seg(B, B + .5f);
  if (run > 0 && trail > 0) {
    V3 q = mix3(u, v, run), L = v - u;
    int k = (int)(len(L) * 1.4f) + 2;
    for (int i = 0; i < k; i++) {
      float s0 = (float)i / k, s1 = (float)(i + 1) / k;
      if (s0 < run) bolt(mix3(u, v, s0) + up(.07f), mix3(u, v, fminf(s1, run)) + up(.07f), TRAPC, .030f, (.45f + .55f * expf(-(run - s0) * 5)) * trail, i + 20);
    }
    beam(u + up(.03f), q + up(.03f), TRAPC, .16f, .45f * trail, 0);
    if (run < 1) glow(q + up(.12f), .55f, TRAPC, 1.2f), glow(q + up(.12f), .2f, {1, .8f, .8f}, 1.4f), dust(q, 1, .2f, .5f), sparks(q + up(.05f), TRAPC, 2, 1.4f, 1.8f, .035f);
  }
  // 3) 본체의 발밑에서 이빨이 솟아 덥석 문다
  if (cine.n > 2) {
    Act& w = act[cine.id[2]];
    float open = ease(seg(B - .42f, B - .06f)), bite = 1 - powf(1 - clampf((t - B) / .13f, 0, 1), 3), gone = seg(B + .30f, cine.end + .1f);
    fangs(v, .68f, 11, .80f, open * (1 - ease(seg(cine.end, cine.end + .4f))), .98f - 1.32f * bite, .5f + 1.0f * expf(-after * 2.f), 0, .35f);
    decal(v + up(.013f), 1.45f, TRAPC, 1.3f * open * (1 - seg(cine.end, cine.end + .4f)), 14, open, now * -.6f);
    w.gold = seg(B - .5f, B - .1f), w.dis = 1.2f * gone, w.tag = 1 - gone, w.leanZ = .10f * open * (1 - bite) * sinf(now * 51), w.off.y = -.12f * bite, w.glow = .8f * open + 1.2f * expf(-after * 4.f) * (t > B);
    if (t < B + .3f) crownAt(v + up(1.33f), 1.05f * seg(B - .5f, B - .15f), now * .7f);
    else { // 금관만 떨어져 구른다
      float s = t - B - .3f, g = fmaxf(1.33f - 3.4f * s * s, .10f + .14f * fabsf(sinf((s - .6f) * 8)) * expf(-fmaxf(0, s - .6f) * 5));
      crownAt(v + V3{cine.side * .30f * fminf(s, 1.f), g, .62f * fminf(s, 1.f)}, 1.05f * (1 - ease(seg(cine.end, cine.end + .35f))), now * .1f + s * 2, fminf(s * 1.9f, 1.2f), cine.side * -.4f * s);
    }
    if (once(20, B)) cine.shake = .20f, wave(v, TRAPC, .9f, 3.0f), wave(v, {1, .75f, .7f}, .5f, 1.7f), sparks(v + up(.6f), TRAPC, 70, 3.f, 3.f, .055f), sparks(v + up(.8f), gold, 26, 1.8f, 2.4f, .04f), dust(v, 18, .5f, .65f);
    if (t > B) streak(v, v + up(4.f), TRAPC, .42f, .6f * expf(-after * 1.7f));
    if (gone > 0 && gone < 1) spark(v + V3{rnd(-.25f, .25f), (1 - gone) * 1.1f, rnd(-.2f, .2f)}, {rnd(-.3f, .3f), rnd(.5f, 1.4f), rnd(-.3f, .3f)}, rnd() < .6f ? TRAPC : gold, rnd(.02f, .05f), rnd(.5f, 1.2f), .2f);
  }
  cine.lum = mixf(1, .58f, seg(H + .1f, H + .5f) * (1 - seg(cine.end - .1f, cine.end + .4f))) + .8f * fade + (t > B ? .9f * expf(-after * 6.f) : 0);
}

// ---------------------------------------------------------------- 첫 본체 장면: 스쳐 지나가며 베고, 잠깐의 고요 뒤에 등 뒤에서 산산조각 난다
/** 구르고 튀는 돌 조각. 가장자리가 col 색으로 달아 있다 */
static void shard(V3 p, V3 v, V3 col, float size, float life) {
  if (Part* q = spawn()) *q = {p, v, col, size, 0, life, life, 1, rnd(0, 6), rnd(-8, 8), -5.6f, rnd(), 10};
}
/** 초승달 모양 칼자국. k = 그어진 정도(0..1) */
static void slash(V3 p, float size, V3 c, float a, float rot, float k) { quad(p, size, c, a, 11, rot, k); }
/** id = 쓰러진 본체, 처형한 말. res = 1 이면 벤 사람이 보는 화면(금빛), 0 이면 잃은 사람이 보는 화면(핏빛) */
static void sceneSlay() {
  float t = cine.t, H = K_HIT, B = cine.beat, after = fmaxf(0, t - B);
  V3 u = who(0), a = cine.n > 1 ? who(1) : u + V3{0, 0, 1}, d = norm(u - a), n = {d.z, 0, -d.x}, gold = {1.f, .66f, .20f}, col = cine.res ? V3{1.f, .47f, .085f} : V3{1.f, .085f, .06f}, hot = mix3(col, {1.f, .92f, .74f}, .42f), mine = TEAM[cine.team & 1];
  if (n.z < 0) n = n * -1;
  auto log = [](float x, float y, float k) { return expf(mixf(logf(x), logf(y), k)); };
  float in = ease(seg(H + .16f, B - .22f)), push = seg(H + .4f, cine.end), side = d.x * cine.side > .2f ? -cine.side : cine.side;
  cine.shot = {mix3((a + u) * .5f + up(.50f), u + up(.70f), in), log(4.5f - .7f * seg(0, H), 4.6f - .7f * push, in), mixf(atan2f(n.x, n.z) * .8f, side * (.56f - .20f * push), in), mixf(.12f, .13f, in) + .16f * hump(in)};
  // 1) 웅크렸다가 한순간에 스쳐 지나간다
  float reach = len(u - a) + K_PAST, wind = ease(seg(.30f, H - .22f)), dash = 1 - powf(1 - seg(H - .12f, H + .08f), 3), rest = seg(H + .08f, H + .5f), ret = ease(seg(B + .62f, B + 1.22f));
  float cutA = t - H, fade = cutA > 0 ? expf(-cutA * 5.f) : 0;
  if (cine.n > 1) {
    Act& w = act[cine.id[1]];
    float go = t < H - .12f ? -.17f * wind : mixf(-.17f, reach, dash), lean = t < H - .12f ? -.20f * wind : .46f * (1 - rest) * dash + .10f * (1 - ret) * rest;
    w.off = d * (go * (1 - ret)) + up(.52f * hump(ret)), w.leanX = d.z * lean, w.leanZ = -d.x * lean, w.glow = .9f * wind * (1 - rest) + .25f * (1 - ret), w.size = 1 - .05f * wind * (1 - dash);
    V3 at = a + w.off;
    if (wind > .1f && t < H - .1f) { // 발밑으로 모여드는 기운
      decal(a + up(.013f), 1.15f, mine, 1.1f * wind, 14, wind, now * 1.6f);
      if (rnd() < .8f) { V3 e = rotY({rnd(.7f, 1.2f), 0, 0}, rnd(0, 2 * PI)); spark(a + e + up(rnd(.05f, .9f)), e * -1.7f, mine, rnd(.02f, .045f), .45f, 0); }
    }
    float tail = seg(H - .12f, H - .04f) * (1 - seg(H + .10f, H + .55f));
    for (int k = 0; k < 5 && tail > 0; k++) { // 스쳐 간 자취
      float y = .16f + .23f * k, off = .10f * hashf(k * 5 + 3);
      streak(a + n * off + up(y), at + n * off + up(y), k & 1 ? mine : mix3(mine, {1, 1, 1}, .55f), .085f - .012f * k, .75f * tail);
    }
    if (once(8, H - .12f)) dust(a, 16, .22f, .7f), wave(a, mine, .5f, 1.7f), cine.shake = .05f;
    if (once(9, H + .07f)) dust(u + d * K_PAST, 14, .25f, .65f), wave(u + d * K_PAST, mine, .5f, 1.4f);
    if (ret > 0 && ret < 1 && rnd() < .5f) smoke(at + up(.1f), {rnd(-.2f, .2f), rnd(.1f, .3f), rnd(-.2f, .2f)}, {.09f, .07f, .14f}, .12f, .35f, rnd(.4f, .7f), .4f);
    if (once(12, B + 1.20f)) dust(a, 8, .25f, .5f), wave(a, mine, .5f, 1.1f);
  }
  // 2) 칼자국: 커다란 초승달 둘이 엇갈려 지나가고, 몸에는 가는 빛줄기만 남는다
  V3 c = u + up(.62f), chest = u + up(.64f);
  float turn = dot(d, camRight) < 0 ? 1.f : -1.f;
  slash(c, 1.70f, col, 2.3f * expf(-fmaxf(0, cutA - .10f) * 7.f) * (cutA > -.03f), turn * .62f, seg(H - .03f, H + .11f));
  slash(c, 1.45f, col, 2.1f * expf(-fmaxf(0, cutA - .19f) * 7.f) * (cutA > .07f), PI - turn * .70f, seg(H + .07f, H + .20f));
  if (once(10, H)) cine.shake = .16f, wave(u, col * .45f, .5f, 2.1f), sparks(chest, {1.f, .56f, .18f}, 58, 3.2f, 2.4f, .05f);
  float wound = seg(H + .10f, H + .24f) * (1 - seg(B, B + .06f)), swell = seg(H + .30f, B);
  if (wound > 0) {
    V3 w0 = chest + camRight * (turn * .30f) + camUp * .30f, w1 = chest - camRight * (turn * .30f) - camUp * .30f;
    float beat = .75f + .25f * sinf(now * (12 + 30 * swell));
    streak(w0, w1, col, .05f + .07f * swell, (.9f + 1.0f * swell) * wound * beat), streak(w0, w1, {1, 1, 1}, .018f + .02f * swell, 1.5f * wound);
  }
  // 3) 고요 속에서 금이 번지고, 머리 위에 금관이 드러난다
  Act& q = act[cine.id[0]];
  float gone = seg(B, B + .13f);
  q.gold = seg(H + .34f, H + .62f), q.dis = 1.2f * gone, q.tag = 1 - seg(H, H + .2f), q.glow = 1.1f * fade + 1.7f * swell * swell, q.size = 1 + .05f * swell * swell;
  q.leanX = -.20f * d.z * fade + .06f * swell * sinf(now * 61), q.leanZ = .20f * d.x * fade + .06f * swell * cosf(now * 53), q.off.y = .07f * ease(swell);
  for (int k = 0; k < 13 && swell > 0 && t < B + .4f; k++) {
    float a0 = H + .36f + k * .046f, g = seg(a0, a0 + .26f) * (1 - seg(B, B + .4f));
    V3 e = norm(V3{hashf(k * 7 + 4), .15f + .85f * hashf(k * 7 + 5), hashf(k * 7 + 6)});
    streak(chest + e * .10f, chest + e * (.42f + 1.1f * g + 2.4f * seg(B - .10f, B + .22f)), mix3(col, {1, 1, 1}, .10f), .055f + .03f * g, 1.0f * g);
  }
  if (swell > .3f && t < B && rnd() < .6f) bolt(u + rotY({rnd(.6f, 1.1f), .02f, 0}, rnd(0, 2 * PI)), chest + V3{rnd(-.15f, .15f), rnd(-.3f, .3f), rnd(-.1f, .15f)}, col, .018f, .8f * swell, (int)(rnd() * 90));
  decal(u + up(.012f), 1.75f, col, .95f * seg(H + .30f, H + .7f) * (1 - seg(cine.end - .2f, cine.end + .4f)), 14, ease(seg(H + .30f, B - .1f)), now * -.5f);
  for (int k = 0; k < 2; k++) {
    float s = seg(H + .45f + k * .2f, B - .02f);
    air(u + up(.12f + .5f * k), mixf(1.7f, .62f, ease(s)), col, 1.1f * hump(s), 13, 1, now * (k ? -2.4f : 2.4f));
  }
  float show = ease(seg(H + .36f, H + .80f));
  if (t < B) {
    if (show > 0) crownAt(u + up(mixf(2.3f, 1.36f, show) + q.off.y + .02f * swell * sinf(now * 45)), 1.06f * show, now * .8f), glow(u + up(1.42f), .55f, gold, .35f * show);
  } else { // 금관은 튀어 올랐다가 떨어져 구른다
    float s = after, land = .92f, g = 1.38f + 2.15f * s - 4.05f * s * s;
    if (s > land) g = .10f + .20f * fabsf(sinf((s - land) * 8.5f)) * expf(-(s - land) * 5);
    float way = fminf(s, 1.25f);
    V3 o = u + camRight * (side * -.34f * way) + norm(flat(eye - u)) * (.52f * way);
    crownAt({o.x, fmaxf(g, .10f), o.z}, 1.06f * (1 - ease(seg(cine.end, cine.end + .4f))), now * .1f + s * 5.f * (1 - .4f * fminf(s, 1.25f)), fminf(s * 1.35f, 1.22f), side * -.35f * way);
    if (once(13, B + land)) sparks(o + up(.06f), gold, 18, 1.1f, 1.3f, .03f), wave({o.x, 0, o.z}, gold, .45f, 1.0f);
  }
  // 4) 산산조각: 돌 조각이 사방으로 튀고 빛기둥이 선다. 풀려난 혼이 솟아오른다
  if (once(20, B)) {
    cine.shake = .24f;
    for (int k = 0; k < 74; k++) {
      float an = rnd(0, 2 * PI), y = rnd(.08f, 1.15f), sp = rnd(.8f, 3.3f);
      shard(u + V3{cosf(an) * rnd(.05f, .26f), y, sinf(an) * rnd(.05f, .26f)}, V3{cosf(an) * sp, rnd(.6f, 3.6f), sinf(an) * sp} + d * -.5f, k % 3 ? col : TEAM[1 - (cine.team & 1)], rnd(.028f, .115f), rnd(1.1f, 2.0f));
    }
    wave(u, hot * .40f, .45f, 1.8f), wave(u, col * .60f, .8f, 3.3f), wave(u, col * .22f, 1.3f, 5.0f);
    sparks(chest, mix3(col, {1, 1, 1}, .12f), 96, 3.6f, 3.4f, .055f), dust(u, 24, .4f, .7f);
  }
  if (t > B) {
    float flash = expf(-after * 7.f), hold = expf(-after * 1.6f);
    V3 far = u - norm(flat(eye - u)) * .30f;
    glow(chest, 2.6f, {1.f, .74f, .40f}, 1.15f * flash), glow(chest, 1.2f, col, .5f * hold);
    streak(far, far + up(7.f), col, .85f, .80f * hold), streak(far, far + up(7.f), hot, .22f, .80f * hold);
    float rise = ease(seg(B + .10f, B + 1.7f)), dim = seg(B + .10f, B + .4f) * (1 - seg(cine.end - .2f, cine.end + .4f));
    V3 soul = u + up(.7f + 2.2f * rise) + camRight * (.13f * sinf(after * 5.f));
    glow(soul, .42f, TEAM[1 - (cine.team & 1)], 1.1f * dim), glow(soul, .16f, {1, 1, 1}, 1.2f * dim);
    if (dim > .1f) spark(soul + V3{rnd(-.05f, .05f), rnd(-.05f, .05f), 0}, {rnd(-.15f, .15f), rnd(-.5f, -.1f), rnd(-.1f, .1f)}, mix3(TEAM[1 - (cine.team & 1)], {1, 1, 1}, .35f), rnd(.03f, .06f), rnd(.5f, .9f), 0);
    if (rnd() < .8f * hold) smoke(u + V3{rnd(-.3f, .3f), rnd(.05f, .5f), rnd(-.3f, .3f)}, {rnd(-.3f, .3f), rnd(.3f, .8f), rnd(-.3f, .3f)}, {.07f, .055f, .12f}, .2f, .5f, rnd(.8f, 1.5f), .5f);
  }
  cine.lum = mixf(1, .60f, seg(.25f, H - .2f)) - .16f * seg(H + .2f, H + .6f) * (1 - seg(B - .02f, B + .1f)) + (cine.res ? .22f : .08f) * seg(B, B + .3f) + 1.f * fade * (cutA < .5f) + (t > B ? .85f * expf(-after * 7.f) : 0);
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
  if (cine.kind == C_FINALE) {
    sceneFinale();
    if (cine.cut && cine.peak > 0) cine.shot = was;
    if (cine.t >= cine.beat) cine.freed = true;
    if (cine.t >= cine.end + back) {
      if (cine.real == 1) units[cine.id[0]].gone = true;
      cine = Cine();
    }
    return;
  }
  if (cine.kind == C_SPRUNG || cine.kind == C_SLAY) {
    cine.kind == C_SLAY ? sceneSlay() : sceneSprung();
    if (cine.cut && cine.peak > 0) cine.shot = was;
    if (cine.t >= cine.beat) cine.freed = true;
    if (cine.t >= cine.end + back) {
      units[cine.id[0]].gone = true;
      if (cine.kind == C_SPRUNG && cine.n > 2) units[cine.id[2]].gone = true;
      cine = Cine();
    }
    return;
  }
  V3 col = CCOL[cine.kind];
  // 구슬: 주인공 위에 떠올라 빛나다가 터지며 스킬이 시작된다
  bool crowd = hidden(), area = cine.kind == C_ZONE || cine.kind == C_TRAPS;
  V3 f = crowd ? cine.mid : cine.n ? cine.kind == C_SCAN || cine.kind == C_COMPARE || cine.kind == C_SWAP || cine.kind == C_MARCH ? cine.mid : who(0) : cine.kind == C_LINE || area ? cine.cell[0] : cine.mid;
  if (cine.kind == C_SHOCK && cine.n > 1) f = who(1);
  float pop = seg(.18f, .55f), dive = seg(C_ORB - .22f, C_ORB), stay = cine.kind == C_PIN && cine.t < cine.beat ? 1.f : 0.f;
  bool ride = cine.kind == C_LINE && cine.nc > 1; // 라인 스캔은 구슬이 터지지 않고 줄 위를 난다
  if (ride) stay = 1 - seg(cine.beat + .20f, cine.beat + .50f);
  float oy = 1.78f + .05f * sinf(now * 3) - (stay > 0 ? 0 : .60f * dive * dive), os = .40f * pop * (1 + .5f * hump(pop)) * (stay > 0 ? .8f : 1 - .55f * dive);
  if (cine.t < C_ORB || stay > 0) {
    V3 o = f + up(oy);
    if (ride) o = scanner(), os = .30f * pop * (1 + .5f * hump(pop)) * stay;
    glow(o, os * 2.6f, col, .34f * pop + .9f * dive * dive * (1 - stay));
    if (orbTex) quad(o, os, {1, 1, 1}, fminf(1, pop * 2), 2, 0, (float)cine.kind);
    if (rnd() < .5f) spark(o + V3{rnd(-.4f, .4f), rnd(-.4f, .4f), rnd(-.2f, .2f)}, V3{rnd(-.2f, .2f), rnd(-.1f, .4f), 0}, col, rnd(.02f, .05f), rnd(.3f, .7f), 0);
  }
  if (!ride && cine.t < cine.end && once(39, C_ORB)) sparks(f + up(1.15f), col, 34, 2.2f, 1.6f, .045f), wave(f, col, .7f, 1.7f);
  float flash = cine.t > C_ORB ? expf(-(cine.t - C_ORB) * 9.f) : 0;
  if (!ride) glow(f + up(1.15f), 1.5f, mix3(col, {1, 1, 1}, .4f), 1.3f * flash);
  // 발밑의 마법진
  float circle = seg(.35f, .95f) * (1 - seg(cine.beat + .15f, cine.beat + .65f));
  if (cine.kind != C_LINE && cine.kind != C_BARRIER && cine.kind != C_REMOTE && !area && !crowd)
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
    case C_TRAPS: sceneTraps(col); break;
    case C_GUISE: sceneGuise(col); break;
    case C_SHIELD: sceneShield(col); break;
    case C_MARCH: sceneMarch(col); break;
  }
  if (!area && !ride) cine.shot.at.y += .42f * (1 - ease(seg(C_ORB - .1f, C_ORB + .55f))); // 처음에는 떠오른 구슬이 보이게 조금 위를 본다
  if (cine.cut && cine.peak > 0) cine.shot = was;
  if (cine.t >= cine.beat) cine.freed = true;
  if (cine.t >= cine.end + back) cine = Cine();
}
