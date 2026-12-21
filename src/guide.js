// 게임 방법: 그림 한 장 + 짧은 문장 몇 줄로 된 단계별 안내 (넘겨 보기)
import { CONFIG } from './config.js';
import { ICONS } from './icons.js';

const BLUE = '#4a93ff';
const RED = '#ff4d5e';
const GOLD = '#f3cd72';
const UNITS = CONFIG.START_UNITS.length / 2;

// -- 그림 도구 (모두 SVG) ------------------------
const hexPts = (cx, cy, r) =>
  Array.from({ length: 6 }, (_, k) => {
    const a = (Math.PI / 180) * (60 * k - 90);
    return `${(cx + r * Math.cos(a)).toFixed(1)},${(cy + r * Math.sin(a)).toFixed(1)}`;
  }).join(' ');
const hex = (cx, cy, r, fill = '#171030', stroke = '#6d5530', sw = 1.4, extra = '') =>
  `<polygon points="${hexPts(cx, cy, r)}" fill="${fill}" stroke="${stroke}" stroke-width="${sw}" ${extra}/>`;
/** 두건 쓴 그림자 말 */
const fig = (cx, cy, col, s = 1) =>
  `<g transform="translate(${cx} ${cy}) scale(${s})">
    <path d="M-10 11 Q-12 -5 0 -13 Q12 -5 10 11 Z" fill="${col}" stroke="#0b0716" stroke-width="1.2"/>
    <path d="M-6 6 Q-6 -4 0 -7 Q6 -4 6 6 Z" fill="#0b0716"/>
    <circle cx="-2.3" cy="0" r="1.3" fill="#fff6dc"/><circle cx="2.3" cy="0" r="1.3" fill="#fff6dc"/>
  </g>`;
const crown = (cx, cy, s = 1) =>
  `<path transform="translate(${cx} ${cy}) scale(${s})" d="M-8 4 L-9 -4 L-4 0 L0 -6 L4 0 L9 -4 L8 4 Z" fill="${GOLD}" stroke="#5a3a10" stroke-width="1"/>`;
const unit = (cx, cy, col, { r = 17, glow = '', ring = '' } = {}) =>
  hex(cx, cy, r, '#140d28', ring || '#8a6a35', ring ? 2.4 : 1.4, glow ? `style="filter:drop-shadow(0 0 6px ${glow})"` : '') + fig(cx, cy + 1, col, r / 17);
const text = (x, y, s, { size = 12, col = '#f4ead2', w = 800, anchor = 'middle' } = {}) =>
  `<text x="${x}" y="${y}" font-size="${size}" font-weight="${w}" fill="${col}" text-anchor="${anchor}" font-family="inherit">${s}</text>`;
const pill = (x, y, s, bg, fg = '#1c1206', w = 54) =>
  `<rect x="${x - w / 2}" y="${y - 10}" width="${w}" height="20" rx="10" fill="${bg}" stroke="#2a1a06"/>` + text(x, y + 4, s, { size: 11, col: fg });
const arrow = (x1, y1, x2, y2, col = GOLD) => {
  const a = Math.atan2(y2 - y1, x2 - x1);
  const h = (d) => `${(x2 - 8 * Math.cos(a + d)).toFixed(1)},${(y2 - 8 * Math.sin(a + d)).toFixed(1)}`;
  return `<line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}" stroke="${col}" stroke-width="2.4" stroke-linecap="round"/><polygon points="${x2},${y2} ${h(0.5)} ${h(-0.5)}" fill="${col}"/>`;
};
const svg = (body) => `<svg viewBox="0 0 320 180" xmlns="http://www.w3.org/2000/svg" role="img">${body}</svg>`;

// -- 단계별 그림 ---------------------------------
const ART = {
  goal: () => {
    let b = '';
    const xs = [40, 88, 136, 184, 232, 280];
    xs.forEach((x, i) => (b += unit(x, 62, RED, { glow: i === 1 || i === 4 ? '#ffb73a' : '', ring: i === 1 || i === 4 ? GOLD : '' })));
    b += crown(88, 36) + crown(232, 36);
    xs.forEach((x, i) => i !== 1 && i !== 4 && (b += text(x, 98, '분신', { size: 10, col: '#9c90b8', w: 700 })));
    b += text(88, 98, '본체', { size: 11, col: GOLD }) + text(232, 98, '본체', { size: 11, col: GOLD });
    b += `<rect x="30" y="120" width="260" height="44" rx="10" fill="rgba(243,205,114,.1)" stroke="${GOLD}" stroke-opacity=".5"/>`;
    b += text(160, 140, `상대 말 ${UNITS}개 중 진짜는 ${CONFIG.REALS}개`, { size: 13 });
    b += text(160, 157, '누가 진짜인지는 보이지 않는다', { size: 11, col: '#bfb3da', w: 600 });
    return svg(b);
  },
  setup: () => {
    let b = '';
    for (let r = 0; r < 6; r++)
      for (let c = 0; c < 7; c++) {
        const x = 52 + c * 30 + (r % 2) * 15;
        const y = 22 + r * 26;
        const mine = r >= 3;
        b += hex(x, y, 15, mine ? 'rgba(74,147,255,.16)' : '#140d28', mine ? '#4a6fae' : '#4a3a5e', 1);
      }
    const mine = [[3, 1], [3, 4], [4, 2], [4, 5], [5, 0], [5, 3]];
    mine.forEach(([r, c], i) => {
      const x = 52 + c * 30 + (r % 2) * 15;
      const y = 22 + r * 26;
      b += fig(x, y + 1, BLUE, 0.85);
      if (i === 1 || i === 4) b += crown(x, y - 14, 0.8);
    });
    b += `<line x1="40" y1="87" x2="282" y2="87" stroke="${GOLD}" stroke-dasharray="4 4" stroke-opacity=".6"/>`;
    b += text(300, 132, '내 진영', { size: 11, col: '#9cc4ff', anchor: 'end' });
    b += text(300, 46, '상대', { size: 11, col: '#ff9aa4', anchor: 'end' });
    return svg(b);
  },
  wheel: () => {
    let b = '';
    const cx = 110;
    const cy = 92;
    b += `<circle cx="${cx}" cy="${cy}" r="70" fill="#120c24" stroke="${GOLD}" stroke-width="3"/>`;
    const cols = ['#9b6bff', '#ff8a3d', '#4a93ff', '#2fc4a4', '#ff4d5e', '#9b6bff', '#4a93ff'];
    for (let k = 0; k < 7; k++) {
      const a = (Math.PI * 2 * k) / 7 - Math.PI / 2;
      const x = cx + 48 * Math.cos(a);
      const y = cy + 48 * Math.sin(a);
      b += `<circle cx="${x.toFixed(1)}" cy="${y.toFixed(1)}" r="15" fill="${cols[k]}" stroke="${k === 0 ? '#fff1c4' : '#2a1a06'}" stroke-width="${k === 0 ? 3 : 1.5}" ${k === 0 ? 'style="filter:drop-shadow(0 0 8px #ffd36a)"' : ''}/>`;
      if (k) b += text(x, y + 4, String(k), { size: 11, col: '#fff' });
    }
    b += pill(cx, 12, '발동', GOLD);
    b += `<path d="M ${cx + 78} ${cy - 30} A 84 84 0 0 1 ${cx + 78} ${cy + 30}" fill="none" stroke="${GOLD}" stroke-width="2.4"/>` + arrow(cx + 80, cy + 22, cx + 74, cy + 34);
    b += text(255, 70, '매 턴 1칸 회전', { size: 12 });
    b += text(255, 92, '12시에 온 구슬을', { size: 11, col: '#bfb3da', w: 600 });
    b += text(255, 108, '그 턴의 사람이 사용', { size: 11, col: '#bfb3da', w: 600 });
    b += text(255, 136, '숫자 = 도착까지 남은 턴', { size: 10.5, col: '#9c90b8', w: 600 });
    return svg(b);
  },
  turn: () => {
    let b = '';
    b += text(160, 22, `매 턴 행동력(AP) ${CONFIG.AP_PER_TURN}`, { size: 14, col: GOLD });
    const tiles = [
      [60, '말 1칸 이동', 1, BLUE],
      [160, '구슬 뽑기', CONFIG.DRAW_AP, '#9b6bff'],
      [260, '원판에 놓기', CONFIG.LOAD_AP, '#2fc4a4'],
    ];
    tiles.forEach(([x, label, ap, col], i) => {
      b += `<rect x="${x - 46}" y="36" width="92" height="118" rx="12" fill="#150e2c" stroke="${col}" stroke-opacity=".8"/>`;
      if (i === 0) b += hex(x - 14, 78, 14, '#140d28', '#6d5530') + fig(x - 14, 79, BLUE, 0.7) + hex(x + 14, 78, 14, 'rgba(74,147,255,.18)', '#4a6fae') + arrow(x - 4, 78, x + 9, 78);
      if (i === 1) b += `<rect x="${x - 18}" y="62" width="36" height="30" rx="6" fill="#2a1d4f" stroke="#9b6bff"/><circle cx="${x}" cy="62" r="11" fill="#9b6bff" stroke="#fff" stroke-width="1.5"/>`;
      if (i === 2) b += `<circle cx="${x}" cy="78" r="22" fill="none" stroke="${GOLD}" stroke-width="2.5"/><circle cx="${x}" cy="60" r="7" fill="#2fc4a4"/><circle cx="${x - 22}" cy="99" r="9" fill="#2fc4a4" stroke="#fff"/>` + arrow(x - 18, 96, x - 6, 66, '#fff');
      b += text(x, 122, label, { size: 12 });
      for (let k = 0; k < ap; k++) b += `<polygon points="${hexPts(x - (ap - 1) * 8 + k * 16, 141, 6)}" fill="${GOLD}" stroke="#5a3a10"/>`;
    });
    return svg(b);
  },
  scan: () => {
    let b = '';
    for (let c = 0; c < 8; c++) {
      const x = 34 + c * 36;
      const on = true;
      b += hex(x, 60, 17, on ? 'rgba(74,147,255,.18)' : '#140d28', on ? '#6fa8ff' : '#4a3a5e', 1.4, 'stroke-dasharray="3 2"');
    }
    [70, 142, 214, 250].forEach((x, i) => (b += fig(x, 61, RED, 0.9)));
    b += `<rect x="16" y="38" width="290" height="44" rx="8" fill="none" stroke="#6fa8ff" stroke-width="2"/>`;
    b += `<rect x="92" y="96" width="136" height="30" rx="15" fill="#0f2650" stroke="#6fa8ff"/>` + text(160, 116, '이 줄에 본체 있음', { size: 13 });
    b += text(160, 146, '결과는 쓴 사람만 본다', { size: 11, col: '#bfb3da', w: 600 });
    [
      [104, 'X', '#9c90b8'],
      [160, '?', '#ffd36a'],
      [216, '!', '#ff6b7a'],
    ].forEach(([x, m, col]) => (b += `<circle cx="${x}" cy="166" r="9" fill="#120c24" stroke="${col}"/>` + text(x, 170, m, { size: 11, col })));
    return svg(b);
  },
  execute: () => {
    let b = '';
    b += unit(70, 70, BLUE) + unit(104, 70, RED, { ring: '#ff6b7a', glow: '#ff4d5e' });
    b += `<circle cx="104" cy="70" r="24" fill="none" stroke="#ff6b7a" stroke-width="2" stroke-dasharray="5 4"/>`;
    b += text(87, 112, '맞닿은 상대 말', { size: 11, col: '#ffb0b8' });
    b += arrow(140, 70, 178, 46) + arrow(140, 70, 178, 108);
    b += unit(210, 40, RED, { ring: GOLD, glow: '#ffb73a' }) + crown(210, 16, 0.8) + text(234, 44, '본체 처형!', { size: 12, col: GOLD, anchor: 'start' });
    b += unit(210, 112, RED) + `<line x1="198" y1="100" x2="222" y2="124" stroke="#ff6b7a" stroke-width="3"/><line x1="222" y1="100" x2="198" y2="124" stroke="#ff6b7a" stroke-width="3"/>`;
    b += text(234, 108, '분신이면', { size: 11, col: '#bfb3da', w: 700, anchor: 'start' }) + text(234, 123, '말만 사라지고', { size: 10.5, col: '#bfb3da', w: 600, anchor: 'start' }) + text(234, 137, '턴 끝', { size: 10.5, col: '#bfb3da', w: 600, anchor: 'start' });
    b += text(160, 166, `처형 기회는 게임 전체 ${CONFIG.EXECUTE_CHANCES}번`, { size: 12, col: GOLD });
    return svg(b);
  },
  trick: () => {
    let b = '';
    b += unit(70, 66, BLUE, { ring: GOLD }) + crown(70, 42, 0.8) + unit(106, 66, BLUE);
    b += `<path d="M70 92 Q88 108 106 92" fill="none" stroke="${GOLD}" stroke-width="2.2"/>` + arrow(100, 97, 106, 92);
    b += `<path d="M106 40 Q88 24 70 40" fill="none" stroke="${GOLD}" stroke-width="2.2" opacity=".55"/>`;
    b += text(88, 128, '치환', { size: 12.5, col: GOLD }) + text(88, 145, '본체를 옆 말과 바꾸거나', { size: 10.5, w: 600 }) + text(88, 160, '바꾸는 척만 한다', { size: 10.5, w: 600 });
    b += `<line x1="160" y1="30" x2="160" y2="160" stroke="${GOLD}" stroke-opacity=".25"/>`;
    b += `<circle cx="240" cy="66" r="30" fill="rgba(150,140,180,.25)"/><circle cx="226" cy="58" r="18" fill="rgba(170,160,200,.3)"/><circle cx="254" cy="74" r="20" fill="rgba(170,160,200,.25)"/>`;
    b += fig(240, 68, BLUE, 1);
    b += text(240, 128, '연막', { size: 12.5, col: GOLD }) + text(240, 145, '상대 정보 구슬에', { size: 10.5, w: 600 }) + text(240, 160, '분신처럼 보이게', { size: 10.5, w: 600 });
    return svg(b);
  },
};

const PAGES = [
  {
    key: 'goal',
    title: '목표',
    lines: [`양쪽 모두 말 <b>${UNITS}개</b>, 그중 <b>${CONFIG.REALS}개</b>만 진짜 <b>본체</b>입니다.`, '상대의 본체가 어느 말인지는 보이지 않습니다.', `상대 본체 <b>${CONFIG.REALS}기</b>를 먼저 모두 <b>처형</b>하면 승리!`],
  },
  {
    key: 'setup',
    title: '준비',
    lines: ['내 쪽 <b>4줄</b> 안에 말을 원하는 곳에 놓습니다(무작위 배치도 가능).', `그중 <b>${CONFIG.REALS}개</b>를 몰래 본체로 고릅니다(왕관).`, '동전으로 선공과 후공을 정하고, 각자 구슬을 원판에 놓습니다.'],
  },
  {
    key: 'wheel',
    title: '공용 원판',
    lines: ['원판 하나를 <b>둘이 같이</b> 씁니다. 매 턴 1칸씩 돕니다.', '<b>12시</b>에 온 구슬의 능력은 <b>그 턴의 사람</b>이 씁니다(누가 놓았는지 상관없음).', `구슬은 사라지지 않고 계속 돌아 ${CONFIG.WHEEL_SLOTS}턴마다 다시 옵니다. 칸 색은 그때 쓰게 될 사람입니다.`],
  },
  {
    key: 'turn',
    title: '내 턴',
    lines: [`매 턴 <b>AP ${CONFIG.AP_PER_TURN}</b>을 씁니다.`, '말을 맞닿은 빈칸으로 옮기거나, 구슬을 뽑거나, 보유 구슬을 원판 칸에 끌어다 놓습니다.', '원판에 놓으면 그 칸에 있던 구슬은 <b>내 덱</b>(구슬을 뽑는 더미)에 다시 섞입니다.'],
  },
  {
    key: 'scan',
    title: '추리',
    lines: ['<b>정보 구슬</b>(스캔, 라인 스캔 등)은 범위 안에 본체가 <b>있는지 없는지</b>만 알려 줍니다.', '결과는 <b>쓴 사람만</b> 봅니다. 전투 기록에도 남습니다.', '상대 말을 우클릭(휴대폰은 길게 누르기)해 <b>X ? !</b> 메모를 남기세요.'],
  },
  {
    key: 'execute',
    title: '처형',
    lines: ['내 턴에 <b>한 번</b>, AP 없이, <b>내 말과 맞닿은</b> 상대 말을 처형합니다.', '본체면 쓰러지고, 분신이면 그 말만 사라지고 턴이 끝납니다.', `기회는 게임 전체 <b>${CONFIG.EXECUTE_CHANCES}번</b>. 남은 기회가 상대 남은 본체 수보다 적어지면 패배합니다.`],
  },
  {
    key: 'trick',
    title: '속이기',
    lines: ['<b>전술 구슬</b>로 상대의 추리를 흐트립니다.', '치환은 진짜로 바꾸든 가짜로 바꾸든 상대에게는 똑같이 보입니다.', `모든 구슬은 <button class="link-btn" data-guide-codex>구슬 도감</button>에서 볼 수 있습니다.`],
  },
];

export function guideHTML() {
  const tabs = PAGES.map((p, i) => `<button class="gd-tab ${i ? '' : 'on'}" data-guide="${i}"><i>${i + 1}</i><span>${p.title}</span></button>`).join('');
  const pages = PAGES.map(
    (p, i) => `<section class="gd-page ${i ? '' : 'on'}" data-page="${i}">
      <div class="gd-art">${ART[p.key]()}</div>
      <div class="gd-text"><h4><i>${i + 1}</i>${p.title}</h4><ul>${p.lines.map((l) => `<li>${l}</li>`).join('')}</ul></div>
    </section>`,
  ).join('');
  return `<div class="guide">
    <nav class="gd-tabs">${tabs}</nav>
    <div class="gd-pages">${pages}</div>
    <div class="gd-nav">
      <button class="btn ghost" data-guide-step="-1">${ICONS.back()}<span>이전</span></button>
      <span class="gd-dots">${PAGES.map((_, i) => `<i class="${i ? '' : 'on'}"></i>`).join('')}</span>
      <button class="btn primary" data-guide-step="1"><span>다음</span></button>
    </div>
    <p class="gd-keys">단축키: E 턴 종료, M 메모, R 라인 방향, Esc 취소</p>
  </div>`;
}

/** 탭 / 이전 / 다음 넘기기. onCodex: 구슬 도감 열기 */
export function bindGuide(root, onCodex) {
  let cur = 0;
  const show = (i) => {
    cur = Math.max(0, Math.min(PAGES.length - 1, i));
    root.querySelectorAll('.gd-tab').forEach((t, k) => t.classList.toggle('on', k === cur));
    root.querySelectorAll('.gd-page').forEach((p, k) => p.classList.toggle('on', k === cur));
    root.querySelectorAll('.gd-dots i').forEach((d, k) => d.classList.toggle('on', k === cur));
    root.querySelector('[data-guide-step="-1"]').disabled = cur === 0;
    const next = root.querySelector('[data-guide-step="1"]');
    next.querySelector('span').textContent = cur === PAGES.length - 1 ? '처음으로' : '다음';
  };
  root.addEventListener('click', (e) => {
    const t = e.target.closest('[data-guide], [data-guide-step], [data-guide-codex]');
    if (!t) return;
    if (t.hasAttribute('data-guide-codex')) return onCodex && onCodex();
    if (t.hasAttribute('data-guide')) return show(+t.dataset.guide);
    const d = +t.dataset.guideStep;
    show(d > 0 && cur === PAGES.length - 1 ? 0 : cur + d);
  });
  show(0);
  return { reset: () => show(0) };
}
