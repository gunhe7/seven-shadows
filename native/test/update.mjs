// 업데이트를 처음부터 끝까지: node native/test/update.mjs <받기|끊김|취소|고침|처음> [그림을 둘 폴더]
// 가짜 서버에 새 버전을 올려 두고, 창이 뜨는지, 받아서 바꿔 끼우고 다시 켜지는지 본다. 진짜 서버에는 닿지 않는다
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
import { createServer } from 'node:http';
import { spawn } from 'node:child_process';
import { OUT } from '../tools/build.mjs';
import { png, someone } from './play.mjs';

const which = process.argv[2] || '받기', look = process.argv[3] && path.resolve(process.argv[3]);
const dir = path.join(OUT, 'update', { 받기: 'a', 끊김: 'b', 취소: 'c', 고침: 'd', 처음: 'e' }[which]), at = (f) => path.join(dir, f);
const wait = (ms) => new Promise((r) => setTimeout(r, ms)), sha = (b) => createHash('sha256').update(b).digest('hex'), text = (f) => (fs.existsSync(at(f)) ? fs.readFileSync(at(f), 'utf8') : '');
let bad = 0;
const ok = (what, yes, more = '') => { if (!yes) bad++; console.log(`${yes ? '  맞음' : '  틀림 !!'}  ${what}${more ? `  (${more})` : ''}`); };
const VERSION = /VERSION = "([\d.]+)"/.exec(fs.readFileSync(new URL('../src/net/care.cpp', import.meta.url), 'utf8'))[1];

fs.rmSync(dir, { recursive: true, force: true }), fs.mkdirSync(at('data'), { recursive: true });
const real = fs.readFileSync(path.join(OUT, 'play.exe')), pak = fs.readFileSync(path.join(OUT, 'game.pak')), mark = Buffer.from('새것');
fs.writeFileSync(at('SHADOWS.exe'), which === '고침' ? Buffer.concat([real, Buffer.from('고침')]) : real), fs.writeFileSync(at('game.pak'), pak);
if (which !== '처음') fs.writeFileSync(at('data/save.json'), JSON.stringify(someone({}))); // 로그인해 둔 사람. 로그인하지 않았으면 로그인 창이 먼저 뜬다
const next = which === '고침' ? { 'SHADOWS.exe': real, 'game.pak': pak } : { 'SHADOWS.exe': Buffer.concat([real, mark]), 'game.pak': Buffer.concat([pak, mark]) };
const asked = [];
let cut = which === '끊김';
const server = createServer(async (q, r) => {
  const f = q.url.slice(1), site = `http://127.0.0.1:${server.address().port}/`;
  asked.push(f);
  if (which === '취소') for (const t = Date.now(); Date.now() - t < 11000 && !/도감열림/.test(text('log.txt')); ) await wait(50); // 다른 창을 보는 동안 소식이 오게
  if (which === '처음') for (const t = Date.now(); Date.now() - t < 11000 && !/로그인창/.test(text('log.txt')); ) await wait(50);
  if (f === 'app.json') return void r.end(JSON.stringify({ version: which === '고침' ? VERSION : '9.8.7', setup: 1, notes: ['새 구슬 하나가 늘었습니다', '설정에서 게임이 꺼지던 문제를 고쳤습니다'], files: Object.entries(next).map(([n, b]) => ({ name: n, url: site + n, size: b.length, sha256: sha(b) })) }));
  const b = next[f];
  if (!b) return void ((r.statusCode = 404), r.end());
  r.setHeader('content-length', b.length);
  for (let i = 0; i < b.length; i += 1 << 20) { // 받는 모습이 보이게 나눠 준다
    if (cut && f === 'game.pak' && i > b.length / 3) { cut = false; return void r.destroy(); }
    if (r.destroyed) return;
    r.write(b.subarray(i, i + (1 << 20))), await wait(f === 'game.pak' ? 60 : 5);
  }
  r.end();
});
await new Promise((r) => server.listen(0, '127.0.0.1', r));

if (look) fs.mkdirSync(look, { recursive: true });
const shot = (n) => (look ? [`shot ${path.join(look, `${path.basename(dir)}-${n}`)}`] : []);
const start = ['until #boot', 'wait 1', 'at 400 900', 'press 0', 'release 0', 'gone #boot'], ask = ['until #appTitle', 'wait 0.5', 'text #appTitle', 'text #appLead', 'text #appNotes', 'text [data-app="take"]', ...shot('ask')];
const take = 'click [data-app="take"]', stay = ['wait 60', 'say 안바뀜', 'quit'], done = [...start, 'wait 8', 'count #appSheet.hidden', 'say 다시켜짐', ...shot('again'), 'quit'];
const steps = {
  받기: [...start, ...ask, take, 'wait 1.5', 'text #appBar span', ...shot('take'), ...stay],
  끊김: [...start, ...ask, take, 'until #appSay.bad', 'text #appSay', ...shot('cut'), take, ...stay],
  고침: [...start, ...ask, take, ...stay],
  처음: [...start, 'until #loginSheet:not(.hidden) .lg-tabs', 'say 로그인창', 'wait 5', 'count #appSheet.hidden', 'click #loginSheet [data-lg="later"]', ...ask, 'count #loginSheet.hidden', 'click [data-app="later"]', 'wait 2', 'count #loginSheet.hidden', 'say 닫힌채', 'quit'],
  취소: [...start, 'click [data-open-codex]', 'wait 1', 'say 도감열림', 'wait 5', 'count #appSheet.hidden', 'click [data-close-codex]', ...ask, take, 'wait 1.5', 'text #appBar span', 'click [data-app="later"]', 'wait 2', 'text [data-app="later"]', 'click [data-app="later"]', 'wait 4', 'count #appSheet.hidden', 'say 닫힌채', 'quit'],
}[which];
const todo = at('todo.txt'), log = at('log.txt');
fs.writeFileSync(todo, steps.join('\n') + '\n');
const p = spawn(at('SHADOWS.exe'), [], { cwd: dir, env: { ...process.env, SHADOWS_TEST: '1', SHADOWS_DRIVE: todo, SHADOWS_LOG: log, SHADOWS_SIZE: '1600x900', SHADOWS_DATA: at('data/save.json'), SHADOWS_CLOUD: '9', SHADOWS_NEWS: `http://127.0.0.1:${server.address().port}/` }, stdio: 'ignore' });
p.on('error', (e) => (ok('켜진다', false, e.message), process.exit(1)));
let gone = false, before = ''; // 다시 켜지기 전까지 적은 것
p.on('close', () => (gone = true));
if (which !== '취소' && which !== '처음') { // 다시 켜진 것은 이 프로그램의 자식이 아니므로 적은 것을 보고 안다. 끝내며 바꿔 끼우기 전에 새 할 일을 놓는다
  for (const t = Date.now(); Date.now() - t < 90000 && !fs.existsSync(at('next/ready')) && !gone; ) await wait(5);
  before = text('log.txt'), fs.writeFileSync(todo, done.join('\n') + '\n');
  for (const t = Date.now(); Date.now() - t < 60000 && !/끝\s*$/.test(text('log.txt')); ) await wait(100);
} else for (const t = Date.now(); Date.now() - t < 90000 && !gone; ) await wait(100);

const s = before + text('log.txt'), paks = asked.filter((f) => f === 'game.pak').length, exes = asked.filter((f) => f === 'SHADOWS.exe').length, now = (f) => (fs.existsSync(at(f)) ? sha(fs.readFileSync(at(f))) : '');
if (which === '고침') ok('고친 파일임을 알린다', /#appTitle: 게임 파일 고치기/.test(s)), ok('바뀐 것만 받는다', exes === 1 && paks === 0, `${exes}, ${paks}`);
else ok('새 버전과 바뀐 점과 크기가 보인다', /#appTitle: 새 버전 9\.8\.7[\s\S]*새 구슬 하나가[\s\S]*업데이트\d+MB/.test(s));
if (which === '처음') ok('로그인 창을 닫은 뒤에 업데이트 창이 뜨고, 그것도 닫으면 둘 다 다시 뜨지 않는다', /로그인창[\s\S]*#appSheet\.hidden: 1[\s\S]*#appTitle[\s\S]*#loginSheet\.hidden: 1[\s\S]*#loginSheet\.hidden: 1[\s\S]*닫힌채/.test(s));
else if (which === '취소') {
  ok('다른 창을 보는 동안에는 기다린다', /#appSheet\.hidden: 1[\s\S]*#appTitle/.test(s));
  ok('받는 만큼 보인다', /#appBar span: \d+(\.\d)?MB \/ \d+MB/.test(s));
  ok('취소하면 받지 않고, 닫으면 다시 뜨지 않는다', !fs.existsSync(at('next/ready')) && now('game.pak') === sha(pak) && /later"\]: 나중에[\s\S]*#appSheet\.hidden: 1[\s\S]*닫힌채/.test(s));
} else {
  if (which === '받기') ok('받는 만큼 보인다', /#appBar span: \d+(\.\d)?MB \/ \d+MB/.test(s)), ok('한 번씩만 받는다', paks === 1 && exes === 1, `${exes}, ${paks}`);
  if (which === '끊김') ok('끊기면 알리고, 다시 누르면 못 받은 것만 받는다', /#appSay: 받지 못했습니다/.test(s) && paks === 2 && exes === 1, `${exes}, ${paks}`);
  ok('새 파일로 바뀌었다', now('SHADOWS.exe') === sha(next['SHADOWS.exe']) && now('game.pak') === sha(next['game.pak']) && !fs.existsSync(at('next')));
  ok('다시 켜졌다', /다시켜짐/.test(s) && !/안바뀜/.test(s));
  ok('SHADOW.net 을 거치지 않아도 이때만은 문을 지난다', (s.match(/문 \d/g) || []).join() === '문 0,문 1', (s.match(/문 \d/g) || []).join());
}
if (bad) console.log(s);
if (look) for (const f of fs.readdirSync(look)) if (f.startsWith(path.basename(dir) + '-') && !path.extname(f)) fs.writeFileSync(path.join(look, f + '.png'), png(fs.readFileSync(path.join(look, f)))), fs.rmSync(path.join(look, f));
server.close(), server.closeAllConnections(), p.kill();
await wait(700);
fs.rmSync(dir, { recursive: true, force: true });
console.log(which, bad ? '틀린 것이 있음' : '모두 맞음'), process.exit(bad ? 1 : 0);
