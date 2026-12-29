// 글자 부호. UTF 계열은 직접, 나머지 코드 페이지는 kernel32의 표를 쓴다.
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace System.Text {
    [Serializable] public abstract unsafe class Encoding : ICloneable {
        int _cp;
        EncoderFallback _ef = EncoderFallback.ReplacementFallback; DecoderFallback _df = DecoderFallback.ReplacementFallback;
        protected Encoding() { }
        protected Encoding(int codePage) { _cp = codePage; }
        static Encoding _u8, _uni, _be, _u32, _ascii, _def, _latin, _u7;
        public static Encoding UTF8 { get { return _u8 ?? (_u8 = new UTF8Encoding(true)); } }
        public static Encoding Unicode { get { return _uni ?? (_uni = new UnicodeEncoding(false, true)); } }
        public static Encoding BigEndianUnicode { get { return _be ?? (_be = new UnicodeEncoding(true, true)); } }
        public static Encoding UTF32 { get { return _u32 ?? (_u32 = new UTF32Encoding(false, true)); } }
        public static Encoding UTF7 { get { return _u7 ?? (_u7 = new CodePage_(65000)); } }
        public static Encoding ASCII { get { return _ascii ?? (_ascii = new ASCIIEncoding()); } }
        [DllImport("kernel32")] static extern int GetACP();
        public static Encoding Default { get { return _def ?? (_def = GetEncoding(GetACP())); } }
        internal static Encoding Latin { get { return _latin ?? (_latin = new CodePage_(28591)); } }
        public static Encoding GetEncoding(int codepage) {
            switch (codepage) {
                case 0: return Default;
                case 65001: return UTF8;
                case 1200: return Unicode;
                case 1201: return BigEndianUnicode;
                case 12000: return UTF32;
                case 12001: return new UTF32Encoding(true, true);
                case 65000: return UTF7;
                case 20127: return ASCII;
                case 28591: return Latin;
            }
            if (codepage < 0 || codepage > 65535) throw new ArgumentOutOfRangeException("codepage", "Valid values are between 0 and 65535, inclusive.");
            if (!CodePage_.IsValidCodePage(codepage)) throw new NotSupportedException("No data is available for encoding " + codepage + ".");
            return new CodePage_(codepage);
        }
        public static Encoding GetEncoding(int codepage, EncoderFallback e, DecoderFallback d) { Encoding r = (Encoding)GetEncoding(codepage).Clone(); r._ef = e; r._df = d; return r; }
        public static Encoding GetEncoding(string name, EncoderFallback e, DecoderFallback d) { Encoding r = (Encoding)GetEncoding(name).Clone(); r._ef = e; r._df = d; return r; }
        // 번호, 웹 이름, 다른 이름
        static readonly string[] Names = { "65001", "utf-8", "utf8", "1200", "utf-16", "unicode", "1201", "utf-16BE", "unicodefffe", "12000", "utf-32", "utf32", "65000", "utf-7", "utf7", "20127", "us-ascii", "ascii", "28591", "iso-8859-1", "latin1", "1252", "Windows-1252", "cp1252", "437", "IBM437", "cp437", "949", "ks_c_5601-1987", "euc-kr", "932", "shift_jis", "sjis", "936", "gb2312", "gbk", "950", "big5", "cp950", "1250", "windows-1250", "cp1250", "1251", "windows-1251", "cp1251", "850", "ibm850", "cp850", "28605", "iso-8859-15", "latin9", "866", "cp866", "ibm866" };
        public static Encoding GetEncoding(string name) {
            if (name == null) throw new ArgumentNullException("name");
            for (int i = 0; i < Names.Length; i += 3) if (string.Equals(name, Names[i + 1], StringComparison.OrdinalIgnoreCase) || string.Equals(name, Names[i + 2], StringComparison.OrdinalIgnoreCase)) return GetEncoding(int.Parse(Names[i]));
            throw new ArgumentException("'" + name + "' is not a supported encoding name. For information on defining a custom encoding, see the documentation for the Encoding.RegisterProvider method.", "name");
        }
        public static EncodingInfo[] GetEncodings() { List<EncodingInfo> r = new List<EncodingInfo>(); for (int i = 0; i < Names.Length; i += 3) r.Add(new EncodingInfo(int.Parse(Names[i]), Names[i + 1])); return r.ToArray(); }
        public static void RegisterProvider(EncodingProvider provider) { }
        public virtual int CodePage { get { return _cp; } }
        public virtual int WindowsCodePage { get { return _cp == 1200 || _cp > 10000 ? 1200 : _cp; } }
        public virtual string WebName { get { int i = Array.IndexOf(Names, _cp.ToString()); return i < 0 ? "windows-" + _cp : Names[i + 1]; } }
        public virtual string HeaderName { get { return WebName; } }
        public virtual string BodyName { get { return WebName; } }
        public virtual string EncodingName { get { switch (_cp) { case 65001: return "Unicode (UTF-8)"; case 1200: return "Unicode"; case 1201: return "Unicode (Big-Endian)"; case 20127: return "US-ASCII"; case 12000: return "Unicode (UTF-32)"; case 1252: return "Western European (Windows)"; case 28591: return "Western European (ISO)"; case 437: return "OEM United States"; case 949: return "Korean"; } return WebName; } }
        public virtual bool IsSingleByte { get { return false; } }
        public bool IsReadOnly { get { return true; } }
        public EncoderFallback EncoderFallback { get { return _ef; } set { _ef = value; } }
        public DecoderFallback DecoderFallback { get { return _df; } set { _df = value; } }
        public virtual byte[] GetPreamble() { return new byte[0]; }
        internal virtual Encoding Bare() { return this; }
        internal bool Throws { get { return _ef is EncoderExceptionFallback; } }
        internal bool ThrowsBack { get { return _df is DecoderExceptionFallback; } }
        internal Exception NoByte(int c, int at) { return new EncoderFallbackException("Unable to translate Unicode character \\u" + c.ToString("X4") + " at index " + at + " to specified code page."); }

        /// 글자를 바이트로. to가 null이면 세기만 한다. keep이 있으면 반쪽 글자를 다음까지 들고 있는다
        internal abstract int Out(char* s, int n, byte* to, Half keep, bool flush);
        /// 바이트를 글자로
        internal abstract int In(byte* s, int n, char* to, Half keep, bool flush);
        internal sealed class Half { public char high; public byte[] left = new byte[8]; public int n; public bool Any { get { return n > 0 || high != 0; } } }

        static void Range(Array a, string name, int i, int n) {
            if (a == null) throw new ArgumentNullException(name, "Array cannot be null.");
            if (i < 0 || n < 0) throw new ArgumentOutOfRangeException(i < 0 ? "index" : "count", "Non-negative number required.");
            if (a.Length - i < n) throw new ArgumentOutOfRangeException(name, "Index and count must refer to a location within the buffer.");
        }
        public virtual int GetByteCount(char* chars, int count) { return Out(chars, count, null, null, true); }
        public virtual int GetByteCount(char[] chars) { Range(chars, "chars", 0, 0); return GetByteCount(chars, 0, chars.Length); }
        public virtual int GetByteCount(string s) { if (s == null) throw new ArgumentNullException("s"); fixed (char* p = s) return Out(p, s.Length, null, null, true); }
        public virtual int GetByteCount(char[] chars, int index, int count) { Range(chars, "chars", index, count); fixed (char* p = chars) return Out(p + index, count, null, null, true); }
        byte[] Make(char* p, int n) { byte[] r = new byte[Out(p, n, null, null, true)]; fixed (byte* q = r) if (r.Length > 0) Out(p, n, q, null, true); return r; }
        public virtual byte[] GetBytes(char[] chars) { Range(chars, "chars", 0, 0); return GetBytes(chars, 0, chars.Length); }
        public virtual byte[] GetBytes(char[] chars, int index, int count) { Range(chars, "chars", index, count); fixed (char* p = chars) return Make(p + index, count); }
        public virtual byte[] GetBytes(string s) { if (s == null) throw new ArgumentNullException("s", "String reference not set to an instance of a String."); fixed (char* p = s) return Make(p, s.Length); }
        int Fit(char* p, int n, byte[] to, int at) {
            if (to == null) throw new ArgumentNullException("bytes", "Array cannot be null.");
            if (at < 0 || at > to.Length) throw new ArgumentOutOfRangeException("byteIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (Out(p, n, null, null, true) > to.Length - at) throw Small();
            fixed (byte* q = to) return q == null ? 0 : Out(p, n, q + at, null, true);
        }
        Exception Small() { return new ArgumentException("The output byte buffer is too small to contain the encoded data, encoding '" + EncodingName + "' fallback '" + _ef.GetType() + "'.", "bytes"); }
        public virtual int GetBytes(char[] chars, int charIndex, int charCount, byte[] bytes, int byteIndex) { Range(chars, "chars", charIndex, charCount); fixed (char* p = chars) return Fit(p + charIndex, charCount, bytes, byteIndex); }
        public virtual int GetBytes(string s, int charIndex, int charCount, byte[] bytes, int byteIndex) { if (s == null) throw new ArgumentNullException("s"); if (charIndex < 0 || charCount < 0 || s.Length - charIndex < charCount) throw new ArgumentOutOfRangeException("s", "Index and count must refer to a location within the string."); fixed (char* p = s) return Fit(p + charIndex, charCount, bytes, byteIndex); }
        public virtual int GetBytes(char* chars, int charCount, byte* bytes, int byteCount) { if (Out(chars, charCount, null, null, true) > byteCount) throw Small(); return Out(chars, charCount, bytes, null, true); }
        public virtual int GetCharCount(byte* bytes, int count) { return In(bytes, count, null, null, true); }
        public virtual int GetCharCount(byte[] bytes) { Range(bytes, "bytes", 0, 0); return GetCharCount(bytes, 0, bytes.Length); }
        public virtual int GetCharCount(byte[] bytes, int index, int count) { Range(bytes, "bytes", index, count); fixed (byte* p = bytes) return In(p + index, count, null, null, true); }
        public virtual char[] GetChars(byte[] bytes) { Range(bytes, "bytes", 0, 0); return GetChars(bytes, 0, bytes.Length); }
        public virtual char[] GetChars(byte[] bytes, int index, int count) { Range(bytes, "bytes", index, count); fixed (byte* p = bytes) { char[] r = new char[In(p + index, count, null, null, true)]; fixed (char* q = r) if (r.Length > 0) In(p + index, count, q, null, true); return r; } }
        public virtual int GetChars(byte[] bytes, int byteIndex, int byteCount, char[] chars, int charIndex) {
            Range(bytes, "bytes", byteIndex, byteCount); Range(chars, "chars", charIndex, 0);
            fixed (byte* p = bytes) {
                if (In(p + byteIndex, byteCount, null, null, true) > chars.Length - charIndex) throw new ArgumentException("The output char buffer is too small to contain the decoded characters, encoding '" + EncodingName + "' fallback '" + _df.GetType() + "'.", "chars");
                fixed (char* q = chars) return q == null ? 0 : In(p + byteIndex, byteCount, q + charIndex, null, true);
            }
        }
        public virtual int GetChars(byte* bytes, int byteCount, char* chars, int charCount) { return In(bytes, byteCount, chars, null, true); }
        public virtual string GetString(byte[] bytes) { Range(bytes, "bytes", 0, 0); return GetString(bytes, 0, bytes.Length); }
        public string GetString(byte* bytes, int byteCount) { int n = In(bytes, byteCount, null, null, true); if (n == 0) return ""; string s = string.FastAlloc(n); fixed (char* q = s) In(bytes, byteCount, q, null, true); return s; }
        public virtual string GetString(byte[] bytes, int index, int count) { Range(bytes, "bytes", index, count); fixed (byte* p = bytes) return GetString(p + index, count); }
        public abstract int GetMaxByteCount(int charCount);
        public abstract int GetMaxCharCount(int byteCount);
        public virtual Decoder GetDecoder() { return new Decoder(this); }
        public virtual Encoder GetEncoder() { return new Encoder(this); }
        public static byte[] Convert(Encoding srcEncoding, Encoding dstEncoding, byte[] bytes) { return dstEncoding.GetBytes(srcEncoding.GetChars(bytes)); }
        public static byte[] Convert(Encoding srcEncoding, Encoding dstEncoding, byte[] bytes, int index, int count) { return dstEncoding.GetBytes(srcEncoding.GetChars(bytes, index, count)); }
        public virtual object Clone() { return MemberwiseClone(); }
        public override bool Equals(object o) { Encoding e = o as Encoding; return e != null && e._cp == _cp; }
        public override int GetHashCode() { return _cp; }
    }
    public sealed class EncodingInfo { int _c; string _n; internal EncodingInfo(int c, string n) { _c = c; _n = n; } public int CodePage { get { return _c; } } public string Name { get { return _n; } } public string DisplayName { get { return GetEncoding().EncodingName; } } public Encoding GetEncoding() { return Encoding.GetEncoding(_c); } }
    public abstract class EncodingProvider { }
    [Serializable] public abstract class EncoderFallback { static readonly EncoderFallback _r = new EncoderReplacementFallback(), _e = new EncoderExceptionFallback(); public static EncoderFallback ReplacementFallback { get { return _r; } } public static EncoderFallback ExceptionFallback { get { return _e; } } }
    [Serializable] public sealed class EncoderReplacementFallback : EncoderFallback { string _s; public EncoderReplacementFallback() : this("?") { } public EncoderReplacementFallback(string replacement) { _s = replacement; } public string DefaultString { get { return _s; } } }
    [Serializable] public sealed class EncoderExceptionFallback : EncoderFallback { }
    [Serializable] public abstract class DecoderFallback { static readonly DecoderFallback _r = new DecoderReplacementFallback(), _e = new DecoderExceptionFallback(); public static DecoderFallback ReplacementFallback { get { return _r; } } public static DecoderFallback ExceptionFallback { get { return _e; } } }
    [Serializable] public sealed class DecoderReplacementFallback : DecoderFallback { string _s; public DecoderReplacementFallback() : this("?") { } public DecoderReplacementFallback(string replacement) { _s = replacement; } public string DefaultString { get { return _s; } } }
    [Serializable] public sealed class DecoderExceptionFallback : DecoderFallback { }
    [Serializable] public sealed class DecoderFallbackException : ArgumentException { public DecoderFallbackException() { } public DecoderFallbackException(string message) : base(message) { } }
    [Serializable] public sealed class EncoderFallbackException : ArgumentException { public EncoderFallbackException() { } public EncoderFallbackException(string message) : base(message) { } }
    [Serializable] public unsafe class Decoder {
        Encoding _e; Encoding.Half _h = new Encoding.Half();
        protected Decoder() { }
        internal Decoder(Encoding e) { _e = e; }
        public virtual void Reset() { _h = new Encoding.Half(); }
        Encoding.Half Copy() { Encoding.Half h = new Encoding.Half(); h.high = _h.high; h.n = _h.n; _h.left.CopyTo(h.left, 0); return h; }
        public virtual int GetCharCount(byte[] bytes, int index, int count) { return GetCharCount(bytes, index, count, false); }
        public virtual int GetCharCount(byte[] bytes, int index, int count, bool flush) { fixed (byte* p = bytes) return _e.In(p + index, count, null, Copy(), flush); }
        public virtual int GetChars(byte[] bytes, int byteIndex, int byteCount, char[] chars, int charIndex) { return GetChars(bytes, byteIndex, byteCount, chars, charIndex, false); }
        public virtual int GetChars(byte[] bytes, int byteIndex, int byteCount, char[] chars, int charIndex, bool flush) { char none; fixed (byte* p = bytes) fixed (char* q = chars) return _e.In(p + byteIndex, byteCount, q == null ? &none : q + charIndex, _h, flush); }
        public virtual void Convert(byte[] bytes, int byteIndex, int byteCount, char[] chars, int charIndex, int charCount, bool flush, out int bytesUsed, out int charsUsed, out bool completed) {
            for (bytesUsed = byteCount; bytesUsed > 0; bytesUsed /= 2, flush = false)
                if (GetCharCount(bytes, byteIndex, bytesUsed, flush) <= charCount) { charsUsed = GetChars(bytes, byteIndex, bytesUsed, chars, charIndex, flush); completed = bytesUsed == byteCount && !_h.Any; return; }
            charsUsed = 0; completed = byteCount == 0;
        }
    }
    [Serializable] public unsafe class Encoder {
        Encoding _e; Encoding.Half _h = new Encoding.Half();
        protected Encoder() { }
        internal Encoder(Encoding e) { _e = e; }
        public virtual void Reset() { _h = new Encoding.Half(); }
        public virtual int GetByteCount(char[] chars, int index, int count, bool flush) { Encoding.Half h = new Encoding.Half(); h.high = _h.high; fixed (char* p = chars) return _e.Out(p + index, count, null, h, flush); }
        public virtual int GetBytes(char[] chars, int charIndex, int charCount, byte[] bytes, int byteIndex, bool flush) { byte none; fixed (char* p = chars) fixed (byte* q = bytes) return _e.Out(p + charIndex, charCount, q == null ? &none : q + byteIndex, _h, flush); }
    }

    [Serializable] public unsafe class UTF8Encoding : Encoding {
        bool _bom;
        public UTF8Encoding() : this(false) { }
        public UTF8Encoding(bool encoderShouldEmitUTF8Identifier) : base(65001) { _bom = encoderShouldEmitUTF8Identifier; }
        public UTF8Encoding(bool encoderShouldEmitUTF8Identifier, bool throwOnInvalidBytes) : this(encoderShouldEmitUTF8Identifier) { if (throwOnInvalidBytes) { EncoderFallback = EncoderFallback.ExceptionFallback; DecoderFallback = DecoderFallback.ExceptionFallback; } }
        public override byte[] GetPreamble() { return _bom ? new byte[] { 0xef, 0xbb, 0xbf } : new byte[0]; }
        internal override Encoding Bare() { return new UTF8Encoding(false); }
        public override int GetMaxByteCount(int charCount) { return (charCount + 1) * 3; }
        public override int GetMaxCharCount(int byteCount) { return byteCount + 1; }
        internal override int Out(char* s, int n, byte* to, Half keep, bool flush) {
            int k = 0, i = 0;
            char high = keep == null ? '\0' : keep.high;
            while (i < n || high != 0) {
                int c;
                if (high != 0) {
                    if (i >= n && !flush) break;
                    if (i < n && char.IsLowSurrogate(s[i])) c = char.ConvertToUtf32(high, s[i++]);
                    else { if (Throws) throw NoByte(high, i - 1); c = 0xfffd; }
                    high = '\0';
                }
                else {
                    c = s[i++];
                    if (c >= 0xd800 && c < 0xdc00) { high = (char)c; continue; }
                    if (c >= 0xdc00 && c < 0xe000) { if (Throws) throw NoByte(c, i - 1); c = 0xfffd; }
                }
                if (to == null) { k += c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4; continue; }
                if (c < 0x80) to[k++] = (byte)c;
                else {
                    if (c < 0x800) to[k++] = (byte)(0xc0 | c >> 6);
                    else {
                        if (c < 0x10000) to[k++] = (byte)(0xe0 | c >> 12);
                        else { to[k++] = (byte)(0xf0 | c >> 18); to[k++] = (byte)(0x80 | c >> 12 & 63); }
                        to[k++] = (byte)(0x80 | c >> 6 & 63);
                    }
                    to[k++] = (byte)(0x80 | c & 63);
                }
            }
            if (keep != null) keep.high = high;
            return k;
        }
        internal override int In(byte* s, int n, char* to, Half keep, bool flush) {
            // 앞에서 남은 바이트가 있으면 이어 붙인 것처럼 읽는다
            int k = 0, i = 0, had = keep == null ? 0 : keep.n, all = had + n;
            while (i < all) {
                int b = i < had ? keep.left[i] : s[i - had], c = b, len = 1;
                if (b >= 0x80) {
                    int want = b >= 0xc2 && b < 0xe0 ? 2 : b >= 0xe0 && b < 0xf0 ? 3 : b >= 0xf0 && b < 0xf5 ? 4 : 0;
                    c = want == 0 ? -1 : b & 0xff >> want + 1;
                    for (; c >= 0 && len < want; len++) {
                        if (i + len >= all) { if (flush) { c = -1; break; } goto Partial; }
                        int j = i + len, d = j < had ? keep.left[j] : s[j - had], lo = 0x80, hi = 0xbf;
                        if (len == 1) { if (b == 0xe0) lo = 0xa0; if (b == 0xf0) lo = 0x90; if (b == 0xed) hi = 0x9f; if (b == 0xf4) hi = 0x8f; }
                        if (d < lo || d > hi) { c = -1; break; }
                        c = c << 6 | d & 63;
                    }
                    if (c < 0) { if (ThrowsBack) throw new DecoderFallbackException("Unable to translate bytes [" + b.ToString("X2") + "] at index " + i + " from specified code page to Unicode."); c = 0xfffd; }
                }
                i += len;
                if (c >= 0x10000) { if (to != null) { to[k] = (char)((c - 0x10000 >> 10) + 0xd800); to[k + 1] = (char)((c & 1023) + 0xdc00); } k += 2; }
                else { if (to != null) to[k] = (char)c; k++; }
            }
            if (keep != null) keep.n = 0;
            return k;
        Partial:
            if (keep != null) { byte* t = stackalloc byte[4]; int m = 0; for (; i < all; i++) t[m++] = i < had ? keep.left[i] : s[i - had]; for (int j = 0; j < m; j++) keep.left[j] = t[j]; keep.n = m; }
            return k;
        }
    }
    [Serializable] public unsafe class UnicodeEncoding : Encoding {
        public const int CharSize = 2;
        bool _big, _bom;
        public UnicodeEncoding() : this(false, true) { }
        public UnicodeEncoding(bool bigEndian, bool byteOrderMark) : base(bigEndian ? 1201 : 1200) { _big = bigEndian; _bom = byteOrderMark; }
        public UnicodeEncoding(bool bigEndian, bool byteOrderMark, bool throwOnInvalidBytes) : this(bigEndian, byteOrderMark) { }
        public override byte[] GetPreamble() { return !_bom ? new byte[0] : _big ? new byte[] { 0xfe, 0xff } : new byte[] { 0xff, 0xfe }; }
        internal override Encoding Bare() { return new UnicodeEncoding(_big, false); }
        public override int GetMaxByteCount(int charCount) { return (charCount + 1) * 2; }
        public override int GetMaxCharCount(int byteCount) { return (byteCount + 1) / 2 + 1; }
        internal override int Out(char* s, int n, byte* to, Half keep, bool flush) {
            if (to != null)
                for (int i = 0; i < n; i++) {
                    char c = s[i];
                    // 짝 없는 반쪽 글자는 물음표 마름모가 된다. 조각내 쓰는 중이면 짝이 다른 조각에 있을 수 있어 그냥 둔다
                    if (keep == null && (char.IsHighSurrogate(c) && !(i + 1 < n && char.IsLowSurrogate(s[i + 1])) || char.IsLowSurrogate(c) && !(i > 0 && char.IsHighSurrogate(s[i - 1])))) c = '\ufffd';
                    to[2 * i] = (byte)(_big ? c >> 8 : c); to[2 * i + 1] = (byte)(_big ? c : c >> 8);
                }
            return 2 * n;
        }
        internal override int In(byte* s, int n, char* to, Half keep, bool flush) {
            int k = 0, i = 0;
            if (keep != null && keep.n > 0 && n > 0) { if (to != null) to[0] = Pair(keep.left[0], s[0]); k = i = 1; keep.n = 0; }
            for (; i + 1 < n; i += 2) { if (to != null) to[k] = Pair(s[i], s[i + 1]); k++; }
            if (i < n) { if (keep != null && !flush) { keep.left[0] = s[i]; keep.n = 1; } else { if (to != null) to[k] = '\ufffd'; k++; } }
            if (to != null && keep == null)
                for (int j = 0; j < k; j++) { if (char.IsHighSurrogate(to[j]) && j + 1 < k && char.IsLowSurrogate(to[j + 1])) j++; else if (char.IsSurrogate(to[j])) to[j] = '\ufffd'; }
            return k;
        }
        char Pair(byte a, byte b) { return (char)(_big ? a << 8 | b : a | b << 8); }
    }
    [Serializable] public unsafe sealed class UTF32Encoding : Encoding {
        bool _big, _bom;
        public UTF32Encoding() : this(false, true) { }
        public UTF32Encoding(bool bigEndian, bool byteOrderMark) : base(bigEndian ? 12001 : 12000) { _big = bigEndian; _bom = byteOrderMark; }
        public override byte[] GetPreamble() { return !_bom ? new byte[0] : _big ? new byte[] { 0, 0, 0xfe, 0xff } : new byte[] { 0xff, 0xfe, 0, 0 }; }
        internal override Encoding Bare() { return new UTF32Encoding(_big, false); }
        public override int GetMaxByteCount(int charCount) { return (charCount + 1) * 4; }
        public override int GetMaxCharCount(int byteCount) { return byteCount / 2 + 2; }
        internal override int Out(char* s, int n, byte* to, Half keep, bool flush) {
            int k = 0;
            for (int i = 0; i < n; i++, k += 4) {
                int c = s[i];
                if (char.IsHighSurrogate(s[i]) && i + 1 < n && char.IsLowSurrogate(s[i + 1])) { c = char.ConvertToUtf32(s[i], s[i + 1]); i++; } else if (char.IsSurrogate(s[i])) c = 0xfffd;
                if (to != null) for (int j = 0; j < 4; j++) to[k + j] = (byte)(c >> (_big ? 24 - 8 * j : 8 * j));
            }
            return k;
        }
        internal override int In(byte* s, int n, char* to, Half keep, bool flush) {
            int k = 0;
            for (int i = 0; i < n; i += 4) {
                int c = 0;
                if (i + 4 > n) c = 0xfffd; else for (int j = 0; j < 4; j++) c |= s[i + j] << (_big ? 24 - 8 * j : 8 * j);
                if ((uint)c > 0x10ffff || c >= 0xd800 && c < 0xe000) c = 0xfffd;
                if (c >= 0x10000) { if (to != null) { to[k] = (char)((c - 0x10000 >> 10) + 0xd800); to[k + 1] = (char)((c & 1023) + 0xdc00); } k += 2; } else { if (to != null) to[k] = (char)c; k++; }
            }
            return k;
        }
    }
    [Serializable] public unsafe class ASCIIEncoding : Encoding {
        public ASCIIEncoding() : base(20127) { }
        public override bool IsSingleByte { get { return true; } }
        public override int GetMaxByteCount(int charCount) { return charCount + 1; }
        public override int GetMaxCharCount(int byteCount) { return byteCount; }
        internal override int Out(char* s, int n, byte* to, Half keep, bool flush) { for (int i = 0; i < n; i++) { if (s[i] > 127 && Throws) throw NoByte(s[i], i); if (to != null) to[i] = s[i] > 127 ? (byte)'?' : (byte)s[i]; } return n; }
        internal override int In(byte* s, int n, char* to, Half keep, bool flush) { if (to != null) for (int i = 0; i < n; i++) to[i] = s[i] > 127 ? '?' : (char)s[i]; return n; }
    }
    /// 그 밖의 코드 페이지. 표는 가짜 PC의 kernel32에 있다
    [Serializable] unsafe class CodePage_ : Encoding {
        [DllImport("kernel32")] internal static extern bool IsValidCodePage(int cp);
        [DllImport("kernel32")] static extern int WideCharToMultiByte(int cp, int flags, char* s, int n, byte* to, int m, IntPtr def, IntPtr used);
        [DllImport("kernel32")] static extern int MultiByteToWideChar(int cp, int flags, byte* s, int n, char* to, int m);
        [DllImport("kernel32")] static extern bool IsDBCSLeadByteEx(int cp, byte b);
        bool _two;
        public CodePage_(int cp) : base(cp) { _two = cp == 932 || cp == 936 || cp == 949 || cp == 950 || cp == 1361; }
        public override bool IsSingleByte { get { return !_two && CodePage != 65000; } }
        public override int GetMaxByteCount(int charCount) { return (charCount + 1) * (_two ? 2 : 1); }
        public override int GetMaxCharCount(int byteCount) { return byteCount; }
        internal override int Out(char* s, int n, byte* to, Half keep, bool flush) { return n == 0 ? 0 : WideCharToMultiByte(CodePage, 0, s, n, to, to == null ? 0 : n * 8, IntPtr.Zero, IntPtr.Zero); }
        internal override int In(byte* s, int n, char* to, Half keep, bool flush) {
            if (n == 0) return 0;
            int k = 0;
            if (_two && keep != null) {
                if (keep.n > 0) { byte* t = stackalloc byte[2]; t[0] = keep.left[0]; t[1] = s[0]; k = MultiByteToWideChar(CodePage, 0, t, 2, to, to == null ? 0 : 2); if (to != null) to += k; s++; n--; keep.n = 0; }
                int i = 0;
                while (i < n) i += IsDBCSLeadByteEx(CodePage, s[i]) ? 2 : 1;
                if (i > n && !flush) { keep.left[0] = s[--n]; keep.n = 1; }
                if (n == 0) return k;
            }
            return k + MultiByteToWideChar(CodePage, 0, s, n, to, to == null ? 0 : n);
        }
    }
}
