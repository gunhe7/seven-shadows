// 구슬 스킬 장면의 대본: 게임 이벤트 하나를 3D 엔진이 알아듣는 정보와 화면 자막으로 바꾼다.
// 비밀 지키기: 결과(ev.result)와 진짜/가짜는 그 구슬을 쓴 사람의 화면에만 넘긴다. 모르는 값은 -1 이고, 그때 장면은 언제나 똑같다.
import { CARD_DEFS, infoText } from './cards.js';
import { ORB_ORDER } from './orbart.js';
import { N, aliveUnits, coordLabel, lineCells } from './state.js';

/** 장면 하나가 차지하는 시간 (이만큼 턴 시간을 돌려준다) */
export const SCENE_MS = 4300;
/** 상대가 쓴 구슬은 장면 앞에 카드가 먼저 나온다 */
export const CARD_MS = 1900;

export const isSkill = (ev) => ['scan', 'card', 'swap'].includes(ev.type) && !!CARD_DEFS[ev.card];

const pos = (r, c) => [c + 0.5 * (r & 1), r * 0.8660254];
const gap = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]);
const at = (u) => pos(u.r, u.c);

/** 이 말들을 장면의 주인공으로 */
function cast(s, ev, vw) {
  const index = (id) => s.units.findIndex((u) => u.id === id);
  const some = (ids) => ids.map(index).filter((i) => i >= 0);
  switch (ev.card) {
    case 'lineScan': {
      const cells = lineCells(ev.axis, ev.index).map(([r, c]) => [r, c]);
      const tall = cells.length > 1 && cells[0][0] !== cells[cells.length - 1][0];
      return { cells: cells.sort((a, b) => (tall ? a[0] - b[0] : a[1] - b[1])) };
    }
    case 'zoneScan': {
      // 가운데 칸을 맨 앞에
      const cells = ev.cells.map(([r, c]) => [r, c]);
      const mid = cells.map(([r, c]) => pos(r, c)).reduce((m, p) => [m[0] + p[0] / cells.length, m[1] + p[1] / cells.length], [0, 0]);
      const heart = ev.params && Number.isInteger(ev.params.r) ? pos(ev.params.r, ev.params.c) : mid;
      return { cells: cells.sort((a, b) => gap(pos(...a), heart) - gap(pos(...b), heart)) };
    }
    case 'swap':
    case 'remoteSwap':
      return { units: some([ev.a, ev.b]) };
    case 'shockwave': {
      // 밀어낸 내 말: 밀려난 방향의 반대편에 붙어 있던 말
      let from = null;
      for (let r = 0; r < N; r++) for (let c = 0; c < N; c++) if (coordLabel(r, c) === ev.from) from = pos(r, c);
      const to = pos(...ev.to);
      const side = (u) => (from[0] - at(u)[0]) * (to[0] - from[0]) + (from[1] - at(u)[1]) * (to[1] - from[1]);
      const pusher = from && aliveUnits(s, ev.player).filter((u) => gap(at(u), from) < 1.1).sort((a, b) => side(b) - side(a))[0];
      return { units: some([ev.unit, pusher && pusher.id]) };
    }
    case 'smoke': {
      // 어느 말인지는 쓴 사람만 안다. 상대에게는 진영 전체를 안개가 훑는 장면
      const own = ev.player === vw && s.units.find((u) => u.owner === vw && u.alive && u.smokeUntil === ev.until);
      return { units: some(own ? [own.id] : aliveUnits(s, ev.player).map((u) => u.id)) };
    }
    case 'tracker':
      return { units: some([ev.target]) };
    case 'barrier':
      return { cells: [[ev.r, ev.c], [ev.r2, ev.c2]].filter(([r]) => r !== undefined) };
    default:
      return { units: some(ev.ids || []) };
  }
}

/** 치환이 진짜였는지: 쓴 사람과, 추적 표식으로 알아낸 사람만 안다. 모르면 null */
function truth(s, ev, vw) {
  if (ev.type !== 'swap') return null;
  if (ev.reveal && ev.reveal.player === vw) return !!ev.reveal.real;
  if (ev.player !== vw) return null;
  const entry = s.log.find((e) => e.id === ev.id);
  const p = entry && entry.privates.find((x) => x.player === vw && (x.kind === 'real' || x.kind === 'fake'));
  return p ? p.kind === 'real' : null;
}

/** 엔진에 넘길 정보. 보여 줄 수 없는 경우 null */
export function sceneSpec(s, ev, vw, team) {
  const kind = ORB_ORDER.indexOf(ev.card);
  if (kind < 0) return null;
  const who = cast(s, ev, vw);
  if (!(who.units || []).length && !(who.cells || []).length) return null;
  const known = ev.type === 'scan' && ev.player === vw && ev.result !== undefined;
  const real = truth(s, ev, vw);
  return { kind, team, res: known ? Number(ev.result) || 0 : -1, real: real === null ? -1 : real ? 1 : 0, ...who };
}

/** 결과가 드러나는 순간의 자막: { main, sub, tone } (tone = good 찾음 / cold 없음 / plain) */
export function sceneText(s, ev, vw, foe, josa) {
  const mine = ev.player === vw;
  const list = (ids) => ids.join(', ');
  if (ev.type === 'scan') {
    const place = ev.kind === 'units' ? list(ev.ids) : ev.label;
    if (!mine) return { main: `${place}${ev.card === 'sonar' ? '' : ' 탐지'}`, sub: `결과는 ${foe}만 압니다`, tone: 'plain' };
    const good = ev.card === 'compare' ? null : !!ev.result;
    return { main: infoText(ev.card, ev.result), sub: place, tone: good === null ? 'plain' : good ? 'good' : 'cold' };
  }
  if (ev.type === 'swap') {
    const pair = `${ev.a}${josa(ev.a, '과/와')} ${ev.b}`;
    const real = truth(s, ev, vw);
    if (mine) return { main: real ? '정체를 진짜로 바꿨습니다' : '바꾸는 척만 했습니다', sub: `${pair} / 상대는 진짜인지 모릅니다`, tone: real ? 'good' : 'plain' };
    if (real !== null) return { main: real ? '진짜로 바꿨습니다' : '바꾸는 척만 했습니다', sub: `${pair} / 추적 표식이 알려 준 사실입니다`, tone: 'good' };
    return { main: `${pair}의 정체를 섞었습니다`, sub: `진짜로 바꿨는지는 ${foe}만 압니다`, tone: 'plain' };
  }
  switch (ev.card) {
    case 'shockwave':
      return { main: `${ev.unit}${josa(ev.unit, '을/를')} 날려 보냈습니다`, sub: `${ev.from}에서 ${coordLabel(...ev.to)}${josa(coordLabel(...ev.to), '으로/로')}`, tone: 'plain' };
    case 'smoke': {
      const own = mine && s.units.find((u) => u.owner === vw && u.alive && u.smokeUntil === ev.until);
      return own
        ? { main: `${own.id}${josa(own.id, '이/가')} 분신처럼 보입니다`, sub: `턴 ${ev.until}이 끝날 때까지`, tone: 'plain' }
        : { main: '말 하나가 안개에 숨었습니다', sub: `어떤 말인지는 ${foe}만 압니다`, tone: 'plain' };
    }
    case 'tracker':
      return { main: `${ev.target}에 표식을 붙였습니다`, sub: mine ? '이 말이 치환되면 진짜인지 알 수 있습니다' : '이 말을 치환하면 진짜인지 들킵니다', tone: 'plain' };
    case 'barrier':
      return { main: '길이 막혔습니다', sub: `턴 ${ev.until}이 끝날 때까지 지나갈 수 없습니다`, tone: 'plain' };
    default:
      return null;
  }
}
