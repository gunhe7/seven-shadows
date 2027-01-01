// 게임 흐름 컨트롤러: 모드 선택 -> 본체 지정 -> 턴 루프(핫시트 가림막 / AI 턴 / 온라인) -> 종료
// 다크 판타지 글꼴 (직접 포함: 라틴 제목 = Cinzel, 한글 제목 = 나눔명조, 한글은 필요한 글자 조각만 받는다)
import '@fontsource/cinzel/600.css';
import '@fontsource/cinzel/700.css';
import '@fontsource/cinzel/800.css';
import '@fontsource/nanum-myeongjo/700.css';
import '@fontsource/nanum-myeongjo/800.css';
import './style.css';
import './theme-dark.css';
import './theme-fx.css';
import './theme-violet.css';
import './theme-mock.css';
import './theme-gloss.css';
import './board3d.css';
import './forge.css';
import './home.css';
import './guide.css';
import './cine.css';
import './record.css';
import './pouch.css';
import './desk.css';
import './coach.css';
import './social.css';
import './app.css';
import { hasScene, SCENE_MS, CARD_MS } from './cine.js';
import { mountRotateNotice } from './mobile.js';
import { AI_TUNING, CONFIG } from './config.js';
import { createGame, randomStartUnits } from './state.js';
import * as R from './rules.js';
import { createAI, observe, decide, pickRealBody, pickTraps } from './ai.js';
import { createUI } from './ui.js';
import * as Rank from './rank.js';
import * as Cloud from './cloud.js';
import { createFriends } from './friends.js';
import { openStage, STAGES } from './trial.js';
import { hostRoom, joinRoom, quickMatch, cleanCode, netErrorText, redactState, redactEvents } from './net.js';

const AI_PLAYER = 1;
const delay = (ms) => new Promise((res) => setTimeout(res, ms));

let state = null;
let ai = null;
let eventCursor = 0;
let session = 0; // 메뉴 복귀 시 진행 중인 비동기 루프 무효화
// viewer: 비밀 정보를 볼 수 있는 플레이어(0|1), null = 아무도(전환 중)
let view = { viewer: null, locked: true };
// 온라인 대전: { role: 'host'|'guest', me: 0|1, link: { send, close, code? }, kind: 'online'|'match'|'ranked', foe: 상대 소개, bot: 상대가 AI 인지, started: 판을 열었는지, settled: 결과를 적었는지 }
let net = null;
let trial = null; // 단계 모드: 지금 하고 있는 단계 (trial.js 의 run)
let seat = null; // 마지막 온라인 판에서 내 자리: 상대가 먼저 나가 연결이 닫혀도 결과 화면은 그대로 내 쪽에서 본다

const ui = createUI(document.getElementById('app'), {
  getState: () => state,
  getView: () => view,
  me: () => (net ? net.me : state && state.mode === 'ai' ? 0 : state && state.mode === 'online' ? seat : null),
  startMode,
  startTrial,
  toTrials,
  trial: () => trial,
  confirmSetup,
  placeUnit,
  shuffleSetup,
  act,
  surrender,
  toMenu,
  restart,
  hostOnline,
  joinOnline,
  leaveOnline,
  findMatch,
  cancelMatch,
  friends: () => friends,
  invite,
  answerInvite,
  codeSeen: () => note(CODE_NEWS, false),
  /** 지금 판의 종류와 두 사람 소개 (위쪽 판에 이름 / 티어를 적을 때) */
  match: () => (net ? { kind: net.kind, me: Rank.card(), foe: net.foe } : null),
});

/** 새 이벤트를 AI에게 전달 (이벤트 직후 상태 기준) 하고 반환 */
function flush() {
  const evs = state.events.slice(eventCursor);
  eventCursor = state.events.length;
  if (ai) for (const ev of evs) observe(ai, state, ev);
  return evs;
}

function startMode(mode) {
  if (mode === 'online') return ui.openLobby();
  if (mode === 'match' || mode === 'ranked') {
    if (Rank.unlocked()) return ui.openMatching(mode);
    ui.toast('단계 모드를 모두 깨면 열립니다', 'warn');
    return ui.showScreen('menu', 'trial');
  }
  closeNet();
  trial = null;
  session++;
  state = createGame(mode);
  ai = mode === 'ai' ? createAI(AI_PLAYER) : null;
  eventCursor = 0;
  ui.reset();
  ui.enterGame(true);
  beginSetup(0);
}

// -- 단계 모드 -------------------------------------
/** n번째 단계를 처음부터 연다 */
async function startTrial(n) {
  if (n > Rank.profile().trial + 1) return ui.toast('앞 단계를 먼저 깨 주세요', 'warn');
  closeNet();
  const my = ++session;
  const open = openStage(n);
  state = open.state;
  trial = open.run;
  ai = trial.stage.free ? createAI(AI_PLAYER) : null;
  eventCursor = state.events.length;
  stopClock();
  ui.reset();
  view = { viewer: 0, locked: true };
  ui.enterGame(true);
  ui.render();
  await ui.entered();
  if (my !== session) return;
  await ui.stageBanner(n);
  if (my !== session) return;
  if (state.phase === 'setup') return beginSetup(0);
  view.locked = false;
  ui.render();
}
/** 단계 목록으로 */
function toTrials() {
  toMenu('trial');
}
/** 단계가 끝났다: 깬 곳까지 적고 알린다 */
async function finishStage(win) {
  if (finished === session) return;
  finished = session;
  const my = session;
  const { n } = trial;
  view.locked = true;
  const got = win ? Rank.clearTrial(n) : null; // 장면을 보다가 창을 닫아도 남게 먼저 적는다
  if (got?.first && Cloud.on() && Cloud.account()) Cloud.save().catch(() => {});
  if (got?.opened) ui.unlockShow();
  ui.render();
  await delay(ui.showing() ? 0 : 900);
  await ui.cutinIdle();
  if (my !== session) return;
  if (state.phase === 'over') view = { viewer: 'all', locked: true };
  ui.render();
  if (win) ui.stageClear(n, { done: Rank.profile().trial, opened: got.opened });
  else ui.stageFail(n);
}

let lastKind = 'online'; // 상대가 먼저 나간 온라인 대전의 종류
function restart() {
  if (trial) return startTrial(trial.n);
  const kind = net ? net.kind : state.mode === 'online' ? lastKind : null;
  if (kind && (!net || kind === 'ranked')) {
    // 경쟁전은 같은 사람과 이어서 하지 않고 새 상대를 찾는다. 상대가 나갔을 때도 새로 찾는다
    toMenu();
    return startMode(kind);
  }
  if (!net) return startMode(state.mode);
  if (net.role === 'host') return startOnlineGame();
  net.link.send({ t: 'restart' });
  ui.toast('방장에게 다시 하기를 요청했습니다');
}

const CODE_NEWS = 'shadows-code-news'; // 계정이 새로 생겨 복구 코드를 알려야 한다는 표시. 창을 닫았다 켜도 남는다
/** 이 브라우저에 적어 두는 표시: on 이 없으면 켜져 있는지 돌려준다 */
function note(k, on) {
  try {
    if (on === undefined) return !!localStorage.getItem(k);
    if (on) localStorage.setItem(k, '1');
    else localStorage.removeItem(k);
  } catch {
    /* 저장 공간을 못 쓰는 환경 */
  }
  return false;
}
/** 지킬 기록이 생긴 뒤에, 매칭이나 결과 창을 가리지 않게 홈이 보일 때 한 번만 알린다 */
function tellCode() {
  if (!note(CODE_NEWS) || !(Rank.profile().history.length || Rank.profile().trial) || !ui.homeFree()) return;
  note(CODE_NEWS, false);
  ui.toast('기록을 서버에 저장했습니다. 다른 컴퓨터에서 이어 하려면 설정에서 복구 코드를 확인하세요', 'good');
}

/** 홈으로. tab = 홈의 어느 화면을 펼칠지 */
function toMenu(tab = 'main') {
  if (rankedOpen()) settle(false, true); // 경쟁전 도중에 나가면 패배
  trial = null;
  stopClock();
  closeNet();
  session++;
  view = { viewer: null, locked: true };
  ui.closeOverlays();
  ui.showScreen('menu', tab);
  tellCode();
}

async function beginSetup(p) {
  const my = session;
  state.setupPlayer = p;
  view = { viewer: null, locked: true };
  ui.render();
  if (state.mode === 'hotseat') {
    await ui.curtain(`Player ${p + 1}`, '말을 배치하고 본체를 비밀리에 지정할 차례입니다. 상대가 화면을 보지 않게 하세요.', p);
    if (my !== session) return;
  }
  view = { viewer: p, locked: false };
  ui.render();
}

// -- 세팅 (말 배치 / 본체 지정) ----------------------
function placeUnit(id, r, c) {
  if (state.phase !== 'setup' || view.locked) return { ok: false, error: '' };
  if (net && net.role === 'guest') {
    // 방장의 답을 기다리는 동안 말이 제자리로 되돌아가 보이지 않게 내 화면에 먼저 놓는다 (방장이 보내는 판이 곧 덮어쓴다)
    const res = R.placeUnit(state, state.setupPlayer, id, r, c);
    if (res.ok) net.link.send({ t: 'place', id, r, c });
    return res;
  }
  const res = R.placeUnit(state, state.setupPlayer, id, r, c);
  if (res.ok && net) push([]);
  return res;
}

function shuffleUnits(p) {
  const mine = state.units.filter((u) => u.owner === p);
  const fresh = randomStartUnits(Math.random, mine.length).filter((u) => u.owner === p);
  fresh.forEach((f, i) => ([mine[i].r, mine[i].c] = [f.r, f.c]));
}

function shuffleSetup() {
  if (net && net.role === 'guest') return net.link.send({ t: 'shuffle' });
  shuffleUnits(state.setupPlayer);
  if (net) push([]);
}

/** 본체와 함정을 한꺼번에 정한다. 하나라도 안 되면 둘 다 정하지 않은 것으로 둔다 */
function assign(p, { reals, traps }) {
  const a = R.assignReal(state, p, reals);
  const b = a.ok ? R.assignTrap(state, p, traps) : a;
  if (!b.ok) state.real[p] = [];
  return b;
}
/** picks = { reals, traps } */
function confirmSetup(picks) {
  if (net) {
    if (net.role === 'guest') {
      net.link.send({ t: 'assign', ...picks });
      view.locked = true;
      return ui.render();
    }
    const res = assign(0, picks);
    if (!res.ok) return ui.toast(res.error);
    view.locked = true;
    ui.render();
    push([]);
    return maybeLaunchOnline();
  }
  const p = state.setupPlayer;
  const res = assign(p, picks);
  if (!res.ok) return ui.toast(res.error);
  if (state.mode === 'ai') {
    R.assignReal(state, AI_PLAYER, pickRealBody(state, AI_PLAYER));
    R.assignTrap(state, AI_PLAYER, pickTraps(state, AI_PLAYER));
    return launch();
  }
  if (p === 0) return beginSetup(1);
  launch();
}

const ACTIVE = ['order', 'placement', 'play'];
/** 차례가 넘어갔는지 판단하는 키 (배치 단계에서는 턴 번호가 그대로라 차례/단계까지 본다) */
const seatKey = () => `${state.phase}|${state.current}|${state.turn}`;

// -- 턴 제한 시간 ---------------------------------
// 본 게임(play) 차례마다 TURN_SECONDS 초. 사람 차례에만 걸고, 다 되면 자동으로 턴을 끝낸다.
// 온라인은 방장이 두 사람의 시간을 모두 재고, 참가자는 받은 남은 시간을 표시만 한다.
const TURN_MS = CONFIG.TURN_SECONDS * 1000;
const clock = { key: '', deadline: 0 };
const BANNER_MS = 1700;

/** 시간 초과 때 대신 하는 행동: 본 게임은 턴 종료, 배치 순서는 무작위, 구슬 배치는 놓을 수 있는 구슬을 무작위 빈 칸에 */
function timeoutAction(s) {
  if (s.phase === 'order') return { type: 'order', first: Math.random() < 0.5 ? 0 : 1 };
  if (s.phase === 'placement') {
    const free = s.wheel.map((x, i) => (x ? -1 : i)).filter((i) => i >= 0);
    const opts = [];
    for (const card of s.cards[s.current].hand) for (const slot of free) if (R.canPutType(s, s.current, card.type, slot)) opts.push({ type: 'place', uid: card.uid, slot });
    if (opts.length) return opts[Math.floor(Math.random() * opts.length)];
  }
  return { type: 'end' };
}

function startClock(extra = 0) {
  if (!state || !ACTIVE.includes(state.phase) || trial) return stopClock(); // 단계 모드는 시간을 재지 않는다
  if (state.mode === 'ai' && state.current === AI_PLAYER) return stopClock();
  clock.key = seatKey();
  const grace = net && state.phase === 'play' ? BANNER_MS + extra : 0; // 온라인은 턴 표시(와 앞선 스킬 장면)가 나오는 동안 시간을 더 준다
  const ms = state.phase === 'play' ? TURN_MS : CONFIG.QUICK_SECONDS * 1000; // 구슬 배치는 짧게
  clock.deadline = Date.now() + ms + grace;
  if (net?.lost) return void (clock.left = ms + grace); // 연결을 다시 잇는 중: 이어진 뒤부터 잰다
  ui.setClock(clock.deadline);
  if (net && net.role === 'host') net.link.send({ t: 'clock', ms: ms + grace, key: clock.key });
}

/** 구슬 스킬 장면이 나오는 동안은 턴 시간을 쓰지 않는다. 장면은 두 사람 모두 보므로 방장이 똑같이 늘려 준다 */
const sceneTime = (evs) => evs.filter(hasScene).length * SCENE_MS;
function extendClock(evs) {
  const more = sceneTime(evs);
  if (!more || !clock.key || clock.key !== seatKey()) return;
  clock.deadline += more;
  ui.setClock(clock.deadline);
  if (net && net.role === 'host') net.link.send({ t: 'clock', ms: clock.deadline - Date.now(), key: clock.key });
}

function stopClock() {
  clock.key = '';
  clock.deadline = 0;
  ui.setClock(0);
}

setInterval(() => {
  if (!clock.key || !state || net?.lost) return;
  if (!ACTIVE.includes(state.phase) || seatKey() !== clock.key) return stopClock();
  if (Date.now() < clock.deadline) return;
  // 시간 초과: 지금 차례인 사람 대신 행동한다 (본 게임은 턴 종료)
  stopClock();
  const p = state.current;
  ui.timeUp(p, state.phase);
  const action = timeoutAction(state);
  if (net && net.role === 'host' && p !== net.me) {
    if (R.applyAction(state, action).ok) afterOnlineChange(flush());
    return;
  }
  act(action, true);
}, 250);

async function launch() {
  const my = session;
  R.startGame(state);
  view = { viewer: state.mode === 'ai' ? 0 : null, locked: true };
  ui.playFx(flush());
  ui.render();
  await ui.coinToss(); // 동전 던지기 결과 안내
  if (my !== session) return;
  await enterTurn();
}

async function enterTurn() {
  const my = session;
  if (state.phase === 'over') return finishGame();
  const p = state.current;
  if (state.mode === 'ai' && p === AI_PLAYER) return runAI();
  if (state.mode === 'hotseat') {
    view = { viewer: null, locked: true };
    ui.render();
    // viewer=null 상태로 렌더되어 보드 비밀 정보와 손패가 모두 숨겨진 뒤 가림막 표시
    const title = state.phase === 'order' ? '배치 순서 선택' : state.phase === 'placement' ? '카드 배치' : '턴';
    await ui.curtain(`Player ${p + 1}의 ${title}`, '준비되면 클릭하세요', p);
    if (my !== session) return;
    view.viewer = p;
  } else if (state.phase === 'play') {
    await ui.turnBanner(p); // 배치가 끝나고 바로 내 턴이 될 때도 턴 표시
    if (my !== session) return;
  }
  view.locked = false;
  ui.render();
  startClock();
}

async function act(action, force = false) {
  if (net && net.role === 'guest') {
    if (!view.locked && ACTIVE.includes(state.phase) && state.current === net.me) net.link.send({ t: 'act', action });
    return;
  }
  if ((view.locked && !force) || !ACTIVE.includes(state.phase)) return;
  if (net && state.current !== net.me) return;
  const no = trial?.refuse(action);
  if (no) return ui.toast(no, 'warn');
  const my = session;
  const before = seatKey();
  const res = R.applyAction(state, action);
  if (!res.ok) return ui.toast(res.error);
  trial?.advance(state);
  const evs = flush();
  if (net) return afterOnlineChange(evs);
  const turnChanged = seatKey() !== before && state.phase !== 'over';
  if (turnChanged || state.phase === 'over') view.locked = true;
  ui.render();
  ui.playFx(evs);
  extendClock(evs);
  if (trial?.done) return finishStage(true);
  if (state.phase === 'over') return finishGame();
  if (turnChanged) {
    const seated = evs.some((e) => ['load', 'place'].includes(e.type)); // 구슬이 꽂히고 원판이 도는 것까지 본다
    await delay(state.mode === 'hotseat' ? 1300 : state.phase === 'play' ? (seated ? 1200 : 700) : seated ? 800 : 350);
    if (my === session) await enterTurn();
  }
}

/** 항복. 상대 차례에도 할 수 있다 */
function surrender() {
  if (!state || !ACTIVE.includes(state.phase) || trial) return;
  if (net && net.role === 'guest') return void net.link.send({ t: 'surrender' });
  giveUp(net ? net.me : state.mode === 'ai' ? 1 - AI_PLAYER : state.current);
}
function giveUp(p) {
  if (!R.surrender(state, p).ok) return;
  const evs = flush();
  if (net) return void afterOnlineChange(evs);
  view.locked = true;
  ui.render();
  ui.playFx(evs);
  finishGame();
}

async function runAI() {
  const my = session;
  view.locked = true;
  ui.render();
  await delay(500);
  if (state.phase === 'play') await ui.turnBanner(AI_PLAYER); // 상대 턴 표시
  if (my !== session) return;
  let guard = 0;
  while (my === session && ACTIVE.includes(state.phase) && state.current === AI_PLAYER) {
    const action = guard++ > 10 ? { type: 'end' } : trial ? trial.foe(ai, state) : decide(ai, state);
    let res = R.applyAction(state, action);
    if (!res.ok) {
      console.warn('[AI] invalid action', action, res.error);
      R.applyAction(state, { type: 'end' });
    }
    const evs = flush();
    ui.render();
    ui.playFx(evs);
    if (state.phase === 'over') return finishGame();
    const slow = ['activate', 'execute'].includes(action.type);
    await delay(slow || ['load', 'place'].includes(action.type) ? 1250 : AI_TUNING.THINK_DELAY_MS);
    await ui.cutinIdle(); // 능력 발동 컷인을 다 보여 준 뒤에 다음 행동
  }
  if (my !== session) return;
  if (state.phase === 'over') return finishGame();
  // 상대 턴이 끝나면 잠깐 멈췄다가 큰 '내 턴' 표시 뒤에 조작을 넘긴다
  if (state.phase === 'play') {
    await delay(700);
    if (my !== session) return;
    await ui.turnBanner(state.current);
    if (my !== session) return;
  }
  view.locked = false;
  ui.render();
  if (state.phase !== 'play') ui.yourTurn();
  startClock();
}

let finished = -1; // 결과 창을 이미 띄운 판 (session 번호)
async function finishGame() {
  if (trial) return finishStage(state.winner === 0);
  if (finished === session) return;
  finished = session;
  const my = session;
  stopClock();
  const change = settle(state.winner === (net ? net.me : 0)); // 장면을 보다가 창을 닫아도 결과가 남게 먼저 적는다
  if (ui.showing()) await ui.cutinIdle(); // 본체가 드러나는 마지막 장면
  else await delay(1000);
  if (my !== session) return;
  view = { viewer: 'all', locked: true };
  ui.render();
  ui.gameOver(change);
}

// -- 전적과 경쟁전 결과 ----------------------------
/** 경쟁전이 시작됐고 아직 승패가 나지 않았는지 */
const rankedOpen = () => !!net && net.kind === 'ranked' && !net.settled && (net.started ? state.phase !== 'over' : net.agreed === true);
/** 끝난 판을 한 번만 적는다. 경쟁전이면 바뀐 진행도를 돌려준다 */
function settle(win, left = false) {
  if (net ? net.settled : state.mode !== 'ai') return null;
  if (net) net.settled = true;
  const change = Rank.record({ mode: net ? net.kind : 'ai', win, foe: net && net.foe, turns: net && !net.started ? 0 : state.turn, left });
  sendResult(!!net && net.kind === 'ranked', win, left);
  return change;
}
/** 결과를 서버에 올린다. 화면은 기다리지 않고, 서버와 다르게 끝났을 때만 알린다 */
async function sendResult(ranked, win, left) {
  if (!Cloud.on()) return;
  try {
    if (ranked && (await Cloud.finish(win, left)) === 'void') ui.toast('두 사람의 결과가 서로 달라 이번 경쟁전은 무효로 했습니다', 'warn');
  } catch (e) {
    ui.toast(`경쟁전 결과를 아직 서버에 적지 못했습니다. ${Cloud.errorText(e)}`, 'warn');
  }
  await Cloud.save().catch(() => {}); // 전적은 다음에 켤 때 다시 올린다
  ui.refreshHome();
  tellCode();
}

// -- 온라인 대전 -----------------------------------
// 방장 = P1(0), 참가자 = P2(1). 규칙은 방장 브라우저에서만 실행한다.

function closeNet() {
  if (net) seat = net.me;
  if (net) net.link.close();
  net = null;
}

// -- 잠깐 끊긴 연결: 판과 시간을 멈추고 기다렸다가 이어서 둔다 --
const RELINK_MS = 30000; // 경기 중에 끊기면 이만큼 기다린다
const linkWatch = {
  onClose: (why) => peerLeft(why),
  graceMs: () => (net?.started && state.phase !== 'over' ? RELINK_MS : 10000),
  onLost(ms) {
    if (!net || (net.started && state.phase === 'over')) return; // 끝난 판은 조용히 기다린다
    net.lost = true;
    clock.left = clock.deadline - Date.now();
    ui.setClock(0);
    ui.relink(ms, rankedOpen());
  },
  onBack() {
    if (!net) return;
    const shown = net.lost;
    net.lost = false;
    ui.relink(0);
    if (shown) ui.toast('다시 연결했습니다', 'good');
    if (net.role !== 'host' || !state || !clock.key || clock.key !== seatKey()) return;
    // 남은 시간부터 다시 잰다. 돌아오자마자 턴이 넘어가지 않게 조금은 남겨 준다
    if (shown) clock.deadline = Date.now() + Math.max(clock.left, 8000);
    ui.setClock(clock.deadline);
    net.link.send({ t: 'clock', ms: clock.deadline - Date.now(), key: clock.key });
  },
};
/** 내 인터넷이 살아 있는지: 게임이 올라와 있는 사이트에 닿는지 본다 */
async function online() {
  if (navigator.onLine === false) return false;
  const stop = new AbortController();
  const timer = setTimeout(() => stop.abort(), 5000);
  try {
    return (await fetch(`${import.meta.env.BASE_URL}manifest.webmanifest`, { method: 'HEAD', cache: 'no-store', signal: stop.signal })).ok;
  } catch {
    return false;
  } finally {
    clearTimeout(timer);
  }
}
window.addEventListener('pagehide', () => net?.link.bye?.()); // 창을 닫으면 상대가 기다리지 않게 알린다

/** 방장: 참가자에게 그 사람이 볼 수 있는 상태 + 새 이벤트를 보낸다 */
function push(evs, extra = {}) {
  if (!net || net.role !== 'host') return;
  net.link.send({ t: 'state', state: redactState(state, 1), evs: state.phase === 'over' ? evs : redactEvents(evs, 1), ...extra });
}

async function hostOnline() {
  ui.stopMatching();
  closeNet();
  try {
    const link = await hostRoom({
      onJoin: () => {
        ui.lobbyStatus('상대가 들어왔습니다. 게임을 시작합니다.');
        net.link.send({ t: 'hello', card: Rank.card() });
        startOnlineGame();
      },
      onData: onHostData,
      ...linkWatch,
    });
    net = { role: 'host', me: 0, link, kind: 'online', foe: null };
    return { ok: true, code: link.code };
  } catch (e) {
    return { ok: false, error: netErrorText(e) };
  }
}

async function joinOnline(raw) {
  const code = cleanCode(raw);
  if (code.length !== 5) return { ok: false, error: '방 코드 5자리를 입력하세요.' };
  ui.stopMatching();
  closeNet();
  try {
    const link = await joinRoom(code, { onData: onGuestData, ...linkWatch });
    net = { role: 'guest', me: 1, link, kind: 'online', foe: null };
    link.send({ t: 'hello', card: Rank.card() });
    return { ok: true };
  } catch (e) {
    return { ok: false, error: netErrorText(e) };
  }
}

function leaveOnline() {
  closeNet();
}

// -- 실시간 매칭: 지금 찾는 사람끼리 자동으로 짝을 지어 바로 시작한다 --
// 찾는 동안에는 net 이 비어 있어 연습(컴퓨터, 단계 모드)이나 다른 화면을 그대로 쓸 수 있다.
/** 상대를 만났다: 기다리며 하던 연습이나 보던 화면을 접고 홈으로 모인다 */
function gather() {
  trial = null;
  stopClock();
  session++;
  view = { viewer: null, locked: true };
  ui.closeOverlays();
  ui.showScreen('menu');
}
let matching = null;
const VS_MS = 2600; // 상대 소개를 보여 주는 시간
const byServer = (kind) => kind === 'ranked' && Cloud.on();
async function findMatch(kind = 'match') {
  const since = Date.now();
  cancelMatch();
  closeNet();
  if (byServer(kind)) {
    // 경쟁전은 서버에 적는다: 먼저 내 기록을 맞추고, 안 되면 시작하지 않는다
    const ticket = { cancel() {} };
    matching = ticket;
    ui.matchStatus(Cloud.settling() ? '지난 경기 결과를 확인하는 중...' : '기록 서버에 연결하는 중...');
    try {
      await Cloud.prepare();
    } catch (e) {
      if (matching === ticket) matching = null, ui.matchStatus(Cloud.errorText(e), 'bad');
      return;
    }
    if (matching !== ticket) return;
    ui.matchStatus('매칭중');
  }
  const m = quickMatch({ queue: byServer(kind) ? 'ranked-s1' : kind === 'ranked' ? 'ranked' : 'quickmatch', onData: (x) => (net && net.role === 'host' ? onHostData(x) : onGuestData(x)), ...linkWatch, onStatus: (t) => ui.matchStatus(t) });
  matching = m;
  if (kind === 'ranked' && Rank.botPlays()) callBot(m, since);
  let res;
  try {
    res = await m.promise;
  } catch (e) {
    if (matching !== m) return;
    matching = null;
    return ui.matchStatus(netErrorText(e), 'bad');
  }
  if (matching !== m) return res.link.close();
  matching = null;
  begin(res, kind);
}
/** 1분 동안 사람을 못 만나면 AI 와 시작한다. 마침 누군가와 이어지는 중이면 조금 더 기다린다 */
async function callBot(m, since) {
  for (;;) {
    await delay(500);
    if (matching !== m) return;
    const over = Date.now() - since - CONFIG.BOT_WAIT_SECONDS * 1000;
    if (over >= 0 && (!m.busy() || over > 12000)) break;
  }
  matching = null;
  m.cancel();
  begin({ role: 'host', link: botLink(), bot: Rank.botCard() }, 'ranked');
}
/** 상대와 이어졌다: 서로 소개를 주고받고, 방장은 두 사람이 소개를 볼 시간을 준 뒤 판을 연다. bot = AI 의 소개 */
async function begin({ role, link, bot = null }, kind) {
  const mine = (net = { role, me: role === 'host' ? 0 : 1, link, kind, foe: bot, bot: !!bot });
  link.send({ t: 'hello', card: myCard() });
  ui.uninvited(); // 다른 친구의 신청은 답하지 못한 것으로 둔다
  gather();
  ui.matched(kind);
  if (bot) ui.showFoe(Rank.card(), bot);
  if (role === 'guest') return;
  for (let i = 0; i < 40 && net === mine && !mine.foe; i++) await delay(100);
  if (net !== mine) return;
  mine.foe ||= Rank.readCard({}); // 소개가 오지 않아도 게임은 연다
  const [, ok] = await Promise.all([delay(VS_MS), !byServer(kind) || (bot ? agreeBot(mine) : agree(mine))]);
  while (net === mine && mine.lost) await delay(200); // 소개를 보는 사이에 끊겼으면 다시 이어진 뒤에 연다
  if (net === mine && ok) startOnlineGame();
}
function cancelMatch() {
  withdraw();
  if (!matching) return;
  matching.cancel();
  matching = null;
}

// -- 경쟁전의 AI 상대 -------------------------
/**
 * 참가자(P2) 자리에 앉은 AI. 사람의 브라우저처럼 방장의 말을 듣고 방장에게 말을 보낸다.
 * 그래서 시간 제한, 항복, 나가면 패배, 결과 저장이 사람과 둘 때와 똑같이 흐른다.
 */
function botLink() {
  let gone = false;
  let busy = false;
  let refused = false; // 방금 보낸 행동을 방장이 받아 주지 않았다
  const say = (m) => gone || onHostData(m);
  /** 본체와 함정을 고른다 */
  async function setup() {
    const my = session;
    await ui.entered();
    await delay(2500 + Math.random() * 3500);
    if (gone || my !== session || state.phase !== 'setup') return;
    const reals = pickRealBody(state, AI_PLAYER);
    say({ t: 'assign', reals, traps: pickTraps(state, AI_PLAYER, reals) });
  }
  /** 내 차례가 이어지는 동안 둔다 */
  async function play() {
    if (busy) return;
    busy = true;
    const my = session;
    const mine = () => !gone && my === session && ACTIVE.includes(state.phase) && state.current === AI_PLAYER;
    while (mine()) {
      const turn = seatKey();
      await delay(600);
      await ui.cutinIdle(); // 상대의 능력 장면과
      if (state.phase === 'play') await delay(BANNER_MS + 200); // 턴 표시를 다 보여 준 뒤에
      for (let n = 0; mine() && seatKey() === turn; n++) {
        const action = n > 10 ? { type: 'end' } : decide(ai, state);
        refused = false;
        say({ t: 'act', action });
        if (refused) {
          console.warn('[AI] invalid action', action);
          say({ t: 'act', action: { type: 'end' } });
        }
        if (seatKey() !== turn) break;
        await delay(['activate', 'execute', 'load', 'place'].includes(action.type) ? 1250 : AI_TUNING.THINK_DELAY_MS);
        await ui.cutinIdle();
      }
    }
    busy = false;
  }
  return {
    send(m) {
      if (m.t === 'error') refused = true;
      else if (m.t === 'state' && m.reset) setup();
      else if (m.t === 'clock' && state.current === AI_PLAYER) play(); // 방장이 내 시간을 재기 시작했다
    },
    close: () => (gone = true),
  };
}

// -- 친구에게 대전 신청 -----------------------
// 신청한 사람이 방을 열고 코드를 친구에게 보낸다. 친구가 수락하면 그 방으로 들어온다.
// 답을 기다리는 동안에도 net 은 비어 있어 연습을 계속할 수 있다.
const INVITE_MS = 30000;
let sentTo = null; // 내가 보낸 신청 { uid, link, timer }
const calls = new Map(); // 내가 받은 신청: 친구 -> 방 코드
const playing = () => !!net && (net.started ? state.phase !== 'over' : !!net.foe || net.kind !== 'online');
/** 신청을 거둔다. why = 화면에 알릴 까닭 */
function withdraw(why = '') {
  const x = sentTo;
  if (!x) return;
  sentTo = null;
  clearTimeout(x.timer);
  x.link?.close();
  friends.say(x.uid, { t: 'uninvite' });
  ui.inviteEnd(why);
}
async function invite(uid) {
  const f = friends.get(uid);
  if (!f?.ok || playing()) return;
  if (sentTo?.uid === uid) return ui.toast(`${f.name} 님의 답을 기다리고 있습니다`);
  if (calls.has(uid)) return ui.uninvited(uid), answerInvite(uid, true); // 그 친구도 나에게 신청해 두었다
  if (!f.state) return ui.toast(`${f.name} 님이 접속해 있지 않습니다`, 'warn');
  if (f.state === 'match') return ui.toast(`${f.name} 님은 지금 대전 중입니다`, 'warn');
  ui.stopMatching();
  withdraw();
  closeNet();
  const mine = (sentTo = { uid, link: null, timer: 0 });
  ui.inviting(f.name);
  try {
    mine.link = await hostRoom({
      onJoin: () => {
        if (sentTo !== mine) return mine.link.close();
        clearTimeout(mine.timer);
        sentTo = null;
        ui.inviteEnd();
        begin({ role: 'host', link: mine.link }, 'online');
      },
      onData: onHostData,
      ...linkWatch,
    });
  } catch (e) {
    if (sentTo === mine) withdraw(netErrorText(e));
    return;
  }
  if (sentTo !== mine) return mine.link.close();
  if (!friends.say(uid, { t: 'invite', code: mine.link.code })) return withdraw(`${f.name} 님과 연결이 끊어졌습니다`);
  mine.timer = setTimeout(() => sentTo === mine && withdraw(`${f.name} 님이 답하지 않았습니다`), INVITE_MS);
}
async function answerInvite(uid, ok) {
  const code = calls.get(uid);
  calls.delete(uid);
  if (!code) return ok && ui.toast('상대가 신청을 거두었습니다', 'warn');
  if (!ok || playing()) return friends.say(uid, { t: 'answer', why: ok ? 'busy' : 'no' });
  ui.stopMatching();
  withdraw();
  closeNet();
  friends.say(uid, { t: 'answer', why: 'yes' });
  ui.toast('친구의 방으로 들어가는 중...');
  try {
    const link = await joinRoom(code, { onData: onGuestData, ...linkWatch });
    if (playing()) return link.close();
    closeNet();
    begin({ role: 'guest', link }, 'online');
  } catch (e) {
    ui.toast(e?.type === 'peer-unavailable' ? '상대가 신청을 거두었습니다' : netErrorText(e), 'warn');
  }
}
/** 친구가 보낸 말 */
function fromFriend(uid, m) {
  if (m.t === 'invite') {
    const code = cleanCode(m.code);
    if (code.length !== 5) return;
    if (playing()) return friends.say(uid, { t: 'answer', why: 'busy' });
    calls.set(uid, code);
    return ui.invited(friends.get(uid));
  }
  if (m.t === 'uninvite') return calls.delete(uid), ui.uninvited(uid);
  if (m.t !== 'answer' || sentTo?.uid !== uid) return;
  const { name } = friends.get(uid);
  if (m.why === 'yes') return clearTimeout(sentTo.timer), (sentTo.timer = setTimeout(() => withdraw('친구와 연결하지 못했습니다. 다시 신청해 주세요'), 20000)); // 곧 들어온다
  withdraw(m.why === 'busy' ? `${name} 님은 지금 대전 중입니다` : `${name} 님이 신청을 거절했습니다`);
}
const friends = createFriends({
  state: () => (playing() ? 'match' : matching ? 'queue' : ui.inGame() && state.mode !== 'online' && state.phase !== 'over' ? 'practice' : 'home'),
  onMessage: fromFriend,
  onAsk: (list) => ui.homeReady.catch(() => {}).then(() => ui.friendAsk(list)),
  onAccepted: ui.friendYes,
  onChange() {
    ui.friendsChanged();
    if (sentTo?.link && !friends.get(sentTo.uid)?.state) withdraw('친구가 접속을 끊었습니다');
    for (const uid of calls.keys()) if (!friends.get(uid)?.state) calls.delete(uid), ui.uninvited(uid);
  },
});

/** 방장: 서버에 경기를 열고 상대가 들어올 때까지 기다린다. 안 되면 없던 일로 하고 false */
async function agree(mine) {
  try {
    if (!mine.foe.uid) return void unrecorded(mine);
    const { id, foe } = await Cloud.open(mine.foe.uid);
    if (net !== mine) return void (await Cloud.drop());
    mine.foe = foe;
    mine.link.send({ t: 'match', id });
    for (let i = 0; i < 150 && net === mine && mine.agreed === undefined; i++) await delay(100);
    if (net !== mine) return false; // 연결이 끊겼다: 상대가 이미 들어왔으면 peerLeft 가, 아니면 다음 준비 때 정리한다
    if (mine.agreed) return true;
    try {
      await Cloud.drop();
    } catch (e) {
      if (e.type !== 'denied') throw e;
      return (mine.agreed = true); // 답은 못 받았지만 서버에는 들어와 있다: 그대로 시작한다
    }
    unrecorded(mine);
  } catch (e) {
    unrecorded(mine, e);
  }
  return false;
}
/** AI 와 두는 경쟁전을 서버에 연다 */
async function agreeBot(mine) {
  try {
    await Cloud.openBot();
    return (mine.agreed = true);
  } catch (e) {
    unrecorded(mine, e);
    return false;
  }
}
/** 참가자: 방장이 연 경기에 들어간다 */
async function joinRanked(id) {
  const mine = net;
  try {
    const { foe } = await Cloud.confirm(String(id), mine.foe?.uid);
    mine.agreed = true;
    mine.foe = foe;
    mine.link.send({ t: 'agree', ok: true });
  } catch (e) {
    mine.link.send({ t: 'agree', ok: false });
    unrecorded(mine, e);
  }
}
/** 서버에 적을 수 없는 경쟁전은 시작하지 않는다 */
function unrecorded(mine, e) {
  if (net !== mine) return;
  ui.matchStatus(e ? Cloud.errorText(e) : '상대가 기록 서버에 연결하지 못했습니다. 다시 찾아 주세요.', 'bad');
  setTimeout(() => net === mine && closeNet(), 500); // 보낸 말이 상대에게 닿을 시간
}

/** 상대에게 보내는 내 소개. 경쟁전이면 서버에서 내 기록을 찾을 수 있게 번호를 함께 보낸다 */
const myCard = () => ({ ...Rank.card(), uid: byServer(net?.kind) ? Cloud.account()?.uid : undefined });
/** 상대의 소개를 받았다 */
function meet(card) {
  if (!net || net.foe) return;
  net.foe = Rank.readCard(card) || Rank.readCard({});
  ui.showFoe(Rank.card(), net.foe);
  if (state && state.mode === 'online') ui.render();
}

async function peerLeft(why) {
  if (!net) return;
  const mine = net;
  net.lost = false;
  if (net.started && state.phase === 'over') {
    // 이미 끝난 판: 결과 창은 그대로 두고 연결만 닫는다
    finishGame();
    lastKind = net.kind;
    closeNet();
    return ui.toast('상대가 나갔습니다');
  }
  if (rankedOpen()) {
    // 경쟁전 도중에 연결이 끝났다: 상대가 나갔으면 승리. 끝내 다시 잇지 못했으면 인터넷이 끊긴 쪽이 패배
    stopClock();
    const win = why === 'left' || (await online());
    if (net !== mine) return;
    const change = settle(win, true);
    session++;
    view = { viewer: null, locked: true };
    lastKind = net.kind;
    closeNet();
    ui.closeOverlays();
    ui.forfeit(win, change);
    return;
  }
  closeNet();
  session++;
  view = { viewer: null, locked: true };
  ui.closeOverlays();
  ui.matchStatus('');
  ui.showScreen('menu');
  const text = why === 'left' ? '상대가 나갔습니다' : '상대와 연결이 끊어졌습니다';
  if (mine.started || mine.kind === 'online') ui.toast(text, 'warn');
  else ui.matchStatus(text, 'bad'); // 시작하기 전이면 다시 찾을 수 있게 알린다
}

function startOnlineGame() {
  session++;
  trial = null;
  state = createGame('online');
  Object.assign(net, { started: true, settled: false });
  if (net.kind === 'ranked' && !Cloud.on()) Rank.openRanked(net.foe);
  ai = net.bot ? createAI(AI_PLAYER) : null;
  eventCursor = 0;
  ui.reset();
  ui.startMatch();
  // 세팅은 두 사람이 동시에 한다 (진영이 겹치지 않음)
  state.setupPlayer = 0;
  view = { viewer: 0, locked: false };
  ui.render();
  push([], { reset: true });
}

function maybeLaunchOnline() {
  if ([...state.real, ...state.trap].some((r) => r.length === 0)) return;
  const my = session;
  R.startGame(state);
  const evs = flush();
  view = { viewer: 0, locked: true };
  ui.render();
  ui.playFx(evs);
  push(evs, { coin: true });
  ui.coinToss().then(() => {
    if (my !== session) return;
    view = { viewer: 0, locked: state.current !== 0 };
    ui.render();
    if (state.current === 0) ui.yourTurn();
    startClock(); // 방장이 두 사람의 배치 시간을 모두 잰다
  });
}

/** 방장: 내 행동 / 참가자 행동 뒤 공통 처리 */
async function afterOnlineChange(evs) {
  const my = session;
  const prevKey = clock.key;
  view = { viewer: 0, locked: !ACTIVE.includes(state.phase) || state.current !== 0 };
  ui.render();
  ui.playFx(evs);
  push(evs);
  if (ACTIVE.includes(state.phase) && seatKey() !== clock.key) startClock(evs.some(hasScene) ? SCENE_MS + CARD_MS : 0);
  else extendClock(evs);
  if (state.phase === 'over') return finishGame();
  if (state.phase === 'play' && seatKey() !== prevKey) ui.turnBanner(state.current);
}

/** 방장: 참가자가 보낸 메시지 */
function onHostData(m) {
  if (m && m.t === 'hello') return meet(m.card);
  if (m && m.t === 'agree') return void (net && (net.agreed ??= m.ok === true));
  if (!m || !state || state.mode !== 'online') return;
  const reply = (res) => !res.ok && res.error && net.link.send({ t: 'error', error: res.error });
  switch (m.t) {
    case 'place':
      if (state.phase === 'setup' && !state.real[1].length) {
        const res = R.placeUnit(state, 1, m.id, m.r, m.c);
        reply(res);
        ui.render();
        push([]);
      }
      break;
    case 'shuffle':
      if (state.phase === 'setup' && !state.real[1].length) {
        shuffleUnits(1);
        ui.render();
        push([]);
      }
      break;
    case 'surrender':
      giveUp(1);
      break;
    case 'assign':
      if (state.phase === 'setup') {
        const res = assign(1, m);
        reply(res);
        push([]);
        if (res.ok) maybeLaunchOnline();
      }
      break;
    case 'act':
      if (ACTIVE.includes(state.phase) && state.current === 1) {
        const res = R.applyAction(state, m.action);
        if (!res.ok) return reply(res);
        afterOnlineChange(flush());
      }
      break;
    case 'restart':
      if (state.phase === 'over' && net.kind !== 'ranked') startOnlineGame();
      break;
  }
}

/** 참가자: 방장이 보낸 메시지 */
async function onGuestData(m) {
  if (!m || !net) return;
  if (m.t === 'hello') return meet(m.card);
  if (m.t === 'match') return byServer(net.kind) && net.agreed === undefined ? joinRanked(m.id) : undefined;
  if (m.t === 'full') {
    ui.toast('이미 두 명이 있는 방입니다', 'warn');
    return toMenu();
  }
  if (m.t === 'error') return ui.toast(m.error, 'warn');
  if (m.t === 'clock') return ui.setClock(Date.now() + m.ms);
  if (m.t !== 'state') return;
  const prev = state;
  const wasLocked = view.locked;
  if (m.reset) {
    Object.assign(net, { started: true, settled: false });
    net.foe ||= Rank.readCard({});
    if (net.kind === 'ranked' && !Cloud.on()) Rank.openRanked(net.foe);
    session++;
    ui.reset();
    ui.startMatch();
  }
  trial = null;
  state = m.state;
  const key = (x) => x && `${x.phase}|${x.current}|${x.turn}`;
  if (key(prev) !== key(state)) ui.setClock(0);
  const me = net.me;
  if (state.phase === 'over') {
    if (finished === session) return; // 이미 끝난 판의 상태가 다시 왔다
    view = { viewer: me, locked: true };
    ui.render();
    ui.playFx(m.evs || []);
    finishGame();
    return;
  }
  const locked = state.phase === 'setup' ? state.real[me].length > 0 : !ACTIVE.includes(state.phase) || state.current !== me;
  view = { viewer: me, locked: m.coin ? true : locked };
  ui.render();
  ui.playFx(m.evs || []);
  if (m.coin) {
    const my = session;
    await ui.coinToss();
    if (my !== session || !net) return;
    view = { viewer: me, locked };
    ui.render();
  }
  const myTurnNow = !locked && state.phase === 'play';
  const wasMyTurn = prev && prev.phase === 'play' && !wasLocked;
  const k = (x) => x && `${x.phase}|${x.current}|${x.turn}`;
  if (state.phase === 'play' && (k(prev) !== k(state) || m.coin)) ui.turnBanner(state.current);
  else if (myTurnNow && (!wasMyTurn || m.coin)) ui.yourTurn();
}

// 지난번에 경쟁전 도중 창을 닫았다면 그 판은 패배로 적는다
const abandoned = Cloud.on() ? null : Rank.settleAbandoned();
ui.showScreen('menu');
if (abandoned) tellAbandoned(abandoned);
// 서버에 저장된 기록을 가져온다. 연결이 안 되면 이 브라우저의 기록으로 계속한다
Cloud.whenNew(() => (note(CODE_NEWS, true), tellCode()));
Cloud.start()
  .then((change) => {
    ui.refreshHome();
    if (change) tellAbandoned(change);
  })
  .catch(() => {})
  .then(() => friends.start());
/** 시작 로고가 끝난 뒤에 알린다. 그사이 게임을 시작했으면 짧게만 */
async function tellAbandoned(change) {
  await ui.homeReady.catch(() => {});
  if (state && state.phase !== 'over') ui.toast('지난 경쟁전을 끝내지 않고 나가 패배로 기록했습니다', 'warn');
  else ui.forfeit(false, change, true);
}
// 공유 링크(?room=CODE)로 들어오면 바로 참가 창을 연다
{
  const room = cleanCode(new URLSearchParams(location.search).get('room'));
  if (room.length === 5) ui.openLobby(room);
}

// 개발 모드 전용 디버그 핸들 (빌드 결과물에는 포함되지 않음)
if (import.meta.env.DEV) window.__fs = { trial: () => trial, startTrial, startMode, rank: Rank, stages: STAGES, state: () => state, render: () => ui.render(), net: () => net, friends, fx: (evs) => ui.playFx(evs), act: (a) => act(a) };

mountRotateNotice();
