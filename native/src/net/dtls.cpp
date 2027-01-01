// 잠금 (DTLS 1.2). 암호는 윈도우의 Schannel 이 맡는다
#include "line.hpp"
#include <bcrypt.h>
#include <chrono>
#include <ncrypt.h>
#define SCHANNEL_USE_BLACKLISTS
#include <winternl.h>
#include <schannel.h>
#ifndef SECPKG_ATTR_DTLS_MTU
#define SECPKG_ATTR_DTLS_MTU 34
#endif
#ifndef SP_PROT_DTLS1_2_SERVER
#define SP_PROT_DTLS1_2_SERVER 0x00040000
#define SP_PROT_DTLS1_2_CLIENT 0x00080000
#endif
#ifndef SEC_I_MESSAGE_FRAGMENT
#define SEC_I_MESSAGE_FRAGMENT ((SECURITY_STATUS)0x00090364L)
#endif

namespace Net {
void dice(void *p, size_t n) { BCryptGenRandom(nullptr, (PUCHAR)p, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG); }
double nowMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static string printOf(PCCERT_CONTEXT c) {
  u8 h[32];
  if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, c->pbCertEncoded, c->cbCertEncoded, h, sizeof h) < 0) return "";
  string o;
  for (const u8 b : h) { if (!o.empty()) o += ':'; o += "0123456789ABCDEF"[b >> 4], o += "0123456789ABCDEF"[b & 15]; }
  return o;
}
const Paper &paper() {
  static const Paper p = [] {
    Paper q;
    NCRYPT_PROV_HANDLE prov = 0;
    NCRYPT_KEY_HANDLE key = 0;
    const wchar_t *name = L"SHADOWS.Line"; // Schannel 은 이름이 있는 열쇠만 쓸 수 있다
    if (NCryptOpenStorageProvider(&prov, MS_KEY_STORAGE_PROVIDER, 0)) return q;
    if (NCryptOpenKey(prov, &key, name, 0, NCRYPT_SILENT_FLAG)) {
      if (NCryptCreatePersistedKey(prov, &key, BCRYPT_ECDSA_P256_ALGORITHM, name, 0, 0) || NCryptFinalizeKey(key, NCRYPT_SILENT_FLAG)) { NCryptFreeObject(prov); return q; }
    }
    u8 subject[64];
    DWORD size = sizeof subject;
    CertStrToNameW(X509_ASN_ENCODING, L"CN=WebRTC", CERT_X500_NAME_STR, nullptr, subject, &size, nullptr);
    CERT_NAME_BLOB who{size, subject};
    CRYPT_KEY_PROV_INFO info{};
    info.pwszContainerName = (wchar_t *)name, info.pwszProvName = (wchar_t *)MS_KEY_STORAGE_PROVIDER;
    CRYPT_ALGORITHM_IDENTIFIER how{};
    how.pszObjId = (char *)szOID_ECDSA_SHA256;
    FILETIME t;
    GetSystemTimeAsFileTime(&t);
    ULARGE_INTEGER a{{t.dwLowDateTime, t.dwHighDateTime}}, b = a;
    a.QuadPart -= 864000000000ull, b.QuadPart += 30 * 864000000000ull;
    FILETIME fa{a.LowPart, a.HighPart}, fb{b.LowPart, b.HighPart};
    SYSTEMTIME from, to;
    FileTimeToSystemTime(&fa, &from), FileTimeToSystemTime(&fb, &to);
    q.cert = CertCreateSelfSignCertificate(key, &who, 0, &info, &how, &from, &to, nullptr);
    if (q.cert) q.print = printOf(q.cert);
    NCryptFreeObject(key), NCryptFreeObject(prov);
    return q;
  }();
  return p;
}

Dtls::~Dtls() { if (hasCtx) DeleteSecurityContext(&ctx); if (hasCred) FreeCredentialsHandle(&cred); }
void Dtls::start(bool srv) {
  server = srv;
  SCHANNEL_CRED c{};
  c.dwVersion = SCHANNEL_CRED_VERSION;
  PCCERT_CONTEXT mine = paper().cert;
  if (!mine) { dead = true; return; }
  c.cCreds = 1, c.paCred = &mine;
  c.grbitEnabledProtocols = server ? SP_PROT_DTLS1_2_SERVER : SP_PROT_DTLS1_2_CLIENT;
  c.dwFlags = SCH_USE_STRONG_CRYPTO | (server ? SCH_CRED_NO_SYSTEM_MAPPER : SCH_CRED_MANUAL_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS); // 증명서는 지문으로 직접 확인한다
  if (AcquireCredentialsHandleW(nullptr, (wchar_t *)UNISP_NAME_W, server ? SECPKG_CRED_INBOUND : SECPKG_CRED_OUTBOUND, nullptr, &c, nullptr, nullptr, &cred, nullptr) != SEC_E_OK) { dead = true; return; }
  hasCred = true;
  if (!server) step("");
}
void Dtls::step(string in) {
  static u8 where[16] = {2, 0}; // 서버의 쿠키에 섞이는 상대의 주소. 길은 이미 ICE 가 확인했으므로 늘 같은 것을 준다
  bool first = true; // 이번에 받은 것에 처음 답한다
  for (int guard = 0; guard < 64 && !dead && !done; guard++) {
    SecBuffer ib[3] = {{(ULONG)in.size(), SECBUFFER_TOKEN, in.data()}, {0, SECBUFFER_EMPTY, nullptr}, {0, SECBUFFER_EMPTY, nullptr}}, ob[2] = {{0, SECBUFFER_TOKEN, nullptr}, {0, SECBUFFER_ALERT, nullptr}};
    if (server) ib[1] = {sizeof where, SECBUFFER_EXTRA, where};
    SecBufferDesc id{SECBUFFER_VERSION, 3, ib}, od{SECBUFFER_VERSION, 2, ob};
    ULONG attr = 0;
    SECURITY_STATUS st;
    if (server) st = AcceptSecurityContext(&cred, hasCtx ? &ctx : nullptr, &id, ASC_REQ_DATAGRAM | ASC_REQ_MUTUAL_AUTH | ASC_REQ_CONFIDENTIALITY | ASC_REQ_REPLAY_DETECT | ASC_REQ_SEQUENCE_DETECT | ASC_REQ_EXTENDED_ERROR | ASC_REQ_ALLOCATE_MEMORY, 0, &ctx, &od, &attr, nullptr);
    else st = InitializeSecurityContextW(&cred, hasCtx ? &ctx : nullptr, (wchar_t *)L"WebRTC", ISC_REQ_DATAGRAM | ISC_REQ_CONFIDENTIALITY | ISC_REQ_REPLAY_DETECT | ISC_REQ_SEQUENCE_DETECT | ISC_REQ_EXTENDED_ERROR | ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_USE_SUPPLIED_CREDS | ISC_REQ_MANUAL_CRED_VALIDATION, 0, 0, hasCtx ? &id : nullptr, 0, &ctx, &od, &attr, nullptr);
    if (getenv("SHADOWS_RTC")) fprintf(stderr, "dtls %s in %zu -> %08lx out %lu extra %lu/%lu %lu/%lu\n", server ? "S" : "C", in.size(), (unsigned long)st, ob[0].cbBuffer, ib[1].BufferType, ib[1].cbBuffer, ib[2].BufferType, ib[2].cbBuffer);
    const bool good = st == SEC_E_OK || st == SEC_I_CONTINUE_NEEDED || st == SEC_I_MESSAGE_FRAGMENT || st == SEC_I_COMPLETE_NEEDED || st == SEC_I_COMPLETE_AND_CONTINUE || st == SEC_I_INCOMPLETE_CREDENTIALS;
    if (good && !hasCtx) { hasCtx = true; ULONG mtu = 1400; /* 인사는 짧다. 말의 크기는 sctp.cpp 의 MTU 가 정한다 */ SetContextAttributesW(&ctx, SECPKG_ATTR_DTLS_MTU, &mtu, sizeof mtu); }
    if (ob[0].cbBuffer && ob[0].pvBuffer) {
      if (first) flight.clear(), first = false, tries = 0, gap = 400;
      flight.emplace_back((const char *)ob[0].pvBuffer, ob[0].cbBuffer), sentAt = nowMs();
      out(flight.back());
    }
    for (SecBuffer &b : ob) if (b.pvBuffer) FreeContextBuffer(b.pvBuffer);
    if (st == SEC_E_OK) { if (!leaving) finish(); return; }
    if (st == SEC_I_MESSAGE_FRAGMENT) { in.clear(); continue; } // 이어지는 조각을 마저 꺼낸다
    if (!good) { if (st != SEC_E_INCOMPLETE_MESSAGE && !(server && !hasCtx)) dead = true; return; }
    ULONG rest = 0;
    for (int i = 1; i < 3; i++) if (ib[i].BufferType == SECBUFFER_EXTRA && ib[i].pvBuffer != where) rest = ib[i].cbBuffer;
    if (!rest || rest >= in.size()) return;
    in = in.substr(in.size() - rest);
  }
}
void Dtls::finish() {
  PCCERT_CONTEXT theirs = nullptr;
  if (QueryContextAttributesW(&ctx, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &theirs) != SEC_E_OK || !theirs) { dead = true; return; }
  ULONG mtu = 1400;
  const SECURITY_STATUS set = SetContextAttributesW(&ctx, SECPKG_ATTR_DTLS_MTU, &mtu, sizeof mtu);
  const string print = printOf(theirs);
  CertFreeCertificateContext(theirs);
  if (print.empty() || print != want || QueryContextAttributesW(&ctx, SECPKG_ATTR_STREAM_SIZES, &sizes) != SEC_E_OK) { dead = true; return; } // 다른 사람이 끼어들었다
  if (getenv("SHADOWS_RTC")) fprintf(stderr, "done %d set %08lx max %lu head %lu tail %lu\n", server, (unsigned long)set, sizes.cbMaximumMessage, sizes.cbHeader, sizes.cbTrailer);
  done = true, ready();
}
/** 첫 인사(ClientHello)가 여러 조각으로 오면 하나로 모은다. 양자 내성 열쇠를 넣은 인사는 한 덩이에 다 들어가지 않는다 */
bool Dtls::gather(string_view d, string &whole) {
  Reader r(d);
  bool saw = false;
  while (r.left() >= 13) {
    const u8 type = (u8)r.num(1);
    const string_view ver = r.take(2);
    const u32 epoch = r.num(2);
    const string_view seq = r.take(6);
    Reader b(r.take(r.num(2)));
    if (type != 22 || epoch || b.left() < 12 || b.num(1) != 1) return false;
    const u32 len = b.num(3), msg = b.num(2), at = b.num(3), n = b.num(3);
    if (n == len) return false; // 한 조각이면 그대로 쓴다
    if (len > 16000 || at + n > len || n != b.left()) return false;
    if (hello.size() != len + 12 || (u8)hello[5] != (msg & 255)) hello.assign(len + 12, 0), had.assign(len, false), hello[0] = 1, hello[1] = hello[9] = (char)(len >> 16), hello[2] = hello[10] = (char)(len >> 8), hello[3] = hello[11] = (char)len, hello[4] = (char)(msg >> 8), hello[5] = (char)msg;
    const string_view body = b.take(n);
    memcpy(&hello[12 + at], body.data(), n), std::fill_n(had.begin() + at, n, true), saw = true;
    if (std::find(had.begin(), had.end(), false) == had.end()) {
      whole = "\x16", whole += ver, put(whole, 0, 2), whole += seq, put(whole, hello.size(), 2), whole += hello, hello.clear(), had.clear();
      return true;
    }
  }
  return saw; // 나머지를 기다린다 (whole 은 비어 있다)
}
void Dtls::again() { for (const string &f : flight) out(f); sentAt = nowMs(); }
void Dtls::feed(string_view d) {
  if (dead || !hasCred) return;
  if (!done) {
    string whole;
    if (server && gather(d, whole)) { if (!whole.empty()) step(whole); return; }
    return step(string(d));
  }
  while (d.size() > 13 && !dead) {
    const size_t n = 13 + ((u8)d[11] << 8 | (u8)d[12]);
    if (n > d.size()) return;
    string one(d.substr(0, n));
    d.remove_prefix(n);
    if (one[0] == 22 || one[0] == 20) { if (nowMs() - sentAt > 150) again(); continue; } // 상대가 내 마지막 묶음을 못 받았다
    SecBuffer b[4] = {{(ULONG)one.size(), SECBUFFER_DATA, one.data()}, {0, SECBUFFER_EMPTY, nullptr}, {0, SECBUFFER_EMPTY, nullptr}, {0, SECBUFFER_EMPTY, nullptr}};
    SecBufferDesc bd{SECBUFFER_VERSION, 4, b};
    const SECURITY_STATUS st = DecryptMessage(&ctx, &bd, 0, nullptr);
    if (st == SEC_I_CONTEXT_EXPIRED) { dead = true; return; } // 상대가 닫았다
    if (st != SEC_E_OK && getenv("SHADOWS_RTC")) fprintf(stderr, "dec %d %zu %08lx\n", server, one.size(), (unsigned long)st);
    if (st != SEC_E_OK) continue; // 깨졌거나 두 번 온 것
    for (const SecBuffer &q : b) if (q.BufferType == SECBUFFER_DATA && q.cbBuffer) got(string_view((const char *)q.pvBuffer, q.cbBuffer));
  }
}
bool Dtls::send(string_view s) {
  if (!done || dead) return false;
  string m(sizes.cbHeader + s.size() + sizes.cbTrailer, 0);
  memcpy(&m[sizes.cbHeader], s.data(), s.size());
  SecBuffer b[4] = {{sizes.cbHeader, SECBUFFER_STREAM_HEADER, m.data()}, {(ULONG)s.size(), SECBUFFER_DATA, &m[sizes.cbHeader]}, {sizes.cbTrailer, SECBUFFER_STREAM_TRAILER, m.data() + sizes.cbHeader + s.size()}, {0, SECBUFFER_EMPTY, nullptr}};
  SecBufferDesc bd{SECBUFFER_VERSION, 4, b};
  if (const auto st = EncryptMessage(&ctx, 0, &bd, 0); st != SEC_E_OK) { if (getenv("SHADOWS_RTC")) fprintf(stderr, "enc %d %zu %08lx max %lu\n", server, s.size(), (unsigned long)st, sizes.cbMaximumMessage); return false; }
  out(string_view(m.data(), b[0].cbBuffer + b[1].cbBuffer + b[2].cbBuffer));
  return true;
}
void Dtls::tick(double now) {
  if (done || dead || flight.empty() || now - sentAt < gap) return;
  if (++tries > 12) { dead = true; return; }
  gap = std::min(gap * 1.6, 3000.0), again();
}
void Dtls::bye() {
  if (!done || dead) return;
  DWORD kind = SCHANNEL_SHUTDOWN;
  SecBuffer a{sizeof kind, SECBUFFER_TOKEN, &kind};
  SecBufferDesc ad{SECBUFFER_VERSION, 1, &a};
  done = false, leaving = true; // 이제 보내지 않는다
  if (ApplyControlToken(&ctx, &ad) == SEC_E_OK) step("");
  dead = true;
}
} // namespace Net
