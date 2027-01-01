// SHADOWS 공용 원판을 제 캔버스에 혼자 그린다 (게임 방법 창, 그림 굽기 도구). 원판의 몸은 wheel.hpp.
// 빌드: npm run build:3d  (결과물 src/wheel.wasm 은 저장소에 함께 둔다). 부르는 쪽은 src/wheel3d.js.
#ifndef EXPORT
#define EXPORT(name) extern "C" __attribute__((export_name(#name)))
#endif
#include "wheel.hpp"

static wh::Cam cam;
static float width = 1, height = 1;
constexpr float ELEV = 57 * PI / 180, FOV = 22.0f * PI / 180, DIST = 6.05f;

EXPORT(init) void init() { wh::init(0); }
EXPORT(resize) void resize(float w, float h) {
  width = w, height = h;
  V3 at = {0, -.03f, .030f}; // 앞쪽이 가까워 크게 보이므로 화면 가운데를 살짝 앞으로
  M4 V = lookAt(V3{0, sinf(ELEV) * DIST, cosf(ELEV) * DIST} + at, at, {0, 1, 0});
  float t = tanf(FOV * .5f), a = w / h, k = 1.085f / a; // 가로가 좁으면 물러나는 대신 화각을 넓힌다
  cam = {perspective(2 * atanf(t * fmaxf(1, k)), a, 1, 20) * V, V, {0, 0, DIST}};
  cam.R.m[12] = cam.R.m[13] = cam.R.m[14] = 0;
}
/** 한 장. 움직이는 중이면 1 */
EXPORT(frame) int frame(float dt, int pw, int ph) {
  bool moving = wh::step(dt);
  glBindFramebuffer(GL_FRAMEBUFFER, 0), glViewport(pw, ph);
  glDepthMask(1), glClear(0, 0, 0, 0, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  wh::draw(cam);
  return moving ? 1 : 0;
}
EXPORT(wh_places) float* wh_places() { return wh::places(cam, height / width); }
