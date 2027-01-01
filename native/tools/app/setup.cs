// 설치 프로그램. 이 파일 하나에 게임이 모두 들어 있다. 관리자 권한 없이 내 계정에만 설치한다.
// 쓰기: SHADOWS-Setup.exe            창을 띄워 설치한다
//       SHADOWS-Setup.exe /install "폴더"   창 없이 그 폴더에 설치한다
//       SHADOWS-Setup.exe /unpack "폴더"    풀기만 한다. 바로 가기와 등록은 하지 않는다 (시험용)
using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.IO;
using System.Reflection;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

static class Setup {
  public const string Name = "SHADOWS";
  static readonly Assembly Me = Assembly.GetExecutingAssembly();
  public static readonly string Home = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Programs", Name);
  const string Key = @"Software\Microsoft\Windows\CurrentVersion\Uninstall\SHADOWS-Hex";
  /** 처음 보여 줄 설치 위치: 전에 설치한 곳이 있으면 그곳 */
  public static string Place() {
    using (Microsoft.Win32.RegistryKey k = Microsoft.Win32.Registry.CurrentUser.OpenSubKey(Key)) {
      string d = k == null ? null : k.GetValue("InstallLocation") as string;
      return !string.IsNullOrEmpty(d) && Directory.Exists(d) ? d : Home;
    }
  }
  /** 게임을 켜는 앱 SHADOW.net 이 설치되어 있는지 */
  public static bool Net() {
    using (Microsoft.Win32.RegistryKey k = Microsoft.Win32.Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Uninstall\SHADOW.net")) {
      string d = k == null ? null : k.GetValue("InstallLocation") as string;
      return !string.IsNullOrEmpty(d) && File.Exists(Path.Combine(d, "SHADOW.net.exe"));
    }
  }
  public static Stream Part(string n) { return Me.GetManifestResourceStream(n); }

  [STAThread]
  static int Main(string[] a) {
    if (a.Length == 2 && (a[0] == "/install" || a[0] == "/unpack")) {
      if (Running() && a[0] == "/install") return 2;
      try { Unpack(a[1], p => { }); if (a[0] == "/install") Register(Path.GetFullPath(a[1])); return 0; } catch { return 1; }
    }
    Application.EnableVisualStyles();
    Application.SetCompatibleTextRenderingDefault(false);
    Application.Run(new SetupWindow());
    return 0;
  }
  public static bool Running() { Mutex m; if (!Mutex.TryOpenExisting("SHADOWS.Game", out m)) return false; m.Dispose(); return true; }

  public static void Unpack(string dir, Action<int> say) {
    Directory.CreateDirectory(dir);
    Save("game.pak", Path.Combine(dir, "game.pak"), say);
    Save("licenses.txt", Path.Combine(dir, "licenses.txt"), null);
    Save("app.exe", Path.Combine(dir, Name + ".exe"), null);
    try { if (Directory.Exists(Path.Combine(dir, "next"))) Directory.Delete(Path.Combine(dir, "next"), true); } catch { } // 받다 만 업데이트가 새로 설치한 것을 덮지 않게
  }
  static void Save(string part, string to, Action<int> say) {
    using (Stream s = Part(part)) using (FileStream f = File.Create(to)) {
      byte[] b = new byte[1 << 20];
      for (int n; (n = s.Read(b, 0, b.Length)) > 0;) { f.Write(b, 0, n); if (say != null) say((int)(s.Position * 100 / s.Length)); }
    }
  }

  /** 바탕화면과 시작 메뉴의 바로 가기, 윈도우의 '설치된 앱' 목록 */
  public static void Register(string dir) {
    string exe = Path.Combine(dir, Name + ".exe");
    dynamic shell = Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
    foreach (Environment.SpecialFolder f in new[] { Environment.SpecialFolder.DesktopDirectory, Environment.SpecialFolder.Programs }) {
      dynamic l = null;
      foreach (string n in new[] { "", " PC", " PC 2", " PC 3" }) { // 크롬으로 설치한 앱처럼 이름이 같은 다른 바로 가기는 덮어쓰지 않는다
        string p = Path.Combine(Environment.GetFolderPath(f), Name + n + ".lnk");
        l = shell.CreateShortcut(p);
        if (!File.Exists(p) || Path.GetFileName((string)l.TargetPath) == Name + ".exe") break;
        l = null;
      }
      if (l == null) continue;
      l.TargetPath = exe;
      l.WorkingDirectory = dir;
      l.IconLocation = exe + ",0";
      l.Save();
    }
    long size = 0;
    foreach (string f in Directory.GetFiles(dir, "*", SearchOption.AllDirectories)) size += new FileInfo(f).Length;
    using (Microsoft.Win32.RegistryKey k = Microsoft.Win32.Registry.CurrentUser.CreateSubKey(Key)) {
      k.SetValue("DisplayName", Name);
      k.SetValue("DisplayIcon", exe);
      k.SetValue("DisplayVersion", Me.GetName().Version.ToString(3));
      k.SetValue("Publisher", Name);
      k.SetValue("InstallLocation", dir);
      k.SetValue("UninstallString", "\"" + exe + "\" /uninstall");
      k.SetValue("URLInfoAbout", "https://gunhe7.github.io/seven-shadows/");
      k.SetValue("EstimatedSize", (int)(size / 1024));
      k.SetValue("NoModify", 1);
      k.SetValue("NoRepair", 1);
    }
  }
}

/** 설치 창: 게임의 배경 위에 제목과 단추 하나 */
class SetupWindow : Form {
  readonly Image back = Image.FromStream(Setup.Part("back.jpg")), logo = Image.FromStream(Setup.Part("logo.png")), gold = Image.FromStream(Setup.Part("go.png")), bright = Image.FromStream(Setup.Part("go-hot.png")); // 단추는 게임의 금속 단추를 찍은 것이다
  readonly float k; // 화면 배율
  Rectangle go, x, spot;
  bool hotGo, hotX, hotSpot, busy, over; // over = 다 놓았는데 SHADOW.net 이 없다
  string dir = Setup.Place();
  int done = -1;
  string say = "";
  Point grab;

  public SetupWindow() {
    using (Graphics g = CreateGraphics()) k = g.DpiX / 96f;
    Text = Setup.Name + " 설치";
    Icon = new Icon(Setup.Part("icon.ico"));
    AutoScaleMode = AutoScaleMode.None;
    FormBorderStyle = FormBorderStyle.None;
    StartPosition = FormStartPosition.CenterScreen;
    ClientSize = new Size(P(760), P(430));
    DoubleBuffered = true;
    KeyPreview = true;
    go = new Rectangle(P(265), P(301), P(230), P(66));
    x = new Rectangle(P(716), P(10), P(34), P(34));
    spot = new Rectangle(P(130), P(374), P(500), P(34));
  }
  int P(float v) { return (int)Math.Round(v * k); }

  protected override void OnPaint(PaintEventArgs e) {
    Graphics g = e.Graphics;
    g.InterpolationMode = InterpolationMode.HighQualityBicubic;
    g.SmoothingMode = SmoothingMode.AntiAlias;
    g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
    g.DrawImage(back, ClientRectangle);
    Rectangle low = new Rectangle(0, ClientSize.Height - P(210), ClientSize.Width, P(210)); // 글이 잘 보이게 아래를 어둡게
    using (Brush b = new LinearGradientBrush(new Rectangle(low.X, low.Y - 1, low.Width, low.Height + 2), Color.FromArgb(0, 8, 4, 20), Color.FromArgb(225, 8, 4, 20), 90f)) g.FillRectangle(b, low);
    int w = P(430), h = w * logo.Height / logo.Width;
    g.DrawImage(logo, new Rectangle((ClientSize.Width - w) / 2, P(150) - h / 2, w, h));
    using (Pen p = new Pen(Color.FromArgb(120, 214, 178, 112), k)) g.DrawRectangle(p, k / 2, k / 2, ClientSize.Width - k, ClientSize.Height - k);
    using (Pen p = new Pen(hotX ? Color.White : Color.FromArgb(180, 200, 190, 220), 1.6f * k)) { int m = P(11); g.DrawLine(p, x.X + m, x.Y + m, x.Right - m, x.Bottom - m); g.DrawLine(p, x.Right - m, x.Y + m, x.X + m, x.Bottom - m); }
    if (done >= 0) { // 진행 막대
      Rectangle r = new Rectangle(P(180), P(334), P(400), P(8));
      using (Brush b = new SolidBrush(Color.FromArgb(190, 10, 5, 22))) g.FillRectangle(b, r);
      using (Pen q = new Pen(Color.FromArgb(190, 201, 154, 74), k)) g.DrawRectangle(q, r.X - P(3), r.Y - P(3), r.Width + P(6) - 1, r.Height + P(6) - 1);
      if (done > 0) using (Brush b = new LinearGradientBrush(new Rectangle(r.X, r.Y - 1, r.Width, r.Height + 2), Color.FromArgb(255, 240, 190), Color.FromArgb(201, 154, 74), 90f)) g.FillRectangle(b, r.X, r.Y, r.Width * done / 100, r.Height);
    } else {
      Image b = hotGo ? bright : gold;
      int m = go.Width * 10 / 250; // 그림 둘레의 빈 자리
      g.DrawImage(b, new Rectangle(go.X - m, go.Y - m, go.Width + m * 2, (go.Width + m * 2) * b.Height / b.Width));
    }
    bool pick = !busy && say == "";
    Write(g, pick ? "설치 위치  " + dir + "   바꾸기" : say, 10.5f, (pick || over) && hotSpot ? FontStyle.Underline : FontStyle.Regular, (pick || over) && hotSpot ? Color.White : Color.FromArgb(222, 212, 240), new Rectangle(P(20), P(374), ClientSize.Width - P(40), P(34)));
  }
  static void Write(Graphics g, string t, float pt, FontStyle s, Color c, Rectangle r) {
    using (Font f = new Font("Malgun Gothic", pt, s)) TextRenderer.DrawText(g, t, f, r, c, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix | TextFormatFlags.EndEllipsis);
  }

  protected override void OnMouseMove(MouseEventArgs e) {
    if (e.Button == MouseButtons.Left && !grab.IsEmpty) { Location = new Point(Left + e.X - grab.X, Top + e.Y - grab.Y); return; }
    hotGo = !busy && !over && go.Contains(e.Location);
    hotX = x.Contains(e.Location);
    hotSpot = !busy && spot.Contains(e.Location);
    Cursor = hotGo || hotX || hotSpot ? Cursors.Hand : Cursors.Default;
    Invalidate();
  }
  protected override void OnMouseDown(MouseEventArgs e) { grab = go.Contains(e.Location) || x.Contains(e.Location) || spot.Contains(e.Location) ? Point.Empty : e.Location; }
  protected override void OnMouseUp(MouseEventArgs e) {
    grab = Point.Empty;
    if (x.Contains(e.Location) && !busy) Close();
    else if (go.Contains(e.Location)) Install();
    else if (spot.Contains(e.Location) && over) Get();
    else if (spot.Contains(e.Location) && !busy) Pick();
  }
  /** SHADOW.net 을 받는 쪽을 연다 */
  void Get() { Process.Start("https://gunhe7.github.io/shadow/#net"); Close(); }
  /** 설치할 곳을 고른다. 고른 폴더 안에 게임 폴더를 따로 만든다 */
  void Pick() {
    using (FolderBrowserDialog d = new FolderBrowserDialog { Description = "게임을 설치할 곳을 고르세요. 그 안에 SHADOWS 폴더를 만듭니다." }) {
      if (d.ShowDialog(this) == DialogResult.OK) dir = string.Equals(Path.GetFileName(d.SelectedPath), Setup.Name, StringComparison.OrdinalIgnoreCase) ? d.SelectedPath : Path.Combine(d.SelectedPath, Setup.Name);
    }
    say = "";
    Invalidate();
  }
  protected override void OnKeyDown(KeyEventArgs e) { if (e.KeyCode == Keys.Enter) { if (over) Get(); else Install(); } else if (e.KeyCode == Keys.Escape && !busy) Close(); }
  protected override void OnFormClosing(FormClosingEventArgs e) { if (busy && e.CloseReason == CloseReason.UserClosing) e.Cancel = true; base.OnFormClosing(e); }

  async void Install() {
    if (busy || over) return;
    if (Setup.Running()) { say = "게임이 켜져 있습니다. 게임을 끄고 다시 눌러 주세요."; Invalidate(); return; }
    busy = true;
    hotGo = false;
    done = 0;
    say = "설치하는 중";
    Invalidate();
    try {
      await Task.Run(() => Setup.Unpack(dir, p => { if (p != done) { done = p; BeginInvoke((Action)Invalidate); } }));
      Setup.Register(dir);
      if (!Setup.Net()) { // 게임은 SHADOW.net 에서만 켜진다
        busy = false;
        over = true;
        spot = new Rectangle(P(20), P(374), ClientSize.Width - P(40), P(34)); // 글 어디를 눌러도 된다
        done = 100;
        say = "설치를 마쳤습니다. 게임은 SHADOW.net에서 켭니다. 여기를 눌러 SHADOW.net을 받으세요.";
        Invalidate();
        return;
      }
      Process.Start(new ProcessStartInfo(Path.Combine(dir, Setup.Name + ".exe")) { WorkingDirectory = dir, UseShellExecute = false });
      busy = false;
      Close();
    } catch (UnauthorizedAccessException) {
      busy = false;
      done = -1;
      say = "그 폴더에는 설치할 수 없습니다. 여기를 눌러 다른 곳을 고르세요.";
      Invalidate();
    } catch (Exception q) {
      busy = false;
      done = -1;
      say = "설치하지 못했습니다. " + q.Message;
      Invalidate();
    }
  }
}
