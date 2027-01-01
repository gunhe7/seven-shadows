// 대장간: C++ 렌더러(cpp/forge.cpp -> forge.wasm)로 홈 화면의 제목 / 글씨 / 버튼, 능력 발동 카드, 동전을 그린다.
// 이 파일은 (1) 화면에 놓인 HTML 의 자리와 글자를 읽어 흑백 마스크로 넘기고 (2) 그리기 주기를 돌리는 일만 맡는다.
// HTML 은 그대로 남아 눌리고 읽힌다 (forge-on 클래스가 붙으면 겉모습만 투명해진다).
// WebGL2 나 WebAssembly 가 없으면 null 을 돌려주고, 게임은 기존 CSS 모습을 그대로 쓴다.
import WASM_URL from './forge.wasm?url';
import { glImports } from './glbridge.js';
import { ORB_ART, ORB_ORDER } from './orbart.js';
import { asset } from './icons.js';

const KIND = { relief: 0, plate: 1, glow: 2, band: 3, coin: 4, orb: 5, logo: 6 };
const GROUP = { fix: 0, front: 1, back: 2, behind: 3, slide: 4, band: 5, slab: 6, ring: 7 };
const SCENE = { flat: 0, card: 1, coin: 2 };
const MAT = { gold: 0, ivory: 1, ink: 2, metal: 3, glow: 4 };
export const FILL = { enamel: 0, obsidian: 1, parchment: 2, sanctum: 3, gold: 5, amber: 6, night: 7 };
const VIOLET = [0.135, 0.032, 0.47];
const VIOLET_HOT = [0.78, 0.6, 1.0];
const TEAM = [
  { tint: [0.05, 0.26, 1.0], hot: [0.5, 0.82, 1.0] },
  { tint: [1.0, 0.05, 0.08], hot: [1.0, 0.58, 0.36] },
  { tint: [0.3, 0.07, 1.0], hot: [0.8, 0.62, 1.0] }, // 도감: 어느 편도 아닌 보랏빛
];
const phone = () => window.matchMedia('(pointer: coarse)').matches && Math.min(screen.width, screen.height) < 900;
const calm = () => window.matchMedia('(prefers-reduced-motion: reduce)').matches;

let core = null;
/** 렌더러를 (한 번만) 불러온다 */
export function loadForge() {
  core ||= start().catch((e) => {
    console.warn('forge', e);
    return null;
  });
  return core;
}

async function start() {
  if (typeof WebAssembly === 'undefined') return null;
  const canvas = document.createElement('canvas');
  canvas.className = 'forge-canvas';
  const gl = canvas.getContext('webgl2', { alpha: true, premultipliedAlpha: true, antialias: false, depth: false, powerPreference: 'high-performance' });
  if (!gl) return null;
  let x = null;
  const memory = () => x.memory.buffer;
  const { env, put } = glImports(gl, memory);
  const bytes = await (await fetch(WASM_URL)).arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, { env });
  x = instance.exports;
  x._initialize?.();
  x.init();
  x.dawn_warm(); // 시작 로고
  for (const k of ['glow', 'relief', 'plate']) x.warm(KIND[k]);
  if (gl.isContextLost()) return null;

  // -- 마스크 -> 돋을새김 텍스처 (같은 글자는 다시 만들지 않는다) --
  const pad2d = document.createElement('canvas').getContext('2d', { willReadFrequently: true });
  let cache = new Map();
  /** draw(ctx) 가 그린 흰 그림을 거리장으로. w, h = CSS px, k = 배율. 돌려주는 값은 텍스처 번호 */
  function relief(keyText, w, h, k, bevel, soft, draw, unit = 0) {
    const id = `${keyText}|${Math.round(w)}x${Math.round(h)}@${k.toFixed(2)}|${bevel}|${soft}`;
    const old = cache.get(id);
    if (old) return ((old.used = true), old.tex);
    const W = Math.max(4, Math.ceil(w * k));
    const H = Math.max(4, Math.ceil(h * k));
    Object.assign(pad2d.canvas, { width: W, height: H });
    pad2d.setTransform(W / w, 0, 0, H / h, 0, 0);
    pad2d.fillStyle = pad2d.strokeStyle = '#fff';
    pad2d.lineCap = pad2d.lineJoin = 'round';
    draw(pad2d);
    const px = pad2d.getImageData(0, 0, W, H).data;
    const at = x.mask(W, H);
    const m = new Uint8Array(memory(), at, W * H);
    for (let i = 0; i < m.length; i++) m[i] = px[i * 4 + 3];
    const tex = x.relief(bevel * k, soft, unit * k);
    cache.set(id, { tex, used: true });
    return tex;
  }
  /** 이번 장면에서 쓰지 않은 텍스처를 버린다 */
  function sweepCache() {
    const next = new Map();
    for (const [id, c] of cache) {
      if (c.used || id.startsWith('keep:')) next.set(id, { ...c, used: false });
      else x.drop(c.tex);
    }
    cache = next;
  }

  // -- 조각 --
  const F = { kind: 0, tex: 1, group: 2, type: 3, x: 4, y: 5, z: 6, bill: 7, hw: 8, hh: 9, alpha: 10, delay: 11, a: 12, b: 16, c: 20, d: 24, tint: 28, hot2: 32, hot: 36, hotT: 37, pulse: 38 };
  function add(p) {
    const f = new Float32Array(memory(), x.params(), 40);
    f[F.alpha] = 1;
    f[F.d + 3] = 0.0000035;
    for (const [k, v] of Object.entries(p)) {
      if (Array.isArray(v)) v.forEach((n, i) => (f[F[k] + i] = n));
      else f[F[k]] = v;
    }
    return x.add();
  }

  const api = { x, gl, canvas, relief, add, memory };
  let O = { left: 0, top: 0, w: 1, h: 1 }; // 캔버스 자리 (화면 px)
  let K = 1; // 캔버스 px / CSS px
  let center = null; // 카드 가운데 (화면 px). 있으면 좌표가 이 점 기준
  const px = (cx) => cx - (center ? center.x : O.left + O.w / 2);
  const py = (cy) => (center ? center.y : O.top + O.h / 2) - cy;
  const texK = () => Math.min(Math.max(K * 1.35, 1.6), 3);

  /** 화면 상자 r 에 판을 놓는다 */
  function plate(r, o) {
    const { u = 1, fill = FILL.obsidian, beads = 0, cut = [10, 10], glow = [0, 0, 0, 0], shadow = 0.7, tint = VIOLET, hot2 = VIOLET_HOT, circle = 0, edge = 0, seed = Math.random(), pad = 34, ...rest } = o;
    const hw = r.width / 2;
    const hh = r.height / 2;
    return add({
      kind: KIND.plate, x: px(r.left + hw), y: py(r.top + hh), hw: hw + pad, hh: hh + pad,
      a: [hw, hh, ...(cut === 'round' ? [-1, 0] : cut)], b: [u, fill, beads, edge], c: glow, d: [seed, circle, shadow], tint, hot2, ...rest,
    });
  }
  /** 마스크 조각: r = 화면 상자, draw 는 상자 왼쪽 위가 (0, 0) */
  function carve(key, r, draw, o = {}) {
    const { mat = MAT.gold, bevel = 3, soft = 1, rim = 0, shadow = 0.7, off = [1.5, -2.5], blur = 3, slope = 1, glow = [0, 0, 0, 0], pad = Math.ceil(Math.max(rim + blur + 5, glow[3] * 2.6, 6)), k = texK(), tint = [0.1, 0.045, 0.012], hot2 = [1, 0.9, 0.7], seed = 0.3, detail = r.height > 50 ? 1 : 0.35, ...rest } = o;
    const w = r.width + pad * 2;
    const h = r.height + pad * 2;
    const tex = relief(key, w, h, k, bevel, soft, (c) => {
      c.translate(pad, pad);
      draw(c);
    });
    return add({ kind: KIND.relief, tex, x: px(r.left + r.width / 2), y: py(r.top + r.height / 2), hw: w / 2, hh: h / 2, a: [mat, rim, k, shadow], b: [...off, blur, slope], c: glow, d: [seed, detail], tint, hot2, ...rest });
  }
  /** 요소 안의 글자를 줄 단위로 읽는다 (글자마다 실제 놓인 자리) */
  function textLines(el) {
    const out = [];
    const walk = document.createTreeWalker(el, NodeFilter.SHOW_TEXT);
    const range = document.createRange();
    for (let n = walk.nextNode(); n; n = walk.nextNode()) {
      const cs = getComputedStyle(n.parentElement);
      let line = null;
      for (let i = 0; i < n.data.length; i++) {
        if (!n.data[i].trim()) continue;
        range.setStart(n, i);
        range.setEnd(n, i + 1);
        const b = range.getBoundingClientRect();
        if (!b.width) continue;
        if (!line || Math.abs(line.top - b.top) > 3) {
          line = { font: `${cs.fontWeight} ${cs.fontSize} ${cs.fontFamily}`, size: parseFloat(cs.fontSize), top: b.top, height: b.height, left: b.left, right: b.right, chars: [] };
          out.push(line);
        }
        line.chars.push([n.data[i], b.left]);
        line.left = Math.min(line.left, b.left);
        line.right = Math.max(line.right, b.right);
      }
    }
    return out;
  }
  /** 글자를 돋을새김으로 */
  function text(el, o = {}) {
    return textLines(el).map((l) => {
      const { bevel = 0.075, rim = 0.03, ...rest } = o;
      const r = { left: l.left, top: l.top, width: l.right - l.left, height: l.height };
      return carve(`t:${l.font}:${l.chars.map(([c, p]) => c + Math.round(p - l.left)).join('')}`, r, (c) => {
        c.font = l.font;
        const m = c.measureText('A');
        const base = (l.height - m.fontBoundingBoxAscent - m.fontBoundingBoxDescent) / 2 + m.fontBoundingBoxAscent;
        for (const [ch, p] of l.chars) c.fillText(ch, p - l.left, base);
      }, { bevel: Math.max(1.1, +(l.size * bevel).toFixed(2)), rim: +(l.size * rim).toFixed(2), blur: Math.max(1.6, l.size * 0.07), off: [l.size * 0.03, -Math.max(1, l.size * 0.05)], ...rest });
    });
  }
  /** SVG 아이콘을 돋을새김으로 */
  function icon(svg, o = {}) {
    if (!svg) return [];
    const r = svg.getBoundingClientRect();
    if (!r.width) return [];
    return [carve(`i:${svg.innerHTML}`, r, (c) => drawSvg(c, svg), { bevel: 1.6, rim: 1, ...o })];
  }
  function drawSvg(c, svg) {
    for (const s of svg.querySelectorAll('path,circle,ellipse,rect,line,polyline,polygon')) {
      const cs = getComputedStyle(s);
      const m = s.getCTM();
      if (!m || cs.display === 'none') continue;
      const n = (k) => parseFloat(s.getAttribute(k) || 0);
      const p = new Path2D(s.tagName === 'path' ? s.getAttribute('d') : undefined);
      if (s.tagName === 'circle') p.arc(n('cx'), n('cy'), n('r'), 0, 7);
      else if (s.tagName === 'ellipse') p.ellipse(n('cx'), n('cy'), n('rx'), n('ry'), 0, 0, 7);
      else if (s.tagName === 'rect') p.roundRect(n('x'), n('y'), n('width'), n('height'), n('rx'));
      else if (s.tagName === 'line') p.moveTo(n('x1'), n('y1')), p.lineTo(n('x2'), n('y2'));
      else if (s.tagName !== 'path') {
        (s.getAttribute('points') || '').trim().split(/[\s,]+/).reduce((q, v, i, all) => (i % 2 ? (i === 1 ? p.moveTo(all[0], v) : p.lineTo(all[i - 1], v)) : 0, q), 0);
        if (s.tagName === 'polygon') p.closePath();
      }
      c.save();
      c.transform(m.a, m.b, m.c, m.d, m.e, m.f);
      // 어두운 색으로 칠한 부분은 구멍이다 (톱니바퀴 가운데)
      if (/^#[01]/.test(s.getAttribute('fill') || '')) c.globalCompositeOperation = 'destination-out';
      if (cs.fill !== 'none') c.fill(p);
      if (cs.stroke !== 'none') {
        c.lineWidth = parseFloat(cs.strokeWidth) || 1;
        c.stroke(p);
      }
      c.restore();
    }
  }

  const STAR4 = (c, cx, cy, R, r) => {
    c.beginPath();
    for (let i = 0; i < 8; i++) {
      const a = (i * Math.PI) / 4 - Math.PI / 2;
      const q = i & 1 ? r : R;
      c.lineTo(cx + Math.cos(a) * q, cy + Math.sin(a) * q);
    }
    c.closePath();
    c.fill();
  };
  // -- SHADOWS 로고 (홈의 제목과 게임 위쪽) --
  const LATIN = "800 100px Cinzel, 'Times New Roman', serif";
  const HAN = "800 100px 'Nanum Myeongjo', serif";
  const logoFonts = (ms = 2000) => Promise.race([Promise.all([document.fonts.load(LATIN, 'SHADOWS'), document.fonts.load(HAN, '섀도우즈')]).catch(() => 0), new Promise((r) => setTimeout(r, ms))]);
  /** lw = SHADOWS 글자 줄의 너비(px), sub = 아래에 섀도우즈와 금줄도 넣기, wide = 양옆으로 금줄을 뻗은 가로 띠의 너비. 돌려주는 w, h, base(글자 밑줄)는 px */
  function logoMask(lw, k, sub = true, wide = 0) {
    const fs = lw / 5.05; // 글자 크기 (자간 포함 로고 너비가 lw 가 되도록 아래에서 맞춘다)
    const pad = fs * 0.22;
    const w = (wide || lw) + pad * 2;
    const h = fs * (sub ? 1.42 : 1.0) + pad * 2;
    k = Math.min(k, 2100 / w);
    const base = pad + fs * 0.93; // 제목 밑줄
    const low = pad + fs * 1.36;
    const row = (c, font, size, text, gap, cx, y, width) => {
      c.font = font.replace('100px', `${size}px`);
      const adv = [...text].map((ch) => c.measureText(ch).width + size * gap);
      const total = adv.reduce((a, b) => a + b, 0) - size * gap;
      const q = width ? width / total : 1;
      c.save();
      c.translate(cx, y);
      c.scale(q, q);
      [...text].reduce((at, ch, i) => (c.fillText(ch, at, 0), at + adv[i]), -total / 2);
      c.restore();
      return total * q;
    };
    const tex = relief(sub ? 'title' : `logo${Math.round(wide)}`, w, h, k, fs * 0.075, 1, (c) => {
      const m = w / 2;
      row(c, LATIN, fs, 'SHADOWS', 0.05, m, base, lw);
      if (wide) {
        // 글자 옆: 별에서 시작해 끝으로 갈수록 가늘어지는 금줄
        const y = base - fs * 0.35;
        for (const s of [-1, 1]) {
          const at = m + s * (lw / 2 + fs * 0.42);
          STAR4(c, at, y, fs * 0.2, fs * 0.055);
          c.beginPath();
          c.moveTo(at + s * fs * 0.27, y - fs * 0.034);
          c.lineTo(m + (s * wide) / 2, y);
          c.lineTo(at + s * fs * 0.27, y + fs * 0.034);
          c.fill();
        }
      }
      if (!sub) return;
      const half = row(c, HAN, fs * 0.19, '섀도우즈', 0.9, m, low) / 2 + fs * 0.2;
      for (const s of [-1, 1]) {
        // 부제 양옆: 끝으로 갈수록 가늘어지는 금줄과 네 갈래 별
        const [a, b, y] = [m + s * (half + fs * 0.1), m + s * lw * 0.49, low - fs * 0.07];
        c.beginPath();
        c.moveTo(a, y - fs * 0.014);
        c.lineTo(b, y);
        c.lineTo(a, y + fs * 0.014);
        c.fill();
        STAR4(c, m + s * half, y, fs * 0.075, fs * 0.022);
      }
    });
    return { tex, w, h, hw: w / 2, hh: h / 2, k, fs, base, split: 1 - (base + fs * 0.12) / h };
  }
  /** 로고를 화면의 (cx, 글자 밑줄 y) 자리에 놓는다 */
  function logo(cx, y, lw, o = {}) {
    const { sub = true, wide = 0, turn = 0, glint = 1.4, shadow = 1, glow = [0.10, 0.05, 0.02, 0], gain = 1.06, k = texK(), ...rest } = o; // gain = 밝기 (작게 쓸수록 어두워 보여 올린다)
    const m = logoMask(lw, k, sub, wide);
    return add({ kind: KIND.logo, tex: m.tex, x: px(cx), y: py(y - m.base + m.hh), hw: m.hw, hh: m.hh, a: [m.hw, m.hh, m.k, shadow], b: [turn, glint, m.fs * 0.10, m.fs * 0.055], c: [...glow.slice(0, 3), glow[3] || m.fs * 0.11], d: [539 / (lw / 2 + m.fs * 0.22), gain], ...rest });
  }

  // -- 굽기 도구용 (tools/bake-ui.html): w x h 상자를 k 배로 한 장 그린다 --
  api.still = (w, h, k, build) => {
    center = null;
    O = { left: 0, top: 0, w, h };
    K = k;
    Object.assign(canvas, { width: Math.round(w * k), height: Math.round(h * k) });
    x.begin(SCENE.flat, w, h, 0);
    build({ plate, text, carve, logo });
    x.frame(4, canvas.width, canvas.height);
  };

  // -- 구슬 --
  api.logoFonts = logoFonts;
  api.orbGlyph = (type, n = 384) => {
    const { s, f } = ORB_ART[type];
    return relief(`keep:orb:${type}`, n, n, 1, 0, 0, (c) => {
      c.scale(n / 24, n / 24);
      c.translate(12, 12);
      c.scale(0.94, 0.94);
      c.translate(-12, -12);
      c.lineWidth = 2.3;
      if (s) c.stroke(new Path2D(s));
      if (f) c.fill(new Path2D(f));
    }, n / 2);
  };
  api.orbColors = (type) => {
    const f = new Float32Array(memory(), x.params(), 40);
    f.set(ORB_ART[type].tint, F.tint);
    f.set(ORB_ART[type].hot, F.hot2);
  };

  /** 구슬 뽑기 장면용 붓: 한 알을 돌려 그린 캔버스를 준다. 다른 장면이 캔버스를 쓰는 중이면 null */
  api.orbBrush = (type, n = 216) => {
    if (step || api.dead) return null;
    const i = ORB_ORDER.indexOf(type);
    const tex = api.orbGlyph(type);
    return (yaw, tilt, t, hot = 0.6) => {
      if (step || api.dead) return null;
      if (canvas.width !== n || canvas.height !== n) Object.assign(canvas, { width: n, height: n });
      api.orbColors(type);
      x.orb_spin(i, tex, t, n, yaw, tilt, hot);
      return canvas;
    };
  };

  // -- 그리기 주기 --
  let raf = 0;
  let last = 0;
  let step = null; // (dt, t) => 다음 장면까지 기다릴 ms (0 = 매 장면)
  let wait = 0;
  let drawn = 0;
  let detail = 1; // 느린 기기에서 해상도를 낮춘다
  let slow = { n: 0, sum: 0 };
  function tick(t) {
    raf = step && canvas.isConnected ? requestAnimationFrame(tick) : 0;
    if (!raf) return;
    const gap = t - last;
    last = t;
    if (document.hidden) return void (drawn = t);
    if (gap < 200 && (slow.sum += gap, ++slow.n) >= 50) {
      const avg = slow.sum / slow.n;
      slow = { n: 0, sum: 0 };
      if (avg > 27 && detail > 0.5) {
        detail *= 0.8;
        api.onDetail?.();
      }
    }
    if (t - drawn < wait - 4) return;
    const dt = Math.min((t - drawn) / 1000, 0.1);
    drawn = t;
    wait = step(dt, t) || 0;
  }
  function run(fn) {
    step = fn;
    last = drawn = performance.now();
    wait = 0;
    slow = { n: 0, sum: 0 };
    if (!raf && fn) raf = requestAnimationFrame(tick);
  }
  /** 캔버스를 host 안에 놓고 크기를 맞춘다. box = 그릴 자리 (화면 px) */
  function mount(host, box, cap) {
    if (canvas.parentNode !== host) host.prepend(canvas);
    O = { left: box.left, top: box.top, w: box.width, h: box.height };
    const area = O.w * O.h;
    K = Math.min(Math.max(devicePixelRatio || 1, phone() ? 1 : 1.5), 2, Math.sqrt(cap / area)) * detail;
    const w = Math.max(2, Math.round(O.w * K));
    const h = Math.max(2, Math.round(O.h * K));
    if (canvas.width !== w || canvas.height !== h) Object.assign(canvas, { width: w, height: h });
    const at = host.getBoundingClientRect();
    canvas.style.cssText = `left:${O.left - at.left - host.clientLeft}px;top:${O.top - at.top - host.clientTop}px;width:${O.w}px;height:${O.h}px`;
  }
  const draw = (dt) => x.frame(dt, canvas.width, canvas.height);
  api.stop = () => {
    run(null);
    api.onDetail = null;
    canvas.remove();
  };
  /** 쓸 글꼴 조각이 모두 내려올 때까지 */
  const fonts = (els, ms = 2500) => {
    const want = new Map();
    for (const el of els) {
      const cs = getComputedStyle(el);
      const f = `${cs.fontWeight} ${cs.fontSize} ${cs.fontFamily}`;
      want.set(f, (want.get(f) || '') + el.textContent);
    }
    return Promise.race([Promise.all([...want].map(([f, t]) => document.fonts.load(f, t).catch(() => 0))), new Promise((r) => setTimeout(r, ms))]);
  };

  // ================================================================ 홈 화면
  const shown = (el) => !!el && el.getClientRects().length > 0;
  // ================================================================ 시작 로고
  /** 밑그림 세 장을 미리 받는다: 은은한 빛, 법선과 거칠기, 글자와 깊이 */
  const intro = {
    art: Promise.all(['intro-a.webp', 'intro-n.webp', 'intro-i.webp'].map(async (n) => {
      const r = await fetch(asset(n));
      if (!r.ok) throw new Error(`${r.status} ${n}`);
      return createImageBitmap(await r.blob(), { colorSpaceConversion: 'none', premultiplyAlpha: 'none' });
    })),
  };
  intro.art.catch(() => 0); // 못 받으면 api.intro 가 알린다
  /** host 를 가득 채운 어둠에서 돌기둥 SHADOW 가 드러난다 (cpp/dawn.hpp). hit = 음악이 터지는 순간(초), swell = 다시 차오르는 꼭대기(초), end = 어두워지기 시작(초). skip = 건너뛰기 약속. 화면이 완전히 어두워지면 끝난다 */
  api.intro = async (host, { hit, swell, end, still = false, skip, onStart }) => {
    const art = await intro.art;
    gl.getExtension('EXT_color_buffer_float');
    const ids = art.map((pic) => {
      const t = gl.createTexture();
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, t);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, pic);
      gl.generateMipmap(gl.TEXTURE_2D);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      for (const k of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T]) gl.texParameteri(gl.TEXTURE_2D, k, gl.CLAMP_TO_EDGE);
      pic.close();
      return put(t);
    });
    x.dawn_art(...ids);
    const keep = detail;
    let fine = 1; // 첫 장면을 재 보고 무거우면 줄인다
    const layout = () => {
      const box = host.getBoundingClientRect();
      mount(host, box, Math.min(box.width * box.height * devicePixelRatio ** 2, 3.7e6) * fine); // 화면의 점 그대로. 밑그림(2560x1440)보다 곱게는 그리지 않는다
    };
    layout();
    api.onDetail = layout;
    window.addEventListener('resize', layout);
    let quit = 0; // 건너뛴 순간 (초)
    let t0 = 0;
    skip.then(() => (quit = Math.max((performance.now() - t0) / 1000, 0.001)));
    api.introAt = (t, light = 1) => x.dawn(t, hit, swell, light, canvas.width, canvas.height); // 정지 화면 확인용
    if (import.meta.env.DEV) window.__intro = api;
    // 처음 그릴 때 그래픽 카드가 셰이더를 준비하느라 멈춘다. 시계를 켜기 전에 어둠 속에서 미리 겪고, 이어서 한 장 그리는 데 걸리는 시간을 잰다
    const trial = () => {
      const from = performance.now();
      api.introAt(hit + 0.4, 0);
      gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(4));
      return performance.now() - from;
    };
    trial();
    const ms = Math.min(trial(), trial());
    if (ms > 10) (fine = Math.max(10 / ms, 0.25)), layout();
    await new Promise((done) => {
      run((dt, now) => {
        if (!t0) {
          t0 = now;
          host.classList.add('play');
          onStart?.();
        }
        const t = (now - t0) / 1000;
        const out = quit ? (t - quit) / 0.28 : (t - end) / 0.6;
        const light = Math.min(1, Math.max(0, 1 - out));
        still ? api.introAt(hit + 1.3, light * Math.min(1, t / 0.5)) : api.introAt(t, light);
        if (out >= 1) done();
      });
      skip.then(() => setTimeout(done, 700)); // 창이 가려져 그리기가 멈춰 있어도 넘어간다
    });
    window.removeEventListener('resize', layout);
    api.stop();
    x.dawn_end();
    detail = keep;
  };

  let homeEl = null;
  let homeOff = null;
  let homeLay = null; // 홈을 다시 그려 이어 가는 함수
  let resting = false; // 도감이 열려 있어 카드에 렌더러를 내준 동안
  let still = null; // 그동안 홈에 걸어 두는 정지 그림
  api.home = async (host) => {
    if (homeEl === host && homeOff) return;
    homeEl = host;
    const parts = new Map(); // 버튼 -> 조각 번호들
    let first = true;
    let dead = false;
    let queued = 0;
    const layout = () => {
      if (dead || !shown(host)) return;
      const box = host.getBoundingClientRect();
      if (!box.width) return;
      center = null;
      mount(host, box, phone() ? 1.7e6 : 4e6);
      x.begin(SCENE.flat, box.width, box.height, phone() ? 1 : 0);
      parts.clear();
      const q = (s) => [...host.querySelectorAll(s)].filter(shown);
      const all = (btn, ids) => parts.set(btn, ids.flat());
      const small = box.height < 700;
      let n = 0;
      const lag = () => (first ? 0.05 * n++ : 0);
      const at = (el) => el.getBoundingClientRect();
      const grow = (r, l, t, rt, b) => ({ left: r.left - l, top: r.top - t, width: r.width + l + rt, height: r.height + t + b });
      // 위쪽 메뉴 띠와 오른쪽 기둥: 화면 밖까지 걸친 큰 판이라 안쪽 테두리만 보인다
      for (const el of q('.lb-side')) {
        const r = at(el);
        plate(grow(r, 0, 40, 40, 40), { u: small ? 0.7 : 0.86, fill: FILL.night, cut: [0, 0], shadow: 0.9, seed: 0.63, pad: 26 });
      }
      for (const el of q('.lb-top')) {
        const r = at(el);
        plate(grow(r, 40, 40, 40, 0), { u: small ? 0.7 : 0.86, fill: FILL.night, cut: [0, 0], shadow: 0.95, seed: 0.31, pad: 26 });
      }
      for (const [i, el] of q('.lb-panel').entries()) plate(at(el), { u: small ? 0.8 : 1, fill: FILL.night, beads: 1, cut: [22, 22], shadow: 0.85, seed: 0.2 + i * 0.4 });
      // 플레이: 화살 판 + 왼쪽 끝에 물린 둥근 문장
      for (const el of q('.lb-play')) {
        const r = at(el);
        const R = r.height * 0.69;
        const cy = r.top + r.height / 2;
        const id = [plate(r, { u: small ? 0.66 : 0.8, fill: FILL.enamel, beads: 0, cut: [r.height * 0.36, r.height / 2], tint: VIOLET, hot2: VIOLET_HOT, glow: [0.13, 0.07, 0.025, 10], shadow: 0.9, pad: 34, seed: 0.4 })];
        const m = { left: r.left - R, top: cy - R, width: R * 2, height: R * 2 };
        id.push(plate(m, { u: small ? 0.74 : 0.9, fill: FILL.enamel, beads: 1, cut: 'round', tint: [0.05, 0.02, 0.22], hot2: VIOLET_HOT, shadow: 1, seed: 0.12, glow: [0.15, 0.08, 0.03, 9] }));
        const s = R * 1.34;
        id.push(carve(`med${Math.round(s)}`, { left: r.left - s / 2, top: cy - s / 2, width: s, height: s }, (c) => {
          c.save();
          c.translate(s * 0.255, s * 0.16);
          c.scale((s * 0.49) / 100, (s * 0.49) / 100);
          c.fill(new Path2D(HOOD), 'evenodd');
          c.beginPath(), c.ellipse(41.5, 49, 6.4, 3.2, 0.38, 0, 7), c.ellipse(58.5, 49, 6.4, 3.2, -0.38, 0, 7), c.fill();
          c.restore();
          for (let i = 0; i < 4; i++) {
            const a = (i * Math.PI) / 2;
            STAR4(c, s / 2 + Math.sin(a) * s * 0.455, s / 2 - Math.cos(a) * s * 0.455, s * 0.05, s * 0.02);
          }
        }, { bevel: R * 0.07, soft: 1, rim: 1, k: 3 }));
        id.push(text(el, { bevel: 0.1, rim: 0.044, detail: 0.5, k: 3 }));
        all(el, id);
      }
      for (const el of q('.lb-tab')) {
        const on = el.classList.contains('on');
        const r = at(el);
        const id = [text(el, on ? { bevel: 0.09, rim: 0.04 } : { mat: MAT.ivory, bevel: 0.08, rim: 0.04, tint: [0.5, 0.3, 1] })];
        if (on) {
          const w = r.width * 0.86;
          const b = { left: r.left + (r.width - w) / 2, top: r.bottom - 15, width: w, height: 18 };
          id.push(carve(`tab${Math.round(w)}`, b, (c) => {
            for (const d of [-1, 1]) c.beginPath(), c.moveTo(w / 2 + d * 12, 7.6), c.lineTo(w / 2 + (d * w) / 2, 9), c.lineTo(w / 2 + d * 12, 10.4), c.closePath(), c.fill();
            STAR4(c, w / 2, 9, 9, 3.6);
          }, { bevel: 2.4, rim: 0.8, glow: [0.34, 0.18, 0.05, 7] }));
        }
        all(el, id);
      }
      for (const el of q('.logo-en')) {
        const r = at(el);
        logo(r.left + r.width / 2, r.top + r.height * 0.84, r.width, { delay: lag(), glow: [0.2, 0.1, 0.03, 0] });
      }
      for (const el of q('.tagline')) text(el, { mat: MAT.ivory, bevel: 0.08, rim: 0.05, shadow: 1, delay: lag() });
      for (const el of q('.v-play')) {
        const r = at(el);
        const d = lag();
        const id = [plate(r, { u: r.height > 60 ? 1 : 0.8, fill: FILL.enamel, beads: 1, cut: [r.width * 0.07, r.height / 2], tint: VIOLET, hot2: VIOLET_HOT, glow: [0.17, 0.09, 0.03, 14], shadow: 0.85, pad: 46, seed: 0.4, delay: d })];
        id.push(text(el, { bevel: 0.1, rim: 0.044, soft: 1, slope: 0.9, detail: 0.5, k: 3, delay: d + 0.05 }));
        // 양 끝의 보석
        for (const s of [-1, 1]) {
          const g = { left: (s < 0 ? r.left : r.right) - 12, top: r.top + r.height / 2 - 12, width: 24, height: 24 };
          id.push(plate(g, { u: 0.36, fill: FILL.enamel, beads: 0, cut: [12, 12], tint: [1, 0.3, 0.04], hot2: [1, 0.85, 0.5], glow: [0.42, 0.17, 0.03, 9], seed: 0.7, delay: d + 0.1 }));
        }
        all(el, id);
      }
      for (const el of q('.v-btn')) {
        const r = at(el);
        all(el, [plate(r, { u: r.height > 50 ? 0.68 : 0.58, fill: FILL.enamel, cut: [12, 12], tint: [0.05, 0.02, 0.2], hot2: VIOLET_HOT, shadow: 0.8, seed: 0.55 }), text(el, { bevel: 0.09, rim: 0.045 }), icon(el.querySelector('svg'), { bevel: 1.8, rim: 0.8 })]);
      }
      for (const el of q('.v-round')) {
        all(el, [plate(at(el), { u: 0.6, fill: FILL.obsidian, beads: 1, cut: 'round', seed: 0.2 }), icon(el.querySelector('svg'), { bevel: 2, rim: 0.9 })]);
      }
      for (const el of q('.section-title, .rk-name')) text(el, { bevel: 0.085, rim: 0.045, delay: lag() });
      for (const [i, el] of q('.mode-card').entries()) {
        const r = at(el);
        const d = lag();
        const id = [plate(r, { u: small ? 0.72 : 0.88, fill: FILL.night, beads: 1, cut: [14, 14], seed: 0.15 + i * 0.27, shadow: 0.85, delay: d })];
        id.push(text(el.querySelector('b'), { bevel: 0.09, rim: 0.045, delay: d + 0.04 }));
        const more = el.querySelector('small');
        if (more) id.push(text(more, { mat: MAT.ivory, bevel: 0.07, rim: 0.03, delay: d + 0.04 }));
        all(el, id);
      }
      sweepCache();
      for (const [b, ids] of parts) if (b.matches(':hover, :focus-visible')) ids.forEach((i) => x.hot(i, 1));
      if (!first || calm()) draw(3);
      first = false;
      document.documentElement.classList.add('forge-on');
      wake();
    };
    let awake = 0;
    const wake = (ms = 1200) => {
      awake = Math.max(awake, performance.now() + ms);
      wait = 0;
    };
    const loop = (dt, t) => {
      if (!shown(host)) return 250;
      draw(dt);
      return t < awake ? 0 : calm() ? 400 : 32;
    };
    const relay = () => {
      clearTimeout(queued);
      queued = setTimeout(() => {
        if (!still) return layout();
        if (step) return; // 카드를 크게 보는 중
        api.homeWake(); // 창 크기가 바뀌었다: 정지 그림을 새로 뜬다
        api.homeRest();
      }, 30);
    };
    await Promise.all([fonts([...host.querySelectorAll('.ft')]), logoFonts()]);
    if (dead || homeEl !== host) return;
    const over = (on) => (e) => {
      const b = e.target.closest?.('button');
      if (!b || !parts.has(b) || (!on && b.contains(e.relatedTarget))) return;
      parts.get(b).forEach((i) => x.hot(i, on));
      wake();
    };
    const ro = new ResizeObserver(relay);
    const mo = new MutationObserver((l) => l.some((m) => m.target !== canvas && !m.target.closest?.('.v-embers') && ![...m.addedNodes, ...m.removedNodes].includes(canvas)) && relay());
    const ev = [
      ['pointerover', over(1)], ['pointerout', over(0)], ['focusin', over(1)], ['focusout', over(0)],
      ['pointerdown', (e) => parts.get(e.target.closest?.('button'))?.forEach((i) => x.hot(i, 1.7))],
      ['pointerup', (e) => parts.get(e.target.closest?.('button'))?.forEach((i) => x.hot(i, e.pointerType === 'touch' ? 0 : 1))],
      ['pointermove', (e) => e.pointerType === 'mouse' && (x.light(px(e.clientX), py(e.clientY) + 40, 230), wake(500))],
    ];
    ev.forEach(([k, f]) => host.addEventListener(k, f, { passive: true }));
    ro.observe(host);
    mo.observe(host.querySelector('.lb'), { subtree: true, childList: true, attributes: true, attributeFilter: ['class'] });
    homeLay = () => {
      api.onDetail = relay;
      layout();
      run(loop);
    };
    homeOff = () => {
      dead = true;
      still?.remove();
      still = null;
      ro.disconnect();
      mo.disconnect();
      ev.forEach(([k, f]) => host.removeEventListener(k, f));
      homeOff = homeEl = homeLay = null;
    };
    homeLay();
    if (resting) api.homeRest();
  };
  /** 홈을 정지 그림으로 바꿔 걸고 렌더러를 비운다 (홈 위에 도감이 열렸을 때). 홈이 아니면 아무 일도 없다 */
  api.homeRest = () => {
    resting = true;
    if (!homeOff || still) return;
    draw(3); // 나타나는 중이던 버튼도 다 나온 모습으로
    still = Object.assign(document.createElement('canvas'), { width: canvas.width, height: canvas.height, className: canvas.className });
    still.style.cssText = canvas.style.cssText;
    still.getContext('2d').drawImage(canvas, 0, 0);
    canvas.before(still);
    api.stop();
  };
  api.homeWake = () => {
    resting = false;
    if (!still) return;
    homeLay();
    still.remove();
    still = null;
  };
  /** 홈을 떠날 때 */
  api.homeEnd = () => {
    if (!homeOff) return void (homeEl = null);
    homeOff();
    api.stop();
  };

  // ================================================================ 능력 발동 카드
  /** 카드 모서리 덩굴무늬 (왼쪽 위 하나, 72 x 72) */
  const VINE = 'M4 70V22C4 11 11 4 22 4H70M12 60C12 44 17 40 26 41C34 42 34 54 26 53C21 52 22 46 26 47M60 12C44 12 40 17 41 26C42 34 54 34 53 26C52 21 46 22 47 26M14 32C15 21 21 15 32 14M20 40C22 28 28 22 40 20';
  /** 카드 앞면: 금테, 구슬, 이름표, 설명. r = 카드 상자 (화면 px), front = 조각마다 붙일 묶음 */
  function cardFront(cardEl, type, r, { u, small, mob, cut, front }) {
    const { tint, hot } = ORB_ART[type];
    const mid = { x: r.left + r.width / 2, y: r.top + r.height / 2 };
    // 앞면: 금테 + 흑요석 바탕 + 덩굴무늬
    plate(r, { u, fill: FILL.obsidian, beads: 1, cut, ...front, seed: 0.35, shadow: 0 });
    const inset = u * 11.6 + 1;
    const vr = { left: r.left + inset, top: r.top + inset, width: r.width - inset * 2, height: r.height - inset * 2 };
    const vs = small ? 0.62 : 0.86;
    const at = (sel) => cardEl.querySelector(sel).getBoundingClientRect();
    const grow = (b, d, e = d) => ({ left: b.left - d, top: b.top - e, width: b.width + d * 2, height: b.height + e * 2 });
    const name = at('.cc-name');
    const art = at('.cc-art');
    const kind = at('.cc-type');
    const desc = at('.cc-desc');
    plate(name, { u: small ? 0.5 : 0.62, fill: FILL.enamel, cut: [name.height * 0.32, name.height / 2], tint: tint.map((v) => 0.03 + v * 0.8), hot2: hot, ...front, z: 3, seed: 0.8 });
    plate(art, { u: small ? 0.56 : 0.7, fill: FILL.sanctum, cut: [18, 18], tint, hot2: hot, circle: Math.min(art.width, art.height) * 0.445, ...front, z: 2, seed: 0.1, shadow: 0.9 });
    plate(desc, { u: small ? 0.46 : 0.58, fill: FILL.parchment, cut: [10, 10], ...front, z: 3, seed: (type.length * 0.37) % 1, shadow: 0.9 });
    plate(kind, { u: small ? 0.32 : 0.4, fill: FILL.enamel, cut: [kind.height * 0.4, kind.height / 2], tint: tint.map((v) => 0.02 + v * 0.35), hot2: hot, ...front, z: 5, seed: 0.9, shadow: 1 });
    carve(`vines${Math.round(vr.height)}`, vr, (c) => {
      c.lineWidth = 2.1;
      for (const [sx, sy] of [[1, 1], [-1, 1], [1, -1], [-1, -1]]) {
        c.save();
        c.translate(sx > 0 ? 0 : vr.width, sy > 0 ? 0 : vr.height);
        c.scale(sx * vs * (sy > 0 ? 1 : 0.62), sy * vs * (sy > 0 ? 1 : 0.62)); // 아래쪽은 글을 가리지 않게 작게
        c.stroke(new Path2D(VINE));
        STAR4(c, 9, 9, 9, 3.4);
        c.restore();
      }
    }, { bevel: 2.2, rim: 0.8, shadow: 0.9, ...front, z: 6 });
    // 옆구리와 위아래 보석
    const gem = small ? 7 : 9.5;
    for (const [gx, gy] of [[r.left + inset * 0.5, mid.y], [r.right - inset * 0.5, mid.y], [mid.x, r.top + inset * 0.5], [mid.x, r.bottom - inset * 0.5]])
      plate({ left: gx - gem, top: gy - gem, width: gem * 2, height: gem * 2 }, { u: 0.27, fill: FILL.enamel, cut: [gem, gem], tint, hot2: hot, glow: [...tint.map((v) => v * 0.6), 7], ...front, z: 8, pad: 22 });
    const R = Math.min(art.width, art.height) * (small ? 0.35 : 0.345);
    add({ kind: KIND.glow, ...front, bill: 1, x: px(art.left + art.width / 2), y: py(art.top + art.height / 2), z: 14, hw: R * 2.1, hh: R * 2.1, a: [4], tint: tint.map((v) => v * 0.55), hot2: tint });
    add({ kind: KIND.orb, tex: api.orbGlyph(type), type: ORB_ORDER.indexOf(type), ...front, bill: 1, x: px(art.left + art.width / 2), y: py(art.top + art.height / 2), z: 34, hw: R * 1.1, hh: R * 1.1, a: [mob ? 16 : 30, 0.5, 0, mob ? 2 : 4], c: [1.3 / (R * K)], tint, hot2: hot, hot: 0.75, hotT: 0.75 });
    text(cardEl.querySelector('.cc-name'), { mat: MAT.ivory, bevel: 0.09, rim: 0.05, ...front, z: 6 });
    text(cardEl.querySelector('.cc-type'), { bevel: 0.09, rim: 0.04, ...front, z: 7 });
    text(cardEl.querySelector('.cc-desc'), { mat: MAT.ink, bevel: 0, soft: 0, rim: 0, shadow: 0, pad: 3, ...front, z: 4, k: Math.max(texK(), 2.4) });
  }
  /** 도감용: 카드 앞면을 그림 한 장으로 찍는다. 화면 장면이 그려지는 동안에는 기다린다. 돌려주는 값은 그림 주소 */
  api.face = async (cardEl, type) => {
    await fonts([...cardEl.querySelectorAll('.cc-name, .cc-type, .cc-desc')], 500);
    for (const k of ['relief', 'plate', 'glow', 'orb']) x.warm(KIND[k]);
    await new Promise((r) => setTimeout(r, 0)); // 한 장 찍을 때마다 화면에 숨 쉴 틈을 준다
    for (let i = 0; step && cardEl.offsetWidth && i < 200; i++) await new Promise((r) => setTimeout(r, 100));
    if (step || api.dead || !cardEl.offsetWidth) return null;
    const r = cardEl.getBoundingClientRect();
    const own = new Set(cache.keys());
    const pad = 26;
    const k = Math.min(2, Math.max(1.5, window.devicePixelRatio || 1));
    center = null;
    O = { left: r.left - pad, top: r.top - pad, w: r.width + pad * 2, h: r.height + pad * 2 };
    K = k;
    Object.assign(canvas, { width: Math.round(O.w * k), height: Math.round(O.h * k) });
    x.begin(SCENE.flat, O.w, O.h, 0);
    const opt = { u: 0.92, small: r.width < 300, mob: false, cut: [14, 14], front: { group: GROUP.fix } };
    plate(r, { u: opt.u, edge: 1, cut: opt.cut, shadow: 0.9, pad: 24 });
    cardFront(cardEl, type, r, opt);
    x.frame(4, canvas.width, canvas.height);
    const out = Object.assign(document.createElement('canvas'), { width: canvas.width, height: canvas.height });
    out.getContext('2d').drawImage(canvas, 0, 0);
    // 이 카드만 쓴 글자 텍스처는 바로 버린다
    for (const [id, c] of cache)
      if (!own.has(id) && !id.startsWith('keep:')) {
        x.drop(c.tex);
        cache.delete(id);
      }
    const blob = await new Promise((done) => out.toBlob(done, 'image/webp', 0.94));
    return blob && URL.createObjectURL(blob);
  };
  api.card = async (host, { type, side }) => {
    const cardEl = host.querySelector('.cutin-card');
    x.warm(KIND.glow);
    x.warm(KIND.band);
    x.warm(KIND.orb);
    await fonts([...host.querySelectorAll('.cc-name, .cc-type, .cc-desc, .cutin-who small, .cutin-who b')], 500);
    if (!cardEl?.isConnected) return false;
    const { tint, hot } = ORB_ART[type];
    const mob = phone();
    const small = innerHeight < 620 || innerWidth < 620;
    const box = { left: 0, top: 0, width: innerWidth, height: innerHeight };
    const build = () => {
      center = null;
      mount(host, box, mob ? 1.3e6 : 3.2e6);
      x.begin(SCENE.card, O.w, O.h, mob ? 1 : 0);
      const r = cardEl.getBoundingClientRect();
      const team = TEAM[side];
      const mid = { x: r.left + r.width / 2, y: r.top + r.height / 2 };
      add({ kind: KIND.band, group: GROUP.band, x: 0, y: py(mid.y), hw: O.w / 2 + 2, hh: (small ? 74 : 112) + 60, a: [O.w / 2, small ? 74 : 112, 1, 1], tint: team.tint, hot2: team.hot });
      x.card_at(px(mid.x), py(mid.y));
      x.spark_color(...tint, ...hot);
      center = mid;
      const far = Math.max(r.width, r.height);
      add({ kind: KIND.glow, group: GROUP.behind, hw: far * 1.25, hh: far * 1.25, a: [1], tint: tint.map((v) => v * 0.8), hot2: hot, delay: 0.25 });
      add({ kind: KIND.glow, group: GROUP.behind, hw: r.width / 2 + 150, hh: r.height / 2 + 150, a: [0, r.width / 2 - 8, r.height / 2 - 8, 34], tint: tint.map((v) => v * 0.55), delay: 0.2 });
      for (const pulse of [0, 0.12]) add({ kind: KIND.glow, group: GROUP.ring, hw: far * 1.1, hh: far * 1.1, a: [2, 0, 0, 0], tint, hot2: hot, pulse });
      const cut = [16, 16];
      const front = { group: GROUP.front };
      const u = small ? 0.86 : 1.18;
      for (let i = 0; i < 8; i++) plate(r, { u, edge: 1, cut, shadow: 0, pad: 2, group: GROUP.slab, pulse: 1.35 });
      // 뒷면
      plate(r, { u, fill: FILL.enamel, beads: 1, cut, group: GROUP.back, seed: 0.6 });
      const s = r.width * 0.62;
      carve('cardback', { left: mid.x - s / 2, top: mid.y - s / 2, width: s, height: s }, (c) => {
        STAR4(c, s / 2, s / 2, s * 0.48, s * 0.1);
        c.lineWidth = s * 0.022;
        for (const q of [0.3, 0.42]) c.beginPath(), c.arc(s / 2, s / 2, s * q, 0, 7), c.stroke();
      }, { bevel: s * 0.05, soft: 2, rim: 1.2, group: GROUP.back });
      cardFront(cardEl, type, r, { u, small, mob, cut, front });
      center = null;
      for (const el of host.querySelectorAll('.cutin-who small')) text(el, { mat: MAT.ivory, bevel: 0.08, rim: 0.05, group: GROUP.slide, delay: 0.18, shadow: 0.9 });
      for (const el of host.querySelectorAll('.cutin-who b')) text(el, { bevel: 0.085, rim: 0.035, soft: 2, slope: 1.1, group: GROUP.slide, delay: 0.1, blur: 7, shadow: 1, glow: [0.13, 0.07, 0.02, 12], pad: 34 });
      sweepCache();
    };
    build();
    if (calm()) draw(1.2);
    const lean = (e) => e.pointerType === 'mouse' && x.tilt((e.clientX / innerWidth - 0.5) * 0.5, (e.clientY / innerHeight - 0.5) * 0.3);
    host.addEventListener('pointermove', lean, { passive: true });
    api.cardOff = () => host.removeEventListener('pointermove', lean);
    run((dt) => draw(dt));
    return true;
  };
  api.cardLeave = () => x.leave();
  api.cardEnd = () => {
    api.cardOff?.();
    api.cardOff = null;
    api.stop();
  };
  /** 치환 장면: 띠와 글씨만 금속으로 (말 그림은 HTML 그대로) */
  api.swap = async (host, side) => {
    x.warm(KIND.band);
    await fonts([...host.querySelectorAll('.sw-title small, .sw-title b, .sw-note')], 500);
    if (!host.querySelector('.sw-stage')) return;
    center = null;
    mount(host, { left: 0, top: 0, width: innerWidth, height: innerHeight }, phone() ? 1.3e6 : 3.2e6);
    x.begin(SCENE.flat, O.w, O.h, phone() ? 1 : 0);
    const b = host.querySelector('.cutin-band').getBoundingClientRect();
    add({ kind: KIND.band, group: GROUP.band, x: 0, y: py(b.top + b.height / 2), hw: O.w / 2 + 2, hh: b.height / 2 + 60, a: [O.w / 2, b.height / 2, 1, 1], tint: TEAM[side].tint, hot2: TEAM[side].hot });
    for (const el of host.querySelectorAll('.sw-title small')) text(el, { mat: MAT.ivory, bevel: 0.08, rim: 0.05, delay: 0.1 });
    for (const el of host.querySelectorAll('.sw-title b')) text(el, { bevel: 0.085, rim: 0.035, soft: 2, blur: 6, glow: [0.34, 0.18, 0.05, 12], pad: 32, delay: 0.1 });
    for (const el of host.querySelectorAll('.sw-note')) text(el, { mat: MAT.ivory, bevel: 0.07, rim: 0.05, shadow: 1, delay: 0.3 });
    sweepCache();
    run((dt) => draw(dt));
  };

  /** 턴 표시 띠: 큰 금 글씨가 띠 위에 내려앉는다 */
  api.banner = async (host, side) => {
    x.warm(KIND.band);
    x.warm(KIND.glow);
    await fonts([...host.querySelectorAll('small, b, em')], 400);
    const band = host.querySelector('.tb-band');
    if (!band) return;
    center = null;
    mount(host, { left: 0, top: 0, width: innerWidth, height: innerHeight }, phone() ? 1.3e6 : 3.2e6);
    x.begin(SCENE.flat, O.w, O.h, phone() ? 1 : 0);
    const b = band.getBoundingClientRect();
    const y = py(b.top + b.height / 2);
    const { tint, hot } = TEAM[side];
    add({ kind: KIND.band, group: GROUP.band, x: 0, y, hw: O.w / 2 + 2, hh: b.height / 2 + 60, a: [O.w / 2, b.height / 2, 1, 1.15], tint, hot2: hot });
    const w = textLines(host.querySelector('b'))[0];
    if (w) add({ kind: KIND.glow, group: GROUP.fix, x: 0, y, hw: (w.right - w.left) * 0.8, hh: b.height * 0.8, a: [4], tint: tint.map((v) => v * 0.45), hot2: tint.map((v) => v * 0.5), delay: 0.1 });
    text(host.querySelector('small'), { mat: MAT.ivory, bevel: 0.08, rim: 0.07, delay: 0.16 });
    text(host.querySelector('b'), { bevel: 0.085, rim: 0.034, soft: 2, slope: 1.1, blur: 7, shadow: 1, off: [2, -6], glow: [0.16, 0.08, 0.03, 14], pad: 40, delay: 0.06 });
    text(host.querySelector('em'), { mat: MAT.ivory, bevel: 0.08, rim: 0.06, shadow: 1, delay: 0.22 });
    sweepCache();
    run((dt) => draw(dt));
  };

  /** 마지막 장면의 큰 글씨: 승리 = 빛살을 두른 순금, 패배 = 핏빛 쇠 */
  api.finale = async (host, win) => {
    x.warm(KIND.glow);
    await fonts([...host.querySelectorAll('small, b, em')], 400);
    const w = host.isConnected && textLines(host.querySelector('b'))[0];
    if (!w) return;
    center = null;
    mount(host, { left: 0, top: 0, width: innerWidth, height: innerHeight }, 3.2e6);
    x.begin(SCENE.flat, O.w, O.h, 0);
    const at = { x: px((w.left + w.right) / 2), y: py(w.top + w.height / 2) };
    const wide = w.right - w.left;
    const [tint, hot2] = win ? [[1, 0.52, 0.13], [1, 0.86, 0.55]] : [[0.85, 0.03, 0.03], [1, 0.32, 0.16]];
    const dim = (k) => tint.map((v) => v * k);
    if (win) add({ kind: KIND.glow, group: GROUP.fix, ...at, hw: wide * 1.35, hh: wide * 1.35, a: [1], tint: dim(0.5), hot2, delay: 0.1 });
    add({ kind: KIND.glow, group: GROUP.fix, ...at, hw: wide * 1.2, hh: w.height * 1.25, a: [4], tint: dim(win ? 0.5 : 0.42), hot2: dim(0.4) });
    // 영문 양옆의 금선과 별
    const en = host.querySelector('small');
    const e = textLines(en)[0];
    if (e) {
      const len = wide * 0.55;
      for (const s of [-1, 1]) {
        const r = { left: s < 0 ? e.left - 22 - len : e.right + 22, top: e.top + e.height / 2 - 9, width: len, height: 18 };
        carve(`finline${s}:${Math.round(len)}`, r, (c) => {
          c.translate(s < 0 ? len : 0, 9);
          c.scale(s < 0 ? -1 : 1, 1);
          c.beginPath(), c.moveTo(10, -1.7), c.lineTo(len, -0.3), c.lineTo(len, 0.3), c.lineTo(10, 1.7), c.fill();
          STAR4(c, 7, 0, 9, 3);
        }, { bevel: 1.6, soft: 0.6, ...(win ? {} : { mat: MAT.metal, tint: [0.42, 0.05, 0.05], hot2: [0.12, 0.02, 0.02] }), delay: 0.12 });
      }
    }
    text(en, { mat: MAT.ivory, bevel: 0.08, rim: 0.06, delay: 0.1 });
    const big = { bevel: 0.082, rim: 0.034, soft: 2.4, slope: 1.12, blur: 9, shadow: 1, off: [3, -9], pad: 62 };
    text(host.querySelector('b'), win ? { ...big, glow: [0.5, 0.26, 0.07, 6] } : { ...big, mat: MAT.metal, tint: [0.46, 0.014, 0.018], hot2: [0.26, 0.004, 0.006], glow: [0.34, 0.008, 0.01, 6] });
    text(host.querySelector('em'), { mat: MAT.ivory, bevel: 0.07, rim: 0.06, shadow: 1, delay: 0.22 });
    sweepCache();
    run((dt) => draw(dt));
  };

  // ================================================================ 동전
  const HOOD = 'M50 0C61 7 73 20 77 36C80 48 79 56 85 62C100 69 110 82 115 106H-15C-10 82 0 69 15 62C21 56 20 48 23 36C27 20 39 7 50 0ZM50 23C39 28 32 38 32 50C32 62 39 69 50 73C61 69 68 62 68 50C68 38 61 28 50 23ZM50 79L43 106H57ZM22 74L7 106H15ZM78 74L93 106H85Z';
  /** 동전 면: 두건 그림자 + 월계수 + 글자 (512 x 512) */
  function coinFace(label) {
    const n = 512;
    return relief(`keep:coin:${label}`, n, n, 1, 13, 2, (c) => {
      c.save();
      c.translate(n / 2 - 81, 112);
      c.scale(1.62, 1.62);
      c.fill(new Path2D(HOOD), 'evenodd');
      c.beginPath(), c.ellipse(41.5, 49, 6.2, 2.9, 0.38, 0, 7), c.ellipse(58.5, 49, 6.2, 2.9, -0.38, 0, 7), c.fill();
      c.restore();
      c.textAlign = 'center';
      c.font = "800 104px 'Cinzel', serif";
      c.fillText(label, n / 2, 378);
      STAR4(c, n / 2, 91, 24, 7);
      for (const s of [-1, 1])
        for (let i = 0; i < 6; i++) {
          const a = Math.PI / 2 + s * (0.52 + i * 0.3);
          c.save();
          c.translate(n / 2 + Math.cos(a) * 166, n / 2 + Math.sin(a) * 166);
          c.rotate(a + (s > 0 ? 0 : Math.PI) + s * 0.35);
          c.beginPath(), c.moveTo(0, -27), c.quadraticCurveTo(13, -4, 0, 24), c.quadraticCurveTo(-13, -4, 0, -27), c.fill();
          c.restore();
        }
    });
  }
  /** plan = coin.js 의 계획. lag = 소리 출력 지연(ms). blueSide = 내 면(파랑) */
  api.coin = async (stage, plan, lag, blueSide) => {
    x.warm(KIND.coin);
    await document.fonts.load("800 96px 'Cinzel'", 'P12').catch(() => 0);
    const t0 = plan.start ?? performance.now();
    if (!stage.isConnected) return false;
    const r = stage.getBoundingClientRect();
    const w = 340;
    const h = 410;
    const box = { left: r.left + r.width / 2 - w / 2, top: r.bottom - h + 40, width: w, height: h };
    center = null;
    mount(stage, box, 1.1e6);
    x.begin(SCENE.coin, w, h, 0);
    const fa = coinFace('P1');
    const fb = coinFace('P2');
    const rad = 74;
    const cy = py(r.bottom - 82);
    const total = plan.ms / 1000;
    const ENAMEL = [[0.012, 0.085, 0.5], [0.5, 0.008, 0.018]];
    const pose = (i, t) => {
      const p = plan.pose(Math.min(Math.max(t, 0), total));
      x.coin_pose(i, p.rx, p.ry, p.rz, 0, cy - p.y, rad * p.scale);
    };
    const paint = (now) => {
      if (!canvas.offsetParent) return void api.stop(); // 동전 창이 닫혔다
      const t = (now - t0 - lag) / 1000;
      const spin = t < total ? 8 : 6;
      const shut = t > 0 && t < total ? 0.011 : 0; // 셔터가 열린 동안 돈 만큼 번진다
      for (let i = 0; i < spin; i++) pose(i, t - (shut * i) / spin);
      const f = new Float32Array(memory(), x.params(), 40);
      f.set(ENAMEL[blueSide === 0 ? 0 : 1], F.tint);
      f.set(ENAMEL[blueSide === 0 ? 1 : 0], F.hot2);
      f[F.alpha] = 1;
      x.coin_draw(now / 1000, spin, fa, fb, t > total ? 0.16 + 0.1 * Math.sin((t - total) * 2.4) : 0, 1 / K, canvas.width, canvas.height);
      return t < total + 0.2 ? 0 : 60;
    };
    paint(performance.now());
    run((_, t) => paint(t));
    return true;
  };

  gl.canvas.addEventListener('webglcontextlost', () => {
    document.documentElement.classList.remove('forge-on');
    homeOff?.();
    api.stop();
    api.dead = true;
  });
  return api;
}
