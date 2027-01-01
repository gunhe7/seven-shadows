// 두 컴퓨터를 직접 잇는 줄의 속: 잠금(DTLS 1.2)과 차례 맞추기(SCTP). 크롬의 WebRTC 데이터 채널과 말이 통한다
// 여기 있는 것은 모두 통신 가닥 하나에서만 쓴다. 상대가 보낸 것은 믿지 않으므로 읽을 때마다 끝을 확인한다
#pragma once
#include <deque>
#include <functional>
#include <map>
#include "../ui/base.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define SECURITY_WIN32
#include <winsock2.h>
#include <windows.h>
#include <wincrypt.h>
#include <security.h>

namespace Net {
using std::function, std::string_view;
/** 큰 자리부터 적힌 글을 읽는다. 끝을 넘으면 bad 가 서고 0 을 준다 */
struct Reader {
  const u8 *p, *end;
  bool bad = false;
  Reader(string_view s) : p((const u8 *)s.data()), end(p + s.size()) {}
  size_t left() const { return (size_t)(end - p); }
  u32 num(int n) { if (left() < (size_t)n) { bad = true, p = end; return 0; } u32 v = 0; while (n--) v = v << 8 | *p++; return v; }
  string_view take(size_t n) { if (left() < n) { bad = true, p = end; return {}; } const string_view s((const char *)p, n); p += n; return s; }
};
inline void put(string &o, uint64_t v, int n) { while (n--) o += (char)(v >> (8 * n)); }
void dice(void *p, size_t n); // 아무도 맞힐 수 없는 수
double nowMs();
u32 crc32c(string_view s);

/** 이 컴퓨터가 이번에 쓸 증명서. 상대는 지문(fingerprint)으로만 알아본다 */
struct Paper { PCCERT_CONTEXT cert = nullptr; string print; };
const Paper &paper();

/** 잠금. 윈도우의 Schannel 을 쓴다 */
struct Dtls {
  bool server = false, done = false, dead = false;
  string want; // 상대의 지문. 다르면 끊는다
  function<void(string_view)> out, got;
  function<void()> ready;
  ~Dtls();
  void start(bool server), feed(string_view datagram), tick(double now), bye();
  bool send(string_view s);

private:
  CredHandle cred{};
  CtxtHandle ctx{};
  bool hasCred = false, hasCtx = false, leaving = false;
  SecPkgContext_StreamSizes sizes{};
  vector<string> flight; // 마지막에 보낸 묶음. 대답이 없으면 다시 보낸다
  double sentAt = 0, gap = 400;
  int tries = 0;
  string hello; // 여러 조각으로 온 첫 인사를 모은다
  vector<bool> had;
  void step(string in), finish(), again();
  bool gather(string_view datagram, string &whole);
};

/** 차례대로, 빠짐없이. 데이터 채널 하나만 쓴다 */
struct Sctp {
  function<void(string)> out;       // 한 덩이를 보낸다
  function<void()> opened, closed;  // 채널이 열렸다 / 닫혔다
  function<void(string)> got;       // 말 하나
  /** label 이 있으면 내가 채널을 연다. even = 내가 짝수 번호를 쓴다 (잠금을 먼저 건 쪽) */
  void start(const string &label, bool even), feed(string_view packet), tick(double now), send(string s), abort();
  bool idle() const { return queue.empty() && flying.empty(); }
  bool up = false, dead = false;

private:
  struct Piece { u32 tsn = 0; u8 flags = 0; u16 stream = 0, ssn = 0; u32 kind = 0; string body; double sentAt = 0; int tries = 0, missed = 0; bool acked = false, lost = false, rushed = false; };
  struct Heard { u8 flags; u16 stream; u32 kind; string body; };
  string label;
  bool even = false, mine = false, live = false;
  u32 myTag = 0, peerTag = 0, tsn = 0, cum = 0; // cum = 여기까지 빠짐없이 받았다
  u32 firstTsn = 0;
  string cookie, secret;
  int stage = 0, tries = 0; // 1 = 인사를 보냈다, 2 = 쿠키를 돌려보냈다
  double sentAt = 0, rto = 500, srtt = 0, var = 0, timer = 0, ackAt = 0;
  u16 stream = 0, ssn = 0;
  std::deque<Piece> queue, flying;
  std::map<u32, Heard> ahead; // 빠진 것을 기다리는 말들. 열쇠는 cum 과의 거리가 아니라 번호 그대로
  size_t aheadBytes = 0, cwnd = 4380, room = 65536, high = 1 << 20;
  size_t grown = 0;
  int unsaid = 0; // 아직 받았다고 말하지 않은 덩이
  string whole;
  bool half = false;
  string head(u32 tag) const;
  void ship(string packet), hello(), echo(), establish(), take(u8 flags, string_view body), deliver(const Heard &h), heard(string_view body), sack(), flush(), push(string s, u32 kind), fail();
  size_t inFlight() const;
};
} // namespace Net
