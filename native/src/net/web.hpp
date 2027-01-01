// 인터넷에 묻고 답을 받는 길: 웹 주소 부르기, 웹소켓, 해시와 무작위 값. 통신은 다른 가닥에서 하고 답은 게임의 가닥에서 받는다
#pragma once
#include <atomic>
#include "../ui/base.hpp"
#include "task.hpp"

namespace Web {
struct Reply { int status = 0; string body; };
/** 답을 받지 못하면 Fail("offline") */
Later<Reply> fetch(string url, std::optional<string> body = {}, vector<std::pair<string, string>> headers = {}, double ms = 12000);

/** 받는 동안 다른 가닥과 나눠 보는 것: 지금까지 받은 바이트, 그만두라는 말 */
struct Flow { std::atomic<int64_t> got{0}; std::atomic<bool> stop{false}; };
/** 큰 파일을 곧바로 적는다. 다 받아 해시까지 맞으면 true. to 에 같은 것이 이미 있으면 받지 않는다 */
Later<bool> save(string url, std::wstring to, string sha256, std::shared_ptr<Flow> flow);
/** 파일의 해시. 없으면 빈 글 */
Later<string> hash(std::wstring path);

/** 새 가닥에서 일을 맡긴다. 받는 것은 WinHTTP 의 이음. 프로그램이 끝나는 중이면 거짓 */
bool work(std::function<void(void *)> f);

struct Socket {
  std::function<void()> opened, closed; // closed 는 한 번만, 내가 닫으면 부르지 않는다
  std::function<void(const string &)> text;
  virtual ~Socket() = default;
  virtual void send(string s) = 0;
  virtual void close() = 0;
};
std::shared_ptr<Socket> socket(const string &url);

string sha256(std::string_view s); // 16진수
void luck(void *to, size_t n); // 짐작할 수 없는 무작위 값
string uuid();
extern bool sealed; // 시험할 때: 이 컴퓨터 밖으로는 나가지 않는다
extern unsigned short stand; // 시험할 때: 기록 서버(Firebase)를 대신하는 이 컴퓨터의 문
/** 게임이 끝난다: 하던 통신을 모두 그친다 */
void close();
} // namespace Web
