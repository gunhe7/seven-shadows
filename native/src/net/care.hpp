// 프로그램을 돌보는 일: 새 버전 받기, 지우기
#pragma once
#include "net.hpp"
#include "web.hpp"

namespace Care {
extern const char *VERSION;
/** 새 버전. files 는 지금 가진 것과 달라 받아야 하는 것뿐이고, size 는 그 크기의 합 */
struct File { std::wstring to; string url, hash; };
struct News { string version; vector<string> notes; double size = 0; vector<File> files; bool altered = false; }; // altered = 새 버전이 아니라, 가진 파일이 원래 것과 다르다
/** 새 버전이 나와 있는지 묻는다. 없거나 인터넷이 없으면 값이 없다 */
Later<std::optional<News>> ask(std::wstring folder);
/** 새 버전을 받아 둔다. 도중에 그만두었거나 받지 못했으면 false */
Later<bool> take(std::wstring folder, News news, std::shared_ptr<Web::Flow> flow);
/** 받아 둔 새 버전이 있으면 바꿔 끼우고 새 프로그램을 켠다. true 면 이 프로그램은 바로 끝나야 한다 */
bool swap(const std::wstring &folder, void *one);
/** 이 폴더의 프로그램을 켠다. one = 하나만 켜지게 쥐고 있던 것 */
bool start(const std::wstring &folder, void *one);
/** 시험할 때: 진짜 주소 대신 볼 곳 */
void trial(const string &site);
/** 지우기: /uninstall 과 /remove. 다른 일로 켰으면 false */
bool remove(std::wstring line);
} // namespace Care
