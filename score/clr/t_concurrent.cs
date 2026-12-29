// 여러 스레드가 함께 쓰는 모음과 드물게 쓰는 모음
using System;
using System.Collections;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Collections.Specialized;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

class T {
    static void P(string n, object v) { Console.WriteLine(n + " = " + (v ?? "null")); }
    static void E(string n, Action a) { try { a(); P(n, "none"); } catch (Exception e) { P(n, e.GetType().Name); } }
    static string J(IEnumerable e) { return string.Join(",", e.Cast<object>().Select(x => x == null ? "null" : x.ToString()).ToArray()); }
    static void Main() {
        var d = new ConcurrentDictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        P("add", d.TryAdd("a", 1)); P("add2", d.TryAdd("A", 2)); P("upd", d.TryUpdate("a", 5, 1)); P("upd2", d.TryUpdate("a", 6, 1));
        P("aou", d.AddOrUpdate("a", 1, (k, v) => v * 10)); P("aou2", d.AddOrUpdate("b", k => k.Length, (k, v) => v * 10)); P("goa", d.GetOrAdd("c", k => 77)); P("goa2", d.GetOrAdd("c", 78));
        int x; P("rem", d.TryRemove("B", out x)); P("remv", x); P("rem2", d.TryRemove("B", out x)); P("remv2", x); P("cnt", d.Count); P("keys", J(d.Keys.OrderBy(k => k))); P("vals", J(d.Values.OrderBy(k => k))); P("empty", d.IsEmpty);
        E("null", () => d.TryAdd(null, 1)); E("miss", () => { var q = d["zz"]; }); d["zz"] = 3; P("zz", d["ZZ"]); P("arr", d.ToArray().Length); d.Clear(); P("clr", d.Count); E("dup", () => ((IDictionary<string, int>)d).Add("k", 1)); E("dup2", () => ((IDictionary<string, int>)d).Add("k", 1));
        var sum = new ConcurrentDictionary<int, int>(); Parallel.For(0, 2000, i => sum.AddOrUpdate(i % 7, i, (k, v) => v + i)); P("par", J(sum.OrderBy(k => k.Key).Select(k => k.Key + ":" + k.Value)));
        var q1 = new ConcurrentQueue<int>(new[] { 1, 2, 3 }); q1.Enqueue(4); int o; P("deq", q1.TryDequeue(out o)); P("deqv", o); P("peek", q1.TryPeek(out o)); P("peekv", o); P("q", J(q1)); P("qn", q1.Count);
        var s1 = new ConcurrentStack<int>(new[] { 1, 2, 3 }); s1.Push(4); s1.PushRange(new[] { 7, 8 }); P("s", J(s1)); P("pop", s1.TryPop(out o)); P("popv", o); var b3 = new int[3]; P("popr", s1.TryPopRange(b3)); P("poprv", J(b3)); s1.Clear(); P("pope", s1.TryPop(out o));
        var bag = new ConcurrentBag<int>(); Parallel.For(0, 100, i => bag.Add(i)); P("bag", bag.Sum()); P("bagn", bag.Count); P("take", bag.TryTake(out o)); P("bagn2", bag.Count);
        var bc = new BlockingCollection<int>(3); int got = 0; var th = new Thread(() => { foreach (int v in bc.GetConsumingEnumerable()) got += v; }); th.Start(); for (int i = 1; i <= 50; i++) bc.Add(i); bc.CompleteAdding(); th.Join(); P("block", got); P("done", bc.IsCompleted); E("late", () => bc.Add(1)); E("takeend", () => bc.Take()); P("bound", bc.BoundedCapacity);
        var b2 = new BlockingCollection<string>(new ConcurrentStack<string>()); b2.Add("x"); b2.Add("y"); P("take2", b2.Take()); string so; P("tt", b2.TryTake(out so, 10)); P("tt2", b2.TryTake(out so, 10)); P("so", so);
        var oc = new ObservableCollection<string>(new[] { "p", "q" }); oc.CollectionChanged += (z, e) => P("ev", e.Action + " " + (e.NewItems == null ? "-" : J(e.NewItems)) + " " + (e.OldItems == null ? "-" : J(e.OldItems)) + " " + e.NewStartingIndex + " " + e.OldStartingIndex); ((System.ComponentModel.INotifyPropertyChanged)oc).PropertyChanged += (z, e) => P("pc", e.PropertyName);
        oc.Add("r"); oc.Insert(0, "o"); oc[1] = "P"; oc.Move(0, 2); oc.RemoveAt(0); oc.Remove("q"); oc.Clear();
        var ro = new ReadOnlyObservableCollection<string>(oc); P("ro", ro.Count);
        var h = new HybridDictionary(true); for (int i = 0; i < 12; i++) h.Add("k" + i, i); P("hy", h.Count + " " + h["K3"] + " " + h.Contains("k11") + " " + (h["no"] ?? "null")); h.Remove("K3"); P("hy2", h.Count);
        var bv = new BitVector32(0); int m1 = BitVector32.CreateMask(), m2 = BitVector32.CreateMask(m1), m3 = BitVector32.CreateMask(m2); bv[m1] = true; bv[m3] = true; P("bv", bv.Data + " " + bv[m2] + " " + bv); var se = BitVector32.CreateSection(6); var sf = BitVector32.CreateSection(33, se); bv = new BitVector32(0); bv[se] = 5; bv[sf] = 21; P("sec", bv.Data + " " + bv[se] + " " + bv[sf] + " " + sf.Offset + " " + sf.Mask);
        var nv = new NameValueCollection(); nv.Add("a", "1"); nv.Add("A", "2"); nv.Add("b", null); P("nv", nv["a"] + " " + nv.Count + " " + J(nv.AllKeys) + " " + J(nv.GetValues("a")));
        var od = new OrderedDictionary(); od.Add("z", 1); od.Add("y", 2); od.Insert(1, "x", 3); P("od", J(od.Keys) + " " + J(od.Values) + " " + od[1] + " " + od["y"]); od.RemoveAt(0); P("od2", J(od.Keys));
        var sd = new SortedDictionary<string, int> { { "b", 2 }, { "a", 1 } }; foreach (string k in sd.Keys) P("sk", k); foreach (int v in sd.Values) P("sv", v);
        var rd = new ReadOnlyDictionary<string, int>(sd); P("rd", rd.Count + " " + rd["a"] + " " + J(rd.Keys) + " " + J(rd.Values)); E("rda", () => ((IDictionary<string, int>)rd).Add("q", 1));
        P("ci", CollectionsUtil.CreateCaseInsensitiveHashtable(new Hashtable { { "Q", 1 } })["q"]);
        var pt = Partitioner.Create(0, 10, 4); P("part", J(pt.GetDynamicPartitions().Select(r => r.Item1 + "-" + r.Item2)));
    }
}
