// 큰 정수와 복소수
using System;
using System.Globalization;
using System.Linq;
using System.Numerics;

class T {
    static void P(string n, object v) { Console.WriteLine(n + " = " + (v ?? "null")); }
    static void E(string n, Func<object> a) { try { P(n, a()); } catch (Exception e) { P(n, e.GetType().Name); } }
    static string X(byte[] b) { return BitConverter.ToString(b); }
    static BigInteger Rnd(Random r, int n) { byte[] b = new byte[n]; r.NextBytes(b); return new BigInteger(b); }
    static void Main() {
        CultureInfo.DefaultThreadCurrentCulture = System.Threading.Thread.CurrentThread.CurrentCulture = CultureInfo.InvariantCulture;
        BigInteger f = 1; for (int i = 2; i <= 60; i++) f *= i; P("60!", f); P("neg", -f); P("len", f.ToByteArray().Length); P("hex", f.ToString("X")); P("hexn", (-f).ToString("x")); P("D90", f.ToString("D90")); P("N0", f.ToString("N0"));
        foreach (int v in new[] { 0, 1, -1, 127, 128, 255, 256, -127, -128, -129, -255, -256, 65535, -65536, int.MaxValue, int.MinValue }) { BigInteger b = v; P("b" + v, X(b.ToByteArray()) + " " + b.ToString("x") + " " + b.ToString("X4") + " " + new BigInteger(b.ToByteArray()) + " " + b.GetHashCode()); }
        Random r = new Random(7); BigInteger mix = 0;
        for (int i = 0; i < 40; i++) {
            BigInteger a = Rnd(r, 1 + i), b = Rnd(r, 1 + r.Next(24)), m; if (b.IsZero) b = 3; BigInteger q = BigInteger.DivRem(a, b, out m); if (q * b + m != a || BigInteger.Abs(m) >= BigInteger.Abs(b)) P("bad", a + "/" + b);
            P("v" + i, a + " " + b + " | " + (a + b) + " | " + (a - b) + " | " + a * b + " | " + q + " | " + m);
            P("w" + i, (a & b) + " | " + (a | b) + " | " + (a ^ b) + " | " + ~a + " | " + (a >> 13) + " | " + (a >> 64) + " | " + (b << 37) + " | " + BigInteger.GreatestCommonDivisor(a, b));
            P("x" + i, a.CompareTo(b) + " " + (a < b) + (a >= b) + (a == b) + " " + a.Sign + a.IsEven + a.IsPowerOfTwo + " " + X(a.ToByteArray()) + " " + a.ToString("x")); P("y" + i, BigInteger.Parse(a.ToString()) == a && BigInteger.Parse(a.ToString("x"), NumberStyles.HexNumber) == a);
            P("d" + i, ((double)a).ToString("R") + " " + BigInteger.Log10(BigInteger.Abs(a)).ToString("E10")); mix ^= a * b;
        }
        P("mix", mix); P("modpow", BigInteger.ModPow(3, BigInteger.Parse("123456789012345678901234567890"), BigInteger.Parse("1000000000000000000000007"))); for (int i = 1; i < 12; i++) P("mp" + i, BigInteger.ModPow(Rnd(r, i * 5), BigInteger.Abs(Rnd(r, i * 3)), BigInteger.Abs(Rnd(r, i * 4)) * 2 + i % 2)); P("pow", BigInteger.Pow(-7, 77)); P("modneg", BigInteger.ModPow(-5, 3, 11));
        P("parse1", BigInteger.Parse("  -12345678901234567890  ")); P("parse2", BigInteger.Parse("0FF", NumberStyles.HexNumber)); P("parse3", BigInteger.Parse("FF", NumberStyles.HexNumber)); P("parse4", BigInteger.Parse("1,234,567", NumberStyles.AllowThousands)); BigInteger o; P("try", BigInteger.TryParse("12x", out o)); P("try2", BigInteger.TryParse("", out o)); P("try3", o);
        E("pf", () => BigInteger.Parse("abc")); E("pn", () => BigInteger.Parse(null)); E("div0", () => BigInteger.One / BigInteger.Zero); E("negpow", () => BigInteger.Pow(2, -1));
        E("c1", () => (int)f); E("c2", () => (long)new BigInteger(long.MinValue)); E("c3", () => (ulong)new BigInteger(ulong.MaxValue)); E("c4", () => (byte)new BigInteger(256)); E("c5", () => (decimal)new BigInteger(decimal.MaxValue)); E("c6", () => (uint)new BigInteger(-1)); E("c7", () => (double)BigInteger.Pow(10, 400)); E("c8", () => (long)(new BigInteger(long.MaxValue) + 1)); E("c9", () => (sbyte)new BigInteger(-128));
        P("dbl", new BigInteger(1e30)); P("dbl2", new BigInteger(-1.99)); P("dbl3", (BigInteger)0.5); P("dbl4", new BigInteger(123456789.75)); E("nan", () => new BigInteger(double.NaN)); E("inf", () => new BigInteger(double.PositiveInfinity)); P("dec", new BigInteger(-12345678901234567890.9m));
        P("cmp", BigInteger.One.CompareTo(5L) + " " + BigInteger.One.Equals(1L) + " " + BigInteger.Max(3, 5) + BigInteger.Min(3, 5) + " " + (BigInteger.One == 1) + (2 > BigInteger.One) + " " + BigInteger.One.Equals((object)1)); P("def", default(BigInteger) + " " + default(BigInteger).IsZero + " " + default(BigInteger).Equals(BigInteger.Zero)); P("sum", Enumerable.Range(1, 50).Aggregate(BigInteger.Zero, (x, y) => x + BigInteger.Pow(y, y))); P("dd", new BigInteger(double.MaxValue));
        BigInteger inc = -1; inc++; P("inc", inc); inc--; P("dec1", inc); P("fmt", string.Format("{0:D5}|{1,8}|{2:X}", (BigInteger)42, (BigInteger)(-3), (BigInteger)255)); BigInteger fa = 0, fb = 1; for (int i = 0; i < 500; i++) { BigInteger t = fa + fb; fa = fb; fb = t; } P("fib", fa);

        Complex c = new Complex(3, -4), d = new Complex(1.5, 2); P("c", c); P("abs", c.Magnitude + " " + c.Phase.ToString("F10")); P("add", c + d); P("sub", c - d); P("mul", c * d); P("div", c / d); P("conj", Complex.Conjugate(c)); P("rec", Complex.Reciprocal(d)); P("eq", (c == new Complex(3, -4)) + " " + c.Equals(d)); P("sq", F(Complex.Sqrt(c))); P("exp", F(Complex.Exp(d))); P("log", F(Complex.Log(c))); P("pw", F(Complex.Pow(d, 3))); P("sin", F(Complex.Sin(d))); P("tan", F(Complex.Tan(d))); P("acos", F(Complex.Acos(d))); P("polar", F(Complex.FromPolarCoordinates(2, 1))); P("fmt", c.ToString("F2")); P("imp", (Complex)5 + 2.5);
    }
    static string F(Complex c) { return c.Real.ToString("F9") + "," + c.Imaginary.ToString("F9"); }
}
