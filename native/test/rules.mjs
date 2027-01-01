// 규칙과 컴퓨터 상대를 node 와 C++ 로 돌려 글자까지 견준다: node native/test/rules.mjs [판 수] [씨앗 ...]
import { spawn } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { OUT } from '../tools/build.mjs';
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..'), [games = '8', ...seeds] = process.argv.slice(2);
const run = (cmd, args) => new Promise((ok) => { const t0 = Date.now(), p = spawn(cmd, args, { cwd: root }); let s = '', e = ''; p.stdout.on('data', (b) => (s += b)), p.stderr.on('data', (b) => (e += b)), p.on('close', (code) => ok({ s, e, code, ms: Date.now() - t0 })); });
const dice = (seed) => `data:text/javascript,${encodeURIComponent(`let a=${seed};Math.random=()=>{a=(a+0x6D2B79F5)|0;let t=Math.imul(a^(a>>>15),a|1);t^=t+Math.imul(t^(t>>>7),t|61);return((t^(t>>>14))>>>0)/4294967296};const L=console.log;console.log=(...x)=>L(...x.map((v)=>typeof v==='string'?v:JSON.stringify(v)))`)}`;
let bad = 0;
await Promise.all((seeds.length ? seeds : ['1', '2', '3']).map(async (seed) => {
  const [a, b] = await Promise.all([run('node', ['--import', dice(seed), 'tools/simulate.mjs', games]), run(path.join(OUT, 'rules.exe'), [seed, games])]);
  const same = a.s.trim() === b.s.trim() && a.s.trim();
  console.log(`씨앗 ${seed}: ${same ? '같음' : '다름'} (node ${a.ms}ms, C++ ${b.ms}ms) ${b.e.trim()}`);
  if (!same) bad++, console.log('  node', a.s.slice(0, 700), a.e.slice(0, 400)), console.log('  C++ ', b.s.slice(0, 700));
}));
process.exit(bad ? 1 : 0);
