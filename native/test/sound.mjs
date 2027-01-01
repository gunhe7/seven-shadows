// 효과음 하나하나를 크롬과 C++ 에서 만들어 크기와 높이의 흐름을 견준다
//   node native/test/sound.mjs <결과를 둘 폴더> [이름 일부]
// 잡음이 섞인 소리라 파형은 늘 다르다. 0.1초마다의 크기(전체, 낮은 쪽, 높은 쪽)와 좌우를 데시벨로 견준다.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { execFileSync } from 'node:child_process';
import { OUT } from '../tools/build.mjs';
import { web } from './web.mjs';

const HERE = path.dirname(fileURLToPath(import.meta.url)), ROOT = path.resolve(HERE, '../..');
const [, , dir = path.join(OUT, 'sound'), only = ''] = process.argv;
fs.mkdirSync(dir, { recursive: true });
const src = fs.readFileSync(path.join(ROOT, 'src/sound.js'), 'utf8');
const names = [...src.slice(src.indexOf('const SFX = {'), src.indexOf('\n};', src.indexOf('const SFX = {'))).matchAll(/^ {2}(\w+):/gm)].map((m) => m[1]);
const skills = [...src.slice(src.indexOf('const SKILL = {'), src.indexOf('\n};', src.indexOf('const SKILL = {'))).matchAll(/^ {2}(\w+)[:(]/gm)].map((m) => m[1]);
const list = [
  ...names.map((n) => [n, 3, 'sfx', [n]]), ...skills.map((n) => ['skill-' + n, 5, 'skillSound', [n, 1, 1]]),
  ['slay', 5, 'slaySound', [true]], ['sprung', 6, 'sprungSound', [true]], ['portal', 6, 'portalSound', [2.6]],
  ['finale', 8, 'finaleSound', [{ win: true, kill: true }, { beat: 3.2, next: 0, hit: 1.6, title: 5 }]],
  ['coin', 3, 'coinSound', [[{ t: 0.9, s: 1, kind: 'bounce' }, { t: 1.2, s: 0.5, kind: 'bounce' }, { t: 1.4, s: 0.3, kind: 'wobble' }, { t: 1.8, s: 0.2, kind: 'rest' }]]],
].filter(([n]) => n.includes(only));

/** 0.1초마다 [전체, 300Hz 아래, 3000Hz 위, 왼쪽-오른쪽] 데시벨 */
function measure(L, R) {
  const o = [], dB = (v) => 10 * Math.log10(v + 1e-12), n = 4800;
  let lo = 0, lo2 = 0, h1 = 0;
  const a = 1 - Math.exp((-2 * Math.PI * 300) / 48000), b = 1 - Math.exp((-2 * Math.PI * 3000) / 48000);
  for (let i = 0; i + n <= L.length; i += n) {
    let all = 0, low = 0, high = 0, l = 0, r = 0;
    for (let k = i; k < i + n; k++) {
      const x = (L[k] + R[k]) / 2;
      lo += (x - lo) * a, lo2 += (lo - lo2) * a, h1 += (x - h1) * b;
      all += x * x, low += lo2 * lo2, high += (x - h1) * (x - h1), l += L[k] * L[k], r += R[k] * R[k];
    }
    o.push([dB(all / n), dB(low / n), dB(high / n), dB(l / n) - dB(r / n)]);
  }
  return o;
}
// -- 크롬 쪽: 소리 코드만 묶어, 스피커 없이 셈하는 자리(OfflineAudioContext)에서 만든다
const site = path.join(OUT, 'sound-web');
fs.mkdirSync(site, { recursive: true });
const { build } = await import('esbuild');
await build({ entryPoints: [path.join(ROOT, 'src/sound.js')], bundle: true, format: 'iife', globalName: 'S', outfile: path.join(site, 's.js'), define: { 'import.meta.env.BASE_URL': '"./"' }, logLevel: 'error' });
fs.writeFileSync(path.join(site, 'index.html'), '<!doctype html><title>s</title>');
const js = `(async () => {
  const text = await (await fetch('/s.js')).text(), out = {}, measure = ${measure};
  for (const [name, sec, f, args] of ${JSON.stringify(list)}) {
    let c;
    window.AudioContext = function () { c = new OfflineAudioContext(2, 48000 * (sec + 1), 48000); Object.defineProperty(c, 'currentTime', { value: 1 }); return c; };
    localStorage.clear();
    const s = new Function(text + ';return S')();
    s[f](...args); /* 누르개는 켠 직후에 잠깐 소리를 죽인다. 1초 뒤에 울리게 해 견준다 */
    if (!c) { out[name] = []; continue; }
    const b = await c.startRendering();
    out[name] = measure(b.getChannelData(0).subarray(48000), b.getChannelData(1).subarray(48000)).map((q) => q.map((v) => +v.toFixed(1)));
  }
  return JSON.stringify(out);
})()`.replace(/\n\s*/g, ' ');
// -- C++ 쪽
const pcm = (n) => path.join(dir, `${n}.f32`);
const file = path.join(dir, 'sound.txt');
fs.writeFileSync(file, ['until .v-home', 'wait 9', ...list.map(([n, sec, f, a]) => `sound "${pcm(n).replaceAll('\\', '/')}" ${sec} ${f} ${JSON.stringify(a)}`), 'quit'].join('\n'));
const [chrome, log] = await Promise.all([
  web(['js ' + js], dir, { site }),
  (async () => execFileSync(process.execPath, [path.join(HERE, 'play.mjs'), file, dir, '1280x720', '110'], { encoding: 'utf8' }))(),
]);
const A = JSON.parse(chrome.trim().split('\n').pop());
let bad = 0;
for (const [n] of list) {
  if (!fs.existsSync(pcm(n))) { console.log(n, 'C++ 에서 만들지 못함'), bad++; continue; }
  const d = new Float32Array(fs.readFileSync(pcm(n)).buffer.slice(0)), L = new Float32Array(d.length / 2), R = new Float32Array(d.length / 2);
  for (let i = 0; i < L.length; i++) (L[i] = d[i * 2]), (R[i] = d[i * 2 + 1]);
  const a = A[n], b = measure(L, R), top = Math.max(...a.map((q) => q[0]));
  const gap = [0, 1, 2, 3].map((k) => { const g = a.map((q, i) => (q[0] > Math.max(-60, top - 35) && b[i] ? b[i][k] - q[k] : null)).filter((v) => v !== null).sort((x, y) => x - y); return g.length ? g[g.length >> 1] : 0; });
  const most = Math.max(...a.map((q, i) => (q[0] > Math.max(-50, top - 25) && b[i] ? Math.abs(b[i][0] - q[0]) : 0)));
  const off = Math.abs(gap[0]) > 1.5 || Math.abs(gap[1]) > 2.5 || Math.abs(gap[2]) > 2.5 || Math.abs(gap[3]) > 2 || most > 6;
  if (off) bad++;
  if (process.env.LONG && off) console.log('   크롬 ' + a.slice(0, 22).map((q) => q[0].toFixed(0)).join(' ') + '\n   C++  ' + b.slice(0, 22).map((q) => q[0].toFixed(0)).join(' '));
  console.log(`${off ? '다름' : '같음'} ${n.padEnd(18)} 가장 큰 곳 ${top.toFixed(1)}dB, 차이 전체 ${gap[0].toFixed(1)} 낮은 ${gap[1].toFixed(1)} 높은 ${gap[2].toFixed(1)} 좌우 ${gap[3].toFixed(1)} 가장 먼 곳 ${most.toFixed(1)}`);
}
console.log(log.split('\n').filter((l) => /오류|죽음|모르는/.test(l)).join('\n'));
console.log(`${list.length}개 가운데 ${bad}개 다름`);
process.exit(0);
