// 스레드, 잠금, 작업(Task), async, 시계
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Threading;
using System.Threading.Tasks;

class Buffer<T> {
    Queue<T> _q = new Queue<T>(); int _max; public Buffer(int n) { _max = n; }
    public void Put(T t) { lock (_q) { while (_q.Count >= _max) Monitor.Wait(_q); _q.Enqueue(t); Monitor.PulseAll(_q); } }
    public T Take() { lock (_q) { while (_q.Count == 0) Monitor.Wait(_q); T t = _q.Dequeue(); Monitor.PulseAll(_q); return t; } }
}
class P {
    static int _n; static long _l; static object _k = new object(); [ThreadStatic] static int _own; static volatile bool _stop;
    static void Threads() {
        var ts = new List<Thread>(); for (int i = 0; i < 4; i++) { var t = new Thread(() => { for (int j = 0; j < 2000; j++) { lock (_k) _n++; Interlocked.Increment(ref _l); _own++; } lock (_k) Console.Write(_own + " "); }); t.Start(); ts.Add(t); } foreach (var t in ts) t.Join(); Console.WriteLine(_n + " " + _l + " " + _own);
        var b = new Buffer<int>(3); long sum = 0; var pr = new Thread(o => { for (int i = 1; i <= (int)o; i++) b.Put(i); b.Put(-1); }); var co = new Thread(() => { int v; while ((v = b.Take()) != -1) sum += v; }); co.Start(); pr.Start(500); pr.Join(); co.Join(); Console.WriteLine(sum);
        var ev = new ManualResetEvent(false); var au = new AutoResetEvent(false); var th = new Thread(() => { ev.WaitOne(); Console.Write("go "); au.Set(); }) { Name = "worker", IsBackground = true }; th.Start(); Thread.Sleep(20); Console.Write(th.IsAlive + th.Name + " "); ev.Set(); au.WaitOne(); th.Join(); Console.WriteLine(th.IsAlive + " " + au.WaitOne(10) + " " + th.ThreadState);
        var sem = new SemaphoreSlim(2); int most = 0, now = 0; var w = Enumerable.Range(0, 6).Select(_ => new Thread(() => { sem.Wait(); int c = Interlocked.Increment(ref now); lock (_k) most = Math.Max(most, c); Thread.Sleep(5); Interlocked.Decrement(ref now); sem.Release(); })).ToList(); w.ForEach(x => x.Start()); w.ForEach(x => x.Join()); Console.WriteLine(most <= 2 ? "sem ok" : "sem bad");
        var spin = new Thread(() => { int c = 0; while (!_stop) c++; }); spin.Start(); Thread.Sleep(10); _stop = true; spin.Join(); try { Monitor.Exit(_k); } catch (SynchronizationLockException e) { Console.WriteLine(e.GetType().Name); } bool got = false; Monitor.TryEnter(_k, 0, ref got); Console.WriteLine(got + " " + Monitor.IsEntered(_k)); Monitor.Exit(_k);
        var rw = new ReaderWriterLockSlim(); rw.EnterReadLock(); Console.Write(rw.IsReadLockHeld); rw.ExitReadLock(); rw.EnterWriteLock(); Console.WriteLine(rw.IsWriteLockHeld); rw.ExitWriteLock(); var cd = new CountdownEvent(3); for (int i = 0; i < 3; i++) ThreadPool.QueueUserWorkItem(_ => cd.Signal()); cd.Wait(); Console.WriteLine(cd.IsSet); int ticks = 0; var done = new ManualResetEvent(false); using (new Timer(_ => { if (++ticks == 3) done.Set(); }, null, 0, 5)) done.WaitOne(); Console.WriteLine(ticks >= 3); int iv = 5; Console.WriteLine(Interlocked.CompareExchange(ref iv, 9, 5) + " " + iv + " " + Interlocked.Exchange(ref iv, 1) + " " + Interlocked.Add(ref iv, 4)); var mx = new Mutex(false, "zh_test_mutex"); mx.WaitOne(); mx.ReleaseMutex(); Console.WriteLine(WaitHandle.WaitAny(new WaitHandle[] { new ManualResetEvent(false), new ManualResetEvent(true) }) + " " + new Lazy<int>(() => 3).Value);
    }
    delegate long Rf(int a, ref int b, out string c); static long Twist(int a, ref int b, out string c) { b += a; c = "out" + b; return a * 100L; }
    static async Task<int> Slow(int ms, int v) { await Task.Delay(ms); return v; }
    static async Task Chain() { Console.Write("a "); await Task.Yield(); Console.Write("b "); int x = await Slow(5, 4) + await Slow(1, 3); Console.Write(x + " "); try { await Bad(); } catch (InvalidOperationException e) { Console.Write(e.Message + " "); } finally { await Task.Delay(1); Console.WriteLine("fin"); } }
    static async Task Bad() { await Task.Delay(1); throw new InvalidOperationException("bad!"); }
    static async Task<string> Nest(int n) { return n == 0 ? "." : n + await Nest(n - 1); }
    static async void Fire(TaskCompletionSource<int> s) { await Task.Delay(2); s.SetResult(11); }
    static void Tasks() {
        var t = Task.Run(() => 6 * 7); Console.WriteLine(t.Result + " " + t.Status + " " + t.IsCompleted); Chain().Wait(); Console.WriteLine(Nest(5).Result); var all = Task.WhenAll(Slow(9, 1), Slow(3, 2), Slow(6, 3)); Console.WriteLine(string.Join(",", all.Result)); Console.WriteLine(Task.WhenAny(Slow(200, 1), Slow(1, 2)).Result.Result);
        var s = new TaskCompletionSource<int>(); Fire(s); Console.WriteLine(s.Task.Result); try { Task.Run(() => { throw new ArgumentException("in task"); }).Wait(); } catch (AggregateException e) { Console.WriteLine(e.InnerExceptions.Count + " " + e.InnerException.GetType().Name + " " + e.Flatten().InnerException.Message); } var f = Task.Factory.StartNew(() => 1).ContinueWith(x => x.Result + 1).ContinueWith(x => x.Result * 10); Console.WriteLine(f.Result);
        var cts = new CancellationTokenSource(); var lng = Task.Run(async () => { while (true) { cts.Token.ThrowIfCancellationRequested(); await Task.Delay(2); } }, cts.Token); cts.CancelAfter(10); try { lng.Wait(); } catch (AggregateException e) { Console.WriteLine(e.InnerException is OperationCanceledException); } Console.WriteLine(lng.IsCanceled + " " + lng.Status); int[] sq = new int[50]; Parallel.For(0, 50, i => sq[i] = i * i); Console.WriteLine(sq.Sum()); int tot = 0; Parallel.ForEach(Enumerable.Range(1, 100), x => Interlocked.Add(ref tot, x)); Console.WriteLine(tot); Parallel.Invoke(() => Interlocked.Increment(ref tot), () => Interlocked.Increment(ref tot)); Console.WriteLine(tot); Func<int, int> d = x => x + 1; var ar = d.BeginInvoke(5, null, null); Console.WriteLine(d.EndInvoke(ar)); Rf rf = Twist; int rx = 4; string ry; bool cbk = false; var fin = new ManualResetEvent(false); var r2 = rf.BeginInvoke(1, ref rx, out ry, x => { cbk = x.AsyncState.Equals("st"); fin.Set(); }, "st"); Console.WriteLine(rf.EndInvoke(ref rx, out ry, r2) + " " + rx + ry); fin.WaitOne(); Console.WriteLine(cbk); Action bad = () => { throw new Exception("async bad"); }; try { bad.EndInvoke(bad.BeginInvoke(null, null)); } catch (Exception e) { Console.WriteLine(e.Message); }
        Console.WriteLine(Task.FromResult(5).Result + " " + Task.CompletedTask.IsCompleted + " " + Task.FromException<int>(new Exception("x")).IsFaulted); var al = new AsyncLocal<int> { Value = 3 }; Console.WriteLine(Task.Run(() => al.Value).Result); var ti = Task.Factory.StartNew(() => { Task.Factory.StartNew(() => Thread.Sleep(5), TaskCreationOptions.AttachedToParent); }); ti.Wait(); Console.WriteLine(ti.Status);
    }
    static void Main() {
        Threads(); Tasks(); var w = Stopwatch.StartNew(); Thread.Sleep(30); w.Stop(); Console.WriteLine(w.ElapsedMilliseconds >= 29 && w.Elapsed.TotalSeconds < 5); var a = DateTime.UtcNow; Thread.Sleep(15); Console.WriteLine((DateTime.UtcNow - a).TotalMilliseconds >= 10);
        new Thread(() => { Thread.Sleep(30); Console.WriteLine("last"); }).Start(); new Thread(() => { Thread.Sleep(9999999); }) { IsBackground = true }.Start(); Console.WriteLine("main ends");
    }
}
