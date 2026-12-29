using System;
using System.Collections;
using System.Collections.Generic;
using System.Collections.Specialized;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.Serialization;
using System.Text;
using System.Threading;
using System.Threading.Tasks;

// 자주는 안 쓰지만 진짜 프로그램이 부르는 것들
class Watched : CollectionBase {
    public string log = "";
    protected override void OnInsert(int i, object v) { log += "+" + i + v; if (v is int) throw new ArgumentException("no ints"); }
    protected override void OnInsertComplete(int i, object v) { log += "!"; }
    protected override void OnRemove(int i, object v) { log += "-" + i + v; }
    protected override void OnSet(int i, object a, object b) { log += "=" + a + b; }
    protected override void OnClear() { log += "0"; }
}
class Book : DictionaryBase {
    public string log = "";
    protected override void OnInsert(object k, object v) { log += "+" + k; }
    protected override void OnRemove(object k, object v) { log += "-" + k + v; }
    protected override void OnSet(object k, object a, object b) { log += "=" + k + (a ?? "null") + b; }
    protected override void OnValidate(object k, object v) { if (v == null) throw new ArgumentNullException("v"); }
}
static class T {
    static int n;
    static void P(object o) { Console.WriteLine((++n) + " " + (o is IFormattable ? ((IFormattable)o).ToString(null, CultureInfo.InvariantCulture) : o ?? "null")); }
    static void E(Action a) { try { a(); P("fine"); } catch (Exception e) { P(e.GetType().Name); } }

    static void Lists() {
        ArrayList a = ArrayList.Synchronized(new ArrayList { 3, 1, 2 });
        P(a.IsSynchronized); a.Sort(); P(string.Join(",", a.ToArray())); a.Insert(1, 9); a.RemoveAt(0); P(a.IndexOf(9) + " " + a.Count);
        ArrayList f = ArrayList.FixedSize(new ArrayList { 1, 2 }); f[0] = 5; P(f[0]); P(f.IsFixedSize); E(() => f.Add(1));
        ArrayList r = ArrayList.ReadOnly(a); P(r.IsReadOnly); E(() => r[0] = 1); E(() => r.Clear());
        Hashtable h = Hashtable.Synchronized(new Hashtable()); h["a"] = 1; h.Add("b", 2); P(h.Count + " " + h["b"] + h.IsSynchronized + h.ContainsKey("z"));
        Queue q = Queue.Synchronized(new Queue(new[] { 1, 2, 3 })); P(q.Dequeue()); P(q.Count); Stack s = Stack.Synchronized(new Stack(new[] { 1, 2, 3 })); P(s.Pop()); P(s.Peek());
        Watched w = new Watched(); IList l = w; l.Add("a"); l.Add("b"); l[0] = "c"; l.RemoveAt(1); E(() => l.Add(1)); P(l.Count); w.Clear(); P(w.log);
        Book b = new Book(); IDictionary d = b; d.Add("x", 1); d["x"] = 2; d["y"] = 3; d.Remove("x"); E(() => d["z"] = null); P(b.log + " " + d.Count);
        SortedList sl = new SortedList { { "b", 1 }, { "a", 2 } }; P(sl.GetKey(0)); P(sl.GetByIndex(1)); P(sl.IndexOfKey("b") + " " + sl.IndexOfValue(2)); sl.SetByIndex(0, 7); P(sl["a"]); sl.RemoveAt(0); P(sl.Count);
        List<int> g = new List<int> { 1, 5, 3, 5, 2 }; P(g.LastIndexOf(5)); P(g.LastIndexOf(5, 2)); P(g.FindLastIndex(x => x > 2)); P(g.FindLastIndex(2, x => x == 5)); P(g.LastIndexOf(9));
        int[] v = { 4, 8, 4, 1 }; P(Array.LastIndexOf(v, 4)); P(Array.LastIndexOf(v, 4, 1)); P(Array.FindLastIndex(v, x => x == 8)); P(v.GetValue(1L)); v.SetValue(6, 3L); P(v[3]);
        P(new ArraySegment<int>(v, 1, 2) == new ArraySegment<int>(v, 1, 2)); P(new ArraySegment<int>(v, 1, 2).Equals(new ArraySegment<int>(v, 0, 2)));
        P(new CaseInsensitiveComparer(CultureInfo.InvariantCulture).Compare("AB", "ab"));
    }
    static void Texts() {
        StringBuilder b = new StringBuilder("ab"); b.Insert(1, 5).Insert(0, true).Insert(2, 'x').Insert(0, "yo", 2).Insert(1, 1.5); P(b); P(new StringBuilder().AppendFormat("{0}-{1}-{2}", 1, 2, 3));
        char[] c = new char[8]; P(Convert.ToBase64CharArray(new byte[] { 1, 2, 3, 4 }, 0, 4, c, 0) + new string(c));
        StringInfo i = new StringInfo("e\u0301a가"); P(i.LengthInTextElements); P(i.SubstringByTextElements(1)); P(string.Join(",", StringInfo.ParseCombiningCharacters("e\u0301a가")));
        TextElementEnumerator t = StringInfo.GetTextElementEnumerator("a\ud83d\ude00b"); string s = ""; while (t.MoveNext()) s += t.ElementIndex + ":" + t.GetTextElement().Length + " "; P(s);
        CompareInfo ci = CultureInfo.InvariantCulture.CompareInfo; P(ci.IndexOf("hello World", "wor", CompareOptions.IgnoreCase)); P(ci.IsPrefix("ABC", "ab", CompareOptions.IgnoreCase)); P(ci.IsSuffix("ABC", "bc")); P(ci.LastIndexOf("abab", "AB", CompareOptions.OrdinalIgnoreCase));
        SortKey x = ci.GetSortKey("apple"), y = ci.GetSortKey("banana"); P(Math.Sign(SortKey.Compare(x, y))); P(x.OriginalString); P(x.Equals(ci.GetSortKey("apple")));
        Encoder en = Encoding.UTF8.GetEncoder(); byte[] o = new byte[16]; int k = en.GetBytes(new[] { '\ud83d' }, 0, 1, o, 0, false); P(k); k = en.GetBytes(new[] { '\ude00' }, 0, 1, o, 0, true); P(BitConverter.ToString(o, 0, k));
        int cu, bu; bool done; en.Convert("가나다".ToCharArray(), 0, 3, o, 0, 7, true, out cu, out bu, out done); P(cu + " " + bu + " " + done);
        Decoder de = Encoding.UTF8.GetDecoder(); char[] w = new char[4]; int bi; de.Convert(new byte[] { 0xEA, 0xB0 }, 0, 2, w, 0, 4, false, out bi, out cu, out done); P(bi + " " + cu); de.Convert(new byte[] { 0x80 }, 0, 1, w, 0, 4, true, out bi, out cu, out done); P(bi + " " + cu + w[0]);
        P(Encoding.UTF8.IsAlwaysNormalized());
    }
    static void Times() {
        CultureInfo v = CultureInfo.InvariantCulture; TimeSpan t;
        P(TimeSpan.ParseExact("12-34", @"hh\-mm", v, TimeSpanStyles.AssumeNegative)); P(TimeSpan.TryParseExact("5:06", new[] { "ss", @"h\:mm" }, v, out t)); P(t);
        DateTime d = new DateTime(2024, 2, 29, 13, 5, 9, new GregorianCalendar()); P(d.GetDateTimeFormats('s')[0]); P(d.GetDateTimeFormats('d', v)[0]);
        Calendar c = v.Calendar; P(c.GetWeekOfYear(d, CalendarWeekRule.FirstFourDayWeek, DayOfWeek.Monday)); P(c.AddMonths(d, 12).ToString("s")); P(c.GetDaysInYear(2024)); P(c.IsLeapDay(2024, 2, 29)); P(c.ToFourDigitYear(29)); P(c.GetDayOfYear(d));
        P(TimeZoneInfo.ConvertTimeBySystemTimeZoneId(new DateTime(2024, 1, 1, 0, 0, 0, DateTimeKind.Utc), "UTC").ToString("s"));
    }
    static void Tasks() {
        Task<int> a = Task.Factory.StartNew(() => 4);
        P(a.ContinueWith((x, s) => x.Result + (int)s, (object)3).Result); Task z = a.ContinueWith((x, s) => { }, (object)"st"); z.Wait(); P(z.AsyncState);
        Task<int> b = Task.Factory.StartNew(() => 6); P(Task.Factory.ContinueWhenAll(new[] { a, b }, x => x.Sum(y => y.Result)).Result);
        P(Task.Factory.ContinueWhenAny(new Task[] { a }, x => x.Status.ToString()).Result);
        P(a.ContinueWith(x => 1, new CancellationToken(true)).ContinueWith(x => x.Status).Result); P(a.ContinueWith(x => 1, TaskContinuationOptions.OnlyOnFaulted).ContinueWith(x => x.IsCanceled).Result);
        Task<string> o = new Task<string>(x => "o" + x, 5, TaskCreationOptions.LongRunning); o.Start(); P(o.Result + o.AsyncState);
        TaskFactory<int> f = new TaskFactory<int>(); P(f.StartNew(() => 8).Result); P(f.ContinueWhenAll(new Task[] { a, b }, x => x.Length).Result);
        TaskCompletionSource<int> tc = new TaskCompletionSource<int>("me", TaskCreationOptions.None); tc.SetResult(1); P(tc.Task.AsyncState);
        long sum = 0; Parallel.For(0L, 100L, new ParallelOptions { MaxDegreeOfParallelism = 3 }, i => Interlocked.Add(ref sum, i)); P(sum);
        long ix = 0; Parallel.ForEach("abc", (ch, s, i) => Interlocked.Add(ref ix, i * ch)); P(ix);
        StringWriter w = new StringWriter(); w.WriteLineAsync('c').Wait(); w.WriteAsync(new[] { 'd' }).Wait(); P(w.ToString().Replace("\r", "").Replace("\n", "/"));
        char[] buf = new char[4]; P(new StringReader("hey").ReadBlockAsync(buf, 0, 4).Result);
    }
    static void Locks() {
        ReaderWriterLock l = new ReaderWriterLock(); l.AcquireReaderLock(100); l.AcquireReaderLock(100); P(l.IsReaderLockHeld + " " + l.IsWriterLockHeld);
        LockCookie c = l.UpgradeToWriterLock(100); P(l.IsReaderLockHeld + " " + l.IsWriterLockHeld); 
        string got = ""; Thread t = new Thread(() => { try { l.AcquireReaderLock(20); } catch (ApplicationException) { got = "late"; } }); t.Start(); t.Join(); P(got);
        l.DowngradeFromWriterLock(ref c); P(l.IsReaderLockHeld + " " + l.IsWriterLockHeld); l.ReleaseReaderLock(); P(l.IsReaderLockHeld); l.ReleaseReaderLock(); P(l.IsReaderLockHeld); E(() => l.ReleaseReaderLock());
        l.AcquireWriterLock(10); c = l.ReleaseLock(); P(l.IsWriterLockHeld); l.RestoreLock(ref c); P(l.IsWriterLockHeld); l.ReleaseWriterLock();
        AutoResetEvent a = new AutoResetEvent(false), b = new AutoResetEvent(false); t = new Thread(() => { a.WaitOne(); b.Set(); }); t.Start(); P(WaitHandle.SignalAndWait(a, b)); P(WaitHandle.SignalAndWait(a, b, 5, false));
        SpinLock s = new SpinLock(true); bool k = false; s.TryEnter(TimeSpan.FromMilliseconds(5), ref k); P(k + " " + s.IsHeldByCurrentThread); s.Exit();
        ManualResetEvent m = new ManualResetEvent(false), fired = new ManualResetEvent(false); bool late = false; ThreadPool.RegisterWaitForSingleObject(m, (x, o) => { late = o; fired.Set(); }, null, TimeSpan.FromMilliseconds(10), true); fired.WaitOne(); P(late);
    }
    static void Packs() {
        SerializationInfo i = new SerializationInfo(typeof(T), new FormatterConverter()); i.AddValue("a", 5); i.AddValue("b", "7"); i.AddValue("d", new DateTime(2020, 1, 2)); P(i.MemberCount); P(i.GetInt32("b")); P(i.GetString("a")); P(i.GetInt64("a")); P(i.GetDateTime("d").ToString("s"));
        E(() => i.AddValue("a", 1)); E(() => i.GetInt32("no")); string s = ""; foreach (SerializationEntry e in i) s += e.Name + "=" + e.ObjectType.Name + ";"; P(s);
    }
    static void Main() { Lists(); Texts(); Times(); Tasks(); Locks(); Packs(); }
}
