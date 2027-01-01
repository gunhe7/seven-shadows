// 3D 그림판 (WebGL2) 을 OpenGL 로. 그림판마다 자기 자리(문맥)를 하나씩 갖고, 그린 그림만 창의 것과 함께 쓴다
#include <atomic>
#include <map>
#include <thread>
#include "host.hpp"
#include "gl.hpp"
#include "../ui/draw.hpp"
#include "../ui/input.hpp"
#include "../ui/panel.hpp"
#include "../ui/window.hpp"

#define GL_COMPLETION_STATUS_KHR_ 0x91B1
namespace Web {
namespace {
HGLRC live = nullptr;
struct Gl final : Board {
  HGLRC rc = nullptr;
  GLuint tex = 0, fbo = 0, soft = 0, color = 0, deep = 0, vao = 0; // soft: 매끈하게 그리는 판 (antialias)
  GLuint bound = 0;                                               // 지금 그리는 판 (0 = 그림판)
  bool smooth = false, depth = false, solid = false, dirty = false, lost = false;
  Node *node;
  Glass pane; // 메뉴에 섞어 그릴 때
  std::unordered_map<int, std::pair<GLuint, GLuint>> fresh; // 아직 확인하지 않은 셰이더
  explicit Gl(Node &n) : node(&n) { of = n.e.get(), pane.drawn = true; }
  ~Gl() override;
  const char *name() const override { return "WebGL2RenderingContext"; }
  void trace(Marker &m) override { Host::trace(m), m.c(node); }
  void use();
  void open();
  void shut();
  void size(int w, int h) override;
  void frames();
  void touch() { if (!dirty) { dirty = true; if (std::find(wet().begin(), wet().end(), this) == wet().end()) wet().push_back(this); } }
  static vector<Gl *> &wet() { static vector<Gl *> v; return v; }
  GLuint own() const { return soft ? soft : fbo; }
  void melt() { // 매끈한 판을 그림으로 옮긴다
    if (!soft) return;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, soft), glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo), glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST), glBindFramebuffer(GL_FRAMEBUFFER, bound ? bound : own());
  }
  vector<uint8_t> bgra() override;
  void share();
  void take(ID2D1Bitmap1 *p, int W, int H, int lv, int fmt);
  ID2D1Bitmap1 *lend() override { if (!rc) return nullptr; use(), melt(), glFlush(), mainGl(), share(); return pane.bmp.get(); }
  V get(Atom k) override;
  bool can(Atom k) override;
  V call(Atom k, const A &a) override;
};
vector<Gl *> alive;
Gl *cur = nullptr;
int samplesOf(GLenum fmt, int want) { GLint most = 0; glGetInternalformativ(GL_RENDERBUFFER, fmt, GL_SAMPLES, 1, &most); return std::min(want, most); }
void Gl::use() {
  if (!rc) return;
  if (live != rc) wglMakeCurrent(Window::dc, rc), live = rc;
  cur = this;
}
void Gl::open() {
  static const auto create = (PFNWGLCREATECONTEXTATTRIBSARBPROC)(void *)wglGetProcAddress("wglCreateContextAttribsARB");
  const int ask[] = {WGL_CONTEXT_MAJOR_VERSION_ARB, 4, WGL_CONTEXT_MINOR_VERSION_ARB, 3, WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0};
  rc = create(Window::dc, Window::gl, ask);
  if (!rc) { lost = true; return; }
  alive.push_back(this), use();
  glGenVertexArrays(1, &vao), glBindVertexArray(vao);
  glGenTextures(1, &tex), glGenFramebuffers(1, &fbo);
  if (smooth || depth) glGenFramebuffers(1, &soft), glGenRenderbuffers(1, &color), glGenRenderbuffers(1, &deep);
  glDisable(GL_DITHER), glPixelStorei(GL_UNPACK_ALIGNMENT, 1), glPixelStorei(GL_PACK_ALIGNMENT, 1);
  frames();
}
void Gl::frames() {
  const int W = std::max(1, w), H = std::max(1, h);
  GLint was;
  glActiveTexture(GL_TEXTURE0 + 31), glGetIntegerv(GL_TEXTURE_BINDING_2D, &was);
  glBindTexture(GL_TEXTURE_2D, tex), glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  if (solid) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_ONE);
  glBindTexture(GL_TEXTURE_2D, 0), glActiveTexture(GL_TEXTURE0);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo), glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
  glClearColor(0, 0, 0, 0), glClear(GL_COLOR_BUFFER_BIT);
  if (soft) {
    glBindRenderbuffer(GL_RENDERBUFFER, color), glRenderbufferStorageMultisample(GL_RENDERBUFFER, smooth ? samplesOf(GL_RGBA8, 4) : 0, GL_RGBA8, W, H);
    glBindRenderbuffer(GL_RENDERBUFFER, deep), glRenderbufferStorageMultisample(GL_RENDERBUFFER, smooth ? samplesOf(GL_DEPTH_COMPONENT24, 4) : 0, GL_DEPTH_COMPONENT24, W, H);
    glBindFramebuffer(GL_FRAMEBUFFER, soft), glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color), glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, deep);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, bound ? bound : own());
}
void Gl::size(int nw, int nh) { if (nw == w && nh == h) return; w = nw, h = nh; if (rc) use(), frames(), touch(); }
void Gl::shut() {
  if (!rc) return;
  lost = true, std::erase(alive, this), std::erase(wet(), this);
  if (of) { std::erase_if(Ui::doc.panes, [&](const Ui::ElP &e) { return e.get() == of; }); of->glass = 0, of->hold = nullptr; }
  use(), glDeleteTextures(1, &tex), glDeleteFramebuffers(1, &fbo);
  if (soft) glDeleteFramebuffers(1, &soft), glDeleteRenderbuffers(1, &color), glDeleteRenderbuffers(1, &deep);
  cur = nullptr, mainGl(), wglDeleteContext(rc), rc = nullptr;
}
Gl::~Gl() { shut(), mainGl(); }
vector<uint8_t> Gl::bgra() {
  vector<uint8_t> px((size_t)std::max(1, w) * std::max(1, h) * 4), up(px.size());
  if (!rc) return px;
  use(), melt(), glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo), glReadPixels(0, 0, std::max(1, w), std::max(1, h), GL_BGRA, GL_UNSIGNED_BYTE, up.data()), glBindFramebuffer(GL_READ_FRAMEBUFFER, bound ? bound : own());
  const size_t row = (size_t)std::max(1, w) * 4;
  for (int y = 0; y < h; y++) memcpy(&px[y * row], &up[(size_t)(h - 1 - y) * row], row);
  if (solid) for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;
  return px;
}
V one(GLuint n) { return V((double)n); }
V Gl::get(Atom k) {
  switch (k) {
    case A_canvas: return V(static_cast<Cell *>(node));
    case A_drawingBufferWidth: return w;
    case A_drawingBufferHeight: return h;
    case A_TEXTURE0: return GL_TEXTURE0;
    case A_TEXTURE1: return GL_TEXTURE1;
    case A_TEXTURE6: return GL_TEXTURE0 + 6;
    case A_TEXTURE7: return GL_TEXTURE0 + 7;
    case A_TEXTURE_2D: return GL_TEXTURE_2D;
    case A_RGBA: return GL_RGBA;
    case A_RGBA8: return GL_RGBA8;
    case A_UNSIGNED_BYTE: return GL_UNSIGNED_BYTE;
    case A_LINEAR: return GL_LINEAR;
    case A_LINEAR_MIPMAP_LINEAR: return GL_LINEAR_MIPMAP_LINEAR;
    case A_MIRRORED_REPEAT: return GL_MIRRORED_REPEAT;
    case A_CLAMP_TO_EDGE: return GL_CLAMP_TO_EDGE;
    case A_TEXTURE_MIN_FILTER: return GL_TEXTURE_MIN_FILTER;
    case A_TEXTURE_MAG_FILTER: return GL_TEXTURE_MAG_FILTER;
    case A_TEXTURE_WRAP_S: return GL_TEXTURE_WRAP_S;
    case A_TEXTURE_WRAP_T: return GL_TEXTURE_WRAP_T;
    case A_ARRAY_BUFFER: return GL_ARRAY_BUFFER;
    case A_ELEMENT_ARRAY_BUFFER: return GL_ELEMENT_ARRAY_BUFFER;
    case A_STATIC_DRAW: return GL_STATIC_DRAW;
    case A_R8: return GL_R8;
    case A_RED: return GL_RED;
    case A_NEAREST: return GL_NEAREST;
    default: return Host::get(k);
  }
}
bool Gl::can(Atom k) {
  switch (k) { case A_createTexture: case A_deleteTexture: case A_activeTexture: case A_bindTexture: case A_texImage2D: case A_texParameteri: case A_generateMipmap: case A_readPixels: case A_isContextLost: case A_getExtension: case A_createBuffer: case A_bindBuffer: case A_bufferData: case A_bindVertexArray: return true; default: return false; }
}
/** Direct2D 로 그린 그림을 지금 묶인 텍스처에, 점을 꺼내지 않고 그래픽카드 안에서 옮긴다 */
void Gl::take(ID2D1Bitmap1 *p, int W, int H, int lv, int fmt) {
  static auto &pads = *new std::map<std::pair<int, int>, Glass>; // 크기마다 하나 (붙이는 데 품이 들어 두고두고 쓴다)
  GLint t;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &t), glTexImage2D(GL_TEXTURE_2D, lv, fmt, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr), glFlush(), mainGl();
  Glass &pad = pads[{W, H}];
  pad.size(W, H), pad.mine(), pad.bmp->CopyFromBitmap(nullptr, p, nullptr), pad.theirs({{0, 0, (double)W, (double)H}});
  static GLuint from = 0;
  if (!from) glGenFramebuffers(1, &from);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, from), glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pad.tex, 0);
  glActiveTexture(GL_TEXTURE0), glBindTexture(GL_TEXTURE_2D, (GLuint)t), glCopyTexSubImage2D(GL_TEXTURE_2D, lv, 0, 0, 0, 0, W, H), glBindTexture(GL_TEXTURE_2D, 0);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, 0), glFlush(), use();
}
V Gl::call(Atom k, const A &a) {
  const auto n = [&](uint32_t i) { return toInt(num(a[i])); };
  if (k == A_isContextLost) return lost;
  if (k == A_getExtension) {
    if (str(a[0]) != "WEBGL_lose_context") return obj({});
    const V me = V(static_cast<Cell *>(this));
    return obj({{A_loseContext, fn([me](const A &) -> V { hostOf<Gl>(me)->shut(); return V(); })}});
  }
  if (lost) return V();
  use();
  switch (k) {
    case A_createTexture: { GLuint t; glGenTextures(1, &t); return one(t); }
    case A_deleteTexture: { const GLuint t = (GLuint)n(0); glDeleteTextures(1, &t); return V(); }
    case A_activeTexture: glActiveTexture((GLenum)n(0)); return V();
    case A_bindTexture: glBindTexture((GLenum)n(0), (GLuint)n(1)); return V();
    case A_texImage2D: {
      int W = 0, H = 0;
      if (Board *b = boardOf(a[5]); b && n(0) == GL_TEXTURE_2D) if (ID2D1Bitmap1 *p = b->whole()) { take(p, b->w, b->h, n(1), n(2)); return V(); }
      const auto px = pictureOf(a[5], W, H);
      if (!px) return V();
      use(), glTexImage2D((GLenum)n(0), n(1), n(2), W, H, 0, GL_RGBA, (GLenum)n(4), px->data()); // 빨강만 담는 그림도 넷을 건네면 알아서 빨강만 담는다
      return V();
    }
    case A_texParameteri: glTexParameteri((GLenum)n(0), (GLenum)n(1), n(2)); return V();
    case A_createBuffer: { GLuint b; glGenBuffers(1, &b); return one(b); }
    case A_bindBuffer: glBindBuffer((GLenum)n(0), nullish(a[1]) ? 0 : (GLuint)n(1)); return V();
    case A_bufferData: { const uint8_t *p; size_t size; if (spanOf(a[1], p, size)) glBufferData((GLenum)n(0), (GLsizeiptr)size, p, (GLenum)n(2)); return V(); }
    case A_bindVertexArray: glBindVertexArray(nullish(a[0]) ? vao : (GLuint)n(0)); return V();
    case A_generateMipmap: glGenerateMipmap((GLenum)n(0)); return V();
    case A_readPixels: { const uint8_t *p; size_t size; if (!bound) melt(), glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo); if (spanOf(a[6], p, size) && size >= (size_t)n(2) * n(3) * 4) glReadPixels(n(0), n(1), n(2), n(3), (GLenum)n(4), (GLenum)n(5), (void *)p); if (!bound) glBindFramebuffer(GL_READ_FRAMEBUFFER, own()); return V(); }
    default: return Host::call(k, a);
  }
}

// ------------------------------------------------ C++ 로 적은 장면들 (cpp/)
struct Tie final : Host { // 웹의 imports.env 자리: 어느 그림판에 그릴지
  Gl *gl;
  explicit Tie(Gl *g) : gl(g) {}
  void trace(Marker &m) override { Host::trace(m), m.c(gl); }
};
vector<Scene> &scenes() { static vector<Scene> v; return v; }
struct Stage final : Host { // 그것이 내놓은 함수들 (instance.exports)
  const Scene *s;
  Gl *gl;
  V memory;
  std::unordered_map<Atom, const Scene::Fn *> f;
  Stage(const Scene *s, Gl *g) : s(s), gl(g) {
    for (const auto &[n, q] : s->list) f[atomOf(std::string_view(n))] = &q;
    Bytes *b = cell<Bytes>((uint8_t *)nullptr, SIZE_MAX / 4); // 주소를 그대로 번호로 쓴다
    memory = obj({{A_buffer, V(static_cast<Cell *>(b))}});
  }
  void trace(Marker &m) override { Host::trace(m), m.c(gl), m.v(memory); }
  bool can(Atom k) override { return f.count(k) != 0; }
  V get(Atom k) override { return k == A_memory ? memory : Host::get(k); }
  V call(Atom k, const A &a) override {
    const auto i = f.find(k);
    if (i == f.end()) return Host::call(k, a);
    if (gl->lost) return 0;
    gl->use();
    double v[16];
    for (uint32_t j = 0; j < 16; j++) v[j] = j < a.n ? num(a[j]) : 0;
    return V((*i->second)(v));
  }
};
/** 처음의 기억을 떠 두었다가, 다시 열 때 되돌린다 */
void rewind(const Scene &s) {
  static std::unordered_map<string, vector<uint8_t>> first;
  const auto base = (uint8_t *)GetModuleHandleW(nullptr);
  const auto *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
  const auto *q = IMAGE_FIRST_SECTION(nt);
  for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, q++) if (!strncmp((const char *)q->Name, s.room, 8)) {
    uint8_t *at = base + q->VirtualAddress;
    const size_t n = q->Misc.VirtualSize;
    if (auto [it, born] = first.try_emplace(s.name); born) it->second.assign(at, at + n); else memcpy(at, it->second.data(), n);
  }
}
V staged(const string &name, const V &imports) {
  Tie *t = hostOf<Tie>(get(imports, A_env));
  for (const Scene &s : scenes()) if (t && s.name == name) { rewind(s), t->gl->use(); return obj({{A_exports, V(static_cast<Cell *>(cell<Stage>(&s, t->gl)))}}); }
  return V();
}
/** 맡겨 둔 셰이더가 모두 준비될 때까지 화면을 멈추지 않고 기다린다 */
void wait(Gl *g, const Keep &hold, const Keep &done) {
  bool all = true;
  if (!g->lost) { g->use(); for (const auto &[p, q] : g->fresh) { GLint ok = 1; glGetProgramiv((GLuint)p, GL_COMPLETION_STATUS_KHR_, &ok); if (!ok) { all = false; break; } } }
  if (all) { settle(static_cast<Promise *>(done.get().c()), V()), flush(); return; }
  Ui::after(15, [g, hold, done] { wait(g, hold, done); });
}
} // namespace
void mainGl() { if (live && live != Window::gl) wglMakeCurrent(Window::dc, Window::gl), cur = nullptr; live = Window::gl; }
void addScene(Scene s) { scenes().push_back(std::move(s)); }
V contextGl(Node &n, const V &opts) {
  Gl *g = cell<Gl>(n);
  g->w = n.e->hasAttr("width") ? atoi(n.e->attr("width").c_str()) : 300, g->h = n.e->hasAttr("height") ? atoi(n.e->attr("height").c_str()) : 150;
  const V deep = nullish(opts) ? V() : get(opts, A_depth), alpha = nullish(opts) ? V() : get(opts, A_alpha), smooth = nullish(opts) ? V() : get(opts, A_antialias);
  g->depth = isUndef(deep) || truthy(deep), g->solid = !isUndef(alpha) && !truthy(alpha), g->smooth = isUndef(smooth) || truthy(smooth);
  g->open();
  if (g->lost) return nullptr;
  n.e->canvas = static_cast<Board *>(g), n.e->glass = g->tex, n.e->upright = false, Ui::doc.panes.push_back(n.e);
  return V(static_cast<Cell *>(g));
}
/** 그린 것을 메뉴가 쓸 수 있는 판(pane)으로 옮긴다. 창의 OpenGL 에서 부른다 */
void Gl::share() {
  static GLuint from = 0;
  if (!from) glGenFramebuffers(1, &from);
  pane.mine(), pane.size(std::max(1, w), std::max(1, h)), pane.theirs({{0, 0, (double)pane.w, (double)pane.h}});
  glBindFramebuffer(GL_READ_FRAMEBUFFER, from), glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0), glBindFramebuffer(GL_DRAW_FRAMEBUFFER, pane.fbo);
  glDisable(GL_SCISSOR_TEST), glBlitFramebuffer(0, 0, pane.w, pane.h, 0, 0, pane.w, pane.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  if (solid) glColorMask(0, 0, 0, 1), glClearColor(0, 0, 0, 1), glClear(GL_COLOR_BUFFER_BIT), glColorMask(1, 1, 1, 1);
  glBindFramebuffer(GL_FRAMEBUFFER, 0), pane.mine();
}
void readyGl() {
  auto list = std::move(Gl::wet());
  Gl::wet().clear();
  for (Gl *g : list) { g->dirty = false; if (g->rc && g->soft) g->use(), g->melt(); }
  for (Gl *g : list) if (g->rc) g->use(), glFlush();
  mainGl();
  std::erase_if(Ui::doc.panes, [](const Ui::ElP &e) { return !e->glass; });
  Ui::split();
  for (Gl *g : alive) if (Ui::El *e = g->of; e && e->shown && !e->apart && e->inside(Ui::doc.html.get())) { // 메뉴에 섞어 그려야 하는 것
    const bool now = std::find(list.begin(), list.end(), g) != list.end();
    if (!now && e->hold && g->pane.w == g->w && g->pane.h == g->h) continue;
    g->share(), e->hold = g->pane.bmp.get(), e->paint();
  } else if (e && e->apart) e->hold = nullptr;
}
void openGl() {
  maker("WebAssembly", [](const A &) { return V(); }, {}, [](Atom k, const A &a) -> V {
    const auto named = [](const V &v) { const uint8_t *p; size_t n; if (!spanOf(v, p, n)) return string(); return string((const char *)p, n); };
    V out;
    Promise *p = promised(out);
    if (k == A_instantiate) { const V s = staged(named(a[0]), a[1]); if (isUndef(s)) reject(p, error(A_Error, "장면을 열 수 없습니다: " + named(a[0]))); else settle(p, obj({{A_instance, s}})); return out; }
    if (k == A_instantiateStreaming) { // 받은 것(fetch)이 곧 이름이다
      const V imports = a[1];
      then(a[0], fn([p, imports](const A &r) -> V {
        then(inv(r[0], A_arrayBuffer, {}), fn([p, imports](const A &b) -> V { const uint8_t *q; size_t n; const V s = spanOf(b[0], q, n) ? staged(string((const char *)q, n), imports) : V(); if (isUndef(s)) reject(p, error(A_Error, "장면을 열 수 없습니다")); else settle(p, obj({{A_instance, s}})); return V(); }), fn([p](const A &e) -> V { reject(p, e[0]); return V(); }));
        return V();
      }), fn([p](const A &e) -> V { reject(p, e[0]); return V(); }));
      return out;
    }
    typeError("WebAssembly 에 없는 이름");
  });
  offer("nativeGl", fn([](const A &a) -> V { // src/glbridge.js 가 부른다
    Gl *g = hostOf<Gl>(a[0]);
    if (!g) typeError("nativeGl: 그림판이 아닙니다");
    const V me = V(static_cast<Cell *>(g));
    return obj({{A_env, V(static_cast<Cell *>(cell<Tie>(g)))}, {A_put, fn([](const A &a) -> V { return a[0]; })}, {A_del, fn([](const A &a) -> V { return a[0]; })}, {A_settled, fn([me](const A &) -> V { V out; promised(out); wait(hostOf<Gl>(me), me, out); return out; })}});
  }));
}
} // namespace Web

// ------------------------------------------------ 장면들이 부르는 그리기 함수 (cpp/gl.hpp 의 이름)
namespace Nat {
using Web::cur;
static GLuint made(void (*f)(GLsizei, GLuint *)) { GLuint n; f(1, &n); return n; }
int glCreateShader(int type) { return (int)::glCreateShader((GLenum)type); }
void glShaderSource(int sh, const char *a, int an, const char *b, int bn) { const char *s[] = {a, b}; const GLint n[] = {an, bn}; ::glShaderSource((GLuint)sh, 2, s, n), ::glCompileShader((GLuint)sh); }
/** 시험할 때: 만드는 셰이더를 파일로 적어 둔다 (native/test/strict.mjs) */
static void keep(int vs, int fs) {
  static const char *to = getenv("SHADOWS_TEST") ? getenv("SHADOWS_SHADERS") : nullptr;
  static int n = 100;
  if (!to) return;
  for (const int s : {vs, fs}) {
    string t(200000, '\0');
    GLsizei size = 0;
    ::glGetShaderSource((GLuint)s, (GLsizei)t.size(), &size, t.data());
    if (FILE *f = fopen((string(to) + "/" + std::to_string(n) + (s == vs ? "a.vert" : "b.frag")).c_str(), "wb")) fwrite(t.data(), 1, (size_t)size, f), fclose(f);
  }
  n++;
}
int glCreateProgram(int vs, int fs) { keep(vs, fs); const GLuint p = ::glCreateProgram(); ::glAttachShader(p, (GLuint)vs), ::glAttachShader(p, (GLuint)fs), ::glLinkProgram(p); if (cur) cur->fresh[(int)p] = {(GLuint)vs, (GLuint)fs}; return (int)p; }
void glUseProgram(int p) { ::glUseProgram((GLuint)p); }
int glUniformLocation(int p, const char *s, int n) {
  if (const auto f = cur->fresh.find(p); f != cur->fresh.end()) {
    const auto [vs, fs] = f->second;
    cur->fresh.erase(f);
    GLint ok = 0;
    ::glGetProgramiv((GLuint)p, GL_LINK_STATUS, &ok);
    if (!ok) { char b[3][600] = {}; ::glGetShaderInfoLog(vs, 600, nullptr, b[0]), ::glGetShaderInfoLog(fs, 600, nullptr, b[1]), ::glGetProgramInfoLog((GLuint)p, 600, nullptr, b[2]); typeError(string("셰이더 오류: ") + b[0] + " " + b[1] + " " + b[2]); }
  }
  return ::glGetUniformLocation((GLuint)p, string(s, (size_t)n).c_str()) + 1;
}
void glUniform1i(int u, int v) { if (u) ::glUniform1i(u - 1, v); }
void glUniform1f(int u, float v) { if (u) ::glUniform1f(u - 1, v); }
void glUniform2f(int u, float a, float b) { if (u) ::glUniform2f(u - 1, a, b); }
void glUniform3f(int u, float a, float b, float c) { if (u) ::glUniform3f(u - 1, a, b, c); }
void glUniform4f(int u, float a, float b, float c, float d) { if (u) ::glUniform4f(u - 1, a, b, c, d); }
void glUniformMatrix(int u, const float *m) { if (u) ::glUniformMatrix4fv(u - 1, 1, GL_FALSE, m); }
void uniformMatrices(int u, const float *m, int n) { if (u) ::glUniformMatrix4fv(u - 1, n, GL_FALSE, m); }
int glCreateBuffer() { return (int)made(::glGenBuffers); }
void glBindBuffer(int t, int b) { ::glBindBuffer((GLenum)t, (GLuint)b); }
void glBufferData(int t, const void *p, int n, int usage) { ::glBufferData((GLenum)t, n, p, (GLenum)usage); }
void glBufferSubData(int t, int off, const void *p, int n) { ::glBufferSubData((GLenum)t, off, n, p); }
int glCreateVertexArray() { return (int)made(::glGenVertexArrays); }
void glBindVertexArray(int v) { ::glBindVertexArray(v ? (GLuint)v : cur->vao); }
void glVertexAttrib(int loc, int size, int stride, int off, int div) { ::glEnableVertexAttribArray((GLuint)loc), ::glVertexAttribPointer((GLuint)loc, size, GL_FLOAT, GL_FALSE, stride, (void *)(intptr_t)off); if (div) ::glVertexAttribDivisor((GLuint)loc, (GLuint)div); }
void glVertexAttribN(int loc, int size, int type, int stride, int off) { ::glEnableVertexAttribArray((GLuint)loc), ::glVertexAttribPointer((GLuint)loc, size, (GLenum)type, GL_TRUE, stride, (void *)(intptr_t)off); }
static void mark() { if (!cur->bound) cur->touch(); }
void glDrawElementsInstanced(int m, int n, int t, int off, int k) { mark(), ::glDrawElementsInstanced((GLenum)m, n, (GLenum)t, (void *)(intptr_t)off, k); }
void glDrawArraysInstanced(int m, int first, int n, int k) { mark(), ::glDrawArraysInstanced((GLenum)m, first, n, k); }
int glCreateTexture() { GLuint t; ::glGenTextures(1, &t); return (int)t; }
void glDeleteTexture(int t) { const GLuint n = (GLuint)t; ::glDeleteTextures(1, &n); }
void glActiveTexture(int unit) { ::glActiveTexture(GL_TEXTURE0 + (GLenum)unit); }
void glBindTexture(int target, int t) { ::glBindTexture((GLenum)target, (GLuint)t); }
void glTexImage(int lv, int ifmt, int w, int h, int fmt, int type) { ::glTexImage2D(GL_TEXTURE_2D, lv, ifmt, w, h, 0, (GLenum)fmt, (GLenum)type, nullptr); }
/** 0..n 을 grain 씩 떼어 여러 코어가 나누어 한다. 부른 쪽도 함께 하고, 다 끝나야 돌아온다 */
void many(int n, int grain, void (*f)(void *, int, int), void *at) {
  struct Share {
    int n, grain; void (*f)(void *, int, int); void *at; std::atomic<int> next{0};
    void work() { for (int a; (a = next.fetch_add(grain)) < n;) f(at, a, std::min(n, a + grain)); }
  } s{n, grain, f, at};
  static const int cores = std::min(6, (int)std::thread::hardware_concurrency() - 1);
  const int more = std::min(cores, (n + grain - 1) / grain - 1);
  const PTP_WORK w = more > 0 ? CreateThreadpoolWork([](PTP_CALLBACK_INSTANCE, void *p, PTP_WORK) { ((Share *)p)->work(); }, &s, nullptr) : nullptr;
  if (w) for (int i = 0; i < more; i++) SubmitThreadpoolWork(w);
  s.work();
  if (w) WaitForThreadpoolWorkCallbacks(w, TRUE), CloseThreadpoolWork(w); // 아직 시작하지 않은 손은 거둔다
}
void texFloat(int ifmt, int w, int h, const float *p) { ::glTexImage2D(GL_TEXTURE_2D, 0, ifmt, w, h, 0, GL_RGBA, GL_FLOAT, p); }
void glTexParam(int k, int v) { ::glTexParameteri(GL_TEXTURE_2D, (GLenum)k, v); }
void glTexAniso(float v) { static float most = 0; if (!most) ::glGetFloatv(0x84FF, &most); ::glTexParameterf(GL_TEXTURE_2D, ANISOTROPY, std::min(v, most)); }
void glGenerateMipmap() { ::glGenerateMipmap(GL_TEXTURE_2D); }
int glCreateFramebuffer() { return (int)made(::glGenFramebuffers); }
void glDeleteFramebuffer(int f) { const GLuint n = (GLuint)f; ::glDeleteFramebuffers(1, &n); if (cur->bound == n) cur->bound = 0, ::glBindFramebuffer(GL_FRAMEBUFFER, cur->own()); }
void glBindFramebuffer(int t, int f) { ::glBindFramebuffer((GLenum)t, f ? (GLuint)f : cur->own()); if (t == GL_FRAMEBUFFER || t == GL_DRAW_FRAMEBUFFER) cur->bound = (GLuint)f; }
void glFramebufferTexture(int att, int t) { ::glFramebufferTexture2D(GL_FRAMEBUFFER, (GLenum)att, GL_TEXTURE_2D, (GLuint)t, 0); }
int glCreateRenderbuffer() { return (int)made(::glGenRenderbuffers); }
void glDeleteRenderbuffer(int r) { const GLuint n = (GLuint)r; ::glDeleteRenderbuffers(1, &n); }
void glRenderbufferStorage(int r, int samples, int fmt, int w, int h) { ::glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)r), ::glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples ? Web::samplesOf((GLenum)fmt, samples) : 0, (GLenum)fmt, w, h); }
void glFramebufferRenderbuffer(int att, int r) { ::glFramebufferRenderbuffer(GL_FRAMEBUFFER, (GLenum)att, GL_RENDERBUFFER, (GLuint)r); }
void glDrawBuffers(int n) { static const GLenum all[] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT0 + 1, GL_COLOR_ATTACHMENT0 + 2, GL_COLOR_ATTACHMENT0 + 3}, none = GL_NONE; n ? ::glDrawBuffers(n, all) : ::glDrawBuffers(1, &none); }
void glBlit(int src, int dst, int w, int h) { ::glBindFramebuffer(GL_READ_FRAMEBUFFER, src ? (GLuint)src : cur->own()), ::glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dst ? (GLuint)dst : cur->own()), ::glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST), cur->bound = (GLuint)dst; mark(); }
void glViewport(int w, int h) { ::glViewport(0, 0, w, h); }
void glEnable(int c) { ::glEnable((GLenum)c); }
void glDisable(int c) { ::glDisable((GLenum)c); }
void glDepthMask(int v) { ::glDepthMask((GLboolean)!!v); }
void glColorMask(int v) { const GLboolean b = (GLboolean)!!v; ::glColorMask(b, b, b, b); }
void glBlendFunc(int s, int d) { ::glBlendFunc((GLenum)s, (GLenum)d); }
void glCullFace(int m) { ::glCullFace((GLenum)m); }
void glPolygonOffset(float a, float b) { ::glPolygonOffset(a, b); }
void glClear(float r, float g, float b, float a, int mask) { mark(), ::glClearColor(r, g, b, a), ::glClear((GLbitfield)mask); }
} // namespace Nat
