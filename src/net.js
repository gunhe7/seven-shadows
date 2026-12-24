// 온라인 대전: PeerJS(WebRTC) 로 두 브라우저를 직접 연결한다. 별도 서버 없음.
// 방장(host) = P1. 방장 브라우저가 게임 규칙을 실행하는 권한자이고,
// 참가자(guest) = P2 는 행동을 방장에게 보내고, 자기에게 보여도 되는 부분만 지운 상태를 받는다.
import Peer from 'peerjs';

export const PREFIX = 'seven-shadows-v5-'; // 끝 숫자: 주고받는 방식이나 규칙이 달라지면 올린다 (옛 버전과는 만나지 않는다)
const ALPHABET = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'; // 헷갈리는 0/O, 1/I 제외
export const makeCode = () => Array.from({ length: 5 }, () => ALPHABET[Math.floor(Math.random() * ALPHABET.length)]).join('');
export const cleanCode = (s) => String(s || '').toUpperCase().replace(/[^A-Z0-9]/g, '').slice(0, 5);

export const OPTS = { debug: 0 };
/** 이름을 완전히 내놓는다. destroy() 도 'disconnected' 를 알리므로, 다시 잇는 처리를 먼저 떼지 않으면
 *  그 이름으로 되살아나 창을 닫을 때까지 붙잡고 있는다 (대기실이면 아무도 새로 만나지 못한다) */
export const quit = (p) => {
  p.removeAllListeners('disconnected');
  if (!p.destroyed) p.destroy();
};

export const CONN = { reliable: true, serialization: 'json' };
const PING_MS = 2000; // 살아 있다는 신호
const DEAD_MS = 8000; // 이만큼 아무 소식이 없으면 끊긴 것으로 보고 다시 잇기 시작한다
const PIECE = 4000; // 한 번에 보내는 글자 수. PeerJS 는 한 덩이가 16300 바이트를 넘으면 보내지 않고 오류를 낸다 (한글은 글자당 3바이트)

/**
 * 끊겨도 이어지는 연결. 연결이 끊기면 참가자가 방장의 이름으로 다시 찾아가고, 서로 어디까지 받았는지 맞춘 뒤 못 받은 말만 다시 보낸다.
 * 그래서 게임 쪽은 끊긴 동안 보낸 말도 순서대로 정확히 한 번씩 받는다.
 *  - onLost(ms)    끊겼다. ms 안에 다시 잇지 못하면 끝난다
 *  - onBack()      다시 이었다
 *  - onClose(why)  끝났다. 'left' = 상대가 나갔다, 'lost' = 끝내 다시 잇지 못했다
 *  - graceMs()     지금 끊기면 얼마나 기다릴지
 */
function lasting(peer, first, { host, onData, onClose, onLost = () => {}, onBack = () => {}, graceMs = () => 10000 }) {
  const other = first.peer;
  let conn = null;
  let ready = false; // 서로 받은 곳을 맞췄다 (이때부터 바로 보낸다)
  let lost = 0; // 끊긴 시각
  let grace = 0;
  let closed = false;
  let heard = Date.now();
  let beat = Date.now();
  let seq = 0; // 내가 매긴 마지막 번호
  let got = 0; // 끝까지 받은 상대의 마지막 번호
  let out = []; // 상대가 받았다고 하지 않은 말 { n, text }
  let parts = [];

  const raw = (m) => conn && conn.open && conn.send(m);
  const post = ({ n, text }) => {
    const count = Math.max(1, Math.ceil(text.length / PIECE));
    for (let i = 0; i < count; i++) raw({ n, left: count - 1 - i, p: text.slice(i * PIECE, (i + 1) * PIECE) });
  };
  const seen = (n) => (out = out.filter((x) => x.n > n));

  function end(why) {
    if (closed) return;
    closed = true;
    clearInterval(timer);
    onClose(why);
  }
  function drop(c) {
    if (closed || c !== conn) return;
    conn = null;
    ready = false;
    if (c.open) c.close();
    if (lost) return;
    lost = Date.now();
    grace = graceMs();
    onLost(grace);
    if (!host) chase();
  }
  function hear(c, m) {
    if (closed || c !== conn || !m) return;
    heard = Date.now();
    if (m.n) {
      if (m.n !== got + 1) return; // 이미 받은 말
      parts.push(m.p);
      if (m.left) return;
      const text = parts.join('');
      parts = [];
      got = m.n;
      return onData(JSON.parse(text));
    }
    if (m.t === 'ping') return seen(m.got);
    if (m.t === 'bye') return end('left');
    if (m.t === 'full') return onData(m);
    if (m.t === 'sync') {
      seen(m.got);
      const again = lost || back;
      lost = 0;
      ready = true;
      out.forEach(post);
      if (again) onBack();
      back = true;
    }
  }
  let back = false; // 한 번이라도 이어진 적이 있다: 다음부터는 '다시 이은 것'
  /** 열린 연결을 지금 연결로 삼는다 */
  function adopt(c) {
    const old = conn;
    conn = c;
    ready = false;
    parts = [];
    heard = Date.now();
    if (old && old !== c) old.close();
    c.on('data', (m) => hear(c, m));
    c.on('close', () => drop(c));
    c.on('error', () => drop(c));
    c.on('iceStateChanged', (st) => (st === 'failed' || st === 'closed') && drop(c));
    raw({ t: 'sync', got });
  }
  /** 참가자: 방장을 다시 찾아간다 */
  async function chase() {
    while (lost && !conn && !closed) {
      if (peer.open) {
        const c = peer.connect(other, CONN);
        const ok = await new Promise((r) => {
          c.on('open', () => r(true));
          c.on('error', () => r(false));
          setTimeout(() => r(false), 5000);
        });
        if (closed) return;
        if (ok && c.open) return adopt(c);
        c.close();
      }
      await new Promise((r) => setTimeout(r, 700));
    }
  }
  const timer = setInterval(() => {
    const now = Date.now();
    if (now - beat > PING_MS * 2.5) heard = Math.max(heard, now - PING_MS); // 이 창이 멈춰 있었다: 밀린 소식을 읽을 틈을 준다
    beat = now;
    if (peer.disconnected && !peer.destroyed) peer.reconnect(); // 이름표 서버와도 붙어 있어야 다시 찾을 수 있다
    if (lost) return now - lost > grace && end('lost');
    raw({ t: 'ping', got });
    if (now - heard > DEAD_MS) drop(conn);
  }, PING_MS);
  if (host)
    peer.on('connection', (c) => {
      if (c.peer === other) return c.on('open', () => (closed ? c.close() : adopt(c)));
      c.on('open', () => (c.send({ t: 'full' }), setTimeout(() => c.close(), 400))); // 다른 사람은 거절
    });
  adopt(first);

  return {
    send(m) {
      if (closed) return;
      const x = { n: ++seq, text: JSON.stringify(m) };
      out.push(x);
      if (ready) post(x);
    },
    /** 나간다. 상대가 기다리지 않게 알리고 닫는다 */
    close() {
      const alive = !closed && conn && conn.open;
      closed = true;
      clearInterval(timer);
      if (!alive) return quit(peer);
      raw({ t: 'bye' });
      setTimeout(() => quit(peer), 400);
    },
    /** 창이 닫힌다: 남길 말만 급히 보낸다 */
    bye: () => raw({ t: 'bye' }),
    /** 시험용: 지금 연결을 일부러 끊는다 */
    cut: () => conn && conn.close(),
  };
}

/**
 * 방 만들기. 상대가 들어오면 onJoin(). 나머지는 lasting 의 설명과 같다.
 * @returns Promise<{ code, send(msg), close() }>
 */
export function hostRoom({ onJoin, ...on }) {
  return new Promise((resolve, reject) => {
    const code = makeCode();
    const peer = new Peer(PREFIX + code, OPTS);
    let link = null;
    let opened = false;
    const lobby = (c) => {
      c.on('open', () => {
        if (link) return (c.send({ t: 'full' }), setTimeout(() => c.close(), 400));
        peer.off('connection', lobby);
        peer.off('disconnected', again);
        link = lasting(peer, c, { ...on, host: true });
        onJoin();
      });
    };
    const again = () => setTimeout(() => peer.disconnected && !peer.destroyed && peer.reconnect(), 1000);
    peer.on('open', () => {
      if (opened) return;
      opened = true;
      resolve({
        code,
        send: (m) => link?.send(m),
        close: () => (link ? link.close() : quit(peer)),
        bye: () => link?.bye(),
        cut: () => link?.cut(),
      });
    });
    peer.on('connection', lobby);
    peer.on('disconnected', again);
    peer.on('error', (e) => {
      if (opened) return;
      quit(peer);
      reject(e);
    });
  });
}

/**
 * 방 참가.
 * @returns Promise<{ send(msg), close() }>
 */
export function joinRoom(code, on) {
  return new Promise((resolve, reject) => {
    const peer = new Peer(OPTS);
    let done = false;
    const fail = (e) => {
      if (done) return;
      done = true;
      peer.destroy();
      reject(e);
    };
    const timer = setTimeout(() => fail({ type: 'timeout' }), 15000);
    peer.once('open', () => {
      const conn = peer.connect(PREFIX + code, CONN);
      conn.on('open', () => {
        if (done) return;
        done = true;
        clearTimeout(timer);
        resolve(lasting(peer, conn, { ...on, host: false }));
      });
      conn.on('error', fail);
    });
    peer.on('error', fail);
  });
}
// -- 실시간 매칭 -----------------------------------
// 서버 없이 PeerJS 이름 하나(대기실)를 '먼저 차지한 사람'이 기다리는 쪽이 된다.
//  1) 내 게임용 연결(무작위 이름)을 연다.
//  2) 대기실 이름을 차지해 본다. 성공 = 기다리는 사람(방장 P1). 이미 누가 있으면 = 그 사람에게 연결(참가자 P2).
//  3) 기다리던 사람은 처음 온 한 명에게만 자기 게임용 이름을 알려 주고 대기실 이름을 바로 내놓는다
//     (다음 사람들이 새로 기다릴 수 있게). 늦게 온 사람은 '자리 없음'을 받고 처음부터 다시 시도한다.
const queueId = (queue) => `${PREFIX}${queue}-4`; // quickmatch = 빠른 대전, ranked = 경쟁전. 끝 숫자: 옛 버전이 이름을 붙잡고 있을 수 있어 올렸다

/**
 * 실시간 매칭. queue 가 같은 사람끼리만 만난다. onStatus(text) 로 진행 상황을 알린다. cancel() 로 멈출 수 있다.
 * busy() = 마침 누군가와 이어지는 중인지.
 * @returns {{ promise: Promise<{ role: 'host'|'guest', link }>, cancel(), busy() }}
 */
export function quickMatch({ queue = 'quickmatch', onStatus = () => {}, ...on }) {
  const QUEUE_ID = queueId(queue);
  let cancelled = false;
  let meeting = false; // 누가 찾아왔거나, 만날 사람이 정해져 연결하는 중
  const peers = new Set();
  const track = (p) => (peers.add(p), p);
  const killAll = () => {
    for (const p of peers) quit(p);
    peers.clear();
  };
  const wait = (ms) => new Promise((r) => setTimeout(r, ms));
  const openPeer = (id) =>
    new Promise((resolve, reject) => {
      const p = track(id ? new Peer(id, OPTS) : new Peer(OPTS));
      p.once('open', () => resolve(p));
      p.once('error', (e) => reject(Object.assign(e || {}, { peer: p })));
    });

  /** 한 번 시도: 매칭되면 결과, 아니면 null (다시 시도) */
  async function attempt() {
    meeting = false;
    const game = await openPeer(); // 내 게임용 연결
    if (cancelled) return null;
    let lobby = null;
    try {
      lobby = await openPeer(QUEUE_ID);
    } catch (e) {
      if (e.peer && !e.peer.destroyed) e.peer.destroy();
      if (e.type !== 'unavailable-id') throw e;
    }
    if (cancelled) return null;
    return lobby ? waitAsHost(game, lobby) : joinWaiting(game);
  }

  /** 대기실을 차지했다: 처음 온 사람에게 게임용 이름을 알려 주고 그 사람의 연결을 기다린다 */
  function waitAsHost(game, lobby) {
    onStatus('매칭중');
    return new Promise((resolve) => {
      let promised = false;
      let joined = false;
      lobby.on('connection', (c) => {
        meeting = true;
        c.on('open', () => {
          if (promised) {
            c.send({ t: 'mm-busy' });
            return setTimeout(() => c.close(), 300);
          }
          promised = true;
          c.send({ t: 'mm-go', id: game.id });
          // 대기실 이름을 곧바로 내놓는다 (다음 사람들이 기다릴 수 있게)
          setTimeout(() => quit(lobby), 800);
          // 약속한 사람이 10초 안에 오지 않으면 다시 기다린다
          setTimeout(() => {
            if (!joined) resolve(null);
          }, 10000);
        });
      });
      const arrive = (c) => {
        joined = true;
        game.off('connection', arrive);
        c.on('open', () => resolve({ role: 'host', link: lasting(game, c, { ...on, host: true }) }));
      };
      game.on('connection', arrive);
      lobby.on('disconnected', () => !lobby.destroyed && lobby.reconnect());
    });
  }

  /** 누군가 기다리고 있다: 그 사람에게 붙어 게임용 이름을 받고 거기로 연결한다 */
  function joinWaiting(game) {
    onStatus('상대와 연결하는 중');
    return new Promise((resolve, reject) => {
      let done = false;
      const finish = (v) => {
        if (done) return;
        done = true;
        clearTimeout(timer);
        resolve(v);
      };
      const timer = setTimeout(() => finish(null), 8000);
      game.on('error', (e) => (e.type === 'peer-unavailable' ? finish(null) : !done && (done = true, reject(e))));
      const ask = game.connect(QUEUE_ID, CONN);
      ask.on('data', (m) => {
        if (!m || m.t === 'ping') return;
        if (m.t === 'mm-busy') return finish(null);
        if (m.t !== 'mm-go') return;
        meeting = true;
        ask.close();
        const conn = game.connect(m.id, CONN);
        conn.on('open', () => !done && finish({ role: 'guest', link: lasting(game, conn, { ...on, host: false }) }));
      });
    });
  }

  const promise = (async () => {
    while (!cancelled) {
      const res = await attempt().catch((e) => {
        // 연결 문제가 아닌 오류(type 이 없음)를 다시 시도로 덮지 않는다
        if (!e || !e.type || ['network', 'server-error', 'socket-error', 'socket-closed', 'browser-incompatible'].includes(e.type)) throw e;
        return null;
      });
      if (cancelled) break;
      if (res) return res; // 대기실 이름은 이미 내놓았고, 게임 연결만 남아 있다
      killAll();
      await wait(400 + Math.random() * 900); // 동시에 다시 시도해 부딪히지 않게
    }
    killAll();
    throw { type: 'cancelled' };
  })();

  return {
    promise,
    busy: () => meeting,
    cancel: () => {
      cancelled = true;
      killAll();
    },
  };
}

/** 연결 오류를 사람이 읽을 문장으로 */
export function netErrorText(e) {
  switch (e && e.type) {
    case 'peer-unavailable':
      return '그 코드의 방을 찾을 수 없습니다. 코드를 확인하세요.';
    case 'timeout':
      return '연결 시간이 초과되었습니다. 네트워크를 확인하고 다시 시도하세요.';
    case 'network':
    case 'server-error':
    case 'socket-error':
    case 'socket-closed':
      return '연결 서버에 접속하지 못했습니다. 잠시 뒤 다시 시도하세요.';
    case 'cancelled':
      return '매칭을 취소했습니다.';
    case 'browser-incompatible':
      return '이 브라우저는 온라인 대전을 지원하지 않습니다.';
    default:
      return '연결에 실패했습니다. 다시 시도하세요.';
  }
}

// -- 비밀 정보 가리기 ------------------------------
const PLACEHOLDER = 'scan'; // 상대 구슬은 개수만 보이도록 같은 종류로 채운다

/** p 플레이어에게 보내도 되는 이벤트만 (상대의 비공개 결과 제거) */
export function redactEvents(evs, p) {
  return evs.map((ev) => {
    if (ev.player === p) return ev;
    const e = { ...ev };
    if (e.type === 'scan') delete e.result;
    if (e.reveal && e.reveal.player !== p) e.reveal = null;
    return e;
  });
}

/** p 플레이어가 볼 수 있는 상태 사본 (게임이 끝나면 전부 공개) */
export function redactState(s, p) {
  const c = structuredClone({ ...s, events: [] });
  if (c.phase === 'over') return c;
  const o = 1 - p;
  c.real[o] = [];
  c.trap[o] = [];
  const hide = (arr, tag) => arr.map((_, i) => ({ uid: `x${o}-${tag}${i}`, type: PLACEHOLDER }));
  c.cards[o].hand = hide(c.cards[o].hand, 'h');
  c.cards[o].deck = hide(c.cards[o].deck, 'd');
  c.cards[o].discard = hide(c.cards[o].discard, 'r');
  for (const u of c.units) {
    if (u.owner === o) delete u.smokeUntil, delete u.disguiseUntil;
    if (u.tracked && u.tracked.by !== p) u.tracked = null; // 내 말에 붙은 상대의 추적 표식은 알려 주지 않는다
  }
  c.log = c.log.map((l) => ({ ...l, privates: (l.privates || []).filter((x) => x.player === p) }));
  if (c.phase === 'setup') c.setupPlayer = p;
  return c;
}
