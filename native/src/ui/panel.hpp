// 장면 위에 얹는 판: 메뉴와 글자(Direct2D)를 그려 OpenGL 의 화면에 합친다
#pragma once
#include "canvas.hpp"
#include "draw.hpp"
#include "gl.hpp"

/** Direct3D 와 OpenGL 이 함께 쓰는 그림 한 장 (panel.cpp) */
struct Glass {
  int w = 0, h = 0;
  Ref<ID3D11Texture2D> tx;
  Ref<ID2D1Bitmap1> bmp;
  GLuint tex = 0, fbo = 0;
  bool drawn = false; // OpenGL 이 그리고 Direct2D 가 읽는 판. size 보다 먼저 정한다
  void size(int w, int h);
  /** Direct2D 가 쓰기 전에 부른다 */
  void mine();
  /** OpenGL 이 쓰기 전에 부른다. at 은 바뀐 곳 (함께 쓰기가 안 되는 컴퓨터에서만 본다) */
  void theirs(const vector<Ui::Rect> &at);
  /** 그 번호의 그림을 가진 판 */
  static Glass *of(GLuint tex);
  ~Glass();
private:
  void *link = nullptr;
  bool lent = false;
  Ref<ID3D11Texture2D> copy;
  void alone(), dress();
};
namespace Panel {
void init(const Pack &pack);
extern int apart; // 시험할 때: 1 이면 판을 함께 쓸 수 없는 컴퓨터, 2 면 되는 듯하다가 안 되는 컴퓨터
/** 지금까지 화면에 그린 것을 네모(점) 안에서 흐린다. s = 흐린 정도(점), alpha = 흐린 것을 섞는 정도 */
void haze(const Ui::Rect &at, int w, int h, double s, double alpha);
/** 그림 한 장을 화면 가득 얹는다 (투명도를 미리 곱한 것) */
void lay(GLuint tex, double alpha = 1);
/** 그림을 화면의 네모(점)에 얹는다. H 는 화면의 높이, upright 는 Direct2D 가 그린 것 */
void hang(GLuint tex, const Ui::Rect &at, int H, double alpha, bool upright);
} // namespace Panel
