// 웹 게임에 같은 일을 시켜 보고 화면을 찍는다. C++ 프로그램(play.mjs)과 나란히 견주려는 것
//   node native/test/web.mjs <시킬 말이 적힌 파일> <결과를 둘 폴더> [크기=1920x1080]
// dist 가 아니라 따로 묶어 둔 것(OUT/web)을 보이지 않는 크롬에서 연다. 바깥 서버로 나가는 길은 모두 막는다.
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { OUT } from '../tools/build.mjs';
import { stored, someone } from './play.mjs';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..'), SITE = path.join(OUT, 'web');
const CHROME = ['C:/Program Files/Google/Chrome/Application/chrome.exe', 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe'].find((f) => fs.existsSync(f));
const TYPE = { '.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.woff2': 'font/woff2', '.webp': 'image/webp', '.png': 'image/png', '.wasm': 'application/wasm', '.webmanifest': 'application/json' };
const nap = (ms) => new Promise((r) => setTimeout(r, ms));

/** 웹 게임을 묶는다 (고친 것이 있을 때만) */
export async function pack() {
  const age = (d) => fs.readdirSync(d, { withFileTypes: true }).reduce((t, e) => Math.max(t, e.isDirectory() ? age(path.join(d, e.name)) : fs.statSync(path.join(d, e.name)).mtimeMs), 0);
  const made = path.join(SITE, 'index.html');
  if (fs.existsSync(made) && fs.statSync(made).mtimeMs > Math.max(age(path.join(ROOT, 'src')), age(path.join(ROOT, 'public')), fs.statSync(path.join(ROOT, 'index.html')).mtimeMs)) return;
  const { build } = await import('vite');
  await build({ root: ROOT, logLevel: 'error', build: { outDir: SITE, emptyOutDir: true } });
}
function swapped(names, cloud) {
  const swap = (u) => String(u).replace(':443', '').replace('wss://0.peerjs.com', `ws://127.0.0.1:${names}`).replace('https://0.peerjs.com', `http://127.0.0.1:${names}`).replace(/^https:..\w+.googleapis.com/, `http://127.0.0.1:${cloud}`);
  const W = window.WebSocket, f = window.fetch.bind(window);
  window.WebSocket = class extends W { constructor(u, ...r) { super(swap(u), ...r); } };
  window.fetch = (u, ...r) => f(typeof u === 'string' ? swap(u) : u, ...r);
}
export async function web(lines, dir, { size = '1920x1080', name = 'web', storage = {}, site = SITE, names = 0, cloud = 0 } = {}) {
  if (site === SITE) await pack();
  storage = someone({ ...stored(lines), ...storage }, cloud), lines = lines.filter((l) => !l.startsWith('store '));
  fs.mkdirSync(dir, { recursive: true });
  const server = http.createServer((q, r) => {
    const f = path.join(site, decodeURIComponent(q.url.split('?')[0]).replace(/\/$/, '/index.html'));
    if (!f.startsWith(site) || !fs.existsSync(f)) return void ((r.statusCode = 404), r.end());
    r.setHeader('Content-Type', TYPE[path.extname(f)] || 'application/octet-stream'), fs.createReadStream(f).pipe(r);
  });
  await new Promise((ok) => server.listen(0, '127.0.0.1', ok));
  const at = `http://127.0.0.1:${server.address().port}/`, [w, h] = size.split('x').map(Number);
  const home = fs.mkdtempSync(path.join(OUT, 'chrome-'));
  const chrome = spawn(CHROME, ['--headless=new', '--no-first-run', '--use-angle=d3d11', '--mute-audio', '--autoplay-policy=no-user-gesture-required', '--disable-features=WebRtcHideLocalIpsWithMdns', '--host-resolver-rules=MAP * ~NOTFOUND , EXCLUDE 127.0.0.1', '--remote-debugging-port=0', `--user-data-dir=${home}`, `--window-size=${w},${h}`, 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
  let said = '';
  const url = await new Promise((ok) => chrome.stderr.on('data', (b) => { said += b; const m = said.match(/DevTools listening on ws:\/\/([^/]+)/); if (m) ok(m[1]); }));
  let page;
  for (let i = 0; i < 50 && !page; i++) { page = (await (await fetch(`http://${url}/json`)).json()).find((t) => t.type === 'page'); if (!page) await nap(100); }
  const ws = new WebSocket(page.webSocketDebuggerUrl), wait = new Map(), log = [];
  await new Promise((ok) => (ws.onopen = ok));
  let id = 0;
  const send = (method, params = {}) => new Promise((ok, no) => { wait.set(++id, [ok, no]), ws.send(JSON.stringify({ id, method, params })); });
  ws.onmessage = (e) => { const m = JSON.parse(e.data); if (m.id) { const [ok, no] = wait.get(m.id); wait.delete(m.id), m.error ? no(new Error(m.error.message)) : ok(m.result); } else if (m.method === 'Runtime.exceptionThrown') log.push('오류: ' + (m.params.exceptionDetails.exception?.description || m.params.exceptionDetails.text)); };
  await send('Page.enable'), await send('Runtime.enable');
  await send('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: 1, mobile: false });
  if (Object.keys(storage).length) await send('Page.addScriptToEvaluateOnNewDocument', { source: `for (const [k, v] of Object.entries(${JSON.stringify(storage)})) if (localStorage.getItem(k) === null) localStorage.setItem(k, v);` });
  // 바깥의 이름표 서버와 기록 서버 대신 이 컴퓨터의 시험용 서버로 보낸다
  if (names || cloud) await send('Page.addScriptToEvaluateOnNewDocument', { source: `(${swapped})(${names}, ${cloud})` });
  await send('Page.navigate', { url: at });
  const run = async (expression) => { const r = await send('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true }); if (r.exceptionDetails) log.push('식 오류: ' + (r.exceptionDetails.exception?.description || r.exceptionDetails.text)); return r.result?.value; };
  const mouse = (type, x, y, button = 'left') => send('Input.dispatchMouseEvent', { type, x, y, button: type === 'mouseMoved' ? 'none' : button, clickCount: type === 'mouseMoved' ? 0 : 1 });
  const find = (q) => run(`(() => { for (const e of document.querySelectorAll(${JSON.stringify(q)})) { const r = e.getBoundingClientRect(); if (r.width && r.height && getComputedStyle(e).visibility !== 'hidden') return [r.x + r.width / 2, r.y + r.height / 2]; } return null; })()`);
  let X = 0, Y = 0;
  const KEY = { Escape: 27, Enter: 13, Space: 32, ArrowLeft: 37, ArrowRight: 39, ArrowUp: 38, ArrowDown: 40 };
  for (const l of lines) {
    const sp = l.indexOf(' '), op = sp < 0 ? l : l.slice(0, sp), a = sp < 0 ? '' : l.slice(sp + 1);
    if (!l || l[0] === '#') continue;
    if (op === 'wait') await nap(+a * 1000);
    else if (op === 'until' || op === 'gone') { const end = Date.now() + 30000; let ok = false; while (!ok && Date.now() < end) { ok = !!(await find(a)) === (op === 'until'); if (!ok) await nap(50); } if (!ok) log.push(`${op}: ${a} 안 됨`); }
    else if (op === 'click') { const p = await find(a); if (!p) { log.push('없음: ' + a); continue; } [X, Y] = p; await mouse('mouseMoved', X, Y), await mouse('mousePressed', X, Y), await mouse('mouseReleased', X, Y), await nap(30); }
    else if (op === 'coach') { for (let n = +a, old = null, still = 0, end = Date.now() + 25000; n > 0; await nap(40)) { const p = await find('.co-pin .co-ring'); if (Date.now() > end) { log.push('길잡이가 없음'); break; } if (!p || !old || Math.abs(p[0] - old[0]) + Math.abs(p[1] - old[1]) > 2) { old = p, still = Date.now(); continue; } if (Date.now() - still < 350) continue; [X, Y] = p, await mouse('mouseMoved', X, Y), await mouse('mousePressed', X, Y), await mouse('mouseReleased', X, Y), (old = null), n--, (end = Date.now() + 25000), await nap(300); } }
    else if (op === 'drag') { const hold = a.endsWith(' hold'), [from, to] = a.replace(/ hold$/, '').split(' | '), spot = async (q) => (/^[\d.]+ [\d.]+$/.test(q) ? q.split(' ').map(Number) : await find(q)), p = await spot(from), q = await spot(to); if (!p || !q) { log.push('없음: ' + a); continue; } const go = (type, x, y) => send('Input.dispatchMouseEvent', { type, x, y, button: 'left', buttons: 1, clickCount: 1 }); await mouse('mouseMoved', ...p), await go('mousePressed', ...p); for (let i = 1; i <= 8; i++) await nap(40), await go('mouseMoved', p[0] + ((q[0] - p[0]) * i) / 8, p[1] + ((q[1] - p[1]) * i) / 8); await nap(40), ([X, Y] = q); if (!hold) await mouse('mouseReleased', X, Y); }
    else if (op === 'at') { [X, Y] = a.split(' ').map(Number); await mouse('mouseMoved', X, Y); }
    else if (op === 'press') await mouse('mousePressed', X, Y, a === '2' ? 'right' : 'left');
    else if (op === 'release') await mouse('mouseReleased', X, Y, a === '2' ? 'right' : 'left');
    else if (op === 'turn') await send('Input.dispatchMouseEvent', { type: 'mouseWheel', x: X, y: Y, deltaX: 0, deltaY: +a });
    else if (op === 'tap') for (const type of ['keyDown', 'keyUp']) await send('Input.dispatchKeyEvent', { type, code: a, key: a === 'Space' ? ' ' : a, windowsVirtualKeyCode: KEY[a] || 0 });
    else if (op === 'type') await send('Input.insertText', { text: a });
    else if (op === 'shot') { const s = await send('Page.captureScreenshot', { format: 'png' }); fs.writeFileSync(path.join(dir, `${a}.png`), Buffer.from(s.data, 'base64')), log.push('찍음 ' + a); }
    else if (op === 'tree') log.push(await run(`(() => { const o = []; const go = (e, d) => { const r = e.getBoundingClientRect(), f = (v) => v.toFixed(1), c = e.tagName.toLowerCase() + (e.id ? '#' + e.id : '') + [...e.classList].map((q) => '.' + q).join(''); o.push(' '.repeat(d * 2) + c + ' ' + f(r.x) + ',' + f(r.y) + ' ' + f(r.width) + 'x' + f(r.height)); for (const k of e.children) go(k, d + 1); }; const e = document.querySelector(${JSON.stringify(a)}); if (e) go(e, 0); return o.join('\\n'); })()`));
    else if (op === 'keep') { const [q, n] = a.split(' | '); fs.writeFileSync(path.join(dir, n + '.word'), await run(`document.querySelector(${JSON.stringify(q)}).textContent`)); }
    else if (op === 'fill') { const [q, n] = a.split(' | '), f = path.join(dir, n + '.word'); while (!fs.existsSync(f) || !fs.readFileSync(f, 'utf8')) await nap(200); [X, Y] = await find(q), await mouse('mouseMoved', X, Y), await mouse('mousePressed', X, Y), await mouse('mouseReleased', X, Y), await send('Input.insertText', { text: fs.readFileSync(f, 'utf8') }); }
    else if (op === 'deaf') log.push('웹에는 없는 명령: deaf');
    else if (op === 'text') log.push(`${a}: ${await run(`document.querySelector(${JSON.stringify(a)})?.textContent`)}`);
    else if (op === 'count') log.push(`${a}: ${await run(`document.querySelectorAll(${JSON.stringify(a)}).length`)}`);
    else if (op === 'style') { const b = a.lastIndexOf('|'); log.push(`${a}: ${await run(`(() => { const e = document.querySelector(${JSON.stringify(a.slice(0, b))}); return e ? getComputedStyle(e).getPropertyValue(${JSON.stringify(a.slice(b + 1))}) : '(없음)'; })()`)}`); }
    else if (op === 'js') log.push(String(await run(a)));
  }
  ws.close(), chrome.kill(), server.close(), server.closeAllConnections();
  await new Promise((ok) => (chrome.exitCode === null ? chrome.on('exit', ok) : ok()));
  for (let i = 0; i < 20; i++) { try { fs.rmSync(home, { recursive: true, force: true }); break; } catch { await nap(200); } }
  return log.join('\n') + '\n';
}
if (process.argv[1] && import.meta.url.endsWith(path.basename(process.argv[1]))) {
  const [, , file, dir, size] = process.argv;
  console.log(await web(fs.readFileSync(file, 'utf8').split(/\r?\n/).filter(Boolean), path.resolve(dir), { size, name: path.basename(file, '.txt') }));
  process.exit(0);
}
