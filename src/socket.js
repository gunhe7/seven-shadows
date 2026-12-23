// 원판에 구슬을 끼우는 장면. 구슬이 날아와 칸 위에 뜨면 테에서 자물쇠가 펼쳐지고, 꽂히는 순간 여섯 발톱이 물어 비틀어 잠근다.
// 자물쇠는 3D 로 구운 동작 16장(tools/scene/kit.glsl PART 4)이다. 장면은 누르기를 막지 않는다.
import { asset, ORB_URL } from './icons.js';
import { ORB_ART, ORB_ORDER, ORB_COLS, ORB_ROWS } from './orbart.js';

const N = 16;
const CELL = 240;
const SPAN = 1.6; // 그림 반폭 / 구멍 반지름
/** 장면의 마디 (ms). 소리(sound.js 의 LOCK_AT)와 같은 값 */
export const SEAT = { open: 90, hover: 330, drop: 430, land: 500, bite: 575, lock: 700, hub: 900, end: 1240 };
/** 시각 -> 몇 번째 장 */
const POSE = [[SEAT.open, 0], [250, 4], [SEAT.hover, 5], [SEAT.land - 20, 5.4], [SEAT.bite, 10], [SEAT.bite + 40, 11], [820, 11], [1000, 13], [1180, 15]];

const clamp = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x));
const mix = (a, b, t) => a + (b - a) * t;
const span = (t, a, b) => clamp((t - a) / (b - a));
const ease = (t) => t * t * (3 - 2 * t);
const out = (t) => 1 - (1 - t) ** 3;
const rgb = (c, a) => `rgba(${c.map((v) => Math.round(255 * clamp(v) ** (1 / 2.2))).join(',')},${clamp(a)})`;
const pose = (t) => {
  for (let i = 1; i < POSE.length; i++) if (t < POSE[i][0]) return mix(POSE[i - 1][1], POSE[i][1], span(t, POSE[i - 1][0], POSE[i][0]));
  return N - 1;
};
const GOLD = [1, 0.62, 0.2];
const WHITE = [1, 0.95, 0.85];

let art = null;
const loadArt = () =>
  (art ||= Promise.all(
    [asset('kit-lock.webp'), ORB_URL].map(async (src) => {
      const i = Object.assign(new Image(), { src });
      await i.decode();
      return i;
    }),
  ).catch(() => (art = null)));

export function createSeat({ sound, forge, calm }) {
  let pics = null;
  let job = null;
  loadArt().then((p) => (pics = p));

  function halo(g, x, y, r, c, a, inner = 0) {
    if (a <= 0.004 || r <= 0) return;
    const q = g.createRadialGradient(x, y, r * inner, x, y, r);
    q.addColorStop(0, rgb(c, a));
    q.addColorStop(0.4, rgb(c, a * 0.36));
    q.addColorStop(1, rgb(c, 0));
    g.fillStyle = q;
    g.fillRect(x - r, y - r, r * 2, r * 2);
  }
  function ring(g, x, y, r, w, c, a, flat = 1) {
    if (a <= 0.01 || r <= 0) return;
    for (const [k, b] of [[3.2, 0.22], [1, 1]]) {
      g.strokeStyle = rgb(c, a * b);
      g.lineWidth = w * k;
      g.beginPath();
      g.ellipse(x, y, r, r * flat, 0, 0, 7);
      g.stroke();
    }
  }
  function lock(g, f, x, y, r, turn, a) {
    if (a <= 0.01) return;
    const i = Math.floor(f);
    const one = (n, k) => {
      if (k <= 0.02 || n >= N) return;
      g.globalAlpha = a * k;
      g.drawImage(pics[0], n * CELL, 0, CELL, CELL, -r * SPAN, -r * SPAN, r * SPAN * 2, r * SPAN * 2);
    };
    g.save();
    g.translate(x, y);
    g.rotate(turn);
    one(i, 1);
    one(i + 1, f - i);
    g.restore();
    g.globalAlpha = 1;
  }

  /**
   * type = 구슬, from = { x, y, r } 떠나는 곳 (화면 px), slot() = 도착할 칸, wheel() = 원판, land = 꽂힌 순간.
   * w3 = 3D 원판(wheel3d.js). 있으면 발톱과 원판의 빛은 엔진이 그리고, 여기서는 날아가는 구슬과 불티만 그린다.
   * 보여 줄 수 없으면 false
   */
  function play({ type, from, slot, wheel, land, swap = false, w3 = null }) {
    finish();
    sound(swap ? 'replace' : 'place');
    if (!pics || calm() || document.hidden || !from || !slot()?.offsetWidth) return false;
    const { tint, hot } = ORB_ART[type];
    const glow = tint.map((v, i) => clamp(v * 0.72 + hot[i] * 0.28));
    const f3 = forge();
    const brush = f3 && !f3.dead ? f3.orbBrush?.(type) : null;
    const k = Math.min(1.5, window.devicePixelRatio || 1);
    const c = Object.assign(document.createElement('canvas'), { className: 'pouch-fx', width: Math.round(innerWidth * k), height: Math.round(innerHeight * k) });
    c.style.cssText = 'left:0;top:0;width:100vw;height:100vh';
    document.body.append(c);
    const g = c.getContext('2d');
    g.imageSmoothingQuality = 'high';
    let bits = [];
    let last = 0;
    let landed = false;
    let step = 0;
    const t0 = performance.now();
    const spot = (el) => {
      const r = el.getBoundingClientRect();
      return { x: r.left + r.width / 2, y: r.top + r.height / 2, r: r.width / 2 };
    };
    const spray = (n, x, y, col, v, rad = 0, aim = null, wide = 6.283) => {
      for (let i = 0; i < n; i++) {
        const a = aim === null ? Math.random() * 6.283 : aim + (Math.random() - 0.5) * wide;
        const s = v * (0.3 + Math.random());
        bits.push({ x: x + Math.cos(a) * rad, y: y + Math.sin(a) * rad, vx: Math.cos(a) * s, vy: Math.sin(a) * s, life: 0, ttl: 260 + Math.random() * 480, w: 0.8 + Math.random() * 1.5, c: Math.random() < 0.5 ? GOLD : col });
      }
    };
    const arrive = () => {
      if (landed) return;
      landed = true;
      land?.();
    };
    const hole = w3 ? w3.hole(+slot().dataset.slot) : 0;
    const flat = w3 ? w3.places().squash : 1; // 원판이 누운 만큼 고리도 눕힌다
    const spot3 = () => {
      const r = w3.canvas.getBoundingClientRect();
      const p = w3.places().holes[hole];
      return { x: r.left + p.x, y: r.top + p.y, r: p.r };
    };
    const me = { raf: 0, timer: 0, stop };
    function stop() {
      if (job !== me) return;
      job = null;
      cancelAnimationFrame(me.raf);
      clearTimeout(me.timer);
      c.remove();
      if (w3) w3.seat(hole, -1);
      else wheel()?.style.removeProperty('translate');
      arrive();
    }
    const orb = (x, y, r, t, yaw, tilt, lit) => {
      const live = brush?.(yaw, tilt, t / 1000 + 2, lit);
      if (live) return void g.drawImage(live, x - r, y - r, r * 2, r * 2);
      const i = ORB_ORDER.indexOf(type);
      const [w, h] = [pics[1].width / ORB_COLS, pics[1].height / ORB_ROWS];
      g.drawImage(pics[1], (i % ORB_COLS) * w, Math.floor(i / ORB_COLS) * h, w, h, x - r, y - r, r * 2, r * 2);
    };

    function draw(t) {
      const el = slot();
      const wh = wheel();
      if (!el?.isConnected || !wh) return stop();
      const dt = t - last;
      last = t;
      const at = w3 ? spot3() : spot(el);
      w3?.seat(hole, t, glow);
      const hub = spot(wh);
      const R = at.r;
      const aim = Math.atan2(hub.y - at.y, hub.x - at.x);
      const bob = Math.sin(t * 0.02) * R * 0.02;
      // 1) 칸 속이 달아오르고 자물쇠가 펼쳐진다
      const show = span(t, SEAT.open, SEAT.open + 70) * (1 - span(t, 1080, 1180));
      const wait = ease(span(t, SEAT.open, SEAT.hover)) * (1 - span(t, SEAT.land, SEAT.land + 60));
      const hit = span(t, SEAT.land - 8, SEAT.land) * Math.exp(-Math.max(0, t - SEAT.land) / 105);
      const click = span(t, SEAT.lock - 8, SEAT.lock) * Math.exp(-Math.max(0, t - SEAT.lock) / 120);
      const turn = -0.42 * ease(span(t, SEAT.open, SEAT.hover)) + 0.52 * out(span(t, SEAT.bite + 45, SEAT.lock)) - 0.1 * ease(span(t, SEAT.lock, SEAT.lock + 120));
      g.globalCompositeOperation = 'lighter';
      halo(g, at.x, at.y, R * 1.35, glow, (w3 ? 0.55 : 0.85) * wait);
      g.globalCompositeOperation = 'source-over';
      const fly = ease(span(t, 0, SEAT.hover));
      const fall = span(t, SEAT.drop, SEAT.land) ** 2;
      const lift = fly * (1 - fall); // 칸 위에 떠 있는 높이
      if (t < SEAT.land) {
        // 2) 날아온다: 살짝 휘어 돌며 다가와 칸 위에서 멈칫, 그대로 내리꽂힌다
        const arc = Math.sin(Math.PI * fly);
        const side = from.x < at.x ? 1 : -1;
        const x = mix(from.x, at.x, fly) + side * arc * R * 0.35;
        const y = mix(from.y, at.y, fly) - arc * R * 0.9 - lift * R * 0.2 + bob * lift;
        const r = mix(from.r, R, fly) * (1 + 0.34 * lift);
        // 발톱보다 위에 떠 있으므로 자물쇠를 먼저 그린다
        if (!w3) lock(g, pose(t), at.x, at.y, R, turn, show);
        if (fly > 0.35) {
          const s = g.createRadialGradient(at.x, at.y, 0, at.x, at.y, R * (1.1 + 0.5 * lift));
          s.addColorStop(0, `rgba(4,1,12,${0.62 * span(fly, 0.35, 1)})`);
          s.addColorStop(0.7, `rgba(4,1,12,${0.4 * span(fly, 0.35, 1)})`);
          s.addColorStop(1, 'rgba(4,1,12,0)');
          g.fillStyle = s;
          g.fillRect(at.x - R * 1.7, at.y - R * 1.7, R * 3.4, R * 3.4);
        }
        g.globalCompositeOperation = 'lighter';
        halo(g, x, y, r * 1.9, glow, 0.42 + 0.3 * wait);
        if (fly > 0.05 && fly < 0.95) spray(dt > 20 ? 2 : 1, x, y, glow, 34, r * 0.8);
        g.globalCompositeOperation = 'source-over';
        orb(x, y, r, t, (1 - fly) * -7.2 + fall * 0.5, 0.55 * arc + 0.16 * lift, 0.75 + 0.5 * wait);
      } else {
        arrive();
        // 3) 꽂힘: 발톱이 물고, 비틀어 잠그고, 테 속으로 접힌다
        if (!w3) {
        const s = g.createRadialGradient(at.x, at.y, R * 0.62, at.x, at.y, R * 1.02);
        const shade = 0.5 * show * span(t, SEAT.land, SEAT.bite);
        s.addColorStop(0, 'rgba(4,1,12,0)');
        s.addColorStop(1, `rgba(4,1,12,${shade})`);
        g.fillStyle = s;
        g.beginPath();
        g.arc(at.x, at.y, R * 1.02, 0, 7);
        g.fill();
        const jolt = 1 + 0.05 * Math.sin(Math.PI * span(t, SEAT.lock, SEAT.lock + 110));
        lock(g, pose(t), at.x, at.y, R * jolt, turn, show);
        }
      }
      g.globalCompositeOperation = 'lighter';
      // 4) 부딪친 빛: 번쩍 + 퍼지는 고리 두 겹 + 사방으로 튀는 불티
      if (step === 0 && t >= SEAT.land) (step = 1), spray(26, at.x, at.y, glow, 260, R * 0.95), spray(10, at.x, at.y, hot, 120, R * 0.9);
      if (step === 1 && t >= SEAT.lock) {
        step = 2;
        for (let i = 0; i < 6; i++) spray(3, at.x + Math.sin((i * Math.PI) / 3) * R * 0.95, at.y - Math.cos((i * Math.PI) / 3) * R * 0.95, WHITE, 150, 0, (i * Math.PI) / 3 - Math.PI / 2, 1.5);
      }
      halo(g, at.x, at.y, R * 2.5, hot, 0.75 * hit);
      halo(g, at.x, at.y, R * 1.1, WHITE, 0.7 * hit * hit);
      const k1 = span(t, SEAT.land, SEAT.land + 360);
      if (k1 > 0 && k1 < 1) ring(g, at.x, at.y, R * (1 + 1.15 * out(k1)), 2.6 * (1 - k1) + 0.4, glow, 0.95 * (1 - k1), flat);
      const k2 = span(t, SEAT.lock, SEAT.lock + 300);
      if (k2 > 0 && k2 < 1) ring(g, at.x, at.y, R * (1.05 + 0.42 * out(k2)), 2 * (1 - k2) + 0.4, WHITE, 0.8 * (1 - k2), flat);
      halo(g, at.x, at.y, R * 1.9, GOLD, 0.5 * click);
      // 유리를 가로지르는 광택
      const sh = span(t, SEAT.lock - 20, SEAT.lock + 260);
      if (sh > 0 && sh < 1) {
        g.save();
        g.beginPath();
        g.arc(at.x, at.y, R * 0.96, 0, 7);
        g.clip();
        const q = mix(-1.7, 1.7, sh) * R;
        const w = g.createLinearGradient(at.x + q - R * 0.5, at.y - R * 0.3, at.x + q + R * 0.5, at.y + R * 0.3);
        w.addColorStop(0, 'rgba(255,255,255,0)');
        w.addColorStop(0.5, `rgba(255,250,236,${0.55 * Math.sin(Math.PI * sh)})`);
        w.addColorStop(1, 'rgba(255,255,255,0)');
        g.fillStyle = w;
        g.fillRect(at.x - R, at.y - R, R * 2, R * 2);
        g.restore();
      }
      // 5) 기운이 살을 따라 한가운데로 흘러들고, 원판 테를 한 바퀴 훑는다
      if (!w3) {
      const run = span(t, SEAT.lock, SEAT.hub);
      const L = Math.hypot(hub.x - at.x, hub.y - at.y);
      const [a0, a1] = [R * 1.05, L - hub.r * 0.235];
      if (run > 0 && run < 1) {
        const head = mix(a0, a1, ease(run));
        const tail = mix(a0, a1, ease(clamp(run - 0.38)));
        const p = (d, o = 0) => [at.x + Math.cos(aim) * d - Math.sin(aim) * o, at.y + Math.sin(aim) * d + Math.cos(aim) * o];
        for (const [w, a, col] of [[9, 0.24, glow], [4, 0.6, glow], [1.6, 1, WHITE]]) {
          g.strokeStyle = rgb(col, a);
          g.lineWidth = w;
          g.lineCap = 'round';
          g.beginPath();
          g.moveTo(...p(tail));
          for (let i = 1; i <= 6; i++) g.lineTo(...p(mix(tail, head, i / 6), i < 6 ? (Math.random() - 0.5) * 5 : 0));
          g.stroke();
        }
        halo(g, ...p(head), 15, hot, 0.9);
      }
      const hum = span(t, SEAT.hub - 20, SEAT.hub) * (1 - span(t, SEAT.hub, SEAT.end));
      halo(g, hub.x, hub.y, hub.r * 0.42, glow, 0.34 * hum * hum, 0.5);
      ring(g, hub.x, hub.y, hub.r * 0.235, 1.8, hot, 0.8 * hum);
      const sweep = span(t, SEAT.lock + 40, SEAT.end - 30);
      if (sweep > 0 && sweep < 1) {
        const a = aim + Math.PI; // 끼운 칸에서 양쪽으로 갈라져 반대편에서 만난다
        const e = ease(sweep) * Math.PI;
        const fade = Math.sin(Math.PI * Math.min(1, sweep * 1.05));
        for (const d of [1, -1])
          for (let i = 0; i < 9; i++) {
            const b = a + d * Math.max(0, e - i * 0.055);
            const [x, y] = [hub.x + Math.cos(b) * hub.r * 0.93, hub.y + Math.sin(b) * hub.r * 0.93];
            halo(g, x, y, i ? 11 - i * 0.7 : 17, i ? glow : hot, (1 - i / 9) * 0.6 * fade);
          }
      }
      }
      // 불티: 나는 쪽으로 늘어진 짧은 줄
      g.lineCap = 'round';
      for (const p of bits) {
        p.life += dt;
        p.x += (p.vx * dt) / 1000;
        p.y += (p.vy * dt) / 1000;
        p.vx *= 1 - Math.min(0.5, dt * 0.0034);
        p.vy = p.vy * (1 - Math.min(0.5, dt * 0.0034)) + dt * 0.16;
        const a = 1 - p.life / p.ttl;
        if (a <= 0) continue;
        g.strokeStyle = rgb(p.c, a * 0.5);
        g.lineWidth = p.w * 2.6;
        g.beginPath();
        g.moveTo(p.x, p.y);
        g.lineTo(p.x - p.vx * 0.03, p.y - p.vy * 0.03);
        g.stroke();
        g.strokeStyle = rgb(WHITE, a);
        g.lineWidth = p.w;
        g.stroke();
      }
      bits = bits.filter((p) => p.life < p.ttl);
      g.globalCompositeOperation = 'source-over';
      // 6) 무게: 꽂힐 때 원판이 눌렸다 돌아오고, 잠길 때 한 번 더 떤다
      if (w3) return;
      const push = 3.4 * hit * Math.cos((t - SEAT.land) / 17) + 1.5 * click * Math.cos((t - SEAT.lock) / 13);
      wh.style.translate = Math.abs(push) > 0.05 ? `${(Math.cos(aim) * push).toFixed(2)}px ${(Math.sin(aim) * push).toFixed(2)}px` : '';
    }
    const tick = (now) => {
      const t = Math.max(0, now - t0);
      if (t >= SEAT.end) return stop();
      g.setTransform(k, 0, 0, k, 0, 0);
      g.clearRect(0, 0, innerWidth, innerHeight);
      draw(t);
      if (job === me) me.raf = requestAnimationFrame(tick);
    };
    job = me;
    me.timer = setTimeout(stop, SEAT.end + 250); // 창이 가려져 그리지 못해도 구슬은 제자리에 놓인다
    tick(t0);
    return true;
  }
  const finish = () => job?.stop();
  addEventListener('resize', finish);
  return { play, finish, busy: () => !!job, ready: () => !!pics };
}
