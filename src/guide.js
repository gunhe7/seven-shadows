// 게임 방법: 게임의 3D 엔진으로 찍은 장면(tools/bake-guide.html) + 짧은 문장. 한 장씩 넘겨 본다. 모양은 guide.css.
import { CONFIG } from './config.js';
import { CARD_DEFS } from './cards.js';
import { ICONS, asset, orbStyle, ORB_URL } from './icons.js';
import { createWheel3D } from './wheel3d.js';

const UNITS = CONFIG.START_UNITS.length / 2;
const SLOTS = CONFIG.WHEEL_SLOTS;

// -- 그림 조각 ------------------------------------
/** 그림 위의 이름표. 자리는 그림에 대한 백분율 (bake() 가 알려 준 값), kind = gold | dark | blue | red */
const tag = (x, y, text, kind = 'dark') => `<span class="gd-tag ${kind}" style="left:${x}%;top:${y}%">${text}</span>`;
/** 그림 아래쪽의 설명 띠 */
const note = (title, sub = '', head = '') => `<figcaption class="gd-note">${head}<span><b>${title}</b>${sub ? `<small>${sub}</small>` : ''}</span></figcaption>`;
const orb = (type) => `<i class="gd-orb" style="${orbStyle(type)}"></i>`;
const gems = (n) => `<span class="gd-ap" aria-label="행동력 ${n}">${'<i></i>'.repeat(n)}</span>`;
/** 금빛 화살표들. w, h = 그림 크기, 화살표 = [시작 x, y, 꺾는 점 x, y, 끝 x, y] */
const arrows = (w, h, ...list) =>
  `<svg class="gd-arrows" viewBox="0 0 ${w} ${h}" preserveAspectRatio="xMidYMid slice" aria-hidden="true">${list
    .map(([x1, y1, cx, cy, x2, y2]) => {
      const a = Math.atan2(y2 - cy, x2 - cx);
      const s = w * 0.055;
      const p = (d, r) => `${(x2 + Math.cos(a + d) * r).toFixed(1)} ${(y2 + Math.sin(a + d) * r).toFixed(1)}`;
      const back = `${(x2 - Math.cos(a) * s * 0.2).toFixed(1)} ${(y2 - Math.sin(a) * s * 0.2).toFixed(1)}`;
      return `<g><path class="ln" pathLength="1" d="M${x1} ${y1}Q${cx} ${cy} ${back}"/><path class="hd" d="M${p(0, s * 0.95)}L${p(2.25, s)}L${back}L${p(-2.25, s)}Z"/></g>`;
    })
    .join('')}</svg>`;
const shot = (file, inner = '', cls = '') => `<figure class="gd-shot ${cls}"><img src="${asset(file)}" alt="" loading="lazy" decoding="async" draggable="false" />${inner}</figure>`;

// -- 도는 원판: 실제 게임의 3D 원판을 그대로 돌린다. 3D 를 쓸 수 없으면 아래의 그림 원판이 보인다 --
const HOLES = [[622, 280], [910.6, 423], [966.8, 723.9], [770, 951.5], [460, 950.5], [271.2, 722.9], [332.4, 421.5]]; // ui.js 의 구멍 자리
const WHEEL = ['scan', 'smoke', 'lineScan', 'swap', 'sonar', 'pinpoint', 'zoneScan'];
const wheelHTML = () => {
  const orbs = WHEEL.map((t, i) => `<i class="gd-orb" style="${orbStyle(t)};left:${((HOLES[i][0] / 1254) * 100).toFixed(2)}%;top:${((HOLES[i][1] / 1254) * 100).toFixed(2)}%"></i>`).join('');
  const nums = Array.from({ length: SLOTS - 1 }, (_, i) => `<b class="gd-in" data-in="${SLOTS - 1 - i}" style="--a:${((i + 1) * 360) / SLOTS}deg">${SLOTS - 1 - i}</b>`).join('');
  return `<figure class="gd-shot gd-spinner"><img src="${asset('hall-bg.webp')}" alt="" loading="lazy" draggable="false" />
    <div class="gd-wheel"><div class="gd-spin">${orbs}</div>${nums}<span class="gd-hub"><b>1</b><small>턴</small></span><span class="gd-fire">발동</span></div>
    <div class="gd-now"><span class="gd-who"></span><span class="gd-use">${orb(WHEEL[0])}<b></b></span><small>이번 턴에 쓰는 구슬</small>
      <div class="gd-next"><small>다음 순서</small>${[1, 2, 3].map((k) => `<span data-next="${k}">${orb(WHEEL[0])}</span>`).join('')}</div></div>
  </figure>`;
};

// -- 단계별 그림 ---------------------------------
const ART = {
  goal: () =>
    shot('guide-goal-2.webp', tag(67.4, 24, '본체', 'gold') + tag(28.4, 33, '본체', 'gold') + tag(86.5, 38, '분신') + tag(8.5, 33, '분신') + note(`상대 말 ${UNITS}개 중 진짜는 ${CONFIG.REALS}개`, '금빛은 설명을 위한 것입니다. 실제로는 모두 똑같아 보입니다.')),
  setup: () => shot('guide-camp-2.webp', tag(51.4, 10, '상대 진영', 'red') + tag(55.8, 43, '본체', 'gold') + tag(19.4, 51, '본체', 'gold') + note('빛나는 4줄이 내 진영', '왕관은 나에게만 보입니다.')),
  wheel: wheelHTML,
  turn: () =>
    [
      shot('guide-step-2.webp', arrows(480, 920, [186, 352, 262, 262, 324, 392]) + note('말 1칸 이동', '맞닿은 빈칸으로', gems(1))),
      shot('guide-draw.webp', note('구슬 뽑기', '내 주머니에서 하나', gems(CONFIG.DRAW_AP))),
      shot('guide-wheel.webp', arrows(480, 920, [356, 232, 414, 330, 350, 448]) + note('원판에 놓기', '원하는 칸에', gems(CONFIG.LOAD_AP))),
    ].join(''),
  scan: () =>
    shot('guide-scan-2.webp', `<span class="gd-result">${orb('lineScan')}이 줄에 본체 있음</span>` + tag(23.9, 74, '분신 같다', 'dark up') + tag(50, 74, '모르겠다', 'dark up') + tag(76.1, 74, '본체 같다', 'dark up') + note('결과는 쓴 사람만 봅니다', '알아낸 것은 X ? ! 인장으로 남기세요.')),
  execute: () =>
    shot('guide-duel-2.webp', tag(30.4, 17.5, '내 말', 'blue') + tag(69.8, 17.5, '상대 말', 'red') + note('맞닿은 상대 말을 처형', `기회는 게임 전체 ${CONFIG.EXECUTE_CHANCES}번`)) +
    shot('guide-hit-2.webp', note('본체였다', '상대 본체 1기 처형'), 'good') +
    shot('guide-miss-2.webp', note('분신이었다', '말만 사라지고 턴 끝'), 'bad'),
  trap: () =>
    shot('guide-snare-2.webp', tag(33.1, 11.5, '내 함정', 'blue') + tag(66.5, 29.5, '상대 말', 'red') + note('상대가 내 함정을 처형하면', '함정도 분신과 똑같아 보입니다.')) +
    shot('guide-snap-2.webp', note('상대 본체 하나가 사라진다', '차례도 바로 끝남'), 'good') +
    shot('guide-stuck-2.webp', note('충격파에도 밀리지 않는다', '그 대신 모두에게 드러남')),
  trick: () =>
    shot('guide-trade-2.webp', note('치환', '본체를 옆 말과 바꾸거나, 바꾸는 척만', orb('swap'))) +
    shot('guide-fog-2.webp', note('연막', '스캔해도 본체인지 모른다', orb('smoke'))) +
    shot('guide-mask-2.webp', note('위장', '분신이 본체처럼 보인다', orb('disguise'))) +
    shot('guide-ward-2.webp', note('보호막', '다음 턴까지 처형할 수 없다', orb('shield'))),
};

const PAGES = [
  {
    key: 'goal',
    title: '목표',
    lead: '진짜를 숨기고, 진짜를 찾아라',
    lines: [
      ['people', `양쪽 모두 말 <b>${UNITS}개</b>, 그중 <b>${CONFIG.REALS}개</b>만 진짜 <b>본체</b>입니다.`],
      ['eye', '상대의 본체가 어느 말인지는 보이지 않습니다.'],
      ['crown', `상대 본체 <b>${CONFIG.REALS}기</b>를 먼저 모두 <b>처형</b>하면 승리합니다.`],
    ],
  },
  {
    key: 'setup',
    title: '준비',
    lead: '어디에 세우고, 누구를 숨길까',
    lines: [
      ['move', '내 쪽 <b>4줄</b> 안에 말을 <b>끌어서</b> 원하는 대로 놓습니다. 무작위 배치도 됩니다.'],
      ['crown', `그중 <b>${CONFIG.REALS}개</b>를 몰래 <b>본체</b>로, <b>${CONFIG.TRAPS}개</b>를 <b>함정</b>으로 고릅니다.`],
      ['wheel', '동전으로 선공과 후공을 정하고, 번갈아 구슬을 원판에 놓습니다.'],
    ],
  },
  {
    key: 'wheel',
    title: '공용 원판',
    lead: '하나의 원판을 둘이 함께',
    lines: [
      ['wheel', '매 턴 <b>1칸씩</b> 시계 방향으로 돕니다.'],
      ['target', '<b>12시</b>에 온 구슬의 능력은 <b>그 턴의 사람</b>이 씁니다. 누가 놓았는지는 상관없습니다.'],
      ['end', `숫자는 도착까지 남은 턴, 색은 그때 쓸 사람입니다. 구슬은 사라지지 않고 <b>${SLOTS}턴</b>마다 다시 옵니다.`],
    ],
  },
  {
    key: 'turn',
    title: '내 턴',
    lead: '무엇에 행동력을 쓸까',
    lines: [
      ['stronghold', `매 턴 행동력은 <b>${CONFIG.AP_PER_TURN}</b>입니다. 그림의 금빛 보석 수만큼 듭니다.`],
      ['hand', '보유 구슬은 원판의 원하는 칸에 <b>끌어다</b> 놓습니다.'],
      ['deck', '그 칸에 있던 구슬은 <b>내 구슬 주머니</b>에 섞입니다. 보유 구슬도 주머니로 끌어다 놓으면 <b>행동력 없이</b> 버릴 수 있습니다.'],
      ['wheel', `원판 하나에 <b>같은 구슬</b>은 <b>${CONFIG.WHEEL_SAME_MAX}개</b>까지만 놓을 수 있습니다.`],
    ],
  },
  {
    key: 'scan',
    title: '추리',
    lead: '정보 구슬로 좁혀 나가기',
    lines: [
      ['target', '<b>정보 구슬</b>은 범위 안에 본체가 <b>있는지 없는지</b>만 알려 줍니다.'],
      ['scroll', '결과는 <b>쓴 사람만</b> 보고, 전투 기록에도 남습니다.'],
      ['memo', '상대 말을 <b>우클릭</b>하면 X ? ! 메모를 남길 수 있습니다.'],
    ],
  },
  {
    key: 'execute',
    title: '처형',
    lead: '확신이 들면 다가가 벤다',
    lines: [
      ['execute', '내 턴에 <b>한 번</b>, 행동력 없이, <b>내 말과 맞닿은</b> 상대 말을 처형합니다.'],
      ['crown', '본체면 쓰러집니다. 분신이면 그 말만 사라지고 턴이 끝납니다. <b>함정</b>이면 내 본체도 하나 사라집니다.'],
      ['ring', `기회는 게임 전체 <b>${CONFIG.EXECUTE_CHANCES}번</b>. 남은 기회가 상대의 남은 본체보다 적어지면 패배합니다.`],
    ],
  },
  {
    key: 'trap',
    title: '함정',
    lead: '잘못 건드리면 내가 잃는다',
    lines: [
      ['trap', `함정을 처형한 사람은 <b>자기 본체 하나</b>를 함께 잃습니다. 함정은 양쪽에 <b>${CONFIG.TRAPS}개</b>씩 있습니다.`],
      ['move', '함정은 <b>움직일 수 없습니다</b>. 한 번이라도 움직인 말은 함정이 아닙니다. 내 분신도 가끔 세워 두어야 함정이 들키지 않습니다.'],
      ['target', '<b>함정 탐지</b>, <b>정밀 판별</b>, <b>대조</b>는 함정을 알아봅니다. 다른 정보 구슬은 본체만 찾습니다.'],
      ['ring', '함정은 치환할 수 없고 연막도 쓸 수 없습니다.'],
    ],
  },
  {
    key: 'trick',
    title: '속이기',
    lead: '상대의 추리를 무너뜨려라',
    lines: [
      ['swapArrows', '<b>치환</b>은 진짜로 바꾸든 바꾸는 척만 하든 상대에게 똑같이 보입니다.'],
      ['smoke', `<b>연막</b>은 ${CONFIG.SMOKE_TURNS}턴 동안 내 말 하나를 숨깁니다. 상대가 스캔해도 <b>분신으로</b> 보입니다.`],
      ['mask', `<b>위장</b>은 ${CONFIG.DISGUISE_TURNS}턴 동안 내 분신을 <b>본체처럼</b> 보이게 합니다. <b>보호막</b>은 상대에게도 보이니, 분신에 씌워 속일 수도 있습니다.`],
      ['openBook', `구슬은 모두 ${Object.keys(CARD_DEFS).length}가지입니다. <button class="link-btn" data-guide-codex>구슬 도감 보기</button>`],
    ],
  },
];

export function guideHTML() {
  const tabs = PAGES.map((p, i) => `<button class="gd-tab" data-guide="${i}"><i>${i + 1}</i><span>${p.title}</span></button>`).join('');
  const pages = PAGES.map(
    (p, i) => `<section class="gd-page" data-page="${i}">
      <div class="gd-art a-${p.key}">${ART[p.key]()}</div>
      <div class="gd-text"><h4>${p.title}</h4><p>${p.lead}</p><ul>${p.lines.map(([ic, l]) => `<li><i>${ICONS[ic]()}</i><span>${l}</span></li>`).join('')}</ul></div>
    </section>`,
  ).join('');
  const keys = [['E', '턴 종료'], ['M', '메모'], ['R', '라인 방향'], ['L', '전투 기록'], ['휠', '판 확대'], ['오른쪽 끌기', '판 기울이기'], ['Esc', '구슬 사용 취소']];
  return `<div class="guide">
    <nav class="gd-tabs">${tabs}</nav>
    <div class="gd-pages">${pages}</div>
    <div class="gd-nav">
      <button class="btn ghost" data-guide-step="-1">${ICONS.back()}<span>이전</span></button>
      <p class="gd-keys"><b>단축키</b>${keys.map(([k, t]) => `<span><kbd>${k}</kbd>${t}</span>`).join('')}</p>
      <button class="btn primary" data-guide-step="1"><span>다음</span></button>
    </div>
  </div>`;
}

/** 원판을 한 턴씩 돌린다. 보이지 않게 되면 스스로 멈춘다 */
function bindWheel(root) {
  const el = root.querySelector('.gd-spinner');
  const $ = (s) => el.querySelector(s);
  const calm = window.matchMedia('(prefers-reduced-motion: reduce)');
  let n = 0;
  let timer = 0;
  let w3 = null;
  let turn = 0; // 여는 중에 닫히면 버린다
  const box = $('.gd-wheel');
  const TEAM = { me: [0.08, 0.3, 1], foe: [1, 0.05, 0.07] };
  /** 3D 원판을 연다. 이 장을 떠나면 지운다 */
  async function open() {
    if (w3) return;
    const my = ++turn;
    box.classList.add('wait');
    const w = await createWheel3D(box, {
      orbsUrl: ORB_URL,
      visible: () => box.getClientRects().length > 0,
      light: (slot, t) => (slot ? null : [...TEAM[n % 2 ? 'foe' : 'me'], 1.5 + 0.5 * Math.sin(t / 260)]),
      onPlace: (p) => p.studs.forEach(({ x, y }, i) => {
        const b = box.querySelector(`[data-in="${SLOTS - 1 - i}"]`);
        Object.assign(b.style, { left: `${x.toFixed(1)}px`, top: `${y.toFixed(1)}px` });
      }),
      onLost: shut,
    }).catch(() => null);
    await w?.ready;
    box.classList.remove('wait');
    if (my !== turn) return w?.destroy();
    w3 = w;
    if (!w3) return;
    w3.orbs(WHEEL, 0);
    w3.lit(true);
    box.classList.add('on3d');
    draw();
  }
  function shut() {
    turn++;
    w3?.destroy();
    w3 = null;
    box.classList.remove('on3d', 'wait');
    box.querySelectorAll('.gd-in').forEach((b) => (b.style.left = b.style.top = ''));
  }
  const draw = () => {
    w3?.spin(n);
    w3?.hub(String(n + 1), '턴');
    w3?.lit(true);
    const after = (k) => WHEEL[(((-n - k) % SLOTS) + SLOTS) % SLOTS]; // k 턴 뒤 12시에 올 구슬
    const side = (k) => ((n + k) % 2 ? 'foe' : 'me');
    el.style.setProperty('--n', n);
    el.classList.toggle('foe', side(0) === 'foe');
    $('.gd-who').textContent = side(0) === 'foe' ? '상대 턴' : '내 턴';
    $('.gd-hub b').textContent = n + 1;
    $('.gd-use .gd-orb').style.cssText = orbStyle(after(0));
    $('.gd-use b').textContent = CARD_DEFS[after(0)].name;
    el.querySelectorAll('.gd-in').forEach((b) => (b.className = `gd-in ${side(+b.dataset.in)}`));
    el.querySelectorAll('[data-next]').forEach((s) => {
      s.className = side(+s.dataset.next);
      s.firstElementChild.style.cssText = orbStyle(after(+s.dataset.next));
    });
  };
  const stop = () => (clearInterval(timer), (timer = 0));
  return {
    stop: () => (stop(), shut()),
    start() {
      stop();
      n = 0;
      draw();
      open();
      if (calm.matches) return;
      timer = setInterval(() => {
        if (!el.getClientRects().length) return stop(), shut();
        n++;
        draw();
      }, 2600);
    },
  };
}

/** 탭 / 이전 / 다음 넘기기. onCodex: 구슬 도감 열기 */
export function bindGuide(root, onCodex) {
  const wheel = bindWheel(root);
  const pages = root.querySelectorAll('.gd-page');
  let cur = 0;
  const show = (i, load = true) => {
    cur = Math.max(0, Math.min(PAGES.length - 1, i));
    root.querySelectorAll('.gd-tab').forEach((t, k) => t.classList.toggle('on', k === cur));
    pages.forEach((p, k) => p.classList.toggle('on', k === cur));
    // 다음 장 그림은 미리 받아 둔다
    if (load) for (const p of [pages[cur], pages[cur + 1]]) p?.querySelectorAll('img').forEach((m) => (m.loading = 'eager'));
    root.querySelector('[data-guide-step="-1"]').disabled = cur === 0;
    root.querySelector('[data-guide-step="1"] span').textContent = cur === PAGES.length - 1 ? '처음으로' : '다음';
    if (load && PAGES[cur].key === 'wheel') wheel.start();
    else wheel.stop();
  };
  root.addEventListener('click', (e) => {
    const t = e.target.closest('[data-guide], [data-guide-step], [data-guide-codex]');
    if (!t) return;
    if (t.hasAttribute('data-guide-codex')) return onCodex && onCodex();
    if (t.hasAttribute('data-guide')) return show(+t.dataset.guide);
    const d = +t.dataset.guideStep;
    show(d > 0 && cur === PAGES.length - 1 ? 0 : cur + d);
  });
  show(0, false); // 창을 열기 전에는 그림을 받지 않는다
  return { reset: () => show(0) };
}
