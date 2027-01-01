// SHADOW 아이디로 들어오기를 시험한다: 가짜 기록 서버를 켜고, 프로그램을 화면 밖에서 켜 로그인 창을 눌러 본다. 인터넷에는 닿지 않는다
//   node native/test/login.mjs <결과 폴더> [처음 | 오감 | 옛사람 | 이어짐 | 풀림 | 넘김 | 웹 ...]
// 아이디를 다루는 상대편은 옆 폴더의 shadow-net 의 것을 그대로 쓴다. 한쪽에서 만든 아이디가 다른 쪽에서도 열려야 한다
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { play } from './play.mjs';
import { web } from './web.mjs';
import { startNames } from './names.mjs';
import { startFake } from '../../tools/fake-firebase.mjs';

const [, , to, ...only] = process.argv, dir = path.resolve(to), SIDE = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const { cloudOf } = await import(pathToFileURL(path.join(SIDE, 'shadow-net/native/test/lab.mjs')));
fs.mkdirSync(dir, { recursive: true });
const cloud = await startFake(), names = await startNames(), at = cloud.cloud.hosts.auth, net = await cloudOf(at);
let bad = 0, line = Promise.resolve();
/** SHADOW.net 쪽은 한 번에 한 사람이라 차례로 부른다 */
const C = new Proxy({}, { get: (_, k) => (...a) => { const r = line.then(() => net[k](...a)); line = r.catch(() => {}); return r; } });
const sha = (s) => createHash('sha256').update(s).digest('hex');

/** 게임 하나를 켠다. save = 켜기 전에 저장해 둘 것 (없으면 지난번 것 그대로). 다 끝나면 { said, save } */
async function game(name, lines, save) {
  const data = path.join(dir, `${name}-save.json`);
  if (save) fs.rmSync(data, { force: true }), fs.writeFileSync(data, JSON.stringify(Object.fromEntries(Object.entries(save).map(([k, v]) => [k, JSON.stringify(v)]))));
  const r = await play(lines, dir, { size: process.env.SIZE || '1440x880', sec: 85, name, env: { SHADOWS_NAMES: String(names.port), SHADOWS_CLOUD: String(+new URL(at).port), SHADOWS_DATA: data } });
  const kept = () => Object.fromEntries(Object.entries(JSON.parse(fs.readFileSync(data, 'utf8'))).map(([k, v]) => { try { return [k, JSON.parse(v)]; } catch { return [k, v]; } }));
  return { ...r, said: (k) => r.log.split(/\r?\n/).filter((l) => l.startsWith(`${k}: `)).map((l) => l.slice(k.length + 2)), save: kept };
}
/** 아이디 없이 하던 사람: 무작위 값으로 연 계정만 있다 */
async function guest(code, name, tag) {
  const r = await (await fetch(`${at}/accounts:signUp`, { method: 'POST', body: JSON.stringify({ email: `${sha(`shadows-id:${code}`).slice(0, 24)}@players.shadows.invalid`, password: sha(`shadows-key:${code}`).slice(0, 48) }) })).json();
  cloud.docs.set(`players/${r.localId}`, { name, tag, hidden: 1400, points: 1400, placed: 5, wins: 9, losses: 3, streak: 1, guard: false, peak: 1400, voids: 0, open: null, last: null, made: 1 }), cloud.docs.set(`tags/${tag}`, { uid: r.localId });
  return { uid: r.localId, code, tag, refresh: r.refreshToken };
}
const OPEN = 'until #loginSheet:not(.hidden) .lg-tabs', ID = 'input#lg-id', WORD = 'input#lg-word', NAME = 'input#lg-name', MSG = '.lg-msg', GO = 'click .lg-go', WHO = '#setAcct output', LIST = '#lbFriends', TAG = '#lbTag', ME = '#lbName';
const made = (n) => ['until #lgBody .lg-go[data-lg="close"]', 'wait 0.4', `shot ${n}`, 'text #lgBody .fs-tag', 'text .lg-lead', 'click #lgBody .lg-go', 'wait 0.4']; // 아이디를 만든 뒤의 안내
const see = ['until .lb-code:not([hidden])', `text ${TAG}`, `text ${ME}`], wipe = (n) => Array(n).fill('tap Backspace'), set = ['click [data-open-settings]', 'until #settings:not(.hidden)', 'wait 0.4'];

const TESTS = {
  /** 처음 켠 사람: 창이 뜨고, 잘못 적으면 알려 주고, 아이디를 만들면 친구와 경쟁전이 열린다. 나갔다가 다시 들어온다 */
  async 처음(ok) {
    const g = await game('new', [OPEN, 'wait 0.6', 'shot new-in', 'text .lg-lead', `text ${LIST}`, `click ${ID}`, 'type nobody_1', 'tap Enter', 'type password-1', 'shot new-filled', 'tap Enter', 'wait 2', `text ${MSG}`, 'shot new-wrong',
      'click .lg-tab[data-lg="up"]', 'wait 0.4', 'shot new-up', `click ${ID}`, 'tap End', 'type __가힣A', `click ${WORD}`, 'type short', 'click .lg-see', 'wait 0.2', 'shot new-seen', GO, 'wait 0.5', `text ${MSG}`, ...wipe(6), 'type password-1', `click ${NAME}`, 'tap End', ...wipe(10), 'type 새바람', GO, ...made('new-made'), ...see, 'wait 0.5', `text ${LIST}`, 'shot new-home',
      ...set, `text ${WHO}`, 'shot new-settings', 'click #setAcct .btn', 'wait 0.5', 'text #modal h3', 'shot new-out', 'click #modal .btn.danger', 'wait 0.8', 'shot new-bye', 'click [data-close-settings]', 'wait 0.4', `text ${LIST}`, `text ${ME}`, 'shot new-alone',
      'click .lb-friend', OPEN, 'wait 0.3', 'click [data-lg="lost"]', 'wait 0.3', 'text #lgTitle', 'shot new-lost', GO, 'wait 0.3', `click ${ID}`, 'type nobody_1__a', `click ${WORD}`, 'type password-1', 'tap Enter', ...see], { 'shadows-profile': { v: 3, name: '그림자1234', trial: 10, history: [] } });
    const me = [...cloud.docs].find(([k, v]) => k.startsWith('players/') && v.name === '새바람');
    ok('켜면 로그인 창이 뜬다', /SHADOW 아이디 하나로/.test(g.said('.lg-lead')[0] || ''));
    ok('로그인 전에는 친구 칸이 로그인을 권한다', /로그인하면 친구를/.test(g.said(LIST)[0] || ''));
    ok('없는 아이디를 알려 준다', /맞지 않습니다/.test(g.said(MSG)[0] || ''), g.said(MSG)[0]);
    ok('짧은 비밀번호를 알려 준다', /여덟 자/.test(g.said(MSG)[1] || ''), g.said(MSG)[1]);
    ok('아이디를 만들었다', !!me?.[1].tag && g.said(TAG)[0] === `#${me[1].tag}` && g.said(ME)[0] === '새바람', `${g.said(ME)[0]} ${g.said(TAG)[0]}`);
    ok('만든 뒤 복구 코드가 어디에 있는지 알려 준다', g.said('#lgBody .fs-tag')[0] === 'nobody_1__a' && g.said('.lg-lead').some((l) => /복구 코드로 되찾습니다/.test(l)), g.said('.lg-lead')[1]);
    ok('설정에 아이디가 보인다', g.said(WHO)[0] === 'nobody_1__a', g.said(WHO)[0]);
    ok('로그아웃하면 이름과 친구가 사라진다', /로그인하면 친구를/.test(g.said(LIST)[2] || '') && /^그림자\d+$/.test(g.said(ME)[1] || ''), g.said(ME)[1]);
    ok('비밀번호 찾기는 앱으로 안내한다', g.said('#lgTitle')[0] === '비밀번호 찾기', g.said('#lgTitle')[0]);
    ok('나갔다 들어와도 같은 계정이다', g.said(TAG)[1] && g.said(TAG)[1] === g.said(TAG)[0] && g.said(ME)[2] === '새바람', g.said(TAG)[1]);
    const a = await C.signIn('nobody_1__a', 'password-1', false);
    ok('SHADOW.net에서도 같은 계정이 열린다', `players/${a.uid}` === me?.[0] && a.tag === me[1].tag);
    ok('비밀번호를 다시 정할 준비가 되어 있다', (await C.findId(a.code)).id === 'nobody_1__a');
    ok('깬 단계도 서버에 남는다', JSON.stringify([...cloud.docs].find(([k]) => k === `logs/${a.uid}`)).includes('trial'));
    return g;
  },
  /** SHADOW.net 에서 만든 아이디로 새 컴퓨터의 게임에 들어간다. 경쟁전을 누르면 로그인부터 묻는다 */
  async 오감(ok) {
    const a = await C.signUp('hong_gil', 'password-7', { name: '홍길동' });
    const g = await game('net', [OPEN, 'click [data-lg="later"]', 'wait 0.5', 'click [data-nav="rank"]', 'wait 0.8', 'text .rk-note.low', 'click [data-mode="ranked"]', OPEN, `click ${ID}`, 'type Hong_Gil', `click ${WORD}`, 'type password-7', GO, ...see, 'wait 1'], { 'shadows-profile': { v: 3, name: '그림자1234', trial: 10, history: [] } }), s = g.save()['shadows-account'];
    const again = await game('net', ['until #menu', 'gone #boot', 'wait 3', ...see, 'text #loginSheet.hidden #lgTitle']);
    ok('경쟁전을 누르면 로그인 창이 뜨고, SHADOW.net의 아이디로 들어간다', s?.uid === a.uid && s.code === a.code && s.id === 'hong_gil' && g.said(TAG)[0] === `#${a.tag}` && g.said(ME)[0] === '홍길동', `${g.said(ME)[0]} ${g.said(TAG)[0]}`);
    ok('다시 켜도 그대로고 묻지 않는다', again.said(TAG)[0] === `#${a.tag}` && again.said('#loginSheet.hidden #lgTitle')[0] === 'SHADOW 아이디', again.said(TAG)[0]);
    return g;
  },
  /** 아이디 없이 하던 사람: 지금 기록에 아이디를 붙인다 */
  async 옛사람(ok) {
    const me = await guest('QRSTUVWXYZ234567', '옛손님', '77777');
    const g = await game('old', [OPEN, 'wait 0.6', 'text .lg-lead', 'text #lgBody .fs-tag', 'shot old-up', 'click .lg-tab[data-lg="in"]', 'wait 0.3', 'shot old-in', 'click .lg-tab[data-lg="up"]', 'wait 0.3', `click ${ID}`, 'type old_guest', `click ${WORD}`, 'type password-2', 'tap Enter', ...made('old-made'), ...see, ...set, `text ${WHO}`], { 'shadows-account': me, 'shadows-profile': { v: 3, name: '옛손님', trial: 10, history: [] } }), s = g.save()['shadows-account'];
    ok('지금 기록을 보여 주며 아이디를 권한다', /옛손님#77777/.test(g.said('#lgBody .fs-tag')[0] || ''), g.said('#lgBody .fs-tag')[0]);
    ok('같은 계정에 아이디가 붙는다', s?.uid === me.uid && s.id === 'old_guest' && g.said(TAG)[0] === '#77777', g.said(WHO)[0]);
    const a = await C.signIn('old_guest', 'password-2', false);
    ok('SHADOW.net에서 그 기록으로 열린다', a.uid === me.uid && a.code === me.code && a.name === '옛손님');
    return g;
  },
  /** 게임에는 아이디가 적혀 있지 않지만, SHADOW.net 에서 이 기록으로 이미 아이디를 만들었다 */
  async 이어짐(ok) {
    const me = await guest('ABCDEFGHJKLMNPQR', '이어진이', '88888');
    await C.signUp('linked_one', 'password-3', { code: me.code });
    const g = await game('linked', ['until #menu', 'gone #boot', 'wait 3', ...see, ...set, `text ${WHO}`], { 'shadows-account': me, 'shadows-profile': { v: 3, name: '이어진이', trial: 10, history: [] } });
    ok('묻지 않고 그 아이디를 따른다', g.said(WHO)[0] === 'linked_one', g.said(WHO)[0]);
    return g;
  },
  /** SHADOW.net 에서 플레이를 눌렀다: 적어 준 계정 그대로 켜진다 (shadow-net/native/src/app/games.cpp 의 hand) */
  async 넘김(ok) {
    const a = await C.signUp('from_net', 'password-6', { name: '넘긴이' });
    const g = await game('hand', ['until #menu', 'gone #boot', 'wait 3', ...see, 'text #loginSheet.hidden #lgTitle', ...set, `text ${WHO}`, 'shot hand'], { 'shadows-account': { uid: a.uid, code: a.code, refresh: a.refresh, tag: a.tag, id: a.id, login: a.login } });
    ok('로그인을 묻지 않고 이름과 친구가 나온다', g.said(ME)[0] === '넘긴이' && g.said(TAG)[0] === `#${a.tag}` && g.said(WHO)[0] === 'from_net' && g.said('#loginSheet.hidden #lgTitle')[0] === 'SHADOW 아이디', `${g.said(ME)[0]} ${g.said(WHO)[0]}`);
    return g;
  },
  /** 로그인하지 않고 깬 단계와 전적은 SHADOW.net 에서 계정을 넘겨받아도 남고, 서버에도 올라간다 */
  async 보탬(ok) {
    const a = await C.signUp('adds_up', 'password-6', { name: '보탠이' });
    const g = await game('adds', ['until #menu', 'gone #boot', 'wait 3', ...see, 'wait 2'], { 'shadows-account': { uid: a.uid, code: a.code, refresh: a.refresh, tag: a.tag, id: a.id, login: a.login }, 'shadows-profile': { v: 3, name: '그림자1234', trial: 7, history: [{ mode: 'ai', win: true, foe: 'AI', at: 1735600000000, turns: 9 }] } }), p = g.save()['shadows-profile'];
    const log = JSON.stringify([...cloud.docs].find(([k]) => k === `logs/${a.uid}`) || '');
    ok('단계와 전적은 남고 이름은 계정의 것이 된다', p?.trial === 7 && p.history.length === 1 && p.name === '보탠이', `${p?.name} ${p?.trial} ${p?.history?.length}`);
    ok('서버에도 올라간다', log.includes('trial') && log.includes('1735600000000'));
    return g;
  },
  /** 금고까지 만들고 인터넷이 끊겼던 사람이 같은 아이디와 비밀번호로 다시 누른다 */
  async 다시(ok) {
    const a = await C.signUp('half_way', 'password-6', { name: '끊긴이' });
    const g = await game('half', [OPEN, 'click .lg-tab[data-lg="up"]', 'wait 0.3', `click ${ID}`, 'type half_way', `click ${WORD}`, 'type password-0', GO, 'wait 2', `text ${MSG}`, `click ${WORD}`, 'tap End', 'tap Backspace', 'type 6', GO, ...made('half-made'), ...see], {}), s = g.save()['shadows-account'];
    ok('비밀번호가 다르면 남의 아이디다', /이미 있는 아이디/.test(g.said(MSG)[0] || ''), g.said(MSG)[0]);
    ok('비밀번호가 맞으면 그 기록으로 이어진다', s?.uid === a.uid && s.code === a.code && g.said(TAG)[0] === `#${a.tag}`, g.said(TAG)[0]);
    return g;
  },
  /** 이 컴퓨터에서 로그인해 둔 사이 다른 곳에서 비밀번호가 바뀌었다 */
  async 풀림(ok) {
    const a = await C.signUp('moved_on', 'password-4', { name: '떠난이' });
    await game('gone', [OPEN, `click ${ID}`, 'type moved_on', `click ${WORD}`, 'type password-4', GO, ...see, 'wait 1'], {});
    await C.reset(a.code, 'password-5', false);
    const g = await game('gone', [OPEN, 'wait 0.5', 'text .lg-lead', 'shot gone', `click ${ID}`, 'type moved_on', `click ${WORD}`, 'type password-4', GO, 'wait 2', `text ${MSG}`, `click ${WORD}`, 'tap End', ...wipe(12), 'type password-5', GO, ...see]);
    ok('로그인이 풀리고 까닭을 알린다', /비밀번호가 바뀌어/.test(g.said('.lg-lead')[0] || ''), g.said('.lg-lead')[0]);
    ok('옛 비밀번호는 막히고 새 비밀번호로 들어간다', /맞지 않습니다/.test(g.said(MSG)[0] || '') && g.said(TAG)[0] === `#${a.tag}`, `${g.said(MSG)[0]} ${g.said(TAG)[0]}`);
    return g;
  },
  /** 웹판: 브라우저의 계산이 프로그램과 같은지. 여기서 만든 아이디와 저쪽에서 만든 아이디가 서로 열린다 */
  async 웹(ok) {
    const a = await C.signUp('web_one', 'password-8', { name: '웹손님' }), at2 = { names: names.port, cloud: +new URL(at).port, size: '1440x880', storage: { 'shadows-profile': JSON.stringify({ v: 3, name: '그림자1234', trial: 10, history: [] }) } };
    const go = async (name, lines) => { const log = await web(lines, dir, { ...at2, name }); return { err: '', code: 0, log, said: (k) => log.split(/\r?\n/).filter((l) => l.startsWith(`${k}: `)).map((l) => l.slice(k.length + 2)) }; };
    const [g, h] = await Promise.all([
      go('web-in', [OPEN, 'wait 0.6', 'shot web-in', `click ${ID}`, 'type Web_One', `click ${WORD}`, 'type password-8', 'shot web-filled', GO, ...see, 'wait 0.5', 'shot web-home', ...set, `text ${WHO}`, 'shot web-settings']),
      go('web-up', [OPEN, 'click .lg-tab[data-lg="up"]', 'wait 0.3', `click ${ID}`, 'type web_가two', `click ${WORD}`, 'type password-9', 'shot web-up', GO, ...made('web-made'), ...see]),
    ]);
    ok('SHADOW.net에서 만든 아이디로 웹판에 들어간다', g.said(TAG)[0] === `#${a.tag}` && g.said(ME)[0] === '웹손님' && g.said(WHO)[0] === 'web_one', `${g.said(ME)[0]} ${g.said(TAG)[0]} ${g.said(WHO)[0]}`);
    const b = await C.signIn('web_two', 'password-9', false);
    ok('웹판에서 만든 아이디가 SHADOW.net에서 열린다', h.said(TAG)[0] === `#${b.tag}` && b.name === '그림자1234', h.said(TAG)[0]);
    ok('오류가 없다', !/오류|안 됨|없음: /.test(g.log + h.log), (g.log + h.log).match(/.*(오류|안 됨|없음: ).*/)?.[0]);
    return { ...g, log: g.log + h.log };
  },
};
const t0 = Date.now(), list = Object.entries(TESTS).filter(([n]) => !only.length || only.includes(n));
await Promise.all([0, 1, 2].map(async () => { // 셋씩 함께
  for (let q; (q = list.shift()); ) {
    const [n, f] = q, out = [], was = Date.now();
    let wrong = 0;
    const ok = (what, yes, more = '') => { if (!yes) wrong++; out.push(`${yes ? '  맞음' : '✗ 틀림'}  ${what}${more ? `  (${more})` : ''}`); };
    try { const g = await f(ok); const err = g.err.split(/\r?\n/).filter((l) => l.trim() && !l.endsWith(": linear-gradient(90deg, , )")).join("\n"); if (g.code || err) ok(`끝난 값 ${g.code} ${err.slice(0, 1500)}`, false); /* 대전 밖의 차례 막대는 색이 비어 있다 (theme-fx.css) */ if (wrong || process.env.SHOW) out.push(g.log); } catch (e) { ok(e.stack, false); }
    bad += wrong, console.log(`— ${n} ${((Date.now() - was) / 1000).toFixed(0)}초\n${out.join('\n')}`);
  }
}));
if (cloud.log.length) bad++, console.log('서버가 거절한 것', cloud.log.slice(0, 8));
console.log(`${bad ? `틀린 것 ${bad}가지` : '모두 맞음'}, ${((Date.now() - t0) / 1000).toFixed(0)}초`);
process.exit(bad ? 1 : 0);
