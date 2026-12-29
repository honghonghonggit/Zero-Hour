// 할 일(Task)과 async/await. 일은 ThreadPool에서 돌고, 이어 할 일은 끝난 자리에서 바로 돈다.
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.ExceptionServices;

namespace System.Threading.Tasks {
    public enum TaskStatus { Created, WaitingForActivation, WaitingToRun, Running, WaitingForChildrenToComplete, RanToCompletion, Canceled, Faulted }
    [Flags] public enum TaskCreationOptions { None = 0, PreferFairness = 1, LongRunning = 2, AttachedToParent = 4, DenyChildAttach = 8, HideScheduler = 16, RunContinuationsAsynchronously = 64 }
    [Flags] public enum TaskContinuationOptions { None = 0, PreferFairness = 1, LongRunning = 2, AttachedToParent = 4, DenyChildAttach = 8, HideScheduler = 16, LazyCancellation = 32, RunContinuationsAsynchronously = 64, NotOnRanToCompletion = 65536, NotOnFaulted = 131072, NotOnCanceled = 262144, OnlyOnRanToCompletion = 393216, OnlyOnFaulted = 327680, OnlyOnCanceled = 196608, ExecuteSynchronously = 524288 }
    [Serializable] public class TaskCanceledException : OperationCanceledException {
        Task _t;
        public TaskCanceledException() : base("A task was canceled.") { }
        public TaskCanceledException(string message) : base(message) { }
        public TaskCanceledException(string message, Exception innerException) : base(message, innerException) { }
        public TaskCanceledException(Task task) : base("A task was canceled.", task == null ? CancellationToken.None : task._token) { _t = task; }
        public Task Task { get { return _t; } }
    }
    [Serializable] public class TaskSchedulerException : Exception { public TaskSchedulerException() { } public TaskSchedulerException(string message) : base(message) { } }
    public class UnobservedTaskExceptionEventArgs : EventArgs { public UnobservedTaskExceptionEventArgs(AggregateException exception) { Exception = exception; } public AggregateException Exception { get; private set; } public bool Observed { get; private set; } public void SetObserved() { Observed = true; } }
    public abstract class TaskScheduler {
        class Pool : TaskScheduler { protected internal override void QueueTask(Task task) { if ((task.CreationOptions & TaskCreationOptions.LongRunning) != 0) Thread.Pool(() => task.Go()).Start(); else ThreadPool.Put(task.Go); } protected override bool TryExecuteTaskInline(Task task, bool queued) { return false; } protected override IEnumerable<Task> GetScheduledTasks() { return new Task[0]; } }
        class Context : TaskScheduler { SynchronizationContext _c; public Context(SynchronizationContext c) { _c = c; } protected internal override void QueueTask(Task task) { _c.Post(x => task.Go(), null); } protected override bool TryExecuteTaskInline(Task task, bool queued) { return false; } protected override IEnumerable<Task> GetScheduledTasks() { return null; } }
        static readonly TaskScheduler _d = new Pool();
        [ThreadStatic] internal static TaskScheduler _now;
        public static TaskScheduler Default { get { return _d; } }
        public static TaskScheduler Current { get { return _now ?? _d; } }
        public static TaskScheduler FromCurrentSynchronizationContext() { if (SynchronizationContext.Current == null) throw new InvalidOperationException("The current SynchronizationContext may not be used as a TaskScheduler."); return new Context(SynchronizationContext.Current); }
        public static event EventHandler<UnobservedTaskExceptionEventArgs> UnobservedTaskException;
        public virtual int MaximumConcurrencyLevel { get { return int.MaxValue; } }
        public int Id { get { return 1; } }
        protected internal abstract void QueueTask(Task task);
        protected abstract bool TryExecuteTaskInline(Task task, bool taskWasPreviouslyQueued);
        protected abstract IEnumerable<Task> GetScheduledTasks();
        protected bool TryExecuteTask(Task task) { task.Go(); return true; }
    }
    public class Task : IAsyncResult, IDisposable {
        public Task(Action<object> action, object state, TaskCreationOptions creationOptions) : this(action, state, CancellationToken.None, creationOptions) { }
        public Task(Action<object> action, object state, CancellationToken cancellationToken, TaskCreationOptions creationOptions) : this((Delegate)action, state, cancellationToken, creationOptions) { }
        public Task ContinueWith(Action<Task, object> continuationAction, object state, CancellationToken cancellationToken) { return Follow(new Task(x => continuationAction(this, x), state, cancellationToken), 0, TaskScheduler.Current); }
        public Task ContinueWith(Action<Task, object> continuationAction, object state, TaskContinuationOptions continuationOptions) { return Follow(new Task(x => continuationAction(this, x), state, CancellationToken.None), continuationOptions, TaskScheduler.Current); }
        public Task ContinueWith(Action<Task, object> continuationAction, object state, TaskScheduler scheduler) { return Follow(new Task(x => continuationAction(this, x), state, CancellationToken.None), 0, scheduler); }
        public Task ContinueWith(Action<Task, object> continuationAction, object state, CancellationToken cancellationToken, TaskContinuationOptions continuationOptions, TaskScheduler scheduler) { return Follow(new Task(x => continuationAction(this, x), state, cancellationToken), continuationOptions, scheduler); }
        public Task<TResult> ContinueWith<TResult>(Func<Task, object, TResult> continuationFunction, object state) { return ContinueWith(continuationFunction, state, CancellationToken.None, 0, TaskScheduler.Current); }
        public Task<TResult> ContinueWith<TResult>(Func<Task, object, TResult> continuationFunction, object state, CancellationToken cancellationToken) { return State(FollowT(() => continuationFunction(this, state), cancellationToken, 0, TaskScheduler.Current), state); }
        public Task<TResult> ContinueWith<TResult>(Func<Task, object, TResult> continuationFunction, object state, TaskContinuationOptions continuationOptions) { return State(FollowT(() => continuationFunction(this, state), CancellationToken.None, continuationOptions, TaskScheduler.Current), state); }
        public Task<TResult> ContinueWith<TResult>(Func<Task, object, TResult> continuationFunction, object state, TaskScheduler scheduler) { return State(FollowT(() => continuationFunction(this, state), CancellationToken.None, 0, scheduler), state); }
        public Task<TResult> ContinueWith<TResult>(Func<Task, object, TResult> continuationFunction, object state, CancellationToken cancellationToken, TaskContinuationOptions continuationOptions, TaskScheduler scheduler) { return State(FollowT(() => continuationFunction(this, state), cancellationToken, continuationOptions, scheduler), state); }
        /// 만들어 둔 작업에 AsyncState를 붙인다
        internal static T State<T>(T t, object state) where T : Task { t._state = state; return t; }

        static int _ids;
        internal Delegate _f; internal object _state; internal CancellationToken _token; internal TaskStatus _st = TaskStatus.WaitingForActivation;
        internal List<Exception> _bad; List<Action> _next; int _id; ManualResetEvent _e; TaskCreationOptions _o; Task _parent; int _kids; TaskScheduler _sch;
        [ThreadStatic] static Task _now;
        internal readonly object _l = new object(); internal bool _taken;
        internal Task() { }
        internal Task(Delegate f, object state, CancellationToken c, TaskCreationOptions o) { if (f == null) throw new ArgumentNullException("action"); _f = f; _state = state; _token = c; _o = o; _st = TaskStatus.Created; if ((o & TaskCreationOptions.AttachedToParent) != 0 && _now != null && (_now._o & TaskCreationOptions.DenyChildAttach) == 0) { _parent = _now; lock (_now._l) _now._kids++; } }
        public Task(Action action) : this(action, null, CancellationToken.None, 0) { }
        public Task(Action action, CancellationToken cancellationToken) : this(action, null, cancellationToken, 0) { }
        public Task(Action action, TaskCreationOptions creationOptions) : this(action, null, CancellationToken.None, creationOptions) { }
        public Task(Action action, CancellationToken cancellationToken, TaskCreationOptions creationOptions) : this(action, null, cancellationToken, creationOptions) { }
        public Task(Action<object> action, object state) : this(action, state, CancellationToken.None, 0) { }
        public Task(Action<object> action, object state, CancellationToken cancellationToken) : this(action, state, cancellationToken, 0) { }
        public int Id { get { if (_id == 0) Interlocked.CompareExchange(ref _id, Interlocked.Increment(ref _ids), 0); return _id; } }
        public static int? CurrentId { get { return _now == null ? (int?)null : _now.Id; } }
        public TaskStatus Status { get { return _st; } }
        public TaskCreationOptions CreationOptions { get { return _o; } }
        public object AsyncState { get { return _state; } }
        public bool IsCompleted { get { return _st >= TaskStatus.RanToCompletion; } }
        public bool IsCanceled { get { return _st == TaskStatus.Canceled; } }
        public bool IsFaulted { get { return _st == TaskStatus.Faulted; } }
        public AggregateException Exception { get { return _st == TaskStatus.Faulted ? new AggregateException(_bad) : null; } }
        bool IAsyncResult.CompletedSynchronously { get { return false; } }
        WaitHandle IAsyncResult.AsyncWaitHandle { get { lock (_l) return _e ?? (_e = new ManualResetEvent(IsCompleted)); } }
        static readonly TaskFactory _fac = new TaskFactory(); static readonly Task _ok = Done();
        static Task Done() { Task t = new Task(); t._st = TaskStatus.RanToCompletion; return t; }
        public static TaskFactory Factory { get { return _fac; } }
        public static Task CompletedTask { get { return _ok; } }

        // ---- 돌리기와 끝내기 ----
        public void Start() { Start(TaskScheduler.Current); }
        public void Start(TaskScheduler scheduler) { lock (_l) { if (_st != TaskStatus.Created) throw new InvalidOperationException(_f == null ? "Start may not be called on a promise-style task." : IsCompleted ? "Start may not be called on a task that has completed." : "Start may not be called on a task that was already started."); _st = TaskStatus.WaitingToRun; } _sch = scheduler; scheduler.QueueTask(this); }
        public void RunSynchronously() { lock (_l) { if (_st != TaskStatus.Created) throw new InvalidOperationException("RunSynchronously may not be called on a task that was already started."); _st = TaskStatus.WaitingToRun; } Go(); }
        internal virtual void Call() { Action a = _f as Action; if (a != null) a(); else ((Action<object>)_f)(_state); }
        internal void Go() {
            if (_token.IsCancellationRequested) { End(TaskStatus.Canceled, (Exception)null); return; }
            Task old = _now; TaskScheduler os = TaskScheduler._now;
            _now = this; TaskScheduler._now = _sch; _st = TaskStatus.Running;
            TaskStatus s = TaskStatus.RanToCompletion; Exception bad = null;
            try { Call(); }
            catch (OperationCanceledException e) { if (_token.IsCancellationRequested && e.CancellationToken == _token) s = TaskStatus.Canceled; else { s = TaskStatus.Faulted; bad = e; } }
            catch (Exception e) { s = TaskStatus.Faulted; bad = e; }
            _now = old; TaskScheduler._now = os;
            // 딸린 일이 모두 끝나야 끝난 것이다
            lock (_l) while (_kids > 0) Monitor.Wait(_l);
            if (_bad != null) s = TaskStatus.Faulted;
            End(s, bad);
        }
        internal bool End(TaskStatus s, Exception bad) { List<Exception> l = null; if (bad != null) { l = new List<Exception>(); l.Add(bad); } return End(s, l); }
        internal bool End(TaskStatus s, List<Exception> bad, bool mine = false) {
            List<Action> next;
            lock (_l) {
                if (IsCompleted || _taken && !mine) return false;
                if (bad != null) if (_bad == null) _bad = bad; else _bad.InsertRange(0, bad);
                _st = s;
                next = _next; _next = null;
                if (_e != null) _e.Set();
                Monitor.PulseAll(_l);
            }
            if (_parent != null) lock (_parent._l) { _parent._kids--; if (s == TaskStatus.Faulted) (_parent._bad ?? (_parent._bad = new List<Exception>())).Add(Exception); Monitor.PulseAll(_parent._l); }
            if (next != null) foreach (Action a in next) if ((_o & TaskCreationOptions.RunContinuationsAsynchronously) != 0) ThreadPool.Put(a); else a();
            return true;
        }
        /// 끝나면 a를 한다. 이미 끝났으면 거짓
        internal bool Then(Action a) { lock (_l) { if (IsCompleted) return false; (_next ?? (_next = new List<Action>())).Add(a); return true; } }

        // ---- 기다리기 ----
        public void Wait() { Wait(-1, CancellationToken.None); }
        public void Wait(CancellationToken cancellationToken) { Wait(-1, cancellationToken); }
        public bool Wait(int millisecondsTimeout) { return Wait(millisecondsTimeout, CancellationToken.None); }
        public bool Wait(TimeSpan timeout) { return Wait(Kernel.Ms(timeout), CancellationToken.None); }
        public bool Wait(int millisecondsTimeout, CancellationToken cancellationToken) { if (!Quiet(millisecondsTimeout, cancellationToken)) return false; if (IsCanceled) throw new AggregateException(new TaskCanceledException(this)); if (IsFaulted) throw Exception; return true; }
        internal bool Quiet(int ms, CancellationToken c) { return IsCompleted || ManualResetEventSlim.Until(_l, () => IsCompleted, ms, c); }
        /// await가 받는 결과: 묶지 않은 예외 그대로
        internal void Unwrap_() { Quiet(-1, CancellationToken.None); if (IsCanceled) { if (_bad != null) ExceptionDispatchInfo.Capture(_bad[0]).Throw(); throw new TaskCanceledException(this); } if (IsFaulted) ExceptionDispatchInfo.Capture(_bad[0]).Throw(); }
        public static void WaitAll(params Task[] tasks) { WaitAll(tasks, -1); }
        public static bool WaitAll(Task[] tasks, TimeSpan timeout) { return WaitAll(tasks, Kernel.Ms(timeout)); }
        public static void WaitAll(Task[] tasks, CancellationToken cancellationToken) { foreach (Task t in tasks) t.Quiet(-1, cancellationToken); WaitAll(tasks, -1); }
        public static bool WaitAll(Task[] tasks, int millisecondsTimeout) {
            if (tasks == null) throw new ArgumentNullException("tasks");
            int end = Environment.TickCount + millisecondsTimeout;
            foreach (Task t in tasks) if (t == null) throw new ArgumentException("The tasks array included at least one null element.", "tasks"); else if (!t.Quiet(Kernel.Left(millisecondsTimeout, end), CancellationToken.None)) return false;
            List<Exception> l = new List<Exception>();
            foreach (Task t in tasks) if (t.IsFaulted) l.AddRange(t._bad); else if (t.IsCanceled) l.Add(new TaskCanceledException(t));
            if (l.Count > 0) throw new AggregateException(l);
            return true;
        }
        public static int WaitAny(Task[] tasks, CancellationToken cancellationToken) { return WaitAny(tasks, -1, cancellationToken); } public static int WaitAny(Task[] tasks, int millisecondsTimeout, CancellationToken cancellationToken) { cancellationToken.ThrowIfCancellationRequested(); if (!cancellationToken.CanBeCanceled) return WaitAny(tasks, millisecondsTimeout); TaskCompletionSource<int> c = new TaskCompletionSource<int>(); using (cancellationToken.Register(() => c.TrySetResult(0))) { Task[] t = new Task[tasks.Length + 1]; tasks.CopyTo(t, 0); t[tasks.Length] = c.Task; int i = WaitAny(t, millisecondsTimeout); if (i == tasks.Length) cancellationToken.ThrowIfCancellationRequested(); return i; } }
        public static int WaitAny(params Task[] tasks) { return WaitAny(tasks, -1); }
        public static int WaitAny(Task[] tasks, TimeSpan timeout) { return WaitAny(tasks, Kernel.Ms(timeout)); }
        public static int WaitAny(Task[] tasks, int millisecondsTimeout) { if (tasks == null) throw new ArgumentNullException("tasks"); if (tasks.Length == 0) return -1; Task<Task> w = WhenAny(tasks); return w.Quiet(millisecondsTimeout, CancellationToken.None) ? Array.IndexOf(tasks, w.Result) : -1; }

        // ---- 이어 하기 ----
        T Follow<T>(T c, TaskContinuationOptions o, TaskScheduler s) where T : Task {
            Action go = () => {
                bool no = IsCompletedSuccessfully ? (o & TaskContinuationOptions.NotOnRanToCompletion) != 0 : IsFaulted ? (o & TaskContinuationOptions.NotOnFaulted) != 0 : (o & TaskContinuationOptions.NotOnCanceled) != 0;
                if (no) { c.End(TaskStatus.Canceled, (Exception)null); return; }
                c._st = TaskStatus.WaitingToRun; c._sch = s ?? TaskScheduler.Default;
                if ((o & TaskContinuationOptions.ExecuteSynchronously) != 0) c.Go(); else c._sch.QueueTask(c);
            };
            c._st = TaskStatus.WaitingForActivation;
            if (!Then(go)) go();
            return c;
        }
        internal bool IsCompletedSuccessfully { get { return _st == TaskStatus.RanToCompletion; } }
        public Task ContinueWith(Action<Task> continuationAction) { return ContinueWith(continuationAction, CancellationToken.None, 0, TaskScheduler.Current); }
        public Task ContinueWith(Action<Task> continuationAction, CancellationToken cancellationToken) { return ContinueWith(continuationAction, cancellationToken, 0, TaskScheduler.Current); }
        public Task ContinueWith(Action<Task> continuationAction, TaskContinuationOptions continuationOptions) { return ContinueWith(continuationAction, CancellationToken.None, continuationOptions, TaskScheduler.Current); }
        public Task ContinueWith(Action<Task> continuationAction, TaskScheduler scheduler) { return ContinueWith(continuationAction, CancellationToken.None, 0, scheduler); }
        public Task ContinueWith(Action<Task> continuationAction, CancellationToken cancellationToken, TaskContinuationOptions o, TaskScheduler scheduler) { return Follow(new Task(() => continuationAction(this), cancellationToken), o, scheduler); }
        public Task ContinueWith(Action<Task, object> continuationAction, object state) { return Follow(new Task(x => continuationAction(this, x), state), 0, TaskScheduler.Current); }
        public Task<TResult> ContinueWith<TResult>(Func<Task, TResult> continuationFunction) { return ContinueWith(continuationFunction, CancellationToken.None, 0, TaskScheduler.Current); }
        public Task<TResult> ContinueWith<TResult>(Func<Task, TResult> continuationFunction, CancellationToken cancellationToken) { return ContinueWith(continuationFunction, cancellationToken, 0, TaskScheduler.Current); }
        public Task<TResult> ContinueWith<TResult>(Func<Task, TResult> continuationFunction, TaskContinuationOptions continuationOptions) { return ContinueWith(continuationFunction, CancellationToken.None, continuationOptions, TaskScheduler.Current); }
        public Task<TResult> ContinueWith<TResult>(Func<Task, TResult> continuationFunction, TaskScheduler scheduler) { return ContinueWith(continuationFunction, CancellationToken.None, 0, scheduler); }
        public Task<TResult> ContinueWith<TResult>(Func<Task, TResult> continuationFunction, CancellationToken cancellationToken, TaskContinuationOptions o, TaskScheduler scheduler) { return FollowT(() => continuationFunction(this), cancellationToken, o, scheduler); }
        internal Task FollowA(Action a, CancellationToken c, TaskContinuationOptions o, TaskScheduler s) { return Follow(new Task(a, c), o, s); }
        internal Task<R> FollowT<R>(Func<R> f, CancellationToken c, TaskContinuationOptions o, TaskScheduler s) { return Follow(new Task<R>(f, c), o, s); }

        // ---- 만들기 ----
        public static Task Run(Action action) { return Run(action, CancellationToken.None); }
        public static Task Run(Action action, CancellationToken cancellationToken) { Task t = new Task(action, cancellationToken, TaskCreationOptions.DenyChildAttach); t.Start(TaskScheduler.Default); return t; }
        public static Task<TResult> Run<TResult>(Func<TResult> function) { return Run(function, CancellationToken.None); }
        public static Task<TResult> Run<TResult>(Func<TResult> function, CancellationToken cancellationToken) { Task<TResult> t = new Task<TResult>(function, cancellationToken, TaskCreationOptions.DenyChildAttach); t.Start(TaskScheduler.Default); return t; }
        public static Task Run(Func<Task> function) { return Run(function, CancellationToken.None); }
        public static Task Run(Func<Task> function, CancellationToken cancellationToken) { return Run<Task>(function, cancellationToken).Unwrap(); }
        public static Task<TResult> Run<TResult>(Func<Task<TResult>> function) { return Run(function, CancellationToken.None); }
        public static Task<TResult> Run<TResult>(Func<Task<TResult>> function, CancellationToken cancellationToken) { return Run<Task<TResult>>(function, cancellationToken).Unwrap(); }
        public static Task<TResult> FromResult<TResult>(TResult result) { Task<TResult> t = new Task<TResult>(); t._r = result; t._st = TaskStatus.RanToCompletion; return t; }
        public static Task FromException(Exception exception) { return FromException<bool>(exception); }
        public static Task<TResult> FromException<TResult>(Exception exception) { Task<TResult> t = new Task<TResult>(); t.End(TaskStatus.Faulted, exception); return t; }
        public static Task FromCanceled(CancellationToken cancellationToken) { return FromCanceled<bool>(cancellationToken); }
        public static Task<TResult> FromCanceled<TResult>(CancellationToken cancellationToken) { Task<TResult> t = new Task<TResult>(); t._token = cancellationToken; t.End(TaskStatus.Canceled, (Exception)null); return t; }
        public static Task Delay(int millisecondsDelay) { return Delay(millisecondsDelay, CancellationToken.None); }
        public static Task Delay(TimeSpan delay) { return Delay(Kernel.Ms(delay), CancellationToken.None); }
        public static Task Delay(TimeSpan delay, CancellationToken cancellationToken) { return Delay(Kernel.Ms(delay), cancellationToken); }
        public static Task Delay(int millisecondsDelay, CancellationToken cancellationToken) {
            if (millisecondsDelay < -1) throw new ArgumentOutOfRangeException("millisecondsDelay", "The value needs to be either -1 (signifying an infinite timeout), 0 or a positive integer.");
            if (cancellationToken.IsCancellationRequested) return FromCanceled(cancellationToken);
            if (millisecondsDelay == 0) return CompletedTask;
            Task t = new Task(); t._token = cancellationToken;
            Timer z = new Timer(x => t.End(TaskStatus.RanToCompletion, (Exception)null), null, millisecondsDelay, -1);
            if (cancellationToken.CanBeCanceled) { CancellationTokenRegistration r = cancellationToken.Register(() => { z.Dispose(); t.End(TaskStatus.Canceled, (Exception)null); }); t.Then(() => r.Dispose()); }
            return t;
        }
        static Task[] List(IEnumerable<Task> tasks) { if (tasks == null) throw new ArgumentNullException("tasks"); Task[] a = new List<Task>(tasks).ToArray(); foreach (Task t in a) if (t == null) throw new ArgumentException("The tasks argument included a null value.", "tasks"); return a; }
        static void All(Task[] a, Task r, Action ok) {
            int left = a.Length;
            Action one = () => {
                if (Interlocked.Decrement(ref left) > 0) return;
                List<Exception> bad = new List<Exception>(); bool c = false;
                foreach (Task t in a) if (t.IsFaulted) bad.AddRange(t._bad); else c |= t.IsCanceled;
                if (bad.Count > 0) r.End(TaskStatus.Faulted, bad); else if (c) r.End(TaskStatus.Canceled, (Exception)null); else { ok(); r.End(TaskStatus.RanToCompletion, (Exception)null); }
            };
            if (left == 0) { left = 1; one(); return; }
            foreach (Task t in a) if (!t.Then(one)) one();
        }
        public static Task WhenAll(params Task[] tasks) { return WhenAll((IEnumerable<Task>)tasks); }
        public static Task WhenAll(IEnumerable<Task> tasks) { Task r = new Task(); All(List(tasks), r, () => { }); return r; }
        public static Task<TResult[]> WhenAll<TResult>(params Task<TResult>[] tasks) { return WhenAll((IEnumerable<Task<TResult>>)tasks); }
        public static Task<TResult[]> WhenAll<TResult>(IEnumerable<Task<TResult>> tasks) { Task<TResult>[] a = new List<Task<TResult>>(tasks).ToArray(); Task<TResult[]> r = new Task<TResult[]>(); All(a, r, () => r._r = Array.ConvertAll(a, t => t._r)); return r; }
        public static Task<Task> WhenAny(params Task[] tasks) { return WhenAny((IEnumerable<Task>)tasks); }
        public static Task<Task> WhenAny(IEnumerable<Task> tasks) { Task[] a = List(tasks); if (a.Length == 0) throw new ArgumentException("The tasks argument contains no tasks.", "tasks"); Task<Task> r = new Task<Task>(); foreach (Task t in a) { Task x = t; Action one = () => r.Give(x); if (!t.Then(one)) { one(); break; } } return r; }
        public static Task<Task<TResult>> WhenAny<TResult>(params Task<TResult>[] tasks) { return WhenAny((IEnumerable<Task<TResult>>)tasks); }
        public static Task<Task<TResult>> WhenAny<TResult>(IEnumerable<Task<TResult>> tasks) { Task<Task<TResult>> r = new Task<Task<TResult>>(); foreach (Task<TResult> t in tasks) { Task<TResult> x = t; Action one = () => r.Give(x); if (!t.Then(one)) { one(); break; } } return r; }
        public static YieldAwaitable Yield() { return default(YieldAwaitable); }
        public TaskAwaiter GetAwaiter() { return new TaskAwaiter(this); }
        public ConfiguredTaskAwaitable ConfigureAwait(bool continueOnCapturedContext) { return new ConfiguredTaskAwaitable(this, continueOnCapturedContext); }
        public void Dispose() { }

        // ---- Begin/End 짝 ----
        internal static Task<T> Begin<T>(Func<T> f, AsyncCallback callback, object state) { Task<T> t = new Task<T>(x => f(), state); if (callback != null) t.ContinueWith(x => callback(x), TaskContinuationOptions.ExecuteSynchronously); t.Start(TaskScheduler.Default); return t; }
        internal static T End<T>(IAsyncResult r) { if (r == null) throw new ArgumentNullException("asyncResult"); Task<T> t = (Task<T>)r; t.Unwrap_(); return t._r; }
    }
    public class Task<TResult> : Task {
        internal TResult _r;
        static readonly TaskFactory<TResult> _fac = new TaskFactory<TResult>();
        public new static TaskFactory<TResult> Factory { get { return _fac; } }
        internal Task() { }
        public Task(Func<TResult> function) : base(function, null, CancellationToken.None, 0) { }
        public Task(Func<TResult> function, CancellationToken cancellationToken) : base(function, null, cancellationToken, 0) { }
        public Task(Func<TResult> function, TaskCreationOptions creationOptions) : base(function, null, CancellationToken.None, creationOptions) { }
        public Task(Func<TResult> function, CancellationToken cancellationToken, TaskCreationOptions creationOptions) : base(function, null, cancellationToken, creationOptions) { }
        public Task(Func<object, TResult> function, object state) : base(function, state, CancellationToken.None, 0) { }
        internal Task(Func<object, TResult> function, object state, CancellationToken c, TaskCreationOptions o) : base(function, state, c, o) { }
        internal override void Call() { Func<TResult> f = _f as Func<TResult>; _r = f != null ? f() : ((Func<object, TResult>)_f)(_state); }
        // 이어 할 일은 잠금을 놓은 뒤에 돌아야 하므로, 자리만 먼저 맡고 끝낸다
        internal bool Give(TResult r) { lock (_l) { if (IsCompleted || _taken) return false; _taken = true; _r = r; } return End(TaskStatus.RanToCompletion, (List<Exception>)null, true); }
        public TResult Result { get { Wait(); return _r; } }
        public new TaskAwaiter<TResult> GetAwaiter() { return new TaskAwaiter<TResult>(this); }
        public new ConfiguredTaskAwaitable<TResult> ConfigureAwait(bool continueOnCapturedContext) { return new ConfiguredTaskAwaitable<TResult>(this, continueOnCapturedContext); }
        public Task(Func<object, TResult> function, object state, CancellationToken cancellationToken) : base(function, state, cancellationToken, 0) { }
        public Task(Func<object, TResult> function, object state, TaskCreationOptions creationOptions) : base(function, state, CancellationToken.None, creationOptions) { }
        public Task ContinueWith(Action<Task<TResult>> continuationAction, CancellationToken cancellationToken) { return ContinueWith(continuationAction, cancellationToken, 0, TaskScheduler.Current); }
        public Task ContinueWith(Action<Task<TResult>, object> continuationAction, object state) { return ContinueWith(continuationAction, state, CancellationToken.None, 0, TaskScheduler.Current); }
        public Task ContinueWith(Action<Task<TResult>, object> continuationAction, object state, CancellationToken cancellationToken) { return State(FollowA(() => continuationAction(this, state), cancellationToken, 0, TaskScheduler.Current), state); }
        public Task ContinueWith(Action<Task<TResult>, object> continuationAction, object state, TaskContinuationOptions continuationOptions) { return State(FollowA(() => continuationAction(this, state), CancellationToken.None, continuationOptions, TaskScheduler.Current), state); }
        public Task ContinueWith(Action<Task<TResult>, object> continuationAction, object state, TaskScheduler scheduler) { return State(FollowA(() => continuationAction(this, state), CancellationToken.None, 0, scheduler), state); }
        public Task ContinueWith(Action<Task<TResult>, object> continuationAction, object state, CancellationToken cancellationToken, TaskContinuationOptions continuationOptions, TaskScheduler scheduler) { return State(FollowA(() => continuationAction(this, state), cancellationToken, continuationOptions, scheduler), state); }
        public Task<TNew> ContinueWith<TNew>(Func<Task<TResult>, TNew> f, CancellationToken cancellationToken) { return ContinueWith(f, cancellationToken, 0, TaskScheduler.Current); }
        public Task<TNew> ContinueWith<TNew>(Func<Task<TResult>, TNew> f, TaskScheduler scheduler) { return ContinueWith(f, CancellationToken.None, 0, scheduler); }
        public Task<TNew> ContinueWith<TNew>(Func<Task<TResult>, object, TNew> f, object state) { return ContinueWith(f, state, CancellationToken.None, 0, TaskScheduler.Current); }
        public Task<TNew> ContinueWith<TNew>(Func<Task<TResult>, object, TNew> f, object state, CancellationToken cancellationToken) { return State(FollowT(() => f(this, state), cancellationToken, 0, TaskScheduler.Current), state); }
        public Task<TNew> ContinueWith<TNew>(Func<Task<TResult>, object, TNew> f, object state, TaskContinuationOptions continuationOptions) { return State(FollowT(() => f(this, state), CancellationToken.None, continuationOptions, TaskScheduler.Current), state); }
        public Task<TNew> ContinueWith<TNew>(Func<Task<TResult>, object, TNew> f, object state, TaskScheduler scheduler) { return State(FollowT(() => f(this, state), CancellationToken.None, 0, scheduler), state); }
        public Task<TNew> ContinueWith<TNew>(Func<Task<TResult>, object, TNew> f, object state, CancellationToken cancellationToken, TaskContinuationOptions continuationOptions, TaskScheduler scheduler) { return State(FollowT(() => f(this, state), cancellationToken, continuationOptions, scheduler), state); }
        public Task ContinueWith(Action<Task<TResult>> continuationAction) { return FollowA(() => continuationAction(this), CancellationToken.None, 0, TaskScheduler.Current); }
        public Task ContinueWith(Action<Task<TResult>> continuationAction, TaskContinuationOptions o) { return FollowA(() => continuationAction(this), CancellationToken.None, o, TaskScheduler.Current); }
        public Task ContinueWith(Action<Task<TResult>> continuationAction, TaskScheduler s) { return FollowA(() => continuationAction(this), CancellationToken.None, 0, s); }
        public Task ContinueWith(Action<Task<TResult>> continuationAction, CancellationToken c, TaskContinuationOptions o, TaskScheduler s) { return FollowA(() => continuationAction(this), c, o, s); }
        public Task<TNew> ContinueWith<TNew>(Func<Task<TResult>, TNew> f) { return FollowT(() => f(this), CancellationToken.None, 0, TaskScheduler.Current); }
        public Task<TNew> ContinueWith<TNew>(Func<Task<TResult>, TNew> f, TaskContinuationOptions o) { return FollowT(() => f(this), CancellationToken.None, o, TaskScheduler.Current); }
        public Task<TNew> ContinueWith<TNew>(Func<Task<TResult>, TNew> f, CancellationToken c, TaskContinuationOptions o, TaskScheduler s) { return FollowT(() => f(this), c, o, s); }
    }
    public class ConcurrentExclusiveSchedulerPair { class One : TaskScheduler { internal TaskScheduler B; internal ReaderWriterLock L; internal bool W; protected internal override void QueueTask(Task task) { ThreadPool.QueueUserWorkItem(_ => { if (W) L.AcquireWriterLock(-1); else L.AcquireReaderLock(-1); try { TryExecuteTask(task); } finally { if (W) L.ReleaseWriterLock(); else L.ReleaseReaderLock(); } }); } protected override bool TryExecuteTaskInline(Task task, bool was) { return false; } protected override IEnumerable<Task> GetScheduledTasks() { return new Task[0]; } } readonly One _r, _w; readonly TaskCompletionSource<int> _done = new TaskCompletionSource<int>(); public ConcurrentExclusiveSchedulerPair() : this(TaskScheduler.Default) { } public ConcurrentExclusiveSchedulerPair(TaskScheduler taskScheduler) { ReaderWriterLock l = new ReaderWriterLock(); _r = new One { B = taskScheduler, L = l }; _w = new One { B = taskScheduler, L = l, W = true }; } public ConcurrentExclusiveSchedulerPair(TaskScheduler taskScheduler, int maxConcurrencyLevel) : this(taskScheduler) { } public TaskScheduler ConcurrentScheduler { get { return _r; } } public TaskScheduler ExclusiveScheduler { get { return _w; } } public void Complete() { _done.TrySetResult(0); } public Task Completion { get { return _done.Task; } } }
    public class TaskFactory {
        public Task StartNew(Action<object> action, object state, CancellationToken cancellationToken, TaskCreationOptions creationOptions, TaskScheduler scheduler) { return Go(new Task(action, state, cancellationToken, creationOptions), scheduler); } public Task<R> StartNew<R>(Func<object, R> function, object state, CancellationToken cancellationToken, TaskCreationOptions creationOptions, TaskScheduler scheduler) { return Go(new Task<R>(function, state, cancellationToken, creationOptions), scheduler); } public Task<R> StartNew<R>(Func<object, R> function, object state, TaskCreationOptions creationOptions) { return Go(new Task<R>(function, state, _c, creationOptions), null); }
        public Task FromAsync<A>(Func<A, AsyncCallback, object, IAsyncResult> b, Action<IAsyncResult> e, A x, object s) { return FromAsync((c, o) => b(x, c, o), e, s); } public Task FromAsync<A, B>(Func<A, B, AsyncCallback, object, IAsyncResult> b, Action<IAsyncResult> e, A x, B y, object s) { return FromAsync((c, o) => b(x, y, c, o), e, s); } public Task FromAsync<A, B, C>(Func<A, B, C, AsyncCallback, object, IAsyncResult> b, Action<IAsyncResult> e, A x, B y, C z, object s) { return FromAsync((c, o) => b(x, y, z, c, o), e, s); }
        public Task<R> FromAsync<A, R>(Func<A, AsyncCallback, object, IAsyncResult> b, Func<IAsyncResult, R> e, A x, object s) { return FromAsync((c, o) => b(x, c, o), e, s); } public Task<R> FromAsync<A, B, R>(Func<A, B, AsyncCallback, object, IAsyncResult> b, Func<IAsyncResult, R> e, A x, B y, object s) { return FromAsync((c, o) => b(x, y, c, o), e, s); } public Task<R> FromAsync<A, B, C, R>(Func<A, B, C, AsyncCallback, object, IAsyncResult> b, Func<IAsyncResult, R> e, A x, B y, C z, object s) { return FromAsync((c, o) => b(x, y, z, c, o), e, s); } public Task FromAsync(IAsyncResult r, Action<IAsyncResult> e) { return FromAsync(r, x => { e(x); return 0; }); } public Task<R> FromAsync<R>(IAsyncResult r, Func<IAsyncResult, R> e) { return Task.Run(() => { if (!r.IsCompleted) r.AsyncWaitHandle.WaitOne(); return e(r); }); }
        public Task ContinueWhenAll<A>(Task<A>[] tasks, Action<Task<A>[]> f, CancellationToken c, TaskContinuationOptions o, TaskScheduler s) { return All(tasks).ContinueWith(x => f(tasks), c, o, s); } public Task ContinueWhenAll<A>(Task<A>[] tasks, Action<Task<A>[]> f, TaskContinuationOptions o) { return All(tasks).ContinueWith(x => f(tasks), _c, o, _s ?? TaskScheduler.Current); }

        CancellationToken _c; TaskCreationOptions _o; TaskScheduler _s;
        public TaskFactory() { }
        public TaskFactory(CancellationToken cancellationToken) { _c = cancellationToken; }
        public TaskFactory(TaskScheduler scheduler) { _s = scheduler; }
        public TaskFactory(TaskCreationOptions creationOptions, TaskContinuationOptions continuationOptions) { _o = creationOptions; }
        public TaskFactory(CancellationToken cancellationToken, TaskCreationOptions creationOptions, TaskContinuationOptions continuationOptions, TaskScheduler scheduler) { _c = cancellationToken; _o = creationOptions; _s = scheduler; }
        T Go<T>(T t, TaskScheduler s) where T : Task { t.Start(s ?? _s ?? TaskScheduler.Current); return t; }
        public Task StartNew(Action action) { return Go(new Task(action, _c, _o), null); }
        public Task StartNew(Action action, CancellationToken cancellationToken) { return Go(new Task(action, cancellationToken, _o), null); }
        public Task StartNew(Action action, TaskCreationOptions creationOptions) { return Go(new Task(action, _c, creationOptions), null); }
        public Task StartNew(Action action, CancellationToken cancellationToken, TaskCreationOptions creationOptions, TaskScheduler scheduler) { return Go(new Task(action, cancellationToken, creationOptions), scheduler); }
        public Task StartNew(Action<object> action, object state) { return Go(new Task(action, state, _c, _o), null); }
        public Task StartNew(Action<object> action, object state, CancellationToken cancellationToken) { return Go(new Task(action, state, cancellationToken, _o), null); }
        public Task StartNew(Action<object> action, object state, TaskCreationOptions creationOptions) { return Go(new Task(action, state, _c, creationOptions), null); }
        public Task<R> StartNew<R>(Func<R> function) { return Go(new Task<R>(function, _c, _o), null); }
        public Task<R> StartNew<R>(Func<R> function, CancellationToken cancellationToken) { return Go(new Task<R>(function, cancellationToken, _o), null); }
        public Task<R> StartNew<R>(Func<R> function, TaskCreationOptions creationOptions) { return Go(new Task<R>(function, _c, creationOptions), null); }
        public Task<R> StartNew<R>(Func<R> function, CancellationToken cancellationToken, TaskCreationOptions creationOptions, TaskScheduler scheduler) { return Go(new Task<R>(function, cancellationToken, creationOptions), scheduler); }
        public Task<R> StartNew<R>(Func<object, R> function, object state) { return Go(new Task<R>(function, state, _c, _o), null); }
        public Task<R> StartNew<R>(Func<object, R> function, object state, CancellationToken cancellationToken) { return Go(new Task<R>(function, state, cancellationToken, _o), null); }
        public Task<R> ContinueWhenAll<R>(Task[] tasks, Func<Task[], R> f) { Task all = new Task(() => { foreach (Task t in tasks) t.Quiet(-1, CancellationToken.None); }); all.Start(TaskScheduler.Default); return all.ContinueWith(x => f(tasks)); }
        public Task ContinueWhenAll(Task[] tasks, Action<Task[]> f) { return ContinueWhenAll(tasks, x => { f(x); return 0; }); }
        static Task All(Task[] tasks) { if (tasks == null) throw new ArgumentNullException("tasks"); if (tasks.Length == 0) throw new ArgumentException("The tasks argument contains no tasks.", "tasks"); Task all = new Task(() => { foreach (Task t in tasks) t.Quiet(-1, CancellationToken.None); }); all.Start(TaskScheduler.Default); return all; }
        public Task<R> ContinueWhenAll<R>(Task[] tasks, Func<Task[], R> f, CancellationToken c) { return ContinueWhenAll(tasks, f, c, 0, _s ?? TaskScheduler.Current); }
        public Task<R> ContinueWhenAll<R>(Task[] tasks, Func<Task[], R> f, TaskContinuationOptions o) { return ContinueWhenAll(tasks, f, _c, o, _s ?? TaskScheduler.Current); }
        public Task<R> ContinueWhenAll<R>(Task[] tasks, Func<Task[], R> f, CancellationToken c, TaskContinuationOptions o, TaskScheduler s) { return All(tasks).ContinueWith(x => f(tasks), c, o, s); }
        public Task ContinueWhenAll(Task[] tasks, Action<Task[]> f, CancellationToken c) { return ContinueWhenAll(tasks, f, c, 0, _s ?? TaskScheduler.Current); }
        public Task ContinueWhenAll(Task[] tasks, Action<Task[]> f, TaskContinuationOptions o) { return ContinueWhenAll(tasks, f, _c, o, _s ?? TaskScheduler.Current); }
        public Task ContinueWhenAll(Task[] tasks, Action<Task[]> f, CancellationToken c, TaskContinuationOptions o, TaskScheduler s) { return All(tasks).ContinueWith(x => f(tasks), c, o, s); }
        public Task<R> ContinueWhenAll<A, R>(Task<A>[] tasks, Func<Task<A>[], R> f) { return ContinueWhenAll(tasks, f, _c, 0, _s ?? TaskScheduler.Current); }
        public Task<R> ContinueWhenAll<A, R>(Task<A>[] tasks, Func<Task<A>[], R> f, CancellationToken c) { return ContinueWhenAll(tasks, f, c, 0, _s ?? TaskScheduler.Current); }
        public Task<R> ContinueWhenAll<A, R>(Task<A>[] tasks, Func<Task<A>[], R> f, TaskContinuationOptions o) { return ContinueWhenAll(tasks, f, _c, o, _s ?? TaskScheduler.Current); }
        public Task<R> ContinueWhenAll<A, R>(Task<A>[] tasks, Func<Task<A>[], R> f, CancellationToken c, TaskContinuationOptions o, TaskScheduler s) { return All(tasks).ContinueWith(x => f(tasks), c, o, s); }
        public Task ContinueWhenAll<A>(Task<A>[] tasks, Action<Task<A>[]> f) { return All(tasks).ContinueWith(x => f(tasks), _c, 0, _s ?? TaskScheduler.Current); }
        public Task ContinueWhenAll<A>(Task<A>[] tasks, Action<Task<A>[]> f, CancellationToken c) { return All(tasks).ContinueWith(x => f(tasks), c, 0, _s ?? TaskScheduler.Current); }
        public Task<R> ContinueWhenAny<R>(Task[] tasks, Func<Task, R> f) { return Task.WhenAny(tasks).ContinueWith(x => f(x.Result)); }
        public Task<R> ContinueWhenAny<R>(Task[] tasks, Func<Task, R> f, CancellationToken c) { return Task.WhenAny(tasks).ContinueWith(x => f(x.Result), c); }
        public Task ContinueWhenAny(Task[] tasks, Action<Task> f, CancellationToken c) { return Task.WhenAny(tasks).ContinueWith(x => f(x.Result), c); }
        public Task<R> ContinueWhenAny<A, R>(Task<A>[] tasks, Func<Task<A>, R> f) { return Task.WhenAny(tasks).ContinueWith(x => f(x.Result)); }
        public Task ContinueWhenAny<A>(Task<A>[] tasks, Action<Task<A>> f) { return Task.WhenAny(tasks).ContinueWith(x => f(x.Result)); }
        public CancellationToken CancellationToken { get { return _c; } }
        public TaskScheduler Scheduler { get { return _s; } }
        public TaskCreationOptions CreationOptions { get { return _o; } }
        public Task ContinueWhenAny(Task[] tasks, Action<Task> f) { return Task.WhenAny(tasks).ContinueWith(x => f(x.Result)); }
        public Task FromAsync(Func<AsyncCallback, object, IAsyncResult> begin, Action<IAsyncResult> end, object state) { return FromAsync(begin, r => { end(r); return 0; }, state); }
        public Task<R> FromAsync<R>(Func<AsyncCallback, object, IAsyncResult> begin, Func<IAsyncResult, R> end, object state) { TaskCompletionSource<R> t = new TaskCompletionSource<R>(state); begin(r => { try { t.TrySetResult(end(r)); } catch (Exception e) { t.TrySetException(e); } }, state); return t.Task; }
    }
    public class TaskFactory<R> {
        public Task<R> StartNew(Func<object, R> function, object state, CancellationToken cancellationToken, TaskCreationOptions creationOptions, TaskScheduler scheduler) { return _f.StartNew(function, state, cancellationToken, creationOptions, scheduler); } public Task<R> StartNew(Func<object, R> function, object state, CancellationToken cancellationToken) { return _f.StartNew(function, state, cancellationToken); } public Task<R> StartNew(Func<object, R> function, object state, TaskCreationOptions creationOptions) { return _f.StartNew(function, state, creationOptions); }
        public Task<R> FromAsync<A>(Func<A, AsyncCallback, object, IAsyncResult> b, Func<IAsyncResult, R> e, A x, object s) { return _f.FromAsync(b, e, x, s); } public Task<R> FromAsync<A, B>(Func<A, B, AsyncCallback, object, IAsyncResult> b, Func<IAsyncResult, R> e, A x, B y, object s) { return _f.FromAsync(b, e, x, y, s); } public Task<R> FromAsync<A, B, C>(Func<A, B, C, AsyncCallback, object, IAsyncResult> b, Func<IAsyncResult, R> e, A x, B y, C z, object s) { return _f.FromAsync(b, e, x, y, z, s); } public Task<R> FromAsync(IAsyncResult r, Func<IAsyncResult, R> e) { return _f.FromAsync(r, e); }
        readonly TaskFactory _f;
        public TaskFactory() { _f = new TaskFactory(); }
        public TaskFactory(CancellationToken cancellationToken) { _f = new TaskFactory(cancellationToken); }
        public TaskFactory(TaskScheduler scheduler) { _f = new TaskFactory(scheduler); }
        public TaskFactory(TaskCreationOptions creationOptions, TaskContinuationOptions continuationOptions) { _f = new TaskFactory(creationOptions, continuationOptions); }
        public TaskFactory(CancellationToken cancellationToken, TaskCreationOptions creationOptions, TaskContinuationOptions continuationOptions, TaskScheduler scheduler) { _f = new TaskFactory(cancellationToken, creationOptions, continuationOptions, scheduler); }
        public Task<R> StartNew(Func<R> function) { return _f.StartNew(function); }
        public Task<R> StartNew(Func<R> function, CancellationToken cancellationToken) { return _f.StartNew(function, cancellationToken); }
        public Task<R> StartNew(Func<R> function, TaskCreationOptions creationOptions) { return _f.StartNew(function, creationOptions); }
        public Task<R> StartNew(Func<R> function, CancellationToken cancellationToken, TaskCreationOptions creationOptions, TaskScheduler scheduler) { return _f.StartNew(function, cancellationToken, creationOptions, scheduler); }
        public Task<R> StartNew(Func<object, R> function, object state) { return _f.StartNew(function, state); }
        public Task<R> ContinueWhenAll(Task[] tasks, Func<Task[], R> f) { return _f.ContinueWhenAll(tasks, f); }
        public Task<R> ContinueWhenAll(Task[] tasks, Func<Task[], R> f, CancellationToken c) { return _f.ContinueWhenAll(tasks, f, c); }
        public Task<R> ContinueWhenAll<A>(Task<A>[] tasks, Func<Task<A>[], R> f) { return _f.ContinueWhenAll(tasks, f); }
        public Task<R> ContinueWhenAny(Task[] tasks, Func<Task, R> f) { return _f.ContinueWhenAny(tasks, f); }
        public Task<R> ContinueWhenAny<A>(Task<A>[] tasks, Func<Task<A>, R> f) { return _f.ContinueWhenAny(tasks, f); }
        public Task<R> FromAsync(Func<AsyncCallback, object, IAsyncResult> begin, Func<IAsyncResult, R> end, object state) { return _f.FromAsync(begin, end, state); }
    }
    public class TaskCompletionSource<TResult> {
        Task<TResult> _t = new Task<TResult>();
        public TaskCompletionSource() { }
        public TaskCompletionSource(object state) { _t._state = state; }
        public TaskCompletionSource(TaskCreationOptions creationOptions) { }
        public TaskCompletionSource(object state, TaskCreationOptions creationOptions) { _t._state = state; }
        public Task<TResult> Task { get { return _t; } }
        static void Must(bool ok) { if (!ok) throw new InvalidOperationException("An attempt was made to transition a task to a final state when it had already completed."); }
        public bool TrySetResult(TResult result) { return _t.Give(result); }
        public void SetResult(TResult result) { Must(TrySetResult(result)); }
        public bool TrySetException(Exception exception) { if (exception == null) throw new ArgumentNullException("exception"); return _t.End(TaskStatus.Faulted, exception); }
        public bool TrySetException(IEnumerable<Exception> exceptions) { return _t.End(TaskStatus.Faulted, new List<Exception>(exceptions)); }
        public void SetException(Exception exception) { Must(TrySetException(exception)); }
        public void SetException(IEnumerable<Exception> exceptions) { Must(TrySetException(exceptions)); }
        public bool TrySetCanceled() { return TrySetCanceled(CancellationToken.None); }
        public bool TrySetCanceled(CancellationToken cancellationToken) { if (_t.IsCompleted) return false; _t._token = cancellationToken; return _t.End(TaskStatus.Canceled, (Exception)null); }
        public void SetCanceled() { Must(TrySetCanceled()); }
    }
    public static class TaskExtensions {
        public static Task Unwrap(this Task<Task> task) { TaskCompletionSource<int> r = new TaskCompletionSource<int>(); Pass(task, r, () => { Task t = task._r; if (t == null) { r.TrySetCanceled(); return; } Pass(t, r, () => r.TrySetResult(0)); }); return r.Task; }
        public static Task<T> Unwrap<T>(this Task<Task<T>> task) { TaskCompletionSource<T> r = new TaskCompletionSource<T>(); Pass(task, r, () => { Task<T> t = task._r; if (t == null) { r.TrySetCanceled(); return; } Pass(t, r, () => r.TrySetResult(t._r)); }); return r.Task; }
        static void Pass<T>(Task t, TaskCompletionSource<T> r, Action ok) { Action a = () => { if (t.IsFaulted) r.TrySetException(t._bad); else if (t.IsCanceled) r.TrySetCanceled(t._token); else ok(); }; if (!t.Then(a)) a(); }
    }
    public class ParallelOptions { public ParallelOptions() { MaxDegreeOfParallelism = -1; } public int MaxDegreeOfParallelism { get; set; } public CancellationToken CancellationToken { get; set; } public TaskScheduler TaskScheduler { get; set; } }
    public class ParallelLoopState { internal bool _stop, _break; internal long _low = long.MaxValue; public bool IsStopped { get { return _stop; } } public bool ShouldExitCurrentIteration { get { return _stop || _break; } } public bool IsExceptional { get { return false; } } public long? LowestBreakIteration { get { return _break ? _low : (long?)null; } } public void Stop() { _stop = true; } public void Break() { _break = true; } }
    public struct ParallelLoopResult { internal bool _ok; internal long? _low; public bool IsCompleted { get { return _ok; } } public long? LowestBreakIteration { get { return _low; } } }
    public static class Parallel {
        public static ParallelLoopResult ForEach<TSource>(System.Collections.Concurrent.Partitioner<TSource> source, Action<TSource> body) { if (source == null) throw new ArgumentNullException("source"); return ForEach(source.GetDynamicPartitions(), null, (x, s) => body(x)); }
        public static ParallelLoopResult ForEach<TSource>(System.Collections.Concurrent.Partitioner<TSource> source, ParallelOptions parallelOptions, Action<TSource> body) { if (source == null) throw new ArgumentNullException("source"); return ForEach(source.GetDynamicPartitions(), parallelOptions, (x, s) => body(x)); }
        public static ParallelLoopResult ForEach<TSource>(System.Collections.Concurrent.Partitioner<TSource> source, Action<TSource, ParallelLoopState> body) { if (source == null) throw new ArgumentNullException("source"); return ForEach(source.GetDynamicPartitions(), null, body); }

        /// next가 거짓을 낼 때까지 여러 일꾼이 하나씩 가져가 한다
        static ParallelLoopResult Loop<T>(Func<StrongBox<T>, bool> next, Action<T, ParallelLoopState> body, ParallelOptions o, Func<T, long> at) {
            ParallelLoopState s = new ParallelLoopState();
            int n = o == null || o.MaxDegreeOfParallelism <= 0 ? Environment.ProcessorCount : Math.Min(o.MaxDegreeOfParallelism, 32);
            List<Exception> bad = new List<Exception>(); object l = new object();
            Action work = () => {
                StrongBox<T> b = new StrongBox<T>();
                while (!s._stop && !s._break) {
                    if (o != null) o.CancellationToken.ThrowIfCancellationRequested();
                    lock (l) if (bad.Count > 0 || !next(b)) return;
                    try { body(b.Value, s); } catch (Exception e) { lock (l) bad.Add(e); return; }
                    if (s._break) lock (l) s._low = Math.Min(s._low, at(b.Value));
                }
            };
            Task[] t = new Task[Math.Max(0, n - 1)];
            for (int i = 0; i < t.Length; i++) t[i] = Task.Run(work);
            try { work(); } finally { foreach (Task x in t) x.Quiet(-1, CancellationToken.None); }
            if (bad.Count > 0) throw new AggregateException(bad);
            ParallelLoopResult r; r._ok = !s._stop && !s._break; r._low = s.LowestBreakIteration;
            return r;
        }
        public static ParallelLoopResult For(long from, long to, Action<long, ParallelLoopState> body) { return For(from, to, null, body); }
        public static ParallelLoopResult For(long from, long to, ParallelOptions o, Action<long> body) { return For(from, to, o, (i, s) => body(i)); }
        public static ParallelLoopResult For(long from, long to, ParallelOptions o, Action<long, ParallelLoopState> body) { long i = from; return Loop<long>(b => { if (i >= to) return false; b.Value = i++; return true; }, body, o, x => x); }
        public static ParallelLoopResult ForEach<T>(IEnumerable<T> source, Action<T, ParallelLoopState, long> body) { return ForEach(source, null, body); }
        public static ParallelLoopResult ForEach<T>(IEnumerable<T> source, ParallelOptions o, Action<T, ParallelLoopState, long> body) {
            if (source == null) throw new ArgumentNullException("source");
            long n = 0;
            using (IEnumerator<T> e = source.GetEnumerator()) return Loop<KeyValuePair<long, T>>(b => { if (!e.MoveNext()) return false; b.Value = new KeyValuePair<long, T>(n++, e.Current); return true; }, (x, s) => body(x.Value, s, x.Key), o, x => x.Key);
        }
        public static ParallelLoopResult For(int fromInclusive, int toExclusive, Action<int> body) { return For(fromInclusive, toExclusive, null, (i, s) => body(i)); }
        public static ParallelLoopResult For(int fromInclusive, int toExclusive, ParallelOptions parallelOptions, Action<int> body) { return For(fromInclusive, toExclusive, parallelOptions, (i, s) => body(i)); }
        public static ParallelLoopResult For(int fromInclusive, int toExclusive, Action<int, ParallelLoopState> body) { return For(fromInclusive, toExclusive, null, body); }
        public static ParallelLoopResult For(int fromInclusive, int toExclusive, ParallelOptions parallelOptions, Action<int, ParallelLoopState> body) { int i = fromInclusive; return Loop<int>(b => { if (i >= toExclusive) return false; b.Value = i++; return true; }, body, parallelOptions, x => x); }
        public static ParallelLoopResult For(long fromInclusive, long toExclusive, Action<long> body) { long i = fromInclusive; return Loop<long>(b => { if (i >= toExclusive) return false; b.Value = i++; return true; }, (x, s) => body(x), null, x => x); }
        public static ParallelLoopResult For<L>(int fromInclusive, int toExclusive, Func<L> localInit, Func<int, ParallelLoopState, L, L> body, Action<L> localFinally) {
            ThreadLocal<StrongBox<L>> v = new ThreadLocal<StrongBox<L>>(() => new StrongBox<L>(localInit()), true);
            ParallelLoopResult r = For(fromInclusive, toExclusive, null, (i, s) => { v.Value.Value = body(i, s, v.Value.Value); });
            foreach (StrongBox<L> b in v.Values) localFinally(b.Value);
            return r;
        }
        public static ParallelLoopResult ForEach<T>(IEnumerable<T> source, Action<T> body) { return ForEach(source, null, (x, s) => body(x)); }
        public static ParallelLoopResult ForEach<T>(IEnumerable<T> source, ParallelOptions parallelOptions, Action<T> body) { return ForEach(source, parallelOptions, (x, s) => body(x)); }
        public static ParallelLoopResult ForEach<T>(IEnumerable<T> source, Action<T, ParallelLoopState> body) { return ForEach(source, null, body); }
        public static ParallelLoopResult ForEach<T>(IEnumerable<T> source, ParallelOptions parallelOptions, Action<T, ParallelLoopState> body) { if (source == null) throw new ArgumentNullException("source"); using (IEnumerator<T> e = source.GetEnumerator()) return Loop<T>(b => { if (!e.MoveNext()) return false; b.Value = e.Current; return true; }, body, parallelOptions, x => 0); }
        public static void Invoke(params Action[] actions) { ForEach(actions, a => a()); }
        public static void Invoke(ParallelOptions parallelOptions, params Action[] actions) { ForEach(actions, parallelOptions, a => a()); }
    }
}
namespace System.Runtime.CompilerServices {
    using System.Threading;
    using System.Threading.Tasks;
    public interface INotifyCompletion { void OnCompleted(Action continuation); }
    public interface ICriticalNotifyCompletion : INotifyCompletion { void UnsafeOnCompleted(Action continuation); }
    public interface IAsyncStateMachine { void MoveNext(); void SetStateMachine(IAsyncStateMachine stateMachine); }
    static class Await {
        /// 끝나면 이어 한다. 창 프로그램처럼 정해진 스레드가 있으면 그리로 돌아간다
        internal static void On(Task t, Action a, bool back) {
            SynchronizationContext c = back ? SynchronizationContext.Current : null;
            ExecutionContext x = ExecutionContext.Now;
            Action go = () => { if (c != null) { c.Post(o => a(), null); return; } ExecutionContext old = ExecutionContext.Now; ExecutionContext.Now = x; try { a(); } finally { ExecutionContext.Now = old; } };
            if (!t.Then(go)) if (c != null) go(); else ThreadPool.Put(go);
        }
    }
    public struct TaskAwaiter : ICriticalNotifyCompletion {
        Task _t; internal TaskAwaiter(Task t) { _t = t; }
        public bool IsCompleted { get { return _t.IsCompleted; } }
        public void OnCompleted(Action continuation) { Await.On(_t, continuation, true); }
        public void UnsafeOnCompleted(Action continuation) { Await.On(_t, continuation, true); }
        public void GetResult() { _t.Unwrap_(); }
    }
    public struct TaskAwaiter<TResult> : ICriticalNotifyCompletion {
        Task<TResult> _t; internal TaskAwaiter(Task<TResult> t) { _t = t; }
        public bool IsCompleted { get { return _t.IsCompleted; } }
        public void OnCompleted(Action continuation) { Await.On(_t, continuation, true); }
        public void UnsafeOnCompleted(Action continuation) { Await.On(_t, continuation, true); }
        public TResult GetResult() { _t.Unwrap_(); return _t._r; }
    }
    public struct ConfiguredTaskAwaitable {
        ConfiguredTaskAwaiter _a; internal ConfiguredTaskAwaitable(Task t, bool back) { _a = new ConfiguredTaskAwaiter(t, back); }
        public ConfiguredTaskAwaiter GetAwaiter() { return _a; }
        public struct ConfiguredTaskAwaiter : ICriticalNotifyCompletion {
            Task _t; bool _b; internal ConfiguredTaskAwaiter(Task t, bool back) { _t = t; _b = back; }
            public bool IsCompleted { get { return _t.IsCompleted; } }
            public void OnCompleted(Action continuation) { Await.On(_t, continuation, _b); }
            public void UnsafeOnCompleted(Action continuation) { Await.On(_t, continuation, _b); }
            public void GetResult() { _t.Unwrap_(); }
        }
    }
    public struct ConfiguredTaskAwaitable<TResult> {
        ConfiguredTaskAwaiter _a; internal ConfiguredTaskAwaitable(Task<TResult> t, bool back) { _a = new ConfiguredTaskAwaiter(t, back); }
        public ConfiguredTaskAwaiter GetAwaiter() { return _a; }
        public struct ConfiguredTaskAwaiter : ICriticalNotifyCompletion {
            Task<TResult> _t; bool _b; internal ConfiguredTaskAwaiter(Task<TResult> t, bool back) { _t = t; _b = back; }
            public bool IsCompleted { get { return _t.IsCompleted; } }
            public void OnCompleted(Action continuation) { Await.On(_t, continuation, _b); }
            public void UnsafeOnCompleted(Action continuation) { Await.On(_t, continuation, _b); }
            public TResult GetResult() { _t.Unwrap_(); return _t._r; }
        }
    }
    public struct YieldAwaitable {
        public YieldAwaiter GetAwaiter() { return default(YieldAwaiter); }
        public struct YieldAwaiter : ICriticalNotifyCompletion { public bool IsCompleted { get { return false; } } public void OnCompleted(Action continuation) { Await.On(Task.CompletedTask, continuation, true); } public void UnsafeOnCompleted(Action continuation) { OnCompleted(continuation); } public void GetResult() { } }
    }
    /// 세 가지 만들개가 함께 쓰는 속. 처음 멈출 때 상태 기계를 물건으로 옮겨 놓는다
    struct Core_ {
        IAsyncStateMachine _m; Action _go;
        internal void Set(IAsyncStateMachine m) { _m = m; }
        internal Action Move<S>(ref S s) where S : IAsyncStateMachine { if (_m == null) { IAsyncStateMachine b = s; b.SetStateMachine(b); _m = b; } return _go ?? (_go = _m.MoveNext); }
    }
    public struct AsyncVoidMethodBuilder {
        Core_ _c; SynchronizationContext _s;
        public static AsyncVoidMethodBuilder Create() { AsyncVoidMethodBuilder b = default(AsyncVoidMethodBuilder); b._s = SynchronizationContext.Current; if (b._s != null) b._s.OperationStarted(); return b; }
        public void Start<S>(ref S stateMachine) where S : IAsyncStateMachine { stateMachine.MoveNext(); }
        public void SetStateMachine(IAsyncStateMachine stateMachine) { _c.Set(stateMachine); }
        public void SetResult() { if (_s != null) _s.OperationCompleted(); }
        public void SetException(Exception exception) { ExceptionDispatchInfo d = ExceptionDispatchInfo.Capture(exception); if (_s != null) { _s.Post(x => d.Throw(), null); _s.OperationCompleted(); } else ThreadPool.Put(() => d.Throw()); }
        public void AwaitOnCompleted<A, S>(ref A awaiter, ref S stateMachine) where A : INotifyCompletion where S : IAsyncStateMachine { awaiter.OnCompleted(_c.Move(ref stateMachine)); }
        public void AwaitUnsafeOnCompleted<A, S>(ref A awaiter, ref S stateMachine) where A : ICriticalNotifyCompletion where S : IAsyncStateMachine { awaiter.UnsafeOnCompleted(_c.Move(ref stateMachine)); }
    }
    public struct AsyncTaskMethodBuilder {
        AsyncTaskMethodBuilder<int> _b;
        public static AsyncTaskMethodBuilder Create() { return default(AsyncTaskMethodBuilder); }
        public Task Task { get { return _b.Task; } }
        public void Start<S>(ref S stateMachine) where S : IAsyncStateMachine { stateMachine.MoveNext(); }
        public void SetStateMachine(IAsyncStateMachine stateMachine) { _b.SetStateMachine(stateMachine); }
        public void SetResult() { _b.SetResult(0); }
        public void SetException(Exception exception) { _b.SetException(exception); }
        public void AwaitOnCompleted<A, S>(ref A awaiter, ref S stateMachine) where A : INotifyCompletion where S : IAsyncStateMachine { _b.AwaitOnCompleted(ref awaiter, ref stateMachine); }
        public void AwaitUnsafeOnCompleted<A, S>(ref A awaiter, ref S stateMachine) where A : ICriticalNotifyCompletion where S : IAsyncStateMachine { _b.AwaitUnsafeOnCompleted(ref awaiter, ref stateMachine); }
    }
    public struct AsyncTaskMethodBuilder<TResult> {
        Task<TResult> _t; Core_ _c;
        public static AsyncTaskMethodBuilder<TResult> Create() { return default(AsyncTaskMethodBuilder<TResult>); }
        public Task<TResult> Task { get { return _t ?? (_t = new Task<TResult>()); } }
        public void Start<S>(ref S stateMachine) where S : IAsyncStateMachine { stateMachine.MoveNext(); }
        public void SetStateMachine(IAsyncStateMachine stateMachine) { _c.Set(stateMachine); }
        public void SetResult(TResult result) { Task.Give(result); }
        public void SetException(Exception exception) { OperationCanceledException c = exception as OperationCanceledException; if (c != null) Task._token = c.CancellationToken; Task.End(c != null ? TaskStatus.Canceled : TaskStatus.Faulted, exception); }
        // 할 일 물건은 상태 기계를 옮기기 전에 만들어 둬야 옮긴 쪽과 원래 쪽이 같은 것을 본다
        public void AwaitOnCompleted<A, S>(ref A awaiter, ref S stateMachine) where A : INotifyCompletion where S : IAsyncStateMachine { Task<TResult> t = Task; awaiter.OnCompleted(_c.Move(ref stateMachine)); }
        public void AwaitUnsafeOnCompleted<A, S>(ref A awaiter, ref S stateMachine) where A : ICriticalNotifyCompletion where S : IAsyncStateMachine { Task<TResult> t = Task; awaiter.UnsafeOnCompleted(_c.Move(ref stateMachine)); }
    }
}
namespace System.Runtime.Remoting.Messaging {
    /// 대리자의 BeginInvoke가 돌려주는 것. 인자를 싸고 푸는 일은 본체가 한다(core/src/il/call.rs later)
    public class AsyncResult : IAsyncResult {
        Delegate _d; object[] _a; object _r, _state; Exception _e; bool _done, _ended; System.Threading.ManualResetEvent _ev;
        internal static AsyncResult Begin(Delegate d, object[] args, AsyncCallback callback, object state) {
            if (d.GetInvocationList().Length > 1) throw new ArgumentException("The delegate must have only one target.");
            AsyncResult r = new AsyncResult(); r._d = d; r._a = args; r._state = state;
            System.Threading.ThreadPool.QueueUserWorkItem(o => {
                try { r._r = d.DynamicInvoke(args); }
                catch (System.Reflection.TargetInvocationException e) { r._e = e.InnerException; }
                catch (Exception e) { r._e = e; }
                lock (r._a) { r._done = true; if (r._ev != null) r._ev.Set(); System.Threading.Monitor.PulseAll(r._a); }
                if (callback != null) callback(r);
            });
            return r;
        }
        internal static object[] Wait(IAsyncResult a) {
            AsyncResult r = a as AsyncResult;
            if (r == null) throw new InvalidOperationException("The IAsyncResult object provided does not match this delegate.");
            if (r._ended) throw new InvalidOperationException("EndInvoke can only be called once for each asynchronous operation.");
            lock (r._a) while (!r._done) System.Threading.Monitor.Wait(r._a);
            r._ended = true;
            if (r._e != null) System.Runtime.ExceptionServices.ExceptionDispatchInfo.Capture(r._e).Throw();
            return r._a;
        }
        internal static T End<T>(IAsyncResult a) { object v = ((AsyncResult)a)._r; return v == null ? default(T) : (T)v; }
        public virtual object AsyncDelegate { get { return _d; } }
        public virtual object AsyncState { get { return _state; } }
        public virtual System.Threading.WaitHandle AsyncWaitHandle { get { lock (_a) return _ev ?? (_ev = new System.Threading.ManualResetEvent(_done)); } }
        public virtual bool CompletedSynchronously { get { return false; } }
        public virtual bool IsCompleted { get { return _done; } }
        public bool EndInvokeCalled { get { return _ended; } set { _ended = value; } }
    }
}
