// 직접 잇는 줄이 길을 찾을 때 도움을 받는 서버들
#pragma once
#include "../ui/base.hpp"

namespace Net {
struct Helpers {
  string stun;         // 밖에서 보이는 내 주소를 알려 주는 곳
  vector<string> turn; // 바로 이을 수 없을 때 말을 건네주는 곳
  string user, pass;
  bool only = false; // 시험용: 이 컴퓨터 안에서만 잇는다
};
extern Helpers helpers;
extern double lossy, twisty; // 시험용: 이만큼을 일부러 잃어버리거나 망가뜨린다 (0..1)
} // namespace Net
