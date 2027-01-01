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
        public static Encoding UTF7 { get { return _u7 ?? (_u7 = new UTF7Encoding()); } }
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
        protected Encoding(int codePage, EncoderFallback encoderFallback, DecoderFallback decoderFallback) : this(codePage) { _ef = encoderFallback ?? _ef; _df = decoderFallback ?? _df; }
        public virtual bool IsBrowserDisplay { get { return _cp == 65001 || _cp == 1252 || _cp == 28591 || _cp == 949; } }
        public virtual bool IsBrowserSave { get { return IsBrowserDisplay; } }
        public virtual bool IsMailNewsDisplay { get { return IsBrowserDisplay || _cp == 20127; } }
        public virtual bool IsMailNewsSave { get { return IsMailNewsDisplay; } }
        public bool IsAlwaysNormalized() { return IsAlwaysNormalized(NormalizationForm.FormC); }
        public virtual bool IsAlwaysNormalized(NormalizationForm form) { return _cp == 20127 || form == NormalizationForm.FormC && (_cp == 28591 || _cp == 1252); }
        public virtual bool IsSingleByte { get { return false; } }
        public bool IsReadOnly { get { return true; } }
        public EncoderFallback EncoderFallback { get { return _ef; } set { _ef = value; } }
        public DecoderFallback DecoderFallback { get { return _df; } set { _df = value; } }
        public virtual byte[] GetPreamble() { return new byte[0]; }
        internal virtual Encoding Bare() { return this; }
        internal bool Throws { get { return _ef is EncoderExceptionFallback; } }
        internal bool ThrowsBack { get { return _df is DecoderExceptionFallback; } }
        internal Exception NoByte(int c, int at) { return new EncoderFallbackException("Unable to translate Unicode character \\u" + c.ToString("X4") + " at index " + at + " to specified code page.", (char)c, at); }

        /// 못 바꾸는 글자 대신 쓰라고 정해 준 글. 정해 주지 않았으면 null이고 인코딩마다 제 것을 쓴다
        internal string Sub { get { return _ef == EncoderFallback.ReplacementFallback || !(_ef is EncoderReplacementFallback) ? null : ((EncoderReplacementFallback)_ef).DefaultString; } }
        internal string SubBack { get { return _df == DecoderFallback.ReplacementFallback || !(_df is DecoderReplacementFallback) ? null : ((DecoderReplacementFallback)_df).DefaultString; } }
        /// 대신 쓰는 글을 바이트로 적고 길이를 돌려준다
        internal int Put(string r, byte* to) { fixed (char* p = r) return Out(p, r.Length, to, null, true); }
        internal static int Put(string r, char* to) { if (to != null) for (int i = 0; i < r.Length; i++) to[i] = r[i]; return r.Length; }
        internal Exception NoChar(byte* s, int n, int at) {
            string t = ""; byte[] b = new byte[n];
            for (int i = 0; i < n; i++) { b[i] = s[i]; t += "[" + b[i].ToString("X2") + "]"; }
            return new DecoderFallbackException("Unable to translate bytes " + t + " at index " + at + " from specified code page to Unicode.", b, at);
        }

        /// 글자를 바이트로. to가 null이면 세기만 한다. keep이 있으면 반쪽 글자를 다음까지 들고 있는다
        internal virtual int Out(char* s, int n, byte* to, Half keep, bool flush) {
            // 프로그램이 직접 만든 인코딩은 배열을 받는 것만 갖추면 된다
            char[] c = new char[n]; for (int i = 0; i < n; i++) c[i] = s[i];
            if (to == null) return GetByteCount(c, 0, n);
            byte[] b = GetBytes(c, 0, n); for (int i = 0; i < b.Length; i++) to[i] = b[i];
            return b.Length;
        }
        /// 바이트를 글자로
        internal virtual int In(byte* s, int n, char* to, Half keep, bool flush) {
            byte[] b = new byte[n]; for (int i = 0; i < n; i++) b[i] = s[i];
            if (to == null) return GetCharCount(b, 0, n);
            char[] c = new char[GetCharCount(b, 0, n)]; int m = GetChars(b, 0, n, c, 0); for (int i = 0; i < m; i++) to[i] = c[i];
            return m;
        }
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
    [Serializable] public sealed class EncodingInfo { int _c; string _n; internal EncodingInfo(int c, string n) { _c = c; _n = n; } public int CodePage { get { return _c; } } public string Name { get { return _n; } } public string DisplayName { get { return GetEncoding().EncodingName; } } public Encoding GetEncoding() { return Encoding.GetEncoding(_c); } }
    public abstract class EncodingProvider { public EncodingProvider() { } public abstract Encoding GetEncoding(int codepage); public abstract Encoding GetEncoding(string name); public virtual Encoding GetEncoding(int codepage, EncoderFallback e, DecoderFallback d) { Encoding x = GetEncoding(codepage); if (x == null) return null; x = (Encoding)x.Clone(); x.EncoderFallback = e; x.DecoderFallback = d; return x; } public virtual Encoding GetEncoding(string name, EncoderFallback e, DecoderFallback d) { Encoding x = GetEncoding(name); if (x == null) return null; x = (Encoding)x.Clone(); x.EncoderFallback = e; x.DecoderFallback = d; return x; } }
    [Serializable] public abstract class EncoderFallback { static readonly EncoderFallback _r = new EncoderReplacementFallback(), _e = new EncoderExceptionFallback(); public static EncoderFallback ReplacementFallback { get { return _r; } } public static EncoderFallback ExceptionFallback { get { return _e; } } public abstract int MaxCharCount { get; } public abstract EncoderFallbackBuffer CreateFallbackBuffer(); }
    [Serializable] public sealed class EncoderReplacementFallback : EncoderFallback { string _s; public override int MaxCharCount { get { return _s.Length; } } public override EncoderFallbackBuffer CreateFallbackBuffer() { return new EncoderReplacementFallbackBuffer(this); } public EncoderReplacementFallback() : this("?") { } public EncoderReplacementFallback(string replacement) { _s = replacement; } public string DefaultString { get { return _s; } } }
    [Serializable] public sealed class EncoderExceptionFallback : EncoderFallback { public override int MaxCharCount { get { return 0; } } public override EncoderFallbackBuffer CreateFallbackBuffer() { return new EncoderExceptionFallbackBuffer(); } }
    [Serializable] public abstract class DecoderFallback { static readonly DecoderFallback _r = new DecoderReplacementFallback(), _e = new DecoderExceptionFallback(); public static DecoderFallback ReplacementFallback { get { return _r; } } public static DecoderFallback ExceptionFallback { get { return _e; } } public abstract int MaxCharCount { get; } public abstract DecoderFallbackBuffer CreateFallbackBuffer(); }
    [Serializable] public sealed class DecoderReplacementFallback : DecoderFallback { string _s; public override int MaxCharCount { get { return _s.Length; } } public override DecoderFallbackBuffer CreateFallbackBuffer() { return new DecoderReplacementFallbackBuffer(this); } public DecoderReplacementFallback() : this("?") { } public DecoderReplacementFallback(string replacement) { _s = replacement; } public string DefaultString { get { return _s; } } }
    [Serializable] public sealed class DecoderExceptionFallback : DecoderFallback { public override int MaxCharCount { get { return 0; } } public override DecoderFallbackBuffer CreateFallbackBuffer() { return new DecoderExceptionFallbackBuffer(); } }
    [Serializable] public sealed class DecoderFallbackException : ArgumentException { byte[] _b; int _i; public DecoderFallbackException(string message, Exception innerException) : base(message, innerException) { } public DecoderFallbackException(string message, byte[] bytesUnknown, int index) : base(message) { _b = bytesUnknown; _i = index; } public byte[] BytesUnknown { get { return _b; } } public int Index { get { return _i; } } public DecoderFallbackException() { } public DecoderFallbackException(string message) : base(message) { } }
    [Serializable] public sealed class EncoderFallbackException : ArgumentException { char _c; int _i; public EncoderFallbackException(string message, Exception innerException) : base(message, innerException) { } internal EncoderFallbackException(string message, char c, int i) : base(message) { _c = c; _i = i; } public char CharUnknown { get { return _c; } } public int Index { get { return _i; } } public bool IsUnknownSurrogate() { return false; } public EncoderFallbackException() { } public EncoderFallbackException(string message) : base(message) { } }
    [Serializable] public unsafe class Decoder {
        public DecoderFallbackBuffer FallbackBuffer { get { return Fallback.CreateFallbackBuffer(); } } public virtual void Convert(byte* bytes, int byteCount, char* chars, int charCount, bool flush, out int bytesUsed, out int charsUsed, out bool completed) { byte[] b = new byte[byteCount]; for (int i = 0; i < byteCount; i++) b[i] = bytes[i]; char[] c = new char[charCount]; Convert(b, 0, byteCount, c, 0, charCount, flush, out bytesUsed, out charsUsed, out completed); for (int i = 0; i < charsUsed; i++) chars[i] = c[i]; }

        Encoding _e; Encoding.Half _h = new Encoding.Half();
        protected Decoder() { }
        internal Decoder(Encoding e) { _e = e; }
        public virtual void Reset() { _h = new Encoding.Half(); }
        Encoding.Half Copy() { Encoding.Half h = new Encoding.Half(); h.high = _h.high; h.n = _h.n; _h.left.CopyTo(h.left, 0); return h; }
        public DecoderFallback Fallback { get { return _e.DecoderFallback; } set { _e = (Encoding)_e.Clone(); _e.DecoderFallback = value; } }
        public virtual int GetCharCount(byte* bytes, int count, bool flush) { return _e.In(bytes, count, null, Copy(), flush); }
        public virtual int GetChars(byte* bytes, int byteCount, char* chars, int charCount, bool flush) { if (_e.In(bytes, byteCount, null, Copy(), flush) > charCount) throw new ArgumentException("The output char buffer is too small to contain the decoded characters, encoding '" + _e.EncodingName + "' fallback '" + _e.DecoderFallback.GetType() + "'.", "chars"); return _e.In(bytes, byteCount, chars, _h, flush); }
        public virtual int GetCharCount(byte[] bytes, int index, int count) { return GetCharCount(bytes, index, count, false); }
        public virtual int GetCharCount(byte[] bytes, int index, int count, bool flush) { fixed (byte* p = bytes) return _e.In(p + index, count, null, Copy(), flush); }
        public virtual int GetChars(byte[] bytes, int byteIndex, int byteCount, char[] chars, int charIndex) { return GetChars(bytes, byteIndex, byteCount, chars, charIndex, false); }
        public virtual int GetChars(byte[] bytes, int byteIndex, int byteCount, char[] chars, int charIndex, bool flush) { char none; fixed (byte* p = bytes) fixed (char* q = chars) return _e.In(p + byteIndex, byteCount, q == null ? &none : q + charIndex, _h, flush); }
        public virtual void Convert(byte[] bytes, int byteIndex, int byteCount, char[] chars, int charIndex, int charCount, bool flush, out int bytesUsed, out int charsUsed, out bool completed) {
            // 들어가는 데까지 가장 많이 옮긴다
            int low = 0, high = byteCount;
            if (GetCharCount(bytes, byteIndex, byteCount, flush) > charCount) { flush = false; while (low < high) { int mid = (low + high + 1) / 2; if (GetCharCount(bytes, byteIndex, mid, false) <= charCount) low = mid; else high = mid - 1; } }
            for (bytesUsed = high; bytesUsed > 0;)
                { charsUsed = GetChars(bytes, byteIndex, bytesUsed, chars, charIndex, flush); completed = bytesUsed == byteCount && !_h.Any; return; }
            charsUsed = 0; completed = byteCount == 0;
        }
    }
    [Serializable] public unsafe class Encoder {
        public EncoderFallbackBuffer FallbackBuffer { get { return Fallback.CreateFallbackBuffer(); } } public virtual void Convert(char* chars, int charCount, byte* bytes, int byteCount, bool flush, out int charsUsed, out int bytesUsed, out bool completed) { char[] c = new char[charCount]; for (int i = 0; i < charCount; i++) c[i] = chars[i]; byte[] b = new byte[byteCount]; Convert(c, 0, charCount, b, 0, byteCount, flush, out charsUsed, out bytesUsed, out completed); for (int i = 0; i < bytesUsed; i++) bytes[i] = b[i]; }

        Encoding _e; Encoding.Half _h = new Encoding.Half();
        protected Encoder() { }
        internal Encoder(Encoding e) { _e = e; }
        public virtual void Reset() { _h = new Encoding.Half(); }
        public EncoderFallback Fallback { get { return _e.EncoderFallback; } set { _e = (Encoding)_e.Clone(); _e.EncoderFallback = value; } }
        public virtual int GetByteCount(char* chars, int count, bool flush) { Encoding.Half h = new Encoding.Half(); h.high = _h.high; return _e.Out(chars, count, null, h, flush); }
        public virtual int GetBytes(char* chars, int charCount, byte* bytes, int byteCount, bool flush) { return _e.Out(chars, charCount, bytes, _h, flush); }
        public virtual void Convert(char[] chars, int charIndex, int charCount, byte[] bytes, int byteIndex, int byteCount, bool flush, out int charsUsed, out int bytesUsed, out bool completed) {
            if (chars == null || bytes == null) throw new ArgumentNullException(chars == null ? "chars" : "bytes", "Array cannot be null.");
            int low = 0, high = charCount;
            if (GetByteCount(chars, charIndex, charCount, flush) > byteCount) { flush = false; while (low < high) { int mid = (low + high + 1) / 2; if (GetByteCount(chars, charIndex, mid, false) <= byteCount) low = mid; else high = mid - 1; } }
            for (charsUsed = high; charsUsed > 0;)
                { bytesUsed = GetBytes(chars, charIndex, charsUsed, bytes, byteIndex, flush); completed = charsUsed == charCount && !_h.Any; return; }
            bytesUsed = 0; completed = charCount == 0;
        }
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
            string sub = Sub;
            while (i < n || high != 0) {
                int c;
                if (high != 0) {
                    if (i >= n && !flush) break;
                    if (i < n && char.IsLowSurrogate(s[i])) c = char.ConvertToUtf32(high, s[i++]);
                    else { if (Throws) throw NoByte(high, i - 1); if (sub != null) { k += Put(sub, to == null ? null : to + k); high = '\0'; continue; } c = 0xfffd; }
                    high = '\0';
                }
                else {
                    c = s[i++];
                    if (c >= 0xd800 && c < 0xdc00) { high = (char)c; continue; }
                    if (c >= 0xdc00 && c < 0xe000) { if (Throws) throw NoByte(c, i - 1); if (sub != null) { k += Put(sub, to == null ? null : to + k); continue; } c = 0xfffd; }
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
            string sub = SubBack;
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
                        if (d < lo || d > hi) { if (d >= 0x80 && d < 0xc0) len++; c = -1; break; } // 이어지는 바이트이긴 하지만 값이 틀린 것은 앞의 것과 한 덩어리로 버린다
                        c = c << 6 | d & 63;
                    }
                    if (c < 0) {
                        if (ThrowsBack) { byte* bad = stackalloc byte[4]; for (int j = 0; j < len; j++) bad[j] = i + j < had ? keep.left[i + j] : s[i + j - had]; throw NoChar(bad, len, i); }
                        if (sub != null) { k += Put(sub, to == null ? null : to + k); i += len; continue; }
                        c = 0xfffd;
                    }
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
        public UnicodeEncoding(bool bigEndian, bool byteOrderMark, bool throwOnInvalidBytes) : this(bigEndian, byteOrderMark) { if (throwOnInvalidBytes) { EncoderFallback = EncoderFallback.ExceptionFallback; DecoderFallback = DecoderFallback.ExceptionFallback; } }
        public override byte[] GetPreamble() { return !_bom ? new byte[0] : _big ? new byte[] { 0xfe, 0xff } : new byte[] { 0xff, 0xfe }; }
        internal override Encoding Bare() { return new UnicodeEncoding(_big, false); }
        public override int GetMaxByteCount(int charCount) { return (charCount + 1) * 2; }
        public override int GetMaxCharCount(int byteCount) { return (byteCount + 1) / 2 + 1; }
        internal override int Out(char* s, int n, byte* to, Half keep, bool flush) {
            if (to != null)
                for (int i = 0; i < n; i++) {
                    char c = s[i];
                    // 짝 없는 반쪽 글자는 물음표 마름모가 된다. 조각내 쓰는 중이면 짝이 다른 조각에 있을 수 있어 그냥 둔다
                    if (keep == null && (char.IsHighSurrogate(c) && !(i + 1 < n && char.IsLowSurrogate(s[i + 1])) || char.IsLowSurrogate(c) && !(i > 0 && char.IsHighSurrogate(s[i - 1])))) { if (Throws) throw NoByte(c, i); c = '\ufffd'; }
                    to[2 * i] = (byte)(_big ? c >> 8 : c); to[2 * i + 1] = (byte)(_big ? c : c >> 8);
                }
            return 2 * n;
        }
        internal override int In(byte* s, int n, char* to, Half keep, bool flush) {
            int k = 0, i = 0;
            if (keep != null && keep.n > 0 && n > 0) { if (to != null) to[0] = Pair(keep.left[0], s[0]); k = i = 1; keep.n = 0; }
            for (; i + 1 < n; i += 2) { if (to != null) to[k] = Pair(s[i], s[i + 1]); k++; }
            if (i < n) { if (keep != null && !flush) { keep.left[0] = s[i]; keep.n = 1; } else { if (ThrowsBack) throw NoChar(s + i, 1, i); if (to != null) to[k] = '\ufffd'; k++; } }
            if (to != null && keep == null)
                for (int j = 0; j < k; j++) { if (char.IsHighSurrogate(to[j]) && j + 1 < k && char.IsLowSurrogate(to[j + 1])) j++; else if (char.IsSurrogate(to[j])) { if (ThrowsBack) throw NoChar(s + 2 * j, 2, 2 * j); to[j] = '\ufffd'; } }
            return k;
        }
        char Pair(byte a, byte b) { return (char)(_big ? a << 8 | b : a | b << 8); }
    }
    [Serializable] public unsafe sealed class UTF32Encoding : Encoding {
        bool _big, _bom;
        public UTF32Encoding() : this(false, true) { }
        public UTF32Encoding(bool bigEndian, bool byteOrderMark, bool throwOnInvalidCharacters) : this(bigEndian, byteOrderMark) { if (throwOnInvalidCharacters) { EncoderFallback = EncoderFallback.ExceptionFallback; DecoderFallback = DecoderFallback.ExceptionFallback; } }
        public UTF32Encoding(bool bigEndian, bool byteOrderMark) : base(bigEndian ? 12001 : 12000) { _big = bigEndian; _bom = byteOrderMark; }
        public override byte[] GetPreamble() { return !_bom ? new byte[0] : _big ? new byte[] { 0, 0, 0xfe, 0xff } : new byte[] { 0xff, 0xfe, 0, 0 }; }
        internal override Encoding Bare() { return new UTF32Encoding(_big, false); }
        public override int GetMaxByteCount(int charCount) { return (charCount + 1) * 4; }
        public override int GetMaxCharCount(int byteCount) { return byteCount / 2 + 2; }
        internal override int Out(char* s, int n, byte* to, Half keep, bool flush) {
            int k = 0;
            for (int i = 0; i < n; i++, k += 4) {
                int c = s[i];
                if (char.IsHighSurrogate(s[i]) && i + 1 < n && char.IsLowSurrogate(s[i + 1])) { c = char.ConvertToUtf32(s[i], s[i + 1]); i++; } else if (char.IsSurrogate(s[i])) { if (Throws) throw NoByte(c, i); c = 0xfffd; }
                if (to != null) for (int j = 0; j < 4; j++) to[k + j] = (byte)(c >> (_big ? 24 - 8 * j : 8 * j));
            }
            return k;
        }
        internal override int In(byte* s, int n, char* to, Half keep, bool flush) {
            int k = 0;
            for (int i = 0; i < n; i += 4) {
                int c = 0;
                if (i + 4 > n) c = 0xfffd; else for (int j = 0; j < 4; j++) c |= s[i + j] << (_big ? 24 - 8 * j : 8 * j);
                if (i + 4 > n || (uint)c > 0x10ffff || c >= 0xd800 && c < 0xe000) { if (ThrowsBack) throw NoChar(s + i, Math.Min(4, n - i), i); c = 0xfffd; }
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
        internal override int Out(char* s, int n, byte* to, Half keep, bool flush) {
            int k = 0;
            for (int i = 0; i < n; i++) {
                if (s[i] > 127) { if (Throws) throw NoByte(s[i], i); if (Sub != null) { k += Put(Sub, to == null ? null : to + k); continue; } }
                if (to != null) to[k] = s[i] > 127 ? (byte)'?' : (byte)s[i];
                k++;
            }
            return k;
        }
        internal override int In(byte* s, int n, char* to, Half keep, bool flush) {
            int k = 0;
            for (int i = 0; i < n; i++) {
                if (s[i] > 127) { if (ThrowsBack) throw NoChar(s + i, 1, i); if (SubBack != null) { k += Put(SubBack, to == null ? null : to + k); continue; } }
                if (to != null) to[k] = s[i] > 127 ? '?' : (char)s[i];
                k++;
            }
            return k;
        }
    }
    /// 메일에서 쓰던 7비트 인코딩. 아스키가 아닌 글자는 +와 - 사이에 base64로 적는다.
    [Serializable] public unsafe class UTF7Encoding : Encoding {
        const string Digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/", Plain = "\t\n\r '(),-./:?", More = "!\"#$%&*;<=>@[]^_`{|}";
        bool _more;
        public UTF7Encoding() : this(false) { }
        public UTF7Encoding(bool allowOptionals) : base(65000) { _more = allowOptionals; }
        public override int GetMaxByteCount(int charCount) { return charCount * 3 + 2; }
        public override int GetMaxCharCount(int byteCount) { return byteCount == 0 ? 1 : byteCount; }
        bool Direct(char c) { return c < 128 && (c >= '0' && c <= '9' || c >= 'A' && c <= 'Z' || c >= 'a' && c <= 'z' || Plain.IndexOf(c) >= 0 || _more && More.IndexOf(c) >= 0); }
        internal override int Out(char* s, int n, byte* to, Half keep, bool flush) {
            int k = 0, bits = -1, v = 0; // bits가 -1이면 base64 밖이다
            for (int i = 0; i < n; i++) {
                char c = s[i];
                if (Direct(c)) {
                    if (bits >= 0) {
                        if (bits > 0) { if (to != null) to[k] = (byte)Digits[v << 6 - bits & 63]; k++; }
                        if (Digits.IndexOf(c) >= 0 || c == '-') { if (to != null) to[k] = (byte)'-'; k++; }
                        bits = -1; v = 0;
                    }
                    if (to != null) to[k] = (byte)c;
                    k++;
                    continue;
                }
                if (bits < 0 && c == '+') { if (to != null) { to[k] = (byte)'+'; to[k + 1] = (byte)'-'; } k += 2; continue; }
                if (bits < 0) { if (to != null) to[k] = (byte)'+'; k++; bits = 0; }
                v = v << 16 | c; bits += 16;
                while (bits >= 6) { bits -= 6; if (to != null) to[k] = (byte)Digits[v >> bits & 63]; k++; }
                v &= 63;
            }
            if (bits >= 0) {
                if (bits > 0) { if (to != null) to[k] = (byte)Digits[v << 6 - bits & 63]; k++; }
                if (to != null) to[k] = (byte)'-';
                k++;
            }
            return k;
        }
        internal override int In(byte* s, int n, char* to, Half keep, bool flush) {
            int k = 0, bits = -1, v = 0; bool first = false;
            for (int i = 0; i < n; i++) {
                char c = (char)s[i];
                if (bits >= 0) {
                    int d = c < 128 ? Digits.IndexOf(c) : -1;
                    if (d >= 0) {
                        first = false; v = v << 6 | d; bits += 6;
                        if (bits >= 16) { bits -= 16; if (to != null) to[k] = (char)(v >> bits); k++; v &= (1 << bits) - 1; }
                        continue;
                    }
                    bits = -1; v = 0;
                    if (c == '-') { if (first) { if (to != null) to[k] = '+'; k++; } continue; }
                }
                else if (c == '+') { bits = 0; first = true; continue; }
                if (to != null) to[k] = c;
                k++;
            }
            return k;
        }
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
        internal override int Out(char* s, int n, byte* to, Half keep, bool flush) {
            if (n > 0 && (Throws || Sub != null)) {
                // 못 바꾸는 글자를 알아내려면 한 글자씩 물어야 한다
                int k = 0, no;
                for (int i = 0; i < n; i++) {
                    int m = WideCharToMultiByte(CodePage, 0x400, s + i, 1, to == null ? null : to + k, to == null ? 0 : 8, IntPtr.Zero, (IntPtr)(&no));
                    if (no != 0) { if (Throws) throw NoByte(s[i], i); m = Put(Sub, to == null ? null : to + k); }
                    k += m;
                }
                return k;
            }
            return n == 0 ? 0 : WideCharToMultiByte(CodePage, 0, s, n, to, to == null ? 0 : n * 8, IntPtr.Zero, IntPtr.Zero);
        }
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
