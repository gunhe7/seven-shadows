// Direct2D 로 그린 판을 OpenGL 의 그림으로 쓴다. 그래픽카드 안에서 바로 건네므로 베끼는 시간이 들지 않는다
#include "panel.hpp"

namespace {
PFNWGLDXOPENDEVICENVPROC openDevice;
PFNWGLDXREGISTEROBJECTNVPROC joinObject;
PFNWGLDXUNREGISTEROBJECTNVPROC partObject;
PFNWGLDXLOCKOBJECTSNVPROC lockObjects;
PFNWGLDXUNLOCKOBJECTSNVPROC unlockObjects;
HANDLE shared = nullptr;
Program plain, soft, over;
GLuint empty = 0;
std::unordered_map<GLuint, Glass *> all;
struct { Tex t; GLuint f = 0; } mid[2];

GLuint part(GLenum kind, const char *src) {
  const GLuint s = glCreateShader(kind);
  glShaderSource(s, 1, &src, nullptr), glCompileShader(s);
  return s;
}
Program make(const char *frag) {
  static const char *VERT = "#version 430 core\nout vec2 uv; void main() { vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0; uv = p; gl_Position = vec4(p * 2.0 - 1.0, 0, 1); }";
  Program p;
  p.id = glCreateProgram();
  glAttachShader(p.id, part(GL_VERTEX_SHADER, VERT)), glAttachShader(p.id, part(GL_FRAGMENT_SHADER, frag)), glLinkProgram(p.id);
  for (const char *n : {"t", "k", "d", "s"}) p.u[n] = glGetUniformLocation(p.id, n);
  return p;
}
} // namespace

void Glass::size(int nw, int nh) {
  if (nw == w && nh == h && tx) return;
  if (link) { theirs({}), unlockObjects(shared, 1, &link), partObject(shared, link), link = nullptr; }
  if (tex) all.erase(tex), glDeleteTextures(1, &tex);
  w = nw, h = nh, lent = false, copy = nullptr;
  D3D11_TEXTURE2D_DESC d{};
  d.Width = w, d.Height = h, d.MipLevels = d.ArraySize = 1, d.Format = DXGI_FORMAT_B8G8R8A8_UNORM, d.SampleDesc.Count = 1, d.Usage = D3D11_USAGE_DEFAULT, d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
  Draw::d3d->CreateTexture2D(&d, nullptr, tx.out());
  Ref<IDXGISurface> face;
  tx->QueryInterface(__uuidof(IDXGISurface), (void **)face.out());
  Draw::context()->CreateBitmapFromDxgiSurface(face.get(), D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96), bmp.out());
  glGenTextures(1, &tex), glBindTexture(GL_TEXTURE_2D, tex), all[tex] = this;
  if (shared) link = joinObject(shared, tx.get(), tex, GL_TEXTURE_2D, drawn ? WGL_ACCESS_READ_WRITE_NV : WGL_ACCESS_READ_ONLY_NV);
  if (link) theirs({});
  if (link) dress(); else if (!copy) alone();
}
/** 함께 쓸 수 없으면 바뀐 곳만 베껴 온다 */
void Glass::alone() {
  if (link) all.erase(tex), partObject(shared, link), link = nullptr, glDeleteTextures(1, &tex), glGenTextures(1, &tex), all[tex] = this;
  lent = false;
  glBindTexture(GL_TEXTURE_2D, tex), glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
  D3D11_TEXTURE2D_DESC d{};
  tx->GetDesc(&d), d.Usage = D3D11_USAGE_STAGING, d.BindFlags = 0, d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
  Draw::d3d->CreateTexture2D(&d, nullptr, copy.out()), dress();
}
void Glass::dress() {
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  if (drawn) { if (fbo) glDeleteFramebuffers(1, &fbo); fbo = makeFbo({tex}), glBindFramebuffer(GL_FRAMEBUFFER, 0); }
}
void Glass::mine() {
  if (link && lent) unlockObjects(shared, 1, &link), lent = false;
  if (link || !drawn || !tex) return;
  vector<u8> px((size_t)w * h * 4);
  glBindTexture(GL_TEXTURE_2D, tex), glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, px.data());
  Draw::d3dc->UpdateSubresource(tx.get(), 0, nullptr, px.data(), w * 4, 0);
}
void Glass::theirs(const vector<Ui::Rect> &at) {
  vector<Ui::Rect> list = at;
  if (link) {
    if (lent) return;
    if (Panel::apart < 2 && lockObjects(shared, 1, &link)) { lent = true; return; }
    alone(), list = {{0, 0, (double)w, (double)h}};
  }
  if (drawn) return;
  for (const Ui::Rect &r : list) {
    const int x = std::clamp((int)floor(r.x), 0, w), y = std::clamp((int)floor(r.y), 0, h), x1 = std::clamp((int)ceil(r.x + r.w), 0, w), y1 = std::clamp((int)ceil(r.y + r.h), 0, h);
    if (x1 <= x || y1 <= y) continue;
    const D3D11_BOX b{(UINT)x, (UINT)y, 0, (UINT)x1, (UINT)y1, 1};
    Draw::d3dc->CopySubresourceRegion(copy.get(), 0, x, y, 0, tx.get(), 0, &b);
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(Draw::d3dc->Map(copy.get(), 0, D3D11_MAP_READ, 0, &m))) continue;
    glBindTexture(GL_TEXTURE_2D, tex), glPixelStorei(GL_UNPACK_ROW_LENGTH, m.RowPitch / 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, x1 - x, y1 - y, GL_BGRA, GL_UNSIGNED_BYTE, (const u8 *)m.pData + (size_t)y * m.RowPitch + x * 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0), Draw::d3dc->Unmap(copy.get(), 0);
  }
}
Glass *Glass::of(GLuint tex) { const auto i = all.find(tex); return i == all.end() ? nullptr : i->second; }
Glass::~Glass() { if (link) { if (lent) unlockObjects(shared, 1, &link); partObject(shared, link); } if (tex) glDeleteTextures(1, &tex); }

namespace Panel {
int apart = 0;
void init(const Pack &) {
  openDevice = (PFNWGLDXOPENDEVICENVPROC)(void *)wglGetProcAddress("wglDXOpenDeviceNV"), joinObject = (PFNWGLDXREGISTEROBJECTNVPROC)(void *)wglGetProcAddress("wglDXRegisterObjectNV"), partObject = (PFNWGLDXUNREGISTEROBJECTNVPROC)(void *)wglGetProcAddress("wglDXUnregisterObjectNV");
  lockObjects = (PFNWGLDXLOCKOBJECTSNVPROC)(void *)wglGetProcAddress("wglDXLockObjectsNV"), unlockObjects = (PFNWGLDXUNLOCKOBJECTSNVPROC)(void *)wglGetProcAddress("wglDXUnlockObjectsNV");
  if (apart != 1 && openDevice && joinObject && partObject && lockObjects && unlockObjects) shared = openDevice(Draw::d3d.get());
  glGenVertexArrays(1, &empty);
  plain = make("#version 430 core\nuniform sampler2D t; uniform float k; in vec2 uv; out vec4 o; void main() { o = texture(t, vec2(uv.x, 1.0 - uv.y)) * k; }");
  over = make("#version 430 core\nuniform sampler2D t; uniform float k; in vec2 uv; out vec4 o; void main() { o = texture(t, uv) * k; }");
  soft = make("#version 430 core\nuniform sampler2D t; uniform vec2 d; uniform float s; in vec2 uv; out vec4 o; void main() { vec4 c = vec4(0); float a = 0.0; int n = int(ceil(s * 3.0)); for (int i = -n; i <= n; i++) { float w = exp(-0.5 * float(i * i) / (s * s)); c += texture(t, uv + d * float(i)) * w; a += w; } o = vec4((c / a).rgb, 1); }");
}
static void ready() { glDisable(GL_DEPTH_TEST), glDisable(GL_CULL_FACE), glDisable(GL_SCISSOR_TEST), glDepthMask(GL_FALSE), glBindVertexArray(empty); }
static void put(const Program &p, GLuint tex, double alpha) {
  ready(), glEnable(GL_BLEND), glBlendEquation(GL_FUNC_ADD), glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  p.use(), p.f1("k", alpha), p.i1("t", 0), bindTex(0, tex), glDrawArrays(GL_TRIANGLES, 0, 3);
  glDisable(GL_BLEND), glDepthMask(GL_TRUE);
}
void lay(GLuint tex, double alpha) { put(plain, tex, alpha); }
void hang(GLuint tex, const Ui::Rect &r, int H, double alpha, bool upright) {
  GLint was[4];
  glGetIntegerv(GL_VIEWPORT, was), glViewport(was[0] + (int)r.x, was[1] + H - (int)(r.y + r.h), (int)r.w, (int)r.h), put(upright ? plain : over, tex, alpha), glViewport(was[0], was[1], was[2], was[3]);
}
void haze(const Ui::Rect &at, int w, int h, double s, double alpha) {
  const int x0 = std::clamp((int)at.x, 0, w), y0 = std::clamp((int)at.y, 0, h), x1 = std::clamp((int)(at.x + at.w), 0, w), y1 = std::clamp((int)(at.y + at.h), 0, h);
  if (x1 <= x0 || y1 <= y0) return;
  const int hw = std::max(1, w / 2), hh = std::max(1, h / 2); // 반으로 줄여 흐린다. 번지는 것이라 차이가 보이지 않는다
  GLint v[4];
  glGetIntegerv(GL_VIEWPORT, v);
  if (mid[0].t.w != hw || mid[0].t.h != hh) for (auto &m : mid) { if (m.f) glDeleteFramebuffers(1, &m.f), glDeleteTextures(1, &m.t.id); m.t = makeTex(hw, hh, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE), m.f = makeFbo({m.t.id}); }
  ready(), glDisable(GL_BLEND);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, 0), glReadBuffer(GL_BACK), glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mid[0].f), glBlitFramebuffer(v[0], v[1], v[0] + w, v[1] + h, 0, 0, hw, hh, GL_COLOR_BUFFER_BIT, GL_LINEAR);
  soft.use(), soft.i1("t", 0), soft.f1("s", std::max(0.3, s / 2)), glViewport(0, 0, hw, hh);
  glBindFramebuffer(GL_FRAMEBUFFER, mid[1].f), bindTex(0, mid[0].t.id), soft.f2("d", 1.0 / hw, 0), glDrawArrays(GL_TRIANGLES, 0, 3);
  glBindFramebuffer(GL_FRAMEBUFFER, mid[0].f), bindTex(0, mid[1].t.id), soft.f2("d", 0, 1.0 / hh), glDrawArrays(GL_TRIANGLES, 0, 3);
  glBindFramebuffer(GL_FRAMEBUFFER, 0), glViewport(v[0], v[1], v[2], v[3]);
  ready(), glEnable(GL_SCISSOR_TEST), glScissor(v[0] + x0, v[1] + h - y1, x1 - x0, y1 - y0);
  glEnable(GL_BLEND), glBlendEquation(GL_FUNC_ADD), glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  over.use(), over.f1("k", alpha), over.i1("t", 0), bindTex(0, mid[0].t.id), glDrawArrays(GL_TRIANGLES, 0, 3);
  glDisable(GL_BLEND), glDisable(GL_SCISSOR_TEST), glDepthMask(GL_TRUE);
}
} // namespace Panel
