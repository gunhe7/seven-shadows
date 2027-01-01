// 바깥과 주고받기: fetch, 저장(localStorage), 해시와 무작위, 서로 잇는 줄(Peer)
#include "host.hpp"
#include "store.hpp"
#include "../net/peer.hpp"
#include "../net/web.hpp"
#include "../ui/draw.hpp"
#include <bcrypt.h>
#include <deque>

namespace Jobs {
void (*wake)() = nullptr;
void soon(std::function<void()> f) { Web::post(std::move(f)); }
void fromAfar(std::function<void()> f) { Web::post(std::move(f)); }
void drain() {}
} // namespace Jobs
double dice() { u32 v; Web::luck(&v, 4); return v / 4294967296.0; }

namespace Web {
const Pack *pack = nullptr;
bool sealed = false;
unsigned short stand = 0;
static const string HOME = "https://shadows.game/", SITE = "https://gunhe7.github.io/seven-shadows/";
static string nameOf(const string &url) { string s = url.substr(0, url.find_first_of("?#")); const size_t a = s.rfind('/'); return a == s.npos ? s : s.substr(a + 1); }
static bool mine(const string &url) { return url.starts_with(HOME) || url.find("://") == url.npos; }
bool assetOf(const string &url, string &out) {
  const string n = nameOf(url);
  if (n.ends_with(".wasm")) return out = n, true; // 이름만 건넨다 (gl.cpp 의 staged)
  if (pack->has("file/" + n)) { const auto d = pack->get("file/" + n); out.assign((const char *)d.data(), d.size()); return true; }
  return pack->has("img/" + n);
}
V fileBlob(const string &name, string body);

// ------------------------------------------------ 저장. data\save.json 한 파일에 적는다
namespace Store {
static std::unordered_map<string, string> all;
static std::wstring path;
static bool dirty = false;
void open(const std::wstring &to) {
  path = to;
  auto d = readFile(to);
  if (d.empty()) d = readFile(to + L".old");
  const Json j = Json::parse({(const char *)d.data(), d.size()});
  for (const auto &[k, v] : j.obj) if (v.kind == Json::Str) all[k] = v.str;
}
/** 적다가 컴퓨터가 꺼져도 앞의 것이 남게, 옆에 다 적은 다음 바꿔 놓는다 */
void save() {
  if (!dirty || path.empty()) return;
  dirty = false;
  Json j = Json::object();
  vector<string> keys;
  for (const auto &[k, v] : all) keys.push_back(k);
  std::sort(keys.begin(), keys.end());
  for (const string &k : keys) j.obj.emplace_back(k, Json(all[k]));
  const string s = j.dump();
  const std::wstring tmp = path + L".new";
  FILE *f = _wfopen(tmp.c_str(), L"wb");
  if (!f) return;
  const bool ok = fwrite(s.data(), 1, s.size(), f) == s.size();
  if (fclose(f) != 0 || !ok) return;
  CopyFileW(path.c_str(), (path + L".old").c_str(), FALSE), MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
const string *get(const string &k) { const auto i = all.find(k); return i == all.end() ? nullptr : &i->second; }
static void stale() { if (!dirty) dirty = true, Ui::after(300, save); }
void set(const string &k, const string &v) { if (auto &q = all[k]; q != v) q = v, stale(); }
void drop(const string &k) { if (all.erase(k)) stale(); }
} // namespace Store

namespace {
struct Shelf final : Host { // localStorage
  bool can(Atom k) override { return k == A_getItem || k == A_setItem || k == A_removeItem || k == A_clear; }
  V call(Atom k, const A &a) override {
    const string n = str(a[0]);
    if (k == A_getItem) { const string *s = Store::get(n); return s ? V(*s) : V(nullptr); }
    if (k == A_setItem) return Store::set(n, str(a[1])), V();
    if (k == A_removeItem) return Store::drop(n), V();
    return Host::call(k, a);
  }
};

// ------------------------------------------------ fetch
struct Sign final : Host { // AbortSignal
  bool aborted = false;
  vector<std::function<void()>> on;
  V get(Atom k) override { return k == A_aborted ? V(aborted) : Host::get(k); }
};
struct Answer final : Host { // Response 와 그 몸(stream)
  int status = 200;
  string body, file;
  bool bare = false; // 이름뿐인 것 (그림)
  const char *name() const override { return "Response"; }
  V get(Atom k) override { switch (k) { case A_ok: return status >= 200 && status < 300; case A_status: return status; case A_body: return V(static_cast<Cell *>(this)); default: return Host::get(k); } }
  bool can(Atom k) override { switch (k) { case A_json: case A_text: case A_arrayBuffer: case A_blob: case A_pipeThrough: return true; default: return false; } }
  V call(Atom k, const A &a) override {
    V out;
    switch (k) {
      case A_text: return resolved(V(body));
      case A_arrayBuffer: return resolved(bytesOf(body.data(), body.size()));
      case A_blob: return resolved(fileBlob(file, body));
      case A_pipeThrough: return V(static_cast<Cell *>(this)); // 묶은 것은 꾸러미를 만들 때 이미 풀었다 (pack.mjs)
      case A_json: { Promise *p = promised(out); try { settle(p, jsonParse(body)); } catch (const Throw &e) { reject(p, e.v); } return out; }
      default: return Host::call(k, a);
    }
  }
};
Answer *answer(int status, string body, string file = "") { Answer *r = cell<Answer>(); r->status = status, r->body = std::move(body), r->file = std::move(file); return r; }
Later<void> ask(string url, std::optional<string> body, vector<std::pair<string, string>> heads, Keep done) {
  int status = 0;
  string got;
  try { Reply r = co_await Web::fetch(url, std::move(body), std::move(heads), 30000); status = r.status, got = std::move(r.body); } catch (const Fail &) { /* 아래에서 알린다 */ }
  Promise *p = static_cast<Promise *>(done.get().c());
  if (status) settle(p, V(static_cast<Cell *>(answer(status, std::move(got))))); else reject(p, error(A_TypeError, "Failed to fetch"));
  flush();
}
V fetched(const A &a) {
  string url = str(a[0]);
  V out;
  Promise *p = promised(out);
  if (nameOf(url) == "manifest.webmanifest") url = SITE + "manifest.webmanifest"; // 인터넷에 이어져 있는지 묻는 것
  else if (mine(url)) {
    string body;
    if (assetOf(url, body)) settle(p, V(static_cast<Cell *>(answer(200, std::move(body), nameOf(url))))); else settle(p, V(static_cast<Cell *>(answer(404, ""))));
    return out;
  }
  const V opt = a[1], text = nullish(opt) ? V() : get(opt, A_body), heads = nullish(opt) ? V() : get(opt, A_headers), sign = nullish(opt) ? V() : get(opt, A_signal);
  vector<std::pair<string, string>> h;
  if (heads.is(Kind::obj)) for (const Prop &q : O(heads)->p) if (const string n = str(atomName(q.k)); n != "Content-Type") h.emplace_back(n, str(q.v));
  const Keep done = out;
  if (Sign *s = hostOf<Sign>(sign)) {
    if (s->aborted) { reject(p, error(A_Error, "aborted")); return out; }
    s->on.push_back([done] { reject(static_cast<Promise *>(done.get().c()), error(A_Error, "aborted")); });
  }
  ask(url, nullish(text) ? std::optional<string>() : std::optional<string>(str(text)), std::move(h), done);
  return out;
}

// ------------------------------------------------ 서로 잇는 줄. 이름과 사건은 PeerJS 와 같다
struct Bells { // on, off, once
  struct Bell { string n; V f; bool once; };
  vector<Bell> v;
  void trace(Marker &m) { for (const Bell &b : v) m.v(b.f); }
  bool call(Atom k, const A &a) {
    if (k == A_on || k == A_once) return v.push_back({str(a[0]), a[1], k == A_once}), true;
    if (k == A_off) { const string n = str(a[0]); for (size_t i = 0; i < v.size(); i++) if (v[i].n == n && same(v[i].f, a[1])) { v.erase(v.begin() + i); break; } return true; }
    if (k == A_removeAllListeners) { if (isUndef(a[0])) v.clear(); else { const string n = str(a[0]); std::erase_if(v, [&](const Bell &b) { return b.n == n; }); } return true; }
    return false;
  }
  static bool can(Atom k) { return k == A_on || k == A_once || k == A_off || k == A_removeAllListeners; }
  void ring(const char *n, const A &a = {}) {
    vector<V> list;
    for (size_t i = 0; i < v.size();) if (v[i].n == n) { list.push_back(v[i].f); if (v[i].once) v.erase(v.begin() + i); else i++; } else i++;
    for (const V &f : list) run(n, f, a);
  }
};
V failure(const Fail &e) { const V v = error(A_Error, e.what()); set(v, A_type, V(e.type)); return v; }
struct Wire final : Host { // DataConnection
  Net::ConnP c;
  Bells b;
  std::optional<Keep> hold; // 이어져 있는 동안 살아 있는다
  const char *name() const override { return "DataConnection"; }
  void trace(Marker &m) override { Host::trace(m), b.trace(m); }
  void begin(const Net::ConnP &q) {
    c = q, hold.emplace(V(static_cast<Cell *>(this)));
    c->data.on([this](const string &s) { const Keep me = V(static_cast<Cell *>(this)); V m; try { m = jsonParse(s); } catch (const Throw &) { return; } b.ring("data", {m}); });
    c->opened.on([this] { const Keep me = V(static_cast<Cell *>(this)); b.ring("open"); });
    c->error.on([this](const Fail &e) { const Keep me = V(static_cast<Cell *>(this)); b.ring("error", {failure(e)}); });
    c->ice.on([this](const string &s) { const Keep me = V(static_cast<Cell *>(this)); b.ring("iceStateChanged", {V(s)}); });
    c->closed.on([this] { const Keep me = V(static_cast<Cell *>(this)); b.ring("close"), hold.reset(); });
  }
  V get(Atom k) override { switch (k) { case A_open: return c->open; case A_peer: return V(c->peer); case A_connectionId: return V(c->id); default: return Host::get(k); } }
  bool can(Atom k) override { return Bells::can(k) || k == A_send || k == A_close; }
  V call(Atom k, const A &a) override {
    if (b.call(k, a)) return V(static_cast<Cell *>(this));
    if (k == A_send) return c->send(jsonText(a[0])), V();
    if (k == A_close) { const Keep me = V(static_cast<Cell *>(this)); c->close(), hold.reset(); return V(); }
    return Host::call(k, a);
  }
};
struct Named final : Host { // Peer
  Net::PeerP p;
  Bells b;
  std::optional<Keep> hold;
  const char *name() const override { return "Peer"; }
  void trace(Marker &m) override { Host::trace(m), b.trace(m); }
  void begin(const string &id) {
    hold.emplace(V(static_cast<Cell *>(this))), p = Net::Peer::make(id);
    p->opened.on([this] { const Keep me = V(static_cast<Cell *>(this)); b.ring("open", {V(p->id)}); });
    p->dropped.on([this] { const Keep me = V(static_cast<Cell *>(this)); b.ring("disconnected", {V(p->id)}); });
    p->error.on([this](const Fail &e) { const Keep me = V(static_cast<Cell *>(this)); b.ring("error", {failure(e)}); });
    p->connection.on([this](const Net::ConnP &c) { const Keep me = V(static_cast<Cell *>(this)); b.ring("connection", {wire(c)}); });
  }
  static V wire(const Net::ConnP &c) { if (!c) return V(); Wire *w = cell<Wire>(); w->begin(c); return V(static_cast<Cell *>(w)); }
  V get(Atom k) override { switch (k) { case A_id: return p->id.empty() ? V(nullptr) : V(p->id); case A_open: return p->open; case A_disconnected: return p->disconnected; case A_destroyed: return p->destroyed; default: return Host::get(k); } }
  bool can(Atom k) override { return Bells::can(k) || k == A_connect || k == A_disconnect || k == A_reconnect || k == A_destroy; }
  V call(Atom k, const A &a) override {
    if (b.call(k, a)) return V(static_cast<Cell *>(this));
    const Keep me = V(static_cast<Cell *>(this));
    if (k == A_connect) return wire(p->connect(str(a[0])));
    if (k == A_disconnect) return p->disconnect(), V();
    if (k == A_reconnect) return p->reconnect(), V();
    if (k == A_destroy) return p->destroy(), hold.reset(), V();
    return Host::call(k, a);
  }
};
} // namespace
V responseOf(int status, string body) { return V(static_cast<Cell *>(answer(status, std::move(body)))); }

void openPeer() {
  maker("Peer", [](const A &a) { Named *n = cell<Named>(); n->begin(a[0].is(Kind::str) ? str(a[0]) : ""); return V(static_cast<Cell *>(n)); });
}
void openNet() {
  offer("localStorage", V(static_cast<Cell *>(cell<Shelf>())));
  offer("fetch", fn(fetched));
  maker("AbortController", [](const A &) {
    const V s = V(static_cast<Cell *>(cell<Sign>()));
    return obj({{A_signal, s}, {A_abort, fn([s](const A &) -> V { Sign *q = hostOf<Sign>(s); if (q->aborted) return V(); q->aborted = true; const auto list = std::move(q->on); q->on.clear(); for (const auto &f : list) f(); flush(); return V(); })}});
  });
  maker("Response", [](const A &a) { if (Answer *q = hostOf<Answer>(a[0])) return V(static_cast<Cell *>(q)); return responseOf(200, str(a[0])); });
  maker("DecompressionStream", [](const A &) { return obj({}); });
  maker("Proxy", [](const A &a) { return a[0]; });
  maker("URLSearchParams", [](const A &a) {
    vector<std::pair<string, string>> all;
    string s = nullish(a[0]) ? "" : str(a[0]);
    if (s.starts_with("?")) s.erase(0, 1);
    for (size_t i = 0; i < s.size();) { const size_t e = std::min(s.find('&', i), s.size()), q = s.find('=', i); if (q < e) all.emplace_back(s.substr(i, q - i), s.substr(q + 1, e - q - 1)); i = e + 1; }
    return obj({{A_get, fn([all](const A &a) -> V { const string k = str(a[0]); for (const auto &[n, v] : all) if (n == k) return V(v); return nullptr; })}});
  });
  offer("crypto", obj({
    {A_getRandomValues, fn([](const A &a) -> V { const uint8_t *p; size_t n; if (spanOf(a[0], p, n)) luck((void *)p, n); return a[0]; })},
    {A_randomUUID, fn([](const A &) -> V { return V(uuid()); })},
    {A_subtle, obj({{A_digest, fn([](const A &a) -> V { const uint8_t *p = nullptr; size_t n = 0; uint8_t d[32]{}; spanOf(a[1], p, n), BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)p, (ULONG)n, d, 32); return resolved(bytesOf(d, 32)); })}})},
  }));
}
} // namespace Web
