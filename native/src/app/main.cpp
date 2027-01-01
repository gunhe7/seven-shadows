// 윈도우의 창: 키와 마우스를 받고, 모니터의 박자에 맞춰 게임 코드를 돌리고 화면을 그려 내보낸다
#include "app.hpp"
#include "pass.hpp"
#include "../host/host.hpp"
#include "../host/store.hpp"
#include "../net/care.hpp"
#include "../net/net.hpp"
#include "../net/peer.hpp"
#include "../net/web.hpp"
#include "../ui/draw.hpp"
#include "../ui/input.hpp"
#include "../ui/panel.hpp"
#include "../ui/window.hpp"
#include <commctrl.h>
#include <deque>
#include <dwmapi.h>
#include <dxgi1_2.h>
#include <imm.h>
#include <shellapi.h>
#include <windowsx.h>
#if __has_include("seal.hpp")
#include "seal.hpp"
#else
#define SEAL_PAK ""
#endif

extern double (*nowMs)();
using Ui::El;
using Ui::ElP;
void (*afterFrame)(double now) = nullptr; // 시험할 때 장면마다 부르는 것 (native/test/drive.cpp)
void (*inkSeen)(const vector<Ui::Rect> &) = nullptr; // 시험할 때: 새로 칠한 곳들
double laps[8];                           // 한 장면의 마디마다 든 시간의 합 (ms)
static void lap(int i) { static double was = 0; if (!afterFrame) return; const double t = nowMs(); if (i >= 0) laps[i] += t - was; was = t; }
static const wchar_t *TITLE = L"SHADOWS";
static std::wstring folder;          // 프로그램이 있는 곳
static const char *trial = nullptr;  // 새 버전 받기를 시험할 때: 진짜 주소 대신 볼 곳
static double ratio = 1;
static int W = 0, H = 0;
static bool leaving = false, shown = false, sized = false, afresh = false, opened = false;

// ------------------------------------------------ 창의 모습
static RECT room{}; // 창으로 볼 때의 자리
static void remember() {
  Json j = Json::object();
  j.set("full", App::wide), j.set("x", (int)room.left), j.set("y", (int)room.top), j.set("w", (int)(room.right - room.left)), j.set("h", (int)(room.bottom - room.top)), Web::Store::set("app-window", j.dump());
}
/** 전체 화면은 모니터보다 한 줄 길게 놓는다. 꼭 맞게 놓으면 그래픽 드라이버가 화면을 통째로 차지해서, 켜질 때 모니터가 깜박이고 화면 캡처에는 멈춘 그림이 찍힌다 */
static void place(bool full) {
  if (afterFrame) { App::wide = full; return; } // 시험하는 창은 화면 밖에 그대로 둔다
  const HWND w = Window::hwnd;
  if (full) {
    if (!App::wide && shown) { WINDOWPLACEMENT p{sizeof p}; GetWindowPlacement(w, &p), GetWindowRect(w, &room); if (p.showCmd != SW_SHOWNORMAL) room = p.rcNormalPosition; }
    MONITORINFO m{sizeof m};
    GetMonitorInfoW(MonitorFromRect(&room, MONITOR_DEFAULTTONEAREST), &m);
    SetWindowLongPtrW(w, GWL_STYLE, WS_POPUP | (shown ? WS_VISIBLE : 0));
    SetWindowPos(w, HWND_TOP, m.rcMonitor.left, m.rcMonitor.top, m.rcMonitor.right - m.rcMonitor.left, m.rcMonitor.bottom - m.rcMonitor.top + 1, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
  } else {
    SetWindowLongPtrW(w, GWL_STYLE, WS_OVERLAPPEDWINDOW | (shown ? WS_VISIBLE : 0));
    SetWindowPos(w, HWND_TOP, room.left, room.top, room.right - room.left, room.bottom - room.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
  }
  App::wide = full, Window::lift = full, sized = true;
}
static void tellWindow(const char *type) { Ui::Event e; e.type = type, Ui::heard(nullptr, 2, e, false); }
namespace App {
bool wide = false, focused = true;
std::wstring home() { return folder; }
void full(bool on) { if (on != wide) place(on), remember(), tellWindow("fullscreenchange"); }
void link(const string &url) { if (!afterFrame && url.starts_with("https://")) ShellExecuteW(nullptr, L"open", std::wstring(url.begin(), url.end()).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
void quit() { if (leaving) return; leaving = true, tellWindow("pagehide"), Ui::after(250, [] { ShowWindow(Window::hwnd, SW_HIDE), PostQuitMessage(0); }); } // 상대에게 나간다는 말이 갈 틈을 준다. 장면을 그리는 도중이라 창은 숨기기만 한다 (없애면 그래픽 드라이버가 죽는다)
void again() { if (!leaving) afresh = true, quit(); }
} // namespace App
/** 숨겨 두었던 창을 보인다. 첫 장면이 그려질 때까지 빈 창이 비치지 않게, 검게 칠한 다음에 가린 것을 걷는다 */
static void show() {
  if (shown) return;
  const auto cloak = [](BOOL on) { DwmSetWindowAttribute(Window::hwnd, 13 /* DWMWA_CLOAK */, &on, sizeof on); };
  shown = true, cloak(TRUE), ShowWindow(Window::hwnd, SW_SHOW), SetForegroundWindow(Window::hwnd);
  glBindFramebuffer(GL_FRAMEBUFFER, 0), glClearColor(0, 0, 0, 1), glClear(GL_COLOR_BUFFER_BIT), Window::present(), DwmFlush(), cloak(FALSE);
}

// ------------------------------------------------ 커서와 말풍선
static HCURSOR cursorOf(const string &css) {
  const auto is = [&](std::initializer_list<const char *> l) { for (const char *s : l) if (css == s) return true; return false; };
  return LoadCursorW(nullptr, is({"pointer", "grab"}) ? IDC_HAND : is({"grabbing", "move"}) ? IDC_SIZEALL : css == "text" ? IDC_IBEAM : is({"not-allowed", "no-drop"}) ? IDC_NO : is({"ew-resize", "col-resize"}) ? IDC_SIZEWE : is({"ns-resize", "row-resize"}) ? IDC_SIZENS : css == "crosshair" ? IDC_CROSS : css == "wait" ? IDC_WAIT : css == "help" ? IDC_HELP : IDC_ARROW);
}
static void showCursor() { SetCursor(Ui::cursor() == "none" ? nullptr : cursorOf(Ui::cursor())); }
/** title 이 적힌 것 위에 잠깐 머물면 윈도우의 말풍선을 띄운다 */
static void bubble(double now) {
  static HWND tip = nullptr;
  static string text;
  static double since = 0, x = 0, y = 0;
  static bool up = false;
  static std::wstring wide;
  if (afterFrame) return;
  El *e = App::focused && !Ui::buttons() ? Ui::pick(Ui::mouseX(), Ui::mouseY()) : nullptr;
  while (e && e->attr("title").empty()) e = e->parent;
  const string t = e ? e->attr("title") : "";
  TTTOOLINFOW q{};
  q.cbSize = TTTOOLINFOW_V1_SIZE, q.uFlags = TTF_TRACK | TTF_ABSOLUTE, q.hwnd = Window::hwnd, q.uId = 1;
  if (t != text) { text = t, since = now; if (up) SendMessageW(tip, TTM_TRACKACTIVATE, FALSE, (LPARAM)&q), up = false; }
  if (x != Ui::mouseX() || y != Ui::mouseY()) { x = Ui::mouseX(), y = Ui::mouseY(); if (!up) since = now; }
  if (text.empty() || up || now - since < 500) return;
  wide.resize(MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0)), MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), wide.data(), (int)wide.size());
  q.lpszText = wide.data();
  if (!tip) {
    tip = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TRANSPARENT, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, 0, 0, 0, 0, Window::hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(tip, TTM_SETMAXTIPWIDTH, 0, 400), SendMessageW(tip, TTM_ADDTOOLW, 0, (LPARAM)&q);
  } else SendMessageW(tip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&q);
  POINT p;
  GetCursorPos(&p), SendMessageW(tip, TTM_TRACKPOSITION, 0, MAKELPARAM(p.x + 2, p.y + 21)), SendMessageW(tip, TTM_TRACKACTIVATE, TRUE, (LPARAM)&q), up = true;
}

// ------------------------------------------------ 키와 마우스
/** 자판의 자리 -> 웹의 이름. 한글 자판이든 영문 자판이든 같다 */
static string codeOf(LPARAM l) {
  const int s = l >> 16 & 0xFF;
  static const char *PLAIN[] = {"", "Escape", "Digit1", "Digit2", "Digit3", "Digit4", "Digit5", "Digit6", "Digit7", "Digit8", "Digit9", "Digit0", "Minus", "Equal", "Backspace", "Tab", "KeyQ", "KeyW", "KeyE", "KeyR", "KeyT", "KeyY", "KeyU", "KeyI", "KeyO", "KeyP", "BracketLeft", "BracketRight", "Enter", "ControlLeft", "KeyA", "KeyS", "KeyD", "KeyF", "KeyG", "KeyH", "KeyJ", "KeyK", "KeyL", "Semicolon", "Quote", "Backquote", "ShiftLeft", "Backslash", "KeyZ", "KeyX", "KeyC", "KeyV", "KeyB", "KeyN", "KeyM", "Comma", "Period", "Slash", "ShiftRight", "NumpadMultiply", "AltLeft", "Space", "CapsLock", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "Pause", "ScrollLock", "Numpad7", "Numpad8", "Numpad9", "NumpadSubtract", "Numpad4", "Numpad5", "Numpad6", "NumpadAdd", "Numpad1", "Numpad2", "Numpad3", "Numpad0", "NumpadDecimal", "", "", "IntlBackslash", "F11", "F12"};
  if (l >> 24 & 1) switch (s) {
    case 0x1C: return "NumpadEnter"; case 0x1D: return "ControlRight"; case 0x35: return "NumpadDivide"; case 0x37: return "PrintScreen"; case 0x38: return "AltRight"; case 0x45: return "NumLock"; case 0x47: return "Home"; case 0x48: return "ArrowUp"; case 0x49: return "PageUp";
    case 0x4B: return "ArrowLeft"; case 0x4D: return "ArrowRight"; case 0x4F: return "End"; case 0x50: return "ArrowDown"; case 0x51: return "PageDown"; case 0x52: return "Insert"; case 0x53: return "Delete"; default: return "";
  }
  return s < (int)std::size(PLAIN) ? PLAIN[s] : "";
}
static bool down(int vk) { return GetKeyState(vk) < 0; }
static struct { bool any = false; double x = 0, y = 0; } moved; // 한 장면에 여러 번 움직여도 마지막 자리만 본다
static void flush() { if (moved.any) moved.any = false, Ui::moved(moved.x, moved.y); }
static void press(int b, LPARAM l, bool on, int clicks) {
  flush();
  const double x = GET_X_LPARAM(l) / ratio, y = GET_Y_LPARAM(l) / ratio;
  if (on) SetCapture(Window::hwnd), Ui::pressed(b, x, y, clicks); else Ui::released(b, x, y);
  if (!on && !Ui::buttons()) ReleaseCapture();
}
static void compose(LPARAM what) {
  const HIMC c = ImmGetContext(Window::hwnd);
  if (!c) return;
  const auto text = [&](DWORD k) { std::wstring s(std::max(0L, ImmGetCompositionStringW(c, k, nullptr, 0)) / 2, 0); ImmGetCompositionStringW(c, k, s.data(), (DWORD)s.size() * 2); return s; };
  if (what & GCS_RESULTSTR) Ui::typed(text(GCS_RESULTSTR));
  if (what & GCS_COMPSTR) Ui::composed(text(GCS_COMPSTR));
  double x, y, h;
  if (Ui::caret(x, y, h)) { CANDIDATEFORM f{0, CFS_CANDIDATEPOS, {(int)(x * ratio), (int)((y + h) * ratio)}, {}}; ImmSetCandidateWindow(c, &f); }
  ImmReleaseContext(Window::hwnd, c);
}
static void frame();
/** 하는 동안에는 뒤에서 바쁜 다른 프로그램에 밀리지 않게 한 단계 앞세운다 (프로세서와 그래픽카드) */
static void eager(bool on) {
  SetPriorityClass(GetCurrentProcess(), on ? ABOVE_NORMAL_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS);
  static const auto set = (LONG(APIENTRY *)(HANDLE, int))(void *)GetProcAddress(GetModuleHandleW(L"gdi32.dll"), "D3DKMTSetProcessSchedulingPriorityClass");
  const LONG r = set ? set(GetCurrentProcess(), on ? 3 : 2) : -1; // 0 쉴 때 ... 2 보통, 3 보통보다 위, 4 높음
  if (afterFrame) fprintf(stderr, "앞세움 %d: %lx\n", on, r);
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l) {
  if (!opened) return DefWindowProcW(w, m, a, l);
  switch (m) {
    case WM_CLOSE: if (leaving) PostQuitMessage(0); App::quit(); return 0;
    case WM_DESTROY: return PostQuitMessage(0), 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: ValidateRect(w, nullptr); return 0;
    case WM_SIZE: sized = true; return 0;
    case WM_DPICHANGED: { const RECT &r = *(RECT *)l; if (!App::wide) SetWindowPos(w, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE); sized = true; return 0; }
    case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize = {(LONG)(1100 * ratio), (LONG)(680 * ratio)}; return 0;
    case WM_ENTERSIZEMOVE: SetTimer(w, 1, 15, nullptr); return 0; // 창을 끄는 동안에도 게임이 이어진다
    case WM_EXITSIZEMOVE: KillTimer(w, 1); if (!App::wide) GetWindowRect(w, &room), remember(); return 0;
    case WM_TIMER: if (a == 1) frame(); return 0;
    case WM_SETFOCUS: eager(true), App::focused = true, tellWindow("focus"); return 0;
    case WM_KILLFOCUS: eager(false), App::focused = false, moved.any = false, Ui::away(), tellWindow("blur"); return 0;
    case WM_SETCURSOR: if (LOWORD(l) != HTCLIENT) break; showCursor(); return TRUE;
    case WM_MOUSEMOVE: moved = {true, GET_X_LPARAM(l) / ratio, GET_Y_LPARAM(l) / ratio}; { TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, w, 0}; TrackMouseEvent(&t); } return 0;
    case WM_MOUSELEAVE: moved.any = false; if (!Ui::buttons()) Ui::away(); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: press(0, l, true, m == WM_LBUTTONDBLCLK ? 2 : 1); return 0;
    case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: press(2, l, true, 1); return 0;
    case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: press(1, l, true, 1); return 0;
    case WM_LBUTTONUP: press(0, l, false, 1); return 0;
    case WM_RBUTTONUP: press(2, l, false, 1); return 0;
    case WM_MBUTTONUP: press(1, l, false, 1); return 0;
    case WM_CAPTURECHANGED: return 0;
    case WM_MOUSEWHEEL: flush(), Ui::turned(-GET_WHEEL_DELTA_WPARAM(a) / 120.0 * 100); return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: {
      if (a == VK_PROCESSKEY) break; // 한글을 짓는 키
      const string c = codeOf(l);
      const bool again = l >> 30 & 1;
      if (c == "F4" && m == WM_SYSKEYDOWN) break;
      if (c == "F11" || (c == "Enter" && m == WM_SYSKEYDOWN)) { if (!again) App::full(!App::wide); return 0; }
      flush();
      if (!c.empty()) Ui::keyed(true, c, again, down(VK_SHIFT), down(VK_CONTROL), down(VK_MENU));
      return 0;
    }
    case WM_KEYUP: case WM_SYSKEYUP: { const string c = codeOf(l); if (!c.empty()) Ui::keyed(false, c, false, down(VK_SHIFT), down(VK_CONTROL), down(VK_MENU)); return 0; }
    case WM_CHAR: if (a >= 32 && a != 127) Ui::typed(std::wstring(1, (wchar_t)a)); return 0;
    case WM_SYSCHAR: return 0;
    case WM_SYSCOMMAND: if ((a & 0xFFF0) == SC_KEYMENU || (a & 0xFFF0) == SC_SCREENSAVE || (a & 0xFFF0) == SC_MONITORPOWER) return 0; break;
    case WM_IME_SETCONTEXT: return DefWindowProcW(w, m, a, l & ~ISC_SHOWUICOMPOSITIONWINDOW);
    case WM_IME_STARTCOMPOSITION: return 0;
    case WM_IME_COMPOSITION: compose(l); return 0;
    case WM_IME_ENDCOMPOSITION: Ui::composed(L""); return 0;
  }
  return DefWindowProcW(w, m, a, l);
}

// ------------------------------------------------ 모니터의 박자
// 모니터 신호 n 번에 한 장을 그린다(n = 4/3 이면 네 번에 세 장). 1초에 165장까지만 그리고,
// 밀리면 한 단계 늦추고, 한동안 밀리지 않으면 다시 당겨 본다. 당겼다가 곧 밀리면 다음에는 두 배 오래 기다린다
static struct { double n = 1, tick = 17; vector<double> gaps; double was = 0, drawn = 0, phase = 0, sum = 0; int count = 0; double late = 0; int bad = 0; double calm = 0, hold = 12000, tried = 0; } beat;
static Ref<IDXGIOutput> screen;
static double period = 16; // 모니터가 스스로 밝힌 주기 (ms)
static void findScreen() {
  Ref<IDXGIFactory1> f;
  screen = nullptr;
  const HMONITOR want = afterFrame ? MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY) : MonitorFromWindow(Window::hwnd, MONITOR_DEFAULTTONEAREST);
  MONITORINFOEXW info{};
  info.cbSize = sizeof info;
  DEVMODEW mode{};
  mode.dmSize = sizeof mode;
  if (GetMonitorInfoW(want, &info) && EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) && mode.dmDisplayFrequency > 20) period = 1000.0 / mode.dmDisplayFrequency;
  if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void **)f.out()))) return;
  Ref<IDXGIAdapter1> a;
  for (UINT i = 0; f->EnumAdapters1(i, a.out()) == S_OK; i++) { Ref<IDXGIOutput> o; for (UINT k = 0; a->EnumOutputs(k, o.out()) == S_OK; k++) { DXGI_OUTPUT_DESC d; if (SUCCEEDED(o->GetDesc(&d)) && d.Monitor == want) { screen = o; return; } } }
}
static void vblank() {
  static double was = 0;
  static int quick = 0;
  static const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 2 /* HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
  const double from = nowMs();
  if (!screen || FAILED(screen->WaitForVBlank())) DwmFlush();
  quick = nowMs() - from < 0.05 ? std::min(quick + 1, 20) : std::max(quick - 4, 0);
  if (const double left = was + period - nowMs(); quick > 9 && left > 0.2) { // 모니터가 꺼져 있으면 기다리지 않고 바로 돌아온다. 그때는 시계로 박자를 맞춘다
    LARGE_INTEGER t;
    t.QuadPart = -(LONGLONG)(left * 10000);
    if (timer && SetWaitableTimer(timer, &t, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, 50); else Sleep((DWORD)left);
  }
  was = nowMs();
}
static vector<double> paces() {
  vector<double> s;
  for (const double n : {1.0, 4 / 3.0, 1.5, 2.0, 2.5, 3.0, 4.0, 5.0, 6.0}) if (n * beat.tick >= 5.7 && n * beat.tick < 17.5) s.push_back(n);
  if (s.empty()) s.push_back(1);
  return s;
}
/** 아무것도 그리지 않는 동안 모니터의 주기를 잰다 */
static void findBeat() {
  vector<double> g;
  vblank();
  for (double was = nowMs(); g.size() < 11;) { vblank(); const double t = nowMs(); g.push_back(t - was), was = t; }
  std::sort(g.begin(), g.end()), beat.tick = std::max(clampd(g[5], 2, 17), period * 0.98), beat.was = nowMs(), beat.n = paces()[0];
}
static bool onBeat(double t) {
  const double gap = t - beat.was;
  const auto list = paces();
  beat.was = t;
  if (gap > 1 && gap < 60 && (beat.gaps.push_back(gap), beat.gaps.size() >= 90)) { // 매번 그리면서 밀리는 동안에는 주기가 실제보다 길게 재어지므로, 짧아졌을 때만 믿는다
    std::sort(beat.gaps.begin(), beat.gaps.end());
    if (const double g = std::max(beat.gaps[18], period * 0.98); g < beat.tick || beat.n > 1) beat.tick = g;
    beat.gaps.clear();
  }
  const double tick = beat.tick, ms = t - beat.drawn;
  int i = -1;
  for (int k = 0; k < (int)list.size(); k++) if (list[k] == beat.n) i = k;
  if (i < 0) { i = (int)list.size() - 1; for (int k = i; k >= 0; k--) if (list[k] > beat.n) i = k; beat.n = list[i]; } // 주기를 새로 재어 단계가 달라졌을 때
  beat.phase += std::max(1.0, jround(gap / tick));
  if (beat.phase < beat.n - 0.01) return false;
  beat.phase = std::min(beat.phase - beat.n, 1.0), beat.drawn = t;
  if (ms > 90) return true; // 화면을 옮기거나 창이 가려졌던 것
  const double cost = std::min(ms, 3 * beat.n * tick); // 한 번 길게 멈춘 것은 장면 수를 낮춘다고 나아지지 않으므로 조금만 친다
  beat.sum += cost, beat.count++, beat.late += ms > ceil(beat.n - 0.01) * tick + std::max(4.0, tick * 0.6) ? cost : 0;
  if (beat.sum < 1000) return true;
  const double bad = std::max(beat.late / beat.sum, 0.9 - beat.count * beat.n * tick / beat.sum); // 늦은 장면이 차지한 몫과, 그리지 못한 장면의 몫 가운데 큰 것
  beat.bad = bad > 0.12 ? beat.bad + 1 : 0; // 한 번 버벅인 것은 넘기고, 이어서 밀릴 때만 늦춘다
  beat.calm = bad < 0.05 ? beat.calm + beat.sum : 0, beat.tried -= beat.sum, beat.sum = beat.late = beat.count = 0;
  if (beat.bad > 1 && i < (int)list.size() - 1) beat.n = list[i + 1], beat.bad = 0, beat.calm = 0, beat.hold = beat.tried > 0 ? std::min(beat.hold * 2, 600000.0) : 12000;
  else if (beat.calm > beat.hold && i > 0) beat.n = list[i - 1], beat.calm = 0, beat.tried = 6000;
  return true;
}
void pulse(double &n, double &tick, double &gap) { n = beat.n, tick = beat.tick, gap = beat.gaps.empty() ? 0 : beat.gaps.back(); }

// ------------------------------------------------ 그려서 내보내기
Glass ui;                       // 메뉴의 판
static std::deque<Glass> above; // OpenGL 이 그린 그림판(판, 대장간 ...)이 있으면 그 위의 메뉴는 여기에
/** 메뉴를 칠할 판들. 앞의 것은 그림판의 뒤에, 다음 것은 그 앞에 놓인다 */
vector<Glass *> pages(size_t n) {
  vector<Glass *> v{&ui};
  while (above.size() < n) above.emplace_back();
  for (size_t i = 0; i < n; i++) { if (above[i].w != W || above[i].h != H) above[i].mine(), above[i].size(W, H); v.push_back(&above[i]); }
  return v;
}
void ink(const vector<Ui::Rect> &at) {
  const auto to = pages(Ui::split().size());
  vector<ID2D1Bitmap1 *> b;
  for (Glass *g : to) g->mine(), b.push_back(g->bmp.get());
  Ui::paint(b, at);
  vector<Ui::Rect> dots; // 화면의 점으로
  for (const Ui::Rect &r : at) dots.push_back({r.x * ratio, r.y * ratio, r.w * ratio, r.h * ratio});
  for (Glass *g : to) g->theirs(dots);
}
static void resize() {
  RECT r;
  GetClientRect(Window::hwnd, &r), r.bottom -= Window::lift;
  sized = false;
  if (r.right < 8 || r.bottom < 8) return;
  const char *fake = afterFrame ? getenv("SHADOWS_DPI") : nullptr; // 시험할 때만: 화면 배율을 흉내 낸다
  const double k = fake ? atof(fake) : GetDpiForWindow(Window::hwnd) / 96.0;
  if (r.right == W && r.bottom == H && k == ratio) return;
  if (k != ratio) Ui::doc.mediaDirty = true; // 배율이 바뀌면 테두리의 두께부터 다시 잰다
  W = r.right, H = r.bottom, ratio = Ui::doc.ratio = k;
  Ui::size(W / k, H / k);
  ui.mine(), ui.size(W, H), ui.mine(), Draw::context()->Flush();
  Ui::doc.stains = {{0, 0, W / k, H / k}};
  if (opened) Web::resized();
  findScreen();
}
static bool busy = false;
static void frame() {
  if (busy) return; // 창을 끄는 동안의 타이머
  busy = true;
  const double now = nowMs();
  lap(-1), Web::mainGl();
  if (sized) resize();
  flush(), Web::frame(now), lap(0);
  Ui::tick(now / 1000), Ui::settle(), Web::observe(), Ui::settle(), lap(1);
  Web::readyBoards(), Web::readyGl(), Draw::tend(), lap(2);
  const auto &panes = Ui::split();
  if (!Ui::doc.stains.empty()) { const auto at = std::move(Ui::doc.stains); Ui::doc.stains.clear(), ink(at); if (inkSeen) inkSeen(at); }
  lap(3);
  glBindFramebuffer(GL_FRAMEBUFFER, 0), glDisable(GL_SCISSOR_TEST), glClearColor(0, 0, 0, 1), glClear(GL_COLOR_BUFFER_BIT), glViewport(0, Window::lift, W, H);
  Panel::lay(ui.tex);
  for (size_t i = 0; i < panes.size(); i++) { // 그림판과 그 위의 메뉴
    const El &e = *panes[i];
    const Ui::Rect r = Ui::snapped(e);
    if (e.misty) { const double l = e.pad[3] + e.bor[3], t = e.pad[0] + e.bor[0]; Panel::haze({jround((r.x - l) * ratio), jround((r.y - t) * ratio), jround((r.w + l + e.pad[1] + e.bor[1]) * ratio), jround((r.h + t + e.pad[2] + e.bor[2]) * ratio)}, W, H, e.l().back * ratio, e.l().opacity); }
    else if (e.l().opacity > 0) Panel::hang(e.glass, {jround(r.x * ratio), jround(r.y * ratio), jround(r.w * ratio), jround(r.h * ratio)}, H, e.l().opacity, e.upright);
    Panel::lay(above[i].tex);
  }
  lap(4);
  if (afterFrame) afterFrame(now), lap(-1);
  Window::present(), lap(5);
  static string cur;
  if (Ui::cursor() != cur) { cur = Ui::cursor(); POINT p; GetCursorPos(&p); if (WindowFromPoint(p) == Window::hwnd && ScreenToClient(Window::hwnd, &p) && p.x >= 0 && p.y >= 0 && p.x < W && p.y < H) showCursor(); }
  bubble(now);
  static bool typing = true;
  if (Ui::hangul() != typing) { typing = Ui::hangul(); if (typing) ImmAssociateContextEx(Window::hwnd, nullptr, IACE_DEFAULT); else ImmAssociateContext(Window::hwnd, nullptr); } // 글을 쓰지 않을 때는 한글 자판이어도 키가 그대로 온다
  if (Web::idle()) sweepIfNeeded();
  lap(6), busy = false;
}
/** 창이 가려져 있는 동안: 그리지 않고, 시간과 온라인만 잇는다 */
static void rest() { Web::mainGl(), Web::frame(nowMs(), false); if (Web::idle()) sweepIfNeeded(); MsgWaitForMultipleObjects(0, nullptr, FALSE, 30, QS_ALLINPUT); }

/** 시험할 때는 화면 밖에 창을 놓아, 쓰는 사람을 가리지 않는다 */
static void testing() {
  int w = 1920, h = 1080;
  if (const char *s = getenv("SHADOWS_SIZE")) sscanf(s, "%dx%d", &w, &h);
  SetWindowLongPtrW(Window::hwnd, GWL_STYLE, WS_POPUP), SetWindowLongPtrW(Window::hwnd, GWL_EXSTYLE, WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW);
  if (getenv("SHADOWS_HIGH")) eager(true); // 앞에 떠 있는 게임처럼
  if (getenv("SHADOWS_LIFT")) Window::lift = 1; // 전체 화면처럼 한 줄 긴 창
  SetWindowPos(Window::hwnd, HWND_BOTTOM, GetSystemMetrics(SM_XVIRTUALSCREEN) - w - 200, 0, w, h + Window::lift, SWP_FRAMECHANGED | SWP_NOACTIVATE), ShowWindow(Window::hwnd, SW_SHOWNOACTIVATE);
}
static void slipped(const char *what);
static int run() {
  static Pack pack; // 다른 가닥들도 본다
  const char *other = afterFrame ? getenv("SHADOWS_PAK") : nullptr;
  if (!pack.open(other ? std::wstring(other, other + strlen(other)) : folder + L"game.pak")) throw std::runtime_error("게임 파일(game.pak)이 없습니다.");
  std::future<bool> whole; // 꾸러미가 원래 것인지 다른 가닥에서 본다
  if (!afterFrame && *SEAL_PAK) whole = std::async(std::launch::async, [] { return Web::sha256({(const char *)pack.file.data(), pack.file.size()}) == SEAL_PAK; });
  Web::pack = &pack, Draw::ahead(), pack.ahead([](const string &n) { return n.starts_with("font/") || n.starts_with("css/"); });
  const char *store = afterFrame ? getenv("SHADOWS_DATA") : nullptr;
  Web::Store::open(store ? std::wstring(store, store + strlen(store)) : folder + L"data\\save.json");
  const string *kept = Web::Store::get("app-window");
  const Json m = Json::parse(kept ? *kept : "");
  RECT area;
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
  const int aw = area.right - area.left, ah = area.bottom - area.top, cx = std::min(aw * 4 / 5, ah * 4 / 5 * 16 / 9), cy = cx * 9 / 16;
  room = {area.left + (aw - cx) / 2, area.top + (ah - cy) / 2, area.left + (aw + cx) / 2, area.top + (ah + cy) / 2};
  if (const RECT r{m["x"].i(), m["y"].i(), m["x"].i() + m["w"].i(), m["y"].i() + m["h"].i()}; m["w"].i() >= 960 && m["h"].i() >= 600 && MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) room = r; // 지난번의 자리
  Window::open(TITLE, 1280, 720, true, proc);
  Ui::window = Window::hwnd;
  const BOOL dark = TRUE;
  DwmSetWindowAttribute(Window::hwnd, 20, &dark, sizeof dark);
  if (afterFrame) testing(), shown = true;
  else place(m["full"].n(1) != 0);
  Ui::Text::open(pack);
  if (!Draw::open(pack, (const char *)glGetString(GL_VENDOR))) throw std::runtime_error("메뉴를 그릴 장치를 열지 못했습니다.");
  Panel::init(pack);
  Draw::tell = Web::post;
  { // 어느 화면에서나 쓰는 그림들은 첫 로고가 나오는 동안 풀어 둔다. 설명 그림처럼 큰 것은 열 때 푼다
    vector<string> list;
    for (const char *p : {"kit-", "ui-", "logo", "shadow-", "stone-", "card-", "rank-", "orbs-17-s", "trial-socket"}) { vector<string> l; for (const auto &[n, i] : pack.items) if (n.starts_with(string("img/") + p)) l.push_back(n.substr(4)); std::sort(l.begin(), l.end()), list.insert(list.end(), l.begin(), l.end()); }
    Draw::warm(list);
  }
  { const auto d = pack.get("css/all.css"); Ui::sheet({(const char *)d.data(), d.size()}); }
  Ui::doc.html = Ui::make("html"), Ui::doc.body = Ui::make("body"), Ui::doc.html->append(Ui::doc.body);
  for (const ElP &e : Ui::parse("<div id=\"app\"></div><div id=\"boot\"></div>")) Ui::doc.body->append(e);
  Ui::doc.mediaDirty = true;
  Web::wake = [] { PostMessageW(Window::hwnd, WM_NULL, 0, 0); };
  resize(), Window::vsync(1), findBeat();
  if (!afterFrame) show();
  complain = [](const char *where, const std::string &what) { slipped((string(where) + ": " + what).c_str()); };
  // 게임 코드를 켠다
  openLib(), Web::openDom(), Web::openCanvas(), Web::openGl(), Web::openNet(), Web::openSound(), Web::openPeer(), App::open(trial), App::openVault();
  Web::resized(), opened = true;
  try { startGame(); } catch (const Throw &t) { throw std::runtime_error("게임 코드가 멈췄습니다: " + str(t.v)); }
  Web::flush();
  for (MSG msg;;) {
    if (whole.valid() && whole.wait_for(std::chrono::seconds(0)) == std::future_status::ready && !whole.get()) throw std::runtime_error("게임 파일(game.pak)이 원래 것과 다릅니다.");
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { if (msg.message == WM_QUIT) return 0; TranslateMessage(&msg), DispatchMessageW(&msg); }
    const bool low = IsIconic(Window::hwnd);
    Web::hidden(low);
    if (low) { rest(); continue; }
    vblank();
    if (!onBeat(nowMs())) continue;
    static int bad = 0;
    try { frame(), bad = 0; } catch (const std::exception &e) { if (busy = false, ++bad > 60) throw; slipped(e.what()); }
  }
}
// ------------------------------------------------ 말썽을 적어 둔다: data\\error.txt. 줄마다 때, 버전, 까닭, 그때 지나던 곳(프로그램 처음부터의 거리)
static struct { void *at[24]; int n = 0; } trail;
static string steps() {
  static const auto base = (uintptr_t)GetModuleHandleW(nullptr);
  static const auto size = ((IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew))->OptionalHeader.SizeOfImage;
  string s;
  for (int i = 0; i < trail.n; i++) if (const uintptr_t a = (uintptr_t)trail.at[i]; a > base && a < base + size) { char b[24]; snprintf(b, sizeof b, " %llx", (unsigned long long)(a - base)); s += b; }
  return s;
}
static LONG CALLBACK thrown(EXCEPTION_POINTERS *p) { if (p->ExceptionRecord->ExceptionCode == 0xE06D7363 || p->ExceptionRecord->ExceptionCode == 0x20474343) trail.n = RtlCaptureStackBackTrace(0, 24, trail.at, nullptr); return EXCEPTION_CONTINUE_SEARCH; }
static void slipped(const char *what) {
  static string last;
  static int same = 0;
  const string where = steps();
  if (afterFrame) fprintf(stderr, "말썽! %s%s\n", what, where.c_str()), fflush(stderr);
  if (last == what + where && ++same > 3) return; // 같은 것이 되풀이되면 몇 번만
  if (last != what + where) last = what + where, same = 0;
  if (afterFrame) return;
  const std::wstring to = folder + L"data\\error.txt";
  WIN32_FILE_ATTRIBUTE_DATA a{};
  if (GetFileAttributesExW(to.c_str(), GetFileExInfoStandard, &a) && a.nFileSizeLow > 100000) DeleteFileW(to.c_str());
  SYSTEMTIME t;
  GetLocalTime(&t);
  if (FILE *f = _wfopen(to.c_str(), L"ab")) fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d %s %s |%s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, Care::VERSION, what, where.c_str()), fclose(f);
}
static LONG WINAPI fell(EXCEPTION_POINTERS *p) {
  char b[60];
  snprintf(b, sizeof b, "0x%08lx", p->ExceptionRecord->ExceptionCode);
  trail.n = RtlCaptureStackBackTrace(0, 23, trail.at + 1, nullptr) + 1, trail.at[0] = p->ExceptionRecord->ExceptionAddress, slipped(b);
  Web::Store::save();
  if (!afterFrame) MessageBoxW(nullptr, L"게임에 문제가 생겨 닫습니다. 다시 열어 주세요.", TITLE, MB_ICONERROR | MB_TOPMOST);
  ExitProcess(3);
}
/** 켜져 있는 게임의 창을 앞으로 가져온다 */
static void raise() { if (HWND w = FindWindowW(L"SHADOWS.Window", nullptr)) { if (IsIconic(w)) ShowWindow(w, SW_RESTORE); SetForegroundWindow(w); } }
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR line, int) {
  if (line && *line && !afterFrame) { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); if (Care::remove(line)) return 0; }
  if (!afterFrame && !Pass::good(line ? line : L"")) { // SHADOW.net 을 거치지 않고 직접 켰다. 이미 하고 있었으면 그 창으로, 아니면 SHADOW.net 으로 간다
    if (const HANDLE on = OpenMutexW(SYNCHRONIZE, FALSE, L"SHADOWS.Game")) CloseHandle(on), raise(); else Pass::away();
    return 0;
  }
  const HANDLE one = afterFrame ? nullptr : CreateMutexW(nullptr, TRUE, L"SHADOWS.Game");
  if (one && GetLastError() == ERROR_ALREADY_EXISTS) { raise(); return 0; }
  wchar_t me[MAX_PATH * 4];
  GetModuleFileNameW(nullptr, me, (DWORD)std::size(me));
  folder = me, folder.resize(folder.find_last_of(L'\\') + 1);
  if (afterFrame && (trial = getenv("SHADOWS_NEWS"))) Care::trial(trial);
  if ((!afterFrame || trial) && Care::swap(folder, one)) return 0;
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (!afterFrame) CreateDirectoryW((folder + L"data").c_str(), nullptr);
  Web::slip = slipped, AddVectoredExceptionHandler(1, thrown);
  if (!afterFrame) SetUnhandledExceptionFilter(fell);
  int out = 0;
  try { out = run(); } catch (const std::exception &e) {
    slipped((opened ? string(e.what()) : e.what() + (" [" + Window::card + "]")).c_str());
    const bool paint = strstr(e.what(), "셰이더") || strstr(e.what(), "그래픽 드라이버");
    const bool altered = strstr(e.what(), "원래 것과 다릅니다");
    std::wstring s(MultiByteToWideChar(CP_UTF8, 0, e.what(), -1, nullptr, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, e.what(), -1, s.data(), (int)s.size());
    if (!afterFrame) MessageBoxW(Window::hwnd, ((altered ? L"게임을 열 수 없습니다. SHADOW.net의 게임 관리에서 파일 검사를 누르면 고쳐집니다.\n\n" : opened ? L"게임에 문제가 생겨 닫습니다. 다시 열어 주세요.\n\n" : paint ? L"이 컴퓨터의 그래픽 드라이버로 게임을 열지 못했습니다. 그래픽 드라이버를 새로 설치하면 고쳐질 수 있습니다.\n\n" : L"게임을 열지 못했습니다. SHADOW.net의 게임 관리에서 파일 검사를 누르면 고쳐질 수 있습니다.\n\n") + s).c_str(), TITLE, MB_ICONERROR);
    out = 1;
  }
  Web::Store::save(), Draw::close(), Web::closeSound(), Net::rtcClose(), Web::close();
  if (afresh) { if (!Care::swap(folder, one)) Care::start(folder, one); ExitProcess(0); } // 바꾸지 못했으면 있던 것으로 다시 켠다
  if (one) CloseHandle(one);
  ExitProcess(out); // 남은 것은 윈도우가 거둔다
}
