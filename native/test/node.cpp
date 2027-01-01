// 시험: 화면이 없는 게임 코드(규칙, 컴퓨터 상대)를 C++ 로 돌린다. node 로 돌린 것과 글자까지 같아야 한다 (native/test/rules.mjs)
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include "game.gen.hpp"

static uint32_t seed = 1;
static double roll() { // mulberry32: 웹 쪽에서도 같은 주사위를 쓴다
  uint32_t t = seed += 0x6D2B79F5u;
  t = (t ^ t >> 15) * (t | 1);
  t ^= t + (t ^ t >> 7) * (t | 61);
  return (double)(t ^ t >> 14) / 4294967296.0;
}
int main(int argc, char **argv) {
  const V args = arr({V("node"), V("sim")});
  for (int i = 1; i < argc; i++) if (i == 1) seed = (uint32_t)std::atoi(argv[i]); else R(args)->v.push_back(V(argv[i]));
  luck = roll;
  openLib();
  offer("process", obj({{atomOf(std::string_view("argv")), args}}));
  openGlobals();
  const auto t0 = std::chrono::steady_clock::now();
  try { startGame(); drain(); } catch (Throw &t) { std::printf("오류: %s\n", str(t.v).c_str()); return 1; }
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  const GcStat a = gcStat();
  sweep();
  const GcStat b = gcStat();
  std::fprintf(stderr, "%.0fms, 물건 %zu개 %zuMB -> 청소 %.1fms 뒤 %zu개\n", ms, a.cells, a.bytes >> 20, b.lastMs, b.cells);
}
