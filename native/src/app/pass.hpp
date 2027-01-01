// 배틀넷처럼, 게임은 SHADOW.net 에서 켠다
#pragma once
#include <string>

namespace Pass {
/** 이 게임을 SHADOW.net 이 켰는지, 또는 하던 게임이 새 버전으로 바뀌며 스스로 다시 켠 것인지. line = 켤 때 받은 말 */
bool good(std::wstring line);
/** 게임을 직접 켰을 때: 게임 대신 SHADOW.net 을 이 게임의 쪽으로 연다. SHADOW.net 이 없으면 받는 곳을 알려 준다 */
void away();
/** 하던 게임이 스스로 다시 켠다. 한 번만 쓸 수 있는 표를 쥐여 보낸다 */
bool again(const std::wstring &exe, const std::wstring &folder);
/** SHADOW.net 이 설치된 곳의 실행 파일. 없으면 빈 글. key = 설치할 때 적어 둔 자리 */
std::wstring net(const wchar_t *key);
bool open(const std::wstring &net);
} // namespace Pass
