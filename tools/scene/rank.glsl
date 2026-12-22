// 티어 휘장: 육각 테 안에 두건 그림자 흉상. 위로 갈수록 날개, 왕관, 수정, 검, 후광이 붙는다.
// uTier 0 브론즈 1 실버 2 골드 3 플래티넘 4 다이아 5 마스터 6 그랜드마스터 7 챔피언 8 미배치(무쇠)
// 재질: 1 테 금속, 2 바탕 법랑, 3 밝은 테, 4 흉상, 5 어둠, 6 눈 / 보석, 8 구슬, 9 수정, 15 날개, 16 검날
uniform int uTier;
const vec3 MM[9] = vec3[9](vec3(.60, .30, .15), vec3(.56, .58, .65), vec3(.94, .58, .18), vec3(.42, .66, .68), vec3(.26, .44, .90), vec3(.30, .12, .52), vec3(.52, .040, .055), vec3(1., .84, .56), vec3(.20, .20, .23));
const vec3 MT[9] = vec3[9](vec3(.86, .50, .27), vec3(.92, .94, 1.), vec3(1., .80, .40), vec3(.84, 1., .98), vec3(.82, .92, 1.), vec3(1., .72, .34), vec3(1., .70, .30), vec3(1., .74, .30), vec3(.36, .36, .40));
const vec3 ME[9] = vec3[9](vec3(.030, .011, .005), vec3(.008, .014, .030), vec3(.050, .012, .003), vec3(.001, .030, .032), vec3(.003, .010, .075), vec3(.022, .002, .055), vec3(.050, .001, .003), vec3(.010, .005, .060), vec3(.006, .006, .008));
const vec3 MG[9] = vec3[9](vec3(1., .38, .08), vec3(.45, .74, 1.), vec3(1., .60, .10), vec3(.10, 1., .80), vec3(.16, .50, 1.), vec3(.66, .16, 1.), vec3(1., .08, .05), vec3(1., .76, .32), vec3(.10, .10, .12));

float hexd(vec2 p, float r) { p = abs(p); return max(p.x, p.x * .5 + p.y * .8660254) - r; }
/** 마름모 단면 날: a 에서 dir 방향으로 길이 L, 반폭 w, 반두께 t */
float blade(vec3 p, vec2 a, float ang, float L, float w, float t, float bend) {
  vec2 q = rot(ang) * (p.xy - a); float u = clamp(q.x / L, 0., 1.);
  float ww = w * smoothstep(-.05, .30, u) * pow(max(1. - u, 0.), .62) + .004;
  float k = (abs(q.y - bend * L * u * u) / ww + abs(p.z) / t - 1.) * min(ww, t) * .72;
  return max(k, max(-q.x, q.x - L));
}
vec3 orbC(float i) { return i < .5 ? vec3(.55, .10, 1.) : i < 1.5 ? vec3(.06, .30, 1.) : i < 2.5 ? vec3(.02, .75, .80) : i < 3.5 ? vec3(.08, .80, .22) : i < 4.5 ? vec3(1., .60, .04) : i < 5.5 ? vec3(1., .22, .03) : vec3(1., .03, .08); }

float map(vec3 p) {
  gM = 1; gI = 0.;
  int T = uTier == 8 ? 0 : uTier;
  vec3 q = vec3(abs(p.x), p.yz);
  float bb = length(p.xy) - 1.95; if (bb > .3) return bb;
  float d = 1e3, h = hexd(p.xy, 0.);
  // 육각 테
  U(d, box2(vec2(h - .97, p.z), vec2(.070, .105)) - .035, 1);
  U(d, length(vec2(h - 1.085, p.z - .02)) - .040, 3);
  U(d, length(vec2(h - .855, p.z - .125)) - .030, 3);
  { float a = atan(p.x, p.y), k = round(a / (PI / 3.)); vec2 c = rot(-k * PI / 3.) * p.xy; c.y -= 1.12; U(d, octa(vec3(c, p.z - .10), vec3(.115, .165, .095)) - .008, T >= 3 ? 6 : 3, 1.);
    vec2 e = rot(-(floor(a / (PI / 3.)) + .5) * PI / 3.) * p.xy; if (T == 0) U(d, length(vec3(abs(e.x) - .26, e.y - .97, p.z - .135)) - .050, 3); }
  // 바탕: 빛살을 새긴 법랑
  float a = atan(p.x, p.y - .1);
  U(d, max(h - .93, abs(p.z + .08) - .05 + .010 * smoothstep(.2, .9, sin(a * 18.))), 2);
  // 흉상
  {
    const float s = 1.36; vec3 k = vec3(q.x, p.y + .14, p.z + .22) / s + vec3(0., 3.5, 0.);
    int keep = gM; gM = 4; float b = knight(k, .4) * s;
    b = max(b, max(q.x - .82, q.x * .5 - p.y * .8660254 - .82));
    if (b < d) { d = b; if (gM == 13 || gM == 7) gM = 4; gI = 0.; } else gM = keep;
  }
  if (T == 0) return d;
  // 날개: 티어마다 깃 수와 길이가 는다
  int n = T == 1 ? 2 : T == 2 ? 3 : T < 6 ? 4 : T == 6 ? 5 : 6;
  float sp = T == 1 ? .42 : T == 2 ? .80 : T < 6 ? 1.0 : 1.22, lo = T == 1 ? -.02 : -.34, LL = T == 1 ? .66 : T == 2 ? .80 : T < 5 ? .92 : T == 5 ? .98 : T == 6 ? 1.10 : 1.22;
  if (q.x > .55) for (int i = 0; i < 6; i++) {
    if (i >= n) break;
    float f = float(i) / float(n - 1), an = lo + sp * f, L = LL * mix(.52, 1.06, sin(PI * (.10 + .56 * f)));
    U(d, blade(vec3(q.x, p.y, p.z + .08 + .045 * float(i)), vec2(.84, mix(-.46, .46, f)), an, L, .205, .085, .16), T == 4 ? 9 : 15, float(i));
  }
  // 아래 가시와 보석
  U(d, blade(vec3(p.x, p.y, p.z), vec2(0., -1.02), -PI / 2., T == 1 ? .42 : .62, .17, .08, 0.), T == 4 ? 9 : 3);
  // 왕관
  if (T >= 2 && p.y > .7) {
    float ht = T == 2 ? .52 : T < 6 ? .64 : .76;
    for (int i = 0; i < 3; i++) { float x = float(i) * .20; if (i == 2 && T < 5) break; U(d, blade(vec3(q.x - x, p.y, p.z - .02), vec2(0., 1.02 - x * .52), PI / 2. - x * .75, ht - x * .55, .115, .08, 0.), 3); if (T >= 5) U(d, length(vec3(rot(-x * .75) * vec2(q.x - x, p.y - 1.02 + x * .52) - vec2(0., 1.) * (ht - x * .55 + .02), p.z - .02)) - .040, i == 0 ? 6 : 3, 1.); }
    U(d, box2(vec2(abs(h - 1.12) , p.z - .02), vec2(.03, .10)) - .02 + max(q.x - .44, 0.), 3);
  }
  if (T == 4) { // 수정 무리
    for (int i = 0; i < 4; i++) { float f = float(i), an = .42 + f * .46; vec3 c = vec3(rot(-an) * q.xy, p.z + .16 + .05 * f); c.y -= 1.12; U(d, octa(c, vec3(.12, .46 - .06 * abs(f - 1.), .12)) , 9, f); }
  }
  if (T == 5) { // 엇갈린 두 검
    vec2 u = vec2(q.x + p.y, p.y - q.x) * .7071; float z = p.z + .20;
    U(d, max(max((abs(u.y) / .105 + abs(z) / .05 - 1.) * .034, u.x - 1.72 + abs(u.y) * 1.6), .3 - u.x), 16);
    vec2 v = vec2(q.x - p.y, q.x + p.y) * .7071;
    U(d, box(vec3(v.x - 1.18, v.y, z), vec3(.035, .26, .05)) - .015, 3);
    U(d, cap(vec3(v, z), vec3(1.2, 0., 0.), vec3(1.55, 0., 0.), .045, .04), 1);
    U(d, octa(vec3(v.x - 1.62, v.y, z), vec3(.10, .09, .08)), 3);
  }
  if (T >= 6) { // 후광
    vec2 c = p.xy - vec2(0., .12); float r = length(c), aa = atan(c.x, c.y), R = T == 7 ? 1.50 : 1.42;
    U(d, box2(vec2(r - R, p.z + .26), vec2(.035, .03)) - .014, 3);
    U(d, length(vec2(r - R + .13, p.z + .26)) - .020, 3);
    float N = T == 7 ? 28. : 18., k = round(aa / (2. * PI / N)); vec2 l = rot(-k * 2. * PI / N) * c; float lg = mod(abs(k), 2.) < .5 ? 1. : .62;
    U(d, blade(vec3(l, p.z + .26), vec2(0., R + .02), PI / 2., (T == 7 ? .42 : .30) * lg, .075, .045, 0.), 3);
    if (T == 7) { float kk = round(aa / (2. * PI / 7.)); vec2 o7 = rot(-kk * 2. * PI / 7.) * c; U(d, length(vec2(length(o7 - vec2(0., R)) - .150, p.z - .02)) - .030, 3); U(d, length(vec3(o7.x, o7.y - R, p.z - .02)) - .135, 8, mod(kk + 7., 7.)); }
  }
  return d;
}

Mat material(vec3 p, vec3 n, int m, float i) {
  Mat r = Mat(MM[uTier], .3, 1., vec3(0.), 0., 0., vec3(8.));
  float g = fbm(p * 7.), f = fbm(p * vec3(60., 60., 20.)), wear = smoothstep(uTier < 2 || uTier == 8 ? .35 : .15, uTier < 2 || uTier == 8 ? .65 : .85, g);
  if (m == 1) { r.alb = MM[uTier] * mix(uTier < 2 || uTier == 8 ? .55 : .80, 1.05, wear); r.rough = .24 + .26 * (1. - wear) + .10 * f; r.bump = uTier == 0 || uTier == 8 ? .010 : .002; r.seed = vec3(uTier == 0 || uTier == 8 ? 9. : 24.); }
  else if (m == 2) { r.metal = 0.; r.alb = ME[uTier] * (.7 + .8 * g); r.rough = .16; r.coat = .35; float a = length(p.xy - vec2(0., .15)); r.emit = (uTier == 7 ? vec3(.20, .10, .80) : MG[uTier] * MG[uTier]) * .13 * exp(-a * a * 2.6); }
  else if (m == 3) { r.alb = MT[uTier] * mix(.72, 1., wear); r.rough = .15 + .16 * f; r.bump = .0012; r.seed = vec3(30.); }
  else if (m == 4) { r.alb = MM[uTier] * mix(.50, .92, wear); r.rough = .32 + .16 * f; r.bump = .003; r.seed = vec3(14.); }
  else if (m == 5) { r.metal = 0.; r.alb = vec3(.002); r.rough = 1.; }
  else if (m == 6) { r.metal = 0.; r.alb = MG[uTier] * .2; r.rough = .05; r.coat = 1.; r.emit = uTier == 8 ? vec3(0.) : MG[uTier] * (i > .5 ? 1.5 : 7.5); }
  else if (m == 8) { vec3 c = orbC(i); r.metal = 0.; r.alb = c * .3; r.rough = .05; r.coat = 1.; r.emit = c * (.55 + 1.2 * smoothstep(.4, .7, g)); }
  else if (m == 9) { float e = pow(1. - abs(n.z), 1.5); r.metal = .55; r.alb = mix(vec3(.16, .42, 1.), vec3(.75, .92, 1.), wear); r.rough = .05; r.coat = 1.; r.emit = vec3(.10, .34, 1.) * (.22 + .9 * e + .5 * smoothstep(.5, .7, g)); }
  else if (m == 15) { r.alb = (uTier == 7 ? vec3(1., .97, .92) : mix(MM[uTier], MT[uTier], .55)) * mix(.72, 1.05, wear); r.rough = .18 + .18 * f; r.bump = .0015; r.seed = vec3(26., 26., 9.); }
  else if (m == 16) { r.alb = vec3(.74, .72, .84); r.rough = .12 + .14 * f; }
  return r;
}

/** 촬영장: 위쪽 큰 조명판, 좌우 긴 조명, 아래는 어둡게 */
vec3 sky(vec3 rd, bool direct) {
  vec3 c = mix(vec3(.020, .018, .034), vec3(.10, .095, .15), smoothstep(-.6, 1., rd.y));
  c += vec3(1.05, 1., .96) * 3.4 * smoothstep(.10, .0, box2(rd.xy / max(rd.z + 1.15, .05) - vec2(-.22, .62), vec2(.34, .13)));
  c += vec3(.55, .66, 1.) * 2.6 * smoothstep(.10, .0, box2(rd.xy / max(rd.z + 1.15, .05) - vec2(-.95, -.02), vec2(.05, .50)));
  c += vec3(1., .80, .62) * 2.3 * smoothstep(.10, .0, box2(rd.xy / max(rd.z + 1.15, .05) - vec2(.92, .10), vec2(.06, .46)));
  c += vec3(.8, .75, 1.) * .55 * smoothstep(.25, .0, abs(rd.y + .55)) * step(0., rd.z);
  return c;
}
vec3 pickLight(vec3 p, out vec3 L, out float dist) {
  vec4 r = rnd4(), s = rnd4(); float ph = 6.2832 * s.x, z = 1. - 2. * s.y, q = sqrt(max(0., 1. - z * z)); vec3 sp = vec3(q * cos(ph), z, q * sin(ph)), at, I; float pr;
  if (r.x < .45) { at = vec3(-2.6, 4.2, 4.6) + sp * .7; I = vec3(1., .96, .92) * 62.; pr = .45; }
  else if (r.x < .70) { at = vec3(3.8, 1.2, -2.2) + sp * .5; I = mix(vec3(1.), MG[uTier], .6) * 46.; pr = .25; }
  else if (r.x < .90) { at = vec3(-3.8, -.6, -1.6) + sp * .5; I = mix(vec3(.6, .7, 1.), MG[uTier], .5) * 34.; pr = .20; }
  else { at = vec3(0., -.35, 1.15) + sp * .1; I = MG[uTier] * (uTier == 8 ? 0. : .9); pr = .10; }
  vec3 v = at - p; float d2 = dot(v, v); dist = sqrt(d2); L = v / dist; return I / d2 / pr;
}
