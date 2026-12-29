// 형 바꾸기. 숫자끼리의 바꾸기는 모양이 똑같아 한 줄씩이다.
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Text;

namespace System {
    [Flags] public enum Base64FormattingOptions { None, InsertLineBreaks }
    public static class Convert {
        public static readonly object DBNull = System.DBNull.Value;
        static OverflowException Big(string to) { return new OverflowException("Value was either too large or too small for " + to + "."); }
        public static TypeCode GetTypeCode(object value) { if (value == null) return TypeCode.Empty; IConvertible c = value as IConvertible; return c == null ? TypeCode.Object : c.GetTypeCode(); }
        public static bool IsDBNull(object value) { return value == System.DBNull.Value; }
        public static object ChangeType(object value, TypeCode typeCode) { return ChangeType(value, typeCode, CultureInfo.CurrentCulture); }
        public static object ChangeType(object value, TypeCode typeCode, IFormatProvider provider) {
            if (value == null && (typeCode == TypeCode.Empty || typeCode == TypeCode.String || typeCode == TypeCode.Object)) return null;
            IConvertible v = value as IConvertible;
            if (v == null) throw new InvalidCastException("Object must implement IConvertible.");
            switch (typeCode) {
                case TypeCode.Boolean: return v.ToBoolean(provider);
                case TypeCode.Char: return v.ToChar(provider);
                case TypeCode.SByte: return v.ToSByte(provider);
                case TypeCode.Byte: return v.ToByte(provider);
                case TypeCode.Int16: return v.ToInt16(provider);
                case TypeCode.UInt16: return v.ToUInt16(provider);
                case TypeCode.Int32: return v.ToInt32(provider);
                case TypeCode.UInt32: return v.ToUInt32(provider);
                case TypeCode.Int64: return v.ToInt64(provider);
                case TypeCode.UInt64: return v.ToUInt64(provider);
                case TypeCode.Single: return v.ToSingle(provider);
                case TypeCode.Double: return v.ToDouble(provider);
                case TypeCode.Decimal: return v.ToDecimal(provider);
                case TypeCode.DateTime: return v.ToDateTime(provider);
                case TypeCode.String: return v.ToString(provider);
                case TypeCode.Object: return value;
                case TypeCode.DBNull: throw new InvalidCastException("Object cannot be cast to DBNull.");
                case TypeCode.Empty: throw new InvalidCastException("Object cannot be cast to Empty.");
            }
            throw new ArgumentException("Unknown TypeCode value.");
        }
        public static object ChangeType(object value, Type conversionType) { return ChangeType(value, conversionType, CultureInfo.CurrentCulture); }
        public static object ChangeType(object value, Type conversionType, IFormatProvider provider) {
            if (conversionType == null) throw new ArgumentNullException("conversionType");
            if (value == null) { if (conversionType.IsValueType) throw new InvalidCastException("Null object cannot be converted to a value type."); return null; }
            IConvertible v = value as IConvertible;
            if (v == null) { if (value.GetType() == conversionType) return value; throw new InvalidCastException("Object must implement IConvertible."); }
            return v.ToType(conversionType, provider);
        }
        /// IConvertible.ToType의 속. 자기 형이면 그대로, 기본 형이면 그 변환으로
        internal static object Through(IConvertible value, Type type, IFormatProvider provider) {
            if (type == null) throw new ArgumentNullException("targetType");
            if (value.GetType() == type) return value;
            if (!type.IsEnum) {
                TypeCode c = Type.GetTypeCode(type);
                if (c > TypeCode.DBNull) return ChangeType(value, c, provider);
                if (type == typeof(object)) return value;
            }
            throw new InvalidCastException("Invalid cast from '" + value.GetType().FullName + "' to '" + type.FullName + "'.");
        }
        public static bool ToBoolean(bool value) { return value; }
        public static bool ToBoolean(object value) { return value != null && ((IConvertible)value).ToBoolean(null); }
        public static bool ToBoolean(object value, IFormatProvider provider) { return value != null && ((IConvertible)value).ToBoolean(provider); }
        public static bool ToBoolean(string value) { return value != null && bool.Parse(value); }
        public static bool ToBoolean(string value, IFormatProvider provider) { return value != null && bool.Parse(value); }
        public static bool ToBoolean(char value) { throw new InvalidCastException("Invalid cast from 'Char' to 'Boolean'."); }
        public static bool ToBoolean(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'Boolean'."); }
        public static DateTime ToDateTime(bool value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(char value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(byte value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(sbyte value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(short value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(ushort value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(int value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(uint value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(long value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(ulong value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(float value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(double value) { return ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(decimal value) { return ((IConvertible)value).ToDateTime(null); }
        public static int ToBase64CharArray(byte[] inArray, int offsetIn, int length, char[] outArray, int offsetOut, Base64FormattingOptions options) { string s = ToBase64String(inArray, offsetIn, length, options); s.CopyTo(0, outArray, offsetOut, s.Length); return s.Length; }
        public static DateTime ToDateTime(DateTime value) { return value; }
        public static DateTime ToDateTime(object value) { return value == null ? DateTime.MinValue : ((IConvertible)value).ToDateTime(null); }
        public static DateTime ToDateTime(object value, IFormatProvider provider) { return value == null ? DateTime.MinValue : ((IConvertible)value).ToDateTime(provider); }
        public static DateTime ToDateTime(string value) { return value == null ? new DateTime(0) : DateTime.Parse(value); }
        public static DateTime ToDateTime(string value, IFormatProvider provider) { return value == null ? new DateTime(0) : DateTime.Parse(value, provider); }
        public static string ToString(object value) { return ToString(value, null); }
        public static string ToString(object value, IFormatProvider provider) { IConvertible c = value as IConvertible; if (c != null) return c.ToString(provider); IFormattable f = value as IFormattable; return f != null ? f.ToString(null, provider) : value == null ? "" : value.ToString(); }
        public static string ToString(string value) { return value; }
        public static string ToString(string value, IFormatProvider provider) { return value; }
        static string Write(ulong v, long raw, int b) {
            if (b == 10) return raw.ToString();
            if (b != 2 && b != 8 && b != 16) throw new ArgumentException("Invalid Base.");
            int s = b == 2 ? 1 : b == 8 ? 3 : 4;
            StringBuilder r = new StringBuilder();
            do { r.Insert(0, "0123456789abcdef"[(int)(v & (ulong)(b - 1))]); v >>= s; } while (v != 0);
            return r.ToString();
        }
        public static string ToString(byte value, int toBase) { return Write(value, value, toBase); }
        public static string ToString(short value, int toBase) { return Write((ushort)value, value, toBase); }
        public static string ToString(int value, int toBase) { return Write((uint)value, value, toBase); }
        public static string ToString(long value, int toBase) { return Write((ulong)value, value, toBase); }
        static ulong Radix(string s, int b, int bits, bool signed, string name) {
            if (b != 2 && b != 8 && b != 10 && b != 16) throw new ArgumentException("Invalid Base.");
            if (s == null) return 0;
            if (s.Length == 0) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            int i = 0;
            bool neg = false;
            if (s[0] == '-') { if (b != 10) throw new ArgumentException("String cannot contain a minus sign if the base is not 10."); if (!signed) throw Big(name); neg = true; i++; }
            else if (s[0] == '+') i++;
            if (b == 16 && i + 1 < s.Length && s[i] == '0' && (s[i + 1] | 32) == 'x') i += 2;
            int from = i;
            ulong v = 0, top = bits == 64 ? ulong.MaxValue : (1UL << bits) - 1;
            for (; i < s.Length; i++) {
                char c = s[i];
                int k = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'z' ? (c | 32) - 'a' + 10 : 99;
                if (k >= b) { if (i == from) throw new FormatException("Could not find any recognizable digits."); throw new FormatException("Additional non-parsable characters are at the end of the string."); }
                if (v > (top - (ulong)k) / (ulong)b) throw Big(name);
                v = v * (ulong)b + (ulong)k;
            }
            if (i == from) throw new FormatException("Could not find any recognizable digits.");
            if (b == 10 && signed && v > (1UL << bits - 1) - (neg ? 0UL : 1UL)) throw Big(name);
            return neg ? 0 - v : v;
        }
        const string Letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        public static string ToBase64String(byte[] inArray) { if (inArray == null) throw new ArgumentNullException("inArray"); return ToBase64String(inArray, 0, inArray.Length, Base64FormattingOptions.None); }
        public static string ToBase64String(byte[] inArray, Base64FormattingOptions options) { if (inArray == null) throw new ArgumentNullException("inArray"); return ToBase64String(inArray, 0, inArray.Length, options); }
        public static string ToBase64String(byte[] inArray, int offset, int length) { return ToBase64String(inArray, offset, length, Base64FormattingOptions.None); }
        public static unsafe string ToBase64String(byte[] a, int offset, int length, Base64FormattingOptions options) {
            if (a == null) throw new ArgumentNullException("inArray");
            if (length < 0) throw new ArgumentOutOfRangeException("length", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (offset < 0 || offset > a.Length - length) throw new ArgumentOutOfRangeException("offset", "Offset and length must refer to a position in the string.");
            int n = (length + 2) / 3 * 4;
            bool lines = options == Base64FormattingOptions.InsertLineBreaks;
            if (lines && n > 0) n += (n - 1) / 76 * 2;
            if (n == 0) return "";
            string r = string.FastAlloc(n);
            fixed (char* p = r) fixed (char* l = Letters) {
                int k = 0, line = 0;
                for (int i = offset, e = offset + length; i < e; i += 3) {
                    if (lines && line == 76) { p[k++] = '\r'; p[k++] = '\n'; line = 0; }
                    int v = a[i] << 16 | (i + 1 < e ? a[i + 1] << 8 : 0) | (i + 2 < e ? a[i + 2] : 0);
                    p[k++] = l[v >> 18];
                    p[k++] = l[v >> 12 & 63];
                    p[k++] = i + 1 < e ? l[v >> 6 & 63] : '=';
                    p[k++] = i + 2 < e ? l[v & 63] : '=';
                    line += 4;
                }
            }
            return r;
        }
        public static int ToBase64CharArray(byte[] a, int offsetIn, int length, char[] outArray, int offsetOut) { string s = ToBase64String(a, offsetIn, length); s.CopyTo(0, outArray, offsetOut, s.Length); return s.Length; }
        public static byte[] FromBase64CharArray(char[] a, int offset, int length) { return FromBase64String(new string(a, offset, length)); }
        public static byte[] FromBase64String(string s) {
            if (s == null) throw new ArgumentNullException("s");
            int n = 0, pad = 0, v = 0, k = 0;
            byte[] r = new byte[s.Length / 4 * 3 + 3];
            foreach (char c in s) {
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
                int x = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
                if (c == '=') { x = 0; pad++; } else if (x < 0 || pad > 0) throw BadBase64();
                v = v << 6 | x;
                if (++k % 4 == 0) { r[n++] = (byte)(v >> 16); r[n++] = (byte)(v >> 8); r[n++] = (byte)v; v = 0; }
            }
            if (k % 4 != 0 || pad > 2) throw k % 4 != 0 && pad == 0 ? new FormatException("Invalid length for a Base-64 char array or string.") : BadBase64();
            Array.Resize(ref r, n - pad);
            return r;
        }
        static Exception BadBase64() { return new FormatException("The input is not a valid Base-64 string as it contains a non-base 64 character, more than two padding characters, or an illegal character among the padding characters. "); }

        public static sbyte ToSByte(sbyte value) { return (sbyte)value; }
        public static sbyte ToSByte(byte value) { if (value > 127) throw Big("a signed byte"); return (sbyte)value; }
        public static sbyte ToSByte(short value) { if (value < -128 || value > 127) throw Big("a signed byte"); return (sbyte)value; }
        public static sbyte ToSByte(ushort value) { if (value > 127) throw Big("a signed byte"); return (sbyte)value; }
        public static sbyte ToSByte(int value) { if (value < -128 || value > 127) throw Big("a signed byte"); return (sbyte)value; }
        public static sbyte ToSByte(uint value) { if (value > 127) throw Big("a signed byte"); return (sbyte)value; }
        public static sbyte ToSByte(long value) { if (value < -128 || value > 127) throw Big("a signed byte"); return (sbyte)value; }
        public static sbyte ToSByte(ulong value) { if (value > (ulong)127) throw Big("a signed byte"); return (sbyte)value; }
        public static sbyte ToSByte(char value) { if (value > 127) throw Big("a signed byte"); return (sbyte)value; }
        public static sbyte ToSByte(object value) { return value == null ? (sbyte)0 : ((IConvertible)value).ToSByte(null); }
        public static sbyte ToSByte(object value, IFormatProvider provider) { return value == null ? (sbyte)0 : ((IConvertible)value).ToSByte(provider); }
        public static sbyte ToSByte(bool value) { return value ? (sbyte)1 : (sbyte)0; }
        public static sbyte ToSByte(float value) { return ToSByte((double)value); }
        public static sbyte ToSByte(double value) { double r = Math.Round(value); if (!(r >= -128.0 && r <= 127.0)) throw Big("a signed byte"); return (sbyte)r; }
        public static sbyte ToSByte(decimal value) { return (sbyte)decimal.Round(value, 0); }
        public static sbyte ToSByte(string value) { return value == null ? (sbyte)0 : sbyte.Parse(value, CultureInfo.CurrentCulture); }
        public static sbyte ToSByte(string value, IFormatProvider provider) { return value == null ? (sbyte)0 : sbyte.Parse(value, NumberStyles.Integer, provider); }
        public static sbyte ToSByte(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'SByte'."); }
        public static sbyte ToSByte(string value, int fromBase) { return (sbyte)Radix(value, fromBase, 8, true, "a signed byte"); }
        public static byte ToByte(sbyte value) { if (value < 0) throw Big("an unsigned byte"); return (byte)value; }
        public static byte ToByte(byte value) { return (byte)value; }
        public static byte ToByte(short value) { if (value < 0 || value > 255) throw Big("an unsigned byte"); return (byte)value; }
        public static byte ToByte(ushort value) { if (value > 255) throw Big("an unsigned byte"); return (byte)value; }
        public static byte ToByte(int value) { if (value < 0 || value > 255) throw Big("an unsigned byte"); return (byte)value; }
        public static byte ToByte(uint value) { if (value > 255) throw Big("an unsigned byte"); return (byte)value; }
        public static byte ToByte(long value) { if (value < 0 || value > 255) throw Big("an unsigned byte"); return (byte)value; }
        public static byte ToByte(ulong value) { if (value > (ulong)255) throw Big("an unsigned byte"); return (byte)value; }
        public static byte ToByte(char value) { if (value > 255) throw Big("an unsigned byte"); return (byte)value; }
        public static byte ToByte(object value) { return value == null ? (byte)0 : ((IConvertible)value).ToByte(null); }
        public static byte ToByte(object value, IFormatProvider provider) { return value == null ? (byte)0 : ((IConvertible)value).ToByte(provider); }
        public static byte ToByte(bool value) { return value ? (byte)1 : (byte)0; }
        public static byte ToByte(float value) { return ToByte((double)value); }
        public static byte ToByte(double value) { double r = Math.Round(value); if (!(r >= 0.0 && r <= 255.0)) throw Big("an unsigned byte"); return (byte)r; }
        public static byte ToByte(decimal value) { return (byte)decimal.Round(value, 0); }
        public static byte ToByte(string value) { return value == null ? (byte)0 : byte.Parse(value, CultureInfo.CurrentCulture); }
        public static byte ToByte(string value, IFormatProvider provider) { return value == null ? (byte)0 : byte.Parse(value, NumberStyles.Integer, provider); }
        public static byte ToByte(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'Byte'."); }
        public static byte ToByte(string value, int fromBase) { return (byte)Radix(value, fromBase, 8, false, "an unsigned byte"); }
        public static short ToInt16(sbyte value) { return (short)value; }
        public static short ToInt16(byte value) { return (short)value; }
        public static short ToInt16(short value) { return (short)value; }
        public static short ToInt16(ushort value) { if (value > 32767) throw Big("an Int16"); return (short)value; }
        public static short ToInt16(int value) { if (value < -32768 || value > 32767) throw Big("an Int16"); return (short)value; }
        public static short ToInt16(uint value) { if (value > 32767) throw Big("an Int16"); return (short)value; }
        public static short ToInt16(long value) { if (value < -32768 || value > 32767) throw Big("an Int16"); return (short)value; }
        public static short ToInt16(ulong value) { if (value > (ulong)32767) throw Big("an Int16"); return (short)value; }
        public static short ToInt16(char value) { if (value > 32767) throw Big("an Int16"); return (short)value; }
        public static short ToInt16(object value) { return value == null ? (short)0 : ((IConvertible)value).ToInt16(null); }
        public static short ToInt16(object value, IFormatProvider provider) { return value == null ? (short)0 : ((IConvertible)value).ToInt16(provider); }
        public static short ToInt16(bool value) { return value ? (short)1 : (short)0; }
        public static short ToInt16(float value) { return ToInt16((double)value); }
        public static short ToInt16(double value) { double r = Math.Round(value); if (!(r >= -32768.0 && r <= 32767.0)) throw Big("an Int16"); return (short)r; }
        public static short ToInt16(decimal value) { return (short)decimal.Round(value, 0); }
        public static short ToInt16(string value) { return value == null ? (short)0 : short.Parse(value, CultureInfo.CurrentCulture); }
        public static short ToInt16(string value, IFormatProvider provider) { return value == null ? (short)0 : short.Parse(value, NumberStyles.Integer, provider); }
        public static short ToInt16(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'Int16'."); }
        public static short ToInt16(string value, int fromBase) { return (short)Radix(value, fromBase, 16, true, "an Int16"); }
        public static ushort ToUInt16(sbyte value) { if (value < 0) throw Big("a UInt16"); return (ushort)value; }
        public static ushort ToUInt16(byte value) { return (ushort)value; }
        public static ushort ToUInt16(short value) { if (value < 0) throw Big("a UInt16"); return (ushort)value; }
        public static ushort ToUInt16(ushort value) { return (ushort)value; }
        public static ushort ToUInt16(int value) { if (value < 0 || value > 65535) throw Big("a UInt16"); return (ushort)value; }
        public static ushort ToUInt16(uint value) { if (value > 65535) throw Big("a UInt16"); return (ushort)value; }
        public static ushort ToUInt16(long value) { if (value < 0 || value > 65535) throw Big("a UInt16"); return (ushort)value; }
        public static ushort ToUInt16(ulong value) { if (value > (ulong)65535) throw Big("a UInt16"); return (ushort)value; }
        public static ushort ToUInt16(char value) { return (ushort)value; }
        public static ushort ToUInt16(object value) { return value == null ? (ushort)0 : ((IConvertible)value).ToUInt16(null); }
        public static ushort ToUInt16(object value, IFormatProvider provider) { return value == null ? (ushort)0 : ((IConvertible)value).ToUInt16(provider); }
        public static ushort ToUInt16(bool value) { return value ? (ushort)1 : (ushort)0; }
        public static ushort ToUInt16(float value) { return ToUInt16((double)value); }
        public static ushort ToUInt16(double value) { double r = Math.Round(value); if (!(r >= 0.0 && r <= 65535.0)) throw Big("a UInt16"); return (ushort)r; }
        public static ushort ToUInt16(decimal value) { return (ushort)decimal.Round(value, 0); }
        public static ushort ToUInt16(string value) { return value == null ? (ushort)0 : ushort.Parse(value, CultureInfo.CurrentCulture); }
        public static ushort ToUInt16(string value, IFormatProvider provider) { return value == null ? (ushort)0 : ushort.Parse(value, NumberStyles.Integer, provider); }
        public static ushort ToUInt16(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'UInt16'."); }
        public static ushort ToUInt16(string value, int fromBase) { return (ushort)Radix(value, fromBase, 16, false, "a UInt16"); }
        public static int ToInt32(sbyte value) { return (int)value; }
        public static int ToInt32(byte value) { return (int)value; }
        public static int ToInt32(short value) { return (int)value; }
        public static int ToInt32(ushort value) { return (int)value; }
        public static int ToInt32(int value) { return (int)value; }
        public static int ToInt32(uint value) { if (value > 2147483647) throw Big("an Int32"); return (int)value; }
        public static int ToInt32(long value) { if (value < -2147483648 || value > 2147483647) throw Big("an Int32"); return (int)value; }
        public static int ToInt32(ulong value) { if (value > (ulong)2147483647) throw Big("an Int32"); return (int)value; }
        public static int ToInt32(char value) { return (int)value; }
        public static int ToInt32(object value) { return value == null ? (int)0 : ((IConvertible)value).ToInt32(null); }
        public static int ToInt32(object value, IFormatProvider provider) { return value == null ? (int)0 : ((IConvertible)value).ToInt32(provider); }
        public static int ToInt32(bool value) { return value ? (int)1 : (int)0; }
        public static int ToInt32(float value) { return ToInt32((double)value); }
        public static int ToInt32(double value) { double r = Math.Round(value); if (!(r >= -2147483648.0 && r <= 2147483647.0)) throw Big("an Int32"); return (int)r; }
        public static int ToInt32(decimal value) { return (int)decimal.Round(value, 0); }
        public static int ToInt32(string value) { return value == null ? (int)0 : int.Parse(value, CultureInfo.CurrentCulture); }
        public static int ToInt32(string value, IFormatProvider provider) { return value == null ? (int)0 : int.Parse(value, NumberStyles.Integer, provider); }
        public static int ToInt32(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'Int32'."); }
        public static int ToInt32(string value, int fromBase) { return (int)Radix(value, fromBase, 32, true, "an Int32"); }
        public static uint ToUInt32(sbyte value) { if (value < 0) throw Big("a UInt32"); return (uint)value; }
        public static uint ToUInt32(byte value) { return (uint)value; }
        public static uint ToUInt32(short value) { if (value < 0) throw Big("a UInt32"); return (uint)value; }
        public static uint ToUInt32(ushort value) { return (uint)value; }
        public static uint ToUInt32(int value) { if (value < 0) throw Big("a UInt32"); return (uint)value; }
        public static uint ToUInt32(uint value) { return (uint)value; }
        public static uint ToUInt32(long value) { if (value < 0 || value > 4294967295L) throw Big("a UInt32"); return (uint)value; }
        public static uint ToUInt32(ulong value) { if (value > (ulong)4294967295L) throw Big("a UInt32"); return (uint)value; }
        public static uint ToUInt32(char value) { return (uint)value; }
        public static uint ToUInt32(object value) { return value == null ? (uint)0 : ((IConvertible)value).ToUInt32(null); }
        public static uint ToUInt32(object value, IFormatProvider provider) { return value == null ? (uint)0 : ((IConvertible)value).ToUInt32(provider); }
        public static uint ToUInt32(bool value) { return value ? (uint)1 : (uint)0; }
        public static uint ToUInt32(float value) { return ToUInt32((double)value); }
        public static uint ToUInt32(double value) { double r = Math.Round(value); if (!(r >= 0.0 && r <= 4294967295.0)) throw Big("a UInt32"); return (uint)r; }
        public static uint ToUInt32(decimal value) { return (uint)decimal.Round(value, 0); }
        public static uint ToUInt32(string value) { return value == null ? (uint)0 : uint.Parse(value, CultureInfo.CurrentCulture); }
        public static uint ToUInt32(string value, IFormatProvider provider) { return value == null ? (uint)0 : uint.Parse(value, NumberStyles.Integer, provider); }
        public static uint ToUInt32(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'UInt32'."); }
        public static uint ToUInt32(string value, int fromBase) { return (uint)Radix(value, fromBase, 32, false, "a UInt32"); }
        public static long ToInt64(sbyte value) { return (long)value; }
        public static long ToInt64(byte value) { return (long)value; }
        public static long ToInt64(short value) { return (long)value; }
        public static long ToInt64(ushort value) { return (long)value; }
        public static long ToInt64(int value) { return (long)value; }
        public static long ToInt64(uint value) { return (long)value; }
        public static long ToInt64(long value) { return (long)value; }
        public static long ToInt64(ulong value) { if (value > (ulong)9223372036854775807L) throw Big("an Int64"); return (long)value; }
        public static long ToInt64(char value) { return (long)value; }
        public static long ToInt64(object value) { return value == null ? (long)0 : ((IConvertible)value).ToInt64(null); }
        public static long ToInt64(object value, IFormatProvider provider) { return value == null ? (long)0 : ((IConvertible)value).ToInt64(provider); }
        public static long ToInt64(bool value) { return value ? (long)1 : (long)0; }
        public static long ToInt64(float value) { return ToInt64((double)value); }
        public static long ToInt64(double value) { double r = Math.Round(value); if (!(r >= -9.223372036854776e+18 && r < 9.223372036854776e+18)) throw Big("an Int64"); return (long)r; }
        public static long ToInt64(decimal value) { return (long)decimal.Round(value, 0); }
        public static long ToInt64(string value) { return value == null ? (long)0 : long.Parse(value, CultureInfo.CurrentCulture); }
        public static long ToInt64(string value, IFormatProvider provider) { return value == null ? (long)0 : long.Parse(value, NumberStyles.Integer, provider); }
        public static long ToInt64(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'Int64'."); }
        public static long ToInt64(string value, int fromBase) { return (long)Radix(value, fromBase, 64, true, "an Int64"); }
        public static ulong ToUInt64(sbyte value) { if (value < 0) throw Big("a UInt64"); return (ulong)value; }
        public static ulong ToUInt64(byte value) { return (ulong)value; }
        public static ulong ToUInt64(short value) { if (value < 0) throw Big("a UInt64"); return (ulong)value; }
        public static ulong ToUInt64(ushort value) { return (ulong)value; }
        public static ulong ToUInt64(int value) { if (value < 0) throw Big("a UInt64"); return (ulong)value; }
        public static ulong ToUInt64(uint value) { return (ulong)value; }
        public static ulong ToUInt64(long value) { if (value < 0) throw Big("a UInt64"); return (ulong)value; }
        public static ulong ToUInt64(ulong value) { return (ulong)value; }
        public static ulong ToUInt64(char value) { return (ulong)value; }
        public static ulong ToUInt64(object value) { return value == null ? (ulong)0 : ((IConvertible)value).ToUInt64(null); }
        public static ulong ToUInt64(object value, IFormatProvider provider) { return value == null ? (ulong)0 : ((IConvertible)value).ToUInt64(provider); }
        public static ulong ToUInt64(bool value) { return value ? (ulong)1 : (ulong)0; }
        public static ulong ToUInt64(float value) { return ToUInt64((double)value); }
        public static ulong ToUInt64(double value) { double r = Math.Round(value); if (!(r >= 0.0 && r < 1.8446744073709552e+19)) throw Big("a UInt64"); return (ulong)r; }
        public static ulong ToUInt64(decimal value) { return (ulong)decimal.Round(value, 0); }
        public static ulong ToUInt64(string value) { return value == null ? (ulong)0 : ulong.Parse(value, CultureInfo.CurrentCulture); }
        public static ulong ToUInt64(string value, IFormatProvider provider) { return value == null ? (ulong)0 : ulong.Parse(value, NumberStyles.Integer, provider); }
        public static ulong ToUInt64(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'UInt64'."); }
        public static ulong ToUInt64(string value, int fromBase) { return (ulong)Radix(value, fromBase, 64, false, "a UInt64"); }
        public static char ToChar(sbyte value) { if (value < 0) throw Big("a character"); return (char)value; }
        public static char ToChar(byte value) { return (char)value; }
        public static char ToChar(short value) { if (value < 0) throw Big("a character"); return (char)value; }
        public static char ToChar(ushort value) { return (char)value; }
        public static char ToChar(int value) { if (value < 0 || value > 65535) throw Big("a character"); return (char)value; }
        public static char ToChar(uint value) { if (value > 65535) throw Big("a character"); return (char)value; }
        public static char ToChar(long value) { if (value < 0 || value > 65535) throw Big("a character"); return (char)value; }
        public static char ToChar(ulong value) { if (value > (ulong)65535) throw Big("a character"); return (char)value; }
        public static char ToChar(char value) { return (char)value; }
        public static char ToChar(object value) { return value == null ? (char)0 : ((IConvertible)value).ToChar(null); }
        public static char ToChar(object value, IFormatProvider provider) { return value == null ? (char)0 : ((IConvertible)value).ToChar(provider); }
        public static char ToChar(string value) { return ToChar(value, null); }
        public static char ToChar(string value, IFormatProvider provider) { if (value == null) throw new ArgumentNullException("value"); if (value.Length != 1) throw new FormatException("String must be exactly one character long."); return value[0]; }
        public static char ToChar(bool value) { throw new InvalidCastException("Invalid cast from 'Boolean' to 'Char'."); }
        public static char ToChar(float value) { throw new InvalidCastException("Invalid cast from 'Single' to 'Char'."); }
        public static char ToChar(double value) { throw new InvalidCastException("Invalid cast from 'Double' to 'Char'."); }
        public static char ToChar(decimal value) { throw new InvalidCastException("Invalid cast from 'Decimal' to 'Char'."); }
        public static char ToChar(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'Char'."); }
        public static float ToSingle(sbyte value) { return (float)value; }
        public static float ToSingle(byte value) { return (float)value; }
        public static float ToSingle(short value) { return (float)value; }
        public static float ToSingle(ushort value) { return (float)value; }
        public static float ToSingle(int value) { return (float)value; }
        public static float ToSingle(uint value) { return (float)value; }
        public static float ToSingle(long value) { return (float)value; }
        public static float ToSingle(ulong value) { return (float)value; }
        public static float ToSingle(float value) { return (float)value; }
        public static float ToSingle(double value) { return (float)value; }
        public static float ToSingle(decimal value) { return (float)value; }
        public static float ToSingle(bool value) { return value ? 1 : 0; }
        public static float ToSingle(char value) { throw new InvalidCastException("Invalid cast from 'Char' to 'Single'."); }
        public static float ToSingle(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'Single'."); }
        public static float ToSingle(object value) { return value == null ? 0 : ((IConvertible)value).ToSingle(null); }
        public static float ToSingle(object value, IFormatProvider provider) { return value == null ? 0 : ((IConvertible)value).ToSingle(provider); }
        public static float ToSingle(string value) { return value == null ? 0 : float.Parse(value, CultureInfo.CurrentCulture); }
        public static float ToSingle(string value, IFormatProvider provider) { return value == null ? 0 : float.Parse(value, provider); }
        public static double ToDouble(sbyte value) { return (double)value; }
        public static double ToDouble(byte value) { return (double)value; }
        public static double ToDouble(short value) { return (double)value; }
        public static double ToDouble(ushort value) { return (double)value; }
        public static double ToDouble(int value) { return (double)value; }
        public static double ToDouble(uint value) { return (double)value; }
        public static double ToDouble(long value) { return (double)value; }
        public static double ToDouble(ulong value) { return (double)value; }
        public static double ToDouble(float value) { return (double)value; }
        public static double ToDouble(double value) { return (double)value; }
        public static double ToDouble(decimal value) { return (double)value; }
        public static double ToDouble(bool value) { return value ? 1 : 0; }
        public static double ToDouble(char value) { throw new InvalidCastException("Invalid cast from 'Char' to 'Double'."); }
        public static double ToDouble(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'Double'."); }
        public static double ToDouble(object value) { return value == null ? 0 : ((IConvertible)value).ToDouble(null); }
        public static double ToDouble(object value, IFormatProvider provider) { return value == null ? 0 : ((IConvertible)value).ToDouble(provider); }
        public static double ToDouble(string value) { return value == null ? 0 : double.Parse(value, CultureInfo.CurrentCulture); }
        public static double ToDouble(string value, IFormatProvider provider) { return value == null ? 0 : double.Parse(value, provider); }
        public static decimal ToDecimal(sbyte value) { return (decimal)value; }
        public static decimal ToDecimal(byte value) { return (decimal)value; }
        public static decimal ToDecimal(short value) { return (decimal)value; }
        public static decimal ToDecimal(ushort value) { return (decimal)value; }
        public static decimal ToDecimal(int value) { return (decimal)value; }
        public static decimal ToDecimal(uint value) { return (decimal)value; }
        public static decimal ToDecimal(long value) { return (decimal)value; }
        public static decimal ToDecimal(ulong value) { return (decimal)value; }
        public static decimal ToDecimal(float value) { return (decimal)value; }
        public static decimal ToDecimal(double value) { return (decimal)value; }
        public static decimal ToDecimal(decimal value) { return (decimal)value; }
        public static decimal ToDecimal(bool value) { return value ? 1 : 0; }
        public static decimal ToDecimal(char value) { throw new InvalidCastException("Invalid cast from 'Char' to 'Decimal'."); }
        public static decimal ToDecimal(DateTime value) { throw new InvalidCastException("Invalid cast from 'DateTime' to 'Decimal'."); }
        public static decimal ToDecimal(object value) { return value == null ? 0 : ((IConvertible)value).ToDecimal(null); }
        public static decimal ToDecimal(object value, IFormatProvider provider) { return value == null ? 0 : ((IConvertible)value).ToDecimal(provider); }
        public static decimal ToDecimal(string value) { return value == null ? 0 : decimal.Parse(value, CultureInfo.CurrentCulture); }
        public static decimal ToDecimal(string value, IFormatProvider provider) { return value == null ? 0 : decimal.Parse(value, provider); }
        public static bool ToBoolean(sbyte value) { return value != 0; }
        public static bool ToBoolean(byte value) { return value != 0; }
        public static bool ToBoolean(short value) { return value != 0; }
        public static bool ToBoolean(ushort value) { return value != 0; }
        public static bool ToBoolean(int value) { return value != 0; }
        public static bool ToBoolean(uint value) { return value != 0; }
        public static bool ToBoolean(long value) { return value != 0; }
        public static bool ToBoolean(ulong value) { return value != 0; }
        public static bool ToBoolean(float value) { return value != 0; }
        public static bool ToBoolean(double value) { return value != 0; }
        public static bool ToBoolean(decimal value) { return value != 0; }
        public static string ToString(sbyte value) { return value.ToString(); }
        public static string ToString(sbyte value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(byte value) { return value.ToString(); }
        public static string ToString(byte value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(short value) { return value.ToString(); }
        public static string ToString(short value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(ushort value) { return value.ToString(); }
        public static string ToString(ushort value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(int value) { return value.ToString(); }
        public static string ToString(int value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(uint value) { return value.ToString(); }
        public static string ToString(uint value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(long value) { return value.ToString(); }
        public static string ToString(long value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(ulong value) { return value.ToString(); }
        public static string ToString(ulong value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(float value) { return value.ToString(); }
        public static string ToString(float value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(double value) { return value.ToString(); }
        public static string ToString(double value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(decimal value) { return value.ToString(); }
        public static string ToString(decimal value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(DateTime value) { return value.ToString(); }
        public static string ToString(DateTime value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(bool value) { return value.ToString(); }
        public static string ToString(bool value, IFormatProvider provider) { return value.ToString(provider); }
        public static string ToString(char value) { return value.ToString(); }
        public static string ToString(char value, IFormatProvider provider) { return value.ToString(provider); }
    }
    public static unsafe class BitConverter {
        public static readonly bool IsLittleEndian = true;
        static byte[] Take(byte* p, int n) { byte[] r = new byte[n]; for (int i = 0; i < n; i++) r[i] = p[i]; return r; }
        public static byte[] GetBytes(bool value) { return new byte[] { value ? (byte)1 : (byte)0 }; }
        public static byte[] GetBytes(char value) { return Take((byte*)&value, 2); }
        public static byte[] GetBytes(short value) { return Take((byte*)&value, 2); }
        public static byte[] GetBytes(ushort value) { return Take((byte*)&value, 2); }
        public static byte[] GetBytes(int value) { return Take((byte*)&value, 4); }
        public static byte[] GetBytes(uint value) { return Take((byte*)&value, 4); }
        public static byte[] GetBytes(long value) { return Take((byte*)&value, 8); }
        public static byte[] GetBytes(ulong value) { return Take((byte*)&value, 8); }
        public static byte[] GetBytes(float value) { return Take((byte*)&value, 4); }
        public static byte[] GetBytes(double value) { return Take((byte*)&value, 8); }
        static void Check(byte[] v, int i, int n) {
            if (v == null) throw new ArgumentNullException("value");
            if ((uint)i >= (uint)v.Length) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (i > v.Length - n) throw new ArgumentException("Destination array is not long enough to copy all the items in the collection. Check array index and length.");
        }
        public static bool ToBoolean(byte[] value, int startIndex) { Check(value, startIndex, 1); return value[startIndex] != 0; }
        public static char ToChar(byte[] value, int startIndex) { return (char)ToInt16(value, startIndex); }
        public static short ToInt16(byte[] value, int startIndex) { Check(value, startIndex, 2); fixed (byte* p = &value[startIndex]) return *(short*)p; }
        public static ushort ToUInt16(byte[] value, int startIndex) { return (ushort)ToInt16(value, startIndex); }
        public static int ToInt32(byte[] value, int startIndex) { Check(value, startIndex, 4); fixed (byte* p = &value[startIndex]) return *(int*)p; }
        public static uint ToUInt32(byte[] value, int startIndex) { return (uint)ToInt32(value, startIndex); }
        public static long ToInt64(byte[] value, int startIndex) { Check(value, startIndex, 8); fixed (byte* p = &value[startIndex]) return *(long*)p; }
        public static ulong ToUInt64(byte[] value, int startIndex) { return (ulong)ToInt64(value, startIndex); }
        public static float ToSingle(byte[] value, int startIndex) { int v = ToInt32(value, startIndex); return *(float*)&v; }
        public static double ToDouble(byte[] value, int startIndex) { long v = ToInt64(value, startIndex); return *(double*)&v; }
        public static long DoubleToInt64Bits(double value) { return *(long*)&value; }
        public static double Int64BitsToDouble(long value) { return *(double*)&value; }
        public static string ToString(byte[] value) { if (value == null) throw new ArgumentNullException("value"); return ToString(value, 0, value.Length); }
        public static string ToString(byte[] value, int startIndex) { return ToString(value, startIndex, value.Length - startIndex); }
        public static string ToString(byte[] value, int startIndex, int length) {
            if (value == null) throw new ArgumentNullException("value");
            if (startIndex < 0 || startIndex >= value.Length && startIndex > 0) throw new ArgumentOutOfRangeException("startIndex", "StartIndex cannot be less than zero.");
            if (length < 0) throw new ArgumentOutOfRangeException("length", "Value must be positive.");
            if (startIndex > value.Length - length) throw new ArgumentException("Destination array is not long enough to copy all the items in the collection. Check array index and length.");
            if (length == 0) return "";
            string r = string.FastAlloc(length * 3 - 1);
            fixed (char* p = r)
                for (int i = 0; i < length; i++) {
                    int b = value[startIndex + i];
                    p[i * 3] = Hex(b >> 4);
                    p[i * 3 + 1] = Hex(b & 15);
                    if (i + 1 < length) p[i * 3 + 2] = '-';
                }
            return r;
        }
        static char Hex(int v) { return (char)(v < 10 ? '0' + v : 'A' + v - 10); }
    }
}
