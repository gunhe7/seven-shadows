// 비밀번호를 지키는 계산 (globalThis.nativeVault). 게임 코드는 src/vault.js 로 쓴다. SHADOW.net, Soul of Shadows 와 같은 계산이다
//   - 비밀번호에서 두 값을 뽑는다. 하나(auth)는 서버에 로그인할 때, 하나(key)는 게임 계정을 여는 값을 잠글 때 쓴다.
//     서버에는 auth 만 가므로, 서버를 들여다보는 사람도 잠근 것을 열 수 없다. 일부러 오래 걸리는 계산이라 하나씩 넣어 보며 맞히기 어렵다.
#include "app.hpp"
#include "../host/host.hpp"
#include "../net/web.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>

namespace App {
using Bin = std::vector<u8>;
constexpr int TAG = 16, NONCE = 12;
static string hexOf(const u8 *p, size_t n) { string o; for (size_t i = 0; i < n; i++) o += "0123456789abcdef"[p[i] >> 4], o += "0123456789abcdef"[p[i] & 15]; return o; }
static Bin binOf(const string &hex) {
  const auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0; };
  Bin b;
  for (size_t i = 0; i + 1 < hex.size(); i += 2) b.push_back((u8)(digit(hex[i]) << 4 | digit(hex[i + 1])));
  return b;
}
static string armor(const Bin &b) {
  DWORD n = 0;
  CryptBinaryToStringA(b.data(), (DWORD)b.size(), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &n);
  string s(n, 0);
  CryptBinaryToStringA(b.data(), (DWORD)b.size(), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, s.data(), &n), s.resize(n);
  return s;
}
static Bin bare(const string &s) {
  DWORD n = 0;
  if (!CryptStringToBinaryA(s.data(), (DWORD)s.size(), CRYPT_STRING_BASE64, nullptr, &n, nullptr, nullptr)) return {};
  Bin b(n);
  CryptStringToBinaryA(s.data(), (DWORD)s.size(), CRYPT_STRING_BASE64, b.data(), &n, nullptr, nullptr), b.resize(n);
  return b;
}
static string hmac(const u8 *key, size_t n, std::string_view say) { u8 d[32]{}; BCryptHash(BCRYPT_HMAC_SHA256_ALG_HANDLE, (PUCHAR)key, (ULONG)n, (PUCHAR)say.data(), (ULONG)say.size(), d, 32); return hexOf(d, 32); }

/** AES-256-GCM. 여는 쪽에서 한 글자라도 다르면 아무것도 내주지 않는다 */
static bool cipher(bool shut, const Bin &key, const string &label, const u8 *nonce, u8 *tag, const Bin &in, Bin &out) {
  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_KEY_HANDLE k = nullptr;
  bool ok = false;
  if (key.size() == 32 && BCryptOpenAlgorithmProvider(&alg, BCRYPT_AES_ALGORITHM, nullptr, 0) >= 0 &&
      BCryptSetProperty(alg, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM, sizeof BCRYPT_CHAIN_MODE_GCM, 0) >= 0 &&
      BCryptGenerateSymmetricKey(alg, &k, nullptr, 0, (PUCHAR)key.data(), 32, 0) >= 0) {
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO m;
    BCRYPT_INIT_AUTH_MODE_INFO(m);
    m.pbNonce = (PUCHAR)nonce, m.cbNonce = NONCE, m.pbTag = tag, m.cbTag = TAG, m.pbAuthData = (PUCHAR)label.data(), m.cbAuthData = (ULONG)label.size();
    ULONG n = 0;
    out.assign(in.size(), 0);
    ok = (shut ? BCryptEncrypt(k, (PUCHAR)in.data(), (ULONG)in.size(), &m, nullptr, 0, out.data(), (ULONG)out.size(), &n, 0) : BCryptDecrypt(k, (PUCHAR)in.data(), (ULONG)in.size(), &m, nullptr, 0, out.data(), (ULONG)out.size(), &n, 0)) >= 0;
  }
  if (k) BCryptDestroyKey(k);
  if (alg) BCryptCloseAlgorithmProvider(alg, 0);
  return ok;
}
static V seal(const string &key, const string &text, const string &label) {
  Bin b(NONCE + TAG), out;
  Web::luck(b.data(), NONCE);
  if (!cipher(true, binOf(key), label, b.data(), b.data() + NONCE, Bin(text.begin(), text.end()), out)) return nullptr;
  b.insert(b.end(), out.begin(), out.end());
  return V(armor(b));
}
static V unseal(const string &key, const string &boxed, const string &label) {
  Bin b = bare(boxed), out;
  if (b.size() < NONCE + TAG || !cipher(false, binOf(key), label, b.data(), b.data() + NONCE, Bin(b.begin() + NONCE + TAG, b.end()), out)) return nullptr;
  return V(string(out.begin(), out.end()));
}
/** derive(비밀번호, 소금, 되풀이) -> {auth, key}. 다른 가닥에서 계산해 화면이 멈추지 않는다 */
static V derive(const A &a) {
  V out;
  Web::promised(out);
  const Keep done = out;
  const auto say = [done](string auth, string key) { Web::post([=] { settle(static_cast<Promise *>(done.get().c()), auth.empty() ? V(nullptr) : obj({{A_auth, V(auth)}, {A_key, V(key)}})), Web::flush(); }); };
  string word = str(a[0]);
  const string salt = str(a[1]);
  const ULONGLONG rounds = (ULONGLONG)std::max(1.0, num(a[2]));
  if (!Web::work([=](void *) mutable {
    u8 k[32]{};
    const bool ok = BCryptDeriveKeyPBKDF2(BCRYPT_HMAC_SHA256_ALG_HANDLE, (PUCHAR)word.data(), (ULONG)word.size(), (PUCHAR)salt.data(), (ULONG)salt.size(), rounds, k, 32, 0) >= 0;
    SecureZeroMemory(word.data(), word.size());
    say(ok ? hmac(k, 32, "auth").substr(0, 48) : "", ok ? hmac(k, 32, "vault") : ""), SecureZeroMemory(k, 32);
  })) say("", "");
  return out;
}
void openVault() {
  offer("nativeVault", obj({
    {A_derive, fn(derive)},
    {A_seal, fn([](const A &a) -> V { return seal(str(a[0]), str(a[1]), str(a[2])); })},   // seal(열쇠, 글, 이름표). 이름표가 다르면 열리지 않는다
    {A_unseal, fn([](const A &a) -> V { return unseal(str(a[0]), str(a[1]), str(a[2])); })}, // 열지 못하면 null
  }));
}
} // namespace App
