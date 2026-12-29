// 스레드, 잠금, 기다리기. 멈춰 기다리는 일은 모두 가짜 PC의 kernel32가 한다. 그래서 차례 바꾸기도 되감기도 네이티브 프로그램과 같다.
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;

namespace System.Threading {
    static unsafe class Kernel {
        [DllImport("kernel32", SetLastError = true)] internal static extern IntPtr CreateThread(IntPtr sec, IntPtr stack, IntPtr start, IntPtr arg, int flags, out int id);
        [DllImport("kernel32")] internal static extern int ResumeThread(IntPtr h);
        [DllImport("kernel32")] internal static extern int SuspendThread(IntPtr h);
        [DllImport("kernel32")] internal static extern bool TerminateThread(IntPtr h, int code);
        [DllImport("kernel32")] internal static extern bool SetThreadPriority(IntPtr h, int p);
        [DllImport("kernel32")] internal static extern void Sleep(int ms);
        [DllImport("kernel32")] internal static extern int WaitForSingleObject(IntPtr h, int ms);
        [DllImport("kernel32", SetLastError = true)] internal static extern int WaitForMultipleObjects(int n, IntPtr* h, bool all, int ms);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern IntPtr CreateEventW(IntPtr sec, bool manual, bool on, string name);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern IntPtr OpenEventW(int access, bool inherit, string name);
        [DllImport("kernel32")] internal static extern bool SetEvent(IntPtr h);
        [DllImport("kernel32")] internal static extern bool ResetEvent(IntPtr h);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern IntPtr CreateMutexW(IntPtr sec, bool own, string name);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern IntPtr OpenMutexW(int access, bool inherit, string name);
        [DllImport("kernel32")] internal static extern bool ReleaseMutex(IntPtr h);
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern IntPtr CreateSemaphoreW(IntPtr sec, int n, int max, string name);
        [DllImport("kernel32")] internal static extern bool ReleaseSemaphore(IntPtr h, int n, out int old);
        internal static int Ms(TimeSpan t) { double m = t.TotalMilliseconds; if (m < -1 || m > int.MaxValue) throw new ArgumentOutOfRangeException("timeout", "Number must be either non-negative and less than or equal to Int32.MaxValue or -1."); return (int)m; }
        internal static int Ms(int t) { if (t < -1) throw new ArgumentOutOfRangeException("millisecondsTimeout", "Number must be either non-negative and less than or equal to Int32.MaxValue or -1."); return t; }
        /// 기다릴 시간이 얼마나 남았나. end는 언제까지
        internal static int Left(int ms, int end) { return ms == -1 ? -1 : Math.Max(0, end - Environment.TickCount); }
    }

    public static class Monitor {
        // 누가 쥐고 있고 누가 줄 서 있는지는 본체(core/src/il)가 물건의 주소로 적어 둔다. e는 줄 선 스레드를 깨울 이벤트다.
        [MethodImpl(MethodImplOptions.InternalCall)] static extern bool Take(object o);
        /// 쥐면 참. 못 쥐면 줄에 서고 거짓
        [MethodImpl(MethodImplOptions.InternalCall)] static extern bool Queue(object o, IntPtr e);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Unqueue(object o, IntPtr e);
        /// 놓는다. 깨울 이벤트가 있으면 그것을, 없으면 0을, 내 것이 아니면 -1을 돌려준다
        [MethodImpl(MethodImplOptions.InternalCall)] static extern IntPtr Drop(object o);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern bool Mine(object o);
        /// 겹쳐 쥔 것을 통째로 놓고 신호 줄에 선다. 몇 겹이었는지 돌려준다
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Rest(object o, IntPtr e, out IntPtr next);
        /// 신호 줄에 아직 있는가. leave면 빠진다
        [MethodImpl(MethodImplOptions.InternalCall)] static extern bool Resting(object o, IntPtr e, bool leave);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern IntPtr Signal(object o);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Deepen(object o, int depth);
        [ThreadStatic] static IntPtr _bell, _rest;
        static IntPtr Bell(ref IntPtr e) { if (e == IntPtr.Zero) e = Kernel.CreateEventW(IntPtr.Zero, false, false, null); return e; }

        public static void Enter(object obj) { if (!Take(obj)) Slow(obj, -1); }
        public static void Enter(object obj, ref bool lockTaken) { if (lockTaken) throw new ArgumentException("Argument must be initialized to false", "lockTaken"); Enter(obj); lockTaken = true; }
        public static bool TryEnter(object obj) { return Take(obj); }
        public static bool TryEnter(object obj, int millisecondsTimeout) { Kernel.Ms(millisecondsTimeout); return Take(obj) || millisecondsTimeout != 0 && Slow(obj, millisecondsTimeout); }
        public static bool TryEnter(object obj, TimeSpan timeout) { return TryEnter(obj, Kernel.Ms(timeout)); }
        public static void TryEnter(object obj, ref bool lockTaken) { lockTaken = TryEnter(obj); }
        public static void TryEnter(object obj, int millisecondsTimeout, ref bool lockTaken) { lockTaken = TryEnter(obj, millisecondsTimeout); }
        public static void TryEnter(object obj, TimeSpan timeout, ref bool lockTaken) { lockTaken = TryEnter(obj, timeout); }
        static bool Slow(object obj, int ms) {
            int end = Environment.TickCount + ms;
            IntPtr e = Bell(ref _bell);
            while (!Queue(obj, e))
                if (Kernel.WaitForSingleObject(e, Kernel.Left(ms, end)) != 0) { Unqueue(obj, e); return Take(obj); }
            return true;
        }
        static Exception NotMine() { return new SynchronizationLockException("Object synchronization method was called from an unsynchronized block of code."); }
        public static void Exit(object obj) { IntPtr e = Drop(obj); if (e == (IntPtr)(-1)) throw NotMine(); if (e != IntPtr.Zero) Kernel.SetEvent(e); }
        public static bool IsEntered(object obj) { return Mine(obj); }
        public static bool Wait(object obj) { return Wait(obj, -1); }
        public static bool Wait(object obj, TimeSpan timeout) { return Wait(obj, Kernel.Ms(timeout)); }
        public static bool Wait(object obj, int millisecondsTimeout, bool exitContext) { return Wait(obj, millisecondsTimeout); }
        public static bool Wait(object obj, int millisecondsTimeout) {
            int ms = Kernel.Ms(millisecondsTimeout), end = Environment.TickCount + ms;
            if (!Mine(obj)) throw NotMine();
            IntPtr e = Bell(ref _rest), next;
            int depth = Rest(obj, e, out next);
            if (next != IntPtr.Zero) Kernel.SetEvent(next);
            bool ok = true;
            // 신호는 줄에서 빼는 것으로 전한다. 지난번의 늦은 종소리에 깨도 줄에 있으면 다시 잔다
            while (Resting(obj, e, false)) if (Kernel.WaitForSingleObject(e, Kernel.Left(ms, end)) != 0) { ok = !Resting(obj, e, true); break; }
            Enter(obj);
            Deepen(obj, depth);
            return ok;
        }
        public static void Pulse(object obj) { if (!Mine(obj)) throw NotMine(); IntPtr e = Signal(obj); if (e != IntPtr.Zero) Kernel.SetEvent(e); }
        public static void PulseAll(object obj) { if (!Mine(obj)) throw NotMine(); for (IntPtr e; (e = Signal(obj)) != IntPtr.Zero;) Kernel.SetEvent(e); }
    }
    public static unsafe class Interlocked {
        // 본체는 명령 하나를 도중에 끊지 않으므로 이 부름 하나가 곧 나눌 수 없는 일이다
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Add32(int* p, int v);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern long Add64(long* p, long v);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Swap32(int* p, int v);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern long Swap64(long* p, long v);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Cas32(int* p, int v, int want);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern long Cas64(long* p, long v, long want);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern object SwapObj(ref object p, object v);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern object CasObj(ref object p, object v, object want);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern T SwapT<T>(ref T p, T v);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern T CasT<T>(ref T p, T v, T want);
        public static int Increment(ref int location) { fixed (int* p = &location) return Add32(p, 1); }
        public static long Increment(ref long location) { fixed (long* p = &location) return Add64(p, 1); }
        public static int Decrement(ref int location) { fixed (int* p = &location) return Add32(p, -1); }
        public static long Decrement(ref long location) { fixed (long* p = &location) return Add64(p, -1); }
        public static int Add(ref int location1, int value) { fixed (int* p = &location1) return Add32(p, value); }
        public static long Add(ref long location1, long value) { fixed (long* p = &location1) return Add64(p, value); }
        public static long Read(ref long location) { fixed (long* p = &location) return Add64(p, 0); }
        public static int Exchange(ref int location1, int value) { fixed (int* p = &location1) return Swap32(p, value); }
        public static long Exchange(ref long location1, long value) { fixed (long* p = &location1) return Swap64(p, value); }
        public static float Exchange(ref float location1, float value) { fixed (float* p = &location1) { int r = Swap32((int*)p, *(int*)&value); return *(float*)&r; } }
        public static double Exchange(ref double location1, double value) { fixed (double* p = &location1) { long r = Swap64((long*)p, *(long*)&value); return *(double*)&r; } }
        public static IntPtr Exchange(ref IntPtr location1, IntPtr value) { fixed (IntPtr* p = &location1) return sizeof(IntPtr) == 4 ? (IntPtr)Swap32((int*)p, (int)value) : (IntPtr)Swap64((long*)p, (long)value); }
        public static object Exchange(ref object location1, object value) { return SwapObj(ref location1, value); }
        public static T Exchange<T>(ref T location1, T value) where T : class { return SwapT(ref location1, value); }
        public static int CompareExchange(ref int location1, int value, int comparand) { fixed (int* p = &location1) return Cas32(p, value, comparand); }
        public static int CompareExchange(ref int location1, int value, int comparand, ref bool succeeded) { int r = CompareExchange(ref location1, value, comparand); succeeded = r == comparand; return r; }
        public static long CompareExchange(ref long location1, long value, long comparand) { fixed (long* p = &location1) return Cas64(p, value, comparand); }
        public static float CompareExchange(ref float location1, float value, float comparand) { fixed (float* p = &location1) { int r = Cas32((int*)p, *(int*)&value, *(int*)&comparand); return *(float*)&r; } }
        public static double CompareExchange(ref double location1, double value, double comparand) { fixed (double* p = &location1) { long r = Cas64((long*)p, *(long*)&value, *(long*)&comparand); return *(double*)&r; } }
        public static IntPtr CompareExchange(ref IntPtr location1, IntPtr value, IntPtr comparand) { fixed (IntPtr* p = &location1) return sizeof(IntPtr) == 4 ? (IntPtr)Cas32((int*)p, (int)value, (int)comparand) : (IntPtr)Cas64((long*)p, (long)value, (long)comparand); }
        public static object CompareExchange(ref object location1, object value, object comparand) { return CasObj(ref location1, value, comparand); }
        public static T CompareExchange<T>(ref T location1, T value, T comparand) where T : class { return CasT(ref location1, value, comparand); }
        public static void MemoryBarrier() { }
    }
    public static class Volatile {
        public static short Read(ref short location) { return location; }
        public static void Write(ref short location, short value) { location = value; }
        public static sbyte Read(ref sbyte location) { return location; }
        public static void Write(ref sbyte location, sbyte value) { location = value; }
        public static ushort Read(ref ushort location) { return location; }
        public static void Write(ref ushort location, ushort value) { location = value; }
        public static UIntPtr Read(ref UIntPtr location) { return location; }
        public static void Write(ref UIntPtr location, UIntPtr value) { location = value; }

        public static bool Read(ref bool location) { return location; }
        public static byte Read(ref byte location) { return location; }
        public static int Read(ref int location) { return location; }
        public static uint Read(ref uint location) { return location; }
        public static long Read(ref long location) { return location; }
        public static ulong Read(ref ulong location) { return location; }
        public static double Read(ref double location) { return location; }
        public static float Read(ref float location) { return location; }
        public static IntPtr Read(ref IntPtr location) { return location; }
        public static T Read<T>(ref T location) where T : class { return location; }
        public static void Write(ref bool location, bool value) { location = value; }
        public static void Write(ref byte location, byte value) { location = value; }
        public static void Write(ref int location, int value) { location = value; }
        public static void Write(ref uint location, uint value) { location = value; }
        public static void Write(ref long location, long value) { location = value; }
        public static void Write(ref ulong location, ulong value) { location = value; }
        public static void Write(ref double location, double value) { location = value; }
        public static void Write(ref float location, float value) { location = value; }
        public static void Write(ref IntPtr location, IntPtr value) { location = value; }
        public static void Write<T>(ref T location, T value) where T : class { location = value; }
    }

    public delegate void ThreadStart();
    public delegate void ParameterizedThreadStart(object obj);
    public delegate void WaitCallback(object state);
    public delegate void WaitOrTimerCallback(object state, bool timedOut);
    public delegate void TimerCallback(object state);
    public delegate void SendOrPostCallback(object state);
    public delegate void ContextCallback(object state);
    public enum ApartmentState { STA, MTA, Unknown }
    public enum ThreadPriority { Lowest, BelowNormal, Normal, AboveNormal, Highest }
    [Flags] public enum ThreadState { Running = 0, StopRequested = 1, SuspendRequested = 2, Background = 4, Unstarted = 8, Stopped = 16, WaitSleepJoin = 32, Suspended = 64, AbortRequested = 128, Aborted = 256 }
    [Serializable] public sealed class ThreadAbortException : SystemException { internal ThreadAbortException(object state) : base("Thread was being aborted.") { ExceptionState = state; } public object ExceptionState { get; private set; } }
    [Serializable] public sealed class ThreadStartException : SystemException { internal ThreadStartException() : base("Thread failed to start.") { } }
    [Serializable] public class AbandonedMutexException : SystemException { public AbandonedMutexException() : base("The wait completed due to an abandoned mutex.") { } public AbandonedMutexException(string message) : base(message) { } }
    public static class Timeout { public const int Infinite = -1; public static readonly TimeSpan InfiniteTimeSpan = new TimeSpan(0, 0, 0, 0, -1); }
    public sealed class LocalDataStoreSlot { internal ThreadLocal<object> v = new ThreadLocal<object>(); internal string name; }
    public sealed class Thread : Runtime.ConstrainedExecution.CriticalFinalizerObject {
        public static byte VolatileRead(ref byte address) { return address; }
        public static void VolatileWrite(ref byte address, byte value) { address = value; }
        public static double VolatileRead(ref double address) { return address; }
        public static void VolatileWrite(ref double address, double value) { address = value; }
        public static short VolatileRead(ref short address) { return address; }
        public static void VolatileWrite(ref short address, short value) { address = value; }
        public static long VolatileRead(ref long address) { return address; }
        public static void VolatileWrite(ref long address, long value) { address = value; }
        public static IntPtr VolatileRead(ref IntPtr address) { return address; }
        public static void VolatileWrite(ref IntPtr address, IntPtr value) { address = value; }
        public static sbyte VolatileRead(ref sbyte address) { return address; }
        public static void VolatileWrite(ref sbyte address, sbyte value) { address = value; }
        public static float VolatileRead(ref float address) { return address; }
        public static void VolatileWrite(ref float address, float value) { address = value; }
        public static ushort VolatileRead(ref ushort address) { return address; }
        public static void VolatileWrite(ref ushort address, ushort value) { address = value; }
        public static uint VolatileRead(ref uint address) { return address; }
        public static void VolatileWrite(ref uint address, uint value) { address = value; }
        public static ulong VolatileRead(ref ulong address) { return address; }
        public static void VolatileWrite(ref ulong address, ulong value) { address = value; }
        public static UIntPtr VolatileRead(ref UIntPtr address) { return address; }
        public static void VolatileWrite(ref UIntPtr address, UIntPtr value) { address = value; }

        delegate int Entry(IntPtr arg);
        [ThreadStatic] static Thread _now;
        static int _ids; static readonly List<Thread> _front = new List<Thread>();
        Delegate _go; Entry _entry; object _arg; IntPtr _h; int _id, _stack, _native; string _name; bool _back, _started, _done, _pool; ThreadPriority _pri = ThreadPriority.Normal; ApartmentState _apt = ApartmentState.Unknown;
        CultureInfo _cul, _ui;
        Thread() { _id = Interlocked.Increment(ref _ids); }
        public Thread(ThreadStart start) : this(start, 0) { }
        public Thread(ParameterizedThreadStart start) : this(start, 0) { }
        public Thread(ThreadStart start, int maxStackSize) : this() { if (start == null) throw new ArgumentNullException("start"); _go = start; _stack = maxStackSize; }
        public Thread(ParameterizedThreadStart start, int maxStackSize) : this() { if (start == null) throw new ArgumentNullException("start"); _go = start; _stack = maxStackSize; }
        public static Thread CurrentThread { get { if (_now == null) { Thread t = new Thread(); t._started = true; t._native = GetCurrentThreadId(); _now = t; } return _now; } }
        [DllImport("kernel32")] static extern int GetCurrentThreadId();
        public int ManagedThreadId { get { return _id; } }
        internal static Thread Pool(ThreadStart s) { Thread t = new Thread(s); t._back = t._pool = true; return t; }
        public void Start() { Start(null); }
        public void Start(object parameter) {
            if (_started) throw new ThreadStateException("Thread is running or terminated; it cannot restart.");
            if (parameter != null && _go is ThreadStart) throw new InvalidOperationException("The thread was created with a ThreadStart delegate that does not accept a parameter.");
            _started = true;
            _arg = parameter;
            if (_cul == null && _now != null) _cul = _now._cul;
            _entry = Run;
            // 앞쪽 스레드가 모두 끝나야 프로그램이 끝난다. 그 목록이 물건을 살려 두는 노릇도 한다
            lock (_front) _front.Add(this);
            _h = Kernel.CreateThread(IntPtr.Zero, (IntPtr)_stack, Marshal.GetFunctionPointerForDelegate(_entry), IntPtr.Zero, 4, out _native);
            if (_h == IntPtr.Zero) { lock (_front) _front.Remove(this); throw new OutOfMemoryException(); }
            if (_pri != ThreadPriority.Normal) Kernel.SetThreadPriority(_h, (int)_pri - 2);
            Kernel.ResumeThread(_h);
        }
        int Run(IntPtr arg) {
            _now = this;
            try { ThreadStart s = _go as ThreadStart; if (s != null) s(); else ((ParameterizedThreadStart)_go)(_arg); }
            catch (ThreadAbortException) { }
            catch (Exception e) { Zh.Rt.Unhandled(e); }
            _done = true;
            lock (_front) _front.Remove(this);
            return 0;
        }
        internal static void JoinAll() { for (;;) { Thread t = null; lock (_front) foreach (Thread x in _front) if (!x._back) { t = x; break; } if (t == null) return; t.Join(); lock (_front) _front.Remove(t); } }
        public void Join() { Join(-1); }
        public bool Join(TimeSpan timeout) { return Join(Kernel.Ms(timeout)); }
        public bool Join(int millisecondsTimeout) { if (!_started) throw new ThreadStateException("Thread has not been started."); return _h == IntPtr.Zero ? _done : Kernel.WaitForSingleObject(_h, Kernel.Ms(millisecondsTimeout)) == 0; }
        public bool IsAlive { get { return _started && !_done; } }
        public bool IsBackground { get { return _back; } set { if (_done) throw new ThreadStateException("Thread is dead; state cannot be accessed."); _back = value; } }
        public bool IsThreadPoolThread { get { return _pool; } }
        public ThreadState ThreadState { get { return _done ? ThreadState.Stopped : (_started ? ThreadState.Running : ThreadState.Unstarted) | (_back ? ThreadState.Background : 0); } }
        public string Name { get { return _name; } set { if (_name != null) throw new InvalidOperationException("This property has already been set and cannot be modified."); _name = value; } }
        public ThreadPriority Priority { get { return _pri; } set { _pri = value; if (_h != IntPtr.Zero) Kernel.SetThreadPriority(_h, (int)value - 2); } }
        public CultureInfo CurrentCulture { get { return _cul ?? CultureInfo.InstalledUICulture; } set { if (value == null) throw new ArgumentNullException("value"); _cul = value; } }
        public CultureInfo CurrentUICulture { get { return _ui ?? CultureInfo.InstalledUICulture; } set { if (value == null) throw new ArgumentNullException("value"); _ui = value; } }
        internal CultureInfo Chosen { get { return _cul; } }
        internal CultureInfo ChosenUI { get { return _ui; } }
        public ApartmentState ApartmentState { get { return _apt == ApartmentState.Unknown ? ApartmentState.MTA : _apt; } set { _apt = value; } }
        public ApartmentState GetApartmentState() { return ApartmentState; }
        public void SetApartmentState(ApartmentState state) { _apt = state; }
        public bool TrySetApartmentState(ApartmentState state) { _apt = state; return true; }
        public Runtime.CompilerServices.StrongBox<int> Unused { get { return null; } }
        public static Security.Principal.IPrincipal CurrentPrincipal { get; set; }
        public ExecutionContext ExecutionContext { get { return ExecutionContext.Capture(); } }
        public static void Sleep(int millisecondsTimeout) { Kernel.Sleep(Kernel.Ms(millisecondsTimeout)); }
        public static void Sleep(TimeSpan timeout) { Kernel.Sleep(Kernel.Ms(timeout)); }
        public static bool Yield() { Kernel.Sleep(0); return true; }
        public static void SpinWait(int iterations) { if (iterations > 0) Kernel.Sleep(0); }
        public void Abort() { Abort(null); }
        public void Abort(object stateInfo) {
            if ((object)_now == this) throw new ThreadAbortException(stateInfo);
            if (_done || !_started) return;
            _done = true;
            Kernel.TerminateThread(_h, 0);
            lock (_front) _front.Remove(this);
        }
        public static void ResetAbort() { }
        public void Interrupt() { }
        public void Suspend() { Kernel.SuspendThread(_h); }
        public void Resume() { Kernel.ResumeThread(_h); }
        public void DisableComObjectEagerCleanup() { }
        public static void BeginCriticalRegion() { }
        public static void EndCriticalRegion() { }
        public static void BeginThreadAffinity() { }
        public static void EndThreadAffinity() { }
        public static void MemoryBarrier() { }
        public static int VolatileRead(ref int address) { return address; }
        public static object VolatileRead(ref object address) { return address; }
        public static void VolatileWrite(ref int address, int value) { address = value; }
        public static void VolatileWrite(ref object address, object value) { address = value; }
        public static AppDomain GetDomain() { return AppDomain.CurrentDomain; }
        public static int GetDomainID() { return 1; }
        static readonly Dictionary<string, LocalDataStoreSlot> _slots = new Dictionary<string, LocalDataStoreSlot>();
        public static LocalDataStoreSlot AllocateDataSlot() { return new LocalDataStoreSlot(); }
        public static LocalDataStoreSlot AllocateNamedDataSlot(string name) { lock (_slots) { LocalDataStoreSlot s = new LocalDataStoreSlot(); s.name = name; _slots.Add(name, s); return s; } }
        public static LocalDataStoreSlot GetNamedDataSlot(string name) { lock (_slots) { LocalDataStoreSlot s; return _slots.TryGetValue(name, out s) ? s : AllocateNamedDataSlot(name); } }
        public static void FreeNamedDataSlot(string name) { lock (_slots) _slots.Remove(name); }
        public static object GetData(LocalDataStoreSlot slot) { return slot.v.Value; }
        public static void SetData(LocalDataStoreSlot slot, object data) { slot.v.Value = data; }
        public override int GetHashCode() { return _id; }
    }
    public class ThreadLocal<T> : IDisposable {
        static int _n; readonly int _i = Interlocked.Increment(ref _n); readonly Func<T> _f; bool _all; List<StrongBox<T>> _list = new List<StrongBox<T>>();
        [ThreadStatic] static Dictionary<int, StrongBox<T>> _d;
        public ThreadLocal() { }
        public ThreadLocal(bool trackAllValues) { _all = trackAllValues; }
        public ThreadLocal(Func<T> valueFactory) : this(valueFactory, false) { }
        public ThreadLocal(Func<T> valueFactory, bool trackAllValues) { if (valueFactory == null) throw new ArgumentNullException("valueFactory"); _f = valueFactory; _all = trackAllValues; }
        StrongBox<T> Box(bool make) { if (_d == null) _d = new Dictionary<int, StrongBox<T>>(); StrongBox<T> b; if (!_d.TryGetValue(_i, out b) && make) { b = new StrongBox<T>(); _d[_i] = b; if (_all) lock (_list) _list.Add(b); } return b; }
        public bool IsValueCreated { get { return Box(false) != null; } }
        public T Value { get { StrongBox<T> b = Box(false); if (b == null) { T v = _f == null ? default(T) : _f(); b = Box(true); b.Value = v; } return b.Value; } set { Box(true).Value = value; } }
        public IList<T> Values { get { if (!_all) throw new InvalidOperationException("The ThreadLocal object is not tracking values. To use the Values property, use a ThreadLocal constructor that accepts the trackAllValues parameter and set the parameter to true."); lock (_list) return _list.ConvertAll(b => b.Value); } }
        public void Dispose() { if (_d != null) _d.Remove(_i); }
        public override string ToString() { return Value.ToString(); }
    }
    public sealed class AsyncLocal<T> { public T Value { get { object v; ExecutionContext c = ExecutionContext.Now; return c != null && c._v.TryGetValue(this, out v) ? (T)v : default(T); } set { Dictionary<object, object> d = ExecutionContext.Now == null ? new Dictionary<object, object>() : new Dictionary<object, object>(ExecutionContext.Now._v); d[this] = value; ExecutionContext.Now = new ExecutionContext(d); } } }
    public sealed class ExecutionContext : IDisposable {
        [ThreadStatic] internal static ExecutionContext Now;
        internal Dictionary<object, object> _v;
        internal ExecutionContext(Dictionary<object, object> v) { _v = v; }
        public static ExecutionContext Capture() { return Now; }
        public static void Run(ExecutionContext executionContext, ContextCallback callback, object state) { ExecutionContext old = Now; Now = executionContext; try { callback(state); } finally { Now = old; } }
        public ExecutionContext CreateCopy() { return this; }
        public static bool IsFlowSuppressed() { return false; }
        public static AsyncFlowControl SuppressFlow() { return default(AsyncFlowControl); }
        public static void RestoreFlow() { }
        public void Dispose() { }
    }
    public struct AsyncFlowControl : IDisposable {
        public bool Equals(AsyncFlowControl obj) { return true; }
        public override bool Equals(object obj) { return obj is AsyncFlowControl; }
        public override int GetHashCode() { return 0; }
        public static bool operator ==(AsyncFlowControl a, AsyncFlowControl b) { return true; }
        public static bool operator !=(AsyncFlowControl a, AsyncFlowControl b) { return false; }
 public void Undo() { } public void Dispose() { } }
    public class SynchronizationContext {
        [ThreadStatic] static SynchronizationContext _c;
        public static SynchronizationContext Current { get { return _c; } }
        public static void SetSynchronizationContext(SynchronizationContext syncContext) { _c = syncContext; }
        public virtual void Send(SendOrPostCallback d, object state) { d(state); }
        public virtual void Post(SendOrPostCallback d, object state) { ThreadPool.QueueUserWorkItem(new WaitCallback(d), state); }
        public virtual void OperationStarted() { }
        public virtual void OperationCompleted() { }
        public virtual SynchronizationContext CreateCopy() { return new SynchronizationContext(); }
    }

    public abstract unsafe class WaitHandle : MarshalByRefObject, IDisposable {
        public const int WaitTimeout = 258;
        protected static readonly IntPtr InvalidHandle = (IntPtr)(-1);
        SafeWaitHandle _h;
        internal void Set_(IntPtr h) { if (h == IntPtr.Zero) throw new IO.IOException(IO.Native.Message(Marshal.GetLastWin32Error())); _h = new SafeWaitHandle(h, true); }
        public virtual IntPtr Handle { get { return _h == null ? InvalidHandle : _h.DangerousGetHandle(); } set { _h = new SafeWaitHandle(value, true); } }
        public SafeWaitHandle SafeWaitHandle { get { return _h; } set { _h = value; } }
        internal IntPtr H { get { if (_h == null || _h.IsClosed) throw new ObjectDisposedException(null, "Safe handle has been closed"); return _h.DangerousGetHandle(); } }
        static int Check(int r) { if (r >= 0x80 && r < 0xc0) throw new AbandonedMutexException(); return r; }
        public virtual bool WaitOne() { return WaitOne(-1); }
        public virtual bool WaitOne(TimeSpan timeout) { return WaitOne(Kernel.Ms(timeout)); }
        public virtual bool WaitOne(int millisecondsTimeout) { return Check(Kernel.WaitForSingleObject(H, Kernel.Ms(millisecondsTimeout))) == 0; }
        public virtual bool WaitOne(int millisecondsTimeout, bool exitContext) { return WaitOne(millisecondsTimeout); }
        public virtual bool WaitOne(TimeSpan timeout, bool exitContext) { return WaitOne(timeout); }
        static int Many(WaitHandle[] w, bool all, int ms) {
            if (w == null) throw new ArgumentNullException("waitHandles");
            if (w.Length == 0) throw new ArgumentException("Waithandle array may not be empty.");
            if (w.Length > 64) throw new NotSupportedException("The number of WaitHandles must be less than or equal to 64.");
            IntPtr* h = stackalloc IntPtr[w.Length];
            for (int i = 0; i < w.Length; i++) h[i] = w[i].H;
            return Check(Kernel.WaitForMultipleObjects(w.Length, h, all, Kernel.Ms(ms)));
        }
        public static bool SignalAndWait(WaitHandle toSignal, WaitHandle toWaitOn) { return SignalAndWait(toSignal, toWaitOn, -1, false); }
        public static bool SignalAndWait(WaitHandle toSignal, WaitHandle toWaitOn, TimeSpan timeout, bool exitContext) { return SignalAndWait(toSignal, toWaitOn, Kernel.Ms(timeout), exitContext); }
        public static bool SignalAndWait(WaitHandle toSignal, WaitHandle toWaitOn, int millisecondsTimeout, bool exitContext) {
            if (toSignal == null || toWaitOn == null) throw new ArgumentNullException(toSignal == null ? "toSignal" : "toWaitOn");
            if (toSignal is EventWaitHandle) ((EventWaitHandle)toSignal).Set(); else if (toSignal is Mutex) ((Mutex)toSignal).ReleaseMutex(); else ((Semaphore)toSignal).Release();
            return toWaitOn.WaitOne(millisecondsTimeout);
        }
        public static bool WaitAll(WaitHandle[] waitHandles, int millisecondsTimeout, bool exitContext) { return WaitAll(waitHandles, millisecondsTimeout); }
        public static bool WaitAll(WaitHandle[] waitHandles, TimeSpan timeout, bool exitContext) { return WaitAll(waitHandles, timeout); }
        public static int WaitAny(WaitHandle[] waitHandles, TimeSpan timeout, bool exitContext) { return WaitAny(waitHandles, timeout); }
        public static bool WaitAll(WaitHandle[] waitHandles) { return WaitAll(waitHandles, -1); }
        public static bool WaitAll(WaitHandle[] waitHandles, int millisecondsTimeout) { return Many(waitHandles, true, millisecondsTimeout) != WaitTimeout; }
        public static bool WaitAll(WaitHandle[] waitHandles, TimeSpan timeout) { return WaitAll(waitHandles, Kernel.Ms(timeout)); }
        public static int WaitAny(WaitHandle[] waitHandles) { return WaitAny(waitHandles, -1); }
        public static int WaitAny(WaitHandle[] waitHandles, int millisecondsTimeout) { return Many(waitHandles, false, millisecondsTimeout); }
        public static int WaitAny(WaitHandle[] waitHandles, int millisecondsTimeout, bool exitContext) { return WaitAny(waitHandles, millisecondsTimeout); }
        public static int WaitAny(WaitHandle[] waitHandles, TimeSpan timeout) { return WaitAny(waitHandles, Kernel.Ms(timeout)); }
        public virtual void Close() { Dispose(true); GC.SuppressFinalize(this); }
        public void Dispose() { Dispose(true); GC.SuppressFinalize(this); }
        protected virtual void Dispose(bool explicitDisposing) { if (_h != null) _h.Close(); }
    }
    public enum EventResetMode { AutoReset, ManualReset }
    public class EventWaitHandle : WaitHandle {
        internal EventWaitHandle(IntPtr h) { Set_(h); }
        public EventWaitHandle(bool initialState, EventResetMode mode) : this(initialState, mode, null) { }
        public EventWaitHandle(bool initialState, EventResetMode mode, string name) { Set_(Kernel.CreateEventW(IntPtr.Zero, mode == EventResetMode.ManualReset, initialState, name)); }
        public EventWaitHandle(bool initialState, EventResetMode mode, string name, out bool createdNew) { Marshal.SetLast(0); Set_(Kernel.CreateEventW(IntPtr.Zero, mode == EventResetMode.ManualReset, initialState, name)); createdNew = Marshal.GetLastWin32Error() != 183; }
        public static EventWaitHandle OpenExisting(string name) { EventWaitHandle e; if (!TryOpenExisting(name, out e)) throw new WaitHandleCannotBeOpenedException(); return e; }
        public static bool TryOpenExisting(string name, out EventWaitHandle result) { IntPtr h = Kernel.OpenEventW(0x1f0003, false, name); result = h == IntPtr.Zero ? null : new EventWaitHandle(h); return result != null; }
        public bool Set() { return Kernel.SetEvent(H); }
        public bool Reset() { return Kernel.ResetEvent(H); }
    }
    public sealed class AutoResetEvent : EventWaitHandle { public AutoResetEvent(bool initialState) : base(initialState, EventResetMode.AutoReset) { } }
    public sealed class ManualResetEvent : EventWaitHandle { public ManualResetEvent(bool initialState) : base(initialState, EventResetMode.ManualReset) { } }
    public sealed class Mutex : WaitHandle {
        Mutex(IntPtr h) { Set_(h); }
        public Mutex() : this(false, null) { }
        public Mutex(bool initiallyOwned) : this(initiallyOwned, null) { }
        public Mutex(bool initiallyOwned, string name) { Set_(Kernel.CreateMutexW(IntPtr.Zero, initiallyOwned, name)); }
        public Mutex(bool initiallyOwned, string name, out bool createdNew) { Marshal.SetLast(0); Set_(Kernel.CreateMutexW(IntPtr.Zero, initiallyOwned, name)); createdNew = Marshal.GetLastWin32Error() != 183; }
        public static Mutex OpenExisting(string name) { Mutex m; if (!TryOpenExisting(name, out m)) throw new WaitHandleCannotBeOpenedException(); return m; }
        public static bool TryOpenExisting(string name, out Mutex result) { IntPtr h = Kernel.OpenMutexW(0x1f0001, false, name); result = h == IntPtr.Zero ? null : new Mutex(h); return result != null; }
        public void ReleaseMutex() { if (!Kernel.ReleaseMutex(H)) throw new ApplicationException("Object synchronization method was called from an unsynchronized block of code."); }
    }
    public sealed class Semaphore : WaitHandle {
        public Semaphore(int initialCount, int maximumCount) : this(initialCount, maximumCount, null) { }
        public Semaphore(int initialCount, int maximumCount, string name) { if (initialCount < 0) throw new ArgumentOutOfRangeException("initialCount", "Non-negative number required."); if (maximumCount < 1) throw new ArgumentOutOfRangeException("maximumCount", "Positive number required."); if (initialCount > maximumCount) throw new ArgumentException("The initial count for the semaphore must be greater than or equal to zero and less than the maximum count."); Set_(Kernel.CreateSemaphoreW(IntPtr.Zero, initialCount, maximumCount, name)); }
        public int Release() { return Release(1); }
        public int Release(int releaseCount) { if (releaseCount < 1) throw new ArgumentOutOfRangeException("releaseCount", "Non-negative number required."); int old; if (!Kernel.ReleaseSemaphore(H, releaseCount, out old)) throw new SemaphoreFullException(); return old; }
    }

    // ---- 한 프로그램 안에서만 쓰는 가벼운 것들. 모두 Monitor 위에 있다 ----
    public class ManualResetEventSlim : IDisposable {
        bool _on; ManualResetEvent _e; readonly object _l = new object();
        public ManualResetEventSlim() { }
        public ManualResetEventSlim(bool initialState) { _on = initialState; }
        public ManualResetEventSlim(bool initialState, int spinCount) { _on = initialState; }
        public bool IsSet { get { return _on; } }
        public int SpinCount { get { return 0; } }
        public WaitHandle WaitHandle { get { lock (_l) return _e ?? (_e = new ManualResetEvent(_on)); } }
        public void Set() { lock (_l) { _on = true; if (_e != null) _e.Set(); Monitor.PulseAll(_l); } }
        public void Reset() { lock (_l) { _on = false; if (_e != null) _e.Reset(); } }
        public void Wait() { Wait(-1, CancellationToken.None); }
        public void Wait(CancellationToken cancellationToken) { Wait(-1, cancellationToken); }
        public bool Wait(int millisecondsTimeout) { return Wait(millisecondsTimeout, CancellationToken.None); }
        public bool Wait(TimeSpan timeout) { return Wait(Kernel.Ms(timeout), CancellationToken.None); }
        public bool Wait(TimeSpan timeout, CancellationToken cancellationToken) { return Wait(Kernel.Ms(timeout), cancellationToken); }
        public bool Wait(int millisecondsTimeout, CancellationToken cancellationToken) { return Until(_l, () => _on, millisecondsTimeout, cancellationToken); }
        /// l을 쥐고 ok가 참이 될 때까지 기다린다
        internal static bool Until(object l, Func<bool> ok, int ms, CancellationToken c) {
            Kernel.Ms(ms);
            c.ThrowIfCancellationRequested();
            int end = Environment.TickCount + ms;
            CancellationTokenRegistration r = c.CanBeCanceled ? c.Register(() => { lock (l) Monitor.PulseAll(l); }) : default(CancellationTokenRegistration);
            try { lock (l) for (;;) { if (ok()) return true; c.ThrowIfCancellationRequested(); int left = Kernel.Left(ms, end); if (left == 0) return false; Monitor.Wait(l, left); } }
            finally { r.Dispose(); }
        }
        public void Dispose() { if (_e != null) _e.Close(); }
    }
    public class SemaphoreSlim : IDisposable {
        int _n, _max; readonly object _l = new object(); LinkedList<Tasks.TaskCompletionSource<bool>> _q = new LinkedList<Tasks.TaskCompletionSource<bool>>(); ManualResetEvent _e;
        public SemaphoreSlim(int initialCount) : this(initialCount, int.MaxValue) { }
        public SemaphoreSlim(int initialCount, int maxCount) { if (initialCount < 0 || initialCount > maxCount) throw new ArgumentOutOfRangeException("initialCount", "The initialCount argument must be non-negative and less than or equal to the maximumCount."); if (maxCount <= 0) throw new ArgumentOutOfRangeException("maxCount", "The maximumCount argument must be a positive number. If a maximum is not required, use the constructor without a maxCount parameter."); _n = initialCount; _max = maxCount; }
        public int CurrentCount { get { return _n; } }
        public WaitHandle AvailableWaitHandle { get { lock (_l) return _e ?? (_e = new ManualResetEvent(_n > 0)); } }
        bool Grab() { if (_n == 0) return false; if (--_n == 0 && _e != null) _e.Reset(); return true; }
        public void Wait() { Wait(-1, CancellationToken.None); }
        public void Wait(CancellationToken cancellationToken) { Wait(-1, cancellationToken); }
        public bool Wait(int millisecondsTimeout) { return Wait(millisecondsTimeout, CancellationToken.None); }
        public bool Wait(TimeSpan timeout) { return Wait(Kernel.Ms(timeout), CancellationToken.None); }
        public bool Wait(TimeSpan timeout, CancellationToken cancellationToken) { return Wait(Kernel.Ms(timeout), cancellationToken); }
        public bool Wait(int millisecondsTimeout, CancellationToken cancellationToken) { return ManualResetEventSlim.Until(_l, Grab, millisecondsTimeout, cancellationToken); }
        public Tasks.Task WaitAsync() { return WaitAsync(-1, CancellationToken.None); }
        public Tasks.Task WaitAsync(CancellationToken cancellationToken) { return WaitAsync(-1, cancellationToken); }
        public Tasks.Task<bool> WaitAsync(int millisecondsTimeout) { return WaitAsync(millisecondsTimeout, CancellationToken.None); }
        public Tasks.Task<bool> WaitAsync(TimeSpan timeout) { return WaitAsync(Kernel.Ms(timeout), CancellationToken.None); }
        public Tasks.Task<bool> WaitAsync(int millisecondsTimeout, CancellationToken cancellationToken) {
            lock (_l) {
                if (cancellationToken.IsCancellationRequested) return Tasks.Task.FromCanceled<bool>(cancellationToken);
                if (Grab()) return Tasks.Task.FromResult(true);
                if (millisecondsTimeout == 0) return Tasks.Task.FromResult(false);
                Tasks.TaskCompletionSource<bool> t = new Tasks.TaskCompletionSource<bool>();
                _q.AddLast(t);
                if (cancellationToken.CanBeCanceled) cancellationToken.Register(() => { bool mine; lock (_l) mine = _q.Remove(t); if (mine) t.TrySetCanceled(cancellationToken); });
                if (millisecondsTimeout > 0) { Timer z = null; z = new Timer(x => { bool mine; lock (_l) mine = _q.Remove(t); if (mine) t.TrySetResult(false); if (z != null) z.Dispose(); }, null, millisecondsTimeout, -1); }
                return t.Task;
            }
        }
        public int Release() { return Release(1); }
        public int Release(int releaseCount) {
            if (releaseCount < 1) throw new ArgumentOutOfRangeException("releaseCount", "The releaseCount argument must be greater than zero.");
            List<Tasks.TaskCompletionSource<bool>> go = new List<Tasks.TaskCompletionSource<bool>>();
            int old;
            lock (_l) {
                old = _n;
                if (_max - _n < releaseCount) throw new SemaphoreFullException();
                _n += releaseCount;
                Monitor.PulseAll(_l);
                while (_n > 0 && _q.Count > 0) { _n--; go.Add(_q.First.Value); _q.RemoveFirst(); }
                if (_e != null && _n > 0) _e.Set();
            }
            foreach (Tasks.TaskCompletionSource<bool> t in go) ThreadPool.QueueUserWorkItem(x => t.TrySetResult(true));
            return old;
        }
        public void Dispose() { if (_e != null) _e.Close(); }
    }
    public class CountdownEvent : IDisposable {
        int _n, _first; ManualResetEventSlim _e;
        public CountdownEvent(int initialCount) { if (initialCount < 0) throw new ArgumentOutOfRangeException("initialCount"); _n = _first = initialCount; _e = new ManualResetEventSlim(initialCount == 0); }
        public int CurrentCount { get { return _n; } }
        public int InitialCount { get { return _first; } }
        public bool IsSet { get { return _n <= 0; } }
        public WaitHandle WaitHandle { get { return _e.WaitHandle; } }
        public bool Signal() { return Signal(1); }
        public bool Signal(int signalCount) { lock (_e) { if (_n < signalCount) throw new InvalidOperationException("Invalid attempt made to decrement the event's count below zero."); _n -= signalCount; if (_n > 0) return false; } _e.Set(); return true; }
        public void AddCount() { AddCount(1); }
        public void AddCount(int signalCount) { if (!TryAddCount(signalCount)) throw new InvalidOperationException("The event is already signaled and cannot be incremented."); }
        public bool TryAddCount() { return TryAddCount(1); }
        public bool TryAddCount(int signalCount) { lock (_e) { if (_n <= 0) return false; _n += signalCount; return true; } }
        public void Reset() { Reset(_first); }
        public void Reset(int count) { lock (_e) { _n = _first = count; if (count == 0) _e.Set(); else _e.Reset(); } }
        public void Wait() { _e.Wait(); }
        public void Wait(CancellationToken cancellationToken) { _e.Wait(cancellationToken); }
        public bool Wait(int millisecondsTimeout) { return _e.Wait(millisecondsTimeout); }
        public bool Wait(TimeSpan timeout) { return _e.Wait(timeout); }
        public void Dispose() { _e.Dispose(); }
    }
    public class Barrier : IDisposable {
        int _n, _here; long _phase; Action<Barrier> _post; Exception _e; readonly object _l = new object();
        public Barrier(int participantCount) : this(participantCount, null) { }
        public Barrier(int participantCount, Action<Barrier> postPhaseAction) { _n = participantCount; _post = postPhaseAction; }
        public int ParticipantCount { get { return _n; } }
        public int ParticipantsRemaining { get { return _n - _here; } }
        public long CurrentPhaseNumber { get { return _phase; } }
        void Turn() { _e = null; if (_post != null) try { _post(this); } catch (Exception e) { _e = e; } _here = 0; _phase++; Monitor.PulseAll(_l); }
        public long AddParticipant() { return AddParticipants(1); }
        public long AddParticipants(int participantCount) { lock (_l) { _n += participantCount; return _phase; } }
        public void RemoveParticipant() { RemoveParticipants(1); }
        public void RemoveParticipants(int participantCount) { lock (_l) { _n -= participantCount; if (_n > 0 && _here == _n) Turn(); } }
        public void SignalAndWait() { SignalAndWait(-1); }
        public void SignalAndWait(CancellationToken cancellationToken) { SignalAndWait(-1); }
        public bool SignalAndWait(TimeSpan timeout) { return SignalAndWait(Kernel.Ms(timeout)); }
        public bool SignalAndWait(int millisecondsTimeout) { lock (_l) { long p = _phase; if (++_here == _n) Turn(); else while (_phase == p) if (!Monitor.Wait(_l, millisecondsTimeout)) { _here--; return false; } if (_e != null) throw new BarrierPostPhaseException(_e); return true; } }
        public void Dispose() { }
    }
    [Serializable] public class BarrierPostPhaseException : Exception { public BarrierPostPhaseException(Exception innerException) : base("The postPhaseAction failed with an exception.", innerException) { } }
    public enum LockRecursionPolicy { NoRecursion, SupportsRecursion }
    public class ReaderWriterLockSlim : IDisposable {
        readonly object _l = new object(); Dictionary<int, int> _r = new Dictionary<int, int>(); int _w, _wd, _u, _ud, _want; LockRecursionPolicy _p;
        public ReaderWriterLockSlim() { }
        public ReaderWriterLockSlim(LockRecursionPolicy recursionPolicy) { _p = recursionPolicy; }
        static int Me { get { return Thread.CurrentThread.ManagedThreadId; } }
        public LockRecursionPolicy RecursionPolicy { get { return _p; } }
        public bool IsReadLockHeld { get { lock (_l) return _r.ContainsKey(Me); } }
        public bool IsWriteLockHeld { get { return _w == Me; } }
        public bool IsUpgradeableReadLockHeld { get { return _u == Me; } }
        public int CurrentReadCount { get { return _r.Count; } }
        public int RecursiveReadCount { get { lock (_l) { int n; _r.TryGetValue(Me, out n); return n; } } }
        public int RecursiveWriteCount { get { return _w == Me ? _wd : 0; } }
        public int WaitingWriteCount { get { return _want; } }
        void Twice(bool held, string what) { if (held && _p == LockRecursionPolicy.NoRecursion) throw new LockRecursionException("Recursive " + what + " lock acquisitions not allowed in this mode."); }
        bool Until(Func<bool> f, int ms) { return ManualResetEventSlim.Until(_l, f, ms, CancellationToken.None); }
        public void EnterReadLock() { TryEnterReadLock(-1); }
        public bool TryEnterReadLock(TimeSpan timeout) { return TryEnterReadLock(Kernel.Ms(timeout)); }
        public bool TryEnterReadLock(int ms) { int me = Me; Twice(IsReadLockHeld, "read"); return Until(() => { int n; bool had = _r.TryGetValue(me, out n); if (_w != 0 && _w != me || _want > 0 && !had && _u != me && _w != me) return false; _r[me] = n + 1; return true; }, ms); }
        public void ExitReadLock() { lock (_l) { int n; if (!_r.TryGetValue(Me, out n)) throw new SynchronizationLockException("The read lock is being released without being held."); if (n == 1) _r.Remove(Me); else _r[Me] = n - 1; Monitor.PulseAll(_l); } }
        public void EnterWriteLock() { TryEnterWriteLock(-1); }
        public bool TryEnterWriteLock(TimeSpan timeout) { return TryEnterWriteLock(Kernel.Ms(timeout)); }
        public bool TryEnterWriteLock(int ms) {
            int me = Me;
            Twice(_w == me, "write");
            if (_w != me && _u != me && IsReadLockHeld) throw new LockRecursionException("Write lock may not be acquired with read lock held. This pattern is prone to deadlocks. Please ensure that read locks are released before taking a write lock. If an upgrade is necessary, use an upgrade lock in place of the read lock.");
            lock (_l) _want++;
            bool ok = Until(() => { if (_w != 0 && _w != me || _u != 0 && _u != me || _r.Count > (_r.ContainsKey(me) ? 1 : 0)) return false; _w = me; _wd++; return true; }, ms);
            lock (_l) { _want--; if (!ok) Monitor.PulseAll(_l); }
            return ok;
        }
        public void ExitWriteLock() { lock (_l) { if (_w != Me) throw new SynchronizationLockException("The write lock is being released without being held."); if (--_wd == 0) _w = 0; Monitor.PulseAll(_l); } }
        public void EnterUpgradeableReadLock() { TryEnterUpgradeableReadLock(-1); }
        public bool TryEnterUpgradeableReadLock(TimeSpan timeout) { return TryEnterUpgradeableReadLock(Kernel.Ms(timeout)); }
        public bool TryEnterUpgradeableReadLock(int ms) { int me = Me; Twice(_u == me, "upgradeable"); return Until(() => { if (_u != 0 && _u != me || _w != 0 && _w != me) return false; _u = me; _ud++; return true; }, ms); }
        public void ExitUpgradeableReadLock() { lock (_l) { if (_u != Me) throw new SynchronizationLockException("The upgradeable lock is being released without being held."); if (--_ud == 0) _u = 0; Monitor.PulseAll(_l); } }
        public void Dispose() { }
    }
    public struct LockCookie { internal int read, write; public override int GetHashCode() { return read * 31 + write; } public bool Equals(LockCookie o) { return o.read == read && o.write == write; } public override bool Equals(object o) { return o is LockCookie && Equals((LockCookie)o); } public static bool operator ==(LockCookie a, LockCookie b) { return a.Equals(b); } public static bool operator !=(LockCookie a, LockCookie b) { return !a.Equals(b); } }
    public sealed class ReaderWriterLock : MarshalByRefObject {
        // 스레드마다 읽기를 몇 번 쥐었나, 누가 쓰기를 몇 번 쥐었나
        readonly Dictionary<int, int> _r = new Dictionary<int, int>(); int _who, _deep, _seq = 1;
        static int Me { get { return Thread.CurrentThread.ManagedThreadId; } }
        static Exception Late() { return new ApplicationException("This operation returned because the timeout period expired. (Exception from HRESULT: 0x800705B4)"); }
        static Exception NotMine() { return new ApplicationException("Attempt to release mutex not owned by caller. (Exception from HRESULT: 0x80070120)"); }
        int Mine { get { int n; return _r.TryGetValue(Me, out n) ? n : 0; } }
        void Until(Func<bool> free, int ms) {
            int end = Environment.TickCount + ms;
            while (!free()) { int left = ms < 0 ? -1 : end - Environment.TickCount; if (ms >= 0 && left <= 0 || !Monitor.Wait(_r, left) && !free()) throw Late(); }
        }
        public void AcquireReaderLock(int millisecondsTimeout) { lock (_r) { if (_who == Me) { _deep++; return; } if (Mine == 0) Until(() => _who == 0, millisecondsTimeout); _r[Me] = Mine + 1; } }
        public void AcquireReaderLock(TimeSpan timeout) { AcquireReaderLock(Kernel.Ms(timeout)); }
        public void AcquireWriterLock(int millisecondsTimeout) { lock (_r) { if (_who != Me) { Until(() => _who == 0 && _r.Count == 0, millisecondsTimeout); _who = Me; _seq++; } _deep++; } }
        public void AcquireWriterLock(TimeSpan timeout) { AcquireWriterLock(Kernel.Ms(timeout)); }
        public void ReleaseReaderLock() { lock (_r) { if (_who == Me) { ReleaseWriterLock(); return; } int n = Mine; if (n == 0) throw NotMine(); if (n == 1) _r.Remove(Me); else _r[Me] = n - 1; Monitor.PulseAll(_r); } }
        public void ReleaseWriterLock() { lock (_r) { if (_who != Me) throw NotMine(); if (--_deep == 0) { _who = 0; Monitor.PulseAll(_r); } } }
        public LockCookie UpgradeToWriterLock(int millisecondsTimeout) {
            LockCookie c = default(LockCookie);
            lock (_r) {
                if (_who == Me) { c.write = _deep++; return c; }
                c.read = Mine; _r.Remove(Me); Monitor.PulseAll(_r);
                try { AcquireWriterLock(millisecondsTimeout); } catch { if (c.read > 0) { Until(() => _who == 0, -1); _r[Me] = c.read; } throw; }
            }
            return c;
        }
        public LockCookie UpgradeToWriterLock(TimeSpan timeout) { return UpgradeToWriterLock(Kernel.Ms(timeout)); }
        public void DowngradeFromWriterLock(ref LockCookie lockCookie) { lock (_r) { if (_who != Me) throw NotMine(); if (lockCookie.write > 0) { _deep = lockCookie.write; return; } _who = 0; _deep = 0; if (lockCookie.read > 0) _r[Me] = lockCookie.read; Monitor.PulseAll(_r); } }
        public LockCookie ReleaseLock() { LockCookie c = default(LockCookie); lock (_r) { if (_who == Me) { c.write = _deep; _who = _deep = 0; } else { c.read = Mine; _r.Remove(Me); } Monitor.PulseAll(_r); } return c; }
        public void RestoreLock(ref LockCookie lockCookie) { lock (_r) { if (lockCookie.write > 0) { AcquireWriterLock(-1); _deep = lockCookie.write; } else if (lockCookie.read > 0) { AcquireReaderLock(-1); _r[Me] = lockCookie.read; } } }
        public bool AnyWritersSince(int seqNum) { return _seq > seqNum; }
        public int WriterSeqNum { get { return _seq; } }
        public bool IsReaderLockHeld { get { lock (_r) return Mine > 0; } }
        public bool IsWriterLockHeld { get { return _who == Me; } }
    }
    public struct SpinLock {
        int _o;
        public SpinLock(bool enableThreadOwnerTracking) { _o = 0; }
        public bool IsHeld { get { return _o != 0; } }
        public bool IsHeldByCurrentThread { get { return _o == Thread.CurrentThread.ManagedThreadId; } }
        public void Enter(ref bool lockTaken) { while (Interlocked.CompareExchange(ref _o, Thread.CurrentThread.ManagedThreadId, 0) != 0) Kernel.Sleep(0); lockTaken = true; }
        public void TryEnter(TimeSpan timeout, ref bool lockTaken) { TryEnter(Kernel.Ms(timeout), ref lockTaken); }
        public void TryEnter(int millisecondsTimeout, ref bool lockTaken) { int end = Environment.TickCount + millisecondsTimeout; for (;;) { TryEnter(ref lockTaken); if (lockTaken || millisecondsTimeout >= 0 && end - Environment.TickCount <= 0) return; Kernel.Sleep(0); } }
        public void TryEnter(ref bool lockTaken) { lockTaken = Interlocked.CompareExchange(ref _o, Thread.CurrentThread.ManagedThreadId, 0) == 0; }
        public void Exit() { _o = 0; }
        public void Exit(bool useMemoryBarrier) { _o = 0; }
    }
    public struct SpinWait {
        int _n;
        public int Count { get { return _n; } }
        public bool NextSpinWillYield { get { return true; } }
        public void SpinOnce() { _n++; Kernel.Sleep(_n > 20 ? 1 : 0); }
        public void Reset() { _n = 0; }
        public static void SpinUntil(Func<bool> condition) { SpinUntil(condition, -1); }
        public static bool SpinUntil(Func<bool> condition, TimeSpan timeout) { return SpinUntil(condition, Kernel.Ms(timeout)); }
        public static bool SpinUntil(Func<bool> condition, int ms) { int end = Environment.TickCount + ms; SpinWait w = default(SpinWait); while (!condition()) { if (ms != -1 && end - Environment.TickCount <= 0) return false; w.SpinOnce(); } return true; }
    }
    public enum LazyThreadSafetyMode { None, PublicationOnly, ExecutionAndPublication }
    public static class LazyInitializer {
        public static T EnsureInitialized<T>(ref T target) where T : class { return target ?? EnsureInitialized(ref target, () => Activator.CreateInstance<T>()); }
        public static T EnsureInitialized<T>(ref T target, Func<T> valueFactory) where T : class { if (target == null) { T v = valueFactory(); if (v == null) throw new InvalidOperationException("ValueFactory returned null."); Interlocked.CompareExchange(ref target, v, null); } return target; }
        public static T EnsureInitialized<T>(ref T target, ref bool initialized, ref object syncLock, Func<T> valueFactory) { if (initialized) return target; if (syncLock == null) Interlocked.CompareExchange(ref syncLock, new object(), null); lock (syncLock) if (!initialized) { target = valueFactory(); initialized = true; } return target; }
    }

    // ---- 취소 ----
    public struct CancellationToken : IEquatable<CancellationToken> {
        internal CancellationTokenSource _s;
        static readonly CancellationTokenSource Gone = Dead();
        static CancellationTokenSource Dead() { CancellationTokenSource s = new CancellationTokenSource(); s.Cancel(); return s; }
        public CancellationToken(bool canceled) { _s = canceled ? Gone : null; }
        public static CancellationToken None { get { return default(CancellationToken); } }
        public bool CanBeCanceled { get { return _s != null; } }
        public bool IsCancellationRequested { get { return _s != null && _s.IsCancellationRequested; } }
        public WaitHandle WaitHandle { get { return (_s ?? new CancellationTokenSource()).Handle; } }
        public void ThrowIfCancellationRequested() { if (IsCancellationRequested) throw new OperationCanceledException("The operation was canceled.", this); }
        public CancellationTokenRegistration Register(Action callback) { if (callback == null) throw new ArgumentNullException("callback"); return _s == null ? default(CancellationTokenRegistration) : _s.Add(callback); }
        public CancellationTokenRegistration Register(Action callback, bool useSynchronizationContext) { return Register(callback); }
        public CancellationTokenRegistration Register(Action<object> callback, object state) { return Register(() => callback(state)); }
        public bool Equals(CancellationToken other) { return _s == other._s; }
        public override bool Equals(object o) { return o is CancellationToken && Equals((CancellationToken)o); }
        public override int GetHashCode() { return _s == null ? 0 : _s.GetHashCode(); }
        public static bool operator ==(CancellationToken a, CancellationToken b) { return a.Equals(b); }
        public static bool operator !=(CancellationToken a, CancellationToken b) { return !a.Equals(b); }
    }
    public struct CancellationTokenRegistration : IEquatable<CancellationTokenRegistration>, IDisposable {
        public static bool operator ==(CancellationTokenRegistration left, CancellationTokenRegistration right) { return left.Equals(right); }
        public static bool operator !=(CancellationTokenRegistration left, CancellationTokenRegistration right) { return !left.Equals(right); }

        internal CancellationTokenSource _s; internal Action _a;
        public void Dispose() { if (_s != null) _s.Drop(_a); }
        public bool Equals(CancellationTokenRegistration o) { return o._s == _s && o._a == _a; }
    }
    public class CancellationTokenSource : IDisposable {
        bool _on, _gone; List<Action> _l = new List<Action>(); ManualResetEvent _e; Timer _t; List<CancellationTokenRegistration> _links;
        public CancellationTokenSource() { }
        public CancellationTokenSource(int millisecondsDelay) { CancelAfter(millisecondsDelay); }
        public CancellationTokenSource(TimeSpan delay) { CancelAfter(delay); }
        public bool IsCancellationRequested { get { return _on; } }
        public CancellationToken Token { get { if (_gone) throw new ObjectDisposedException(null, "The CancellationTokenSource has been disposed."); CancellationToken t; t._s = this; return t; } }
        internal WaitHandle Handle { get { lock (_l) return _e ?? (_e = new ManualResetEvent(_on)); } }
        internal CancellationTokenRegistration Add(Action a) { CancellationTokenRegistration r = default(CancellationTokenRegistration); lock (_l) if (!_on) { _l.Add(a); r._s = this; r._a = a; return r; } a(); return r; }
        internal void Drop(Action a) { lock (_l) _l.Remove(a); }
        public void Cancel() { Cancel(false); }
        public void Cancel(bool throwOnFirstException) {
            if (_gone) throw new ObjectDisposedException(null, "The CancellationTokenSource has been disposed.");
            Action[] a;
            lock (_l) { if (_on) return; _on = true; a = _l.ToArray(); _l.Clear(); if (_e != null) _e.Set(); }
            List<Exception> bad = null;
            for (int i = a.Length - 1; i >= 0; i--) try { a[i](); } catch (Exception e) { if (throwOnFirstException) throw; (bad ?? (bad = new List<Exception>())).Add(e); }
            if (bad != null) throw new AggregateException(bad);
        }
        public void CancelAfter(TimeSpan delay) { CancelAfter(Kernel.Ms(delay)); }
        public void CancelAfter(int millisecondsDelay) { if (_t == null) _t = new Timer(x => { if (!_gone) Cancel(); }, null, millisecondsDelay, -1); else _t.Change(millisecondsDelay, -1); }
        public static CancellationTokenSource CreateLinkedTokenSource(CancellationToken token1, CancellationToken token2) { return CreateLinkedTokenSource(new CancellationToken[] { token1, token2 }); }
        public static CancellationTokenSource CreateLinkedTokenSource(params CancellationToken[] tokens) { CancellationTokenSource s = new CancellationTokenSource(); s._links = new List<CancellationTokenRegistration>(); foreach (CancellationToken t in tokens) s._links.Add(t.Register(() => { if (!s._gone) s.Cancel(); })); return s; }
        public void Dispose() { _gone = true; if (_t != null) _t.Dispose(); if (_links != null) foreach (CancellationTokenRegistration r in _links) r.Dispose(); }
    }

    // ---- 일꾼들과 시계 ----
    public sealed class RegisteredWaitHandle { internal bool off; public bool Unregister(WaitHandle waitObject) { off = true; return true; } }
    public static class ThreadPool {
        static readonly Queue<Action> _q = new Queue<Action>(); static int _idle, _all, _max = 32, _min = 4;
        internal static void Put(Action a) {
            ExecutionContext c = ExecutionContext.Now;
            if (c != null) { Action b = a; a = () => { ExecutionContext.Now = c; b(); ExecutionContext.Now = null; }; }
            bool make = false;
            lock (_q) { _q.Enqueue(a); if (_idle >= _q.Count) Monitor.Pulse(_q); else if (_all < _max) { _all++; make = true; } }
            if (make) Thread.Pool(Work).Start();
        }
        static void Work() {
            for (;;) {
                Action a;
                lock (_q) { _idle++; while (_q.Count == 0) if (!Monitor.Wait(_q, 20000) && _q.Count == 0) { _idle--; _all--; return; } _idle--; a = _q.Dequeue(); }
                a();
            }
        }
        public static bool QueueUserWorkItem(WaitCallback callBack) { return QueueUserWorkItem(callBack, null); }
        public static bool QueueUserWorkItem(WaitCallback callBack, object state) { if (callBack == null) throw new ArgumentNullException("callBack"); Put(() => callBack(state)); return true; }
        public static bool UnsafeQueueUserWorkItem(WaitCallback callBack, object state) { return QueueUserWorkItem(callBack, state); }
        public static RegisteredWaitHandle RegisterWaitForSingleObject(WaitHandle waitObject, WaitOrTimerCallback callBack, object state, long ms, bool once) { return RegisterWaitForSingleObject(waitObject, callBack, state, (int)ms, once); }
        public static RegisteredWaitHandle RegisterWaitForSingleObject(WaitHandle waitObject, WaitOrTimerCallback callBack, object state, uint ms, bool once) { return RegisterWaitForSingleObject(waitObject, callBack, state, (int)ms, once); }
        public static RegisteredWaitHandle RegisterWaitForSingleObject(WaitHandle waitObject, WaitOrTimerCallback callBack, object state, TimeSpan timeout, bool once) { return RegisterWaitForSingleObject(waitObject, callBack, state, Kernel.Ms(timeout), once); }
        public static RegisteredWaitHandle RegisterWaitForSingleObject(WaitHandle waitObject, WaitOrTimerCallback callBack, object state, int ms, bool once) { RegisteredWaitHandle r = new RegisteredWaitHandle(); Thread.Pool(() => { do { bool ok = waitObject.WaitOne(ms); if (r.off) return; callBack(state, !ok); } while (!once); }).Start(); return r; }
        public static void GetMaxThreads(out int workerThreads, out int completionPortThreads) { workerThreads = _max; completionPortThreads = 1000; }
        public static void GetMinThreads(out int workerThreads, out int completionPortThreads) { workerThreads = _min; completionPortThreads = 4; }
        public static void GetAvailableThreads(out int workerThreads, out int completionPortThreads) { workerThreads = _max - _all + _idle; completionPortThreads = 1000; }
        public static bool SetMaxThreads(int workerThreads, int completionPortThreads) { if (workerThreads < 1) return false; _max = workerThreads; return true; }
        public static bool SetMinThreads(int workerThreads, int completionPortThreads) { if (workerThreads < 0 || workerThreads > _max) return false; _min = workerThreads; return true; }
    }
    public sealed class Timer : MarshalByRefObject, IDisposable {
        static readonly List<Timer> _l = new List<Timer>(); static bool _run;
        TimerCallback _f; object _s; long _due = -1; long _every;
        public Timer(TimerCallback callback) : this(callback, null, -1, -1) { _s = this; }
        public Timer(TimerCallback callback, object state, int dueTime, int period) { if (callback == null) throw new ArgumentNullException("callback"); _f = callback; _s = state; Change(dueTime, period); }
        public Timer(TimerCallback callback, object state, long dueTime, long period) : this(callback, state, (int)dueTime, (int)period) { }
        public Timer(TimerCallback callback, object state, TimeSpan dueTime, TimeSpan period) : this(callback, state, Kernel.Ms(dueTime), Kernel.Ms(period)) { }
        public Timer(TimerCallback callback, object state, uint dueTime, uint period) : this(callback, state, (int)dueTime, (int)period) { }
        public bool Change(uint dueTime, uint period) { return Change((int)dueTime, (int)period); }
        public bool Change(TimeSpan dueTime, TimeSpan period) { return Change(Kernel.Ms(dueTime), Kernel.Ms(period)); }
        public bool Change(long dueTime, long period) { return Change((int)dueTime, (int)period); }
        public bool Change(int dueTime, int period) {
            if (dueTime < -1) throw new ArgumentOutOfRangeException("dueTime", "Number must be either non-negative and less than or equal to Int32.MaxValue or -1.");
            if (period < -1) throw new ArgumentOutOfRangeException("period", "Number must be either non-negative and less than or equal to Int32.MaxValue or -1.");
            lock (_l) {
                _l.Remove(this);
                _every = period;
                if (dueTime >= 0) { _due = (uint)Environment.TickCount + (long)dueTime; _l.Add(this); if (!_run) { _run = true; Thread.Pool(Tick).Start(); } Monitor.Pulse(_l); }
            }
            return true;
        }
        static void Tick() {
            lock (_l) for (;;) {
                long now = (uint)Environment.TickCount, next = long.MaxValue;
                for (int i = 0; i < _l.Count; i++) {
                    Timer t = _l[i];
                    if (t._due <= now) { ThreadPool.Put(() => t._f(t._s)); if (t._every > 0) t._due = Math.Max(now, t._due + t._every); else { _l.RemoveAt(i--); continue; } }
                    next = Math.Min(next, t._due);
                }
                Monitor.Wait(_l, next == long.MaxValue ? -1 : (int)Math.Max(1, next - now));
            }
        }
        public void Dispose() { lock (_l) _l.Remove(this); }
        public bool Dispose(WaitHandle notifyObject) { Dispose(); EventWaitHandle e = notifyObject as EventWaitHandle; if (e != null) e.Set(); return true; }
    }
}
namespace System.Diagnostics {
    public class Stopwatch {
        [DllImport("kernel32")] static extern bool QueryPerformanceCounter(out long v);
        [DllImport("kernel32")] static extern bool QueryPerformanceFrequency(out long v);
        public static readonly long Frequency = Rate(); public static readonly bool IsHighResolution = true;
        static long Rate() { long v; QueryPerformanceFrequency(out v); return v; }
        long _sum, _from; bool _on;
        public static long GetTimestamp() { long v; QueryPerformanceCounter(out v); return v; }
        public static Stopwatch StartNew() { Stopwatch s = new Stopwatch(); s.Start(); return s; }
        public void Start() { if (!_on) { _from = GetTimestamp(); _on = true; } }
        public void Stop() { if (_on) { _sum += GetTimestamp() - _from; _on = false; } }
        public void Reset() { _sum = 0; _on = false; }
        public void Restart() { _sum = 0; _from = GetTimestamp(); _on = true; }
        public bool IsRunning { get { return _on; } }
        public long ElapsedTicks { get { return _on ? _sum + GetTimestamp() - _from : _sum; } }
        public TimeSpan Elapsed { get { return new TimeSpan((long)(ElapsedTicks * (10000000.0 / Frequency))); } }
        public long ElapsedMilliseconds { get { return Elapsed.Ticks / 10000; } }
    }
    public static class Debug {
        [Conditional("DEBUG")] public static void WriteLine(string message) { Trace.Say(message + "\r\n"); }
        [Conditional("DEBUG")] public static void WriteLine(object value) { Trace.Say(value + "\r\n"); }
        [Conditional("DEBUG")] public static void WriteLine(string format, params object[] args) { Trace.Say(string.Format(format, args) + "\r\n"); }
        [Conditional("DEBUG")] public static void Write(string message) { Trace.Say(message); }
        [Conditional("DEBUG")] public static void Assert(bool condition) { if (!condition) Trace.Fail(""); }
        [Conditional("DEBUG")] public static void Assert(bool condition, string message) { if (!condition) Trace.Fail(message); }
        [Conditional("DEBUG")] public static void Assert(bool condition, string message, string detailMessage) { if (!condition) Trace.Fail(message + "\r\n" + detailMessage); }
        [Conditional("DEBUG")] public static void Fail(string message) { Trace.Fail(message); }
        [Conditional("DEBUG")] public static void Flush() { }
        [Conditional("DEBUG")] public static void Indent() { }
        [Conditional("DEBUG")] public static void Unindent() { }
    }
    public static class Trace {
        [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern void OutputDebugStringW(string s);
        internal static void Say(string s) { OutputDebugStringW(s); }
        public static bool AutoFlush { get; set; }
        [Conditional("TRACE")] public static void WriteLine(string message) { Say(message + "\r\n"); }
        [Conditional("TRACE")] public static void WriteLine(object value) { Say(value + "\r\n"); }
        [Conditional("TRACE")] public static void Write(string message) { Say(message); }
        [Conditional("TRACE")] public static void Assert(bool condition) { }
        [Conditional("TRACE")] public static void Assert(bool condition, string message) { if (!condition) Fail(message); }
        [Conditional("TRACE")] public static void TraceError(string message) { Say(message + "\r\n"); }
        [Conditional("TRACE")] public static void TraceWarning(string message) { Say(message + "\r\n"); }
        [Conditional("TRACE")] public static void TraceInformation(string message) { Say(message + "\r\n"); }
        [Conditional("TRACE")] public static void Flush() { }
        [Conditional("TRACE")] public static void Close() { }
        public static void Fail(string message) { Say("Fail: " + message + "\r\n"); }
    }
    public static class Debugger { public static bool IsAttached { get { return false; } } public static void Break() { } public static bool Launch() { return false; } public static void Log(int level, string category, string message) { } }
}
