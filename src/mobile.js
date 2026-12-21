// 휴대폰: 가로 화면 전용. 세로로 들면 '가로로 돌려 주세요' 화면을 덮고,
// 가로일 때는 화면 폭을 PC 크기로 잡아(뷰포트 width) PC와 같은 배치를 통째로 줄여서 보여 준다.
const BASE = 'width=device-width, initial-scale=1.0, viewport-fit=cover';
const TARGET_H = 660; // 가로 휴대폰에서 화면 높이를 이 CSS 픽셀로 맞춘다 (PC 배치가 들어가는 최소 높이)

const meta = document.querySelector('meta[name="viewport"]');
let current = meta ? meta.getAttribute('content') : BASE;

/** 손가락으로 쓰는 작은 화면 (휴대폰 / 작은 태블릿) */
const isPhone = () =>
  window.matchMedia('(pointer: coarse)').matches && !window.matchMedia('(hover: hover)').matches && Math.min(screen.width, screen.height) < 900;

function setViewport(content) {
  if (!meta || content === current) return;
  current = content;
  meta.setAttribute('content', content);
}

function apply() {
  const root = document.documentElement;
  if (!isPhone()) {
    root.classList.remove('need-rotate', 'phone-land');
    return setViewport(BASE);
  }
  const portrait = window.innerHeight > window.innerWidth;
  root.classList.toggle('need-rotate', portrait);
  root.classList.toggle('phone-land', !portrait);
  if (portrait) return setViewport(BASE);
  // 화면 비율은 확대/축소와 상관없으므로, 높이가 TARGET_H 가 되는 폭을 구한다
  const ratio = window.innerWidth / window.innerHeight;
  const w = Math.round(Math.min(1900, Math.max(1100, TARGET_H * ratio)) / 8) * 8;
  setViewport(`width=${w}, user-scalable=no, viewport-fit=cover`);
}

apply();
window.addEventListener('resize', apply);
window.addEventListener('orientationchange', () => setTimeout(apply, 250));

// 플레이를 누르면 (지원하는 기기에서) 전체 화면 + 가로 고정
document.addEventListener(
  'click',
  (e) => {
    if (!isPhone() || !e.target.closest('.v-play, .mode-card')) return;
    const el = document.documentElement;
    const lock = () => screen.orientation && screen.orientation.lock && screen.orientation.lock('landscape').catch(() => {});
    if (!document.fullscreenElement && el.requestFullscreen) el.requestFullscreen({ navigationUI: 'hide' }).then(lock, () => {});
    else lock();
  },
  true,
);

/** 세로 화면 안내 (가로로 돌려 주세요) */
export function mountRotateNotice() {
  if (document.getElementById('rotateNotice')) return;
  const d = document.createElement('div');
  d.id = 'rotateNotice';
  d.className = 'rotate-notice';
  d.innerHTML = `
    <svg viewBox="0 0 120 120" aria-hidden="true">
      <g class="rn-phone"><rect x="38" y="14" width="44" height="80" rx="7"/><path d="M54 84h12"/></g>
      <path class="rn-arrow" d="M96 46a40 40 0 0 1-6 42M90 88l-1-11M90 88l-10-4"/>
    </svg>
    <b>가로로 돌려 주세요</b>
    <p>SHADOWS는 가로 화면에서만 플레이할 수 있습니다.</p>`;
  document.body.appendChild(d);
}
