// 소리를 만드는 그물: 진동자, 잡음, 거르개, 잔향, 누르개를 이어 놓고 128 표본씩 길어 올린다.
// 셈은 크롬의 웹 오디오와 같게 맞췄다. 게임의 실은 마디를 만들고 잇기만 하고, 소리의 실이 길어 올린다.
#pragma once
#include <atomic>
#include <memory>
#include "audio.hpp"

namespace Graph {
constexpr int SR = Synth::SR, BLOCK = Synth::BLOCK;
constexpr double NEVER = 1e300;
struct Node;
using NodeP = std::shared_ptr<Node>;

/** 시간에 따라 변하는 값 */
struct Param {
  struct Event { double t, v; char how; }; // s 그때 바뀜 l 곧게 e 비율로
  float base;
  vector<Event> ev;
  size_t i = 0;
  vector<NodeP> in; // 이 값을 흔드는 소리
  std::atomic<float> now;
  explicit Param(float v) : base(v), now(v) {}
  void put(const Event &e);
  void shift(double by) { for (Event &e : ev) e.t += by; }
  /** 표본 BLOCK 개의 값. 내내 같으면 true */
  bool fill(float *o, int64_t at);
};

enum class Kind : u8 { Gain, Osc, Filter, Buffer, Pan, Shape, Delay, Press, Hall, Out };
enum Wave : u8 { Sine, Square, Saw, Triangle };
enum Pass : u8 { Low, High, Band };
struct Press;
struct Hall;

struct Node {
  const Kind kind;
  vector<NodeP> in;
  vector<std::unique_ptr<Param>> p; // 마디마다의 값들. 차례는 sound.cpp 의 표와 같다
  std::atomic<bool> held{true};     // 게임 코드가 아직 쥐고 있는지
  bool live = false;                // 소리의 실에 넘어갔는지 (게임의 실만 본다)
  // 소리의 실이 쓴다
  int64_t done = -1;
  bool two = false, still = true;
  float out[2][BLOCK];
  // 소리를 내는 것
  double start = NEVER, stop = NEVER, offset = 0, pos = 0;
  bool begun = false, over = false, loop = false;
  Wave wave = Sine;
  std::shared_ptr<const Synth::Clip> clip;
  // 거르개
  Pass pass = Low;
  double x1[2] = {}, x2[2] = {}, y1[2] = {}, y2[2] = {}, c[5] = {1, 0, 0, 0, 0}, hz = -1, q = -1;
  // 그 밖
  vector<float> curve, line[2];
  int at = 0;
  int64_t quiet = 1 << 30;
  std::unique_ptr<Press> press;
  std::unique_ptr<Hall> hall;
  float set[5] = {-24, 30, 12, 0.003f, 0.25f}; // 누르개의 값들

  explicit Node(Kind k);
  ~Node();
  void pull(int64_t at); // at 부터 BLOCK 개를 out 에 만든다
  bool gone() const;     // 다시는 소리를 내지 않는다
  static bool mix(vector<NodeP> &from, int64_t at, float *l, float *r, bool &two); // 더한 것이 고요하면 true
};
void hallOf(Node &n, const Synth::Clip &c); // 잔향의 울림을 정한다

/** 소리의 실에 맡기는 일 */
struct Order {
  enum What : u8 { Link, Event, Base, Start, Stop, Fresh } what;
  NodeP a, b;
  int param = -1; // a 의 몇 번째 값인지. Link 에서 -1 이면 소리로 잇는다
  Param::Event e{};
};
/** 게임의 실에서 부른다. origin 은 이 일들을 적기 시작한 때: 늦게 닿은 만큼 모두 뒤로 민다 */
void send(vector<Order> &&orders, int64_t origin);
int64_t frame(); // 지금까지 만든 표본의 수
/** 소리의 실에서 부른다 */
void render(float *out, int n);
extern NodeP out;
void open();
void sweepTrash(); // 다 쓴 마디를 게임의 실에서 지운다
} // namespace Graph
