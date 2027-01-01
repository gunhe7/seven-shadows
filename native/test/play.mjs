// 시험용 프로그램(play.exe)을 켜서 시킨 대로 해 보고, 찍은 화면을 PNG 로 바꾼다
//   node native/test/play.mjs <시킬 말이 적힌 파일> <결과를 둘 폴더> [크기=1920x1080] [초=60]
// 줄의 뜻은 drive.cpp 에 있다. store <이름> <값> 은 켜기 전에 저장해 둘 것 (localStorage). 창은 화면 밖에 뜨고, 진짜 서버에는 이어지지 않는다.
import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';
import { spawn } from 'node:child_process';
import { OUT } from '../tools/build.mjs';

const crcs = Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1; return n >>> 0; });
const crc = (b) => { let c = 0xffffffff; for (const v of b) c = crcs[(c ^ v) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
/** BGRA 점 -> PNG */
export function png(raw) {
  const w = raw.readInt32LE(0), h = raw.readInt32LE(4), out = Buffer.alloc(h * (w * 3 + 1));
  for (let y = 0, o = 0, i = 8; y < h; y++) { out[o++] = 0; for (let x = 0; x < w; x++, i += 4) (out[o++] = raw[i + 2]), (out[o++] = raw[i + 1]), (out[o++] = raw[i]); }
  const part = (t, d) => { const b = Buffer.alloc(12 + d.length); b.writeUInt32BE(d.length, 0), b.write(t, 4), d.copy(b, 8), b.writeUInt32BE(crc(b.subarray(4, 8 + d.length)), 8 + d.length); return b; };
  const head = Buffer.alloc(13);
  head.writeUInt32BE(w, 0), head.writeUInt32BE(h, 4), (head[8] = 8), (head[9] = 2);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), part('IHDR', head), part('IDAT', zlib.deflateSync(out, { level: 3 })), part('IEND', Buffer.alloc(0))]);
}
/** store 로 시작하는 줄들을 모은다 */
export const stored = (lines) => Object.fromEntries(lines.filter((l) => l.startsWith('store ')).map((l) => l.match(/^store (\S+) (.*)$/).slice(1)));
/** 계정을 따로 적지 않은 시험에 넣는, 이미 로그인해 둔 사람. 서버에는 없는 사람이라 인터넷이 끊긴 것과 같다 */
export const someone = (kept, cloud) => { if (!cloud && !('shadows-account' in kept)) kept['shadows-account'] = JSON.stringify({ uid: 'tester0000', code: 'TESTTESTTESTTEST', refresh: 'x', id: 'tester' }); return kept; };
/** lines 를 시키고 { log, err, code } 를 준다. 찍은 것은 dir 에 이름.png 로 남는다 */
export async function play(lines, dir, { size = '1920x1080', sec = 60, env = {}, name = 'run' } = {}) {
  fs.mkdirSync(dir, { recursive: true });
  const shots = [];
  const kept = someone(stored(lines), env.SHADOWS_CLOUD), text = lines.filter((l) => !l.startsWith('store ')).map((l) => l.replace(/^((?:keep|fill) .* \| )(\S+)$/, (_, q, n) => q + path.join(dir, n + '.word'))).map((l) => l.replace(/^(shot|pages|wav) (\S+)$/, (_, op, n) => { if (op === 'shot') shots.push(n); return `${op} ${path.join(dir, n)}${op === 'wav' ? '.wav' : ''}`; }));
  const file = path.join(dir, `${name}.run`), log = path.join(dir, `${name}.log`), data = path.join(dir, `${name}-save.json`);
  fs.writeFileSync(file, [...text, 'quit'].join('\n'));
  if (!env.SHADOWS_DATA) fs.rmSync(data, { force: true }), Object.keys(kept).length && fs.writeFileSync(data, JSON.stringify(kept));
  // 가짜 서버를 주지 않으면 아무도 없는 문으로 보낸다. 시험이 진짜 기록 서버에 닿지 않게
  const p = spawn(path.join(OUT, 'play.exe'), [], { env: { ...process.env, SHADOWS_TEST: '1', SHADOWS_DRIVE: file, SHADOWS_LOG: log, SHADOWS_SIZE: size, SHADOWS_DATA: data, SHADOWS_CLOUD: process.env.SHADOWS_CLOUD || '9', ...env }, stdio: ['ignore', 'pipe', 'pipe'] });
  let err = '';
  p.stderr.on('data', (b) => (err += b)), p.stdout.on('data', (b) => (err += b));
  const late = setTimeout(() => ((err += '\n시간이 다 되어 껐다'), p.kill()), sec * 1000);
  const code = await new Promise((ok) => p.on('close', ok));
  clearTimeout(late);
  for (const n of shots) { const f = path.join(dir, n); if (fs.existsSync(f)) fs.writeFileSync(f + '.png', png(fs.readFileSync(f))), fs.rmSync(f); }
  return { log: fs.existsSync(log) ? fs.readFileSync(log, 'utf8') : '', err, code };
}
if (process.argv[1] && import.meta.url.endsWith(path.basename(process.argv[1]))) {
  const [, , file, dir, size, sec] = process.argv;
  const r = await play(fs.readFileSync(file, 'utf8').split(/\r?\n/).filter(Boolean), path.resolve(dir), { size, sec: +sec || 60, name: path.basename(file, '.txt') });
  console.log(r.log + (r.err ? '---- 말썽\n' + r.err.slice(0, 6000) : '') + `끝난 값 ${r.code}`);
}
