// 게임을 켜고 시키는 대로 눌러 보며 화면을 찍는다 (시험용): SHADOWS_DRIVE 에 적힌 파일의 줄을 차례로 한다
//   wait <초> | until <고르는 말> | click <고르는 말> | at <x> <y> | press <0|2> | release <0|2> | turn <정도> | down <키> | up <키> | tap <키> | type <글>
//   shot <파일> | tree <고르는 말> | text <고르는 말> | style <고르는 말> | <이름> | fps <초> | slow <초> <ms> | check | js <식> | monkey <초> <씨앗> | rec | wav <파일> | size <w>x<h> | quit
// 이 프로그램은 진짜 서버에 이어지지 않는다 (Web::sealed). 스피커에도 소리를 내지 않는다.
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <map>
#include <mutex>
#include <random>
#include <sstream>
#include "../src/host/audio.hpp"
#include "../src/host/graph.hpp"
#include "../src/host/host.hpp"
#include "../src/host/store.hpp"
#include "../src/net/net.hpp"
#include "../src/net/peer.hpp"
#include "../src/net/rtc.hpp"
#include "../src/net/web.hpp"
#include "../src/app/app.hpp"
#include "../src/app/pass.hpp"
#include "../src/ui/draw.hpp"
#include "../src/ui/input.hpp"
#include "../src/ui/panel.hpp"
#include "../src/ui/window.hpp"
#include <dbghelp.h>
#include <mmsystem.h>
#include <thread>
#include <atomic>

#include "game.gen.hpp"
using Ui::El;
using Ui::ElP;
using Ui::$;
extern double (*nowMs)();
extern void (*afterFrame)(double now);
extern double laps[8];
extern void (*inkSeen)(const vector<Ui::Rect> &);
extern void pulse(double &n, double &tick, double &gap);
extern Glass ui;
extern vector<Glass *> pages(size_t n);
extern void ink(const vector<Ui::Rect> &at);
static std::mutex ear;
static vector<int16_t> sound;
static bool hearing = false;
static vector<string> todo;
static size_t next_ = 0;
static double idle = 0, since = 0;
static int frames = 0;
static FILE *log_ = nullptr;
template <class... T> static void say(const char *f, T... a) { if constexpr (sizeof...(a)) fprintf(log_, f, a...); else fputs(f, log_); fflush(log_); }
static void keep(const string &name, const vector<u8> &px, int w, int h, bool flip) {
  FILE *f = fopen(name.c_str(), "wb");
  if (!f) return say("쓰지 못함 %s\n", name.c_str());
  const int head[2] = {w, h};
  fwrite(head, 4, 2, f);
  for (int y = 0; y < h; y++) fwrite(&px[(size_t)(flip ? h - 1 - y : y) * w * 4], 4, (size_t)w, f);
  fclose(f);
}
static void shot(const string &name) {
  RECT r;
  GetClientRect(Window::hwnd, &r), r.bottom -= Window::lift;
  vector<u8> px((size_t)r.right * r.bottom * 4);
  glBindFramebuffer(GL_FRAMEBUFFER, 0), glReadBuffer(GL_BACK), glPixelStorei(GL_PACK_ALIGNMENT, 1), glReadPixels(0, Window::lift, r.right, r.bottom, GL_BGRA, GL_UNSIGNED_BYTE, px.data());
  keep(name, px, r.right, r.bottom, true);
}
static vector<u8> menu() { // 메뉴의 판을 그대로 읽어 온다
  vector<u8> v;
  for (Glass *g : pages(Ui::split().size())) { g->mine(); const auto d = Draw::read(g->bmp.get(), g->w, g->h); v.insert(v.end(), d.begin(), d.end()), g->theirs({}); }
  return v;
}
/** 바뀐 곳만 다시 그려 온 판이, 처음부터 다 그린 것과 같은지 */
static void check() {
  Ui::settle();
  const auto rest = std::move(Ui::doc.stains);
  Ui::doc.stains.clear();
  if (!rest.empty()) ink(rest);
  const auto a = menu();
  ink({{0, 0, Ui::doc.w, Ui::doc.h}});
  const auto b = menu();
  int n = 0, x0 = 1 << 30, y0 = x0, x1 = 0, y1 = 0;
  for (size_t i = 0; i < a.size() && i < b.size(); i++) if (std::abs(a[i] - b[i]) > 6) { const int x = (int)(i / 4 % ui.w), y = (int)(i / 4 / ui.w % ui.h); n++, x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y); }
  if (n) say("메뉴가 다르게 남음 %d점 %d,%d %dx%d\n", n, x0, y0, x1 - x0 + 1, y1 - y0 + 1); else say("메뉴 같음\n");
}
static string called(const El &e) { string c = e.tag + (e.id.empty() ? "" : "#" + e.id); for (const string &q : e.cls) c += "." + q; return c; }
static void tree(El &e, int d) { if (e.isText()) return; const Ui::Rect r = e.rect(); say("%*s%s [%s%s] %.1f,%.1f %.1fx%.1f\n", d * 2, "", called(e).c_str(), e.shown ? "보임" : "숨음", e.apart ? " 따로" : "", r.x, r.y, r.w, r.h); for (const ElP &k : e.kids) tree(*k, d + 1); }
/** 오래 걸린 장면을 하나씩 적는다 */
static const char *LAP[] = {"게임", "스타일", "3D", "메뉴", "합치기", "내보내기", "청소"};
static double slowAt = 0, slowTo = 0, slowWas = 0, slowLaps[8];
static void slow(double now) {
  static int n = 0, many = 0;
  static double sum = 0, top = 0;
  if (slowWas) {
    const double ms = now - slowWas;
    n++, top = std::max(top, ms);
    if (ms > slowAt) { many++, sum += ms; say("  %.1fms:", ms); for (int i = 0; i < 7; i++) say(" %s %.1f", LAP[i], laps[i] - slowLaps[i]); say("\n"); }
  }
  std::copy(laps, laps + 8, slowLaps), slowWas = now;
  if (now > slowTo) say("장면 %d, 오래 걸린 것 %d (모두 %.0fms), 가장 긴 것 %.1fms\n", n, many, sum, top), slowTo = slowWas = sum = top = 0, n = many = 0;
}
/** 아무 데나 누르고, 끌고, 키를 두드린다 */
static void monkey(std::mt19937 &r) {
  const auto roll = [&](int n) { return (int)(r() % (unsigned)n); };
  vector<El *> can;
  const std::function<void(El &)> go = [&](El &e) {
    if (e.isText() || e.hidden) return;
    if (e.shown && !e.disabled && e.now && (e.tag == "button" || e.tag == "input" || e.l().cursor == "pointer" || e.l().cursor == "grab")) {
      const Ui::Rect q = e.rect();
      if (q.w > 2 && q.h > 2 && q.x + q.w / 2 > 0 && q.y + q.h / 2 > 0 && q.x + q.w / 2 < Ui::doc.w && q.y + q.h / 2 < Ui::doc.h) if (El *t = Ui::pick(q.x + q.w / 2, q.y + q.h / 2); t && t->inside(&e)) can.push_back(&e);
    }
    for (const ElP &k : e.kids) go(*k);
  };
  if (El *q = $("[data-app=\"quit\"]")) q->hide(true); // 끝내기를 누르면 시험이 거기서 끝난다
  Ui::settle(), go(*Ui::doc.body);
  const int what = roll(100);
  const auto spot = [&](double &x, double &y) { if (can.empty() || roll(6) == 0) { x = roll((int)Ui::doc.w), y = roll((int)Ui::doc.h); return; } const Ui::Rect q = can[(size_t)roll((int)can.size())]->rect(); x = q.x + q.w * (0.1 + 0.8 * roll(100) / 100), y = q.y + q.h * (0.1 + 0.8 * roll(100) / 100); };
  double x, y;
  spot(x, y);
  static const char *KEYS[] = {"Escape", "Escape", "Enter", "Space", "Tab", "ArrowUp", "ArrowLeft", "ArrowRight", "ArrowDown", "Backspace", "KeyQ", "KeyE", "KeyR", "Digit1", "Digit2"};
  if (what < 74) { const int b = roll(20) ? 0 : 2; Ui::moved(x, y), Ui::pressed(b, x, y), Ui::released(b, x, y); }
  else if (what < 86) { double X, Y; spot(X, Y); Ui::moved(x, y), Ui::pressed(0, x, y); for (int i = 1; i < 6; i++) Ui::moved(x + (X - x) * i / 5, y + (Y - y) * i / 5); Ui::released(0, X, Y); }
  else if (what < 92) { const string k = KEYS[(size_t)roll((int)std::size(KEYS))]; Ui::keyed(true, k, false, false, false, false), Ui::keyed(false, k, false, false, false, false); }
  else if (what < 97) Ui::moved(x, y), Ui::turned(roll(2) ? 100 : -100);
  else if (what < 98) Ui::typed(L"가a1");
  else Ui::moved(x, y);
}
static void tap(El &e) { const Ui::Rect r = e.rect(); const double x = r.x + r.w / 2, y = r.y + r.h / 2; Ui::moved(x, y), Ui::pressed(0, x, y), Ui::released(0, x, y); }
static std::wstring wide(const string &a) { std::wstring w((size_t)MultiByteToWideChar(CP_UTF8, 0, a.c_str(), -1, nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, a.c_str(), -1, w.data(), (int)w.size()), w.pop_back(); return w; }
/** 장면마다 걸린 시간을 모두 적는다 (SHADOWS_TRACE=파일). native/test/lag.mjs 가 읽는다 */
static FILE *trace_ = nullptr;
static void inked(const vector<Ui::Rect> &at) { double a = 0; for (const Ui::Rect &r : at) a += r.w * r.h; if (a < 40000) return; fprintf(trace_, "@ %d %.0f", frames + 1, a / 1000); for (const Ui::Rect &r : at) if (r.w * r.h > a / 12) fprintf(trace_, " %.0f,%.0f,%.0fx%.0f", r.x, r.y, r.w, r.h); fputc('\n', trace_); }
static void trace(double now) {
  now = nowMs();
  static double was = 0, old[8];
  double d[7];
  for (int i = 0; i < 7; i++) d[i] = laps[i] >= old[i] ? laps[i] - old[i] : laps[i], old[i] = laps[i];
  if (was) fprintf(trace_, "%d %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f\n", frames, now, now - was, d[0], d[1], d[2], d[3], d[4], d[5], d[6]);
  was = now;
}
/** 멈춘 장면을 엿본다 (SHADOWS_SPY=파일): 20ms 넘게 다음 장면이 오지 않으면 다른 가닥이 4ms 마다 으뜸 가닥이 지나는 곳을 적는다 */
struct Seen { int frame; double late; DWORD64 at[48]; int n; };
static vector<Seen> seen;
static std::atomic<double> passed{0};
static HANDLE mainOne = nullptr;
static const char *spyTo = nullptr;
static void spy() {
  timeBeginPeriod(1);
  for (;;) {
    Sleep(4);
    const double late = nowMs() - passed;
    if (!passed || late < 20 || seen.size() > 20000) continue;
    Seen s{frames, late, {}, 0};
    CONTEXT c{};
    c.ContextFlags = CONTEXT_FULL;
    if (SuspendThread(mainOne) == (DWORD)-1) continue;
    if (GetThreadContext(mainOne, &c)) while (s.n < 48 && c.Rip) {
      s.at[s.n++] = c.Rip;
      DWORD64 base = 0, frame_;
      PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
      if (!f) { if (IsBadReadPtr((void *)c.Rsp, 8)) break; c.Rip = *(DWORD64 *)c.Rsp, c.Rsp += 8; continue; }
      void *data;
      RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame_, nullptr);
    }
    ResumeThread(mainOne);
    seen.push_back(s);
  }
}
static void told() {
  if (!spyTo) return;
  SymSetOptions(SYMOPT_UNDNAME);
  wchar_t me[MAX_PATH];
  GetModuleFileNameW(nullptr, me, MAX_PATH);
  std::wstring dir = me;
  dir.resize(dir.find_last_of(L'\\'));
  SymInitializeW(GetCurrentProcess(), dir.c_str(), TRUE);
  std::unordered_map<DWORD64, string> names;
  FILE *f = fopen(spyTo, "wb");
  const size_t many = seen.size();
  for (size_t i = 0; i < many; i++) {
    const Seen &s = seen[i];
    fprintf(f, "%d\t%.1f", s.frame, s.late);
    for (int k = 0; k < s.n; k++) {
      string &n = names[s.at[k]];
      if (n.empty()) {
        alignas(SYMBOL_INFO) char b[sizeof(SYMBOL_INFO) + 400]{};
        SYMBOL_INFO *q = (SYMBOL_INFO *)b;
        q->SizeOfStruct = sizeof *q, q->MaxNameLen = 399;
        DWORD64 off = 0;
        IMAGEHLP_MODULE64 m{};
        m.SizeOfStruct = sizeof m;
        const bool mod = SymGetModuleInfo64(GetCurrentProcess(), s.at[k], &m), sym = SymFromAddr(GetCurrentProcess(), s.at[k], &off, q);
        n = string(mod ? m.ModuleName : "?") + "!" + (sym ? q->Name : "?");
      }
      fprintf(f, "\t%s", n.c_str());
    }
    fputc('\n', f);
  }
  fclose(f);
}
static void step(double now) {
  frames++;
  passed = nowMs();
  if (trace_) trace(now);
  if (slowTo) slow(now);
  while (next_ < todo.size()) {
    if (now < idle) return;
    const string line = todo[next_];
    const size_t sp = line.find(' ');
    const string op = line.substr(0, sp), a = sp == string::npos ? "" : line.substr(sp + 1);
    if (op == "until" || op == "gone") { Ui::settle(); El *e = nullptr; for (El *q : Ui::$$(a)) if (q->shown) e = q; if (!since) since = now; const bool ok = (e != nullptr) == (op == "until"); if (!ok && now - since < 30000) return; if (!ok) { say("%s: %s\n", op == "until" ? "나타나지 않음" : "사라지지 않음", a.c_str()); if (getenv("SHADOWS_STRICT")) ExitProcess(3); } since = 0; }
    if (op == "monkey") { static double to = 0, next = 0; static std::mt19937 dice; static int n = 0; if (!to) { double sec = 0; int seed = 1; sscanf(a.c_str(), "%lf %d", &sec, &seed), dice.seed((unsigned)seed), to = now + sec * 1000, n = 0; } if (now < to) { if (now >= next) next = now + 25, n++, monkey(dice); return; } say("마구 누름 %d번\n", n), to = 0; }
    if (op == "fps") { if (!since) { since = now, frames = 0, std::fill(laps, laps + 8, 0.0); return; } if (now - since < atof(a.c_str()) * 1000) return; say("fps %.1f ", frames * 1000 / (now - since)); for (int i = 0; i < 7; i++) say(" %s %.2f", LAP[i], laps[i] / frames); double n, t, g; pulse(n, t, g), say(" ms, 박자 %.2f x %.2fms\n", n, t), since = 0; }
    if (op == "coach") { // 단계 모드의 길잡이가 가리키는 곳을 <번> 누른다
      static double sx = 0, sy = 0, still = 0, from = 0; static int left = -1;
      if (left < 0) left = atoi(a.c_str()), still = 0, from = now;
      Ui::settle();
      El *e = $(".co-pin .co-ring");
      if (now - from > 25000) say("길잡이가 없음\n"), left = 0;
      else if (!e || !e->shown) { still = 0; return; }
      else { const Ui::Rect r = e->rect(); const double x = r.x + r.w / 2, y = r.y + r.h / 2; if (std::abs(x - sx) + std::abs(y - sy) > 2 || !still) { sx = x, sy = y, still = now; return; } if (now - still < 350) return; Ui::moved(x, y), Ui::pressed(0, x, y), Ui::released(0, x, y), still = 0, from = now, idle = now + 300; if (--left > 0) return; }
      left = -1;
    }
    if (trace_) fprintf(trace_, "# %s\n", line.c_str());
    next_++;
    if (op == "until" || op == "gone" || op == "fps" || op == "monkey" || op == "coach") continue;
    if (op == "wait") idle = now + atof(a.c_str()) * 1000;
    else if (op == "click") { Ui::settle(); El *e = nullptr; for (El *q : Ui::$$(a)) if (q->shown && !e) e = q; if (!e) { say("없음: %s\n", a.c_str()); continue; } tap(*e), idle = now + 30; }
    else if (op == "drag") { // drag <무엇> | <어디로> [놓지 않음]: 여덟 걸음으로 끌어 간다
      static int leg = 0;
      const size_t b = a.find(" | ");
      string to = a.substr(b + 3);
      const bool hold = to.ends_with(" hold");
      if (hold) to.resize(to.size() - 5);
      Ui::settle();
      const auto spot = [&](const string &q, double &x, double &y) { if (sscanf(q.c_str(), "%lf %lf", &x, &y) == 2) return true; for (El *e : Ui::$$(q)) if (e->shown) { const Ui::Rect r = e->rect(); x = r.x + r.w / 2, y = r.y + r.h / 2; return true; } say("없음: %s\n", q.c_str()); return false; };
      static double x0, y0, x1, y1;
      if (!leg && !(spot(a.substr(0, b), x0, y0) && spot(to, x1, y1))) continue;
      if (!leg) Ui::moved(x0, y0), Ui::pressed(0, x0, y0);
      else Ui::moved(x0 + (x1 - x0) * leg / 8, y0 + (y1 - y0) * leg / 8);
      idle = now + 40;
      if (leg++ < 8) { next_--; return; }
      leg = 0;
      if (!hold) Ui::released(0, x1, y1);
    }
    else if (op == "at") { double x = 0, y = 0; sscanf(a.c_str(), "%lf %lf", &x, &y), Ui::moved(x, y); }
    else if (op == "press") Ui::pressed(atoi(a.c_str()), Ui::mouseX(), Ui::mouseY());
    else if (op == "release") Ui::released(atoi(a.c_str()), Ui::mouseX(), Ui::mouseY());
    else if (op == "turn") Ui::turned(atof(a.c_str()));
    else if (op == "down") Ui::keyed(true, a, false, false, false, false);
    else if (op == "up") Ui::keyed(false, a, false, false, false, false);
    else if (op == "tap") Ui::keyed(true, a, false, false, false, false), Ui::keyed(false, a, false, false, false, false);
    else if (op == "type") Ui::typed(wide(a));
    else if (op == "ime") Ui::composed(wide(a)); // 한글을 짓는 중
    else if (op == "shot") { shot(a), say("찍음 %s\n", a.c_str()); idle = now + 1; return; }
    else if (op == "pages") { int i = 0; for (Glass *g : pages(Ui::split().size())) g->mine(), keep(a + std::to_string(i++), Draw::read(g->bmp.get(), g->w, g->h), g->w, g->h, false), g->theirs({}); say("판 %d장\n", i); }
    else if (op == "tree") { Ui::settle(); if (El *e = $(a)) tree(*e, 0); else say("없음: %s\n", a.c_str()); }
    else if (op == "keep") { const size_t b = a.find(" | "); El *e = $(a.substr(0, b)); if (FILE *f = e ? fopen(a.substr(b + 3).c_str(), "wb") : nullptr) { const string w = e->words(); fwrite(w.data(), 1, w.size(), f), fclose(f); } else say("없음: %s\n", a.c_str()); } // keep <무엇> | <파일>: 그 글을 적어 둔다
    else if (op == "fill") { const size_t b = a.find(" | "); std::ifstream f(a.substr(b + 3)); string w; if (!std::getline(f, w) || w.empty()) { next_--, idle = now + 200; return; } Ui::settle(); if (El *e = $(a.substr(0, b))) tap(*e), Ui::typed(wide(w)); } // fill <칸> | <파일>: 그 글이 생기기를 기다렸다가 친다
    else if (op == "deaf") { Net::lossy = 1, Ui::after(atof(a.c_str()) * 1000, [] { Net::lossy = 0; }); } // deaf <초>: 그동안 상대와 오가는 것을 모두 잃어버린다 (인터넷이 끊긴 것처럼)
    else if (op == "text") { El *e = $(a); say("%s: %s\n", a.c_str(), e ? e->words().c_str() : "(없음)"); }
    else if (op == "count") say("%s: %d\n", a.c_str(), (int)Ui::$$(a).size());
    else if (op == "style") { const size_t b = a.rfind('|'); El *e = $(a.substr(0, b)); Ui::settle(); say("%s: %s\n", a.c_str(), e && b != string::npos ? Ui::told(*e, a.substr(b + 1)).c_str() : "(없음)"); }
    else if (op == "pick") { double x = 0, y = 0; sscanf(a.c_str(), "%lf %lf", &x, &y); for (El *e = Ui::pick(x, y); e; e = e->parent) say("%s < ", called(*e).c_str()); say("\n"); }
    else if (op == "check") check();
    else if (op == "say") say("%s\n", a.c_str());
    else if (op == "pulse") { double n, t, g; pulse(n, t, g), say("박자 %.2f x %.2fms, 방금 %.2fms\n", n, t, g); }
    else if (op == "gl") say("GL 오류 %x\n", glGetError());
    else if (op == "memory") { const GcStat s = gcStat(); sweep(); const GcStat q = gcStat(); say("물건 %d개 %dMB, 청소 뒤 %d개 %dMB %.1fms\n", (int)s.cells, (int)(s.bytes >> 20), (int)q.cells, (int)(q.bytes >> 20), q.lastMs); }
    else if (op == "rec") { std::lock_guard<std::mutex> l(ear); sound.clear(), hearing = true; }
    else if (op == "wav") { // 0.5초마다의 크기도 적는다
      std::lock_guard<std::mutex> l(ear);
      hearing = false;
      const u32 n = (u32)sound.size() * 2, head[11] = {0x46464952, n + 36, 0x45564157, 0x20746d66, 16, 0x00020001, 48000, 192000, 0x00100004, 0x61746164, n};
      if (FILE *f = fopen(a.c_str(), "wb")) fwrite(head, 4, 11, f), fwrite(sound.data(), 2, sound.size(), f), fclose(f);
      say("소리 %.1f초:", (double)sound.size() / 96000);
      for (size_t i = 0; i < sound.size(); i += 48000) { double s = 0, top = 0; size_t k = 0; for (; k < 48000 && i + k < sound.size(); k++) s += (double)sound[i + k] * sound[i + k], top = std::max(top, std::fabs((double)sound[i + k])); say(" %.3f/%.2f", std::sqrt(s / (double)k) / 32768, top / 32768); }
      say("\n");
    }
    else if (op == "sound") { // sound <파일> <초> <함수> <JSON 목록>: 시계를 세우고 그 소리만 만들어 적는다
      static const std::pair<const char *, V (*)(const A &)> ALL[] = {{"sfx", m_sound::f_sfx}, {"skillSound", m_sound::f_skillSound}, {"slaySound", m_sound::f_slaySound}, {"sprungSound", m_sound::f_sprungSound}, {"finaleSound", m_sound::f_finaleSound}, {"portalSound", m_sound::f_portalSound}, {"coinSound", m_sound::f_coinSound}};
      std::istringstream in(a);
      string file, what, args;
      double sec = 1;
      in >> std::quoted(file) >> sec >> what, std::getline(in, args);
      Audio::held = true, Sleep(40);
      static vector<float> d;
      d.assign(Graph::BLOCK * 2, 0);
      for (int i = 0; i < 48000 * 4 / Graph::BLOCK; i++) Graph::render(d.data(), Graph::BLOCK); // 앞의 소리가 다 잦아들게
      const Keep list = jsonParse(args);
      for (const auto &[n, f] : ALL) if (what == n) { try { f(A(R(list)->v.data(), R(list)->v.size())); } catch (const Throw &t) { say("소리 오류 %s\n", str(t.v).c_str()); } }
      Web::flush(), d.assign((size_t)(sec * 48000 / Graph::BLOCK) * Graph::BLOCK * 2, 0);
      const double from = nowMs();
      Graph::render(d.data(), (int)d.size() / 2);
      const double took = nowMs() - from;
      if (FILE *f = fopen(file.c_str(), "wb")) fwrite(d.data(), 4, d.size(), f), fclose(f);
      say("소리 %s %s %.1fms (1초에 %.2fms)\n", what.c_str(), args.c_str(), took, took / sec);
      idle = now + 1;
      return;
    }
    else if (op == "size") { int w = 0, h = 0; sscanf(a.c_str(), "%dx%d", &w, &h), SetWindowPos(Window::hwnd, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); }
    else if (op == "dpi") _putenv_s("SHADOWS_DPI", a.c_str()); // 화면 배율을 흉내 낸다. 다음에 창의 크기를 바꿀 때부터
    else if (op == "slow") { double sec = 0; sscanf(a.c_str(), "%lf %lf", &sec, &slowAt), slowTo = now + sec * 1000, slowWas = 0; } // 오래 걸린 장면
    else if (op == "leave") App::quit();
    else if (op == "quit") { Web::Store::save(), told(), say("끝\n"); ExitProcess(0); }
    else say("모르는 말: %s\n", op.c_str());
  }
}
/** 죽은 자리를 적는다 */
static LONG WINAPI died(EXCEPTION_POINTERS *x) {
  say("죽음 %lx %p\n", x->ExceptionRecord->ExceptionCode, x->ExceptionRecord->ExceptionAddress);
  SymSetOptions(SYMOPT_UNDNAME | SYMOPT_LOAD_LINES);
  {
    wchar_t me[MAX_PATH];
    GetModuleFileNameW(nullptr, me, MAX_PATH);
    std::wstring dir = me;
    dir.resize(dir.find_last_of(L'\\'));
    const BOOL ok = SymInitializeW(GetCurrentProcess(), dir.c_str(), TRUE);
    IMAGEHLP_MODULE64 m{};
    m.SizeOfStruct = sizeof m;
    const BOOL got = SymGetModuleInfo64(GetCurrentProcess(), (DWORD64)x->ExceptionRecord->ExceptionAddress, &m);
    if (!ok || !got || m.SymType != SymPdb) say("  (이름을 못 읽음: %d %d %lu 종류 %d %s)\n", ok, got, GetLastError(), (int)m.SymType, m.LoadedPdbName);
  }
  CONTEXT c = *x->ContextRecord;
  for (int i = 0; i < 24 && c.Rip; i++) {
    alignas(SYMBOL_INFO) char b[sizeof(SYMBOL_INFO) + 400]{};
    SYMBOL_INFO *s = (SYMBOL_INFO *)b;
    s->SizeOfStruct = sizeof *s, s->MaxNameLen = 399;
    DWORD64 off = 0, base = 0;
    DWORD col = 0;
    IMAGEHLP_LINE64 l{sizeof l};
    const bool named = SymFromAddr(GetCurrentProcess(), c.Rip, &off, s), lined = SymGetLineFromAddr64(GetCurrentProcess(), c.Rip, &col, &l);
    say("  %s +%llx %s:%lu\n", named ? s->Name : "?", off, lined ? l.FileName : "", lined ? l.LineNumber : 0);
    PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
    if (!f) { c.Rip = *(DWORD64 *)c.Rsp, c.Rsp += 8; continue; }
    void *data; DWORD64 frame_;
    RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame_, nullptr);
  }
  ExitProcess(9);
}
static const bool on = [] {
  Ui::proof = !getenv("SHADOWS_TRACE"); // 빠르기를 재는 동안에는 두 번 놓지 않는다
  Web::sealed = true; // 진짜 기록 서버와 사람들에게 닿지 않는다
  if (const char *n = getenv("SHADOWS_NAMES")) Net::names = Net::Server{string("http://127.0.0.1:") + n, string("ws://127.0.0.1:") + n}; // 시험용 이름표 서버 (names.mjs)
  if (const char *n = getenv("SHADOWS_CLOUD")) Web::stand = (unsigned short)atoi(n); // 시험용 기록 서버 (tools/fake-firebase.mjs)
  Audio::deaf = true, Audio::tap = [](const float *d, int n) { std::lock_guard<std::mutex> l(ear); if (hearing) for (int i = 0; i < n * 2; i++) sound.push_back((int16_t)std::lround(clampd(d[i], -1, 1) * 32767)); };
  if (const char *a = getenv("SHADOWS_APART")) Panel::apart = atoi(a); // 다른 컴퓨터 흉내: 1 메뉴의 판을 함께 쓸 수 없다, 2 되는 듯하다가 안 된다
  const char *f = getenv("SHADOWS_DRIVE"), *l = getenv("SHADOWS_LOG");
  log_ = fopen(l ? l : "drive.log", "wb");
  std::ifstream s(f ? f : "drive.txt");
  for (string t; std::getline(s, t);) { while (!t.empty() && (u8)t.back() <= 32) t.pop_back(); if (!t.empty() && t[0] != '#') todo.push_back(t); }
  if (getenv("SHADOWS_NEWS")) { // 업데이트 시험: 켜질 때 받은 말로 문(pass.cpp)을 지날 수 있는지 적는다
    std::wstring l = GetCommandLineW();
    l.erase(0, l[0] == L'"' ? l.find(L'"', 1) + 1 : std::min(l.find(L' '), l.size()));
    while (!l.empty() && l[0] == L' ') l.erase(0, 1);
    say("문 %d\n", (int)Pass::good(l));
  }
  SetUnhandledExceptionFilter(died), afterFrame = step;
  if (const char *t = getenv("SHADOWS_TRACE")) trace_ = fopen(t, "wb"), inkSeen = inked;
  if ((spyTo = getenv("SHADOWS_SPY"))) DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &mainOne, 0, FALSE, DUPLICATE_SAME_ACCESS), std::thread(spy).detach();
  return true;
}();
