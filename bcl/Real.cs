// 실수와 십진수. 어려운 셈은 본체(icall.rs)가 정확한 정수로 한다.
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace System {
    [Serializable] public unsafe struct Double : IComparable, IFormattable, IConvertible, IComparable<double>, IEquatable<double> {
        internal double _v;
        public const double MinValue = -1.7976931348623157E+308, MaxValue = 1.7976931348623157E+308, Epsilon = 4.9406564584124654E-324;
        public const double NegativeInfinity = -1.0 / 0.0, PositiveInfinity = 1.0 / 0.0, NaN = 0.0 / 0.0;
        public static bool IsInfinity(double d) { return (*(long*)&d & long.MaxValue) == 0x7ff0000000000000; }
        public static bool IsPositiveInfinity(double d) { return d == PositiveInfinity; }
        public static bool IsNegativeInfinity(double d) { return d == NegativeInfinity; }
        public static bool IsNaN(double d) { return d != d; }
        public int CompareTo(object value) { if (value == null) return 1; if (!(value is double)) throw new ArgumentException("Object must be of type Double."); return CompareTo((double)value); }
        public int CompareTo(double v) { return _v < v ? -1 : _v > v ? 1 : _v == v ? 0 : IsNaN(_v) ? IsNaN(v) ? 0 : -1 : 1; }
        public override bool Equals(object obj) { return obj is double && Equals((double)obj); }
        public bool Equals(double obj) { return _v == obj || IsNaN(_v) && IsNaN(obj); }
        public static bool operator ==(double a, double b) { return a == b; }
        public static bool operator !=(double a, double b) { return a != b; }
        public static bool operator <(double a, double b) { return a < b; }
        public static bool operator >(double a, double b) { return a > b; }
        public static bool operator <=(double a, double b) { return a <= b; }
        public static bool operator >=(double a, double b) { return a >= b; }
        public override int GetHashCode() { double d = _v; if (d == 0) return 0; long v = *(long*)&d; return (int)v ^ (int)(v >> 32); }
        public override string ToString() { return Number.Format(_v, null, null, false); }
        public string ToString(string format) { return Number.Format(_v, format, null, false); }
        public string ToString(IFormatProvider provider) { return Number.Format(_v, null, provider, false); }
        public string ToString(string format, IFormatProvider provider) { return Number.Format(_v, format, provider, false); }
        const NumberStyles Any = NumberStyles.Float | NumberStyles.AllowThousands;
        public static double Parse(string s) { return Parse(s, Any, null); }
        public static double Parse(string s, NumberStyles style) { return Parse(s, style, null); }
        public static double Parse(string s, IFormatProvider provider) { return Parse(s, Any, provider); }
        public static double Parse(string s, NumberStyles style, IFormatProvider provider) {
            if (s == null) throw new ArgumentNullException("String");
            double r;
            int e = Number.TryReal(s, style, provider, false, out r);
            if (e == 1) throw new FormatException("Input string was not in a correct format.");
            if (e == 2) throw new OverflowException("Value was either too large or too small for a Double.");
            return r;
        }
        public static bool TryParse(string s, out double result) { return TryParse(s, Any, null, out result); }
        public static bool TryParse(string s, NumberStyles style, IFormatProvider provider, out double result) { bool ok = Number.TryReal(s, style, provider, false, out result) == 0; if (!ok) result = 0; return ok; }
        public TypeCode GetTypeCode() { return TypeCode.Double; }
        bool IConvertible.ToBoolean(IFormatProvider p) { return _v != 0; }
        char IConvertible.ToChar(IFormatProvider p) { throw new InvalidCastException("Invalid cast from 'Double' to 'Char'."); }
        sbyte IConvertible.ToSByte(IFormatProvider p) { return Convert.ToSByte(_v); }
        byte IConvertible.ToByte(IFormatProvider p) { return Convert.ToByte(_v); }
        short IConvertible.ToInt16(IFormatProvider p) { return Convert.ToInt16(_v); }
        ushort IConvertible.ToUInt16(IFormatProvider p) { return Convert.ToUInt16(_v); }
        int IConvertible.ToInt32(IFormatProvider p) { return Convert.ToInt32(_v); }
        uint IConvertible.ToUInt32(IFormatProvider p) { return Convert.ToUInt32(_v); }
        long IConvertible.ToInt64(IFormatProvider p) { return Convert.ToInt64(_v); }
        ulong IConvertible.ToUInt64(IFormatProvider p) { return Convert.ToUInt64(_v); }
        float IConvertible.ToSingle(IFormatProvider p) { return (float)_v; }
        double IConvertible.ToDouble(IFormatProvider p) { return _v; }
        decimal IConvertible.ToDecimal(IFormatProvider p) { return (decimal)_v; }
        DateTime IConvertible.ToDateTime(IFormatProvider p) { throw new InvalidCastException("Invalid cast from 'Double' to 'DateTime'."); }
        object IConvertible.ToType(Type type, IFormatProvider p) { return Convert.Through(this, type, p); }
    }
    [Serializable] public unsafe struct Single : IComparable, IFormattable, IConvertible, IComparable<float>, IEquatable<float> {
        internal float _v;
        public const float MinValue = -3.40282346638528859e+38f, MaxValue = 3.40282346638528859e+38f, Epsilon = 1.4e-45f;
        public const float NegativeInfinity = -1.0f / 0.0f, PositiveInfinity = 1.0f / 0.0f, NaN = 0.0f / 0.0f;
        public static bool IsInfinity(float d) { return (*(int*)&d & int.MaxValue) == 0x7f800000; }
        public static bool IsPositiveInfinity(float d) { return d == PositiveInfinity; }
        public static bool IsNegativeInfinity(float d) { return d == NegativeInfinity; }
        public static bool IsNaN(float d) { return d != d; }
        public int CompareTo(object value) { if (value == null) return 1; if (!(value is float)) throw new ArgumentException("Object must be of type Single."); return CompareTo((float)value); }
        public int CompareTo(float v) { return _v < v ? -1 : _v > v ? 1 : _v == v ? 0 : IsNaN(_v) ? IsNaN(v) ? 0 : -1 : 1; }
        public override bool Equals(object obj) { return obj is float && Equals((float)obj); }
        public bool Equals(float obj) { return _v == obj || IsNaN(_v) && IsNaN(obj); }
        public static bool operator ==(float a, float b) { return a == b; }
        public static bool operator !=(float a, float b) { return a != b; }
        public static bool operator <(float a, float b) { return a < b; }
        public static bool operator >(float a, float b) { return a > b; }
        public static bool operator <=(float a, float b) { return a <= b; }
        public static bool operator >=(float a, float b) { return a >= b; }
        public override int GetHashCode() { float d = _v; return d == 0 ? 0 : *(int*)&d; }
        public override string ToString() { return Number.Format(_v, null, null, true); }
        public string ToString(string format) { return Number.Format(_v, format, null, true); }
        public string ToString(IFormatProvider provider) { return Number.Format(_v, null, provider, true); }
        public string ToString(string format, IFormatProvider provider) { return Number.Format(_v, format, provider, true); }
        const NumberStyles Any = NumberStyles.Float | NumberStyles.AllowThousands;
        public static float Parse(string s) { return Parse(s, Any, null); }
        public static float Parse(string s, NumberStyles style) { return Parse(s, style, null); }
        public static float Parse(string s, IFormatProvider provider) { return Parse(s, Any, provider); }
        public static float Parse(string s, NumberStyles style, IFormatProvider provider) {
            if (s == null) throw new ArgumentNullException("String");
            double r;
            int e = Number.TryReal(s, style, provider, true, out r);
            if (e == 1) throw new FormatException("Input string was not in a correct format.");
            if (e == 2) throw new OverflowException("Value was either too large or too small for a Single.");
            return (float)r;
        }
        public static bool TryParse(string s, out float result) { return TryParse(s, Any, null, out result); }
        public static bool TryParse(string s, NumberStyles style, IFormatProvider provider, out float result) { double r; bool ok = Number.TryReal(s, style, provider, true, out r) == 0; result = ok ? (float)r : 0; return ok; }
        public TypeCode GetTypeCode() { return TypeCode.Single; }
        bool IConvertible.ToBoolean(IFormatProvider p) { return _v != 0; }
        char IConvertible.ToChar(IFormatProvider p) { throw new InvalidCastException("Invalid cast from 'Single' to 'Char'."); }
        sbyte IConvertible.ToSByte(IFormatProvider p) { return Convert.ToSByte(_v); }
        byte IConvertible.ToByte(IFormatProvider p) { return Convert.ToByte(_v); }
        short IConvertible.ToInt16(IFormatProvider p) { return Convert.ToInt16(_v); }
        ushort IConvertible.ToUInt16(IFormatProvider p) { return Convert.ToUInt16(_v); }
        int IConvertible.ToInt32(IFormatProvider p) { return Convert.ToInt32(_v); }
        uint IConvertible.ToUInt32(IFormatProvider p) { return Convert.ToUInt32(_v); }
        long IConvertible.ToInt64(IFormatProvider p) { return Convert.ToInt64(_v); }
        ulong IConvertible.ToUInt64(IFormatProvider p) { return Convert.ToUInt64(_v); }
        float IConvertible.ToSingle(IFormatProvider p) { return _v; }
        double IConvertible.ToDouble(IFormatProvider p) { return _v; }
        decimal IConvertible.ToDecimal(IFormatProvider p) { return (decimal)_v; }
        DateTime IConvertible.ToDateTime(IFormatProvider p) { throw new InvalidCastException("Invalid cast from 'Single' to 'DateTime'."); }
        object IConvertible.ToType(Type type, IFormatProvider p) { return Convert.Through(this, type, p); }
    }

    [Serializable, StructLayout(LayoutKind.Sequential)] public unsafe struct Decimal : IFormattable, IComparable, IConvertible, IComparable<decimal>, IEquatable<decimal> {
        // 부호는 맨 위 비트, 소수점 자리는 16~23비트
        int flags, hi, lo, mid;
        public const decimal Zero = 0m, One = 1m, MinusOne = -1m;
        public const decimal MaxValue = 79228162514264337593543950335m, MinValue = -79228162514264337593543950335m;
        // 0 더하기 1 빼기 2 곱하기 3 나누기 4 나머지. 0이면 됨, 1은 넘침, 2는 0으로 나눔
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Do(int op, Decimal* a, Decimal* b, Decimal* r);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Order(Decimal* a, Decimal* b);
        // 방식: 0 짝수로 1 0에서 멀리 2 버림 3 내림 4 올림
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Round(Decimal* a, int places, int how);
        // 숫자들을 적고 개수를 돌려준다
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Spell(Decimal* a, char* to);
        // 숫자 줄에서 만든다. places는 소수점 아래 자릿수. false면 넘침
        [MethodImpl(MethodImplOptions.InternalCall)] static extern bool Make(char* d, int n, int places, bool neg, Decimal* r);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern double Real(Decimal* a);

        static OverflowException Big() { return new OverflowException("Value was either too large or too small for a Decimal."); }
        public Decimal(int value) { flags = value < 0 ? int.MinValue : 0; lo = value < 0 ? -value : value; mid = hi = 0; }
        public Decimal(uint value) { flags = 0; lo = (int)value; mid = hi = 0; }
        public Decimal(long value) { flags = value < 0 ? int.MinValue : 0; ulong v = (ulong)(value < 0 ? -value : value); lo = (int)v; mid = (int)(v >> 32); hi = 0; }
        public Decimal(ulong value) { flags = 0; lo = (int)value; mid = (int)(value >> 32); hi = 0; }
        public Decimal(float value) { this = From(value, 7); }
        public Decimal(double value) { this = From(value, 15); }
        public Decimal(int lo, int mid, int hi, bool isNegative, byte scale) {
            if (scale > 28) throw new ArgumentOutOfRangeException("scale", "Decimal's scale value must be between 0 and 28, inclusive.");
            this.lo = lo; this.mid = mid; this.hi = hi;
            flags = scale << 16 | (isNegative ? int.MinValue : 0);
        }
        public Decimal(int[] bits) {
            if (bits == null) throw new ArgumentNullException("bits");
            if (bits.Length != 4 || (bits[3] & 0x7f00ffff) != 0 || (bits[3] >> 16 & 255) > 28) throw new ArgumentException("Decimal byte array constructor requires an array of length four containing valid decimal bytes.");
            lo = bits[0]; mid = bits[1]; hi = bits[2]; flags = bits[3];
        }
        static decimal From(double v, int precision) {
            if (double.IsNaN(v) || double.IsInfinity(v)) throw Big();
            Digits d = Digits.Of(v, precision);
            decimal r = default(decimal);
            if (d.n == 0 || d.scale < -28) return r;
            fixed (char* p = d.d) if (!Make(p, d.n, d.n - d.scale, d.neg, &r)) throw Big();
            return r;
        }
        static decimal Two(decimal a, decimal b, int op) {
            decimal r = default(decimal);
            int e = Do(op, &a, &b, &r);
            if (e == 1) throw Big();
            if (e == 2) throw new DivideByZeroException();
            return r;
        }
        public static decimal Add(decimal a, decimal b) { return Two(a, b, 0); }
        public static decimal Subtract(decimal a, decimal b) { return Two(a, b, 1); }
        public static decimal Multiply(decimal a, decimal b) { return Two(a, b, 2); }
        public static decimal Divide(decimal a, decimal b) { return Two(a, b, 3); }
        public static decimal Remainder(decimal a, decimal b) { return Two(a, b, 4); }
        public static decimal operator +(decimal a, decimal b) { return Two(a, b, 0); }
        public static decimal operator -(decimal a, decimal b) { return Two(a, b, 1); }
        public static decimal operator *(decimal a, decimal b) { return Two(a, b, 2); }
        public static decimal operator /(decimal a, decimal b) { return Two(a, b, 3); }
        public static decimal operator %(decimal a, decimal b) { return Remainder(a, b); }
        public static decimal operator +(decimal a) { return a; }
        public static decimal operator -(decimal a) { a.flags ^= int.MinValue; return a; }
        public static decimal operator ++(decimal a) { return a + 1m; }
        public static decimal operator --(decimal a) { return a - 1m; }
        public static decimal Negate(decimal a) { return -a; }
        internal static decimal Abs(decimal a) { a.flags &= int.MaxValue; return a; }
        public static int Compare(decimal a, decimal b) { return Order(&a, &b); }
        public static bool Equals(decimal a, decimal b) { return Order(&a, &b) == 0; }
        public static bool operator ==(decimal a, decimal b) { return Order(&a, &b) == 0; }
        public static bool operator !=(decimal a, decimal b) { return Order(&a, &b) != 0; }
        public static bool operator <(decimal a, decimal b) { return Order(&a, &b) < 0; }
        public static bool operator >(decimal a, decimal b) { return Order(&a, &b) > 0; }
        public static bool operator <=(decimal a, decimal b) { return Order(&a, &b) <= 0; }
        public static bool operator >=(decimal a, decimal b) { return Order(&a, &b) >= 0; }
        public int CompareTo(object value) { if (value == null) return 1; if (!(value is decimal)) throw new ArgumentException("Object must be of type Decimal."); return Compare(this, (decimal)value); }
        public int CompareTo(decimal value) { return Compare(this, value); }
        public override bool Equals(object value) { return value is decimal && Compare(this, (decimal)value) == 0; }
        public bool Equals(decimal value) { return Compare(this, value) == 0; }
        public override int GetHashCode() { double d = (double)this; long v = *(long*)&d; return d == 0 ? 0 : (int)(v & 0xfffffff0) ^ (int)(v >> 32); }
        static decimal Cut(decimal a, int places, int how) { Round(&a, places, how); return a; }
        public static decimal Truncate(decimal d) { return Cut(d, 0, 2); }
        public static decimal Floor(decimal d) { return Cut(d, 0, 3); }
        public static decimal Ceiling(decimal d) { return Cut(d, 0, 4); }
        public static decimal Round(decimal d) { return Cut(d, 0, 0); }
        public static decimal Round(decimal d, int decimals) { return Round(d, decimals, MidpointRounding.ToEven); }
        public static decimal Round(decimal d, MidpointRounding mode) { return Round(d, 0, mode); }
        public static decimal Round(decimal d, int decimals, MidpointRounding mode) {
            if (decimals < 0 || decimals > 28) throw new ArgumentOutOfRangeException("decimals", "Decimal can only round to between 0 and 28 digits of precision.");
            return Cut(d, decimals, (int)mode);
        }
        public static int[] GetBits(decimal d) { return new int[] { d.lo, d.mid, d.hi, d.flags }; }

        static ulong Whole(decimal a, ulong most, string name) {
            a = Truncate(a);
            ulong v = (ulong)(uint)a.mid << 32 | (uint)a.lo;
            if (a.hi != 0 || v > most) throw new OverflowException("Value was either too large or too small for " + name + ".");
            return v;
        }
        static long Signed(decimal a, long max, string name) { return a.flags < 0 ? (long)(0 - Whole(a, (ulong)max + 1, name)) : (long)Whole(a, (ulong)max, name); }
        static ulong Unsigned(decimal a, ulong max, string name) { return Whole(a, a.flags < 0 ? 0 : max, name); }
        public static explicit operator sbyte(decimal v) { return (sbyte)Signed(v, sbyte.MaxValue, "a signed byte"); }
        public static explicit operator byte(decimal v) { return (byte)Unsigned(v, byte.MaxValue, "an unsigned byte"); }
        public static explicit operator short(decimal v) { return (short)Signed(v, short.MaxValue, "an Int16"); }
        public static explicit operator ushort(decimal v) { return (ushort)Unsigned(v, ushort.MaxValue, "a UInt16"); }
        public static explicit operator char(decimal v) { return (char)Unsigned(v, ushort.MaxValue, "a character"); }
        public static explicit operator int(decimal v) { return (int)Signed(v, int.MaxValue, "an Int32"); }
        public static explicit operator uint(decimal v) { return (uint)Unsigned(v, uint.MaxValue, "a UInt32"); }
        public static explicit operator long(decimal v) { return Signed(v, long.MaxValue, "an Int64"); }
        public static explicit operator ulong(decimal v) { return Unsigned(v, ulong.MaxValue, "a UInt64"); }
        public static explicit operator float(decimal v) { return (float)Real(&v); }
        public static explicit operator double(decimal v) { return Real(&v); }
        public static implicit operator decimal(sbyte v) { return new decimal((int)v); }
        public static implicit operator decimal(byte v) { return new decimal((int)v); }
        public static implicit operator decimal(short v) { return new decimal((int)v); }
        public static implicit operator decimal(ushort v) { return new decimal((int)v); }
        public static implicit operator decimal(char v) { return new decimal((int)v); }
        public static implicit operator decimal(int v) { return new decimal(v); }
        public static implicit operator decimal(uint v) { return new decimal(v); }
        public static implicit operator decimal(long v) { return new decimal(v); }
        public static implicit operator decimal(ulong v) { return new decimal(v); }
        public static explicit operator decimal(float v) { return new decimal(v); }
        public static explicit operator decimal(double v) { return new decimal(v); }
        public static byte ToByte(decimal v) { return (byte)v; }
        public static sbyte ToSByte(decimal v) { return (sbyte)v; }
        public static short ToInt16(decimal v) { return (short)v; }
        public static ushort ToUInt16(decimal v) { return (ushort)v; }
        public static int ToInt32(decimal v) { return (int)v; }
        public static uint ToUInt32(decimal v) { return (uint)v; }
        public static long ToInt64(decimal v) { return (long)v; }
        public static ulong ToUInt64(decimal v) { return (ulong)v; }
        public static float ToSingle(decimal v) { return (float)v; }
        public static double ToDouble(decimal v) { return (double)v; }
        // OLE 화폐는 만분의 일 단위의 정수다
        public static decimal FromOACurrency(long cy) { return new decimal(cy) / 10000m; }
        public static long ToOACurrency(decimal v) { return (long)Round(v * 10000m); }

        Digits Take() {
            Digits d = new Digits();
            decimal a = this;
            d.d = new char[30];
            fixed (char* p = d.d) d.n = Spell(&a, p);
            d.scale = d.n - (flags >> 16 & 255);
            d.neg = flags < 0;
            d.precision = 29;
            d.keep = true;
            return d;
        }
        public override string ToString() { return ToString(null, null); }
        public string ToString(string format) { return ToString(format, null); }
        public string ToString(IFormatProvider provider) { return ToString(null, provider); }
        public string ToString(string format, IFormatProvider provider) { Digits d = Take(); return Number.Format(ref d, format, provider); }
        /// 0은 됨, 1은 모양이 틀림, 2는 넘침
        static int Try(string s, NumberStyles style, IFormatProvider provider, out decimal r) {
            Digits d;
            decimal v = default(decimal);
            r = v;
            if (s == null) return 1;
            if ((style & NumberStyles.AllowHexSpecifier) != 0) throw new ArgumentException("The number style AllowHexSpecifier is not supported on floating point data types.");
            if (!Number.Read(s, style, NumberFormatInfo.GetInstance(provider), out d)) return 1;
            // 1.50은 1.50으로 남는다: 적힌 자릿수를 그대로 쓴다
            fixed (char* p = d.d) if (!Make(p, d.written, d.written - d.scale, d.neg, &v)) return 2;
            r = v;
            return 0;
        }
        public static decimal Parse(string s) { return Parse(s, NumberStyles.Number, null); }
        public static decimal Parse(string s, NumberStyles style) { return Parse(s, style, null); }
        public static decimal Parse(string s, IFormatProvider provider) { return Parse(s, NumberStyles.Number, provider); }
        public static decimal Parse(string s, NumberStyles style, IFormatProvider provider) {
            if (s == null) throw new ArgumentNullException("s");
            decimal r;
            int e = Try(s, style, provider, out r);
            if (e == 1) throw new FormatException("Input string was not in a correct format.");
            if (e == 2) throw Big();
            return r;
        }
        public static bool TryParse(string s, out decimal result) { return Try(s, NumberStyles.Number, null, out result) == 0; }
        public static bool TryParse(string s, NumberStyles style, IFormatProvider provider, out decimal result) { return Try(s, style, provider, out result) == 0; }
        public TypeCode GetTypeCode() { return TypeCode.Decimal; }
        bool IConvertible.ToBoolean(IFormatProvider p) { return this != 0m; }
        char IConvertible.ToChar(IFormatProvider p) { throw new InvalidCastException("Invalid cast from 'Decimal' to 'Char'."); }
        sbyte IConvertible.ToSByte(IFormatProvider p) { return Convert.ToSByte(this); }
        byte IConvertible.ToByte(IFormatProvider p) { return Convert.ToByte(this); }
        short IConvertible.ToInt16(IFormatProvider p) { return Convert.ToInt16(this); }
        ushort IConvertible.ToUInt16(IFormatProvider p) { return Convert.ToUInt16(this); }
        int IConvertible.ToInt32(IFormatProvider p) { return Convert.ToInt32(this); }
        uint IConvertible.ToUInt32(IFormatProvider p) { return Convert.ToUInt32(this); }
        long IConvertible.ToInt64(IFormatProvider p) { return Convert.ToInt64(this); }
        ulong IConvertible.ToUInt64(IFormatProvider p) { return Convert.ToUInt64(this); }
        float IConvertible.ToSingle(IFormatProvider p) { return (float)this; }
        double IConvertible.ToDouble(IFormatProvider p) { return (double)this; }
        decimal IConvertible.ToDecimal(IFormatProvider p) { return this; }
        DateTime IConvertible.ToDateTime(IFormatProvider p) { throw new InvalidCastException("Invalid cast from 'Decimal' to 'DateTime'."); }
        object IConvertible.ToType(Type type, IFormatProvider p) { return Convert.Through(this, type, p); }
    }
    public enum MidpointRounding { ToEven, AwayFromZero }

    public static class Math {
        public const double PI = 3.14159265358979323846, E = 2.7182818284590452354;
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Sqrt(double d);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Floor(double d);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Ceiling(double a);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Round(double a);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Truncate(double d);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double IEEERemainder(double x, double y);
        // 나머지 함수는 가짜 PC의 C 라이브러리 것을 쓴다. 되감아도, 32비트와 64비트에서도 같은 답이 나온다
        const string C = "msvcrt.dll";
        const CallingConvention D = CallingConvention.Cdecl;
        [DllImport(C, CallingConvention = D, EntryPoint = "sin")] public static extern double Sin(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "cos")] public static extern double Cos(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "tan")] public static extern double Tan(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "asin")] public static extern double Asin(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "acos")] public static extern double Acos(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "atan")] public static extern double Atan(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "atan2")] public static extern double Atan2(double y, double x);
        [DllImport(C, CallingConvention = D, EntryPoint = "sinh")] public static extern double Sinh(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "cosh")] public static extern double Cosh(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "tanh")] public static extern double Tanh(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "exp")] public static extern double Exp(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "log")] public static extern double Log(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "log10")] public static extern double Log10(double a);
        [DllImport(C, CallingConvention = D, EntryPoint = "pow")] static extern double pow(double x, double y);
        public static double Pow(double x, double y) {
            // C와 .NET Framework가 다른 두 곳
            if (double.IsNaN(y)) return double.NaN;
            if (double.IsNaN(x)) return y == 0 ? 1 : double.NaN;
            if (x == -1 && double.IsInfinity(y)) return double.NaN;
            return pow(x, y);
        }
        public static double Log(double a, double newBase) { return newBase == 1 || a != 1 && (newBase == 0 || double.IsPositiveInfinity(newBase)) ? double.NaN : Log(a) / Log(newBase); }
        public static double Round(double value, int digits) { return Round(value, digits, MidpointRounding.ToEven); }
        public static double Round(double value, MidpointRounding mode) { return Round(value, 0, mode); }
        public static double Round(double value, int digits, MidpointRounding mode) {
            if (digits < 0 || digits > 15) throw new ArgumentOutOfRangeException("digits", "Rounding digits must be between 0 and 15, inclusive.");
            if (Abs(value) >= 1e16) return value;
            double p = 1;
            for (int i = 0; i < digits; i++) p *= 10;
            value *= p;
            if (mode == MidpointRounding.AwayFromZero) {
                double whole = Truncate(value), rest = value - whole;
                value = whole;
                if (Abs(rest) >= 0.5) value += Sign(rest);
            }
            else value = Round(value);
            return value / p;
        }
        public static decimal Round(decimal d) { return decimal.Round(d); }
        public static decimal Round(decimal d, int decimals) { return decimal.Round(d, decimals); }
        public static decimal Round(decimal d, MidpointRounding mode) { return decimal.Round(d, mode); }
        public static decimal Round(decimal d, int decimals, MidpointRounding mode) { return decimal.Round(d, decimals, mode); }
        public static decimal Floor(decimal d) { return decimal.Floor(d); }
        public static decimal Ceiling(decimal d) { return decimal.Ceiling(d); }
        public static decimal Truncate(decimal d) { return decimal.Truncate(d); }
        static OverflowException Least() { return new OverflowException("Negating the minimum value of a twos complement number is invalid."); }
        public static sbyte Abs(sbyte v) { if (v >= 0) return v; if (v == sbyte.MinValue) throw Least(); return (sbyte)-v; }
        public static short Abs(short v) { if (v >= 0) return v; if (v == short.MinValue) throw Least(); return (short)-v; }
        public static int Abs(int v) { if (v >= 0) return v; if (v == int.MinValue) throw Least(); return -v; }
        public static long Abs(long v) { if (v >= 0) return v; if (v == long.MinValue) throw Least(); return -v; }
        public static unsafe float Abs(float v) { int b = *(int*)&v & int.MaxValue; return *(float*)&b; }
        public static unsafe double Abs(double v) { long b = *(long*)&v & long.MaxValue; return *(double*)&b; }
        public static decimal Abs(decimal v) { return decimal.Abs(v); }
        public static int Sign(sbyte v) { return v < 0 ? -1 : v > 0 ? 1 : 0; }
        public static int Sign(short v) { return v < 0 ? -1 : v > 0 ? 1 : 0; }
        public static int Sign(int v) { return v < 0 ? -1 : v > 0 ? 1 : 0; }
        public static int Sign(long v) { return v < 0 ? -1 : v > 0 ? 1 : 0; }
        public static int Sign(float v) { return v < 0 ? -1 : v > 0 ? 1 : v == 0 ? 0 : throw new ArithmeticException("Function does not accept floating point Not-a-Number values."); }
        public static int Sign(double v) { return v < 0 ? -1 : v > 0 ? 1 : v == 0 ? 0 : throw new ArithmeticException("Function does not accept floating point Not-a-Number values."); }
        public static int Sign(decimal v) { return v < 0 ? -1 : v > 0 ? 1 : 0; }
        public static sbyte Max(sbyte a, sbyte b) { return a >= b ? a : b; }
        public static byte Max(byte a, byte b) { return a >= b ? a : b; }
        public static short Max(short a, short b) { return a >= b ? a : b; }
        public static ushort Max(ushort a, ushort b) { return a >= b ? a : b; }
        public static int Max(int a, int b) { return a >= b ? a : b; }
        public static uint Max(uint a, uint b) { return a >= b ? a : b; }
        public static long Max(long a, long b) { return a >= b ? a : b; }
        public static ulong Max(ulong a, ulong b) { return a >= b ? a : b; }
        public static float Max(float a, float b) { return a > b || float.IsNaN(a) ? a : b; }
        public static double Max(double a, double b) { return a > b || double.IsNaN(a) ? a : b; }
        public static decimal Max(decimal a, decimal b) { return a >= b ? a : b; }
        public static sbyte Min(sbyte a, sbyte b) { return a <= b ? a : b; }
        public static byte Min(byte a, byte b) { return a <= b ? a : b; }
        public static short Min(short a, short b) { return a <= b ? a : b; }
        public static ushort Min(ushort a, ushort b) { return a <= b ? a : b; }
        public static int Min(int a, int b) { return a <= b ? a : b; }
        public static uint Min(uint a, uint b) { return a <= b ? a : b; }
        public static long Min(long a, long b) { return a <= b ? a : b; }
        public static ulong Min(ulong a, ulong b) { return a <= b ? a : b; }
        public static float Min(float a, float b) { return a < b || float.IsNaN(a) ? a : b; }
        public static double Min(double a, double b) { return a < b || double.IsNaN(a) ? a : b; }
        public static decimal Min(decimal a, decimal b) { return a <= b ? a : b; }
        public static int DivRem(int a, int b, out int result) { int q = a / b; result = a - q * b; return q; }
        public static long DivRem(long a, long b, out long result) { long q = a / b; result = a - q * b; return q; }
        public static long BigMul(int a, int b) { return (long)a * b; }
    }

    /// .NET Framework의 난수와 같은 순서가 나온다(크누스의 빼기 방식, 한 칸을 21로 잘못 쓴 것까지)
    [Serializable] public class Random {
        int _a, _b;
        int[] _s = new int[56];
        public Random() : this(Environment.TickCount) { }
        public Random(int Seed) {
            int m = 161803398 - (Seed == int.MinValue ? int.MaxValue : Math.Abs(Seed)), k = 1;
            _s[55] = m;
            for (int i = 1; i < 55; i++) {
                int j = 21 * i % 55;
                _s[j] = k;
                k = m - k;
                if (k < 0) k += int.MaxValue;
                m = _s[j];
            }
            for (int t = 1; t < 5; t++)
                for (int i = 1; i < 56; i++) { _s[i] -= _s[1 + (i + 30) % 55]; if (_s[i] < 0) _s[i] += int.MaxValue; }
            _b = 21;
        }
        int Step() {
            if (++_a >= 56) _a = 1;
            if (++_b >= 56) _b = 1;
            int r = _s[_a] - _s[_b];
            if (r == int.MaxValue) r--;
            if (r < 0) r += int.MaxValue;
            return _s[_a] = r;
        }
        protected virtual double Sample() { return Step() * (1.0 / int.MaxValue); }
        public virtual int Next() { return Step(); }
        public virtual int Next(int maxValue) { if (maxValue < 0) throw new ArgumentOutOfRangeException("maxValue", "'maxValue' must be greater than zero."); return (int)(Sample() * maxValue); }
        public virtual int Next(int minValue, int maxValue) {
            if (minValue > maxValue) throw new ArgumentOutOfRangeException("minValue", "'minValue' cannot be greater than maxValue.");
            long range = (long)maxValue - minValue;
            if (range <= int.MaxValue) return (int)(Sample() * range) + minValue;
            int r = Step();
            if (Step() % 2 == 0) r = -r;
            double d = r;
            d += int.MaxValue - 1;
            d /= 2 * (uint)int.MaxValue - 1;
            return (int)((long)(d * range) + minValue);
        }
        public virtual double NextDouble() { return Sample(); }
        public virtual void NextBytes(byte[] buffer) { if (buffer == null) throw new ArgumentNullException("buffer"); for (int i = 0; i < buffer.Length; i++) buffer[i] = (byte)(Step() % 256); }
    }
}
