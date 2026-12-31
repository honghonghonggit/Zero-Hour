using System; using System.Drawing; using System.Drawing.Drawing2D; using System.Drawing.Imaging; using System.Windows.Forms;
// 창에 직접 그리는 프로그램. 끌면 선이 그어지고, 단추를 누르면 그린 것을 그림으로 옮겨 점의 색을 적는다. 각본은 w_draw.txt, 나와야 할 것은 w_draw.want
class Board : Control { public Board() { DoubleBuffered = true; ResizeRedraw = true; } Point? a; Point b; public int Paints; protected override void OnMouseDown(MouseEventArgs e) { a = b = e.Location; base.OnMouseDown(e); } protected override void OnMouseMove(MouseEventArgs e) { if (e.Button == MouseButtons.Left) { b = e.Location; Invalidate(); } base.OnMouseMove(e); }
    protected override void OnPaint(PaintEventArgs e) { Paints++; Graphics g = e.Graphics; using (var l = new LinearGradientBrush(ClientRectangle, Color.White, Color.LightSteelBlue, 90f)) g.FillRectangle(l, ClientRectangle); g.TranslateTransform(100, 60); g.RotateTransform(30); g.FillRectangle(Brushes.Orange, -20, -20, 40, 40); g.ResetTransform(); if (a != null) using (var p = new Pen(Color.Red, 5)) g.DrawLine(p, a.Value, b); g.DrawRectangle(Pens.Black, 0, 0, Width - 1, Height - 1); base.OnPaint(e); } }
class F : Form {
    static Bitmap Dot(Color c, int n) { var b = new Bitmap(n, n); using (var g = Graphics.FromImage(b)) { g.SmoothingMode = SmoothingMode.AntiAlias; g.FillEllipse(new SolidBrush(c), 1, 1, n - 3, n - 3); } return b; }
    static string At(Bitmap b, int x, int y) { return b.GetPixel(x, y).ToArgb().ToString("X8"); }
    F() {
        Text = "그림판"; ClientSize = new Size(420, 260); var tile = new Bitmap(16, 16); using (var g = Graphics.FromImage(tile)) { g.Clear(Color.Honeydew); g.FillRectangle(Brushes.PaleGreen, 0, 0, 8, 8); } BackgroundImage = tile;
        var ic = new Bitmap(16, 16); using (var g = Graphics.FromImage(ic)) g.FillEllipse(Brushes.Crimson, 1, 1, 13, 13); Icon = Icon.FromHandle(ic.GetHicon());
        var board = new Board { Bounds = new Rectangle(10, 10, 200, 120) }; var log = new Label { Bounds = new Rectangle(10, 200, 400, 50), BackColor = Color.White, UseMnemonic = false };
        var a = new Button { Bounds = new Rectangle(230, 10, 170, 32), Text = "확인", Image = Dot(Color.SeaGreen, 18), TextImageRelation = TextImageRelation.ImageBeforeText }; var f = new Button { Bounds = new Rectangle(230, 50, 80, 32), Text = "평평", FlatStyle = FlatStyle.Flat, BackColor = Color.SteelBlue, ForeColor = Color.White }; f.FlatAppearance.BorderSize = 0;
        var c = new Button { Bounds = new Rectangle(320, 50, 80, 32), Text = "색", BackColor = Color.Gold }; var o = new Button { Bounds = new Rectangle(230, 90, 80, 32), Text = "X" }; o.Paint += (s, e) => e.Graphics.FillRectangle(Brushes.Blue, 4, 4, 6, 6); var d = new Button { Bounds = new Rectangle(320, 90, 80, 32), Enabled = false, Image = Dot(Color.Red, 18) };
        var t = new Label { Bounds = new Rectangle(10, 140, 200, 24), Text = "비치는 글자", BackColor = Color.Transparent }; var i = new Label { Bounds = new Rectangle(10, 168, 60, 24), Image = Dot(Color.Purple, 20), ImageAlign = ContentAlignment.MiddleLeft, BackColor = Color.FromArgb(128, Color.Yellow) };
        var z = new Panel { Bounds = new Rectangle(230, 130, 80, 60), BackgroundImage = Dot(Color.Teal, 30), BackgroundImageLayout = ImageLayout.Zoom, BackColor = Color.White, BorderStyle = BorderStyle.FixedSingle }; var y = new CheckBox { Bounds = new Rectangle(320, 130, 90, 24), Text = "누름", Appearance = Appearance.Button, FlatStyle = FlatStyle.Flat };
        Controls.AddRange(new Control[] { board, a, f, c, o, d, t, i, z, y, log });
        a.Click += (s, e) => { var b = new Bitmap(200, 120); board.DrawToBitmap(b, new Rectangle(0, 0, 200, 120)); log.Text += "판 " + At(b, 0, 0) + " " + At(b, 100, 60) + " " + At(b, 40, 100) + " " + At(b, 160, 100) + ";"; };
        f.Click += (s, e) => { var b = new Bitmap(Width, Height); DrawToBitmap(b, new Rectangle(Point.Empty, b.Size)); Point q = PointToScreen(Point.Empty); int x = q.X - Left, k = q.Y - Top; log.Text += "창 " + At(b, x + 3, k + 3) + " " + At(b, x + 11, k + 3) + " " + At(b, x + 236, k + 96) + " " + At(b, x + 330, k + 56) + " " + At(b, x + 270, k + 160) + " " + At(b, x + 150, k + 142) + ";"; };
        board.MouseUp += (s, e) => log.Text += "여러 번 " + (board.Paints > 1) + ";"; y.CheckedChanged += (s, e) => log.Text += "누름 " + y.Checked + ";";
    }
    [STAThread] static void Main() { Application.EnableVisualStyles(); Application.Run(new F()); }
}
