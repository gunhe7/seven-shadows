// 단계 모드 시험: 1~5단계를 안내대로 두면 끝까지 가는지, 엉뚱한 수는 막는지, 6단계의 쉬운 컴퓨터가 정말 쉬운지.
// 실행: node tools/test-trial.mjs [판 수]
import assert from 'node:assert/strict';
import { STAGES, openStage, moveHint, freeTip } from '../src/trial.js';
import * as R from '../src/rules.js';
import * as Rank from '../src/rank.js';
import { createAI, observe, decide, pickRealBody } from '../src/ai.js';
import { getUnit, realsLost } from '../src/state.js';

let passed = 0;
const test = (name, fn) => (fn(), passed++, console.log(`ok - ${name}`));

/** 안내가 바라는 행동을 실제 행동으로 바꾼다 */
function follow(s, st) {
  const w = st.want[0];
  const held = (type) => s.cards[0].hand.find((c) => !type || c.type === type).uid;
  switch (w.type) {
    case 'move': {
      const [r, c] = moveHint(s, w);
      return { type: 'move', unitId: w.unit, r, c };
    }
    case 'toss':
      return { type: 'toss', uid: held(st.hint) };
    case 'load':
      return { type: 'load', uid: held(w.card), slot: w.slot };
    case 'execute':
      return { type: 'execute', attacker: w.attacker, target: w.target };
    case 'activate':
      return { type: 'activate', params: w.params ? { ...w.params } : Array.isArray(st.hint) ? { ids: [...st.hint] } : { a: 'A1', b: 'A2', real: true } };
    default:
      return { type: w.type };
  }
}

STAGES.forEach((stage, k) => {
  if (stage.free) return;
  test(`${k + 1}단계 ${stage.name}: 안내대로 두면 끝난다`, () => {
    // 구슬을 되돌리는 자리는 무작위라 여러 번 해 본다
    for (let round = 0; round < 30; round++) {
      const { state: s, run } = openStage(k + 1);
      assert.equal(s.phase, 'play');
      let guard = 0;
      while (!run.done) {
        assert.ok(guard++ < 60, '끝나지 않음');
        assert.equal(s.phase, 'play');
        if (s.current === 1) {
          const a = run.foe(null, s);
          const res = R.applyAction(s, a);
          assert.ok(res.ok, `상대 대본이 막힘: ${JSON.stringify(a)} ${res.error}`);
          continue;
        }
        const st = run.now();
        assert.ok(st.todo && st.why && (st.label || st.same), '안내 글이 비었음');
        // 다른 수는 받지 않는다
        for (const a of [{ type: 'skip' }, { type: 'move', unitId: 'A3', r: 8, c: 8 }, ...(st.want[0].type === 'end' ? [] : [{ type: 'end' }])]) assert.ok(run.refuse(a, s), `막지 못한 수: ${JSON.stringify(a)}`);
        const a = follow(s, st);
        assert.equal(run.refuse(a, s), '', `안내한 수를 막음: ${JSON.stringify(a)}`);
        const res = R.applyAction(s, a);
        assert.ok(res.ok, `안내한 수가 안 됨: ${JSON.stringify(a)} ${res.error}`);
        run.advance(s);
        // 다음 안내가 바로 내 차례가 아니면 그 앞에 상대 차례가 있어야 하고, 대본은 넘어간 차례에만 쓴다
        if (st.foe) assert.equal(s.current, 1, `${st.label || st.todo}: 상대 차례로 넘어가지 않음`);
        else if (!run.done) assert.equal(s.current, 0, `${st.label || st.todo}: 차례가 먼저 넘어감`);
      }
      const wins = [2, 3].includes(k + 1); // 마지막 본체까지 처형하는 단계
      assert.equal(s.phase, wins ? 'over' : 'play');
      if (wins) assert.deepEqual([s.winner, realsLost(s, 1)], [0, 2]);
    }
  });
});

test('5단계: 상대가 분신을 처형하고 내 본체는 그대로다', () => {
  const { state: s, run } = openStage(5);
  R.applyAction(s, follow(s, run.now())), run.advance(s);
  assert.deepEqual([...s.real[0]].sort(), ['A2', 'A3']);
  assert.ok(!getUnit(s, 'A1').exposed);
  R.applyAction(s, { type: 'end' }), run.advance(s);
  while (s.current === 1) assert.ok(R.applyAction(s, run.foe(null, s)).ok);
  assert.equal(getUnit(s, 'A1').alive, false);
  assert.equal(realsLost(s, 0), 0);
  assert.equal(s.execLeft[1], 3);
  assert.equal(s.armed.type, 'smoke');
});

test('4단계: 가득 찬 보유 구슬에서 하나를 버리면 스캔을 뽑고, 다음 내 차례에 12시로 온다', () => {
  for (let i = 0; i < 6; i++) {
    const { state: s, run } = openStage(4);
    assert.equal(s.cards[0].hand.length, 6);
    assert.equal(R.canDraw(s), false);
    assert.ok(R.applyAction(s, { type: 'toss', uid: s.cards[0].hand[i].uid }).ok), run.advance(s); // 무엇을 버려도 된다
    assert.ok(R.applyAction(s, { type: 'draw' }).ok), run.advance(s);
    assert.equal(s.cards[0].hand.at(-1).type, 'scan');
  }
});

test('깬 단계 저장: 차례대로만 오르고, 여섯을 다 깨야 열린다', () => {
  assert.equal(STAGES.length, Rank.TRIALS);
  assert.equal(Rank.unlocked(), false);
  assert.deepEqual(Rank.clearTrial(3), { first: false, opened: false });
  for (let n = 1; n <= Rank.TRIALS; n++) assert.deepEqual(Rank.clearTrial(n), { first: true, opened: n === Rank.TRIALS });
  assert.ok(Rank.unlocked());
  assert.deepEqual(Rank.clearTrial(2), { first: false, opened: false });
  assert.equal(Rank.profile().trial, Rank.TRIALS);
  for (const [bad, want] of [[-3, 0], [99, Rank.TRIALS], ['x', 0], [undefined, 0], [2.4, 2]]) assert.equal(Rank.sanitize({ trial: bad }).trial, want);
});

/** 6단계 한 판: 보통 컴퓨터(P1, 처음 하는 사람을 대신한다)와 쉬운 컴퓨터(P2) */
function duel(mine) {
  const { state: s, run } = openStage(6);
  const ais = [createAI(0), createAI(1)];
  for (const p of [0, 1]) R.assignReal(s, p, pickRealBody(s, p));
  R.startGame(s);
  let seen = 0;
  const flush = () => {
    for (; seen < s.events.length; seen++) for (const ai of ais) observe(ai, s, s.events[seen]);
  };
  flush();
  for (let i = 0; i < 3000 && s.phase !== 'over'; i++) {
    const [title, text] = freeTip(s);
    assert.ok(title && text !== undefined);
    const a = s.current ? run.foe(ais[1], s) : mine(ais[0], s);
    if (!R.applyAction(s, a).ok) assert.ok(R.applyAction(s, { type: 'end' }).ok, `막힌 수: ${JSON.stringify(a)}`);
    flush();
  }
  return s;
}
test('6단계: 말 8개씩, 쉬운 컴퓨터는 보통 컴퓨터에게 대부분 진다', () => {
  const games = Number(process.argv[2]) || 60;
  let win = 0;
  let turns = 0;
  for (let i = 0; i < games; i++) {
    const s = duel(decide);
    assert.equal(s.units.length, 16);
    assert.equal(s.phase, 'over');
    win += s.winner === 0;
    turns += s.turn;
  }
  console.log(`   ${games}판 중 ${win}승 (${Math.round((win / games) * 100)}%), 평균 ${Math.round(turns / games)}턴`);
  assert.ok(win / games >= 0.8, '쉬운 컴퓨터가 너무 강함');
});

console.log(`\n${passed}개 통과`);
