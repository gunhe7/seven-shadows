// 두건 기사: 대검을 짚고 선 그림자. 발밑이 y = 0, 두건 끝이 약 4.3. 좌우 대칭이라 x 는 절댓값으로 온다 (sx = 원래 부호)
// 재질: 4 겉망토, 5 어둠, 6 눈 / 보석 / 룬, 7 강철, 3 금, 13 속옷
float hoodOnly(vec3 p, inout float d) {
  // 두건: 뒤로 젖혀진 물방울 껍질. 앞이 뾰족한 타원으로 뚫려 있다
  vec3 h = p - vec3(0., 3.50, .02);
  float wr = .012 * sin(atan(h.x, h.z) * 7. + h.y * 9.) * smoothstep(.1, -.4, h.z);
  float outer = smin(ell(h, vec3(.43, .50, .47)), cap(h, vec3(0., .20, -.02), vec3(0., .66, -.20), .33, .045), .22) + wr;
  outer = smin(outer, ell(h - vec3(0., -.42, -.02), vec3(.40, .26, .40)), .20);
  vec3 g = h - vec3(0., -.03, .44); g.yz = rot(-.16) * g.yz;
  // 앞 구멍: 위가 뾰족한 모양
  float open = max(length(vec2(abs(g.x) + .16, g.y * .74 + .03)) - .43, -g.z - .42);
  float shell = smax(max(outer, -(outer + .055)), -open, .03);
  U(d, shell, 4);
  U(d, length(vec2(outer + .018, open + .006)) - .030, 3);          // 두건 테두리의 금실
  U(d, outer + .10, 5);                                             // 속은 어둠
  vec3 e = h - vec3(.112, -.035, .315); e.xy = rot(.40) * e.xy;
  U(d, ell(e, vec3(.074, .021, .05)), 6);
  return outer;
}
float knight(vec3 p, float bound) {
  float bb = box(p - vec3(0., 2.15, .1), vec3(1.15, 2.3, 1.2));
  if (bb > bound) return bb;
  float d = 1e3;
  float a = atan(p.x, p.z), y = p.y;
  // 속옷 자락
  float r0 = mix(.72, .34, pow(clamp(y / 3.1, 0., 1.), .8));
  float f0 = .030 * (1. - y / 3.6) * sin(a * 14. + sin(y * 1.7));
  float rob = max((length(p.xz * vec2(1., 1.12)) - r0 - f0) * .72, max(-y, y - 3.1));
  U(d, rob, 13);
  // 겉망토: 앞이 벌어진 껍질, 아래로 갈수록 깊은 주름
  float k = clamp(y / 3.2, 0., 1.), r1 = mix(1.02, .42, pow(k, .72));
  float fold = (1. - k * .85) * (.060 * sin(a * 9. + sin(y * 1.1 + a) * .7) + .030 * sin(a * 19. + y * .6) + .012 * sin(a * 37.));
  float rad = length(p.xz * vec2(1., 1.10)) - r1 - fold;
  float gap = (p.x - mix(.40, .12, k) - .03 * sin(y * 2.3)) * (p.z > 0. ? 1. : -1.) + (p.z > 0. ? 0. : 9.);
  float cl = max(max(rad, -(rad + .07)), max(-gap, max(-y + .03 + .05 * sin(a * 9.), y - 3.2)));
  U(d, cl * .62, 4);
  U(d, max(length(vec2(rad + .015, gap)) - .042, y - 3.15) * .7, 3); // 앞자락 금테
  // 어깨 망토: 두 겹
  for (int i = 0; i < 2; i++) {
    float fi = float(i), lo = 2.18 + fi * .42 + .16 * cos(a * 2.) * (1. - fi * .4) - .10 * smoothstep(.5, 0., abs(a)), kk = clamp((y - lo) / (3.30 - lo), 0., 1.);
    float rr = mix(.90 - fi * .14, .30, pow(kk, 1.5)), fo = (1. - kk) * (.026 * sin(a * 12. + fi * 2.) + .014 * sin(a * 25.));
    float s = length(p.xz * vec2(1., 1.12)) - rr - fo, sh = max(max(s, -(s + .06)), max(lo - y, y - 3.3));
    float g2 = (p.x - .10 - (1. - kk) * .14) * (p.z > 0. ? 1. : -1.) + (p.z > 0. ? 0. : 9.);
    sh = max(sh, -g2);
    U(d, sh * .66, 4);
    U(d, max(length(vec2(s + .004, y - lo - .02)) - .034, -g2) * .62, 3);
  }
  // 소매와 장갑
  float arm = smin(cap(p, vec3(.40, 2.86, .06), vec3(.62, 2.26, .32), .17, .17), cap(p, vec3(.62, 2.26, .32), vec3(.17, 2.10, .80), .17, .145), .10);
  arm += .012 * sin(p.y * 24. + p.x * 11.) * smoothstep(.1, .5, p.x);
  U(d, arm * .8, 4);
  U(d, length(vec2(length(p - vec3(.20, 2.105, .775)) - .175, dot(p - vec3(.20, 2.105, .775), normalize(vec3(-.62, -.02, .46))) - .03)) - .026, 3);
  float hand = 1e3;
  for (int i = 0; i < 4; i++) hand = min(hand, cap(p, vec3(.125, 2.02 + float(i) * .062, .83), vec3(.0, 2.02 + float(i) * .062, .945), .036, .032));
  U(d, min(hand, cap(p, vec3(.17, 2.10, .80), vec3(.09, 2.10, .86), .085, .07)), 7);
  // 대검
  vec3 s = p - vec3(0., 0., .87);
  float w = .150 * smoothstep(-.02, .34, s.y) * mix(1., .82, clamp(s.y / 1.8, 0., 1.)) + .001;
  float bl = max((s.x / w + abs(s.z) / .036 - 1.) * .034, max(-s.y, s.y - 1.86));
  bl = max(bl, -max(s.x - .020, max(.026 - abs(s.z), max(.5 - s.y, s.y - 1.80))));   // 가운데 홈
  U(d, bl * .8, 7);
  U(d, max(max(s.x - .017, abs(s.z) - .027), max(.55 - s.y, s.y - 1.74)), 6, 2.);     // 홈 안에서 빛나는 룬
  vec3 c = s - vec3(0., 1.90 + .30 * s.x * s.x, 0.);
  U(d, max(box(c, vec3(.60, .050 + .05 * smoothstep(.38, .6, s.x), .062)), -(s.x * .0 + .62 - s.x)) - .012, 3);
  U(d, octa(s - vec3(.60, 1.99, 0.), vec3(.075, .11, .07)), 3);
  U(d, octa(s - vec3(0., 1.90, .07), vec3(.085, .10, .055)), 6);
  U(d, cap(s, vec3(0., 1.95, 0.), vec3(0., 2.36, 0.), .044, .040) + .006 * sin(s.y * 95.), 13);
  U(d, octa(s - vec3(0., 2.46, 0.), vec3(.105, .13, .105)), 3);
  // 가슴 보석과 사슬
  vec3 j = p - vec3(0., 2.86, .50); j.yz = rot(.34) * j.yz;
  U(d, octa(j - vec3(0., 0., -.01), vec3(.150, .20, .06)), 3);
  U(d, octa(j - vec3(0., 0., .025), vec3(.092, .13, .06)), 6);
  hoodOnly(p, d);
  return d;
}
