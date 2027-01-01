// 3D 물건에 새길 글자 그림. R = 또렷한 글자, G = 번진 글자(높이)
// 점을 꺼내 하나씩 옮기지 않고 그림판끼리 겹쳐 만든다 (점을 꺼내면 그때마다 화면이 멈칫한다)
const page = (width, height, how) => Object.assign(document.createElement('canvas'), { width, height }).getContext('2d', how);

/** w x h 그림판에 draw(g) 로 흰 글자를 그리면, 그것과 blur 만큼 번진 것을 겹친 그림판을 돌려준다 */
export function etch(w, h, blur, draw) {
  const sharp = page(w, h);
  Object.assign(sharp, { fillStyle: '#fff', textAlign: 'center', textBaseline: 'alphabetic' });
  draw(sharp);
  sharp.setTransform(1, 0, 0, 1, 0, 0);
  const soft = page(w, h);
  soft.filter = `blur(${blur}px)`;
  soft.drawImage(sharp.canvas, 0, 0);
  soft.filter = 'none';
  const out = page(w, h, { alpha: false }); // 빈 곳은 검다
  out.globalCompositeOperation = 'lighter';
  for (const [g, tint] of [[sharp, '#f00'], [soft, '#0f0']]) {
    g.globalCompositeOperation = 'source-in';
    g.fillStyle = tint;
    g.fillRect(0, 0, w, h);
    out.drawImage(g.canvas, 0, 0);
  }
  return out.canvas;
}

/** 바로 새기고, 글꼴이 아직 안 왔으면 온 뒤에 한 번 더 새긴다. fonts = [[글꼴, 글자들], ...] */
export function inFonts(fonts, draw) {
  draw();
  if (import.meta.env.NATIVE || fonts.every(([f, t]) => document.fonts.check(f, t))) return;
  Promise.all(fonts.map(([f, t]) => document.fonts.load(f, t))).then(draw, () => {});
}

/** 긴 준비를 여러 장면에 나누어 하려고 한 번 쉰다 */
export const breathe = () => new Promise((r) => setTimeout(r, 0));