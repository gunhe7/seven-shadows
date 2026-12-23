// 금속 / 칠보 / 흑요석 / 양피지 / 유리구 재질 셰이더 (홈 화면, 능력 카드, 동전, 구슬)
#pragma once
#include "shaders.hpp" // HEAD, NOISE_FN

/** 조각 하나 = 사각형 하나. uPos.w = 1 이면 늘 카메라를 본다 (구슬, 빛) */
static const char FG_VS[] = R"(
uniform mat4 uVP,uM; uniform vec4 uPos; uniform vec2 uHalf; out vec2 vUv,vP; out vec3 vW;
void main(){ vec2 c=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.; vUv=c*.5+.5; vP=c*uHalf;
  vec4 w=uPos.w>.5?uM*vec4(uPos.xyz,1.)+vec4(vP,0.,0.):uM*vec4(uPos.xy+vP,uPos.z,1.); vW=w.xyz; gl_Position=uVP*w; }
)";

#define FG_COMMON R"(
in vec2 vUv,vP; in vec3 vW; out vec4 o;
uniform mat4 uM; uniform vec3 uEye,uKey,uTint,uHotC; uniform vec4 uA,uB,uC,uD; uniform float uTime,uSweep,uHot,uAlpha; uniform sampler2D uTex;
const float PI=3.14159265; const vec3 GOLD=vec3(1.,.70,.31), BRONZE=vec3(.46,.27,.12);
/** 금속과 유리에 비치는 밤의 홀: 왼쪽 위 고딕 창, 오른쪽 위 달, 지평선의 촛불 띠, 천천히 훑고 가는 빛 */
vec3 hall(vec3 R,float ro){
  float s=mix(.015,.42,ro), k=1./(1.+ro*2.6);
  vec3 c=mix(vec3(.020,.012,.034),vec3(.125,.095,.27),smoothstep(-.9,1.,R.y));
  float hz=exp(-pow((R.y+.13)/(.085+s),2.)); c+=vec3(1.30,.72,.30)*hz*(.42+.34*sin(R.x*11.+1.3)*(1.-ro)+.10*sin(R.x*27.))*mix(1.25,.8,ro);
  vec3 wn=vec3(-.471,.624,.624), wx=normalize(cross(vec3(0,1,0),wn)), wy=cross(wn,wx); float f=dot(R,wn);
  if(f>0.){ vec2 u=vec2(dot(R,wx),dot(R,wy))/f; float x=abs(u.x), e=.015+s; float arch=.54-x*x*2.6;
    float in1=smoothstep(.34+e,.34-e,x)*smoothstep(-.52-e,-.52+e,u.y)*smoothstep(arch+e,arch-e,u.y);
    float bar=mix(smoothstep(.014,.034,x)*smoothstep(.012,.030,abs(u.y+.12)),.9,smoothstep(.0,.35,ro)); c+=vec3(1.02,1.0,1.12)*in1*bar*(3.1*k+.35); }
  c+=vec3(.60,.52,1.35)*pow(max(dot(R,vec3(.635,.555,.537)),0.),mix(70.,5.,ro))*mix(3.0,.55,ro);
  c+=vec3(1.35,.60,.18)*pow(max(dot(R,vec3(.72,-.42,.552)),0.),mix(150.,8.,ro))*mix(3.4,.45,ro);
  float u=R.x*.88+R.y*.40; c+=vec3(1.45,1.22,.92)*exp(-pow((u-uSweep)/(.045+s*.7),2.))*2.3*k;
  return c; }
float ggx(float nh,float a){ float a2=a*a,d=nh*nh*(a2-1.)+1.; return a2/(PI*d*d); }
/** 금속: 비침 + 손끝을 따라다니는 등불 + 보랏빛 역광 */
vec3 metal(vec3 N,vec3 V,vec3 P,vec3 f0,float ro){
  float nv=clamp(dot(N,V),0.,1.); vec3 F=f0+(1.-f0)*pow(1.-nv,5.)*(1.-ro); vec3 e=hall(reflect(-V,N),ro); e=mix(e,vec3(1.10,.96,.78)*dot(e,vec3(.35,.45,.20)),.62);
  vec3 c=e*F*1.05, L=uKey-P; float d2=dot(L,L); L/=sqrt(d2); float nl=max(dot(N,L),0.), nh=max(dot(N,normalize(L+V)),0.), at=1./(1.+d2*uD.w);
  c+=f0*vec3(1.12,1.,.86)*nl*(.30+min(ggx(nh,ro*ro)*.24,3.4))*(.35+1.1*at);
  vec3 L2=vec3(.62,.38,.686); c+=f0*vec3(.42,.32,1.)*(max(dot(N,L2),0.)*.10+min(ggx(max(dot(N,normalize(L2+V)),0.),max(ro*ro,.06))*.05,1.2));
  return c+f0*.035; }
vec3 tone(vec3 c){ c=(c*(2.51*c+.03))/(c*(2.43*c+.59)+.14); return pow(clamp(c,0.,1.),vec3(.4545)); }
)"

/** 높이 자료(C++ 가 만든 거리장)로 그리는 돋을새김: 글자와 문양.
 *  uTex: r = 가장자리까지 거리(자료 px, + 가 안쪽), gb = 기울기, a = 높이
 *  uA = 재질, 테두리 굵기, 자료 배율, 그림자 세기 / uB = 그림자 x, y, 번짐, 기울기 배율 / uC = 빛 번짐 rgb, 반경 */
static const char FG_RELIEF[] = NOISE_FN FG_COMMON R"(
void main(){
  vec4 t=texture(uTex,vUv); float sd=t.r/uA.z, fw=max(fwidth(sd),1e-4)*.62; float mat=uA.x, rim=uA.y;
  vec3 V=normalize(uEye-vW); mat3 Q=mat3(uM);
  if(mat>1.5&&mat<2.5){ // 양피지에 새긴 먹
    float c=smoothstep(-fw,fw,sd+.10); vec2 px=vec2(1.)/vec2(textureSize(uTex,0)); float hi=smoothstep(-fw,fw,texture(uTex,vUv+vec2(-.5,.9)*uA.z*px).r/uA.z)*(1.-c);
    vec3 ink=mix(uTint,uTint*1.9,fbm(vP*.35)); float a=c*.95; o=vec4(ink*a+vec3(1.,.95,.80)*hi*.30*(1.-a),a+hi*.10*(1.-a))*uAlpha; return; }
  vec2 g=t.gb*uB.w; float cov=smoothstep(-fw,fw,sd);
  float wear=fbm(vP*.22+uD.x), sc=vnoise(vP*vec2(.35,3.1)+uD.x*7.)-.5; // 닳은 자국과 솔질 결
  vec3 N=normalize(Q*vec3(-g+vec2(sc*.05,(wear-.5)*.16)*uD.y,1.));
  vec3 c; float up=clamp(vUv.y*1.5-.25,0.,1.);
  if(mat<.5){ c=metal(N,V,vW,mix(vec3(.98,.60,.23),vec3(1.,.80,.46),up),mix(.20,.34,wear)); c*=mix(.62,1.,smoothstep(0.,1.6,sd)); c+=GOLD*(.035+.10*uHot); }
  else if(mat<1.5){ c=metal(N,V,vW,vec3(.98,.92,.80),.30)*.72+vec3(.98,.90,.76)*(.42+.18*up)*(.72+.28*N.y+.14*N.x); c+=uTint*uHot*.30; } // 상아빛 은
  else if(mat<3.5){ c=metal(N,V,vW,uTint,.22)*.9+uHotC*(.35+.5*t.a); if(uHotC.r>.5*uTint.r) c*=mix(.10,1.25,smoothstep(.12,.95,vUv.y+(wear-.5)*.7))*mix(.45,1.,smoothstep(.25,.6,wear))*mix(.55,1.,smoothstep(0.,2.2,sd)); } // 색 금속. 속빛이 있으면 위는 달아오르고 아래는 식은 쇠
  else { c=uHotC*(.9+.8*t.a); } // 스스로 빛나는 무늬
  float a=cov;
  if(rim>.01){ float so=sd+rim, co=smoothstep(-fw,fw,so); vec2 px=1.5/vec2(textureSize(uTex,0)); vec2 dg=vec2(texture(uTex,vUv+vec2(px.x,0.)).r-texture(uTex,vUv-vec2(px.x,0.)).r,texture(uTex,vUv+vec2(0.,px.y)).r-texture(uTex,vUv-vec2(0.,px.y)).r);
    dg/=max(length(dg),1e-3); float x=clamp(so/rim,0.,1.); vec3 n=normalize(Q*vec3(-dg*(1.-x*1.7)*1.5,1.)); vec3 r=metal(n,V,vW,mat<.5?BRONZE*.85:mat>2.5?uTint*.35+vec3(.055,.040,.042):vec3(.20,.16,.26),.30)*mix(.95,.22,smoothstep(.5,1.,x)); c=mix(rim<2.4?vec3(.004,.002,.009):r,c,cov); a=co; }
  c=tone(c); vec2 so=uB.xy*uA.z/vec2(textureSize(uTex,0)); float ds=texture(uTex,vUv-so).r/uA.z+rim, sh=uA.w*smoothstep(-uB.z,uB.z*.35,ds); float tight=.75*uA.w*exp(-max(-sd-rim,0.)/1.4); sh=max(sh,tight);
  float gl=uC.w>0.?exp(-max(-sd-rim,0.)/uC.w):0.; o=vec4(c*a+uC.rgb*gl*(1.-a)*(1.+.8*uHot),a+sh*(1.-a))*uAlpha; }
)";

/** 테두리 있는 판. uA = 반너비, 반높이, 귀 자르기 x, y (x < 0 이면 원) / uB = 단위 px, 속 재질, 구슬띠, 옆면만 / uC = 바깥 빛 rgb, 반경 / uD.x = 난수, uD.y = 마법진 반지름, uD.z = 그림자 */
static const char FG_PLATE[] = NOISE_FN FG_COMMON R"(
float box(vec2 p){ if(uA.z<0.) return length(p)-uA.x; p=abs(p); vec2 q=p-uA.xy; float d=max(q.x,q.y); if(uA.z>.01) d=max(d,dot(p-vec2(uA.x-uA.z,uA.y),normalize(vec2(uA.w,uA.z)))); return d; }
float along(vec2 p){ if(uA.z<0.) return atan(p.y,p.x)*uA.x*.86; vec2 a=abs(p), q=a-uA.xy; float c=uA.z>.01?dot(a-vec2(uA.x-uA.z,uA.y),normalize(vec2(uA.w,uA.z))):-1e3; return c>max(q.x,q.y)?dot(a,normalize(vec2(-uA.z,uA.w))):q.x>q.y?p.y:p.x; }
const float FR=11.6; // 테두리 폭 (단위)
float prof(vec2 p){ float t=-box(p)/uB.x; float h=1.35*smoothstep(-.1,1.5,t)-1.0*smoothstep(2.9,3.7,t);
  if(uB.z>.5){ float P=3.9; if(uA.z<0.) P=2.*PI*uA.x*.86/uB.x/floor(2.*PI*uA.x*.86/uB.x/3.9); vec2 q=vec2((fract(along(p)/uB.x/P)-.5)*3.9,t-5.7); h+=1.75*sqrt(max(1.-dot(q,q)/3.1,0.)); }
  else { float q=(t-5.6)/1.8; h+=1.35*sqrt(max(1.-q*q,0.)); }
  return (h+1.0*smoothstep(7.7,8.5,t)-3.4*smoothstep(9.0,FR,t))*uB.x; }
float guil(vec2 q){ q.x*=.30; float r=length(q),a=atan(q.y,q.x); return sin(a*52.+2.6*sin(r*.55))*smoothstep(1.,11.,r)*.8+sin(r*1.25)*.35; }
float ring(float r,float R,float w){ return smoothstep(w,0.,abs(r-R)); }
/** 마법진: 고리 + 눈금 + 룬 글자 + 두 겹 삼각 별 */
float runes(vec2 q,float px){ float r=length(q),a=atan(q.y,q.x), w=px*1.6; float l=ring(r,1.,w*1.4)+ring(r,.955,w)*.7+ring(r,.80,w)+ring(r,.52,w)*.8;
  float a1=a+uTime*.16; float tk=abs(fract(a1/(2.*PI)*72.)-.5)/72.*2.*PI*r; l+=smoothstep(w,0.,tk)*smoothstep(.950,.958,r)*step(r,1.)*.9;
  float a2=a-uTime*.11, n=22.; float id=floor(a2/(2.*PI)*n), f=(fract(a2/(2.*PI)*n)-.5)*2.; float y=(r-.877)/.052;
  if(abs(y)<1.05&&abs(f)<.62){ float h=hash12(vec2(id,3.)), h2=hash12(vec2(id,9.)), sx=f*2.*PI/n*r*.5, wy=w; vec2 u=vec2(f/.55,y); float g=step(.35,h)*smoothstep(w,0.,abs(sx+.016))+step(h,.7)*smoothstep(w,0.,abs(sx-.016))+smoothstep(w,0.,abs(y-(h2*1.6-.8))*.052)+step(.5,h2)*smoothstep(w*1.2,0.,abs(u.x*.02-u.y*.03*sign(h-.5))); l+=min(g,1.)*step(abs(y),1.)*step(abs(sx),.028); }
  float a3=uTime*.07; for(int k=0;k<2;k++){ float b=a3+float(k)*PI/3.+PI*.5; float d=-9.; for(int i=0;i<3;i++){ float c=b+float(i)*2.*PI/3.; d=max(d,dot(q,vec2(cos(c),sin(c)))); } l+=smoothstep(w,0.,abs(d-.40))*step(r,.80); }
  return l; }
void main(){
  float d=box(vP), t=-d/uB.x, fw=max(fwidth(d),1e-4)*.62, a=1.-smoothstep(-fw,fw,d); mat3 Q=mat3(uM); vec3 V=normalize(uEye-vW), c=vec3(0.);
  vec2 G=vec2(box(vP+vec2(.7,0.))-box(vP-vec2(.7,0.)),box(vP+vec2(0.,.7))-box(vP-vec2(0.,.7)))/1.4;
  if(a>.001){
    if(uB.w>.5){ c=metal(normalize(Q*vec3(G,.02)),V,vW,GOLD*(.55+.45*uD.x),.34); }
    else if(t<FR){ // 금테
      float e=.55; vec2 g=vec2(prof(vP+vec2(e,0.))-prof(vP-vec2(e,0.)),prof(vP+vec2(0.,e))-prof(vP-vec2(0.,e)))/(2.*e);
      float wear=fbm(vP*.16+uD.x*9.), sc=vnoise(vec2(along(vP)*.25,t*3.))-.5; vec3 n=normalize(Q*vec3(-g*.95+(wear-.5)*.14+G.yx*sc*.05,1.));
      float groove=smoothstep(2.9,3.6,t)*(1.-smoothstep(3.9,4.6,t)); if(uB.z>.5){ vec2 q=vec2((fract(along(vP)/uB.x/3.9)-.5)*3.9,t-5.7); groove=max(groove,smoothstep(3.5,7.7,dot(q,q)*1.6)*smoothstep(3.4,4.2,t)*(1.-smoothstep(7.2,8.,t))); }
      c=metal(n,V,vW,mix(GOLD,vec3(1.,.80,.47),smoothstep(0.,2.,t)*(1.-smoothstep(2.,3.,t))),mix(.18,.36,wear)); c*=mix(1.,.16,groove)*mix(1.,.55,smoothstep(9.,FR,t)); c+=vec3(.05,.09,.07)*smoothstep(.62,.8,wear)*groove; c*=1.+.35*uHot; }
    else { float di=t-FR, m=uB.y; vec2 q=vP/uB.x; float key=.5+.5*dot(normalize(vec3(uKey.xy-vW.xy,260.)),vec3(0,0,1)); float ao=mix(.22,1.,smoothstep(0.,6.5,di))*mix(.5,1.,smoothstep(-.5,3.,di+3.*(1.-G.y*step(di,9.)))); float gx,gy;
      if(m>4.5&&m<5.5){ // 두드려 편 금판: 가는 빛살 새김 + 둥글게 부푼 면
        float g0=guil(q*.8); gx=guil(q*.8+vec2(.4,0.))-g0, gy=guil(q*.8+vec2(0.,.4))-g0; float hm=fbm(q*.22+uD.x), bs=vnoise(q*vec2(.09,4.))-.5; vec3 n=normalize(Q*vec3(-vec2(gx,gy)*.10+G*exp(-di/3.5)*-.55+vP/uA.xy*vec2(.10,.34)+vec2(hm-.5,bs*.55)*.22,1.));
        c=metal(n,V,vW,mix(vec3(.96,.55,.17),vec3(1.,.76,.38),smoothstep(-.9,.9,vP.y/uA.y)),.40)*(.50+.3*uHot); c+=vec3(.80,.40,.085)*(.17+.10*vP.y/uA.y); c*=mix(.5,1.,ao); }
      else if(m<.5||(m>3.5&&m<4.5)){ // 칠보: 물결을 새긴 은판 위의 투명 유리
        float g0=guil(q); gx=guil(q+vec2(.4,0.))-g0, gy=guil(q+vec2(0.,.4))-g0; vec3 n=normalize(Q*vec3(-vec2(gx,gy)*.36,1.)); float dep=smoothstep(0.,15.,di); vec3 b=metal(n,V,vW,vec3(.95,.93,1.),.30);
        float cg=exp(-dot(vP/uA.xy*vec2(1.1,1.0),vP/uA.xy*vec2(1.1,1.0))*1.5); c=b*mix(uTint*.10,uTint,dep)*(.34+1.15*cg)*(1.+.9*uHot)+uTint*uHotC*cg*(.10+.42*uHot); c*=ao;
        vec3 cn=normalize(Q*vec3(G*exp(-di/4.2)*.95+vP/uA.xy*.10,1.)); float F=.05+.95*pow(1.-max(dot(cn,V),0.),5.); c+=hall(reflect(-V,cn),.05)*F*1.25; c+=uTint*1.6*exp(-pow((di-1.4)/1.5,2.))*smoothstep(.2,-1.,G.y)*1.1; }
      else if(m<1.5||m>5.5){ float nt=step(6.5,m), wm=step(5.5,m)-nt; // 흑요석: 보랏빛(1) 또는 금빛(6) 결 + 음각 다마스크. 7 = 넓은 판에 쓰는 어두운 밤색
        float n1=fbm(q*.045+uD.x*3.1), v=pow(1.-abs(2.*fbm(q*.030+uD.x*5.7+n1*.8)-1.),16.); c=mix(mix(vec3(.0035,.0026,.0085),vec3(.0150,.0100,.0310),n1*n1*1.6),mix(vec3(.012,.0052,.0014),vec3(.060,.027,.0055),n1*n1*1.6),wm);
        vec2 k=vec2(q.x+q.y,q.x-q.y)/27.; vec2 f=abs(fract(k)-.5); float st=pow(f.x*2.,.62)+pow(f.y*2.,.62), dm=smoothstep(1.02,.90,st)*(1.-smoothstep(.36,.28,st))+smoothstep(.018,.0,min(.5-f.x,.5-f.y))*.6; dm*=1.-.72*nt;
        vec3 n=normalize(Q*vec3(vP/uA.xy*vec2(.05,.12)+(n1-.5)*.10,1.)); vec3 r=hall(reflect(-V,n),mix(.10,.30,dm)); c+=r*(.026+.020*dm); vec3 L=normalize(uKey-vW); c+=mix(vec3(.55,.46,.85),vec3(1.,.62,.22)*2.6,wm)*(mix(.008,.024,dm)*max(dot(n,L),0.)); c+=mix(vec3(.26,.12,.62),vec3(1.,.50,.12),wm)*v*.07;
        c+=mix(vec3(.30,.16,.75)*(.09+.55*uHot),vec3(1.,.46,.09)*(.30+.55*uHot),wm)*exp(-(vP.y+uA.y)/(uA.y*.55))*(1.-.78*nt); c*=ao; c+=vec3(1.,.8,.5)*.05*exp(-di*1.1)*smoothstep(0.,-1.,G.y); }
      else if(m<2.5){ // 양피지
        float fb=fbm(q*vec2(.22,.75)+uD.x), bl=fbm(q*.035+4.+uD.x), sp=smoothstep(.80,.86,vnoise(q*.8)); float bump=fb*.9+.35*vnoise(q*1.9); vec3 n=normalize(vec3(-dFdx(bump),-dFdy(bump),.55)); c=mix(vec3(.50,.35,.17),vec3(.80,.665,.42),smoothstep(.25,.75,bl)*.7+.3*fb); c*=1.-.20*sp;
        float burn=smoothstep(-2.,17.,di+15.*(fbm(q*.10+2.)-.55)); c=mix(vec3(.17,.075,.022),c,burn); vec3 L=normalize(uKey-vW); c*=.34+.92*max(dot(normalize(Q*n),L),0.); c*=ao; }
      else { // 성소: 깊숙한 어둠 속 마법진 (보는 각도에 따라 안쪽이 밀려 보인다)
        vec3 Vl=transpose(Q)*V; vec2 p2=vP-Vl.xy/max(Vl.z,.2)*26., z=p2/uD.y; float r=length(z), an=atan(z.y,z.x); float fog=fbm(z*2.6+vec2(uTime*.05,-uTime*.09)+fbm(z*3.1-uTime*.04)); c=uTint*(.020+.85*exp(-r*r*2.4)*(.35+1.1*fog*fog*1.6)); c+=uTint*pow(vnoise(vec2(an*7.,uTime*.25)),4.)*exp(-r*1.3)*1.4;
        float l=runes(z,1.1/uD.y); c+=(uHotC*.85+uTint*.5)*l*(.55+.25*sin(uTime*1.7+r*7.))*(1.+uHot*2.); c+=uHotC*uTint*exp(-abs(r-.9)*9.)*.30; c*=mix(.10,1.,smoothstep(0.,16.,di))*mix(.45,1.,smoothstep(-1.,8.,di+9.*(1.-max(G.y,0.)*step(di,14.)))); c*=1.-.5*smoothstep(.95,1.5,r); }
    }
    c=tone(c); }
  float sh=uD.z*exp(-max(box(vP-vec2(0.,-5.*uB.x)),0.)/(6.5*uB.x)); sh=max(sh,uD.z*.9*exp(-max(d,0.)/(1.6*uB.x))); float gl=uC.w>0.?exp(-max(d,0.)/uC.w):0.; o=vec4(c*a+uC.rgb*gl*(1.-a)*(1.+1.2*uHot),a+sh*(1.-a))*uAlpha; }
)";

/** 더하는 빛. uA.x: 0 상자 빛, 1 뒤쪽 빛살, 2 충격 고리, 3 네 갈래 섬광, 4 불티 / uA.yzw = 모양 값 */
static const char FG_GLOW[] = NOISE_FN FG_COMMON R"(
void main(){ vec2 u=vUv*2.-1.; float r=length(u); vec3 c=vec3(0.); int m=int(uA.x+.5);
  if(m==0){ vec2 q=abs(vP)-uA.yz; float d=length(max(q,0.))+min(max(q.x,q.y),0.); float e=max(1.-max(abs(u.x),abs(u.y)),0.); c=uTint*(exp(-max(d,0.)/uA.w)*.75+exp(-max(d,0.)/(uA.w*.28))*.55)*smoothstep(0.,.25,e); }
  else if(m==1){ float a=atan(u.y,u.x); float s=pow(vnoise(vec2(a*5.+40.,uTime*.22)),2.4)*1.6+pow(vnoise(vec2(a*13.+90.,-uTime*.31)),4.)*1.5; float k=smoothstep(1.,.12,r); c=(uTint*s*k*k*.85+uTint*exp(-r*r*4.)*.16); }
  else if(m==2){ float R=mix(.12,.94,uA.y), w=mix(.10,.02,uA.y); float n=.6+.8*vnoise(vec2(atan(u.y,u.x)*9.,3.)); c=(uHotC*exp(-pow((r-R)/w,2.))+uTint*exp(-max(R-r,0.)/.12)*step(r,R)*.35)*n*pow(1.-uA.y,1.4)*1.8; }
  else if(m==3){ vec2 q=mat2(uA.y,-uA.z,uA.z,uA.y)*u; vec2 a=abs(q)+.004; float s=exp(-r*r*46.)*1.3+.020*(1./(a.x*22.+a.y*1.4+.05)-.05)*smoothstep(1.,.0,a.y)+.020*(1./(a.y*22.+a.x*1.4+.05)-.05)*smoothstep(1.,.0,a.x); c=(uTint*.7+uHotC*.6)*max(s,0.)*smoothstep(1.,.5,r); }
  else { float s=exp(-r*r*9.)*.9+exp(-r*r*70.)*1.5; c=mix(uTint,uHotC,exp(-r*r*20.))*s*smoothstep(1.,.6,r); }
  o=vec4(clamp(c,0.,3.)*uAlpha,0.); }
)";

/** 화면을 가로지르는 띠: 흐르는 기운 + 위아래 금 난간. uA = 반너비, 반높이, 열림, 단위 */
static const char FG_BAND[] = NOISE_FN FG_COMMON R"(
void main(){ float H=uA.y*max(uA.z,.001), y=vP.y, d=abs(y)-H; float x=vP.x/uA.x, end=smoothstep(1.,.55,abs(x)); vec2 q=vec2(vP.x*.0042-uTime*.55,y*.013); float f=fbm(q+vec2(fbm(q*1.7+uTime*.2)*1.1,0.)), f2=fbm(q*vec2(2.6,5.)+vec2(-uTime*1.1,7.)); float v=y/H;
  vec3 c=uTint*(.018+.62*pow(f,2.8)*(1.-.55*v*v)); c+=uHotC*uTint*pow(f2,5.)*1.6*(1.-v*v); c+=uTint*exp(-(1.-abs(v))*7.)*.42; float st=vnoise(vec2(vP.x*.012-uTime*7.,floor(y*.35)*3.7)); c+=mix(uTint,uHotC,.55)*pow(st,10.)*.55*(1.-v*v); c*=.35+.65*smoothstep(0.,.35,1.-abs(v));
  float u=uA.w, t=-d/u, a=.86; vec3 V=normalize(uEye-vW);
  if(t<7.){ float s=sign(y), q1=(t-2.2)/2.2, hh=abs(q1)<1.?-q1/sqrt(max(1.-q1*q1,.05)):0.; float P=9.*u; vec2 b=vec2((fract(vP.x/P)-.5)*9.,t-5.4); float pr=1.-dot(b,b)/2.4; vec3 n=normalize(vec3(0.,s*hh*-.8,1.)); if(pr>0.) n=normalize(vec3(b.x,-s*b.y,1.6)); vec3 g=metal(n,V,vW,GOLD,.24); float on=max(step(abs(q1),1.),step(0.,pr)); c=mix(c*.35,g,on); a=1.; }
  float fw=max(fwidth(y),.3)*.6, e=1.-smoothstep(-fw,fw,d); c=tone(c); float gl=exp(-max(d,0.)/26.)*.30*uA.z; o=vec4(c*e*a*end+uTint*gl*(1.-e)*end,e*a*end)*uAlpha; }
)";

/** SHADOWS 로고의 금속: 시작 로고(FG_INTRO)와 홈 / 게임 위쪽의 로고(FG_LOGO)가 함께 쓴다. logo(p) = 그 자리의 돋을새김 자료 */
#define LOGO_FN R"(
/** 광낸 금에 비치는 것: 거의 검은 방에 조명 띠 몇 줄과 지평선. 어둠과 빛의 차이가 커야 금속으로 보인다. ro = 거칠기, a = 방이 도는 각 */
vec3 studio(vec3 R,float ro,float a){
  float c=cos(a),s=sin(a),e=.018+ro*.30; R=vec3(c*R.x+s*R.z,R.y,c*R.z-s*R.x);
  vec3 k=vec3(.012,.007,.010)+vec3(.10,.075,.13)*smoothstep(.1,1.,R.y);
  k+=vec3(1.45,1.12,.78)*smoothstep(-e,e,R.y-.04)*exp(-max(R.y-.04,0.)*4.2)*1.15;                       // 지평선 위의 밝은 띠
  k+=vec3(.62,.25,.07)*smoothstep(e,-e,R.y-.02)*exp(min(R.y,0.)*3.4)*.55;                                // 아래는 촛불이 물든 바닥
  float u=R.x*.94+R.y*.34, v=R.x*.90-R.y*.44;
  k+=vec3(1.50,1.32,1.05)*(smoothstep(.30-e,.30+e,u)*smoothstep(.50+e,.50-e,u))*4.6/(1.+ro*3.);          // 오른쪽 큰 조명
  k+=vec3(1.25,1.12,1.02)*(smoothstep(-.66-e,-.66+e,v)*smoothstep(-.55+e,-.55-e,v))*3.4/(1.+ro*3.);      // 왼쪽 가는 조명
  k+=vec3(.16,.12,.62)*smoothstep(-.80,-1.,u)*.55+vec3(1.30,.42,.10)*smoothstep(.80,1.,u)*1.1;          // 양옆: 보랏빛 / 주황빛 안개
  return k; }
/** 모서리에서 터지는 네 갈래 반짝임 */
float glint(vec2 q,float r){ q=abs(q)/r; return exp(-q.x*26.-q.y*2.6)+exp(-q.y*26.-q.x*2.6)+.9*exp(-dot(q,q)*34.); }
const vec2 GLINTS[6]=vec2[6](vec2(-.772,.405),vec2(-.318,.44),vec2(-.10,.405),vec2(.215,.43),vec2(.700,.41),vec2(.845,.385)); // 반짝이는 자리 (로고 반크기 기준)
/** 글자 한 점의 금. p = 화면 자리(솔질 결), lp = 로고 안 자리, turn = 비치는 방이 도는 각, flash = 타격의 번쩍임, s = 시작 로고 크기에 대한 배율(작게 그려도 모서리와 결의 비율이 같게). g = 고른 기울기(밖에서도 쓴다) */
vec3 gilt(vec2 p,vec2 lp,vec4 t,float sd,float turn,float flash,float s,out vec2 g){ float stroke=539./s/2.745;
  // 단면을 둥글게 깎아(가장자리는 가파르고 등줄기는 완만하게) 한 획 안에서도 비치는 것이 흐른다
  float wear=fbm(p*.16*s), sc=vnoise(p*s*vec2(.22,2.6))-.5, x=clamp(sd/(stroke*.0755),0.,1.); g=t.gb*.6; float gw=.6; p*=s; sd*=s;
  for(int i=0;i<12;i++){ float a=float(i)*2.3999632, r=uA.x*.0023*sqrt(float(i)+1.); vec2 b=r*vec2(cos(a),sin(a)); vec4 k=logo(p/s+b); float w=smoothstep(-.5,1.5,k.r/uA.z); g+=k.gb*w; gw+=w; } // 기울기 자료의 계단을 고른다
  g/=gw; float gm=length(g); g=g/max(gm,1e-3)*min(gm*1.2,1.)*mix(1.75,.40,sqrt(x));
  vec2 dent=vec2(vnoise(p*.030+3.1),vnoise(p*.030+9.7))-.5; vec3 N=normalize(vec3(-g+dent*.26+vec2(sc*.030,(wear-.5)*.035),1.)); // 두들겨 편 듯한 완만한 물결 + 솔질 결
  vec3 V=normalize(vec3(-lp.x/uA.x*.42,-lp.y/uA.y*.30,1.)), R=reflect(-V,N); float ro=mix(.07,.17,smoothstep(.35,.75,wear)), nv=max(dot(N,V),0.);
  vec3 f0=vec3(1.,.655,.255), F=f0+(1.-f0)*pow(1.-nv,5.)*.7, e=studio(R,ro,turn+lp.x/uA.x*.38);
  vec3 m=e*F; m=mix(m,m*f0*1.25,smoothstep(.9,.15,dot(e,vec3(.33)))); // 어두운 반사일수록 금끼리 되비쳐 짙은 호박색이 된다
  vec3 K=normalize(uKey-vW); m+=f0*vec3(1.2,1.05,.88)*max(dot(N,K),0.)*(.05+min(ggx(max(dot(N,normalize(K+V)),0.),max(ro*ro,.012))*.10,5.));
  float sw=(lp.x+lp.y*.55)/uA.x-uSweep, face=.30+1.1*pow(max(dot(N,vec3(-.36,.48,.80)),0.),4.); m+=vec3(1.45,1.20,.82)*(exp(-sw*sw*900.)*4.2+exp(-sw*sw*60.)*.55)*face*(1.+sc*.8); // 훑고 가는 빛
  m*=mix(.30,1.,smoothstep(.2,2.4,sd)); m+=vec3(1.3,1.0,.62)*smoothstep(1.3,.5,abs(sd-1.5))*max(N.y*.9+.25,0.)*.55; // 바깥 모서리의 가는 빛줄
  return m+GOLD*flash*1.5*(.25+max(N.y,0.)+face*.5); }
)"

/** 시작 로고: 화면 전체를 한 장으로 그린다. 글자 뒤의 빛이 글자 사이로 새어 나오고(빛살), 타격 뒤에는 앞빛이 금속을 드러낸다.
 *  uTex = 로고 돋을새김 / uA = 로고 반너비, 반높이, 자료 배율, 세로 위치 / uB = 뒤빛, 앞빛, 번쩍임, 부제 열림 / uC = 뒤빛 x, y, 확대, 전체 밝기 / uD = 타격 뒤 시간, 부제 경계(아래에서 0~1), 흔들림, 등불 감쇠 */
static const char FG_INTRO[] = NOISE_FN FG_COMMON R"(
uniform vec2 uHalf;
vec4 logo(vec2 p){ return textureLod(uTex,(p-vec2(0.,uA.w))/(uC.z*uA.xy)*.5+.5,0.); } // 그림 밖은 가장자리(글자 없음)가 이어진다
float occ(vec2 p){ vec2 q=(p-vec2(0.,uA.w))/(uC.z*uA.xy)*.5+.5; return clamp(textureLod(uTex,q,0.).r*.33+.5,0.,1.)*mix(uB.w,1.,step(uD.y,q.y)); }
float motes(vec2 p,float s,float sp){ p=p/s+vec2(uTime*sp*.35,-uTime*sp); vec2 id=floor(p), f=fract(p)-.5; float h=hash12(id), h2=hash12(id+7.7); vec2 q=f-vec2(h-.5,h2-.5)*.6-.08*vec2(sin(uTime+h*20.),cos(uTime*.8+h2*20.)); return step(.80,h2)*exp(-dot(q,q)*mix(500.,2200.,h))*(.55+.45*sin(uTime*2.+h*30.)); }
)" LOGO_FN R"(
void main(){
  vec2 p=vP, L=uC.xy; float W=uHalf.x, H=uHalf.y; vec2 d=L-p; float R=W*mix(.17,.24,uB.y);
  float j=hash12(gl_FragCoord.xy+vec2(fract(uTime*7.3)*91.,fract(uTime*3.1)*37.)), ray=0., wt=0.;
  for(int i=0;i<30;i++){ float u=(float(i)+j)/30., w=1.-.55*u; vec2 q=p+d*u*.96; ray+=(1.-occ(q))*exp(-length((q-L)*vec2(1.,1.35))/R)*w; wt+=w; }
  ray/=wt; float near=exp(-length(d*vec2(1.,1.5))/R), fog=fbm(p*.0042+vec2(uTime*.10,-uTime*.05)+.9*fbm(p*.0065-uTime*.06)), fg2=fbm(p*.011+vec2(-uTime*.16,uTime*.07));
  vec3 cold=vec3(.22,.085,1.0), warm=vec3(1.1,.40,.10), hue=mix(cold,mix(cold,warm,smoothstep(.05,.75,p.x/W+.35*(fog-.4))),uB.y*.8);
  float vol=ray*(.16+2.3*fog*fog*fog+.22*fg2*fg2); vec3 c=hue*vol*uB.x*1.15+vec3(.62,.50,1.15)*pow(ray,2.6)*uB.x*1.7*(1.-.62*uB.y);
  c+=mix(cold,warm,.35)*pow(fog,3.)*uB.y*.045*smoothstep(1.1,.0,length(p/vec2(W,H)));
  float ring=length(p*vec2(1.,1.25))/W-uD.x*1.25; c+=mix(cold,vec3(1.2,.8,.5),.5)*exp(-ring*ring*260.)*exp(-uD.x*3.2)*step(.001,uD.x)*(.1+fog)*.30; // 타격 고리
  c+=(motes(p,95.,.32)+motes(p+313.,61.,.21)*.7)*(hue*.8+.16)*(.03+1.5*ray+.06*uB.y);
  vec4 t=logo(p); float sd=t.r/uA.z, fw=max(fwidth(sd),1e-4)*.62, sub=step((p.y-uA.w)/(uC.z*uA.y)*.5+.5,uD.y);
  float show=mix(1.,smoothstep(0.,.10,uB.w*1.08-abs(p.x)/(uA.x*uC.z)),sub), cov=smoothstep(-fw,fw,sd)*show;
  c*=1.-.72*exp(-max(-sd,0.)/7.)*uB.y*show; // 글자 둘레의 그늘
  if(cov>.001){
    vec2 lp=(p-vec2(0.,uA.w))/uC.z, g; vec3 m=gilt(p,lp,t,sd,-.62+uD.x*.30,uB.z,1.,g);
    float on=clamp(uB.y*1.9-abs(p.x)/W*1.1,0.,1.); on=on*on*(3.-2.*on);
    vec3 B=normalize(vec3(d,-W*.10)); float edge=pow(max(dot(normalize(vec3(-g*1.8,.18)),B),0.),1.6)*near; // 뒤에서 넘어온 테두리 빛
    vec3 s=vec3(.0025,.0016,.006)+(hue*3.2+.5)*edge*uB.x*(1.-.88*uB.y); c=mix(c,s+m*on,cov); }
  // 빛이 지나는 순간 글자 모서리가 반짝인다 (자리는 로고 반크기 기준)
  if(uB.y>0.){ vec2 lp=(p-vec2(0.,uA.w))/uC.z;
    for(int i=0;i<6;i++){ vec2 a=GLINTS[i]*uA.xy; float q=(a.x+a.y*.55)/uA.x-uSweep, k=exp(-q*q*130.)+.55*exp(-uD.x*4.5)*step(.001,uD.x); if(k>.004) c+=vec3(1.5,1.22,.80)*glint(lp-a,uA.x*(.10+.05*fract(float(i)*.618))*(.5+.5*k))*k*1.7; } }
  float fl=exp(-abs(p.y-uA.w)/(H*.016))*exp(-abs(p.x)/(W*.42)); c+=vec3(1.,.80,.55)*uB.z*(fl*1.3+exp(-length(p/vec2(W,H*1.2))*5.5)*.42);
  c*=smoothstep(1.30,.25,length(p/vec2(W,H))); o=vec4(max(tone(max(c,0.)*uC.w)*smoothstep(0.,.08,uC.w)+(j-.5)*.014,0.),1.)*uAlpha; }
)";

/** 로고 조각: 홈과 게임 위쪽의 SHADOWS. 금속은 시작 로고와 같다. uA = 반너비, 반높이, 자료 배율, 그림자 / uB = 방이 도는 각, 반짝임 세기, 그림자 번짐, 그림자 내림 / uC = 바깥 빛 rgb, 반경 */
static const char FG_LOGO[] = NOISE_FN FG_COMMON R"(
vec4 logo(vec2 p){ return textureLod(uTex,p/uA.xy*.5+.5,0.); }
)" LOGO_FN R"(
void main(){ vec2 p=vP; vec4 t=logo(p); float sd=t.r/uA.z, fw=max(fwidth(sd),1e-4)*.62, cov=smoothstep(-fw,fw,sd); vec3 c=vec3(0.); vec2 g;
  if(cov>.001) c=tone(gilt(p,p,t,sd,uB.x+.10*sin(uTime*.23),0.,uD.x,g)*uD.y+GOLD*.04*uHot);
  float d=max(-sd,0.), sh=uA.w*max(smoothstep(-uB.z,uB.z*.35,logo(p+vec2(-uB.w*.25,uB.w)).r/uA.z),.94*exp(-pow(d/2.6,2.))); sh=max(sh,uA.w*.62*exp(-d/uB.z*1.2)); // 글자 바로 둘레는 어둡게 눌러 어떤 배경에서도 또렷하다
  float gl=uC.w>0.?exp(-d/uC.w):0.; vec3 a=uC.rgb*gl*(1.-cov);
  if(uB.y>0.) for(int i=0;i<6;i++){ vec2 q=GLINTS[i]*uA.xy; float z=(q.x+q.y*.55)/uA.x-uSweep, k=exp(-z*z*130.); if(k>.004) a+=vec3(1.5,1.22,.80)*glint(p-q,uA.x*(.08+.04*fract(float(i)*.618))*(.5+.5*k))*k*uB.y; }
  vec2 e=1.-abs(p)/uA.xy; float ed=smoothstep(0.,.10,e.x)*smoothstep(0.,.14,e.y); o=vec4((c*cov+a)*ed,(cov+sh*(1.-cov))*ed)*uAlpha; }
)";

/** 동전: 광선을 원기둥에 쏘아 앞/뒤/톱니 옆면을 그린다. uRot[i] = 회전 + (x, y, _, 반지름), 여러 자세를 평균 내 번짐을 만든다.
 *  uTex / uTex2 = 앞뒤 돋을새김, uTint / uHotC = 앞뒤 칠보 색, uA = 자세 수, 두께, 화면 px, 빛남 */
static const char FG_COIN[] = NOISE_FN FG_COMMON R"(
uniform mat4 uRot[8]; uniform sampler2D uTex2;
vec3 cap(vec2 p,float fz,mat3 R,vec3 V,vec3 P,float lod){
  float r=length(p); vec2 uv=vec2(p.x,p.y*fz)*.5+.5; vec4 t=fz>0.?textureLod(uTex,uv,0.):textureLod(uTex2,uv,0.); float k=1.9; vec2 e=p/max(r,1e-3); float sz=float(textureSize(uTex,0).x)*.5; float sd=t.r/sz;
  float wear=fbm(p*7.+fz*5.), sc=vnoise(p*vec2(9.,70.))+vnoise(p.yx*vec2(11.,90.))-1.; vec2 g=vec2(t.g,t.b*fz)*k; float slope=0.; // 테두리: 둥근 턱 + 구슬 고리
  float q=(r-.915)/.075; if(abs(q)<1.) slope=-q*1.25; float bd=(r-.795)/.026; float an=atan(p.y,p.x), kk=an/(2.*PI)*72.; vec2 bq=vec2((fract(kk)-.5)/72.*2.*PI*r,r-.795)/.026; bool pearl=dot(bq,bq)<1.;
  vec3 n=vec3(-g-e*slope*-1.,1.); if(pearl){ vec2 et=vec2(-e.y,e.x); n=vec3((et*bq.x+e*bq.y)*1.3,1.); }
  n.xy+=sc*.045+(wear-.5)*.13; vec3 N=normalize(R*normalize(vec3(n.xy,n.z*fz))); float cov=smoothstep(-.004,.004,sd);
  float field=step(r,.765)*(1.-cov); vec3 c;
  float ground=smoothstep(.83,.80,r)*step(.765,r)*(pearl?0.:1.);
  if(field>.02){ // 빛살을 새긴 은판 위의 칠보
    vec3 col=fz>0.?uTint:uHotC; float a=an*36., rr=r*46.; vec2 gn=vec2(cos(a+1.6*sin(rr*.4)),.55*sin(rr))*.17; vec2 et=vec2(-e.y,e.x); vec3 nn=normalize(R*normalize(vec3(et*gn.x+e*gn.y,fz))); vec3 b=metal(nn,V,P,vec3(.95),.27); c=b*col*1.55+col*.045; c*=mix(.35,1.,smoothstep(0.,.05,-sd))*mix(.4,1.,smoothstep(.765,.70,r));
    vec3 cn=normalize(R*normalize(vec3(e*pow(r/.765,6.)*.55,fz))); float F=.045+.955*pow(1.-max(dot(cn,V),0.),5.); c+=hall(reflect(-V,cn),.04)*F*1.5; c=mix(c,metal(N,V,P,GOLD,.24),cov*step(r,.765)); }
  else c=metal(N,V,P,mix(GOLD,vec3(1.,.80,.47),smoothstep(.45,.75,wear)*.6),mix(.17,.34,wear));
  c*=mix(1.,.28,ground); c*=mix(.5,1.,smoothstep(.0,.03,abs(r-.845))); return c; }
void main(){ vec3 sum=vec3(0.); float al=0.; int n=int(uA.x+.5); float h=uA.y;
  for(int i=0;i<n;i++){ mat3 R=mat3(uRot[i]); vec4 w=uRot[i][3]; vec2 j=vec2(fract(float(i)*.618+.31),fract(float(i)*.382+.17))-.5; vec2 px=vP+j*uA.z; vec3 rd=normalize(vec3(px,0.)-uEye), C=vec3(w.xy,0.), ro=transpose(R)*(uEye-C)/w.w, d=transpose(R)*rd;
    float best=1e9; vec3 c=vec3(0.); bool hit=false; float fz=d.z<0.?1.:-1.; float t=(h*fz-ro.z)/d.z; vec2 p=ro.xy+d.xy*t;
    if(t>0.&&dot(p,p)<.985*.985){ hit=true; c=cap(p,fz,R,-rd,C+R*(ro+d*t)*w.w,0.); }
    else { // 톱니 옆면 (모서리는 살짝 둥글다)
      float a=dot(d.xy,d.xy), b=dot(ro.xy,d.xy), cc=dot(ro.xy,ro.xy)-1., D=b*b-a*cc; if(D>0.&&a>1e-6){ float s=(-b-sqrt(D))/a; float z=ro.z+d.z*s; if(s>0.&&abs(z)<h){ hit=true; vec2 e=ro.xy+d.xy*s; float an=atan(e.y,e.x), k=an/(2.*PI)*132., f=(fract(k)-.5)*2.; float zz=z/h, body=smoothstep(.93,.80,abs(zz)); vec2 et=vec2(-e.y,e.x); vec3 nn=normalize(vec3(e+et*f*.95*body,sign(zz)*pow(abs(zz),8.)*1.6)); c=metal(normalize(R*nn),-rd,C+R*(ro+d*s)*w.w,GOLD,.26)*mix(1.,.30,body*smoothstep(.55,1.,abs(f))); } } }
    if(hit){ sum+=c; al+=1.; } }
  if(al<.5){ o=vec4(0.); return; } vec3 c=tone(sum/al*(1.+uA.w)); float a=al/float(n); o=vec4(c*a,a)*uAlpha; }
)";

/** 유리 구슬. uType = 종류, uTint / uHotC = 색, uTex = 문양 거리장(r, 상자 반쪽 = 1), uA = 걸음 수, 흔들기, 공의 음영(0..1), 옥타브 / uB = 화면 어긋남 xy */
static const char FG_ORB[] = NOISE_FN FG_COMMON R"(
uniform int uType; uniform vec2 uHalf; const float G=.922;
float h13(vec3 p){ p=fract(p*.1031); p+=dot(p,p.zyx+31.32); return fract((p.x+p.y)*p.z); }
float n3(vec3 p){ vec3 i=floor(p),f=fract(p); f=f*f*(3.-2.*f); vec2 e=vec2(0,1);
  return mix(mix(mix(h13(i),h13(i+e.yxx),f.x),mix(h13(i+e.xyx),h13(i+e.yyx),f.x),f.y),mix(mix(h13(i+e.xxy),h13(i+e.yxy),f.x),mix(h13(i+e.xyy),h13(i+e.yyy),f.x),f.y),f.z); }
const mat3 M3=mat3(0.,.8,.6,-.8,.36,-.48,-.6,-.48,.64);
float fb3(vec3 p){ float s=0.,a=.5,w=0.; int n=int(uA.w); for(int i=0;i<n;i++){ s+=a*n3(p); w+=a; p=M3*p*2.03+7.7; a*=.5; } return s/w; }
float ridge(vec3 p){ float s=0.,a=.6; int n=int(uA.w)-1; for(int i=0;i<n;i++){ float v=1.-abs(2.*n3(p)-1.); s+=a*v*v; p=M3*p*2.1+3.1; a*=.45; } return s; }
mat2 rot(float a){ float c=cos(a),s=sin(a); return mat2(c,-s,s,c); }
float spark(vec3 p,float th){ vec3 i=floor(p),f=fract(p)-.5; vec3 k=(vec3(h13(i+1.7),h13(i+9.1),h13(i+23.5))-.5)*.62; float d=length(f-k); return step(th,h13(i+5.3))*smoothstep(.17,.02,d)*(.5+.5*sin(uTime*2.+h13(i)*40.)); }
vec2 voro(vec3 p){ vec3 i=floor(p),f=p-i; float d1=9.,d2=9.,id=0.; for(int z=-1;z<=1;z++)for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){ vec3 g=vec3(x,y,z),c=i+g; vec3 r=g+vec3(h13(c),h13(c+17.),h13(c+41.))-f; float d=dot(r,r); if(d<d1){ d2=d1; d1=d; id=h13(c+7.); } else if(d<d2) d2=d; } return vec2(sqrt(d2)-sqrt(d1),id); }
float hexEdge(vec2 p){ vec2 s=vec2(1.,1.7320508); vec4 h=floor(vec4(p,p-vec2(.5,.8660254))/s.xyxy)+.5; vec4 k=vec4(p-h.xy*s,p-(h.zw+.5)*s); vec2 q=abs(dot(k.xy,k.xy)<dot(k.zw,k.zw)?k.xy:k.zw); return .5-max(q.x,dot(q,vec2(.5,.8660254))); }
float gs(float d,float w){ return exp(-d*d/(w*w)); }
/** 유리 속의 기운: rgb = 빛, a = 짙기 */
vec4 vol(vec3 q){
  float T=uTime, r=length(q), rr=length(q.xy), an=atan(q.y,q.x), d; vec3 c, w=q+.35*(vec3(n3(q*2.3+4.),n3(q*2.3+19.),n3(q*2.3+37.))-.5);
  float hz=fb3(w*2.4+float(uType)*5.3+vec3(0.,-T*.10,T*.07)), edge=smoothstep(1.02,.55,r);
  c=uTint*(.05+1.35*pow(smoothstep(.40,.80,hz),1.6))*1.15; d=.55+1.3*hz;
  if(uType==0){ float k=rr+.015*(n3(q*9.)-.5); float rg=gs(fract(k*5.2-T*.35)-.5,.09)*smoothstep(.1,.45,rr); float ray=pow(n3(vec3(an*9.,2.,q.z*2.)),3.); c+=uHotC*rg*gs(q.z+.32,.10)*8.*(.35+ray*2.6); float sw=fract(an/(2.*PI)-T*.12); c+=uHotC*pow(sw,7.)*gs(q.z+.3,.16)*rr*4.; c+=uTint*gs(rr,.35)*.7; }
  else if(uType==1){ float y=q.y+.05*sin(q.x*5.+q.z*4.+T); float sh=gs(fract(y*4.6+.5)-.5,.07); c+=uHotC*sh*(.15+1.9*pow(n3(vec3(q.x*3.-T*1.2,y*4.,q.z*5.)),2.))*2.3; c+=uHotC*gs(q.y-.62*sin(T*.9+4.4),.018)*5.; c+=uHotC*spark(q*7.,.80)*7.; }
  else if(uType==2){ float e=hexEdge(q.xy*3.1+vec2(.5,0.)), ly=gs(q.z+.36,.07)+.45*gs(q.z+.68,.06); float on=h13(vec3(floor(q.xy*2.6),floor(T*.6))); c+=uHotC*exp(-e*22.)*ly*10.*(.35+1.1*on); c+=uHotC*uTint*pow(hz,4.)*3.; c+=uHotC*spark(q*6.,.86)*5.; }
  else if(uType==3){ float k=length(q-vec3(-.52,0.,-.25)), wv=pow(.5+.5*cos(k*19.-T*3.),7.)*exp(-k*.75); c+=uHotC*wv*2.9*edge; float hn=ridge(w*1.7+3.); c+=uTint*hn*hn*1.3; c+=uHotC*spark(q*7.,.76)*7.; }
  else if(uType==4){ vec2 o1=rot(T*.25)*vec2(.43,0.); float a=length(w-vec3(-o1.x,-o1.y,-.2)), b=length(w-vec3(o1.x,o1.y,-.2)); c+=vec3(.18,.42,1.)*gs(a,.25)*3.6*(.3+hz)+vec3(.98,.66,.24)*gs(b,.25)*2.6*(.3+hz); c+=uHotC*gs(length(cross(w-vec3(0.,0.,-.2),normalize(vec3(o1,0.)))),.045)*gs(length(w),.42)*2.8; c+=uHotC*spark(q*8.,.78)*8.; }
  else if(uType==5){ float n=1.-abs(2.*fb3(w*1.9+2.+T*.05)-1.), n2=1.-abs(2.*fb3(w*3.6+8.-T*.08)-1.); float fl=.55+.45*sin(T*9.+hz*20.); c+=uHotC*(pow(n,30.)*8.+pow(n2,38.)*4.*fl)*edge; }
  else if(uType==6){ float f=pow(n3(vec3(an*12.,rr*2.6,3.)),2.)+.5*pow(n3(vec3(an*31.,rr*4.,8.)),2.); float P=.36+.03*sin(T*1.3), ir=smoothstep(P-.06,P+.06,rr)*smoothstep(.86,.62,rr); c+=mix(uTint*2.,uHotC,smoothstep(.62,.36,rr))*f*ir*gs(q.z+.38,.16)*10.; c*=1.-.8*gs(rr,.24); c+=uHotC*gs(rr-.86,.05)*gs(q.z+.2,.2)*.7; }
  else if(uType==7){ float a=an-2.6*log(rr+.08)+q.z*1.2+T*.7; float arm=pow(.5+.5*cos(a*2.),3.), side=.5+.5*cos(a); vec3 k=mix(vec3(.08,.50,1.),vec3(.85,.16,1.),side); c+=k*arm*(.2+2.2*pow(hz,2.))*4.2*gs(q.z+.2,.34)*smoothstep(1.,.5,rr); c+=uHotC*gs(r,.16)*1.8; c+=uHotC*spark(q*8.,.84)*6.; }
  else if(uType==8){ vec3 g=q; g.yz=rot(.95)*g.yz; float gr=length(g.xz), ga=atan(g.z,g.x); float a=ga*2.+4.6*log(gr+.1)-T*1.2; float disk=gs(g.y+.05*sin(ga*3.),.09)*smoothstep(1.,.3,gr); c+=mix(uHotC,uTint*2.4,gr)*disk*(.2+pow(.5+.5*cos(a),2.)*1.9)*(.4+hz)*7.; c+=uHotC*gs(length(g*vec3(1.,1.6,1.)),.14)*8.; c+=vec3(1.)*spark(q*9.,.80)*9.; }
  else if(uType==9){ vec3 u=q/max(r,.01); float sp=ridge(u*2.6+r*.6+2.-T*.25); float f=pow(sp,2.4)*smoothstep(1.02,.25,r+.35*(hz-.5)); c+=mix(uTint*1.2,uHotC,smoothstep(.72,.10,r))*f*5.4; float R=fract(T*.35+.62); c+=uHotC*gs(r-R*1.05,.035)*1.6*(1.-R)*(.4+hz); c+=uHotC*spark(q*8.,.74)*8.; }
  else if(uType==10){ vec3 u=w*2.1+vec3(T*.06,1.3-T*.10,0.); float s=fb3(u), k=smoothstep(.40,.66,s), lt=smoothstep(.12,-.12,fb3(u+vec3(-.21,.27,.21))-s+.03); c=mix(uTint*.10,mix(uTint*.5,uHotC*1.1,lt),k)*1.8; d=.8+5.*k; }
  else if(uType==11){ float n=1.-abs(2.*fb3(w*2.3+11.+T*.06)-1.); c+=uHotC*pow(n,24.)*4.*edge; for(float i=0.;i<3.;i++){ float R=.46+i*.17, s=step(.42,fract((an+T*(i-1.)*.4)/(2.*PI)*(3.+i)+i*.31)); c+=uHotC*gs(rr-R,.016)*gs(q.z+.3-.1*i,.08)*s*8.; } }
  else if(uType==13){ for(float i=0.;i<2.;i++){ float n=9.+i*4., R=.50+.30*i, zz=abs(fract(an*n/(2.*PI)+T*(.10-.20*i))-.5)*2.; float e=rr-R-(.13-.26*i)*(zz-.5); c+=mix(uTint*2.2,uHotC,.45)*(gs(e,.030)*6.5+smoothstep(.12,0.,abs(e))*.7)*gs(q.z+.34-.12*i,.13); } c+=uTint*pow(hz,2.)*2.6*edge; float hn=ridge(w*1.9+5.); c+=uHotC*hn*hn*.75*smoothstep(-.1,.9,-q.y); c+=uHotC*spark(q*7.,.80)*6.; }
  else if(uType==14){ float f=fb3(w*1.3+vec3(T*.05,0.,2.)), s=q.x*3.4+q.y*.9+f*5.+T*.25, fold=pow(.5+.5*sin(s*2.),5.), sh=pow(.5+.5*sin(s*2.+1.2),3.); vec3 g=vec3(1.,.62,.20); c+=(uTint*1.5*sh+mix(uHotC,g,.5+.5*sin(s*.7+1.))*fold*2.1)*gs(q.z+.28,.40)*edge*(.35+1.1*hz); c+=g*spark(q*8.,.78)*8.; c+=uTint*gs(r,.5)*.5; }
  else if(uType==15){ vec2 k=vec2(atan(q.x,-q.z+.0001)*1.9+T*.10,asin(clamp(q.y/max(r,.01),-1.,1.))*1.9); float e=hexEdge(k*2.1), shl=gs(r-.80,.09); float on=pow(.5+.5*sin(T*1.4+h13(vec3(floor(k*2.1),3.))*30.),4.); c+=uHotC*exp(-e*17.)*shl*11.*smoothstep(.15,-.25,q.z)+uTint*shl*(.5+2.2*on)*smoothstep(.15,-.25,q.z); c+=mix(uTint*1.6,uHotC,.4)*gs(r,.30)*2.4*(.5+hz); float ry=pow(n3(vec3(an*6.,1.,T*.3)),4.); c+=uHotC*ry*gs(q.z+.3,.2)*smoothstep(.9,.2,rr)*2.2; c+=vec3(1.)*spark(q*8.,.82)*7.; }
  else if(uType==16){ float y=q.y-.75*abs(q.x)+.05*(hz-.5), k=fract(y*2.3-T*.45); float st=pow(k,5.)*smoothstep(1.,.93,k); c+=mix(uTint*2.4,uHotC,st)*st*gs(q.z+.34,.16)*7.5*smoothstep(1.,.45,rr)*(.35+hz); float hn=ridge(vec3(w.x*2.6,w.y*1.1-T*.5,w.z*2.6)); c+=mix(uTint*1.4,vec3(1.,.42,.10),hn)*hn*hn*1.5*smoothstep(1.,-.6,q.y)*edge; c+=vec3(1.,.70,.32)*spark(vec3(q.x,q.y-T*.12,q.z)*8.,.74)*9.; }
  else { vec2 v=voro(q*2.5+3.7); float pu=.75+.25*sin(T*1.6+v.y*6.); c=vec3(.030,.020,.055)*(1.+2.4*v.y)+uHotC*exp(-v.x*30.)*5.2*pu*smoothstep(-.9,.5,-q.y+.2*hz)+uHotC*exp(-v.x*8.)*.10; d=1.7; c+=uHotC*.35*pow(hz,5.); }
  float lt=.42+.9*smoothstep(-.9,.95,dot(q,normalize(vec3(-.45,.62,.45)))), fr=smoothstep(.10,.30,q.z); c*=mix(1.,.30,fr); d*=mix(1.,.35,fr); // 문양 앞은 맑게
  return vec4(c*lt*edge*.44,d); }
/** 구슬에 비치는 홀 */
vec3 env(vec3 R){ vec3 c=mix(vec3(.012,.008,.03),vec3(.10,.08,.20),R.y*.5+.5); vec3 wn=normalize(vec3(-.74,.70,.10)), wx=normalize(cross(vec3(0,1,0),wn)), wy=cross(wn,wx); float f=dot(R,wn);
  if(f>0.){ vec2 u=vec2(dot(R,wx),dot(R,wy))/f; u/=.78; float x=abs(u.x), arch=.52-pow(x/.34,2.)*.30, in1=smoothstep(.34,.31,x)*smoothstep(-.56,-.53,u.y)*smoothstep(arch,arch-.04,u.y); float bar=smoothstep(.018,.034,x)*smoothstep(.014,.030,abs(u.y+.16))*smoothstep(.014,.030,abs(u.y-.14)); c+=vec3(.92,.95,1.15)*in1*bar*(.75+.45*u.y)*22.; c+=vec3(.5,.45,.9)*exp(-dot(u,u)*3.)*.9; }
  c+=vec3(.55,.60,1.)*smoothstep(.62,.97,dot(R,normalize(vec3(-.10,.97,-.22))))*3.4; c+=vec3(1.5,.68,.22)*(pow(max(dot(R,normalize(vec3(.80,-.52,.30))),0.),220.)*18.+pow(max(dot(R,normalize(vec3(.90,-.30,.28))),0.),380.)*14.);
  c+=vec3(.55,.32,1.3)*pow(max(dot(R,normalize(vec3(.86,.36,.05))),0.),10.)*2.2; c+=vec3(.35,.22,.9)*pow(max(-R.y,0.),3.)*.6; return c; }
float sdf(vec2 q){ return texture(uTex,q*.5+.5).r; }
void main(){
  vec2 p=vP/uHalf.x*1.02+uB.xy; float r=length(p); vec3 c=vec3(0.); float a=0.; mat3 Q=mat3(uM), Qt=transpose(Q); vec3 V=vec3(0,0,1);
  if(r<G){ vec2 g=p/G; float z=sqrt(max(1.-dot(g,g),0.)); vec3 N=vec3(g,z), rd=refract(-V,N,1./1.42); float L=-2.*dot(N,rd); vec3 Nl=Qt*N, dl=Qt*rd; // 속은 카드와 함께 돈다
    float te=(.16-Nl.z)/dl.z; bool em=Nl.z>.16&&dl.z<0.; vec2 eu=(Nl+dl*te).xy; float sd=9.,shA=0.; vec2 gd=vec2(0.);
    if(em){ vec2 q=eu/.52; sd=sdf(q); float h=.010; gd=vec2(sdf(q+vec2(h,0.))-sdf(q-vec2(h,0.)),sdf(q+vec2(0.,h))-sdf(q-vec2(0.,h)))/(2.*h); shA=1.-smoothstep(-.02,.16,sdf(q+vec2(-.07,.09))); }
    float ST=uA.x, dt=L/ST, T=1.; vec3 col=vec3(0.); bool hit=false; float px=uC.x;
    for(float i=0.;i<ST;i++){ float t=(i+uA.y)*dt; if(em&&!hit&&t>te){ hit=true; // 떠 있는 문양: 모서리를 깎은 백금 조각
        float in1=1.-smoothstep(-px*.5,px*.5,sd), bev=smoothstep(0.,-.052,sd); vec3 n=normalize(Q*normalize(vec3(gd*(1.-bev)*1.7,1.)));
        vec3 R=reflect(-V,n); vec3 e=hall(R,.22); e=mix(e,vec3(1.08,.98,.84)*dot(e,vec3(.35,.45,.2)),.6); float up=dot(n,normalize(vec3(-.35,.75,.56))); float hy=smoothstep(-.6,.6,eu.y/.52); vec3 m=mix(vec3(.86,.60,.31),vec3(1.,.95,.86),hy)*(e*.75+.03+1.05*pow(max(up,0.),1.7)); m=m*mix(.75,1.,bev)+mix(vec3(1.,.95,.85),uHotC,.3)*bev*(.10+.16*hy);
        col+=T*in1*m; T*=1.-in1; col+=T*uHotC*exp(-max(sd,0.)*6.)*(.12+.25*uHot); T*=1.-.55*shA; T*=1.-.62*exp(-max(sd,0.)*12.); }
      vec4 v=vol(Nl+dl*t); col+=T*v.rgb*dt*(1.25+.8*uHot); T*=exp(-v.a*dt*.9); }
    float lm=dot(col,vec3(.3,.5,.2)); col=max(mix(vec3(lm),col,1.28),0.); col*=.62+.85*smoothstep(.02,.55,lm); // 어두운 곳은 더 깊게
    vec3 X=N+rd*L, K=normalize(vec3(-.45,.62,.62)); float cz=max(dot(normalize(X),-K),0.); // 뒷벽: 렌즈로 모인 빛
    col+=T*uTint*.03+(uTint*1.05+uHotC*.35)*pow(cz,14.)*(.45+.9*n3(vec3(X.xy*7.,2.)))*.85; float gg=length(g); col*=mix(1.,.26,smoothstep(.45,.97,gg)*smoothstep(-1.1,.5,g.y)); col*=mix(1.,.55,smoothstep(.80,.93,gg));
    // 작은 그림에서도 공으로 보이게: 왼쪽 위는 밝고, 오른쪽 아래로 갈수록 깊은 그늘
    float sd2=dot(N,normalize(vec3(-.44,.60,.66))); col*=mix(1.,mix(.26,1.16,smoothstep(-.30,.92,sd2))*mix(1.,.42,smoothstep(.66,1.,gg)),uA.z); col+=mix(uTint,vec3(1.),.45)*pow(max(sd2,0.),7.)*.16*uA.z;
    float rl=exp(-pow((gg-.945)/.022,2.)); col+=(uTint*.9+uHotC*.35)*rl*(.10+1.1*smoothstep(.1,-1.,dot(normalize(g+1e-4),vec2(-.45,.75)))); // 가장자리 안쪽을 따라 도는 빛
    float F=.045+.955*pow(1.-z,5.); c=col*(1.-F)+min(env(reflect(-V,N)),vec3(26.))*min(F,.55); a=1.;
    a=1.-smoothstep(1.-2.5*px,1.,gg); }
  c=tone(c*1.12); o=vec4(c*a,a)*uAlpha; }
)";
