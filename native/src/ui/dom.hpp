// 메뉴의 뼈대: 웹의 문서(HTML)와 스타일(CSS) 가운데 이 게임이 쓰는 만큼을 C++ 로 옮긴 것
// dom.cpp 요소와 선택자, css.cpp 스타일의 계산과 움직임, flow.cpp 자리 잡기, text.cpp 글자, draw.cpp 그리기
#pragma once
#include <functional>
#include <optional>
#include <unordered_set>
#include "canvas.hpp"

using i64 = int64_t;
namespace Ui {
struct El;
using ElP = std::shared_ptr<El>;
using std::string_view;
struct Rect { double x = 0, y = 0, w = 0, h = 0; bool has(double px, double py) const { return px >= x && py >= y && px < x + w && py < y + h; } bool operator==(const Rect &) const = default; };

// ------------------------------------------------ 값
/** 길이: px + pct% . ex 가 있으면 min 이나 max 안에 % 가 든 것 */
struct Expr;
struct Len {
  enum K : u8 { Auto, Val, MinC, MaxC, Fit } k = Auto;
  float px = 0, pct = 0;
  std::shared_ptr<const Expr> ex;
  static Len of(double px, double pct = 0) { Len l; l.k = Val, l.px = (float)px, l.pct = (float)pct; return l; }
  bool rel() const { return k == Val && (pct != 0 || ex); }
  double at(double base) const; // 기준을 모르는(NAN) % 는 NAN
  inline bool operator==(const Len &o) const;
};
struct Expr { bool most; vector<Len> a; }; // most: max, 아니면 min
inline bool Len::operator==(const Len &o) const { return k == o.k && px == o.px && pct == o.pct && (ex == o.ex || (ex && o.ex && ex->most == o.ex->most && ex->a == o.ex->a)); }
enum class Disp : u8 { none, block, inl, inlineBlock, flex, inlineFlex, grid, inlineGrid, contents, table, rows, row, cell };
enum class Pos : u8 { flow, relative, absolute, fixed };
enum class At : u8 { normal, stretch, start, center, end, baseline, between, around, evenly };
struct Track { Len lo, hi; float fr = 0; bool operator==(const Track &) const = default; };
struct Tracks { vector<Track> v; Track fill; bool filled = false; bool operator==(const Tracks &) const = default; };
struct Cells { int a = 0, b = 0, span = 1; bool operator==(const Cells &) const = default; };
/** 자리를 정하는 값들 */
struct Flow {
  Disp disp = Disp::inl;
  Pos pos = Pos::flow;
  Len in[4], w, h, minW, minH, maxW, maxH; // in: 위 오른쪽 아래 왼쪽
  float ratio = 0;
  bool content = true; // content-box
  Len mar[4] = {Len::of(0), Len::of(0), Len::of(0), Len::of(0)}, pad[4] = {Len::of(0), Len::of(0), Len::of(0), Len::of(0)};
  float bor[4] = {3, 3, 3, 3}; // 모양(borS)이 없으면 마지막에 0 이 된다
  string family = "serif";
  float fs = 16, lhNum = 0, lhPx = 0, ls = 0; // 줄 높이: 배수, px, 둘 다 0 이면 글꼴대로
  int weight = 400;
  bool italic = false;
  Len indent = Len::of(0);
  u8 align = 0, white = 0; // 0 왼쪽 1 가운데 2 오른쪽 / 0 normal 1 nowrap 2 pre-line
  bool keep = false, anywhere = false, dots = false, tnum = false;
  u8 va = 0, upper = 0, vert = 0; // vertical-align: 0 baseline 1 middle 2 top 3 bottom / text-transform: 1 uppercase 2 lowercase / writing-mode: 1 세로 2 세로이되 글자는 바로 선다
  float vaPx = 0; // 기준선에서 위로 올린 만큼
  int most = 0; // -webkit-line-clamp
  bool across = false; // grid-auto-flow: column
  float grow = 0, shrink = 1;
  Len basis;
  u8 dir = 0; // 0 row 1 row-reverse 2 column 3 column-reverse
  bool wrap = false;
  float gapR = 0, gapC = 0;
  At ai = At::normal, as = At::normal, ac = At::normal, jc = At::normal, ji = At::normal, js = At::normal; // as, js 의 normal 은 부모를 따른다
  int order = 0;
  Tracks cols, rows;
  Cells col, row;
  u8 ovX = 0, ovY = 0; // 0 보임 1 숨김 2 굴림
  string text; // ::before 의 content
  bool noText = true, sized = false, fitText = false, inlineOnce = false, merged = false; // merged: 표의 선을 이웃과 나눠 쓴다. inlineOnce: 띄우기 전에는 줄 안의 것이었다
  float bar = 0; // 스크롤 막대의 너비
  bool operator==(const Flow &) const = default;
};
inline bool operator==(const Color &a, const Color &b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }
struct Stop { Color c; Len at; bool set = false; bool operator==(const Stop &) const = default; };
struct Image {
  enum K : u8 { None, Url, Linear, Radial, Conic } k = None;
  string url;
  double angle = 180;
  bool repeat = false, circle = false, closest = false;
  int side = 0; // to right 같은 말로 적은 방향. 1 위 2 오른쪽 4 아래 8 왼쪽
  Len rx, ry, cx = Len::of(0, 50), cy = Len::of(0, 50);
  vector<Stop> stops;
  bool operator==(const Image &) const = default;
};
struct Layer { Image img; Len x = Len::of(0), y = Len::of(0), w, h; u8 fit = 0; bool repeat = true, inner = false; bool operator==(const Layer &) const = default; }; // fit 1 cover 2 contain
struct Shadow { float x = 0, y = 0, blur = 0, spread = 0; Color c; bool inset = false; bool operator==(const Shadow &) const = default; };
struct Filter { enum K : u8 { Bright, Gray, Saturate, Blur, Drop, Contrast, Sepia, Hue, Fade } k; float v = 0; Shadow s; bool operator==(const Filter &) const = default; };
struct Xf { enum K : u8 { Move, Scale, Turn, Skew, TurnX, TurnY, Persp, Mat } k; Len x, y; float a = 0, b = 0; std::shared_ptr<const std::array<float, 16>> m; bool operator==(const Xf &) const = default; };
struct Edge { Image img; float slice[4] = {}, scale[4] = {1, 1, 1, 1}; bool fill = false, given = false; Len w[4]; bool operator==(const Edge &) const = default; }; // border-image
/** 보이는 것만 바꾸는 값들 */
struct Look {
  Color color{0, 0, 0, 1}, bg{0, 0, 0, 0};
  vector<Layer> bgs, mask;
  bool clipText = false, both = false, visible = true, events = true, under = false, select = true;
  Color borC[4];
  u8 borS[4] = {}; // 0 없음 1 실선 2 끊은 선
  Edge edge;
  Len rad[4] = {Len::of(0), Len::of(0), Len::of(0), Len::of(0)}; // 왼위, 오른위, 오른아래, 왼아래
  vector<Shadow> box, text;
  vector<Filter> filter;
  float opacity = 1;
  vector<Xf> xf;
  Len tx = Len::of(0), ty = Len::of(0), ox = Len::of(0, 50), oy = Len::of(0, 50);
  float sx = 1, sy = 1, rot = 0, persp = 0;
  bool zAuto = true, screen = false, alone = false, fillBox = false, hasInk = false, hasUnder = false, roundCap = false, roundJoin = false, noFill = false, noStroke = true;
  int z = 0;
  vector<std::pair<Len, Len>> clip;
  Color fill{0, 0, 0, 1}, stroke, outC, thumb, rail, ink, underC; // ink: 글자만의 색 (-webkit-text-fill-color)
  string fillRef, strokeRef; // url(#...)
  vector<float> dash;
  float dashOff = 0, fillA = 1, strokeA = 1, underW = 0, underO = 0;
  Len px = Len::of(0, 50), py = Len::of(0, 50); // object-position
  float strokeW = 1, outW = 0, outOff = 0, back = 0;
  u8 fit = 0; // object-fit 0 fill 1 cover 2 contain
  string cursor = "auto";
  bool operator==(const Look &) const = default;
};
using Ease = std::array<float, 4>; // 첫 수가 9 이면 계단: {9, 몇 칸, 0 끝에서 오름 1 처음에 오름}
struct Trans { string prop; float dur = 0, delay = 0; Ease ease{0.25f, 0.1f, 0.25f, 1}; bool operator==(const Trans &) const = default; };
struct Anim { string name; float dur = 0, delay = 0, times = 1; Ease ease{0.25f, 0.1f, 0.25f, 1}; u8 dir = 0; bool before = false, after = false, held = false; bool operator==(const Anim &) const = default; }; // dir: 1 되돌아오기 2 거꾸로
/** --이름 들. 물려받은 것은 베끼지 않고 위의 것을 가리킨다 */
struct Vars {
  using Map = std::unordered_map<string, string>;
  std::shared_ptr<const Map> own;
  std::shared_ptr<const Vars> up;
  const string *find(const string &k) const { for (const Vars *v = this; v; v = v->up.get()) if (v->own) if (const auto i = v->own->find(k); i != v->own->end()) return &i->second; return nullptr; }
  Map flat() const { Map m = up ? up->flat() : Map{}; if (own) for (const auto &[k, v] : *own) m[k] = v; return m; }
  /** 같은 모양으로 쌓인 것만 같다고 본다 */
  bool operator==(const Vars &o) const { return this == &o || ((own == o.own || (own && o.own && *own == *o.own)) && (up == o.up || (up && o.up && *up == *o.up))); }
};
struct Style {
  Flow f;
  Look l;
  vector<Trans> trans;
  vector<Anim> anims;
  std::shared_ptr<const Vars> vars;
  vector<string> firm; // !important 로 정한 이름들. 움직임이 덮지 못한다
};
using StyleP = std::shared_ptr<const Style>;

// ------------------------------------------------ 요소
struct Event {
  string type;
  El *target = nullptr, *at = nullptr, *other = nullptr; // at: 지금 듣고 있는 요소, other: relatedTarget
  bool meta = false, making = false; // making: 한글을 짓는 중
  string name; // animationName
  void *js = nullptr; // 게임 코드가 보는 모습
  double x = 0, y = 0, dx = 0, dy = 0, wheel = 0;
  int button = 0, buttons = 0, clicks = 1;
  string key, code;
  bool shift = false, ctrl = false, alt = false, repeat = false, prevented = false, stopped = false, halted = false, told = false; // halted: 다른 귀에도 들리지 않는다
};
using Hear = std::function<void(Event &)>;

struct Shaped; // 글자 한 도막의 모양 (text.cpp)
/** 줄 안의 한 조각: 글이나 끼워 넣은 상자. x 와 base 는 담은 상자의 테두리 안쪽(border box)에서 잰다 */
struct Piece { El *el; std::shared_ptr<const Shaped> run; float x, base, w; bool dots = false; };
struct Playing { string name; double t0; bool told = false; StyleP of; vector<std::pair<float, StyleP>> keys; vector<vector<string>> props; };
struct Say { string prop, val; bool imp = false; mutable const void *how = nullptr; mutable u8 sort = 0; mutable bool vars = false; }; // how, sort, vars: css.cpp 가 처음 쓸 때 풀어 둔 것
struct Key { float at; vector<Say> say; Ease ease{9, 0, 0, 0}; }; // ease 의 둘째 수가 0 이면 전체의 것을 따른다
/** element.animate 로 건 움직임 */
struct Act { int id = 0; Anim a; Playing p; vector<Key> keys; bool done = false; double rate = 1; };
/** --이름 이 도는 중 */
struct Roll { string name; double from, to, t0; float dur, delay; Ease ease; };
struct Moving { string prop; StyleP from; double t0; float dur, delay; Ease ease; };

struct El : std::enable_shared_from_this<El> {
  string tag, id, data; // data 는 글자 요소의 글
  vector<string> cls;
  vector<std::pair<string, string>> attrs, inl; // 속성, 직접 적은 스타일
  El *parent = nullptr;
  vector<ElP> kids;
  ElP before, after, anon; // ::before, ::after, flex 와 grid 안의 맨 글자를 감싸는 상자
  vector<std::pair<string, Hear>> ears;
  string value, raw; // input 의 값, setHtml 로 마지막에 넣은 글
  bool edit = false; // contenteditable
  bool hover = false, active = false, focus = false, ring = false, disabled = false, checked = false, hidden = false;
  void *canvas = nullptr; // <canvas> 의 그림판 (host)
  void *hold = nullptr; // 그림판이 그려진 곳 (draw.cpp)
  unsigned glass = 0; // 그래픽카드가 바로 얹는 그림판이면 그 그림의 번호. OpenGL 이 그린 것은 위아래가 뒤집혀 있다
  bool upright = false; // 그 그림을 Direct2D 가 그렸다 (뒤집히지 않았다)
  bool apart = false; // 메뉴에 섞어 그리지 않고 OpenGL 이 바로 얹는다 (panes)
  bool mist = false, misty = false; // 뒤를 흐리는 것(backdrop-filter): doc.mists 에 적혔는지, 지금 여기서 메뉴를 나누는지

  // 계산한 스타일
  StyleP base, now; // 규칙대로의 값, 움직임까지 섞은 값
  bool dirty = true, live = false; // live: 움직이는 중
  vector<Playing> plays;
  vector<Moving> moves;
  vector<std::shared_ptr<Act>> acts;
  vector<Roll> rolls;
  vector<const void *> hits; // 지난번에 맞았던 규칙들. 그대로이면 다시 셈하지 않는다
  StyleP hitUp;
  int hitEra = -1;
  std::array<unsigned long long, 4> kin{}; // 윗사람들의 이름(.class, #id)을 점으로 찍은 것. 맞을 수 없는 규칙을 얼른 거른다
  unsigned long long hasBits = 0; // :has 가 지난번에 맞았는지
  void *js = nullptr; // 게임 코드가 보는 모습 (host)
  ElP parts[2]; // 밀대(range)의 홈과 손잡이

  // 자리: op 의 테두리 바깥 모서리에서 잰다
  El *op = nullptr;
  double x = 0, y = 0, w = 0, h = 0, sx = 0, sy = 0; // sx sy 는 inset 이 auto 일 때의 자리
  double pad[4] = {}, bor[4] = {}, mar[4] = {};
  double rim[2] = {-1, -1}; // 표의 칸이 이웃과 나눠 가진 위아래 선
  double inH = 0, inW = 0, scroll = 0, cbW = 0, cbH = 0, barW = 0, flowBase = -1; // 속의 크기, 굴린 정도, 기준 상자
  vector<Piece> line;
  vector<Rect> boxes; // 줄 안의 요소가 차지한 자리
  bool shown = false, boxed = false; // 화면에 자리가 있는지, 상자인지(줄 안의 요소가 아닌지)
  int gen = 0, intrEra = 0;
  /** 지난번에 놓은 결과. 속이 그대로이고 놓는 크기도 같으면 다시 재지 않는다 */
  struct Memo { double in[4], edge[8], h, base, sy; };
  vector<Memo> memo;
  int memoEra = 0, turn = 0, state = -1, want = 0; // state: 지금 속이 놓인 모습이 memo 의 몇째인지
  bool due = false; // 크기만 외워 둔 것을 썼고, 속은 아직 want 대로 놓지 않았다
  double intrLo = 0, intrHi = 0, cqw = 0, cqh = 0;
  Rect ink; // 그려지는 모든 것이 드는 자리 (화면 좌표)
  Rect mine; // 그 가운데 자기 것만. 자리를 다시 잡은 뒤 달라진 것만 다시 그리려고 둔다
  bool fresh = false; // 자리는 같아도 속이 달라졌다

  explicit El(string_view tag) : tag(tag) {}
  ~El() { for (const ElP &k : kids) k->parent = nullptr; for (const ElP &k : {before, after, anon}) if (k) k->parent = nullptr; } // 아이를 딴 곳에서 붙들고 있을 수 있다
  El(const El &) = delete;
  bool isText() const { return tag == "#text"; }
  bool has(string_view c) const { for (const string &q : cls) if (q == c) return true; return false; }
  El &add(string_view c) { return on(c, true); }
  El &drop(string_view c) { return on(c, false); }
  El &on(string_view c, bool yes);
  bool flip(string_view c) { const bool y = !has(c); on(c, y); return y; }
  El &setClass(string_view all);
  string attr(string_view k) const;
  bool hasAttr(string_view k) const;
  El &attr(string_view k, string_view v);
  El &dropAttr(string_view k);
  El &hide(bool yes);
  El &able(bool yes) { if (disabled == yes) disabled = !yes, touch(); return *this; }
  /** 직접 적는 스타일 (--k 같은 변수도). 빈 글이면 지운다 */
  El &style(string_view k, string_view v);
  El &style(string_view k, double v);
  El &html(string_view s);
  El &say(string_view s); // textContent
  string words() const;
  El &append(const ElP &e, int at = -1);
  El &prepend(const ElP &e) { return append(e, 0); }
  El &clear();
  void remove();
  El *up(string_view sel); // closest
  bool is(string_view sel) const;
  El *find(string_view sel);
  vector<El *> all(string_view sel);
  El *kid(int i) { int n = 0; for (const ElP &e : kids) if (!e->isText() && n++ == i) return e.get(); return nullptr; }
  int count() const { int n = 0; for (const ElP &e : kids) n += !e->isText(); return n; }
  bool inside(const El *e) const { for (const El *q = this; q; q = q->parent) if (q == e) return true; return false; }
  El &hear(string_view type, Hear f) { ears.emplace_back(type, std::move(f)); return *this; }
  El &click(Hear f) { return hear("click", std::move(f)); }
  void touch(); // 스타일을 다시 계산해야 한다
  void stir(); // 자리를 다시 잡아야 한다
  void loosen(); // 외워 둔 자리를 버린다 (위로도. 띄운 상자는 바깥에 영향을 주지 않으므로 거기까지만)
  void paint(); // 다시 그려야 한다
  /** 안쪽 상자의 한 곳만 다시 그려야 한다. at 은 상자에 대한 비율 (0..1) */
  void paint(const Rect &at);
  /** 화면에서의 자리 (getBoundingClientRect) */
  Rect rect();
  const Flow &f() const { return now->f; }
  const Look &l() const { return now->l; }
};

/** 떼어 낸 나무(root)의 요소 가운데 게임 코드가 붙들고 있는 것(js)을 알린다 */
extern void (*parted)(El &e, const ElP &root);
/** 문서 하나 */
struct Doc {
  ElP html, body;
  double w = 1920, h = 1080, time = 0, ratio = 1;
  El *focus = nullptr;
  bool styleDirty = true, mediaDirty = true, hasDirty = true, still = false; // still: 움직임을 끈다 (시험용)
  vector<El *> stirred; // 자리를 다시 잡을 곳
  vector<Rect> stains; // 다시 그릴 곳
  vector<ElP> panes; // OpenGL 이 그리는 그림판들. 뒤에 있는 것부터
  vector<std::weak_ptr<El>> mists; // 뒤를 흐리는 것들
  int gen = 1, era = 1, news = 1; // news: 스타일이나 자리가 바뀔 때마다 하나씩 는다
  int pickA = 0, pickB = 0; // 글 칸에서 고른 곳 (바이트). 같으면 글자 막대만
  bool blink = true; // 글자 막대가 보이는 때
};
extern Doc doc;

void sheet(string_view css); // 스타일 파일을 읽어 넣는다
ElP make(string_view tag, string_view cls = "", string_view html = "");
vector<ElP> parse(string_view html);
El *$(string_view sel);
vector<El *> $$(string_view sel);
string esc(string_view s);
/** 고른 요소의 스타일과 자리를 새로 고친다. 스타일이나 자리를 읽기 전에 부른다 */
void settle();
void size(double w, double h);
/** 시계를 옮긴다 (초). 움직이는 요소를 다시 계산한다 */
void tick(double time);
El *pick(double x, double y); // elementFromPoint
bool fire(El *e, Event &ev); // 위로 번진다. 막혔으면 거짓

// ------------------------------------------------ 속에서 쓰는 것
bool matches(const El &e, string_view sel);
void restyle(El &e); // 하위까지
void layout();
extern bool proof;
void stain(const Rect &r);
Rect inkOf(El &e);
Rect unite(const Rect &a, const Rect &b);
void relink(El &e);
bool runs(const El &e); // 움직임이 있는지
/** 지금의 모습에서 이름 하나의 값을 글로 (getComputedStyle) */
string told(El &e, string_view prop);
/** 끝난 움직임을 알린다 */
extern std::function<void(El &, Act &)> acted;
void act(El &e, std::shared_ptr<Act> a);
Ease easeOf(string_view s);
extern std::function<void(El &, const char *, const string &)> ended; // animationend, transitionend
extern bool awake; // 움직이는 것이 있는지
struct Metrics { double asc, desc, xh = 0; }; // xh: 소문자 x 의 키
Metrics metrics(const Flow &f);
std::shared_ptr<const Shaped> shape(const Flow &f, string_view s);
std::shared_ptr<const Shaped> written(const El &e); // 글 칸에 쓴 글. 비밀번호 칸이면 글자마다 같은 너비의 점
struct Em { double up, down; }; // 글자 한 칸의 위와 아래 (canvas 의 textBaseline)
Em emOf(const Flow &f);
double widthOf(const Shaped &s);
bool spanAt(const Shaped &s, int &n, int nth, double &a, double &b); // 빈칸을 뺀 nth 째 글자의 가로. n 은 앞에서 센 수
Color colorOf(string_view s);   // 글로 적은 색 하나
Flow fontFlow(string_view font); // font 속성 하나
/** 앞에서부터 몇 바이트까지가 w 안에 드는지 */
size_t fitIn(const Flow &f, string_view s, double w);
int decode(string_view s, size_t &i); // UTF-8 한 글자
std::array<double, 6> flat(const El &e); // 요소 자신의 2D 변형 (중심까지)
bool warped(const El &e); // 변형이 있는지
bool media(string_view s);
/** 글 요소의 nth 째 글자(빈칸은 세지 않는다)가 화면에 놓인 자리 */
bool letterAt(El &t, int nth, Rect &out);
/** svg 안의 모양이 그 svg 의 칸에서 놓이는 변환 (getCTM) */
bool ctm(El &e, float m[6]);
void sizeOfPicture(const string &url, double &w, double &h);
} // namespace Ui
