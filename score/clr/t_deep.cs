using System;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

// 깊은 부름, 겹친 예외, 정리 차례
class Noisy : IDisposable { string n; public Noisy(string n) { this.n = n; Console.Write("[" + n); } public void Dispose() { Console.Write(n + "]"); } }
class Mine : Exception { public int code; public Mine(int c, Exception inner) : base("mine " + c, inner) { code = c; HResult = c; } public override string Message { get { return base.Message + "!"; } } }
static class T {
    static int Down(int n) { return n == 0 ? 0 : 1 + Down(n - 1); }
    static long Ack(long m, long n) { return m == 0 ? n + 1 : n == 0 ? Ack(m - 1, 1) : Ack(m - 1, Ack(m, n - 1)); }
    static int Order(int k) {
        try { using (new Noisy("a")) using (new Noisy("b")) { if (k == 1) throw new Mine(1, null); if (k == 2) return 5; Console.Write("."); } }
        catch (Mine e) when (e.code == 2) { Console.Write("never"); }
        catch (Mine e) { Console.Write("{" + e.Message + "}"); try { throw new Mine(3, e); } catch (Exception f) { Console.Write(f.InnerException == e); } finally { Console.Write("f"); } }
        finally { Console.Write("F"); }
        return k;
    }
    static string Chain(Exception e) { StringBuilder b = new StringBuilder(); for (; e != null; e = e.InnerException) b.Append(e.GetType().Name + ":" + e.Message + ">"); return b.ToString(); }
    static bool Filter(string s, bool r) { Console.Write(s); return r; }
    static void Main() {
        Console.WriteLine(Down(5000)); Console.WriteLine(Ack(2, 300));
        for (int i = 0; i < 3; i++) Console.WriteLine(" " + Order(i));
        try { try { throw new InvalidOperationException("one"); } finally { Console.Write("fin1 "); throw new ArgumentException("two", "p"); } } catch (Exception e) { Console.WriteLine(e.Message.Replace("\r", "").Replace("\n", " ")); }
        try { try { throw new Exception("x"); } catch (Exception e) when (Filter("A", false)) { } finally { Console.Write("B"); } } catch (Exception) when (Filter("C", true)) { Console.WriteLine("D"); }
        try { try { throw new Mine(4, new Exception("in")); } catch (Exception e) { throw new ApplicationException("out", e); } } catch (Exception e) { Console.WriteLine(Chain(e)); Console.WriteLine(e.GetBaseException().Message); }
        ExceptionDispatchInfo x = null; try { throw new Mine(7, null); } catch (Exception e) { x = ExceptionDispatchInfo.Capture(e); }
        try { x.Throw(); } catch (Mine e) { Console.WriteLine(e.code + " " + e.HResult); }
        Exception far = null; Thread t = new Thread(() => { try { Console.WriteLine(Down(20000)); object o = null; o.ToString(); } catch (NullReferenceException e) { far = e; } }, 4 << 20); t.Start(); t.Join(); Console.WriteLine(far.GetType());
        try { Type.GetType("Nope", true); } catch (TypeLoadException) { Console.WriteLine("no type"); }
        try { checked { int m = int.MaxValue; m++; } } catch (OverflowException e) { Console.WriteLine(e.Message); }
        try { object[] o = new string[1]; o[0] = 1; } catch (ArrayTypeMismatchException) { Console.WriteLine("mismatch"); }
        try { int[] a = new int[int.Parse("-1")]; } catch (OverflowException) { Console.WriteLine("neg"); }
        try { typeof(T).GetMethod("Boom").Invoke(null, null); } catch (System.Reflection.TargetInvocationException e) { Console.WriteLine(Chain(e.InnerException)); }
    }
    public static void Boom() { throw new Mine(9, null); }
}
