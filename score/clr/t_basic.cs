// 말의 기본: 셈, 갈림길, 반복, 배열, 문자열, 구조체, 열거형, 상속, 인터페이스, 예외
using System;
using System.Collections;
using System.Collections.Generic;
using System.Text;

enum Color { Red, Green = 5, Blue }
[Flags] enum Mode : byte { None = 0, Read = 1, Write = 2, Run = 4 }
struct Point {
    public int X, Y;
    public Point(int x, int y) { X = x; Y = y; }
    public double Length { get { return Math.Sqrt(X * X + Y * Y); } }
    public static Point operator +(Point a, Point b) { return new Point(a.X + b.X, a.Y + b.Y); }
    public override string ToString() { return "(" + X + ", " + Y + ")"; }
}
struct Big { public long A, B, C; public string S; }
abstract class Shape {
    public abstract double Area();
    public virtual string Name { get { return "shape"; } }
    public override string ToString() { return Name + " " + Area().ToString("F2"); }
}
class Circle : Shape {
    double r;
    public Circle(double r) { this.r = r; }
    public override double Area() { return Math.PI * r * r; }
    public override string Name { get { return "circle"; } }
}
class Square : Shape {
    protected double a;
    public Square(double a) { this.a = a; }
    public override double Area() { return a * a; }
}
class Cube : Square {
    public Cube(double a) : base(a) { }
    public override double Area() { return 6 * base.Area(); }
    public new string Name { get { return "cube"; } }
}
interface IWalk { string Go(); }
interface IFly { string Go(); }
class Duck : IWalk, IFly {
    string IWalk.Go() { return "walk"; }
    string IFly.Go() { return "fly"; }
    public string Go() { return "swim"; }
}
class Boom : Exception { public int Code; public Boom(int c) : base("boom " + c) { Code = c; } }
static class Lazy1 { public static readonly int V = Make(); static int Make() { Console.WriteLine("made"); return 7; } static Lazy1() { Console.WriteLine("cctor"); } }

class P {
    static int Fib(int n) { return n < 2 ? n : Fib(n - 1) + Fib(n - 2); }
    static void Numbers() {
        int a = 17, b = -5;
        Console.WriteLine("{0} {1} {2} {3} {4}", a + b, a - b, a * b, a / b, a % b);
        Console.WriteLine((a & b) + " " + (a | b) + " " + (a ^ b) + " " + (~a) + " " + (b >> 1) + " " + ((uint)b >> 1) + " " + (a << 3));
        long l = long.MaxValue; ulong u = ulong.MaxValue;
        Console.WriteLine(l + " " + (l + 1) + " " + u + " " + (u / 3) + " " + (u % 1000) + " " + (long.MinValue / 7));
        int q = 300, q2 = 70000; Console.WriteLine((byte)q + " " + (sbyte)(q - 100) + " " + (short)q2 + " " + (ushort)-q + " " + (char)66 + " " + (int)3.99 + " " + (int)-3.99 + " " + (long)1e15);
        Console.WriteLine(1.0 / 3 + " " + 1.0f / 3 + " " + 1e100 + " " + 1e-5 + " " + 123456789.125 + " " + double.NaN + " " + (1 / 0.0) + " " + (-1 / 0.0) + " " + 0.1 + " " + (0.1 + 0.2));
        Console.WriteLine(double.MaxValue + " " + double.Epsilon + " " + float.MaxValue + " " + 1e15 + " " + 1e16 + " " + 12345678.9f);
        int i = int.MaxValue;
        unchecked { i++; }
        Console.WriteLine(i);
        try { checked { i = int.MaxValue; i++; } } catch (OverflowException e) { Console.WriteLine(e.Message); }
        try { Console.WriteLine(checked((byte)a * 1000 + (byte)(a * 100))); } catch (OverflowException e) { Console.WriteLine(e.GetType()); }
        try { b = 0; a = a / b; } catch (DivideByZeroException e) { Console.WriteLine(e.Message); }
        try { a = int.MinValue; b = -1; a = a / b; } catch (Exception e) { Console.WriteLine(e.GetType()); }
        decimal m = 1.10m, n = 3;
        Console.WriteLine(m + n + " " + m * n + " " + m / n + " " + (m - n) + " " + decimal.MaxValue + " " + 1m / 3 + " " + 2.50m + " " + (m % 0.3m));
        Console.WriteLine(Math.Max(3, 4) + " " + Math.Min(3.5, 4) + " " + Math.Pow(2, 10) + " " + Math.Round(3.5) + " " + Math.Round(-2.345, 2) + " " + Math.Floor(-1.5) + " " + Math.Ceiling(-1.5) + " " + Math.Abs(-9) + " " + Math.Sign(-3));
        Console.WriteLine(Math.Sin(1).ToString("F10") + " " + Math.Cos(1).ToString("F10") + " " + Math.Log(10).ToString("F10") + " " + Math.Exp(1).ToString("F10") + " " + Math.Atan2(1, 2).ToString("F10"));
    }
    static void Texts() {
        string s = "Hello, World";
        Console.WriteLine(s.Length + " " + s.ToUpper() + " " + s.ToLower() + " " + s.Substring(7) + " " + s.Substring(0, 5) + " " + s.IndexOf("World") + " " + s.IndexOf('o') + " " + s.LastIndexOf('o') + " " + s.IndexOf("x"));
        Console.WriteLine(s.Replace("l", "L") + " " + s.Replace('o', '0') + " " + s.Contains("lo") + " " + s.StartsWith("He") + " " + s.EndsWith("d") + " " + s.Insert(5, "!!") + " " + s.Remove(5));
        Console.WriteLine("[" + "  a b ".Trim() + "][" + "xxaxx".Trim('x') + "][" + "7".PadLeft(3, '0') + "][" + "7".PadRight(3) + "]");
        foreach (string x in "a,b,,c".Split(',')) Console.Write("<" + x + ">");
        foreach (string x in "a,b,,c".Split(new[] { ',' }, StringSplitOptions.RemoveEmptyEntries)) Console.Write("<" + x + ">");
        foreach (string x in "one two  three".Split(new[] { " " }, 2, StringSplitOptions.None)) Console.Write("<" + x + ">");
        Console.WriteLine();
        Console.WriteLine(string.Join("-", new[] { "x", "y", "z" }) + " " + string.Join(",", new List<int> { 1, 2, 3 }) + " " + string.Concat("a", 1, 'b', 2.5));
        Console.WriteLine(string.Compare("a", "b") + " " + string.Compare("b", "a") + " " + string.Compare("A", "a", true) + " " + "a".CompareTo("a") + " " + string.CompareOrdinal("a", "c") + " " + ("ab" == "a" + "b") + " " + "x".Equals("X", StringComparison.OrdinalIgnoreCase));
        var b = new StringBuilder();
        for (int i = 0; i < 5; i++) b.Append(i).Append(',');
        b.Length--; b.Insert(0, "[").Append(']').AppendLine().AppendFormat("{0:X4}|{1,6}|{2,-6}|", 255, "r", "l").Replace("|", "/");
        Console.WriteLine(b);
        Console.WriteLine("가나다 " + "가나다".Length + " " + (int)'가' + " " + "한글"[1]);
        char[] c = "hello".ToCharArray(); Array.Reverse(c); Console.WriteLine(new string(c) + new string('*', 5));
        Console.WriteLine(char.IsDigit('5') + " " + char.IsLetter('가') + " " + char.IsWhiteSpace('\t') + " " + char.ToUpper('q') + " " + char.IsUpper('Q') + " " + char.IsPunctuation('!'));
        string z = null; Console.WriteLine(string.IsNullOrEmpty(z) + " " + (z ?? "none") + " " + (z + "x") + " " + string.IsNullOrWhiteSpace("  "));
        Console.WriteLine($"{42:D5} {3.14159:F2} {1234567.891:N2} {0.256:P1} {255:x} {1e10:E3} {12.5m:C} {-5,4}|{true,-6}|");
    }
    static void Formats() {
        foreach (string f in new[] { "D", "N0", "X8", "000.00", "#,##0.0#", "0%", "+0;-0;zero", "E2", "G3", "R" })
            foreach (int v in new[] { 0, -1234, 98765 })
                try { Console.Write(v.ToString(f) + " "); } catch (FormatException) { Console.Write("bad "); }
        Console.WriteLine();
        foreach (string f in new[] { "G", "F3", "N1", "E", "e1", "R", "0.###", "00.0", "#.##", "P0", "G5" })
            foreach (double v in new[] { 0, -1.5, 1234.5678, 1e-7, 1e21 }) Console.Write(v.ToString(f) + " ");
        Console.WriteLine();
        Console.WriteLine(int.Parse("  -42 ") + " " + int.Parse("ff", System.Globalization.NumberStyles.HexNumber) + " " + double.Parse("1.5e3") + " " + long.Parse("9999999999") + " " + bool.Parse("True") + " " + decimal.Parse("1,234.50"));
        int r; Console.WriteLine(int.TryParse("12x", out r) + " " + r + " " + int.TryParse("12", out r) + " " + r);
        foreach (string x in new[] { "abc", "99999999999", "" })
            try { int.Parse(x); } catch (Exception e) { Console.WriteLine(e.GetType().Name + ": " + e.Message); }
        Console.WriteLine(Convert.ToInt32("77") + " " + Convert.ToString(255, 2) + " " + Convert.ToString(255, 16) + " " + Convert.ToInt32("1010", 2) + " " + Convert.ToDouble("2.5") + " " + Convert.ToInt32(2.5) + " " + Convert.ToInt32(3.5) + " " + Convert.ToBoolean(1));
        byte[] b = { 1, 2, 250, 255, 0 };
        Console.WriteLine(Convert.ToBase64String(b) + " " + BitConverter.ToString(b) + " " + Convert.FromBase64String("AQL6/wA=").Length + " " + BitConverter.ToInt32(b, 0) + " " + BitConverter.ToString(BitConverter.GetBytes(1.5)));
    }
    static void Arrays() {
        int[] a = { 5, 3, 9, 1 }; Array.Sort(a);
        foreach (int x in a) Console.Write(x + " ");
        Console.WriteLine(Array.IndexOf(a, 9) + " " + Array.BinarySearch(a, 5) + " " + a.Length + " " + a.Rank + " " + a);
        int[,] g = new int[3, 4]; for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) g[i, j] = i * j;
        int sum = 0; foreach (int x in g) sum += x; Console.WriteLine(sum + " " + g.GetLength(0) + " " + g.GetLength(1) + " " + g.Length + " " + g);
        int[][] h = { new[] { 1 }, new[] { 2, 3 }, new int[0] }; Console.WriteLine(h[1][1] + " " + h.Length + " " + h[2].Length);
        string[] s = new string[2]; object[] o = s;
        try { o[0] = 1; } catch (ArrayTypeMismatchException e) { Console.WriteLine(e.GetType().Name); }
        try { a[4] = 1; } catch (IndexOutOfRangeException e) { Console.WriteLine(e.Message); }
        long[] w = new long[3]; Array.Copy(new[] { 1, 2, 3 }, w, 3); Console.WriteLine(w[2]);
        Big[] bs = new Big[4]; bs[2].B = 77; bs[2].S = "hi"; Big one = bs[2]; bs[2].B = 1; Console.WriteLine(one.B + one.S + bs[2].B + (bs[1].S == null));
        Array.Resize(ref a, 6); Console.WriteLine(a.Length + " " + a[3]); Array.Clear(a, 0, 2); Console.WriteLine(a[0] + a[1] + a[2]);
        ((IList)a)[1] = 8; Console.WriteLine(a[1] + " " + ((ICollection<int>)a).Count + " " + ((IList<int>)a).IndexOf(9));
    }
    static void Types() {
        object o = 42; Console.WriteLine(o + " " + (int)o + " " + (o is int) + " " + (o is long) + " " + (o as string == null) + " " + o.GetType() + " " + o.Equals(42) + " " + o.GetHashCode());
        try { long l = (long)o; } catch (InvalidCastException e) { Console.WriteLine(e.GetType().Name); }
        try { o = (Shape)(object)"x"; } catch (InvalidCastException e) { Console.WriteLine(e.GetType().Name); }
        Shape[] v = { new Circle(1), new Square(2), new Cube(2) };
        foreach (Shape s in v) Console.WriteLine(s + " | " + s.GetType().Name + " " + s.GetType().BaseType + " " + (s is Square));
        Console.WriteLine(((Cube)v[2]).Name + " " + v[2].Name);
        Duck d = new Duck(); Console.WriteLine(d.Go() + ((IWalk)d).Go() + ((IFly)d).Go());
        Color c = Color.Green; Console.WriteLine(c + " " + (int)c + " " + (Color)6 + " " + (Color)9 + " " + Enum.Parse(typeof(Color), "Blue") + " " + Enum.IsDefined(typeof(Color), 5) + " " + string.Join("/", Enum.GetNames(typeof(Color))));
        Mode m = Mode.Read | Mode.Run; Console.WriteLine(m + " " + (m & ~Mode.Read) + " " + (Mode)0 + " " + (Mode)9 + " " + m.HasFlag(Mode.Run) + " " + m.ToString("D") + " " + m.ToString("X"));
        Point p = new Point(3, 4), q = p; q.X = 9; Console.WriteLine(p + " " + q + " " + p.Length + " " + (p + q) + " " + p.Equals(new Point(3, 4)) + " " + default(Point));
        int? n = null; Console.WriteLine(n.HasValue + " " + (n ?? -1) + " " + (n + 1 == null) + " " + n.GetValueOrDefault() + "[" + n + "]"); n = 5; Console.WriteLine(n + " " + n.Value * 2 + " " + ((object)n).GetType());
        Console.WriteLine(Lazy1.V + " " + typeof(Dictionary<string, List<int>>) + " " + typeof(int[]) + " " + typeof(P).FullName + " " + typeof(int).IsValueType);
        var t = Tuple.Create(1, "two"); Console.WriteLine(t + " " + t.Item2); var kv = (a: 1, b: "x"); Console.WriteLine(kv + " " + kv.b);
    }
    static int Try(int n) {
        try {
            try { if (n == 0) return 10; if (n == 1) throw new Boom(1); if (n == 2) throw new ArgumentException("bad", "n"); Console.Write("ok "); }
            finally { Console.Write("fin "); }
        }
        catch (Boom e) when (e.Code == 1) { Console.Write("filter " + e.Message + " "); return 1; }
        catch (ArgumentException e) { Console.Write(e.Message.Replace("\r", "").Replace("\n", "~") + " "); }
        finally { Console.Write("out "); }
        return 5;
    }
    static void Errors() {
        for (int i = 0; i < 4; i++) Console.WriteLine(Try(i));
        try { try { throw new Boom(3); } catch (Exception e) { throw new InvalidOperationException("outer", e); } }
        catch (Exception e) { Console.WriteLine(e.Message + " <- " + e.InnerException.Message + " " + e.GetBaseException().GetType()); }
        try { string s = null; Console.WriteLine(s.Length); } catch (NullReferenceException e) { Console.WriteLine(e.GetType()); }
        try { try { throw new Boom(4); } catch { Console.Write("rethrow "); throw; } } catch (Boom e) { Console.WriteLine(e.Code + " " + (e.StackTrace != null)); }
        foreach (int i in new[] { 1, 2, 3, 4 }) { try { if (i == 2) continue; if (i == 4) break; Console.Write(i); } finally { Console.Write("f"); } }
        Console.WriteLine();
        try { new Dictionary<string, int>()["q"].ToString(); } catch (KeyNotFoundException e) { Console.WriteLine(e.GetType().Name); }
    }
    static IEnumerable<int> Upto(int n) { try { for (int i = 1; i <= n; i++) { if (i % 3 == 0) continue; yield return i; } } finally { Console.Write("done "); } }
    static void Swap<T>(ref T a, ref T b) { T c = a; a = b; b = c; }
    static int Sum(params int[] v) { int s = 0; foreach (int x in v) s += x; return s; }
    static void Out(out int a, ref string b, int c = 3) { a = c; b += c; }
    static void Funcs() {
        foreach (int x in Upto(7)) Console.Write(x + " "); foreach (int x in Upto(7)) if (x > 2) break; Console.WriteLine();
        string a = "a", b = "b"; Swap(ref a, ref b); int i = 1, j = 2; Swap(ref i, ref j); Console.WriteLine(a + b + i + j + " " + Sum() + " " + Sum(1, 2, 3)); Out(out i, ref a); Out(c: 9, a: out j, b: ref b); Console.WriteLine(i + a + j + b);
        Func<int, int> f = x => x * x; Action<string> g = Console.Write; g += s => Console.WriteLine("/" + s); g("multi"); int cap = 10; Func<int, int> h = x => x + cap; cap = 20; Console.WriteLine(f(5) + " " + h(1) + " " + g.GetInvocationList().Length);
        Comparison<string> cmp = (x, y) => y.CompareTo(x); var l = new List<string> { "b", "c", "a" }; l.Sort(cmp); Console.WriteLine(string.Join("", l) + " " + Fib(18));
        switch (l[0]) { case "a": Console.Write("A"); break; case "c": Console.Write("C"); goto case "a"; default: Console.Write("?"); break; }
        switch (cap) { case 1: case 2: Console.Write("12"); break; case 20: Console.Write("20"); break; } int w = 0; do { w += 3; if (w == 9) continue; } while (w < 20); Console.WriteLine(w);
    }
    static int Main(string[] args) {
        Numbers(); Texts(); Formats(); Arrays(); Types(); Errors(); Funcs();
        Console.WriteLine(args.Length + " " + Environment.NewLine.Length.ToString().Replace("1", "2"));
        return 42;
    }
}
