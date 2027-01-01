// 실행기(native/src/js) 시험: node 와 C++ 로 돌려 글자까지 견준다 (native/test/rules.mjs). 게임 코드가 쓰는 말씨만 쓴다
const say = (name, v) => console.log(`${name} ${JSON.stringify(v)}`);
let seed = 7;
const rnd = (n) => ((seed = (seed * 1103515245 + 12345) % 2147483648), Math.floor((seed / 2147483648) * n));

// Map 과 Set 을 마구 넣고 지운다 (지우는 동안 돌기, 여덟 개 둘레에서 줄었다 늘기)
for (let round = 0; round < 40; round++) {
  const m = new Map();
  const s = new Set();
  for (let i = 0; i < 400; i++) {
    const k = rnd(3) ? `k${rnd(24)}` : rnd(24);
    if (rnd(5) < 2 + (i % 60 > 30 ? 2 : 0)) m.delete(k), s.delete(k);
    else m.set(k, i), s.add(k);
    if (i % 37 === 0) for (const [q, v] of m) if (v % 3 === 0) m.delete(q);
  }
  say(`지도${round}`, [m.size, [...m], s.size, [...s]]);
}
{
  const m = new Map([['a', 1], ['b', 2]]);
  const seen = [];
  for (const [k, v] of m) {
    seen.push(k);
    if (v < 5) m.set(k + k, v + 2), m.delete(k);
  }
  m.forEach((v, k) => seen.push(`${k}:${v}`));
  say('돌면서 넣기', [seen, [...m.keys()], [...m.values()], m.has('a'), m.get('zz') ?? null, new Map(m).size]);
  const many = new Map();
  for (let i = 0; i < 20000; i++) many.set(i, i), i >= 3 && many.delete(i - 3);
  say('긴 줄', [...many]);
}
// 객체: 열쇠 차례, 펼치기, 지우기
{
  const o = { b: 1, 2: 'x', a: 2, 1: 'y' };
  o.c = 3;
  delete o.b;
  o.b = 4;
  say('객체', [Object.keys(o), Object.entries(o), { ...o, a: 9, z: null }, 'a' in o, 'q' in o, Object.assign({}, { u: 1 }, null, { u: 2, w: [1] })]);
  const { a, zz = 5, ...rest } = o;
  const [p, , q = 7, ...r] = [1, 2, undefined, 4, 5];
  say('풀기', [a, zz, rest, p, q, r]);
  const big = {};
  for (let i = 0; i < 60; i++) big[`k${(i * 7) % 60}`] = i;
  for (let i = 0; i < 60; i += 3) delete big[`k${i}`];
  say('큰 객체', big);
  say('묶음', Object.fromEntries(Object.entries({ x: 1, y: 2 }).map(([k, v]) => [k + k, v * 2])));
}
// 배열
{
  const l = Array.from({ length: 30 }, (_, i) => ({ i, k: rnd(6) }));
  say('차례 지키는 정렬', l.slice().sort((x, y) => x.k - y.k));
  say('글자 정렬', [[10, 9, 1, 2, 100].sort(), ['나', '가', 'b', 'a', 'B'].sort(), [3, 1, 2].sort((x, y) => y - x)]);
  const a = [1, 2, 3, 4, 5, 6];
  say('자르고 붙이기', [a.splice(1, 2, 'x', 'y', 'z'), a, a.splice(-2), a, a.slice(-2), a.indexOf('z'), a.includes(NaN), [NaN].includes(NaN), a.at(-1), a.concat([7, [8]], 9)]);
  say('펴기', [[1, [2, [3, [4]]]].flat(), [[1, 2], [3]].flatMap((v) => [...v, 0]), [1, 2, 3].reduce((s, v) => s + v), [...[3, 4].entries()]]);
  say('찾기', [a.find((v) => v === 'q') ?? null, a.findIndex((v) => v === 'x'), [1, 2, 3, 4].findLast((v) => v % 2), a.some((v) => v === 1), a.every((v) => v), [1, 2, 3].reverse(), new Array(3).fill(0), Array.isArray(a)]);
  const e = [];
  e[3] = 1;
  e.length = 5;
  say('빈 칸', [e.length, e[0] === undefined, e.join('-'), [1, null, undefined, 2].join()]);
  a.viewing = true;
  say('이름 붙인 배열', [a.viewing, a.nothing === undefined, a.length]);
}
// 글자
{
  const s = '그림자 SHADOWS 7판, 그림자';
  say('글자', [s.length, s.slice(-3), s.indexOf('판'), s.split(' '), s.split(''), s.replace('그림자', (m) => m + '!'), s.replace(/그(림)자/g, '[$1]'), s.replaceAll('그', '크'), s.toLowerCase(), s.charCodeAt(0), s[1], s.at(-1), s.substring(4, 2), s.startsWith('그림'), s.endsWith('자'), s.includes('SH')]);
  say('채우기', ['7'.padStart(3, '0'), 'a'.padEnd(3, 'xy'), ' \n a '.trim(), 'ab'.repeat(3), 'b'.localeCompare('a'), '가'.localeCompare('나'), String.fromCharCode(65, 44032), 'a-b_c'.split(/[-_]/), 'x1y22'.match(/\d+/g), 'k=v'.match(/(\w)=(\w)/).slice(1), 'zz'.match(/a/)]);
  say('모두 찾기', [...'a1b22c333'.matchAll(/([a-z])(\d+)/g)].map((m) => [m[0], m[1], m[2]]));
  say('정규식', [/^\d{2,3}$/.test('123'), /(?:a|b)+?c/i.exec('xABc')[0], 'A B  C'.replace(/\s+/g, '_'), 'x.y'.split('.')]);
}
// 수
{
  say('수', [0.1 + 0.2, 1e21, 1e-7, 123456789012345680000, 1 / 3, -0, 5e-324, 1.7976931348623157e308, 100, 1.5e300, (25).toString(2), (255).toString(16), (0.5).toString(), (1234.5678).toFixed(2), (1.005).toFixed(2), (2.5).toFixed(0), (-1.5).toFixed(0), (1234567.891).toLocaleString()]);
  say('바꾸기', [parseInt('12px'), parseInt('0x1f'), parseInt('z', 36), parseFloat('3.14abc'), Number(''), Number('12a') || 0, +'7', Number(null), Number(true), '5' * '2', '5' + 2, 7 % -3, -7 % 3, 2 ** 10, 7 / 0 > 1e308, ~~-3.7, -3.7 | 0, 5 >>> 1, -5 >>> 28, 1 << 31, 6 ^ 3]);
  say('셈', [Math.round(-2.5), Math.round(2.5), Math.round(0.49999999999999994), Math.trunc(-3.7), Math.sign(-3), Math.hypot(3, 4), Math.max(), Math.min(1, 'a'), Math.max(...[1, 5, 3]), Math.atan2(1, 1), Math.cbrt(27), Math.log2(8), Number.isInteger(5), Number.isFinite('5'), isNaN('x')].map((v) => (typeof v === 'number' && !Number.isFinite(v) ? String(v) : v)));
  say('견주기', [null === undefined, `${[1, 2]}`, `${{}}`, typeof null, typeof undefined, typeof (() => 0), typeof 'x', !!'', !!'0', null ?? 1, 0 || 2, 0 ?? 2, 'b' > 'a', '10' < '9', 10 < '9']);
}
// 잡은 변수, 마무리
{
  const fs = [];
  for (let i = 0; i < 3; i++) fs.push(() => i++);
  const first = fs.map((f) => f());
  let out = '';
  for (let i = 0; i < 4; i++) for (let j = 0; j < 4; j++) {
    if (j === 2) break;
    if (i === 1) continue;
    out += `${i}${j} `;
  }
  const t = (x) => {
    try {
      if (x === 1) return '돌려줌';
      if (x === 2) throw new Error('탈');
      return '끝';
    } catch (e) {
      return e.message;
    } finally {
      out += `f${x}`;
    }
  };
  const sw = (x) => { let r = ''; switch (x) { case 1: r += 1; case 2: r += 2; break; default: r += 'd'; case 3: r += 3; } return r; };
  say('흐름', [first, fs.map((f) => f()), t(1), t(2), t(3), out, [1, 2, 3, 4].map(sw)]);
  const o = { a: { b: null, f: (x) => x + 1 } };
  o.a.c ??= 5, o.a.c ||= 6, o.a.c &&= 7;
  say('있으면', [o.a?.b?.c === undefined, o.q?.f(1) === undefined, o.a.f?.(2), o.a.g?.(2) === undefined, o.a.c, o?.['a'].c]);
}
// JSON
say('글로', [JSON.stringify({ a: [1, { b: undefined, c: null }], d: 'x"\\\n\u0007가', e: () => 1, f: NaN }), JSON.stringify([undefined, () => 1]), JSON.stringify({ a: [1, 2], b: {} }, null, 2), JSON.parse('{"a":[1,2,{"b":"\\uac00\\n"}],"c":-1.5e3,"d":true}'), JSON.stringify('가')]);
// 자료 배열
{
  const f = new Float32Array([1.1, 2, 3]);
  const w = new Uint32Array([0x01020304, 7]);
  const b = new DataView(w.buffer);
  const u = new Uint8Array(w.buffer);
  const c = new Uint8ClampedArray([300, -5, 1.5, 2.5]);
  f.set([9, 8], 1);
  const d = new Float64Array(3);
  d[1] = 1 / 3, d[2] += d[1];
  say('자료', [[...f], [...u], [...c], [...u.subarray(1, 3)], f.length, b.getUint16(2, true), b.getUint32(0, true), [...u.slice(0, 2)], [...d], [...new Uint8Array(w.buffer, 4, 2)]]);
}
// 약속의 차례
const log = [];
const later = (v) => new Promise((r) => r(v));
const work = async (n) => {
  log.push(`시작${n}`);
  const v = await later(n * 2);
  log.push(`값${v}`);
  try {
    await Promise.reject(new Error(`탈${n}`));
  } catch (e) {
    log.push(e.message);
  }
  return v;
};
const all = Promise.all([work(1), work(2), 3]).then((r) => log.push(r));
later(0).then(() => log.push('곁1')).then(() => log.push('곁2')).finally(() => log.push('곁끝'));
Promise.race([later('빠름'), new Promise(() => {})]).then((v) => log.push(v));
all.then(async () => {
  for (const x of [1, 2]) log.push(await later(x));
  say('약속', log);
});
