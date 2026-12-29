// 날짜와 시간
using System.Globalization;
using System.Runtime.InteropServices;
using System.Runtime.Serialization;
using System.Text;

namespace System {
    public enum DayOfWeek { Sunday, Monday, Tuesday, Wednesday, Thursday, Friday, Saturday }
    public enum DateTimeKind { Unspecified, Utc, Local }

    [Serializable] public struct TimeSpan : IComparable, IComparable<TimeSpan>, IEquatable<TimeSpan>, IFormattable {
        internal long _t;
        public const long TicksPerMillisecond = 10000, TicksPerSecond = 10000000, TicksPerMinute = 600000000, TicksPerHour = 36000000000, TicksPerDay = 864000000000;
        public static readonly TimeSpan Zero = new TimeSpan(0), MaxValue = new TimeSpan(long.MaxValue), MinValue = new TimeSpan(long.MinValue);
        public TimeSpan(long ticks) { _t = ticks; }
        public TimeSpan(int hours, int minutes, int seconds) : this(0, hours, minutes, seconds, 0) { }
        public TimeSpan(int days, int hours, int minutes, int seconds) : this(days, hours, minutes, seconds, 0) { }
        public TimeSpan(int days, int hours, int minutes, int seconds, int milliseconds) {
            long ms = ((long)days * 3600 * 24 + (long)hours * 3600 + (long)minutes * 60 + seconds) * 1000 + milliseconds;
            if (ms > long.MaxValue / TicksPerMillisecond || ms < long.MinValue / TicksPerMillisecond) throw new ArgumentOutOfRangeException(null, "TimeSpan overflowed because the duration is too long.");
            _t = ms * TicksPerMillisecond;
        }
        public long Ticks { get { return _t; } }
        public int Days { get { return (int)(_t / TicksPerDay); } }
        public int Hours { get { return (int)(_t / TicksPerHour % 24); } }
        public int Minutes { get { return (int)(_t / TicksPerMinute % 60); } }
        public int Seconds { get { return (int)(_t / TicksPerSecond % 60); } }
        public int Milliseconds { get { return (int)(_t / TicksPerMillisecond % 1000); } }
        public double TotalDays { get { return _t * (1.0 / TicksPerDay); } }
        public double TotalHours { get { return _t * (1.0 / TicksPerHour); } }
        public double TotalMinutes { get { return _t * (1.0 / TicksPerMinute); } }
        public double TotalSeconds { get { return _t * (1.0 / TicksPerSecond); } }
        public double TotalMilliseconds { get { return _t * (1.0 / TicksPerMillisecond); } }
        static OverflowException Long() { return new OverflowException("TimeSpan overflowed because the duration is too long."); }
        public TimeSpan Add(TimeSpan ts) { long r = _t + ts._t; if (_t >> 63 == ts._t >> 63 && _t >> 63 != r >> 63) throw Long(); return new TimeSpan(r); }
        public TimeSpan Subtract(TimeSpan ts) { long r = _t - ts._t; if (_t >> 63 != ts._t >> 63 && _t >> 63 != r >> 63) throw Long(); return new TimeSpan(r); }
        public TimeSpan Negate() { if (_t == long.MinValue) throw new OverflowException("Negating the minimum value of a twos complement number is invalid."); return new TimeSpan(-_t); }
        public TimeSpan Duration() { if (_t == long.MinValue) throw new OverflowException("The duration cannot be returned for TimeSpan.MinValue because the absolute value of TimeSpan.MinValue exceeds the value of TimeSpan.MaxValue."); return new TimeSpan(_t < 0 ? -_t : _t); }
        static TimeSpan Interval(double value, int scale) {
            if (double.IsNaN(value)) throw new ArgumentException("TimeSpan does not accept floating point Not-a-Number values.");
            // .NET Framework는 밀리초로 반올림한다
            double ms = value * scale + (value >= 0 ? 0.5 : -0.5);
            if (ms > long.MaxValue / TicksPerMillisecond || ms < long.MinValue / TicksPerMillisecond) throw Long();
            return new TimeSpan((long)ms * TicksPerMillisecond);
        }
        public static TimeSpan FromDays(double v) { return Interval(v, 86400000); }
        public static TimeSpan FromHours(double v) { return Interval(v, 3600000); }
        public static TimeSpan FromMinutes(double v) { return Interval(v, 60000); }
        public static TimeSpan FromSeconds(double v) { return Interval(v, 1000); }
        public static TimeSpan FromMilliseconds(double v) { return Interval(v, 1); }
        public static TimeSpan FromTicks(long v) { return new TimeSpan(v); }
        public static int Compare(TimeSpan a, TimeSpan b) { return a._t.CompareTo(b._t); }
        public int CompareTo(object value) { if (value == null) return 1; if (!(value is TimeSpan)) throw new ArgumentException("Object must be of type TimeSpan."); return _t.CompareTo(((TimeSpan)value)._t); }
        public int CompareTo(TimeSpan value) { return _t.CompareTo(value._t); }
        public override bool Equals(object value) { return value is TimeSpan && ((TimeSpan)value)._t == _t; }
        public bool Equals(TimeSpan obj) { return obj._t == _t; }
        public static bool Equals(TimeSpan a, TimeSpan b) { return a._t == b._t; }
        public override int GetHashCode() { return (int)_t ^ (int)(_t >> 32); }
        public static TimeSpan operator -(TimeSpan t) { return t.Negate(); }
        public static TimeSpan operator +(TimeSpan t) { return t; }
        public static TimeSpan operator -(TimeSpan a, TimeSpan b) { return a.Subtract(b); }
        public static TimeSpan operator +(TimeSpan a, TimeSpan b) { return a.Add(b); }
        public static bool operator ==(TimeSpan a, TimeSpan b) { return a._t == b._t; }
        public static bool operator !=(TimeSpan a, TimeSpan b) { return a._t != b._t; }
        public static bool operator <(TimeSpan a, TimeSpan b) { return a._t < b._t; }
        public static bool operator <=(TimeSpan a, TimeSpan b) { return a._t <= b._t; }
        public static bool operator >(TimeSpan a, TimeSpan b) { return a._t > b._t; }
        public static bool operator >=(TimeSpan a, TimeSpan b) { return a._t >= b._t; }
        public override string ToString() { return ToString("c", null); }
        public string ToString(string format) { return ToString(format, null); }
        public string ToString(string format, IFormatProvider provider) {
            if (string.IsNullOrEmpty(format)) format = "c";
            ulong t = _t < 0 ? (ulong)-_t : (ulong)_t;
            ulong days = t / TicksPerDay;
            int h = (int)(t / TicksPerHour % 24), m = (int)(t / TicksPerMinute % 60), s = (int)(t / TicksPerSecond % 60), f = (int)(t % TicksPerSecond);
            StringBuilder b = new StringBuilder();
            if (format.Length == 1) {
                char c = format[0];
                if (_t < 0) b.Append('-');
                if (c == 'c' || c == 't' || c == 'T') {
                    if (days != 0) b.Append(days).Append('.');
                    b.Append(DateText.Pad(h, 2)).Append(':').Append(DateText.Pad(m, 2)).Append(':').Append(DateText.Pad(s, 2));
                    if (f != 0) b.Append('.').Append(DateText.Pad(f, 7));
                    return b.ToString();
                }
                if (c == 'g') {
                    if (days != 0) b.Append(days).Append(':');
                    b.Append(h).Append(':').Append(DateText.Pad(m, 2)).Append(':').Append(DateText.Pad(s, 2));
                    if (f != 0) b.Append('.').Append(DateText.Pad(f, 7).TrimEnd('0'));
                    return b.ToString();
                }
                if (c == 'G') return b.Append(days).Append(':').Append(DateText.Pad(h, 2)).Append(':').Append(DateText.Pad(m, 2)).Append(':').Append(DateText.Pad(s, 2)).Append('.').Append(DateText.Pad(f, 7)).ToString();
                throw new FormatException("Input string was not in a correct format.");
            }
            for (int i = 0; i < format.Length;) {
                char c = format[i];
                int n = DateText.Run(format, i);
                switch (c) {
                    case 'h': if (n > 2) throw new FormatException("Input string was not in a correct format."); b.Append(DateText.Pad(h, n)); break;
                    case 'm': if (n > 2) throw new FormatException("Input string was not in a correct format."); b.Append(DateText.Pad(m, n)); break;
                    case 's': if (n > 2) throw new FormatException("Input string was not in a correct format."); b.Append(DateText.Pad(s, n)); break;
                    case 'd': if (n > 8) throw new FormatException("Input string was not in a correct format."); b.Append(days.ToString().PadLeft(n, '0')); break;
                    case 'f': if (n > 7) throw new FormatException("Input string was not in a correct format."); b.Append(DateText.Pad(f, 7).Substring(0, n)); break;
                    case 'F': if (n > 7) throw new FormatException("Input string was not in a correct format."); b.Append(DateText.Pad(f, 7).Substring(0, n).TrimEnd('0')); break;
                    case '\'': case '"': n = DateText.Quoted(format, i, b); break;
                    case '\\': if (i + 1 >= format.Length) throw new FormatException("Input string was not in a correct format."); b.Append(format[i + 1]); n = 2; break;
                    case '%': if (i + 1 >= format.Length || format[i + 1] == '%') throw new FormatException("Input string was not in a correct format."); n = 1; break;
                    default: throw new FormatException("Input string was not in a correct format.");
                }
                i += n;
            }
            return b.ToString();
        }
        /// 0은 됨, 1은 모양이 틀림, 2는 넘침
        static int Read(string s, out TimeSpan r) {
            r = Zero;
            if (s == null) return 1;
            s = s.Trim();
            bool neg = s.StartsWith("-", StringComparison.Ordinal);
            if (neg) s = s.Substring(1);
            // [일.]시:분[:초[.소수]] 또는 일 하나
            long frac = 0;
            string[] p = s.Split(':');
            long d = 0;
            int[] v = new int[3];
            if (p.Length > 4 || s.Length == 0) return 1;
            string last = p[p.Length - 1];
            int dot = last.IndexOf('.');
            if (p.Length >= 3 && dot >= 0) {
                string f = last.Substring(dot + 1);
                if (f.Length == 0 || f.Length > 7) return f.Length == 0 ? 1 : 2;
                foreach (char c in f) { if (c < '0' || c > '9') return 1; frac = frac * 10 + c - '0'; }
                for (int i = f.Length; i < 7; i++) frac *= 10;
                p[p.Length - 1] = last.Substring(0, dot);
            }
            int from = 0;
            if (p.Length == 1) { if (!Whole(p[0], out d)) return 1; if (d > 10675199) return 2; r = new TimeSpan((neg ? -d : d) * TicksPerDay); return 0; }
            int q = p[0].IndexOf('.');
            if (q >= 0) { if (!Whole(p[0].Substring(0, q), out d)) return 1; p[0] = p[0].Substring(q + 1); }
            else if (p.Length == 4) { if (!Whole(p[0], out d)) return 1; from = 1; }
            for (int i = from; i < p.Length; i++) { long x; if (!Whole(p[i], out x)) return 1; if (x > (i == from ? 23 : 59)) return 2; v[i - from] = (int)x; }
            if (d > 10675199) return 2;
            long t = d * TicksPerDay + (v[0] * 3600L + v[1] * 60 + v[2]) * TicksPerSecond + frac;
            r = new TimeSpan(neg ? -t : t);
            return 0;
        }
        static bool Whole(string s, out long v) { v = 0; if (s.Length == 0 || s.Length > 8) return false; foreach (char c in s) { if (c < '0' || c > '9') return false; v = v * 10 + c - '0'; } return true; }
        public static TimeSpan Parse(string s) {
            if (s == null) throw new ArgumentNullException("input");
            TimeSpan r;
            int e = Read(s, out r);
            if (e == 1) throw new FormatException("String was not recognized as a valid TimeSpan.");
            if (e == 2) throw new OverflowException("The TimeSpan could not be parsed because at least one of the numeric components is out of range or contains too many digits.");
            return r;
        }
        public static TimeSpan Parse(string input, IFormatProvider formatProvider) { return Parse(input); }
        public static bool TryParse(string s, out TimeSpan result) { return Read(s, out result) == 0; }
        public static bool TryParse(string s, IFormatProvider formatProvider, out TimeSpan result) { return Read(s, out result) == 0; }
        public static TimeSpan ParseExact(string input, string format, IFormatProvider formatProvider, TimeSpanStyles styles) { TimeSpan r = ParseExact(input, format, formatProvider); return (styles & TimeSpanStyles.AssumeNegative) != 0 && format.Length > 1 ? -r : r; }
        public static TimeSpan ParseExact(string input, string[] formats, IFormatProvider formatProvider) { TimeSpan r; if (!TryParseExact(input, formats, formatProvider, out r)) throw new FormatException("Input string was not in a correct format."); return r; }
        public static TimeSpan ParseExact(string input, string[] formats, IFormatProvider formatProvider, TimeSpanStyles styles) { TimeSpan r; if (!TryParseExact(input, formats, formatProvider, styles, out r)) throw new FormatException("Input string was not in a correct format."); return r; }
        public static bool TryParseExact(string input, string format, IFormatProvider formatProvider, TimeSpanStyles styles, out TimeSpan result) { bool ok = TryParseExact(input, format, formatProvider, out result); if (ok && (styles & TimeSpanStyles.AssumeNegative) != 0 && format.Length > 1) result = -result; return ok; }
        public static bool TryParseExact(string input, string[] formats, IFormatProvider formatProvider, out TimeSpan result) { return TryParseExact(input, formats, formatProvider, TimeSpanStyles.None, out result); }
        public static bool TryParseExact(string input, string[] formats, IFormatProvider formatProvider, TimeSpanStyles styles, out TimeSpan result) { result = Zero; if (formats == null) return false; foreach (string f in formats) if (TryParseExact(input, f, formatProvider, styles, out result)) return true; return false; }
        public static TimeSpan ParseExact(string input, string format, IFormatProvider formatProvider) { TimeSpan r; if (!TryParseExact(input, format, formatProvider, out r)) throw new FormatException("Input string was not in a correct format."); return r; }
        public static bool TryParseExact(string input, string format, IFormatProvider formatProvider, out TimeSpan result) {
            result = Zero;
            if (input == null || string.IsNullOrEmpty(format)) return false;
            if (format.Length == 1) return Read(input, out result) == 0;
            long d = 0, h = 0, m = 0, s = 0, f = 0;
            int at = 0;
            for (int i = 0; i < format.Length;) {
                char c = format[i];
                int n = DateText.Run(format, i);
                if ("dhms".IndexOf(c) >= 0) {
                    long v = 0;
                    int k = 0;
                    while (at < input.Length && char.IsDigit(input[at]) && k < (n == 1 ? c == 'd' ? 8 : 2 : n)) { v = v * 10 + input[at++] - '0'; k++; }
                    if (k == 0 || n > 1 && k < n) return false;
                    if (c == 'd') d = v; else if (c == 'h') h = v; else if (c == 'm') m = v; else s = v;
                }
                else if (c == 'f' || c == 'F') {
                    int k = 0;
                    while (k < n && at < input.Length && char.IsDigit(input[at])) { f = f * 10 + input[at++] - '0'; k++; }
                    if (c == 'f' && k < n) return false;
                    for (; k < 7; k++) f *= 10;
                }
                else {
                    StringBuilder b = new StringBuilder();
                    if (c == '\'' || c == '"') n = DateText.Quoted(format, i, b); else if (c == '\\') { b.Append(format[i + 1]); n = 2; } else if (c == '%') { i++; continue; } else { n = 1; b.Append(c); }
                    if (string.CompareOrdinal(input, at, b.ToString(), 0, b.Length) != 0) return false;
                    at += b.Length;
                }
                i += n;
            }
            if (at != input.Length || h > 23 || m > 59 || s > 59) return false;
            result = new TimeSpan(d * TicksPerDay + (h * 3600 + m * 60 + s) * TicksPerSecond + f);
            return true;
        }
    }

    [Serializable, StructLayout(LayoutKind.Auto)] public struct DateTime : IComparable, IFormattable, IConvertible, IComparable<DateTime>, IEquatable<DateTime>, ISerializable {
        // 아래 62비트가 틱, 위 2비트가 종류
        ulong _v;
        const ulong Mask = 0x3fffffffffffffff;
        const long Max = 3155378975999999999;
        public static readonly DateTime MinValue = new DateTime(0, DateTimeKind.Unspecified), MaxValue = new DateTime(Max, DateTimeKind.Unspecified);
        public DateTime(long ticks) : this(ticks, DateTimeKind.Unspecified) { }
        public DateTime(long ticks, DateTimeKind kind) { if (ticks < 0 || ticks > Max) throw new ArgumentOutOfRangeException("ticks", "Ticks must be between DateTime.MinValue.Ticks and DateTime.MaxValue.Ticks."); _v = (ulong)ticks | (ulong)kind << 62; }
        public DateTime(int year, int month, int day) : this(Date_(year, month, day), DateTimeKind.Unspecified) { }
        public DateTime(int year, int month, int day, Calendar calendar) : this(year, month, day) { }
        public DateTime(int year, int month, int day, int hour, int minute, int second) : this(year, month, day, hour, minute, second, 0, DateTimeKind.Unspecified) { }
        public DateTime(int year, int month, int day, int hour, int minute, int second, DateTimeKind kind) : this(year, month, day, hour, minute, second, 0, kind) { }
        public DateTime(int year, int month, int day, int hour, int minute, int second, int millisecond) : this(year, month, day, hour, minute, second, millisecond, DateTimeKind.Unspecified) { }
        public DateTime(int year, int month, int day, int hour, int minute, int second, int millisecond, DateTimeKind kind) {
            if ((uint)hour > 23 || (uint)minute > 59 || (uint)second > 59) throw new ArgumentOutOfRangeException(null, "Hour, Minute, and Second parameters describe an un-representable DateTime.");
            if ((uint)millisecond > 999) throw new ArgumentOutOfRangeException("millisecond", "Valid values are between 0 and 999, inclusive.");
            _v = (ulong)(Date_(year, month, day) + (hour * 3600L + minute * 60 + second) * TimeSpan.TicksPerSecond + millisecond * TimeSpan.TicksPerMillisecond) | (ulong)kind << 62;
        }
        static readonly int[] Sum = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365 };
        static int Before(int m, bool leap) { return Sum[m] + (leap && m > 1 ? 1 : 0); }
        static long Date_(int y, int m, int d) {
            if (y < 1 || y > 9999 || m < 1 || m > 12 || d < 1 || d > DaysInMonth(y, m)) throw new ArgumentOutOfRangeException(null, "Year, Month, and Day parameters describe an un-representable DateTime.");
            int n = y - 1;
            return (n * 365L + n / 4 - n / 100 + n / 400 + Before(m - 1, IsLeapYear(y)) + d - 1) * TimeSpan.TicksPerDay;
        }
        void Split(out int y, out int yday, out int m, out int d) {
            int n = (int)(Ticks / TimeSpan.TicksPerDay);
            int q = n / 146097; n -= q * 146097;
            int c = Math.Min(n / 36524, 3); n -= c * 36524;
            int f = n / 1461; n -= f * 1461;
            int o = Math.Min(n / 365, 3); n -= o * 365;
            y = q * 400 + c * 100 + f * 4 + o + 1;
            yday = n;
            bool leap = IsLeapYear(y);
            m = 1;
            while (n >= Before(m, leap)) m++;
            d = n - Before(m - 1, leap) + 1;
        }
        public static bool IsLeapYear(int year) { if (year < 1 || year > 9999) throw new ArgumentOutOfRangeException("year", "Year must be between 1 and 9999."); return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); }
        public static int DaysInMonth(int year, int month) { if (month < 1 || month > 12) throw new ArgumentOutOfRangeException("month", "Month must be between one and twelve."); bool l = IsLeapYear(year); return Before(month, l) - Before(month - 1, l); }
        public long Ticks { get { return (long)(_v & Mask); } }
        public DateTimeKind Kind { get { return (DateTimeKind)(int)(_v >> 62); } }
        public int Year { get { int y, n, m, d; Split(out y, out n, out m, out d); return y; } }
        public int Month { get { int y, n, m, d; Split(out y, out n, out m, out d); return m; } }
        public int Day { get { int y, n, m, d; Split(out y, out n, out m, out d); return d; } }
        public int DayOfYear { get { int y, n, m, d; Split(out y, out n, out m, out d); return n + 1; } }
        public DayOfWeek DayOfWeek { get { return (DayOfWeek)(int)((Ticks / TimeSpan.TicksPerDay + 1) % 7); } }
        public int Hour { get { return (int)(Ticks / TimeSpan.TicksPerHour % 24); } }
        public int Minute { get { return (int)(Ticks / TimeSpan.TicksPerMinute % 60); } }
        public int Second { get { return (int)(Ticks / TimeSpan.TicksPerSecond % 60); } }
        public int Millisecond { get { return (int)(Ticks / TimeSpan.TicksPerMillisecond % 1000); } }
        public TimeSpan TimeOfDay { get { return new TimeSpan(Ticks % TimeSpan.TicksPerDay); } }
        public DateTime Date { get { return Put(Ticks - Ticks % TimeSpan.TicksPerDay); } }
        DateTime Put(long ticks) { if (ticks < 0 || ticks > Max) throw new ArgumentOutOfRangeException("value", "The added or subtracted value results in an un-representable DateTime."); DateTime r; r._v = (ulong)ticks | _v & ~Mask; return r; }
        [DllImport("kernel32")] static extern void GetSystemTimeAsFileTime(out long t);
        public static DateTime UtcNow { get { long t; GetSystemTimeAsFileTime(out t); return new DateTime(t + FileBase, DateTimeKind.Utc); } }
        public static DateTime Now { get { return UtcNow.ToLocalTime(); } }
        public static DateTime Today { get { return Now.Date; } }
        const long FileBase = 504911232000000000;
        public static DateTime SpecifyKind(DateTime value, DateTimeKind kind) { return new DateTime(value.Ticks, kind); }
        public DateTime AddTicks(long value) { return Put(Ticks + value); }
        DateTime Add(double value, int scale) { double ms = value * scale + (value >= 0 ? 0.5 : -0.5); if (!(ms > -315537897600000.0 && ms < 315537897600000.0)) throw new ArgumentOutOfRangeException("value", "Value to add was out of range."); return AddTicks((long)ms * TimeSpan.TicksPerMillisecond); }
        public DateTime AddDays(double value) { return Add(value, 86400000); }
        public DateTime AddHours(double value) { return Add(value, 3600000); }
        public DateTime AddMinutes(double value) { return Add(value, 60000); }
        public DateTime AddSeconds(double value) { return Add(value, 1000); }
        public DateTime AddMilliseconds(double value) { return Add(value, 1); }
        public DateTime AddMonths(int months) {
            if (months < -120000 || months > 120000) throw new ArgumentOutOfRangeException("months", "Months value must be between +/-120000.");
            int y, n, m, d;
            Split(out y, out n, out m, out d);
            int i = m - 1 + months;
            if (i >= 0) { m = i % 12 + 1; y += i / 12; } else { m = 12 + (i + 1) % 12; y += (i - 11) / 12; }
            if (y < 1 || y > 9999) throw new ArgumentOutOfRangeException("months", "The added or subtracted value results in an un-representable DateTime.");
            return Put(Date_(y, m, Math.Min(d, DaysInMonth(y, m))) + Ticks % TimeSpan.TicksPerDay);
        }
        public DateTime AddYears(int value) { if (value < -10000 || value > 10000) throw new ArgumentOutOfRangeException("years", "Years value must be between +/-10000."); return AddMonths(value * 12); }
        public DateTime Add(TimeSpan value) { return AddTicks(value._t); }
        public DateTime Subtract(TimeSpan value) { return AddTicks(-value._t); }
        public TimeSpan Subtract(DateTime value) { return new TimeSpan(Ticks - value.Ticks); }
        public static DateTime operator +(DateTime d, TimeSpan t) { return d.AddTicks(t._t); }
        public static DateTime operator -(DateTime d, TimeSpan t) { return d.AddTicks(-t._t); }
        public static TimeSpan operator -(DateTime a, DateTime b) { return new TimeSpan(a.Ticks - b.Ticks); }
        public static bool operator ==(DateTime a, DateTime b) { return a.Ticks == b.Ticks; }
        public static bool operator !=(DateTime a, DateTime b) { return a.Ticks != b.Ticks; }
        public static bool operator <(DateTime a, DateTime b) { return a.Ticks < b.Ticks; }
        public static bool operator <=(DateTime a, DateTime b) { return a.Ticks <= b.Ticks; }
        public static bool operator >(DateTime a, DateTime b) { return a.Ticks > b.Ticks; }
        public static bool operator >=(DateTime a, DateTime b) { return a.Ticks >= b.Ticks; }
        public static int Compare(DateTime a, DateTime b) { return a.Ticks.CompareTo(b.Ticks); }
        public int CompareTo(object value) { if (value == null) return 1; if (!(value is DateTime)) throw new ArgumentException("Object must be of type DateTime."); return Compare(this, (DateTime)value); }
        public int CompareTo(DateTime value) { return Compare(this, value); }
        public override bool Equals(object value) { return value is DateTime && ((DateTime)value).Ticks == Ticks; }
        public bool Equals(DateTime value) { return value.Ticks == Ticks; }
        public static bool Equals(DateTime a, DateTime b) { return a.Ticks == b.Ticks; }
        public override int GetHashCode() { return (int)Ticks ^ (int)(Ticks >> 32); }
        public DateTime ToLocalTime() { return Kind == DateTimeKind.Local ? this : new DateTime(Clamp(Ticks + TimeZoneInfo.Offset), DateTimeKind.Local); }
        public DateTime ToUniversalTime() { return Kind == DateTimeKind.Utc ? this : new DateTime(Clamp(Ticks - TimeZoneInfo.Offset), DateTimeKind.Utc); }
        static long Clamp(long t) { return t < 0 ? 0 : t > Max ? Max : t; }
        public bool IsDaylightSavingTime() { return false; }
        public long ToFileTimeUtc() { long t = (Kind == DateTimeKind.Local ? ToUniversalTime().Ticks : Ticks) - FileBase; if (t < 0) throw new ArgumentOutOfRangeException(null, "Not a valid Win32 FileTime."); return t; }
        public long ToFileTime() { return ToUniversalTime().ToFileTimeUtc(); }
        public static DateTime FromFileTimeUtc(long fileTime) { if (fileTime < 0 || fileTime > Max - FileBase) throw new ArgumentOutOfRangeException("fileTime", "Not a valid Win32 FileTime."); return new DateTime(fileTime + FileBase, DateTimeKind.Utc); }
        public static DateTime FromFileTime(long fileTime) { return FromFileTimeUtc(fileTime).ToLocalTime(); }
        public long ToBinary() { return Kind == DateTimeKind.Local ? (long)((ulong)(Ticks - TimeZoneInfo.Offset) & Mask | 1UL << 63) : (long)_v; }
        public static DateTime FromBinary(long d) { return d < 0 ? new DateTime((long)((ulong)d & Mask), DateTimeKind.Utc).ToLocalTime() : new DateTime((long)((ulong)d & Mask), (DateTimeKind)(int)((ulong)d >> 62)); }
        // OLE 날짜: 1899-12-30부터의 날 수
        public double ToOADate() { long t = Ticks; if (t == 0) return 0; if (t < TimeSpan.TicksPerDay) t += 599264352000000000; long ms = (t - 599264352000000000) / TimeSpan.TicksPerMillisecond; if (ms < 0) { long f = ms % 86400000; if (f != 0) ms -= (86400000 + f) * 2; } return ms / 86400000.0; }
        public static DateTime FromOADate(double d) { long ms = (long)(d * 86400000.0 + (d >= 0 ? 0.5 : -0.5)); if (ms < 0) ms -= ms % 86400000 * 2; return new DateTime(ms * TimeSpan.TicksPerMillisecond + 599264352000000000); }
        public override string ToString() { return DateText.Format(this, null, null); }
        public string ToString(string format) { return DateText.Format(this, format, null); }
        public string ToString(IFormatProvider provider) { return DateText.Format(this, null, provider); }
        public string ToString(string format, IFormatProvider provider) { return DateText.Format(this, format, provider); }
        public string ToShortDateString() { return ToString("d"); }
        public string ToLongDateString() { return ToString("D"); }
        public string ToShortTimeString() { return ToString("t"); }
        public string ToLongTimeString() { return ToString("T"); }
        public string[] GetDateTimeFormats(IFormatProvider provider) { DateTime me = this; return Array.ConvertAll(DateTimeFormatInfo.GetInstance(provider).GetAllDateTimePatterns(), f => me.ToString(f, provider)); }
        public string[] GetDateTimeFormats(char format) { return new string[] { ToString(format.ToString()) }; }
        public string[] GetDateTimeFormats(char format, IFormatProvider provider) { return new string[] { ToString(format.ToString(), provider) }; }
        public DateTime(int year, int month, int day, int hour, int minute, int second, Calendar calendar) : this(calendar.ToDateTime(year, month, day, hour, minute, second, 0).Ticks) { }
        public DateTime(int year, int month, int day, int hour, int minute, int second, int millisecond, Calendar calendar) : this(calendar.ToDateTime(year, month, day, hour, minute, second, millisecond).Ticks) { }
        public DateTime(int year, int month, int day, int hour, int minute, int second, int millisecond, Calendar calendar, DateTimeKind kind) : this(calendar.ToDateTime(year, month, day, hour, minute, second, millisecond).Ticks, kind) { }
        public string[] GetDateTimeFormats() { DateTime me = this; return Array.ConvertAll(DateTimeFormatInfo.CurrentInfo.GetAllDateTimePatterns(), f => me.ToString(f)); }
        static FormatException Bad() { return new FormatException("String was not recognized as a valid DateTime."); }
        public static DateTime Parse(string s) { return Parse(s, null, DateTimeStyles.None); }
        public static DateTime Parse(string s, IFormatProvider provider) { return Parse(s, provider, DateTimeStyles.None); }
        public static DateTime Parse(string s, IFormatProvider provider, DateTimeStyles styles) { if (s == null) throw new ArgumentNullException("s"); DateTime r; TimeSpan o; if (!DateText.Guess(s, DateTimeFormatInfo.GetInstance(provider), styles, out r, out o)) throw Bad(); return r; }
        public static bool TryParse(string s, out DateTime result) { return TryParse(s, null, DateTimeStyles.None, out result); }
        public static bool TryParse(string s, IFormatProvider provider, DateTimeStyles styles, out DateTime result) { TimeSpan o; result = MinValue; return s != null && DateText.Guess(s, DateTimeFormatInfo.GetInstance(provider), styles, out result, out o); }
        public static DateTime ParseExact(string s, string format, IFormatProvider provider) { return ParseExact(s, format, provider, DateTimeStyles.None); }
        public static DateTime ParseExact(string s, string format, IFormatProvider provider, DateTimeStyles style) { if (s == null) throw new ArgumentNullException("s"); if (format == null) throw new ArgumentNullException("format"); DateTime r; if (!TryParseExact(s, format, provider, style, out r)) throw Bad(); return r; }
        public static DateTime ParseExact(string s, string[] formats, IFormatProvider provider, DateTimeStyles style) { DateTime r; if (!TryParseExact(s, formats, provider, style, out r)) throw Bad(); return r; }
        public static bool TryParseExact(string s, string format, IFormatProvider provider, DateTimeStyles style, out DateTime result) { TimeSpan o; result = MinValue; return s != null && format != null && DateText.Exact(s, format, DateTimeFormatInfo.GetInstance(provider), style, out result, out o); }
        public static bool TryParseExact(string s, string[] formats, IFormatProvider provider, DateTimeStyles style, out DateTime result) { result = MinValue; foreach (string f in formats) if (TryParseExact(s, f, provider, style, out result)) return true; return false; }
        void ISerializable.GetObjectData(SerializationInfo info, StreamingContext context) { info.AddValue("ticks", Ticks); }
        public TypeCode GetTypeCode() { return TypeCode.DateTime; }
        static Exception No(string to) { return new InvalidCastException("Invalid cast from 'DateTime' to '" + to + "'."); }
        bool IConvertible.ToBoolean(IFormatProvider p) { throw No("Boolean"); }
        char IConvertible.ToChar(IFormatProvider p) { throw No("Char"); }
        sbyte IConvertible.ToSByte(IFormatProvider p) { throw No("SByte"); }
        byte IConvertible.ToByte(IFormatProvider p) { throw No("Byte"); }
        short IConvertible.ToInt16(IFormatProvider p) { throw No("Int16"); }
        ushort IConvertible.ToUInt16(IFormatProvider p) { throw No("UInt16"); }
        int IConvertible.ToInt32(IFormatProvider p) { throw No("Int32"); }
        uint IConvertible.ToUInt32(IFormatProvider p) { throw No("UInt32"); }
        long IConvertible.ToInt64(IFormatProvider p) { throw No("Int64"); }
        ulong IConvertible.ToUInt64(IFormatProvider p) { throw No("UInt64"); }
        float IConvertible.ToSingle(IFormatProvider p) { throw No("Single"); }
        double IConvertible.ToDouble(IFormatProvider p) { throw No("Double"); }
        decimal IConvertible.ToDecimal(IFormatProvider p) { throw No("Decimal"); }
        DateTime IConvertible.ToDateTime(IFormatProvider p) { return this; }
        object IConvertible.ToType(Type type, IFormatProvider p) { return Convert.Through(this, type, p); }
    }

    static class DateText {
        internal static string Pad(int v, int n) { return v.ToString().PadLeft(n, '0'); }
        internal static int Run(string f, int i) { int j = i; while (j < f.Length && f[j] == f[i]) j++; return j - i; }
        /// 따옴표 안을 b에 붙이고 지나간 글자 수를 준다
        internal static int Quoted(string f, int i, StringBuilder b) {
            char q = f[i];
            int j = i + 1;
            for (;; j++) {
                if (j >= f.Length) throw new FormatException("Cannot find a matching quote character for the character '" + q + "'.");
                if (f[j] == q) break;
                if (f[j] == '\\') { if (++j >= f.Length) throw new FormatException("Input string was not in a correct format."); }
                b.Append(f[j]);
            }
            return j + 1 - i;
        }
        internal static string Expand(char c, DateTimeFormatInfo d) {
            switch (c) {
                case 'd': return d.ShortDatePattern;
                case 'D': return d.LongDatePattern;
                case 'f': return d.LongDatePattern + " " + d.ShortTimePattern;
                case 'F': case 'U': return d.FullDateTimePattern;
                case 'g': return d.ShortDatePattern + " " + d.ShortTimePattern;
                case 'G': return d.ShortDatePattern + " " + d.LongTimePattern;
                case 'm': case 'M': return d.MonthDayPattern;
                case 'o': case 'O': return "yyyy'-'MM'-'dd'T'HH':'mm':'ss.fffffffK";
                case 'r': case 'R': return d.RFC1123Pattern;
                case 's': return d.SortableDateTimePattern;
                case 't': return d.ShortTimePattern;
                case 'T': return d.LongTimePattern;
                case 'u': return d.UniversalSortableDateTimePattern;
                case 'y': case 'Y': return d.YearMonthPattern;
            }
            throw new FormatException("Input string was not in a correct format.");
        }
        internal static string Format(DateTime t, string f, IFormatProvider p) { return Format(t, f, p, null); }
        internal static string Format(DateTime t, string f, IFormatProvider p, TimeSpan? off) {
            DateTimeFormatInfo d = DateTimeFormatInfo.GetInstance(p);
            if (string.IsNullOrEmpty(f)) f = off == null ? "G" : d.ShortDatePattern + " " + d.LongTimePattern + " zzz";
            if (f.Length == 1) {
                char c = f[0];
                if (off != null && (c == 'r' || c == 'R' || c == 'u')) { t = t - off.Value; off = TimeSpan.Zero; }
                if (off != null && c == 'U') throw new FormatException("Input string was not in a correct format.");
                if (c == 'U') t = t.ToUniversalTime();
                if ("oOrRsu".IndexOf(c) >= 0) d = DateTimeFormatInfo.InvariantInfo;
                f = Expand(c, d);
            }
            return Custom(t, f, d, off);
        }
        static string Zone(TimeSpan o, int n) { string s = o < TimeSpan.Zero ? "-" : "+"; o = o.Duration(); int h = o.Days * 24 + o.Hours; return n == 1 ? s + h : n == 2 ? s + Pad(h, 2) : s + Pad(h, 2) + ":" + Pad(o.Minutes, 2); }
        static string Custom(DateTime t, string f, DateTimeFormatInfo d, TimeSpan? off) {
            StringBuilder b = new StringBuilder();
            for (int i = 0; i < f.Length;) {
                char c = f[i];
                int n = Run(f, i);
                switch (c) {
                    case 'g': b.Append("A.D."); break;
                    case 'h': { int h = t.Hour % 12; b.Append(Pad(h == 0 ? 12 : h, Math.Min(n, 2))); break; }
                    case 'H': b.Append(Pad(t.Hour, Math.Min(n, 2))); break;
                    case 'm': b.Append(Pad(t.Minute, Math.Min(n, 2))); break;
                    case 's': b.Append(Pad(t.Second, Math.Min(n, 2))); break;
                    case 'f': case 'F': {
                        if (n > 7) throw new FormatException("Input string was not in a correct format.");
                        string s = Pad((int)(t.Ticks % TimeSpan.TicksPerSecond), 7).Substring(0, n);
                        if (c == 'F') { s = s.TrimEnd('0'); if (s.Length == 0 && b.Length > 0 && b[b.Length - 1] == '.') b.Length--; }
                        b.Append(s);
                        break;
                    }
                    case 't': { string s = t.Hour < 12 ? d.AMDesignator : d.PMDesignator; b.Append(n == 1 && s.Length > 1 ? s.Substring(0, 1) : s); break; }
                    case 'd': b.Append(n <= 2 ? Pad(t.Day, n) : n == 3 ? d.AbbreviatedDayNames[(int)t.DayOfWeek] : d.DayNames[(int)t.DayOfWeek]); break;
                    case 'M': b.Append(n <= 2 ? Pad(t.Month, n) : n == 3 ? d.AbbreviatedMonthNames[t.Month - 1] : (Genitive(f) ? d.MonthGenitiveNames : d.MonthNames)[t.Month - 1]); break;
                    case 'y': b.Append(n <= 2 ? Pad(t.Year % 100, n) : Pad(t.Year, n)); break;
                    case 'z': b.Append(Zone(off ?? (t.Kind == DateTimeKind.Utc ? TimeSpan.Zero : new TimeSpan(TimeZoneInfo.Offset)), n)); break;
                    case 'K': n = 1; if (off != null) b.Append(Zone(off.Value, 3)); else if (t.Kind == DateTimeKind.Utc) b.Append('Z'); else if (t.Kind == DateTimeKind.Local) b.Append(Zone(new TimeSpan(TimeZoneInfo.Offset), 3)); break;
                    case ':': b.Append(d.TimeSeparator); n = 1; break;
                    case '/': b.Append(d.DateSeparator); n = 1; break;
                    case '\'': case '"': n = Quoted(f, i, b); break;
                    case '%': if (i + 1 >= f.Length || f[i + 1] == '%') throw new FormatException("Input string was not in a correct format."); n = 1; break;
                    case '\\': if (i + 1 >= f.Length) throw new FormatException("Input string was not in a correct format."); b.Append(f[i + 1]); n = 2; break;
                    default: b.Append(c); n = 1; break;
                }
                i += n;
            }
            return b.ToString();
        }

        // ---- 읽기 ----

        /// 러시아어처럼 날과 함께 쓰는 달 이름이 따로 있는 말이 있다. 모양에 날(d 하나나 둘)이 있으면 그 이름을 쓴다
        static bool Genitive(string f) {
            for (int i = 0; i < f.Length; i++) {
                if (f[i] == '\\') { i++; continue; }
                if (f[i] == '\'' || f[i] == '"') { int e = f.IndexOf(f[i], i + 1); if (e < 0) return false; i = e; continue; }
                if (f[i] == 'd') { int n = Run(f, i); if (n <= 2) return true; i += n - 1; }
            }
            return false;
        }
        class Parts {
            public int y = -1, mo = -1, d = -1, h = -1, mi = -1, s = -1, wd = -1, pm = -1;
            public long f;
            public bool zoned; public TimeSpan off; public bool z;
        }
        static bool Finish(Parts p, DateTimeStyles st, DateTimeFormatInfo info, out DateTime r, out TimeSpan off) {
            r = DateTime.MinValue;
            off = p.off;
            if (p.pm >= 0) { if (p.h > 12 || p.h < 0) return false; if (p.h == 12) p.h = 0; if (p.pm == 1) p.h += 12; }
            if (p.h > 23 || p.mi > 59 || p.s > 59) return false;
            if (p.y < 0 && p.mo < 0 && p.d < 0) { if ((st & DateTimeStyles.NoCurrentDateDefault) != 0) p.y = p.mo = p.d = 1; else { DateTime n = DateTime.Now; p.y = n.Year; p.mo = n.Month; p.d = n.Day; } }
            if (p.y < 0) p.y = DateTime.Now.Year;
            if (p.mo < 0) p.mo = 1;
            if (p.d < 0) p.d = 1;
            if (p.y < 1 || p.y > 9999 || p.mo < 1 || p.mo > 12 || p.d < 1 || p.d > DateTime.DaysInMonth(p.y, p.mo)) return false;
            r = new DateTime(p.y, p.mo, p.d, Math.Max(p.h, 0), Math.Max(p.mi, 0), Math.Max(p.s, 0)).AddTicks(p.f);
            if (p.wd >= 0 && (int)r.DayOfWeek != p.wd) return false;
            if (p.zoned) {
                if (p.z && (st & DateTimeStyles.RoundtripKind) != 0) r = DateTime.SpecifyKind(r, DateTimeKind.Utc);
                else { r = DateTime.SpecifyKind(r - p.off, DateTimeKind.Utc); if ((st & DateTimeStyles.AdjustToUniversal) == 0) r = r.ToLocalTime(); }
            }
            else if ((st & DateTimeStyles.AssumeUniversal) != 0) { r = DateTime.SpecifyKind(r, DateTimeKind.Utc); if ((st & DateTimeStyles.AdjustToUniversal) == 0) r = r.ToLocalTime(); }
            else if ((st & DateTimeStyles.AssumeLocal) != 0) { r = DateTime.SpecifyKind(r, DateTimeKind.Local); if ((st & DateTimeStyles.AdjustToUniversal) != 0) r = r.ToUniversalTime(); }
            return true;
        }
        static bool Digits(string s, ref int i, int min, int max, out int v) { int k = 0; v = 0; while (k < max && i < s.Length && s[i] >= '0' && s[i] <= '9') { v = v * 10 + s[i++] - '0'; k++; } return k >= min; }
        static int Name(string s, ref int i, params string[][] lists) {
            int best = -1, len = 0;
            foreach (string[] l in lists) for (int k = 0; k < l.Length; k++) if (l[k] != null && l[k].Length > len && string.Compare(s, i, l[k], 0, l[k].Length, StringComparison.OrdinalIgnoreCase) == 0) { best = k; len = l[k].Length; }
            i += len;
            return best;
        }
        static bool ZoneOf(string s, ref int i, Parts p) {
            if (i < s.Length && (s[i] == 'Z' || s[i] == 'z')) { i++; p.zoned = p.z = true; p.off = TimeSpan.Zero; return true; }
            if (i >= s.Length || s[i] != '+' && s[i] != '-') return false;
            bool neg = s[i++] == '-';
            int h, m = 0;
            if (!Digits(s, ref i, 1, 2, out h)) return false;
            if (i < s.Length && s[i] == ':') i++;
            if (i < s.Length && char.IsDigit(s[i]) && !Digits(s, ref i, 2, 2, out m)) return false;
            if (h > 14 || m > 59) return false;
            p.zoned = true;
            p.off = new TimeSpan(h, m, 0);
            if (neg) p.off = -p.off;
            return true;
        }
        internal static bool Exact(string s, string f, DateTimeFormatInfo d, DateTimeStyles st, out DateTime r, out TimeSpan off) {
            r = DateTime.MinValue;
            off = TimeSpan.Zero;
            bool utc = false;
            if (f.Length == 0) return false;
            if (f.Length == 1) { char c = f[0]; if (c == 'o' || c == 'O') st |= DateTimeStyles.RoundtripKind; if (c == 'u' || c == 'U') utc = true; if ("oOrRsu".IndexOf(c) >= 0) d = DateTimeFormatInfo.InvariantInfo; f = Expand(c, d); }
            Parts p = new Parts();
            int i = 0;
            if ((st & DateTimeStyles.AllowLeadingWhite) != 0) while (i < s.Length && char.IsWhiteSpace(s[i])) i++;
            int e = s.Length;
            if ((st & DateTimeStyles.AllowTrailingWhite) != 0) while (e > i && char.IsWhiteSpace(s[e - 1])) e--;
            s = s.Substring(0, e);
            for (int k = 0; k < f.Length;) {
                char c = f[k];
                int n = Run(f, k), v;
                switch (c) {
                    case 'y':
                        if (!Digits(s, ref i, n <= 2 ? n : n, n <= 2 ? 2 : Math.Max(n, 4), out v)) return false;
                        p.y = n <= 2 ? v > 29 ? 1900 + v : 2000 + v : v;
                        break;
                    case 'M': if (n <= 2) { if (!Digits(s, ref i, n, 2, out p.mo)) return false; } else { v = Name(s, ref i, n == 3 ? d.AbbreviatedMonthNames : d.MonthNames, n == 3 ? d.AbbreviatedMonthGenitiveNames : d.MonthGenitiveNames); if (v < 0) return false; p.mo = v + 1; } break;
                    case 'd': if (n <= 2) { if (!Digits(s, ref i, n, 2, out p.d)) return false; } else { p.wd = Name(s, ref i, n == 3 ? d.AbbreviatedDayNames : d.DayNames); if (p.wd < 0) return false; } break;
                    case 'h': case 'H': if (!Digits(s, ref i, Math.Min(n, 2), 2, out p.h)) return false; if (c == 'h' && p.h > 12) return false; break;
                    case 'm': if (!Digits(s, ref i, Math.Min(n, 2), 2, out p.mi)) return false; break;
                    case 's': if (!Digits(s, ref i, Math.Min(n, 2), 2, out p.s)) return false; break;
                    case 'f': case 'F': { int from = i; if (!Digits(s, ref i, c == 'f' ? n : 0, n, out v)) return false; long x = v; for (int j = i - from; j < 7; j++) x *= 10; p.f = x; break; }
                    case 't': v = Name(s, ref i, new string[] { d.AMDesignator, d.PMDesignator }); if (v < 0 && i < s.Length) { char a = char.ToUpperInvariant(s[i]); v = a == 'A' ? 0 : a == 'P' ? 1 : -1; if (v >= 0) i++; } if (v < 0) return false; p.pm = v; break;
                    case 'z': if (!ZoneOf(s, ref i, p)) return false; break;
                    case 'K': n = 1; ZoneOf(s, ref i, p); break;
                    case ':': n = 1; if (string.CompareOrdinal(s, i, d.TimeSeparator, 0, d.TimeSeparator.Length) != 0) return false; i += d.TimeSeparator.Length; break;
                    case '/': n = 1; if (string.CompareOrdinal(s, i, d.DateSeparator, 0, d.DateSeparator.Length) != 0) return false; i += d.DateSeparator.Length; break;
                    case '\'': case '"': { StringBuilder b = new StringBuilder(); n = Quoted(f, k, b); if (string.CompareOrdinal(s, i, b.ToString(), 0, b.Length) != 0) return false; i += b.Length; break; }
                    case '%': n = 1; break;
                    case '\\': if (k + 1 >= f.Length || i >= s.Length || s[i++] != f[k + 1]) return false; n = 2; break;
                    default:
                        n = 1;
                        if (c == ' ' && (st & DateTimeStyles.AllowInnerWhite) != 0) { while (i < s.Length && s[i] == ' ') i++; break; }
                        // 소수점 뒤가 모두 F이고 숫자가 없으면 점도 없어도 된다
                        if (c == '.' && k + 1 < f.Length && f[k + 1] == 'F' && (i >= s.Length || s[i] != '.')) { n = 1 + Run(f, k + 1); break; }
                        if (i >= s.Length || s[i++] != c) return false;
                        break;
                }
                k += n;
            }
            if (i != s.Length) return false;
            if (utc) st |= DateTimeStyles.None;
            return Finish(p, st, d, out r, out off);
        }
        /// 모양을 모르는 날짜 글자. 숫자와 이름을 차례로 모은 뒤 자리로 뜻을 정한다
        internal static bool Guess(string s, DateTimeFormatInfo d, DateTimeStyles st, out DateTime r, out TimeSpan off) {
            r = DateTime.MinValue;
            off = TimeSpan.Zero;
            Parts p = new Parts();
            int i = 0, n = 0, named = -1;
            int[] num = new int[3], len = new int[3];
            char sep = '\0';
            bool marked = false;
            while (i < s.Length) {
                char c = s[i];
                if (char.IsWhiteSpace(c) || c == ',') { i++; continue; }
                if (char.IsDigit(c)) {
                    int from = i, v;
                    if (!Digits(s, ref i, 1, 9, out v)) return false;
                    if (i < s.Length && s[i] == ':' && p.h < 0) {
                        p.h = v; i++;
                        if (!Digits(s, ref i, 1, 2, out p.mi)) return false;
                        if (i < s.Length && s[i] == ':') {
                            i++;
                            if (!Digits(s, ref i, 1, 2, out p.s)) return false;
                            if (i < s.Length && s[i] == '.') { i++; int a = i; long f = 0; while (i < s.Length && char.IsDigit(s[i])) { if (i - a < 7) f = f * 10 + s[i] - '0'; i++; } if (i == a) return false; for (int k = i - a; k < 7; k++) f *= 10; p.f = f; }
                        }
                        // 시간 바로 뒤의 +09:00이나 Z
                        int z = i;
                        while (z < s.Length && s[z] == ' ') z++;
                        if (z < s.Length && (s[z] == '+' || s[z] == '-' || s[z] == 'Z' && z == i)) { i = z; if (!ZoneOf(s, ref i, p)) return false; }
                        continue;
                    }
                    if (i < s.Length) {
                        int unit = "\ub144\uc6d4\uc77c\u5e74\u6708\u65e5".IndexOf(s[i]);   // 년 월 일 年 月 日
                        if (unit >= 0) { i++; marked = true; if (unit % 3 == 0) p.y = v; else if (unit % 3 == 1) p.mo = v; else p.d = v; continue; }
                    }
                    // "3 PM"
                    int j = i;
                    while (j < s.Length && s[j] == ' ') j++;
                    if (p.h < 0 && n >= 2 | named >= 0 | n == 0 && j + 1 < s.Length && (string.Compare(s, j, "AM", 0, 2, StringComparison.OrdinalIgnoreCase) == 0 || string.Compare(s, j, "PM", 0, 2, StringComparison.OrdinalIgnoreCase) == 0)) { p.h = v; continue; }
                    if (n == 3) return false;
                    len[n] = i - from;
                    num[n++] = v;
                    if (i < s.Length && (s[i] == '/' || s[i] == '-' || s[i] == '.')) { if (sep != '\0' && sep != s[i]) return false; sep = s[i++]; }
                    continue;
                }
                if (char.IsLetter(c)) {
                    if (c == 'T' && i + 1 < s.Length && char.IsDigit(s[i + 1]) && n == 3) { i++; continue; }
                    if (c == 'Z' && i == s.Length - 1 && p.h >= 0) { ZoneOf(s, ref i, p); continue; }
                    if (string.Compare(s, i, "GMT", 0, 3, StringComparison.OrdinalIgnoreCase) == 0) { i += 3; p.zoned = p.z = true; continue; }
                    int v = Name(s, ref i, new string[] { d.AMDesignator, d.PMDesignator }, new string[] { "AM", "PM" });
                    if (v >= 0) { p.pm = v; continue; }
                    v = Name(s, ref i, d.MonthNames, d.AbbreviatedMonthNames, d.MonthGenitiveNames, d.AbbreviatedMonthGenitiveNames);
                    if (v >= 0) { if (named >= 0) return false; named = n; p.mo = v + 1; if (i < s.Length && (s[i] == '-' || s[i] == '.')) i++; continue; }
                    v = Name(s, ref i, d.DayNames, d.AbbreviatedDayNames);
                    if (v >= 0) { p.wd = v; continue; }
                    return false;
                }
                if (c == '-' && named >= 0) { i++; continue; }
                return false;
            }
            // 숫자 셋의 차례는 그 나라의 짧은 날짜 모양을 따른다
            string order = d.ShortDatePattern;
            bool dayFirst = order.IndexOf('d') < order.IndexOf('M');
            if (marked) { if (n > 0) return false; }
            else if (named >= 0) {
                if (n == 0) return false;
                if (n == 1) { if (len[0] > 2 || num[0] > 31) p.y = num[0]; else p.d = num[0]; }
                else if (n == 2) { bool first = len[0] > 2; p.y = first ? num[0] : Year(num[1], len[1]); p.d = first ? num[1] : num[0]; }
                else return false;
            }
            else if (n == 3) {
                if (len[0] > 2) { p.y = num[0]; p.mo = num[1]; p.d = num[2]; }
                else if (order.IndexOf('y') < order.IndexOf('M') && len[2] <= 2) { p.y = Year(num[0], len[0]); p.mo = num[1]; p.d = num[2]; }
                else { p.mo = num[dayFirst ? 1 : 0]; p.d = num[dayFirst ? 0 : 1]; p.y = Year(num[2], len[2]); }
            }
            else if (n == 2) { if (len[0] > 2) { p.y = num[0]; p.mo = num[1]; } else if (len[1] > 2) { p.mo = num[0]; p.y = num[1]; } else { p.mo = num[dayFirst ? 1 : 0]; p.d = num[dayFirst ? 0 : 1]; } }
            else if (n == 1 || p.h < 0) return false;
            return Finish(p, st, d, out r, out off);
        }
        static int Year(int v, int n) { return n > 2 ? v : v > 29 ? 1900 + v : 2000 + v; }
        internal static bool HasZone(string s) { int i = s.LastIndexOf(':'); s = s.TrimEnd(); return s.EndsWith("Z", StringComparison.Ordinal) || s.EndsWith("GMT", StringComparison.Ordinal) || i > 3 && (s.LastIndexOf('+') > 5 || s.LastIndexOf('-') > 9); }
    }

    [Serializable, StructLayout(LayoutKind.Auto)] public struct DateTimeOffset : IComparable, IFormattable, IComparable<DateTimeOffset>, IEquatable<DateTimeOffset> {
        public static DateTimeOffset ParseExact(string s, string[] formats, IFormatProvider p, DateTimeStyles st) { DateTimeOffset r; if (!TryParseExact(s, formats, p, st, out r)) throw new FormatException("String was not recognized as a valid DateTime."); return r; } public static bool TryParseExact(string s, string[] formats, IFormatProvider p, DateTimeStyles st, out DateTimeOffset r) { r = MinValue; if (s == null || formats == null) return false; foreach (string f in formats) if (TryParseExact(s, f, p, st, out r)) return true; return false; }

        // UTC 시각과 분 단위 차이
        DateTime _u; short _o;
        public static readonly DateTimeOffset MinValue = new DateTimeOffset(0, TimeSpan.Zero), MaxValue = new DateTimeOffset(DateTime.MaxValue.Ticks, TimeSpan.Zero);
        public DateTimeOffset(long ticks, TimeSpan offset) : this(new DateTime(ticks), offset) { }
        public DateTimeOffset(DateTime dateTime) : this(dateTime, dateTime.Kind == DateTimeKind.Utc ? TimeSpan.Zero : new TimeSpan(TimeZoneInfo.Offset)) { }
        public DateTimeOffset(DateTime dateTime, TimeSpan offset) {
            if (offset.Ticks % TimeSpan.TicksPerMinute != 0) throw new ArgumentException("Offset must be specified in whole minutes.", "offset");
            if (offset.TotalHours < -14 || offset.TotalHours > 14) throw new ArgumentOutOfRangeException("offset", "Offset must be within plus or minus 14 hours.");
            if (dateTime.Kind == DateTimeKind.Utc && offset != TimeSpan.Zero) throw new ArgumentException("The UTC Offset for Utc DateTime instances must be 0.", "offset");
            if (dateTime.Kind == DateTimeKind.Local && offset.Ticks != TimeZoneInfo.Offset) throw new ArgumentException("The UTC Offset of the local dateTime parameter does not match the offset argument.", "offset");
            _o = (short)(offset.Ticks / TimeSpan.TicksPerMinute);
            long t = dateTime.Ticks - offset.Ticks;
            if (t < 0 || t > DateTime.MaxValue.Ticks) throw new ArgumentOutOfRangeException("offset", "The UTC time represented when the offset is applied must be between year 0 and 10,000.");
            _u = new DateTime(t);
        }
        public DateTimeOffset(int year, int month, int day, int hour, int minute, int second, TimeSpan offset) : this(new DateTime(year, month, day, hour, minute, second), offset) { }
        public DateTimeOffset(int year, int month, int day, int hour, int minute, int second, int millisecond, TimeSpan offset) : this(new DateTime(year, month, day, hour, minute, second, millisecond), offset) { }
        public static DateTimeOffset Now { get { return new DateTimeOffset(DateTime.Now); } }
        public static DateTimeOffset UtcNow { get { return new DateTimeOffset(DateTime.UtcNow); } }
        public TimeSpan Offset { get { return new TimeSpan(_o * TimeSpan.TicksPerMinute); } }
        public DateTime DateTime { get { return new DateTime(_u.Ticks + Offset.Ticks); } }
        public DateTime UtcDateTime { get { return DateTime.SpecifyKind(_u, DateTimeKind.Utc); } }
        public DateTime LocalDateTime { get { return UtcDateTime.ToLocalTime(); } }
        public DateTime Date { get { return DateTime.Date; } }
        public TimeSpan TimeOfDay { get { return DateTime.TimeOfDay; } }
        public long Ticks { get { return DateTime.Ticks; } }
        public long UtcTicks { get { return _u.Ticks; } }
        public int Year { get { return DateTime.Year; } }
        public int Month { get { return DateTime.Month; } }
        public int Day { get { return DateTime.Day; } }
        public int DayOfYear { get { return DateTime.DayOfYear; } }
        public DayOfWeek DayOfWeek { get { return DateTime.DayOfWeek; } }
        public int Hour { get { return DateTime.Hour; } }
        public int Minute { get { return DateTime.Minute; } }
        public int Second { get { return DateTime.Second; } }
        public int Millisecond { get { return DateTime.Millisecond; } }
        public DateTimeOffset ToOffset(TimeSpan offset) { return new DateTimeOffset(_u.Ticks + offset.Ticks, offset); }
        public DateTimeOffset ToUniversalTime() { return ToOffset(TimeSpan.Zero); }
        public DateTimeOffset ToLocalTime() { return ToOffset(new TimeSpan(TimeZoneInfo.Offset)); }
        public DateTimeOffset Add(TimeSpan t) { return new DateTimeOffset(DateTime.Add(t), Offset); }
        public DateTimeOffset AddDays(double v) { return new DateTimeOffset(DateTime.AddDays(v), Offset); }
        public DateTimeOffset AddHours(double v) { return new DateTimeOffset(DateTime.AddHours(v), Offset); }
        public DateTimeOffset AddMinutes(double v) { return new DateTimeOffset(DateTime.AddMinutes(v), Offset); }
        public DateTimeOffset AddSeconds(double v) { return new DateTimeOffset(DateTime.AddSeconds(v), Offset); }
        public DateTimeOffset AddMilliseconds(double v) { return new DateTimeOffset(DateTime.AddMilliseconds(v), Offset); }
        public DateTimeOffset AddTicks(long v) { return new DateTimeOffset(DateTime.AddTicks(v), Offset); }
        public DateTimeOffset AddMonths(int v) { return new DateTimeOffset(DateTime.AddMonths(v), Offset); }
        public DateTimeOffset AddYears(int v) { return new DateTimeOffset(DateTime.AddYears(v), Offset); }
        public TimeSpan Subtract(DateTimeOffset v) { return _u - v._u; }
        public DateTimeOffset Subtract(TimeSpan v) { return Add(-v); }
        public long ToUnixTimeSeconds() { return _u.Ticks / TimeSpan.TicksPerSecond - 62135596800; }
        public long ToUnixTimeMilliseconds() { return _u.Ticks / TimeSpan.TicksPerMillisecond - 62135596800000; }
        public static DateTimeOffset FromUnixTimeSeconds(long v) { return new DateTimeOffset((v + 62135596800) * TimeSpan.TicksPerSecond, TimeSpan.Zero); }
        public static DateTimeOffset FromUnixTimeMilliseconds(long v) { return new DateTimeOffset((v + 62135596800000) * TimeSpan.TicksPerMillisecond, TimeSpan.Zero); }
        public long ToFileTime() { return UtcDateTime.ToFileTimeUtc(); }
        public static DateTimeOffset FromFileTime(long t) { return new DateTimeOffset(DateTime.FromFileTime(t)); }
        public static implicit operator DateTimeOffset(DateTime d) { return new DateTimeOffset(d); }
        public static DateTimeOffset operator +(DateTimeOffset a, TimeSpan b) { return a.Add(b); }
        public static DateTimeOffset operator -(DateTimeOffset a, TimeSpan b) { return a.Add(-b); }
        public static TimeSpan operator -(DateTimeOffset a, DateTimeOffset b) { return a._u - b._u; }
        public static bool operator ==(DateTimeOffset a, DateTimeOffset b) { return a._u == b._u; }
        public static bool operator !=(DateTimeOffset a, DateTimeOffset b) { return a._u != b._u; }
        public static bool operator <(DateTimeOffset a, DateTimeOffset b) { return a._u < b._u; }
        public static bool operator <=(DateTimeOffset a, DateTimeOffset b) { return a._u <= b._u; }
        public static bool operator >(DateTimeOffset a, DateTimeOffset b) { return a._u > b._u; }
        public static bool operator >=(DateTimeOffset a, DateTimeOffset b) { return a._u >= b._u; }
        public static int Compare(DateTimeOffset a, DateTimeOffset b) { return a._u.CompareTo(b._u); }
        int IComparable.CompareTo(object o) { if (o == null) return 1; if (!(o is DateTimeOffset)) throw new ArgumentException("Object must be of type DateTimeOffset."); return _u.CompareTo(((DateTimeOffset)o)._u); }
        public int CompareTo(DateTimeOffset o) { return _u.CompareTo(o._u); }
        public override bool Equals(object o) { return o is DateTimeOffset && ((DateTimeOffset)o)._u == _u; }
        public bool Equals(DateTimeOffset o) { return o._u == _u; }
        public bool EqualsExact(DateTimeOffset o) { return o._u == _u && o._o == _o; }
        public override int GetHashCode() { return _u.GetHashCode(); }
        public override string ToString() { return DateText.Format(DateTime, null, null, Offset); }
        public string ToString(string format) { return DateText.Format(DateTime, format, null, Offset); }
        public string ToString(IFormatProvider p) { return DateText.Format(DateTime, null, p, Offset); }
        public string ToString(string format, IFormatProvider p) { return DateText.Format(DateTime, format, p, Offset); }
        static bool Make(bool ok, DateTime d, TimeSpan o, bool zoned, DateTimeStyles st, out DateTimeOffset r) {
            r = MinValue;
            if (!ok) return false;
            if (zoned) r = new DateTimeOffset(d.ToUniversalTime()).ToOffset(o);
            else r = (st & DateTimeStyles.AssumeUniversal) != 0 ? new DateTimeOffset(d.Ticks, TimeSpan.Zero) : new DateTimeOffset(d);
            if ((st & DateTimeStyles.AdjustToUniversal) != 0) r = r.ToUniversalTime();
            return true;
        }
        static bool Try(string s, IFormatProvider p, DateTimeStyles st, out DateTimeOffset r) { DateTime d; TimeSpan o; bool ok = DateText.Guess(s, DateTimeFormatInfo.GetInstance(p), DateTimeStyles.AdjustToUniversal, out d, out o); return Make(ok, d, o, d.Kind == DateTimeKind.Utc, st, out r); }
        public static DateTimeOffset Parse(string s) { return Parse(s, null, DateTimeStyles.None); }
        public static DateTimeOffset Parse(string s, IFormatProvider p) { return Parse(s, p, DateTimeStyles.None); }
        public static DateTimeOffset Parse(string s, IFormatProvider p, DateTimeStyles st) { if (s == null) throw new ArgumentNullException("input"); DateTimeOffset r; if (!Try(s, p, st, out r)) throw new FormatException("String was not recognized as a valid DateTime."); return r; }
        public static bool TryParse(string s, out DateTimeOffset r) { r = MinValue; return s != null && Try(s, null, DateTimeStyles.None, out r); }
        public static bool TryParse(string s, IFormatProvider p, DateTimeStyles st, out DateTimeOffset r) { r = MinValue; return s != null && Try(s, p, st, out r); }
        public static DateTimeOffset ParseExact(string s, string f, IFormatProvider p) { return ParseExact(s, f, p, DateTimeStyles.None); }
        public static DateTimeOffset ParseExact(string s, string f, IFormatProvider p, DateTimeStyles st) { DateTimeOffset r; if (!TryParseExact(s, f, p, st, out r)) throw new FormatException("String was not recognized as a valid DateTime."); return r; }
        public static bool TryParseExact(string s, string f, IFormatProvider p, DateTimeStyles st, out DateTimeOffset r) { DateTime d; TimeSpan o; r = MinValue; if (s == null || f == null) return false; bool ok = DateText.Exact(s, f, DateTimeFormatInfo.GetInstance(p), st & DateTimeStyles.AllowWhiteSpaces | DateTimeStyles.AdjustToUniversal, out d, out o); return Make(ok, d, o, d.Kind == DateTimeKind.Utc, st, out r); }
    }

    /// 가짜 PC의 시간대 하나와 UTC. 여름 시간은 없다
    [Serializable] public sealed class TimeZoneInfo : IEquatable<TimeZoneInfo> {
        [Serializable] public struct TransitionTime : IEquatable<TransitionTime> { DateTime _t; int _m, _w, _d; DayOfWeek _k; bool _f; public DateTime TimeOfDay { get { return _t; } } public int Month { get { return _m; } } public int Week { get { return _w; } } public int Day { get { return _d; } } public DayOfWeek DayOfWeek { get { return _k; } } public bool IsFixedDateRule { get { return _f; } } public static TransitionTime CreateFixedDateRule(DateTime timeOfDay, int month, int day) { return new TransitionTime { _t = timeOfDay, _m = month, _d = day, _w = 1, _f = true }; } public static TransitionTime CreateFloatingDateRule(DateTime timeOfDay, int month, int week, DayOfWeek dayOfWeek) { return new TransitionTime { _t = timeOfDay, _m = month, _w = week, _k = dayOfWeek, _d = 1 }; } internal DateTime At(int y) { if (_f) return new DateTime(y, _m, Math.Min(_d, DateTime.DaysInMonth(y, _m))) + _t.TimeOfDay; DateTime a = new DateTime(y, _m, 1); a = a.AddDays(((int)_k - (int)a.DayOfWeek + 7) % 7 + 7 * (_w - 1)); if (a.Month != _m) a = a.AddDays(-7); return a + _t.TimeOfDay; } public bool Equals(TransitionTime o) { return _t == o._t && _m == o._m && _w == o._w && _d == o._d && _k == o._k && _f == o._f; } public override bool Equals(object obj) { return obj is TransitionTime && Equals((TransitionTime)obj); } public override int GetHashCode() { return _m ^ _w << 8; } public static bool operator ==(TransitionTime a, TransitionTime b) { return a.Equals(b); } public static bool operator !=(TransitionTime a, TransitionTime b) { return !a.Equals(b); } }
        [Serializable] public sealed class AdjustmentRule : IEquatable<AdjustmentRule> { AdjustmentRule() { } public DateTime DateStart { get; private set; } public DateTime DateEnd { get; private set; } public TimeSpan DaylightDelta { get; private set; } public TransitionTime DaylightTransitionStart { get; private set; } public TransitionTime DaylightTransitionEnd { get; private set; } public static AdjustmentRule CreateAdjustmentRule(DateTime dateStart, DateTime dateEnd, TimeSpan daylightDelta, TransitionTime daylightTransitionStart, TransitionTime daylightTransitionEnd) { if (dateStart > dateEnd) throw new ArgumentException("The DateStart property must come before the DateEnd property.", "dateStart"); return new AdjustmentRule { DateStart = dateStart, DateEnd = dateEnd, DaylightDelta = daylightDelta, DaylightTransitionStart = daylightTransitionStart, DaylightTransitionEnd = daylightTransitionEnd }; } public bool Equals(AdjustmentRule o) { return o != null && DateStart == o.DateStart && DateEnd == o.DateEnd && DaylightDelta == o.DaylightDelta && DaylightTransitionStart == o.DaylightTransitionStart && DaylightTransitionEnd == o.DaylightTransitionEnd; } }
        AdjustmentRule[] _rules; string _long, _day; public AdjustmentRule[] GetAdjustmentRules() { return _rules == null ? new AdjustmentRule[0] : (AdjustmentRule[])_rules.Clone(); } public static TimeZoneInfo CreateCustomTimeZone(string id, TimeSpan baseUtcOffset, string displayName, string standardDisplayName, string daylightDisplayName, AdjustmentRule[] adjustmentRules) { return new TimeZoneInfo(id, standardDisplayName, baseUtcOffset) { _long = displayName, _day = daylightDisplayName, _rules = adjustmentRules }; }
        // 그 시각(이 시간대의 시계)이 서머타임이면 더할 시간
        TimeSpan Extra(DateTime t) { if (_rules != null) foreach (AdjustmentRule r in _rules) if (t.Date >= r.DateStart && t.Date <= r.DateEnd) { DateTime a = r.DaylightTransitionStart.At(t.Year), b = r.DaylightTransitionEnd.At(t.Year); if (a < b ? t >= a && t < b : t >= a || t < b) return r.DaylightDelta; } return TimeSpan.Zero; }

        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct Info { public int Bias; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Std; public long s1, s2; public int StdBias; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Day; public long d1, d2; public int DayBias; }
        [DllImport("kernel32")] static extern int GetTimeZoneInformation(out Info i);
        static TimeZoneInfo _local, _utc;
        string _id, _name; TimeSpan _off;
        TimeZoneInfo(string id, string name, TimeSpan off) { _id = id; _name = name; _off = off; }
        internal static long Offset { get { return Local._off.Ticks; } }
        public static TimeZoneInfo Utc { get { return _utc ?? (_utc = new TimeZoneInfo("UTC", "UTC", TimeSpan.Zero)); } }
        public static TimeZoneInfo Local { get { if (_local == null) { Info i; GetTimeZoneInformation(out i); _local = new TimeZoneInfo(i.Std, i.Std, new TimeSpan(-i.Bias * TimeSpan.TicksPerMinute)); } return _local; } }
        public string Id { get { return _id; } }
        public string StandardName { get { return _name; } }
        public string DaylightName { get { return _day ?? _name; } }
        public string DisplayName { get { return _long != null ? _long : this == Utc ? "(UTC) Coordinated Universal Time" : "(UTC" + (_off < TimeSpan.Zero ? "-" : "+") + _off.Duration().ToString(@"hh\:mm") + ") " + _name; } }
        public TimeSpan BaseUtcOffset { get { return _off; } }
        public bool SupportsDaylightSavingTime { get { return _rules != null && _rules.Length > 0; } }
        public TimeSpan GetUtcOffset(DateTime t) { return _rules == null ? _off : t.Kind == DateTimeKind.Utc ? _off + Extra(t + _off) : _off + Extra(t); }
        public TimeSpan GetUtcOffset(DateTimeOffset t) { return _off; }
        public bool IsDaylightSavingTime(DateTime t) { return Extra(t.Kind == DateTimeKind.Utc ? t + _off : t) != TimeSpan.Zero; }
        public bool IsInvalidTime(DateTime t) { return false; }
        public bool IsAmbiguousTime(DateTime t) { return false; }
        public static DateTime ConvertTimeToUtc(DateTime t) { return t.ToUniversalTime(); }
        public static DateTime ConvertTimeToUtc(DateTime t, TimeZoneInfo z) { return DateTime.SpecifyKind(t - z.GetUtcOffset(DateTime.SpecifyKind(t, 0)), DateTimeKind.Utc); }
        public static DateTime ConvertTimeFromUtc(DateTime t, TimeZoneInfo z) { return new DateTime(t.Ticks + z.GetUtcOffset(DateTime.SpecifyKind(t, DateTimeKind.Utc)).Ticks, z == Utc ? DateTimeKind.Utc : z == Local ? DateTimeKind.Local : DateTimeKind.Unspecified); }
        public static DateTime ConvertTime(DateTime t, TimeZoneInfo z) { return ConvertTimeFromUtc(t.ToUniversalTime(), z); }
        public static DateTime ConvertTime(DateTime t, TimeZoneInfo from, TimeZoneInfo to) { return ConvertTimeFromUtc(ConvertTimeToUtc(t, from), to); }
        public static DateTime ConvertTimeBySystemTimeZoneId(DateTime t, string id) { return ConvertTime(t, FindSystemTimeZoneById(id)); }
        public static DateTime ConvertTimeBySystemTimeZoneId(DateTime t, string from, string to) { return ConvertTime(t, FindSystemTimeZoneById(from), FindSystemTimeZoneById(to)); }
        public static DateTimeOffset ConvertTimeBySystemTimeZoneId(DateTimeOffset t, string id) { return ConvertTime(t, FindSystemTimeZoneById(id)); }
        public bool HasSameRules(TimeZoneInfo other) { if (other == null) throw new ArgumentNullException("other"); return other._off == _off; }
        public static DateTimeOffset ConvertTime(DateTimeOffset t, TimeZoneInfo z) { return t.ToOffset(z._off); }
        public static TimeZoneInfo FindSystemTimeZoneById(string id) { if (id == null) throw new ArgumentNullException("id"); if (id == "UTC") return Utc; if (id == Local._id) return Local; if (id == "Korea Standard Time" || id == "Tokyo Standard Time") return new TimeZoneInfo(id, id, new TimeSpan(9, 0, 0)); throw new TimeZoneNotFoundException("The time zone ID '" + id + "' was not found on the local computer."); }
        public static System.Collections.ObjectModel.ReadOnlyCollection<TimeZoneInfo> GetSystemTimeZones() { return new System.Collections.ObjectModel.ReadOnlyCollection<TimeZoneInfo>(new TimeZoneInfo[] { Utc, Local }); }
        public static TimeZoneInfo CreateCustomTimeZone(string id, TimeSpan off, string display, string standard) { return new TimeZoneInfo(id, standard, off); }
        public static void ClearCachedData() { }
        public bool Equals(TimeZoneInfo o) { return o != null && o._id == _id && o._off == _off; }
        public override bool Equals(object o) { return Equals(o as TimeZoneInfo); }
        public override int GetHashCode() { return _id.GetHashCode(); }
        public override string ToString() { return DisplayName; }
    }
    [Serializable] public class TimeZoneNotFoundException : Exception { public TimeZoneNotFoundException() { } public TimeZoneNotFoundException(string message) : base(message) { } }
    [Serializable] public abstract class TimeZone {
        public virtual DaylightTime GetDaylightChanges(int year) { return new DaylightTime(DateTime.MinValue, DateTime.MinValue, TimeSpan.Zero); }

        class Here : TimeZone { }
        public static TimeZone CurrentTimeZone { get { return new Here(); } }
        public virtual string StandardName { get { return TimeZoneInfo.Local.StandardName; } }
        public virtual string DaylightName { get { return TimeZoneInfo.Local.DaylightName; } }
        public virtual TimeSpan GetUtcOffset(DateTime t) { return t.Kind == DateTimeKind.Utc ? TimeSpan.Zero : TimeZoneInfo.Local.BaseUtcOffset; }
        public virtual DateTime ToLocalTime(DateTime t) { return t.ToLocalTime(); }
        public virtual DateTime ToUniversalTime(DateTime t) { return t.ToUniversalTime(); }
        public virtual bool IsDaylightSavingTime(DateTime t) { return false; }
    }
}
