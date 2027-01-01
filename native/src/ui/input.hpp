// 메뉴에 손대기: 마우스 아래의 요소 찾기, 누르기, 굴리기, 글 넣기, 그리고 타이머
#pragma once
#include "dom.hpp"

namespace Ui {
/** 게임 코드의 귀. at 이 비면 where: 1 문서 2 창 */
extern void (*heard)(El *at, int where, Event &ev, bool capture);
bool dragging();
// ------------------------------------------------ 창이 부르는 것
/** 마우스가 움직였다. dx dy 는 실제로 움직인 정도 */
void moved(double x, double y, double dx = 0, double dy = 0);
void pressed(int button, double x, double y, int clicks = 1);
void released(int button, double x, double y);
void turned(double delta); // 휠. 아래로 굴리면 양수
void away(); // 마우스가 창을 떠났거나 창이 뒤로 갔다
/** 키. code 는 웹의 이름(KeyW, Digit1, Escape). 게임이 가져갔으면 거짓 */
bool keyed(bool down, const string &code, bool repeat, bool shift, bool ctrl, bool alt);
void typed(const std::wstring &s);          // 글자가 들어왔다
void composed(const std::wstring &s);       // 한글을 짓는 중
bool writing();                             // 글 칸에 글을 쓰는 중인지
bool hangul();                              // 그 칸에 한글을 쓸 수 있는지
bool caret(double &x, double &y, double &h); // 글자 막대의 자리 (한글 창을 놓을 곳)
/** 한 장면마다: 타이머, 굴림, 깜박임, 마우스 아래의 요소 */
void pulse(double ms);
/** 지금 보여 줄 커서 (스타일에 적힌 그대로) */
const string &cursor();
string clipboard();
bool clipboard(const string &s); // 베껴 둔다
extern void *window; // HWND

// ------------------------------------------------ 게임이 부르는 것
/** 문서 전체에서 듣는다. first 면 요소보다 먼저 듣는다. 돌려주는 번호로 그만둔다 */
int listen(string_view type, Hear f, bool first = false);
void unlisten(int id);
void tell(El &e, const char *type, double x = 0, double y = 0); // 번지지 않는 사건
void shout(Event &ev); // 문서 전체의 사건 (blur 등)
void focus(El *e, bool ring = false);
void pickAll(El &e);
void put(El &e, string_view value); // input 의 값을 바꾼다
double mouseX(), mouseY();
int buttons(); // 1 왼쪽 2 오른쪽 4 가운데

int after(double ms, std::function<void()> f); // setTimeout
int every(double ms, std::function<void()> f); // setInterval
void cancel(int id);
double upcoming(); // 가장 이른 타이머의 때
bool gliding();    // 굴리는 중인지
/** 다음에 화면을 그리기 전에 한 번 */
void soon(std::function<void()> f);
} // namespace Ui
