// 게임 코드(옮긴 자바스크립트)가 보는 바깥 세상: 문서, 그림판, 그래픽, 소리, 인터넷
// 이름과 뜻은 웹의 것과 같다. 게임이 쓰는 만큼만 있다.
#pragma once
#include "../js/js.hpp"
#include "../ui/dom.hpp"

struct ID2D1Bitmap1;
namespace Web {
// ------------------------------------------------ 게임 코드로 드나들기
/** 바깥(타이머, 사건, 받아 온 것)에서 게임 코드를 부른다. 끝나면 밀린 약속들도 치른다 */
void run(const char *where, const V &f, const A &a = {});
/** 게임 코드의 약속을 치른다: settle, reject 를 바깥에서 부른 뒤에 */
void flush();
/** 다른 가닥에서 맡긴다. 다음 장면에서 게임의 가닥이 치른다 */
void post(std::function<void()> f);
extern void (*wake)(); // 쉬고 있는 창을 깨운다
extern void (*rested)(); // 게임 코드가 한 번 불렸다가 쉴 때마다 (적어 둔 소리를 보낸다)
extern void (*slip)(const char *what); // 잘못된 일을 적어 두는 곳
bool idle();           // 게임 코드가 모두 쉬는 중인지

// ------------------------------------------------ 물건 만드는 요령
/** new 이름(...) 과 이름(...) */
struct Maker final : Host {
  const char *n;
  std::function<V(const A &)> mk, fn;
  std::function<V(Atom, const A &)> st;
  Maker(const char *n, std::function<V(const A &)> mk, std::function<V(const A &)> fn = {}, std::function<V(Atom, const A &)> st = {}) : n(n), mk(std::move(mk)), fn(std::move(fn)), st(std::move(st)) {}
  const char *name() const override { return n; }
  bool can(Atom k) override { return !k ? bool(mk || fn) : false; }
  V call(Atom k, const A &a) override { if (extra) if (const V *f = extra->find(k)) return ::call(*f, a); if (st) return st(k, a); return Host::call(k, a); }
  V self(const A &a) override { return fn ? fn(a) : Host::self(a); }
  V make(const A &a) override { return mk ? mk(a) : Host::make(a); }
};
void maker(const char *name, std::function<V(const A &)> mk, std::function<V(const A &)> fn = {}, std::function<V(Atom, const A &)> st = {});
inline V text(const std::string &s) { return V(s); }
V bytesOf(const void *p, size_t n); // ArrayBuffer
/** 배열 버퍼나 그 창(Uint8Array)의 속 */
bool spanOf(const V &v, const uint8_t *&p, size_t &n);
Promise *promised(V &out);

/** addEventListener */
struct Ears {
  struct Ear { string type; V f; bool first, once; int id; };
  vector<Ear> v;
  void add(const A &a);
  void drop(const A &a);
  bool has(const string &type) const { for (const Ear &e : v) if (e.type == type) return true; return false; }
  void trace(Marker &m) { for (const Ear &e : v) m.v(e.f); }
  /** 듣는 이들에게. e 는 사건 물건 */
  void tell(const string &type, const V &e, int phase, const bool *halt = nullptr); // phase 0 모두 1 먼저 듣는 것 2 나중
};

// ------------------------------------------------ 문서
struct Node final : Host {
  Ui::ElP e, root; // root: 떼어 낸 나무의 꼭대기. 게임 코드가 그 속의 하나라도 쥐고 있으면 나무가 통째로 남는다
  Ears ears;
  V style, data, cls, ctx, load, fail, click; // load fail click: onload onerror onclick
  bool canvas = false;
  int coming = 0; // 풀고 있는 그림
  vector<Keep> after; // 그것을 기다리는 decode()
  explicit Node(Ui::ElP e) : e(std::move(e)) {}
  ~Node() override;
  void leave(); // 요소에서 떨어진다
  const char *name() const override { return "Element"; }
  void trace(Marker &m) override;
  V get(Atom k) override;
  void set(Atom k, const V &v) override;
  V call(Atom k, const A &a) override;
  bool can(Atom k) override;
};
V wrap(Ui::El *e);
V wrap(const Ui::ElP &e);
Ui::El *elOf(const V &v);
string kebab(const string &s);
/** 간단한 사건 (load, ended 처럼 마우스가 없는 것) */
V eventOf(const char *type, const V &target);

// ------------------------------------------------ 장면마다
void openDom(), openCanvas(), openGl(), openNet(), openSound(), openPeer(), closeSound();
void resized(); // 창의 크기가 바뀌었다
void frame(double ms, bool seen = true); // 타이머와 온 소식, 그리고 (보이면) requestAnimationFrame
void observe();         // 자리를 잡은 뒤
bool busy();            // 다음 장면을 그리겠다는 이가 있는지
void hidden(bool yes);  // 창이 가려졌다 (document.hidden)
double upcoming();

// ------------------------------------------------ 그림판 (canvas.cpp, gl.cpp)
/** <canvas> 하나의 그림 */
struct Board : Host {
  Ui::El *of = nullptr; // 요소 (요소가 먼저 사라지지 않는다: Node 가 함께 붙잡는다)
  int w = 300, h = 150;
  virtual void size(int w, int h) = 0;
  /** 메뉴에 섞어 그릴 그림을 맞춰 둔다 (El::hold) */
  virtual void ready() {}
  /** 점을 읽는다 (BGRA, 투명도를 곱한 것, 위에서 아래로) */
  virtual vector<uint8_t> bgra() = 0;
  /** 그림판에 그린 것을 그래픽카드 안에서 바로 빌려준다. 위아래가 뒤집힌 그림이고, 다음에 빌릴 때까지만 쓸 수 있다. 없으면 점을 읽어야 한다 */
  virtual ID2D1Bitmap1 *lend() { return nullptr; }
  /** 투명한 곳이 없는 2D 그림판({ alpha: false })이면 그 그림을 바로 빌려준다. 없으면 점을 읽어야 한다 */
  virtual ID2D1Bitmap1 *whole() { return nullptr; }
  /** RGBA, 투명도를 곱하지 않은 것 */
  vector<uint8_t> pixels();
};
V context2d(Node &n, const V &opts);
V contextGl(Node &n, const V &opts);
Board *boardOf(const V &v);
/** 그림으로 쓸 수 있는 것(img, canvas, ImageBitmap)의 점. RGBA, 투명도를 곱하지 않은 것 */
std::shared_ptr<const vector<uint8_t>> pictureOf(const V &v, int &w, int &h);
void readyBoards(); // 그리기 전에: 모든 그림판을 마무리한다
void readyGl();     // 3D 그림판들. 바로 얹을 것과 메뉴에 섞을 것을 가린다
void mainGl();      // 창의 OpenGL 로 돌아온다
/** 그린 그림(blob)을 이름으로 둔다 */
V blobOf(int w, int h, vector<uint8_t> rgba);
V fileBlob(const string &name, string body);

// ------------------------------------------------ 인터넷과 저장 (net.cpp)
/** 꾸러미에서 꺼낸다. 이름은 주소의 끝 */
bool assetOf(const string &url, string &out);
V responseOf(int status, string body);
extern const Pack *pack;
} // namespace Web
