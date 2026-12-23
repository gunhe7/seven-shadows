// 헤드리스 AI vs AI 시뮬레이션 - 규칙/AI 회귀 확인 및 밸런스 측정용
// 사용: node tools/simulate.mjs [게임 수]
import { createGame } from '../src/state.js';
import { DECK_SIZE, CONFIG } from '../src/config.js';
import * as R from '../src/rules.js';
import { createAI, observe, decide, pickRealBody, pickTraps } from '../src/ai.js';

const games = Number(process.argv[2] || 300);
const stats = {
  wins: [0, 0], assassination: 0, chances: 0, trap: 0, struck: { real: 0, clone: 0, trap: 0 }, trapMoved: 0, stalls: 0, invalid: 0, turns: 0, candErrors: 0, handErrors: 0,
  fired: 0, fizzled: 0, actions: {},
};

for (let g = 0; g < games; g++) {
  const s = createGame('ai');
  const ais = [createAI(0), createAI(1)];
  R.assignReal(s, 0, pickRealBody(s, 0));
  R.assignReal(s, 1, pickRealBody(s, 1));
  for (const p of [0, 1]) R.assignTrap(s, p, pickTraps(s, p));
  const where = (id) => ((u) => `${u.r},${u.c}`)(s.units.find((u) => u.id === id));
  const spots = s.trap.flat().map((id) => [id, where(id)]);
  R.startGame(s);
  let cursor = 0;
  const flush = () => {
    for (const ev of s.events.slice(cursor)) {
      ais.forEach((ai) => observe(ai, s, ev));
      if (ev.type === 'card' || ev.type === 'scan' || ev.type === 'swap') stats.fired++;
      if (ev.fizzle) stats.fizzled++;
      if (ev.type === 'execute') stats.struck[ev.role]++;
    }
    // 불변식: 가설 집합에는 항상 실제 본체 조합이 포함되어야 한다
    ais.forEach((ai) => {
      const is = (a, b) => [...a].sort().join('|') === [...b].sort().join('|');
      if (s.phase === 'play' && !ai.hyps.some((h) => is(h.r, s.real[ai.opp]) && is(h.t, s.trap[ai.opp]))) {
        stats.candErrors++;
        if (stats.candErrors < 4) console.log('CAND ERROR', s.events.slice(cursor).map((e) => e.type).join(','));
      }
    });
    cursor = s.events.length;
    // 불변식: 함정은 끝까지 제자리다
    for (const [id, at] of spots) if (where(id) !== at) stats.trapMoved++;
    // 원판 카드는 계속 남고, 교체로 상대 카드가 내 손패로 올 수 있으므로 양측 합계로 보존 검사
    const all = [...s.wheel.filter(Boolean).map((x) => x.card.uid)];
    s.cards.forEach((pc) => {
      if (pc.hand.length > CONFIG.HAND_MAX) stats.handErrors++;
      all.push(...[...pc.hand, ...pc.deck, ...pc.discard].map((c) => c.uid));
    });
    if (all.length !== DECK_SIZE * 2 + CONFIG.START_RANDOM_CARDS || new Set(all).size !== all.length) stats.handErrors++;
    if (s.armed && s.wheel[0]?.card !== s.armed) stats.handErrors++;
  };
  flush();
  let steps = 0;
  while (s.phase !== 'over' && steps++ < 4000) {
    const a = decide(ais[s.current], s);
    const label =
      a.type === 'load' ? 'load' : a.type === 'activate' ? `use:${s.armed?.type}` : a.type;
    stats.actions[label] = (stats.actions[label] || 0) + 1;
    const res = R.applyAction(s, a);
    if (!res.ok) {
      stats.invalid++;
      if (stats.invalid < 5) console.log('INVALID', a, res.error);
      R.applyAction(s, { type: 'end' });
    }
    flush();
  }
  if (s.phase !== 'over') { stats.stalls++; continue; }
  stats.wins[s.winner]++;
  stats.blueWins = (stats.blueWins || 0) + (s.winner === s.blue ? 1 : 0);
  stats[s.winReason]++;
  stats.turns += s.turn;
}
stats.avgTurns = (stats.turns / Math.max(1, games - stats.stalls)).toFixed(1);
console.log(stats);
