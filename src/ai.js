// 추리 AI - 상대 본체 '조합' 가설 소거 기반.
// 상대 본체는 2기이므로, 가능한 본체 쌍(12기 중 2기 = 66가지)을 모두 들고 시작해
// 자신의 정보 구슬 결과(스캔, 구역 탐지, 음파, 대조 등)와 처형 결과로 가설을 지워 나간다.
// 상대의 비밀 정보(s.real[opp], 상대 보유 구슬, 상대 원판 내용)는 읽지 않는다.
// 한 턴 = 장착 1회 + 행동 1회(1칸 이동 또는 처형).
import { CONFIG, AI_TUNING as T } from './config.js';
import { getUnit, aliveUnits, isAdjacent, isFree, neighbors, inLine, manhattan, hexDist, trackedBy, N, isReal, LINE_AXES, lineIndices } from './state.js';
import { executeOptions, canLoad, canDraw, receiverOf, legalMoves, canPutType } from './rules.js';
import { INFO_TYPES, infoResult, scanCount, shuffle, shockTargets, swapPartners, canPlaceBarrier, barrierSeconds } from './cards.js';

const END = Object.freeze({ type: 'end' });
const key = (r, c) => `${r},${c}`;
const pick = (arr) => arr[Math.floor(Math.random() * arr.length)];
const hkey = (ids) => [...ids].sort().join('|');
const hids = (h) => h.split('|');

/** ids 중 k개를 고르는 모든 조합 */
function combos(ids, k, start = 0, acc = [], out = []) {
  if (acc.length === k) {
    out.push([...acc]);
    return out;
  }
  for (let i = start; i < ids.length; i++) {
    acc.push(ids[i]);
    combos(ids, k, i + 1, acc, out);
    acc.pop();
  }
  return out;
}

export function createAI(me) {
  const opp = 1 - me;
  const ids = CONFIG.START_UNITS.filter((u) => u.owner === opp).map((u) => u.id);
  return {
    me,
    opp,
    hyps: new Set(combos(ids, CONFIG.REALS).map(hkey)),
    killed: new Set(), // 내가 처형해 본체로 확인된 상대 유닛
    oppSmokeUntil: -1, // 상대 연막이 유효할 수 있는 마지막 턴
    ts: null,
  };
}

export function pickRealBody(s, me) {
  return shuffle(aliveUnits(s, me))
    .slice(0, CONFIG.REALS)
    .map((u) => u.id);
}

const filterHyps = (ai, fn) => (ai.hyps = new Set([...ai.hyps].filter((h) => fn(hids(h)))));
const transpose = (h, a, b) => hkey(hids(h).map((id) => (id === a ? b : id === b ? a : id)));

/** 이벤트 발생 직후의 상태로 호출되어 가설을 갱신한다. */
export function observe(ai, s, ev) {
  const { me, opp } = ai;
  switch (ev.type) {
    case 'scan':
      // 내 정보 구슬 결과: 같은 결과가 나왔을 가설만 남긴다.
      // 상대 연막이 걸려 있을 수 있으면 본체가 분신처럼 보일 수 있으므로 '확실한 쪽'만 쓴다.
      if (ev.player === me) {
        const smokeRisk = ai.oppSmokeUntil >= s.turn;
        filterHyps(ai, (h) => {
          const r = infoResult(s, me, ev.card, ev.params, h);
          if (!smokeRisk) return r === ev.result;
          if (['scan', 'lineScan', 'zoneScan', 'chain'].includes(ev.card)) return r >= ev.result;
          if (ev.card === 'pinpoint') return ev.result ? r === 1 : true;
          return true; // 음파 / 대조는 연막이면 판단 보류
        });
      }
      break;
    case 'card':
      if (ev.player === opp && ev.card === 'smoke') ai.oppSmokeUntil = Math.max(ai.oppSmokeUntil, ev.until);
      break;
    case 'swap':
      // 상대 치환: 진짜였을 수도 있으므로 두 말의 정체가 바뀐 가설도 추가 (표식으로 진짜/가짜를 알면 그쪽만)
      if (ev.player === opp) {
        const rv = ev.reveal && ev.reveal.player === me ? ev.reveal.real : null;
        if (rv === false) break;
        const next = new Set(rv === true ? [] : ai.hyps);
        for (const h of ai.hyps) next.add(transpose(h, ev.a, ev.b));
        ai.hyps = next;
      }
      break;
    case 'execute':
      // 빗나간 처형은 대상 분신만 사라지므로 공격자 정체는 드러나지 않는다
      if (ev.player === me) {
        const t = ev.target;
        if (ev.hit) ai.killed.add(t);
        filterHyps(ai, (h) => h.includes(t) === !!ev.hit);
      }
      break;
  }
  sync(ai, s);
}

function sync(ai, s) {
  const exposed = aliveUnits(s, ai.opp).filter((u) => u.exposed);
  // 죽은 유닛이 들어간 가설은 그 유닛이 내가 확인한 본체일 때만 유효
  const dead = (id) => !getUnit(s, id)?.alive;
  filterHyps(ai, (h) => h.every((id) => !dead(id) || ai.killed.has(id)) && exposed.every((u) => h.includes(u.id)));
  if (ai.hyps.size === 0) {
    // 안전장치: 알려진 사실만으로 다시 구성
    const pool = aliveUnits(s, ai.opp).map((u) => u.id);
    const killed = [...ai.killed];
    const rest = combos(pool, CONFIG.REALS - killed.length).map((c) => [...killed, ...c]);
    ai.hyps = new Set(rest.filter((h) => exposed.every((u) => h.includes(u.id))).map(hkey));
  }
}

/** 살아 있는 상대 유닛별 본체 확률 (가설 비율) */
export function probabilities(ai, s) {
  const prob = new Map(aliveUnits(s, ai.opp).map((u) => [u.id, 0]));
  const n = ai.hyps.size || 1;
  for (const h of ai.hyps) for (const id of hids(h)) if (prob.has(id)) prob.set(id, prob.get(id) + 1 / n);
  return prob;
}

function turnState(ai, s) {
  if (!ai.ts || ai.ts.turn !== s.turn) {
    ai.ts = {
      turn: s.turn,
      loads: 0,
      useTried: null,
      roll: Math.random(),
      probeRoll: Math.random(),
      swapRoll: Math.random(),
      bluffReal: Math.random() < T.BLUFF_SWAP_IS_REAL,
      loadRoll: Math.random(),
    };
  }
  return ai.ts;
}

/** 빈칸만 통과하는 BFS(장애물/유닛 우회). goals 중 하나에 도달하는 경로(시작점 포함). */
function bfs(s, from, goals) {
  const start = key(from.r, from.c);
  if (goals.has(start)) return [[from.r, from.c]];
  const prev = new Map([[start, null]]);
  const q = [[from.r, from.c]];
  while (q.length) {
    const [r, c] = q.shift();
    for (const [nr, nc] of neighbors(r, c)) {
      const k = key(nr, nc);
      if (prev.has(k) || !isFree(s, nr, nc)) continue;
      prev.set(k, key(r, c));
      if (goals.has(k)) {
        const path = [];
        for (let cur = k; cur; cur = prev.get(cur)) path.unshift(cur.split(',').map(Number));
        return path;
      }
      q.push([nr, nc]);
    }
  }
  return null;
}

const minDist = (cell, units) => (units.length ? Math.min(...units.map((u) => manhattan(cell, u))) : 99);
const hand = (s, p) => s.cards[p].hand;
const cardOf = (s, p, type) => hand(s, p).find((c) => c.type === type) || null;

/** 대상을 처형 사정거리에 두는 칸으로 가는 첫 걸음: { cell, left(남은 걸음) } */
function stepToward(s, u, target) {
  if (hexDist(u, target) <= CONFIG.EXECUTE_RANGE) return null; // 이미 사정거리 안
  const goals = new Set();
  for (let r = 0; r < N; r++)
    for (let c = 0; c < N; c++)
      if (isFree(s, r, c) && hexDist({ r, c }, target) <= CONFIG.EXECUTE_RANGE) goals.add(key(r, c));
  const path = bfs(s, u, goals);
  if (!path || path.length < 2) return null;
  return { cell: path[1], left: path.length - 1 };
}

// -- 공용 원판 -------------------------------------
// 12시에 온 구슬은 그 턴의 플레이어가 쓴다. 좋은 구슬은 내 차례에 도착하는 칸에,
// 상대에게 갈 칸에는 약한 구슬만 놓는다.
const CARD_VALUE = {
  pinpoint: 6, scan: 5, compare: 4, zoneScan: 4, chain: 3.5, lineScan: 3.5, sonar: 3,
  remoteSwap: 3, swap: 2, shockwave: 2, tracker: 2, smoke: 1.5, barrier: 1,
};
// eslint-disable-next-line no-unused-vars
const valueOf = (type, s) => CARD_VALUE[type] || 1;

/** 원판 평가: 내게 올 구슬은 +, 상대에게 갈 구슬은 -, 가까울수록 크게 */
function wheelScore(s, me, wheel = s.wheel) {
  let score = 0;
  wheel.forEach((slot, i) => {
    if (!slot) return;
    const w = 1 + (CONFIG.WHEEL_SLOTS - fireDelayOf(i)) * 0.15;
    score += valueOf(slot.card.type, s) * w * (receiverOf(s, i) === me ? 1 : -1);
  });
  return score;
}
const fireDelayOf = (i) => CONFIG.WHEEL_SLOTS - i;

/** 내 차례에 도착하는 빈 칸 중 가장 빨리 오는 칸 */
function mySlot(s, me) {
  let best = -1;
  for (let i = 0; i < CONFIG.WHEEL_SLOTS; i++)
    if (!s.wheel[i] && receiverOf(s, i) === me && (best < 0 || fireDelayOf(i) < fireDelayOf(best))) best = i;
  return best;
}
const emptySlots = (s) => s.wheel.map((x, i) => (x ? -1 : i)).filter((i) => i >= 0);

/** 배치 단계: 가장 좋은 구슬을 내 칸에, 내 칸이 없으면 가장 약한 구슬을 상대 칸에 */
function planPlace(ai, s) {
  const { me } = ai;
  const all = [...hand(s, me)].sort((a, b) => valueOf(b.type, s) - valueOf(a.type, s));
  // 같은 구슬 한도에 걸리지 않는 구슬만 (빈 칸이면 칸 위치와 무관하게 판정된다)
  const free = emptySlots(s);
  const ok = all.filter((c) => canPutType(s, me, c.type, free[0]));
  const cards = ok.length ? ok : all;
  const mine = mySlot(s, me);
  if (mine >= 0) return { type: 'place', uid: cards[0].uid, slot: mine };
  // 상대에게 갈 칸이라면 가장 늦게 도착하는 칸에 (그 사이 배치를 바꿀 기회가 있다)
  const slot = free.reduce((a, b) => (fireDelayOf(b) > fireDelayOf(a) ? b : a), free[0]);
  return { type: 'place', uid: cards[cards.length - 1].uid, slot };
}

/**
 * 장착/교체: 보유 구슬로 원판 칸(12시 제외)을 바꿔 가장 이득이 큰 경우.
 * 빠진 구슬은 내 덱으로 가므로 보유 구슬 가치는 놓는 구슬만큼 줄어든다.
 */
function planLoad(ai, s, ts) {
  const { me } = ai;
  if (ts.loads >= T.LOADS_PER_TURN || ts.loadRoll >= T.LOAD_CHANCE) return null;
  const cards = hand(s, me);
  if (!cards.length || !canLoad(s)) return null;
  const base = wheelScore(s, me);
  let best = null;
  for (const c of cards)
    for (let i = 1; i < CONFIG.WHEEL_SLOTS; i++) {
      const old = s.wheel[i];
      if (old && old.card.type === c.type) continue;
      if (!canPutType(s, me, c.type, i)) continue;
      const w = [...s.wheel];
      w[i] = { card: c, by: me };
      const gain = wheelScore(s, me, w) - base - valueOf(c.type, s) * T.HAND_WEIGHT;
      if (!best || gain > best.gain) best = { uid: c.uid, slot: i, gain };
    }
  if (!best || best.gain < T.LOAD_MIN_GAIN) return null;
  ts.loads++;
  return { type: 'load', uid: best.uid, slot: best.slot };
}

/** 구슬 종류별 후보 대상 전부 */
function candidates(s, ai, type) {
  const theirs = aliveUnits(s, ai.opp).map((u) => u.id);
  switch (type) {
    case 'scan': {
      const need = scanCount(s, ai.me);
      return need ? combos(theirs, need).map((ids) => ({ ids })) : [];
    }
    case 'lineScan':
      return LINE_AXES.flatMap((axis) => lineIndices(axis).map((index) => ({ axis, index })));
    case 'zoneScan': {
      const out = [];
      for (let r = 0; r < N; r++) for (let c = 0; c < N; c++) out.push({ r, c });
      return out;
    }
    case 'sonar':
      return aliveUnits(s, ai.me).map((u) => ({ unit: u.id }));
    case 'compare':
      return combos(theirs, 2).map(([a, b]) => ({ a, b }));
    case 'chain':
    case 'pinpoint':
      return theirs.map((target) => ({ target }));
    default:
      return [];
  }
}

/** 결과 분포의 엔트로피 - 클수록 남은 본체 가설을 잘 가른다 */
function infoGain(s, ai, type, params) {
  const counts = new Map();
  for (const h of ai.hyps) {
    const r = infoResult(s, ai.me, type, params, hids(h));
    counts.set(r, (counts.get(r) || 0) + 1);
  }
  const total = ai.hyps.size || 1;
  let e = 0;
  for (const c of counts.values()) e -= (c / total) * Math.log2(c / total);
  return e;
}

/** 전술 구슬 대상 (치환 / 원격 치환 / 연막 / 충격파 / 추적 표식 / 장애물) */
function tacticParams(ai, s, ts, ctx, type) {
  const { me } = ai;
  const { myReals, myClones, ranked, prob } = ctx;
  const enemies = aliveUnits(s, ai.opp);
  const mine = aliveUnits(s, me);
  const exposed = myReals.find((u) => u.exposed);
  const minD = (u) => (enemies.length ? Math.min(...enemies.map((e) => hexDist(u, e))) : 99);
  switch (type) {
    case 'remoteSwap':
      if (exposed && myClones.length) {
        const far = myClones.reduce((a, b) => (minD(b) > minD(a) ? b : a));
        return { a: exposed.id, b: far.id, real: ts.swapRoll < T.REAL_SWAP_WHEN_EXPOSED };
      }
      return myReals.length && myClones.length ? { a: pick(myReals).id, b: pick(myClones).id, real: ts.bluffReal } : null;
    case 'swap': {
      const r = exposed || pick(myReals);
      const partners = r ? swapPartners(s, r.id).filter((id) => !isReal(s, me, id)) : [];
      if (r && partners.length) return { a: r.id, b: pick(partners), real: exposed ? ts.swapRoll < T.REAL_SWAP_WHEN_EXPOSED : ts.bluffReal };
      for (const u of shuffle(mine)) {
        const b = swapPartners(s, u.id)[0];
        if (b) return { a: u.id, b, real: false };
      }
      return null;
    }
    case 'smoke':
      return mine.length ? { unit: (exposed || pick(myReals.length ? myReals : mine)).id } : null;
    case 'shockwave': {
      // 옮길 수 있는 유닛 중: 내 본체에 가장 가까운 상대 유닛을 내 본체에서 가장 먼 빈칸으로,
      const ids = new Set(shockTargets(s, me));
      const free = [];
      for (let r = 0; r < N; r++) for (let c = 0; c < N; c++) if (isFree(s, r, c)) free.push({ r, c });
      if (!ids.size || !free.length) return null;
      const guard = myReals.length ? myReals : mine;
      const nearMine = (u) => Math.min(...guard.map((g) => hexDist(u, g)));
      const threats = enemies.filter((e) => ids.has(e.id)).sort((a, b) => nearMine(a) - nearMine(b));
      if (threats.length) {
        const to = free.reduce((a, b) => (nearMine(b) > nearMine(a) ? b : a));
        return { unit: threats[0].id, r: to.r, c: to.c };
      }
      return null;
    }
    case 'tracker': {
      const unsure = ranked.filter((u) => prob.get(u.id) < 0.99 && trackedBy(s, u) !== me);
      const t = unsure[0] || pick(enemies);
      return t ? { target: t.id } : null;
    }
    case 'barrier': {
      // 내 본체에게 다가오는 상대 길목을 막는다
      for (const r of myReals)
        for (const e of enemies.filter((x) => hexDist(x, r) <= 3)) {
          const path = bfs(s, e, new Set(neighbors(r.r, r.c).map(([a, b]) => key(a, b))));
          if (path && path.length >= 2 && canPlaceBarrier(s, ...path[1])) {
            // 둘째 칸은 길목 옆(내 본체에 가까운 쪽)으로
            const [br, bc] = path[1];
            const [r2, c2] = barrierSeconds(s, br, bc).sort((x, y) => hexDist({ r: x[0], c: x[1] }, r) - hexDist({ r: y[0], c: y[1] }, r))[0];
            return { r: br, c: bc, r2, c2 };
          }
        }
      for (let i = 0; i < 30; i++) {
        const r = Math.floor(Math.random() * N);
        const c = Math.floor(Math.random() * N);
        if (canPlaceBarrier(s, r, c)) {
          const [r2, c2] = barrierSeconds(s, r, c)[0];
          return { r, c, r2, c2 };
        }
      }
      return null;
    }
    default:
      return null;
  }
}

/** 12시에 온 구슬의 대상. 정보 구슬은 정보량(엔트로피)이 가장 큰 대상. 없으면 null(버림). */
function useParams(ai, s, ts, ctx, type) {
  if (!INFO_TYPES.has(type)) return tacticParams(ai, s, ts, ctx, type);
  let best = null;
  for (const params of shuffle(candidates(s, ai, type))) {
    const e = infoGain(s, ai, type, params);
    if (!best || e > best.e) best = { params, e };
  }
  return best ? best.params : null;
}
// -- 처형 (행동력 소모 없음) ------------------------
function planExecute(ai, s, ts, ctx) {
  const { myReals, myClones, prob } = ctx;
  const late = s.turn > T.LATE_TURN; // 장기전이면 공격적으로
  const realIds = new Set(myReals.map((u) => u.id));
  // 확정 대상 / 분신으로 유력 후보 찔러보기 (빗나가면 턴이 끝나므로 행동력을 다 쓴 뒤에 찌른다)
  const opts = executeOptions(s).map((o) => ({ ...o, p: prob.get(o.target) || 0, byClone: !realIds.has(o.attacker) }));
  opts.sort((a, b) => b.p - a.p || b.byClone - a.byClone);
  const sure = opts.find((o) => o.p > 0.99 && o.byClone) || opts.find((o) => o.p > 0.99);
  if (sure) return { type: 'execute', attacker: sure.attacker, target: sure.target };
  if (s.ap > 0) return null;
  // 처형 기회는 게임 전체에 EXECUTE_CHANCES 번. 남은 기회 - 남은 상대 본체 = 빗나가도 되는 횟수
  const spare = s.execLeft[ai.me] - (CONFIG.REALS - ai.killed.size);
  const probe = opts.find((o) =>
    spare <= 0
      ? o.p >= T.LAST_MISS_MIN || (late && o.p > 0 && ts.probeRoll < T.PROBE_CHANCE) // 장기전이면 가끔 도박
      : o.p > 0 && (o.p >= T.PROBE_MIN || (late && ts.probeRoll < T.PROBE_CHANCE)),
  );
  return probe ? { type: 'execute', attacker: probe.attacker, target: probe.target } : null;
}

// -- 행동 (1 AP) ------------------------------------
/** 말 1칸 이동(1 AP): 위협받는 본체는 멀리, 아니면 추격자를 유력 후보의 처형 사정거리 쪽으로 */
function planMove(ai, s, ctx) {
  const { myReals, myClones, ranked, target } = ctx;
  const enemies = aliveUnits(s, ai.opp);
  const late = s.turn > T.LATE_TURN || !myClones.length;
  const near = (cell) => (enemies.length ? Math.min(...enemies.map((e) => hexDist(cell, e))) : 99);
  const threatened = myReals.find((u) => !late && (u.exposed || near(u) <= CONFIG.EXECUTE_RANGE));
  if (threatened) {
    let best = null;
    for (const m of legalMoves(s, threatened.id)) {
      const gain = near(m) - near(threatened);
      if (gain >= 1 && (!best || gain > best.gain)) best = { m, gain };
    }
    if (best) return { type: 'move', unitId: threatened.id, r: best.m.r, c: best.m.c };
  }
  const hunters = myClones.length && !late ? myClones : [...myClones, ...myReals];
  for (const goal of target ? [target, ...ranked.slice(0, 3)] : ranked.slice(0, 3)) {
    let best = null;
    for (const h of hunters) {
      const st = stepToward(s, h, goal);
      if (st && (!best || st.left < best.st.left)) best = { h, st };
    }
    if (best) return { type: 'move', unitId: best.h.id, r: best.st.cell[0], c: best.st.cell[1] };
  }
  return null;
}

function planAction(ai, s, ts, ctx) {
  const { me } = ai;
  // 보유 구슬이 하나도 없으면 먼저 뽑고, 아니면 이동(추격/회피) 우선
  if (canDraw(s) && hand(s, me).length < 1) return { type: 'draw' };
  const mv = planMove(ai, s, ctx);
  if (mv) return mv;
  if (canDraw(s) && hand(s, me).length < T.DRAW_UNTIL + 1) return { type: 'draw' };
  return null;
}

/** 현재 상태에서 다음 액션 1개를 결정한다. */
export function decide(ai, s) {
  sync(ai, s);
  const { me } = ai;
  if (s.current !== me) return END;
  if (s.phase === 'order') return { type: 'order', first: Math.random() < 0.5 ? me : ai.opp };
  if (s.phase === 'placement') return planPlace(ai, s);
  if (s.phase !== 'play') return END;
  const ts = turnState(ai, s);
  const myAlive = aliveUnits(s, me);
  const myReals = myAlive.filter((u) => isReal(s, me, u.id));
  const prob = probabilities(ai, s);
  const ranked = aliveUnits(s, ai.opp)
    .filter((u) => prob.get(u.id) > 0)
    .sort((a, b) => prob.get(b.id) - prob.get(a.id));
  const myClones = myAlive.filter((u) => !isReal(s, me, u.id));
  // 추격 대상: 확률이 가장 높은 후보 중 내 분신에 가장 가까운 것
  const topP = ranked.length ? prob.get(ranked[0].id) : 0;
  const top = ranked.filter((u) => prob.get(u.id) >= topP - 0.05);
  const hunters = myClones.length ? myClones : myReals;
  const target = top.length ? top.reduce((a, b) => (minDist(b, hunters) < minDist(a, hunters) ? b : a)) : null;
  const ctx = { myReals, myClones, ranked, prob, target };
  // 발동 대기 구슬부터 사용 (같은 턴에 같은 구슬로 실패하면 버림)
  if (s.armed) {
    if (ts.useTried === s.armed.uid) return { type: 'skip' };
    ts.useTried = s.armed.uid;
    const params = useParams(ai, s, ts, ctx, s.armed.type);
    return params ? { type: 'activate', params } : { type: 'skip' };
  }
  const ex = planExecute(ai, s, ts, ctx);
  if (ex) return ex;
  if (canLoad(s)) {
    const a = planLoad(ai, s, ts);
    if (a) return a;
  }
  if (s.ap > 0) {
    const a = planAction(ai, s, ts, ctx);
    if (a) return a;
  }
  return END;
}
