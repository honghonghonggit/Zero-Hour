// 글자 읽개와 쓰개, 이진 읽개와 쓰개
using System.Globalization;
using System.Text;
using System.Threading.Tasks;

namespace System.IO {
    [Serializable] public abstract class TextReader : MarshalByRefObject, IDisposable {
        public virtual Task<int> ReadBlockAsync(char[] buffer, int index, int count) { return Task.Run(() => ReadBlock(buffer, index, count)); }

        public static readonly TextReader Null = new Nothing();
        class Nothing : TextReader { }
        public virtual void Close() { Dispose(true); GC.SuppressFinalize(this); }
        public void Dispose() { Dispose(true); GC.SuppressFinalize(this); }
        protected virtual void Dispose(bool disposing) { }
        internal static Exception Closed() { return new ObjectDisposedException(null, "Cannot read from a closed TextReader."); }
        public virtual int Peek() { return -1; }
        public virtual int Read() { return -1; }
        public virtual int Read(char[] buffer, int index, int count) { if (buffer == null) throw new ArgumentNullException("buffer"); int n = 0; while (n < count) { int c = Read(); if (c < 0) break; buffer[index + n++] = (char)c; } return n; }
        public virtual int ReadBlock(char[] buffer, int index, int count) { int n = 0, k; do n += k = Read(buffer, index + n, count - n); while (k > 0 && n < count); return n; }
        public virtual string ReadToEnd() { StringBuilder b = new StringBuilder(); char[] c = new char[4096]; for (int n; (n = Read(c, 0, c.Length)) != 0;) b.Append(c, 0, n); return b.ToString(); }
        public virtual string ReadLine() {
            StringBuilder b = new StringBuilder();
            for (;;) {
                int c = Read();
                if (c < 0) return b.Length > 0 ? b.ToString() : null;
                if (c == '\r' || c == '\n') { if (c == '\r' && Peek() == '\n') Read(); return b.ToString(); }
                b.Append((char)c);
            }
        }
        public virtual Task<string> ReadLineAsync() { return Task.Run(() => ReadLine()); }
        public virtual Task<string> ReadToEndAsync() { return Task.Run(() => ReadToEnd()); }
        public virtual Task<int> ReadAsync(char[] buffer, int index, int count) { return Task.Run(() => Read(buffer, index, count)); }
        public static TextReader Synchronized(TextReader reader) { return reader; }
    }
    [Serializable] public class StreamReader : TextReader {
        public new static readonly StreamReader Null = new StreamReader(Stream.Null);
        Stream _s; Encoding _e; Decoder _d; byte[] _b; char[] _c; int _at, _n; bool _detect, _first = true, _leave, _eof;
        public StreamReader(Stream stream) : this(stream, true) { }
        public StreamReader(Stream stream, bool detectEncodingFromByteOrderMarks) : this(stream, Encoding.UTF8, detectEncodingFromByteOrderMarks, 1024) { }
        public StreamReader(Stream stream, Encoding encoding) : this(stream, encoding, true, 1024) { }
        public StreamReader(Stream stream, Encoding encoding, bool detectEncodingFromByteOrderMarks) : this(stream, encoding, detectEncodingFromByteOrderMarks, 1024) { }
        public StreamReader(Stream stream, Encoding encoding, bool detectEncodingFromByteOrderMarks, int bufferSize) : this(stream, encoding, detectEncodingFromByteOrderMarks, bufferSize, false) { }
        public StreamReader(Stream stream, Encoding encoding, bool detectEncodingFromByteOrderMarks, int bufferSize, bool leaveOpen) { if (stream == null) throw new ArgumentNullException("stream"); if (encoding == null) throw new ArgumentNullException("encoding"); if (!stream.CanRead) throw new ArgumentException("Stream was not readable."); if (bufferSize <= 0) throw new ArgumentOutOfRangeException("bufferSize", "Positive number required."); Start(stream, encoding, detectEncodingFromByteOrderMarks, bufferSize); _leave = leaveOpen; }
        public StreamReader(string path) : this(path, true) { }
        public StreamReader(string path, bool detectEncodingFromByteOrderMarks) : this(path, Encoding.UTF8, detectEncodingFromByteOrderMarks, 1024) { }
        public StreamReader(string path, Encoding encoding) : this(path, encoding, true, 1024) { }
        public StreamReader(string path, Encoding encoding, bool detectEncodingFromByteOrderMarks) : this(path, encoding, detectEncodingFromByteOrderMarks, 1024) { }
        public StreamReader(string path, Encoding encoding, bool detectEncodingFromByteOrderMarks, int bufferSize) { if (path == null) throw new ArgumentNullException("path"); if (path.Length == 0) throw new ArgumentException("Empty path name is not legal."); if (encoding == null) throw new ArgumentNullException("encoding"); Start(new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 4096), encoding, detectEncodingFromByteOrderMarks, bufferSize); }
        void Start(Stream s, Encoding e, bool detect, int size) { _s = s; _e = e; _d = e.GetDecoder(); _detect = detect; _b = new byte[Math.Max(size, 128)]; _c = new char[e.GetMaxCharCount(_b.Length) + 1]; }
        public virtual Encoding CurrentEncoding { get { return _e; } }
        public virtual Stream BaseStream { get { return _s; } }
        void Live() { if (_s == null) throw Closed(); }
        public bool EndOfStream { get { Live(); return _at >= _n && !Fill(); } }
        public void DiscardBufferedData() { _d = _e.GetDecoder(); _at = _n = 0; _eof = false; }
        static bool Starts(byte[] b, int n, params byte[] p) { if (n < p.Length) return false; for (int i = 0; i < p.Length; i++) if (b[i] != p[i]) return false; return true; }
        bool Fill() {
            _at = _n = 0;
            while (_n == 0) {
                int k = _s.Read(_b, 0, _b.Length), from = 0;
                if (k == 0) { if (_eof) return false; _eof = true; _n = _d.GetChars(_b, 0, 0, _c, 0, true); return _n > 0; }
                _eof = false;
                if (_first) {
                    _first = false;
                    if (_detect) {
                        Encoding e = null;
                        if (Starts(_b, k, 0xef, 0xbb, 0xbf)) { e = Encoding.UTF8; from = 3; }
                        else if (Starts(_b, k, 0xff, 0xfe, 0, 0)) { e = Encoding.UTF32; from = 4; }
                        else if (Starts(_b, k, 0xfe, 0xff)) { e = Encoding.BigEndianUnicode; from = 2; }
                        else if (Starts(_b, k, 0xff, 0xfe)) { e = Encoding.Unicode; from = 2; }
                        if (e != null) { _e = e; _d = e.GetDecoder(); int m = e.GetMaxCharCount(_b.Length) + 1; if (_c.Length < m) _c = new char[m]; }
                    }
                    if (from == 0) { byte[] p = _e.GetPreamble(); if (p.Length > 0 && Starts(_b, k, p)) from = p.Length; }
                }
                _n = _d.GetChars(_b, from, k - from, _c, 0, false);
            }
            return true;
        }
        public override int Peek() { Live(); return _at < _n || Fill() ? _c[_at] : -1; }
        public override int Read() { Live(); return _at < _n || Fill() ? _c[_at++] : -1; }
        public override int Read(char[] buffer, int index, int count) {
            if (buffer == null) throw new ArgumentNullException("buffer", "Buffer cannot be null.");
            if (index < 0 || count < 0) throw new ArgumentOutOfRangeException(index < 0 ? "index" : "count", "Non-negative number required.");
            if (buffer.Length - index < count) throw new ArgumentException("Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection.");
            Live();
            if (count == 0 || _at >= _n && !Fill()) return 0;
            int k = Math.Min(count, _n - _at);
            Array.Copy(_c, _at, buffer, index, k);
            _at += k;
            return k;
        }
        public override string ReadToEnd() { Live(); StringBuilder b = new StringBuilder(_n - _at); do { b.Append(_c, _at, _n - _at); _at = _n; } while (Fill()); return b.ToString(); }
        public override string ReadLine() {
            Live();
            if (_at >= _n && !Fill()) return null;
            StringBuilder b = null;
            do {
                int i = _at;
                while (i < _n && _c[i] != '\r' && _c[i] != '\n') i++;
                if (i < _n) {
                    string s = b == null ? new string(_c, _at, i - _at) : b.Append(_c, _at, i - _at).ToString();
                    bool cr = _c[i] == '\r';
                    _at = i + 1;
                    if (cr && (_at < _n || Fill()) && _c[_at] == '\n') _at++;
                    return s;
                }
                if (b == null) b = new StringBuilder(80);
                b.Append(_c, _at, _n - _at);
                _at = _n;
            } while (Fill());
            return b.ToString();
        }
        protected override void Dispose(bool disposing) { if (_s != null) { if (!_leave && disposing) _s.Close(); _s = null; } }
    }
    [Serializable] public class StringReader : TextReader {
        string _s; int _i;
        public StringReader(string s) { if (s == null) throw new ArgumentNullException("s"); _s = s; }
        void Live() { if (_s == null) throw Closed(); }
        public override int Peek() { Live(); return _i < _s.Length ? _s[_i] : -1; }
        public override int Read() { Live(); return _i < _s.Length ? _s[_i++] : -1; }
        public override int Read(char[] buffer, int index, int count) { Live(); int k = Math.Min(count, _s.Length - _i); if (k > 0) { _s.CopyTo(_i, buffer, index, k); _i += k; } return Math.Max(k, 0); }
        public override string ReadToEnd() { Live(); string r = _s.Substring(_i); _i = _s.Length; return r; }
        public override string ReadLine() { Live(); if (_i >= _s.Length) return null; int i = _i; while (i < _s.Length && _s[i] != '\r' && _s[i] != '\n') i++; string r = _s.Substring(_i, i - _i); if (i + 1 < _s.Length && _s[i] == '\r' && _s[i + 1] == '\n') i++; _i = Math.Min(i + 1, _s.Length); return r; }
        protected override void Dispose(bool disposing) { _s = null; }
    }

    [Serializable] public abstract class TextWriter : MarshalByRefObject, IDisposable {
        public static readonly TextWriter Null = new Nothing();
        class Nothing : TextWriter {
            public override Encoding Encoding { get { return Encoding.Unicode; } }
            public override void Write(char[] b, int i, int n) { }
            public override void Write(string s) { }
            public override void WriteLine() { }
            public override void WriteLine(string s) { }
            public override void WriteLine(object s) { }
        }
        protected char[] CoreNewLine = { '\r', '\n' };
        internal string Eol { get { return CoreNewLine.Length == 2 && CoreNewLine[0] == '\r' && CoreNewLine[1] == '\n' ? "\r\n" : new string(CoreNewLine); } }
        IFormatProvider _p;
        protected TextWriter() { }
        protected TextWriter(IFormatProvider formatProvider) { _p = formatProvider; }
        public virtual IFormatProvider FormatProvider { get { return _p ?? CultureInfo.CurrentCulture; } }
        public abstract Encoding Encoding { get; }
        public virtual string NewLine { get { return Eol; } set { CoreNewLine = (value ?? "\r\n").ToCharArray(); } }
        public virtual void Close() { Dispose(true); GC.SuppressFinalize(this); }
        public void Dispose() { Dispose(true); GC.SuppressFinalize(this); }
        protected virtual void Dispose(bool disposing) { }
        public virtual void Flush() { }
        public virtual void Write(char value) { }
        public virtual void Write(char[] buffer) { if (buffer != null) Write(buffer, 0, buffer.Length); }
        public virtual void Write(char[] buffer, int index, int count) { if (buffer == null) throw new ArgumentNullException("buffer", "Buffer cannot be null."); if (index < 0 || count < 0 || buffer.Length - index < count) throw new ArgumentException("Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection."); for (int i = 0; i < count; i++) Write(buffer[index + i]); }
        public virtual void Write(bool value) { Write(value ? "True" : "False"); }
        public virtual void Write(int value) { Write(value.ToString(FormatProvider)); }
        public virtual void Write(uint value) { Write(value.ToString(FormatProvider)); }
        public virtual void Write(long value) { Write(value.ToString(FormatProvider)); }
        public virtual void Write(ulong value) { Write(value.ToString(FormatProvider)); }
        public virtual void Write(float value) { Write(value.ToString(FormatProvider)); }
        public virtual void Write(double value) { Write(value.ToString(FormatProvider)); }
        public virtual void Write(decimal value) { Write(value.ToString(FormatProvider)); }
        public virtual void Write(string value) { if (value != null) Write(value.ToCharArray()); }
        public virtual void Write(object value) { if (value != null) { IFormattable f = value as IFormattable; Write(f != null ? f.ToString(null, FormatProvider) : value.ToString()); } }
        public virtual void Write(string format, object arg0) { Write(string.Format(FormatProvider, format, arg0)); }
        public virtual void Write(string format, object arg0, object arg1) { Write(string.Format(FormatProvider, format, arg0, arg1)); }
        public virtual void Write(string format, object arg0, object arg1, object arg2) { Write(string.Format(FormatProvider, format, arg0, arg1, arg2)); }
        public virtual void Write(string format, params object[] arg) { Write(string.Format(FormatProvider, format, arg)); }
        public virtual void WriteLine() { Write(CoreNewLine); }
        public virtual void WriteLine(char value) { Write(value); WriteLine(); }
        public virtual void WriteLine(char[] buffer) { Write(buffer); WriteLine(); }
        public virtual void WriteLine(char[] buffer, int index, int count) { Write(buffer, index, count); WriteLine(); }
        public virtual void WriteLine(bool value) { WriteLine(value ? "True" : "False"); }
        public virtual void WriteLine(int value) { WriteLine(value.ToString(FormatProvider)); }
        public virtual void WriteLine(uint value) { WriteLine(value.ToString(FormatProvider)); }
        public virtual void WriteLine(long value) { WriteLine(value.ToString(FormatProvider)); }
        public virtual void WriteLine(ulong value) { WriteLine(value.ToString(FormatProvider)); }
        public virtual void WriteLine(float value) { WriteLine(value.ToString(FormatProvider)); }
        public virtual void WriteLine(double value) { WriteLine(value.ToString(FormatProvider)); }
        public virtual void WriteLine(decimal value) { WriteLine(value.ToString(FormatProvider)); }
        public virtual void WriteLine(string value) { Write(value + Eol); }
        public virtual void WriteLine(object value) { if (value == null) { WriteLine(); return; } IFormattable f = value as IFormattable; WriteLine(f != null ? f.ToString(null, FormatProvider) : value.ToString()); }
        public virtual void WriteLine(string format, object arg0) { WriteLine(string.Format(FormatProvider, format, arg0)); }
        public virtual void WriteLine(string format, object arg0, object arg1) { WriteLine(string.Format(FormatProvider, format, arg0, arg1)); }
        public virtual void WriteLine(string format, object arg0, object arg1, object arg2) { WriteLine(string.Format(FormatProvider, format, arg0, arg1, arg2)); }
        public virtual void WriteLine(string format, params object[] arg) { WriteLine(string.Format(FormatProvider, format, arg)); }
        public virtual Task WriteAsync(char value) { return Task.Run(() => Write(value)); }
        public virtual Task WriteAsync(string value) { return Task.Run(() => Write(value)); }
        public virtual Task WriteAsync(char[] buffer, int index, int count) { return Task.Run(() => Write(buffer, index, count)); }
        public Task WriteAsync(char[] buffer) { return buffer == null ? Task.CompletedTask : WriteAsync(buffer, 0, buffer.Length); }
        public virtual Task WriteLineAsync(char value) { return Task.Run(() => WriteLine(value)); }
        public virtual Task WriteLineAsync(char[] buffer, int index, int count) { return Task.Run(() => WriteLine(buffer, index, count)); }
        public Task WriteLineAsync(char[] buffer) { return buffer == null ? WriteLineAsync() : WriteLineAsync(buffer, 0, buffer.Length); }
        public virtual Task WriteLineAsync() { return Task.Run(() => WriteLine()); }
        public virtual Task WriteLineAsync(string value) { return Task.Run(() => WriteLine(value)); }
        public virtual Task FlushAsync() { return Task.Run(() => Flush()); }
        public static TextWriter Synchronized(TextWriter writer) { if (writer == null) throw new ArgumentNullException("writer"); return writer is Safe ? writer : new Safe(writer); }
        sealed class Safe : TextWriter {
            TextWriter _w;
            public Safe(TextWriter w) { _w = w; }
            public override Encoding Encoding { get { return _w.Encoding; } }
            public override IFormatProvider FormatProvider { get { return _w.FormatProvider; } }
            public override string NewLine { get { return _w.NewLine; } set { lock (this) _w.NewLine = value; } }
            public override void Flush() { lock (this) _w.Flush(); }
            public override void Close() { lock (this) _w.Close(); }
            protected override void Dispose(bool disposing) { if (disposing) lock (this) _w.Dispose(); }
            public override void Write(char v) { lock (this) _w.Write(v); }
            public override void Write(char[] b) { lock (this) _w.Write(b); }
            public override void Write(char[] b, int i, int n) { lock (this) _w.Write(b, i, n); }
            public override void Write(string v) { lock (this) _w.Write(v); }
            public override void Write(object v) { lock (this) _w.Write(v); }
            public override void Write(string f, params object[] a) { lock (this) _w.Write(f, a); }
            public override void WriteLine() { lock (this) _w.WriteLine(); }
            public override void WriteLine(char v) { lock (this) _w.WriteLine(v); }
            public override void WriteLine(char[] b) { lock (this) _w.WriteLine(b); }
            public override void WriteLine(char[] b, int i, int n) { lock (this) _w.WriteLine(b, i, n); }
            public override void WriteLine(string v) { lock (this) _w.WriteLine(v); }
            public override void WriteLine(object v) { lock (this) _w.WriteLine(v); }
            public override void WriteLine(string f, params object[] a) { lock (this) _w.WriteLine(f, a); }
        }
    }
    [Serializable] public class StreamWriter : TextWriter {
        public new static readonly StreamWriter Null = new StreamWriter(Stream.Null, new UTF8Encoding(false), 128);
        Stream _s; Encoding _e; Encoder _d; char[] _c; byte[] _b; int _n; bool _auto, _bom, _leave;
        public StreamWriter(Stream stream) : this(stream, new UTF8Encoding(false, true), 1024) { }
        public StreamWriter(Stream stream, Encoding encoding) : this(stream, encoding, 1024) { }
        public StreamWriter(Stream stream, Encoding encoding, int bufferSize) : this(stream, encoding, bufferSize, false) { }
        public StreamWriter(Stream stream, Encoding encoding, int bufferSize, bool leaveOpen) { if (stream == null) throw new ArgumentNullException("stream"); if (encoding == null) throw new ArgumentNullException("encoding"); if (!stream.CanWrite) throw new ArgumentException("Stream was not writable."); if (bufferSize <= 0) throw new ArgumentOutOfRangeException("bufferSize", "Positive number required."); Start(stream, encoding, bufferSize); _leave = leaveOpen; }
        public StreamWriter(string path) : this(path, false, new UTF8Encoding(false, true), 1024) { }
        public StreamWriter(string path, bool append) : this(path, append, new UTF8Encoding(false, true), 1024) { }
        public StreamWriter(string path, bool append, Encoding encoding) : this(path, append, encoding, 1024) { }
        public StreamWriter(string path, bool append, Encoding encoding, int bufferSize) { if (path == null) throw new ArgumentNullException("path"); if (path.Length == 0) throw new ArgumentException("Empty path name is not legal."); if (encoding == null) throw new ArgumentNullException("encoding"); Start(new FileStream(path, append ? FileMode.Append : FileMode.Create, FileAccess.Write, FileShare.Read, 4096), encoding, bufferSize); }
        void Start(Stream s, Encoding e, int size) { _s = s; _e = e; _d = e.GetEncoder(); _c = new char[Math.Max(size, 128)]; _b = new byte[e.GetMaxByteCount(_c.Length)]; if (s.CanSeek && s.Position > 0) _bom = true; }
        public virtual bool AutoFlush { get { return _auto; } set { _auto = value; if (value) Push(true, false); } }
        public virtual Stream BaseStream { get { return _s; } }
        public override Encoding Encoding { get { return _e; } }
        void Push(bool stream, bool end) {
            if (_s == null) throw new ObjectDisposedException(null, "Cannot write to a closed TextWriter.");
            if (_n == 0 && !stream && !end) return;
            // 앞의 표시는 처음 내보낼 때 한 번 쓴다. 아무것도 안 쓰고 닫아도 표시는 남는다
            if (!_bom) { _bom = true; byte[] p = _e.GetPreamble(); if (p.Length > 0) _s.Write(p, 0, p.Length); }
            int k = _d.GetBytes(_c, 0, _n, _b, 0, end);
            _n = 0;
            if (k > 0) _s.Write(_b, 0, k);
            if (stream) _s.Flush();
        }
        public override void Flush() { Push(true, true); }
        public override void Write(char value) { if (_n == _c.Length) Push(false, false); _c[_n++] = value; if (_auto) Push(true, false); }
        public override void Write(char[] buffer) { if (buffer != null) Write(buffer, 0, buffer.Length); }
        public override void Write(char[] buffer, int index, int count) { if (buffer == null) throw new ArgumentNullException("buffer", "Buffer cannot be null."); while (count > 0) { if (_n == _c.Length) Push(false, false); int k = Math.Min(count, _c.Length - _n); Array.Copy(buffer, index, _c, _n, k); _n += k; index += k; count -= k; } if (_auto) Push(true, false); }
        public override void Write(string value) { if (value == null) return; for (int i = 0; i < value.Length;) { if (_n == _c.Length) Push(false, false); int k = Math.Min(value.Length - i, _c.Length - _n); value.CopyTo(i, _c, _n, k); _n += k; i += k; } if (_auto) Push(true, false); }
        protected override void Dispose(bool disposing) { if (_s == null) return; try { if (disposing) Push(true, true); } finally { if (!_leave) { if (disposing) _s.Close(); _s = null; } } } // 밑의 흐름을 남겨 두는 쓰개는 닫은 뒤에도 쓸 수 있다(진짜도 그렇다. Console.Out이 이것에 기댄다)
    }
    [Serializable] public class StringWriter : TextWriter {
        StringBuilder _b; bool _open = true;
        public StringWriter() : this(new StringBuilder(), null) { }
        public StringWriter(IFormatProvider formatProvider) : this(new StringBuilder(), formatProvider) { }
        public StringWriter(StringBuilder sb) : this(sb, null) { }
        public StringWriter(StringBuilder sb, IFormatProvider formatProvider) : base(formatProvider) { if (sb == null) throw new ArgumentNullException("sb", "Buffer cannot be null."); _b = sb; }
        public override Encoding Encoding { get { return new UnicodeEncoding(false, false); } }
        public virtual StringBuilder GetStringBuilder() { return _b; }
        void Live() { if (!_open) throw new ObjectDisposedException(null, "Cannot write to a closed TextWriter."); }
        public override void Write(char value) { Live(); _b.Append(value); }
        public override void Write(char[] buffer, int index, int count) { Live(); _b.Append(buffer, index, count); }
        public override void Write(string value) { Live(); _b.Append(value); }
        protected override void Dispose(bool disposing) { _open = false; }
        public override string ToString() { return _b.ToString(); }
    }

    public class BinaryReader : IDisposable {
        Stream _s; Encoding _e; Decoder _d; byte[] _b = new byte[16]; bool _leave; int _peek = -1;
        public BinaryReader(Stream input) : this(input, new UTF8Encoding()) { }
        public BinaryReader(Stream input, Encoding encoding) : this(input, encoding, false) { }
        public BinaryReader(Stream input, Encoding encoding, bool leaveOpen) { if (input == null) throw new ArgumentNullException("input"); if (encoding == null) throw new ArgumentNullException("encoding"); if (!input.CanRead) throw new ArgumentException("Stream was not readable."); _s = input; _e = encoding; _d = encoding.GetDecoder(); _leave = leaveOpen; }
        public virtual Stream BaseStream { get { return _s; } }
        public virtual void Close() { Dispose(true); }
        public void Dispose() { Dispose(true); }
        protected virtual void Dispose(bool disposing) { if (disposing && _s != null && !_leave) _s.Close(); _s = null; }
        void Live() { if (_s == null) throw new ObjectDisposedException(null, "Cannot access a closed file."); }
        static Exception End() { return new EndOfStreamException("Unable to read beyond the end of the stream."); }
        protected virtual void FillBuffer(int numBytes) { Live(); int k = 0; while (k < numBytes) { int m = _s.Read(_b, k, numBytes - k); if (m == 0) throw End(); k += m; } }
        public virtual byte ReadByte() { Live(); int v = _s.ReadByte(); if (v < 0) throw End(); return (byte)v; }
        public virtual sbyte ReadSByte() { return (sbyte)ReadByte(); }
        public virtual bool ReadBoolean() { return ReadByte() != 0; }
        public virtual short ReadInt16() { FillBuffer(2); return BitConverter.ToInt16(_b, 0); }
        public virtual ushort ReadUInt16() { FillBuffer(2); return BitConverter.ToUInt16(_b, 0); }
        public virtual int ReadInt32() { FillBuffer(4); return BitConverter.ToInt32(_b, 0); }
        public virtual uint ReadUInt32() { FillBuffer(4); return BitConverter.ToUInt32(_b, 0); }
        public virtual long ReadInt64() { FillBuffer(8); return BitConverter.ToInt64(_b, 0); }
        public virtual ulong ReadUInt64() { FillBuffer(8); return BitConverter.ToUInt64(_b, 0); }
        public virtual float ReadSingle() { FillBuffer(4); return BitConverter.ToSingle(_b, 0); }
        public virtual double ReadDouble() { FillBuffer(8); return BitConverter.ToDouble(_b, 0); }
        public virtual decimal ReadDecimal() { FillBuffer(16); return new decimal(new int[] { BitConverter.ToInt32(_b, 0), BitConverter.ToInt32(_b, 4), BitConverter.ToInt32(_b, 8), BitConverter.ToInt32(_b, 12) }); }
        protected internal int Read7BitEncodedInt() { int v = 0, s = 0; byte b; do { if (s == 35) throw new FormatException("Too many bytes in what should have been a 7 bit encoded Int32."); b = ReadByte(); v |= (b & 127) << s; s += 7; } while ((b & 128) != 0); return v; }
        public virtual string ReadString() { int n = Read7BitEncodedInt(); if (n < 0) throw new IOException("BinaryReader encountered an invalid string length of " + n + " characters."); byte[] b = ReadBytes(n); if (b.Length < n) throw End(); return _e.GetString(b); }
        public virtual byte[] ReadBytes(int count) { if (count < 0) throw new ArgumentOutOfRangeException("count", "Non-negative number required."); Live(); byte[] r = new byte[count]; int k = 0; while (k < count) { int m = _s.Read(r, k, count - k); if (m == 0) break; k += m; } if (k < count) Array.Resize(ref r, k); return r; }
        public virtual int Read() {
            Live();
            if (_peek >= 0) { int p = _peek; _peek = -1; return p; }
            char[] c = new char[2]; byte[] b = new byte[1];
            for (;;) { int v = _s.ReadByte(); if (v < 0) return -1; b[0] = (byte)v; int n = _d.GetChars(b, 0, 1, c, 0); if (n == 2) _peek = c[1]; if (n > 0) return c[0]; }
        }
        public virtual int PeekChar() { Live(); if (!_s.CanSeek) return -1; long p = _s.Position; int c = Read(); _s.Position = p; return c; }
        public virtual char ReadChar() { int c = Read(); if (c < 0) throw End(); return (char)c; }
        public virtual char[] ReadChars(int count) { if (count < 0) throw new ArgumentOutOfRangeException("count", "Non-negative number required."); char[] r = new char[count]; int n = 0; while (n < count) { int c = Read(); if (c < 0) break; r[n++] = (char)c; } if (n < count) Array.Resize(ref r, n); return r; }
        public virtual int Read(char[] buffer, int index, int count) { char[] c = ReadChars(count); c.CopyTo(buffer, index); return c.Length; }
        public virtual int Read(byte[] buffer, int index, int count) { Live(); return _s.Read(buffer, index, count); }
    }
    [Serializable] public class BinaryWriter : IDisposable {
        public static readonly BinaryWriter Null = new BinaryWriter();
        protected Stream OutStream; Encoding _e; bool _leave;
        protected BinaryWriter() { OutStream = Stream.Null; _e = new UTF8Encoding(false, true); }
        public BinaryWriter(Stream output) : this(output, new UTF8Encoding(false, true)) { }
        public BinaryWriter(Stream output, Encoding encoding) : this(output, encoding, false) { }
        public BinaryWriter(Stream output, Encoding encoding, bool leaveOpen) { if (output == null) throw new ArgumentNullException("output"); if (encoding == null) throw new ArgumentNullException("encoding"); if (!output.CanWrite) throw new ArgumentException("Stream was not writable."); OutStream = output; _e = encoding; _leave = leaveOpen; }
        public virtual Stream BaseStream { get { Flush(); return OutStream; } }
        public virtual void Close() { Dispose(true); }
        public void Dispose() { Dispose(true); }
        protected virtual void Dispose(bool disposing) { if (disposing) { if (_leave) OutStream.Flush(); else OutStream.Close(); } }
        public virtual void Flush() { OutStream.Flush(); }
        public virtual long Seek(int offset, SeekOrigin origin) { return OutStream.Seek(offset, origin); }
        public virtual void Write(byte[] buffer) { if (buffer == null) throw new ArgumentNullException("buffer"); OutStream.Write(buffer, 0, buffer.Length); }
        public virtual void Write(byte[] buffer, int index, int count) { OutStream.Write(buffer, index, count); }
        public virtual void Write(bool value) { OutStream.WriteByte(value ? (byte)1 : (byte)0); }
        public virtual void Write(byte value) { OutStream.WriteByte(value); }
        public virtual void Write(sbyte value) { OutStream.WriteByte((byte)value); }
        public virtual void Write(char ch) { if (char.IsSurrogate(ch)) throw new ArgumentException("Unicode surrogate characters must be written out as pairs together in the same call, not individually. Consider passing in a character array instead."); Write(_e.GetBytes(new char[] { ch })); }
        public virtual void Write(char[] chars) { if (chars == null) throw new ArgumentNullException("chars"); Write(_e.GetBytes(chars)); }
        public virtual void Write(char[] chars, int index, int count) { Write(_e.GetBytes(chars, index, count)); }
        public virtual void Write(short value) { Write(BitConverter.GetBytes(value)); }
        public virtual void Write(ushort value) { Write(BitConverter.GetBytes(value)); }
        public virtual void Write(int value) { Write(BitConverter.GetBytes(value)); }
        public virtual void Write(uint value) { Write(BitConverter.GetBytes(value)); }
        public virtual void Write(long value) { Write(BitConverter.GetBytes(value)); }
        public virtual void Write(ulong value) { Write(BitConverter.GetBytes(value)); }
        public virtual void Write(float value) { Write(BitConverter.GetBytes(value)); }
        public virtual void Write(double value) { Write(BitConverter.GetBytes(value)); }
        public virtual void Write(decimal value) { foreach (int i in decimal.GetBits(value)) Write(i); }
        protected void Write7BitEncodedInt(int value) { uint v = (uint)value; while (v >= 128) { Write((byte)(v | 128)); v >>= 7; } Write((byte)v); }
        public virtual void Write(string value) { if (value == null) throw new ArgumentNullException("value"); byte[] b = _e.GetBytes(value); Write7BitEncodedInt(b.Length); OutStream.Write(b, 0, b.Length); }
    }
}
