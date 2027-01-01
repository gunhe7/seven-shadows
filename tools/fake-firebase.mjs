// 시험용 Firebase: 로그인과 Firestore 를 흉내 내는 작은 서버. firebase/firestore.rules 를 읽어 그대로 실행한다.
// 규칙 언어의 일부만 알아듣는다(이 프로젝트가 쓰는 만큼). 진짜 서버에서의 확인은 test-cloud.mjs --real 이 한다.
import { createServer } from 'node:http';
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const RULES = join(dirname(dirname(fileURLToPath(import.meta.url))), 'firebase', 'firestore.rules');

/** 규칙 문법 -> JS */
function compile(text) {
  const js = (e) =>
    e
      .replace(/\/databases\/\$\(db\)\/documents\/(\w+)\/\$\((\w+)\)/g, '`$1/${$2}`')
      .replace(/duration\.value\((\d+), 's'\)/g, '($1 * 1e6)')
      .replace(/([\w.]+)\.matches\('([^']*)'\)/g, "new RegExp('^(?:$2)$$').test($1)")
      .replace(/([\w.]+) is (\w+)/g, "isType($1, '$2')")
      .replace(/([\w.]+) in (\[[^\]]*\]|[\w.]+\.who)/g, '$2.includes($1)')
      .replace(/\.size\(\)/g, '.length')
      .replace(/math\./g, 'Math.')
      .replace(/ == /g, ' === ')
      .replace(/ != /g, ' !== ');
  const src = text.replace(/^\s*\/\/.*$/gm, '');
  const fns = [...src.matchAll(/function (\w+)\(([^)]*)\) \{([\s\S]*?)\n?\s*\}(?=\n)/g)].map(([, n, a, b]) => `function ${n}(${a}) {${js(b)}}`);
  const rules = {};
  for (const [, col, v, body] of src.matchAll(/match \/(\w+)\/\{(\w+)\} \{([\s\S]*?)\n {4}\}/g)) {
    rules[col] = {};
    for (const [, ops, cond] of body.matchAll(/allow ([\w, ]+): if ([\s\S]*?);/g))
      for (const op of ops.split(',')) rules[col][op.trim()] = new Function('request', 'resource', 'get', 'getAfter', 'exists', 'isType', v, `${fns.join('\n')}\nreturn (${js(cond)});`);
  }
  return rules;
}
const isType = (v, t) => (t === 'string' ? typeof v === 'string' : t === 'int' ? Number.isInteger(v) : t === 'list' ? Array.isArray(v) : typeof v === t);
/** 규칙이 보는 문서: diff / keys 를 가진 객체 */
const view = (d) => {
  const o = { ...d };
  const set = (list) => ({ hasOnly: (a) => list.every((k) => a.includes(k)), hasAll: (a) => a.every((k) => list.includes(k)) });
  Object.defineProperty(o, 'keys', { value: () => set(Object.keys(d)) });
  Object.defineProperty(o, 'diff', { value: (x) => ({ affectedKeys: () => set([...new Set([...Object.keys(d), ...Object.keys(x)])].filter((k) => d[k] !== x[k])) }) });
  return o;
};

/** 시각은 백만분의 1초 정수. skip(ms) 으로 시계를 앞당긴다 */
export function startFake(port = 0) {
  const rules = compile(readFileSync(RULES, 'utf8').replace(/\r\n/g, '\n'));
  const users = new Map(); // email -> { uid, password }
  const docs = new Map(); // 'players/uid' -> 값
  let ahead = 0;
  let down = false;
  const log = [];
  const nowUs = () => (Date.now() + ahead) * 1000;
  const iso = (us) => `${new Date(Math.floor(us / 1000)).toISOString().slice(0, -1)}${String(us % 1000).padStart(3, '0')}Z`;
  const us = (s) => Date.parse(`${s.slice(0, 23)}Z`) * 1000 + Number((s.slice(23, -1) || '0').padEnd(3, '0'));
  const dec = (v) => ('arrayValue' in v ? (v.arrayValue.values || []).map(dec) : 'integerValue' in v ? Number(v.integerValue) : 'timestampValue' in v ? us(v.timestampValue) : 'nullValue' in v ? null : (v.stringValue ?? v.booleanValue));
  const TIMES = ['at', 'ta', 'tb', 'last', 'made'];
  const enc = (k, v) => (Array.isArray(v) ? { arrayValue: { values: v.map((x) => enc(k, x)) } } : v === null ? { nullValue: null } : typeof v === 'boolean' ? { booleanValue: v } : typeof v === 'string' ? { stringValue: v } : TIMES.includes(k) ? { timestampValue: iso(v) } : { integerValue: String(v) });
  const need = (map) => (path) => {
    if (!map.has(path)) throw new Error(`없는 문서 ${path}`);
    return { data: view(map.get(path)) };
  };
  const allowed = (op, path, uid, before, after, time) => {
    const [col, id] = path.split('/');
    const rule = rules[col]?.[op];
    const old = before.get(path);
    const request = { auth: uid ? { uid } : null, time, resource: { data: after.has(path) ? view(after.get(path)) : null } };
    try {
      return !!rule && rule(request, old ? { data: view(old) } : null, need(before), need(after), (p) => before.has(p), isType, id) === true;
    } catch (e) {
      log.push(`${op} ${path}: ${e.message}`);
      return false; // 규칙을 계산하다 오류가 나면 거절 (진짜와 같다)
    }
  };
  const shape = (path) => ({ name: `projects/fake/databases/(default)/documents/${path}`, fields: Object.fromEntries(Object.entries(docs.get(path)).map(([k, v]) => [k, enc(k, v)])) });
  const server = createServer(async (req, res) => {
    let body = '';
    for await (const c of req) body += c;
    const send = (code, o) => (res.writeHead(code, { 'Content-Type': 'application/json', 'Access-Control-Allow-Origin': '*', 'Access-Control-Allow-Headers': '*' }), res.end(JSON.stringify(o)));
    const no = (code, message) => send(code, { error: { code, message } });
    if (req.method === 'OPTIONS') return send(200, {});
    if (down) return no(503, 'UNAVAILABLE');
    const q = body ? JSON.parse(body) : null;
    const url = decodeURIComponent(req.url.split('?')[0]);
    const verOf = (uid) => [...users.values()].find((u) => u.uid === uid)?.ver ?? 0; // 비밀번호를 바꾸면 전에 연 로그인은 풀린다
    const open = (uid) => ({ localId: uid, user_id: uid, idToken: `t:${uid}`, id_token: `t:${uid}`, refreshToken: `r:${uid}:${verOf(uid)}`, refresh_token: `r:${uid}:${verOf(uid)}`, expiresIn: '3600', expires_in: '3600' });
    if (url.endsWith('accounts:signUp')) {
      if (users.has(q.email)) return no(400, 'EMAIL_EXISTS');
      const uid = `u${Math.random().toString(36).slice(2, 14).padEnd(16, 'x')}${users.size}`;
      users.set(q.email, { uid, password: q.password, ver: 0 });
      return send(200, open(uid));
    }
    if (url.endsWith('accounts:signInWithPassword')) {
      const u = users.get(q.email);
      return u && u.password === q.password ? send(200, open(u.uid)) : no(400, 'INVALID_LOGIN_CREDENTIALS');
    }
    if (url.endsWith('accounts:update')) {
      const u = [...users.values()].find((x) => `t:${x.uid}` === q.idToken);
      if (!u) return no(400, 'INVALID_ID_TOKEN');
      if (q.password) (u.password = q.password), u.ver++;
      return send(200, open(u.uid));
    }
    if (url.endsWith('/token')) {
      const [, uid, ver] = q.refresh_token.split(':');
      return Number(ver) === verOf(uid) ? send(200, open(uid)) : no(400, 'TOKEN_EXPIRED');
    }
    const uid = /^Bearer t:(.+)$/.exec(req.headers.authorization || '')?.[1] || null;
    const root = '/databases/(default)/documents';
    const rest = url.slice(url.indexOf(root) + root.length);
    if (rest === ':commit') {
      const time = nowUs();
      const after = new Map(docs);
      const jobs = [];
      for (const w of q.writes) {
        const path = (w.delete || w.update.name).split('/documents/')[1];
        const old = docs.get(path);
        if (w.delete) {
          after.delete(path);
          jobs.push(['delete', path]);
          continue;
        }
        if (w.currentDocument && w.currentDocument.exists !== !!old) return no(old ? 409 : 404, 'precondition');
        const set = Object.fromEntries(Object.entries(w.update.fields || {}).map(([k, v]) => [k, dec(v)]));
        const next = w.updateMask ? { ...old, ...set } : set;
        for (const t of w.updateTransforms || []) next[t.fieldPath] = time;
        after.set(path, next);
        jobs.push([old ? 'update' : 'create', path]);
      }
      for (const [op, path] of jobs) if (!allowed(op, path, uid, docs, after, time)) return no(403, `규칙이 거절: ${op} ${path}`);
      for (const [op, path] of jobs) op === 'delete' ? docs.delete(path) : docs.set(path, after.get(path));
      return send(200, { commitTime: iso(time) });
    }
    if (rest === ':runQuery') {
      // 이 게임이 쓰는 질문 하나만 안다: 어느 묶음에서 who 에 누가 들어 있는 문서
      const { from, where, limit } = q.structuredQuery;
      const { field, op, value } = where.fieldFilter;
      if (op !== 'ARRAY_CONTAINS') return no(400, op);
      const hits = [...docs.keys()].filter((p) => p.startsWith(`${from[0].collectionId}/`) && docs.get(p)[field.fieldPath]?.includes(dec(value))).slice(0, limit);
      if (dec(value) !== uid || !hits.every((p) => allowed('list', p, uid, docs, docs, nowUs()))) return no(403, '규칙이 거절: list');
      return send(200, hits.length ? hits.map((p) => ({ document: shape(p) })) : [{ readTime: iso(nowUs()) }]);
    }
    const path = rest.slice(1);
    if (!allowed('get', path, uid, docs, docs, nowUs())) return no(403, `규칙이 거절: get ${path}`);
    if (!docs.has(path)) return no(404, 'NOT_FOUND');
    return send(200, shape(path));
  });
  server.keepAliveTimeout = 240000; // 진짜 서버처럼 쉬는 연결을 4분 둔다. 노드의 기본값(5초)이면 마침 그때 보낸 말의 답을 잃는다
  return new Promise((done) =>
    server.listen(port, '127.0.0.1', () => {
      const at = `http://127.0.0.1:${server.address().port}`;
      done({ cloud: { project: 'fake', key: 'fake', hosts: { auth: at, token: at, db: at } }, docs, users, log, skip: (ms) => (ahead += ms), offline: (v) => (down = v), close: () => server.close() });
    }),
  );
}
if (process.argv[1]?.endsWith('fake-firebase.mjs')) startFake(Number(process.argv[2]) || 5290).then((f) => console.log(JSON.stringify(f.cloud)));
