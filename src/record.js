// 전투 기록: 규칙 엔진의 기록(s.log)을 차례별 카드로 바꾼다. 큰 구슬 그림 + 쉬운 한 문장 + 결과 표.
// 비밀은 엔진이 이미 걸러 준다: e.d 에는 공개 정보만, e.privates 에는 볼 수 있는 사람(player)이 적혀 있다.
import { CONFIG } from './config.js';
import { CARD_DEFS } from './cards.js';
import { ICONS, CARD_ICON, orbStyle } from './icons.js';
import { coordLabel, playerName } from './state.js';

/** 받침에 맞는 조사: pair = '이/가', '을/를', '은/는', '과/와', '으로/로' (앞 = 받침 있음) */
const DIGIT_BATCHIM = [1, 1, 0, 1, 0, 0, 1, 1, 1, 0]; // 영 일 이 삼 사 오 육 칠 팔 구
export function josa(word, pair) {
  const [withB, noB] = pair.split('/');
  const ch = String(word).trim().slice(-1);
  let has = false;
  let rieul = false;
  const code = ch.charCodeAt(0) - 0xac00;
  if (code >= 0 && code < 11172) {
    const fin = code % 28;
    has = fin !== 0;
    rieul = fin === 8;
  } else if (/\d/.test(ch)) {
    has = !!DIGIT_BATCHIM[Number(ch)];
    rieul = ch === '1' || ch === '7' || ch === '8';
  } else has = /[LMNR]/i.test(ch);
  if (pair === '으로/로' && rieul) return noB;
  return has ? withB : noB;
}

/** 화면에서 부르는 이름: 컴퓨터 대전 = 나 / 컴퓨터, 온라인 = 나 / 상대, 보는 사람이 없으면 P1 / P2 */
export const whoName = (s, me, p) => (me === null ? playerName(p) : p === me ? '나' : s.mode === 'ai' ? '컴퓨터' : '상대');

const TYPE_OF = Object.fromEntries(Object.entries(CARD_DEFS).map(([t, d]) => [d.name, t]));
const orb = (t, cls = '') => `<span class="rec-orb ${cls}" data-orb="${t}" title="${CARD_DEFS[t].name}" style="${orbStyle(t)}">${CARD_ICON[t]}</span>`;
const seal = (ic, cls = '') => `<span class="rec-seal ${cls}">${ICONS[ic]()}</span>`;
const unit = (id, pair) => `<b class="rec-unit">${id}</b>${pair ? josa(id, pair) : ''}`;
const cell = (t, pair) => `<b class="rec-cell">${String(t).replace(/[[\]]/g, '')}</b>${pair ? josa(t, pair) : ''}`;
const list = (ids, pair) => ids.map((id, i) => unit(id, i === ids.length - 1 ? pair : '')).join(', ');
const path = (from, to) => `<span class="rec-path">${cell(from)}${ICONS.arrow()}${cell(to)}</span>`;
/** 결과 표. kind: yes = 찾았다 / no = 없다 / info = 알려 준 것 / hid = 나는 볼 수 없다 / veil / bait = 내 연막 / 위장에 상대가 속았다 / trap = 함정 */
const RES_ICON = { yes: 'crown', no: 'close', info: 'eye', hid: 'lock', veil: 'smoke', bait: 'mask', trap: 'trap' };
const result = (kind, text, note = '') => `<div class="rec-res ${kind}">${ICONS[RES_ICON[kind]]()}<b>${text}</b>${note ? `<small>${note}</small>` : ''}</div>`;

/** 정보 구슬로 무엇을 했는지 한 문장 (foe = 살핌을 당한 쪽의 "내" / "컴퓨터의" / "상대의") */
function looked(t, d, foe) {
  const ids = d.ids || [];
  switch (t) {
    case 'scan':
      return `${foe} 말 ${list(ids)} 가운데 본체가 있는지 살폈습니다.`;
    case 'lineScan':
      return `${cell(String(d.label).replace(/ \(.+\)$/, '').replace(/줄$/, ''))} 줄에 ${foe} 본체가 있는지 살폈습니다.`;
    case 'zoneScan':
      return `${cell(String(d.label).split(' ')[0])} 주변에 ${foe} 본체가 있는지 살폈습니다.`;
    case 'sonar':
      return `말 ${unit(ids[0])}에서 가장 가까운 ${foe} 본체까지 거리를 쟀습니다.`;
    case 'compare':
      return `${foe} 말 ${unit(ids[0], '과/와')} ${unit(ids[1])}의 정체가 서로 같은지 비교했습니다.`;
    case 'chain':
      return `${foe} 말 ${unit(ids[0], '과/와')} 맞닿은 말들 가운데 본체가 있는지 살폈습니다.`;
    case 'pinpoint':
      return `${foe} 말 ${unit(ids[0], '의')} 정체를 확인했습니다.`;
    case 'trapScan':
      return `${cell(String(d.label).split(' ')[0])} 주변에 ${foe} 함정이 있는지 살폈습니다.`;
  }
  return '상대 말을 살폈습니다.';
}

/** 나에게만 보이는 결과를 쉬운 말로: [종류, 큰 글자, 작은 글자] */
function secret(e, p) {
  const t = p.text;
  if (p.kind === 'veil') return ['veil', '연막에 속았습니다', `${t}${josa(t, '이/가')} 분신으로 보임`];
  if (p.kind === 'bait') return ['bait', '위장에 속았습니다', `${t}${josa(t, '이/가')} 본체로 보임`];
  if (e.type === 'swap') {
    const said = p.kind === 'real' ? '진짜로 바꿨습니다' : '바꾸는 척만 했습니다';
    return [p.kind === 'real' ? 'yes' : 'no', said, t.startsWith('표식') ? '추적 표식이 알려 줌' : ''];
  }
  if (e.card === 'smoke') return ['info', `숨긴 말 ${t.replace('대상 ', '')}`];
  if (e.card === 'disguise') return ['info', `꾸민 분신 ${t.replace('대상 ', '')}`];
  if (e.card === 'tracker') return ['info', `표식을 붙인 말 ${t.replace('대상 ', '')}`];
  if (e.card === 'pinpoint') return p.kind === 'trap' ? ['trap', '함정입니다', '처형 금지'] : [p.kind === 'hit' ? 'yes' : 'no', p.kind === 'hit' ? '본체입니다' : '분신입니다'];
  if (e.card === 'trapScan') return p.kind === 'trap' ? ['trap', '함정이 있습니다'] : ['no', '함정이 없습니다'];
  if (e.card === 'compare') return ['info', t.startsWith('같음') ? '정체가 같습니다' : '정체가 다릅니다', t.startsWith('같음') ? '둘 다 본체, 둘 다 함정, 둘 다 분신 중 하나' : '본체, 함정, 분신 중 서로 다른 것'];
  return [p.kind === 'hit' ? 'yes' : p.kind === 'miss' ? 'no' : 'info', t];
}

/**
 * s = 게임 상태, me = 화면 주인(없으면 null), vw = 비밀을 볼 수 있는 사람(0 / 1 / 'all'), seen = 이미 보여 준 기록 번호(이보다 뒤는 새 것으로 표시)
 */
export function recordHTML(s, { me, vw, seen = Infinity, fmt = (t) => t }) {
  if (!s.log.length) return '<li class="rec-empty">아직 기록이 없습니다.<br>게임이 시작되면 여기에 쌓입니다.</li>';
  const nm = (p) => whoName(s, me, p);
  const who = (p, pair) => {
    const n = nm(p);
    if (n === '나') return pair === '이/가' ? `<b class="rec-who p${p}">내</b>가` : pair === '의' ? `<b class="rec-who p${p}">내</b>` : `<b class="rec-who p${p}">나</b>`;
    return `<b class="rec-who p${p}">${n}</b>${pair === '의' ? '의' : pair ? josa(n, pair) : ''}`;
  };
  const out = [];
  const tiles = s.log.filter((e) => e.type === 'seed' || e.type === 'place');
  let tiled = false;

  const push = (e, { pic, title, tag = '', text = '', more = '', cls = '' }) =>
    out.push(`<li class="rec p${e.player} ${cls}${e.id > seen ? ' new' : ''}">${pic}<div class="rec-body"><h4><span>${title}</span>${tag ? `<em>${tag}</em>` : ''}</h4>${text ? `<p>${text}</p>` : ''}${more}</div></li>`);

  s.log.forEach((e, i) => {
    const d = e.d;
    const def = CARD_DEFS[e.card];
    const mine = (e.privates || []).filter((p) => vw === 'all' || p.player === vw);
    const W = who(e.player, '이/가');
    const F = who(1 - e.player, '의');
    const open = mine
      .map((p) => {
        const [kind, big, small = ''] = secret(e, p);
        const note = vw === 'all' ? `${nm(p.player) === '나' ? '나' : nm(p.player)}만 알던 결과` : '나만 보임';
        return result(kind, big, [small, note].filter(Boolean).join(' / '));
      })
      .join('');
    if (!d && !['turnStart', 'endTurn'].includes(e.type)) return void push(e, { pic: seal('scroll'), title: fmt(e.text), cls: 'slim' });

    switch (e.type) {
      case 'turnStart':
        return void out.push(`<li class="rec-turn p${e.player}"><i>${e.turn}</i><b>${nm(e.player) === '나' ? '내 차례' : `${nm(e.player)} 차례`}</b></li>`);
      case 'coin':
        return void push(e, { pic: seal('crown', 'gold'), title: '게임 시작', text: `동전 던지기 결과 ${W} <b>먼저</b> 시작합니다. 처형 기회는 각자 ${CONFIG.EXECUTE_CHANCES}번입니다.`, cls: 'sys' });
      case 'seed':
      case 'place': {
        // 원판에 처음 놓은 구슬은 한 장에 모아 보여 준다 (테두리 색 = 놓은 사람, 금색 = 처음부터 있던 것)
        if (tiled || (e.type === 'seed' && tiles.some((x) => x.type === 'place'))) return;
        tiled = true;
        return void out.push(`<li class="rec tiles sys"><div class="rec-body"><h4><span>원판에 놓인 구슬</span><em>${tiles.length}/${CONFIG.WHEEL_SLOTS}</em></h4><div class="rec-tiles">${tiles.map((x) => orb(x.card, x.type === 'seed' ? 'by-none' : `p${x.player}`)).join('')}</div><p>테두리 색은 놓은 사람입니다. 금색은 처음부터 있던 구슬입니다.</p></div></li>`);
      }
      case 'arm': {
        // 쓰거나 넘기면 그 기록이 대신한다. 아직 고르는 중일 때만 보여 준다
        const later = s.log.slice(i + 1).some((x) => x.turn === e.turn && x.card === e.card && ['scan', 'swap', 'card', 'discardArmed'].includes(x.type));
        if (later || s.phase === 'over' || e.turn !== s.turn) return;
        return void push(e, { pic: orb(e.card, 'big'), title: def.name, tag: '이번 턴', text: `${W} 지금 쓸 수 있는 구슬입니다.`, cls: 'ready' });
      }
      case 'discardArmed':
        return void push(e, { pic: orb(e.card, 'big'), title: def.name, tag: '안 씀', text: `${W} 쓰지 않고 넘겼습니다.`, cls: 'dim' });
      case 'load':
        return void push(e, {
          pic: orb(e.card, 'big'), title: def.name, tag: '원판에 놓음',
          text: `${W} 원판에 놓았습니다. <b>${d.delay}턴 뒤</b> ${who(d.to, '이/가')} 쓰게 됩니다.`,
          more: d.replaced ? `<div class="rec-out">${orb(d.replaced)}<span>빠진 구슬: ${CARD_DEFS[d.replaced].name}</span></div>` : '',
        });
      case 'draw': {
        const t = mine.length && TYPE_OF[mine[0].text];
        return void (t
          ? push(e, { pic: orb(t, 'big'), title: CARD_DEFS[t].name, tag: '뽑음', text: `${W} 주머니에서 뽑았습니다.${vw === 'all' ? '' : ' 상대는 무엇인지 모릅니다.'}` })
          : push(e, { pic: seal('draw'), title: '구슬 1개 뽑음', text: `${W} 뽑은 구슬이 무엇인지는 비밀입니다.`, cls: 'slim' }));
      }
      case 'toss': {
        const t = mine.length && TYPE_OF[mine[0].text];
        return void (t
          ? push(e, { pic: orb(t, 'big'), title: CARD_DEFS[t].name, tag: '버림', text: `${W} 주머니로 되돌렸습니다.${vw === 'all' ? '' : ' 상대는 무엇인지 모릅니다.'}` })
          : push(e, { pic: seal('draw'), title: '구슬 1개 버림', text: `${W} 보유 구슬 하나를 주머니로 되돌렸습니다.`, cls: 'slim' }));
      }
      case 'move':
        return void push(e, { pic: seal('move'), title: `${unit(d.unit)} 이동 ${d.from ? path(d.from, d.dest) : ''}`, cls: 'slim' });
      case 'scan':
        return void push(e, { pic: orb(e.card, 'big'), title: def.name, tag: '사용', text: `${W} ${looked(e.card, d, F)}`, more: open || result('hid', '결과는 상대만 압니다') });
      case 'swap':
        return void push(e, { pic: orb(e.card, 'big'), title: def.name, tag: '사용', text: `${W} 말 ${unit(d.a, '과/와')} ${unit(d.b, '을/를')} 골랐습니다. 두 말의 정체가 바뀌었을 수 있습니다.`, more: open || result('hid', '진짜로 바꿨는지는 비밀입니다') });
      case 'card': {
        const text = {
          shockwave: () => d.caught ? `${W} ${F} 말 ${unit(d.unit, '을/를')} 밀었지만 꿈쩍도 하지 않았습니다.` : `${W} ${F} 말 ${unit(d.unit, '을/를')} 날려 보냈습니다. ${d.from ? path(d.from, d.dest) : ''}`,
          smoke: () => `${W} 자기 말 하나를 숨겼습니다. <b>${d.until}턴</b>이 끝날 때까지 스캔해도 분신으로 보여 본체인지 알 수 없습니다.`,
          tracker: () => `${W} ${F} 말 하나에 몰래 표식을 붙였습니다. <b>${d.until}턴</b>이 끝날 때까지 그 말이 치환되면 진짜로 바꿨는지 압니다.`,
          disguise: () => `${W} 자기 분신 하나를 본체처럼 꾸몄습니다. <b>${d.until}턴</b>이 끝날 때까지 스캔하면 본체로 보입니다.`,
          shield: () => `${W} ${unit(d.unit, '을/를')} 보호막으로 감쌌습니다. <b>${d.until}턴</b>이 끝날 때까지 처형할 수 없습니다.`,
          march: () => `${W} 말 ${d.moves.length}개를 한 칸씩 옮겼습니다.<span class="rec-march">${d.moves.map((m) => `<span>${unit(m.unit)} ${path(coordLabel(...m.from), coordLabel(...m.to))}</span>`).join('')}</span>`,
          barrier: () => `${W} ${cell(coordLabel(d.r, d.c))}${d.r2 !== undefined ? `, ${cell(coordLabel(d.r2, d.c2))}` : ''} 칸을 막았습니다. <b>${d.until}턴</b>이 끝날 때까지 아무도 들어갈 수 없습니다.`,
        }[e.card];
        if (!def || !text) return void push(e, { pic: seal('scroll'), title: fmt(e.text), cls: 'slim' });
        const hid = ['smoke', 'tracker', 'disguise'].includes(e.card) ? result('hid', '어느 말인지는 비밀입니다') : '';
        const seen = d.caught ? result('trap', `${d.unit}${josa(d.unit, '은/는')} 함정입니다`, '모두에게 드러남') : '';
        return void push(e, { pic: orb(e.card, 'big'), title: def.name, tag: '사용', text: text(), more: seen || open || hid });
      }
      case 'execute':
        if (d.role === 'trap')
          return void push(e, {
            pic: seal('trap', 'blood'), title: '함정에 걸림',
            text: `${W} 쓰러뜨린 ${unit(d.target, '은/는')} <b class="gold">함정</b>이었습니다! 차례가 바로 끝납니다.`,
            more: `${result('trap', `본체 ${d.lost}${josa(d.lost, '이/가')} 함께 사라짐`)}<div class="rec-left"><span>${who(e.player, '의')} 남은 본체 <b>${d.mineLeft}</b></span><span>${who(e.player, '의')} 처형 기회 <b>${d.chances}</b></span></div>`,
            cls: 'miss sprung',
          });
        return void push(e, {
          pic: seal('execute', d.hit ? 'blood' : 'ash'), title: d.hit ? '처형 성공' : '처형 실패',
          text: d.hit ? `${W} ${unit(d.target, '을/를')} 쓰러뜨렸습니다. <b class="gold">본체</b>였습니다!` : `${W} 쓰러뜨린 ${unit(d.target, '은/는')} <b>분신</b>이었습니다. 차례가 바로 끝납니다.`,
          more: `<div class="rec-left"><span>${who(1 - e.player, '의')} 남은 본체 <b>${d.left}</b></span><span>${who(e.player, '의')} 처형 기회 <b>${d.chances}</b></span></div>`,
          cls: d.hit ? 'hit' : 'miss',
        });
      case 'gameOver':
        return void push(e, {
          pic: seal('crown', 'gold'), title: `${nm(e.player) === '나' ? '나의' : nm(e.player)} 승리`,
          text: d.reason === 'surrender' ? `${who(1 - e.player, '이/가')} 항복했습니다.` : d.reason === 'chances' ? `${who(1 - e.player, '이/가')} 남은 처형 기회로는 더 이길 수 없습니다.` : d.reason === 'trap' ? `${who(1 - e.player, '이/가')} 함정에 걸려 본체를 모두 잃었습니다.` : `${who(1 - e.player, '의')} 본체를 모두 쓰러뜨렸습니다.`,
          cls: 'win',
        });
    }
    // deal, order, placed, endTurn: 다른 카드가 이미 말해 주므로 적지 않는다
  });
  return out.join('');
}

