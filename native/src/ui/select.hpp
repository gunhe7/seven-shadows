// 선택자와 규칙. dom.cpp 와 css.cpp 만 쓴다
#pragma once
#include <unordered_set>
#include "dom.hpp"

namespace Ui::Rules {
struct Complex;
struct Attr { string key, val; bool eq; char op = 0; };
struct Pseudo { string name; vector<Complex> of; int n = 0, a = 0; };
struct Compound { string tag, id, pseudo; vector<string> cls; vector<Attr> attrs; vector<Pseudo> pseudos; char comb = ' '; bool root = false; int b = 0; };
struct Complex { vector<Compound> parts; string pseudo; int weight = 0; };
extern std::unordered_set<string> sideNames, hasNames; // ~ 와 + 의 왼쪽, :has 안에 나오는 이름들
extern bool empties; // :empty 를 쓰는지
vector<Complex> parseList(string_view s);
const vector<Complex> &selector(string_view s); // 읽어 둔 것을 다시 쓴다
bool hits(const El &e, const Complex &c);
/** still: 마우스가 올라온 것(:hover, :active)은 따지지 않는다 */
bool hitsOne(const El &e, const Compound &c, bool still = false);
/** "이름: 값; ..." 을 나눈다 */
vector<std::pair<string, string>> pairs(string_view body);
bool hovers(const El &e); // 마우스가 올라오면 모습이 달라지는 요소인지
} // namespace Ui::Rules
