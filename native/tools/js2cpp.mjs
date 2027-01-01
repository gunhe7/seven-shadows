// 게임 코드(src/*.js)를 C++ 로 옮긴다: node native/tools/js2cpp.mjs <나올 폴더> [처음 파일]
// 웹과 프로그램이 같은 원본을 쓰므로, 게임을 고치면 다시 빌드하기만 하면 된다.
// 받아들이는 문법은 이 게임이 쓰는 만큼이다: class, generator, this, var, getter 는 쓰지 않는다.
// 값은 native/src/js/js.hpp 의 V 하나로 다루고, 수와 참거짓인 것이 뻔한 지역 변수는 double 과 bool 로 둔다.
import fs from 'node:fs';
import path from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';

const HOME = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const require = createRequire(path.join(HOME, 'package.json'));
const { parseAst } = await import(new URL('file:///' + require.resolve('rollup/parseAst').replace(/\\/g, '/')));

const ENV = { DEV: false, PROD: true, NATIVE: true, BASE_URL: './', MODE: 'native' };
const MATH1 = { sin: 'std::sin', cos: 'std::cos', tan: 'std::tan', atan: 'std::atan', asin: 'std::asin', acos: 'std::acos', exp: 'std::exp', log: 'std::log', log2: 'std::log2', log10: 'std::log10', sqrt: 'std::sqrt', abs: 'std::fabs', floor: 'std::floor', ceil: 'std::ceil', trunc: 'std::trunc', tanh: 'std::tanh', cbrt: 'std::cbrt', round: 'jsRound', sign: 'jsSign' };
const MATHC = { PI: 'JS_PI', E: '2.718281828459045', SQRT2: '1.4142135623730951', LN2: '0.6931471805599453', SQRT1_2: '0.7071067811865476' };

const modules = new Map(); // 이름 -> 모듈
const atoms = new Map(); // 이름 -> C++ 이름
const globals = new Set();
const RESERVED = /^(length)$/;
function atom(name) {
  name = String(name);
  let a = atoms.get(name);
  if (!a) atoms.set(name, (a = /^[A-Za-z_$][\w$]*$/.test(name) ? 'A_' + name.replace(/\$/g, 'S_') : 'X_' + Buffer.from(name).toString('hex')));
  return a;
}
const cstr = (s) => {
  let o = '"';
  for (const ch of s) {
    const c = ch.codePointAt(0);
    o += ch === '"' || ch === '\\' ? '\\' + ch : ch === '\n' ? '\\n' : c < 32 || c === 127 ? '\\' + c.toString(8).padStart(3, '0') : ch === '?' ? '\\?' : ch;
  }
  return o + '"';
};
const isFn = (n) => n.type === 'ArrowFunctionExpression' || n.type === 'FunctionExpression' || n.type === 'FunctionDeclaration';

class Scope {
  constructor(parent, kind, node, fn) { this.parent = parent; this.kind = kind; this.node = node; this.fn = fn; this.vars = new Map(); }
  find(name) { for (let s = this; s; s = s.parent) { const v = s.vars.get(name); if (v) return v; } return null; }
}
let uid = 0;

class Module {
  constructor(name, file) {
    this.name = name.replace(/\W/g, '_'); this.file = file;
    this.code = fs.readFileSync(file, 'utf8');
    this.lines = [0];
    for (let i = 0; i < this.code.length; i++) if (this.code[i] === '\n') this.lines.push(i + 1);
    this.ast = parseAst(this.code);
    this.exports = new Map(); // 밖의 이름 -> { mod, var } | { mod, from, name }
    this.deps = [];
    this.strings = new Map();
    this.scope = new Scope(null, 'module', this.ast, null);
    this.scopes = new Map([[this.ast, this.scope]]);
    this.fns = []; // 모듈 바로 아래의 함수들
  }
  line(pos) { let a = 0, b = this.lines.length - 1; while (a < b) { const m = (a + b + 1) >> 1; if (this.lines[m] <= pos) a = m; else b = m - 1; } return a + 1; }
  fail(n, why) { throw new Error(`${this.name}.js:${this.line(n.start)} ${why}: ${this.code.slice(n.start, Math.min(n.end, n.start + 120))}`); }
  str(s) { let k = this.strings.get(s); if (!k) this.strings.set(s, (k = `s${this.strings.size}`)); return k; }

  // ---------------------------------------------------------------- 이름과 자리
  declare(scope, name, kind, node, ready) {
    if (scope.vars.has(name)) this.fail(node, `이름이 겹칩니다 (${name})`);
    const v = { name, kind, scope, mod: this, ready, assigns: 0, rhs: [], open: false, captured: false, box: false, type: 'v', cpp: 'v_' + name.replace(/\$/g, 'dollar_'), top: scope.kind === 'module' };
    scope.vars.set(name, v);
    return v;
  }
  /** 모양(pattern) 안의 이름들 */
  names(p, f, src = null) {
    if (!p) return;
    if (p.type === 'Identifier') f(p, src);
    else if (p.type === 'ObjectPattern') for (const q of p.properties) this.names(q.type === 'RestElement' ? q.argument : q.value, f);
    else if (p.type === 'ArrayPattern') for (const q of p.elements) this.names(q && q.type === 'RestElement' ? q.argument : q, f);
    else if (p.type === 'AssignmentPattern') this.names(p.left, f);
    else if (p.type === 'MemberExpression') return;
    else this.fail(p, '모르는 모양');
  }
  scan() {
    const hoist = (list, scope, at) => { // 블록에 적힌 것들을 먼저 올린다
      for (let n of list) {
        if (n.type === 'ExportNamedDeclaration' && n.declaration) n = n.declaration;
        if (n.type === 'FunctionDeclaration') this.declare(scope, n.id.name, 'fn', n, at - 0.5).fn = n;
        if (n.type === 'VariableDeclaration') {
          if (n.kind === 'var') this.fail(n, 'var');
          for (const d of n.declarations) this.names(d.id, (id, src) => { const v = this.declare(scope, id.name, n.kind, id, d.end); if (src !== undefined && d.id === id) v.rhs.push(d.init || 'undef'); else v.open = true; });
        }
      }
    };
    const visit = (n, scope) => {
      if (!n || typeof n !== 'object') return;
      if (Array.isArray(n)) return void n.forEach((q) => visit(q, scope));
      if (!n.type) return;
      switch (n.type) {
        case 'FunctionDeclaration': case 'FunctionExpression': case 'ArrowFunctionExpression': {
          const s = new Scope(scope, 'func', n, n);
          this.scopes.set(n, s);
          n.outer = scope;
          if (n.type === 'FunctionExpression' && n.id) this.fail(n, '이름 있는 함수 식');
          const at = n.body.start + 0.1;
          for (const p of n.params) this.names(p.type === 'RestElement' ? p.argument : p, (id) => (this.declare(s, id.name, 'param', id, n.start).open = true));
          for (const p of n.params) visit(p, s);
          if (n.body.type === 'BlockStatement') { hoist(n.body.body, s, at); visit(n.body.body, s); } else visit(n.body, s);
          return;
        }
        case 'BlockStatement': { const s = new Scope(scope, 'block', n, scope.fn); this.scopes.set(n, s); hoist(n.body, s, n.start + 0.1); visit(n.body, s); return; }
        case 'ForStatement': { const s = new Scope(scope, 'block', n, scope.fn); this.scopes.set(n, s); if (n.init?.type === 'VariableDeclaration') hoist([n.init], s, n.start); visit(n.init, s), visit(n.test, s), visit(n.update, s), visit(n.body, s); return; }
        case 'ForOfStatement': { const s = new Scope(scope, 'block', n, scope.fn); this.scopes.set(n, s); if (n.left.type === 'VariableDeclaration') this.names(n.left.declarations[0].id, (id) => (this.declare(s, id.name, n.left.kind, id, n.right.end).open = true)); else this.fail(n, '선언 없는 for of'); visit(n.right, scope), visit(n.left.declarations[0].id, s), visit(n.body, s); return; }
        case 'CatchClause': { const s = new Scope(scope, 'block', n, scope.fn); this.scopes.set(n, s); if (n.param) this.names(n.param, (id) => (this.declare(s, id.name, 'param', id, n.start).open = true)), visit(n.param, s); visit(n.body, s); return; }
        case 'SwitchStatement': {
          visit(n.discriminant, scope);
          for (const c of n.cases) { const s = new Scope(scope, 'block', c, scope.fn); this.scopes.set(c, s); visit(c.test, scope), hoist(c.consequent, s, c.start + 0.1), visit(c.consequent, s); }
          return;
        }
        case 'ClassDeclaration': case 'ClassExpression': case 'ForInStatement': case 'LabeledStatement': case 'TaggedTemplateExpression': case 'YieldExpression': case 'DoWhileStatement': return this.fail(n, '받아들이지 않는 문법');
        case 'ImportDeclaration': return;
      }
      n.scope = scope;
      for (const k in n) if (k !== 'type' && k !== 'scope' && n[k] && typeof n[k] === 'object') {
        if (k === 'property' && n.type === 'MemberExpression' && !n.computed) continue;
        if (k === 'key' && n.type === 'Property' && !n.computed) continue;
        visit(n[k], scope);
      }
    };
    for (const n of this.ast.body) if (n.type === 'ImportDeclaration') this.imports(n);
    hoist(this.ast.body, this.scope, 0);
    visit(this.ast.body, this.scope);
    for (const n of this.ast.body) if (n.type === 'ExportNamedDeclaration') {
      if (n.declaration) { const d = n.declaration; if (d.type === 'FunctionDeclaration') this.exports.set(d.id.name, this.scope.vars.get(d.id.name)); else for (const q of d.declarations) this.names(q.id, (id) => this.exports.set(id.name, this.scope.vars.get(id.name))); }
      else if (n.source) { const m = this.dep(n.source.value, n); for (const s of n.specifiers) this.exports.set(s.exported.name, { alias: m, name: s.local.name }); }
      else for (const s of n.specifiers) this.exports.set(s.exported.name, this.scope.vars.get(s.local.name) || this.fail(s, '없는 이름을 내보냄'));
    } else if (/^Export/.test(n.type)) this.fail(n, '받아들이지 않는 내보내기');
  }
  dep(src, n) {
    const name = path.basename(src, '.js');
    if (!src.startsWith('.') || !src.endsWith('.js')) this.fail(n, '모르는 모듈');
    if (!this.deps.includes(name)) this.deps.push(name);
    return load(path.resolve(path.dirname(this.file), src));
  }
  imports(n) {
    const src = n.source.value;
    if (src.endsWith('.css')) return;
    for (const s of n.specifiers) {
      const v = this.declare(this.scope, s.local.name, 'import', s, 0);
      if (src === 'peerjs') v.global = s.type === 'ImportDefaultSpecifier' ? 'Peer' : s.imported.name;
      else if (/\.js$/.test(src)) { v.from = this.dep(src, n); v.as = s.type === 'ImportNamespaceSpecifier' ? '*' : s.imported.name; }
      else v.text = src.replace(/^\.\//, '').replace(/\?url$/, ''); // 그림과 묶음 파일: 꾸러미 안의 이름
    }
    if (!n.specifiers.length && src.endsWith('.js')) this.dep(src, n);
  }
  /** 이름이 가리키는 진짜 것. 불러온 이름은 내보낸 모듈까지 따라간다 */
  real(v) {
    while (v && v.kind === 'import' && v.from && v.as !== '*') {
      let e = v.from.exports.get(v.as);
      while (e && e.alias) e = e.alias.exports.get(e.name);
      if (!e) throw new Error(`${this.name}.js: ${v.from.name}.js 에 ${v.as} 가 없습니다`);
      v = e;
    }
    return v;
  }
  /** 쓰인 곳을 모두 찾아, 안쪽 함수가 붙잡는 것과 바뀌는 것을 가려낸다 */
  resolve() {
    const use = (id, scope, write) => {
      const v = scope.find(id.name);
      if (!v) { if (id.name !== 'undefined' && !(id.name in { NaN: 1, Infinity: 1 })) globals.add(id.name); return; }
      if (write) v.assigns++, write !== true ? v.rhs.push(write) : (v.open = true);
      if (v.top || v.kind === 'import') return;
      if (scope.fn !== v.scope.fn) {
        v.captured = true;
        let f = scope.fn; // 이름의 주인 바로 안쪽에 있는 함수
        while (f.outer.fn !== v.scope.fn) f = f.outer.fn;
        const made = f.type === 'FunctionDeclaration' ? f.at : f.start;
        if (v.kind === 'param' ? false : made < v.ready) v.early = true;
      }
    };
    const fnAt = (list, at) => { for (const n of list) { const d = n.type === 'ExportNamedDeclaration' && n.declaration ? n.declaration : n; if (d.type === 'FunctionDeclaration') d.at = at - 0.6; } };
    const walk = (n, scope) => {
      if (!n || typeof n !== 'object') return;
      if (Array.isArray(n)) return void n.forEach((q) => walk(q, scope));
      if (!n.type || n.type === 'ImportDeclaration') return;
      const s = this.scopes.get(n) || scope;
      if (isFn(n)) { if (n.body.type === 'BlockStatement') fnAt(n.body.body, n.body.start + 0.1); }
      else if (n.type === 'BlockStatement') fnAt(n.body, n.start + 0.1);
      else if (n.type === 'SwitchCase') fnAt(n.consequent, n.start + 0.1);
      switch (n.type) {
        case 'Identifier': return use(n, s, false);
        case 'MemberExpression': walk(n.object, s); if (n.computed) walk(n.property, s); return;
        case 'Property': if (n.computed) walk(n.key, s); walk(n.value, s); return;
        case 'ForOfStatement': walk(n.right, scope); walk(n.left.declarations[0].id, s); walk(n.body, s); return;
        case 'AssignmentExpression':
          if (n.left.type === 'Identifier') use(n.left, s, n.operator === '=' ? n.right : n);
          else if (/Pattern$/.test(n.left.type)) this.names(n.left, (id) => use(id, s, true)), walk(n.left, s);
          else walk(n.left, s);
          return walk(n.right, s);
        case 'UpdateExpression': if (n.argument.type === 'Identifier') return use(n.argument, s, n); return walk(n.argument, s);
        case 'ExportNamedDeclaration': return walk(n.declaration, s);
        case 'MetaProperty': return;
      }
      for (const k in n) if (k !== 'type' && k !== 'scope' && k !== 'outer' && n[k] && typeof n[k] === 'object') walk(n[k], s);
    };
    walk(this.ast.body, this.scope);
    for (const [, s] of this.scopes) for (const [, v] of s.vars) if (!v.top && v.kind !== 'import') v.box = v.captured && (v.early || v.assigns > 0);
  }

  // ---------------------------------------------------------------- 갈래 (n 수, b 참거짓, s 글, v 아무 값)
  typeOf(n) {
    if (n === 'undef') return 'v';
    switch (n.type) {
      case 'Literal': return typeof n.value === 'number' ? 'n' : typeof n.value === 'boolean' ? 'b' : typeof n.value === 'string' ? 's' : 'v';
      case 'TemplateLiteral': return 's';
      case 'Identifier': {
        if (n.name === 'NaN' || n.name === 'Infinity') return 'n';
        const v = this.real(this.look(n));
        return v ? (v.text ? 's' : v.type) : 'v';
      }
      case 'UnaryExpression': return n.operator === '!' || n.operator === 'delete' ? 'b' : n.operator === 'typeof' ? 's' : n.operator === 'void' ? 'v' : 'n';
      case 'UpdateExpression': return 'n';
      case 'BinaryExpression': {
        if (/^([=!]==?|[<>]=?|in|instanceof)$/.test(n.operator)) return 'b';
        if (n.operator !== '+') return 'n';
        const a = this.typeOf(n.left), b = this.typeOf(n.right);
        if (a === 's' || b === 's') return 's';
        return a === 't' || b === 't' ? 't' : a !== 'v' && b !== 'v' ? 'n' : 'v';
      }
      case 'AssignmentExpression': {
        if (n.operator === '=') return this.typeOf(n.right);
        if (n.operator === '+=') return this.typeOf({ type: 'BinaryExpression', operator: '+', left: n.left, right: n.right });
        if (/^(\|\||&&|\?\?)=$/.test(n.operator)) return this.join(this.typeOf(n.left), this.typeOf(n.right));
        return 'n';
      }
      case 'ConditionalExpression': return this.join(this.typeOf(n.consequent), this.typeOf(n.alternate));
      case 'LogicalExpression': return this.join(this.typeOf(n.left), this.typeOf(n.right));
      case 'SequenceExpression': return this.typeOf(n.expressions.at(-1));
      case 'MemberExpression':
        if (!n.optional && !n.computed && n.property.name === 'length') return 'n';
        if (this.isMath(n)) return 'n';
        if (this.meta(n) !== undefined) { const m = this.meta(n); return typeof m === 'boolean' ? 'b' : typeof m === 'string' ? 's' : 'v'; }
        return 'v';
      case 'CallExpression':
        if (this.isMath(n.callee) && !n.optional) return 'n';
        if (n.callee.type === 'Identifier' && !this.look(n.callee)) { const g = n.callee.name; if (g === 'Number' || g === 'parseFloat' || g === 'parseInt') return 'n'; if (g === 'String') return 's'; if (g === 'Boolean') return 'b'; }
        return 'v';
    }
    return 'v';
  }
  join(a, b) { return a === 't' ? b : b === 't' ? a : a === b ? a : 'v'; }
  look(id) { return (id.scope || this.scope).find(id.name); }
  isMath(n) { return n.type === 'MemberExpression' && !n.computed && n.object.type === 'Identifier' && n.object.name === 'Math' && !this.look(n.object); }
  meta(n) { // import.meta.env.X
    if (n.type === 'ChainExpression') return this.meta(n.expression);
    if (n.type !== 'MemberExpression' || n.computed) return undefined;
    const o = n.object;
    if (o.type === 'MemberExpression' && o.object.type === 'MetaProperty' && o.property.name === 'env') return n.property.name in ENV ? ENV[n.property.name] : null;
    return undefined;
  }
  settleTypes() { // 처음에는 모두 모르는 것(t)으로 두고, 어긋나는 것을 내려가며 정한다
    const list = [];
    for (const [, s] of this.scopes) for (const [, v] of s.vars) if (!v.box && !v.open && v.kind !== 'import' && v.kind !== 'fn' && v.kind !== 'param' && v.rhs.length && (!v.top || (v.kind === 'const' && !v.assigns))) v.type = 't', list.push(v);
    return list;
  }

  // ---------------------------------------------------------------- 식
  tmp() { return `t${++uid}`; }
  ref(v) { // 이름을 C++ 로
    if (v.top) return v.mod === this ? v.cpp : `m_${v.mod.name}::${v.cpp}`;
    return v.box ? `(*${v.cpp})` : v.cpp;
  }
  /** { c: C++ 식, t: 갈래 } */
  gen(n) {
    const T = (c, t = 'v') => ({ c, t });
    switch (n.type) {
      case 'Literal': {
        if (n.regex) return T(`regex(${cstr(n.regex.pattern)}, ${cstr(n.regex.flags)})`);
        if (n.value === null) return T('V(nullptr)');
        if (typeof n.value === 'number') return T(this.number(n.value), 'n');
        if (typeof n.value === 'boolean') return T(String(n.value), 'b');
        return T(this.str(n.value), 's');
      }
      case 'TemplateLiteral': {
        const parts = [];
        n.quasis.forEach((q, i) => { if (q.value.cooked) parts.push(this.str(q.value.cooked)); if (n.expressions[i]) parts.push(this.val(n.expressions[i])); });
        if (!parts.length) return T(this.str(''), 's');
        return T(`cat({${parts.join(', ')}})`, 's');
      }
      case 'Identifier': {
        if (n.name === 'undefined') return T('V()');
        if (n.name === 'NaN') return T('JS_NAN', 'n');
        if (n.name === 'Infinity') return T('JS_INF', 'n');
        let v = this.look(n);
        if (!v) return globals.add(n.name), T(`g_${n.name}`);
        if (v.global) return globals.add(v.global), T(`g_${v.global}`);
        if (v.text) return T(this.str(v.text), 's');
        if (v.as === '*') this.fail(n, '모듈 전체를 값으로 씀');
        v = this.real(v);
        return T(this.ref(v), v.type);
      }
      case 'UnaryExpression': {
        const a = n.argument;
        switch (n.operator) {
          case '!': return T(`!${this.cond(a)}`, 'b');
          case '-': if (a.type === 'Literal') return T(`(-${this.num(a)})`, 'n'); return T(`(-${this.num(a)})`, 'n');
          case '+': return T(this.num(a), 'n');
          case '~': return T(`double(~toInt(${this.num(a)}))`, 'n');
          case 'void': return T(`(void(${this.gen(a).c}), V())`);
          case 'typeof': if (a.type === 'Identifier' && !this.look(a)) return globals.add(a.name), T(`typeOf(g_${a.name})`, 's'); return T(`typeOf(${this.val(a)})`, 's');
          case 'delete': { const o = this.val(a.object); return T(a.computed ? `del(${o}, atomOf(${this.val(a.property)}))` : `del(${o}, ${atom(a.property.name)})`, 'b'); }
        }
        break;
      }
      case 'BinaryExpression': return this.binary(n);
      case 'LogicalExpression': {
        const a = this.gen(n.left), b = this.gen(n.right);
        if (n.operator !== '??' && a.t === 'b' && b.t === 'b') return T(`(${a.c} ${n.operator} ${b.c})`, 'b');
        const t = this.tmp(), ty = a.t === b.t && a.t !== 's' ? a.t : 'v';
        const test = n.operator === '??' ? (a.t === 'n' || a.t === 'b' ? 'false' : `nullish(${t})`) : this.truth(t, a.t);
        const keep = n.operator === '&&' ? `!(${test})` : n.operator === '||' ? test : `!(${test})`;
        return T(`({ ${this.ctype(a.t)} ${t} = ${a.c}; ${keep} ? ${ty === 'v' ? `V(${t})` : t} : ${ty === 'v' ? `V(${b.c})` : b.c}; })`, ty === 'v' && a.t === 's' && b.t === 's' ? 's' : ty);
      }
      case 'ConditionalExpression': {
        const m = this.fold(n.test);
        if (m !== undefined) return this.gen(m ? n.consequent : n.alternate);
        const a = this.gen(n.consequent), b = this.gen(n.alternate), c = this.cond(n.test);
        if (a.t === b.t) return T(`(${c} ? ${a.t === 's' || a.t === 'v' ? `V(${a.c})` : a.c} : ${b.t === 's' || b.t === 'v' ? `V(${b.c})` : b.c})`, a.t);
        return T(`(${c} ? V(${a.c}) : V(${b.c}))`);
      }
      case 'SequenceExpression': { const xs = n.expressions.map((e) => this.gen(e)); return T(`(${xs.map((x, i) => (i < xs.length - 1 ? `void(${x.c})` : x.c)).join(', ')})`, xs.at(-1).t); }
      case 'AssignmentExpression': return this.assign(n);
      case 'UpdateExpression': return this.update(n);
      case 'ArrayExpression': {
        if (!n.elements.length) return T('arr()');
        return T(n.elements.some((e) => e?.type === 'SpreadElement') ? this.spread(n.elements, 'arrOf') : `arr({${n.elements.map((e) => (e ? this.val(e) : 'V()')).join(', ')}})`);
      }
      case 'ObjectExpression': return T(this.object(n));
      case 'ArrowFunctionExpression': case 'FunctionExpression': return T(this.closure(n));
      case 'AwaitExpression': return T(`await_(${this.val(n.argument)})`);
      case 'NewExpression': return T(`make(${this.val(n.callee)}, ${this.args(n.arguments)})`);
      case 'ChainExpression': { const m = this.meta(n); if (m !== undefined) return this.constant(m); return T(this.chain(n.expression, (o) => o)); }
      case 'MemberExpression': {
        const m = this.meta(n);
        if (m !== undefined) return this.constant(m);
        if (this.isMath(n)) return MATHC[n.property.name] ? T(MATHC[n.property.name], 'n') : (globals.add('Math'), T(`get(g_Math, ${atom(n.property.name)})`));
        const ns = this.space(n);
        if (ns) return T(this.ref(ns), ns.type);
        if (!n.computed && n.property.name === 'length') return T(`len(${this.val(n.object)})`, 'n');
        return T(this.take(this.val(n.object), n));
      }
      case 'CallExpression': return this.call(n);
      case 'ThisExpression': this.fail(n, 'this');
      // eslint-disable-next-line no-fallthrough
      case 'ParenthesizedExpression': return this.gen(n.expression);
    }
    return this.fail(n, '모르는 식 ' + n.type);
  }
  constant(m) { return m === null ? { c: 'V()', t: 'v' } : typeof m === 'boolean' ? { c: String(m), t: 'b' } : { c: this.str(m), t: 's' }; }
  /** 모듈을 통째로 불러온 이름의 속 (Rank.card) */
  space(n) {
    if (n.type !== 'MemberExpression' || n.object.type !== 'Identifier') return null;
    const v = this.look(n.object);
    if (!v || v.as !== '*') return null;
    if (n.computed) this.fail(n, '모듈 이름을 셈해서 씀');
    return this.real({ kind: 'import', from: v.from, as: n.property.name });
  }
  number(x) { if (Object.is(x, -0)) return '(-0.)'; const s = String(x); return /[.e]/.test(s) ? s : s + '.'; }
  ctype(t) { return t === 'n' ? 'double' : t === 'b' ? 'bool' : 'V'; }
  val(n) { const g = this.gen(n); return g.t === 'n' || g.t === 'b' ? `V(${g.c})` : g.c; }
  num(n) { const g = this.gen(n); return g.t === 'n' ? g.c : g.t === 'b' ? `double(${g.c})` : `num(${g.c})`; }
  truth(c, t) { return t === 'b' ? c : t === 'n' ? `yes(${c})` : `truthy(${c})`; }
  fold(n) { // 미리 아는 참거짓 (import.meta.env.DEV)
    const m = this.meta(n);
    if (m !== undefined) return !!m;
    if (n.type === 'UnaryExpression' && n.operator === '!') { const a = this.fold(n.argument); return a === undefined ? undefined : !a; }
    if (n.type === 'LogicalExpression' && n.operator !== '??') { const a = this.fold(n.left); if (a === undefined) return undefined; if (n.operator === '&&') return a ? this.fold(n.right) : false; return a ? true : this.fold(n.right); }
    return undefined;
  }
  cond(n) {
    const f = this.fold(n);
    if (f !== undefined) return String(f);
    if (n.type === 'LogicalExpression' && n.operator !== '??') return `(${this.cond(n.left)} ${n.operator} ${this.cond(n.right)})`;
    const g = this.gen(n);
    return this.truth(g.c, g.t);
  }
  binary(n) {
    const op = n.operator, L = n.left, R = n.right;
    if (op === '===' || op === '!==') {
      const no = op === '!==' ? '!' : '', lit = (q) => (q.type === 'Literal' && q.value === null && !q.regex ? 'null' : q.type === 'Identifier' && q.name === 'undefined' ? 'undef' : null);
      if (lit(R) || lit(L)) { const o = lit(R) ? L : R; return { c: `${no}${lit(R) || lit(L) ? ((lit(R) || lit(L)) === 'null' ? 'isNull' : 'isUndef') : ''}(${this.val(o)})`, t: 'b' }; }
      const a = this.gen(L), b = this.gen(R);
      if ((a.t === 'n' && b.t === 'n') || (a.t === 'b' && b.t === 'b')) return { c: `(${a.c} ${no ? '!=' : '=='} ${b.c})`, t: 'b' };
      return { c: `${no}same(${a.t === 'n' || a.t === 'b' ? `V(${a.c})` : a.c}, ${b.t === 'n' || b.t === 'b' ? `V(${b.c})` : b.c})`, t: 'b' };
    }
    if (op === '==' || op === '!=') this.fail(n, '느슨한 견주기');
    if (op === 'in') return { c: `hasKey(${this.val(R)}, atomOf(${this.val(L)}))`, t: 'b' };
    if (op === 'instanceof') return { c: `instanceOf(${this.val(L)}, ${this.val(R)})`, t: 'b' };
    if (/^[<>]=?$/.test(op)) {
      const a = this.gen(L), b = this.gen(R);
      if (a.t === 'n' || b.t === 'n' || a.t === 'b' || b.t === 'b') return { c: `(${this.num(L)} ${op} ${this.num(R)})`, t: 'b' };
      return { c: `${{ '<': 'lt', '>': 'gt', '<=': 'le', '>=': 'ge' }[op]}(${a.c}, ${b.c})`, t: 'b' };
    }
    if (op === '+') {
      const a = this.gen(L), b = this.gen(R);
      if (a.t === 's' || b.t === 's') { const flat = (q) => (q.type === 'BinaryExpression' && q.operator === '+' && this.typeOf(q) === 's' && (this.typeOf(q.left) === 's' || this.typeOf(q.right) === 's') ? [...flat(q.left), this.val(q.right)] : [this.val(q)]); return { c: `cat({${flat(n).join(', ')}})`, t: 's' }; }
      if (a.t !== 'v' && b.t !== 'v') return { c: `(${this.num(L)} + ${this.num(R)})`, t: 'n' };
      return { c: `add(${a.c}, ${b.c})`, t: 'v' };
    }
    const a = this.num(L), b = this.num(R);
    return { c: this.arith(op, a, b), t: 'n' };
  }
  arith(op, a, b) {
    switch (op) {
      case '+': return `(${a} + ${b})`;
      case '-': case '*': case '/': return `(${a} ${op} ${b})`;
      case '%': return `jsMod(${a}, ${b})`;
      case '**': return `jsPow(${a}, ${b})`;
      case '&': case '|': case '^': return `double(toInt(${a}) ${op} toInt(${b}))`;
      case '<<': return `double((int)((unsigned)toInt(${a}) << (toInt(${b}) & 31)))`;
      case '>>': return `double(toInt(${a}) >> (toInt(${b}) & 31))`;
      case '>>>': return `double((unsigned)toInt(${a}) >> (toInt(${b}) & 31))`;
    }
    throw new Error('연산 ' + op);
  }
  take(o, n) { // 속을 읽는다
    if (!n.computed) return `get(${o}, ${atom(n.property.name)})`;
    return this.index(o, n.property);
  }
  index(o, p) {
    if (p.type === 'Literal' && typeof p.value === 'string') return `get(${o}, ${atom(p.value)})`;
    const g = this.gen(p);
    return g.t === 'n' ? `idx(${o}, ${g.c})` : `at(${o}, ${g.t === 'b' ? `V(${g.c})` : g.c})`;
  }
  put(o, n, v) { // 속에 적는다
    if (!n.computed) return `set(${o}, ${atom(n.property.name)}, ${v})`;
    const p = n.property;
    if (p.type === 'Literal' && typeof p.value === 'string') return `set(${o}, ${atom(p.value)}, ${v})`;
    const g = this.gen(p);
    return g.t === 'n' ? `setIdx(${o}, ${g.c}, ${v})` : `setAt(${o}, ${g.t === 'b' ? `V(${g.c})` : g.c}, ${v})`;
  }
  /** 대상의 물건과 이름표를 한 번만 셈하도록 잡아 둔다 */
  hold(n) {
    const o = this.tmp(), pre = [`V ${o} = ${this.val(n.object)};`];
    let m = n;
    if (n.computed && !(n.property.type === 'Literal')) { const k = this.tmp(), g = this.gen(n.property); pre.push(`${this.ctype(g.t)} ${k} = ${g.c};`); m = { type: 'MemberExpression', computed: true, property: { type: 'Held', c: k, t: g.t } }; }
    const key = (f) => { if (m.property.type !== 'Held') return f(m); const { c, t } = m.property; return t; };
    const read = m.property.type === 'Held' ? (m.property.t === 'n' ? `idx(${o}, ${m.property.c})` : `at(${o}, ${m.property.c})`) : this.take(o, m);
    const write = (v) => (m.property.type === 'Held' ? (m.property.t === 'n' ? `setIdx(${o}, ${m.property.c}, ${v})` : `setAt(${o}, ${m.property.c}, ${v})`) : this.put(o, m, v));
    void key;
    return { pre: pre.join(' '), read, write };
  }
  assign(n) {
    const op = n.operator, L = n.left;
    if (op === '=') {
      if (L.type === 'Identifier') { const v = this.local(L), g = this.gen(n.right); return { c: `(${this.ref(v)} = ${this.as(g, v.type)})`, t: v.type }; }
      if (L.type === 'MemberExpression') { const g = this.gen(n.right); return { c: this.put(this.val(L.object), L, g.t === 'n' || g.t === 'b' ? `V(${g.c})` : g.c), t: 'v' }; }
      const t = this.tmp();
      return { c: `({ V ${t} = ${this.val(n.right)}; ${this.bind(L, t, 'assign').join(' ')} ${t}; })`, t: 'v' };
    }
    const logic = /^(\|\||&&|\?\?)=$/.test(op) ? op.slice(0, -1) : null;
    const test = (c, t) => (logic === '??' ? (t === 'n' || t === 'b' ? 'false' : `nullish(${c})`) : logic === '||' ? `!${this.truth(c, t)}` : this.truth(c, t));
    if (L.type === 'Identifier') {
      const v = this.local(L), r = this.ref(v);
      if (logic) return { c: `({ if (${test(r, v.type)}) ${r} = ${this.as(this.gen(n.right), v.type)}; ${v.type === 'v' ? `V{${r}}` : r}; })`, t: v.type };
      const b = this.op(op.slice(0, -1), { c: r, t: v.type }, n.right);
      return { c: `(${r} = ${this.as(b, v.type)})`, t: v.type };
    }
    const h = this.hold(L), t = this.tmp();
    if (logic) return { c: `({ ${h.pre} V ${t} = ${h.read}; if (${test(t, 'v')}) ${t} = ${h.write(this.val(n.right))}; ${t}; })`, t: 'v' };
    return { c: `({ ${h.pre} ${h.write(this.asV(this.op(op.slice(0, -1), { c: h.read, t: 'v' }, n.right)))}; })`, t: 'v' };
  }
  asV(g) { return g.t === 'n' || g.t === 'b' ? `V(${g.c})` : g.c; }
  as(g, t) { if (t === 'n') return g.t === 'n' ? g.c : `num(${g.c})`; if (t === 'b') return g.t === 'b' ? g.c : `truthy(${g.c})`; return this.asV(g); }
  op(op, a, R) {
    const b = this.gen(R), N = (q) => (q.t === 'n' ? q.c : q.t === 'b' ? `double(${q.c})` : `num(${q.c})`);
    if (op === '+') {
      if (a.t === 's' || b.t === 's') return { c: `cat({${this.asV(a)}, ${this.asV(b)}})`, t: 's' };
      if (a.t === 'n' && b.t !== 'v') return { c: `(${a.c} + ${N(b)})`, t: 'n' };
      return { c: `add(${this.asV(a)}, ${this.asV(b)})`, t: 'v' };
    }
    return { c: this.arith(op, N(a), N(b)), t: 'n' };
  }
  local(id) { const v = this.look(id); if (!v) this.fail(id, '모르는 이름에 적음'); if (v.kind === 'import' || v.kind === 'const') this.fail(id, '바꿀 수 없는 이름'); return v; }
  update(n) {
    const d = n.operator === '++' ? '+ 1.' : '- 1.', A = n.argument;
    if (A.type === 'Identifier') {
      const v = this.local(A), r = this.ref(v);
      if (v.type === 'n') return { c: n.prefix ? `(${r} = ${r} ${d})` : `({ double ${'q_'} = ${r}; ${r} = q_ ${d}; q_; })`, t: 'n', s: `${r} = ${r} ${d}` };
      const t = this.tmp();
      return { c: `({ double ${t} = num(${r}); ${r} = V(${t} ${d}); ${n.prefix ? `${t} ${d}` : t}; })`, t: 'n' };
    }
    const h = this.hold(A), t = this.tmp();
    return { c: `({ ${h.pre} double ${t} = num(${h.read}); ${h.write(`V(${t} ${d})`)}; ${n.prefix ? `${t} ${d}` : t}; })`, t: 'n' };
  }
  object(n) {
    if (!n.properties.length) return 'obj()';
    const simple = n.properties.every((p) => p.type === 'Property' && !p.computed);
    const key = (p) => atom(p.key.type === 'Identifier' ? p.key.name : p.key.value);
    for (const p of n.properties) if (p.type === 'Property' && p.kind !== 'init') this.fail(p, 'getter');
    if (simple) return `obj({${n.properties.map((p) => `{${key(p)}, ${this.val(p.value)}}`).join(', ')}})`;
    const o = this.tmp();
    return `({ V ${o} = obj(); ${n.properties.map((p) => (p.type === 'SpreadElement' ? `spreadInto(${o}, ${this.val(p.argument)});` : p.computed ? `setAt(${o}, ${this.val(p.key)}, ${this.val(p.value)});` : `set(${o}, ${key(p)}, ${this.val(p.value)});`)).join(' ')} ${o}; })`;
  }
  spread(list, make) { // 펼친 것이 든 목록
    const t = this.tmp();
    return `({ List ${t}; ${list.map((e) => (e.type === 'SpreadElement' ? `${t}.all(${this.val(e.argument)});` : `${t}.one(${this.val(e)});`)).join(' ')} ${make === 'List' ? t : `${make}(${t})`}; })`;
  }
  args(list) { return list.some((a) => a.type === 'SpreadElement') ? this.spread(list, 'List') : `{${list.map((a) => this.val(a)).join(', ')}}`; }
  call(n) {
    const T = (c, t = 'v') => ({ c, t }), f = n.callee, spread = n.arguments.some((a) => a.type === 'SpreadElement');
    if (n.optional) this.fail(n, '사슬 밖의 ?.');
    if (f.type === 'Identifier') {
      const v = this.look(f);
      if (!v) {
        const A = n.arguments;
        if (A.length === 1 && !spread) {
          if (f.name === 'Number') return T(this.num(A[0]), 'n');
          if (f.name === 'String') { const g = this.gen(A[0]); return g.t === 's' ? g : T(`cat({${this.asV(g)}})`, 's'); }
          if (f.name === 'Boolean') return T(this.cond(A[0]), 'b');
        }
        if (f.name === 'parseInt' || f.name === 'parseFloat') return T(`js_${f.name}(${A.map((a) => this.val(a)).join(', ')})`, 'n');
        globals.add(f.name);
        return T(`call(g_${f.name}, ${this.args(A)})`);
      }
      const r = this.real(v);
      if (r.fn && r.top && !r.assigns) return T(`${r.mod === this ? '' : `m_${r.mod.name}::`}f_${r.cpp.slice(2)}(${this.args(n.arguments)})`);
      return T(`call(${this.gen(f).c}, ${this.args(n.arguments)})`);
    }
    if (f.type === 'MemberExpression') {
      if (this.isMath(f) && !spread) {
        const m = f.property.name, A = n.arguments;
        if (MATH1[m]) return T(`${MATH1[m]}(${A.length ? this.num(A[0]) : 'JS_NAN'})`, 'n');
        if (m === 'max' || m === 'min') { if (!A.length) return T(m === 'max' ? '(-JS_INF)' : 'JS_INF', 'n'); return T(A.map((a) => this.num(a)).reduce((a, b) => `js${m === 'max' ? 'Max' : 'Min'}(${a}, ${b})`), 'n'); }
        if (m === 'random') return T('jsRandom()', 'n');
        if (m === 'pow') return T(`jsPow(${this.num(A[0])}, ${this.num(A[1])})`, 'n');
        if (m === 'atan2') return T(`std::atan2(${this.num(A[0])}, ${this.num(A[1])})`, 'n');
        if (m === 'hypot') return T(`jsHypot({${A.map((a) => this.num(a)).join(', ')}})`, 'n');
        this.fail(n, '모르는 Math');
      }
      if (this.isMath(f)) { const m = f.property.name; if (m !== 'max' && m !== 'min' && m !== 'hypot') this.fail(n, '펼친 Math'); return T(`js${m[0].toUpperCase() + m.slice(1)}Of(${this.args(n.arguments)})`, 'n'); }
      const ns = this.space(f);
      if (ns) { if (ns.fn && ns.top && !ns.assigns) return T(`m_${ns.mod.name}::f_${ns.cpp.slice(2)}(${this.args(n.arguments)})`); return T(`call(${this.ref(ns)}, ${this.args(n.arguments)})`); }
      return T(this.invoke(this.val(f.object), f, n.arguments));
    }
    return T(`call(${this.val(f)}, ${this.args(n.arguments)})`);
  }
  invoke(o, f, args) {
    if (!f.computed || (f.property.type === 'Literal' && typeof f.property.value === 'string')) return `inv(${o}, ${atom(f.computed ? f.property.value : f.property.name)}, ${this.args(args)})`;
    return `invAt(${o}, ${this.val(f.property)}, ${this.args(args)})`;
  }
  /** ?. 이 든 사슬. 앞의 것이 없으면 사슬 전체가 undefined 다 */
  chain(n, then) {
    const guard = (o, rest) => { const t = this.tmp(); return `({ V ${t} = ${o}; nullish(${t}) ? V() : V(${rest(t)}); })`; };
    if (n.type === 'MemberExpression') {
      if (this.meta(n) !== undefined) return then(this.asV(this.constant(this.meta(n))));
      const ns = !n.optional && this.space(n);
      if (ns) return then(this.asV({ c: this.ref(ns), t: ns.type }));
      return this.chain(n.object, (o) => (n.optional ? guard(o, (t) => then(this.take(t, n))) : then(this.take(o, n))));
    }
    if (n.type === 'CallExpression') {
      const f = n.callee;
      if (f.type === 'MemberExpression' && !this.isMath(f) && !this.space(f)) {
        return this.chain(f.object, (o) => {
          const run = (b) => {
            if (!n.optional) return then(this.invoke(b, f, n.arguments));
            const t = this.tmp(), k = f.computed ? `atomOf(${this.val(f.property)})` : atom(f.property.name);
            return `({ V ${t} = ${b}; !able(${t}, ${k}) ? V() : V(${then(this.invoke(t, f, n.arguments))}); })`;
          };
          return f.optional ? guard(o, run) : run(o);
        });
      }
      if (n.optional) return this.chain(f, (o) => guard(o, (t) => then(`call(${t}, ${this.args(n.arguments)})`)));
      if (f.type === 'CallExpression') return this.chain(f, (o) => then(`call(${o}, ${this.args(n.arguments)})`));
      return then(this.asV(this.call(n)));
    }
    if (n.type === 'ChainExpression') return then(this.chain(n.expression, (o) => o));
    return then(this.val(n));
  }

  // ---------------------------------------------------------------- 함수
  /** 함수 하나의 몸: (const A &a) -> V { ... } 의 중괄호 안 */
  body(n) {
    const s = this.scopes.get(n), out = [], was = this.done;
    this.done = false;
    n.params.forEach((p, i) => {
      if (p.type === 'RestElement') return void out.push(...this.bind(p.argument, `rest(a, ${i})`, 'decl'));
      if (p.type === 'AssignmentPattern') {
        const t = this.tmp();
        out.push(`V ${t} = a[${i}]; if (isUndef(${t})) ${t} = ${this.val(p.right)};`);
        return void out.push(...this.bind(p.left, t, 'decl'));
      }
      out.push(...this.bind(p, `a[${i}]`, 'decl'));
    });
    if (n.body.type === 'BlockStatement') { out.push(...this.opening(s, n.body.body)); for (const q of n.body.body) out.push(this.stmt(q)); if (n.body.body.at(-1)?.type !== 'ReturnStatement') out.push('return V();'); }
    else out.push(`return ${this.val(n.body)};`);
    this.done = was;
    return out.join('\n');
  }
  lambda(n) {
    const b = this.body(n), at = `/*${this.name}:${this.line(n.start)}*/`;
    if (!n.async) return `[=](const A &a) -> V {${at}\n${b}\n}`;
    return `[=](const A &a_) -> V {${at} return async_(a_, [=](const A &a) -> V {\n${b}\n}); }`;
  }
  closure(n) { return `fn(${this.lambda(n)})`; }
  /** 블록의 첫머리: 먼저 있어야 하는 상자와 함수들 */
  opening(s, list) {
    const out = [];
    for (const [, v] of s.vars) if (v.box && v.kind !== 'param') out.push(`Box ${v.cpp} = box();`);
    for (const n of list) if (n.type === 'FunctionDeclaration') { const v = s.vars.get(n.id.name); out.push(v.box ? `*${v.cpp} = ${this.closure(n)};` : `V ${v.cpp} = ${this.closure(n)};`); }
    return out;
  }
  // ---------------------------------------------------------------- 모양 풀기
  /** [a, b] = [x, y]: 목록을 만들지 않고 하나씩 옮긴다 */
  swap(p, r, how) {
    if (p.type !== 'ArrayPattern' || r.type !== 'ArrayExpression' || p.elements.length > r.elements.length || r.elements.some((q) => !q || q.type === 'SpreadElement') || p.elements.some((q) => q?.type === 'RestElement')) return null;
    const out = [], t = r.elements.map((q) => { const k = this.tmp(); out.push(`V ${k} = ${this.val(q)};`); return k; });
    p.elements.forEach((q, i) => out.push(...(q ? this.bind(q, t[i], how) : [`(void)${t[i]};`])));
    return out;
  }
  bind(p, c, how, t = 'v') {
    if (p.type === 'Identifier') {
      if (how === 'assign') { const v = this.local(p); return [`${this.ref(v)} = ${this.as({ c, t }, v.type)};`]; }
      const v = this.look(p) || this.fail(p, '잃어버린 이름');
      const x = this.as({ c, t }, v.type);
      if (v.top || (v.box && v.kind !== 'param')) return [`${this.ref(v)} = ${x};`];
      if (v.box) return [`Box ${v.cpp} = box(${x});`];
      return [`${this.ctype(v.type)} ${v.cpp} = ${x};`];
    }
    if (p.type === 'MemberExpression') return [`${this.put(this.val(p.object), p, c)};`];
    if (p.type === 'AssignmentPattern') { const t = this.tmp(); return [`V ${t} = ${c}; if (isUndef(${t})) ${t} = ${this.val(p.right)};`, ...this.bind(p.left, t, how)]; }
    const t2 = this.tmp(), out = [`V ${t2} = ${c};`];
    if (p.type === 'ObjectPattern') {
      const taken = [];
      out.push(`need(${t2});`);
      for (const q of p.properties) {
        if (q.type === 'RestElement') { out.push(...this.bind(q.argument, `without(${t2}, {${taken.join(', ')}})`, how)); continue; }
        if (q.computed) { out.push(...this.bind(q.value, `at(${t2}, ${this.val(q.key)})`, how)); continue; }
        const k = atom(q.key.type === 'Identifier' ? q.key.name : q.key.value);
        taken.push(k);
        out.push(...this.bind(q.value, `get(${t2}, ${k})`, how));
      }
      return out;
    }
    if (p.type === 'ArrayPattern') {
      const t3 = this.tmp();
      out.push(`V ${t3} = listOf(${t2});`);
      p.elements.forEach((q, i) => { if (q) out.push(...(q.type === 'RestElement' ? this.bind(q.argument, `tail(${t3}, ${i})`, how) : this.bind(q, `idx(${t3}, ${i}.)`, how))); });
      return out;
    }
    return this.fail(p, '모르는 모양');
  }
  // ---------------------------------------------------------------- 문장
  block(n) { // 중괄호 없이 한 문장만 있어도 묶는다
    if (n.type !== 'BlockStatement') return `{ ${this.stmt(n)} }`;
    const s = this.scopes.get(n);
    return `{\n${[...this.opening(s, n.body), ...n.body.map((q) => this.stmt(q))].join('\n')}\n}`;
  }
  ret(c) { return this.done ? `return Done(${c});` : `return ${c};`; }
  exprStmt(n) {
    if (n.type === 'LogicalExpression' && n.operator !== '??') { const f = this.fold(n.left); if (f !== undefined && f === (n.operator === '||')) return ';'; return `if (${n.operator === '&&' ? '' : '!'}${this.cond(n.left)}) { ${this.exprStmt(n.right)} }`; }
    if (n.type === 'ConditionalExpression') return `if (${this.cond(n.test)}) { ${this.exprStmt(n.consequent)} } else { ${this.exprStmt(n.alternate)} }`;
    if (n.type === 'SequenceExpression') return n.expressions.map((e) => this.exprStmt(e)).join(' ');
    if (n.type === 'UpdateExpression') { const g = this.update(n); return (g.s || g.c) + ';'; }
    if (n.type === 'AssignmentExpression' && n.operator === '=' && /Pattern$/.test(n.left.type)) return `{ ${(this.swap(n.left, n.right, 'assign') || this.bind(n.left, this.val(n.right), 'assign')).join(' ')} }`;
    const s = this.gen(n).c;
    return (/^V\(/.test(s) ? `(void)${s}` : s) + ';'; // V(이름); 은 선언으로 읽힌다
  }
  stmt(n) {
    switch (n.type) {
      case 'ExpressionStatement': return this.exprStmt(n.expression);
      case 'VariableDeclaration': return n.declarations.map((d) => {
        if (!d.init) return this.bind(d.id, 'V()', 'decl').join(' ');
        const w = this.swap(d.id, d.init, 'decl');
        if (w) return w.join(' ');
        const g = this.gen(d.init);
        return this.bind(d.id, g.t === 'n' || g.t === 'b' ? g.c : g.c, 'decl', g.t).join(' ');
      }).join('\n');
      case 'FunctionDeclaration': return '';
      case 'ReturnStatement': return n.argument ? this.ret(this.val(n.argument)) : this.ret('V()');
      case 'IfStatement': {
        const f = this.fold(n.test);
        if (f !== undefined) return f ? this.block(n.consequent) : n.alternate ? this.block(n.alternate) : ';';
        return `if (${this.cond(n.test)}) ${this.block(n.consequent)}${n.alternate ? ` else ${this.block(n.alternate)}` : ''}`;
      }
      case 'BlockStatement': return this.block(n);
      case 'EmptyStatement': return ';';
      case 'BreakStatement': if (this.done) this.fail(n, 'finally 안의 break'); return 'break;';
      case 'ContinueStatement': if (this.done) this.fail(n, 'finally 안의 continue'); return 'continue;';
      case 'ThrowStatement': return `throw_(${this.val(n.argument)});`;
      case 'WhileStatement': { const w = this.done; const b = this.loop(() => this.block(n.body)); this.done = w; return `while (${this.cond(n.test)}) ${b}`; }
      case 'ForStatement': {
        const s = this.scopes.get(n), boxed = [...s.vars.values()].filter((v) => v.box), out = [];
        if (!n.init && !n.update) return `while (${n.test ? this.cond(n.test) : 'true'}) ${this.loop(() => this.block(n.body))}`;
        for (const v of boxed) out.push(`Box ${v.cpp} = box();`);
        if (n.init) out.push(n.init.type === 'VariableDeclaration' ? this.stmt(n.init) : this.exprStmt(n.init));
        const up = n.update ? this.exprStmt(n.update) : '', test = n.test ? this.cond(n.test) : 'true', b = this.loop(() => this.block(n.body));
        if (!boxed.length && !/^\s*(if|\{)/.test(up) && !/;.*;/.test(up.replace(/\(\{.*\}\)/g, ''))) out.push(`for (; ${test}; ${up.replace(/;\s*$/, '')}) ${b}`);
        else { const f = this.tmp(); out.push(`for (bool ${f} = false;; ${f} = true) { if (${f}) { ${boxed.map((v) => `${v.cpp} = box(*${v.cpp});`).join(' ')} ${up} } if (!(${test})) break; ${b} }`); }
        return `{ ${out.join(' ')} }`;
      }
      case 'ForOfStatement': {
        const s = this.scopes.get(n), it = this.tmp(), out = [];
        for (const [, v] of s.vars) if (v.box) out.push(`Box ${v.cpp} = box();`);
        out.push(...this.bind(n.left.declarations[0].id, `${it}.v`, 'decl'));
        return `for (Iter ${it}(${this.val(n.right)}); ${it}.next();) {\n${out.join(' ')}\n${this.loop(() => this.block(n.body))}\n}`;
      }
      case 'SwitchStatement': {
        const d = this.tmp(), k = this.tmp(), def = n.cases.findIndex((c) => !c.test);
        let pick = String(def);
        for (let i = n.cases.length - 1; i >= 0; i--) if (n.cases[i].test) pick = `same(${d}, ${this.val(n.cases[i].test)}) ? ${i} : ${pick}`;
        const was = this.done;
        const b = n.cases.map((c, i) => { const s = this.scopes.get(c); return `case ${i}: {\n${this.loop(() => [...this.opening(s, c.consequent), ...c.consequent.map((q) => this.stmt(q))].join('\n'))}\n}`; }).join('\n');
        this.done = was;
        return `{ V ${d} = ${this.val(n.discriminant)}; int ${k} = ${pick}; switch (${k}) {\n${b}\n} }`;
      }
      case 'TryStatement': {
        const e = this.tmp(), c = this.tmp();
        const inner = () => {
          if (!n.handler) return this.block(n.block);
          const s = this.scopes.get(n.handler), head = n.handler.param ? this.bind(n.handler.param, e, 'decl') : [];
          void s;
          return `{ V ${e}; bool ${c} = false; try ${this.block(n.block)} catch (Throw &x_) { ${e} = x_.v, ${c} = true; } if (${c}) { ${head.join(' ')} ${this.block(n.handler.body)} } }`;
        };
        if (!n.finalizer) return inner();
        const d = this.tmp(), was = this.done;
        this.done = true;
        const body = inner();
        this.done = was;
        return `{ Done ${d} = tried([&]() -> Done { ${body} return Done(); }); ${this.block(n.finalizer)} ${d}.again(); if (${d}.out) ${this.ret(`${d}.v`)} }`;
      }
      case 'ExportNamedDeclaration': return n.declaration ? this.stmt(n.declaration) : '';
      case 'ImportDeclaration': return '';
    }
    return this.fail(n, '모르는 문장 ' + n.type);
  }
  /** 되풀이 안의 break 와 continue 는 finally 를 감싼 함수와 상관없다. return 은 그대로 Done 이어야 한다 */
  loop(f) {
    if (!this.done) return f();
    const S = this.stmt, self = this;
    this.stmt = function (n) { return n.type === 'BreakStatement' ? 'break;' : n.type === 'ContinueStatement' ? 'continue;' : S.call(self, n); };
    try { return f(); } finally { delete this.stmt; }
  }
  // ---------------------------------------------------------------- 모듈 하나
  emit() {
    const decl = [], defs = [], init = [], head = [];
    for (const [, v] of this.scope.vars) {
      if (v.kind === 'import') continue;
      const ty = v.type === 'n' ? 'double' : v.type === 'b' ? 'bool' : 'Global';
      head.push(`extern ${ty} ${v.cpp};`), decl.push(`${ty} ${v.cpp};`);
      if (v.fn) head.push(`V f_${v.cpp.slice(2)}(const A &a);`);
    }
    for (let n of this.ast.body) {
      if (n.type === 'ExportNamedDeclaration' && n.declaration) n = n.declaration;
      if (n.type !== 'FunctionDeclaration') continue;
      const name = this.scope.vars.get(n.id.name).cpp.slice(2), b = this.body(n), at = `// ${this.name}.js:${this.line(n.start)}`;
      defs.push(n.async ? `${at}\nV f_${name}(const A &a_) { return async_(a_, [=](const A &a) -> V {\n${b}\n}); }` : `${at}\nV f_${name}(const A &a) {\n${b}\n}`);
      init.push(`v_${name} = fn(f_${name});`);
    }
    // 바로 아래의 문장들은 몇 개씩 나누어 담는다 (컴파일이 빠르다)
    const body = this.ast.body.map((q) => this.stmt(q)).filter((q) => q.trim() && q !== ';');
    const strings = [...this.strings].map(([s, k]) => `static Global ${k};`).join(' ');
    const fill = [...this.strings].map(([s, k]) => `${k} = lasting(${cstr(s)}, ${Buffer.byteLength(s)});`).join('\n');
    return {
      hpp: `namespace m_${this.name} {\n${head.join('\n')}\nvoid init();\n}\n`,
      cpp: `// 저절로 만든 파일: src/${path.basename(this.file)} 를 옮긴 것 (native/tools/js2cpp.mjs)\n#include "game.gen.hpp"\nnamespace m_${this.name} {\n${strings}\n${decl.join('\n')}\n${defs.join('\n\n')}\nvoid init() {\n${fill}\n${init.join('\n')}\n${body.join('\n')}\n}\n}\n`,
    };
  }
}

const order = [];
function load(file) {
  const name = path.basename(file).replace(/\.m?js$/, '');
  if (modules.has(name)) return modules.get(name);
  const m = new Module(name, file);
  modules.set(name, m);
  m.scan();
  order.push(m); // 불러오는 것이 먼저 켜진다
  return m;
}

/** 여러 처음 파일(entries)을 옮겨 out 폴더에 적는다. hosts = A_이름 을 쓰는 손으로 쓴 C++ 파일들 */
export function translate({ entries, out, hosts = [] }) {
  modules.clear(), atoms.clear(), globals.clear(), (order.length = 0);
  for (const e of entries) load(path.resolve(e));
  for (const m of order) m.resolve();
  const vars = order.flatMap((m) => m.settleTypes().map((v) => [m, v]));
  for (let more = true; more; ) {
    more = false;
    for (const [m, v] of vars) {
      if (v.type === 'v') continue;
      let t = 't';
      for (const r of v.rhs) t = m.join(t, m.typeOf(r));
      if (t === 's') t = 'v';
      if (t !== v.type && !(v.type !== 't' && t === 't')) v.type = v.type === 't' ? t : 'v', (more = true);
    }
  }
  for (const [, v] of vars) if (v.type === 't') v.type = 'v';
  const parts = order.map((m) => [m, m.emit()]);
  for (const f of hosts) for (const [, a] of fs.readFileSync(f, 'utf8').matchAll(/\bA_([A-Za-z]\w*)\b/g)) atom(a.replace(/S_$/, '$'));
  for (const g of globals) atom(g);
  for (let i = 0; i < 10; i++) atom(i);
  fs.mkdirSync(out, { recursive: true });
  const write = (f, s) => { const p = path.join(out, f); if (!fs.existsSync(p) || fs.readFileSync(p, 'utf8') !== s) fs.writeFileSync(p, s); return f; };
  const names = [...atoms];
  write('atoms.gen.hpp', `#pragma once\n#include <cstdint>\nusing Atom = uint32_t;\nenum : Atom { A__none, ${names.map(([, c]) => c).join(', ')}, A__count };\n`);
  const G = [...globals].sort();
  write('game.gen.hpp', `#pragma once\n#include "js/js.hpp"\n${G.map((g) => `extern Global g_${g};`).join('\n')}\n${parts.map(([, p]) => p.hpp).join('')}`);
  const files = parts.map(([m, p]) => write(`${m.name}.gen.cpp`, p.cpp));
  files.push(write('names.gen.cpp', `#include "game.gen.hpp"\nextern const char *const atomNames[];\nconst char *const atomNames[] = {"", ${names.map(([n]) => cstr(n)).join(', ')}};\n${G.map((g) => `Global g_${g};`).join('\n')}\nvoid openGlobals() {\n${G.map((g) => `g_${g} = globalNamed(${atom(g)});`).join('\n')}\n}\nvoid startGame() {\n${order.map((m) => `m_${m.name}::init();`).join('\n')}\n}\n`));
  for (const f of fs.readdirSync(out)) if (f.endsWith('.gen.cpp') && !files.includes(f)) fs.rmSync(path.join(out, f));
  return { files, globals: G, atoms: names.length };
}
void RESERVED;

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const [out, ...entries] = process.argv.slice(2), r = translate({ entries: entries.length ? entries : [path.join(HOME, 'src/main.js')], out });
  console.log(r.files.length, '파일', r.atoms, '이름표'), console.log('바깥 것:', r.globals.join(' '));
}
