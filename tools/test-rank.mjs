// 경쟁전 점수 계산 시험: node tools/test-rank.mjs
import assert from 'node:assert/strict';

// localStorage 흉내
const mem = new Map();
globalThis.localStorage = { getItem: (k) => mem.get(k) ?? null, setItem: (k, v) => mem.set(k, String(v)), removeItem: (k) => mem.delete(k) };
const R = await import('../src/rank.js');

let n = 0;
const test = (name, fn) => {
  fn();
  n++;
  console.log(`통과: ${name}`);
};
const at = (points, extra = {}) => ({ ...R.fresh(), placed: 5, points, hidden: points, peak: points, ...extra });

test('점수 -> 티어 표시', () => {
  const L = (p) => `${R.rankOf(p).label} ${R.rankOf(p).pct}%`;
  assert.equal(L(0), '브론즈 5 0%');
  assert.equal(L(99), '브론즈 5 99%');
  assert.equal(L(100), '브론즈 4 0%');
  assert.equal(L(499), '브론즈 1 99%');
  assert.equal(L(500), '실버 5 0%');
  assert.equal(L(1242), '골드 3 42%');
  assert.equal(L(3499), '그랜드마스터 1 99%');
  assert.equal(L(3500), '챔피언 5 0%');
  assert.equal(L(4000), '챔피언 1 100%');
  assert.equal(L(99999), '챔피언 1 100%');
  assert.equal(R.rankOf(null).label, '배치 전');
  assert.deepEqual(R.TIERS.map((t) => t.name), ['브론즈', '실버', '골드', '플래티넘', '다이아', '마스터', '그랜드마스터', '챔피언']);
});

test('비슷한 상대: 이기면 +23, 지면 -23', () => {
  assert.equal(R.applyRanked(at(1250), { win: true, foe: 1250 }).change.delta, 23);
  assert.equal(R.applyRanked(at(1250), { win: false, foe: 1250 }).change.delta, -23);
});

test('강한 상대를 이기면 더 오르고, 약한 상대를 이기면 덜 오른다', () => {
  const up = R.applyRanked(at(1250), { win: true, foe: 1700 }).change;
  const down = R.applyRanked(at(1250), { win: true, foe: 800 }).change;
  assert.ok(up.delta > 23 && up.tags.includes('강한 상대'));
  assert.ok(down.delta < 23 && down.delta >= 8);
});

test('3연승부터 덤이 붙고 10을 넘지 않는다', () => {
  let s = at(1000);
  const d = [];
  for (let i = 0; i < 9; i++) {
    const r = R.applyRanked(s, { win: true, foe: s.points });
    d.push(r.change.delta);
    s = r.state;
  }
  assert.deepEqual(d, [23, 23, 27, 29, 31, 33, 33, 33, 33]);
});

test('강등 보호: 첫 번째는 0% 에서 멈추고 두 번째에 내려간다', () => {
  const a = R.applyRanked(at(1210), { win: false, foe: 1210 });
  assert.equal(a.state.points, 1200);
  assert.ok(a.change.guarded && !a.change.demoted && a.change.delta === -10);
  const b = R.applyRanked(a.state, { win: false, foe: 1200 });
  assert.equal(b.state.points, 1177);
  assert.ok(b.change.demoted && !b.change.guarded);
  // 이기면 보호가 다시 채워진다
  const c = R.applyRanked(a.state, { win: true, foe: 1200 });
  assert.equal(c.state.guard, false);
});

test('승급과 티어 승급을 알린다', () => {
  const a = R.applyRanked(at(1290), { win: true, foe: 1290 }).change;
  assert.ok(a.promoted && !a.tierUp);
  const b = R.applyRanked(at(1490), { win: true, foe: 1490 }).change;
  assert.ok(b.promoted && b.tierUp && b.after.label === '플래티넘 5');
});

test('바닥과 천장을 벗어나지 않는다', () => {
  let s = at(5);
  for (let i = 0; i < 5; i++) s = R.applyRanked(s, { win: false, foe: 0 }).state;
  assert.equal(s.points, 0);
  s = at(3990);
  for (let i = 0; i < 5; i++) s = R.applyRanked(s, { win: true, foe: 4000 }).state;
  assert.equal(s.points, 4000);
  const r = R.applyRanked(s, { win: false, foe: 4000 });
  assert.equal(r.change.after.label, '챔피언 1');
});

test('배치 5판: 전승 / 전패 / 반반', () => {
  const run = (res) => {
    let s = R.fresh();
    for (const w of res) {
      assert.equal(s.points, null);
      s = R.applyRanked(s, { win: w, foe: 1250 }).state;
    }
    return R.rankOf(s.points);
  };
  const all = run([true, true, true, true, true]);
  const none = run([false, false, false, false, false]);
  const half = run([true, false, true, false, true]);
  console.log(`   전승 ${all.label}, 반반 ${half.label}, 전패 ${none.label}`);
  assert.ok(all.tier === 3 && none.tier === 1 && half.tier === 2);
});

test('AI 상대: 배치 중이거나 골드까지만 나서고, AI 만 이겨서는 골드까지만 배치된다', () => {
  assert.ok(R.botPlays(R.fresh()) && R.botPlays({ ...R.fresh(), placed: 3, hidden: 1700 }));
  for (const [p, want] of [[0, true], [1000, true], [1499, true], [1500, false], [2600, false], [4000, false]]) assert.equal(R.botPlays(at(p)), want, String(p));
  let s = R.fresh();
  for (let i = 0; i < 5; i++) s = R.applyRanked(s, { win: true, foe: s.hidden, bot: true }).state;
  assert.equal(R.rankOf(s.points).label, '골드 1');
  assert.equal(s.points, 1499);
  // 사람을 이겨 이미 더 높으면 AI 를 이겨도 깎이지 않고, 지면 똑같이 내려간다
  const high = { ...R.fresh(), placed: 3, hidden: 1700 };
  assert.equal(R.applyRanked(high, { win: true, foe: 1700, bot: true }).state.hidden, 1700);
  assert.equal(R.applyRanked(high, { win: false, foe: 1700, bot: true }).state.hidden, 1585);
  // 배치 뒤에는 사람과 똑같이 움직인다
  for (const win of [true, false]) assert.deepEqual(R.applyRanked(at(1250), { win, foe: 1250, bot: true }), R.applyRanked(at(1250), { win, foe: 1250 }));
  // 상대가 보낸 소개로는 AI 인 척할 수 없다
  assert.equal(R.readCard({ name: 'x', bot: true }).bot, undefined);
});

test('실력이 다른 사람들이 오래 두면 실력 순서대로 갈린다', () => {
  let seed = 7;
  const rnd = () => ((seed = (seed * 1103515245 + 12345) % 2147483648) / 2147483648);
  const skill = [400, 900, 1400, 1900, 2400, 2900];
  const ps = skill.map(() => R.fresh());
  for (let g = 0; g < 3000; g++) {
    const i = Math.floor(rnd() * 6);
    const j = Math.min(5, Math.max(0, i + (rnd() < 0.5 ? -1 : 1)));
    if (i === j) continue;
    const w = rnd() < R.expected(skill[i], skill[j]);
    const [ri, rj] = [i, j].map((k) => ps[k].points ?? ps[k].hidden);
    ps[i] = R.applyRanked(ps[i], { win: w, foe: rj }).state;
    ps[j] = R.applyRanked(ps[j], { win: !w, foe: ri }).state;
  }
  const pts = ps.map((p) => p.points);
  console.log(`   ${ps.map((p) => R.rankOf(p.points).label).join(' < ')}`);
  for (let i = 1; i < 6; i++) assert.ok(pts[i] > pts[i - 1], pts.join(','));
});

test('기록 저장, 중도 이탈 처리, 망가진 저장값', () => {
  mem.clear();
  R.reload();
  R.record({ mode: 'ai', win: true, turns: 12 });
  assert.equal(R.profile().wins, 0); // 컴퓨터 대전은 경쟁전 승패에 넣지 않는다
  assert.equal(R.profile().history[0].foe, '컴퓨터');
  const foe = R.readCard({ name: '<b>상대\u2603</b>', points: 1300, rating: 1300 });
  assert.equal(foe.name, 'b상대b');
  R.openRanked(foe);
  R.reload();
  const c = R.settleAbandoned();
  assert.ok(c && !c.win && c.placing && c.placed === 1);
  assert.equal(R.settleAbandoned(), null); // 두 번 깎이지 않는다
  assert.equal(R.profile().losses, 1);
  assert.equal(R.profile().history.length, 2);
  for (let i = 0; i < 30; i++) R.record({ mode: 'match', win: i % 2 === 0, foe });
  assert.equal(R.profile().history.length, 20);
  mem.set('shadows-profile', '{"points":"x","placed":99,"history":[null,{"mode":"zz"}],"name":"\\u0000"}');
  const p = R.reload();
  assert.ok(p.placed === 5 && Number.isFinite(p.points) && p.history.length === 0 && p.name.startsWith('그림자'));
  mem.set('shadows-profile', '{깨짐');
  assert.equal(R.reload().placed, 0);
  assert.equal(R.setName('  가나다라마바사아자차카  '), '가나다라마바사아자차');
  assert.equal(R.setName('!!'), '가나다라마바사아자차');
});

console.log(`시험 ${n}개 모두 통과`);
