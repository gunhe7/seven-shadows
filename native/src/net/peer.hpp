// 이름표로 서로를 찾아 직접 잇는 연결. 웹 게임이 쓰는 PeerJS 1.5.5 와 말이 통한다 (같은 이름표 서버, 같은 차례)
#pragma once
#include "net.hpp"
#include "web.hpp"

namespace Net {
/** 소식 하나를 여러 곳에서 듣는다 */
template <class... A> struct Signal {
  std::shared_ptr<vector<std::pair<int, function<void(A...)>>>> list = std::make_shared<vector<std::pair<int, function<void(A...)>>>>();
  int last = 0;
  int on(function<void(A...)> f) { list->push_back({++last, std::move(f)}); return last; }
  void off(int id) { std::erase_if(*list, [id](const auto &q) { return q.first == id; }); }
  void clear() { list->clear(); }
  void operator()(A... a) const { const auto now = *list; for (const auto &[id, f] : now) f(a...); }
};

/** 두 컴퓨터를 직접 잇는 줄 하나 (WebRTC). 소식은 모두 게임의 가닥에서 듣는다 */
struct Rtc {
  function<void(const string &type, const string &sdp)> local;
  function<void(const Json &)> candidate;
  function<void(const string &)> ice;
  function<void()> opened, closed;
  function<void(const string &)> data;
  virtual ~Rtc() = default;
  virtual void remote(const string &type, const string &sdp) = 0;
  virtual void add(const Json &candidate) = 0;
  virtual void send(const string &s) = 0;
  virtual void close() = 0;
};
/** label 이 있으면 내가 거는 쪽 */
extern std::shared_ptr<Rtc> (*rtc)(const string &label); // 시험할 때는 다른 줄로 바꿔 끼운다
void rtcClose(); // 게임이 끝난다

struct Peer;
struct Conn : std::enable_shared_from_this<Conn> {
  string peer, id; // peer = 상대의 이름
  bool open = false;
  Signal<const string &> data; // JSON 글 그대로
  Signal<> opened, closed;
  Signal<const Fail &> error;
  Signal<const string &> ice;
  void send(const string &json), close();
private:
  friend struct Peer;
  std::weak_ptr<Peer> home;
  std::shared_ptr<Rtc> line;
  bool ended = false;
  void begin(const std::shared_ptr<Peer> &p, const string &label);
};
using ConnP = std::shared_ptr<Conn>;

struct Peer : std::enable_shared_from_this<Peer> {
  string id;
  bool open = false, disconnected = false, destroyed = false;
  Signal<> opened, dropped;
  Signal<const ConnP &> connection;
  Signal<const Fail &> error;
  /** 이름이 비어 있으면 서버가 지어 준다 */
  static std::shared_ptr<Peer> make(const string &id = "");
  ConnP connect(const string &peer);
  void disconnect(), reconnect(), destroy();
private:
  friend struct Conn;
  string token, last; // last = 서버가 한 번이라도 받아 준 이름
  std::shared_ptr<Web::Socket> socket;
  int beat = 0;
  vector<ConnP> conns;
  std::unordered_map<string, vector<Json>> early; // 연결보다 먼저 온 말
  void start(const string &id), hear(const Json &m), post(const char *type, Json payload, const string &to), abort(const Fail &e), unplug();
  ConnP find(const string &peer, const string &conn) const;
};
using PeerP = std::shared_ptr<Peer>;
/** 이름을 완전히 내놓는다. 다시 잇는 처리를 먼저 떼지 않으면 그 이름으로 되살아난다 */
void quit(const PeerP &p);

struct Server { string http, ws; };
extern std::optional<Server> names; // 이름표 서버. 없으면 온라인을 쓰지 않는다
extern const string PREFIX;
} // namespace Net
