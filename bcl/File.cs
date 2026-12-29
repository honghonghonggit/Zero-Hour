// 경로, 파일, 폴더, 드라이브
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

namespace System.IO {
    public static unsafe class Path {
        public static readonly char DirectorySeparatorChar = '\\', AltDirectorySeparatorChar = '/', VolumeSeparatorChar = ':', PathSeparator = ';';
        // 글자가 둘째부터 넷째까지, 그다음 0부터 31까지다. 순서도 .NET과 같게 둔다
        static char[] Bad(string tail) { char[] r = new char[36 + tail.Length]; "\"<>|".CopyTo(0, r, 0, 4); for (int i = 0; i < 32; i++) r[4 + i] = (char)i; tail.CopyTo(0, r, 36, tail.Length); return r; }
        static readonly char[] _bad = Bad("");
        [Obsolete] public static readonly char[] InvalidPathChars = Bad("");
        public static char[] GetInvalidPathChars() { return Bad(""); }
        public static char[] GetInvalidFileNameChars() { return Bad(":*?\\/"); }
        static void Check(string p) { if (p.IndexOfAny(_bad) >= 0) throw new ArgumentException("Illegal characters in path."); }
        static bool Sep(char c) { return c == '\\' || c == '/'; }
        static int Dot(string p) { for (int i = p.Length - 1; i >= 0; i--) { if (p[i] == '.') return i; if (Sep(p[i]) || p[i] == ':') break; } return -1; }
        public static string ChangeExtension(string path, string extension) { if (path == null) return null; Check(path); int i = Dot(path); string s = i < 0 ? path : path.Substring(0, i); if (extension != null && path.Length != 0) { if (extension.Length == 0 || extension[0] != '.') s += "."; s += extension; } return s; }
        public static string Combine(string path1, string path2) {
            if (path1 == null || path2 == null) throw new ArgumentNullException(path1 == null ? "path1" : "path2");
            Check(path1); Check(path2);
            if (path2.Length == 0) return path1;
            if (path1.Length == 0 || IsPathRooted(path2)) return path2;
            char c = path1[path1.Length - 1];
            return Sep(c) || c == ':' ? path1 + path2 : path1 + "\\" + path2;
        }
        public static string Combine(string path1, string path2, string path3) { return Combine(Combine(path1, path2), path3); }
        public static string Combine(string path1, string path2, string path3, string path4) { return Combine(Combine(Combine(path1, path2), path3), path4); }
        public static string Combine(params string[] paths) { if (paths == null) throw new ArgumentNullException("paths"); string r = ""; foreach (string p in paths) { if (p == null) throw new ArgumentNullException("paths"); r = Combine(r, p); } return r; }
        static int Root(string p) {
            int n = p.Length;
            if (n >= 2 && Sep(p[0]) && Sep(p[1])) { int i = 2, k = 2; while (i < n && (!Sep(p[i]) || --k > 0)) i++; return i; }
            if (n >= 1 && Sep(p[0])) return 1;
            return n >= 2 && p[1] == ':' ? n >= 3 && Sep(p[2]) ? 3 : 2 : 0;
        }
        /// /를 \로, 겹친 \를 하나로 (맨 앞의 두 개는 둔다)
        static string Tidy(string p) { StringBuilder b = new StringBuilder(p.Length); foreach (char x in p) { char c = x == '/' ? '\\' : x; if (c == '\\' && b.Length > 1 && b[b.Length - 1] == '\\') continue; b.Append(c); } return b.ToString(); }
        public static string GetDirectoryName(string path) {
            if (path == null) return null;
            Check(path);
            if (path.Trim().Length == 0) throw new ArgumentException("The path is not of a legal form.");
            path = Tidy(path);
            int root = Root(path), i = path.Length;
            if (i <= root) return null;
            while (i > root && !Sep(path[--i])) { }
            return path.Substring(0, i);
        }
        public static string GetExtension(string path) { if (path == null) return null; Check(path); int i = Dot(path); return i < 0 || i == path.Length - 1 ? "" : path.Substring(i); }
        public static string GetFileName(string path) { if (path == null) return null; Check(path); int i = path.Length; while (i > 0 && !Sep(path[i - 1]) && path[i - 1] != ':') i--; return path.Substring(i); }
        public static string GetFileNameWithoutExtension(string path) { path = GetFileName(path); if (path == null) return null; int i = path.LastIndexOf('.'); return i < 0 ? path : path.Substring(0, i); }
        public static bool HasExtension(string path) { return !string.IsNullOrEmpty(GetExtension(path)); }
        public static bool IsPathRooted(string path) { if (path == null) return false; Check(path); return path.Length >= 1 && Sep(path[0]) || path.Length >= 2 && path[1] == ':'; }
        public static string GetPathRoot(string path) { if (path == null) return null; Check(path); path = Tidy(path); return path.Substring(0, Root(path)); }
        public static string GetFullPath(string path) {
            if (path == null) throw new ArgumentNullException("path");
            Check(path);
            if (path.Trim().Length == 0) throw new ArgumentException("The path is not of a legal form.");
            if (path[0] == ':' || path.IndexOf(':', Math.Min(2, path.Length)) >= 0 && !path.StartsWith("\\\\", StringComparison.Ordinal)) throw new NotSupportedException("The given path's format is not supported.");
            char[] b = new char[300];
            for (;;) {
                int n;
                fixed (char* p = b) n = Native.GetFullPathNameW(path, b.Length, p, IntPtr.Zero);
                if (n == 0) throw Native.Error(path);
                if (n < b.Length) return new string(b, 0, n);
                b = new char[n + 1];
            }
        }
        public static string GetTempPath() { char* b = stackalloc char[300]; return new string(b, 0, Native.GetTempPathW(300, b)); }
        public static string GetTempFileName() { char* b = stackalloc char[300]; if (Native.GetTempFileNameW(GetTempPath(), "tmp", 0, b) == 0) throw Native.Error(null); return new string(b); }
        public static string GetRandomFileName() { byte[] b = Guid.NewGuid().ToByteArray(); char[] r = new char[12]; for (int i = 0; i < 12; i++) r[i] = "abcdefghijklmnopqrstuvwxyz012345"[(b[i] ^ b[(i + 5) % 16] >> 3) & 31]; r[8] = '.'; return new string(r); }
    }

    public static unsafe class File {
        static readonly Encoding Plain = new UTF8Encoding(false, true);
        internal static string Full(string path) { if (path == null) throw new ArgumentNullException("path", "Path cannot be null."); if (path.Length == 0) throw new ArgumentException("Empty path name is not legal."); return Path.GetFullPath(path); }
        public static bool Exists(string path) {
            try { if (string.IsNullOrEmpty(path)) return false; string p = Path.GetFullPath(path); Native.Attr a; return p[p.Length - 1] != '\\' && Native.Stat(p, out a) && (a.attr & 16) == 0; }
            catch (ArgumentException) { } catch (NotSupportedException) { } catch (IOException) { }
            return false;
        }
        public static FileStream Open(string path, FileMode mode) { return Open(path, mode, mode == FileMode.Append ? FileAccess.Write : FileAccess.ReadWrite, FileShare.None); }
        public static FileStream Open(string path, FileMode mode, FileAccess access) { return Open(path, mode, access, FileShare.None); }
        public static FileStream Open(string path, FileMode mode, FileAccess access, FileShare share) { return new FileStream(path, mode, access, share); }
        public static FileStream OpenRead(string path) { return new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read); }
        public static FileStream OpenWrite(string path) { return new FileStream(path, FileMode.OpenOrCreate, FileAccess.Write, FileShare.None); }
        public static FileStream Create(string path) { return Create(path, 4096); }
        public static FileStream Create(string path, int bufferSize) { return new FileStream(path, FileMode.Create, FileAccess.ReadWrite, FileShare.None, bufferSize); }
        public static FileStream Create(string path, int bufferSize, FileOptions options) { return new FileStream(path, FileMode.Create, FileAccess.ReadWrite, FileShare.None, bufferSize, options); }
        public static StreamReader OpenText(string path) { return new StreamReader(path); }
        public static StreamWriter CreateText(string path) { return new StreamWriter(path, false); }
        public static StreamWriter AppendText(string path) { return new StreamWriter(path, true); }
        public static byte[] ReadAllBytes(string path) {
            using (FileStream f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 1)) {
                long n = f.Length;
                if (n > int.MaxValue) throw new IOException("The file is too long. This operation is currently limited to supporting files less than 2 gigabytes in size.");
                byte[] r = new byte[n];
                for (int k = 0, m; k < r.Length; k += m) if ((m = f.Read(r, k, r.Length - k)) == 0) throw new EndOfStreamException("Unable to read beyond the end of the stream.");
                return r;
            }
        }
        public static void WriteAllBytes(string path, byte[] bytes) { if (path == null) throw new ArgumentNullException("path", "Path cannot be null."); if (bytes == null) throw new ArgumentNullException("bytes"); using (FileStream f = new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.Read)) f.Write(bytes, 0, bytes.Length); }
        public static string ReadAllText(string path) { return ReadAllText(path, Encoding.UTF8); }
        public static string ReadAllText(string path, Encoding encoding) { using (StreamReader r = new StreamReader(path, encoding, true)) return r.ReadToEnd(); }
        static void Put(string path, bool append, string s, Encoding e) { using (StreamWriter w = new StreamWriter(path, append, e)) w.Write(s); }
        public static void WriteAllText(string path, string contents) { Put(path, false, contents, Plain); }
        public static void WriteAllText(string path, string contents, Encoding encoding) { Put(path, false, contents, encoding); }
        public static void AppendAllText(string path, string contents) { Put(path, true, contents, Plain); }
        public static void AppendAllText(string path, string contents, Encoding encoding) { Put(path, true, contents, encoding); }
        public static string[] ReadAllLines(string path) { return ReadAllLines(path, Encoding.UTF8); }
        public static string[] ReadAllLines(string path, Encoding encoding) { return new List<string>(Lines(new StreamReader(path, encoding))).ToArray(); }
        public static IEnumerable<string> ReadLines(string path) { return Lines(new StreamReader(path, Encoding.UTF8)); }
        public static IEnumerable<string> ReadLines(string path, Encoding encoding) { return Lines(new StreamReader(path, encoding)); }
        static IEnumerable<string> Lines(StreamReader r) { using (r) for (string s; (s = r.ReadLine()) != null;) yield return s; }
        static void Put(string path, bool append, IEnumerable<string> contents, Encoding e) { if (path == null) throw new ArgumentNullException("path"); if (contents == null) throw new ArgumentNullException("contents"); using (StreamWriter w = new StreamWriter(path, append, e)) foreach (string s in contents) w.WriteLine(s); }
        public static void WriteAllLines(string path, string[] contents) { Put(path, false, (IEnumerable<string>)contents, Plain); }
        public static void WriteAllLines(string path, string[] contents, Encoding encoding) { Put(path, false, (IEnumerable<string>)contents, encoding); }
        public static void WriteAllLines(string path, IEnumerable<string> contents) { Put(path, false, contents, Plain); }
        public static void WriteAllLines(string path, IEnumerable<string> contents, Encoding encoding) { Put(path, false, contents, encoding); }
        public static void AppendAllLines(string path, IEnumerable<string> contents) { Put(path, true, contents, Plain); }
        public static void AppendAllLines(string path, IEnumerable<string> contents, Encoding encoding) { Put(path, true, contents, encoding); }
        public static void Delete(string path) { string p = Full(path); if (!Native.DeleteFileW(p)) { int e = Marshal.GetLastWin32Error(); if (e != 2) throw Native.Error(e, p); } }
        static void Two(string a, string b) { if (a == null) throw new ArgumentNullException("sourceFileName", "File name cannot be null."); if (b == null) throw new ArgumentNullException("destFileName", "File name cannot be null."); if (a.Length == 0) throw new ArgumentException("Empty file name is not legal.", "sourceFileName"); if (b.Length == 0) throw new ArgumentException("Empty file name is not legal.", "destFileName"); }
        public static void Copy(string sourceFileName, string destFileName) { Copy(sourceFileName, destFileName, false); }
        public static void Copy(string sourceFileName, string destFileName, bool overwrite) {
            Two(sourceFileName, destFileName);
            string a = Path.GetFullPath(sourceFileName), b = Path.GetFullPath(destFileName);
            if (!Native.CopyFileW(a, b, !overwrite)) { int e = Marshal.GetLastWin32Error(); throw Native.Error(e == 183 ? 80 : e, Exists(a) ? b : a); }
        }
        public static void Move(string sourceFileName, string destFileName) {
            Two(sourceFileName, destFileName);
            string a = Path.GetFullPath(sourceFileName), b = Path.GetFullPath(destFileName);
            if (!Exists(a)) throw Native.Error(2, a);
            if (!Native.MoveFileExW(a, b, 2)) { int e = Marshal.GetLastWin32Error(); throw Native.Error(e == 80 ? 183 : e, null); }
        }
        public static void Replace(string sourceFileName, string destinationFileName, string destinationBackupFileName) { Replace(sourceFileName, destinationFileName, destinationBackupFileName, false); }
        public static void Replace(string sourceFileName, string destinationFileName, string destinationBackupFileName, bool ignoreMetadataErrors) {
            string a = Full(sourceFileName), b = Full(destinationFileName);
            if (!Exists(a) || !Exists(b)) throw new FileNotFoundException("Unable to find the specified file.");
            if (destinationBackupFileName != null && !Native.MoveFileExW(b, Full(destinationBackupFileName), 3)) throw Native.Error(b);
            if (!Native.MoveFileExW(a, b, 3)) throw Native.Error(a);
        }
        public static FileAttributes GetAttributes(string path) { string p = Full(path); Native.Attr a; if (!Native.Stat(p, out a)) throw Native.Error(p); return (FileAttributes)a.attr; }
        public static void SetAttributes(string path, FileAttributes fileAttributes) { string p = Full(path); if (!Native.SetFileAttributesW(p, (int)fileAttributes)) throw Native.Error(p); }
        // 없는 파일의 시각은 1601년이다
        static DateTime Stamp(string path, int which) { Native.Attr a; Native.Stat(Full(path), out a); return DateTime.FromFileTimeUtc(which == 0 ? a.made : which == 1 ? a.read : a.wrote); }
        public static DateTime GetCreationTime(string path) { return Stamp(path, 0).ToLocalTime(); }
        public static DateTime GetCreationTimeUtc(string path) { return Stamp(path, 0); }
        public static DateTime GetLastAccessTime(string path) { return Stamp(path, 1).ToLocalTime(); }
        public static DateTime GetLastAccessTimeUtc(string path) { return Stamp(path, 1); }
        public static DateTime GetLastWriteTime(string path) { return Stamp(path, 2).ToLocalTime(); }
        public static DateTime GetLastWriteTimeUtc(string path) { return Stamp(path, 2); }
        internal static void Stamp(string path, int which, DateTime t) {
            string p = Full(path);
            IntPtr h = Native.CreateFileW(p, 0x100, 7, IntPtr.Zero, 3, 0x2000000, IntPtr.Zero);
            if (h == (IntPtr)(-1)) throw Native.Error(p);
            long v = t.ToFileTime();
            bool ok = Native.SetFileTime(h, which == 0 ? &v : null, which == 1 ? &v : null, which == 2 ? &v : null);
            int e = Marshal.GetLastWin32Error();
            Native.CloseHandle(h);
            if (!ok) throw Native.Error(e, p);
        }
        internal static DateTime Utc(DateTime t) { return DateTime.SpecifyKind(t, DateTimeKind.Utc); }
        public static void SetCreationTime(string path, DateTime creationTime) { Stamp(path, 0, creationTime); }
        public static void SetCreationTimeUtc(string path, DateTime creationTimeUtc) { Stamp(path, 0, Utc(creationTimeUtc)); }
        public static void SetLastAccessTime(string path, DateTime lastAccessTime) { Stamp(path, 1, lastAccessTime); }
        public static void SetLastAccessTimeUtc(string path, DateTime lastAccessTimeUtc) { Stamp(path, 1, Utc(lastAccessTimeUtc)); }
        public static void SetLastWriteTime(string path, DateTime lastWriteTime) { Stamp(path, 2, lastWriteTime); }
        public static void SetLastWriteTimeUtc(string path, DateTime lastWriteTimeUtc) { Stamp(path, 2, Utc(lastWriteTimeUtc)); }
    }

    public static unsafe class Directory {
        static string Full(string path) { if (path == null) throw new ArgumentNullException("path"); if (path.Length == 0) throw new ArgumentException("Path cannot be the empty string or all whitespace."); return Path.GetFullPath(path); }
        internal static string Bare(string p) { return p.Length > 3 && p[p.Length - 1] == '\\' ? p.Substring(0, p.Length - 1) : p; }
        public static bool Exists(string path) {
            try { if (string.IsNullOrEmpty(path)) return false; Native.Attr a; return Native.Stat(Bare(Path.GetFullPath(path)), out a) && (a.attr & 16) != 0; }
            catch (ArgumentException) { } catch (NotSupportedException) { } catch (IOException) { }
            return false;
        }
        public static DirectoryInfo CreateDirectory(string path) {
            string p = Bare(Full(path));
            Stack<string> todo = new Stack<string>();
            for (string q = p; q != null && !Exists(q); q = Path.GetDirectoryName(q)) todo.Push(q);
            while (todo.Count > 0) { string q = todo.Pop(); if (!Native.CreateDirectoryW(q, IntPtr.Zero)) { int e = Marshal.GetLastWin32Error(); if (e != 183 || !Exists(q)) throw Native.Error(e, q); } }
            return new DirectoryInfo(path);
        }
        static Exception NotDir() { return new IOException("The directory name is invalid.\r\n", unchecked((int)0x8007010B)); }
        public static void Delete(string path) { Delete(path, false); }
        public static void Delete(string path, bool recursive) {
            string p = Bare(Full(path));
            Native.Attr a;
            if (!Native.Stat(p, out a)) throw Native.Error(3, p);
            if ((a.attr & 16) == 0) throw NotDir();
            if (recursive) foreach (Item i in Items(p, "*")) if (i.dir) Delete(p + "\\" + i.name, true); else if (!Native.DeleteFileW(p + "\\" + i.name)) throw Native.Error(i.name);
            if (!Native.RemoveDirectoryW(p)) { int e = Marshal.GetLastWin32Error(); throw e == 145 ? new IOException("The directory is not empty.\r\n", unchecked((int)0x80070091)) : Native.Error(e, p); }
        }
        public static void Move(string sourceDirName, string destDirName) {
            string a = Bare(Full(sourceDirName)), b = Bare(Full(destDirName));
            if (string.Equals(a, b, StringComparison.OrdinalIgnoreCase)) throw new IOException("Source and destination path must be different.");
            if (!Native.MoveFileExW(a, b, 0)) { int e = Marshal.GetLastWin32Error(); throw e == 2 || e == 3 ? Native.Error(3, a) : Native.Error(e == 80 ? 183 : e, null); }
        }
        internal struct Item { public string name; public bool dir; public int attr; }
        internal static List<Item> Items(string dir, string pattern) {
            List<Item> r = new List<Item>();
            Native.Found f;
            IntPtr h = Native.FindFirstFileW((dir[dir.Length - 1] == '\\' ? dir : dir + "\\") + pattern, &f);
            if (h == (IntPtr)(-1)) { int e = Marshal.GetLastWin32Error(); if (e == 2 || e == 18) return r; throw e == 267 ? NotDir() : Native.Error(e, dir); }
            do { Item i; i.name = new string(f.name); if (i.name == "." || i.name == "..") continue; i.attr = f.a.attr; i.dir = (i.attr & 16) != 0; r.Add(i); } while (Native.FindNextFileW(h, &f));
            Native.FindClose(h);
            return r;
        }
        /// want가 1이면 파일, 2면 폴더, 3이면 둘 다. 한 층을 다 준 뒤에 안쪽으로 들어간다
        internal static List<string> List(string path, string pattern, SearchOption option, int want) {
            if (path == null) throw new ArgumentNullException("path");
            if (pattern == null) throw new ArgumentNullException("searchPattern");
            if ((uint)option > 1) throw new ArgumentOutOfRangeException("searchOption", "Enum value was out of legal range.");
            string full = Bare(Full(path));
            if (!Exists(full)) throw File.Exists(full) ? NotDir() : Native.Error(3, full);
            pattern = pattern.TrimEnd();
            List<string> r = new List<string>();
            if (pattern.Length > 0) Walk(full, path, pattern == "." ? "*" : pattern, option, want, r);
            return r;
        }
        static void Walk(string full, string shown, string pattern, SearchOption option, int want, List<string> r) {
            foreach (Item i in Items(full, pattern)) if ((want & (i.dir ? 2 : 1)) != 0) r.Add(Path.Combine(shown, i.name));
            if (option == SearchOption.AllDirectories) foreach (Item i in Items(full, "*")) if (i.dir && (i.attr & 1024) == 0) Walk(Path.Combine(full, i.name), Path.Combine(shown, i.name), pattern, option, want, r);
        }
        public static string[] GetFiles(string path) { return List(path, "*", 0, 1).ToArray(); }
        public static string[] GetFiles(string path, string searchPattern) { return List(path, searchPattern, 0, 1).ToArray(); }
        public static string[] GetFiles(string path, string searchPattern, SearchOption searchOption) { return List(path, searchPattern, searchOption, 1).ToArray(); }
        public static string[] GetDirectories(string path) { return List(path, "*", 0, 2).ToArray(); }
        public static string[] GetDirectories(string path, string searchPattern) { return List(path, searchPattern, 0, 2).ToArray(); }
        public static string[] GetDirectories(string path, string searchPattern, SearchOption searchOption) { return List(path, searchPattern, searchOption, 2).ToArray(); }
        public static string[] GetFileSystemEntries(string path) { return List(path, "*", 0, 3).ToArray(); }
        public static string[] GetFileSystemEntries(string path, string searchPattern) { return List(path, searchPattern, 0, 3).ToArray(); }
        public static string[] GetFileSystemEntries(string path, string searchPattern, SearchOption searchOption) { return List(path, searchPattern, searchOption, 3).ToArray(); }
        public static IEnumerable<string> EnumerateFiles(string path) { return List(path, "*", 0, 1); }
        public static IEnumerable<string> EnumerateFiles(string path, string searchPattern) { return List(path, searchPattern, 0, 1); }
        public static IEnumerable<string> EnumerateFiles(string path, string searchPattern, SearchOption searchOption) { return List(path, searchPattern, searchOption, 1); }
        public static IEnumerable<string> EnumerateDirectories(string path) { return List(path, "*", 0, 2); }
        public static IEnumerable<string> EnumerateDirectories(string path, string searchPattern) { return List(path, searchPattern, 0, 2); }
        public static IEnumerable<string> EnumerateDirectories(string path, string searchPattern, SearchOption searchOption) { return List(path, searchPattern, searchOption, 2); }
        public static IEnumerable<string> EnumerateFileSystemEntries(string path) { return List(path, "*", 0, 3); }
        public static IEnumerable<string> EnumerateFileSystemEntries(string path, string searchPattern) { return List(path, searchPattern, 0, 3); }
        public static IEnumerable<string> EnumerateFileSystemEntries(string path, string searchPattern, SearchOption searchOption) { return List(path, searchPattern, searchOption, 3); }
        public static string GetCurrentDirectory() { char* b = stackalloc char[600]; return new string(b, 0, Native.GetCurrentDirectoryW(600, b)); }
        public static void SetCurrentDirectory(string path) { string p = Full(path); if (!Native.SetCurrentDirectoryW(p)) { int e = Marshal.GetLastWin32Error(); throw Native.Error(e == 2 ? 3 : e, p); } }
        public static string GetDirectoryRoot(string path) { return Path.GetPathRoot(Full(path)); }
        public static DirectoryInfo GetParent(string path) { string s = Path.GetDirectoryName(Full(path)); return s == null ? null : new DirectoryInfo(s); }
        public static string[] GetLogicalDrives() { return Environment.GetLogicalDrives(); }
        public static DateTime GetCreationTime(string path) { return File.GetCreationTime(path); }
        public static DateTime GetCreationTimeUtc(string path) { return File.GetCreationTimeUtc(path); }
        public static DateTime GetLastWriteTime(string path) { return File.GetLastWriteTime(path); }
        public static DateTime GetLastWriteTimeUtc(string path) { return File.GetLastWriteTimeUtc(path); }
        public static DateTime GetLastAccessTime(string path) { return File.GetLastAccessTime(path); }
        public static DateTime GetLastAccessTimeUtc(string path) { return File.GetLastAccessTimeUtc(path); }
        public static void SetCreationTime(string path, DateTime creationTime) { File.Stamp(path, 0, creationTime); }
        public static void SetLastWriteTime(string path, DateTime lastWriteTime) { File.Stamp(path, 2, lastWriteTime); }
        public static void SetLastAccessTime(string path, DateTime lastAccessTime) { File.Stamp(path, 1, lastAccessTime); }
    }
    [Serializable] public abstract class FileSystemInfo : MarshalByRefObject {
        protected string FullPath, OriginalPath;
        internal Native.Attr _a; internal bool _known, _there;
        internal string _show; // ToString으로 보일 글. 목록에서 나온 것은 이름만 보인다
        internal void Load() { if (!_known) Refresh(); }
        public void Refresh() { _known = true; _there = Native.Stat(Directory.Bare(FullPath), out _a); }
        public virtual string FullName { get { return FullPath; } }
        public string Extension { get { return Path.GetExtension(FullPath); } }
        public abstract string Name { get; }
        public abstract bool Exists { get; }
        public abstract void Delete();
        public FileAttributes Attributes { get { Load(); return _there ? (FileAttributes)_a.attr : (FileAttributes)(-1); } set { File.SetAttributes(FullPath, value); _known = false; } }
        void Put(int which, DateTime t) { File.Stamp(FullPath, which, t); _known = false; }
        public DateTime CreationTimeUtc { get { Load(); return DateTime.FromFileTimeUtc(_a.made); } set { Put(0, File.Utc(value)); } }
        public DateTime CreationTime { get { return CreationTimeUtc.ToLocalTime(); } set { Put(0, value); } }
        public DateTime LastAccessTimeUtc { get { Load(); return DateTime.FromFileTimeUtc(_a.read); } set { Put(1, File.Utc(value)); } }
        public DateTime LastAccessTime { get { return LastAccessTimeUtc.ToLocalTime(); } set { Put(1, value); } }
        public DateTime LastWriteTimeUtc { get { Load(); return DateTime.FromFileTimeUtc(_a.wrote); } set { Put(2, File.Utc(value)); } }
        public DateTime LastWriteTime { get { return LastWriteTimeUtc.ToLocalTime(); } set { Put(2, value); } }
        public override string ToString() { return _show; }
    }
    [Serializable] public sealed class FileInfo : FileSystemInfo {
        public FileInfo(string fileName) { if (fileName == null) throw new ArgumentNullException("fileName"); OriginalPath = _show = fileName; FullPath = Path.GetFullPath(fileName); }
        internal static FileInfo Listed(string s) { FileInfo f = new FileInfo(s); f._show = f.Name; return f; }
        public override string Name { get { return Path.GetFileName(FullPath); } }
        public override bool Exists { get { Load(); return _there && (_a.attr & 16) == 0; } }
        public long Length { get { Load(); if (!_there || (_a.attr & 16) != 0) throw new FileNotFoundException("Could not find file '" + OriginalPath + "'.", OriginalPath); return _a.Size; } }
        public string DirectoryName { get { return Path.GetDirectoryName(FullPath); } }
        public DirectoryInfo Directory { get { string s = DirectoryName; return s == null ? null : new DirectoryInfo(s); } }
        public bool IsReadOnly { get { return (Attributes & FileAttributes.ReadOnly) != 0; } set { Attributes = value ? Attributes | FileAttributes.ReadOnly : Attributes & ~FileAttributes.ReadOnly; } }
        public override void Delete() { File.Delete(FullPath); }
        public FileStream Open(FileMode mode) { return File.Open(FullPath, mode); }
        public FileStream Open(FileMode mode, FileAccess access) { return File.Open(FullPath, mode, access); }
        public FileStream Open(FileMode mode, FileAccess access, FileShare share) { return File.Open(FullPath, mode, access, share); }
        public FileStream OpenRead() { return File.OpenRead(FullPath); }
        public FileStream OpenWrite() { return File.OpenWrite(FullPath); }
        public FileStream Create() { return File.Create(FullPath); }
        public StreamReader OpenText() { return new StreamReader(FullPath); }
        public StreamWriter CreateText() { return new StreamWriter(FullPath, false); }
        public StreamWriter AppendText() { return new StreamWriter(FullPath, true); }
        public FileInfo CopyTo(string destFileName) { return CopyTo(destFileName, false); }
        public FileInfo CopyTo(string destFileName, bool overwrite) { File.Copy(FullPath, destFileName, overwrite); return new FileInfo(destFileName); }
        public void MoveTo(string destFileName) { File.Move(FullPath, destFileName); OriginalPath = _show = destFileName; FullPath = Path.GetFullPath(destFileName); _known = false; }
    }
    [Serializable] public sealed class DirectoryInfo : FileSystemInfo {
        public DirectoryInfo(string path) { if (path == null) throw new ArgumentNullException("path"); OriginalPath = _show = path; FullPath = Path.GetFullPath(path); }
        internal static DirectoryInfo Listed(string s) { DirectoryInfo d = new DirectoryInfo(s); d._show = d.Name; return d; }
        public override string Name { get { string p = Directory.Bare(FullPath); return p.Length <= 3 ? p : Path.GetFileName(p); } }
        public override bool Exists { get { Load(); return _there && (_a.attr & 16) != 0; } }
        public DirectoryInfo Parent { get { string p = Path.GetDirectoryName(Directory.Bare(FullPath)); return p == null ? null : Listed(p); } }
        public DirectoryInfo Root { get { return new DirectoryInfo(Path.GetPathRoot(FullPath)); } }
        public void Create() { Directory.CreateDirectory(FullPath); _known = false; }
        public DirectoryInfo CreateSubdirectory(string path) { return Directory.CreateDirectory(Path.Combine(FullPath, path)); }
        public override void Delete() { Directory.Delete(FullPath, false); }
        public void Delete(bool recursive) { Directory.Delete(FullPath, recursive); }
        public void MoveTo(string destDirName) { Directory.Move(FullPath, destDirName); FullPath = Path.GetFullPath(destDirName); OriginalPath = _show = destDirName; _known = false; }
        public FileInfo[] GetFiles() { return GetFiles("*", 0); }
        public FileInfo[] GetFiles(string searchPattern) { return GetFiles(searchPattern, 0); }
        public FileInfo[] GetFiles(string searchPattern, SearchOption searchOption) { return Directory.List(FullPath, searchPattern, searchOption, 1).ConvertAll(s => FileInfo.Listed(s)).ToArray(); }
        public DirectoryInfo[] GetDirectories() { return GetDirectories("*", 0); }
        public DirectoryInfo[] GetDirectories(string searchPattern) { return GetDirectories(searchPattern, 0); }
        public DirectoryInfo[] GetDirectories(string searchPattern, SearchOption searchOption) { return Directory.List(FullPath, searchPattern, searchOption, 2).ConvertAll(s => Listed(s)).ToArray(); }
        public FileSystemInfo[] GetFileSystemInfos() { return GetFileSystemInfos("*"); }
        public FileSystemInfo[] GetFileSystemInfos(string searchPattern) { return GetFileSystemInfos(searchPattern, 0); }
        public FileSystemInfo[] GetFileSystemInfos(string searchPattern, SearchOption searchOption) { return Directory.List(FullPath, searchPattern, searchOption, 3).ConvertAll(s => Directory.Exists(s) ? Listed(s) : (FileSystemInfo)FileInfo.Listed(s)).ToArray(); }
        public IEnumerable<FileInfo> EnumerateFiles() { return GetFiles(); }
        public IEnumerable<FileInfo> EnumerateFiles(string searchPattern) { return GetFiles(searchPattern); }
        public IEnumerable<FileInfo> EnumerateFiles(string searchPattern, SearchOption searchOption) { return GetFiles(searchPattern, searchOption); }
        public IEnumerable<DirectoryInfo> EnumerateDirectories() { return GetDirectories(); }
        public IEnumerable<DirectoryInfo> EnumerateDirectories(string searchPattern) { return GetDirectories(searchPattern); }
        public IEnumerable<DirectoryInfo> EnumerateDirectories(string searchPattern, SearchOption searchOption) { return GetDirectories(searchPattern, searchOption); }
        public IEnumerable<FileSystemInfo> EnumerateFileSystemInfos() { return GetFileSystemInfos(); } public IEnumerable<FileSystemInfo> EnumerateFileSystemInfos(string searchPattern) { return GetFileSystemInfos(searchPattern); } public IEnumerable<FileSystemInfo> EnumerateFileSystemInfos(string searchPattern, SearchOption searchOption) { return GetFileSystemInfos(searchPattern, searchOption); }
    }
    [Serializable] public sealed unsafe class DriveInfo {
        string _n;
        public DriveInfo(string driveName) { if (driveName == null) throw new ArgumentNullException("driveName"); char c = driveName.Length > 0 ? char.ToUpperInvariant(driveName[0]) : '?'; if (c < 'A' || c > 'Z') throw new ArgumentException("Object must be a root directory (\"C:\\\") or a drive letter (\"C\")."); _n = driveName[0] + ":\\"; }
        public string Name { get { return _n; } }
        public DriveType DriveType { get { return (DriveType)Native.GetDriveTypeW(_n); } }
        public bool IsReady { get { return Directory.Exists(_n); } }
        public DirectoryInfo RootDirectory { get { return new DirectoryInfo(_n); } }
        long Space(int i) { long a, b, c; if (!Native.GetDiskFreeSpaceExW(_n, out a, out b, out c)) throw Native.Error(_n); return i == 0 ? a : i == 1 ? b : c; }
        public long AvailableFreeSpace { get { return Space(0); } }
        public long TotalSize { get { return Space(1); } }
        public long TotalFreeSpace { get { return Space(2); } }
        string Volume(bool label) { char* a = stackalloc char[64]; char* b = stackalloc char[64]; int x, y, z; if (!Native.GetVolumeInformationW(_n, a, 64, &x, &y, &z, b, 64)) throw Native.Error(_n); return new string(label ? a : b); }
        public string DriveFormat { get { return Volume(false); } }
        public string VolumeLabel { get { return Volume(true); } set { throw new UnauthorizedAccessException("Access to the path '" + _n + "' is denied."); } }
        public static DriveInfo[] GetDrives() { return Array.ConvertAll(Environment.GetLogicalDrives(), s => new DriveInfo(s)); }
        public override string ToString() { return _n; }
    }
}
