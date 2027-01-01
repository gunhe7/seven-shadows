#include "pass.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <tlhelp32.h>

namespace Pass {
using std::wstring;
constexpr const wchar_t *TITLE = L"SHADOWS", *ID = L"shadows", *NET = L"SHADOW.net.exe", *KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SHADOW.net", *AGAIN = L"/again ";
static wstring ticket(const wstring &mark) { return wstring(L"Local\\SHADOW.net.Pass.") + ID + L"." + mark; }

/** 나를 켠 프로그램의 파일 이름. 벌써 끝났으면 빈 글. 켜진 시각은 따지지 않는다: 그사이 컴퓨터의 시계가 뒤로 맞춰지면 바르게 켠 사람이 막힌다 */
static wstring maker() {
  wstring name;
  const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (all == INVALID_HANDLE_VALUE) return name;
  DWORD up = 0;
  PROCESSENTRY32W e{sizeof e};
  for (BOOL on = Process32FirstW(all, &e); on; on = Process32NextW(all, &e)) if (e.th32ProcessID == GetCurrentProcessId()) up = e.th32ParentProcessID;
  for (BOOL on = up && Process32FirstW(all, &e); on; on = Process32NextW(all, &e)) if (e.th32ProcessID == up) name = e.szExeFile;
  CloseHandle(all);
  return name;
}
bool good(wstring line) {
  while (!line.empty() && line.back() == L' ') line.pop_back();
  if (line.starts_with(AGAIN)) {
    const HANDLE h = OpenEventW(SYNCHRONIZE, FALSE, ticket(line.substr(wcslen(AGAIN))).c_str());
    const bool fresh = h && WaitForSingleObject(h, 0) == WAIT_OBJECT_0; // 기다리고 나면 꺼진다. 그래서 표 하나로 한 번만 켜진다
    if (h) CloseHandle(h);
    if (fresh) return true;
  }
  return CompareStringOrdinal(maker().c_str(), -1, NET, -1, TRUE) == CSTR_EQUAL;
}

wstring net(const wchar_t *key) {
  wchar_t b[1024];
  DWORD size = sizeof b;
  wstring dir = RegGetValueW(HKEY_CURRENT_USER, key, L"InstallLocation", RRF_RT_REG_SZ, nullptr, b, &size) == ERROR_SUCCESS ? b : L"";
  while (!dir.empty() && dir.back() == L'\\') dir.pop_back();
  const wstring exe = dir + L"\\" + NET;
  return dir.size() > 3 && GetFileAttributesW(exe.c_str()) != INVALID_FILE_ATTRIBUTES ? exe : L"";
}
/** 늘 관리자 권한으로 켜라고 해 둔 프로그램은 윈도우가 먼저 묻는다. 아니라고 했으면 더 말하지 않는다 */
static bool asked(const wstring &exe, const wstring &more, const wstring &folder) {
  SHELLEXECUTEINFOW s{sizeof s};
  s.fMask = SEE_MASK_NOASYNC, s.lpVerb = L"open", s.lpFile = exe.c_str(), s.lpParameters = more.c_str(), s.lpDirectory = folder.c_str(), s.nShow = SW_SHOWNORMAL;
  return ShellExecuteExW(&s) || GetLastError() == ERROR_CANCELLED;
}
static bool run(const wstring &exe, const wstring &more, const wstring &folder, HANDLE give) {
  STARTUPINFOW s{sizeof s};
  PROCESS_INFORMATION p{};
  wstring line = L"\"" + exe + L"\" " + more;
  if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &s, &p)) return GetLastError() == ERROR_ELEVATION_REQUIRED && !give && asked(exe, more, folder);
  HANDLE there = nullptr;
  if (give) DuplicateHandle(GetCurrentProcess(), give, p.hProcess, &there, 0, FALSE, DUPLICATE_SAME_ACCESS); // 내가 먼저 끝나도 표가 사라지지 않게
  AllowSetForegroundWindow(p.dwProcessId), CloseHandle(p.hThread), CloseHandle(p.hProcess);
  return true;
}
bool open(const wstring &net) { return !net.empty() && run(net, wstring(L"/open ") + ID, net.substr(0, net.find_last_of(L'\\')), nullptr); }
void away() {
  const wstring exe = net(KEY);
  if (open(exe)) return;
  if (!exe.empty()) { MessageBoxW(nullptr, L"SHADOWS는 SHADOW.net에서 켭니다.\nSHADOW.net을 켜지 못했습니다. 시작 메뉴에서 SHADOW.net을 먼저 켜 주세요.", TITLE, MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND); return; }
  if (MessageBoxW(nullptr, L"SHADOWS는 SHADOW.net에서 켭니다.\n이 컴퓨터에서 SHADOW.net을 찾지 못했습니다. 홈페이지에서 받을까요?", TITLE, MB_YESNO | MB_ICONINFORMATION | MB_SETFOREGROUND) == IDYES) ShellExecuteW(nullptr, L"open", L"https://gunhe7.github.io/shadow/#net", nullptr, nullptr, SW_SHOWNORMAL);
}
bool again(const wstring &exe, const wstring &folder) {
  unsigned char b[16]{};
  BCryptGenRandom(nullptr, b, sizeof b, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
  wstring mark;
  for (const unsigned char c : b) mark += L"0123456789abcdef"[c >> 4], mark += L"0123456789abcdef"[c & 15];
  const HANDLE h = CreateEventW(nullptr, FALSE, TRUE, ticket(mark).c_str());
  const bool on = run(exe, AGAIN + mark, folder, h);
  if (h) CloseHandle(h);
  return on;
}
} // namespace Pass
