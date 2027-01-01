#include "window.hpp"

// 그래픽카드가 둘인 컴퓨터에서 빠른 쪽을 쓰게 한다
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace Window {
HWND hwnd = nullptr;
HDC dc = nullptr;
HGLRC gl = nullptr;
int lift = 0;
void (*loaded)() = nullptr;
string card;
static PFNWGLSWAPINTERVALEXTPROC swapInterval = nullptr;

static HGLRC basic(HDC d) {
  PIXELFORMATDESCRIPTOR p{};
  p.nSize = sizeof p, p.nVersion = 1, p.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, p.iPixelType = PFD_TYPE_RGBA, p.cColorBits = 24;
  SetPixelFormat(d, ChoosePixelFormat(d, &p), &p);
  HGLRC c = wglCreateContext(d);
  wglMakeCurrent(d, c);
  return c;
}

void open(const wchar_t *title, int w, int h, bool show, WNDPROC proc) {
  const HINSTANCE app = GetModuleHandleW(nullptr);
  WNDCLASSEXW k{};
  k.cbSize = sizeof k, k.style = CS_OWNDC | CS_DBLCLKS, k.lpfnWndProc = proc ? proc : DefWindowProcW, k.hInstance = app, k.lpszClassName = L"SHADOWS.Window", k.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
  k.hIcon = (HICON)LoadImageW(app, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED), k.hIconSm = (HICON)LoadImageW(app, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_SHARED);
  RegisterClassExW(&k);
  // 새 판을 청하는 함수를 얻으려고, 잠깐 쓰고 버리는 창을 먼저 만든다
  HWND tmp = CreateWindowExW(0, L"SHADOWS.Window", L"", WS_POPUP, 0, 0, 8, 8, nullptr, nullptr, app, nullptr);
  HDC td = GetDC(tmp);
  HGLRC tc = basic(td);
  const auto choose = (PFNWGLCHOOSEPIXELFORMATARBPROC)(void *)wglGetProcAddress("wglChoosePixelFormatARB");
  const auto create = (PFNWGLCREATECONTEXTATTRIBSARBPROC)(void *)wglGetProcAddress("wglCreateContextAttribsARB");
  if (!choose || !create) throw std::runtime_error("그래픽 드라이버가 OpenGL 4.3을 지원하지 않습니다.");
  RECT r{0, 0, w, h};
  const DWORD style = show ? WS_OVERLAPPEDWINDOW : WS_POPUP;
  if (show) AdjustWindowRect(&r, style, FALSE);
  hwnd = CreateWindowExW(0, L"SHADOWS.Window", title, style, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, app, nullptr);
  dc = GetDC(hwnd);
  const int want[] = {WGL_DRAW_TO_WINDOW_ARB, 1, WGL_SUPPORT_OPENGL_ARB, 1, WGL_DOUBLE_BUFFER_ARB, 1, WGL_PIXEL_TYPE_ARB, WGL_TYPE_RGBA_ARB, WGL_COLOR_BITS_ARB, 24, WGL_ALPHA_BITS_ARB, 8, WGL_SWAP_METHOD_ARB, WGL_SWAP_EXCHANGE_ARB, 0};
  int fmt = 0;
  UINT n = 0;
  PIXELFORMATDESCRIPTOR p{};
  if (!choose(dc, want, nullptr, 1, &fmt, &n) || !n) throw std::runtime_error("화면의 형식을 고르지 못했습니다.");
  DescribePixelFormat(dc, fmt, sizeof p, &p), SetPixelFormat(dc, fmt, &p);
  const int ask[] = {WGL_CONTEXT_MAJOR_VERSION_ARB, 4, WGL_CONTEXT_MINOR_VERSION_ARB, 3, WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0};
  gl = create(dc, nullptr, ask);
  if (!gl) throw std::runtime_error("그래픽 드라이버가 OpenGL 4.3을 지원하지 않습니다.");
  wglMakeCurrent(dc, gl), wglDeleteContext(tc), ReleaseDC(tmp, td), DestroyWindow(tmp);
  for (const GLenum k : {GL_VENDOR, GL_RENDERER, GL_VERSION}) if (const auto t = (const char *)glGetString(k)) card += (card.empty() ? "" : " | ") + string(t);
  glLoadAll();
  if (loaded) loaded();
  swapInterval = (PFNWGLSWAPINTERVALEXTPROC)(void *)wglGetProcAddress("wglSwapIntervalEXT");
}
void present() { SwapBuffers(dc); }
void vsync(int n) { if (swapInterval) swapInterval(n); }
} // namespace Window
