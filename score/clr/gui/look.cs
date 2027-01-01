// 남의 .NET 창 프로그램을 같은 프로세스 안에서 켜고, 몇 초 뒤 떠 있는 창의 부품 나무를 적는다. mono와 가짜 PC에서 같은 이 exe를 돌려 견준다
using System; using System.Collections.Generic; using System.IO; using System.Reflection; using System.Text; using System.Threading; using System.Windows.Forms;
static class Look {
    static readonly StringBuilder O = new StringBuilder(); static string S(string s) { s = (s ?? "").Replace("\r", "").Replace("\n", "/").Replace("\t", " "); return s.Length > 80 ? s.Substring(0, 80) : s; }
    static string Kind(object c) { Type t = c.GetType(); bool own = t.Assembly != typeof(Form).Assembly; while (t != null && (t.Assembly != typeof(Form).Assembly || !t.IsVisible)) t = t.BaseType; return (own ? c.GetType().Name + ":" : "") + (t == null ? "" : t.Name); }
    static void Line(int d, string k, string t, bool v, bool e) { O.Append("@").Append(d).Append('\t').Append(k).Append('\t').Append(S(t)).Append('\t').Append(v ? 1 : 0).Append(e ? 1 : 0).Append('\n'); }
    static void Items(int d, ToolStripItemCollection l) { foreach (ToolStripItem i in l) { Line(d, Kind(i), i is ToolStripControlHost ? "" : i.Text, i.Available, i.Enabled); ToolStripDropDownItem m = i as ToolStripDropDownItem; if (m != null && m.HasDropDownItems) Items(d + 1, m.DropDownItems); } }
    static void Old(int d, Menu m) { foreach (MenuItem i in m.MenuItems) { Line(d, "MenuItem", i.Text, i.Visible, i.Enabled); Old(d + 1, i); } }
    static void Node(int d, TreeNodeCollection l) { foreach (TreeNode n in l) { Line(d, "TreeNode", n.Text, true, true); if (d < 8) Node(d + 1, n.Nodes); } }
    static void Walk(int d, Control c) {
        Line(d, Kind(c), c is DateTimePicker || c is RichTextBox ? "" : c.Text, c.Visible, c.Enabled); ToolStrip t = c as ToolStrip; if (t != null) { Items(d + 1, t.Items); return; } Form f = c as Form; if (f != null && f.Menu != null) Old(d + 1, f.Menu);
        ListView lv = c as ListView; if (lv != null) { foreach (ColumnHeader h in lv.Columns) Line(d + 1, "Column", h.Text, true, true); if (!lv.VirtualMode) foreach (ListViewItem i in lv.Items) Line(d + 1, "Item", i.Text, true, true); } TreeView tv = c as TreeView; if (tv != null) Node(d + 1, tv.Nodes); ListBox lb = c as ListBox; if (lb != null) foreach (object o in lb.Items) Line(d + 1, "Row", lb.GetItemText(o), true, true); ComboBox cb = c as ComboBox; if (cb != null) foreach (object o in cb.Items) Line(d + 1, "Row", cb.GetItemText(o), true, true);
        DataGridView g = c as DataGridView; if (g != null) { Line(d + 1, "Grid", g.RowCount + "x" + g.ColumnCount, true, true); return; } if (c.GetType().Assembly == typeof(Form).Assembly && !(c is ContainerControl) && !(c is Panel) && !(c is GroupBox) && !(c is TabControl)) return; // 부품이 제 안에 숨겨 둔 것은 구현마다 다르다
        foreach (Control k in c.Controls) Walk(d + 1, k);
    }
    static void Dump() {
        List<Form> l = new List<Form>(); foreach (Form f in Application.OpenForms) l.Add(f); Console.WriteLine("@forms " + l.Count);
        foreach (Form f in l) { Form x = f; O.Length = 0; try { if (x.InvokeRequired) { IAsyncResult r = x.BeginInvoke((MethodInvoker)(() => Walk(0, x))); if (!r.AsyncWaitHandle.WaitOne(5000)) O.Append("@stuck\n"); } else Walk(0, x); } catch (Exception e) { O.Append("@error ").Append(e.GetType().Name).Append('\n'); } Console.Write(O.ToString()); }
        Console.Out.Flush(); Environment.Exit(0);
    }
    [STAThread] static void Main(string[] a) {
        string[] k = File.ReadAllLines(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "zh-look.txt")); string exe = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, k[0]); int ms = int.Parse(k[1]); // 가짜 PC의 시계는 명령 수로 가므로 기다릴 시간을 따로 준다
        Thread w = new Thread(() => { Thread.Sleep(ms); Dump(); }) { IsBackground = true }; w.Start(); Application.ThreadException += (s, e) => { Console.WriteLine("@thrown " + e.Exception.GetType().Name + " " + S(e.Exception.Message)); for (Exception i = e.Exception.InnerException; i != null; i = i.InnerException) { Console.WriteLine("@inner " + i.GetType().Name + " " + S(i.Message)); Console.WriteLine(i.StackTrace); } Console.WriteLine(e.Exception.StackTrace); };
        try { AppDomain.CurrentDomain.ExecuteAssembly(exe); } catch (Exception e) { Console.WriteLine("@died " + e.GetType().Name + " " + S(e.Message)); Console.WriteLine(e.ToString()); } Thread.Sleep(Timeout.Infinite);
    }
}
