// 라인 아이콘 (24x24, currentColor). 이모지는 사용하지 않는다.
import { ORB_ORDER, ORB_COLS, ORB_ROWS } from './orbart.js';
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
  tiltUp: () => icon(`<path d="M5 20.5h14l-2-9H7z" ${L}/><path d="M12 8.5v-6M9 5.2l3-3 3 3" ${L}/>`),
  tiltDown: () => icon(`<path d="M3.5 20.5h17l-3-5.5h-11z" ${L}/><path d="M12 3v8M9 8.2l3 3 3-3" ${L}/>`),
  viewHome: () => icon(`<path d="M5.2 9.2A7.5 7.5 0 1 1 4.5 13" ${L}/><path d="M4.6 4.5v5h5" ${L}/>`),
  lock: () => icon(`<rect x="5" y="10.5" width="14" height="9.5" rx="2" fill="currentColor"/><path d="M8 10.5V8a4 4 0 0 1 8 0v2.5" ${L}/>`),
  close: () => icon(`<path d="M6 6l12 12M18 6L6 18" ${L} stroke-width="2.4"/>`),
  download: () => icon(`<path d="M12 3.5v11M7.5 10l4.5 4.5 4.5-4.5" ${L}/><path d="M4.5 15.5v2.5a2 2 0 0 0 2 2h11a2 2 0 0 0 2-2v-2.5" ${L}/>`),
  gear: () =>
    icon(`<path d="M12 2.8l1.6 2.3 2.7-.7.6 2.7 2.6 1-1 2.6 1.8 2.1-2.3 1.6.2 2.8-2.8.2-1.1 2.6-2.5-1.3-2.5 1.3-1.1-2.6-2.8-.2.2-2.8L4 13.8l1.8-2.1-1-2.6 2.6-1 .6-2.7 2.7.7z" fill="currentColor"/><circle cx="12" cy="12" r="3.2" fill="#0d0a18"/>`),
  move: () => icon(`<path d="M12 3v18M3 12h18" ${L}/><path d="M9 6l3-3 3 3M9 18l3 3 3-3M6 9l-3 3 3 3M18 9l3 3-3 3" ${L}/>`),
  // 구슬 뽑기: 별이 든 유리 구슬 + 더하기
  draw: () =>
    icon(`<path d="M20.2 11.6A8.2 8.2 0 1 0 13 19.4" ${L}/><path d="M6.9 9.6A5.2 5.2 0 0 1 10 6.6" ${L} stroke-width="1.5"/><path d="M12.6 7.6c.4 2.5 1.2 3.3 3.7 3.7-2.5.4-3.3 1.2-3.7 3.7-.4-2.5-1.2-3.3-3.7-3.7 2.5-.4 3.3-1.2 3.7-3.7z" fill="currentColor"/><path d="M18.7 14.6v6.2M15.6 17.7h6.2" ${L} stroke-width="2.1"/>`),
  execute: () => icon(`<path d="M14.5 4.5l5 0 0 5-8.5 8.5-5-5z" ${L}/><path d="M5 14l5 5M4 20l3-3" ${L}/>`),
  end: () => icon(`<circle cx="12" cy="12" r="8.5" ${L}/><path d="M10.5 8.5l3.5 3.5-3.5 3.5" ${L}/>`),
  memo: () => icon(`<path d="M7 3.5h10v17l-5-3.5-5 3.5z" ${L}/>`),
  rules: () => icon(`<circle cx="12" cy="12" r="8.5" ${L}/><path d="M9.8 9.5a2.3 2.3 0 1 1 3.2 2.1c-.7.3-1 .8-1 1.5v.4" ${L}/><circle cx="12" cy="16.6" r=".9" fill="currentColor"/>`),
  soundOn: () => icon(`<path d="M4 9.5h3.5L12 5.5v13l-4.5-4H4z" ${L}/><path d="M15.5 9a4 4 0 0 1 0 6M18 6.5a7.5 7.5 0 0 1 0 11" ${L}/>`),
  soundOff: () => icon(`<path d="M4 9.5h3.5L12 5.5v13l-4.5-4H4z" ${L}/><path d="M16 9.5l5 5M21 9.5l-5 5" ${L}/>`),
  flag: () => icon(`<path d="M6 21.5V3" ${L}/><path d="M6.6 4.2c3.2-1.9 5.6 1.5 8.6.6 1.4-.4 2.4-.8 3.6-1.4l-1.9 4.9 1.9 5c-3.7 2-6.3.3-8.7-.3-1.5-.4-2.5 0-3.5.5z" fill="currentColor" stroke="currentColor" stroke-width="1.2" stroke-linejoin="round"/>`),
  trap: () => icon(`<path d="M3.4 10.9A8.8 8.8 0 0 1 20.6 10.9L18.9 8.6L16.6 13.4L14.3 8.6L12 13.4L9.7 8.6L7.4 13.4L5.1 8.6ZM3.4 14.1A8.8 8.8 0 0 0 20.6 14.1L18.9 14.6L16.9 18.2L14.3 13.2L12 18L9.7 13.2L7.1 18.2L5.1 14.6Z" fill="currentColor"/>`),
  mask: () => icon(`<path d="M4.2 6.2C9 3.9 15 3.9 19.8 6.2V12C19.8 16.8 16.6 20.2 12 21C7.4 20.2 4.2 16.8 4.2 12ZM8.8 15.6C10.7 17.3 13.3 17.3 15.2 15.6" ${L}/><path d="M6.4 10.1C7.9 8.7 10 8.9 11 11.1C9.2 12.3 7.4 12 6.4 10.1ZM17.6 10.1C16.1 8.7 14 8.9 13 11.1C14.8 12.3 16.6 12 17.6 10.1Z" fill="currentColor"/>`),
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
  trapScan: ICONS.trap(),
  disguise: ICONS.mask(),
  shield: icon(`<path d="M12 2.8L19.8 5.6V11.4C19.8 16.2 16.8 19.6 12 21.4C7.2 19.6 4.2 16.2 4.2 11.4V5.6Z" ${L}/><path d="M12 6.8L13.6 10.4L17.2 12L13.6 13.6L12 17.2L10.4 13.6L6.8 12L10.4 10.4Z" fill="currentColor"/>`),
  march: icon(`<path d="M4.4 19.6L12 13.2L19.6 19.6M4.4 14L12 7.6L19.6 14M7.4 8L12 4L16.6 8" ${L}/>`),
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
  trapScan: '#8aa31a',
  disguise: '#d0539b',
  shield: '#3a9db8',
  march: '#a8683a',
};

// 구슬 그림: public/assets/orbs-17.webp (6 x 3칸, C++ 유리구 렌더러로 구움 - tools/bake-orbs.html). 순서는 orbart.js 의 ORB_ORDER.
// 절대 주소로 만든다: CSS 변수 안의 상대 주소는 그 변수를 쓰는 스타일시트(assets/) 기준으로 풀려 경로가 틀어진다.
export const asset = (name) => new URL(`${import.meta.env.BASE_URL}assets/${name}`, document.baseURI).href;
export const ORB_URL = asset('orbs-17.webp');
/** 화면의 작은 구슬용 (한 칸 128px). 큰 그림을 바로 줄이면 무늬 가장자리가 자글거린다 */
const ORB_SMALL = asset('orbs-17-s.webp');
/** 홈 / 게임 배경 그림 (사용자 제공 그림에서 잘라 낸 달, 성, 두건 인물) */
export const ART_URL = asset('home-art.webp');
export const SHADOW_URLS = { blue: asset('shadow-blue.webp'), red: asset('shadow-red.webp') };
export const GAME_BG_URL = asset('hall-bg.webp');
export const CELL_URLS = [0, 1, 2, 3].map((i) => asset(`cell-${i}.webp`));
/** 구슬 그림 스타일 문자열: --tint, --orb-bg(배경), --orb-big(크게 쓸 때의 배경), --ic(SVG 아이콘 표시 여부) */
export function orbStyle(type) {
  const tint = CARD_TINT[type] || '#666';
  const i = Math.max(0, ORB_ORDER.indexOf(type));
  const x = ((i % ORB_COLS) / (ORB_COLS - 1)) * 100;
  const y = (Math.floor(i / ORB_COLS) / (ORB_ROWS - 1)) * 100;
  const at = `${x}% ${y}% / ${ORB_COLS * 100}% ${ORB_ROWS * 100}% no-repeat`;
  return `--tint:${tint};--orb-bg:url('${ORB_SMALL}') ${at};--orb-big:url('${ORB_URL}') ${at};--ic:none`;
}
