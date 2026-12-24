// 추리 AI - 상대 본체와 함정의 '조합' 가설 기반.
// 가능한 (본체 쌍, 함정 쌍) = 12기 중 2기 x 남은 10기 중 2기 = 2970가지를 모두 들고 시작해
// 자신의 정보 구슬 결과와 처형 결과, 그리고 모두가 보는 사실(움직인 말은 함정이 아니다, 밀리지 않은 말은 함정이다)로 지워 나간다.
// 가설마다 믿는 정도(w)가 있다. 상대가 연막이나 위장을 쓴 뒤에는 결과를 다 믿지 않고 어긋나는 가설도 조금 남겨 둔다.
// 상대의 비밀 정보(s.real[opp], s.trap[opp], 상대 보유 구슬, 연막과 위장이 걸린 말)는 읽지 않는다.
// 한 턴 = 장착 1회 + 행동 1회(1칸 이동 또는 처형).
import { CONFIG, AI_TUNING as T } from './config.js';
import { getUnit, aliveUnits, isFree, neighbors, manhattan, hexDist, trackedBy, N, isReal, isTrap, isShielded, LINE_AXES, lineIndices } from './state.js';
import { executeOptions, canLoad, canDraw, receiverOf, legalMoves, canPutType } from './rules.js';
import { INFO_TYPES, infoResult, scanCount, shuffle, shockTargets, swapPartners, canPlaceBarrier, barrierSeconds, smokeTargets, disguiseTargets, marchUnits, marchCells } from './cards.js';

const END = Object.freeze({ type: 'end' });
const key = (r, c) => `${r},${c}`;
const pick = (arr) => arr[Math.floor(Math.random() * arr.length)];
const pair = (ids) => [...ids].sort();
const hkey = (h) => `${h.r.join('|')}/${h.t.join('|')}`;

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

/** 가설 = { r: 본체 쌍, t: 함정 쌍, w: 믿는 정도 }. known = 이미 아는 정체 (id -> 'real' | 'trap' | 'clone') */
function allHyps(pool, known) {
  const of = (role) => [...known].filter(([, k]) => k === role).map(([id]) => id);
  const [reals, traps] = [of('real'), of('trap')];
  const rest = pool.filter((id) => !known.has(id));
  const out = [];
  for (const r of combos(rest, Math.max(0, CONFIG.REALS - reals.length)))
    for (const t of combos(rest.filter((id) => !r.includes(id)), Math.max(0, CONFIG.TRAPS - traps.length))) out.push({ r: pair([...reals, ...r]), t: pair([...traps, ...t]), w: 1 });
  return out;
}

export function createAI(me) {
  const opp = 1 - me;
  return {
    me,
    opp,
    hyps: allHyps(CONFIG.START_UNITS.filter((u) => u.owner === opp).map((u) => u.id), new Map()),
    known: new Map(), // 처형되어 모두가 정체를 알게 된 상대 유닛
    oppSmokeUntil: -1, // 상대 연막이 유효할 수 있는 마지막 턴
    oppDisguiseUntil: -1, // 상대 위장이 유효할 수 있는 마지막 턴
    ts: null,
  };
}

export function pickRealBody(s, me) {
  return shuffle(aliveUnits(s, me))
    .slice(0, CONFIG.REALS)
    .map((u) => u.id);
}
/** 함정: 본체를 뺀 말 중에서. reals = 본체를 아직 판에 적지 않았으면 고른 것 */
export function pickTraps(s, me, reals = s.real[me]) {
  return shuffle(aliveUnits(s, me).filter((u) => !reals.includes(u.id)))
    .slice(0, CONFIG.TRAPS)
    .map((u) => u.id);
}

/** 가설마다 fn(h) 를 곱한다 (0 이면 지운다) */
function weigh(ai, fn) {
  ai.hyps = ai.hyps.filter((h) => (h.w *= Number(fn(h))) > 1e-9);
}
const swapped = (ids, a, b) => pair(ids.map((id) => (id === a ? b : id === b ? a : id)));

/** 상대의 연막이나 위장 때문에 이 결과가 틀렸을 수 있는가. r = 가설이 맞다면 나왔을 결과 */
function maybeMasked(ai, s, type, r, result) {
  const smoke = ai.oppSmokeUntil >= s.turn;
  const disguise = ai.oppDisguiseUntil >= s.turn;
  if (type === 'trapScan') return false; // 함정은 숨길 수 없다
  if (type === 'sonar' || type === 'compare') return smoke || disguise;
  if (r === 2 || result === 2) return false;
  return result ? disguise : smoke; // 없는데 있다고 나오면 위장, 있는데 없다고 나오면 연막
}

/** 이벤트 발생 직후의 상태로 호출되어 가설을 갱신한다. */
export function observe(ai, s, ev) {
  const { me, opp } = ai;
  switch (ev.type) {
    case 'scan':
      // 내 정보 구슬 결과: 같은 결과가 나왔을 가설만 남긴다 (연막이나 위장이 걸려 있을 수 있으면 나머지도 조금 믿는다)
      if (ev.player === me)
        weigh(ai, (h) => {
          const r = infoResult(s, me, ev.card, ev.params, h.r, h.t);
          return r === ev.result ? 1 : maybeMasked(ai, s, ev.card, r, ev.result) ? T.MASKED : 0;
        });
      break;
    case 'card':
      if (ev.player === opp && ev.card === 'smoke') ai.oppSmokeUntil = Math.max(ai.oppSmokeUntil, ev.until);
      if (ev.player === opp && ev.card === 'disguise') ai.oppDisguiseUntil = Math.max(ai.oppDisguiseUntil, ev.until);
      break;
    case 'swap':
      // 상대 치환: 진짜였을 수도 있으므로 두 말의 정체가 바뀐 가설도 추가 (표식으로 진짜/가짜를 알면 그쪽만)
      if (ev.player === opp) {
        const rv = ev.reveal && ev.reveal.player === me ? ev.reveal.real : null;
        if (rv === false) break;
        const q = rv === true ? 1 : 0.5;
        const next = new Map();
        const add = (h, w) => {
          const k = hkey(h);
          const o = next.get(k);
          if (o) o.w += w;
          else if (w > 0) next.set(k, { r: h.r, t: h.t, w });
        };
        for (const h of ai.hyps) {
          add(h, h.w * (1 - q));
          add({ r: swapped(h.r, ev.a, ev.b), t: h.t }, h.w * q);
        }
        ai.hyps = [...next.values()];
      }
      break;
    case 'execute':
      // 쓰러진 말의 정체는 모두가 안다. 상대가 내 함정에 걸려 잃은 본체도 드러난다
      if (ev.player === me) ai.known.set(ev.target, ev.role);
      else if (ev.lost) ai.known.set(ev.lost, 'real');
      break;
  }
  sync(ai, s);
}

function sync(ai, s) {
  // 모두가 보는 사실: 드러난 본체, 움직였거나 치환에 쓰인 말(함정 아님), 밀리지 않은 말(함정)
  const alive = aliveUnits(s, ai.opp);
  const pool = new Set(alive.map((u) => u.id));
  const exposed = alive.filter((u) => u.exposed).map((u) => u.id);
  const caught = alive.filter((u) => u.caught).map((u) => u.id);
  const free = new Set(alive.filter((u) => u.free).map((u) => u.id));
  const known = [...ai.known];
  const fits = (h) =>
    h.r.every((id) => pool.has(id) || ai.known.get(id) === 'real') &&
    h.t.every((id) => (pool.has(id) && !free.has(id)) || ai.known.get(id) === 'trap') &&
    known.every(([id, role]) => (role === 'real' ? h.r.includes(id) : role === 'trap' ? h.t.includes(id) : true)) &&
    exposed.every((id) => h.r.includes(id)) &&
    caught.every((id) => h.t.includes(id));
  ai.hyps = ai.hyps.filter(fits);
  // 안전장치: 남은 가설이 없으면 알려진 사실만으로 다시 구성
  if (!ai.hyps.length) {
    ai.hyps = allHyps([...pool], ai.known);
    const ok = ai.hyps.filter(fits);
    if (ok.length) ai.hyps = ok;
  }
  // 믿는 정도의 합을 1로
  const sum = ai.hyps.reduce((n, h) => n + h.w, 0) || 1;
  for (const h of ai.hyps) h.w /= sum;
}

/** 살아 있는 상대 유닛별 본체 확률 (role = 't' 면 함정 확률) */
export function probabilities(ai, s, role = 'r') {
  const prob = new Map(aliveUnits(s, ai.opp).map((u) => [u.id, 0]));
  const sum = ai.hyps.reduce((n, h) => n + h.w, 0) || 1;
  for (const h of ai.hyps) for (const id of h[role]) if (prob.has(id)) prob.set(id, prob.get(id) + h.w / sum);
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
  remoteSwap: 3, trapScan: 2.5, march: 2.5, swap: 2, shockwave: 2, tracker: 2, shield: 2, disguise: 2, smoke: 1.5, barrier: 1,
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
    case 'zoneScan':
    case 'trapScan': {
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

/** 결과 분포의 엔트로피 - 클수록 남은 가설을 잘 가른다. groups = 이 구슬이 구별하지 못하는 가설을 하나로 묶은 것 */
function infoGain(s, ai, type, params, groups) {
  const counts = new Map();
  let total = 0;
  for (const h of groups) {
    const r = infoResult(s, ai.me, type, params, h.r, h.t);
    counts.set(r, (counts.get(r) || 0) + h.w);
    total += h.w;
  }
  let e = 0;
  for (const c of counts.values()) e -= (c / total) * Math.log2(c / total);
  return e;
}
/** 본체만 찾는 구슬은 본체 쌍끼리, 함정 탐지는 함정 쌍끼리 묶는다 (2970가지를 하나하나 세지 않게) */
function groupsFor(ai, type) {
  if (type === 'compare' || type === 'pinpoint') return ai.hyps;
  const side = type === 'trapScan' ? 't' : 'r';
  const map = new Map();
  for (const h of ai.hyps) {
    const k = h[side].join('|');
    const o = map.get(k);
    if (o) o.w += h.w;
    else map.set(k, { r: [], t: [], [side]: h[side], w: h.w });
  }
  return [...map.values()];
}
/** 대조: 모든 쌍의 '같음' 확률을 한 번에 센다 */
function bestCompare(s, ai) {
  const ids = aliveUnits(s, ai.opp).map((u) => u.id);
  const n = ids.length;
  const same = new Float64Array(n * n);
  const role = new Uint8Array(n);
  for (const h of ai.hyps) {
    for (let i = 0; i < n; i++) role[i] = h.r.includes(ids[i]) ? 1 : h.t.includes(ids[i]) ? 2 : 0;
    for (let i = 0; i < n; i++) for (let j = i + 1; j < n; j++) if (role[i] === role[j]) same[i * n + j] += h.w;
  }
  let best = null;
  for (let i = 0; i < n; i++)
    for (let j = i + 1; j < n; j++) {
      const e = -Math.abs(same[i * n + j] - 0.5) + Math.random() * 1e-6; // 반반에 가까울수록 많이 알려 준다
      if (!best || e > best.e) best = { params: { a: ids[i], b: ids[j] }, e };
    }
  return best ? best.params : null;
}

/** 전술 구슬 대상 (치환 / 원격 치환 / 연막 / 충격파 / 추적 표식 / 장애물 / 위장 / 보호막 / 행군) */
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
      return mine.length ? { unit: (exposed || pick(myReals.length ? myReals : smokeTargets(s, me))).id } : null;
    case 'disguise': {
      // 상대가 덤벼들기 쉬운 앞쪽의 분신을 본체처럼
      const front = disguiseTargets(s, me).sort((a, b) => minD(a) - minD(b));
      return front.length ? { unit: pick(front.slice(0, 3)).id } : null;
    }
    case 'shield': {
      // 노려지는 본체를 지키거나, 앞에 나선 분신에 씌워 속인다
      const danger = exposed || myReals.filter((u) => minD(u) <= 2).sort((a, b) => minD(a) - minD(b))[0];
      if (danger && (danger.exposed || ts.swapRoll < 0.65)) return { unit: danger.id };
      const front = [...(myClones.length ? myClones : mine)].sort((a, b) => minD(a) - minD(b));
      return front.length ? { unit: pick(front.slice(0, 2)).id } : null;
    }
    case 'march':
      return planMarch(ai, s, ctx);
    case 'shockwave': {
      // 옮길 수 있는 유닛 중: 내 본체에 가장 가까운 상대 유닛을 내 본체에서 가장 먼 빈칸으로,
      const ids = new Set(shockTargets(s, me));
      const free = [];
      for (let r = 0; r < N; r++) for (let c = 0; c < N; c++) if (isFree(s, r, c)) free.push({ r, c });
      if (!ids.size || !free.length) return null;
      const guard = myReals.length ? myReals : mine;
      const nearMine = (u) => Math.min(...guard.map((g) => hexDist(u, g)));
      const threats = enemies.filter((e) => ids.has(e.id) && ctx.traps.get(e.id) < 0.95).sort((a, b) => nearMine(a) - nearMine(b));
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
  if (type === 'compare') return bestCompare(s, ai);
  const groups = groupsFor(ai, type);
  let best = null;
  for (const params of shuffle(candidates(s, ai, type))) {
    const e = infoGain(s, ai, type, params, groups);
    if (!best || e > best.e) best = { params, e };
  }
  return best ? best.params : null;
}
// -- 처형 (행동력 소모 없음) ------------------------
function planExecute(ai, s, ts, ctx) {
  const { myReals, prob, traps } = ctx;
  const late = s.turn > T.LATE_TURN; // 장기전이면 공격적으로
  const realIds = new Set(myReals.map((u) => u.id));
  // 확정 대상 / 분신으로 유력 후보 찔러보기 (빗나가면 턴이 끝나므로 행동력을 다 쓴 뒤에 찌른다)
  // 함정이면 내 본체를 잃는다: 함정일 확률만큼 덜 내킨다 (본체가 하나 남았으면 두 배)
  const fear = T.TRAP_FEAR * (myReals.length > 1 ? 1 : 2);
  const opts = executeOptions(s).map((o) => ({ ...o, p: prob.get(o.target) || 0, q: (prob.get(o.target) || 0) - fear * (traps.get(o.target) || 0), byClone: !realIds.has(o.attacker) }));
  opts.sort((a, b) => b.q - a.q || b.byClone - a.byClone);
  const sure = opts.find((o) => o.p > 0.99 && o.byClone) || opts.find((o) => o.p > 0.99);
  if (sure) return { type: 'execute', attacker: sure.attacker, target: sure.target };
  if (s.ap > 0) return null;
  // 처형 기회는 게임 전체에 EXECUTE_CHANCES 번. 남은 기회 - 남은 상대 본체 = 빗나가도 되는 횟수
  const spare = s.execLeft[ai.me] - (CONFIG.REALS - [...ai.known.values()].filter((k) => k === 'real').length);
  const probe = opts.find((o) =>
    spare <= 0
      ? o.q >= T.LAST_MISS_MIN || (late && o.p > 0 && o.q > -0.4 && ts.probeRoll < T.PROBE_CHANCE) // 장기전이면 가끔 도박
      : o.p > 0 && (o.q >= T.PROBE_MIN || (late && o.q > -0.2 && ts.probeRoll < T.PROBE_CHANCE)),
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

/** 행군: 위협받는 본체를 먼저 빼내고, 남는 걸음은 추격에 쓴다 */
function planMarch(ai, s, ctx) {
  const { me } = ai;
  const t = { ...s, units: s.units.map((u) => ({ ...u })) }; // 옮겨 가며 다음 걸음을 찾을 사본
  const moves = [];
  const go = (id, r, c) => {
    if (!marchCells(s, me, id, moves).some(([a, b]) => a === r && b === c)) return;
    moves.push({ id, r, c });
    const u = getUnit(t, id);
    [u.r, u.c] = [r, c];
  };
  const enemies = aliveUnits(s, ai.opp);
  const near = (cell) => (enemies.length ? Math.min(...enemies.map((e) => hexDist(cell, e))) : 99);
  for (const r of ctx.myReals.filter((u) => u.exposed || near(u) <= CONFIG.EXECUTE_RANGE)) {
    const to = marchCells(s, me, r.id, moves).sort((a, b) => near({ r: b[0], c: b[1] }) - near({ r: a[0], c: a[1] }))[0];
    if (to && near({ r: to[0], c: to[1] }) > near(r)) go(r.id, ...to);
  }
  for (const goal of ctx.target ? [ctx.target, ...ctx.ranked.slice(0, 3)] : ctx.ranked.slice(0, 3))
    while (moves.length < CONFIG.MARCH_UNITS) {
      const steps = ctx.myClones
        .filter((h) => !moves.some((m) => m.id === h.id))
        .map((h) => ({ h, st: stepToward(t, getUnit(t, h.id), goal) }))
        .filter((x) => x.st)
        .sort((a, b) => a.st.left - b.st.left);
      if (!steps.length || steps[0].st.left > 6) break;
      const before = moves.length;
      go(steps[0].h.id, ...steps[0].st.cell);
      if (moves.length === before) break;
    }
  if (moves.length) return { moves };
  const u = pick(marchUnits(s, me).filter((id) => !isReal(s, me, id)));
  if (!u) return null;
  const [r, c] = pick(marchCells(s, me, u));
  return { moves: [{ id: u, r, c }] };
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
  const traps = probabilities(ai, s, 't');
  const worth = (u) => prob.get(u.id) - 0.5 * traps.get(u.id) - (isShielded(s, u) ? 0.1 : 0);
  const ranked = aliveUnits(s, ai.opp)
    .filter((u) => prob.get(u.id) > 0)
    .sort((a, b) => worth(b) - worth(a));
  // 함정은 움직이지도 치환하지도 못하므로 일손(myClones)에서 뺀다
  const myClones = myAlive.filter((u) => !isReal(s, me, u.id) && !isTrap(s, me, u.id));
  // 추격 대상: 가장 유력한 후보 중 내 분신에 가장 가까운 것
  const topP = ranked.length ? worth(ranked[0]) : 0;
  const top = ranked.filter((u) => worth(u) >= topP - 0.05);
  const hunters = myClones.length ? myClones : myReals;
  const target = top.length ? top.reduce((a, b) => (minDist(b, hunters) < minDist(a, hunters) ? b : a)) : null;
  const ctx = { myReals, myClones, ranked, prob, traps, target };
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
