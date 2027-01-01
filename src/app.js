// 윈도우 프로그램 (native/) 안에서 새 버전 창과 전체 화면, 끝내기를 맡는다. 처음 설치하는 일은 SHADOW.net 앱이 한다.
// 프로그램 쪽의 일은 globalThis.nativeApp 이 한다 (native/src/app/app.cpp)
export const NATIVE = !!import.meta.env.NATIVE;
export const WINDOWS = !NATIVE && /Windows/.test(navigator.userAgent);
/** 이름, 전적을 적어 두는 곳을 부르는 말 */
export const HERE = NATIVE ? '이 컴퓨터' : '이 브라우저';

const LOOK_MS = 30 * 60000; // 켜 둔 동안 새 버전을 다시 묻는 간격
const mega = (b) => `${(b / 1048576).toFixed(b < 10485760 ? 1 : 0)}MB`;
const esc = (s) => String(s).replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`);

const sheet = (id, title, body, foot) => /* html */ `
<div id="${id}" class="overlay hidden"><div class="sheet app-sheet">
  <div class="sheet-head"><h3>${title}</h3><button class="btn ghost" data-app="close">닫기</button></div>
  <div class="app-art"><i></i></div>
  <div class="sheet-body">${body}</div>
  <div class="app-foot">${foot}</div>
</div></div>`;

export const APP_HTML = NATIVE
  ? sheet(
      'appSheet',
      '업데이트',
      `<h4 id="appTitle"></h4><p class="app-lead" id="appLead"></p><ul class="app-notes" id="appNotes"></ul>`,
      `<div class="app-bar hidden" id="appBar"><i></i><span></span></div><p id="appSay" role="status"></p>
      <div class="app-btns"><button class="btn primary" data-app="take"></button><button class="btn" data-app="later">나중에</button></div>`,
    )
  : '';

/** 설정 창에 더하는 줄 (프로그램에서만) */
export const APP_SETTINGS = NATIVE
  ? /* html */ `<label class="set-row"><span><b>전체 화면</b><small>F11 키로도 바꿀 수 있습니다</small></span><input type="checkbox" id="setWide" /><i class="set-sw"></i></label>
    <div class="set-row set-app"><span><b id="appVersion"></b><small>새 버전이 나오면 홈 화면에서 알려 드립니다</small></span><button class="btn" data-app="look">업데이트 확인</button></div>`
  : '';

/** on: { toast, modal, free: 창을 띄워도 되는 때인지, settings: 설정 창을 여는 함수 } */
export function createApp(root, on) {
  const $ = (s) => root.querySelector(s);
  const box = $('#appSheet');
  const close = () => box?.classList.add('hidden');
  const app = globalThis.nativeApp;

  // -- 프로그램: 새 버전 ------------------------
  let news = null;
  let taking = false;
  let stopped = false;
  let waiting = 0; // 홈이 빌 때를 기다리는 시계
  const say = (text, bad = false) => {
    $('#appSay').textContent = text;
    $('#appSay').className = bad ? 'bad' : '';
  };
  function face() {
    $('#appBar').classList.toggle('hidden', !taking);
    $('[data-app="take"]').classList.toggle('hidden', taking);
    $('[data-app="later"]').textContent = taking ? '취소' : '나중에';
    $('#appSheet [data-app="close"]').disabled = taking;
  }
  function show() {
    $('#appTitle').textContent = news.altered ? '게임 파일 고치기' : `새 버전 ${news.version}`;
    $('#appLead').textContent = news.altered ? '게임 파일이 원래 것과 다릅니다. 다시 받으면 고쳐집니다.' : `지금 쓰는 버전은 ${app.version}입니다. 바뀐 파일만 받아 게임을 다시 켭니다.`;
    $('#appNotes').innerHTML = news.altered ? '' : news.notes.map((n) => `<li>${esc(n)}</li>`).join('');
    $('[data-app="take"]').innerHTML = `${news.altered ? '다시 받기' : '업데이트'}<small>${mega(news.size)}</small>`;
    say('');
    face();
    box.classList.remove('hidden');
  }
  /** 대전이나 다른 창을 가리지 않게, 홈이 비었을 때 띄운다 */
  function wait() {
    clearInterval(waiting);
    waiting = setInterval(() => {
      if (!on.free()) return;
      clearInterval(waiting);
      show();
    }, 1000);
  }
  async function look(loud) {
    if (taking) return;
    const n = await app.news();
    if (n) news = n;
    if (loud && news) return on.settings(false), show();
    if (loud) return on.toast('새로 나온 버전이 없습니다', 'good');
    if (n) wait();
  }
  async function take() {
    if (taking || !news) return;
    taking = true;
    stopped = false;
    say('');
    face();
    const draw = () => {
      const k = Math.min(1, app.got() / Math.max(1, news.size));
      $('#appBar i').style.width = `${(k * 100).toFixed(1)}%`;
      $('#appBar span').textContent = `${mega(k * news.size)} / ${mega(news.size)}`;
    };
    draw();
    const timer = setInterval(draw, 150);
    const ok = await app.take();
    clearInterval(timer);
    if (ok) {
      $('#appBar i').style.width = '100%';
      $('#appBar span').textContent = '게임을 다시 켭니다';
      return setTimeout(() => app.again(), 700);
    }
    taking = false;
    face();
    if (!stopped) say('받지 못했습니다. 인터넷 연결을 확인하고 다시 눌러 주세요.', true);
  }
  if (NATIVE) {
    const wide = $('#setWide');
    const sync = () => (wide.checked = app.wide());
    $('#appVersion').textContent = `버전 ${app.version}`;
    wide.addEventListener('change', () => app.full(wide.checked));
    window.addEventListener('fullscreenchange', sync);
    sync();
    setTimeout(() => look(false), 3000);
    setInterval(() => !news && look(false), LOOK_MS);
  }
  box?.addEventListener('click', (e) => e.target === box && !taking && close());

  return {
    close: () => taking || close(),
    press(what) {
      if (what === 'close') return close();
      if (what === 'look') return look(true);
      if (what === 'take') return take();
      if (what === 'later') return taking ? ((stopped = true), app.halt()) : close();
      if (what === 'quit') return on.modal('게임을 끝낼까요?', '진행 중인 매칭은 취소됩니다.', [{ label: '끝내기', cls: 'primary', onClick: () => app.quit() }, { label: '취소' }]);
    },
  };
}
