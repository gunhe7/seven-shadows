// 2D 그림판 (CanvasRenderingContext2D) 을 Direct2D 로. 그림(Image, Blob, ImageBitmap)도 여기에서 다룬다
#include "host.hpp"
#include "../ui/draw.hpp"

using D2D1::Matrix3x2F;
namespace Web {
namespace {
D2D1_COLOR_F ink(const Color &c, double a) { return {(float)c.r, (float)c.g, (float)c.b, (float)(c.a * a)}; }
D2D1_POINT_2F on(const Matrix3x2F &m, double x, double y) { return {(float)(x * m._11 + y * m._21 + m._31), (float)(x * m._12 + y * m._22 + m._32)}; }

// ------------------------------------------------ 길
struct Step { char k; D2D1_POINT_2F a{}, b{}, c{}; }; // M L C Z
struct Trail {
  vector<Step> v;
  D2D1_POINT_2F at{}, from{}; // 쓰는 이의 좌표
  bool open = false;
  void move(const Matrix3x2F &m, double x, double y) { v.push_back({'M', on(m, x, y)}), at = from = {(float)x, (float)y}, open = true; }
  void line(const Matrix3x2F &m, double x, double y) { if (!open) return move(m, x, y); v.push_back({'L', on(m, x, y)}), at = {(float)x, (float)y}; }
  void cubic(const Matrix3x2F &m, double ax, double ay, double bx, double by, double x, double y) { if (!open) move(m, ax, ay); v.push_back({'C', on(m, ax, ay), on(m, bx, by), on(m, x, y)}), at = {(float)x, (float)y}; }
  void quad(const Matrix3x2F &m, double ax, double ay, double x, double y) { if (!open) move(m, ax, ay); const double x0 = at.x, y0 = at.y; cubic(m, x0 + (ax - x0) * 2 / 3, y0 + (ay - y0) * 2 / 3, x + (ax - x) * 2 / 3, y + (ay - y) * 2 / 3, x, y); }
  void close(const Matrix3x2F &m) { if (!open) return; v.push_back({'Z'}), at = from; v.push_back({'M', on(m, from.x, from.y)}); }
  void rect(const Matrix3x2F &m, double x, double y, double w, double h) { move(m, x, y), line(m, x + w, y), line(m, x + w, y + h), line(m, x, y + h), close(m); }
  void ellipse(const Matrix3x2F &m, double x, double y, double rx, double ry, double turn, double a0, double a1, bool back) {
    if (!back && a1 - a0 >= TAU) a1 = a0 + TAU;
    else if (back && a0 - a1 >= TAU) a1 = a0 - TAU;
    else if (!back && a1 < a0) a1 = a0 + fmod(fmod(a1 - a0, TAU) + TAU, TAU);
    else if (back && a1 > a0) a1 = a0 - fmod(fmod(a0 - a1, TAU) + TAU, TAU);
    const double ct = cos(turn), st = sin(turn);
    const auto p = [&](double a, double &X, double &Y) { const double u = cos(a) * rx, w = sin(a) * ry; X = x + u * ct - w * st, Y = y + u * st + w * ct; };
    const auto d = [&](double a, double &X, double &Y) { const double u = -sin(a) * rx, w = cos(a) * ry; X = u * ct - w * st, Y = u * st + w * ct; };
    double X, Y;
    p(a0, X, Y), line(m, X, Y);
    const int n = std::max(1, (int)ceil(std::fabs(a1 - a0) / (PI / 4)));
    const double s = (a1 - a0) / n, k = 4.0 / 3 * tan(s / 4);
    for (int i = 0; i < n; i++) {
      const double a = a0 + s * i, b = a + s;
      double ax, ay, bx, by, dx, dy, ex, ey;
      p(a, ax, ay), p(b, bx, by), d(a, dx, dy), d(b, ex, ey);
      cubic(m, ax + dx * k, ay + dy * k, bx - ex * k, by - ey * k, bx, by);
    }
  }
  void arcTo(const Matrix3x2F &m, double x1, double y1, double x2, double y2, double r) {
    if (!open) return move(m, x1, y1);
    const double ax = at.x - x1, ay = at.y - y1, bx = x2 - x1, by = y2 - y1, la = hypot(ax, ay), lb = hypot(bx, by), c = (ax * bx + ay * by) / (la * lb), z = ax * by - ay * bx;
    if (!la || !lb || !r || std::fabs(z) < 1e-9) return line(m, x1, y1);
    const double t = r / tan(acos(std::clamp(c, -1.0, 1.0)) / 2), sx = x1 + ax / la * t, sy = y1 + ay / la * t, ex = x1 + bx / lb * t, ey = y1 + by / lb * t;
    const double side = z > 0 ? 1 : -1, cx = sx - side * ay / la * r * -1, cy = sy + side * ax / la * r * -1;
    const double ox = hypot(cx - ex, cy - ey) < r * 1.01 ? cx : 2 * sx - cx, oy = ox == cx ? cy : 2 * sy - cy;
    ellipse(m, ox, oy, r, r, 0, atan2(sy - oy, sx - ox), atan2(ey - oy, ex - ox), z > 0);
  }
  void round(const Matrix3x2F &m, double x, double y, double w, double h, const double *r) { // 왼위 오른위 오른아래 왼아래
    const double k = 0.5522847498;
    move(m, x + r[0], y), line(m, x + w - r[1], y);
    if (r[1]) cubic(m, x + w - r[1] * (1 - k), y, x + w, y + r[1] * (1 - k), x + w, y + r[1]);
    line(m, x + w, y + h - r[2]);
    if (r[2]) cubic(m, x + w, y + h - r[2] * (1 - k), x + w - r[2] * (1 - k), y + h, x + w - r[2], y + h);
    line(m, x + r[3], y + h);
    if (r[3]) cubic(m, x + r[3] * (1 - k), y + h, x, y + h - r[3] * (1 - k), x, y + h - r[3]);
    line(m, x, y + r[0]);
    if (r[0]) cubic(m, x, y + r[0] * (1 - k), x + r[0] * (1 - k), y, x + r[0], y);
    close(m);
  }
  Ref<ID2D1Geometry> shape(bool odd) const {
    Ref<ID2D1PathGeometry1> g;
    Ref<ID2D1GeometrySink> s;
    Draw::d2d->CreatePathGeometry(g.out()), g->Open(s.out()), s->SetFillMode(odd ? D2D1_FILL_MODE_ALTERNATE : D2D1_FILL_MODE_WINDING);
    bool on = false;
    for (size_t i = 0; i < v.size(); i++) {
      const Step &q = v[i];
      if (q.k == 'M') { if (on) s->EndFigure(D2D1_FIGURE_END_OPEN), on = false; if (i + 1 < v.size() && v[i + 1].k != 'M') s->BeginFigure(q.a, D2D1_FIGURE_BEGIN_FILLED), on = true; }
      else if (!on) continue;
      else if (q.k == 'L') s->AddLine(q.a);
      else if (q.k == 'C') s->AddBezier({q.a, q.b, q.c});
      else s->EndFigure(D2D1_FIGURE_END_CLOSED), on = false;
    }
    if (on) s->EndFigure(D2D1_FIGURE_END_OPEN);
    s->Close();
    return Ref<ID2D1Geometry>(std::exchange(g.p, nullptr));
  }
  /** 길을 그리는 이름들. 모르는 이름이면 거짓 */
  bool draw(Atom k, const A &a, const Matrix3x2F &m) {
    const auto n = [&](uint32_t i) { return num(a[i]); };
    switch (k) {
      case A_moveTo: return move(m, n(0), n(1)), true;
      case A_lineTo: return line(m, n(0), n(1)), true;
      case A_bezierCurveTo: return cubic(m, n(0), n(1), n(2), n(3), n(4), n(5)), true;
      case A_quadraticCurveTo: return quad(m, n(0), n(1), n(2), n(3)), true;
      case A_arc: return ellipse(m, n(0), n(1), n(2), n(2), 0, n(3), n(4), truthy(a[5])), true;
      case A_ellipse: return ellipse(m, n(0), n(1), n(2), n(3), n(4), n(5), n(6), truthy(a[7])), true;
      case A_arcTo: return arcTo(m, n(0), n(1), n(2), n(3), n(4)), true;
      case A_rect: return rect(m, n(0), n(1), n(2), n(3)), true;
      case A_closePath: return close(m), true;
      case A_roundRect: {
        double r[4] = {};
        if (a[4].is(Kind::arr)) { const auto &l = R(a[4])->v; for (int i = 0; i < 4; i++) r[i] = l.empty() ? 0 : num(l[l.size() == 1 ? 0 : l.size() == 2 ? i % 2 : l.size() == 3 ? (i == 3 ? 1 : i) : i]); }
        else if (!nullish(a[4])) for (double &q : r) q = n(4);
        const double w = n(2), h = n(3), most = std::min(std::fabs(w), std::fabs(h)) / 2;
        for (double &q : r) q = std::clamp(q == q ? q : 0, 0.0, most);
        return round(m, n(0), n(1), w, h, r), true;
      }
      default: return false;
    }
  }
};
bool pathy(Atom k) { switch (k) { case A_moveTo: case A_lineTo: case A_bezierCurveTo: case A_quadraticCurveTo: case A_arc: case A_ellipse: case A_arcTo: case A_rect: case A_closePath: case A_roundRect: return true; default: return false; } }
struct Path2 final : Host {
  Trail t;
  string d;
  const char *name() const override { return "Path2D"; }
  bool can(Atom k) override { return pathy(k) || k == A_addPath; }
  V call(Atom k, const A &a) override { if (t.draw(k, a, Matrix3x2F::Identity())) return V(); return Host::call(k, a); }
  Ref<ID2D1Geometry> shape(bool odd) const { if (d.empty()) return t.shape(odd); Ref<ID2D1PathGeometry1> g = Ui::path(d, odd); return Ref<ID2D1Geometry>(std::exchange(g.p, nullptr)); }
};

// ------------------------------------------------ 번지는 색
struct Grad final : Host {
  enum K { Line, Ring, Fan } k = Line;
  double p[6] = {};
  vector<std::pair<double, Color>> stops;
  bool can(Atom q) override { return q == A_addColorStop; }
  V call(Atom q, const A &a) override { if (q != A_addColorStop) return Host::call(q, a); stops.emplace_back(num(a[0]), Ui::colorOf(str(a[1]))); return V(); }
  vector<std::pair<double, Color>> sorted() const { auto v = stops; std::stable_sort(v.begin(), v.end(), [](const auto &x, const auto &y) { return x.first < y.first; }); return v; }
};
struct Fill { V v; Color c{0, 0, 0, 1}; Grad *g = nullptr; };
struct Clip { bool flat; D2D1_RECT_F r; Ref<ID2D1Geometry> g; }; // r: 둘레의 네모
struct State {
  Fill fill, stroke;
  double alpha = 1, width = 1, miter = 10, dashOff = 0;
  string mode = "source-over", font = "10px sans-serif", align = "start", base = "alphabetic", cap = "butt", join = "miter", filter = "none";
  vector<float> dash;
  Ui::Flow face;
  Matrix3x2F M = Matrix3x2F::Identity();
  size_t clips = 0;
  bool smooth = true;
};

struct Ctx;
Ref<ID2D1DeviceContext> card;    // 그림판들이 돌려 쓰는 붓
ID2D1DeviceContext *c = nullptr; // 지금 쥔 붓: 위의 것이거나, 프로세서로 그리는 그림판의 것
Ctx *now = nullptr;            // 지금 그리고 있는 그림판
vector<Ctx *> wet;             // 그린 뒤 아직 메뉴에 알리지 않은 것
struct Ctx final : Board {
  State s;
  vector<State> stack;
  vector<Clip> clips;
  size_t pushed = 0;
  Trail path;
  Ref<ID2D1Bitmap1> bmp;
  Node *node;
  bool fresh = true, opaque = false; // opaque: 빈 곳이 검은 그림판 ({ alpha: false })
  bool often = false, hand = false;  // often: 점을 자주 꺼낸다 (willReadFrequently). hand: 그래서 지금 프로세서가 그린다
  Ref<IWICBitmap> dots;
  Ref<ID2D1DeviceContext> pencil;
  Ui::Rect full{}, news{}; // 무언가 그려져 있는 곳, 메뉴에 알린 뒤로 바뀐 곳 (점)
  /** 그리는 곳을 적어 둔다 */
  void mark(D2D1_RECT_F r, double more = 0) {
    for (const Clip &q : clips) r = {std::max(r.left, q.r.left), std::max(r.top, q.r.top), std::min(r.right, q.r.right), std::min(r.bottom, q.r.bottom)};
    const double x = std::max(0.0, r.left - more - 2), y = std::max(0.0, r.top - more - 2), x1 = std::min((double)w, r.right + more + 2), y1 = std::min((double)h, r.bottom + more + 2);
    if (x1 > x && y1 > y) full = Ui::unite(full, {x, y, x1 - x, y1 - y}), news = Ui::unite(news, {x, y, x1 - x, y1 - y});
  }
  void markAll() { full = news = {0, 0, (double)w, (double)h}; }
  static D2D1_RECT_F around(const Matrix3x2F &m, const D2D1_RECT_F &r) {
    const D2D1_POINT_2F p[4] = {on(m, r.left, r.top), on(m, r.right, r.top), on(m, r.left, r.bottom), on(m, r.right, r.bottom)};
    D2D1_RECT_F o{1e9f, 1e9f, -1e9f, -1e9f};
    for (const auto &q : p) o = {std::min(o.left, q.x), std::min(o.top, q.y), std::max(o.right, q.x), std::max(o.bottom, q.y)};
    return o;
  }
  static D2D1_RECT_F around(ID2D1Geometry *g) { D2D1_RECT_F r{}; g->GetBounds(nullptr, &r); return r; }
  explicit Ctx(Node &n) : node(&n) { of = n.e.get(), s.face = Ui::fontFlow(s.font); }
  ~Ctx() override { if (now == this) stop(); std::erase(wet, this); }
  const char *name() const override { return "CanvasRenderingContext2D"; }
  void trace(Marker &m) override { Host::trace(m), m.c(node); for (const State *q = stack.data(), *e = q + stack.size(); q != e; q++) m.v(q->fill.v), m.v(q->stroke.v); m.v(s.fill.v), m.v(s.stroke.v); }

  void size(int nw, int nh) override {
    if (now == this) stop();
    if (nw != w || nh != h) bmp = nullptr, pencil = nullptr, w = nw, h = nh;
    hand = often;
    s = State(), s.face = Ui::fontFlow(s.font), stack.clear(), clips.clear(), path = {}, fresh = true, news = {0, 0, (double)w, (double)h}, full = {}, soak();
  }
  void soak() { if (std::find(wet.begin(), wet.end(), this) == wet.end()) wet.push_back(this); }
  void start() {
    if (now != this) {
      if (now) now->stop();
      if (hand && !pencil) pencil = Draw::byHand(w, h, dots), hand = (bool)pencil, fresh = true;
      if (!card) card = Draw::context();
      if (!hand && !bmp) bmp = Draw::canvas(std::max(1, w), std::max(1, h)), fresh = true;
      now = this, c = hand ? pencil.get() : card.get();
      if (!hand) c->SetTarget(bmp.get());
      c->BeginDraw(), c->SetTransform(Matrix3x2F::Identity()), c->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
    }
    if (fresh) { bare(); c->Clear(bare0()), fresh = false; }
    soak();
  }
  D2D1_COLOR_F bare0() const { return {0, 0, 0, opaque ? 1.f : 0.f}; }
  /** 프로세서로 그리던 것을 그래픽카드로 옮긴다: 그림이나 번짐을 섞을 때, 화면에 보일 때 */
  void lift() {
    if (!hand) return;
    const bool none = fresh;
    const auto px = none ? vector<uint8_t>() : bgra();
    stop(), hand = false, bmp = nullptr, pencil = nullptr, dots = nullptr;
    if (!none) bmp = Draw::canvas(std::max(1, w), std::max(1, h)), bmp->CopyFromMemory(nullptr, px.data(), std::max(1, w) * 4);
  }
  void bare() { while (pushed) clips[--pushed].flat ? c->PopAxisAlignedClip() : c->PopLayer(); }
  void dress() { c->SetTransform(Matrix3x2F::Identity()); for (; pushed < clips.size(); pushed++) wear(clips[pushed]); }
  static void wear(const Clip &q) { if (q.flat) c->PushAxisAlignedClip(q.r, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); else c->PushLayer(D2D1::LayerParameters1(D2D1::InfiniteRect(), q.g.get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, Matrix3x2F::Identity(), 1, nullptr, D2D1_LAYER_OPTIONS1_NONE), nullptr); }
  void stop() { if (now != this) return; bare(), c->EndDraw(), hand ? void() : c->SetTarget(nullptr), now = nullptr; }
  void ready() override {
    stop();
    const Ui::Rect m = std::exchange(news, {});
    if (!of) return;
    if (hand) { if (!of->parent) return; lift(), start(), stop(); } // 꺼내 쓰기만 하는 그림판은 메뉴에 올리지 않는다
    if (of->hold != bmp.get()) { of->hold = bmp.get(), of->paint(); return; }
    if (w > 0 && h > 0) of->paint({m.x / w, m.y / h, m.w / w, m.h / h});
  }
  vector<uint8_t> bgra() override {
    start(), stop();
    if (!hand) return Draw::read(bmp.get(), std::max(1, w), std::max(1, h));
    vector<uint8_t> px((size_t)std::max(1, w) * std::max(1, h) * 4);
    dots->CopyPixels(nullptr, std::max(1, w) * 4, (UINT)px.size(), px.data());
    return px;
  }
  ID2D1Bitmap1 *whole() override { if (!opaque) return nullptr; lift(), start(), stop(); return bmp.get(); }

  // ------------------------------------------------ 칠하기
  Ref<ID2D1Brush> brush(const Fill &f, const Matrix3x2F &m) {
    if (hand && (s.mode != "source-over" || s.filter != "none" || (f.g && f.g->k == Grad::Fan))) lift();
    start();
    const auto plain = [&](const Color &q) { Ref<ID2D1SolidColorBrush> b; c->CreateSolidColorBrush(ink(q, s.alpha), b.out()); return Ref<ID2D1Brush>(std::exchange(b.p, nullptr)); };
    if (!f.g) return plain(f.c);
    Grad &g = *f.g;
    if (g.stops.empty()) return plain({0, 0, 0, 0});
    auto list = g.sorted();
    const double r0 = g.p[2], r1 = g.p[5];
    if (g.k == Grad::Ring && r0 > 0 && r1 > 0) { for (auto &q : list) q.first = (r0 + q.first * (r1 - r0)) / r1; list.insert(list.begin(), {0, list[0].second}); }
    const auto p = D2D1::BrushProperties((float)s.alpha, m);
    if (g.k == Grad::Fan) return fan(g, list, p);
    vector<D2D1_GRADIENT_STOP> v;
    for (const auto &[at, q] : list) v.push_back({(float)std::clamp(at, 0.0, 1.0), ink(q, 1)});
    Ref<ID2D1GradientStopCollection1> sc;
    c->CreateGradientStopCollection(v.data(), (UINT32)v.size(), D2D1_COLOR_SPACE_SRGB, D2D1_COLOR_SPACE_SRGB, D2D1_BUFFER_PRECISION_8BPC_UNORM, D2D1_EXTEND_MODE_CLAMP, D2D1_COLOR_INTERPOLATION_MODE_PREMULTIPLIED, sc.out());
    if (g.k == Grad::Ring) { Ref<ID2D1RadialGradientBrush> b; const float r = (float)std::max(1e-3, r1); c->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({(float)g.p[3], (float)g.p[4]}, {(float)(g.p[0] - g.p[3]), (float)(g.p[1] - g.p[4])}, r, r), p, sc.get(), b.out()); return Ref<ID2D1Brush>(std::exchange(b.p, nullptr)); }
    Ref<ID2D1LinearGradientBrush> b;
    c->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({(float)g.p[0], (float)g.p[1]}, {(float)g.p[2], (float)g.p[3]}), p, sc.get(), b.out());
    return Ref<ID2D1Brush>(std::exchange(b.p, nullptr));
  }
  /** 부채꼴로 도는 색: 점마다 셈한 그림으로 */
  Ref<ID2D1Brush> fan(const Grad &g, const vector<std::pair<double, Color>> &list, D2D1_BRUSH_PROPERTIES p) {
    vector<uint8_t> px((size_t)w * h * 4);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
      double t = (atan2(y + 0.5 - g.p[2], x + 0.5 - g.p[1]) - g.p[0]) / TAU;
      t -= floor(t);
      size_t i = 0;
      while (i < list.size() && list[i].first <= t) i++;
      const Color &a = list[i ? i - 1 : 0].second, &b = list[std::min(i, list.size() - 1)].second;
      const double u = i && i < list.size() && list[i].first > list[i - 1].first ? (t - list[i - 1].first) / (list[i].first - list[i - 1].first) : 0, al = mix(a.a, b.a, u);
      const auto q = [&](double A_, double B_) { return (uint8_t)(mix(A_ * a.a, B_ * b.a, u) * 255 + 0.5); };
      uint8_t *o = &px[((size_t)y * w + x) * 4];
      o[0] = q(a.b, b.b), o[1] = q(a.g, b.g), o[2] = q(a.r, b.r), o[3] = (uint8_t)(al * 255 + 0.5);
    }
    Ref<ID2D1BitmapBrush1> b;
    c->CreateBitmapBrush(Draw::canvas(w, h, px.data()).get(), D2D1::BitmapBrushProperties1(), p, b.out());
    return Ref<ID2D1Brush>(std::exchange(b.p, nullptr));
  }
  /** 섞는 방법에 맞춰 그린다. paint 는 화면의 점 좌표에서 그리고, r 은 그것이 닿는 곳이다 */
  void through(const D2D1_RECT_F &r, const std::function<void()> &paint) {
    start();
    if (s.mode == "source-in" || s.mode == "destination-in" || s.mode == "source-out" || s.mode == "copy" || s.mode == "destination-atop") markAll(); // 그리지 않은 곳도 바뀐다
    else mark(r, s.filter.starts_with("blur(") ? 3 * atof(s.filter.c_str() + 5) + 2 : 0);
    const bool add = s.mode == "lighter", soft = s.filter.starts_with("blur(");
    const bool round = std::any_of(clips.begin(), clips.end(), [](const Clip &q) { return !q.flat; });
    if (!soft && (s.mode == "source-over" || (add && !round))) {
      dress();
      if (add) c->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_ADD);
      paint();
      if (add) c->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
      return;
    }
    static const std::pair<const char *, D2D1_COMPOSITE_MODE> MODES[] = {{"source-over", D2D1_COMPOSITE_MODE_SOURCE_OVER}, {"lighter", D2D1_COMPOSITE_MODE_PLUS}, {"destination-over", D2D1_COMPOSITE_MODE_DESTINATION_OVER}, {"source-in", D2D1_COMPOSITE_MODE_SOURCE_IN}, {"destination-in", D2D1_COMPOSITE_MODE_DESTINATION_IN}, {"source-out", D2D1_COMPOSITE_MODE_SOURCE_OUT}, {"destination-out", D2D1_COMPOSITE_MODE_DESTINATION_OUT}, {"source-atop", D2D1_COMPOSITE_MODE_SOURCE_ATOP}, {"destination-atop", D2D1_COMPOSITE_MODE_DESTINATION_ATOP}, {"xor", D2D1_COMPOSITE_MODE_XOR}, {"copy", D2D1_COMPOSITE_MODE_SOURCE_COPY}};
    D2D1_COMPOSITE_MODE how = D2D1_COMPOSITE_MODE_SOURCE_OVER;
    for (const auto &[n, m] : MODES) if (s.mode == n) how = m;
    bare();
    Ref<ID2D1Bitmap1> page = Draw::canvas(std::max(1, w), std::max(1, h)); // 따로 그린 다음 섞는다
    c->SetTarget(page.get()), c->SetTransform(Matrix3x2F::Identity()), c->Clear();
    if (!soft) for (const Clip &q : clips) wear(q);
    paint();
    if (!soft) for (size_t i = clips.size(); i--;) clips[i].flat ? c->PopAxisAlignedClip() : c->PopLayer();
    c->SetTarget(bmp.get()), c->SetTransform(Matrix3x2F::Identity());
    if (soft) {
      Ref<ID2D1Effect> fx;
      c->CreateEffect(CLSID_D2D1GaussianBlur, fx.out());
      fx->SetInput(0, page.get()), fx->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, (float)atof(s.filter.c_str() + 5));
      dress(), c->DrawImage(fx.get(), D2D1_INTERPOLATION_MODE_LINEAR, how);
    } else c->DrawImage(page.get(), D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR, how);
  }
  ID2D1StrokeStyle *pen(float k) {
    static std::unordered_map<string, Ref<ID2D1StrokeStyle>> all;
    string key = s.cap + "|" + s.join + "|" + std::to_string(s.miter);
    vector<float> d;
    const float w1 = (float)std::max(1e-3, s.width) * k;
    for (const float q : s.dash) d.push_back(q * k / w1), key += "|" + std::to_string(d.back());
    if (d.size() % 2) { const auto two = d; d.insert(d.end(), two.begin(), two.end()); }
    key += "@" + std::to_string(s.dashOff * k / w1);
    auto &p = all[key];
    if (!p) { const auto cap = s.cap == "round" ? D2D1_CAP_STYLE_ROUND : s.cap == "square" ? D2D1_CAP_STYLE_SQUARE : D2D1_CAP_STYLE_FLAT; Draw::d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(cap, cap, cap, s.join == "round" ? D2D1_LINE_JOIN_ROUND : s.join == "bevel" ? D2D1_LINE_JOIN_BEVEL : D2D1_LINE_JOIN_MITER_OR_BEVEL, (float)s.miter, d.empty() ? D2D1_DASH_STYLE_SOLID : D2D1_DASH_STYLE_CUSTOM, (float)(s.dashOff * k / w1)), d.data(), (UINT32)d.size(), p.out()); }
    return p.get();
  }
  Ref<ID2D1Geometry> moved(const Ref<ID2D1Geometry> &g, const Matrix3x2F &m) { Ref<ID2D1TransformedGeometry> t; Draw::d2d->CreateTransformedGeometry(g.get(), m, t.out()); return Ref<ID2D1Geometry>(std::exchange(t.p, nullptr)); }
  /** 칠하거나 그을 모양 (화면의 점 좌표). 넘긴 것이 없으면 지금의 길 */
  Ref<ID2D1Geometry> shapeOf(const A &a, bool odd) { if (Path2 *p = hostOf<Path2>(a[0])) return moved(p->shape(odd), s.M); return path.shape(odd); }
  static bool oddOf(const A &a) { for (uint32_t i = 0; i < a.n; i++) if (a[i].is(Kind::str)) return str(a[i]) == "evenodd"; return false; }
  void outline(const Ref<ID2D1Geometry> &g, const Matrix3x2F &m) {
    const float kx = hypotf(m._11, m._12), ky = hypotf(m._21, m._22);
    if (kx < 1e-6 || ky < 1e-6 || s.width <= 0) return;
    const auto b = brush(s.stroke, m);
    D2D1_RECT_F r = around(g.get());
    const float wide = (float)(s.width * std::max(kx, ky) * (s.join == "miter" ? std::min(s.miter, 10.0) : 1.5) / 2);
    r = {r.left - wide, r.top - wide, r.right + wide, r.bottom + wide};
    if (std::fabs(kx - ky) < 1e-3 * kx) { through(r, [&] { c->DrawGeometry(g.get(), b.get(), (float)s.width * kx, pen(kx)); }); return; }
    Matrix3x2F back = m;
    back.Invert();
    const auto own = moved(g, back);
    const auto b2 = brush(s.stroke, Matrix3x2F::Identity());
    through(r, [&] { c->SetTransform(m), c->DrawGeometry(own.get(), b2.get(), (float)s.width, pen(1)), c->SetTransform(Matrix3x2F::Identity()); });
  }

  // ------------------------------------------------ 글
  D2D1_POINT_2F spot(const Ui::Shaped &r, double x, double y) {
    if (s.align == "center") x -= r.w / 2; else if (s.align == "right" || s.align == "end") x -= r.w;
    if (s.base != "alphabetic") { const Ui::Em e = Ui::emOf(s.face); y += s.base == "middle" ? (e.up - e.down) / 2 : s.base == "top" || s.base == "hanging" ? e.up : -e.down; }
    return {(float)x, (float)y};
  }
  void words(const A &a, bool line) {
    const string t = str(a[0]);
    if (t.empty()) return;
    const auto r = Ui::shape(s.face, t);
    const D2D1_POINT_2F p = spot(*r, num(a[1]), num(a[2]));
    const Matrix3x2F m = s.M;
    if (line) { outline(moved(Ui::outline(*r), Matrix3x2F::Translation(p.x, p.y) * m), m); return; }
    const auto b = brush(s.fill, Matrix3x2F::Identity());
    const Ui::Em e = Ui::emOf(s.face);
    const float more = (float)(e.up + e.down); // 기운 글자와 위아래로 나가는 획까지
    through(around(m, {p.x - more, p.y - more * 2, p.x + (float)r->w + more, p.y + more * 2}), [&] { c->SetTransform(m), Ui::glyphs(c, *r, p.x, p.y, b.get()), c->SetTransform(Matrix3x2F::Identity()); });
  }
  V measure(const string &t) {
    const auto r = Ui::shape(s.face, t);
    const Ui::Metrics m = Ui::metrics(s.face);
    D2D1_RECT_F b{};
    if (!t.empty()) Ui::outline(*r)->GetBounds(nullptr, &b);
    if (b.left > b.right) b = {};
    const double y = spot(*r, 0, 0).y, x = spot(*r, 0, 0).x;
    return obj({{A_width, V(r->w)}, {A_actualBoundingBoxAscent, V(-(double)b.top - y)}, {A_actualBoundingBoxDescent, V((double)b.bottom + y)}, {A_actualBoundingBoxLeft, V(-(double)b.left - x)}, {A_actualBoundingBoxRight, V((double)b.right + x)}, {A_fontBoundingBoxAscent, V(m.asc - y)}, {A_fontBoundingBoxDescent, V(m.desc + y)}});
  }

  // ------------------------------------------------ 그림
  void picture(const A &a) {
    lift();
    Ref<ID2D1Bitmap1> from;
    double fw = 0, fh = 0;
    vector<Ref<ID2D1Bitmap1>> mip;
    bool down = false; // 위아래가 뒤집힌 그림
    if (Node *n = hostOf<Node>(a[0]); n && n->e->tag == "img") {
      if (Draw::Pic *p = Draw::pic(n->e->attr("src"))) fw = p->w, fh = p->h, mip = p->mip;
    } else if (Board *b = boardOf(a[0])) {
      if (Ctx *q = dynamic_cast<Ctx *>(b)) { q->lift(), q->start(), q->stop(), from = q->bmp; }
      else if (now) now->stop(); // 앞서 빌린 그림으로 그리던 것을 먼저 마친다
      if (!from) if (ID2D1Bitmap1 *q = b->lend()) q->AddRef(), from = Ref<ID2D1Bitmap1>(q), down = true;
      if (!from) from = Draw::canvas(std::max(1, b->w), std::max(1, b->h), b->bgra().data());
      fw = b->w, fh = b->h, mip = {from};
    }
    if (mip.empty() || !fw || !fh) return;
    const auto n = [&](uint32_t i) { return num(a[i]); };
    double sx = 0, sy = 0, sw = fw, sh = fh, x = n(1), y = n(2), w1 = fw, h1 = fh;
    if (a.n >= 9) sx = n(1), sy = n(2), sw = n(3), sh = n(4), x = n(5), y = n(6), w1 = n(7), h1 = n(8);
    else if (a.n >= 5) w1 = n(3), h1 = n(4);
    if (sw <= 0 || sh <= 0 || !w1 || !h1) return;
    const Matrix3x2F m = s.M;
    const double shrink = std::max(1e-6, std::min(std::fabs(w1) * hypot(m._11, m._12) / sw, std::fabs(h1) * hypot(m._21, m._22) / sh)); // 화면에서 몇 배로 작아지는지
    size_t lv = 0;
    while (lv + 1 < mip.size() && shrink * (1 << (lv + 1)) <= 1.0) lv++;
    const double kx = mip[lv]->GetSize().width / fw, ky = mip[lv]->GetSize().height / fh;
    if (down) sy = fh - sy - sh;
    const D2D1_RECT_F to = D2D1::RectF((float)x, (float)y, (float)(x + w1), (float)(y + h1)), at = D2D1::RectF((float)(sx * kx), (float)(sy * ky), (float)((sx + sw) * kx), (float)((sy + sh) * ky));
    through(around(m, to), [&] { c->SetTransform(down ? Matrix3x2F(1, 0, 0, -1, 0, to.top + to.bottom) * m : m), c->DrawBitmap(mip[lv].get(), &to, (float)s.alpha, s.smooth ? D2D1_INTERPOLATION_MODE_LINEAR : D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR, &at), c->SetTransform(Matrix3x2F::Identity()); });
  }

  // ------------------------------------------------ 이름들
  static void paintOf(Fill &f, const V &v) { if (Grad *g = hostOf<Grad>(v)) f.v = v, f.g = g; else if (v.is(Kind::str)) f.v = v, f.g = nullptr, f.c = Ui::colorOf(str(v)); }
  V get(Atom k) override {
    switch (k) {
      case A_canvas: return V(static_cast<Cell *>(node));
      case A_fillStyle: return s.fill.v;
      case A_strokeStyle: return s.stroke.v;
      case A_globalAlpha: return s.alpha;
      case A_lineWidth: return s.width;
      case A_font: return V(s.font);
      case A_globalCompositeOperation: return V(s.mode);
      case A_filter: return V(s.filter);
      case A_textAlign: return V(s.align);
      case A_textBaseline: return V(s.base);
      default: return Host::get(k);
    }
  }
  void set(Atom k, const V &v) override {
    switch (k) {
      case A_fillStyle: paintOf(s.fill, v); return;
      case A_strokeStyle: paintOf(s.stroke, v); return;
      case A_globalAlpha: if (const double a = num(v); a >= 0 && a <= 1) s.alpha = a; return;
      case A_lineWidth: if (const double a = num(v); a > 0) s.width = a; return;
      case A_miterLimit: s.miter = num(v); return;
      case A_lineDashOffset: s.dashOff = num(v); return;
      case A_lineCap: s.cap = str(v); return;
      case A_lineJoin: s.join = str(v); return;
      case A_font: s.font = str(v), s.face = Ui::fontFlow(s.font); return;
      case A_textAlign: s.align = str(v); return;
      case A_textBaseline: s.base = str(v); return;
      case A_globalCompositeOperation: s.mode = str(v); return;
      case A_filter: s.filter = str(v); return;
      case A_imageSmoothingEnabled: s.smooth = truthy(v); return;
      case A_imageSmoothingQuality: return;
      default: Host::set(k, v);
    }
  }
  bool can(Atom k) override {
    if (pathy(k)) return true;
    switch (k) { case A_save: case A_restore: case A_translate: case A_rotate: case A_scale: case A_transform: case A_setTransform: case A_resetTransform: case A_beginPath: case A_fill: case A_stroke: case A_clip: case A_fillRect: case A_strokeRect: case A_clearRect: case A_fillText: case A_strokeText: case A_measureText: case A_drawImage: case A_getImageData: case A_createLinearGradient: case A_createRadialGradient: case A_createConicGradient: case A_setLineDash: return true; default: return false; }
  }
  V call(Atom k, const A &a) override {
    const auto n = [&](uint32_t i) { return (float)num(a[i]); };
    if (path.draw(k, a, s.M)) return V();
    switch (k) {
      case A_save: s.clips = clips.size(), stack.push_back(s); return V();
      case A_restore: if (stack.empty()) return V(); s = std::move(stack.back()), stack.pop_back(); while (clips.size() > s.clips) { if (now == this && pushed == clips.size()) clips.back().flat ? c->PopAxisAlignedClip() : c->PopLayer(), pushed--; clips.pop_back(); } return V();
      case A_translate: s.M = Matrix3x2F::Translation(n(0), n(1)) * s.M; return V();
      case A_rotate: s.M = Matrix3x2F::Rotation((float)(num(a[0]) * 180 / PI)) * s.M; return V();
      case A_scale: s.M = Matrix3x2F::Scale(n(0), n(1)) * s.M; return V();
      case A_transform: s.M = Matrix3x2F(n(0), n(1), n(2), n(3), n(4), n(5)) * s.M; return V();
      case A_setTransform: s.M = a.n ? Matrix3x2F(n(0), n(1), n(2), n(3), n(4), n(5)) : Matrix3x2F::Identity(); return V();
      case A_resetTransform: s.M = Matrix3x2F::Identity(); return V();
      case A_beginPath: path = {}; return V();
      case A_fill: { const auto g = shapeOf(a, oddOf(a)); const auto b = brush(s.fill, s.M); through(around(g.get()), [&] { c->FillGeometry(g.get(), b.get()); }); return V(); }
      case A_stroke: outline(shapeOf(a, false), s.M); return V();
      case A_clip: { const auto g = shapeOf(a, oddOf(a)); clips.push_back({false, around(g.get()), g}); return V(); }
      case A_fillRect: { const D2D1_RECT_F r = D2D1::RectF(n(0), n(1), n(0) + n(2), n(1) + n(3)); const auto b = brush(s.fill, Matrix3x2F::Identity()); const Matrix3x2F m = s.M; through(around(m, r), [&] { c->SetTransform(m), c->FillRectangle(r, b.get()), c->SetTransform(Matrix3x2F::Identity()); }); return V(); }
      case A_strokeRect: { Trail t; t.rect(s.M, num(a[0]), num(a[1]), num(a[2]), num(a[3])), outline(t.shape(false), s.M); return V(); }
      case A_clearRect: {
        start();
        const D2D1_RECT_F r = around(s.M, D2D1::RectF(n(0), n(1), n(0) + n(2), n(1) + n(3)));
        if (clips.empty() && r.left <= 0.01f && r.top <= 0.01f && r.right >= w - 0.01f && r.bottom >= h - 0.01f && !s.M._12 && !s.M._21) news = Ui::unite(news, full), full = {}; // 모두 지웠다
        else mark(r);
      }
        dress(), c->SetTransform(s.M), c->PushAxisAlignedClip(D2D1::RectF(n(0), n(1), n(0) + n(2), n(1) + n(3)), D2D1_ANTIALIAS_MODE_ALIASED), c->Clear(bare0()), c->PopAxisAlignedClip(), c->SetTransform(Matrix3x2F::Identity()); return V();
      case A_fillText: words(a, false); return V();
      case A_strokeText: words(a, true); return V();
      case A_measureText: return measure(str(a[0]));
      case A_drawImage: picture(a); return V();
      case A_getImageData: {
        const int x = toInt(num(a[0])), y = toInt(num(a[1])), W = toInt(num(a[2])), H = toInt(num(a[3]));
        const auto px = pixels();
        Bytes *b = cell<Bytes>((size_t)std::max(0, W) * std::max(0, H) * 4);
        for (int v = 0; v < H; v++) for (int u = 0; u < W; u++) if (x + u >= 0 && y + v >= 0 && x + u < w && y + v < h) memcpy(b->p + ((size_t)v * W + u) * 4, &px[((size_t)(y + v) * w + x + u) * 4], 4);
        return obj({{A_width, V(W)}, {A_height, V(H)}, {A_data, V(static_cast<Cell *>(cell<Typed>(Ty::u8c, b, b->p, b->n)))}});
      }
      case A_createLinearGradient: case A_createRadialGradient: case A_createConicGradient: { Grad *g = cell<Grad>(); g->k = k == A_createLinearGradient ? Grad::Line : k == A_createRadialGradient ? Grad::Ring : Grad::Fan; for (uint32_t i = 0; i < 6 && i < a.n; i++) g->p[i] = num(a[i]); return V(static_cast<Cell *>(g)); }
      case A_setLineDash: s.dash.clear(); if (a[0].is(Kind::arr)) for (const V &v : R(a[0])->v) s.dash.push_back((float)num(v)); return V();
      default: return Host::call(k, a);
    }
  }
};

// ------------------------------------------------ 그림 물건
struct Blob final : Host { // 그린 그림이나 받은 파일
  int w = 0, h = 0;
  vector<uint8_t> px; // RGBA
  string file, body;
  const char *name() const override { return "Blob"; }
  V get(Atom k) override { return k == A_size ? V((double)(px.empty() ? body.size() : px.size())) : Host::get(k); }
  bool can(Atom k) override { return k == A_text || k == A_arrayBuffer; }
  V call(Atom k, const A &a) override { return k == A_text ? resolved(V(body)) : k == A_arrayBuffer ? resolved(bytesOf(body.data(), body.size())) : Host::call(k, a); }
};
struct Raster final : Host { // ImageBitmap
  int w = 0, h = 0;
  std::shared_ptr<const vector<uint8_t>> px;
  const char *name() const override { return "ImageBitmap"; }
  V get(Atom k) override { return k == A_width ? V(w) : k == A_height ? V(h) : Host::get(k); }
  bool can(Atom k) override { return k == A_close; }
  V call(Atom k, const A &a) override { if (k == A_close) return px = nullptr, V(); return Host::call(k, a); }
};
} // namespace

vector<uint8_t> Board::pixels() {
  auto px = bgra();
  for (size_t i = 0; i + 3 < px.size(); i += 4) { const int a = px[i + 3]; std::swap(px[i], px[i + 2]); if (a && a < 255) for (int j = 0; j < 3; j++) px[i + j] = (uint8_t)std::min(255, (px[i + j] * 255 + a / 2) / a); }
  return px;
}
V context2d(Node &n, const V &opts) {
  Ctx *q = cell<Ctx>(n);
  if (!nullish(opts)) { const V a = get(opts, A_alpha); q->opaque = !nullish(a) && !truthy(a), q->often = q->hand = truthy(get(opts, A_willReadFrequently)); }
  q->w = n.e->hasAttr("width") ? atoi(n.e->attr("width").c_str()) : 300, q->h = n.e->hasAttr("height") ? atoi(n.e->attr("height").c_str()) : 150;
  n.e->canvas = static_cast<Board *>(q);
  return V(static_cast<Cell *>(q));
}
Board *boardOf(const V &v) { Node *n = hostOf<Node>(v); return n ? (Board *)n->e->canvas : nullptr; }
void readyBoards() {
  const auto list = std::move(wet);
  wet.clear();
  for (Ctx *q : list) q->ready();
}
std::shared_ptr<const vector<uint8_t>> pictureOf(const V &v, int &w, int &h) {
  if (Raster *r = hostOf<Raster>(v)) { w = r->w, h = r->h; return r->px; }
  if (v.is(Kind::obj)) { // getImageData 로 꺼낸 점들
    const uint8_t *p;
    size_t n;
    w = toInt(num(get(v, A_width))), h = toInt(num(get(v, A_height)));
    if (w < 1 || h < 1 || !spanOf(get(v, A_data), p, n) || n < (size_t)w * h * 4) return nullptr;
    return std::make_shared<const vector<uint8_t>>(p, p + (size_t)w * h * 4);
  }
  if (Board *b = boardOf(v)) { w = b->w, h = b->h; return std::make_shared<const vector<uint8_t>>(b->pixels()); }
  if (Node *n = hostOf<Node>(v); n && n->e->tag == "img") {
    const auto px = Draw::dots(n->e->attr("src"), w, h);
    return w > 0 ? px : nullptr;
  }
  return nullptr;
}
V blobOf(int w, int h, vector<uint8_t> rgba) { Blob *b = cell<Blob>(); b->w = w, b->h = h, b->px = std::move(rgba); return V(static_cast<Cell *>(b)); }
V fileBlob(const string &name, string body) { Blob *b = cell<Blob>(); b->file = name, b->body = std::move(body); return V(static_cast<Cell *>(b)); }

/** 주소를 푼다: 아래 파일들은 꾸러미의 이름으로, 나머지는 그대로 */
static V urlOf(const A &a) {
  string s = str(a[0]);
  const string base = nullish(a[1]) ? "" : str(a[1]);
  if (s.find("://") == s.npos && !s.starts_with("data:") && !s.starts_with("blob:")) {
    while (s.starts_with("./")) s.erase(0, 2);
    const size_t host = base.find('/', base.find("://") + 3);
    s = s.starts_with("/") ? base.substr(0, host) + s : base.substr(0, base.rfind('/') + 1) + s;
  }
  const size_t q = s.find('?'), p = s.find('/', s.find("://") + 3);
  return obj({{A_href, V(s)}, {A_pathname, V(p == s.npos ? "/" : s.substr(p, q == s.npos ? s.npos : q - p))}, {A_search, V(q == s.npos ? "" : s.substr(q))}, {A_toString, fn([s](const A &) -> V { return V(s); })}});
}
void openCanvas() {
  gcRoots.push_back([](Marker &) {});
  maker("Path2D", [](const A &a) { Path2 *p = cell<Path2>(); if (a[0].is(Kind::str)) p->d = str(a[0]); return V(static_cast<Cell *>(p)); });
  static int id = 1;
  maker("URL", urlOf, {}, [](Atom k, const A &a) -> V {
    if (k == A_createObjectURL) {
      Blob *b = hostOf<Blob>(a[0]);
      const string n = "blob:" + std::to_string(id++);
      if (!b || b->px.empty()) return V(n);
      vector<u8> px = b->px;
      for (size_t i = 0; i + 3 < px.size(); i += 4) { const int al = px[i + 3], r = px[i]; px[i] = (u8)((px[i + 2] * al + 127) / 255), px[i + 1] = (u8)((px[i + 1] * al + 127) / 255), px[i + 2] = (u8)((r * al + 127) / 255); }
      return Draw::give(n, b->w, b->h, std::move(px)), V(n);
    }
    if (k == A_revokeObjectURL) return Draw::give(str(a[0]), 0, 0, {}), V();
    typeError("URL 에 없는 이름");
  });
  offer("createImageBitmap", fn([](const A &a) -> V {
    V out;
    Promise *p = promised(out);
    Blob *b = hostOf<Blob>(a[0]);
    Raster *r = cell<Raster>();
    const V made = V(static_cast<Cell *>(r));
    if (b && !b->px.empty()) { r->w = b->w, r->h = b->h, r->px = std::make_shared<const vector<uint8_t>>(b->px), settle(p, made); return out; }
    Draw::soon(b ? b->file : "", [done = Keep(out), made = Keep(made), file = b ? b->file : string()] {
      Raster *r = hostOf<Raster>(made.get());
      Promise *p = static_cast<Promise *>(done.get().c());
      r->px = Draw::dots(file, r->w, r->h);
      if (r->w) settle(p, made.get()); else reject(p, error(A_Error, "그림을 풀 수 없습니다: " + file));
    });
    return out;
  }));
}
} // namespace Web
