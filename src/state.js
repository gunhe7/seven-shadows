// 순수 게임 상태 + 조회 헬퍼 (DOM 의존성 없음)
import { CONFIG } from './config.js';

export const N = CONFIG.BOARD_SIZE;
export const COL_LABELS = 'ABCDEFGHI';

/**
 * 시작 위치: 각 진영(중앙선 기준 자기 쪽 4줄)의 빈칸 중 무작위.
 * 이름(A1..A12)은 보기 쉽게 자기 쪽 끝 줄부터, 같은 줄은 왼쪽부터 붙인다. count = 한 편의 말 수 (단계 모드는 적게)
 */
export function randomStartUnits(rand = Math.random, count = Infinity) {
  return [0, 1].flatMap((p) => {
    const cells = CONFIG.START_ROWS[p].flatMap((r) => Array.from({ length: N }, (_, c) => [r, c]));
    for (let i = cells.length - 1; i > 0; i--) {
      const j = Math.floor(rand() * (i + 1));
      [cells[i], cells[j]] = [cells[j], cells[i]];
    }
    const mine = CONFIG.START_UNITS.filter((u) => u.owner === p).slice(0, count);
    const spots = cells
      .slice(0, mine.length)
      .sort((a, b) => (p === 0 ? b[0] - a[0] : a[0] - b[0]) || a[1] - b[1]);
    return mine.map((u, i) => ({ ...u, r: spots[i][0], c: spots[i][1] }));
  });
}

export function createGame(mode, rand = Math.random, count = Infinity) {
  return {
    mode, // 'ai' | 'hotseat'
    phase: 'setup', // 'setup' | 'play' | 'over'
    setupPlayer: 0,
    turn: 0,
    current: 0,
    execLeft: [CONFIG.EXECUTE_CHANCES, CONFIG.EXECUTE_CHANCES], // 남은 처형 기회 (공개)
    executedThisTurn: false, // 처형은 한 턴에 한 번
    ap: 0,// 이번 턴 남은 행동력 (이동 / 구슬 뽑기 / 원판 교체 = 각 1)
    armed: null, // 12시에 와서 이번 차례인 플레이어가 사용할 수 있는 구슬 (공개)
    wheel: Array(CONFIG.WHEEL_SLOTS).fill(null), // 공용 원판 (공개): { card, by }
    blue: 0, // 동전 던지기로 정한 선공 플레이어 (이름은 예전 규칙에서 남은 것)
    units: randomStartUnits(rand, count).map((u) => ({
      ...u,
      alive: true,
      exposed: false,
      smokeUntil: -1, // 비밀: 소유자만 앎
      disguiseUntil: -1, // 비밀: 위장한 분신. 소유자만 앎
      shieldUntil: -1, // 공개: 보호막이 있는 동안은 처형할 수 없다
      free: false, // 공개: 움직인 적이 있거나 치환에 쓰여서 함정이 아님이 분명한 말
      caught: false, // 공개: 충격파에 밀리지 않아 함정으로 드러난 말
      tracked: null, // { by, until } - 비밀: 붙인 사람만 앎
    })),
    real: [[], []], // 비밀: 각 플레이어 본체 id 목록 (처형된 본체도 남는다)
    trap: [[], []], // 비밀: 각 플레이어 함정 id 목록 (처형된 함정도 남는다)
    cards: [
      { deck: [], hand: [], discard: [] },
      { deck: [], hand: [], discard: [] },
    ],
    barriers: [], // { r, c, by, until } - 공개 (구슬로 설치한 장애물)
    scans: [], // { player, kind:'units'|'line', ids | axis, index, turn } - 공개
    log: [], // { id, turn, player, type, card, text, privates:[{player,text,kind}] }
    events: [],
    seq: 0,
    winner: null,
    winReason: null,
  };
}

// -- 벌집(육각) 보드 ------------------------------------------------
// 뾰족한 위쪽 육각형, 홀수 행이 반 칸 오른쪽으로 밀린 배치 (odd-r).
// 거리/직선 계산은 축 좌표(q, r)로 한다: q = c - floor(r / 2).
const par = (r) => ((r % 2) + 2) % 2;
export const toAxial = (r, c) => [c - (r - par(r)) / 2, r];
export const fromAxial = (q, r) => [r, q + (r - par(r)) / 2];
/** 6방향 (축 좌표 dq, dr): 동, 서, 북동, 북서, 남동, 남서 */
export const HEX_DIRS = [
  [1, 0],
  [-1, 0],
  [1, -1],
  [0, -1],
  [0, 1],
  [-1, 1],
];
/** (r, c)에서 방향 d로 k칸 */
export function stepHex(r, c, d, k = 1) {
  const [q, rr] = toAxial(r, c);
  const [dq, dr] = HEX_DIRS[d];
  return fromAxial(q + dq * k, rr + dr * k);
}
export function hexDist(a, b) {
  const [aq, ar] = toAxial(a.r, a.c);
  const [bq, br] = toAxial(b.r, b.c);
  const dq = aq - bq;
  const dr = ar - br;
  return (Math.abs(dq) + Math.abs(dr) + Math.abs(dq + dr)) / 2;
}

const PILLAR_SET = new Set(CONFIG.PILLARS.map(([r, c]) => `${r},${c}`));

export const inBounds = (r, c) => r >= 0 && r < N && c >= 0 && c < N;
export const activeBarriers = (s) => s.barriers.filter((b) => b.until >= s.turn);
export const isObstacle = (s, r, c) =>
  PILLAR_SET.has(`${r},${c}`) || s.barriers.some((b) => b.until >= s.turn && b.r === r && b.c === c);
export const getUnit = (s, id) => s.units.find((u) => u.id === id) || null;
export const unitAt = (s, r, c) => s.units.find((u) => u.alive && u.r === r && u.c === c) || null;
export const isFree = (s, r, c) => inBounds(r, c) && !isObstacle(s, r, c) && !unitAt(s, r, c);
export const aliveUnits = (s, owner) =>
  s.units.filter((u) => u.alive && (owner === undefined || u.owner === owner));
export const isAdjacent = (a, b) => hexDist(a, b) === 1;
/** 보드 거리 (육각 칸 수). 예전 이름을 유지한다. */
export const manhattan = hexDist;
export const neighbors = (r, c) =>
  HEX_DIRS.map((_, d) => stepHex(r, c, d)).filter(([a, b]) => inBounds(a, b));

// 라인 스캔 축: 'row' = 가로 줄(r 고정), 'q' = 사선 \ (q 고정), 's' = 사선 / (q + r 고정)
export const LINE_AXES = ['row', 'q', 's'];
export function lineIndex(axis, r, c) {
  const [q] = toAxial(r, c);
  return axis === 'row' ? r : axis === 'q' ? q : q + r;
}
export const inLine = (u, axis, index) => lineIndex(axis, u.r, u.c) === index;
/** 한 줄에 속한 칸 목록 (위에서 아래로) */
export function lineCells(axis, index) {
  const out = [];
  for (let r = 0; r < N; r++) for (let c = 0; c < N; c++) if (lineIndex(axis, r, c) === index) out.push([r, c]);
  return out;
}
/** 축마다 보드에 존재하는 모든 줄 번호 */
export function lineIndices(axis) {
  const set = new Set();
  for (let r = 0; r < N; r++) for (let c = 0; c < N; c++) set.add(lineIndex(axis, r, c));
  return [...set].sort((a, b) => a - b);
}

export const isSmoked = (s, u) => u.smokeUntil >= s.turn;
export const isDisguised = (s, u) => u.disguiseUntil >= s.turn;
export const isShielded = (s, u) => u.shieldUntil >= s.turn;
export const trackedBy = (s, u) => (u.tracked && u.tracked.until >= s.turn ? u.tracked.by : null);

/** 본체 판정 / 생존 본체 / 처형된(공개된) 본체 수 */
export const isReal = (s, p, id) => s.real[p].includes(id);
export const isTrap = (s, p, id) => s.trap[p].includes(id);
/** 정체: 'real' 본체 / 'trap' 함정 / 'clone' 분신 */
export const roleOf = (s, u) => (isReal(s, u.owner, u.id) ? 'real' : isTrap(s, u.owner, u.id) ? 'trap' : 'clone');
export const aliveReals = (s, p) => s.real[p].map((id) => getUnit(s, id)).filter((u) => u && u.alive);
export const realsLost = (s, p) => s.real[p].filter((id) => !getUnit(s, id)?.alive).length;

export const opponent = (p) => 1 - p;
export const playerName = (p) => CONFIG.PLAYER_NAMES[p];
export const coordLabel = (r, c) => `${COL_LABELS[c]}${r + 1}`;
export const coord = (u) => `[${coordLabel(u.r, u.c)}]`;
export function lineLabel(axis, index) {
  if (axis === 'row') return `가로 ${index + 1}줄`;
  const cells = lineCells(axis, index);
  return `사선 ${coordLabel(...cells[0])}-${coordLabel(...cells[cells.length - 1])} (${cells.length}칸)`; // 양 끝 칸으로 적으면 판을 돌려 봐도 같은 줄이다
}
export const cloneState = (s) => structuredClone(s);

// 원판: 0 = 12시(발동 위치), 시계 방향으로 1..5. 회전하면 i 칸의 구슬이 i+1 칸으로 간다.
/** pos 칸에 장착한 구슬이 몇 번째 내 턴 시작에 발동하는지 */
export const fireDelay = (pos) => CONFIG.WHEEL_SLOTS - pos;
export const wheelCount = (s) => s.wheel.filter(Boolean).length;
/** 구슬의 원래 주인 (덱/버림 더미 소속): uid = '<player>-<n>' */
export const cardOwner = (card) => Number(card.uid.split('-')[0]);
export const colorName = (s, p) => (p === s.blue ? '선공' : '후공');
