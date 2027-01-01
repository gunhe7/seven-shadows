// 메뉴를 칠한다 (Direct2D). 문서의 요소를 크롬과 같은 차례와 방법으로 그린다
#pragma once
#include "text.hpp"
#include <d2d1_3.h>
#include <d2d1_1helper.h>
#include <d3d11_1.h>
#include <wincodec.h>

/** COM 물건의 손잡이 */
template <class T> struct Ref {
  T *p = nullptr;
  Ref() = default;
  Ref(T *q) : p(q) {}
  Ref(const Ref &o) : p(o.p) { if (p) p->AddRef(); }
  Ref(Ref &&o) noexcept : p(o.p) { o.p = nullptr; }
  Ref &operator=(Ref o) noexcept { std::swap(p, o.p); return *this; }
  ~Ref() { if (p) p->Release(); }
  T *operator->() const { return p; }
  T *get() const { return p; }
  T **out() { if (p) p->Release(); p = nullptr; return &p; }
  explicit operator bool() const { return p != nullptr; }
};

namespace Ui { struct El; }
namespace Draw {
/** 꾸러미의 그림. 작게 그릴 때 쓰는 반씩 줄인 것들도 함께 갖는다 */
struct Pic { int w = 0, h = 0; vector<Ref<ID2D1Bitmap1>> mip; };
extern Ref<ID3D11Device> d3d;
extern Ref<ID3D11DeviceContext> d3dc;
extern Ref<ID2D1Factory1> d2d;
extern Ref<ID2D1Device> dev;
/** 그리기 장치를 연다. 글꼴(Text::open)보다 뒤에 부른다 */
/** 장치를 다른 가닥에서 만들기 시작한다 (0.3초쯤 걸린다). open 이 기다렸다 쓴다 */
void ahead();
bool open(const Pack &pack, const char *maker = nullptr); // maker = 장면을 그리는 그래픽카드의 회사
/** 그림을 꺼낸다. who 를 알려 주면 큰 그림은 기다리지 않는다: 없다고 하고, 다 풀리면 who 를 다시 칠하게 한다 */
Pic *pic(const string &name, Ui::El *who = nullptr);
/** 곧 쓸 그림들을 다른 가닥에서 풀어 둔다. 앞의 것부터 */
void warm(const vector<string> &names);
/** 다 풀린 그림을 그래픽카드에 올린다. 장면마다 조금씩 */
void tend();
/** 푸는 가닥들을 멈춘다 */
void close();
extern void (*tell)(std::function<void()>); // 게임의 가닥에 맡기는 길
/** 점 그대로의 그림 (RGBA). 여럿이 함께 본다 */
using Dots = std::shared_ptr<const vector<u8>>;
/** 다른 가닥에서 점으로 풀고, 다 되면 게임의 가닥에서 done 을 부른다. dots 가 가져간다 */
void soon(const string &name, std::function<void()> done);
Dots dots(const string &name, int &w, int &h);
bool sizeOf(const string &name, int &w, int &h); // 풀지 않고 크기만
/** 게임이 그려 만든 그림을 이름으로 둔다 (BGRA, 투명도를 곱한 것). 점이 비면 지운다 */
void give(const string &name, int w, int h, vector<u8> px);
/** 꾸러미의 그림을 점으로 푼다 (커서와 아이콘에 쓴다) */
vector<u8> pixels(const string &name, int &w, int &h);
Ref<ID2D1DeviceContext> context();
/** 그래픽카드 없이 프로세서가 그리는 붓. 그린 것은 dots 에 남는다. 점을 꺼내도 그래픽카드를 기다리지 않는다 */
Ref<ID2D1DeviceContext> byHand(int w, int h, Ref<IWICBitmap> &dots);
Ref<ID2D1Bitmap1> canvas(int w, int h, const void *px = nullptr); // 그릴 수 있는 판
vector<u8> read(ID2D1Bitmap1 *b, int w, int h); // 판의 점 (BGRA)
} // namespace Draw

namespace Ui {
/** OpenGL 이 그린 그림판 가운데 메뉴에 섞지 않고 바로 얹어도 되는 것들과, 뒤를 흐리는 창들(misty). 그런 것이 있으면 메뉴를 그 앞과 뒤로 나누어 여러 판에 칠한다. 그림판이 바뀌어도 메뉴를 다시 칠하지 않아도 된다 */
const vector<El *> &split();
/** 문서를 칠한다. 고칠 곳(at)만 지우고 다시 그린다. 판은 나눈 수보다 하나 많아야 한다 */
void paint(const vector<ID2D1Bitmap1 *> &to, const vector<Rect> &at);
inline void paint(ID2D1Bitmap1 *to, const vector<Rect> &at) { paint(vector<ID2D1Bitmap1 *>{to}, at); }
Rect snapped(const El &e); // 그림판이 놓이는 자리 (점에 맞춘 것)
Ref<ID2D1PathGeometry1> path(const string &d, bool odd = false); // SVG 의 d 속성
Ref<ID2D1PathGeometry1> polygon(const vector<D2D1_POINT_2F> &p);
void glyphs(ID2D1DeviceContext *c, const Shaped &s, float x, float y, ID2D1Brush *b); // 글을 쓴다
Ref<ID2D1Geometry> outline(const Shaped &s);                                          // 글의 윤곽. 첫 글자의 밑줄 왼쪽 끝이 (0, 0)
/** 선 그림을 흰색으로 그린다. 어두운 색으로 칠한 곳은 뚫는다 */
void etch(ID2D1DeviceContext *c, const D2D1::Matrix3x2F &m, const El &svg, double w, double h);
Rect innerOf(const El &e); // 테두리와 안쪽 여백을 뺀 자리 (변형 없이)
} // namespace Ui
