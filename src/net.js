// 온라인 대전: PeerJS(WebRTC) 로 두 브라우저를 직접 연결한다. 별도 서버 없음.
// 방장(host) = P1. 방장 브라우저가 게임 규칙을 실행하는 권한자이고,
// 참가자(guest) = P2 는 행동을 방장에게 보내고, 자기에게 보여도 되는 부분만 지운 상태를 받는다.
import Peer from 'peerjs';

const PREFIX = 'seven-shadows-v1-';
const ALPHABET = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'; // 헷갈리는 0/O, 1/I 제외
export const makeCode = () => Array.from({ length: 5 }, () => ALPHABET[Math.floor(Math.random() * ALPHABET.length)]).join('');
export const cleanCode = (s) => String(s || '').toUpperCase().replace(/[^A-Z0-9]/g, '').slice(0, 5);

const OPTS = { debug: 0 };
/** 이름을 완전히 내놓는다. destroy() 도 'disconnected' 를 알리므로, 다시 잇는 처리를 먼저 떼지 않으면
 *  그 이름으로 되살아나 창을 닫을 때까지 붙잡고 있는다 (대기실이면 아무도 새로 만나지 못한다) */
const quit = (p) => {
  p.removeAllListeners('disconnected');
  if (!p.destroyed) p.destroy();
};

// 탭을 닫으면 WebRTC 가 끊김을 늦게 알아채므로 3초마다 신호를 보내고 12초 동안 없으면 끊긴 것으로 본다.
const PING_MS = 3000;
const DEAD_MS = 12000;
function watch(conn, onData, onClose) {
  let last = Date.now();
  let closed = false;
  const stop = () => {
    if (closed) return;
    closed = true;
    clearInterval(timer);
    onClose();
  };
  const timer = setInterval(() => {
    if (conn.open) conn.send({ t: 'ping' });
    if (Date.now() - last > DEAD_MS) {
      conn.close();
      stop();
    }
  }, PING_MS);
  conn.on('data', (m) => {
    last = Date.now();
    if (!m || m.t !== 'ping') onData(m);
  });
  conn.on('close', stop);
  conn.on('error', stop);
  conn.on('iceStateChanged', (st) => (st === 'failed' || st === 'closed') && stop());
  return () => {
    closed = true;
    clearInterval(timer);
  };
}

/**
 * 방 만들기. 상대가 들어오면 onJoin(), 메시지는 onData(msg), 연결이 끊기면 onClose().
 * @returns Promise<{ code, send(msg), close() }>
 */
export function hostRoom({ onJoin, onData, onClose }) {
  return new Promise((resolve, reject) => {
    const code = makeCode();
    const peer = new Peer(PREFIX + code, OPTS);
    let conn = null;
    let opened = false;
    let unwatch = () => {};
    peer.on('open', () => {
      opened = true;
      resolve({
        code,
        send: (m) => conn && conn.open && conn.send(m),
        close: () => {
          unwatch();
          quit(peer);
        },
      });
    });
    peer.on('connection', (c) => {
      if (conn && conn.open) {
        // 이미 상대가 있으면 거절
        c.on('open', () => {
          c.send({ t: 'full' });
          setTimeout(() => c.close(), 400);
        });
        return;
      }
      conn = c;
      c.on('open', () => {
        unwatch = watch(c, onData, () => {
          conn = null;
          onClose();
        });
        onJoin();
      });
    });
    peer.on('disconnected', () => !peer.destroyed && peer.reconnect());
    peer.on('error', (e) => {
      if (!opened) {
        quit(peer);
        reject(e);
      }
    });
  });
}

/**
 * 방 참가.
 * @returns Promise<{ send(msg), close() }>
 */
export function joinRoom(code, { onData, onClose }) {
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
    peer.on('open', () => {
      const conn = peer.connect(PREFIX + code, { reliable: true, serialization: 'json' });
      conn.on('open', () => {
        done = true;
        clearTimeout(timer);
        const unwatch = watch(conn, onData, onClose);
        resolve({
          send: (m) => conn.open && conn.send(m),
          close: () => {
            unwatch();
            peer.destroy();
          },
        });
      });
      conn.on('error', (e) => !done && fail(e));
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
const queueId = (queue) => `${PREFIX}${queue}-2`; // quickmatch = 빠른 대전, ranked = 경쟁전. 끝 숫자: 옛 버전이 이름을 붙잡고 있을 수 있어 올렸다

/**
 * 실시간 매칭. queue 가 같은 사람끼리만 만난다. onStatus(text) 로 진행 상황을 알린다. cancel() 로 멈출 수 있다.
 * @returns {{ promise: Promise<{ role: 'host'|'guest', link }>, cancel() }}
 */
export function quickMatch({ queue = 'quickmatch', onData, onClose, onStatus = () => {} }) {
  const QUEUE_ID = queueId(queue);
  let cancelled = false;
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
    onStatus('상대를 찾는 중...');
    return new Promise((resolve) => {
      let promised = false;
      let joined = false;
      lobby.on('connection', (c) => {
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
      game.on('connection', (c) => {
        if (joined) {
          c.on('open', () => (c.send({ t: 'full' }), setTimeout(() => c.close(), 300)));
          return;
        }
        joined = true;
        c.on('open', () => {
          const unwatch = watch(c, onData, onClose);
          resolve({
            role: 'host',
            link: { send: (m) => c.open && c.send(m), close: () => (unwatch(), game.destroy()) },
          });
        });
      });
      lobby.on('disconnected', () => !lobby.destroyed && lobby.reconnect());
    });
  }

  /** 누군가 기다리고 있다: 그 사람에게 붙어 게임용 이름을 받고 거기로 연결한다 */
  function joinWaiting(game) {
    onStatus('상대를 찾았습니다. 연결하는 중...');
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
      const ask = game.connect(QUEUE_ID, { reliable: true, serialization: 'json' });
      ask.on('data', (m) => {
        if (!m || m.t === 'ping') return;
        if (m.t === 'mm-busy') return finish(null);
        if (m.t !== 'mm-go') return;
        ask.close();
        const conn = game.connect(m.id, { reliable: true, serialization: 'json' });
        conn.on('open', () => {
          const unwatch = watch(conn, onData, onClose);
          finish({ role: 'guest', link: { send: (x) => conn.open && conn.send(x), close: () => (unwatch(), game.destroy()) } });
        });
        conn.on('data', (x) => x && x.t === 'full' && finish(null));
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
  const hide = (arr, tag) => arr.map((_, i) => ({ uid: `x${o}-${tag}${i}`, type: PLACEHOLDER }));
  c.cards[o].hand = hide(c.cards[o].hand, 'h');
  c.cards[o].deck = hide(c.cards[o].deck, 'd');
  c.cards[o].discard = hide(c.cards[o].discard, 'r');
  for (const u of c.units) if (u.owner === o) delete u.smokeUntil;
  c.log = c.log.map((l) => ({ ...l, privates: (l.privates || []).filter((x) => x.player === p) }));
  if (c.phase === 'setup') c.setupPlayer = p;
  return c;
}
