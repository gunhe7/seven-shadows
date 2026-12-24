// GLSL ES 3.0 셰이더 모음
#pragma once

static const char HEAD[] = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2DShadow;\n";

/** 잡음 함수 */
#define NOISE_FN R"(
float hash12(vec2 p){ vec3 p3=fract(vec3(p.xyx)*.1031); p3+=dot(p3,p3.yzx+33.33); return fract((p3.x+p3.y)*p3.z); }
vec2 hash22(vec2 p){ vec3 p3=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973)); p3+=dot(p3,p3.yzx+33.33); return fract((p3.xx+p3.yz)*p3.zy); }
float vnoise(vec2 p){ vec2 i=floor(p),f=fract(p); f=f*f*f*(f*(f*6.-15.)+10.);
  return mix(mix(hash12(i),hash12(i+vec2(1,0)),f.x),mix(hash12(i+vec2(0,1)),hash12(i+vec2(1,1)),f.x),f.y); }
float fbm(vec2 p){ float s=0.,a=.5; mat2 m=mat2(.8,.6,-.6,.8); for(int i=0;i<5;i++){ s+=a*vnoise(p); p=m*p*2.03+17.1; a*=.5; } return s/.97; }
float noise3(vec3 p){ vec3 i=floor(p),f=fract(p); f=f*f*(3.-2.*f); vec2 o=vec2(37.,17.);

  float n0=mix(mix(hash12(i.xy+o*i.z),hash12(i.xy+vec2(1,0)+o*i.z),f.x),mix(hash12(i.xy+vec2(0,1)+o*i.z),hash12(i.xy+vec2(1,1)+o*i.z),f.x),f.y);
  float n1=mix(mix(hash12(i.xy+o*(i.z+1.)),hash12(i.xy+vec2(1,0)+o*(i.z+1.)),f.x),mix(hash12(i.xy+vec2(0,1)+o*(i.z+1.)),hash12(i.xy+vec2(1,1)+o*(i.z+1.)),f.x),f.y);
  return mix(n0,n1,f.z); }
)"

/** 조명: 뒤쪽 위의 주 광원(그림자), 양옆 촛불, 앞쪽 보조광, 홀 그림을 비추는 반사 */
#define LIGHT_FN R"(
#ifndef SIDE1
#define SIDE1 vec3(-8.2,2.6,.6)
#define SIDE1_K 40.
#endif
uniform vec3 uEye, uKeyPos; uniform mat4 uLightVP; uniform sampler2DShadow uShadow; uniform sampler2D uEnv;
uniform float uTime, uEnvOn, uShadowPx, uTaps;
const float PI=3.14159265;
float shadowAt(vec3 p, vec3 n){
  vec4 q=uLightVP*vec4(p+n*.018,1.); vec3 s=q.xyz/q.w*.5+.5;
  if(s.x<.002||s.y<.002||s.x>.998||s.y>.998||s.z>1.) return 1.;
  float a=hash12(gl_FragCoord.xy)*6.2831, sum=0.; vec2 r=vec2(cos(a),sin(a));
  for(float i=0.;i<uTaps;i++){ float k=sqrt((i+.5)/uTaps)*uShadowPx*3.2; r=mat2(-.7374,.6755,-.6755,-.7374)*r;
    sum+=texture(uShadow,vec3(s.xy+r*k,s.z-.0011)); }
  return sum/uTaps;
}
vec3 envMap(vec3 r, float rough){
  vec2 uv=vec2(.5+.46*r.x,.56-.5*r.y);
  vec3 c=textureLod(uEnv,uv,1.+rough*7.).rgb; c=c*c; float l=dot(c,vec3(.3,.5,.2));
  c=c*(1.3+9.*l)*uEnvOn;
  float k=mix(420.,3.,sqrt(rough)), n=mix(2.4,.12,sqrt(rough));
  c+=vec3(.78,.70,1.25)*n*pow(max(dot(r,normalize(vec3(-.38,.82,-.46))),0.),k);
  c+=vec3(.55,.35,1.3)*n*.55*pow(max(dot(r,normalize(vec3(.42,.55,-.72))),0.),k*.6);
  c+=vec3(1.5,.62,.2)*n*.7*pow(max(dot(r,normalize(vec3(-.93,.3,.05))),0.),k*.7);
  c+=vec3(1.5,.62,.2)*n*.7*pow(max(dot(r,normalize(vec3(.93,.3,.05))),0.),k*.7);
  c+=mix(vec3(.010,.007,.022),vec3(.07,.05,.14),r.y*.5+.5);
  return c;
}
float ggx(float nh,float a){ float a2=a*a,d=nh*nh*(a2-1.)+1.; return a2/(PI*d*d); }
vec3 lit(vec3 L, vec3 col, vec3 N, vec3 V, vec3 alb, vec3 F0, float rough, float metal, float wrap){
  float nl=max(dot(N,L),0.), nlw=max((dot(N,L)+wrap)/(1.+wrap),0.); vec3 H=normalize(L+V);
  float nh=max(dot(N,H),0.), nv=max(dot(N,V),.03), vh=max(dot(V,H),0.), a=max(rough*rough,.004), k=(rough+1.)*(rough+1.)*.125;
  vec3 F=F0+(1.-F0)*pow(1.-vh,5.);
  float G=1./((nl*(1.-k)+k)*(nv*(1.-k)+k));
  return col*(alb*(1.-metal)*(1.-F)/PI*nlw + F*min(ggx(nh,a)*G*.25,5.)*nl);
}
struct Surf{ vec3 alb; float rough,metal,ao,wrap,spec; vec3 emis; };
vec3 shade(Surf s, vec3 P, vec3 N, vec3 V, float sh, vec3 refl, float reflA){
  vec3 F0=mix(vec3(.045)*s.spec,s.alb,s.metal); vec3 c=vec3(0.);
  vec3 d=uKeyPos-P; float d2=dot(d,d);
  c+=lit(d/sqrt(d2),vec3(.90,.80,1.10)*250./d2*sh,N,V,s.alb,F0,s.rough,s.metal,s.wrap);
  c+=lit(normalize(vec3(.35,.72,.75)),vec3(.62,.55,1.)*.70,N,V,s.alb,F0,max(s.rough,.35),s.metal,s.wrap);
  float f1=.86+.14*vnoise(vec2(uTime*5.,1.)), f2=.86+.14*vnoise(vec2(uTime*4.3,9.));
  vec3 l1=SIDE1-P, l2=vec3(8.2,2.6,.6)-P; float a1=dot(l1,l1), a2=dot(l2,l2);
  c+=lit(l1/sqrt(a1),vec3(1.,.50,.20)*SIDE1_K*f1/(a1+4.),N,V,s.alb,F0,s.rough,s.metal,s.wrap);
  c+=lit(l2/sqrt(a2),vec3(1.,.50,.20)*40.*f2/(a2+4.),N,V,s.alb,F0,s.rough,s.metal,s.wrap);
  float nv=max(dot(N,V),0.); vec3 R=reflect(-V,N);
  vec3 F=F0+(max(vec3(1.-s.rough),F0)-F0)*pow(1.-nv,5.);
  vec3 e=mix(envMap(R,s.rough),refl,reflA); e=mix(e,vec3(1.12,.98,.80)*dot(e,vec3(.35,.45,.20)),.72*s.metal); // 금은 보랏빛을 덜 머금게
  c+=e*F*s.ao*mix(.55,1.,sh)*mix(s.spec,1.,s.metal);
  vec3 amb=mix(vec3(.04,.025,.08),vec3(.13,.11,.24),N.y*.5+.5);
  c+=amb*s.alb*(1.-s.metal)*s.ao;
  return c+s.emis;
}
)"

/** 높이 값으로 법선을 흔든다 (화면 미분) */
#define BUMP_FN R"(
/** 값 e 가 표면을 따라 커지는 방향 (정점 값이라 삼각형 안에서 매끈하다) */
vec3 slope(vec3 N, vec3 P, float e){ vec3 sx=dFdx(P), sy=dFdy(P); vec3 r1=cross(sy,N), r2=cross(N,sx); float det=dot(sx,r1); return (dFdx(e)*r1+dFdy(e)*r2)/(abs(det)>1e-12?det:1e-12); }
vec3 bump(vec3 N, vec3 P, float h, float k){
  vec3 sx=dFdx(P), sy=dFdy(P); vec3 r1=cross(sy,N), r2=cross(N,sx); float det=dot(sx,r1);
  vec3 g=sign(det)*(dFdx(h)*r1+dFdy(h)*r2)*k; return normalize((abs(det)+1e-10)*N-g);
}
)"

// ---------------------------------------------------------------- 돌 무늬 굽기 (시작할 때 한 번)
// 라인 스캔의 레이저: 빛의 막이 닿은 자리를 물체의 굴곡 그대로 따라가는 밝은 선과, 지나간 자리에 남는 등고선
// uScanA = 나아가는 쪽(x, z)과 지금 자리, uScanB = 줄 가운데와 반폭, uScanC = 선의 빛, uScanD = 자취의 빛
#define SCAN_FN R"(
uniform vec3 uScanA,uScanB,uScanC,uScanD;
vec3 scanLight(vec3 p,vec3 N){
  if(dot(uScanC+uScanD,vec3(1.))<.002) return vec3(0.);
  float x=dot(p.xz,uScanA.xy), s=x-uScanA.z, l=dot(p.xz,vec2(-uScanA.y,uScanA.x))-uScanB.x, e=abs(s), w=max(fwidth(x),.0035);
  float m=1.-smoothstep(uScanB.y-.015,uScanB.y+.010,abs(l)), spk=.55+.9*hash12(floor(vec2(l*170.,p.y*170.))+floor(uTime*24.));
  float line=exp(-e*e/(w*w*2.2))*6.5*spk+exp(-e*26.)*.62;
  // 막에서 번진 빛이 둘레를 물들인다
  float near=exp(-e*2.3)*max(dot(N,vec3(uScanA.x,0.,uScanA.y)*-sign(s)),0.)*exp(-max(abs(l)-uScanB.y,0.)*2.4)*.26;
  vec3 q=vec3(x*9.,l*9.,p.y*13.), a=max(fwidth(q)*1.15,vec3(.05)), g=abs(fract(q)-.5);
  vec3 k=1.-smoothstep(a*.35,a*1.25,.5-g); float back=step(s,0.)*exp(s*1.05), fresh=step(s,0.)*exp(s*5.5);
  float net=k.x*(.60+1.3*fresh)+k.y*.22+k.z*.34*(1.-abs(N.y))+.035+.12*fresh;
  return m*(uScanC*line+uScanD*net*back)+uScanC*near;
}
)"

static const char BAKE_VS[] = R"(
out vec2 vUv; void main(){ vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2); vUv=p; gl_Position=vec4(p*2.-1.,0,1); }
)";
static const char BAKE_FS[] = NOISE_FN R"(
in vec2 vUv; layout(location=0) out vec4 oA; layout(location=1) out vec4 oB; uniform vec2 uExt; uniform vec2 uSlab; uniform float uCut;
float hexSd(vec2 d){ d=abs(d); return max(d.x,d.x*.5+d.y*.8660254)-.5; }
// 가장 가까운 칸: xy = 칸 안 좌표, z = 칸 바깥 거리, w = 난수
vec4 cellAt(vec2 p){ float r0=floor(p.y/.8660254+4.+.5); vec4 b=vec4(0,0,9,0);
  for(int i=-1;i<=1;i++){ float r=clamp(r0+float(i),0.,8.), o=mod(r,2.)*.5, c=clamp(floor(p.x+4.25-o+.5),0.,8.);
    vec2 d=p-vec2(c+o-4.25,(r-4.)*.8660254); float s=hexSd(d); if(s<b.z) b=vec4(d,s,hash12(vec2(r*7.3+1.,c*3.1+2.))); }
  return b; }
float slabSd(vec2 p){ vec2 q=abs(p); return max(max(q.x-uSlab.x,q.y-uSlab.y),(q.x+q.y-(uSlab.x+uSlab.y-uCut))*.70711); }
float line(float d,float w){ return 1.-smoothstep(w*.5,w,abs(d)); }
float astroid(vec2 p,float r){ p=abs(p)/r; return (pow(pow(p.x+1e-4,.55)+pow(p.y+1e-4,.55),1./.55)-1.)*r; }
struct S{ vec3 alb; float rough,metal,h; };
S surf(vec2 p){
  S s; vec4 c=cellAt(p); float slab=slabSd(p);
  if(c.z<-.021){ // 돌판: 결이 흐르는 흑요석 / 보라 대리석
    float ang=c.w*6.28; mat2 R=mat2(cos(ang),sin(ang),-sin(ang),cos(ang)); vec2 q=R*c.xy+c.w*57.;
    float w1=fbm(q*2.1), w=fbm(q*1.5+w1*2.2), w2=fbm(q*4.3+w*1.4+9.);
    float kind=fract(c.w*13.7);
    vec3 deep=mix(vec3(.013,.009,.027),vec3(.007,.006,.013),kind), mid=mix(vec3(.056,.034,.112),vec3(.026,.021,.050),kind), hi=mix(vec3(.15,.10,.28),vec3(.075,.062,.130),kind);
    s.alb=mix(deep,mid,smoothstep(.28,.72,w)); s.alb=mix(s.alb,hi,smoothstep(.56,.86,w2)*.5);
    float v1=abs(w-.5), vein=(1.-smoothstep(.0,.022,v1))*smoothstep(.35,.6,w1);
    float v2=abs(fbm(q*3.1+w1*3.+4.)-.5), fine=(1.-smoothstep(.0,.010,v2))*.6;
    s.alb=mix(s.alb,vec3(.40,.31,.64),vein*.7); s.alb=mix(s.alb,vec3(.28,.20,.38),fine*.4);
    float gv=(1.-smoothstep(.0,.006,abs(fbm(q*1.9+w2*1.2+21.)-.47)))*step(.62,kind);
    s.rough=.07+.15*fbm(q*7.)+.06*w; s.metal=0.; s.h=.0032*w2+.0009*fbm(q*19.);
    s.alb=mix(s.alb,vec3(.80,.52,.20),gv); s.metal=gv; s.h-=.004*vein;
    // 긁힌 자국과 금
    float sc=(1.-smoothstep(.0,.035,abs(vnoise(vec2(dot(q,vec2(.8,.6))*42.,dot(q,vec2(-.6,.8))*1.6))-.5)))*smoothstep(.55,.8,fbm(q*2.7+3.));
    s.rough+=sc*.18; s.h-=sc*.0012;
    float cr=abs(fbm(q*2.4+vec2(w2)*.9+40.)-.5), crack=(1.-smoothstep(.0,.007,cr))*smoothstep(.60,.80,fract(c.w*31.));
    s.h-=crack*.020; s.alb*=1.-.75*crack; s.rough+=crack*.4;
    // 안쪽 음각 테두리: 금을 채운 가는 홈
    float in1=c.z+.088, g=line(in1,.0085); s.h-=line(in1,.017)*.007;
    float worn=smoothstep(.30,.62,fbm(q*5.+8.));
    s.alb=mix(s.alb,vec3(.72,.47,.19),g*worn); s.metal=mix(s.metal,1.,g*worn); s.rough=mix(s.rough,.34,g);
    // 모서리 닳음
    float e=smoothstep(-.075,-.022,c.z)*smoothstep(.35,.7,fbm(q*9.)); s.alb+=e*vec3(.055,.045,.09); s.rough+=e*.14; s.h-=e*.006;
    // 가운데 칸의 별 문장
    float ctr=1.-step(.6,length(p)); if(ctr>0.){ float a=astroid(c.xy,.36), b=astroid(c.xy,.24);
      float m=max(line(a,.012),1.-smoothstep(-.006,.004,b)); s.h-=line(a,.02)*.008; s.alb=mix(s.alb,vec3(.86,.60,.26),m); s.metal=mix(s.metal,1.,m); s.rough=mix(s.rough,.24,m); }
    return s;
  }
  if(c.z<.02){ // 칸 사이 홈: 녹아든 금
    float n=fbm(p*9.); s.alb=mix(vec3(.45,.27,.09),vec3(.95,.66,.30),n); s.metal=1.; s.rough=.30+.25*fbm(p*21.); s.h=.004*n-.02; return s;
  }
  float d=c.z, n=fbm(p*3.), n2=fbm(p*11.);
  if(d<.155){ // 판을 두르는 두 겹 금띠
    float t=(d-.02)/.135; float b1=smoothstep(.0,.16,t)*(1.-smoothstep(.42,.56,t)), b2=smoothstep(.66,.74,t)*(1.-smoothstep(.90,.98,t));
    float m=clamp(b1+b2,0.,1.);
    s.alb=mix(vec3(.020,.015,.030),mix(vec3(.74,.46,.17),vec3(1.,.76,.40),n2),smoothstep(.15,.5,m)); s.metal=smoothstep(.2,.5,m);
    s.rough=mix(.6,.20+.22*n2,m); s.h=(b1*sqrt(max(1.-pow((t-.27)/.30,2.),0.))+b2*.4)*.034;
    s.h+=b1*.0012*fbm(p*14.);
    return s;
  }
  // 석판 테두리: 거친 현무암 + 덩굴 음각 + 바깥 금선
  s.alb=mix(vec3(.015,.012,.024),vec3(.050,.040,.074),smoothstep(.25,.8,n)); s.alb*=.7+.6*n2; s.rough=.42+.25*n2; s.metal=0.;
  s.h=.011*n2+.008*n+.0016*vnoise(p*40.);
  float pit=smoothstep(.60,.74,fbm(p*13.+5.)); s.h-=pit*.009; s.alb*=1.-pit*.45;
  float ed=slab+.085; float gl=line(ed,.030); s.alb=mix(s.alb,vec3(.92,.64,.29),gl); s.metal=max(s.metal,gl); s.rough=mix(s.rough,.26,gl); s.h=mix(s.h,.020*sqrt(max(1.-pow(ed/.032,2.),0.)),gl);
  float ed2=slab+.155; float gl2=line(ed2,.012)*.8; s.alb=mix(s.alb,vec3(.70,.45,.19),gl2); s.metal=max(s.metal,gl2); s.rough=mix(s.rough,.34,gl2); s.h-=line(ed2,.022)*.012;
  return s;
}
void main(){
  S s=surf((vUv*2.-1.)*uExt); float h=clamp(.5+s.h*5.,0.,.999)*255.;
  oA=vec4(sqrt(clamp(s.alb,0.,1.)),clamp(s.rough,.05,1.)); oB=vec4(floor(h)/255.,fract(h),clamp(s.metal,0.,1.),1.);
}
)";
// 높이 -> 법선 (두 번째 굽기). 높이는 두 칸에 나눠 16비트로 담겨 있다
static const char BAKE2_FS[] = R"(
in vec2 vUv; out vec4 o; uniform sampler2D uT; uniform vec2 uExt;
float H(ivec2 p){ ivec2 z=textureSize(uT,0)-1; vec4 v=texelFetch(uT,clamp(p,ivec2(0),z),0); return (v.r*255.+v.g)/255./5.; }
void main(){ ivec2 p=ivec2(gl_FragCoord.xy); vec2 e=uExt*4./vec2(textureSize(uT,0));
  vec2 g=vec2(H(p+ivec2(1,0))-H(p-ivec2(1,0)),H(p+ivec2(0,1))-H(p-ivec2(0,1)))/e; vec2 n=-g/sqrt(1.+dot(g,g));
  n=sign(n)*sqrt(abs(n)); // 작은 기울기를 촘촘히 담는다 (매끈한 돌에 계단 무늬가 생기지 않게)
  o=vec4(n*.5+.5,H(p)*5.,texelFetch(uT,p,0).b); }
)";

// ---------------------------------------------------------------- 판
static const char BOARD_VS[] = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec2 aUv; layout(location=3) in vec3 aMat;
uniform mat4 uVP; uniform float uFlip; out vec3 vP,vN,vMat; out vec2 vB,vUv;
void main(){ vB=aPos.xz; vec3 f=vec3(uFlip,1,uFlip); vP=aPos*f; vN=aNrm*f; vMat=aMat; vUv=aUv; gl_Position=uVP*vec4(vP,1); }
)";
static const char BOARD_FS[] = NOISE_FN LIGHT_FN BUMP_FN SCAN_FN R"(
in vec3 vP,vN,vMat; in vec2 vB,vUv; out vec4 o; uniform sampler2D uA,uB,uRefl,uTag; uniform vec2 uExt,uRes; uniform float uFlip,uReflOn;
// 석판 테두리의 좌표 글자가 놓인 곳: xy = 글자 그림(9 x 2 칸) 자리, z = 글자 상자 안이면 1. 위아래 테두리에 A-I, 왼쪽에 1-9
vec3 rimAt(vec2 p){ const float S=.46; float j,k; vec2 q;
  if(abs(p.x)<4.7&&abs(abs(p.y)-4.415)<S*.5){ j=floor(p.x+4.75); q=vec2(p.x-(j-4.25),p.y-4.415*sign(p.y)); k=0.; }
  else if(abs(p.x+5.105)<S*.5&&abs(p.y)<3.9){ j=floor(p.y/.8660254+4.5); q=vec2(p.x+5.105,p.y-(j-4.)*.8660254); k=1.; }
  else return vec3(0.);
  if(max(abs(q.x),abs(q.y))>S*.5) return vec3(0.); if(uFlip<0.) j=8.-j; return vec3((vec2(j,k)+.5+q/S)/vec2(9.,2.),1.); }
// 옆면의 룬: 칸마다 난수로 획을 골라 그린다
float rune(vec2 p){ vec2 id=floor(p), f=fract(p)-.5; float h=hash12(id+3.); if(h<.12) return 0.; float d=9.;
  vec2 a=vec2(-.16,-.3),b=vec2(-.16,.3),c=vec2(.16,.3),e=vec2(.16,-.3),m=vec2(0.);
  #define SEG(P,Q) { vec2 pa=f-(P),ba=(Q)-(P); d=min(d,length(pa-ba*clamp(dot(pa,ba)/dot(ba,ba),0.,1.))); }
  SEG(a,b) if(h>.3) SEG(b,m) if(h>.45) SEG(m,e) if(fract(h*7.)>.5) SEG(c,m) if(fract(h*13.)>.5) SEG(a,e) if(fract(h*23.)>.6) SEG(c,e) if(fract(h*31.)>.65) SEG(b,c)
  return 1.-smoothstep(.02,.055,d); }
void main(){
  vec3 V=normalize(uEye-vP), N=normalize(vN); Surf s; s.emis=vec3(0.); s.wrap=0.; s.spec=1.; vec3 refl=vec3(0.); float ra=0.;
  if(vMat.x<1.5){
    vec2 uv=vB/uExt*.5+.5; vec4 A=texture(uA,uv), B=texture(uB,uv); vec2 n=B.xy*2.-1.; n*=abs(n)*uFlip;
    s.alb=A.rgb*A.rgb; s.rough=A.a; s.metal=B.a; s.ao=1.;
    vec3 Nb=normalize(vec3(n.x,sqrt(max(1.-dot(n,n),.05)),n.y));
    N=normalize(N+vec3(Nb.x,0.,Nb.z)*1.15);
    if(vMat.x<.5){ s.ao=smoothstep(-.13,-.004,vP.y)*.85+.15; s.alb*=mix(.86,1.16,vMat.y); s.rough=clamp(s.rough+(vMat.y-.5)*.06,.06,1.); s.spec=.62; }
    else { s.ao=.8; // 석판 테두리: 돌을 파내고 채운 금 글자
      vec3 r=rimAt(vP.xz); vec2 w=fwidth(vP.xz)*(128./.46); float lod=max(log2(max(w.x,w.y))-.6,0.);
      if(r.z>.5){ vec2 e=vec2(2.2/1152.,2.2/256.); float L=textureLod(uTag,r.xy,lod).r, b=textureLod(uTag,r.xy,lod).g; vec2 g=vec2(textureLod(uTag,r.xy+vec2(e.x,0.),lod).g-textureLod(uTag,r.xy-vec2(e.x,0.),lod).g,textureLod(uTag,r.xy+vec2(0.,e.y),lod).g-textureLod(uTag,r.xy-vec2(0.,e.y),lod).g);
        float n1=fbm(vB*31.); N=normalize(N-vec3(g.x,0.,g.y)*mix(-1.2,1.5,L)); s.alb=mix(s.alb*(1.-.85*b),vec3(1.,.73,.37)*(.82+.30*n1),L); s.metal=mix(s.metal,1.,L); s.rough=mix(s.rough,.24+.16*n1,L); s.emis=vec3(1.,.66,.28)*L*.13+vec3(.30,.13,.80)*b*(1.-L)*.10; }
    }
    if(uReflOn>.5){ vec2 sc=gl_FragCoord.xy/uRes+(N.xz-vec2(0.,0.))*vec2(.05,-.05); vec4 r=textureLod(uRefl,sc,s.rough*5.2); refl=r.rgb/max(r.a,.004); ra=clamp(r.a,0.,1.)*step(vMat.x,.5); }
  } else {
    // 석판 옆면: 금 테두리 사이 거친 돌에 빛나는 룬
    float y=-vUv.y, n1=fbm(vec2(vUv.x*3.+vMat.y*9.,y*3.)), n2=fbm(vec2(vUv.x*14.+vMat.y*5.,y*14.));
    float gold=step(y,.118)+step(.455,y)*step(y,.525);
    s.alb=mix(vec3(.030,.024,.048)*(.6+1.1*n1),mix(vec3(.70,.43,.16),vec3(1.,.75,.40),n2),gold); s.metal=gold; s.rough=mix(.5+.25*n2,.20+.22*n2,gold); s.ao=mix(.9,.55,smoothstep(.1,.6,y));
    float h=mix(n2*.03+n1*.02,n2*.004,gold); vec2 q=vec2(vUv.x*5.2,(.42-y)/.26); float ru=0.;
    if(y>.16&&y<.42){ ru=rune(vec2(q.x,q.y)); h-=ru*.03; }
    N=bump(N,vP,h,1.);
    float pulse=.55+.45*sin(uTime*1.1+vUv.x*1.4+vMat.y*2.);
    s.emis=vec3(.50,.20,1.5)*ru*(.6+2.4*pulse);
  }
  float sh=shadowAt(vP,vN);
  vec3 c=shade(s,vP,N,V,sh,refl,ra);
  if(vMat.x<.5){ // 광택층: 매끈하게 닦인 돌 표면 위의 얇은 유리막
    vec3 Nc=normalize(mix(normalize(vN),N,.22)); float f=.04+.96*pow(1.-max(dot(Nc,V),0.),5.); vec3 e=envMap(reflect(-V,Nc),.09)*(f*1.5+.02)*mix(.5,1.,sh); e=mix(e,refl*(.20+f),ra); c=c*(1.-f)*(1.-.35*ra)+e*s.ao; }
  c+=scanLight(vP,N); float fog=smoothstep(3.,-6.,vP.z)*.055; c+=vec3(.24,.13,.60)*fog;
  o=vec4(c,1.);
}
)";

// ---------------------------------------------------------------- 말 / 장애물 / 장식
static const char PIECE_VS[] = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec2 aUv; layout(location=3) in vec3 aMat;
layout(location=4) in vec4 iPos; layout(location=5) in vec4 iA; layout(location=6) in vec4 iB; layout(location=7) in vec4 iC;
uniform mat4 uVP; uniform float uMirror,uTime; const float TAG_TILT=.82; out vec3 vP,vN,vMat,vL; out vec2 vUv; flat out vec4 vA,vI;
vec3 rx(vec3 p,float a){ float c=cos(a),s=sin(a); return vec3(p.x,p.y*c-p.z*s,p.y*s+p.z*c); }
vec3 rz(vec3 p,float a){ float c=cos(a),s=sin(a); return vec3(p.x*c-p.y*s,p.x*s+p.y*c,p.z); }
vec3 ry(vec3 p,float a){ float c=cos(a),s=sin(a); return vec3(p.x*c+p.z*s,p.y,-p.x*s+p.z*c); }
void main(){
  vec3 p=aPos,n=aNrm; float m=aMat.x, t=uTime+iA.w*17.;
  if(m>=18.){ // 함정의 쇠이빨: 벌리고 오므리기(iC.z, + = 바깥) -> 둘레 자리로 돌리기
    p=rx(p,iC.z); n=rx(n,iC.z); vL=p; p=ry(p*iPos.w,iC.x)+iPos.xyz; n=ry(n,iC.x); vP=p; vN=n; vMat=aMat; vUv=aUv; vA=iA; vI=iB; if(uMirror>.5) p.y=-p.y; gl_Position=uVP*vec4(p,1.); return;
  }
  if(m>=16.){ // 번호 명패: 받침 앞에 비스듬히 선다. 글자 그림은 8 x 4 칸
    p=rx(p,TAG_TILT)+vec3(0.,.090,.452); n=rx(n,TAG_TILT); vL=p+vec3(0.,.5,0.); p+=iPos.xyz; vP=p; vN=n; vMat=aMat; vUv=(vec2(mod(iC.x,8.),floor(iC.x/8.))+aUv)/vec2(8.,4.); vA=iA; vI=iB;
    if(uMirror>.5) p.y=-p.y; gl_Position=uVP*vec4(p,1.);
    if(abs(uMirror)<.5){ vec4 q=uVP*vec4(p+vec3(0.,.788,.616)*1.35,1.); gl_Position.z=q.z/q.w*gl_Position.w; } // 앞줄 말의 두건에 가려도 번호는 읽히게 깊이만 당긴다
    return;
  }
  if(m>=14.){ // 메모 인장: 뒤집기 -> 카메라 쪽으로 세우기 -> 살짝 흔들리기
    float b=.66+.09*sin(t*.83+1.), w=.17*sin(t*1.1); p=rz(p*iC.y,iC.x); n=rz(n,iC.x); p=rx(p,b); n=rx(n,b); p=ry(p,w); n=ry(n,w);
    vL=p+vec3(0.,1.,0.); p+=iPos.xyz; vP=p; vN=n; vMat=aMat; vUv=aUv; vA=iA; vI=iB; if(uMirror>.5) p.y=-p.y; gl_Position=uVP*vec4(p,1.); return;
  }
  bool base=m==7.||m==13.||(m==2.&&aPos.y<.105);
  if(m==8.){ // 왕관: 본체만
    if(iA.y<.01||iA.y>1.5){ p=vec3(0.); } else { float a=uTime*.8+iA.w*6.; p.y-=1.36; p=ry(p*iA.y,a); n=ry(n,a); p.y+=1.36+.03*sin(t*1.7); }
  }
  if(m==11.){ float a=uTime*.6+iA.w*9.; p=ry(p,a); n=ry(n,a); p.y+=.035*sin(t*1.3); }
  if(m==0.||m==1.||m==12.){ float w=clamp((.66-p.y)*1.7,0.,1.); w*=w; p.x+=w*.014*sin(t*1.5+p.y*7.+p.z*3.); p.z+=w*.012*cos(t*1.25+p.x*6.); }
  if(m==6.){ float w=aUv.x; p.y+=w*.035*sin(t*2.1-w*5.); p.z+=w*.05*sin(t*1.7-w*4.); p.x+=w*.02*cos(t*1.9-w*4.); }
  if(m==5.){ float b=fract(t*.21); float k=1.-.92*(smoothstep(.0,.012,b)-smoothstep(.02,.034,b)); p.y=mix(.845,p.y,k); }
  if(!base&&m!=9.&&m!=10.&&m!=11.){ // 몸통만 숨 쉬고 기운다 (받침은 그대로)
    float br=1.+.010*sin(t*1.6); p.y=(p.y-.1)*br*iC.y+.1; p.xz*=2.-iC.y-(br-1.);
    p.y-=.1; p=rx(p,iC.z-.13); p=rz(p,iC.w); n=rx(n,iC.z-.13); n=rz(n,iC.w); p.y+=.1;
  }
  vL=p; p=ry(p*iPos.w,iC.x); n=ry(n,iC.x); p+=iPos.xyz;
  vP=p; vN=n; vMat=aMat; vUv=aUv; vA=iA; vI=iB;
  if(uMirror>.5){ p.y=-p.y; }
  gl_Position=uVP*vec4(p,1.);
}
)";
static const char PIECE_FS[] = NOISE_FN LIGHT_FN BUMP_FN SCAN_FN R"(
in vec3 vP,vN,vMat,vL; in vec2 vUv; flat in vec4 vA,vI; out vec4 o; uniform float uMirror; uniform sampler2D uTag; const float TAG_TILT=.82;
void main(){
  if(uMirror>.5&&vP.y<.0) discard;
  float m=floor(vMat.x+.5), red=vA.x, real=vA.y>1.5?vA.y-2.:vA.y; vec3 V=normalize(uEye-vP), N=normalize(vN);
  if(uMirror>.5) V=normalize(vec3(uEye.x,-uEye.y,uEye.z)-vP);
  bool front=gl_FrontFacing!=(uMirror>.5);
  float dz=vA.z, dn=noise3(vL*vec3(9.,7.,9.)+vA.w*31.)*.75+vL.y*.22; if(dz>0.&&dn<dz*1.1) discard;
  vec3 team=mix(vec3(.10,.24,1.),vec3(1.,.055,.045),red), teamHi=mix(vec3(.36,.62,1.),vec3(1.,.34,.22),red);
  vec3 cloth=mix(vec3(.036,.034,.120),vec3(.125,.014,.026),red);
  vec3 GOLD=vec3(1.,.70,.33); Surf s; s.emis=vec3(0.); s.wrap=0.; s.metal=0.; s.ao=vMat.z; s.alb=cloth; s.rough=.7; s.spec=1.; vec3 extra=vec3(0.);
  bool fabric=m==0.||m==1.||m==6.||m==12.;
  if(fabric){ s.spec=.35; if(!front) N=-N; }
  if(m==0.){
    float e=vMat.y;
    if(front){
      // 우단: 결 무늬와 은은한 문양
      vec2 q=vUv*vec2(1.,1.6); float n=fbm(q*vec2(3.,5.)+vA.w*7.), fold=mix(vnoise(vec2(vUv.x*3.4+vA.w*3.,vUv.y*1.4)),vnoise(vec2(vUv.x*7.3+vA.w*5.,vUv.y*2.1+4.)),.35), wear=fbm(q*9.+vA.w*11.);
      // 마름모 덩굴 자수: 옷감보다 매끄러워 빛을 받으면 드러난다
      vec2 dm=vec2(vUv.x*3.8,vUv.y*7.); vec2 df=abs(fract(dm)-.5); float d1=abs(df.x+df.y-.40), d2=df.x+df.y; float pat=max(smoothstep(.045,.015,d1),smoothstep(.10,.06,d2)), pf=1.-smoothstep(.10,.30,fwidth(dm.x)+fwidth(dm.y)); pat*=pf;
      // 짜임: 가까이서만 보이는 실 결
      vec2 th=vUv*vec2(46.,60.); float tf=1.-smoothstep(.25,.8,max(fwidth(th.x),fwidth(th.y))), weave=sin(th.x*6.2831)*sin(th.y*6.2831)*tf;
      s.alb=cloth*(.30+1.25*n)*(.72+.56*fold)*(1.+.30*weave)*mix(.7,1.15,wear)+team*.045*pat; s.rough=.66-.26*pat-.10*fold; s.wrap=.25; s.spec=.35+.5*pat;
      N=normalize(N-slope(N,vP,fold)*.060-slope(N,vP,wear)*.0035*tf); N=normalize(N+weave*.05*normalize(cross(N,vec3(0.,1.,.01))));
      float g1=1.-smoothstep(.034,.040,e), g2=smoothstep(.050,.054,e)*(1.-smoothstep(.060,.064,e)), g=max(g1,g2); if(g>.5) N=normalize(vN);
      vec3 ge=slope(N,vP,e); N=normalize(N+ge*g1*clamp((e-.019)/.019,-1.,1.)*.95); // 둥근 금실 테두리
      float gn=fbm(vec2(vUv.x*8.,vUv.y*8.)); s.alb=mix(s.alb,GOLD*(.80+.25*gn),g); s.metal=g; s.rough=mix(s.rough,.26+.12*gn,g);
      float fr=pow(1.-max(dot(N,V),0.),3.); extra=team*fr*.30*(1.-g)+team*.010*(1.-g);
    } else { // 안감: 팀 색 비단, 깊을수록 어둡다
      float depth=clamp(e*7.,0.,1.); s.alb=team*mix(.40,.012,sqrt(depth)); s.rough=.40; s.ao*=mix(1.,.15,depth); extra=team*.09*(1.-depth); float g=1.-smoothstep(.030,.036,e); s.alb=mix(s.alb,GOLD*.8,g); s.metal=g; s.rough=mix(s.rough,.30,g); s.ao=mix(s.ao,1.,g); extra*=1.-g;
    }
  } else if(m==1.){ float fo=vnoise(vec2(vUv.x*4.,vUv.y*1.2)); N=normalize(N-slope(N,vP,fo)*.05); s.alb=cloth*(.20+.5*fo); s.rough=.75; s.ao*=.8; extra=team*.06*pow(1.-max(dot(N,V),0.),3.); }
  else if(m==2.||m==8.){ float n=fbm(vL.xy*24.+vL.z*17.); s.alb=GOLD*(.80+.30*n); s.metal=1.; s.rough=.24+.18*n; extra=GOLD*.035; if(m==8.) extra=GOLD*.10; }
  else if(m==3.){ float f=pow(1.-max(dot(N,V),0.),2.); vec3 g=mix(team,vec3(1.,.62,.12),real); s.alb=g*.3; s.rough=.06; extra=g*(.9+1.6*f)+g*2.6*pow(.5+.5*sin(uTime*1.6+vA.w*20.),12.); }
  else if(m==4.){ float f=pow(1.-max(dot(N,V),0.),2.5); s.alb=vec3(.002); s.rough=.9; s.ao=.1; vec3 g=mix(team,vec3(1.,.6,.15),real); extra=g*f*.012; }
  else if(m==5.){ vec3 g=mix(teamHi,vec3(1.,.74,.26),real); float k=max(dot(N,V),0.); o=vec4(g*(1.7+2.4*k*k)+vec3(.55)*pow(k,8.),1.); s.alb=vec3(0.); if(dz<=0.){ return; } }
  else if(m==6.){ s.alb=team*.5; s.rough=.3; s.wrap=.5; extra=team*.30+teamHi*.35*pow(1.-abs(dot(N,V)),2.); }
  else if(m==12.){ float e=vMat.y; s.alb=mix(team*.40,cloth,smoothstep(.0,1.,vUv.y)*.6)*(.7+.6*fbm(vec2(vUv.x*3.,vUv.y*9.))); s.rough=.50; float g=1.-smoothstep(.012,.015,e); s.alb=mix(s.alb,GOLD,g); s.metal=g; s.rough=mix(s.rough,.22,g); extra=team*.10*(1.-g); }
  else if(m==7.){ s.alb=vec3(.02); s.rough=.2; vec3 g=mix(team,vec3(1.,.62,.14),real); float p=.65+.35*sin(uTime*1.8+vA.w*30.); if(vL.y<.0985&&vL.y>.05) extra=g*(1.8+1.6*p)*(1.+2.*vI.x); }
  else if(m==13.){ float n=fbm(vL.xz*16.+vL.y*31.); s.alb=mix(vec3(.022,.018,.034),vec3(.060,.050,.085),n); s.rough=.16+.3*n; s.metal=.35; }
  else if(m==9.){ // 흑수정: 속에서 보랏빛이 번진다
    float n=noise3(vL*7.), v=1.-smoothstep(.0,.09,abs(noise3(vL*4.3+5.)-.5)), f=pow(1.-max(dot(N,V),0.),2.5), low=smoothstep(.75,.0,vL.y);
    s.alb=mix(vec3(.012,.008,.026),vec3(.050,.024,.105),n); s.rough=.07+.12*n; float p=.7+.3*sin(uTime*1.4+vL.y*4.+vA.w*9.);
    extra=vec3(.40,.10,1.35)*(low*low*.42*p+v*.60*p*low+f*.30)+vec3(.65,.35,1.6)*pow(abs(vUv.x*2.-1.),24.)*.7*0.; }
  else if(m==10.){ float n=noise3(vL*18.); s.alb=mix(vec3(.025,.02,.035),vec3(.10,.085,.13),n); s.rough=.7; }
  else if(m==11.){ float f=pow(1.-max(dot(N,V),0.),2.); s.alb=vec3(.3,.12,.7); s.rough=.05; extra=vec3(.55,.22,1.6)*(1.0+1.8*f)+vec3(1.1,.8,1.8)*pow(.5+.5*sin(uTime*1.2+vA.w*20.),10.); }
  else if(m>17.5){ // 쇠이빨: 검은 강철에 핏빛이 끝에서부터 번진다
    float t=clamp(vUv.y+.06,0.,1.), n=fbm(vL.xy*13.+vL.z*17.+vA.w*9.), g=vA.y, ed=smoothstep(.80,.99,abs(cos(vUv.x*12.5663))); s.alb=mix(vec3(.10,.09,.12),vec3(.52,.48,.56),n*.75); s.alb=mix(s.alb,vec3(.95,.86,.90),ed*.8*t); s.metal=1.; s.rough=.24+.30*n-.14*ed;
    float p=.75+.25*sin(uTime*2.4+vA.w*20.), vein=smoothstep(.055,.0,abs(n-.52-.10*sin(t*9.+vA.w*30.)))*(1.-ed); extra=vec3(1.,.055,.10)*g*(smoothstep(.62,1.,t)*1.1*p+vein*1.3*p+smoothstep(.20,.0,t)*.7)+vec3(.05,.035,.06)*ed; }
  else if(m>=16.){ // 번호 명패: 팀 색 칠보 위로 솟은 금 글자. 본체는 금판에 새긴 글자
    float n=fbm(vL.xy*30.+vL.z*23.+vA.w*5.), on=max(vI.x,vI.y*.35);
    if(m>16.5){ s.alb=GOLD*(.78+.32*n); s.metal=1.; s.rough=.20+.20*n; extra=GOLD*(.05+.22*real+.16*on); }
    else {
      vec2 px=1.4/vec2(textureSize(uTag,0)); float L=texture(uTag,vUv,-.7).r; vec2 g=vec2(texture(uTag,vUv+vec2(px.x,0.)).g-texture(uTag,vUv-vec2(px.x,0.)).g,texture(uTag,vUv+vec2(0.,px.y)).g-texture(uTag,vUv-vec2(0.,px.y)).g);
      N=normalize(N-(vec3(1.,0.,0.)*g.x+vec3(0.,-sin(TAG_TILT),cos(TAG_TILT))*g.y)*mix(2.6,-2.2,real)); vec2 q=abs(fract(vUv*vec2(8.,4.))-.5)*vec2(.448,.224);
      float ed=min(min(.219-q.x,.081-q.y),(.271-q.x-q.y)*.7071), under=texture(uTag,vUv-vec2(0.,px.y*2.2)).g; // 테두리 안쪽과 글자 아래의 그늘
      vec3 enamel=team*mix(.10,.34,smoothstep(.0,.05,ed))*(.75+.5*n), plate=vec3(1.,.72,.34)*(.80+.25*vnoise(vec2(vUv.x*60.,vUv.y*900.)));
      s.alb=mix(mix(enamel*(1.-.55*under),plate,real),mix(vec3(1.,.80,.46),vec3(.055,.026,.010),real),L); s.metal=mix(L,1.-L*.8,real); s.rough=mix(mix(.12,.22,L),.30,real); s.ao=smoothstep(-.004,.022,ed)*.65+.35;
      extra=mix(vec3(1.,.80,.48)*L*(.42+.35*on)+team*(.05+.10*on)*(1.-L),vec3(1.,.66,.24)*(1.-L)*(.24+.14*on),real);
    }
    extra+=vec3(1.,.12,.06)*vI.z*(.25+.2*sin(uTime*6.)); if(vI.w>0.){ s.alb*=1.-.35*vI.w; extra*=1.-.5*vI.w; }
  }
  else if(m>=14.){ // 메모 인장: 1 = X(아님), 2 = ?(의심), 3 = !(확신)
    float k=vI.x; vec3 g=k<1.5?vec3(.50,.66,1.):k<2.5?vec3(.66,.26,1.):vec3(1.,.50,.10);
    if(m>14.5){ float n=fbm(vL.xy*26.+vL.z*19.); s.alb=mix(GOLD,vec3(.62,.66,.78),k<1.5?.85:0.)*(.80+.30*n); s.metal=1.; s.rough=.20+.18*n; extra=s.alb*.05; }
    else {
      vec2 p=vUv; float d;
      if(k<1.5){ vec2 q=abs(p); d=length(q-vec2(min((q.x+q.y)*.5,.43)))-.125; }
      else if(k<2.5){ vec2 q=p-vec2(0.,.22); const float r=.265; float a=(q.x<0.&&q.y<0.)?min(length(q+vec2(r,0.)),length(q+vec2(0.,r))):abs(length(q)-r), t=length(vec2(q.x,q.y-clamp(q.y,-r-.13,-r))); d=min(min(a,t)-.110,length(p-vec2(0.,-.53))-.135); }
      else { float y=clamp(p.y,-.10,.55); d=min(length(p-vec2(0.,y))-mix(.080,.165,(y+.10)/.65),length(p-vec2(0.,-.50))-.145); }
      float aa=max(fwidth(d),.002), i=1.-smoothstep(-aa,aa,d), rr=length(p), n=fbm(p*5.+k*9.);
      // 앞면은 흑요석 접시, 글자는 그 위로 솟은 금속
      float h=smoothstep(.0,-.085,d); N=normalize(N-slope(N,vP,h)*.030*step(d,.02));
      float ring=smoothstep(.05,.0,abs(rr-.87));
      s.alb=mix(vec3(.014,.011,.024)+g*.030*n,mix(GOLD,g,.45)*1.05,max(i,ring*.6)); s.metal=max(i,ring*.6); s.rough=mix(.16+.2*n,.26,i);
      float p2=.85+.15*sin(uTime*2.2+vA.w*20.); extra=mix(g,vec3(1.),.22)*i*(k<1.5?1.15:1.7)*p2+g*(exp(-max(d,0.)*15.)*(1.-i)*.26*p2+ring*.10);
      s.ao=mix(smoothstep(1.15,.70,rr)*.8+.2,1.,i);
    }
    extra+=g*vI.y*1.6; // 새로 찍거나 바꾼 순간의 번쩍임
  }
  float sh=uMirror>.5?.8:shadowAt(vP,N); if(fabric) sh=mix(sh,1.,.12);
  s.emis=extra; vec3 c=shade(s,vP,N,V,sh,vec3(0.),0.);
  // 뒤에서 넘어오는 테두리 빛: 검은 배경에서 윤곽이 살아난다
  if(fabric||m==13.){ float rim=pow(1.-max(dot(N,V),0.),2.6)*smoothstep(-.1,.9,dot(N,normalize(vec3(-.35,.75,-.6)))); c+=mix(vec3(.62,.56,1.25),teamHi*1.3,.6)*rim*.42; }
  c*=mix(.62,1.,smoothstep(.0,.35,vL.y));
  if(m<9.||(m>=12.&&m<14.)){ // 상태 표시
    float fr=pow(1.-max(dot(N,V),0.),1.8);
    if(m==4.||(fabric&&!front)) fr=0.;
    if(m<1.5) c=mix(c,vec3(1.,.62,.19)*(dot(c,vec3(.35,.45,.20))*1.9+.06),real*(1.-red)*(.50+.45*fr)); // 등만 보이는 내 본체는 옷까지 금빛으로 물든다
    c+=vec3(1.,.74,.32)*fr*real*(fabric?.30:.50); c+=mix(teamHi,vec3(1.),.5)*fr*(vI.x*.34+vI.y*.12*(.6+.4*sin(uTime*3.)));
    c+=vec3(1.,.10,.06)*(fr*1.6+.10)*vI.z*(.6+.4*sin(uTime*6.));
    if(vI.w>0.){ float g=dot(c,vec3(.3,.5,.2)); c=mix(c,vec3(g)*vec3(.72,.70,.95)+vec3(.03,.025,.06),vI.w*.62); }
  }
  c+=scanLight(vP,normalize(vN));
  if(dz>0.){ float ed=1.-smoothstep(.0,.085,dn-dz*1.1); c+=mix(vec3(1.6,.35,.06),teamHi*2.,.35)*ed*2.4; }
  o=vec4(c,1.);
}
)";
static const char DEPTH_FS[] = NOISE_FN R"(
in vec3 vP,vN,vMat,vL; in vec2 vUv; flat in vec4 vA,vI;
void main(){ float dz=vA.z; if(dz>0.&&noise3(vL*vec3(9.,7.,9.)+vA.w*31.)*.75+vL.y*.22<dz*1.1) discard; }
)";

// ---------------------------------------------------------------- 칸 표시 / 바닥 빛 (판에 붙는 육각 스티커)
static const char DECAL_VS[] = R"(
layout(location=4) in vec4 iPos; layout(location=5) in vec4 iCol; layout(location=6) in vec4 iS; uniform mat4 uVP; uniform float uFlip;
out vec2 vUv; out vec3 vP; flat out vec4 vC,vS;
void main(){ vec2 q=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.; vUv=q; vC=iCol; vS=iS; vP=iPos.xyz+vec3(q.x,0.,q.y)*iPos.w; gl_Position=uVP*vec4(vP,1.); }
)";
// 종류(vS.x): 0 이동 가능, 1 스캔 흔적, 2 스캔 미리보기, 3 장애물 1칸, 4 장애물 후보, 5 본체 공개, 6 선택, 7 처형 대상, 8 바닥 빛, 9 닿은 그림자, 10 추적, 11 퍼지는 파동, 12 석판 그림자, 13 조준 고리, 14 마법진, 15 가는 물결, 16 도는 안개
static const char DECAL_FS[] = NOISE_FN R"(
in vec2 vUv; in vec3 vP; flat in vec4 vC,vS; out vec4 o; uniform float uTime;
float hexSd(vec2 d){ d=abs(d); return max(d.x,d.x*.5+d.y*.8660254)-.5; }
float ln(float d,float w){ return exp(-d*d/(w*w)); }
void main(){
  int k=int(vS.x+.5); float t=uTime; vec2 p=vUv; float r=length(p), a=0.; vec3 c=vC.rgb; float born=clamp(vS.y,0.,1.), add=1.;
  float h=hexSd(p*.58);
  if(k==8){ a=exp(-r*r*3.2)*(1.-smoothstep(.8,1.,r)); o=vec4(c*a*vC.a,0.); return; }
  if(k==9){ a=exp(-r*r*3.6)*(1.-smoothstep(.75,1.,r))*vC.a; o=vec4(0.,0.,0.,a); return; }
  if(k==12){ vec2 q=abs(p*6.4); float d=length(max(q-vec2(5.2,4.5),0.)); a=exp(-d*d*2.2); float gl=exp(-d*2.4)*.16*(1.-smoothstep(5.5,6.35,max(q.x,q.y))); o=vec4(vec3(.30,.13,.85)*gl*(1.-a*.7),a*.72); return; }
  if(k==11){ float w=born*1.; a=ln(r-w,.07+.05*born)*(1.-born); o=vec4(c*a*vC.a*4.,0.); return; }
  if(k==13){ float an=atan(p.y,p.x)+vS.z; a=ln(r-.86,.024)*1.7+ln(r-.73,.011)*.8+step(.5,fract(an*20./6.2831+t*.35))*ln(r-.795,.022)+exp(-abs(r-.86)*13.)*.30; a*=1.-smoothstep(.93,1.,r); o=vec4(c*a*vC.a*1.15,0.); return; }
  if(k==14){ // 마법진: 두 겹 고리 사이의 눈금과 육망성
    float g=max(born,.02), q=r/(.95*g), an=atan(p.y,p.x)+vS.z; vec2 d=vec2(cos(an),sin(an))*q; const vec2 e=vec2(.8660254,.5);
    float t1=max(max(dot(d,vec2(0.,-1.)),dot(d,e)),dot(d,vec2(-e.x,e.y))), t2=max(max(dot(d,vec2(0.,1.)),dot(d,-e)),dot(d,vec2(e.x,-e.y)));
    float tick=step(.72,fract(an*48./6.2831))*smoothstep(.84,.86,q)*(1.-smoothstep(.91,.93,q)), dots=0.; for(int i=0;i<6;i++){ float w=float(i)*1.0472+.5236; dots+=exp(-pow(length(d-vec2(cos(w),sin(w))*.80),2.)*420.); }
    a=ln(q-.97,.016)*1.3+ln(q-.80,.011)+ln(t1-.40,.011)*step(q,.80)+ln(t2-.40,.011)*step(q,.80)+ln(q-.30,.012)*.9+tick*.55+dots*.9+exp(-q*q*3.4)*.20; a*=(1.-smoothstep(.99,1.05,q));
    a*=vC.a; o=vec4(c*a*.95,min(a*.18,.3)); return; }
  if(k==15){ a=ln(r-.93,.013)*2.0+exp(-max(.93-r,0.)*16.)*step(r,.93)*.42; a*=1.-smoothstep(.96,1.,r); o=vec4(c*a*vC.a*1.6,0.); return; }
  if(k==16){ // 연막: 말을 감싸고 도는 안개 고리
    float w=t*.55+vS.z+(1.-r)*2.6; vec2 q=mat2(cos(w),sin(w),-sin(w),cos(w))*p; float n=fbm(q*2.7+vS.z*5.), m=fbm(q*6.5-vS.z*3.); a=smoothstep(.34,.62,r)*(1.-smoothstep(.70,1.,r))*smoothstep(.30,.68,n+.22*(m-.5))*vC.a;
    o=vec4(c*a*(.45+.95*n),a*.62); return; }
  float edge=ln(h+.045,.016), glow=exp(-abs(h+.045)*22.), inside=1.-smoothstep(-.05,-.03,h);
  float pulse=.5+.5*sin(t*3.2+vS.z);
  if(k==0){ // 금빛 문양 고리
    float an=atan(p.y,p.x), rr=ln(r-.46,.018), tick=step(.5,fract(an*12./6.2831+t*.08))*ln(r-.55,.020), dot0=exp(-r*r*70.);
    float star=smoothstep(.030,.0,pow(pow(abs(p.x)+1e-4,.6)+pow(abs(p.y)+1e-4,.6),1./.6)-.22);
    a=edge*1.1+glow*.32+inside*(.035+.045*pulse)+rr*.7+tick*.6+star*(.7+.5*pulse)+dot0; a*=smoothstep(0.,.3,born);
  } else if(k==1){ float st=smoothstep(.35,.5,abs(fract((p.x+p.y)*3.2)-.5)*2.)*.0+smoothstep(.55,.75,sin((p.x-p.y)*17.)*.5+.5);
    a=inside*(.16+.20*st)+edge*1.0+glow*.35; float sw=ln(fract(t*.35)*3.-1.5-p.y,.22); a+=inside*sw*.22; }
  else if(k==2){ float sw=ln(fract(t*.7)*3.-1.5-p.y,.25); a=inside*(.10+.06*pulse+.22*sw)+edge*1.1+glow*.4; }
  else if(k==3){ float st=smoothstep(.45,.6,sin((p.x+p.y)*20.)*.5+.5); a=inside*(.10+.26*st)+edge*1.2+glow*.45; }
  else if(k==4){ a=inside*(.02+.07*pulse)+edge*.95+glow*.22; }
  else if(k==5){ float an=atan(p.y,p.x); a=ln(r-(.70+.06*pulse),.03)*1.6+ln(r-.84,.012)+exp(-r*r*2.6)*.14+smoothstep(.75,1.,cos(an*8.+t*.8))*ln(r-.62,.12)*.35; a*=1.-smoothstep(.92,1.,r); }
  else if(k==6){ float an=atan(p.y,p.x); a=ln(r-.66,.022)*1.5+ln(r-.76,.010)+step(.55,fract(an*16./6.2831-t*.22))*ln(r-.71,.026)+exp(-r*r*3.)*.5+edge*.9+glow*.3; a*=1.-smoothstep(.93,1.,r); }
  else if(k==7){ float an=atan(p.y,p.x), rr=.70+.05*pulse; float gap=smoothstep(.35,.45,abs(fract(an*4./6.2831+.125+t*.10)-.5)*2.); a=ln(r-rr,.034)*1.7*gap+exp(-r*r*3.)*(.35+.3*pulse)+edge+glow*.4; a*=1.-smoothstep(.93,1.,r); }
  else if(k==10){ float an=atan(p.y,p.x); a=ln(r-.74,.018)*step(.5,fract(an*8./6.2831+t*.12))*1.5+ln(r-.62,.010)+exp(-r*r*3.)*.2; a*=1.-smoothstep(.93,1.,r); }
  if(k==0) a*=.62;
  a*=vC.a; o=vec4(c*a*1.55,min(a*.22,.35));
}
)";

// ---------------------------------------------------------------- 입자: 먼지, 불티, 연막
static const char PART_VS[] = R"(
layout(location=4) in vec4 iPos; layout(location=5) in vec4 iCol; layout(location=6) in vec4 iS; uniform mat4 uVP; uniform vec3 uRight,uUp;
out vec2 vUv; flat out vec4 vC,vS;
void main(){ vec2 q=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.; vUv=q; float a=iS.y; if(iS.w>0.) q.y*=iS.w; vec2 r=vec2(q.x*cos(a)-q.y*sin(a),q.x*sin(a)+q.y*cos(a)); vC=iCol; vS=iS;
  gl_Position=uVP*vec4(iPos.xyz+(uRight*r.x+uUp*r.y)*iPos.w,1.); }
)";
static const char PART_FS[] = NOISE_FN R"(
in vec2 vUv; flat in vec4 vC,vS; out vec4 o; uniform sampler2D uT; uniform float uTime;
void main(){
  if(vS.x>10.5){ // 칼자국: 바깥날이 날카롭고 안쪽으로 결이 흩어지는 초승달. vS.z = 그어진 정도
    vec2 q=vUv+vec2(0.,1.10); float r=length(q), an=atan(q.x,q.y), h=mix(-.80,1.05,vS.z), w=.27*pow(max(cos(clamp(an*2.02,-1.57,1.57)),0.),.80), y=(1.35-r)/max(w,.004); if(y<-.2||y>1.2) discard;
    float cut=smoothstep(h+.02,h-.10,an), n=vnoise(vec2(y*9.+3.,an*3.)), edge=smoothstep(-.03,.05,y), a=edge*exp(-y*3.4)*(1.-smoothstep(.7,1.1,y))*(.45+.85*n)*cut, core=edge*exp(-y*15.)*cut, head=exp(-pow((an-h+.06)*14.,2.))*edge*exp(-y*3.)*(1.-smoothstep(.9,1.,vS.z));
    o=vec4((vC.rgb*a*1.5+mix(vC.rgb,vec3(1.),.75)*(core*2.4+head*1.6))*vC.a,0.); return; }
  if(vS.x>9.5){ // 돌 조각: 구르며 번득이는 검은 돌, 깨진 가장자리는 달아 있다
    float s=vS.z*37., spin=uTime*(4.+5.*fract(s*.37))+s*3., tw=cos(spin); vec2 p=vec2(vUv.x/max(abs(tw),.16),vUv.y); float d=-1.;
    for(int i=0;i<5;i++){ float a=float(i)*1.2566+.8*(fract(s*.173*float(i+1))-.5), m=.42+.42*fract(s*.611*float(i+2)); d=max(d,dot(p,vec2(cos(a),sin(a)))-m); }
    float e=fwidth(vUv.y)*1.6, al=1.-smoothstep(-e,e,d); if(al<.02) discard;
    float cut=step(0.,p.x*(fract(s*.9)-.5)+p.y*.6+.1*(fract(s*1.7)-.5)), lit=.30+.70*pow(abs(sin(spin+cut*1.1)),3.), rim=smoothstep(-.20,-.02,d);
    o=vec4((mix(vec3(.018,.014,.034),vec3(.115,.095,.18),lit*(.35+.65*cut))+vC.rgb*(rim*.95+.05)*(.4+.8*lit))*al*vC.a,al*vC.a); return; }
  if(vS.x>8.5){ // 함정 표시: 어두운 원판 위의 맞물린 이빨
    vec2 p=vUv; float r=length(p); if(r>1.) discard; float e=1.7*fwidth(r), an=atan(p.y,p.x);
    float gu=.045+.30*abs(fract(p.x*2.1+.5)-.5)*2., gd=.045+.30*abs(fract(p.x*2.1)-.5)*2., up=smoothstep(gu-e,gu+e,p.y), dn=smoothstep(gd-e,gd+e,-p.y), jaw=max(up,dn)*(1.-smoothstep(.60,.60+e,r));
    float ring=(1.-smoothstep(.040,.040+e,abs(r-.74)))*step(.16,abs(fract(an*4./6.2831+vS.z)-.5)*2.), a=max(jaw,ring), halo=exp(-abs(r-.74)*7.)*.34+exp(-r*r*5.)*.34, dark=(1.-smoothstep(.76,.99,r))*.70;
    o=vec4((mix(vC.rgb*1.5,vec3(1.35,1.1,1.1),jaw*smoothstep(.62,.05,abs(p.y))*.75)*a+vC.rgb*halo)*vC.a,max(a,dark)*vC.a); return; }
  if(vS.x>7.5){ // 위장 표시: 어두운 원판 위의 금빛 가면
    vec2 p=vUv; float r=length(p); if(r>1.) discard; float e=1.7*fwidth(r), an=atan(p.y,p.x);
    float k=1.-.40*smoothstep(.12,-.62,p.y); vec2 q=vec2(abs(p.x)/(.50*k),abs(p.y-.01)/.55); float f=pow(pow(q.x,2.6)+pow(q.y,2.6),1./2.6), face=1.-smoothstep(1.-2.*e,1.+2.*e,f);
    vec2 v=vec2(abs(p.x)-.205,p.y-.115); v=vec2(v.x*.94+v.y*.34,v.y*.94-v.x*.34); float eye=1.-smoothstep(1.-6.*e,1.+6.*e,length(v/vec2(.150,.072)));
    float my=-.115-.55*p.x*p.x*-1.-.22, mouth=(1.-smoothstep(.030,.030+e,abs(p.y-my+.02)))*(1.-smoothstep(.17,.17+e,abs(p.x)));
    float ring=(1.-smoothstep(.036,.036+e,abs(r-.76)))*step(.22,abs(fract(an*6./6.2831+vS.z)-.5)*2.), solid=face*(1.-eye)*(1.-mouth), a=max(solid,ring), halo=exp(-abs(r-.76)*7.)*.34+exp(-r*r*5.)*.26, dark=(1.-smoothstep(.78,.99,r))*.70;
    vec3 g=mix(vec3(1.,.60,.20),vec3(1.5,1.2,.75),smoothstep(-.5,.5,p.y+.35*p.x)); o=vec4((mix(vC.rgb*1.6,g*1.15,solid)*a+vC.rgb*halo*(1.-face))*vC.a,max(a,dark)*vC.a); return; }
  if(vS.x>6.5){ // 보호막: 육각 판을 이어 붙인 둥근 막
    vec2 p=vUv; float r=length(p); if(r>1.) discard; vec3 n=vec3(p,sqrt(1.-r*r)); float f=pow(1.-n.z,2.4), lat=asin(clamp(n.y,-1.,1.)), lon=atan(n.x,n.z)+uTime*.22+vS.z*6.;
    vec2 q=vec2(lon*2.3873,lat*2.3873), s=vec2(1.,1.7320508); vec4 hc=floor(vec4(q,q-vec2(.5,1.))/s.xyxy)+.5; vec4 h=vec4(q-hc.xy*s,q-(hc.zw+.5)*s); bool A=dot(h.xy,h.xy)<dot(h.zw,h.zw); vec2 g=abs(A?h.xy:h.zw), id=A?hc.xy:hc.zw+7.3;
    float hd=max(g.x,dot(g,vec2(.5,.8660254))), fw=fwidth(hd)*1.2, line=smoothstep(.455-fw,.49,hd)*(1.-smoothstep(.6,1.2,fwidth(q.x)+fwidth(q.y))), cell=pow(.5+.5*sin(uTime*1.7+hash12(id)*40.),6.), sw=exp(-pow(n.y-(fract(uTime*.31+vS.z)*3.-1.5),2.)*22.);
    float spec=pow(max(dot(n,normalize(vec3(-.42,.62,.66))),0.),46.)*1.3+pow(max(dot(n,normalize(vec3(.55,-.35,.70))),0.),20.)*.16, edge=1.-smoothstep(.965,1.,r);
    vec3 c=vC.rgb*(f*1.35+line*(.10+.75*f+.55*sw)+cell*.13*(1.-line)+.035)+mix(vC.rgb,vec3(1.),.7)*(spec+pow(f,3.)*.5); o=vec4(c*edge*vC.a,(f*.30+line*.06)*edge*vC.a); return; }
  if(vS.x>5.5){ // 촛불: 심지 둘레의 푸른 기, 흔들리며 가늘어지는 불꽃
    float y=vUv.y*.5+.5, sway=(fbm(vec2(vS.z*7.+y*1.6,uTime*1.9+vS.z*3.))-.5)*y*y*1.5, x=vUv.x-sway, w=.40*pow(max(y,.001),.42)*pow(max(1.-y,0.),.78)*1.55; float d=abs(x)/max(w,.001), f=smoothstep(1.,.25,d)*smoothstep(0.,.06,y);
    vec3 c=mix(vec3(1.,.33,.05),vec3(1.,.78,.36),smoothstep(.95,.1,d+y*.35)); c=mix(c,vec3(.25,.35,1.2),smoothstep(.16,.02,y)*.8); float core=smoothstep(.62,.05,length(vec2(x/.17,(y-.34)/.34)));
    float r=length(vUv*vec2(1.,.75)+vec2(0.,.12)); o=vec4((c*f*(1.5+2.2*(1.-y))+vec3(1.,.86,.55)*core*3.2+vec3(1.,.42,.12)*exp(-r*r*7.)*.16*(1.-smoothstep(.7,1.,r)))*vC.a,0.); return; }
  if(vS.x>4.5){ // 연막 표시: 어두운 원판 위의 구름과 둘레를 도는 안개 결
    vec2 p=vUv; float r=length(p); if(r>1.) discard; float an=atan(p.y,p.x), e=1.6*fwidth(r);
    vec2 q=p-vec2(0.,-.02); float d=min(min(length(q-vec2(-.24,-.05))-.185,length(q-vec2(.01,.10))-.265),length(q-vec2(.27,-.04))-.175); vec2 b=abs(q-vec2(.015,-.125))-vec2(.255,.0); d=min(d,length(max(b,0.))-.11);
    float cloud=1.-smoothstep(-e,e,d), rim=1.-smoothstep(.030,.030+e,abs(d+.030)), arc=.5+.5*sin(an*3.+vS.z*2.2), ring=(1.-smoothstep(.034+.022*arc,.034+.022*arc+e,abs(r-.74)))*(.45+.55*arc), wisp=(1.-smoothstep(.016,.016+e,abs(r-.88+.03*sin(an*6.-vS.z*3.))))*smoothstep(.45,.9,sin(an*2.-vS.z*1.6)*.5+.5);
    float a=max(max(cloud,ring),wisp*.8), halo=exp(-abs(r-.74)*7.)*.34+exp(-r*r*6.)*.34, dark=(1.-smoothstep(.76,.99,r))*.66;
    vec3 k=vC.rgb*(ring+wisp*.8)*1.7+mix(vC.rgb*.85,vec3(1.25),smoothstep(-.32,.34,p.y))*cloud*(.95+.55*rim); o=vec4((k+vC.rgb*halo*(1.-cloud))*vC.a,max(a,dark)*vC.a); return; }
  if(vS.x>3.5){ // 추적 표식: 어두운 원판 위에서 도는 조준 문양
    vec2 p=vUv; float r=length(p); if(r>1.) discard; float an=atan(p.y,p.x), q=abs(fract(an/1.5707963+.5)-.5), e=1.7*fwidth(r);
    #define LN(d,w) (1.-smoothstep(w,w+e,abs(d)))
    float ring=LN(r-.70,.045)*step(.10,q), in0=LN(r-.40,.030)*step(q,.30), tick=(1.-smoothstep(.040,.040+e,min(abs(p.x),abs(p.y))))*step(.52,r)*step(r,.94), dot0=1.-smoothstep(.135,.135+e,abs(p.x)+abs(p.y));
    float a=max(max(ring,tick),max(in0*.85,dot0)), halo=exp(-abs(r-.70)*7.)*.34+exp(-r*r*7.)*.30, dark=(1.-smoothstep(.72,.99,r))*.62;
    o=vec4((vC.rgb*a*1.9+vec3(1.)*dot0*.7+vC.rgb*halo)*vC.a,max(a,dark)*vC.a); return; }
  if(vS.x>2.5){ float y=vUv.y*vUv.y, a=(exp(-y*6.)*.55+exp(-y*60.)*1.9)*smoothstep(1.,1.-min(.6,vS.w*1.5+.02),abs(vUv.x))*(1.-y)*vC.a; o=vec4(vC.rgb*a,0.); return; } // 빛줄기
  float r=length(vUv); if(r>1.) discard;
  if(vS.x>1.5){ float i=vS.z; vec2 c=vec2(mod(i,6.),floor(i/6.)); vec4 q=texture(uT,(c+vec2(vUv.x*.5+.5,.5-vUv.y*.5))/vec2(6.,3.)); vec3 k=pow(q.rgb,vec3(2.2)); o=vec4(k*q.a*1.5+k*k*q.a*1.6,q.a)*vC.a; return; } // 구슬 그림
  if(vS.x>.5){ float n=fbm(vUv*1.6+vS.z*19.), a=smoothstep(1.,.15,r)*smoothstep(.28,.75,n+.25*(1.-r))*vC.a; o=vec4(vC.rgb*(.55+.8*n)*a,a); return; }
  float a=(exp(-r*r*9.)*1.2+exp(-r*r*60.)*2.)*(1.-r)*vC.a; o=vec4(vC.rgb*a,0.); }
)";

// ---------------------------------------------------------------- 레이저: 두 점을 잇는 광선과 부채꼴 빛의 막
// iPos = 시작점과 반폭, iCol = 색과 세기, iS = 끝점과 종류(0 굵은 광선, 1 가는 유도선, 3 빛의 막)
static const char BEAM_VS[] = R"(
layout(location=4) in vec4 iPos; layout(location=5) in vec4 iCol; layout(location=6) in vec4 iS; uniform mat4 uVP; uniform vec3 uEye,uScanA;
out vec2 vUv; flat out vec4 vC; flat out vec3 vK;
void main(){
  vec2 q=vec2(gl_VertexID&1,gl_VertexID>>1); vec3 A=iPos.xyz,B=iS.xyz,p; float L=length(B-A);
  vC=iCol; vK=vec3(iS.w,L,iPos.w);
  if(iS.w>2.5){ float w=(q.x*2.-1.)*iPos.w*mix(.03,1.,q.y); p=mix(A,B,q.y)+vec3(-uScanA.y,0.,uScanA.x)*w; vUv=vec2(w,q.y); }
  else { vec3 d=(B-A)/max(L,.001); float cap=iPos.w*.8; p=mix(A-d*cap,B+d*cap,q.x); p+=normalize(cross(d,uEye-p))*(q.y*2.-1.)*iPos.w; vUv=vec2(mix(-cap,L+cap,q.x),q.y*2.-1.); }
  gl_Position=uVP*vec4(p,1.);
}
)";
static const char BEAM_FS[] = NOISE_FN R"(
in vec2 vUv; flat in vec4 vC; flat in vec3 vK; out vec4 o; uniform float uTime;
float ln(float d,float w){ return exp(-d*d/(w*w)); }
void main(){
  float t=uTime; vec3 c=vC.rgb, hot=mix(c,vec3(1.),.72);
  if(vK.x>2.5){ // 빛의 막: 떠도는 먼지에 걸린 얇은 빛 + 결마다 갈라진 가는 광선 + 좌우로 훑는 주사선
    float y=vUv.y, hw=vK.z*mix(.03,1.,y), u=vUv.x/hw, au=abs(u); if(au>1.) discard;
    float fade=1.-smoothstep(.975,1.,au), near=1./(.22+y*1.5), n=fbm(vec2(u*2.6*y+t*.13,y*3.6-t*.55)), n2=fbm(vec2(u*7.*y-t*.3,y*9.+t*.9));
    float rays=pow(.5+.5*cos(u*61.+2.2*sin(u*7.+t*1.7)),18.)*(.35+.65*vnoise(vec2(u*17.,t*6.)));
    float g=.985*sin(t*15.), sw=ln(u-g,.018+.01*y)*1.9+exp(-abs(u-g)*9.)*.30;
    float a=(.055+.23*smoothstep(.28,.78,n)*(.5+n2))*near+rays*.17*near+sw*.42+ln(au-.985,.010+.004/max(y,.1))*1.15+exp(-y*13.)*1.3+exp(-(1.-y)*30.)*.95;
    vec3 k=c*a+hot*(sw*.35+exp(-y*20.)*1.2+exp(-(1.-y)*70.)*1.1); o=vec4(k*fade*vC.a,0.); return; }
  float x=vUv.x, y=vUv.y, L=vK.y, cap=vK.z*.8, end=smoothstep(-cap,cap*.35,x)*smoothstep(-cap,cap*.35,L-x), win=(1.-y*y); win*=win;
  if(vK.x>.5){ float dash=.62+.38*smoothstep(.30,.45,abs(fract(x*3.4-t*2.6)-.5)); o=vec4((c*(ln(y,.42)*.9+exp(-abs(y)*5.)*.22)+hot*ln(y,.14)*1.7)*dash*win*end*vC.a,0.); return; }
  // 굵은 광선: 하얗게 탄 심, 색이 도는 몸, 흐르는 기운, 둘레를 감아 도는 두 가닥
  float flow=fbm(vec2(x*1.7-t*8.5,y*2.2+t*.4)), pack=exp(-pow(fract(x*.36-t*1.9)-.5,2.)*46.), wob=.030*sin(x*9.-t*21.)*vnoise(vec2(x*2.,t*7.));
  float core=ln(y-wob,.060+.025*pack)*3.0, body=ln(y,.17)*(.8+.8*pack)*(.5+.9*flow), haze=exp(-abs(y)*4.6)*(.06+.40*smoothstep(.34,.75,flow));
  float fil=0.; for(float i=0.;i<2.;i++){ float a=x*5.2-t*13.+i*3.14159+.7*sin(x*1.3+t*2.3), z=cos(a); fil+=ln(y-.47*sin(a),.026+.018*(z+1.))*(.50+.45*z); }
  o=vec4((mix(c,vec3(1.),.55)*core+c*(body*1.7+haze*1.2)+mix(c,hot,.30)*fil*1.7)*win*end*vC.a,0.);
}
)";

// ---------------------------------------------------------------- 빛 번짐과 마무리
static const char DOWN_FS[] = R"(
in vec2 vUv; out vec4 o; uniform sampler2D uT; uniform vec2 uPx; uniform float uFirst;
vec3 f(vec2 d){ vec3 c=min(texture(uT,vUv+d*uPx).rgb,vec3(24.)); if(uFirst>.5){ float l=max(c.r,max(c.g,c.b)); c*=smoothstep(1.0,2.8,l); } return c; }
void main(){ vec3 c=f(vec2(0.))*4.+f(vec2(-1.,-1.))+f(vec2(1.,-1.))+f(vec2(-1.,1.))+f(vec2(1.,1.)); o=vec4(c/8.,1.); }
)";
static const char UP_FS[] = R"(
in vec2 vUv; out vec4 o; uniform sampler2D uT; uniform vec2 uPx; uniform float uK;
void main(){ vec3 c=vec3(0.); c+=texture(uT,vUv+vec2(-2.,0.)*uPx).rgb+texture(uT,vUv+vec2(2.,0.)*uPx).rgb+texture(uT,vUv+vec2(0.,-2.)*uPx).rgb+texture(uT,vUv+vec2(0.,2.)*uPx).rgb;
  c+=2.*(texture(uT,vUv+vec2(-1.,1.)*uPx).rgb+texture(uT,vUv+vec2(1.,1.)*uPx).rgb+texture(uT,vUv+vec2(-1.,-1.)*uPx).rgb+texture(uT,vUv+vec2(1.,-1.)*uPx).rgb); o=vec4(c/12.*uK,1.); }
)";
static const char FINAL_FS[] = NOISE_FN R"(
in vec2 vUv; out vec4 o; uniform sampler2D uT,uBloom; uniform float uTime,uExposure;
vec3 aces(vec3 x){ return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.); }
void main(){ vec4 s=texture(uT,vUv); vec3 b=texture(uBloom,vUv).rgb; float a=clamp(s.a,0.,1.);
  vec3 c=s.rgb*uExposure+b*.50; c=mix(vec3(dot(c,vec3(.3,.55,.15))),c,1.12); c=pow(aces(c),vec3(1./2.2));
  float n=hash12(gl_FragCoord.xy+fract(uTime)*91.)-.5; c+=n*.012*a;
  // 판 바깥으로 새는 빛은 더하기로 합쳐진다 (알파 0 + 색)
  vec2 e=smoothstep(vec2(0.),vec2(.03),vUv)*smoothstep(vec2(0.),vec2(.03),1.-vUv); float f=mix(e.x*e.y,1.,a);
  o=vec4(max(c,0.)*f,a); }
)";
