// 3D 판: C++ 엔진(cpp/ -> board3d.wasm)을 불러 WebGL2 로 그린다.
// 이 파일은 (1) 캔버스 크기 / 그리기 주기 (2) 화면 좌표 계산만 맡는다. WebGL 함수 연결은 glbridge.js.
// WebGL2 나 WebAssembly 를 쓸 수 없으면 null 을 돌려준다.
import WASM_URL from './board3d.wasm?url';
import { glImports } from './glbridge.js';
import { fetchPiece, givePiece } from './piece.js';

const CELLS_W = 9.5; // 판 크기 (칸 폭 단위)
const CELLS_H = 8.0829;
const N = 9;
// 방을 그리지 않을 때(그림 굽기 도구) 캔버스는 판 상자보다 조금 크다: 빛 번짐과 솟아오른 말이 잘리지 않도록 (상자 크기에 대한 비율)
const PAD = { l: 0.09, r: 0.09, t: 0.16, b: 0.1 };

export const FLAG = { alive: 1, real: 2, exposed: 4, smoked: 8, tracked: 16, selected: 32, pickable: 64, targetable: 128, memo: 256, trap: 1024, caught: 2048, shielded: 4096, disguised: 8192 }; // memo 는 x1 = X, x2 = ?, x3 = ! / trap = 내 함정, caught = 모두에게 드러난 함정
export const MARK = { target: 0, scan: 1, preview: 2, ghost: 3, next: 4, reveal: 5 };

/**
 * board 안에 3D 캔버스를 만든다.
 * opts: { phone, hall (방과 테이블까지 그릴 때 캔버스를 넣을 화면 전체 크기의 층), envUrl, orbsUrl, visible(): boolean, onMove(units): void, onView(): void, onLost(): void }
 */
export async function createBoard3D(board, opts) {
  if (typeof WebAssembly === 'undefined') return null;
  const canvas = document.createElement('canvas');
  canvas.className = 'board3d-canvas';
  const gl = canvas.getContext('webgl2', { alpha: true, premultipliedAlpha: true, antialias: false, depth: false, powerPreference: 'high-performance' });
  if (!gl) return null;
  const hdr = !!(gl.getExtension('EXT_color_buffer_float') || gl.getExtension('EXT_color_buffer_half_float'));
  gl.getExtension('OES_texture_float_linear');

  let x = null; // C++ 가 내보낸 함수들
  const memory = () => x.memory.buffer;
  const { env, put, settled } = glImports(gl, memory);
  const sculpt = fetchPiece();
  sculpt.catch(() => {}); // 실패하면 아래에서 기다릴 때 알린다
  const bytes = await (await fetch(WASM_URL)).arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, { env });
  x = instance.exports;
  x._initialize?.();
  let quality = opts.phone ? 1 : 2;
  const hall = opts.hall;
  x.warm(hall ? 1 : 0);
  const [piece] = await Promise.all([sculpt, settled()]);
  x.init(quality, hdr ? 1 : 0);
  givePiece(piece, { gl, put, x }, hall);
  if (hall) x.hall_on();
  if (gl.isContextLost()) return null;

  // 배경 그림을 금속과 돌에 비치게 한다
  const img = new Image();
  img.onload = () => {
    const t = gl.createTexture();
    gl.activeTexture(gl.TEXTURE1);
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, img);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.MIRRORED_REPEAT);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.MIRRORED_REPEAT);
    gl.generateMipmap(gl.TEXTURE_2D);
    x.set_env(put(t));
  };
  img.src = opts.envUrl;
  // 스킬 장면에 떠오르는 구슬 그림
  const orbs = new Image();
  let orbsIn;
  const orbsReady = new Promise((r) => (orbsIn = r));
  orbs.onerror = () => orbsIn(false);
  orbs.onload = () => {
    if (!alive) return;
    const t = gl.createTexture();
    gl.activeTexture(gl.TEXTURE7);
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, orbs);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
    gl.generateMipmap(gl.TEXTURE_2D);
    x.set_orbs(put(t));
    dirty = true;
    orbsIn(true);
  };
  if (opts.orbsUrl) orbs.src = opts.orbsUrl;

  const home = () => (hall ? hall.append(canvas) : board.prepend(canvas)); // 평소 캔버스가 있는 곳
  home();
  const size = { bw: 0, bh: 0, l: 0, t: 0, cw: 0, ch: 0 }; // CSS px: 상자, 캔버스 여백, 캔버스 크기
  let H = null; // 판 좌표(칸) -> 상자 px
  let Hinv = null;
  let zoom = 1;
  let detail = 1; // 느린 기기에서 해상도를 낮추는 배율
  let hook = null; // 테이블 위 물건들 (desk3d.js): { before(t), after() }
  let walk = null; // 방에 들어서는 중 { from, ms, done }
  let show = null; // 진행 중인 스킬 장면 { done, onBeat, beat, guard }

  function layout() {
    const bw = board.clientWidth;
    const bh = board.clientHeight;
    if (!bw || !bh) return;
    if (hall || show) {
      // 캔버스가 화면 전체를 덮고, 판은 제 상자 자리에 놓인다. 스킬 장면도 그 자리에서 시작한다
      const r = board.getBoundingClientRect();
      Object.assign(size, { bw, bh, l: r.left, t: r.top, cw: window.innerWidth, ch: window.innerHeight });
      canvas.style.cssText = 'left:0;top:0;width:100%;height:100%';
    } else {
      Object.assign(size, { bw, bh, l: bw * PAD.l, t: bh * PAD.t, cw: bw * (1 + PAD.l + PAD.r), ch: bh * (1 + PAD.t + PAD.b) });
      canvas.style.cssText = `left:${-size.l}px;top:${-size.t}px;width:${size.cw}px;height:${size.ch}px`;
    }
    // PC 는 1.5배 이상으로 그려 줄여 보여 준다 (가는 금선이 자글거리지 않게)
    let k = Math.min(Math.max(window.devicePixelRatio || 1, opts.phone ? 1 : 1.5), 2) * Math.min(Math.max(zoom, 1), 2) * detail;
    const cap = opts.phone ? 1.5e6 : hall ? 3.9e6 : show ? 2.8e6 : 3.4e6;
    k = Math.min(k, Math.sqrt(cap / (size.cw * size.ch)));
    const w = Math.max(2, Math.round(size.cw * k));
    const h = Math.max(2, Math.round(size.ch * k));
    if (canvas.width !== w || canvas.height !== h) Object.assign(canvas, { width: w, height: h });
    const sx = w / size.cw;
    const sy = h / size.ch;
    x.resize(w, h, size.l * sx, size.t * sy, bw * sx, bh * sy);
    readH();
    dirty = true;
  }
  function readH() {
    const m = new Float32Array(memory(), x.homography(), 9);
    // 캔버스 비율 -> 상자 px
    H = [0, 1, 2].map((i) => m[i] * size.cw - size.l * m[6 + i]).concat([0, 1, 2].map((i) => m[3 + i] * size.ch - size.t * m[6 + i]), [m[6], m[7], m[8]]);
    const [a, b, c, d, e, f, g, h, i] = H;
    const A = e * i - f * h;
    const B = f * g - d * i;
    const C = d * h - e * g;
    const det = a * A + b * B + c * C;
    Hinv = [A, c * h - b * i, b * f - c * e, B, a * i - c * g, c * d - a * f, C, b * g - a * h, a * e - b * d].map((v) => v / det);
  }
  const apply = (m, px, py) => {
    const w = m[6] * px + m[7] * py + m[8];
    return [(m[0] * px + m[1] * py + m[2]) / w, (m[3] * px + m[4] * py + m[5]) / w];
  };

  // -- 그리기 주기: 움직일 때는 매 장면, 가만히 있으면 초당 30장 --
  let raf = 0;
  let last = 0;
  let drawn = 0;
  let busy = true;
  let dirty = true;
  let clock = 0;
  let alive = true;
  let slow = { n: 0, sum: 0 };
  const screens = new Float32Array(32 * 6);
  function tick(t) {
    raf = alive ? requestAnimationFrame(tick) : 0;
    const gap = t - last;
    last = t;
    if (document.hidden || !opts.visible() || !size.bw) return void (drawn = t);
    if (walk) step(t);
    watch(gap);
    hook?.before(t);
    if (!busy && !dirty && t - drawn < 31) return;
    const dt = Math.min((t - drawn) / 1000, 0.25);
    drawn = t;
    if (hall && !show) {
      const r = board.getBoundingClientRect(); // 판 상자가 옮겨졌으면 따라간다
      if (Math.abs(r.left - size.l) > 0.4 || Math.abs(r.top - size.t) > 0.4 || window.innerWidth !== size.cw || window.innerHeight !== size.ch) layout();
    }
    clock += dt;
    dirty = false;
    draw(dt);
    screens.set(new Float32Array(memory(), x.unit_screen(), screens.length));
    opts.onMove(unitAt);
  }
  function draw(dt) {
    const f = x.frame(clock, dt);
    busy = !!(f & 1);
    if (f & 2) {
      readH();
      opts.onView?.();
    }
    hook?.after();
    if (!show) return;
    const cue = show.onCue ? x.cine_cue() : 0; // 마지막 장면의 신호 (지나친 것도 차례로 알린다)
    while (show.onCue && show.cue < cue) show.onCue(++show.cue);
    const at = x.cine_state();
    if (at >= 3 && !show.beat) {
      show.beat = true;
      show.onBeat?.();
    }
    if (at === 4 && !show.leaving) {
      show.leaving = true;
      show.onLeave?.();
    }
    if (!at) endShow();
  }
  /** 문에서 테이블까지: 빠르게 들어와 천천히 멈춘다 */
  function step(t) {
    walk.from ??= t;
    const k = Math.min(1, (t - walk.from) / walk.ms);
    x.walk_in(1 - (1 - k) ** 2.1);
    dirty = true;
    if (k >= 1) stopWalk();
  }
  function stopWalk() {
    if (!walk) return;
    const { done } = walk;
    walk = null;
    x.walk_in(1);
    dirty = true;
    done();
  }
  /** 장면 끝: 캔버스를 판으로 돌려놓고 그 자리에서 바로 한 장 그린다 (빈 화면이 끼지 않게) */
  function endShow() {
    const { done, guard } = show;
    clearTimeout(guard);
    show = null;
    home();
    layout();
    x.frame(clock, 0);
    done();
  }
  /** 계속 느리면 해상도 -> 반사 / 그림자 순서로 낮춘다 */
  function watch(gap) {
    if (show || walk) return void (slow = { n: 0, sum: 0 });
    if (gap > 250) return void (slow = { n: 0, sum: 0 });
    slow.n++;
    slow.sum += gap;
    if (slow.n < 100) return;
    const avg = slow.sum / slow.n;
    slow = { n: 0, sum: 0 };
    if (avg < 27) return;
    if (detail > 0.6) {
      detail *= 0.8;
      layout();
    } else if (quality > 0) x.set_quality(--quality);
  }
  /** i번째 말의 화면 자리 (상자 px): 발, 머리, 칸 폭, 보이는 정도 */
  function unitAt(i) {
    const o = i * 6;
    const X = (v) => v * size.cw - size.l;
    const Y = (v) => v * size.ch - size.t;
    return { x: X(screens[o]), y: Y(screens[o + 1]), hx: X(screens[o + 2]), hy: Y(screens[o + 3]), cell: screens[o + 4] * size.cw, show: screens[o + 5] };
  }

  canvas.addEventListener('webglcontextlost', (e) => {
    e.preventDefault();
    api.destroy();
    opts.onLost();
  });

  // 새긴 글자 그림: 한 칸에 하나씩. R = 또렷한 글자, G = 번진 글자(돋을새김 높이)
  const FONT = "Cinzel, 'Times New Roman', serif";
  let tagKey = '';
  const inks = {}; // 지금 쓰는 그림들
  function engrave(slot, names, cols, rows, W, H, px, pad) {
    const sheet = (blur) => {
      const g = Object.assign(document.createElement('canvas'), { width: W * cols, height: H * rows }).getContext('2d', { willReadFrequently: true });
      Object.assign(g, { font: `800 ${px}px ${FONT}`, fillStyle: '#fff', textAlign: 'center', textBaseline: 'alphabetic', filter: blur ? `blur(${blur}px)` : 'none' });
      names.forEach((t, i) => {
        const m = g.measureText(t);
        const k = Math.min(1, (W - pad) / m.width);
        g.setTransform(k, 0, 0, 1, (i % cols) * W + W / 2, Math.floor(i / cols) * H + H / 2 + (m.actualBoundingBoxAscent - m.actualBoundingBoxDescent) / 2);
        g.fillText(t, 0, 0);
      });
      return g.getImageData(0, 0, W * cols, H * rows);
    };
    const a = sheet(0);
    const b = sheet(px * 0.042).data;
    for (let i = 0; i < b.length; i += 4) [a.data[i], a.data[i + 1], a.data[i + 2], a.data[i + 3]] = [a.data[i + 3], b[i + 3], 0, 255];
    if (inks[slot]) gl.deleteTexture(inks[slot]);
    const t = (inks[slot] = gl.createTexture());
    gl.activeTexture(gl.TEXTURE6);
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, a);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.generateMipmap(gl.TEXTURE_2D);
    dirty = true;
    return put(t);
  }
  const drawLabels = (names) => x.set_tags(engrave('tag', names, 8, 4, 160, 80, 62, 34)); // 번호 명패: 말 하나에 한 칸
  const drawRim = () => x.set_rim(engrave('rim', [...'ABCDEFGHI123456789'], 9, 2, 128, 128, 98, 16)); // 석판 테두리의 좌표
  /** 글꼴이 늦게 오면 다시 새긴다 */
  const inFont = (draw) => {
    draw();
    document.fonts?.load(`800 62px ${FONT}`, 'AB0123456789').then(() => alive && draw(), () => {});
  };
  inFont(drawRim);

  const api = {
    canvas,
    layout,
    aspect: () => x.aspect(),
    /** 같은 캔버스에 물건을 더 올리는 desk3d.js 가 쓴다 */
    gpu: { gl, put, x, memory },
    size: () => size,
    touch: () => (dirty = true),
    hook: (h) => (hook = h),
    ready: orbsReady,
    reset: () => x.reset(),
    setZoom(z) {
      if (Math.abs(z - zoom) < 0.05) return;
      zoom = z;
      layout();
    },
    setFlip(on) {
      x.set_flip(on ? 1 : 0);
      if (size.bw) readH();
      dirty = true;
    },
    unit(i, r, c, team, flags) {
      x.set_unit(i, r, c, team, flags);
      dirty = true;
    },
    /** 배치할 때 마우스로 집어 든 말: at = 마우스 아래의 판 좌표, to = 지금 놓으면 들어갈 칸 (없으면 null), other = 자리를 맞바꿀 말 번호 */
    hold(i, at, to, other = -1) {
      x.hold(i, at[0], at[1], to ? to[0] : -1, to ? to[1] : -1, other);
      dirty = true;
    },
    letGo() {
      x.let_go();
      dirty = true;
    },
    /** 명패에 새길 이름들 (말 번호 순서) */
    labels(names) {
      const key = names.join();
      if (key === tagKey) return;
      tagKey = key;
      inFont(() => key === tagKey && drawLabels(names));
    },
    /** list: [{ r, c, kind, team }] */
    marks(list) {
      x.marks_begin();
      for (const m of list) x.mark(m.r, m.c, m.kind, m.team | 0);
      x.marks_end();
      dirty = true;
    },
    barriers(list) {
      x.barriers_begin();
      for (const b of list) x.barrier(b.r, b.c);
      dirty = true;
    },
    burst: (r, c, kind, team) => x.burst(r, c, kind, team),
    /** 사람이 고른 시점: el = 기울기(도), az = 좌우 돌림(도), zoom, px / py = 옮김(상자 크기에 대한 비율) */
    view(v, snap = false) {
      x.view(v.el, v.az, v.zoom, v.px, v.py, snap ? 1 : 0);
      if (snap && size.bw) {
        readH();
        opts.onView?.();
      }
      dirty = true;
    },
    /** 스킬 장면 준비: 이때부터 판의 변화(옮겨진 말, 장애물, 연막 등)를 장면이 보여 줄 때까지 붙잡아 둔다 */
    armScene({ kind, team, res = -1, real = -1, units = [], cells = [] }) {
      x.cine_arm(kind, team, res, real);
      for (const i of units) x.cine_unit(i);
      for (const [r, c] of cells) x.cine_cell(r, c);
    },
    /** 준비한 장면을 stage 안에서 화면 전체로 보여 준다. 끝나면 풀리는 Promise */
    playScene(stage, on = {}) {
      if (show || !size.bw || !x.cine_play()) return Promise.resolve(false);
      return new Promise((resolve) => {
        const done = () => resolve(true);
        // 화면이 가려져 그리기가 멈춰도 게임이 붙잡히지 않도록
        const guard = setTimeout(() => {
          if (!show) return;
          x.cine_skip();
          x.frame(clock, 0.25);
          for (let i = 0; i < 6 && x.cine_state(); i++) x.frame((clock += 0.25), 0.25);
          if (!show.beat) show.onBeat?.();
          endShow();
        }, on.onCue ? 14000 : 8000);
        show = { done, guard, cue: 0, ...on };
        stage.prepend(canvas);
        layout();
        draw(0);
      });
    },
    /** 방에 들어선다. 문 앞에 선 첫 장을 그려 두고 시작하며, 테이블 앞에 멈추면 풀린다 */
    walkIn(ms) {
      stopWalk();
      layout();
      x.walk_in(0);
      x.frame(clock, 0);
      return new Promise((done) => (walk = { from: null, ms, done }));
    },
    stopWalk,
    skipScene: () => x.cine_skip(),
    dropScene: () => x.cine_arm(-1, 0, -1, -1),
    /** 돌아오는 움직임 없이 그 자리에서 끝낸다 */
    endScene() {
      x.cine_arm(-1, 0, -1, -1);
      if (show) endShow();
    },
    /** 판에 딱 붙는 평면 층의 CSS 변환 (층의 크기는 칸 폭 cell px 기준의 납작한 판) */
    planeTransform(cell) {
      if (!H) return 'none';
      const [a, b, c, d, e, f, g, h, i] = H;
      const n = (v) => +v.toFixed(9);
      return `matrix3d(${[a / cell, d / cell, 0, g / cell, b / cell, e / cell, 0, h / cell, 0, 0, 1, 0, c, f, 0, i].map(n).join(',')})`;
    },
    /** 칸 위 높이 y(칸 단위) 지점의 상자 px 위치 */
    point(r, c, y) {
      const p = new Float32Array(memory(), x.point(r, c, y), 2);
      return [p[0] * size.cw - size.l, p[1] * size.ch - size.t];
    },
    /** 상자 비율(0..1) 위치의 바닥 칸과 판 좌표, 그 자리를 덮는 말의 번호 (skip = 손에 들고 있어 빼고 볼 말) */
    pick(u, v, skip = -1) {
      if (!Hinv) return { cell: null, unit: -1, off: 9, at: [0, 0] };
      const px = u * size.bw;
      const py = v * size.bh;
      const [bx, by] = apply(Hinv, px, py);
      let cell = null;
      let off = 9;
      for (let r = 0; r < N; r++)
        for (let c = 0; c < N; c++) {
          const d = Math.hypot(c + 0.5 * (r & 1) + 0.5 - bx, r * 0.8660254 + 0.57735 - by);
          if (d < off) [cell, off] = [[r, c], d];
        }
      if (off > 0.58) cell = null;
      let unit = -1;
      let front = -1e9;
      for (let i = 0; i < 32; i++) {
        const q = unitAt(i);
        if (i === skip || q.show < 0.5 || q.y < front) continue;
        // 발에서 머리까지 이은 굵은 선 안쪽이면 그 말을 누른 것
        const dx = q.hx - q.x;
        const dy = q.hy - q.y;
        const k = Math.max(0.12, Math.min(0.86, ((px - q.x) * dx + (py - q.y) * dy) / (dx * dx + dy * dy)));
        if (Math.hypot(px - q.x - dx * k, py - q.y - dy * k) < q.cell * (0.36 - 0.12 * k)) [unit, front] = [i, q.y];
      }
      return { cell, unit, off, at: [bx, by] };
    },
    /** 성능 재기: n장을 연달아 그리고 GPU 가 끝날 때까지 기다린 시간 (장당 ms) */
    bench(n = 60) {
      const px = new Uint8Array(4);
      const done = () => gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, px);
      x.frame(clock, 0);
      done();
      const t0 = performance.now();
      for (let i = 0; i < n; i++) x.frame((clock += 0.016), 0.016);
      done();
      return (performance.now() - t0) / n;
    },
    raw: x,
    info: () => ({ quality, detail, w: canvas.width, h: canvas.height, busy, hdr }),
    destroy() {
      alive = false;
      cancelAnimationFrame(raf);
      canvas.remove();
      if (show) {
        clearTimeout(show.guard);
        show.done();
        show = null;
      }
    },
  };
  layout();
  raf = requestAnimationFrame(tick);
  return api;
}

// 판 평면 층의 크기 (칸 단위) - CSS 와 맞춘다
export const PLANE = { w: CELLS_W, h: CELLS_H };
