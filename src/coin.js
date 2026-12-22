// 동전 던지기: 움직임과 소리를 한 계획에서 만든다.
// 1) 물리처럼 위치/회전을 시간마다 계산해 Web Animations 키프레임으로 만들고
// 2) 그 계산에서 나온 '부딪히는 순간' 목록을 그대로 소리 일정으로 쓴다.
// 그래서 화면에서 동전이 탁자에 닿는 프레임과 소리가 같은 시각이다.

const REST = 40; // 탁자 위에 누운 자세 (화면에서 비스듬히 보이도록 뒤로 눕힘)
const FPS = 120;

const T1 = 0.95; // 던져 올려 처음 닿을 때까지
const H1 = 118; // 최고 높이(px)
const T2 = 0.34; // 첫 번째 튐 (반 바퀴 뒤집힘)
const H2 = 24;
const T3 = 0.15; // 두 번째 작은 튐
const H3 = 6;
const TW = 0.78; // 눕기 직전 빨라지는 떨림 (따르르르)
const TS = 0.12; // 멈춘 뒤 여유

const hop = (u, h) => -4 * h * u * (1 - u); // 포물선 (위가 음수)

/** side: 위로 떨어질 면(0 = P1 면, 1 = P2 면) */
export function planCoin(side) {
  // 공중에서 4.5 또는 5바퀴 + 첫 튐에서 반 바퀴 = 정해진 면으로 눕는다
  const R1 = side === 0 ? 1620 : 1800;
  const base = REST + R1 + 180; // 첫 튐이 끝난 뒤의 각도
  const total = T1 + T2 + T3 + TW + TS;
  const frames = [];
  const impacts = [{ t: T1, s: 1, kind: 'bounce' }, { t: T1 + T2, s: 0.6, kind: 'bounce' }, { t: T1 + T2 + T3, s: 0.35, kind: 'bounce' }];
  let lastPhi = 0;
  const n = Math.ceil(total * FPS);
  for (let i = 0; i <= n; i++) {
    const t = Math.min(total, i / FPS);
    let y = 0;
    let rx = base;
    let ry = 0;
    let rz = 0;
    if (t < T1) {
      const u = t / T1;
      y = hop(u, H1);
      // 회전은 처음에 빠르고 끝에 살짝 느려진다 (공기 저항 느낌)
      rx = REST + R1 * (1 - Math.pow(1 - u, 1.15));
      ry = 12 * Math.sin(Math.PI * u);
      rz = -8 * Math.sin(Math.PI * u);
    } else if (t < T1 + T2) {
      const u = (t - T1) / T2;
      y = hop(u, H2);
      rx = REST + R1 + 180 * (0.5 - 0.5 * Math.cos(Math.PI * u));
      ry = 6 * Math.sin(Math.PI * u);
    } else if (t < T1 + T2 + T3) {
      const u = (t - T1 - T2) / T3;
      y = hop(u, H3);
      rx = base + 7 * Math.sin(Math.PI * u);
    } else if (t < T1 + T2 + T3 + TW) {
      // 오일러 원반처럼: 기울기는 줄고 도는 속도는 빨라진다
      const u = (t - T1 - T2 - T3) / TW;
      const a = 9 * Math.pow(1 - u, 1.6);
      const phi = 2 * Math.PI * TW * (6 * u + 8 * u * u); // 6Hz -> 22Hz
      rx = base + a * Math.sin(phi);
      ry = a * 0.8 * Math.cos(phi);
      // 반 바퀴마다 테두리가 탁자를 두드린다
      if (Math.floor(phi / Math.PI) > Math.floor(lastPhi / Math.PI) && a > 0.4) impacts.push({ t, s: a / 9, kind: 'wobble' });
      lastPhi = phi;
    }
    const h = -y / H1; // 0(탁자) ~ 1(최고점)
    // 보는 사람 쪽 면의 밝기: 정면일수록 밝고, 빛(위 앞쪽)과 맞으면 번쩍
    const c = Math.cos((rx * Math.PI) / 180);
    const d = (((rx % 180) + 180) % 180) - 18;
    const spec = Math.pow(Math.max(0, Math.cos((d * Math.PI) / 90)), 14);
    frames.push({
      offset: t / total,
      coin: `translateY(${y.toFixed(2)}px) scale(${(1 + 0.22 * h).toFixed(4)}) rotateZ(${rz.toFixed(2)}deg) rotateX(${rx.toFixed(2)}deg) rotateY(${ry.toFixed(2)}deg)`,
      shadow: { transform: `scale(${(1 - 0.55 * h).toFixed(3)})`, opacity: (0.8 - 0.45 * h).toFixed(3) },
      bright: (0.5 + 0.55 * Math.pow(Math.abs(c), 0.6) + 0.55 * spec).toFixed(3),
      shine: { opacity: spec.toFixed(3), transform: `translateX(${(d * 0.9).toFixed(1)}%)` },
    });
  }
  frames[frames.length - 1].offset = 1;
  impacts.push({ t: total - TS, s: 0.2, kind: 'settle' });
  return { frames, impacts, ms: total * 1000, landMs: (total - TS) * 1000, pose: (t) => coinPose(side, t) };
}

/** 시각 t(초)의 자세: 각도(도, CSS 와 같은 뜻), y(px, 위가 음수), 크기. 위 키프레임과 같은 식이다 */
export function coinPose(side, t) {
  const R1 = side === 0 ? 1620 : 1800;
  const p = { rx: REST + R1 + 180, ry: 0, rz: 0, y: 0, scale: 1 };
  if (t < T1) {
    const u = t / T1;
    p.y = hop(u, H1);
    p.rx = REST + R1 * (1 - Math.pow(1 - u, 1.15));
    p.ry = 12 * Math.sin(Math.PI * u);
    p.rz = -8 * Math.sin(Math.PI * u);
  } else if (t < T1 + T2) {
    const u = (t - T1) / T2;
    p.y = hop(u, H2);
    p.rx = REST + R1 + 180 * (0.5 - 0.5 * Math.cos(Math.PI * u));
    p.ry = 6 * Math.sin(Math.PI * u);
  } else if (t < T1 + T2 + T3) {
    const u = (t - T1 - T2) / T3;
    p.y = hop(u, H3);
    p.rx += 7 * Math.sin(Math.PI * u);
  } else if (t < T1 + T2 + T3 + TW) {
    const u = (t - T1 - T2 - T3) / TW;
    const a = 9 * Math.pow(1 - u, 1.6);
    const phi = 2 * Math.PI * TW * (6 * u + 8 * u * u);
    p.rx += a * Math.sin(phi);
    p.ry = a * 0.8 * Math.cos(phi);
  }
  p.scale = 1 - (0.22 * p.y) / H1;
  return p;
}

/** 계획대로 동전 / 그림자 / 면 밝기 / 반사광을 움직인다. delayMs 는 소리 출력 지연 보정 */
export function animateCoin(stage, plan, delayMs = 0) {
  const opt = { duration: plan.ms, delay: delayMs, fill: 'both', easing: 'linear' };
  const coin = stage.querySelector('.coin');
  const shadow = stage.querySelector('.coin-shadow');
  const anims = [];
  coin.style.animation = 'none';
  shadow.style.animation = 'none';
  anims.push(coin.animate(plan.frames.map((f) => ({ offset: f.offset, transform: f.coin })), opt));
  anims.push(shadow.animate(plan.frames.map((f) => ({ offset: f.offset, ...f.shadow })), opt));
  stage.querySelectorAll('.coin-face').forEach((face) => {
    anims.push(face.animate(plan.frames.map((f) => ({ offset: f.offset, filter: `brightness(${f.bright})` })), opt));
    const sh = face.querySelector('.cf-shine');
    if (sh) anims.push(sh.animate(plan.frames.map((f) => ({ offset: f.offset, ...f.shine })), opt));
  });
  return () => anims.forEach((a) => a.cancel());
}
