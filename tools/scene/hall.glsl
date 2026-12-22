// 달의 성소: 고딕 회랑 끝으로 큰 달이 뜨고, 단 위에 일곱 구슬 원판이 떠 있다. 양쪽에는 파랑 / 빨강 그림자 기사.
// 그 둘레에 말없이 선 그림자 열: 두 기사와 합쳐 열둘. 눈은 굽지 않는다 (게임에서 하나씩 뜨고 감는다)
// WHEEL: 0 = 원판을 뺀 회랑, 1 = 원판만, 2 = 모두. 원판은 게임에서 따로 돌린다
// 재질: 1 돌, 2 바닥, 3 금, 4 겉망토, 5 어둠, 6 눈 / 룬, 7 강철, 8 구슬, 9 색유리, 10 초, 11 불꽃, 12 깃발, 13 속옷, 14 가운데 별
const float B = 4.6, PX = 5.2, ZE = 20.7;
const vec3 RING = vec3(0., 4.25, 12.7);
const vec3 KN = vec3(3.35, .42, 9.6);
const vec2 DAIS = vec2(0., 12.7);
vec3 orbCol(float i) {
  return i < .5 ? vec3(.62, .16, 1.) : i < 1.5 ? vec3(.12, .42, 1.) : i < 2.5 ? vec3(.05, .78, .80) : i < 3.5 ? vec3(.16, .85, .30) : i < 4.5 ? vec3(1., .62, .10) : i < 5.5 ? vec3(1., .30, .08) : vec3(1., .06, .12);
}
vec3 orbPos(float i) { float a = i * 2. * PI / 7.; return RING + vec3(sin(a), cos(a), 0.) * 1.62; }
float candleH(float i) { return .16 + .42 * h11(i * 7.31 + 2.); }
const float NC = 30.;
vec3 candlePos(float i) { float a = (i + .5) * 2. * PI / NC, r = 3.30 + .16 * (h11(i * 3.7) - .5); return vec3(DAIS.x + sin(a) * r, .17, DAIS.y + cos(a) * r); }

float ringObj(vec3 p) {
  vec3 q = p - RING; float r = length(q.xy);
  float bb = length(vec2(max(r - 2.5, 0.), q.z)) - .35;
  if (bb > .6) return bb;
  float d = 1e3, a = atan(q.x, q.y);
  // 바깥 테: 사다리꼴 단면에 눈금을 새긴 금 고리
  float tick = .007 * smoothstep(.80, .92, abs(sin(a * 49.)));
  U(d, box2(vec2(r - 1.98, q.z), vec2(.085, .075)) - .018 + tick, 3);
  U(d, length(vec2(r - 2.10, q.z)) - .032, 3);
  U(d, length(vec2(r - 1.86, q.z)) - .026, 3);
  U(d, box2(vec2(r - .74, q.z), vec2(.045, .055)) - .012, 3);
  // 일곱 갈래 살과 구슬
  float k = round(a / (2. * PI / 7.)), b = a - k * 2. * PI / 7.; vec2 l = vec2(sin(b), cos(b)) * r;
  U(d, max(box(vec3(l.x, l.y - 1.05, q.z), vec3(.022 + .03 * smoothstep(1.0, .8, l.y), .30, .03)) - .008, 0. - l.y), 3);
  U(d, length(vec2(length(l - vec2(0., 1.62)) - .315, q.z)) - .034, 3);
  U(d, length(vec3(l.x, l.y - 1.62, q.z)) - .275, 8, mod(k + 7., 7.));
  // 네 방향 큰 별 + 대각선 작은 별
  vec2 u = abs(q.xy); u = u.x > u.y ? u.yx : u;                       // u.y 가 긴 축
  float sp = max(dot(vec3(u.x, u.y, abs(q.z)), normalize(vec3(1., .13, 1.35))) - .062 * 2.2 * .5, 0. - u.y);
  U(d, max(sp, u.y - 2.75) * .9, 3);
  vec2 v = abs(rot(PI / 4.) * q.xy); v = v.x > v.y ? v.yx : v;
  U(d, (dot(vec3(v.x, v.y, abs(q.z)), normalize(vec3(1., .22, 1.6))) - .085) * .9, 3);
  U(d, length(q) - .20, 14);
  return d;
}

/** 선 자리 (오른쪽 절반. 왼쪽은 거울): 단 뒤에 넷, 옆 회랑에 하나. src/hall.js 의 SHADES 와 같아야 눈이 맞는다 */
const vec3 SH[5] = vec3[5](vec3(.64, .02, 17.3), vec3(1.80, .06, 16.9), vec3(2.92, .0, 16.3), vec3(3.98, .04, 15.4), vec3(5.05, .0, 9.25));
void shades(vec3 q, inout float d) {
  int k = 0; float best = 1e9;
  for (int i = 0; i < 5; i++) { float e = length(q.xz - SH[i].xz); if (e < best) best = e, k = i; }
  float s = .78 + SH[k].y; vec3 p = (q - vec3(SH[k].x, 0., SH[k].z)) / s;
  p.xz = rot(k < 4 ? .0 : -.35) * p.xz; p = vec3(abs(p.x), p.y, -p.z);
  float bb = box(p - vec3(0., 2.1, 0.), vec3(.85, 2.2, .85));
  if (bb > .4) { U(d, bb * s, 15); return; }
  float e = 1e3, a = atan(p.x, p.z), y = p.y, kk = clamp(y / 3.1, 0., 1.);
  float r = mix(.80, .36, pow(kk, .72)) + (1. - kk) * (.045 * sin(a * 9. + sin(y * 1.2 + float(k))) + .02 * sin(a * 21. + y));
  U(e, max((length(p.xz * vec2(1., 1.1)) - r) * .66, max(-y, y - 3.15)), 15);
  float lo = 2.12 - .16 * smoothstep(.6, 0., abs(a)), m = clamp((y - lo) / (3.3 - lo), 0., 1.), rr = mix(.76, .30, pow(m, 1.5)) + (1. - m) * .024 * sin(a * 13.), sh = length(p.xz * vec2(1., 1.12)) - rr;
  U(e, max(max(sh, -(sh + .05)), max(lo - y, y - 3.3)) * .66, 15);
  U(e, max(length(vec2(sh + .004, y - lo - .02)) - .022, -1.) * .62, 3);
  hoodOnly(p, e);
  if (gM == 4) gM = 15; if (gM == 6) gM = 5;
  d = min(d, e * s);
}

float map(vec3 p) {
  gM = 2; gI = 0.;
  if (WHEEL == 1) return ringObj(p);
  float d = p.y + .003;
  vec3 q = vec3(abs(p.x), p.yz);
  float zp = p.z - 2.3; zp -= B * clamp(round(zp / B), -1., 4.);     // 기둥까지
  float zc = p.z - B * clamp(round(p.z / B), -1., 4.);               // 칸 가운데까지
  // -- 기둥 다발
  vec2 c = vec2(q.x - PX, zp);
  float cr = length(c);
  if (cr < 1.6) {
    float a = atan(c.y, c.x); a -= round(a / (PI / 4.)) * PI / 4.;
    vec2 s = vec2(cos(a), sin(a)) * cr;
    float fl = .30 * smoothstep(4.90, 5.42, p.y) * smoothstep(5.60, 5.50, p.y);
    float ring = .050 * (smoothstep(.075, .045, abs(p.y - 2.75)) + smoothstep(.06, .035, abs(p.y - 4.86)));
    float col = min(cr - .38 - fl, length(s - vec2(.43 + fl * .9, 0.)) - .098 - ring - fl * .14);
    col -= fl * .10 * sin(a * 16.) * sin(p.y * 20.);
    U(d, max(col, p.y - 5.56) * .85, 1);
    float oc = max(max(abs(c.x), abs(c.y)), (abs(c.x) + abs(c.y)) * .7071);
    U(d, max(oc - .74, p.y - .34) - .02, 1);
    U(d, max(oc - .66, abs(p.y - 5.60) - .06) - .015, 1);
    U(d, length(vec2(cr - .60, p.y - .42)) - .085, 1);
    U(d, length(vec2(cr - .56, p.y - .58)) - .055, 1);
    // 천장까지 오르는 앞쪽 가는 기둥
    U(d, max(min(length(c + vec2(.44, 0.)) - .105, length(vec2(c.x + .36, abs(c.y) - .17)) - .070), abs(p.y - 6.6) - 1.1), 1);
    U(d, max(length(c + vec2(.42, 0.)) - .18 - .10 * smoothstep(7.2, 7.6, p.y), abs(p.y - 7.52) - .16), 1);
  } else U(d, cr - 1.1, 1);
  // -- 옆 아치 벽
  float ao = arch(vec2(zc, p.y), 1.86, 5.62, 2.55), wx = abs(q.x - PX);
  if (p.y > 4.6) {
    float hi = 5.62 - p.y;
    U(d, max(max(wx - .32, -ao), max(hi, p.y - 9.)), 1);
    U(d, max(length(vec2(ao, wx - .32)) - .085, hi), 1);
    U(d, max(length(vec2(ao - .20, wx - .34)) - .055, hi), 1);
    // -- 천장: 두 방향 뾰족 굴이 만나는 교차 궁륭
    float dx = arch(vec2(q.x, p.y), 4.84, 7.5, 6.2), dz = arch(vec2(zc, p.y), 2.24, 10.3, 2.9), sp = min(dx, dz);
    float so = max(-sp, 7.5 - p.y); so = max(so, -max(ao, wx - 1.));
    U(d, so * .92, 1);
    U(d, max(length(vec2(dx + .05, zp)) - .16, 7.5 - p.y), 1);
    U(d, max(length(vec2(dx + .20, zp)) - .065, 7.5 - p.y), 1);
    U(d, max(length(vec2((dx - dz) * .55, sp + .05)) - .10, 7.6 - p.y) * .85, 1);
    // 높은 창
    float gl = max(max(abs(q.x - PX - .42) - .02, dz + .30), 5.05 - p.y);
    U(d, max(abs(p.y - 5.04) - .10, abs(q.x - PX - .38) - .16) - .02, 1);
    U(d, gl, 9);
    float mu = min(min(abs(zc), abs(abs(zc) - .95)) - .045, abs(length(vec2(zc, p.y - 11.6)) - .62) - .05);
    U(d, max(max(mu, dz + .25), abs(q.x - PX - .36) - .08), 1);
    U(d, max(abs(dz + .28) - .06, abs(q.x - PX - .34) - .12), 1);
  } else U(d, 4.86 - p.y, 1);
  // -- 옆 복도 바깥벽과 긴 창
  float lo = arch(vec2(zc, p.y), 1.05, 3.4, 1.6);
  U(d, max(9. - q.x, -max(lo, q.x - 9.5)), 1);
  U(d, length(vec2(lo - .06, q.x - 9.)) - .10, 1);
  U(d, max(abs(q.x - 9.34) - .02, lo), 9, 1.);
  U(d, max(min(abs(zc) - .045, abs(p.y - 3.3) - .04), max(lo, abs(q.x - 9.28) - .07)), 1);
  // -- 끝벽의 큰 아치와 레이스 장식
  float eo = arch(p.xy, 4.56, 6.2, 5.9), ez = p.z - ZE;
  U(d, max(max(abs(ez) - .42, -eo), q.x - 9.), 1);
  U(d, length(vec2(eo - .02, ez + .42)) - .13, 1);
  U(d, length(vec2(eo - .30, ez + .42)) - .075, 1);
  U(d, length(vec2(eo + .56, ez)) - .060, 1);
  if (abs(ez) < 1. && p.y > 1.) {
    float an = p.y < 6.2 ? (p.y - 6.2) / 5.4 : atan(p.y - 6.2, q.x + 5.9 - 4.56), se = .108; float si = (an - se * floor(an / se) - se * .5) * 5.4;
    U(d, max(length(vec2(abs(length(vec2(si, eo + .30)) - .25), ez)) - .036, 1.2 - p.y), 1);
  }
  d = max(d, p.z - ZE - .45);   // 끝벽 너머는 하늘만
  // -- 단
  float dr = length(p.xz - DAIS);
  for (int i = 0; i < 3; i++) { float fi = float(i); vec2 w = vec2(dr - 3.50 + fi * .52, p.y - .17 * (fi + 1.)); U(d, min(max(w.x + .02, w.y + .02), 0.) + length(max(w + .02, 0.)) - .02, 2, 1. + fi); }
  // -- 초
  float cb = abs(dr - 3.30) - .3;
  if (cb < .4 && p.y < 1.4) {
    float a = atan(p.x - DAIS.x, p.z - DAIS.y), i = floor(a / (2. * PI / NC)); i = mod(i + NC, NC);
    vec3 e = p - candlePos(i); float h = candleH(i), er = length(e.xz);
    U(d, max(er - .062 - .012 * noise(vec3(e.xz * 30., e.y * 9.)), max(-e.y, e.y - h + .02 * (1. - er / .06))) * .8, 10, i);
    U(d, ell(e - vec3(0., h + .085, 0.), vec3(.020, .062, .020)), 11, i);
  } else U(d, max(cb - .1, p.y - 1.1), 10);
  // -- 깃발: 기둥 앞에 걸린 천
  vec3 f = vec3(q.x - 4.18, p.y, zp + .62);
  float fb = max(box(f - vec3(0., 3.7, 0.), vec3(.6, 1.6, .16)), 2.3 - abs(p.z - 11.5));   // 기사 뒤 기둥에는 걸지 않는다
  if (fb < .3) {
    float wa = .035 * sin(f.x * 7. + p.y * .8) + .03 * sin(p.y * 2.3 + f.x * 3.), by = 2.35 + abs(f.x) * .85;
    U(d, max(max(abs(f.z + wa) - .010, abs(f.x) - .46), max(by - p.y, p.y - 5.02)) * .8, 12, p.x > 0. ? 1. : 0.);
    U(d, cap(f, vec3(-.60, 5.06, 0.), vec3(.60, 5.06, 0.), .030, .030), 3);
    U(d, octa(f - vec3(-.64, 5.06, 0.), vec3(.075, .075, .075)), 3);
  } else U(d, fb, 12);
  // -- 기사와 받침돌
  vec3 n = vec3(q.x, p.yz) - KN; n.xz = rot(-.22) * n.xz;
  float oc = max(max(abs(n.x), abs(n.z)), (abs(n.x) + abs(n.z)) * .7071);
  U(d, max(oc - 1.08, n.y + .16) - .015, 1); U(d, max(oc - .98, n.y) - .015, 1);
  { float kd = 1e3; float bx = n.x; vec3 kn = vec3(abs(bx), n.y, -n.z); int keep = gM; float ki = gI; gM = 0; kd = knight(kn, .5); if (kd < d) { d = kd; if (gM == 0) gM = 4; if (gM != 6 || gI != 2.) gI = p.x > 0. ? 1. : 0.; else gI = p.x > 0. ? 3. : 2.; } else { gM = keep; gI = ki; } }
  { int keep = gM; float ki = gI, was = d; shades(q, d); if (d >= was) { gM = keep; gI = ki; } }
  if (WHEEL == 2) { int keep = gM; float ki = gI; float rd = ringObj(p); if (rd < d) d = rd; else { gM = keep; gI = ki; } }
  return d;
}

// 육각 바닥돌: xy = 칸 번호, z = 모서리까지 거리
vec3 hexCell(vec2 p) {
  const vec2 s = vec2(1., 1.7320508); vec4 hc = floor(vec4(p, p - vec2(.5, .8660254)) / s.xyxy) + .5, h = vec4(p - hc.xy * s, p - (hc.zw + .5) * s);
  bool k = dot(h.xy, h.xy) < dot(h.zw, h.zw); vec2 l = abs(k ? h.xy : h.zw);
  return vec3(k ? hc.xy : hc.zw + .5, .5 - max(dot(l, s * .5), l.x));
}
float star4(vec2 p, float R) { p = abs(p); p = p.x > p.y ? p.yx : p; return dot(p, normalize(vec2(1., .16))) - R * .158; }

Mat material(vec3 p, vec3 n, int m, float i) {
  Mat r = Mat(vec3(.2), .7, 0., vec3(0.), 0., 0., vec3(8.));
  const vec3 GOLD = vec3(1., .68, .30);
  float side = i > .5 && i != 2. ? 1. : 0.;
  vec3 team = side > .5 ? vec3(1., .045, .04) : vec3(.05, .20, 1.);
  if (m == 1) {
    // 돌벽: 쌓은 블록마다 색이 조금씩 다르고, 이음매는 어둡다
    vec3 w = p; float hor = abs(n.x) > abs(n.z) ? w.z : w.x, row = floor(w.y / .52), cx = hor / 1.05 + .5 * mod(row, 2.);
    float id = h21(vec2(floor(cx) + 17.3 * floor(hor * .01), row)), ny = fract(w.y / .52), nx = fract(cx);
    float seam = min(min(ny, 1. - ny) * .52, min(nx, 1. - nx) * 1.05), s = smoothstep(.0, .016, seam);
    if (abs(n.y) > .7) s = 1.;
    float g = fbm(p * 2.7), v = fbm(p * vec3(9., 2.2, 9.) + 4.);
    r.alb = mix(vec3(.105, .098, .132), vec3(.27, .245, .30), g) * (.62 + .7 * id) * mix(.18, 1., s) * (.55 + .75 * v);
    r.rough = .70 - .28 * g; r.bump = .017; r.seed = vec3(13.);
  } else if (m == 2) {
    // 바닥: 검은 대리석 육각돌, 금으로 메운 줄
    float dr = length(p.xz - DAIS);
    vec3 h = hexCell(p.xz * .92 + vec2(0., .1)); float id = h21(h.xy), v = fbm(vec3(p.xz * 1.6, id * 9.)), ve = 1. - smoothstep(.0, .035, abs(fbm(vec3(p.xz * 1.1 + id * 7., 3.)) - .5));
    r.alb = mix(vec3(.020, .016, .036), vec3(.075, .060, .115), v) * (.6 + .8 * id) + vec3(.16, .10, .30) * ve * .35;
    r.rough = .10 + .16 * v + .08 * id; r.bump = .0009; r.seed = vec3(5.);
    float gr = 1. - smoothstep(.010, .020, h.z), gold = 0.;
    if (i < .5) {
      gold = max(gold, 1. - smoothstep(.018, .026, abs(dr - 3.86))); gold = max(gold, 1. - smoothstep(.010, .018, abs(dr - 4.06)));
      gold = max(gold, 1. - smoothstep(.022, .030, abs(dr - 5.6))); gold = max(gold, 1. - smoothstep(.010, .018, abs(dr - 5.9)));
      float a = atan(p.x - DAIS.x, p.z - DAIS.y), k = round(a / (PI / 12.)); vec2 l = vec2(sin(a - k * PI / 12.), cos(a - k * PI / 12.)) * dr - vec2(0., 5.75);
      gold = max(gold, step(star4(l.yx, .11), 0.));
      float big = star4(p.xz - vec2(0., 5.6), 2.1); gold = max(gold, smoothstep(.02, .0, abs(big)) * step(p.z, 6.95)); gold = max(gold, step(star4(p.xz - vec2(0., 5.6), 1.15), 0.) * step(p.z, 6.95));
      gold = max(gold, gr * .85 * smoothstep(9., 5., dr));
    } else gold = 1. - smoothstep(.030, .038, abs(dr - 3.42 + (i - 1.) * .52));
    if (i > .5 && n.y < .6) gold = smoothstep(.02, .035, .055 - abs(fract(p.y / .17) - .5) * .17 * .9) * .0;
    r.alb = mix(mix(r.alb, r.alb * .2, gr), GOLD * (.72 + .3 * v), gold); r.metal = gold; r.rough = mix(r.rough, .24 + .2 * v, max(gold, gr));
  } else if (m == 3) { float g = fbm(p * 21.); r.alb = GOLD * mix(vec3(.62, .52, .46), vec3(1.), smoothstep(.25, .6, g)); r.metal = 1.; r.rough = .20 + .30 * g; r.bump = .0016; r.seed = vec3(26.); }
  else if (m == 4) {
    float a = p.y * 3., g = fbm(p * 3.1), w = sin(p.x * 420.) * sin(p.y * 420.);
    r.alb = mix(side > .5 ? vec3(.075, .008, .014) : vec3(.012, .018, .080), side > .5 ? vec3(.34, .024, .034) : vec3(.040, .070, .30), g) * (.8 + .12 * w); r.rough = .62 + .16 * g; r.bump = .006; r.seed = vec3(7., 5., 7.);
  } else if (m == 5) { r.alb = vec3(.0015); r.rough = 1.; }
  else if (m == 6) { r.alb = team * .3; r.rough = .08; float b = i > 1.5 ? 1. : 0.; team = i == 3. || i == 1. ? vec3(1., .10, .06) : vec3(.14, .42, 1.); r.emit = uE[1] * team * (b > .5 ? 5.5 * smoothstep(-.35, .3, sin(p.y * 38.) * sin(p.y * 17. + 1.)) + .7 : 7.); }
  else if (m == 7) { float g = fbm(p * vec3(30., 4., 30.)); r.alb = mix(vec3(.42, .43, .50), vec3(.70, .71, .78), g); r.metal = 1.; r.rough = .16 + .24 * g; }
  else if (m == 8) { vec3 c = orbCol(i), l = p - orbPos(i); float s = fbm(l * 6. + i * 11.), f = pow(1. - abs(n.z), 1.5); r.alb = c * .25; r.rough = .04; r.coat = 1.; r.emit = uE[2] * c * c * (.30 + 2.6 * smoothstep(.40, .72, s) * s + .9 * f) + uE[2] * c * .10; }
  else if (m == 9) {
    // 색유리: 마름모 조각마다 보라 / 남색 / 금빛
    vec2 u = i > .5 ? p.zy * vec2(3.1, 2.3) : p.zy * vec2(2.2, 1.7); vec2 g = vec2(u.x + u.y, u.x - u.y) * .7; vec2 id = floor(g), l = fract(g); float h = h21(id + 3.), lead = step(.06, min(min(l.x, l.y), min(1. - l.x, 1. - l.y)));
    vec3 c = h < .45 ? vec3(.26, .10, .95) : h < .78 ? vec3(.10, .16, .85) : h < .92 ? vec3(.62, .18, .95) : vec3(1., .60, .20);
    r.alb = vec3(.02); r.rough = .15; r.emit = uE[0] * c * lead * (i > .5 ? .85 : 1.15) * (.45 + .9 * h21(id + 9.));
  } else if (m == 10) { r.alb = vec3(.80, .70, .54); r.rough = .5; r.emit = uE[4] * vec3(1., .34, .08) * .8 * smoothstep(-.16, .0, p.y - .17 - candleH(i)); }
  else if (m == 11) r.emit = uE[4] * vec3(1., .46, .13) * 15.;
  else if (m == 12) {
    vec2 u = vec2(abs(p.x) - 4.18, p.y); float e = min(.46 - abs(u.x), (p.y - 2.35 - abs(u.x) * .85) * .76), g = fbm(p * 5.);
    r.alb = (i > .5 ? vec3(.30, .022, .05) : vec3(.050, .040, .32)) * (.5 + .9 * g); r.rough = .8; r.bump = .004; r.seed = vec3(9.);
    float gl = max(smoothstep(.022, .030, e) * smoothstep(.075, .067, e), step(star4(u - vec2(0., 3.75), .34), 0.)); gl = max(gl, smoothstep(.016, .010, abs(length(u - vec2(0., 3.75)) - .22)));
    r.alb = mix(r.alb, GOLD * .85, gl); r.metal = gl; r.rough = mix(r.rough, .35, gl);
  } else if (m == 15) { float g = fbm(p * 3.4); r.alb = mix(vec3(.008, .006, .015), vec3(.034, .027, .060), g); r.rough = .52 + .2 * g; r.bump = .008; r.seed = vec3(8., 4., 8.); }
  else if (m == 13) { float g = fbm(p * 6.); r.alb = vec3(.030, .024, .046) * (.6 + g); r.rough = .7; r.bump = .005; r.seed = vec3(9.); }
  else if (m == 14) r.emit = uE[3] * vec3(1., .82, .55) * 16.;
  return r;
}

const vec2 MOON = vec2(0., .238);
const float MR = .135;
vec3 sky(vec3 rd, bool direct) {
  // 원판만 구울 때: 돌려도 어색하지 않게, 축을 둘러 고르게 비추는 둥근 빛
  if (WHEEL == 1) { float l = length(rd.xy); return uL[7] * (rd.z > 0. ? vec3(.02, .015, .04) : vec3(1., .80, .56) * (1.5 * smoothstep(.30, .55, l) * smoothstep(.98, .70, l) + .10) + vec3(.10, .08, .26) * smoothstep(.8, 1., l)); }
  if (rd.z < .05) return vec3(.018, .013, .048) * uL[7];
  vec2 u = rd.xy / rd.z; vec3 c = mix(vec3(.040, .024, .135), vec3(.006, .006, .034), smoothstep(-.02, .40, u.y));
  float r = length(u - MOON) / MR;
  float cl = fbm(vec3(u * vec2(5., 13.), 2.)), cl2 = fbm(vec3(u * vec2(11., 26.), 8.));
  c += vec3(.42, .38, 1.) * (.34 * exp(-max(r - .95, 0.) * 3.4) + .035 / (1. + r * r));
  c += vec3(.50, .36, .95) * smoothstep(.45, .85, cl * .7 + cl2 * .35) * (.03 + .42 * exp(-r * .9));
  if (r < 1.) {
    vec3 s = vec3((u - MOON) / MR, sqrt(max(0., 1. - r * r))); float mr = fbm(s * 2.1 + 3.), cr = fbm(s * 6.5 + 9.);
    float v = mix(.46, 1.12, smoothstep(.36, .62, mr)) * (.80 + .40 * cr) * mix(.72, 1., s.z);
    c = mix(c, vec3(.86, .82, 1.22) * v * 1.25, smoothstep(1., .985, r)) ;
    c = mix(c, vec3(.34, .24, .62), .45 * smoothstep(.55, .8, cl2 * .5 + cl * .55));
  }
  // 성: 멀수록 옅은 첨탑 두 겹
  for (int l = 0; l < 2; l++) {
    float fl = float(l), sc = l == 0 ? 15. : 9.5, x = u.x * sc + 40. + fl * 3.7, i = floor(x), top = -.01, f = 0.;
    for (int k = -1; k <= 1; k++) {
      float id = i + float(k), h = h11(id * 3.1 + fl * 9.), w = .20 + .22 * h11(id * 1.7 + 5.), cx = id + .5 + .3 * (h11(id * 5.3) - .5), e = abs(x - cx) / w;
      float ce = exp(-pow((cx - 40. - fl * 3.7) / sc / .27, 2.)), hh = (.045 + .115 * h * h + .080 * ce) * (l == 0 ? 1.12 : .72);
      if (e < 1.) f = max(f, hh * .72 + .035 * step(.8, e) * 0.); if (e < 1.18) f = max(f, hh * .72 + (1. - e / 1.18) * w / sc * 3.1);
      f = max(f, .040 + .012 * fl * 0. + .006 * step(.5, fract(x * 3.)));
    }
    float a = smoothstep(.0012, -.0012, u.y - f);
    vec3 cc = l == 0 ? vec3(.034, .024, .110) : vec3(.007, .005, .026); cc = mix(cc, vec3(.050, .032, .16), smoothstep(.08, -.03, u.y) * .6);
    vec2 g = vec2(u.x * 210., u.y * 105.), gi = floor(g), gf = fract(g) - .5; float wn = step(.93, h21(gi + fl * 31.)) * step(abs(gf.x), .22) * step(abs(gf.y), .30);
    cc += vec3(1., .56, .20) * wn * 1.5 * step(u.y, f - .012) * step(.034, u.y);
    c = mix(c, cc, a);
  }
  return (direct ? c : min(c, vec3(.7))) * uL[7];
}

vec3 pickLight(vec3 p, out vec3 L, out float dist) {
  vec4 r = rnd4(), s = rnd4();
  float ph = 6.2832 * s.x, z = 1. - 2. * s.y, q = sqrt(max(0., 1. - z * z)); vec3 sp = vec3(q * cos(ph), z, q * sin(ph));
  vec3 at, I; float rad, pr;
  if (r.x < .34) { // 달: 아치 너머에서 드는 넓은 빛
    vec2 k = sqrt(s.y) * MR * .9 * vec2(cos(ph), sin(ph)); L = normalize(vec3(MOON + k + vec2(0., .10), 1.)); dist = 40.; return vec3(.74, .66, 1.25) * uL[0] / .34;
  } else if (r.x < .46) { at = WHEEL == 1 ? RING + vec3(0., 0., -5.) + sp * 3. : vec3(-1.3, 7.0, 6.2) + sp * 1.1; I = (WHEEL == 1 ? vec3(1., .84, .62) : vec3(.72, .62, 1.1)) * uL[1]; rad = 0.; pr = .12; }      // 정면을 밝히는 부드러운 빛
  else if (r.x < .56) { at = vec3(-5.6, 4.6, 7.4) + sp * .4; I = vec3(.08, .28, 1.) * uL[2]; rad = 0.; pr = .10; }        // 파랑 쪽
  else if (r.x < .66) { at = vec3(5.6, 4.6, 7.4) + sp * .4; I = vec3(1., .09, .06) * uL[2] * .85; rad = 0.; pr = .10; }         // 빨강 쪽
  else if (r.x < .74) { at = RING + sp * .22; I = vec3(1., .74, .46) * uL[3]; rad = .3; pr = .08; }                        // 가운데 별
  else if (r.x < .84) { float i = floor(r.y * 6.999); at = orbPos(i) + sp * .29; I = orbCol(i) * uL[4]; rad = .06; pr = .10 / 7.; }
  else { float i = floor(r.y * (NC - .001)); at = candlePos(i) + vec3(0., candleH(i) + .09, 0.) + sp * .015; I = vec3(1., .38, .09) * uL[5]; rad = .09; pr = .16 / NC; }
  vec3 v = at - p; float d2 = dot(v, v); dist = sqrt(d2); L = v / dist; dist = max(dist - rad, .01);
  return I / max(d2, .02) / pr;
}
