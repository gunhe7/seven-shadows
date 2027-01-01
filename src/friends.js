// 친구: 누가 누구의 친구인지는 서버(cloud.js 의 links)에 적고,
// 접속 여부, 지금 하는 일, 대전 신청은 친구끼리 직접 이은 연결(PeerJS)로 주고받는다. 그래서 서버를 계속 두드리지 않는다. (DOM 없음)
//   - 게임을 켜면 친구 모두에게 한 번씩 연결해 본다. 닿으면 접속 중이다. 나중에 켠 친구는 그쪽에서 나를 찾아온다.
//   - 이어지면 서로 번호표(n)를 주고, 두 사람만 아는 값(links 의 key)으로 계산한 답을 받아 진짜 친구인지 확인한다.
//   - 모르는 사람의 연결은 '서버를 다시 보라'는 노크로만 여긴다 (새 요청이나 수락을 바로 알 수 있게).
import Peer from 'peerjs';
import * as Cloud from './cloud.js';
import * as Rank from './rank.js';
import { PREFIX, CONN, OPTS, quit } from './net.js';

export const MAX_FRIENDS = 50;
const CARDS = 'shadows-friends'; // { me, cards: { uid: { name, tag, points, at } } } 접속하지 않은 친구도 바로 보여 주려고 기억한다
const CARD_MS = 30 * 60000; // 이보다 오래된 소개는 서버에서 다시 읽는다
const PING_MS = 5000;
const DEAD_MS = 17000; // 이만큼 소식이 없으면 나간 것으로 본다
const KNOCK_GAP = 8000; // 노크를 받아도 이보다 자주 서버를 보지는 않는다
const REDIAL_MS = 120000; // 닿지 않은 친구를 다시 불러 보는 간격
const RELOAD_MS = 10 * 60000; // 노크가 닿지 않는 사람을 위해 가끔은 서버를 다시 본다
const STATES = ['home', 'queue', 'practice', 'match'];
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const idOf = (uid) => `${PREFIX}u-${uid}`;

/**
 * hooks: state() = 내가 지금 하는 일(STATES), onChange() = 목록이 바뀜, onAsk(소개들) = 새 친구 요청,
 *        onAccepted(소개) = 내 요청을 받아 줌, onMessage(uid, m) = 친구가 보낸 말 (대전 신청 등)
 */
export function createFriends({ state, onChange, onAsk, onAccepted, onMessage }) {
  let me = ''; // 내 계정. 비어 있으면 아직 시작하지 않은 것
  let rows = []; // 서버의 내 친구와 요청 (Cloud.links)
  let cards = new Map();
  let trouble = null; // 목록을 못 불러온 까닭
  let loaded = false;
  const lines = new Set(); // 살아 있는 연결 { c, uid, ok, key, nonce, heard, state, turn }
  const calling = new Map(); // 연결해 보는 중: 상대 이름 -> 그만두기
  let peer = null;
  let plugTimer = 0;
  let backoff = 4000;
  let doing = '';

  const rowOf = (uid) => rows.find((r) => r.uid === uid);
  const isFriend = (uid) => !!rowOf(uid)?.ok;
  const lineOf = (uid) => [...lines].filter((l) => l.ok && l.uid === uid).at(-1);
  const blank = { name: '불러오는 중', tag: '', points: null };

  // -- 소개 (이름, 고유 코드, 티어) ---------------
  function recall() {
    cards = new Map();
    try {
      const kept = JSON.parse(localStorage.getItem(CARDS) || 'null');
      if (kept?.me === me) for (const [uid, c] of Object.entries(kept.cards)) cards.set(uid, { ...Rank.readCard(c), tag: Cloud.cleanTag(c.tag), at: Number(c.at) || 0 });
    } catch {
      /* 저장 공간을 못 쓰거나 값이 깨졌다: 서버에서 다시 읽는다 */
    }
  }
  function remember() {
    for (const uid of cards.keys()) if (!rowOf(uid)) cards.delete(uid);
    try {
      localStorage.setItem(CARDS, JSON.stringify({ me, cards: Object.fromEntries([...cards].map(([uid, { name, tag, points, at }]) => [uid, { name, tag, points, at }])) }));
    } catch {
      /* 이번 접속 동안만 기억한다 */
    }
  }

  // -- 서버의 목록 ------------------------------
  let reading = null;
  let readAt = 0;
  const refresh = () => (reading ||= load().finally(() => (reading = null)));
  async function load() {
    const who = me;
    readAt = Date.now();
    try {
      const next = new Map();
      for (const r of await Cloud.links()) if (!next.get(r.uid)?.ok) next.set(r.uid, r);
      if (who !== me) return;
      const before = rows;
      rows = [...next.values()];
      await Promise.all(rows.filter((r) => !(cards.get(r.uid)?.at > Date.now() - CARD_MS) && !lineOf(r.uid)).map((r) => Cloud.playerCard(r.uid).then((c) => cards.set(r.uid, { ...c, at: Date.now() }), () => {})));
      if (who !== me) return;
      trouble = null;
      remember();
      for (const l of lines) if (l.uid && !isFriend(l.uid)) drop(l); // 그사이 친구를 끊었다
      const asks = rows.filter((r) => !r.ok && !r.mine && !before.some((b) => b.uid === r.uid));
      if (asks.length) onAsk(asks.map((r) => ({ ...blank, ...cards.get(r.uid), uid: r.uid })));
      if (loaded) for (const r of rows) if (r.ok && r.mine && before.some((b) => b.uid === r.uid && !b.ok)) onAccepted({ ...blank, ...cards.get(r.uid), uid: r.uid });
      loaded = true;
    } catch (e) {
      if (who === me) trouble = e;
      throw e;
    } finally {
      if (who === me) onChange(), dialAll();
    }
  }
  let knock = null;
  /** 누가 문을 두드렸다: 서버를 다시 본다 (너무 자주는 아니게) */
  const knocked = () => (knock ||= sleep(Math.max(0, readAt + KNOCK_GAP - Date.now())).then(() => ((knock = null), refresh())).catch(() => {}));

  // -- 연결 -----------------------------------
  /** 내 이름표를 단다. 다른 창이 이미 달고 있으면, 이름 없이라도 친구를 찾아갈 수 있게 한다 */
  function plug(named = true) {
    clearTimeout(plugTimer);
    if (!me) return;
    const who = me;
    const p = named ? new Peer(idOf(me), OPTS) : new Peer(OPTS);
    let tries = 0;
    const again = () => {
      clearTimeout(plugTimer);
      plugTimer = setTimeout(plug, backoff);
      backoff = Math.min(backoff * 2, 60000);
    };
    p.on('open', () => {
      if (who !== me) return quit(p);
      tries = 0;
      if (peer && peer !== p) peer.removeAllListeners('disconnected'), peer.disconnect(); // 이름 없이 맺은 연결은 그대로 산다
      peer = p;
      if (named) backoff = 4000;
      dialAll();
    });
    p.on('connection', (c) => c.on('open', () => greet(c)));
    p.on('disconnected', () => setTimeout(() => who === me && p.disconnected && !p.destroyed && p.reconnect(), Math.min(2000 * 2 ** tries++, 60000)));
    p.on('error', (e) => {
      if (e.type === 'peer-unavailable') return calling.get(/(\S+)$/.exec(e.message)?.[1])?.();
      if (!p.destroyed || who !== me) return; // 이름표 서버와 잠깐 끊긴 것은 다시 잇는다
      if (peer === p) peer = null;
      if (named && e.type === 'unavailable-id' && !peer) plug(false);
      again();
    });
  }
  /** 친구를 불러 본다. only = 이 말만 건네고 끊는다 */
  function dial(uid, only = null) {
    const id = idOf(uid);
    if (!peer?.open || calling.has(id) || (!only && lineOf(uid))) return;
    const c = peer.connect(id, CONN);
    if (!c) return;
    const stop = () => {
      clearTimeout(timer);
      calling.delete(id);
      if (!c.open) c.close();
    };
    const timer = setTimeout(stop, 12000);
    calling.set(id, stop);
    c.on('open', () => {
      stop();
      if (!only) return greet(c, uid);
      c.send(only);
      setTimeout(() => c.close(), 1500);
    });
  }
  let dialed = 0;
  async function dialAll() {
    dialed = Date.now();
    for (const r of rows) {
      if (!r.ok || lineOf(r.uid)) continue;
      dial(r.uid);
      await sleep(120); // 한꺼번에 몰리지 않게
    }
  }
  function drop(l) {
    if (!lines.delete(l)) return;
    if (l.c.open) l.c.close();
    if (l.ok) onChange();
  }
  const tell = (l, m) => l.c.open && l.c.send(m);
  const hello = () => ({ t: 'card', name: Rank.profile().name, points: Rank.profile().points, tag: Cloud.myTag(), state: doing || state() });

  /** 연결이 열렸다: 서로 누구인지 확인한다. expect = 내가 찾아간 사람 */
  function greet(c, expect = '') {
    const l = { c, uid: '', ok: false, key: '', nonce: crypto.randomUUID(), heard: Date.now(), state: 'home', turn: Promise.resolve() };
    lines.add(l);
    c.on('data', (m) => (l.turn = l.turn.then(() => hear(l, m, expect)).catch(() => drop(l)))); // 온 차례대로 하나씩
    c.on('close', () => drop(l));
    c.on('error', () => drop(l));
    c.on('iceStateChanged', (st) => ['failed', 'closed'].includes(st) && drop(l));
    setTimeout(() => l.ok || drop(l), 20000);
    tell(l, { t: 'hi', uid: me, n: l.nonce });
  }
  async function hear(l, m, expect) {
    if (!m || typeof m !== 'object' || !lines.has(l)) return;
    l.heard = Date.now();
    if (m.t === 'knock') return void (await knocked(), drop(l));
    if (m.t === 'hi' && !l.uid) {
      const uid = String(m.uid);
      if (expect && uid !== expect) return drop(l);
      for (let i = 0; i < 2 && !isFriend(uid); i++) await knocked(); // 방금 수락했을 수 있다. 마침 서버를 읽던 중이었으면 한 번 더 본다
      if (!isFriend(uid)) return drop(l);
      l.uid = uid;
      l.key = rowOf(uid).key;
      return void tell(l, { t: 'me', p: await Cloud.proof(l.key, String(m.n).slice(0, 64), me) });
    }
    if (m.t === 'me' && l.uid && !l.ok) {
      if (m.p !== (await Cloud.proof(l.key, l.nonce, l.uid))) return drop(l);
      l.ok = true;
      tell(l, hello());
      return onChange();
    }
    if (!l.ok || m.t === 'ping') return;
    if (m.t === 'bye') return drop(l);
    if (m.t === 'gone') return void knocked();
    if (m.t !== 'card') return onMessage(l.uid, m);
    const c = Rank.readCard(m);
    cards.set(l.uid, { uid: l.uid, name: c.name, points: c.points, tag: Cloud.cleanTag(m.tag), at: Date.now() });
    l.state = STATES.includes(m.state) ? m.state : 'home';
    remember();
    onChange();
  }
  /** 이름, 티어, 하는 일이 바뀌면 친구들에게 알린다 */
  let told = '';
  function announce() {
    doing = state();
    const now = JSON.stringify(hello());
    if (now === told) return;
    told = now;
    for (const l of lines) if (l.ok) tell(l, hello());
  }
  let beat = Date.now();
  let beats = 0;
  setInterval(() => {
    if (!me) return;
    announce();
    const now = Date.now();
    const slept = now - beat > PING_MS * 2; // 이 창이 멈춰 있었다: 밀린 소식을 읽을 틈을 준다
    beat = now;
    if (++beats % (PING_MS / 1000) === 0)
      for (const l of [...lines]) {
        if (slept) l.heard = Math.max(l.heard, now - PING_MS);
        if (now - l.heard > DEAD_MS) drop(l);
        else if (l.ok) tell(l, { t: 'ping' });
      }
    if (document.hidden) return;
    if (now - readAt > RELOAD_MS) refresh().catch(() => {});
    else if (now - dialed > REDIAL_MS) dialAll();
  }, 1000);
  window.addEventListener('pagehide', () => {
    for (const l of lines) if (l.ok) tell(l, { t: 'bye' });
    if (peer) quit(peer); // 새로 고쳐도 바로 같은 이름표를 달 수 있게
  });

  // -- 쓰는 쪽 ---------------------------------
  let starting = null;
  /** 내 코드를 받고 친구를 찾기 시작한다. 이미 하고 있으면 아무 일도 없다 */
  function start() {
    if (me || !Cloud.on() || !Cloud.account()) return Promise.resolve(); // 친구는 로그인한 사람만
    return (starting ||= (async () => {
      try {
        await Cloud.ensureTag();
        me = Cloud.account().uid;
        doing = state();
        recall();
        plug();
        await refresh();
      } catch (e) {
        trouble = e;
        onChange();
      } finally {
        starting = null;
      }
    })());
  }
  /** 다른 계정이 되었거나 로그아웃했다: 그 계정의 친구로 바꾼다 */
  function restart() {
    me = '';
    clearTimeout(plugTimer);
    for (const l of [...lines]) tell(l, { t: 'bye' }), drop(l);
    if (peer) quit(peer);
    peer = null;
    rows = [];
    cards = new Map();
    trouble = null;
    loaded = false;
    backoff = 4000;
    onChange();
    return start();
  }
  const get = (uid) => {
    const r = rowOf(uid);
    return r && { ...blank, ...cards.get(uid), uid, ok: r.ok, mine: r.mine, state: r.ok ? (lineOf(uid)?.state ?? '') : '' };
  };
  const fail = (type) => Object.assign(new Error(type), { type });
  /** 받은 요청을 받아들인다 */
  async function accept(uid) {
    const r = rowOf(uid);
    if (!r || r.ok) return;
    try {
      await Cloud.acceptLink(r.id);
    } catch (e) {
      refresh().catch(() => {}); // 상대가 그사이 거두었을 수 있다
      throw e;
    }
    r.ok = true;
    onChange();
    dial(uid);
  }

  return {
    start,
    restart,
    refresh,
    get,
    /** 접속한 친구부터, 이름 순서로. state 가 '' 이면 접속하지 않은 것 */
    list: () => rows.map((r) => get(r.uid)).sort((a, b) => !a.state - !b.state || a.name.localeCompare(b.name, 'ko')),
    trouble: () => trouble,
    ready: () => loaded,
    /** 창을 다시 보고 있을 때: 닿지 않던 친구를 다시 불러 본다 */
    look: () => (me ? now20() && dialAll() : start()),
    /** 고유 코드로 친구 요청. 상대가 먼저 보낸 요청이 있으면 바로 친구가 된다. 돌려주는 값: { card, friend } */
    async add(text) {
      const tag = Cloud.cleanTag(text);
      if (!tag) throw fail('form');
      await start();
      if (!me) throw trouble || fail('offline');
      if (tag === Cloud.myTag()) throw fail('self');
      const card = await Cloud.findByTag(tag);
      await refresh();
      const r = rowOf(card.uid);
      if (r?.ok) throw Object.assign(fail('already'), { card });
      if (r?.mine) throw Object.assign(fail('sent'), { card });
      if (rows.length >= MAX_FRIENDS) throw fail('full');
      if (r) return await accept(card.uid), { card, friend: true };
      await Cloud.askLink(card.uid);
      cards.set(card.uid, { ...card, at: Date.now() });
      await refresh();
      dial(card.uid, { t: 'knock' });
      return { card, friend: false };
    },
    accept,
    /** 거절, 요청 취소, 친구 끊기 */
    async cut(uid) {
      const r = rowOf(uid);
      if (!r) return;
      await Cloud.cutLink(r.id);
      rows = rows.filter((x) => x !== r);
      const l = lineOf(uid);
      if (l) tell(l, { t: 'gone' });
      else dial(uid, { t: 'knock' });
      for (const x of [...lines]) if (x.uid === uid) setTimeout(() => drop(x), 600);
      remember();
      onChange();
    },
    /** 접속해 있는 친구에게 말을 보낸다. 닿지 않으면 false */
    say(uid, m) {
      const l = lineOf(uid);
      if (!l?.c.open) return false;
      l.c.send(m);
      return true;
    },
    announce,
  };
  function now20() {
    return Date.now() - dialed > 20000;
  }
}

/** 친구 추가가 안 된 까닭을 사람이 읽을 문장으로 */
export function friendErrorText(e) {
  switch (e?.type) {
    case 'form':
      return '친구의 코드를 숫자까지 넣어 주세요. 예: 이름#12345';
    case 'self':
      return '내 코드입니다. 친구의 코드를 넣어 주세요.';
    case 'already':
      return `${e.card.name} 님과는 이미 친구입니다.`;
    case 'sent':
      return `${e.card.name} 님에게 이미 요청을 보냈습니다.`;
    case 'full':
      return `친구와 요청을 합쳐 ${MAX_FRIENDS}명까지 둘 수 있습니다.`;
    default:
      return Cloud.errorText(e);
  }
}
