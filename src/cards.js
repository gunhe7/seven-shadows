// 특수 구슬 시스템: 구슬 정의 / 덱 구성 / 대상 판정 / 효과 처리 (DOM 의존성 없음)
// 정보 구슬(INFO_TYPES): 상대 본체를 추리. 결과는 사용한 플레이어만 본다.
// 전술 구슬: 치환 / 원격 치환 / 충격파 / 연막 / 추적 표식 / 장애물 설치.
// 효과 처리는 검증을 모두 끝낸 뒤에만 상태를 변경한다.
import { CONFIG } from './config.js';
import {
  HEX_DIRS,
  stepHex,
  LINE_AXES,
  lineIndices,
  inLine,
  getUnit,
  unitAt,
  isFree,
  inBounds,
  aliveUnits,
  isAdjacent,
  neighbors,
  hexDist,
  isSmoked,
  opponent,
  playerName,
  coordLabel,
  lineLabel,
} from './state.js';

/** 스캔 구슬로 골라야 하는 상대 유닛 수 (남은 유닛이 적으면 그만큼) */
export const scanCount = (s, p) => Math.min(CONFIG.SCAN_UNITS, aliveUnits(s, opponent(p)).length);

const R = CONFIG.ZONE_RADIUS;
export const CARD_DEFS = Object.freeze({
  scan: {
    name: '스캔',
    desc: `상대 유닛 ${CONFIG.SCAN_UNITS}기를 골라 그중에 본체가 있는지 없는지 판독합니다.`,
    steps: [`스캔할 상대 유닛 ${CONFIG.SCAN_UNITS}기 선택`],
  },
  lineScan: {
    name: '라인 스캔',
    desc: '가로 한 줄이나 비스듬한 한 줄을 골라, 그 줄 전체에 본체가 있는지 없는지 판독합니다.',
    steps: ['스캔할 줄 선택 (R 키로 방향 전환)'],
  },
  zoneScan: {
    name: '구역 탐지',
    desc: `칸 하나를 골라 그 칸과 둘레 ${R}칸(최대 ${1 + 3 * R * (R + 1)}칸) 안에 본체가 있는지 없는지 판독합니다.`,
    steps: ['탐지할 구역의 가운데 칸 선택'],
  },
  sonar: {
    name: '음파 탐지',
    desc: '내 말 하나를 골라, 그 말에서 가장 가까운 상대 본체까지 몇 칸인지 알아냅니다.',
    steps: ['음파를 쏠 내 말 선택'],
  },
  compare: {
    name: '대조',
    desc: '상대 유닛 2기를 골라 둘의 정체가 같은지(둘 다 본체 또는 둘 다 분신) 다른지 알아냅니다.',
    steps: ['첫 번째 상대 유닛 선택', '두 번째 상대 유닛 선택'],
  },
  chain: {
    name: '연쇄 탐지',
    desc: '상대 유닛 하나를 골라, 그 유닛과 맞닿은 상대 유닛들 중에 본체가 있는지 없는지 판독합니다(고른 유닛 자신은 제외).',
    steps: ['기준이 될 상대 유닛 선택'],
  },
  pinpoint: {
    name: '정밀 판별',
    desc: '상대 유닛 하나가 본체인지 분신인지 정확히 알아냅니다. 주머니에 적게 들어 있는 귀한 구슬입니다.',
    steps: ['판별할 상대 유닛 선택'],
  },
  swap: {
    name: '치환',
    desc: '맞닿은 내 유닛 2기의 정체를 바꾸거나(진짜), 바꾸는 척만 합니다(가짜). 대상의 노출은 항상 해제됩니다.',
    steps: ['첫 번째 내 유닛 선택', '인접한 두 번째 내 유닛 선택'],
  },
  remoteSwap: {
    name: '원격 치환',
    desc: '거리와 관계없이 내 유닛 2기로 치환합니다. 진짜/가짜를 고를 수 있고 노출은 항상 해제됩니다.',
    steps: ['첫 번째 내 유닛 선택', '두 번째 내 유닛 선택'],
  },
  shockwave: {
    name: '충격파',
    desc: '내 유닛과 맞닿은 상대 유닛 하나를 골라, 원하는 빈칸 아무 곳으로 옮깁니다.',
    steps: ['옮길 상대 유닛 선택 (내 유닛과 맞닿은 유닛)', '보낼 빈칸 선택'],
  },
  smoke: {
    name: '연막',
    desc: '내 유닛 1기를 3턴 동안 숨깁니다(노출도 해제). 상대가 그 유닛을 스캔해도 분신으로 보여 본체인지 알아차리지 못합니다. 어느 말에 썼는지는 비밀입니다.',
    steps: ['연막을 씌울 내 유닛 선택'],
  },
  tracker: {
    name: '추적 표식',
    desc: '상대 유닛 1기에 5턴 동안 몰래 표식을 붙입니다. 그 유닛이 치환에 쓰이면 진짜/가짜를 알 수 있습니다. 상대는 어느 말인지 모릅니다.',
    steps: ['표식을 붙일 상대 유닛 선택'],
  },
  barrier: {
    name: '장애물 설치',
    desc: '맞닿은 빈칸 2개에 장애물을 세웁니다(3라운드 유지). 이동과 충격파를 막습니다.',
    steps: ['장애물을 세울 첫 번째 빈칸 선택', '맞닿은 두 번째 빈칸 선택'],
  },
});

const OK = Object.freeze({ ok: true });
const fail = (error) => ({ ok: false, error });

export function shuffle(arr, rand = Math.random) {
  const a = [...arr];
  for (let i = a.length - 1; i > 0; i--) {
    const j = Math.floor(rand() * (i + 1));
    [a[i], a[j]] = [a[j], a[i]];
  }
  return a;
}

export function buildDeck(player) {
  const deck = [];
  let i = 0;
  for (const [type, n] of Object.entries(CONFIG.DECK))
    for (let k = 0; k < n; k++) deck.push({ uid: `${player}-${i++}`, type });
  return shuffle(deck);
}

const enemyAlive = (s, p, id) => {
  const u = getUnit(s, id);
  return u && u.alive && u.owner !== p ? u : null;
};
const ownAlive = (s, p, id) => {
  const u = getUnit(s, id);
  return u && u.alive && u.owner === p ? u : null;
};

/** 구역 탐지 범위 안의 칸들 */
export function zoneCells(r, c) {
  const out = [];
  for (let a = r - R; a <= r + R; a++)
    for (let b = c - R - 1; b <= c + R + 1; b++) if (inBounds(a, b) && hexDist({ r, c }, { r: a, c: b }) <= R) out.push([a, b]);
  return out;
}

/** 상대 본체를 추리하는 정보 구슬 (결과가 있는 구슬) */
export const INFO_TYPES = new Set(['scan', 'lineScan', 'zoneScan', 'sonar', 'compare', 'chain', 'pinpoint']);

/** 충격파로 옮길 수 있는 유닛: 내 유닛과 맞닿은 살아 있는 상대 유닛 */
export function shockTargets(s, p) {
  const mine = aliveUnits(s, p);
  return aliveUnits(s, opponent(p)).filter((u) => mine.some((m) => isAdjacent(m, u))).map((u) => u.id);
}

/** (이전 충격파) 밀어내기 판정 - 지금은 쓰지 않지만 호환을 위해 남겨 둔다 */
export function shockwavePushes(s, unitId) {
  const u = getUnit(s, unitId);
  if (!u || !u.alive) return [];
  const out = [];
  for (let d = 0; d < HEX_DIRS.length; d++) {
    const [or, oc] = stepHex(u.r, u.c, d, 1);
    const o = unitAt(s, or, oc);
    if (!o || o.owner === u.owner) continue;
    const [r, c] = stepHex(u.r, u.c, d, 2);
    out.push({ id: o.id, to: isFree(s, r, c) ? [r, c] : null });
  }
  return out;
}

export function swapPartners(s, unitId) {
  const u = getUnit(s, unitId);
  if (!u || !u.alive) return [];
  return aliveUnits(s, u.owner)
    .filter((o) => o.id !== u.id && isAdjacent(o, u))
    .map((o) => o.id);
}

/** 장애물 첫 칸: 빈칸이고, 맞닿은 빈칸이 하나라도 있어야 한다 */
export const barrierSeconds = (s, r, c) => neighbors(r, c).filter(([a, b]) => isFree(s, a, b));
export const canPlaceBarrier = (s, r, c) => isFree(s, r, c) && barrierSeconds(s, r, c).length > 0;

/** 연쇄 탐지: 기준 유닛과 맞닿은 같은 편 유닛들 */
export const chainMembers = (s, target) =>
  aliveUnits(s, target.owner).filter((u) => u.id !== target.id && hexDist(u, target) === 1);

/**
 * 정보 구슬의 결과. reals = 상대 본체라고 가정하는 유닛 id 목록(실제 판정과 AI 가설 검증에 같이 쓴다).
 * 살아 있는 본체만 센다. p = 구슬을 쓴 플레이어.
 * smoke = true 면 연막 중인 본체는 분신처럼 보인다(실제 판정용. AI는 연막 대상을 모르므로 false).
 */
export function infoResult(s, p, type, params, reals, smoke = false) {
  const alive = reals.map((id) => getUnit(s, id)).filter((u) => u && u.alive && !(smoke && isSmoked(s, u)));
  const has = (id) => alive.some((u) => u.id === id);
  switch (type) {
    // 범위형 정보 구슬은 본체가 '있는지 없는지'만 알려 준다 (1 = 있음, 0 = 없음)
    case 'scan':
      return params.ids.some(has) ? 1 : 0;
    case 'lineScan':
      return alive.some((u) => inLine(u, params.axis, params.index)) ? 1 : 0;
    case 'zoneScan':
      return alive.some((u) => hexDist(u, params) <= R) ? 1 : 0;
    case 'sonar': {
      const me = getUnit(s, params.unit);
      return alive.length ? Math.min(...alive.map((u) => hexDist(u, me))) : 0;
    }
    case 'compare':
      return has(params.a) === has(params.b) ? 1 : 0;
    case 'chain':
      return chainMembers(s, getUnit(s, params.target)).some((u) => has(u.id)) ? 1 : 0;
    case 'pinpoint':
      return has(params.target) ? 1 : 0;
    default:
      return 0;
  }
}

/** 결과를 사람이 읽는 문장으로 */
export function infoText(type, result) {
  switch (type) {
    case 'sonar':
      return result ? `가장 가까운 본체까지 ${result}칸` : '본체 없음';
    case 'compare':
      return result ? '같음 (둘 다 본체 또는 둘 다 분신)' : '다름 (하나만 본체)';
    case 'pinpoint':
      return result ? '본체!' : '분신';
    default:
      return result ? '본체 있음' : '본체 없음';
  }
}

/** 구슬을 쓸 수 있는 대상이 하나라도 있는지 (UI 비활성 표시 / AI용) */
export function cardPlayable(s, p, type) {
  const theirs = aliveUnits(s, opponent(p));
  const mine = aliveUnits(s, p);
  switch (type) {
    case 'swap':
      return mine.some((u) => swapPartners(s, u.id).length);
    case 'remoteSwap':
      return mine.length >= 2;
    case 'shockwave':
      return shockTargets(s, p).length > 0;
    case 'smoke':
    case 'barrier':
      return true;
    case 'compare':
      return theirs.length >= 2;
    case 'sonar':
      return aliveUnits(s, p).length > 0 && theirs.length > 0;
    default:
      return theirs.length > 0;
  }
}

/** 공개 기록(로그/보드 표시)용: 어떤 대상을 골랐는지 */
function publicPart(s, type, params) {
  switch (type) {
    case 'scan':
      return { kind: 'units', ids: [...params.ids].sort(), label: [...params.ids].sort().join(', ') };
    case 'lineScan':
      return { kind: 'line', axis: params.axis, index: params.index, label: lineLabel(params.axis, params.index) };
    case 'zoneScan':
      return { kind: 'cells', cells: zoneCells(params.r, params.c), label: `${coordLabel(params.r, params.c)} 둘레` };
    case 'sonar':
      return { kind: 'units', ids: [params.unit], label: `${params.unit}에서` };
    case 'compare': {
      const ids = [params.a, params.b].sort();
      return { kind: 'units', ids, label: ids.join(', ') };
    }
    case 'chain':
      return { kind: 'units', ids: [params.target, ...chainMembers(s, getUnit(s, params.target)).map((u) => u.id)], label: `${params.target} 주변` };
    case 'pinpoint':
      return { kind: 'units', ids: [params.target], label: params.target };
    default:
      return { kind: 'units', ids: [], label: '' };
  }
}

/** 대상 검증 - 문제가 있으면 오류 문장, 없으면 null */
function validate(s, p, type, params) {
  switch (type) {
    case 'scan': {
      const ids = [...new Set(params.ids || [])];
      const need = scanCount(s, p);
      if (ids.length !== need || !ids.every((id) => enemyAlive(s, p, id))) return `스캔할 상대 유닛 ${need}기를 선택하세요.`;
      params.ids = ids;
      return null;
    }
    case 'lineScan':
      return LINE_AXES.includes(params.axis) && lineIndices(params.axis).includes(params.index) ? null : '스캔할 줄을 선택하세요.';
    case 'zoneScan':
      return inBounds(params.r, params.c) ? null : '보드 칸을 선택하세요.';
    case 'sonar':
      return ownAlive(s, p, params.unit) ? null : '내 말을 선택하세요.';
    case 'compare':
      return params.a !== params.b && enemyAlive(s, p, params.a) && enemyAlive(s, p, params.b) ? null : '서로 다른 상대 유닛 2기를 선택하세요.';
    case 'chain':
    case 'pinpoint':
      return enemyAlive(s, p, params.target) ? null : '상대 유닛을 선택하세요.';
    default:
      return `알 수 없는 구슬: ${type}`;
  }
}

// -- 효과 처리 ------------------------------------
/** 전술 구슬 (치환 / 원격 치환 / 충격파 / 연막 / 추적 표식 / 장애물) */
function resolveTactic(s, p, type, params, api) {
  const name = playerName(p);
  switch (type) {
    case 'swap': {
      const a = ownAlive(s, p, params.a);
      const b = ownAlive(s, p, params.b);
      if (!a || !b || !isAdjacent(a, b)) return fail('맞닿은 내 유닛 2기를 선택하세요.');
      return api.swap(p, a.id, b.id, !!params.real, false);
    }
    case 'remoteSwap':
      return api.swap(p, params.a, params.b, !!params.real, true);
    case 'shockwave': {
      const t = getUnit(s, params.unit);
      if (!t || !t.alive || !shockTargets(s, p).includes(t.id)) return fail('내 유닛과 맞닿은 상대 유닛을 고르세요.');
      const { r, c } = params;
      if (!inBounds(r, c) || !isFree(s, r, c)) return fail('비어 있는 칸으로만 옮길 수 있습니다.');
      const from = coordLabel(t.r, t.c);
      const dest = coordLabel(r, c);
      [t.r, t.c] = [r, c];
      api.emit(
        { type: 'card', card: type, player: p, unit: t.id, owner: t.owner, from, dest, to: [r, c] },
        `${name} 충격파 - ${t.id} [${from}]{arrow}[${dest}]`,
      );
      return OK;
    }
    case 'smoke': {
      const u = ownAlive(s, p, params.unit);
      if (!u) return fail('내 유닛을 선택하세요.');
      u.exposed = false;
      u.smokeUntil = s.turn + CONFIG.SMOKE_TURNS;
      // 대상 유닛은 공개 이벤트/로그에 남기지 않는다.
      api.emit({ type: 'card', card: type, player: p, until: u.smokeUntil }, `${name} 연막 사용`, [
        { player: p, text: `대상 ${u.id}`, kind: 'card' },
      ]);
      return OK;
    }
    case 'tracker': {
      const t = enemyAlive(s, p, params.target);
      if (!t) return fail('상대 유닛을 선택하세요.');
      t.tracked = { by: p, until: s.turn + CONFIG.TRACKER_TURNS };
      // 어느 말인지는 공개 이벤트/로그에 남기지 않는다 (알면 그 말을 치환하지 않는다)
      api.emit({ type: 'card', card: type, player: p, until: t.tracked.until }, `${name} 추적 표식 사용`, [
        { player: p, text: `대상 ${t.id}`, kind: 'card' },
      ]);
      return OK;
    }
    case 'barrier': {
      const { r, c, r2, c2 } = params;
      if (!canPlaceBarrier(s, r, c)) return fail('맞닿은 빈칸이 있는 빈칸을 고르세요.');
      if (!barrierSeconds(s, r, c).some(([a, b]) => a === r2 && b === c2)) return fail('첫 칸과 맞닿은 빈칸을 고르세요.');
      const until = s.turn + CONFIG.BARRIER_TURNS;
      s.barriers.push({ r, c, by: p, until }, { r: r2, c: c2, by: p, until });
      api.emit({ type: 'card', card: type, player: p, r, c, r2, c2, until }, `${name} 장애물 설치 [${coordLabel(r, c)}, ${coordLabel(r2, c2)}]`);
      return OK;
    }
    default:
      return fail(`알 수 없는 구슬: ${type}`);
  }
}

/** @param api { emit(ev,text,privates), swap(p,a,b,real,remote) } */
export function resolveCard(s, p, type, params, api) {
  if (!INFO_TYPES.has(type)) return resolveTactic(s, p, type, params, api);
  const err = validate(s, p, type, params);
  if (err) return fail(err);
  const opp = opponent(p);
  const result = infoResult(s, p, type, params, s.real[opp], true);
  // 연막이 결과를 바꿨으면 연막의 주인에게만 알려 준다. 구슬을 쓴 쪽에는 아무 표시도 남지 않는다
  const veiled = result === infoResult(s, p, type, params, s.real[opp]) ? [] : aliveUnits(s, opp).filter((u) => s.real[opp].includes(u.id) && isSmoked(s, u)).map((u) => u.id);
  const pub = publicPart(s, type, params);
  s.scans.push({ player: p, ...pub, turn: s.turn });
  const name = CARD_DEFS[type].name;
  api.emit(
    { type: 'scan', card: type, player: p, params: { ...params }, ...pub, result },
    `${playerName(p)} ${name}${pub.label ? ` - ${pub.label}` : ''}`,
    [{ player: p, text: infoText(type, result), kind: type === 'compare' || type === 'sonar' ? 'card' : result ? 'hit' : 'miss' }, ...(veiled.length ? [{ player: opp, text: veiled.join(', '), kind: 'veil' }] : [])],
  );
  return OK;
}
