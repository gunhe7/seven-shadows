// 웹 주소 부르기와 웹소켓 (윈도우의 WinHTTP), 해시 (윈도우의 CNG)
#include "web.hpp"
#include "../ui/input.hpp"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>

namespace Web {
static std::mutex gate; // 아래 셋을 지킨다
static std::condition_variable quiet;
static HINTERNET root = nullptr;
static bool over = false;
static int busy = 0; // 일하고 있는 가닥
struct Busy { ~Busy() { std::lock_guard<std::mutex> l(gate); busy--, quiet.notify_all(); } };

static std::wstring wide(const string &s) {
  std::wstring w((size_t)MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), (int)w.size());
  return w;
}
/** 새 가닥에서 f 를 한다. 게임이 끝나는 중이면 아무것도 하지 않는다 */
static bool work(std::function<void(HINTERNET)> f) {
  std::lock_guard<std::mutex> l(gate);
  if (over) return false;
  if (!root) {
    root = WinHttpOpen(L"SHADOWS", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!root) return false;
    WinHttpSetTimeouts(root, 12000, 12000, 12000, 12000);
  }
  busy++;
  std::thread([f = std::move(f), h = root] { Busy b; f(h); }).detach();
  return true;
}
struct Url { std::wstring host, path; INTERNET_PORT port = 0; bool safe = false; };
static bool split(const string &s, Url &u) {
  const std::wstring w = wide(s.starts_with("ws") ? "http" + s.substr(2) : s);
  wchar_t host[256];
  URL_COMPONENTS c{};
  c.dwStructSize = sizeof c, c.lpszHostName = host, c.dwHostNameLength = 256, c.dwUrlPathLength = c.dwExtraInfoLength = (DWORD)-1;
  if (!WinHttpCrackUrl(w.c_str(), 0, 0, &c)) return false;
  u.host = host, u.port = c.nPort, u.safe = c.nScheme == INTERNET_SCHEME_HTTPS;
  u.path = std::wstring(c.lpszUrlPath, c.dwUrlPathLength) + std::wstring(c.lpszExtraInfo, c.dwExtraInfoLength);
  if (u.path.empty()) u.path = L"/";
  if (sealed && stand && u.host.ends_with(L".googleapis.com")) u.host = L"127.0.0.1", u.port = stand, u.safe = false;
  if (sealed && u.host != L"127.0.0.1") return false;
  return true;
}
struct Handle {
  HINTERNET h = nullptr;
  Handle(HINTERNET h = nullptr) : h(h) {}
  ~Handle() { if (h) WinHttpCloseHandle(h); }
  Handle(const Handle &) = delete;
  Handle &operator=(const Handle &) = delete;
};

Later<Reply> fetch(string url, std::optional<string> body, vector<std::pair<string, string>> headers, double ms) {
  const Later<Reply> out;
  const int late = Ui::after(ms, [out] { out.no(Fail("offline")); });
  const auto done = [out, late](int status, string text) { Jobs::fromAfar([=] { Ui::cancel(late); if (status) out.ok({status, text}); else out.no(Fail("offline")); }); };
  Url u;
  if (!split(url, u) || !work([=](HINTERNET h) {
    const Handle c(WinHttpConnect(h, u.host.c_str(), u.port, 0)), r(c.h ? WinHttpOpenRequest(c.h, body ? L"POST" : L"GET", u.path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, u.safe ? WINHTTP_FLAG_SECURE : 0) : nullptr);
    if (!r.h) return done(0, "");
    std::wstring head;
    for (const auto &[k, v] : headers) head += wide(k + ": " + v + "\r\n");
    if (body) head += L"Content-Type: application/json\r\n";
    DWORD zip = WINHTTP_DECOMPRESSION_FLAG_ALL, no = WINHTTP_DISABLE_COOKIES;
    WinHttpSetOption(r.h, WINHTTP_OPTION_DECOMPRESSION, &zip, sizeof zip), WinHttpSetOption(r.h, WINHTTP_OPTION_DISABLE_FEATURE, &no, sizeof no);
    const DWORD n = body ? (DWORD)body->size() : 0;
    if (!WinHttpSendRequest(r.h, head.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : head.c_str(), (DWORD)-1, n ? (void *)body->data() : nullptr, n, n, 0) || !WinHttpReceiveResponse(r.h, nullptr)) return done(0, "");
    DWORD status = 0, size = sizeof status;
    WinHttpQueryHeaders(r.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    string text;
    for (char part[16384];;) {
      DWORD got = 0;
      if (!WinHttpReadData(r.h, part, sizeof part, &got) || text.size() > 8 << 20) return done(0, "");
      if (!got) break;
      text.append(part, got);
    }
    done((int)status, text);
  })) Ui::cancel(late), out.no(Fail("offline"));
  return out;
}

struct Hash { // 이어서 넣는 SHA-256
  BCRYPT_HASH_HANDLE h = nullptr;
  Hash() { BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &h, nullptr, 0, nullptr, 0, 0); }
  ~Hash() { BCryptDestroyHash(h); }
  void add(const void *p, size_t n) { BCryptHashData(h, (PUCHAR)p, (ULONG)n, 0); }
  string hex() { u8 d[32]{}; BCryptFinishHash(h, d, 32, 0); string o; for (const u8 b : d) o += "0123456789abcdef"[b >> 4], o += "0123456789abcdef"[b & 15]; return o; }
};
static string hashOf(const std::wstring &path) {
  FILE *f = _wfopen(path.c_str(), L"rb");
  if (!f) return "";
  Hash h;
  vector<char> b(1 << 20);
  for (size_t n; (n = fread(b.data(), 1, b.size(), f)) > 0;) h.add(b.data(), n);
  fclose(f);
  return h.hex();
}
Later<string> hash(std::wstring path) {
  const Later<string> out;
  if (!work([=](HINTERNET) { Jobs::fromAfar([out, h = hashOf(path)] { out.ok(h); }); })) out.ok("");
  return out;
}
Later<bool> save(string url, std::wstring to, string sha256, std::shared_ptr<Flow> flow) {
  const Later<bool> out;
  const auto done = [out](bool ok) { Jobs::fromAfar([=] { out.ok(ok); }); };
  Url u;
  if (!split(url, u) || !(u.safe || u.host == L"127.0.0.1") || !work([=](HINTERNET root) {
    if (hashOf(to) == sha256) { WIN32_FILE_ATTRIBUTE_DATA a{}; GetFileAttributesExW(to.c_str(), GetFileExInfoStandard, &a), flow->got += a.nFileSizeLow; return done(true); }
    const Handle c(WinHttpConnect(root, u.host.c_str(), u.port, 0)), r(c.h ? WinHttpOpenRequest(c.h, L"GET", u.path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, u.safe ? WINHTTP_FLAG_SECURE : 0) : nullptr);
    DWORD status = 0, size = sizeof status;
    if (!r.h || !WinHttpSendRequest(r.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) || !WinHttpReceiveResponse(r.h, nullptr)) return done(false);
    WinHttpQueryHeaders(r.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    FILE *f = status == 200 ? _wfopen(to.c_str(), L"wb") : nullptr;
    if (!f) return done(false);
    Hash h;
    vector<char> b(256 << 10);
    bool good = true;
    for (size_t all = 0;;) {
      DWORD got = 0;
      if (flow->stop || !WinHttpReadData(r.h, b.data(), (DWORD)b.size(), &got) || (all += got) > (size_t)1 << 30) { good = false; break; }
      if (!got) break;
      h.add(b.data(), got);
      if (fwrite(b.data(), 1, got, f) != got) { good = false; break; }
      flow->got += got;
    }
    good = fclose(f) == 0 && good && h.hex() == sha256;
    if (!good) DeleteFileW(to.c_str());
    done(good);
  })) out.ok(false);
  return out;
}

// ------------------------------------------------ 웹소켓
struct Line : Socket, std::enable_shared_from_this<Line> {
  std::mutex m;
  std::condition_variable more;
  std::deque<string> out;
  HINTERNET ws = nullptr;
  bool shut = false; // 내가 닫았거나 끊겼다
  bool said = false; // 게임의 가닥에서만 본다: 닫혔다고 알렸다

  void send(string s) override { std::lock_guard<std::mutex> l(m); if (!shut) out.push_back(std::move(s)), more.notify_all(); }
  void close() override { said = true, end(); }
  void end() {
    std::lock_guard<std::mutex> l(m);
    if (shut) return;
    shut = true, more.notify_all();
    if (ws) WinHttpWebSocketShutdown(ws, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0), WinHttpCloseHandle(ws), ws = nullptr; // 기다리던 읽기가 풀려난다
  }
  void tell(std::function<void(Line &)> f) { Jobs::fromAfar([me = shared_from_this(), f = std::move(f)] { if (!me->said) f(*me); }); }
  void gone() { end(), tell([](Line &q) { q.said = true; if (q.closed) q.closed(); }); }
  void run(HINTERNET root, const Url &u) {
    const Handle c(WinHttpConnect(root, u.host.c_str(), u.port, 0));
    HINTERNET w = nullptr;
    {
      const Handle r(c.h ? WinHttpOpenRequest(c.h, L"GET", u.path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, u.safe ? WINHTTP_FLAG_SECURE : 0) : nullptr);
      if (r.h && WinHttpSetOption(r.h, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) && WinHttpSendRequest(r.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r.h, nullptr)) w = WinHttpWebSocketCompleteUpgrade(r.h, 0);
    }
    if (!w) return gone();
    {
      std::lock_guard<std::mutex> l(m);
      if (shut) return (void)WinHttpCloseHandle(w);
      ws = w;
    }
    DWORD never = 0;
    WinHttpSetOption(w, WINHTTP_OPTION_RECEIVE_TIMEOUT, &never, sizeof never);
    if (!work([me = shared_from_this(), w](HINTERNET) { me->write(w); })) return gone();
    tell([](Line &q) { if (q.opened) q.opened(); });
    string all;
    for (char part[16384];;) {
      DWORD got = 0;
      WINHTTP_WEB_SOCKET_BUFFER_TYPE kind{};
      if (WinHttpWebSocketReceive(w, part, sizeof part, &got, &kind) != NO_ERROR || kind == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE || all.size() > 4 << 20) return gone();
      all.append(part, got);
      if (kind == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE || kind == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) tell([s = std::move(all)](Line &q) { if (q.text) q.text(s); }), all = "";
    }
  }
  void write(HINTERNET w) {
    for (;;) {
      string s;
      {
        std::unique_lock<std::mutex> l(m);
        more.wait(l, [&] { return shut || !out.empty(); });
        if (shut) return;
        s = std::move(out.front()), out.pop_front();
      }
      if (WinHttpWebSocketSend(w, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, s.data(), (DWORD)s.size()) != NO_ERROR) return gone();
    }
  }
};
static std::mutex linesGate;
static vector<std::weak_ptr<Line>> lines;
std::shared_ptr<Socket> socket(const string &url) {
  const auto s = std::make_shared<Line>();
  { std::lock_guard<std::mutex> l(linesGate); std::erase_if(lines, [](const auto &q) { return q.expired(); }), lines.push_back(s); }
  Url u;
  if (!split(url, u) || !work([s, u](HINTERNET h) { s->run(h, u); })) s->gone();
  return s;
}

// ------------------------------------------------ 해시와 무작위
string sha256(std::string_view s) {
  u8 d[32]{};
  BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)s.data(), (ULONG)s.size(), d, 32);
  string o;
  for (const u8 b : d) o += "0123456789abcdef"[b >> 4], o += "0123456789abcdef"[b & 15];
  return o;
}
void luck(void *to, size_t n) { if (BCryptGenRandom(nullptr, (PUCHAR)to, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) throw std::runtime_error("무작위 값을 만들지 못함"); }
string uuid() {
  u8 b[16];
  luck(b, 16), b[6] = (b[6] & 15) | 64, b[8] = (b[8] & 63) | 128;
  char s[40];
  snprintf(s, sizeof s, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
  return s;
}

void close() {
  { std::lock_guard<std::mutex> l(gate); over = true; }
  { std::lock_guard<std::mutex> l(linesGate); for (const auto &q : lines) if (const auto s = q.lock()) s->end(); }
  std::unique_lock<std::mutex> l(gate);
  quiet.wait_for(l, std::chrono::milliseconds(1500), [] { return busy == 0; });
}
} // namespace Web
