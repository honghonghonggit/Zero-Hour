// 모음과 LINQ
using System;
using System.Collections;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Linq;

class Person : IComparable<Person> {
    public string Name; public int Age; public string City;
    public Person(string n, int a, string c) { Name = n; Age = a; City = c; }
    public int CompareTo(Person o) { return Age.CompareTo(o.Age); }
    public override string ToString() { return Name + "(" + Age + ")"; }
}
class ByLength : IComparer<string>, IEqualityComparer<string> {
    public int Compare(string a, string b) { return a.Length != b.Length ? a.Length - b.Length : string.CompareOrdinal(a, b); }
    public bool Equals(string a, string b) { return a.Length == b.Length; }
    public int GetHashCode(string s) { return s.Length; }
}
class P {
    static string S<T>(IEnumerable<T> v) { return "[" + string.Join(" ", v) + "]"; }
    static void Lists() {
        var l = new List<int> { 5, 1, 4 }; l.Add(9); l.AddRange(new[] { 2, 8 }); l.Insert(1, 7); Console.WriteLine(S(l) + l.Count + " " + l.IndexOf(9) + l.Contains(3));
        l.Remove(4); l.RemoveAt(0); Console.WriteLine(S(l)); l.Sort(); Console.WriteLine(S(l) + l.BinarySearch(8) + " " + l.BinarySearch(3)); l.Reverse(); Console.WriteLine(S(l) + S(l.GetRange(1, 2)));
        Console.WriteLine(l.Find(x => x < 5) + " " + l.FindIndex(x => x == 7) + " " + S(l.FindAll(x => x % 2 == 0)) + l.Exists(x => x > 100) + l.TrueForAll(x => x > 0) + " " + S(l.ConvertAll(x => "n" + x)));
        Console.WriteLine(l.RemoveAll(x => x > 7) + S(l)); l.ForEach(x => Console.Write(x + ";")); Console.WriteLine();
        try { foreach (int x in l) l.Add(x); } catch (InvalidOperationException e) { Console.WriteLine(e.Message); }
        try { Console.WriteLine(l[99]); } catch (ArgumentOutOfRangeException e) { Console.WriteLine(e.ParamName); }
        l.InsertRange(1, new[] { 100, 200 }); l.RemoveRange(0, 2); Console.WriteLine(S(l) + S(l.ToArray()) + l.AsReadOnly().Count); l.Clear(); Console.WriteLine(l.Count);
    }
    static void Maps() {
        var d = new Dictionary<string, int> { { "one", 1 }, { "two", 2 } }; d["three"] = 3; d["one"] = 11; int v;
        Console.WriteLine(d.Count + " " + d["one"] + " " + d.ContainsKey("x") + d.TryGetValue("two", out v) + v + d.ContainsValue(3)); foreach (var kv in d) Console.Write(kv.Key + "=" + kv.Value + " " + kv + " "); Console.WriteLine();
        d.Remove("two"); d["four"] = 4; Console.WriteLine(S(d.Keys) + S(d.Values)); try { d.Add("one", 0); } catch (ArgumentException e) { Console.WriteLine(e.GetType()); }
        for (int i = 0; i < 1000; i++) d["k" + i] = i; int t = 0; for (int i = 0; i < 1000; i += 2) { t += d["k" + i]; d.Remove("k" + i); } Console.WriteLine(d.Count + " " + t + " " + d.Values.Sum());
        var c = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase) { { "Abc", 1 } }; Console.WriteLine(c.ContainsKey("aBC"));
        var s = new SortedDictionary<string, int> { { "b", 2 }, { "a", 1 }, { "c", 3 } }; Console.WriteLine(S(s) + s.First()); var sl = new SortedList<int, string> { { 3, "c" }, { 1, "a" } }; sl.Add(2, "b"); Console.WriteLine(S(sl) + sl.Keys[0] + sl.Values[2] + sl.IndexOfKey(2));
        var h = new HashSet<int> { 1, 2, 3 }; Console.WriteLine(h.Add(2) + " " + h.Add(4) + S(h)); h.UnionWith(new[] { 9, 1 }); h.ExceptWith(new[] { 2 }); Console.WriteLine(S(h) + h.IsSupersetOf(new[] { 1, 9 }) + h.Overlaps(new[] { 77 }) + h.SetEquals(new[] { 9, 4, 3, 1 })); h.IntersectWith(new[] { 9, 4 }); Console.WriteLine(S(h.OrderBy(x => x)));
        var ss = new SortedSet<string>(new ByLength()) { "ccc", "a", "bb", "aa" }; Console.WriteLine(S(ss) + ss.Min + ss.Max); var e2 = new Dictionary<Tuple<int, string>, int> { { Tuple.Create(1, "a"), 5 } }; Console.WriteLine(e2[Tuple.Create(1, "a")]);
        var vt = new Dictionary<(int, int), string> { { (1, 2), "x" } }; Console.WriteLine(vt[(1, 2)] + vt.ContainsKey((2, 1)));
    }
    static void Others() {
        var q = new Queue<int>(); for (int i = 0; i < 6; i++) q.Enqueue(i * i); Console.Write(q.Dequeue() + " " + q.Dequeue() + " " + q.Peek() + " "); q.Enqueue(7); Console.WriteLine(S(q) + q.Count);
        var st = new Stack<string>(); st.Push("a"); st.Push("b"); st.Push("c"); Console.WriteLine(st.Pop() + st.Peek() + S(st)); try { new Stack<int>().Pop(); } catch (InvalidOperationException e) { Console.WriteLine(e.Message); }
        var ll = new LinkedList<int>(); ll.AddLast(2); ll.AddFirst(1); var n = ll.AddLast(4); ll.AddBefore(n, 3); Console.WriteLine(S(ll) + ll.First.Next.Value + ll.Last.Previous.Value); ll.Remove(2); Console.WriteLine(S(ll) + ll.Count);
        var a = new ArrayList { 3, "x", 1.5 }; a.Add(null); Console.WriteLine(a.Count + " " + a[1] + a.Contains(3) + a.IndexOf("x")); a.RemoveAt(1); a.RemoveAt(2); a.Clear(); a.AddRange(new[] { 3, 1, 2 }); a.Sort(); foreach (object o in a) Console.Write(o); Console.WriteLine();
        var h = new Hashtable(); h["a"] = 1; h[2] = "b"; Console.WriteLine(h.Count + " " + h["a"] + h[2] + (h["zz"] == null) + h.ContainsKey(2)); var ba = new BitArray(10); ba[3] = true; ba.Set(5, true); int c = 0; foreach (bool b in ba) if (b) c++; Console.WriteLine(c + " " + ba.Length);
        var ob = new Collection<int> { 1, 2 }; ob.Insert(0, 0); Console.WriteLine(S(ob)); IList il = new int[3]; Console.WriteLine(il.IsFixedSize + " " + il.IsReadOnly); var cmp = StructuralComparisons.StructuralEqualityComparer; Console.WriteLine(cmp.Equals(new[] { 1, 2 }, new[] { 1, 2 }) + " " + new[] { 1 }.Equals(new[] { 1 }));
    }
    static void Queries() {
        var p = new[] { new Person("Kim", 30, "Seoul"), new Person("Lee", 25, "Busan"), new Person("Park", 35, "Seoul"), new Person("Choi", 25, "Daegu"), new Person("Jung", 41, "Busan") };
        Console.WriteLine(S(p.Where(x => x.Age > 26).Select(x => x.Name)) + S(p.OrderBy(x => x.Age).ThenByDescending(x => x.Name)) + S(from x in p where x.City != "Seoul" orderby x.City descending, x.Name select x.City + ":" + x.Name));
        foreach (var g in p.GroupBy(x => x.City)) Console.Write(g.Key + "=" + g.Count() + "," + g.Average(x => x.Age) + " "); Console.WriteLine(); foreach (var g in from x in p group x.Name by x.Age into y orderby y.Key select new { y.Key, N = string.Join("+", y) }) Console.Write(g + " "); Console.WriteLine();
        Console.WriteLine(p.Max(x => x.Age) + " " + p.Min() + " " + p.Sum(x => x.Age) + " " + p.Average(x => (double)x.Age) + " " + p.Any(x => x.Age > 40) + p.All(x => x.Age > 30) + " " + p.First(x => x.City == "Busan") + p.Last() + (p.FirstOrDefault(x => x.Age == 1) == null) + p.Single(x => x.Age == 30));
        var r = Enumerable.Range(1, 10); Console.WriteLine(S(r.Skip(3).Take(4)) + S(r.TakeWhile(x => x < 4)) + S(r.SkipWhile(x => x < 8)) + S(r.Reverse()) + r.Aggregate((a, b) => a * b) + " " + r.Aggregate("", (a, b) => a + b, a => a.Length) + S(Enumerable.Repeat("z", 3)));
        Console.WriteLine(S(new[] { 1, 2, 2, 3 }.Distinct()) + S(new[] { 1, 2 }.Union(new[] { 2, 5 })) + S(new[] { 1, 2 }.Intersect(new[] { 2, 5 })) + S(new[] { 1, 2 }.Except(new[] { 2, 5 })) + S(new[] { 1 }.Concat(new[] { 1 })) + S(new[] { 1, 2, 3 }.Zip("abc", (a, b) => a + "" + b)));
        Console.WriteLine(S(p.Join(new[] { new { C = "Seoul", N = 9 }, new { C = "Busan", N = 3 } }, x => x.City, y => y.C, (x, y) => x.Name + y.N)) + S(new[] { "ab", "cd" }.SelectMany(x => x)) + S(p.ToDictionary(x => x.Name, x => x.Age).Where(x => x.Value < 30)) + S(p.ToLookup(x => x.City)["Busan"]));
        Console.WriteLine(S(new object[] { 1, "a", 2 }.OfType<int>()) + S(new ArrayList { 1, 2 }.Cast<int>()) + new[] { 1, 2 }.SequenceEqual(new List<int> { 1, 2 }) + r.ElementAt(3) + r.ElementAtOrDefault(99) + r.Contains(10) + r.Count(x => x % 2 == 0) + S(new int[0].DefaultIfEmpty(8)) + S(r.Select((x, i) => x * i)));
        try { new int[0].First(); } catch (InvalidOperationException e) { Console.WriteLine(e.Message); } try { r.Single(); } catch (InvalidOperationException e) { Console.WriteLine(e.Message); }
        int n = 0; var lazy = r.Where(x => { n++; return x > 5; }); Console.Write(n + " "); lazy.First(); Console.Write(n + " "); lazy.ToList(); Console.WriteLine(n); Console.WriteLine(S("the quick brown fox jumps".Split(' ').OrderBy(x => x, new ByLength())) + S(p.GroupJoin(p, x => x.City, y => y.City, (x, y) => y.Count())));
    }
    static void Main() {
        Lists(); Maps(); Others(); Queries();
        var words = "it was the best of times it was the worst of times".Split(' '); foreach (var w in words.GroupBy(x => x).OrderByDescending(g => g.Count()).ThenBy(g => g.Key)) Console.Write(w.Key + w.Count() + " "); Console.WriteLine();
        string[] s = { "banana", "apple", "Cherry", "apple2", "_x", "10", "9" }; Array.Sort(s); Console.WriteLine(S(s)); Array.Sort(s, StringComparer.Ordinal); Console.WriteLine(S(s)); int[] k = { 3, 1, 2 }; string[] v = { "c", "a", "b" }; Array.Sort(k, v); Console.WriteLine(S(k) + S(v));
        int[] big = new int[5000]; uint z = 1; for (int i = 0; i < big.Length; i++) { z = z * 1664525 + 1013904223; big[i] = (int)(z >> 8) % 10000; } Array.Sort(big); bool ok = true; for (int i = 1; i < big.Length; i++) ok &= big[i - 1] <= big[i]; Console.WriteLine(ok + " " + big[0] + " " + big[4999]);
    }
}
