// 단계 모드: 처음 하는 사람이 규칙을 하나씩 직접 해 보며 익히는 열 단계 (DOM 의존성 없음, tools/test-trial.mjs 로 시험).
// 1~9단계는 정해 둔 판에서 안내대로 둔다. 상대도 대본대로 움직인다. 3~9단계를 거치며 구슬 17가지를 모두 한 번씩 써 본다.
// 함정은 8단계에서 처음 나온다. 그 앞의 판에는 함정이 없다.
// 마지막 단계는 작은 판에서 쉬운 컴퓨터와 끝까지 겨룬다.
// 모두 깨면 경쟁전과 빠른 대전이 열린다. 어디까지 깼는지는 rank.js 의 trial 칸에 적는다.
import { CONFIG } from './config.js';
import { createGame, getUnit, aliveUnits, hexDist } from './state.js';
import { beginPlay, legalMoves, endTurn } from './rules.js';
import { decide, probabilities } from './ai.js';
import { CARD_DEFS } from './cards.js';

const ME = 0;
const FOE = 1;

/**
 * 정해 둔 판. mine / foe = { A1: [r, c] }, real = 내 본체, target = 상대 본체 (판에 없는 이름 = 이미 쓰러진 본체)
 * trap = 내 함정, bait = 상대 함정, shown = 정체가 드러난 말, wheel = 첫 턴이 시작된 뒤의 원판 (0번이 12시), hand / deck = 내 구슬 (deck 의 마지막이 먼저 나온다)
 */
function scene({ mine, foe, real, target, trap = [], bait = [], shown = [], wheel = [], hand = [], deck = [] }) {
  const s = createGame('ai');
  const unit = (owner) => ([id, [r, c]]) => ({ id, owner, r, c, alive: true, exposed: shown.includes(id), smokeUntil: -1, disguiseUntil: -1, shieldUntil: -1, tracked: null, free: false, caught: false });
  s.units = [...Object.entries(mine).map(unit(ME)), ...Object.entries(foe).map(unit(FOE))];
  s.real = [real, target];
  s.trap = [trap, bait];
  let n = 0;
  const card = (type, p = ME) => ({ uid: `${p}-t${n++}`, type });
  s.cards[ME] = { deck: deck.map((t) => card(t)), hand: hand.map((t) => card(t)), discard: [] };
  s.cards[FOE] = { deck: ['sonar', 'smoke', 'swap', 'barrier'].map((t) => card(t, FOE)), hand: [], discard: [] };
  const w = Array.from({ length: CONFIG.WHEEL_SLOTS }, (_, i) => (wheel[i] ? { card: { uid: `n-t${n++}`, type: wheel[i] }, by: null } : null));
  s.wheel = [...w.slice(1), w[0]]; // 첫 턴이 시작되며 한 칸 돌아 제자리로 온다
  s.blue = ME;
  beginPlay(s);
  return s;
}

/** 다음에 뽑을 구슬을 정해 둔다 */
const onTop = (s, type) => {
  const { deck } = s.cards[ME];
  const i = deck.findIndex((c) => c.type === type);
  if (i >= 0) deck.push(...deck.splice(i, 1));
};
const move = (unitId, r, c) => ({ type: 'move', unitId, r, c });
const END = { type: 'end' };
/** 상대 말이 to 쪽으로 한 칸 다가간다 (어디에 있든). 더 가까워질 수 없으면 턴을 넘긴다 */
const chase = (id, to) => (s) => {
  const [u, goal] = [getUnit(s, id), getUnit(s, to)];
  const best = legalMoves(s, id).sort((a, b) => hexDist(a, goal) - hexDist(b, goal))[0];
  return best && hexDist(best, goal) < hexDist(u, goal) ? move(id, best.r, best.c) : END;
};
const use = (params) => ({ type: 'activate', params });
const realOnly = (a) => (a.type === 'activate' && a.params?.real === false ? '이번에는 진짜로 바꿔 보세요' : '');
/** 6단계: 왼쪽에 모인 말 / 끝까지 남는 두 후보 */
const FLOCK = ['B1', 'B2', 'B3', 'B4', 'B5'];
const LAST_TWO = ['B2', 'B3'];
/** 9단계의 행군: 본체 A2는 B1에게서 떨어지고, A4와 A5는 B1 옆에 선다 */
const encircle = (p, s) => {
  const gap = (id) => {
    const m = (p.moves || []).find((x) => x.id === id);
    return m ? hexDist(m, getUnit(s, 'B1')) : 0;
  };
  return gap('A2') > 1 && gap('A4') === 1 && gap('A5') === 1;
};
const far = (s, p) => hexDist(p, getUnit(s, 'A2')) >= 4;

/**
 * 단계 하나: name 이름, brief 목록에 적을 한마디, art 그림, goal 목표, learned 끝나고 보여 줄 배운 것, dim 아직 배우지 않아 흐리게 둘 곳, orbs 써 보는 구슬,
 * steps: { label 할 일 목록의 글, todo 지금 할 일(안내 띠), why 설명, want 받아 주는 행동들, after 행동 뒤에 할 일, foe 이어지는 상대 차례의 대본,
 *          pass 행동 뒤에 차례를 저절로 넘김, wait 마지막 할 일일 때 이어지는 상대 차례에 판이 끝나야 단계가 끝남, memo 이 안내가 뜰 때 적어 둘 메모 { B1: 1 } (1 = X, 2 = ?, 3 = !), only 이 말(이름)이나 칸('행,열')만 고를 수 있음, no 막을 때의 말 }
 * want: { type, unit, to, attacker, target, card, slot, params, test } 적은 것만 맞춰 본다. hint = 화살표가 가리킬 곳을 따로 정할 때 (구슬을 쓸 때는 params 의 본보기)
 */
export const STAGES = [
  {
    name: '말 움직이기',
    art: 'trial-step-2.webp',
    brief: '한 칸씩 옮기고 턴 넘기기',
    goal: '내 말을 옮기고 턴을 넘겨 보세요.',
    learned: ['말은 맞닿은 칸으로 한 칸씩 움직입니다', '한 칸에 AP 1개, AP는 턴마다 2개씩 찹니다', '할 일이 없으면 턴 종료를 누릅니다'],
    dim: ['dock', 'execute', 'draw', 'use', 'memo'],
    make: () => scene({ mine: { A1: [6, 4], A2: [7, 2], A3: [7, 6] }, real: ['A2', 'A3'], foe: { B1: [1, 4], B2: [0, 2], B3: [0, 6] }, target: ['B2', 'B3'] }),
    steps: [
      { label: 'A1을 한 칸 옮기기', todo: '내 말 <b>A1</b>을 누르고, 빛나는 칸을 누르세요.', why: '말은 맞닿은 여섯 칸 가운데 빈칸으로 한 칸씩 움직입니다.', want: [{ type: 'move', unit: 'A1' }] },
      { label: 'A1을 한 칸 더 옮기기', todo: '<b>A1</b>을 한 칸 더 옮기세요.', why: '판 아래의 보라색 보석이 AP입니다. 한 칸에 하나씩 씁니다. 다 쓰면 상대 차례로 넘어갑니다.', want: [{ type: 'move', unit: 'A1' }], foe: [move('B1', 2, 4)] },
      { label: 'A2를 옮기기', todo: 'AP가 다시 2개 찼습니다. 이번에는 <b>A2</b>를 옮기세요.', why: 'AP는 내 차례마다 2개씩 새로 찹니다. 남겨도 다음 턴으로 넘어가지 않습니다.', want: [{ type: 'move', unit: 'A2' }] },
      { label: '턴 종료', todo: '<b>턴 종료</b>를 눌러 차례를 넘기세요.', why: 'AP가 남아 있어도 언제든 차례를 넘길 수 있습니다.', want: [{ type: 'end' }] },
    ],
  },
  {
    name: '처형하기',
    art: 'trial-strike-2.webp',
    brief: '맞닿은 본체를 쓰러뜨리기',
    goal: '정체가 드러난 본체 B1과 B2를 모두 처형하세요.',
    learned: ['상대 본체 둘을 처형하면 이깁니다', '맞닿은 상대 말만 처형할 수 있습니다', '처형은 한 턴에 한 번, 한 판에 네 번까지입니다'],
    dim: ['dock', 'draw', 'use', 'memo'],
    make: () => scene({ mine: { A1: [5, 4], A2: [7, 3], A3: [7, 6] }, real: ['A2', 'A3'], foe: { B1: [3, 4], B2: [3, 6], B3: [1, 3], B4: [0, 6] }, target: ['B1', 'B2'], shown: ['B1', 'B2'] }),
    steps: [
      { label: 'B1 옆으로 가기', todo: '<b>A1</b>을 상대 본체 <b>B1</b>의 바로 옆 칸으로 옮기세요.', why: '왕관이 떠 있는 말이 상대 본체입니다. 처형하려면 먼저 맞닿아야 합니다.', want: [{ type: 'move', unit: 'A1', to: [[4, 4]] }] },
      { label: 'B1 처형하기', todo: '<b>처형</b> 버튼을 누르세요.', why: '처형에는 AP가 들지 않습니다. 대신 한 판에 네 번뿐입니다.', want: [{ type: 'execute', attacker: 'A1', target: 'B1' }] },
      { label: 'B2 쪽으로 가기', todo: '남은 AP로 <b>A1</b>을 <b>B2</b> 쪽으로 옮기세요.', why: '처형은 한 턴에 한 번만 할 수 있습니다. 다음 본체는 다음 턴에 노립니다.', want: [{ type: 'move', unit: 'A1', to: [[4, 5]] }], foe: [move('B2', 2, 6)] },
      { label: 'B2 따라잡기', todo: 'B2가 달아났습니다. <b>A1</b>을 다시 옆으로 붙이세요.', why: '본체를 들키면 이렇게 쫓기게 됩니다. 내 본체도 마찬가지입니다.', want: [{ type: 'move', unit: 'A1', to: [[3, 5]] }] },
      { label: 'B2 처형하고 이기기', todo: '<b>처형</b> 버튼을 눌러 마지막 본체를 쓰러뜨리세요.', why: '상대 본체 둘을 모두 처형하면 바로 이깁니다.', want: [{ type: 'execute', attacker: 'A1', target: 'B2' }] },
    ],
  },
  {
    name: '본체 찾기',
    art: 'guide-scan-2.webp',
    brief: '구슬로 진짜를 가려내기',
    goal: '숨어 있는 마지막 본체를 구슬로 찾아 처형하세요.',
    learned: ['12시에 온 구슬은 그 턴에 쓸 수 있습니다', '정보 구슬의 결과는 나만 봅니다', '넓게 살핀 뒤 한 말씩 좁혀 갑니다'],
    dim: ['draw', 'tray', 'pouch'],
    orbs: ['lineScan', 'pinpoint'],
    make: () =>
      scene({
        mine: { A1: [6, 5], A2: [7, 2], A3: [7, 6] }, real: ['A2', 'A3'],
        foe: { B1: [2, 2], B2: [2, 4], B3: [2, 6], B4: [0, 3], B5: [0, 5] }, target: ['B3', 'B6'],
        wheel: ['lineScan', 'smoke', 'sonar', 'swap', 'zoneScan', 'pinpoint', 'barrier'],
      }),
    steps: [
      { label: '라인 스캔으로 한 줄 살피기', todo: '<b>라인 스캔</b>을 누르고, B1, B2, B3이 있는 가로줄을 누르세요.', why: '원판 12시에 온 구슬이 이번 턴에 쓸 수 있는 능력입니다. 라인 스캔은 한 줄에 본체가 있는지 알려 줍니다.', want: [{ type: 'activate', params: { axis: 'row', index: 2 } }] },
      { label: 'B3 쪽으로 두 칸 가기', todo: '이 줄에 본체가 있습니다! <b>A1</b>을 가장 가까운 <b>B3</b> 쪽으로 옮기세요.', why: '셋 가운데 하나가 본체입니다. 확인하는 동안 미리 다가가 둡니다.', want: [{ type: 'move', unit: 'A1', to: [[5, 5]] }] },
      { same: true, todo: '<b>A1</b>을 한 칸 더 옮기세요.', why: '아직 맞닿지 않아도 됩니다. 다음 턴에 붙을 수 있으면 충분합니다.', want: [{ type: 'move', unit: 'A1', to: [[4, 6]] }], foe: [move('B5', 1, 5)] },
      { label: '정밀 판별로 B3 확인하기', todo: '<b>정밀 판별</b>을 누르고 <b>B3</b>을 누르세요.', why: '정밀 판별은 말 하나가 본체인지 정확히 알려 줍니다.', want: [{ type: 'activate', params: { target: 'B3' } }] },
      { label: 'B3 옆으로 가기', todo: 'B3이 본체입니다! <b>A1</b>을 바로 옆 칸으로 옮기세요.', why: '확신이 있을 때 처형해야 네 번뿐인 기회를 아낍니다.', want: [{ type: 'move', unit: 'A1', to: [[3, 6], [3, 5]] }] },
      { label: 'B3 처형하기', todo: '<b>처형</b> 버튼을 누르세요.', why: '빗나가면 분신만 사라지고 내 턴이 끝납니다.', want: [{ type: 'execute', attacker: 'A1', target: 'B3' }] },
    ],
  },
  {
    name: '구슬 다루기',
    art: 'trial-socket.webp',
    brief: '뽑고, 버리고, 원판에 끼우기',
    goal: '새 구슬을 뽑아 원판에 끼우고, 내 차례에 써 보세요.',
    learned: ['주머니를 누르면 구슬을 뽑습니다 (AP 1)', '원판에 끼운 구슬은 턴마다 한 칸씩 12시로 다가옵니다 (끼우기는 AP 2)', '보유 구슬이 6개로 차면 주머니에 끌어다 버립니다 (AP 없음)'],
    dim: ['execute', 'memo'],
    orbs: ['scan'],
    make: () =>
      scene({
        mine: { A1: [6, 4], A2: [7, 2], A3: [7, 6] }, real: ['A2', 'A3'],
        foe: { B1: [2, 2], B2: [2, 4], B3: [2, 6], B4: [1, 5] }, target: ['B2', 'B4'],
        wheel: [null, 'lineScan', 'sonar', null, 'swap', null, 'smoke'],
        hand: ['barrier', 'smoke', 'sonar', 'swap', 'tracker', 'compare'], deck: ['remoteSwap', 'zoneScan', 'swap', 'scan'],
      }),
    steps: [
      { label: '구슬 하나 버리기', todo: '필요 없는 구슬을 하나 골라 아래의 <b>주머니</b>로 끌어다 놓으세요.', why: '보유 구슬이 6개로 가득 차면 새로 뽑을 수 없습니다. 버리는 데는 AP가 들지 않습니다.', want: [{ type: 'toss' }], hint: 'barrier', after: (s) => onTop(s, 'scan') },
      { label: '주머니에서 구슬 뽑기', todo: '<b>주머니</b>를 눌러 구슬을 하나 뽑으세요.', why: '뽑기에는 AP가 하나 듭니다. 무엇이 나올지는 알 수 없습니다.', want: [{ type: 'draw' }] },
      { label: '남은 AP로 A1 옮기기', todo: 'AP가 하나 남았습니다. <b>A1</b>을 한 칸 옮기세요.', why: '끼우기에는 AP가 2개 들어서 이번 차례에는 할 수 없습니다. 남은 AP는 말을 옮기는 데 씁니다.', want: [{ type: 'move', unit: 'A1' }], foe: [move('B4', 1, 6)] },
      { label: '스캔을 원판에 끼우기', todo: '새로 얻은 <b>스캔</b>을 빛나는 구멍에 끌어다 놓으세요.', why: '끼우기는 한 턴의 AP 2개를 모두 씁니다. 원판은 턴마다 한 칸씩 돌아서, 이 구멍은 바로 내 다음 차례에 12시로 옵니다.', want: [{ type: 'load', card: 'scan', slot: 5 }], foe: [move('B1', 3, 2)] },
      { label: '스캔 쓰기', todo: '<b>스캔</b>을 누르고, 살펴볼 상대 말 셋을 고르세요.', why: '스캔은 고른 셋 가운데 본체가 있는지 알려 줍니다. 쓴 구슬은 원판에 남아 계속 돕니다.', want: [{ type: 'activate', test: (p) => Array.isArray(p.ids) }], hint: { ids: ['B1', 'B2', 'B3'] } },
    ],
  },
  {
    name: '본체 숨기기',
    art: 'trial-hide-2.webp',
    brief: '치환과 연막으로 속이기',
    goal: '들켜 버린 내 본체를 치환과 연막으로 숨기세요.',
    learned: ['치환은 맞닿은 두 말의 정체를 바꿉니다. 바꾸는 척만 할 수도 있습니다', '연막 속의 본체는 상대가 스캔해도 분신으로 보입니다', '연막은 3턴이 지나면 걷히고, 처형은 막지 못합니다'],
    dim: ['execute', 'draw', 'tray', 'pouch', 'memo'],
    orbs: ['swap', 'smoke'],
    make: () =>
      scene({
        mine: { A1: [6, 4], A2: [7, 4], A3: [8, 1], A4: [7, 7] }, real: ['A1', 'A3'], shown: ['A1'],
        foe: { B1: [4, 4], B2: [1, 2], B3: [1, 6], B4: [0, 4] }, target: ['B2', 'B3'],
        wheel: ['swap', 'lineScan', 'zoneScan', 'sonar', 'pinpoint', 'smoke', 'tracker'],
      }),
    steps: [
      { label: 'A1과 A2를 치환하기', todo: '<b>치환</b>을 누르고 <b>A1</b>, <b>A2</b>를 차례로 고른 뒤 <b>진짜로 바꾸기</b>를 누르세요.', why: '내 본체 A1의 정체가 들켰고 B1이 노리고 있습니다. 옆에 있는 분신과 정체를 바꾸면 A2가 본체가 됩니다.', want: [{ type: 'activate', test: (p) => p.real === true && [p.a, p.b].sort().join() === 'A1,A2' }], hint: { a: 'A1', b: 'A2', real: true }, no: realOnly },
      { label: '턴 종료하고 지켜보기', todo: '이제 진짜는 <b>A2</b>입니다. <b>턴 종료</b>를 누르고 상대의 수를 지켜보세요.', why: '상대는 진짜로 바꿨는지, 바꾸는 척만 했는지 알 수 없습니다.', want: [{ type: 'end' }], foe: [move('B1', 5, 4), { type: 'execute', attacker: 'B1', target: 'A1' }] },
      { label: 'A2에 연막 씌우기', todo: '상대가 가짜를 처형했습니다! <b>연막</b>을 누르고 본체 <b>A2</b>를 누르세요.', why: 'B1이 다음에는 A2를 의심할 것입니다. 연막을 씌운 말은 3턴 동안 상대가 스캔해도 분신으로 보입니다.', want: [{ type: 'activate', params: { unit: 'A2' } }] },
      { label: '상대의 스캔 지켜보기', todo: '<b>턴 종료</b>를 누르고, 상대가 <b>A2</b>를 스캔하면 어떻게 되는지 보세요.', why: '상대는 내가 어느 말에 연막을 씌웠는지도 모릅니다.', want: [{ type: 'end' }], foe: [move('B1', 6, 4), use({ target: 'A2' }), move('B1', 6, 3)] },
      { label: '연막이 걷히기 전에 달아나기', todo: '속았습니다! 상대에게 A2는 분신으로 보였습니다. 이제 <b>A2</b>를 한 칸 옮기세요.', why: '스캔, 라인 스캔, 정밀 판별까지 모든 정보 구슬이 속습니다. 하지만 3턴이 지나면 연막이 걷히고, 처형은 막지 못합니다.', want: [{ type: 'move', unit: 'A2' }], hint: [8, 5] },
    ],
  },
  {
    name: '단서 모으기',
    art: 'trial-clue-2.webp',
    brief: '정보 구슬 네 가지로 추리하기',
    goal: '숨은 본체 하나를 찾아 처형하세요. 여기서는 구슬을 쓰면 차례가 저절로 넘어갑니다.',
    learned: ['구역 탐지로 넓게, 연쇄 탐지로 좁게 살핍니다', '음파 탐지의 거리로 후보를 더 줄입니다', '대조는 이미 아는 말과 비교해야 답이 나옵니다', '분신으로 밝혀진 말에는 메모로 X를 적어 둡니다'],
    dim: ['draw', 'tray', 'pouch'],
    orbs: ['zoneScan', 'chain', 'sonar', 'compare'],
    make: () =>
      scene({
        mine: { A1: [5, 3], A2: [7, 1], A3: [7, 6] }, real: ['A2', 'A3'],
        foe: { B1: [2, 2], B2: [2, 3], B3: [3, 1], B4: [1, 1], B5: [1, 3], B6: [2, 6], B7: [1, 7], B8: [3, 7] }, target: ['B2', 'B9'],
        wheel: ['zoneScan', 'compare', 'smoke', 'sonar', 'barrier', 'chain', 'tracker'],
      }),
    steps: [
      {
        label: '구역 탐지로 넓게 살피기', todo: '<b>구역 탐지</b>를 누르고, 왼쪽에 모인 말들의 가운데인 <b>B1</b>을 누르세요.', why: '구역 탐지는 고른 칸과 그 둘레 두 칸 안에 본체가 있는지 알려 줍니다. 말이 몰린 곳에 쓰면 한꺼번에 가려낼 수 있습니다.',
        want: [{ type: 'activate', test: (p, s) => s.units.every((u) => u.owner === ME || (hexDist(p, u) <= CONFIG.ZONE_RADIUS) === FLOCK.includes(u.id)) }], hint: { r: 2, c: 2 },
        no: (a) => (a.type === 'activate' ? '왼쪽 다섯 말이 모두 들어오게 B1을 가운데로 골라 보세요' : ''), pass: true, foe: [move('B6', 3, 6)],
      },
      {
        label: '연쇄 탐지로 둘레 살피기', todo: '왼쪽 다섯 가운데 본체가 있습니다! <b>연쇄 탐지</b>를 누르고 <b>B1</b>을 누르세요.', why: '오른쪽 셋은 분신이니 메모로 X를 적어 두었습니다. 연쇄 탐지는 고른 말과 맞닿은 말들을 살핍니다. B1과 맞닿은 말은 B2, B3, B4입니다.',
        memo: { B6: 1, B7: 1, B8: 1 }, want: [{ type: 'activate', params: { target: 'B1' } }], no: (a) => (a.type === 'activate' ? '맞닿은 말이 셋인 B1을 골라 보세요' : ''), pass: true, foe: [move('B7', 1, 6)],
      },
      {
        label: '음파 탐지로 거리 재기', todo: 'B2, B3, B4 가운데 있습니다. <b>음파 탐지</b>를 누르고 내 말 <b>A1</b>을 누르세요.', why: '음파 탐지는 고른 내 말에서 가장 가까운 상대 본체까지 몇 칸인지 알려 줍니다.',
        memo: { B1: 1, B5: 1, B2: 2, B3: 2, B4: 2 }, want: [{ type: 'activate', params: { unit: 'A1' } }], no: (a) => (a.type === 'activate' ? '가장 가까이 있는 A1에서 재어 보세요' : ''), pass: true, foe: [move('B8', 4, 7)],
      },
      {
        label: '대조로 마지막 둘 가리기', todo: '거리는 세 칸입니다. <b>대조</b>를 누르고 <b>B2</b>와 <b>B4</b>를 고르세요.', why: 'A1에서 B2와 B3은 세 칸, B4는 네 칸이니 B4는 분신입니다. 분신인 B4와 정체가 다르면 본체, 같으면 분신입니다.',
        memo: { B4: 1 }, want: [{ type: 'activate', test: (p) => [p.a, p.b].filter((id) => LAST_TWO.includes(id)).length === 1 }], hint: { a: 'B2', b: 'B4' },
        no: (a) => (a.type === 'activate' ? '분신인 줄 아는 말과 비교해야 답이 나옵니다. B2와 B4를 골라 보세요' : ''),
      },
      { label: 'B2 옆으로 가기', todo: '<b>B2</b>가 본체입니다! <b>A1</b>을 B2 쪽으로 옮기세요.', why: '단서를 하나씩 모으면 정밀 판별이 없어도 본체를 찾을 수 있습니다.', memo: { B3: 1, B2: 3 }, want: [{ type: 'move', unit: 'A1', to: [[4, 3], [4, 4]] }] },
      { same: true, todo: '<b>A1</b>을 B2의 바로 옆 칸으로 옮기세요.', why: '맞닿아야 처형할 수 있습니다.', want: [{ type: 'move', unit: 'A1', to: [[3, 3], [3, 2]] }] },
      { label: 'B2 처형하기', todo: '<b>처형</b> 버튼을 누르세요.', why: '하나 남은 본체입니다. 이 처형으로 이깁니다.', want: [{ type: 'execute', attacker: 'A1', target: 'B2' }] },
    ],
  },
  {
    name: '판 흔들기',
    art: 'trial-quake-2.webp',
    brief: '전술 구슬 네 가지로 지키기',
    goal: '쫓기는 본체 A2를 지켜 내세요. 여기서도 구슬을 쓰면 차례가 저절로 넘어갑니다.',
    learned: ['추적 표식을 붙인 말이 치환되면 진짜인지 알 수 있습니다', '충격파는 맞닿은 상대 말을 원하는 칸으로 보냅니다', '장애물은 맞닿은 두 칸을 막습니다', '원격 치환은 멀리 떨어진 말과도 정체를 바꿉니다'],
    dim: ['execute', 'draw', 'tray', 'pouch', 'memo'],
    orbs: ['tracker', 'shockwave', 'barrier', 'remoteSwap'],
    make: () =>
      scene({
        mine: { A1: [6, 2], A2: [8, 0], A3: [7, 5], A4: [6, 7] }, real: ['A2', 'A3'], shown: ['A2', 'B1'],
        foe: { B1: [1, 4], B2: [1, 5], B3: [4, 1], B4: [2, 7] }, target: ['B1', 'B4'],
        wheel: ['tracker', 'remoteSwap', 'sonar', 'barrier', 'lineScan', 'shockwave', 'swap'],
      }),
    steps: [
      { label: '추적 표식 붙이기', todo: '<b>추적 표식</b>을 누르고, 정체가 드러난 본체 <b>B1</b>을 누르세요.', why: '들킨 B1은 곧 옆의 B2와 치환해 숨으려 할 것입니다. 표식을 붙여 두면 그 치환이 진짜인지 알 수 있습니다. 상대는 어느 말에 붙었는지 모릅니다.', want: [{ type: 'activate', params: { target: 'B1' } }], no: (a) => (a.type === 'activate' ? '곧 치환할 것 같은 B1에 붙여 보세요' : ''), pass: true, foe: [use({ a: 'B1', b: 'B2', real: true }), move('B3', 5, 1), move('B3', 6, 1)] },
      { label: '충격파로 날려 보내기', memo: { B2: 3 }, todo: 'B3이 A2를 노립니다! <b>충격파</b>를 누르고 <b>B3</b>을 고른 뒤, 멀리 있는 빈칸을 누르세요.', why: '표식 덕분에 B1과 B2가 진짜로 바뀐 것을 알았습니다. 충격파는 내 말과 맞닿은 상대 말 하나를 원하는 빈칸으로 보냅니다. B3은 A1과 맞닿아 있습니다.', want: [{ type: 'activate', test: (p, s) => p.unit === 'B3' && far(s, p) }], hint: { unit: 'B3', r: 1, c: 1 }, no: (a) => (a.type === 'activate' ? 'A2에게 금방 돌아오지 못하게 더 멀리 보내세요' : ''), pass: true, foe: [chase('B3', 'A2'), chase('B3', 'A2')] },
      { label: '장애물로 길 막기', todo: 'B3이 다시 옵니다. <b>장애물 설치</b>를 누르고, <b>A2</b>와 맞닿은 빈칸 두 개를 차례로 누르세요.', why: '장애물은 맞닿은 빈칸 두 개에 섭니다. 구석에 있는 A2는 두 칸만 막으면 아무도 다가올 수 없습니다.', want: [{ type: 'activate', test: (p) => [[p.r, p.c], [p.r2, p.c2]].map(String).sort().join(' ') === '7,0 8,1' }], hint: { r: 7, c: 0, r2: 8, c2: 1 }, only: ['7,0', '8,1'], no: (a) => (a.type === 'activate' ? 'A2와 맞닿은 두 칸을 막아 보세요' : ''), pass: true, foe: [chase('B3', 'A2'), chase('B3', 'A2')] },
      { label: '원격 치환으로 빠져나가기', todo: '<b>원격 치환</b>을 누르고 <b>A2</b>와 멀리 있는 <b>A4</b>를 고른 뒤 <b>진짜로 바꾸기</b>를 누르세요.', why: '장애물은 여섯 턴 뒤에 사라집니다. 그 전에 정체를 바꿔 둡니다. 원격 치환은 맞닿아 있지 않아도 됩니다.', want: [{ type: 'activate', test: (p) => p.real === true && [p.a, p.b].sort().join() === 'A2,A4' }], hint: { a: 'A2', b: 'A4', real: true }, only: ['A2', 'A4'], no: realOnly },
    ],
  },
  {
    name: '함정 가려내기',
    art: 'trial-trap-2.webp',
    brief: '함정을 피하고 이용하기',
    goal: 'B2와 B3 가운데 하나는 본체, 하나는 함정입니다. 본체만 골라 처형하세요.',
    learned: ['함정을 처형한 사람은 자기 본체 하나를 함께 잃습니다', '함정은 움직이지 못하고, 충격파에도 밀리지 않습니다', '한 번이라도 움직인 말은 함정이 아닙니다', '함정 탐지, 정밀 판별, 대조는 함정을 알아봅니다'],
    dim: ['draw', 'tray', 'pouch'],
    orbs: ['trapScan'],
    make: () =>
      scene({
        mine: { A1: [4, 5], A2: [8, 1], A3: [8, 7], A4: [5, 2] }, real: ['A2', 'A3'], trap: ['A4'],
        foe: { B1: [3, 2], B2: [2, 5], B3: [1, 3], B4: [1, 7], B5: [0, 6] }, target: ['B2', 'B5'], bait: ['B3'],
        wheel: ['trapScan', 'sonar', 'swap', 'lineScan', 'smoke', 'barrier', 'zoneScan'],
      }),
    steps: [
      {
        label: '함정 탐지로 살피기', todo: '<b>함정 탐지</b>를 누르고 <b>B3</b>을 누르세요.', why: '함정은 본체가 아닌데, 처형하면 처형한 사람의 본체가 하나 사라집니다. 함정 탐지는 고른 칸과 맞닿은 칸에 함정이 있는지 알려 줍니다. 쓰고 나면 차례가 저절로 넘어갑니다.',
        memo: { B2: 2, B3: 2 }, want: [{ type: 'activate', test: (p, s) => s.units.filter((u) => u.owner === FOE && hexDist(p, u) <= CONFIG.TRAP_RADIUS).map((u) => u.id).join() === 'B3' }], hint: { r: 1, c: 3 },
        no: (a) => (a.type === 'activate' ? 'B3 하나만 들어오게 B3을 눌러 보세요' : ''), pass: true, foe: [move('B2', 2, 6)],
      },
      { label: 'B2 옆으로 가기', todo: 'B3이 함정입니다! 그렇다면 본체는 <b>B2</b>입니다. <b>A1</b>을 B2의 바로 옆 칸으로 옮기세요.', why: '방금 B2가 한 칸 달아났습니다. 함정은 움직이지 못하니, 움직인 말은 함정이 아니라는 것도 알 수 있습니다.', memo: { B3: 1, B2: 3 }, want: [{ type: 'move', unit: 'A1', to: [[3, 5]] }] },
      { label: 'B2 처형하기', todo: '<b>처형</b> 버튼을 누르세요.', why: '처형하기 전에 뜨는 창에서도 그 말이 움직인 적이 있는지 알려 줍니다.', want: [{ type: 'execute', attacker: 'A1', target: 'B2' }] },
      { label: '내 함정 지켜보기', todo: '상대 본체는 이제 하나입니다. <b>턴 종료</b>를 누르고 내 함정 <b>A4</b>를 지켜보세요.', why: 'A4는 움직이지 못하지만, 상대가 처형하면 상대의 본체가 사라집니다.', want: [{ type: 'end' }], wait: true, foe: [move('B1', 4, 2), { type: 'execute', attacker: 'B1', target: 'A4' }] },
    ],
  },
  {
    name: '꾸미고 지키기',
    art: 'trial-mask-2.webp',
    brief: '위장, 보호막, 행군 써 보기',
    goal: '직접 쳐들어온 상대 본체 B1을 속이고, 막고, 에워싸 처형하세요. 여기서도 위장과 보호막을 쓰면 차례가 저절로 넘어갑니다.',
    learned: ['위장한 분신은 상대가 스캔하면 본체로 보입니다', '보호막을 씌운 말은 상대의 다음 차례가 끝날 때까지 처형당하지 않습니다', '행군은 AP 없이 말을 세 개까지 한 칸씩 옮깁니다'],
    dim: ['draw', 'tray', 'pouch', 'memo'],
    orbs: ['disguise', 'shield', 'march'],
    make: () =>
      scene({
        mine: { A1: [6, 4], A2: [7, 4], A3: [8, 8], A4: [7, 2], A5: [6, 6] }, real: ['A2', 'A3'], shown: ['B1'],
        foe: { B1: [3, 4], B2: [1, 2], B3: [1, 6], B4: [0, 4] }, target: ['B1', 'B5'],
        wheel: ['disguise', 'smoke', 'swap', 'march', 'sonar', 'shield', 'pinpoint'],
      }),
    steps: [
      { label: 'A1을 본체처럼 꾸미기', todo: '<b>위장</b>을 누르고 분신 <b>A1</b>을 누르세요.', why: '위장한 분신은 3턴 동안 상대가 스캔하면 본체로 보입니다. 상대가 처형 기회를 헛되이 쓰게 만들 수 있습니다.', want: [{ type: 'activate', params: { unit: 'A1' } }], no: (a) => (a.type === 'activate' ? '앞에 나가 있는 A1을 꾸며 보세요' : ''), pass: true, foe: [use({ target: 'A1' }), move('B1', 4, 4), move('B1', 5, 4), { type: 'execute', attacker: 'B1', target: 'A1' }] },
      { label: 'A2에 보호막 씌우기', todo: '상대가 속았습니다! 이번에는 <b>보호막</b>을 누르고 본체 <b>A2</b>를 누르세요.', why: '상대는 A1을 본체로 알고 처형 기회 하나를 버렸습니다. 이제 B1이 A2로 다가옵니다. 보호막을 씌운 말은 상대의 다음 차례가 끝날 때까지 처형할 수 없습니다.', want: [{ type: 'activate', params: { unit: 'A2' } }], no: (a) => (a.type === 'activate' ? 'B1이 노리는 본체 A2에 씌워 보세요' : ''), pass: true, foe: [move('B1', 6, 4)] },
      {
        label: '행군으로 에워싸기', todo: 'B1이 보호막에 막혔습니다! <b>행군</b>을 누르고 <b>A2</b>는 뒤로, <b>A4</b>와 <b>A5</b>는 B1 옆으로 한 칸씩 옮기세요.', why: '행군은 AP 없이 말을 세 개까지 한 칸씩 옮깁니다. 옮길 말과 갈 칸을 차례로 누르면 됩니다. 보호막은 상대에게도 보이니, 분신에 씌워 속일 수도 있습니다.',
        want: [{ type: 'activate', test: encircle }], hint: { moves: [{ id: 'A2', r: 8, c: 4 }, { id: 'A4', r: 6, c: 3 }, { id: 'A5', r: 6, c: 5 }] }, only: ['A2', 'A4', 'A5', '8,4', '8,5', '7,5', '6,3', '7,3', '6,5'],
        no: (a) => (a.type === 'activate' ? 'A2는 B1에게서 떨어지고, A4와 A5는 B1 옆에 서야 합니다' : ''),
      },
      { label: 'B1 처형하기', todo: '<b>처형</b> 버튼을 눌러 마지막 본체 <b>B1</b>을 쓰러뜨리세요.', why: '세 말을 움직이고도 AP는 그대로 남아 있습니다.', want: ['A4', 'A5'].map((attacker) => ({ type: 'execute', attacker, target: 'B1' })) },
    ],
  },
  {
    name: '실전',
    art: 'guide-camp-2.webp',
    brief: '쉬운 컴퓨터와 끝까지 겨루기',
    goal: '쉬운 컴퓨터를 이기세요. 말은 8개씩, 시간 제한은 없습니다.',
    learned: ['이제 모든 규칙을 직접 써 봤습니다'],
    free: true,
    make: () => createGame('ai', Math.random, 8),
  },
];

const same = (a, b) => (Array.isArray(b) ? Array.isArray(a) && b.every((x, i) => same(a[i], x)) : a === b);
/** 행동 a 가 받아 줄 행동 w 에 맞는지. s = 행동하기 전의 판 */
export function fits(w, a, s) {
  if (w.type !== a.type) return false;
  if (w.unit && a.unitId !== w.unit) return false;
  if (w.to && !w.to.some((t) => same([a.r, a.c], t))) return false;
  if (w.attacker && a.attacker !== w.attacker) return false;
  if (w.type === 'execute' && w.target && a.target !== w.target) return false;
  if (w.card && s.cards[ME].hand.find((c) => c.uid === a.uid)?.type !== w.card) return false;
  if (w.slot !== undefined && a.slot !== w.slot) return false;
  if (w.params && !Object.entries(w.params).every(([k, v]) => same(a.params?.[k], v))) return false;
  if (w.test && !w.test(a.params || {}, s)) return false;
  return true;
}

/** 단계를 연다: { state, run }. n = 1부터 */
export function openStage(n) {
  const stage = STAGES[n - 1];
  const state = stage.make();
  state.trial = n;
  let script = [];
  const run = {
    n,
    stage,
    step: 0,
    done: false,
    /** 지금 할 일 (자유롭게 두는 단계면 null) */
    now: () => (stage.free || run.done ? null : stage.steps[run.step]),
    /** 지금 받아 줄 수 있는 행동인지 */
    ok: (a, s = state) => !run.now() || run.now().want.some((w) => fits(w, a, s)),
    /** 받아 줄 수 없으면 까닭, 있으면 '' */
    refuse(a, s = state) {
      if (run.ok(a, s)) return '';
      const st = run.now();
      return st.no?.(a) || `지금은 이렇게 해 보세요: ${st.todo.replace(/<[^>]+>/g, '')}`;
    },
    /** 대상을 고르는 도중에 골라도 되는지: 말 이름이나 '행,열' 가운데 하나라도 허락된 것이면 된다 */
    picks: (...names) => !run.now()?.only || names.some((n) => run.now().only.includes(n)),
    /** 받아 준 행동을 실제로 한 뒤에 부른다 */
    advance(s = state) {
      const st = run.now();
      if (!st) return;
      st.after?.(s);
      if (st.pass && s.phase === 'play' && s.current === ME) endTurn(s);
      script = [...(st.foe || [])];
      run.step++;
      run.done = run.step >= stage.steps.length && !st.wait; // wait: 판이 끝나며 단계도 끝난다 (main.js 의 finishGame)
    },
    /** 상대의 다음 수. 대본이 끝났으면 턴을 넘긴다. 대본이 없는 단계는 ai 가 정한다 */
    foe(ai, s) {
      if (stage.free) return easyDecide(ai, s);
      const a = script.shift() || END;
      return typeof a === 'function' ? a(s) : a;
    },
  };
  return { state, run };
}

/** 화살표가 가리킬, 옮기기 좋은 칸: 정해 둔 칸, 없으면 상대 쪽으로 한 칸 */
export function moveHint(s, { want: [w], hint }) {
  if (w.to) return w.to[0];
  if (hint) return hint;
  const u = getUnit(s, w.unit);
  const best = legalMoves(s, w.unit).sort((a, b) => a.r - b.r || Math.abs(a.c - 4) - Math.abs(b.c - 4))[0];
  return best ? [best.r, best.c] : [u.r, u.c];
}

// -- 마지막 단계의 쉬운 컴퓨터 ---------------------------
// 원래의 추리 AI 에게 수를 물어본 뒤, 절반쯤은 엉뚱하게 두거나 그냥 지나친다. 확실한 본체는 가끔 놓친다.
const EASY = { WANDER: 0.7, SKIP_INFO: 0.65, SKIP_SURE: 0.55, PROBE: 0.3 };
const pick = (a) => a[Math.floor(Math.random() * a.length)];
export function easyDecide(ai, s) {
  const a = decide(ai, s);
  if (s.phase !== 'play') return a;
  if (a.type === 'execute') {
    const sure = (probabilities(ai, s).get(a.target) || 0) > 0.99;
    if (Math.random() < (sure ? EASY.SKIP_SURE : 1 - EASY.PROBE)) return END;
    return a;
  }
  if (a.type === 'activate' && Math.random() < EASY.SKIP_INFO) return { type: 'skip' };
  if (a.type === 'move' && Math.random() < EASY.WANDER) {
    const moves = aliveUnits(s, ai.me).flatMap((u) => legalMoves(s, u.id).map((m) => move(u.id, m.r, m.c)));
    if (moves.length) return pick(moves);
  }
  return a;
}

/** 12시에 온 구슬을 어디에 쓰면 좋은지 */
const ORB_TIPS = {
  scan: '의심 가는 상대 말 셋을 고르세요. 그중에 본체가 있는지 알려 줍니다.',
  lineScan: '상대 말이 많이 늘어선 줄에 쓰세요. R 키로 방향을 바꿉니다.',
  zoneScan: '상대 말이 몰린 곳의 가운데를 누르세요.',
  sonar: '상대와 가까운 내 말을 고르세요. 가장 가까운 본체까지의 거리를 알려 줍니다.',
  compare: '이미 정체를 아는 말과 모르는 말을 비교하세요.',
  chain: '둘레에 상대 말이 많이 붙어 있는 말을 고르세요.',
  pinpoint: '가장 의심 가는 말 하나를 확인하세요. 본체인지 바로 알려 줍니다.',
  swap: '본체가 위험하면 진짜로 바꾸고, 안전하면 바꾸는 척만 해서 속이세요.',
  remoteSwap: '멀리 있는 말과도 바꿀 수 있습니다. 본체를 위험한 곳에서 빼내세요.',
  shockwave: '내 본체를 노리는 상대 말을 멀리 보내거나, 상대 말을 내 말 곁으로 데려오세요.',
  smoke: '내 본체에 씌우세요. 상대가 스캔해도 본체인지 알아차리지 못합니다.',
  tracker: '곧 치환할 것 같은 상대 말에 붙이세요. 진짜로 바꿨는지 알 수 있습니다.',
  barrier: '내 본체로 오는 길목 두 칸을 막으세요.',
  trapScan: '처형하고 싶은 말을 가운데로 고르세요. 그 둘레에 함정이 없으면 마음 놓고 다가갈 수 있습니다.',
  disguise: '상대와 가까운 분신에 쓰세요. 상대가 본체로 알고 처형 기회를 버릴 수 있습니다.',
  shield: '위험한 본체에 씌우거나, 분신에 씌워 본체인 척하세요.',
  march: '본체를 빼내면서 다른 말을 앞으로 보내세요. AP는 그대로 남습니다.',
};
/** 마지막 단계에서 지금 도움이 될 한마디 (판의 상황으로 고른다). u = 화면이 아는 것 { step: 세팅 단계 } */
export function freeTip(s, u = {}) {
  if (s.phase === 'setup') return u.step === 'trap' ? ['함정 고르기', '함정 둘은 이 자리에서 움직이지 못합니다. 상대가 처형하고 싶어 할 만한 앞쪽의 말을 골라 보세요.'] : u.step === 'real' ? ['본체 고르기', '본체 둘을 고르세요. 서로 떨어져 있고 상대에게서 먼 말이 안전합니다.'] : ['말 배치', '말을 끌어서 놓으세요. 몇 개는 앞으로 보내 공격하고, 뒤에는 숨을 말을 남겨 두세요.'];
  if (s.phase === 'placement') return ['구슬 놓기', '칸의 숫자는 몇 턴 뒤에 12시로 오는지입니다. 숫자 색이 파란 칸은 내가, 빨간 칸은 상대가 쓰게 됩니다.'];
  if (s.phase !== 'play') return ['끝', ''];
  if (s.current !== ME) return ['상대 차례', '상대가 어떤 구슬을 쓰는지, 어느 말이 달아나는지 눈여겨보세요.'];
  const near = aliveUnits(s, ME).some((a) => legalMoves(s, a.id).length) && s.ap > 0;
  if (s.armed) return [`12시 구슬: ${CARD_DEFS[s.armed.type].name}`, ORB_TIPS[s.armed.type]];
  if (s.cards[ME].hand.length >= CONFIG.HAND_MAX) return ['보유 구슬이 가득 찼습니다', '필요 없는 구슬은 주머니로 끌어다 버리세요. AP가 들지 않습니다.'];
  if (s.log.some((e) => e.type === 'scan' && e.player === ME && e.turn === s.turn)) return ['단서 정리', '메모 버튼을 누르고 상대 말을 누르면 표시를 남길 수 있습니다. 의심 가는 말에 적어 두세요.'];
  if (s.turn <= 4 && near) return ['앞으로', '말 두세 개를 상대 쪽으로 보내 두세요. 맞닿아야 처형할 수 있습니다.'];
  if (!s.cards[ME].hand.length) return ['구슬 뽑기', '주머니를 눌러 구슬을 뽑아 두면 원판을 내게 유리하게 바꿀 수 있습니다.'];
  return ['판단', '처형은 네 번뿐입니다. 한 번도 움직이지 않은 말은 함정일 수 있으니, 움직인 말부터 의심해 보세요.'];
}
