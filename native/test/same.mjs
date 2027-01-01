// 웹과 C++ 에 같은 일을 시키고 견준다: node native/test/same.mjs <시킬 말이 적힌 파일> <결과를 둘 폴더> [크기] [어긋남=1.5]
// tree 로 적은 요소의 자리를 하나씩 견주고, 찍은 화면은 <이름>.pair.png (웹, C++, 차이) 로 나란히 놓는다
import fs from 'node:fs';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { play } from './play.mjs';
import { web } from './web.mjs';

const [, , file, dir, size = '1920x1080', slack = '1.5'] = process.argv, name = path.basename(file, '.txt'), to = path.resolve(dir);
const lines = fs.readFileSync(file, 'utf8').split(/\r?\n/).filter(Boolean);
const [a, b] = await Promise.all([web(lines, path.join(to, 'web'), { size, name }), play(lines, to, { size, name, sec: 170 })]);
const INNER = /^(path|circle|rect|ellipse|line|polygon|polyline|g|use|stop|defs)\b/; // 그림(svg) 속은 C++ 이 자리를 세지 않는다
const rows = (s) => s.split('\n').map((l) => l.match(/^(\s*)([a-z][\w-]*[#.\w-]*) (?:\[([^\]]*)\] )?(-?[\d.]+),(-?[\d.]+) ([\d.]+)x([\d.]+)$/)).filter(Boolean).map((m) => ({ d: m[1].length, n: m[2], note: m[3] || '', r: [+m[4], +m[5], +m[6], +m[7]] })).filter((q) => !INNER.test(q.n));
const A = rows(a), B = rows(b.log);
// 이름으로 줄을 맞춘다 (한쪽에만 있는 것은 건너뛴다)
let i = 0, j = 0, off = 0, said = 0;
const key = (q) => q.d + q.n.replace(/\.(is|on|hot|v3|off|ready|live)[\w-]*/g, '');
while (i < A.length && j < B.length) {
  if (key(A[i]) !== key(B[j])) {
    let k = 1;
    for (; k < 60; k++) { if (B[j + k] && key(A[i]) === key(B[j + k])) { console.log('C++ 에만:', B.slice(j, j + k).map((q) => q.n).join(' ').slice(0, 200)), (j += k); break; } if (A[i + k] && key(A[i + k]) === key(B[j])) { console.log('웹에만:', A.slice(i, i + k).map((q) => q.n).join(' ').slice(0, 200)), (i += k); break; } }
    if (k === 60) i++, j++;
    continue;
  }
  const p = A[i++], q = B[j++], worst = Math.max(...p.r.map((v, k) => Math.abs(v - q.r[k])));
  if (worst > +slack && !(p.r[2] * p.r[3] === 0 && q.r[2] * q.r[3] === 0)) { off++; if (said++ < 60) console.log(`${' '.repeat(p.d)}${p.n}  웹 ${p.r.join(' ')}  C++ ${q.r.join(' ')}`); }
}
if (A.length) console.log(`요소 ${A.length}개 / ${B.length}개, 자리가 다른 것 ${off}개`);
for (const s of lines.filter((l) => l.startsWith('shot ')).map((l) => l.slice(5))) {
  const w = path.join(to, 'web', s + '.png'), n = path.join(to, s + '.png'), out = path.join(to, s + '.pair.png');
  if (!fs.existsSync(w) || !fs.existsSync(n)) { console.log('찍지 못함', s); continue; }
  execFileSync('ffmpeg', ['-y', '-loglevel', 'error', '-i', w, '-i', n, '-filter_complex', '[0]format=rgb24,split[a][a2];[1]format=rgb24,split[b][b2];[a2][b2]blend=all_mode=difference,eq=contrast=2[d];[a][b][d]vstack=inputs=3', out]);
}
const other = b.log.split('\n').filter((l) => l && !rows(l).length && !/^(찍음|끝)|\[(보임|숨음)/.test(l)).join('\n');
console.log('---- 웹:\n' + a.split('\n').filter((l) => l && !rows(l).length && !/^찍음/.test(l)).join('\n') + '\n---- C++:\n' + other + (b.err ? '\n---- 말썽:\n' + b.err.slice(0, 3000) : ''));
process.exit(0);
