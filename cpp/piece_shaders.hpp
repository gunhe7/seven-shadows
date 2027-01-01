// 블렌더에서 깎은 말의 셰이더. 도형은 src/piece.bin, 돋을새김 그림은 src/piece-relief.webp (만드는 법: tools/piece/)
#pragma once
#include "shaders.hpp"

/** 네 칸에 나눠 담은 회색 그림(법선 x, y / 그늘, 금실)을 한 장의 RGBA 로 모은다 */
static const char RELIEF_FS[] = R"(
in vec2 vUv; out vec4 o; uniform sampler2D uT;
void main(){ ivec2 p=ivec2(gl_FragCoord.xy), s=textureSize(uT,0)/2; o=vec4(texelFetch(uT,p,0).r,texelFetch(uT,p+ivec2(s.x,0),0).r,texelFetch(uT,p+ivec2(0,s.y),0).r,texelFetch(uT,p+s,0).r); }
)";

// 정점: 자리, 법선(접은 팔면체), 그림 자리, 재질 / 움직임 / 겉면 그늘 / 안쪽 면 그늘, 결 방향(접은 팔면체)
// 움직임(aMat.y): 0 = 몸과 함께, .5 = 천처럼 나부낌, 1 = 받침처럼 멈춤. 리본은 뿌리에서 잰 길이, 눈은 눈꺼풀이 닫히는 높이
static const char SCULPT_VS[] = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec2 aNrm; layout(location=2) in vec2 aUv; layout(location=3) in vec4 aMat; layout(location=8) in vec2 aTan;
layout(location=4) in vec4 iPos; layout(location=5) in vec4 iA; layout(location=6) in vec4 iB; layout(location=7) in vec4 iC;
uniform mat4 uVP; uniform float uMirror,uTime; out vec3 vP,vN,vT,vL; out vec2 vUv,vAo; flat out float vM; flat out vec4 vA,vI;
vec3 rx(vec3 p,float a){ float c=cos(a),s=sin(a); return vec3(p.x,p.y*c-p.z*s,p.y*s+p.z*c); }
vec3 rz(vec3 p,float a){ float c=cos(a),s=sin(a); return vec3(p.x*c-p.y*s,p.x*s+p.y*c,p.z); }
vec3 ry(vec3 p,float a){ float c=cos(a),s=sin(a); return vec3(p.x*c+p.z*s,p.y,-p.x*s+p.z*c); }
vec3 octa(vec2 e){ vec3 v=vec3(e,1.-abs(e.x)-abs(e.y)); if(v.z<0.) v.xy=(1.-abs(v.yx))*vec2(v.x>=0.?1.:-1.,v.y>=0.?1.:-1.); return normalize(v); }
void main(){
  vec3 p=aPos*2.2-.6, n=octa(aNrm), g=octa(aTan); float m=floor(aMat.x*255.+.5), e=aMat.y, t=uTime+iA.w*17.;
  bool crown=m==8.||m==19., base=e>.99&&m!=6.&&m!=5.;
  if(crown){ // 왕관: 본체만
    if(iA.y<.01||iA.y>1.5){ p=vec3(0.); } else { float a=uTime*.8+iA.w*6.; p.y-=1.36; p=ry(p*iA.y,a); n=ry(n,a); g=ry(g,a); p.y+=1.36+.03*sin(t*1.7); }
  }
  else if(m==6.){ float w=e; p.y+=w*.035*sin(t*2.1-w*5.); p.z+=w*.05*sin(t*1.7-w*4.); p.x+=w*.02*cos(t*1.9-w*4.); }
  else if(m==5.){ float b=fract(t*.21); float k=1.-.92*(smoothstep(.0,.012,b)-smoothstep(.02,.034,b)); p.y=mix(e,p.y,k); }
  else if(e>.4&&!base){ float w=clamp((.66-p.y)*1.7,0.,1.); w*=w; p.x+=w*.014*sin(t*1.5+p.y*7.+p.z*3.); p.z+=w*.012*cos(t*1.25+p.x*6.); }
  if(!base){ // 몸통만 숨 쉬고 기운다 (받침은 그대로)
    float br=1.+.010*sin(t*1.6); p.y=(p.y-.1)*br*iC.y+.1; p.xz*=2.-iC.y-(br-1.);
    p.y-=.1; p=rz(rx(p,iC.z-.13),iC.w); p.y+=.1; n=rz(rx(n,iC.z-.13),iC.w); g=rz(rx(g,iC.z-.13),iC.w);
  }
  vL=p; p=ry(p*iPos.w,iC.x)+iPos.xyz; vP=p; vN=ry(n,iC.x); vT=ry(g,iC.x); vUv=aUv*8.-1.; vAo=aMat.zw; vM=m; vA=iA; vI=iB;
  if(uMirror>.5) p.y=-p.y;
  gl_Position=uVP*vec4(p,1.);
}
)";
static const char SCULPT_DEPTH_FS[] = NOISE_FN R"(
in vec3 vL; flat in vec4 vA;
void main(){ float dz=vA.z; if(dz>0.&&noise3(vL*vec3(9.,7.,9.)+vA.w*31.)*.75+vL.y*.22<dz*1.1) discard; }
)";
static const char SCULPT_FS[] = NOISE_FN LIGHT_FN SCAN_FN R"(
in vec3 vP,vN,vT,vL; in vec2 vUv,vAo; flat in float vM; flat in vec4 vA,vI; out vec4 o; uniform float uMirror; uniform sampler2D uRelief;
void main(){
  if(uMirror>.5&&vP.y<.0) discard;
  float m=vM, red=vA.x, real=vA.y>1.5?vA.y-2.:vA.y; vec3 V=normalize((uMirror>.5?vec3(uEye.x,-uEye.y,uEye.z):uEye)-vP), N=normalize(vN);
  bool front=gl_FrontFacing!=(uMirror>.5);
  float dz=vA.z, dn=noise3(vL*vec3(9.,7.,9.)+vA.w*31.)*.75+vL.y*.22; if(dz>0.&&dn<dz*1.1) discard;
  vec3 team=mix(vec3(.10,.24,1.),vec3(1.,.055,.045),red), teamHi=mix(vec3(.36,.62,1.),vec3(1.,.34,.22),red);
  vec3 cloth=mix(vec3(.040,.042,.150),vec3(.165,.017,.030),red);
  const vec3 GOLD=vec3(1.,.70,.33); float thread=0., silk=1.; Surf s; s.emis=vec3(0.); s.wrap=0.; s.metal=0.; s.alb=cloth; s.rough=.7; s.spec=1.; vec3 extra=vec3(0.);
  // 돋을새김: 법선을 기울이고, 파인 곳은 어둡게, 금실 자리는 금으로
  vec4 R=texture(uRelief,vUv); vec2 b=R.xy*2.-1.; b*=abs(b);
  vec3 T=normalize(vT-N*dot(vT,N)), B=cross(N,T); N=normalize(T*b.x+B*b.y+N*sqrt(max(1.-dot(b,b),.04)));
  bool fabric=m==0.||m==1.||m==6.||m==12.; if(fabric&&!front) N=-N;
  float ao=front?vAo.x:vAo.y, nv=max(dot(N,V),0.); s.ao=ao*R.z;
  if(m==0.||m==1.||m==12.){
    if(front){
      float g=smoothstep(.28,.72,R.a), pat=clamp(R.a*5.,0.,1.)*(1.-g); // 금실 자수, 같은 색 실로 짠 바탕 무늬
      vec2 th=vUv*vec2(700.,700.); float tf=1.-smoothstep(.25,.8,max(fwidth(th.x),fwidth(th.y))), weave=sin(th.x*6.2831)*sin(th.y*6.2831)*tf; // 가까이서만 보이는 실 결
      if(m==12.){ s.alb=team*.34; s.rough=.50; extra=team*.07; }
      else if(m==1.){ s.alb=mix(cloth,team*.5,.35)*.8; s.rough=.72; s.spec=.35; extra=team*.03; }
      else { silk=.70+.95*pat; s.alb=cloth*(1.+.9*pat)+team*.055*pat; s.rough=.62-.22*pat; s.spec=.40+.55*pat; s.wrap=.25; extra=team*pow(1.-nv,2.5)*.40*silk+team*.012; }
      thread=g;
      s.alb*=R.z*R.z*(1.+.25*weave); s.alb=mix(s.alb,GOLD*(.72+.30*R.z)*(1.+.12*weave),g); s.metal=g; s.rough=mix(s.rough,.30,g); s.spec=mix(s.spec,1.,g); extra=extra*(1.-g)+GOLD*.03*g;
    } else { s.alb=team*.40*ao; s.rough=.40; s.spec=.35; extra=team*.09*ao*ao; } // 안감: 팀 색 비단, 깊을수록 어둡다
  }
  else if(m==2.||m==8.){ float n=vnoise(vL.xy*31.+vL.z*23.), cav=smoothstep(.55,.98,R.z); s.alb=GOLD*mix(vec3(.50,.34,.22),vec3(.95+.16*n),cav); s.metal=1.; s.rough=.17+.11*n+.20*(1.-cav); s.ao=mix(.60,1.,ao)*mix(.75,1.,cav); extra=GOLD*(m==8.?.14:.07); }
  else if(m==3.||m==19.){ // 보석: 면마다 속에서 다르게 되비친다
    vec3 g=m==19.?team:mix(team,vec3(1.,.62,.12),real), r=refract(-V,N,.62); float f=pow(1.-nv,2.), k=pow(.5+.5*sin(dot(r,vec3(21.,31.,17.))+vA.w*6.),3.), d=max(dot(r,normalize(vec3(.3,-.8,-.5))),0.);
    s.alb=g*.14; s.rough=.05; s.ao=1.; extra=g*(.24+1.05*k+.9*f+.4*d)+mix(g,vec3(1.),.35)*k*k*.16+g*2.0*pow(.5+.5*sin(uTime*1.6+vA.w*20.),12.); }
  else if(m==4.){ s.alb=vec3(.002); s.rough=.9; s.ao=.1; extra=mix(team,vec3(1.,.6,.15),real)*pow(1.-nv,2.5)*.012; }
  else if(m==5.){ vec3 g=mix(teamHi,vec3(1.,.74,.26),real); o=vec4(g*(1.7+2.4*nv*nv)+vec3(.55)*pow(nv,8.),1.); if(dz<=0.) return; s.alb=vec3(0.); s.ao=0.; }
  else if(m==6.){ s.alb=team*.5*R.z; s.rough=.3; s.wrap=.5; s.spec=.35; s.ao=R.z; extra=team*.13*R.z+teamHi*.28*pow(1.-nv,2.); }
  else if(m==7.){ s.alb=vec3(.02); s.rough=.2; extra=mix(team,vec3(1.,.62,.14),real)*(1.8+1.6*(.65+.35*sin(uTime*1.8+vA.w*30.)))*(1.+2.*vI.x); }
  else if(m==13.){ // 흑요석 받침. 룬은 팀 색으로 달아오른다
    float n=fbm(vL.xz*16.+vL.y*31.), g=smoothstep(.25,.7,R.a); s.alb=mix(vec3(.022,.018,.034),vec3(.060,.050,.085),n)*(1.-.8*g); s.rough=.16+.3*n; s.metal=.35;
    extra=mix(team,vec3(1.,.62,.14),real)*g*(1.1+.7*sin(uTime*1.8+vA.w*30.+atan(vL.x,vL.z)*3.))*(1.+2.*vI.x); }
  s.alb*=mix(.50,1.,ao);
  { vec3 dx=dFdx(N), dy=dFdy(N); s.rough=sqrt(sqrt(min(s.rough*s.rough*s.rough*s.rough+min(.5*(dot(dx,dx)+dot(dy,dy)),.10),1.))); } // 먼 곳의 잔무늬가 자글거리지 않게
  float sh=uMirror>.5?.8:shadowAt(vP,N); if(fabric) sh=mix(sh,1.,.12);
  s.emis=extra; vec3 c=shade(s,vP,N,V,sh,vec3(0.),0.);
  // 뒤에서 넘어오는 테두리 빛: 검은 배경에서 윤곽이 살아난다
  if(fabric||m==13.){ float rim=pow(1.-nv,2.6)*smoothstep(-.1,.9,dot(N,normalize(vec3(-.35,.75,-.6)))); c+=mix(vec3(.62,.56,1.25),teamHi*1.3,.6)*rim*.40*silk*(front?1.-.6*thread:0.); }
  c*=mix(.62,1.,smoothstep(.0,.35,vL.y));
  { // 상태 표시
    float fr=pow(1.-nv,1.8); if(m==4.||(fabric&&!front)) fr=0.;
    if(m<1.5) c=mix(c,vec3(1.,.57,.14)*(dot(c,vec3(.35,.45,.20))*2.0+.065),real*(1.-red)*(.66+.30*fr)*(1.-.75*thread))+GOLD*.10*thread*real*(1.-red); // 등만 보이는 내 본체는 옷까지 금빛으로 물든다
    c+=vec3(1.,.74,.32)*fr*real*(fabric?.30:.50); c+=mix(teamHi,vec3(1.),.5)*fr*(vI.x*.34+vI.y*.12*(.6+.4*sin(uTime*3.)));
    c+=vec3(1.,.10,.06)*(fr*1.6+.10)*vI.z*(.6+.4*sin(uTime*6.));
    if(vI.w>0.){ float g=dot(c,vec3(.3,.5,.2)); c=mix(c,vec3(g)*vec3(.72,.70,.95)+vec3(.03,.025,.06),vI.w*.62); }
  }
  c+=scanLight(vP,normalize(vN));
  if(dz>0.){ float ed=1.-smoothstep(.0,.085,dn-dz*1.1); c+=mix(vec3(1.6,.35,.06),teamHi*2.,.35)*ed*2.4; }
  o=vec4(c,1.);
}
)";
