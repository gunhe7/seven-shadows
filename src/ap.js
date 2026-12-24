// 행동력(AP) 보석 줄. 행동력을 쓰면 호박이 금 가다 터지고, 풀려난 기운이 쓴 곳(옮긴 말, 주머니, 원판 칸)으로 날아가 스민다.
// 차례가 바로 넘어가는 마지막 행동에서도 보이도록, 깨지는 동안은 쓴 사람의 줄을 붙잡아 둔다. 장면은 누르기를 막지 않는다.
import { asset } from './icons.js';

/** 장면의 마디 (ms). 소리(sound.js 의 AP_AT)와 같은 값 */
export const AP = { burst: 170, fly: 230, land: 640, end: 1080, next: 110, hold: 760 };
// kit-hex.webp: 6칸, 한 칸 104 x 116. 4 = 켜진 보석. 보석의 가운데와 반지름 (칸 너비에 대한 비율)
const CELL = [104, 116];
const LIT = 4;
const HEART = 0.376;
const STONE = 0.33;

const clamp = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x));
const mix = (a, b, t) => a + (b - a) * t;
const span = (t, a, b) => clamp((t - a) / (b - a));
const ease = (t) => t * t * (3 - 2 * t);
const rnd = (a, b) => a + Math.random() * (b - a);
const amber = (a) => `rgba(255,168,52,${clamp(a)})`;
const white = (a) => `rgba(255,244,214,${clamp(a)})`;

let pic = null;
const art = () => (pic ||= Object.assign(new Image(), { src: asset('kit-hex.webp') }));

/** 육각 보석을 조각낸다: 어긋난 심을 중심으로 안쪽 여섯, 바깥쪽 여섯. 좌표는 보석 반지름 1 기준 */
function shatter() {
  const core = [rnd(-0.14, 0.14), rnd(-0.14, 0.14)];
  const rim = Array.from({ length: 6 }, (_, k) => [Math.sin((k * Math.PI) / 3), -Math.cos((k * Math.PI) / 3)]);
  const mid = rim.map(([x, y]) => {
    const k = rnd(0.42, 0.62);
    return [mix(core[0], x, k), mix(core[1], y, k)];
  });
  const out = [];
  for (let k = 0; k < 6; k++) {
    const n = (k + 1) % 6;
    out.push([core, mid[k], mid[n]], k % 2 ? [mid[k], rim[k], rim[n], mid[n]] : [mid[k], rim[k], rim[n]], ...(k % 2 ? [] : [[mid[k], rim[n], mid[n]]]));
  }
  return out.map((pts) => {
    const c = pts.reduce((m, p) => [m[0] + p[0] / pts.length, m[1] + p[1] / pts.length], [0, 0]);
    const far = Math.hypot(...c) || 0.1;
    const v = rnd(2.4, 5.4) * (0.55 + 0.6 * far);
    return { pts, c, vx: (c[0] / far) * v + rnd(-0.7, 0.7), vy: (c[1] / far) * v - rnd(1.6, 3.6), spin: rnd(-5, 5), flip: rnd(5, 13) * (Math.random() < 0.5 ? -1 : 1), turn: rnd(0, 3), z: rnd(0.1, 0.9) };
  });
}

export function createAp(host, { sound, calm }) {
  art();
  let row = null; // 지금 보이는 줄 { key, n, max, tail }
  let was = null; // 바로 앞의 줄
  let late = null; // 깨지는 장면이 끝나면 보여 줄 줄
  let hold = 0;
  let cv = null;
  let gems = []; // 깨지는 중인 보석
  let raf = 0;

  /** 줄을 그린다. 같은 차례 안에서는 만들어 둔 보석의 불만 바꾼다 */
  function put(next, fill = false) {
    const same = row && next && row.key === next.key;
    row = next;
    if (!next) return void (host.innerHTML = '');
    if (!same || !host.querySelector('.ap-gem')) {
      host.innerHTML = `<span class="ap-label">AP</span>${'<span class="ap-gem"></span>'.repeat(next.max)}<span class="ap-tail"></span>`;
      if (fill && !calm()) [...host.querySelectorAll('.ap-gem')].forEach((g, k) => k < next.n && (g.classList.add('fill'), g.style.setProperty('--k', k), g.addEventListener('animationend', (e) => e.animationName === 'apFill' && g.classList.remove('fill'))));
    }
    host.querySelectorAll('.ap-gem').forEach((g, k) => g.classList.toggle('on', k < next.n));
    const tail = host.lastElementChild;
    if (tail.innerHTML !== next.tail) tail.innerHTML = next.tail;
    host.title = `행동력 ${next.n}/${next.max}`;
  }
  function release() {
    clearTimeout(hold);
    hold = 0;
    if (late) put(late, true);
    late = null;
  }
  /** 행동력 줄을 보여 준다. key 는 누구의 몇 번째 차례인지. null 이면 비운다 */
  function show(next) {
    if (hold && next) return void (late = next);
    if (hold) clearTimeout(hold), (hold = 0), (late = null);
    if (next) was = row || was;
    if (!next || !row || row.key !== next.key) return put(next, true);
    put(next);
  }

  function open(box) {
    cv = document.createElement('canvas');
    cv.className = 'ap-fx';
    const k = Math.min(2, devicePixelRatio || 1);
    Object.assign(cv, { width: Math.ceil(box.w * k), height: Math.ceil(box.h * k) });
    cv.style.cssText = `left:${box.x}px;top:${box.y}px;width:${box.w}px;height:${box.h}px`;
    Object.assign(cv, { box, k });
    document.body.appendChild(cv);
  }
  function close() {
    cancelAnimationFrame(raf);
    raf = 0;
    cv?.remove();
    cv = null;
    gems = [];
  }
  function halo(g, x, y, r, c, a) {
    if (a <= 0.004 || r <= 0) return;
    const q = g.createRadialGradient(x, y, 0, x, y, r);
    q.addColorStop(0, c(a));
    q.addColorStop(0.35, c(a * 0.4));
    q.addColorStop(1, c(0));
    g.fillStyle = q;
    g.fillRect(x - r, y - r, r * 2, r * 2);
  }
  function hex(g, r) {
    g.beginPath();
    for (let k = 0; k < 6; k++) g.lineTo(Math.sin((k * Math.PI) / 3) * r, -Math.cos((k * Math.PI) / 3) * r);
    g.closePath();
  }
  /** 보석 그림 한 칸을 보석의 가운데가 원점이 되게 그린다 */
  const sprite = (g, w) => g.drawImage(pic, LIT * CELL[0], 0, CELL[0], CELL[1], -w / 2, -w * HEART, w, (w * CELL[1]) / CELL[0]);

  /** 보석 하나. t = 금이 가기 시작한 뒤의 시간 (ms) */
  function gem(g, j, t, dt) {
    const { x, y, w, r } = j;
    const B = AP.burst;
    g.save();
    g.translate(x, y);
    if (t < B) {
      // 1) 달아오르며 금이 간다
      const k = Math.max(0, t) / B;
      const s = 1 + 0.10 * ease(k);
      g.translate(rnd(-1, 1) * k * 1.3, rnd(-1, 1) * k * 1.3);
      g.scale(s, s);
      sprite(g, w);
      g.globalCompositeOperation = 'lighter';
      g.globalAlpha = 0.75 * k;
      g.save();
      hex(g, r * 1.02);
      g.clip();
      sprite(g, w);
      g.restore();
      g.globalAlpha = 1;
      g.lineCap = 'round';
      for (const { pts } of j.parts) {
        g.beginPath();
        pts.forEach(([a, b], i) => g[i ? 'lineTo' : 'moveTo'](a * r, b * r));
        g.closePath();
        g.strokeStyle = white(0.9 * k);
        g.lineWidth = 0.4 + 0.9 * k;
        g.stroke();
      }
      halo(g, 0, 0, r * (1.5 + k), amber, 0.75 * k * k);
      return g.restore();
    }
    const s = (t - B) / 1000;
    // 2) 금테가 식어 쇠빛이 된다 (아래에는 이미 빈 홈이 그려져 있다)
    const warm = 1 - ease(span(t, B, B + 380));
    if (warm > 0.01) {
      g.save();
      g.beginPath();
      g.rect(-w, -w, w * 2, w * 2);
      for (let k = 5; k >= 0; k--) g[k === 5 ? 'moveTo' : 'lineTo'](Math.sin((k * Math.PI) / 3) * r * 1.02, -Math.cos((k * Math.PI) / 3) * r * 1.02);
      g.closePath();
      g.clip('evenodd');
      g.globalAlpha = warm;
      sprite(g, w);
      g.restore();
    }
    // 3) 조각이 앞으로 튀어나와 구르며 떨어진다
    for (const p of j.parts) {
      const life = 1 - span(s, 0.34, 0.62);
      if (life <= 0) continue;
      const big = 1 + p.z * 1.5 * s;
      const face = Math.cos(p.flip * s);
      g.save();
      g.translate((p.c[0] + p.vx * s * 0.62) * r, (p.c[1] + p.vy * s * 0.62 + 10.5 * s * s) * r);
      g.rotate(p.spin * s);
      g.rotate(p.turn);
      g.scale(Math.max(0.12, Math.abs(face)) * big, big);
      g.rotate(-p.turn);
      g.translate(-p.c[0] * r, -p.c[1] * r);
      g.beginPath();
      p.pts.forEach(([a, b], i) => g[i ? 'lineTo' : 'moveTo'](a * r, b * r));
      g.closePath();
      g.save();
      g.clip();
      g.globalAlpha = life;
      sprite(g, w);
      g.globalCompositeOperation = 'lighter';
      g.fillStyle = white(0.75 * Math.abs(face) ** 14 + 0.5 * Math.exp(-s * 9)); // 돌아가며 번득이는 면
      g.fill();
      g.restore();
      g.globalCompositeOperation = 'lighter';
      g.strokeStyle = amber(0.85 * life);
      g.lineWidth = 0.9;
      g.stroke();
      g.restore();
    }
    // 4) 번쩍임, 육각 물결, 튀는 불티
    g.globalCompositeOperation = 'lighter';
    const flash = Math.exp(-s * 13);
    halo(g, 0, 0, r * 3.1, amber, 0.95 * flash);
    halo(g, 0, 0, r * 1.5, white, 1.0 * flash);
    const ring = span(s, 0, 0.34);
    if (ring < 1)
      for (const [m, a] of [[3.4, 0.22], [1.1, 0.95]]) {
        hex(g, r * mix(0.8, 2.5, 1 - (1 - ring) ** 3));
        g.strokeStyle = amber(a * (1 - ring) ** 1.5);
        g.lineWidth = m * (1.6 - ring);
        g.stroke();
      }
    for (const b of j.dust) {
      const life = 1 - span(s, b.ttl * 0.4, b.ttl);
      if (life <= 0) continue;
      const bx = b.vx * s * r;
      const by = (b.vy * s + 7 * s * s) * r;
      halo(g, bx, by, b.size * 3.2, amber, 0.8 * life);
      halo(g, bx, by, b.size * 1.2, white, life);
    }
    halo(g, 0, 0, r * 1.05, amber, 0.32 * (1 - span(s, 0.1, 0.8))); // 빈 홈에 남은 온기
    g.restore();
    if (j.to) comet(g, j, t, dt);
  }
  /** 풀려난 기운이 휘어 날아가 쓴 곳에 스민다 */
  function comet(g, j, t) {
    const { x, y, r } = j;
    const at = (k) => {
      const q = 1 - k;
      return [q * q * x + 2 * q * k * j.bend[0] + k * k * j.to.x, q * q * y + 2 * q * k * j.bend[1] + k * k * j.to.y];
    };
    const go = ease(span(t, AP.fly, AP.land));
    const fade = 1 - span(t, AP.land, AP.land + 160);
    g.save();
    g.globalCompositeOperation = 'lighter';
    if (go > 0 && fade > 0) {
      const len = 0.30 * Math.sin(Math.PI * clamp(go * 0.9 + 0.1));
      const N = 18;
      let p = at(go);
      g.lineCap = 'round';
      for (let i = 1; i <= N; i++) {
        const q = at(Math.max(0, go - (len * i) / N));
        const k = 1 - i / N;
        for (const [m, a, c] of [[5.4, 0.16, amber], [2.1, 0.75, amber], [0.8, 0.9, white]]) {
          g.strokeStyle = c(a * k * k * fade);
          g.lineWidth = m * (0.35 + 0.65 * k);
          g.beginPath();
          g.moveTo(...p);
          g.lineTo(...q);
          g.stroke();
        }
        p = q;
      }
      const [hx, hy] = at(go);
      halo(g, hx, hy, r * 0.95, amber, 0.85 * fade);
      halo(g, hx, hy, r * 0.34, white, fade);
      if (t < AP.land && Math.random() < 0.7) j.wake.push({ x: hx, y: hy, vx: rnd(-16, 16), vy: rnd(-14, 22), at: t, ttl: rnd(180, 420), size: rnd(0.7, 1.7) });
    }
    for (const b of j.wake) {
      const s = (t - b.at) / 1000;
      const life = 1 - (t - b.at) / b.ttl;
      if (life > 0) halo(g, b.x + b.vx * s, b.y + b.vy * s, b.size * 3, amber, 0.85 * life);
    }
    const hit = span(t, AP.land, AP.end);
    if (hit > 0 && hit < 1) {
      const R = j.to.r;
      g.translate(j.to.x, j.to.y);
      halo(g, 0, 0, R * 1.5, amber, 0.6 * (1 - hit) ** 3);
      for (const [d, m] of [[0, 1], [0.16, 0.6]]) {
        const k = span(hit, d, 1);
        if (k <= 0) continue;
        for (const [w, a] of [[4.2, 0.2], [1.3, 0.85]]) {
          g.strokeStyle = amber(a * m * (1 - k) ** 1.6);
          g.lineWidth = w;
          g.beginPath();
          g.ellipse(0, 0, R * mix(0.35, 1.15, 1 - (1 - k) ** 3), R * mix(0.35, 1.15, 1 - (1 - k) ** 3) * j.to.flat, 0, 0, 7);
          g.stroke();
        }
      }
    }
    g.restore();
  }

  function step(at) {
    raf = requestAnimationFrame(step);
    if (!cv) return;
    const g = cv.getContext('2d');
    g.setTransform(cv.k, 0, 0, cv.k, -cv.box.x * cv.k, -cv.box.y * cv.k);
    g.clearRect(cv.box.x, cv.box.y, cv.box.w, cv.box.h);
    for (const j of gems) gem(g, j, at - (j.t0 ??= at + j.wait), 0);
    if (gems.every((j) => j.t0 && at - j.t0 > (j.to ? AP.end : 820))) close();
  }

  /**
   * 행동력 n 개를 썼다. over = 이 행동으로 차례가 넘어갔는지, target() = 쓴 곳 { x, y, r, flat } (화면 px) 또는 null.
   * 새 상태를 그린(show) 바로 뒤에 부른다.
   */
  function spend(n, over, target) {
    const shown = over ? was : row;
    if (!shown || !n) return;
    sound('ap');
    if (calm() || document.hidden || !host.offsetWidth || !art().complete) return;
    if (cv) close();
    if (over) {
      if (hold) clearTimeout(hold);
      late = hold ? late : row;
      put({ ...shown, n: Math.max(0, shown.n - n) });
      hold = setTimeout(release, AP.hold);
    }
    const nodes = [...host.querySelectorAll('.ap-gem')].slice(row.n, row.n + n).reverse();
    const to = target?.() || null;
    gems = nodes.map((node, i) => {
      const b = node.getBoundingClientRect();
      const [x, y] = [b.left + b.width / 2, b.top + b.width * HEART];
      const bend = to && [mix(x, to.x, 0.35) + (i ? 46 : -30), Math.min(y, to.y) - 50 - 0.12 * Math.abs(to.x - x) - i * 34];
      return {
        x, y, w: b.width, r: b.width * STONE, to, bend, wait: i * AP.next, wake: [], parts: shatter(),
        dust: Array.from({ length: 16 }, () => {
          const a = rnd(0, 7);
          const v = rnd(1.5, 6.5);
          return { vx: Math.cos(a) * v, vy: Math.sin(a) * v - 2, size: rnd(0.6, 1.6), ttl: rnd(0.3, 0.75) };
        }),
      };
    });
    if (!gems.length) return;
    const xs = gems.flatMap((j) => [j.x, ...(to ? [to.x, j.bend[0]] : [])]);
    const ys = gems.flatMap((j) => [j.y, ...(to ? [to.y, j.bend[1]] : [])]);
    const pad = 96;
    const x0 = Math.max(0, Math.floor(Math.min(...xs) - pad));
    const y0 = Math.max(0, Math.floor(Math.min(...ys) - pad));
    open({ x: x0, y: y0, w: Math.min(innerWidth, Math.ceil(Math.max(...xs) + pad)) - x0, h: Math.min(innerHeight, Math.ceil(Math.max(...ys) + pad)) - y0 });
    raf = requestAnimationFrame(step);
  }

  return { show, spend, finish: () => (close(), hold && release()), busy: () => !!cv };
}
