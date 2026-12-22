// 3D 판: C++ 엔진(cpp/ -> board3d.wasm)을 불러 WebGL2 로 그린다.
// 이 파일은 (1) C++ 가 부르는 WebGL 함수 연결 (2) 캔버스 크기 / 그리기 주기 (3) 화면 좌표 계산만 맡는다.
// WebGL2 나 WebAssembly 가 없으면 null 을 돌려주고, 게임은 기존 2D 판을 그대로 쓴다.
import WASM_URL from './board3d.wasm?url';

const CELLS_W = 9.5; // 판 크기 (칸 폭 단위)
const CELLS_H = 8.0829;
const N = 9;
// 캔버스는 판 상자보다 크다: 빛 번짐과 솟아오른 말이 잘리지 않도록 (상자 크기에 대한 비율)
const PAD = { l: 0.09, r: 0.09, t: 0.16, b: 0.1 };

export const FLAG = { alive: 1, real: 2, exposed: 4, smoked: 8, tracked: 16, selected: 32, pickable: 64, targetable: 128 };
export const MARK = { target: 0, scan: 1, preview: 2, ghost: 3, next: 4, reveal: 5 };

/** C++ 가 부르는 WebGL 함수들. 객체는 번호로 바꿔 넘긴다 */
function glImports(gl, memory) {
  const objs = [null];
  const put = (o) => objs.push(o) - 1;
  const del = (i) => {
    const o = objs[i];
    objs[i] = null;
    return o;
  };
  const dec = new TextDecoder();
  const str = (p, n) => dec.decode(new Uint8Array(memory(), p, n));
  const aniso = gl.getExtension('EXT_texture_filter_anisotropic');
  const env = {
    createShader: (type) => put(gl.createShader(type)),
    shaderSource(sh, a, an, b, bn) {
      gl.shaderSource(objs[sh], str(a, an) + str(b, bn));
      gl.compileShader(objs[sh]);
    },
    createProgram(vs, fs) {
      const p = gl.createProgram();
      gl.attachShader(p, objs[vs]);
      gl.attachShader(p, objs[fs]);
      gl.linkProgram(p);
      if (!gl.getProgramParameter(p, gl.LINK_STATUS))
        throw new Error(`셰이더 오류: ${gl.getShaderInfoLog(objs[vs]) || ''} ${gl.getShaderInfoLog(objs[fs]) || ''} ${gl.getProgramInfoLog(p) || ''}`);
      return put(p);
    },
    useProgram: (p) => gl.useProgram(objs[p]),
    uniformLocation(p, s, n) {
      const u = gl.getUniformLocation(objs[p], str(s, n));
      return u ? put(u) : 0;
    },
    uniform1i: (u, v) => gl.uniform1i(objs[u], v),
    uniform1f: (u, v) => gl.uniform1f(objs[u], v),
    uniform2f: (u, a, b) => gl.uniform2f(objs[u], a, b),
    uniform3f: (u, a, b, c) => gl.uniform3f(objs[u], a, b, c),
    uniform4f: (u, a, b, c, d) => gl.uniform4f(objs[u], a, b, c, d),
    uniformMatrix: (u, p) => gl.uniformMatrix4fv(objs[u], false, new Float32Array(memory(), p, 16)),
    createBuffer: () => put(gl.createBuffer()),
    bindBuffer: (t, b) => gl.bindBuffer(t, objs[b]),
    bufferData: (t, p, n, usage) => (p ? gl.bufferData(t, new Uint8Array(memory(), p, n), usage) : gl.bufferData(t, n, usage)),
    bufferSubData: (t, off, p, n) => gl.bufferSubData(t, off, new Uint8Array(memory(), p, n)),
    createVertexArray: () => put(gl.createVertexArray()),
    bindVertexArray: (v) => gl.bindVertexArray(objs[v]),
    vertexAttrib(loc, size, stride, off, div) {
      gl.enableVertexAttribArray(loc);
      gl.vertexAttribPointer(loc, size, gl.FLOAT, false, stride, off);
      if (div) gl.vertexAttribDivisor(loc, div);
    },
    drawElementsInstanced: (m, n, t, off, k) => gl.drawElementsInstanced(m, n, t, off, k),
    drawArraysInstanced: (m, first, n, k) => gl.drawArraysInstanced(m, first, n, k),
    createTexture: () => put(gl.createTexture()),
    deleteTexture: (t) => gl.deleteTexture(del(t)),
    activeTexture: (i) => gl.activeTexture(gl.TEXTURE0 + i),
    bindTexture: (t, id) => gl.bindTexture(t, objs[id]),
    texImage: (lv, ifmt, w, h, fmt, type) => gl.texImage2D(gl.TEXTURE_2D, lv, ifmt, w, h, 0, fmt, type, null),
    texParam: (k, v) => gl.texParameteri(gl.TEXTURE_2D, k, v),
    texAniso: (v) => aniso && gl.texParameterf(gl.TEXTURE_2D, aniso.TEXTURE_MAX_ANISOTROPY_EXT, Math.min(v, gl.getParameter(aniso.MAX_TEXTURE_MAX_ANISOTROPY_EXT))),
    generateMipmap: () => gl.generateMipmap(gl.TEXTURE_2D),
    createFramebuffer: () => put(gl.createFramebuffer()),
    deleteFramebuffer: (f) => gl.deleteFramebuffer(del(f)),
    bindFramebuffer: (t, f) => gl.bindFramebuffer(t, objs[f]),
    framebufferTexture: (att, t) => gl.framebufferTexture2D(gl.FRAMEBUFFER, att, gl.TEXTURE_2D, objs[t], 0),
    createRenderbuffer: () => put(gl.createRenderbuffer()),
    deleteRenderbuffer: (r) => gl.deleteRenderbuffer(del(r)),
    renderbufferStorage(r, samples, fmt, w, h) {
      gl.bindRenderbuffer(gl.RENDERBUFFER, objs[r]);
      const most = gl.getInternalformatParameter(gl.RENDERBUFFER, fmt, gl.SAMPLES);
      gl.renderbufferStorageMultisample(gl.RENDERBUFFER, Math.min(samples, most && most.length ? most[0] : 0), fmt, w, h);
    },
    framebufferRenderbuffer: (att, r) => gl.framebufferRenderbuffer(gl.FRAMEBUFFER, att, gl.RENDERBUFFER, objs[r]),
    drawBuffers: (n) => gl.drawBuffers(n ? Array.from({ length: n }, (_, i) => gl.COLOR_ATTACHMENT0 + i) : [gl.NONE]),
    blitFramebuffer(src, dst, w, h) {
      gl.bindFramebuffer(gl.READ_FRAMEBUFFER, objs[src]);
      gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, objs[dst]);
      gl.blitFramebuffer(0, 0, w, h, 0, 0, w, h, gl.COLOR_BUFFER_BIT, gl.NEAREST);
    },
    viewport: (w, h) => gl.viewport(0, 0, w, h),
    enable: (c) => gl.enable(c),
    disable: (c) => gl.disable(c),
    depthMask: (v) => gl.depthMask(!!v),
    colorMask: (v) => gl.colorMask(!!v, !!v, !!v, !!v),
    blendFunc: (s, d) => gl.blendFunc(s, d),
    cullFace: (m) => gl.cullFace(m),
    polygonOffset: (a, b) => gl.polygonOffset(a, b),
    clear(r, g, b, a, mask) {
      gl.clearColor(r, g, b, a);
      gl.clear(mask);
    },
  };
  return { env, put };
}

/**
 * board 안에 3D 캔버스를 만든다.
 * opts: { phone, envUrl, visible(): boolean, onMove(units): void, onLost(): void }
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
  const { env, put } = glImports(gl, memory);
  const bytes = await (await fetch(WASM_URL)).arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, { env });
  x = instance.exports;
  x._initialize?.();
  let quality = opts.phone ? 1 : 2;
  x.init(quality, hdr ? 1 : 0);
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

  board.prepend(canvas);
  const size = { bw: 0, bh: 0, l: 0, t: 0, cw: 0, ch: 0 }; // CSS px: 상자, 캔버스 여백, 캔버스 크기
  let H = null; // 판 좌표(칸) -> 상자 px
  let Hinv = null;
  let zoom = 1;
  let detail = 1; // 느린 기기에서 해상도를 낮추는 배율

  function layout() {
    const bw = board.clientWidth;
    const bh = board.clientHeight;
    if (!bw || !bh) return;
    Object.assign(size, { bw, bh, l: bw * PAD.l, t: bh * PAD.t, cw: bw * (1 + PAD.l + PAD.r), ch: bh * (1 + PAD.t + PAD.b) });
    canvas.style.cssText = `left:${-size.l}px;top:${-size.t}px;width:${size.cw}px;height:${size.ch}px`;
    // PC 는 1.5배 이상으로 그려 줄여 보여 준다 (가는 금선이 자글거리지 않게)
    let k = Math.min(Math.max(window.devicePixelRatio || 1, opts.phone ? 1 : 1.5), 2) * Math.min(Math.max(zoom, 1), 2) * detail;
    const cap = opts.phone ? 1.5e6 : 3.4e6;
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
    watch(gap);
    if (!busy && !dirty && t - drawn < 31) return;
    const dt = Math.min((t - drawn) / 1000, 0.05);
    drawn = t;
    clock += dt;
    dirty = false;
    busy = !!x.frame(clock, dt);
    screens.set(new Float32Array(memory(), x.unit_screen(), screens.length));
    opts.onMove(unitAt);
  }
  /** 계속 느리면 해상도 -> 반사 / 그림자 순서로 낮춘다 */
  function watch(gap) {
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

  const api = {
    canvas,
    layout,
    aspect: () => x.aspect(),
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
    /** 상자 비율(0..1) 위치의 바닥 칸과, 그 자리를 덮는 말의 번호 */
    pick(u, v) {
      if (!Hinv) return { cell: null, unit: -1, off: 9 };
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
        if (q.show < 0.5 || q.y < front) continue;
        // 발에서 머리까지 이은 굵은 선 안쪽이면 그 말을 누른 것
        const dx = q.hx - q.x;
        const dy = q.hy - q.y;
        const k = Math.max(0.12, Math.min(0.86, ((px - q.x) * dx + (py - q.y) * dy) / (dx * dx + dy * dy)));
        if (Math.hypot(px - q.x - dx * k, py - q.y - dy * k) < q.cell * (0.36 - 0.12 * k)) [unit, front] = [i, q.y];
      }
      return { cell, unit, off };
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
    },
  };
  layout();
  raf = requestAnimationFrame(tick);
  return api;
}

// 판 평면 층의 크기 (칸 단위) - CSS 와 맞춘다
export const PLANE = { w: CELLS_W, h: CELLS_H };
