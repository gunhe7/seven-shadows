// 라인 아이콘 (24x24, currentColor). 이모지는 사용하지 않는다.
const L = 'fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"';
const icon = (body, cls = '') =>
  `<svg class="ic ${cls}" viewBox="0 0 24 24" xmlns="http://www.w3.org/2000/svg" aria-hidden="true">${body}</svg>`;

export const ICONS = {
  ring: () => icon(`<circle cx="12" cy="12" r="7.5" ${L}/>`),
  openBook: () =>
    icon(`<path d="M3 6.5c3-1.3 6-1.3 9 .7 3-2 6-2 9-.7v12c-3-1.3-6-1.3-9 .7-3-2-6-2-9-.7z" ${L}/><path d="M12 7.2v12.2M5.5 9.5c1.5-.4 3-.3 4.5.4M5.5 12.5c1.5-.4 3-.3 4.5.4M14 9.9c1.5-.7 3-.8 4.5-.4M14 12.9c1.5-.7 3-.8 4.5-.4" ${L}/>`),
  scroll: () =>
    icon(`<path d="M6.5 4h11a2 2 0 0 1 2 2v1.5h-3M6.5 4a2 2 0 0 0-2 2v12a2 2 0 0 0 2 2h9a2 2 0 0 0 2-2V6a2 2 0 0 1 2-2" ${L}/><path d="M8 9h6.5M8 12.5h6.5M8 16h4" ${L}/>`),
  zoomIn: () => icon(`<circle cx="10.5" cy="10.5" r="6.5" ${L}/><path d="M15.5 15.5L20.5 20.5M10.5 7.5v6M7.5 10.5h6" ${L}/>`),
  zoomOut: () => icon(`<circle cx="10.5" cy="10.5" r="6.5" ${L}/><path d="M15.5 15.5L20.5 20.5M7.5 10.5h6" ${L}/>`),
  download: () => icon(`<path d="M12 3.5v11M7.5 10l4.5 4.5 4.5-4.5" ${L}/><path d="M4.5 15.5v2.5a2 2 0 0 0 2 2h11a2 2 0 0 0 2-2v-2.5" ${L}/>`),
  gear: () =>
    icon(`<path d="M12 2.8l1.6 2.3 2.7-.7.6 2.7 2.6 1-1 2.6 1.8 2.1-2.3 1.6.2 2.8-2.8.2-1.1 2.6-2.5-1.3-2.5 1.3-1.1-2.6-2.8-.2.2-2.8L4 13.8l1.8-2.1-1-2.6 2.6-1 .6-2.7 2.7.7z" fill="currentColor"/><circle cx="12" cy="12" r="3.2" fill="#0d0a18"/>`),
  move: () => icon(`<path d="M12 3v18M3 12h18" ${L}/><path d="M9 6l3-3 3 3M9 18l3 3 3-3M6 9l-3 3 3 3M18 9l3 3-3 3" ${L}/>`),
  draw: () => icon(`<rect x="4" y="3.5" width="11" height="15" rx="2" ${L}/><path d="M19 13v7M15.5 16.5h7" ${L}/>`),
  execute: () => icon(`<path d="M14.5 4.5l5 0 0 5-8.5 8.5-5-5z" ${L}/><path d="M5 14l5 5M4 20l3-3" ${L}/>`),
  end: () => icon(`<circle cx="12" cy="12" r="8.5" ${L}/><path d="M10.5 8.5l3.5 3.5-3.5 3.5" ${L}/>`),
  memo: () => icon(`<path d="M7 3.5h10v17l-5-3.5-5 3.5z" ${L}/>`),
  rules: () => icon(`<circle cx="12" cy="12" r="8.5" ${L}/><path d="M9.8 9.5a2.3 2.3 0 1 1 3.2 2.1c-.7.3-1 .8-1 1.5v.4" ${L}/><circle cx="12" cy="16.6" r=".9" fill="currentColor"/>`),
  soundOn: () => icon(`<path d="M4 9.5h3.5L12 5.5v13l-4.5-4H4z" ${L}/><path d="M15.5 9a4 4 0 0 1 0 6M18 6.5a7.5 7.5 0 0 1 0 11" ${L}/>`),
  soundOff: () => icon(`<path d="M4 9.5h3.5L12 5.5v13l-4.5-4H4z" ${L}/><path d="M16 9.5l5 5M21 9.5l-5 5" ${L}/>`),
  more: () => icon(`<circle cx="6" cy="12" r="1.3" fill="currentColor"/><circle cx="12" cy="12" r="1.3" fill="currentColor"/><circle cx="18" cy="12" r="1.3" fill="currentColor"/>`),
  hand: () => icon(`<rect x="7" y="4" width="10" height="14" rx="2" ${L}/><path d="M4.5 7.5v10a2.5 2.5 0 0 0 2.5 2.5h8" ${L}/>`),
  deck: () => icon(`<rect x="5" y="7" width="14" height="13" rx="2" ${L}/><path d="M7 4h10" ${L}/>`),
  crown: () => icon(`<path d="M4 17l-1-9 5 4 4-6 4 6 5-4-1 9z" fill="currentColor" stroke="currentColor" stroke-width="1.2" stroke-linejoin="round"/>`),
  eye: () => icon(`<path d="M2.5 12S6 5.5 12 5.5 21.5 12 21.5 12 18 18.5 12 18.5 2.5 12 2.5 12z" ${L}/><circle cx="12" cy="12" r="2.8" ${L}/>`),
  arrow: () => icon(`<path d="M4 12h15M14 7l5 5-5 5" ${L}/>`),
  swapArrows: () => icon(`<path d="M4 8h14M15 5l3 3-3 3M20 16H6M9 13l-3 3 3 3" ${L}/>`),
  ai: () => icon(`<rect x="4" y="6" width="16" height="12" rx="3" ${L}/><path d="M9 11v2M15 11v2M12 3v3" ${L}/>`),
  people: () => icon(`<circle cx="8.5" cy="9" r="3" ${L}/><circle cx="16.5" cy="10" r="2.5" ${L}/><path d="M3 19c.6-3 2.8-4.5 5.5-4.5s4.9 1.5 5.5 4.5M14.5 15c2.7-.4 4.9.8 5.5 3.5" ${L}/>`),
  chevron: () => icon(`<path d="M9.5 6l6 6-6 6" ${L}/>`),
  wheel: () => icon(`<circle cx="12" cy="12" r="8.5" ${L}/><circle cx="12" cy="12" r="2" ${L}/><circle cx="12" cy="6.8" r="1.6" fill="currentColor"/><circle cx="16.5" cy="9.4" r="1.6" fill="currentColor"/><circle cx="16.5" cy="14.6" r="1.6" ${L}/><circle cx="12" cy="17.2" r="1.6" ${L}/><circle cx="7.5" cy="14.6" r="1.6" fill="currentColor"/><circle cx="7.5" cy="9.4" r="1.6" ${L}/>`),
  back: () => icon(`<path d="M14.5 6l-6 6 6 6" ${L}/>`),
  play: () => icon(`<path d="M8 5.5v13l10-6.5z" fill="currentColor" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round"/>`),
  book: () => icon(`<path d="M4 5.5c2.5-1 5.5-1 8 .8 2.5-1.8 5.5-1.8 8-.8v13c-2.5-1-5.5-1-8 .8-2.5-1.8-5.5-1.8-8-.8z" ${L}/><path d="M12 6.3v13" ${L}/>`),
  target: () => icon(`<circle cx="12" cy="12" r="8" ${L}/><circle cx="12" cy="12" r="3.5" ${L}/><path d="M12 2v4M12 18v4M2 12h4M18 12h4" ${L}/>`),

  // 보드 표식
  stronghold: () => icon(`<path d="M12 3.5l8.5 8.5-8.5 8.5L3.5 12z" ${L}/><path d="M12 8.5l3.5 3.5-3.5 3.5L8.5 12z" fill="currentColor"/>`),
  blockade: () => icon(`<circle cx="12" cy="12" r="8" ${L}/><path d="M6.5 17.5l11-11" ${L}/>`),
  smoke: () => icon(`<path d="M7.5 18a4 4 0 0 1-.4-8 5.5 5.5 0 0 1 10.6 1.4A3.3 3.3 0 0 1 17 18z" ${L}/>`),
  tracker: () => icon(`<circle cx="12" cy="12" r="7" ${L}/><circle cx="12" cy="12" r="2" fill="currentColor"/><path d="M12 2.5v3.5M12 18v3.5M2.5 12H6M18 12h3.5" ${L}/>`),
};

/** 구슬 아이콘 + 아이콘 타일 색 */
export const CARD_ICON = {
  // 정보 구슬
  scan: icon(`<path d="M4 8V5.5A1.5 1.5 0 0 1 5.5 4H8M16 4h2.5A1.5 1.5 0 0 1 20 5.5V8M20 16v2.5a1.5 1.5 0 0 1-1.5 1.5H16M8 20H5.5A1.5 1.5 0 0 1 4 18.5V16" ${L}/><circle cx="12" cy="12" r="2.5" ${L}/>`),
  lineScan: icon(`<path d="M3 12h18" ${L}/><path d="M6 8v8M10 8v8M14 8v8M18 8v8" ${L} opacity=".45"/>`),
  zoneScan: icon(`<path d="M12 3.5l7.4 4.25v8.5L12 20.5l-7.4-4.25v-8.5z" ${L}/><circle cx="12" cy="12" r="2.4" fill="currentColor"/>`),
  sonar: icon(`<circle cx="5" cy="12" r="1.8" fill="currentColor"/><path d="M9 8.5a5 5 0 0 1 0 7M12.5 6a8.5 8.5 0 0 1 0 12M16 3.5a12 12 0 0 1 0 17" ${L}/>`),
  compare: icon(`<circle cx="6.5" cy="12" r="3.5" ${L}/><circle cx="17.5" cy="12" r="3.5" ${L}/><path d="M10.6 10.6h2.8M10.6 13.4h2.8" ${L}/>`),
  chain: icon(`<circle cx="12" cy="12" r="2.6" fill="currentColor"/><circle cx="5.5" cy="6.5" r="2" ${L}/><circle cx="18.5" cy="6.5" r="2" ${L}/><circle cx="12" cy="20" r="2" ${L}/><path d="M7 8l3 2.5M17 8l-3 2.5M12 14.6V18" ${L}/>`),
  pinpoint: ICONS.eye(),
  // 전술 구슬
  swap: ICONS.swapArrows(),
  remoteSwap: icon(`<circle cx="6" cy="17" r="2.5" ${L}/><circle cx="18" cy="7" r="2.5" ${L}/><path d="M8 15.5c2-5 4.5-7.5 7.8-8.2M16 8.5c-2 5-4.5 7.5-7.8 8.2" ${L} stroke-dasharray="2 2.2"/>`),
  shockwave: icon(`<circle cx="12" cy="12" r="2" fill="currentColor"/><path d="M8 8a5.7 5.7 0 0 0 0 8M16 8a5.7 5.7 0 0 1 0 8M5 5a10 10 0 0 0 0 14M19 5a10 10 0 0 1 0 14" ${L}/>`),
  smoke: ICONS.smoke(),
  tracker: ICONS.tracker(),
  barrier: icon(`<rect x="5" y="5" width="14" height="14" rx="2.5" ${L}/><path d="M5 10h14M5 15h14M10 5v5M14 10v5M10 15v4" ${L} opacity=".6"/>`),
};

export const CARD_TINT = {
  scan: '#0a84ff',
  lineScan: '#30a2bf',
  zoneScan: '#2fa84f',
  sonar: '#e0a100',
  compare: '#3f51b5',
  chain: '#00897b',
  pinpoint: '#c8102e',
  swap: '#5e5ce6',
  remoteSwap: '#8e5cd6',
  shockwave: '#e8870e',
  smoke: '#8e8e93',
  tracker: '#d63b6e',
  barrier: '#48484a',
};

// 구슬 그림: public/assets/orbs.webp (2000 x 667, 6 + 4개) 의 각 구슬 중심 좌표 (px)
// 한 칸을 292px 정사각형으로 잘라 background-position 백분율로 쓴다.
// 시트에 없는 정보 구슬(구역 탐지, 음파 탐지, 대조, 연쇄 탐지, 정밀 판별)은 CSS 구슬 + SVG 아이콘.
// 절대 주소로 만든다: CSS 변수 안의 상대 주소는 그 변수를 쓰는 스타일시트(assets/) 기준으로 풀려 경로가 틀어진다.
const ORB_URL = new URL(`${import.meta.env.BASE_URL}assets/orbs.webp`, document.baseURI).href;
/** 홈 / 게임 배경 그림 (사용자 제공 그림에서 잘라 낸 달, 성, 두건 인물) */
export const ART_URL = new URL(`${import.meta.env.BASE_URL}assets/home-art.webp`, document.baseURI).href;
export const SHADOW_URLS = { blue: new URL(`${import.meta.env.BASE_URL}assets/shadow-blue.webp`, document.baseURI).href, red: new URL(`${import.meta.env.BASE_URL}assets/shadow-red.webp`, document.baseURI).href };
export const GAME_BG_URL = new URL(`${import.meta.env.BASE_URL}assets/hall-bg.webp`, document.baseURI).href;
export const CELL_URLS = [0, 1, 2, 3].map((i) => new URL(`${import.meta.env.BASE_URL}assets/cell-${i}.webp`, document.baseURI).href);
const ORB_SHEET = { w: 2000, h: 667, box: 292 };
const ORB_CENTER = {
  scan: [204, 179],
  swap: [524, 179],
  lineScan: [845, 179],
  remoteSwap: [1157, 179],
  shockwave: [204, 490],
  smoke: [525, 490],
  tracker: [844, 490],
  barrier: [1162, 490],
};const pct = (v) => `${(Math.round(v * 1000) / 1000).toFixed(3)}%`;
const ORB_BG_SIZE = `${pct((ORB_SHEET.w / ORB_SHEET.box) * 100)} ${pct((ORB_SHEET.h / ORB_SHEET.box) * 100)}`;
// 그림 시트에 없는 구슬은 같은 광택 느낌의 CSS 구슬 + SVG 아이콘으로 그린다
const CSS_ORB = (tint) =>
  [
    'radial-gradient(ellipse 34% 22% at 37% 25%, rgba(255,255,255,0.95), rgba(255,255,255,0) 100%)',
    'radial-gradient(ellipse 16% 9% at 70% 80%, rgba(255,255,255,0.45), rgba(255,255,255,0) 100%)',
    `radial-gradient(circle closest-side at 50% 50%, color-mix(in srgb, ${tint} 70%, #fff) 0%, ${tint} 48%, color-mix(in srgb, ${tint} 55%, #000) 86%, #1b0a12 93%, #1b0a12 96%, rgba(0,0,0,0) 98%)`,
  ].join(', ');
/** 구슬 그림 스타일 문자열: --tint, --orb-bg(배경), --ic(SVG 아이콘 표시 여부) */
export function orbStyle(type) {
  const tint = CARD_TINT[type] || '#666';
  const center = ORB_CENTER[type];
  if (!center) return `--tint:${tint};--orb-bg:${CSS_ORB(tint)};--ic:block`;
  const [cx, cy] = center;
  const { w, h, box } = ORB_SHEET;
  const ox = ((cx - box / 2) / (w - box)) * 100;
  const oy = ((cy - box / 2) / (h - box)) * 100;
  return `--tint:${tint};--orb-bg:url('${ORB_URL}') ${pct(ox)} ${pct(oy)} / ${ORB_BG_SIZE} no-repeat;--ic:none`;
}

/** 로그 항목 아이콘 */
export function logIcon(entry) {
  if (entry.card && CARD_ICON[entry.card]) return CARD_ICON[entry.card];
  switch (entry.type) {
    case 'move':
      return ICONS.move();
    case 'execute':
      return ICONS.execute();
    case 'draw':
      return ICONS.draw();
    case 'deal':
      return ICONS.hand();
    case 'endTurn':
      return ICONS.end();
    case 'load':
    case 'arm':
    case 'discardArmed':
      return ICONS.wheel();
    case 'gameOver':
      return ICONS.crown();
    default:
      return ICONS.end();
  }
}
