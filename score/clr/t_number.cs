// 수를 글로, 글을 수로. 정해진 씨앗에서 뽑은 수로 셈과 형식을 넓게 훑는다
using System;
using System.Globalization;
using System.Text;

class P {
    static ulong _s = 88172645463325252; static ulong Next() { _s ^= _s << 13; _s ^= _s >> 7; _s ^= _s << 17; return _s; }
    static string Try(Func<object> f) { try { return Convert.ToString(f(), CultureInfo.InvariantCulture); } catch (Exception e) { return e.GetType().Name; } }
    static decimal Dec() { int k = (int)(Next() % 4); int[] b = { (int)Next(), k > 0 ? (int)Next() : 0, k > 1 ? (int)Next() : 0 }; return new decimal(b[0], b[1], b[2], (Next() & 1) != 0, (byte)(Next() % 29)); }
    static double Dbl() { switch (Next() % 4) { case 0: return (long)Next() / 1000.0; case 1: return (int)Next(); case 2: return (Next() % 100000) / 100.0; default: { double d = BitConverter.Int64BitsToDouble((long)Next()); return double.IsNaN(d) || double.IsInfinity(d) ? 0.1 : d; } } }
    static void Main() {
        Console.OutputEncoding = new UTF8Encoding(false); var c = CultureInfo.InvariantCulture; string[] fs = { "G", "R", "F0", "F2", "E4", "N3", "0.00", "#,#.##", "G4", "e2", "00000", "0.0e+0", "P1", "C2", "#" };
        for (int i = 0; i < 120; i++) { double d = Dbl(); var b = new StringBuilder(); foreach (string f in fs) b.Append(Math.Abs(d) > 1e14 && f != "R" && f != "G" && f != "G4" && f != "e2" && f != "E4" || Math.Abs(d) < 1e-300 || f == "R" && Math.Abs(d) < 1e-200 ? "-" : d.ToString(f, c)).Append(' '); b.Append(((float)d).ToString(c)); Console.WriteLine(b); }
        for (int i = 0; i < 60; i++) { double d = Dbl(); string r = d.ToString("R", c); Console.WriteLine(r + " " + (double.Parse(r, c) == d) + " " + (double.Parse(d.ToString("E16", c), c) == d) + " " + Try(() => (float)d) + " " + Try(() => (long)Math.Round(d % 1e9)) + " " + Try(() => Convert.ToDecimal(d))); }
        for (int i = 0; i < 150; i++) { decimal x = Dec(), y = Dec(); Console.WriteLine(x + "|" + y + "|" + Try(() => x + y) + "|" + Try(() => x - y) + "|" + Try(() => x * y) + "|" + Try(() => x / y) + "|" + Try(() => x % y) + "|" + x.CompareTo(y) + "|" + Try(() => decimal.Round(x, 3)) + "|" + Try(() => decimal.Truncate(y)) + "|" + Try(() => decimal.Floor(x)) + "|" + Try(() => (long)x) + "|" + Try(() => (double)x) + "|" + Try(() => decimal.Parse(x.ToString(c), c) == x)); }
        for (int i = 0; i < 80; i++) { long l = (long)Next() >> (int)(Next() % 60); int n = (int)l; Console.WriteLine(l.ToString("N0", c) + " " + l.ToString("X", c) + " " + n.ToString("D12", c) + " " + ((byte)l).ToString("x2") + " " + ((ulong)l).ToString(c) + " " + ((short)l).ToString("+#;-#;0") + " " + l.ToString("#,##0,", c) + " " + l.ToString("0.0 'x' \\#", c) + " " + l.ToString("E3", c) + " " + ((uint)n % 97) + " " + (l % 1000003) + " " + (l * 31) + " " + Try(() => checked((int)l)) + " " + Try(() => checked(l * l))); }
        foreach (string s in new[] { "1", "-1", " 12 ", "+5", "1e3", "1,000", "(5)", "0x1F", "1.", ".5", "-.5e-3", "1e400", "NaN", "Infinity", "-Infinity", "", " ", "1 2", "٣", "9223372036854775808", "1.7976931348623157E+308", "4.9e-324", "2.2250738585072011e-308", "123456789012345678901234567890", "0.1e1", "-0" }) Console.WriteLine("[" + s + "] " + Try(() => int.Parse(s, c)) + " " + Try(() => double.Parse(s, c)) + " " + Try(() => decimal.Parse(s, c)) + " " + Try(() => long.Parse(s, NumberStyles.Any, c)) + " " + Try(() => byte.Parse(s, NumberStyles.HexNumber)));
        foreach (double d in new[] { 0.5, 1.5, 2.5, -0.5, 0.05, 0.15, 1.005, 2.675, 1e20, 123456789.987654321, 0.1 + 0.7, 4.35 * 100, 1.0 / 49 * 49 }) Console.WriteLine(d + " " + d.ToString("F1", c) + " " + d.ToString("F2", c) + " " + Math.Round(d, 1) + " " + Math.Round(d, 2, MidpointRounding.AwayFromZero) + " " + (int)(d % 1000) + " " + Math.Floor(d) + " " + Math.IEEERemainder(d, 0.3).ToString("F6", c) + " " + (float)d);
    }
}
