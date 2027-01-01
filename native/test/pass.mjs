// 게임이 SHADOW.net 을 거쳐야만 켜지는지: node native/test/pass.mjs
// 이름만 다른 작은 프로그램들로 본다. 진짜 게임, 진짜 SHADOW.net, 진짜 등록에는 닿지 않는다
import fs from 'node:fs';
import path from 'node:path';
import { execFileSync, spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { OUT, ZIG } from '../tools/build.mjs';

const GAME = 'SHADOWS.exe', ID = 'shadows', SRC = 'src/app';
const HOME = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..'), dir = path.join(OUT, 'pass'), at = (f) => path.join(dir, f), log = at('log.txt'), NET = 'SHADOW.net.exe', KEY = `Software\\SHADOW.net.Test\\pass-${ID}-${process.pid}`;
let bad = 0;
const ok = (what, yes, more = '') => { if (!yes) bad++; console.log(`${yes ? '  맞음' : '  틀림 !!'}  ${what}${more ? `  (${more})` : ''}`); };
const wait = (ms) => new Promise((r) => setTimeout(r, ms)), lines = () => (fs.existsSync(log) ? fs.readFileSync(log, 'utf8').split('\n').filter(Boolean) : []);
const run = (exe, args = [], more = {}) => spawnSync(at(exe), args, { cwd: dir, env: { ...process.env, PASS_LOG: log, ...more }, windowsHide: true, timeout: 25000 });
/** 켜고, 그 뒤에 적힌 줄들을 준다 */
const told = async (exe, args, more, n = 1) => { const was = lines().length; run(exe, args, more); for (let i = 0; i < 100 && lines().length < was + n; i++) await wait(50); return lines().slice(was); };
const reg = (...a) => execFileSync('reg', a, { stdio: 'ignore' });

fs.rmSync(dir, { recursive: true, force: true }), fs.mkdirSync(at('app'), { recursive: true });
const made = spawnSync(ZIG, ['c++', '-target', 'x86_64-windows-gnu', '-std=c++20', '-O1', '-DUNICODE', '-D_UNICODE', '-municode', `-I${path.join(HOME, SRC)}`, path.join(HOME, 'test/pass.cpp'), path.join(HOME, SRC, 'pass.cpp'), '-o', at(GAME), '-luser32', '-lshell32', '-ladvapi32', '-lbcrypt'], { env: { ...process.env, ZIG_GLOBAL_CACHE_DIR: path.join(OUT, 'zig'), ZIG_LOCAL_CACHE_DIR: path.join(OUT, 'zig') }, encoding: 'utf8' });
if (made.status) console.log(made.stderr), process.exit(1);
for (const f of [NET, 'other.exe', `app/${NET}`]) fs.copyFileSync(at(GAME), at(f));
try {
  ok('직접 켜면 막는다', (await told(GAME, []))[0] === '0 ');
  ok('다른 프로그램이 켜도 막는다', (await told('other.exe', ['run', at(GAME)]))[0] === '0 ');
  ok('SHADOW.net 이 켜면 켜진다', (await told(NET, ['run', at(GAME)]))[0] === '1 ');
  ok('지어낸 표로는 켜지지 않는다', (await told(GAME, ['/again', '0123456789abcdef0123456789abcdef']))[0]?.startsWith('0 '));
  const own = await told(GAME, ['again'], { PASS_NAP: '900' }, 2);
  ok('새 버전으로 바뀌며 스스로 다시 켜진다 (켠 쪽이 먼저 끝나도)', /^1 \/again [0-9a-f]{32}$/.test(own[0] || ''), (own[0] || '').slice(0, 16));
  ok('표가 살아 있어도 두 번은 쓰지 못한다', own[1] === '0 twice', own[1]);
  ok('한 번 쓴 표로는 다시 켜지지 않는다', (await told(GAME, (own[0] || '').split(' ').slice(1)))[0]?.startsWith('0 '));
  ok('SHADOW.net 이 없으면 없다고 안다', (await told(GAME, ['net', KEY]))[0] === 'net -');
  reg('add', `HKCU\\${KEY}`, '/v', 'InstallLocation', '/t', 'REG_SZ', '/d', at('nowhere'), '/f');
  ok('적혀 있어도 파일이 없으면 없다고 안다', (await told(GAME, ['net', KEY]))[0] === 'net -');
  reg('add', `HKCU\\${KEY}`, '/v', 'InstallLocation', '/t', 'REG_SZ', '/d', at('app'), '/f');
  const went = await told(GAME, ['net', KEY], {}, 2);
  ok('있으면 이 게임의 쪽으로 연다', went[0] === `net ${NET}` && went[1]?.slice(2) === `/open ${ID}`, went.join(' | '));
} finally {
  try { reg('delete', `HKCU\\${KEY}`, '/f'); } catch { /* 적지 못했다 */ }
}
await wait(300), fs.rmSync(dir, { recursive: true, force: true });
console.log(bad ? '틀린 것이 있음' : '모두 맞음'), process.exit(bad ? 1 : 0);
