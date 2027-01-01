// 차례 맞추기 (SCTP, RFC 9260 가운데 데이터 채널에 필요한 것) 와 채널 열기 (RFC 8832)
#include "line.hpp"

namespace Net {
constexpr u16 PORT = 5000;
constexpr size_t MTU = 1150, BODY = MTU - 12 - 16;
constexpr u32 WINDOW = 1 << 20;
enum { DATA, INIT, INIT_ACK, SACK, HEARTBEAT, HEARTBEAT_ACK, ABORT, SHUTDOWN, SHUTDOWN_ACK, ERROR_, COOKIE_ECHO, COOKIE_ACK, SHUTDOWN_COMPLETE = 14, RECONFIG = 130 };
static bool after(u32 a, u32 b) { return (int32_t)(a - b) > 0; } // 번호는 한 바퀴 돌아 0 으로 온다

u32 crc32c(string_view s) {
  static const auto table = [] { std::array<u32, 256> t; for (u32 i = 0; i < 256; i++) { u32 c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0x82f63b78u : c >> 1; t[i] = c; } return t; }();
  u32 c = ~0u;
  for (const char b : s) c = c >> 8 ^ table[(c ^ (u8)b) & 255];
  return ~c;
}
static string chunk(int type, int flags, string_view body) { string o; put(o, type, 1), put(o, flags, 1), put(o, body.size() + 4, 2), o += body; while (o.size() % 4) o += '\0'; return o; }
static string param(int type, string_view body) { string o; put(o, type, 2), put(o, body.size() + 4, 2), o += body; while (o.size() % 4) o += '\0'; return o; }

string Sctp::head(u32 tag) const { string o; put(o, PORT, 2), put(o, PORT, 2), put(o, tag, 4), put(o, 0, 4); return o; }
void Sctp::ship(string p) { const u32 c = crc32c(p); for (int i = 0; i < 4; i++) p[8 + i] = (char)(c >> (8 * i)); out(std::move(p)); }
void Sctp::fail() { if (dead) return; dead = true, up = false; if (closed) closed(); }

void Sctp::start(const string &l, bool e) {
  label = l, mine = !l.empty(), even = e, stream = even ? 0 : 1;
  dice(&myTag, 4), dice(&tsn, 4), secret.resize(16), dice(secret.data(), 16);
  if (!myTag) myTag = 1;
  firstTsn = tsn, hello();
}
static string greeting(u32 tag, u32 tsn) {
  string b;
  put(b, tag, 4), put(b, WINDOW, 4), put(b, 1024, 2), put(b, 1024, 2), put(b, tsn, 4);
  return b + param(0x8008, string("\x82", 1)); // 채널을 닫는 말(RE-CONFIG)을 알아듣는다
}
void Sctp::hello() { stage = 1, sentAt = nowMs(), ship(head(0) + chunk(INIT, 0, greeting(myTag, firstTsn))); }
void Sctp::echo() { stage = 2, sentAt = nowMs(), ship(head(peerTag) + chunk(COOKIE_ECHO, 0, cookie)); }
void Sctp::establish() {
  if (live) return;
  live = true, stage = 0, tries = 0;
  if (!mine) return;
  string b;
  put(b, 3, 1), put(b, 0, 1), put(b, 256, 2), put(b, 0, 4), put(b, label.size(), 2), put(b, 0, 2), b += label;
  push(b, 50), up = true;
  if (opened) opened();
}

void Sctp::feed(string_view p) {
  if (dead || p.size() < 16) return;
  Reader r(p);
  r.num(4);
  const u32 tag = r.num(4);
  string copy(p);
  const u32 sum = (u8)p[8] | (u8)p[9] << 8 | (u8)p[10] << 16 | (u32)(u8)p[11] << 24;
  copy[8] = copy[9] = copy[10] = copy[11] = 0;
  if (sum != crc32c(copy)) return;
  r.num(4);
  bool data = false;
  while (r.left() >= 4 && !dead) {
    const u8 type = (u8)r.num(1), flags = (u8)r.num(1);
    const size_t n = r.num(2);
    if (n < 4) return;
    const string_view body = r.take(n - 4);
    if (r.bad) return;
    if (n % 4) r.take(std::min(r.left(), 4 - n % 4));
    if (type == INIT ? tag != 0 : tag != myTag && !(type == ABORT && flags & 1 && tag == peerTag)) return;
    Reader b(body);
    switch (type) {
      case DATA: if (live) take(flags, body), data = true; break;
      case INIT: { // 두 쪽이 함께 인사한다. 내가 보낸 인사와 같은 이름표로 답한다
        const u32 t = b.num(4), w = b.num(4);
        b.num(4);
        const u32 first = b.num(4);
        if (b.bad || !t || live) break;
        string c = secret;
        put(c, t, 4), put(c, first, 4), put(c, w, 4);
        ship(head(t) + chunk(INIT_ACK, 0, greeting(myTag, firstTsn) + param(7, c)));
        break;
      }
      case INIT_ACK: {
        if (stage != 1) break;
        const u32 t = b.num(4), w = b.num(4);
        b.num(4);
        const u32 first = b.num(4);
        string c;
        while (b.left() >= 4 && !b.bad) {
          const u32 k = b.num(2), len = b.num(2);
          if (len < 4) break;
          const string_view v = b.take(len - 4);
          if (len % 4) b.take(std::min<size_t>(b.left(), 4 - len % 4));
          if (k == 7 && !b.bad) c = v;
        }
        if (!t || c.empty() || c.size() > 1000) break;
        peerTag = t, room = w, cum = first - 1, cookie = c, tries = 0, echo();
        break;
      }
      case COOKIE_ECHO: {
        if (body.size() != 28 || body.substr(0, 16) != secret) break;
        b.take(16);
        const u32 t = b.num(4), first = b.num(4), w = b.num(4);
        if (!live) peerTag = t, cum = first - 1, room = w;
        else if (t != peerTag) break;
        ship(head(peerTag) + chunk(COOKIE_ACK, 0, "")), establish();
        break;
      }
      case COOKIE_ACK: if (stage == 2) establish(); break;
      case SACK: if (live) heard(body); break;
      case HEARTBEAT: if (body.size() <= 1000) ship(head(peerTag) + chunk(HEARTBEAT_ACK, 0, body)); break;
      case ABORT: return fail();
      case SHUTDOWN: ship(head(peerTag) + chunk(SHUTDOWN_ACK, 0, "")); return fail();
      case SHUTDOWN_ACK: ship(head(peerTag) + chunk(SHUTDOWN_COMPLETE, 0, "")); return fail();
      case RECONFIG: { // 상대가 채널을 닫는다 (RFC 6525)
        if (!live) break;
        const u32 k = b.num(2), len = b.num(2), ask = b.num(4);
        if (b.bad || k != 13 || len < 16) break;
        string a;
        put(a, ask, 4), put(a, 1, 4), ship(head(peerTag) + chunk(RECONFIG, 0, param(16, a)));
        return fail();
      }
      default: if (type >= 0x80) break; return; // 모르는 말. 앞의 두 비트가 어떻게 할지 알려 준다
    }
  }
  if (data && !dead) { if (++unsaid >= 2 || !ahead.empty()) sack(); else if (!ackAt) ackAt = nowMs() + 20; }
  if (live && !dead) flush();
}

// ------------------------------------------------ 받기
void Sctp::take(u8 flags, string_view body) {
  Reader r(body);
  const u32 t = r.num(4);
  const u16 s = (u16)r.num(2);
  r.num(2);
  const u32 kind = r.num(4);
  if (r.bad || !r.left()) return;
  if (!after(t, cum) || t - cum > 8192 || ahead.contains(t)) { unsaid = 2; return; } // 두 번 왔다. 받았다는 말이 가지 않은 것이다
  if (aheadBytes + r.left() > WINDOW) return;
  Heard h{flags, s, kind, string(r.take(r.left()))};
  if (t != cum + 1) { aheadBytes += h.body.size(), ahead.emplace(t, std::move(h)); return; }
  cum = t, deliver(h);
  for (auto i = ahead.find(cum + 1); i != ahead.end() && !dead; i = ahead.find(cum + 1)) {
    const Heard q = std::move(i->second);
    aheadBytes -= q.body.size(), ahead.erase(i), cum++, deliver(q);
  }
}
void Sctp::deliver(const Heard &h) {
  if (h.flags & 2) whole.clear(), half = true;
  if (!half) return;
  if (whole.size() + h.body.size() > 262144) return fail(); // 이렇게 긴 말은 없다
  whole += h.body;
  if (!(h.flags & 1)) return;
  half = false;
  string m;
  m.swap(whole);
  if (h.kind == 50) {
    if (m[0] != 3 || mine || up) return;
    stream = h.stream, push(string("\x02", 1), 50), up = true;
    if (opened) opened();
  } else if (h.kind == 51 || h.kind == 53) { if (up && h.stream == stream && got) got(std::move(m)); }
}
void Sctp::sack() {
  string b, gaps;
  int n = 0;
  put(b, cum, 4), put(b, WINDOW - aheadBytes, 4);
  vector<u32> l;
  for (const auto &[t, h] : ahead) l.push_back(t - cum);
  std::sort(l.begin(), l.end()); // 번호가 한 바퀴 도는 곳에서도 거리 순으로
  for (size_t i = 0, j; i < l.size() && n < 200; i = j, n++) { for (j = i + 1; j < l.size() && l[j] == l[j - 1] + 1;) j++; put(gaps, l[i], 2), put(gaps, l[j - 1], 2); }
  put(b, n, 2), put(b, 0, 2), b += gaps, unsaid = 0, ackAt = 0;
  ship(head(peerTag) + chunk(SACK, 0, b));
}

// ------------------------------------------------ 보내기
size_t Sctp::inFlight() const { size_t n = 0; for (const Piece &p : flying) if (!p.acked && !p.lost) n += p.body.size(); return n; }
void Sctp::push(string s, u32 kind) {
  for (size_t at = 0; at < s.size() || !at; at += BODY) {
    Piece p;
    p.stream = stream, p.ssn = ssn, p.kind = kind, p.tsn = tsn++, p.flags = (u8)((at ? 0 : 2) | (at + BODY >= s.size() ? 1 : 0)), p.body = s.substr(at, BODY);
    queue.push_back(std::move(p));
  }
  ssn++;
}
void Sctp::send(string s) { if (!up || dead || s.empty()) return; if (queue.size() > 20000) return fail(); push(std::move(s), 53), flush(); }
void Sctp::flush() {
  const double now = nowMs();
  string p = head(peerTag);
  const size_t bare = p.size();
  size_t fly = inFlight();
  if (unsaid && (!queue.empty())) sack(); // 말할 것이 있을 때 함께 알린다
  const auto add = [&](Piece &q) {
    string b;
    put(b, q.tsn, 4), put(b, q.stream, 2), put(b, q.ssn, 2), put(b, q.kind, 4), b += q.body;
    const string c = chunk(DATA, q.flags, b);
    if (p.size() + c.size() > MTU + 4) ship(std::move(p)), p = head(peerTag);
    p += c, q.sentAt = now, q.tries++, q.lost = false, q.missed = 0, fly += q.body.size();
    if (!timer) timer = now;
  };
  for (Piece &q : flying) if (q.lost && !q.acked && (fly + q.body.size() <= cwnd || !fly)) add(q);
  while (!queue.empty() && ((fly + queue.front().body.size() <= std::min(cwnd, room)) || !fly)) flying.push_back(std::move(queue.front())), queue.pop_front(), add(flying.back());
  if (p.size() > bare) ship(std::move(p));
}
void Sctp::heard(string_view body) {
  Reader r(body);
  const u32 c = r.num(4), w = r.num(4), n = r.num(2);
  r.num(2);
  if (r.bad || flying.empty() ? r.bad : after(c, flying.back().tsn)) return;
  const double now = nowMs();
  size_t acked = 0;
  bool moved = false;
  const bool full = inFlight() + BODY >= cwnd;
  u32 best = 0;
  bool any = false;
  const auto measure = [&](const Piece &p) {
    if (p.tries != 1) return;
    const double rtt = now - p.sentAt;
    if (!srtt) srtt = rtt, var = rtt / 2; else var = var * 0.75 + std::fabs(srtt - rtt) * 0.25, srtt = srtt * 0.875 + rtt * 0.125;
    rto = std::clamp(srtt + std::max(10.0, 4 * var), 200.0, 3000.0);
  };
  while (!flying.empty() && !after(flying.front().tsn, c)) { const Piece &p = flying.front(); if (!p.acked) { acked += p.body.size(); if (flying.size() == 1 || flying[1].tsn != p.tsn + 1 || after(flying[1].tsn, c)) measure(p); } flying.pop_front(), moved = true; }
  for (u32 i = 0; i < n && !r.bad; i++) {
    const u32 a = r.num(2), b = r.num(2);
    if (r.bad || a > b) break;
    for (Piece &p : flying) if (const u32 d = p.tsn - c; d >= a && d <= b) { if (!p.acked) p.acked = true, p.lost = false, acked += p.body.size(), measure(p); if (!any || after(p.tsn, best)) best = p.tsn, any = true; }
  }
  room = w;
  bool gone = false;
  if (any && acked) for (Piece &p : flying) if (!p.acked && !p.lost && after(best, p.tsn) && ++p.missed >= 3 && !p.rushed) p.lost = p.rushed = gone = true;
  if (gone) high = std::max(cwnd / 2, 4 * MTU), cwnd = high;
  if (acked && full && moved) { if (cwnd <= high) cwnd += std::min(acked, MTU); else if ((grown += acked) >= cwnd) grown = 0, cwnd += MTU; cwnd = std::min(cwnd, (size_t)1 << 20); }
  if (moved || acked) timer = flying.empty() ? 0 : now, tries = 0;
}
void Sctp::tick(double now) {
  if (dead) return;
  if (stage && now - sentAt > rto) { // 인사가 닿지 않았다
    if (++tries > 12) return fail();
    rto = std::min(rto * 1.5, 3000.0);
    if (stage == 1) hello(); else echo();
  }
  if (!live) return;
  if (ackAt && now >= ackAt) sack();
  if (timer && now - timer > rto) {
    if (++tries > 12) return fail();
    high = std::max(cwnd / 2, 4 * MTU), cwnd = MTU, rto = std::min(rto * 2, 3000.0), timer = 0;
    for (Piece &p : flying) if (!p.acked) p.lost = true, p.rushed = false;
    flush();
  }
}
void Sctp::abort() { if (dead) return; if (peerTag) ship(head(peerTag) + chunk(ABORT, 0, param(12, ""))); dead = true, up = false; }
} // namespace Net
