// 게임이 SHADOW.net 을 거쳐 켜졌는지 알아보는 것(pass.cpp)을 시험하는 작은 프로그램. 이름을 바꿔 가며 켜는 쪽도 되고 게임도 된다 (native/test/pass.mjs)
//   run <프로그램> [말...]  그것을 켜고 끝나기를 기다린다      again  스스로를 다시 켜고 바로 끝난다
//   net <등록 자리>  설치된 SHADOW.net 을 찾아 이 게임의 쪽으로 연다      그 밖: 켜도 되는지를 적는다
#include "pass.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <algorithm>
#include <cstdio>
#include <windows.h>
using std::wstring;
static void note(const wstring &s) { if (FILE *f = _wfopen(_wgetenv(L"PASS_LOG"), L"ab")) fprintf(f, "%ls\n", s.c_str()), fclose(f); }
int wmain(int n, wchar_t **a) {
  wchar_t me[MAX_PATH * 4];
  GetModuleFileNameW(nullptr, me, (DWORD)std::size(me));
  const wstring exe = me, folder = exe.substr(0, exe.find_last_of(L'\\') + 1), what = n > 1 ? a[1] : L"";
  wstring line = GetCommandLineW();
  line = line[0] == L'"' ? line.substr(line.find(L'"', 1) + 1) : line.substr(std::min(line.find(L' '), line.size()));
  while (!line.empty() && line[0] == L' ') line.erase(0, 1);
  if (what == L"run") {
    STARTUPINFOW s{sizeof s};
    PROCESS_INFORMATION p{};
    wstring more = L"\"" + wstring(a[2]) + L"\"";
    for (int i = 3; i < n; i++) more += L" " + wstring(a[i]);
    if (!CreateProcessW(a[2], more.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) return 1;
    WaitForSingleObject(p.hProcess, 20000);
    return 0;
  }
  if (what == L"again") return Pass::again(exe, folder) ? 0 : 1;
  if (what == L"net") {
    const wstring at = Pass::net(a[2]);
    note(L"net " + (at.empty() ? L"-" : at.substr(at.find_last_of(L'\\') + 1)));
    if (!at.empty()) Pass::open(at);
    return 0;
  }
  const wchar_t *nap = _wgetenv(L"PASS_NAP");
  if (nap) Sleep((DWORD)_wtoi(nap)); // 켠 쪽이 먼저 끝나게
  note((Pass::good(line) ? L"1 " : L"0 ") + line);
  if (nap) note(Pass::good(line) ? L"1 twice" : L"0 twice"); // 표가 아직 살아 있을 때 또 쓴다
  return 0;
}
