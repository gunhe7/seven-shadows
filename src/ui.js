// UI: 홈 / 구슬 도감 / 게임(HUD, 보드, 사이드바, 구슬 트레이) / 오버레이
// 게임 상태는 읽기만 하고, 변경은 항상 ctl.act(action) 으로 규칙 엔진에 보낸다.
import { CONFIG, DECK_SIZE } from './config.js';
import { planCoin, animateCoin } from './coin.js';
import { guideHTML, bindGuide } from './guide.js';
import { createBoard3D, FLAG, MARK } from './board3d.js';
import { createBoardCam } from './boardcam.js';
import { isSkill, isSprung, isSlain, sceneSpec, sceneText, sprungSpec, sprungText, slaySpec, slayText, finaleSpec, finaleTimes } from './cine.js';
import { loadForge } from './forge.js';
import { playIntro } from './intro.js';
import * as Cloud from './cloud.js';
import { HOME_HTML, bindHome, emblem, esc, vsHTML, resultHTML, playResult } from './home.js';
import { GO_MS } from './gate3d.js';
import { rankOf, profile } from './rank.js';
import { recordHTML, whoName, josa } from './record.js';
import { SOCIAL_HTML, createSocial } from './social.js';
import { NATIVE, WINDOWS, HERE, APP_HTML, APP_SETTINGS, createApp } from './app.js';
import { sfx, skillSound, sprungSound, slaySound, finaleSound, portalSound, duckMusic, coinSound, isMuted, setMuted, initMusic, setMusic, getMusicVolume, setMusicVolume, getSfxVolume, setSfxVolume } from './sound.js';
import {
  N,
  COL_LABELS,
  lineIndex,
  lineCells,
  getUnit,
  unitAt,
  aliveUnits,
  isSmoked,
  trackedBy,
  activeBarriers,
  playerName,
  fireDelay,
  wheelCount,
  isReal,
  isTrap,
  isShielded,
  isDisguised,
  realsLost,
  colorName,
  coordLabel,
  isFree,
  hexDist,
} from './state.js';
import {
  executeOptions,
  canPlaceAt,
  canExecuteNow,
  executeTargets,
  executeAttackers,
  canLoad,
  canDraw,
  receiverOf,
  legalMoves,
  canPutType,
} from './rules.js';
import {
  CARD_DEFS,
  INFO_TYPES,
  zoneCells,
  trapCells,
  smokeTargets,
  disguiseTargets,
  marchCells,
  marchUnits,
  infoText,
  shockTargets,
  swapPartners,
  canPlaceBarrier,
  barrierSeconds,
  cardPlayable,
  scanCount,
} from './cards.js';
import { createPouch } from './pouch.js';
import { createDesk } from './desk3d.js';
import { breathe } from './etch.js';
import { createSeat, SEAT } from './socket.js';
import { createAp } from './ap.js';
import { STAGES } from './trial.js';
import { createCoach, todoHTML, clearHTML } from './coach.js';
import { ICONS, CARD_ICON, CARD_TINT, orbStyle, ORB_URL, GAME_BG_URL, CELL_URLS, SHADOW_URLS } from './icons.js';

const MEMO = ['', 'X', '?', '!'];
const MEMO_CLASS = ['', 'memo-x', 'memo-q', 'memo-e'];
const STEP_DEG = 360 / CONFIG.WHEEL_SLOTS; // 원판 한 칸 각도
// public/assets/wheel.webp (1254 x 1254) 의 구멍 7개: 중심 좌표와 안쪽 지름 (px, 그림에서 측정).
// 0 = 12시 구멍, 시계 방향. 그림이 완전히 대칭이 아니라서 구멍마다 따로 맞춘다.
const WHEEL_IMG = 1254;
const HOLES = [
  [622, 280, 265.5],
  [910.6, 423, 263],
  [966.8, 723.9, 260],
  [770, 951.5, 257],
  [460, 950.5, 255],
  [271.2, 722.9, 259],
  [332.4, 421.5, 261],
];
const ORB_FILL = 292 / 286; // 구슬 그림 한 칸(292px) 안에서 구슬 지름(약 286px) 보정
/** 원판이 회전한 횟수 = 본 게임 턴 수 (매 턴 시작에 1칸) */
const spinCount = (s) => (s.phase === 'play' || s.phase === 'over' ? s.turn : 0);
/** 원판 칸 i 의 카드가 들어 있는 그림 구멍 번호 */
const holeOf = (s, i) => (((i - spinCount(s)) % CONFIG.WHEEL_SLOTS) + CONFIG.WHEEL_SLOTS) % CONFIG.WHEEL_SLOTS;
/** 구멍 위치/크기 CSS 변수 */
function holeVars(h, fill = 1) {
  const [x, y, d] = HOLES[h];
  return { '--hx': `${((x / WHEEL_IMG) * 100).toFixed(3)}%`, '--hy': `${((y / WHEEL_IMG) * 100).toFixed(3)}%`, '--hd': ((d / WHEEL_IMG) * fill).toFixed(4) };
}
const setVars = (node, vars) => Object.entries(vars).forEach(([k, v]) => node.style.setProperty(k, v));
const UNITS_PER_SIDE = CONFIG.START_UNITS.length / 2;
/** 모바일(세로 좁은 화면) 레이아웃인지 - style.css 의 @media (max-width: 760px) 와 같은 기준 */
// 앱 설치: 브라우저가 주는 설치 창 이벤트를 받아 두었다가 '앱 설치' 버튼에서 띄운다
let installPrompt = null;
const STANDALONE = () => window.matchMedia('(display-mode: standalone), (display-mode: fullscreen)').matches || navigator.standalone === true;
window.addEventListener('beforeinstallprompt', (e) => {
  e.preventDefault();
  installPrompt = e;
});
window.addEventListener('appinstalled', () => {
  installPrompt = null;
  document.documentElement.classList.add('is-app');
});
if (STANDALONE()) document.documentElement.classList.add('is-app');
if (import.meta.env.PROD && 'serviceWorker' in navigator) {
  window.addEventListener('load', () => navigator.serviceWorker.register('./sw.js').catch(() => {}));
}
const MOBILE = () => window.matchMedia('(max-width: 760px)').matches;
/** 마우스 오버가 없는 터치 화면 */
const TOUCH = () => window.matchMedia('(hover: none)').matches;
const key = (r, c) => `${r},${c}`;

// -- 벌집 보드 기하: 칸 폭 100 기준 (뾰족한 위쪽 육각형, 홀수 행 반 칸 밀림) --
const HEX_H = 115.47; // 폭 100 육각형의 높이
const ROW_P = 86.6; // 행 간격
const BOARD_W = (N + 0.5) * 100;
const BOARD_H = Math.round((N - 1) * ROW_P + HEX_H);
const hexCenter = (r, c) => [(c + 0.5 * (r & 1)) * 100 + 50, r * ROW_P + HEX_H / 2];
/** 보드 테두리: 바깥쪽 칸 모서리를 따라 금테를 여러 겹 긋고(칸이 안쪽 절반을 덮는다), 네 방향에 별 보석 */
const BOARD_FRAME = (() => {
  const R = HEX_H / 2;
  const seen = new Map();
  for (let r = 0; r < N; r++)
    for (let c = 0; c < N; c++) {
      const [cx, cy] = hexCenter(r, c);
      const v = [0, 1, 2, 3, 4, 5].map((k) => {
        const a = ((-90 + k * 60) * Math.PI) / 180;
        return [cx + Math.cos(a) * R, cy + Math.sin(a) * R];
      });
      for (let k = 0; k < 6; k++) {
        const [a, b] = [v[k], v[(k + 1) % 6]];
        const id = `${Math.round((a[0] + b[0]) * 5)},${Math.round((a[1] + b[1]) * 5)}`;
        seen.set(id, seen.has(id) ? null : [a, b]);
      }
    }
  const fill = [];
  for (let r = 0; r < N; r++)
    for (let c = 0; c < N; c++) {
      const [cx, cy] = hexCenter(r, c);
      fill.push(`M${cx} ${(cy - R).toFixed(1)}l50 28.87v57.73l-50 28.87l-50 -28.87v-57.73Z`);
    }
  const d = [...seen.values()]
    .filter(Boolean)
    .map(([a, b]) => `M${a[0].toFixed(1)} ${a[1].toFixed(1)}L${b[0].toFixed(1)} ${b[1].toFixed(1)}`)
    .join('');
  const layers = [
    [46, '#07040d'],
    [42, 'url(#bfG)'],
    [36, '#3a2410'],
    [32, 'url(#bfG2)'],
    [26, '#1a0f26'],
    [19, '#0d0818'],
    [9, '#e0b566'],
  ];
  const gem = (x, y, rot) => /* html */ `
    <g transform="translate(${x} ${y}) rotate(${rot}) scale(.78)">
      <path d="M-120 -6Q-70 -6 -38 14Q-60 -2 -120 4Z" fill="url(#bfG)" stroke="#3a2410" stroke-width="1.5"/>
      <path d="M120 -6Q70 -6 38 14Q60 -2 120 4Z" fill="url(#bfG)" stroke="#3a2410" stroke-width="1.5"/>
      <circle r="34" fill="url(#bfGlow)"/>
      <path d="M0 -62Q9 -9 40 0Q9 9 0 46Q-9 9 -40 0Q-9 -9 0 -62Z" fill="url(#bfG)" stroke="#2a1606" stroke-width="2"/>
      <path d="M0 -44Q6 -6 28 0Q6 6 0 32Q-6 6 -28 0Q-6 -6 0 -44Z" fill="#2a1250" stroke="#f6dc9a" stroke-width="1.2" stroke-opacity=".7"/>
      <path d="M0 -30Q4 -4 18 0Q4 4 0 20Q-4 4 -18 0Q-4 -4 0 -30Z" fill="url(#bfGem)"/>
      <circle r="5" fill="#fff" opacity=".95"/>
    </g>`;
  return /* html */ `
<svg class="board-frame" viewBox="0 0 ${BOARD_W} ${BOARD_H}" preserveAspectRatio="none" aria-hidden="true">
  <defs>
    <linearGradient id="bfG" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff0c4"/><stop offset=".35" stop-color="#e2b764"/><stop offset=".7" stop-color="#8f5e22"/><stop offset="1" stop-color="#e9c77f"/></linearGradient>
    <linearGradient id="bfG2" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#c58e4a"/><stop offset=".5" stop-color="#f3d79a"/><stop offset="1" stop-color="#a06a30"/></linearGradient>
    <radialGradient id="bfGem"><stop offset="0" stop-color="#fff"/><stop offset=".35" stop-color="#d9a8ff"/><stop offset="1" stop-color="#7b2fe0"/></radialGradient>
    <radialGradient id="bfGlow"><stop offset="0" stop-color="#c58bff" stop-opacity=".9"/><stop offset="1" stop-color="#7b2fe0" stop-opacity="0"/></radialGradient>
  </defs>
  <path d="${fill.join('')}" fill="url(#bfG2)"/>
  <g fill="none" stroke-linecap="round" stroke-linejoin="round">${layers.map(([w, col]) => `<path d="${d}" stroke="${col}" stroke-width="${w}"/>`).join('')}</g>
  ${gem(BOARD_W / 2, -22, 0)}${gem(BOARD_W / 2, BOARD_H + 22, 180)}${gem(-28, BOARD_H / 2, -90)}${gem(BOARD_W + 28, BOARD_H / 2, 90)}
</svg>`;
})();
/** 칸 위치 CSS 변수 */
const hp = (r, c) => `--r:${r};--c:${c};--o:${r & 1}`;
const axisMark = (d) => `<svg class="ax" viewBox="0 0 16 16" aria-hidden="true"><path d="${d}"/></svg>`;
const AXES = [
  ['row', `가로${axisMark('M1.5 8h13')}`],
  ['q', `사선${axisMark('M4.4 1.8l7.2 12.4')}`],
  ['s', `사선${axisMark('M11.6 1.8L4.4 14.2')}`],
];

// 그림자 말: 보내 준 두건 망토 그림(청/적) + 두건 속 빛나는 눈(깜빡임) + 가슴 보석 반짝임
const SHADOW_FIG = /* html */ `
<svg class="fig" viewBox="0 0 100 121" aria-hidden="true">
  <image class="fi fi-b" href="${SHADOW_URLS.blue}" width="100" height="121"/>
  <image class="fi fi-r" href="${SHADOW_URLS.red}" width="100" height="121"/>
  <ellipse class="face-glow" cx="50" cy="42" rx="13" ry="10"/>
  <path class="eyes" d="M38.5 39.5l8.5 2.6-.9 2.8-7.8-2.6zM61.5 39.5l-8.5 2.6.9 2.8 7.8-2.6z"/>
  <path class="gem-glint" d="M50 59.5l1.3 4.2 4.2 1.3-4.2 1.3-1.3 4.2-1.3-4.2-4.2-1.3 4.2-1.3z"/>
</svg>`;

// -- 다크 판타지 배경: 달빛 하늘 + 고딕 첨탑 + 아치 + 두건 쓴 두 그림자(청/적) + 안개 + 불티 --
// p = 그라데이션 id 접두사 (홈과 게임 화면이 각자 쓴다)
const towers = (list, fill, op) =>
  `<path fill="${fill}" opacity="${op}" d="${list
    .map(([x, w, top, sp]) => `M${x} 900V${top}L${x + w / 2} ${top - sp}L${x + w} ${top}V900Z`)
    .join('')}"/>`;
const HOOD = 'M0 0C-46 0-74 40-74 92c0 30 10 52 24 66C-90 186-112 250-122 330h244c-10-80-32-144-72-172 14-14 24-36 24-66C74 40 46 0 0 0z';
const GOTHIC_BG = (cls, p) => /* html */ `
<svg class="${cls}" viewBox="0 0 1600 900" preserveAspectRatio="xMidYMid slice" aria-hidden="true">
  <defs>
    <radialGradient id="${p}sky" cx=".55" cy=".12" r=".95"><stop offset="0" stop-color="#2b2552"/><stop offset=".42" stop-color="#141128"/><stop offset="1" stop-color="#050409"/></radialGradient>
    <radialGradient id="${p}moon" cx=".5" cy=".5" r=".5"><stop offset="0" stop-color="#eef0ff" stop-opacity=".85"/><stop offset=".22" stop-color="#b8c2ff" stop-opacity=".35"/><stop offset="1" stop-color="#8f9cff" stop-opacity="0"/></radialGradient>
    <radialGradient id="${p}blue" cx=".5" cy=".5" r=".5"><stop offset="0" stop-color="#3f6dff" stop-opacity=".55"/><stop offset="1" stop-color="#3f6dff" stop-opacity="0"/></radialGradient>
    <radialGradient id="${p}red" cx=".5" cy=".5" r=".5"><stop offset="0" stop-color="#ff2f45" stop-opacity=".5"/><stop offset="1" stop-color="#ff2f45" stop-opacity="0"/></radialGradient>
    <linearGradient id="${p}hoodB" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#3a5cc8"/><stop offset=".35" stop-color="#151a3a"/><stop offset="1" stop-color="#07070f"/></linearGradient>
    <linearGradient id="${p}hoodR" x1="1" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#c8303f"/><stop offset=".35" stop-color="#3a1018"/><stop offset="1" stop-color="#07070f"/></linearGradient>
    <linearGradient id="${p}fog" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#0a0814" stop-opacity="0"/><stop offset="1" stop-color="#05040a" stop-opacity=".95"/></linearGradient>
    <filter id="${p}soft" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="22"/></filter>
  </defs>
  <rect width="1600" height="900" fill="url(#${p}sky)"/>
  <circle cx="1120" cy="140" r="210" fill="url(#${p}moon)"/>
  <circle cx="1120" cy="140" r="34" fill="#e4e8ff" opacity=".6"/>
  ${towers(
    [
      [430, 60, 420, 90], [500, 34, 360, 120], [545, 80, 470, 60], [640, 46, 300, 150], [700, 70, 430, 70],
      [790, 40, 250, 170], [840, 90, 400, 80], [945, 44, 330, 130], [1000, 70, 450, 60], [1080, 38, 380, 110], [1130, 80, 480, 50],
    ],
    '#1b1636', 0.85,
  )}
  ${towers(
    [[380, 120, 560, 40], [520, 70, 520, 80], [600, 140, 600, 30], [760, 60, 540, 90], [830, 160, 620, 30], [1000, 80, 560, 70], [1090, 130, 600, 40]],
    '#100d20', 0.95,
  )}
  <path fill="#0a0814" fill-rule="evenodd" opacity=".92" d="M0 0H470V900H0ZM110 900V360Q110 150 285 60Q460 150 460 360V900Z"/>
  <path fill="#0a0814" fill-rule="evenodd" opacity=".92" d="M1130 0H1600V900H1130ZM1140 900V360Q1140 150 1315 60Q1490 150 1490 360V900Z"/>
  <path fill="none" stroke="#3b3152" stroke-width="3" opacity=".7" d="M110 900V360Q110 150 285 60Q460 150 460 360V900M1140 900V360Q1140 150 1315 60Q1490 150 1490 360V900"/>
  <g class="hoods">
  <circle cx="230" cy="150" r="230" fill="url(#${p}blue)"/>
  <circle cx="1370" cy="150" r="230" fill="url(#${p}red)"/>
  <path d="${HOOD}" transform="translate(250 40) scale(1.05) rotate(-8)" fill="url(#${p}hoodB)" stroke="#6f95ff" stroke-opacity=".55" stroke-width="3"/>
  <path d="${HOOD}" transform="translate(1350 40) scale(1.05) rotate(8)" fill="url(#${p}hoodR)" stroke="#ff6070" stroke-opacity=".5" stroke-width="3"/>
  <ellipse cx="250" cy="140" rx="34" ry="40" fill="#020205" transform="rotate(-8 250 140)"/>
  <ellipse cx="1350" cy="140" rx="34" ry="40" fill="#020205" transform="rotate(8 1350 140)"/>
  </g>
  <g filter="url(#${p}soft)" opacity=".7">
    <ellipse cx="300" cy="820" rx="420" ry="90" fill="#2a2150"/>
    <ellipse cx="1300" cy="830" rx="420" ry="90" fill="#3a1830"/>
    <ellipse cx="800" cy="860" rx="520" ry="80" fill="#1d1838"/>
  </g>
  <rect y="540" width="1600" height="360" fill="url(#${p}fog)"/>
  <g class="embers">${Array.from(
    { length: 16 },
    (_, i) =>
      `<circle cx="${(i * 97 + 60) % 1600}" cy="${700 + ((i * 53) % 180)}" r="${1.4 + (i % 3) * 0.7}" fill="${i % 2 ? '#ffb35c' : '#9fb4ff'}" style="--d:${6 + (i % 5)}s;--dl:${-i * 0.9}s"/>`,
  ).join('')}</g>
</svg>`;

// -- 홈 배경: 네 개의 그림자 실루엣 ------------
const FIG ='M60 0C86 0 102 22 102 50c0 18-8 31-17 39l37 22 14 300H-14L0 111l37-22c-9-8-17-21-17-39C20 22 34 0 60 0z';
/** 능력 카드의 앞면: 발동 장면의 큰 카드와 도감이 함께 쓴다 */
const cardFace = (type, tail = '') => {
  const d = CARD_DEFS[type];
  return `
    <div class="cc-name">${d.name}</div>
    <div class="cc-art"><span class="cc-orb">${CARD_ICON[type]}</span></div>
    <div class="cc-type">${INFO_TYPES.has(type) ? '정보 구슬' : '전술 구슬'}${tail}</div>
    <div class="cc-desc"><span>${d.desc}</span></div>`;
};
/** 구슬 도감 카드 목록. 누르면 발동 장면처럼 크게 나온다 */
const CODEX_CARDS = () =>
  Object.keys(CARD_DEFS)
    .map((t) => `<article class="cutin-card cx-card" data-codex="${t}" style="${orbStyle(t)}" tabindex="0" role="button" aria-label="${CARD_DEFS[t].name} 크게 보기">${cardFace(t, ` ${CONFIG.DECK[t]}개`)}</article>`)
    .join('');
// -- 보랏빛 달밤 테마 (참고 그림 기반) --------------------------
/** 게임 화면의 배경: 제단 그림 + 안개 + 불티. 3D 가 켜지면 v-room 안의 방이 대신한다 */
const GAME_SCENE = /* html */ `
<div class="v-scene v-game" aria-hidden="true">
  <div class="v-sky"></div>
  <div class="v-art" style="background-image:url('${GAME_BG_URL}')"></div>
  <div class="v-fog f1"></div>
  <div class="v-fog f2"></div>
  <div class="v-embers">${Array.from({ length: 16 }, (_, i) => `<i style="--x:${(i * 37) % 100}%;--d:${6 + (i % 5)}s;--dl:${-(i * 0.7).toFixed(1)}s;--s:${2 + (i % 3)}px"></i>`).join('')}</div>
  <div class="v-vignette"></div>
  <div class="v-room"></div>
</div>`;

const TEMPLATE = /* html */ `
${HOME_HTML(isMuted() ? ICONS.soundOff() : ICONS.soundOn())}

<section id="game" class="screen game hidden">
  ${GAME_SCENE}
  <header class="hud">
    <div class="team-plate p0" id="plate0"></div>
    <button class="give-up" id="giveUp" type="button" title="항복하고 이 판을 끝냅니다" hidden>${ICONS.flag()}<span>항복</span></button>
    <div class="hud-center">
      <span class="hud-logo" aria-hidden="true"></span>
      <div class="hud-banner"><span class="hud-mode" id="hudMode"></span><span class="hud-turn" id="turnLabel"></span><span class="hud-sub" id="turnSub"></span></div>
      <div class="hud-clock hidden" id="hudClock"><span class="hc-bar"><i></i></span><b></b></div>
    </div>
    <div class="team-plate p1" id="plate1"></div>
    <div class="hud-tools">
      <button class="icon-btn" data-open-codex title="구슬 도감">${ICONS.book()}</button>
      <button class="icon-btn" data-open-rules title="게임 방법">${ICONS.rules()}</button>
      <button class="icon-btn" id="soundBtn" title="소리 켜기/끄기">${isMuted() ? ICONS.soundOff() : ICONS.soundOn()}</button>
      <button class="icon-btn" data-open-settings title="설정">${ICONS.gear()}</button>
      <button class="icon-btn" id="menuBtn" title="메뉴">${ICONS.more()}</button>
    </div>
  </header>
  <main class="body">
    <aside class="side side-l" id="sideL">
      <div class="wheel-dock" id="wheelDock"></div>
      <div class="tray" id="tray"></div>
    </aside>
    <section class="stage" id="stage">
      <p class="hint" id="hint"></p>
      <div class="stage-row">
      <div class="scan-tools" id="scanTools"></div>
      <div class="board-cam" id="boardCam"></div>
      <div class="arena" id="arena">
        <div class="col-labels">${[...COL_LABELS].map((ch) => `<span>${ch}</span>`).join('')}</div>
        <div class="row-labels">${Array.from({ length: N }, (_, i) => `<span>${i + 1}</span>`).join('')}</div>
        <div class="board" id="board" style="${CELL_URLS.map((u, i) => `--tx${i}:url('${u}')`).join(';')}">
          ${BOARD_FRAME}
          <div class="cells" id="cells"></div>
          <div class="board-glow"></div>
          <div class="layer" id="overlayLayer"></div>
          <div class="layer" id="scanLayer"></div>
          <div class="layer plane" id="plane">
            <svg class="layer fx" id="fxSvg" viewBox="0 0 ${BOARD_W} ${BOARD_H}" preserveAspectRatio="none"></svg>
          </div>
          <div class="layer" id="unitLayer"></div>
          <div class="layer" id="tagLayer"></div>
        </div>
      </div>
      </div>
      <section class="panel turn-panel" id="turnPanel">
        <div class="panel-head"><span id="turnWho"></span><span class="turn-clock hidden" id="turnClock"><svg viewBox="0 0 36 36" aria-hidden="true"><circle class="tc-bg" cx="18" cy="18" r="15.5"/><circle class="tc-fg" cx="18" cy="18" r="15.5" pathLength="100"/></svg><b></b></span><span class="ap" id="ap"></span></div>
        <div class="actions" id="actions"></div>
      </section>
    </section>
    <aside class="sidebar side side-r">
      <section class="panel log-panel coach-panel" id="coach"></section>
      <section class="panel log-panel" id="logPanel">
        <div class="panel-head"><span class="label">전투 기록</span><button class="log-fold" type="button" data-log-toggle title="전투 기록 닫기 (L)" aria-label="전투 기록 닫기">${ICONS.chevron()}</button></div>
        <ol class="log" id="log"></ol>
      </section>
      <button class="log-tab" id="logTab" type="button" data-log-toggle title="전투 기록 열기 (L)">${ICONS.back()}<span>전투 기록</span></button>
    </aside>
  </main>
  <div class="no3d hidden" id="no3d" role="alert"><b>3D 화면을 켤 수 없습니다</b><p>이 게임은 그래픽 카드로 3D 테이블을 그립니다. ${NATIVE ? '그래픽 드라이버를 새로 설치하고 다시 시도해 주세요.' : "브라우저 설정의 시스템 메뉴에서 '그래픽 가속 사용'을 켜고 다시 시도해 주세요."}</p><button class="btn primary" type="button">다시 시도</button></div>
</section>

<div id="curtain" class="overlay curtain hidden"><div class="curtain-inner"><span class="curtain-bar"></span><h2></h2><p></p><span class="btn primary">준비 완료</span></div></div>
<div id="relink" class="relink hidden" role="alertdialog" aria-live="assertive"></div>
<div id="cine" class="cine hidden" aria-live="polite"></div>
<div id="cutin" class="cutin hidden" aria-live="polite"></div>
<div id="turnBanner" class="turn-banner hidden" aria-live="polite"></div>
<div id="modal" class="overlay hidden"><div class="alert"><h3></h3><p></p><div class="alert-btns"></div></div></div>
<div id="rules" class="overlay hidden"><div class="sheet guide-sheet">
  <div class="sheet-head"><h3>게임 방법</h3><button class="btn ghost" data-close-rules>닫기</button></div>
  <div class="sheet-body">
    ${guideHTML()}
  </div>
</div></div>
<div id="codexSheet" class="overlay hidden"><div class="sheet codex-sheet">
  <div class="sheet-head"><h3>구슬 도감</h3><button class="btn ghost" data-close-codex>닫기</button></div>
  <div class="sheet-body"><div class="codex-grid">${CODEX_CARDS()}</div></div>
</div></div>

<div id="orbInfo" class="orb-info hidden" role="tooltip"></div>
<div id="settings" class="overlay hidden"><div class="sheet settings-sheet">
  <div class="sheet-head"><h3>설정</h3><button class="btn ghost" data-close-settings>닫기</button></div>
  <div class="sheet-body">
    <label class="set-row"><span><b>소리</b><small>끄면 배경음과 효과음이 모두 꺼집니다</small></span><input type="checkbox" id="setSound" /><i class="set-sw"></i></label>
    <div class="set-vol"><span><b>배경음</b><small>홈: Shadowed Alert<br>게임: Shadow Stalker</small></span><input type="range" id="setBgmVol" min="0" max="100" step="1" /><output id="setBgmVal"></output></div>
    <div class="set-vol"><span><b>효과음</b><small>구슬, 이동, 처형 등의 소리</small></span><input type="range" id="setSfxVol" min="0" max="100" step="1" /><output id="setSfxVal"></output></div>
    <label class="set-row"><span><b>능력 발동 연출</b><small>나와 상대가 구슬을 쓸 때 카메라가 판으로 날아가 보여 주기</small></span><input type="checkbox" id="setCutin" /><i class="set-sw"></i></label>
    <label class="set-row"><span><b>턴 시작 표시</b><small>내 턴 / 상대 턴 큰 글씨</small></span><input type="checkbox" id="setBanner" /><i class="set-sw"></i></label>
    ${APP_SETTINGS}
    <section class="set-code hidden" id="setCode">
      <span><b>복구 코드</b><small>다른 컴퓨터에서 이 코드를 넣으면 이름, 티어, 전적, 친구가 이어집니다. 남에게 보여 주지 마세요. (친구에게 알려 주는 #숫자 코드와 다릅니다)</small></span>
      <div class="code-line"><output id="myCode"></output><button class="btn" data-code-show>코드 보기</button></div>
      <div class="code-line"><input id="codeInput" maxlength="24" autocomplete="off" spellcheck="false" placeholder="다른 컴퓨터의 코드 입력" aria-label="다른 컴퓨터의 복구 코드" /><button class="btn" data-code-use>불러오기</button></div>
      <p id="codeStatus" role="status"></p>
    </section>
  </div>
</div></div>
<div id="matching" class="overlay matching hidden"><div class="match-box">
  <h3 id="matchTitle">빠른 대전</h3>
  <div class="match-vs" id="matchVs"></div>
  <p class="match-status good" id="matchStatus"></p>
</div></div>
<div id="matchPill" class="match-pill hidden" role="status"><i class="mp-ring"></i><b></b><span></span><time aria-hidden="true"></time><button class="mp-btn" data-match-retry>다시 찾기</button><button class="mp-btn" data-match-cancel></button></div>
<div id="veil" class="veil hidden"><i class="veil-light"></i><span class="cn-skip">누르면 넘어갑니다</span></div>
<div id="lobby" class="overlay hidden"><div class="sheet lobby">
  <div class="sheet-head"><h3>온라인 대전</h3><button class="btn ghost" data-lobby-close>닫기</button></div>
  <div class="sheet-body">
    <section class="lobby-sec">
      <b class="lobby-title">방 만들기</b>
      <p class="lobby-sub">방을 만들면 P1(방장)이 됩니다. 코드나 링크를 상대에게 보내세요.</p>
      <button class="btn primary block" data-lobby-host>방 만들기</button>
      <div class="lobby-code hidden" id="lobbyCode"></div>
    </section>
    <section class="lobby-sec">
      <b class="lobby-title">방 참가</b>
      <p class="lobby-sub">받은 방 코드 5자리를 입력하세요. 참가하면 P2가 됩니다.</p>
      <div class="lobby-join"><input id="lobbyInput" maxlength="5" autocomplete="off" autocapitalize="characters" spellcheck="false" placeholder="코드" /><button class="btn primary" data-lobby-join>참가</button></div>
    </section>
    <p class="lobby-status" id="lobbyStatus"></p>
    <p class="lobby-note">기기끼리 직접 연결합니다(WebRTC). 일부 회사망 / 학교망에서는 연결되지 않을 수 있습니다.</p>
  </div>
</div></div>
${SOCIAL_HTML}
${APP_HTML}
<div id="toasts" class="toasts"></div>
`;

export function createUI(root, ctl) {
  root.innerHTML = TEMPLATE;
  const $ = (sel) => root.querySelector(sel);
  const el = {
    menu: $('#menu'),
    game: $('#game'),
    stage: $('#stage'),
    board: $('#board'),
    cells: $('#cells'),
    overlayLayer: $('#overlayLayer'),
    scanLayer: $('#scanLayer'),
    fxSvg: $('#fxSvg'),
    unitLayer: $('#unitLayer'),
    plane: $('#plane'),
    tagLayer: $('#tagLayer'),
    hint: $('#hint'),
    log: $('#log'),
    logTab: $('#logTab'),
    turnLabel: $('#turnLabel'),
    turnSub: $('#turnSub'),
    hudMode: $('#hudMode'),
    sideL: $('#sideL'),
    turnPanel: $('#turnPanel'),
    no3d: $('#no3d'),
    hudClock: $('#hudClock'),
    turnClock: $('#turnClock'),
    cutin: $('#cutin'),
    cine: $('#cine'),
    relink: $('#relink'),
    turnBanner: $('#turnBanner'),
    codexSheet: $('#codexSheet'),

    orbInfo: $('#orbInfo'),
    settings: $('#settings'),
    plates: [$('#plate0'), $('#plate1')],
    turnWho: $('#turnWho'),
    ap: $('#ap'),
    actions: $('#actions'),
    tray: $('#tray'),
    dock: $('#wheelDock'),
    arena: $('#arena'),
    scanTools: $('#scanTools'),
    boardCam: $('#boardCam'),
    giveUp: $('#giveUp'),
    curtain: $('#curtain'),
    modal: $('#modal'),
    rules: $('#rules'),
    lobby: $('#lobby'),
    matching: $('#matching'),
    pill: $('#matchPill'),
    veil: $('#veil'),
    toasts: $('#toasts'),
  };

  let ui = freshUI();
  let coinPending = null;
  function freshUI() {
    return {
      tool: 'move', // move | execute | card
      selected: null,
      card: null, // { uid, type, data }
      pending: null, // 장착하려고 고른 보유 구슬 { uid, type } -> 원판 칸 선택 대기
      drag: null, // 끌고 있는 보유 구슬 uid
      spin: 0, // 원판 회전 애니메이션 시각
      swapA: null, // 원판 배치 바꾸기: 먼저 고른 칸
      hover: null,
      lineAxis: 'row',
      memoMode: false,
      setupPicks: [], // 고른 본체
      setupTraps: [], // 고른 함정
      setupStep: 'place', // 세팅: 'place' 말 배치 -> 'real' 본체 지정 -> 'trap' 함정 지정
      setupClock: {}, // 세팅 단계별 마감 시각 ('0|place' -> ms). 한 번 정하면 되돌아가도 다시 늘지 않는다
      memos: [{}, {}],
    noted: null, // 단계 모드가 마지막으로 적어 둔 메모
      logKey: '',
    logSeen: undefined, // 마지막으로 보여 준 기록 (그 뒤의 것만 새로 나타나는 움직임을 준다)
      trayKey: '',
      arriving: null, // 주머니에서 날아오는 중인 구슬
      tokens: new Map(), // 원판 구슬 토큰 (uid -> { node, angle })
    };
  }

  // -- 정적 DOM -------------------------------
  const cellEls = [];
  for (let r = 0; r < N; r++)
    for (let c = 0; c < N; c++) {
      const d = document.createElement('div');
      d.className = 'cell';
      d.setAttribute('style', hp(r, c));
      if ((c + (r % 3)) % 3 === 0) d.classList.add('alt');
      d.classList.add(`tx${(r * 7 + c * 3 + ((r * c) % 5)) % 4}`); // 돌 무늬 4종을 섞어 깐다
      el.cells.appendChild(d);
      cellEls.push(d);
    }
  const cellEl = (r, c) => cellEls[r * N + c];
  const unitEls = new Map();

  const fit = () => {
    placeTray();
    if (b3) fit3D();
    else fitCell();
  };
  const fitCell = () => {
    if (MOBILE()) {
      // 모바일(세로): 보드가 화면 폭을 꽉 채우고, 원판은 그 아래
      const w = window.innerWidth - 18 - 5 - 34 - 12; // 행 라벨 + 간격 + 보드 테두리 + 여백
      const cell = Math.max(22, Math.floor(w / (N + 0.5)));
      el.game.style.setProperty('--cell', `${cell}px`);
      return;
    }
    // 가운데 열: 안내 줄 + 보드 + 아래 행동 바. 보드 프레임(약 20px x 2) + 좌표 라벨(18px + 간격)만큼 뺀다
    const w = el.stage.clientWidth - 24 - 48;
    const h = el.stage.clientHeight - el.hint.offsetHeight - el.turnPanel.offsetHeight - 24 - 24 - 48;
    // 육각 칸 폭 = --cell, 보드 = (N + 0.5) 폭 x BOARD_H/100 높이
    const cell = Math.max(26, Math.floor(Math.min(h / (BOARD_H / 100), w / (N + 0.5))));
    el.game.style.setProperty('--cell', `${cell}px`);
  };

  // -- 3D 테이블 (cpp/ 의 C++ 엔진). 게임 화면을 처음 열 때 켠다. 켜지기 전에는 b3 가 null 이다 --
  let forge = null; // 금속 / 유리 렌더러 (홈, 능력 카드, 동전). 없으면 기존 CSS 모습
  const forgeReady = loadForge().then(async (f) => {
    const reveal = await playIntro(f); // 시작 로고. 끝나면 어둠 뒤에서 홈을 그린 다음 걷는다
    forge = f;
    if (import.meta.env.DEV) window.__forge = f;
    if (f && !el.menu.classList.contains('hidden')) f.home(el.menu);
    for (let i = 0; i < 40 && f && !document.documentElement.classList.contains('forge-on'); i++) await new Promise((r) => setTimeout(r, 30));
    reveal();
    setTimeout(start3D, 1500); // 게임을 시작할 때 기다리지 않게 홈에 있는 동안 미리 준비한다
    return f;
  });
  const calm = () => matchMedia('(prefers-reduced-motion: reduce)').matches;
  const pouch = createPouch({ sound: sfx, forge: () => forge, calm, desk: () => desk });
  const socketFx = createSeat({ sound: sfx, forge: () => forge, calm });
  const apBar = createAp(el.ap, { sound: sfx, calm });
  let b3 = null;
  let desk = null; // 테이블 위의 원판, 보유 구슬 받침, 주머니 (desk3d.js)
  let w3 = null; // 그 가운데 원판
  /** 지금 하고 있는 단계 (단계 모드가 아니면 null) */
  const run = () => (S_()?.trial ? ctl.trial() : null);
  /** 단계의 안내와 다른 행동이면 까닭을 알리고 true */
  const refuse = (a) => {
    const why = run()?.refuse(a);
    if (why) toast(why, 'warn'), sfx('error');
    return !!why;
  };
  const coach = createCoach({ root, game: el.game, board: el.board, b3: () => b3, run, calm });
  let booting = null; // 3D 테이블을 켜는 중
  const cam = createBoardCam({ area: el.game, board: el.board, box: el.boardCam, icons: ICONS, b3: () => b3 });
  /** 그래픽 장치가 잠깐 막힌 것이면 몇 번 더 시도하고, 끝내 안 되면 까닭을 알린다 */
  const start3D = () => (b3 ? Promise.resolve() : (booting ||= boot3D().finally(() => (booting = null))));
  async function boot3D() {
    el.no3d.classList.add('hidden');
    for (let i = 0; i < 4 && !b3; i++) {
      if (i) await new Promise((r) => setTimeout(r, 600 * i));
      try {
        b3 = await createBoard3D(el.board, {
          phone: window.matchMedia('(pointer: coarse)').matches && Math.min(screen.width, screen.height) < 900,
          hall: el.game.querySelector('.v-room'),
          envUrl: GAME_BG_URL,
          orbsUrl: ORB_URL,
          visible: () => !el.game.classList.contains('hidden'),
          onMove: placeUnitTags,
          onView() {
            el.plane.style.transform = b3 ? b3.planeTransform(parseFloat(el.game.style.getPropertyValue('--cell')) || 60) : '';
            place3DTags();
          },
          onLost: lost3D,
        });
        await breathe();
        if (b3) desk = createDesk(b3, { game: el.game, slots: () => el.dock.querySelectorAll('.slot[data-slot]'), cards: () => el.tray.querySelectorAll('.card'), calm, onPlace: placeDesk });
      } catch (err) {
        console.warn('3D 테이블을 켜지 못했습니다', err);
        b3?.destroy();
        b3 = desk = null;
        el.game.querySelector('.board3d-canvas')?.remove();
      }
    }
    if (import.meta.env.DEV) window.__b3 = b3;
    if (!b3) return el.no3d.classList.remove('hidden');
    w3 = desk.wheel;
    if (import.meta.env.DEV) Object.assign(window, { __w3: w3, __desk: desk });
    el.game.classList.add('board-3d', 'desk-3d');
    deskAt = '';
    pouch.refresh();
    fit();
    cam.apply(true);
    render();
    syncWheel(true);
  }
  // -- 테이블 위 물건들 (원판, 보유 구슬, 주머니) --
  /** 누르는 단추들을 3D 로 그려진 자리에 붙인다 (시점을 옮기거나 원판이 도는 동안에도 따라간다) */
  let deskAt = '';
  function placeDesk({ wheel, hand, bag }) {
    const { box, sign } = bag;
    const key = [...wheel.holes, ...hand].map((h) => `${h.x.toFixed(1)},${h.y.toFixed(1)}`).join('|') + `|${box.x.toFixed(1)},${box.y.toFixed(1)},${box.w.toFixed(1)},${sign.y.toFixed(1)}|${w3?.hole(0)}`;
    if (!w3 || key === deskAt) return;
    deskAt = key;
    const px = (v) => `${v.toFixed(1)}px`;
    el.dock.querySelectorAll('.slot[data-slot]').forEach((b, i) => {
      const { x, y, r } = wheel.holes[w3.hole(i)];
      Object.assign(b.style, { left: px(x), top: px(y), width: px(r * 2.16), height: px(r * 2.16) });
    });
    const v = { '--hd': px(hand[2].r * 2.3), '--bx': px(box.x), '--by': px(box.y), '--bdw': px(box.w), '--bdh': px(box.h), '--sx': px(sign.x - box.x), '--sy': px(sign.y - box.y), '--sw': px(sign.w), '--sh': px(sign.h) };
    hand.forEach((h, i) => Object.assign(v, { [`--h${i}x`]: px(h.x), [`--h${i}y`]: px(h.y) }));
    setVars(el.dock, v);
  }
  /** 원판의 지금 모습을 3D 원판에 옮긴다. snap = 움직임 없이 바로 */
  function syncWheel(snap = false, hold = 0) {
    const s = S_();
    if (!w3 || !s) return;
    const play = s.phase === 'play';
    const list = Array(CONFIG.WHEEL_SLOTS).fill(null);
    s.wheel.forEach((x, i) => {
      if (x && !ui.seating?.has(x.card.uid)) list[holeOf(s, i)] = x.card.type;
    });
    const n = spinCount(s);
    w3.spin(n, hold, snap || calm());
    w3.orbs(list, snap || calm() ? 0 : 1, !snap);
    w3.lit(play && !!s.armed);
    w3.hub(String(play || s.phase === 'over' ? s.turn : wheelCount(s)), play || s.phase === 'over' ? '턴' : `/ ${CONFIG.WHEEL_SLOTS}`);
    deskAt = '';
  }
  /** 그래픽 장치가 끊겼다 (절전, 드라이버 갱신 등): 치우고 다시 켠다. 자꾸 끊기면 멈추고 알린다 */
  const losses = [];
  function lost3D() {
    losses.push(performance.now());
    stop3D();
    if (losses.filter((t) => performance.now() - t < 60000).length > 4) return el.no3d.classList.remove('hidden');
    start3D();
  }
  el.no3d.addEventListener('click', (e) => e.target.closest('button') && ((losses.length = 0), start3D()));
  function stop3D() {
    pouch.finish();
    socketFx.finish();
    desk?.destroy();
    b3?.destroy();
    b3 = desk = w3 = null;
    el.game.classList.remove('board-3d', 'desk-3d');
    el.tagLayer.innerHTML = el.tagLayer.dataset.html = '';
    el.plane.style.transform = '';
    unitEls.forEach((d) => {
      ['--ux', '--uy', '--hx', '--hy', '--us'].forEach((k) => d.style.removeProperty(k));
      delete d.dataset.at;
    });
    fit();
    render();
    unitEls.forEach((d) => d.getAnimations().forEach((a) => a.finish())); // 왼쪽 위에서 미끄러져 나오지 않고 바로 제자리에
  }
  const DESK_LEFT = 0.955; // 판 가운데에서 구슬 받침의 왼쪽 끝까지 / 판 상자의 폭
  /** 판 상자 크기: 기울어진 판이 가운데 열에, 왼쪽의 원판과 받침이 창 안에 꼭 들어가게 */
  function fit3D() {
    const a = b3.aspect();
    const w = (MOBILE() ? window.innerWidth : el.stage.clientWidth) - 12;
    const h = MOBILE() ? 1e4 : el.stage.clientHeight - el.hint.offsetHeight - el.turnPanel.offsetHeight - 40;
    const bw = Math.max(240, Math.floor(Math.min(w, h / a, (window.innerWidth / 2 - 26) / DESK_LEFT)));
    const set = (k, v) => el.game.style.setProperty(k, v);
    set('--bw', `${bw}px`);
    set('--bh', `${Math.round(bw * a)}px`);
    set('--cell', `${(bw / 11.1).toFixed(2)}px`);
    b3.layout();
    el.plane.style.transform = b3.planeTransform(bw / 11.1);
    place3DTags();
  }
  /** 말 이름표 / 메모를 3D 말의 화면 위치에 붙인다 (말이 뛸 때도 따라간다) */
  function placeUnitTags(at) {
    const s = S_();
    if (!s) return;
    s.units.forEach((u, i) => {
      const d = unitEls.get(u.id);
      if (!d) return;
      const p = at(i);
      const k = `${p.x.toFixed(1)},${p.y.toFixed(1)},${p.hy.toFixed(1)},${p.show.toFixed(2)}`;
      if (d.dataset.at === k) return;
      d.dataset.at = k;
      setVars(d, { '--ux': `${p.x.toFixed(1)}px`, '--uy': `${p.y.toFixed(1)}px`, '--hx': `${(p.hx - p.x).toFixed(1)}px`, '--hy': `${(p.hy - p.y).toFixed(1)}px`, '--us': p.show.toFixed(2) });
    });
  }
  const seat = (p) => (el.game.classList.contains('swap-colors') ? 1 - p : p); // 화면에서의 색 (0 파랑, 1 빨강)
  const UNIT_FLAGS = ['real', 'exposed', 'smoked', 'tracked', 'selected', 'pickable', 'targetable', 'trap', 'caught', 'shielded', 'disguised'];
  function sync3D(s) {
    if (!b3) return;
    b3.setFlip(el.game.classList.contains('flip-board'));
    el.plane.style.transform = b3.planeTransform(parseFloat(el.game.style.getPropertyValue('--cell')) || 60);
    b3.labels(s.units.map((u) => u.id));
    s.units.forEach((u, i) => {
      const cl = unitElFor(u).classList;
      let f = u.alive ? FLAG.alive : 0;
      for (const k of UNIT_FLAGS) if (cl.contains(k)) f |= FLAG[k];
      f |= memoOf(s, u) * FLAG.memo;
      b3.unit(i, u.r, u.c, seat(u.owner), f);
    });
    b3.barriers(activeBarriers(s));
    syncMarks3D();
  }
  /** 칸 강조 / 스캔 표시를 3D 판의 빛나는 문양으로 옮긴다. 글자(이름표)는 따로 띄운다 */
  function syncMarks3D() {
    if (!b3) return;
    const list = [];
    const seen = new Set(); // 같은 칸에 같은 표시가 겹치면 하얗게 타므로 한 번만
    for (let r = 0; r < N; r++) for (let c = 0; c < N; c++) if (cellEl(r, c).classList.contains('target')) list.push({ r, c, kind: MARK.target, team: 0 });
    for (const m of el.scanLayer.children) {
      const cl = m.classList;
      const kind = cl.contains('scan-mark') ? MARK.scan : cl.contains('scan-preview') ? MARK.preview : cl.contains('reveal-mark') ? MARK.reveal : cl.contains('next') ? MARK.next : MARK.ghost;
      const x = { r: +m.style.getPropertyValue('--r'), c: +m.style.getPropertyValue('--c'), kind, team: seat(cl.contains('p1') ? 1 : 0) };
      const key = Object.values(x).join();
      if (!seen.has(key)) list.push(x);
      seen.add(key);
    }
    // 장애물 미리보기가 있는 칸은 금색 칸 표시를 겹쳐 그리지 않는다
    const ghosts = new Set(list.filter((x) => x.kind === MARK.next || x.kind === MARK.ghost).map((x) => `${x.r},${x.c}`));
    b3.marks(list.filter((x) => x.kind !== MARK.target || !ghosts.has(`${x.r},${x.c}`)));
    place3DTags();
  }
  function place3DTags() {
    if (!b3) return;
    const at = (n, y) => {
      const [px, py] = b3.point(+n.style.getPropertyValue('--r'), +n.style.getPropertyValue('--c'), y);
      return `left:${px.toFixed(1)}px;top:${py.toFixed(1)}px`;
    };
    const tagged = [...el.scanLayer.children].filter((m) => m.firstElementChild);
    // 자리만 바뀌었으면 옮기기만 한다 (다시 만들면 나타나는 움직임이 되풀이된다)
    const html = tagged.map((m) => `<div class="tag3d ${m.className.replace('hexmark', '')}">${m.innerHTML}</div>`).join('');
    if (el.tagLayer.dataset.html !== html) el.tagLayer.innerHTML = el.tagLayer.dataset.html = html;
    tagged.forEach((m, i) => (el.tagLayer.children[i].style.cssText = at(m, m.classList.contains('reveal-mark') ? 1.62 : 0)));
    for (const b of el.overlayLayer.children) {
      const [px, py] = b3.point(+b.style.getPropertyValue('--r'), +b.style.getPropertyValue('--c'), 0.42);
      setVars(b, { '--ux': `${px.toFixed(1)}px`, '--uy': `${py.toFixed(1)}px` });
    }
  }

  /** 보유 구슬 단추들은 테이블 위 단추들의 층에 둔다 */
  function placeTray() {
    const slot = el.dock.querySelector('.hand-slot');
    if (slot && el.tray.parentNode !== slot) slot.appendChild(el.tray);
  }
  new ResizeObserver(fit).observe(el.stage);
  new ResizeObserver(fit).observe(el.sideL);
  window.addEventListener('resize', fit);

  // 터치: 상대 말을 길게 누르면 메모 (우클릭 대신)
  let pressTimer = null;
  el.board.addEventListener(
    'touchstart',
    (e) => {
      clearTimeout(pressTimer);
      const t = e.touches[0];
      pressTimer = setTimeout(() => {
        pressTimer = 'fired';
        const s = S_();
        const cell = cellFromEvent({ clientX: t.clientX, clientY: t.clientY, target: document.elementFromPoint(t.clientX, t.clientY) });
        const u = s && cell ? unitAt(s, cell[0], cell[1]) : null;
        const vw = V_().viewer;
        if (u && isPlayer(vw) && u.owner !== vw && s.phase === 'play') {
          cycleMemo(u.id);
          navigator.vibrate?.(15);
        }
      }, 480);
    },
    { passive: true },
  );
  const cancelPress = () => pressTimer !== 'fired' && clearTimeout(pressTimer);
  el.board.addEventListener('touchmove', cancelPress, { passive: true });
  el.board.addEventListener('touchend', (e) => {
    if (pressTimer === 'fired') e.preventDefault(); // 길게 누른 뒤 뒤따르는 클릭 무시
    else clearTimeout(pressTimer);
    pressTimer = null;
  });

  // -- 헬퍼 -----------------------------------
  const S_ = () => ctl.getState();
  const V_ = () => ctl.getView();
  const viewer = () => {
    const s = S_();
    if (!s) return null;
    return s.phase === 'over' ? 'all' : V_().viewer;
  };
  const isPlayer = (v) => v === 0 || v === 1;
  const canInteract = () => {
    const s = S_();
    const v = V_();
    return s && ['order', 'placement', 'play'].includes(s.phase) && !v.locked && v.viewer === s.current;
  };
  const inPlay = () => S_()?.phase === 'play' && canInteract();
  const fmtText = (t) =>
    t
      .replace(/\{arrow\}/g, `<span class="inline-ic">${ICONS.arrow()}</span>`)
      .replace(/\{swap\}/g, `<span class="inline-ic">${ICONS.swapArrows()}</span>`)
      .replace(/\[([A-I]\d(?:~[A-I]\d)?)\]/g, '<span class="coord">$1</span>');

  function cellFromEvent(e) {
    const rect = el.board.getBoundingClientRect();
    if (b3) {
      // 3D: 말의 몸통을 누르면 그 말, 아니면 바닥 칸. 말에 반쯤 가린 '갈 수 있는 칸'은 칸을 먼저 본다
      const p = b3.pick((e.clientX - rect.left) / rect.width, (e.clientY - rect.top) / rect.height);
      const u = p.unit >= 0 ? S_()?.units[p.unit] : null;
      if (!u || !u.alive) return p.cell;
      const other = p.cell && (p.cell[0] !== u.r || p.cell[1] !== u.c);
      return other && p.off < 0.46 && cellEl(...p.cell).classList.contains('target') ? p.cell : [u.r, u.c];
    }
    let x = ((e.clientX - rect.left) / rect.width) * BOARD_W;
    let y = ((e.clientY - rect.top) / rect.height) * BOARD_H;
    // 판을 돌려 보는 중이면 화면 위치를 판 좌표로 되돌린다
    if (el.game.classList.contains('flip-board')) [x, y] = [BOARD_W - x, BOARD_H - y];
    let best = null;
    for (let r = 0; r < N; r++)
      for (let c = 0; c < N; c++) {
        const [cx, cy] = hexCenter(r, c);
        const d = (cx - x) ** 2 + (cy - y) ** 2;
        if (!best || d < best.d) best = { r, c, d };
      }
    return best && best.d < 58 * 58 ? [best.r, best.c] : null;
  }

  function cancelSelection() {
    ui.tool = 'move';
    ui.selected = null;
    ui.card = null;
    ui.pending = null;
    ui.swapA = null;
    render();
  }

  /** 마우스를 올리면 범위를 미리 보여 주는 구슬 */
  const isArea = (type) => ['lineScan', 'zoneScan', 'trapScan'].includes(type);

  /** 현재 모드에서 강조할 칸/유닛 */
  function highlights(s) {
    const h = { cells: new Set(), own: new Set(), enemy: new Set(), sel: new Set() };
    if (s.phase === 'setup' && ui.setupStep === 'place' && !V_().locked) {
      if (ui.selected) {
        h.sel.add(ui.selected);
        for (const r of CONFIG.START_ROWS[s.setupPlayer]) for (let c = 0; c < N; c++) if (canPlaceAt(s, s.setupPlayer, r, c) && !unitAt(s, r, c)) h.cells.add(key(r, c));
      }
      return h;
    }
    if (!inPlay() || ui.memoMode) return h;
    const me = s.current;
    const mine = aliveUnits(s, me);
    const theirs = aliveUnits(s, 1 - me);
    if (ui.selected) h.sel.add(ui.selected);
    if (ui.tool === 'move') {
      // 기본 선택 도구: 1칸 이동할 수 있는 칸 + 처형 대상
      if (ui.selected) {
        const ok = (a) => !run() || run().ok(a);
        for (const m of legalMoves(s, ui.selected)) if (ok({ type: 'move', unitId: ui.selected, r: m.r, c: m.c })) h.cells.add(key(m.r, m.c));
        executeTargets(s, ui.selected).forEach((id) => ok({ type: 'execute', attacker: ui.selected, target: id }) && h.enemy.add(id));
      }
    } else if (ui.tool === 'execute') {
      if (ui.selected) executeTargets(s, ui.selected).forEach((id) => h.enemy.add(id));
      else executeAttackers(s).forEach((id) => h.own.add(id));
    } else if (ui.tool === 'card') {
      const { type, data } = ui.card;
      if (data.unit) h.sel.add(data.unit);
      if (data.a) h.sel.add(data.a);
      const pick = (...names) => !run() || run().picks(...names); // 단계 모드: 안내한 곳만 빛난다
      switch (type) {
        case 'scan':
          (data.ids || []).forEach((id) => h.sel.add(id));
          theirs.filter((u) => !(data.ids || []).includes(u.id)).forEach((u) => h.enemy.add(u.id));
          break;
        case 'swap':
          if (data.a) swapPartners(s, data.a).forEach((id) => h.own.add(id));
          else mine.filter((u) => swapPartners(s, u.id).length).forEach((u) => h.own.add(u.id));
          break;
        case 'remoteSwap':
          smokeTargets(s, me).filter((u) => u.id !== data.a && pick(u.id)).forEach((u) => h.own.add(u.id)); // 함정은 고를 수 없다
          break;
        case 'shockwave':
          if (data.unit) {
            // 2단계: 보낼 빈칸
            for (let r = 0; r < N; r++) for (let c = 0; c < N; c++) if (isFree(s, r, c) && (!run() || run().ok({ type: 'activate', params: { unit: data.unit, r, c } }))) h.cells.add(key(r, c));
          } else {
            const ids = new Set(shockTargets(s, me));
            theirs.filter((u) => ids.has(u.id)).forEach((u) => h.enemy.add(u.id));
          }
          break;
        case 'tracker':
          theirs.forEach((u) => h.enemy.add(u.id));
          break;
        case 'barrier':
          if (data.cell) {
            // 2단계: 첫 칸(선택 표시) + 맞닿은 빈칸들
            h.cells.add(key(...data.cell));
            barrierSeconds(s, ...data.cell).forEach(([r, c]) => pick(key(r, c)) && h.cells.add(key(r, c)));
          } else for (let r = 0; r < N; r++) for (let c = 0; c < N; c++) if (pick(key(r, c)) && canPlaceBarrier(s, r, c)) h.cells.add(key(r, c));
          break;
        case 'sonar':
        case 'shield':
          mine.filter((u) => pick(u.id)).forEach((u) => h.own.add(u.id));
          break;
        case 'smoke':
          smokeTargets(s, me).filter((u) => pick(u.id)).forEach((u) => h.own.add(u.id));
          break;
        case 'disguise':
          disguiseTargets(s, me).filter((u) => pick(u.id)).forEach((u) => h.own.add(u.id));
          break;
        case 'march': {
          const moves = data.moves || [];
          moves.forEach((m) => h.sel.add(m.id));
          if (data.unit) marchCells(s, me, data.unit, moves).forEach(([r, c]) => pick(key(r, c)) && h.cells.add(key(r, c)));
          marchUnits(s, me, moves).filter((id) => id !== data.unit && pick(id)).forEach((id) => h.own.add(id));
          break;
        }
        case 'compare':
        case 'chain':
        case 'pinpoint':
          theirs.filter((u) => u.id !== data.a).forEach((u) => h.enemy.add(u.id));
          break;
      }
    }
    return h;
  }

  // -- 렌더 -----------------------------------
  function render() {
    const s = S_();
    if (!s) return;
    const vw = viewer();
    const interact = canInteract();
    if (carry?.on && !canCarry()) dropCarry(); // 끄는 사이 배치 시간이 끝났다
    const placing = s.phase === 'setup' && ui.setupStep === 'place' && !V_().locked;
    // 단계 모드: 결과를 보고 온 내 차례에 알아낸 것을 메모로 적어 둔다
    const notes = interact && run()?.now()?.memo;
    if (notes && ui.noted !== notes) Object.assign(ui.memos[0], (ui.noted = notes));
    if (!interact) {
      if (!placing) ui.selected = null;
      ui.card = null;
      ui.pending = null;
      ui.swapA = null;
      ui.tool = 'move';
    }
    // 팀 색은 처음부터 고정: 화면을 보는 내가 언제나 파랑 (온라인에서 내가 P2면 색을 맞바꾼다)
    el.game.classList.toggle('swap-colors', meOf(s) === 1);
    // 온라인에서 P2는 판을 180도 돌려 본다 (마주 앉은 것처럼 내 말이 언제나 아래쪽)
    const flip = meOf(s) === 1;
    if (el.game.classList.contains('flip-board') !== flip) {
      el.game.classList.toggle('flip-board', flip);
      const cols = [...COL_LABELS];
      el.game.querySelectorAll('.col-labels span').forEach((x, i) => (x.textContent = flip ? cols[N - 1 - i] : cols[i]));
      el.game.querySelectorAll('.row-labels span').forEach((x, i) => (x.textContent = flip ? N - i : i + 1));
    }
    // 고르던 스캔이 끝나면 미리 보기 위치도 지운다 (손가락 화면은 마우스처럼 저절로 지워지지 않는다)
    if (TOUCH() && !(ui.tool === 'card' && ui.card && isArea(ui.card.type))) ui.hover = null;
    renderBoardTools(s);
    if (ui.selected) {
      const su = getUnit(s, ui.selected);
      if (!su || !su.alive || su.owner !== (placing ? s.setupPlayer : s.current)) ui.selected = null;
    }
    const inHand = (uid) => s.cards[s.current].hand.some((c) => c.uid === uid);
    // ui.card = 사용 중인 발동 대기 구슬, ui.pending = 장착하려고 고른 보유 구슬
    if ((ui.card && (!s.armed || s.armed.uid !== ui.card.uid)) || (ui.pending && !inHand(ui.pending.uid))) {
      ui.card = null;
      ui.pending = null;
      ui.tool = 'move';
    }
    const h = highlights(s);
    renderHud(s);
    renderCells(s, h);
    renderOverlays(s);
    renderUnits(s, vw, h);
    renderScans(s);
    sync3D(s);
    renderTurnPanel(s, interact);
    renderTray(s, vw, interact);
    renderDock(s, vw, interact);
    renderHint(s, interact);
    renderLog(s, vw);
    coach.sync(s, ui, interact || (s.phase === 'setup' && !V_().locked));
  }

  function renderHud(s) {
    el.giveUp.hidden = !!s.trial || !['order', 'placement', 'play'].includes(s.phase);
    const PH = { setup: ['준비', { place: '말 배치', real: '본체 지정', trap: '함정 지정' }[ui.setupStep]], order: ['준비', '배치 순서 선택'], placement: ['배치', `${playerName(s.current)} 배치 중`] };
    el.turnLabel.textContent = PH[s.phase] ? PH[s.phase][0] : s.phase === 'over' ? '종료' : `턴 ${s.turn}`;
    const mine = meOf(s);
    const turnOf = (p) =>
      mine === null ? `${playerName(p)} 차례` : p === mine ? '내 차례' : s.mode === 'ai' ? '컴퓨터 차례' : '상대 차례';
    el.turnSub.textContent = PH[s.phase]
      ? PH[s.phase][1]
      : s.phase === 'play'
        ? turnOf(s.current)
        : `${playerName(s.winner)} 승리`;
    const pair = s.mode === 'online' ? ctl.match() : null;
    el.hudMode.textContent = s.trial ? `단계 ${s.trial} / ${STAGES.length}` : s.mode === 'online' ? { ranked: '경쟁전', match: '빠른 대전' }[pair?.kind] || '친구 대전' : { ai: '컴퓨터 대전', hotseat: '로컬 대전' }[s.mode] || '';
    el.game.classList.toggle('my-turn', s.phase === 'play' && (mine === null || s.current === mine));
    el.game.classList.toggle('foe-turn', s.phase === 'play' && mine !== null && s.current !== mine);
    for (const p of [0, 1]) {
      const pc = s.cards[p];
      const left = CONFIG.REALS - realsLost(s, p); // 잃은 본체 수는 공개 정보 (처형당했거나 함정에 걸렸거나)
      const active = ['order', 'placement', 'play'].includes(s.phase) && s.current === p;
      const self = mine === null ? false : p === mine;
      const name = esc(self ? profile().name : s.mode === 'ai' ? '컴퓨터' : s.mode === 'online' ? pair?.foe?.name || '상대' : `플레이어 ${p + 1}`);
      const badge = pair?.kind === 'ranked' && pair.foe ? emblem(rankOf((p === ctl.me() ? pair.me : pair.foe).points)) : '';
      const pips = (kind, n, all) => Array.from({ length: all }, (_, k) => `<i class="pf-pip ${kind} ${k < n ? '' : 'off'}"></i>`).join('');
      el.plates[p].classList.toggle('active', active);
      const html = `
        <div class="pf-face"><small>${playerName(p)}</small></div>
        <div class="pf-body">
          <div class="pf-name">${badge}<b title="${name}">${name}</b>${self ? '<small class="pf-me">나</small>' : ''}${s.phase === 'setup' ? '' : `<em>${colorName(s, p)}</em>`}</div>
          <div class="pf-row" title="남은 본체 ${left}/${CONFIG.REALS}"><span>본체</span><span class="pf-pips">${pips('soul', left, CONFIG.REALS)}</span></div>
          <div class="pf-row" title="남은 처형 기회 ${s.execLeft[p]}/${CONFIG.EXECUTE_CHANCES}"><span>처형 기회</span><span class="pf-pips">${pips('blade', s.execLeft[p], CONFIG.EXECUTE_CHANCES)}</span></div>
          <div class="pf-stats"><span>말 <b>${aliveUnits(s, p).length}</b></span>${s.phase === 'setup' ? '' : `<span>보유 구슬 <b>${pc.hand.length}</b></span><span>주머니 <b>${pc.deck.length}</b></span>`}</div>
        </div>`;
      if (el.plates[p].dataset.html !== html) el.plates[p].innerHTML = el.plates[p].dataset.html = html;
    }
  }
  function renderCells(s, h) {
    for (let r = 0; r < N; r++)
      for (let c = 0; c < N; c++) cellEl(r, c).classList.toggle('target', h.cells.has(key(r, c)));
    const aiming =
      canInteract() && !ui.memoMode && ui.tool === 'card' && isArea(ui.card.type);
    el.board.classList.toggle('aiming', aiming);
  }

  function renderOverlays(s) {
    el.overlayLayer.innerHTML =
      activeBarriers(s)
        .map((b) => `<div class="barrier" style="${hp(b.r, b.c)}"><span>${b.until - s.turn + 1}</span></div>`)
        .join('');
  }

  function unitElFor(u) {
    let d = unitEls.get(u.id);
    if (!d) {
      d = document.createElement('div');
      d.className = `unit p${u.owner}`;
      d.style.setProperty('--i', unitEls.size);
      d.innerHTML = `
        <span class="aura"></span>
        <div class="hex">${SHADOW_FIG}</div>
        <span class="uid">${u.id}</span>
        <span class="crown">${ICONS.crown()}</span>
        <span class="badge-exposed">노출</span>
        <span class="badge-smoke">${ICONS.smoke()}</span>
        <span class="ring-track"></span>
        <span class="memo"></span>`;
      el.unitLayer.appendChild(d);
      unitEls.set(u.id, d);
    }
    return d;
  }

  /** 내가 상대 말에 적어 둔 메모 번호 (0 = 없음). 끝나고 드러난 본체에는 붙이지 않는다 */
  const memoOf = (s, u) => {
    const vw = V_().viewer;
    if (!isPlayer(vw) || u.owner === vw || (s.phase === 'over' && isReal(s, u.owner, u.id))) return 0;
    return ui.memos[vw][u.id] || 0;
  };

  function renderUnits(s, vw, h) {
    for (const u of s.units) {
      const d = unitElFor(u);
      if (!u.alive) {
        if (!d.dataset.dead) {
          d.dataset.dead = '1';
          d.classList.add('dying');
          setTimeout(() => d.classList.add('gone'), 700);
        }
        continue;
      }
      d.style.setProperty('--r', u.r);
      d.style.setProperty('--c', u.c);
      d.style.setProperty('--o', u.r & 1);
      let isMyReal = false;
      if (s.phase === 'setup') isMyReal = vw === s.setupPlayer && ui.setupPicks.includes(u.id);
      else if (vw === 'all') isMyReal = isReal(s, u.owner, u.id);
      else if (isPlayer(vw)) isMyReal = u.owner === vw && isReal(s, vw, u.id);
      d.classList.toggle('real', isMyReal);
      // 함정은 주인에게만 보인다. 충격파로 드러났으면(caught) 모두에게 보인다
      d.classList.toggle('trap', s.phase === 'setup' ? vw === s.setupPlayer && ui.setupTraps.includes(u.id) : (vw === 'all' || u.owner === vw) && isTrap(s, u.owner, u.id));
      d.classList.toggle('caught', !!u.caught);
      d.classList.toggle('shielded', s.phase === 'play' && isShielded(s, u));
      d.classList.toggle('disguised', isDisguised(s, u) && (vw === 'all' || vw === u.owner));
      d.classList.toggle('exposed', u.exposed);
      d.classList.toggle('smoked', isSmoked(s, u) && (vw === 'all' || vw === u.owner));
      d.classList.toggle('tracked', s.phase === 'play' && trackedBy(s, u) !== null && (vw === 'all' || vw === trackedBy(s, u))); // 붙인 사람에게만 보인다
      d.classList.toggle('selected', h.sel.has(u.id));
      d.classList.toggle('pickable', h.own.has(u.id) || (s.phase === 'setup' && vw === s.setupPlayer && u.owner === vw));
      d.classList.toggle('targetable', h.enemy.has(u.id));
      const memoEl = d.querySelector('.memo');
      const m = memoOf(s, u);
      memoEl.textContent = MEMO[m];
      memoEl.className = 'memo ' + MEMO_CLASS[m];
    }
  }

  const box = (cls, r, c, label = '') => `<div class="hexmark ${cls}" style="${hp(r, c)}">${label}</div>`;
  const lineBox = (cls, axis, index) =>
    lineCells(axis, index)
      .map(([r, c]) => box(cls, r, c))
      .join('');

  function renderScans(s) {
    let html = '';
    if (s.phase !== 'setup')
      // 스캔 흔적은 그 턴 동안만 보인다 (턴이 넘어가면 사라진다; 결과는 전투 기록에 남는다)
      for (const sc of s.scans.filter((x) => x.turn === s.turn)) {
        if (sc.kind === 'line') html += lineBox(`scan-mark p${sc.player}`, sc.axis, sc.index);
        else if (sc.kind === 'cells') html += sc.cells.map(([r, c]) => box(`scan-mark p${sc.player}`, r, c)).join('');
        else
          for (const id of sc.ids) {
            const u = getUnit(s, id);
            if (u && u.alive) html += box(`scan-mark unit-mark p${sc.player}`, u.r, u.c);
          }
      }
    // 장애물 1단계: 고른 첫 칸에 반투명 장애물 + 둘째 칸 후보 표시
    if (ui.tool === 'card' && ui.card && ui.card.type === 'barrier' && ui.card.data.cell) {
      const [br, bc] = ui.card.data.cell;
      html += box('barrier-ghost', br, bc, '<span>1</span>');
      for (const [r2, c2] of barrierSeconds(s, br, bc)) html += box('barrier-ghost next', r2, c2, '<span>2</span>');
    }
    // 행군: 정해 둔 자리에 옮길 말의 이름을 띄운다
    if (ui.tool === 'card' && ui.card?.type === 'march') for (const m of ui.card.data.moves || []) html += box(`scan-preview march-to p${s.current}`, m.r, m.c, `<span>${m.id}</span>`);
    // 게임이 끝나면 아직 살아 있는(찾지 못한) 본체 자리를 크게 드러낸다
    if (s.phase === 'over')
      for (const u of s.units)
        if (u.alive && isReal(s, u.owner, u.id)) html += box(`reveal-mark p${u.owner}`, u.r, u.c, '<i class="reveal-crest" role="img" aria-label="본체"></i>');
    if (canInteract() && ui.hover && !ui.memoMode && ui.tool === 'card') {
      const [hr, hc] = ui.hover;
      const t = ui.card.type;
      if (t === 'lineScan') {
        html += lineBox(`scan-preview p${s.current}`, ui.lineAxis, lineIndex(ui.lineAxis, hr, hc));
      } else if (t === 'zoneScan' || t === 'trapScan') {
        html += (t === 'zoneScan' ? zoneCells : trapCells)(hr, hc).map(([r, c]) => box(`scan-preview p${s.current}`, r, c)).join('');
      }
    }
    el.scanLayer.innerHTML = html;
    syncMarks3D();
  }

  function renderTurnPanel(s, interact) {
    if (s.phase === 'setup' && s.mode === 'online' && s.real[s.setupPlayer].length) {
      el.turnWho.innerHTML = `<span class="who p${s.setupPlayer}">${playerName(s.setupPlayer)}</span>준비 완료`;
      apBar.show(null);
      el.actions.innerHTML = `<p class="panel-note"><span class="thinking"><i></i><i></i><i></i></span>상대가 말 배치와 본체, 함정 지정을 마치기를 기다리는 중입니다.</p>`;
      return;
    }
    if (s.phase === 'setup') {
      el.turnWho.innerHTML = `<span class="who p${s.setupPlayer}">${playerName(s.setupPlayer)}</span>${ui.setupStep === 'trap' ? '함정 지정' : '본체 지정'}`;
      apBar.show(null);
      if (ui.setupStep === 'place') {
        el.turnWho.innerHTML = `<span class="who p${s.setupPlayer}">${playerName(s.setupPlayer)}</span>말 배치`;
        const off = V_().locked ? 'disabled' : '';
        el.actions.innerHTML = `<div class="real-pick">
            <p class="real-msg place-tip"><i>${ICONS.move()}</i><span>내 말을 마우스로 끌어서 원하는 칸에 놓으세요.<br>다른 내 말이 있는 칸에 놓으면 자리가 바뀝니다.</span></p>
            <button class="real-ok alt" data-act="setup-shuffle" ${off}>${ICONS.swapArrows()}<span>무작위 배치</span></button>
            <button class="real-ok" data-act="setup-done" ${off}>${ICONS.crown()}<span>배치 완료</span></button>
          </div>`;
        return;
      }
      // 본체 자리 2칸(왕관) 또는 함정 자리 2칸(쇠이빨) + 작은 금 확정 버튼
      const trap = ui.setupStep === 'trap';
      const [picks, need] = trap ? [ui.setupTraps, CONFIG.TRAPS] : [ui.setupPicks, CONFIG.REALS];
      const can = !V_().locked && picks.length === need;
      const slots = Array.from({ length: need }, (_, i) => `<span class="real-slot ${trap ? 'trap' : ''} ${picks[i] ? 'on' : ''}"><b>${picks[i] || '?'}</b></span>`).join('');
      const msg = trap
        ? can
          ? '함정은 움직일 수 없습니다. 상대가 처형하면 상대의 본체 하나가 함께 사라집니다.'
          : `함정으로 쓸 내 말 ${need}개를 판에서 누르세요. 한 번 정하면 그 자리에서 움직이지 못합니다.`
        : can
          ? '준비 완료! 상대에게는 보이지 않습니다.'
          : `본체로 쓸 내 말 ${need}개를 판에서 누르세요`;
      el.actions.innerHTML = `<div class="real-pick">
          <div class="real-slots">${slots}</div>
          <p class="real-msg">${msg}</p>
          <button class="real-ok" id="confirmSetup" ${can ? '' : 'disabled'}>${trap ? ICONS.trap() : ICONS.crown()}<span>${trap ? '함정 확정' : '본체 확정'}</span></button>
        </div>`;
      return;
    }
    if (s.phase === 'over') {
      el.turnWho.innerHTML = `<span class="who p${s.winner}">${playerName(s.winner)}</span>승리`;
      apBar.show(null);
      el.actions.innerHTML = `<button class="btn primary block" data-act="restart">${ctl.match()?.kind === 'ranked' ? '새 상대 찾기' : '다시 하기'}</button><button class="btn block" data-act="menu">홈으로</button>`;
      return;
    }
    const aiTurn = (s.mode === 'ai' && s.current === 1) || (s.mode === 'online' && s.current !== ctl.me());
    const me = s.current;
    if (s.phase === 'order') {
      el.turnWho.innerHTML = `<span class="who p${me}">${playerName(me)}</span>레드 - 배치 순서 선택`;
      apBar.show(null);
      el.actions.innerHTML = interact
        ? `<p class="panel-note">동전 던지기에서 ${playerName(s.blue)}가 블루(선공)가 되었습니다. 레드인 당신이 공용 원판에 누가 먼저 구슬을 놓을지 정하세요.</p>
           <button class="btn primary block" data-order="${me}">내가 먼저 배치</button>
           <button class="btn block" data-order="${1 - me}">상대가 먼저 배치</button>`
        : `<p class="panel-note">${playerName(me)}(레드)가 배치 순서를 정하는 중입니다.</p>`;
      return;
    }
    if (s.phase === 'placement') {
      el.turnWho.innerHTML = `<span class="who p${me}">${playerName(me)}</span>${aiTurn ? (s.mode === 'online' ? '상대 장착 중' : '컴퓨터 장착 중') : '구슬 장착'}`;
      apBar.show(null);
      el.ap.innerHTML = `<span class="pip on p${me}">남은 ${s.cards[me].hand.length}개</span>`;
      el.actions.innerHTML = `<p class="panel-note">보유 구슬 ${CONFIG.HAND_START}개를 번갈아 1개씩 공용 원판에 놓습니다. 칸의 숫자는 12시에 도착하는 턴, 색은 그 턴에 구슬을 쓰게 될 플레이어입니다. 후공이 먼저 놓고, 배치가 끝나면 ${playerName(s.blue)}(선공)부터 시작합니다.</p>`;
      return;
    }
    el.turnWho.innerHTML = `<span class="who p${me}">${playerName(me)}</span>${aiTurn ? (s.mode === 'online' ? '상대 차례' : '컴퓨터 차례') : '차례'}`;
    apBar.show({ key: `${s.turn}|${me}`, n: s.ap, max: CONFIG.AP_PER_TURN, tail: `<span class="pip ${s.armed ? 'on' : ''} p${me}">발동</span>` });
    const armed = s.armed && interact ? s.armed : null;
    const opts = interact ? executeOptions(s) : [];
    const noAp = s.ap <= 0;
    // 비용 배지: AP 보석 n개, 0이면 '무료'
    const cost = (n) =>
      n ? `<span class="gb-cost">${'<i class="gb-gem"></i>'.repeat(n)}</span>` : '<span class="gb-cost free">무료</span>';
    const art3d = (kind) => `<i class="gb-3d ${kind}"></i>`;
    // 큼직한 게임 버튼 (색 / 아이콘 / 이름 / 짧은 상태 / 비용)
    const tile = (attr, color, icon, label, sub, n, enabled, active = false) =>
      `<button class="gbtn ${color} ${active ? 'active' : ''}" ${attr} ${enabled ? '' : 'disabled'}>
        ${n === null ? '' : cost(n)}<span class="gb-ic">${icon}</span><b>${label}</b><small>${sub}</small>
      </button>`;
    const playable = armed && cardPlayable(s, me, armed.type);
    const marching = armed && ui.tool === 'card' && ui.card?.type === 'march' ? (ui.card.data.moves || []).length : 0;
    const hero = marching
      ? `<button class="gbtn hero live" data-act="march-go" style="${orbStyle('march')}">
          <span class="gb-orb">${CARD_ICON.march}</span>
          <span class="gb-hero-text"><small>${CARD_DEFS.march.name} ${marching}/${CONFIG.MARCH_UNITS}</small><b>출발</b><em>${ui.card.data.moves.map((m) => m.id).join(', ')}만 옮기고 끝내기</em></span>
          ${cost(0)}
        </button>`
      : armed && ui.tool === 'card'
      ? `<button class="gbtn hero cancel" data-act="cancel" style="${orbStyle(armed.type)}">
          <span class="gb-orb">${CARD_ICON[armed.type]}<i>${ICONS.close()}</i></span>
          <span class="gb-hero-text"><small>${CARD_DEFS[armed.type].name}</small><b>사용 취소</b><em>구슬은 남습니다</em></span>
          <kbd>Esc</kbd>
        </button>`
      : armed
      ? `<button class="gbtn hero ${playable ? 'live' : ''}" data-act="use" style="${orbStyle(armed.type)}">
          <span class="gb-orb">${CARD_ICON[armed.type]}</span>
          <span class="gb-hero-text"><small>12시 구슬</small><b>${CARD_DEFS[armed.type].name}</b><em>${playable ? '눌러서 사용' : '쓸 대상 없음'}</em></span>
          ${cost(0)}
        </button>`
      : `<button class="gbtn hero empty" data-act="use" disabled>
          <span class="gb-orb none"></span>
          <span class="gb-hero-text"><small>12시 구슬</small><b>${s.armed ? CARD_DEFS[s.armed.type].name : '비어 있음'}</b><em>${s.armed ? '상대가 사용 중' : '이번 턴은 쉽니다'}</em></span>
        </button>`;
    const left = s.execLeft[me];
    const execSub = !left
      ? '기회 없음'
      : s.executedThisTurn
        ? '이번 턴 사용함'
        : `${opts.length ? `${executeTargets(s).length}명 가능 / 기회 ${left}` : '맞닿은 상대 없음'}`;
    const drawSub = s.cards[me].hand.length >= CONFIG.HAND_MAX ? '보유 최대' : '주머니에서 1개';
    el.actions.innerHTML =
      hero +
      `<div class="gb-grid">` +
      tile('data-act="execute"', 'red', art3d('blade'), '처형', execSub, 0, opts.length > 0, interact && ui.tool === 'execute') +
      tile('data-act="draw"', 'blue', art3d('orb'), '구슬 뽑기', s.ap < CONFIG.DRAW_AP ? `AP ${CONFIG.DRAW_AP} 필요` : drawSub, CONFIG.DRAW_AP, interact && canDraw(s)) +
      `</div>` +
      tile('data-act="memo"', 'slate', art3d('memo-mark'), '메모', '상대 말 표시', null, isPlayer(V_().viewer), ui.memoMode) +
      `<p class="gb-tip"><span>내 말을 누르고 옆 칸을 누르면 1칸 이동 (1 AP)</span> <span>보유 구슬을 원판 칸에 끌어다 놓기 (${CONFIG.LOAD_AP} AP)</span> <span>주머니에 끌어다 놓으면 버리기 (AP 없음)</span></p>` +
      `<button class="btn primary block" data-act="end" ${interact ? '' : 'disabled'}>턴 종료</button>`;
  }

  /** 보유 구슬을 끌어다 놓을 수 있는 원판 칸: 배치 단계 = 빈 칸, 본 게임 = 12시 외 모든 칸(교체) */
  function canDropOn(s, i) {
    const ok = s.phase === 'placement' ? !s.wheel[i] : canLoad(s) && i !== 0;
    if (!ok) return false;
    // 같은 구슬은 원판에 최대 WHEEL_SAME_MAX 개: 고른(끌고 있는) 구슬 기준으로 막는다
    const uid = (ui.pending && ui.pending.uid) || ui.drag;
    const card = uid && s.cards[s.current].hand.find((c) => c.uid === uid);
    return !card || canPutType(s, s.current, card.type, i);
  }
  /** 고른(끌고 있는) 구슬이 같은 구슬 한도에 걸려 이 칸에 놓을 수 없으면 그 구슬의 종류. 칸을 정하지 않으면 놓을 칸이 하나도 없을 때 */
  function tooMany(s, i = null) {
    const uid = (ui.pending && ui.pending.uid) || ui.drag;
    const card = uid && s.cards[s.current].hand.find((c) => c.uid === uid);
    if (!card) return null;
    if (i === null) return (s.phase === 'play' && !canLoad(s)) || s.wheel.some((_, k) => canDropOn(s, k)) ? null : card.type;
    const open = s.phase === 'placement' ? !s.wheel[i] : canLoad(s) && i !== 0;
    return open && !canDropOn(s, i) ? card.type : null;
  }
  /** 왜 놓을 수 없는지 알린다. 원판에 이미 놓인 같은 구슬들이 붉게 빛난다 */
  function explainMany(type) {
    const n = CONFIG.WHEEL_SAME_MAX;
    toast(`원판에는 같은 구슬을 ${n}개까지만 놓을 수 있습니다. ${CARD_DEFS[type].name} 구슬이 이미 ${n}개 있습니다`, 'warn');
    sfx('error');
    const slots = el.dock.querySelectorAll('.slot[data-slot]');
    if (w3) return w3.flash(S_().wheel.flatMap((x, i) => (x && x.card.type === type ? [i] : [])));
    S_().wheel.forEach((x, i) => x && x.card.type === type && slots[i]?.animate({ boxShadow: ['0 0 0 3px #ff6a5e, 0 0 26px 9px rgba(255, 50, 44, 0.9), inset 0 0 20px rgba(255, 60, 50, 0.8)', '0 0 0 1px rgba(255, 90, 80, 0.2), 0 0 6px 1px rgba(255, 50, 44, 0.1), inset 0 0 0 transparent'] }, { duration: 620, iterations: 3, easing: 'ease-out' }));
  }

  function renderTray(s, vw, interact) {
    pouch.ready(interact && canDraw(s), interact && s.phase === 'play' && s.cards[s.current].hand.length >= CONFIG.HAND_MAX);
    if (s.phase === 'setup') {
      const k = 'empty|setup';
      if (ui.trayKey === k) return;
      ui.trayKey = k;
      el.tray.innerHTML = `<span class="tray-label">보유 구슬</span><div class="hand-wrap"><div class="hand">${'<i class="hand-sock" aria-hidden="true"></i>'.repeat(CONFIG.HAND_MAX)}</div></div>`;
      pouch.count(Object.values(CONFIG.DECK).reduce((a, b) => a + b, 0));
      return;
    }
    const owner = isPlayer(vw) ? vw : vw === 'all' ? meOf(s) : null;
    const pc = owner === null ? null : s.cards[owner];
    const myTurn = interact && s.current === owner;
    const placing = s.phase === 'placement';
    const loadable = myTurn && (placing || canLoad(s));
    const items = pc
      ? pc.hand.map((c) => ({ c, playable: loadable, grab: loadable || (myTurn && s.phase === 'play'), sel: !!ui.pending && ui.pending.uid === c.uid }))
      : [];
    if (pc) pouch.count(pc.deck.length);
    const k = JSON.stringify([owner, s.phase, ui.arriving, items.map((i) => [i.c.uid, i.c.type, i.playable, i.grab, i.sel])]);
    if (ui.trayKey === k) return;
    ui.trayKey = k;
    const handHTML = pc
      ? `<div class="hand-wrap">
        <div class="hand">${
          items.length
            ? items
                .map(
                  ({ c, playable, grab, sel }) => `
          <button class="card ${sel ? 'selected' : ''} ${playable ? '' : 'locked'} ${ui.arriving === c.uid ? 'arriving' : ''}" style="${orbStyle(c.type)}" data-card="${c.uid}" data-type="${c.type}" ${grab ? 'draggable="true"' : ''} ${playable ? '' : 'aria-disabled="true"'}>
            <span class="face"><span class="card-art">${CARD_ICON[c.type]}</span>
            <span class="cname">${CARD_DEFS[c.type].name}</span></span>
            <span class="pop"><b>${CARD_DEFS[c.type].name}</b>${CARD_DEFS[c.type].desc}</span>
          </button>`,
                )
                .join('') + '<i class="hand-sock" aria-hidden="true"></i>'.repeat(Math.max(0, CONFIG.HAND_MAX - items.length))
            : '<i class="hand-sock" aria-hidden="true"></i>'.repeat(CONFIG.HAND_MAX)
        }</div>
      </div>`
      : '<p class="tray-empty">보유 구슬은 차례인 플레이어에게만 보입니다.</p>';
    el.tray.innerHTML = `<span class="tray-label">보유 구슬</span>${handHTML}`;
  }

  /**
   * 보드 옆 큰 공용 원판 + 12시 구슬.
   * 원판 DOM 은 한 번만 만들고 갱신만 한다. 구슬 토큰은 구슬 uid 별로 유지되며
   * 각도(--a)가 CSS 로 전환되어 원을 따라 미끄러진다 (회전 / 배치 바꾸기).
   * 교체로 빠진 구슬은 보유 구슬 쪽으로 빠져나가고, 새 구슬은 튀어나오며 들어온다.
   */
  function renderDock(s, vw, interact) {
    if (!el.dock.querySelector('.wheel')) buildDock();
    const owner = isPlayer(vw) ? vw : vw === 'all' ? meOf(s) : null;
    const myTurn = interact && s.current === owner;
    const picking = myTurn && (ui.tool === 'slot' || !!ui.drag);
    const swapping = false;
    updateWheel(s, picking, swapping);

    el.dock.querySelector('.dock-head small').textContent =
      s.phase === 'setup' ? '본체와 함정을 정한 뒤 구슬을 장착합니다' : s.phase === 'play' ? '구슬은 원판에 남습니다 - 보유 구슬을 놓으면 교체' : '번갈아 1개씩 장착';
  }

  function buildDock() {
    const sockets = Array.from(
      { length: CONFIG.WHEEL_SLOTS },
      (_, i) => `<button class="slot socket" data-slot="${i}" style="--a:${i * STEP_DEG}deg"></button>`,
    ).join('');
    const badges = Array.from({ length: CONFIG.WHEEL_SLOTS }, (_, i) => `<span class="wbadge" style="--a:${i * STEP_DEG}deg"></span>`).join('');
    const rivets = Array.from({ length: 12 }, (_, i) => `<i style="--a:${i * 30 + 15}deg"></i>`).join('');
    el.dock.innerHTML = `
      <div class="dock-head"><b>공용 원판</b><small></small></div>
      <div class="dock-row">
      <div class="wheel shared big on3d">
        <div class="wheel-spin">
          <div class="wheel-frame"><div class="rivets">${rivets}</div></div>
          <div class="sockets">${sockets}</div>
          <div class="tokens"></div>
        </div>
        <div class="badges">${badges}</div>
        <div class="wheel-hub"><b></b><small></small></div>
        <div class="trigger-plaque">발동</div>
        <div class="wheel-spikes" aria-hidden="true"><i class="e"></i><i class="s"></i><i class="w"></i></div>
        <svg class="spin-arrow" viewBox="0 0 100 100" aria-hidden="true">
          <path d="M18 30 A44 44 0 0 1 72 12" />
          <path class="head" d="M64 4 L80 13 L64 22 Z" />
        </svg>
      </div>
      <div class="hand-slot"></div>
      </div>
      <div class="pouch-slot"></div>`;
    ui.tokens = new Map();
    ui.seating = new Set();
    deskAt = '';
    pouch.mount(el.dock.querySelector('.pouch-slot'));
    placeTray();
  }

  /** 가장 가까운 같은 방향 각도로 (회전이 원을 반대로 도는 일이 없도록) */
  const nearAngle = (prev, base) => prev + ((((base - prev) % 360) + 540) % 360) - 180;

  function updateWheel(s, picking, swapping) {
    const wheel = el.dock.querySelector('.wheel');
    const play = s.phase === 'play';
    wheel.classList.toggle('live', play && !!s.armed);
    wheel.querySelector('.wheel-hub b').textContent = play ? s.turn : wheelCount(s);
    wheel.querySelector('.wheel-hub small').textContent = play ? '턴' : `/${CONFIG.WHEEL_SLOTS}`;
    wheel.querySelector('.trigger-plaque').classList.toggle('on', play && !!s.armed);
    // 원판 그림 + 칸 + 구슬이 함께 돈다 (턴마다 한 칸)
    const spin = wheel.querySelector('.wheel-spin');
    // 구슬을 끼우며 차례가 넘어가면, 자물쇠가 잠긴 뒤에 원판이 돈다
    const fresh = s.wheel.filter((x) => x && !ui.tokens.has(x.card.uid)).length;
    const hold = fresh === 1 && socketFx.ready() && !calm() ? `${SEAT.lock + 60}ms` : '';
    spin.style.transitionDelay = hold;
    spin.style.setProperty('--hold', hold || '0s'); // 12시로 갈 구슬도 원판이 돌기 시작한 뒤에 빛난다
    spin.style.setProperty('--spin', `${spinCount(s) * STEP_DEG}deg`);

    // 칸(소켓): 클릭/드롭 대상, 받는 플레이어 색
    const sockets = wheel.querySelectorAll('.socket');
    const badges = wheel.querySelectorAll('.wbadge');
    s.wheel.forEach((slot, i) => {
      const to = receiverOf(s, i);
      const now = play && i === 0;
      const name = slot ? CARD_DEFS[slot.card.type].name : '빈 칸';
      const sk = sockets[i];
      setVars(sk, holeVars(holeOf(s, i)));
      sk.className = [
        'slot socket',
        slot ? 'loaded' : 'empty',
        now ? 'now' : '',
        now && s.armed ? 'live' : '',
        picking && canDropOn(s, i) ? 'pickable' : '',
        swapping && i !== 0 ? 'swappable' : '',
        ui.swapA === i ? 'swap-pick' : '',
      ].join(' ');
      sk.title = now
        ? `${name} - 지금 발동, ${playerName(to)}가 사용 (${CONFIG.WHEEL_SLOTS}턴 뒤 다시 도착)`
        : `${name} - ${fireDelay(i)}턴 뒤 발동, ${playerName(to)}가 사용`;
      const b = badges[i];
      b.className = `wbadge ${now ? 'hide' : ''}`;
      b.textContent = fireDelay(i);
    });

    // 구슬 토큰: uid 별로 유지. 각 구슬은 그림의 구멍 하나에 꽂혀 있고, 원판과 함께 돈다.
    // 회전 때는 구멍이 그대로라 원판만 돌고, 교체/배치 바꾸기 때만 다른 구멍으로 옮겨 간다.
    const layer = wheel.querySelector('.tokens');
    const seen = new Set();
    s.wheel.forEach((slot, i) => {
      if (!slot) return;
      const { uid, type } = slot.card;
      seen.add(uid);
      const h = holeOf(s, i);
      let t = ui.tokens.get(uid);
      if (!t) {
        const node = document.createElement('div');
        node.className = 'wtoken entering';
        node.style.cssText += ';' + orbStyle(type);
        setVars(node, holeVars(h, ORB_FILL));
        node.innerHTML = `<span class="gem">${CARD_ICON[type]}</span><span class="sname">${CARD_DEFS[type].name}</span>`;
        layer.appendChild(node);
        setTimeout(() => node.classList.remove('entering'), 600);
        t = { node, hole: h };
        ui.tokens.set(uid, t);
      } else if (t.hole !== h) {
        t.hole = h;
        setVars(t.node, holeVars(h, ORB_FILL));
      }
      t.node.classList.toggle('now', play && i === 0);
      t.node.classList.toggle('live', play && i === 0 && !!s.armed);
    });
    for (const [uid, t] of ui.tokens) {
      if (seen.has(uid)) continue;
      ui.tokens.delete(uid);
      t.node.classList.add('leaving');
      setTimeout(() => t.node.remove(), 550);
    }
    syncWheel(false, hold ? SEAT.lock + 60 : 0);
  }

  /** 고르는 중에는 언제나 보이는 취소 단추 (Esc, 판에서 오른쪽 누르기와 같다) */
  const CANCEL = `<button class="hint-x" data-act="cancel" title="취소 (Esc 또는 오른쪽 누르기)">${ICONS.close()}<span>취소</span></button>`;
  function renderHint(s, interact) {
    let h = '';
    const st = run()?.now();
    if (st && s.phase === 'play') {
      h = interact || s.current === 0 ? todoHTML(st) + (ui.tool === 'move' ? '' : CANCEL) : '<span class="thinking"><i></i><i></i><i></i></span>상대 차례입니다. 어떻게 두는지 지켜보세요';
    } else if (run()?.done) {
      h = '<b>완료</b>잘했습니다!';
    } else if (s.phase === 'setup') {
      h = V_().locked
        ? ''
        : ui.setupStep === 'place'
          ? `<b>말 배치</b>${playerName(s.setupPlayer)}, 내 말 ${s.units.length / 2}개를 끌어서 진영(내 쪽 4줄) 안에 원하는 대로 놓으세요.`
          : ui.setupStep === 'trap'
            ? `<b>함정 지정</b>함정으로 쓸 말 ${CONFIG.TRAPS}개를 고르세요. 상대가 함정을 처형하면 상대의 본체 하나가 사라집니다.`
          : `<b>본체 지정</b>${playerName(s.setupPlayer)}, 본체로 쓸 말 ${CONFIG.REALS}개를 고르세요. 상대에게는 보이지 않습니다.`;
    } else if (s.phase === 'over') {
      h = ''; // 판 위의 왕관 명패가 말해 준다 (맨 윗줄 명패를 가리지 않게 띠도 감춘다)
    } else if (!interact) {
      h =
        s.mode === 'ai' && s.current === 1
          ? '<span class="thinking"><i></i><i></i><i></i></span>컴퓨터가 수를 읽는 중'
          : s.mode === 'online' && ['order', 'placement', 'play'].includes(s.phase) && s.current !== ctl.me()
            ? '<span class="thinking"><i></i><i></i><i></i></span>상대 차례입니다'
            : '';
    } else if (s.phase === 'order') {
      h = `<b>배치 순서</b>아래 패널에서 누가 먼저 원판에 구슬을 놓을지 고르세요.`;
    } else if (s.phase === 'placement') {
      h = ui.pending
        ? `<b>${CARD_DEFS[ui.pending.type].name}</b>놓을 원판 빈 칸을 고르세요.${CANCEL}`
        : '<b>배치</b>보유 구슬 1개를 원판 빈 칸에 끌어다 놓으세요. 칸 색 = 그 구슬을 쓸 사람.';
    } else if (ui.memoMode) {
      h = '메모 모드 - 상대 말을 누를 때마다 X, ?, ! 순으로 바뀝니다.';
    } else if (ui.tool === 'slot') {
      h = `<b>${CARD_DEFS[ui.pending.type].name}</b>놓을 원판 칸을 고르세요. 구슬이 있는 칸이면 교체되고 빠진 구슬은 내 주머니로 들어갑니다 (12시 칸 제외).${CANCEL}`;
    } else if (ui.tool === 'card') {
      const def = CARD_DEFS[ui.card.type];
      const d = ui.card.data;
      const step = d.unit || d.a || d.cell ? 1 : 0;
      const left = ui.card.type === 'march' && d.moves?.length && CONFIG.MARCH_UNITS - d.moves.length;
      h = `<b>${def.name}</b>${left && !d.unit ? `${left}개까지 더 옮길 수 있습니다. 그만 옮기려면 아래 출발을 누르세요` : def.steps[Math.min(step, def.steps.length - 1)]}`;
      if (ui.card.type === 'scan') h += ` (${(d.ids || []).length}/${scanCount(s, s.current)})`;
      if (ui.card.type === 'lineScan')
        h += `<span class="seg">${AXES.map(([a, label]) => `<button class="${ui.lineAxis === a ? 'on' : ''}" data-axis="${a}">${label}</button>`).join('')}</span>`;
      h += CANCEL;
    } else if (ui.tool === 'execute') {
      h = ui.selected ? `<b>처형</b>${ui.selected}가 공격할 상대 말을 고르세요.` : '<b>처형</b>공격할 내 말을 고르세요.';
      h += CANCEL;
    } else if (s.armed && !ui.selected) {
      h = `<b>${CARD_DEFS[s.armed.type].name}</b>12시 구슬의 능력을 쓸 수 있습니다. 아래 금색 버튼을 누르세요. 구슬은 원판에 남습니다.`;
    } else if (s.ap <= 0) {
      h = executeOptions(s).length
        ? `AP를 모두 썼습니다. 처형(AP 없음, 기회 ${s.execLeft[s.current]}번 남음)을 하거나 턴을 종료하세요.`
        : '이번 턴에 할 수 있는 일을 모두 마쳤습니다.';
    } else if (canExecuteNow(s) && executeOptions(s).length && !ui.selected) {
      h = `<b>처형 가능</b>내 말과 맞닿은 상대 말이 있습니다. 빨간 처형 버튼 또는 내 말 -> 상대 말 (AP 없음, 기회 ${s.execLeft[s.current]}번 남음).`;
    } else {
      h = ui.selected && isTrap(s, s.current, ui.selected)
        ? `<b>함정</b>${ui.selected}${josa(ui.selected, '은/는')} 움직일 수 없습니다. 대신 상대가 처형하면 상대의 본체 하나가 사라집니다.`
        : ui.selected
        ? `${ui.selected} 선택됨 - 빛나는 칸을 눌러 1칸 이동 (1 AP).`
        : `AP ${s.ap}: 말 1칸 이동 1 / 구슬 뽑기 ${CONFIG.DRAW_AP} / 원판에 구슬 놓기 ${CONFIG.LOAD_AP}.`;
    }
    el.hint.innerHTML = h;
    el.hint.classList.toggle('bare', s.phase === 'over');
  }

  function renderLog(s, vw) {
    const k = `${s.log.length}|${vw}|${s.phase}|${s.turn}`;
    if (ui.logKey === k) return;
    ui.logKey = k;
    const last = s.log.length ? s.log[s.log.length - 1].id : -1;
    el.log.innerHTML = recordHTML(s, { me: meOf(s), vw, seen: ui.logSeen, fmt: fmtText });
    ui.logSeen = last;
    el.log.scrollTop = el.log.scrollHeight;
    markLog();
  }
  // -- 전투 기록 열고 닫기 (이 기기에 저장). 닫혀 있는 동안 새 기록이 생기면 표찰이 빛난다 --
  let logOpen = localStorage.getItem('fs-log') !== '0';
  let logRead = 0; // 닫을 때까지 본 기록의 수
  const markLog = () => {
    const n = S_()?.log.length || 0;
    if (logOpen) logRead = n;
    el.logTab.classList.toggle('fresh', n > logRead);
  };
  function openLog(open) {
    logOpen = open;
    localStorage.setItem('fs-log', open ? '1' : '0');
    el.game.classList.toggle('log-closed', !open);
    hideOrbInfo();
    markLog();
    sfx('select');
  }
  el.game.classList.toggle('log-closed', !logOpen);
  el.game.addEventListener('click', (e) => {
    const b = e.target.closest('[data-log-toggle]');
    if (b) openLog(!logOpen), b.blur();
  });
  const nameOf = (s, p) => whoName(s, meOf(s), p);
  // -- 이펙트 ---------------------------------
  function playFx(evs) {
    const vw = viewer();
    const s = S_();
    playFxEvents(evs, vw, s, () => {});
  }

  /** 이벤트별 효과음 */
  const EVENT_SFX = {
    move: 'move',
    rotate: 'rotate',
    arm: 'trigger',
    scan: 'scan',
    swap: 'whoosh',
    card: 'use',
  };

  function playFxEvents(evs, vw, s, markSpun) {
    let spun = false;
    const seats = socketFx.ready() && evs.some((e) => ['load', 'place'].includes(e.type));
    const me = meOf(s);
    const foeName = s.mode === 'ai' ? '컴퓨터' : '상대';
    const fin = sceneReady() && evs.some((e) => e.type === 'gameOver') ? finaleSpec(s, evs, me, seat, foeName) : null;
    // 마지막 기회로 본체 하나를 쓰러뜨렸지만(또는 함정에 걸려) 기회가 떨어져 진 판: 그 처형을 먼저 보여 주고 마지막 장면으로 간다
    const last = fin && !fin.kill && prefOn('cutin') ? evs.find((e) => isSlain(e) || isSprung(e)) : null;
    if (fin && !last) cutin({ fin, spec: fin.spec });
    spendAp(s, evs);
    for (const [n, ev] of evs.entries()) {
      if (fin && ev !== last && ['execute', 'gameOver'].includes(ev.type)) continue; // 마지막 처형은 장면이 보여 준다
      // 구슬 능력: 3D 판에서는 누가 쓰든 카메라가 날아가는 장면으로, 상대가 쓰면 그 앞에 큰 카드를 먼저
      const skill = prefOn('cutin') && isSkill(ev);
      const foe = s.mode === 'hotseat' || ev.player !== vw;
      const spec = skill && sceneReady() ? sceneSpec(s, ev, vw, seat(ev.player)) : null;
      const big = skill && (foe || !!spec);
      if (big) {
        const name = CARD_DEFS[ev.card].name;
        const job = { ev, spec, card: foe, text: spec && sceneText(s, ev, vw, s.mode === 'ai' ? '컴퓨터' : '상대', josa) };
        if (spec && vw === ev.player && ev.type === 'scan') job.after = () => toast(`${name} - ${infoText(ev.card, ev.result)}`, 'good');
        cutin(job);
        if (spec) continue; // 결과와 빛은 장면이 보여 준다
      }
      // 함정을 처형했다: 이빨이 맞물리고, 처형한 사람의 본체가 함께 사라지는 장면. 본체를 처형했다: 베고 지나간 등 뒤에서 산산조각 나는 장면
      const strike = prefOn('cutin') && sceneReady() ? (isSprung(ev) ? 'sprung' : isSlain(ev) ? 'slain' : '') : '';
      const shot = strike === 'sprung' ? sprungSpec(s, ev, seat(ev.player)) : strike ? slaySpec(s, ev, vw, seat(ev.player)) : null;
      if (shot) {
        const loser = strike === 'sprung' ? ev.player : 1 - ev.player; // 본체를 잃은 쪽
        cutin({ ev, spec: shot, strike, text: (strike === 'sprung' ? sprungText : slayText)(ev, vw, foeName, josa), after: () => pulse(el.plates[loser], 'gain', 900) });
        continue;
      }
      if (ev.type === 'execute') sfx(ev.hit ? 'hit' : 'miss');
      else if (EVENT_SFX[ev.type] && !big) {
        // 구슬을 끼우고 바로 도는 원판의 소리는 자물쇠가 잠긴 뒤에 낸다
        const after = seats && ['rotate', 'arm'].includes(ev.type) ? SEAT.lock + 60 : 0;
        if (after) setTimeout(() => sfx(EVENT_SFX[ev.type]), after);
        else sfx(EVENT_SFX[ev.type]);
      } // 컷인이 뜨면 컷인 소리로 대신한다
      switch (ev.type) {
        case 'scan': {
          const tmp = document.createElement('div');
          tmp.innerHTML =
            ev.kind === 'line'
              ? lineBox(`scan-flash p${ev.player}`, ev.axis, ev.index)
              : ev.kind === 'cells'
                ? ev.cells.map(([r, c]) => box(`scan-flash p${ev.player}`, r, c)).join('')
                : ev.ids
                    .map((id) => getUnit(s, id))
                    .filter((u) => u && u.alive)
                    .map((u) => box(`scan-flash p${ev.player}`, u.r, u.c))
                    .join('');
          for (const node of [...tmp.children]) {
            if (b3) {
              b3.burst(+node.style.getPropertyValue('--r'), +node.style.getPropertyValue('--c'), 1, seat(ev.player));
              continue;
            }
            el.board.appendChild(node);
            setTimeout(() => node.remove(), 1000);
          }
          if (ev.card === 'compare') linkFx(ev.params.a, ev.params.b, `link p${ev.player}`);
          const name = CARD_DEFS[ev.card].name;
          if (vw === ev.player) toast(`${name} - ${infoText(ev.card, ev.result)}`, 'good');
          else if (!big) toast(`${playerName(ev.player)} - ${name}`);
          break;
        }
        case 'execute':
          linkFx(ev.attacker, ev.target, 'link strike');
          burst3D(ev.target, 0, ev.player);
          if (ev.hit) {
            toast(`${ev.target}${josa(ev.target, '은/는')} 본체였습니다 - 남은 본체 ${ev.left}기`, 'warn');
            pulse(el.plates[1 - ev.player], 'gain', 900);
          }
          else if (isSprung(ev)) {
            toast(`${ev.target}${josa(ev.target, '은/는')} 함정이었습니다 - ${vw === ev.player ? '내' : playerName(ev.player)} 본체 ${ev.lost}도 사라짐`, 'warn');
            pulse(el.plates[ev.player], 'gain', 900);
          } else toast(`${ev.target}는 분신 - 처형 기회 ${ev.chances}번 남음`, ev.chances <= 2 ? 'warn' : '');
          break;
        case 'arm':
          toast(
            vw === ev.player
              ? `12시 도착 - ${CARD_DEFS[ev.card].name}. 이번 턴에 사용하세요`
              : `12시 도착 - ${playerName(ev.player)}가 ${CARD_DEFS[ev.card].name} 사용 가능`,
            vw === ev.player ? 'good' : '',
          );
          break;
        case 'rotate':
          ui.spin = Date.now();
          spun = true;
          break;
        case 'load':
        case 'place': {
          // 끼우자마자 차례가 넘어가면 판은 이미 한 칸 돌아 있다: 끼운 구슬이 지금 몇 번 칸에 있는지
          const slot = (ev.slot + evs.slice(n).filter((e) => e.type === 'rotate').length) % CONFIG.WHEEL_SLOTS;
          seatOrb(ev, vw, slot);
          if (vw !== ev.player)
            toast(
              ev.replaced
                ? `${playerName(ev.player)} 원판 교체 - ${CARD_DEFS[ev.replaced].name} 빼고 ${CARD_DEFS[ev.card].name} 넣음`
                : `${playerName(ev.player)} - ${CARD_DEFS[ev.card].name} 장착`,
              ev.replaced ? 'warn' : '',
            );
          else if (ev.replaced) {
            const from = el.dock.querySelector(`[data-slot="${slot}"]`);
            if (pouch.put({ type: ev.replaced, from })) el.dock.querySelectorAll('.wtoken.leaving').forEach((n) => n.remove()), w3?.clearGone();
            toast(`주머니로 돌아감 - ${CARD_DEFS[ev.replaced].name}`, 'good');
          }
          break;
        }
        case 'swap':
          linkFx(ev.a, ev.b, `link p${ev.player}`);
          burst3D(ev.a, 2, ev.player);
          burst3D(ev.b, 2, ev.player);
          if (vw !== ev.player && !big) toast(`${playerName(ev.player)} - ${ev.remote ? '원격 ' : ''}치환 ${ev.a}, ${ev.b}`, 'warn');
          break;
        case 'draw':
          if (vw !== ev.player) {
            toast(`${playerName(ev.player)} - 구슬 뽑기`);
            pouch.foe(el.plates[ev.player]);
          } else drawShow(s.cards[ev.player].hand.at(-1));
          break;
        case 'toss':
          if (vw !== ev.player) toast(`${playerName(ev.player)} - 보유 구슬 1개를 주머니로 되돌림`);
          else if (ui.tossed) {
            if (!pouch.put(ui.tossed)) sfx('pouch');
            toast(`주머니로 되돌림 - ${CARD_DEFS[ui.tossed.type].name}`, 'good');
          }
          ui.tossed = null;
          break;
        case 'order':
          toast(`${playerName(ev.first)}가 먼저 배치합니다`);
          break;
        case 'placed':
          toast(`배치 완료 - ${playerName(ev.player)} 선공`, 'good');
          break;
        case 'card':
          if (!big) cardFx(s, ev, vw);
          break;
      }
    }
    if (last) cutin({ fin, spec: fin.spec });
    if (spun) markSpun();
  }

  /** 이번 행동이 쓴 행동력만큼 보석이 깨지고, 기운이 쓴 곳(옮긴 말, 주머니, 원판 칸)으로 날아간다 */
  const AP_COST = { move: 1, draw: CONFIG.DRAW_AP, load: CONFIG.LOAD_AP };
  function spendAp(s, evs) {
    const n = evs.findIndex((e) => AP_COST[e.type] && s.phase !== 'setup');
    if (n < 0) return;
    const ev = evs[n];
    const later = evs.slice(n + 1);
    apBar.spend(AP_COST[ev.type], later.some((e) => e.type === 'turnStart'), () => {
      const box = (node, r) => {
        const b = node?.getBoundingClientRect();
        return b?.width ? { x: b.left + b.width / 2, y: b.top + b.height / 2, r: r || b.width / 2, flat: 1 } : null;
      };
      if (ev.type === 'move') {
        const o = b3 && el.tagLayer.getBoundingClientRect();
        if (!o) return null;
        const [x, y] = b3.point(...ev.to, 0.05);
        const [x2] = b3.point(ev.to[0], ev.to[1] + 1, 0.05);
        const r = Math.abs(x2 - x) * 0.6;
        // 확대해서 판 밖으로 나간 칸이면 날아갈 곳이 없다
        const at = { x: o.left + x, y: o.top + y, r, flat: 0.72 };
        return at.x > 0 && at.x < innerWidth && at.y > 0 && at.y < innerHeight ? at : null;
      }
      if (ev.type === 'draw') return ev.player === viewer() || s.mode === 'hotseat' ? box(el.dock.querySelector('.pouch')) : box(el.plates[ev.player], 34);
      const slot = (ev.slot + later.filter((e) => e.type === 'rotate').length) % CONFIG.WHEEL_SLOTS;
      return box(el.dock.querySelector(`[data-slot="${slot}"]`));
    });
  }

  const midOf = (node, r) => {
    const b = node.getBoundingClientRect();
    return { x: b.left + b.width / 2, y: b.top + b.height / 2, r: r || b.width / 2 };
  };
  /** 구슬이 날아와 원판 칸에 꽂힌다. 꽂힐 때까지 그 구슬은 감춰 둔다. at = 구슬이 지금 있는 칸 (원판이 돌면 장면도 따라 돈다) */
  function seatOrb(ev, vw, at) {
    const mine = vw === ev.player;
    const from = (mine && ui.from) || midOf(mine ? el.tray : el.plates[ev.player], 22);
    ui.from = null;
    const uid = S_().wheel[at]?.card.uid;
    const token = ui.tokens.get(uid)?.node;
    if (!token) return;
    const slot = () => {
      const i = S_()?.wheel.findIndex((x) => x?.card.uid === uid) ?? -1;
      return i < 0 ? null : el.dock.querySelector(`[data-slot="${i}"]`);
    };
    const land = () => {
      token.classList.remove('seating');
      ui.seating.delete(uid);
      if (w3 && el.dock.contains(token)) w3.orbs(S_().wheel.reduce((a, x, i) => ((a[holeOf(S_(), i)] = x && !ui.seating.has(x.card.uid) ? x.card.type : null), a), []), 0, false);
    };
    const shown = socketFx.play({ type: ev.card, from, slot, wheel: () => el.dock.querySelector('.wheel'), swap: !!ev.replaced, w3, land });
    if (!shown) return;
    token.classList.remove('entering');
    token.classList.add('seating');
    ui.seating.add(uid);
    // 날아오는 동안 그 칸은 비워 둔다
    if (w3) w3.orbs(S_().wheel.reduce((a, x, i) => ((a[holeOf(S_(), i)] = x && !ui.seating.has(x.card.uid) ? x.card.type : null), a), []), 0, false);
  }

  /** 뽑은 구슬이 주머니에서 솟아 보유 구슬 칸으로 날아간다. 도착할 때까지 그 칸은 빈 홈으로 둔다 */
  function drawShow(card) {
    if (!card) return;
    const at = () => el.tray.querySelector(`[data-card="${card.uid}"]`);
    ui.arriving = card.uid;
    at()?.classList.add('arriving');
    pouch.draw({
      type: card.type,
      name: CARD_DEFS[card.type].name,
      card: at,
      land() {
        if (ui.arriving === card.uid) ui.arriving = null;
        at()?.classList.remove('arriving');
      },
    });
  }

  function cardFx(s, ev, vw) {
    if (ev.player !== vw && CARD_DEFS[ev.card]) toast(`${playerName(ev.player)} - ${CARD_DEFS[ev.card].name}`);
  }

  function burst3D(id, kind, player) {
    const u = b3 && getUnit(S_(), id);
    if (u) b3.burst(u.r, u.c, kind, seat(player));
  }

  function linkFx(aId, bId, cls) {
    const s = S_();
    const a = getUnit(s, aId);
    const b = getUnit(s, bId);
    if (!a || !b) return;
    const line = document.createElementNS('http://www.w3.org/2000/svg', 'line');
    const [ax, ay] = hexCenter(a.r, a.c);
    const [bx, by] = hexCenter(b.r, b.c);
    line.setAttribute('x1', ax);
    line.setAttribute('y1', ay);
    line.setAttribute('x2', bx);
    line.setAttribute('y2', by);
    line.setAttribute('class', cls);
    el.fxSvg.appendChild(line);
    setTimeout(() => line.remove(), 900);
  }

  function pulse(node, cls, ms) {
    if (!node) return;
    node.classList.remove(cls);
    void node.offsetWidth;
    node.classList.add(cls);
    setTimeout(() => node.classList.remove(cls), ms);
  }

  function toast(text, kind = '') {
    if (kind === 'warn' && /없습니다|할 수 없/.test(text)) sfx('error');
    const t = document.createElement('div');
    t.className = `toast ${kind}`;
    t.textContent = text;
    el.toasts.appendChild(t);
    const ms = Math.max(2000, text.length * 85); // 긴 안내는 읽을 시간을 더 준다
    setTimeout(() => t.classList.add('out'), ms);
    setTimeout(() => t.remove(), ms + 400);
  }

  // -- 오버레이 -------------------------------
  function curtain(title, sub, player = null) {
    el.curtain.querySelector('h2').textContent = title;
    el.curtain.querySelector('p').textContent = sub;
    el.curtain.className = `overlay curtain ${player === null ? '' : 'p' + player}`;
    return new Promise((resolve) => {
      const done = () => {
        el.curtain.classList.add('hidden');
        el.curtain.removeEventListener('click', done);
        resolve();
      };
      el.curtain.addEventListener('click', done);
    });
  }

  /** 이 화면의 주인 플레이어: AI 대전은 P1, 온라인은 내 자리, 로컬 대전은 없음 */
  const meOf = (s) => (s.mode === 'ai' ? 0 : s.mode === 'online' ? ctl.me() : null);

  /** 앱 설치: 브라우저가 설치 창을 지원하면 바로 띄우고, 아니면 기기별 방법을 안내 */
  async function installApp() {
    const p = installPrompt;
    if (p) {
      installPrompt = null;
      p.prompt();
      const { outcome } = await p.userChoice;
      if (outcome === 'accepted') toast('설치했습니다 - 홈 화면이나 바탕화면에서 SHADOWS를 여세요', 'good');
      return;
    }
    const ios = /iphone|ipad|ipod/i.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);
    const body = ios
      ? 'Safari 아래쪽의 <b>공유</b> 버튼을 누르고 <b>홈 화면에 추가</b>를 고르세요. 홈 화면에 SHADOWS 아이콘이 생깁니다.'
      : '이 브라우저에서는 바로 설치 창을 띄울 수 없습니다.<br><b>PC (Chrome / Edge)</b>: 주소창 오른쪽의 <b>설치</b> 아이콘을 누르세요.<br><b>안드로이드 (Chrome)</b>: 오른쪽 위 메뉴에서 <b>앱 설치</b> 또는 <b>홈 화면에 추가</b>를 누르세요.<br>이미 설치했다면 홈 화면이나 바탕화면의 SHADOWS 아이콘으로 여세요.';
    modal('앱 설치', body, [{ label: '확인', cls: 'primary' }]);
  }
  function modal(title, body, buttons, keep = false) {
    el.modal.dataset.keep = keep ? '1' : ''; // 턴 시간이 끝나도 닫지 않는 창 (항복, 나가기)
    el.modal.querySelector('.alert').classList.remove('coin-toss', 'landed');
    el.modal.querySelector('.rr')?.remove();
    el.modal.querySelector('h3').textContent = title;
    el.modal.querySelector('p').innerHTML = body;
    const btns = el.modal.querySelector('.alert-btns');
    btns.innerHTML = '';
    for (const b of buttons) {
      const btn = document.createElement('button');
      btn.className = `btn ${b.cls || ''}`;
      btn.innerHTML = b.label;
      btn.onclick = () => {
        el.modal.classList.add('hidden');
        b.onClick?.();
      };
      btns.appendChild(btn);
    }
    el.modal.classList.remove('hidden');
  }

  /** 경쟁전 결과 칸을 결과 창에 넣고 진행도를 움직인다 */
  function showChange(change) {
    if (!change) return;
    const p = el.modal.querySelector('.alert p');
    p.insertAdjacentHTML('beforebegin', resultHTML(change));
    playResult(el.modal.querySelector('.alert'), change, sfx);
  }
  /** 상대나 내가 중간에 나간 경쟁전. old = 지난번에 창을 닫고 나간 판 */
  function forfeit(win, change, old = false) {
    sfx(win ? 'win' : 'lose');
    modal(win ? '승리' : '패배', old ? '지난 경쟁전을 끝내지 않고 나가 패배로 기록했습니다.' : win ? '상대가 경쟁전에서 나갔습니다.' : '인터넷 연결이 끊겨 패배로 기록했습니다.', old ? [{ label: '확인', cls: 'primary' }] : [{ label: '새 상대 찾기', cls: 'primary', onClick: () => ctl.restart() }, { label: '홈으로', onClick: () => ctl.toMenu() }]);
    el.modal.querySelector('.alert').className = `alert result ${win ? 'win' : 'lose'}`;
    showChange(change);
    home.render();
  }

  /** 판이 끝난 까닭을 보는 사람의 말로 */
  function endReason(s, me) {
    const foe = s.mode === 'ai' ? '컴퓨터' : '상대';
    const won = me === null || s.winner === me;
    if (s.winReason === 'surrender') return won ? `${foe}가 항복했습니다.` : '항복했습니다.';
    if (s.winReason === 'chances') return won ? `${foe}의 남은 처형 기회로는 내 본체를 모두 쓰러뜨릴 수 없습니다.` : `남은 처형 기회로는 ${foe}의 본체를 모두 쓰러뜨릴 수 없습니다.`;
    if (s.winReason === 'trap') return won ? `${foe}가 내 함정에 걸려 본체를 모두 잃었습니다.` : '함정에 걸려 내 본체를 모두 잃었습니다.';
    return won ? `${foe}의 본체 ${CONFIG.REALS}기를 모두 쓰러뜨렸습니다.` : `내 본체 ${CONFIG.REALS}기를 모두 잃었습니다.`;
  }
  let titled = false; // 이번 판의 승패를 큰 글씨로 이미 알렸는지
  function gameOver(change = null) {
    const s = S_();
    const me = meOf(s);
    const seenBy = me === null ? s.winner : me;
    const lost = s.winner !== seenBy;
    if (!titled) sfx(lost ? 'lose' : 'win');
    titled = false;
    duckMusic(1);
    // 양쪽의 본체가 누구였고 어떻게 되었는지
    const camp = (p) => {
      const chips = s.real[p].map((id) => {
        const u = getUnit(s, id);
        return `<i class="${u.alive ? 'hid' : 'dead'}"><b>${id}</b><small>${u.alive ? `${coordLabel(u.r, u.c)}에 생존` : u.sprung ? '함정에 잃음' : '처형됨'}</small></i>`;
      });
      const traps = !s.trap[p].length ? '' : `<small class="re-traps">${ICONS.trap()}함정 ${s.trap[p].map((id) => `<b class="${getUnit(s, id).alive ? '' : 'dead'}">${id}</b>`).join(' ')}</small>`;
      const mine = p === seenBy;
      return `<span class="re-camp ${mine ? 'me' : 'foe'}"><em>${mine ? '내' : s.mode === 'ai' ? '컴퓨터의' : '상대의'} 본체</em>${chips.join('')}${traps}</span>`;
    };
    modal(lost ? '패배' : '승리', `<span class="re-why">${endReason(s, seenBy)}</span><span class="re-camps">${camp(seenBy)}${camp(1 - seenBy)}</span>`, [
      { label: change ? '새 상대 찾기' : '다시 하기', cls: 'primary', onClick: () => ctl.restart() },
      { label: '보드 보기' },
      { label: '홈으로', onClick: () => ctl.toMenu() },
    ]);
    el.modal.querySelector('.alert').className = `alert result ${lost ? 'lose' : 'win'}`;
    showChange(change);
  }

  const plainAlert = () => (el.modal.querySelector('.alert').className = 'alert');

  function openSwap(a, b, onChoose, remote) {
    const [x, y] = [a, b].sort();
    plainAlert();
    modal(`${remote ? '원격 치환' : '치환'} - ${x}, ${y}`, '상대에게는 진짜와 가짜가 똑같이 보입니다. 두 말의 노출은 어느 쪽이든 해제됩니다.', [
      { label: '진짜로 바꾸기', cls: 'primary', onClick: () => onChoose(true) },
      { label: '바꾸는 척만 하기', onClick: () => onChoose(false) },
      { label: '취소', cls: 'ghost' },
    ]);
  }


  function openExecute(attacker, target) {
    if (refuse({ type: 'execute', attacker, target })) return;
    const s = S_();
    const left = s.execLeft[s.current];
    const realsLeft = CONFIG.REALS - realsLost(s, 1 - s.current);
    const spare = left - realsLeft; // 빗나가도 되는 횟수
    // 함정인지에 대해 모두가 아는 것: 충격파에 드러났거나, 움직인 적이 있거나
    const t = getUnit(s, target);
    const last = realsLost(s, s.current) === CONFIG.REALS - 1;
    const risk = !s.trap[s.current].length
      ? '' // 단계 모드의 앞쪽 판에는 함정이 없다
      : t.caught
      ? `<b class="ex-trap">${ICONS.trap()}${target}${josa(target, '은/는')} 함정입니다! 처형하면 ${last ? '마지막 본체를 잃고 패배합니다' : '내 본체 하나가 사라집니다'}</b>`
      : t.free
        ? '<span class="ex-safe">움직인 적이 있는 말입니다. 함정은 아닙니다.</span>'
        : `<span class="ex-risk">${ICONS.trap()}한 번도 움직이지 않은 말입니다. 함정이라면 ${last ? '마지막 본체를 잃고 패배합니다' : '내 본체 하나가 사라집니다'}.</span>`;
    plainAlert();
    modal(
      `${attacker}로 ${target} 처형`,
      `처형 기회 ${left}번 중 1번을 씁니다(AP 없음). 본체라면 쓰러지고, 본체가 아니라면 턴이 끝납니다.<br>${risk}<br><b>${
        spare <= 0 ? '이번에 빗나가면 패배합니다!' : `앞으로 ${spare}번까지 빗나가도 됩니다`
      }</b>`,
      [
        {
          label: '처형',
          cls: 'danger',
          onClick: () => {
            ui.tool = 'move';
            ui.selected = null;
            ctl.act({ type: 'execute', attacker, target });
          },
        },
        { label: '취소', cls: 'ghost' },
      ],
    );
  }

  // -- 입력 -----------------------------------
  function cycleMemo(id) {
    const vw = V_().viewer;
    if (!isPlayer(vw)) return;
    const m = ui.memos[vw];
    m[id] = ((m[id] || 0) + 1) % MEMO.length;
    render();
  }

  /** 발동 대기 구슬의 대상 선택 완료 -> 바로 사용 */
  function playSelected(params) {
    if (refuse({ type: 'activate', params })) return void render();
    ui.card = null;
    ui.tool = 'move';
    ui.selected = null;
    ctl.act({ type: 'activate', params });
  }

  /** 정해 둔 말들을 행군시킨다. 받아 주지 않으면 처음부터 다시 고른다 */
  function goMarch() {
    const { data } = ui.card;
    playSelected({ moves: [...data.moves] });
    if (!ui.card) return;
    data.moves = [];
    render();
  }

  /** 12시에 온 구슬 사용 시작 (대상 선택 모드) */
  function startUse() {
    const s = S_();
    if (!canInteract() || !s.armed) return;
    if (!cardPlayable(s, s.current, s.armed.type)) return toast('지금은 이 구슬을 쓸 대상이 없습니다', 'warn');
    if (ui.tool === 'card') return cancelSelection();
    ui.memoMode = false;
    ui.pending = null;
    ui.selected = null;
    ui.card = { uid: s.armed.uid, type: s.armed.type, data: {} };
    ui.tool = 'card';
    render();
    mobileFocus(el.board);
  }

  /** 보유 구슬을 원판 빈 칸에 장착 (클릭 후 칸 선택, 또는 끌어다 놓기) */
  function loadInto(slot, uid = ui.pending && ui.pending.uid, at = null) {
    const s = S_();
    if (!canInteract() || !uid || !canDropOn(s, slot)) return;
    const held = el.tray.querySelector(`[data-card="${uid}"]`);
    ui.from = at || (held && midOf(held)); // 구슬이 떠나는 자리
    hideOrbInfo();
    ui.pending = null;
    ui.drag = null;
    if (ui.tool === 'slot') ui.tool = 'move';
    ctl.act({ type: s.phase === 'placement' ? 'place' : 'load', uid, slot });
  }

  /** 보유 구슬을 주머니로 되돌린다 (행동력 없음). at = 놓은 자리 */
  const canToss = () => canInteract() && S_().phase === 'play';
  function tossOrb(uid, at = null) {
    const card = canToss() && S_().cards[S_().current].hand.find((c) => c.uid === uid);
    if (!card) return;
    const held = el.tray.querySelector(`[data-card="${uid}"]`);
    ui.tossed = { type: card.type, from: at || (held && midOf(held)) };
    hideOrbInfo();
    ui.pending = ui.drag = null;
    if (ui.tool === 'slot') ui.tool = 'move';
    ctl.act({ type: 'toss', uid });
  }
  function drawAct() {
    ui.tool = 'move';
    ui.selected = ui.pending = null;
    return ctl.act({ type: 'draw' });
  }

  /** 원판 칸 클릭: 장착 칸 선택 */
  function slotClick(slot) {
    const s = S_();
    // 고르는 중이 아니면 칸의 구슬 설명을 보여 준다
    if (!ui.pending && s.wheel[slot] && !(slot === 0 && s.armed && canInteract())) {
      const sk = el.dock.querySelectorAll('.socket')[slot];
      return showOrbInfo(s.wheel[slot].card.type, sk, sk.title);
    }
    if (!canInteract()) return;
    if (ui.pending && canDropOn(s, slot)) return loadInto(slot);
    if (ui.pending && tooMany(s, slot)) return explainMany(ui.pending.type);
    if (slot === 0 && s.armed && s.phase === 'play') startUse(); // 12시 칸 클릭 = 능력 사용
  }

  /** 손가락 화면에서 스캔 범위를 먼저 보여 준다 (마우스는 올리기만 해도 보인다) */
  function previewAt(s, r, c) {
    ui.hover = [r, c];
    renderScans(s);
    renderBoardTools(s);
  }
  /** 미리 보기 중인 스캔을 그대로 사용 */
  function confirmPreview() {
    const s = S_();
    if (!s || !ui.card || !ui.hover || !canInteract()) return;
    const [r, c] = ui.hover;
    if (ui.card.type === 'lineScan') return playSelected({ axis: ui.lineAxis, index: lineIndex(ui.lineAxis, r, c) });
    if (['zoneScan', 'trapScan'].includes(ui.card.type)) return playSelected({ r, c });
  }

  // -- 손가락 화면: 스캔 방향과 확인 단추 --
  const TOUCH = () => document.documentElement.classList.contains('phone-land');
  function renderBoardTools(s) {
    const box = el.scanTools;
    if (!box) return;
    const line = s && ui.tool === 'card' && ui.card && canInteract() && isArea(ui.card.type);
    const axis = line && ui.card.type === 'lineScan' ? AXES.find(([a]) => a === ui.lineAxis) : null;
    const sig = `${line}|${axis ? axis[0] : ''}|${!!ui.hover}`;
    if (box.dataset.sig === sig) return;
    box.dataset.sig = sig;
    box.innerHTML = line
      ? `<div class="bt-scan">
        ${axis ? `<button class="bt-btn bt-axis" data-axis-next>방향 바꾸기<b>${axis[1]}</b></button>` : ''}
        <button class="bt-btn bt-ok" data-scan-ok ${ui.hover ? '' : 'disabled'}>${ui.hover ? '여기에 사용' : '판을 눌러 위치 고르기'}</button>
      </div>`
      : '';
  }

  function cardClick(s, r, c, u) {
    const { type, data } = ui.card;
    if (run() && !run().picks(u?.id, key(r, c))) {
      const st = run().now();
      return void (toast(`안내한 곳을 골라 보세요: ${st.todo.replace(/<[^>]+>/g, '')}`, 'warn'), sfx('error'));
    }
    const me = s.current;
    const own = u && u.owner === me;
    switch (type) {
      case 'scan': {
        if (!u || own) return;
        const ids = (data.ids = data.ids || []);
        const i = ids.indexOf(u.id);
        if (i >= 0) ids.splice(i, 1);
        else ids.push(u.id);
        if (ids.length >= scanCount(s, me)) return playSelected({ ids: [...ids] });
        return render();
      }
      case 'lineScan': {
        // 손가락 화면: 첫 터치는 미리 보기, 같은 줄을 한 번 더 누르면(또는 확인 버튼) 사용
        const idx = lineIndex(ui.lineAxis, r, c);
        if (TOUCH() && !(ui.hover && lineIndex(ui.lineAxis, ...ui.hover) === idx)) return previewAt(s, r, c);
        return playSelected({ axis: ui.lineAxis, index: idx });
      }
      case 'zoneScan':
      case 'trapScan':
        if (TOUCH() && !(ui.hover && ui.hover[0] === r && ui.hover[1] === c)) return previewAt(s, r, c);
        return playSelected({ r, c });
      case 'barrier':
        // 1) 첫 빈칸 2) 맞닿은 빈칸 (첫 칸을 다시 누르면 취소)
        if (data.cell) {
          const [r1, c1] = data.cell;
          if (r1 === r && c1 === c) {
            data.cell = null;
            return render();
          }
          if (barrierSeconds(s, r1, c1).some(([a, b]) => a === r && b === c)) return playSelected({ r: r1, c: c1, r2: r, c2: c });
        }
        if (canPlaceBarrier(s, r, c)) {
          data.cell = [r, c];
          return render();
        }
        return;
      case 'swap':
        if (!own) return;
        if (data.a && swapPartners(s, data.a).includes(u.id)) {
          const a = data.a;
          return openSwap(a, u.id, (real) => playSelected({ a, b: u.id, real }), false);
        }
        data.a = swapPartners(s, u.id).length && data.a !== u.id ? u.id : null;
        return render();
      case 'remoteSwap':
        if (!own) return;
        if (isTrap(s, me, u.id)) return toast('함정은 치환할 수 없습니다', 'warn');
        if (!data.a || data.a === u.id) {
          data.a = data.a === u.id ? null : u.id;
          return render();
        }
        {
          const a = data.a;
          return openSwap(a, u.id, (real) => playSelected({ a, b: u.id, real }), true);
        }
      case 'shockwave':
        // 1) 내 유닛과 맞닿은 유닛 고르기 (다시 누르면 취소, 다른 유닛을 누르면 바꾸기) 2) 보낼 빈칸 고르기
        if (u) {
          if (data.unit === u.id) data.unit = null;
          else if (shockTargets(s, me).includes(u.id)) data.unit = u.id;
          return render();
        }
        if (data.unit && isFree(s, r, c)) playSelected({ unit: data.unit, r, c });
        return;
      case 'smoke':
        if (own && isTrap(s, me, u.id)) return toast('함정에는 연막을 쓸 수 없습니다', 'warn');
        if (own) playSelected({ unit: u.id });
        return;
      case 'disguise':
        if (!own) return;
        if (!disguiseTargets(s, me).includes(u)) return toast('위장은 분신에만 쓸 수 있습니다. 본체와 함정은 꾸밀 수 없습니다', 'warn');
        return playSelected({ unit: u.id });
      case 'shield':
        if (own) playSelected({ unit: u.id });
        return;
      case 'march': {
        // 1) 내 말 2) 맞닿은 빈칸. 최대 3기까지 되풀이하고, 정해 둔 말을 다시 누르면 그 말부터 무른다
        const moves = (data.moves = data.moves || []);
        if (data.unit && marchCells(s, me, data.unit, moves).some(([a, b]) => a === r && b === c)) {
          moves.push({ id: data.unit, r, c });
          data.unit = null;
          sfx('move');
          return moves.length >= CONFIG.MARCH_UNITS || !marchUnits(s, me, moves).length ? goMarch() : render();
        }
        if (!own) return;
        const i = moves.findIndex((m) => m.id === u.id);
        if (i >= 0) moves.length = i;
        else if (isTrap(s, me, u.id)) return toast('함정은 움직일 수 없습니다', 'warn');
        data.unit = data.unit === u.id || i >= 0 || !marchCells(s, me, u.id, moves).length ? null : u.id;
        return render();
      }
      case 'tracker':
        if (u && !own) playSelected({ target: u.id });
        return;
      case 'sonar':
        if (own) playSelected({ unit: u.id });
        return;
      case 'compare':
        if (!u || own) return;
        if (!data.a || data.a === u.id) {
          data.a = data.a === u.id ? null : u.id;
          return render();
        }
        return playSelected({ a: data.a, b: u.id });
      case 'chain':
      case 'pinpoint':
        if (u && !own) playSelected({ target: u.id });
        return;
    }
  }

  // -- 말 배치: 마우스로 집어서 끌어다 놓기 (눌렀다 떼기만 하면 예전처럼 고르기) --
  let carry = null; // { id, i, pid, x, y, on = 끌기 시작함, to = 지금 놓으면 들어갈 칸 }
  let carried = 0; // 방금 내려놓은 시각: 뒤따르는 click 을 거른다
  const canCarry = () => {
    const s = S_();
    return !!s && s.phase === 'setup' && ui.setupStep === 'place' && !V_().locked;
  };
  const mineAt = (s, e) => {
    const cell = cellFromEvent(e);
    const u = cell && unitAt(s, ...cell);
    return u && u.owner === s.setupPlayer ? u : null;
  };
  /** 손을 비운다 (다시 그리기는 부른 쪽이 한다) */
  function dropCarry() {
    const c = carry;
    carry = null;
    document.documentElement.classList.remove('carrying');
    if (!c?.on) return null;
    carried = performance.now();
    ui.selected = null;
    b3?.letGo();
    return c;
  }
  function moveCarry(e) {
    const s = S_();
    let cell;
    let at = null;
    if (b3) {
      const r = el.board.getBoundingClientRect();
      const p = b3.pick((e.clientX - r.left) / r.width, (e.clientY - r.top) / r.height, carry.i);
      at = p.at;
      cell = p.cell;
      // 바닥 칸이 놓을 수 없는 곳이면, 마우스가 몸통을 가리키는 내 말의 칸을 본다
      const o = s.units[p.unit];
      if (o && o.owner === s.setupPlayer && !(cell && canPlaceAt(s, s.setupPlayer, ...cell))) cell = [o.r, o.c];
    } else cell = cellFromEvent(e);
    const to = cell && canPlaceAt(s, s.setupPlayer, ...cell) ? cell : null;
    if (to && carry.to?.join() !== to.join()) sfx('hover');
    carry.to = to;
    const o = to && unitAt(s, ...to);
    if (at) b3.hold(carry.i, at, to, o && o.id !== carry.id ? s.units.indexOf(o) : -1);
  }
  function endCarry(put) {
    const c = dropCarry();
    if (!c) return;
    const s = S_();
    const u = s && getUnit(s, c.id);
    const moved = put && u && c.to && canCarry() && (c.to[0] !== u.r || c.to[1] !== u.c);
    const res = moved ? ctl.placeUnit(c.id, ...c.to) : null;
    if (res && !res.ok && res.error) toast(res.error, 'warn');
    else if (put && !c.to) toast('내 진영(내 쪽 4줄) 안에만 놓을 수 있습니다', 'warn');
    sfx('setDown');
    render();
  }
  el.board.addEventListener('pointerdown', (e) => {
    if (!e.isPrimary || e.button !== 0 || !canCarry()) return;
    const s = S_();
    const u = mineAt(s, e);
    if (!u) return;
    e.stopPropagation(); // 확대한 판이 함께 밀리지 않게
    carry = { id: u.id, i: s.units.indexOf(u), pid: e.pointerId, x: e.clientX, y: e.clientY, on: false, to: [u.r, u.c] };
  });
  window.addEventListener('pointermove', (e) => {
    if (!carry || e.pointerId !== carry.pid) return;
    if (!e.buttons || !canCarry()) return endCarry(false);
    if (!carry.on) {
      if (Math.hypot(e.clientX - carry.x, e.clientY - carry.y) < 5) return;
      carry.on = true;
      ui.selected = carry.id;
      document.documentElement.classList.add('carrying');
      sfx('lift');
      render();
    }
    moveCarry(e);
  });
  window.addEventListener('pointerup', (e) => carry && e.pointerId === carry.pid && endCarry(true));
  window.addEventListener('pointercancel', () => endCarry(false));
  window.addEventListener('blur', () => endCarry(false));

  el.board.addEventListener('click', (e) => {
    if (performance.now() - carried < 250) return;
    const s = S_();
    const cell = cellFromEvent(e);
    if (!s || !cell) return;
    const [r, c] = cell;
    const u = unitAt(s, r, c);

    if (s.phase === 'setup' && ui.setupStep === 'place') {
      if (V_().locked) return;
      if (ui.selected && (!u || u.owner === s.setupPlayer) && (!u || u.id !== ui.selected)) {
        const res = ctl.placeUnit(ui.selected, r, c);
        if (!res.ok) {
          if (u && u.owner === s.setupPlayer) ui.selected = u.id;
          else if (res.error) toast(res.error, 'warn');
          return render();
        }
        sfx('move');
        ui.selected = null;
        return render();
      }
      ui.selected = u && u.owner === s.setupPlayer && ui.selected !== u.id ? u.id : null;
      return render();
    }
    if (s.phase === 'setup') {
      if (!V_().locked && u && u.owner === s.setupPlayer) {
        const trap = ui.setupStep === 'trap';
        if (trap && ui.setupPicks.includes(u.id)) return toast('본체는 함정으로 쓸 수 없습니다', 'warn');
        const picks = trap ? ui.setupTraps : ui.setupPicks;
        const i = picks.indexOf(u.id);
        if (i >= 0) picks.splice(i, 1);
        else {
          picks.push(u.id);
          if (picks.length > (trap ? CONFIG.TRAPS : CONFIG.REALS)) picks.shift(); // 가장 먼저 고른 말을 해제
        }
        sfx('select');
        render();
      }
      return;
    }
    const vw = V_().viewer;
    if (ui.memoMode) {
      if (u && isPlayer(vw) && u.owner !== vw) cycleMemo(u.id);
      return;
    }
    if (!inPlay()) return;
    const me = s.current;
    if (ui.tool === 'slot') return; // 원판 칸 선택 대기 중
    if (ui.tool === 'card') {
      // 터치 화면: 범위 구슬(라인/구역)은 첫 탭 = 범위 미리보기, 같은 칸 두 번째 탭 = 사용
      if (TOUCH() && isArea(ui.card.type) && (!ui.hover || ui.hover[0] !== r || ui.hover[1] !== c)) {
        ui.hover = [r, c];
        renderScans(s);
        el.hint.querySelector('.tap2')?.remove();
        el.hint.insertAdjacentHTML('beforeend', '<span class="tap2">같은 칸을 한 번 더 누르면 사용</span>');
        return;
      }
      return cardClick(s, r, c, u);
    }
    if (ui.tool === 'execute') {
      if (u && u.owner === me && executeTargets(s, u.id).length) {
        ui.selected = ui.selected === u.id ? null : u.id;
        return render();
      }
      if (u && ui.selected && executeTargets(s, ui.selected).includes(u.id)) openExecute(ui.selected, u.id);
      else if (u && u.owner !== me && isShielded(s, u)) toast('보호막이 있는 말은 처형할 수 없습니다', 'warn');
      else if (u && u.owner !== me && executeAttackers(s, u.id).length === 1) openExecute(executeAttackers(s, u.id)[0], u.id);
      return;
    }
    // 기본: 내 말 선택 (사정거리 안의 상대 말을 누르면 처형)
    if (u && u.owner === me) {
      ui.selected = ui.selected === u.id ? null : u.id;
      return render();
    }
    if (u && ui.selected && executeTargets(s, ui.selected).includes(u.id)) return openExecute(ui.selected, u.id);
    if (u && ui.selected && isShielded(s, u) && hexDist(u, getUnit(s, ui.selected)) === 1) return toast('보호막이 있는 말은 처형할 수 없습니다', 'warn');
    if (!u && ui.selected) {
      if (legalMoves(s, ui.selected).some((m) => m.r === r && m.c === c)) ctl.act({ type: 'move', unitId: ui.selected, r, c });
      else if (isTrap(s, me, ui.selected)) toast('함정은 움직일 수 없습니다', 'warn');
      else toast(s.ap > 0 ? '맞닿은 빈칸으로 1칸만 움직일 수 있습니다' : '행동력(AP)이 없습니다', 'warn');
      return;
    }
    ui.selected = null;
    render();
  });

  el.board.addEventListener('contextmenu', (e) => {
    e.preventDefault();
    const s = S_();
    if (!s) return;
    if (carry?.on) return endCarry(false);
    if (ui.card || ui.selected || ui.tool !== 'move') return cancelSelection();
    const cell = cellFromEvent(e);
    if (!cell || s.phase !== 'play') return;
    const u = unitAt(s, ...cell);
    const vw = V_().viewer;
    if (u && isPlayer(vw) && u.owner !== vw) cycleMemo(u.id);
  });

  el.board.addEventListener('mousemove', (e) => {
    const cell = cellFromEvent(e);
    el.board.classList.toggle('grabbable', canCarry() && !!mineAt(S_(), e));
    const k = cell ? cell.join(',') : '';
    if (k === (ui.hover ? ui.hover.join(',') : '')) return;
    ui.hover = cell;
    const s = S_();
    if (s && ui.tool === 'card') renderScans(s);
  });
  el.board.addEventListener('mouseleave', () => {
    ui.hover = null;
    const s = S_();
    if (s) renderScans(s);
  });
  el.tray.addEventListener('contextmenu', (e) => {
    e.preventDefault();
    if (ui.card || ui.pending) cancelSelection();
  });

  // -- 끌어다 놓기: 보유 구슬 -> 원판 칸 (배치 단계는 빈 칸, 본 게임은 12시 외 아무 칸 = 교체) --
  const slotFromEvent = (e) => {
    const t = e.target.closest('.slot[data-slot]');
    const s = S_();
    if (!t || !s) return null;
    const i = Number(t.dataset.slot);
    return canDropOn(s, i) ? i : null;
  };
  // 끌려오는 그림: 브라우저가 찍는 사진은 버튼을 네모나게 오려 내므로 숨기고, 둥근 구슬이 직접 마우스를 따라간다
  const NO_IMAGE = new Image();
  NO_IMAGE.src = 'data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7';
  let dragOrb = null;
  const moveOrb = (e) => {
    if (dragOrb && (e.clientX || e.clientY)) dragOrb.style.translate = `${e.clientX}px ${e.clientY}px`;
  };
  document.addEventListener('dragover', moveOrb);
  el.tray.addEventListener('drag', moveOrb);
  const dropOrb = () => {
    dragOrb?.remove();
    dragOrb = null;
  };
  el.tray.addEventListener('dragstart', (e) => {
    const t = e.target.closest('[data-card]');
    if (!t || !canInteract() || !t.draggable) return e.preventDefault();
    ui.drag = t.dataset.card;
    e.dataTransfer.effectAllowed = 'move';
    e.dataTransfer.setData('text/plain', t.dataset.card);
    e.dataTransfer.setDragImage(NO_IMAGE, 0, 0);
    dropOrb();
    dragOrb = document.createElement('i');
    dragOrb.className = 'drag-orb';
    dragOrb.style.cssText = t.style.cssText;
    document.body.append(dragOrb);
    moveOrb(e);
    t.classList.add('dragging');
    // 렌더는 드래그 시작 직후에 (바로 DOM을 바꾸면 드래그가 취소된다)
    setTimeout(() => {
      el.tray.classList.add('dragging-card');
      const s = S_();
      el.dock.querySelectorAll('.slot[data-slot]').forEach((x) => {
        if (canDropOn(s, Number(x.dataset.slot))) x.classList.add('pickable');
      });
      if (canToss()) pouch.aim(true);
    }, 0);
  });
  // 놓는 순간 다시 그려져 끌던 요소가 사라지므로 dragend 는 document 에서 받는다
  const endDrag = () => {
    dropOrb();
    pouch.aim(false);
    if (!ui.drag && !el.tray.classList.contains('dragging-card')) return;
    ui.drag = ui.warned = null;
    el.tray.classList.remove('dragging-card');
    ui.trayKey = '';
    render();
  };
  document.addEventListener('dragend', endDrag);
  // 끄는 동안 화면이 새로 그려져 dragend 를 못 받은 경우: 마우스가 다시 움직이면 끝난 것이다
  document.addEventListener('pointermove', () => dragOrb && endDrag());
  document.addEventListener('drop', () => setTimeout(endDrag, 0));
  el.dock.addEventListener('dragover', (e) => {
    const slot = slotFromEvent(e);
    el.dock.querySelectorAll('.slot.over').forEach((x) => x.classList.remove('over'));
    const bag = !!ui.drag && canToss() && !!e.target.closest('.pouch-slot');
    if (ui.drag && canToss()) pouch.aim(true, bag);
    if (bag) return e.preventDefault(), void (e.dataTransfer.dropEffect = 'move');
    if (slot === null && ui.drag) {
      const over = e.target.closest('.slot[data-slot]');
      const s = S_();
      const type = over && tooMany(s, Number(over.dataset.slot));
      const poor = over && canInteract() && s.phase === 'play' && s.ap < CONFIG.LOAD_AP; // 한 개 뽑고 나면 AP가 모자란다
      if ((type || poor) && ui.warned !== ui.drag) {
        ui.warned = ui.drag; // 한 번 끄는 동안 한 번만
        if (type) explainMany(type);
        else toast(`원판에 놓으려면 행동력(AP)이 ${CONFIG.LOAD_AP} 필요합니다. 지금은 ${s.ap} 남았습니다`, 'warn'), sfx('error');
      }
    }
    if (slot === null || !ui.drag) return;
    e.preventDefault();
    e.dataTransfer.dropEffect = 'move';
    e.target.closest('.slot').classList.add('over');
  });
  el.dock.addEventListener('drop', (e) => {
    const slot = slotFromEvent(e);
    if (ui.drag && canToss() && e.target.closest('.pouch-slot')) {
      e.preventDefault();
      return tossOrb(ui.drag, { x: e.clientX, y: e.clientY, r: 28 });
    }
    if (slot === null || !ui.drag) return;
    e.preventDefault();
    loadInto(slot, ui.drag, { x: e.clientX, y: e.clientY, r: 32 });
  });

  /** 보유 구슬 클릭: 장착할 칸 선택 모드 (끌어다 놓기의 대안) */
  function selectCard(uid) {
    const s = S_();
    if (!canInteract()) return;
    if (ui.pending && ui.pending.uid === uid) return cancelSelection();
    const card = s.cards[s.current].hand.find((c) => c.uid === uid);
    if (!card || !(s.phase === 'placement' || canLoad(s))) return;
    ui.swapA = null;
    ui.tool = 'slot';
    ui.selected = null;
    ui.card = null;
    ui.memoMode = false;
    ui.pending = { uid, type: card.type };
    render();
    if (tooMany(s)) explainMany(card.type);
    mobileFocus(el.dock.querySelector('.wheel'));
  }

  /** 모바일: 다음에 눌러야 할 곳(보드 / 원판)이 화면 밖이면 그쪽으로 스크롤 */
  function mobileFocus(node) {
    if (!MOBILE() || !node) return;
    const r = node.getBoundingClientRect();
    const trayTop = el.tray.getBoundingClientRect().top;
    if (r.top < 0 || r.bottom > trayTop) node.scrollIntoView({ behavior: 'smooth', block: 'center' });
  }

  function executeAction() {
    const s = S_();
    if (!canInteract()) return;
    const opts = executeOptions(s);
    if (!opts.length) return;
    if (opts.length === 1) return openExecute(opts[0].attacker, opts[0].target);
    ui.tool = 'execute';
    ui.card = null;
    ui.selected = null;
    render();
  }

  const home = bindHome(el.menu, () => Cloud.on() && Cloud.account() && Cloud.save().catch((e) => toast(`이름을 서버에 저장하지 못했습니다. ${Cloud.errorText(e)}`, 'warn')));
  const homeView = (v) => home.view(v);
  const social = createSocial(root, ctl, {
    toast,
    confirm: (title, body, label, onClick) => (plainAlert(), modal(title, body, [{ label, cls: 'danger', onClick }, { label: '취소', cls: 'ghost' }], true)),
  });

  const app = createApp(root, {
    toast,
    modal: (...a) => (plainAlert(), modal(...a)),
    free: () => !entry && !el.menu.classList.contains('hidden') && el.pill.classList.contains('hidden') && !root.querySelector('.overlay:not(.hidden)'),
    settings: (open) => (open ? openSettings() : el.settings.classList.add('hidden')),
  });

  root.addEventListener('click', (e) => {
    const t = e.target.closest('button');
    if (!t) return;
    if (t.hasAttribute('data-open-settings')) return openSettings();
    if (t.hasAttribute('data-close-settings')) return el.settings.classList.add('hidden');
    if (t.hasAttribute('data-sound')) {
      setMuted(!isMuted());
      syncSound();
      if (!isMuted()) sfx('select');
      return;
    }
    if (t.id === 'soundBtn') {
      setMuted(!isMuted());
      syncSound();
      if (!isMuted()) sfx('select');
      return;
    }
    if (!t.disabled) sfx(t.dataset.card || t.dataset.slot !== undefined ? 'select' : 'click');
    if (t.dataset.fr) return social.press(t);
    if (t.dataset.app) return app.press(t.dataset.app);
    if (t.dataset.mode) return ctl.startMode(t.dataset.mode);
    if (t.dataset.trial) return ctl.startTrial(Number(t.dataset.trial));
    if (t.hasAttribute('data-trial-list')) return ctl.toTrials();
    if (t.hasAttribute('data-lobby-close')) {
      el.lobby.classList.add('hidden');
      lobbyBusy = false;
      ctl.leaveOnline();
      return;
    }
    if (t.hasAttribute('data-code-show')) return codeButton(t);
    if (t.hasAttribute('data-code-use')) return askRestore();
    if (t.hasAttribute('data-match-cancel')) return stopMatching();
    if (t.hasAttribute('data-match-retry')) return openMatching(match.kind);
    if (t.hasAttribute('data-lobby-host')) return lobbyHost(t);
    if (t.hasAttribute('data-lobby-join')) return lobbyJoin(t);
    if (t.hasAttribute('data-lobby-copy')) {
      navigator.clipboard?.writeText(t.dataset.lobbyCopy).then(
        () => toast('링크를 복사했습니다', 'good'),
        () => toast('복사하지 못했습니다. 직접 선택해 복사하세요', 'warn'),
      );
      return;
    }
    if (t.dataset.nav) {
      showScreen('menu');
      return homeView(t.dataset.nav);
    }
    if (t.hasAttribute('data-install')) return WINDOWS ? app.offer() : installApp();
    if (t.hasAttribute('data-open-rules')) {
      guide.reset();
      return el.rules.classList.remove('hidden');
    }
    if (t.hasAttribute('data-open-codex')) return openCodex();

    if (t.hasAttribute('data-close-codex')) return closeCodex();
    if (t.hasAttribute('data-close-rules')) return el.rules.classList.add('hidden');
    if (t.dataset.card) {
      showOrbInfo(t.dataset.type, t);
      if (t.classList.contains('locked')) return;
      return selectCard(t.dataset.card);
    }
    if (t.dataset.armed) return startUse();
    if (t.dataset.slot !== undefined) return slotClick(Number(t.dataset.slot));
    if (t.dataset.order !== undefined) return ctl.act({ type: 'order', first: Number(t.dataset.order) });
    if (t.dataset.axis) {
      ui.lineAxis = t.dataset.axis;
      return render();
    }
    if (t.hasAttribute('data-axis-next')) {
      ui.lineAxis = AXES[(AXES.findIndex(([a]) => a === ui.lineAxis) + 1) % AXES.length][0];
      return render();
    }
    if (t.hasAttribute('data-scan-ok')) return confirmPreview();
    if (t.dataset.cam) return cam.press(t.dataset.cam);
    if (t.hasAttribute('data-relink-quit')) return ctl.toMenu();
    if (t.id === 'menuBtn') {
      plainAlert();
      const ranked = ctl.match()?.kind === 'ranked' && S_().phase !== 'over';
      return modal('홈으로 나갈까요?', ranked ? '<b>경쟁전 도중에 나가면 패배로 기록되고 진행도가 내려갑니다.</b>' : S_().trial ? '깬 단계는 저장되어 있습니다. 이 단계는 다음에 처음부터 다시 합니다.' : '진행 중인 게임은 저장되지 않습니다.', [
        { label: '나가기', cls: 'danger', onClick: () => ctl.toMenu() },
        { label: '계속하기', cls: 'ghost' },
      ], true);
    }
    if (t.id === 'giveUp') {
      const ranked = ctl.match()?.kind === 'ranked';
      plainAlert();
      return modal('항복할까요?', ranked ? '이 판은 바로 패배로 끝납니다.<br><b>경쟁전이라 진행도가 내려갑니다.</b>' : '이 판은 바로 패배로 끝납니다.', [
        { label: '항복하기', cls: 'danger', onClick: () => ctl.surrender() },
        { label: '계속 싸우기', cls: 'ghost' },
      ], true);
    }
    if (t.id === 'confirmSetup') {
      if (ui.setupStep === 'real' && ui.setupPicks.length === CONFIG.REALS) return void ((ui.setupStep = 'trap'), render());
      if (ui.setupStep === 'trap' && ui.setupTraps.length === CONFIG.TRAPS) return finishSetup();
      return;
    }
    if (t.dataset.tool === 'move') return cancelSelection();
    switch (t.dataset.act) {
      case 'setup-shuffle':
        ctl.shuffleSetup();
        ui.selected = null;
        return render();
      case 'setup-done':
        ui.setupStep = 'real';
        ui.selected = null;
        return render();
      case 'setup-back':
        ui.setupStep = 'place';
        return render();
      case 'end':
        return ctl.act({ type: 'end' });
      case 'use':
        return startUse();
      case 'march-go':
        return ui.card?.data.moves?.length ? goMarch() : undefined;
      case 'cancel':
        return cancelSelection();
      case 'skip':
        ui.card = null;
        ui.tool = 'move';
        return ctl.act({ type: 'skip' });
      case 'execute':
        return executeAction();
      case 'draw':
        return drawAct();
      case 'memo':
        ui.memoMode = !ui.memoMode;
        ui.selected = null;
        ui.card = null;
        ui.tool = 'move';
        return render();
      case 'restart':
        return ctl.restart();
      case 'menu':
        return ctl.toMenu();
    }
  });
  el.codexSheet.addEventListener('click', (e) => {
    if (e.target === el.codexSheet) closeCodex();
  });

  // -- 구슬 도감: 발동 장면의 카드를 C++ 렌더러로 한 장씩 찍어 붙인다. 안 되는 기기는 CSS 카드 그대로 --
  const faces = new Map(); // 구슬 종류와 크기 -> 그림 주소
  async function castCodex() {
    const grid = el.codexSheet.querySelector('.codex-grid');
    grid.classList.add('casting'); // 그리는 동안은 자리를 비워 두고, 한 장씩 뒤집혀 나온다
    await cast(grid).catch(() => {});
    grid.classList.remove('casting');
  }
  async function cast(box) {
    const f = await forgeReady;
    if (!f || f.dead) return;
    for (const card of box.querySelectorAll('.cx-card:not(.cast)')) {
      const type = card.dataset.codex;
      const id = `${type}|${card.offsetWidth}x${card.offsetHeight}`;
      if (!card.offsetWidth) return; // 그사이 닫혔다
      if (!faces.has(id)) {
        const url = await f.face(card, type).catch(() => null);
        if (!url) return;
        faces.set(id, url);
      }
      card.style.setProperty('--face', `url('${faces.get(id)}')`);
      card.classList.add('cast');
    }
  }
  /** 홈에서도 게임에서도 같은 팝업. 홈에서는 버튼을 그리던 렌더러를 카드가 쓰도록 홈 그림을 잠시 멈춰 둔다 */
  function openCodex() {
    el.codexSheet.classList.remove('hidden');
    home.gate?.pause(true);
    forgeReady.then((f) => codexOpen() && f?.homeRest());
    castCodex();
  }
  const codexOpen = () => !el.codexSheet.classList.contains('hidden');
  function closeCodex() {
    if (!codexOpen()) return;
    el.codexSheet.classList.add('hidden');
    home.gate?.pause(false);
    const wake = () => codexOpen() || forge?.homeWake();
    if (cutinRunning) cutinRunning.then(wake); // 크게 보던 카드가 접힌 뒤에
    else wake();
  }
  const pickCard = (e) => {
    const card = e.target.closest('.cx-card');
    if (card && !cutinRunning) cutin({ view: card.dataset.codex });
  };
  el.codexSheet.addEventListener('click', pickCard);
  el.codexSheet.addEventListener('keydown', (e) => ['Enter', ' '].includes(e.key) && e.target.closest('.cx-card') && (e.preventDefault(), e.stopPropagation(), pickCard(e)));
  // 마우스를 따라 기울어지고 빛이 흐른다
  el.codexSheet.addEventListener('pointermove', (e) => {
    const card = e.target.closest('.cx-card');
    if (!card || e.pointerType !== 'mouse') return;
    const r = card.getBoundingClientRect();
    setVars(card, { '--mx': ((e.clientX - r.left) / r.width).toFixed(3), '--my': ((e.clientY - r.top) / r.height).toFixed(3) });
  });

  initMusic(); // 배경음: 첫 입력 때 시작

  // -- 설정 (이 기기에 저장) ----------------------
  const PREF = { cutin: 'fs-cutin', banner: 'fs-banner' };
  const prefOn = (k) => localStorage.getItem(PREF[k]) !== '0';
  const setPref = (k, on) => localStorage.setItem(PREF[k], on ? '1' : '0');
  /** 소리 버튼 그림을 모든 곳에서 맞춘다 (홈 / 게임 / 설정 창) */
  function syncSound() {
    root.querySelectorAll('[data-sound], #soundBtn').forEach((b) => {
      b.innerHTML = isMuted() ? ICONS.soundOff() : ICONS.soundOn();
      b.classList.toggle('off', isMuted());
    });
    const box = el.settings.querySelector('#setSound');
    if (box) box.checked = !isMuted();
  }
  function openSettings() {
    el.settings.querySelector('#setSound').checked = !isMuted();
    el.settings.querySelector('#setCutin').checked = prefOn('cutin');
    el.settings.querySelector('#setBanner').checked = prefOn('banner');
    syncVol();
    hideCode();
    el.settings.classList.remove('hidden');
  }

  // -- 복구 코드 (설정) ------------------------
  const codeBox = el.settings.querySelector('#setCode');
  const codeStatus = (text = '', kind = '') => {
    const p = codeBox.querySelector('#codeStatus');
    p.textContent = text;
    p.className = kind;
  };
  /** 코드는 가려 두고, 눌렀을 때만 보여 준다 */
  function hideCode() {
    codeBox.classList.toggle('hidden', !Cloud.on());
    codeBox.querySelector('#myCode').textContent = '****-****-****-****';
    codeBox.querySelector('#codeInput').value = '';
    const b = codeBox.querySelector('[data-code-show]');
    b.textContent = '코드 보기';
    b.dataset.codeShow = '';
    codeStatus();
  }
  async function codeButton(b) {
    if (b.dataset.codeShow === 'copy') {
      try {
        await navigator.clipboard.writeText(Cloud.showCode());
        codeStatus('복사했습니다. 메모장이나 메일 등 안전한 곳에 붙여 두세요.', 'good');
      } catch {
        codeStatus('복사하지 못했습니다. 코드를 직접 선택해 복사하세요.', 'bad');
      }
      return;
    }
    b.disabled = true;
    codeStatus('기록 서버에 연결하는 중...');
    try {
      await Cloud.makeAccount();
      codeBox.querySelector('#myCode').textContent = Cloud.showCode();
      b.textContent = '복사';
      b.dataset.codeShow = 'copy';
      codeStatus();
      ctl.codeSeen();
      home.render();
    } catch (e) {
      codeStatus(Cloud.errorText(e), 'bad');
    }
    b.disabled = false;
  }
  function askRestore() {
    const code = codeBox.querySelector('#codeInput').value;
    if (el.menu.classList.contains('hidden')) return codeStatus('홈 화면에서 불러올 수 있습니다.', 'bad');
    if (Cloud.cleanCode(code).length !== 16) return codeStatus('코드 16자리를 모두 입력하세요.', 'bad');
    if (Cloud.cleanCode(code) === Cloud.account()?.code) return codeStatus('이미 이 코드의 기록을 쓰고 있습니다.');
    const mine = Cloud.showCode();
    plainAlert();
    modal('이 코드의 기록을 불러올까요?', `${HERE}의 이름, 티어, 전적이 불러온 기록으로 바뀝니다.${mine ? `<br>지금 기록으로 돌아오려면 이 코드가 필요합니다: <b class="keep-code">${mine}</b>` : ''}`, [
      {
        label: '불러오기',
        cls: 'primary',
        onClick: async () => {
          codeStatus('기록을 불러오는 중...');
          try {
            await Cloud.restore(code);
            hideCode();
            codeStatus('기록을 불러왔습니다.', 'good');
            ctl.friends().restart();
          } catch (e) {
            codeStatus(Cloud.errorText(e), 'bad');
          }
          home.render();
        },
      },
      { label: '취소' },
    ]);
  }
  /** 음량 막대 위치 / 숫자 / 채워진 색을 맞춘다 */
  function syncVol() {
    for (const [id, v] of [
      ['Bgm', getMusicVolume()],
      ['Sfx', getSfxVolume()],
    ]) {
      const r = el.settings.querySelector(`#set${id}Vol`);
      const pct = Math.round(v * 100);
      r.value = pct;
      r.style.setProperty('--fill', `${pct}%`);
      el.settings.querySelector(`#set${id}Val`).textContent = pct;
    }
  }
  el.settings.addEventListener('input', (e) => {
    const t = e.target;
    if (t.id === 'setBgmVol') setMusicVolume(t.value / 100);
    if (t.id === 'setSfxVol') setSfxVolume(t.value / 100);
    if (t.id === 'setBgmVol' || t.id === 'setSfxVol') syncVol();
  });
  el.settings.addEventListener('change', (e) => {
    if (e.target.id === 'setSfxVol') sfx('select'); // 놓았을 때 크기를 들려준다
    const t = e.target;
    if (t.id === 'setSound') {
      setMuted(!t.checked);
      syncSound();
      if (t.checked) sfx('select');
    }
    if (t.id === 'setCutin') setPref('cutin', t.checked);
    if (t.id === 'setBanner') setPref('banner', t.checked);
  });
  el.settings.addEventListener('click', (e) => {
    if (e.target === el.settings) el.settings.classList.add('hidden');
  });

  // -- 구슬 설명 말풍선: 보유 구슬 / 원판 칸 / 전투 기록의 구슬을 누르면 --
  let infoTimer = 0;
  function showOrbInfo(type, anchor, extra = '') {
    const def = CARD_DEFS[type];
    if (!def || !anchor) return;
    const kind = INFO_TYPES.has(type) ? '정보 구슬' : '전술 구슬';
    el.orbInfo.style.cssText = orbStyle(type);
    const uid = anchor.dataset.card; // 내 보유 구슬이면 바로 버릴 수 있는 단추를 함께
    popInfo(
      anchor,
      `<div class="oi-head"><span class="oi-orb">${CARD_ICON[type]}</span><div><b>${def.name}</b><small>${kind}</small></div></div>
      <p>${def.desc}</p>${extra ? `<em>${extra}</em>` : ''}${uid && canToss() ? `<button class="oi-toss" data-toss="${uid}"><span>주머니로 버리기</span><small>AP 없음</small></button>` : ''}`,
    );
  }
  /** 주머니를 누르면: 남은 구슬을 종류별로 (나오는 순서는 알려 주지 않는다) */
  function showBag(anchor) {
    const s = S_();
    const vw = viewer();
    const me = isPlayer(vw) ? vw : meOf(s);
    const deck = s.phase === 'setup' ? Object.entries(CONFIG.DECK).flatMap(([type, n]) => Array(n).fill({ type })) : s.cards[me]?.deck || [];
    const n = {};
    for (const c of deck) n[c.type] = (n[c.type] || 0) + 1;
    el.orbInfo.style.cssText = '';
    popInfo(
      anchor,
      `<div class="oi-head"><div><b>구슬 주머니</b><small>내가 앞으로 뽑을 수 있는 구슬 ${deck.length}개</small></div></div>
      <ul class="oi-bag">${Object.keys(CONFIG.DECK)
        .filter((t) => n[t])
        .map((t) => `<li style="${orbStyle(t)}"><i></i>${CARD_DEFS[t].name}<b>${n[t]}</b></li>`)
        .join('')}</ul>${deck.length ? '' : '<p>주머니가 비었습니다.</p>'}`,
      'bag',
    );
  }
  function popInfo(anchor, html, cls = '') {
    el.orbInfo.innerHTML = html;
    el.orbInfo.className = `orb-info ${cls}`;
    // 누른 곳 옆에 띄우되 화면 밖으로 나가지 않게
    const r = anchor.getBoundingClientRect();
    const w = el.orbInfo.offsetWidth;
    const h = el.orbInfo.offsetHeight;
    let x = r.left + r.width / 2 - w / 2;
    let y = r.top - h - 10;
    if (y < 8) y = r.bottom + 10;
    // 보유 구슬의 설명은 끼울 원판을 가리지 않게 받침 옆에 띄운다
    const end = anchor.matches('[data-card]') && desk?.places()?.hand.at(-1);
    if (end && end.x + end.r * 2.1 + w + 20 < innerWidth) (x = end.x + end.r * 2.1), (y = r.top + r.height / 2 - h / 2);
    x = Math.max(8, Math.min(innerWidth - w - 8, x));
    y = Math.max(8, Math.min(innerHeight - h - 8, y));
    el.orbInfo.style.left = `${x}px`;
    el.orbInfo.style.top = `${y}px`;
    clearTimeout(infoTimer);
    infoTimer = setTimeout(hideOrbInfo, 6000);
  }
  el.orbInfo.addEventListener('click', (e) => {
    const b = e.target.closest('[data-toss]');
    if (b) tossOrb(b.dataset.toss);
  });
  function hideOrbInfo() {
    clearTimeout(infoTimer);
    el.orbInfo.classList.add('hidden');
  }
  document.addEventListener(
    'pointerdown',
    (e) => {
      if (!e.target.closest('#orbInfo, [data-card], .socket, [data-orb], [data-pouch]')) hideOrbInfo();
    },
    true,
  );
  el.dock.addEventListener('click', (e) => {
    const bag = e.target.closest('[data-pouch]');
    if (!bag) return;
    const s = S_();
    // 내 차례에는 주머니를 누르면 구슬을 뽑는다. 남은 개수 명패를 누르거나 뽑을 때가 아니면 속을 보여 준다
    if (!e.target.closest('[data-bag]') && canInteract() && s.phase === 'play') {
      if (canDraw(s)) return hideOrbInfo(), drawAct();
      const full = s.cards[s.current].hand.length >= CONFIG.HAND_MAX;
      return toast(full ? `보유 구슬이 ${CONFIG.HAND_MAX}개로 가득 찼습니다. 버릴 구슬을 주머니로 끌어다 놓으세요 (AP 없음)` : s.ap < CONFIG.DRAW_AP ? `구슬 뽑기에는 행동력(AP)이 ${CONFIG.DRAW_AP} 필요합니다` : '주머니가 비었습니다', 'warn');
    }
    if (el.orbInfo.classList.contains('hidden')) showBag(bag);
    else hideOrbInfo();
  });
  el.log.addEventListener('click', (e) => {
    const li = e.target.closest('[data-orb]');
    if (li) showOrbInfo(li.dataset.orb, li);
  });

  const guide = bindGuide(el.rules, () => {
    el.rules.classList.add('hidden');
    openCodex();
  });
  el.rules.addEventListener('click', (e) => {
    if (e.target === el.rules) el.rules.classList.add('hidden');
  });

  document.addEventListener('keydown', (e) => {
    if (!el.relink.classList.contains('hidden')) return; // 연결을 기다리는 동안은 판을 만질 수 없다
    if (cutinRunning) {
      // 카드나 장면이 나오는 동안 단축키는 넘기기만 한다
      if (['Escape', 'Enter', ' '].includes(e.key)) {
        e.preventDefault();
        cutinSkip?.();
      }
      return;
    }
    if (e.key === 'Escape') {
      if (carry?.on) return endCarry(false);
      el.modal.classList.add('hidden');
      if (coinPending) coinPending();
      el.rules.classList.add('hidden');
      closeCodex();
      social.close();
      app.close();
      el.settings.classList.add('hidden');
      hideOrbInfo();
      ui.memoMode = false;
      return cancelSelection();
    }
    if (e.target.closest?.('input, textarea') || e.ctrlKey || e.metaKey || e.altKey) return;
    const k = /^Key[A-Z]$/.test(e.code) ? e.code[3].toLowerCase() : e.key.toLowerCase(); // 한글 입력 상태에서도 되도록 글쇠 자리로 본다
    if (!el.game.classList.contains('hidden') && !root.querySelector('.overlay:not(.hidden)')) {
      if (k === '+' || k === '=') return cam.press('in');
      if (k === '-') return cam.press('out');
      if (k === '0') return cam.press('home');
      if (k === 'l' && el.logTab.offsetParent) return openLog(!logOpen);
    }
    if (k === 'm' && isPlayer(V_().viewer)) {
      ui.memoMode = !ui.memoMode;
      return render();
    }
    if (!el.modal.classList.contains('hidden') || !canInteract()) return;
    if (k === 'r') {
      ui.lineAxis = AXES[(AXES.findIndex(([a]) => a === ui.lineAxis) + 1) % AXES.length][0];
      return render();
    }
    if (k === 'e' && S_().phase === 'play') ctl.act({ type: 'end' });
  });

  /** 동전 던지기 결과 안내 (확인을 누르면 진행) */
  function coinToss() {
    const s = S_();
    return new Promise((done) => {
      const resolve = () => {
        coinPending = null;
        done();
      };
      coinPending = resolve; // Esc 로 닫아도 진행되도록
      plainAlert();
      const me = meOf(s);
      const other = s.mode === 'ai' ? '컴퓨터' : '상대';
      const you =
        me === null
          ? `${playerName(s.blue)}가 <b>선공</b>, ${playerName(1 - s.blue)}가 <b>후공</b>입니다.`
          : s.blue === me
            ? `당신이 <b>선공</b>입니다. ${other}가 먼저 구슬을 배치합니다.`
            : `${other}가 <b>선공</b>입니다. 당신이 <b>후공</b>이라 먼저 구슬을 배치합니다.`;
      // 동전 면: 화면을 보는 나(한 화면 대전은 P1)가 파랑, 상대가 빨강. 선공이 된 쪽 면으로 떨어진다.
      const blueSide = me === null ? 0 : me;
      modal(
        '동전 던지기',
        `<span class="coin-stage"><span class="coin-shadow"></span><span class="coin land-${s.blue} me-${blueSide}">
           ${Array.from({ length: 15 }, (_, i) => `<span class="coin-edge" style="--z:${i - 7}px"></span>`).join('')}
           <span class="coin-face f0"><i class="cf-core"><i class="cf-ring"></i><em>P1</em></i><i class="cf-shine"></i></span>
           <span class="coin-face f1"><i class="cf-core"><i class="cf-ring"></i><em>P2</em></i><i class="cf-shine"></i></span>
         </span></span>
         <span class="coin-result">${you}<br>후공부터 번갈아 공용 원판에 구슬을 놓고, 배치가 끝나면 선공부터 시작합니다.</span>`,
        [{ label: '확인', cls: 'primary', onClick: resolve }],
      );
      const box = el.modal.querySelector('.alert');
      box.classList.add('coin-toss');
      box.classList.remove('landed');
      // 움직임과 소리는 같은 계획(부딪히는 시각 목록)에서 나온다
      const plan = planCoin(s.blue);
      const lag = coinSound(plan.impacts);
      const stage = box.querySelector('.coin-stage');
      plan.start = performance.now();
      animateCoin(stage, plan, lag);
      if (forge && !forge.dead) forge.coin(stage, plan, lag, blueSide).then((ok) => ok && stage.classList.add('fg'), () => 0);
      setTimeout(() => {
        if (coinPending !== resolve) return;
        box.classList.add('landed');
      }, plan.landMs + lag);
    });
  }
  /** 턴 시작 표시: 화면 가운데를 가로지르는 큰 띠 (내 턴 / 상대 턴). 끝나면 풀리는 Promise */
  let bannerTimer = 0;
  async function turnBanner(p) {
    await cutinIdle(); // 능력 컷인이 먼저 끝나야 한다
    while (pouch.busy()) await new Promise((r) => setTimeout(r, 50)); // 뽑은 구슬이 받침에 놓이는 것까지 보고
    const s = S_();
    if (!s || s.phase !== 'play') return;
    if (!prefOn('banner')) return new Promise((r) => setTimeout(r, 450)); // 표시를 끄면 잠깐만 멈춘다
    const mine = meOf(s);
    const me = mine === null || mine === p;
    const [en, ko] = mine === null ? [`PLAYER ${p + 1}`, `P${p + 1}의 턴`] : me ? ['YOUR TURN', '내 턴'] : ['ENEMY TURN', '상대 턴'];
    el.turnBanner.className = `turn-banner p${p} ${me ? 'mine' : 'enemy'}`;
    el.turnBanner.innerHTML = `<div class="tb-band"><span class="tb-flash"></span>
        <div class="tb-text"><small>TURN ${s.turn}</small><b>${en}</b><em>${ko}</em></div></div>`;
    const live = !!forge && !forge.dead;
    if (live) {
      el.turnBanner.classList.add('fg');
      forge.banner(el.turnBanner, teamSide(p)).catch(() => el.turnBanner.classList.remove('fg'));
    }
    sfx(me ? 'turn' : 'enemyTurn');
    clearTimeout(bannerTimer);
    await new Promise((r) => (bannerTimer = setTimeout(r, 1500)));
    el.turnBanner.classList.add('out');
    await new Promise((r) => setTimeout(r, 280));
    if (live && !cutinRunning) forge.stop();
    el.turnBanner.className = 'turn-banner hidden';
  }
  /** 단계가 열릴 때의 큰 글씨 */
  async function stageBanner(n) {
    const st = STAGES[n - 1];
    el.turnBanner.className = 'turn-banner p0 mine';
    el.turnBanner.innerHTML = `<div class="tb-band"><span class="tb-flash"></span>
        <div class="tb-text"><small>TUTORIAL</small><b>STAGE ${n}</b><em>${st.name}</em></div></div>`;
    const live = !!forge && !forge.dead;
    if (live) {
      el.turnBanner.classList.add('fg');
      forge.banner(el.turnBanner, 0).catch(() => el.turnBanner.classList.remove('fg'));
    }
    sfx('turn');
    clearTimeout(bannerTimer);
    await new Promise((r) => (bannerTimer = setTimeout(r, 1500)));
    el.turnBanner.classList.add('out');
    await new Promise((r) => setTimeout(r, 280));
    if (live && !cutinRunning) forge.stop();
    el.turnBanner.className = 'turn-banner hidden';
  }
  /** 단계를 깼다. done = 깬 단계 수, opened = 이번에 모두 깨서 새 모드가 열렸는지 */
  function stageClear(n, { done, opened }) {
    const last = n >= STAGES.length;
    if (!titled) sfx('win');
    titled = false;
    duckMusic(1);
    modal(
      '완료',
      clearHTML(n, done) + (opened ? '<b class="co-open">모든 단계를 마쳤습니다. 경쟁전과 빠른 대전이 열렸습니다!</b>' : ''),
      opened
        ? [{ label: '새로 열린 모드 보기', cls: 'primary', onClick: () => ctl.toMenu('play') }]
        : [...(last ? [] : [{ label: '다음 단계', cls: 'primary', onClick: () => ctl.startTrial(n + 1) }]), { label: '다시 하기', onClick: () => ctl.restart() }, { label: '단계 목록', onClick: () => ctl.toTrials() }],
    );
    el.modal.querySelector('.alert').className = 'alert result win stage-clear';
  }
  /** 실전 단계에서 졌다 */
  function stageFail(n) {
    const s = S_();
    if (!titled) sfx('lose');
    titled = false;
    duckMusic(1);
    modal('패배', `<span class="re-why">${endReason(s, 0)}<br>괜찮습니다. 몇 번이든 다시 할 수 있습니다.</span><span class="co-learned"><span>${s.winReason === 'chances' ? '처형 기회는 네 번뿐입니다. 구슬로 확인한 말부터 처형하세요' : '내 본체 옆에 상대 말이 다가오면 달아나거나 치환으로 숨기세요'}</span><span>정보 구슬의 결과는 메모로 남겨 두면 헷갈리지 않습니다</span></span>`, [
      { label: '다시 하기', cls: 'primary', onClick: () => ctl.startTrial(n) },
      { label: '단계 목록', onClick: () => ctl.toTrials() },
    ]);
    el.modal.querySelector('.alert').className = 'alert result lose';
  }
  function yourTurn() {
    const s = S_();
    if (s.phase === 'placement') toast('구슬을 장착할 차례입니다');
    else if (s.mode === 'online' && s.phase === 'play') toast('내 차례입니다', 'good');
  }

  // -- 실시간 매칭 화면 ------------------------
  // 찾는 동안은 맨 위에 작은 표시만 띄워 다른 화면을 쓰거나 연습을 할 수 있게 하고, 상대를 만나면 소개 창을 연다
  let match = null; // 찾는 중이거나 실패한 매칭 { kind, since, bad }. 친구에게 보낸 신청(kind: 'invite')도 같은 자리에 { who: 이름 } 으로 띄운다
  const MATCH_NAME = { ranked: '경쟁전', match: '빠른 대전', online: '친구 대전' };
  setInterval(() => match && !match.bad && tickMatch(), 500);
  function tickMatch() {
    const s = Math.floor((Date.now() - match.since) / 1000);
    el.pill.querySelector('time').textContent = `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`;
  }
  function openMatching(kind) {
    if (match?.kind === kind && !match.bad) return toast(`이미 ${MATCH_NAME[kind]} 상대를 찾고 있습니다`);
    match = { kind, since: Date.now(), bad: false };
    matchStatus('매칭중');
    tickMatch();
    start3D(); // 만나자마자 들어갈 수 있게 방을 미리 준비한다
    ctl.findMatch(kind);
  }
  /** 친구에게 대전을 신청했다: 답을 기다리는 동안 매칭과 같은 자리에 작게 띄운다 */
  function inviting(name) {
    match = { kind: 'invite', who: name, since: Date.now(), bad: false };
    matchStatus('님의 답을 기다리는 중');
    tickMatch();
    start3D();
  }
  /** 신청이 끝났다 (취소, 거절, 시간 초과). 까닭이 있으면 알린다 */
  function inviteEnd(text = '') {
    if (match?.kind === 'invite') (match = null), matchStatus('');
    if (text) toast(text, 'warn');
  }
  /** 상대와 이어졌다: 소개 창을 연다 */
  function matched(kind) {
    el.matching.querySelector('#matchTitle').textContent = MATCH_NAME[kind];
    matchStatus(kind === 'online' ? '친구와 이어졌습니다!' : '상대를 찾았습니다!', 'good');
  }
  /** text = 지금 하는 일. kind: '' = 찾는 중, 'good' = 상대를 만났다, 'bad' = 그만두게 된 까닭 */
  function matchStatus(text, kind = '') {
    const found = kind === 'good';
    const shut = el.matching.classList.contains('hidden');
    if (match) match.bad = kind === 'bad';
    el.pill.classList.toggle('hidden', !match || found);
    root.classList.toggle('queueing', !!match && !found);
    el.matching.classList.toggle('hidden', !found);
    el.menu.classList.toggle('meeting', found); // 메뉴를 걷고 문 앞에 두 사람만 세운다
    home.gate?.charge(found ? 1 : 0);
    if (found) {
      if (shut) el.matching.classList.remove('vs');
      el.matching.querySelector('#matchStatus').textContent = text;
      return;
    }
    if (!match) return;
    el.pill.classList.toggle('bad', match.bad);
    el.pill.querySelector('b').textContent = match.who || MATCH_NAME[match.kind];
    el.pill.querySelector('span').textContent = match.bad ? '매칭 실패' : text;
    el.pill.title = match.bad ? text : '';
    el.pill.querySelector('[data-match-retry]').hidden = !match.bad;
    el.pill.querySelector('[data-match-cancel]').textContent = match.bad ? '닫기' : '취소';
    if (match.bad) toast(text, 'warn'); // 까닭은 길 수 있어 알림으로 띄운다
  }
  /** 상대의 소개를 받았다: 두 사람의 이름과 티어를 나란히 보여 준다 */
  function showFoe(me, foe) {
    if (el.matching.classList.contains('hidden')) return;
    el.matching.querySelector('#matchVs').innerHTML = vsHTML(me, foe);
    el.matching.classList.add('vs');
    matchStatus(foe.bot ? '1분 동안 상대가 없어 AI와 겨룹니다' : '곧 시작합니다', 'good');
    sfx('meet');
  }
  /** 찾기를 그만두고 표시를 지운다 */
  function stopMatching() {
    if (!match) return;
    match = null;
    ctl.cancelMatch();
    matchStatus('');
  }

  /** 온라인 판을 연다: 매칭 표시를 거두고 문으로 들어간다 */
  function startMatch() {
    match = null;
    matchStatus('');
    enterGame();
  }

  // -- 차원문: 홈에서 게임으로 들어서기 ---------
  let entry = null; // 들어가는 중 { skip: 누르면 할 일, hush: 소리 줄이기, done }
  const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
  /** 창이 가려져 그리기가 멈춰도 게임이 붙잡히지 않게 끝나는 때를 정해 둔다 */
  const within = (p, ms) => Promise.race([p, sleep(ms)]);
  /** 게임 화면을 연다. 홈에서 오면 차원문으로 달려가 빛 속에서 방으로 나온 뒤 판 앞까지 걸어간다 (quick = 짧게). 끝나는 때는 entered() */
  function enterGame(quick = false) {
    if (entry) return;
    if (el.menu.classList.contains('hidden') || document.hidden || calm()) return showScreen('game');
    entry = { skip: null, hush: () => {}, done: null };
    entry.done = walkThrough(entry, quick ? 1700 : GO_MS, quick ? 2200 : 3000);
  }
  async function walkThrough(me, fly, walk) {
    const { gate } = home;
    const gone = () => entry !== me; // 그사이 상대가 나가 홈으로 돌아갔다
    el.veil.className = 'veil';
    el.menu.classList.add('entering');
    start3D();
    let flew = false;
    if (gate) {
      const sound = portalSound(fly / 1000);
      const from = performance.now();
      me.hush = sound.hush;
      me.skip = () => {
        gate.skip();
        if (performance.now() - from < fly * 0.9) sound.skip(); // 이미 문턱이면 소리는 그대로 이어진다
      };
      flew = await within(gate.enter(fly), fly + 700);
      if (gone()) return;
    }
    // 빛으로 덮인 사이에 화면을 바꾼다
    me.skip = null;
    if (!flew) {
      el.veil.classList.add('slow');
      void el.veil.offsetWidth;
    }
    el.veil.classList.add('lit');
    if (!flew) await sleep(300);
    if (gone()) return;
    el.game.classList.add('arriving');
    showScreen('game');
    await within(start3D(), 15000);
    if (gone()) return;
    fit();
    render();
    const there = b3 ? b3.walkIn(walk) : null;
    await within(new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r))), 300);
    if (gone()) return;
    el.veil.classList.add('off');
    const lift = sleep(there ? 1050 : 500);
    if (there) {
      me.skip = () => b3?.stopWalk();
      sleep(walk * 0.7).then(() => gone() || unveilUI());
      await within(there, walk + 700);
      if (gone()) return;
    }
    unveilUI();
    await lift;
    if (!gone()) endEntry();
  }
  /** 숨겨 두었던 게임 화면의 칸들을 떠올린다 */
  function unveilUI() {
    if (el.game.classList.contains('arriving')) el.game.classList.replace('arriving', 'arrived');
  }
  function endEntry() {
    entry = null;
    b3?.stopWalk();
    el.veil.className = 'veil hidden';
    el.menu.classList.remove('entering');
    el.game.classList.remove('arriving');
    setTimeout(() => el.game.classList.remove('arrived'), 700);
    home.gate?.rest();
  }
  const entered = () => entry?.done ?? Promise.resolve();
  el.veil.addEventListener('click', () => entry?.skip?.());
  window.addEventListener('keydown', (e) => {
    if (!entry) return;
    e.stopImmediatePropagation();
    if (!['Escape', 'Enter', ' '].includes(e.key)) return;
    e.preventDefault();
    if (!e.repeat) entry.skip?.();
  }, true);

  // -- 온라인 로비 -----------------------------
  let lobbyBusy = false; // 연결 시도 중 / 상대 대기 중
  const lobbyStatus = (text, kind = '') => {
    const p = el.lobby.querySelector('#lobbyStatus');
    p.textContent = text;
    p.className = `lobby-status ${kind}`;
  };
  function openLobby(prefill = '') {
    lobbyBusy = false;
    el.lobby.querySelector('#lobbyCode').classList.add('hidden');
    el.lobby.querySelectorAll('[data-lobby-host], [data-lobby-join]').forEach((b) => (b.disabled = false));
    const input = el.lobby.querySelector('#lobbyInput');
    input.value = prefill;
    lobbyStatus(prefill ? '받은 코드로 참가하려면 참가를 누르세요.' : '');
    el.lobby.classList.remove('hidden');
  }
  async function lobbyHost(btn) {
    if (lobbyBusy) return;
    lobbyBusy = true;
    btn.disabled = true;
    lobbyStatus('방을 만드는 중...');
    const res = await ctl.hostOnline();
    if (!res.ok) {
      lobbyBusy = false;
      btn.disabled = false;
      return lobbyStatus(res.error, 'bad');
    }
    const url = `${location.origin}${location.pathname}?room=${res.code}`;
    const box = el.lobby.querySelector('#lobbyCode');
    box.innerHTML = `<span class="code">${res.code}</span>
      <div class="lobby-link"><input readonly value="${url}" /><button class="btn" data-lobby-copy="${url}">링크 복사</button></div>`;
    box.classList.remove('hidden');
    lobbyStatus('상대가 들어오기를 기다리는 중... 이 창을 닫지 마세요.');
  }
  async function lobbyJoin(btn) {
    if (lobbyBusy) return;
    const code = el.lobby.querySelector('#lobbyInput').value;
    lobbyBusy = true;
    btn.disabled = true;
    lobbyStatus('방에 연결하는 중...');
    const res = await ctl.joinOnline(code);
    lobbyBusy = false;
    btn.disabled = false;
    if (!res.ok) return lobbyStatus(res.error, 'bad');
    lobbyStatus('연결되었습니다. 방장이 게임을 시작하는 중...', 'good');
  }
  el.lobby.addEventListener('keydown', (e) => {
    if (e.key === 'Enter' && e.target.id === 'lobbyInput') lobbyJoin(el.lobby.querySelector('[data-lobby-join]'));
  });

  // -- 턴 제한 시간 표시 ------------------------
  let clockDeadline = 0;
  let lastTick = -1;
  function setClock(deadline) {
    clockDeadline = deadline || 0;
    lastTick = -1;
    updateClock();
  }
  /** 본체와 함정 확정 (버튼 / 시간 초과 공통) */
  function finishSetup() {
    const picks = { reals: [...ui.setupPicks], traps: [...ui.setupTraps] };
    ui.setupPicks = [];
    ui.setupTraps = [];
    ui.setupStep = 'place';
    ui.selected = null;
    return ctl.confirmSetup(picks);
  }
  /** 단계별 제한 시간(초): 말 배치 / 본 게임 30초, 본체 고르기 / 함정 고르기 / 구슬 배치 10초 */
  const stepSeconds = (s) => ((s.phase === 'setup' && ui.setupStep !== 'place') || s.phase === 'order' || s.phase === 'placement' ? CONFIG.QUICK_SECONDS : CONFIG.TURN_SECONDS);
  /** 세팅 단계(말 배치 / 본체 / 함정 지정)의 마감 시각. 내가 조작할 수 있을 때만 잰다 */
  function setupDeadline(s) {
    if (entry || s.trial || s.phase !== 'setup' || V_().locked || s.real[s.setupPlayer].length) return 0; // 단계 모드는 시간을 재지 않는다
    const key = `${s.setupPlayer}|${ui.setupStep}`;
    if (!ui.setupClock[key]) ui.setupClock[key] = Date.now() + stepSeconds(s) * 1000;
    return ui.setupClock[key];
  }
  /** 시간이 다 되면 고르던 창(치환 등)은 닫는다. 항복이나 나가기를 묻는 창은 그대로 둔다 */
  const closeAsk = () => el.modal.dataset.keep || el.modal.classList.add('hidden');
  function setupTimeUp(s) {
    closeAsk();
    ui.selected = null;
    if (ui.setupStep === 'place') {
      ui.setupStep = 'real';
      toast('시간 초과 - 지금 배치로 확정하고 본체 고르기로 넘어갑니다', 'warn');
      return render();
    }
    // 본체 / 함정 지정 시간 초과: 고른 말은 그대로, 모자란 만큼 무작위로 채운다
    const trap = ui.setupStep === 'trap';
    const [picks, need] = trap ? [ui.setupTraps, CONFIG.TRAPS] : [ui.setupPicks, CONFIG.REALS];
    const pool = s.units.filter((u) => u.owner === s.setupPlayer && !ui.setupPicks.includes(u.id) && !picks.includes(u.id)).map((u) => u.id);
    while (picks.length < need && pool.length) picks.push(pool.splice(Math.floor(Math.random() * pool.length), 1)[0]);
    toast(trap ? '시간 초과 - 남은 함정을 무작위로 골라 확정합니다' : '시간 초과 - 남은 본체를 무작위로 고르고 함정 고르기로 넘어갑니다', 'warn');
    if (trap) return finishSetup();
    ui.setupStep = 'trap';
    render();
  }
  function updateClock() {
    const s = S_();
    const setupEnd = s ? setupDeadline(s) : 0;
    const deadline = setupEnd || clockDeadline;
    const on = !!deadline && !!s && (['order', 'placement', 'play'].includes(s.phase) || !!setupEnd);
    el.hudClock.classList.toggle('hidden', !on);
    el.turnClock.classList.toggle('hidden', !on);
    if (!on) return;
    if (setupEnd && Date.now() >= setupEnd) return setupTimeUp(s);
    const seat = setupEnd ? s.setupPlayer : s.current;
    const total = stepSeconds(s) * 1000;
    const leftMs = Math.max(0, deadline - Date.now());
    const sec = Math.ceil(leftMs / 1000);
    const frac = Math.min(1, leftMs / total);
    const cls = sec <= 5 ? 'crit' : sec <= 10 ? 'low' : '';
    for (const node of [el.hudClock, el.turnClock]) {
      node.className = `${node === el.hudClock ? 'hud-clock' : 'turn-clock'} p${seat} ${cls}`;
      node.querySelector('b').textContent = sec;
      node.style.setProperty('--left', frac.toFixed(4));
    }
    // 마지막 5초는 째깍 소리 (내 차례이거나 한 화면에서 번갈아 할 때만)
    const mine = meOf(s);
    if (sec <= 5 && sec > 0 && sec !== lastTick && (setupEnd || mine === null || mine === s.current)) sfx('tick');
    lastTick = sec;
  }
  setInterval(updateClock, 200);
  function timeUp(p, phase = 'play') {
    const s = S_();
    const mine = meOf(s);
    closeAsk();
    cancelSelection();
    const what = phase === 'order' ? '배치 순서를 무작위로 정합니다' : phase === 'placement' ? '구슬을 무작위 빈 칸에 놓습니다' : '턴이 자동으로 넘어갑니다';
    toast(mine === null || mine === p ? `시간 초과 - ${what}` : `${playerName(p)} 시간 초과`, 'warn');
  }

  // -- 능력 발동 컷인 (상대가 구슬을 쓰면 화면 가운데에 큰 카드로) --
  /** 화면에 보이는 색: 0 = 파랑(나), 1 = 빨강(상대) */
  const teamSide = (p) => {
    const me = meOf(S_());
    return me === null ? p : p === me ? 0 : 1;
  };
  const cutinQueue = [];
  let cutinRunning = null; // 진행 중이면 끝날 때 풀리는 Promise
  let cutinSkip = null;
  let sceneHeld = false; // 엔진이 판의 변화를 붙잡아 두고 장면을 기다리는 중
  /** 지금 3D 장면을 보여 줄 수 있는지 */
  const sceneReady = () => !!b3 && !calm() && !document.hidden && !el.game.classList.contains('hidden');
  if (import.meta.env.DEV) Object.assign(window, { __cutin: (ev) => cutin({ ev, card: true }), __banner: turnBanner });
  /** job = { ev, card(큰 카드), spec(3D 장면), text, after } 또는 { view(도감에서 고른 구슬) } */
  function cutin(job) {
    if (cutinQueue.viewing) cutinSkip?.(); // 도감 카드를 보고 있었으면 닫는다
    if (job.fin) titled = false;
    if (job.spec && !sceneHeld) {
      b3.armScene(job.spec); // 판이 먼저 바뀌어 보이지 않게 바로 붙잡는다
      job.armed = sceneHeld = true;
    }
    cutinQueue.push(job);
    if (!cutinRunning) cutinRunning = runCutins();
  }
  /** 3D 스킬 장면: 캔버스가 화면을 덮고, 카메라가 판 위로 날아갔다가 돌아온다 */
  async function playScene({ ev, spec, text, armed, strike }) {
    if (!sceneReady()) {
      b3?.dropScene();
      sceneHeld = false;
      return;
    }
    if (!armed) b3.armScene(spec);
    sceneHeld = true;
    const who = nameOf(S_(), ev.player);
    const slain = strike === 'slain';
    const [orb, top, name] = strike ? [`<span class="cn-orb ${slain ? 'blade' : 'trap'}"></span>`, `${who}의 처형`, slain ? '본체 처형' : '함정 발동'] : [`<span class="cn-orb">${CARD_ICON[ev.card]}</span>`, `${who}의 구슬`, CARD_DEFS[ev.card].name];
    const won = slain && spec.res === 1;
    // 남은 본체 표시: 하나가 깨져 꺼진다
    const souls = slain ? `<span class="sl-souls" style="--soul:${teamSide(1 - ev.player) ? 20 : 0}%;--pc:${teamSide(1 - ev.player) ? '#ff4a5b' : '#4f8dff'}">${Array.from({ length: Math.max(CONFIG.REALS, ev.left + 1) }, (_, k) => `<i class="pf-pip soul ${k < ev.left ? '' : k === ev.left ? 'lost' : 'off'}"></i>`).join('')}</span>` : '';
    el.cine.className = `cine t${teamSide(ev.player)}${slain ? ` slay ${won ? 'win' : 'lose'}` : ''}`;
    el.cine.innerHTML = `
      ${slain ? '<i class="fin-tone"></i><i class="sl-cut"></i>' : ''}<i class="cn-bar top"></i><i class="cn-bar bottom"></i>
      <div class="cn-cap" style="${strike ? '' : orbStyle(ev.card)}">
        ${orb}
        <span class="cn-name"><small>${top}</small><b>${name}</b></span>
      </div>
      ${text ? `<p class="cn-result ${text.tone}">${souls}<b>${text.main}</b><span>${text.sub}</span></p>` : ''}
      <span class="cn-skip">누르면 넘어갑니다</span>`;
    const hush = slain ? slaySound(won) : strike ? sprungSound(teamSide(ev.player) === 0) : skillSound(ev.card, spec.res, ev.moves?.length);
    const done = b3.playScene(el.cine, { onCue: slain ? (k) => k === 1 && el.cine.classList.add('hit') : null, onBeat: () => el.cine.classList.add('beat'), onLeave: () => el.cine.classList.add('leave') });
    cutinSkip = () => {
      cutinSkip = null;
      hush();
      el.cine.classList.add('leave');
      b3?.skipScene();
    };
    await done;
    cutinSkip = null;
    sceneHeld = false;
    el.cine.className = 'cine hidden';
    el.cine.innerHTML = '';
  }
  /** 마지막 장면: 본체가 드러나고, 큰 글씨가 승패를 알린다 */
  async function playFinale({ fin, spec, armed }) {
    if (!sceneReady()) {
      b3?.dropScene();
      sceneHeld = false;
      return;
    }
    if (!armed) b3.armScene(spec);
    sceneHeld = true;
    const { win, kill, lines } = fin;
    el.cine.className = `cine fin ${win ? 'win' : 'lose'}`;
    el.cine.innerHTML = `
      <i class="fin-tone"></i><i class="cn-bar top"></i><i class="cn-bar bottom"></i>
      <p class="fin-who"><small></small><b></b><span></span></p>
      <div class="fin-title"><p><small>${win ? 'VICTORY' : 'DEFEAT'}</small><b>${win ? '승리' : '패배'}</b><em>${endReason(S_(), meOf(S_()))}</em></p></div>
      <span class="cn-skip">누르면 넘어갑니다</span>`;
    const who = el.cine.querySelector('.fin-who');
    const title = el.cine.querySelector('.fin-title');
    const say = (line) => {
      if (!line) return;
      ['small', 'b', 'span'].forEach((t, i) => (who.querySelector(t).textContent = [line.top, line.main, line.sub][i]));
      pulse(who, 'on', 60000);
    };
    const live = !!forge && !forge.dead;
    duckMusic(0.3);
    const hush = finaleSound(fin, finaleTimes(kill, lines.length > 1));
    const done = b3.playScene(el.cine, {
      onCue(k) {
        if (k === 1) el.cine.classList.add('hit');
        if (k === 2) say(lines[0]);
        if (k === 3) say(lines[1]);
        if (k !== 4) return;
        titled = true;
        el.cine.classList.add('titled');
        sfx(win ? 'win' : 'lose');
        const show = () => title.classList.add('in');
        if (!live) return show();
        title.classList.add('fg');
        forge.finale(title, win).then(show, () => (title.classList.remove('fg'), show()));
      },
      onLeave: () => el.cine.classList.add('leave'),
    });
    cutinSkip = () => {
      cutinSkip = null;
      hush();
      el.cine.classList.add('leave');
      b3?.skipScene();
    };
    await done;
    cutinSkip = null;
    sceneHeld = false;
    if (live && title.classList.contains('fg')) forge.stop();
    el.cine.className = 'cine hidden';
    el.cine.innerHTML = '';
  }
  /** 치환 장면: 고른 두 말이 화면 가운데에서 크게 엇갈려 자리를 바꾼다 + 보드의 두 말 강조 */
  async function swapScene(ev) {
    const s = S_();
    const mine = meOf(s);
    const who = mine === null ? playerName(ev.player) : ev.player === mine ? '나' : s.mode === 'ai' ? '컴퓨터' : '상대';
    const unit = (id, side) => `
      <div class="sw-unit ${side}"><span class="sw-glow"></span><span class="sw-fig">${SHADOW_FIG}</span><b>${id}</b></div>`;
    forge?.cardEnd();
    el.cutin.className = `cutin swap p${ev.player}${forge && !forge.dead ? ' fg' : ''}`;
    el.cutin.innerHTML = `
      <div class="cutin-band"></div>
      <div class="sw-stage">
        <div class="sw-title"><small>${who}</small><b>${ev.remote ? '원격 치환' : '치환'}</b></div>
        <div class="sw-row">${unit(ev.a, 'a')}<span class="sw-x">${ICONS.swapArrows()}</span>${unit(ev.b, 'b')}<span class="sw-flash"></span></div>
        <p class="sw-note"><b>${ev.a}</b>와 <b>${ev.b}</b>의 정체를 맞바꿨습니다 - <em>진짜로 바꿨는지, 바꾸는 척만 했는지는 ${who}만 압니다</em></p>
      </div>
      <div class="cutin-skip">누르면 넘어갑니다</div>`;
    if (forge && !forge.dead) forge.swap(el.cutin, teamSide(ev.player));
    sfx('swap');
    // 보드 위 두 말도 함께 빛나게
    for (const id of [ev.a, ev.b]) {
      const d = unitEls.get(id);
      if (d) pulse(d, 'swap-hit', 3200);
    }
    await new Promise((done) => {
      const t = setTimeout(done, 2600);
      cutinSkip = () => {
        clearTimeout(t);
        done();
      };
    });
    cutinSkip = null;
  }

  /** 컷인이 모두 끝날 때까지 기다린다 (AI 가 다음 행동을 너무 빨리 하지 않도록) */
  const cutinIdle = () => cutinRunning || Promise.resolve();
  async function runCutins() {
    while (cutinQueue.length) {
      const job = cutinQueue.shift();
      if (job.fin) {
        await playFinale(job);
        continue;
      }
      if (job.strike) {
        await playScene(job);
        job.after?.();
        continue;
      }
      const { ev, spec, view } = job;
      const type = view || ev.card;
      const def = CARD_DEFS[type];
      if (!def) continue;
      if (!view && !job.card) {
        await playScene(job);
        job.after?.();
        continue;
      }
      cutinQueue.viewing = !!view;
      const live = !!forge && !forge.dead; // 금속 / 유리 카드 (C++). 안 되는 기기는 기존 카드
      el.cutin.className = `cutin ${view ? 'view' : `p${ev.player}`}${live ? ' fg' : ''}`;
      sfx(view ? 'draw' : 'cutin');
      el.cutin.innerHTML = `
        <div class="cutin-band"></div>
        ${view ? '' : `<div class="cutin-who"><small>${playerName(ev.player)}</small><b>발동</b></div>`}
        <div class="cutin-card" style="${orbStyle(type)}">${cardFace(type)}</div>
        <div class="cutin-skip">${view ? '누르면 닫힙니다' : '누르면 넘어갑니다'}</div>`;
      if (live) await forge.card(el.cutin, { type, side: view ? 2 : teamSide(ev.player) }).catch(() => el.cutin.classList.remove('fg'));
      await new Promise((done) => {
        const t = view ? 0 : setTimeout(done, spec ? 1450 : ev.type === 'swap' ? 1700 : 2600);
        cutinSkip = () => {
          clearTimeout(t);
          done();
        };
      });
      cutinSkip = null;
      // 치환: 카드 뒤에 두 말이 자리를 맞바꾸는 장면 (진짜든 가짜든 똑같이 보여 준다)
      const flat = !spec && !view && ev.type === 'swap';
      if (flat) await swapScene(ev);
      el.cutin.classList.add('out');
      if (live && !flat) forge.cardLeave();
      const scene = spec && playScene(job); // 카드가 흩어지는 동안 카메라는 이미 움직인다
      await new Promise((r) => setTimeout(r, 260));
      if (live) forge.cardEnd();
      el.cutin.className = 'cutin hidden';
      el.cutin.innerHTML = '';
      cutinQueue.viewing = false;
      await scene;
      job.after?.();
    }
    cutinRunning = null;
  }
  for (const node of [el.cutin, el.cine]) node.addEventListener('click', () => cutinSkip && cutinSkip());

  // -- 공개 API -------------------------------
  function reset() {
    pouch.finish();
    socketFx.finish();
    apBar.finish();
    ui = freshUI();
    logRead = 0;
    b3?.reset();
    unitEls.forEach((d) => d.remove());
    unitEls.clear();
    el.scanLayer.innerHTML = '';
    el.overlayLayer.innerHTML = '';
    el.fxSvg.innerHTML = '';
    el.log.innerHTML = '';
    el.dock.innerHTML = '';
    stopShow();
    cam.fresh();
    setClock(0);
    closeOverlays();
  }
  // -- 끊긴 연결을 다시 잇는 동안의 안내 (ms = 기다리는 시간, 0 = 닫기) --
  let relinkTimer = 0;
  function relink(ms, ranked = false) {
    clearInterval(relinkTimer);
    el.relink.classList.toggle('hidden', !ms);
    if (!ms) return void (el.relink.innerHTML = '');
    const until = Date.now() + ms;
    el.relink.innerHTML = `
      <div class="rl-box">
        <i class="rl-ring"><b></b></i>
        <h3></h3>
        <p>판과 시간을 그대로 멈춰 두었습니다.<br>이어지면 바로 계속합니다.</p>
        <span class="rl-bar"><i></i></span>
        <button class="btn" data-relink-quit>나가기</button>
        ${ranked ? '<small>지금 나가면 패배로 기록됩니다</small>' : ''}
      </div>`;
    const tick = () => {
      const left = Math.max(0, until - Date.now());
      el.relink.querySelector('h3').textContent = navigator.onLine === false ? '인터넷 연결이 끊겼습니다' : '상대와 다시 연결하는 중';
      el.relink.querySelector('.rl-ring b').textContent = Math.ceil(left / 1000);
      el.relink.querySelector('.rl-bar i').style.transform = `scaleX(${left / ms})`;
    };
    tick();
    relinkTimer = setInterval(tick, 200);
  }
  /** 카드와 장면을 그 자리에서 끝낸다 (홈으로 나가거나 새 판을 시작할 때) */
  function stopShow() {
    cutinQueue.length = 0;
    if (cutinSkip) cutinSkip();
    b3?.endScene();
    sceneHeld = false;
    titled = false;
    duckMusic(1);
    el.cine.classList.add('hidden');
  }
  function closeOverlays() {
    stopShow();
    relink(0);
    el.modal.classList.add('hidden');

    el.curtain.classList.add('hidden');
    el.rules.classList.add('hidden');
    el.lobby.classList.add('hidden');
    el.settings.classList.add('hidden');
    closeCodex();
    social.close();
    el.matching.classList.add('hidden');
  }
  function showScreen(name, view = 'main') {
    if (entry && name !== 'game') entry.hush(), endEntry(); // 들어가는 도중에 되돌아간다
    if (name !== 'game') coach.stop();
    el.menu.classList.toggle('hidden', name !== 'menu');
    el.game.classList.toggle('hidden', name !== 'game');
    setMusic(name === 'game' ? 'game' : 'home');
    if (name === 'menu') homeView(view);
    if (name === 'menu') forgeReady.then((f) => f && !f.dead && !el.menu.classList.contains('hidden') && f.home(el.menu));
    else forge?.homeEnd();
    if (name === 'game') {
      start3D();
      requestAnimationFrame(fit);
    }
  }

  return {
    render,
    playFx,
    toast,
    refreshHome: () => home.render(),
    friendsChanged: () => social.render(),
    friendAsk: social.asked,
    friendYes: social.accepted,
    invited: social.invited,
    uninvited: social.uninvited,
    inviting,
    inviteEnd,
    matched,
    /** 시작 로고가 끝나고 홈이 보일 때 */
    homeReady: forgeReady,
    /** 홈이 보이고 위에 열린 창이 없는지 */
    homeFree: () => !entry && !el.menu.classList.contains('hidden') && !root.querySelector('.overlay:not(.hidden)'),
    relink,
    inGame: () => !el.game.classList.contains('hidden'),
    curtain,
    gameOver,
    reset,
    showScreen,
    enterGame,
    entered,
    closeOverlays,
    coinToss,
    yourTurn,
    setClock,
    timeUp,
    cutinIdle,
    showing: () => !!cutinRunning,
    turnBanner,
    stageBanner,
    stageClear,
    stageFail,
    /** 잠긴 모드가 풀리는 장면을 다음에 홈이 보일 때 보여 준다 */
    unlockShow: () => home.unlock(() => sfx('unlock')),
    openLobby,
    lobbyStatus,
    openMatching,
    stopMatching,
    startMatch,
    matchStatus,
    showFoe,
    forfeit,
  };
}
