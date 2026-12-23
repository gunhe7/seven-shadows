// 판 시점: 마우스 휠 = 확대, 끌기 = 옮기기(확대했을 때), 오른쪽 버튼으로 끌기 = 기울이기 / 돌리기, 옆의 버튼.
// 실제 카메라는 3D 엔진이 움직인다. 이 파일은 사람이 고른 값만 정한다.
const HOME = { el: 52, az: 0, zoom: 1, px: 0, py: 0 };
const EL = [15, 82]; // 기울기 (도): 방 안에 앉아 보는 높이 ~ 거의 바로 위
const AZ = 40;
const ZOOM = [0.6, 2.8]; // 물러나 방을 둘러보기 ~ 가까이
const LEFT = 0.68; // 원판이 판에서 왼쪽으로 떨어진 거리 / 판 상자의 폭. 확대했을 때 여기까지 옮겨 볼 수 있다
const KEY = 'fs-view';
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));

/**
 * area = 휠과 끌기를 받는 곳, board = 판 상자, box = 버튼을 넣을 곳, b3() = 켜져 있는 3D 판
 */
export function createBoardCam({ area, board, box, icons, b3 }) {
  const v = { ...HOME };
  try {
    const old = JSON.parse(localStorage.getItem(KEY) || '{}');
    if (Number.isFinite(old.el)) v.el = clamp(old.el, ...EL);
    if (Number.isFinite(old.az)) v.az = clamp(old.az, -AZ, AZ);
  } catch {
    /* 저장된 값이 없거나 깨졌으면 기본 시점 */
  }
  box.innerHTML = `
    <button class="icon-btn" data-cam="in" title="확대 (마우스 휠)" aria-label="판 확대">${icons.zoomIn()}</button>
    <button class="cam-pct" data-cam="fit" title="원래 크기로" aria-label="원래 크기로"><b></b></button>
    <button class="icon-btn" data-cam="out" title="축소 (마우스 휠)" aria-label="판 축소">${icons.zoomOut()}</button>
    <i class="cam-gap"></i>
    <button class="icon-btn" data-cam="up" title="위에서 보기 (오른쪽 버튼으로 끌기)" aria-label="판 세우기">${icons.tiltUp()}</button>
    <button class="icon-btn" data-cam="down" title="눕혀 보기 (오른쪽 버튼으로 끌기)" aria-label="판 눕히기">${icons.tiltDown()}</button>
    <button class="icon-btn cam-home" data-cam="home" title="처음 시점으로 (0)" aria-label="처음 시점으로">${icons.viewHome()}</button>`;
  const pct = box.querySelector('.cam-pct b');

  function apply(snap = false) {
    v.zoom = clamp(v.zoom, ...ZOOM);
    if (Math.abs(v.zoom - 1) < 0.012) v.zoom = 1;
    const room = Math.max(0, (v.zoom - 1) / 2);
    v.px = clamp(v.px, -room, Math.max(room, LEFT * v.zoom * clamp((v.zoom - 1) / 0.3, 0, 1)));
    v.py = clamp(v.py, -room, room);
    pct.textContent = `${Math.round(v.zoom * 100)}%`;
    board.classList.toggle('zoomed', v.zoom > 1);
    box.querySelector('.cam-home').disabled = Object.keys(HOME).every((k) => Math.abs(v[k] - HOME[k]) < 0.01);
    b3()?.view(v, snap);
  }
  const save = () => {
    try {
      localStorage.setItem(KEY, JSON.stringify({ el: +v.el.toFixed(1), az: +v.az.toFixed(1) }));
    } catch {
      /* 저장 실패 무시 */
    }
  };
  /** 화면의 그 자리(마우스)가 움직이지 않게 확대한다. x, y 를 안 주면 가운데 기준 */
  function zoomTo(z, x, y) {
    const next = clamp(z, ...ZOOM);
    const r = board.getBoundingClientRect();
    const u = x === undefined ? 0 : (x - r.left) / r.width - 0.5;
    const w = y === undefined ? 0 : (y - r.top) / r.height - 0.5;
    const k = next / v.zoom;
    v.px = u - (u - v.px) * k;
    v.py = w - (w - v.py) * k;
    v.zoom = next;
    apply();
  }
  function tiltBy(el, az = 0) {
    v.el = clamp(v.el + el, ...EL);
    v.az = clamp(v.az + az, -AZ, AZ);
    apply();
  }

  area.addEventListener(
    'wheel',
    (e) => {
      if (!b3() || e.ctrlKey || e.target.closest('.side-r')) return; // 오른쪽 기록은 스스로 굴러간다
      e.preventDefault();
      const step = e.deltaMode === 1 ? e.deltaY * 33 : e.deltaY;
      zoomTo(v.zoom * Math.exp(-clamp(step, -240, 240) * 0.0017), e.clientX, e.clientY);
    },
    { passive: false },
  );

  // 끌기: 조금이라도 움직이면 끌기로 보고, 뒤따르는 누르기 / 오른쪽 누르기는 게임에 넘기지 않는다
  let drag = null;
  let dragged = 0;
  area.addEventListener('pointerdown', (e) => {
    if (!b3() || e.pointerType === 'touch' || e.target.closest('button, .side-r, .turn-panel, .hud')) return;
    const kind = e.button === 2 ? 'tilt' : v.zoom > 1 && (e.button === 0 || e.button === 1) ? 'pan' : '';
    if (kind) drag = { kind, id: e.pointerId, x: e.clientX, y: e.clientY, from: { ...v }, on: false };
  });
  window.addEventListener('pointermove', (e) => {
    if (!drag || e.pointerId !== drag.id) return;
    if (!e.buttons) return end();
    const dx = e.clientX - drag.x;
    const dy = e.clientY - drag.y;
    if (!drag.on) {
      if (Math.hypot(dx, dy) < 6) return;
      drag.on = true;
      area.classList.add(drag.kind === 'pan' ? 'cam-pan' : 'cam-tilt');
    }
    if (drag.kind === 'pan') {
      v.px = drag.from.px + dx / board.offsetWidth;
      v.py = drag.from.py + dy / board.offsetHeight;
    } else {
      v.el = clamp(drag.from.el + dy * 0.16, ...EL);
      v.az = clamp(drag.from.az - dx * 0.14, -AZ, AZ);
    }
    apply();
  });
  function end() {
    if (!drag) return;
    if (drag.on) {
      dragged = performance.now();
      if (drag.kind === 'tilt') {
        // 거의 처음 자리면 딱 맞춘다
        if (Math.abs(v.el - HOME.el) < 1.6) v.el = HOME.el;
        if (Math.abs(v.az) < 1.6) v.az = 0;
        apply();
        save();
      }
    }
    area.classList.remove('cam-pan', 'cam-tilt');
    drag = null;
  }
  window.addEventListener('pointerup', end);
  window.addEventListener('pointercancel', end);
  window.addEventListener('blur', end);
  const swallow = (e) => {
    if (drag?.on || performance.now() - dragged < 300) {
      e.preventDefault();
      e.stopImmediatePropagation();
    }
  };
  area.addEventListener('click', swallow, true);
  area.addEventListener('contextmenu', swallow, true);
  // 판 밖까지 끌고 나가서 놓아도 브라우저 메뉴가 뜨지 않게
  window.addEventListener('contextmenu', (e) => performance.now() - dragged < 300 && e.preventDefault());

  const act = {
    in: () => zoomTo(v.zoom * 1.3),
    out: () => zoomTo(v.zoom / 1.3),
    fit: () => zoomTo(1),
    up: () => (tiltBy(9), save()),
    down: () => (tiltBy(-9), save()),
    home: () => (Object.assign(v, HOME), apply(), save()),
  };
  return {
    apply,
    /** 버튼 / 단축키 */
    press: (k) => b3() && act[k]?.(),
    /** 새 판: 확대만 처음으로 (기울기는 고른 대로 둔다) */
    fresh() {
      Object.assign(v, { zoom: 1, px: 0, py: 0 });
      apply(true);
    },
    value: () => ({ ...v }),
  };
}
