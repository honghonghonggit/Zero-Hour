// 제네릭, 변성, 반복자, 닫힘, 값 형식의 경계
using System;
using System.Collections;
using System.Collections.Generic;
using System.Linq;

interface IOut<out T> { T Get(); }
interface IIn<in T> { string Put(T t); }
class Box<T> : IOut<T>, IIn<T> { public T V; public static int Made; public Box(T v) { V = v; Made++; } public T Get() { return V; } public string Put(T t) { return typeof(T).Name + ":" + t; } public static implicit operator Box<T>(T v) { return new Box<T>(v); } }
class Node<K, V> where K : IComparable<K> { public K Key; public V Val; public Node<K, V> L, R; }
class Tree<K, V> : IEnumerable<KeyValuePair<K, V>> where K : IComparable<K> {
    Node<K, V> _root; public int Count;
    public V this[K k] { get { for (var n = _root; n != null;) { int c = k.CompareTo(n.Key); if (c == 0) return n.Val; n = c < 0 ? n.L : n.R; } return default(V); } set { Set(ref _root, k, value); } }
    void Set(ref Node<K, V> n, K k, V v) { if (n == null) { n = new Node<K, V> { Key = k, Val = v }; Count++; return; } int c = k.CompareTo(n.Key); if (c == 0) n.Val = v; else if (c < 0) Set(ref n.L, k, v); else Set(ref n.R, k, v); }
    IEnumerable<KeyValuePair<K, V>> Walk(Node<K, V> n) { if (n == null) yield break; foreach (var x in Walk(n.L)) yield return x; yield return new KeyValuePair<K, V>(n.Key, n.Val); foreach (var x in Walk(n.R)) yield return x; }
    public IEnumerator<KeyValuePair<K, V>> GetEnumerator() { return Walk(_root).GetEnumerator(); } IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
}
struct Vec : IEquatable<Vec>, IComparable { public double X, Y; public Vec(double x, double y) : this() { X = x; Y = y; } public bool Equals(Vec o) { return X == o.X && Y == o.Y; } public override bool Equals(object o) { return o is Vec && Equals((Vec)o); } public override int GetHashCode() { return X.GetHashCode() * 31 + Y.GetHashCode(); } public static bool operator ==(Vec a, Vec b) { return a.Equals(b); } public static bool operator !=(Vec a, Vec b) { return !(a == b); } public int CompareTo(object o) { return X.CompareTo(((Vec)o).X); } public void Move(double d) { X += d; } public Vec With(double x) { var v = this; v.X = x; return v; } }
struct Mut { public int N; public int Inc() { return ++N; } }
abstract class Animal { public abstract string Say(); } class Dog : Animal { public override string Say() { return "woof"; } } class Cat : Animal { public override string Say() { return "meow"; } }
static class Ext { public static T Also<T>(this T t, Action<T> f) { f(t); return t; } public static IEnumerable<U> Map<T, U>(this IEnumerable<T> s, Func<T, U> f) { foreach (T t in s) yield return f(t); } public static string Rep(this string s, int n) { return string.Concat(Enumerable.Repeat(s, n)); } }
class Defer : IDisposable { string _n; public Defer(string n) { _n = n; Console.Write("+" + n); } public void Dispose() { Console.Write("-" + _n); } }
class P {
    static T Max<T>(params T[] v) where T : IComparable<T> { T m = v[0]; foreach (T x in v) if (x.CompareTo(m) > 0) m = x; return m; }
    static T Make<T>() where T : new() { return new T(); }
    static string Kind<T>(T t) { return t == null ? "null " + typeof(T) : typeof(T).IsValueType ? "val " + t : "ref " + t; }
    static bool Is<T>(object o) { return o is T; }
    static Func<int> Counter() { int n = 0; return () => ++n; }
    static IEnumerable<long> Fibs() { long a = 0, b = 1; while (true) { yield return a; long c = a + b; a = b; b = c; } }
    static IEnumerable<string> Tricky(bool fail) { using (new Defer("A")) { yield return "1"; try { yield return "2"; if (fail) throw new Exception("mid"); } finally { Console.Write("!"); } yield return "3"; } }
    static ref int At(int[] a, int i) { return ref a[i]; }
    static long Ack(long m, long n) { return m == 0 ? n + 1 : n == 0 ? Ack(m - 1, 1) : Ack(m - 1, Ack(m, n - 1)); }
    static void Main() {
        Console.WriteLine(Max(3, 9, 2) + Max("a", "c", "b") + Max(1.5, -2) + " " + Make<Vec>().X + Make<List<int>>().Count + " " + Kind(5) + Kind("s") + Kind((string)null) + Kind<int?>(null) + " " + Is<string>("x") + Is<int>(5) + Is<int?>(5) + Is<IEnumerable<object>>(new string[0]) + Is<IEnumerable<object>>(new int[0]) + Is<IList<int>>(new uint[0]));
        new Box<int>(1); new Box<int>(2); new Box<string>("s"); new Box<object>(null); Box<long> bl = 7L; Console.WriteLine(Box<int>.Made + " " + Box<string>.Made + " " + Box<object>.Made + bl.V); IOut<object> co = new Box<string>("cov"); IIn<string> contra = new Box<object>(1); Console.WriteLine(co.Get() + contra.Put("in")); Func<Animal> fa = () => new Dog(); Func<object> fo = fa; Action<object> ao = x => Console.Write(x + "|"); Action<string> ast = ao; ast("act"); Console.WriteLine(((Animal)fo()).Say());
        IEnumerable<Animal> an = new List<Dog> { new Dog() }; Console.WriteLine(an.First().Say() + string.Join(",", new Animal[] { new Cat(), new Dog() }.Select(x => x.Say())));
        var t = new Tree<string, int>(); foreach (var w in "the cat sat on the mat with the hat".Split(' ')) t[w]++; foreach (var kv in t) Console.Write(kv + " "); Console.WriteLine(t.Count + " " + t["the"] + t["zz"]); var ti = new Tree<int, Vec>(); ti[3] = new Vec(1, 2); ti[1] = new Vec(3, 4); Console.WriteLine(ti[3].Y + ti.First().Value.X);
        Vec a = new Vec(1, 2), b = a; b.Move(5); object bx = a; ((Vec)bx).Move(9); Console.WriteLine(a.X + " " + b.X + " " + ((Vec)bx).X + " " + (a == new Vec(1, 2)) + (a != b) + a.Equals(bx) + " " + a.With(8).X + a.X + " " + new HashSet<Vec> { a, b, a }.Count); var arr = new Vec[2]; arr[1].Move(3); arr[1].Move(3); Console.WriteLine(arr[1].X); var lst = new List<Mut> { new Mut() }; lst[0].Inc(); Console.WriteLine(lst[0].N); var ma = new Mut[1]; ma[0].Inc(); ma[0].Inc(); Console.WriteLine(ma[0].N); readonlyMut.Inc(); Console.WriteLine(readonlyMut.N);
        var c1 = Counter(); var c2 = Counter(); c1(); c1(); Console.WriteLine(c1() + " " + c2()); var fs = new List<Func<int>>(); for (int i = 0; i < 3; i++) fs.Add(() => i); foreach (int i in new[] { 7, 8 }) fs.Add(() => i); Console.WriteLine(string.Join(" ", fs.Select(f => f()))); Console.WriteLine(string.Join(" ", Fibs().Where(x => x % 2 == 0).Take(12)) + " " + Fibs().TakeWhile(x => x < 1000000000000).Last());
        foreach (var s in Tricky(false)) Console.Write(s); Console.WriteLine(); try { foreach (var s in Tricky(true)) Console.Write(s); } catch (Exception e) { Console.WriteLine(e.Message); } foreach (var s in Tricky(false)) { Console.Write(s); if (s == "2") break; } Console.WriteLine(); int[] q = { 1, 2, 3 }; At(q, 1) = 20; ref int r = ref q[2]; r++; Console.WriteLine(q[1] + q[2]); Console.WriteLine(new[] { 1, 2 }.Map(x => x * 1.5).Also(x => Console.Write("also ")).Sum() + "ab".Rep(3) + Ack(2, 3));
        Func<int, Func<int, int>> curry = x => y => x * y; Func<int, int> fact = null; fact = n => n < 2 ? 1 : n * fact(n - 1); Console.WriteLine(curry(6)(7) + " " + fact(10)); object[] mix = { 1, "two", 3.0, null, 'c', new int[2], E.B, 5m }; foreach (object o in mix) { switch (o) { case int i when i > 0: Console.Write("int" + i); break; case string s: Console.Write("str" + s.Length); break; case double d: Console.Write("dbl" + d); break; case null: Console.Write("nil"); break; case Array ar: Console.Write("arr" + ar.Length); break; default: Console.Write(o.GetType().Name); break; } Console.Write(" "); } Console.WriteLine();
        (int x1, string y1) tup = (1, "b"); var (p1, p2) = tup; Console.WriteLine(p1 + p2 + tup.Equals((1, "b")) + (tup.GetHashCode() == (1, "b").GetHashCode())); var an1 = new { A = 1, B = "z" }; Console.WriteLine(an1 + " " + an1.Equals(new { A = 1, B = "z" })); int Local(int z) => z <= 0 ? 0 : z + Local(z - 1); Console.WriteLine(Local(10)); int? ni = 3, nj = null; Console.WriteLine((ni + nj).HasValue + " " + (ni > nj) + (nj == null) + (ni * 2) + " " + Nullable.Compare(ni, nj) + " " + (bool?)null + ((bool?)true & null)); string str = null; Console.WriteLine(str?.Length ?? -1);
        var cache = new Dictionary<Type, Func<object, string>> { { typeof(int), o => "i" }, { typeof(Dog), o => "d" } }; Console.WriteLine(cache[5.GetType()](5) + cache[typeof(Dog)](null)); EventHandler<EventArgs> eh = null; eh += (s, e) => Console.Write("1"); EventHandler<EventArgs> two = (s, e) => Console.Write("2"); eh += two; eh += two; eh -= two; eh(null, null); Console.WriteLine(eh.GetInvocationList().Length + " " + (eh == null) + two.Equals(two)); checkedConst();
    }
    static readonly Mut readonlyMut = new Mut(); enum E { A, B } static void checkedConst() { long z = 5000000000; try { Console.WriteLine(checked((int)z)); } catch (OverflowException) { Console.WriteLine("ovf"); } try { Console.WriteLine(checked((uint)(-ma))); } catch (OverflowException) { Console.WriteLine("ovf"); } Console.WriteLine((int)z + " " + (float)z + " " + (uint)z + " " + (ulong)1.8e19 + " " + (long)-1.5f); } static int ma = 3;
}
