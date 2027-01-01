// 환경, 콘솔, 형 만들기, Guid, 튜플
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;

namespace System {
    public enum PlatformID { Win32S, Win32Windows, Win32NT, WinCE, Unix, Xbox, MacOSX }
    [Serializable] public sealed class OperatingSystem : ICloneable {
        PlatformID _p; Version _v;
        public OperatingSystem(PlatformID platform, Version version) { _p = platform; _v = version; }
        public PlatformID Platform { get { return _p; } }
        public Version Version { get { return _v; } }
        public string ServicePack { get { return ""; } }
        public string VersionString { get { return "Microsoft Windows NT " + _v; } }
        public object Clone() { return this; }
        public override string ToString() { return VersionString; }
    }
    public static unsafe class Environment {
        internal static bool Failed;
        static string[] _args;
        static int _exit;
        public enum SpecialFolder { Desktop = 0, Programs = 2, Personal = 5, MyDocuments = 5, Favorites = 6, Startup = 7, Recent = 8, SendTo = 9, StartMenu = 11, MyMusic = 13, MyVideos = 14, DesktopDirectory = 16, MyComputer = 17, NetworkShortcuts = 19, Fonts = 20, Templates = 21, CommonStartMenu = 22, CommonPrograms = 23, CommonStartup = 24, CommonDesktopDirectory = 25, ApplicationData = 26, PrinterShortcuts = 27, LocalApplicationData = 28, InternetCache = 32, Cookies = 33, History = 34, CommonApplicationData = 35, Windows = 36, System = 37, ProgramFiles = 38, MyPictures = 39, UserProfile = 40, SystemX86 = 41, ProgramFilesX86 = 42, CommonProgramFiles = 43, CommonProgramFilesX86 = 44, CommonTemplates = 45, CommonDocuments = 46, CommonAdminTools = 47, AdminTools = 48, CommonMusic = 53, CommonPictures = 54, CommonVideos = 55, Resources = 56, LocalizedResources = 57, CommonOemLinks = 58, CDBurning = 59 }
        public enum SpecialFolderOption { None = 0, DoNotVerify = 16384, Create = 32768 }
        [DllImport("kernel32")] static extern char* GetCommandLineW();
        [DllImport("shell32")] static extern char** CommandLineToArgvW(char* line, out int n);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] static extern int GetEnvironmentVariableW(string name, char* to, int n);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool SetEnvironmentVariableW(string name, string value);
        [DllImport("kernel32")] static extern char* GetEnvironmentStringsW();
        [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern int ExpandEnvironmentStringsW(string from, char* to, int n);
        [DllImport("shell32", CharSet = CharSet.Unicode)] static extern int SHGetFolderPathW(IntPtr w, int folder, IntPtr token, int flags, char* to);
        [DllImport("kernel32")] static extern int GetTickCount();
        [DllImport("kernel32")] static extern int GetCurrentProcessId();
        static string[] All() { if (_args == null) { int n; char** p = CommandLineToArgvW(GetCommandLineW(), out n); _args = new string[n]; for (int i = 0; i < n; i++) _args[i] = new string(p[i]); } return _args; }
        internal static string[] Arguments() { string[] a = All(), r = new string[Math.Max(0, a.Length - 1)]; Array.Copy(a, 1, r, 0, r.Length); return r; }
        public static string[] GetCommandLineArgs() { return (string[])All().Clone(); }
        public static string CommandLine { get { return new string(GetCommandLineW()); } }
        /// 끝나기 전에 할 일: 앞쪽 스레드 기다리기, 끝남 알림, 밀린 글자 내보내기
        internal static void Leave() { Threading.Thread.JoinAll(); AppDomain.CurrentDomain.Bye(); try { Console.Out.Flush(); } catch (ObjectDisposedException) { /* 프로그램이 스스로 닫은 출력 */ } }
        public static int ExitCode { get { return _exit; } set { _exit = value; } }
        public static void Exit(int exitCode) { AppDomain.CurrentDomain.Bye(); Console.Out.Flush(); Native.ExitProcess((uint)exitCode); }
        public static void FailFast(string message) { FailFast(message, null); }
        public static void FailFast(string message, Exception exception) { Console.Error.WriteLine("\r\nUnhandled Exception: " + message); Native.ExitProcess(0x80131623); }
        public static bool HasShutdownStarted { get { return false; } }
        public static string NewLine { get { return "\r\n"; } }
        public static int TickCount { get { return GetTickCount(); } }
        public static int CurrentManagedThreadId { get { return Threading.Thread.CurrentThread.ManagedThreadId; } }
        public static int ProcessorCount { get { string s = GetEnvironmentVariable("NUMBER_OF_PROCESSORS"); int n; return s != null && int.TryParse(s, out n) ? n : 1; } }
        public static int SystemPageSize { get { return 4096; } }
        public static long WorkingSet { get { return GC.GetTotalMemory(false) + 8 << 20; } }
        public static bool Is64BitProcess { get { return sizeof(void*) == 8; } }
        public static bool Is64BitOperatingSystem { get { return sizeof(void*) == 8; } }
        public static Version Version { get { return new Version(4, 0, 30319, 42000); } }
        public static bool UserInteractive { get { return true; } }
        public static string StackTrace { [MethodImpl(MethodImplOptions.InternalCall)] get; }
        [StructLayout(LayoutKind.Sequential)] struct VersionInfo { public int size, major, minor, build, platform; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string pack; }
        [DllImport("ntdll")] static extern int RtlGetVersion([In, Out] byte[] v);
        // 선언서(manifest)가 없는 프로그램에는 진짜 윈도우도 6.2라고 답한다
        public static OperatingSystem OSVersion { get { return new OperatingSystem(PlatformID.Win32NT, new Version(6, 2, 9200, 0)); } }
        delegate int Fill(char* to, int n);
        static string Text(Fill f) { char[] b = new char[260]; for (;;) { int n; fixed (char* p = b) n = f(p, b.Length); if (n <= 0) return null; if (n < b.Length) return new string(b, 0, n); b = new char[n + 1]; } }
        [DllImport("kernel32")] static extern bool GetComputerNameW(char* to, ref int n);
        [DllImport("advapi32")] static extern bool GetUserNameW(char* to, ref int n);
        [DllImport("kernel32")] static extern int GetSystemDirectoryW(char* to, int n);
        public static string MachineName { get { return Text((p, n) => GetComputerNameW(p, ref n) ? n : 0); } }
        public static string UserName { get { return Text((p, n) => GetUserNameW(p, ref n) ? n - 1 : 0); } }
        public static string UserDomainName { get { return GetEnvironmentVariable("USERDOMAIN") ?? MachineName; } }
        public static string SystemDirectory { get { return Text(GetSystemDirectoryW); } }
        public static string CurrentDirectory { get { return Directory.GetCurrentDirectory(); } set { Directory.SetCurrentDirectory(value); } }
        public static string GetEnvironmentVariable(string variable) { if (variable == null) throw new ArgumentNullException("variable"); string s = Text((p, n) => { Marshal.SetLast(0); return GetEnvironmentVariableW(variable, p, n); }); return s ?? (Marshal.GetLastWin32Error() == 203 ? null : ""); }
        public static string GetEnvironmentVariable(string variable, EnvironmentVariableTarget target) { return target == EnvironmentVariableTarget.Process ? GetEnvironmentVariable(variable) : null; }
        public static void SetEnvironmentVariable(string variable, string value) { if (variable == null) throw new ArgumentNullException("variable"); if (variable.Length == 0) throw new ArgumentException("String cannot be of zero length.", "variable"); if (variable.IndexOf('=') >= 0) throw new ArgumentException("Environment variable name cannot contain equal character."); SetEnvironmentVariableW(variable, string.IsNullOrEmpty(value) ? null : value); }
        public static void SetEnvironmentVariable(string variable, string value, EnvironmentVariableTarget target) { SetEnvironmentVariable(variable, value); }
        public static IDictionary GetEnvironmentVariables() { Hashtable h = new Hashtable(); for (char* p = GetEnvironmentStringsW(); *p != 0;) { string s = new string(p); int i = s.IndexOf('=', 1); if (i > 0 && s[0] != '=') h[s.Substring(0, i)] = s.Substring(i + 1); p += s.Length + 1; } return h; }
        public static IDictionary GetEnvironmentVariables(EnvironmentVariableTarget target) { return GetEnvironmentVariables(); }
        public static string ExpandEnvironmentVariables(string name) { if (name == null) throw new ArgumentNullException("name"); if (name.Length == 0) return ""; int n = ExpandEnvironmentStringsW(name, null, 0); char[] b = new char[n + 1]; fixed (char* p = b) return new string(b, 0, ExpandEnvironmentStringsW(name, p, n + 1) - 1); }
        public static string GetFolderPath(SpecialFolder folder) { return GetFolderPath(folder, SpecialFolderOption.None); }
        public static string GetFolderPath(SpecialFolder folder, SpecialFolderOption option) { char* b = stackalloc char[300]; return SHGetFolderPathW(IntPtr.Zero, (int)folder | (int)option, IntPtr.Zero, 0, b) == 0 ? new string(b) : ""; }
        [DllImport("kernel32")] static extern int GetLogicalDriveStringsW(int n, char* to);
        public static string[] GetLogicalDrives() { char* b = stackalloc char[128]; int n = GetLogicalDriveStringsW(128, b); return n == 0 ? new string[0] : new string(b, 0, n - 1).Split('\0'); }
        internal static string GetResourceString(string s) { return s; }
        internal static int ProcessId { get { return GetCurrentProcessId(); } }
    }
    public enum EnvironmentVariableTarget { Process, User, Machine }

    [Serializable] public sealed class AppDomainSetup { public string PrivateBinPath { get; set; } public string PrivateBinPathProbe { get; set; } public string CachePath { get; set; } public string ShadowCopyDirectories { get; set; } public string ShadowCopyFiles { get; set; } public string DynamicBase { get; set; } public string LicenseFile { get; set; } public bool DisallowApplicationBaseProbing { get; set; } public bool DisallowBindingRedirects { get; set; } public bool DisallowCodeDownload { get; set; } public bool DisallowPublisherPolicy { get; set; } public LoaderOptimization LoaderOptimization { get; set; } public string[] AppDomainInitializerArguments { get; set; } public byte[] GetConfigurationBytes() { return null; } public void SetConfigurationBytes(byte[] value) { } public string ApplicationBase { get; set; } public string ConfigurationFile { get; set; } public string ApplicationName { get; set; } string _fx; public string TargetFrameworkName { set { _fx = value; } get { return _fx ?? ".NETFramework,Version=v4.7.2"; } } }
    public sealed class AppDomain : MarshalByRefObject, _AppDomain {
        static readonly AppDomain _one = new AppDomain();
        Hashtable _data = new Hashtable();
        AppDomain() { }
        // 새 도메인은 이름과 설정만 따로다. 정적 필드와 부른 모듈은 온 프로그램이 함께 쓴다
        [ThreadStatic] static AppDomain _cur; static int _ids = 1; int _id = 1; string _name; AppDomainSetup _set; bool _dead;
        public static AppDomain CurrentDomain { get { return _cur ?? _one; } }
        public static AppDomain CreateDomain(string friendlyName) { return CreateDomain(friendlyName, null, (AppDomainSetup)null); } public static AppDomain CreateDomain(string friendlyName, Security.Policy.Evidence securityInfo) { return CreateDomain(friendlyName, securityInfo, null); } public static AppDomain CreateDomain(string friendlyName, Security.Policy.Evidence securityInfo, AppDomainSetup info) { if (friendlyName == null) throw new ArgumentNullException("friendlyName", "Value cannot be null."); AppDomain d = new AppDomain(); d._id = Threading.Interlocked.Increment(ref _ids); d._name = friendlyName; d._set = info ?? _one.SetupInformation; if (d._set.ApplicationBase == null) d._set.ApplicationBase = _one.BaseDirectory; return d; } public static AppDomain CreateDomain(string friendlyName, Security.Policy.Evidence securityInfo, string appBasePath, string appRelativeSearchPath, bool shadowCopyFiles) { return CreateDomain(friendlyName, securityInfo, new AppDomainSetup { ApplicationBase = appBasePath, PrivateBinPath = appRelativeSearchPath }); } public static AppDomain CreateDomain(string friendlyName, Security.Policy.Evidence securityInfo, AppDomainSetup info, Security.PermissionSet grantSet, params Security.Policy.StrongName[] fullTrustAssemblies) { return CreateDomain(friendlyName, securityInfo, info); }
        void Live() { if (_dead) throw new AppDomainUnloadedException("Attempted to access an unloaded AppDomain."); } T In<T>(Func<T> f) { Live(); AppDomain was = _cur; _cur = this; try { return f(); } finally { _cur = was; } } public void DoCallBack(CrossAppDomainDelegate callBackDelegate) { if (callBackDelegate == null) throw new ArgumentNullException("callBackDelegate"); In(() => { callBackDelegate(); return 0; }); }
        static object New(Assembly a, string t, bool ic, BindingFlags f, Binder b, object[] args, CultureInfo c) { return Activator.CreateInstance(a.GetType(t, true, ic), f, b, args, c); } const BindingFlags Any = BindingFlags.Public | BindingFlags.Instance;
        public object CreateInstanceAndUnwrap(string assemblyName, string typeName) { return In(() => New(Assembly.Load(assemblyName), typeName, false, Any, null, null, null)); } public object CreateInstanceAndUnwrap(string assemblyName, string typeName, object[] activationAttributes) { return CreateInstanceAndUnwrap(assemblyName, typeName); } public object CreateInstanceAndUnwrap(string assemblyName, string typeName, bool ignoreCase, BindingFlags bindingAttr, Binder binder, object[] args, CultureInfo culture, object[] activationAttributes) { return In(() => New(Assembly.Load(assemblyName), typeName, ignoreCase, bindingAttr, binder, args, culture)); } public object CreateInstanceAndUnwrap(string assemblyName, string typeName, bool ignoreCase, BindingFlags bindingAttr, Binder binder, object[] args, CultureInfo culture, object[] activationAttributes, Security.Policy.Evidence securityAttributes) { return CreateInstanceAndUnwrap(assemblyName, typeName, ignoreCase, bindingAttr, binder, args, culture, activationAttributes); }
        public Runtime.Remoting.ObjectHandle CreateInstance(string assemblyName, string typeName) { return new Runtime.Remoting.ObjectHandle(CreateInstanceAndUnwrap(assemblyName, typeName)); } public Runtime.Remoting.ObjectHandle CreateInstance(string assemblyName, string typeName, bool ignoreCase, BindingFlags bindingAttr, Binder binder, object[] args, CultureInfo culture, object[] activationAttributes) { return new Runtime.Remoting.ObjectHandle(CreateInstanceAndUnwrap(assemblyName, typeName, ignoreCase, bindingAttr, binder, args, culture, activationAttributes)); } public Runtime.Remoting.ObjectHandle CreateInstance(string assemblyName, string typeName, bool ignoreCase, BindingFlags bindingAttr, Binder binder, object[] args, CultureInfo culture, object[] activationAttributes, Security.Policy.Evidence securityAttributes) { return CreateInstance(assemblyName, typeName, ignoreCase, bindingAttr, binder, args, culture, activationAttributes); }
        public object CreateInstanceFromAndUnwrap(string assemblyFile, string typeName) { return In(() => New(Assembly.LoadFrom(assemblyFile), typeName, false, Any, null, null, null)); } public object CreateInstanceFromAndUnwrap(string assemblyFile, string typeName, bool ignoreCase, BindingFlags bindingAttr, Binder binder, object[] args, CultureInfo culture, object[] activationAttributes) { return In(() => New(Assembly.LoadFrom(assemblyFile), typeName, ignoreCase, bindingAttr, binder, args, culture)); } public object CreateInstanceFromAndUnwrap(string assemblyFile, string typeName, bool ignoreCase, BindingFlags bindingAttr, Binder binder, object[] args, CultureInfo culture, object[] activationAttributes, Security.Policy.Evidence securityAttributes) { return CreateInstanceFromAndUnwrap(assemblyFile, typeName, ignoreCase, bindingAttr, binder, args, culture, activationAttributes); } public Runtime.Remoting.ObjectHandle CreateInstanceFrom(string assemblyFile, string typeName) { return new Runtime.Remoting.ObjectHandle(CreateInstanceFromAndUnwrap(assemblyFile, typeName)); } public Runtime.Remoting.ObjectHandle CreateInstanceFrom(string assemblyFile, string typeName, bool ignoreCase, BindingFlags bindingAttr, Binder binder, object[] args, CultureInfo culture, object[] activationAttributes) { return new Runtime.Remoting.ObjectHandle(CreateInstanceFromAndUnwrap(assemblyFile, typeName, ignoreCase, bindingAttr, binder, args, culture, activationAttributes)); } public Runtime.Remoting.ObjectHandle CreateInstanceFrom(string assemblyFile, string typeName, bool ignoreCase, BindingFlags bindingAttr, Binder binder, object[] args, CultureInfo culture, object[] activationAttributes, Security.Policy.Evidence securityAttributes) { return CreateInstanceFrom(assemblyFile, typeName, ignoreCase, bindingAttr, binder, args, culture, activationAttributes); }
        public int ExecuteAssembly(string assemblyFile) { return ExecuteAssembly(assemblyFile, new string[0]); } public int ExecuteAssembly(string assemblyFile, string[] args) { return In(() => Run(Assembly.LoadFrom(assemblyFile), args)); } public int ExecuteAssembly(string assemblyFile, Security.Policy.Evidence assemblySecurity, string[] args) { return ExecuteAssembly(assemblyFile, args); } public int ExecuteAssemblyByName(string assemblyName, params string[] args) { return In(() => Run(Assembly.Load(assemblyName), args)); } static int Run(Assembly a, string[] args) { MethodInfo m = a.EntryPoint; if (m == null) throw new MissingMethodException("Entry point not found in assembly '" + a.FullName + "'."); object r; try { r = m.Invoke(null, m.GetParameters().Length == 0 ? null : new object[] { args ?? new string[0] }); } catch (TargetInvocationException e) { Runtime.ExceptionServices.ExceptionDispatchInfo.Capture(e.InnerException).Throw(); throw; } return r is int ? (int)r : 0; }
        public string ApplyPolicy(string assemblyName) { return assemblyName; } public Security.Policy.Evidence Evidence { get { return new Security.Policy.Evidence(); } } public Security.PermissionSet PermissionSet { get { return new Security.PermissionSet(Security.Permissions.PermissionState.Unrestricted); } } public Assembly Load(byte[] raw, byte[] rawSymbolStore) { return Assembly.Load(raw); } public Assembly[] ReflectionOnlyGetAssemblies() { return new Assembly[0]; } [Obsolete] public void AppendPrivatePath(string path) { } [Obsolete] public void ClearPrivatePath() { } [Obsolete] public void SetShadowCopyFiles() { } [Obsolete] public void SetCachePath(string path) { } [Obsolete] public void SetDynamicBase(string path) { } public bool ShadowCopyFiles { get { return false; } } public TimeSpan MonitoringTotalProcessorTime { get { return TimeSpan.Zero; } } public bool? IsCompatibilitySwitchSet(string value) { return null; }
        public event EventHandler ProcessExit, DomainUnload;
        public event UnhandledExceptionEventHandler UnhandledException;
        public event ResolveEventHandler AssemblyResolve, ReflectionOnlyAssemblyResolve, TypeResolve, ResourceResolve;
        public event AssemblyLoadEventHandler AssemblyLoad;
        internal void NeedType(string name, Assembly by) { if (TypeResolve != null) foreach (ResolveEventHandler h in TypeResolve.GetInvocationList()) if (h(this, new ResolveEventArgs(name, by)) != null) return; } internal void Loaded(Assembly a) { if (AssemblyLoad != null) AssemblyLoad(this, new AssemblyLoadEventArgs(a)); }
        public Reflection.Emit.AssemblyBuilder DefineDynamicAssembly(AssemblyName name, Reflection.Emit.AssemblyBuilderAccess access) { return new Reflection.Emit.AssemblyBuilder(name, access, null, true); } public Reflection.Emit.AssemblyBuilder DefineDynamicAssembly(AssemblyName name, Reflection.Emit.AssemblyBuilderAccess access, string dir) { return new Reflection.Emit.AssemblyBuilder(name, access, dir, true); } public Reflection.Emit.AssemblyBuilder DefineDynamicAssembly(AssemblyName name, Reflection.Emit.AssemblyBuilderAccess access, IEnumerable<Reflection.Emit.CustomAttributeBuilder> assemblyAttributes) { return Reflection.Emit.AssemblyBuilder.With(new Reflection.Emit.AssemblyBuilder(name, access, null, true), assemblyAttributes); } public Reflection.Emit.AssemblyBuilder DefineDynamicAssembly(AssemblyName name, Reflection.Emit.AssemblyBuilderAccess access, string dir, bool isSynchronized, IEnumerable<Reflection.Emit.CustomAttributeBuilder> assemblyAttributes) { return Reflection.Emit.AssemblyBuilder.With(new Reflection.Emit.AssemblyBuilder(name, access, dir, true), assemblyAttributes); } public Reflection.Emit.AssemblyBuilder DefineDynamicAssembly(AssemblyName name, Reflection.Emit.AssemblyBuilderAccess access, Security.Policy.Evidence evidence) { return new Reflection.Emit.AssemblyBuilder(name, access, null, true); }
        public event EventHandler<Runtime.ExceptionServices.FirstChanceExceptionEventArgs> FirstChanceException;
        bool _gone;
        internal void Bye() { if (_gone) return; _gone = true; if (ProcessExit != null) ProcessExit(this, EventArgs.Empty); }
        internal void Died(object e) { if (UnhandledException != null) UnhandledException(this, new UnhandledExceptionEventArgs(e, true)); }
        internal string ShortName() { Assembly a = Assembly.GetEntryAssembly(); return a == null ? "" : a.GetName().Name; }
        public string FriendlyName { get { return _name ?? Path.GetFileName(Native.ModuleName()); } }
        public string BaseDirectory { get { string s = _set != null ? Path.GetFullPath(_set.ApplicationBase) : Path.GetDirectoryName(Native.ModuleName()); return s.EndsWith("\\", StringComparison.Ordinal) ? s : s + "\\"; } }
        public string RelativeSearchPath { get { return null; } }
        public string DynamicDirectory { get { return null; } }
        public AppDomainSetup SetupInformation { get { if (_set != null) return _set; AppDomainSetup s = new AppDomainSetup(); s.ApplicationBase = BaseDirectory; s.ConfigurationFile = Native.ModuleName() + ".config"; s.ApplicationName = FriendlyName; return s; } }
        public int Id { get { return _id; } }
        public bool IsFullyTrusted { get { return true; } }
        public bool IsHomogenous { get { return true; } }
        public bool IsDefaultAppDomain() { return this == _one; }
        public bool IsFinalizingForUnload() { return false; }
        public Assembly[] GetAssemblies() { return Assembly.All(); }
        public Assembly Load(string name) { return Assembly.Load(name); }
        public Assembly Load(byte[] raw) { return Assembly.Load(raw); }
        public Assembly Load(AssemblyName name) { return Assembly.Load(name); }
        internal Assembly Resolve(string name) { if (AssemblyResolve != null) foreach (ResolveEventHandler h in AssemblyResolve.GetInvocationList()) { Assembly a = h(this, new ResolveEventArgs(name)); if (a != null) return a; } return null; }
        public object GetData(string name) { return _data[name]; }
        public void SetData(string name, object data) { _data[name] = data; }
        public static int GetCurrentThreadId() { return Threading.Thread.CurrentThread.ManagedThreadId; }
        public static void Unload(AppDomain domain) { if (domain == null) throw new ArgumentNullException("domain"); if (domain != _one) { domain.Live(); if (domain.DomainUnload != null) domain.DomainUnload(domain, EventArgs.Empty); domain._dead = true; return; } throw new CannotUnloadAppDomainException("The default application domain cannot be unloaded."); }
        public void SetPrincipalPolicy(Security.Principal.PrincipalPolicy policy) { }
        public override string ToString() { return "Name:" + FriendlyName + "\r\nThere are no context policies.\r\n"; }
    }
    [Serializable] public class CannotUnloadAppDomainException : SystemException { public CannotUnloadAppDomainException() { } public CannotUnloadAppDomainException(string message) : base(message) { } }
    [Serializable] public delegate void AssemblyLoadEventHandler(object sender, AssemblyLoadEventArgs args);
    public class AssemblyLoadEventArgs : EventArgs { public AssemblyLoadEventArgs(Assembly a) { LoadedAssembly = a; } public Assembly LoadedAssembly { get; private set; } }
    public static class AppContext { public static string BaseDirectory { get { return AppDomain.CurrentDomain.BaseDirectory; } } public static string TargetFrameworkName { get { return ".NETFramework,Version=v4.7.2"; } } static Dictionary<string, bool> _s = new Dictionary<string, bool>(); public static bool TryGetSwitch(string name, out bool on) { return _s.TryGetValue(name, out on); } public static void SetSwitch(string name, bool on) { _s[name] = on; } public static object GetData(string name) { return AppDomain.CurrentDomain.GetData(name); } }

    public static class Activator {
        public static T CreateInstance<T>() {
            if (default(T) != null) return default(T);
            return (T)CreateInstance(typeof(T), true);
        }
        public static object CreateInstance(Type type) { return CreateInstance(type, false); }
        public static object CreateInstance(Type type, bool nonPublic) {
            if (type == null) throw new ArgumentNullException("type");
            if (type.ContainsGenericParameters) throw new ArgumentException("Cannot create an instance of " + type + " because Type.ContainsGenericParameters is true.");
            if (type.IsAbstract) throw new MissingMethodException(type.IsInterface ? "Cannot create an instance of an interface." : "Cannot create an abstract class.");
            ConstructorInfo c = type.IsArray ? null : type.GetConstructor(BindingFlags.Instance | BindingFlags.Public | (nonPublic ? BindingFlags.NonPublic : 0), null, Type.EmptyTypes, null);
            if (c != null) return c.Invoke(null);
            if (type.IsValueType) return Nullable.GetUnderlyingType(type) != null ? null : RuntimeHelpers.GetUninitializedObject(type);
            throw new MissingMethodException("No parameterless constructor defined for this object.");
        }
        public static object CreateInstance(Type type, params object[] args) { return CreateInstance(type, BindingFlags.Instance | BindingFlags.Public | BindingFlags.CreateInstance, null, args, null, null); }
        public static object CreateInstance(Type type, object[] args, object[] activationAttributes) { return CreateInstance(type, args); }
        public static object CreateInstance(Type type, BindingFlags bindingAttr, Binder binder, object[] args, CultureInfo culture) { return CreateInstance(type, bindingAttr, binder, args, culture, null); }
        public static object CreateInstance(Type type, BindingFlags bindingAttr, Binder binder, object[] args, CultureInfo culture, object[] activationAttributes) {
            if (type == null) throw new ArgumentNullException("type");
            if (args == null || args.Length == 0) return CreateInstance(type, (bindingAttr & BindingFlags.NonPublic) != 0);
            if (type.IsArray) return Array.CreateInstance(type.GetElementType(), Array.ConvertAll(args, a => Convert.ToInt32(a)));
            if ((bindingAttr & (BindingFlags.Public | BindingFlags.NonPublic)) == 0) bindingAttr |= BindingFlags.Public;
            MethodBase m = Pick.By(type.GetConstructors(bindingAttr & ~BindingFlags.Static | BindingFlags.Instance), ref args);
            if (m == null) throw new MissingMethodException("Constructor on type '" + type.FullName + "' not found.");
            return ((ConstructorInfo)m).Invoke(args);
        }
        public static Runtime.Remoting.ObjectHandle CreateInstance(string assemblyName, string typeName) { Assembly a = assemblyName == null ? Assembly.GetCallingAssembly() : Assembly.Load(assemblyName); return new Runtime.Remoting.ObjectHandle(CreateInstance(a.GetType(typeName, true))); }
        public static Runtime.Remoting.ObjectHandle CreateInstanceFrom(string file, string typeName) { return new Runtime.Remoting.ObjectHandle(CreateInstance(Assembly.LoadFrom(file).GetType(typeName, true))); }
        public static object GetObject(Type type, string url) { throw new NotSupportedException(); }
    }

    [Serializable, StructLayout(LayoutKind.Sequential)] public unsafe struct Guid : IFormattable, IComparable, IComparable<Guid>, IEquatable<Guid> {
        int _a; short _b, _c; byte _d, _e, _f, _g, _h, _i, _j, _k;
        public static readonly Guid Empty;
        [DllImport("ole32")] static extern int CoCreateGuid(out Guid g);
        public static Guid NewGuid() { Guid g; CoCreateGuid(out g); return g; }
        public Guid(byte[] b) { if (b == null) throw new ArgumentNullException("b"); if (b.Length != 16) throw new ArgumentException("Byte array for GUID must be exactly 16 bytes long."); fixed (byte* p = b) this = *(Guid*)p; }
        public Guid(int a, short b, short c, byte d, byte e, byte f, byte g, byte h, byte i, byte j, byte k) { _a = a; _b = b; _c = c; _d = d; _e = e; _f = f; _g = g; _h = h; _i = i; _j = j; _k = k; }
        public Guid(uint a, ushort b, ushort c, byte d, byte e, byte f, byte g, byte h, byte i, byte j, byte k) : this((int)a, (short)b, (short)c, d, e, f, g, h, i, j, k) { }
        public Guid(int a, short b, short c, byte[] d) : this(a, b, c, d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]) { }
        public Guid(string g) { this = Parse(g); }
        public byte[] ToByteArray() { byte[] r = new byte[16]; fixed (byte* p = r) *(Guid*)p = this; return r; }
        static bool Hex(string s, int i, int n, out ulong v) { v = 0; if (i + n > s.Length) return false; for (int k = 0; k < n; k++) { int c = s[i + k], x = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; if (x < 0) return false; v = v << 4 | (uint)x; } return true; }
        public static bool TryParse(string input, out Guid result) {
            result = Empty;
            if (input == null) return false;
            string s = input.Trim();
            if (s.StartsWith("{0x", StringComparison.OrdinalIgnoreCase)) {
                string[] p = s.Replace("{", "").Replace("}", "").Split(',');
                ulong[] v = new ulong[11];
                if (p.Length != 11) return false;
                for (int i = 0; i < 11; i++) { string t = p[i].Trim(); if (!t.StartsWith("0x", StringComparison.OrdinalIgnoreCase) || !Hex(t, 2, t.Length - 2, out v[i])) return false; }
                result = new Guid((uint)v[0], (ushort)v[1], (ushort)v[2], (byte)v[3], (byte)v[4], (byte)v[5], (byte)v[6], (byte)v[7], (byte)v[8], (byte)v[9], (byte)v[10]);
                return true;
            }
            if (s.Length == 38 && (s[0] == '{' && s[37] == '}' || s[0] == '(' && s[37] == ')')) s = s.Substring(1, 36);
            if (s.Length == 36) { if (s[8] != '-' || s[13] != '-' || s[18] != '-' || s[23] != '-') return false; s = s.Remove(23, 1).Remove(18, 1).Remove(13, 1).Remove(8, 1); }
            ulong a, b, c, d;
            if (s.Length != 32 || !Hex(s, 0, 8, out a) || !Hex(s, 8, 4, out b) || !Hex(s, 12, 4, out c) || !Hex(s, 16, 16, out d)) return false;
            result = new Guid((uint)a, (ushort)b, (ushort)c, (byte)(d >> 56), (byte)(d >> 48), (byte)(d >> 40), (byte)(d >> 32), (byte)(d >> 24), (byte)(d >> 16), (byte)(d >> 8), (byte)d);
            return true;
        }
        public static Guid Parse(string input) { if (input == null) throw new ArgumentNullException("input"); Guid g; if (!TryParse(input, out g)) throw new FormatException("Guid should contain 32 digits with 4 dashes (xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx)."); return g; }
        public static Guid ParseExact(string input, string format) { return Parse(input); }
        public override string ToString() { return ToString("D", null); }
        public string ToString(string format) { return ToString(format, null); }
        public string ToString(string format, IFormatProvider provider) {
            string f = string.IsNullOrEmpty(format) ? "D" : format.ToUpperInvariant();
            string a = _a.ToString("x8"), b = _b.ToString("x4"), c = _c.ToString("x4"), d = _d.ToString("x2") + _e.ToString("x2"), e = _f.ToString("x2") + _g.ToString("x2") + _h.ToString("x2") + _i.ToString("x2") + _j.ToString("x2") + _k.ToString("x2");
            switch (f) {
                case "N": return a + b + c + d + e;
                case "D": return a + "-" + b + "-" + c + "-" + d + "-" + e;
                case "B": return "{" + ToString("D") + "}";
                case "P": return "(" + ToString("D") + ")";
                case "X": string r = "{0x" + a + ",0x" + b + ",0x" + c + ",{"; string t = d + e; for (int i = 0; i < 8; i++) r += (i > 0 ? "," : "") + "0x" + t.Substring(i * 2, 2); return r + "}}";
            }
            throw new FormatException("Format String can be only \"D\", \"d\", \"N\", \"n\", \"P\", \"p\", \"B\", \"b\", \"X\" or \"x\".");
        }
        public override int GetHashCode() { return _a ^ (_b << 16 | (ushort)_c) ^ (_f << 24 | _k); }
        public bool Equals(Guid o) { fixed (int* p = &_a) { long* a = (long*)p, b = (long*)&o; return a[0] == b[0] && a[1] == b[1]; } }
        public override bool Equals(object o) { return o is Guid && Equals((Guid)o); }
        public int CompareTo(object value) { if (value == null) return 1; if (!(value is Guid)) throw new ArgumentException("Object must be of type GUID."); return CompareTo((Guid)value); }
        public int CompareTo(Guid v) { if (_a != v._a) return (uint)_a < (uint)v._a ? -1 : 1; if (_b != v._b) return (uint)_b < (uint)v._b ? -1 : 1; if (_c != v._c) return (uint)_c < (uint)v._c ? -1 : 1; byte[] a = ToByteArray(), b = v.ToByteArray(); for (int i = 8; i < 16; i++) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1; return 0; }
        public static bool operator ==(Guid a, Guid b) { return a.Equals(b); }
        public static bool operator !=(Guid a, Guid b) { return !a.Equals(b); }
    }

    public enum ConsoleColor { Black, DarkBlue, DarkGreen, DarkCyan, DarkRed, DarkMagenta, DarkYellow, Gray, DarkGray, Blue, Green, Cyan, Red, Magenta, Yellow, White }
    [Flags] public enum ConsoleModifiers { Alt = 1, Shift = 2, Control = 4 }
    public enum ConsoleSpecialKey { ControlC, ControlBreak }
    public enum ConsoleKey { Backspace = 8, Tab = 9, Clear = 12, Enter = 13, Pause = 19, Escape = 27, Spacebar = 32, PageUp = 33, PageDown = 34, End = 35, Home = 36, LeftArrow = 37, UpArrow = 38, RightArrow = 39, DownArrow = 40, Select = 41, Print = 42, Execute = 43, PrintScreen = 44, Insert = 45, Delete = 46, Help = 47, D0 = 48, D1, D2, D3, D4, D5, D6, D7, D8, D9, A = 65, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z, LeftWindows = 91, RightWindows = 92, Applications = 93, Sleep = 95, NumPad0 = 96, NumPad1, NumPad2, NumPad3, NumPad4, NumPad5, NumPad6, NumPad7, NumPad8, NumPad9, Multiply = 106, Add, Separator, Subtract, Decimal, Divide, F1 = 112, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12, F13, F14, F15, F16, F17, F18, F19, F20, F21, F22, F23, F24, Oem1 = 186, OemPlus = 187, OemComma = 188, OemMinus = 189, OemPeriod = 190, Oem2 = 191, Oem3 = 192, Oem4 = 219, Oem5 = 220, Oem6 = 221, Oem7 = 222, Oem8 = 223, Oem102 = 226 }
    [Serializable] public struct ConsoleKeyInfo {
        char _c; ConsoleKey _k; ConsoleModifiers _m;
        public ConsoleKeyInfo(char keyChar, ConsoleKey key, bool shift, bool alt, bool control) { _c = keyChar; _k = key; _m = (alt ? ConsoleModifiers.Alt : 0) | (shift ? ConsoleModifiers.Shift : 0) | (control ? ConsoleModifiers.Control : 0); }
        public char KeyChar { get { return _c; } }
        public ConsoleKey Key { get { return _k; } }
        public ConsoleModifiers Modifiers { get { return _m; } }
        public override bool Equals(object o) { return o is ConsoleKeyInfo && ((ConsoleKeyInfo)o)._c == _c && ((ConsoleKeyInfo)o)._k == _k && ((ConsoleKeyInfo)o)._m == _m; }
        public override int GetHashCode() { return _c | (int)_m; }
    }
    public delegate void ConsoleCancelEventHandler(object sender, ConsoleCancelEventArgs e);
    [Serializable] public sealed class ConsoleCancelEventArgs : EventArgs { public bool Cancel { get; set; } public ConsoleSpecialKey SpecialKey { get { return ConsoleSpecialKey.ControlC; } } }
    public static unsafe class Console {
        [DllImport("kernel32")] static extern IntPtr GetStdHandle(int n);
        [DllImport("kernel32")] static extern bool GetConsoleMode(IntPtr h, out uint mode);
        [DllImport("kernel32")] static extern bool SetConsoleMode(IntPtr h, uint mode);
        [DllImport("kernel32")] static extern bool WriteConsoleW(IntPtr h, char* s, int n, out int done, IntPtr z);
        [DllImport("kernel32")] static extern bool ReadConsoleW(IntPtr h, char* s, int n, out int done, IntPtr z);
        [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern bool SetConsoleTitleW(string s);
        [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern int GetConsoleTitleW(StringBuilder s, int n);
        [DllImport("kernel32")] static extern bool SetConsoleTextAttribute(IntPtr h, short a);
        [DllImport("kernel32")] static extern bool SetConsoleCursorPosition(IntPtr h, int xy);
        [DllImport("kernel32")] static extern bool FillConsoleOutputCharacterW(IntPtr h, char c, int n, int xy, out int done);
        [DllImport("kernel32")] static extern bool FillConsoleOutputAttribute(IntPtr h, short a, int n, int xy, out int done);
        [DllImport("kernel32")] static extern int GetConsoleOutputCP();
        [DllImport("kernel32")] static extern int GetConsoleCP();
        [DllImport("kernel32")] static extern bool SetConsoleOutputCP(int cp);
        [DllImport("kernel32")] static extern bool SetConsoleCP(int cp);
        [DllImport("kernel32")] static extern bool Beep(int f, int ms);
        [StructLayout(LayoutKind.Sequential)] struct Screen { public short w, h, x, y, attr, l, t, r, b, mw, mh; }
        [DllImport("kernel32")] static extern bool GetConsoleScreenBufferInfo(IntPtr h, out Screen s);
        [StructLayout(LayoutKind.Sequential)] struct Input { public short type, pad; public int down; public short times, key, scan; public char c; public int state; }
        [DllImport("kernel32")] static extern bool ReadConsoleInputW(IntPtr h, out Input i, int n, out int done);
        [DllImport("kernel32")] static extern bool PeekConsoleInputW(IntPtr h, out Input i, int n, out int done);
        internal static bool Real(IntPtr h) { uint m; return GetConsoleMode(h, out m); }
        static TextWriter _out, _err; static TextReader _in; static Encoding _oe, _ie;
        class Screen_ : TextWriter {
            IntPtr _h;
            public Screen_(IntPtr h) { _h = h; }
            public override Encoding Encoding { get { return OutputEncoding; } }
            public override void Write(char c) { int d; WriteConsoleW(_h, &c, 1, out d, IntPtr.Zero); }
            public override void Write(string s) { if (string.IsNullOrEmpty(s)) return; int d; fixed (char* p = s) WriteConsoleW(_h, p, s.Length, out d, IntPtr.Zero); }
            public override void Write(char[] b, int i, int n) { if (n <= 0) return; int d; fixed (char* p = b) WriteConsoleW(_h, p + i, n, out d, IntPtr.Zero); }
            // 줄과 줄바꿈을 한 번에 써야 다른 스레드의 글자가 끼지 않는다
            public override void WriteLine(string s) { Write(s + Eol); }
        }
        class Keyboard : TextReader {
            IntPtr _h; string _l = ""; int _i;
            public Keyboard(IntPtr h) { _h = h; }
            bool More() { if (_i < _l.Length) return true; char[] b = new char[4096]; int n; bool ok; fixed (char* p = b) ok = ReadConsoleW(_h, p, b.Length, out n, IntPtr.Zero); if (!ok || n == 0 || b[0] == 26) return false; _l = new string(b, 0, n); _i = 0; return true; }
            public override int Peek() { return More() ? _l[_i] : -1; }
            public override int Read() { return More() ? _l[_i++] : -1; }
        }
        static TextWriter Open(int n) {
            IntPtr h = GetStdHandle(n);
            if (h == IntPtr.Zero || h == (IntPtr)(-1)) return TextWriter.Null;
            if (Real(h)) return TextWriter.Synchronized(new Screen_(h));
            StreamWriter w = new StreamWriter(new ConsoleStream(h, true), OutputEncoding.Bare(), 256);
            w.AutoFlush = true;
            return TextWriter.Synchronized(w);
        }
        public static TextWriter Out { get { return _out ?? (_out = Open(-11)); } }
        public static TextWriter Error { get { return _err ?? (_err = Open(-12)); } }
        public static TextReader In { get { if (_in == null) { IntPtr h = GetStdHandle(-10); _in = h == IntPtr.Zero || h == (IntPtr)(-1) ? TextReader.Null : Real(h) ? new Keyboard(h) : (TextReader)new StreamReader(new ConsoleStream(h, false), InputEncoding, false); } return _in; } }
        public static void SetOut(TextWriter newOut) { if (newOut == null) throw new ArgumentNullException("newOut"); _out = TextWriter.Synchronized(newOut); }
        public static void SetError(TextWriter newError) { if (newError == null) throw new ArgumentNullException("newError"); _err = TextWriter.Synchronized(newError); }
        public static void SetIn(TextReader newIn) { if (newIn == null) throw new ArgumentNullException("newIn"); _in = newIn; }
        public static Stream OpenStandardOutput() { return new ConsoleStream(GetStdHandle(-11), true); }
        public static Stream OpenStandardOutput(int bufferSize) { return OpenStandardOutput(); }
        public static Stream OpenStandardError() { return new ConsoleStream(GetStdHandle(-12), true); }
        public static Stream OpenStandardError(int bufferSize) { return OpenStandardError(); }
        public static Stream OpenStandardInput() { return new ConsoleStream(GetStdHandle(-10), false); }
        public static Stream OpenStandardInput(int bufferSize) { return OpenStandardInput(); }
        public static bool IsOutputRedirected { get { return !Real(GetStdHandle(-11)); } }
        public static bool IsErrorRedirected { get { return !Real(GetStdHandle(-12)); } }
        public static bool IsInputRedirected { get { return !Real(GetStdHandle(-10)); } }
        // 콘솔을 고친 적이 없으면(437) UTF-8로 쓴다. 가짜 PC의 화면은 UTF-8을 읽고, 437로는 한글이 모두 물음표가 된다
        static Encoding Shown(int cp) { return Encoding.GetEncoding(cp == 0 || cp == 437 ? 65001 : cp); }
        public static Encoding OutputEncoding { get { return _oe ?? (_oe = Shown(GetConsoleOutputCP())); } set { if (value == null) throw new ArgumentNullException("value"); if (_out != null) _out.Flush(); _oe = value; SetConsoleOutputCP(value.CodePage); _out = _err = null; } }
        public static Encoding InputEncoding { get { return _ie ?? (_ie = Shown(GetConsoleCP())); } set { if (value == null) throw new ArgumentNullException("value"); _ie = value; SetConsoleCP(value.CodePage); _in = null; } }
        public static event ConsoleCancelEventHandler CancelKeyPress;
        public static string Title { get { StringBuilder b = new StringBuilder(1024); GetConsoleTitleW(b, 1024); return b.ToString(); } set { if (value == null) throw new ArgumentNullException("value"); SetConsoleTitleW(value); } }
        static Screen Info() { Screen s; GetConsoleScreenBufferInfo(GetStdHandle(-11), out s); return s; }
        static short _attr = 7;
        static void Paint(int v, int shift) { if ((uint)v > 15) throw new ArgumentException("The ConsoleColor enum value was not defined on that enum. Please use a defined color from the enum."); _attr = (short)(_attr & ~(15 << shift) | v << shift); SetConsoleTextAttribute(GetStdHandle(-11), _attr); }
        public static ConsoleColor ForegroundColor { get { return (ConsoleColor)(_attr & 15); } set { Paint((int)value, 0); } }
        public static ConsoleColor BackgroundColor { get { return (ConsoleColor)(_attr >> 4 & 15); } set { Paint((int)value, 4); } }
        public static void ResetColor() { _attr = 7; SetConsoleTextAttribute(GetStdHandle(-11), _attr); }
        public static int CursorLeft { get { return Info().x; } set { SetCursorPosition(value, CursorTop); } }
        public static int CursorTop { get { return Info().y; } set { SetCursorPosition(CursorLeft, value); } }
        public static void SetCursorPosition(int left, int top) { if (left < 0) throw new ArgumentOutOfRangeException("left"); if (top < 0) throw new ArgumentOutOfRangeException("top"); SetConsoleCursorPosition(GetStdHandle(-11), top << 16 | left & 0xffff); }
        public static bool CursorVisible { get; set; }
        public static int CursorSize { get { return 25; } set { } }
        static Screen Need() { Screen s; if (!GetConsoleScreenBufferInfo(GetStdHandle(-11), out s)) throw new IOException("The handle is invalid.\r\n"); return s; }
        public static int WindowWidth { get { Screen s = Need(); return s.r - s.l + 1; } set { } }
        public static int WindowHeight { get { Screen s = Need(); return s.b - s.t + 1; } set { } }
        public static int WindowLeft { get { return Need().l; } set { } }
        public static int WindowTop { get { return Need().t; } set { } }
        public static int LargestWindowWidth { get { return Need().mw; } }
        public static int LargestWindowHeight { get { return Need().mh; } }
        public static int BufferWidth { get { return Need().w; } set { } }
        public static int BufferHeight { get { return Need().h; } set { } }
        public static void SetWindowSize(int width, int height) { }
        public static void SetBufferSize(int width, int height) { }
        public static void SetWindowPosition(int left, int top) { }
        public static void Clear() { Screen s = Need(); int d; IntPtr h = GetStdHandle(-11); FillConsoleOutputCharacterW(h, ' ', s.w * s.h, 0, out d); FillConsoleOutputAttribute(h, _attr, s.w * s.h, 0, out d); SetConsoleCursorPosition(h, 0); }
        public static void Beep() { Beep(800, 200); }
        public static void Beep(int frequency, int duration, bool x = false) { Beep(frequency, duration); }
        public static bool TreatControlCAsInput { get; set; }
        public static bool NumberLock { get { return true; } }
        public static bool CapsLock { get { return false; } }
        public static bool KeyAvailable { get { IntPtr h = GetStdHandle(-10); if (!Real(h)) throw new InvalidOperationException("Cannot see if a key has been pressed when either application does not have a console or when console input has been redirected from a file. Try Console.In.Peek."); Input i; int n; while (PeekConsoleInputW(h, out i, 1, out n) && n > 0) { if (i.type == 1 && i.down != 0 && !Mod(i.key)) return true; ReadConsoleInputW(h, out i, 1, out n); } return false; } }
        static bool Mod(short k) { return k >= 16 && k <= 18 || k == 20 || k == 144 || k == 145; }
        public static ConsoleKeyInfo ReadKey() { return ReadKey(false); }
        public static ConsoleKeyInfo ReadKey(bool intercept) {
            IntPtr h = GetStdHandle(-10);
            if (!Real(h)) throw new InvalidOperationException("Cannot read keys when either application does not have a console or when console input has been redirected from a file. Try Console.Read.");
            for (;;) {
                Input i; int n;
                if (!ReadConsoleInputW(h, out i, 1, out n) || n == 0) throw new InvalidOperationException("Application cannot read keys.");
                if (i.type != 1 || i.down == 0 || Mod(i.key)) continue;
                if (!intercept && i.c != 0) Write(i.c);
                return new ConsoleKeyInfo(i.c, (ConsoleKey)i.key, (i.state & 16) != 0, (i.state & 3) != 0, (i.state & 12) != 0);
            }
        }
        public static int Read() { return In.Read(); }
        public static string ReadLine() { return In.ReadLine(); }
        public static void WriteLine() { Out.WriteLine(); }
        public static void WriteLine(bool value) { Out.WriteLine(value); }
        public static void WriteLine(char value) { Out.WriteLine(value); }
        public static void WriteLine(char[] buffer) { Out.WriteLine(buffer); }
        public static void WriteLine(char[] buffer, int index, int count) { Out.WriteLine(buffer, index, count); }
        public static void WriteLine(decimal value) { Out.WriteLine(value); }
        public static void WriteLine(double value) { Out.WriteLine(value); }
        public static void WriteLine(float value) { Out.WriteLine(value); }
        public static void WriteLine(int value) { Out.WriteLine(value); }
        public static void WriteLine(uint value) { Out.WriteLine(value); }
        public static void WriteLine(long value) { Out.WriteLine(value); }
        public static void WriteLine(ulong value) { Out.WriteLine(value); }
        public static void WriteLine(object value) { Out.WriteLine(value); }
        public static void WriteLine(string value) { Out.WriteLine(value); }
        public static void WriteLine(string format, object arg0) { Out.WriteLine(format, arg0); }
        public static void WriteLine(string format, object arg0, object arg1) { Out.WriteLine(format, arg0, arg1); }
        public static void WriteLine(string format, object arg0, object arg1, object arg2) { Out.WriteLine(format, arg0, arg1, arg2); }
        public static void WriteLine(string format, params object[] arg) { if (arg == null) Out.WriteLine(format, null, null); else Out.WriteLine(format, arg); }
        public static void Write(bool value) { Out.Write(value); }
        public static void Write(char value) { Out.Write(value); }
        public static void Write(char[] buffer) { Out.Write(buffer); }
        public static void Write(char[] buffer, int index, int count) { Out.Write(buffer, index, count); }
        public static void Write(double value) { Out.Write(value); }
        public static void Write(decimal value) { Out.Write(value); }
        public static void Write(float value) { Out.Write(value); }
        public static void Write(int value) { Out.Write(value); }
        public static void Write(uint value) { Out.Write(value); }
        public static void Write(long value) { Out.Write(value); }
        public static void Write(ulong value) { Out.Write(value); }
        public static void Write(object value) { Out.Write(value); }
        public static void Write(string value) { Out.Write(value); }
        public static void Write(string format, object arg0) { Out.Write(format, arg0); }
        public static void Write(string format, object arg0, object arg1) { Out.Write(format, arg0, arg1); }
        public static void Write(string format, object arg0, object arg1, object arg2) { Out.Write(format, arg0, arg1, arg2); }
        public static void Write(string format, params object[] arg) { if (arg == null) Out.Write(format, null, null); else Out.Write(format, arg); }
    }
    internal interface ITuple { string Rest(StringBuilder b); int Size { get; } }
    [Serializable] public class Tuple<T1> : IStructuralEquatable, IStructuralComparable, IComparable, ITuple {
        T1 _0;
        public Tuple(T1 item1) { _0 = item1; }
        public T1 Item1 { get { return _0; } }
        public override bool Equals(object obj) { return ((IStructuralEquatable)this).Equals(obj, EqualityComparer<object>.Default); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { Tuple<T1> o = other as Tuple<T1>; return o != null && c.Equals(_0, o._0); }
        public override int GetHashCode() { return ((IStructuralEquatable)this).GetHashCode(EqualityComparer<object>.Default); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return Tuple.Mix(c.GetHashCode(_0)); }
        int IComparable.CompareTo(object obj) { return ((IStructuralComparable)this).CompareTo(obj, Comparer<object>.Default); }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; Tuple<T1> o = other as Tuple<T1>; if (o == null) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); int r = 0; if (r == 0) r = c.Compare(_0, o._0); return r; }
        int ITuple.Size { get { return 1; } }
        string ITuple.Rest(StringBuilder b) { b.Append(_0); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable, StructLayout(LayoutKind.Auto)] public struct ValueTuple<T1> : IEquatable<ValueTuple<T1>>, IStructuralEquatable, IStructuralComparable, IComparable, IComparable<ValueTuple<T1>>, ITuple {
        public T1 Item1;
        public ValueTuple(T1 item1) { Item1 = item1; }
        public override bool Equals(object obj) { return obj is ValueTuple<T1> && Equals((ValueTuple<T1>)obj); }
        public bool Equals(ValueTuple<T1> o) { return EqualityComparer<T1>.Default.Equals(Item1, o.Item1); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { if (!(other is ValueTuple<T1>)) return false; ValueTuple<T1> o = (ValueTuple<T1>)other; return c.Equals(Item1, o.Item1); }
        public override int GetHashCode() { return EqualityComparer<T1>.Default.GetHashCode(Item1); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return c.GetHashCode(Item1); }
        int IComparable.CompareTo(object other) { if (other == null) return 1; if (!(other is ValueTuple<T1>)) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); return CompareTo((ValueTuple<T1>)other); }
        public int CompareTo(ValueTuple<T1> o) { int r = 0; if (r == 0) r = Comparer<T1>.Default.Compare(Item1, o.Item1); return r; }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; ValueTuple<T1> o = (ValueTuple<T1>)other; int r = 0; if (r == 0) r = c.Compare(Item1, o.Item1); return r; }
        int ITuple.Size { get { return 1; } }
        string ITuple.Rest(StringBuilder b) { b.Append(Item1); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable] public class Tuple<T1, T2> : IStructuralEquatable, IStructuralComparable, IComparable, ITuple {
        T1 _0; T2 _1;
        public Tuple(T1 item1, T2 item2) { _0 = item1; _1 = item2; }
        public T1 Item1 { get { return _0; } } public T2 Item2 { get { return _1; } }
        public override bool Equals(object obj) { return ((IStructuralEquatable)this).Equals(obj, EqualityComparer<object>.Default); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { Tuple<T1, T2> o = other as Tuple<T1, T2>; return o != null && c.Equals(_0, o._0) && c.Equals(_1, o._1); }
        public override int GetHashCode() { return ((IStructuralEquatable)this).GetHashCode(EqualityComparer<object>.Default); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return Tuple.Mix(c.GetHashCode(_0), c.GetHashCode(_1)); }
        int IComparable.CompareTo(object obj) { return ((IStructuralComparable)this).CompareTo(obj, Comparer<object>.Default); }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; Tuple<T1, T2> o = other as Tuple<T1, T2>; if (o == null) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); int r = 0; if (r == 0) r = c.Compare(_0, o._0); if (r == 0) r = c.Compare(_1, o._1); return r; }
        int ITuple.Size { get { return 2; } }
        string ITuple.Rest(StringBuilder b) { b.Append(_0).Append(", ").Append(_1); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable, StructLayout(LayoutKind.Auto)] public struct ValueTuple<T1, T2> : IEquatable<ValueTuple<T1, T2>>, IStructuralEquatable, IStructuralComparable, IComparable, IComparable<ValueTuple<T1, T2>>, ITuple {
        public T1 Item1; public T2 Item2;
        public ValueTuple(T1 item1, T2 item2) { Item1 = item1; Item2 = item2; }
        public override bool Equals(object obj) { return obj is ValueTuple<T1, T2> && Equals((ValueTuple<T1, T2>)obj); }
        public bool Equals(ValueTuple<T1, T2> o) { return EqualityComparer<T1>.Default.Equals(Item1, o.Item1) && EqualityComparer<T2>.Default.Equals(Item2, o.Item2); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { if (!(other is ValueTuple<T1, T2>)) return false; ValueTuple<T1, T2> o = (ValueTuple<T1, T2>)other; return c.Equals(Item1, o.Item1) && c.Equals(Item2, o.Item2); }
        public override int GetHashCode() { return ValueTuple.Mix(EqualityComparer<T1>.Default.GetHashCode(Item1), EqualityComparer<T2>.Default.GetHashCode(Item2)); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return ValueTuple.Mix(c.GetHashCode(Item1), c.GetHashCode(Item2)); }
        int IComparable.CompareTo(object other) { if (other == null) return 1; if (!(other is ValueTuple<T1, T2>)) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); return CompareTo((ValueTuple<T1, T2>)other); }
        public int CompareTo(ValueTuple<T1, T2> o) { int r = 0; if (r == 0) r = Comparer<T1>.Default.Compare(Item1, o.Item1); if (r == 0) r = Comparer<T2>.Default.Compare(Item2, o.Item2); return r; }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; ValueTuple<T1, T2> o = (ValueTuple<T1, T2>)other; int r = 0; if (r == 0) r = c.Compare(Item1, o.Item1); if (r == 0) r = c.Compare(Item2, o.Item2); return r; }
        int ITuple.Size { get { return 2; } }
        string ITuple.Rest(StringBuilder b) { b.Append(Item1).Append(", ").Append(Item2); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable] public class Tuple<T1, T2, T3> : IStructuralEquatable, IStructuralComparable, IComparable, ITuple {
        T1 _0; T2 _1; T3 _2;
        public Tuple(T1 item1, T2 item2, T3 item3) { _0 = item1; _1 = item2; _2 = item3; }
        public T1 Item1 { get { return _0; } } public T2 Item2 { get { return _1; } } public T3 Item3 { get { return _2; } }
        public override bool Equals(object obj) { return ((IStructuralEquatable)this).Equals(obj, EqualityComparer<object>.Default); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { Tuple<T1, T2, T3> o = other as Tuple<T1, T2, T3>; return o != null && c.Equals(_0, o._0) && c.Equals(_1, o._1) && c.Equals(_2, o._2); }
        public override int GetHashCode() { return ((IStructuralEquatable)this).GetHashCode(EqualityComparer<object>.Default); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return Tuple.Mix(c.GetHashCode(_0), c.GetHashCode(_1), c.GetHashCode(_2)); }
        int IComparable.CompareTo(object obj) { return ((IStructuralComparable)this).CompareTo(obj, Comparer<object>.Default); }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; Tuple<T1, T2, T3> o = other as Tuple<T1, T2, T3>; if (o == null) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); int r = 0; if (r == 0) r = c.Compare(_0, o._0); if (r == 0) r = c.Compare(_1, o._1); if (r == 0) r = c.Compare(_2, o._2); return r; }
        int ITuple.Size { get { return 3; } }
        string ITuple.Rest(StringBuilder b) { b.Append(_0).Append(", ").Append(_1).Append(", ").Append(_2); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable, StructLayout(LayoutKind.Auto)] public struct ValueTuple<T1, T2, T3> : IEquatable<ValueTuple<T1, T2, T3>>, IStructuralEquatable, IStructuralComparable, IComparable, IComparable<ValueTuple<T1, T2, T3>>, ITuple {
        public T1 Item1; public T2 Item2; public T3 Item3;
        public ValueTuple(T1 item1, T2 item2, T3 item3) { Item1 = item1; Item2 = item2; Item3 = item3; }
        public override bool Equals(object obj) { return obj is ValueTuple<T1, T2, T3> && Equals((ValueTuple<T1, T2, T3>)obj); }
        public bool Equals(ValueTuple<T1, T2, T3> o) { return EqualityComparer<T1>.Default.Equals(Item1, o.Item1) && EqualityComparer<T2>.Default.Equals(Item2, o.Item2) && EqualityComparer<T3>.Default.Equals(Item3, o.Item3); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { if (!(other is ValueTuple<T1, T2, T3>)) return false; ValueTuple<T1, T2, T3> o = (ValueTuple<T1, T2, T3>)other; return c.Equals(Item1, o.Item1) && c.Equals(Item2, o.Item2) && c.Equals(Item3, o.Item3); }
        public override int GetHashCode() { return ValueTuple.Mix(EqualityComparer<T1>.Default.GetHashCode(Item1), EqualityComparer<T2>.Default.GetHashCode(Item2), EqualityComparer<T3>.Default.GetHashCode(Item3)); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return ValueTuple.Mix(c.GetHashCode(Item1), c.GetHashCode(Item2), c.GetHashCode(Item3)); }
        int IComparable.CompareTo(object other) { if (other == null) return 1; if (!(other is ValueTuple<T1, T2, T3>)) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); return CompareTo((ValueTuple<T1, T2, T3>)other); }
        public int CompareTo(ValueTuple<T1, T2, T3> o) { int r = 0; if (r == 0) r = Comparer<T1>.Default.Compare(Item1, o.Item1); if (r == 0) r = Comparer<T2>.Default.Compare(Item2, o.Item2); if (r == 0) r = Comparer<T3>.Default.Compare(Item3, o.Item3); return r; }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; ValueTuple<T1, T2, T3> o = (ValueTuple<T1, T2, T3>)other; int r = 0; if (r == 0) r = c.Compare(Item1, o.Item1); if (r == 0) r = c.Compare(Item2, o.Item2); if (r == 0) r = c.Compare(Item3, o.Item3); return r; }
        int ITuple.Size { get { return 3; } }
        string ITuple.Rest(StringBuilder b) { b.Append(Item1).Append(", ").Append(Item2).Append(", ").Append(Item3); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable] public class Tuple<T1, T2, T3, T4> : IStructuralEquatable, IStructuralComparable, IComparable, ITuple {
        T1 _0; T2 _1; T3 _2; T4 _3;
        public Tuple(T1 item1, T2 item2, T3 item3, T4 item4) { _0 = item1; _1 = item2; _2 = item3; _3 = item4; }
        public T1 Item1 { get { return _0; } } public T2 Item2 { get { return _1; } } public T3 Item3 { get { return _2; } } public T4 Item4 { get { return _3; } }
        public override bool Equals(object obj) { return ((IStructuralEquatable)this).Equals(obj, EqualityComparer<object>.Default); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { Tuple<T1, T2, T3, T4> o = other as Tuple<T1, T2, T3, T4>; return o != null && c.Equals(_0, o._0) && c.Equals(_1, o._1) && c.Equals(_2, o._2) && c.Equals(_3, o._3); }
        public override int GetHashCode() { return ((IStructuralEquatable)this).GetHashCode(EqualityComparer<object>.Default); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return Tuple.Mix(c.GetHashCode(_0), c.GetHashCode(_1), c.GetHashCode(_2), c.GetHashCode(_3)); }
        int IComparable.CompareTo(object obj) { return ((IStructuralComparable)this).CompareTo(obj, Comparer<object>.Default); }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; Tuple<T1, T2, T3, T4> o = other as Tuple<T1, T2, T3, T4>; if (o == null) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); int r = 0; if (r == 0) r = c.Compare(_0, o._0); if (r == 0) r = c.Compare(_1, o._1); if (r == 0) r = c.Compare(_2, o._2); if (r == 0) r = c.Compare(_3, o._3); return r; }
        int ITuple.Size { get { return 4; } }
        string ITuple.Rest(StringBuilder b) { b.Append(_0).Append(", ").Append(_1).Append(", ").Append(_2).Append(", ").Append(_3); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable, StructLayout(LayoutKind.Auto)] public struct ValueTuple<T1, T2, T3, T4> : IEquatable<ValueTuple<T1, T2, T3, T4>>, IStructuralEquatable, IStructuralComparable, IComparable, IComparable<ValueTuple<T1, T2, T3, T4>>, ITuple {
        public T1 Item1; public T2 Item2; public T3 Item3; public T4 Item4;
        public ValueTuple(T1 item1, T2 item2, T3 item3, T4 item4) { Item1 = item1; Item2 = item2; Item3 = item3; Item4 = item4; }
        public override bool Equals(object obj) { return obj is ValueTuple<T1, T2, T3, T4> && Equals((ValueTuple<T1, T2, T3, T4>)obj); }
        public bool Equals(ValueTuple<T1, T2, T3, T4> o) { return EqualityComparer<T1>.Default.Equals(Item1, o.Item1) && EqualityComparer<T2>.Default.Equals(Item2, o.Item2) && EqualityComparer<T3>.Default.Equals(Item3, o.Item3) && EqualityComparer<T4>.Default.Equals(Item4, o.Item4); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { if (!(other is ValueTuple<T1, T2, T3, T4>)) return false; ValueTuple<T1, T2, T3, T4> o = (ValueTuple<T1, T2, T3, T4>)other; return c.Equals(Item1, o.Item1) && c.Equals(Item2, o.Item2) && c.Equals(Item3, o.Item3) && c.Equals(Item4, o.Item4); }
        public override int GetHashCode() { return ValueTuple.Mix(EqualityComparer<T1>.Default.GetHashCode(Item1), EqualityComparer<T2>.Default.GetHashCode(Item2), EqualityComparer<T3>.Default.GetHashCode(Item3), EqualityComparer<T4>.Default.GetHashCode(Item4)); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return ValueTuple.Mix(c.GetHashCode(Item1), c.GetHashCode(Item2), c.GetHashCode(Item3), c.GetHashCode(Item4)); }
        int IComparable.CompareTo(object other) { if (other == null) return 1; if (!(other is ValueTuple<T1, T2, T3, T4>)) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); return CompareTo((ValueTuple<T1, T2, T3, T4>)other); }
        public int CompareTo(ValueTuple<T1, T2, T3, T4> o) { int r = 0; if (r == 0) r = Comparer<T1>.Default.Compare(Item1, o.Item1); if (r == 0) r = Comparer<T2>.Default.Compare(Item2, o.Item2); if (r == 0) r = Comparer<T3>.Default.Compare(Item3, o.Item3); if (r == 0) r = Comparer<T4>.Default.Compare(Item4, o.Item4); return r; }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; ValueTuple<T1, T2, T3, T4> o = (ValueTuple<T1, T2, T3, T4>)other; int r = 0; if (r == 0) r = c.Compare(Item1, o.Item1); if (r == 0) r = c.Compare(Item2, o.Item2); if (r == 0) r = c.Compare(Item3, o.Item3); if (r == 0) r = c.Compare(Item4, o.Item4); return r; }
        int ITuple.Size { get { return 4; } }
        string ITuple.Rest(StringBuilder b) { b.Append(Item1).Append(", ").Append(Item2).Append(", ").Append(Item3).Append(", ").Append(Item4); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable] public class Tuple<T1, T2, T3, T4, T5> : IStructuralEquatable, IStructuralComparable, IComparable, ITuple {
        T1 _0; T2 _1; T3 _2; T4 _3; T5 _4;
        public Tuple(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5) { _0 = item1; _1 = item2; _2 = item3; _3 = item4; _4 = item5; }
        public T1 Item1 { get { return _0; } } public T2 Item2 { get { return _1; } } public T3 Item3 { get { return _2; } } public T4 Item4 { get { return _3; } } public T5 Item5 { get { return _4; } }
        public override bool Equals(object obj) { return ((IStructuralEquatable)this).Equals(obj, EqualityComparer<object>.Default); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { Tuple<T1, T2, T3, T4, T5> o = other as Tuple<T1, T2, T3, T4, T5>; return o != null && c.Equals(_0, o._0) && c.Equals(_1, o._1) && c.Equals(_2, o._2) && c.Equals(_3, o._3) && c.Equals(_4, o._4); }
        public override int GetHashCode() { return ((IStructuralEquatable)this).GetHashCode(EqualityComparer<object>.Default); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return Tuple.Mix(c.GetHashCode(_0), c.GetHashCode(_1), c.GetHashCode(_2), c.GetHashCode(_3), c.GetHashCode(_4)); }
        int IComparable.CompareTo(object obj) { return ((IStructuralComparable)this).CompareTo(obj, Comparer<object>.Default); }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; Tuple<T1, T2, T3, T4, T5> o = other as Tuple<T1, T2, T3, T4, T5>; if (o == null) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); int r = 0; if (r == 0) r = c.Compare(_0, o._0); if (r == 0) r = c.Compare(_1, o._1); if (r == 0) r = c.Compare(_2, o._2); if (r == 0) r = c.Compare(_3, o._3); if (r == 0) r = c.Compare(_4, o._4); return r; }
        int ITuple.Size { get { return 5; } }
        string ITuple.Rest(StringBuilder b) { b.Append(_0).Append(", ").Append(_1).Append(", ").Append(_2).Append(", ").Append(_3).Append(", ").Append(_4); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable, StructLayout(LayoutKind.Auto)] public struct ValueTuple<T1, T2, T3, T4, T5> : IEquatable<ValueTuple<T1, T2, T3, T4, T5>>, IStructuralEquatable, IStructuralComparable, IComparable, IComparable<ValueTuple<T1, T2, T3, T4, T5>>, ITuple {
        public T1 Item1; public T2 Item2; public T3 Item3; public T4 Item4; public T5 Item5;
        public ValueTuple(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5) { Item1 = item1; Item2 = item2; Item3 = item3; Item4 = item4; Item5 = item5; }
        public override bool Equals(object obj) { return obj is ValueTuple<T1, T2, T3, T4, T5> && Equals((ValueTuple<T1, T2, T3, T4, T5>)obj); }
        public bool Equals(ValueTuple<T1, T2, T3, T4, T5> o) { return EqualityComparer<T1>.Default.Equals(Item1, o.Item1) && EqualityComparer<T2>.Default.Equals(Item2, o.Item2) && EqualityComparer<T3>.Default.Equals(Item3, o.Item3) && EqualityComparer<T4>.Default.Equals(Item4, o.Item4) && EqualityComparer<T5>.Default.Equals(Item5, o.Item5); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { if (!(other is ValueTuple<T1, T2, T3, T4, T5>)) return false; ValueTuple<T1, T2, T3, T4, T5> o = (ValueTuple<T1, T2, T3, T4, T5>)other; return c.Equals(Item1, o.Item1) && c.Equals(Item2, o.Item2) && c.Equals(Item3, o.Item3) && c.Equals(Item4, o.Item4) && c.Equals(Item5, o.Item5); }
        public override int GetHashCode() { return ValueTuple.Mix(EqualityComparer<T1>.Default.GetHashCode(Item1), EqualityComparer<T2>.Default.GetHashCode(Item2), EqualityComparer<T3>.Default.GetHashCode(Item3), EqualityComparer<T4>.Default.GetHashCode(Item4), EqualityComparer<T5>.Default.GetHashCode(Item5)); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return ValueTuple.Mix(c.GetHashCode(Item1), c.GetHashCode(Item2), c.GetHashCode(Item3), c.GetHashCode(Item4), c.GetHashCode(Item5)); }
        int IComparable.CompareTo(object other) { if (other == null) return 1; if (!(other is ValueTuple<T1, T2, T3, T4, T5>)) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); return CompareTo((ValueTuple<T1, T2, T3, T4, T5>)other); }
        public int CompareTo(ValueTuple<T1, T2, T3, T4, T5> o) { int r = 0; if (r == 0) r = Comparer<T1>.Default.Compare(Item1, o.Item1); if (r == 0) r = Comparer<T2>.Default.Compare(Item2, o.Item2); if (r == 0) r = Comparer<T3>.Default.Compare(Item3, o.Item3); if (r == 0) r = Comparer<T4>.Default.Compare(Item4, o.Item4); if (r == 0) r = Comparer<T5>.Default.Compare(Item5, o.Item5); return r; }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; ValueTuple<T1, T2, T3, T4, T5> o = (ValueTuple<T1, T2, T3, T4, T5>)other; int r = 0; if (r == 0) r = c.Compare(Item1, o.Item1); if (r == 0) r = c.Compare(Item2, o.Item2); if (r == 0) r = c.Compare(Item3, o.Item3); if (r == 0) r = c.Compare(Item4, o.Item4); if (r == 0) r = c.Compare(Item5, o.Item5); return r; }
        int ITuple.Size { get { return 5; } }
        string ITuple.Rest(StringBuilder b) { b.Append(Item1).Append(", ").Append(Item2).Append(", ").Append(Item3).Append(", ").Append(Item4).Append(", ").Append(Item5); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable] public class Tuple<T1, T2, T3, T4, T5, T6> : IStructuralEquatable, IStructuralComparable, IComparable, ITuple {
        T1 _0; T2 _1; T3 _2; T4 _3; T5 _4; T6 _5;
        public Tuple(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5, T6 item6) { _0 = item1; _1 = item2; _2 = item3; _3 = item4; _4 = item5; _5 = item6; }
        public T1 Item1 { get { return _0; } } public T2 Item2 { get { return _1; } } public T3 Item3 { get { return _2; } } public T4 Item4 { get { return _3; } } public T5 Item5 { get { return _4; } } public T6 Item6 { get { return _5; } }
        public override bool Equals(object obj) { return ((IStructuralEquatable)this).Equals(obj, EqualityComparer<object>.Default); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { Tuple<T1, T2, T3, T4, T5, T6> o = other as Tuple<T1, T2, T3, T4, T5, T6>; return o != null && c.Equals(_0, o._0) && c.Equals(_1, o._1) && c.Equals(_2, o._2) && c.Equals(_3, o._3) && c.Equals(_4, o._4) && c.Equals(_5, o._5); }
        public override int GetHashCode() { return ((IStructuralEquatable)this).GetHashCode(EqualityComparer<object>.Default); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return Tuple.Mix(c.GetHashCode(_0), c.GetHashCode(_1), c.GetHashCode(_2), c.GetHashCode(_3), c.GetHashCode(_4), c.GetHashCode(_5)); }
        int IComparable.CompareTo(object obj) { return ((IStructuralComparable)this).CompareTo(obj, Comparer<object>.Default); }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; Tuple<T1, T2, T3, T4, T5, T6> o = other as Tuple<T1, T2, T3, T4, T5, T6>; if (o == null) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); int r = 0; if (r == 0) r = c.Compare(_0, o._0); if (r == 0) r = c.Compare(_1, o._1); if (r == 0) r = c.Compare(_2, o._2); if (r == 0) r = c.Compare(_3, o._3); if (r == 0) r = c.Compare(_4, o._4); if (r == 0) r = c.Compare(_5, o._5); return r; }
        int ITuple.Size { get { return 6; } }
        string ITuple.Rest(StringBuilder b) { b.Append(_0).Append(", ").Append(_1).Append(", ").Append(_2).Append(", ").Append(_3).Append(", ").Append(_4).Append(", ").Append(_5); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable, StructLayout(LayoutKind.Auto)] public struct ValueTuple<T1, T2, T3, T4, T5, T6> : IEquatable<ValueTuple<T1, T2, T3, T4, T5, T6>>, IStructuralEquatable, IStructuralComparable, IComparable, IComparable<ValueTuple<T1, T2, T3, T4, T5, T6>>, ITuple {
        public T1 Item1; public T2 Item2; public T3 Item3; public T4 Item4; public T5 Item5; public T6 Item6;
        public ValueTuple(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5, T6 item6) { Item1 = item1; Item2 = item2; Item3 = item3; Item4 = item4; Item5 = item5; Item6 = item6; }
        public override bool Equals(object obj) { return obj is ValueTuple<T1, T2, T3, T4, T5, T6> && Equals((ValueTuple<T1, T2, T3, T4, T5, T6>)obj); }
        public bool Equals(ValueTuple<T1, T2, T3, T4, T5, T6> o) { return EqualityComparer<T1>.Default.Equals(Item1, o.Item1) && EqualityComparer<T2>.Default.Equals(Item2, o.Item2) && EqualityComparer<T3>.Default.Equals(Item3, o.Item3) && EqualityComparer<T4>.Default.Equals(Item4, o.Item4) && EqualityComparer<T5>.Default.Equals(Item5, o.Item5) && EqualityComparer<T6>.Default.Equals(Item6, o.Item6); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { if (!(other is ValueTuple<T1, T2, T3, T4, T5, T6>)) return false; ValueTuple<T1, T2, T3, T4, T5, T6> o = (ValueTuple<T1, T2, T3, T4, T5, T6>)other; return c.Equals(Item1, o.Item1) && c.Equals(Item2, o.Item2) && c.Equals(Item3, o.Item3) && c.Equals(Item4, o.Item4) && c.Equals(Item5, o.Item5) && c.Equals(Item6, o.Item6); }
        public override int GetHashCode() { return ValueTuple.Mix(EqualityComparer<T1>.Default.GetHashCode(Item1), EqualityComparer<T2>.Default.GetHashCode(Item2), EqualityComparer<T3>.Default.GetHashCode(Item3), EqualityComparer<T4>.Default.GetHashCode(Item4), EqualityComparer<T5>.Default.GetHashCode(Item5), EqualityComparer<T6>.Default.GetHashCode(Item6)); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return ValueTuple.Mix(c.GetHashCode(Item1), c.GetHashCode(Item2), c.GetHashCode(Item3), c.GetHashCode(Item4), c.GetHashCode(Item5), c.GetHashCode(Item6)); }
        int IComparable.CompareTo(object other) { if (other == null) return 1; if (!(other is ValueTuple<T1, T2, T3, T4, T5, T6>)) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); return CompareTo((ValueTuple<T1, T2, T3, T4, T5, T6>)other); }
        public int CompareTo(ValueTuple<T1, T2, T3, T4, T5, T6> o) { int r = 0; if (r == 0) r = Comparer<T1>.Default.Compare(Item1, o.Item1); if (r == 0) r = Comparer<T2>.Default.Compare(Item2, o.Item2); if (r == 0) r = Comparer<T3>.Default.Compare(Item3, o.Item3); if (r == 0) r = Comparer<T4>.Default.Compare(Item4, o.Item4); if (r == 0) r = Comparer<T5>.Default.Compare(Item5, o.Item5); if (r == 0) r = Comparer<T6>.Default.Compare(Item6, o.Item6); return r; }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; ValueTuple<T1, T2, T3, T4, T5, T6> o = (ValueTuple<T1, T2, T3, T4, T5, T6>)other; int r = 0; if (r == 0) r = c.Compare(Item1, o.Item1); if (r == 0) r = c.Compare(Item2, o.Item2); if (r == 0) r = c.Compare(Item3, o.Item3); if (r == 0) r = c.Compare(Item4, o.Item4); if (r == 0) r = c.Compare(Item5, o.Item5); if (r == 0) r = c.Compare(Item6, o.Item6); return r; }
        int ITuple.Size { get { return 6; } }
        string ITuple.Rest(StringBuilder b) { b.Append(Item1).Append(", ").Append(Item2).Append(", ").Append(Item3).Append(", ").Append(Item4).Append(", ").Append(Item5).Append(", ").Append(Item6); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable] public class Tuple<T1, T2, T3, T4, T5, T6, T7> : IStructuralEquatable, IStructuralComparable, IComparable, ITuple {
        T1 _0; T2 _1; T3 _2; T4 _3; T5 _4; T6 _5; T7 _6;
        public Tuple(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5, T6 item6, T7 item7) { _0 = item1; _1 = item2; _2 = item3; _3 = item4; _4 = item5; _5 = item6; _6 = item7; }
        public T1 Item1 { get { return _0; } } public T2 Item2 { get { return _1; } } public T3 Item3 { get { return _2; } } public T4 Item4 { get { return _3; } } public T5 Item5 { get { return _4; } } public T6 Item6 { get { return _5; } } public T7 Item7 { get { return _6; } }
        public override bool Equals(object obj) { return ((IStructuralEquatable)this).Equals(obj, EqualityComparer<object>.Default); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { Tuple<T1, T2, T3, T4, T5, T6, T7> o = other as Tuple<T1, T2, T3, T4, T5, T6, T7>; return o != null && c.Equals(_0, o._0) && c.Equals(_1, o._1) && c.Equals(_2, o._2) && c.Equals(_3, o._3) && c.Equals(_4, o._4) && c.Equals(_5, o._5) && c.Equals(_6, o._6); }
        public override int GetHashCode() { return ((IStructuralEquatable)this).GetHashCode(EqualityComparer<object>.Default); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return Tuple.Mix(c.GetHashCode(_0), c.GetHashCode(_1), c.GetHashCode(_2), c.GetHashCode(_3), c.GetHashCode(_4), c.GetHashCode(_5), c.GetHashCode(_6)); }
        int IComparable.CompareTo(object obj) { return ((IStructuralComparable)this).CompareTo(obj, Comparer<object>.Default); }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; Tuple<T1, T2, T3, T4, T5, T6, T7> o = other as Tuple<T1, T2, T3, T4, T5, T6, T7>; if (o == null) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); int r = 0; if (r == 0) r = c.Compare(_0, o._0); if (r == 0) r = c.Compare(_1, o._1); if (r == 0) r = c.Compare(_2, o._2); if (r == 0) r = c.Compare(_3, o._3); if (r == 0) r = c.Compare(_4, o._4); if (r == 0) r = c.Compare(_5, o._5); if (r == 0) r = c.Compare(_6, o._6); return r; }
        int ITuple.Size { get { return 7; } }
        string ITuple.Rest(StringBuilder b) { b.Append(_0).Append(", ").Append(_1).Append(", ").Append(_2).Append(", ").Append(_3).Append(", ").Append(_4).Append(", ").Append(_5).Append(", ").Append(_6); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable, StructLayout(LayoutKind.Auto)] public struct ValueTuple<T1, T2, T3, T4, T5, T6, T7> : IEquatable<ValueTuple<T1, T2, T3, T4, T5, T6, T7>>, IStructuralEquatable, IStructuralComparable, IComparable, IComparable<ValueTuple<T1, T2, T3, T4, T5, T6, T7>>, ITuple {
        public T1 Item1; public T2 Item2; public T3 Item3; public T4 Item4; public T5 Item5; public T6 Item6; public T7 Item7;
        public ValueTuple(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5, T6 item6, T7 item7) { Item1 = item1; Item2 = item2; Item3 = item3; Item4 = item4; Item5 = item5; Item6 = item6; Item7 = item7; }
        public override bool Equals(object obj) { return obj is ValueTuple<T1, T2, T3, T4, T5, T6, T7> && Equals((ValueTuple<T1, T2, T3, T4, T5, T6, T7>)obj); }
        public bool Equals(ValueTuple<T1, T2, T3, T4, T5, T6, T7> o) { return EqualityComparer<T1>.Default.Equals(Item1, o.Item1) && EqualityComparer<T2>.Default.Equals(Item2, o.Item2) && EqualityComparer<T3>.Default.Equals(Item3, o.Item3) && EqualityComparer<T4>.Default.Equals(Item4, o.Item4) && EqualityComparer<T5>.Default.Equals(Item5, o.Item5) && EqualityComparer<T6>.Default.Equals(Item6, o.Item6) && EqualityComparer<T7>.Default.Equals(Item7, o.Item7); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { if (!(other is ValueTuple<T1, T2, T3, T4, T5, T6, T7>)) return false; ValueTuple<T1, T2, T3, T4, T5, T6, T7> o = (ValueTuple<T1, T2, T3, T4, T5, T6, T7>)other; return c.Equals(Item1, o.Item1) && c.Equals(Item2, o.Item2) && c.Equals(Item3, o.Item3) && c.Equals(Item4, o.Item4) && c.Equals(Item5, o.Item5) && c.Equals(Item6, o.Item6) && c.Equals(Item7, o.Item7); }
        public override int GetHashCode() { return ValueTuple.Mix(EqualityComparer<T1>.Default.GetHashCode(Item1), EqualityComparer<T2>.Default.GetHashCode(Item2), EqualityComparer<T3>.Default.GetHashCode(Item3), EqualityComparer<T4>.Default.GetHashCode(Item4), EqualityComparer<T5>.Default.GetHashCode(Item5), EqualityComparer<T6>.Default.GetHashCode(Item6), EqualityComparer<T7>.Default.GetHashCode(Item7)); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return ValueTuple.Mix(c.GetHashCode(Item1), c.GetHashCode(Item2), c.GetHashCode(Item3), c.GetHashCode(Item4), c.GetHashCode(Item5), c.GetHashCode(Item6), c.GetHashCode(Item7)); }
        int IComparable.CompareTo(object other) { if (other == null) return 1; if (!(other is ValueTuple<T1, T2, T3, T4, T5, T6, T7>)) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); return CompareTo((ValueTuple<T1, T2, T3, T4, T5, T6, T7>)other); }
        public int CompareTo(ValueTuple<T1, T2, T3, T4, T5, T6, T7> o) { int r = 0; if (r == 0) r = Comparer<T1>.Default.Compare(Item1, o.Item1); if (r == 0) r = Comparer<T2>.Default.Compare(Item2, o.Item2); if (r == 0) r = Comparer<T3>.Default.Compare(Item3, o.Item3); if (r == 0) r = Comparer<T4>.Default.Compare(Item4, o.Item4); if (r == 0) r = Comparer<T5>.Default.Compare(Item5, o.Item5); if (r == 0) r = Comparer<T6>.Default.Compare(Item6, o.Item6); if (r == 0) r = Comparer<T7>.Default.Compare(Item7, o.Item7); return r; }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; ValueTuple<T1, T2, T3, T4, T5, T6, T7> o = (ValueTuple<T1, T2, T3, T4, T5, T6, T7>)other; int r = 0; if (r == 0) r = c.Compare(Item1, o.Item1); if (r == 0) r = c.Compare(Item2, o.Item2); if (r == 0) r = c.Compare(Item3, o.Item3); if (r == 0) r = c.Compare(Item4, o.Item4); if (r == 0) r = c.Compare(Item5, o.Item5); if (r == 0) r = c.Compare(Item6, o.Item6); if (r == 0) r = c.Compare(Item7, o.Item7); return r; }
        int ITuple.Size { get { return 7; } }
        string ITuple.Rest(StringBuilder b) { b.Append(Item1).Append(", ").Append(Item2).Append(", ").Append(Item3).Append(", ").Append(Item4).Append(", ").Append(Item5).Append(", ").Append(Item6).Append(", ").Append(Item7); return b.Append(")").ToString(); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable] public class Tuple<T1, T2, T3, T4, T5, T6, T7, TRest> : IStructuralEquatable, IStructuralComparable, IComparable, ITuple {
        T1 _0; T2 _1; T3 _2; T4 _3; T5 _4; T6 _5; T7 _6; TRest _7;
        public Tuple(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5, T6 item6, T7 item7, TRest rest) { _0 = item1; _1 = item2; _2 = item3; _3 = item4; _4 = item5; _5 = item6; _6 = item7; _7 = rest; }
        public T1 Item1 { get { return _0; } } public T2 Item2 { get { return _1; } } public T3 Item3 { get { return _2; } } public T4 Item4 { get { return _3; } } public T5 Item5 { get { return _4; } } public T6 Item6 { get { return _5; } } public T7 Item7 { get { return _6; } } public TRest Rest { get { return _7; } }
        public override bool Equals(object obj) { return ((IStructuralEquatable)this).Equals(obj, EqualityComparer<object>.Default); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { Tuple<T1, T2, T3, T4, T5, T6, T7, TRest> o = other as Tuple<T1, T2, T3, T4, T5, T6, T7, TRest>; return o != null && c.Equals(_0, o._0) && c.Equals(_1, o._1) && c.Equals(_2, o._2) && c.Equals(_3, o._3) && c.Equals(_4, o._4) && c.Equals(_5, o._5) && c.Equals(_6, o._6) && c.Equals(_7, o._7); }
        public override int GetHashCode() { return ((IStructuralEquatable)this).GetHashCode(EqualityComparer<object>.Default); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return Tuple.Mix(c.GetHashCode(_0), c.GetHashCode(_1), c.GetHashCode(_2), c.GetHashCode(_3), c.GetHashCode(_4), c.GetHashCode(_5), c.GetHashCode(_6), c.GetHashCode(_7)); }
        int IComparable.CompareTo(object obj) { return ((IStructuralComparable)this).CompareTo(obj, Comparer<object>.Default); }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; Tuple<T1, T2, T3, T4, T5, T6, T7, TRest> o = other as Tuple<T1, T2, T3, T4, T5, T6, T7, TRest>; if (o == null) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); int r = 0; if (r == 0) r = c.Compare(_0, o._0); if (r == 0) r = c.Compare(_1, o._1); if (r == 0) r = c.Compare(_2, o._2); if (r == 0) r = c.Compare(_3, o._3); if (r == 0) r = c.Compare(_4, o._4); if (r == 0) r = c.Compare(_5, o._5); if (r == 0) r = c.Compare(_6, o._6); if (r == 0) r = c.Compare(_7, o._7); return r; }
        int ITuple.Size { get { return 7 + ((ITuple)_7).Size; } }
        string ITuple.Rest(StringBuilder b) { b.Append(_0).Append(", ").Append(_1).Append(", ").Append(_2).Append(", ").Append(_3).Append(", ").Append(_4).Append(", ").Append(_5).Append(", ").Append(_6); b.Append(", "); return ((ITuple)_7).Rest(b); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    [Serializable, StructLayout(LayoutKind.Auto)] public struct ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest> : IEquatable<ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest>>, IStructuralEquatable, IStructuralComparable, IComparable, IComparable<ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest>>, ITuple where TRest : struct {
        public T1 Item1; public T2 Item2; public T3 Item3; public T4 Item4; public T5 Item5; public T6 Item6; public T7 Item7; public TRest Rest;
        public ValueTuple(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5, T6 item6, T7 item7, TRest rest) { Item1 = item1; Item2 = item2; Item3 = item3; Item4 = item4; Item5 = item5; Item6 = item6; Item7 = item7; Rest = rest; }
        public override bool Equals(object obj) { return obj is ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest> && Equals((ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest>)obj); }
        public bool Equals(ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest> o) { return EqualityComparer<T1>.Default.Equals(Item1, o.Item1) && EqualityComparer<T2>.Default.Equals(Item2, o.Item2) && EqualityComparer<T3>.Default.Equals(Item3, o.Item3) && EqualityComparer<T4>.Default.Equals(Item4, o.Item4) && EqualityComparer<T5>.Default.Equals(Item5, o.Item5) && EqualityComparer<T6>.Default.Equals(Item6, o.Item6) && EqualityComparer<T7>.Default.Equals(Item7, o.Item7) && EqualityComparer<TRest>.Default.Equals(Rest, o.Rest); }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer c) { if (!(other is ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest>)) return false; ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest> o = (ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest>)other; return c.Equals(Item1, o.Item1) && c.Equals(Item2, o.Item2) && c.Equals(Item3, o.Item3) && c.Equals(Item4, o.Item4) && c.Equals(Item5, o.Item5) && c.Equals(Item6, o.Item6) && c.Equals(Item7, o.Item7) && c.Equals(Rest, o.Rest); }
        public override int GetHashCode() { return ValueTuple.Mix(EqualityComparer<T1>.Default.GetHashCode(Item1), EqualityComparer<T2>.Default.GetHashCode(Item2), EqualityComparer<T3>.Default.GetHashCode(Item3), EqualityComparer<T4>.Default.GetHashCode(Item4), EqualityComparer<T5>.Default.GetHashCode(Item5), EqualityComparer<T6>.Default.GetHashCode(Item6), EqualityComparer<T7>.Default.GetHashCode(Item7), EqualityComparer<TRest>.Default.GetHashCode(Rest)); }
        int IStructuralEquatable.GetHashCode(IEqualityComparer c) { return ValueTuple.Mix(c.GetHashCode(Item1), c.GetHashCode(Item2), c.GetHashCode(Item3), c.GetHashCode(Item4), c.GetHashCode(Item5), c.GetHashCode(Item6), c.GetHashCode(Item7), c.GetHashCode(Rest)); }
        int IComparable.CompareTo(object other) { if (other == null) return 1; if (!(other is ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest>)) throw new ArgumentException("Argument must be of type " + GetType() + ".", "other"); return CompareTo((ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest>)other); }
        public int CompareTo(ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest> o) { int r = 0; if (r == 0) r = Comparer<T1>.Default.Compare(Item1, o.Item1); if (r == 0) r = Comparer<T2>.Default.Compare(Item2, o.Item2); if (r == 0) r = Comparer<T3>.Default.Compare(Item3, o.Item3); if (r == 0) r = Comparer<T4>.Default.Compare(Item4, o.Item4); if (r == 0) r = Comparer<T5>.Default.Compare(Item5, o.Item5); if (r == 0) r = Comparer<T6>.Default.Compare(Item6, o.Item6); if (r == 0) r = Comparer<T7>.Default.Compare(Item7, o.Item7); if (r == 0) r = Comparer<TRest>.Default.Compare(Rest, o.Rest); return r; }
        int IStructuralComparable.CompareTo(object other, IComparer c) { if (other == null) return 1; ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest> o = (ValueTuple<T1, T2, T3, T4, T5, T6, T7, TRest>)other; int r = 0; if (r == 0) r = c.Compare(Item1, o.Item1); if (r == 0) r = c.Compare(Item2, o.Item2); if (r == 0) r = c.Compare(Item3, o.Item3); if (r == 0) r = c.Compare(Item4, o.Item4); if (r == 0) r = c.Compare(Item5, o.Item5); if (r == 0) r = c.Compare(Item6, o.Item6); if (r == 0) r = c.Compare(Item7, o.Item7); if (r == 0) r = c.Compare(Rest, o.Rest); return r; }
        int ITuple.Size { get { return 7 + ((ITuple)Rest).Size; } }
        string ITuple.Rest(StringBuilder b) { b.Append(Item1).Append(", ").Append(Item2).Append(", ").Append(Item3).Append(", ").Append(Item4).Append(", ").Append(Item5).Append(", ").Append(Item6).Append(", ").Append(Item7); b.Append(", "); return ((ITuple)Rest).Rest(b); }
        public override string ToString() { return ((ITuple)this).Rest(new StringBuilder("(")); }
    }
    public static class Tuple {
        internal static int Mix(params int[] h) { if (h.Length == 1) return h[0]; int n = h.Length; if (n > 2) { int k = n / 2 < 4 && n > 4 ? 4 : n == 3 ? 2 : n / 2 * 1; int[] a = new int[k], b = new int[n - k]; Array.Copy(h, a, k); Array.Copy(h, k, b, 0, n - k); h = new int[] { Mix(a), Mix(b) }; } return (h[0] << 5) + h[0] ^ h[1]; }
        public static Tuple<T1> Create<T1>(T1 item1) { return new Tuple<T1>(item1); }
        public static Tuple<T1, T2> Create<T1, T2>(T1 item1, T2 item2) { return new Tuple<T1, T2>(item1, item2); }
        public static Tuple<T1, T2, T3> Create<T1, T2, T3>(T1 item1, T2 item2, T3 item3) { return new Tuple<T1, T2, T3>(item1, item2, item3); }
        public static Tuple<T1, T2, T3, T4> Create<T1, T2, T3, T4>(T1 item1, T2 item2, T3 item3, T4 item4) { return new Tuple<T1, T2, T3, T4>(item1, item2, item3, item4); }
        public static Tuple<T1, T2, T3, T4, T5> Create<T1, T2, T3, T4, T5>(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5) { return new Tuple<T1, T2, T3, T4, T5>(item1, item2, item3, item4, item5); }
        public static Tuple<T1, T2, T3, T4, T5, T6> Create<T1, T2, T3, T4, T5, T6>(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5, T6 item6) { return new Tuple<T1, T2, T3, T4, T5, T6>(item1, item2, item3, item4, item5, item6); }
        public static Tuple<T1, T2, T3, T4, T5, T6, T7> Create<T1, T2, T3, T4, T5, T6, T7>(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5, T6 item6, T7 item7) { return new Tuple<T1, T2, T3, T4, T5, T6, T7>(item1, item2, item3, item4, item5, item6, item7); }
    }
    [Serializable] public struct ValueTuple : IEquatable<ValueTuple>, IComparable, IComparable<ValueTuple> {
        internal static int Mix(params int[] h) { int r = h[0]; for (int i = 1; i < h.Length; i++) r = (int)((uint)r << 5 | (uint)r >> 27) + r ^ h[i]; return r; }
        public override bool Equals(object o) { return o is ValueTuple; }
        public bool Equals(ValueTuple o) { return true; }
        int IComparable.CompareTo(object o) { return o == null ? 1 : 0; }
        public int CompareTo(ValueTuple o) { return 0; }
        public override int GetHashCode() { return 0; }
        public override string ToString() { return "()"; }
        public static ValueTuple Create() { return new ValueTuple(); }
        public static ValueTuple<T1> Create<T1>(T1 item1) { return new ValueTuple<T1>(item1); }
        public static ValueTuple<T1, T2> Create<T1, T2>(T1 item1, T2 item2) { return new ValueTuple<T1, T2>(item1, item2); }
        public static ValueTuple<T1, T2, T3> Create<T1, T2, T3>(T1 item1, T2 item2, T3 item3) { return new ValueTuple<T1, T2, T3>(item1, item2, item3); }
        public static ValueTuple<T1, T2, T3, T4> Create<T1, T2, T3, T4>(T1 item1, T2 item2, T3 item3, T4 item4) { return new ValueTuple<T1, T2, T3, T4>(item1, item2, item3, item4); }
        public static ValueTuple<T1, T2, T3, T4, T5> Create<T1, T2, T3, T4, T5>(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5) { return new ValueTuple<T1, T2, T3, T4, T5>(item1, item2, item3, item4, item5); }
        public static ValueTuple<T1, T2, T3, T4, T5, T6> Create<T1, T2, T3, T4, T5, T6>(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5, T6 item6) { return new ValueTuple<T1, T2, T3, T4, T5, T6>(item1, item2, item3, item4, item5, item6); }
        public static ValueTuple<T1, T2, T3, T4, T5, T6, T7> Create<T1, T2, T3, T4, T5, T6, T7>(T1 item1, T2 item2, T3 item3, T4 item4, T5 item5, T6 item6, T7 item7) { return new ValueTuple<T1, T2, T3, T4, T5, T6, T7>(item1, item2, item3, item4, item5, item6, item7); }
    }
}
namespace System.Runtime.Remoting { public class ObjectHandle : MarshalByRefObject { object _o; public ObjectHandle(object o) { _o = o; } public object Unwrap() { return _o; } } }
namespace System.Security.Principal {
    public enum PrincipalPolicy { UnauthenticatedPrincipal, NoPrincipal, WindowsPrincipal }
    public interface IIdentity { string Name { get; } string AuthenticationType { get; } bool IsAuthenticated { get; } }
    public interface IPrincipal { IIdentity Identity { get; } bool IsInRole(string role); }
}
