// 구슬 주머니: 금실로 수놓은 보랏빛 벨벳 주머니가 흑요석 받침 위에 놓여 있고, 입구와 둘레에 게임의 구슬이 보인다.
// uP: 0 벌어진 정도, 1 키(눌림 < 1 < 늘어남), 2 비틀림, 3 속에서 새는 빛
// 재질: 1 벨벳, 2 금실, 3 금, 4 끈, 5 흑요석, 6 보석, 7 빛나는 홈, 8 구슬
uniform float uP[4];
uniform sampler2D uOrbs; // 게임의 구슬 그림 (5 x 3 칸)

const float NECK = 1.25;
/** 자리(xyz)와 반지름 / 그림 칸, 기울기 두 개, 돌린 각 */
const vec4 OB[10] = vec4[10](
  vec4(-.25, 1.68, .04, .25), vec4(.26, 1.70, -.02, .25), vec4(-.01, 1.85, -.25, .25), vec4(.02, 1.70, .20, .22),
  vec4(-1.30, .27, .56, .27), vec4(1.14, .26, .80, .26), vec4(1.46, .27, .16, .27), vec4(-1.50, .24, -.04, .24), vec4(-.90, .20, 1.08, .20), vec4(1.38, .71, .46, .24));
const vec4 OA[10] = vec4[10](
  vec4(7., .25, -.20, .3), vec4(0., -.22, -.15, -.2), vec4(3., .05, -.10, .1), vec4(2., .1, -.42, -.3),
  vec4(6., .30, -.12, .25), vec4(1., -.28, -.18, -.35), vec4(9., -.12, -.05, .5), vec4(8., .22, .05, -.6), vec4(5., .2, -.3, .15), vec4(4., -.2, -.12, .2));
vec3 orbAt(int i) { vec3 c = OB[i].xyz; if (i < 4) { c.xz *= 1. + .42 * uP[0]; c.y = (c.y - .16 * max(uP[0] - .3, 0.)) * uP[1]; } return c; }

vec3 gQ;       // 눌리기 전의 자리 (무늬가 천에 붙어 다니게)
float gT;      // 둘레 각
float gS;      // 천 표면에서 바깥으로 떨어진 거리

/** 주름을 펴기 전의 옆모습 */
float side(float y) {
  float O = uP[0], b = 1.05 * sqrt(max(1. - pow((y - .60) / .83, 2.), .02));
  float rn = mix(.33, .60, O), rl = mix(.56, 1.00, O), k = clamp((y - NECK) / .56, 0., 1.);
  return mix(b, rn + (rl - rn) * k * (.45 + .55 * k), smoothstep(.78, 1.19, y));
}
float pleat(float t) { return abs(sin(t * 6. + .55 * sin(t * 2. + 1.) + .35 * sin(t * 3.))); }
float cloth(float y, float t, vec3 q) {
  float up = smoothstep(.50, 1.18, y), lip = smoothstep(NECK, 1.75, y);
  float f = 1. + (pleat(t) - .62) * .24 * up * mix(1., .62, lip) + .055 * sin(t * 5. + 1.3) * lip;
  float lump = .075 * (noise(q * vec3(2.5, 2.9, 2.5) + 7.) - .5) + .030 * (noise(q * 5.3 + 3.) - .5);
  float drape = .016 * sin(t * 13. + 3. * noise(q * 2.)) * smoothstep(.10, .55, y);
  return side(y) * f + (lump + drape) * smoothstep(1.25, .85, y);
}
float lipTop(float t) { return mix(1.80, 1.70, uP[0]) - .065 * cos(t) + .022 * sin(t * 12. + .8) + .018 * sin(t * 5.); }
/** 꼰 끈의 단면: c = 가운데에서 어긋난 자리, a = 꼬인 각 */
float rope(vec2 c, float a, float r) {
  c = rot(a) * c; float s = 6.2831853 / 3., k = round(atan(c.y, c.x) / s); c = rot(-k * s) * c;
  return length(c - vec2(r * .46, 0.)) - r * .62;
}
/** 앞면의 수: 네 갈래 별 + 고리 + 점. 0 이하 = 금실 */
float emblem(vec2 u) {
  vec2 a = abs(u); float star = (sqrt(a.x / .235) + sqrt(a.y / .315) - 1.) * .12, l = length(u);
  vec2 e = abs(rot(.7853982) * u); star = min(star, (sqrt(e.x / .135) + sqrt(e.y / .135) - 1.) * .10);
  float ring = abs(l - .375) - .016, an = atan(u.x, u.y), k = round(an / .5235988); vec2 c = rot(k * .5235988) * vec2(u.x, u.y);
  c = vec2(l * sin(an - k * .5235988), l * cos(an - k * .5235988));
  float dots = length(c - vec2(0., .440)) - .020;
  return min(min(star, ring), dots);
}

float map(vec3 p) {
  gM = 5; gI = 0.; gS = 1.;
  float d = 1e3, r = length(p.xz);
  // 받침: 두 단의 흑요석 원판, 금테, 빛나는 홈
  if (p.y < .5) {
    U(d, box2(vec2(r, p.y + .10), vec2(1.74, .075)) - .025, 5);
    U(d, box2(vec2(r, p.y + .29), vec2(1.93, .070)) - .025, 5);
    U(d, length(vec2(r - 1.765, p.y + .045)) - .036, 3);
    U(d, length(vec2(r - 1.955, p.y + .235)) - .034, 3);
    U(d, box2(vec2(r - 1.655, p.y - .001), vec2(.016, .006)), 3);
    U(d, box2(vec2(r - 1.60, p.y - .001), vec2(.010, .005)), 7);
    { float a = atan(p.x, p.z), n = 72., k = round(a / (6.2831853 / n)) * 6.2831853 / n; U(d, length(vec3(r * sin(a - k), p.y + .29, r * cos(a - k) - 1.965)) - .034, 3); }
  }
  for (int i = 4; i < 10; i++) U(d, length(p - OB[i].xyz) - OB[i].w, 8, float(i));
  // 주머니
  float bb = length((p - vec3(0., .95, 0.)) / vec3(1.25, 1.18, 1.25)) - 1.; if (bb > .35) return min(d, bb * .9);
  for (int i = 0; i < 4; i++) U(d, length(p - orbAt(i)) - OB[i].w, 8, float(i));
  float sy = uP[1]; vec3 q = vec3(p.x * sqrt(sy), p.y / sy, p.z * sqrt(sy)); q.xz = rot(uP[2] * smoothstep(.2, 1.7, q.y)) * q.xz;
  float y = q.y, t = atan(q.x, q.z), rr = length(q.xz), R = cloth(y, t, q), off = rr - R, top = lipTop(t);
  gQ = q; gT = t;
  // 수와 아래 띠는 천 위로 살짝 솟는다
  vec2 u = vec2(q.x, y - .60); gS = off;
  float em = q.z > 0. ? emblem(u) : 1., band = abs(y - .175) - .052, line = min(abs(y - .255), abs(y - .095)) - .010;
  float gold = min(em, min(band, line));
  float rise = .016 * smoothstep(.012, -.012, gold);
  float body = (off - rise) * .50;
  body = max(body, -max(off + .055, .98 - y) * .50);     // 입구 안쪽을 비운다
  body = max(body, (y - top) * .72);
  body = smax(body, -y, .12);
  U(d, body, gold < 0. && off > -.03 ? 2 : 1);
  float Rt = cloth(top, t, q); U(d, (length(vec2((rr - Rt + .025) * .85, y - top)) - .036) * .55, 2, 1.);
  // 끈: 목을 두 번 감고 앞에서 매듭지어 늘어진다
  float Rn = side(NECK) * 1.045 + .035;
  U(d, rope(vec2(rr - Rn, y - NECK + .045), t * 13., .050) * .62, 4);
  U(d, rope(vec2(rr - Rn, y - NECK - .050), t * 13. + 1., .050) * .62, 4);
  if (q.z > 0.) {
    float s = q.x < 0. ? -1. : 1., lo = s < 0. ? .50 : .60, k = smoothstep(NECK, lo + .10, y), cx = s * (.05 + .50 * k * (1.3 - .3 * k));
    float a = t * mix(rr, .98, .5) - cx, h = off - .040;
    U(d, max(rope(vec2(a, h), y * 24., .040), max(y - NECK, lo - y)) * .50, 4);
    U(d, (length(vec3(a, h - .02, y - lo)) - .066) * .55, 3);
    float w = clamp((lo - y) / .27, 0., 1.), st = sin(atan(a, h) * 9.) * .006;
    U(d, max(length(vec2(a, h - .02)) - mix(.045, .092, sqrt(w)) - st, max(y - lo + .03, lo - .29 - y + .012 * sin(a * 160.))) * .50, 4, 1.);
    U(d, (length(vec2(length(vec2(a, h - .02)) - .058, y - lo + .062)) - .014) * .55, 3);
    // 매듭 위의 브로치
    vec3 g = vec3(q.x, y - NECK, q.z - Rn - .085);
    U(d, (length(vec2(length(g.xy) - .135, g.z)) - .034) * .8, 3);
    U(d, max(length(g.xy) - .13, abs(g.z + .03) - .02) * .8, 3);
    U(d, octa(g, vec3(.118, .118, .10)) * .9 - .006, 6);
    { vec2 e = abs(g.xy); e = e.x > e.y ? e : e.yx; U(d, octa(vec3(e.x - .19, e.y, g.z), vec3(.060, .034, .034)) * .9 - .004, 3); }
  }
  return d;
}

Mat material(vec3 p, vec3 n, int m, float i) {
  Mat r = Mat(vec3(.02), .4, 0., vec3(0.), 0., 0., vec3(8.));
  vec3 V = normalize(uEye - p); float nv = max(dot(n, V), 0.);
#if MASK
  // 솟아오르는 구슬보다 앞에 있는 곳만 희게 (입구 앞자락과 끈)
  bool inner = m == 1 && gS < -.026 && gQ.y > 1.;
  bool front = m != 8 && !inner && (gQ.y < NECK || cos(gT) > .10 || (cos(gT) > -.25 && dot(n.xz, p.xz) > 0.));
  r.alb = vec3(front ? 1. : 0.); return r;
#endif
  float g = fbm(p * 6.), f = fbm(p * vec3(70.));
  if (m == 1) {
    vec3 q = gQ; float nap = fbm(q * vec3(9., 5., 9.)), up = smoothstep(.95, 1.5, q.y);
    // 벨벳: 비스듬히 볼수록 결이 밝게 일어난다
    float sheen = pow(1. - nv, 2.2);
    r.alb = mix(vec3(.026, .006, .070), vec3(.070, .017, .165), nap) + vec3(.23, .115, .55) * sheen * (.30 + .5 * nap);
    r.rough = .85; r.bump = .0016; r.seed = vec3(62., 62., 62.);
    bool inner = gS < -.026 && q.y > 1.;
    if (inner) { r.alb = mix(vec3(.20, .055, .030), vec3(.42, .16, .06), nap); r.emit = vec3(1., .47, .12) * uP[3] * 2.6 * smoothstep(1.90, 1.15, q.y); }
    else if (uP[3] > 0.) r.emit = vec3(.42, .10, .60) * uP[3] * .10 * up * (1. - sheen);
  } else if (m == 2) {
    // 금실: 가느다란 실 가닥
    float th = i > .5 ? sin(gT * 210.) : sin((gQ.x + gQ.y * 1.3) * 240.);
    r.metal = 1.; r.alb = mix(vec3(.74, .43, .12), vec3(1., .78, .36), .5 + .5 * th); r.rough = .34 + .12 * f; r.bump = .0035; r.seed = vec3(46.);
  } else if (m == 3) { r.metal = 1.; r.alb = vec3(1., .74, .34) * mix(.70, 1.02, g); r.rough = .17 + .16 * f; r.bump = .0010; r.seed = vec3(28.); }
  else if (m == 4) { float th = .5 + .5 * sin((gQ.y + gT * .35) * 190. + gQ.x * 90.); r.metal = .82; r.alb = mix(vec3(.50, .26, .07), vec3(1., .72, .30), mix(.4, th, .6)); r.rough = .42; r.bump = .003; r.seed = vec3(50.); if (i > .5) r.alb *= .92; }
  else if (m == 5) { float v = smoothstep(.46, .50, fbm(p * 2.2 + 3.)) * smoothstep(.55, .50, fbm(p * 2.2 + 3.)); r.alb = mix(vec3(.010, .007, .020), vec3(.16, .07, .36), v * .7); r.rough = .10 + .12 * g; r.coat = .4; }
  else if (m == 6) { r.alb = vec3(.10, .02, .26); r.rough = .05; r.coat = 1.; r.emit = vec3(.36, .07, 1.) * (.45 + 1.5 * pow(nv, 3.) * g) * (1. + uP[3] * 1.4); }
  else if (m == 7) { r.alb = vec3(.05); r.emit = vec3(.36, .12, 1.) * (1.5 + 2.6 * uP[3]); }
  else {
    // 게임에서 쓰는 구슬 그림을 공 겉면에 그대로 입힌다
    int k = int(i + .5); vec4 a = OA[k]; vec3 fw = normalize(uAt - uEye), rt = normalize(cross(vec3(0, 1, 0), fw)), up = cross(fw, rt);
    vec3 c = k < 4 ? orbAt(k) : OB[k].xyz, w = normalize(p - c); vec3 q = vec3(dot(w, rt), dot(w, up), -dot(w, fw));
    q.xz = rot(a.y) * q.xz; q.yz = rot(a.z) * q.yz; q.xy = rot(a.w) * q.xy; if (q.z < 0.) q.xy = normalize(q.xy) * .97;
    vec2 uv = (vec2(mod(a.x, 5.), floor(a.x / 5.)) + .5 + vec2(q.x, -q.y) * .489) / vec2(5., 3.);
    vec3 t = pow(textureLod(uOrbs, uv, 0.).rgb, vec3(2.2));
    r.alb = t * .12; r.rough = .05; r.coat = .22; r.emit = t * (k < 4 ? 1.02 + .5 * uP[3] : .92);
  }
  return r;
}

/** 촬영장: 왼쪽 위 창빛, 오른쪽 따뜻한 촛불, 뒤의 보랏빛 */
vec3 sky(vec3 rd, bool direct) {
  vec3 c = mix(vec3(.014, .010, .030), vec3(.085, .065, .170), smoothstep(-.6, 1., rd.y));
  c += vec3(1., .97, .95) * 3.0 * smoothstep(.10, .0, box2(rd.xy / max(rd.z + 1.15, .05) - vec2(-.42, .66), vec2(.26, .15)));
  c += vec3(.50, .42, 1.) * 2.4 * smoothstep(.12, .0, box2(rd.xy / max(rd.z + 1.15, .05) - vec2(-1.05, .05), vec2(.06, .46)));
  c += vec3(1., .66, .34) * 2.6 * smoothstep(.12, .0, box2(rd.xy / max(rd.z + 1.15, .05) - vec2(.98, .12), vec2(.07, .42)));
  return c;
}
vec3 orbTone(int k) { return k == 0 ? vec3(.40, .25, 1.) : k == 1 ? vec3(.10, .45, 1.) : k == 2 ? vec3(1., .55, .08) : k == 3 ? vec3(.12, .8, .25) : k == 4 ? vec3(1., .10, .08) : k == 5 ? vec3(.05, .75, .75) : k == 6 ? vec3(1., .35, .04) : vec3(.65, .2, 1.); }
vec3 pickLight(vec3 p, out vec3 L, out float dist) {
  vec4 r = rnd4(), s = rnd4(); float ph = 6.2832 * s.x, z = 1. - 2. * s.y, q = sqrt(max(0., 1. - z * z)); vec3 sp = vec3(q * cos(ph), z, q * sin(ph)), at, I; float pr, cut = 0.;
  if (r.x < .36) { at = vec3(-3.2, 5.0, 4.4) + sp * .8; I = vec3(1., .95, .92) * 88.; pr = .36; }
  else if (r.x < .56) { at = vec3(4.2, 2.6, -2.6) + sp * .6; I = vec3(.62, .36, 1.) * 74.; pr = .20; }
  else if (r.x < .74) { at = vec3(3.6, 1.6, 3.4) + sp * .5; I = vec3(1., .60, .28) * 24.; pr = .18; }
  else if (r.x < .84) { at = vec3(-4.0, 1.2, -2.0) + sp * .5; I = vec3(.30, .42, 1.) * 40.; pr = .10; }
  else if (r.x < .92) { int k = int(s.z * 7.999); at = k < 4 ? orbAt(k) : OB[k].xyz; I = orbTone(k) * .16; cut = OB[k].w + .02; pr = .08 / 8.; }
  else { at = vec3(0., 1.98, 0.) + sp * .16; I = vec3(1., .58, .20) * (.05 + 3.4 * uP[3]); pr = .08; }
  vec3 v = at - p; float d2 = dot(v, v); dist = sqrt(d2); L = v / dist; dist = max(dist - cut, .01); return I / max(d2, .02) / pr;
}
