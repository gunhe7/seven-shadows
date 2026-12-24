// 경쟁전 점수와 내 기록. 화면과 상관없는 순수 계산이라 node 로도 시험한다 (tools/test-rank.mjs).
//
// 티어 8개 x 5단계(5가 가장 낮고 1이 가장 높다), 한 단계는 진행도 0~100%.
// 점수 한 줄로 저장한다: 0 = 브론즈 5 0%, 500 = 실버 5 0% ... 3500 = 챔피언 5, 4000 = 챔피언 1 100%.
// 여기서는 이 브라우저(localStorage)에 적는다. 서버와 맞추는 일은 cloud.js, 서버의 검사는 firebase/firestore.rules (같은 식).

export const TIERS = [
  { id: 'bronze', name: '브론즈' },
  { id: 'silver', name: '실버' },
  { id: 'gold', name: '골드' },
  { id: 'platinum', name: '플래티넘' },
  { id: 'diamond', name: '다이아' },
  { id: 'master', name: '마스터' },
  { id: 'grandmaster', name: '그랜드마스터' },
  { id: 'champion', name: '챔피언' },
];
export const STEP = 100; // 한 단계
export const TIER_SPAN = STEP * 5;
export const MAX_POINTS = TIER_SPAN * TIERS.length;
export const PLACEMENTS = 5; // 배치 경기 수
export const BOT_TOP = TIER_SPAN * 3; // 여기부터(플래티넘)는 AI 가 상대로 나서지 않는다
const START = 1250; // 처음 온 사람의 실력 추정치 (골드 3)
const K_PLACE = 230; // 배치 경기: 비슷한 상대면 한 판에 115
const K = 46; // 평소: 비슷한 상대면 한 판에 23%
const KEEP = 20; // 남겨 두는 최근 전적 수

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));

/** 점수 -> 티어. points 가 null 이면 아직 배치 전 */
export function rankOf(points) {
  if (points === null || points === undefined || !Number.isFinite(points)) return { tier: -1, id: 'none', name: '배치 전', div: 0, pct: 0, label: '배치 전' };
  const p = clamp(Math.round(points), 0, MAX_POINTS);
  const tier = Math.min(TIERS.length - 1, Math.floor(p / TIER_SPAN));
  const step = Math.min(4, Math.floor((p - tier * TIER_SPAN) / STEP));
  const div = 5 - step;
  return { tier, id: TIERS[tier].id, name: TIERS[tier].name, div, pct: p - tier * TIER_SPAN - step * STEP, label: `${TIERS[tier].name} ${div}` };
}

/** 서버가 검사하는 점수 칸 */
export const RATING = ['points', 'hidden', 'placed', 'wins', 'losses', 'streak', 'guard', 'peak'];
export const fresh = () => ({ v: 3, name: '', points: null, hidden: START, placed: 0, wins: 0, losses: 0, streak: 0, guard: false, peak: null, trial: 0, history: [] });

// -- 단계 모드 (trial.js): trial = 어디까지 깼는지. 모두 깨야 빠른 대전과 경쟁전을 할 수 있다 --
export const TRIALS = 10;
export const TRIALS_V1 = 6; // 처음 나왔을 때의 단계 수
const TRIALS_V2 = 8; // 함정이 들어오기 전의 단계 수
/** 단계가 of 개이던 때의 기록을 지금 단계로 옮긴다. 그때 모두 깬 사람은 계속 열려 있다 */
export const trialFrom = (n, of = TRIALS) => (n >= of ? TRIALS : n);
export const unlocked = (p = profile()) => p.trial >= TRIALS;
/** n번째 단계를 깼다. first = 처음 깬 단계인지, opened = 이번에 모두 깨서 새로 열렸는지 */
export function clearTrial(n) {
  const p = profile();
  const first = n === p.trial + 1;
  if (first) saveProfile({ ...p, trial: n });
  return { first, opened: first && n >= TRIALS };
}

/** 이길 확률 (둘의 실력 추정치 차이로) */
export const expected = (me, foe) => 1 / (1 + 10 ** ((foe - me) / 600));

/**
 * 경쟁전 한 판의 결과를 반영한다. 원래 기록은 건드리지 않고 새 기록과 바뀐 내용을 돌려준다.
 * @param {object} st 내 기록
 * @param {{ win: boolean, foe?: number|null, left?: boolean, bot?: boolean }} r foe = 상대 실력 추정치, left = 중간에 끊긴 경기, bot = AI 와 둔 판
 */
export function applyRanked(st, { win, foe, left, bot }) {
  const s = { ...st, history: st.history };
  const mine = s.points === null ? s.hidden : s.points;
  const foeR = Number.isFinite(foe) ? clamp(foe, 0, MAX_POINTS) : mine;
  const exp = expected(mine, foeR);
  const tags = [];
  const before = rankOf(s.points);
  s.streak = win ? Math.max(1, s.streak + 1) : Math.min(-1, s.streak - 1);
  if (win) s.wins++;
  else s.losses++;

  if (s.points === null) {
    // 배치 경기: 진행도 대신 숨은 점수를 크게 움직이고, 다섯 판이 끝나면 티어를 정한다
    const d = Math.round(K_PLACE * ((win ? 1 : 0) - exp));
    const top = win && bot ? Math.max(s.hidden, BOT_TOP - 1) : MAX_POINTS - 1; // AI 만 이겨서는 골드까지만 배치된다
    s.hidden = clamp(s.hidden + d, 0, top);
    s.placed++;
    const done = s.placed >= PLACEMENTS;
    if (done) {
      s.points = Math.round(s.hidden);
      s.peak = s.points;
    }
    return { state: s, change: { placing: true, placed: s.placed, done, win, delta: 0, before, after: rankOf(s.points), tags: left ? [win ? '상대 기권' : '중도 이탈'] : [], points: s.points } };
  }

  let d = Math.round(K * ((win ? 1 : 0) - exp));
  d = win ? clamp(d, 8, 40) : clamp(d, -40, -8);
  if (win && foeR - mine >= 120) tags.push('강한 상대');
  if (!win && mine - foeR >= 120) tags.push('약한 상대에게 패배');
  if (win && s.streak >= 3) {
    d += Math.min(10, 2 + (s.streak - 2) * 2);
    tags.push(`${s.streak}연승`);
  }
  if (left) tags.push(win ? '상대 기권' : '중도 이탈');

  let next = clamp(s.points + d, 0, MAX_POINTS);
  const floor = Math.min(MAX_POINTS - STEP, Math.floor(s.points / STEP) * STEP); // 지금 단계의 0%
  let guarded = false;
  if (win) s.guard = false;
  else if (next < floor) {
    // 강등 보호: 처음 0% 아래로 떨어질 때는 0% 에서 멈추고, 그다음에 또 지면 내려간다
    if (!s.guard) {
      next = floor;
      s.guard = true;
      guarded = true;
      tags.push('강등 보호');
    } else s.guard = false;
  }
  const delta = next - s.points;
  s.points = next;
  s.hidden = next;
  s.peak = Math.max(s.peak ?? 0, next);
  const after = rankOf(next);
  const rank = (r) => r.tier * 5 + (5 - r.div);
  return {
    state: s,
    change: { placing: false, win, delta, before, after, tags, guarded, promoted: rank(after) > rank(before), demoted: rank(after) < rank(before), tierUp: after.tier > before.tier, tierDown: after.tier < before.tier, points: next },
  };
}

/** 최근 전적에 한 줄 추가 (모드와 상관없이) */
export function addHistory(st, row) {
  return { ...st, history: [row, ...st.history].slice(0, KEEP) };
}

// -- 이름 -----------------------------------
export const NAME_MAX = 10;
/** 한글 / 영문 / 숫자 / 빈칸 / 밑줄만 남긴다 */
export const cleanName = (s) =>
  String(s ?? '')
    .replace(/[^0-9A-Za-z_\uAC00-\uD7A3\u3131-\u318E ]/g, '')
    .replace(/\s+/g, ' ')
    .trim()
    .slice(0, NAME_MAX);

// -- 저장 -----------------------------------
const KEY = 'shadows-profile';
const PENDING = 'shadows-ranked-open';
const store = () => {
  try {
    return globalThis.localStorage || null;
  } catch {
    return null;
  }
};
const read = (k) => {
  try {
    return JSON.parse(store()?.getItem(k) || 'null');
  } catch {
    return null;
  }
};
const write = (k, v) => {
  try {
    if (v === null) store()?.removeItem(k);
    else store()?.setItem(k, JSON.stringify(v));
  } catch {
    /* 저장 공간을 못 쓰는 환경: 이번 접속 동안만 기억한다 */
  }
};

/** 저장된 값이 깨졌거나 손으로 고쳐졌어도 화면이 멈추지 않게 하나씩 확인한다 */
export function sanitize(x) {
  const f = fresh();
  if (!x || typeof x !== 'object') return f;
  const int = (v, a, b, def) => (Number.isFinite(v) ? clamp(Math.round(v), a, b) : def);
  const history = (Array.isArray(x.history) ? x.history : [])
    .filter((h) => h && typeof h === 'object' && ['ai', 'match', 'ranked', 'online'].includes(h.mode))
    .slice(0, KEEP)
    .map((h) => ({ mode: h.mode, win: !!h.win, foe: cleanName(h.foe), at: int(h.at, 0, 9e15, 0), delta: h.delta === null || h.delta === undefined ? null : int(h.delta, -500, 500, null), points: h.points === null || h.points === undefined ? null : int(h.points, 0, MAX_POINTS, null), turns: int(h.turns, 0, 999, 0), left: !!h.left }));
  const placed = int(x.placed, 0, PLACEMENTS, 0);
  return {
    v: 3,
    name: cleanName(x.name),
    points: placed >= PLACEMENTS ? int(x.points, 0, MAX_POINTS, f.hidden) : null,
    hidden: int(x.hidden, 0, MAX_POINTS, f.hidden),
    placed,
    wins: int(x.wins, 0, 1e6, 0),
    losses: int(x.losses, 0, 1e6, 0),
    streak: int(x.streak, -1e6, 1e6, 0),
    guard: !!x.guard,
    peak: x.peak === null || x.peak === undefined ? null : int(x.peak, 0, MAX_POINTS, null),
    trial: trialFrom(int(x.trial, 0, TRIALS, 0), x.v >= 3 ? TRIALS : x.v >= 2 ? TRIALS_V2 : TRIALS_V1),
    history,
  };
}

let cache = null;
export function profile() {
  if (!cache) {
    cache = sanitize(read(KEY));
    if (!cache.name) {
      cache.name = `그림자${1000 + Math.floor(Math.random() * 9000)}`;
      write(KEY, cache);
    }
  }
  return cache;
}
export function saveProfile(p) {
  cache = p;
  write(KEY, p);
  return p;
}
export function setName(n) {
  const c = cleanName(n);
  if (c) saveProfile({ ...profile(), name: c });
  return profile().name;
}
/** 상대에게 보내는 내 소개 */
export const card = () => {
  const p = profile();
  return { name: p.name, points: p.points, rating: p.points === null ? p.hidden : p.points };
};
/** 상대가 보낸 소개 (믿을 수 없는 값이라 다시 거른다) */
export function readCard(x) {
  if (!x || typeof x !== 'object') return null;
  const n = (v) => (Number.isFinite(v) ? clamp(Math.round(v), 0, MAX_POINTS) : null);
  return { name: cleanName(x.name) || '상대', points: n(x.points), rating: n(x.rating), uid: /^[A-Za-z0-9]{10,128}$/.test(x.uid) ? x.uid : null };
}

/** 사람을 못 만났을 때 AI 가 대신 나서는지: 배치 경기 중이거나 골드까지 */
export const botPlays = (p = profile()) => p.points === null || p.points < BOT_TOP;
/** AI 의 소개. 티어는 나와 같게 두어 이기고 질 때 비슷한 상대만큼 움직인다 */
export const botCard = () => ({ ...card(), name: 'AI 그림자', uid: null, bot: true });

/** 끝난 게임 기록. 경쟁전이면 점수도 움직이고 바뀐 내용을 돌려준다 */
export function record({ mode, win, foe = null, turns = 0, left = false, at = Date.now() }) {
  let p = profile();
  let change = null;
  if (mode === 'ranked') {
    const r = applyRanked(p, { win, foe: foe && foe.rating, left, bot: !!foe?.bot });
    p = r.state;
    change = r.change;
    write(PENDING, null);
  }
  p = addHistory(p, { mode, win, foe: mode === 'ai' ? '컴퓨터' : (foe && foe.name) || '상대', at, delta: change && !change.placing ? change.delta : null, points: change ? change.points : null, turns, left });
  saveProfile(p);
  return change;
}

/** 경쟁전 시작을 적어 둔다. 끝나기 전에 창을 닫으면 다음에 켤 때 패배로 처리한다 */
export const openRanked = (foe) => write(PENDING, { foe, at: Date.now() });
export function settleAbandoned() {
  const o = read(PENDING);
  if (!o || typeof o !== 'object') return null;
  write(PENDING, null);
  return record({ mode: 'ranked', win: false, foe: readCard(o.foe), left: true });
}
/** 시험용: 기억해 둔 값을 버리고 저장된 값을 다시 읽는다 */
export const reload = () => ((cache = null), profile());
