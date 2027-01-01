// 효과음: Web Audio API 로 즉석 합성 (오디오 파일은 배경음과 시작 음악뿐)
// 카드 결투 게임처럼 묵직하고 화려하게: 잔향(리버브) + 압축기 위에
// 금관 화음(톱니파 여러 개 + 필터), 어두운 합창, 숨결, 빛 가루, 쇳소리, 북/충격음(떨어지는 저음 + 잡음)을 겹친다.
// 실로폰이나 종처럼 '똑' 치고 맑게 울리는 음은 쓰지 않는다. 반짝임은 음높이가 없는 가루(dust)로, 신비로움은 숨결과 합창으로 낸다.
// 브라우저 정책상 첫 클릭 이후에 소리가 난다.
const KEY = 'fs-muted';
let ctx = null;
let bus = null; // 마른 소리
let wet = null; // 잔향으로 보내는 소리
let lane = null; // 스킬 장면의 소리 길 { dry, wet }: 장면을 넘기면 이 길만 잦아든다
let muted = false;
let out = null; // 효과음 최종 음량
const load = (k, d) => {
  try {
    const v = localStorage.getItem(k);
    return v === null ? d : v;
  } catch {
    return d;
  }
};
const save = (k, v) => {
  try {
    localStorage.setItem(k, v);
  } catch {
    /* 저장 실패 무시 */
  }
};
muted = load(KEY, '0') === '1';
// 음량 0 ~ 1 (설정 창 막대)
let sfxVol = Math.min(1, Math.max(0, Number(load('fs-sfx-vol', '0.8')) || 0));
let bgmVol = Math.min(1, Math.max(0, Number(load('fs-bgm-vol', '0.5')) || 0));

function ac() {
  if (!ctx) {
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return null;
    ctx = new AC();
    const comp = ctx.createDynamicsCompressor();
    comp.threshold.value = -16;
    comp.knee.value = 12;
    comp.ratio.value = 4;
    comp.attack.value = 0.003;
    comp.release.value = 0.25;
    out = ctx.createGain();
    out.gain.value = 0.52 * sfxVol;
    comp.connect(out).connect(ctx.destination);
    bus = ctx.createGain();
    bus.connect(comp);
    // 잔향: 지수적으로 줄어드는 잡음을 임펄스로 쓰는 넓은 홀
    const len = Math.floor(ctx.sampleRate * 2.4);
    const ir = ctx.createBuffer(2, len, ctx.sampleRate);
    for (let ch = 0; ch < 2; ch++) {
      const d = ir.getChannelData(ch);
      for (let i = 0; i < len; i++) d[i] = (Math.random() * 2 - 1) * Math.pow(1 - i / len, 3.2);
    }
    const verb = ctx.createConvolver();
    verb.buffer = ir;
    const verbOut = ctx.createGain();
    verbOut.gain.value = 0.5;
    wet = ctx.createGain();
    wet.connect(verb).connect(verbOut).connect(comp);
    // 부딪히는 소리들을 한가할 때 조금씩 미리 만들어, 처음 쓰는 순간에 화면이 멈칫하지 않게 한다
    const warm = () => {
      const name = Object.keys(BODY).find((n) => !bodies[n]);
      if (!name) return;
      cast(ctx, name, performance.now() + 2);
      setTimeout(warm, 16);
    };
    setTimeout(warm, 900);
  }
  if (ctx.state === 'suspended') ctx.resume();
  return ctx;
}

/** 출력 연결: 좌우 위치(pan) + 잔향 양(rev) */
function route(c, node, { pan = 0, rev = 0.25 } = {}) {
  let n = node;
  if (pan && c.createStereoPanner) {
    const p = c.createStereoPanner();
    p.pan.value = pan;
    n = n.connect(p);
  }
  n.connect(lane ? lane.dry : bus);
  if (rev > 0) {
    const s = c.createGain();
    s.gain.value = rev;
    n.connect(s).connect(lane ? lane.wet : wet);
  }
}

/** 단음: freq -> to 로 미끄러지는 톤 */
function tone(c, { freq, to = freq, dur = 0.12, type = 'sine', vol = 0.5, at = 0, attack = 0.005, pan = 0, rev = 0.2 }) {
  const t0 = c.currentTime + at;
  const o = c.createOscillator();
  const g = c.createGain();
  o.type = type;
  o.frequency.setValueAtTime(freq, t0);
  if (to !== freq) o.frequency.exponentialRampToValueAtTime(Math.max(20, to), t0 + dur);
  g.gain.setValueAtTime(0.0001, t0);
  g.gain.exponentialRampToValueAtTime(vol, t0 + attack);
  g.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
  o.connect(g);
  route(c, g, { pan, rev });
  o.start(t0);
  o.stop(t0 + dur + 0.05);
}

let noiseBuf = null;
function hiss(c) {
  if (!noiseBuf) {
    noiseBuf = c.createBuffer(1, c.sampleRate * 2, c.sampleRate);
    const d = noiseBuf.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
  }
  const src = c.createBufferSource();
  src.buffer = noiseBuf;
  src.loop = true;
  return src;
}
/** 잡음: 필터를 거친 화이트 노이즈 (휙, 쾅, 촥) */
function noise(c, { dur = 0.15, vol = 0.4, at = 0, type = 'bandpass', freq = 1200, to = freq, q = 1, attack = 0.008, pan = 0, rev = 0.2, panTo }) {
  const t0 = c.currentTime + at;
  const src = hiss(c);
  const f = c.createBiquadFilter();
  f.type = type;
  f.Q.value = q;
  f.frequency.setValueAtTime(freq, t0);
  if (to !== freq) f.frequency.exponentialRampToValueAtTime(Math.max(40, to), t0 + dur);
  const g = c.createGain();
  g.gain.setValueAtTime(0.0001, t0);
  g.gain.exponentialRampToValueAtTime(vol, t0 + attack);
  g.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
  let n = src.connect(f).connect(g);
  if (panTo !== undefined && c.createStereoPanner) {
    const p = c.createStereoPanner();
    p.pan.setValueAtTime(pan, t0);
    p.pan.linearRampToValueAtTime(panTo, t0 + dur);
    n = n.connect(p);
    pan = 0;
  }
  route(c, n, { pan, rev });
  src.start(t0, Math.random() * 1.9);
  src.stop(t0 + dur + 0.05);
}

/** 금관 화음: 음마다 살짝 어긋난 톱니파 3개 + 열렸다 닫히는 저역 필터 */
function brass(c, notes, { dur = 0.6, vol = 0.12, at = 0, bright = 2600, rev = 0.35, attack = 0.03 }) {
  const t0 = c.currentTime + at;
  const f = c.createBiquadFilter();
  f.type = 'lowpass';
  f.Q.value = 0.9;
  f.frequency.setValueAtTime(300, t0);
  f.frequency.exponentialRampToValueAtTime(bright, t0 + attack + 0.04);
  f.frequency.exponentialRampToValueAtTime(500, t0 + dur);
  const g = c.createGain();
  g.gain.setValueAtTime(0.0001, t0);
  g.gain.exponentialRampToValueAtTime(vol, t0 + attack);
  g.gain.setValueAtTime(vol, t0 + dur * 0.45);
  g.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
  f.connect(g);
  route(c, g, { rev });
  for (const hz of notes)
    for (const det of [-9, 0, 8]) {
      const o = c.createOscillator();
      o.type = 'sawtooth';
      o.frequency.value = hz;
      o.detune.value = det;
      o.connect(f);
      o.start(t0);
      o.stop(t0 + dur + 0.05);
    }
}

/** 숨결: 잡음을 좁은 띠로 걸러 음높이만 어렴풋이 남긴다. 치는 소리 없이 부풀었다 꺼진다 */
function breath(c, freq, { to = freq, dur = 1, vol = 0.1, at = 0, q = 7, attack = dur * 0.4, pan = 0, panTo, rev = 0.6 } = {}) {
  const lift = Math.sqrt((q * 9000) / Math.sqrt(freq * to)); // 띠가 좁을수록 작아지는 만큼 키운다
  noise(c, { dur, vol: vol * lift, freq, to, q, at, attack, pan, panTo, rev });
  noise(c, { dur: dur * 0.8, vol: vol * lift * 0.3, freq: freq * 2.01, to: to * 2.01, q: q * 0.8, at, attack, pan, panTo, rev });
}

/** 어둠의 합창: 톱니파 여럿을 사람 목소리의 울림(모음)에 통과시킨다. 천천히 차오른다 */
const VOWEL = {
  oo: [[320, 1, 4], [760, 0.3, 7], [2350, 0.04, 9]],
  ah: [[600, 1, 4], [1040, 0.55, 7], [2600, 0.1, 9]],
};
function choir(c, notes, { dur = 2, vol = 0.1, at = 0, attack = 0.5, hold = 0.55, vowel = 'oo', rev = 0.8 } = {}) {
  const t0 = c.currentTime + at;
  const env = c.createGain();
  env.gain.setValueAtTime(0, t0);
  env.gain.linearRampToValueAtTime(vol * 0.05, t0 + 0.012);
  env.gain.exponentialRampToValueAtTime(vol, t0 + attack);
  env.gain.setValueAtTime(vol, t0 + Math.max(attack, dur * hold));
  env.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
  const mouth = c.createGain();
  mouth.gain.value = 2.4 / Math.sqrt(notes.length);
  for (const [f, v, q] of VOWEL[vowel]) {
    const b = c.createBiquadFilter();
    b.type = 'bandpass';
    b.frequency.value = f;
    b.Q.value = q;
    const g = c.createGain();
    g.gain.value = v;
    mouth.connect(b).connect(g).connect(env);
  }
  const vib = c.createOscillator();
  const deep = c.createGain();
  vib.frequency.value = 4.7;
  deep.gain.setValueAtTime(0, t0);
  deep.gain.linearRampToValueAtTime(11, t0 + attack + 0.3);
  vib.connect(deep);
  vib.start(t0);
  vib.stop(t0 + dur + 0.05);
  for (const hz of notes)
    for (const det of [-14, -4, 5, 15]) {
      const o = c.createOscillator();
      o.type = 'sawtooth';
      o.frequency.value = hz;
      o.detune.value = det;
      deep.connect(o.detune);
      o.connect(mouth);
      o.start(t0);
      o.stop(t0 + dur + 0.05);
    }
  route(c, env, { rev });
}

/** 빛 가루: 음높이 없는 아주 짧은 알갱이가 흩어진다. rate 가 낮을수록 굵은 부스러기 */
let dustBuf = null;
function dust(c, { dur = 1, vol = 0.2, at = 0, rate = 1, attack = 0.01, pan = 0, rev = 0.5 } = {}) {
  if (!dustBuf) {
    const sr = c.sampleRate;
    dustBuf = c.createBuffer(2, sr * 2, sr);
    for (let ch = 0; ch < 2; ch++) {
      const d = dustBuf.getChannelData(ch);
      for (let k = 0; k < 520; k++) {
        const from = Math.floor(Math.random() * (d.length - 900));
        const loud = 0.12 + 0.88 * Math.random() ** 4;
        const tau = sr * (0.0004 + 0.0022 * Math.random() ** 2);
        let old = 0;
        for (let i = 0; i < tau * 5; i++) {
          const r = Math.random() * 2 - 1;
          d[from + i] += (r - old * 0.7) * loud * Math.exp(-i / tau) * 0.6; // 낮은 쪽을 덜어 바삭하게
          old = r;
        }
      }
      for (let i = 0; i < d.length; i++) d[i] = Math.tanh(d[i] * 1.6) * 0.6; // 겹친 알갱이가 튀지 않게
    }
  }
  const t0 = c.currentTime + at;
  const src = c.createBufferSource();
  src.buffer = dustBuf;
  src.loop = true;
  src.playbackRate.value = rate;
  const g = c.createGain();
  g.gain.setValueAtTime(0.0001, t0);
  g.gain.exponentialRampToValueAtTime(vol, t0 + attack);
  g.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
  src.connect(g);
  route(c, g, { pan, rev });
  src.start(t0, Math.random() * 1.9);
  src.stop(t0 + dur + 0.05);
}

/** 소용돌이: 잡음의 띠가 높낮이와 좌우를 함께 돌고, 도는 빠르기가 spin[0] 에서 spin[1](Hz) 로 바뀐다. swell = 갈수록 커진다 */
function vortex(c, { dur, vol, from, to, spin, at = 0, side = 1, q = 2, swell = true, rev = 0.3 }) {
  const t0 = c.currentTime + at;
  const t1 = t0 + dur;
  const src = hiss(c);
  const f = c.createBiquadFilter();
  f.type = 'bandpass';
  f.Q.value = q;
  f.frequency.setValueAtTime(from, t0);
  f.frequency.exponentialRampToValueAtTime(to, t1);
  const turn = c.createOscillator();
  turn.frequency.setValueAtTime(spin[0], t0);
  turn.frequency.exponentialRampToValueAtTime(spin[1], t1);
  const by = (k, param) => {
    const g = c.createGain();
    g.gain.value = k * side;
    turn.connect(g).connect(param);
  };
  by(900, f.detune);
  const beat = c.createGain();
  beat.gain.value = 0.65;
  by(0.35, beat.gain);
  const env = c.createGain();
  env.gain.setValueAtTime(swell ? vol * 0.03 : vol, t0);
  if (swell) env.gain.exponentialRampToValueAtTime(vol, t1 - 0.05);
  env.gain.exponentialRampToValueAtTime(0.0001, t1);
  let n = src.connect(f).connect(beat).connect(env);
  if (c.createStereoPanner) {
    const p = c.createStereoPanner();
    by(0.85, p.pan);
    n = n.connect(p);
  }
  route(c, n, { rev });
  src.start(t0, Math.random() * 1.9);
  turn.start(t0);
  src.stop(t1 + 0.05);
  turn.stop(t1 + 0.05);
}

/** 금속 동전 울림 (동전 던지기에만): 서로 어긋난 높은 배음들이 빨리, 가장 높은 것부터 사라진다 + 부딪히는 딸깍 */
function clink(c, { base = 3800, vol = 0.15, dur = 0.8, at = 0, hit = 0.12 } = {}) {
  const pan = (Math.random() - 0.5) * 0.3;
  const jitter = 1 + (Math.random() - 0.5) * 0.02;
  [
    [1, 1, 1],
    [1.47, 0.6, 0.7],
    [2.18, 0.45, 0.5],
    [2.93, 0.3, 0.35],
    [0.63, 0.35, 0.6],
  ].forEach(([m, v, d]) => tone(c, { freq: base * m * jitter, dur: dur * d, type: 'sine', vol: vol * v, at, attack: 0.001, pan, rev: 0.18 }));
  if (hit > 0) noise(c, { dur: 0.018, vol: hit, type: 'highpass', freq: 2500, at, attack: 0.001, pan, rev: 0.05 });
}

/** 벨벳 주머니가 구겨지는 소리: 짧고 부드러운 잡음 몇 번 */
function rustle(c, at, vol = 0.2, pan = -0.35) {
  at.forEach((a, i) => noise(c, { dur: 0.09 + Math.random() * 0.06, vol: vol * (0.65 + Math.random() * 0.35), freq: 700 + i * 160, to: 1500 + Math.random() * 900, q: 0.7, at: a, attack: 0.03, pan: pan + (Math.random() - 0.5) * 0.2, rev: 0.08 }));
}
/** 유리구슬 여러 개가 서로 부딪히는 또각또각 */
function marbles(c, n, at, len, vol = 0.1, pan = -0.35) {
  for (let i = 0; i < n; i++) knock(c, 'pebble', { at: at + (i / n) * len + Math.random() * 0.03, vol: vol * (1 + Math.random() * 1.2), rate: 0.75 + Math.random() * 0.5, pan: pan + (Math.random() - 0.5) * 0.2, rev: 0.1 });
}

// 부딪히는 소리: 물건마다 가진 고유 진동(주파수, 세기, 사라지는 시간)을 겹치고 닿는 순간의 짧은 긁힘을 얹어 파형을 한 번 만들어 둔다
/** 촘촘하고 어긋난 진동 n 개: 어느 하나도 도드라지지 않아 음이 아니라 쇳소리로 들린다 */
const dense = (n, lo, hi, tau) =>
  Array.from({ length: n }, (_, i) => {
    const r = (k) => Math.abs(Math.sin((i + 1) * k) * 43758.5453) % 1;
    const f = lo * (hi / lo) ** ((i + r(12.99)) / n);
    return [f, 0.4 + 0.6 * r(78.23), tau * (0.5 + 0.9 * r(39.42)) * (lo / f) ** 0.3];
  });
const BODY = {
  // 유리구슬이 금테에 닿는 '톡'
  glass: { len: 0.3, grit: [0.0022, 0.5], modes: [[1840, 0.5, 0.05], [2960, 0.42, 0.036], [4710, 0.3, 0.024], [7350, 0.16, 0.014], [410, 0.5, 0.03], [236, 0.6, 0.045]] },
  // 단단한 구슬끼리 맞닿는 짧은 '딱'. 울림이 남지 않는다
  pebble: { len: 0.12, grit: [0.003, 0.7], modes: [...dense(22, 1300, 9500, 0.011), [310, 0.8, 0.014], [520, 0.6, 0.011]] },
  // 강철 발톱이 물리는 '철'
  clack: { len: 0.3, grit: [0.006, 0.75], modes: [[522, 0.55, 0.03], [868, 0.5, 0.028], [1395, 0.42, 0.034], [2140, 0.34, 0.026], [3320, 0.26, 0.018], [5180, 0.16, 0.011], [6900, 0.1, 0.008]] },
  // 무거운 빗장이 걸리는 '컥'
  bolt: { len: 0.75, grit: [0.009, 0.8], modes: [[78, 1, 0.085], [131, 0.8, 0.07], [247, 0.62, 0.06], [418, 0.5, 0.06], [703, 0.42, 0.075], [1127, 0.26, 0.09], [1764, 0.17, 0.07], [2690, 0.12, 0.045], [4120, 0.08, 0.02]] },
  // 쇠이빨과 갑옷이 부딪는 '철컹'
  iron: { len: 1.4, grit: [0.012, 0.9], modes: dense(46, 420, 9000, 0.17) },
  // 칼날이 떨리며 남기는 '스릉'
  blade: { len: 2.2, grit: [0.004, 0.5], modes: dense(60, 1900, 13500, 0.42) },
  // 돌판에 묵직한 말이 놓이는 '쿵'
  stone: { len: 0.4, grit: [0.014, 0.55], modes: [[88, 1, 0.07], [152, 0.7, 0.05], [287, 0.5, 0.034], [476, 0.36, 0.022], [905, 0.2, 0.013], [1650, 0.12, 0.008]] },
};
const bodies = {};
const half = {}; // 만들다 만 것: { sum: 겹친 진동, at: 다음 진동 }
/** until(ms) 이 지나면 다음에 이어 만들게 두고 null 을 준다 */
function cast(c, name, until = Infinity) {
  if (!bodies[name]) {
    const { len, grit, modes } = BODY[name];
    const sr = c.sampleRate;
    const n = Math.ceil(len * sr);
    const w = (half[name] ||= { sum: new Float64Array(n), at: 0 });
    const { sum } = w;
    for (; w.at < modes.length; w.at++) {
      if (performance.now() > until) return null;
      const [f, a, tau] = modes[w.at];
      // 줄어드는 사인파 a * sin(wt) * exp(-t / tau) 를 앞의 두 값에서 이어 만든다 (진동이 수십 개여도 멈칫하지 않게)
      const r = Math.exp(-1 / (tau * sr));
      const k = 2 * r * Math.cos((6.28318 * f) / sr);
      const rr = r * r;
      const end = Math.min(n, Math.ceil(tau * sr * 10));
      let y0 = 0;
      let y1 = a * r * Math.sin((6.28318 * f) / sr);
      for (let i = 1; i < end; i++) {
        sum[i] += y1;
        const y2 = k * y1 - rr * y0;
        y0 = y1;
        y1 = y2;
      }
    }
    const b = c.createBuffer(1, n, sr);
    const d = b.getChannelData(0);
    let low = 0;
    let top = 0;
    for (let i = 0; i < d.length; i++) {
      const t = i / sr;
      const v = sum[i];
      low += (Math.random() * 2 - 1 - low) * 0.45; // 거친 닿음: 살짝 뭉갠 잡음
      d[i] = (v * Math.min(1, t / 0.0006) + low * grit[1] * 2.2 * Math.exp(-t / grit[0])) * Math.min(1, (len - t) / 0.02);
      top = Math.max(top, Math.abs(d[i]));
    }
    for (let i = 0; i < d.length; i++) d[i] /= top;
    bodies[name] = b;
    delete half[name];
  }
  return bodies[name];
}
function knock(c, name, { at = 0, vol = 0.5, rate = 1, pan = 0, rev = 0.15, dur = 0 } = {}) {
  const src = c.createBufferSource();
  src.buffer = cast(c, name);
  src.playbackRate.value = rate * (0.975 + Math.random() * 0.05); // 칠 때마다 조금씩 다르게
  const g = c.createGain();
  const t0 = c.currentTime + at;
  g.gain.setValueAtTime(vol, t0);
  if (dur) g.gain.exponentialRampToValueAtTime(vol * 0.001, t0 + dur); // 울림을 일찍 거둔다
  src.connect(g);
  route(c, g, { pan, rev });
  src.start(t0);
  if (dur) src.stop(t0 + dur);
}
/** 쇳소리. size 가 작을수록 가볍고 높다 */
const iron = (c, { size = 1, vol = 0.2, dur = 0.6, at = 0, pan = 0, rev = 0.25 } = {}) => knock(c, 'iron', { rate: 1 / size, vol, dur, at, pan, rev });
/** 원판에 구슬을 끼우는 소리. 시각은 src/socket.js 의 SEAT 와 같다: 날아옴 -> 톡 -> 철 -> 컥 -> 기운이 흘러듦 */
const LOCK_AT = { open: 0.1, land: 0.5, bite: 0.575, lock: 0.7 };
function seatSound(c) {
  const pan = -0.3;
  noise(c, { dur: 0.42, vol: 0.075, freq: 320, to: 1500, q: 0.8, at: 0.02, attack: 0.26, pan, rev: 0.12 });
  for (let i = 0; i < 4; i++) knock(c, 'clack', { at: LOCK_AT.open + i * 0.047, vol: 0.03 + i * 0.006, rate: 1.7 + i * 0.08, pan, rev: 0.06 });
  knock(c, 'glass', { at: LOCK_AT.land, vol: 0.26, pan, rev: 0.16 });
  knock(c, 'stone', { at: LOCK_AT.land, vol: 0.34, rate: 1.15, pan, rev: 0.1 });
  knock(c, 'clack', { at: LOCK_AT.bite, vol: 0.3, pan, rev: 0.12 });
  knock(c, 'bolt', { at: LOCK_AT.lock, vol: 0.62, pan, rev: 0.2 });
  // 잠긴 뒤 원판 속으로 번지는 낮은 울림
  tone(c, { freq: 98, to: 147, dur: 0.5, type: 'sine', vol: 0.13, at: LOCK_AT.lock + 0.02, attack: 0.09, pan, rev: 0.35 });
  noise(c, { dur: 0.42, vol: 0.03, freq: 1500, to: 5200, q: 3, at: LOCK_AT.lock + 0.03, attack: 0.16, pan, panTo: 0, rev: 0.5 });
  breath(c, 440, { to: 392, dur: 0.8, vol: 0.02, at: LOCK_AT.lock + 0.1, pan });
}
/** 행동력 보석이 깨지는 시각. src/ap.js 의 AP 와 같다 */
const AP_AT = { crack: 0.05, burst: 0.17, land: 0.64 };

/** 북 / 충격: 급히 떨어지는 저음 + 잡음 터짐 */
function boom(c, { at = 0, vol = 0.8, low = 38, dur = 0.7, rev = 0.3 } = {}) {
  tone(c, { freq: 150, to: low, dur, type: 'sine', vol, at, attack: 0.003, rev });
  noise(c, { dur: dur * 0.6, vol: vol * 0.5, type: 'lowpass', freq: 2600, to: 150, at, attack: 0.002, rev });
}

/** 상승음: 잡음이 점점 높아지며 커진다 (발동 직전의 기 모으기) */
function riser(c, { dur = 0.4, vol = 0.3, at = 0, from = 300, to = 6000 } = {}) {
  noise(c, { dur, vol, at, freq: from, to, q: 2.5, attack: dur * 0.9, rev: 0.3 });
  tone(c, { freq: from / 2, to: to / 8, dur, type: 'sawtooth', vol: vol * 0.25, at, attack: dur * 0.9, rev: 0.2 });
}

// 음 높이 (Hz)
const N = { A2: 110, D3: 146.8, F3: 174.6, A3: 220, Bb3: 233.1, C4: 261.6, D4: 293.7, Eb4: 311.1, F4: 349.2, Fs4: 370, G4: 392, A4: 440, Bb4: 466.2, C5: 523.3, D5: 587.3, E5: 659.3, F5: 698.5, A5: 880, C6: 1046.5, D6: 1174.7, E6: 1318.5, A6: 1760 };

const SFX = {
  // 버튼: 작은 걸쇠가 눌리는 딸깍
  click: (c) => {
    knock(c, 'pebble', { vol: 0.12, rate: 0.9, rev: 0.04 });
    knock(c, 'stone', { vol: 0.14, rate: 1.9, rev: 0.04 });
  },
  // 고르기: 돌 위에 구슬을 가볍게 짚는 톡 + 옅은 숨
  select: (c) => {
    knock(c, 'pebble', { vol: 0.3, rate: 0.8, rev: 0.14 });
    knock(c, 'stone', { vol: 0.3, rate: 1.6, rev: 0.1 });
    breath(c, 420, { to: 640, dur: 0.26, vol: 0.035, at: 0.01, q: 2.5, rev: 0.3 });
  },
  // 말 이동: 망토 스치는 소리 + 발걸음
  move: (c) => {
    noise(c, { dur: 0.16, vol: 0.22, freq: 900, to: 300, q: 0.9, rev: 0.1 });
    tone(c, { freq: 140, to: 80, dur: 0.14, type: 'sine', vol: 0.4, at: 0.04, rev: 0.1 });
  },
  // 말을 집어 듦: 돌바닥에서 떨어지는 긁힘 + 망토
  lift: (c) => {
    knock(c, 'stone', { vol: 0.34, rate: 1.7, rev: 0.06 });
    noise(c, { dur: 0.17, vol: 0.2, freq: 420, to: 1300, q: 0.8, attack: 0.05, rev: 0.1 });
  },
  // 말을 내려놓음: 떨어져 돌판에 닿는 순간에 쿵
  setDown: (c) => {
    noise(c, { dur: 0.15, vol: 0.06, freq: 900, to: 380, q: 0.8, attack: 0.09, rev: 0.06 });
    knock(c, 'stone', { at: 0.185, vol: 0.62, rev: 0.16 });
    knock(c, 'clack', { at: 0.187, vol: 0.06, rate: 0.8, rev: 0.1 });
  },
  // 잠긴 모드가 열림: 자물통이 덜컥거리다 풀리고, 쇠사슬이 미끄러져 떨어진다 (home.js 의 장면과 같은 박자)
  unlock: (c) => {
    [0.03, 0.13, 0.22, 0.32].forEach((at, i) => knock(c, 'clack', { at, vol: 0.13 - i * 0.015, rate: 0.72 + i * 0.05, rev: 0.12 }));
    knock(c, 'bolt', { at: 0.52, vol: 0.62, rate: 1.15, rev: 0.25 });
    knock(c, 'clack', { at: 0.525, vol: 0.26, rate: 1.1, rev: 0.2 });
    choir(c, [N.D3, N.A3, N.D4], { dur: 1.9, vol: 0.05, at: 0.52, attack: 0.45 });
    breath(c, 330, { to: 700, dur: 1.2, vol: 0.05, at: 0.54 });
    for (let i = 0; i < 22; i++) {
      const t = i / 22;
      knock(c, 'clack', { at: 0.96 + t * t * 0.3 + t * 0.45 + Math.random() * 0.018, vol: (0.05 + Math.random() * 0.05) * (1 - t * 0.4), rate: 1.25 + Math.random() * 0.7, pan: (i % 2 ? 1 : -1) * t * 0.7, rev: 0.12 });
    }
    knock(c, 'bolt', { at: 1.95, vol: 0.3, rate: 0.9, rev: 0.3 });
  },
  // 행동력을 씀: 보석에 금이 가고 톡 깨진 뒤, 기운이 날아가 스민다. 이동이나 뽑기 소리와 겹치므로 작게
  ap: (c) => {
    knock(c, 'glass', { at: AP_AT.crack, vol: 0.05, rate: 2.1, pan: -0.15, rev: 0.1 });
    knock(c, 'glass', { at: AP_AT.burst, vol: 0.15, rate: 1.45, pan: -0.15, rev: 0.22 });
    noise(c, { dur: 0.09, vol: 0.06, type: 'highpass', freq: 4600, to: 2600, at: AP_AT.burst, attack: 0.001, pan: -0.15, rev: 0.25 });
    dust(c, { dur: 0.5, vol: 0.09, at: AP_AT.burst + 0.012, attack: 0.004, rev: 0.3 });
    breath(c, 700, { to: 330, dur: 0.42, vol: 0.022, at: AP_AT.land - 0.28, attack: 0.28, rev: 0.3 });
    tone(c, { freq: 120, to: 82, dur: 0.2, vol: 0.045, at: AP_AT.land, rev: 0.2 });
  },
  // 구슬을 원판에 끼움
  place: seatSound,
  // 교체: 물고 있던 발톱이 풀리며 헌 구슬이 빠지고, 새 구슬을 끼운다
  replace: (c) => {
    knock(c, 'clack', { vol: 0.2, rate: 0.86, pan: -0.3, rev: 0.12 });
    knock(c, 'glass', { at: 0.05, vol: 0.12, rate: 0.9, pan: -0.3, rev: 0.16 });
    seatSound(c);
  },
  // 원판 회전: 부드러운 톱니 두어 번 + 낮은 철컥 하나
  rotate: (c) => {
    for (let i = 0; i < 3; i++) knock(c, 'clack', { at: i * 0.11, vol: 0.05, rate: 1.15 - i * 0.05, rev: 0.05 });
    tone(c, { freq: 150, to: 95, dur: 0.18, type: 'sine', vol: 0.22, at: 0.36, rev: 0.12 });
  },
  // 12시 도착: 빗장이 나직이 걸리고 구슬이 숨을 쉰다
  trigger: (c) => {
    knock(c, 'bolt', { at: 0.6, vol: 0.14, rate: 0.85, rev: 0.2 });
    breath(c, 262, { to: 392, dur: 0.9, vol: 0.045, at: 0.56, attack: 0.25 });
  },
  // 능력 사용: 기 모으기 + 금관 한 방
  use: (c) => {
    riser(c, { dur: 0.28, vol: 0.22 });
    brass(c, [N.D4, N.F4, N.A4], { dur: 0.5, vol: 0.06, at: 0.26, bright: 3200 });
    dust(c, { dur: 0.9, vol: 0.16, at: 0.26, attack: 0.003 });
  },
  // 탐지: 낮은 파동이 퍼지고 메아리가 따라온다
  scan: (c) => {
    [[0, 0.16, 0], [0.28, 0.07, -0.5], [0.5, 0.04, 0.5]].forEach(([at, vol, pan]) => breath(c, 640, { to: 300, dur: 0.6, vol, at, attack: 0.05, pan, rev: 0.7 }));
    tone(c, { freq: 150, to: 74, dur: 0.5, vol: 0.2, attack: 0.02, rev: 0.4 });
    noise(c, { dur: 0.5, vol: 0.08, freq: 600, to: 2400, q: 6, rev: 0.4 });
  },
  whoosh: (c) => noise(c, { dur: 0.32, vol: 0.32, freq: 350, to: 3000, q: 1.6, pan: -0.5, panTo: 0.5 }),
  // 어둠: 낮게 가라앉는 울림 + 바람
  darkness: (c) => {
    tone(c, { freq: 110, to: 55, dur: 1.2, type: 'sawtooth', vol: 0.12, rev: 0.5 });
    tone(c, { freq: 165, to: 82, dur: 1.2, type: 'sine', vol: 0.22, rev: 0.5 });
    noise(c, { dur: 1.1, vol: 0.25, freq: 1800, to: 200, q: 0.8, rev: 0.5 });
  },
  rearrange: (c) => {
    noise(c, { dur: 0.35, vol: 0.28, freq: 500, to: 2200, q: 1.2 });
    knock(c, 'stone', { at: 0.33, vol: 0.3, rate: 1.2 });
    knock(c, 'stone', { at: 0.42, vol: 0.24, rate: 1.4 });
  },
  // 구슬 뽑기 (src/pouch.js 의 장면과 박자가 같다): 천 부스럭 + 유리구슬 부딪힘 -> 입구가 열림 -> 구슬이 앞을 봄 -> 칸에 또각
  draw: (c) => {
    rustle(c, [0, 0.09, 0.2, 0.31], 0.26);
    marbles(c, 7, 0.04, 0.36);
    noise(c, { dur: 0.42, vol: 0.2, freq: 420, to: 2600, q: 1.3, at: 0.38, attack: 0.2, pan: -0.3, rev: 0.3 });
    tone(c, { freq: 220, to: 440, dur: 0.5, type: 'sine', vol: 0.12, at: 0.4, attack: 0.25, pan: -0.3, rev: 0.4 });
    breath(c, 294, { to: 587, dur: 1.1, vol: 0.06, at: 0.84, attack: 0.22, pan: -0.3 });
    dust(c, { dur: 0.8, vol: 0.13, at: 1.02, attack: 0.02, pan: -0.3 });
    noise(c, { dur: 0.28, vol: 0.13, freq: 900, to: 3400, q: 1.5, at: 1.5, pan: -0.3, rev: 0.15 });
    knock(c, 'pebble', { at: 1.84, vol: 0.34, rate: 0.75, pan: -0.3, rev: 0.15 });
    knock(c, 'stone', { at: 1.84, vol: 0.26, rate: 1.4, pan: -0.3, rev: 0.12 });
  },
  // 원판에서 빠진 구슬이 주머니로: 떨어지는 휙 + 구슬 더미에 또르르
  pouch: (c) => {
    noise(c, { dur: 0.34, vol: 0.14, freq: 1600, to: 500, q: 1.2, at: 0.1, pan: -0.3, rev: 0.15 });
    marbles(c, 6, 0.46, 0.26, 0.14);
    rustle(c, [0.47, 0.6, 0.78], 0.2);
  },
  // 상대의 뽑기: 멀리서 들리는 짧은 부스럭
  drawFoe: (c) => {
    rustle(c, [0, 0.1], 0.14, 0.45);
    marbles(c, 3, 0.06, 0.16, 0.06, 0.45);
    breath(c, 294, { to: 440, dur: 0.7, vol: 0.03, at: 0.2, pan: 0.45 });
  },
  // 처형 적중: 거대한 충격 + 쇳소리 + 단조 금관
  hit: (c) => {
    riser(c, { dur: 0.18, vol: 0.2, from: 800, to: 5000 });
    boom(c, { at: 0.16, vol: 1, low: 32, dur: 1.0, rev: 0.45 });
    noise(c, { dur: 0.9, vol: 0.3, type: 'highpass', freq: 3000, to: 1200, at: 0.16, attack: 0.002, rev: 0.6 });
    knock(c, 'blade', { at: 0.165, vol: 0.24, dur: 1.3, rev: 0.55 });
    iron(c, { size: 1.2, vol: 0.22, dur: 0.7, at: 0.17, rev: 0.45 });
    brass(c, [N.D3, N.F3, N.A3, N.D4], { dur: 1.3, vol: 0.07, at: 0.2, bright: 1800 });
  },
  // 빗나감: 둔한 쿵 + 반음 내려가는 실망
  miss: (c) => {
    boom(c, { vol: 0.5, low: 60, dur: 0.4 });
    brass(c, [N.A3], { dur: 0.28, vol: 0.08, at: 0.12, bright: 1200 });
    brass(c, [N.Bb3 * 0.94], { dur: 0.5, vol: 0.08, at: 0.38, bright: 900 });
  },
  // 내 턴: 짧고 단정한 금관 한 화음 + 작은 북
  turn: (c) => {
    tone(c, { freq: 120, to: 70, dur: 0.3, type: 'sine', vol: 0.3, rev: 0.15 });
    brass(c, [N.D4, N.Fs4, N.A4], { dur: 0.55, vol: 0.045, at: 0.02, bright: 2200, rev: 0.3 });
  },
  // 상대 턴: 낮게 깔리는 한 음
  enemyTurn: (c) => {
    tone(c, { freq: 100, to: 60, dur: 0.35, type: 'sine', vol: 0.28, rev: 0.15 });
    brass(c, [N.A2, N.Eb4 / 2], { dur: 0.6, vol: 0.04, at: 0.02, bright: 900, rev: 0.3 });
  },
  // 능력 발동 컷인: 기 모으기 -> 쾅 -> 금관 + 흩어지는 빛 가루
  cutin: (c) => {
    riser(c, { dur: 0.32, vol: 0.28 });
    boom(c, { at: 0.3, vol: 0.9, low: 36, dur: 0.9, rev: 0.45 });
    brass(c, [N.D3, N.A3, N.D4, N.F4, N.A4], { dur: 1.1, vol: 0.06, at: 0.31, bright: 3000, rev: 0.45 });
    noise(c, { dur: 1.2, vol: 0.14, type: 'highpass', freq: 6500, at: 0.3, attack: 0.005, rev: 0.7 });
    dust(c, { dur: 1.3, vol: 0.2, at: 0.31, attack: 0.004, rev: 0.6 });
    choir(c, [N.D3, N.F3, N.A3], { dur: 1.5, vol: 0.07, at: 0.3, attack: 0.12 });
  },
  // 치환 장면: 두 그림자가 좌우로 엇갈리는 휙휙 + 교차하는 순간의 충격과 빛 가루
  swap: (c) => {
    noise(c, { dur: 0.45, vol: 0.28, freq: 400, to: 3200, q: 1.8, pan: -0.8, panTo: 0.8, rev: 0.3 });
    noise(c, { dur: 0.45, vol: 0.28, freq: 500, to: 3600, q: 1.8, pan: 0.8, panTo: -0.8, rev: 0.3, at: 0.05 });
    dust(c, { dur: 0.9, vol: 0.18, at: 0.42, attack: 0.003, rev: 0.6 });
    breath(c, 392, { to: 220, dur: 0.9, vol: 0.06, at: 0.4, attack: 0.05 });
    boom(c, { at: 0.42, vol: 0.4, low: 70, dur: 0.4 });
  },
  error: (c) => {
    tone(c, { freq: 150, dur: 0.12, type: 'square', vol: 0.07, rev: 0.05 });
    tone(c, { freq: 140, dur: 0.16, type: 'square', vol: 0.07, at: 0.14, rev: 0.05 });
  },
  // 남은 시간 째깍: 톱니 하나가 넘어간다
  tick: (c) => {
    knock(c, 'pebble', { vol: 0.16, rate: 0.7, rev: 0.12 });
    knock(c, 'stone', { vol: 0.14, rate: 2, rev: 0.08 });
  },
  // 상대를 만남: 양쪽에서 이름판이 날아와 맞물리고, VS 가 쾅 박히고, 차원문이 낮게 깨어난다
  meet: (c) => {
    for (const p of [-1, 1]) noise(c, { dur: 0.36, vol: 0.2, freq: 380, to: 2300, q: 1.3, attack: 0.3, pan: p * 0.9, panTo: p * 0.2, rev: 0.25 });
    boom(c, { at: 0.3, vol: 0.42, low: 46, dur: 0.45, rev: 0.3 });
    iron(c, { size: 1.5, vol: 0.18, dur: 0.5, at: 0.305, rev: 0.35 });
    boom(c, { at: 0.64, vol: 0.9, low: 36, dur: 0.9, rev: 0.45 }); // VS 가 박힌다
    tone(c, { freq: 41, to: 58, dur: 2.4, type: 'sawtooth', vol: 0.12, at: 0.4, attack: 1.2, rev: 0.3 });
    choir(c, [N.D3 / 2, N.A2, N.D3, N.F3], { dur: 2.6, vol: 0.13, at: 0.36, attack: 0.7 });
    vortex(c, { dur: 2.3, vol: 0.16, from: 220, to: 620, spin: [1.1, 2.2], at: 0.5, rev: 0.4 });
  },
  // 친구의 대전 신청: 먼 전장의 북 두 번 + 낮은 뿔나팔 + 숨
  summon: (c) => {
    boom(c, { vol: 0.42, low: 52, dur: 0.42, rev: 0.4 });
    boom(c, { at: 0.26, vol: 0.6, low: 44, dur: 0.6, rev: 0.45 });
    brass(c, [N.D3, N.A3], { dur: 1.3, vol: 0.055, at: 0.3, bright: 1300, attack: 0.16, rev: 0.6 });
    breath(c, 294, { to: 392, dur: 1.4, vol: 0.05, at: 0.3, attack: 0.5 });
  },
  // 친구 요청: 두루마리가 펼쳐지고 밀랍 도장이 톡 떨어진다
  ask: (c) => {
    rustle(c, [0, 0.12, 0.23], 0.17, 0);
    knock(c, 'pebble', { at: 0.42, vol: 0.2, rate: 0.7, rev: 0.16 });
    knock(c, 'stone', { at: 0.42, vol: 0.2, rate: 1.5, rev: 0.14 });
    breath(c, 262, { to: 330, dur: 0.7, vol: 0.03, at: 0.4, attack: 0.2 });
  },
  // 승리: 장대한 금관 팡파르 + 합창 + 심벌
  win: (c) => {
    boom(c, { vol: 0.7, low: 50, dur: 0.8 });
    [
      [[N.D4, N.Fs4, N.A4], 0],
      [[N.D4, N.G4, N.Bb4], 0.22],
      [[N.F4, N.A4, N.C5], 0.44],
    ].forEach(([ch, at]) => brass(c, ch, { dur: 0.3, vol: 0.07, at, bright: 3400 }));
    brass(c, [N.D4, N.Fs4, N.A4, N.D5], { dur: 1.8, vol: 0.08, at: 0.66, bright: 4000, rev: 0.5 });
    boom(c, { at: 0.66, vol: 0.8, low: 45, dur: 1.0 });
    noise(c, { dur: 1.6, vol: 0.14, type: 'highpass', freq: 6000, at: 0.66, attack: 0.01, rev: 0.7 });
    choir(c, [N.D3, N.A3, N.D4, N.Fs4], { dur: 2.4, vol: 0.09, at: 0.62, attack: 0.25, vowel: 'ah' });
    dust(c, { dur: 1.6, vol: 0.14, at: 0.67, rev: 0.6 });
  },
  // 패배: 무너지는 단조 금관 + 낮은 울림
  lose: (c) => {
    [
      [[N.D4, N.F4, N.A4], 0],
      [[N.C4, N.Eb4, N.G4], 0.38],
      [[N.Bb3, N.D4, N.F4], 0.76],
    ].forEach(([ch, at]) => brass(c, ch, { dur: 0.5, vol: 0.07, at, bright: 1600 }));
    brass(c, [N.A2, N.D3, N.F3, N.A3], { dur: 2.2, vol: 0.07, at: 1.14, bright: 900, rev: 0.6 });
    boom(c, { at: 1.14, vol: 0.8, low: 30, dur: 1.4, rev: 0.5 });
  },
};

// -- 구슬 스킬 장면 -------------------------------------
// 시각은 모두 장면이 시작한 때부터의 초. 0.95 = 구슬이 터지는 순간, BEAT = 결과가 드러나는 순간 (cpp/cine.hpp 의 C_ORB, CBEAT 와 같은 값)
const ORB_AT = 0.95;
const BEAT = { scan: 2.25, lineScan: 2.45, zoneScan: 2.2, sonar: 2.5, compare: 2.15, chain: 2.15, pinpoint: 2.35, swap: 2.45, remoteSwap: 2.8, shockwave: 2.15, smoke: 1.95, tracker: 1.45, barrier: 1.6, trapScan: 2.15, disguise: 2.15, shield: 1.85, march: 2.2 };
/** 결과: 찾음 = 금빛 화음, 없음 = 식은 두 음, 모름 = 스치는 숨결과 낮은 울림 */
function verdictSound(c, at, res) {
  if (res > 0) {
    boom(c, { at, vol: 0.45, low: 55, dur: 0.6 });
    brass(c, [N.D4, N.Fs4, N.A4, N.D5], { dur: 1.1, vol: 0.055, at, bright: 3600, rev: 0.45 });
    choir(c, [N.D3, N.A3, N.Fs4], { dur: 1.7, vol: 0.06, at, attack: 0.15, vowel: 'ah' });
    dust(c, { dur: 1.1, vol: 0.17, at, attack: 0.004, rev: 0.6 });
  } else if (res === 0) {
    tone(c, { freq: 196, to: 185, dur: 0.4, type: 'triangle', vol: 0.24, at, attack: 0.01, rev: 0.4 });
    tone(c, { freq: 147, to: 131, dur: 0.75, type: 'triangle', vol: 0.26, at: at + 0.2, attack: 0.01, rev: 0.45 });
    noise(c, { dur: 0.6, vol: 0.08, type: 'lowpass', freq: 900, to: 200, at, rev: 0.4 });
  } else {
    breath(c, 440, { to: 330, dur: 1.2, vol: 0.09, at: at - 0.06, attack: 0.12 });
    tone(c, { freq: 147, to: 110, dur: 0.8, type: 'triangle', vol: 0.2, at, attack: 0.02, rev: 0.45 });
  }
}
/** 찌릿한 불꽃 하나 */
function zap(c, at, vol = 0.2, pan = 0) {
  noise(c, { dur: 0.09, vol, type: 'highpass', freq: 3200, to: 1500, at, attack: 0.001, pan, rev: 0.25 });
  tone(c, { freq: 1900 + Math.random() * 900, to: 160, dur: 0.11, type: 'sawtooth', vol: vol * 0.45, at, attack: 0.001, pan, rev: 0.2 });
}
/** 쇠이빨이 맞물리는 소리 */
function jaws(c, at, vol = 1) {
  boom(c, { at, vol: 0.85 * vol, low: 34, dur: 0.75, rev: 0.4 });
  noise(c, { dur: 0.05, vol: 0.45 * vol, type: 'highpass', freq: 2400, at, attack: 0.001, rev: 0.25 });
  for (const [i, size] of [1.15, 0.85, 1.6].entries()) iron(c, { size, vol: (0.42 - i * 0.08) * vol, dur: 1.2 - i * 0.2, at: at + i * 0.013, pan: (i - 1) * 0.3, rev: 0.35 });
  tone(c, { freq: 88, to: 41, dur: 0.5, type: 'sawtooth', vol: 0.12 * vol, at, attack: 0.002, rev: 0.3 });
}
/** 함정이 드러났을 때의 어두운 화음 */
const dread = (c, at) => {
  brass(c, [N.D3, N.F3, N.A3 * 0.944, N.D4], { dur: 1.3, vol: 0.06, at, bright: 1500, rev: 0.5 });
  noise(c, { dur: 0.9, vol: 0.1, type: 'lowpass', freq: 1300, to: 220, at, rev: 0.45 });
};
const SKILL = {
  // 땅이 울리고, 쇠이빨이 하나씩 솟아 떨다가: 있으면 덥석, 없으면 바스러진다
  trapScan: (c, B, res) => {
    noise(c, { dur: B - ORB_AT, vol: 0.2, type: 'lowpass', freq: 160, to: 520, at: ORB_AT, attack: 0.25, rev: 0.4 });
    for (let i = 0; i < 9; i++) iron(c, { size: 0.9 + ((i * 0.37) % 0.7), vol: 0.13, dur: 0.24, at: ORB_AT + 0.06 + i * 0.062, pan: ((i * 0.618) % 1) * 1.4 - 0.7 });
    tone(c, { freq: 210, to: 640, dur: 0.5, type: 'sawtooth', vol: 0.03, at: B - 0.52, attack: 0.3, rev: 0.4 });
    for (let i = 0; i < 6; i++) iron(c, { size: 0.6, vol: 0.05 + i * 0.01, dur: 0.09, at: B - 0.44 + i * 0.07, pan: i % 2 ? 0.5 : -0.5 });
    if (res > 0) jaws(c, B), dread(c, B + 0.05);
    else if (res === 0) for (let i = 0; i < 7; i++) noise(c, { dur: 0.22, vol: 0.13, type: 'lowpass', freq: 1500 - i * 120, to: 240, at: B + i * 0.07, attack: 0.004, pan: i % 2 ? 0.45 : -0.45, rev: 0.3 });
  },
  // 비단이 감기는 소리와 수상한 속삭임, 가짜 금관이 내려앉는다
  disguise: (c, B) => {
    for (let i = 0; i < 4; i++) noise(c, { dur: 0.42, vol: 0.13, freq: 1400 + i * 420, to: 3000 + i * 500, q: 1.4, at: ORB_AT + i * 0.24, attack: 0.18, pan: i % 2 ? 0.55 : -0.55, panTo: i % 2 ? -0.55 : 0.55, rev: 0.4 });
    for (let i = 0; i < 3; i++) breath(c, [349, 415, 370][i], { to: [415, 370, 466][i], dur: 0.62, vol: 0.07, at: ORB_AT + 0.05 + i * 0.36, pan: i % 2 ? 0.5 : -0.5, panTo: i % 2 ? -0.3 : 0.3 });
    dust(c, { dur: B - ORB_AT, vol: 0.1, at: ORB_AT, attack: 0.5, rev: 0.5 });
    iron(c, { size: 0.7, vol: 0.16, dur: 0.5, at: B, rev: 0.4 });
    choir(c, [N.D3, N.A3, N.Bb3, N.Fs4], { dur: 1.7, vol: 0.075, at: B, attack: 0.12 }); // 어딘가 어긋난 화음: 가짜다
  },
  // 빛 조각이 모여 유리 막이 된다
  shield: (c, B) => {
    for (let i = 0; i < 11; i++) {
      const at = ORB_AT - 0.1 + i * 0.075;
      knock(c, 'pebble', { at, vol: 0.13 + i * 0.012, rate: 0.7 + ((i * 0.29) % 0.5), pan: ((i * 0.618) % 1) * 1.6 - 0.8, rev: 0.35 });
      noise(c, { dur: 0.12, vol: 0.05, type: 'highpass', freq: 4200, at, attack: 0.03, rev: 0.4 });
    }
    riser(c, { dur: 0.6, vol: 0.13, at: B - 0.6, from: 260, to: 4600 });
    boom(c, { at: B, vol: 0.7, low: 48, dur: 0.8, rev: 0.5 });
    choir(c, [N.D3, N.A3, N.D4], { dur: 2, vol: 0.08, at: B, attack: 0.12 });
    dust(c, { dur: 1.2, vol: 0.2, at: B, attack: 0.003, rev: 0.6 });
    tone(c, { freq: 165, to: 147, dur: 1.2, type: 'sine', vol: 0.16, at: B, attack: 0.03, rev: 0.6 });
  },
  // 뿔피리 한 번, 말마다 두 걸음
  march: (c, B, res, n = 3) => {
    brass(c, [N.D3, N.A3], { dur: 0.6, vol: 0.06, at: 0.62, bright: 1500, rev: 0.45 });
    brass(c, [N.A3, N.D4], { dur: 0.8, vol: 0.055, at: 0.92, bright: 1900, rev: 0.45 });
    for (let j = 0; j < n; j++)
      for (let k = 1; k <= 2; k++) {
        const at = ORB_AT + 0.02 + j * 0.24 + k * 0.28;
        const pan = (j - (n - 1) / 2) * 0.5;
        boom(c, { at, vol: k === 2 ? 0.5 : 0.3, low: 52 - j * 4, dur: 0.3, rev: 0.25 });
        noise(c, { dur: 0.16, vol: 0.16, type: 'lowpass', freq: 900, to: 220, at, attack: 0.002, pan, rev: 0.25 });
        iron(c, { size: 0.95 - j * 0.1, vol: 0.09, dur: 0.16, at, pan });
      }
    brass(c, [N.D4, N.Fs4, N.A4], { dur: 0.7, vol: 0.045, at: B, bright: 2400, rev: 0.45 });
  },
  scan: (c, B) => {
    for (let i = 0; i < 3; i++) {
      const at = ORB_AT + i * 0.33;
      breath(c, 300 + i * 40, { to: 900 + i * 90, dur: 0.55, vol: 0.13, at, attack: 0.3, pan: (i - 1) * 0.4, rev: 0.6 });
      tone(c, { freq: 98 + i * 12, to: 150 + i * 12, dur: 0.45, vol: 0.16, at, attack: 0.15, pan: (i - 1) * 0.3, rev: 0.4 });
    }
    riser(c, { dur: 0.35, vol: 0.1, at: B - 0.35, from: 500, to: 4000 });
  },
  // 유도선이 달려가고 -> 구슬이 켜져 빛의 막이 훑고 -> 기를 모아 굵은 광선 한 발
  lineScan: (c, B) => {
    for (const p of [-1, 1]) {
      noise(c, { dur: 0.44, vol: 0.1, freq: 900, to: 5600, q: 7, at: 0.42, attack: 0.04, pan: p * 0.2, panTo: p * 0.75, rev: 0.4 });
      tone(c, { freq: 220, to: 1240, dur: 0.42, type: 'sawtooth', vol: 0.022, at: 0.42, attack: 0.05, pan: p * 0.5, rev: 0.4 });
    }
    zap(c, 0.86, 0.15);
    // 훑는 동안 끊기지 않게 세 토막을 겹쳐 잇는다
    for (let i = 0; i < 3; i++) {
      const at = 0.86 + i * 0.42;
      const p = -0.6 + i * 0.45;
      for (const f of [92, 138.6, 185.3]) tone(c, { freq: f * (1 + i * 0.09), to: f * (1.09 + i * 0.09), dur: 0.95, type: 'sawtooth', vol: 0.034, at, attack: 0.22, pan: p * 0.5, rev: 0.3 });
      noise(c, { dur: 0.85, vol: 0.17, freq: 1500 + i * 500, to: 2100 + i * 600, q: 6, at, attack: 0.24, pan: p, panTo: p + 0.4, rev: 0.35 });
    }
    dust(c, { dur: B - 1, vol: 0.12, at: 1, attack: 0.4, rev: 0.5 });
    riser(c, { dur: 0.34, vol: 0.16, at: B - 0.36, from: 380, to: 5200 });
    boom(c, { at: B, vol: 0.5, low: 40, dur: 0.6, rev: 0.4 });
    tone(c, { freq: 1500, to: 130, dur: 0.5, type: 'sawtooth', vol: 0.06, at: B, attack: 0.004, pan: 0.6, rev: 0.45 });
    noise(c, { dur: 0.75, vol: 0.2, type: 'lowpass', freq: 6200, to: 420, at: B, attack: 0.006, pan: 0.7, panTo: -0.7, rev: 0.45 });
  },
  zoneScan: (c, B) => {
    boom(c, { at: ORB_AT, vol: 0.6, low: 42, dur: 0.9, rev: 0.5 });
    choir(c, [N.D3, N.F3, N.A3], { dur: B - ORB_AT + 0.4, vol: 0.08, at: ORB_AT, attack: 0.6 });
    dust(c, { dur: B - ORB_AT, vol: 0.12, at: ORB_AT, attack: 0.6 });
    noise(c, { dur: B - ORB_AT, vol: 0.13, freq: 300, to: 1800, q: 3, at: ORB_AT, attack: 0.3, rev: 0.6 });
  },
  sonar: (c) => {
    for (let i = 0; i < 4; i++) {
      breath(c, 520, { to: 250, dur: 0.75, vol: 0.2 / (1 + i * 0.35), at: ORB_AT + i * 0.28, attack: 0.05, q: 9, rev: 0.8, pan: i % 2 ? 0.35 : -0.35 });
      tone(c, { freq: 95, to: 50, dur: 0.3, vol: 0.3 / (1 + i * 0.4), at: ORB_AT + i * 0.28, rev: 0.3 });
    }
  },
  compare: (c, B) => {
    for (let t = ORB_AT; t < B - 0.05; t += 0.07 + Math.random() * 0.1) zap(c, t, 0.05 + 0.07 * ((t - ORB_AT) / (B - ORB_AT)), Math.random() - 0.5);
    tone(c, { freq: 90, to: 210, dur: B - ORB_AT, type: 'sawtooth', vol: 0.06, at: ORB_AT, attack: 0.4, rev: 0.3 });
  },
  chain: (c, B) => {
    for (let i = 0; i < 5; i++) zap(c, 1.05 + i * 0.13, 0.2, i % 2 ? 0.45 : -0.45);
    for (let t = 1.75; t < B; t += 0.11) zap(c, t, 0.06, Math.random() - 0.5);
  },
  pinpoint: (c, B) => {
    breath(c, 330, { to: 1250, dur: B - 0.95, vol: 0.09, at: 1, attack: B - 1.1, rev: 0.4 });
    for (let i = 0; i < 3; i++) knock(c, 'clack', { at: 1.75 + i * 0.2, vol: 0.14 + i * 0.03, rate: 0.9 + i * 0.08, rev: 0.2 });
    for (const t of [1.1, 1.34, 1.75, 1.99]) tone(c, { freq: 78, to: 44, dur: 0.2, vol: 0.42, at: t, rev: 0.15 });
  },
  swap: (c, B) => {
    // 서로를 도는 소리: 점점 빨라졌다가 멎는다
    let t = 1;
    for (let i = 0; t < B - 0.1; i++) {
      const u = (t - 1) / (B - 1);
      const d = 0.34 - 0.17 * Math.sin(Math.PI * u);
      noise(c, { dur: d * 1.5, vol: 0.12 + 0.16 * Math.sin(Math.PI * u), freq: 420 + 300 * u, to: 1500 + 900 * Math.sin(Math.PI * u), q: 1.8, at: t, attack: d * 0.6, pan: i % 2 ? 0.8 : -0.8, panTo: i % 2 ? -0.8 : 0.8, rev: 0.35 });
      t += d;
    }
    tone(c, { freq: 150, to: 330, dur: 0.8, vol: 0.12, at: 1, attack: 0.3, rev: 0.5 });
    for (const d of [0, 0.03]) tone(c, { freq: 130, to: 55, dur: 0.3, vol: 0.5, at: B + d, pan: d ? 0.4 : -0.4, rev: 0.2 });
  },
  remoteSwap: (c, B) => {
    tone(c, { freq: 330, to: 60, dur: 0.7, vol: 0.28, at: 0.95, attack: 0.05, rev: 0.6 });
    noise(c, { dur: 0.7, vol: 0.2, type: 'lowpass', freq: 1600, to: 150, at: 0.95, attack: 0.05, rev: 0.6 });
    noise(c, { dur: 0.95, vol: 0.24, freq: 500, to: 2600, q: 2.2, at: 1.42, attack: 0.4, pan: -0.9, panTo: 0.9, rev: 0.45 });
    noise(c, { dur: 0.95, vol: 0.24, freq: 2600, to: 600, q: 2.2, at: 1.46, attack: 0.4, pan: 0.9, panTo: -0.9, rev: 0.45 });
    tone(c, { freq: 60, to: 240, dur: 0.5, vol: 0.28, at: B - 0.45, attack: 0.3, rev: 0.5 });
    boom(c, { at: B, vol: 0.5, low: 48, dur: 0.6, rev: 0.45 });
  },
  shockwave: (c, B, res) => {
    if (res > 0) {
      // 함정에 부딪쳤다: 밀리는 바람 소리 대신 쇠가 울고, 이빨이 솟아 맞물린다
      riser(c, { dur: 0.5, vol: 0.22, at: 0.72, from: 200, to: 2600 });
      boom(c, { at: 1.23, vol: 0.9, low: 30, dur: 0.6, rev: 0.4 });
      iron(c, { size: 1.7, vol: 0.55, dur: 1.4, at: 1.23, rev: 0.4 });
      noise(c, { dur: 0.7, vol: 0.2, type: 'lowpass', freq: 300, to: 900, at: 1.4, attack: 0.3, rev: 0.35 });
      for (let i = 0; i < 6; i++) iron(c, { size: 1.3 - i * 0.1, vol: 0.13, dur: 0.22, at: 1.46 + i * 0.075, pan: i % 2 ? 0.5 : -0.5 });
      jaws(c, B);
      return dread(c, B + 0.05);
    }
    riser(c, { dur: 0.5, vol: 0.22, at: 0.72, from: 200, to: 2600 });
    boom(c, { at: 1.23, vol: 1, low: 30, dur: 1, rev: 0.45 });
    noise(c, { dur: 0.25, vol: 0.4, type: 'highpass', freq: 1800, at: 1.23, attack: 0.001, rev: 0.4 });
    noise(c, { dur: B - 1.3, vol: 0.2, freq: 1700, to: 420, q: 1.6, at: 1.28, attack: 0.2, pan: -0.4, panTo: 0.5, rev: 0.3 });
    tone(c, { freq: 760, to: 260, dur: B - 1.3, vol: 0.06, at: 1.28, attack: 0.1, rev: 0.4 });
    boom(c, { at: B, vol: 0.95, low: 36, dur: 0.7, rev: 0.35 });
    noise(c, { dur: 0.5, vol: 0.2, type: 'lowpass', freq: 1200, to: 200, at: B + 0.03, rev: 0.3 });
  },
  smoke: (c, B) => {
    noise(c, { dur: 1.9, vol: 0.34, type: 'lowpass', freq: 500, to: 1500, at: 0.85, attack: 0.7, pan: -0.4, panTo: 0.4, rev: 0.6 });
    noise(c, { dur: 1.5, vol: 0.12, type: 'highpass', freq: 5200, to: 2600, at: 0.9, attack: 0.3, rev: 0.6 });
    tone(c, { freq: 110, to: 62, dur: 1.4, vol: 0.22, at: B - 0.4, attack: 0.3, rev: 0.6 });
  },
  tracker: (c, B) => {
    noise(c, { dur: B - 0.6, vol: 0.26, freq: 3600, to: 500, q: 2.4, at: 0.65, attack: 0.5, rev: 0.4 });
    boom(c, { at: B, vol: 0.6, low: 52, dur: 0.45 });
    iron(c, { size: 0.8, vol: 0.32, dur: 0.6, at: B, rev: 0.35 });
    for (const d of [0.3, 0.62]) {
      // 낙인이 숨을 쉬듯 두 번 맥박 친다
      tone(c, { freq: 92, to: 62, dur: 0.26, vol: 0.34, at: B + d, attack: 0.02, rev: 0.3 });
      breath(c, 392, { to: 330, dur: 0.28, vol: 0.06, at: B + d, attack: 0.05, rev: 0.4 });
    }
  },
  barrier: (c) => {
    for (const [i, at] of [1.05, 1.39].entries()) {
      boom(c, { at, vol: 0.75, low: 38, dur: 0.6, rev: 0.35 });
      noise(c, { dur: 0.5, vol: 0.34, type: 'lowpass', freq: 700, to: 180, at, attack: 0.02, pan: i ? 0.35 : -0.35, rev: 0.3 });
      for (let k = 0; k < 4; k++) knock(c, 'stone', { at: at + 0.12 + k * k * 0.035, vol: 0.2 - k * 0.04, rate: 1.3 + k * 0.25, pan: (i ? 0.4 : -0.4) + (k - 1.5) * 0.12, rev: 0.25 }); // 굴러떨어지는 돌 부스러기
    }
  },
};
/** 장면 하나의 소리를 한꺼번에 예약한다. 돌려주는 함수를 부르면 잦아든다 (장면을 넘겼을 때) */
function onLane(play) {
  if (muted) return () => {};
  try {
    const c = ac();
    if (!c) return () => {};
    const my = { dry: c.createGain(), wet: c.createGain() };
    my.dry.connect(bus);
    my.wet.connect(wet);
    lane = my;
    play(c);
    return () => {
      const t = c.currentTime;
      for (const g of [my.dry, my.wet]) {
        g.gain.setValueAtTime(1, t);
        g.gain.linearRampToValueAtTime(0, t + 0.18);
      }
    };
  } catch {
    return () => {}; // 소리 실패는 게임 진행에 영향 없음
  } finally {
    lane = null;
  }
}
export function skillSound(type, res = -1, n = 1) {
  if (!SKILL[type]) return () => {};
  return onLane((c) => {
    const B = BEAT[type];
    // 카메라가 날아드는 바람, 떠오르는 구슬, 구슬이 터지는 순간
    noise(c, { dur: 0.85, vol: 0.24, freq: 180, to: 1500, q: 1.1, attack: 0.5, rev: 0.35 });
    tone(c, { freq: 65, to: 130, dur: 0.9, vol: 0.24, attack: 0.5, rev: 0.3 });
    breath(c, 262, { to: 523, dur: 0.75, vol: 0.05, at: 0.2, attack: 0.55 });
    noise(c, { dur: 0.5, vol: 0.16, type: 'highpass', freq: 5200, at: ORB_AT, attack: 0.002, rev: 0.6 });
    if (type !== 'zoneScan' && type !== 'sonar') tone(c, { freq: 180, to: 70, dur: 0.35, vol: 0.32, at: ORB_AT, rev: 0.3 });
    SKILL[type](c, B, res, n);
    if (type === 'pinpoint' && res === 2) return jaws(c, B), dread(c, B + 0.05); // 함정이었다
    if (type === 'compare' && res === 0) {
      zap(c, B, 0.3);
      iron(c, { size: 0.6, vol: 0.14, dur: 0.4, at: B + 0.02 });
    }
    if (!['shockwave', 'smoke', 'tracker', 'barrier', 'disguise', 'shield', 'march'].includes(type) && !(type === 'trapScan' && res >= 0)) verdictSound(c, B, res);
  });
}
/** 함정이 터지는 장면: 칼 -> 맞물리는 이빨 -> 땅을 가르며 달려가는 핏빛 -> 본체를 무는 이빨과 떨어지는 금관 (cpp/cine.hpp 의 S_HIT, CBEAT[C_SPRUNG]) */
export function sprungSound(mine) {
  const [H, B] = [0.95, 2.45];
  return onLane((c) => {
    noise(c, { dur: 0.85, vol: 0.2, freq: 180, to: 1500, q: 1.1, attack: 0.5, rev: 0.35 });
    noise(c, { dur: 0.3, vol: 0.32, freq: 500, to: 5200, q: 1.8, at: H - 0.27, attack: 0.2, pan: 0.6, panTo: -0.6, rev: 0.25 });
    boom(c, { at: H, vol: 0.8, low: 36, dur: 0.5, rev: 0.35 });
    jaws(c, H + 0.16, 0.8);
    for (let t = H + 0.35; t < B - 0.15; t += 0.085) zap(c, t, 0.07 + 0.1 * ((t - H) / (B - H)), ((t * 7.3) % 1) * 1.4 - 0.7);
    noise(c, { dur: B - H - 0.4, vol: 0.2, type: 'lowpass', freq: 200, to: 900, at: H + 0.35, attack: 0.5, pan: -0.5, panTo: 0.4, rev: 0.4 });
    riser(c, { dur: 0.6, vol: 0.24, at: B - 0.6, from: 180, to: 5200 });
    jaws(c, B, 1.1);
    boom(c, { at: B, vol: 1, low: 28, dur: 1.3, rev: 0.6 });
    brass(c, mine ? [N.A2, N.D3, N.F3, N.Bb3] : [N.D4, N.Fs4, N.A4, N.D5], { dur: 1.3, vol: 0.075, at: B + 0.03, bright: mine ? 1500 : 3600, rev: 0.55 });
    for (const [i, t] of [0.72, 0.98, 1.14, 1.24].entries()) iron(c, { size: 0.62 + i * 0.03, vol: 0.2 - i * 0.04, dur: 0.3, at: B + t, rev: 0.3 }); // 굴러떨어지는 금관
  });
}
/** 본체 하나가 쓰러지는 장면: 웅크림 -> 스쳐 지나가는 칼 -> 고요 속에 번지는 금 -> 산산조각 -> 굴러가는 금관 (cpp/cine.hpp 의 K_HIT, CBEAT[C_SLAY]) */
export function slaySound(won) {
  const [H, B] = [1.02, 2.15];
  return onLane((c) => {
    noise(c, { dur: 0.8, vol: 0.18, freq: 180, to: 1200, q: 1.1, attack: 0.5, rev: 0.35 });
    for (const t of [0.12, 0.56]) boom(c, { at: t, vol: 0.34, low: 44, dur: 0.28, rev: 0.2 }); // 심장 소리
    knock(c, 'blade', { at: H - 0.42, vol: 0.09, rate: 1.1, dur: 0.6, pan: 0.4, rev: 0.3 }); // 칼을 뽑는다
    noise(c, { dur: 0.26, vol: 0.13, type: 'highpass', freq: 2600, to: 7200, at: H - 0.44, attack: 0.2, pan: 0.4, rev: 0.3 });
    noise(c, { dur: 0.26, vol: 0.40, freq: 520, to: 5600, q: 1.6, at: H - 0.17, attack: 0.13, pan: 0.8, panTo: -0.8, rev: 0.25 });
    // 베는 순간: 얇고 날카롭게
    noise(c, { dur: 0.07, vol: 0.5, type: 'highpass', freq: 5200, to: 2400, at: H, attack: 0.001, rev: 0.4 });
    noise(c, { dur: 0.16, vol: 0.22, type: 'highpass', freq: 6800, to: 3000, at: H + 0.08, attack: 0.002, pan: -0.4, rev: 0.5 });
    boom(c, { at: H, vol: 0.62, low: 42, dur: 0.4, rev: 0.35 });
    knock(c, 'blade', { at: H + 0.005, vol: 0.26, rate: 0.9, dur: 1.4, rev: 0.6 });
    // 고요: 낮은 떨림 위로 금이 번진다
    tone(c, { freq: 52, to: 71, dur: B - H - 0.1, type: 'sine', vol: 0.3, at: H + 0.2, attack: 0.6, rev: 0.4 });
    for (let i = 0; i < 9; i++) {
      const at = H + 0.38 + i * 0.075;
      knock(c, 'glass', { at, vol: 0.05 + i * 0.012, rate: 1.7 + ((i * 7) % 5) * 0.16, pan: i % 2 ? 0.45 : -0.45, rev: 0.25 });
      if (i > 3) zap(c, at, 0.03 + i * 0.012, i % 2 ? 0.5 : -0.5);
    }
    riser(c, { dur: 0.6, vol: 0.24, at: B - 0.6, from: 220, to: 6400 });
    // 산산조각
    boom(c, { at: B, vol: 1, low: 28, dur: 1.4, rev: 0.6 });
    noise(c, { dur: 0.55, vol: 0.34, type: 'highpass', freq: 2600, to: 900, at: B, attack: 0.001, rev: 0.45 });
    noise(c, { dur: 1.5, vol: 0.15, type: 'highpass', freq: 5600, at: B, attack: 0.003, rev: 0.7 });
    for (let i = 0; i < 16; i++) {
      const u = i / 16;
      knock(c, i % 3 ? 'glass' : 'clack', { at: B + 0.01 + u * u * 1.05, vol: (0.2 - 0.13 * u) * (0.6 + Math.random() * 0.5), rate: 0.8 + Math.random() * 1.1, pan: (i % 2 ? 1 : -1) * (0.2 + 0.7 * u), rev: 0.25 });
    }
    brass(c, won ? [N.D4, N.Fs4, N.A4, N.D5] : [N.A2, N.D3, N.F3, N.Bb3], { dur: 1.3, vol: 0.075, at: B + 0.02, bright: won ? 3800 : 1500, rev: 0.55 });
    choir(c, won ? [N.D3, N.A3, N.D4, N.Fs4] : [N.D3, N.F3, N.Bb3], { dur: 1.9, vol: 0.085, at: B + 0.2, attack: 0.4, vowel: won ? 'ah' : 'oo' });
    breath(c, 294, { to: 880, dur: 1.3, vol: 0.07, at: B + 0.25, attack: 0.5 }); // 솟아오르는 혼
    for (const [i, t] of [0.92, 1.24, 1.44].entries()) iron(c, { size: 0.62 + i * 0.03, vol: 0.2 - i * 0.04, dur: 0.3, at: B + t, rev: 0.3 }); // 굴러떨어지는 금관
  });
}

/** 차원문으로 빨려 드는 소리 (B 초 동안): 땅울림, 점점 빨리 도는 소용돌이, 등을 미는 바람, 차오르는 합창. 문을 넘기 직전에 숨을 멈춘다 */
function portalPull(c, B) {
  const t0 = c.currentTime;
  const t1 = t0 + B - 0.045;
  // 땅울림: 낮은 톱니파 셋을 거칠게 눌러 붙이고, 소용돌이와 함께 떨리게 한다
  const low = c.createBiquadFilter();
  low.type = 'lowpass';
  low.Q.value = 1.2;
  low.frequency.setValueAtTime(90, t0);
  low.frequency.exponentialRampToValueAtTime(620, t1);
  const grind = c.createWaveShaper();
  grind.curve = Float32Array.from({ length: 257 }, (_, i) => Math.tanh((i / 128 - 1) * 2.6));
  const throb = c.createGain();
  throb.gain.value = 0.7;
  const turn = c.createOscillator();
  const depth = c.createGain();
  depth.gain.value = 0.3;
  turn.frequency.setValueAtTime(3.2, t0);
  turn.frequency.exponentialRampToValueAtTime(15, t1);
  turn.connect(depth).connect(throb.gain);
  const env = c.createGain();
  env.gain.setValueAtTime(0.008, t0);
  env.gain.exponentialRampToValueAtTime(0.13, t1);
  env.gain.linearRampToValueAtTime(0, t1 + 0.03);
  low.connect(grind).connect(throb).connect(env);
  route(c, env, { rev: 0.2 });
  for (const [hz, v] of [[36.7, 0.5], [55, 0.3], [73.8, 0.24]]) {
    const o = c.createOscillator();
    const g = c.createGain();
    g.gain.value = v;
    o.type = 'sawtooth';
    o.frequency.setValueAtTime(hz, t0);
    o.frequency.exponentialRampToValueAtTime(hz * 1.5, t1);
    o.connect(g).connect(low);
    o.start(t0);
    o.stop(t1 + 0.05);
  }
  turn.start(t0);
  turn.stop(t1 + 0.05);
  // 공간이 휘는 바람: 같은 바람을 아주 조금 늦춰 겹치면 빗살 같은 골이 생기고, 늦춤이 줄수록 위로 쓸려 올라간다
  const wind = hiss(c);
  const late = c.createDelay(0.05);
  late.delayTime.setValueAtTime(0.012, t0);
  late.delayTime.exponentialRampToValueAtTime(0.0006, t1);
  const band = c.createBiquadFilter();
  band.type = 'bandpass';
  band.Q.value = 0.5;
  band.frequency.setValueAtTime(260, t0);
  band.frequency.exponentialRampToValueAtTime(2300, t1);
  const gust = c.createGain();
  gust.gain.setValueAtTime(0.003, t0);
  gust.gain.exponentialRampToValueAtTime(0.15, t1);
  gust.gain.linearRampToValueAtTime(0, t1 + 0.03);
  wind.connect(band);
  wind.connect(late).connect(band);
  band.connect(gust);
  route(c, gust, { rev: 0.25 });
  wind.start(t0, Math.random() * 1.9);
  wind.stop(t1 + 0.05);
  // 서로 반대로 도는 두 소용돌이
  vortex(c, { dur: B - 0.03, vol: 0.34, from: 240, to: 1500, spin: [1.4, 7.5], side: 1 });
  vortex(c, { dur: B - 0.03, vol: 0.26, from: 420, to: 2900, spin: [1.9, 9], side: -1, q: 3 });
  choir(c, [N.D3 / 2, N.A2, N.D3, N.F3], { dur: B, vol: 0.13, at: 0, attack: B * 0.94, hold: 0.94, rev: 0.6 });
  choir(c, [N.A3, N.D4], { dur: B * 0.5, vol: 0.05, at: B * 0.5, attack: B * 0.46, hold: 0.94, vowel: 'ah', rev: 0.7 });
}
/** 빛을 뚫고 나온 순간 (B 초): 가슴을 치는 저음과 양옆으로 터지는 바람, 돌방의 긴 울림, 멀리서 닫히는 문 */
function portalBurst(c, B) {
  tone(c, { freq: 92, to: 25, dur: 1.9, vol: 0.95, at: B, attack: 0.006, rev: 0.25 });
  boom(c, { at: B, vol: 0.7, low: 34, dur: 0.9, rev: 0.6 });
  noise(c, { dur: 1.1, vol: 0.7, type: 'lowpass', freq: 1700, to: 85, at: B, attack: 0.006, rev: 0.7 });
  for (const p of [-1, 1]) noise(c, { dur: 1.5, vol: 0.38, freq: 3200, to: 240, q: 0.6, at: B + (p > 0 ? 0.012 : 0), attack: 0.012, pan: p * 0.35, panTo: p, rev: 0.8 });
  vortex(c, { dur: 1.7, vol: 0.32, from: 1200, to: 170, spin: [8, 1.2], at: B + 0.02, swell: false, rev: 0.6 });
  choir(c, [N.D3 / 2, N.D3, N.A3], { dur: 3, vol: 0.13, at: B, attack: 0.05, hold: 0.1, rev: 1 });
  noise(c, { dur: 2.8, vol: 0.12, type: 'lowpass', freq: 260, to: 90, at: B + 0.1, attack: 0.5, rev: 0.6 }); // 방 안의 낮은 공기
  noise(c, { dur: 0.42, vol: 0.13, type: 'lowpass', freq: 700, to: 260, at: B + 0.72, attack: 0.3, rev: 0.6 });
  knock(c, 'stone', { at: B + 1.12, vol: 0.5, rate: 0.45, rev: 0.9 });
  knock(c, 'bolt', { at: B + 1.13, vol: 0.3, rate: 0.5, rev: 0.9 });
}
/** 차원문으로 들어가는 소리. fly = 문까지 달려가는 시간(초). { hush: 잦아든다, skip: 달리기를 건너뛰고 바로 빛을 뚫는다 } */
export function portalSound(fly) {
  const B = fly * 0.97;
  let hush = onLane((c) => (portalPull(c, B), portalBurst(c, B)));
  let skipped = false;
  return {
    hush: () => hush(),
    skip() {
      if (skipped) return;
      skipped = true;
      hush();
      hush = onLane((c) => portalBurst(c, 0.05));
    },
  };
}

/** 마지막 장면: 처형이나 무너지는 분신 -> 정체가 드러나는 순간 -> 내려오는 금관. at = finaleTimes(). 큰 글씨의 팡파르는 화면이 낸다 */
export function finaleSound({ win, kill }, at) {
  return onLane((c) => {
    tone(c, { freq: 55, to: 62, dur: at.beat, type: 'sine', vol: 0.3, attack: 0.6, rev: 0.4 });
    noise(c, { dur: at.beat, vol: 0.12, type: 'lowpass', freq: 240, to: 900, attack: at.beat * 0.8, rev: 0.4 });
    for (let t = 0.1; t < at.hit - 0.1; t += 0.42) boom(c, { at: t, vol: 0.32, low: 44, dur: 0.28, rev: 0.2 }); // 심장 소리
    if (kill) {
      noise(c, { dur: 0.3, vol: 0.34, freq: 500, to: 5200, q: 1.8, at: at.hit - 0.27, attack: 0.2, pan: 0.6, panTo: -0.6, rev: 0.25 });
      boom(c, { at: at.hit, vol: 1, low: 34, dur: 0.9, rev: 0.45 });
      knock(c, 'blade', { at: at.hit + 0.005, vol: 0.28, rate: 0.9, dur: 1.2, rev: 0.5 });
      noise(c, { dur: 0.7, vol: 0.3, type: 'highpass', freq: 3400, to: 1400, at: at.hit, attack: 0.002, rev: 0.5 });
    } else {
      // 분신이 하나씩 재가 된다
      for (let i = 0; i < 9; i++) {
        const t = at.hit + i * 0.115;
        const pan = ((i * 0.618) % 1) * 1.6 - 0.8;
        noise(c, { dur: 0.5, vol: 0.13, freq: 2600 - i * 120, to: 300, q: 1.1, at: t, attack: 0.02, pan, rev: 0.45 });
        dust(c, { dur: 0.45, vol: 0.12, rate: 0.9 - i * 0.04, at: t, attack: 0.003, pan, rev: 0.45 });
      }
    }
    for (const [k, b] of [at.beat, at.next].entries()) {
      if (!b) continue;
      riser(c, { dur: k ? 0.7 : 1.0, vol: 0.3, at: b - (k ? 0.7 : 1.0), from: 220, to: 6400 });
      for (let i = 0; i < 6; i++) zap(c, b - 0.75 + i * 0.12, 0.05 + i * 0.022, i % 2 ? 0.5 : -0.5); // 갈라지는 껍데기
      boom(c, { at: b, vol: 1, low: 30, dur: 1.4, rev: 0.6 });
      noise(c, { dur: 1.5, vol: 0.2, type: 'highpass', freq: 5600, at: b, attack: 0.003, rev: 0.7 });
      const chord = win ? [N.D4, N.Fs4, N.A4, N.D5] : [N.A2, N.D3, N.F3, N.Bb3];
      brass(c, chord, { dur: 1.3, vol: 0.075, at: b, bright: win ? 3800 : 1500, rev: 0.55 });
      choir(c, win ? [N.D3, N.A3, N.D4, N.Fs4] : [N.D3, N.F3, N.Bb3], { dur: 2.2, vol: 0.095, at: b + 0.05, attack: 0.35, vowel: win ? 'ah' : 'oo' });
      dust(c, { dur: 1.3, vol: 0.16, at: b + 0.2, attack: 0.15, rev: 0.6 }); // 머리 위에 멈추는 금관
    }
    if (!win && kill) for (const [i, t] of [0.55, 0.78, 0.92, 1.02].entries()) iron(c, { size: 0.62 + i * 0.03, vol: 0.2 - i * 0.04, dur: 0.3, at: at.title + t, rev: 0.3 }); // 굴러떨어지는 금관
  });
}

/** 효과음 재생. 같은 소리가 너무 촘촘히 겹치지 않도록 40ms 간격 제한 */
const last = {};
/**
 * 동전 던지기 소리: coin.js 가 계산한 '부딪히는 순간' 목록 그대로 일정을 잡는다.
 * 반환값: 소리가 실제로 스피커에 나오기까지의 지연(ms) - 화면 움직임을 이만큼 늦춰 맞춘다.
 */
export function coinSound(impacts) {
  if (muted) return 0;
  try {
    const c = ac();
    if (!c) return 0;
    // 엄지로 튕기는 핑 + 공중에서 도는 바람 소리(올라갔다 내려옴)
    noise(c, { dur: 0.02, vol: 0.14, type: 'highpass', freq: 3000, rev: 0 });
    clink(c, { vol: 0.13, dur: 0.9, base: 4300, hit: 0.1 });
    noise(c, { dur: 0.5, vol: 0.035, freq: 2500, to: 4200, q: 3, attack: 0.4, at: 0.05, rev: 0.1 });
    noise(c, { dur: 0.45, vol: 0.035, freq: 4200, to: 2400, q: 3, attack: 0.02, at: 0.5, rev: 0.1 });
    let k = 0;
    for (const { t, s, kind } of impacts) {
      const base = 3650 + ((k++ * 137) % 5) * 40; // 부딪힐 때마다 울림이 조금씩 다르다
      if (kind === 'bounce') {
        // 금속 울림 + 탁자(나무)를 치는 둔한 톡
        clink(c, { vol: 0.22 * s, dur: 0.35 + 0.6 * s, base, at: t, hit: 0.24 * s });
        tone(c, { freq: 240, to: 110, dur: 0.07, type: 'sine', vol: 0.32 * s, at: t, attack: 0.001, rev: 0.08 });
        noise(c, { dur: 0.04, vol: 0.12 * s, type: 'lowpass', freq: 1400, at: t, attack: 0.001, rev: 0.05 });
      } else if (kind === 'wobble') {
        clink(c, { vol: 0.02 + 0.07 * s, dur: 0.09 + 0.12 * s, base: base + 120, at: t, hit: 0.03 + 0.08 * s });
      } else {
        // 완전히 눕는 순간: 짧고 낮은 착
        noise(c, { dur: 0.06, vol: 0.07, type: 'lowpass', freq: 900, at: t, attack: 0.001, rev: 0.06 });
        tone(c, { freq: 180, to: 120, dur: 0.06, type: 'sine', vol: 0.12, at: t, attack: 0.001, rev: 0.05 });
      }
    }
    return Math.round(((c.outputLatency || 0) + (c.baseLatency || 0)) * 1000);
  } catch {
    return 0;
  }
}

// -- 시작 로고 음악 (assets/intro.m4a, 6.4초) --
const INTRO_URL = new URL(`${import.meta.env.BASE_URL}assets/intro.m4a`, document.baseURI).href;
let introData = null;
/** 미리 받아 풀어 둔다. 소리를 꺼 두었으면 받지 않는다 */
export function loadIntro() {
  if (muted || !sfxVol) return Promise.resolve(null);
  introData ||= fetch(INTRO_URL)
    .then((r) => (r.ok ? r.arrayBuffer() : Promise.reject(new Error(r.status))))
    .then((b) => ac().decodeAudioData(b))
    .catch(() => null);
  return introData;
}
/**
 * 시작 음악을 튼다. 브라우저가 누르기 전 소리를 막으면 (설치한 앱은 대개 허용) 조용히 넘어간다.
 * 늦게 시작하면 그만큼 건너뛰어 그림과 늘 맞는다. 돌려주는 함수는 소리를 빨리 줄인다.
 */
export async function introSound() {
  if (muted || !sfxVol) return null;
  const began = performance.now();
  try {
    const c = ac();
    if (!c) return null;
    if (c.state !== 'running') await Promise.race([c.resume(), new Promise((r) => setTimeout(r, 250))]);
    const buf = c.state === 'running' && (await loadIntro());
    if (!buf) return null;
    const src = c.createBufferSource();
    const vol = c.createGain();
    src.buffer = buf;
    vol.gain.value = 0.85 * sfxVol;
    src.connect(vol).connect(c.destination);
    const late = (performance.now() - began) / 1000 + (c.outputLatency || c.baseLatency || 0);
    if (late >= buf.duration) return null;
    src.start(0, late);
    return () => {
      vol.gain.setValueAtTime(vol.gain.value, c.currentTime);
      vol.gain.linearRampToValueAtTime(0, c.currentTime + 0.35);
      src.stop(c.currentTime + 0.4);
    };
  } catch {
    return null;
  }
}

export function sfx(name) {
  if (muted || !SFX[name]) return;
  const now = performance.now();
  if (last[name] && now - last[name] < 40) return;
  last[name] = now;
  try {
    const c = ac();
    if (c) SFX[name](c);
  } catch {
    /* 소리 실패는 게임 진행에 영향 없음 */
  }
}

export const isMuted = () => muted;
export function setMuted(v) {
  muted = !!v;
  save(KEY, muted ? '1' : '0');
  syncMusic();
}

export const getSfxVolume = () => sfxVol;
export function setSfxVolume(v) {
  sfxVol = Math.min(1, Math.max(0, v));
  save('fs-sfx-vol', String(sfxVol));
  if (out) out.gain.value = 0.52 * sfxVol;
}

// -- 배경음: 홈과 게임이 서로 다른 곡을 반복한다 (소리 끄기 / 음량 0 이면 멈춤) --
const TRACKS = { home: 'bgm-home.m4a', game: 'bgm.m4a' };
const FADE_MS = 900; // 화면이 바뀌면 두 곡을 겹쳐 넘긴다
const music = {}; // 이름 -> { el, mix(0..1 지금 크기) }
let track = 'home';
let fading = 0;
let unlocked = false; // 브라우저 정책: 사용자가 한 번 누른 뒤에야 재생 가능

export const getMusicVolume = () => bgmVol;
export const musicPlaying = () => (music[track] && !music[track].el.paused ? track : '');
export function setMusicVolume(v) {
  bgmVol = Math.min(1, Math.max(0, v));
  save('fs-bgm-vol', String(bgmVol));
  syncMusic();
}
/** 화면에 맞는 곡으로 바꾼다: 'home' | 'game' */
export function setMusic(name) {
  if (track === name) return;
  track = name;
  if (music[name]) music[name].el.currentTime = 0; // 돌아오면 처음부터
  syncMusic();
}

// 사람 귀는 음량을 로그로 느끼므로 막대 값을 제곱해서 쓴다
const loud = (m) => (m.el.volume = Math.min(1, bgmVol * bgmVol * 0.9 * m.mix * hush));
let hush = 1; // 마지막 장면 동안 배경음을 낮춘다
let hushGoal = 1;
export function duckMusic(level) {
  hushGoal = level;
  syncMusic();
}
function syncMusic() {
  clearInterval(fading);
  const on = unlocked && !muted && bgmVol > 0 && !document.hidden;
  if (!on) {
    for (const m of Object.values(music)) m.el.pause();
    return;
  }
  const first = !Object.keys(music).length;
  if (!music[track]) {
    const el = new Audio(new URL(`${import.meta.env.BASE_URL}assets/${TRACKS[track]}`, document.baseURI).href);
    el.loop = true;
    el.preload = 'auto';
    music[track] = { el, mix: first ? 1 : 0 };
  }
  for (const m of Object.values(music)) loud(m);
  if (music[track].el.paused) music[track].el.play().catch(() => {});
  // 나가는 곡은 잦아들고 들어오는 곡은 커진다
  let at = performance.now();
  fading = setInterval(() => {
    const now = performance.now();
    const step = Math.min(120, now - at) / FADE_MS; // 화면이 잠깐 멈춰도 뚝 끊기지 않게
    at = now;
    hush = hushGoal > hush ? Math.min(hushGoal, hush + step) : Math.max(hushGoal, hush - step);
    let busy = hush !== hushGoal;
    for (const [name, m] of Object.entries(music)) {
      const goal = name === track ? 1 : 0;
      m.mix = goal ? Math.min(1, m.mix + step) : Math.max(0, m.mix - step);
      loud(m);
      if (m.mix !== goal) busy = true;
      else if (!goal) m.el.pause();
    }
    if (!busy) clearInterval(fading);
  }, 40);
}
/** 브라우저가 소리를 이미 허용했다면 (설치한 앱 등) 누르지 않아도 배경음을 시작한다 */
export function wakeMusic() {
  if (ctx?.state !== 'running') return;
  unlocked = true;
  syncMusic();
}

/** 첫 터치 / 클릭 / 키 입력에서 배경음을 시작하고, 앱을 내리면 멈춘다 */
export function initMusic() {
  const go = () => {
    if (unlocked) return;
    unlocked = true;
    syncMusic();
    ['pointerdown', 'keydown'].forEach((t) => window.removeEventListener(t, go, true));
  };
  ['pointerdown', 'keydown'].forEach((t) => window.addEventListener(t, go, true));
  document.addEventListener('visibilitychange', syncMusic);
}
