// 친구 화면: 홈 오른쪽 기둥의 친구 목록, 친구 추가 창, 위에서 내려오는 대전 신청. 자료와 연결은 friends.js 가 맡는다.
import { ICONS } from './icons.js';
import { ICON, emblem, esc } from './home.js';
import { rankOf, profile } from './rank.js';
import { friendErrorText } from './friends.js';
import * as Cloud from './cloud.js';
import { sfx } from './sound.js';

const DOING = { home: '접속 중', queue: '매칭 중', practice: '연습 중', match: '대전 중', '': '오프라인' };
const INVITE_MS = 30000; // 대전 신청에 답할 시간
const TAB = 'fs-side';

export const SOCIAL_HTML = /* html */ `
<div id="friendSheet" class="overlay hidden"><div class="sheet friend-sheet">
  <div class="sheet-head"><h3>친구 추가</h3><button class="btn ghost" data-fr="close">닫기</button></div>
  <div class="sheet-body">
    <section class="fs-mine">
      <small>내 고유 코드</small>
      <output class="fs-tag" id="fsTag"></output>
      <button class="btn" data-fr="copy">복사</button>
      <p>이 코드를 친구에게 알려 주세요. 숫자는 나에게만 하나씩 주어지고, 이름을 바꿔도 그대로입니다.</p>
    </section>
    <section class="fs-add">
      <label for="fsInput">친구의 코드</label>
      <div class="fs-line"><input id="fsInput" maxlength="24" autocomplete="off" spellcheck="false" placeholder="이름#12345" /><button class="btn primary" data-fr="send">요청 보내기</button></div>
      <p id="fsStatus" role="status"></p>
    </section>
    <section class="fs-sent" id="fsSent"></section>
  </div>
</div></div>
<div id="summons" class="summons" aria-live="assertive"></div>`;

export function createSocial(root, ctl, { toast, confirm, login }) {
  const $ = (s) => root.querySelector(s);
  const box = $('#lbFriends');
  const sheet = $('#friendSheet');
  const input = $('#fsInput');
  const calls = $('#summons');
  let opened = ''; // 펼쳐 본 친구
  let drawn = '';
  let sent = '';
  let tab = 'friends';
  try {
    if (localStorage.getItem(TAB) === 'log') tab = 'log';
  } catch {
    /* 늘 친구부터 보여 준다 */
  }
  const F = () => ctl.friends();
  const me = () => `${profile().name}#${Cloud.myTag()}`;
  const full = (f) => `${esc(f.name)}${f.tag ? `<i>#${f.tag}</i>` : ''}`;

  // -- 오른쪽 기둥의 목록 -----------------------
  const row = (f) => {
    const r = rankOf(f.points);
    const open = opened === f.uid;
    const go = f.state && f.state !== 'match';
    return /* html */ `<li class="fr ${f.state || 'off'}${open ? ' open' : ''}">
      <button class="fr-row" data-fr="open" data-uid="${f.uid}" aria-expanded="${open}"><span class="fr-em">${emblem(r)}<i></i></span><span class="fr-who"><b>${esc(f.name)}</b><small>${DOING[f.state]}</small></span></button>
      ${go && !open ? `<button class="fr-ic go" data-fr="invite" data-uid="${f.uid}" title="대전 신청">${ICON.match}</button>` : ''}
      ${open ? `<div class="fr-more"><p>${r.label}${f.tag ? `<i>#${f.tag}</i>` : ''}</p><span>${go ? `<button class="fr-btn hot" data-fr="invite" data-uid="${f.uid}">대전 신청</button>` : ''}<button class="fr-btn" data-fr="cut" data-uid="${f.uid}">친구 끊기</button></span></div>` : ''}
    </li>`;
  };
  const askRow = (f) => /* html */ `<li class="fr ask"><span class="fr-row"><span class="fr-em">${emblem(rankOf(f.points))}</span><span class="fr-who"><b>${full(f)}</b><small>${rankOf(f.points).label}</small></span></span>
      <div class="fr-more"><span><button class="fr-btn hot" data-fr="accept" data-uid="${f.uid}">${ICON.check}수락</button><button class="fr-btn" data-fr="refuse" data-uid="${f.uid}">${ICONS.close()}거절</button></span></div></li>`;
  const group = (name, list, make) => (list.length ? `<li class="fr-h">${name}<em>${list.length}</em></li>${list.map(make).join('')}` : '');

  function render() {
    const f = F();
    if (!f || !box) return;
    const all = f.list();
    const asks = all.filter((x) => !x.ok && !x.mine);
    const pals = all.filter((x) => x.ok);
    const on = pals.filter((x) => x.state);
    const why = f.trouble();
    const html = !Cloud.account()
      ? '<li class="fr-none">로그인하면 친구를 만나고<br>경쟁전을 할 수 있습니다.<button class="fr-btn hot" data-lg="in">로그인</button></li>'
      : all.some((x) => x.ok || !x.mine)
      ? group('받은 요청', asks, askRow) + group('접속 중', on, row) + group('오프라인', pals.filter((x) => !x.state), row)
      : `<li class="fr-none">${why ? `${Cloud.errorText(why)}<button class="fr-btn" data-fr="retry">다시 시도</button>` : f.ready() ? '아직 친구가 없습니다.<br>친구의 고유 코드로<br>요청을 보내 보세요.' : '친구 목록을 불러오는 중'}</li>`;
    if (html !== drawn) box.innerHTML = drawn = html;
    const head = $('.sd-tab[data-fr="tab-friends"]');
    const label = `친구${pals.length ? `<em>${on.length}/${pals.length}</em>` : ''}${asks.length ? `<i class="sd-new">${asks.length}</i>` : ''}`;
    if (head.innerHTML !== label) head.innerHTML = label;
    // 내 코드
    const tag = Cloud.myTag();
    $('.lb-code').hidden = !tag;
    $('#lbTag').textContent = tag ? `#${tag}` : '';
    if (sheet.classList.contains('hidden')) return;
    $('#fsTag').innerHTML = tag ? `${esc(profile().name)}<i>#${tag}</i>` : '<small>코드를 받아 오는 중</small>';
    const wait = all.filter((x) => !x.ok && x.mine);
    const out = wait.length ? `<h4>답을 기다리는 요청</h4><ul>${wait.map((x) => `<li>${emblem(rankOf(x.points))}<b>${full(x)}</b><button class="fr-btn" data-fr="cancel" data-uid="${x.uid}">취소</button></li>`).join('')}</ul>` : '';
    if (out !== sent) $('#fsSent').innerHTML = sent = out;
  }
  function show(t) {
    tab = t;
    root.querySelectorAll('.sd-tab').forEach((b) => {
      const on = b.dataset.fr === `tab-${t}`;
      b.classList.toggle('on', on);
      b.setAttribute('aria-selected', on);
    });
    box?.classList.toggle('hidden', t !== 'friends');
    $('#lbLog').classList.toggle('hidden', !!box && t !== 'log');
    try {
      localStorage.setItem(TAB, t);
    } catch {
      /* 다음에는 친구부터 */
    }
  }
  if (box) show(tab);

  // -- 친구 추가 창 -----------------------------
  const say = (text = '', kind = '') => {
    const p = $('#fsStatus');
    p.textContent = text;
    p.className = kind;
  };
  function open() {
    say();
    input.value = '';
    sheet.classList.remove('hidden');
    render();
    F().look();
    input.focus();
  }
  const close = () => sheet.classList.add('hidden');
  let sending = false;
  async function send() {
    if (sending) return;
    sending = true;
    const b = sheet.querySelector('[data-fr="send"]');
    b.disabled = true;
    say('찾는 중...');
    try {
      const { card, friend } = await F().add(input.value);
      say(friend ? `${card.name} 님도 요청을 보내 둔 상태라 바로 친구가 되었습니다.` : `${card.name} 님에게 친구 요청을 보냈습니다.`, 'good');
      input.value = '';
    } catch (e) {
      say(friendErrorText(e), 'bad');
      sfx('error');
    }
    b.disabled = false;
    sending = false;
    render();
  }
  sheet.addEventListener('click', (e) => e.target === sheet && close());
  sheet.addEventListener('keydown', (e) => {
    if (e.target === input && e.key === 'Enter' && !e.isComposing) send();
  });

  // -- 받은 대전 신청 ---------------------------
  const timers = new Map();
  function invited(f) {
    uninvited(f.uid);
    calls.insertAdjacentHTML(
      'beforeend',
      /* html */ `<div class="sm" data-uid="${f.uid}" role="alertdialog"><i class="sm-face"></i><div class="sm-text"><b>${esc(f.name)}</b><small>대전을 신청했습니다</small></div>${emblem(rankOf(f.points))}
      <span class="sm-btns"><button class="btn primary" data-fr="yes" data-uid="${f.uid}">수락</button><button class="btn" data-fr="no" data-uid="${f.uid}">거절</button></span><span class="sm-bar"><i style="animation-duration:${INVITE_MS}ms"></i></span></div>`,
    );
    timers.set(f.uid, setTimeout(() => uninvited(f.uid), INVITE_MS));
    sfx('summon');
  }
  /** 신청이 끝났다 (답했거나, 거두었거나, 시간이 지났다). uid 가 없으면 모두 */
  function uninvited(uid) {
    for (const el of calls.querySelectorAll('.sm')) {
      if (uid && el.dataset.uid !== uid) continue;
      clearTimeout(timers.get(el.dataset.uid));
      timers.delete(el.dataset.uid);
      el.remove();
    }
  }

  // -- 버튼 -----------------------------------
  /** 서버에 적는 일: 안 되면 까닭을 알린다 */
  const save = (job, done) => job.then(() => done && toast(done, 'good'), (e) => toast(e.type === 'denied' || e.type === 'missing' ? '이미 거둔 요청입니다' : Cloud.errorText(e), 'warn'));
  function press(b) {
    const { fr, uid } = b.dataset;
    const who = uid && F().get(uid);
    if (uid && !who && fr !== 'yes' && fr !== 'no') return;
    switch (fr) {
      case 'copy':
        if (!Cloud.myTag()) return;
        return void navigator.clipboard?.writeText(me()).then(
          () => toast(`내 코드를 복사했습니다: ${me()}`, 'good'),
          () => toast(`복사하지 못했습니다. 내 코드는 ${me()} 입니다`, 'warn'),
        );
      case 'tab-friends':
      case 'tab-log':
        show(fr.slice(4));
        return F().look();
      case 'add':
        return Cloud.account() ? open() : login();
      case 'close':
        return close();
      case 'send':
        return void send();
      case 'retry':
        return void F().refresh().catch(() => F().start());
      case 'open':
        opened = opened === uid ? '' : uid;
        return render();
      case 'invite':
        close();
        return ctl.invite(uid);
      case 'accept':
        b.disabled = true;
        return void save(F().accept(uid), `${who.name} 님과 친구가 되었습니다`);
      case 'refuse':
      case 'cancel':
        b.disabled = true;
        return void save(F().cut(uid));
      case 'cut':
        return confirm('친구를 끊을까요?', `<b>${esc(who.name)}</b> 님과 서로의 친구 목록에서 사라집니다.`, '친구 끊기', () => save(F().cut(uid)));
      case 'yes':
      case 'no':
        uninvited(uid);
        return ctl.answerInvite(uid, fr === 'yes');
    }
  }

  return {
    render,
    press,
    close,
    invited,
    uninvited,
    asked(list) {
      sfx('ask');
      toast(list.length > 1 ? `친구 요청이 ${list.length}개 와 있습니다` : `${list[0].name} 님이 친구 요청을 보냈습니다`, 'good');
    },
    accepted: (f) => toast(`${f.name} 님과 친구가 되었습니다`, 'good'),
  };
}
