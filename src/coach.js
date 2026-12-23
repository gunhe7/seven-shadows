// 단계 모드의 길잡이: 지금 눌러야 할 곳을 가리키는 금 화살촉과, 전투 기록 자리에 뜨는 할 일 판.
// 무엇을 해야 하는지는 trial.js 가 정하고, 여기서는 화면이 지금 어떤 상태인지(고른 말, 열린 창)에 맞춰 다음에 누를 곳만 찾는다.
import { asset, orbStyle } from './icons.js';
import { STAGES, moveHint, freeTip } from './trial.js';
import { getUnit } from './state.js';

const HEAD = 1.32; // 말 머리 위 높이 (칸 단위)

/** root = 앱, game = 게임 화면, board = 판 상자, b3() = 3D 판 (켜지기 전에는 null), run() = 지금 단계 */
export function createCoach({ root, game, board, b3, run, calm }) {
  const panel = game.querySelector('#coach');
  const pin = document.createElement('div');
  pin.className = 'co-pin';
  pin.hidden = true;
  pin.innerHTML = '<i class="co-ring"></i><i class="co-arrow"></i>';
  const ghost = document.createElement('div');
  ghost.className = 'drag-orb co-ghost';
  ghost.hidden = true;
  root.append(pin, ghost);
  const [ring, arrow] = pin.children;
  let now = null; // 지금 가리키는 곳 { to, from, type }
  let raf = 0;
  let beat = 0;
  let glide = null;
  let glideKey = '';

  const visible = (n) => !!n && n.getClientRects().length > 0;
  const q = (sel) => [...game.querySelectorAll(sel)].find(visible) || null;

  /** 구슬의 대상을 고르는 동안 다음에 누를 곳. p = 본보기 대상, d = 지금까지 고른 것 */
  function nextPick(p, d, u) {
    if (p.axis) return u.lineAxis === p.axis ? { cell: [p.index, 4] } : { node: q(`[data-axis=${p.axis}]`) };
    if (p.moves) {
      // 행군: 옮길 말 -> 갈 칸을 되풀이한다
      const m = p.moves.find((x) => !(d.moves || []).some((y) => y.id === x.id));
      return !m ? { node: q('[data-act=march-go]') } : d.unit === m.id ? { cell: [m.r, m.c] } : { unit: m.id };
    }
    if (p.ids) return { unit: p.ids.find((id) => !(d.ids || []).includes(id)) };
    if (p.a) return { unit: d.a === p.a ? p.b : p.a };
    if (p.r2 !== undefined) return { cell: String(d.cell || '') === String([p.r, p.c]) ? [p.r2, p.c2] : [p.r, p.c] };
    if (p.r !== undefined && (!p.unit || d.unit === p.unit)) return { cell: [p.r, p.c] };
    return { unit: p.target || p.unit };
  }

  /** 다음에 누를 곳 */
  function aim(s, u, open) {
    const st = run()?.now();
    if (!st || !open) return null;
    const w = st.want[0];
    const popup = [...root.querySelectorAll('.overlay:not(.hidden)')];
    if (popup.length) {
      // 확인 창: 안내하던 행동의 창일 때만 가리킨다
      const box = popup.length === 1 && popup[0].id === 'modal' ? popup[0] : null;
      const title = box?.querySelector('h3').textContent || '';
      if (w.type === 'execute' && title.includes('처형')) return { to: { node: box.querySelector('.btn.danger') } };
      if (w.type === 'activate' && title.includes('치환')) return { to: { node: box.querySelector('.btn.primary') } };
      return null;
    }
    switch (w.type) {
      case 'move':
        return { to: u.selected === w.unit ? { cell: moveHint(s, st) } : { unit: w.unit } };
      case 'end':
        return { to: { node: q('[data-act=end]') } };
      case 'draw':
        return { to: { node: q('.pouch-slot') } };
      case 'toss': {
        const from = q(`[data-card][data-type="${st.hint}"]`) || q('[data-card]');
        return { to: { node: q('.pouch-slot') }, from, type: from?.dataset.type };
      }
      case 'load': {
        const to = { node: q(`.slot[data-slot="${w.slot}"]`) };
        return u.pending ? { to } : { to, from: q(`[data-card][data-type="${w.card}"]`), type: w.card };
      }
      case 'execute':
        return { to: u.tool === 'execute' ? { unit: u.selected ? w.target : w.attacker } : { node: q('[data-act=execute]') } };
      case 'activate': {
        if (u.tool !== 'card' || !u.card) return { to: { node: q('[data-act=use]') } };
        return { to: nextPick(st.hint || w.params, u.card.data, u) };
      }
    }
    return null;
  }

  /** 가리킬 곳의 화면 자리: x, y = 화살촉 끝, box = 둘레 고리 */
  function spot(to, s) {
    if (to.node) {
      if (!visible(to.node)) return null;
      const r = to.node.getBoundingClientRect();
      const round = to.node.matches('.slot, .card');
      const deep = to.node.matches('.pouch-slot') ? r.height * 0.3 : 0;
      return { x: r.left + r.width / 2, y: r.top + deep - 4, box: { l: r.left, t: r.top, w: r.width, h: r.height }, round, below: r.top < 96 ? r.bottom + 4 : 0 };
    }
    const u = to.unit && getUnit(s, to.unit);
    if (to.unit && !u?.alive) return null;
    const [r, c] = to.cell || [u.r, u.c];
    const at = board.getBoundingClientRect();
    const eng = b3();
    if (!eng) return null;
    const [gx, gy] = eng.point(r, c, 0);
    const [hx, hy] = eng.point(r, c, u ? HEAD : 0.12);
    const [ex, ey] = eng.point(r, c < 8 ? c + 1 : c - 1, 0);
    const wide = Math.hypot(ex - gx, ey - gy) * 0.98;
    return { x: at.left + hx, y: at.top + hy - 4, box: { l: at.left + gx - wide / 2, t: at.top + gy - wide * 0.27, w: wide, h: wide * 0.54 }, round: true, cell: true };
  }

  /** 지금 상태에서 가리킬 곳을 다시 고른다 */
  function look() {
    now = aim(last.s, last.u, last.open);
    if (now && !now.to.node && !now.to.unit && !now.to.cell) now = null;
  }
  const put = (n, k, v) => n.style[k] !== v && (n.style[k] = v);
  let last = null;
  function place() {
    raf = last ? requestAnimationFrame(place) : 0;
    if (!last || ++beat % 2) return;
    if (beat % 8 === 0) look(); // 창이 열리고 닫힐 때는 화면을 다시 그리지 않으므로 스스로 살핀다
    const p = now && spot(now.to, last.s);
    const busy = !p || root.querySelector('#cine:not(.hidden), #cutin:not(.hidden), #turnBanner:not(.hidden)');
    if (pin.hidden !== !!busy) pin.hidden = !!busy;
    if (busy) return stopGlide();
    const flip = p.below > 0;
    pin.classList.toggle('up', flip);
    pin.classList.toggle('flat', !!p.cell);
    pin.classList.toggle('base', !!p.cell && !!now.to.unit);
    pin.classList.toggle('round', !!p.round);
    put(arrow, 'left', `${p.x.toFixed(1)}px`);
    put(arrow, 'top', `${(flip ? p.below : p.y).toFixed(1)}px`);
    put(ring, 'left', `${p.box.l.toFixed(1)}px`);
    put(ring, 'top', `${p.box.t.toFixed(1)}px`);
    put(ring, 'width', `${p.box.w.toFixed(1)}px`);
    put(ring, 'height', `${p.box.h.toFixed(1)}px`);
    if (now.from && visible(now.from) && !last.u.drag && !calm()) startGlide(p);
    else stopGlide();
  }

  // -- 끌어다 놓기 시늉: 옅은 구슬이 놓을 곳까지 미끄러진다 --
  function stopGlide() {
    glide?.cancel();
    glide = null;
    glideKey = '';
    ghost.hidden = true;
  }
  function startGlide(p) {
    const f = now.from.getBoundingClientRect();
    const [x0, y0] = [f.left + f.width / 2, f.top + f.width / 2];
    const [x1, y1] = [p.box.l + p.box.w / 2, p.box.t + p.box.h / 2];
    const k = [now.type, x0, y0, x1, y1].map((v) => (typeof v === 'number' ? Math.round(v) : v)).join();
    if (k === glideKey) return;
    glideKey = k;
    glide?.cancel();
    ghost.hidden = false;
    ghost.style.cssText = orbStyle(now.type);
    const t = (x, y) => `translate(${x}px, ${y}px)`;
    glide = ghost.animate(
      [
        { transform: t(x0, y0), opacity: 0, offset: 0 },
        { transform: t(x0, y0 - 6), opacity: 0.85, offset: 0.16, easing: 'cubic-bezier(0.5, 0, 0.3, 1)' },
        { transform: t(x1, y1), opacity: 0.85, offset: 0.74 },
        { transform: t(x1, y1), opacity: 0, offset: 0.9 },
        { transform: t(x1, y1), opacity: 0, offset: 1 },
      ],
      { duration: 2100, iterations: Infinity },
    );
  }

  // -- 할 일 판 --
  function panelHTML(s, u, r) {
    const { stage, n } = r;
    const head = `<div class="panel-head"><span class="label">단계 ${n} / ${STAGES.length}</span></div>
      <div class="co-art" style="background-image:url('${asset(stage.art)}')"><h3>${stage.name}</h3></div>
      <p class="co-goal"><b>목표</b>${stage.goal}</p>`;
    const buttons = '<div class="co-btns"><button class="co-btn" data-act="restart">처음부터</button><button class="co-btn" data-trial-list>단계 목록</button></div>';
    if (stage.free) {
      const [title, text] = freeTip(s, { step: u.setupStep });
      return `${head}<div class="co-tip"><b>${title}</b><p>${text}</p></div>${buttons}`;
    }
    const st = r.now();
    const watch = !r.done && s.current !== 0 && s.phase === 'play'; // 상대가 두는 동안에는 다음 설명을 미리 보이지 않는다
    const rows = stage.steps
      .map((x, i) => ({ ...x, i, end: stage.steps.findIndex((y, k) => k > i && !y.same) }))
      .filter((x) => !x.same)
      .map((x) => {
        const end = x.end < 0 ? stage.steps.length : x.end;
        const state = r.step >= end ? 'done' : r.step >= x.i && !watch ? 'on' : '';
        return `<li class="${state}"><i></i><span>${x.label}</span></li>`;
      });
    return `${head}<ol class="co-steps">${rows.join('')}</ol><p class="co-why ${st ? '' : 'end'}">${watch ? '상대 차례입니다. 상대가 어떻게 두는지 눈여겨보세요.' : st ? st.why : '잘했습니다!'}</p>${buttons}`;
  }

  return {
    /** 화면이 바뀔 때마다. u = ui 가 고르고 있는 것들, open = 내가 조작할 수 있는지 */
    sync(s, u, open) {
      const r = run();
      game.classList.toggle('coaching', !!r);
      game.classList.toggle('coach-free', !!r?.stage.free);
      const dim = r && s.phase === 'play' ? (r.stage.dim || []).join(' ') : '';
      if ((game.dataset.dim || '') !== dim) game.dataset.dim = dim;
      last = r ? { s, u, open } : null;
      if (!r) {
        now = null;
        pin.hidden = true;
        panel.innerHTML = panel.dataset.html = '';
        return stopGlide();
      }
      const html = panelHTML(s, u, r);
      if (panel.dataset.html !== html) panel.innerHTML = panel.dataset.html = html;
      look();
      if (!raf) raf = requestAnimationFrame(place);
    },
    /** 게임 화면을 떠날 때 */
    stop() {
      now = last = null;
      pin.hidden = true;
      stopGlide();
    },
  };
}

/** 안내 띠에 적을 한 줄 */
export const todoHTML = (st) => `<b>할 일</b><span class="co-do">${st.todo.replace(/<b>/g, '<em>').replace(/<\/b>/g, '</em>')}</span>`;

/** 단계를 깼을 때 결과 창에 넣을 내용. done = 지금까지 깬 단계 수 */
export function clearHTML(n, done) {
  const st = STAGES[n - 1];
  return `<span class="co-won"><i style="background-image:url('${asset(st.art)}')"></i><span class="co-won-t"><em>${n}단계</em><b>${st.name}</b></span></span>
    <span class="co-learned">${st.learned.map((x) => `<span>${x}</span>`).join('')}</span>${gems(done, n)}`;
}
/** 깬 단계 수를 보석으로. fresh = 이번에 박히는 자리 */
export const gems = (done, fresh = 0) => `<span class="rk-slots co-gems">${STAGES.map((_, i) => `<i class="${i < done ? 'w' : ''} ${i + 1 === fresh ? 'new' : ''}"></i>`).join('')}</span>`;
