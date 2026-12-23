// 규칙 엔진: 액션 유효성 검증 / 상태 변경 / 승리 판정 (DOM 의존성 없음)
// 진행: 본체와 함정 지정 -> 구슬 3개 지급 + 동전 던지기(선공 / 후공)
//       -> 후공부터 공용 원판에 번갈아 1개씩 장착 -> 선공부터 본 게임
// 팀 색은 처음부터 고정 (화면에서는 언제나 내가 파랑)
// 매 턴: [시작] 공용 원판 1칸 회전 -> 12시에 온 구슬의 능력을 이번 차례인 플레이어가 사용
//               (구슬은 원판에 그대로 남는다)
//        [행동력 2] 말 1칸 이동 1 AP / 구슬 뽑기 DRAW_AP / 원판에 구슬 놓기 LOAD_AP (빠진 구슬은 내 덱으로).
//        [자유] 보유 구슬을 주머니로 되돌리기 (AP 없음)
//        [자유] 처형 - 한 턴에 한 번, EXECUTE_RANGE 칸 이내. 게임 전체 기회 EXECUTE_CHANCES(4)번 (빗나가면 대상 분신만 사라지고 턴 종료)
//        함정을 처형하면 처형한 사람의 본체 하나가 함께 사라진다 (턴도 끝난다). 함정은 움직이거나 치환할 수 없고 충격파에도 밀리지 않는다
// 승리: 상대 본체(2기)를 모두 처형 / 패배: 남은 처형 기회가 상대의 남은 본체 수보다 적어짐, 또는 함정에 걸려 내 본체가 모두 사라짐
// 모든 액션은 { ok: true } 또는 { ok: false, error } 를 반환한다.
import { CONFIG } from './config.js';
import {
  getUnit,
  aliveUnits,
  isAdjacent,
  hexDist,
  neighbors,
  isFree,
  isObstacle,
  unitAt,
  inBounds,
  HEX_DIRS,
  stepHex,
  inLine,
  isSmoked,
  trackedBy,
  opponent,
  playerName,
  coord,
  lineLabel,
  fireDelay,
  isReal,
  isTrap,
  isShielded,
  roleOf,
  aliveReals,
  colorName,
} from './state.js';
import { CARD_DEFS, buildDeck, shuffle, resolveCard } from './cards.js';

const OK = Object.freeze({ ok: true });
const fail = (error) => ({ ok: false, error });
const SLOTS = CONFIG.WHEEL_SLOTS;

/** 공개 로그 + 플레이어 전용 비공개 텍스트 목록 */
const LOG_SECRET = new Set(['id', 'turn', 'type', 'player', 'card', 'result', 'params', 'reveal']);
function emit(s, ev, text, privates = []) {
  ev.id = ++s.seq;
  ev.turn = s.turn;
  s.events.push(ev);
  // d = 화면의 전투 기록용 공개 정보 (정보 구슬 결과 / 고른 대상 같은 비밀 값은 넣지 않는다)
  const d = {};
  for (const [k, v] of Object.entries(ev)) if (!LOG_SECRET.has(k)) d[k] = v;
  s.log.push({ id: ev.id, turn: s.turn, player: ev.player, type: ev.type, card: ev.card || null, text, privates, d });
}

const isTurnOf = (s, p) => s.phase === 'play' && s.current === p;
const cardName = (c) => CARD_DEFS[c.type].name;

// -- 세팅 -----------------------------------------
/** 세팅 단계에서 내 말을 놓을 수 있는 칸인지 (자기 진영 줄, 빈칸 또는 내 말이 있는 칸) */
export function canPlaceAt(s, player, r, c) {
  if (s.phase !== 'setup' || !CONFIG.START_ROWS[player].includes(r) || !inBounds(r, c)) return false;
  const o = unitAt(s, r, c);
  return o ? o.owner === player : isFree(s, r, c);
}

/** 세팅: 내 말을 자기 진영 안에서 옮긴다. 다른 내 말이 있는 칸이면 서로 자리를 바꾼다. */
export function placeUnit(s, player, unitId, r, c) {
  const u = getUnit(s, unitId);
  if (s.phase !== 'setup') return fail('세팅 단계가 아닙니다.');
  if (!u || u.owner !== player) return fail('자신의 말만 옮길 수 있습니다.');
  if (!canPlaceAt(s, player, r, c)) return fail('자기 진영(내 쪽 4줄) 안에만 놓을 수 있습니다.');
  const o = unitAt(s, r, c);
  if (o && o !== u) [o.r, o.c] = [u.r, u.c];
  [u.r, u.c] = [r, c];
  return OK;
}

/** 본체 지정: ids 는 서로 다른 내 유닛 CONFIG.REALS 기 */
export function assignReal(s, player, ids) {
  if (s.phase !== 'setup') return fail('세팅 단계가 아닙니다.');
  const list = [...new Set(Array.isArray(ids) ? ids : [ids])];
  if (list.length !== CONFIG.REALS) return fail(`본체로 쓸 내 유닛 ${CONFIG.REALS}기를 고르세요.`);
  if (!list.every((id) => getUnit(s, id)?.owner === player)) return fail('자신의 유닛만 본체로 지정할 수 있습니다.');
  s.real[player] = list;
  return OK;
}

/** 함정 지정: 본체가 아닌 내 유닛 CONFIG.TRAPS 기. 본체를 먼저 정한 뒤에 부른다 */
export function assignTrap(s, player, ids) {
  if (s.phase !== 'setup') return fail('세팅 단계가 아닙니다.');
  const list = [...new Set(Array.isArray(ids) ? ids : [ids])];
  if (list.length !== CONFIG.TRAPS) return fail(`함정으로 쓸 내 유닛 ${CONFIG.TRAPS}기를 고르세요.`);
  if (!list.every((id) => getUnit(s, id)?.owner === player)) return fail('자신의 유닛만 함정으로 지정할 수 있습니다.');
  if (list.some((id) => isReal(s, player, id))) return fail('본체는 함정이 될 수 없습니다.');
  s.trap[player] = list;
  return OK;
}

/** 구슬 지급 + 동전 던지기. 이긴 쪽이 선공, 진 쪽(후공)이 원판에 먼저 구슬을 놓는다. */
export function startGame(s, rand = Math.random) {
  if (s.real.some((r) => r.length !== CONFIG.REALS)) return fail('양측 본체가 지정되지 않았습니다.');
  if (s.trap.some((r) => r.length !== CONFIG.TRAPS)) return fail('양측 함정이 지정되지 않았습니다.');
  // 시작 보유 구슬 = 덱에서 HAND_START 개. 배치 단계에서 모두 원판에 놓는다.
  // 원판에 미리 놓일 무작위 구슬 + 양측 시작 구슬을 합쳐 같은 구슬이 WHEEL_SAME_MAX 개를 넘지 않게 나눠 준다.
  // (시작 구슬은 모두 원판에 놓이므로, 이렇게 해야 배치 단계에서 놓을 수 없는 구슬이 생기지 않는다)
  const types = Object.keys(CONFIG.DECK);
  const seeds = Array.from({ length: CONFIG.START_RANDOM_CARDS }, () => types[Math.floor(rand() * types.length)]);
  const count = {};
  for (const t of seeds) count[t] = (count[t] || 0) + 1;
  s.cards.forEach((pc, i) => {
    pc.deck = buildDeck(i);
    pc.hand = [];
    pc.discard = [];
  });
  for (let n = 0; n < CONFIG.HAND_START; n++)
    for (const pc of s.cards) {
      let j = pc.deck.length - 1;
      while (j > 0 && (count[pc.deck[j].type] || 0) >= CONFIG.WHEEL_SAME_MAX) j--;
      const [card] = pc.deck.splice(j, 1);
      pc.hand.push(card);
      count[card.type] = (count[card.type] || 0) + 1;
    }
  emit(s, { type: 'deal', player: 0 }, `양측에 구슬 ${CONFIG.HAND_START}개 지급, 처형 기회 각 ${CONFIG.EXECUTE_CHANCES}번`);
  // 무작위 특수 구슬을 무작위 칸에 미리 놓는다 (중립 구슬: uid 'n-k')
  for (let k = 0; k < CONFIG.START_RANDOM_CARDS; k++) {
    const empty = s.wheel.map((x, i) => (x ? -1 : i)).filter((i) => i >= 0);
    if (!empty.length) break;
    const slot = empty[Math.floor(rand() * empty.length)];
    const card = { uid: `n-${k}`, type: seeds[k] };
    s.wheel[slot] = { card, by: null };
    emit(s, { type: 'seed', player: 0, slot, card: card.type }, `원판 무작위 구슬 - ${cardName(card)} (${fireDelay(slot)}턴 뒤 도착 칸)`);
  }
  s.blue = rand() < 0.5 ? 0 : 1;
  emit(
    s,
    { type: 'coin', player: s.blue },
    `동전 던지기 - ${playerName(s.blue)} 선공, ${playerName(opponent(s.blue))} 후공`,
  );
  s.phase = 'placement';
  s.current = opponent(s.blue); // 후공이 먼저 배치한다
  return OK;
}

/** (예전 규칙) 누가 먼저 원판에 배치할지 정한다 - 지금은 쓰지 않는다 */
export function chooseOrder(s, first) {
  if (s.phase !== 'order') return fail('배치 순서를 정하는 단계가 아닙니다.');
  if (first !== 0 && first !== 1) return fail('먼저 배치할 플레이어를 고르세요.');
  emit(s, { type: 'order', player: s.current, first }, `${playerName(s.current)}의 선택 - ${playerName(first)}가 먼저 배치`);
  s.phase = 'placement';
  s.current = first;
  return OK;
}

/** 배치 단계: 보유 구슬 1개를 공용 원판 빈 칸에 놓고 상대에게 넘긴다. 보유 구슬을 모두 놓으면 본 게임 시작. */
export function place(s, uid, slot) {
  if (s.phase !== 'placement') return fail('배치 단계가 아닙니다.');
  const p = s.current;
  const res = putOnWheel(s, p, uid, slot, 'place');
  if (!res.ok) return res;
  const opp = opponent(p);
  const full = !s.wheel.some((x) => !x);
  if (!full && s.cards[opp].hand.length) s.current = opp;
  else if (full || !s.cards[p].hand.length) {
    // 배치 완료 -> 선공부터
    s.phase = 'play';
    s.turn = 1;
    s.current = s.blue;
    emit(s, { type: 'placed', player: s.blue }, `배치 완료 - ${playerName(s.blue)} 선공`);
    beginTurn(s);
  }
  return OK;
}

/** 원판에 놓인 같은 구슬 수 (except 칸은 빼고 센다: 교체될 칸) */
export const sameOnWheel = (s, cardType, except = -1) => s.wheel.filter((x, i) => x && i !== except && x.card.type === cardType).length;


/** 이 구슬을 이 칸에 놓아도 같은 구슬 한도(WHEEL_SAME_MAX)를 넘지 않는가 */
export const canPutType = (s, p, cardType, slot) => sameOnWheel(s, cardType, slot) < CONFIG.WHEEL_SAME_MAX;

function putOnWheel(s, p, uid, slot, type) {
  const pc = s.cards[p];
  if (!(slot >= 0 && slot < SLOTS)) return fail('원판 칸을 고르세요.');
  if (type === 'place' && s.wheel[slot]) return fail('비어 있는 칸에만 놓을 수 있습니다.');
  if (type === 'load' && slot === 0) return fail('12시 칸의 구슬은 이번 턴에 바꿀 수 없습니다.');
  const idx = pc.hand.findIndex((c) => c.uid === uid);
  if (idx < 0) return fail('보유 구슬에 없는 구슬입니다.');
  if (!canPutType(s, p, pc.hand[idx].type, slot)) return fail(`같은 구슬은 원판에 최대 ${CONFIG.WHEEL_SAME_MAX}개까지만 놓을 수 있습니다.`);
  const [card] = pc.hand.splice(idx, 1);
  const old = s.wheel[slot];
  // 교체된 구슬은 교체한 플레이어의 덱 아무 곳으로 섞여 들어간다
  if (old) pc.deck.splice(Math.floor(Math.random() * (pc.deck.length + 1)), 0, old.card);
  s.wheel[slot] = { card, by: p };
  const who = receiverOf(s, slot);
  const verb = old ? '교체' : '장착';
  const out = old ? ` (빠진 구슬 ${cardName(old.card)} - 주머니로)` : '';
  emit(
    s,
    { type, player: p, slot, card: card.type, replaced: old ? old.card.type : null, delay: fireDelay(slot), to: who },
    `${playerName(p)} ${verb} - ${cardName(card)}${out} [${fireDelay(slot)}턴 뒤, ${playerName(who)} 차례]`,
  );
  return OK;
}

/** t 번째 턴이 누구 차례인지 (홀수 턴 = 선공) */
export const turnOwner = (s, t) => (t % 2 === 1 ? s.blue : opponent(s.blue));
/** 이 칸의 구슬이 12시에 도착했을 때 사용하게 될 플레이어 */
export const receiverOf = (s, slot) => turnOwner(s, (s.phase === 'play' ? s.turn : 0) + fireDelay(slot));

function drawOne(s, p) {
  const pc = s.cards[p];
  if (pc.hand.length >= CONFIG.HAND_MAX) return false;
  let reshuffled = false;
  if (!pc.deck.length) {
    if (!pc.discard.length) return false;
    pc.deck = shuffle(pc.discard);
    pc.discard = [];
    reshuffled = true;
  }
  const card = pc.deck.pop();
  pc.hand.push(card);
  emit(s, { type: 'draw', player: p, reshuffled }, `${playerName(p)} 구슬 1개 뽑기${reshuffled ? ' (주머니 다시 섞음)' : ''}`, [
    { player: p, text: cardName(card), kind: 'card' },
  ]);
  return true;
}

/** 배치를 건너뛰고 첫 턴부터 시작한다 (단계 모드의 정해 둔 판). s.blue 가 먼저 둔다 */
export function beginPlay(s) {
  s.phase = 'play';
  s.turn = 1;
  s.current = s.blue;
  beginTurn(s);
}

function beginTurn(s) {
  const p = s.current;
  s.barriers = s.barriers.filter((b) => b.until >= s.turn);
  s.ap = CONFIG.AP_PER_TURN;
  s.executedThisTurn = false;
  emit(s, { type: 'turnStart', player: p }, `턴 ${s.turn} - ${playerName(p)} (${colorName(s, p)})`);
  rotate(s, p);
}

/** 공용 원판 시계 방향 1칸 회전. 12시에 온 구슬은 이번 차례인 플레이어가 대상을 정해 사용한다. */
function rotate(s, p) {
  const w = s.wheel;
  s.wheel = w.map((_, i) => w[(i - 1 + SLOTS) % SLOTS]);
  const slot = s.wheel[0];
  emit(s, { type: 'rotate', player: p, armed: !!slot }, '', []);
  s.log.pop(); // 회전 자체는 로그에 남기지 않는다 (이벤트만)
  if (!slot) return;
  s.armed = slot.card; // 원판에서 빼지 않는다: 이번 턴에 능력을 쓸 수 있다는 표시
  emit(s, { type: 'arm', player: p, card: slot.card.type }, `12시 도착 - ${cardName(slot.card)}, ${playerName(p)}가 사용`);
}

/** 보유 구슬 1개를 내 주머니로 되돌린다. 행동력을 쓰지 않고 횟수 제한도 없다. 주머니 아무 곳으로 섞여 들어간다 */
export function toss(s, uid) {
  if (s.phase !== 'play') return fail('게임이 진행 중이 아닙니다.');
  const pc = s.cards[s.current];
  const i = pc.hand.findIndex((c) => c.uid === uid);
  if (i < 0) return fail('보유 구슬에 없는 구슬입니다.');
  const [card] = pc.hand.splice(i, 1);
  pc.deck.splice(Math.floor(Math.random() * (pc.deck.length + 1)), 0, card);
  // 무엇을 버렸는지는 본인만 안다 (이벤트에는 구슬 종류를 넣지 않는다)
  emit(s, { type: 'toss', player: s.current }, `${playerName(s.current)} 보유 구슬 1개를 주머니로 되돌림`, [{ player: s.current, text: cardName(card), kind: 'card' }]);
  return OK;
}

/** 이번 턴의 12시 능력을 쓰지 않고 넘긴다 (구슬은 원판에 그대로) */
function dropArmed(s, p) {
  if (!s.armed) return;
  const card = s.armed;
  s.armed = null;
  emit(s, { type: 'discardArmed', player: p, card: card.type }, `${playerName(p)} ${cardName(card)} 능력 사용 안 함`);
}

function finish(s, winner, reason) {
  s.phase = 'over';
  s.winner = winner;
  s.winReason = reason;
  emit(
    s,
    { type: 'gameOver', player: winner, reason },
    `${playerName(winner)} 승리 - ${
      reason === 'surrender' ? `${playerName(opponent(winner))} 항복` : reason === 'chances' ? `${playerName(opponent(winner))}의 처형 기회 부족` : reason === 'trap' ? `${playerName(opponent(winner))}의 본체가 함정에 모두 사라짐` : `본체 ${CONFIG.REALS}기 처형`
    }. 본체는 P1 ${s.real[0].join(', ')} / P2 ${s.real[1].join(', ')}`,
  );
}

/** 항복: 자기 차례가 아니어도 할 수 있다 (배치 순서를 정할 때부터) */
export function surrender(s, player) {
  if (!['order', 'placement', 'play'].includes(s.phase)) return fail('지금은 항복할 수 없습니다.');
  s.armed = null;
  finish(s, opponent(player), 'surrender');
  return OK;
}

export function endTurn(s, manual = false) {
  if (s.phase !== 'play') return fail('게임이 진행 중이 아닙니다.');
  dropArmed(s, s.current);
  if (manual) emit(s, { type: 'endTurn', player: s.current }, `${playerName(s.current)} 턴 종료`);
  s.current = opponent(s.current);
  s.turn += 1;
  beginTurn(s);
  return OK;
}

/** 장착/교체는 횟수 제한 없음: 보유 구슬이 있으면 12시를 제외한 아무 칸에 */
export const canLoad = (s) => s.phase === 'play' && s.ap >= CONFIG.LOAD_AP && s.cards[s.current].hand.length > 0;

export const canDraw = (s) => {
  if (s.phase !== 'play' || s.ap < CONFIG.DRAW_AP) return false;
  const pc = s.cards[s.current];
  return pc.hand.length < CONFIG.HAND_MAX && (pc.deck.length > 0 || pc.discard.length > 0);
};

/** 행동을 마쳤고 12시 능력도 처리했고 교체할 보유 구슬도 없으면 자동으로 턴을 넘긴다. */
function autoEnd(s) {
  if (s.phase === 'play' && s.ap <= 0 && !s.armed && !executeOptions(s).length) endTurn(s);
}

// -- 이동 -----------------------------------------
// 1 AP 로 내 말 하나를 맞닿은 빈칸으로 1칸 옮긴다. 함정은 움직일 수 없다. 그래서 한 번이라도 움직인 말은 함정이 아님이 드러난다(free).

/** 내 말이 1 AP 로 갈 수 있는 칸 (맞닿은 빈칸) */
export function legalMoves(s, unitId) {
  const u = getUnit(s, unitId);
  if (s.phase !== 'play' || s.ap <= 0 || !u || !u.alive || u.owner !== s.current || isTrap(s, u.owner, u.id)) return [];
  return neighbors(u.r, u.c)
    .filter(([r, c]) => isFree(s, r, c))
    .map(([r, c]) => ({ r, c }));
}

/** 행동: 말 1칸 이동 (1 AP) */
export function move(s, unitId, r, c) {
  if (s.ap <= 0) return fail('행동력(AP)이 없습니다.');
  if (s.phase === 'play' && isTrap(s, s.current, unitId)) return fail('함정은 움직일 수 없습니다.');
  if (!legalMoves(s, unitId).some((m) => m.r === r && m.c === c)) return fail('맞닿은 빈칸으로 1칸만 움직일 수 있습니다.');
  const u = getUnit(s, unitId);
  const from = coord(u);
  [u.r, u.c] = [r, c];
  u.free = true;
  s.ap -= 1;
  emit(s, { type: 'move', player: s.current, unit: u.id, to: [r, c], from, dest: coord(u) }, `${u.id} 이동 ${from}{arrow}${coord(u)}`);
  autoEnd(s);
  return OK;
}

/** 행동: 구슬 1개 뽑기 */
export function draw(s) {
  if (!canDraw(s))
    return fail(s.ap < CONFIG.DRAW_AP ? `구슬 뽑기에는 행동력(AP)이 ${CONFIG.DRAW_AP} 필요합니다.` : '더 뽑을 수 없습니다 (보유 한도이거나 주머니가 비었습니다).');
  drawOne(s, s.current);
  s.ap -= CONFIG.DRAW_AP;
  autoEnd(s);
  return OK;
}

/** 진짜 치환: 두 유닛의 정체(본체/분신)를 맞바꾼다. 둘 다 본체이거나 둘 다 분신이면 변화 없음. */
function doSwap(s, p, aId, bId, real, remote) {
  const a = getUnit(s, aId);
  const b = getUnit(s, bId);
  if (!a || !b || !a.alive || !b.alive || a.owner !== p || b.owner !== p || a.id === b.id)
    return fail('자신의 생존 유닛 2기가 필요합니다.');
  if (!remote && !isAdjacent(a, b)) return fail('두 유닛이 인접해 있지 않습니다.');
  if ([a, b].some((u) => isTrap(s, p, u.id))) return fail('함정은 치환할 수 없습니다.');
  const watchers = [...new Set([a, b].map((u) => trackedBy(s, u)).filter((t) => t !== null && t !== p))];
  if (real) s.real[p] = s.real[p].map((id) => (id === a.id ? b.id : id === b.id ? a.id : id));
  // 진짜/가짜와 무관하게 노출 해제
  a.exposed = false;
  b.exposed = false;
  a.free = b.free = true; // 함정은 고를 수 없으므로 두 말은 함정이 아님이 드러난다
  const [x, y] = [a.id, b.id].sort();
  const kind = real ? 'real' : 'fake';
  const privates = [{ player: p, text: real ? '진짜' : '가짜', kind }];
  let reveal = null;
  for (const w of watchers) {
    privates.push({ player: w, text: `표식: ${real ? '진짜' : '가짜'}`, kind });
    reveal = { player: w, real };
  }
  emit(
    s,
    { type: 'swap', player: p, a: x, b: y, remote, reveal, card: remote ? 'remoteSwap' : 'swap' },
    `${x} {swap} ${y} ${remote ? '원격 ' : ''}치환`,
    privates,
  );
  return OK;
}

function makeApi(s) {
  return {
    emit: (ev, text, privates) => emit(s, ev, text, privates),
    swap: (pp, a, b, real, remote) => doSwap(s, pp, a, b, real, remote),
  };
}
// -- 처형 -----------------------------------------
/** 이번 턴에 아직 처형하지 않았고 처형 기회가 남아 있는가 (처형은 한 턴에 한 번, AP 없음) */
export const canExecuteNow = (s) => s.phase === 'play' && !s.executedThisTurn && s.execLeft[s.current] > 0;

/**
 * 처형 가능한 모든 (공격자, 대상) 쌍. 내 말에서 EXECUTE_RANGE 칸 이내의 상대 말이 대상. 보호막이 있는 말은 빠진다.
 */
export function executeOptions(s) {
  if (!canExecuteNow(s)) return [];
  const p = s.current;
  const out = [];
  for (const a of aliveUnits(s, p))
    for (const t of aliveUnits(s, opponent(p))) if (hexDist(a, t) <= CONFIG.EXECUTE_RANGE && !isShielded(s, t)) out.push({ attacker: a.id, target: t.id });
  return out;
}

/** attackerId 가 있으면 그 말이 처형할 수 있는 대상, 없으면 처형 가능한 모든 대상 */
export function executeTargets(s, attackerId) {
  return [...new Set(executeOptions(s).filter((o) => !attackerId || o.attacker === attackerId).map((o) => o.target))];
}

export const executeAttackers = (s, targetId) =>
  executeOptions(s)
    .filter((o) => !targetId || o.target === targetId)
    .map((o) => o.attacker);

/**
 * 처형(AP 없음, 한 턴에 한 번): 처형 기회(EXECUTE_CHANCES)를 하나 쓴다.
 * 대상이 본체면 쓰러지고, 상대 본체가 모두 쓰러지면 승리.
 * 분신이면 대상만 사라지고(공격한 말은 그대로) 턴이 끝난다.
 * 함정이면 대상과 함께 처형한 사람의 본체 하나(무작위)가 사라지고 턴이 끝난다. 본체가 하나도 안 남으면 패배.
 * 남은 기회가 상대의 남은 본체 수보다 적어지면 더 이길 수 없으므로 패배.
 */
export function execute(s, attackerId, targetId, rand = Math.random) {
  if (s.phase !== 'play') return fail('게임이 진행 중이 아닙니다.');
  if (s.execLeft[s.current] <= 0) return fail('처형 기회를 모두 썼습니다.');
  if (s.executedThisTurn) return fail('처형은 한 턴에 한 번만 할 수 있습니다.');
  if (getUnit(s, targetId)?.alive && isShielded(s, getUnit(s, targetId))) return fail('보호막이 있는 말은 처형할 수 없습니다.');
  if (!executeOptions(s).some((o) => o.attacker === attackerId && o.target === targetId))
    return fail(CONFIG.EXECUTE_RANGE === 1 ? '내 말과 맞닿은 상대 말만 처형할 수 있습니다.' : `내 말에서 ${CONFIG.EXECUTE_RANGE}칸 이내의 상대 말만 처형할 수 있습니다.`);
  const p = s.current;
  const opp = opponent(p);
  s.executedThisTurn = true;
  s.execLeft[p] -= 1;
  const chances = s.execLeft[p];
  const attacker = getUnit(s, attackerId);
  const target = getUnit(s, targetId);
  target.alive = false;
  const role = roleOf(s, target);
  const hit = role === 'real';
  const left = aliveReals(s, opp).length;
  // 함정: 처형한 사람의 남은 본체 가운데 하나가 함께 사라진다
  const mine = aliveReals(s, p);
  const lost = role === 'trap' && mine.length ? mine[Math.floor(rand() * mine.length)] : null;
  if (lost) [lost.alive, lost.sprung] = [false, true]; // sprung = 함정이 데려간 본체
  const mineLeft = mine.length - (lost ? 1 : 0);
  emit(
    s,
    { type: 'execute', player: p, attacker: attacker.id, target: target.id, hit, role, left, chances, lost: lost ? lost.id : null, mineLeft },
    hit
      ? `${attacker.id}가 ${target.id} 처형 - 본체! (${playerName(opp)} 본체 ${left}기 남음, 처형 기회 ${chances})`
      : lost
        ? `${attacker.id}가 ${target.id} 처형 - 함정! ${playerName(p)}의 본체 ${lost.id}도 사라짐 (본체 ${mineLeft}기, 처형 기회 ${chances})`
        : `${attacker.id}가 ${target.id} 처형 - 분신. 처형 기회 ${chances}번 남음`,
  );
  if (lost && mineLeft === 0) {
    finish(s, opp, 'trap'); // 함정에 걸려 내 본체가 모두 사라졌다
    return OK;
  }
  if (hit && left === 0) {
    finish(s, p, 'assassination');
    return OK;
  }
  if (chances < left) {
    finish(s, opp, 'chances'); // 남은 기회로는 상대 본체를 다 쓰러뜨릴 수 없다
    return OK;
  }
  if (hit) autoEnd(s);
  else endTurn(s); // 빗나간 처형은 즉시 턴 종료
  return OK;
}
// -- 장착 / 발동 ----------------------------------
/** 보유 구슬을 공용 원판 칸에 놓는다 (LOAD_AP). 칸에 구슬이 있으면 교체하고 빠진 구슬은 내 덱으로. */
export function load(s, uid, slot) {
  if (s.phase !== 'play') return fail('게임이 진행 중이 아닙니다.');
  if (s.ap < CONFIG.LOAD_AP) return fail(`원판에 구슬을 놓으려면 행동력(AP)이 ${CONFIG.LOAD_AP} 필요합니다.`);
  const res = putOnWheel(s, s.current, uid, slot, 'load');
  if (!res.ok) return res;
  s.ap -= CONFIG.LOAD_AP;
  autoEnd(s);
  return OK;
}

/** 12시에 온 발동 대기 구슬을 지금 대상을 정해 사용한다. 대상이 무효면 상태는 그대로. */
export function activate(s, params = {}) {
  if (s.phase !== 'play') return fail('게임이 진행 중이 아닙니다.');
  if (!s.armed) return fail('발동할 구슬이 없습니다.');
  const p = s.current;
  const card = s.armed;
  const res = resolveCard(s, p, card.type, params, makeApi(s));
  if (!res.ok) return res;
  if (s.phase !== 'play') return OK;
  s.armed = null; // 능력만 사용, 구슬은 원판에 남는다
  autoEnd(s);
  return OK;
}

export function skipArmed(s) {
  if (s.phase !== 'play' || !s.armed) return fail('발동할 구슬이 없습니다.');
  dropArmed(s, s.current);
  autoEnd(s);
  return OK;
}

// -- 디스패처 -------------------------------------
export function applyAction(s, a) {
  switch (a.type) {
    case 'order':
      return chooseOrder(s, a.first);
    case 'place':
      return place(s, a.uid, a.slot);
    case 'move':
      return move(s, a.unitId, a.r, a.c);
    case 'execute':
      return execute(s, a.attacker, a.target);
    case 'draw':
      return draw(s);
    case 'load':
      return load(s, a.uid, a.slot);
    case 'toss':
      return toss(s, a.uid);
    case 'activate':
      return activate(s, a.params);
    case 'skip':
      return skipArmed(s);
    case 'end':
      return endTurn(s, true);
    default:
      return fail(`알 수 없는 액션: ${a.type}`);
  }
}
