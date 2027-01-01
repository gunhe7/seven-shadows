// 시작 로고: 게임을 켜면 안개 속에서 돌기둥 SHADOW 가 드러난 뒤 홈으로 넘어간다. 그림은 forge.js 의 intro (cpp/dawn.hpp), 소리는 sound.js.
// 첫 화면이 번쩍이지 않도록 어둠(#boot)은 index.html 이 처음부터 깔아 둔다.
import { asset } from './icons.js';
import { introSound, loadIntro, wakeMusic } from './sound.js';

// 시작 음악(assets/intro.m4a)의 흐름에 맞춘 시각 (초). 음악을 바꾸면 여기와 cpp/dawn.hpp 의 LOUD 를 다시 잰다
const HIT = 1.67; // 음악이 터진다: 글자 뒤를 지나온 빛이 O 의 눈에서 터진다
const SWELL = 4.2; // 음악이 다시 차오른다: 빛이 한 번 더 밝아졌다가 눈을 감듯 꺼진다
const END = 5.0; // 어두워지기 시작. 남은 울림은 홈이 열리는 동안 사라진다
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
  let gone = false;
  const sound = async () => {
    hush = await introSound();
    if (gone) hush?.(); // 소리를 준비하는 사이에 건너뛰었다
  };
  skipped.then(() => ((gone = true), hush?.()));
  await Promise.race([loadIntro(), wait(1500), skipped]); // 음악이 먼저 와 있어야 터지는 순간이 맞는다
  try {
    const still = matchMedia('(prefers-reduced-motion: reduce)').matches; // 움직임 줄이기: 같은 장면을 멈춘 채 보여 준다
    if (forge) await forge.intro(boot, { hit: HIT, swell: SWELL, end: still ? 2.4 : END, still, skip: skipped, onStart: sound });
    else {
      boot.classList.add('play');
      boot.insertAdjacentHTML('beforeend', `<img class="boot-logo" src="${asset('intro-still.webp')}" alt="SHADOW">`); // 그래픽 장치를 쓸 수 없는 기기: 같은 장면의 정지 그림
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
