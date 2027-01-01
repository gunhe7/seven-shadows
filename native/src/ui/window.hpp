// 창 하나와 그 안의 OpenGL
#pragma once
#include "gl.hpp"

namespace Window {
extern HWND hwnd;
extern HDC dc;
extern HGLRC gl;
/** 창이 모니터의 아래로 더 나간 점의 수. OpenGL 은 아래부터 세므로 화면(0 번)에는 그만큼 위에 그린다 */
extern string card; // 그래픽카드와 드라이버의 이름
extern void (*loaded)(); // 시험할 때: 그리기 함수를 찾은 다음에 부른다
extern int lift;
/** 창을 만들고 OpenGL 4.3 을 붙인다. show 가 거짓이면 보이지 않는 창 (시험용) */
void open(const wchar_t *title, int w, int h, bool show, WNDPROC proc);
void present();
/** 화면이 바뀌는 때에 맞출지. 0 이면 기다리지 않는다 */
void vsync(int n);
} // namespace Window
