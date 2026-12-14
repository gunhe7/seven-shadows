// 온라인 대전: PeerJS(WebRTC) 로 두 브라우저를 직접 연결한다. 별도 서버 없음.
// 방장(host) = P1. 방장 브라우저가 게임 규칙을 실행하는 권한자이고,
// 참가자(guest) = P2 는 행동을 방장에게 보내고, 자기에게 보여도 되는 부분만 지운 상태를 받는다.
import Peer from 'peerjs';

const PREFIX = 'seven-shadows-v1-';
const ALPHABET = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'; // 헷갈리는 0/O, 1/I 제외
export const makeCode = () => Array.from({ length: 5 }, () => ALPHABET[Math.floor(Math.random() * ALPHABET.length)]).join('');
export const cleanCode = (s) => String(s || '').toUpperCase().replace(/[^A-Z0-9]/g, '').slice(0, 5);

const OPTS = { debug: 0 };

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
          peer.destroy();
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
        peer.destroy();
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
