// 다른 프로그램 켜기(Process), 부른 차례(StackTrace), 자취 남기기(Trace, TraceSource), 파일의 판 정보
using System.Collections;
using System.Collections.Generic;
using System.Collections.Specialized;
using System.ComponentModel;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Security;
using System.Text;
using System.Threading;
using Microsoft.Win32.SafeHandles;

namespace System.Diagnostics {
    public class DataReceivedEventArgs : EventArgs { string _d; internal DataReceivedEventArgs(string d) { _d = d; } public string Data { get { return _d; } } }
    public delegate void DataReceivedEventHandler(object sender, DataReceivedEventArgs e);
    public sealed class ProcessStartInfo {
        internal string _file, _args, _dir; StringDictionary _env; internal bool _hasEnv;
        public ProcessStartInfo() { UseShellExecute = true; Verb = ""; }
        public ProcessStartInfo(string fileName) : this() { _file = fileName; }
        public ProcessStartInfo(string fileName, string arguments) : this(fileName) { _args = arguments; }
        public string FileName { get { return _file ?? ""; } set { _file = value; } }
        public string Arguments { get { return _args ?? ""; } set { _args = value; } }
        public string WorkingDirectory { get { return _dir ?? ""; } set { _dir = value; } }
        public bool UseShellExecute { get; set; }
        public bool CreateNoWindow { get; set; }
        public bool RedirectStandardInput { get; set; }
        public bool RedirectStandardOutput { get; set; }
        public bool RedirectStandardError { get; set; }
        public Encoding StandardOutputEncoding { get; set; }
        public Encoding StandardErrorEncoding { get; set; }
        public ProcessWindowStyle WindowStyle { get; set; }
        public string Verb { get; set; }
        public string[] Verbs { get { return new string[0]; } }
        public bool ErrorDialog { get; set; }
        public IntPtr ErrorDialogParentHandle { get; set; }
        public string UserName { get; set; }
        public string Domain { get; set; }
        public string PasswordInClearText { get; set; }
        public SecureString Password { get; set; }
        public bool LoadUserProfile { get; set; }
        public StringDictionary EnvironmentVariables { get { if (_env == null) { _env = new StringDictionary(); _hasEnv = true; foreach (DictionaryEntry e in System.Environment.GetEnvironmentVariables()) _env[(string)e.Key] = (string)e.Value; } return _env; } }
        IDictionary<string, string> _dict;
        public IDictionary<string, string> Environment { get { return _dict ?? (_dict = new Env(EnvironmentVariables)); } }
        sealed class Env : IDictionary<string, string> {
            StringDictionary _d; internal Env(StringDictionary d) { _d = d; }
            public string this[string k] { get { if (!_d.ContainsKey(k)) throw new KeyNotFoundException(); return _d[k]; } set { _d[k] = value; } }
            public ICollection<string> Keys { get { List<string> l = new List<string>(); foreach (string s in _d.Keys) l.Add(s); return l; } }
            public ICollection<string> Values { get { List<string> l = new List<string>(); foreach (string s in _d.Values) l.Add(s); return l; } }
            public int Count { get { return _d.Count; } }
            public bool IsReadOnly { get { return false; } }
            public void Add(string k, string v) { _d.Add(k, v); }
            public bool ContainsKey(string k) { return _d.ContainsKey(k); }
            public bool Remove(string k) { bool h = _d.ContainsKey(k); _d.Remove(k); return h; }
            public bool TryGetValue(string k, out string v) { v = _d[k]; return _d.ContainsKey(k); }
            public void Add(KeyValuePair<string, string> p) { Add(p.Key, p.Value); }
            public void Clear() { _d.Clear(); }
            public bool Contains(KeyValuePair<string, string> p) { return _d.ContainsKey(p.Key) && _d[p.Key] == p.Value; }
            public bool Remove(KeyValuePair<string, string> p) { return Contains(p) && Remove(p.Key); }
            public void CopyTo(KeyValuePair<string, string>[] a, int i) { foreach (KeyValuePair<string, string> p in this) a[i++] = p; }
            public IEnumerator<KeyValuePair<string, string>> GetEnumerator() { foreach (DictionaryEntry e in _d) yield return new KeyValuePair<string, string>((string)e.Key, (string)e.Value); }
            IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
        }
    }
    public class ProcessModule : Component {
        internal string _path; internal IntPtr _base; internal int _size;
        public string FileName { get { return _path; } }
        public string ModuleName { get { return Path.GetFileName(_path); } }
        public IntPtr BaseAddress { get { return _base; } }
        public int ModuleMemorySize { get { return _size; } }
        public IntPtr EntryPointAddress { get { return _base; } }
        public FileVersionInfo FileVersionInfo { get { return FileVersionInfo.GetVersionInfo(_path); } }
        public override string ToString() { return base.ToString() + " (" + ModuleName + ")"; }
    }
    public class ProcessModuleCollection : ReadOnlyCollectionBase { protected ProcessModuleCollection() { } public ProcessModuleCollection(ProcessModule[] processModules) { InnerList.AddRange(processModules); } public ProcessModule this[int index] { get { return (ProcessModule)InnerList[index]; } } public int IndexOf(ProcessModule module) { return InnerList.IndexOf(module); } public bool Contains(ProcessModule module) { return InnerList.Contains(module); } public void CopyTo(ProcessModule[] array, int index) { InnerList.CopyTo(array, index); } }
    public class ProcessThread : Component { internal int _id; public int Id { get { return _id; } } }
    public class ProcessThreadCollection : ReadOnlyCollectionBase { protected ProcessThreadCollection() { } public ProcessThreadCollection(ProcessThread[] processThreads) { InnerList.AddRange(processThreads); } public ProcessThread this[int index] { get { return (ProcessThread)InnerList[index]; } } public int Add(ProcessThread thread) { return InnerList.Add(thread); } }

    public unsafe class Process : Component {
        [StructLayout(LayoutKind.Sequential)] struct Startup { public int cb; public IntPtr r, desk, title; public int x, y, cx, cy, xc, yc, fill, flags; public short show, n; public IntPtr r2, hin, hout, herr; }
        [StructLayout(LayoutKind.Sequential)] struct Info { public IntPtr p, t; public int pid, tid; }
        [StructLayout(LayoutKind.Sequential)] struct Entry { public int size, usage, pid; public IntPtr heap; public int module, threads, parent, pri, flags; public fixed char name[260]; }
        [StructLayout(LayoutKind.Sequential)] struct Shell { public int size, mask; public IntPtr w; public char* verb, file, args, dir; public int show; public IntPtr inst, id, cls, key; public int hot; public IntPtr icon, process; }
        [StructLayout(LayoutKind.Sequential)] struct Sec { public int n; public IntPtr d; public int inherit; }
        [StructLayout(LayoutKind.Sequential)] struct Mod { public IntPtr b; public int size; public IntPtr entry; }
        [StructLayout(LayoutKind.Sequential)] struct Counters { public int cb, faults; public IntPtr peak, work, ppk, pp, npk, np, page, ppage; }
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateProcessW(string app, char* cmd, IntPtr a, IntPtr b, bool inherit, int flags, char* env, string dir, Startup* s, out Info i);
        [DllImport("shell32", SetLastError = true)] static extern bool ShellExecuteExW(ref Shell s);
        [DllImport("kernel32")] static extern bool GetExitCodeProcess(IntPtr h, out int code);
        [DllImport("kernel32", SetLastError = true)] static extern IntPtr OpenProcess(int access, bool inherit, int pid);
        [DllImport("kernel32", EntryPoint = "GetCurrentProcess")] static extern IntPtr Myself();
        [DllImport("kernel32")] static extern int GetCurrentProcessId();
        [DllImport("kernel32", SetLastError = true)] static extern bool TerminateProcess(IntPtr h, int code);
        [DllImport("kernel32", SetLastError = true)] static extern bool CreatePipe(out IntPtr r, out IntPtr w, ref Sec s, int n);
        [DllImport("kernel32")] static extern bool SetHandleInformation(IntPtr h, int mask, int flags);
        [DllImport("kernel32")] static extern IntPtr GetStdHandle(int n);
        [DllImport("kernel32")] static extern IntPtr CreateToolhelp32Snapshot(int flags, int pid);
        [DllImport("kernel32")] static extern bool Process32FirstW(IntPtr h, Entry* e);
        [DllImport("kernel32")] static extern bool Process32NextW(IntPtr h, Entry* e);
        [DllImport("kernel32")] static extern bool GetProcessTimes(IntPtr h, out long made, out long gone, out long kernel, out long user);
        [DllImport("kernel32")] static extern int GetPriorityClass(IntPtr h);
        [DllImport("kernel32")] static extern bool SetPriorityClass(IntPtr h, int c);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool QueryFullProcessImageNameW(IntPtr h, int flags, char* to, ref int n);
        [DllImport("psapi")] static extern bool EnumProcessModules(IntPtr h, IntPtr* v, int n, out int need);
        [DllImport("psapi", CharSet = CharSet.Unicode)] static extern int GetModuleFileNameExW(IntPtr h, IntPtr m, char* to, int n);
        [DllImport("psapi")] static extern bool GetModuleInformation(IntPtr h, IntPtr m, out Mod i, int n);
        [DllImport("psapi")] static extern bool GetProcessMemoryInfo(IntPtr h, out Counters c, int n);

        ProcessStartInfo _si; IntPtr _h; int _id; bool _has, _gone, _raise, _raised; int _code; string _name; StreamReader _out, _err; StreamWriter _in; DateTime _exit;
        Reader _ro, _re; RegisteredWaitHandle _watch; ManualResetEvent _ev;
        public Process() { }
        public ProcessStartInfo StartInfo { get { return _si ?? (_si = new ProcessStartInfo()); } set { if (value == null) throw new ArgumentNullException("value"); _si = value; } }
        public event DataReceivedEventHandler OutputDataReceived;
        public event DataReceivedEventHandler ErrorDataReceived;
        public event EventHandler Exited;
        public ISynchronizeInvoke SynchronizingObject { get; set; }
        static Exception None() { return new InvalidOperationException("No process is associated with this object."); }
        void Need() { if (!_has) throw None(); }
        void Pipe(out IntPtr mine, out IntPtr child, bool write) { Sec s = new Sec(); s.n = sizeof(Sec); s.inherit = 1; IntPtr r, w; if (!CreatePipe(out r, out w, ref s, 0)) throw new Win32Exception(); mine = write ? w : r; child = write ? r : w; SetHandleInformation(mine, 1, 0); }
        static string Command(string file, string args) { file = file.Trim(); bool q = file.StartsWith("\"", StringComparison.Ordinal) && file.EndsWith("\"", StringComparison.Ordinal); string s = q ? file : "\"" + file + "\""; return string.IsNullOrEmpty(args) ? s : s + " " + args; }
        public bool Start() {
            ProcessStartInfo i = StartInfo; Close(); _si = i;
            if (i.FileName.Length == 0) throw new InvalidOperationException("Cannot start process because a file name has not been provided.");
            if (i.StandardOutputEncoding != null && !i.RedirectStandardOutput) throw new InvalidOperationException("StandardOutputEncoding is only supported when standard output is redirected.");
            if (i.StandardErrorEncoding != null && !i.RedirectStandardError) throw new InvalidOperationException("StandardErrorEncoding is only supported when standard error is redirected.");
            if (i.UseShellExecute) {
                if (i.RedirectStandardInput || i.RedirectStandardOutput || i.RedirectStandardError) throw new InvalidOperationException("The Process object must have the UseShellExecute property set to false in order to redirect IO streams.");
                if (i._hasEnv) throw new InvalidOperationException("The Process object must have the UseShellExecute property set to false in order to use environment variables.");
                fixed (char* f = i.FileName, a = i.Arguments, d = i.WorkingDirectory, v = i.Verb ?? "") {
                    Shell s = new Shell(); s.size = sizeof(Shell); s.mask = 0x40 | 0x100 | (i.ErrorDialog ? 0 : 0x400); s.file = f; if (i.Arguments.Length > 0) s.args = a; if (i.WorkingDirectory.Length > 0) s.dir = d; if (!string.IsNullOrEmpty(i.Verb)) s.verb = v;
                    s.show = i.WindowStyle == ProcessWindowStyle.Hidden ? 0 : i.WindowStyle == ProcessWindowStyle.Minimized ? 2 : i.WindowStyle == ProcessWindowStyle.Maximized ? 3 : 1;
                    if (!ShellExecuteExW(ref s)) throw new Win32Exception(Marshal.GetLastWin32Error());
                    if (s.process == IntPtr.Zero) return false;
                    _h = s.process; _has = true; _id = Find(_h); return true;
                }
            }
            IntPtr cin = GetStdHandle(-10), cout = GetStdHandle(-11), cerr = GetStdHandle(-12), pin = IntPtr.Zero, pout = IntPtr.Zero, perr = IntPtr.Zero; bool redir = i.RedirectStandardInput || i.RedirectStandardOutput || i.RedirectStandardError;
            if (i.RedirectStandardInput) Pipe(out pin, out cin, true); if (i.RedirectStandardOutput) Pipe(out pout, out cout, false); if (i.RedirectStandardError) Pipe(out perr, out cerr, false);
            Startup st = new Startup(); st.cb = sizeof(Startup); if (redir) { st.flags = 0x100; st.hin = cin; st.hout = cout; st.herr = cerr; }
            string cmd = Command(i.FileName, i.Arguments) + "\0", env = null; Info info;
            if (i._hasEnv) { List<string> l = new List<string>(); foreach (DictionaryEntry e in i.EnvironmentVariables) l.Add(e.Key + "=" + e.Value); l.Sort(StringComparer.OrdinalIgnoreCase); env = string.Join("\0", l.ToArray()) + "\0\0"; }
            char[] buf = cmd.ToCharArray(); bool ok; int err;
            fixed (char* c = buf, e = env) { ok = CreateProcessW(null, c, IntPtr.Zero, IntPtr.Zero, true, 0x400 | (i.CreateNoWindow ? 0x8000000 : 0), e, i.WorkingDirectory.Length == 0 ? null : i.WorkingDirectory, &st, out info); err = Marshal.GetLastWin32Error(); }
            if (i.RedirectStandardInput) Native.CloseHandle(cin); if (i.RedirectStandardOutput) Native.CloseHandle(cout); if (i.RedirectStandardError) Native.CloseHandle(cerr);
            if (!ok) { foreach (IntPtr p in new IntPtr[] { pin, pout, perr }) if (p != IntPtr.Zero) Native.CloseHandle(p); throw new Win32Exception(err); }
            Native.CloseHandle(info.t); _h = info.p; _id = info.pid; _has = true;
            if (pin != IntPtr.Zero) { _in = new StreamWriter(new FileStream(new SafeFileHandle(pin, true), FileAccess.Write, 4096, false), Console.InputEncoding, 4096); _in.AutoFlush = true; }
            if (pout != IntPtr.Zero) _out = new StreamReader(new FileStream(new SafeFileHandle(pout, true), FileAccess.Read, 4096, false), i.StandardOutputEncoding ?? Console.OutputEncoding, true, 4096);
            if (perr != IntPtr.Zero) _err = new StreamReader(new FileStream(new SafeFileHandle(perr, true), FileAccess.Read, 4096, false), i.StandardErrorEncoding ?? Console.OutputEncoding, true, 4096);
            if (_raise) Watch();
            return true;
        }
        [DllImport("kernel32")] static extern int GetProcessId(IntPtr h);
        static int Find(IntPtr h) { return GetProcessId(h); }
        public static Process Start(ProcessStartInfo startInfo) { if (startInfo == null) throw new ArgumentNullException("startInfo"); Process p = new Process(); p._si = startInfo; return p.Start() ? p : null; }
        public static Process Start(string fileName) { return Start(new ProcessStartInfo(fileName)); }
        public static Process Start(string fileName, string arguments) { return Start(new ProcessStartInfo(fileName, arguments)); }
        public StreamReader StandardOutput { get { if (_out == null) throw new InvalidOperationException("StandardOut has not been redirected or the process hasn't started yet."); if (_ro != null) throw new InvalidOperationException("Cannot mix synchronous and asynchronous operation on process stream."); return _out; } }
        public StreamReader StandardError { get { if (_err == null) throw new InvalidOperationException("StandardError has not been redirected."); if (_re != null) throw new InvalidOperationException("Cannot mix synchronous and asynchronous operation on process stream."); return _err; } }
        public StreamWriter StandardInput { get { if (_in == null) throw new InvalidOperationException("StandardIn has not been redirected."); return _in; } }
        // 나오는 글을 줄마다 알리는 것. 스레드 하나가 끝까지 읽고, 끝나면 null을 한 번 알린다
        sealed class Reader { internal Thread T; internal volatile bool Off; }
        Reader Pump(StreamReader r, bool err) {
            Reader x = new Reader();
            x.T = new Thread(delegate () { string s; do { s = r.ReadLine(); DataReceivedEventHandler f = err ? ErrorDataReceived : OutputDataReceived; if (f != null && !x.Off) f(this, new DataReceivedEventArgs(s)); } while (s != null); });
            x.T.IsBackground = true; x.T.Start(); return x;
        }
        public void BeginOutputReadLine() { if (_out == null) throw new InvalidOperationException("StandardOut has not been redirected or the process hasn't started yet."); if (_ro != null && !_ro.Off) throw new InvalidOperationException("An async read operation has already been started on the stream."); _ro = Pump(_out, false); }
        public void BeginErrorReadLine() { if (_err == null) throw new InvalidOperationException("StandardError has not been redirected."); if (_re != null && !_re.Off) throw new InvalidOperationException("An async read operation has already been started on the stream."); _re = Pump(_err, true); }
        public void CancelOutputRead() { if (_ro == null) throw new InvalidOperationException("No async read operation is in progress on the stream."); _ro.Off = true; }
        public void CancelErrorRead() { if (_re == null) throw new InvalidOperationException("No async read operation is in progress on the stream."); _re.Off = true; }
        public void WaitForExit() { WaitForExit(-1); if (_ro != null) _ro.T.Join(); if (_re != null) _re.T.Join(); }
        public bool WaitForExit(int milliseconds) { Need(); if (_gone) return true; if (Kernel.WaitForSingleObject(_h, milliseconds) != 0) return false; Over(); if (_raise) Raise(); return true; }
        public bool WaitForInputIdle() { return true; }
        public bool WaitForInputIdle(int milliseconds) { return true; }
        void Over() { if (_gone) return; GetExitCodeProcess(_h, out _code); long a, b, c, d; _exit = GetProcessTimes(_h, out a, out b, out c, out d) && b > 0 ? DateTime.FromFileTime(b) : DateTime.Now; _gone = true; }
        public bool HasExited { get { Need(); if (!_gone && Kernel.WaitForSingleObject(_h, 0) == 0) Over(); return _gone; } }
        public int ExitCode { get { if (!HasExited) throw new InvalidOperationException("Process must exit before requested information can be determined."); return _code; } }
        public DateTime ExitTime { get { if (!HasExited) throw new InvalidOperationException("Process must exit before requested information can be determined."); return _exit; } }
        public bool EnableRaisingEvents { get { return _raise; } set { _raise = value; if (value && _has && !_raised) Watch(); } }
        void Watch() { if (_ev != null) return; _ev = new ManualResetEvent(false); Thread t = new Thread(delegate () { Kernel.WaitForSingleObject(_h, -1); if (_h == IntPtr.Zero) return; Over(); Raise(); }); t.IsBackground = true; t.Start(); }
        void Raise() { lock (this) { if (_raised) return; _raised = true; } OnExited(); }
        protected void OnExited() { EventHandler f = Exited; if (f != null) f(this, EventArgs.Empty); }
        public void Kill() { Need(); if (HasExited) throw new InvalidOperationException("Cannot process request because the process has exited."); if (!TerminateProcess(_h, -1)) throw new Win32Exception(); }
        public void Close() { if (_h != IntPtr.Zero && _h != Myself()) Native.CloseHandle(_h); _h = IntPtr.Zero; _has = _gone = _raised = false; _out = _err = null; _in = null; _ro = _re = null; _name = null; _ev = null; }
        protected override void Dispose(bool disposing) { if (disposing) Close(); base.Dispose(disposing); }
        public bool CloseMainWindow() { return false; }
        public void Refresh() { }
        public static Process GetCurrentProcess() { return GetProcessById(GetCurrentProcessId()); }
        static Process Known(int pid, string name) { Process p = new Process(); p._id = pid; p._has = true; p._name = name; return p; }
        IntPtr H { get { Need(); if (_h == IntPtr.Zero) { _h = _id == GetCurrentProcessId() ? Myself() : OpenProcess(0x1f0fff, false, _id); if (_h == IntPtr.Zero) throw new Win32Exception(); } return _h; } }
        public static Process[] GetProcesses() {
            List<Process> l = new List<Process>(); IntPtr s = CreateToolhelp32Snapshot(2, 0); Entry e = new Entry(); e.size = sizeof(Entry);
            for (bool ok = Process32FirstW(s, &e); ok; ok = Process32NextW(s, &e)) { string n = new string(e.name); if (n.EndsWith(".exe", StringComparison.OrdinalIgnoreCase)) n = n.Substring(0, n.Length - 4); if (n == "[System Process]") n = "Idle"; l.Add(Known(e.pid, n)); }
            Native.CloseHandle(s); return l.ToArray();
        }
        public static Process[] GetProcesses(string machineName) { return GetProcesses(); }
        public static Process[] GetProcessesByName(string processName) { return Array.FindAll(GetProcesses(), p => string.Equals(p._name, processName, StringComparison.OrdinalIgnoreCase)); }
        public static Process[] GetProcessesByName(string processName, string machineName) { return GetProcessesByName(processName); }
        public static Process GetProcessById(int processId) { foreach (Process p in GetProcesses()) if (p._id == processId) return p; throw new ArgumentException("Process with an Id of " + processId + " is not running."); }
        public static Process GetProcessById(int processId, string machineName) { return GetProcessById(processId); }
        public static void EnterDebugMode() { }
        public static void LeaveDebugMode() { }
        public int Id { get { Need(); return _id; } }
        public IntPtr Handle { get { return H; } }
        public SafeProcessHandle SafeHandle { get { return new SafeProcessHandle(H, false); } }
        public string ProcessName { get { Need(); if (_name == null) { Process[] all = GetProcesses(); foreach (Process p in all) if (p._id == _id) _name = p._name; if (_name == null) throw new InvalidOperationException("Process has exited, so the requested information is not available."); } return _name; } }
        public string MachineName { get { Need(); return "."; } }
        public int SessionId { get { return 1; } }
        public int BasePriority { get { return 8; } }
        public ProcessPriorityClass PriorityClass { get { return (ProcessPriorityClass)GetPriorityClass(H); } set { if (!SetPriorityClass(H, (int)value)) throw new Win32Exception(); } }
        public bool PriorityBoostEnabled { get; set; }
        public IntPtr ProcessorAffinity { get { return (IntPtr)1; } set { } }
        public IntPtr MainWindowHandle { get { return IntPtr.Zero; } }
        public string MainWindowTitle { get { return ""; } }
        public bool Responding { get { return true; } }
        public int HandleCount { get { return 100; } }
        long Time(int k) { long a, b, c, d; if (!GetProcessTimes(H, out a, out b, out c, out d)) throw new Win32Exception(); return k == 0 ? a : k == 1 ? c : d; }
        public DateTime StartTime { get { return DateTime.FromFileTime(Time(0)); } }
        public TimeSpan PrivilegedProcessorTime { get { return new TimeSpan(Time(1)); } }
        public TimeSpan UserProcessorTime { get { return new TimeSpan(Time(2)); } }
        public TimeSpan TotalProcessorTime { get { return PrivilegedProcessorTime + UserProcessorTime; } }
        Counters Mem { get { Counters c; if (!GetProcessMemoryInfo(H, out c, sizeof(Counters))) throw new Win32Exception(); return c; } }
        public long WorkingSet64 { get { return (long)Mem.work; } }
        public long PeakWorkingSet64 { get { return (long)Mem.peak; } }
        public long PrivateMemorySize64 { get { return (long)Mem.page; } }
        public long VirtualMemorySize64 { get { return (long)Mem.page; } }
        public long PagedMemorySize64 { get { return (long)Mem.page; } }
        public int WorkingSet { get { return (int)WorkingSet64; } }
        public int PeakWorkingSet { get { return (int)PeakWorkingSet64; } }
        public int PrivateMemorySize { get { return (int)PrivateMemorySize64; } }
        public int VirtualMemorySize { get { return (int)VirtualMemorySize64; } }
        public ProcessModuleCollection Modules { get { IntPtr h = H; IntPtr* v = stackalloc IntPtr[256]; int need; if (!EnumProcessModules(h, v, 256 * sizeof(IntPtr), out need)) throw new Win32Exception(); ProcessModule[] r = new ProcessModule[Math.Min(256, need / sizeof(IntPtr))]; char* b = stackalloc char[520]; for (int i = 0; i < r.Length; i++) { Mod m; GetModuleInformation(h, v[i], out m, sizeof(Mod)); ProcessModule p = new ProcessModule(); p._base = v[i]; p._size = m.size; p._path = new string(b, 0, GetModuleFileNameExW(h, v[i], b, 520)); r[i] = p; } return new ProcessModuleCollection(r); } }
        public ProcessModule MainModule { get { int n = 520; char* b = stackalloc char[520]; if (!QueryFullProcessImageNameW(H, 0, b, ref n)) throw new Win32Exception(); ProcessModule p = new ProcessModule(); p._path = new string(b, 0, n); IntPtr v; int need; if (EnumProcessModules(H, &v, sizeof(IntPtr), out need)) p._base = v; return p; } }
        public ProcessThreadCollection Threads { get { ProcessThread t = new ProcessThread(); t._id = 1; return new ProcessThreadCollection(new ProcessThread[] { t }); } }
        public override string ToString() { string n = ""; try { n = _has ? ProcessName : ""; } catch (InvalidOperationException) { } return n.Length > 0 ? base.ToString() + " (" + n + ")" : base.ToString(); }
    }

    public sealed unsafe class FileVersionInfo {
        [DllImport("version", CharSet = CharSet.Unicode, SetLastError = true)] static extern int GetFileVersionInfoSizeW(string f, out int z);
        [DllImport("version", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool GetFileVersionInfoW(string f, int z, int n, byte* to);
        [DllImport("version", CharSet = CharSet.Unicode)] static extern bool VerQueryValueW(byte* b, string sub, out IntPtr p, out int n);
        string _f; int[] _v = new int[9]; Dictionary<string, string> _s = new Dictionary<string, string>();
        FileVersionInfo(string f) { _f = f; }
        public static FileVersionInfo GetVersionInfo(string fileName) {
            fileName = Path.GetFullPath(fileName); if (!File.Exists(fileName)) throw new FileNotFoundException(fileName);
            FileVersionInfo v = new FileVersionInfo(fileName); int z, n = GetFileVersionInfoSizeW(fileName, out z); if (n == 0) return v;
            byte[] raw = new byte[n];
            fixed (byte* b = raw) {
                if (!GetFileVersionInfoW(fileName, 0, n, b)) return v;
                IntPtr p; int len;
                if (VerQueryValueW(b, "\\", out p, out len) && len >= 52) { uint* d = (uint*)p; v._v[0] = (int)(d[2] >> 16); v._v[1] = (int)(d[2] & 0xffff); v._v[2] = (int)(d[3] >> 16); v._v[3] = (int)(d[3] & 0xffff); v._v[4] = (int)(d[4] >> 16); v._v[5] = (int)(d[4] & 0xffff); v._v[6] = (int)(d[5] >> 16); v._v[7] = (int)(d[5] & 0xffff); v._v[8] = (int)(d[7] & d[6]); }
                string lang = "040904B0"; if (VerQueryValueW(b, "\\VarFileInfo\\Translation", out p, out len) && len >= 4) { ushort* t = (ushort*)p; lang = t[0].ToString("X4") + t[1].ToString("X4"); }
                foreach (string try_ in new string[] { lang, "040904B0", "040904E4", "04090000" }) {
                    foreach (string k in new string[] { "CompanyName", "FileDescription", "FileVersion", "InternalName", "LegalCopyright", "OriginalFilename", "ProductName", "ProductVersion", "Comments", "LegalTrademarks", "PrivateBuild", "SpecialBuild" }) if (VerQueryValueW(b, "\\StringFileInfo\\" + try_ + "\\" + k, out p, out len) && p != IntPtr.Zero) v._s[k] = Marshal.PtrToStringUni(p);
                    if (v._s.Count > 0) { if (VerQueryValueW(b, "\\StringFileInfo\\" + try_ + "\\FileVersion", out p, out len)) break; }
                }
            }
            return v;
        }
        string S(string k) { string r; return _s.TryGetValue(k, out r) ? r : null; }
        public string FileName { get { return _f; } }
        public string CompanyName { get { return S("CompanyName"); } }
        public string FileDescription { get { return S("FileDescription"); } }
        public string FileVersion { get { return S("FileVersion"); } }
        public string InternalName { get { return S("InternalName"); } }
        public string LegalCopyright { get { return S("LegalCopyright"); } }
        public string OriginalFilename { get { return S("OriginalFilename"); } }
        public string ProductName { get { return S("ProductName"); } }
        public string ProductVersion { get { return S("ProductVersion"); } }
        public string Comments { get { return S("Comments"); } }
        public string LegalTrademarks { get { return S("LegalTrademarks"); } }
        public string PrivateBuild { get { return S("PrivateBuild"); } }
        public string SpecialBuild { get { return S("SpecialBuild"); } }
        public string Language { get { return "Language Neutral"; } }
        public int FileMajorPart { get { return _v[0]; } }
        public int FileMinorPart { get { return _v[1]; } }
        public int FileBuildPart { get { return _v[2]; } }
        public int FilePrivatePart { get { return _v[3]; } }
        public int ProductMajorPart { get { return _v[4]; } }
        public int ProductMinorPart { get { return _v[5]; } }
        public int ProductBuildPart { get { return _v[6]; } }
        public int ProductPrivatePart { get { return _v[7]; } }
        public bool IsDebug { get { return (_v[8] & 1) != 0; } }
        public bool IsPreRelease { get { return (_v[8] & 2) != 0; } }
        public bool IsPatched { get { return (_v[8] & 4) != 0; } }
        public bool IsPrivateBuild { get { return (_v[8] & 8) != 0; } }
        public bool IsSpecialBuild { get { return (_v[8] & 32) != 0; } }
        public override string ToString() { return "File:             " + FileName + "\r\nInternalName:     " + InternalName + "\r\nOriginalFilename: " + OriginalFilename + "\r\nFileVersion:      " + FileVersion + "\r\nFileDescription:  " + FileDescription + "\r\nProduct:          " + ProductName + "\r\nProductVersion:   " + ProductVersion + "\r\nDebug:            " + IsDebug + "\r\nPatched:          " + IsPatched + "\r\nPreRelease:       " + IsPreRelease + "\r\nPrivateBuild:     " + IsPrivateBuild + "\r\nSpecialBuild:     " + IsSpecialBuild + "\r\nLanguage:         " + Language + "\r\n"; }
    }

    [Serializable] public class StackFrame {
        public const int OFFSET_UNKNOWN = -1;
        internal MethodBase _m; internal string _file, _text; internal int _line, _col;
        [MethodImpl(MethodImplOptions.NoInlining)] public StackFrame() { _m = MethodBase.Of(Look.Caller(1)); }
        [MethodImpl(MethodImplOptions.NoInlining)] public StackFrame(bool fNeedFileInfo) { _m = MethodBase.Of(Look.Caller(1)); }
        [MethodImpl(MethodImplOptions.NoInlining)] public StackFrame(int skipFrames) { _m = MethodBase.Of(Look.Caller(1 + skipFrames)); }
        [MethodImpl(MethodImplOptions.NoInlining)] public StackFrame(int skipFrames, bool fNeedFileInfo) { _m = MethodBase.Of(Look.Caller(1 + skipFrames)); }
        public StackFrame(string fileName, int lineNumber) { _file = fileName; _line = lineNumber; }
        public StackFrame(string fileName, int lineNumber, int colNumber) : this(fileName, lineNumber) { _col = colNumber; }
        internal StackFrame(MethodBase m, string text) { _m = m; _text = text; }
        public virtual MethodBase GetMethod() { return _m; }
        public virtual int GetNativeOffset() { return 0; }
        public virtual int GetILOffset() { return 0; }
        public virtual string GetFileName() { return _file; }
        public virtual int GetFileLineNumber() { return _line; }
        public virtual int GetFileColumnNumber() { return _col; }
        public override string ToString() { return (_m == null ? "<null>" : _m.Name) + " at offset 0 in file:line:column " + (_file ?? "<filename unknown>") + ":" + _line + ":" + _col + "\r\n"; }
    }
    [Serializable] public class StackTrace {
        public const int METHODS_TO_SKIP = 0;
        StackFrame[] _f;
        [MethodImpl(MethodImplOptions.NoInlining)] public StackTrace() { Fill(2, 0); }
        [MethodImpl(MethodImplOptions.NoInlining)] public StackTrace(bool fNeedFileInfo) { Fill(2, 0); }
        [MethodImpl(MethodImplOptions.NoInlining)] public StackTrace(int skipFrames) { Fill(2, skipFrames); }
        [MethodImpl(MethodImplOptions.NoInlining)] public StackTrace(int skipFrames, bool fNeedFileInfo) { Fill(2, skipFrames); }
        public StackTrace(StackFrame frame) { _f = new StackFrame[] { frame }; }
        public StackTrace(Exception e) : this(e, 0, false) { }
        public StackTrace(Exception e, bool fNeedFileInfo) : this(e, 0, false) { }
        public StackTrace(Exception e, int skipFrames) : this(e, skipFrames, false) { }
        public StackTrace(Exception e, int skipFrames, bool fNeedFileInfo) {
            if (e == null) throw new ArgumentNullException("e");
            List<StackFrame> l = new List<StackFrame>();
            if (e._trace != null) foreach (string s in e._trace.Split('\n')) { string t = s.Trim(); if (t.StartsWith("at ", StringComparison.Ordinal) && skipFrames-- <= 0) l.Add(new StackFrame(Named(t.Substring(3)), t.Substring(3))); }
            _f = l.ToArray();
        }
        void Fill(int from, int skip) { List<StackFrame> l = new List<StackFrame>(); for (int i = from + skip; ; i++) { int m = Look.Caller(i); if (m == 0) break; l.Add(new StackFrame(MethodBase.Of(m), null)); } _f = l.ToArray(); }
        // 예외에는 지나온 길이 글로 남아 있다. 그 글이 가리키는 메서드를 되찾는다
        internal static MethodBase Named(string s) {
            int p = s.IndexOf('('); if (p < 0) return null; string full = s.Substring(0, p), args = s.Substring(p + 1).TrimEnd(')'); int b = full.IndexOf('['); if (b > 0 && full.IndexOf('.', b) < 0) full = full.Substring(0, b);
            int d = full.LastIndexOf('.'); if (d > 0 && full[d - 1] == '.') d--; if (d <= 0) return null; string type = full.Substring(0, d), name = full.Substring(d + 1); int n = args.Length == 0 ? 0 : args.Split(',').Length;
            for (; ; ) {
                foreach (Assembly a in AppDomain.CurrentDomain.GetAssemblies()) {
                    Type t = a.GetType(type); if (t == null) continue; MethodBase any = null;
                    foreach (MemberInfo x in t.GetMember(name, BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Static | BindingFlags.Instance | BindingFlags.DeclaredOnly)) { MethodBase m = x as MethodBase; if (m == null) continue; ParameterInfo[] v = m.GetParameters(); if (v.Length != n) { any = any ?? m; continue; } string[] w = args.Split(','); bool same = true; for (int i = 0; i < n && same; i++) same = w[i].Trim().StartsWith(v[i].ParameterType.Name + " ", StringComparison.Ordinal); if (same) return m; any = m; }
                    return any;
                }
                // 안에 든 형은 이름 사이를 +로 잇는다
                int k = type.LastIndexOf('.'); if (k < 0) return null; type = type.Substring(0, k) + "+" + type.Substring(k + 1);
            }
        }
        public virtual int FrameCount { get { return _f.Length; } }
        public virtual StackFrame GetFrame(int index) { return index >= 0 && index < _f.Length ? _f[index] : null; }
        public virtual StackFrame[] GetFrames() { return _f.Length == 0 ? null : (StackFrame[])_f.Clone(); }
        public override string ToString() {
            StringBuilder b = new StringBuilder();
            foreach (StackFrame f in _f) { if (f._text != null) { b.Append("   at ").Append(f._text).Append("\r\n"); continue; } MethodBase m = f._m; if (m == null) continue; b.Append("   at "); if (m.DeclaringType != null) b.Append(m.DeclaringType.FullName.Replace('+', '.')).Append('.'); b.Append(m.Name).Append('('); ParameterInfo[] v = m.GetParameters(); for (int i = 0; i < v.Length; i++) b.Append(i > 0 ? ", " : "").Append(v[i].ParameterType.Name).Append(' ').Append(v[i].Name); b.Append(")\r\n"); }
            return b.ToString();
        }
    }

    public class TraceEventCache {
        long _t = Stopwatch.GetTimestamp(); DateTime _d = DateTime.UtcNow;
        public DateTime DateTime { get { return _d; } }
        public long Timestamp { get { return _t; } }
        public int ProcessId { get { return Process.GetCurrentProcess().Id; } }
        public string ThreadId { get { return Thread.CurrentThread.ManagedThreadId.ToString(CultureInfo.InvariantCulture); } }
        public string Callstack { get { return new StackTrace().ToString(); } }
        public Stack LogicalOperationStack { get { return Trace.CorrelationManager.LogicalOperationStack; } }
    }
    public class CorrelationManager { Stack _s = new Stack(); Guid _g; public Guid ActivityId { get { return _g; } set { _g = value; } } public Stack LogicalOperationStack { get { return _s; } } public void StartLogicalOperation() { _s.Push(Guid.NewGuid()); } public void StartLogicalOperation(object operationId) { _s.Push(operationId); } public void StopLogicalOperation() { _s.Pop(); } }
    public abstract class TraceFilter { public abstract bool ShouldTrace(TraceEventCache cache, string source, TraceEventType eventType, int id, string formatOrMessage, object[] args, object data1, object[] data); }
    public class EventTypeFilter : TraceFilter { public EventTypeFilter(SourceLevels level) { EventType = level; } public SourceLevels EventType { get; set; } public override bool ShouldTrace(TraceEventCache cache, string source, TraceEventType eventType, int id, string formatOrMessage, object[] args, object data1, object[] data) { return ((int)eventType & (int)EventType) != 0; } }
    public class SourceFilter : TraceFilter { public SourceFilter(string source) { Source = source; } public string Source { get; set; } public override bool ShouldTrace(TraceEventCache cache, string source, TraceEventType eventType, int id, string formatOrMessage, object[] args, object data1, object[] data) { return source == Source; } }
    public abstract class TraceListener : MarshalByRefObject, IDisposable {
        string _n; int _in, _size = 4; bool _fresh = true; StringDictionary _a;
        protected TraceListener() { }
        protected TraceListener(string name) { _n = name; }
        public StringDictionary Attributes { get { return _a ?? (_a = new StringDictionary()); } }
        public virtual string Name { get { return _n ?? ""; } set { _n = value; } }
        public virtual bool IsThreadSafe { get { return false; } }
        public int IndentLevel { get { return _in; } set { _in = value < 0 ? 0 : value; } }
        public int IndentSize { get { return _size; } set { if (value < 0) throw new ArgumentOutOfRangeException("IndentSize"); _size = value; } }
        public TraceFilter Filter { get; set; }
        public TraceOptions TraceOutputOptions { get; set; }
        protected bool NeedIndent { get { return _fresh; } set { _fresh = value; } }
        public void Dispose() { Dispose(true); GC.SuppressFinalize(this); }
        protected virtual void Dispose(bool disposing) { }
        public virtual void Close() { }
        public virtual void Flush() { }
        protected virtual string[] GetSupportedAttributes() { return null; }
        public virtual void Fail(string message) { Fail(message, null); }
        public virtual void Fail(string message, string detailMessage) { WriteLine("Fail: " + message + (detailMessage != null ? " " + detailMessage : "")); }
        public abstract void Write(string message);
        public abstract void WriteLine(string message);
        public virtual void Write(object o) { if (o != null) Write(o.ToString()); }
        public virtual void Write(string message, string category) { Write(category == null ? message : category + ": " + message); }
        public virtual void Write(object o, string category) { Write(o == null ? "" : o.ToString(), category); }
        public virtual void WriteLine(object o) { WriteLine(o == null ? "" : o.ToString()); }
        public virtual void WriteLine(string message, string category) { WriteLine(category == null ? message : category + ": " + (message ?? "")); }
        public virtual void WriteLine(object o, string category) { WriteLine(o == null ? "" : o.ToString(), category); }
        protected virtual void WriteIndent() { NeedIndent = false; for (int i = 0; i < _in * _size; i++) Write(" "); }
        bool Pass(TraceEventCache c, string s, TraceEventType t, int id, string f, object[] a, object d, object[] v) { return Filter == null || Filter.ShouldTrace(c, s, t, id, f, a, d, v); }
        void Head(string source, TraceEventType t, int id) { Write(string.Format(CultureInfo.InvariantCulture, "{0} {1}: {2} : ", source, t, id)); }
        void Foot(TraceEventCache c) {
            if (c == null) return; TraceOptions o = TraceOutputOptions; _in++;
            if ((o & TraceOptions.ProcessId) != 0) WriteLine("ProcessId=" + c.ProcessId); if ((o & TraceOptions.LogicalOperationStack) != 0) WriteLine("LogicalOperationStack="); if ((o & TraceOptions.ThreadId) != 0) WriteLine("ThreadId=" + c.ThreadId);
            if ((o & TraceOptions.DateTime) != 0) WriteLine("DateTime=" + c.DateTime.ToString("o", CultureInfo.InvariantCulture)); if ((o & TraceOptions.Timestamp) != 0) WriteLine("Timestamp=" + c.Timestamp); if ((o & TraceOptions.Callstack) != 0) WriteLine("Callstack=" + c.Callstack); _in--;
        }
        public virtual void TraceData(TraceEventCache eventCache, string source, TraceEventType eventType, int id, object data) { if (!Pass(eventCache, source, eventType, id, null, null, data, null)) return; Head(source, eventType, id); WriteLine(data == null ? "" : data.ToString()); Foot(eventCache); }
        public virtual void TraceData(TraceEventCache eventCache, string source, TraceEventType eventType, int id, params object[] data) { if (!Pass(eventCache, source, eventType, id, null, null, null, data)) return; Head(source, eventType, id); WriteLine(data == null ? "" : string.Join(", ", data)); Foot(eventCache); }
        public virtual void TraceEvent(TraceEventCache eventCache, string source, TraceEventType eventType, int id) { TraceEvent(eventCache, source, eventType, id, ""); }
        public virtual void TraceEvent(TraceEventCache eventCache, string source, TraceEventType eventType, int id, string message) { if (!Pass(eventCache, source, eventType, id, message, null, null, null)) return; Head(source, eventType, id); WriteLine(message); Foot(eventCache); }
        public virtual void TraceEvent(TraceEventCache eventCache, string source, TraceEventType eventType, int id, string format, params object[] args) { if (!Pass(eventCache, source, eventType, id, format, args, null, null)) return; Head(source, eventType, id); WriteLine(args != null ? string.Format(CultureInfo.InvariantCulture, format, args) : format); Foot(eventCache); }
        public virtual void TraceTransfer(TraceEventCache eventCache, string source, int id, string message, Guid relatedActivityId) { TraceEvent(eventCache, source, TraceEventType.Transfer, id, message + ", relatedActivityId=" + relatedActivityId); }
    }
    public class DefaultTraceListener : TraceListener {
        [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern void OutputDebugStringW(string s);
        public DefaultTraceListener() : base("Default") { }
        public bool AssertUiEnabled { get; set; }
        public string LogFileName { get; set; }
        public override void Write(string message) { if (NeedIndent) WriteIndent(); OutputDebugStringW(message ?? ""); if (!string.IsNullOrEmpty(LogFileName)) File.AppendAllText(LogFileName, message); }
        public override void WriteLine(string message) { if (NeedIndent) WriteIndent(); Write(message + "\r\n"); NeedIndent = true; }
    }
    public class TextWriterTraceListener : TraceListener {
        TextWriter _w; string _f;
        public TextWriterTraceListener() { }
        public TextWriterTraceListener(Stream stream) : this(stream, "") { }
        public TextWriterTraceListener(Stream stream, string name) : base(name) { if (stream == null) throw new ArgumentNullException("stream"); _w = new StreamWriter(stream); }
        public TextWriterTraceListener(TextWriter writer) : this(writer, "") { }
        public TextWriterTraceListener(TextWriter writer, string name) : base(name) { if (writer == null) throw new ArgumentNullException("writer"); _w = writer; }
        public TextWriterTraceListener(string fileName) : this(fileName, "") { }
        public TextWriterTraceListener(string fileName, string name) : base(name) { _f = fileName; }
        public TextWriter Writer { get { if (_w == null && _f != null) _w = new StreamWriter(Path.GetFullPath(_f), true, new UTF8Encoding(false)); return _w; } set { _w = value; } }
        public override void Close() { if (_w != null) _w.Close(); _w = null; }
        protected override void Dispose(bool disposing) { if (disposing) Close(); }
        public override void Flush() { if (Writer != null) _w.Flush(); }
        public override void Write(string message) { if (Writer == null) return; if (NeedIndent) WriteIndent(); _w.Write(message); }
        public override void WriteLine(string message) { if (Writer == null) return; if (NeedIndent) WriteIndent(); _w.WriteLine(message); NeedIndent = true; }
    }
    public class ConsoleTraceListener : TextWriterTraceListener { public ConsoleTraceListener() : this(false) { } public ConsoleTraceListener(bool useErrorStream) : base(useErrorStream ? Console.Error : Console.Out) { } public override void Close() { } }
    public class DelimitedListTraceListener : TextWriterTraceListener { public DelimitedListTraceListener(TextWriter writer) : base(writer) { Delimiter = ";"; } public DelimitedListTraceListener(string fileName) : base(fileName) { Delimiter = ";"; } public DelimitedListTraceListener(Stream stream) : base(stream) { Delimiter = ";"; } public string Delimiter { get; set; } }
    public class TraceListenerCollection : IList {
        List<TraceListener> _v = new List<TraceListener>(); internal TraceListenerCollection() { }
        public TraceListener this[int i] { get { return _v[i]; } set { _v[i] = value; } }
        public TraceListener this[string name] { get { foreach (TraceListener l in _v) if (l.Name == name) return l; return null; } }
        public int Count { get { return _v.Count; } }
        public int Add(TraceListener listener) { if (listener == null) throw new ArgumentNullException("listener"); listener.IndentLevel = Trace.IndentLevel; listener.IndentSize = Trace.IndentSize; _v.Add(listener); return _v.Count - 1; }
        public void AddRange(TraceListener[] value) { foreach (TraceListener l in value) Add(l); }
        public void AddRange(TraceListenerCollection value) { foreach (TraceListener l in value.ToArray()) Add(l); }
        internal TraceListener[] ToArray() { return _v.ToArray(); }
        public void Clear() { _v.Clear(); }
        public bool Contains(TraceListener listener) { return _v.Contains(listener); }
        public void CopyTo(TraceListener[] listeners, int index) { _v.CopyTo(listeners, index); }
        public IEnumerator GetEnumerator() { return _v.GetEnumerator(); }
        public int IndexOf(TraceListener listener) { return _v.IndexOf(listener); }
        public void Insert(int index, TraceListener listener) { _v.Insert(index, listener); }
        public void Remove(TraceListener listener) { _v.Remove(listener); }
        public void Remove(string name) { TraceListener l = this[name]; if (l != null) _v.Remove(l); }
        public void RemoveAt(int index) { _v.RemoveAt(index); }
        object IList.this[int i] { get { return _v[i]; } set { _v[i] = (TraceListener)value; } }
        int IList.Add(object value) { return Add((TraceListener)value); }
        bool IList.Contains(object value) { return _v.Contains(value as TraceListener); }
        int IList.IndexOf(object value) { return _v.IndexOf(value as TraceListener); }
        void IList.Insert(int index, object value) { Insert(index, (TraceListener)value); }
        void IList.Remove(object value) { Remove((TraceListener)value); }
        bool IList.IsFixedSize { get { return false; } }
        bool IList.IsReadOnly { get { return false; } }
        void ICollection.CopyTo(Array array, int index) { ((ICollection)_v).CopyTo(array, index); }
        bool ICollection.IsSynchronized { get { return true; } }
        object ICollection.SyncRoot { get { return this; } }
    }
    public sealed class Trace {
        Trace() { }
        static TraceListenerCollection _l; static int _in, _size = 4; static CorrelationManager _c;
        public static TraceListenerCollection Listeners { get { if (_l == null) { _l = new TraceListenerCollection(); _l.Add(new DefaultTraceListener()); } return _l; } }
        public static CorrelationManager CorrelationManager { get { return _c ?? (_c = new CorrelationManager()); } }
        public static bool AutoFlush { get; set; }
        public static bool UseGlobalLock { get; set; }
        public static int IndentLevel { get { return _in; } set { _in = value < 0 ? 0 : value; foreach (TraceListener l in Listeners) l.IndentLevel = _in; } }
        public static int IndentSize { get { return _size; } set { _size = value < 0 ? 0 : value; foreach (TraceListener l in Listeners) l.IndentSize = _size; } }
        internal static void Each(Action<TraceListener> f) { foreach (TraceListener l in Listeners.ToArray()) { f(l); if (AutoFlush) l.Flush(); } }
        [Conditional("TRACE")] public static void Flush() { foreach (TraceListener l in Listeners.ToArray()) l.Flush(); }
        [Conditional("TRACE")] public static void Close() { foreach (TraceListener l in Listeners.ToArray()) l.Close(); }
        [Conditional("TRACE")] public static void Indent() { IndentLevel++; }
        [Conditional("TRACE")] public static void Unindent() { IndentLevel--; }
        public static void Refresh() { }
        [Conditional("TRACE")] public static void Assert(bool condition) { if (!condition) Each(l => l.Fail("")); }
        [Conditional("TRACE")] public static void Assert(bool condition, string message) { if (!condition) Each(l => l.Fail(message)); }
        [Conditional("TRACE")] public static void Assert(bool condition, string message, string detailMessage) { if (!condition) Each(l => l.Fail(message, detailMessage)); }
        [Conditional("TRACE")] public static void Fail(string message) { Each(l => l.Fail(message)); }
        [Conditional("TRACE")] public static void Fail(string message, string detailMessage) { Each(l => l.Fail(message, detailMessage)); }
        [Conditional("TRACE")] public static void Write(string message) { Each(l => l.Write(message)); }
        [Conditional("TRACE")] public static void Write(object value) { Each(l => l.Write(value)); }
        [Conditional("TRACE")] public static void Write(string message, string category) { Each(l => l.Write(message, category)); }
        [Conditional("TRACE")] public static void Write(object value, string category) { Each(l => l.Write(value, category)); }
        [Conditional("TRACE")] public static void WriteLine(string message) { Each(l => l.WriteLine(message)); }
        [Conditional("TRACE")] public static void WriteLine(object value) { Each(l => l.WriteLine(value)); }
        [Conditional("TRACE")] public static void WriteLine(string message, string category) { Each(l => l.WriteLine(message, category)); }
        [Conditional("TRACE")] public static void WriteLine(object value, string category) { Each(l => l.WriteLine(value, category)); }
        [Conditional("TRACE")] public static void WriteIf(bool condition, string message) { if (condition) Write(message); }
        [Conditional("TRACE")] public static void WriteIf(bool condition, object value) { if (condition) Write(value); }
        [Conditional("TRACE")] public static void WriteLineIf(bool condition, string message) { if (condition) WriteLine(message); }
        [Conditional("TRACE")] public static void WriteLineIf(bool condition, object value) { if (condition) WriteLine(value); }
        [Conditional("TRACE")] public static void WriteLineIf(bool condition, string message, string category) { if (condition) WriteLine(message, category); }
        [Conditional("TRACE")] public static void WriteLineIf(bool condition, object value, string category) { if (condition) WriteLine(value, category); }
        static void Event(TraceEventType t, string m, object[] a) { TraceEventCache c = new TraceEventCache(); string app = Path.GetFileName(Environment.GetCommandLineArgs()[0]); Each(l => { if (a == null) l.TraceEvent(c, app, t, 0, m); else l.TraceEvent(c, app, t, 0, m, a); }); }
        [Conditional("TRACE")] public static void TraceError(string message) { Event(TraceEventType.Error, message, null); }
        [Conditional("TRACE")] public static void TraceError(string format, params object[] args) { Event(TraceEventType.Error, format, args); }
        [Conditional("TRACE")] public static void TraceWarning(string message) { Event(TraceEventType.Warning, message, null); }
        [Conditional("TRACE")] public static void TraceWarning(string format, params object[] args) { Event(TraceEventType.Warning, format, args); }
        [Conditional("TRACE")] public static void TraceInformation(string message) { Event(TraceEventType.Information, message, null); }
        [Conditional("TRACE")] public static void TraceInformation(string format, params object[] args) { Event(TraceEventType.Information, format, args); }
    }
    public static class Debug {
        public static TraceListenerCollection Listeners { get { return Trace.Listeners; } }
        public static bool AutoFlush { get { return Trace.AutoFlush; } set { Trace.AutoFlush = value; } }
        public static int IndentLevel { get { return Trace.IndentLevel; } set { Trace.IndentLevel = value; } }
        public static int IndentSize { get { return Trace.IndentSize; } set { Trace.IndentSize = value; } }
        [Conditional("DEBUG")] public static void Flush() { foreach (TraceListener l in Listeners.ToArray()) l.Flush(); }
        [Conditional("DEBUG")] public static void Close() { foreach (TraceListener l in Listeners.ToArray()) l.Close(); }
        [Conditional("DEBUG")] public static void Indent() { IndentLevel++; }
        [Conditional("DEBUG")] public static void Unindent() { IndentLevel--; }
        [Conditional("DEBUG")] public static void Assert(bool condition) { if (!condition) Trace.Each(l => l.Fail("")); }
        [Conditional("DEBUG")] public static void Assert(bool condition, string message) { if (!condition) Trace.Each(l => l.Fail(message)); }
        [Conditional("DEBUG")] public static void Assert(bool condition, string message, string detailMessage) { if (!condition) Trace.Each(l => l.Fail(message, detailMessage)); }
        [Conditional("DEBUG")] public static void Assert(bool condition, string message, string detailMessageFormat, params object[] args) { if (!condition) Trace.Each(l => l.Fail(message, string.Format(CultureInfo.InvariantCulture, detailMessageFormat, args))); }
        [Conditional("DEBUG")] public static void Fail(string message) { Trace.Each(l => l.Fail(message)); }
        [Conditional("DEBUG")] public static void Fail(string message, string detailMessage) { Trace.Each(l => l.Fail(message, detailMessage)); }
        [Conditional("DEBUG")] public static void Print(string message) { Trace.Each(l => l.WriteLine(message)); }
        [Conditional("DEBUG")] public static void Print(string format, params object[] args) { Trace.Each(l => l.WriteLine(string.Format(CultureInfo.InvariantCulture, format, args))); }
        [Conditional("DEBUG")] public static void Write(string message) { Trace.Each(l => l.Write(message)); }
        [Conditional("DEBUG")] public static void Write(object value) { Trace.Each(l => l.Write(value)); }
        [Conditional("DEBUG")] public static void Write(string message, string category) { Trace.Each(l => l.Write(message, category)); }
        [Conditional("DEBUG")] public static void Write(object value, string category) { Trace.Each(l => l.Write(value, category)); }
        [Conditional("DEBUG")] public static void WriteLine(string message) { Trace.Each(l => l.WriteLine(message)); }
        [Conditional("DEBUG")] public static void WriteLine(object value) { Trace.Each(l => l.WriteLine(value)); }
        [Conditional("DEBUG")] public static void WriteLine(string message, string category) { Trace.Each(l => l.WriteLine(message, category)); }
        [Conditional("DEBUG")] public static void WriteLine(object value, string category) { Trace.Each(l => l.WriteLine(value, category)); }
        [Conditional("DEBUG")] public static void WriteLine(string format, params object[] args) { Trace.Each(l => l.WriteLine(string.Format(CultureInfo.InvariantCulture, format, args))); }
        [Conditional("DEBUG")] public static void WriteIf(bool condition, string message) { if (condition) Write(message); }
        [Conditional("DEBUG")] public static void WriteLineIf(bool condition, string message) { if (condition) WriteLine(message); }
        [Conditional("DEBUG")] public static void WriteLineIf(bool condition, object value) { if (condition) WriteLine(value); }
        [Conditional("DEBUG")] public static void WriteLineIf(bool condition, string message, string category) { if (condition) WriteLine(message, category); }
    }
    // 설정 파일의 <system.diagnostics><switches>를 읽는다
    public abstract class Switch {
        string _n, _d, _def; int _v; bool _ready; StringDictionary _a;
        protected Switch(string displayName, string description) : this(displayName, description, "0") { }
        protected Switch(string displayName, string description, string defaultSwitchValue) { _n = displayName ?? ""; _d = description; _def = defaultSwitchValue; }
        public string DisplayName { get { return _n; } }
        public string Description { get { return _d ?? ""; } }
        public StringDictionary Attributes { get { return _a ?? (_a = new StringDictionary()); } }
        string _t;
        protected string Value { get { Init(); return _t; } set { _t = value; _ready = true; OnValueChanged(); } }
        void Init() { if (_ready) return; _ready = true; _t = _def; if (!string.IsNullOrEmpty(_t)) OnValueChanged(); }
        protected int SwitchSetting { get { Init(); return _v; } set { _ready = true; if (_v != value) { _v = value; OnSwitchSettingChanged(); } } }
        protected virtual void OnSwitchSettingChanged() { }
        protected virtual void OnValueChanged() { SwitchSetting = int.Parse(_t, CultureInfo.InvariantCulture); }
        protected virtual string[] GetSupportedAttributes() { return null; }
    }
    public class BooleanSwitch : Switch { public BooleanSwitch(string displayName, string description) : base(displayName, description) { } public BooleanSwitch(string displayName, string description, string defaultSwitchValue) : base(displayName, description, defaultSwitchValue) { } public bool Enabled { get { return SwitchSetting != 0; } set { SwitchSetting = value ? 1 : 0; } } protected override void OnValueChanged() { bool b; if (bool.TryParse(Value, out b)) SwitchSetting = b ? 1 : 0; else base.OnValueChanged(); } }
    public class TraceSwitch : Switch {
        public TraceSwitch(string displayName, string description) : base(displayName, description) { }
        public TraceSwitch(string displayName, string description, string defaultSwitchValue) : base(displayName, description, defaultSwitchValue) { }
        public TraceLevel Level { get { return (TraceLevel)SwitchSetting; } set { if (value < TraceLevel.Off || value > TraceLevel.Verbose) throw new ArgumentException("The Level must be set to a value in the enumeration TraceLevel."); SwitchSetting = (int)value; } }
        public bool TraceError { get { return Level >= TraceLevel.Error; } }
        public bool TraceWarning { get { return Level >= TraceLevel.Warning; } }
        public bool TraceInfo { get { return Level >= TraceLevel.Info; } }
        public bool TraceVerbose { get { return Level == TraceLevel.Verbose; } }
        protected override void OnValueChanged() { SwitchSetting = (int)Enum.Parse(typeof(TraceLevel), Value, true); }
    }
    public class SourceSwitch : Switch { public SourceSwitch(string name) : base(name, "") { } public SourceSwitch(string displayName, string defaultSwitchValue) : base(displayName, "", defaultSwitchValue) { } public SourceLevels Level { get { return (SourceLevels)SwitchSetting; } set { SwitchSetting = (int)value; } } public bool ShouldTrace(TraceEventType eventType) { return (SwitchSetting & (int)eventType) != 0; } protected override void OnValueChanged() { SwitchSetting = (int)Enum.Parse(typeof(SourceLevels), Value, true); } }
    public class TraceSource {
        string _n; SourceSwitch _s; TraceListenerCollection _l; StringDictionary _a;
        public TraceSource(string name) : this(name, SourceLevels.Off) { }
        public TraceSource(string name, SourceLevels defaultLevel) { if (name == null) throw new ArgumentNullException("name"); if (name.Length == 0) throw new ArgumentException("name"); _n = name; _s = new SourceSwitch(name, defaultLevel.ToString()); _l = new TraceListenerCollection(); _l.Add(new DefaultTraceListener()); }
        public string Name { get { return _n; } }
        public StringDictionary Attributes { get { return _a ?? (_a = new StringDictionary()); } }
        public TraceListenerCollection Listeners { get { return _l; } }
        public SourceSwitch Switch { get { return _s; } set { if (value == null) throw new ArgumentNullException("Switch"); _s = value; } }
        public void Close() { foreach (TraceListener l in _l.ToArray()) l.Close(); }
        public void Flush() { foreach (TraceListener l in _l.ToArray()) l.Flush(); }
        void Go(TraceEventType t, Action<TraceListener, TraceEventCache> f) { if (!_s.ShouldTrace(t)) return; TraceEventCache c = new TraceEventCache(); foreach (TraceListener l in _l.ToArray()) { f(l, c); if (Trace.AutoFlush) l.Flush(); } }
        [Conditional("TRACE")] public void TraceEvent(TraceEventType eventType, int id) { Go(eventType, (l, c) => l.TraceEvent(c, _n, eventType, id)); }
        [Conditional("TRACE")] public void TraceEvent(TraceEventType eventType, int id, string message) { Go(eventType, (l, c) => l.TraceEvent(c, _n, eventType, id, message)); }
        [Conditional("TRACE")] public void TraceEvent(TraceEventType eventType, int id, string format, params object[] args) { Go(eventType, (l, c) => l.TraceEvent(c, _n, eventType, id, format, args)); }
        [Conditional("TRACE")] public void TraceData(TraceEventType eventType, int id, object data) { Go(eventType, (l, c) => l.TraceData(c, _n, eventType, id, data)); }
        [Conditional("TRACE")] public void TraceData(TraceEventType eventType, int id, params object[] data) { Go(eventType, (l, c) => l.TraceData(c, _n, eventType, id, data)); }
        [Conditional("TRACE")] public void TraceInformation(string message) { TraceEvent(TraceEventType.Information, 0, message, null); }
        [Conditional("TRACE")] public void TraceInformation(string format, params object[] args) { TraceEvent(TraceEventType.Information, 0, format, args); }
        [Conditional("TRACE")] public void TraceTransfer(int id, string message, Guid relatedActivityId) { Go(TraceEventType.Transfer, (l, c) => l.TraceTransfer(c, _n, id, message, relatedActivityId)); }
    }
}
namespace System.Diagnostics.Contracts {
    public static class Contract {
        [Conditional("DEBUG"), Conditional("CONTRACTS_FULL")] public static void Assume(bool condition) { }
        [Conditional("DEBUG"), Conditional("CONTRACTS_FULL")] public static void Assume(bool condition, string userMessage) { }
        [Conditional("DEBUG"), Conditional("CONTRACTS_FULL")] public static void Assert(bool condition) { }
        [Conditional("DEBUG"), Conditional("CONTRACTS_FULL")] public static void Assert(bool condition, string userMessage) { }
        [Conditional("CONTRACTS_FULL")] public static void Requires(bool condition) { }
        [Conditional("CONTRACTS_FULL")] public static void Requires(bool condition, string userMessage) { }
        public static void Requires<TException>(bool condition) where TException : Exception { }
        public static void Requires<TException>(bool condition, string userMessage) where TException : Exception { }
        [Conditional("CONTRACTS_FULL")] public static void Ensures(bool condition) { }
        [Conditional("CONTRACTS_FULL")] public static void Ensures(bool condition, string userMessage) { }
        [Conditional("CONTRACTS_FULL")] public static void Invariant(bool condition) { }
        [Conditional("CONTRACTS_FULL")] public static void Invariant(bool condition, string userMessage) { }
        [Conditional("CONTRACTS_FULL")] public static void EndContractBlock() { }
        public static T Result<T>() { return default(T); }
        public static T OldValue<T>(T value) { return default(T); }
        public static T ValueAtReturn<T>(out T value) { value = default(T); return value; }
        public static bool ForAll(int fromInclusive, int toExclusive, Predicate<int> predicate) { for (int i = fromInclusive; i < toExclusive; i++) if (!predicate(i)) return false; return true; }
        public static bool ForAll<T>(IEnumerable<T> collection, Predicate<T> predicate) { foreach (T x in collection) if (!predicate(x)) return false; return true; }
        public static bool Exists<T>(IEnumerable<T> collection, Predicate<T> predicate) { foreach (T x in collection) if (predicate(x)) return true; return false; }
    }
}
namespace System.Diagnostics.Tracing {
    // 듣는 쪽이 없는 것과 같다. 진짜 윈도우에서도 따로 켜지 않으면 아무 데도 적히지 않는다
    public class EventSourceOptionsBase { }
    public struct EventSourceOptions { public EventLevel Level { get; set; } public EventKeywords Keywords { get; set; } public EventOpcode Opcode { get; set; } public EventTags Tags { get; set; } public EventActivityOptions ActivityOptions { get; set; } }
    public class EventCommandEventArgs : EventArgs { internal EventCommandEventArgs() { } public EventCommand Command { get; internal set; } public IDictionary<string, string> Arguments { get; internal set; } public bool EnableEvent(int eventId) { return false; } public bool DisableEvent(int eventId) { return false; } }
    public class EventWrittenEventArgs : EventArgs { internal EventWrittenEventArgs() { } public string EventName { get; internal set; } public int EventId { get; internal set; } public string Message { get; internal set; } public EventLevel Level { get; internal set; } public EventKeywords Keywords { get; internal set; } public System.Collections.ObjectModel.ReadOnlyCollection<object> Payload { get; internal set; } public EventSource EventSource { get; internal set; } }
    public class EventSourceCreatedEventArgs : EventArgs { public EventSource EventSource { get; internal set; } }
    public class EventListener : IDisposable { public EventListener() { } public static int EventSourceIndex(EventSource eventSource) { return 0; } public virtual void Dispose() { } public void EnableEvents(EventSource eventSource, EventLevel level) { } public void EnableEvents(EventSource eventSource, EventLevel level, EventKeywords matchAnyKeyword) { } public void EnableEvents(EventSource eventSource, EventLevel level, EventKeywords matchAnyKeyword, IDictionary<string, string> arguments) { } public void DisableEvents(EventSource eventSource) { } protected internal virtual void OnEventSourceCreated(EventSource eventSource) { } protected internal virtual void OnEventWritten(EventWrittenEventArgs eventData) { } }
    public class EventSource : IDisposable {
        string _n;
        protected EventSource() : this(false) { }
        protected EventSource(bool throwOnEventWriteErrors) { EventSourceAttribute a = (EventSourceAttribute)Attribute.GetCustomAttribute(GetType(), typeof(EventSourceAttribute), false); _n = a != null && a.Name != null ? a.Name : GetType().Name; }
        protected EventSource(EventSourceSettings settings) : this(false) { }
        protected EventSource(EventSourceSettings settings, params string[] traits) : this(false) { }
        public EventSource(string eventSourceName) { _n = eventSourceName; }
        public EventSource(string eventSourceName, EventSourceSettings config) { _n = eventSourceName; }
        public EventSource(string eventSourceName, EventSourceSettings config, params string[] traits) { _n = eventSourceName; }
        public string Name { get { return _n; } }
        public Guid Guid { get { return Guid.Empty; } }
        public EventSourceSettings Settings { get { return 0; } }
        public Exception ConstructionException { get { return null; } }
        public static Guid CurrentThreadActivityId { get { return Guid.Empty; } }
        public static void SetCurrentThreadActivityId(Guid activityId) { }
        public static void SetCurrentThreadActivityId(Guid activityId, out Guid oldActivityThatWillContinue) { oldActivityThatWillContinue = Guid.Empty; }
        public static Guid GetGuid(Type eventSourceType) { return Guid.Empty; }
        public static string GetName(Type eventSourceType) { EventSourceAttribute a = (EventSourceAttribute)Attribute.GetCustomAttribute(eventSourceType, typeof(EventSourceAttribute), false); return a != null && a.Name != null ? a.Name : eventSourceType.Name; }
        public static IEnumerable<EventSource> GetSources() { return new EventSource[0]; }
        public bool IsEnabled() { return false; }
        public bool IsEnabled(EventLevel level, EventKeywords keywords) { return false; }
        public bool IsEnabled(EventLevel level, EventKeywords keywords, EventChannel channel) { return false; }
        public string GetTrait(string key) { return null; }
        public event EventHandler<EventCommandEventArgs> EventCommandExecuted { add { } remove { } }
        protected virtual void OnEventCommand(EventCommandEventArgs command) { }
        public void Dispose() { Dispose(true); }
        protected virtual void Dispose(bool disposing) { }
        protected internal struct EventData { public IntPtr DataPointer { get; set; } public int Size { get; set; } }
        public void Write(string eventName) { } public void Write(string eventName, EventSourceOptions options) { } public void Write<T>(string eventName, T data) { } public void Write<T>(string eventName, EventSourceOptions options, T data) { }
        protected void WriteEvent(int eventId) { } protected void WriteEvent(int eventId, int arg1) { } protected void WriteEvent(int eventId, int arg1, int arg2) { } protected void WriteEvent(int eventId, int arg1, int arg2, int arg3) { } protected void WriteEvent(int eventId, int arg1, string arg2) { } protected void WriteEvent(int eventId, long arg1) { } protected void WriteEvent(int eventId, long arg1, long arg2) { } protected void WriteEvent(int eventId, long arg1, long arg2, long arg3) { } protected void WriteEvent(int eventId, long arg1, string arg2) { } protected void WriteEvent(int eventId, string arg1) { } protected void WriteEvent(int eventId, string arg1, int arg2) { } protected void WriteEvent(int eventId, string arg1, int arg2, int arg3) { } protected void WriteEvent(int eventId, string arg1, long arg2) { } protected void WriteEvent(int eventId, string arg1, string arg2) { } protected void WriteEvent(int eventId, string arg1, string arg2, string arg3) { } protected void WriteEvent(int eventId, byte[] arg1) { } protected void WriteEvent(int eventId, params object[] args) { }
        protected unsafe void WriteEventCore(int eventId, int eventDataCount, EventData* data) { } protected void WriteEventWithRelatedActivityId(int eventId, Guid relatedActivityId, params object[] args) { }
        public override string ToString() { return "EventSource(" + Name + ", " + Guid + ")"; }
    }
}
namespace System.Security {
    public sealed class SecureString : IDisposable {
        StringBuilder _b = new StringBuilder(); bool _ro;
        public SecureString() { }
        public unsafe SecureString(char* value, int length) { for (int i = 0; i < length; i++) _b.Append(value[i]); }
        public int Length { get { return _b.Length; } }
        internal string Plain { get { return _b.ToString(); } }
        void W() { if (_ro) throw new InvalidOperationException("Instance is read-only."); }
        public void AppendChar(char c) { W(); _b.Append(c); }
        public void InsertAt(int index, char c) { W(); _b.Insert(index, c); }
        public void SetAt(int index, char c) { W(); _b[index] = c; }
        public void RemoveAt(int index) { W(); _b.Remove(index, 1); }
        public void Clear() { W(); _b.Length = 0; }
        public SecureString Copy() { SecureString s = new SecureString(); s._b.Append(_b.ToString()); return s; }
        public void MakeReadOnly() { _ro = true; }
        public bool IsReadOnly() { return _ro; }
        public void Dispose() { _b.Length = 0; }
    }
}
