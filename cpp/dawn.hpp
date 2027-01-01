// 시작 로고: 안개 속에 선 돌기둥 SHADOW 와 그 뒤의 빛 하나. SHADOW 홈페이지의 첫 화면(shadow-site 의 js/hero.js)에서 온 장면이다.
// SHADOWS 의 cpp/dawn.hpp 와 Soul of Shadows 의 tools/desk/dawn.hpp 는 똑같은 파일이다. 한쪽을 고치면 다른 쪽에도 그대로 옮긴다.
// 밑그림 세 장(intro-a 은은한 빛, intro-n 법선과 거칠기, intro-i 글자와 깊이)은 블렌더에서 굽고(D:\SHADOW Site 3D 의 hero.py intro, heropack.py intro),
// 빛줄기와 그림자, 젖은 바닥의 반사, 먼지는 그때그때 계산한다. 빛의 움직임과 세기는 시작 음악(intro.m4a)을 따라간다.
#pragma once

#define DAWN_COMMON R"(
precision highp sampler2D;
const vec3 E=vec3(0.,-73.,2.7); // 눈. x 오른쪽, y 안쪽, z 위. 기둥은 y 0~4, 빛은 y 30 에 있다
const float FOV=.5625, RISE=.050625, RAD=.85;
const vec3 SIG=vec3(.0114,.0134,.0064); // 안개가 빛을 먹는 정도: 멀수록 보랏빛만 남는다
uniform vec3 uL,uCol; uniform float uPow,uT,uNight; uniform vec4 uFit,uWave; uniform sampler2D tA,tN,tI,tF;
vec3 ray(vec2 p){ return vec3(p.x*FOV,1.,p.y*FOV*.5625+RISE); }
vec2 seat(vec3 q){ vec3 d=(q-E)/(q.y-E.y); return vec2(d.x/FOV,(d.z-RISE)/(FOV*.5625)); }
vec2 tc(vec2 p){ return p*vec2(.5,-.5)+.5; }
float ign(vec2 p){ return fract(52.9829189*fract(dot(p,vec2(.06711056,.00583715)))); }
/** 5x5 칸마다 스물다섯 가지가 한 번씩 */
float tile(vec2 p){ p=floor(p); return (mod(p.x+p.y*2.,5.)*5.+mod(p.x*2.+p.y,5.)+.5)/25.; }
/** 글자 기둥이 막는 만큼. q = 기둥 면의 (x, z), r = 그 자리에서 빛이 번진 너비 */
float word(vec2 q,float r){ vec2 at=vec2(256.+(q.x/.12+285.5)*3.586690,464.+(123.-q.y/.12)*3.580420)/vec2(2560.,1440.); return textureLod(tI,at,log2(max(r*2./.0335,1.))).g; }
/** q 에서 빛이 얼마나 보이는가 */
float seen(vec3 q){ if(q.y>=3.9) return 1.; vec3 d=uL-q; float o=0.;
  for(int i=0;i<3;i++){ float y=max(.35+1.6*float(i),q.y+.25); if(y>3.75) break; float k=(y-q.y)/d.y; o=max(o,word((q+d*k).xz,RAD*k)); }
  return 1.-o; }
/** 흘러가는 안개의 짙고 옅음 */
float drift(vec3 q){ float a=textureLod(tF,vec2(q.x*.011+uT*.0032,q.y*.009+q.z*.016),0.).r, b=textureLod(tF,vec2(q.x*.031-uT*.0065,q.y*.024-q.z*.05+uT*.002),0.).g; return .16+2.5*a*a+.95*b*a; }
)"

static const char DAWN_VS[] = R"(
out vec2 v; void main(){ v=vec2((gl_VertexID<<1)&2,gl_VertexID&2)*2.-1.; gl_Position=vec4(v,0.,1.); }
)";

/** 1) 절반 크기: 안개 속을 지나는 빛. oF = 안개와 기둥인지(1)의 여부, oS = 바닥에 비치고 렌즈에서 번질 장면 */
static const char DAWN_FOG[] = DAWN_COMMON R"(
in vec2 v; layout(location=0) out vec4 oF; layout(location=1) out vec4 oS;
void main(){
  vec2 p=v*uFit.xy+uFit.zw, uv=tc(p); vec3 d=ray(p); bool inside=abs(p.x)<1.&&abs(p.y)<1.; vec4 id=inside?textureLod(tI,uv,1.):vec4(0.);
  float t=d.z<-1e-4?-E.z/d.z:400., kind=d.z<-1e-4?1.:0.; if(id.r>.5){ t=-E.y+id.b*4.; kind=2.; } t=min(t,400.);
  float len=length(d); vec3 D=d/len; float tm=t*len;
  float dl=dot(uL-E,D), h=max(length(E+D*dl-uL),.35), a0=atan(-dl,h), a1=atan(tm-dl,h), j=tile(gl_FragCoord.xy); vec3 s=vec3(0.); const int N=14; // 빛 가까이를 촘촘히 재는 걸음
  for(int i=0;i<N;i++){ float q=h*tan(mix(a0,a1,(float(i)+j)/float(N))), T=dl+q; vec3 P=E+D*T; float r=sqrt(h*h+q*q), c=dot(D,(uL-P)/r); // 빛을 마주 볼수록 밝다
    float ph=.034+.099/pow(1.42-1.28*c,1.5), low=(.5+.95*exp(-max(P.z,0.)*.2))*mix(.5,1.,smoothstep(-40.,4.,P.y)), w=(r-uWave.x)/(3.+.13*uWave.x);
    s+=exp(-SIG*(T+r))*(ph*seen(P)*low*drift(P)*smoothstep(-1.5,.6,P.z)*(1.+uWave.y*exp(-w*w))); } // uWave: 터지는 순간 빛에서 퍼져 나가는 물결
  s*=uCol*uPow*.0095*(a1-a0)/h/float(N);
  float disc=kind<2.&&tm>dl?exp(-pow(length(E+D*dl-uL)/1.05,2.)):0.; vec3 sun=uCol*uPow*.010*disc*exp(-SIG*dl*.6); // 빛 그 자체
  vec3 T=exp(-SIG*tm), night=mix(vec3(.0066,.0056,.0165),vec3(.0016,.0014,.0046),clamp(d.z*2.2,0.,1.))*(.6+.8*textureLod(tF,vec2(p.x*.22+uT*.003,p.y*.3),0.).r)*(1.-T)*uNight; // 안개 낀 밤하늘의 밑빛
  vec3 body=kind>1.5?pow(textureLod(tA,uv,2.).rgb,vec3(2.2))*.035*T*uNight:vec3(0.);
  oF=vec4(s+night,kind>1.5?1.:0.); oS=vec4(s+night+sun+body,1.); }
)";

/** 2) 두 번 쓸어 안개의 낟알을 없앤다 (기둥과 그 뒤는 섞지 않는다). 무게가 1 2 3 4 5 4 3 2 1 이라 tile 의 스물다섯 가지가 똑같이 섞여 결이 남지 않는다 */
static const char DAWN_BLUR[] = R"(
precision highp sampler2D; in vec2 v; out vec4 o; uniform sampler2D tV; uniform vec2 uDir;
void main(){ ivec2 c=ivec2(gl_FragCoord.xy), m=textureSize(tV,0)-1; vec4 a=texelFetch(tV,c,0), s=vec4(0.); float w=0.;
  for(int i=-4;i<=4;i++){ vec4 b=texelFetch(tV,clamp(c+ivec2(uDir)*i,ivec2(0),m),0); float k=float(5-abs(i))*(abs(b.a-a.a)<.5?1.:0.); s+=b*k; w+=k; }
  o=vec4((s/w).rgb,a.a); }
)";

/** 3) 온 크기: 바닥과 기둥에 빛을 놓고 안개와 합친다 */
static const char DAWN_LAST[] = DAWN_COMMON R"(
in vec2 v; out vec4 o; uniform sampler2D tV,tS; uniform float uFade;
float lobe(float nh,float a){ float a2=a*a, q=nh*nh*(a2-1.)+1.; return a2/(3.14159*q*q); }
vec3 lit(vec3 P,vec3 N,vec3 V,float rough,vec3 f0,vec3 alb,float s){
  vec3 d=uL-P; float r2=dot(d,d), r=sqrt(r2); d/=r; float nl=max(dot(N,d),0.); if(nl<=0.||s<=0.) return vec3(0.);
  vec3 H=normalize(d+V); float a=rough*rough, n=a/min(1.,a+RAD/(2.*r)), nv=max(abs(dot(N,V)),.02), k=a*.5+.02, g=.25/((nl*(1.-k)+k)*(nv*(1.-k)+k)); n*=n;
  vec3 F=f0+(1.-f0)*pow(1.-max(dot(H,V),0.),5.);
  return (alb/3.14159+F*(lobe(max(dot(N,H),0.),a)*mix(n,1.,.35)*g))*nl*s/r2*uCol*uPow*exp(-SIG*r); }
/** 안개를 온 크기로 키운다. w1 = 1 이면 기둥 위의 것만, 0 이면 그 뒤의 것만 고른다 */
vec3 mist(vec2 uv,float w1){ vec2 sz=vec2(textureSize(tV,0)), q=uv*sz-.5, f=fract(q); ivec2 b=ivec2(floor(q)), m=ivec2(sz)-1; vec3 s=vec3(0.); float w=0.;
  for(int i=0;i<4;i++){ ivec2 e=ivec2(i&1,i>>1); vec4 c=texelFetch(tV,clamp(b+e,ivec2(0),m),0); float k=mix(1.-f.x,f.x,float(e.x))*mix(1.-f.y,f.y,float(e.y))*(abs(c.a-w1)<.5?1.:1e-3)+1e-5; s+=c.rgb*k; w+=k; }
  return s/w; }
vec3 film(vec3 c){ c*=.72; c=clamp(c*(2.51*c+.03)/(c*(2.43*c+.59)+.14),0.,1.); return pow(c,vec3(1.1)); }
void main(){
  vec2 suv=v*.5+.5, p=v*uFit.xy+uFit.zw, uv=tc(p); vec3 d=ray(p), V=-normalize(d); float len=length(d);
  float here=smoothstep(1.,.985,abs(p.x))*smoothstep(1.,.9,-p.y)*step(p.y,1.); // 밑그림 밖으로 나간 자리는 결 없는 바닥과 안개로 잇는다
  vec3 I=texture(tI,uv).rgb*step(.001,here), n3=texture(tN,uv).rgb, amb=pow(texture(tA,uv).rgb,vec3(2.2))*here*uNight;
  float wW=clamp(I.r,0.,1.), fl=d.z<-1e-4?1.:0., tf=fl>.5?min(-E.z/d.z,400.):400.; vec2 nx=n3.rg*2.-1.; vec3 c=vec3(0.);
  if(fl>.5&&wW<.99){ // 바닥
    vec3 P=E+d*tf, N=normalize(vec3(nx*here,sqrt(max(1.-dot(nx,nx),.02)))); float rough=mix(.5,clamp(n3.b,.05,1.),here);
    vec3 b=lit(P,N,V,max(rough,.16),vec3(.035),vec3(.040,.037,.046),seen(P+vec3(0.,0.,.02)))*.9;
    vec3 rd=reflect(-V,normalize(mix(vec3(0.,0.,1.),N,.55))), hit=P+rd*((0.-P.y)/max(rd.y,.05)); vec2 rp=(seat(hit)-uFit.zw)/uFit.xy*.5+.5; // 젖은 바닥에 거꾸로 비친 기둥과 안개
    float fr=.03+.97*pow(1.-max(dot(N,V),0.),5.), lod=1.+rough*7.; vec3 mir=textureLod(tS,rp,lod).rgb*.6+textureLod(tS,rp+vec2(0.,.012*(1.+rough*5.)),lod+.6).rgb*.4;
    b+=mir*fr*(1.-rough*.55)*(1.-smoothstep(.45,.8,rough)*.5)+amb*.030; c=b*exp(-SIG*tf*len); }
  if(wW>.01){ // 기둥: 빛을 마주한 옆면이 달아오르고 앞면은 밤빛만 받는다
    vec3 P=E+d*(-E.y+I.b*4.), N=normalize(vec3(nx.x,-sqrt(max(1.-dot(nx,nx),0.)),nx.y)); float e=length(uL-P), nl=length(nx);
    vec3 b=lit(P,N,V,n3.b,vec3(.045),vec3(.100,.084,.070),seen(P+N*.12))*vec3(2.35,2.05,1.72), to=normalize(vec3(nx.x,.75*smoothstep(.55,1.,nl),nx.y)); // 모서리를 감싸 넘어오는 빛
    b+=uCol*uPow*.00045*pow(smoothstep(.72,1.,nl),2.)*max(dot(to,normalize(uL-P)),0.)*exp(-e*.045)*exp(-SIG*e)+amb*.085;
    c=mix(c,b*exp(-SIG*73.*len),wW); }
  vec3 fg=wW<.99?mist(suv,0.):vec3(0.); if(wW>.01) fg=mix(fg,mist(suv,1.),wW); c+=fg; // 가장자리에서는 앞뒤의 안개를 걸친 만큼 섞어 계단이 지지 않게 한다
  vec3 D=d/len; float dl=dot(uL-E,D), miss=length(E+D*dl-uL);
  c+=uCol*uPow*.010*exp(-pow(miss/1.05,2.))*(1.-wW)*(fl>.5?smoothstep(98.,106.,tf):1.)*exp(-SIG*dl*.6); // 빛 그 자체와, 렌즈 안에서 번지는 빛
  c=c*.93+textureLod(tS,suv,3.).rgb*.05+textureLod(tS,suv,4.6).rgb*.06+textureLod(tS,suv,6.2).rgb*.07;
  c*=1.-.55*smoothstep(.5,1.45,length(v*vec2(.9,1.))); c=pow(film(c*1.25*uFade),vec3(1./2.2)); o=vec4(max(c+(ign(gl_FragCoord.xy+17.)-.5)/255.,0.),1.); }
)";

/** 4) 떠도는 먼지: 빛줄기에 들어올 때만 반짝이고, 터지는 순간 보는 사람 쪽으로 밀려온다 */
static const char DAWN_DUST_VS[] = DAWN_COMMON R"(
out vec2 v; out vec3 col; uniform vec2 uRes;
float h1(float n){ return fract(sin(n*12.9898)*43758.5453); }
void main(){ float id=float(gl_InstanceID)+1.; vec4 s=vec4(h1(id),h1(id+.31),h1(id+.57),h1(id+.83)); float w=s.w*6.283;
  vec3 q=vec3(mix(-24.,24.,s.x),mix(-66.,6.,s.y*s.y*.6+s.y*.4),mix(.1,11.,s.z));
  q+=vec3(sin(uT*.11+w)*1.6+sin(uT*.05+w*3.)*2.2,cos(uT*.07+w*2.),sin(uT*.09+w*5.)*.9); q.z=mod(q.z+uT*(.05+.1*s.w),11.);
  vec3 a=q-uL; q+=a/length(a)*uWave.z*(.4+s.w); float t=q.y-E.y; vec3 d=uL-q; float r=length(d), c=dot(normalize(q-E),d/r);
  float k=seen(q)*(.25+1.5*pow(max(c,0.),6.))*exp(-r*.012)*smoothstep(4.,9.,t)*smoothstep(0.,1.2,q.z)*(.55+.45*sin(uT*(.6+s.w)+w*9.));
  float z=clamp(uRes.y/uFit.y*.05/max(t,1.)*(.5+s.w),.64,4.1)*2.2; k*=min(1.,z/2.64); col=vec3(1.,.86,.74)*uPow*.00005*k*uWave.w;
  v=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.; gl_Position=vec4((seat(q)-uFit.zw)/uFit.xy+v*z/uRes,0.,1.); }
)";
static const char DAWN_DUST[] = R"(
in vec2 v; in vec3 col; out vec4 o; uniform float uFade;
void main(){ o=vec4(col*exp(-dot(v,v)*3.2)*uFade,0.); }
)";

namespace Dawn {
enum { D_L, D_COL, D_POW, D_T, D_NIGHT, D_FIT, D_WAVE, D_A, D_N, D_I, D_F, D_V, D_S, D_DIR, D_RES, D_FADE, D_COUNT };
static const char* const NAME[D_COUNT] = {"uL", "uCol", "uPow", "uT", "uNight", "uFit", "uWave", "tA", "tN", "tI", "tF", "tV", "tS", "uDir", "uRes", "uFade"};
enum { FOG, BLUR, LAST, DUST, PASSES };
struct Pass { int id = 0, u[D_COUNT]; bool asked = false; };
static Pass pass[PASSES];
static int art[3] = {}, mist = 0, blank = 0, fogT = 0, sceneT = 0, softT = 0, fogF = 0, oneF = 0, softF = 0, roomW = 0, roomH = 0;

/** 음악의 크기 (0~255, 50ms 마다). intro.m4a 를 바꾸면 다시 재서 적는다 */
static const unsigned char LOUD[] = {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 2, 3, 4, 4, 5, 7, 9, 10, 12, 14, 15, 16, 21, 25, 28, 28, 34, 39, 43, 62, 156, 255, 242, 215, 187, 184, 157,
                                     141, 184, 177, 150, 150, 156, 165, 156, 158, 174, 158, 159, 172, 169, 159, 150, 155, 142, 137, 135, 116, 120, 111, 98, 93, 94, 93, 94, 90, 85, 79, 71, 65, 62, 65, 69, 76, 81, 85, 92,
                                     98, 105, 112, 119, 126, 127, 118, 107, 95, 87, 85, 93, 97, 89, 82, 83, 87, 77, 60, 51, 43, 31, 30, 33, 36, 38, 28, 19, 16, 13, 13, 18, 23, 22, 15, 9, 9, 8, 10, 11, 9};
static float heard(float t) {
  float x = clampf(t * 20, 0, sizeof LOUD - 1.01f), f = x - (int)x;
  return mixf(LOUD[(int)x], LOUD[(int)x + 1], f * f * (3 - 2 * f)) / 255;
}
static float out3(float x) { x = 1 - clampf(x, 0, 1); return 1 - x * x * x; }

static void make(int k, const char* vs, const char* fs) {
  if (pass[k].id) return;
  int v = glCreateShader(GL_VERTEX_SHADER), f = glCreateShader(GL_FRAGMENT_SHADER), h = (int)strlen(HEAD);
  glShaderSource(v, HEAD, h, vs, (int)strlen(vs)), glShaderSource(f, HEAD, h, fs, (int)strlen(fs));
  pass[k].id = glCreateProgram(v, f);
}
static void bindTo(int unit, int t) { glActiveTexture(unit), glBindTexture(GL_TEXTURE_2D, t); }
static void wrap(int min, int mag, int edge) {
  glTexParam(GL_TEXTURE_MIN_FILTER, min), glTexParam(GL_TEXTURE_MAG_FILTER, mag), glTexParam(GL_TEXTURE_WRAP_S, edge), glTexParam(GL_TEXTURE_WRAP_T, edge);
}
/** 이음매 없는 안개 무늬 (빨강과 초록에 하나씩) */
static int noise() {
  constexpr int N = 256;
  float* px = (float*)calloc(N * N * 4, 4);
  int seed = 7;
  auto dice = [&] { seed = (int)(seed * 16807LL % 2147483647); return seed / 2147483647.f; };
  static float g[64 * 64];
  for (int ch = 0; ch < 2; ch++) {
    float amp = 1, tot = 0;
    for (int k = 4; k <= 64; k *= 2, tot += amp, amp *= .52f) {
      for (int i = 0; i < k * k; i++) g[i] = dice();
      for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
          float u = (float)x * k / N, v = (float)y * k / N;
          int i = (int)u, j = (int)v, i2 = (i + 1) % k, j2 = (j + 1) % k;
          float p = u - i, q = v - j;
          p = p * p * (3 - 2 * p), q = q * q * (3 - 2 * q);
          px[(y * N + x) * 4 + ch] += amp * mixf(mixf(g[j * k + i], g[j * k + i2], p), mixf(g[j2 * k + i], g[j2 * k + i2], p), q);
        }
    }
    for (int i = 0; i < N * N; i++) px[i * 4 + ch] = clampf((px[i * 4 + ch] / tot - .5f) * 1.7f + .5f, 0, 1);
  }
  int t = glCreateTexture();
  bindTo(0, t), glTexFloat(GL_RGBA16F, N, N, px), wrap(GL_LINEAR, GL_LINEAR, GL_REPEAT);
  free(px);
  return t;
}
static int sheet(int w, int h, bool mip) {
  int t = glCreateTexture();
  bindTo(0, t), glTexImage(0, GL_RGBA16F, w, h, GL_RGBA, GL_HALF_FLOAT);
  if (mip) glGenerateMipmap();
  wrap(mip ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST, mip ? GL_LINEAR : GL_NEAREST, GL_CLAMP_TO_EDGE);
  return t;
}
static void clearRoom() {
  if (!roomW) return;
  glDeleteFramebuffer(fogF), glDeleteFramebuffer(oneF), glDeleteFramebuffer(softF);
  glDeleteTexture(fogT), glDeleteTexture(sceneT), glDeleteTexture(softT);
  roomW = roomH = 0;
}
static void room(int w, int h) {
  if (w == roomW && h == roomH) return;
  clearRoom();
  roomW = w, roomH = h;
  fogT = sheet(w, h, false), sceneT = sheet(w, h, true), softT = sheet(w, h, false);
  glBindFramebuffer(GL_FRAMEBUFFER, fogF = glCreateFramebuffer()), glFramebufferTexture(GL_COLOR_ATTACHMENT0, fogT), glFramebufferTexture(GL_COLOR_ATTACHMENT0 + 1, sceneT), glDrawBuffers(2);
  glBindFramebuffer(GL_FRAMEBUFFER, oneF = glCreateFramebuffer()), glFramebufferTexture(GL_COLOR_ATTACHMENT0, fogT);
  glBindFramebuffer(GL_FRAMEBUFFER, softF = glCreateFramebuffer()), glFramebufferTexture(GL_COLOR_ATTACHMENT0, softT);
}
/** 프로그램을 고른다. 그림은 늘 같은 칸에 둔다: 0~3 밑그림과 안개 무늬, 4 안개, 5 비칠 장면 */
static const int* use(int k) {
  Pass& p = pass[k];
  glUseProgram(p.id);
  if (!p.asked) {
    p.asked = true;
    for (int i = 0; i < D_COUNT; i++) p.u[i] = glUniformLocation(p.id, NAME[i], (int)strlen(NAME[i]));
    for (int i = D_A; i <= D_S; i++) glUniform1i(p.u[i], i - D_A);
  }
  return p.u;
}
struct Light { float x, z, pow, night, r, g, b, fit[4], wave[4], t; };
static const int* dress(int k, const Light& l) {
  const int* u = use(k);
  glUniform3f(u[D_L], l.x, 30, l.z), glUniform3f(u[D_COL], l.r, l.g, l.b), glUniform1f(u[D_POW], 3900 * l.pow), glUniform1f(u[D_T], l.t), glUniform1f(u[D_NIGHT], l.night);
  glUniform4f(u[D_FIT], l.fit[0], l.fit[1], l.fit[2], l.fit[3]), glUniform4f(u[D_WAVE], l.wave[0], l.wave[1], l.wave[2], l.wave[3]);
  return u;
}

EXPORT(dawn_warm) void warmUp() {
  if (!blank) blank = glCreateVertexArray();
  make(FOG, DAWN_VS, DAWN_FOG), make(BLUR, DAWN_VS, DAWN_BLUR), make(LAST, DAWN_VS, DAWN_LAST), make(DUST, DAWN_DUST_VS, DAWN_DUST);
}
/** 밑그림 세 장의 번호를 받는다 (밉맵까지 만들어 둔 것) */
EXPORT(dawn_art) void setArt(int a, int n, int i) {
  art[0] = a, art[1] = n, art[2] = i;
  if (!mist) mist = noise();
}
/** 다 보고 나면 그림을 모두 버린다 */
EXPORT(dawn_end) void finish() {
  clearRoom();
  for (int& t : art) if (t) glDeleteTexture(t), t = 0;
  if (mist) glDeleteTexture(mist), mist = 0;
}
/** t = 시작한 뒤 초, hit = 음악이 터지는 순간, swell = 다시 차오르는 꼭대기, fade = 전체 밝기(끝날 때 0 으로) */
EXPORT(dawn) void draw(float t, float hit, float swell, float fade, int pw, int ph) {
  const float u = t - hit, u2 = t - swell, in = clampf(t / hit, 0, 1), loud = heard(t);
  const bool on = u >= 0;
  Light l;
  // 빛의 자리: 글자 뒤를 왼쪽에서부터 점점 빠르게 스쳐 와, 터지는 순간 O 의 눈에 박힌다. 그 뒤로는 조금 밀려났다가 음악이 다시 차오를 때 제자리로 돌아온다
  const float fly = powf(in, 2.3f), sway = smooth(.15f, 1.35f, u) * (1 - smooth(-.95f, -.05f, u2));
  l.x = on ? 14.4f - 2.2f * sway : mixf(-25, 14.4f, fly), l.z = on ? 7.7f + .7f * sway - .5f * smooth(.2f, 1.4f, u2) : 3.6f + 4.1f * in * in;
  // 빛의 세기: 들리는 만큼. 터지기 바로 앞에서는 숨을 멈춘다
  l.pow = on ? .20f + .42f * loud + 1.5f * expf(-u * 5.f) + .42f * expf(-u2 * u2 * (u2 < 0 ? 9.f : 16.f)) : (.035f * smooth(0, .5f, t) + 1.5f * loud) * (1 - .8f * smooth(hit - .15f, hit - .02f, t));
  l.pow *= 1 - smooth(.35f, 1.15f, u2);
  l.night = on ? mixf(.22f, 1, out3(u / .7f)) * (1 - .6f * smooth(.4f, 1.3f, u2)) : .22f * smooth(0, 1.2f, t);
  const float warm = on ? 1 : .35f * fly; // 차가운 보랏빛으로 다가와 흰 금빛으로 터진다
  const float gold = on ? expf(-u * 2.6f) : 0;
  l.r = mixf(.34f, 1, warm), l.g = mixf(.40f, .985f - .17f * gold, warm), l.b = mixf(.62f, .51f - .25f * gold, warm);
  // 화면 -> 밑그림: 꽉 채우되 좁은 화면에서는 글자가 잘리지 않을 만큼 물러난다. 터질 때 한 걸음 다가가고 떨린다
  const float asp = (float)pw / (float)ph;
  float x = 1, y = 16.f / 9 / asp;
  if (y > 1) x = asp / (16.f / 9), y = 1;
  if (x < .86f) y *= .86f / x, x = .86f;
  const float zoom = on ? .986f - .030f * out3(u / .38f) - .0065f * u : 1 - .014f * in * in, jolt = on ? .0068f * expf(-5.5f * u) : 0;
  l.fit[0] = x * zoom, l.fit[1] = y * zoom, l.fit[2] = jolt * sinf(u * 61 + .6f), l.fit[3] = (y > 1 ? .1f * (y - 1) : 0) + jolt * 1.2f * sinf(u * 47 + 1.9f);
  l.wave[0] = on ? 96 * out3(u / 1.9f) : 0, l.wave[1] = on ? 1.7f * expf(-u * 2.1f) : 0, l.wave[2] = on ? 15 * (1 - expf(-u * 1.5f)) : 0, l.wave[3] = on ? 1.5f + 2.5f * expf(-u * 1.6f) : 1.5f;
  l.t = 8 + t * 2.4f;

  const int hw = (pw + 1) / 2, hh = (ph + 1) / 2;
  room(hw, hh);
  glDisable(GL_DEPTH_TEST), glDisable(GL_CULL_FACE), glDisable(GL_BLEND), glBindVertexArray(blank);
  for (int i = 0; i < 3; i++) bindTo(i, art[i]);
  bindTo(3, mist), bindTo(4, 0), bindTo(5, 0);
  glViewport(hw, hh);
  glBindFramebuffer(GL_FRAMEBUFFER, fogF), dress(FOG, l), glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
  glUniform2f(use(BLUR)[D_DIR], 1, 0), bindTo(4, fogT), glBindFramebuffer(GL_FRAMEBUFFER, softF), glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
  glUniform2f(use(BLUR)[D_DIR], 0, 1), bindTo(4, softT), glBindFramebuffer(GL_FRAMEBUFFER, oneF), glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
  bindTo(4, fogT), bindTo(5, sceneT), glGenerateMipmap();
  glBindFramebuffer(GL_FRAMEBUFFER, 0), glViewport(pw, ph);
  glUniform1f(dress(LAST, l)[D_FADE], fade), glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
  glEnable(GL_BLEND), glBlendFunc(GL_ONE, GL_ONE);
  const int* d = dress(DUST, l);
  glUniform1f(d[D_FADE], fade), glUniform2f(d[D_RES], (float)pw, (float)ph), glDrawArraysInstanced(5 /* TRIANGLE_STRIP */, 0, 4, 700);
  glDisable(GL_BLEND);
  for (int i = 5; i >= 0; i--) bindTo(i, 0);
}
} // namespace Dawn
