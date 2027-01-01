// 2D 그림판. 웹의 CanvasRenderingContext2D 와 같은 이름과 뜻을 쓴다. 글자와 선은 윈도우의 Direct2D 가 그린다 (paint.cpp)
#pragma once
#include "base.hpp"

/** 색. 0 에서 1, 곱하지 않은 투명도 */
struct Color { double r = 0, g = 0, b = 0, a = 1; };
/** CSS 로 적은 색: #rgb, #rrggbb, #rrggbbaa, rgb(), rgba(), transparent, white, black */
inline Color css(std::string_view s) {
  while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
  if (s.empty() || s == "transparent" || s == "none") return {0, 0, 0, 0};
  if (s == "white" || s == "#fff") return {1, 1, 1, 1};
  if (s == "black") return {0, 0, 0, 1};
  if (s[0] == '#') {
    const auto hex = [&](size_t i) { const char c = s[i]; return c <= '9' ? c - '0' : (c | 32) - 'a' + 10; };
    if (s.size() < 6) return {hex(1) / 15.0, hex(2) / 15.0, hex(3) / 15.0, s.size() > 4 ? hex(4) / 15.0 : 1};
    const auto two = [&](size_t i) { return (hex(i) * 16 + hex(i + 1)) / 255.0; };
    return {two(1), two(3), two(5), s.size() > 8 ? two(7) : 1};
  }
  double v[4] = {0, 0, 0, 1};
  size_t p = s.find('(');
  for (int i = 0; i < 4 && p != std::string_view::npos && p + 1 < s.size(); i++) {
    char b[24] = {};
    size_t n = 0;
    for (p++; p < s.size() && s[p] != ',' && s[p] != ')' && s[p] != '/'; p++) if (s[p] != ' ' && n < 23) b[n++] = s[p];
      else if (n && s[p] == ' ' && p + 1 < s.size() && s[p + 1] != ',' && s[p + 1] != '/' && s[p + 1] != ')' && s[p + 1] != ' ') break;
    v[i] = std::strtod(b, nullptr) / (i < 3 ? 255 : n && b[n - 1] == '%' ? 100 : 1);
    if (p >= s.size() || s[p] == ')') break;
  }
  return {v[0], v[1], v[2], v[3]};
}
