// 흐름과 읽개, 쓰개. 파일은 모두 가짜 PC의 kernel32를 부른다.
// 그래야 "무엇이 파일을 망쳤나"가 네이티브 프로그램과 똑같이 잡힌다.
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.Win32.SafeHandles;

namespace System.IO {
    static unsafe class Native {
        [DllImport("kernel32")] internal static extern void ExitProcess(uint code);
        [DllImport("kernel32")] internal static extern bool CloseHandle(IntPtr h);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern IntPtr CreateFileW(string name, uint access, int share, IntPtr sec, int how, int flags, IntPtr template);
        [DllImport("kernel32", SetLastError = true)] internal static extern bool ReadFile(IntPtr h, byte* to, int n, out int done, IntPtr o);
        [DllImport("kernel32", SetLastError = true)] internal static extern bool WriteFile(IntPtr h, byte* from, int n, out int done, IntPtr o);
        [DllImport("kernel32", SetLastError = true)] internal static extern bool SetFilePointerEx(IntPtr h, long to, out long at, int from);
        [DllImport("kernel32", SetLastError = true)] internal static extern bool GetFileSizeEx(IntPtr h, out long n);
        [DllImport("kernel32", SetLastError = true)] internal static extern bool SetEndOfFile(IntPtr h);
        [DllImport("kernel32", SetLastError = true)] internal static extern bool FlushFileBuffers(IntPtr h);
        [DllImport("kernel32", SetLastError = true)] internal static extern int GetFileType(IntPtr h);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern int GetFullPathNameW(string name, int n, char* to, IntPtr part);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern bool GetFileAttributesExW(string name, int level, Attr* a);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern bool SetFileAttributesW(string name, int a);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern bool DeleteFileW(string name);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern bool CopyFileW(string a, string b, bool fail);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern bool MoveFileExW(string a, string b, int flags);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern bool CreateDirectoryW(string name, IntPtr sec);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern bool RemoveDirectoryW(string name);
        [DllImport("kernel32", SetLastError = true)] internal static extern int GetCurrentDirectoryW(int n, char* to);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern bool SetCurrentDirectoryW(string name);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern IntPtr FindFirstFileW(string name, Found* f);
        [DllImport("kernel32", SetLastError = true)] internal static extern bool FindNextFileW(IntPtr h, Found* f);
        [DllImport("kernel32")] internal static extern bool FindClose(IntPtr h);
        [DllImport("kernel32", SetLastError = true)] internal static extern int GetTempPathW(int n, char* to);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern int GetTempFileNameW(string dir, string pre, int id, char* to);
        [DllImport("kernel32", SetLastError = true)] internal static extern bool SetFileTime(IntPtr h, long* made, long* read, long* wrote);
        [DllImport("kernel32")] static extern int FormatMessageW(int flags, IntPtr src, int id, int lang, char* to, int n, IntPtr args);
        [DllImport("kernel32")] static extern int GetModuleFileNameW(IntPtr m, char* to, int n);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern int GetDriveTypeW(string root);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern bool GetDiskFreeSpaceExW(string root, out long mine, out long total, out long free);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern bool GetVolumeInformationW(string root, char* name, int n, int* serial, int* max, int* flags, char* fs, int m);
        [StructLayout(LayoutKind.Sequential, Pack = 4)] internal struct Attr { public int attr; public long made, read, wrote; public uint high, low; public long Size { get { return (long)high << 32 | low; } } }
        [StructLayout(LayoutKind.Sequential, Pack = 4)] internal struct Found { public Attr a; public int r0, r1; public fixed char name[260]; public fixed char alt[14]; }
        internal static string ModuleName() { char* b = stackalloc char[520]; return new string(b, 0, GetModuleFileNameW(IntPtr.Zero, b, 520)); }
        internal static string Message(int e) {
            char* b = stackalloc char[512];
            int n = FormatMessageW(0x3200, IntPtr.Zero, e, 0, b, 512, IntPtr.Zero);
            return n == 0 ? "Unknown error (0x" + e.ToString("x") + ")" : new string(b, 0, n).TrimEnd('\r', '\n', ' ');
        }
        internal static Exception Error(string path) { return Error(Marshal.GetLastWin32Error(), path); }
        internal static Exception Error(int e, string path) {
            int hr = e | unchecked((int)0x80070000);
            switch (e) {
                case 2: return path == null ? new FileNotFoundException("Unable to find the specified file.") : new FileNotFoundException("Could not find file '" + path + "'.", path);
                case 3: return new DirectoryNotFoundException(path == null ? "Could not find a part of the path." : "Could not find a part of the path '" + path + "'.");
                case 5: return new UnauthorizedAccessException(path == null ? "Access to the path is denied." : "Access to the path '" + path + "' is denied.");
                case 15: return new DriveNotFoundException("Could not find the drive '" + path + "'. The drive might not be ready or might not be mapped.");
                case 32: return new IOException(path == null ? "The process cannot access the file because it is being used by another process." : "The process cannot access the file '" + path + "' because it is being used by another process.", hr);
                case 80: return new IOException("The file '" + path + "' already exists.", hr);
                case 183: return new IOException(path == null ? "Cannot create a file when that file already exists.\r\n" : "Cannot create '" + path + "' because a file or directory with the same name already exists.", hr);
                case 206: return new PathTooLongException("The specified path, file name, or both are too long. The fully qualified file name must be less than 260 characters, and the directory name must be less than 248 characters.");
                case 995: return new OperationCanceledException();
            }
            return new IOException(Message(e) + "\r\n", hr);
        }
        internal static bool Stat(string path, out Attr a) { Attr r; bool ok = GetFileAttributesExW(path, 0, &r); a = ok ? r : default(Attr); return ok; }
    }

    public enum SeekOrigin { Begin, Current, End }
    public enum FileMode { CreateNew = 1, Create, Open, OpenOrCreate, Truncate, Append }
    [Flags] public enum FileAccess { Read = 1, Write = 2, ReadWrite = 3 }
    [Flags] public enum FileShare { None = 0, Read = 1, Write = 2, ReadWrite = 3, Delete = 4, Inheritable = 16 }
    [Flags] public enum FileOptions { None = 0, WriteThrough = -2147483648, Asynchronous = 1073741824, RandomAccess = 268435456, DeleteOnClose = 67108864, SequentialScan = 134217728, Encrypted = 16384 }
    [Flags] public enum FileAttributes { ReadOnly = 1, Hidden = 2, System = 4, Directory = 16, Archive = 32, Device = 64, Normal = 128, Temporary = 256, SparseFile = 512, ReparsePoint = 1024, Compressed = 2048, Offline = 4096, NotContentIndexed = 8192, Encrypted = 16384, IntegrityStream = 32768, NoScrubData = 131072 }
    public enum SearchOption { TopDirectoryOnly, AllDirectories }
    public enum DriveType { Unknown, NoRootDirectory, Removable, Fixed, Network, CDRom, Ram }

    [Serializable] public abstract class Stream : MarshalByRefObject, IDisposable {
        public static readonly Stream Null = new Nothing();
        public abstract bool CanRead { get; }
        public abstract bool CanSeek { get; }
        public abstract bool CanWrite { get; }
        public virtual bool CanTimeout { get { return false; } }
        public abstract long Length { get; }
        public abstract long Position { get; set; }
        static Exception NoTime() { return new InvalidOperationException("Timeouts are not supported on this stream."); }
        public virtual int ReadTimeout { get { throw NoTime(); } set { throw NoTime(); } }
        public virtual int WriteTimeout { get { throw NoTime(); } set { throw NoTime(); } }
        public abstract void Flush();
        public abstract int Read(byte[] buffer, int offset, int count);
        public abstract long Seek(long offset, SeekOrigin origin);
        public abstract void SetLength(long value);
        public abstract void Write(byte[] buffer, int offset, int count);
        public virtual int ReadByte() { byte[] b = new byte[1]; return Read(b, 0, 1) == 0 ? -1 : b[0]; }
        public virtual void WriteByte(byte value) { Write(new byte[] { value }, 0, 1); }
        public virtual void Close() { Dispose(true); GC.SuppressFinalize(this); }
        public void Dispose() { Close(); }
        protected virtual void Dispose(bool disposing) { }
        public void CopyTo(Stream destination) { CopyTo(destination, 81920); }
        public virtual void CopyTo(Stream destination, int bufferSize) {
            if (destination == null) throw new ArgumentNullException("destination");
            if (bufferSize <= 0) throw new ArgumentOutOfRangeException("bufferSize", "Positive number required.");
            if (!CanRead && !CanWrite) throw new ObjectDisposedException(null, "Cannot access a closed Stream.");
            if (!CanRead) throw new NotSupportedException("Stream does not support reading.");
            if (!destination.CanWrite) throw destination.CanRead ? new NotSupportedException("Stream does not support writing.") : (Exception)new ObjectDisposedException("destination", "Cannot access a closed Stream.");
            byte[] b = new byte[bufferSize];
            for (int n; (n = Read(b, 0, b.Length)) != 0;) destination.Write(b, 0, n);
        }
        public Task CopyToAsync(Stream destination) { return CopyToAsync(destination, 81920, CancellationToken.None); }
        public Task CopyToAsync(Stream destination, int bufferSize) { return CopyToAsync(destination, bufferSize, CancellationToken.None); }
        public virtual Task CopyToAsync(Stream destination, int bufferSize, CancellationToken cancellationToken) { return Task.Run(() => CopyTo(destination, bufferSize), cancellationToken); }
        public Task FlushAsync() { return FlushAsync(CancellationToken.None); }
        public virtual Task FlushAsync(CancellationToken cancellationToken) { return Task.Run(() => Flush(), cancellationToken); }
        public Task<int> ReadAsync(byte[] buffer, int offset, int count) { return ReadAsync(buffer, offset, count, CancellationToken.None); }
        public virtual Task<int> ReadAsync(byte[] buffer, int offset, int count, CancellationToken cancellationToken) { return Task.Run(() => Read(buffer, offset, count), cancellationToken); }
        public Task WriteAsync(byte[] buffer, int offset, int count) { return WriteAsync(buffer, offset, count, CancellationToken.None); }
        public virtual Task WriteAsync(byte[] buffer, int offset, int count, CancellationToken cancellationToken) { return Task.Run(() => Write(buffer, offset, count), cancellationToken); }
        public virtual IAsyncResult BeginRead(byte[] buffer, int offset, int count, AsyncCallback callback, object state) { return Task.Begin(() => Read(buffer, offset, count), callback, state); }
        public virtual int EndRead(IAsyncResult asyncResult) { return Task.End<int>(asyncResult); }
        public virtual IAsyncResult BeginWrite(byte[] buffer, int offset, int count, AsyncCallback callback, object state) { return Task.Begin(() => { Write(buffer, offset, count); return 0; }, callback, state); }
        public virtual void EndWrite(IAsyncResult asyncResult) { Task.End<int>(asyncResult); }
        public static Stream Synchronized(Stream stream) { return stream; }
        internal static NotSupportedException NoSeek() { return new NotSupportedException("Stream does not support seeking."); }
        internal static void Check(byte[] buffer, int offset, int count) {
            if (buffer == null) throw new ArgumentNullException("buffer", "Buffer cannot be null.");
            if (offset < 0) throw new ArgumentOutOfRangeException("offset", "Non-negative number required.");
            if (count < 0) throw new ArgumentOutOfRangeException("count", "Non-negative number required.");
            if (buffer.Length - offset < count) throw new ArgumentException("Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection.");
        }
        sealed class Nothing : Stream {
            public override bool CanRead { get { return true; } }
            public override bool CanSeek { get { return true; } }
            public override bool CanWrite { get { return true; } }
            public override long Length { get { return 0; } }
            public override long Position { get { return 0; } set { } }
            public override void Flush() { }
            public override int Read(byte[] b, int o, int n) { return 0; }
            public override long Seek(long o, SeekOrigin s) { return 0; }
            public override void SetLength(long v) { }
            public override void Write(byte[] b, int o, int n) { }
            public override void Close() { }
        }
    }
    unsafe class ConsoleStream : Stream {
        IntPtr _h; bool _w;
        public ConsoleStream(IntPtr h, bool w) { _h = h; _w = w; }
        public override bool CanRead { get { return !_w; } }
        public override bool CanSeek { get { return false; } }
        public override bool CanWrite { get { return _w; } }
        public override long Length { get { throw NoSeek(); } }
        public override long Position { get { throw NoSeek(); } set { throw NoSeek(); } }
        public override void Flush() { }
        public override long Seek(long o, SeekOrigin s) { throw NoSeek(); }
        public override void SetLength(long v) { throw NoSeek(); }
        public override int Read(byte[] b, int o, int n) { Check(b, o, n); if (n == 0) return 0; int k; fixed (byte* p = b) if (!Native.ReadFile(_h, p + o, n, out k, IntPtr.Zero)) { int e = Marshal.GetLastWin32Error(); if (e == 109) return 0; throw Native.Error(e, null); } return k; }
        public override void Write(byte[] b, int o, int n) { Check(b, o, n); if (n == 0) return; int k; fixed (byte* p = b) Native.WriteFile(_h, p + o, n, out k, IntPtr.Zero); }
    }

    public unsafe class FileStream : Stream {
        SafeFileHandle _h; string _name; FileAccess _a; bool _seek;
        byte[] _b; int _at, _n, _size; bool _dirty; long _pos; // _pos: 버퍼 첫 칸의 파일 자리
        public FileStream(string path, FileMode mode) : this(path, mode, mode == FileMode.Append ? FileAccess.Write : FileAccess.ReadWrite, FileShare.Read, 4096, FileOptions.None) { }
        public FileStream(string path, FileMode mode, FileAccess access) : this(path, mode, access, FileShare.Read, 4096, FileOptions.None) { }
        public FileStream(string path, FileMode mode, FileAccess access, FileShare share) : this(path, mode, access, share, 4096, FileOptions.None) { }
        public FileStream(string path, FileMode mode, FileAccess access, FileShare share, int bufferSize) : this(path, mode, access, share, bufferSize, FileOptions.None) { }
        public FileStream(string path, FileMode mode, FileAccess access, FileShare share, int bufferSize, bool useAsync) : this(path, mode, access, share, bufferSize, FileOptions.None) { }
        public FileStream(string path, FileMode mode, FileAccess access, FileShare share, int bufferSize, FileOptions options) {
            if (path == null) throw new ArgumentNullException("path", "Path cannot be null.");
            if (path.Length == 0) throw new ArgumentException("Empty path name is not legal.");
            if (mode < FileMode.CreateNew || mode > FileMode.Append) throw new ArgumentOutOfRangeException("mode", "Enum value was out of legal range.");
            if (access < FileAccess.Read || access > FileAccess.ReadWrite) throw new ArgumentOutOfRangeException("access", "Enum value was out of legal range.");
            if (bufferSize <= 0) throw new ArgumentOutOfRangeException("bufferSize", "Positive number required.");
            if ((access & FileAccess.Write) == 0 && (mode == FileMode.Truncate || mode == FileMode.CreateNew || mode == FileMode.Create || mode == FileMode.Append)) throw new ArgumentException("Combining FileMode: " + mode + " with FileAccess: " + access + " is invalid.");
            if ((access & FileAccess.Read) != 0 && mode == FileMode.Append) throw new ArgumentException("Append access can be requested only in write-only mode.");
            _name = Path.GetFullPath(path);
            uint want = ((access & FileAccess.Read) != 0 ? 0x80000000 : 0) | ((access & FileAccess.Write) != 0 ? 0x40000000u : 0);
            IntPtr h = Native.CreateFileW(_name, want, (int)share & 7, IntPtr.Zero, mode == FileMode.Append ? 4 : (int)mode, (int)options & ~(int)FileOptions.Asynchronous | 0x100000, IntPtr.Zero);
            if (h == (IntPtr)(-1)) throw Native.Error(_name);
            _h = new SafeFileHandle(h, true);
            Start(access, bufferSize);
            if (mode == FileMode.Append) Native.SetFilePointerEx(h, 0, out _pos, 2);
        }
        public FileStream(SafeFileHandle handle, FileAccess access) : this(handle, access, 4096, false) { }
        public FileStream(SafeFileHandle handle, FileAccess access, int bufferSize) : this(handle, access, bufferSize, false) { }
        public FileStream(SafeFileHandle handle, FileAccess access, int bufferSize, bool isAsync) { if (handle == null || handle.IsInvalid) throw new ArgumentException("Invalid handle.", "handle"); _h = handle; _name = "[Unknown]"; Start(access, bufferSize); if (_seek) Native.SetFilePointerEx(H, 0, out _pos, 1); }
        public FileStream(IntPtr handle, FileAccess access) : this(new SafeFileHandle(handle, true), access) { }
        public FileStream(IntPtr handle, FileAccess access, bool ownsHandle) : this(new SafeFileHandle(handle, ownsHandle), access) { }
        void Start(FileAccess a, int size) { _a = a; _size = size; _seek = Native.GetFileType(H) == 1; }
        ~FileStream() { Dispose(false); }
        IntPtr H { get { return _h.DangerousGetHandle(); } }
        void Live() { if (_h.IsClosed) throw new ObjectDisposedException(null, "Cannot access a closed file."); }
        public virtual string Name { get { return _name; } }
        public virtual SafeFileHandle SafeFileHandle { get { Flush(); return _h; } }
        public virtual IntPtr Handle { get { Flush(); return H; } }
        public virtual bool IsAsync { get { return false; } }
        public override bool CanRead { get { return !_h.IsClosed && (_a & FileAccess.Read) != 0; } }
        public override bool CanWrite { get { return !_h.IsClosed && (_a & FileAccess.Write) != 0; } }
        public override bool CanSeek { get { return !_h.IsClosed && _seek; } }
        public override long Length { get { Live(); if (!_seek) throw NoSeek(); long n; if (!Native.GetFileSizeEx(H, out n)) throw Native.Error(_name); return _dirty ? Math.Max(n, _pos + _at) : n; } }
        public override long Position { get { Live(); if (!_seek) throw NoSeek(); return _pos + _at; } set { if (value < 0) throw new ArgumentOutOfRangeException("value", "Non-negative number required."); Seek(value, SeekOrigin.Begin); } }
        // 버퍼는 읽던 것 아니면 쓰던 것 하나다. 바꿀 때 비운다
        void Spill() {
            if (_dirty) { int n = _at; _dirty = false; _at = 0; if (n > 0) Put(_b, 0, n); }
            else if (_n > 0) { long to = _pos + _at; if (_seek && _at != _n) Native.SetFilePointerEx(H, to, out to, 0); _pos = to; _at = _n = 0; }
        }
        void Put(byte[] b, int o, int n) { fixed (byte* p = b) while (n > 0) { int k; if (!Native.WriteFile(H, p + o, n, out k, IntPtr.Zero)) throw Native.Error(_name); o += k; n -= k; _pos += k; } }
        int Get(byte[] b, int o, int n) { int k; fixed (byte* p = b) if (!Native.ReadFile(H, p + o, n, out k, IntPtr.Zero)) { int e = Marshal.GetLastWin32Error(); if (e == 109) return 0; throw Native.Error(e, _name); } return k; }
        public override int Read(byte[] buffer, int offset, int count) {
            Check(buffer, offset, count);
            Live();
            if ((_a & FileAccess.Read) == 0) throw new NotSupportedException("Stream does not support reading.");
            if (_dirty) Spill();
            if (count == 0) return 0;
            if (_at == _n) {
                _pos += _n; _at = _n = 0;
                if (count >= _size) { int k = Get(buffer, offset, count); _pos += k; return k; }
                if (_b == null) _b = new byte[_size];
                _n = Get(_b, 0, _size);
            }
            int m = Math.Min(count, _n - _at);
            Buffer.BlockCopy(_b, _at, buffer, offset, m);
            _at += m;
            // 버퍼에 남은 것보다 많이 달라면 한 번 더 읽어 채운다
            if (m < count && _seek && _n == _size) { _pos += _n; _at = _n = 0; int k = Get(buffer, offset + m, count - m); _pos += k; m += k; }
            return m;
        }
        public override int ReadByte() { if (!_dirty && _at < _n) return _b[_at++]; byte[] b = new byte[1]; return Read(b, 0, 1) == 0 ? -1 : b[0]; }
        public override void Write(byte[] buffer, int offset, int count) {
            Check(buffer, offset, count);
            Live();
            if ((_a & FileAccess.Write) == 0) throw new NotSupportedException("Stream does not support writing.");
            if (!_dirty || _at + count > _size) Spill();
            if (count >= _size) { Put(buffer, offset, count); return; }
            if (count == 0) return;
            if (_b == null) _b = new byte[_size];
            Buffer.BlockCopy(buffer, offset, _b, _at, count);
            _at += count;
            _dirty = true;
        }
        public override void WriteByte(byte value) { if (_dirty && _at < _size) { _b[_at++] = value; return; } Write(new byte[] { value }, 0, 1); }
        public override long Seek(long offset, SeekOrigin origin) {
            Live();
            if (origin < SeekOrigin.Begin || origin > SeekOrigin.End) throw new ArgumentException("Invalid seek origin.");
            if (!_seek) throw NoSeek();
            Spill();
            if (origin == SeekOrigin.Current) { offset += _pos; origin = SeekOrigin.Begin; }
            if (offset < 0 && origin == SeekOrigin.Begin) throw new IOException("An attempt was made to move the file pointer before the beginning of the file.\r\n", unchecked((int)0x80070083));
            if (!Native.SetFilePointerEx(H, offset, out _pos, (int)origin)) throw Native.Error(_name);
            return _pos;
        }
        public override void SetLength(long value) {
            if (value < 0) throw new ArgumentOutOfRangeException("value", "Non-negative number required.");
            Live();
            if ((_a & FileAccess.Write) == 0) throw new NotSupportedException("Stream does not support writing.");
            Spill();
            long old = _pos, x;
            Native.SetFilePointerEx(H, value, out x, 0);
            if (!Native.SetEndOfFile(H)) throw Native.Error(_name);
            Native.SetFilePointerEx(H, Math.Min(old, value), out _pos, 0);
        }
        public override void Flush() { Flush(false); }
        public virtual void Flush(bool flushToDisk) { Live(); Spill(); if (flushToDisk) Native.FlushFileBuffers(H); }
        protected override void Dispose(bool disposing) { if (_h != null && !_h.IsClosed) { try { Spill(); } finally { _h.Close(); } } }
        public virtual void Lock(long position, long length) { }
        public virtual void Unlock(long position, long length) { }
    }

    [Serializable] public class MemoryStream : Stream {
        byte[] _b; int _o, _at, _n, _cap; bool _grow, _write, _open = true, _show;
        public MemoryStream() : this(0) { }
        public MemoryStream(int capacity) { if (capacity < 0) throw new ArgumentOutOfRangeException("capacity", "Capacity must be positive."); _b = new byte[capacity]; _cap = capacity; _grow = _write = _show = true; }
        public MemoryStream(byte[] buffer) : this(buffer, true) { }
        public MemoryStream(byte[] buffer, bool writable) { if (buffer == null) throw new ArgumentNullException("buffer", "Buffer cannot be null."); _b = buffer; _n = _cap = buffer.Length; _write = writable; }
        public MemoryStream(byte[] buffer, int index, int count) : this(buffer, index, count, true, false) { }
        public MemoryStream(byte[] buffer, int index, int count, bool writable) : this(buffer, index, count, writable, false) { }
        public MemoryStream(byte[] buffer, int index, int count, bool writable, bool publiclyVisible) { Check(buffer, index, count); _b = buffer; _o = _at = index; _n = _cap = index + count; _write = writable; _show = publiclyVisible; }
        void Live() { if (!_open) throw new ObjectDisposedException(null, "Cannot access a closed Stream."); }
        static Exception Big(string name) { return new ArgumentOutOfRangeException(name, "Stream length must be non-negative and less than 2^31 - 1 - origin."); }
        public override bool CanRead { get { return _open; } }
        public override bool CanSeek { get { return _open; } }
        public override bool CanWrite { get { return _open && _write; } }
        public override long Length { get { Live(); return _n - _o; } }
        public override long Position { get { Live(); return _at - _o; } set { if (value < 0) throw new ArgumentOutOfRangeException("value", "Non-negative number required."); Live(); if (value > int.MaxValue) throw Big("value"); _at = _o + (int)value; } }
        public virtual int Capacity {
            get { Live(); return _cap - _o; }
            set {
                Live();
                if (value < _n - _o) throw new ArgumentOutOfRangeException("value", "capacity was less than the current size.");
                if (!_grow && value != _cap - _o) throw new NotSupportedException("Memory stream is not expandable.");
                if (_grow && value != _cap) { byte[] b = new byte[value]; Buffer.BlockCopy(_b, 0, b, 0, _n); _b = b; _cap = value; }
            }
        }
        bool Room(int n) { if (n < 0) throw new IOException("Stream was too long."); if (n <= _cap) return false; Capacity = Math.Max(Math.Max(n, 256), _cap * 2); return true; }
        public override void Flush() { }
        public override Task FlushAsync(CancellationToken c) { return Task.CompletedTask; }
        public override Task<int> ReadAsync(byte[] b, int o, int n, CancellationToken c) { return Task.FromResult(Read(b, o, n)); }
        public override Task WriteAsync(byte[] b, int o, int n, CancellationToken c) { Write(b, o, n); return Task.CompletedTask; }
        public virtual byte[] GetBuffer() { if (!_show) throw new UnauthorizedAccessException("MemoryStream's internal buffer cannot be accessed."); return _b; }
        public virtual bool TryGetBuffer(out ArraySegment<byte> buffer) { buffer = _show ? new ArraySegment<byte>(_b, _o, _n - _o) : default(ArraySegment<byte>); return _show; }
        public override int Read(byte[] buffer, int offset, int count) { Check(buffer, offset, count); Live(); int n = Math.Min(_n - _at, count); if (n <= 0) return 0; Buffer.BlockCopy(_b, _at, buffer, offset, n); _at += n; return n; }
        public override int ReadByte() { Live(); return _at >= _n ? -1 : _b[_at++]; }
        public override long Seek(long offset, SeekOrigin loc) {
            Live();
            if (offset > int.MaxValue) throw Big("offset");
            if (loc < SeekOrigin.Begin || loc > SeekOrigin.End) throw new ArgumentException("Invalid seek origin.");
            long t = (loc == SeekOrigin.Begin ? _o : loc == SeekOrigin.Current ? _at : _n) + offset;
            if (t < _o) throw new IOException("An attempt was made to move the position before the beginning of the stream.");
            _at = (int)t;
            return _at - _o;
        }
        void Need() { Live(); if (!_write) throw new NotSupportedException("Stream does not support writing."); }
        public override void SetLength(long value) { if (value < 0 || value > int.MaxValue - _o) throw Big("value"); Need(); int n = _o + (int)value; if (!Room(n) && n > _n) Array.Clear(_b, _n, n - _n); _n = n; if (_at > n) _at = n; }
        void Gap(int end) { if (end < 0 || end > _n) { Room(end); if (_at > _n) Array.Clear(_b, _n, _at - _n); _n = end; } }
        public override void Write(byte[] buffer, int offset, int count) { Check(buffer, offset, count); Need(); Gap(_at + count); Buffer.BlockCopy(buffer, offset, _b, _at, count); _at += count; }
        public override void WriteByte(byte value) { Need(); Gap(_at + 1); _b[_at++] = value; }
        public virtual byte[] ToArray() { byte[] r = new byte[_n - _o]; Buffer.BlockCopy(_b, _o, r, 0, r.Length); return r; }
        public virtual void WriteTo(Stream stream) { if (stream == null) throw new ArgumentNullException("stream", "Stream cannot be null."); Live(); stream.Write(_b, _o, _n - _o); }
        protected override void Dispose(bool disposing) { _open = _write = _grow = false; }
    }
    public unsafe class UnmanagedMemoryStream : Stream {
        byte* _p; long _n, _at; bool _open = true, _w;
        protected UnmanagedMemoryStream() { }
        public UnmanagedMemoryStream(byte* pointer, long length) { _p = pointer; _n = length; }
        public UnmanagedMemoryStream(byte* pointer, long length, long capacity, FileAccess access) { _p = pointer; _n = length; _w = (access & FileAccess.Write) != 0; }
        public override bool CanRead { get { return _open; } }
        public override bool CanSeek { get { return _open; } }
        public override bool CanWrite { get { return _open && _w; } }
        public override long Length { get { return _n; } }
        public override long Position { get { return _at; } set { _at = value; } }
        public byte* PositionPointer { get { return _p + _at; } }
        public override void Flush() { }
        public override int Read(byte[] b, int o, int n) { Check(b, o, n); int k = (int)Math.Max(0, Math.Min(n, _n - _at)); if (k > 0) Marshal.Copy((IntPtr)(_p + _at), b, o, k); _at += k; return k; }
        public override long Seek(long o, SeekOrigin s) { return _at = s == SeekOrigin.Begin ? o : s == SeekOrigin.Current ? _at + o : _n + o; }
        public override void SetLength(long v) { throw new NotSupportedException(); }
        public override void Write(byte[] b, int o, int n) { if (!_w) throw new NotSupportedException("Stream does not support writing."); if (n > _n - _at) throw new NotSupportedException("Unable to expand length of this stream beyond its capacity."); Marshal.Copy(b, o, (IntPtr)(_p + _at), n); _at += n; }
        protected override void Dispose(bool d) { _open = false; }
    }
    public sealed class BufferedStream : Stream {
        Stream _s; byte[] _b; int _at, _n; bool _dirty;
        public BufferedStream(Stream stream) : this(stream, 4096) { }
        public BufferedStream(Stream stream, int bufferSize) { if (stream == null) throw new ArgumentNullException("stream"); if (bufferSize <= 0) throw new ArgumentOutOfRangeException("bufferSize", "'bufferSize' must be greater than zero."); _s = stream; _b = new byte[bufferSize]; }
        public override bool CanRead { get { return _s != null && _s.CanRead; } }
        public override bool CanSeek { get { return _s != null && _s.CanSeek; } }
        public override bool CanWrite { get { return _s != null && _s.CanWrite; } }
        public override long Length { get { if (_dirty) Spill(); return _s.Length; } }
        public override long Position { get { return _s.Position - (_dirty ? 0 : _n) + _at; } set { Seek(value, SeekOrigin.Begin); } }
        void Spill() { if (_dirty) { _dirty = false; _s.Write(_b, 0, _at); } else if (_at != _n && _s.CanSeek) _s.Seek(_at - _n, SeekOrigin.Current); _at = _n = 0; }
        public override void Flush() { Spill(); if (_s.CanWrite) _s.Flush(); }
        public override int Read(byte[] b, int o, int n) { Check(b, o, n); if (_dirty) Spill(); if (_at == _n) { _at = _n = 0; if (n >= _b.Length) return _s.Read(b, o, n); _n = _s.Read(_b, 0, _b.Length); } int k = Math.Min(n, _n - _at); Buffer.BlockCopy(_b, _at, b, o, k); _at += k; if (k < n && k > 0) k += _s.Read(b, o + k, n - k); return k; }
        public override long Seek(long o, SeekOrigin s) { Spill(); return _s.Seek(o, s); }
        public override void SetLength(long v) { Spill(); _s.SetLength(v); }
        public override void Write(byte[] b, int o, int n) { Check(b, o, n); if (!_dirty || _at + n > _b.Length) Spill(); if (n >= _b.Length) { _s.Write(b, o, n); return; } if (n == 0) return; Buffer.BlockCopy(b, o, _b, _at, n); _at += n; _dirty = true; }
        protected override void Dispose(bool d) { if (_s != null) { try { Flush(); } finally { _s.Close(); _s = null; } } }
    }
}
