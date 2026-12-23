// 경로 추적기 공통부: 난수, 노이즈, 거리장 도구, 빛 계산. 장면(hall.glsl / rank.glsl)이 map / material / sky / light 를 채운다.
precision highp float;
precision highp int;
out vec4 o;
uniform vec2 uRes;
uniform int uFrame;
uniform vec3 uEye, uAt;
uniform float uFov;    // 화면 절반 폭의 기울기
uniform vec2 uShift;   // 렌즈 밀기 (세로선을 세운 채 구도만 옮긴다)
uniform vec2 uLens;    // 조리개 반지름, 초점 거리
uniform float uL[8];   // 빛 세기: 달, 정면, 파랑 / 빨강, 가운데 별, 구슬, 초, 안개 농도, 하늘
uniform float uE[5];   // 스스로 빛나는 것의 세기: 색유리, 두 기사의 보석, 구슬, 가운데 별, 초
#define FOG uL[6]
const float PI = 3.14159265;

uvec4 S;
uvec4 pcg(uvec4 v) {
  v = v * 1664525u + 1013904223u;
  v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z;
  v ^= v >> 16u;
  v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z;
  return v;
}
vec4 rnd4() { S = pcg(S); return vec4(S >> 8u) / 16777216.; }

float h11(float n) { n = fract(n * .1031); n *= n + 33.33; return fract((n + n) * n); }
float h21(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float h31(vec3 p) { p = fract(p * .1031); p += dot(p, p.zyx + 31.32); return fract((p.x + p.y) * p.z); }
float noise(vec3 x) {
  vec3 i = floor(x), f = fract(x); f = f * f * (3. - 2. * f);
  return mix(mix(mix(h31(i), h31(i + vec3(1, 0, 0)), f.x), mix(h31(i + vec3(0, 1, 0)), h31(i + vec3(1, 1, 0)), f.x), f.y),
             mix(mix(h31(i + vec3(0, 0, 1)), h31(i + vec3(1, 0, 1)), f.x), mix(h31(i + vec3(0, 1, 1)), h31(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
float fbm(vec3 p) { float s = 0., a = .5; for (int i = 0; i < 5; i++) { s += a * noise(p); p = p * 2.03 + 17.1; a *= .5; } return s; }

mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
float box(vec3 p, vec3 b) { vec3 q = abs(p) - b; return length(max(q, 0.)) + min(max(q.x, max(q.y, q.z)), 0.); }
float box2(vec2 p, vec2 b) { vec2 q = abs(p) - b; return length(max(q, 0.)) + min(max(q.x, q.y), 0.); }
float cap(vec3 p, vec3 a, vec3 b, float ra, float rb) { vec3 pa = p - a, ba = b - a; float h = clamp(dot(pa, ba) / dot(ba, ba), 0., 1.); return length(pa - ba * h) - mix(ra, rb, h); }
float smin(float a, float b, float k) { float h = max(k - abs(a - b), 0.) / k; return min(a, b) - h * h * k * .25; }
float smax(float a, float b, float k) { return -smin(-a, -b, k); }
float octa(vec3 p, vec3 r) { p = abs(p); vec3 n = normalize(1. / r); return dot(p - vec3(r.x, 0, 0), n); }
float ell(vec3 p, vec3 r) { float k = length(p / r); return k * (k - 1.) / length(p / (r * r)); }
/** 뾰족한 아치 구멍 (안쪽이 음수): 반폭 w, 시작 높이 y0, 원호 반지름 R */
float arch(vec2 p, float w, float y0, float R) { p.x = abs(p.x); return p.y < y0 ? p.x - w : length(vec2(p.x + R - w, p.y - y0)) - R; }

int gM;      // map 이 고른 재질
float gI;    // 재질 안의 번호
void U(inout float d, float e, int m) { if (e < d) { d = e; gM = m; } }
void U(inout float d, float e, int m, float i) { if (e < d) { d = e; gM = m; gI = i; } }

struct Mat { vec3 alb; float rough, metal; vec3 emit; float coat, bump; vec3 seed; };
float map(vec3 p);
Mat material(vec3 p, vec3 n, int m, float i);
vec3 sky(vec3 rd, bool direct);
/** 빛 하나를 골라 준다: L = 방향, dist = 거리, 돌려주는 값 = 세기 / 뽑힐 확률 */
vec3 pickLight(vec3 p, out vec3 L, out float dist);
const float FAR = 60.;

/** 거리장 걷기. 그림자 줄도 이 함수 하나만 쓴다 (컴파일을 가볍게) */
float march(vec3 ro, vec3 rd, float tmax) {
  float t = 0., d;
  for (int i = 0; i < STEPS; i++) {
    d = map(ro + rd * t);
    if (d < .00035 * (1. + t)) return t;
    t += d;
    if (t > tmax) return tmax;
  }
  return d < .02 * (1. + t * .2) ? t : tmax;
}
vec3 normalAt(vec3 p, float e) {
  vec3 n = vec3(0.);
  for (int i = 0; i < 4; i++) { vec3 k = .5773 * (2. * vec3((((i + 3) >> 1) & 1), ((i >> 1) & 1), (i & 1)) - 1.); n += k * map(p + k * e); }
  return normalize(n);
}
vec3 bumpN(vec3 p, vec3 n, vec3 seed, float k) {
  const vec2 e = vec2(.004, 0.);
  float c = fbm(p * seed);
  vec3 g = vec3(fbm((p + e.xyy) * seed) - c, fbm((p + e.yxy) * seed) - c, fbm((p + e.yyx) * seed) - c) / e.x;
  return normalize(n - k * (g - n * dot(g, n)));
}
void basis(vec3 n, out vec3 a, out vec3 b) { a = normalize(abs(n.y) < .9 ? cross(n, vec3(0, 1, 0)) : cross(n, vec3(1, 0, 0))); b = cross(n, a); }
float hg(float c, float g) { float g2 = g * g; return (1. - g2) / (4. * PI * pow(1. + g2 - 2. * g * c, 1.5)); }

vec4 trace(vec3 ro, vec3 rd) {
  vec3 T = vec3(1.), C = vec3(0.);
  bool direct = true;   // 눈이나 매끈한 반사에서 곧장 온 줄
  float alpha = 1.;
  for (int b = 0; b < BOUNCES; b++) {
    vec4 r1 = rnd4(), r2 = rnd4();
    float t = march(ro, rd, FAR);
    float fog = FOG > 0. ? -log(1. - r1.x) / FOG : 1e9;
    bool vol = fog < t && ro.z + rd.z * fog < 20.8;   // 안개는 건물 안에만
    vec3 P, N, L, w; float dist; Mat m;
    if (!vol) {
      if (t >= FAR) { if (b == 0 && CLEAR) { alpha = 0.; break; } C += T * sky(rd, direct); break; }
      P = ro + rd * t;
      N = normalAt(P, .0006 * (1. + t));
      map(P); int id = gM; float gi = gI;
      m = material(P, N, id, gi);
      if (direct) C += b == 0 ? m.emit : min(T * m.emit, vec3(CLAMP * .35));
      if (m.bump > 0.) N = bumpN(P, N, m.seed, m.bump);
      if (dot(N, rd) > 0.) N = normalize(N - 1.02 * dot(N, rd) * rd);
    } else P = ro + rd * fog;
    // 고른 빛 하나를 향해 그림자 줄을 쏜다
    vec3 E = pickLight(P, L, dist);
    vec3 so = vol ? P : P + N * .004 * (1. + t * .1);
    float vis = 0.;
    if (max(E.x, max(E.y, E.z)) > 1e-6 && (vol || dot(N, L) > 0.)) vis = march(so, L, dist) >= dist ? exp(-FOG * min(dist, 30.)) : 0.;
    if (vol) {
      C += T * E * vis * hg(dot(rd, L), .55) * .95;
      // 흩어진 줄은 확률로 이어 간다
      if (r1.w > .5) break;
      T *= 1.9; direct = false; ro = P;
      float z = 1. - 2. * r2.x, ph = 2. * PI * r2.y, s = sqrt(max(0., 1. - z * z)); rd = vec3(s * cos(ph), s * sin(ph), z);
      continue;
    }
    vec3 V = -rd; float nv = max(dot(N, V), 1e-3), a = max(m.rough * m.rough, .0025);
    vec3 F0 = mix(vec3(.04), m.alb, m.metal), dif = m.alb * (1. - m.metal);
    if (vis > 0.) {
      vec3 H = normalize(L + V); float nl = max(dot(N, L), 0.), nh = max(dot(N, H), 0.), vh = max(dot(V, H), 0.);
      float a2 = max(a * a, 2e-4), q = nh * nh * (a2 - 1.) + 1., D = a2 / (PI * q * q), k = a * .5, G = 1. / ((nl * (1. - k) + k) * (nv * (1. - k) + k) * 4.);
      vec3 F = F0 + (1. - F0) * pow(1. - vh, 5.);
      vec3 f = dif / PI * (1. - F) + min(F * D * G, vec3(60.));
      if (m.coat > 0.) { float c2 = 2.5e-3, qq = nh * nh * (c2 - 1.) + 1.; f += m.coat * (.04 + .96 * pow(1. - vh, 5.)) * min(c2 / (PI * qq * qq) * .25, 40.); }
      C += min(T * E * vis * nl * f, vec3(b == 0 ? CLAMP : CLAMP * .22));
    }
    // 다음 줄: 거울 반사 / 난반사
    vec3 A, Bn; basis(N, A, Bn);
    vec3 Fv = F0 + (1. - F0) * pow(1. - nv, 5.) * (1. - m.rough * .7);
    if (m.coat > 0.) Fv = max(Fv, vec3(m.coat * (.04 + .96 * pow(1. - nv, 5.))));
    float ps = clamp(max(Fv.x, max(Fv.y, Fv.z)) / (max(Fv.x, max(Fv.y, Fv.z)) + max(dif.x, max(dif.y, dif.z)) + 1e-4), .05, 1.);
    if (r1.y < ps) {
      float aa = m.coat > .5 ? .0025 : a, ph = 2. * PI * r2.x, c = sqrt((1. - r2.y) / (1. + (aa * aa - 1.) * r2.y)), s = sqrt(max(0., 1. - c * c));
      vec3 H = normalize(A * (s * cos(ph)) + Bn * (s * sin(ph)) + N * c);
      rd = reflect(rd, H); if (dot(rd, N) <= 0.) break;
      T *= Fv / ps; direct = a < .06 || m.coat > .5;
    } else {
      float ph = 2. * PI * r2.x, r = sqrt(r2.y);
      rd = normalize(A * (r * cos(ph)) + Bn * (r * sin(ph)) + N * sqrt(max(0., 1. - r2.y)));
      T *= dif * (1. - Fv) / (1. - ps); direct = false;
    }
    ro = P + N * .004 * (1. + t * .1);
    if (b > 1) { float q = clamp(max(T.x, max(T.y, T.z)), .05, 1.); if (r2.w > q) break; T /= q; }
  }
  return vec4(min(C, vec3(CLAMP)), alpha);
}

uniform int uPart;
/** 게임에서 빛을 새로 비출 때 쓰는 정보. 0: r = 깊이(로그, 1.5 ~ 24), g = 하늘, b = 매끈함 / 1: 면 방향 / 2: 재질 색(제곱근) */
vec4 survey(vec3 ro, vec3 rd) {
  float t = march(ro, rd, FAR); if (t >= FAR) return uPart == 0 ? vec4(1., 1., 0., 1.) : uPart == 1 ? vec4(.5, .5, 0., 1.) : vec4(0., 0., 0., 1.);
  vec3 p = ro + rd * t, n = normalAt(p, .0006 * (1. + t)); map(p); int id = gM; float gi = gI; Mat m = material(p, n, id, gi); if (m.bump > 0.) n = bumpN(p, n, m.seed, m.bump);
  return vec4(uPart == 0 ? vec3(clamp(log(max(p.z - ro.z, 1.5) / 1.5) / log(16.), 0., 1.), 0., 1. - m.rough) : uPart == 1 ? n * .5 + .5 : sqrt(m.alb), 1.);
}
void main() {
  S = uvec4(uvec2(gl_FragCoord.xy), uint(uFrame), 7u);
  vec4 r = rnd4(), l = rnd4();
  // 픽셀 안에서 삼각 분포로 흩뿌려 계단을 없앤다
  vec2 j = vec2(r.x + r.y, r.z + r.w) - 1.;
  vec2 q = ((gl_FragCoord.xy + j * .85) / uRes * 2. - 1.) * vec2(1., uRes.y / uRes.x) + uShift;
#ifdef ORTHO
  { // 나란한 눈길: 늘여 쓰는 그림이라 자리마다 기울기가 같아야 한다. uFov = 화면 절반 폭
    vec3 f = normalize(uAt - uEye), rt = normalize(cross(f, vec3(0, 1, 0))), up = cross(rt, f); o = trace(uEye + (rt * q.x + up * q.y) * uFov, f); return; }
#endif
  vec3 f = normalize(uAt - uEye), rt = normalize(cross(vec3(0, 1, 0), f)), up = cross(f, rt);
#ifdef UPRIGHT
  rt = -rt; up = cross(rt, f); // 앞에서 뒤를 볼 때 좌우가 뒤집히지 않게
#endif
  vec3 d = f + rt * q.x * uFov + up * q.y * uFov;
  vec2 k = sqrt(l.x) * uLens.x * vec2(cos(6.2832 * l.y), sin(6.2832 * l.y));
  vec3 off = rt * k.x + up * k.y;
  o = INFO ? survey(uEye, normalize(d)) : trace(uEye + off, normalize(d * uLens.y - off));
}
