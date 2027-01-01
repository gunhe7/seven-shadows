// 이름표 서버와의 이야기 (PeerJS 1.5.5 의 Peer, Socket, DataConnection, Negotiator 를 옮긴 것)
#include "web.hpp"
#include "peer.hpp"

namespace Net {
std::optional<Server> names = Server{"https://0.peerjs.com", "wss://0.peerjs.com"};
constexpr size_t MOST = 16300; // 한 덩이의 크기. 이보다 크면 PeerJS 는 보내지 않는다
static string token(int n = 11) {
  vector<u8> b((size_t)n);
  Web::luck(b.data(), b.size());
  string o;
  for (const u8 q : b) o += "0123456789abcdefghijklmnopqrstuvwxyz"[q % 36];
  return o;
}
static Json obj(std::initializer_list<std::pair<const char *, Json>> l) { Json j = Json::object(); for (const auto &[k, v] : l) j.set(k, v); return j; }

// ------------------------------------------------ 연결
void Conn::begin(const PeerP &p, const string &label) {
  home = p, line = rtc(label);
  const std::weak_ptr<Conn> w = weak_from_this();
  const auto to = [w](auto f) { return [w, f](auto &&...a) { if (const auto c = w.lock(); c && !c->ended) f(c, a...); }; };
  line->local = to([label](const ConnP &c, const string &type, const string &sdp) {
    const auto p = c->home.lock();
    if (!p) return;
    Json j = obj({{"sdp", obj({{"type", type}, {"sdp", sdp}})}, {"type", "data"}, {"connectionId", c->id}});
    if (type == "offer") j.set("label", label), j.set("reliable", true), j.set("serialization", "json"), j.set("browser", "chrome");
    p->post(type == "offer" ? "OFFER" : "ANSWER", j, c->peer);
  });
  line->candidate = to([](const ConnP &c, const Json &cand) { if (const auto p = c->home.lock()) p->post("CANDIDATE", obj({{"candidate", cand}, {"type", "data"}, {"connectionId", c->id}}), c->peer); });
  line->ice = to([](const ConnP &c, const string &st) {
    c->ice(st);
    if (st == "failed" || st == "closed") c->error(Fail(st == "failed" ? "negotiation-failed" : "connection-closed")), c->close();
  });
  line->opened = to([](const ConnP &c) { if (!c->open) c->open = true, c->opened(); });
  line->closed = to([](const ConnP &c) { c->close(); });
  line->data = to([](const ConnP &c, const string &s) {
    if (s.size() < 200 && s.find("__peerData") != string::npos && Json::parse(s)["__peerData"]["type"].str == "close") return c->close();
    c->data(s);
  });
}
void Conn::send(const string &s) {
  if (!open || !line) return;
  if (s.size() < MOST) line->send(s); else error(Fail("message-too-big"));
}
void Conn::close() {
  const auto me = shared_from_this();
  if (ended) return;
  ended = true;
  if (const auto p = home.lock()) std::erase(p->conns, me);
  if (line) line->close(), line.reset();
  if (open) open = false, closed();
  Jobs::soon([me] { me->data.clear(), me->opened.clear(), me->closed.clear(), me->error.clear(), me->ice.clear(); }); // 듣던 곳이 서로를 붙잡고 있지 않게
}

// ------------------------------------------------ 이름표
static Later<void> name(PeerP p, function<void(const string &)> ok, function<void()> no) {
  string id;
  try { const Web::Reply r = co_await Web::fetch(cat(names->http, "/peerjs/id?ts=", epoch(), dice(), "&version=1.5.5")); if (r.status == 200) id = r.body; } catch (const Fail &) { /* 아래에서 알린다 */ }
  if (id.empty() || id.size() > 100) no(); else ok(id);
}
PeerP Peer::make(const string &id) {
  const auto p = std::make_shared<Peer>();
  p->token = Net::token();
  if (!names) Jobs::soon([p] { p->abort(Fail("network")); });
  else if (!id.empty()) p->start(id);
  else name(p, [p](const string &got) { if (!p->destroyed) p->start(got); }, [p] { p->abort(Fail("server-error")); });
  return p;
}
void Peer::start(const string &name) {
  id = name, socket = Web::socket(cat(names->ws, "/peerjs?key=peerjs&id=", id, "&token=", token, "&version=1.5.5"));
  const std::weak_ptr<Peer> w = weak_from_this();
  socket->opened = [w] { if (const auto p = w.lock()) Ui::cancel(p->beat), p->beat = Ui::every(5000, [w] { if (const auto q = w.lock(); q && q->socket) q->socket->send("{\"type\":\"HEARTBEAT\"}"); }); };
  socket->text = [w](const string &s) { if (const auto p = w.lock()) p->hear(Json::parse(s)); };
  socket->closed = [w] { if (const auto p = w.lock(); p && !p->disconnected) p->unplug(), p->error(Fail("network")), p->disconnect(); };
}
void Peer::unplug() { Ui::cancel(beat), beat = 0; if (socket) socket->close(), socket.reset(); }
void Peer::post(const char *type, Json payload, const string &to) { if (socket) socket->send(obj({{"type", type}, {"payload", payload}, {"dst", to}}).dump()); }
ConnP Peer::find(const string &peer, const string &conn) const { for (const ConnP &c : conns) if (c->peer == peer && c->id == conn) return c; return nullptr; }
void Peer::hear(const Json &m) {
  const auto me = shared_from_this();
  const string &type = m["type"].str, &src = m["src"].str;
  const Json &load = m["payload"];
  if (type == "OPEN") last = id, open = true, opened();
  else if (type == "ERROR") abort(Fail("server-error", load["msg"].str));
  else if (type == "ID-TAKEN") abort(Fail("unavailable-id"));
  else if (type == "INVALID-KEY") abort(Fail("invalid-key"));
  else if (type == "LEAVE") { const auto list = conns; for (const ConnP &c : list) if (c->peer == src) c->close(); }
  else if (type == "EXPIRE") error(Fail("peer-unavailable", "Could not connect to peer " + src, src));
  else {
    const string &cid = load["connectionId"].str;
    if (cid.empty() || src.empty()) return;
    ConnP c = find(src, cid);
    if (type == "OFFER") {
      if (c) c->close();
      if (load["type"].str != "data" || conns.size() > 200) return;
      c = std::make_shared<Conn>(), c->peer = src, c->id = cid, conns.push_back(c);
      c->begin(me, ""), c->line->remote("offer", load["sdp"]["sdp"].str), connection(c);
      const auto f = early.find(cid);
      const auto list = f == early.end() ? vector<Json>() : std::move(f->second);
      early.erase(cid);
      for (const Json &q : list) hear(q);
    } else if (c && c->line) {
      if (type == "ANSWER") c->line->remote("answer", load["sdp"]["sdp"].str);
      else if (type == "CANDIDATE") c->line->add(load["candidate"]);
    } else if (!c && early.size() < 200 && early[cid].size() < 64) early[cid].push_back(m);
  }
}
ConnP Peer::connect(const string &to) {
  if (disconnected) { error(Fail("disconnected")); return nullptr; }
  const auto c = std::make_shared<Conn>();
  c->peer = to, c->id = "dc_" + Net::token(), conns.push_back(c), c->begin(shared_from_this(), c->id);
  return c;
}
/** 이름표 서버가 한 번이라도 받아 주었으면 끊기만 하고, 아니면 없앤다 */
void Peer::abort(const Fail &e) { const auto me = shared_from_this(); error(e); if (last.empty()) destroy(); else disconnect(); }
void Peer::disconnect() {
  if (disconnected) return;
  const auto me = shared_from_this();
  disconnected = true, open = false, unplug(), dropped();
}
void Peer::reconnect() { if (disconnected && !destroyed && !last.empty()) disconnected = false, start(last); }
void Peer::destroy() {
  if (destroyed) return;
  const auto me = shared_from_this();
  disconnect();
  const auto list = conns;
  for (const ConnP &c : list) c->close();
  conns.clear(), early.clear(), destroyed = true;
  Jobs::soon([me] { me->opened.clear(), me->dropped.clear(), me->connection.clear(), me->error.clear(); });
}
void quit(const PeerP &p) { p->dropped.clear(), p->destroy(); }
} // namespace Net
