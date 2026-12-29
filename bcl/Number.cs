// 숫자를 글자로, 글자를 숫자로. 어느 형이든 먼저 십진 숫자 줄(Digits)로 바꾼 뒤 한곳에서 모양을 만든다.
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Text;

namespace System {
    /// 0.d1d2d3... x 10^scale. 끝의 0은 지워 둔다
    unsafe struct Digits {
        internal char[] d;
        internal int n, scale;
        internal bool neg;
        // 정수부터 온 것은 0에 '-'가 붙지 않고, 실수에서 온 것은 자릿수가 정해져 있다
        internal int precision;
        // 글자에서 읽은 자릿수(decimal은 1.50의 끝 0을 기억한다), 끝의 0을 지우지 않은 줄인가
        internal int written;
        internal bool keep;
        internal static Digits Of(ulong v, bool neg, int precision) {
            Digits r;
            char* b = stackalloc char[20];
            int i = 20;
            while (v != 0) {
                if (v <= uint.MaxValue) { uint w = (uint)v; while (w != 0) { uint q = w / 10; b[--i] = (char)('0' + (w - q * 10)); w = q; } break; }
                ulong p = v / 10;
                b[--i] = (char)('0' + (int)(v - p * 10));
                v = p;
            }
            r.d = new char[20 - i];
            for (int k = i; k < 20; k++) r.d[k - i] = b[k];
            r.n = r.scale = 20 - i;
            r.neg = neg;
            r.precision = precision;
            r.written = 0;
            r.keep = false;
            r.Trim();
            return r;
        }
        internal static Digits Of(double v, int precision) {
            Digits r;
            r.d = new char[precision];
            r.neg = v < 0;
            r.n = precision;
            r.precision = precision;
            r.scale = r.written = 0;
            r.keep = false;
            if (v == 0) r.n = 0; else fixed (char* p = r.d) r.scale = Number.Exact(v, precision, p);
            r.Trim();
            return r;
        }
        void Trim() { while (n > 0 && d[n - 1] == '0') n--; if (n == 0) scale = 0; }
        internal char At(int i) { return i >= 0 && i < n ? d[i] : '0'; }
        /// 앞에서부터 i자리만 남긴다(반올림은 5부터 올림)
        internal void Round(int i) {
            if (i >= n) { if (n == 0) { scale = 0; if (precision > 0) neg = false; } return; }
            char[] c = new char[n];
            Array.Copy(d, c, n);
            d = c;
            if (i >= 0 && d[i] >= '5') {
                n = i;
                while (i > 0 && d[i - 1] == '9') i--;
                if (i > 0) { d[i - 1]++; n = i; } else { d[0] = '1'; n = 1; scale++; }
            }
            else n = Math.Max(i, 0);
            Trim();
            if (n == 0) neg = false;
        }
    }

    static unsafe class Number {
        /// v를 precision자리 십진수로 바르게 반올림해 적고 소수점 자리를 돌려준다
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Exact(double v, int precision, char* to);
        /// 0.d1d2... x 10^scale에 가장 가까운 실수. single이면 float로 한 번에 반올림한다
        [MethodImpl(MethodImplOptions.InternalCall)] static extern double Nearest(char* d, int n, int scale, bool single);

        internal static string Small(long v) {
            if (v < 0) return Tiny(v == long.MinValue ? 1UL << 63 : (ulong)-v, true);
            return Tiny((ulong)v, false);
        }
        internal static string Small(ulong v) { return Tiny(v, false); }
        static string Tiny(ulong v, bool neg) {
            char* b = stackalloc char[21];
            int i = 21;
            while (v > uint.MaxValue) { ulong q = v / 10; b[--i] = (char)('0' + (int)(v - q * 10)); v = q; }
            uint w = (uint)v;
            do { uint q = w / 10; b[--i] = (char)('0' + (w - q * 10)); w = q; } while (w != 0);
            if (neg) b[--i] = '-';
            return new string(b, i, 21 - i);
        }
        internal static string Format(long v, string format, IFormatProvider provider, int bits) {
            if (string.IsNullOrEmpty(format) || format == "G" || format == "D") return v < 0 && provider != null ? NumberFormatInfo.GetInstance(provider).NegativeSign + Tiny((ulong)-v, false) : Small(v);
            ulong raw = bits == 64 ? (ulong)v : (ulong)v & (1UL << bits) - 1;
            return Whole(v < 0 ? (ulong)-v : (ulong)v, v < 0, raw, format, provider, bits);
        }
        internal static string Format(ulong v, string format, IFormatProvider provider, int bits) {
            if (string.IsNullOrEmpty(format) || format == "G" || format == "D") return Small(v);
            return Whole(v, false, v, format, provider, bits);
        }
        static string Whole(ulong v, bool neg, ulong raw, string format, IFormatProvider provider, int bits) {
            int p;
            char c = Letter(format, out p);
            NumberFormatInfo info = NumberFormatInfo.GetInstance(provider);
            if (c == 'x' || c == 'X') {
                string s = Hex(raw, c == 'X');
                return s.PadLeft(Math.Max(p, 1), '0');
            }
            if (c == 'd' || c == 'D' || (c == 'g' || c == 'G') && p <= 0) {
                string s = Small(v);
                if (c != 'g' && c != 'G') s = s.PadLeft(Math.Max(p, 1), '0');
                return neg ? info.NegativeSign + s : s;
            }
            if (c == 'r' || c == 'R') throw new FormatException("Format specifier was invalid.");
            // 정수의 G는 자기 형이 담는 자릿수까지 쓴다
            Digits d = Digits.Of(v, neg, bits == 8 ? 3 : bits == 16 ? 5 : bits == 32 ? 10 : raw == v && !neg ? 20 : 19);
            d.precision = -d.precision;
            return c != 0 ? Standard(ref d, c, p, info) : Custom(ref d, format, info);
        }
        internal static string Hex(ulong v, bool upper) {
            char* b = stackalloc char[16];
            int i = 16;
            do { int k = (int)(v & 15); b[--i] = (char)(k < 10 ? '0' + k : (upper ? 'A' : 'a') + k - 10); v >>= 4; } while (v != 0);
            return new string(b, i, 16 - i);
        }
        internal static string Format(double v, string format, IFormatProvider provider, bool single) {
            NumberFormatInfo info = NumberFormatInfo.GetInstance(provider);
            if (double.IsNaN(v)) return info.NaNSymbol;
            if (double.IsPositiveInfinity(v)) return info.PositiveInfinitySymbol;
            if (double.IsNegativeInfinity(v)) return info.NegativeInfinitySymbol;
            int p = -1;
            char c = string.IsNullOrEmpty(format) ? 'G' : Letter(format, out p);
            int near = single ? 7 : 15, far = single ? 9 : 17, take = near;
            Digits d;
            switch (c) {
                case 'r': case 'R':
                    d = Digits.Of(v, near);
                    fixed (char* q = d.d) {
                        double back = d.n == 0 ? 0 : Nearest(q, d.n, d.scale, single);
                        if (back != Math.Abs(v)) { d = Digits.Of(v, far); return Standard(ref d, 'G', far, info); }
                    }
                    return Standard(ref d, 'G', near, info);
                case 'e': case 'E': if (p > near - 1) take = far; break;
                case 'g': case 'G': if (p > near) take = far; break;
                case 'd': case 'D': case 'x': case 'X': throw new FormatException("Format specifier was invalid.");
            }
            d = Digits.Of(v, take);
            if (c != 0) return Standard(ref d, c, p, info);
            return Custom(ref d, format, info);
        }
        internal static string Format(ref Digits d, string format, IFormatProvider provider) {
            NumberFormatInfo info = NumberFormatInfo.GetInstance(provider);
            int p = -1;
            char c = string.IsNullOrEmpty(format) ? 'G' : Letter(format, out p);
            if (c == 'd' || c == 'D' || c == 'x' || c == 'X' || c == 'r' || c == 'R') throw new FormatException("Format specifier was invalid.");
            return c != 0 ? Standard(ref d, c, p, info) : Custom(ref d, format, info);
        }
        /// "N2"처럼 글자 하나와 두 자리까지의 수면 그 글자를, 아니면 0을 준다
        static char Letter(string f, out int p) {
            p = -1;
            char c = f[0];
            if (!(c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z')) return '\0';
            if (f.Length == 1) return c;
            if (f.Length > 3) return '\0';
            int v = 0;
            for (int i = 1; i < f.Length; i++) { if (f[i] < '0' || f[i] > '9') return '\0'; v = v * 10 + f[i] - '0'; }
            p = v;
            return c;
        }

        static string Standard(ref Digits d, char c, int p, NumberFormatInfo info) {
            StringBuilder b = new StringBuilder();
            switch (c) {
                case 'c': case 'C':
                    if (p < 0) p = info.CurrencyDecimalDigits;
                    d.Round(d.scale + p);
                    Pattern(b, ref d, d.neg ? negCurrency[info.CurrencyNegativePattern] : posCurrency[info.CurrencyPositivePattern], p, info.CurrencyGroupSizes, info.CurrencyDecimalSeparator, info.CurrencyGroupSeparator, info);
                    break;
                case 'f': case 'F':
                    if (p < 0) p = info.NumberDecimalDigits;
                    d.Round(d.scale + p);
                    if (d.neg) b.Append(info.NegativeSign);
                    Fixed(b, ref d, p, null, info.NumberDecimalSeparator, null);
                    break;
                case 'n': case 'N':
                    if (p < 0) p = info.NumberDecimalDigits;
                    d.Round(d.scale + p);
                    Pattern(b, ref d, d.neg ? negNumber[info.NumberNegativePattern] : "#", p, info.NumberGroupSizes, info.NumberDecimalSeparator, info.NumberGroupSeparator, info);
                    break;
                case 'e': case 'E':
                    if (p < 0) p = 6;
                    d.Round(p + 1);
                    if (d.neg) b.Append(info.NegativeSign);
                    Science(b, ref d, p + 1, c, 3, info);
                    break;
                case 'g': case 'G':
                    int full = d.precision;
                    if (p < 1) p = full < 0 ? -full : full;
                    // decimal의 G는 자릿수를 안 주면 적힌 그대로다(끝의 0까지)
                    if (d.keep && p == 29) { if (d.neg && d.n > 0) b.Append(info.NegativeSign); Fixed(b, ref d, Math.Max(0, d.n - d.scale), null, info.NumberDecimalSeparator, null); break; }
                    d.Round(p);
                    if (d.neg) b.Append(info.NegativeSign);
                    General(b, ref d, p, info, c == 'g' ? 'e' : 'E');
                    break;
                case 'p': case 'P':
                    if (p < 0) p = info.PercentDecimalDigits;
                    if (d.n > 0) d.scale += 2;
                    d.Round(d.scale + p);
                    Pattern(b, ref d, d.neg ? negPercent[info.PercentNegativePattern] : posPercent[info.PercentPositivePattern], p, info.PercentGroupSizes, info.PercentDecimalSeparator, info.PercentGroupSeparator, info);
                    break;
                default: throw new FormatException("Format specifier was invalid.");
            }
            return b.ToString();
        }
        static readonly string[] posCurrency = { "$#", "#$", "$ #", "# $" };
        static readonly string[] negCurrency = { "($#)", "-$#", "$-#", "$#-", "(#$)", "-#$", "#-$", "#$-", "-# $", "-$ #", "# $-", "$ #-", "$ -#", "#- $", "($ #)", "(# $)" };
        static readonly string[] posPercent = { "# %", "#%", "%#", "% #" };
        static readonly string[] negPercent = { "-# %", "-#%", "-%#", "%-#", "%#-", "#-%", "#%-", "-% #", "# %-", "% #-", "% -#", "#- %" };
        static readonly string[] negNumber = { "(#)", "-#", "- #", "#-", "# -" };
        static void Pattern(StringBuilder b, ref Digits d, string pat, int p, int[] groups, string dot, string comma, NumberFormatInfo info) {
            foreach (char c in pat)
                switch (c) {
                    case '#': Fixed(b, ref d, p, groups, dot, comma); break;
                    case '-': b.Append(info.NegativeSign); break;
                    case '%': b.Append(info.PercentSymbol); break;
                    case '$': b.Append(info.CurrencySymbol); break;
                    default: b.Append(c); break;
                }
        }
        static void Fixed(StringBuilder b, ref Digits d, int p, int[] groups, string dot, string comma) {
            int whole = d.scale;
            if (whole <= 0) b.Append('0');
            else if (groups == null || groups.Length == 0) for (int i = 0; i < whole; i++) b.Append(d.At(i));
            else {
                // 오른쪽부터 묶음 크기를 세어 쉼표 자리를 정한다. 마지막 크기는 되풀이하고 0이면 더 묶지 않는다
                bool[] cut = new bool[whole + 1];
                int at = whole, g = 0;
                while (groups[g] > 0) {
                    at -= groups[g];
                    if (at <= 0) break;
                    cut[at] = true;
                    if (g + 1 < groups.Length) g++;
                }
                for (int i = 0; i < whole; i++) { if (cut[i]) b.Append(comma); b.Append(d.At(i)); }
            }
            if (p > 0) {
                b.Append(dot);
                for (int i = 0; i < p; i++) b.Append(d.At(d.scale + i));
            }
        }
        static void Exponent(StringBuilder b, int e, char c, int min, bool plus, NumberFormatInfo info) {
            b.Append(c);
            if (e < 0) { b.Append(info.NegativeSign); e = -e; } else if (plus) b.Append(info.PositiveSign);
            b.Append(Small(e).PadLeft(min, '0'));
        }
        static void Science(StringBuilder b, ref Digits d, int n, char c, int min, NumberFormatInfo info) {
            b.Append(d.At(0));
            if (n != 1) b.Append(info.NumberDecimalSeparator);
            for (int i = 1; i < n; i++) b.Append(d.At(i));
            Exponent(b, d.n == 0 ? 0 : d.scale - 1, c, min, true, info);
        }
        static void General(StringBuilder b, ref Digits d, int p, NumberFormatInfo info, char e) {
            int at = d.scale;
            bool science = at > p || at < -3;
            if (science) at = 1;
            if (at <= 0) b.Append('0');
            for (int i = 0; i < at; i++) b.Append(d.At(i));
            if (d.n > at || at < 0 && d.n > 0) {
                b.Append(info.NumberDecimalSeparator);
                for (int i = at; i < d.n; i++) b.Append(d.At(i));
            }
            if (science) Exponent(b, d.scale - 1, e, 2, true, info);
        }

        // "#,##0.00;(#);zero" 같은 직접 쓴 모양
        static int Section(string f, int which) {
            if (which == 0) return 0;
            int i = 0;
            while (i < f.Length) {
                char c = f[i++];
                if (c == '\'' || c == '"') { while (i < f.Length && f[i++] != c) { } }
                else if (c == '\\') i++;
                else if (c == ';' && --which == 0) return i >= f.Length || f[i] == ';' ? 0 : i;
            }
            return 0;
        }
        static string Custom(ref Digits d, string f, NumberFormatInfo info) {
            int from = Section(f, d.n == 0 ? 2 : d.neg ? 1 : 0);
            int digits, dot, first, last, scale, comma, commas = 0;
            bool science, group;
            for (;;) {
                digits = 0; dot = -1; first = int.MaxValue; last = 0; scale = 0; comma = -1;
                science = group = false;
                int i = from;
                while (i < f.Length && f[i] != ';') {
                    char c = f[i++];
                    switch (c) {
                        case '#': digits++; break;
                        case '0': if (first == int.MaxValue) first = digits; digits++; last = digits; break;
                        case '.': if (dot < 0) dot = digits; break;
                        case ',':
                            if (digits > 0 && dot < 0) {
                                if (comma == digits) commas++;
                                else { if (comma >= 0) group = true; comma = digits; commas = 1; }
                            }
                            break;
                        case '%': scale += 2; break;
                        case '\u2030': scale += 3; break;
                        case '\'': case '"': while (i < f.Length && f[i++] != c) { } break;
                        case '\\': if (i < f.Length) i++; break;
                        case 'E': case 'e':
                            if (i < f.Length && f[i] == '0' || i + 1 < f.Length && (f[i] == '+' || f[i] == '-') && f[i + 1] == '0') { while (++i < f.Length && f[i] == '0') { } science = true; }
                            break;
                    }
                }
                if (dot < 0) dot = digits;
                if (comma >= 0) { if (comma == dot) scale -= commas * 3; else group = true; }
                if (d.n > 0) { d.scale += scale; int s = science ? digits : d.scale + digits - dot; d.Round(s); if (d.n == 0) { int other = Section(f, 2); if (other != from) { from = other; continue; } } }
                else { d.neg = false; d.scale = 0; }
                break;
            }
            first = first < dot ? dot - first : 0;
            last = last > dot ? dot - last : 0;
            int at, extra;
            if (science) { at = dot; extra = 0; }
            else { at = Math.Max(d.scale, dot); extra = d.scale - dot; }
            // 쉼표를 넣을 자리(소수점에서 왼쪽으로 센 자리)
            int[] sizes = info.NumberGroupSizes;
            StringBuilder b = new StringBuilder();
            if (d.neg && from == 0) b.Append(info.NegativeSign);
            bool point = false;
            int k = 0;
            for (int i = from; i < f.Length && f[i] != ';';) {
                char c = f[i++];
                if (extra > 0 && (c == '#' || c == '0' || c == '.')) while (extra > 0) { b.Append(d.At(k++)); if (group && at > 1 && Cut(sizes, at - 1)) b.Append(info.NumberGroupSeparator); at--; extra--; }
                switch (c) {
                    case '#': case '0':
                        char x;
                        if (extra < 0) { extra++; x = at <= first ? '0' : '\0'; }
                        else x = k < d.n ? d.d[k++] : at > last ? '0' : '\0';
                        if (x != '\0') { b.Append(x); if (group && at > 1 && Cut(sizes, at - 1)) b.Append(info.NumberGroupSeparator); }
                        at--;
                        break;
                    case '.':
                        if (at != 0 || point) break;
                        if (last < 0 || dot < digits && k < d.n) { b.Append(info.NumberDecimalSeparator); point = true; }
                        break;
                    case '\u2030': b.Append(info.PerMilleSymbol); break;
                    case '%': b.Append(info.PercentSymbol); break;
                    case ',': break;
                    case '\'': case '"': while (i < f.Length && f[i] != c) b.Append(f[i++]); if (i < f.Length) i++; break;
                    case '\\': if (i < f.Length) b.Append(f[i++]); break;
                    case 'E': case 'e':
                        int min = 0;
                        bool plus = false;
                        if (science) {
                            if (i < f.Length && f[i] == '0') min++;
                            else if (i + 1 < f.Length && f[i] == '+' && f[i + 1] == '0') plus = true;
                            else if (!(i + 1 < f.Length && f[i] == '-' && f[i + 1] == '0')) { b.Append(c); break; }
                            while (++i < f.Length && f[i] == '0') min++;
                            Exponent(b, d.n == 0 ? 0 : d.scale - dot, c, Math.Min(min, 10), plus, info);
                            science = false;
                        }
                        else {
                            b.Append(c);
                            if (i < f.Length) { if (f[i] == '+' || f[i] == '-') b.Append(f[i++]); while (i < f.Length && f[i] == '0') b.Append(f[i++]); }
                        }
                        break;
                    default: b.Append(c); break;
                }
            }
            return b.ToString();
        }
        static bool Cut(int[] sizes, int at) {
            int g = 0;
            while (at > 0) {
                if (sizes.Length == 0 || sizes[g] == 0) return false;
                at -= sizes[g];
                if (g + 1 < sizes.Length) g++;
            }
            return at == 0;
        }

        // ---- 읽기 ----

        internal static string TooBig(int bits, bool signed) {
            string s = bits == 8 ? signed ? "a signed byte" : "an unsigned byte" : bits == 16 ? signed ? "an Int16" : "a UInt16" : bits == 32 ? signed ? "an Int32" : "a UInt32" : signed ? "an Int64" : "a UInt64";
            return "Value was either too large or too small for " + s + ".";
        }
        static bool White(char c) { return c == ' ' || c >= '\t' && c <= '\r'; }
        static bool Take(string s, ref int i, string what) { if (string.IsNullOrEmpty(what) || string.CompareOrdinal(s, i, what, 0, what.Length) != 0) return false; i += what.Length; return true; }
        /// 글자를 숫자 줄로 읽는다. 모양이 틀리면 false
        internal static bool Read(string s, NumberStyles style, NumberFormatInfo info, out Digits d) {
            d = new Digits();
            char[] b = new char[s.Length];
            int i = 0, n = s.Length;
            bool sign = false, paren = false, money = false, any = false, point = false;
            bool cur = (style & NumberStyles.AllowCurrencySymbol) != 0;
            string dot = info.NumberDecimalSeparator, comma = info.NumberGroupSeparator;
            for (;;) {
                if (i < n && White(s[i]) && (style & NumberStyles.AllowLeadingWhite) != 0 && (!sign || money || info.NumberNegativePattern == 2)) { i++; continue; }
                if (!sign && (style & NumberStyles.AllowLeadingSign) != 0) {
                    if (Take(s, ref i, info.NegativeSign)) { sign = d.neg = true; continue; }
                    if (Take(s, ref i, info.PositiveSign)) { sign = true; continue; }
                }
                if (i < n && s[i] == '(' && !sign && (style & NumberStyles.AllowParentheses) != 0) { sign = paren = d.neg = true; i++; continue; }
                if (cur && !money && Take(s, ref i, info.CurrencySymbol)) { money = true; continue; }
                break;
            }
            for (; ; ) {
                if (i < n && s[i] >= '0' && s[i] <= '9') {
                    any = true;
                    char c = s[i++];
                    if (c != '0' || d.n > 0) { b[d.n++] = c; if (!point) d.scale++; }
                    else if (point) d.scale--;
                }
                else if (!point && (style & NumberStyles.AllowDecimalPoint) != 0 && Take(s, ref i, dot)) point = true;
                else if (any && !point && (style & NumberStyles.AllowThousands) != 0 && Take(s, ref i, comma)) { }
                else break;
            }
            if (!any) return false;
            if (i < n && (s[i] == 'e' || s[i] == 'E') && (style & NumberStyles.AllowExponent) != 0) {
                int j = i + 1, e = 0;
                bool minus = false;
                if (Take(s, ref j, info.NegativeSign)) minus = true; else Take(s, ref j, info.PositiveSign);
                if (j < n && s[j] >= '0' && s[j] <= '9') {
                    while (j < n && s[j] >= '0' && s[j] <= '9') { if (e < 100000) e = e * 10 + s[j] - '0'; j++; }
                    d.scale += minus ? -e : e;
                    i = j;
                }
            }
            for (;;) {
                if (i < n && White(s[i]) && (style & NumberStyles.AllowTrailingWhite) != 0) { i++; continue; }
                if (!sign && (style & NumberStyles.AllowTrailingSign) != 0) {
                    if (Take(s, ref i, info.NegativeSign)) { sign = d.neg = true; continue; }
                    if (Take(s, ref i, info.PositiveSign)) { sign = true; continue; }
                }
                if (i < n && s[i] == ')' && paren) { paren = false; i++; continue; }
                if (cur && !money && Take(s, ref i, info.CurrencySymbol)) { money = true; continue; }
                break;
            }
            // 끝에 붙은 널은 눈감아 준다
            while (i < n && s[i] == '\0') i++;
            if (i < n || paren) return false;
            d.written = d.n;
            while (d.n > 0 && b[d.n - 1] == '0') d.n--;
            if (d.n == 0 && !point) d.scale = 0;
            d.d = b;
            return true;
        }
        static void Check(NumberStyles style, bool real) {
            if (((int)style & ~0x3ff) != 0) throw new ArgumentException("An undefined NumberStyles value is being used.", "style");
            if ((style & NumberStyles.AllowHexSpecifier) != 0) {
                if (real) throw new ArgumentException("The number style AllowHexSpecifier is not supported on floating point data types.");
                if ((style & ~NumberStyles.HexNumber) != 0) throw new ArgumentException("With the AllowHexSpecifier bit set in the enum bit field, the only other valid bits that can be combined into the enum value must be a subset of those in HexNumber.");
            }
        }
        /// 0은 됨, 1은 모양이 틀림, 2는 넘침
        static int Magnitude(string s, NumberStyles style, IFormatProvider provider, int bits, out ulong v, out bool neg) {
            v = 0;
            neg = false;
            Check(style, false);
            if (s == null) return 1;
            if ((style & NumberStyles.AllowHexSpecifier) != 0) {
                int i = 0, n = s.Length, from;
                if ((style & NumberStyles.AllowLeadingWhite) != 0) while (i < n && White(s[i])) i++;
                if ((style & NumberStyles.AllowTrailingWhite) != 0) while (n > i && White(s[n - 1])) n--;
                while (n > i && s[n - 1] == '\0') n--;
                from = i;
                bool over = false;
                for (; i < n; i++) {
                    char c = s[i];
                    int k = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
                    if (k < 0) return 1;
                    if (v >> bits - 4 != 0) over = true;
                    v = v << 4 | (uint)k;
                }
                return i == from ? 1 : over ? 2 : 0;
            }
            Digits d;
            if (!Read(s, style, NumberFormatInfo.GetInstance(provider), out d)) return 1;
            neg = d.neg;
            if (d.n == 0) return 0;
            if (d.scale > 20 || d.n > d.scale) return 2;
            for (int i = 0; i < d.scale; i++) {
                if (v > ulong.MaxValue / 10) return 2;
                ulong w = v * 10 + (ulong)(d.At(i) - '0');
                if (w < v * 10) return 2;
                v = w;
            }
            return 0;
        }
        internal static int TryInteger(string s, NumberStyles style, IFormatProvider provider, int bits, out long r) {
            ulong v;
            bool neg;
            // 흔한 경우는 빠르게
            if (style == NumberStyles.Integer && s != null && s.Length > 0 && s.Length < 10) {
                int i = s[0] == '-' ? 1 : 0, x = 0;
                for (; i < s.Length; i++) { int k = s[i] - '0'; if ((uint)k > 9) break; x = x * 10 + k; }
                if (i == s.Length && !(i == 1 && s[0] == '-')) {
                    r = s[0] == '-' ? -x : x;
                    return bits < 32 && (r < -(1L << bits - 1) || r >= 1L << bits - 1) ? 2 : 0;
                }
            }
            r = 0;
            int e = Magnitude(s, style, provider, bits, out v, out neg);
            if (e != 0) return e;
            if ((style & NumberStyles.AllowHexSpecifier) != 0) { r = bits == 8 ? (sbyte)v : bits == 16 ? (short)v : bits == 32 ? (int)v : (long)v; return 0; }
            ulong top = 1UL << bits - 1;
            if (neg ? v > top : v >= top) return 2;
            r = neg ? (long)(0 - v) : (long)v;
            return 0;
        }
        internal static int TryInteger(string s, NumberStyles style, IFormatProvider provider, int bits, out ulong r) {
            bool neg;
            int e = Magnitude(s, style, provider, bits, out r, out neg);
            if (e != 0) return e;
            return neg && r != 0 || bits < 64 && r >> bits != 0 ? 2 : 0;
        }
        /// 실수로 읽는다. 0은 됨, 1은 모양이 틀림, 2는 넘침
        internal static int TryReal(string s, NumberStyles style, IFormatProvider provider, bool single, out double r) {
            r = 0;
            Check(style, true);
            if (s == null) return 1;
            NumberFormatInfo info = NumberFormatInfo.GetInstance(provider);
            Digits d;
            if (!Read(s, style, info, out d)) {
                string t = s.Trim();
                if (t == info.PositiveInfinitySymbol) r = double.PositiveInfinity;
                else if (t == info.NegativeInfinitySymbol) r = double.NegativeInfinity;
                else if (t == info.NaNSymbol) r = double.NaN;
                else return 1;
                return 0;
            }
            if (d.n > 0) fixed (char* p = d.d) r = Nearest(p, d.n, d.scale, single);
            if (d.neg) r = -r;
            return double.IsInfinity(r) ? 2 : 0;
        }
    }
}
