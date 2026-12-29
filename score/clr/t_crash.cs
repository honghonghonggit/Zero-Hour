// 아무도 받지 않은 예외: finally와 종료 코드, 스택에 적히는 이름까지
using System;
using System.Collections.Generic;
class Res : IDisposable { public void Dispose() { Console.WriteLine("disposed"); } }
class P {
    static string Lines(Exception e) { string r = ""; foreach (string l in (e.StackTrace ?? "none").Split('\n')) { string x = l.Trim(); int i = x.IndexOf(" in <"); if (i < 0) i = x.IndexOf(" [0x"); if (i > 0) x = x.Substring(0, i); r += x.Replace(" (", "(").Trim() + ";"; } return r; }
    static void Deep(int n) { if (n == 0) throw new InvalidOperationException("deep", new ArgumentNullException("p")); Deep(n - 1); }
    static void Filter() { try { Deep(1); } catch (Exception e) when (Say("filter " + e.Message)) { } finally { Console.WriteLine("inner finally"); } }
    static bool Say(string s) { Console.WriteLine(s); return false; }
    static int Rec(int n) { return n + Rec(n + 1) * 2; }
    static void Main() {
        try { Filter(); } catch (Exception e) { Console.WriteLine(e.GetBaseException().GetType().Name + " " + e.InnerException.Message.Split('\r', '\n')[0]); }
        try { try { Deep(0); } catch (Exception e) { throw new ApplicationException("wrap", e); } } catch (Exception e) { Console.WriteLine(e.Message + "<" + e.InnerException.Message); }
        foreach (Action a in new Action[] { () => { int z = 0; Console.WriteLine(1 / z); }, () => { object o = "s"; Console.WriteLine((int)o); }, () => { int[] x = new int[2]; int i = 5; x[i] = 1; }, () => { string s = null; Console.WriteLine(s.Length); }, () => { object[] x = new string[1]; x[0] = 5; }, () => { checked { int m = int.MaxValue; m++; Console.WriteLine(m); } }, () => { new List<int>()[3] = 1; }, () => { new Dictionary<string, int>()["q"].ToString(); }, () => { throw null; }, () => { Console.WriteLine(int.MinValue / int.Parse("-1")); }, () => { foreach (int i in Mod()) { } }, () => { ((Action)null)(); }, () => { Enum.Parse(typeof(DayOfWeek), ""); }, () => { var g = new int[2, 2]; int i = 2; g[i, 0] = 1; } }) try { a(); Console.WriteLine("none"); } catch (Exception e) { Console.WriteLine(e.GetType().Name); }
        AppDomain.CurrentDomain.UnhandledException += (s, e) => { Console.WriteLine("last words: " + ((Exception)e.ExceptionObject).Message + " " + e.IsTerminating); };
        using (new Res()) { Console.WriteLine("in"); } Deep(2);
    }
    static IEnumerable<int> Mod() { var l = new List<int> { 1, 2 }; foreach (int i in l) { l.Add(i); yield return i; } }
}
