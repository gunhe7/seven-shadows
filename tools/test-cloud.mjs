// 서버 저장 시험.
//   node tools/test-cloud.mjs         내 PC 안의 시험용 서버(fake-firebase.mjs)에서 규칙 파일을 그대로 실행한다
//   node tools/test-cloud.mjs --real  src/cloud-config.js 의 진짜 Firebase 에서 시험 계정으로 확인한다 (약 1분). --friends 를 더하면 고유 코드와 친구까지만, --ai 를 더하면 AI 와 둔 경쟁전까지만
import assert from 'node:assert/strict';
import { Worker, isMainThread, parentPort, workerData } from 'node:worker_threads';
import { fileURLToPath } from 'node:url';

if (!isMainThread) {
  // -- 기기 하나: 자기만의 localStorage 와 모듈을 가진다 --
  const mem = new Map();
  globalThis.localStorage = { getItem: (k) => mem.get(k) ?? null, setItem: (k, v) => mem.set(k, String(v)), removeItem: (k) => mem.delete(k) };
  const Rank = await import('../src/rank.js');
  const Cloud = await import('../src/cloud.js');
  Cloud.configure(workerData);
  const HOST = { auth: 'https://identitytoolkit.googleapis.com/v1', token: 'https://securetoken.googleapis.com/v1', db: 'https://firestore.googleapis.com/v1', ...workerData.hosts };
  const root = `projects/${workerData.project}/databases/(default)/documents`;
  const bearer = async () => {
    const r = await fetch(`${HOST.token}/token?key=${workerData.key}`, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ grant_type: 'refresh_token', refresh_token: Cloud.account().refresh }) });
    return `Bearer ${(await r.json()).id_token}`;
  };
  const ops = {
    profile: () => Rank.profile(),
    setProfile: (p) => Rank.saveProfile(Rank.sanitize(p)),
    uid: () => Cloud.account()?.uid,
    account: () => Cloud.account(),
    /** 아이디 없이 하던 사람: 무작위 값으로 연 계정만 있다. 진짜 서버에서도 쓰고 지울 수 있게 아이디는 만들지 않는다 */
    guest: async () => {
      const code = Array.from(crypto.getRandomValues(new Uint8Array(16)), (b) => 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'[b % 32]).join('');
      const sha = async (s) => Buffer.from(await crypto.subtle.digest('SHA-256', new TextEncoder().encode(s))).toString('hex');
      const r = await (await fetch(`${HOST.auth}/accounts:signUp?key=${workerData.key}`, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ email: `${(await sha(`shadows-id:${code}`)).slice(0, 24)}@players.shadows.invalid`, password: (await sha(`shadows-key:${code}`)).slice(0, 48), returnSecureToken: true }) })).json();
      mem.set('shadows-account', JSON.stringify({ uid: r.localId, code, refresh: r.refreshToken }));
    },
    /** 다른 기기의 계정을 그대로 옮겨 온다 */
    be: (a) => void mem.set('shadows-account', JSON.stringify(a)),
    name: (n) => Rank.setName(n),
    record: (r) => Rank.record(r),
    /** 규칙을 어기는 요청을 그대로 보내 본다. 응답 번호를 돌려준다 */
    raw: async (writes) => (await fetch(`${HOST.db}/${root}:commit`, { method: 'POST', headers: { 'Content-Type': 'application/json', Authorization: await bearer() }, body: JSON.stringify({ writes: writes.map((w) => (w.delete ? { delete: `${root}/${w.delete}` } : { ...w, update: { ...w.update, name: `${root}/${w.update.name}` } })) }) })).status,
    /** 남의 친구 목록을 물어본다 */
    snoop: async (uid) => (await fetch(`${HOST.db}/${root}:runQuery`, { method: 'POST', headers: { 'Content-Type': 'application/json', Authorization: await bearer() }, body: JSON.stringify({ structuredQuery: { from: [{ collectionId: 'links' }], where: { fieldFilter: { field: { fieldPath: 'who' }, op: 'ARRAY_CONTAINS', value: { stringValue: uid } } }, limit: 5 } }) })).status,
    peek: async (path) => (await fetch(`${HOST.db}/${root}/${path}`, { headers: { Authorization: await bearer() } })).status,
    wipe: () => mem.clear(),
    /** 시험이 끝난 계정을 지운다 */
    bye: async () => (await fetch(`${HOST.auth}/accounts:delete?key=${workerData.key}`, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ idToken: (await bearer()).slice(7) }) })).status,
    memory: () => [...mem],
  };
  for (const k of ['save', 'rename', 'start', 'signIn', 'signUp', 'signOut', 'findId', 'prepare', 'open', 'openBot', 'confirm', 'drop', 'finish', 'myTag', 'findByTag', 'links', 'askLink', 'acceptLink', 'cutLink']) ops[k] = Cloud[k];
  parentPort.on('message', async ({ id, op, args }) => {
    try {
      parentPort.postMessage({ id, value: await ops[op](...args) });
    } catch (e) {
      parentPort.postMessage({ id, error: { type: e.type || 'crash', message: e.stack } });
    }
  });
  parentPort.postMessage({ ready: true });
} else {
  const real = process.argv.includes('--real');
  let F = null;
  let cloud;
  if (real) {
    cloud = (await import('../src/cloud-config.js')).CLOUD;
    if (!cloud) throw new Error('src/cloud-config.js 에 프로젝트가 아직 없습니다');
    cloud = { ...cloud, pace: 400 };
  } else {
    F = await (await import('./fake-firebase.mjs')).startFake();
    cloud = { ...F.cloud, silence: 300, pace: 60 };
  }
  const devices = [];
  const device = () =>
    new Promise((done) => {
      const w = new Worker(fileURLToPath(import.meta.url), { workerData: cloud });
      devices.push(w);
      let n = 0;
      const wants = new Map();
      w.on('message', (m) => {
        if (m.ready) return done(new Proxy({}, { get: (_, op) => (op === 'then' ? undefined : (...args) => new Promise((ok, no) => (wants.set(++n, [ok, no]), w.postMessage({ id: n, op, args })))) }));
        const [ok, no] = wants.get(m.id);
        wants.delete(m.id);
        if (m.error) no(Object.assign(new Error(`${m.error.type}: ${m.error.message}`), { type: m.error.type }));
        else ok(m.value);
      });
      w.on('error', (e) => console.error(e));
    });
  let n = 0;
  const test = async (name, fn) => {
    const t = Date.now();
    try {
      await fn();
    } catch (e) {
      console.error(`실패: ${name}\n`, e, F?.log.slice(-5) ?? '');
      if (real) await Promise.allSettled([A.bye(), B.bye()]); // 시험 계정을 남기지 않는다
      process.exit(1);
    }
    n++;
    console.log(`통과: ${name} (${Date.now() - t}ms)`);
  };
  const type = (t) => (e) => (assert.equal(e.type, t, e.message), true);
  const S = (v) => ({ stringValue: v });
  const I = (v) => ({ integerValue: String(v) });
  const NIL = { nullValue: null };
  const up = (name, fields, now = [], isNew = false) => ({ update: { name, fields }, ...(isNew ? {} : { updateMask: { fieldPaths: Object.keys(fields) } }), ...(now.length ? { updateTransforms: now.map((fieldPath) => ({ fieldPath, setToServerValue: 'REQUEST_TIME' })) } : {}) });
  const refused = async (p, what) => assert.equal(await p, 403, `받아들여지면 안 되는 요청: ${what}`);

  const [A, B] = await Promise.all([device(), device()]);
  await A.name('방장');
  await B.name('손님');
  await Promise.all([A.guest(), B.guest()]);
  /** 경기를 열고 둘 다 들어간다 */
  const begin = async (a = A, b = B) => {
    await Promise.all([a.prepare(), b.prepare()]);
    const { id, foe } = await a.open(await b.uid());
    const { foe: back } = await b.confirm(id, await a.uid());
    return { id, foe, back };
  };
  /** 한 판. 화면이 하는 것처럼 먼저 기기에 적고 서버에 올린다 */
  const play = async (aWins) => {
    const m = await begin();
    await A.record({ mode: 'ranked', win: aWins, foe: m.foe });
    await B.record({ mode: 'ranked', win: !aWins, foe: m.back });
    const seen = await Promise.all([A.profile(), B.profile()]);
    const how = await Promise.all([A.finish(aWins), B.finish(!aWins)]);
    assert.deepEqual(how, ['done', 'done']);
    const now = await Promise.all([A.profile(), B.profile()]);
    assert.deepEqual(now, seen, '화면에 먼저 보여 준 점수와 서버의 점수가 같아야 한다');
    return now;
  };

  await test('이름과 전적 저장, 같은 계정을 쓰는 다른 기기', async () => {
    await A.record({ mode: 'ai', win: true, turns: 12 });
    await A.save();
    await B.save();
    const C = await device();
    await C.name('새기기');
    await C.be(await A.account());
    await C.start();
    const p = await C.profile();
    assert.equal(p.name, '방장');
    assert.equal(p.history.length, 1);
    assert.equal(await C.uid(), await A.uid());
  });

  if (F)
    await test('켤 때 인터넷이 없었으면 지어낸 이름은 올리지 않고, 바꾼 이름만 올린다', async () => {
      const named = async () => F.docs.get(`players/${await A.uid()}`).name;
      const [C, D] = await Promise.all([device(), device()]);
      for (const x of [C, D]) await x.be(await A.account());
      F.offline(true);
      await assert.rejects(C.start(), type('offline'));
      assert.match((await C.profile()).name, /^그림자\d{4}$/);
      await D.name('바꾼이');
      await assert.rejects(D.rename(), type('offline'));
      F.offline(false);
      await C.record({ mode: 'ai', win: true, turns: 3, at: 1735600000001 });
      await C.save();
      assert.deepEqual([await named(), (await C.profile()).name], ['방장', '방장']);
      await D.save();
      assert.deepEqual([await named(), (await D.profile()).name], ['바꾼이', '바꾼이']);
      await D.name('방장');
      await D.rename();
      assert.equal(await named(), '방장');
    });

  if (F)
    await test('SHADOW 아이디: 가입, 로그인, 로그아웃, 옛 기록에 아이디 붙이기', async () => {
      const [X, Y, G, H] = await Promise.all([device(), device(), device(), device()]);
      // 로그인하지 않으면 서버에 아무것도 만들지 않는다
      await X.name('새사람');
      await X.record({ mode: 'ai', win: true, turns: 9 });
      const users = F.users.size;
      assert.equal(await X.start(), null);
      await X.save();
      assert.equal(F.users.size, users);
      await assert.rejects(X.prepare(), type('nobody'));
      await assert.rejects(X.signUp('ab', 'password-1'), type('id'));
      await X.signUp('New_One', 'password-1');
      assert.equal((await X.account()).id, 'new_one');
      assert.equal((await X.profile()).name, '새사람');
      assert.match(await X.myTag(), /^[1-9]\d{4,6}$/);
      await X.save();
      // 다른 기기
      await assert.rejects(Y.signIn('new_one', 'password-2'), type('login'));
      await assert.rejects(Y.signIn('nobody_here', 'password-1'), type('login'));
      await assert.rejects(Y.signUp('new_one', 'password-2'), type('taken'));
      await Y.signIn(' NEW_one ', 'password-1');
      assert.equal(await Y.uid(), await X.uid());
      assert.deepEqual([(await Y.profile()).name, (await Y.profile()).history.length], ['새사람', 1]);
      // 로그아웃하면 기기에는 아무것도 남지 않는다
      await Y.signOut();
      assert.equal(await Y.uid(), undefined);
      assert.equal((await Y.profile()).history.length, 0);
      assert.notEqual((await Y.profile()).name, '새사람');
      await Y.signIn('new_one', 'password-1');
      assert.equal(await Y.uid(), await X.uid());
      // 아이디 없이 하던 사람은 같은 기록에 아이디가 붙는다
      await G.name('옛사람');
      await G.guest();
      await G.start();
      const before = await G.account();
      assert.equal(await G.findId(), false);
      await G.signUp('old_one', 'password-3');
      assert.equal(await G.uid(), before.uid);
      // 같은 옛 기록을 쓰는 다른 기기는 그 아이디를 따르고, 다른 아이디를 또 만들 수 없다
      await H.be(before);
      await H.start();
      await assert.rejects(H.signUp('old_two', 'password-3'), type('linked'));
      assert.equal(await H.findId(), true);
      assert.equal((await H.account()).id, 'old_one');
      const kept = [...[...F.docs.values()].map((d) => JSON.stringify(d)), ...[...F.users].map((u) => JSON.stringify(u))];
      for (const secret of [(await X.account()).code, before.code, 'password-1', 'password-3']) assert.ok(!kept.some((x) => x.includes(secret)), '서버에는 비밀번호도 계정을 여는 값도 남지 않는다');
    });

  await test('고유 코드: 하나씩만, 서로 다르게, 바꾸거나 빼앗을 수 없다', async () => {
    const [a, b] = [await A.uid(), await B.uid()];
    const [ta, tb] = [await A.myTag(), await B.myTag()];
    for (const t of [ta, tb]) assert.match(t, /^[1-9]\d{4,6}$/);
    assert.notEqual(ta, tb);
    assert.deepEqual(await B.findByTag(ta), { uid: a, name: '방장', tag: ta, points: null });
    await assert.rejects(A.findByTag('9999999'), type('tag'));
    const T = String(1000000 + Math.floor(Math.random() * 8e6));
    await refused(A.raw([up(`tags/${T}`, { uid: S(a) }, [], true)]), '두 번째 코드');
    await refused(A.raw([up(`tags/${T}`, { uid: S(a) }, [], true), up(`players/${a}`, { tag: S(T) })]), '코드 바꾸기');
    await refused(A.raw([up(`players/${a}`, { tag: S(tb) })]), '남의 코드 쓰기');
    await refused(A.raw([up(`tags/${tb}`, { uid: S(a) })]), '남의 코드 빼앗기');
    await refused(A.raw([up(`tags/${T}`, { uid: S(b) }, [], true)]), '남에게 코드 붙이기');
    // 이름을 바꿔도 코드는 그대로다
    await B.name('새손님');
    await B.save();
    assert.equal((await A.findByTag(tb)).name, '새손님');
    await B.name('손님');
    await B.save();
  });

  await test('친구: 요청, 거절, 수락, 끊기. 남의 것은 보거나 고칠 수 없다', async () => {
    const [a, b] = [await A.uid(), await B.uid()];
    const id = [a, b].sort().join('_');
    assert.deepEqual(await A.links(), []);
    await A.askLink(b);
    await assert.rejects(A.askLink(b), (e) => ['conflict', 'denied'].includes(e.type));
    const [mine] = await A.links();
    const [theirs] = await B.links();
    assert.deepEqual([mine.uid, mine.mine, mine.ok], [b, true, false]);
    assert.deepEqual([theirs.uid, theirs.mine, theirs.ok, theirs.key], [a, false, false, mine.key]);
    assert.equal(mine.key.length, 32);
    await assert.rejects(A.acceptLink(id), type('denied')); // 보낸 사람이 스스로 수락할 수 없다
    await refused(B.raw([up(`links/${id}`, { ok: { booleanValue: true }, key: S('x'.repeat(32)) })]), '수락하면서 다른 값 바꾸기');
    await B.cutLink(id);
    assert.deepEqual(await A.links(), []);
    await A.askLink(b);
    await B.acceptLink(id);
    assert.equal((await A.links())[0].ok, true);
    await refused(A.raw([up(`links/${id}`, { ok: { booleanValue: false } })]), '친구를 요청으로 되돌리기');

    const C = await device();
    await C.guest();
    await C.save();
    const c = await C.uid();
    const W = (x, y) => ({ arrayValue: { values: [S(x), S(y)] } });
    const link = (x, y, from, o = {}) => up(`links/${x}_${y}`, { who: W(x, y), from: S(from), ok: { booleanValue: false }, key: S('k'.repeat(32)), ...o }, ['at'], true);
    assert.equal(await C.peek(`links/${id}`), 403, '남의 친구 사이 읽기');
    assert.equal(await C.snoop(a), 403, '남의 친구 목록 읽기');
    assert.equal(await A.snoop(a), 200);
    await refused(C.raw([{ delete: `links/${id}` }]), '남의 친구 끊기');
    await refused(C.raw([up(`links/${id}`, { ok: { booleanValue: true } })]), '남의 요청 수락');
    await refused(C.raw([link(c, a, a)]), '남의 이름으로 요청');
    await refused(C.raw([link(c, a, c, { ok: { booleanValue: true } })]), '수락 없이 친구 되기');
    await refused(C.raw([link(c, c, c)]), '자기 자신');
    await refused(C.raw([link(c, 'nobodyatall', c)]), '없는 사람');
    await refused(C.raw([{ ...link(c, a, c), update: { ...link(c, a, c).update, name: `links/${a}_${b}_x` } }]), '엉뚱한 이름의 문서');
    await A.cutLink(id);
    assert.deepEqual(await B.links(), []);
    if (real) console.log(`남은 시험 문서: players/${c} logs/${c} tags/${await C.myTag()} tags/${await A.myTag()} tags/${await B.myTag()}, 계정 지우기 ${await C.bye()}`);
  });
  if (process.argv.includes('--friends')) {
    if (real) console.log(`시험 계정 지우기: ${await A.bye()} ${await B.bye()}. 남은 문서: ${await A.uid()} ${await B.uid()}`);
    process.exit(0);
  }

  if (!process.argv.includes('--ai')) await test(`경쟁전 ${real ? 20 : 40}판: 배치, 연승 추가, 강등 보호, 강등이 서버 검사를 통과한다`, async () => {
    // 배치 5판, 방장 8연승, 손님 7연승
    const seen = { bonus: false, guard: false, demoted: false };
    let last;
    let before;
    for (let i = 0; i < (real ? 20 : 40); i++) {
      last = await play(i < 5 ? i % 2 === 0 : i < 13 ? true : i < 20 ? false : Math.random() < 0.6);
      for (const [k, p] of last.entries()) {
        if (p.streak >= 3 && p.placed === 5) seen.bonus = true;
        if (p.guard) seen.guard = true;
        if (before?.[k].guard && !p.guard && Math.floor(p.points / 100) < Math.floor(before[k].points / 100)) seen.demoted = true;
      }
      before = last;
    }
    assert.equal(last[0].placed, 5);
    assert.ok(Number.isInteger(last[0].points));
    assert.deepEqual(seen, { bonus: true, guard: true, demoted: true });
  });
  const AI = (id, u, o = {}) => up(`matches/${id}`, { a: S(u), b: S('ai'), ra: I(1250), rb: I(1250), ok: { booleanValue: true }, ca: S(''), cb: S(''), ta: NIL, tb: NIL, ...o }, ['at'], true);
  await test('AI 와 둔 경쟁전: 배치부터 골드까지 혼자 적고, 도중에 나가면 패배', async () => {
    const D = await device();
    await D.name('홀로');
    await D.guest();
    const solo = async (win) => {
      await D.prepare();
      await D.openBot();
      const { points, hidden } = await D.profile();
      await D.record({ mode: 'ranked', win, foe: { name: 'AI 그림자', points, rating: points ?? hidden, bot: true } });
      const seen = await D.profile();
      assert.equal(await D.finish(win), 'done');
      const now = await D.profile();
      assert.deepEqual(now, seen, '화면에 먼저 보여 준 점수와 서버의 점수가 같아야 한다');
      return now;
    };
    // 열어 둔 채로는 없던 일로 할 수 없고, 결과 없이 점수를 옮길 수도 없다
    await D.prepare();
    const d = await D.uid();
    const Q = 'Q'.repeat(20);
    await refused(D.raw([AI(Q, d, { rb: I(3000) }), up(`players/${d}`, { open: S(Q) })]), 'AI 를 강하게 꾸미기');
    await refused(D.raw([AI(Q, d, { ra: I(100), rb: I(100) }), up(`players/${d}`, { open: S(Q) })]), '내 점수를 낮게 꾸미기');
    await refused(D.raw([AI(Q, d, { ca: S('win') }), up(`players/${d}`, { open: S(Q) })]), '이긴 채로 열기');
    await D.openBot();
    await assert.rejects(D.drop(), type('denied'));
    await refused(D.raw([up(`players/${d}`, { open: NIL })]), '결과 없이 경기 지우기');
    await refused(D.raw([up(`players/${d}`, { hidden: I(1365), placed: I(1), wins: I(1), streak: I(1), open: NIL })]), '결과 없는 승리');
    assert.equal(await D.finish(false, true), 'done');
    let p = await D.profile();
    assert.deepEqual([p.placed, p.wins, p.losses], [1, 0, 1]);
    for (let i = 0; i < 4; i++) p = await solo(true);
    assert.equal(p.placed, 5);
    assert.ok(p.points > 1250 && p.points < 1500, `배치 결과 ${p.points}`);
    p = await solo(false);
    for (let i = 0; i < 12 && p.points < 1500; i++) p = await solo(true);
    assert.ok(p.points >= 1500 && p.points < 1540, `골드에서 AI 를 이겨 오른 곳 ${p.points}`);
    // 플래티넘부터는 열 수 없다
    await D.prepare();
    await assert.rejects(D.openBot(), type('denied'));
    // 사람과는 그대로 둘 수 있다
    if (!real) {
      const { id } = await D.open(await A.uid());
      assert.ok(id);
      await D.drop();
    } else console.log(`남은 시험 문서: players/${d} logs/${d} tags/${await D.myTag()}, 계정 지우기 ${await D.bye()}`);
  });
  if (process.argv.includes('--ai')) {
    if (real) console.log(`시험 계정 지우기: ${await A.bye()} ${await B.bye()}. 남은 문서: ${await A.uid()} ${await B.uid()} 태그 ${await A.myTag()} ${await B.myTag()}`);
    process.exit(0);
  }

  await test('점수를 직접 고치거나 남의 기록을 건드릴 수 없다', async () => {
    const [a, b] = [await A.uid(), await B.uid()];
    await refused(A.raw([up(`players/${a}`, { points: I(4000), hidden: I(4000) })]), '점수 올리기');
    await refused(A.raw([up(`players/${a}`, { voids: I(0), losses: I(0) })]), '패배 지우기');
    await refused(A.raw([up(`players/${b}`, { name: S('바보') })]), '남의 이름');
    await refused(A.raw([up(`players/${a}`, { name: S('<b>나</b>') })]), '이름에 쓸 수 없는 글자');
    await refused(A.raw([up(`players/${a}`, { name: S('가나다라마바사아자차카') })]), '너무 긴 이름');
    await refused(A.raw([{ delete: undefined, update: { name: `logs/${b}`, fields: { log: S('[]') } } }]), '남의 전적 쓰기');
    assert.equal(await A.peek(`logs/${b}`), 403, '남의 전적 읽기');
    assert.equal(await A.peek(`logs/${a}`), 200);
  });

  await test('상대가 들어오지 않은 경기로는 이길 수 없고, 취소하면 다시 찾을 수 있다', async () => {
    await Promise.all([A.prepare(), B.prepare()]);
    const [a, b] = [await A.uid(), await B.uid()];
    const { id } = await A.open(b);
    await refused(A.raw([up(`matches/${id}`, { ca: S('win') }, ['ta'])]), '상대 없는 승리');
    await refused(A.raw([up(`matches/${id}`, { ok: { booleanValue: true } })]), '상대 대신 참가');
    await assert.rejects(A.open(b), type('denied')); // 두 경기를 한꺼번에 열 수 없다
    await A.drop();
    await assert.rejects(B.confirm(id, a), type('denied'));
    await play(true);
  });

  await test('상대가 인정하기 전에는 승리를 옮길 수 없고, 한 번 적은 승패는 바꿀 수 없다', async () => {
    const { id } = await begin();
    const [a, b] = [await A.uid(), await B.uid()];
    const p = await A.profile();
    const jump = { points: I(p.points + 23), hidden: I(p.points + 23), wins: I(p.wins + 1), streak: I(Math.max(1, p.streak + 1)), open: NIL };
    await refused(A.raw([up(`players/${a}`, jump)]), '결과 없는 승리');
    assert.equal(await A.raw([up(`matches/${id}`, { ca: S('win') }, ['ta'])]), 200);
    await refused(A.raw([up(`players/${a}`, jump)]), '상대 확인 전 승리');
    await refused(A.raw([up(`matches/${id}`, { cb: S('loss') }, ['tb'])]), '상대 대신 패배 적기');
    await refused(A.raw([up(`matches/${id}`, { ca: S('loss') }, ['ta'])]), '적은 승패 바꾸기');
    await refused(A.raw([up(`players/${a}`, { open: NIL })]), '결과 없이 경기 지우기');
    await refused(B.raw([up(`players/${b}`, { open: NIL })]), '지고 있을 때 경기 지우기');
    await Promise.all([B.finish(false), A.finish(true)]);
    // 점수 차가 거의 없으면 실제 승리도 +23 이라 같은 요청은 바뀌는 값이 없어 통과된다. 그때도 점수는 그대로여야 하고, 한 번 더 올리는 요청은 막혀야 한다
    const won = await A.profile();
    const kept = F && JSON.stringify(F.docs.get(`players/${a}`));
    const again = await A.raw([up(`players/${a}`, jump)]);
    if (F) assert.equal(JSON.stringify(F.docs.get(`players/${a}`)), kept, '같은 승리로 점수가 또 바뀌면 안 된다');
    if (won.points !== p.points + 23) assert.equal(again, 403, '받아들여지면 안 되는 요청: 같은 승리 두 번');
    await refused(A.raw([up(`players/${a}`, { points: I(won.points + 23), hidden: I(won.points + 23), wins: I(won.wins + 1), streak: I(won.streak + 1), peak: I(Math.max(won.peak, won.points + 23)), open: NIL })]), '한 번 이기고 두 번 올리기');
    if (process.env.SHOW) console.log('again', again, 'gain', won.points - p.points);
  });

  await test('이미 끝난 경기를 다시 열어 또 이길 수 없다', async () => {
    const m = await begin();
    await Promise.all([A.finish(false), B.finish(true)]);
    await refused(B.raw([up(`players/${await B.uid()}`, { open: S(m.id) })]), '참가자가 끝난 경기 다시 열기');
    await refused(A.raw([up(`players/${await A.uid()}`, { open: S(m.id) })]), '방장이 끝난 경기 다시 열기');
  });

  await test('거짓 점수로 경기를 열 수 없다', async () => {
    const [a, b] = [await A.uid(), await B.uid()];
    const id = 'Z'.repeat(20);
    await refused(A.raw([up(`matches/${id}`, { a: S(a), b: S(b), ra: I(0), rb: I(4000), ok: { booleanValue: false }, ca: S(''), cb: S(''), ta: NIL, tb: NIL }, ['at'], true), up(`players/${a}`, { open: S(id) })]), '상대를 강하게 꾸미기');
  });

  await test('둘 다 이겼다고 하면 무효로 하고 점수를 되돌린다', async () => {
    const before = await Promise.all([A.profile(), B.profile()]);
    const m = await begin();
    await A.record({ mode: 'ranked', win: true, foe: m.foe });
    await B.record({ mode: 'ranked', win: true, foe: m.back });
    assert.deepEqual(await Promise.all([A.finish(true), B.finish(true)]), ['void', 'void']);
    const after = await Promise.all([A.profile(), B.profile()]);
    for (const i of [0, 1]) for (const k of ['points', 'wins', 'losses', 'streak']) assert.equal(after[i][k], before[i][k]);
    if (F) {
      const voids = async () => F.docs.get(`players/${await A.uid()}`).voids;
      assert.equal(await voids(), 1);
      await play(true);
      assert.equal(await voids(), 1, '이겨서는 줄지 않는다');
      await play(false);
      assert.equal(await voids(), 0, '패배를 인정하면 줄어든다');
    }
  });

  await test('상대가 나가 버리면 잠시 뒤 승리, 나간 사람은 다시 켤 때 패배', async () => {
    const [a0, b0] = await Promise.all([A.profile(), B.profile()]);
    await begin();
    const memory = await B.memory();
    assert.ok(memory.length);
    if (F) setTimeout(() => F.skip(31000), 100);
    assert.equal(await A.finish(true, true), 'done');
    assert.equal((await A.profile()).wins, a0.wins + 1);
    const again = await device(); // 창을 닫았다가 같은 계정으로 다시 켠다
    await again.be(await B.account());
    await again.start();
    const p = await again.profile();
    assert.equal(p.losses, b0.losses + 1);
    await B.prepare();
    assert.equal((await B.profile()).losses, b0.losses + 1, '패배는 한 번만');
  });

  if (F) {
    await test('끝난 순간 인터넷이 끊겨도 결과를 잃지 않는다', async () => {
      const a0 = await A.profile();
      await begin();
      F.offline(true);
      setTimeout(() => F.offline(false), 200);
      assert.deepEqual(await Promise.all([A.finish(true), B.finish(false)]), ['done', 'done']);
      assert.equal((await A.profile()).wins, a0.wins + 1);
    });

    await test('서버가 죽어 있으면 경쟁전을 시작하지 않는다', async () => {
      F.offline(true);
      await assert.rejects(A.prepare(), type('offline'));
      F.offline(false);
      await A.prepare();
    });

    await test('무효는 다섯 번까지. 그 뒤로 우기면 패배', async () => {
      const a = `players/${await A.uid()}`;
      F.docs.set(a, { ...F.docs.get(a), voids: 5 });
      await A.prepare();
      const p = await A.profile();
      const m = await begin();
      const C = F.docs.get(`matches/${m.id}`);
      assert.ok(C.ok);
      await Promise.all([A.finish(true), B.finish(true)]);
      assert.equal((await A.profile()).losses, p.losses + 1);
    });

    await test('점수 식이 rank.js 와 같다: 무작위 상태 1500개(넷 중 하나는 AI 와 둔 판), 1점만 달라도 거절', async () => {
      const R = await import('../src/rank.js');
      const [a, b] = [await A.uid(), await B.uid()];
      const pa = `players/${a}`;
      const rnd = (x, y) => Math.floor(x + Math.random() * (y - x + 1));
      let wrong = 0;
      for (let i = 0; i < 1500; i++) {
        const placed = Math.random() < 0.3 ? rnd(0, 4) : 5;
        const hidden = [rnd(0, 4000), rnd(0, 40) * 100, rnd(0, 30), rnd(3950, 4000)][rnd(0, 3)] - (placed < 5 ? 1 : 0);
        const h = Math.max(0, hidden);
        const st = { ...R.fresh(), placed, hidden: h, points: placed < 5 ? null : h, peak: placed < 5 ? null : Math.min(4000, h + rnd(0, 60)), wins: rnd(0, 50), losses: rnd(0, 50), streak: rnd(-6, 9), guard: placed === 5 && Math.random() < 0.4 };
        const win = Math.random() < 0.5;
        const foe = Math.random() < 0.3 ? h : rnd(0, 4000);
        const doc = Object.fromEntries(R.RATING.map((k) => [k, st[k]]));
        const bot = Math.random() < 0.25;
        const at = (Date.now() + i) * 1000;
        F.docs.set(pa, { name: '방장', ...doc, voids: 0, open: 'M', last: null, made: 1 });
        F.docs.set('matches/M', { a, b: bot ? 'ai' : b, ra: h, rb: foe, ok: true, ca: win ? 'win' : 'loss', cb: bot ? '' : win ? 'loss' : 'win', ta: at, tb: at, at });
        const next = R.applyRanked(st, { win, foe, bot }).state;
        const enc = (v) => (v === null ? NIL : typeof v === 'boolean' ? { booleanValue: v } : I(v));
        const ts = `${new Date(at / 1000).toISOString().slice(0, -1)}000Z`;
        const fields = { ...Object.fromEntries(R.RATING.map((k) => [k, enc(next[k])])), open: NIL, last: { timestampValue: ts } };
        const off = { ...fields, hidden: I(next.hidden + 1), ...(next.points === null ? {} : { points: I(next.hidden + 1), peak: I(Math.max(next.peak, next.hidden + 1)) }) };
        await refused(A.raw([up(pa, off)]), JSON.stringify({ st, win, foe, bot }));
        if ((await A.raw([up(pa, fields)])) !== 200) (wrong++, console.error('다름', { st, win, foe, bot, next }));
        if (wrong > 3) break;
      }
      assert.equal(wrong, 0);
    });
  }

  console.log(`\n시험 ${n}개 모두 통과 (${real ? '진짜 Firebase' : '시험용 서버'})`);
  if (real) console.log(`시험 계정 지우기: ${await A.bye()} ${await B.bye()}. 남은 문서는 firebase firestore:delete 로 지운다: ${await A.uid()} ${await B.uid()}`);
  for (const w of devices) w.terminate();
  F?.close();
  process.exit(0);
}
