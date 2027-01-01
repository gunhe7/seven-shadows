// 새 버전 받기, 지우기
#include "care.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

namespace Care {
using std::wstring;
const char *VERSION = "1.0.0"; // 내보낼 때마다 올린다 (native/tools/app/build.ps1 이 여기서 읽는다)
constexpr const wchar_t *TITLE = L"SHADOWS", *EXE = L"SHADOWS.exe", *PAK = L"game.pak", *KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SHADOWS-Hex";
static bool exists(const wstring &p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static vector<wstring> files(const wstring &dir, const wchar_t *what) {
  vector<wstring> l;
  WIN32_FIND_DATAW d;
  const HANDLE h = FindFirstFileW((dir + what).c_str(), &d);
  if (h == INVALID_HANDLE_VALUE) return l;
  do if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) l.push_back(dir + d.cFileName); while (FindNextFileW(h, &d));
  FindClose(h);
  return l;
}
/** 폴더와 그 안의 것을 모두 지운다. 이어 붙인 폴더(junction)는 따라 들어가지 않는다 */
static void wipe(const wstring &dir) {
  WIN32_FIND_DATAW d;
  const HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &d);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    const wstring n = d.cFileName, p = dir + L"\\" + n;
    if (n == L"." || n == L"..") continue;
    if (d.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
    if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW(p.c_str());
    else if (d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) RemoveDirectoryW(p.c_str());
    else wipe(p);
  } while (FindNextFileW(h, &d));
  FindClose(h), RemoveDirectoryW(dir.c_str());
}

// ------------------------------------------------ 새 버전. 목록(app.json)의 버전이 높으면 게임이 창을 띄운다. 누르면 바뀐 파일만 next 폴더에 받고, 게임을 끝내며 바꿔 끼운 다음 새것을 켠다
static string site = "https://gunhe7.github.io/seven-shadows/app.json", from = "https://github.com/gunhe7/seven-shadows/releases/download/";
void trial(const string &s) { site = s + "app.json", from = s; }
bool start(const wstring &folder, void *one) {
  if (one) CloseHandle((HANDLE)one);
  STARTUPINFOW s{sizeof s};
  PROCESS_INFORMATION p{};
  const wstring mine = folder + EXE;
  wstring line = L"\"" + mine + L"\"";
  if (!CreateProcessW(mine.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &s, &p)) return false;
  AllowSetForegroundWindow(p.dwProcessId), CloseHandle(p.hThread), CloseHandle(p.hProcess);
  return true;
}
/** 다른 프로그램(백신 따위)이 잠깐 쥐고 있을 수 있어 조금 기다려 가며 옮긴다 */
static bool put(const wstring &a, const wstring &b) {
  for (int i = 0; i < 20; i++) { if (MoveFileExW(a.c_str(), b.c_str(), MOVEFILE_REPLACE_EXISTING)) return true; Sleep(100); }
  return false;
}
bool swap(const wstring &folder, void *one) {
  const wstring next = folder + L"next\\", mine = folder + EXE, was = folder + L"old.exe";
  DeleteFileW(was.c_str());
  if (!exists(next + L"ready")) return false;
  const bool fresh = exists(next + EXE);
  if (fresh) { // 켜져 있는 프로그램은 지울 수 없지만 이름은 바꿀 수 있다
    if (!put(mine, was)) return false;
    if (!put(next + EXE, mine)) { put(was, mine); return false; }
  }
  if (exists(next + PAK) && !put(next + PAK, folder + PAK)) { // 하나라도 못 바꾸면 모두 되돌린다. 다음에 켤 때 다시 한다
    if (fresh) put(mine, next + EXE), put(was, mine);
    return false;
  }
  wipe(folder + L"next");
  if (fresh) start(folder, one);
  return fresh;
}
static vector<int> parts(const string &v) { vector<int> n; for (const char *p = v.c_str(); *p;) { char *e; n.push_back((int)strtol(p, &e, 10)); p = e == p ? p + 1 : *e ? e + 1 : e; } return n; }
Later<std::optional<News>> ask(wstring folder) {
  string body;
  try { const Web::Reply r = co_await Web::fetch(site); if (r.status == 200) body = r.body; } catch (const Fail &) { /* 인터넷이 없으면 가진 것으로 한다 */ }
  const Json j = Json::parse(body);
  News n;
  n.version = j["version"].str;
  if (parts(n.version) < parts(VERSION)) co_return std::nullopt;
  static bool seen = false; // 가진 파일은 켤 때 한 번만 본다
  if ((n.altered = parts(n.version) == parts(VERSION)) && std::exchange(seen, true)) co_return std::nullopt;
  for (const Json &t : j["notes"].arr) if (n.notes.size() < 8 && !t.str.empty()) n.notes.push_back(t.str);
  for (const Json &f : j["files"].arr) {
    const string name = f["name"].str, url = f["url"].str, hash = f["sha256"].str;
    const wchar_t *to = name == "game.pak" ? PAK : name == "SHADOWS.exe" ? EXE : nullptr;
    if (!to || !url.starts_with(from) || hash.size() != 64) co_return std::nullopt; // 우리 것이 아니면 받지 않는다
    if (co_await Web::hash(folder + to) != hash) n.files.push_back({to, url, hash}), n.size += f["size"].n();
  }
  if (n.files.empty()) co_return std::nullopt;
  co_return n;
}
Later<bool> take(wstring folder, News n, std::shared_ptr<Web::Flow> flow) {
  const wstring next = folder + L"next\\", ready = next + L"ready";
  CreateDirectoryW(next.c_str(), nullptr), DeleteFileW(ready.c_str());
  for (const wchar_t *f : {EXE, PAK}) { bool want = false; for (const File &q : n.files) want |= q.to == f; if (!want) DeleteFileW((next + f).c_str()); } // 지난번에 받다 만 다른 버전의 것
  for (const File &f : n.files) if (!co_await Web::save(f.url, next + f.to, f.hash, flow) || flow->stop) co_return false;
  FILE *f = _wfopen(ready.c_str(), L"wb");
  co_return f && fclose(f) == 0;
}

// ------------------------------------------------ 지우기. 설치할 때 넣은 것만 지운다
static wstring value(const wchar_t *name) { wchar_t b[1024]; DWORD n = sizeof b; return RegGetValueW(HKEY_CURRENT_USER, KEY, name, RRF_RT_REG_SZ, nullptr, b, &n) == ERROR_SUCCESS ? b : L""; }
static bool same(const wstring &a, const wstring &b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL; }
/** 이 게임을 여는 바로 가기만 지운다 */
static void shortcuts(const wstring &exe) {
  for (const KNOWNFOLDERID &id : {FOLDERID_Desktop, FOLDERID_Programs}) {
    PWSTR p = nullptr;
    if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &p))) continue;
    const wstring dir = wstring(p) + L"\\";
    CoTaskMemFree(p);
    for (const wstring &f : files(dir, L"SHADOWS*.lnk")) {
      IShellLinkW *l = nullptr;
      IPersistFile *file = nullptr;
      wchar_t to[MAX_PATH * 2]{};
      if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)))) {
        if (SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&file)))) { if (SUCCEEDED(file->Load(f.c_str(), STGM_READ))) l->GetPath(to, (int)std::size(to), nullptr, SLGP_RAWPATH); file->Release(); }
        l->Release();
      }
      if (same(to, exe)) DeleteFileW(f.c_str());
    }
  }
}
static void erase(wstring dir) {
  while (!dir.empty() && dir.back() == L'\\') dir.pop_back();
  const wstring exe = dir + L"\\" + EXE;
  if (dir.size() < 4 || !exists(exe) || !exists(dir + L"\\" + PAK)) return;
  bool gone = false;
  for (int i = 0; i < 40 && !gone; i++) if (!(gone = DeleteFileW(exe.c_str()))) Sleep(250);
  if (!gone) { MessageBoxW(nullptr, L"게임이 켜져 있어 지우지 못했습니다. 게임을 끄고 다시 해 주세요.", TITLE, MB_ICONINFORMATION); return; }
  for (const wchar_t *f : {PAK, L"old.exe", L"licenses.txt"}) DeleteFileW((dir + L"\\" + f).c_str());
  wipe(dir + L"\\next"), shortcuts(exe);
  if (same(value(L"InstallLocation"), dir)) RegDeleteTreeW(HKEY_CURRENT_USER, KEY);
  if (exists(dir + L"\\data") && MessageBoxW(nullptr, L"저장한 이름, 설정, 전적도 지울까요?\n다시 설치해서 이어서 하려면 '아니요'를 누르세요.", TITLE, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) wipe(dir + L"\\data");
  RemoveDirectoryW(dir.c_str()); // 비었을 때만 지워진다
  MessageBoxW(nullptr, L"SHADOWS를 지웠습니다.", TITLE, MB_ICONINFORMATION);
}
bool remove(wstring line) {
  while (!line.empty() && line.back() == L' ') line.pop_back(); // 어떤 프로그램은 끝에 빈칸을 붙여 켠다
  if (line.starts_with(L"/remove \"") && line.back() == L'"') { erase(line.substr(9, line.size() - 10)); return true; }
  if (line != L"/uninstall") return false;
  if (MessageBoxW(nullptr, L"SHADOWS를 이 컴퓨터에서 지울까요?", TITLE, MB_YESNO | MB_ICONQUESTION) != IDYES) return true;
  wchar_t me[MAX_PATH * 4], tmp[MAX_PATH + 1]; // 켜져 있는 파일은 스스로를 지울 수 없어 사본이 지운다
  GetModuleFileNameW(nullptr, me, (DWORD)std::size(me)), GetTempPathW(MAX_PATH, tmp);
  const wstring from = me, dir = from.substr(0, from.find_last_of(L'\\')), copy = wstring(tmp) + L"SHADOWS-remove.exe";
  if (!CopyFileW(me, copy.c_str(), FALSE)) return true;
  STARTUPINFOW s{sizeof s};
  PROCESS_INFORMATION p{};
  wstring cmd = L"\"" + copy + L"\" /remove \"" + dir + L"\"";
  if (CreateProcessW(copy.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, tmp, &s, &p)) CloseHandle(p.hThread), CloseHandle(p.hProcess);
  return true;
}
} // namespace Care
