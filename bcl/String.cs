// 글자. 물건의 +8에 길이, +12부터 두 바이트 글자가 이어지고 끝에 0이 하나 더 있다.
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Text;

namespace System {
    public enum StringComparison { CurrentCulture, CurrentCultureIgnoreCase, InvariantCulture, InvariantCultureIgnoreCase, Ordinal, OrdinalIgnoreCase }
    [Flags] public enum StringSplitOptions { None = 0, RemoveEmptyEntries = 1 }

    [Serializable] public sealed unsafe class String : IComparable, ICloneable, IConvertible, IEnumerable, IComparable<string>, IEnumerable<char>, IEquatable<string> {
        public string Trim(char trimChar) { return Cut(new[] { trimChar }, true, true); } public string TrimStart(char trimChar) { return Cut(new[] { trimChar }, true, false); } public string TrimEnd(char trimChar) { return Cut(new[] { trimChar }, false, true); } public string TrimStart() { return Cut(null, true, false); } public string TrimEnd() { return Cut(null, false, true); }
        public string[] Split(char separator, StringSplitOptions options = StringSplitOptions.None) { return Split(new[] { separator }, int.MaxValue, options); } public string[] Split(char separator, int count, StringSplitOptions options = StringSplitOptions.None) { return Split(new[] { separator }, count, options); } public string[] Split(string separator, StringSplitOptions options = StringSplitOptions.None) { return Split(new[] { separator ?? "" }, int.MaxValue, options); } public string[] Split(string separator, int count, StringSplitOptions options = StringSplitOptions.None) { return Split(new[] { separator ?? "" }, count, options); }

        int _len;
        char _first;
        public static readonly string Empty = "";
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern string FastAlloc(int n);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern string Intern(string str);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern string IsInterned(string str);

        // new string(...)은 본체가 같은 인자를 받는 Ctor로 바꿔 부른다(compile.rs의 new_obj)
        public extern String(char* value);
        public extern String(char* value, int startIndex, int length);
        public extern String(sbyte* value);
        public extern String(sbyte* value, int startIndex, int length);
        public extern String(sbyte* value, int startIndex, int length, Encoding enc);
        public extern String(char[] value);
        public extern String(char[] value, int startIndex, int length);
        public extern String(char c, int count);
        static string Ctor(char* p) { if (p == null) return ""; int n = 0; while (p[n] != 0) n++; return Ctor(p, 0, n); }
        static string Ctor(char* p, int startIndex, int length) {
            if (length < 0) throw new ArgumentOutOfRangeException("length", "Length cannot be less than zero.");
            if (length == 0) return "";
            string s = FastAlloc(length);
            fixed (char* q = s) Copy(q, p + startIndex, length);
            return s;
        }
        static string Ctor(sbyte* p) { if (p == null) return ""; int n = 0; while (p[n] != 0) n++; return Ctor(p, 0, n); }
        static string Ctor(sbyte* p, int startIndex, int length) { return Ctor(p, startIndex, length, null); }
        static string Ctor(sbyte* p, int startIndex, int length, Encoding enc) {
            byte[] b = new byte[length];
            for (int i = 0; i < length; i++) b[i] = (byte)p[startIndex + i];
            return (enc ?? Encoding.Default).GetString(b);
        }
        static string Ctor(char[] value) { return value == null || value.Length == 0 ? "" : Ctor(value, 0, value.Length); }
        static string Ctor(char[] value, int startIndex, int length) {
            if (value == null) throw new ArgumentNullException("value");
            if (startIndex < 0) throw new ArgumentOutOfRangeException("startIndex", "StartIndex cannot be less than zero.");
            if (length < 0) throw new ArgumentOutOfRangeException("length", "Length cannot be less than zero.");
            if (startIndex > value.Length - length) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (length == 0) return "";
            fixed (char* p = value) return Ctor(p, startIndex, length);
        }
        static string Ctor(char c, int count) {
            if (count < 0) throw new ArgumentOutOfRangeException("count", "'count' must be non-negative.");
            if (count == 0) return "";
            string s = FastAlloc(count);
            fixed (char* p = s) for (int i = 0; i < count; i++) p[i] = c;
            return s;
        }
        internal static void Copy(char* to, char* from, int n) {
            if (n > 24) { Buffer.Move((byte*)to, (byte*)from, n * 2); return; }
            for (int i = 0; i < n; i++) to[i] = from[i];
        }

        // 이 둘은 부르지 않고 명령 하나로 바뀐다(compile.rs의 inline)
        public extern int Length { [MethodImpl(MethodImplOptions.InternalCall)] get; }
        [IndexerName("Chars")] public extern char this[int index] { [MethodImpl(MethodImplOptions.InternalCall)] get; }

        // ---- 견주기 ----

        public override bool Equals(object obj) { return Equals(this, obj as string); }
        public bool Equals(string value) { return Equals(this, value); }
        public static bool Equals(string a, string b) {
            if ((object)a == (object)b) return true;
            if ((object)a == null || (object)b == null || a.Length != b.Length) return false;
            fixed (char* p = a) fixed (char* q = b) {
                int n = a.Length, i = 0;
                for (; i + 1 < n; i += 2) if (*(int*)(p + i) != *(int*)(q + i)) return false;
                return i >= n || p[i] == q[i];
            }
        }
        public static bool operator ==(string a, string b) { return Equals(a, b); }
        public static bool operator !=(string a, string b) { return !Equals(a, b); }
        static Exception BadComparison() { return new ArgumentException("The string comparison type passed in is currently not supported.", "comparisonType"); }
        public bool Equals(string value, StringComparison comparisonType) { return Equals(this, value, comparisonType); }
        public static bool Equals(string a, string b, StringComparison comparisonType) {
            if ((uint)comparisonType > 5) throw BadComparison();
            if ((object)a == (object)b) return true;
            if ((object)a == null || (object)b == null) return false;
            if (comparisonType == StringComparison.Ordinal) return Equals(a, b);
            if (comparisonType == StringComparison.OrdinalIgnoreCase) return a.Length == b.Length && CompareOrdinal(a, 0, b, 0, a.Length, true) == 0;
            return Compare(a, b, comparisonType) == 0;
        }
        public override int GetHashCode() {
            fixed (char* p = this) {
                int a = 5381, b = 5381;
                for (int i = 0; i < Length; i += 2) {
                    a = (a << 5) + a ^ p[i];
                    b = (b << 5) + b ^ p[i + 1];
                }
                return a + b * 1566083941;
            }
        }
        public static int CompareOrdinal(string a, string b) {
            if ((object)a == (object)b) return 0;
            if ((object)a == null) return -1;
            if ((object)b == null) return 1;
            return CompareOrdinal(a, 0, b, 0, Math.Max(a.Length, b.Length), false);
        }
        public static int CompareOrdinal(string strA, int indexA, string strB, int indexB, int length) {
            if (strA == null || strB == null) return strA == strB ? 0 : strA == null ? -1 : 1;
            return CompareOrdinal(strA, indexA, strB, indexB, length, false);
        }
        internal static int CompareOrdinal(string a, int i, string b, int j, int n, bool ignoreCase) {
            int x = Math.Min(n, a.Length - i), y = Math.Min(n, b.Length - j), m = Math.Min(x, y);
            fixed (char* p = a) fixed (char* q = b)
                for (int k = 0; k < m; k++) {
                    char c = p[i + k], d = q[j + k];
                    if (c == d) continue;
                    if (ignoreCase) {
                        c = char.ToUpperInvariant(c);
                        d = char.ToUpperInvariant(d);
                        if (c == d) continue;
                    }
                    return c - d;
                }
            return x - y;
        }
        public static int Compare(string a, string b) { return CultureInfo.CurrentCulture.CompareInfo.Compare(a, b, CompareOptions.None); }
        public static int Compare(string a, string b, bool ignoreCase) { return CultureInfo.CurrentCulture.CompareInfo.Compare(a, b, ignoreCase ? CompareOptions.IgnoreCase : CompareOptions.None); }
        public static int Compare(string a, string b, bool ignoreCase, CultureInfo culture) { if (culture == null) throw new ArgumentNullException("culture"); return culture.CompareInfo.Compare(a, b, ignoreCase ? CompareOptions.IgnoreCase : CompareOptions.None); }
        public static int Compare(string a, string b, CultureInfo culture, CompareOptions options) { if (culture == null) throw new ArgumentNullException("culture"); return culture.CompareInfo.Compare(a, b, options); }
        public static int Compare(string a, string b, StringComparison comparisonType) {
            switch (comparisonType) {
                case StringComparison.CurrentCulture: case StringComparison.InvariantCulture: return Compare(a, b);
                case StringComparison.CurrentCultureIgnoreCase: case StringComparison.InvariantCultureIgnoreCase: return Compare(a, b, true);
                case StringComparison.Ordinal: return CompareOrdinal(a, b);
                case StringComparison.OrdinalIgnoreCase:
                    if (a == null || b == null) return a == b ? 0 : a == null ? -1 : 1;
                    return CompareOrdinal(a, 0, b, 0, Math.Max(a.Length, b.Length), true);
            }
            throw BadComparison();
        }
        static string Part(string s, int i, int n) { return s == null ? null : s.Substring(i, Math.Min(n, s.Length - i)); }
        public static int Compare(string a, int i, string b, int j, int length) { return Compare(Part(a, i, length), Part(b, j, length)); }
        public static int Compare(string a, int i, string b, int j, int length, bool ignoreCase) { return Compare(Part(a, i, length), Part(b, j, length), ignoreCase); }
        public static int Compare(string a, int i, string b, int j, int length, bool ignoreCase, CultureInfo culture) { return Compare(Part(a, i, length), Part(b, j, length), ignoreCase, culture); } public static int Compare(string a, int i, string b, int j, int length, CultureInfo culture, CompareOptions options) { return Compare(Part(a, i, length), Part(b, j, length), culture, options); }
        public static int Compare(string a, int i, string b, int j, int length, StringComparison comparisonType) { return Compare(Part(a, i, length), Part(b, j, length), comparisonType); }
        public int CompareTo(object value) {
            if (value == null) return 1;
            string s = value as string;
            if (s == null) throw new ArgumentException("Object must be of type String.");
            return Compare(this, s);
        }
        public int CompareTo(string strB) { return Compare(this, strB); }

        // ---- 찾기 ----

        public bool Contains(string value) { return IndexOf(value, StringComparison.Ordinal) >= 0; }
        public bool StartsWith(string value) { return StartsWith(value, StringComparison.CurrentCulture); }
        public bool StartsWith(string value, bool ignoreCase, CultureInfo culture) { return StartsWith(value, ignoreCase ? StringComparison.CurrentCultureIgnoreCase : StringComparison.CurrentCulture); }
        public bool StartsWith(string value, StringComparison comparisonType) {
            if (value == null) throw new ArgumentNullException("value");
            if ((uint)comparisonType > 5) throw BadComparison();
            return value.Length <= Length && CompareOrdinal(this, 0, value, 0, value.Length, ((int)comparisonType & 1) != 0) == 0;
        }
        public bool EndsWith(string value) { return EndsWith(value, StringComparison.CurrentCulture); }
        public bool EndsWith(string value, bool ignoreCase, CultureInfo culture) { return EndsWith(value, ignoreCase ? StringComparison.CurrentCultureIgnoreCase : StringComparison.CurrentCulture); }
        public bool EndsWith(string value, StringComparison comparisonType) {
            if (value == null) throw new ArgumentNullException("value");
            if ((uint)comparisonType > 5) throw BadComparison();
            return value.Length <= Length && CompareOrdinal(this, Length - value.Length, value, 0, value.Length, ((int)comparisonType & 1) != 0) == 0;
        }
        public int IndexOf(char value) { return IndexOf(value, 0, Length); }
        public int IndexOf(char value, int startIndex) { return IndexOf(value, startIndex, Length - startIndex); }
        void CheckRange(int startIndex, int count) {
            if (startIndex < 0 || startIndex > Length) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (count < 0 || startIndex > Length - count) throw new ArgumentOutOfRangeException("count", "Count must be positive and count must refer to a location within the string/array/collection.");
        }
        public int IndexOf(char value, int startIndex, int count) {
            CheckRange(startIndex, count);
            fixed (char* p = this) for (int i = startIndex, e = startIndex + count; i < e; i++) if (p[i] == value) return i;
            return -1;
        }
        public int IndexOf(string value) { return IndexOf(value, 0, Length, StringComparison.CurrentCulture); }
        public int IndexOf(string value, int startIndex) { return IndexOf(value, startIndex, Length - startIndex, StringComparison.CurrentCulture); }
        public int IndexOf(string value, int startIndex, int count) { return IndexOf(value, startIndex, count, StringComparison.CurrentCulture); }
        public int IndexOf(string value, StringComparison comparisonType) { return IndexOf(value, 0, Length, comparisonType); }
        public int IndexOf(string value, int startIndex, StringComparison comparisonType) { return IndexOf(value, startIndex, Length - startIndex, comparisonType); }
        public int IndexOf(string value, int startIndex, int count, StringComparison comparisonType) {
            if (value == null) throw new ArgumentNullException("value");
            CheckRange(startIndex, count);
            if ((uint)comparisonType > 5) throw BadComparison();
            if (value.Length == 0) return startIndex;
            bool fold = ((int)comparisonType & 1) != 0;
            char a = value[0];
            int n = value.Length;
            fixed (char* p = this)
                for (int i = startIndex, e = startIndex + count - n; i <= e; i++)
                    if ((fold || p[i] == a) && CompareOrdinal(this, i, value, 0, n, fold) == 0) return i;
            return -1;
        }
        public int IndexOfAny(char[] anyOf) { return IndexOfAny(anyOf, 0, Length); }
        public int IndexOfAny(char[] anyOf, int startIndex) { return IndexOfAny(anyOf, startIndex, Length - startIndex); }
        public int IndexOfAny(char[] anyOf, int startIndex, int count) {
            if (anyOf == null) throw new ArgumentNullException("anyOf");
            CheckRange(startIndex, count);
            for (int i = startIndex; i < startIndex + count; i++) if (Array.IndexOf(anyOf, this[i]) >= 0) return i;
            return -1;
        }
        public int LastIndexOf(char value) { return LastIndexOf(value, Length - 1, Length); }
        public int LastIndexOf(char value, int startIndex) { return LastIndexOf(value, startIndex, startIndex + 1); }
        public int LastIndexOf(char value, int startIndex, int count) {
            if (Length == 0) return -1;
            if ((uint)startIndex >= (uint)Length) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (count < 0 || startIndex - count + 1 < 0) throw new ArgumentOutOfRangeException("count", "Count must be positive and count must refer to a location within the string/array/collection.");
            for (int i = startIndex; i > startIndex - count; i--) if (this[i] == value) return i;
            return -1;
        }
        public int LastIndexOf(string value) { return LastIndexOf(value, Length - 1, Length, StringComparison.CurrentCulture); }
        public int LastIndexOf(string value, int startIndex) { return LastIndexOf(value, startIndex, startIndex + 1, StringComparison.CurrentCulture); }
        public int LastIndexOf(string value, int startIndex, int count) { return LastIndexOf(value, startIndex, count, StringComparison.CurrentCulture); }
        public int LastIndexOf(string value, StringComparison comparisonType) { return LastIndexOf(value, Length - 1, Length, comparisonType); }
        public int LastIndexOf(string value, int startIndex, StringComparison comparisonType) { return LastIndexOf(value, startIndex, startIndex + 1, comparisonType); }
        public int LastIndexOf(string value, int startIndex, int count, StringComparison comparisonType) {
            if (value == null) throw new ArgumentNullException("value");
            if (Length == 0) return value.Length == 0 ? 0 : -1;
            if (startIndex < 0 || startIndex > Length) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (startIndex == Length) { startIndex--; if (count > 0) count--; }
            if (count < 0 || startIndex - count + 1 < 0) throw new ArgumentOutOfRangeException("count", "Count must be positive and count must refer to a location within the string/array/collection.");
            if (value.Length == 0) return startIndex;
            bool fold = ((int)comparisonType & 1) != 0;
            for (int i = startIndex - value.Length + 1; i >= startIndex - count + 1; i--) if (CompareOrdinal(this, i, value, 0, value.Length, fold) == 0) return i;
            return -1;
        }
        public int LastIndexOfAny(char[] anyOf) { return LastIndexOfAny(anyOf, Length - 1, Length); }
        public int LastIndexOfAny(char[] anyOf, int startIndex) { return LastIndexOfAny(anyOf, startIndex, startIndex + 1); }
        public int LastIndexOfAny(char[] anyOf, int startIndex, int count) {
            if (anyOf == null) throw new ArgumentNullException("anyOf");
            for (int i = startIndex; i > startIndex - count && i >= 0; i--) if (Array.IndexOf(anyOf, this[i]) >= 0) return i;
            return -1;
        }

        // ---- 자르고 붙이기 ----

        public string Substring(int startIndex) { return Substring(startIndex, Length - startIndex); }
        public string Substring(int startIndex, int length) {
            if (startIndex < 0) throw new ArgumentOutOfRangeException("startIndex", "StartIndex cannot be less than zero.");
            if (startIndex > Length) throw new ArgumentOutOfRangeException("startIndex", "startIndex cannot be larger than length of string.");
            if (length < 0) throw new ArgumentOutOfRangeException("length", "Length cannot be less than zero.");
            if (startIndex > Length - length) throw new ArgumentOutOfRangeException("length", "Index and length must refer to a location within the string.");
            if (length == 0) return "";
            if (length == Length) return this;
            fixed (char* p = this) return Ctor(p, startIndex, length);
        }
        public static string Concat(string a, string b) {
            if (IsNullOrEmpty(a)) return b ?? "";
            if (IsNullOrEmpty(b)) return a;
            string s = FastAlloc(checked(a.Length + b.Length));
            fixed (char* p = s) {
                fixed (char* q = a) Copy(p, q, a.Length);
                fixed (char* q = b) Copy(p + a.Length, q, b.Length);
            }
            return s;
        }
        public static string Concat(string a, string b, string c) { return Concat(new string[] { a, b, c }); }
        public static string Concat(string a, string b, string c, string d) { return Concat(new string[] { a, b, c, d }); }
        public static string Concat(params string[] values) { if (values == null) throw new ArgumentNullException("values"); return Join("", values, 0, values.Length); }
        public static string Concat(object a) { return a == null ? "" : a.ToString() ?? ""; }
        public static string Concat(object a, object b) { return Concat(Concat(a), Concat(b)); }
        public static string Concat(object a, object b, object c) { return Concat(Concat(a), Concat(b), Concat(c)); }
        public static string Concat(object a, object b, object c, object d) { return Concat(Concat(a), Concat(b), Concat(c), Concat(d)); }
        public static string Concat(params object[] args) {
            if (args == null) throw new ArgumentNullException("args");
            string[] s = new string[args.Length];
            for (int i = 0; i < s.Length; i++) s[i] = Concat(args[i]);
            return Concat(s);
        }
        public static string Concat<T>(IEnumerable<T> values) { return Join("", values); }
        public static string Concat(IEnumerable<string> values) { return Join("", values); }
        public static string Join(string separator, params string[] value) { if (value == null) throw new ArgumentNullException("value"); return Join(separator, value, 0, value.Length); }
        public static string Join(string separator, string[] value, int startIndex, int count) {
            if (value == null) throw new ArgumentNullException("value");
            if (startIndex < 0) throw new ArgumentOutOfRangeException("startIndex", "StartIndex cannot be less than zero.");
            if (count < 0) throw new ArgumentOutOfRangeException("count", "Count cannot be less than zero.");
            if (startIndex > value.Length - count) throw new ArgumentOutOfRangeException("startIndex", "Index and count must refer to a location within the buffer.");
            if (separator == null) separator = "";
            int n = count == 0 ? 0 : (count - 1) * separator.Length;
            for (int i = 0; i < count; i++) if (value[startIndex + i] != null) n = checked(n + value[startIndex + i].Length);
            if (n == 0) return "";
            string s = FastAlloc(n);
            fixed (char* p = s) fixed (char* g = separator) {
                char* to = p;
                for (int i = 0; i < count; i++) {
                    if (i > 0) { Copy(to, g, separator.Length); to += separator.Length; }
                    string v = value[startIndex + i];
                    if (v == null) continue;
                    fixed (char* q = v) Copy(to, q, v.Length);
                    to += v.Length;
                }
            }
            return s;
        }
        public static string Join(string separator, params object[] values) {
            if (values == null) throw new ArgumentNullException("values");
            // 첫 칸이 null이면 빈 글자가 되는 것은 .NET Framework의 오래된 버릇이다
            if (values.Length == 0 || values[0] == null) return "";
            string[] s = new string[values.Length];
            for (int i = 0; i < s.Length; i++) s[i] = Concat(values[i]);
            return Join(separator, s);
        }
        public static string Join<T>(string separator, IEnumerable<T> values) {
            if (values == null) throw new ArgumentNullException("values");
            StringBuilder b = new StringBuilder();
            bool first = true;
            foreach (T v in values) {
                if (!first) b.Append(separator);
                first = false;
                if (v != null) b.Append(v.ToString());
            }
            return b.ToString();
        }
        public static string Join(string separator, IEnumerable<string> values) { return Join<string>(separator, values); }
        public string Insert(int startIndex, string value) {
            if (value == null) throw new ArgumentNullException("value");
            if (startIndex < 0 || startIndex > Length) throw new ArgumentOutOfRangeException("startIndex");
            return Concat(Substring(0, startIndex), value, Substring(startIndex));
        }
        public string Remove(int startIndex) {
            if (startIndex < 0) throw new ArgumentOutOfRangeException("startIndex", "StartIndex cannot be less than zero.");
            if (startIndex >= Length) throw new ArgumentOutOfRangeException("startIndex", "startIndex must be less than length of string.");
            return Substring(0, startIndex);
        }
        public string Remove(int startIndex, int count) {
            if (startIndex < 0) throw new ArgumentOutOfRangeException("startIndex", "StartIndex cannot be less than zero.");
            if (count < 0) throw new ArgumentOutOfRangeException("count", "Count cannot be less than zero.");
            if (count > Length - startIndex) throw new ArgumentOutOfRangeException("count", "Index and count must refer to a location within the string.");
            return Concat(Substring(0, startIndex), Substring(startIndex + count));
        }
        public string Replace(char oldChar, char newChar) {
            int i = IndexOf(oldChar);
            if (i < 0 || oldChar == newChar) return this;
            string s = FastAlloc(Length);
            fixed (char* p = this) fixed (char* q = s) for (int j = 0; j < Length; j++) q[j] = p[j] == oldChar ? newChar : p[j];
            return s;
        }
        public string Replace(string oldValue, string newValue) {
            if (oldValue == null) throw new ArgumentNullException("oldValue");
            if (oldValue.Length == 0) throw new ArgumentException("String cannot be of zero length.", "oldValue");
            int i = IndexOf(oldValue, StringComparison.Ordinal);
            if (i < 0) return this;
            StringBuilder b = new StringBuilder(Length);
            int from = 0;
            while (i >= 0) {
                b.Append(this, from, i - from).Append(newValue);
                from = i + oldValue.Length;
                i = IndexOf(oldValue, from, StringComparison.Ordinal);
            }
            return b.Append(this, from, Length - from).ToString();
        }
        public string PadLeft(int totalWidth) { return PadLeft(totalWidth, ' '); }
        public string PadLeft(int totalWidth, char paddingChar) {
            if (totalWidth < 0) throw new ArgumentOutOfRangeException("totalWidth", "Non-negative number required.");
            return totalWidth <= Length ? this : Concat(new string(paddingChar, totalWidth - Length), this);
        }
        public string PadRight(int totalWidth) { return PadRight(totalWidth, ' '); }
        public string PadRight(int totalWidth, char paddingChar) {
            if (totalWidth < 0) throw new ArgumentOutOfRangeException("totalWidth", "Non-negative number required.");
            return totalWidth <= Length ? this : Concat(this, new string(paddingChar, totalWidth - Length));
        }
        string Cut(char[] set, bool head, bool tail) {
            int a = 0, b = Length;
            bool space = set == null || set.Length == 0;
            if (head) while (a < b && (space ? char.IsWhiteSpace(this[a]) : Array.IndexOf(set, this[a]) >= 0)) a++;
            if (tail) while (b > a && (space ? char.IsWhiteSpace(this[b - 1]) : Array.IndexOf(set, this[b - 1]) >= 0)) b--;
            return Substring(a, b - a);
        }
        public string Trim() { return Cut(null, true, true); }
        public string Trim(params char[] trimChars) { return Cut(trimChars, true, true); }
        public string TrimStart(params char[] trimChars) { return Cut(trimChars, true, false); }
        public string TrimEnd(params char[] trimChars) { return Cut(trimChars, false, true); }
        public string ToUpper() { return ToUpperInvariant(); }
        public string ToUpper(CultureInfo culture) { return ToUpperInvariant(); }
        public string ToLower() { return ToLowerInvariant(); }
        public string ToLower(CultureInfo culture) { return ToLowerInvariant(); }
        public string ToUpperInvariant() {
            if (Length == 0) return this;
            string s = FastAlloc(Length);
            fixed (char* p = this) fixed (char* q = s) for (int i = 0; i < Length; i++) q[i] = char.ToUpperInvariant(p[i]);
            return s;
        }
        public string ToLowerInvariant() {
            if (Length == 0) return this;
            string s = FastAlloc(Length);
            fixed (char* p = this) fixed (char* q = s) for (int i = 0; i < Length; i++) q[i] = char.ToLowerInvariant(p[i]);
            return s;
        }
        public string[] Split(params char[] separator) { return Split(separator, int.MaxValue, StringSplitOptions.None); }
        public string[] Split(char[] separator, int count) { return Split(separator, count, StringSplitOptions.None); }
        public string[] Split(char[] separator, StringSplitOptions options) { return Split(separator, int.MaxValue, options); }
        public string[] Split(char[] separator, int count, StringSplitOptions options) {
            bool space = separator == null || separator.Length == 0;
            return Split(count, options, (int i, out int n) => { n = 1; char c = this[i]; return space ? char.IsWhiteSpace(c) : Array.IndexOf(separator, c) >= 0; });
        }
        public string[] Split(string[] separator, StringSplitOptions options) { return Split(separator, int.MaxValue, options); }
        public string[] Split(string[] separator, int count, StringSplitOptions options) {
            if (separator == null || separator.Length == 0) return Split((char[])null, count, options);
            return Split(count, options, (int i, out int n) => {
                foreach (string s in separator)
                    if (!IsNullOrEmpty(s) && s.Length <= Length - i && this[i] == s[0] && CompareOrdinal(this, i, s, 0, s.Length) == 0) { n = s.Length; return true; }
                n = 0;
                return false;
            });
        }
        delegate bool Mark(int i, out int n);
        string[] Split(int count, StringSplitOptions options, Mark mark) {
            if (count < 0) throw new ArgumentOutOfRangeException("count", "Count cannot be less than zero.");
            if ((uint)options > 1) throw new ArgumentException("Illegal enum value: " + (int)options + ".");
            bool drop = options == StringSplitOptions.RemoveEmptyEntries;
            List<string> r = new List<string>();
            if (count == 0 || drop && Length == 0) return new string[0];
            int from = 0, i = 0;
            while (i < Length && r.Count < count - 1) {
                int n;
                if (!mark(i, out n)) { i++; continue; }
                if (!drop || i > from) r.Add(Substring(from, i - from));
                from = i += n;
            }
            if (drop && r.Count == count - 1) {
                // 마지막 하나를 담기 전에 앞쪽의 구분자는 건너뛴다
                int n;
                while (from < Length && mark(from, out n)) from += n;
            }
            if (!drop || from < Length) r.Add(Substring(from));
            return r.ToArray();
        }

        // ---- 모양 갖추기 ----

        public static string Format(string format, object arg0) { return Format(null, format, new object[] { arg0 }); }
        public static string Format(string format, object arg0, object arg1) { return Format(null, format, new object[] { arg0, arg1 }); }
        public static string Format(string format, object arg0, object arg1, object arg2) { return Format(null, format, new object[] { arg0, arg1, arg2 }); }
        public static string Format(string format, params object[] args) { return Format(null, format, args); }
        public static string Format(IFormatProvider provider, string format, object arg0) { return Format(provider, format, new object[] { arg0 }); }
        public static string Format(IFormatProvider provider, string format, object arg0, object arg1) { return Format(provider, format, new object[] { arg0, arg1 }); }
        public static string Format(IFormatProvider provider, string format, object arg0, object arg1, object arg2) { return Format(provider, format, new object[] { arg0, arg1, arg2 }); }
        public static string Format(IFormatProvider provider, string format, params object[] args) {
            if (format == null || args == null) throw new ArgumentNullException(format == null ? "format" : "args");
            return new StringBuilder(format.Length + args.Length * 8).AppendFormat(provider, format, args).ToString();
        }
        public static bool IsNullOrEmpty(string value) { return (object)value == null || value.Length == 0; }
        public static bool IsNullOrWhiteSpace(string value) {
            if (value == null) return true;
            for (int i = 0; i < value.Length; i++) if (!char.IsWhiteSpace(value[i])) return false;
            return true;
        }
        public static string Copy(string str) { if (str == null) throw new ArgumentNullException("str"); fixed (char* p = str) return str.Length == 0 ? "" : Ctor(p, 0, str.Length); }
        public void CopyTo(int sourceIndex, char[] destination, int destinationIndex, int count) {
            if (destination == null) throw new ArgumentNullException("destination");
            if (count < 0) throw new ArgumentOutOfRangeException("count", "Count cannot be less than zero.");
            if (sourceIndex < 0 || count > Length - sourceIndex) throw new ArgumentOutOfRangeException("sourceIndex", "Index and count must refer to a location within the string.");
            if (destinationIndex < 0 || destinationIndex > destination.Length - count) throw new ArgumentOutOfRangeException("destinationIndex", "Index and count must refer to a location within the string.");
            fixed (char* p = this) fixed (char* q = destination) Copy(q + destinationIndex, p + sourceIndex, count);
        }
        public char[] ToCharArray() { return ToCharArray(0, Length); }
        public char[] ToCharArray(int startIndex, int length) { char[] r = new char[length]; CopyTo(startIndex, r, 0, length); return r; }
        public object Clone() { return this; }
        public override string ToString() { return this; }
        public string ToString(IFormatProvider provider) { return this; }
        public bool IsNormalized() { return Normalize() == this; }
        public bool IsNormalized(NormalizationForm form) { return Normalize(form) == this; }
        [MethodImpl(MethodImplOptions.InternalCall)] static extern string Normal(string s, int form);
        public string Normalize() { return Normalize(NormalizationForm.FormC); }
        public string Normalize(NormalizationForm form) { string r = Normal(this, (int)form); if (r == null) throw new ArgumentException("Invalid Unicode code point found at index 0.", "strInput"); return r; }
        public CharEnumerator GetEnumerator() { return new CharEnumerator(this); }
        IEnumerator IEnumerable.GetEnumerator() { return new CharEnumerator(this); }
        IEnumerator<char> IEnumerable<char>.GetEnumerator() { return new CharEnumerator(this); }
        public TypeCode GetTypeCode() { return TypeCode.String; }
        bool IConvertible.ToBoolean(IFormatProvider p) { return Convert.ToBoolean(this, p); }
        char IConvertible.ToChar(IFormatProvider p) { return Convert.ToChar(this, p); }
        sbyte IConvertible.ToSByte(IFormatProvider p) { return Convert.ToSByte(this, p); }
        byte IConvertible.ToByte(IFormatProvider p) { return Convert.ToByte(this, p); }
        short IConvertible.ToInt16(IFormatProvider p) { return Convert.ToInt16(this, p); }
        ushort IConvertible.ToUInt16(IFormatProvider p) { return Convert.ToUInt16(this, p); }
        int IConvertible.ToInt32(IFormatProvider p) { return Convert.ToInt32(this, p); }
        uint IConvertible.ToUInt32(IFormatProvider p) { return Convert.ToUInt32(this, p); }
        long IConvertible.ToInt64(IFormatProvider p) { return Convert.ToInt64(this, p); }
        ulong IConvertible.ToUInt64(IFormatProvider p) { return Convert.ToUInt64(this, p); }
        float IConvertible.ToSingle(IFormatProvider p) { return Convert.ToSingle(this, p); }
        double IConvertible.ToDouble(IFormatProvider p) { return Convert.ToDouble(this, p); }
        decimal IConvertible.ToDecimal(IFormatProvider p) { return Convert.ToDecimal(this, p); }
        DateTime IConvertible.ToDateTime(IFormatProvider p) { return Convert.ToDateTime(this, p); }
        object IConvertible.ToType(Type type, IFormatProvider p) { return Convert.Through(this, type, p); }
    }
    [Serializable] public sealed class CharEnumerator : IEnumerator<char>, ICloneable {
        string _s; int _i = -1;
        internal CharEnumerator(string s) { _s = s; }
        public bool MoveNext() { return _i < _s.Length && ++_i < _s.Length; }
        public char Current { get { if (_i < 0) throw new InvalidOperationException("Enumeration has not started. Call MoveNext."); if (_i >= _s.Length) throw new InvalidOperationException("Enumeration already finished."); return _s[_i]; } }
        object IEnumerator.Current { get { return Current; } }
        public void Reset() { _i = -1; }
        public void Dispose() { _i = _s.Length; }
        public object Clone() { return MemberwiseClone(); }
    }

    [Serializable] public struct Char : IComparable, IConvertible, IComparable<char>, IEquatable<char> {
        internal char _v;
        public const char MaxValue = '\uffff', MinValue = '\0';
        // 유니코드 표는 본체에 있다(icall.rs)
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Category(int c);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern char Up(char c);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern char Down(char c);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern double Value(char c);
        public override int GetHashCode() { return _v | _v << 16; }
        public override bool Equals(object obj) { return obj is char && (char)obj == _v; }
        public bool Equals(char obj) { return _v == obj; }
        public int CompareTo(object value) { if (value == null) return 1; if (!(value is char)) throw new ArgumentException("Object must be of type Char."); return _v - (char)value; }
        public int CompareTo(char value) { return _v - value; }
        public override string ToString() { return new string(_v, 1); }
        public string ToString(IFormatProvider provider) { return new string(_v, 1); }
        public static string ToString(char c) { return new string(c, 1); }
        public static char Parse(string s) { if (s == null) throw new ArgumentNullException("s"); if (s.Length != 1) throw new FormatException("String must be exactly one character long."); return s[0]; }
        public static bool TryParse(string s, out char result) { result = '\0'; if (s == null || s.Length != 1) return false; result = s[0]; return true; }
        public static UnicodeCategory GetUnicodeCategory(char c) { return (UnicodeCategory)Category(c); }
        public static UnicodeCategory GetUnicodeCategory(string s, int index) { return (UnicodeCategory)Category(ConvertToUtf32At(s, index)); }
        static int ConvertToUtf32At(string s, int i) { return IsSurrogatePair(s, i) ? ConvertToUtf32(s[i], s[i + 1]) : s[i]; }
        public static bool IsDigit(char c) { return c < 128 ? c >= '0' && c <= '9' : Category(c) == (int)UnicodeCategory.DecimalDigitNumber; }
        public static bool IsLetter(char c) { return c < 128 ? (uint)((c | 32) - 'a') < 26 : Category(c) <= (int)UnicodeCategory.OtherLetter; }
        public static bool IsLetterOrDigit(char c) { return IsLetter(c) || IsDigit(c); }
        public static bool IsWhiteSpace(char c) { return c == ' ' || c >= '\t' && c <= '\r' || c == '\x85' || c == '\xa0' || c > 128 && (uint)(Category(c) - 11) <= 2; }
        public static bool IsUpper(char c) { return c < 128 ? c >= 'A' && c <= 'Z' : Category(c) == (int)UnicodeCategory.UppercaseLetter; }
        public static bool IsLower(char c) { return c < 128 ? c >= 'a' && c <= 'z' : Category(c) == (int)UnicodeCategory.LowercaseLetter; }
        public static bool IsPunctuation(char c) { int k = Category(c); return k >= (int)UnicodeCategory.ConnectorPunctuation && k <= (int)UnicodeCategory.OtherPunctuation; }
        public static bool IsSymbol(char c) { int k = Category(c); return k >= (int)UnicodeCategory.MathSymbol && k <= (int)UnicodeCategory.OtherSymbol; }
        public static bool IsNumber(char c) { int k = Category(c); return k >= (int)UnicodeCategory.DecimalDigitNumber && k <= (int)UnicodeCategory.OtherNumber; }
        public static bool IsSeparator(char c) { int k = Category(c); return k >= (int)UnicodeCategory.SpaceSeparator && k <= (int)UnicodeCategory.ParagraphSeparator; }
        public static bool IsControl(char c) { return c < 32 || c >= 127 && c < 160; }
        public static bool IsSurrogate(char c) { return c >= '\ud800' && c <= '\udfff'; }
        public static bool IsHighSurrogate(char c) { return c >= '\ud800' && c <= '\udbff'; }
        public static bool IsLowSurrogate(char c) { return c >= '\udc00' && c <= '\udfff'; }
        public static bool IsSurrogatePair(char a, char b) { return IsHighSurrogate(a) && IsLowSurrogate(b); }
        public static bool IsSurrogatePair(string s, int index) { return index + 1 < s.Length && IsSurrogatePair(s[index], s[index + 1]); }
        public static bool IsDigit(string s, int index) { return IsDigit(s[index]); }
        public static bool IsLetter(string s, int index) { return IsLetter(s[index]); }
        public static bool IsLetterOrDigit(string s, int index) { return IsLetterOrDigit(s[index]); }
        public static bool IsWhiteSpace(string s, int index) { return IsWhiteSpace(s[index]); }
        public static bool IsUpper(string s, int index) { return IsUpper(s[index]); }
        public static bool IsLower(string s, int index) { return IsLower(s[index]); }
        public static bool IsPunctuation(string s, int index) { return IsPunctuation(s[index]); }
        public static bool IsSymbol(string s, int index) { return IsSymbol(s[index]); }
        public static bool IsNumber(string s, int index) { return IsNumber(s[index]); }
        public static bool IsControl(string s, int index) { return IsControl(s[index]); }
        public static bool IsSeparator(string s, int index) { return IsSeparator(s[index]); }
        public static bool IsHighSurrogate(string s, int index) { return IsHighSurrogate(s[index]); }
        public static bool IsLowSurrogate(string s, int index) { return IsLowSurrogate(s[index]); }
        public static bool IsSurrogate(string s, int index) { return IsSurrogate(s[index]); }
        public static double GetNumericValue(char c) { return c >= '0' && c <= '9' ? c - '0' : c < 128 ? -1 : Value(c); }
        public static double GetNumericValue(string s, int index) { return GetNumericValue(s[index]); }
        public static char ToUpperInvariant(char c) { return c < 128 ? c >= 'a' && c <= 'z' ? (char)(c - 32) : c : Up(c); }
        public static char ToLowerInvariant(char c) { return c < 128 ? c >= 'A' && c <= 'Z' ? (char)(c + 32) : c : Down(c); }
        public static char ToUpper(char c) { return ToUpperInvariant(c); }
        public static char ToLower(char c) { return ToLowerInvariant(c); }
        public static char ToUpper(char c, CultureInfo culture) { return ToUpperInvariant(c); }
        public static char ToLower(char c, CultureInfo culture) { return ToLowerInvariant(c); }
        public static string ConvertFromUtf32(int utf32) {
            if (utf32 < 0 || utf32 > 0x10ffff || utf32 >= 0xd800 && utf32 <= 0xdfff) throw new ArgumentOutOfRangeException("utf32", "A valid UTF32 value is between 0x000000 and 0x10ffff, inclusive, and should not include surrogate codepoint values (0x00d800 ~ 0x00dfff).");
            if (utf32 < 0x10000) return ToString((char)utf32);
            utf32 -= 0x10000;
            return new string(new char[] { (char)(utf32 / 1024 + 0xd800), (char)(utf32 % 1024 + 0xdc00) });
        }
        public static int ConvertToUtf32(char a, char b) {
            if (!IsHighSurrogate(a)) throw new ArgumentOutOfRangeException("highSurrogate", "A valid high surrogate character is between 0xd800 and 0xdbff, inclusive.");
            if (!IsLowSurrogate(b)) throw new ArgumentOutOfRangeException("lowSurrogate", "A valid low surrogate character is between 0xdc00 and 0xdfff, inclusive.");
            return (a - 0xd800) * 1024 + (b - 0xdc00) + 0x10000;
        }
        public static int ConvertToUtf32(string s, int index) { if (s == null) throw new ArgumentNullException("s"); return IsSurrogate(s[index]) ? ConvertToUtf32(s[index], s[index + 1]) : s[index]; }
        public TypeCode GetTypeCode() { return TypeCode.Char; }
        static Exception No(string to) { return new InvalidCastException("Invalid cast from 'Char' to '" + to + "'."); }
        bool IConvertible.ToBoolean(IFormatProvider p) { throw No("Boolean"); }
        char IConvertible.ToChar(IFormatProvider p) { return _v; }
        sbyte IConvertible.ToSByte(IFormatProvider p) { return Convert.ToSByte(_v); }
        byte IConvertible.ToByte(IFormatProvider p) { return Convert.ToByte(_v); }
        short IConvertible.ToInt16(IFormatProvider p) { return Convert.ToInt16(_v); }
        ushort IConvertible.ToUInt16(IFormatProvider p) { return _v; }
        int IConvertible.ToInt32(IFormatProvider p) { return _v; }
        uint IConvertible.ToUInt32(IFormatProvider p) { return _v; }
        long IConvertible.ToInt64(IFormatProvider p) { return _v; }
        ulong IConvertible.ToUInt64(IFormatProvider p) { return _v; }
        float IConvertible.ToSingle(IFormatProvider p) { throw No("Single"); }
        double IConvertible.ToDouble(IFormatProvider p) { throw No("Double"); }
        decimal IConvertible.ToDecimal(IFormatProvider p) { throw No("Decimal"); }
        DateTime IConvertible.ToDateTime(IFormatProvider p) { throw No("DateTime"); }
        object IConvertible.ToType(Type type, IFormatProvider p) { return Convert.Through(this, type, p); }
    }

    [Serializable] public abstract class StringComparer : IComparer, IEqualityComparer, IComparer<string>, IEqualityComparer<string> {
        static readonly StringComparer _o = new Simple(StringComparison.Ordinal), _oi = new Simple(StringComparison.OrdinalIgnoreCase), _i = new Simple(StringComparison.InvariantCulture), _ii = new Simple(StringComparison.InvariantCultureIgnoreCase), _c = new Simple(StringComparison.CurrentCulture), _ci = new Simple(StringComparison.CurrentCultureIgnoreCase);
        public static StringComparer Ordinal { get { return _o; } }
        public static StringComparer OrdinalIgnoreCase { get { return _oi; } }
        public static StringComparer InvariantCulture { get { return _i; } }
        public static StringComparer InvariantCultureIgnoreCase { get { return _ii; } }
        public static StringComparer CurrentCulture { get { return _c; } }
        public static StringComparer CurrentCultureIgnoreCase { get { return _ci; } }
        public static StringComparer Create(CultureInfo culture, bool ignoreCase) { return ignoreCase ? _ci : _c; }
        public int Compare(object x, object y) {
            if (x == y) return 0;
            if (x == null) return -1;
            if (y == null) return 1;
            string a = x as string, b = y as string;
            if (a != null && b != null) return Compare(a, b);
            IComparable c = x as IComparable;
            if (c != null) return c.CompareTo(y);
            throw new ArgumentException("At least one object must implement IComparable.");
        }
        public new bool Equals(object x, object y) { if (x == y) return true; if (x == null || y == null) return false; string a = x as string, b = y as string; return a != null && b != null ? Equals(a, b) : x.Equals(y); }
        public int GetHashCode(object obj) { if (obj == null) throw new ArgumentNullException("obj"); string s = obj as string; return s != null ? GetHashCode(s) : obj.GetHashCode(); }
        public abstract int Compare(string x, string y);
        public abstract bool Equals(string x, string y);
        public abstract int GetHashCode(string obj);
        [Serializable] sealed class Simple : StringComparer {
            StringComparison _k;
            public Simple(StringComparison k) { _k = k; }
            public override int Compare(string x, string y) { return string.Compare(x, y, _k); }
            public override bool Equals(string x, string y) { return string.Equals(x, y, _k); }
            public override int GetHashCode(string s) { if (s == null) throw new ArgumentNullException("obj"); return ((int)_k & 1) != 0 ? s.ToUpperInvariant().GetHashCode() : s.GetHashCode(); }
        }
    }
}
namespace System.Text {
    public enum NormalizationForm { FormC = 1, FormD = 2, FormKC = 5, FormKD = 6 }

    [Serializable] public sealed unsafe class StringBuilder {
        // 본체(native.rs)가 이 두 칸을 안다
        char[] _chars;
        int _length;
        int _max = int.MaxValue;
        public StringBuilder() : this(16) { }
        public StringBuilder(int capacity) { if (capacity < 0) throw new ArgumentOutOfRangeException("capacity", "'capacity' must be greater than zero."); _chars = new char[capacity == 0 ? 16 : capacity]; }
        public StringBuilder(int capacity, int maxCapacity) : this(capacity) { _max = maxCapacity; }
        public StringBuilder(string value) : this(value, 16) { }
        public StringBuilder(string value, int capacity) : this(Math.Max(capacity, value == null ? 0 : value.Length)) { Append(value); }
        public StringBuilder(string value, int startIndex, int length, int capacity) : this(Math.Max(capacity, length)) { Append(value, startIndex, length); }
        public int Length {
            get { return _length; }
            set {
                if (value < 0) throw new ArgumentOutOfRangeException("value", "Length cannot be less than zero.");
                if (value > _length) { Room(value - _length); Array.Clear(_chars, _length, value - _length); }
                _length = value;
            }
        }
        public int Capacity { get { return _chars.Length; } set { if (value < _length) throw new ArgumentOutOfRangeException("value", "capacity was less than the current size."); if (value != _chars.Length) Resize(value); } }
        public int MaxCapacity { get { return _max; } }
        public int EnsureCapacity(int capacity) { if (_chars.Length < capacity) Resize(capacity); return _chars.Length; }
        [IndexerName("Chars")] public char this[int index] {
            get { if ((uint)index >= (uint)_length) throw new IndexOutOfRangeException(); return _chars[index]; }
            set { if ((uint)index >= (uint)_length) throw new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection."); _chars[index] = value; }
        }
        void Resize(int n) { char[] c = new char[n]; fixed (char* p = c) fixed (char* q = _chars) string.Copy(p, q, _length); _chars = c; }
        void Room(int n) {
            int want = checked(_length + n);
            if (want > _max) throw new ArgumentOutOfRangeException("requiredLength", "capacity was less than the current size.");
            if (want > _chars.Length) Resize(Math.Max(want, _chars.Length * 2));
        }
        public StringBuilder Append(char* p, int n) { Room(n); fixed (char* q = _chars) string.Copy(q + _length, p, n); _length += n; return this; }
        public StringBuilder Append(string value) { if (value != null && value.Length > 0) fixed (char* p = value) Append(p, value.Length); return this; }
        public StringBuilder Append(string value, int startIndex, int count) {
            if (value == null) { if (startIndex == 0 && count == 0) return this; throw new ArgumentNullException("value"); }
            if (startIndex < 0 || count < 0 || startIndex > value.Length - count) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (count > 0) fixed (char* p = value) Append(p + startIndex, count);
            return this;
        }
        public StringBuilder Append(char[] value) { return value == null ? this : Append(value, 0, value.Length); }
        public StringBuilder Append(char[] value, int startIndex, int charCount) { if (charCount > 0) { if (value == null) throw new ArgumentNullException("value"); if (startIndex < 0 || startIndex > value.Length - charCount) throw new ArgumentOutOfRangeException("startIndex"); fixed (char* p = value) Append(p + startIndex, charCount); } return this; }
        public StringBuilder Append(char value) { if (_length == _chars.Length) Room(1); _chars[_length++] = value; return this; }
        public StringBuilder Append(char value, int repeatCount) { if (repeatCount < 0) throw new ArgumentOutOfRangeException("repeatCount", "Count cannot be less than zero."); Room(repeatCount); while (repeatCount-- > 0) _chars[_length++] = value; return this; }
        public StringBuilder Append(object value) { return value == null ? this : Append(value.ToString()); }
        public StringBuilder Append(bool value) { return Append(value.ToString()); }
        public StringBuilder Append(sbyte value) { return Append(value.ToString()); }
        public StringBuilder Append(byte value) { return Append(value.ToString()); }
        public StringBuilder Append(short value) { return Append(value.ToString()); }
        public StringBuilder Append(ushort value) { return Append(value.ToString()); }
        public StringBuilder Append(int value) { return Append(value.ToString()); }
        public StringBuilder Append(uint value) { return Append(value.ToString()); }
        public StringBuilder Append(long value) { return Append(value.ToString()); }
        public StringBuilder Append(ulong value) { return Append(value.ToString()); }
        public StringBuilder Append(float value) { return Append(value.ToString()); }
        public StringBuilder Append(double value) { return Append(value.ToString()); }
        public StringBuilder Append(decimal value) { return Append(value.ToString()); }
        public StringBuilder AppendLine() { return Append("\r\n"); }
        public StringBuilder AppendLine(string value) { return Append(value).Append("\r\n"); }
        public StringBuilder Clear() { _length = 0; return this; }
        public void CopyTo(int sourceIndex, char[] destination, int destinationIndex, int count) { Array.Copy(_chars, sourceIndex, destination, destinationIndex, count); }
        public bool Equals(StringBuilder sb) { return sb != null && Capacity == sb.Capacity && ToString() == sb.ToString(); }
        public override string ToString() { return _length == 0 ? "" : new string(_chars, 0, _length); }
        public string ToString(int startIndex, int length) {
            if (startIndex < 0) throw new ArgumentOutOfRangeException("startIndex", "StartIndex cannot be less than zero.");
            if (startIndex > _length) throw new ArgumentOutOfRangeException("startIndex", "startIndex cannot be larger than length of string.");
            if (length < 0) throw new ArgumentOutOfRangeException("length", "Length cannot be less than zero.");
            if (startIndex > _length - length) throw new ArgumentOutOfRangeException("length", "Index and length must refer to a location within the string.");
            return new string(_chars, startIndex, length);
        }
        public StringBuilder Remove(int startIndex, int length) {
            if (length < 0) throw new ArgumentOutOfRangeException("length", "Length cannot be less than zero.");
            if (startIndex < 0) throw new ArgumentOutOfRangeException("startIndex", "StartIndex cannot be less than zero.");
            if (length > _length - startIndex) throw new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection.");
            Array.Copy(_chars, startIndex + length, _chars, startIndex, _length - startIndex - length);
            _length -= length;
            return this;
        }
        public StringBuilder Insert(int index, string value) {
            if ((uint)index > (uint)_length) throw new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (string.IsNullOrEmpty(value)) return this;
            int n = value.Length;
            Room(n);
            Array.Copy(_chars, index, _chars, index + n, _length - index);
            value.CopyTo(0, _chars, index, n);
            _length += n;
            return this;
        }
        public StringBuilder Insert(int index, string value, int count) { while (count-- > 0) Insert(index, value); return this; }
        public StringBuilder Insert(int index, char value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, char[] value) { return Insert(index, new string(value)); }
        public StringBuilder Insert(int index, object value) { return value == null ? this : Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, bool value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, int value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, long value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, byte value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, sbyte value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, short value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, ushort value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, uint value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, ulong value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, float value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, decimal value) { return Insert(index, value.ToString()); }
        public StringBuilder Insert(int index, char[] value, int startIndex, int charCount) { if (value == null) { if (startIndex == 0 && charCount == 0) return this; throw new ArgumentNullException("value", "String reference not set to an instance of a String."); } return Insert(index, new string(value, startIndex, charCount)); }
        public StringBuilder AppendFormat(IFormatProvider provider, string format, object arg0, object arg1, object arg2) { return AppendFormat(provider, format, new object[] { arg0, arg1, arg2 }); }
        public StringBuilder Insert(int index, double value) { return Insert(index, value.ToString()); }
        public StringBuilder Replace(char oldChar, char newChar) { return Replace(oldChar, newChar, 0, _length); }
        public StringBuilder Replace(char oldChar, char newChar, int startIndex, int count) { for (int i = startIndex; i < startIndex + count; i++) if (_chars[i] == oldChar) _chars[i] = newChar; return this; }
        public StringBuilder Replace(string oldValue, string newValue) { return Replace(oldValue, newValue, 0, _length); }
        public StringBuilder Replace(string oldValue, string newValue, int startIndex, int count) {
            string mid = ToString(startIndex, count).Replace(oldValue, newValue), tail = ToString(startIndex + count, _length - startIndex - count);
            _length = startIndex;
            return Append(mid).Append(tail);
        }
        public StringBuilder AppendFormat(string format, object arg0) { return AppendFormat(null, format, new object[] { arg0 }); }
        public StringBuilder AppendFormat(string format, object arg0, object arg1) { return AppendFormat(null, format, new object[] { arg0, arg1 }); }
        public StringBuilder AppendFormat(string format, object arg0, object arg1, object arg2) { return AppendFormat(null, format, new object[] { arg0, arg1, arg2 }); }
        public StringBuilder AppendFormat(string format, params object[] args) { return AppendFormat(null, format, args); }
        public StringBuilder AppendFormat(IFormatProvider provider, string format, object arg0) { return AppendFormat(provider, format, new object[] { arg0 }); }
        public StringBuilder AppendFormat(IFormatProvider provider, string format, object arg0, object arg1) { return AppendFormat(provider, format, new object[] { arg0, arg1 }); }
        public StringBuilder AppendFormat(IFormatProvider provider, string format, params object[] args) {
            if (format == null || args == null) throw new ArgumentNullException(format == null ? "format" : "args");
            ICustomFormatter own = provider == null ? null : (ICustomFormatter)provider.GetFormat(typeof(ICustomFormatter));
            int i = 0, n = format.Length;
            while (i < n) {
                char c = format[i++];
                if (c == '}') { if (i < n && format[i] == '}') { i++; Append(c); continue; } throw Bad(); }
                if (c != '{') { Append(c); continue; }
                if (i < n && format[i] == '{') { i++; Append(c); continue; }
                // {번호,너비:모양}
                int k = 0, width = 0;
                bool left = false;
                string f = null;
                if (i >= n || format[i] < '0' || format[i] > '9') throw Bad();
                while (i < n && format[i] >= '0' && format[i] <= '9' && k < 1000000) k = k * 10 + format[i++] - '0';
                if (k >= args.Length) throw new FormatException("Index (zero based) must be greater than or equal to zero and less than the size of the argument list.");
                while (i < n && format[i] == ' ') i++;
                if (i < n && format[i] == ',') {
                    i++;
                    while (i < n && format[i] == ' ') i++;
                    if (i < n && format[i] == '-') { left = true; i++; }
                    if (i >= n || format[i] < '0' || format[i] > '9') throw Bad();
                    while (i < n && format[i] >= '0' && format[i] <= '9' && width < 1000000) width = width * 10 + format[i++] - '0';
                    while (i < n && format[i] == ' ') i++;
                }
                if (i < n && format[i] == ':') {
                    i++;
                    StringBuilder b = null;
                    int from = i;
                    for (;;) {
                        if (i >= n) throw Bad();
                        c = format[i];
                        if (c == '{' || c == '}') {
                            if (i + 1 < n && format[i + 1] == c) { if (b == null) b = new StringBuilder(); b.Append(format, from, i + 1 - from); i += 2; from = i; continue; }
                            if (c == '{') throw Bad();
                            break;
                        }
                        i++;
                    }
                    f = b == null ? format.Substring(from, i - from) : b.Append(format, from, i - from).ToString();
                }
                if (i >= n || format[i] != '}') throw Bad();
                i++;
                object o = args[k];
                string s = own == null ? null : own.Format(f, o, provider);
                if (s == null) {
                    IFormattable g = o as IFormattable;
                    s = g != null ? g.ToString(f, provider) : o == null ? "" : o.ToString() ?? "";
                }
                if (!left && s.Length < width) Append(' ', width - s.Length);
                Append(s);
                if (left && s.Length < width) Append(' ', width - s.Length);
            }
            return this;
        }
        static Exception Bad() { return new FormatException("Input string was not in a correct format."); }
    }
}
