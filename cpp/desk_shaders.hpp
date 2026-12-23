// 테이블 위 구슬 주머니의 셰이더. 천은 (둘레 각, 옆모습의 위치) 만 받아 꼭짓점 셰이더에서 모양을 만든다: 입구가 벌어지고 눌리는 움직임이 진짜 천처럼 이어진다.
#pragma once
#include "wheel_shaders.hpp"

/** 주머니의 겉면. uBag = 입구가 벌어진 정도(0~1), 눌린 정도, 안에서 새는 빛, 몸을 돌린 각 (앞의 문장이 보는 사람을 향하게). knob() = 속에 든 구슬이 천을 밀어낸 볼록한 자국 */
#define BAG_FN R"(
uniform vec4 uBag; const float TAU=6.2831853;
const vec2 BA[12]=vec2[12](vec2(-.62,.0),vec2(0.,.0),vec2(.66,.0),vec2(.91,.15),vec2(.985,.42),vec2(.92,.72),vec2(.72,.97),vec2(.565,1.10),vec2(.605,1.21),vec2(.70,1.32),vec2(.80,1.40),vec2(.90,1.44));
const vec2 BB[12]=vec2[12](vec2(-.62,.0),vec2(0.,.0),vec2(.66,.0),vec2(.92,.15),vec2(1.,.42),vec2(.95,.71),vec2(.79,.96),vec2(.665,1.09),vec2(.735,1.19),vec2(.86,1.28),vec2(.98,1.34),vec2(1.08,1.36));
vec2 prof(float v){ float x=clamp(v,0.,1.)*9.; int i=int(min(floor(x),8.)); float t=x-float(i); vec2 a=mix(BA[i],BB[i],uBag.x),b=mix(BA[i+1],BB[i+1],uBag.x),c=mix(BA[i+2],BB[i+2],uBag.x),d=mix(BA[i+3],BB[i+3],uBag.x); return .5*(2.*b+(c-a)*t+(2.*a-5.*b+4.*c-d)*t*t+(3.*b-a-3.*c+d)*t*t*t); }
float fold(float a){ return .72*cos(a*15.+.8*sin(a*2.))+.34*cos(a*8.+1.3); }
float ruck(float v){ float q=(v-.667)/.07, b=smoothstep(.12,.62,v), h=smoothstep(.68,1.,v); return .062*b*b*(1.-.40*exp(-q*q))+.040*h; }
float knob(float a,float v){ vec2 g=vec2(a*1.4323945,(v-.045)*8.6); g.x+=.5*mod(floor(g.y),2.); vec2 f=fract(g)-.5; float d=clamp(1.-dot(f,f)*4.,0.,1.); return d*d*(3.-2.*d)*smoothstep(.05,.14,v)*smoothstep(.60,.44,v); }
vec3 skin(float a,float v){ vec2 q=prof(v); q.x+=.040*knob(a,v); float h=smoothstep(.68,1.,v), r=q.x+fold(a)*ruck(v)*(1.-.25*uBag.x)+.028*cos(a*5.+2.)*sin(3.14159*min(v/.6,1.)); float y=q.y+h*h*.034*cos(a*15.+.8*sin(a*2.)+1.1); r*=1.+.10*uBag.y*sin(3.14159*min(v/.75,1.)); y*=1.-.13*uBag.y; return vec3(sin(a)*r,y,cos(a)*r); }
)"

/** aMat.x: 0 = 천 (aUv = 둘레, 옆모습), 1 = 목을 두른 끈 (aUv = 둘레, 단면의 각. aMat.y = 높이), 2 = 목에 매달린 단단한 장식, 3 = 천 위에 늘어진 끈과 술 (aP = 둘레 각, 옆모습, 굵기. aUv = 길이, 단면의 각), 4 = 보석 */
static const char BAG_VS[] = R"(
layout(location=0) in vec3 aP; layout(location=1) in vec3 aN; layout(location=2) in vec2 aUv; layout(location=3) in vec3 aM;
uniform mat4 uVP,uView; out vec2 vUv,vP; out vec3 vW,vN,vL,vMat; out float vF;
)" BAG_FN R"(
void main(){ int m=int(aM.x+.5); vec3 p,n; vF=0.; vUv=aUv; vMat=aM; vP=vec2(0.);
  if(m==2||m==4){ p=aP+vec3(0.,skin(0.,.600).yz); n=aN; }
  else { float a=m==3?aP.x:aUv.x*TAU, v=m==3?aP.y:m==1?.667+aM.y:aUv.y; vec3 s=skin(a,v), t=skin(a+.012,v)-skin(a-.012,v), u=skin(a,min(v+.006,1.))-skin(a,max(v-.006,0.)); vec3 k=normalize(cross(t,u)); vF=fold(a);
    if(v<.02) k=vec3(0.,-1.,0.);
    if(m==0) p=s,n=k;
    else if(m==1){ vec3 d=vec3(sin(a),0.,cos(a)); n=d*cos(aUv.y)+vec3(0.,sin(aUv.y),0.); p=s+d*.018+n*aP.z; }
    else { n=normalize(k*cos(aUv.y)+normalize(t)*sin(aUv.y)); p=s+k*aP.z*.75+n*aP.z; } }
  vL=p; float cy=cos(uBag.w), sy=sin(uBag.w); mat3 Y=mat3(cy,0.,-sy,0.,1.,0.,sy,0.,cy); p=Y*p; n=Y*n; vW=mat3(uView)*p; vN=mat3(uView)*n; gl_Position=uVP*vec4(p,1.); }
)";

static const char BAG_FS[] = NOISE_FN FG_COMMON BUMP_FN TILE_FN R"(
in vec3 vN,vL,vMat; in float vF; uniform float uLin,uDim; uniform vec4 uBag;
float aa(float d){ float w=max(fwidth(d),1e-4)*.8; return smoothstep(w,-w,d); }
void main(){
  int m=int(vMat.x+.5); vec3 V=normalize(uEye-vW), N=normalize(vN); bool in1=dot(N,V)<0.; if(in1) N=-N; vec3 L=uKey-vW; L=normalize(L); vec3 c;
  vec3 GF=vec3(1.,.68,.31);
  if(m==0){
    float v=vUv.y, a=(vUv.x>.5?vUv.x-1.:vUv.x)*6.2831853, k=smoothstep(.12,.62,v), n=F(vec2(a*1.1,v*2.3)+.3), n2=F(vec2(a*6.,v*11.)); float ao=mix(1.,mix(.26,1.,smoothstep(-.95,.45,vF)),k);
    if(in1){ // 안감: 금빛 공단. 깊을수록 어둡고, 구슬을 뽑을 때 안에서 빛이 샌다
      float dp=smoothstep(.66,1.,v); N=normalize(N+(n2-.5)*.10); float st=.72+.28*sin(a*96.+v*34.+n*5.); c=(vec3(.34,.155,.040)*(.10+.85*max(dot(N,L),0.))*st+metal(N,V,vW,GF,.46)*.34)*(.06+.94*dp*dp)*ao; c+=vec3(1.5,.66,.20)*uBag.z*(1.-dp*.80)*mix(.45,1.,ao); if(v>.955) c=metal(N,V,vW,GF,.26)*.75; }
    else {
      ao*=mix(.42,1.,smoothstep(.015,.075,abs(v-.667)))*mix(.30,1.,smoothstep(.12,.30,v));
      float th=vnoise(vec2(a*70.,v*120.)); N=bump(N,vW,.0016*th+.004*n2,1.); float nv=clamp(dot(N,V),0.,1.), nl=dot(N,L);
      vec3 alb=mix(vec3(.034,.008,.098),vec3(.125,.032,.320),n*.75+.25*n2)*(.86+.28*th); // 우단: 비스듬히 볼수록 털끝이 빛난다
      c=alb*(vec3(.34,.27,.62)+vec3(1.,.90,.84)*(max(nl*.72+.28,0.))*1.9)*ao; float sh=pow(1.-nv,2.4); c+=mix(vec3(.20,.075,.60),vec3(.58,.36,1.15),max(nl,0.))*sh*(.30+.45*max(N.y,0.)+.35*max(nl,0.))*ao*(.7+.6*th);
      // 금실: 앞의 둥근 문장과 별, 밑단의 띠, 입구의 테
      vec2 w=vec2(a*.92,(v-.440)*2.15); float r=length(w), gd=0.;
      if(abs(a)<.75){ gd=max(aa(abs(r-.262)-.0125),aa(abs(r-.226)-.0045)); vec2 q=abs(w); gd=max(gd,aa((pow(pow(q.x/.120+1e-4,.60)+pow(q.y/.185+1e-4,.60),1./.60)-1.)*.05)); float an=atan(w.x,w.y)/6.2831853*12.; vec2 d=vec2((fract(an)-.5)*6.2831853/12.*.305,r-.305); gd=max(gd,aa(length(d)-.0115)); }
      gd=max(gd,aa(abs(v-.218)-.0060)); gd=max(gd,aa(abs(v-.168)-.0060)); { float x=fract(a*11.*.95493/2.)-.5; vec2 d=vec2(x*.19,(v-.193)*1.5); gd=max(gd,aa(abs(abs(d.x)*.6+abs(d.y)-.030)-.0055)); gd=max(gd,aa(abs(d.x)+abs(d.y)-.011)); }
      gd=max(gd,aa(.957-v)); gd=max(gd,aa(abs(v-.925)-.0045));
      float tw=.5+.5*sin((a*60.+v*190.)); vec3 g=metal(normalize(N+vec3(.10*(tw-.5),.12*(tw-.5),0.)),V,vW,GF,.30)*(.72+.40*tw)*mix(.55,1.,ao)*.88; c=mix(c*(1.-.35*smoothstep(.0,1.,gd)),g,gd);
      c+=vec3(1.2,.55,.20)*uBag.z*smoothstep(.72,1.,v)*.22; } }
  else if(m==1){ float k=fract(vUv.x*30.+vUv.y*.9549297), ao=.25+.75*sin(k*PI); N=bump(N,vW,.020*sin(k*PI),1.); c=metal(N,V,vW,GF,.24)*ao*.86; }
  else if(m==3){ // 늘어진 끈: 꼬임 -> 매듭 -> 술
    float t=vUv.x, s=step(.74,t), k=mix(fract(t*24.+vUv.y*.1591549*2.),fract(vUv.y*.1591549*13.),s), ao=mix(.30,1.,sin(k*PI))*mix(1.,mix(.35,1.,smoothstep(.0,.03,abs(t-.735))),1.); N=bump(N,vW,.010*sin(k*PI),1.); c=metal(N,V,vW,mix(GF,vec3(.86,.55,.22),s),mix(.26,.42,s))*ao*.86; }
  else if(m==2){ float n=F(vL.xy*9.); c=metal(N,V,vW,mix(vec3(.72,.40,.13),GF,clamp(n*1.7-.35,0.,1.)),.18)*.85; }
  else { float nv=clamp(dot(N,V),0.,1.); vec3 T=refract(-V,N,.66); float f=pow(1.-nv,3.); c=hall(reflect(-V,N),.05)*(.12+.9*f)+vec3(.62,.16,1.25)*(.22+.9*pow(max(T.y*.5+.5,0.),2.))*(.85+.15*sin(uTime*2.2)); }
  c*=uDim; o=vec4(uLin>.5?c:tone(c),1.); }
)";
