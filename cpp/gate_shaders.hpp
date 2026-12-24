// 차원문 회랑(gate.hpp)의 셰이더
#pragma once
#include "hall_shaders.hpp"

static const char GATE_VS[] = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec2 aUv; layout(location=3) in vec3 aMat;
layout(location=4) in vec4 iPos; layout(location=5) in vec4 iA; layout(location=6) in vec4 iB; // iA = 도는 각, 난수, 좌우 기울기 / iB = 색, 세기
uniform mat4 uVP; uniform float uMirror,uTime; out vec3 vP,vN,vMat,vL; out vec2 vUv; flat out vec4 vT; flat out float vS;
void main(){ float c=cos(iA.x),s=sin(iA.x); vec3 p=aPos,n=aNrm; vL=p;
  if(aMat.x==6.){ float k=-p.y*.11, a=uTime*.7+iA.y*9.; p.z+=k*k*.34*sin(a+p.y*.55)+k*.05*sin(a*1.9+p.x*3.+p.y*1.3); p.x+=k*k*.10*sin(a*.8+1.); n=normalize(n+vec3(.10*k*cos(a*1.9+p.x*3.+p.y*1.3),k*k*.18*cos(a+p.y*.55),0.)); }
  p*=iPos.w; p=vec3(p.x*c+p.z*s,p.y,-p.x*s+p.z*c)+iPos.xyz; vN=vec3(n.x*c+n.z*s,n.y,-n.x*s+n.z*c); vP=p; vUv=aUv; vMat=aMat; vT=iB; vS=iA.y;
  if(uMirror>.5) p.y=-p.y; gl_Position=uVP*vec4(p,1.); }
)";

#define GATE_COMMON R"(
const int NL=15; uniform vec4 uLp[NL]; uniform vec3 uLc[NL]; // 자리와 번짐 반지름, 빛
const float PI=3.14159265; const vec3 GOLD=vec3(1.,.64,.27); const vec3 GC=vec3(0.,10.6,-55.); const float GR=11.4;
float ggx(float nh,float a){ float a2=a*a,d=nh*nh*(a2-1.)+1.; return a2/(PI*d*d); }
float aa(float d){ float w=max(fwidth(d),1e-4)*.75; return smoothstep(w,-w,d); }
float star4(vec2 p,vec2 r){ p=abs(p)/r+1e-4; float k=pow(pow(p.x,.50)+pow(p.y,.50),2.); return (k-1.)*min(r.x,r.y); }
/** 각진 나침반 별: 거리와, 능선에서 갈린 밝은 면 / 어두운 면 */
vec2 cstar(vec2 p,vec2 r,float w){ vec2 q=abs(p)/r; float a=q.x+q.y*(1./w), b=q.y+q.x*(1./w); float d=min(a,b)-1.; float f=(a<b?p.y*sign(p.x):-p.x*sign(p.y)); return vec2(d*min(r.x,r.y)*w,f>0.?1.:0.); }
)"

static const char GATE_FS[] = NOISE_FN BUMP_FN TILE_FN GATE_COMMON R"(
in vec3 vP,vN,vMat,vL; in vec2 vUv; flat in vec4 vT; flat in float vS; out vec4 o; uniform vec3 uEye; uniform float uMirror,uReflOn,uTime,uGo; uniform sampler2D uRefl; uniform vec2 uRes;
/** 금속과 광낸 돌에 비치는 회랑: 앞쪽의 차원문, 천장의 유리, 어둠 */
vec3 room(vec3 R,float ro,float me){ vec3 D=normalize(GC+vec3(0.,-1.,0.)-vP); float g=max(dot(R,D),0.), s=.05+ro*.55;
  vec3 c=mix(vec3(.008,.005,.020),vec3(.060,.036,.170),smoothstep(-.7,.9,R.y));
  c+=mix(vec3(.62,.28,1.45),vec3(.80,.50,.52),me*.8)*(mix(.62,.40,me)*pow(g,mix(90.,7.,sqrt(ro)))+mix(.05,.10,me)*pow(g,3.));
  c+=mix(vec3(.48,.22,1.30),vec3(.80,.52,.62),me*.7)*exp(-pow(R.x/(s+.16),2.))*smoothstep(.35,.95,R.y)*.34;
  c+=mix(vec3(.30,.13,.62),vec3(1.,.62,.32)*.95,me)*exp(-pow((R.y-.16)/(s+.06),2.))*(.10+.42*smoothstep(-.2,.9,R.z)+.22*pow(abs(R.x),3.));
  return c; }
/** 차원문 너머: 보랏빛 하늘과 탑들. 문까지의 거리에 따라 정말로 멀리 있는 것처럼 밀린다 */
vec3 beyond(vec3 e,vec3 rd,vec2 p){ float r=length(p), an=atan(p.x,-p.y), go=uGo;
  { float k=go*go*2.2*smoothstep(GR,1.,r); p=mat2(cos(k),sin(k),-sin(k),cos(k))*p; }
  vec2 s=rd.xy/max(-rd.z,.05), q=vP.xy+s*62.; // 62 칸 너머의 층
  float n=F(vec2(q.x*.030-uTime*.006,q.y*.050)+.55*F(q*.05+uTime*.004)), n2=F(vec2(q.x*.085+uTime*.011,q.y*.16)+n*1.3);
  float mid=exp(-pow((q.y-9.)/17.,2.)); vec3 c=mix(vec3(.046,.013,.170),vec3(.300,.088,.860),smoothstep(.28,.74,n*.72+n2*.36))*(.42+1.05*mid); c+=vec3(.55,.24,1.25)*pow(n2,3.)*mid*.8; c+=vec3(.50,.20,1.2)*exp(-dot(q-vec2(0.,14.),q-vec2(0.,14.))*.0026)*.55;
  // 탑: 가운데를 비우고 좌우로 두 쌍씩, 그 아래 낮은 도시
  float tw=0.,w=fwidth(q.y)+.02; vec2 a=vec2(abs(q.x),q.y);
  for(int i=0;i<4;i++){ vec3 T=i==0?vec3(19.6,1.95,25.):i==1?vec3(13.6,1.55,22.2):i==2?vec3(24.2,1.2,17.5):vec3(9.6,.8,15.5); float x=abs(a.x-T.x), top=T.z+(i<2?.9*step(.55,abs(fract(x/.62+.25)-.5)*2.)*step(x,T.y+.35):0.); float bw=T.y+(i<2?.35*smoothstep(-2.2,-1.6,q.y-T.z):0.); float sp=T.z+(T.y*.62-x)*(i<2?5.2:4.2); float d=min(max(x-bw,q.y-top),max(x-T.y*.62,q.y-sp)); tw=max(tw,smoothstep(w,-w,d)*(i<2?1.:.72)); }
  { float h=6.5+3.2*F1(vec2(floor(q.x*.9)*.9,3.)*1.9)+1.6*F1(vec2(floor(q.x*2.3)*.5,9.)); tw=max(tw,smoothstep(w,-w,q.y-h)*.8); }
  float mist=smoothstep(20.,1.,q.y+5.*(n2-.5)); vec3 dark=mix(vec3(.026,.009,.090),vec3(.260,.090,.72),mist*.86); c=mix(c,dark,tw*.95); c+=vec3(.34,.15,1.02)*mist*mist*(.10+.60*n2);
  { vec2 g=vec2(fract(a.x*1.35)-.5,fract(q.y*.62)-.5); float k=hash12(floor(vec2(q.x*1.35,q.y*.62))); c+=vec3(1.1,.80,1.6)*tw*step(.86,k)*smoothstep(.16,.05,max(abs(g.x),abs(g.y)*.8))*(.5+.5*sin(uTime*.6+k*40.))*.5; }
  // 문 가장자리를 도는 기운
  float ed=smoothstep(GR-6.5,GR-.6,r), st=F(vec2(an*1.15+r*.20-uTime*.045,r*.30+uTime*.02)), st2=F(vec2(an*2.6+r*.33+uTime*.07,r*.9)); float low=smoothstep(2.4,.0,abs(an)); // 아래쪽이 가장 세다
  float k=pow(smoothstep(.42,.86,st*.7+st2*.42),1.6); c+=vec3(.80,.52,1.65)*k*ed*(.30+2.0*low*low+1.6*go); c+=vec3(.60,.27,1.50)*exp(-(GR-.7-r)*1.15)*(.40+.6*low);
  c+=vec3(1.05,.74,1.75)*exp(-pow(length((p-vec2(0.,-10.2))*vec2(.21,.62)),2.)*1.0)*2.6; // 문턱의 밝은 빛
  c+=vec3(.70,.45,1.6)*exp(-abs(p.x)*1.7)*.42;
  // 빨려 들어갈 때: 하늘이 소용돌이치는 굴로 바뀌고, 그 끝에서 빛이 커진다
  if(go>.001){ float l=log(r+.35), w=an*1.27324; float t1=F(vec2(w+l*2.6-uTime*.35,l*1.7+uTime*1.5)), t2=F(vec2(w*2.+l*4.2+uTime*.5,l*3.4+uTime*2.6)), arm=.5+.5*sin(an*3.+l*7.5+uTime*5.);
    vec3 v=mix(vec3(.040,.014,.190),vec3(.42,.19,1.45),smoothstep(.28,.80,t1*.75+arm*.30)); v+=vec3(1.05,.74,1.9)*pow(smoothstep(.40,.90,t2*.7+arm*.34),2.)*1.5; v*=.55+.75*smoothstep(0.,GR,r); v+=vec3(1.5,1.2,2.1)*(exp(-r*mix(1.9,.10,go*go))*(1.6+3.2*go)+.8*exp(-(GR-r)*1.3)); c=mix(c,v*1.5,smoothstep(.04,.42,go)); }
  return c*.40; }
void main(){
  if(uMirror>.5&&vP.y<.01) discard;
  vec3 e=uEye; if(uMirror>.5) e.y=-e.y;
  vec3 D=vP-e; float t=length(D); vec3 V=-D/t, N=normalize(vN); if(dot(N,V)<0.) N=-N; vec3 G=N;
  int m=int(vMat.x+.5); vec3 alb=vec3(.05), em=vec3(0.); float ro=.6, me=0., ao=clamp(vMat.z,0.,1.3), ra=0., wrap=.15, sheen=0., fogk=1.;
  if(m==11){ float r=length(vP.xy-GC.xy); if(r>GR+.6) discard; o=vec4(beyond(e,-V,vP.xy-GC.xy),1.); return; }
  if(m==12){ float f=.5+.5*N.x*.9+.35*N.y; vec3 c=mix(vec3(.30,.13,.72),vec3(1.35,1.10,1.65),smoothstep(.10,1.,f))*.62; c+=vec3(1.,.72,1.5)*exp(-dot(vL.xy,vL.xy)*3.2)*.45; o=vec4(c*vT.a,1.); return; }
  if(m==18){ o=vec4(vec3(.95,.66,1.70)*vT.a*(1.05+.25*sin(atan(vL.x,vL.y-10.6)*3.-uTime*.8)),1.); return; }
  if(m==9){ float f=max(dot(N,V),0.), k=max(dot(N,normalize(vec3(-.4,.7,.6))),0.); vec3 c=vT.rgb; float fc=hash12(floor(N.xy*7.+20.)); o=vec4((c*(.30+1.0*k+.55*fc)+mix(c,vec3(1.),.7)*pow(f,5.)*.75+vec3(1.)*pow(k,9.)*.6)*vT.a,1.); return; }
  if(m==10){ float x=vUv.x, y=vUv.y; vec3 c=vT.rgb; float core=exp(-x*x*22.), k=.55+.45*smoothstep(3.7,2.2,y); em=(c*(.42+.85*exp(-x*x*4.))+mix(c,vec3(1.),.75)*core*1.7)*k*vT.a*.62*(.9+.12*sin(uTime*2.1+y*2.)); o=vec4(em+c*.4*exp(-pow((x-.92)/.10,2.)),1.); return; }
  if(m==0||m==13||m==16||m==17||m==1){ // 돌
    vec2 q=m==0||m==16?(abs(G.y)>.6?vP.xz:abs(G.x)>.6?vP.zy:vP.xy):vUv; if(m==1) q=vec2(atan(vL.x,vL.z)*1.3,vP.y); if(m==1&&abs(vL.x)>5.) q=vec2(vUv.x,vUv.y);
    float n=F(q*vec2(.55,.40)+vS*7.), n2=F(q*2.6+vS*3.); float h=n2*.03;
    if(m==1){ float ve=1.-smoothstep(0.,.028,abs(F(q*vec2(.9,.55)+n*1.4+vS)-.5)); alb=mix(vec3(.095,.060,.125),vec3(.290,.205,.350),n)*(.72+.5*n2); alb+=vec3(.22,.15,.30)*ve*.5; ro=.17+.12*n2; h*=.12; ao*=mix(.55,1.,smoothstep(0.,2.2,vP.y)); }
    else if(m==16){ alb=mix(vec3(.048,.030,.066),vec3(.145,.100,.170),n)*(.7+.6*n2); ro=.26+.18*n2; h*=.3; vec2 b=vec2(abs(G.y)>.6?q.x*.32:q.x*.36+.5,abs(G.y)>.6?q.y*.32:.5); vec2 f=abs(fract(b)-.5); float jo=smoothstep(.492,.4985,max(f.x,abs(G.y)>.6?f.y:0.)); alb*=1.-.6*jo; }
    else if(m==17){ // 벽: 길쭉한 돌. 끝 벽에는 문을 둘러싼 금줄
      bool end=vMat.y<5.; vec2 b=q/vec2(2.7,1.35); float row=floor(b.y); b.x+=.5*mod(row,2.); vec2 f=abs(fract(b)-.5)*vec2(2.7,1.35), id=floor(b); float e1=min(1.35-f.x,.675-f.y), k=hash12(id+3.);
      alb=mix(vec3(.034,.021,.046),vec3(.098,.068,.118),n)*(.65+.55*k)*(.7+.6*n2); float gr=smoothstep(.06,.015,e1); alb*=1.-.6*gr; h+=smoothstep(0.,.10,e1)*.06; ro=.42+.2*n2;
      if(end){ float r=length(q); if(r<GR+.1) discard; float a=atan(q.x,q.y); float gd=max(aa(abs(r-13.05)-.09),aa(abs(r-13.45)-.03)); alb=mix(vec3(.050,.031,.068),vec3(.140,.095,.172),n)*(.7+.6*n2); h=n2*.02; float sp=abs(fract(a/(2.*PI)*24.)-.5)/24.*2.*PI*r; alb*=1.-.55*aa(sp-.05)*step(13.5,r); alb=mix(alb,GOLD,gd); me=gd; ro=mix(.34,.30,gd); }
      else { float x=abs(fract(vUv.x/8.4+.5)-.5)*8.4; float d=max(x-2.3,vUv.y-10.+x*x*.35); float in1=aa(d); alb*=mix(1.,.45,in1); em+=vec3(.22,.11,.66)*aa(abs(d+.35)-.05)*.10; ao*=mix(.45,1.,smoothstep(0.,5.,vP.y)); } }
    else if(m==13){ vec2 c=vec2(vUv.x*9.,vUv.y)/vec2(3.,2.8); vec2 f=abs(fract(c)-.5); float d=max(f.x,f.y); h=0.; alb=mix(vec3(.030,.017,.036),vec3(.088,.055,.098),n)*(.7+.6*n2)*(1.-.5*smoothstep(.40,.46,d)); ro=.46+.2*n2; ao*=.62; }
    else { alb=mix(vec3(.044,.027,.054),vec3(.130,.086,.146),n)*(.7+.6*n2); ro=.34+.2*n2; }
    N=bump(N,vP,h,.8*smoothstep(48.,14.,t)); if(m==1) ro*=.8; }
  else if(m==2||m==19){ vec2 q=abs(G.y)>.6?vP.xz:abs(G.x)>.6?vP.zy:vP.xy; float n=F(q*.62+vS), n2=F(q*2.9+vS*3.); alb=mix(vec3(.44,.255,.105),vec3(.92,.60,.27),n)*(.66+.40*n2); me=1.; ro=(m==19?.17:.20)+.16*n2; if(m==19){ alb*=.70; float w=smoothstep(.50,.24,n2)*.45; alb=mix(alb,vec3(.26,.15,.11),w); ro+=.2*w; } if(m==2) N=bump(N,vP,n2*.010,.6*smoothstep(26.,6.,t)); }
  else if(m==3){ // 바닥: 광낸 보랏빛 돌판에 박아 넣은 금 나침반
    vec2 p=vP.xz; vec2 g=p/vec2(3.4,3.4)+vec2(.5,0.); vec2 id=floor(g), f=(abs(fract(g)-.5))*3.4; float e1=1.7-max(f.x,f.y), k=hash12(id), n=F(p*.42+k*17.), n2=F(p*2.3+k*31.), pw=fwidth(p.x)+fwidth(p.y);
    alb=mix(vec3(.022,.013,.032),vec3(.090,.055,.125),n)*(.72+.5*k); float ve=1.-smoothstep(0.,.02+pw*.05,abs(F(p*.36+k*9.)-.5)); alb+=vec3(.060,.038,.130)*ve*.5; ro=.055+.12*n2+.04*k; float gr=smoothstep(.040+pw,.012,e1)*min(1.,.05/pw); alb*=1.-.8*gr; ro+=.35*gr;
    float gd=0., fac=1.; vec2 c=p-vec2(0.,-9.9); float r=length(c);
    { gd=max(aa(abs(r-4.20)-.235),aa(abs(r-3.86)-.030)); gd=max(gd,aa(abs(r-1.62)-.035)); gd=max(gd,aa(abs(r-1.25)-.075)*step(.0,r)); float an=atan(c.x,c.y); vec2 dg=vec2(c.x+c.y,c.x-c.y)*.70711; gd=max(gd,aa(min(abs(dg.x),abs(dg.y))-.030)*step(1.25,r)*step(r,4.)); gd=max(gd,aa(abs(c.y)-.022)*step(4.4,abs(c.x))*step(abs(c.x),8.6)); gd=max(gd,aa(abs(c.x)-.022)*step(3.9,c.y)*0.);
      vec2 s=cstar(c,vec2(3.75,3.45),.135); float in1=aa(s.x); fac=mix(1.,mix(.42,1.15,s.y),in1); float ink=aa(abs(s.x)-.035); gd=max(gd,in1); alb=mix(alb,vec3(.01),ink*.7); }
    { vec2 c2=p-vec2(0.,-31.); float r2=length(c2); gd=max(gd,max(aa(abs(r2-5.0)-.16),aa(abs(r2-3.2)-.05))); vec2 s=cstar(c2,vec2(3.,3.),.16); gd=max(gd,aa(s.x)*.9); }
    { vec2 c3=p-vec2(0.,-50.); float r3=length(c3*vec2(1.,1.6)); gd=max(gd,max(aa(abs(r3-8.4)-.20),aa(abs(r3-6.9)-.06))); }
    float wear=smoothstep(.22,.55,n2+.2*n); alb=mix(alb,vec3(.98,.60,.25)*(.46+.50*n2)*fac,gd*(.5+.5*wear)); me=gd*.95; ro=mix(ro,.17+.16*n2,gd);
    N=normalize(vec3((n-.5)*.030+(k-.5)*.010,1.,(n2-.5)*.030+(hash12(id+3.)-.5)*.010)); if(gd>0.) N=normalize(N+vec3(fac-1.,0.,0.)*.08*gd);
    for(int i=0;i<3;i++){ vec3 b=i==2?vec3(10.3,-52.6,.56):vec3(13.1,-23.6-16.4*float(i),1.); vec2 d=max(abs(vec2(abs(p.x)-b.x,p.y-b.y))-1.6*b.z,0.); ao*=1.-.75*exp(-length(d)*2.2); }
    { float d=p.y>-18.3?9.6-abs(p.x):15.5-abs(p.x); ao*=1.-.75*exp(-max(d,0.)*1.4); }
    if(uReflOn>.5&&uMirror<.5){ vec2 sc=gl_FragCoord.xy/uRes+N.xz*vec2(.30,.85)*(4./max(t,4.)); float l=ro*15.; vec3 a=textureLod(uRefl,sc,l).rgb, b=textureLod(uRefl,sc+vec2(0.,.014),l+1.).rgb, d=textureLod(uRefl,sc-vec2(0.,.020),l+1.3).rgb; em=(a*2.+b+d)*.25; ra=1.; } }
  else if(m==4){ // 유리 지붕: 납선이 별을 그리는 보랏빛 유리
    vec2 p=vec2(vUv.x,fract((-vUv.y-3.)/8.4)*8.4-4.2); float w=4.8, bar=min(w-abs(p.x)-.10,1.); bar=min(bar,abs(length(p)-2.3)-.07); bar=min(bar,abs(length(p)-3.6)-.05); vec2 s=cstar(p,vec2(2.2,3.4),.2); bar=min(bar,abs(s.x)-.05); vec2 dg=abs(vec2(p.x+p.y,p.x-p.y))*.7071; bar=min(bar,mix(9.,min(dg.x,dg.y)-.05,step(2.3,length(p)))); bar=min(bar,abs(abs(p.x)-3.6)-.045);
    float n=F(vP.xz*.11+uTime*.012), k=hash12(floor(vec2(atan(p.x,p.y)*2.5+.5,length(p)*.8))); vec3 c=mix(vec3(.20,.08,.80),vec3(.66,.42,1.60),n*.8+k*.35); c=mix(c,vec3(1.5,1.2,2.),aa(s.x)*.55); em=c*vec3(1.,.78,1.)*(.05+1.5*n*n*n)*aa(-bar)*.36; alb=vec3(.05,.03,.09); ro=.3; }
  else if(m==5||m==7){ // 망토: 두꺼운 천. 가장자리에 가는 금실
    vec2 q=vec2(vUv.x*1.6,vL.y*.8+vL.z*.5); float n=F(q*vec2(1.5,.45)+vS*5.), n2=F(q*vec2(4.6,2.2)+vS), wv=vnoise(vL.xy*46.); alb=(m==5?mix(vec3(.070,.050,.076),vec3(.180,.135,.185),n):mix(vec3(.022,.015,.026),vec3(.060,.043,.068),n))*(.74+.4*n2)*(.88+.24*wv); ro=.62+.15*n2; wrap=.22; sheen=m==5?1.1:.5; ao=pow(clamp(ao,.02,1.),1.7)*1.35; N=bump(N,vP,n*.10+n2*.018,.9*smoothstep(34.,9.,t));
    if(m==5){ float e1=vMat.y, gd=aa(e1-.055)+aa(abs(e1-.125)-.014); gd=min(gd,1.); alb=mix(alb,GOLD*.62*(.6+.6*n2),gd*.80); me=gd*.75; ro=mix(ro,.36,gd); } }
  else if(m==8){ alb=vec3(.0025,.0018,.005); ro=.95; ao*=.25; }
  else if(m==14){ float n=F(vL.xy*5.); alb=mix(vec3(.10,.080,.145),vec3(.23,.185,.31),n); ro=.36; wrap=.3; sheen=.5; }
  else if(m==6){ // 깃발: 우단 바탕, 금실 테, 나침반 별
    vec2 p=vec2(vUv.x,vUv.y); float e1=vMat.y, n=F(p*vec2(1.8,.9)+vS*3.), th=sin(p.x*110.)*sin(p.y*110.)*.5+.5, da=F(p*vec2(5.,3.)+3.); alb=vT.rgb*(.42+.95*n)*(.82+.26*th)*(.8+.4*da); ro=.72; wrap=.4; sheen=.8;
    float gd=max(aa(e1-.085),aa(abs(e1-.165)-.016)); vec2 s=cstar(p-vec2(0.,4.8),vec2(.60,1.06),.22); float rg=length((p-vec2(0.,4.8)))-.47; gd=max(gd,aa(abs(rg)-.020)*step(0.,s.x)); gd=max(gd,aa(s.x)); float fac=mix(1.,mix(.55,1.2,s.y),aa(s.x)); alb=mix(alb,GOLD*(.62+.45*n)*fac,gd); me=gd*.9; ro=mix(ro,.32,gd); em=GOLD*gd*.02+vT.rgb*.05; }
  else if(m==15){ float n=F(vP.xz*2.2+vec2(0.,uTime*.2)), n2=F(vP.xz*5.-uTime*.3); em=mix(vec3(.55,.24,1.4),vec3(1.8,1.3,2.3),smoothstep(.35,.75,n*.6+n2*.5))*1.6; alb=vec3(.02); }
  // 빛
  vec3 F0=mix(vec3(.045),alb,me), c=vec3(0.), hz=vec3(0.); float nv=max(dot(N,V),.03), a=max(ro*ro,.004), k=(ro+1.)*(ro+1.)*.125; vec3 dif=alb*(1.-me)/PI; float side=smoothstep(12.8,17.,abs(vP.x));
  for(int i=0;i<NL;i++){ vec3 L=uLp[i].xyz-vP; float d2=dot(L,L), rr=uLp[i].w; float d=sqrt(d2); L/=d; vec3 I=uLc[i]/(d2+rr*rr); I=mix(I,vec3(1.05,.78,.50)*dot(I,vec3(.45)),me*.62); if(i<2) I*=1.-.88*side; float nl0=dot(N,L), w=max((nl0+wrap)/(1.+wrap),0.), nl=max(nl0,0.), far=smoothstep(.002,.007,I.r+I.g+I.b); I*=far; if(w*far>0.){ float a1=clamp(a+rr/(d*3.+.1)*.35,.006,1.); vec3 H=normalize(L+V); float vh=max(dot(V,H),0.); vec3 Fr=F0+(1.-F0)*pow(1.-vh,5.); c+=I*(dif*w+Fr*min(ggx(max(dot(N,H),0.),a1)/((nl*(1.-k)+k)*(nv*(1.-k)+k))*.25,4.)*nl); c+=I*alb*sheen*pow(1.-nv,3.)*w*1.6*(1.-me); }
    if(i<6||(i>9&&i<13)){ vec3 q=uLp[i].xyz-e; float b=dot(q,-V), h=sqrt(max(dot(q,q)-b*b,0.)+rr*rr*.5+.12); hz+=uLc[i]*(atan((t-b)/h)+atan(b/h))/h; } }
  vec3 Fe=F0+(max(vec3(1.-ro),F0)-F0)*pow(1.-nv,5.); vec3 R=reflect(-V,N), ev=room(R,ro,me);
  if(m==3){ vec3 rf=em; em=vec3(0.); if(ra>0.) ev=mix(ev*mix(.35,.62,me),rf,mix(.92,.16,me)); ev*=mix(1.35,1.,me); em=alb*me*vec3(.17,.125,.075); }
  c+=ev*Fe*mix(1.,.55,side*.8)*mix(.6,1.,ao)*(m==1?2.2:1.);
  c+=alb*(1.-me)*mix(vec3(.018,.010,.040),vec3(.060,.034,.130),N.y*.5+.5)*(m==5||m==14?1.5:1.); c=c*ao+em;
  // 안개: 문 쪽으로 갈수록 보랏빛이 짙다
  float dn=1.-exp(-t*.0088*(1.+.9*smoothstep(5.,0.,vP.y))); vec3 rd=-V; vec3 P2=e+rd*((-54.-e.z)/min(rd.z,-.05)); float g=exp(-dot((P2-GC).xy,(P2-GC).xy)*.0042)*step(rd.z,-.05); vec3 fog=vec3(.011,.005,.030)+vec3(.125,.048,.380)*g*.36;
  c=mix(c,fog,dn*.80)+hz*vec3(1.,.80,1.)*.00016; o=vec4(c,1.); }
)";

/** 떠 있는 빛. iS = 종류, 도는 각, 난수, 세로 비율. 0 빛무리 1 불꽃 2 반짝임 3 안개 뭉치 4 빛기둥 5 불티 6 눈빛 */
static const char GLOW_FS[] = NOISE_FN TILE_FN R"(
in vec2 vUv; flat in vec4 vC,vS; out vec4 o; uniform float uTime;
void main(){ vec2 p=vUv; float r=length(p), a=0.; vec3 c=vC.rgb; int k=int(vS.x+.5);
  if(k==0){ a=max(exp(-r*r*3.6)-.027,0.); a+=.35*max(exp(-r*r*18.),0.); }
  else if(k==1){ // 보랏빛 불꽃: 혀가 갈라지며 솟는다
    float y=p.y*.5+.5, s=vS.z*7.; float sw=(F(vec2(s,y*.9-uTime*.55))-.5)*1.5*y; float x=p.x+sw+.10*sin(uTime*2.7+s+y*4.)*y; float n=F(vec2(x*.75+s,y*.95-uTime*.95)), n2=F(vec2(x*1.9+s*2.,y*2.1-uTime*1.7));
    float w=.74*pow(max(1.-y,0.),.55)*smoothstep(-.02,.16,y)+.02; float d=abs(x)/w; float f=1.-d-(.95*y)*(1.15-1.35*n)-.42*(n2-.35)*y; float b=smoothstep(0.,.55,f), core=smoothstep(.34,1.05,f+.18*(1.-y));
    c=mix(vec3(.42,.14,1.25),vec3(.95,.46,1.75),b); c=mix(c,vec3(1.7,1.35,2.1),core); a=b*smoothstep(1.,.72,y)*(.55+.75*core); c*=1.15; }
  else if(k==2){ vec2 q=abs(p); float s=exp(-q.x*34.)*exp(-q.y*3.4)+exp(-q.y*34.)*exp(-q.x*3.4); a=(s+.9*exp(-r*r*70.)+.12*exp(-r*r*6.))*smoothstep(1.,.6,r); }
  else if(k==3){ float n=F(p*.55+vS.z*9.+vec2(uTime*.018,uTime*.008)), n2=F(p*1.3-vS.z*5.-vec2(uTime*.03,0.)); a=smoothstep(1.,.05,r)*smoothstep(.26,.86,n*.65+n2*.45); a*=a; }
  else if(k==4){ float q=abs(p.x), n=F(vec2(p.y*2.2-uTime*.05,vS.z)); a=(exp(-q*q*900.)*1.1+exp(-q*9.)*.30*(.6+.8*n))*smoothstep(1.,.75,abs(p.y))*smoothstep(1.,.6,q); }
  else if(k==5){ a=exp(-r*r*5.)*smoothstep(1.,.5,r); a+=1.6*exp(-r*r*40.); }
  else if(k==6){ float x=p.x, y=p.y+.25*x*x; a=smoothstep(1.,.2,abs(x))*exp(-y*y*26.)*1.4+.22*exp(-r*r*4.); }
  o=vec4(c*a*vC.a,0.); }
)";

/** 흐르는 안개 띠: 굽이치는 천 같은 빛줄기 */
static const char MIST_VS[] = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec2 aUv; layout(location=3) in vec3 aMat; uniform mat4 uVP; uniform float uMirror; out vec2 vUv; out vec3 vK; out vec3 vP;
void main(){ vUv=aUv; vK=aMat; vP=aPos; vec3 p=aPos; gl_Position=uVP*vec4(p,1.); }
)";
static const char MIST_FS[] = NOISE_FN TILE_FN R"(
in vec2 vUv; in vec3 vK,vP; out vec4 o; uniform float uTime,uGo; uniform vec3 uEye;
void main(){ float u=vUv.x, v=vUv.y*2.-1., s=vK.x; float fl=uTime*(.055+.02*fract(s*7.))*(1.+4.*uGo); float bend=(F(vec2(u*.45-fl,s*5.))-.5)*.9; float x=v+bend;
  float n=F(vec2(u*.42-fl*1.4,x*1.1+s*9.)), n2=F(vec2(u*.7-fl*2.2,x*2.7+s*3.)), n3=F(vec2(u*1.0-fl*3.1,x*6.+s)); float body=exp(-x*x*3.4); float st=pow(smoothstep(.38,.92,n2*.62+n3*.42),1.5);
  float a=body*(smoothstep(.25,.8,n)*.38+st*1.05)*smoothstep(1.,.55,abs(v)); a*=smoothstep(0.,.16,vK.y)*smoothstep(1.,.80,vK.y); a*=smoothstep(1.2,5.5,length(vP-uEye))*smoothstep(.30,.07,fwidth(u))*smoothstep(.9,.3,fwidth(v)); vec3 c=mix(vec3(.26,.10,.90),vec3(.66,.36,1.45),st)*vK.z*.42; o=vec4(c*a,0.); }
)";

/** 차원문에서 뻗는 빛살: 밝은 곳을 문 쪽으로 끌어 번지게 한다 (작은 그림에서) */
static const char SHAFT_FS[] = NOISE_FN R"(
in vec2 vUv; out vec4 o; uniform sampler2D uT; uniform vec2 uC; uniform float uK;
void main(){ vec2 d=(uC-vUv)*uK/28.; vec2 q=vUv+d*hash12(gl_FragCoord.xy); vec3 c=vec3(0.); float w=1.,s=0.; for(int i=0;i<28;i++){ vec3 z=min(textureLod(uT,clamp(q,.002,.998),0.).rgb,vec3(5.)); c+=z*w; s+=w; w*=.955; q+=d; } o=vec4(c/s,1.); }
)";

/** 화면으로. uFlash = 문을 지날 때의 흰 보랏빛, uBlur = 달려갈 때 가장자리가 늘어나는 정도 */
static const char GATE_FINAL_FS[] = NOISE_FN R"(
in vec2 vUv; out vec4 o; uniform sampler2D uT,uBloom,uShaft; uniform vec2 uC,uRes; uniform float uTime,uExposure,uFlash,uBlur;
vec3 aces(vec3 x){ return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.); }
void main(){ vec3 c; vec2 d=vUv-uC;
  if(uBlur>.001){ c=vec3(0.); float j=hash12(gl_FragCoord.xy+fract(uTime)*17.); float m=smoothstep(.02,.5,length(d*vec2(uRes.x/uRes.y,1.))); for(int i=0;i<14;i++){ float k=1.-uBlur*m*(float(i)+j)/14.; vec2 q=uC+d*k; c+=vec3(texture(uT,uC+d*(k+uBlur*.03*m)).r,texture(uT,q).g,texture(uT,uC+d*(k-uBlur*.03*m)).b); } c/=14.; }
  else c=texture(uT,vUv).rgb;
  vec2 h=6./uRes; vec3 sh=(texture(uShaft,vUv+vec2(h.x,h.y*.4)).rgb+texture(uShaft,vUv+vec2(-h.x*.4,h.y)).rgb+texture(uShaft,vUv-vec2(h.x,h.y*.4)).rgb+texture(uShaft,vUv+vec2(h.x*.4,-h.y)).rgb)*.25; c=c*uExposure+texture(uBloom,vUv).rgb*.42+sh*vec3(.58,.48,.80)*.32;
  { float q=c.r/max(c.b,1e-4), k=smoothstep(.22,.40,q)*smoothstep(1.05,.70,q); c*=mix(vec3(1.),vec3(1.0,.90,1.),k); } c=mix(vec3(dot(c,vec3(.34,.50,.16))),c,.93); vec2 v=(vUv-.5)*vec2(1.,.9); c*=1.-.42*smoothstep(.22,.72,dot(v,v)*2.); c=pow(aces(c*1.02),vec3(1./2.2)); c=mix(c,c*c*(3.-2.*c),.30);
  c=mix(c,vec3(.93,.86,1.),clamp(uFlash,0.,1.)); c+=(hash12(gl_FragCoord.xy+fract(uTime)*91.)-.5)*.012; o=vec4(c,1.); }
)";
