// 소리의 바깥쪽. 압축 풀기는 윈도우의 미디어 파운데이션, 내보내기는 WASAPI 를 쓴다
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <initguid.h>
#include "audio.hpp"
#include <windows.h>
#include <objbase.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <xmmintrin.h>
#include <atomic>

DEFINE_GUID(CONTENT_TYPE_KEY, 0xfc358289, 0x3cb6, 0x460c, 0xa4, 0x24, 0xb6, 0x68, 0x12, 0x60, 0x37, 0x5a);
DEFINE_GUID(FLOAT_SOUND, 0x00000003, 0x0000, 0x0010, 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71);

using MakeBytes = HRESULT(WINAPI *)(IStream *, IMFByteStream **); // MFCreateMFByteStreamOnStream

namespace Audio {
bool deaf = false;
std::atomic<bool> held{false};
void (*tap)(const float *, int) = nullptr;
static std::atomic<double> behind{0.03};
double delay() { return behind; }

template <class T> struct Hold { // 다 쓰면 놓는 COM 물건
  T *p = nullptr;
  Hold() = default;
  Hold(const Hold &) = delete;
  ~Hold() { drop(); }
  void drop() { if (p) p->Release(), p = nullptr; }
  T **out() { drop(); return &p; }
  T *operator->() const { return p; }
  explicit operator bool() const { return p; }
};

// ------------------------------------------------ 풀기. 미디어 기능이 없는 윈도우(N, KN)에서도 게임은 켜지게, 있을 때만 불러 쓴다
static struct Media {
  decltype(&MFStartup) startup = nullptr;
  decltype(&MFCreateMediaType) type = nullptr;
  MakeBytes bytes = nullptr;
  decltype(&MFCreateSourceReaderFromByteStream) reader = nullptr;
  bool on = false;
} mf;
void enter() {
  CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  const HMODULE a = LoadLibraryW(L"mfplat.dll"), b = LoadLibraryW(L"mfreadwrite.dll");
  if (!a || !b) return;
  mf.startup = (decltype(mf.startup))(void *)GetProcAddress(a, "MFStartup"), mf.type = (decltype(mf.type))(void *)GetProcAddress(a, "MFCreateMediaType");
  mf.bytes = (decltype(mf.bytes))(void *)GetProcAddress(a, "MFCreateMFByteStreamOnStream"), mf.reader = (decltype(mf.reader))(void *)GetProcAddress(b, "MFCreateSourceReaderFromByteStream");
  mf.on = mf.startup && mf.type && mf.bytes && mf.reader && SUCCEEDED(mf.startup(MF_VERSION, MFSTARTUP_LITE));
}
struct Reader {
  Hold<IMFSourceReader> r;
  UINT32 ch = 0, rate = 0;
  size_t skip = 0, whole = 0; // 앞에 붙는 빈 자리와 참 길이 (한 줄의 표본 수). 파일의 편집 목록에 적혀 있다
  void edit(const vector<u8> &f) {
    const auto find = [&](const char *k) { const auto p = std::search(f.begin(), f.end(), k, k + 4); return p == f.end() || f.end() - p < 32 ? nullptr : &*p; };
    const auto u = [](const u8 *p) { return (size_t)p[0] << 24 | (size_t)p[1] << 16 | (size_t)p[2] << 8 | p[3]; };
    const u8 *m = find("mvhd"), *e = find("elst");
    if (m && e && !m[4] && !e[4] && u(m + 16)) whole = (size_t)((double)u(e + 12) / (double)u(m + 16) * rate + 0.5), skip = u(e + 16);
  }
  bool open(const vector<u8> &file) {
    if (!mf.on) return false;
    Hold<IStream> s;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, s.out()))) return false;
    s->Write(file.data(), (ULONG)file.size(), nullptr), s->Seek({}, STREAM_SEEK_SET, nullptr);
    Hold<IMFByteStream> b;
    Hold<IMFAttributes> a;
    if (FAILED(mf.bytes(s.p, b.out()))) return false;
    if (SUCCEEDED(b->QueryInterface(IID_IMFAttributes, (void **)a.out()))) a->SetString(CONTENT_TYPE_KEY, L"audio/mp4");
    if (FAILED(mf.reader(b.p, nullptr, r.out()))) return false;
    Hold<IMFMediaType> want, got;
    if (FAILED(mf.type(want.out()))) return false;
    want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio), want->SetGUID(MF_MT_SUBTYPE, FLOAT_SOUND);
    if (FAILED(r->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, want.p)) || FAILED(r->GetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, got.out()))) return false;
    got->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &ch), got->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate), edit(file);
    return ch > 0 && rate > 0;
  }
  /** 한 덩이를 덧붙인다. 끝나면 false */
  bool read(vector<float> &out) {
    DWORD flags = 0;
    Hold<IMFSample> s;
    if (FAILED(r->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags, nullptr, s.out()))) return false;
    Hold<IMFMediaBuffer> b;
    if (s && SUCCEEDED(s->ConvertToContiguousBuffer(b.out()))) {
      BYTE *d = nullptr;
      DWORD n = 0;
      if (SUCCEEDED(b->Lock(&d, nullptr, &n))) out.insert(out.end(), (const float *)d, (const float *)d + n / 4), b->Unlock();
    }
    return !(flags & MF_SOURCE_READERF_ENDOFSTREAM);
  }
  void rewind() { PROPVARIANT v; PropVariantInit(&v), v.vt = VT_I8, r->SetCurrentPosition(GUID_NULL, v); }
};
/** 표본의 빠르기를 SR 로 바꾼다 */
static vector<float> resample(const vector<float> &in, int rate) {
  if (rate == Synth::SR) return in;
  int a = Synth::SR, b = rate;
  while (b) { const int t = a % b; a = b, b = t; }
  const int up = Synth::SR / a, down = rate / a, TAP = 32;
  const double cut = std::min(1.0, (double)up / down) * 0.97;
  vector<float> k((size_t)up * TAP);
  for (int p = 0; p < up; p++) {
    double sum = 0;
    for (int i = 0; i < TAP; i++) {
      const double x = i - TAP / 2 + 1 - (double)p / up, w = x / (TAP / 2.0), s = x ? std::sin(PI * x * cut) / (PI * x) : cut;
      sum += k[(size_t)p * TAP + i] = (float)(std::fabs(w) >= 1 ? 0 : s * (0.42 + 0.5 * std::cos(PI * w) + 0.08 * std::cos(TAU * w)));
    }
    for (int i = 0; i < TAP; i++) k[(size_t)p * TAP + i] /= (float)sum;
  }
  vector<float> out((size_t)((double)in.size() * up / down));
  for (size_t i = 0; i < out.size(); i++) {
    const uint64_t q = (uint64_t)i * down;
    const int64_t at = (int64_t)(q / up) - TAP / 2 + 1;
    const float *w = &k[(size_t)(q % up) * TAP];
    float v = 0;
    if (at >= 0 && at + TAP <= (int64_t)in.size()) for (int j = 0; j < TAP; j++) v += in[(size_t)at + j] * w[j];
    out[i] = v;
  }
  return out;
}
std::shared_ptr<Synth::Clip> decode(const vector<u8> &file, bool small) {
  Reader r;
  if (!r.open(file)) return nullptr;
  vector<float> all;
  while (r.read(all)) {}
  if (r.skip * r.ch < all.size()) all.erase(all.begin(), all.begin() + (ptrdiff_t)(r.skip * r.ch));
  if (r.whole && r.whole * r.ch < all.size()) all.resize(r.whole * r.ch);
  if (all.empty()) return nullptr;
  const auto c = std::make_shared<Synth::Clip>();
  const size_t n = all.size() / r.ch;
  for (UINT32 k = 0; k < std::min(2u, r.ch) && !(small && k); k++) {
    vector<float> one(n);
    for (size_t i = 0; i < n; i++) one[i] = all[i * r.ch + k];
    c->d[k] = resample(one, (int)r.rate);
  }
  if (small) {
    c->s.resize(c->d[0].size());
    for (size_t i = 0; i < c->s.size(); i++) c->s[i] = (int16_t)std::lround(std::clamp(c->d[0][i], -1.f, 1.f) * 32767);
    vector<float>().swap(c->d[0]);
  }
  return c;
}

// ------------------------------------------------ 곡
struct Song::Own {
  static constexpr size_t LONG = Synth::SR * 2 * 2;
  vector<u8> file;
  Reader r;
  bool opened = false, bad = false;
  vector<float> ring, more;
  size_t at = 0; // 곡의 몇 번째 값까지 풀었는지
  std::atomic<size_t> in{0}, out{0};
  std::atomic<float> v{0};
};
Song::Song(vector<u8> file) : own(std::make_unique<Own>()) { own->file = std::move(file); }
Song::~Song() = default;
bool Song::busy() const { return own->v > 0; }
bool Song::feed() {
  Own &o = *own;
  if (o.bad) return false;
  if (!o.opened) { o.opened = true, o.ring.resize(Own::LONG); if (!o.r.open(o.file) || o.r.rate != (UINT32)Synth::SR || o.r.ch != 2) return o.bad = true, false; vector<u8>().swap(o.file); }
  while (o.in - o.out + o.more.size() < Own::LONG) {
    const size_t at = o.in;
    for (size_t i = 0; i < o.more.size(); i++) o.ring[(at + i) % Own::LONG] = o.more[i];
    o.in = at + o.more.size(), o.more.clear();
    const bool on = o.r.read(o.more);
    // 앞뒤의 빈 자리는 버린다. 되풀이할 때 틈이 생기지 않는다
    const size_t n = o.more.size(), from = o.r.skip * 2, to = o.r.whole ? from + o.r.whole * 2 : SIZE_MAX, a = std::clamp(from, o.at, o.at + n) - o.at, b = std::clamp(to, o.at, o.at + n) - o.at;
    if (b < n) o.more.resize(b);
    if (a) o.more.erase(o.more.begin(), o.more.begin() + (ptrdiff_t)std::min(a, o.more.size()));
    o.at += n;
    if (!on || o.at >= to) o.r.rewind(), o.at = 0;
  }
  return true;
}
void Song::mix(float *out, int n, float want) {
  Own &o = *own;
  float v = o.v;
  if (!v && !want) return;
  size_t at = o.out;
  const size_t end = o.in;
  // 크기는 게임이 조금씩 바꾼다. 여기서는 그 사이가 툭툭 끊기지 않게만 잇는다 (0 에서 1 까지 0.15초)
  const float up = 1 / (0.15f * Synth::SR), down = up;
  for (int i = 0; i < n && at + 2 <= end; i++, at += 2) {
    v = v < want ? std::min(want, v + up) : std::max(want, v - down);
    out[i * 2] += o.ring[at % Own::LONG] * v, out[i * 2 + 1] += o.ring[(at + 1) % Own::LONG] * v;
    if (!v && !want) break;
  }
  o.out = at, o.v = v;
}

// ------------------------------------------------ 내보내기
static bool speak(const std::function<void(float *, int)> &fill, const std::function<bool()> &going) {
  Hold<IMMDeviceEnumerator> all;
  Hold<IMMDevice> dev;
  Hold<IAudioClient> client;
  Hold<IAudioRenderClient> out;
  if (FAILED(CoCreateInstance(CLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL, IID_IMMDeviceEnumerator, (void **)all.out()))) return false;
  if (FAILED(all->GetDefaultAudioEndpoint(eRender, eConsole, dev.out())) || FAILED(dev->Activate(IID_IAudioClient, CLSCTX_ALL, nullptr, (void **)client.out()))) return false;
  LPWSTR name = nullptr;
  dev->GetId(&name);
  const std::wstring id = name ? name : L"";
  CoTaskMemFree(name);
  WAVEFORMATEX f{};
  f.wFormatTag = WAVE_FORMAT_IEEE_FLOAT, f.nChannels = 2, f.nSamplesPerSec = Synth::SR, f.wBitsPerSample = 32, f.nBlockAlign = 8, f.nAvgBytesPerSec = Synth::SR * 8;
  if (FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 250000, 0, &f, nullptr))) return false;
  const HANDLE tick = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  UINT32 size = 0;
  bool ok = SUCCEEDED(client->SetEventHandle(tick)) && SUCCEEDED(client->GetBufferSize(&size)) && SUCCEEDED(client->GetService(IID_IAudioRenderClient, (void **)out.out()));
  REFERENCE_TIME late = 0;
  if (ok) client->GetStreamLatency(&late), behind = (double)late / 1e7 + (double)size / Synth::SR;
  float left[Synth::BLOCK * 2];
  int have = 0; // 지난번에 만들고 남은 것
  ULONGLONG look = GetTickCount64();
  for (bool started = false; ok && going();) {
    UINT32 full = 0;
    if (FAILED(client->GetCurrentPadding(&full))) break;
    if (int n = (int)(size - full); n > 0) {
      BYTE *raw = nullptr;
      if (FAILED(out->GetBuffer((UINT32)n, &raw))) break;
      float *d = (float *)raw;
      for (int i = 0; i < n;) {
        if (!have) fill(left, Synth::BLOCK), have = Synth::BLOCK;
        const int m = std::min(have, n - i);
        const float *s = left + (Synth::BLOCK - have) * 2;
        for (int q = 0; q < m * 2; q++) d[i * 2 + q] = std::clamp(s[q], -1.f, 1.f);
        i += m, have -= m;
      }
      if (FAILED(out->ReleaseBuffer((UINT32)n, 0))) break;
    }
    if (!started) client->Start(), started = true;
    WaitForSingleObject(tick, 200);
    if (GetTickCount64() - look > 1000) { // 쓰는 스피커가 바뀌었으면 그쪽으로 옮긴다
      look = GetTickCount64();
      Hold<IMMDevice> cur;
      LPWSTR q = nullptr;
      if (FAILED(all->GetDefaultAudioEndpoint(eRender, eConsole, cur.out())) || FAILED(cur->GetId(&q))) break;
      const bool same = id == q;
      CoTaskMemFree(q);
      if (!same) break;
    }
  }
  client->Stop(), CloseHandle(tick);
  return ok;
}
void play(const std::function<void(float *, int)> &fill, const std::function<bool()> &going) {
  CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  _mm_setcsr(_mm_getcsr() | 0x8040); // 아주 작은 수는 0 으로 본다
  DWORD task = 0;
  const HANDLE pro = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
  while (going()) {
    if (held) { Sleep(5); continue; }
    if (!deaf && speak(fill, going)) continue;
    // 스피커가 없으면 소리 없이 시간만 흐르게 한다
    float none[Synth::BLOCK * 2];
    const ULONGLONG from = GetTickCount64();
    for (int64_t done = 0; going() && !held && (deaf || GetTickCount64() - from < 1000);) { while (done < (int64_t)(GetTickCount64() - from) * Synth::SR / 1000) { fill(none, Synth::BLOCK), done += Synth::BLOCK; if (tap) tap(none, Synth::BLOCK); } Sleep(10); }
  }
  if (pro) AvRevertMmThreadCharacteristics(pro);
  CoUninitialize();
}
} // namespace Audio
