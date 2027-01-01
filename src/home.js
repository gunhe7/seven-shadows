// 홈 화면: 위쪽 메뉴 띠 / 가운데 배경과 모드 카드 / 오른쪽 프로필 기둥, 그리고 경쟁전 화면.
// 금속 판과 큰 글씨는 forge.js 가 그린다: fp = 판을 그릴 자리, ft = 돋을새김으로 바꿀 글자.
import { ICONS, asset, orbStyle, SHADOW_URLS } from './icons.js';
import { CARD_DEFS } from './cards.js';
import { TIERS, PLACEMENTS, NAME_MAX, TRIALS, rankOf, profile, setName, unlocked, botPlays } from './rank.js';
import { STAGES } from './trial.js';
import { gems } from './coach.js';
import * as Cloud from './cloud.js';
import { createGate } from './gate3d.js';
import { NATIVE, WINDOWS, HERE } from './app.js';

const L = 'fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"';
const ic = (d) => `<svg class="ic" viewBox="0 0 24 24" aria-hidden="true">${d}</svg>`;
export const ICON = {
  pen: ic(`<path d="M5 19l1-4L16 5l3 3L9 18z" ${L}/><path d="M14 7l3 3" ${L}/>`),
  ai: ic(`<path d="M12 3l7 4v8l-7 6-7-6V7z" ${L}/><path d="M8.5 11.5l2.5 1M15.500 11.500l-2.500 1" ${L}/>`),
  match: ic(`<path d="M5 4l10 11M19 4L9 15M4 15l5 5M20 15l-5 5M6.500 17.500L4 20M17.500 17.500L20 20" ${L}/>`),
  ranked: ic(`<path d="M4 8l4 3 4-6 4 6 4-3-2 9H6z" ${L}/><path d="M7 20h10" ${L}/>`),
  online: ic(`<circle cx="8.500" cy="9" r="3" ${L}/><circle cx="16.500" cy="10" r="2.400" ${L}/><path d="M3.500 19c0-3 2-5 5-5s5 2 5 5M15 14.500c3 0 5 1.700 5 4.500" ${L}/>`),
  shield: ic(`<path d="M12 3.500l7 2.500v5.500c0 4.500-3 7.500-7 9-4-1.500-7-4.500-7-9V6z" ${L}/>`),
  flame: ic(`<path d="M12 3c1 4 5 5.500 5 10.500a5 5 0 0 1-10 0c0-2 1-3.300 2-4.500.3 1.500 1 2 1.700 2C11.500 8.500 11 6 12 3z" ${L}/>`),
  bars: ic(`<path d="M5 20v-5M10 20v-8M15 20V8.500M20 20V4" ${L}/>`),
  check: ic(`<path d="M5 12.5l4.700 4.700L19 7.500" fill="none" stroke="currentColor" stroke-width="3.4" stroke-linecap="round" stroke-linejoin="round"/>`),
  copy: ic(`<path d="M9 8.500h10.500V20H9z" ${L}/><path d="M15 8.500V4H4.500v11.500H9" ${L}/>`),
  add: ic(`<circle cx="9.500" cy="8.500" r="3.500" ${L}/><path d="M3.500 19.500c0-3.300 2.500-5.500 6-5.500 1.600 0 3 .4 4 1.200M17.500 13.500v7M14 17h7" ${L}/>`),
  exit: ic(`<path d="M10 4H5v16h5M14 8l4 4-4 4M18 12H9" ${L}/>`),
  power: ic(`<path d="M12 3.500v8" ${L}/><path d="M7.200 6.800a7.300 7.300 0 1 0 9.600 0" ${L}/>`),
};

// -- 티어 휘장 ------------------------------
const RANK_ART = ['rank-bronze.webp', 'rank-silver.webp', 'rank-gold.webp', 'rank-platinum.webp', 'rank-diamond.webp', 'rank-master.webp', 'rank-grandmaster.webp', 'rank-champion.webp'].map(asset);
const RANK_NONE = asset('rank-none.webp');
export const emblemUrl = (r) => (r.tier < 0 ? RANK_NONE : RANK_ART[r.tier]);
export const emblem = (r, cls = '') => `<img class="rk ${cls}" src="${emblemUrl(r)}" alt="${r.label}" draggable="false">`;
export const esc = (s) => String(s).replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`);

// -- 모드 카드 ------------------------------
const MODES = [
  { mode: 'trial', art: asset('card-trial-2.webp'), tag: '처음이라면', tint: '#9a7a1c', x: '5%', name: '단계 모드', text: '구슬 17가지를 직접 써 보며 규칙을 익힙니다.' },
  { mode: 'ranked', art: asset('card-ranked.webp'), tag: '티어', tint: '#a8551a', x: '50%', name: '경쟁전', text: '이기면 진행도가 오르고, 티어가 올라갑니다.' },
  { mode: 'match', art: asset('card-match.webp'), tag: '실시간', tint: '#5b3bb8', x: '46%', name: '빠른 대전', text: '지금 접속한 사람과 바로 겨룹니다.' },
  { mode: 'ai', art: asset('card-ai.webp'), tag: '연습', tint: '#9c2430', x: '82%', name: '컴퓨터와 대전', text: '추리하는 컴퓨터를 상대로 연습합니다.' },
  { mode: 'online', art: asset('card-friend.webp'), tag: '친구', tint: '#1f52b0', x: '20%', name: '친구와 대전', text: '방 코드나 링크를 보내 초대합니다.' },
];
/** 바로 시작하지 않고 홈의 다른 화면을 먼저 보여 주는 모드: 단계 목록, 내 티어 */
const OPENS = { trial: 'trial', ranked: 'rank' };
const modeCard = (m) => /* html */ `
<button class="mode-card fp big" data-card-id="${m.mode}" ${OPENS[m.mode] ? `data-nav="${OPENS[m.mode]}"` : `data-mode="${m.mode}"`} style="--tag:${m.tint}">
  <span class="mc-art"><i style="background-image:url('${m.art}');background-position:${m.x}"></i>${m.mode === 'ranked' ? '<span class="mc-rank" data-emblem></span>' : ''}</span>
  <span class="mode-tag">${m.tag}</span>
  <b class="ft">${m.name}</b><small class="ft">${m.text}</small>
</button>`;

/** 잠긴 모드에 두르는 쇠사슬과 자물통 */
const LOCK = (n) => `<span class="mc-lock"><i class="ch a"></i><i class="ch b"></i><i class="seal"></i><em>단계 모드 ${n} / ${TRIALS}</em></span>`;
const stageCard = (st, i, done) => {
  const state = i < done ? 'done' : i === done ? 'next' : 'locked';
  return /* html */ `
<button class="mode-card fp st-card ${state}" data-trial="${i + 1}">
  <span class="mc-art"><i style="background-image:url('${asset(st.art)}')"></i>${state === 'done' ? `<span class="st-mark">${ICON.check}</span>` : state === 'locked' ? '<span class="mc-lock"><i class="seal"></i></span>' : ''}${st.orbs ? `<span class="st-orbs">${st.orbs.map((t) => `<i class="st-orb" style="${orbStyle(t)}" title="${CARD_DEFS[t].name}"></i>`).join('')}</span>` : ''}</span>
  <span class="mode-tag">${i + 1}단계</span>
  <b class="ft">${st.name}</b><small class="ft">${st.brief}</small>
</button>`;
};
/** 단계 목록 */
const trialHTML = (p) => /* html */ `
<h2 class="section-title ft">단계 모드</h2>
<div class="tr-top">${gems(p.trial)}<p>${p.trial >= TRIALS ? '모든 단계를 마쳤습니다. 언제든 다시 해 볼 수 있습니다.' : `열 단계를 모두 깨면 <b>경쟁전</b>과 <b>빠른 대전</b>이 열립니다.`}</p></div>
<div class="lb-stages">${STAGES.map((st, i) => stageCard(st, i, p.trial)).join('')}</div>`;

/** 배경: 차원문이 열린 회랑. gate3d.js 가 3D 로 그리고, 그리기 전이나 WebGL2 가 없는 곳에서는 같은 자리에 구운 그림이 보인다 */
const HALL = /* html */ `
<div class="v-scene v-home-hall" aria-hidden="true">
  <div class="hall"><i class="hall-still" style="background-image:url('${asset('home-gate.webp')}')"></i></div>
  <div class="hall-shade"></div>
</div>`;
export const HOME_HTML = (soundIcon) => /* html */ `
<section id="menu" class="screen home v-home">
  ${HALL}
  <div class="lb" id="lobbyHome">
    <header class="lb-top fp">
      <button class="lb-play fp" data-nav="play"><span class="lb-play-t ft">플레이</span></button>
      <nav class="lb-tabs">
        <button class="lb-tab" data-nav="main"><span class="ft">홈</span></button>
        <button class="lb-tab" data-open-codex><span class="ft">구슬 도감</span></button>
        <button class="lb-tab" data-open-rules><span class="ft">게임 방법</span></button>
      </nav>
      <div class="lb-tools">
        ${NATIVE ? '' : WINDOWS ? `<button class="v-btn fp lb-get" data-install title="윈도우용 프로그램 받기">${ICONS.download()}<span class="ft">윈도우용 받기</span></button>` : `<button class="v-round fp v-install" data-install title="앱 설치">${ICONS.download()}</button>`}
        <button class="v-round fp" data-sound title="소리 켜기/끄기">${soundIcon}</button>
        <button class="v-round fp" data-open-settings title="설정">${ICONS.gear()}</button>
        ${NATIVE ? `<button class="v-round fp" data-app="quit" title="게임 끝내기">${ICON.power}</button>` : ''}
      </div>
    </header>
    <main class="lb-main">
      <section class="lb-view lb-home" data-view="main">
        <div class="lb-hero">
          <h1><span class="logo-en ft">SHADOWS</span></h1>
          <div class="v-sub"><i></i><span class="logo-ko ft">섀도우즈</span><i></i></div>
          <p class="tagline ft">열두 그림자 속에 숨은 단 둘의 진짜를 먼저 찾아내라.</p>
        </div>
      </section>
      <section class="lb-view lb-pick hidden" data-view="play">
        <h2 class="section-title ft">모드 선택</h2>
        <div class="lb-cards big">${MODES.map(modeCard).join('')}</div>
      </section>
      <section class="lb-view lb-trial hidden" data-view="trial"></section>
      <section class="lb-view lb-ranked hidden" data-view="rank"></section>
    </main>
    <aside class="lb-side fp">
      <div class="lb-me">
        <span class="lb-face"><img src="${SHADOW_URLS.blue}" alt="" draggable="false"></span>
        <span class="lb-who">
          <span class="lb-id"><b id="lbName"></b><button class="lb-edit" data-rename title="이름 바꾸기">${ICON.pen}</button></span>
          <button class="lb-code" data-fr="copy" title="내 고유 코드 복사" hidden><b id="lbTag"></b>${ICON.copy}</button>
        </span>
      </div>
      <div class="lb-rankbox" id="lbRank"></div>
      ${
        Cloud.on()
          ? `<div class="sd-tabs" role="tablist"><button class="sd-tab" role="tab" data-fr="tab-friends">친구</button><button class="sd-tab" role="tab" data-fr="tab-log">최근 전적</button></div>
      <ul class="lb-friends" id="lbFriends"></ul>`
          : '<h3 class="lb-h">최근 전적</h3>'
      }
      <ol class="lb-log" id="lbLog"></ol>
      ${Cloud.on() ? `<button class="v-btn fp lb-friend" data-fr="add">${ICON.add}<span class="ft">친구 추가</span></button>` : `<button class="v-btn fp lb-friend" data-mode="online">${ICON.online}<span class="ft">친구 초대</span></button>`}
    </aside>
  </div>
</section>`;

// -- 조각 -----------------------------------
const MODE_NAME = { ai: '컴퓨터', match: '빠른 대전', ranked: '경쟁전', online: '친구 대전' };
function ago(at) {
  const m = Math.floor((Date.now() - at) / 60000);
  if (m < 1) return '방금';
  if (m < 60) return `${m}분 전`;
  if (m < 1440) return `${Math.floor(m / 60)}시간 전`;
  return `${Math.floor(m / 1440)}일 전`;
}
const bar = (r, cls = '') => `<span class="rk-bar t${r.tier} ${cls}"><i style="width:${r.pct}%"></i></span>`;
/** 배치 경기 결과 칸: 최근 전적에서 찾고, 오래되어 지워졌으면 끝난 표시만 한다 */
function slots(p) {
  const done = p.history.filter((h) => h.mode === 'ranked').slice(0, p.placed).reverse();
  return `<span class="rk-slots">${Array.from({ length: PLACEMENTS }, (_, i) => {
    if (i >= p.placed) return '<i></i>';
    const h = done[i - (p.placed - done.length)];
    return `<i class="${h ? (h.win ? 'w' : 'l') : 'd'}">${h ? (h.win ? '승' : '패') : ''}</i>`;
  }).join('')}</span>`;
}
const rate = (p) => (p.wins + p.losses ? `${Math.round((p.wins / (p.wins + p.losses)) * 100)}%` : '-');

/** 경쟁전 화면 */
function rankedHTML(p) {
  const r = rankOf(p.points);
  const best = rankOf(p.peak);
  const placing = r.tier < 0;
  return /* html */ `
<div class="lb-panel fp rk-me">
  <div class="rk-big">${emblem(r)}</div>
  <h2 class="rk-name ft">${placing ? '배치 경기' : r.label}</h2>
  ${placing ? slots(p) : `<div class="rk-prog">${bar(r)}<b>${r.pct}%</b></div>`}
  <p class="rk-line">${placing ? `${PLACEMENTS - p.placed}판을 더 두면 티어가 정해집니다` : p.guard ? '강등 보호를 썼습니다. 다음에 지면 내려갑니다' : r.pct >= 100 ? '가장 높은 곳에 올랐습니다' : `다음 단계까지 ${100 - r.pct}%`}</p>
  <dl class="rk-stats"><div><dt>승</dt><dd>${p.wins}</dd></div><div><dt>패</dt><dd>${p.losses}</dd></div><div><dt>승률</dt><dd>${rate(p)}</dd></div><div><dt>최고</dt><dd>${best.tier < 0 ? '-' : best.label}</dd></div></dl>
  <button class="v-play fp" ${unlocked(p) ? 'data-mode="ranked"' : 'data-nav="trial"'}><span class="v-play-in"><span class="ft">${unlocked(p) ? '경쟁전 시작' : `단계 모드 먼저 (${p.trial}/${TRIALS})`}</span></span></button>
  ${unlocked(p) ? `<p class="rk-note">${botPlays(p) ? '1분 동안 상대가 없으면 AI와 겨룹니다 (골드까지)' : '플래티넘부터는 사람하고만 겨룹니다'}</p>` : ''}
</div>
<div class="lb-panel fp rk-ladder">
  <h2 class="section-title ft">티어</h2>
  <ol class="rk-tiers">${TIERS.map((t, i) => `<li class="${i === r.tier ? 'on' : ''}">${emblem(rankOf(i * 500))}<b>${t.name}</b></li>`).join('')}</ol>
  <p class="rk-note">티어마다 5에서 1까지 다섯 단계, 1이 가장 높습니다</p>
  <ul class="rk-rules">
    <li>${ICON.match}<b>배치 5판</b><small>끝나면 첫 티어가 정해집니다</small></li>
    <li>${ICON.bars}<b>진행도 100%</b><small>가득 차면 한 단계 오릅니다</small></li>
    <li>${ICON.flame}<b>3연승부터 추가</b><small>이어 갈수록 더 많이 오릅니다</small></li>
    <li>${ICON.shield}<b>강등 보호</b><small>0%에서 한 번은 버텨 줍니다</small></li>
    <li>${ICON.exit}<b>나가면 패배</b><small>도중에 나가면 진 것으로 칩니다</small></li>
  </ul>
  <p class="rk-note low">${Cloud.on() ? '티어와 전적은 서버에 저장됩니다. 다른 컴퓨터에서는 설정의 복구 코드로 이어집니다.' : `티어와 전적은 ${HERE}에만 저장됩니다.`} 상대는 티어와 관계없이 먼저 만난 사람과 이어집니다.</p>
</div>`;
}

/** 홈 화면 동작을 붙인다. render() = 기록이 바뀌었을 때, view(v) = 가운데 화면 바꾸기. onRename() = 이름을 바꿨을 때 */
export function bindHome(host, onRename = () => {}) {
  const $ = (s) => host.querySelector(s);
  const name = $('#lbName');
  let opening = null; // 풀리는 장면을 보여 줄 차례면 소리를 내는 함수
  function render() {
    const p = profile();
    const r = rankOf(p.points);
    if (!name.isContentEditable) name.textContent = p.name;
    $('#lbRank').innerHTML = `<button class="lb-rank" data-nav="rank" title="경쟁전 화면">${emblem(r)}<span><b>${r.tier < 0 ? '배치 경기' : r.label}</b>${
      r.tier < 0 ? slots(p) : `${bar(r)}<small>${r.pct}%</small>`
    }<small>${r.tier < 0 ? `티어까지 ${PLACEMENTS - p.placed}판` : p.wins + p.losses ? `${p.wins}승 ${p.losses}패` : '아직 경쟁전을 하지 않았습니다'}</small></span></button>`;
    $('#lbLog').innerHTML = p.history.length
      ? p.history
          .slice(0, 12)
          .map((h) => `<li class="${h.win ? 'win' : 'lose'}">${ICON[h.mode]}<span><b>${h.win ? '승리' : '패배'}</b><small>${MODE_NAME[h.mode]}${h.mode === 'ai' ? '' : ` / ${esc(h.foe)}`}</small></span><em>${h.delta === null ? '' : `${h.delta >= 0 ? '+' : ''}${h.delta}%`}</em><time>${ago(h.at)}</time></li>`)
          .join('')
      : '<li class="none">아직 전적이 없습니다.<br>첫 게임을 시작해 보세요.</li>';
    host.querySelectorAll('[data-emblem]').forEach((x) => (x.innerHTML = emblem(r)));
    // 단계를 모두 깨기 전에는 다른 사람과 겨루는 모드를 잠근다
    const open = unlocked(p);
    for (const card of host.querySelectorAll('[data-card-id="match"], [data-card-id="ranked"]')) {
      const box = card.querySelector('.mc-lock');
      card.classList.toggle('locked', !open || !!opening);
      if (open && !opening) box?.remove();
      else if (box) box.querySelector('em').textContent = `단계 모드 ${p.trial} / ${TRIALS}`;
      else card.querySelector('.mc-art').insertAdjacentHTML('beforeend', LOCK(p.trial));
    }
    for (const card of host.querySelectorAll('[data-card-id="trial"]')) card.classList.toggle('first', !open);
    const tv = $('.lb-trial');
    if (!tv.classList.contains('hidden')) tv.innerHTML = trialHTML(p);
    const rv = $('.lb-ranked');
    if (!rv.classList.contains('hidden')) rv.innerHTML = rankedHTML(p);
  }
  function view(v) {
    for (const s of host.querySelectorAll('.lb-view')) s.classList.toggle('hidden', s.dataset.view !== v);
    for (const t of host.querySelectorAll('.lb-tab')) t.classList.toggle('on', t.dataset.nav === v);
    $('.lb-play').classList.toggle('on', v !== 'main');
    host.dataset.view = v;
    render();
    if (opening && v === 'play') release();
  }
  /** 자물통이 열리고 쇠사슬이 풀려 나간다 */
  async function release() {
    const cue = opening;
    await new Promise((r) => setTimeout(r, 700));
    if (opening !== cue || host.classList.contains('hidden')) return;
    host.querySelectorAll('.mode-card .mc-lock').forEach((b) => b.offsetParent !== null && b.querySelector('.ch') && b.classList.add('opening'));
    cue();
    await new Promise((r) => setTimeout(r, 900));
    host.querySelectorAll('.mode-card.locked[data-card-id]').forEach((c) => (c.classList.remove('locked'), c.classList.add('freed')));
    await new Promise((r) => setTimeout(r, 1300));
    opening = null;
    render();
  }
  // 이름 바꾸기: 연필을 누르면 그 자리에서 고친다
  const stop = (save) => {
    if (!name.isContentEditable) return;
    name.contentEditable = 'false';
    name.classList.remove('editing');
    const before = profile().name;
    if (save) setName(name.textContent);
    name.textContent = profile().name;
    if (profile().name !== before) onRename();
    getSelection()?.removeAllRanges();
  };
  host.addEventListener('click', (e) => {
    if (!e.target.closest('[data-rename]')) return;
    if (name.isContentEditable) return stop(true);
    name.contentEditable = 'plaintext-only';
    name.classList.add('editing');
    name.focus();
    getSelection()?.selectAllChildren(name);
  });
  $('[data-rename]').addEventListener('pointerdown', (e) => e.preventDefault()); // 고치는 중에 초점을 빼앗지 않게
  name.addEventListener('blur', () => stop(true));
  name.addEventListener('keydown', (e) => {
    if (e.isComposing) return;
    if (e.key === 'Enter') e.preventDefault(), stop(true);
    if (e.key === 'Escape') stop(false);
    e.stopPropagation();
  });
  name.addEventListener('input', () => {
    if (name.textContent.length <= NAME_MAX + 4) return;
    name.textContent = name.textContent.slice(0, NAME_MAX);
    getSelection()?.selectAllChildren(name);
    getSelection()?.collapseToEnd();
  });
  // 3D 회랑. 오른쪽 기둥이 가리지 않는 자리의 한가운데에 차원문이 온다. 마우스를 따라 보는 자리가 조금 움직인다
  const spot = { cx: 0, room: 1 };
  new ResizeObserver(() => {
    const side = $('.lb-side').offsetWidth;
    if (side) Object.assign(spot, { cx: (host.clientWidth - side) / 2, room: host.clientWidth - side });
  }).observe(host);
  const calm = () => matchMedia('(prefers-reduced-motion: reduce)').matches;
  const gate = createGate($('.hall'), { visible: () => !host.classList.contains('hidden'), frameOf: () => spot, calm });
  if (import.meta.env.DEV) window.__gate = gate;
  host.addEventListener('pointermove', (e) => e.pointerType === 'mouse' && !calm() && gate?.look((e.clientX / innerWidth) * 2 - 1, 1 - (e.clientY / innerHeight) * 2), { passive: true });
  view('main');
  return { render, view, gate, unlock: (cue) => (opening = cue) };
}

// -- 대전 상대 소개 (매칭 창) ----------------
const vsSide = (c, side) => {
  const r = rankOf(c.points);
  return `<div class="vs-side ${side}"><i class="vs-face"></i><div class="vs-body"><b>${esc(c.name)}</b><span class="vs-rank">${emblem(r)}<small>${r.label}</small></span></div></div>`;
};
export const vsHTML = (me, foe) => `${vsSide(me, 'me')}<i class="vs-mid">VS</i>${vsSide(foe, 'foe')}`;

// -- 경쟁전 결과 ----------------------------
export function resultHTML(ch) {
  const r = ch.placing && !ch.done ? rankOf(null) : ch.before.tier < 0 ? rankOf(null) : ch.before;
  return `<div class="rr"><div class="rr-em"><i class="rr-ray"></i>${emblem(r)}</div><b class="rr-name">${ch.placing ? '배치 경기' : r.label}</b><div class="rr-prog">${
    ch.placing ? slots(profile()) : `${bar(r)}<em>${r.pct}%</em>`
  }</div><p class="rr-tags">${ch.placing ? '' : `<span class="${ch.delta >= 0 ? 'plus' : 'minus'}">${ch.delta >= 0 ? '+' : ''}${ch.delta}%</span>`}${ch.tags.map((t) => `<span>${t}</span>`).join('')}</p></div>`;
}
/** 진행도가 차오르고, 단계가 바뀌면 휘장이 바뀐다. cue(이름) 으로 소리를 알린다 */
export async function playResult(box, ch, cue = () => {}) {
  const wait = (ms) => new Promise((r) => setTimeout(r, ms));
  const $ = (s) => box.querySelector(s);
  const swap = (r, kind) => {
    $('.rk').outerHTML = emblem(r);
    $('.rr-name').textContent = r.label;
    $('.rr').classList.remove('up', 'down', 'tier');
    void box.offsetWidth;
    $('.rr').classList.add(...kind);
  };
  await wait(500);
  if (!box.isConnected) return;
  if (ch.placing) {
    if (!ch.done) return;
    $('.rr-prog').innerHTML = `${bar({ ...ch.after, pct: 0 })}<em>${ch.after.pct}%</em>`;
    swap(ch.after, ['up', 'tier']);
    cue('win');
    await wait(60);
    const f = $('.rk-bar i');
    if (f) f.style.width = `${ch.after.pct}%`;
    return;
  }
  const fill = $('.rk-bar i');
  const num = $('.rr-prog em');
  const to = async (pct) => {
    fill.style.width = `${pct}%`;
    await wait(850);
  };
  if (ch.promoted || ch.demoted) {
    await to(ch.promoted ? 100 : 0);
    if (!box.isConnected) return;
    $('.rk-bar').className = `rk-bar t${ch.after.tier}`;
    fill.style.transition = 'none';
    fill.style.width = ch.promoted ? '0%' : '100%';
    void fill.offsetWidth;
    fill.style.transition = '';
    const tier = ch.tierUp || ch.tierDown;
    swap(ch.after, [ch.promoted ? 'up' : 'down', ...(tier ? ['tier'] : [])]);
    const say = ch.tierUp ? '티어 승급' : ch.tierDown ? '티어 강등' : ch.promoted ? '승급' : '강등';
    $('.rr-tags').insertAdjacentHTML('afterbegin', `<span class="${ch.promoted ? 'rise' : 'minus'}">${say}</span>`);
    if (ch.promoted) cue('win');
  }
  num.textContent = `${ch.after.pct}%`;
  await to(ch.after.pct);
}
