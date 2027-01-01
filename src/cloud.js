// 서버 저장: Firebase 의 로그인(Identity Toolkit)과 Firestore 를 주소로 바로 부른다 (SDK 없음, DOM 없음).
//
// 계정: 게임 계정은 무작위 값(code) 하나에서 계산한 이름과 암호로 연다. 그 값은 SHADOW 아이디로 로그인할 때 받는다 (아래 'SHADOW 아이디').
//       서버에는 비밀번호도, 그 값도, 이메일 같은 개인정보도 보내지 않는다. 로그인하지 않아도 경쟁전과 친구 말고는 모두 할 수 있다.
// 고유 코드: 계정마다 하나뿐인 숫자. 남에게 알려 주는 코드이다. 친구 화면은 friends.js.
// 점수: 서버 규칙(firebase/firestore.rules)이 검사한다. 두 사람이 함께 경기를 열고(open, confirm),
//       끝나면 각자 승패를 적은 뒤(finish) 자기 점수를 옮긴다. 이긴 사람은 상대가 인정하거나 30초가 지나야 옮길 수 있다.
//       AI 와 두는 판(openBot)은 확인해 줄 상대가 없어 혼자 열고 혼자 적는다. 그래서 서버는 골드까지만 받아 준다.
import { CLOUD } from './cloud-config.js';
import * as Rank from './rank.js';
import { vault } from './vault.js';

let cfg = CLOUD;
if (import.meta.env?.DEV) {
  // 개발 중에는 진짜 서버에 시험 계정을 만들지 않게 서버 없이 돈다. shadows-cloud-dev 에 시험용 서버(tools/fake-firebase.mjs)의 설정을 넣으면 그 서버를 쓴다
  try {
    cfg = JSON.parse(localStorage.getItem('shadows-cloud-dev'));
  } catch {
    cfg = null;
  }
}
const HOSTS = { auth: 'https://identitytoolkit.googleapis.com/v1', token: 'https://securetoken.googleapis.com/v1', db: 'https://firestore.googleapis.com/v1' };
/** 시험용: 다른 서버를 가리키게 한다 */
export const configure = (c) => ((cfg = c), (me = null), (server = null), (job = null));
/** 서버를 쓰도록 설정돼 있는지. 아니면 예전처럼 이 브라우저에만 저장한다 */
export const on = () => !!cfg;

const KEY = 'shadows-account'; // { uid, code, refresh, tag, id: SHADOW 아이디, login: 그 아이디로 로그인한 표 }
const LEFT = 'shadows-accounts-left'; // 아이디 없이 하다가 다른 아이디로 로그인했을 때, 그때까지의 계정
const RESULT = 'shadows-result'; // { id, win, left } 서버에 아직 다 적지 못한 경쟁전 결과
const ALPHABET = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'; // 헷갈리는 0/O, 1/I 제외
const CODE_LEN = 16;
const SILENCE_MS = 31000; // 상대가 말이 없을 때 승리로 치기까지 (규칙의 30초 + 여유)
const wait = (ms) => new Promise((r) => setTimeout(r, ms));
const fail = (type, message = type) => Object.assign(new Error(message), { type });

const store = {
  get(k = KEY) {
    try {
      return JSON.parse(globalThis.localStorage.getItem(k) || 'null');
    } catch {
      return null;
    }
  },
  set(v, k = KEY) {
    try {
      if (v) globalThis.localStorage.setItem(k, JSON.stringify(v));
      else globalThis.localStorage.removeItem(k);
    } catch {
      /* 저장 공간을 못 쓰는 환경: 이번 접속 동안만 기억한다 */
    }
  },
};

let me = null; // { uid, code, refresh, tag, id, login, token, until }
let server = null; // 서버에 있는 내 점수 (마지막으로 읽거나 쓴 값)
let job = null; // 아직 끝나지 않은 결과 정산
export const account = () => (me ||= store.get());
/** 그 계정의 SHADOW 아이디. 로그인하지 않았거나 아이디 없이 하던 사람이면 '' */
export const id = () => account()?.id || '';
let onGone = () => {};
/** 다른 곳에서 비밀번호가 바뀌어 로그인이 풀렸을 때 알려 줄 곳 */
export const whenGone = (fn) => (onGone = fn);
/** 지난 경쟁전 결과를 아직 서버와 맞추는 중인지 */
export const settling = () => !!job;

// -- 통신 -----------------------------------
async function call(url, body, headers = {}) {
  let res;
  const stop = new AbortController();
  const timer = setTimeout(() => stop.abort(), 12000);
  try {
    res = await fetch(url, { method: body ? 'POST' : 'GET', headers: { ...(body ? { 'Content-Type': 'application/json' } : {}), ...headers }, body: body && JSON.stringify(body), signal: stop.signal });
  } catch {
    throw fail('offline');
  } finally {
    clearTimeout(timer);
  }
  const data = await res.json().catch(() => ({}));
  if (res.ok) return data;
  const text = data.error?.message || String(res.status);
  if (/TOO_MANY_ATTEMPTS/.test(text)) throw fail('many', text);
  if (res.status === 403) throw fail('denied', text);
  if (res.status === 404) throw fail('missing', text);
  if (res.status === 409 || res.status === 412) throw fail('conflict', text);
  if (res.status === 429 || res.status >= 500) throw fail('offline', text);
  throw fail('bad', text);
}

const hex = async (s) => [...new Uint8Array(await crypto.subtle.digest('SHA-256', new TextEncoder().encode(s)))].map((b) => b.toString(16).padStart(2, '0')).join('');
const random = (n) => Array.from(crypto.getRandomValues(new Uint8Array(n)), (b) => ALPHABET[b % ALPHABET.length]).join('');
const keep = () => store.set({ uid: me.uid, code: me.code, refresh: me.refresh, tag: me.tag, id: me.id, login: me.login });
/** 코드 -> 계정 이름과 암호 (되돌릴 수 없는 값이라 서버는 코드를 알 수 없다) */
async function keysOf(code) {
  return { email: `${(await hex(`shadows-id:${code}`)).slice(0, 24)}@players.shadows.invalid`, password: (await hex(`shadows-key:${code}`)).slice(0, 48) };
}
function signed(code, d) {
  const uid = d.localId || d.user_id;
  const was = account()?.uid === uid ? account() : {};
  me = { uid, code, tag: was.tag, id: was.id, login: was.login, refresh: d.refreshToken || d.refresh_token, token: d.idToken || d.id_token, until: Date.now() + (Number(d.expiresIn || d.expires_in) - 120) * 1000 };
  keep();
  return me;
}
const url = (host, rest) => `${cfg.hosts?.[host] || HOSTS[host]}/${rest}?key=${cfg.key}`;
const enter = async (keys) => call(url('auth', 'accounts:signInWithPassword'), { ...keys, returnSecureToken: true });
const create = async (keys) => call(url('auth', 'accounts:signUp'), { ...keys, returnSecureToken: true });
const renew = async (refresh) => call(url('token', 'token'), { grant_type: 'refresh_token', refresh_token: refresh });
async function token() {
  const a = account();
  if (!a) throw fail('nobody');
  if (a.token && Date.now() < a.until) return a.token;
  let d;
  try {
    d = await renew(a.refresh);
  } catch (e) {
    if (e.type !== 'bad') throw e;
    d = await enter(await keysOf(a.code)); // 오래된 로그인은 처음부터 다시 연다
  }
  if (me?.uid !== a.uid) throw fail('nobody'); // 그사이 로그아웃했다
  return signed(a.code, d).token;
}

// -- 문서 읽고 쓰기 --------------------------
// 시각은 서버가 준 글자 그대로 { ts } 로 들고 있다가 그대로 돌려준다 (아주 작은 단위까지 같아야 한다)
const enc = (v) =>
  Array.isArray(v) ? { arrayValue: { values: v.map(enc) } } : v === null ? { nullValue: null } : typeof v === 'boolean' ? { booleanValue: v } : typeof v === 'number' ? { integerValue: String(v) } : typeof v === 'string' ? { stringValue: v } : { timestampValue: v.ts };
const dec = (v) => ('arrayValue' in v ? (v.arrayValue.values || []).map(dec) : 'integerValue' in v ? Number(v.integerValue) : 'timestampValue' in v ? { ts: v.timestampValue } : 'nullValue' in v ? null : (v.stringValue ?? v.booleanValue ?? null));
const root = () => `projects/${cfg.project}/databases/(default)/documents`;
const plain = (d) => Object.fromEntries(Object.entries(d.fields || {}).map(([k, v]) => [k, dec(v)]));
const read = async (path) => plain(await call(`${cfg.hosts?.db || HOSTS.db}/${root()}/${path}`, null, { Authorization: `Bearer ${await token()}` }));
/** 여러 문서를 한 번에 (전부 되거나 전부 안 되거나). now = 서버 시각을 적을 칸. isNew = 없을 때만 만든다 */
const put = (path, data, { now = [], isNew = false } = {}) => ({
  update: { name: `${root()}/${path}`, fields: Object.fromEntries(Object.entries(data).map(([k, v]) => [k, enc(v)])) },
  ...(isNew ? {} : { updateMask: { fieldPaths: Object.keys(data) } }),
  ...(now.length ? { updateTransforms: now.map((fieldPath) => ({ fieldPath, setToServerValue: 'REQUEST_TIME' })) } : {}),
  currentDocument: { exists: !isNew },
});
const commit = async (...writes) => call(`${cfg.hosts?.db || HOSTS.db}/${root()}:commit`, { writes }, { Authorization: `Bearer ${await token()}` });

// -- 내 기록 --------------------------------
const pick = (x) => Object.fromEntries(Rank.RATING.map((k) => [k, x[k]]));
const asDoc = () => ({ name: Rank.profile().name, ...pick(Rank.fresh()), voids: 0, open: null, last: null });
/** 서버의 점수를 화면이 쓰는 기록에 옮긴다 */
const adopt = (doc) => {
  server = doc;
  Rank.saveProfile(Rank.sanitize({ ...Rank.profile(), ...pick(doc), name: doc.name }));
};
async function readLog(uid) {
  try {
    return JSON.parse((await read(`logs/${uid}`)).log);
  } catch (e) {
    if (e.type === 'missing' || e instanceof SyntaxError) return [];
    throw e;
  }
}
// 단계 모드를 어디까지 깼는지는 전적과 같은 글에 한 줄로 끼워 둔다 (이 줄을 모르는 예전 판은 읽을 때 버린다)
const withTrial = (p) => (p.trial ? [...p.history, { mode: 'trial', at: 0, done: p.trial, of: Rank.TRIALS }] : p.history);
const trialIn = (rows) => rows.reduce((n, h) => (h?.mode === 'trial' && Number.isFinite(h.done) ? Math.max(n, Rank.trialFrom(h.done, h.of || Rank.TRIALS_V1)) : n), 0);
/** 아직 고유 코드가 없으면 하나 차지한다. 다섯 자리에서 고르고, 자꾸 겹치면 자리를 늘린다 */
async function claimTag() {
  for (let i = 0; i < 8 && !server.tag; i++) {
    const lo = 10 ** (i < 5 ? 4 : 6);
    const tag = String(lo + (crypto.getRandomValues(new Uint32Array(1))[0] % (lo * 9)));
    try {
      await read(`tags/${tag}`); // 이미 누가 쓰고 있다
    } catch (e) {
      if (e.type !== 'missing') throw e;
      try {
        await commit(put(`tags/${tag}`, { uid: me.uid }, { isNew: true }), put(`players/${me.uid}`, { tag }));
        server.tag = tag;
      } catch (x) {
        if (x.type !== 'conflict' && x.type !== 'denied') throw x;
        server.tag = (await read(`players/${me.uid}`)).tag; // 그사이 누가 차지했거나, 다른 창에서 이미 정했다
      }
    }
  }
  if (!server.tag) throw fail('denied');
}
/** 두 곳의 전적을 시각 순서로 합친다 */
const merge = (a, b) => [...new Map([...b, ...a].map((h) => [`${h.at}|${h.mode}`, h])).values()].sort((x, y) => y.at - x.at);

/** 로그인한 계정을 열고 서버의 기록을 가져온다. 처음 쓰는 계정이면 기록을 만든다 */
async function ensure() {
  if (server) return;
  if (!account()) throw fail('nobody');
  const own = me.uid;
  await alive();
  let doc;
  let kept = [];
  try {
    doc = await read(`players/${own}`);
    kept = await readLog(own);
  } catch (e) {
    if (e.type !== 'missing') throw e;
    doc = asDoc();
    await commit(put(`players/${own}`, doc, { now: ['made'], isNew: true }));
  }
  if (me?.uid !== own) throw fail('nobody'); // 그사이 로그아웃했거나 다른 아이디로 들어왔다
  const old = Rank.profile().history;
  adopt(doc);
  Rank.saveProfile(Rank.sanitize({ ...Rank.profile(), history: merge(old, kept), trial: Math.max(Rank.profile().trial, trialIn(kept)) }));
  if (!server.tag) await claimTag().catch(() => {}); // 코드가 없어도 게임은 할 수 있다. 다음에 다시 받는다
  if (me?.uid !== own) throw fail('nobody');
  if (server.tag !== me.tag) (me.tag = server.tag), keep();
}
let opening = null;
const ready = () => (opening ||= ensure().finally(() => (opening = null)));

let savedLog = '';
let saving = null;
let renamed = false; // 이름을 바꿨는데 아직 서버에 올리지 못했다
/** 이름을 바꿨을 때 서버에도 올린다 */
export const rename = () => ((renamed = true), save());
/** 이름과 최근 전적을 올린다. 실패하면 다음에 다시 올린다 */
export async function save() {
  if (!on() || !account()) return;
  if (saving) return void (await saving.catch(() => 0), await save());
  saving = (async () => {
    const mine = renamed || server ? Rank.profile().name : ''; // 서버의 이름을 받기 전이면 지금 이름은 지어낸 것일 수 있다
    await ready();
    if (mine && mine !== server.name) {
      await commit(put(`players/${me.uid}`, { name: mine }));
      server.name = mine;
      Rank.saveProfile({ ...Rank.profile(), name: mine });
    }
    if (mine === Rank.profile().name) renamed = false; // 올리는 사이 또 바꿨으면 다음 차례에 올린다
    const log = JSON.stringify(withTrial(Rank.profile()));
    if (log === savedLog) return;
    // 처음이면 만들고, 있으면 덮어쓴다
    await call(`${cfg.hosts?.db || HOSTS.db}/${root()}:commit`, { writes: [{ update: { name: `${root()}/logs/${me.uid}`, fields: { log: enc(log) } } }] }, { Authorization: `Bearer ${await token()}` });
    savedLog = log;
  })();
  try {
    await saving;
  } finally {
    saving = null;
  }
}

/** 게임을 켰을 때: 로그인해 둔 계정을 열고 기록을 맞춘다. 지난번에 끝내지 않은 경기가 있으면 패배로 적고 바뀐 내용을 돌려준다 */
export async function start() {
  if (!on() || !account()) return null;
  await ready();
  const gone = await resume();
  save().catch(() => {});
  return gone;
}

// -- SHADOW 아이디 ---------------------------
// 아이디와 비밀번호 하나로 SHADOW.net 과 두 게임이 같은 계정을 연다 (shadow-net/src/cloud.js 와 같은 계산).
//   로그인 계정  아이디에서 만든 이름, 비밀번호에서 만든 암호(auth).  logs/{나} = 비밀번호에서 만든 열쇠(key)로 봉한 code
//   되찾는 계정  code 에서 만든 이름과 암호.  logs/{나} = code 로 봉한 { id, auth }. 비밀번호를 다시 정할 때 SHADOW.net 이 읽는다
const ROUNDS = 600000;
export const ID = /^[a-z][a-z0-9_]{3,15}$/;
export const cleanId = (s) => String(s || '').replace(/\s+/g, '').toLowerCase();
const mail = async (salt, v) => `${(await hex(`${salt}:${v}`)).slice(0, 24)}@players.shadows.invalid`;
const loginKeys = async (who, auth) => ({ email: await mail('shadow-net-id', who), password: auth });
const backKeys = async (code) => ({ email: await mail('shadow-net-back-id', code), password: (await hex(`shadow-net-back-key:${code}`)).slice(0, 48) });
const backBox = (code) => hex(`shadow-net-back-box:${code}`);
const label = (who) => `shadow-net-vault:${who}`;
const derive = async (who, word) => vault.derive(word, await hex(`shadow-net-salt:${who}`), ROUNDS);
const sealed = async (who, key, code) => vault.seal(key, JSON.stringify({ code }), label(who));
async function unsealed(who, key, box) {
  const s = box ? await vault.unseal(key, box, label(who)) : null;
  return s ? JSON.parse(s).code : '';
}
/** 잠깐 연 계정의 글 (logs/{나}) */
const noteAt = (d) => `${root()}/logs/${d.localId}`;
async function note(d) {
  try {
    return JSON.parse(plain(await call(`${cfg.hosts?.db || HOSTS.db}/${noteAt(d)}`, null, { Authorization: `Bearer ${d.idToken}` })).log);
  } catch (e) {
    if (e.type === 'missing' || e instanceof SyntaxError) return null;
    throw e;
  }
}
const keepNote = (d, o) => call(`${cfg.hosts?.db || HOSTS.db}/${root()}:commit`, { writes: [{ update: { name: noteAt(d), fields: { log: enc(JSON.stringify(o)) } } }] }, { Authorization: `Bearer ${d.idToken}` });
/** 이 기록으로 만든 아이디. 없으면 '' */
async function idOf(code) {
  let r;
  try {
    r = await enter(await backKeys(code));
  } catch (e) {
    if (e.type === 'bad') return '';
    throw e;
  }
  const n = await note(r);
  const s = n ? await vault.unseal(await backBox(code), n.box, 'shadow-net-back') : null;
  return s ? JSON.parse(s).id : '';
}
/** 되찾는 계정에 아이디를 적고, 로그인 계정에 다 됐다고 적는다 */
async function settleId(who, code, d, login) {
  const keys = await backKeys(code);
  let r;
  try {
    r = await enter(keys);
  } catch (e) {
    if (e.type !== 'bad') throw e;
    r = await create(keys);
  }
  await keepNote(r, { v: 1, box: await vault.seal(await backBox(code), JSON.stringify({ id: who, auth: d.auth, next: '' }), 'shadow-net-back') });
  await keepNote(login, { v: 1, box: await sealed(who, d.key, code), back: true });
}
/** 이 값으로 여는 게임 계정으로 들어온다. 없으면 만든다 */
async function take(code, who, login) {
  if (account()?.code !== code) {
    if (job) throw fail('busy');
    if (opening) await opening.catch(() => {});
    const keys = await keysOf(code);
    let d;
    try {
      d = await enter(keys);
    } catch (e) {
      if (e.type !== 'bad') throw e;
      d = await create(keys);
    }
    const was = account();
    if (was) {
      // 아이디 없이 하던 기록은 이 컴퓨터에 따로 남겨 둔다. 여기서 깬 단계는 그대로 쓴다
      if (!was.id) store.set([...(store.get(LEFT) || []), { uid: was.uid, code: was.code, refresh: was.refresh, tag: was.tag }], LEFT);
      Rank.saveProfile({ ...Rank.fresh(), name: Rank.profile().name, trial: was.id ? 0 : Rank.profile().trial });
    }
    server = null;
    savedLog = '';
    renamed = false;
    signed(code, d);
  }
  Object.assign(me, { id: who, login });
  keep();
  await ready();
  await resume();
  save().catch(() => {});
}
export async function signIn(raw, word) {
  const who = cleanId(raw);
  if (!ID.test(who)) throw fail('login');
  const d = await derive(who, word);
  let login;
  try {
    login = await enter(await loginKeys(who, d.auth));
  } catch (e) {
    throw e.type === 'bad' ? fail('login') : e;
  }
  const n = await note(login);
  if (!n) throw fail('half');
  const code = (await unsealed(who, d.key, n.box)) || (await unsealed(who, d.key, n.old));
  if (!code) throw fail('broken');
  await take(code, who, login.refreshToken);
  if (!n.back || n.old) settleId(who, code, d, login).catch(() => {}); // 지난번에 다 적지 못한 것을 마저 적는다
}
/** 새 아이디. 아이디 없이 하던 기록이 있으면 그 기록에 붙이고, 없으면 새 기록을 만든다 */
export async function signUp(raw, word) {
  const who = cleanId(raw);
  if (!ID.test(who)) throw fail('id');
  const had = !!account() && !id();
  let code = had ? me.code : random(CODE_LEN);
  const was = had ? await idOf(code) : '';
  if (was && was !== who) throw Object.assign(fail('linked'), { id: was });
  const d = await derive(who, word);
  const keys = await loginKeys(who, d.auth);
  let login;
  try {
    login = await create(keys);
  } catch (e) {
    if (e.type !== 'bad') throw e;
    try {
      login = await enter(keys); // 내가 만들다 만 아이디면 이어서 마무리한다
    } catch (x) {
      throw x.type === 'bad' ? fail('taken') : x;
    }
    const n = await note(login);
    const kept = n ? (await unsealed(who, d.key, n.box)) || (await unsealed(who, d.key, n.old)) : '';
    if (n && (!kept || (had && kept !== code))) throw fail('taken');
    if (kept) code = kept; // 금고까지 만들고 끊겼다. 비밀번호가 맞으니 그 기록의 주인이다
  }
  await keepNote(login, { v: 1, box: await sealed(who, d.key, code), back: false });
  await take(code, who, login.refreshToken);
  await settleId(who, code, d, login).catch(() => {}); // 못 적었으면 다음에 로그인할 때 적는다
}
/** 아이디 없이 하던 기록으로 SHADOW.net 에서 이미 아이디를 만들었으면 그 아이디를 따른다. 아이디가 없으면 false */
export async function findId() {
  const { code } = account();
  const who = await idOf(code);
  if (!who || account()?.code !== code) return false;
  me.id = who;
  keep();
  return true;
}
/** 다른 곳에서 비밀번호가 바뀌었는지 본다. 바뀌었으면 로그인을 푼다 */
async function alive() {
  const { login } = me;
  if (!login) return;
  let d = null;
  try {
    d = await renew(login);
  } catch (e) {
    if (e.type !== 'bad') throw e;
    if (!/TOKEN_EXPIRED|INVALID_REFRESH_TOKEN|USER_NOT_FOUND|USER_DISABLED/.test(e.message) || me?.login !== login) return;
    signOut();
    onGone();
    throw fail('nobody');
  }
  if (me?.login !== login || !d.refresh_token || d.refresh_token === login) return;
  me.login = d.refresh_token;
  keep();
}
/** 로그아웃: 이 컴퓨터에 적어 둔 이름, 티어, 전적도 지운다. 모두 서버에 있다 */
export function signOut() {
  me = null;
  server = null;
  savedLog = '';
  renamed = false;
  store.set(null);
  Rank.saveProfile(Rank.fresh());
  Rank.reload();
}

// -- 고유 코드와 친구 ------------------------
/** 내 고유 코드 (숫자만). 아직 못 받았으면 '' */
export const myTag = () => account()?.tag || '';
/** 코드를 아직 못 받았으면 다시 받는다 */
export async function ensureTag() {
  await ready();
  if (!server.tag) await claimTag();
  if (server.tag !== me.tag) (me.tag = server.tag), keep();
  return me.tag;
}
/** '이름#12345', '#12345', '12345' 에서 숫자만 */
export const cleanTag = (s) => /(?:^|#)\s*([1-9]\d{4,6})\s*$/.exec(String(s ?? '').trim())?.[1] || '';
/** 다른 사람의 이름, 고유 코드, 티어 */
export async function playerCard(uid) {
  const d = await read(`players/${uid}`);
  return { uid, name: Rank.cleanName(d.name) || '이름 없음', tag: cleanTag(d.tag), points: d.points };
}
export async function findByTag(tag) {
  await ready();
  try {
    return await playerCard((await read(`tags/${tag}`)).uid);
  } catch (e) {
    throw e.type === 'missing' ? fail('tag') : e;
  }
}
/** 나와 이어진 사람 모두: { id, uid: 상대, mine: 내가 보낸 요청인지, ok: 친구인지, key, at } */
export async function links() {
  await ready();
  const rows = await call(
    `${cfg.hosts?.db || HOSTS.db}/${root()}:runQuery`,
    { structuredQuery: { from: [{ collectionId: 'links' }], where: { fieldFilter: { field: { fieldPath: 'who' }, op: 'ARRAY_CONTAINS', value: enc(me.uid) } }, limit: 200 } },
    { Authorization: `Bearer ${await token()}` },
  );
  return rows
    .filter((r) => r.document)
    .map((r) => [r.document.name.split('/').pop(), plain(r.document)])
    .map(([id, d]) => ({ id, uid: d.who.find((u) => u !== me.uid), mine: d.from === me.uid, ok: d.ok, key: d.key, at: Date.parse(d.at.ts) || 0 }));
}
/** 친구 요청을 보낸다 */
export async function askLink(uid) {
  await ready();
  const who = [me.uid, uid].sort();
  const key = random(32);
  await commit(put(`links/${who.join('_')}`, { who, from: me.uid, ok: false, key }, { now: ['at'], isNew: true }));
}
export const acceptLink = (id) => commit(put(`links/${id}`, { ok: true }));
/** 거절, 요청 취소, 친구 끊기 */
export const cutLink = (id) => commit({ delete: `${root()}/links/${id}` });
/** 두 사람만 아는 값으로 내가 진짜임을 보인다 (값 자체는 보내지 않는다) */
export const proof = (key, nonce, uid) => hex(`shadows-link:${key}:${nonce}:${uid}`);

// -- 경쟁전 ---------------------------------
// 한 창에서 경쟁전을 두는 동안 다른 창이 '끝내지 않은 경기'로 잘못 처리하지 않게 이름표를 걸어 둔다
let release = null;
const hold = () => new Promise((got) => (globalThis.navigator?.locks ? navigator.locks.request('shadows-ranked', { ifAvailable: true }, (l) => (got(), l && new Promise((r) => (release = r)))) : got()));
const letGo = () => (release?.(), (release = null));
const busyElsewhere = async () => (globalThis.navigator?.locks && !release ? navigator.locks.request('shadows-ranked', { ifAvailable: true }, (l) => !l) : false);

/** 상대를 찾기 전에: 계정과 기록을 준비하고 지난 결과 정산을 마친다 */
export async function prepare() {
  await ready();
  if (job) await job.catch(() => {});
  adopt(await read(`players/${me.uid}`)); // 다른 기기에서 바뀌었을 수 있다
  if (server.open) await resume();
  if (job) await job;
  if (server.open) throw fail('busy');
}
const BOT = 'ai'; // AI 와 둔 경기의 상대 자리에 적는 이름
const newId = () => random(20);
const known = (d) => ({ uid: d.uid, name: Rank.cleanName(d.name) || '상대', points: d.points, rating: d.hidden });

/** 방장: 경기를 연다. 상대의 이름과 점수는 상대가 보낸 말이 아니라 서버에서 읽는다 */
export async function open(foeUid) {
  const foe = await read(`players/${foeUid}`);
  const id = newId();
  await commit(
    put(`matches/${id}`, { a: me.uid, b: foeUid, ra: server.hidden, rb: foe.hidden, ok: false, ca: '', cb: '', ta: null, tb: null }, { now: ['at'], isNew: true }),
    put(`players/${me.uid}`, { open: id }),
  );
  server.open = id;
  await hold();
  return { id, foe: known({ ...foe, uid: foeUid }) };
}
/** AI 와 두는 경기를 연다. 열자마자 시작한 것이라 도중에 나가면 패배다 */
export async function openBot() {
  const id = newId();
  await commit(
    put(`matches/${id}`, { a: me.uid, b: BOT, ra: server.hidden, rb: server.hidden, ok: true, ca: '', cb: '', ta: null, tb: null }, { now: ['at'], isNew: true }),
    put(`players/${me.uid}`, { open: id }),
  );
  server.open = id;
  await hold();
}
/** 참가자: 방장이 연 경기에 들어간다 */
export async function confirm(id, hostUid) {
  if (!/^[A-Z0-9]{20}$/.test(id)) throw fail('bad');
  const [m, foe] = await Promise.all([read(`matches/${id}`), read(`players/${hostUid}`)]);
  if (m.a !== hostUid || m.b !== me.uid) throw fail('bad');
  await commit(put(`matches/${id}`, { ok: true }), put(`players/${me.uid}`, { open: id }));
  server.open = id;
  await hold();
  return { id, foe: { ...known({ ...foe, uid: hostUid }), rating: m.ra } };
}
/** 방장: 상대가 끝내 들어오지 않았다 */
export async function drop() {
  if (!server?.open) return;
  await commit(put(`players/${me.uid}`, { open: null }));
  server.open = null;
  letGo();
}

const side = (m) => (m.a === me.uid ? { mine: m.ca, theirs: m.cb, rival: m.rb, claim: 'ca', time: 'ta' } : { mine: m.cb, theirs: m.ca, rival: m.ra, claim: 'cb', time: 'tb' });
/** 서버의 점수에 결과를 반영한 새 점수. 규칙이 같은 계산으로 검사한다 */
const next = (win, rival, left, bot) => Rank.applyRanked({ ...Rank.fresh(), ...pick(server) }, { win, foe: rival, left, bot });

/** 결과를 적고 점수를 옮긴다. 돌려주는 값: 'done' | 'void'(서로 이겼다고 해서 무효) */
async function settle(id, win, left) {
  let m = await read(`matches/${id}`);
  const base = pick(server);
  const s = side(m);
  const bot = m.b === BOT;
  const move = async (w, ...first) => {
    const st = pick(next(w, s.rival, left, bot).state);
    // 패배를 스스로 인정하면 쌓인 무효가 하나 줄어든다 (규칙의 voidsAfter)
    const voids = !w && (first.length || s.mine === 'loss') ? Math.max(0, server.voids - 1) : server.voids;
    const done = { ...st, voids, open: null, last: m.at };
    await commit(...first, put(`players/${me.uid}`, done));
    Object.assign(server, done);
  };
  const claim = (how) => put(`matches/${id}`, { [s.claim]: how }, { now: [s.time] });
  if (!s.mine && !win) await move(false, claim('loss'));
  else if (s.mine === 'loss') await move(false);
  else if (bot) await move(true, ...(s.mine ? [] : [claim('win')])); // 기다릴 상대가 없다
  else {
    if (!s.mine) await commit(claim('win'));
    // 상대가 패배를 적기를 기다린다. 나가 버렸다면 30초 뒤 승리로 친다
    const t0 = Date.now();
    for (let i = 0; ; i++) {
      m = await read(`matches/${id}`);
      const { theirs } = side(m);
      if (theirs === 'win') {
        if (server.voids >= 5) await move(false);
        else {
          await commit(put(`players/${me.uid}`, { open: null, last: m.at, voids: server.voids + 1 }));
          Object.assign(server, base, { open: null, last: m.at, voids: server.voids + 1 });
          return 'void';
        }
        break;
      }
      if (theirs === 'loss' || Date.now() - t0 > (cfg.silence ?? SILENCE_MS)) {
        await move(true);
        break;
      }
      await wait(cfg.pace ?? (i < 5 ? 1200 : 4000));
    }
  }
  return 'done';
}
/** 정산이 끝나면 화면의 점수를 서버와 맞춘다 */
function run(id, win, left) {
  store.set({ id, win, left }, RESULT);
  job = (async () => {
    try {
      for (let i = 0; ; i++) {
        try {
          const how = await settle(id, win, left);
          store.set(null, RESULT);
          adopt(server);
          return how;
        } catch (e) {
          if (e.type !== 'offline' || i >= 5) throw e;
          await wait(2000 * 2 ** i); // 잠깐 끊긴 것이면 이어서 적는다
        }
      }
    } finally {
      job = null;
      letGo();
    }
  })();
  return job;
}
/** 끝난 판의 결과를 서버에 적는다. 화면은 기다리지 않아도 된다 */
export function finish(win, left = false) {
  if (!server?.open) return Promise.resolve('none');
  return run(server.open, win, left);
}

/** 서버에 열려 있는 경기를 정리한다: 안 열린 경기는 취소, 이겼다고 적어 둔 경기는 마저 정산, 나머지는 도중에 나간 것이라 패배 */
let resuming = null;
const resume = () => (resuming ||= tidy().finally(() => (resuming = null)));
async function tidy() {
  if (!server.open || job || (await busyElsewhere())) return null;
  const id = server.open;
  const m = await read(`matches/${id}`);
  if (!m.ok) return void (await drop());
  const s = side(m);
  const kept = store.get(RESULT);
  if (kept?.id === id) return void run(id, !!kept.win, !!kept.left).catch(() => {}); // 결과는 났는데 서버에 다 적지 못했다
  if (s.mine === 'win') return void run(id, true, false).catch(() => {});
  const { change } = next(false, s.rival, true);
  await run(id, false, true);
  if (s.mine) return null; // 패배는 이미 적었고 점수만 남아 있었다
  Rank.saveProfile(Rank.addHistory(Rank.profile(), { mode: 'ranked', win: false, foe: m.b === BOT ? 'AI 그림자' : '상대', at: Date.now(), delta: change.placing ? null : change.delta, points: change.points, turns: 0, left: true }));
  return change;
}

/** 오류를 사람이 읽을 문장으로 */
export function errorText(e) {
  switch (e?.type) {
    case 'offline':
      return '기록 서버에 연결하지 못했습니다. 인터넷 연결을 확인하고 다시 시도하세요.';
    case 'many':
      return '너무 여러 번 시도했습니다. 몇 분 뒤에 다시 시도하세요.';
    case 'nobody':
      return 'SHADOW 아이디로 로그인해 주세요.';
    case 'login':
      return '아이디나 비밀번호가 맞지 않습니다.';
    case 'half':
      return '만들다 만 아이디입니다. 새 아이디에서 같은 아이디와 비밀번호를 넣으면 이어집니다.';
    case 'broken':
      return '이 아이디에 저장된 기록을 열지 못했습니다. SHADOW.net에서 비밀번호를 다시 정해 주세요.';
    case 'id':
      return '아이디는 영문 소문자로 시작하는 4~16자입니다. 숫자와 밑줄도 쓸 수 있습니다.';
    case 'taken':
      return '이미 있는 아이디입니다. 다른 아이디를 넣어 주세요.';
    case 'linked':
      return `이 기록은 이미 아이디 ${e.id}에 이어져 있습니다. 그 아이디로 로그인하세요.`;
    case 'tag':
      return '그 코드를 쓰는 사람이 없습니다. 숫자를 다시 확인하세요.';
    case 'busy':
      return '지난 경쟁전 결과를 정리하는 중입니다. 잠시 뒤 다시 시도하세요.';
    default:
      return '기록 서버가 요청을 받아들이지 않았습니다. 잠시 뒤 다시 시도하세요.';
  }
}
