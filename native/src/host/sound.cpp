// 게임 코드가 보는 소리: AudioContext 와 그 마디들, 그리고 배경 음악을 트는 Audio
// 마디를 만들고 잇는 일은 여기서 적어 두었다가 한꺼번에 소리의 실로 보낸다 (graph.cpp).
#include "host.hpp"
#include "graph.hpp"
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <thread>

namespace Web {
namespace {
using Graph::Kind;
using Graph::Node;
using Graph::NodeP;
using Graph::Order;
using Graph::Param;

// ------------------------------------------------ 적어 두었다가 보내기
vector<Order> orders;
vector<NodeP> fresh;
int64_t origin = -1;
/** 지금. 한 번 불린 동안에는 멈춰 있다 */
double now() { if (origin < 0) origin = Graph::frame(); return (double)origin / Graph::SR; }
void commit() {
  if (!fresh.empty()) {
    vector<Order> all;
    all.reserve(fresh.size() + orders.size());
    for (NodeP &n : fresh) n->live = true, all.push_back({Order::Fresh, std::move(n)});
    std::move(orders.begin(), orders.end(), std::back_inserter(all));
    fresh.clear(), orders = std::move(all);
  }
  if (!orders.empty()) Graph::send(std::exchange(orders, {}), origin < 0 ? Graph::frame() : origin), Graph::sweepTrash();
  origin = -1;
}

// ------------------------------------------------ 소리의 실과 푸는 실
struct Track { // 배경 음악 하나
  std::shared_ptr<Audio::Song> song;
  std::atomic<float> want{1};
  std::atomic<bool> on{false};
  std::atomic<int> turn{0}; // 몇 번째로 부른 것인지
};
std::mutex gate; // tracks 와 jobs
vector<std::shared_ptr<Track>> tracks;
std::deque<std::function<void()>> jobs;
std::condition_variable bell;
std::atomic<bool> going{true};
std::thread player, maker_;
void fill(float *out, int n) {
  Graph::render(out, n);
  static vector<std::pair<std::shared_ptr<Track>, std::shared_ptr<Audio::Song>>> list;
  if (gate.try_lock()) { list.clear(); for (const auto &t : tracks) if (t->song) list.emplace_back(t, t->song); gate.unlock(); }
  for (const auto &[t, s] : list) s->mix(out, n, t->on ? t->want.load() : 0);
}
void work() {
  Audio::enter();
  for (std::unique_lock<std::mutex> l(gate); going;) {
    if (!jobs.empty()) { const auto f = std::move(jobs.front()); jobs.pop_front(), l.unlock(), f(), l.lock(); continue; }
    vector<std::shared_ptr<Audio::Song>> v;
    for (const auto &t : tracks) if (t->song && (t->on || t->song->busy())) v.push_back(t->song);
    l.unlock();
    for (const auto &s : v) s->feed();
    l.lock();
    if (going && jobs.empty()) v.empty() ? bell.wait(l) : (void)bell.wait_for(l, std::chrono::milliseconds(300));
  }
}
void ask(std::function<void()> f) {
  { std::lock_guard<std::mutex> l(gate); if (f) jobs.push_back(std::move(f)); }
  if (!maker_.joinable()) maker_ = std::thread(work);
  bell.notify_all();
}
void speak() { if (!player.joinable()) player = std::thread([] { Audio::play(fill, [] { return going.load(); }); }); }

// ------------------------------------------------ 담아 둔 소리 (AudioBuffer)
struct Buf final : Host {
  V ch[2];
  size_t len = 0;
  int many = 1;
  std::shared_ptr<const Synth::Clip> clip;
  const char *name() const override { return "AudioBuffer"; }
  void trace(Marker &m) override { Host::trace(m), m.v(ch[0]), m.v(ch[1]); }
  bool can(Atom k) override { return k == A_getChannelData; }
  V get(Atom k) override {
    switch (k) {
      case A_length: return (double)len;
      case A_duration: return (double)len / Graph::SR;
      case A_sampleRate: return Graph::SR;
      case A_numberOfChannels: return many;
      default: return Host::get(k);
    }
  }
  V call(Atom k, const A &a) override {
    if (k != A_getChannelData) return Host::call(k, a);
    V &c = ch[toInt(num(a[0])) ? 1 : 0];
    if (nullish(c)) { Bytes *b = cell<Bytes>(len * 4); if (clip) memcpy(b->p, clip->d[toInt(num(a[0])) ? 1 : 0].data(), len * 4); c = V(static_cast<Cell *>(cell<Typed>(Ty::f32, b, b->p, len))); }
    return c;
  }
  /** 쓰는 순간의 모습으로 굳힌다. 게임은 채운 뒤에 고치지 않는다 */
  std::shared_ptr<const Synth::Clip> take() {
    if (clip) return clip;
    const auto c = std::make_shared<Synth::Clip>();
    for (int i = 0; i < many; i++) { const uint8_t *p = nullptr; size_t n = 0; if (spanOf(ch[i], p, n)) c->d[i].assign((const float *)p, (const float *)p + len); else c->d[i].assign(len, 0); ch[i] = V(); }
    return clip = c;
  }
};

// ------------------------------------------------ 값 (AudioParam)
struct Knob final : Host {
  NodeP n;
  int i;
  Knob(NodeP n, int i) : n(std::move(n)), i(i) {}
  const char *name() const override { return "AudioParam"; }
  Param &p() const { return *n->p[(size_t)i]; }
  bool can(Atom k) override { return k == A_setValueAtTime || k == A_linearRampToValueAtTime || k == A_exponentialRampToValueAtTime || k == A_cancelScheduledValues; }
  V get(Atom k) override { if (k != A_value) return Host::get(k); return n->kind == Kind::Press ? (double)n->set[i] : (double)p().now; }
  void set(Atom k, const V &v) override {
    if (k != A_value) return Host::set(k, v);
    const float x = (float)num(v);
    if (n->kind == Kind::Press) { n->set[i] = x; return; } // 누르개는 쓰기 전에만 맞춘다
    p().now = x;
    if (!n->live && p().ev.empty()) p().base = x; else if (!n->live) p().put({now() * Graph::SR, x, 's'}); else orders.push_back({Order::Base, n, nullptr, i, {0, x, 's'}});
  }
  V call(Atom k, const A &a) override {
    if (!can(k)) return Host::call(k, a);
    if (k == A_cancelScheduledValues) return V(static_cast<Cell *>(this));
    now();
    const double v = num(a[0]), t = num(a[1]) * Graph::SR;
    if (v != v || t != t) typeError("소리의 값이 수가 아닙니다");
    const Param::Event e{t, v, k == A_setValueAtTime ? 's' : k == A_linearRampToValueAtTime ? 'l' : 'e'};
    if (n->live) orders.push_back({Order::Event, n, nullptr, i, e}); else p().put(e);
    return V(static_cast<Cell *>(this));
  }
};

// ------------------------------------------------ 마디 (AudioNode)
struct Piece final : Host {
  NodeP n;
  V knob[5], buffer, curve;
  explicit Piece(Kind k) : n(std::make_shared<Node>(k)) { fresh.push_back(n); }
  explicit Piece(NodeP out) : n(std::move(out)) {}
  ~Piece() override { n->held = false; }
  const char *name() const override { return "AudioNode"; }
  void trace(Marker &m) override { Host::trace(m), m.v(buffer), m.v(curve); for (const V &k : knob) m.v(k); }
  int dial(Atom k) const {
    switch (n->kind) {
      case Kind::Gain: return k == A_gain ? 0 : -1;
      case Kind::Buffer: return k == A_playbackRate ? 0 : -1;
      case Kind::Osc: return k == A_frequency ? 0 : k == A_detune ? 1 : -1;
      case Kind::Filter: return k == A_frequency ? 0 : k == A_detune ? 1 : k == A_Q ? 2 : -1;
      case Kind::Pan: return k == A_pan ? 0 : -1;
      case Kind::Delay: return k == A_delayTime ? 0 : -1;
      case Kind::Press: return k == A_threshold ? 0 : k == A_knee ? 1 : k == A_ratio ? 2 : k == A_attack ? 3 : k == A_release ? 4 : -1;
      default: return -1;
    }
  }
  bool can(Atom k) override { return k == A_connect || k == A_disconnect || ((n->kind == Kind::Osc || n->kind == Kind::Buffer) && (k == A_start || k == A_stop)); }
  V get(Atom k) override {
    if (const int i = dial(k); i >= 0) { if (nullish(knob[i])) knob[i] = V(static_cast<Cell *>(cell<Knob>(n, i))); return knob[i]; }
    if (k == A_buffer) return buffer;
    if (k == A_curve) return curve;
    if (k == A_loop) return n->loop;
    return Host::get(k);
  }
  void set(Atom k, const V &v) override {
    if (k == A_type) {
      const string t = str(v);
      if (n->kind == Kind::Osc) n->wave = t == "sawtooth" ? Graph::Saw : t == "square" ? Graph::Square : t == "triangle" ? Graph::Triangle : Graph::Sine;
      else n->pass = t == "highpass" ? Graph::High : t == "bandpass" ? Graph::Band : Graph::Low;
    } else if (k == A_loop) n->loop = truthy(v);
    else if (k == A_buffer) {
      Buf *b = hostOf<Buf>(v);
      buffer = v;
      if (!b) return;
      n->kind == Kind::Hall ? Graph::hallOf(*n, *b->take()) : (void)(n->clip = b->take());
    } else if (k == A_curve) { const uint8_t *p = nullptr; size_t m = 0; curve = v; if (spanOf(v, p, m)) n->curve.assign((const float *)p, (const float *)p + m / 4); }
    else Host::set(k, v);
  }
  V call(Atom k, const A &a) override {
    if (!can(k)) return Host::call(k, a);
    if (k == A_connect) {
      if (Piece *q = hostOf<Piece>(a[0])) { if (q->n->live) orders.push_back({Order::Link, n, q->n}); else q->n->in.push_back(n); }
      else if (Knob *d = hostOf<Knob>(a[0])) { if (d->n->live) orders.push_back({Order::Link, n, d->n, d->i}); else d->p().in.push_back(n); return V(); }
      else typeError("소리를 이을 곳이 아닙니다");
      return a[0];
    }
    if (k == A_disconnect) return V();
    const double t = std::max(now(), a.n && !nullish(a[0]) ? num(a[0]) : 0) * Graph::SR, off = a.n > 1 && !nullish(a[1]) ? num(a[1]) : 0;
    if (t != t || off != off) typeError("소리를 시작할 때가 수가 아닙니다");
    if (k == A_start) { if (n->live) orders.push_back({Order::Start, n, nullptr, -1, {std::round(t), off, 's'}}); else n->start = std::round(t), n->offset = off; }
    else if (n->live) orders.push_back({Order::Stop, n, nullptr, -1, {t, 0, 's'}});
    else n->stop = t;
    return V();
  }
};

// ------------------------------------------------ AudioContext
std::map<int, Keep> waiting; // 푸는 중인 것들의 약속
struct Context final : Host {
  V dest;
  const char *name() const override { return "AudioContext"; }
  void trace(Marker &m) override { Host::trace(m), m.v(dest); }
  static int kindOf(Atom k) {
    switch (k) {
      case A_createGain: return (int)Kind::Gain;
      case A_createOscillator: return (int)Kind::Osc;
      case A_createBiquadFilter: return (int)Kind::Filter;
      case A_createBufferSource: return (int)Kind::Buffer;
      case A_createStereoPanner: return (int)Kind::Pan;
      case A_createWaveShaper: return (int)Kind::Shape;
      case A_createDelay: return (int)Kind::Delay;
      case A_createDynamicsCompressor: return (int)Kind::Press;
      case A_createConvolver: return (int)Kind::Hall;
      default: return -1;
    }
  }
  bool can(Atom k) override { return kindOf(k) >= 0 || k == A_createBuffer || k == A_decodeAudioData || k == A_resume || k == A_suspend || k == A_close; }
  V get(Atom k) override {
    switch (k) {
      case A_currentTime: return now();
      case A_sampleRate: return Graph::SR;
      case A_state: return V("running");
      case A_destination: if (nullish(dest)) dest = V(static_cast<Cell *>(cell<Piece>(Graph::out))); return dest;
      case A_outputLatency: return Audio::delay();
      case A_baseLatency: return 0;
      default: return Host::get(k);
    }
  }
  V call(Atom k, const A &a) override {
    if (const int q = kindOf(k); q >= 0) return V(static_cast<Cell *>(cell<Piece>((Kind)q)));
    if (k == A_createBuffer) { Buf *b = cell<Buf>(); b->many = std::clamp(toInt(num(a[0])), 1, 2), b->len = (size_t)std::max(0.0, num(a[1])); return V(static_cast<Cell *>(b)); }
    if (k == A_resume || k == A_suspend || k == A_close) return resolved(V());
    if (k != A_decodeAudioData) return Host::call(k, a);
    static int id = 0;
    const uint8_t *p = nullptr;
    size_t n = 0;
    V out;
    promised(out), waiting[++id] = out;
    vector<u8> file;
    if (spanOf(a[0], p, n)) file.assign(p, p + n);
    ask([file = std::move(file), my = id] {
      const std::shared_ptr<Synth::Clip> c = Audio::decode(file);
      post([c, my] {
        const auto it = waiting.find(my);
        if (it == waiting.end()) return;
        Promise *w = static_cast<Promise *>(it->second.get().c());
        if (c) { Buf *b = cell<Buf>(); b->clip = c, b->len = c->d[0].size(), b->many = c->d[1].empty() ? 1 : 2; settle(w, V(static_cast<Cell *>(b))); }
        else reject(w, error(A_Error, "소리를 풀지 못했습니다"));
        waiting.erase(it);
      });
    });
    return out;
  }
};

// ------------------------------------------------ 배경 음악 (Audio)
struct Tune final : Host {
  string url;
  std::shared_ptr<Track> t = std::make_shared<Track>();
  double volume = 1, began = 0;
  explicit Tune(const string &u) : url(u) { load(); std::lock_guard<std::mutex> l(gate); tracks.push_back(t); }
  ~Tune() override { std::lock_guard<std::mutex> l(gate); t->on = false, std::erase(tracks, t); }
  const char *name() const override { return "HTMLAudioElement"; }
  void load() {
    { std::lock_guard<std::mutex> l(gate); t->song = nullptr; }
    ask([t = t, url = url, turn = ++t->turn] { // 큰 파일을 푸는 동안 화면이 멈추지 않게
      string s;
      assetOf(url, s);
      auto song = std::make_shared<Audio::Song>(vector<u8>(s.begin(), s.end()));
      std::lock_guard<std::mutex> l(gate);
      if (turn == t->turn) t->song = std::move(song);
    });
  }
  bool can(Atom k) override { return k == A_play || k == A_pause; }
  V get(Atom k) override {
    switch (k) {
      case A_volume: return volume;
      case A_paused: return !t->on;
      case A_currentTime: return 0;
      case A_loop: return true;
      default: return Host::get(k);
    }
  }
  void set(Atom k, const V &v) override {
    if (k == A_volume) volume = std::clamp(num(v), 0.0, 1.0), t->want = (float)volume;
    else if (k == A_currentTime) load(), ask({}); // 게임은 처음으로만 돌린다
    else if (k != A_loop && k != A_preload) Host::set(k, v);
  }
  V call(Atom k, const A &a) override {
    if (k == A_play) { t->on = true, speak(), ask({}); return resolved(V()); }
    if (k == A_pause) { t->on = false; return V(); }
    return Host::call(k, a);
  }
};
} // namespace

void openSound() {
  Graph::open(), rested = commit;
  maker("AudioContext", [](const A &) { speak(); return V(static_cast<Cell *>(cell<Context>())); });
  maker("Audio", [](const A &a) { return V(static_cast<Cell *>(cell<Tune>(str(a[0])))); });
}
void closeSound() {
  rested = nullptr, going = false;
  { std::lock_guard<std::mutex> l(gate); }
  bell.notify_all();
  if (player.joinable()) player.join();
  if (maker_.joinable()) maker_.join();
  waiting.clear();
}
} // namespace Web
