// 자리 잡기: 글줄, 블록, flex, grid, 표, 띄운 상자. 크롬과 같은 자리가 나오게 CSS 의 셈을 따른다 (test/ui.mjs 가 견준다)
#include <algorithm>
#include "dom.hpp"

namespace Ui {
static bool nan(double v) { return v != v; }
static double sum2(const double *a, int i, int j) { return a[i] + a[j]; }
static double sideW(const El &e) { return sum2(e.pad, 1, 3) + sum2(e.bor, 1, 3); }
static double sideH(const El &e) { return sum2(e.pad, 0, 2) + sum2(e.bor, 0, 2); }
static bool replaced(const El &e) { return e.tag == "img" || e.tag == "canvas" || e.tag == "svg"; }
static bool boxy(const El &e) { const Disp d = e.f().disp; return d == Disp::inlineBlock || d == Disp::inlineFlex || d == Disp::inlineGrid || (d == Disp::inl && (replaced(e) || e.tag == "input")); } // 줄 안에 끼는 상자
static bool inl(const El &e) { return e.isText() || e.f().disp == Disp::inl || boxy(e); }
static bool floats(const El &e) { return !e.isText() && e.f().pos >= Pos::absolute; }
static bool itemKind(Disp d) { return d >= Disp::flex && d <= Disp::inlineGrid; }

static void conceal(El &e) {
  if (e.gen == -1) return;
  if (e.shown) stain(e.ink);
  e.gen = -1, e.shown = false, e.op = nullptr, e.mine = {}, e.memo.clear(), e.state = -1, e.due = false;
  for (const ElP &q : {e.before, e.after, e.anon}) if (q) conceal(*q);
  for (const ElP &k : e.kids) conceal(*k);
}
/** 자리에 드는 아이들. 없는 것은 감추고, contents 는 속의 것을 꺼낸다 */
static void gather(El &e, bool item, vector<El *> &out) {
  const auto one = [&](El &k) {
    if (k.isText()) { if (!item) out.push_back(&k); else if (k.anon) k.gen = 0, out.push_back(k.anon.get()); return; }
    if (!k.now || k.f().disp == Disp::none) return conceal(k);
    if (k.f().disp == Disp::contents) { k.gen = 0, k.shown = false; return gather(k, item, out); }
    out.push_back(&k);
  };
  if (e.tag == "#anon") { for (const ElP &k : e.parent->kids) if (k->anon.get() == &e) out.push_back(k.get()); return; }
  if (e.before) one(*e.before);
  for (const ElP &k : e.kids) one(*k);
  if (e.after) one(*e.after);
}
static void edges(El &e, double cbW) {
  const Flow &f = e.f();
  for (int i = 0; i < 4; i++) { const double p = f.pad[i].at(nan(cbW) ? 0 : cbW), m = f.mar[i].at(nan(cbW) ? 0 : cbW); e.pad[i] = nan(p) ? 0 : std::max(0.0, p), e.bor[i] = e.rim[0] < 0 ? f.bor[i] : i % 2 ? 0 : e.rim[i / 2], e.mar[i] = nan(m) ? 0 : m; }
}
struct Intr { double lo, hi; };
static void real(El &e);
static Intr intrinsic(El &e);
static void place(El &e, double cbW, double cbH, double w, double h);

/** 적힌 너비를 테두리까지 든 너비로. 정해지지 않으면 NAN */
static double boxW(El &e, const Len &l, double cb) {
  if (l.k == Len::Auto) return NAN;
  if (l.k != Len::Val) { const Intr i = intrinsic(e); return l.k == Len::MinC ? i.lo : l.k == Len::MaxC || nan(cb) ? i.hi : std::max(i.lo, std::min(i.hi, cb)); }
  const double v = l.at(cb);
  return nan(v) ? NAN : std::max(v + (e.f().content ? sideW(e) : 0), sideW(e));
}
static double boxH(El &e, const Len &l, double cb) { if (l.k != Len::Val) return NAN; const double v = l.at(cb); return nan(v) ? NAN : std::max(v + (e.f().content ? sideH(e) : 0), sideH(e)); }
static double clampW(El &e, double w, double cb) { const double a = boxW(e, e.f().maxW, cb), b = boxW(e, e.f().minW, cb); if (!nan(a)) w = std::min(w, a); return !nan(b) ? std::max(w, b) : w; }
static double clampH(El &e, double h, double cb) { const double a = boxH(e, e.f().maxH, cb), b = boxH(e, e.f().minH, cb); if (!nan(a)) h = std::min(h, a); return !nan(b) ? std::max(h, b) : h; }
static double byRatio(El &e, double v, bool wide) { // 비율로 다른 쪽을
  const double r = e.f().ratio, a = e.f().content ? sideW(e) : 0, b = e.f().content ? sideH(e) : 0;
  return wide ? (v - b) * r + a : (v - a) / r + b;
}
/** 그림의 본디 크기 */
static void natural(const El &e, double &w, double &h) {
  if (e.tag == "img") return sizeOfPicture(e.attr("src"), w, h);
  const string a = e.attr("width"), b = e.attr("height");
  w = a.empty() ? 300 : atof(a.c_str()), h = b.empty() ? 150 : atof(b.c_str());
  double x, y, vw, vh;
  if (a.empty() && b.empty() && e.tag == "svg" && sscanf(e.attr("viewBox").c_str(), "%lf %lf %lf %lf", &x, &y, &vw, &vh) == 4 && vw > 0) h = w * vh / vw;
}

// ------------------------------------------------ 글줄
struct Unit { enum K : u8 { Text, Open, Close, Box, Break } k; El *el; string s; double w = 0, tail = 0; bool cut = false; };
static bool cjk(u32 c) { return (c >= 0x1100 && c < 0x1200) || (c >= 0x2E80 && c < 0xA4D0) || (c >= 0xAC00 && c < 0xD7B0) || (c >= 0xF900 && c < 0xFB00) || (c >= 0xFF00 && c < 0xFFEF); }
/** 줄 바꿈의 갈래 (유니코드 14번 부속서의 이름) */
enum class Kind : u8 { SP, AL, NU, ID, OP, CP, QU, IS, EX, SY, PO, PR, HY, BA, B2, IN, GL };
static Kind kindOf(u32 c) {
  using enum Kind;
  if (cjk(c)) return ID;
  if (c >= '0' && c <= '9') return NU;
  switch (c) {
    case ' ': return SP;
    case '(': case '[': case '{': case 0x300A: case 0x300C: case 0x3008: return OP;
    case ')': case ']': case '}': case 0x300B: case 0x300D: case 0x3009: return CP;
    case '\'': case '"': case 0x2018: case 0x2019: case 0x201C: case 0x201D: return QU;
    case ',': case '.': case ':': case ';': return IS;
    case '!': case '?': return EX;
    case '/': return SY;
    case '%': case 0xB0: return PO;
    case '+': case '$': case '\\': case 0x20A9: return PR;
    case '-': return HY;
    case 0x2013: case 0x2010: return BA;
    case 0x2014: return B2;
    case 0x2026: return IN;
    case 0xA0: return GL;
    default: return AL;
  }
}
static bool letter(u32 c) { return cjk(c) || (c < 128 ? isalnum(c) != 0 : (c >= 0xC0 && c < 0x250 && c != 0xD7 && c != 0xF7)); }
/** a 와 b 사이에서 줄을 바꿔도 되는지. 크롬이 쓰는 규칙(ICU)을 따른다 */
static bool canCut(u32 a, u32 b, bool keep) {
  using enum Kind;
  if (!a || b == ' ' || (keep && letter(a) && letter(b))) return false;
  if (a == ' ') return true;
  if (a == 0xFFFC || b == 0xFFFC) return true;
  const Kind p = kindOf(a), q = kindOf(b);
  if (q == CP || q == EX || q == IS || q == SY || q == BA || q == HY || q == IN || p == OP || p == QU || q == QU || p == GL || q == GL) return false;
  if (p == B2 || q == B2) return p != q;
  const bool word = q == AL || q == NU;
  switch (p) {
    case PO: return !(word || q == OP);
    case PR: return !(word || q == OP || q == ID);
    case HY: return q != NU;
    case CP: return !(word || q == PO || q == PR);
    case IS: return !word;
    case SY: return q != NU;
    case AL: case NU: return !(word || q == OP || q == PO || q == PR);
    case ID: return q != PO;
    default: return true;
  }
}
static void units(vector<El *> &run, vector<Unit> &out, u32 &last, double cbW) {
  for (El *k : run) {
    if (k->isText()) {
      const Flow &f = k->f();
      string s;
      const auto flush = [&](bool cut) {
        if (s.empty()) return;
        size_t e = s.size();
        while (e && s[e - 1] == ' ') e--;
        Unit u{Unit::Text, k, s};
        u.w = e ? widthOf(*shape(f, string_view(s).substr(0, e))) : 0, u.tail = e < s.size() ? widthOf(*shape(f, s)) - u.w : 0, u.cut = cut && f.white != 1, out.push_back(std::move(u)), s.clear();
      };
      for (size_t i = 0; i < k->data.size();) {
        const size_t a = i;
        u32 c = decode(k->data, i);
        if (c == '\n' && f.white == 2) { flush(false), out.push_back({Unit::Break, k}), last = ' '; continue; }
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { if (last == ' ' || !last) continue; s += ' ', last = ' '; continue; }
        if (s.empty() ? !out.empty() && last && canCut(last, c, f.keep) : canCut(last, c, f.keep)) { if (s.empty()) { for (size_t q = out.size(); q--;) if (out[q].k == Unit::Text || out[q].k == Unit::Box) { if (f.white != 1) out[q].cut = true; break; } } else flush(true); }
        if (f.anywhere && !s.empty() && s.back() != ' ') flush(true);
        s.append(k->data, a, i - a), last = c;
        if (f.upper == 1 && c >= 'a' && c <= 'z') s.back() -= 32; else if (f.upper == 2 && c >= 'A' && c <= 'Z') s.back() += 32;
      }
      flush(false);
      continue;
    }
    if (floats(*k)) { k->sx = NAN; continue; } // 제자리는 줄의 처음으로 친다
    if (k->tag == "br") { out.push_back({Unit::Break, k}), last = 0; continue; }
    edges(*k, cbW);
    if (boxy(*k)) {
      Unit u{Unit::Box, k};
      if (!out.empty() && last && last != ' ' && k->f().white != 1) out.back().cut = true;
      u.cut = true, last = 0xFFFC, out.push_back(std::move(u));
      continue;
    }
    out.push_back({Unit::Open, k, "", k->mar[3] + k->bor[3] + k->pad[3]});
    vector<El *> in;
    gather(*k, false, in), units(in, out, last, cbW);
    out.push_back({Unit::Close, k, "", k->mar[1] + k->bor[1] + k->pad[1]});
  }
}
static double lineH(const Flow &f, const Metrics &m) { return f.lhNum ? (double)f.lhNum * f.fs : f.lhPx ? f.lhPx : m.asc + m.desc; }
static double lead2(double lh, const Metrics &m) { return floor((int)(jround(lh * 64) - (m.asc + m.desc) * 64) / 2 / 64.0); } // 줄 위의 여백. 크롬처럼 1/64 단위로 센다
static double shrink(El &e, double avail) { const Intr i = intrinsic(e); return std::max(i.lo, std::min(i.hi, avail)); }
/** 줄 안의 상자와 표의 칸을 놓을 때의 크기 */
static void placeAtom(El &e, double cbW, double cbH) {
  edges(e, cbW);
  double w = boxW(e, e.f().w, cbW), h = boxH(e, e.f().h, cbH);
  if (replaced(e)) {
    double nw, nh;
    natural(e, nw, nh);
    const double r = e.f().ratio ? e.f().ratio : nh ? nw / nh : 1;
    if (nan(w)) w = nan(h) ? nw + sideW(e) : (h - sideH(e)) * r + sideW(e);
    if (nan(h)) h = (w - sideW(e)) / r + sideH(e);
  } else if (nan(w)) w = e.f().ratio && !nan(h) ? byRatio(e, h, true) : shrink(e, cbW - e.mar[1] - e.mar[3]);
  place(e, cbW, cbH, clampW(e, w, cbW), h);
}
/** 상자의 밑줄(baseline): 테두리 위에서부터. 없으면 NAN */
static double baseOf(El &e, bool last) {
  if (e.due) real(e);
  if (!e.line.empty()) return last ? e.line.back().base : e.line.front().base;
  if (replaced(e) || e.tag == "input") return e.tag == "input" ? e.flowBase : NAN;
  vector<El *> k;
  gather(e, itemKind(e.f().disp), k);
  if (last) std::reverse(k.begin(), k.end());
  for (El *q : k) if (!q->isText() && !floats(*q) && q->op == &e) if (const double b = baseOf(*q, last); !nan(b)) return q->y + b;
  return NAN;
}
/** 줄에 끼운 상자의 위에서 글의 기준선까지 (vertical-align) */
static double restOf(El &q, const Flow &f) {
  double b = baseOf(q, q.f().disp == Disp::inlineBlock);
  if (nan(b) || q.f().ovY) b = q.h + q.mar[2];
  const Metrics m = metrics(f);
  if (q.f().va == 1) b = (q.h + q.mar[2] - q.mar[0]) / 2 + m.xh / 2;
  else if (q.f().va == 2) b = m.asc + lead2(lineH(f, m), m) - q.mar[0];
  else if (q.f().va == 3) { const double lh = lineH(f, m); b = q.h + q.mar[2] - (lh - m.asc - lead2(lh, m)); }
  return b + q.f().vaPx;
}
static double liftOf(const El *k, const El &e) { double v = 0; for (; k && k != &e; k = k->parent) if (!k->isText() && k->now && k->f().disp == Disp::inl) v += k->f().vaPx; return v; }
/** 세로로 선 글: 글자마다 한 줄씩 */
static double upright(El &e, vector<El *> &run, double x0, double y0, double cw) {
  const Flow &f = e.f();
  const Metrics m = metrics(f);
  double y = y0;
  const std::function<void(El &)> go = [&](El &k) {
    k.op = &e, k.gen = doc.gen, k.boxed = false, k.boxes.clear(), k.shown = true, k.x = x0, k.y = y0, k.w = cw, k.h = 0;
    if (!k.isText()) { for (const ElP &q : k.kids) go(*q); return; }
    for (size_t i = 0; i < k.data.size();) {
      const size_t a = i;
      const int c = decode(k.data, i);
      if (c == '\n' || (c == ' ' && y == y0)) continue;
      const double step = m.asc + m.desc + f.ls; // 세로쓰기 글꼴이 아니면 글자의 높이만큼 내려간다
      if (c == ' ') { y += step; continue; }
      const auto s = shape(k.f(), string_view(k.data).substr(a, i - a));
      const double w = widthOf(*s) - f.ls;
      e.line.push_back({&k, s, (float)(x0 + (cw - w) / 2), (float)(y + m.asc), (float)w}), y += step;
    }
    k.h = y - y0;
  };
  for (El *k : run) if (!floats(*k)) go(*k);
  return y - y0;
}
/** 이어진 글을 줄로 나눠 놓는다. 높이를 돌려준다 */
static double lines(El &e, vector<El *> &run, double x0, double y0, double cw, double ch) {
  if (e.f().vert) return upright(e, run, x0, y0, cw);
  vector<Unit> u;
  u32 last = 0;
  units(run, u, last, cw);
  bool any = false;
  for (const Unit &q : u) any |= q.k != Unit::Text || q.s.find_first_not_of(' ') != string::npos;
  for (El *k : run) if (floats(*k)) k->sx = x0 + (k->f().inlineOnce ? e.f().align == 1 ? cw / 2 : e.f().align == 2 ? cw : 0 : 0), k->sy = y0;
  const std::function<void(El &)> clean = [&](El &k) { k.op = &e, k.gen = doc.gen, k.boxed = false, k.boxes.clear(), k.shown = false; for (const ElP &q : {k.before, k.after}) if (q && q->f().disp != Disp::none && !floats(*q)) clean(*q); for (const ElP &q : k.kids) if (q->isText() || (q->now && q->f().disp != Disp::none && !floats(*q))) boxy(*q) && !q->isText() ? void() : clean(*q); };
  for (El *k : run) if (!floats(*k) && (k->isText() || !boxy(*k))) clean(*k);
  if (!any) return 0;
  for (Unit &q : u) if (q.k == Unit::Box) placeAtom(*q.el, cw, ch), q.w = q.el->w + q.el->mar[1] + q.el->mar[3];
  const Flow &f = e.f();
  double y = y0;
  vector<El *> open; // 앞줄에서 이어지는 요소
  size_t i = 0;
  int count = 0;
  bool top = true;
  while (i < u.size() && !(f.most && count >= f.most)) {
    count++;
    const double lead = top && f.indent.k == Len::Val ? f.indent.at(cw) : 0;
    double w = lead, hang = 0;
    size_t j = i, cut = 0;
    for (; j < u.size(); j++) {
      const Unit &q = u[j];
      if (q.k == Unit::Break) { j++; break; }
      if (q.k == Unit::Text && q.w == 0 && w == lead) continue; // 줄 앞의 빈칸
      if (w + hang + q.w > cw + 0.02 && cut > i && q.w > 0) { j = cut; break; }
      w += hang + q.w, hang = q.tail;
      if (q.cut) { cut = j + 1; while (cut < u.size() && u[cut].k == Unit::Close) cut++; }
    }
    if (j == i) j++;
    // 높이
    double up = 0, down = 0;
    const auto grow = [&](const Flow &g, double rise = 0) { const Metrics m = metrics(g); const double lh = lineH(g, m), a = m.asc + lead2(lh, m) + rise; up = std::max(up, a), down = std::max(down, lh - a); };
    grow(f);
    for (El *q : open) grow(q->f(), liftOf(q, e));
    for (size_t k = i; k < j; k++) {
      if (u[k].k == Unit::Open) grow(u[k].el->f(), liftOf(u[k].el, e));
      if (u[k].k == Unit::Box) { El &q = *u[k].el; const double b = restOf(q, f); up = std::max(up, b + q.mar[0]), down = std::max(down, q.h - b + q.mar[2]); }
    }
    const double base = y + up;
    // 가로로 놓기
    double x = lead;
    struct Run { El *el; double x0; };
    vector<Run> on;
    vector<std::pair<El *, size_t>> made; // 이 줄에서 생긴 자리
    for (El *q : open) on.push_back({q, 0});
    const size_t first = e.line.size();
    const auto shut = [&](const Run &r, double to) { const Metrics m = metrics(r.el->f()); r.el->shown = true, r.el->boxes.push_back({r.x0, base - m.asc - r.el->pad[0] - r.el->bor[0], to - r.x0, m.asc + m.desc + sideH(*r.el)}), made.emplace_back(r.el, r.el->boxes.size() - 1); };
    double end = x;
    vector<std::pair<El *, string>> text;
    for (size_t k = i; k < j; k++) {
      Unit &q = u[k];
      if (q.k == Unit::Text) {
        size_t n = k;
        string s;
        bool lead2 = x == lead && e.line.size() == first;
        while (n < j && u[n].k == Unit::Text && u[n].el == q.el) s += u[n++].s;
        if (lead2) s.erase(0, s.find_first_not_of(' ') == string::npos ? s.size() : s.find_first_not_of(' '));
        bool tail = true;
        for (size_t m = n; m < j; m++) tail &= u[m].k == Unit::Close || u[m].k == Unit::Break || (u[m].k == Unit::Text && u[m].s == " ");
        if (tail) while (!s.empty() && s.back() == ' ') s.pop_back();
        k = n - 1;
        if (s.empty()) continue;
        const auto run2 = shape(q.el->f(), s);
        const Metrics m = metrics(q.el->f());
        const double tw = widthOf(*run2);
        const double rise = liftOf(q.el->parent, e);
        e.line.push_back({q.el, run2, (float)x, (float)(base - rise), (float)tw}), q.el->shown = true, q.el->boxes.push_back({x, base - rise - m.asc, tw, m.asc + m.desc}), made.emplace_back(q.el, q.el->boxes.size() - 1), x += tw, end = x;
      } else if (q.k == Unit::Open) on.push_back({q.el, x + q.el->mar[3]}), x += q.w, end = x;
      else if (q.k == Unit::Close) { for (size_t m = on.size(); m--;) if (on[m].el == q.el) { shut(on[m], x + q.w - q.el->mar[1]), on.erase(on.begin() + m); break; } x += q.w, end = x; }
      else if (q.k == Unit::Box) {
        El &b = *q.el;
        const double bl = restOf(b, f);
        b.op = &e, b.x = x + b.mar[3], b.y = base - bl, e.line.push_back({&b, nullptr, (float)b.x, (float)base, (float)b.w}), x += q.w, end = x;
      }
    }
    open.clear();
    for (const Run &r : on) shut(r, end), open.push_back(r.el);
    double shift = f.align == 1 ? (cw - end) / 2 : f.align == 2 ? cw - end : 0;
    if ((f.dots && f.ovX && end > cw + 0.02) || (f.most && count == f.most && j < u.size())) { // 넘치면 말줄임표
      const auto mark = shape(f, "\u2026");
      const double room = cw - widthOf(*mark);
      while (e.line.size() > first) {
        Piece &p = e.line.back();
        if (p.x >= room && e.line.size() > first + 1) { p.el->shown = false, e.line.pop_back(); continue; }
        if (p.run) { const string s = p.el->data; const size_t n = std::min(fitIn(p.el->f(), s, room - p.x), f.most ? s.size() : s.size()); p.run = shape(p.el->f(), string_view(s).substr(0, n)), p.w = (float)widthOf(*p.run); }
        const Piece dot{p.el, mark, p.x + p.w, p.base, (float)widthOf(*mark), true};
        e.line.push_back(dot);
        break;
      }
      shift = 0;
    }
    if (shift < 0) shift = 0;
    const double dx = x0 + shift;
    for (size_t k = first; k < e.line.size(); k++) { Piece &p = e.line[k]; p.x += (float)dx; if (!p.run) p.el->x += dx; }
    for (const auto &[q, at] : made) q->boxes[at].x += dx;
    y += up + down, i = j, top = false;
  }
  // 줄 안 요소의 자리는 차지한 곳을 모두 두르는 상자
  std::unordered_set<El *> seen;
  for (const Unit &q : u) if ((q.k == Unit::Text || q.k == Unit::Open) && seen.insert(q.el).second && !q.el->boxes.empty()) {
    Rect r = q.el->boxes[0];
    for (const Rect &b : q.el->boxes) { const double x1 = std::max(r.x + r.w, b.x + b.w), y1 = std::max(r.y + r.h, b.y + b.h); r.x = std::min(r.x, b.x), r.y = std::min(r.y, b.y), r.w = x1 - r.x, r.h = y1 - r.y; }
    q.el->x = r.x, q.el->y = r.y, q.el->w = r.w, q.el->h = r.h;
  }
  return y - y0;
}

// ------------------------------------------------ 블록
static bool walls(const El &e) { // 바깥 여백이 속의 것과 합쳐지지 않는 상자
  const Flow &f = e.f();
  return f.disp != Disp::block || f.ovX || f.ovY || f.pos >= Pos::absolute || !e.parent || !e.parent->now || itemKind(e.parent->f().disp) || e.tag == "button" || e.tag == "#anon" || e.tag == "body";
}
static double topM(El &e) { // 첫 아이까지 합친 위쪽 여백
  double m = e.mar[0];
  if (walls(e) || e.pad[0] || e.bor[0]) return m;
  vector<El *> k;
  gather(e, false, k);
  for (El *q : k) { if (q->isText() ? q->data.find_first_not_of(" \t\r\n") != string::npos : !floats(*q)) { if (q->isText() || inl(*q)) return m; edges(*q, e.cbW); const double n = topM(*q); return m >= 0 && n >= 0 ? std::max(m, n) : m < 0 && n < 0 ? std::min(m, n) : m + n; } }
  return m;
}
static double merge(double a, double b) { return a >= 0 && b >= 0 ? std::max(a, b) : a < 0 && b < 0 ? std::min(a, b) : a + b; }
static double blockIn(El &e, double cw, double ch, double *tail) {
  vector<El *> k;
  gather(e, false, k);
  const double x0 = e.pad[3] + e.bor[3], y0 = e.pad[0] + e.bor[0];
  const bool open = !walls(e) && !e.pad[0] && !e.bor[0], shut = walls(e) || e.pad[2] || e.bor[2];
  double y = 0, m = 0;
  bool first = true;
  for (size_t i = 0; i < k.size();) {
    El &q = *k[i];
    if (floats(q)) { q.sx = x0 + (q.f().inlineOnce ? e.f().align == 1 ? cw / 2 : e.f().align == 2 ? cw : 0 : 0), q.sy = y0 + y + m, i++; continue; }
    if (inl(q)) {
      vector<El *> run;
      while (i < k.size() && (inl(*k[i]) || floats(*k[i]))) run.push_back(k[i++]);
      if (const double h = lines(e, run, x0, y0 + y + m, cw, ch); h > 0) y += m + h, m = 0, first = false;
      continue;
    }
    edges(q, cw);
    const double top = topM(q);
    if (!(first && open)) m = first && !open ? merge(m, top) : merge(m, top);
    y += m, m = 0, first = false;
    double w = boxW(q, q.f().w, cw);
    const double h = boxH(q, q.f().h, ch);
    if (replaced(q)) placeAtom(q, cw, ch);
    else {
      if (nan(w)) w = q.f().ratio && !nan(h) ? byRatio(q, h, true) : q.f().disp == Disp::table && false ? 0 : cw - q.mar[1] - q.mar[3];
      place(q, cw, ch, clampW(q, w, cw), NAN);
    }
    const bool l = q.f().mar[3].k == Len::Auto, r = q.f().mar[1].k == Len::Auto;
    const double free = std::max(0.0, cw - q.w - q.mar[1] - q.mar[3]);
    q.op = &e, q.x = x0 + q.mar[3] + (l && r ? free / 2 : l ? free : 0), q.y = y0 + y, y += q.h;
    m = merge(q.mar[2], q.flowBase == -2 ? q.sy : 0); // 마지막 아이의 아래쪽 여백이 밖으로 나온 것
    i++;
  }
  if (tail) *tail = shut ? 0 : m;
  return y + (shut ? m : 0);
}

// ------------------------------------------------ flex
struct Item { El *e; double base = 0, main = 0, lo = 0, hi = 1e18, cross = 0, pos = 0; bool frozen = false; };
static At alignOf(const El &q, const El &e) { const At a = q.f().as != At::normal ? q.f().as : e.f().ai; return a == At::normal ? At::stretch : a; }
static void spread(At how, double free, size_t n, double &start, double &between) {
  start = between = 0;
  if (how == At::center) start = free / 2;
  else if (how == At::end) start = free;
  else if (free > 0 && n) { if (how == At::between) between = n > 1 ? free / (n - 1) : 0; else if (how == At::around) between = free / n, start = between / 2; else if (how == At::evenly) between = free / (n + 1), start = between; }
}
static double flexIn(El &e, double cw, double ch) {
  const Flow &f = e.f();
  const bool col = f.dir >= 2, back = f.dir & 1;
  const double x0 = e.pad[3] + e.bor[3], y0 = e.pad[0] + e.bor[0], gap = col ? f.gapR : f.gapC, gapX = col ? f.gapC : f.gapR, avail = col ? ch : cw, over = col ? cw : ch;
  vector<El *> k;
  gather(e, true, k);
  vector<Item> all;
  for (El *q : k) if (floats(*q)) q->sx = q->sy = NAN; else all.push_back({q});
  std::stable_sort(all.begin(), all.end(), [](const Item &a, const Item &b) { return a.e->f().order < b.e->f().order; });
  const int M0 = col ? 0 : 3, M1 = col ? 2 : 1, X0 = col ? 3 : 0, X1 = col ? 1 : 2;
  const auto autoM = [](const El &q, int i) { return q.f().mar[i].k == Len::Auto; };
  const auto stretches = [&](El &q) { return alignOf(q, e) == At::stretch && (col ? q.f().w : q.f().h).k == Len::Auto && !autoM(q, X0) && !autoM(q, X1); };
  for (Item &it : all) {
    El &q = *it.e;
    const Flow &g = q.f();
    edges(q, cw);
    const double mm = q.mar[M0] + q.mar[M1];
    const Len &size = col ? g.h : g.w;
    const double given = col ? boxH(q, size, ch) : boxW(q, size, cw), b = g.basis.k == Len::Auto ? given : (g.basis.rel() && nan(avail)) ? NAN : col ? boxH(q, g.basis, ch) : boxW(q, g.basis, cw);
    double content = NAN;
    if (!col) {
      const double qh = boxH(q, g.h, ch), sh = nan(qh) && stretches(q) && !nan(ch) && !f.wrap ? ch - q.mar[0] - q.mar[2] : qh;
      if (replaced(q)) { placeAtom(q, cw, ch), content = nan(boxH(q, g.h, ch)) ? q.w : q.w; }
      else if (g.ratio && !nan(sh)) content = byRatio(q, clampH(q, sh, ch), true);
      it.base = !nan(b) ? b : !nan(content) ? content : intrinsic(q).hi;
      const double lo = boxW(q, g.minW, cw);
      it.lo = !nan(lo) ? lo : g.ovX || q.tag == "input" ? sideW(q) : std::min(replaced(q) || !nan(content) ? content : intrinsic(q).lo, nan(given) ? 1e18 : given);
      if (const double hi = boxW(q, g.maxW, cw); !nan(hi)) it.hi = hi;
    } else {
      double w = boxW(q, g.w, cw);
      const double gh = given;
      if (nan(w)) w = replaced(q) ? NAN : g.ratio && !nan(gh) ? byRatio(q, gh, true) : stretches(q) ? cw - q.mar[1] - q.mar[3] : shrink(q, cw - q.mar[1] - q.mar[3]);
      if (replaced(q)) placeAtom(q, cw, ch), it.cross = q.w, content = q.h;
      else { it.cross = clampW(q, w, cw); if (nan(b) || (nan(boxH(q, g.minH, ch)) && !g.ovY)) place(q, cw, NAN, it.cross, NAN), content = q.h; }
      it.base = !nan(b) ? b : content;
      const double lo = boxH(q, g.minH, ch);
      it.lo = !nan(lo) ? lo : g.ovY ? sideH(q) : std::min(nan(content) ? 0 : content, nan(given) ? 1e18 : given);
      if (const double hi = boxH(q, g.maxH, ch); !nan(hi)) it.hi = hi;
    }
    it.main = std::max(it.lo, std::min(it.hi, it.base)), it.pos = mm;
  }
  vector<vector<Item *>> rows(1);
  double used = 0;
  for (Item &it : all) { const double w = it.main + it.pos; if (f.wrap && !nan(avail) && !rows.back().empty() && used + gap + w > avail + 0.02) rows.emplace_back(), used = 0; used += w + (rows.back().empty() ? 0 : gap), rows.back().push_back(&it); }
  double total = 0;
  vector<double> tall;
  for (auto &r : rows) {
    double sum = 0;
    for (Item *it : r) sum += it->main + it->pos;
    const double gaps = r.empty() ? 0 : gap * (r.size() - 1), room = nan(avail) ? sum + gaps : avail;
    total = std::max(total, sum + gaps);
    if (!nan(avail)) { // 늘이고 줄이기
      const bool grows = sum + gaps < room;
      for (Item *it : r) { it->frozen = grows ? it->e->f().grow == 0 || it->base > it->main : it->e->f().shrink == 0 || it->base < it->main; if (!it->frozen) it->main = it->base; }
      for (int n = 0; n < 20; n++) {
        double left = room - gaps, k2 = 0;
        for (Item *it : r) left -= it->pos + (it->frozen ? it->main : it->base), k2 += it->frozen ? 0 : grows ? it->e->f().grow : it->e->f().shrink * it->base;
        if (k2 <= 0) break;
        if (grows && k2 < 1) left *= k2;
        double off = 0;
        for (Item *it : r) if (!it->frozen) { const double v = it->base + left * (grows ? it->e->f().grow : it->e->f().shrink * it->base) / k2, c = std::max(it->lo, std::min(it->hi, v)); it->main = c, off += c - v; }
        bool more = false;
        for (Item *it : r) if (!it->frozen) { const double v = it->base + left * (grows ? it->e->f().grow : it->e->f().shrink * it->base) / k2; if (std::fabs(off) < 1e-9 || (off > 0 ? it->main > v + 1e-9 : it->main < v - 1e-9)) it->frozen = true; else more = true; }
        if (!more) break;
      }
      if (grows && total < room) for (Item *it : r) if (it->e->f().grow) { total = room; break; }
    }
    double c = 0;
    for (Item *it : r) { // 다른 쪽의 크기
      El &q = *it->e;
      const double lone = rows.size() == 1 && !nan(over) && !f.wrap ? over : NAN;
      if (col) place(q, cw, ch, it->cross, it->main);
      else {
        double h = boxH(q, q.f().h, ch);
        if (nan(h) && stretches(q) && !nan(lone)) h = lone - q.mar[0] - q.mar[2];
        if (nan(h) && replaced(q)) { double nw, nh; natural(q, nw, nh); h = (it->main - sideW(q)) * (q.f().ratio ? 1 / q.f().ratio : nw ? nh / nw : 1) + sideH(q); }
        place(q, cw, ch, it->main, nan(h) ? NAN : clampH(q, h, ch)), it->cross = q.h;
      }
      c = std::max(c, (col ? q.w : q.h) + q.mar[X0] + q.mar[X1]);
    }
    if (!col) { double up = 0, down = 0; bool any = false; for (Item *it : r) if (alignOf(*it->e, e) == At::baseline) { El &q = *it->e; double b = baseOf(q, false); if (nan(b)) b = q.h; any = true, up = std::max(up, b + q.mar[0]), down = std::max(down, q.h - b + q.mar[2]); } if (any) c = std::max(c, up + down); }
    tall.push_back(rows.size() == 1 && !nan(over) && !f.wrap ? over : c);
  }
  double cross = gapX * (rows.size() - 1), start = 0, between = 0;
  for (const double c : tall) cross += c;
  if (!nan(over) && f.wrap) { if (f.ac == At::normal || f.ac == At::stretch) { const double more = std::max(0.0, over - cross) / rows.size(); for (double &c : tall) c += more; } else spread(f.ac, over - cross, rows.size(), start, between); }
  double at = start;
  for (size_t n = 0; n < rows.size(); n++) {
    auto &r = rows[n];
    double sum = r.empty() ? 0 : gap * (r.size() - 1), autos = 0;
    for (Item *it : r) sum += it->main + it->pos, autos += autoM(*it->e, M0) + autoM(*it->e, M1);
    const double room = nan(avail) ? total : avail, free = room - sum;
    double s = 0, b = 0;
    if (!(autos > 0 && free > 0)) spread(f.jc, free, r.size(), s, b);
    const double each = autos > 0 && free > 0 ? free / autos : 0;
    double p = s, up = 0;
    if (!col) for (Item *it : r) if (alignOf(*it->e, e) == At::baseline) { double q = baseOf(*it->e, false); up = std::max(up, (nan(q) ? it->e->h : q) + it->e->mar[0]); }
    for (Item *it : r) {
      El &q = *it->e;
      const At a = alignOf(q, e);
      if (stretches(q) && !col && std::fabs(q.h + q.mar[0] + q.mar[2] - tall[n]) > 1e-6) place(q, cw, ch, it->main, clampH(q, tall[n] - q.mar[0] - q.mar[2], ch));
      p += q.mar[M0] + (autoM(q, M0) ? each : 0);
      const double size = col ? q.w : q.h, spare = tall[n] - size - q.mar[X0] - q.mar[X1];
      double c = q.mar[X0];
      if (autoM(q, X0) || autoM(q, X1)) c += autoM(q, X0) && autoM(q, X1) ? spare / 2 : autoM(q, X0) ? spare : 0;
      else if (a == At::center) c += spare / 2; else if (a == At::end) c += spare;
      else if (a == At::baseline && !col) { double bl = baseOf(q, false); c = up - (nan(bl) ? q.h : bl); }
      const double m = back ? room - p - it->main : p;
      q.op = &e, q.x = x0 + (col ? at + c : m), q.y = y0 + (col ? m : at + c);
      p += it->main + q.mar[M1] + (autoM(q, M1) ? each : 0) + gap + b;
    }
    at += tall[n] + gapX + between;
  }
  return col ? total : cross;
}

// ------------------------------------------------ grid
struct Cell { El *e; int c, r, cs, rs; };
struct Lane { double base = 0, most = 1e18, fr = 0; bool loose = false; Track t; };
static void seat(El &e, const Tracks &tc, const Tracks &tr, vector<Cell> &out, int &nc, int &nr) {
  vector<El *> k;
  gather(e, true, k);
  std::erase_if(k, [](El *q) { if (floats(*q)) q->sx = q->sy = NAN; return floats(*q); });
  std::stable_sort(k.begin(), k.end(), [](El *a, El *b) { return a->f().order < b->f().order; });
  nc = std::max<int>(1, tc.v.size()), nr = tr.v.size();
  const auto fix = [](const Cells &c, int n, int &at, int &span) {
    const auto line = [&](int v) { return v < 0 ? n + 1 + v : v - 1; };
    at = -1, span = c.span;
    if (c.a && c.b) at = std::min(line(c.a), line(c.b)), span = std::max(1, std::abs(line(c.b) - line(c.a)));
    else if (c.a) at = line(c.a); else if (c.b) at = line(c.b) - span;
  };
  for (El *q : k) { Cell c{q}; fix(q->f().col, (int)tc.v.size(), c.c, c.cs), fix(q->f().row, (int)tr.v.size(), c.r, c.rs); nc = std::max(nc, c.c + c.cs), nc = std::max(nc, c.cs), out.push_back(c); }
  std::unordered_set<int> full;
  const auto clear = [&](int c, int r, int cs, int rs) { if (c + cs > nc) return false; for (int y = r; y < r + rs; y++) for (int x = c; x < c + cs; x++) if (full.contains(y * 512 + x)) return false; return true; };
  const auto take = [&](Cell &q) { for (int y = q.r; y < q.r + q.rs; y++) for (int x = q.c; x < q.c + q.cs; x++) full.insert(y * 512 + x); nr = std::max(nr, q.r + q.rs); };
  for (Cell &q : out) if (q.c >= 0 && q.r >= 0) take(q);
  for (Cell &q : out) if (q.r >= 0 && q.c < 0) { q.c = 0; while (!clear(q.c, q.r, q.cs, q.rs) && q.c < nc) q.c++; take(q); }
  int cx = 0, cy = 0;
  if (e.f().across) for (Cell &q : out) if (q.c < 0 && q.r < 0) { const int rows = std::max<int>(1, tr.v.size()); nc = 512; while (!clear(cx, cy, q.cs, q.rs)) if (++cy + q.rs > rows) cy = 0, cx++; q.c = cx, q.r = cy, take(q); }
  if (e.f().across) { nc = std::max<int>(1, tc.v.size()); for (const Cell &q : out) nc = std::max(nc, q.c + q.cs); }
  for (Cell &q : out) {
    if (q.r >= 0) continue;
    if (q.c >= 0) { if (q.c < cx) cy++; cx = q.c; while (!clear(q.c, cy, q.cs, q.rs)) cy++; q.r = cy, take(q), cx = q.c; continue; }
    while (!clear(cx, cy, q.cs, q.rs)) if (++cx + q.cs > nc) cx = 0, cy++;
    q.c = cx, q.r = cy, take(q);
  }
}
/** 칸의 너비(또는 높이)를 정한다. size(cell, 최소인지) 는 그 칸에 든 것이 바라는 크기, how: 0 정해진 크기 1 최소 2 최대 */
template <class Size> static vector<double> tracks(const Tracks &t, int n, double avail, double gap, vector<Cell> &cells, bool col, At fit, int how, Size size) {
  vector<Lane> l(n);
  double room = nan(avail) ? NAN : avail - gap * (n - 1);
  for (int i = 0; i < n; i++) {
    Lane &q = l[i];
    if (i < (int)t.v.size()) q.t = t.v[i]; else if (t.filled) q.t = t.fill;
    const double lo = q.t.lo.at(avail), hi = q.t.hi.at(avail);
    q.fr = q.t.fr, q.base = nan(lo) ? 0 : lo, q.most = q.fr ? 1e18 : nan(hi) ? 1e18 : std::max(hi, q.base), q.loose = nan(lo);
    if (q.fr) q.most = q.base;
  }
  const auto soft = [&](const Lane &q) { return !q.fr && nan(q.t.hi.at(avail)); };
  for (Lane &q : l) if (soft(q)) q.most = 0;
  for (int span = 1; span <= n; span++) for (Cell &c : cells) {
    const int a = col ? c.c : c.r, s = col ? c.cs : c.rs;
    if (s != span) continue;
    bool any = false, frs = false;
    double base = gap * (s - 1), most = base;
    for (int i = a; i < a + s; i++) any |= l[i].loose || soft(l[i]), frs |= l[i].fr > 0, base += l[i].base, most += l[i].most;
    if (!any) continue;
    const double lo = size(c, true), hi = size(c, false);
    if (s == 1) { Lane &q = l[a]; const bool big = q.t.lo.k == Len::MaxC || (how == 2 && q.loose && !q.fr); if (q.loose) q.base = std::max(q.base, q.fr && how == 2 ? 0 : big ? hi : lo); if (soft(q)) q.most = std::max(q.most, q.t.hi.k == Len::MinC ? lo : hi); continue; }
    vector<int> to;
    for (int i = a; i < a + s; i++) if (l[i].loose && (!frs || l[i].fr)) to.push_back(i);
    if (!to.empty() && lo > base) for (const int i : to) l[i].base += (lo - base) / to.size();
    to.clear();
    for (int i = a; i < a + s; i++) if (soft(l[i])) to.push_back(i);
    if (!to.empty() && !frs && hi > most) for (const int i : to) l[i].most += (hi - most) / to.size();
  }
  for (Lane &q : l) q.most = std::max(q.most, q.base);
  double sum = 0, frs = 0;
  for (const Lane &q : l) sum += q.base, frs += q.fr;
  if (how == 2) for (Lane &q : l) if (!q.fr && q.most < 1e17) q.base = q.most;
  if (!nan(room) && how == 0) for (int k = 0; k < 40; k++) { // 바라는 크기까지 고르게 키운다
    double left = room;
    int open = 0;
    for (const Lane &q : l) left -= q.base, open += q.most - q.base > 1e-6 && q.most < 1e17 && !q.fr;
    if (left < 1e-6 || !open) break;
    const double each = left / open;
    for (Lane &q : l) if (q.most - q.base > 1e-6 && q.most < 1e17 && !q.fr) q.base += std::min(each, q.most - q.base);
  }
  if (nan(room) && how == 0) for (Lane &q : l) if (!q.fr && q.most < 1e17) q.base = q.most;
  if (frs) {
    double one = 0;
    if (!nan(room) && how == 0) {
      vector<bool> held(n);
      for (bool again = true; again;) {
        again = false;
        double left = room, k = 0;
        for (int i = 0; i < n; i++) if (l[i].fr && !held[i]) k += l[i].fr; else left -= l[i].base;
        one = std::max(0.0, left) / std::max(k, 1.0);
        for (int i = 0; i < n; i++) if (l[i].fr && !held[i] && l[i].base > one * l[i].fr + 1e-9) held[i] = again = true;
      }
      for (int i = 0; i < n; i++) if (l[i].fr) l[i].base = std::max(l[i].base, one * l[i].fr);
    } else if (how != 1) {
      for (const Lane &q : l) if (q.fr) one = std::max(one, q.base / std::max(1.f, (float)q.fr));
      for (Cell &c : cells) { const int a = col ? c.c : c.r, s = col ? c.cs : c.rs; double fix = gap * (s - 1), k = 0; for (int i = a; i < a + s; i++) l[i].fr ? k += l[i].fr : fix += l[i].base; if (k) one = std::max(one, (size(c, false) - fix) / std::max(k, 1.0)); }
      for (Lane &q : l) if (q.fr) q.base = std::max(q.base, one * q.fr);
    }
  } else if (!nan(room) && how == 0 && (fit == At::normal || fit == At::stretch)) { // auto 는 남은 자리를 나눠 갖는다
    double left = room;
    int k = 0;
    for (const Lane &q : l) left -= q.base, k += q.t.hi.k == Len::Auto;
    if (left > 0 && k) for (Lane &q : l) if (q.t.hi.k == Len::Auto) q.base += left / k;
  }
  vector<double> out;
  for (const Lane &q : l) out.push_back(q.base);
  return out;
}
static Tracks filled(const Tracks &t, double cw, double gap) { // auto-fill
  if (!t.filled) return t;
  Tracks o = t;
  const double w = t.fill.hi.at(cw);
  for (int n = std::max(1, nan(cw) || nan(w) ? 1 : (int)floor((cw + gap) / (w + gap) + 1e-6)); n-- > 0;) o.v.push_back(t.fill);
  o.filled = false;
  return o;
}
static double gridIn(El &e, double cw, double ch) {
  const Flow &f = e.f();
  const double x0 = e.pad[3] + e.bor[3], y0 = e.pad[0] + e.bor[0];
  const Tracks tc = filled(f.cols, cw, f.gapC);
  vector<Cell> cells;
  int nc, nr;
  seat(e, tc, f.rows, cells, nc, nr);
  for (Cell &c : cells) edges(*c.e, cw);
  const vector<double> W = tracks(tc, nc, cw, f.gapC, cells, true, f.jc, 0, [&](Cell &c, bool lo) { El &q = *c.e; const double m = q.mar[1] + q.mar[3]; const Intr i = intrinsic(q); return (lo && q.f().ovX && nan(boxW(q, q.f().minW, cw)) ? sideW(q) : lo && !nan(boxW(q, q.f().minW, NAN)) && q.f().w.k == Len::Auto ? boxW(q, q.f().minW, NAN) : lo ? i.lo : i.hi) + m; });
  const auto span = [](const vector<double> &v, int a, int n, double gap) { double s = gap * (n - 1); for (int i = a; i < a + n; i++) s += v[i]; return s; };
  const auto alignJ = [&](El &q) { const At a = q.f().js != At::normal ? q.f().js : f.ji; return a == At::normal ? At::stretch : a; };
  const auto widthIn = [&](El &q, double aw, double ah) {
    if (replaced(q)) { placeAtom(q, aw, ah); return q.w; }
    double w = boxW(q, q.f().w, aw);
    const bool autos = q.f().mar[1].k == Len::Auto || q.f().mar[3].k == Len::Auto;
    if (nan(w) && q.f().ratio) if (const double h = boxH(q, q.f().h, ah); !nan(h)) w = byRatio(q, h, true);
    if (nan(w)) w = alignJ(q) == At::stretch && !autos ? aw - q.mar[1] - q.mar[3] : shrink(q, aw - q.mar[1] - q.mar[3]);
    return clampW(q, w, aw);
  };
  vector<double> H;
  for (int pass = 0; pass < 1; pass++) H = tracks(f.rows, nr, ch, f.gapR, cells, false, f.ac, 0, [&](Cell &c, bool lo) {
    El &q = *c.e;
    const double aw = span(W, c.c, c.cs, f.gapC), w = widthIn(q, aw, NAN);
    if (lo && q.f().ovY && nan(boxH(q, q.f().h, NAN)) && nan(boxH(q, q.f().minH, NAN)) && c.r < (int)f.rows.v.size() && f.rows.v[c.r].fr) return sideH(q) + q.mar[0] + q.mar[2];
    if (!replaced(q)) place(q, aw, NAN, w, NAN);
    return q.h + q.mar[0] + q.mar[2];
  });
  double sw = f.gapC * (nc - 1), sh = nr ? f.gapR * (nr - 1) : 0, jx = 0, jb = 0, ay = 0, ab = 0;
  for (const double v : W) sw += v;
  for (const double v : H) sh += v;
  spread(f.jc, cw - sw, nc, jx, jb);
  if (!nan(ch)) spread(f.ac, ch - sh, nr, ay, ab);
  for (Cell &c : cells) {
    El &q = *c.e;
    const double aw = span(W, c.c, c.cs, f.gapC + jb), ah = span(H, c.r, c.rs, f.gapR + ab);
    double ax = x0 + jx, at = y0 + ay;
    for (int i = 0; i < c.c; i++) ax += W[i] + f.gapC + jb;
    for (int i = 0; i < c.r; i++) at += H[i] + f.gapR + ab;
    const At a = alignOf(q, e), j = alignJ(q);
    const double w = widthIn(q, aw, ah);
    const bool vm = q.f().mar[0].k == Len::Auto || q.f().mar[2].k == Len::Auto;
    double h = boxH(q, q.f().h, ah);
    if (!replaced(q)) { if (nan(h) && a == At::stretch && !vm && !q.f().ratio) h = clampH(q, ah - q.mar[0] - q.mar[2], ah); place(q, aw, ah, w, h); }
    const double fx = aw - q.w - q.mar[1] - q.mar[3], fy = ah - q.h - q.mar[0] - q.mar[2];
    const bool ml = q.f().mar[3].k == Len::Auto, mr = q.f().mar[1].k == Len::Auto;
    q.op = &e, q.x = ax + q.mar[3] + (ml && mr ? fx / 2 : ml ? fx : mr ? 0 : j == At::center ? fx / 2 : j == At::end ? fx : 0), q.y = at + q.mar[0] + (vm ? fy / 2 : a == At::center ? fy / 2 : a == At::end ? fy : 0);
  }
  if (f.ai == At::baseline) for (int r = 0; r < nr; r++) { double up = 0; for (Cell &c : cells) if (c.r == r) { const double b = baseOf(*c.e, false); up = std::max(up, (nan(b) ? c.e->h : b) + c.e->mar[0]); } double at = y0 + ay; for (int i = 0; i < r; i++) at += H[i] + f.gapR + ab; for (Cell &c : cells) if (c.r == r && alignOf(*c.e, e) == At::baseline) { const double b = baseOf(*c.e, false); c.e->y = at + up - (nan(b) ? c.e->h : b); } }
  return sh;
}

// ------------------------------------------------ 표
static void rowsOf(El &e, vector<El *> &out) { vector<El *> k; gather(e, true, k); for (El *q : k) if (q->f().disp == Disp::row) out.push_back(q); else if (q->f().disp == Disp::rows) rowsOf(*q, out); }
static size_t spanOf(const El &e) { const string n = e.attr("colspan"); return n.empty() ? 1 : std::max(1, atoi(n.c_str())); }
static vector<double> tableW(El &e, double cw, Intr &all) {
  vector<El *> rows;
  rowsOf(e, rows);
  vector<double> lo, hi;
  for (const bool wide : {false, true}) for (El *r : rows) { // 여러 칸에 걸친 것은 나중에
    vector<El *> k;
    gather(*r, true, k);
    size_t i = 0;
    for (El *c : k) {
      const size_t n = spanOf(*c);
      while (lo.size() < i + n) lo.push_back(0), hi.push_back(0);
      if ((n > 1) == wide) {
        edges(*c, 0);
        const Intr q = intrinsic(*c);
        double a = 0, b = 0;
        for (size_t j = i; j < i + n; j++) a += lo[j], b += hi[j];
        for (size_t j = i; j < i + n; j++) { if (q.lo > a) lo[j] += (q.lo - a) * (b ? hi[j] / b : 1.0 / n); if (q.hi > b) hi[j] += (q.hi - b) * (b ? hi[j] / b : 1.0 / n); }
      }
      i += n;
    }
  }
  all = {0, 0};
  for (size_t i = 0; i < lo.size(); i++) all.lo += lo[i], all.hi += hi[i];
  if (nan(cw)) return hi;
  vector<double> w(lo.size());
  for (size_t i = 0; i < w.size(); i++) w[i] = cw >= all.hi ? hi[i] + (all.hi ? (cw - all.hi) * hi[i] / all.hi : 0) : lo[i] + (all.hi > all.lo ? (cw - all.lo) * (hi[i] - lo[i]) / (all.hi - all.lo) : 0);
  return w;
}
static double tableIn(El &e, double cw) {
  Intr all{};
  const vector<double> w = tableW(e, cw, all);
  const double x0 = e.pad[3] + e.bor[3], y0 = e.pad[0] + e.bor[0];
  double y = 0;
  vector<El *> parts;
  gather(e, true, parts);
  vector<El *> every;
  rowsOf(e, every);
  // 이웃과 나눠 쓰는 선(border-collapse)은 두 칸이 반씩 갖는다
  const auto share = [&](El &r, vector<El *> &k) {
    if (!e.f().merged) return;
    const size_t at = std::find(every.begin(), every.end(), &r) - every.begin();
    const auto edge = [&](size_t i, int side) { double m = 0; if (i < every.size()) { vector<El *> q; gather(*every[i], true, q); for (El *c : q) m = std::max(m, (double)c->f().bor[side]); } return m; };
    const double up = std::max(edge(at, 0), at ? edge(at - 1, 2) : 0) / 2, down = std::max(edge(at, 2), edge(at + 1, 0)) / 2;
    for (El *c : k) c->rim[0] = up, c->rim[1] = down;
  };
  const auto row = [&](El &r, El &in, double top) {
    vector<El *> k;
    gather(r, true, k), share(r, k);
    edges(r, cw);
    double h = 0, x = 0;
    vector<double> cell;
    for (size_t i = 0, at = 0; i < k.size(); i++) { double v = 0; for (size_t n = spanOf(*k[i]); n--;) v += at < w.size() ? w[at++] : 0; cell.push_back(v), edges(*k[i], cw), place(*k[i], v, NAN, v, NAN), h = std::max(h, k[i]->h); }
    if (const double g = boxH(r, r.f().h, NAN); !nan(g)) h = std::max(h, g);
    for (size_t i = 0; i < k.size(); i++) { if (k[i]->h != h) place(*k[i], cell[i], NAN, cell[i], h); k[i]->op = &r, k[i]->x = x, k[i]->y = 0, x += cell[i]; }
    r.op = &in, r.x = 0, r.y = top, r.w = cw, r.h = h, r.shown = r.boxed = true, r.gen = doc.gen, r.line.clear();
    return h;
  };
  for (El *p : parts) {
    if (p->f().disp == Disp::row) { y += row(*p, e, y0 + y), p->x = x0; continue; }
    vector<El *> k;
    gather(*p, true, k);
    double h = 0;
    for (El *r : k) h += row(*r, *p, h);
    p->op = &e, p->x = x0, p->y = y0 + y, p->w = cw, p->h = h, p->shown = p->boxed = true, p->gen = doc.gen, p->line.clear(), y += h;
  }
  return y;
}

// ------------------------------------------------ 바라는 너비
static Intr intrinsic(El &e) {
  if (e.intrEra == doc.era) return {e.intrLo, e.intrHi};
  e.state = -1; // 재는 동안 속의 여백이 달라지므로, 다시 놓아야 한다
  const Flow &f = e.f();
  edges(e, 0);
  Intr r{0, 0};
  const double given = f.w.k == Len::Val && !f.w.rel() ? boxW(e, f.w, 0) : NAN;
  const auto outer = [](El &q) { const Intr i = intrinsic(q); edges(q, 0); const double m = q.mar[1] + q.mar[3]; return Intr{i.lo + m, i.hi + m}; };
  if (!nan(given)) r = {given, given};
  else if (replaced(e)) { double w, h; natural(e, w, h); if (const double q = boxH(e, f.h, NAN); !nan(q) && h) w = (q - sideH(e)) * (f.ratio ? f.ratio : w / h); r = {f.w.rel() ? 0 : w + sideW(e), w + sideW(e)}; }
  else if (f.ratio && f.h.k == Len::Val && !f.h.rel()) { const double w = byRatio(e, boxH(e, f.h, 0), true); r = {w, w}; }
  else {
    vector<El *> k;
    if (e.tag == "input") { r.lo = r.hi = f.fitText ? widthOf(*shape(f, e.value.empty() ? e.attr("placeholder") : e.value)) : f.fs * 0.55 * 20; if (f.fitText && e.value.empty() && e.attr("placeholder").empty()) r.hi = r.lo = 1; }
    else if (f.disp == Disp::flex || f.disp == Disp::inlineFlex) {
      gather(e, true, k);
      int n = 0;
      for (El *q : k) if (!floats(*q)) { Intr i = outer(*q); if (f.dir < 2) { if (q->f().basis.k == Len::Val && q->f().ovX) i.lo = std::min(i.lo, sideW(*q)); r.hi += i.hi, f.wrap ? r.lo = std::max(r.lo, i.lo) : r.lo += i.lo; } else r.lo = std::max(r.lo, i.lo), r.hi = std::max(r.hi, i.hi); n++; }
      if (f.dir < 2 && n > 1) r.hi += f.gapC * (n - 1), r.lo += f.wrap ? 0 : f.gapC * (n - 1);
    } else if (f.disp == Disp::grid || f.disp == Disp::inlineGrid) {
      vector<Cell> cells;
      int nc, nr;
      const Tracks tc = filled(f.cols, NAN, f.gapC);
      seat(e, tc, f.rows, cells, nc, nr);
      for (const int how : {1, 2}) { double s = f.gapC * (nc - 1); for (const double v : tracks(tc, nc, NAN, f.gapC, cells, true, f.jc, how, [&](Cell &c, bool lo) { const Intr i = outer(*c.e); return lo ? i.lo : i.hi; })) s += v; (how == 1 ? r.lo : r.hi) = s; }
      r.hi = std::max(r.hi, r.lo);
    } else if (f.disp == Disp::table) tableW(e, NAN, r);
    else if (f.vert) { const Metrics m = metrics(f); r.lo = r.hi = lineH(f, m); }
    else {
      gather(e, false, k);
      for (size_t i = 0; i < k.size();) {
        if (floats(*k[i])) { i++; continue; }
        if (!inl(*k[i])) { const Intr q = outer(*k[i++]); r.lo = std::max(r.lo, q.lo), r.hi = std::max(r.hi, q.hi); continue; }
        vector<El *> run;
        while (i < k.size() && (inl(*k[i]) || floats(*k[i]))) run.push_back(k[i++]);
        vector<Unit> u;
        u32 last = 0;
        units(run, u, last, 0);
        const double lead = f.indent.k == Len::Val ? f.indent.at(0) : 0;
        double hi = lead, hang = 0, lo = lead, tail = 0;
        for (Unit &q : u) {
          double a = q.w, b = q.w;
          if (q.k == Unit::Box) { const Intr j = outer(*q.el); a = j.lo, b = j.hi; }
          if (q.k == Unit::Break) { r.hi = std::max(r.hi, hi), r.lo = std::max(r.lo, lo), hi = lo = hang = tail = 0; continue; }
          hi += (b ? hang : 0) + b, lo += (a ? tail : 0) + a;
          if (b) hang = q.tail; else hang += q.tail;
          if (a) tail = q.tail; else tail += q.tail;
          if (q.cut) r.lo = std::max(r.lo, lo), lo = tail = 0;
        }
        r.hi = std::max(r.hi, hi), r.lo = std::max(r.lo, lo);
        if (f.white == 1) r.lo = r.hi;
      }
    }
    edges(e, 0);
    r.lo += sideW(e), r.hi += sideW(e);
    if (f.ovY == 2 && f.bar && false) r.hi += f.bar;
  }
  const Len lo = f.minW, hi = f.maxW;
  if (hi.k == Len::Val && !hi.rel()) { const double m = boxW(e, hi, 0); r.lo = std::min(r.lo, m), r.hi = std::min(r.hi, m); }
  if (lo.k == Len::Val && !lo.rel()) { const double m = boxW(e, lo, 0); r.lo = std::max(r.lo, m), r.hi = std::max(r.hi, m); }
  e.intrEra = doc.era, e.intrLo = r.lo, e.intrHi = r.hi;
  return r;
}

// ------------------------------------------------ 상자 하나
static void slideIn(El &e, double dy) { // 속의 것을 아래로 민다 (단추와 표의 칸은 가운데에 놓인다)
  for (Piece &p : e.line) p.base += (float)dy;
  const std::function<void(El &)> go = [&](El &k) { for (const ElP &q : {k.before, k.after}) if (q && q->op == &e) q->y += dy, go(*q); for (const ElP &q : k.kids) if (q->op == &e) { q->y += dy; for (Rect &r : q->boxes) r.y += dy; go(*q); } else if (q->gen == 0) go(*q); };
  go(e);
}
static double inner(El &e, double cw, double ch, double *tail) {
  e.line.clear();
  switch (e.f().disp) {
    case Disp::flex: case Disp::inlineFlex: return flexIn(e, cw, ch);
    case Disp::grid: case Disp::inlineGrid: return gridIn(e, cw, ch);
    case Disp::table: return tableIn(e, cw);
    default: return blockIn(e, cw, ch, tail);
  }
}
static bool plain = false; // 시험할 때: 외워 둔 것을 쓰지 않고 처음부터 놓는다
static void put(El &e, double cbW, double cbH, double w, double h);
/** force: 크기를 이미 알아도 속까지 놓는다 */
static void place(El &e, double cbW, double cbH, double w, double h, bool force) {
  edges(e, cbW);
  e.shown = e.boxed = true, e.gen = doc.gen, e.cbW = cbW, e.cbH = cbH, e.w = w;
  if (e.tag == "input" || replaced(e)) return put(e, cbW, cbH, w, h);
  if (e.memoEra != doc.era) e.memo.clear(), e.state = -1, e.memoEra = doc.era;
  El::Memo m{{cbW, cbH, w, h}, {e.pad[0], e.pad[1], e.pad[2], e.pad[3], e.bor[0], e.bor[1], e.bor[2], e.bor[3]}, 0, 0, 0};
  const auto like = [&](const El::Memo &q) { for (int i = 0; i < 4; i++) if (!(q.in[i] == m.in[i] || (nan(q.in[i]) && nan(m.in[i])))) return false; for (int i = 0; i < 8; i++) if (q.edge[i] != m.edge[i]) return false; return true; };
  int at = 0;
  while (at < (int)e.memo.size() && !like(e.memo[at])) at++;
  if (at < (int)e.memo.size() && !plain) {
    const El::Memo &q = e.memo[at];
    e.due = at != e.state, e.want = at;
    if (!force || !e.due) { e.h = q.h, e.flowBase = q.base; if (q.base == -2) e.sy = q.sy; return; }
  }
  e.due = false, put(e, cbW, cbH, w, h);
  m.h = e.h, m.base = e.flowBase, m.sy = e.sy;
  if (at == (int)e.memo.size()) { if (at < 4) e.memo.push_back(m); else at = e.turn = (e.turn + 1) % 4, e.memo[at] = m; } else e.memo[at] = m;
  e.state = at;
}
static void place(El &e, double cbW, double cbH, double w, double h) { place(e, cbW, cbH, w, h, false); }
static void real(El &e) { if (!e.due) return; const El::Memo m = e.memo[e.want]; place(e, m.in[0], m.in[1], m.in[2], m.in[3], true); }
/** 크기만 쓰고 미뤄 둔 속을 모두 놓는다. 띄운 상자는 rise 가 따로 놓는다 */
static void mend(El &e) {
  real(e);
  if (e.gen > 0) e.gen = doc.gen;
  const auto one = [](El &k) { if (k.isText() ? true : k.now && !floats(k)) mend(k); };
  for (const ElP &q : {e.before, e.after, e.anon}) if (q) one(*q);
  for (const ElP &k : e.kids) one(*k);
}
static void put(El &e, double cbW, double cbH, double w, double h) {
  e.flowBase = -1, e.barW = 0;
  const Flow &f = e.f();
  if (nan(h)) { h = boxH(e, f.h, cbH); if (nan(h) && f.ratio) h = byRatio(e, w, false); if (!nan(h)) h = clampH(e, h, cbH); }
  const double cw = std::max(0.0, w - sideW(e));
  double tail = 0;
  if (e.tag == "input" || replaced(e)) {
    e.line.clear();
    if (e.tag == "input") { const Metrics m = metrics(f); const double lh = lineH(f, m); if (nan(h)) h = clampH(e, lh + sideH(e), cbH); e.flowBase = e.pad[0] + e.bor[0] + (h - sideH(e) - lh) / 2 + m.asc + lead2(lh, m); }
    if (nan(h)) { double nw, nh; natural(e, nw, nh); h = clampH(e, (nw ? cw * nh / nw : nh) + sideH(e), cbH); }
    e.h = h, e.inH = h, e.inW = w;
    return;
  }
  const double ch = nan(h) ? NAN : std::max(0.0, h - sideH(e));
  double got = inner(e, cw, ch, &tail);
  if (f.ovY == 2 && !nan(ch) && got > ch + 0.5 && f.bar) e.barW = f.bar, got = inner(e, cw - f.bar, ch, &tail);
  if (nan(h)) {
    e.h = got + sideH(e);
    const double c = clampH(e, e.h, cbH);
    if (std::fabs(c - e.h) > 1e-6) { // min-height, max-height 에 걸리면 그 높이로 다시
      if (c > e.h) tail = 0;
      e.h = c;
      if (itemKind(f.disp) || f.ovY == 2) { const double nh = c - sideH(e); got = inner(e, cw, itemKind(f.disp) ? nh : NAN, &tail); if (f.ovY == 2 && got > nh + 0.5 && f.bar) e.barW = f.bar, got = inner(e, cw - f.bar, itemKind(f.disp) ? nh : NAN, &tail); }
    }
    if (tail) e.flowBase = -2, e.sy = tail;
  } else e.h = h;
  if ((e.tag == "button" && !itemKind(f.disp)) || f.disp == Disp::cell) if (const double free = e.h - sideH(e) - got; free > 1e-6) slideIn(e, free / 2);
  e.inH = got + sideH(e), e.inW = w;
  e.scroll = f.ovY == 2 ? clampd(e.scroll, 0, std::max(0.0, e.inH - e.h)) : 0;
}

// ------------------------------------------------ 띄운 상자
bool warped(const El &e) { const Look &l = e.l(); return !l.xf.empty() || l.sx != 1 || l.sy != 1 || l.rot || l.tx.px || l.tx.pct || l.ty.px || l.ty.pct; }
static El *frameOf(El &e, bool fixed) { for (El *q = e.parent; q; q = q->parent) if (q->now && q->f().disp != Disp::contents && ((!fixed && q->f().pos != Pos::flow) || warped(*q) || !q->l().filter.empty() || q->l().persp)) return q; return doc.html.get(); }
static void afloat(El &e) {
  const Flow &f = e.f();
  El &b = *frameOf(e, f.pos == Pos::fixed);
  El *p = e.parent;
  while (p && p->f().disp == Disp::contents) p = p->parent;
  const bool root = &b == doc.html.get();
  const double W = root ? doc.w : b.w - sum2(b.bor, 1, 3), H = root ? doc.h : b.h - sum2(b.bor, 0, 2);
  edges(e, W);
  const double l = f.in[3].at(W), r = f.in[1].at(W), t = f.in[0].at(H), o = f.in[2].at(H);
  double w = boxW(e, f.w, W), h = boxH(e, f.h, H);
  if (replaced(e)) { double nw, nh; natural(e, nw, nh); if (e.tag == "svg" && nan(w) && nan(h) && !nan(l) && !nan(r) && !e.hasAttr("width")) w = W - l - r - e.mar[1] - e.mar[3]; if (nan(w)) w = nan(h) ? nw + sideW(e) : (h - sideH(e)) * (nh ? nw / nh : 1) + sideW(e); if (nan(h)) h = f.ratio ? byRatio(e, w, false) : (w - sideW(e)) * (nw ? nh / nw : 1) + sideH(e); }
  if (nan(h) && !nan(t) && !nan(o)) h = std::max(sideH(e), H - t - o - e.mar[0] - e.mar[2]);
  if (nan(w)) w = f.ratio && !nan(h) && (nan(l) || nan(r)) ? byRatio(e, clampH(e, h, H), true) : !nan(l) && !nan(r) ? std::max(sideW(e), W - l - r - e.mar[1] - e.mar[3]) : shrink(e, W - (nan(l) ? 0 : l) - (nan(r) ? 0 : r) - e.mar[1] - e.mar[3]);
  place(e, W, H, clampW(e, w, W), nan(h) ? NAN : clampH(e, h, H));
  edges(e, W);
  // 제자리: 기준 상자의 좌표로 옮긴다
  double px = 0, py = 0;
  for (El *q = p; q && q != &b; q = q->op) px += q->x, py += q->y - (q->op ? q->op->scroll : 0);
  double sx = e.sx, sy = e.sy;
  if (p && itemKind(p->f().disp)) {
    const Flow &g = p->f();
    const double cw = p->w - sideW(*p), ch = p->h - sideH(*p), fx = cw - e.w - e.mar[1] - e.mar[3], fy = ch - e.h - e.mar[0] - e.mar[2];
    const auto side = [](At a, double v) { return a == At::center ? v / 2 : a == At::end ? v : 0; };
    const bool flex = g.disp == Disp::flex || g.disp == Disp::inlineFlex, col = g.dir >= 2;
    const At a = f.as != At::normal ? f.as : g.ai, j = f.js != At::normal ? f.js : g.ji;
    sx = p->pad[3] + p->bor[3] + side(flex ? (col ? a : g.jc) : j, fx), sy = p->pad[0] + p->bor[0] + side(flex ? (col ? g.jc : a) : a, fy);
  }
  const bool ml = f.mar[3].k == Len::Auto, mr = f.mar[1].k == Len::Auto;
  double x = e.mar[3], y = e.mar[0];
  if (!nan(l)) { x += l + b.bor[3]; if (!nan(r) && (ml || mr)) { const double free = W - l - r - e.w - e.mar[1] - e.mar[3]; x += ml && mr ? free / 2 : ml ? free : 0; } }
  else if (!nan(r)) x = b.bor[3] + W - r - e.mar[1] - e.w; else x += px + sx;
  if (!nan(t)) { y += t + b.bor[0]; if (!nan(o) && f.mar[0].k == Len::Auto && f.mar[2].k == Len::Auto) y += (H - t - o - e.h) / 2; }
  else if (!nan(o)) y = b.bor[0] + H - o - e.mar[2] - e.h; else y += py + sy;
  e.op = &b, e.x = x, e.y = y;
}
/** 흐름이 다 놓인 뒤, 위에서부터 띄운 것을 놓는다 */
static void rise(El &e) {
  const auto one = [&](El &k) { if (k.isText() || !k.now || k.f().disp == Disp::none) return; if (floats(k)) afloat(k), mend(k); if (k.shown || k.f().disp == Disp::contents || !k.boxed) rise(k); };
  if (e.before) one(*e.before);
  for (const ElP &k : e.kids) one(*k);
  if (e.after) one(*e.after);
}

// ------------------------------------------------ 화면 좌표
using M6 = std::array<double, 6>;
static M6 mul(const M6 &a, const M6 &b) { return {a[0] * b[0] + a[2] * b[1], a[1] * b[0] + a[3] * b[1], a[0] * b[2] + a[2] * b[3], a[1] * b[2] + a[3] * b[3], a[0] * b[4] + a[2] * b[5] + a[4], a[1] * b[4] + a[3] * b[5] + a[5]}; }
M6 flat(const El &e) {
  const Look &l = e.l();
  const double ox = l.ox.at(e.w), oy = l.oy.at(e.h);
  M6 m = {1, 0, 0, 1, ox, oy};
  const auto turn = [&](double d) { const double a = d * PI / 180; m = mul(m, {cos(a), sin(a), -sin(a), cos(a), 0, 0}); };
  m = mul(m, {1, 0, 0, 1, l.tx.at(e.w), l.ty.at(e.h)});
  if (l.rot) turn(l.rot);
  m = mul(m, {l.sx, 0, 0, l.sy, 0, 0});
  for (const Xf &x : l.xf) switch (x.k) {
    case Xf::Move: m = mul(m, {1, 0, 0, 1, x.x.at(e.w), x.y.at(e.h)}); break;
    case Xf::Scale: m = mul(m, {x.a, 0, 0, x.b, 0, 0}); break;
    case Xf::Turn: turn(x.a); break;
    case Xf::Skew: m = mul(m, {1, tan(x.b * PI / 180), tan(x.a * PI / 180), 1, 0, 0}); break;
    case Xf::TurnX: m = mul(m, {1, 0, 0, cos(x.a * PI / 180), 0, 0}); break;
    case Xf::TurnY: m = mul(m, {cos(x.a * PI / 180), 0, 0, 1, 0, 0}); break;
    default: break;
  }
  return mul(m, {1, 0, 0, 1, -ox, -oy});
}
struct Spot { double x, y; };
static Spot plainAt(const El &e) { double x = 0, y = 0; for (const El *q = &e; q; q = q->op) x += q->x, y += q->y - (q->op ? q->op->scroll : 0); return {x, y}; } // 변형을 뺀 자리
static const Xf *leaned(const El &e) { for (const Xf &x : e.l().xf) if (x.k == Xf::Mat) return &x; return nullptr; }
static Rect screenOf(const El &e, Rect r) {
  double p[4][2] = {{r.x, r.y}, {r.x + r.w, r.y}, {r.x, r.y + r.h}, {r.x + r.w, r.y + r.h}};
  for (const El *q = &e; q; q = q->parent) if (q->now && q->shown && !q->isText() && warped(*q)) { const Spot o = plainAt(*q); if (const Xf *t = leaned(*q)) { const auto &m = *t->m; const double ox = o.x + q->l().ox.at(q->w), oy = o.y + q->l().oy.at(q->h); for (auto &c : p) { const double x = c[0] - ox, y = c[1] - oy, w = m[3] * x + m[7] * y + m[15], X = (m[0] * x + m[4] * y + m[12]) / w, Y = (m[1] * x + m[5] * y + m[13]) / w; c[0] = ox + X, c[1] = oy + Y; } continue; } const M6 m = flat(*q); for (auto &c : p) { const double x = c[0] - o.x, y = c[1] - o.y; c[0] = o.x + m[0] * x + m[2] * y + m[4], c[1] = o.y + m[1] * x + m[3] * y + m[5]; } }
  double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
  for (const auto &c : p) x0 = std::min(x0, c[0]), y0 = std::min(y0, c[1]), x1 = std::max(x1, c[0]), y1 = std::max(y1, c[1]);
  return {x0, y0, x1 - x0, y1 - y0};
}
Rect El::rect() { settle(); if (!shown) return {}; const Spot p = plainAt(*this); return screenOf(*this, {p.x, p.y, w, h}); }
void El::paint(const Rect &at) {
  if (!shown || at.w <= 0 || at.h <= 0) return;
  for (const El *q = this; q; q = q->parent) if (!q->isText() && q->now && (!q->l().filter.empty() || q->l().persp || std::any_of(q->l().xf.begin(), q->l().xf.end(), [](const Xf &x) { return x.k >= Xf::TurnX; }))) return paint(); // 번지거나 기운 것은 통째로
  const Spot p = plainAt(*this);
  const double x = p.x + pad[3] + bor[3], y = p.y + pad[0] + bor[0], W = std::max(0.0, w - pad[1] - pad[3] - bor[1] - bor[3]), H = std::max(0.0, h - pad[0] - pad[2] - bor[0] - bor[2]);
  const Rect r = screenOf(*this, {x + at.x * W - 2, y + at.y * H - 2, at.w * W + 4, at.h * H + 4});
  const double x0 = std::max(r.x, ink.x), y0 = std::max(r.y, ink.y);
  stain({x0, y0, std::min(r.x + r.w, ink.x + ink.w) - x0, std::min(r.y + r.h, ink.y + ink.h) - y0});
}
bool letterAt(El &t, int nth, Rect &out) {
  settle();
  if (!t.op || !t.parent || !t.parent->shown) return false;
  const Spot o = plainAt(*t.op);
  int n = 0;
  for (const Piece &q : t.op->line) {
    if (q.el != &t || !q.run) continue;
    double a, b;
    if (!spanAt(*q.run, n, nth, a, b)) continue;
    const Metrics m = metrics(t.f());
    out = screenOf(*t.parent, {o.x + q.x + a, o.y - t.op->scroll + q.base - m.asc, b - a, m.asc + m.desc});
    return true;
  }
  return false;
}
Rect unite(const Rect &a, const Rect &b) { if (a.w <= 0 || a.h <= 0) return b; if (b.w <= 0 || b.h <= 0) return a; const double x = std::min(a.x, b.x), y = std::min(a.y, b.y); return {x, y, std::max(a.x + a.w, b.x + b.w) - x, std::max(a.y + a.h, b.y + b.h) - y}; }
static bool differ = false; // 달라진 것만 골라 다시 그릴 곳에 넣는다
static double bleed = 0;    // 위의 요소들이 빛이나 그림자로 번지게 하는 만큼
static bool same(const Rect &a, const Rect &b) { return std::fabs(a.x - b.x) + std::fabs(a.y - b.y) + std::fabs(a.w - b.w) + std::fabs(a.h - b.h) < 0.001; }
static void forget(El &e) { e.mine = e.ink = {}; for (const ElP &q : {e.before, e.after, e.anon}) if (q) forget(*q); for (const ElP &k : e.kids) forget(*k); }
/** 그림자와 빛까지 든 자리. 아이들의 것도 함께 새로 잰다 */
Rect inkOf(El &e) {
  if (e.isText() ? !e.op : !e.now || (!e.shown && e.f().disp != Disp::contents && e.gen != doc.gen && e.gen != 0)) { if (differ && e.ink.w > 0) stain(e.ink), forget(e); return {}; }
  Rect r;
  double grow = 0;
  if (e.shown) {
    const Spot p = plainAt(e);
    const Look &l = e.l();
    double a = l.outW + std::max(0.f, l.outOff);
    if (!e.isText()) for (const Shadow &s : l.box) if (!s.inset) a = std::max(a, (double)s.blur * 1.5 + std::max(0.f, s.spread) + std::max(std::fabs(s.x), std::fabs(s.y)));
    for (const Shadow &s : l.text) a = std::max(a, (double)s.blur * 1.5 + std::max(std::fabs(s.x), std::fabs(s.y)));
    if (!e.isText()) for (const Filter &f : l.filter) grow = std::max(grow, f.k == Filter::Drop ? f.s.blur * 3.0 + std::max(std::fabs(f.s.x), std::fabs(f.s.y)) : f.k == Filter::Blur ? f.v * 3.0 : 0) + (f.k == Filter::Drop ? 2 : 0);
    a += 2;
    if (e.tag == "svg" && !e.f().ovX) a += std::max(e.w, e.h) * 0.5;
    r = screenOf(e, {p.x - a, p.y - a, e.w + 2 * a, e.h + 2 * a});
  }
  const Rect own = r, was = e.ink;
  const size_t marks = doc.stains.size();
  const double over = bleed;
  bleed += grow;
  if (differ && (e.fresh || !same(own, e.mine))) for (const Rect &q : {e.mine, own}) if (q.w > 0) stain({q.x - bleed, q.y - bleed, q.w + 2 * bleed, q.h + 2 * bleed});
  e.mine = own, e.fresh = false;
  const auto one = [&](El &k) { const Rect q = inkOf(k); if (e.isText() || !e.now || !(e.shown && (e.f().ovX || !e.l().clip.empty()))) r = unite(r, q); };
  for (const ElP &q : {e.before, e.after}) if (q) one(*q);
  for (const ElP &k : e.kids) one(k->anon && k->anon->shown ? *k->anon : *k);
  if (e.tag == "#anon") for (const ElP &k : e.parent->kids) if (k->anon.get() == &e) one(*k);
  bleed = over;
  if (grow) r = {r.x - grow, r.y - grow, r.w + 2 * grow, r.h + 2 * grow};
  for (const El *q = &e; q; q = q->parent) if (!q->isText() && q->now && (q->l().persp || std::any_of(q->l().xf.begin(), q->l().xf.end(), [](const Xf &x) { return x.k >= Xf::TurnX && x.k != Xf::Mat; }))) { r = {r.x - r.w * 0.2, r.y - r.h * 0.2, r.w * 1.4, r.h * 1.4}; if (differ && doc.stains.size() != marks) stain(was), stain(r); break; }
  return e.ink = r;
}
void stain(const Rect &r) {
  if (r.w <= 0 || r.h <= 0) return;
  const double x0 = std::max(0.0, floor(r.x)), y0 = std::max(0.0, floor(r.y)), x1 = std::min(doc.w, ceil(r.x + r.w)), y1 = std::min(doc.h, ceil(r.y + r.h));
  if (x1 <= x0 || y1 <= y0) return;
  Rect n{x0, y0, x1 - x0, y1 - y0};
  for (size_t i = 0; i < doc.stains.size();) { // 겹치거나 가까운 것은 합친다
    const Rect u = unite(n, doc.stains[i]), &o = doc.stains[i];
    if (u.w * u.h <= (n.w * n.h + o.w * o.h) * 1.25 + 400) { n = u, doc.stains.erase(doc.stains.begin() + i), i = 0; continue; }
    i++;
  }
  doc.stains.push_back(n);
  while (doc.stains.size() > 10) { const Rect a = doc.stains.back(); doc.stains.pop_back(), doc.stains.back() = unite(a, doc.stains.back()); }
}

// ------------------------------------------------ 시작
bool proof = false; // 시험할 때: 외워 둔 것으로 놓은 자리가 처음부터 놓은 것과 같은지 견준다
static void listing(El &e, string &s, const string &path) {
  const string me = path + " " + e.tag + (e.id.empty() ? "" : "#" + e.id) + (e.cls.empty() ? "" : "." + e.cls[0]);
  const auto n = [](double v) { char b[32]; snprintf(b, sizeof b, "%.3f ", v); return string(b); };
  s += me + "\t" + (e.shown ? "1" : "0") + (e.boxed ? "1" : "0") + (e.isText() ? "  " : e.gen == doc.gen ? "g " : e.gen > 0 ? "? " : e.gen ? "x " : "o ");
  if (e.shown) { for (const double v : {e.x, e.y, e.w, e.h}) s += n(v); if (!e.isText()) for (int i = 0; i < 4; i++) s += n(e.pad[i]) + n(e.bor[i]) + n(e.mar[i]); s += n(e.barW); for (const Piece &p : e.line) s += "|" + n(p.x) + n(p.base) + n(p.w); }
  s += "\n";
  for (const ElP &q : {e.before, e.after, e.anon}) if (q) listing(*q, s, me);
  for (const ElP &k : e.kids) listing(*k, s, me);
}
static void prove(El &q, const std::function<void()> &lay) {
  static int bad = 0, all = 0;
  string a, b;
  listing(q, a, ""), doc.gen++, plain = true, lay(), plain = false, listing(q, b, ""), all++;
  if (a != b && ++bad <= 12) { size_t i = 0; while (i < a.size() && i < b.size() && a[i] == b[i]) i++; const size_t p = a.rfind('\n', i) + 1, r = b.rfind('\n', i) + 1; fprintf(stderr, "자리 다름 (%d번째 가운데)\n  외운 것 %s\n  새로   %s\n", all, a.substr(p, a.find('\n', p) - p).c_str(), b.substr(r, b.find('\n', r) - r).c_str()); }
  if (all % 500 == 0) fprintf(stderr, "자리 견줌 %d번, 다름 %d번\n", all, bad);
}
/** 다시 잡아야 할 가장 가까운 띄운 상자부터 새로 놓는다. 띄운 상자는 바깥에 영향을 주지 않는다 */
void layout() {
  vector<El *> tops;
  for (El *e : doc.stirred) {
    El *q = e;
    while (q->parent && !(!q->isText() && q->now && q->shown && floats(*q) && q->op)) q = q->parent;
    if ((q->parent || q == doc.html.get()) && q->now && std::find(tops.begin(), tops.end(), q) == tops.end()) tops.push_back(q);
  }
  doc.stirred.clear();
  std::erase_if(tops, [&](El *q) { for (El *p = q->parent; p; p = p->parent) if (std::find(tops.begin(), tops.end(), p) != tops.end()) return true; return false; });
  for (El *q : tops) {
    doc.gen++;
    const auto lay = [&] { if (q == doc.html.get()) edges(*q, doc.w), place(*q, doc.w, doc.h, doc.w, NAN), q->x = q->y = 0, q->op = nullptr; else afloat(*q); mend(*q), rise(*q); };
    if (q != doc.html.get() && q->f().disp == Disp::none) { conceal(*q); continue; }
    lay();
    if (proof) prove(*q, lay);
    differ = true, bleed = 0;
    for (El *p = q->parent; p; p = p->parent) if (p->now && !p->isText()) for (const Filter &f : p->l().filter) bleed += f.k == Filter::Drop ? f.s.blur * 3.0 + std::max(std::fabs(f.s.x), std::fabs(f.s.y)) + 2 : f.k == Filter::Blur ? f.v * 3.0 : 0;
    const Rect now = inkOf(*q);
    differ = false, bleed = 0;
    for (El *p = q->parent; p; p = p->parent) if (p->shown) p->ink = unite(p->ink, now);
  }
}
} // namespace Ui
