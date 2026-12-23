// 구슬 주머니 (보유 구슬 아래). 3D 로 구운 동작 16장(tools/scene/pouch.glsl)을 이어 붙여 움직이고,
// 구슬 뽑기 / 되돌려 넣기 장면을 그 위에 그린다. 장면은 판을 막지 않는다 (누르기는 그대로 통과).
import { asset, ORB_URL } from './icons.js';
import { ORB_ART, ORB_ORDER, ORB_COLS, ORB_ROWS } from './orbart.js';

const W = 480;
const H = 330;
const COLS = 4;
const N = 16;
/** 그림 안에서 입구 한가운데 (가로, 세로 비율) */
const MOUTH = [0.5, 0.2];
/** 구슬 뽑기: 시각(ms) -> 몇 번째 장 */
const DRAW_POSE = [[0, 0], [110, 1], [210, 2], [290, 3], [360, 4], [420, 5], [480, 6], [540, 7], [620, 8], [740, 9], [1240, 10], [1370, 11], [1470, 12], [1570, 13], [1670, 14], [1780, 15], [1920, 16]];
const PUT_POSE = [[0, 0], [60, 3], [130, 5], [210, 7], [290, 9], [520, 10], [600, 11], [680, 12], [770, 13], [860, 14], [950, 15], [1060, 16]];
/** 구슬 뽑기의 마디 (ms): 솟기 시작, 입술을 벗어남, 앞을 봄, 날아감, 도착, 끝 */
const T = { rise: 380, clear: 800, face: 1040, fly: 1500, land: 1840, end: 2200 };
const PUT = { land: 470, end: 1080 };

const clamp = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x));
const mix = (a, b, t) => a + (b - a) * t;
const span = (t, a, b) => clamp((t - a) / (b - a));
const ease = (t) => t * t * (3 - 2 * t);
const out = (t) => 1 - (1 - t) ** 3;
function pose(keys, t) {
  for (let i = 1; i < keys.length; i++) if (t < keys[i][0]) return mix(keys[i - 1][1], keys[i][1], span(t, keys[i - 1][0], keys[i][0]));
  return keys[keys.length - 1][1];
}
const rgb = (c, a) => `rgba(${c.map((v) => Math.round(255 * clamp(v) ** (1 / 2.2))).join(',')},${a})`;

let art = null;
/** 그림 두 장: 주머니, 그리고 솟는 구슬보다 앞에 있는 자락만 남긴 것 */
function loadArt() {
  return (art ||= (async () => {
    const [sheet, mask, orbs] = await Promise.all(
      [asset('pouch.webp'), asset('pouch-front.webp'), ORB_URL].map(async (src) => {
        const i = Object.assign(new Image(), { src });
        await i.decode();
        return i;
      }),
    );
    const front = Object.assign(document.createElement('canvas'), { width: W * COLS, height: H * Math.ceil(N / COLS) });
    const g = front.getContext('2d');
    g.drawImage(sheet, 0, 0);
    g.globalCompositeOperation = 'destination-in';
    g.drawImage(mask, 0, 0);
    return { sheet, front, orbs };
  })().catch((err) => {
    art = null;
    throw err;
  }));
}

/** 한 장과 다음 장을 겹쳐 부드럽게 잇는다 */
function paint(g, img, f, b) {
  const i = Math.floor(f);
  const k = f - i;
  const one = (n, a) => {
    if (a <= 0.01) return;
    n %= N;
    g.globalAlpha = a;
    g.drawImage(img, (n % COLS) * W, Math.floor(n / COLS) * H, W, H, b.x, b.y, b.w, b.h);
  };
  one(i, 1);
  one(i + 1, k);
  g.globalAlpha = 1;
}

export function createPouch({ sound, forge, calm }) {
  let box = null; // 주머니 칸
  let cv = null;
  let pics = null;
  let left = 0; // 남은 구슬 수
  let f = 0; // 지금 보이는 장
  let hoverRaf = 0;
  let job = null; // 진행 중인 장면

  const still = () => {
    if (!cv || !pics) return;
    const k = Math.min(2, window.devicePixelRatio || 1);
    const r = cv.getBoundingClientRect();
    const [w, h] = [Math.round(cv.clientWidth * k), Math.round(cv.clientHeight * k)];
    if (!r.width || !w) return;
    if (cv.width !== w || cv.height !== h) Object.assign(cv, { width: w, height: h });
    const g = cv.getContext('2d');
    g.imageSmoothingQuality = 'high';
    g.clearRect(0, 0, w, h);
    paint(g, pics.sheet, f, { x: 0, y: 0, w, h });
  };
  /** 마우스를 올리면 입구가 열리고, 떼면 닫힌다 */
  function lean(to, ms) {
    cancelAnimationFrame(hoverRaf);
    if (calm()) return;
    const from = f >= N ? 0 : f;
    const t0 = performance.now();
    const go = (t) => {
      const k = clamp((t - t0) / ms);
      f = mix(from, to, ease(k));
      if (k === 1 && to === N) f = 0;
      still();
      if (k < 1) hoverRaf = requestAnimationFrame(go);
    };
    hoverRaf = requestAnimationFrame(go);
  }

  /** 주머니 칸을 만든다. host = 원판 판자의 맨 아래 칸 */
  function mount(host) {
    finish();
    host.innerHTML = `<button class="pouch" type="button" data-pouch>
      <span class="tray-label">구슬 주머니</span>
      <span class="pouch-n" data-bag title="주머니에 남은 구슬 보기"><b>${left}</b><small>개 남음</small></span>
      <span class="pouch-pic"><i class="pouch-glow"></i><canvas width="${W}" height="${H}"></canvas><i class="pouch-dust">${'<i></i>'.repeat(6)}</i></span>
      <span class="pouch-say">눌러서 구슬 뽑기</span>
    </button>`;
    box = host.querySelector('.pouch');
    cv = box.querySelector('canvas');
    f = 0;
    box.addEventListener('pointerenter', () => !job && lean(9, 420));
    box.addEventListener('pointerleave', () => !job && f > 0 && lean(N, 520));
    new ResizeObserver(still).observe(cv);
    loadArt().then((p) => ((pics = p), still()), () => box?.classList.add('no-art'));
    prime(host);
  }
  /** 첫 뽑기에서 멈칫하지 않게, 화면이 한가할 때 유리 구슬을 아주 작게 한 번 그려 둔다 */
  function prime(host, n = 0) {
    const f3 = forge();
    if (n === 0) f3?.x?.warm(5);
    if (n > 40 || !host.isConnected || f3?.dead) return;
    setTimeout(() => (f3 && !job && f3.orbBrush('scan', 24)?.(0, 0, 0) ? 0 : prime(host, n + 1)), n ? 700 : 1500);
  }
  /** 지금 눌러서 뽑을 수 있는지 (빛과 글씨로 알린다). full = 보유 구슬이 가득 차서 못 뽑는지 */
  function ready(can, full = false) {
    if (!box) return;
    box.classList.toggle('ready', can);
    box.classList.toggle('full', full);
    box.title = can ? '눌러서 구슬 뽑기' : full ? '보유 구슬이 가득 찼습니다. 하나를 여기로 끌어다 놓으면 버립니다' : '주머니에 남은 구슬 보기';
    say();
  }
  const say = () => {
    const t = box.classList.contains('aim') ? '여기에 놓으면 버립니다' : box.classList.contains('full') ? '가득 참, 끌어다 놓아 버리기' : '눌러서 구슬 뽑기';
    const n = box.querySelector('.pouch-say');
    if (n.textContent !== t) n.textContent = t;
  };
  /** 보유 구슬을 끄는 동안: 주머니가 입을 벌리고 기다린다. over = 바로 위에 왔는지 */
  function aim(on, over = false) {
    if (!box) return;
    if (on !== box.classList.contains('aim')) {
      box.classList.toggle('aim', on);
      if (!job) lean(on ? 9 : N, on ? 320 : 460);
      say();
    }
    box.classList.toggle('over', on && over);
  }
  function count(n) {
    left = n;
    const b = box?.querySelector('.pouch-n b');
    if (!b || b.textContent === String(n)) return;
    b.textContent = n;
    box.classList.toggle('empty', !n);
    b.animate?.([{ transform: 'scale(1.5)', color: '#fff' }, { transform: 'none' }], { duration: 420, easing: 'ease-out' });
  }

  // ---------------------------------------------------------------- 장면을 그릴 투명한 판
  function stage(draw, end, done) {
    finish();
    cancelAnimationFrame(hoverRaf);
    const r = cv.getBoundingClientRect();
    const side = box.closest('.side').getBoundingClientRect();
    const o = { x: Math.max(0, side.left - 20), y: Math.max(0, side.top - 40) };
    const size = { w: Math.min(innerWidth, side.right + 90) - o.x, h: innerHeight - o.y };
    const k = Math.min(1.5, window.devicePixelRatio || 1);
    const c = Object.assign(document.createElement('canvas'), { className: 'pouch-fx', width: Math.round(size.w * k), height: Math.round(size.h * k) });
    c.style.cssText = `left:${o.x}px;top:${o.y}px;width:${size.w}px;height:${size.h}px`;
    document.body.append(c);
    const g = c.getContext('2d');
    g.imageSmoothingQuality = 'high';
    const b = { x: r.left - o.x, y: r.top - o.y, w: r.width, h: r.height };
    const at = { g, b, o, R: Math.min(62, Math.max(46, r.height * 0.36)), mouth: [b.x + b.w * MOUTH[0], b.y + b.h * MOUTH[1]], bits: [], last: 0 };
    const t0 = performance.now();
    const me = { raf: 0, timer: 0, stop };
    function stop() {
      if (job !== me) return;
      job = null;
      cancelAnimationFrame(me.raf);
      clearTimeout(me.timer);
      c.remove();
      cv.style.visibility = '';
      f = 0;
      still();
      done?.();
    }
    const tick = (now) => {
      const t = Math.max(0, now - t0);
      if (t >= end) return stop();
      g.setTransform(k, 0, 0, k, 0, 0);
      g.clearRect(0, 0, size.w, size.h);
      draw(at, t);
      at.last = t;
      me.raf = requestAnimationFrame(tick);
    };
    job = me;
    cv.style.visibility = 'hidden';
    me.timer = setTimeout(stop, end + 250); // 창이 가려져 그리지 못해도 구슬은 제자리에 놓는다
    tick(t0);
  }
  const finish = () => job?.stop();

  /** 화면의 요소 가운데 (장면 좌표) */
  const spot = (at, el) => {
    const r = el.getBoundingClientRect();
    return { x: r.left + r.width / 2 - at.o.x, y: r.top + r.height / 2 - at.o.y, r: r.width / 2 };
  };
  function halo(g, x, y, r, c, a, inner = 0) {
    if (a <= 0.004 || r <= 0) return;
    const q = g.createRadialGradient(x, y, r * inner, x, y, r);
    q.addColorStop(0, rgb(c, a));
    q.addColorStop(0.45, rgb(c, a * 0.34));
    q.addColorStop(1, rgb(c, 0));
    g.fillStyle = q;
    g.fillRect(x - r, y - r, r * 2, r * 2);
  }
  const flatOrb = (g, type, x, y, r) => {
    const i = ORB_ORDER.indexOf(type);
    const s = pics.orbs.width / ORB_COLS;
    const h = pics.orbs.height / ORB_ROWS;
    g.drawImage(pics.orbs, (i % ORB_COLS) * s, Math.floor(i / ORB_COLS) * h, s, h, x - r, y - r, r * 2, r * 2);
  };
  const GOLD = [1, 0.6, 0.2];
  /** 불티 n 개. ring = 이만큼 떨어진 둘레에서 튀어 나간다 */
  function spray(at, n, x, y, c, v, up = 0, ring = 0) {
    for (let i = 0; i < n; i++) {
      const a = Math.random() * 6.283;
      const s = v * (0.35 + Math.random());
      at.bits.push({ x: x + Math.cos(a) * ring, y: y + Math.sin(a) * ring, vx: Math.cos(a) * s, vy: Math.sin(a) * s - up * (0.5 + Math.random()), life: 0, ttl: 420 + Math.random() * 620, r: 0.9 + Math.random() * 1.9, c: Math.random() < 0.45 ? GOLD : c });
    }
  }
  function bits(at, dt) {
    const { g } = at;
    for (const p of at.bits) {
      p.life += dt;
      p.x += (p.vx * dt) / 1000;
      p.y += (p.vy * dt) / 1000;
      p.vx *= 1 - dt * 0.0016;
      p.vy = p.vy * (1 - dt * 0.0016) + dt * 0.09;
      const a = 1 - p.life / p.ttl;
      if (a <= 0) continue;
      halo(g, p.x, p.y, p.r * 4.5, p.c, a * 0.9);
      g.fillStyle = `rgba(255,250,235,${a})`;
      g.beginPath();
      g.arc(p.x, p.y, p.r * 0.6 * (0.4 + a), 0, 7);
      g.fill();
    }
    at.bits = at.bits.filter((p) => p.life < p.ttl);
  }
  /** 입구에서 위로 뻗는 빛기둥 */
  function beam(at, a, h) {
    if (a <= 0.01) return;
    const { g, b, mouth: [x, y] } = at;
    const w = b.w * 0.17;
    const q = g.createLinearGradient(0, y + b.h * 0.05, 0, y - h);
    q.addColorStop(0, `rgba(255,206,120,${0.4 * a})`);
    q.addColorStop(0.35, `rgba(214,130,255,${0.26 * a})`);
    q.addColorStop(1, 'rgba(140,80,255,0)');
    g.save();
    g.filter = 'blur(7px)';
    g.fillStyle = q;
    g.beginPath();
    g.moveTo(x - w, y + b.h * 0.05);
    g.lineTo(x - w * 2.3, y - h);
    g.lineTo(x + w * 2.3, y - h);
    g.lineTo(x + w, y + b.h * 0.05);
    g.fill();
    g.restore();
  }
  /** 구슬 뒤에서 도는 빛살. 부드러운 부채 무늬를 한 번 그려 두고 두 겹을 반대로 돌린다 */
  function fan(c) {
    const o = Object.assign(document.createElement('canvas'), { width: 384, height: 384 });
    const g = o.getContext('2d');
    const q = g.createConicGradient(0, 192, 192);
    const n = 9;
    for (let i = 0; i < n; i++) {
      const a = (i + 0.18 * Math.sin(i * 2.9)) / n;
      const w = (0.2 + 0.16 * Math.abs(Math.sin(i * 1.7))) / n;
      q.addColorStop(clamp(a), rgb(c, 0));
      q.addColorStop(clamp(a + w), rgb(c, 0.5 + 0.4 * Math.abs(Math.sin(i * 2.3))));
      q.addColorStop(clamp(a + w * 2), rgb(c, 0));
    }
    g.fillStyle = q;
    g.fillRect(0, 0, 384, 384);
    const m = g.createRadialGradient(192, 192, 30, 192, 192, 192);
    m.addColorStop(0, '#000');
    m.addColorStop(0.45, 'rgba(0,0,0,0.42)');
    m.addColorStop(1, 'rgba(0,0,0,0)');
    g.globalCompositeOperation = 'destination-in';
    g.fillStyle = m;
    g.fillRect(0, 0, 384, 384);
    return o;
  }
  function rays(g, img, x, y, r, a, turn) {
    if (a <= 0.01 || r < 2) return;
    for (const k of [1, -0.62]) {
      g.save();
      g.globalAlpha = a * (k > 0 ? 0.8 : 0.55);
      g.translate(x, y);
      g.rotate(turn * k + (k < 0 ? 1.3 : 0));
      g.drawImage(img, -r, -r, r * 2, r * 2);
      g.restore();
    }
  }

  /**
   * 구슬 뽑기: 주머니가 꿈틀 -> 입구가 열리며 빛 -> 구슬이 돌며 솟아 앞을 보고 -> 보유 구슬 칸으로 날아간다.
   * card() = 도착할 칸 (다시 그려질 수 있어 그때그때 찾는다). land = 도착한 순간
   */
  function draw({ type, name, card, land }) {
    let landed = false;
    const arrive = () => {
      if (landed) return;
      landed = true;
      land?.();
    };
    if (!box?.isConnected || !pics || calm() || document.hidden || !cv.clientHeight) return arrive();
    const { tint, hot } = ORB_ART[type];
    const glow = tint.map((v, i) => clamp(v * 0.7 + hot[i] * 0.3));
    const f3 = forge();
    const brush = f3 && !f3.dead ? f3.orbBrush?.(type) : null;
    sound('draw');
    const light = fan(glow);
    let burst = 0;
    const orb = (g, x, y, r, t, yaw, tilt, lit) => {
      halo(g, x, y, r * 2.1, glow, 0.5 * lit);
      g.globalCompositeOperation = 'source-over';
      const live = r > 15 ? brush?.(yaw, tilt, t / 1000 + 2, lit) : null;
      if (live) g.drawImage(live, x - r, y - r, r * 2, r * 2);
      else flatOrb(g, type, x, y, r);
    };
    stage(
      (at, t) => {
        const { g, b, R, mouth: [mx, my] } = at;
        const dt = t - at.last;
        const shiver = (1 - span(t, 260, 420)) * span(t, 0, 90);
        const b2 = { ...b, x: b.x + Math.sin(t * 0.085) * 3.2 * shiver };
        const lit = ease(span(t, 260, 560)) * (1 - ease(span(t, T.fly - 60, T.land + 40)));
        const pf = pose(DRAW_POSE, t);
        // 자리: 입구 속 -> 위로 -> 칸
        const up = ease(span(t, T.rise, T.face));
        const hold = { x: mx, y: Math.max(R + 26, my - R * 2.15) };
        let x = mx + Math.sin(up * 3.14) * R * 0.12;
        // 입구에서 머뭇거리다 쑥 솟고, 끝에서 살짝 넘쳤다 돌아온다
        const lift = span(t, T.rise, T.face + 40);
        let y = mix(my + R * 0.62, hold.y, ease(lift) + 0.075 * Math.sin(Math.PI * span(lift, 0.62, 1))) + Math.sin(t * 0.004) * 1.5;
        let r = mix(R * 0.4, R, ease(span(t, T.rise + 170, T.face)));
        const fly = ease(span(t, T.fly, T.land));
        const el = card();
        if (fly > 0 && el) {
          const to = spot(at, el);
          x = mix(hold.x, to.x, fly) + Math.sin(fly * Math.PI) * (to.x < hold.x ? -1 : 1) * 16;
          y = mix(hold.y, to.y, fly) - Math.sin(fly * Math.PI) * R * 0.5;
          r = mix(R, to.r, fly);
        }
        const yaw = (1 - out(span(t, T.rise, T.face + 180))) * -13.2 + fly * 6.283;
        const tilt = 0.5 * (1 - up) + Math.sin(fly * Math.PI) * 0.4;
        const shown = t >= T.rise && t < T.land;
        const show = () => shown && orb(g, x, y, r, t, yaw, tilt, 0.55 + 0.45 * lit);

        // 구슬과 이름이 또렷하도록 뒤를 어둡게
        const dim = ease(span(t, 640, 960)) * (1 - ease(span(t, T.fly + 60, T.land)));
        if (dim > 0) {
          const q = g.createRadialGradient(hold.x, hold.y, R * 0.6, hold.x, hold.y, R * 3.1);
          q.addColorStop(0, `rgba(7,3,18,${0.86 * dim})`);
          q.addColorStop(0.55, `rgba(7,3,18,${0.7 * dim})`);
          q.addColorStop(1, 'rgba(7,3,18,0)');
          g.fillStyle = q;
          g.fillRect(hold.x - R * 3.2, hold.y - R * 3.2, R * 6.4, R * 6.4);
        }
        paint(g, pics.sheet, pf, b2);
        g.globalCompositeOperation = 'lighter';
        halo(g, mx, my, b.w * 0.42, GOLD, 0.26 * lit);
        beam(at, lit * (0.85 + 0.15 * Math.sin(t * 0.03)), b.h * 1.25);
        rays(g, light, x, y, R * 3 * ease(span(t, 760, 1120)) * (1 - 0.5 * fly), ease(span(t, 760, 1060)) * (1 - ease(span(t, T.fly, T.fly + 190))), t * 0.0009);
        g.globalCompositeOperation = 'source-over';
        if (t < T.clear) show();
        paint(g, pics.front, pf, b2); // 입구 앞자락은 솟는 구슬보다 앞
        if (t >= T.clear) show();

        g.globalCompositeOperation = 'lighter';
        if (burst === 0 && t > 440) (burst = 1), spray(at, 22, mx, my, glow, 60, 120);
        if (burst === 1 && t > T.face - 40) (burst = 2), spray(at, 28, x, y, glow, 130, 0, R * 0.96);
        if (fly > 0.02 && fly < 0.86) spray(at, 1, x, y, glow, 20);
        // 앞을 본 순간 한 번 번쩍
        const flash = span(t, T.face - 60, T.face + 20) * (1 - span(t, T.face + 20, T.face + 260));
        halo(g, x, y, R * 2.5, hot, 0.4 * flash);
        if (t >= T.land) {
          arrive();
          const k = span(t, T.land, T.end - 60);
          const to = el && spot(at, el);
          if (to) {
            if (burst === 2) (burst = 3), spray(at, 16, to.x, to.y, glow, 70, 0, to.r);
            halo(g, to.x, to.y, to.r * 2.6, hot, 0.8 * (1 - k) ** 2);
            g.strokeStyle = rgb(hot, 0.9 * (1 - k));
            g.lineWidth = 2.4 * (1 - k) + 0.3;
            g.beginPath();
            g.arc(to.x, to.y, to.r * (1 + 1.1 * out(k)), 0, 7);
            g.stroke();
          }
        }
        bits(at, dt);
        g.globalCompositeOperation = 'source-over';

        const say = ease(span(t, T.face - 40, T.face + 130)) * (1 - span(t, T.fly - 20, T.fly + 130));
        if (say > 0) {
          const ty = hold.y - R - 17 - (1 - say) * 6;
          g.globalAlpha = say;
          g.font = `800 ${Math.round(R * 0.42)}px 'Nanum Myeongjo', serif`;
          g.textAlign = 'center';
          g.textBaseline = 'middle';
          g.lineJoin = 'round';
          g.lineWidth = 5;
          g.strokeStyle = 'rgba(6,2,14,0.9)';
          g.strokeText(name, hold.x, ty);
          const q = g.createLinearGradient(0, ty - R * 0.22, 0, ty + R * 0.22);
          q.addColorStop(0, '#fffaf0');
          q.addColorStop(0.55, '#f6dda2');
          q.addColorStop(1, '#c08a3a');
          g.fillStyle = q;
          g.fillText(name, hold.x, ty);
          g.globalAlpha = 1;
        }
      },
      T.end,
      arrive,
    );
  }

  /** 원판에서 빠지거나 버린 내 구슬이 주머니로 돌아간다. from = 떠나는 자리 (요소 또는 화면 좌표 { x, y, r }) */
  function put({ type, from }) {
    if (!box?.isConnected || !pics || calm() || document.hidden || !from || !cv.clientHeight) return false;
    const { tint, hot } = ORB_ART[type];
    let start = null;
    let hit = false;
    sound('pouch');
    stage(
      (at, t) => {
        const { g, b, mouth: [mx, my] } = at;
        start ||= from.nodeType ? spot(at, from) : { x: from.x - at.o.x, y: from.y - at.o.y, r: from.r };
        const k = span(t, 0, PUT.land);
        const pf = pose(PUT_POSE, t);
        const e = ease(k);
        const top = Math.min(start.y, my - b.h * 0.55);
        // 위로 살짝 떴다가 입구로 떨어진다
        const x = mix(start.x, mx, ease(span(k, 0, 0.8)));
        const y = (1 - e) ** 2 * start.y + 2 * (1 - e) * e * top + e * e * (my + b.h * 0.13);
        const r = mix(start.r * 1.05, b.w * 0.066, e);
        paint(g, pics.sheet, pf, b);
        const lit = Math.sin(Math.PI * span(t, 120, 900));
        g.globalCompositeOperation = 'lighter';
        halo(g, mx, my, b.w * 0.36, GOLD, 0.42 * lit);
        g.globalCompositeOperation = 'source-over';
        if (k < 1) {
          halo(g, x, y, r * 1.9, tint, 0.5);
          flatOrb(g, type, x, y, r);
        }
        paint(g, pics.front, pf, b);
        g.globalCompositeOperation = 'lighter';
        if (k >= 1 && !hit) (hit = true), spray(at, 18, mx, my, hot, 70, 110);
        bits(at, t - at.last);
        g.globalCompositeOperation = 'source-over';
      },
      PUT.end,
    );
    return true;
  }

  /** 상대의 뽑기: 무엇인지 알 수 없는 검은 구슬 하나가 상대 명판으로 떨어진다 */
  function foe(plate) {
    sound('drawFoe');
    if (!plate?.offsetWidth || calm() || document.hidden) return;
    const r = plate.getBoundingClientRect();
    const o = Object.assign(document.createElement('div'), { className: 'foe-orb' });
    o.style.cssText = `left:${r.left + r.width / 2}px;top:${r.bottom + 34}px`;
    document.body.append(o);
    o.animate(
      [
        { transform: 'translate(-50%, 40px) scale(0.2)', opacity: 0 },
        { transform: 'translate(-50%, -50%) scale(1.12)', opacity: 1, offset: 0.3, easing: 'ease-in-out' },
        { transform: 'translate(-50%, -58%) scale(1)', opacity: 1, offset: 0.62, easing: 'cubic-bezier(0.6, 0, 0.9, 0.5)' },
        { transform: `translate(-50%, ${-r.height * 0.5 - 50}px) scale(0.3)`, opacity: 0 },
      ],
      { duration: 1150, easing: 'cubic-bezier(0.2, 0.9, 0.3, 1)' },
    ).onfinish = () => o.remove();
    setTimeout(() => o.remove(), 1500);
  }

  addEventListener('resize', finish);
  return { mount, count, ready, aim, draw, put, foe, finish, busy: () => !!job };
}
