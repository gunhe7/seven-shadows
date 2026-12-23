// 방(hall.hpp)과 테이블의 셰이더
#pragma once
#include "shaders.hpp"

// 잡음 그림 한 장 (hall_on 이 한 번 굽는다). F(p) = 다섯 겹 잡음, 여덟 칸마다 되풀이. 매 장면 계산하는 것보다 훨씬 싸고 멀리서도 자글거리지 않는다
#define TILE_FN R"(
uniform sampler2D uTile; float F(vec2 p){ return texture(uTile,p*.125).r; } float F2(vec2 p){ return texture(uTile,p*.125).g; } float F1(vec2 p){ return texture(uTile,p*.0625).b; }
)"
static const char TILE_FS[] = R"(
in vec2 vUv; out vec4 o;
float h(vec2 p){ vec3 q=fract(vec3(p.xyx)*.1031); q+=dot(q,q.yzx+33.33); return fract((q.x+q.y)*q.z); }
float n(vec2 p,float w,float s){ vec2 i=floor(p),f=fract(p); f=f*f*f*(f*(f*6.-15.)+10.); vec2 a=mod(i,w)+s,b=mod(i+1.,w)+s; return mix(mix(h(a),h(vec2(b.x,a.y)),f.x),mix(h(vec2(a.x,b.y)),h(b),f.x),f.y); }
float fb(vec2 p,float s){ float v=0.,a=.5,w=8.; for(int i=0;i<5;i++){ v+=a*n(p,w,s+float(i)*37.); p*=2.; w*=2.; a*=.5; } return v/.97; }
void main(){ vec2 p=vUv*8.; o=vec4(fb(p,3.),fb(p+3.7,211.),n(vUv*16.,16.,97.),1.); }
)";

// 방 전체에 한 벌: 등불 넷, 제단의 별과 촛불, 창의 보랏빛
#define HALL_LIGHT R"(
const float FL=-4.7; const int NL=23;
const vec4 LP[NL]=vec4[23]( // 자리, 번짐 반지름
  vec4(-11.2,2.45,-17.,1.0),vec4(11.2,2.45,-17.,1.0),vec4(-13.2,2.45,11.6,1.0),vec4(13.2,2.45,11.6,1.0),
  vec4(-8.1,-3.35,-12.2,.55),vec4(8.1,-3.35,-12.2,.55),vec4(-14.1,-3.35,-8.4,.55),vec4(10.6,-3.35,3.2,.55),
  vec4(0.,4.6,-25.6,2.2),vec4(-6.4,-2.6,-15.4,.7),vec4(6.4,-2.6,-15.4,.7),vec4(-11.,2.8,-25.6,1.8),vec4(11.,2.8,-25.6,1.8),
  vec4(-23.4,2.4,-15.,2.4),vec4(23.4,2.4,-15.,2.4),vec4(-23.4,2.4,1.,2.4),vec4(23.4,2.4,1.,2.4),vec4(-23.4,2.4,17.,2.4),vec4(23.4,2.4,17.,2.4),
  vec4(0.,9.3,27.,3.6),vec4(0.,1.7,-5.7,.8),vec4(-10.8,.6,-5.4,.7),vec4(0.,-4.0,-12.6,.8));
const vec3 LC[NL]=vec3[23](
  vec3(1.,.47,.15)*28.,vec3(1.,.47,.15)*28.,vec3(1.,.47,.15)*24.,vec3(1.,.47,.15)*24.,
  vec3(1.,.45,.14)*15.,vec3(1.,.45,.14)*15.,vec3(1.,.45,.14)*15.,vec3(1.,.45,.14)*15.,
  vec3(.56,.34,1.45)*80.,vec3(1.,.45,.14)*9.,vec3(1.,.45,.14)*9.,vec3(.42,.20,1.35)*30.,vec3(.42,.20,1.35)*30.,
  vec3(.42,.20,1.35)*46.,vec3(.42,.20,1.35)*46.,vec3(.42,.20,1.35)*46.,vec3(.42,.20,1.35)*46.,vec3(.42,.20,1.35)*40.,vec3(.42,.20,1.35)*40.,
  vec3(.50,.26,1.35)*80.,vec3(1.,.50,.17)*7.,vec3(1.,.50,.17)*4.,vec3(.50,.28,1.45)*8.);
/** 시선 위에 걸린 안개가 품은 빛: 등불 둘레의 뿌연 빛무리 */
vec3 haze(vec3 ro,vec3 rd,float t){ vec3 s=vec3(0.);
  for(int i=0;i<NL;i++){ vec3 q=LP[i].xyz-ro; float b=dot(q,rd), h=sqrt(max(dot(q,q)-b*b,0.)+LP[i].w*LP[i].w*.6); s+=LC[i]*(atan((t-b)/h)+atan(b/h))/h; }
  return s*.00036; }
)"

static const char HALL_VS[] = HALL_LIGHT R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec2 aUv; layout(location=3) in vec3 aMat;
layout(location=4) in vec4 iPos; layout(location=5) in vec4 iA; // iA = 도는 각, 석상인가, 난수
uniform mat4 uVP; uniform vec3 uEye; uniform float uMirror; out vec3 vP,vN,vMat,vL,vC1,vD1,vC2,vD2,vHz; out vec2 vUv; flat out float vS;
void main(){ float c=cos(iA.x),s=sin(iA.x); vec3 p=aPos,n=aNrm; vMat=aMat;
  if(iA.y>.5){ float m=aMat.x; if(m==6.||m==8.) p=vec3(0.); vMat.x=m==5.?20.:m==4.?21.:m==2.||m==3.?2.:7.; }
  vL=p; p*=iPos.w; p=vec3(p.x*c+p.z*s,p.y,-p.x*s+p.z*c)+iPos.xyz; vN=vec3(n.x*c+n.z*s,n.y,-n.x*s+n.z*c); vP=p; vUv=aUv; vS=iA.z;
  // 조명은 꼭짓점에서 모은다: 따뜻한 빛과 보랏빛 두 갈래의 세기와 방향, 그리고 시선에 걸린 안개
  vec3 e=uEye; if(uMirror>.5) e.y=2.*FL-e.y; vec3 V=e-p; float t=length(V); V/=t; vec3 N=dot(vN,V)<0.?-vN:vN;
  vC1=vC2=vD1=vD2=vec3(0.); for(int i=0;i<NL;i++){ vec3 L=LP[i].xyz-p; float d2=dot(L,L); L/=sqrt(d2); float w=smoothstep(-.35,.25,dot(N,L)), k=w/(d2+LP[i].w*LP[i].w); vec3 I=LC[i]*k; float l=dot(I,vec3(.4)); if(LC[i].r>LC[i].b){ vC1+=I; vD1+=L*l; } else { vC2+=I; vD2+=L*l; } }
  vD1/=max(length(vD1),1e-5); vD2/=max(length(vD2),1e-5); vHz=haze(e,-V,t);
  if(uMirror>.5) p.y=2.*FL-p.y; gl_Position=uVP*vec4(p,1.); }
)";

static const char HALL_FS[] = NOISE_FN BUMP_FN TILE_FN R"(
in vec3 vP,vN,vMat,vL,vC1,vD1,vC2,vD2,vHz; in vec2 vUv; flat in float vS; out vec4 o; uniform vec3 uEye; uniform float uMirror,uReflOn; uniform sampler2D uRefl; uniform vec2 uRes;
const float PI=3.14159265, FL=-4.7; const vec3 GOLD=vec3(1.,.66,.28);
float ggx(float nh,float a){ float a2=a*a,d=nh*nh*(a2-1.)+1.; return a2/(PI*d*d); }
float aa(float d){ float w=max(fwidth(d),1e-4)*.75; return smoothstep(w,-w,d); }
/** 뾰족창: 아래는 네모, y0 위로는 두 원이 만나는 아치. 안이 음수 */
float lancet(vec2 p,float a,float y0,float h){ if(p.y<y0) return max(abs(p.x)-a,-p.y); float d=(h*h-a*a)/(2.*a), R=a+d; p.y-=y0; return max(length(p+vec2(d,0.)),length(p-vec2(d,0.)))-R; }
float star4(vec2 p,vec2 r){ p=abs(p)/r+1e-4; float k=pow(pow(p.x,.52)+pow(p.y,.52),1./.52); return (k-1.)*min(r.x,r.y); }
/** 금속과 광낸 돌에 비치는 방 */
vec3 room(vec3 R,float ro){ float s=.06+ro*.5;
  vec3 c=mix(vec3(.006,.004,.014),vec3(.070,.040,.180),smoothstep(-.6,.9,R.y));
  c+=vec3(1.,.48,.17)*exp(-pow((R.y-.10)/s,2.))*(.30+.30*smoothstep(.55,.95,abs(R.x)));
  c+=vec3(.40,.20,1.2)*exp(-pow((R.y-.22)/(s+.1),2.))*(.30*pow(abs(R.x),4.)+.5*smoothstep(.75,1.,-R.z));
  return c; }
void main(){
  if(uMirror>.5&&vP.y<FL+.01) discard;
  vec3 e=uEye; if(uMirror>.5) e.y=2.*FL-e.y;
  vec3 D=vP-e; float t=length(D); if(uMirror<.5&&t<2.6) discard; vec3 V=-D/t, N=normalize(vN); if(dot(N,V)<0.) N=-N;
  int m=int(vMat.x+.5); vec3 alb=vec3(.05), em=vec3(0.), rf=vec3(0.); float ro=.6, me=0., ao=vMat.z, ra=0., hgt=vP.y-FL;
  if(m==0||m==11||m==12||m==13||m==1||m==9){ // 돌
    vec2 q=vUv; float n=F(q*.55+vS), n2=F(q*2.7+vS*3.);
    alb=mix(vec3(.026,.021,.046),vec3(.082,.066,.128),n)*(.62+.75*n2); ro=.52+.25*n2; float h=n2*.05;
    if(m==0||m==12){ // 큰 돌을 어긋나게 쌓은 벽
      if(m==12){ float d=length(vec2(max(abs(q.x),0.)+ (4.7*4.7-3.05*3.05)/(2.*3.05),q.y))-(3.05+(4.7*4.7-3.05*3.05)/(2.*3.05)); if(d<.25) discard; ao*=smoothstep(.0,1.6,d)*.55+.45; }
      vec2 b=q/vec2(2.3,1.05); float row=floor(b.y); b.x+=.5*mod(row,2.)+.21*hash12(vec2(row,3.)); vec2 id=floor(b), f=abs(fract(b)-.5)*vec2(2.3,1.05); float e1=min(1.15-f.x,.525-f.y), k=hash12(id+7.);
      alb*=.70+.55*k; float gr=smoothstep(.055,.015,e1); alb*=1.-.72*gr; h+=smoothstep(.0,.10,e1)*.075+k*.02; ro+=.1*gr; ao*=mix(.40,1.,smoothstep(0.,5.,hgt))*mix(1.,.30,smoothstep(9.,22.,hgt)); }
    else if(m==1){ alb=mix(vec3(.030,.022,.055),vec3(.090,.066,.150),n)*(.7+.6*n2); float v=1.-smoothstep(.0,.03,abs(F(q*.8+n*1.5+vS)-.5)); alb+=vec3(.10,.07,.17)*v*.6; ro=.20+.16*n2; h*=.25; }
    else if(m==13){ alb=mix(vec3(.018,.014,.032),vec3(.058,.046,.092),n)*(.7+.6*n2); ro=.34+.2*n2; h*=.5; }
    else if(m==9){ alb*=.7; ro=.34+.16*n2; h*=.2; if(N.y>.5){ float ed=abs(fract(vP.z+.4)-.5); } else { float y=fract((vP.y-FL)/.45); alb*=.6+.4*y; em+=vec3(.26,.13,.75)*smoothstep(.86,.98,y)*.085; } }
    N=bump(N,vP,h,.8); }
  else if(m==2){ float n=F(vUv*vec2(1.7,2.3)+vS), n2=F(vUv*vec2(6.,9.)+vS*3.); alb=mix(vec3(.62,.44,.23),vec3(1.,.79,.50),n)*(.62+.50*n2); me=1.; ro=.26+.20*n2; }
  else if(m==3){ // 바닥: 광낸 검은 돌판, 제단 앞과 테이블 둘레의 금 문장
    vec2 p=vP.xz; vec2 g=p/2.6; vec2 id=floor(g), f=(abs(fract(g)-.5))*2.6; float e1=1.3-max(f.x,f.y), k=hash12(id), n=F(p*.9+k*17.), n2=F(p*4.+k*31.);
    alb=mix(vec3(.012,.009,.024),vec3(.050,.036,.090),n)*(.75+.5*k); float ve=1.-smoothstep(0.,.02,abs(F(p*.7+k*9.)-.5)); alb+=vec3(.030,.019,.055)*ve; ro=.085+.13*n2+.05*k; float gr=smoothstep(.055,.018,e1); alb*=1.-.85*gr; ro+=.45*gr; ao*=1.-.45*gr;
    vec2 c=p-vec2(0.,-12.6); float r=length(c); float gd=0.;
    gd=max(gd,aa(abs(r-2.75)-.095)); gd=max(gd,aa(abs(r-2.42)-.028)); gd=max(gd,aa(abs(r-1.6)-.024)); { float d=star4(c,vec2(1.95,2.15)); gd=max(gd,aa(abs(d+.02)-.045)); gd=max(gd,aa(star4(c,vec2(.72,.82)))); float d2=star4(mat2(.7071,.7071,-.7071,.7071)*c,vec2(1.42)); gd=max(gd,aa(abs(d2)-.024)*step(0.,d)*.8); em+=vec3(.55,.30,1.6)*exp(-dot(c,c)*2.6)*1.5; }
    // 테이블 아래의 깔개와 그 둘레의 금줄
    vec2 rq=abs(p-vec2(-2.64,-.4))-vec2(10.5,7.35); float rd=max(rq.x,rq.y); gd=max(gd,aa(abs(rd-1.02)-.10)); gd=max(gd,aa(abs(rd-.70)-.028)); gd=max(gd,aa(max(abs(rd-1.02),abs(min(abs(rq.x-.86),abs(rq.y-.86)))-.02)-.22)*0.);
    float wear=smoothstep(.25,.55,n); alb=mix(alb,vec3(.95,.70,.38)*(.55+.4*n2),gd*(.55+.45*wear)); me=gd; ro=mix(ro,.28,gd);
    N=normalize(vec3((n-.5)*.05+(k-.5)*.012,1.,(n2-.5)*.05+(hash12(id+3.)-.5)*.012));
    for(int i=0;i<7;i++){ float z=-23.+8.*float(i); vec2 d=vec2(abs(p.x)-16.5,p.y-z); ao*=1.-.75*exp(-max(max(abs(d.x),abs(d.y))-1.35,0.)*1.5); } // 기둥 밑의 그늘
    for(int i=0;i<2;i++){ vec2 d=vec2(abs(p.x)-(i==0?11.2:13.2),p.y-(i==0?-17.:11.6)); ao*=1.-.75*exp(-max(length(d)-1.8,0.)*1.6); }
    for(int i=0;i<4;i++){ vec2 l=i==0?vec2(-8.1,-12.2):i==1?vec2(8.1,-12.2):i==2?vec2(-14.1,-8.4):vec2(10.6,3.2); ao*=1.-.7*exp(-max(length(p-l)-.86,0.)*3.2); } // 바닥 등불 밑
    { vec2 d=max(abs(p-vec2(-2.64,-.4))-vec2(8.4,4.9),0.); ao*=1.-.90*exp(-length(d)*.70); } // 테이블 아래
    ao*=mix(.35,1.,smoothstep(0.,3.,25.-abs(p.x)));
    if(rd<0.){ // 깔개: 짙은 포도줏빛 바탕의 다마스크, 금실 띠 두 줄
      float e=-rd, n3=F(p*1.3+5.), th=sin(p.x*46.)*sin(p.y*46.); vec2 q=vec2(p.x+p.y,p.x-p.y)*.40, f=abs(fract(q)-.5); float st=pow(f.x*2.,.62)+pow(f.y*2.,.62), dm=smoothstep(1.02,.95,st)*(1.-smoothstep(.42,.35,st))*step(1.35,e);
      alb=mix(vec3(.050,.010,.074),vec3(.118,.026,.150),n3)*(.86+.14*th)*(1.+.7*dm); float g2=max(max(aa(abs(e-.30)-.085),aa(abs(e-1.22)-.05)),aa(abs(e-.52)-.018)); vec2 k=vec2(rq.x>rq.y?p.y:p.x,e-.86); k.x=(fract(k.x/.92)-.5)*.92; g2=max(g2,aa(star4(k,vec2(.26,.22)))*.9);
      alb=mix(alb,vec3(.80,.55,.24)*(.55+.35*n2),g2*.85); me=g2*.55; ro=mix(.84,.44,g2); N=normalize(vec3((n3-.5)*.10,1.,(n2-.5)*.10)); ao*=mix(.62,1.,smoothstep(0.,.16,e)); em*=0.; }
    else if(uReflOn>.5&&uMirror<.5){ vec2 sc=gl_FragCoord.xy/uRes+N.xz*vec2(.35,.55)*(6./max(t,6.)); float l=ro*13.; vec4 a=textureLod(uRefl,sc,l), b=textureLod(uRefl,sc+vec2(0.,.012),l+1.), d=textureLod(uRefl,sc-vec2(0.,.016),l+1.); rf=(a.rgb*2.+b.rgb+d.rgb)*.25; ra=1.; }
  }
  else if(m==4){ // 창: 납선으로 나눈 보랏빛 유리
    vec2 p=vec2(vUv.x,vUv.y); float d=lancet(p-vec2(0.,.05),1.72,6.2,2.75); if(d>.12) discard;
    float mu=min(abs(p.x)-.045,abs(p.y-6.35)-.05); float two=lancet(vec2(abs(p.x)-.86,p.y-.05),.72,5.3,1.15); vec2 rc=p-vec2(0.,7.35); float ro1=length(rc)-.62; float bar=max(-d-.10,-1.);
    float glass=max(d+.10,min(two,ro1)); vec2 dm=vec2(p.x+p.y*.62,p.x-p.y*.62)/.52; vec2 df=abs(fract(dm)-.5); float lead=min(.5-df.x,.5-df.y)*.52-.022; vec2 di=floor(dm); float k=hash12(di);
    vec3 g=mix(vec3(.30,.10,1.05),vec3(.62,.38,1.5),k*k); g=mix(g,vec3(.95,.55,1.2),step(.86,k)*.6); g=mix(g,vec3(1.1,.62,.30),step(ro1,0.)*.35);
    float lit=.45+1.35*exp(-pow((p.y-3.0)/3.3,2.)), in1=aa(glass)*mix(.25,1.,aa(-lead)); em=g*lit*in1*1.55; alb=vec3(.03,.024,.05); ro=.5; }
  else if(m==5){ // 등불 유리: 안에서 타는 불
    float y=(vL.y-7.18)/.92, x=abs(fract(vUv.x/(2.*.98*sin(PI/8.)))-.5)*2.; vec3 g=mix(vec3(1.,.36,.07),vec3(1.,.80,.42),exp(-x*x*2.4-pow(y+.30,2.)*2.2)); em=g*(.55+3.6*exp(-x*x*4.5-pow((y+.30)*1.7,2.)*1.8))*.90; float cr=min(abs(y-.30)-.03,x-.96); em*=mix(.20,1.,aa(-(abs(y-.36)-.045))); alb=vec3(.02); ro=.2; }
  else if(m==6){ // 깃발: 보랏빛 우단에 금실로 놓은 검
    vec2 p=vUv; float e1=vMat.y, n=F(p*vec2(3.,2.)), th=sin(p.x*90.)*sin(p.y*90.)*.5+.5; float w=.98; float bt=(1.+.20*(1.-abs(p.x)/w))*4.1*.84-p.y, ed=min(min(w-abs(p.x),bt*.93),p.y+.04);
    alb=mix(vec3(.030,.011,.085),vec3(.105,.045,.230),n)*(.75+.35*th); ro=.75;
    float gd=aa(-(ed-.075))*0.+aa(ed-.085)+aa(abs(ed-.155)-.014); vec2 q=p-vec2(0.,1.62); float bl=max(abs(q.x)-.075*(1.-smoothstep(.75,1.25,q.y)),max(-q.y-.2,q.y-1.25)), gu=max(abs(q.y+.20)-.055-.03*abs(q.x),abs(q.x)-.44), gr=max(abs(q.x)-.045,abs(q.y+.50)-.28), po=length(q-vec2(0.,-.84))-.085, ti=min(length(vec2(abs(q.x)-.46,q.y+.20))-.075,1.); gd=max(gd,aa(min(min(min(bl,gu),min(gr,po)),ti))); gd=max(gd,aa(star4(p-vec2(0.,3.22),vec2(.17,.24)))); gd=min(gd,1.);
    alb=mix(alb,GOLD*(.75+.35*n),gd); me=gd; ro=mix(ro,.32,gd); em=GOLD*gd*.035; }
  else if(m==7){ float n=F(vL.xy*6.+vL.z*4.), n2=F(vL.zy*19.+vL.x*7.); alb=mix(vec3(.030,.024,.052),vec3(.105,.086,.150),n)*(.6+.7*n2); ro=.42+.2*n2; ao*=mix(.6,1.,smoothstep(0.,.7,vL.y)); }
  else if(m==15){ float y=vMat.y; alb=vec3(.78,.62,.42); ro=.45; em=vec3(1.,.44,.12)*(.95*exp(-(1.-y)*3.5)+.03); }
  else if(m==14){ float f=max(dot(N,V),0.); em=mix(vec3(1.,.72,.40),vec3(1.1,.92,1.5),f*f)*(.9+1.5*f*f); alb=vec3(.4,.3,.2); ro=.2; }
  else if(m==20){ em=vec3(.75,.42,1.9)*1.7; alb=vec3(0.); }
  else if(m==21){ alb=vec3(.002); ro=.9; }
  else if(m==8){ // 제단의 문: 안개가 도는 어둠 속에 떠 있는 별
    vec2 p=vUv-vec2(0.,4.75); float r=length(p), n=F(p*.75+F(p*1.3)*1.6), n2=F(p*2.6+n*2.); vec3 c=vec3(.10,.045,.36)*(.25+1.5*n*n+.6*n2*n2)*(.35+1.15*exp(-r*r*.10));
    float s=star4(p,vec2(1.15,2.6)); vec2 q=abs(p)+.02; float ray=.055/(q.x+.05)*exp(-q.y*.62)+.040/(q.y+.05)*exp(-q.x*1.35);
    c+=vec3(.62,.40,1.6)*(exp(-max(s,0.)*2.6)*.75+ray*.55)+vec3(1.5,1.25,1.9)*aa(s)*1.7+GOLD*aa(abs(s-.05)-.035)*1.2; c+=vec3(.42,.22,1.2)*exp(-abs(p.x)*1.1)*smoothstep(1.5,-4.7,p.y)*.55; em=c*1.15; alb=vec3(.01); ro=.4; }
  else if(m==10){ // 장미창
    vec2 p=vUv; float r=length(p), a=atan(p.y,p.x); if(r>5.05) discard; float s12=abs(fract(a/(2.*PI)*12.)-.5)/12.*2.*PI*r, s24=abs(fract(a/(2.*PI)*24.+.5)-.5)/24.*2.*PI*r; float bar=min(min(abs(r-4.75)-.22,abs(r-3.0)-.10),abs(r-1.25)-.10); bar=min(bar,mix(s12-.07,9.,step(r,1.25))); bar=min(bar,mix(9.,s24-.05,step(3.,r))); float k=hash12(vec2(floor(a/(2.*PI)*24.),floor(r*1.3)));
    vec3 g=mix(vec3(.30,.10,1.05),vec3(.68,.40,1.5),k); g=mix(g,vec3(1.1,.60,.26),step(r,1.25)*.7+step(.82,k)*.35); em=g*aa(-bar)*(.7+.8*exp(-r*r*.07))*1.2; alb=vec3(.03,.024,.05); }
  // 빛
  vec3 F0=mix(vec3(.05),alb,me), c=vec3(0.); float nv=max(dot(N,V),.03), a=max(ro*ro,.006), k=(ro+1.)*(ro+1.)*.125;
  for(int i=0;i<2;i++){ vec3 L=i==0?vD1:vD2, I=i==0?vC1:vC2; L/=max(length(L),1e-4); float nl=dot(N,L), w=max((nl+.22)/1.22,0.); nl=max(nl,0.); vec3 H=normalize(L+V); float vh=max(dot(V,H),0.); vec3 Fr=F0+(1.-F0)*pow(1.-vh,5.);
    c+=I*(alb*(1.-me)/PI*w+Fr*min(ggx(max(dot(N,H),0.),max(a,.012))/((nl*(1.-k)+k)*(nv*(1.-k)+k))*.25,3.)*nl); }
  vec3 Fe=F0+(max(vec3(1.-ro),F0)-F0)*pow(1.-nv,5.); vec3 R=reflect(-V,N), ev=room(R,ro);
  if(ra>0.) ev=mix(ev*.4,rf,.94)*1.25; c+=ev*Fe*(m==3?2.1+.6*(1.-me):1.);
  c+=alb*(1.-me)*mix(vec3(.016,.010,.042),vec3(.072,.048,.180),N.y*.5+.5)*.8; c=c*ao+em;
  // 멀수록 짙은 보랏빛 안개. 알파 = 안개의 양 (합칠 때 흐르는 결과 흐림에 쓴다)
  float dn=1.-exp(-t*.0135*(1.+.6*smoothstep(4.,-3.,hgt))); vec3 rd=-V; float up=smoothstep(-.15,.45,rd.y);
  vec3 fog=mix(vec3(.0085,.0042,.0285),vec3(.0030,.0018,.0110),up)+vec3(.034,.016,.108)*exp(-pow(length((e+rd*max((-25.-e.z)/min(rd.z,-.02),0.)-vec3(0.,1.,-25.)).xy*vec2(.085,.11)),2.))*step(rd.z,-.02);
  c=mix(c,fog,dn*.90)+vHz;
  o=vec4(c,uMirror>.5?1.:dn); }
)";

/** 그려 둔 방을 뒤에 깐다. 등불은 따로따로 일렁이고, 안개는 천천히 흐르고, 스킬 장면에서는 초점이 풀린다 */
static const char BACK_FS[] = NOISE_FN TILE_FN R"(
in vec2 vUv; out vec4 o; uniform sampler2D uT; uniform vec2 uPx,uExt; uniform float uK,uTime,uExposure;
void main(){ vec2 uv=vUv*uExt; vec4 c=texture(uT,uv);
  if(uK>.3){ vec4 s=c; float w=1.; float a=hash12(gl_FragCoord.xy)*6.2831; for(float i=0.;i<20.;i++){ float r=sqrt((i+.5)/20.)*uK; vec2 q=uv+vec2(cos(a),sin(a))*r*uPx; a+=2.39996; vec4 z=texture(uT,min(q,uExt-uPx)); float k=1.+min(dot(z.rgb,vec3(.4)),3.)*1.4; s+=z*k; w+=k; } c=s/w; }
  float warm=clamp((c.r-c.b*.95)/(c.r+.03),0.,1.), side=step(.5,vUv.x)*7.+floor(vUv.y*3.); c.rgb*=1.+warm*(.34*vnoise(vec2(uTime*3.7,side))+.16*vnoise(vec2(uTime*9.,side+3.))-.25);
  vec2 q=vUv*vec2(3.2,2.1); float n=F(q+vec2(uTime*.022,-uTime*.010)+.7*F(q*1.4-uTime*.014)); c.rgb*=1.+(n-.5)*.55*c.a; c.rgb+=vec3(.040,.020,.115)*max(n-.42,0.)*c.a; vec2 v=vUv*2.-1.; c.rgb*=1.-.45*smoothstep(.5,1.7,dot(v,v));
  o=vec4(c.rgb*uExposure,1.); }
)";

// ---------------------------------------------------------------- 테이블
static const char TABLE_VS[] = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec2 aUv; layout(location=3) in vec3 aMat;
uniform mat4 uVP; out vec3 vP,vN,vMat; out vec2 vUv;
void main(){ vP=aPos; vN=aNrm; vUv=aUv; vMat=aMat; gl_Position=uVP*vec4(aPos,1.); }
)";
static const char TABLE_FS[] = "#define SIDE1 vec3(-15.5,4.2,.6)\n#define SIDE1_K 95.\n" NOISE_FN LIGHT_FN BUMP_FN TILE_FN R"(
in vec3 vP,vN,vMat; in vec2 vUv; out vec4 o; uniform vec4 uCandle[11]; uniform vec2 uSlab; uniform float uCut;
const float TY=-.68; const vec3 GOLDT=vec3(1.,.70,.33);
float slabSd(vec2 p){ vec2 q=abs(p); return max(max(q.x-uSlab.x,q.y-uSlab.y),(q.x+q.y-(uSlab.x+uSlab.y-uCut))*.70711); }
float aa(float d){ float w=max(fwidth(d),1e-4)*.75; return smoothstep(w,-w,d); }
/** 왼쪽에 놓인 원판, 구슬 받침, 주머니 접시와 명패까지의 거리 (자리는 desk.hpp) */
float propSd(vec2 p){ p-=vec2(-8.65,0.); float a=length(p-vec2(0.,-2.2))-2.36; vec2 q=abs(p-vec2(0.,1.32))-vec2(2.65,.84); float b=max(max(q.x,q.y),(q.x+q.y+.14)*.70711), c=length(p-vec2(0.,3.52))-1.235; q=abs(p-vec2(0.,4.89))-vec2(1.12,.14); return min(min(a,b),min(c,max(q.x,q.y))); }
/** 짙은 흑단: 결을 따라 늘어난 무늬 */
vec4 wood(vec2 p){ float g=F(p*vec2(.55,3.4)+3.), r=F(vec2(p.x*.32+g*.35,p.y*2.1)), l=F(p*vec2(1.6,26.)); float ring=.5+.5*sin((r*9.+p.y*1.2)*6.2831*.5); vec3 c=mix(vec3(.016,.008,.012),vec3(.105,.048,.040),r*.55+ring*.25+.15*l); c*=.62+.70*l; return vec4(c,l*.6+ring*.3); }
void main(){
  vec3 V=normalize(uEye-vP), N=normalize(vN); if(dot(N,V)<0.) N=-N; int m=int(vMat.x+.5); Surf s; s.emis=vec3(0.); s.wrap=0.; s.spec=1.; s.metal=0.; s.ao=vMat.z; s.alb=vec3(.05); s.rough=.5; vec2 p=vP.xz; float coat=0.;
  bool top=N.y>.7&&vP.y<TY+.02&&vP.y>TY-.02;
  if(m==0){ // 상판과 몸체. 상판에는 가장자리를 따라 금줄과 모서리 덩굴을 박아 넣었다
    vec4 w=wood(N.y>.7?p:abs(N.y)>.7?p:vec2(vUv.x,vP.y*1.0)); s.alb=w.rgb; s.rough=.26+.22*(1.-w.a); float h=w.a*.004; coat=1.;
    if(top){ vec2 q=abs(p-vec2(-2.64,-.375)), H=vec2(9.06,5.675); float d=min(min(H.x-q.x,H.y-q.y),((H.x+H.y-.62)-(q.x+q.y))*.70711); float gd=max(aa(abs(d-.13)-.018),aa(abs(d-.20)-.007));
      vec2 k=q-(H-vec2(.62)); float r=length(k), an=atan(k.y,k.x); float vine=min(abs(r-.27)-.010,abs(length(k-vec2(-.24,.24))-.16)-.009); vine=min(vine,abs(length(k-vec2(.24,-.24))-.16)-.009); gd=max(gd,aa(vine)*step(r,.52)*step(.24,d)); gd=max(gd,aa(pow(pow(abs(k.x)/.17+1e-4,.55)+pow(abs(k.y)/.17+1e-4,.55),1./.55)*.17-.17));
      s.alb=mix(s.alb,GOLDT*(.75+.3*w.a),gd); s.metal=gd; s.rough=mix(s.rough,.27,gd); h-=gd*.004; coat*=1.-gd; }
    N=bump(N,vP,h,1.); }
  else if(m==1){ float n=F(vP.xy*9.+vP.z*7.), n2=F(vP.xz*31.+vP.y*23.); s.alb=GOLDT*(.72+.42*n); s.metal=1.; s.rough=.18+.22*n2; s.emis=GOLDT*.012; }
  else if(m==2){ // 우단: 다마스크 무늬와 금실 테두리
    float e=vMat.y, n=F(p*2.1), th=sin(p.x*120.)*sin(p.y*120.); vec2 q=vec2(p.x+p.y,p.x-p.y)*.72; vec2 f=abs(fract(q)-.5); float st=pow(f.x*2.,.62)+pow(f.y*2.,.62), dm=smoothstep(1.02,.93,st)*(1.-smoothstep(.40,.32,st)); s.alb=mix(vec3(.040,.013,.115),vec3(.092,.034,.225),n)*(.80+.10*th)*(1.+.55*dm); s.rough=.72-.22*dm; s.wrap=.35; s.spec=.5+.5*dm;
    float gd=max(aa(abs(e-.085)-.040),aa(abs(e-.170)-.012)); float br=.5+.5*sin((p.x+p.y)*70.+sin((p.x-p.y)*70.)); float fr=aa(e-.045)*(.5+.5*sin((abs(N.x)+p.x+p.y)*90.)); s.alb=mix(s.alb,GOLDT*(.55+.45*br),max(gd,fr*.8)); s.metal=max(gd,fr*.8); s.rough=mix(s.rough,.34,s.metal); s.emis=vec3(.20,.10,.55)*pow(1.-max(dot(N,V),0.),3.)*.12*(1.-gd); }
  else if(m==3){ float y=vMat.y; s.alb=vec3(.78,.62,.42)*(.72+.28*F(vP.xy*9.)); s.rough=.42; s.wrap=.6; s.emis=vec3(1.,.44,.12)*(.75*exp(-(1.-y)*4.5)+.018)*.62; }
  else if(m==4){ float n=F(vP.xz*5.+vP.y*9.), g=vnoise(vP.xz*70.); s.alb=mix(vec3(.10,.018,.022),vec3(.030,.034,.095),step(.4,vMat.y))*(.55+.8*n)*(.85+.3*g); s.rough=.50; N=bump(N,vP,g*.004,1.); if(N.y>.7){ vec2 q=abs(fract(vUv*1.)-.5); } }
  else if(m==5){ float l=.5+.5*sin(vP.y*420.); s.alb=vec3(.56,.44,.28)*(.55+.45*l)*(.8+.3*F(vP.xz*8.)); s.rough=.8; }
  else if(m==6){ float n=F(vP.xy*12.+vP.z*9.); s.alb=vec3(.80,.80,.88)*(.72+.35*n); s.metal=1.; s.rough=.16+.2*n; }
  else if(m==7){ s.alb=vec3(.10,.006,.014); s.rough=.05; }
  else { // 상판 아래의 띠: 파낸 아치 무늬
    vec2 q=vec2(vUv.x,vP.y-TY); vec4 w=wood(q); float k=1.15, x=(fract(q.x/k+.5)-.5)*k, a=.40; float d; vec2 z=vec2(x,q.y+1.52); { float R=1.05,b=R-a; d=z.y<.34?max(abs(z.x)-a,-z.y):max(length(vec2(z.x+b,z.y-.34)),length(vec2(z.x-b,z.y-.34)))-R; } float gd=aa(abs(d-.03)-.022); float in1=aa(d); s.alb=w.rgb*mix(1.,.30,in1); s.rough=.34; s.ao*=mix(1.,.55,in1); float z2=pow(pow(abs(z.x)/.12+1e-4,.55)+pow(abs(z.y-.42)/.22+1e-4,.55),1./.55)*.12-.12; gd=max(gd,aa(z2)); s.alb=mix(s.alb,GOLDT*.85,gd); s.metal=gd; s.rough=mix(s.rough,.28,gd); }
  // 판의 그림자: 뒤 왼쪽 위의 빛이 만드는 부드러운 그늘과 맞닿은 어둠
  float sh=1.; if(vP.y<TY+.25){ float d=slabSd(p), up=clamp((vP.y-TY)/.62,0.,1.); vec3 L=uKeyPos-vP; vec2 of=L.xz/L.y*.42; float d2=slabSd(p+of); sh=mix(smoothstep(-.16,.24,d2),1.,up); s.ao*=mix(mix(.12,1.,smoothstep(-.02,.75,d)*.55+.45*smoothstep(-.02,.16,d)),1.,up); }
  if(top&&p.x<-5.2){ float d=propSd(p); vec3 L=uKeyPos-vP; float d2=propSd(p+L.xz/L.y*.34); sh*=mix(.22,1.,smoothstep(-.20,.26,d2)); s.ao*=mix(.10,1.,smoothstep(-.03,.60,d)*.55+.45*smoothstep(-.03,.15,d)); }
  sh*=shadowAt(vP,N); if(vP.y<TY-.3) sh*=.35;
  vec3 c=shade(s,vP,N,V,sh,vec3(0.),0.);
  for(int i=0;i<11;i++){ vec3 L=uCandle[i].xyz-vP; float d2=dot(L,L); if(d2>26.) continue; float f=uCandle[i].w; c+=lit(L/sqrt(d2),vec3(1.,.47,.16)*1.15*f/(d2+.16)*smoothstep(26.,6.,d2)*mix(.35,1.,s.ao),N,V,s.alb,mix(vec3(.045)*s.spec,s.alb,s.metal),max(s.rough,.16),s.metal,s.wrap); }
  if(coat>0.){ float f=.04+.96*pow(1.-max(dot(N,V),0.),5.); c+=envMap(reflect(-V,N),.16)*f*.55*coat*s.ao; }
  c*=mix(.42,1.,smoothstep(-4.6,TY-.2,vP.y)); o=vec4(c,1.); }
)";
static const char VOID_FS[] = "void main(){}";
