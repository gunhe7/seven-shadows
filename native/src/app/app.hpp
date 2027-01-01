// 프로그램에만 있는 것: 전체 화면, 끝내기, 새 버전. 게임 코드는 globalThis.nativeApp 으로 쓴다
#pragma once
#include <string>

namespace App {
extern bool wide, focused; // 전체 화면인지, 창이 앞에 있는지
std::wstring home();       // 프로그램이 있는 폴더 (끝에 \)
void full(bool on), link(const std::string &url), quit();
void again(); // 끝내고 (새 버전으로) 다시 켠다
/** nativeApp 을 내놓는다. trial 은 새 버전 받기를 시험할 때만 */
void open(const char *trial);
/** nativeVault 를 내놓는다: 비밀번호를 지키는 계산 (src/vault.js 가 쓴다) */
void openVault();
} // namespace App
