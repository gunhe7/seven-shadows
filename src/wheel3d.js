// 3D 공용 원판: C++ 엔진(cpp/wheel.cpp -> wheel.wasm)을 불러 WebGL2 로 그린다.
// 누르는 칸은 HTML 버튼 그대로다. 이 파일은 버튼을 화면에 그려진 칸 자리에 붙이고, 버튼의 상태를 빛으로 옮긴다.
// WebGL2 나 WebAssembly 가 없으면 null 을 돌려주고, 게임은 기존 그림 원판을 그대로 쓴다.
import WASM_URL from './wheel.wasm?url';
import { glImports } from './glbridge.js';
import { ORB_ART, ORB_ORDER, ORB_COLS, ORB_ROWS } from './orbart.js';

const HOLES = 7;
const STEP = (Math.PI * 2) / HOLES;
/** 캔버스의 가로 / 세로 */
export const WHEEL_ASPECT = 1.085;
const GOLD = [1.0, 0.5, 0.1];
const WHITE = [1.0, 0.82, 0.5];
const RED = [1.0, 0.05, 0.03];

/**
 * host 안에 3D 원판을 만든다. opts: { orbsUrl, slots(): 칸 버튼들 (0번 = 12시), visible(): boolean, onPlace(places): void, onLost(): void, light(칸): [r, g, b, 세기] | null }
 */
export async function createWheel3D(host, opts) {
  if (typeof WebAssembly === 'undefined') return null;
  const canvas = Object.assign(document.createElement('canvas'), { className: 'wheel3d-canvas' });
  const gl = canvas.getContext('webgl2', { alpha: true, premultipliedAlpha: true, antialias: true, depth: true });
  if (!gl) return null;
  let x = null;
  const memory = () => x.memory.buffer;
  const { env, put } = glImports(gl, memory);
  const bytes = await (await fetch(WASM_URL)).arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, { env });
  x = instance.exports;
  x._initialize?.();
  x.init();
  if (gl.isContextLost()) return null;
  ORB_ORDER.forEach((t, i) => {
    const { tint, hot } = ORB_ART[t];
    x.color(i, ...tint.map((v, k) => v * 0.7 + hot[k] * 0.3));
  });

  let alive = true;
  let dirty = true;
  const texture = (unit, src, old) => {
    if (old) gl.deleteTexture(old);
    const t = gl.createTexture();
    gl.activeTexture(gl.TEXTURE0 + unit);
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, src);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.generateMipmap(gl.TEXTURE_2D);
    dirty = true;
    return t;
  };
  const orbImg = Object.assign(new Image(), { src: opts.orbsUrl });
  const orbsReady = orbImg.decode().then(() => alive && x.textures(put(texture(0, orbImg)), ORB_COLS, ORB_ROWS, 0, 0)).catch(() => {});

  // -- 새긴 글자: R = 또렷한 글자, G = 번진 글자 (높이) --
  const DIGIT = "Cinzel, 'Times New Roman', serif";
  const HAN = "'Nanum Myeongjo', serif";
  function engrave(w, h, blur, draw) {
    const sheet = (b) => {
      const g = Object.assign(document.createElement('canvas'), { width: w, height: h }).getContext('2d', { willReadFrequently: true });
      Object.assign(g, { fillStyle: '#fff', textAlign: 'center', textBaseline: 'alphabetic', filter: b ? `blur(${b}px)` : 'none' });
      draw(g, (t, font, cx, cy, wide = 1e4) => {
        g.font = font;
        const m = g.measureText(t);
        const k = Math.min(1, wide / m.width);
        g.save();
        g.translate(cx, cy + ((m.actualBoundingBoxAscent - m.actualBoundingBoxDescent) / 2) * k);
        g.scale(k, k);
        g.fillText(t, 0, 0);
        g.restore();
      });
      return g.getImageData(0, 0, w, h);
    };
    const a = sheet(0);
    const b = sheet(blur).data;
    for (let i = 0; i < b.length; i += 4) [a.data[i], a.data[i + 1], a.data[i + 2], a.data[i + 3]] = [a.data[i + 3], b[i + 3], 0, 255];
    return a;
  }
  let tagTex = null;
  let hubTex = null;
  let hubText = ['', ''];
  // 단추의 숫자(칸 k 의 단추에는 '남은 턴 - 1' 번 칸의 글자)와 발동 명패
  const drawTags = () => {
    tagTex = texture(1, engrave(1024, 256, 4, (g, put2) => {
      for (let i = 0; i < 8; i++) put2(String(i + 1), `900 104px ${DIGIT}`, i * 128 + 64, 64, 96);
      put2('발동', `800 82px ${HAN}`, 192, 192, 300);
    }), tagTex);
    x.textures(0, 0, 0, put(tagTex), 0);
  };
  const drawHub = () => {
    const [big, small] = hubText;
    hubTex = texture(2, engrave(256, 256, 4.5, (g, put2) => {
      put2(big, `900 150px ${DIGIT}`, 128, small ? 104 : 128, 210);
      if (small) put2(small, `800 48px ${/^[\x20-\x7e]+$/.test(small) ? DIGIT : HAN}`, 128, 202, 180);
    }), hubTex);
    x.textures(0, 0, 0, 0, put(hubTex));
  };
  drawTags();
  drawHub();
  Promise.all([document.fonts.load(`900 104px ${DIGIT}`, '0123456789/'), document.fonts.load(`800 82px ${HAN}`, '발동턴')]).then(() => alive && (drawTags(), drawHub()), () => {});

  // -- 크기 --
  const size = { w: 0, h: 0 };
  function layout() {
    const w = host.clientWidth;
    const h = host.clientHeight;
    if (!w || !h) return;
    Object.assign(size, { w, h });
    const k = Math.min(Math.max(window.devicePixelRatio || 1, 1.6), 2.2, Math.sqrt(1.1e6 / (w * h)));
    const [W, H] = [Math.round(w * k), Math.round(h * k)];
    if (canvas.width !== W || canvas.height !== H) Object.assign(canvas, { width: W, height: H });
    x.resize(W, H);
    dirty = true;
    draw(0); // 크기를 바꾸면 비는 캔버스를 바로 채운다
  }

  // -- 칸 자리 --
  let P = null; // { holes: [{ x, y, r }], hub: { x, y, r }, rim, squash } (host px)
  function readPlaces() {
    const f = new Float32Array(memory(), x.places(), HOLES * 3 + 26);
    const { w, h } = size;
    const o = HOLES * 3;
    P = {
      holes: Array.from({ length: HOLES }, (_, i) => ({ x: f[i * 3] * w, y: f[i * 3 + 1] * h, r: f[i * 3 + 2] * w })),
      hub: { x: f[o] * w, y: f[o + 1] * h, r: f[o + 2] * w },
      rim: f[o + 3] * w,
      squash: f[o + 4],
      studs: Array.from({ length: HOLES - 1 }, (_, i) => ({ x: f[o + 8 + i * 3] * w, y: f[o + 9 + i * 3] * h, r: f[o + 10 + i * 3] * w })),
    };
    opts.onPlace?.(P);
  }

  // -- 그리기 주기: 움직일 때는 매 장면, 가만히 있으면 초당 24장 --
  let raf = 0;
  let last = 0;
  let busy = true;
  const flashes = new Map(); // 칸 번호 -> 끝나는 때 (거절 표시)
  let holeAt = (slot) => slot; // 칸 번호 -> 구멍 번호
  function lights(t) {
    const list = opts.slots?.() || [];
    for (let i = 0; i < HOLES; i++) {
      const cl = list[i]?.classList;
      const h = holeAt(i);
      const own = opts.light?.(i, t);
      const end = flashes.get(i);
      if (end && t < end) x.glow(h, ...RED, 1.5 * Math.abs(Math.sin(((end - t) / 620) * Math.PI)), 1);
      else if (own) x.glow(h, ...own, 0);
      else if (cl?.contains('over') || cl?.contains('swap-pick')) x.glow(h, ...WHITE, 1.7, 0);
      else if (cl?.contains('pickable')) x.glow(h, ...GOLD, 0.95 + 0.4 * Math.sin(t / 190), 0);
      else if (cl?.contains('loaded') && list[i].matches(':hover')) x.glow(h, ...GOLD, 0.3, 0);
      else x.glow(h, 0, 0, 0, 0, 0);
      if (end && t >= end) flashes.delete(i);
    }
  }
  function draw(dt) {
    busy = !!x.frame(dt, canvas.width, canvas.height);
    readPlaces();
  }
  function tick(t) {
    raf = alive ? requestAnimationFrame(tick) : 0;
    if (document.hidden || !size.w || !opts.visible()) return void (last = t);
    lights(t);
    if (!busy && !dirty && !flashes.size && t - last < 40) return;
    const dt = Math.min((t - last) / 1000, 0.1);
    last = t;
    dirty = false;
    draw(dt);
  }

  canvas.addEventListener('webglcontextlost', (e) => {
    e.preventDefault();
    api.destroy();
    opts.onLost?.();
  });
  const ro = new ResizeObserver(layout);

  const now = Array(HOLES).fill(-1);
  let turns = 0;
  const api = {
    canvas,
    raw: x,
    /** 캔버스를 다른 상자로 옮긴다 (새 게임에서 원판 칸을 새로 만들 때) */
    mount(node) {
      ro.disconnect();
      host = node;
      host.prepend(canvas);
      ro.observe(host);
      layout();
    },
    layout,
    ready: orbsReady,
    /** 구멍마다 놓인 구슬 이름 (없으면 null). how: 0 바로, 1 내려앉음. gone: 빠지는 구슬이 솟으며 사라질지 */
    orbs(list, how = 1, gone = true) {
      list.forEach((type, h) => {
        const k = type ? ORB_ORDER.indexOf(type) : -1;
        if (now[h] === k) return;
        x.orb(h, k, k < 0 ? (gone ? 2 : 0) : how);
        now[h] = k;
        dirty = true;
      });
    },
    clearGone: () => x.clear_gone(),
    /** 원판이 돈 칸 수, 기다릴 ms, 바로 놓을지 */
    spin(n, wait = 0, snap = false) {
      x.spin_to(n * STEP, wait / 1000, snap || n < turns ? 0 : 0.9); // 새 게임이면 거꾸로 감지 않고 바로 놓는다
      turns = n;
      holeAt = (i) => (((i - n) % HOLES) + HOLES) % HOLES;
      dirty = true;
    },
    /** 발동할 구슬이 있는지. 12시 칸의 구슬이 빛난다 */
    lit(on) {
      x.state(holeAt(0), on ? 1 : 0);
      dirty = true;
    },
    hub(big, small = '') {
      if (hubText[0] === big && hubText[1] === small) return;
      hubText = [big, small];
      drawHub();
    },
    /** 끼우는 장면의 시각 (ms). 음수면 끝 */
    seat(hole, ms, glow = [1, 1, 1]) {
      x.seat(hole, ms, ...glow);
      dirty = true;
    },
    flash: (slots) => slots.forEach((i) => flashes.set(i, performance.now() + 1860)),
    hole: (slot) => holeAt(slot),
    places: () => P,
    bench(n = 40) {
      const px = new Uint8Array(4);
      const done = () => gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, px);
      x.frame(0, canvas.width, canvas.height);
      done();
      const t0 = performance.now();
      for (let i = 0; i < n; i++) x.frame(0.016, canvas.width, canvas.height);
      done();
      return (performance.now() - t0) / n;
    },
    destroy() {
      if (!alive) return;
      alive = false;
      cancelAnimationFrame(raf);
      ro.disconnect();
      canvas.remove();
      gl.getExtension('WEBGL_lose_context')?.loseContext();
    },
  };
  api.mount(host);
  raf = requestAnimationFrame(tick);
  return api;
}
