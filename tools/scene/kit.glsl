// 화면 부품: 버튼 판 / 이름표 / 육각 홈과 보석 / 본체 증표 / 왕관과 검 표시 / 버튼 그림 / 초상화.
// 모두 탁자에 놓인 물건을 앞에서 비스듬히 내려다본 모습이라 아래쪽 옆면 두께가 보인다. 한 칸(1.0) = 화면 50px, +z = 보는 쪽.
// PART 0 판과 이름표, 1 육각, 2 작은 물건, 3 초상화, 4 원판의 자물쇠(바로 위에서 본 모습, 구멍 반지름 = 1.0), 5 잠긴 모드의 자물통과 쇠사슬, 안내 화살표
// 재질: 3 금, 4 겉망토, 5 어둠, 6 눈, 7 강철, 13 속옷, 20 대리석, 21 칠보, 22 보석, 23 옆면 청동, 24 금판, 25 유리구슬, 26 무쇠, 27 빛
uniform float uP[12];
uniform vec3 uTint, uHot;   // 바탕 색, 가장 밝은 색

float hexd(vec2 p, float r) { p = abs(p); return max(p.x, p.x * .5 + p.y * .8660254) - r; }
/** 네 귀를 딴 네모. c = 귀의 가로, 세로 */
float cbox(vec2 p, vec2 b, vec2 c) { p = abs(p); vec2 q = p - b; return max(length(max(q, 0.)) + min(max(q.x, q.y), 0.), dot(p - vec2(b.x - c.x, b.y), normalize(vec2(c.y, c.x)))); }

/** 깎은 보석. 평면들의 교집합이라 면이 또렷하다. hex: 육각(a = 안쪽 반지름), 아니면 마름모(a, b = 반폭, 반높이) */
float cutGem(vec3 p, bool hex, float a, float b, float top) {
  vec2 q = abs(p.xy); float g, v;
  if (hex) { g = max(q.x, q.x * .5 + q.y * .8660254) - a; v = max(q.y, q.x * .8660254 + q.y * .5) - a * 1.1547; }
  else { float l = length(vec2(a, b)); g = (q.x * b + q.y * a - a * b) / l; v = max(q.x - a, q.y - b); }
  float d = max(g * .67 + p.z * .742, v * .46 + p.z * .888 - a * .055);
  d = max(d, max(p.z - top, g));
  return max(d, max(g * .70 - p.z * .714, -p.z - a * .92));
}
float star4(vec2 u, float r) { u = abs(u); return (sqrt(u.x / r) + sqrt(u.y / r) - 1.) * r * .42; }

vec3 gQ;   // 재질이 쓰는 물건 안의 자리
float gC;  // 판 가장자리에서의 거리

/** 왕관: 둘레 r, 높이 h 의 고리에 뾰족한 갈래 n 개 */
float crown(vec3 p, float r, float h, float n) {
  float a = atan(p.x, p.z), s = 6.2831853 / n, k = abs(a / s - round(a / s)) * 2., y = p.y / h;
  float rr = r * (1. + .30 * max(y, 0.)), top = mix(1., .40, pow(k, .80)) * h, l = length(p.xz);
  float d = max(abs(l - rr) - r * .075, max(p.y - top, -p.y)) * .55;
  d = min(d, length(vec2(l - r * 1.01, p.y - h * .04)) - r * .13);
  d = min(d, length(vec2(l - r * 1.05, p.y - h * .30)) - r * .07);
  float c = round(a / s) * s; vec3 e = p - vec3(sin(c) * r * 1.32, h * 1.05, cos(c) * r * 1.32);
  return min(d, length(e) - r * .16);
}
/** 검: 끝이 위. 날 길이 L, 반폭 w */
void sword(inout float d, vec3 p, float L, float w, float steel, float gold) {
  float ww = w * mix(1., .80, clamp(p.y / L, 0., 1.)) * smoothstep(L, L - w * 2.6, p.y) + .002, x = abs(p.x);
  float bl = max((x / ww + abs(p.z) / (w * .42) - 1.) * w * .36, max(-p.y, p.y - L));
  bl = max(bl, -(length(vec2(p.x, abs(p.z) - w * .44)) - w * .20 + max(p.y - L * .72, 0.)));
  U(d, bl, int(steel));
  float cy = p.y + .02 - .55 * x * x; U(d, max(box(vec3(p.x, cy, p.z), vec3(w * 2.7, w * .34, w * .40)), -1.) - w * .14, int(gold));
  U(d, length(vec3(x - w * 2.85, cy, p.z)) - w * .56, int(gold));
  U(d, (cap(p, vec3(0., -.03, 0.), vec3(0., -L * .34, 0.), w * .34, w * .30) + .10 * w * sin(p.y / w * 9.)) * .8, 23);
  U(d, length(p - vec3(0., -L * .40, 0.)) - w * .62, int(gold));
}

/** 덫의 한쪽 턱 (이빨이 아래를 향한다): 반지름 r 의 반원 고리와 거기서 돋은 쇠이빨. odd = 이빨이 반 칸 어긋난 쪽 */
void jaw(inout float d, vec3 p, float r, bool odd, int rim) {
  float l = length(p.xy), k = r * .46;
  U(d, max(length(vec2(l - r, p.z * .8)) - r * .135, .10 * r - p.y), rim);
  U(d, max(length(vec2(l - r * 1.02, p.z - r * .10)) - r * .045, .10 * r - p.y), 3);
  float c = odd ? clamp(round(p.x / k), -1., 1.) * k : clamp(round(p.x / k - .5) + .5, -1.5, 1.5) * k;
  float top = sqrt(max(r * r - c * c, .01 * r * r)), tip = -.16 * r, t = clamp((p.y - tip) / (top - tip), 0., 1.), w = r * .215;
  float e = (abs(p.x - c) / w + abs(p.z - .02 * r) / (r * .20) - t) * w * .60;
  U(d, max(e, max(p.y - top, tip - p.y)), 7);
}

#if PART == 0
// uP: 0,1 반폭과 반높이, 2,3 귀, 4 두께, 5 테 굵기, 6 바탕(0 대리석 1 칠보 2 금 3 호박), 7 귀 장식, 8 볼록함, 9 달아오름
float gemAt(vec3 p, float i) { float o = uP[7]; vec2 q = abs(p.xy) - vec2(uP[0], uP[1]) + vec2(.245 * o); return cutGem(vec3(q, p.z - .035 * o), false, .105 * o, .105 * o, .055 * o); }
float map(vec3 p) {
  gM = 23; gI = 0.;
  float k = uP[5], D = uP[4], c = cbox(p.xy, vec2(uP[0], uP[1]), vec2(uP[2], uP[3])), d = 1e3; gC = c;
  // 옆면: 아래 받침테 + 몸통 + 위 테. 사이가 파여 두께가 읽힌다
  U(d, box2(vec2(c + .10 * k + .016, p.z + D * .5), vec2(.10 * k, D * .5)) - .012, 23);
  U(d, length(vec2(c + .055 * k, p.z + D)) - .055 * k, 3);
  // 위 테: 굵은 반달 몰딩 + 안쪽 가는 테
  U(d, length(vec2((c + .105 * k) * .86, p.z)) - .088 * k, 3);
  U(d, length(vec2(c + .275 * k, p.z + .006)) - .032 * k, 3);
  // 안쪽 바탕: 테보다 낮게 앉은 볼록한 판
  vec2 e = max(vec2(uP[0], uP[1]) - abs(p.xy) - .30 * k, 0.) * 5.5; float h = -.062 * k + uP[8] * (1. - exp(-e.x)) * (1. - exp(-e.y));
  U(d, max(c + .12 * k, max(p.z - h, -p.z - D)) * .92, uP[6] < .5 ? 20 : uP[6] < 1.5 ? 21 : uP[6] < 2.5 ? 24 : 21);
  if (uP[7] > .1) { // 귀 장식: 금테에 물린 작은 보석
    float o = uP[7]; vec2 q = abs(abs(p.xy) - vec2(uP[0], uP[1]) + vec2(.245 * o)); float g = (q.x + q.y) * .7071 - .080 * o;
    U(d, max(g - .02 * o, abs(p.z + .03) - .05) * .9, 3);
    U(d, length(vec2(g - .004, p.z - .032 * o)) - .026 * o, 3);
    U(d, gemAt(p, 0.), 22);
  }
  return d;
}
#elif PART == 1
// uP: 0 종류(0 빈 홈 1 홈에 박힌 보석 2 행동력 3 쓴 행동력 4 빈 증표 5 고른 증표 6 빈 함정 증표 7 고른 함정 증표), 1 안쪽 반지름
float gemAt(vec3 p, float i) { return i > .5 ? cutGem(p - vec3(0., -.20, .10) * uP[1], false, .13 * uP[1], .13 * uP[1], .06 * uP[1]) : cutGem((p - vec3(0., 0., uP[0] > 1.5 ? .03 : -.05)), true, uP[1] * (uP[0] > 1.5 ? .76 : .66), 0., uP[1] * .24); }
float map(vec3 p) {
  float R = uP[1], h = hexd(p.xy, R), d = 1e3; gM = 3; gI = 0.; gC = h; bool tok = uP[0] > 3.5, off = uP[0] == 3. || uP[0] == 4. || uP[0] == 6.;
  float w = tok ? .20 : .24, D = tok ? .20 : .24; int fr = off ? (tok ? 23 : 26) : 3;
  // 두꺼운 테: 바깥 받침, 몰딩, 안으로 기우는 벽
  float hole = max(hexd(p.xy, R * (1. - w) - .22 * max(-p.z, 0.)), -p.z - (tok ? .11 : .30));
  U(d, max(max(h + .02, abs(p.z + D * .5) - D * .5), -hole) * .85, 23);
  U(d, length(vec2(h + .045 * R, p.z + D)) - .055 * R, fr);
  U(d, length(vec2((h + .115 * R) * .84, p.z)) - .105 * R, fr);
  U(d, length(vec2(h + .245 * R, p.z + .012)) - .036 * R, fr);
  if (uP[0] > 5.5) {
    U(d, max(hexd(p.xy, R * .84), abs(p.z + .13) - .03), off ? 20 : 21);
    vec3 q = p - vec3(0., .13 * R, .03); q.yz = rot(.24) * q.yz; gQ = q; float r = .43 * R;
    jaw(d, q, r, false, off ? 26 : 23); jaw(d, q * vec3(1., -1., 1.), r, true, off ? 26 : 23);
    U(d, length(vec3(abs(q.x) - r * 1.03, q.y, q.z)) - r * .19, 3);
    return d;
  }
  if (tok) {
    U(d, max(hexd(p.xy, R * .84), abs(p.z + .13) - .03), 20);
    vec3 q = p - vec3(0., .06 * R, .05); q.yz = rot(.80) * q.yz; q.xz = rot(.0) * q.xz; gQ = q;
    U(d, crown(q, .36 * R, .46 * R, 7.), off ? 26 : 3);
    return d;
  }
  // 홈 바닥: 가늘게 새긴 별
  { float st = star4(p.xy, R * .62); U(d, max(hexd(p.xy, R), abs(p.z + .33) - .03 + .02 * smoothstep(.012, -.012, st)), st < 0. ? 27 : 20); }
  if (uP[0] == 1. || uP[0] == 2.) {
    U(d, gemAt(p, 0.), 22);
    // 여섯 꼭짓점의 발톱
    float a = atan(p.x, p.y), k = round(a / (PI / 3.)); vec2 c = rot(-k * PI / 3.) * p.xy; float rr = R * 1.1547;
    U(d, cap(vec3(c, p.z), vec3(0., rr * .84, .02), vec3(0., rr * .60, uP[0] > 1.5 ? .115 : .065), .080 * R, .050 * R), 3);
  }
  return d;
}
#elif PART == 2
// uP: 0 종류(0 왕관 보석 1 검 2 처형 3 뽑기 4 메모), 1 꺼짐
vec3 tilt(vec3 p) { if (uP[0] == 0.) return p; if (uP[0] == 1.) { p.xz = rot(-.42) * p.xz; return p; } if (uP[0] == 2.) { p.xy = rot(-PI / 4.) * p.xy; p.xz = rot(.40) * p.xz; return p; } p.xz = rot(-.38) * p.xz; p.yz = rot(.12) * p.yz; return p; }
float gemAt(vec3 p, float i) {
  if (uP[0] == 0.) return i > .5 ? cutGem(p - vec3(0., .225, .20), false, .045, .055, .03) : cutGem((p - vec3(0., -.175, 0.)) * vec3(1., 1., .9), false, .245, .285, .115);
  vec3 q = tilt(p); return uP[0] == 1. ? cutGem(q - vec3(0., -.19, .045), false, .052, .052, .03) : cutGem(q - vec3(0., -.185, .06), false, .062, .062, .035);
}
float map(vec3 p) {
  float d = 1e3; gM = 3; gI = 0.; gC = 0.; bool off = uP[1] > .5; vec3 q = tilt(p); gQ = q;
  if (uP[0] == 0.) {
    float l = length(vec2(.265, .305)); vec2 a = abs(p.xy - vec2(0., -.175)); float g = (a.x * .305 + a.y * .265 - .265 * .305) / l;
    U(d, length(vec2(g, p.z + .03)) - .034, off ? 26 : 3);
    U(d, gemAt(p, 0.), 22);
    vec3 c = p - vec3(0., .150, .10); c.yz = rot(.80) * c.yz; gQ = c; U(d, crown(c, .205, .25, 7.), off ? 26 : 3);
  } else if (uP[0] < 2.5) {
    bool big = uP[0] == 2.; vec3 s = q - vec3(0., big ? -.16 : -.165, 0.);
    if (uP[0] == 1.) sword(d, s, .64, .108, off ? 26. : 7., off ? 26. : 3.); else sword(d, s, .80, .128, 7., 3.);
    U(d, gemAt(p, 0.), 22);
  } else if (uP[0] == 3.) {
    // 유리구슬: 금 받침 고리, 앞면의 별, 오른쪽 아래의 더하기
    vec3 o = p - vec3(-.05, .05, 0.); gQ = o; U(d, length(o) - .33, 25);
    { vec3 e = o; e.yz = rot(.42) * e.yz; float st = star4(e.xy, .25); U(d, max((st + max(length(o) - .325, 0.) * 1.5) * .62, .30 - length(o)) + (o.z < 0. ? 1. : 0.), 3); }
    vec3 e = p - vec3(.265, -.235, .27); float pl = min(box2(e.xy, vec2(.135, .034)), box2(e.xy, vec2(.034, .135))); e.yz = rot(-.16) * e.yz; U(d, max(pl, abs(e.z) - .05) * .9 - .022, 3);
  } else {
    // 책갈피 표: 칠보판에 금테, 아래가 갈라진 모양
    vec2 u = q.xy; float n = max(box2(u, vec2(.22, .36)), (-u.y - .36 + (.22 - abs(u.x)) * .80) * .78); gC = n;
    U(d, max(n + .02, abs(q.z) - .045), 23);
    U(d, length(vec2(n + .022, abs(q.z) - .035)) - .034, 3);
    U(d, max(n + .03, abs(q.z) - .050), 21);
    float st = star4(u - vec2(0., .10), .155); U(d, max((st + max(abs(q.z) - .050, 0.) * 1.6) * .6, abs(q.z) - .12), 3);
  }
  return d;
}
#elif PART == 4
// 구슬을 무는 자물쇠. uP: 0 펼쳐진 정도(0 = 구멍 테 속에 접힘), 1 발톱이 닫힌 정도(0 = 활짝), 2 홈의 빛
float lk() { return mix(.22, 1., uP[0]); }
vec3 claw(vec3 p) { float s = PI / 3., k = round(atan(p.x, p.y) / s); p.xy = rot(-k * s) * p.xy; return p; }
float gemAt(vec3 p, float i) { float k = lk(); return cutGem((claw(p) - vec3(0., 1.02 + .235 * k, .10 * k)) / k, false, .085, .115, .05) * k; }
float map(vec3 p) {
  gM = 3; gI = 0.; gC = 0.; gQ = p; float d = 1e3, k = lk(), l = length(p.xy) - 1.02, a = atan(p.x, p.y), z = p.z;
  U(d, box2(vec2(l - .235 * k, z + .06 * k), vec2(.125, .07) * k) - .018 * k, 26);
  U(d, length(vec2(l - .085 * k, z - .015 * k)) - .044 * k, 3);
  U(d, length(vec2(l - .385 * k, z - .005 * k)) - .042 * k, 3);
  U(d, box2(vec2(l - .235 * k, z - .030 * k), vec2(.060, .010) * k), 23);
  U(d, box2(vec2(l - .235 * k, z - .040 * k), vec2(.020, .010) * k), 27);
  { float n = 6.2831853 / 42., t = a - round(a / n) * n; U(d, box(vec3((l + 1.02) * sin(t), (l + 1.02) * cos(t) - 1.02 - .440 * k, z + .05 * k), vec3(.040, .040, .05) * k) - .012 * k, 23); }
  // 발톱 여섯: 마디에서 꺾여 안으로 굽는다
  vec3 c = (claw(p) - vec3(0., 1.02 + .235 * k, .03 * k)) / k; float o = (1. - uP[1]) * 1.12; vec3 q = c; q.yz = rot(o) * q.yz;
  float body = smin(cap(q, vec3(0., 0., 0.), vec3(0., -.03, .20), .120, .115), cap(q, vec3(0., -.03, .20), vec3(0., -.25, .31), .115, .100), .05);
  body = smin(body, cap(q, vec3(0., -.25, .31), vec3(0., -.54, .18), .100, .018), .04);
  float ridge = cap(q, vec3(0., -.06, .33), vec3(0., -.36, .37), .030, .012);
  U(d, body * k * .9, 3); U(d, ridge * k * .9, 7);
  U(d, (length(vec2(length(c.yz) - .02, abs(c.x) - .135)) - .055) * k, 23);
  U(d, gemAt(p, 0.), 22);
  return d;
}
#elif PART == 5
// uP: 0 무엇(0 자물통, 1 옆으로 끝없이 이어지는 쇠사슬, 2 안내 화살표), 1 고리가 풀린 정도
float gemAt(vec3 p, float i) { return uP[0] > 1.5 ? cutGem(p - vec3(0., .02, .055), false, .235, .41, .13) : cutGem(p - vec3(0., .165, .285), false, .085, .11, .06); }
float link(vec3 p) { return length(vec2(length(vec2(max(abs(p.x) - .20, 0.), p.y)) - .165, p.z)) - .066 - .010 * smoothstep(.05, .0, abs(abs(p.x) - .10)); }
float map(vec3 p) {
  gM = 3; gI = 0.; gC = 0.; gQ = p; float d = 1e3;
  if (uP[0] > 1.5) {
    // 아래를 가리키는 금 화살촉에 자수정
    vec2 q = vec2(abs(p.x), p.y) - vec2(.41, .24); float c = max(dot(q, normalize(vec2(.92, -.41))), dot(q, normalize(vec2(.27, .41))));
    U(d, box2(vec2(max(c + .05, 0.), p.z + .05), vec2(.0, .09)) - .05, 23);
    U(d, length(vec2(c + .072, p.z - .07)) - .072, 3);
    U(d, length(vec2(c + .004, p.z + .05)) - .034, 3);
    U(d, gemAt(p, 0.), 22);
    return d;
  }
  if (uP[0] > .5) {
    const float P = 1.1; vec3 a = vec3(mod(p.x + P * .5, P) - P * .5, p.y, p.z), b = vec3(mod(p.x, P) - P * .5, p.z, p.y);
    U(d, link(a) * .85, 26); U(d, link(b) * .85, 26);
    return d;
  }
  // 몸통: 아래로 좁아지는 무쇠 방패에 금테를 두 겹
  vec3 b = p - vec3(0., -.36, 0.); float w = 1. + .16 * smoothstep(.15, -.80, b.y), c = cbox(vec2(b.x * w, b.y), vec2(.82, .68), vec2(.27, .27)) * .9; gC = c;
  U(d, box2(vec2(max(c + .06, 0.), p.z + .06), vec2(.0, .20)) - .05, 23);
  U(d, length(vec2(c + .075, p.z - .25)) - .082, 3);
  U(d, length(vec2(c + .215, p.z - .255)) - .026, 3);
  U(d, length(vec2(c - .004, p.z + .06)) - .040, 3);
  { vec2 q = abs(b.xy * vec2(w, 1.)) - vec2(.50, .35); U(d, length(vec3(q, p.z - .245)) - .062, 3); }
  // 가운데 육각 금판과 빛이 새는 열쇠 구멍
  { vec2 q = b.xy + vec2(0., .035); float h = hexd(q, .285), k = min(length(q - vec2(0., .055)) - .082, max(abs(q.x) - .030 - .10 * max(-q.y, 0.), max(q.y - .05, -q.y - .165)));
    U(d, max(max(c + .06, abs(p.z - .10) - .15), -max(k, .20 - p.z)), 26);
    U(d, max(max(h, abs(p.z - .26) - .055) - .010, -max(k, .20 - p.z)), 24);
    U(d, length(vec2(h + .010, p.z - .315)) - .040, 3);
    U(d, max(abs(k) - .016, abs(p.z - .322) - .012), 3);
    U(d, max(k - .02, abs(p.z - .215) - .010), 27); }
  // 위 귀의 보석과 물림쇠
  { vec2 q = abs(p.xy - vec2(0., .165)); float g = (q.x * .125 + q.y * .10 - .0125) / .160; U(d, box2(vec2(g, p.z - .27), vec2(.012, .05)) - .018, 3); U(d, gemAt(p, 0.), 22); }
  // 고리: 굵은 강철, 목에는 금 고리
  { vec3 h = p - vec3(0., .34 + .34 * uP[1], 0.); h.x += .45; h.xz = rot(.62 * uP[1]) * h.xz; h.x -= .45;
    float arc = h.y > 0. ? length(vec2(length(h.xy) - .45, h.z)) : length(vec2(abs(h.x) - .45, h.z)); float low = h.x > 0. ? .06 + .3 * (1. - uP[1]) : .70;
    U(d, max(arc - .118, -h.y - low), 7);
    vec2 n = vec2(length(vec2(abs(p.x) - .45, p.z)) - .135, p.y - .335); U(d, length(n * vec2(1., .8)) - .050, 3); }
  return d;
}
#else
// 초상화: 깊은 육각 벽감에서 두건 그림자가 몸을 내민다. uP: 0 고개 방향(1 오른쪽, -1 왼쪽)
const float FR = 1.17;
float gemAt(vec3 p, float i) { if (i > .5) return cutGem(vec3(abs(p.x) - FR - .02, p.y, p.z - .17), false, .115, .17, .06); return cutGem(p - vec3(0., FR * 1.1547 + .02, .17), false, .17, .215, .08); }
float map(vec3 p) {
  float d = 1e3, h = hexd(p.xy, FR), ax = abs(p.x); gM = 3; gI = 0.; gC = h;
  // 벽감
  U(d, max(max(h, abs(p.z + .32) - .36), -max(hexd(p.xy, .97 - .10 * max(-p.z, 0.)), -p.z - .60)) * .9, 23);
  { float a = atan(p.x, p.y + .1), k = smoothstep(.1, .9, sin(a * 20.)); U(d, max(hexd(p.xy, 1.), abs(p.z + .64) - .05 + .016 * k), 21); }
  // 액자: 받침테, 굵은 몰딩, 구슬 띠, 안쪽 테
  U(d, box2(vec2(h + .02, p.z + .55), vec2(.02, .10)) - .035, 3);
  U(d, length(vec2((h + .060) * .84, p.z - .05)) - .070, 3);
  U(d, box2(vec2(h + .15, p.z + .02), vec2(.06, .05)), 23);
  U(d, length(vec2(h + .222, p.z - .040)) - .032, 3);
  { float a = atan(p.x, p.y), k = round(a / (PI / 3.)); vec2 c = rot(-(floor(a / (PI / 3.)) + .5) * PI / 3.) * p.xy; float s = .0935, x = abs(c.x) < .60 ? c.x - s * round(c.x / s) : c.x; U(d, length(vec3(x, c.y - FR + .158, p.z - .050)) - .036, 3); }
  // 네 귀의 갈고리 장식과 보석 받침
  for (int i = 0; i < 2; i++) {
    float s = i == 0 ? 1. : -1.; vec3 q = vec3(ax, p.y * s, p.z - .02); vec2 c = q.xy - vec2(.82, 1.29); float r = length(c), an = atan(c.y, c.x);
    float t = clamp((an + 2.5) / 2.9, 0., 1.); if (an < -2.5 || an > .4) t = an < -2.5 ? 0. : 1.;
    float arc = length(vec2(r - .33, q.z)) - mix(.080, .020, t); arc = max(arc, max(-(an + 2.75) * r, (an - .4) * r)); U(d, arc * .75, 3); U(d, length(vec3(c - .33 * vec2(-.80, -.60), q.z - .01)) - .105, 3);
  }
  { vec3 q = p - vec3(0., FR * 1.1547 + .02, .10); float g = (abs(q.x) * .245 + abs(q.y) * .20 - .20 * .245) / length(vec2(.20, .245)); U(d, box2(vec2(g, q.z), vec2(.018, .10)) - .022, 3); U(d, gemAt(p, 0.), 22, 0.); }
  { vec3 q = vec3(ax - FR - .02, p.y, p.z - .10); float g = (q.x * sign(q.x) * .20 + abs(q.y) * .145 - .145 * .20) / length(vec2(.145, .20)); U(d, box2(vec2(g, q.z), vec2(.014, .10)) - .020, 3); U(d, gemAt(p, 1.), 22, 1.); }
  // 흉상
  {
    const float s = 1.62; vec3 k = p - vec3(0., -.02, -.34); k.xz = rot(.36 * uP[0]) * k.xz; k = k / s + vec3(0., 3.46, 0.); float sx = k.x < 0. ? -1. : 1.; k.x = abs(k.x); gQ = k;
    int keep = gM; float ki = gI; gM = 4; float b = knight(k, .35) * s; int bm = gM; float bi = gI;
    b = max(b, max(ax - .97, ax * .5 - p.y * .8660254 - .97)); b = max(b, -.58 - p.z); b = max(b, (p.z - mix(-.02, .75, smoothstep(-.80, -.15, p.y))) * .7);
    if (b < d) { d = b; gM = bm; gI = bi; } else { gM = keep; gI = ki; }
  }
  // 이름표 자리: 금테 두른 작은 판
  { vec3 q = p - vec3(0., -1.19, .22); float c = cbox(q.xy, vec2(.43, .19), vec2(.13, .19)); U(d, box2(vec2(c + .10, q.z), vec2(.10, .07)) - .01, 23); U(d, length(vec2(c + .035, q.z - .06)) - .040, 3); U(d, max(c + .03, q.z - .075 - .045 * (1. - exp(-7. * max(.43 - abs(q.x), 0.))) * (1. - exp(-9. * max(.19 - abs(q.y), 0.)))) * .9, 24); }
  return d;
}
#endif

/** 촬영장: 왼쪽 위 창빛, 왼쪽 푸른 틈, 오른쪽 촛불, 아래의 보랏빛 */
vec3 sky(vec3 rd, bool direct) {
  vec2 s = rd.xy / max(rd.z + 1.15, .05);
  vec3 c = mix(vec3(.020, .014, .042), vec3(.13, .105, .22), smoothstep(-.7, 1., rd.y));
  c += vec3(1.05, 1., .95) * 3.0 * smoothstep(.12, .0, box2(s - vec2(-.26, .56), vec2(.40, .10)));
  c += vec3(.52, .60, 1.) * 2.3 * smoothstep(.10, .0, box2(s - vec2(-.92, -.05), vec2(.05, .48)));
  c += vec3(1., .70, .40) * 2.5 * smoothstep(.10, .0, box2(s - vec2(.90, .06), vec2(.07, .42)));
  c += vec3(.95, .82, .70) * .20 * exp(-dot(s - vec2(.0, .26), s - vec2(.0, .26)) * 3.2);
  c += vec3(.60, .38, 1.) * .60 * smoothstep(.22, .0, abs(s.y + .62)) * smoothstep(1., .2, abs(s.x));
  return c;
}
vec3 gemN(vec3 p, float i) { vec3 n = vec3(0.); for (int j = 0; j < 4; j++) { vec3 k = .5773 * (2. * vec3((((j + 3) >> 1) & 1), ((j >> 1) & 1), (j & 1)) - 1.); n += k * gemAt(p + k * .0012, i); } return normalize(n); }
/** 보석 속: 굴절해 들어간 빛이 뒷면에서 되튀어 나올 때까지 따라간다. 뒤에는 금박이 받친다 */
vec3 gemLight(vec3 p, vec3 n, vec3 rd, float i) {
  vec3 r = refract(rd, n, 1. / 1.72), q = p - n * .003, T = vec3(1.), c = vec3(0.); vec3 ab = -log(clamp(uTint, .02, .98)) * 2.3;
  for (int b = 0; b < 6; b++) {
    float t = .004, e; for (int j = 0; j < 36; j++) { e = -gemAt(q + r * t, i); if (e < .0006) break; t += max(e, .001); }
    q += r * t; T *= exp(-ab * t); vec3 m = gemN(q, i), o = refract(r, -m, 1.72);
    if (dot(o, o) > 0.) { float f = .07 + .93 * pow(1. - abs(dot(r, m)), 5.); vec3 s = o.z < -.05 ? uHot * (.25 + 1.5 * pow(max(dot(o, normalize(vec3(-.35, .5, -.8))), 0.), 3.)) : sky(o, true) * 1.5; c += T * (1. - f) * s; T *= f; }
    r = reflect(r, m); q -= m * .003;
  }
  return c;
}

Mat material(vec3 p, vec3 n, int m, float i) {
  Mat r = Mat(vec3(.02), .4, 0., vec3(0.), 0., 0., vec3(8.));
#ifdef ORTHO
  vec3 rd = normalize(uAt - uEye);
#else
  vec3 rd = normalize(p - uEye);
#endif
  float nv = max(-dot(n, rd), 0.), g = fbm(p * 4.), f = fbm(p * vec3(48.));
  if (m == 3) { r.metal = 1.; r.alb = mix(vec3(.80, .46, .120), vec3(.95, .62, .20), smoothstep(.28, .64, g)); r.rough = .13 + .13 * f; r.bump = .0009; r.seed = vec3(24.); }
  else if (m == 23) { r.metal = 1.; r.alb = mix(vec3(.30, .145, .048), vec3(.46, .25, .080), g); r.rough = .30 + .2 * f; r.bump = .002; r.seed = vec3(20.); }
  else if (m == 26) { r.metal = 1.; r.alb = mix(vec3(.16, .15, .19), vec3(.42, .40, .50), g); r.rough = .34 + .2 * f; r.bump = .003; r.seed = vec3(18.); }
  else if (m == 7) { r.metal = 1.; r.alb = vec3(.80, .83, .92) * mix(.80, 1.05, g); r.rough = .10 + .12 * f; }
  else if (m == 24) { r.metal = 1.; r.alb = mix(vec3(.74, .39, .085), vec3(.92, .57, .17), smoothstep(.25, .65, fbm(p * vec3(1.3, 2.6, 2.)))); r.rough = .26 + .16 * f; r.bump = .0022; r.seed = vec3(4.5, 11., 9.); }
  else if (m == 20) {
    // 판과 같은 검보라 대리석
    vec3 q = p * vec3(1.05, 1.5, 1.5) + 3.; float w = fbm(q * 1.5), v = fbm(q * 1.5 + w * 1.8), ve = smoothstep(.045, .0, abs(v - .49)), v2 = smoothstep(.03, .0, abs(fbm(q * 3.1 + 9.) - .5));
    r.alb = mix(vec3(.006, .004, .015), vec3(.030, .015, .072), smoothstep(.35, .7, w)) + vec3(.20, .085, .46) * ve * .30 + vec3(.20, .10, .40) * v2 * .10;
    r.rough = .12 + .14 * f; r.coat = .55; r.bump = .0009; r.seed = vec3(9.);
#if PART == 0
    r.alb = mix(r.alb, uTint * (.10 + .55 * w * w), .72 * step(.001, uTint.x + uTint.y + uTint.z)); r.emit = uHot * uP[9] * smoothstep(1.1, .0, length(p.xy / vec2(uP[0], uP[1]))) * (.25 + .9 * ve);
#elif PART == 1
    if (uP[0] == 5.) r.emit = vec3(.30, .125, .018) * exp(-dot(p.xy - vec2(0., .08), p.xy - vec2(0., .08)) * 5.);
#endif
  } else if (m == 21) {
    float cl = fbm(p * vec3(1.6, 3.2, 3.)), sh = pow(1. - nv, 2.);
    r.alb = uTint * (.55 + .9 * cl); r.rough = .10 + .06 * f; r.coat = 1.; r.emit = uTint * uTint * .22 * cl;
#if PART == 0
    if (uP[6] > 2.5) { float e = length(p.xy / vec2(uP[0], uP[1])); r.alb = uTint * (.35 + .7 * cl); r.emit = uHot * vec3(1., .75, .5) * (.015 + .15 * smoothstep(.40, .74, cl)) * smoothstep(1.25, .1, e); }
#elif PART == 3
    r.emit = uTint * (1.5 * exp(-dot(p.xy - vec2(0., .15), p.xy - vec2(0., .15)) * 1.5)); r.coat = .4;
#endif
  } else if (m == 22) {
    r.alb = uTint * .06; r.rough = .03; r.coat = 1.; r.emit = gemLight(p, n, rd, i);
#if PART == 1
    if (uP[0] == 2.) r.emit = r.emit * 1.35 + uTint * .22;
#elif PART == 2
    if (uP[1] > .5) r.emit *= .10;
#elif PART == 4
    r.emit *= .45 + 1.1 * uP[2];
#endif
  } else if (m == 25) {
    // 유리구슬: 속의 푸른 성운과 가장자리 빛
    vec3 q = gQ * 3.4; float w = fbm(q + 2.), v = fbm(q * 1.4 + w * 2.4), e = pow(1. - nv, 2.4);
    r.alb = vec3(.02, .03, .09); r.rough = .03; r.coat = 1.; r.emit = mix(vec3(.004, .010, .085), vec3(.05, .22, .95), smoothstep(.40, .66, v)) * (1. - .80 * e) * .90 + vec3(.40, .22, 1.) * smoothstep(.52, .72, w) * .55 + vec3(.20, .42, 1.) * e * .55;
  } else if (m == 27) { r.alb = vec3(.05, .03, .12); r.rough = .2; r.emit = vec3(.20, .09, .55) * (uP[0] == 3. ? .05 : .12); }
#if PART == 5
  if (m == 27) r.emit = vec3(.95, .42, 2.1) * (uP[1] > .5 ? .25 : 1.);
  if (m == 22) r.emit *= 1.5;
  if (m == 26) { r.alb *= uP[0] > .5 ? 1.5 : .62; r.rough = .26 + .16 * f; }
#endif
#if PART == 4
  if (m == 27) r.emit = mix(vec3(.30, .12, .9), vec3(1.6, .85, .30), min(uP[2], 1.)) * (.10 + 1.15 * uP[2]);
#endif
  else if (m == 4 || m == 13) {
    // 벨벳 망토: 비스듬히 볼수록 결이 밝다
    float nap = fbm(gQ * vec3(8., 5., 8.)), s = pow(1. - nv, 2.); float br = smoothstep(.03, .0, star4(fract(vec2(atan(gQ.x, gQ.z) * 2.2, gQ.y * 3.4) + .5 * floor(gQ.y * 3.4)) - .5, .34)); r.alb = uTint * mix(.10, .42, nap) * (m == 13 ? .35 : 1.) * (1. + .9 * br) + uHot * s * .16 * (.3 + .9 * nap); r.rough = .72; r.bump = .0030; r.seed = vec3(26.);
  } else if (m == 5) { r.alb = vec3(.003); r.rough = 1.; }
  else if (m == 6) { r.alb = vec3(.1); r.rough = .1; r.emit = i > 1.5 || gQ.y < 3.1 ? uHot * .5 : uHot * 8.; if (gQ.y < 3.1) { r.alb = uTint * .3; r.rough = .04; r.coat = 1.; } }
  return r;
}

vec3 pickLight(vec3 p, out vec3 L, out float dist) {
  vec4 r = rnd4(), s = rnd4(); float ph = 6.2832 * s.x, z = 1. - 2. * s.y, q = sqrt(max(0., 1. - z * z)); vec3 sp = vec3(q * cos(ph), z, q * sin(ph)), at, I; float pr;
  if (r.x < .50) { at = vec3(-6.5, 10., 11.) + sp * 1.6; I = vec3(1., .95, .90) * 330.; pr = .50; }
  else if (r.x < .72) { at = vec3(11., 3.2, 7.) + sp * 1.2; I = vec3(1., .60, .28) * 130.; pr = .22; }
  else if (r.x < .90) { at = vec3(-10., -2.5, 3.) + sp * 1.2; I = vec3(.40, .38, 1.) * 130.; pr = .18; }
#if PART == 3
  else { at = vec3(0., .55, -.40) + sp * .08; I = uHot * .55; pr = .10; }
#else
  else { at = vec3(2., -9., 5.) + sp * 1.2; I = vec3(.92, .60, .62) * 210.; pr = .10; }
#endif
  vec3 v = at - p; float d2 = dot(v, v); dist = sqrt(d2); L = v / dist; return I / max(d2, .02) / pr;
}
