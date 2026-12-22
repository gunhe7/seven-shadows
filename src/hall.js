// 홈 배경: 구워 둔 달의 성소(tools/bake-scene.html)에 WebGL2 로 숨을 불어넣는다.
// 그림마다 깊이 / 면 방향 / 재질 색이 있어서, 날아다니는 구슬 빛이 기둥과 망토를 실제로 비추고 그 뒤로 숨는다.
// - 가운데 원판이 천천히 돌고, 살 사이로 새는 별빛과 달빛 줄기가 함께 돈다
// - 일곱 구슬이 차례로 원판을 떠나 회랑을 한 바퀴 돌고 제자리로 돌아온다
// - 말없이 선 열 그림자가 하나씩 눈을 뜬다. 가끔 모두 눈을 감고, 단 둘만 금빛으로 뜬다 (숨은 진짜)
// WebGL2 가 없거나 움직임 줄이기를 켰으면 구운 그림만 쓴다.
import { asset } from './icons.js';

const TAU = Math.PI * 2;
const EYE_Y = 1.75;
const RING = [0, 4.25, 12.7]; // 원판 가운데
const DAIS = [0, 12.7];
const ORB = [[0.62, 0.16, 1], [0.12, 0.42, 1], [0.05, 0.78, 0.8], [0.16, 0.85, 0.3], [1, 0.62, 0.1], [1, 0.3, 0.08], [1, 0.06, 0.12]];
// 그림자들이 선 자리 (tools/scene/hall.glsl 의 SH 와 같다)
const SHADES = [[0.64, 0.02, 17.3], [1.8, 0.06, 16.9], [2.92, 0, 16.3], [3.98, 0.04, 15.4], [5.05, 0, 9.25]];
const LIGHTS = 6; // 구슬 넷 + 두 기사
const MAX = 1400; // 한 번에 그리는 빛점
const F = 11; // 빛점 하나의 값: 자리 3, 크기, 색 3, 모양, 기울기, 늘임, 뒤에 숨는지

const COMMON = `#version 300 es
precision highp float;
const float FOV=.78,SHY=.128,ASP=.551042,Z0=12.7;
vec2 uvOf(vec2 t){ t/=FOV; t.y=(t.y-SHY)/ASP; return t*.5+.5; }
vec2 tanOf(vec2 u){ u=u*2.-1.; return vec2(u.x,u.y*ASP+SHY)*FOV; }
float zOf(float r){ return 1.5*exp2(4.*r); }
`;
const QUAD = `#version 300 es
out vec2 v; void main(){ vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2); v=p; gl_Position=vec4(p*2.-1.,0.,1.); }`;

/** 1. 빛줄기 (작은 그림): r = 달빛, g = 원판 살 사이로 새는 별빛 */
const RAYS = COMMON + `
in vec2 v; out vec4 o; uniform sampler2D uDep,uWheel; uniform float uA,uT;
float wheel(vec2 t){ vec2 q=(t-vec2(0.,2.5/Z0))/.186; if(dot(q,q)>1.) return 0.; float c=cos(uA),s=sin(uA); return texture(uWheel,vec2(c*q.x-s*q.y,s*q.x+c*q.y)*.5+.5).a; }
float hash(vec2 p){ return fract(52.9829189*fract(dot(p,vec2(.06711056,.00583715)))); }
void main(){
  vec2 t=tanOf(v),m=vec2(0.,.238),c=vec2(0.,2.5/Z0); float j=hash(gl_FragCoord.xy),r=0.,g=0.,w=0.;
  for(int i=0;i<30;i++){ float k=(float(i)+j)/30.; vec2 q=mix(t,m,k); float a=mix(.35,1.,k);
    r+=texture(uDep,uvOf(q)).g*(1.-wheel(q))*(.06+smoothstep(.17,.09,length(q-m)))*a; w+=a; }
  for(int i=0;i<30;i++){ float k=(float(i)+j)/30.; vec2 q=mix(t,c,k*.93); g+=length(q-c)<.02?1.:1.-wheel(q); }
  float d=length(t-c); g=smoothstep(.45,1.,g/30.)*exp(-d*3.6)*smoothstep(.015,.09,d);
  o=vec4(r/w,g,0.,1.); }`;

/** 2. 장면 합치기 */
const SCENE = COMMON + `
in vec2 v; out vec4 o;
uniform sampler2D uBase,uDep,uNor,uAlb,uWheel,uRay,uNoise;
uniform vec2 uEye; uniform float uT,uA,uCandle,uOrb[7]; uniform vec3 uLp[${LIGHTS}],uLc[${LIGHTS}];
const vec3 OC[7]=vec3[7](${ORB.map((c) => `vec3(${c.map((x) => x.toFixed(3))})`).join(',')});
void main(){
  vec2 T=tanOf(v),S=T; float z=Z0;
  for(int i=0;i<3;i++){ z=zOf(texture(uDep,uvOf(S)).r); S=T+uEye*(1./z-1./Z0); }
  vec2 u=uvOf(S); vec3 b=texture(uBase,u).rgb,g=texture(uDep,u).rgb,n=normalize(texture(uNor,u).rgb*2.-1.001),al=texture(uAlb,u).rgb; al*=al;
  float sky=g.g,gl=g.b; vec3 c=b*b,P=vec3(S.x*z,S.y*z+${EYE_Y},z),V=normalize(vec3(0.,${EYE_Y},0.)-P);
  // 달을 스치는 구름
  float c1=texture(uNoise,S*vec2(.55,1.5)+vec2(uT*.0042,.1)).r,c2=texture(uNoise,S*vec2(1.3,3.4)+vec2(uT*.0075,.6)).g,cl=smoothstep(.40,.68,c1*.65+c2*.35),md=length(S-vec2(0.,.238));
  c=mix(c,c*mix(1.12,.30,cl)+vec3(.20,.17,.42)*cl*(1.-cl)*1.5*exp(-md*7.),sky);
  float in0=1.-sky;
  // 촛불은 흔들린다
  vec2 dp=P.xz-vec2(${DAIS.map((x) => x.toFixed(1))}); c*=1.+uCandle*in0*exp(-dot(dp,dp)*.075-max(P.y,0.)*.22);
  // 날아다니는 빛과 두 기사의 칼빛
  vec3 li=vec3(0.);
  for(int i=0;i<${LIGHTS};i++){ vec3 L=uLp[i]-P; float d2=dot(L,L),d=sqrt(d2); L/=d; float nl=max(dot(n,L)*.8+.2,0.),at=1./(d2+.22);
    float sp=pow(max(dot(n,normalize(L+V)),0.),mix(10.,160.,gl*gl))*mix(.04,1.5,gl*gl); li+=uLc[i]*at*(al*nl*1.5+sp*(.05+al)); }
  c+=li*in0*(1.-min(c,.9));
  // 바닥을 기는 안개: 깊이가 다른 다섯 겹
  for(int i=0;i<5;i++){ float zi=17.5-float(i)*3.1; vec2 w=vec2(T.x*zi+uEye.x*(1.-zi/Z0),T.y*zi+${EYE_Y}); float s=(i&1)==0?1.:-1.;
    float k=texture(uNoise,vec2(w.x*.075+uT*.009*s+float(i)*.37,w.y*.15-uT*.004+float(i)*.21)).r*.6+texture(uNoise,vec2(w.x*.17-uT*.013*s,w.y*.30+float(i)*.43)).g*.4;
    float h=smoothstep(1.55,-.35,w.y)*smoothstep(.36,.70,k)*smoothstep(0.,1.4,z-zi);
    vec3 fc=vec3(.050,.036,.115)+vec3(.02,.10,.42)*exp(-(w.x+3.4)*(w.x+3.4)*.20)+vec3(.42,.03,.035)*exp(-(w.x-3.4)*(w.x-3.4)*.20)+vec3(.34,.17,.06)*exp(-w.x*w.x*.09-abs(zi-12.)*.45);
    c=mix(c,fc,h*.46); }
  // 빛줄기: 떠다니는 먼지에 걸려 일렁인다
  vec2 r=texture(uRay,v).rg; float du=.62+.9*texture(uNoise,T*vec2(1.1,.7)+vec2(uT*.006,-uT*.010)).r;
  float sh=max(r.r-.16,0.)*(1.-.75*sky); c+=vec3(.30,.32,1.)*sh*sh*1.05*du+vec3(1.,.62,.28)*r.g*r.g*.42*du;
  // 원판
  vec2 q=(T-vec2(0.,2.5/Z0))/.186; float qr=length(q),ca=cos(uA),sa=sin(uA); vec2 k=vec2(ca*q.x-sa*q.y,sa*q.x+ca*q.y);
  if(qr<1.){ vec4 w=texture(uWheel,k*.5+.5); w.rgb*=w.rgb; float au=smoothstep(.30,.0,w.b/max(w.r,.02)-.25)*step(w.b,w.g),an=atan(q.y,q.x); // 금은 도는 동안에도 달 쪽과 촛불 쪽에서만 빛난다
    float hi=pow(abs(cos(an-1.15)),14.)*.9+pow(abs(cos(an-2.55)),26.)*.6; w.rgb*=mix(1.,.62+hi*2.3+.35*max(-q.y,0.),au); c=c*(1.-w.a)+w.rgb*w.a*1.05; }
  if(qr<1.7){ float a=atan(k.x,k.y),e=a/(6.2831853/7.),id=round(e),da=(e-id)*6.2831853/7.; int i=int(mod(id+7.,7.)); vec2 l=vec2(sin(da),cos(da))*qr-vec2(0.,.6858);
    float d2=dot(l,l),f=uOrb[i]; c+=OC[i]*OC[i]*(exp(-d2*46.)*f*1.15+exp(-d2*9.)*f*.16)*(1.-smoothstep(.36,.45,abs(e-id)))+vec3(1.)*exp(-d2*120.)*max(f-1.,0.)*.5;
    // 가운데 별: 여덟 갈래로 반짝인다
    vec2 y=abs(k); float tw=.85+.15*sin(uT*2.1)+.10*sin(uT*5.3),x=min(y.x,y.y),m=max(y.x,y.y); c+=vec3(1.,.80,.52)*tw*(exp(-qr*qr*60.)*.9+exp(-qr*5.)*.20+exp(-x*70.-m*6.)*.55); }
  // 마무리: 가장자리를 가라앉히고, 띠가 생기지 않게 잡음을 섞는다
  vec2 e=v-vec2(.5,.52); c*=(1.-dot(e*vec2(1.,.9),e)*1.05)*smoothstep(0.,.10,v.y); // 어두운 곳은 더 깊게, 밝은 곳은 하얗게 터지지 않게
  c=max(c,0.); c=mix(c,.62+.38*(1.-exp(-(c-.62)/.38)),step(.62,c)); c=sqrt(c); c=mix(c,c*c*(3.-2.*c),.42);
  o=vec4(c+(fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5)/200.,1.); }`;

/** 3. 빛점: 불티, 먼지, 구슬 꼬리, 눈 */
const PVS = COMMON + `
layout(location=0) in vec4 aP; layout(location=1) in vec4 aC; layout(location=2) in vec3 aK;
uniform vec2 uEye,uPx; out vec4 vC; out vec4 vK;
void main(){ vec2 t=vec2(aP.x,aP.y-${EYE_Y})/aP.z-uEye*(1./aP.z-1./Z0),u=uvOf(t); gl_Position=vec4(u*2.-1.,0.,1.); gl_PointSize=clamp(aP.w/aP.z/FOV*uPx.x,1.5,420.); vC=aC; vK=vec4(aK,aP.z); }`;
const PFS = COMMON + `
in vec4 vC; in vec4 vK; out vec4 o; uniform sampler2D uDep; uniform vec2 uBox;
void main(){ vec2 p=gl_PointCoord*2.-1.; p.y=-p.y; float a=0.;
  if(vC.w<.5){ float d=dot(p,p); a=exp(-d*4.5)*(1.-smoothstep(.75,1.,d)); }
  else if(vC.w<1.5){ vec2 q=abs(p); a=exp(-min(q.x,q.y)*26.-max(q.x,q.y)*3.4)+exp(-dot(p,p)*26.); a*=1.-smoothstep(.7,1.,dot(p,p)); }
  else { // 눈: 기울어진 아몬드 모양. vK = 기울기, 뜬 정도
    float c=cos(vK.x),s=sin(vK.x),h=max(vK.y,.02); vec2 q=vec2(c*p.x+s*p.y,-s*p.x+c*p.y)*2.6; float e=abs(q.x)<1.?abs(q.y)/(.34*(1.-q.x*q.x)*h+.004):9.;
    a=smoothstep(1.15,.75,e)*1.5+exp(-dot(q*vec2(.8,1.5),q*vec2(.8,1.5))*1.4)*.42*h; a*=1.-smoothstep(.75,1.,dot(p,p)); }
  a*=mix(1.,smoothstep(-.25,.15,zOf(texture(uDep,gl_FragCoord.xy*uBox).r)-vK.w),vK.z); o=vec4(vC.rgb*a,0.); }`;
const rnd = (a, b) => a + Math.random() * (b - a);
const mix = (a, b, k) => a + (b - a) * k;
const clamp = (x) => Math.max(0, Math.min(1, x));
const ease = (x) => x * x * (3 - 2 * x);

/** 이어지는 무늬: 두 가지 구름을 한 장에 담는다 */
function noiseTile(n = 256) {
  const out = new Uint8Array(n * n * 4);
  for (let ch = 0; ch < 2; ch++) {
    const sum = new Float32Array(n * n);
    for (let o = 0, cells = ch ? 6 : 4, amp = 0.5; o < 5; o++, cells *= 2, amp *= 0.5) {
      const g = Float32Array.from({ length: cells * cells }, Math.random);
      for (let y = 0; y < n; y++)
        for (let x = 0; x < n; x++) {
          const fx = (x / n) * cells;
          const fy = (y / n) * cells;
          const ix = fx | 0;
          const iy = fy | 0;
          const u = ease(fx - ix);
          const w = ease(fy - iy);
          const at = (a, b) => g[((iy + b) % cells) * cells + ((ix + a) % cells)];
          sum[y * n + x] += amp * mix(mix(at(0, 0), at(1, 0), u), mix(at(0, 1), at(1, 1), u), w);
        }
    }
    for (let i = 0; i < sum.length; i++) out[i * 4 + ch] = Math.max(0, Math.min(255, sum[i] * 263));
  }
  return out;
}

/** 그림자 하나의 두 눈이 있는 자리 */
function eyesOf(k, side) {
  const [sx, up, sz] = SHADES[k];
  const s = 0.78 + up;
  const a = k < 4 ? 0 : -0.35;
  const c = Math.cos(a);
  const n = Math.sin(a);
  return [-1, 1].map((e) => {
    const x = 0.112 * e;
    const z = -0.375;
    return { x: side * (sx + s * (c * x - n * z)), y: s * 3.465, z: sz + s * (n * x + c * z), tilt: side * e };
  });
}

/** 구슬이 지나갈 길: 원판을 나와 기사 뒤를 돌고, 눈앞을 스쳐 돌아온다 */
function flight(from) {
  const side = from[0] === 0 ? (Math.random() < 0.5 ? -1 : 1) : Math.sign(from[0]) * (Math.random() < 0.75 ? 1 : -1);
  const s = side;
  const front = [from[0] * 1.15, from[1] + rnd(-0.2, 0.5), 10.6];
  const near = [s * rnd(-1.5, 0.6), rnd(2.1, 3.1), rnd(3.6, 4.8)];
  const ways = [
    [front, [s * 2.0, rnd(2.6, 4.4), 8.6], [s * 4.5, rnd(1.5, 2.6), 8.0], [s * 5.0, rnd(2.4, 3.4), 11.2], [s * 2.6, rnd(3.6, 4.6), 12.2], [-s * 1.2, rnd(1.4, 2.2), 9.4], near, [-s * 3.0, rnd(3.4, 4.6), 7.4], [-s * 1.8, 5.6, 10.8]],
    [front, [s * 1.4, rnd(1.0, 1.6), 9.4], [-s * 1.6, rnd(0.8, 1.3), 9.0], [-s * 4.4, rnd(1.8, 2.8), 7.6], [-s * 5.2, rnd(3.0, 4.0), 11.0], [-s * 2.6, rnd(2.2, 3.2), 14.6], [s * 2.4, rnd(2.0, 3.0), 15.0], [s * 3.0, rnd(4.2, 5.4), 10.4]],
    [front, [s * 3.2, rnd(4.6, 5.6), 7.6], near, [-s * 2.2, rnd(1.2, 2.0), 6.6], [-s * 4.6, rnd(2.0, 3.0), 10.8], [-s * 1.6, rnd(3.0, 3.8), 15.6], [s * 1.8, rnd(1.6, 2.6), 14.2], [s * 1.6, 3.2, 10.6]],
  ];
  return [from, ...ways[(Math.random() * ways.length) | 0]];
}
function along(pts, u) {
  const n = pts.length - 1;
  const x = Math.min(u, 0.9999) * n;
  const i = x | 0;
  const t = x - i;
  const p0 = pts[Math.max(0, i - 1)];
  const p1 = pts[i];
  const p2 = pts[i + 1];
  const p3 = pts[Math.min(n, i + 2)];
  return p1.map((_, k) => 0.5 * (2 * p1[k] + (p2[k] - p0[k]) * t + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t * t + (3 * p1[k] - p0[k] - 3 * p2[k] + p3[k]) * t * t * t));
}

/** 회랑에 사는 것들: 구슬 빛, 불티, 먼지, 눈. 화면을 모르고 시간만 안다 */
function life() {
  const data = new Float32Array(MAX * F);
  let n = 0;
  const put = (x, y, z, size, r, g, b, kind = 0, tilt = 0, open = 0, hide = 1) => {
    if (n >= MAX) return;
    data.set([x, y, z, size, r, g, b, kind, tilt, open, hide], n++ * F);
  };
  const w = { data, count: 0, angle: 0, orbs: new Float32Array(7).fill(1), lp: new Float32Array(LIGHTS * 3), lc: new Float32Array(LIGHTS * 3), candle: 0, t: 0 };
  const orbAt = (i) => [RING[0] + Math.sin((i * TAU) / 7 + w.angle) * 1.62, RING[1] + Math.cos((i * TAU) / 7 + w.angle) * 1.62, RING[2] - 0.3];

  const embers = Array.from({ length: 80 }, () => ({ life: rnd(0, 1) }));
  const reborn = (e) => {
    const a = rnd(0, TAU);
    Object.assign(e, { life: 0, span: rnd(4, 9), x: Math.sin(a) * 3.3 + rnd(-0.3, 0.3), y: rnd(0.5, 0.9), z: DAIS[1] + Math.cos(a) * 3.3 - rnd(0, 3), s: rnd(0.03, 0.07), v: rnd(0.3, 0.75), p: rnd(0, TAU), k: rnd(0.6, 1.4) });
  };
  embers.forEach((e) => (reborn(e), (e.life = rnd(0, 1))));
  const dust = Array.from({ length: 130 }, () => ({ x: rnd(-5, 5), y: rnd(0.3, 6), z: rnd(3, 16), p: rnd(0, TAU), q: rnd(0, TAU), s: rnd(0.012, 0.034), k: rnd(0.2, 0.7) }));
  const blur = Array.from({ length: 9 }, () => ({ x: rnd(-2.4, 2.4), y: rnd(0.6, 3.4), z: rnd(2.2, 3.4), p: rnd(0, TAU), s: rnd(0.10, 0.24), c: ORB[(Math.random() * 7) | 0] }));
  const sparks = [];
  const burst = (p, c, num, v) => {
    for (let i = 0; i < num && sparks.length < 260; i++) {
      const a = rnd(0, TAU);
      const z = rnd(-1, 1);
      const q = Math.sqrt(1 - z * z) * rnd(0.3, 1) * v;
      sparks.push({ x: p[0], y: p[1], z: p[2], vx: Math.cos(a) * q, vy: Math.sin(a) * q + 0.3, vz: z * v * 0.6, c, life: 0, span: rnd(0.7, 1.7), s: rnd(0.04, 0.10) });
    }
  };

  const comets = [];
  const home = [0, 1, 2, 3, 4, 5, 6];
  let next = 0.6;
  const launch = () => {
    if (comets.length >= 4 || !home.length) return;
    const i = home.splice((Math.random() * home.length) | 0, 1)[0];
    const at = orbAt(i);
    comets.push({ i, c: ORB[i], path: flight(at), u: 0, span: rnd(9.5, 12.5), trail: [], p: at, hot: 0, back: false });
    burst(at, ORB[i], 26, 1.5);
  };

  const shades = SHADES.flatMap((_, k) => [-1, 1].map((side) => ({ eyes: eyesOf(k, side), open: 0, want: 0, until: 0, blink: 0, gold: 0 })));
  let wake = 1.2;
  let truth = 9; // 진짜 둘이 드러나는 때
  let truthEnd = 0;

  w.step = (dt) => {
    const t = (w.t += dt);
    n = 0;
    w.angle += dt * 0.055;
    // -- 구슬 빛
    if (t > next) launch(), (next = t + rnd(2.2, 3.8));
    w.lp.fill(0);
    w.lc.fill(0);
    comets.forEach((o, li) => {
      o.u += dt / o.span;
      const k = o.u;
      if (k >= 0.86 && !o.back) o.back = true;
      // 끝에 가까워지면 돌고 있는 제자리를 향해 휜다
      let p = along(o.path, ease(clamp(k)) * 0.35 + clamp(k) * 0.65);
      const j = ease(clamp((k - 0.80) / 0.2));
      const to = orbAt(o.i);
      p = p.map((x, a) => mix(x, to[a], j));
      p[1] += Math.sin(t * 2.3 + o.i) * 0.10 * (1 - j);
      p[0] += Math.cos(t * 1.9 + o.i * 2) * 0.08 * (1 - j);
      const from = o.p;
      o.p = p;
      o.hot = Math.min(1, k * 12) * (1 - ease(clamp((k - 0.965) / 0.035)) * 0.4);
      for (let s = 1; s <= 3; s++) o.trail.push(...from.map((x, a) => mix(x, p[a], s / 3)));
      if (o.trail.length > 3 * 3 * 64) o.trail.splice(0, 9);
      const [r, g, b] = o.c;
      const m = o.trail.length / 3;
      for (let i = 0; i < m; i += 1) {
        const f = (i + 1) / m;
        const a = f * f * 0.40 * o.hot;
        const wob = (1 - f) * 0.10;
        put(o.trail[i * 3] + Math.sin(i * 0.5 + t * 3) * wob, o.trail[i * 3 + 1] + Math.cos(i * 0.43 + t * 2.4) * wob + (1 - f) * 0.12, o.trail[i * 3 + 2], mix(0.05, 0.30, f), r * a, g * a, b * a);
        if (i % 4 === 0) put(o.trail[i * 3], o.trail[i * 3 + 1], o.trail[i * 3 + 2], 0.95 * f + 0.2, r * a * 0.16, g * a * 0.16, b * a * 0.16);
      }
      const pul = 0.9 + 0.1 * Math.sin(t * 9 + o.i);
      put(...p, 1.9 * pul, r * 0.40 * o.hot, g * 0.40 * o.hot, b * 0.40 * o.hot);
      put(...p, 0.42, (r * 0.6 + 0.5) * o.hot, (g * 0.6 + 0.5) * o.hot, (b * 0.6 + 0.5) * o.hot);
      put(...p, 0.9 * pul, (r + 0.3) * 0.5 * o.hot, (g + 0.3) * 0.5 * o.hot, (b + 0.3) * 0.5 * o.hot, 1);
      if (Math.random() < dt * 26 && sparks.length < 260) sparks.push({ x: p[0], y: p[1], z: p[2], vx: rnd(-0.25, 0.25), vy: rnd(-0.1, 0.25), vz: rnd(-0.2, 0.2), c: o.c, life: 0, span: rnd(0.8, 2), s: rnd(0.03, 0.08) });
      w.lp.set(p, li * 3);
      w.lc.set(o.c.map((x) => x * 3.0 * o.hot * pul), li * 3);
    });
    for (let i = comets.length - 1; i >= 0; i--)
      if (comets[i].u >= 1) {
        const o = comets.splice(i, 1)[0];
        home.push(o.i);
        w.orbs[o.i] = 3.2;
        burst(orbAt(o.i), o.c, 34, 2.1);
      }
    for (let i = 0; i < 7; i++) {
      const goal = home.includes(i) ? 0.75 + 0.35 * Math.sin(t * 1.3 + i * 0.9) : 0.10;
      w.orbs[i] += (goal - w.orbs[i]) * Math.min(1, dt * (w.orbs[i] > 1.3 ? 1.6 : 4));
    }
    // -- 두 기사의 칼빛이 번갈아 숨 쉰다
    for (const [i, s, c] of [[4, -1, [0.08, 0.34, 1]], [5, 1, [1, 0.10, 0.07]]]) {
      const k = 1.0 + 0.95 * Math.sin(t * 0.9 + (s > 0 ? Math.PI : 0)) + 0.12 * Math.sin(t * 4.3 + s);
      w.lp.set([s * 3.18, 2.35, 8.15], i * 3);
      w.lc.set(c.map((x) => x * k * 0.55), i * 3);
      const g = 0.03 + 0.055 * k;
      put(s * 3.35, 3.88, 9.0, 1.5, c[0] * g, c[1] * g, c[2] * g);
      put(s * 3.18, 3.18, 8.9, 1.3, c[0] * g * 1.3, c[1] * g * 1.3, c[2] * g * 1.3);
      put(s * 3.16, 2.33, 8.6, 1.1, c[0] * g * 1.3, c[1] * g * 1.3, c[2] * g * 1.3);
    }
    // -- 촛불
    w.candle = 0.10 * Math.sin(t * 7.1) * Math.sin(t * 2.3) + 0.09 * Math.sin(t * 13.7 + 1) * Math.sin(t * 3.9) + 0.06 * Math.sin(t * 1.1);
    // -- 불티
    for (const e of embers) {
      e.life += dt / e.span;
      if (e.life >= 1) reborn(e);
      const k = e.life;
      const s = k * e.span;
      const a = Math.min(1, k * 8) * (1 - k) * (0.65 + 0.35 * Math.sin(t * 11 * e.k + e.p)) * 1.25;
      put(e.x + Math.sin(s * 0.9 * e.k + e.p) * 0.35 + Math.sin(s * 2.3 + e.p) * 0.08, e.y + s * e.v, e.z + Math.cos(s * 0.7 + e.p) * 0.3, e.s * (1.2 - k * 0.5), a, a * 0.46, a * 0.12);
      if (e.s > 0.055) put(e.x + Math.sin(s * 0.9 * e.k + e.p) * 0.35 + Math.sin(s * 2.3 + e.p) * 0.08, e.y + s * e.v, e.z + Math.cos(s * 0.7 + e.p) * 0.3, 0.30, a * 0.16, a * 0.05, a * 0.01);
    }
    // -- 먼지와 눈앞의 흐린 빛
    for (const d of dust) {
      const a = d.k * (0.45 + 0.55 * Math.sin(t * 0.6 + d.p)) * 0.7;
      if (a > 0.02) put(d.x + Math.sin(t * 0.11 + d.p) * 0.6, d.y + Math.sin(t * 0.17 + d.q) * 0.4, d.z, d.s, a * 0.72, a * 0.68, a);
    }
    for (const d of blur) {
      const a = 0.045 * (0.6 + 0.4 * Math.sin(t * 0.5 + d.p));
      put(d.x + Math.sin(t * 0.09 + d.p) * 0.5, d.y + Math.sin(t * 0.13 + d.p * 2) * 0.3, d.z, d.s, d.c[0] * a, d.c[1] * a, d.c[2] * a);
    }
    // -- 튀는 불꽃
    for (let i = sparks.length - 1; i >= 0; i--) {
      const s = sparks[i];
      s.life += dt / s.span;
      if (s.life >= 1) {
        sparks.splice(i, 1);
        continue;
      }
      const drag = Math.exp(-dt * 1.5);
      s.vx *= drag;
      s.vz *= drag;
      s.vy = s.vy * drag - dt * 0.35;
      s.x += s.vx * dt;
      s.y += s.vy * dt;
      s.z += s.vz * dt;
      const a = (1 - s.life) * (1 - s.life) * 1.1;
      put(s.x, s.y, s.z, s.s, (s.c[0] + 0.15) * a, (s.c[1] + 0.15) * a, (s.c[2] + 0.15) * a);
    }
    // -- 그림자의 눈
    if (t > truth && !truthEnd) {
      truthEnd = t + 4.6;
      const two = shades.map((_, i) => i).sort(() => Math.random() - 0.5).slice(0, 2);
      shades.forEach((s, i) => Object.assign(s, { want: 0, until: truthEnd, gold: two.includes(i) ? 0.001 : 0 }));
    }
    if (truthEnd && t > truthEnd) {
      truthEnd = 0;
      truth = t + rnd(15, 22);
      wake = t + 1;
      shades.forEach((s) => (s.want = 0));
    }
    if (!truthEnd && t > wake) {
      const s = shades[(Math.random() * shades.length) | 0];
      s.want = 1;
      s.until = t + rnd(2.4, 6);
      s.gold = 0;
      wake = t + rnd(0.5, 1.6);
    }
    for (const s of shades) {
      const [a, b] = s.eyes;
      const cx = (a.x + b.x) / 2;
      let look = 0;
      for (const o of comets) {
        const d = Math.hypot(o.p[0] - cx, o.p[1] - a.y, o.p[2] - a.z);
        if (d < 3.2 && !truthEnd) (s.want = 1), (s.until = Math.max(s.until, t + 1)), (s.gold = 0), (look = Math.max(-1, Math.min(1, (o.p[0] - cx) / 2)));
      }
      if (s.gold) s.want = t > truthEnd - 3.7 && t < truthEnd - 0.5 ? 1 : 0;
      else if (t > s.until) s.want = 0;
      if (s.want && Math.random() < dt * 0.22) s.blink = 0.16;
      s.blink = Math.max(0, s.blink - dt);
      s.open += ((s.blink > 0 ? 0 : s.want) - s.open) * Math.min(1, dt * (s.blink > 0 || !s.want ? 16 : 7));
      if (s.open < 0.02) continue;
      const c = s.gold ? [1.25, 0.74, 0.22] : [0.62, 0.42, 1.15];
      const k = s.open * (s.gold ? 1.3 : 0.85);
      for (const e of s.eyes) put(e.x + look * 0.02, e.y, e.z - 0.08, 0.36, c[0] * k, c[1] * k, c[2] * k, 2, -0.40 * e.tilt, s.open);
      if (s.gold) {
        const f = clamp((t - (truthEnd - 3.7)) / 0.5) * s.open;
        put(cx, a.y + 0.62, a.z, 1.5 + 0.2 * Math.sin(t * 6), 0.95 * f, 0.62 * f, 0.22 * f, 1);
        put(cx, a.y, a.z + 0.4, 2.2, 0.20 * f, 0.12 * f, 0.03 * f);
      }
    }
    w.count = n;
  };
  return w;
}

const load = (src) =>
  new Promise((ok, no) => {
    const i = new Image();
    i.onload = () => (i.decode ? i.decode() : Promise.resolve()).then(() => ok(i), () => ok(i));
    i.onerror = no;
    i.src = src;
  });

/** hall 안에 캔버스를 깔고 움직인다. visible() 이 참일 때만 그린다 */
export function liveHall(hall, visible) {
  const still = matchMedia('(prefers-reduced-motion: reduce)');
  const cv = document.createElement('canvas');
  const gl = cv.getContext('webgl2', { alpha: false, antialias: false, depth: false, stencil: false, powerPreference: 'high-performance' });
  if (!gl) return null;
  const mouse = { x: 0, y: 0 };
  const eye = { x: 0, y: 0 };
  const w = life();
  const st = { scale: 1, dead: false, ready: false, frames: 0, ms: 0 };
  let U;
  let last = 0;
  let slow = 0;

  const build = (vs, fs) => {
    const p = gl.createProgram();
    for (const [k, s] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
      const h = gl.createShader(k);
      gl.shaderSource(h, s);
      gl.compileShader(h);
      gl.attachShader(p, h);
      p[k] = h;
    }
    gl.linkProgram(p);
    return p;
  };
  const link = (p) => {
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error([gl.VERTEX_SHADER, gl.FRAGMENT_SHADER].map((k) => gl.getShaderInfoLog(p[k])).join(' ') + gl.getProgramInfoLog(p));
    const u = {};
    for (let i = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS) - 1; i >= 0; i--) {
      const { name } = gl.getActiveUniform(p, i);
      u[name.replace('[0]', '')] = gl.getUniformLocation(p, name);
    }
    return { p, u };
  };
  const tex = (unit, fill, mip) => {
    const t = gl.createTexture();
    gl.activeTexture(gl.TEXTURE0 + unit);
    gl.bindTexture(gl.TEXTURE_2D, t);
    fill();
    if (mip) gl.generateMipmap(gl.TEXTURE_2D);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, mip ? gl.LINEAR_MIPMAP_LINEAR : gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    const wrap = mip === 'tile' ? gl.REPEAT : gl.CLAMP_TO_EDGE;
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, wrap);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, wrap);
    return t;
  };

  const progs = [build(QUAD, RAYS), build(QUAD, SCENE), build(PVS, PFS)];
  const vao = gl.createVertexArray();
  const buf = gl.createBuffer();
  let ray;
  let fb;
  const names = ['home-nave.webp', 'home-depth.webp', 'home-normal.webp', 'home-albedo.webp', 'home-wheel.webp'];
  const par = gl.getExtension('KHR_parallel_shader_compile');
  const nap = (ms) => new Promise((r) => setTimeout(r, ms));
  const start = async () => {
    const imgs = await Promise.all(names.map((n) => load(asset(n))));
    while (par && !gl.isContextLost() && !progs.every((p) => gl.getProgramParameter(p, par.COMPLETION_STATUS_KHR))) await nap(30);
    U = progs.map(link);
    gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, true);
    imgs.forEach((im, i) => tex(i, () => gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, im), i === 4));
    gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, false);
    tex(5, () => gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, 256, 256, 0, gl.RGBA, gl.UNSIGNED_BYTE, noiseTile()), 'tile');
    ray = tex(6, () => gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, 480, 264, 0, gl.RGBA, gl.UNSIGNED_BYTE, null));
    fb = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, ray, 0);
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, buf);
    gl.bufferData(gl.ARRAY_BUFFER, w.data.byteLength, gl.DYNAMIC_DRAW);
    for (const [i, size, at] of [[0, 4, 0], [1, 4, 4], [2, 3, 8]]) gl.enableVertexAttribArray(i), gl.vertexAttribPointer(i, size, gl.FLOAT, false, F * 4, at * 4);
    const slot = { uBase: 0, uDep: 1, uNor: 2, uAlb: 3, uWheel: 4, uNoise: 5, uRay: 6 };
    for (const { p, u } of U) {
      gl.useProgram(p);
      for (const k in slot) if (u[k]) gl.uniform1i(u[k], slot[k]);
    }
    for (let i = 0; i < 400; i++) w.step(1 / 60); // 처음부터 빛이 날고 있게
    st.ready = true;
    draw(0);
    hall.append(cv);
    hall.classList.add('live');
    requestAnimationFrame(frame);
  };

  function size() {
    const W = Math.round(Math.min(1920, hall.offsetWidth * Math.min(devicePixelRatio || 1, 1.5)) * st.scale);
    if (!W) return false;
    const H = Math.round((W * 1058) / 1920);
    if (cv.width !== W || cv.height !== H) Object.assign(cv, { width: W, height: H });
    return true;
  }
  function draw(dt) {
    if (!size()) return;
    w.step(dt);
    const k = 1 - Math.exp(-dt * 3.5);
    eye.x += (mouse.x * 0.10 + Math.sin(w.t * 0.21) * 0.035 - eye.x) * k;
    eye.y += (mouse.y * 0.045 + Math.sin(w.t * 0.17 + 1) * 0.016 - eye.y) * k;
    const [A, B, C] = U;
    gl.disable(gl.BLEND);
    // 빛줄기
    gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
    gl.viewport(0, 0, 480, 264);
    gl.useProgram(A.p);
    gl.uniform1f(A.u.uA, w.angle);
    gl.activeTexture(gl.TEXTURE6);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.bindTexture(gl.TEXTURE_2D, ray);
    // 장면
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, cv.width, cv.height);
    gl.useProgram(B.p);
    gl.uniform2f(B.u.uEye, eye.x, eye.y);
    gl.uniform1f(B.u.uT, w.t);
    gl.uniform1f(B.u.uA, w.angle);
    gl.uniform1f(B.u.uCandle, w.candle);
    gl.uniform1fv(B.u.uOrb, w.orbs);
    gl.uniform3fv(B.u.uLp, w.lp);
    gl.uniform3fv(B.u.uLc, w.lc);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    // 빛점
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.ONE, gl.ONE);
    gl.useProgram(C.p);
    gl.uniform2f(C.u.uEye, eye.x, eye.y);
    gl.uniform2f(C.u.uPx, cv.width / 2, 0);
    gl.uniform2f(C.u.uBox, 1 / cv.width, 1 / cv.height);
    gl.bufferSubData(gl.ARRAY_BUFFER, 0, w.data.subarray(0, w.count * F));
    gl.drawArrays(gl.POINTS, 0, w.count);
    st.frames++;
  }
  function frame(now) {
    if (st.dead) return;
    requestAnimationFrame(frame);
    if (document.hidden || !visible()) return void (last = 0);
    if (still.matches && last) return;
    const ms = last ? now - last : 16;
    if (last && ms < 12) return; // 고주사율 화면에서도 60번까지만
    last = now;
    st.ms = st.ms ? st.ms * 0.95 + ms * 0.05 : ms;
    // 느린 그래픽이면 그림을 줄인다 (막 켰을 때의 버벅임은 세지 않는다)
    slow = ms > 26 && st.frames > 150 ? slow + 1 : Math.max(0, slow - 0.5);
    if (slow > 45 && st.scale > 0.5) (st.scale *= 0.8), (slow = 0);
    draw(Math.min(ms, 50) / 1000);
  }
  const drop = () => {
    st.dead = true;
    hall.classList.remove('live');
    cv.remove();
  };
  cv.addEventListener('webglcontextlost', drop);
  start().catch((e) => {
    console.warn('home hall:', e?.message || e);
    drop();
  });
  return { look: (x, y) => ((mouse.x = x), (mouse.y = y)), st, w };
}
