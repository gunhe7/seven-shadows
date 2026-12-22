// 시작 로고: 게임을 켜면 어둠 속에서 SHADOWS 가 드러난 뒤 홈으로 넘어간다. 그림은 forge.js 의 intro (C++), 소리는 sound.js.
// 첫 화면이 번쩍이지 않도록 어둠(#boot)은 index.html 이 처음부터 깔아 둔다.
import { introSound, wakeMusic } from './sound.js';

const HIT = 1.55; // 로고가 드러나는 순간 (초)
const END = 4.3; // 어두워지기 시작 (초)
const wait = (ms) => new Promise((r) => setTimeout(r, ms));

/** 로고를 보여 준다. 끝나면 화면은 아직 어둡다: 뒤에서 홈을 준비한 다음 돌려받은 함수로 걷는다 */
export async function playIntro(forge) {
  const boot = document.getElementById('boot');
  if (!boot) return () => {};
  boot.classList.add('on'); // index.html 의 안전장치(스스로 걷힘)를 끈다
  let skip;
  const skipped = new Promise((r) => (skip = r));
  const key = (e) => {
    if (e.repeat || e.ctrlKey || e.altKey || e.metaKey || /^F\d|Shift|Control|Alt|Meta/.test(e.key)) return;
    e.preventDefault();
    e.stopPropagation();
    skip();
  };
  window.addEventListener('keydown', key, true);
  boot.addEventListener('pointerdown', skip);
  let hush = null;
  const sound = async () => (hush = await introSound(HIT));
  skipped.then(() => hush?.());
  try {
    if (forge && !matchMedia('(prefers-reduced-motion: reduce)').matches) await forge.intro(boot, { hit: HIT, end: END, skip: skipped, onStart: sound });
    else {
      boot.classList.add('play');
      boot.insertAdjacentHTML('beforeend', '<p class="boot-logo">SHADOWS<small>섀도우즈</small></p>'); // 금속 렌더러가 없는 기기 / 움직임 줄이기
      await Promise.race([wait(2400), skipped]);
      boot.querySelector('.boot-logo').classList.add('out');
      await wait(300);
    }
  } catch (e) {
    console.warn('intro', e);
  }
  window.removeEventListener('keydown', key, true);
  wakeMusic();
  return () => {
    boot.classList.add('off');
    setTimeout(() => boot.remove(), 700);
  };
}
