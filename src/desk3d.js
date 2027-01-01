// 테이블 위 물건들: 공용 원판, 보유 구슬 받침, 구슬 주머니. 판 엔진(board3d.js 의 캔버스)이 판과 같은 카메라로 함께 그린다.
// 누르기, 끌기, 설명 창은 HTML 단추가 그대로 맡는다. 이 파일은 단추의 상태를 엔진에 옮기고, 화면에 그려진 자리를 되돌려준다.
import { wheelKit, DIGIT, HAN } from './wheel3d.js';
import { inFonts } from './etch.js';
import { ORB_ORDER } from './orbart.js';

const HAND = 6;
const RIM = 41;
const H = { sel: 1, hover: 2, lock: 4, away: 8 };

/**
 * b3 = createBoard3D 의 결과.
 * opts: { game (#game), slots(): 원판의 칸 단추들, cards(): 보유 구슬 단추들, calm(): 움직임 줄이기, onPlace({ wheel, hand, bag }): 한 장 그릴 때마다의 화면 자리 }
 * 결과의 wheel 은 createWheel3D 와 같은 함수들을 가진다
 */
export function createDesk(b3, { game, slots, cards, calm, onPlace }) {
  const { gl, put, x, memory } = b3.gpu;
  x.desk_on();
  let alive = true;
  const kit = wheelKit({ gl, put, x, memory, alive: () => alive, touch: b3.touch, slots });

  // -- 받침과 주머니의 명패 --
  let signTex = null;
  let left = 0;
  const drawSign = () => {
    signTex = kit.texture(
      kit.engrave(1024, 256, 4, (g, put2) => {
        /** 글자 양옆의 가는 줄과 마름모 */
        const wing = (cx, cy, half, len) => {
          for (const s of [-1, 1]) {
            g.fillRect(cx + (s > 0 ? half + 22 : -half - 22 - len), cy - 1.5, len, 3);
            for (const [d, r] of [[half + 14, 9], [half + 26 + len, 6]]) {
              g.beginPath();
              g.moveTo(cx + s * d, cy - r);
              g.lineTo(cx + s * d + r, cy);
              g.lineTo(cx + s * d, cy + r);
              g.lineTo(cx + s * d - r, cy);
              g.fill();
            }
          }
        };
        put2('보유 구슬', `800 84px ${HAN}`, 512, 64);
        wing(512, 66, 190, 170);
        put2('구슬 주머니', `800 74px ${HAN}`, 292, 192, 440);
        g.fillRect(540, 152, 3, 80);
        put2(String(left), `900 92px ${DIGIT}`, 622, 190, 120);
        put2('개', `800 58px ${HAN}`, 712, 196);
      }),
      signTex,
    );
    x.wh_textures(0, 0, 0, 0, 0, put(signTex));
  };
  inFonts(kit.fonts, () => alive && drawSign());

  // -- 화면 자리 --
  let P = null; // { wheel, hand: [{ x, y, r }], bag: { box, mouth, sign, rim } } (창의 px)
  function readPlaces() {
    const { cw: w, ch: h } = b3.size();
    if (!w) return;
    const f = new Float32Array(memory(), x.desk_places(), HAND * 3 + 12 + RIM * 2);
    const o = HAND * 3;
    const rect = (i) => ({ x: f[i] * w, y: f[i + 1] * h, w: (f[i + 2] - f[i]) * w, h: (f[i + 3] - f[i + 1]) * h });
    P = {
      wheel: kit.places(w, h),
      hand: Array.from({ length: HAND }, (_, i) => ({ x: f[i * 3] * w, y: f[i * 3 + 1] * h, r: f[i * 3 + 2] * w })),
      bag: { box: rect(o), mouth: [f[o + 4] * w, f[o + 5] * h], orb: f[o + 6] * w, sign: rect(o + 7), rim: Array.from({ length: RIM }, (_, i) => [f[o + 12 + i * 2] * w, f[o + 13 + i * 2] * h]) },
    };
    onPlace(P);
  }

  // -- 단추의 상태를 옮긴다 --
  const ids = new Map(); // 구슬 uid -> 엔진에 넘길 번호
  let seen = '';
  function readHand() {
    const list = [...cards()].slice(0, HAND);
    const key = list.map((c) => `${c.dataset.card}:${c.dataset.type}`).join();
    if (key !== seen) {
      x.desk_hand_begin();
      list.forEach((c, i) => {
        if (!ids.has(c.dataset.card)) ids.set(c.dataset.card, ids.size + 1);
        x.desk_hand(i, ids.get(c.dataset.card), ORB_ORDER.indexOf(c.dataset.type), !seen || calm() ? 1 : 0);
      });
      seen = key || ' ';
      b3.touch();
    }
    list.forEach((c, i) => {
      const cl = c.classList;
      const away = cl.contains('arriving') || cl.contains('dragging');
      x.desk_mark(i, (cl.contains('selected') ? H.sel : 0) | (!away && (c.matches(':hover') || c.matches(':focus-visible')) ? H.hover : 0) | (cl.contains('locked') ? H.lock : 0) | (away ? H.away : 0));
    });
  }
  const pose = { open: 0, press: 0, glow: 0, hi: 0 };
  let dims = '';
  function readDim() {
    const d = game.dataset.dim || '';
    if (d === dims) return;
    dims = d;
    const has = (k) => d.split(' ').includes(k);
    x.desk_dim(has('dock') ? 0.32 : 1, has('dock') || has('tray') ? 0.32 : 1, has('dock') || has('pouch') ? 0.32 : 1);
    b3.touch();
  }
  b3.hook({
    before(t) {
      if (kit.lights(t)) b3.touch();
      readHand();
      readDim();
      x.desk_bag(pose.open, pose.press, pose.glow, left, pose.hi);
    },
    after: readPlaces,
  });

  const wheel = { ...kit.api, canvas: b3.canvas, raw: x, places: () => P?.wheel, bench: b3.bench };
  return {
    wheel,
    places: () => P,
    readPlaces,
    /** 주머니에 남은 구슬 수를 명패에 새긴다 */
    count(n) {
      if (n === left) return;
      left = n;
      drawSign();
    },
    /** 주머니의 모습. open = 벌어진 정도, press = 눌린 정도, glow = 안에서 새는 빛, hi = 바닥의 빛 */
    bag(p) {
      Object.assign(pose, p);
      b3.touch();
    },
    destroy() {
      alive = false;
      b3.hook(null);
    },
  };
}
