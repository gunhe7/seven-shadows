// 효과음: Web Audio API 로 즉석 합성 (오디오 파일 없음)
// 브라우저 정책상 첫 클릭 이후에 소리가 난다.
const KEY = 'fs-muted';
let ctx = null;
let master = null;
let muted = false;
try {
  muted = localStorage.getItem(KEY) === '1';
} catch {
  muted = false;
}

function ac() {
  if (!ctx) {
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return null;
    ctx = new AC();
    master = ctx.createGain();
    master.gain.value = 0.32;
    master.connect(ctx.destination);
  }
  if (ctx.state === 'suspended') ctx.resume();
  return ctx;
}

/** 단음: freq -> to 로 미끄러지는 톤 */
function tone(c, { freq, to = freq, dur = 0.12, type = 'sine', vol = 0.5, at = 0, attack = 0.005 }) {
  const t0 = c.currentTime + at;
  const o = c.createOscillator();
  const g = c.createGain();
  o.type = type;
  o.frequency.setValueAtTime(freq, t0);
  if (to !== freq) o.frequency.exponentialRampToValueAtTime(Math.max(20, to), t0 + dur);
  g.gain.setValueAtTime(0.0001, t0);
  g.gain.exponentialRampToValueAtTime(vol, t0 + attack);
  g.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
  o.connect(g).connect(master);
  o.start(t0);
  o.stop(t0 + dur + 0.02);
}

let noiseBuf = null;
/** 잡음: 필터를 거친 화이트 노이즈 (휙, 쾅, 촥) */
function noise(c, { dur = 0.15, vol = 0.4, at = 0, type = 'bandpass', freq = 1200, to = freq, q = 1 }) {
  if (!noiseBuf) {
    noiseBuf = c.createBuffer(1, c.sampleRate, c.sampleRate);
    const d = noiseBuf.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
  }
  const t0 = c.currentTime + at;
  const src = c.createBufferSource();
  src.buffer = noiseBuf;
  const f = c.createBiquadFilter();
  f.type = type;
  f.Q.value = q;
  f.frequency.setValueAtTime(freq, t0);
  if (to !== freq) f.frequency.exponentialRampToValueAtTime(Math.max(40, to), t0 + dur);
  const g = c.createGain();
  g.gain.setValueAtTime(0.0001, t0);
  g.gain.exponentialRampToValueAtTime(vol, t0 + 0.008);
  g.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
  src.connect(f).connect(g).connect(master);
  src.start(t0, Math.random() * 0.5);
  src.stop(t0 + dur + 0.02);
}

const SFX = {
  click: (c) => tone(c, { freq: 900, to: 700, dur: 0.05, type: 'triangle', vol: 0.18 }),
  select: (c) => tone(c, { freq: 620, to: 880, dur: 0.08, type: 'triangle', vol: 0.22 }),
  move: (c) => {
    noise(c, { dur: 0.09, vol: 0.25, type: 'lowpass', freq: 900 });
    tone(c, { freq: 220, to: 140, dur: 0.1, type: 'sine', vol: 0.35 });
  },
  // 카드를 원판 칸에 끼우는 소리: 짧은 마찰 + 금속 딸깍
  place: (c) => {
    noise(c, { dur: 0.08, vol: 0.25, freq: 3000, to: 1500, q: 0.8 });
    tone(c, { freq: 1320, dur: 0.07, type: 'square', vol: 0.08, at: 0.05 });
    tone(c, { freq: 180, to: 110, dur: 0.12, type: 'sine', vol: 0.4, at: 0.05 });
  },
  // 교체: 빠지는 휙 + 끼우는 딸깍
  replace: (c) => {
    noise(c, { dur: 0.18, vol: 0.3, freq: 600, to: 3200, q: 1.2 });
    tone(c, { freq: 1500, dur: 0.06, type: 'square', vol: 0.08, at: 0.18 });
    tone(c, { freq: 200, to: 120, dur: 0.12, type: 'sine', vol: 0.4, at: 0.18 });
  },
  // 원판 회전: 톱니 딸깍 여러 번 + 마지막 철컥
  rotate: (c) => {
    for (let i = 0; i < 6; i++) tone(c, { freq: 1800 - i * 90, dur: 0.025, type: 'square', vol: 0.06, at: i * 0.07 });
    noise(c, { dur: 0.12, vol: 0.3, type: 'lowpass', freq: 700, at: 0.42 });
    tone(c, { freq: 140, to: 90, dur: 0.16, type: 'sine', vol: 0.45, at: 0.42 });
  },
  // 12시 도착: 반짝이는 상승음
  trigger: (c) => {
    [660, 880, 1320].forEach((f, i) => tone(c, { freq: f, dur: 0.18, type: 'triangle', vol: 0.2, at: 0.55 + i * 0.06 }));
  },
  use: (c) => {
    tone(c, { freq: 440, to: 1100, dur: 0.22, type: 'sawtooth', vol: 0.12 });
    noise(c, { dur: 0.25, vol: 0.2, freq: 2000, to: 5000, q: 2 });
  },
  scan: (c) => {
    tone(c, { freq: 1200, to: 2400, dur: 0.3, type: 'sine', vol: 0.18 });
    tone(c, { freq: 1600, dur: 0.06, type: 'sine', vol: 0.2, at: 0.35 });
    tone(c, { freq: 1600, dur: 0.06, type: 'sine', vol: 0.2, at: 0.48 });
  },
  whoosh: (c) => noise(c, { dur: 0.3, vol: 0.35, freq: 400, to: 2600, q: 1.5 }),
  // 어둠의 잠식: 낮게 가라앉는 울림 + 바람 소리
  darkness: (c) => {
    tone(c, { freq: 110, to: 55, dur: 1.1, type: 'sawtooth', vol: 0.16 });
    tone(c, { freq: 165, to: 82, dur: 1.1, type: 'sine', vol: 0.22 });
    noise(c, { dur: 1.0, vol: 0.28, freq: 1800, to: 200, q: 0.8 });
  },
  rearrange: (c) => {
    noise(c, { dur: 0.35, vol: 0.3, freq: 500, to: 2000, q: 1.2 });
    tone(c, { freq: 1500, dur: 0.05, type: 'square', vol: 0.07, at: 0.35 });
    tone(c, { freq: 1500, dur: 0.05, type: 'square', vol: 0.07, at: 0.45 });
  },
  draw: (c) => {
    noise(c, { dur: 0.12, vol: 0.3, freq: 4000, to: 2000, q: 0.7 });
    tone(c, { freq: 700, to: 1000, dur: 0.08, type: 'triangle', vol: 0.12, at: 0.06 });
  },
  hit: (c) => {
    noise(c, { dur: 0.6, vol: 0.6, type: 'lowpass', freq: 2000, to: 120 });
    tone(c, { freq: 160, to: 40, dur: 0.5, type: 'sine', vol: 0.7 });
    tone(c, { freq: 880, to: 440, dur: 0.25, type: 'square', vol: 0.06, at: 0.05 });
  },
  miss: (c) => {
    noise(c, { dur: 0.25, vol: 0.4, type: 'lowpass', freq: 600, to: 200 });
    tone(c, { freq: 200, to: 120, dur: 0.22, type: 'triangle', vol: 0.3 });
  },
  coin: (c) => {
    tone(c, { freq: 1976, dur: 0.12, type: 'square', vol: 0.06 });
    tone(c, { freq: 2637, dur: 0.35, type: 'square', vol: 0.06, at: 0.09 });
  },
  turn: (c) => {
    tone(c, { freq: 523, dur: 0.1, type: 'triangle', vol: 0.18 });
    tone(c, { freq: 784, dur: 0.16, type: 'triangle', vol: 0.18, at: 0.09 });
  },
  error: (c) => tone(c, { freq: 160, dur: 0.18, type: 'square', vol: 0.08 }),
  tick: (c) => tone(c, { freq: 1300, dur: 0.04, type: 'square', vol: 0.06 }),
  win: (c) => [523, 659, 784, 1047].forEach((f, i) => tone(c, { freq: f, dur: 0.3, type: 'triangle', vol: 0.25, at: i * 0.12 })),
  lose: (c) => [440, 370, 311, 247].forEach((f, i) => tone(c, { freq: f, dur: 0.35, type: 'triangle', vol: 0.22, at: i * 0.15 })),
};

/** 효과음 재생. 같은 소리가 너무 촘촘히 겹치지 않도록 40ms 간격 제한 */
const last = {};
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
  try {
    localStorage.setItem(KEY, muted ? '1' : '0');
  } catch {
    /* 저장 실패 무시 */
  }
}
