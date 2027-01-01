// 두 컴퓨터를 직접 잇는 줄 (WebRTC 데이터 채널). 길 찾기(ICE)는 여기서 하고, 잠금은 dtls.cpp, 차례 맞추기는 sctp.cpp 가 한다
// 길은 셋이다: 같은 공유기 안에서 바로, 공유기 밖의 주소로 바로, 그것도 안 되면 중계 서버를 거쳐서
#include "peer.hpp"
#include "rtc.hpp"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <mutex>
#include <thread>
#include "line.hpp"
#include <bcrypt.h>
#ifndef BCRYPT_HMAC_SHA1_ALG_HANDLE
#define BCRYPT_HMAC_SHA1_ALG_HANDLE ((BCRYPT_ALG_HANDLE)0x000000a1)
#endif

namespace Net {
Helpers helpers = {"stun.l.google.com:19302", {"eu-0.turn.peerjs.com:3478", "us-0.turn.peerjs.com:3478"}, "peerjs", "peerjsp"}; // 웹 게임(PeerJS)이 쓰는 것과 같다
double lossy = 0, twisty = 0;

// ------------------------------------------------ 주소
struct Addr {
  sockaddr_storage s{};
  bool v6() const { return s.ss_family == AF_INET6; }
  int size() const { return v6() ? sizeof(sockaddr_in6) : sizeof(sockaddr_in); }
  u16 port() const { return ntohs(v6() ? ((sockaddr_in6 *)&s)->sin6_port : ((sockaddr_in *)&s)->sin_port); }
  const u8 *raw() const { return v6() ? (const u8 *)&((sockaddr_in6 *)&s)->sin6_addr : (const u8 *)&((sockaddr_in *)&s)->sin_addr; }
  string bytes() const { return string((const char *)raw(), v6() ? 16 : 4); }
  string text() const { char b[64]{}; inet_ntop(s.ss_family, raw(), b, sizeof b); return b; }
  bool operator==(const Addr &o) const { return s.ss_family == o.s.ss_family && port() == o.port() && bytes() == o.bytes(); }
  static std::optional<Addr> of(string_view ip, int port) {
    Addr a;
    if (port <= 0 || port > 65535 || (ip.size() != 4 && ip.size() != 16)) return {};
    if (ip.size() == 4) { auto &q = *(sockaddr_in *)&a.s; q.sin_family = AF_INET, q.sin_port = htons((u16)port), memcpy(&q.sin_addr, ip.data(), 4); }
    else { auto &q = *(sockaddr_in6 *)&a.s; q.sin6_family = AF_INET6, q.sin6_port = htons((u16)port), memcpy(&q.sin6_addr, ip.data(), 16); }
    return a;
  }
  static std::optional<Addr> read(const string &ip, int port) {
    char b[16];
    if (inet_pton(AF_INET, ip.c_str(), b) == 1) return of({b, 4}, port);
    if (inet_pton(AF_INET6, ip.c_str(), b) == 1) return of({b, 16}, port);
    return {};
  }
};

// ------------------------------------------------ STUN: 길을 묻고 답하는 말
constexpr u32 COOKIE = 0x2112A442;
enum { BIND = 1, ALLOCATE = 3, REFRESH = 4, SEND_IND = 0x16, DATA_IND = 0x17, PERMIT = 8, OK_ = 0x100, NO_ = 0x110 };
enum { USERNAME = 6, INTEGRITY = 8, ERROR_CODE = 9, LIFETIME = 0xD, XOR_PEER = 0x12, DATA_ATTR = 0x13, REALM = 0x14, NONCE = 0x15, XOR_RELAYED = 0x16, TRANSPORT = 0x19, XOR_MAPPED = 0x20, PRIORITY = 0x24, USE = 0x25, FINGER = 0x8028, CONTROLLED = 0x8029, CONTROLLING = 0x802A };
static string hmac(const string &key, string_view s) { string h(20, 0); BCryptHash(BCRYPT_HMAC_SHA1_ALG_HANDLE, (PUCHAR)key.data(), (ULONG)key.size(), (PUCHAR)s.data(), (ULONG)s.size(), (PUCHAR)h.data(), 20); return h; }
static string md5(const string &s) { string h(16, 0); BCryptHash(BCRYPT_MD5_ALG_HANDLE, nullptr, 0, (PUCHAR)s.data(), (ULONG)s.size(), (PUCHAR)h.data(), 16); return h; }
static u32 crc32(string_view s) { u32 c = ~0u; for (const char b : s) { c ^= (u8)b; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; } return ~c; }
static string luck(size_t n) { string s(n, 0); dice(s.data(), n); return s; }

struct Stun {
  string b;
  Stun(int type, const string &id) { Net::put(b, type, 2), Net::put(b, 0, 2), Net::put(b, COOKIE, 4), b += id; }
  void length(size_t n) { b[2] = (char)(n >> 8), b[3] = (char)n; }
  Stun &add(int type, string_view v) { Net::put(b, type, 2), Net::put(b, v.size(), 2), b += v; while (b.size() % 4) b += '\0'; return *this; }
  Stun &num(int type, uint64_t v, int n) { string s; Net::put(s, v, n); return add(type, s); }
  Stun &addr(int type, const Addr &a) {
    string s;
    Net::put(s, a.v6() ? 2 : 1, 2), Net::put(s, a.port() ^ (COOKIE >> 16), 2);
    const string raw = a.bytes();
    for (size_t i = 0; i < raw.size(); i++) s += (char)(raw[i] ^ b[4 + i]);
    return add(type, s);
  }
  string sign(const string &key, bool finger = true) {
    if (!key.empty()) length(b.size() - 20 + 24), add(INTEGRITY, hmac(key, b));
    if (finger) length(b.size() - 20 + 8), num(FINGER, crc32(b) ^ 0x5354554e, 4);
    length(b.size() - 20);
    return std::move(b);
  }
};
struct Heard { // 받은 STUN 말
  int type = 0;
  string id, whole;
  std::map<int, string_view> has;
  size_t signedAt = 0;
  static std::optional<Heard> read(string_view s) {
    if (s.size() < 20 || (u8)s[0] > 3) return {};
    Heard h;
    h.whole = s;
    Reader r(h.whole);
    h.type = (int)r.num(2);
    const u32 n = r.num(2), c = r.num(4);
    h.id = r.take(12);
    if (c != COOKIE || n != s.size() - 20 || n % 4) return {};
    while (r.left() >= 4) {
      const size_t at = h.whole.size() - r.left();
      const int t = (int)r.num(2);
      const size_t len = r.num(2);
      const string_view v = r.take(len);
      if (len % 4) r.take(4 - len % 4);
      if (r.bad) return {};
      if (h.signedAt && t != FINGER) continue; // 서명 뒤에 붙은 것은 믿지 않는다
      if (t == INTEGRITY) h.signedAt = at;
      h.has.emplace(t, v);
    }
    return h;
  }
  Heard() = default;
  Heard(const Heard &) = delete; // has 가 whole 을 가리킨다
  Heard(Heard &&o) : type(o.type), id(o.id), whole(o.whole), signedAt(o.signedAt) { for (const auto &[t, v] : o.has) has.emplace(t, string_view(whole).substr((size_t)(v.data() - o.whole.data()), v.size())); }
  bool by(const string &key) const {
    const auto i = has.find(INTEGRITY);
    if (i == has.end() || i->second.size() != 20) return false;
    string b = whole.substr(0, signedAt);
    const size_t n = signedAt + 24 - 20;
    b[2] = (char)(n >> 8), b[3] = (char)n;
    const string want = hmac(key, b);
    u8 d = 0;
    for (int k = 0; k < 20; k++) d |= (u8)(want[k] ^ i->second[k]);
    return !d;
  }
  string_view get(int t) const { const auto i = has.find(t); return i == has.end() ? string_view() : i->second; }
  std::optional<Addr> addr(int t) const {
    const string_view v = get(t);
    if (v.size() != 8 && v.size() != 20) return {};
    string raw(v.substr(4));
    for (size_t i = 0; i < raw.size(); i++) raw[i] ^= whole[4 + i];
    return Addr::of(raw, ((u8)v[2] << 8 | (u8)v[3]) ^ (COOKIE >> 16));
  }
  int error() const { const string_view v = get(ERROR_CODE); return v.size() < 4 ? 0 : (v[2] & 7) * 100 + (u8)v[3]; }
};

// ------------------------------------------------ 통신 가닥. 줄이 하나도 없으면 잔다
struct Link;
struct Hub {
  std::mutex gate;
  vector<function<void()>> todo;
  std::thread body;
  SOCKET bell = INVALID_SOCKET;
  Addr door;
  bool stop = false, on = false;
  vector<std::shared_ptr<Link>> links;
  void post(function<void()> f);
  void run();
};
static Hub &hub() { static Hub *h = new Hub; return *h; } // 늦게 온 주소가 말을 걸어도 되게 지우지 않는다
static void speak(function<void()> f) { hub().post(std::move(f)); }

/** 이름을 주소로 바꾼다. 오래 걸릴 수 있어 따로 한다 */
static void resolve(const string &host, int port, function<void(const Addr &)> f) {
  if (const auto a = Addr::read(host, port)) return f(*a);
  std::thread([=] {
    addrinfo want{}, *l = nullptr;
    want.ai_family = AF_INET, want.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host.c_str(), nullptr, &want, &l) || !l) return;
    if (const auto a = Addr::of(string_view((const char *)&((sockaddr_in *)l->ai_addr)->sin_addr, 4), port)) speak([=] { f(*a); });
    freeaddrinfo(l);
  }).detach();
}
static std::pair<string, int> hostPort(const string &s) { const size_t i = s.rfind(':'); return i == string::npos ? std::pair{s, 3478} : std::pair{s.substr(0, i), atoi(s.c_str() + i + 1)}; }

struct Real;
struct Link : std::enable_shared_from_this<Link> {
  std::weak_ptr<Real> owner;
  bool caller = false, ended = false, answered = false;
  string label, ufrag, pwd, theirUfrag, theirPwd, theirPrint, mid = "0", state = "new";
  uint64_t tie = 0;
  SOCKET s4 = INVALID_SOCKET, s6 = INVALID_SOCKET;
  Dtls dtls;
  Sctp sctp;
  bool locked = false; // 잠그기를 시작했다
  double born = 0, over = 0, heardAt = 0, askedAt = 0, checkAt = 0, firstAt = 0;

  struct Relay { Addr at, mine; string realm, nonce, key, id; int step = 0, tries = 0; double sentAt = 0, freshAt = 0; bool up = false, named = false; std::map<string, double> let; }; // let = 말을 전해도 된다고 허락한 주소
  vector<Relay> relays;
  Addr stun;
  string stunId;
  int stunTries = 0;
  double stunAt = 0;
  vector<string> given; // 이미 알린 내 주소

  struct Pair { int path; Addr to; uint64_t rank; string id; int tries = 0; double sentAt = 0; bool good = false, dead = false, named = false, asked = false; };
  vector<Pair> pairs;
  struct Place { Addr a; u32 prio; };
  vector<Place> places;
  int best = -1;

  ~Link() { shut(); }
  void shut() { for (SOCKET *s : {&s4, &s6}) if (*s != INVALID_SOCKET) closesocket(*s), *s = INVALID_SOCKET; }
  void begin(), offer(const char *type), remote(const string &type, const string &sdp), candidate(const string &line), place(const Addr &a, u32 prio);
  void gather(), give(const char *kind, const Addr &a, u32 pref), relay(size_t i), permit(Relay &r, const Addr &a);
  void raw(int path, const Addr &to, string_view s), read(SOCKET s, int path), arrive(int path, const Addr &from, string_view s), hear(int path, const Addr &from, const Heard &h);
  void check(Pair &p), choose(int i), tick(double now), say(const string &st), lock(), end(bool polite);
  Pair *pairOf(int path, const Addr &a) { for (Pair &p : pairs) if (p.path == path && p.to == a) return &p; return nullptr; }
  void event(function<void(Real &)> f);
  bool busy() const { return best < 0 || over || !sctp.idle() || !sctp.up; }
};
struct Real : Rtc, std::enable_shared_from_this<Real> {
  std::shared_ptr<Link> link = std::make_shared<Link>();
  bool shut = false;
  ~Real() override { Real::close(); }
  void remote(const string &type, const string &sdp) override { speak([l = link, type, sdp] { if (!l->ended) l->remote(type, sdp); }); }
  void add(const Json &c) override { if (const string &t = c["candidate"].str; !t.empty() && t.size() < 1000) speak([l = link, t] { if (!l->ended) l->candidate(t); }); }
  void send(const string &s) override { speak([l = link, s] { if (!l->ended && !l->over) l->sctp.send(s); }); }
  void close() override { if (!shut) shut = true, speak([l = link] { l->end(true); }); }
};
void Link::event(function<void(Real &)> f) { Jobs::fromAfar([w = owner, f = std::move(f)] { if (const auto r = w.lock(); r && !r->shut) f(*r); }); }

// ------------------------------------------------ 시작과 끝
static string word(int n) { string o; const string b = luck((size_t)n); for (const char c : b) o += "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"[c & 63]; return o; }
static SOCKET open(int family) {
  const SOCKET s = socket(family, SOCK_DGRAM, IPPROTO_UDP);
  if (s == INVALID_SOCKET) return s;
  Addr a;
  a.s.ss_family = (ADDRESS_FAMILY)family;
  if (family == AF_INET && helpers.only) ((sockaddr_in *)&a.s)->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  DWORD yes = 1, no = 0, n;
  int room = 512 << 10;
  if (family == AF_INET6) setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, (char *)&yes, sizeof yes);
  setsockopt(s, SOL_SOCKET, SO_RCVBUF, (char *)&room, sizeof room);
  WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &no, sizeof no, nullptr, 0, &n, nullptr, nullptr); // 닿지 않은 곳이 있다고 소켓이 멈추지 않게 (SIO_UDP_CONNRESET)
  u_long loose = 1;
  ioctlsocket(s, FIONBIO, &loose);
  if (bind(s, (sockaddr *)&a.s, a.size())) { closesocket(s); return INVALID_SOCKET; }
  return s;
}
void Link::begin() {
  ufrag = word(8), pwd = word(24), born = nowMs(), dice(&tie, 8);
  s4 = open(AF_INET), s6 = helpers.only ? INVALID_SOCKET : open(AF_INET6);
  dtls.out = [this](string_view s) { if (best >= 0) raw(pairs[(size_t)best].path, pairs[(size_t)best].to, s); };
  dtls.got = [this](string_view s) { sctp.feed(s); };
  dtls.ready = [this] { sctp.start(caller ? label : "", !dtls.server); };
  sctp.out = [this](string s) { dtls.send(s); };
  sctp.opened = [this] { event([](Real &r) { if (r.opened) r.opened(); }); };
  sctp.closed = [this] { if (!over) event([](Real &r) { if (r.closed) r.closed(); }); };
  sctp.got = [this](string s) { event([s = std::move(s)](Real &r) { if (r.data) r.data(s); }); };
  if (paper().print.empty() || s4 == INVALID_SOCKET) return say("failed");
  if (caller) offer("offer"), gather();
}
void Link::offer(const char *type) {
  uint64_t id;
  dice(&id, 8);
  const string sdp = cat("v=0\r\no=- ", id >> 2, " 2 IN IP4 127.0.0.1\r\ns=-\r\nt=0 0\r\na=group:BUNDLE ", mid, "\r\na=msid-semantic: WMS\r\nm=application 9 UDP/DTLS/SCTP webrtc-datachannel\r\nc=IN IP4 0.0.0.0\r\na=ice-ufrag:", ufrag, "\r\na=ice-pwd:", pwd, "\r\na=ice-options:trickle\r\na=fingerprint:sha-256 ", paper().print, "\r\na=setup:", caller ? "actpass" : dtls.server ? "passive" : "active", "\r\na=mid:", mid, "\r\na=sctp-port:5000\r\na=max-message-size:262144\r\n");
  event([type = string(type), sdp](Real &r) { if (r.local) r.local(type, sdp); });
}
void Link::remote(const string &type, const string &sdp) {
  if (answered || type != (caller ? "answer" : "offer") || sdp.size() > 100000) return;
  answered = true;
  string setup;
  vector<string> cands;
  for (size_t at = 0; at < sdp.size();) {
    size_t e = sdp.find('\n', at);
    if (e == string::npos) e = sdp.size();
    string l = sdp.substr(at, e - at);
    at = e + 1;
    if (!l.empty() && l.back() == '\r') l.pop_back();
    const auto is = [&](string_view k, string &v) { if (l.starts_with(k)) v = l.substr(k.size()); };
    is("a=ice-ufrag:", theirUfrag), is("a=ice-pwd:", theirPwd), is("a=setup:", setup), is("a=mid:", mid), is("a=fingerprint:sha-256 ", theirPrint);
    if (l.starts_with("a=candidate:")) cands.push_back(l.substr(2));
  }
  for (char &c : theirPrint) c = (char)toupper(c);
  if (theirUfrag.empty() || theirPwd.size() < 22 || theirPwd.size() > 256 || theirUfrag.size() > 256 || theirPrint.size() != 95 || mid.size() > 32) return say("failed");
  for (const char c : mid) if (!isalnum((u8)c) && !strchr("-_.+/", c)) return say("failed");
  dtls.want = theirPrint, dtls.server = caller ? setup != "passive" : setup == "active", say("checking"), firstAt = nowMs(); // 걸린 쪽이 먼저 잠근다
  if (!caller) offer("answer"), gather();
  for (const string &c : cands) candidate(c);
}
void Link::say(const string &st) {
  if (state == st || state == "closed" || (state == "failed" && st != "closed")) return;
  state = st, event([st](Real &r) { if (r.ice) r.ice(st); });
}
void Link::end(bool polite) {
  if (ended || over) return;
  over = nowMs() + (polite && sctp.up ? 300 : 0); // 못 보낸 말이 갈 틈을 준다
}

// ------------------------------------------------ 내 주소 모으기
void Link::give(const char *kind, const Addr &a, u32 pref) {
  const string key = cat(kind, a.text(), a.port());
  if (std::find(given.begin(), given.end(), key) != given.end() || given.size() > 20) return;
  given.push_back(key);
  const bool host = !strcmp(kind, "host");
  const u32 prio = pref << 24 | (65535 - (u32)given.size() * 256 - (a.v6() ? 0 : 0)) << 8 | 255;
  const string line = cat("candidate:", crc32(key), " 1 udp ", prio, " ", a.text(), " ", a.port(), " typ ", kind, host ? "" : a.v6() ? " raddr :: rport 0" : " raddr 0.0.0.0 rport 0", " generation 0 ufrag ", ufrag);
  event([line, mid = mid, u = ufrag](Real &r) {
    Json j = Json::object();
    j.set("candidate", line), j.set("sdpMid", mid), j.set("sdpMLineIndex", 0), j.set("usernameFragment", u);
    if (r.candidate) r.candidate(j);
  });
}
void Link::gather() {
  const auto portOf = [](SOCKET s) { Addr a; int n = sizeof a.s; getsockname(s, (sockaddr *)&a.s, &n); return a.port(); };
  const u16 p4 = portOf(s4), p6 = s6 == INVALID_SOCKET ? 0 : portOf(s6);
  if (helpers.only) give("host", *Addr::read("127.0.0.1", p4), 126);
  else {
    vector<u8> b(32 << 10);
    ULONG n = (ULONG)b.size();
    const ULONG how = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_GATEWAYS;
    ULONG bad = GetAdaptersAddresses(AF_UNSPEC, how, nullptr, (IP_ADAPTER_ADDRESSES *)b.data(), &n);
    if (bad == ERROR_BUFFER_OVERFLOW) b.resize(n), bad = GetAdaptersAddresses(AF_UNSPEC, how, nullptr, (IP_ADAPTER_ADDRESSES *)b.data(), &n);
    for (const bool gate : {true, false}) if (!bad) for (auto *q = (IP_ADAPTER_ADDRESSES *)b.data(); q; q = q->Next) { // 인터넷으로 나가는 것부터
      if (q->OperStatus != IfOperStatusUp || q->IfType == IF_TYPE_SOFTWARE_LOOPBACK || !!q->FirstGatewayAddress != gate) continue;
      for (auto *u = q->FirstUnicastAddress; u; u = u->Next) {
        Addr a;
        if (u->DadState != IpDadStatePreferred || u->Address.iSockaddrLength > (int)sizeof a.s) continue;
        memcpy(&a.s, u->Address.lpSockaddr, (size_t)u->Address.iSockaddrLength);
        const u8 *r = a.raw();
        if (a.v6()) { if (!p6 || (r[0] & 0xe0) != 0x20 || u->SuffixOrigin != IpSuffixOriginRandom) continue; ((sockaddr_in6 *)&a.s)->sin6_port = htons(p6); } // 밖에서 쓰는 임시 주소만
        else { if (r[0] == 169 && r[1] == 254) continue; ((sockaddr_in *)&a.s)->sin_port = htons(p4); }
        give("host", a, 126);
      }
    }
  }
  const std::weak_ptr<Link> w = weak_from_this();
  if (!helpers.stun.empty()) { const auto [h, p] = hostPort(helpers.stun); resolve(h, p, [w](const Addr &a) { if (const auto l = w.lock(); l && !l->ended) l->stun = a, l->stunId = luck(12), l->stunTries = 1, l->stunAt = nowMs(), l->raw(0, a, Stun(BIND, l->stunId).sign("")); }); }
  for (const string &t : helpers.turn) { const auto [h, p] = hostPort(t); resolve(h, p, [w](const Addr &a) { if (const auto l = w.lock(); l && !l->ended && l->relays.size() < 4) { Relay r; r.at = a; l->relays.push_back(r), l->relay(l->relays.size() - 1); } }); }
}
/** 중계 서버에 자리를 얻는다 (첫 물음에 서버가 준 말로 서명해 다시 묻는다) */
void Link::relay(size_t i) {
  Relay &r = relays[i];
  r.id = luck(12), r.sentAt = nowMs();
  Stun s(r.up ? REFRESH : ALLOCATE, r.id);
  if (!r.up) s.num(TRANSPORT, 17u << 24, 4);
  if (r.up) s.num(LIFETIME, 600, 4);
  if (!r.realm.empty()) s.add(USERNAME, helpers.user).add(REALM, r.realm).add(NONCE, r.nonce);
  raw(0, r.at, s.sign(r.key));
}
void Link::permit(Relay &r, const Addr &a) {
  if (!r.up || a.v6()) return;
  r.let[a.bytes()] = nowMs();
  Stun s(PERMIT, luck(12));
  const auto b = Addr::of(a.bytes(), 9);
  s.addr(XOR_PEER, *b).add(USERNAME, helpers.user).add(REALM, r.realm).add(NONCE, r.nonce), raw(0, r.at, s.sign(r.key));
}

// ------------------------------------------------ 상대의 주소와 짝 짓기
void Link::candidate(const string &line) {
  char ip[128], kind[16], proto[16];
  int comp = 0, port = 0;
  unsigned prio = 0;
  if (sscanf(line.c_str(), "candidate:%*s %d %15s %u %127s %d typ %15s", &comp, proto, &prio, ip, &port, kind) != 6 || comp != 1 || _stricmp(proto, "udp")) return;
  const string host = ip;
  if (const auto a = Addr::read(host, port)) place(*a, prio);
  else if (host.ends_with(".local") && host.size() < 64) resolve(host, port, [w = weak_from_this(), prio](const Addr &a) { if (const auto l = w.lock(); l && !l->ended) l->place(a, prio); }); // 크롬은 집 안의 주소를 이름으로 감춘다
}
static bool open(const Addr &a) { const u8 *r = a.raw(); return a.v6() ? r[0] != 0xff && !(r[0] == 0 && r[1] == 0) : r[0] < 224 && r[0] != 0 && (r[0] != 127 || helpers.only); }
void Link::place(const Addr &a, u32 prio) {
  if (!open(a) || places.size() >= 24) return;
  for (const Place &p : places) if (p.a == a) return;
  places.push_back({a, prio});
  const auto add = [&](int path, u32 mine) { // 짝의 순위 (RFC 8445). 거는 쪽의 것이 G
    if (pairOf(path, a) || pairs.size() >= 80) return;
    const uint64_t g = caller ? mine : prio, d = caller ? prio : mine;
    pairs.push_back({path, a, std::min(g, d) << 32 | std::max(g, d) * 2 | (g > d)});
  };
  if (a.v6()) { if (s6 != INVALID_SOCKET) add(1, 126u << 24 | 0xffffff); return; }
  add(0, 126u << 24 | 0xf000ff);
  for (size_t i = 0; i < relays.size(); i++) if (relays[i].up) permit(relays[i], a), add(2 + (int)i, 0xffff00u - (u32)i * 256);
}
void Link::check(Pair &p) {
  p.id = luck(12), p.sentAt = nowMs(), p.tries++;
  Stun s(BIND, p.id);
  s.add(USERNAME, theirUfrag + ":" + ufrag).num(PRIORITY, 110u << 24 | 0xffffff, 4).num(caller ? CONTROLLING : CONTROLLED, tie, 8);
  if (caller && best >= 0 && &p == &pairs[(size_t)best]) s.add(USE, ""), p.asked = true; // 이 길로 하자
  raw(p.path, p.to, s.sign(theirPwd));
}
void Link::choose(int i) {
  if (best == i) return;
  best = i, heardAt = nowMs();
  if (caller) check(pairs[(size_t)i]);
  say("connected"), lock();
}
void Link::lock() { if (!locked) locked = true, dtls.start(dtls.server); }

// ------------------------------------------------ 주고받기
void Link::raw(int path, const Addr &to, string_view s) {
  if (path >= 2) {
    if ((size_t)path - 2 >= relays.size()) return;
    Relay &r = relays[(size_t)path - 2];
    Stun b(SEND_IND, luck(12));
    b.addr(XOR_PEER, to).add(DATA_ATTR, s);
    return raw(0, r.at, b.sign("", false));
  }
  if (lossy > 0) { u32 q; dice(&q, 4); if (q / 4294967296.0 < lossy) return; }
  string broken;
  if (twisty > 0 && !s.empty()) { u32 q[3]; dice(q, 12); if (q[0] / 4294967296.0 < twisty) broken = s, broken[q[1] % (q[1] & 1 ? s.size() : std::min<size_t>(s.size(), 24))] = (char)q[2], broken.resize(q[2] % 5 ? s.size() : q[1] % s.size() + 1), s = broken; }
  const SOCKET k = path ? s6 : s4;
  if (k != INVALID_SOCKET) sendto(k, s.data(), (int)s.size(), 0, (const sockaddr *)&to.s, to.size());
}
void Link::read(SOCKET s, int path) {
  static thread_local char b[65536];
  for (int i = 0; i < 256 && !ended; i++) {
    Addr from;
    int n = sizeof from.s;
    const int got = recvfrom(s, b, sizeof b, 0, (sockaddr *)&from.s, &n);
    if (got < 0) { if (WSAGetLastError() == WSAEWOULDBLOCK) return; continue; }
    if (got) arrive(path, from, string_view(b, (size_t)got));
  }
}
void Link::arrive(int path, const Addr &from, string_view s) {
  if ((u8)s[0] <= 3) { if (const auto h = Heard::read(s)) hear(path, from, *h); return; }
  if ((u8)s[0] < 20 || (u8)s[0] > 63) return;
  const Pair *p = pairOf(path, from);
  if (!p || !(p->good || p->named)) return; // 길을 확인한 곳에서 온 것만 듣는다
  heardAt = nowMs();
  if (best < 0) choose((int)(p - pairs.data()));
  if (locked) dtls.feed(s);
}
void Link::hear(int path, const Addr &from, const Heard &h) {
  if (path == 0) {
    for (size_t i = 0; i < relays.size(); i++) if (relays[i].at == from) { // 중계 서버의 말
      Relay &r = relays[i];
      if (h.type == DATA_IND) { if (const auto a = h.addr(XOR_PEER)) if (const string_view d = h.get(DATA_ATTR); !d.empty()) arrive(2 + (int)i, *a, d); return; }
      if (h.id != r.id) return;
      if (h.type == ((r.up ? REFRESH : ALLOCATE) | NO_)) {
        if ((h.error() == 401 || h.error() == 438) && r.step < 3) { // 서명하는 데 쓸 말을 받았다
          r.step++, r.realm = h.get(REALM).empty() ? r.realm : string(h.get(REALM)), r.nonce = h.get(NONCE), r.key = md5(helpers.user + ":" + r.realm + ":" + helpers.pass), r.tries = 0, relay(i);
        } else if (h.error() == 300) r.tries = 99; else if (!r.up) r.tries = 99;
        return;
      }
      if (r.key.empty() || !h.by(r.key)) return;
      if (h.type == (REFRESH | OK_)) { r.id.clear(), r.step = 0, r.tries = 0; return; }
      if (h.type != (ALLOCATE | OK_)) return;
      const auto a = h.addr(XOR_RELAYED);
      if (!a || r.up) return;
      r.up = true, r.mine = *a, r.id.clear(), r.step = 0, r.freshAt = nowMs(), give("relay", *a, 0);
      if (const auto m = h.addr(XOR_MAPPED)) give("srflx", *m, 100);
      const auto l = places;
      places.clear();
      for (const Place &p : l) place(p.a, p.prio); // 이미 아는 상대의 주소와도 짝을 짓는다
      return;
    }
    if (from == stun && h.id == stunId) { stunId.clear(); if (const auto a = h.addr(XOR_MAPPED)) give("srflx", *a, 100); return; }
  }
  if (h.type == BIND) { // 상대가 길을 확인한다
    const string_view user = h.get(USERNAME);
    if (!h.by(pwd) || !user.starts_with(ufrag + ":")) return;
    raw(path, from, Stun(BIND | OK_, h.id).addr(XOR_MAPPED, from).sign(pwd));
    if (theirPwd.empty()) return;
    Pair *p = pairOf(path, from);
    if (!p) { // 모르던 곳에서 왔다
      if (pairs.size() >= 80 || !open(from)) return;
      const string_view q = h.get(PRIORITY);
      const u32 prio = q.size() == 4 ? Reader(q).num(4) : 1;
      if (path == 1 || path >= 2) { const uint64_t mine = path == 1 ? 126u << 24 | 0xffffff : 0xffff00u, g = caller ? mine : prio, d = caller ? prio : mine; pairs.push_back({path, from, std::min(g, d) << 32 | std::max(g, d) * 2 | (g > d)}); }
      else place(from, prio);
      if (!(p = pairOf(path, from))) return;
    }
    if (p == (best >= 0 ? &pairs[(size_t)best] : nullptr)) heardAt = nowMs();
    p->dead = false;
    const bool use = h.has.contains(USE);
    if (use) p->named = true;
    if (!p->good) { if (nowMs() - p->sentAt > 100 || !p->sentAt) p->tries = std::min(p->tries, 2), check(*p); } // 온 길로 바로 되묻는다
    else if (use && !caller) choose((int)(p - pairs.data()));
    return;
  }
  if (h.type == (BIND | OK_)) for (Pair &p : pairs) if (p.id == h.id && p.path == path) {
    if (!(p.to == from) || !h.by(theirPwd)) return;
    const int i = (int)(&p - pairs.data());
    p.id.clear(), p.tries = 0, p.good = true;
    if (i == best) { heardAt = nowMs(), say("connected"); return; }
    if (caller) { if (best < 0 || (p.rank > pairs[(size_t)best].rank && nowMs() - firstAt < 5000)) choose(i); }
    else if (p.named && (best < 0 || p.rank > pairs[(size_t)best].rank)) choose(i);
    return;
  }
}

// ------------------------------------------------ 시계
void Link::tick(double now) {
  if (over) {
    if (now < over && !sctp.idle() && !sctp.dead && best >= 0) { sctp.tick(now); return; }
    sctp.abort(), dtls.bye();
    for (Relay &r : relays) if (r.up) raw(0, r.at, Stun(REFRESH, luck(12)).num(LIFETIME, 0, 4).add(USERNAME, helpers.user).add(REALM, r.realm).add(NONCE, r.nonce).sign(r.key)); // 자리를 돌려준다
    ended = true;
    return;
  }
  if (state == "failed") return;
  if (!stunId.empty() && now - stunAt > 400 * stunTries && stunTries < 7) stunTries++, stunAt = now, raw(0, stun, Stun(BIND, stunId).sign(""));
  for (size_t i = 0; i < relays.size(); i++) {
    Relay &r = relays[i];
    if (!r.id.empty() && now - r.sentAt > 400 * (r.tries + 1) && r.tries < 7) { r.tries++; relay(i); }
    if (r.up && now - r.freshAt > 240000) r.freshAt = now, r.tries = 0, relay(i);
    if (r.up && best >= 2 + (int)i - 2) for (auto &[ip, at] : r.let) if (now - at > 200000) if (const auto a = Addr::of(ip, 9)) permit(r, *a);
  }
  if (!theirPwd.empty() && now - checkAt >= 20) { // 길 하나씩 두드려 본다. 순위가 높은 것부터
    Pair *next = nullptr;
    for (Pair &p : pairs) {
      if (p.good || p.dead) continue;
      if (p.id.empty() ? false : now - p.sentAt < std::min(250.0 * (1 << std::min(p.tries, 4)), 2000.0)) continue;
      if (p.tries >= 9) { p.dead = true; continue; }
      if (best >= 0 && (p.rank < pairs[(size_t)best].rank || now - firstAt > 8000)) continue; // 더 나은 길만 더 찾는다
      if (!next || p.tries < next->tries || (p.tries == next->tries && p.rank > next->rank)) next = &p;
    }
    if (next) checkAt = now, check(*next);
  }
  if (best >= 0) {
    Pair &p = pairs[(size_t)best];
    if (now - askedAt > (caller && !p.asked ? 100 : now - heardAt > 2500 ? 500 : 2000)) askedAt = now, check(p); // 살아 있는지 묻는다
    if (now - heardAt > 5000) say("disconnected");
    if (now - heardAt > 15000) say("failed");
  } else if (firstAt && now - firstAt > 20000) say("failed");
  if (locked) dtls.tick(now), sctp.tick(now);
  if (dtls.dead && !sctp.dead) { sctp.dead = true; if (sctp.up) sctp.up = false, sctp.closed(); else say("failed"); } // 상대가 닫았거나 다른 사람이다
}

// ------------------------------------------------ 통신 가닥
void Hub::post(function<void()> f) {
  const std::lock_guard<std::mutex> l(gate);
  if (stop) return;
  if (!on) {
    WSADATA d;
    WSAStartup(MAKEWORD(2, 2), &d);
    bell = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    door = *Addr::read("127.0.0.1", 1), ((sockaddr_in *)&door.s)->sin_port = 0;
    int n = sizeof door.s;
    u_long loose = 1;
    ::bind(bell, (sockaddr *)&door.s, door.size()), getsockname(bell, (sockaddr *)&door.s, &n), ioctlsocket(bell, FIONBIO, &loose);
    on = true, body = std::thread([this] { run(); });
  }
  todo.push_back(std::move(f));
  if (todo.size() == 1) sendto(bell, "!", 1, 0, (sockaddr *)&door.s, door.size());
}
void Hub::run() {
  vector<WSAPOLLFD> f;
  for (;;) {
    vector<function<void()>> now;
    bool last;
    { const std::lock_guard<std::mutex> l(gate); now.swap(todo), last = stop; }
    for (const auto &q : now) q();
    const double t = nowMs();
    bool busy = false;
    for (size_t i = 0; i < links.size(); i++) { const auto l = links[i]; if (last && !l->over) l->end(true); l->tick(t), busy |= l->busy(); }
    std::erase_if(links, [](const auto &l) { return l->ended; });
    if (last && links.empty()) return;
    f.assign(1, {bell, POLLRDNORM, 0});
    for (const auto &l : links) for (const SOCKET s : {l->s4, l->s6}) if (s != INVALID_SOCKET) f.push_back({s, POLLRDNORM, 0});
    if (WSAPoll(f.data(), (ULONG)f.size(), links.empty() ? -1 : busy ? 10 : 100) <= 0) continue;
    if (f[0].revents) { char b[16]; while (recv(bell, b, sizeof b, 0) > 0) {} }
    for (size_t i = 1; i < f.size(); i++) if (f[i].revents) { const auto all = links; for (const auto &l : all) if (!l->ended && (l->s4 == f[i].fd || l->s6 == f[i].fd)) l->read(f[i].fd, l->s6 == f[i].fd); }
  }
}
static std::shared_ptr<Rtc> real(const string &label) {
  const auto r = std::make_shared<Real>();
  r->link->owner = r, r->link->label = label, r->link->caller = !label.empty();
  speak([l = r->link] { hub().links.push_back(l), l->begin(); });
  return r;
}
std::shared_ptr<Rtc> (*rtc)(const string &) = real;
void rtcClose() {
  Hub &h = hub();
  { const std::lock_guard<std::mutex> l(h.gate); if (!h.on || h.stop) return; h.stop = true, sendto(h.bell, "!", 1, 0, (sockaddr *)&h.door.s, h.door.size()); }
  h.body.join();
}
} // namespace Net
