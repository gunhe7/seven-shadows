// 설치 창의 그림을 게임에서 찍어 만든다: node native/tools/app/art.mjs
// 배경은 홈 화면의 회랑, 단추는 게임의 금속 단추다. 게임의 모습이 크게 바뀌었을 때만 다시 만든다
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { execFileSync, spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { OUT } from '../build.mjs';
import { pack } from '../../test/web.mjs';

const ART = path.join(path.dirname(fileURLToPath(import.meta.url)), 'art'), SITE = path.join(OUT, 'web'), TMP = path.join(OUT, 'art');
const CHROME = ['C:/Program Files/Google/Chrome/Application/chrome.exe', 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe'].find((f) => fs.existsSync(f));
const TYPE = { '.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.woff2': 'font/woff2', '.webp': 'image/webp', '.png': 'image/png', '.wasm': 'application/wasm' };
const nap = (ms) => new Promise((r) => setTimeout(r, ms));
await pack();
fs.mkdirSync(ART, { recursive: true }), fs.rmSync(TMP, { recursive: true, force: true }), fs.mkdirSync(TMP, { recursive: true });
const server = http.createServer((q, r) => {
  const f = path.join(SITE, decodeURIComponent(new URL(q.url, 'http://x').pathname).replace(/\/$/, '/index.html'));
  if (!f.startsWith(SITE) || !fs.existsSync(f)) return r.writeHead(404).end();
  r.writeHead(200, { 'Content-Type': TYPE[path.extname(f)] || 'application/octet-stream' }), r.end(fs.readFileSync(f));
});
await new Promise((ok) => server.listen(0, '127.0.0.1', ok));
const chrome = spawn(CHROME, ['--headless=new', '--remote-debugging-port=0', `--user-data-dir=${path.join(TMP, 'chrome')}`, '--hide-scrollbars', '--mute-audio', '--host-resolver-rules=MAP * ~NOTFOUND , EXCLUDE 127.0.0.1', '--window-size=1520,860', 'about:blank']);
const ws = new WebSocket(await new Promise((ok) => { let s = ''; chrome.stderr.on('data', (b) => { s += b; const m = s.match(/ws:\/\/\S+/); if (m) ok(m[0]); }); }));
await new Promise((ok) => (ws.onopen = ok));
let id = 0, session;
const wait = new Map();
ws.onmessage = (e) => { const m = JSON.parse(e.data); if (m.id) wait.get(m.id)(m.result), wait.delete(m.id); };
const send = (method, params = {}) => new Promise((ok) => { wait.set(++id, ok), ws.send(JSON.stringify({ id, method, params, sessionId: session })); });
const { targetId } = await send('Target.createTarget', { url: 'about:blank' });
session = (await send('Target.attachToTarget', { targetId, flatten: true })).sessionId;
const run = async (expression) => (await send('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true })).result?.value;
const shot = async (name, clip) => { const r = await send('Page.captureScreenshot', { format: 'png', ...(clip && { clip: { ...clip, scale: 1 } }) }); fs.writeFileSync(path.join(TMP, name), Buffer.from(r.data, 'base64')); };
await send('Emulation.setDeviceMetricsOverride', { width: 1840, height: 860, deviceScaleFactor: 1, mobile: false });
await send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/` });
await nap(2500);
await run(`document.body.dispatchEvent(new PointerEvent('pointerdown', { bubbles: true }))`);
for (let i = 0; i < 60 && (await run(`!!document.querySelector('#boot')`)); i++) await nap(300);
// 배경: 회랑만 남긴다
await run(`document.head.insertAdjacentHTML('beforeend', '<style>#lobbyHome, .toast, .hall-shade, canvas { visibility: hidden !important } .hall canvas { visibility: visible !important }</style>')`);
await nap(2500);
await shot('back.png', { x: Math.max(0, Math.round((1840 - (await run(`document.querySelector('.lb-side').offsetWidth`))) / 2) - 760), y: 0, width: 1520, height: 860 }); // 차원문이 가운데에 오게
// 단추: 바탕을 비우고 단추만 남겨 두 배 크기로
await send('Emulation.setDefaultBackgroundColorOverride', { color: { r: 0, g: 0, b: 0, a: 0 } });
await send('Emulation.setDeviceMetricsOverride', { width: 760, height: 430, deviceScaleFactor: 2, mobile: false });
await run(`document.body.innerHTML = '<div id="app"><div id="game"><button class="btn primary" style="position:fixed;left:200px;top:150px;width:230px;height:66px;font-size:22px;letter-spacing:.12em">설치</button></div></div>', document.documentElement.style.background = document.body.style.background = 'none'`);
await nap(600);
const clip = { x: 190, y: 140, width: 250, height: 86 };
await shot('go.png', clip);
await send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 300, y: 180 });
await nap(600);
await shot('go-hot.png', clip);
ws.close(), chrome.kill(), server.close();
const ff = (...a) => execFileSync('ffmpeg', ['-v', 'error', '-y', ...a]);
ff('-i', path.join(TMP, 'back.png'), '-q:v', '3', path.join(ART, 'back.jpg'));
for (const f of ['go.png', 'go-hot.png']) fs.copyFileSync(path.join(TMP, f), path.join(ART, f));
ff('-i', path.join(SITE, 'assets/logo.webp'), path.join(ART, 'logo.png'));
console.log(fs.readdirSync(ART).map((f) => `${f} ${fs.statSync(path.join(ART, f)).size}`).join('\n'));
process.exit(0);
