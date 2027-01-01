// SHADOW 아이디로 들어오는 창: 로그인, 새 아이디, 비밀번호를 잊었을 때. 설정의 계정 칸도 여기서 맡는다. 계정을 여는 일은 cloud.js
import { esc } from './home.js';
import * as Cloud from './cloud.js';
import * as Rank from './rank.js';
import { sfx } from './sound.js';

const EYE = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M2.500 12c2.300-4.300 5.500-6.500 9.500-6.500s7.200 2.200 9.500 6.500c-2.300 4.300-5.500 6.500-9.500 6.500s-7.200-2.200-9.500-6.500z"/><circle cx="12" cy="12" r="3"/></svg>';
const LEAD = {
  in: 'SHADOW 아이디 하나로 SHADOW.net과 두 게임을 함께 씁니다.',
  up: '아이디를 만들면 다른 컴퓨터에서도 이어 할 수 있습니다.',
  gone: '다른 곳에서 비밀번호가 바뀌어 로그아웃했습니다. 새 비밀번호로 로그인해 주세요.',
};

export const LOGIN_HTML = /* html */ `
<div id="loginSheet" class="overlay hidden"><div class="sheet login-sheet">
  <div class="sheet-head"><h3 id="lgTitle">SHADOW 아이디</h3><button class="btn ghost" data-lg="close">닫기</button></div>
  <div class="sheet-body" id="lgBody"></div>
</div></div>`;
/** 설정 창에 더하는 칸 */
export const ACCOUNT_HTML = Cloud.on() ? '<section class="set-acct" id="setAcct"></section>' : '';

const field = (name, label, { hint = '', max, now = '', secret = false, auto = 'off' }) => /* html */ `
<div class="lg-field"><label for="lg-${name}">${label}${hint ? `<small>${hint}</small>` : ''}</label>
  <div class="lg-in${secret ? ' secret' : ''}"><input id="lg-${name}" name="${name}" maxlength="${max}" autocomplete="${auto}" spellcheck="false"${secret ? ' type="password"' : ''}${name === 'name' ? '' : ' data-plain'}${now ? ` value="${esc(now)}"` : ''} />${secret ? `<button class="lg-see" data-lg="see" title="비밀번호 보기" aria-label="비밀번호 보기">${EYE}</button>` : ''}</div>
</div>`;

/** on: { changed: 다른 계정이 되었다, home: 홈 화면인지, free: 창을 띄워도 되는 때인지, settings: 설정 창 여닫기 } */
export function createLogin(root, on, { toast, confirm }) {
  const $ = (s) => root.querySelector(s);
  const sheet = $('#loginSheet');
  const body = $('#lgBody');
  let view = '';
  let typed = ''; // 적던 아이디
  let busy = false;
  let turn = 0; // 놓인 양식의 차례
  let want = ''; // 홈이 빌 때 띄울 창
  let waiting = 0;
  const box = (n) => body.querySelector(`input[name="${n}"]`);
  const value = (n) => box(n)?.value || '';
  const wrong = (text, at) => Object.assign(new Error(text), { type: 'say', at });
  const say = (text = '') => {
    const p = body.querySelector('.lg-msg');
    if (p) p.textContent = text;
  };

  /** v: in 로그인, up 새 아이디, made 아이디를 만든 뒤, lost 비밀번호를 잊었을 때. lead = 위에 적을 말 */
  function show(v, lead = '') {
    if (box('id')) typed = Cloud.cleanId(value('id'));
    view = v;
    turn++;
    const had = !!Cloud.account() && !Cloud.id(); // 아이디 없이 하던 기록이 있다
    const tab = (k, name) => `<button class="lg-tab${v === k ? ' on' : ''}" role="tab" aria-selected="${v === k}" data-lg="${k}">${name}</button>`;
    const head = `${lead ? `<p class="lg-lead">${lead}</p>` : ''}<div class="lg-tabs" role="tablist">${tab('in', '로그인')}${tab('up', '새 아이디')}</div>`;
    const tag = Cloud.myTag();
    const mine = (text) => (had ? `<section class="fs-mine"><small>지금 이 컴퓨터의 기록</small><output class="fs-tag">${esc(Rank.profile().name)}${tag ? `<i>#${tag}</i>` : ''}</output><p>${text}</p></section>` : '');
    const foot = (lost) => `<div class="lg-foot">${lost ? '<button class="lg-link" data-lg="lost">비밀번호를 잊었습니다</button>' : ''}<button class="lg-link" data-lg="later">나중에</button></div>`;
    if (v === 'in')
      body.innerHTML = `${head}${mine('로그인하면 이 기록 대신 그 아이디의 기록으로 바뀝니다. 이 기록을 이어 가려면 새 아이디를 만드세요.')}${field('id', '아이디', { max: 16, now: typed, auto: 'username' })}${field('word', '비밀번호', { max: 64, secret: true, auto: 'current-password' })}
        <p class="lg-msg" role="alert"></p><button class="btn primary lg-go" data-lg="go">로그인</button>${foot(true)}`;
    else if (v === 'up')
      body.innerHTML = `${head}${mine('아이디를 만들면 이름, 티어, 전적, 친구가 그대로 이어집니다.')}${field('id', '아이디', { max: 16, now: typed, hint: '영문 소문자로 시작하는 4~16자', auto: 'username' })}${field('word', '비밀번호', { max: 64, secret: true, hint: '여덟 자 이상', auto: 'new-password' })}
        ${had ? '' : field('name', '게임에서 쓸 이름', { max: 10, now: Rank.profile().name, hint: '한글, 영문, 숫자로 열 자까지' })}<p class="lg-msg" role="alert"></p><button class="btn primary lg-go" data-lg="go">아이디 만들기</button>${foot(false)}`;
    else if (v === 'made')
      body.innerHTML = `<section class="fs-mine"><small>만든 아이디</small><output class="fs-tag">${esc(Cloud.id())}</output><p>SHADOW.net과 두 게임에 이 아이디로 로그인합니다.</p></section><p class="lg-lead">비밀번호를 잊으면 복구 코드로 되찾습니다. 코드는 SHADOW.net의 설정에서 볼 수 있으니 미리 적어 두세요.</p><button class="btn primary lg-go" data-lg="close">확인</button>`;
    else body.innerHTML = '<p class="lg-lead">비밀번호는 SHADOW.net 앱의 로그인 화면에서 ‘비밀번호 찾기’를 눌러 다시 정합니다. 앱에 로그인해 두었으면 먼저 앱의 설정에서 복구 코드를 적어 두고, 게임을 끈 다음 로그아웃하세요. 비밀번호를 다시 정할 때 그 코드를 넣습니다.</p><button class="btn lg-go" data-lg="in">돌아가기</button>';
    $('#lgTitle').textContent = v === 'lost' ? '비밀번호 찾기' : v === 'made' ? '아이디를 만들었습니다' : 'SHADOW 아이디';
    on.settings(false);
    sheet.classList.remove('hidden');
    (v === 'made' ? body.querySelector('.lg-go') : [...body.querySelectorAll('input')].find((i) => !i.value))?.focus();
  }
  const close = () => sheet.classList.add('hidden');

  async function enter() {
    if (!typed) throw wrong('아이디를 넣어 주세요.', 'id');
    const word = value('word');
    if (!word) throw wrong('비밀번호를 넣어 주세요.', 'word');
    await Cloud.signIn(typed, word);
    return `${Rank.profile().name} 님, 반갑습니다`;
  }
  async function create() {
    const id = typed;
    const word = value('word');
    if (!Cloud.ID.test(id)) throw Object.assign(new Error('id'), { type: 'id' });
    if (word.length < 8) throw wrong('비밀번호는 여덟 자 이상으로 정해 주세요.', 'word');
    if (!Cloud.account()) {
      const name = Rank.cleanName(value('name'));
      if (!name) throw wrong('게임에서 쓸 이름을 넣어 주세요.', 'name');
      Rank.setName(name);
    }
    await Cloud.signUp(id, word);
    return `SHADOW 아이디를 만들었습니다: ${id}`;
  }
  async function go() {
    if (busy) return;
    const my = turn;
    const up = view === 'up';
    const b = body.querySelector('.lg-go');
    const was = b.textContent;
    typed = Cloud.cleanId(value('id'));
    busy = true;
    b.disabled = true;
    b.textContent = up ? '만드는 중' : '확인하는 중';
    say();
    let bad = null;
    let done = '';
    try {
      done = await (up ? create() : enter());
    } catch (e) {
      bad = e;
    }
    busy = false;
    b.disabled = false;
    b.textContent = was;
    if (!bad) {
      const open = !sheet.classList.contains('hidden');
      typed = '';
      want = '';
      close();
      body.innerHTML = ''; // 비밀번호를 남겨 두지 않는다
      on.changed();
      return up && open ? show('made') : toast(done, 'good');
    }
    if (my !== turn || sheet.classList.contains('hidden')) return;
    say(bad.type === 'say' ? bad.message : Cloud.errorText(bad));
    sfx('error');
    const at = box(bad.at || (bad.type === 'id' || bad.type === 'taken' ? 'id' : 'word')); // 고쳐 쓸 칸으로
    at?.focus();
    at?.select();
  }
  sheet.addEventListener('click', (e) => e.target === sheet && close());
  sheet.addEventListener('keydown', (e) => {
    if (e.target.tagName !== 'INPUT' || e.key !== 'Enter' || e.isComposing) return;
    const all = [...body.querySelectorAll('input')];
    const next = all[all.indexOf(e.target) + 1];
    if (next && !next.value) next.focus();
    else go();
  });
  // 아이디와 비밀번호에는 영문과 숫자, 기호만
  const tidy = (e) => {
    if (e.isComposing || !e.target.hasAttribute('data-plain')) return;
    const s = e.target.value.replace(/[^!-~]/g, '');
    if (s !== e.target.value) e.target.value = s;
  };
  sheet.addEventListener('input', tidy);
  sheet.addEventListener('compositionend', tidy);

  // -- 설정의 계정 칸 ---------------------------
  function card() {
    const at = $('#setAcct');
    if (!at) return;
    const id = Cloud.id();
    const had = !!Cloud.account();
    at.innerHTML = `<span><b>SHADOW 아이디${id ? `<output>${id}</output>` : ''}</b><small>${id ? 'SHADOW.net과 두 게임에서 함께 씁니다. 비밀번호는 SHADOW.net에서 바꿉니다' : had ? '아이디를 만들면 지금 기록이 그대로 이어지고, 다른 컴퓨터에서도 할 수 있습니다' : '로그인하면 경쟁전과 친구를 쓸 수 있고, 다른 컴퓨터에서도 이어집니다'}</small></span><button class="btn" data-lg="${id ? 'out' : had ? 'up' : 'in'}">${id ? '로그아웃' : had ? '아이디 만들기' : '로그인'}</button>`;
  }
  function leave() {
    if (Cloud.settling()) return toast('지난 경쟁전 결과를 적는 중에는 로그아웃할 수 없습니다', 'warn');
    confirm('로그아웃할까요?', '이 컴퓨터에서 이름, 티어, 전적, 친구가 사라집니다.<br>다시 로그인하면 그대로 이어집니다.', '로그아웃', () => {
      Cloud.signOut();
      on.changed();
      card();
      toast('로그아웃했습니다', 'good');
    });
  }

  // -- 켠 뒤 ----------------------------------
  /** 대전이나 다른 창을 가리지 않게, 홈이 비었을 때 띄운다 */
  function wait(v) {
    want = v;
    clearInterval(waiting);
    waiting = setInterval(() => {
      if (want && !on.free()) return;
      clearInterval(waiting);
      const now = want;
      want = '';
      if (now && !Cloud.id()) show(now === 'gone' ? 'in' : now, LEAD[now]);
    }, 400);
  }

  return {
    card,
    close,
    /** 로그인이 있어야 하는 것을 눌렀다 */
    open: () => show(Cloud.account() ? 'up' : 'in'),
    /** 로그인하지 않았거나 아이디 없이 하던 사람이면 창을 띄운다 */
    async greet() {
      if (!Cloud.on() || want) return;
      if (!Cloud.account()) return wait('in');
      if (!Cloud.id() && !(await Cloud.findId().catch(() => true)) && Cloud.account()) wait('up'); // 인터넷이 없으면 다음에 켤 때 다시 본다
    },
    /** 다른 곳에서 비밀번호가 바뀌어 로그인이 풀렸다 */
    gone() {
      on.changed();
      wait('gone');
    },
    press(what) {
      if (what === 'close') return close();
      if (what === 'see') {
        const i = box('word');
        const b = body.querySelector('.lg-see');
        const open = i.type === 'password';
        i.type = open ? 'text' : 'password';
        b.classList.toggle('on', open);
        b.title = open ? '비밀번호 가리기' : '비밀번호 보기';
        return i.focus();
      }
      if (busy) return;
      if (what === 'later') return close();
      if (what === 'go') return void go();
      if (!on.home()) return toast('홈 화면에서 할 수 있습니다', 'warn');
      if (what === 'out') return leave();
      show(what);
    },
  };
}
