// 렉을 찾는다: 게임을 켜서 시킨 대로 하는 동안 장면마다 걸린 시간을 모두 적고, 일마다 고르기와 가장 길게 멈춘 장면, 그때 지나던 곳을 보여 준다
//   node native/test/lag.mjs <시킬 말이 적힌 파일> <결과를 둘 폴더> [크기=1920x1080] [초=120]
import fs from 'node:fs';
import path from 'node:path';
import { play } from './play.mjs';
const [, , file, dir, size = '1920x1080', sec = '120'] = process.argv, name = path.basename(file, '.txt'), to = path.join(path.resolve(dir), name + '.trace'), spy = to + '.spy';
for (const f of [to, spy]) fs.rmSync(f, { force: true });
const r = await play(fs.readFileSync(file, 'utf8').split(/\r?\n/).filter(Boolean), path.resolve(dir), { size, sec: +sec, name, env: { SHADOWS_TRACE: to, SHADOWS_SPY: spy, ...(process.env.SHADOWS_HIGH ? { SHADOWS_HIGH: '1' } : {}) } });
const LAP = ['게임', '스타일', '3D', '메뉴', '합치기', '내보내기', '청소'];
const seen = new Map();
if (fs.existsSync(spy)) for (const l of fs.readFileSync(spy, 'utf8').split('\n')) { const [f, , ...at] = l.split('\t'); if (at.length) (seen.get(+f) || seen.set(+f, []).get(+f)).push(at); }
/** 멈춘 동안 본 것을 간추린다: 가장 안쪽의 바깥 모듈 하나와 우리 함수 몇 개 */
const where = (list) => {
  const count = new Map();
  for (const at of list) {
    const mine = at.filter((n) => n.startsWith('play!') && !/::operator\(\)|__invoke|std::|_Func|wWinMain|CRTStartup|WinMain/.test(n)).map((n) => n.slice(5).replace(/\(.*$/, '')), out = at[0].startsWith('play!') ? '' : at.find((n) => !/^(ntdll|KERNELBASE|win32u)!/.test(n)) || at[0];
    const k = [out.slice(0, 60), ...mine.slice(0, 5)].filter(Boolean).join(' < ');
    count.set(k, (count.get(k) || 0) + 1);
  }
  return [...count].sort((a, b) => b[1] - a[1]).slice(0, 3).map(([k, n]) => `            ${String(Math.round((n / list.length) * 100)).padStart(3)}% ${k.slice(0, 260)}`);
};
const rows = [], inks = new Map();
let now = '켜기', all = [];
const end = () => { if (all.length) rows.push([now, all]); all = []; };
for (const l of fs.readFileSync(to, 'utf8').split('\n')) {
  if (l.startsWith('# ')) { end(), now = l.slice(2); continue; }
  if (l.startsWith('@ ')) { const [, f, a, ...r] = l.split(' '); inks.set(+f, `칠 ${a}천점 ${r.slice(0, 5).join(' ')}`); continue; }
  const v = l.split(' ').map(Number);
  if (v.length === 10) all.push(v);
}
end();
const ms = (a) => a.toFixed(1).padStart(6);
for (const [what, l] of rows) {
  const t = l.reduce((s, v) => s + v[2], 0);
  if (t < 60) continue;
  const d = l.map((v) => v[2]).sort((a, b) => a - b), at = (k) => d[Math.min(d.length - 1, Math.floor(d.length * k))], bad = l.filter((v) => v[2] > 25).sort((a, b) => b[2] - a[2]);
  if (!bad.length && t < 900) continue;
  console.log(`${what.slice(0, 34).padEnd(34)} ${(t / 1000).toFixed(1).padStart(5)}초 ${(l.length / t * 1000).toFixed(0).padStart(4)}fps 가운데 ${ms(at(0.5))} 99% ${ms(at(0.99))} 길게 ${ms(d[d.length - 1])} 25ms 넘음 ${bad.length}번`);
  for (const v of bad.slice(0, +process.env.MANY || 3)) {
    const parts = v.slice(3), sum = parts.reduce((a, b) => a + b, 0);
    console.log(`      [${v[0]}] ${v[2].toFixed(0)}ms: ` + parts.map((x, i) => [x, LAP[i]]).filter(([x]) => x > 2).sort((a, b) => b[0] - a[0]).map(([x, n]) => `${n} ${x.toFixed(0)}`).join(', ') + (v[2] - sum > 4 ? `, 그 밖 ${(v[2] - sum).toFixed(0)}` : '') + (inks.has(v[0]) ? ' | ' + inks.get(v[0]) : ''));
    for (const f of [v[0] - 1, v[0]]) if (seen.has(f)) { console.log(where(seen.get(f)).join('\n')); break; }
  }
}
if (r.code) console.log('끝난 값', r.code, r.err.slice(0, 400));
