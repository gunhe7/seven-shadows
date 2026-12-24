// 단계 모드 시험: 1~9단계를 안내대로 두면 끝까지 가는지, 엉뚱한 수는 막는지, 구슬 17가지를 모두 써 보는지, 마지막 단계의 쉬운 컴퓨터가 정말 쉬운지.
// 실행: node tools/test-trial.mjs [판 수]
import assert from 'node:assert/strict';
import { STAGES, openStage, moveHint, freeTip } from '../src/trial.js';
import * as R from '../src/rules.js';
import * as Rank from '../src/rank.js';
import { createAI, observe, decide, pickRealBody, pickTraps } from '../src/ai.js';
import { getUnit, realsLost, hexDist, aliveUnits } from '../src/state.js';
import { CARD_DEFS, infoResult } from '../src/cards.js';

let passed = 0;
const test = (name, fn) => (fn(), passed++, console.log(`ok - ${name}`));

/** 안내가 바라는 행동을 실제 행동으로 바꾼다 */
function follow(s, st) {
  const w = st.want[0];
  const held = (type) => s.cards[0].hand.find((c) => !type || c.type === type).uid;
  switch (w.type) {
    case 'move': {
      const [r, c] = moveHint(s, st);
      return { type: 'move', unitId: w.unit, r, c };
    }
    case 'toss':
      return { type: 'toss', uid: held(st.hint) };
    case 'load':
      return { type: 'load', uid: held(w.card), slot: w.slot };
    case 'execute':
      return { type: 'execute', attacker: w.attacker, target: w.target };
    case 'activate':
      return { type: 'activate', params: structuredClone(st.hint || w.params) };
    default:
      return { type: w.type };
  }
}

const used = STAGES.map(() => new Set()); // 단계마다 실제로 쓴 구슬
STAGES.forEach((stage, k) => {
  if (stage.free) return;
  test(`${k + 1}단계 ${stage.name}: 안내대로 두면 끝난다`, () => {
    // 구슬을 되돌리는 자리는 무작위라 여러 번 해 본다
    for (let round = 0; round < 30; round++) {
      const { state: s, run } = openStage(k + 1);
      assert.equal(s.phase, 'play');
      let guard = 0;
      while (!run.done && s.phase !== 'over') {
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
        if (a.type === 'activate') used[k].add(s.armed.type);
        const res = R.applyAction(s, a);
        assert.ok(res.ok, `안내한 수가 안 됨: ${JSON.stringify(a)} ${res.error}`);
        run.advance(s);
        // 다음 안내가 바로 내 차례가 아니면 그 앞에 상대 차례가 있어야 하고, 대본은 넘어간 차례에만 쓴다
        if (st.foe) assert.equal(s.current, 1, `${st.label || st.todo}: 상대 차례로 넘어가지 않음`);
        else if (!run.done) assert.equal(s.current, 0, `${st.label || st.todo}: 차례가 먼저 넘어감`);
      }
      assert.equal(run.step, stage.steps.length);
      const wins = [2, 3, 6, 8, 9].includes(k + 1); // 마지막 본체까지 쓰러뜨리는 단계
      assert.equal(s.phase, wins ? 'over' : 'play');
      if (wins) assert.deepEqual([s.winner, realsLost(s, 1)], [0, 2]);
    }
  });
});

test('구슬 17가지를 모두 한 번씩 써 본다 (목록에 적은 구슬과 실제로 쓰는 구슬이 같다)', () => {
  STAGES.forEach((stage, k) => assert.deepEqual([...used[k]].sort(), [...(stage.orbs || [])].sort(), `${k + 1}단계`));
  assert.deepEqual(STAGES.flatMap((s) => s.orbs || []).sort(), Object.keys(CARD_DEFS).sort());
});

/** 안내대로 두며 할 일마다 look(판, 단계 번호)을 부른다. choose = 안내 대신 둘 수 */
function walk(n, look = () => {}, choose = {}) {
  const { state: s, run } = openStage(n);
  while (!run.done && s.phase !== 'over') {
    if (s.current === 1) {
      assert.ok(R.applyAction(s, run.foe(null, s)).ok);
      continue;
    }
    look(s, run.step);
    const a = choose[run.step]?.(s) || follow(s, run.now());
    assert.equal(run.refuse(a, s), '');
    const res = R.applyAction(s, a);
    assert.ok(res.ok, res.error);
    run.advance(s);
  }
  look(s, run.step);
  return s;
}

test('5단계: 연막 속의 본체를 스캔한 상대는 분신으로 보고, 나는 속았다는 것을 안다', () => {
  walk(5, (s, step) => {
    if (step !== 4) return;
    const e = s.log.findLast((x) => x.card === 'pinpoint' && x.type === 'scan');
    const ev = s.events.findLast((x) => x.type === 'scan');
    assert.equal(ev.player, 1);
    assert.equal(ev.result, 0); // 상대가 본 결과
    assert.ok(s.real[0].includes('A2')); // 사실은 본체
    assert.deepEqual(e.privates.map((p) => [p.player, p.kind]).sort(), [[0, 'veil'], [1, 'miss']]);
    assert.equal(e.privates.find((p) => p.player === 0).text, 'A2');
    assert.ok(!JSON.stringify(ev).includes('veil')); // 상대에게 가는 사건에는 흔적이 없다
  });
});

test('6단계: 네 단서가 차례로 후보를 좁혀 B2 하나만 남긴다', () => {
  const left = [];
  const seen = [];
  walk(6, (s) => {
    const infos = s.events.filter((e) => e.type === 'scan' && e.player === 0);
    if (infos.length === seen.length) return;
    // 판이 움직인 뒤에 다시 셈하지 않게, 결과가 나올 때마다 남은 후보를 적어 둔다
    seen.push(infos.at(-1));
    const before = left.at(-1) || aliveUnits(s, 1).map((u) => u.id);
    left.push(before.filter((id) => infoResult(s, 0, seen.at(-1).card, seen.at(-1).params, [id]) === seen.at(-1).result));
  });
  assert.deepEqual(left, [['B1', 'B2', 'B3', 'B4', 'B5'], ['B2', 'B3', 'B4'], ['B2', 'B3'], ['B2']]);
  // 메모로 X 를 적는 말은 그때 이미 후보가 아니다
  STAGES[5].steps.forEach((st, i) => Object.entries(st.memo || {}).forEach(([id, m]) => m === 1 && assert.ok(!left[Math.min(i, 4) - 1].includes(id), `${i}: ${id}`)));
  // 답이 나오는 비교면 무엇이든 받고, 답이 안 나오는 비교는 막는다
  for (const [a, b] of [['B3', 'B1'], ['B8', 'B2']]) assert.equal(walk(6, undefined, { 3: () => ({ type: 'activate', params: { a, b } }) }).winner, 0);
  const { run } = openStage(6);
  run.step = 3;
  assert.ok(run.refuse({ type: 'activate', params: { a: 'B2', b: 'B3' } }));
  assert.ok(run.refuse({ type: 'activate', params: { a: 'B1', b: 'B4' } }));
});

test('7단계: 표식이 치환을 알려 주고, 충격파로 어디에 보내든 장애물 뒤의 A2에는 닿지 못한다', () => {
  const cells = [];
  for (let r = 0; r < 9; r++) for (let c = 0; c < 9; c++) cells.push({ r, c });
  const { state, run } = openStage(7);
  const goal = getUnit(state, 'A2');
  assert.ok(run.picks('A3')); // 정해 두지 않은 때는 무엇이든 고를 수 있고, 정해 둔 때는 안내한 곳만
  run.step = 2;
  assert.ok(run.picks(undefined, '7,0') && !run.picks(undefined, '5,5'));
  run.step = 3;
  assert.ok(run.picks('A4', '6,7') && !run.picks('A3', '7,5'));
  let tried = 0;
  for (const p of cells.filter((x) => hexDist(x, goal) >= 4)) {
    let ok = true;
    const s = walk(7, (st, step) => {
      if (step === 1) {
        assert.equal(st.events.findLast((e) => e.type === 'swap').reveal.real, true);
        assert.ok(st.real[1].includes('B2'));
      }
      if (step === 3) assert.equal(st.barriers.length, 2);
      assert.ok(hexDist(getUnit(st, 'B3'), getUnit(st, 'A2')) >= 2, 'B3이 A2에 닿았다');
    }, { 1: (st) => (st.units.some((u) => u.alive && u.r === p.r && u.c === p.c) ? ((ok = false), null) : { type: 'activate', params: { unit: 'B3', ...p } }) });
    if (!ok) continue;
    tried++;
    assert.deepEqual([...s.real[0]].sort(), ['A3', 'A4']);
    assert.ok(!getUnit(s, 'A2').exposed);
  }
  assert.ok(tried > 40);
  const near = openStage(7).run;
  near.step = 1;
  assert.ok(near.refuse({ type: 'activate', params: { unit: 'B3', r: 5, c: 0 } }, state));
});

test('8단계: 움직인 말은 함정이 아니고, 상대가 내 함정을 처형하면 상대의 마지막 본체가 사라져 이긴다', () => {
  const s = walk(8, (st, step) => {
    if (step === 1) {
      assert.equal(st.events.findLast((e) => e.type === 'scan').result, 1);
      assert.ok(getUnit(st, 'B2').free && !getUnit(st, 'B3').free);
    }
  });
  const last = s.events.findLast((e) => e.type === 'execute');
  assert.deepEqual([last.player, last.role, last.lost, last.mineLeft], [1, 'trap', 'B5', 0]);
  assert.deepEqual([s.winner, s.winReason], [0, 'trap']);
  assert.equal(realsLost(s, 0), 0);
  // B3 하나만 들어오는 자리가 아니면 답이 나오지 않으므로 막는다
  const { state, run } = openStage(8);
  for (const p of [{ r: 2, c: 5 }, { r: 2, c: 2 }, { r: 8, c: 8 }]) assert.ok(run.refuse({ type: 'activate', params: p }, state));
  assert.equal(run.refuse({ type: 'activate', params: { r: 2, c: 4 } }, state) !== '', true);
});

test('9단계: 위장한 분신이 정밀 판별을 속이고, 보호막은 처형을 막고, 행군은 세 말을 한꺼번에 옮긴다', () => {
  walk(9, (s, step) => {
    if (step === 1) {
      const scan = s.events.findLast((e) => e.type === 'scan');
      assert.deepEqual([scan.player, scan.result], [1, 1]); // 분신을 본체로 봤다
      assert.equal(s.log.findLast((e) => e.type === 'scan').privates.find((p) => p.player === 0).kind, 'bait');
      assert.equal(getUnit(s, 'A1').alive, false);
      assert.equal(s.execLeft[1], 3);
    }
    if (step === 2) {
      // 보호막이 걸린 말은 맞닿아 있어도 처형할 수 없다
      const t = structuredClone(s);
      [t.current, t.turn, t.executedThisTurn] = [1, s.turn - 1, false];
      assert.equal(R.applyAction(t, { type: 'execute', attacker: 'B1', target: 'A2' }).ok, false);
      assert.equal(hexDist(getUnit(s, 'B1'), getUnit(s, 'A2')), 1);
      assert.ok(getUnit(s, 'A2').alive);
    }
    if (step === 3) assert.equal(s.ap, 2);
  });
  // 안내한 곳만 고를 수 있고, 에워싸지 않는 행군은 까닭을 알려 주며 막는다
  const m = openStage(9).run;
  m.step = 2;
  assert.ok(m.picks('A4') && !m.picks('A3', '8,8'));
  const st = openStage(9).state;
  [getUnit(st, 'B1').r, getUnit(st, 'B1').c] = [6, 4];
  assert.ok(m.refuse({ type: 'activate', params: { moves: [{ id: 'A2', r: 8, c: 4 }] } }, st));
  assert.equal(m.refuse({ type: 'activate', params: { moves: [{ id: 'A5', r: 6, c: 5 }, { id: 'A4', r: 7, c: 3 }, { id: 'A2', r: 8, c: 5 }] } }, st), '');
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
    // 뽑기는 AP 1, 끼우기는 AP 2: 뽑은 차례에는 끼울 수 없고, 남은 AP로 말을 옮긴 뒤 다음 차례에 끼운다
    const load = { type: 'load', uid: s.cards[0].hand.at(-1).uid, slot: 5 };
    const foe = () => {
      while (s.current === 1) assert.ok(R.applyAction(s, run.foe(null, s)).ok);
    };
    assert.deepEqual([s.current, s.ap, R.canLoad(s)], [0, 1, false]);
    assert.equal(R.applyAction(s, load).ok, false);
    assert.ok(R.applyAction(s, follow(s, run.now())).ok), run.advance(s), foe();
    assert.equal(s.ap, 2);
    assert.ok(R.applyAction(s, load).ok), run.advance(s), foe();
    assert.equal(s.armed.type, 'scan');
  }
});

test('깬 단계 저장: 차례대로만 오르고, 다 깨야 열린다. 예전에 여섯 단계나 여덟 단계를 다 깬 사람은 계속 열려 있다', () => {
  assert.equal(STAGES.length, Rank.TRIALS);
  assert.equal(Rank.unlocked(), false);
  assert.deepEqual(Rank.clearTrial(3), { first: false, opened: false });
  for (let n = 1; n <= Rank.TRIALS; n++) assert.deepEqual(Rank.clearTrial(n), { first: true, opened: n === Rank.TRIALS });
  assert.ok(Rank.unlocked());
  assert.deepEqual(Rank.clearTrial(2), { first: false, opened: false });
  assert.equal(Rank.profile().trial, Rank.TRIALS);
  for (const [bad, want] of [[-3, 0], [99, Rank.TRIALS], ['x', 0], [undefined, 0], [2.4, 2], [5, 5], [6, Rank.TRIALS]]) assert.equal(Rank.sanitize({ trial: bad }).trial, want);
  for (const n of [6, 7]) assert.equal(Rank.sanitize({ v: 2, trial: n }).trial, n); // 여덟 가운데 여섯, 일곱
  assert.equal(Rank.sanitize({ v: 2, trial: 8 }).trial, Rank.TRIALS); // 여덟 단계를 다 깼던 사람
  for (const n of [6, 8, 9]) assert.equal(Rank.sanitize({ v: 3, trial: n }).trial, n); // 새 기록은 열 가운데 그만큼
  assert.deepEqual([[6, 6], [8, 8], [8, 10], [7, 8]].map(([n, of]) => Rank.trialFrom(n, of)), [Rank.TRIALS, Rank.TRIALS, 8, 7]);
  assert.equal(Rank.sanitize(Rank.sanitize({ v: 2, trial: 8 })).trial, Rank.TRIALS);
  assert.equal(Rank.sanitize(Rank.sanitize({ trial: 6 })).trial, Rank.TRIALS);
});

/** 마지막 단계 한 판: 보통 컴퓨터(P1, 처음 하는 사람을 대신한다)와 쉬운 컴퓨터(P2) */
function duel(mine) {
  const { state: s, run } = openStage(STAGES.length);
  const ais = [createAI(0), createAI(1)];
  for (const p of [0, 1]) R.assignReal(s, p, pickRealBody(s, p)), assert.ok(R.assignTrap(s, p, pickTraps(s, p)).ok);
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
test('실전: 말 8개씩, 쉬운 컴퓨터는 보통 컴퓨터에게 대부분 진다', () => {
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
