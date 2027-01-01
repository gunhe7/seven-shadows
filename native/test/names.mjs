// 시험용 이름표 서버: PeerJS 의 서버(peerjs-server)를 흉내 내는 작은 서버. 인터넷에 닿지 않고 온라인 대전을 시험한다
import { createServer } from 'node:http';
import { createHash, randomUUID } from 'node:crypto';

const EXPIRE_MS = 1500; // 진짜는 5초. 시험이 빨리 끝나게 줄였다
/** 웹소켓 한 줄 */
function line(sock, hear, gone) {
  let buf = Buffer.alloc(0), parts = [];
  const frame = (op, d) => {
    const head = d.length < 126 ? Buffer.from([0x80 | op, d.length]) : d.length < 65536 ? Buffer.from([0x80 | op, 126, d.length >> 8, d.length & 255]) : Buffer.concat([Buffer.from([0x80 | op, 127, 0, 0, 0, 0]), (() => { const b = Buffer.alloc(4); b.writeUInt32BE(d.length); return b; })()]);
    if (!sock.destroyed) sock.write(Buffer.concat([head, d]));
  };
  sock.on('data', (d) => {
    buf = Buffer.concat([buf, d]);
    for (;;) {
      if (buf.length < 2) return;
      let n = buf[1] & 127, at = 2;
      if (n === 126) { if (buf.length < 4) return; (n = buf.readUInt16BE(2)), (at = 4); } else if (n === 127) { if (buf.length < 10) return; (n = Number(buf.readBigUInt64BE(2))), (at = 10); }
      const masked = buf[1] & 128;
      if (buf.length < at + (masked ? 4 : 0) + n) return;
      const mask = masked ? buf.subarray(at, at + 4) : null, body = Buffer.from(buf.subarray(at + (masked ? 4 : 0), at + (masked ? 4 : 0) + n)), op = buf[0] & 15, end = buf[0] & 128;
      if (mask) for (let i = 0; i < n; i++) body[i] ^= mask[i & 3];
      buf = buf.subarray(at + (masked ? 4 : 0) + n);
      if (op === 8) { frame(8, body); sock.end(); return; }
      if (op === 9) { frame(10, body); continue; }
      if (op === 10) continue;
      parts.push(body);
      if (end) { const s = Buffer.concat(parts).toString('utf8'); parts = []; try { hear(JSON.parse(s)); } catch (e) { console.log('이름표 서버: 읽지 못한 말', e.message); } }
    }
  });
  let shut = false;
  const over = () => { if (!shut) (shut = true), gone(); };
  sock.on('close', over), sock.on('error', over);
  return { send: (m) => frame(1, Buffer.from(JSON.stringify(m))), close: () => sock.destroy() };
}

/** 말의 값 몇 개를 엉뚱한 것으로 바꾼다. 나쁜 마음을 먹은 상대가 보낼 만한 것들이다 */
const ODD = [-1, 5, 10, 99, 1e9, -1e9, 1e308, 0.5, null, '', '없는것', [], {}, [[]], true, 'x'.repeat(300)];
function twist(m, rate) {
  if (Math.random() > rate || !m || typeof m !== 'object') return m;
  const c = structuredClone(m);
  for (let n = 1 + Math.floor(Math.random() * 4); n--;) {
    let o = c;
    for (let d = 0; d < 7; d++) {
      const keys = Object.keys(o), key = keys[Math.floor(Math.random() * keys.length)];
      if (key === undefined) break;
      if (o[key] && typeof o[key] === 'object' && Math.random() < 0.85) { o = o[key]; continue; }
      if (d < 2) break; // 연결이 쓰는 번호와 말의 종류는 그대로 둔다
      if (Math.random() < 0.12) delete o[key]; else o[key] = ODD[Math.floor(Math.random() * ODD.length)];
      break;
    }
  }
  return c;
}
export function startNames(port = 0, twisted = 0) {
  const wires = new Map();
  const people = new Map(), late = []; // 이름 -> { token, line }, 받을 사람이 아직 없는 말
  const log = [];
  const server = createServer((req, res) => {
    res.writeHead(200, { 'Access-Control-Allow-Origin': '*', 'Content-Type': 'text/plain' });
    res.end(/\/peerjs\/id/.test(req.url) ? randomUUID() : 'ok');
  });
  const pass = (m) => { const to = people.get(m.dst); if (!to) return false; to.line.send(m); return true; };
  server.on('upgrade', (req, sock) => {
    const q = new URL(req.url, 'http://x').searchParams, id = q.get('id'), token = q.get('token');
    sock.setNoDelay(true);
    const pipe = req.url.startsWith('/wire');
    sock.write(`HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ${createHash('sha1').update(`${req.headers['sec-websocket-key']}258EAFA5-E914-47DA-95CA-C5AB0DC85B11`).digest('base64')}\r\n\r\n`);
    if (pipe) { // C++ 게임끼리 시험할 때 두 컴퓨터를 직접 잇는 줄을 흉내 낸다
      const key = q.get('key'), w = wires.get(key) || {};
      wires.set(key, w);
      const mine = q.get('side'), yours = mine === 'a' ? 'b' : 'a';
      w[mine] = line(sock, (m) => w[yours]?.send(twisted ? twist(m, twisted) : m), () => { wires.delete(key), w[yours]?.close(); });
      if (w[yours]) w.a.send({ t: 'open' }), w.b.send({ t: 'open' });
      return;
    }
    const me = { token };
    me.line = line(sock, (m) => {
      if (m.type === 'HEARTBEAT') return;
      log.push(`${m.type} ${id} -> ${m.dst}`);
      const x = { type: m.type, src: id, dst: m.dst, payload: m.payload };
      if (!pass(x) && m.type !== 'LEAVE') late.push({ at: Date.now(), x, from: me });
    }, () => { if (people.get(id) === me) people.delete(id), log.push(`- ${id}`); });
    const was = people.get(id);
    if (was && was.token !== token) { log.push(`taken ${id}`), me.line.send({ type: 'ID-TAKEN', payload: { msg: 'ID is taken' } }), setTimeout(() => sock.end(), 50); return; }
    people.set(id, me), log.push(`+ ${id}`), me.line.send({ type: 'OPEN' });
    for (let i = 0; i < late.length;) if (late[i].x.dst === id) me.line.send(late.splice(i, 1)[0].x); else i++;
  });
  const timer = setInterval(() => {
    const told = new Set();
    for (let i = 0; i < late.length;) {
      if (Date.now() - late[i].at < EXPIRE_MS) { i++; continue; }
      const { x, from } = late.splice(i, 1)[0], k = `${x.src} ${x.dst}`;
      if (!told.has(k)) told.add(k), from.line.send({ type: 'EXPIRE', src: x.dst, dst: x.src });
    }
  }, 200);
  return new Promise((done) => server.listen(port, '127.0.0.1', () => done({ port: server.address().port, url: `http://127.0.0.1:${server.address().port}`, people, log, cut: () => { for (const w of [...wires.values()]) w.a?.close(), w.b?.close(); }, drop: (id) => people.get(id)?.line.close(), close: () => (clearInterval(timer), server.closeAllConnections?.(), server.close()) })));
}
