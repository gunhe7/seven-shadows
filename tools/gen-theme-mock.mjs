// theme-mock.css 생성: 시안의 금테 모서리 장식 / 머리말 문장 SVG 를 data URI 로 넣는다
import { writeFileSync } from 'node:fs';

const uri = (svg) => `url("data:image/svg+xml,${encodeURIComponent(svg.replace(/\s+/g, ' ').trim())}")`;
const GOLD = `<defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#fff3c4"/><stop offset=".35" stop-color="#e2b866"/><stop offset=".7" stop-color="#9a6a24"/><stop offset="1" stop-color="#f0cf86"/></linearGradient></defs>`;
// 모서리 장식 (왼쪽 위 기준 56x56): 두 겹 꺾쇠 + 덩굴 + 마름모 보석
const cornerBody = `
  <path d="M2 54V15Q2 2 15 2H54" fill="none" stroke="url(#g)" stroke-width="2.2"/>
  <path d="M8 54V19Q8 8 19 8H54" fill="none" stroke="url(#g)" stroke-width="1" opacity=".55"/>
  <path d="M13 30c0-9 4-15 12-17M30 13c-6 1-10 5-11 10c-1 4 2 6 5 4" fill="none" stroke="url(#g)" stroke-width="1.4" stroke-linecap="round"/>
  <path d="M8.5 1.5L15.5 8.5L8.5 15.5L1.5 8.5Z" fill="url(#g)" stroke="#2a1a06" stroke-width=".8"/>
  <path d="M8.5 5L12 8.5L8.5 12L5 8.5Z" fill="#b48cff" opacity=".9"/>`;
const corner = (t) => uri(`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 56 56">${GOLD}<g transform="${t}">${cornerBody}</g></svg>`);
const TL = corner('');
const TR = corner('translate(56 0) scale(-1 1)');
const BL = corner('translate(0 56) scale(1 -1)');
const BR = corner('translate(56 56) scale(-1 -1)');
// 머리말 문장: 금테 육각 + 보라 별
const EMBLEM = uri(`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32">${GOLD}
  <defs><radialGradient id="v" cx=".5" cy=".45" r=".6"><stop offset="0" stop-color="#e9dcff"/><stop offset=".35" stop-color="#9b6bff"/><stop offset="1" stop-color="#2a1660"/></radialGradient></defs>
  <path d="M16 1.5L28.5 8.75V23.25L16 30.5L3.5 23.25V8.75Z" fill="#140c26" stroke="url(#g)" stroke-width="1.8"/>
  <path d="M16 5.5L25 10.7V21.3L16 26.5L7 21.3V10.7Z" fill="none" stroke="url(#g)" stroke-width=".7" opacity=".6"/>
  <path d="M16 7.5L18 14L24.5 16L18 18L16 24.5L14 18L7.5 16L14 14Z" fill="url(#v)"/>
  <circle cx="16" cy="16" r="1.6" fill="#fff"/></svg>`);
// 원판 바깥의 마름모 가시
const SPIKE = uri(`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 40 40">${GOLD}
  <path d="M20 1L25 15L39 20L25 25L20 39L15 25L1 20L15 15Z" fill="url(#g)" stroke="#2a1a06" stroke-width=".8"/>
  <path d="M20 9L22.5 17.5L31 20L22.5 22.5L20 31L17.5 22.5L9 20L17.5 17.5Z" fill="#fff6d8" opacity=".75"/></svg>`);
// 제목 위 별 장식
const STAR = uri(`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 60 30">${GOLD}
  <path d="M30 0L33 12L44 15L33 18L30 30L27 18L16 15L27 12Z" fill="url(#g)"/>
  <path d="M2 15H22M38 15H58" stroke="url(#g)" stroke-width="1"/></svg>`);

// 거친 돌 / 가죽 결: 잡음에 빛을 비스듬히 비춘 무늬 (이어 붙여도 이음매가 없다)
const STONE = uri(`<svg xmlns="http://www.w3.org/2000/svg" width="280" height="280"><filter id="s" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB"><feTurbulence type="fractalNoise" baseFrequency=".0214 .0286" numOctaves="5" seed="7" stitchTiles="stitch"/><feDiffuseLighting surfaceScale="2.6" diffuseConstant="1" lighting-color="#a995e8"><feDistantLight azimuth="235" elevation="42"/></feDiffuseLighting></filter><rect width="280" height="280" filter="url(#s)" opacity=".2"/></svg>`);

const PANELS = ['#game .team-plate', '#game .wheel-dock', '#game .wheel-panel', '#game .log-panel', '#game .turn-panel'];
const P = PANELS.join(',\n');

const css = `/* ======================================================================
   시안 테마: 금테 모서리 장식 + 반투명 보라 유리 패널 + 금속 광택 (내용은 그대로, 모양만)
   tools/gen-theme-mock.mjs 로 만든 파일 (직접 고치지 말고 생성기를 고친 뒤 다시 만든다)
   ====================================================================== */

:root { --stone: ${STONE}; }

/* -- 배경: 석상과 기둥이 있는 홀. 가장자리만 살짝 어둡게 -- */
.v-game .v-art { filter: brightness(0.92) saturate(1.08) !important; background-position: 50% 40% !important; }
.v-game .v-vignette { background: radial-gradient(120% 90% at 50% 45%, transparent 55%, rgba(4, 2, 10, 0.55) 100%) !important; }

/* -- 공통 패널: 반투명 보라 유리 + 두 겹 금테 + 네 모서리 장식 + 위쪽 빛줄 -- */
${P} {
  background:
    ${TL} left 3px top 3px / 46px 46px no-repeat,
    ${TR} right 3px top 3px / 46px 46px no-repeat,
    ${BL} left 3px bottom 3px / 46px 46px no-repeat,
    ${BR} right 3px bottom 3px / 46px 46px no-repeat,
    linear-gradient(90deg, transparent 15%, rgba(255, 226, 160, 0.75) 50%, transparent 85%) center top / 100% 1px no-repeat,
    linear-gradient(118deg, rgba(255, 244, 214, 0.1) 0%, rgba(255, 255, 255, 0.025) 14%, transparent 26%, transparent 72%, rgba(150, 110, 255, 0.07) 100%),
    radial-gradient(120% 70% at 50% 0%, rgba(92, 58, 170, 0.26), transparent 60%),
    radial-gradient(140% 120% at 50% 40%, transparent 45%, rgba(0, 0, 0, 0.5)),
    var(--stone) 0 0 / 280px 280px,
    linear-gradient(180deg, rgba(20, 13, 40, 0.9), rgba(7, 5, 16, 0.94)) !important;
  border: 1px solid rgba(206, 164, 92, 0.62) !important;
  border-radius: 8px !important;
  box-shadow:
    inset 1px 1px 0 1px rgba(255, 238, 196, 0.2),
    inset 0 0 0 2px rgba(0, 0, 0, 0.75),
    inset 0 0 0 4px rgba(206, 164, 92, 0.12),
    inset 0 0 30px rgba(120, 80, 220, 0.12),
    0 0 0 1px rgba(0, 0, 0, 0.55),
    0 0 26px rgba(120, 70, 230, 0.2),
    0 12px 30px rgba(0, 0, 0, 0.6) !important;
  -webkit-backdrop-filter: blur(3px); backdrop-filter: blur(3px);
}

/* -- 패널 머리말: 문장 + 세리프 제목 (왼쪽 정렬) -- */
#game .dock-head { display: flex; flex-direction: column; align-items: flex-start; text-align: left; padding: 2px 4px 10px; border-bottom: 1px solid rgba(206, 164, 92, 0.18); margin-bottom: 2px; }
#game .dock-head b, #game .panel-head .label, #game .tray-label {
  display: inline-flex; align-items: center; gap: 10px;
  font-family: var(--serif); font-weight: 800; color: #f4ead2; letter-spacing: 0.02em;
  text-shadow: 0 1px 0 #000, 0 0 12px rgba(160, 120, 255, 0.35);
}
#game .dock-head b { font-size: 21px; }
#game .panel-head .label { font-size: 17px; }
#game .dock-head b::before, #game .panel-head .label::before, #game .tray-label::before {
  content: ''; flex: none; width: 30px; height: 30px; background: ${EMBLEM} center / contain no-repeat;
  filter: drop-shadow(0 0 6px rgba(150, 100, 255, 0.55));
}
#game .tray-label::before { width: 22px; height: 22px; }
#game .panel-head .label::before { width: 24px; height: 24px; }
#game .dock-head small { color: #c9bfdc; font-size: 12.5px; line-height: 1.5; margin-top: 4px; }
#game .panel-head { border-bottom: 1px solid rgba(206, 164, 92, 0.18); }

/* -- 팀 판: 큰 원형 초상 + 두꺼운 금 고리 -- */
#game .team-plate { opacity: 0.9; }
#game .team-plate.active { opacity: 1; border-color: color-mix(in srgb, var(--pc) 45%, #f2d48e) !important; }
#game .plate-portrait {
  box-shadow: 0 0 0 2px #0a0810, 0 0 0 5px #d6ad63, 0 0 0 6px #6b4716, 0 0 0 8px #0a0810, 0 0 22px color-mix(in srgb, var(--pc) 60%, transparent);
}
#game .plate-portrait::after {
  content: ''; position: absolute; inset: 0; border-radius: 50%; pointer-events: none;
  background: radial-gradient(60% 40% at 35% 18%, rgba(255, 255, 255, 0.35), transparent 70%);
}
#game .plate-id b {
  background: linear-gradient(180deg, #ffffff, #e9dcc0 45%, #c9a25b); -webkit-background-clip: text; background-clip: text; color: transparent;
  text-shadow: none; filter: drop-shadow(0 1px 0 #000);
}
#game .plate-stats { border-top: 1px solid rgba(206, 164, 92, 0.22); padding-top: 6px; justify-content: space-around; color: #efe4c8; }
@media (min-width: 761px) and (min-height: 821px) {
  #game .team-plate { grid-template-columns: 78px minmax(0, 1fr); column-gap: 16px; }
  #game .team-plate.p1 { grid-template-columns: minmax(0, 1fr) 78px; }
  #game .plate-portrait { width: 78px; height: 78px; }
}

/* -- 제목: 은빛에서 금빛으로 흐르는 금속 글자 + 위 별 장식 -- */
#game .hud-title {
  position: relative;
  background: linear-gradient(180deg, #ffffff 0%, #f1ebff 28%, #b7a6da 50%, #f6dc9a 68%, #b07e2c 88%, #f3d58e 100%);
  -webkit-background-clip: text; background-clip: text; color: transparent; letter-spacing: 0.04em;
  filter: drop-shadow(0 2px 0 #000) drop-shadow(0 0 14px rgba(150, 100, 255, 0.55)) drop-shadow(0 0 2px rgba(255, 220, 150, 0.5));
}
#game .hud-title::before {
  content: ''; position: absolute; left: 50%; top: -0.42em; width: 1.4em; height: 0.7em; transform: translateX(-50%);
  background: ${STAR} center / contain no-repeat; filter: drop-shadow(0 0 6px rgba(255, 210, 120, 0.7));
}
#game .hud-title i {
  height: 12px;
  background:
    linear-gradient(45deg, transparent 33%, #f6dc9a 34% 66%, transparent 67%) right center / 12px 12px no-repeat,
    linear-gradient(90deg, transparent, rgba(160, 110, 255, 0.9) 45%, #e8c477) left center / calc(100% - 14px) 2px no-repeat;
  filter: drop-shadow(0 0 4px rgba(150, 100, 255, 0.8));
}

/* -- 모드 / 턴 표시: 금테 탭 -- */
#game .hud-mode, #game .hud-turn {
  padding: 4px 16px; border: 1px solid rgba(206, 164, 92, 0.55); border-radius: 4px;
  background: linear-gradient(180deg, rgba(34, 24, 62, 0.9), rgba(12, 8, 26, 0.9));
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.08), 0 0 10px rgba(120, 70, 230, 0.25); color: #efe2c3;
}
#game .hud-mode::before, #game .hud-mode::after, #game .hud-turn::before, #game .hud-turn::after { display: none !important; }
#game .hud-sub::before { background: linear-gradient(180deg, #fff1c4, #e0b35c 35%, #8f5f1f 60%, #f0cf86) !important; }
#game .hud-sub::after { background: radial-gradient(110% 130% at 50% 0%, #6a4514, #1c1206 72%) !important; }

/* -- 남은 시간 막대: 보라 빛줄 -- */
#game .hud-clock .hc-bar { background: rgba(10, 6, 22, 0.85); box-shadow: inset 0 0 0 1px rgba(206, 164, 92, 0.35); border-radius: 4px; }
#game .hud-clock .hc-bar i { background: linear-gradient(90deg, #3b25b8, #7b4dff 55%, #d9c2ff) !important; box-shadow: 0 0 10px rgba(140, 90, 255, 0.85); border-radius: 4px; }
#game .hud-clock b { color: #fff; text-shadow: 0 0 10px rgba(160, 120, 255, 0.8), 0 2px 0 #000; }

/* -- 안내 띠: 양 끝이 화살촉인 금테 띠 -- */
#game .hint {
  position: relative; isolation: isolate; background: none !important; border: 0 !important; overflow: visible;
  padding-left: 34px; padding-right: 34px;
}
#game .hint::before, #game .hint::after { content: ''; position: absolute; z-index: -1; pointer-events: none; }
#game .hint::before {
  inset: 0; background: linear-gradient(90deg, #8a6226, #f6dc9a 20%, #c9a25b 50%, #f6dc9a 80%, #8a6226);
  clip-path: polygon(0 50%, 20px 0, calc(100% - 20px) 0, 100% 50%, calc(100% - 20px) 100%, 20px 100%);
}
#game .hint::after {
  inset: 1.5px 2px; background: linear-gradient(180deg, rgba(30, 20, 56, 0.97), rgba(10, 7, 22, 0.97));
  clip-path: polygon(0 50%, 19px 0, calc(100% - 19px) 0, 100% 50%, calc(100% - 19px) 100%, 19px 100%);
}
#game .hint b { background: linear-gradient(180deg, #fff1c4, #e2b866 50%, #a8782a) !important; color: #241405 !important; box-shadow: 0 0 10px rgba(240, 190, 90, 0.45) !important; }

/* -- 판: 칸을 어두운 흑요석처럼, 금 홈은 그대로 -- */
#game .cell, #game .cell.alt { background-image: linear-gradient(rgba(12, 8, 26, 0.5), rgba(12, 8, 26, 0.5)), var(--tx0); }
#game .cell.tx1 { background-image: linear-gradient(rgba(12, 8, 26, 0.5), rgba(12, 8, 26, 0.5)), var(--tx1); }
#game .cell.tx2 { background-image: linear-gradient(rgba(12, 8, 26, 0.5), rgba(12, 8, 26, 0.5)), var(--tx2); }
#game .cell.tx3 { background-image: linear-gradient(rgba(12, 8, 26, 0.5), rgba(12, 8, 26, 0.5)), var(--tx3); }
#game .col-labels span, #game .row-labels span { color: #e9dcc0; text-shadow: 0 1px 0 #000, 0 0 8px rgba(160, 120, 255, 0.6); }

/* -- 원판: 바깥 링에 금 마름모 가시 + 보랏빛 후광 -- */
#game .wheel.shared::before {
  content: ''; position: absolute; inset: -6%; border-radius: 50%; pointer-events: none; z-index: 0;
  background: radial-gradient(closest-side, transparent 84%, rgba(150, 100, 255, 0.35) 92%, transparent 100%);
}
#game .wheel-spikes { position: absolute; inset: 0; pointer-events: none; z-index: 3; }
#game .wheel-spikes i {
  position: absolute; width: 13%; height: 13%; background: ${SPIKE} center / contain no-repeat;
  filter: drop-shadow(0 0 6px rgba(255, 210, 120, 0.85));
}
#game .wheel-spikes .e { right: -7.5%; top: 43.5%; }
#game .wheel-spikes .w { left: -7.5%; top: 43.5%; }
#game .wheel-spikes .s { left: 43.5%; bottom: -7.5%; }
#game .trigger-plaque { background: linear-gradient(180deg, #fff1c4, #e2b866 45%, #a8782a) !important; color: #241405 !important; box-shadow: 0 0 0 1px #4a3110, 0 0 14px rgba(240, 190, 90, 0.6) !important; }

/* -- 보유 구슬: 머리말 + 움푹 들어간 빈 구멍들 -- */
#game .tray {
  background: linear-gradient(180deg, rgba(20, 14, 40, 0.85), rgba(8, 5, 18, 0.9)) !important;
  border: 1px solid rgba(206, 164, 92, 0.45) !important; border-radius: 8px !important;
  box-shadow: inset 0 0 0 1px rgba(0, 0, 0, 0.6), inset 0 0 20px rgba(0, 0, 0, 0.5) !important;
}
#game .tray-label { font-size: 15px; }
#game .tray .pile { display: none; }
#game .wheel-panel, #game .log-panel { padding-bottom: 12px !important; }
@media (min-width: 761px) {
  #game .hand-slot .tray { display: flex !important; flex-direction: column; align-items: stretch; gap: 4px; padding: 8px 10px 10px !important; }
  #game .hand-slot .tray-label { display: inline-flex !important; position: static !important; font-size: 14px; color: #f4ead2; }
}
@media (min-width: 761px) {
  #game .hand-slot .hand { display: flex !important; flex-wrap: wrap; justify-content: center; gap: 8px; min-height: 0 !important; padding: 6px 0 2px; }
  #game .hand-slot .hand .card, #game .hand-sock { width: 40px !important; height: 40px !important; flex: none; }
}
#game .hand-sock {
  display: block; border-radius: 50%;
  background: radial-gradient(circle at 50% 38%, #1a1230, #07050e 70%);
  box-shadow: inset 0 3px 7px rgba(0, 0, 0, 0.95), inset 0 -1px 0 rgba(255, 255, 255, 0.06), 0 0 0 1px rgba(206, 164, 92, 0.35), 0 1px 0 rgba(255, 255, 255, 0.05);
}

/* -- 발동 구슬 카드: 구슬 색으로 빛나는 금테 -- */
#game .dock-card {
  border: 1px solid color-mix(in srgb, var(--tint) 55%, #e2b866) !important; border-radius: 8px !important;
  background: radial-gradient(90% 120% at 0% 50%, color-mix(in srgb, var(--tint) 22%, transparent), transparent 60%), linear-gradient(180deg, rgba(22, 15, 44, 0.92), rgba(9, 6, 20, 0.94)) !important;
  box-shadow: inset 0 0 0 1px rgba(0, 0, 0, 0.6), 0 0 18px color-mix(in srgb, var(--tint) 35%, transparent) !important;
}
#game .dock-card .dock-text small { color: color-mix(in srgb, var(--tint) 70%, #fff); font-weight: 800; }
#game .dock-card .dock-text b { font-size: 18px; color: #fff; text-shadow: 0 0 10px color-mix(in srgb, var(--tint) 60%, transparent); }

/* -- 도착 순서 / 전투 기록 줄 -- */
#game .arrivals li { border-bottom: 1px solid rgba(206, 164, 92, 0.1); }
#game .arrivals li b { font-family: 'Cinzel', var(--serif); color: #f3d58e; }
#game .log .entry { background: linear-gradient(90deg, rgba(30, 20, 58, 0.7), rgba(10, 7, 22, 0.55)) !important; border: 1px solid rgba(206, 164, 92, 0.16); border-radius: 6px; }
#game .log .log-ic {
  border-radius: 50%; box-shadow: 0 0 0 1px rgba(206, 164, 92, 0.55), inset 0 0 8px rgba(120, 80, 220, 0.5);
  background: radial-gradient(circle at 50% 35%, #2a1d52, #0b0818) !important;
}

/* -- 아래 행동 바: 금테 버튼, 능력 버튼은 구슬 빛, 턴 종료는 반짝이는 금 -- */
#game .turn-panel .gbtn {
  background: linear-gradient(180deg, rgba(44, 32, 80, 0.95), rgba(14, 10, 28, 0.96)) !important;
  border: 1px solid rgba(206, 164, 92, 0.5) !important; border-radius: 8px !important;
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.1), inset 0 0 0 1px rgba(0, 0, 0, 0.6), 0 4px 12px rgba(0, 0, 0, 0.5) !important;
}
#game .turn-panel .gbtn .gb-ic { color: #f0dcae; filter: drop-shadow(0 0 4px rgba(255, 220, 150, 0.45)); }
#game .turn-panel .gbtn:not(:disabled):hover { border-color: #f6dc9a !important; box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.14), 0 0 16px rgba(240, 190, 90, 0.4) !important; }
#game .turn-panel .gbtn.hero {
  background: radial-gradient(70% 140% at 18% 50%, color-mix(in srgb, var(--tint, #9b6bff) 38%, transparent), transparent 70%), linear-gradient(180deg, rgba(50, 34, 20, 0.96), rgba(18, 11, 6, 0.97)) !important;
  border: 1.5px solid #e9c277 !important;
  box-shadow: inset 0 1px 0 rgba(255, 240, 200, 0.35), inset 0 0 0 1px rgba(0, 0, 0, 0.6), 0 0 20px color-mix(in srgb, var(--tint, #9b6bff) 45%, transparent), 0 0 10px rgba(240, 190, 90, 0.35) !important;
}
#game .turn-panel .gb-cost.free { background: linear-gradient(180deg, #fff1c4, #e2b866 50%, #a8782a) !important; color: #241405 !important; border-radius: 4px; box-shadow: 0 0 8px rgba(240, 190, 90, 0.5); }
#game .turn-panel .btn.primary.block {
  background: linear-gradient(180deg, #fff2c2 0%, #f3cd72 22%, #d9a246 55%, #9c6721 85%, #c99442 100%) !important;
  color: #2a1606 !important; text-shadow: 0 1px 0 rgba(255, 240, 200, 0.7) !important;
  border: 1px solid #fff0c0 !important; border-radius: 8px !important;
  box-shadow: inset 0 2px 0 rgba(255, 255, 255, 0.65), inset 0 -3px 0 rgba(80, 40, 0, 0.35), 0 0 0 1px #4a2c08, 0 0 24px rgba(240, 190, 90, 0.5) !important;
}
#game .turn-panel .btn.primary.block:not(:disabled):hover { filter: brightness(1.08); }
#game .turn-panel .btn.primary.block::before { display: none !important; }
#game .turn-panel .btn.primary.block:disabled { filter: saturate(0.4) brightness(0.6); }
#game .turn-panel .panel-head { border-bottom: 1px solid rgba(206, 164, 92, 0.2); }
`;

const SHORT = `
/* -- 낮은 화면(가로 휴대폰 등): 머리말 / 구멍을 줄여 원판 자리를 넓힌다 -- */
@media (min-width: 761px) and (max-height: 720px) {
  #game .dock-head { padding-bottom: 6px; }
  #game .dock-head small { display: none; }
  #game .dock-head b { font-size: 17px; }
  #game .dock-head b::before { width: 24px; height: 24px; }
  #game .hand-slot .hand { gap: 6px; padding: 2px 0 0; }
  #game .hand-slot .hand .card, #game .hand-sock { width: 32px !important; height: 32px !important; }
  #game .hand-slot .tray { padding: 5px 8px 7px !important; gap: 2px; }
  #game .hand-slot .tray-label { font-size: 12.5px; }
  #game .hand-slot .tray-label::before { width: 18px; height: 18px; }
}
`;
writeFileSync(process.argv[2], css + SHORT);
console.log('wrote', css.length);
