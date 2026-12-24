// 홈 배경: 차원문이 열린 3D 회랑. 그림은 C++ (cpp/gate.cpp) 가 그리고, 이 파일은 크기와 속도, 마우스, 문으로 달려가는 시간을 맡는다.
// WebGL2 가 없으면 null 을 돌려주고 화면은 구운 그림(home-gate.webp)을 그대로 쓴다.
import WASM_URL from './gate.wasm?url';
import { glImports } from './glbridge.js';

/** 문으로 들어가는 시간(ms) */
export const GO_MS = 2500;
const ease = (t) => t * t * (3 - 2 * t);
const clamp = (x) => Math.min(1, Math.max(0, x));

/**
 * host = 캔버스가 들어갈 자리, visible() = 홈이 보이는지, frameOf() = 장면이 놓일 자리 { cx: 가로 가운데(px), room: 가리지 않은 폭(px) }
 */
export function createGate(host, { visible, frameOf, calm = () => false }) {
  const cv = Object.assign(document.createElement('canvas'), { className: 'gate-cv' });
  const gl = cv.getContext('webgl2', { alpha: false, antialias: false, depth: false, stencil: false, powerPreference: 'high-performance' });
  if (!gl) return null;
  const st = { ready: false, dead: false, scale: 1, frames: 0, ms: 0, t: 40, quality: 2, go: 0, power: 0, flash: 0, charge: 0, mid: 0 };
  const mouse = { x: 0, y: 0 };
  const eye = { x: 0, y: 0 };
  let x = null;
  let last = 0;
  let slow = 0;
  let run = null; // 달려가는 중: { from, ms, done }
  let ready = () => {};
  const whenReady = new Promise((r) => (ready = r));

  async function start() {
    const float = !!gl.getExtension('EXT_color_buffer_float');
    let memory = null;
    const { env, settled } = glImports(gl, () => memory.buffer);
    const { instance } = await WebAssembly.instantiateStreaming(fetch(WASM_URL), { env, wasi_snapshot_preview1: new Proxy({}, { get: () => () => 0 }) });
    x = instance.exports;
    memory = x.memory;
    x._initialize?.();
    x.init(st.quality, float ? 1 : 0);
    await settled(); // 그래픽 드라이버가 셰이더를 준비하는 동안 화면을 멈추지 않는다
    x.ready();
    st.ready = true;
    draw(0);
    host.append(cv);
    host.classList.add('live');
    ready(true);
    requestAnimationFrame(frame);
  }

  function size() {
    const W0 = host.clientWidth;
    const H0 = host.clientHeight;
    if (!W0 || !H0) return !!cv.width && st.ready && !!run;
    const k = Math.min(Math.min(devicePixelRatio || 1, 1.5), Math.sqrt(2.3e6 / (W0 * H0))) * st.scale;
    const W = Math.round(W0 * k);
    const H = Math.round(H0 * k);
    size.box = `${W0}x${H0}`;
    // 상대를 만났거나 달려가는 동안에는 문이 화면 한가운데로 옮겨 온다
    const at = frameOf();
    const mid = Math.max(st.mid, ease(clamp(st.go / 0.6)));
    const cx = at.cx + (W0 / 2 - at.cx) * mid;
    const room = at.room + (W0 - at.room) * mid;
    const key = `${W}|${H}|${Math.round(cx)}|${Math.round(room)}`;
    if (key !== size.key) {
      size.key = key;
      if (cv.width !== W || cv.height !== H) Object.assign(cv, { width: W, height: H });
      x.resize(W, H, cx / W0, room * k);
    }
    return true;
  }
  function draw(dt) {
    if (!size()) return;
    st.t += dt;
    const k = 1 - Math.exp(-dt * 3.2);
    eye.x += (mouse.x - eye.x) * k;
    eye.y += (mouse.y - eye.y) * k;
    x.frame(st.t, st.go, st.power, eye.x, eye.y, st.flash);
    st.frames++;
  }
  function frame(now) {
    if (st.dead) return;
    requestAnimationFrame(frame);
    if (document.hidden || !(run || (visible() && !st.paused))) return void (last = 0);
    if (!run && calm() && last && size.box === `${host.clientWidth}x${host.clientHeight}`) return;
    const ms = last ? now - last : 16;
    if (last && ms < (run ? 11 : 15)) return; // 고주사율 화면에서도 60번쯤만 (달려갈 때는 조금 더)
    last = now;
    st.ms = st.ms ? st.ms * 0.95 + ms * 0.05 : ms;
    st.mid += ((run || st.charge ? 1 : 0) - st.mid) * (1 - Math.exp(-ms / 260));
    if (st.mid < 0.001) st.mid = 0;
    if (run) {
      const t = clamp((now - run.from) / run.ms);
      st.power = Math.max(st.power, ease(clamp(t / 0.3)));
      st.go = clamp((t - 0.10) / 0.90);
      st.flash = clamp((t - 0.86) / 0.14) ** 1.6;
      if (t >= 1) {
        const { done } = run;
        run = null;
        draw(Math.min(ms, 50) / 1000);
        return done(true);
      }
    } else {
      st.power += (st.charge - st.power) * (1 - Math.exp(-ms / 420));
      // 느린 그래픽이면 그림을 줄인다 (막 켰을 때의 버벅임은 세지 않는다)
      slow = ms > 26 && st.frames > 150 ? slow + 1 : Math.max(0, slow - 0.5);
      if (slow > 45) {
        slow = 0;
        if (st.scale > 0.55) st.scale *= 0.82;
        else if (st.quality > 0) x.set_quality(--st.quality);
      }
    }
    draw(Math.min(ms, 50) / 1000);
  }
  const drop = () => {
    if (st.dead) return;
    st.dead = true;
    host.classList.remove('live');
    cv.remove();
    ready(false);
    run?.done(false);
  };
  cv.addEventListener('webglcontextlost', drop);
  start().catch((e) => {
    console.warn('home gate:', e?.message || e);
    drop();
  });
  return {
    st,
    whenReady,
    look: (mx, my) => ((mouse.x = mx), (mouse.y = my)),
    /** 차원문으로 달려간다. 다 들어가 화면이 빛으로 덮이면 끝난다 */
    enter(ms = GO_MS) {
      if (st.dead || !st.ready) return Promise.resolve(false);
      return new Promise((done) => (run = { from: performance.now(), ms, done }));
    },
    /** 문에 기가 모인다 (0..1): 상대를 찾았을 때 */
    charge: (k) => (st.charge = k),
    /** 큰 창에 가려진 동안 그리기를 쉰다 */
    pause: (on) => (st.paused = on),
    /** 기다리지 않고 끝으로 */
    skip: () => run && (run.from = -1e9),
    /** 홈으로 돌아왔을 때 처음 자리로 */
    rest: () => ((run = null), Object.assign(st, { go: 0, power: 0, flash: 0, charge: 0, mid: 0 })),
    /** 정지 화면 확인용 */
    pose: (go, power = 0, flash = 0, t = st.t) => (Object.assign(st, { go, power, flash, t }), draw(0)),
  };
}
