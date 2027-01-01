// 글자. 게임의 글꼴(woff2)은 꾸러미에서 풀어 쓰고, 없는 글자는 윈도우의 글꼴에서 찾는다
#include "text.hpp"

namespace Ui {
namespace Text {
IDWriteFactory5 *factory = nullptr;
static IDWriteInMemoryFontFileLoader *memory = nullptr;
static IDWriteTextAnalyzer *analyzer = nullptr;
static IDWriteFontCollection *system = nullptr;
struct Face { IDWriteFontFace *f = nullptr; double up = 0, down = 0, unit = 1000, top = 0.8, xh = 0.5; }; // 글꼴의 높이 (1 em 가운데). top 은 em 을 위아래로 나눈 자리
static void note(Face &a) {
  DWRITE_FONT_METRICS m;
  a.f->GetMetrics(&m), a.unit = m.designUnitsPerEm, a.up = m.ascent / a.unit, a.down = m.descent / a.unit, a.xh = m.xHeight / a.unit, a.top = a.up / std::max(0.01, a.up + a.down);
  const void *p = nullptr; // OS/2 표의 sTypoAscender, sTypoDescender
  void *hold = nullptr;
  UINT32 n = 0;
  BOOL has = FALSE;
  if (FAILED(a.f->TryGetFontTable(DWRITE_MAKE_OPENTYPE_TAG('O', 'S', '/', '2'), &p, &n, &hold, &has)) || !has) return;
  const auto at = [&](int i) { return (int16_t)(((const u8 *)p)[i] << 8 | ((const u8 *)p)[i + 1]); };
  if (n >= 72) if (const int up = at(68), down = at(70); up - down > 0) a.top = (double)up / (up - down);
  a.f->ReleaseFontTable(hold);
}
static Face cinzel[3], korean[2], latin[2]; // 600 700 800 / 700 800
/** 있는 굵기 가운데 맞는 것 (CSS 의 차례: 500 까지는 아래를 먼저, 그 위는 위를 먼저) */
static int thick(int w) { return w > 700 ? 2 : w > 600 ? 1 : 0; }
static bool bolded(int w) { return w >= 600; }
static Face load(const Pack &pack, const char *name) {
  Face a;
  const vector<u8> d = pack.get(string("font/") + name);
  IDWriteFontFileStream *s = nullptr;
  if (FAILED(factory->UnpackFontFile(DWRITE_CONTAINER_TYPE_WOFF2, d.data(), (UINT32)d.size(), &s))) return a;
  UINT64 n = 0;
  s->GetFileSize(&n);
  const void *p = nullptr;
  void *hold = nullptr;
  s->ReadFileFragment(&p, 0, n, &hold);
  IDWriteFontFile *file = nullptr;
  memory->CreateInMemoryFontFileReference(factory, p, (UINT32)n, nullptr, &file);
  s->ReleaseFileFragment(hold), s->Release();
  BOOL ok = FALSE;
  DWRITE_FONT_FILE_TYPE ft;
  DWRITE_FONT_FACE_TYPE kind = DWRITE_FONT_FACE_TYPE_TRUETYPE;
  UINT32 faces = 0;
  file->Analyze(&ok, &ft, &kind, &faces);
  factory->CreateFontFace(kind, 1, &file, 0, DWRITE_FONT_SIMULATIONS_NONE, &a.f);
  if (a.f) note(a);
  return a;
}
void open(const Pack &pack) {
  DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5), (IUnknown **)&factory);
  factory->CreateInMemoryFontFileLoader(&memory), factory->RegisterFontFileLoader(memory);
  factory->CreateTextAnalyzer(&analyzer), static_cast<IDWriteFactory *>(factory)->GetSystemFontCollection(&system, FALSE);
  const char *W[] = {"600", "700", "800"};
  for (int i = 0; i < 3; i++) cinzel[i] = load(pack, (string("cinzel-latin-") + W[i] + "-normal.woff2").c_str());
  for (int i = 0; i < 2; i++) korean[i] = load(pack, (string("nanum-myeongjo-korean-") + W[i + 1] + "-normal.woff2").c_str()), latin[i] = load(pack, (string("nanum-myeongjo-latin-") + W[i + 1] + "-normal.woff2").c_str());
}
static bool holds(const Face &a, u32 c) { UINT16 g = 0; return a.f && SUCCEEDED(a.f->GetGlyphIndices(&c, 1, &g)) && g; }
static const Face &installed(const wchar_t *name, bool bold) { // 윈도우의 글꼴
  static std::unordered_map<std::wstring, Face> all;
  auto [at, fresh] = all.try_emplace(std::wstring(name) + (bold ? L"+" : L""));
  if (!fresh) return at->second;
  UINT32 i = 0;
  BOOL yes = FALSE;
  system->FindFamilyName(name, &i, &yes);
  if (!yes) return at->second;
  IDWriteFontFamily *fam = nullptr;
  IDWriteFont *font = nullptr;
  system->GetFontFamily(i, &fam), fam->GetFirstMatchingFont(bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font);
  if (font) font->CreateFontFace(&at->second.f), note(at->second), font->Release();
  fam->Release();
  return at->second;
}
/** 글꼴의 이름들을 차례대로. 0 Cinzel 1 나눔명조 2 윈도우의 것 */
struct Name { int k; std::wstring w; };
static const vector<Name> &names(const string &fam) {
  static std::unordered_map<string, vector<Name>> all;
  auto [at, fresh] = all.try_emplace(fam);
  if (!fresh) return at->second;
  const auto add = [&](const wchar_t *n) { at->second.push_back({2, n}); };
  for (size_t i = 0; i < fam.size();) {
    size_t e = fam.find(',', i);
    if (e == string::npos) e = fam.size();
    string n = fam.substr(i, e - i);
    while (!n.empty() && (n[0] == ' ' || n[0] == '\'' || n[0] == '"')) n.erase(0, 1);
    while (!n.empty() && (n.back() == ' ' || n.back() == '\'' || n.back() == '"')) n.pop_back();
    i = e + 1;
    if (n == "Cinzel") at->second.push_back({0, {}});
    else if (n == "Nanum Myeongjo") at->second.push_back({1, {}});
    else if (n == "serif") add(L"Batang"), add(L"Times New Roman");
    else if (n == "sans-serif" || n == "system-ui" || n == "ui-sans-serif") add(L"Malgun Gothic"), add(L"Arial");
    else if (n == "monospace") add(L"Consolas");
    else if (!n.empty()) at->second.push_back({2, std::wstring(n.begin(), n.end())});
  }
  add(L"Malgun Gothic"), add(L"Segoe UI"), add(L"Segoe UI Symbol");
  return at->second;
}
/** 맨 앞의 글꼴. 줄의 높이는 이것으로 잰다 */
static const Face &first(const string &fam, int w) {
  for (const Name &n : names(fam)) { if (n.k == 0) return cinzel[thick(w)]; if (n.k == 1) return latin[w > 700]; if (const Face &a = installed(n.w.c_str(), bolded(w)); a.f) return a; }
  return installed(L"Malgun Gothic", bolded(w));
}
static const Face &faceFor(const string &fam, int w, u32 c) {
  for (const Name &n : names(fam)) {
    if (n.k == 0) { if (holds(cinzel[thick(w)], c)) return cinzel[thick(w)]; continue; }
    if (n.k == 1) { if (c >= 0x20 && c <= 0x7E && holds(latin[w > 700], c)) return latin[w > 700]; if (holds(korean[w > 700], c)) return korean[w > 700]; continue; }
    if (const Face &a = installed(n.w.c_str(), bolded(w)); a.f && holds(a, c)) return a;
  }
  return first(fam, w);
}

/** 분석기에게 글을 알려 준다 */
struct Source final : IDWriteTextAnalysisSource, IDWriteTextAnalysisSink {
  const wchar_t *s;
  UINT32 n;
  vector<std::pair<UINT32, DWRITE_SCRIPT_ANALYSIS>> scripts;
  Source(const wchar_t *s, UINT32 n) : s(s), n(n) {}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **o) override { *o = nullptr; return E_NOINTERFACE; }
  ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
  ULONG STDMETHODCALLTYPE Release() override { return 1; }
  HRESULT STDMETHODCALLTYPE GetTextAtPosition(UINT32 at, const WCHAR **o, UINT32 *l) override { return *o = at < n ? s + at : nullptr, *l = at < n ? n - at : 0, S_OK; }
  HRESULT STDMETHODCALLTYPE GetTextBeforePosition(UINT32 at, const WCHAR **o, UINT32 *l) override { return *o = at ? s : nullptr, *l = at, S_OK; }
  DWRITE_READING_DIRECTION STDMETHODCALLTYPE GetParagraphReadingDirection() override { return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT; }
  HRESULT STDMETHODCALLTYPE GetLocaleName(UINT32, UINT32 *l, const WCHAR **o) override { return *o = L"ko", *l = n, S_OK; }
  HRESULT STDMETHODCALLTYPE GetNumberSubstitution(UINT32, UINT32 *l, IDWriteNumberSubstitution **o) override { return *o = nullptr, *l = n, S_OK; }
  HRESULT STDMETHODCALLTYPE SetScriptAnalysis(UINT32 at, UINT32, const DWRITE_SCRIPT_ANALYSIS *a) override { return scripts.emplace_back(at, *a), S_OK; }
  HRESULT STDMETHODCALLTYPE SetLineBreakpoints(UINT32, UINT32, const DWRITE_LINE_BREAKPOINT *) override { return S_OK; }
  HRESULT STDMETHODCALLTYPE SetBidiLevel(UINT32, UINT32, UINT8, UINT8) override { return S_OK; }
  HRESULT STDMETHODCALLTYPE SetNumberSubstitution(UINT32, UINT32, IDWriteNumberSubstitution *) override { return S_OK; }
};
} // namespace Text

int decode(string_view s, size_t &i) {
  const u8 c = s[i++];
  if (c < 0x80) return c;
  const int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
  int v = c & (0x3F >> n);
  for (int k = 0; k < n && i < s.size(); k++) v = v << 6 | (s[i++] & 63);
  return v;
}
std::shared_ptr<const Shaped> written(const El &e) {
  if (e.attr("type") != "password") return shape(e.f(), e.value);
  auto s = std::make_shared<Shaped>();
  const float step = e.f().fs * 0.72f;
  for (size_t i = 0; i < e.value.size(); i++) s->stops.emplace_back((u32)i, step * (float)i);
  s->w = step * (double)e.value.size();
  return s;
}
Em emOf(const Flow &f) { const double t = Text::first(f.family, f.weight).top; return {t * f.fs, (1 - t) * f.fs}; }
Metrics metrics(const Flow &f) { const Text::Face &a = Text::first(f.family, f.weight); return {jround(a.up * f.fs), jround(a.down * f.fs), a.xh * f.fs}; }

std::shared_ptr<const Shaped> shape(const Flow &f, string_view s) {
  static std::unordered_map<string, std::shared_ptr<const Shaped>> kept;
  string key(s);
  char b[48];
  snprintf(b, sizeof b, "|%g|%g|%d%d", f.fs, f.ls, f.weight, f.tnum), key += b, key += f.family;
  if (const auto q = kept.find(key); q != kept.end()) return q->second;
  if (kept.size() > 6000) kept.clear();
  const auto o = std::make_shared<Shaped>();
  std::wstring w;
  vector<u32> byte; // UTF-16 한 칸이 시작한 바이트
  vector<const Text::Face *> face;
  for (size_t i = 0; i < s.size();) {
    const u32 at = (u32)i;
    u32 c = decode(s, i);
    if (c == '\n' || c == '\t') c = ' ';
    const Text::Face *a = &Text::faceFor(f.family, f.weight, c);
    if (c >= 0x10000) c -= 0x10000, w += (wchar_t)(0xD800 + (c >> 10)), w += (wchar_t)(0xDC00 + (c & 1023)), byte.push_back(at), byte.push_back(at), face.push_back(a), face.push_back(a);
    else w += (wchar_t)c, byte.push_back(at), face.push_back(a);
  }
  Text::Source src(w.c_str(), (UINT32)w.size());
  if (!w.empty()) Text::analyzer->AnalyzeScript(&src, 0, (UINT32)w.size(), &src);
  float x = 0;
  for (size_t i = 0; i < w.size();) {
    size_t e = i + 1, k = 0;
    while (k + 1 < src.scripts.size() && src.scripts[k + 1].first <= i) k++;
    const size_t stop = k + 1 < src.scripts.size() ? src.scripts[k + 1].first : w.size();
    while (e < stop && face[e] == face[i]) e++;
    const UINT32 n = (UINT32)(e - i), most = n * 3 / 2 + 16;
    vector<UINT16> clus(n), g(most);
    vector<DWRITE_SHAPING_TEXT_PROPERTIES> tp(n);
    vector<DWRITE_SHAPING_GLYPH_PROPERTIES> gp(most);
    DWRITE_FONT_FEATURE feats[4];
    UINT32 fn = 0;
    feats[fn++] = {DWRITE_FONT_FEATURE_TAG_KERNING, 1};
    if (f.tnum) feats[fn++] = {DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES, 1};
    if (f.ls) feats[fn++] = {DWRITE_FONT_FEATURE_TAG_STANDARD_LIGATURES, 0}, feats[fn++] = {DWRITE_FONT_FEATURE_TAG_CONTEXTUAL_LIGATURES, 0};
    DWRITE_TYPOGRAPHIC_FEATURES set{feats, fn};
    const DWRITE_TYPOGRAPHIC_FEATURES *sets = &set;
    const UINT32 len = n;
    UINT32 got = 0;
    const DWRITE_SCRIPT_ANALYSIS sa = src.scripts.empty() ? DWRITE_SCRIPT_ANALYSIS{} : src.scripts[k].second;
    IDWriteFontFace *ff = face[i]->f;
    if (FAILED(Text::analyzer->GetGlyphs(&w[i], n, ff, FALSE, FALSE, &sa, L"ko", nullptr, fn ? &sets : nullptr, fn ? &len : nullptr, fn ? 1 : 0, most, clus.data(), tp.data(), g.data(), gp.data(), &got))) { i = e; continue; }
    Shaped::Run r{ff, f.fs, x, {}, vector<float>(got), vector<DWRITE_GLYPH_OFFSET>(got)};
    g.resize(got), r.g = g;
    Text::analyzer->GetGlyphPlacements(&w[i], clus.data(), tp.data(), n, g.data(), gp.data(), got, ff, f.fs, FALSE, FALSE, &sa, L"ko", fn ? &sets : nullptr, fn ? &len : nullptr, fn ? 1 : 0, r.adv.data(), r.off.data());
    if (f.ls) for (UINT32 q = 0; q < got; q++) if (q + 1 == got || gp[q + 1].isClusterStart) r.adv[q] += f.ls;
    for (UINT32 q = 0; q < n; q++) { // 글자마다의 자리
      if (q && clus[q] == clus[q - 1]) { continue; }
      float at = x;
      for (UINT32 j = 0; j < clus[q]; j++) at += r.adv[j];
      o->stops.emplace_back(byte[i + q], at);
    }
    for (const float a : r.adv) x += a;
    o->runs.push_back(std::move(r)), i = e;
  }
  o->w = ceil((double)x * 64 - 0.01) / 64, o->text = s;
  return kept[key] = o;
}
bool spanAt(const Shaped &s, int &n, int nth, double &a, double &b) {
  for (size_t i = 0; i < s.stops.size(); i++) {
    if (s.stops[i].first < s.text.size() && isspace((u8)s.text[s.stops[i].first])) continue;
    if (n++ != nth) continue;
    return a = s.stops[i].second, b = i + 1 < s.stops.size() ? s.stops[i + 1].second : s.w, true;
  }
  return false;
}
double widthOf(const Shaped &s) { return s.w; }
size_t fitIn(const Flow &f, string_view s, double w) {
  const auto a = shape(f, s);
  if (a->w <= w) return s.size();
  size_t n = 0;
  for (size_t i = 0; i < a->stops.size(); i++) if (a->stops[i].second <= w) n = a->stops[i].first; else break;
  return n;
}
} // namespace Ui
