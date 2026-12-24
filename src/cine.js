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
/** 함정을 처형했다: 처형한 사람의 본체가 함께 사라지는 장면이 나온다 */
export const isSprung = (ev) => ev.type === 'execute' && ev.role === 'trap';
/** 본체를 처형했고 아직 남은 본체가 있다: 스쳐 지나가며 베는 장면이 나온다 (마지막 본체는 마지막 장면이 보여 준다) */
export const isSlain = (ev) => ev.type === 'execute' && ev.hit && ev.left > 0;
/** 3D 장면이 나오는 이벤트 (이만큼 턴 시간을 돌려준다) */
export const hasScene = (ev) => isSkill(ev) || isSprung(ev) || isSlain(ev);

// cpp/cine.hpp 의 C_FINALE, C_SPRUNG, C_SLAY
const FINALE = ORB_ORDER.length;
const SPRUNG = FINALE + 1;
const SLAY = FINALE + 2;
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
    case 'zoneScan':
    case 'trapScan': {
      // 가운데 칸을 맨 앞에
      const cells = ev.cells.map(([r, c]) => [r, c]);
      const mid = cells.map(([r, c]) => pos(r, c)).reduce((m, p) => [m[0] + p[0] / cells.length, m[1] + p[1] / cells.length], [0, 0]);
      const heart = ev.params && Number.isInteger(ev.params.r) ? pos(ev.params.r, ev.params.c) : mid;
      return { cells: cells.sort((a, b) => gap(pos(...a), heart) - gap(pos(...b), heart)) };
    }
    case 'swap':
    case 'remoteSwap':
      return { units: some([ev.a, ev.b]) };
    case 'shield':
      return { units: some([ev.unit]) };
    case 'march':
      return { units: some(ev.moves.map((m) => m.unit)) };
    case 'shockwave': {
      if (ev.caught) {
        // 함정은 밀리지 않는다: 부딪친 내 말 하나와 함께
        const t = s.units[index(ev.unit)];
        const by = aliveUnits(s, ev.player).find((u) => gap(at(u), at(t)) < 1.1);
        return { units: some([ev.unit, by && by.id]) };
      }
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
    case 'disguise': {
      // 연막과 같다: 어느 분신인지는 쓴 사람만 안다
      const own = ev.player === vw && s.units.find((u) => u.owner === vw && u.alive && u.disguiseUntil === ev.until);
      return { units: some(own ? [own.id] : aliveUnits(s, ev.player).map((u) => u.id)) };
    }
    case 'tracker': {
      // 붙인 사람만 어느 말인지 안다. 당한 쪽에게는 진영 전체를 겨누는 장면
      const t = marked(s, ev, vw);
      return { units: some(t ? [t.id] : aliveUnits(s, 1 - ev.player).map((u) => u.id)) };
    }
    case 'barrier':
      return { cells: [[ev.r, ev.c], [ev.r2, ev.c2]].filter(([r]) => r !== undefined) };
    default:
      return { units: some(ev.ids || []) };
  }
}

/** 추적 표식이 붙은 말. 붙인 사람이 아니면 undefined */
const marked = (s, ev, vw) => (ev.player === vw ? s.units.find((u) => u.tracked && u.tracked.by === vw && u.tracked.until === ev.until) : undefined);

/** 치환이 진짜였는지: 쓴 사람과, 추적 표식으로 알아낸 사람만 안다. 모르면 null */
function truth(s, ev, vw) {
  if (ev.type !== 'swap') return null;
  if (ev.reveal && ev.reveal.player === vw) return !!ev.reveal.real;
  if (ev.player !== vw) return null;
  const entry = s.log.find((e) => e.id === ev.id);
  const p = entry && entry.privates.find((x) => x.player === vw && (x.kind === 'real' || x.kind === 'fake'));
  return p ? p.kind === 'real' : null;
}

/** 상대의 정보 구슬이 내 연막(veil)이나 위장(bait)에 속았으면 그 말의 이름, 아니면 ''. 주인만 안다 */
function trick(s, ev, vw, kind) {
  if (ev.type !== 'scan' || ev.player === vw) return '';
  return s.log.find((e) => e.id === ev.id)?.privates?.find((x) => x.player === vw && x.kind === kind)?.text || '';
}

/** 엔진에 넘길 정보. 보여 줄 수 없는 경우 null */
export function sceneSpec(s, ev, vw, team) {
  const kind = ORB_ORDER.indexOf(ev.card);
  if (kind < 0) return null;
  const who = cast(s, ev, vw);
  if (!(who.units || []).length && !(who.cells || []).length) return null;
  const known = ev.type === 'scan' && ev.player === vw && ev.result !== undefined;
  const real = truth(s, ev, vw);
  // 연막에 속으면 언제나 '본체 없음', 위장에 속으면 '본체 있음' 쪽이다 (거리와 비교는 값이 여럿이라 그대로 둔다)
  const plain = !['sonar', 'compare'].includes(ev.card);
  const res = known ? Number(ev.result) || 0 : ev.caught ? 1 : plain && trick(s, ev, vw, 'veil') ? 0 : plain && trick(s, ev, vw, 'bait') ? 1 : -1;
  return { kind, team, res, real: real === null ? -1 : real ? 1 : 0, ...who };
}
/** 함정이 터지는 장면: 처형된 함정, 처형한 말, 함께 사라진 본체 */
export function sprungSpec(s, ev, team) {
  const units = [ev.target, ev.attacker, ev.lost].map((id) => s.units.findIndex((u) => u.id === id));
  return units.some((i) => i < 0) ? null : { kind: SPRUNG, team, units };
}
export function sprungText(ev, vw, foe, josa) {
  if (ev.player === vw) return { main: '함정이었습니다!', sub: `내 본체 ${ev.lost}${josa(ev.lost, '이/가')} 함께 사라졌습니다`, tone: 'trap' };
  return { main: `${foe}${josa(foe, '이/가')} 함정에 걸렸습니다!`, sub: `${foe}의 본체 ${ev.lost}${josa(ev.lost, '이/가')} 함께 사라졌습니다`, tone: 'good' };
}
/** 본체 하나가 쓰러지는 장면: 처형된 본체, 처형한 말. 벤 사람에게는 금빛, 잃은 사람에게는 핏빛 */
export function slaySpec(s, ev, vw, team) {
  const units = [ev.target, ev.attacker].map((id) => s.units.findIndex((u) => u.id === id));
  return units.some((i) => i < 0) ? null : { kind: SLAY, team, res: ev.player === vw ? 1 : 0, units };
}
export function slayText(ev, vw, foe, josa) {
  if (ev.player === vw) return { main: '본체를 찾아냈습니다!', sub: `${ev.target}${josa(ev.target, '은/는')} 본체였습니다. 남은 상대 본체 ${ev.left}기`, tone: 'good' };
  return { main: '내 본체가 쓰러졌습니다', sub: `${foe}${josa(foe, '이/가')} ${ev.target}${josa(ev.target, '을/를')} 처형했습니다. 남은 내 본체 ${ev.left}기`, tone: 'trap' };
}

/** 결과가 드러나는 순간의 자막: { main, sub, tone } (tone = good 찾음 / cold 없음 / plain) */
export function sceneText(s, ev, vw, foe, josa) {
  const mine = ev.player === vw;
  const list = (ids) => ids.join(', ');
  if (ev.type === 'scan') {
    const place = ev.kind === 'units' ? list(ev.ids) : ev.label;
    const hid = trick(s, ev, vw, 'veil');
    const bait = !hid && trick(s, ev, vw, 'bait');
    if (bait) return { main: `${foe}에게는 ${bait}${josa(bait, '이/가')} 본체로 보입니다`, sub: '위장이 먹혔습니다. 처형하면 기회만 하나 버리게 됩니다', tone: 'good' };
    if (hid) return { main: `${foe}에게는 ${hid}${josa(hid, '이/가')} 분신으로 보입니다`, sub: '연막이 본체를 숨겼습니다. 스캔해도 본체인지 알아차리지 못합니다', tone: 'good' };
    if (!mine) return { main: `${place}${ev.card === 'sonar' ? '' : ' 탐지'}`, sub: `결과는 ${foe}만 압니다`, tone: 'plain' };
    const trap = ev.result === 2 && ev.card === 'pinpoint' ? '처형하면 내 본체 하나를 잃습니다' : ev.result && ev.card === 'trapScan' ? '이 가운데 함정이 있습니다' : '';
    if (trap) return { main: infoText(ev.card, ev.result), sub: `${place} / ${trap}`, tone: 'trap' };
    const good = ev.card === 'compare' ? null : !!ev.result;
    return { main: infoText(ev.card, ev.result), sub: place, tone: good === null ? 'plain' : good ? 'good' : 'cold' };
  }
  if (ev.type === 'swap') {
    const pair = `${ev.a}${josa(ev.a, '과/와')} ${ev.b}`;
    const real = truth(s, ev, vw);
    if (mine) return { main: real ? '정체를 진짜로 바꿨습니다' : '바꾸는 척만 했습니다', sub: `${pair} / 추적 표식이 붙어 있었다면 상대도 압니다`, tone: real ? 'good' : 'plain' };
    if (real !== null) return { main: real ? '진짜로 바꿨습니다' : '바꾸는 척만 했습니다', sub: `${pair} / 추적 표식이 알려 준 사실입니다`, tone: 'good' };
    return { main: `${pair}의 정체를 섞었습니다`, sub: `진짜로 바꿨는지는 ${foe}만 압니다`, tone: 'plain' };
  }
  switch (ev.card) {
    case 'shockwave':
      if (ev.caught) return { main: `${ev.unit}${josa(ev.unit, '은/는')} 함정입니다!`, sub: mine ? '밀리지 않는 말은 함정입니다. 처형하지 마세요' : `꿈쩍하지 않아 내 함정이라는 것이 드러났습니다`, tone: mine ? 'good' : 'trap' };
      return { main: `${ev.unit}${josa(ev.unit, '을/를')} 날려 보냈습니다`, sub: `${ev.from}에서 ${coordLabel(...ev.to)}${josa(coordLabel(...ev.to), '으로/로')}`, tone: 'plain' };
    case 'smoke': {
      const own = mine && s.units.find((u) => u.owner === vw && u.alive && u.smokeUntil === ev.until);
      return own
        ? { main: `${own.id}${josa(own.id, '을/를')} 연막에 숨겼습니다`, sub: `${ev.until}턴이 끝날 때까지 ${foe}${josa(foe, '이/가')} 스캔해도 분신으로 보입니다`, tone: 'plain' }
        : { main: '말 하나가 안개에 숨었습니다', sub: `어떤 말인지는 ${foe}만 압니다`, tone: 'plain' };
    }
    case 'tracker': {
      const t = marked(s, ev, vw);
      return t
        ? { main: `${t.id}에 몰래 표식을 붙였습니다`, sub: `${ev.until}턴이 끝날 때까지 치환하면 진짜인지 알 수 있습니다`, tone: 'plain' }
        : { main: '내 말 하나에 표식이 붙었습니다', sub: `어떤 말인지는 ${foe}만 압니다. 그 말을 치환하면 진짜인지 들킵니다`, tone: 'plain' };
    }
    case 'disguise': {
      const own = mine && s.units.find((u) => u.owner === vw && u.alive && u.disguiseUntil === ev.until);
      return own
        ? { main: `${own.id}${josa(own.id, '을/를')} 본체처럼 꾸몄습니다`, sub: `${ev.until}턴이 끝날 때까지 ${foe}${josa(foe, '이/가')} 스캔하면 본체로 보입니다`, tone: 'plain' }
        : { main: '분신 하나가 본체로 위장했습니다', sub: `어떤 말인지는 ${foe}만 압니다. 스캔 결과를 그대로 믿지 마세요`, tone: 'plain' };
    }
    case 'shield':
      return { main: `${ev.unit}${josa(ev.unit, '을/를')} 보호막으로 감쌌습니다`, sub: mine ? `${foe}의 다음 차례가 끝날 때까지 처형할 수 없습니다` : '내 차례가 끝날 때까지 이 말은 처형할 수 없습니다. 본체일까요, 속임수일까요', tone: 'plain' };
    case 'march': {
      const ids = list(ev.moves.map((m) => m.unit));
      return { main: `${ids} 행군`, sub: `말 ${ev.moves.length}개가 한 칸씩 움직였습니다. 움직인 말은 함정이 아닙니다`, tone: 'plain' };
    }
    case 'barrier':
      return { main: '길이 막혔습니다', sub: `${ev.until}턴이 끝날 때까지 지나갈 수 없습니다`, tone: 'plain' };
    default:
      return null;
  }
}

// ---------------------------------------------------------------- 마지막 장면
/** 마지막 장면의 시각 (초). cpp/cine.hpp 의 F_HIT, F_BEAT, F_NEXT, F_TITLE 과 같은 값 */
const josaOf = (id) => (/[2459]$/.test(id) ? '를' : '을');
export const finaleTimes = (kill, two) => {
  const beat = kill ? 2.35 : 2.75;
  return { hit: kill ? 1.15 : 0.95, beat, next: two ? beat + 1.25 : 0, title: beat + 1.55 + (two ? 1.25 : 0) };
};
/**
 * 판이 끝나는 장면. 마지막 본체가 처형되면 그 본체가, 처형 기회가 떨어지면 끝내 숨은 본체가 주인공이다.
 * me = 보는 사람, seat = 화면 색으로 바꾸는 함수, foe = 상대를 부르는 말. 보여 줄 수 없으면 null
 */
export function finaleSpec(s, evs, me, seat, foe) {
  const index = (id) => s.units.findIndex((u) => u.id === id);
  const sprung = s.winReason === 'trap' ? evs.find(isSprung) : null; // 함정에 걸려 마지막 본체를 잃었다
  const kill = sprung ? { target: sprung.lost } : ['chances', 'surrender'].includes(s.winReason) ? null : evs.find((e) => e.type === 'execute' && e.hit);
  const owner = kill ? 1 - s.winner : s.winner; // 드러나는 본체의 주인
  const stars = kill ? [kill.target] : s.units.filter((u) => u.owner === owner && u.alive && s.real[owner].includes(u.id)).map((u) => u.id);
  if (!stars.length || stars.some((id) => index(id) < 0)) return null;
  const win = me === null || s.winner === me;
  const mine = owner === me;
  const who = mine ? '내' : `${foe}의`;
  const lines = stars.map((id) => {
    const u = s.units[index(id)];
    return {
      top: sprung ? '함정에 걸린 본체' : kill ? '마지막 본체' : mine ? '끝까지 들키지 않은 본체' : '끝내 찾지 못한 본체',
      main: `${who} 본체 ${id}`,
      sub: sprung ? (win ? '내 함정이 마지막 본체를 데려갔습니다' : `함정 ${sprung.target}${josaOf(sprung.target)} 처형해 마지막 본체를 잃었습니다`) : kill ? (win ? '모든 본체를 쓰러뜨렸습니다' : '모든 본체가 쓰러졌습니다') : `${coordLabel(u.r, u.c)}에 숨어 있었습니다`,
    };
  });
  return {
    win,
    kill: !!kill,
    lines,
    spec: { kind: FINALE, team: seat(owner), res: win ? 1 : 0, real: kill ? 1 : 0, units: [...stars, ...(kill?.attacker ? [kill.attacker] : [])].map(index).filter((i) => i >= 0) },
  };
}
