// 글자: 글꼴을 고르고 모양(글리프)으로 바꾼다. 재는 법은 크롬과 같다
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwrite_3.h>
#include "dom.hpp"

namespace Ui {
struct Shaped {
  struct Run { IDWriteFontFace *face; float em, x; vector<UINT16> g; vector<float> adv; vector<DWRITE_GLYPH_OFFSET> off; };
  vector<Run> runs;
  double w = 0;
  string text;
  vector<std::pair<u32, float>> stops; // 글자마다의 시작 (바이트, 가로)
};
namespace Text {
extern IDWriteFactory5 *factory;
/** 꾸러미의 글꼴을 연다. 다른 것보다 먼저 부른다 */
void open(const Pack &pack);
} // namespace Text
} // namespace Ui
