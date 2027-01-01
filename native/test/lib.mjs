// 실행기 시험: lib.js 를 node 와 C++ 로 돌려 줄마다 견준다: node native/tools/build.mjs lib; node native/test/lib.mjs
import { spawnSync } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { OUT } from '../tools/build.mjs';
const here = path.dirname(fileURLToPath(import.meta.url));
const run = (cmd, args) => { const r = spawnSync(cmd, args, { encoding: 'utf8', maxBuffer: 1 << 26 }); if (r.status) console.log(path.basename(cmd), r.status, r.stderr.slice(0, 500)); return r.stdout.trim().split(/\r?\n/); };
const a = run('node', [path.join(here, 'lib.js')]), b = run(path.join(OUT, 'lib.exe'), []);
let bad = 0;
for (let i = 0; i < Math.max(a.length, b.length); i++) if (a[i] !== b[i]) bad++, bad < 12 && console.log(`node ${(a[i] || '').slice(0, 700)}\nC++  ${(b[i] || '').slice(0, 700)}\n`);
console.log(`${a.length}줄, 다른 줄 ${bad}`);
process.exit(bad ? 1 : 0);
