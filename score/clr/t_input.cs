// in: 이름은 홍길동\n12 30\n\nabc\nlast
// args: one "two words" "" 셋
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;

// 명령줄 프로그램답게: 인자, 표준 입력, 표준 오류, 종료 코드, 도구 하나 전체
interface IShape { double Area { get; } }
struct Box : IShape, IComparable<Box> { public double w, h; public double Area { get { return w * h; } } public int CompareTo(Box o) { return Area.CompareTo(o.Area); } public override string ToString() { return w + "x" + h; } }
class Token { public string kind, text; }
static class Calc {
    // 작은 계산기: 글자를 자르고, 나무로 만들고, 값을 낸다
    static IEnumerable<Token> Cut(string s) {
        for (int i = 0; i < s.Length;) {
            if (char.IsWhiteSpace(s[i])) { i++; continue; }
            if (char.IsDigit(s[i])) { int j = i; while (j < s.Length && (char.IsDigit(s[j]) || s[j] == '.')) j++; yield return new Token { kind = "n", text = s.Substring(i, j - i) }; i = j; }
            else yield return new Token { kind = "op", text = s[i++].ToString() };
        }
    }
    abstract class Node { public abstract decimal Value(); }
    class Num : Node { public decimal v; public override decimal Value() { return v; } public override string ToString() { return v.ToString(CultureInfo.InvariantCulture); } }
    class Bin : Node {
        public char op; public Node a, b;
        public override decimal Value() { decimal x = a.Value(), y = b.Value(); switch (op) { case '+': return x + y; case '-': return x - y; case '*': return x * y; case '/': return x / y; default: throw new FormatException("bad op " + op); } }
        public override string ToString() { return "(" + a + " " + op + " " + b + ")"; }
    }
    static List<Token> t; static int at;
    static Node Atom() { Token k = t[at++]; if (k.kind == "n") return new Num { v = decimal.Parse(k.text, CultureInfo.InvariantCulture) }; if (k.text != "(") throw new FormatException("unexpected " + k.text); Node n = Level(0); at++; return n; }
    static Node Level(int l) { if (l == 2) return Atom(); Node a = Level(l + 1); while (at < t.Count && (l == 0 ? "+-" : "*/").Contains(t[at].text)) { char op = t[at++].text[0]; a = new Bin { op = op, a = a, b = Level(l + 1) }; } return a; }
    public static string Run(string s) {
        try { t = Cut(s).ToList(); at = 0; Node n = Level(0); if (at != t.Count) throw new FormatException("left over " + t[at].text); return n + " = " + n.Value().ToString(CultureInfo.InvariantCulture); }
        catch (FormatException e) { return "error: " + e.Message; }
        catch (DivideByZeroException) { return "error: divide by zero"; }
        catch (ArgumentOutOfRangeException) { return "error: ends early"; }
        finally { t = null; }
    }
}
static class T {
    static int Main(string[] args) {
        Console.WriteLine(args.Length + ":" + string.Join("|", args));
        Console.WriteLine(Console.ReadLine().Length);
        Console.WriteLine(Console.ReadLine().Split(' ').Select(int.Parse).Sum());
        Console.WriteLine("[" + Console.ReadLine() + "]");
        Console.WriteLine((char)Console.Read() + "" + Console.In.Peek());
        Console.WriteLine(Console.In.ReadToEnd().Trim().Replace("\r", "").Replace("\n", "/"));
        Console.WriteLine(Console.ReadLine() ?? "end"); Console.WriteLine(Console.Read());
        Console.WriteLine("{0,-6}|{1,6:F2}|{2:X4}|{3}", "ab", 3.14159, 255, new Box { w = 2, h = 3 });
        Console.Write(new[] { 'x', 'y', '\n' }); Console.Write("{0}{1}{2}{3}\n", 1, 2, 3, 4);
        foreach (string s in new[] { "1 + 2 * 3", "(1+2)*3 - 4/8", "7/0", "2 * (3", "1 $ 2", "0.1+0.2" }) Console.WriteLine(Calc.Run(s));
        SortedDictionary<Box, string> d = new SortedDictionary<Box, string> { { new Box { w = 3, h = 3 }, "big" }, { new Box { w = 1, h = 2 }, "small" } }; foreach (KeyValuePair<Box, string> k in d) Console.WriteLine(k);
        TextWriter old = Console.Out; StringWriter w = new StringWriter(); Console.SetOut(w); Console.Write("hidden"); Console.SetOut(old); Console.WriteLine(w.ToString().ToUpperInvariant());
        Console.SetIn(new StringReader("fake\n")); Console.WriteLine(Console.ReadLine());
        Console.WriteLine(Environment.GetCommandLineArgs().Length + " " + Environment.NewLine.Length.CompareTo(0)); Console.WriteLine(Path.GetExtension(typeof(T).Assembly.Location));
        Environment.ExitCode = 9; AppDomain.CurrentDomain.ProcessExit += (o, e) => Console.WriteLine("bye");
        return 7;
    }
}
