// 다른 회사의 그래픽카드에서도 셰이더가 번역되는지 본다. 문법을 엄격하게 따지는 Mesa 의 OpenGL 에 하나씩 넣어 본다 (32비트 프로그램. native/test/strict.mjs 가 쓴다)
//   strict.exe <Mesa 의 DLL> <셰이더들이 있는 폴더>
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
int main(int, char **a) {
  _putenv("MESA_GL_VERSION_OVERRIDE=4.3"), _putenv("MESA_GLSL_VERSION_OVERRIDE=430"), _putenv("GALLIUM_DRIVER=llvmpipe");
  const HMODULE m = LoadLibraryA(a[1]);
  if (!m) return printf("DLL 을 열지 못함 %lu\n", GetLastError()), 2;
  const auto choose = (int(WINAPI *)(HDC, const PIXELFORMATDESCRIPTOR *))(void *)GetProcAddress(m, "wglChoosePixelFormat");
  const auto set = (BOOL(WINAPI *)(HDC, int, const PIXELFORMATDESCRIPTOR *))(void *)GetProcAddress(m, "wglSetPixelFormat");
  const auto create = (HGLRC(WINAPI *)(HDC))(void *)GetProcAddress(m, "wglCreateContext");
  const auto use = (BOOL(WINAPI *)(HDC, HGLRC))(void *)GetProcAddress(m, "wglMakeCurrent");
  const auto find = (PROC(WINAPI *)(LPCSTR))(void *)GetProcAddress(m, "wglGetProcAddress");
  const auto text = (const GLubyte *(APIENTRY *)(GLenum))(void *)GetProcAddress(m, "glGetString");
  const HWND w = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
  const HDC dc = GetDC(w);
  PIXELFORMATDESCRIPTOR p{};
  p.nSize = sizeof p, p.nVersion = 1, p.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, p.cColorBits = 24;
  set(dc, choose(dc, &p), &p);
  const HGLRC c = create(dc);
  if (!c || !use(dc, c)) return printf("OpenGL 을 열지 못함\n"), 2;
  printf("%s | GL %s | GLSL %s\n", text(GL_RENDERER), text(GL_VERSION), text(GL_SHADING_LANGUAGE_VERSION));
#define F(T, n) const auto n = (T)(void *)find(#n);
  F(PFNGLCREATESHADERPROC, glCreateShader) F(PFNGLSHADERSOURCEPROC, glShaderSource) F(PFNGLCOMPILESHADERPROC, glCompileShader) F(PFNGLGETSHADERIVPROC, glGetShaderiv) F(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)
  F(PFNGLGETACTIVEUNIFORMPROC, glGetActiveUniform) F(PFNGLCREATEPROGRAMPROC, glCreateProgram) F(PFNGLATTACHSHADERPROC, glAttachShader) F(PFNGLLINKPROGRAMPROC, glLinkProgram) F(PFNGLGETPROGRAMIVPROC, glGetProgramiv) F(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)
  std::vector<std::string> list;
  WIN32_FIND_DATAA d;
  const HANDLE h = FindFirstFileA((std::string(a[2]) + "\\*.*").c_str(), &d);
  if (h != INVALID_HANDLE_VALUE) do if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) list.push_back(d.cFileName); while (FindNextFileA(h, &d));
  std::sort(list.begin(), list.end());
  int bad = 0, n = 0, links = 0, most = 0, pics = 0;
  GLuint vert = 0;
  std::string was;
  for (const std::string &f : list) {
    std::string s;
    if (FILE *q = fopen((std::string(a[2]) + "\\" + f).c_str(), "rb")) { char b[65536]; for (size_t k; (k = fread(b, 1, sizeof b, q));) s.append(b, k); fclose(q); }
    const bool v = f.find(".vert") != std::string::npos;
    const GLuint id = glCreateShader(v ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER);
    const char *t = s.c_str();
    glShaderSource(id, 1, &t, nullptr), glCompileShader(id);
    GLint ok = 0;
    char log[4096] = "";
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok), glGetShaderInfoLog(id, sizeof log, nullptr, log), n++;
    if (!ok) bad++, printf("틀림 %s: %.600s\n", f.c_str(), log);
    if (v) { vert = ok ? id : 0, was = f; continue; }
    if (!vert || !ok) continue;
    const GLuint g = glCreateProgram();
    glAttachShader(g, vert), glAttachShader(g, id), glLinkProgram(g), glGetProgramiv(g, GL_LINK_STATUS, &ok), glGetProgramInfoLog(g, sizeof log, nullptr, log), links++;
    if (!ok) { bad++, printf("잇지 못함 %s + %s: %.600s\n", was.c_str(), f.c_str(), log); continue; }
    GLint many = 0, size = 0, sum = 0, tex = 0;
    glGetProgramiv(g, GL_ACTIVE_UNIFORMS, &many);
    for (GLint i = 0; i < many; i++) {
      GLenum t = 0;
      char name[128];
      glGetActiveUniform(g, (GLuint)i, sizeof name, nullptr, &size, &t, name);
      if (t == GL_SAMPLER_2D || t == GL_SAMPLER_2D_SHADOW || t == GL_SAMPLER_CUBE || t == GL_SAMPLER_3D || t == GL_SAMPLER_2D_ARRAY) tex += size;
      sum += size * (t == GL_FLOAT_MAT4 ? 16 : t == GL_FLOAT_MAT3 ? 12 : 4); // 카드는 네 칸씩 센다
    }
    most = std::max(most, (int)sum), pics = std::max(pics, (int)tex);
    if (sum > 4096 || tex > 16) bad++, printf("너무 많이 씀 %s: 유니폼 %d, 그림 %d\n", f.c_str(), sum, tex);
  }
  printf("셰이더 %d개, 이은 것 %d벌, 유니폼은 많아야 %d칸, 그림은 많아야 %d장, 틀린 것 %d\n", n, links, most, pics, bad), fflush(stdout);
  TerminateProcess(GetCurrentProcess(), bad ? 1 : 0);
}
