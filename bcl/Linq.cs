// LINQ (물건에 대한 것만)
using System.Collections;
using System.Collections.Generic;

namespace System.Linq {
    public interface IGrouping<out TKey, out TElement> : IEnumerable<TElement> { TKey Key { get; } }
    public interface ILookup<TKey, TElement> : IEnumerable<IGrouping<TKey, TElement>> { int Count { get; } IEnumerable<TElement> this[TKey key] { get; } bool Contains(TKey key); }
    public interface IOrderedEnumerable<TElement> : IEnumerable<TElement> { IOrderedEnumerable<TElement> CreateOrderedEnumerable<TKey>(Func<TElement, TKey> keySelector, IComparer<TKey> comparer, bool descending); }
    public interface IQueryable<out T> : IEnumerable<T>, IQueryable { }

    class Group<K, E> : IGrouping<K, E>, IList<E> {
        internal K _k; internal List<E> _l = new List<E>();
        public K Key { get { return _k; } }
        public IEnumerator<E> GetEnumerator() { return _l.GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return _l.GetEnumerator(); }
        static Exception No() { return new NotSupportedException(); }
        int ICollection<E>.Count { get { return _l.Count; } }
        bool ICollection<E>.IsReadOnly { get { return true; } }
        void ICollection<E>.Add(E e) { throw No(); }
        void ICollection<E>.Clear() { throw No(); }
        bool ICollection<E>.Remove(E e) { throw No(); }
        void IList<E>.Insert(int i, E e) { throw No(); }
        void IList<E>.RemoveAt(int i) { throw No(); }
        bool ICollection<E>.Contains(E e) { return _l.Contains(e); }
        void ICollection<E>.CopyTo(E[] a, int i) { _l.CopyTo(a, i); }
        int IList<E>.IndexOf(E e) { return _l.IndexOf(e); }
        E IList<E>.this[int i] { get { return _l[i]; } set { throw No(); } }
    }
    public class Lookup<TKey, TElement> : ILookup<TKey, TElement> {
        // null 열쇠도 받는다. 묶음은 처음 나온 차례대로다
        Dictionary<TKey, Group<TKey, TElement>> _d; Group<TKey, TElement> _null; List<Group<TKey, TElement>> _all = new List<Group<TKey, TElement>>();
        internal Lookup(IEqualityComparer<TKey> c) { _d = new Dictionary<TKey, Group<TKey, TElement>>(c); }
        internal Group<TKey, TElement> Get(TKey k, bool make) {
            Group<TKey, TElement> g;
            if (k == null) g = _null; else _d.TryGetValue(k, out g);
            if (g != null || !make) return g;
            g = new Group<TKey, TElement>();
            g._k = k;
            if (k == null) _null = g; else _d.Add(k, g);
            _all.Add(g);
            return g;
        }
        internal static Lookup<TKey, TElement> Of<S>(IEnumerable<S> s, Func<S, TKey> key, Func<S, TElement> element, IEqualityComparer<TKey> c) { Lookup<TKey, TElement> l = new Lookup<TKey, TElement>(c); foreach (S v in s) l.Get(key(v), true)._l.Add(element(v)); return l; }
        public int Count { get { return _all.Count; } }
        public IEnumerable<TElement> this[TKey key] { get { Group<TKey, TElement> g = Get(key, false); return g == null ? Enumerable.Empty<TElement>() : g; } }
        public bool Contains(TKey key) { return Get(key, false) != null; }
        public IEnumerator<IGrouping<TKey, TElement>> GetEnumerator() { foreach (Group<TKey, TElement> g in _all) yield return g; }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
    }
    abstract class Ordered<T> : IOrderedEnumerable<T> {
        internal IEnumerable<T> _s;
        internal abstract Comparison<int> Make(T[] a, Comparison<int> next);
        public IOrderedEnumerable<T> CreateOrderedEnumerable<K>(Func<T, K> key, IComparer<K> c, bool down) { return new By<T, K>(_s, key, c, down, this); }
        public IEnumerator<T> GetEnumerator() {
            T[] a = Enumerable.ToArray(_s);
            if (a.Length == 0) yield break;
            int[] at = new int[a.Length];
            for (int i = 0; i < at.Length; i++) at[i] = i;
            Comparison<int> c = Make(a, null);
            // 열쇠가 같으면 원래 차례를 지킨다
            Array.Sort(at, (x, y) => { int r = c(x, y); return r != 0 ? r : x - y; });
            foreach (int i in at) yield return a[i];
        }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
    }
    class By<T, K> : Ordered<T> {
        Func<T, K> _k; IComparer<K> _c; bool _down; Ordered<T> _p;
        internal By(IEnumerable<T> s, Func<T, K> k, IComparer<K> c, bool down, Ordered<T> p) { _s = s; _k = k; _c = c ?? Comparer<K>.Default; _down = down; _p = p; }
        internal override Comparison<int> Make(T[] a, Comparison<int> next) {
            K[] keys = new K[a.Length];
            for (int i = 0; i < keys.Length; i++) keys[i] = _k(a[i]);
            Comparison<int> c = (x, y) => { int r = _c.Compare(keys[x], keys[y]); return r != 0 ? _down ? r > 0 ? -1 : 1 : r : next == null ? 0 : next(x, y); };
            return _p == null ? c : _p.Make(a, c);
        }
    }
    public static class Enumerable {
        static void Need(object s) { if (s == null) throw new ArgumentNullException("source"); }
        static void Need(object s, object f, string name) { if (s == null) throw new ArgumentNullException("source"); if (f == null) throw new ArgumentNullException(name); }
        static Exception None() { return new InvalidOperationException("Sequence contains no elements"); }
        static Exception NoMatch() { return new InvalidOperationException("Sequence contains no matching element"); }
        static Exception Many() { return new InvalidOperationException("Sequence contains more than one element"); }
        static Exception ManyMatch() { return new InvalidOperationException("Sequence contains more than one matching element"); }

        public static IEnumerable<T> Empty<T>() { return Array.Empty<T>(); }
        public static IEnumerable<int> Range(int start, int count) { if (count < 0 || (long)start + count - 1 > int.MaxValue) throw new ArgumentOutOfRangeException("count"); return RangeOf(start, count); }
        static IEnumerable<int> RangeOf(int start, int count) { for (int i = 0; i < count; i++) yield return start + i; }
        public static IEnumerable<T> Repeat<T>(T element, int count) { if (count < 0) throw new ArgumentOutOfRangeException("count"); return RepeatOf(element, count); }
        static IEnumerable<T> RepeatOf<T>(T element, int count) { while (count-- > 0) yield return element; }
        public static IEnumerable<T> Where<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); return WhereOf(source, predicate); }
        static IEnumerable<T> WhereOf<T>(IEnumerable<T> s, Func<T, bool> f) { foreach (T v in s) if (f(v)) yield return v; }
        public static IEnumerable<T> Where<T>(this IEnumerable<T> source, Func<T, int, bool> predicate) { Need(source, predicate, "predicate"); return WhereAt(source, predicate); }
        static IEnumerable<T> WhereAt<T>(IEnumerable<T> s, Func<T, int, bool> f) { int i = 0; foreach (T v in s) if (f(v, i++)) yield return v; }
        public static IEnumerable<R> Select<T, R>(this IEnumerable<T> source, Func<T, R> selector) { Need(source, selector, "selector"); return SelectOf(source, selector); }
        static IEnumerable<R> SelectOf<T, R>(IEnumerable<T> s, Func<T, R> f) { foreach (T v in s) yield return f(v); }
        public static IEnumerable<R> Select<T, R>(this IEnumerable<T> source, Func<T, int, R> selector) { Need(source, selector, "selector"); return SelectAt(source, selector); }
        static IEnumerable<R> SelectAt<T, R>(IEnumerable<T> s, Func<T, int, R> f) { int i = 0; foreach (T v in s) yield return f(v, i++); }
        public static IEnumerable<R> SelectMany<T, R>(this IEnumerable<T> source, Func<T, IEnumerable<R>> selector) { Need(source, selector, "selector"); return ManyOf(source, selector); }
        static IEnumerable<R> ManyOf<T, R>(IEnumerable<T> s, Func<T, IEnumerable<R>> f) { foreach (T v in s) foreach (R r in f(v)) yield return r; }
        public static IEnumerable<R> SelectMany<T, R>(this IEnumerable<T> source, Func<T, int, IEnumerable<R>> selector) { Need(source, selector, "selector"); return ManyAt(source, selector); }
        static IEnumerable<R> ManyAt<T, R>(IEnumerable<T> s, Func<T, int, IEnumerable<R>> f) { int i = 0; foreach (T v in s) foreach (R r in f(v, i++)) yield return r; }
        public static IEnumerable<R> SelectMany<T, C, R>(this IEnumerable<T> source, Func<T, IEnumerable<C>> collectionSelector, Func<T, C, R> resultSelector) { Need(source, collectionSelector, "collectionSelector"); return ManyWith(source, collectionSelector, resultSelector); }
        static IEnumerable<R> ManyWith<T, C, R>(IEnumerable<T> s, Func<T, IEnumerable<C>> f, Func<T, C, R> g) { foreach (T v in s) foreach (C c in f(v)) yield return g(v, c); }
        public static IEnumerable<T> Take<T>(this IEnumerable<T> source, int count) { Need(source); return TakeOf(source, count); }
        static IEnumerable<T> TakeOf<T>(IEnumerable<T> s, int n) { if (n > 0) foreach (T v in s) { yield return v; if (--n == 0) break; } }
        public static IEnumerable<T> TakeWhile<T>(this IEnumerable<T> source, Func<T, int, bool> predicate) { Need(source, predicate, "predicate"); int i = 0; return TakeWhileOf(source, v => predicate(v, i++)); } public static IEnumerable<T> SkipWhile<T>(this IEnumerable<T> source, Func<T, int, bool> predicate) { Need(source, predicate, "predicate"); int i = 0; return SkipWhileOf(source, v => predicate(v, i++)); } public static IEnumerable<R> SelectMany<T, C, R>(this IEnumerable<T> source, Func<T, int, IEnumerable<C>> collectionSelector, Func<T, C, R> resultSelector) { Need(source, collectionSelector, "collectionSelector"); return ManyIn(source, collectionSelector, resultSelector); } static IEnumerable<R> ManyIn<T, C, R>(IEnumerable<T> s, Func<T, int, IEnumerable<C>> f, Func<T, C, R> g) { int i = 0; foreach (T v in s) foreach (C c in f(v, i++)) yield return g(v, c); }
        public static IEnumerable<T> TakeWhile<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); return TakeWhileOf(source, predicate); }
        static IEnumerable<T> TakeWhileOf<T>(IEnumerable<T> s, Func<T, bool> f) { foreach (T v in s) { if (!f(v)) break; yield return v; } }
        public static IEnumerable<T> Skip<T>(this IEnumerable<T> source, int count) { Need(source); return SkipOf(source, count); }
        static IEnumerable<T> SkipOf<T>(IEnumerable<T> s, int n) { foreach (T v in s) if (n > 0) n--; else yield return v; }
        public static IEnumerable<T> SkipWhile<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); return SkipWhileOf(source, predicate); }
        static IEnumerable<T> SkipWhileOf<T>(IEnumerable<T> s, Func<T, bool> f) { bool on = false; foreach (T v in s) { if (!on && !f(v)) on = true; if (on) yield return v; } }
        public static IEnumerable<R> Join<A, B, K, R>(this IEnumerable<A> outer, IEnumerable<B> inner, Func<A, K> outerKeySelector, Func<B, K> innerKeySelector, Func<A, B, R> resultSelector) { return Join(outer, inner, outerKeySelector, innerKeySelector, resultSelector, null); }
        public static IEnumerable<R> Join<A, B, K, R>(this IEnumerable<A> outer, IEnumerable<B> inner, Func<A, K> outerKeySelector, Func<B, K> innerKeySelector, Func<A, B, R> resultSelector, IEqualityComparer<K> comparer) { Need(outer, inner, "inner"); return JoinOf(outer, inner, outerKeySelector, innerKeySelector, resultSelector, comparer); }
        static IEnumerable<R> JoinOf<A, B, K, R>(IEnumerable<A> a, IEnumerable<B> b, Func<A, K> f, Func<B, K> g, Func<A, B, R> h, IEqualityComparer<K> c) { Lookup<K, B> l = Lookup<K, B>.Of(b, g, x => x, c); foreach (A x in a) { K k = f(x); if (k != null) foreach (B y in l[k]) yield return h(x, y); } }
        public static IEnumerable<R> GroupJoin<A, B, K, R>(this IEnumerable<A> outer, IEnumerable<B> inner, Func<A, K> outerKeySelector, Func<B, K> innerKeySelector, Func<A, IEnumerable<B>, R> resultSelector) { return GroupJoin(outer, inner, outerKeySelector, innerKeySelector, resultSelector, null); }
        public static IEnumerable<R> GroupJoin<A, B, K, R>(this IEnumerable<A> outer, IEnumerable<B> inner, Func<A, K> outerKeySelector, Func<B, K> innerKeySelector, Func<A, IEnumerable<B>, R> resultSelector, IEqualityComparer<K> comparer) { Need(outer, inner, "inner"); return GroupJoinOf(outer, inner, outerKeySelector, innerKeySelector, resultSelector, comparer); }
        static IEnumerable<R> GroupJoinOf<A, B, K, R>(IEnumerable<A> a, IEnumerable<B> b, Func<A, K> f, Func<B, K> g, Func<A, IEnumerable<B>, R> h, IEqualityComparer<K> c) { Lookup<K, B> l = Lookup<K, B>.Of(b, g, x => x, c); foreach (A x in a) yield return h(x, l[f(x)]); }
        public static IOrderedEnumerable<T> OrderBy<T, K>(this IEnumerable<T> source, Func<T, K> keySelector) { return OrderBy(source, keySelector, null); }
        public static IOrderedEnumerable<T> OrderBy<T, K>(this IEnumerable<T> source, Func<T, K> keySelector, IComparer<K> comparer) { Need(source, keySelector, "keySelector"); return new By<T, K>(source, keySelector, comparer, false, null); }
        public static IOrderedEnumerable<T> OrderByDescending<T, K>(this IEnumerable<T> source, Func<T, K> keySelector) { return OrderByDescending(source, keySelector, null); }
        public static IOrderedEnumerable<T> OrderByDescending<T, K>(this IEnumerable<T> source, Func<T, K> keySelector, IComparer<K> comparer) { Need(source, keySelector, "keySelector"); return new By<T, K>(source, keySelector, comparer, true, null); }
        public static IOrderedEnumerable<T> ThenBy<T, K>(this IOrderedEnumerable<T> source, Func<T, K> keySelector) { Need(source, keySelector, "keySelector"); return source.CreateOrderedEnumerable(keySelector, null, false); }
        public static IOrderedEnumerable<T> ThenBy<T, K>(this IOrderedEnumerable<T> source, Func<T, K> keySelector, IComparer<K> comparer) { Need(source, keySelector, "keySelector"); return source.CreateOrderedEnumerable(keySelector, comparer, false); }
        public static IOrderedEnumerable<T> ThenByDescending<T, K>(this IOrderedEnumerable<T> source, Func<T, K> keySelector) { Need(source, keySelector, "keySelector"); return source.CreateOrderedEnumerable(keySelector, null, true); }
        public static IOrderedEnumerable<T> ThenByDescending<T, K>(this IOrderedEnumerable<T> source, Func<T, K> keySelector, IComparer<K> comparer) { Need(source, keySelector, "keySelector"); return source.CreateOrderedEnumerable(keySelector, comparer, true); }
        public static IEnumerable<IGrouping<K, T>> GroupBy<T, K>(this IEnumerable<T> source, Func<T, K> keySelector) { return GroupBy(source, keySelector, x => x, null); }
        public static IEnumerable<IGrouping<K, T>> GroupBy<T, K>(this IEnumerable<T> source, Func<T, K> keySelector, IEqualityComparer<K> comparer) { return GroupBy(source, keySelector, x => x, comparer); }
        public static IEnumerable<IGrouping<K, E>> GroupBy<T, K, E>(this IEnumerable<T> source, Func<T, K> keySelector, Func<T, E> elementSelector) { return GroupBy(source, keySelector, elementSelector, null); }
        public static IEnumerable<IGrouping<K, E>> GroupBy<T, K, E>(this IEnumerable<T> source, Func<T, K> keySelector, Func<T, E> elementSelector, IEqualityComparer<K> comparer) { Need(source, keySelector, "keySelector"); return GroupOf(source, keySelector, elementSelector, comparer); }
        static IEnumerable<IGrouping<K, E>> GroupOf<T, K, E>(IEnumerable<T> s, Func<T, K> k, Func<T, E> e, IEqualityComparer<K> c) { foreach (IGrouping<K, E> g in Lookup<K, E>.Of(s, k, e, c)) yield return g; }
        public static IEnumerable<R> GroupBy<T, K, R>(this IEnumerable<T> source, Func<T, K> keySelector, Func<K, IEnumerable<T>, R> resultSelector) { return GroupBy(source, keySelector, x => x, null).Select(g => resultSelector(g.Key, g)); }
        public static IEnumerable<R> GroupBy<T, K, E, R>(this IEnumerable<T> source, Func<T, K> keySelector, Func<T, E> elementSelector, Func<K, IEnumerable<E>, R> resultSelector) { return GroupBy(source, keySelector, elementSelector, null).Select(g => resultSelector(g.Key, g)); }
        public static IEnumerable<R> GroupBy<T, K, R>(this IEnumerable<T> source, Func<T, K> keySelector, Func<K, IEnumerable<T>, R> resultSelector, IEqualityComparer<K> comparer) { return GroupBy(source, keySelector, x => x, comparer).Select(g => resultSelector(g.Key, g)); }
        public static ILookup<K, T> ToLookup<T, K>(this IEnumerable<T> source, Func<T, K> keySelector) { Need(source, keySelector, "keySelector"); return Lookup<K, T>.Of(source, keySelector, x => x, null); }
        public static ILookup<K, T> ToLookup<T, K>(this IEnumerable<T> source, Func<T, K> keySelector, IEqualityComparer<K> comparer) { Need(source, keySelector, "keySelector"); return Lookup<K, T>.Of(source, keySelector, x => x, comparer); }
        public static ILookup<K, E> ToLookup<T, K, E>(this IEnumerable<T> source, Func<T, K> keySelector, Func<T, E> elementSelector) { Need(source, keySelector, "keySelector"); return Lookup<K, E>.Of(source, keySelector, elementSelector, null); }
        public static ILookup<K, E> ToLookup<T, K, E>(this IEnumerable<T> source, Func<T, K> keySelector, Func<T, E> elementSelector, IEqualityComparer<K> comparer) { Need(source, keySelector, "keySelector"); return Lookup<K, E>.Of(source, keySelector, elementSelector, comparer); }
        public static IEnumerable<T> Concat<T>(this IEnumerable<T> first, IEnumerable<T> second) { Two(first, second); return ConcatOf(first, second); }
        static void Two(object a, object b) { if (a == null) throw new ArgumentNullException("first"); if (b == null) throw new ArgumentNullException("second"); }
        static IEnumerable<T> ConcatOf<T>(IEnumerable<T> a, IEnumerable<T> b) { foreach (T v in a) yield return v; foreach (T v in b) yield return v; }
        public static IEnumerable<T> Append<T>(this IEnumerable<T> source, T element) { Need(source); return ConcatOf(source, new T[] { element }); }
        public static IEnumerable<T> Prepend<T>(this IEnumerable<T> source, T element) { Need(source); return ConcatOf(new T[] { element }, source); }
        public static IEnumerable<R> Zip<A, B, R>(this IEnumerable<A> first, IEnumerable<B> second, Func<A, B, R> resultSelector) { Two(first, second); if (resultSelector == null) throw new ArgumentNullException("resultSelector"); return ZipOf(first, second, resultSelector); }
        static IEnumerable<R> ZipOf<A, B, R>(IEnumerable<A> a, IEnumerable<B> b, Func<A, B, R> f) { using (IEnumerator<A> x = a.GetEnumerator()) using (IEnumerator<B> y = b.GetEnumerator()) while (x.MoveNext() && y.MoveNext()) yield return f(x.Current, y.Current); }
        public static IEnumerable<T> Distinct<T>(this IEnumerable<T> source) { return Distinct(source, null); }
        public static IEnumerable<T> Distinct<T>(this IEnumerable<T> source, IEqualityComparer<T> comparer) { Need(source); return DistinctOf(source, comparer); }
        static IEnumerable<T> DistinctOf<T>(IEnumerable<T> s, IEqualityComparer<T> c) { HashSet<T> h = new HashSet<T>(c); foreach (T v in s) if (h.Add(v)) yield return v; }
        public static IEnumerable<T> Union<T>(this IEnumerable<T> first, IEnumerable<T> second) { return Union(first, second, null); }
        public static IEnumerable<T> Union<T>(this IEnumerable<T> first, IEnumerable<T> second, IEqualityComparer<T> comparer) { Two(first, second); return DistinctOf(ConcatOf(first, second), comparer); }
        public static IEnumerable<T> Intersect<T>(this IEnumerable<T> first, IEnumerable<T> second) { return Intersect(first, second, null); }
        public static IEnumerable<T> Intersect<T>(this IEnumerable<T> first, IEnumerable<T> second, IEqualityComparer<T> comparer) { Two(first, second); return IntersectOf(first, second, comparer); }
        static IEnumerable<T> IntersectOf<T>(IEnumerable<T> a, IEnumerable<T> b, IEqualityComparer<T> c) { HashSet<T> h = new HashSet<T>(b, c); foreach (T v in a) if (h.Remove(v)) yield return v; }
        public static IEnumerable<T> Except<T>(this IEnumerable<T> first, IEnumerable<T> second) { return Except(first, second, null); }
        public static IEnumerable<T> Except<T>(this IEnumerable<T> first, IEnumerable<T> second, IEqualityComparer<T> comparer) { Two(first, second); return ExceptOf(first, second, comparer); }
        static IEnumerable<T> ExceptOf<T>(IEnumerable<T> a, IEnumerable<T> b, IEqualityComparer<T> c) { HashSet<T> h = new HashSet<T>(b, c); foreach (T v in a) if (h.Add(v)) yield return v; }
        public static IEnumerable<T> Reverse<T>(this IEnumerable<T> source) { Need(source); return ReverseOf(source); }
        static IEnumerable<T> ReverseOf<T>(IEnumerable<T> s) { T[] a = ToArray(s); for (int i = a.Length - 1; i >= 0; i--) yield return a[i]; }
        public static bool SequenceEqual<T>(this IEnumerable<T> first, IEnumerable<T> second) { return SequenceEqual(first, second, null); }
        public static bool SequenceEqual<T>(this IEnumerable<T> first, IEnumerable<T> second, IEqualityComparer<T> comparer) {
            Two(first, second);
            if (comparer == null) comparer = EqualityComparer<T>.Default;
            using (IEnumerator<T> a = first.GetEnumerator()) using (IEnumerator<T> b = second.GetEnumerator()) {
                while (a.MoveNext()) if (!b.MoveNext() || !comparer.Equals(a.Current, b.Current)) return false;
                return !b.MoveNext();
            }
        }
        public static IEnumerable<T> AsEnumerable<T>(this IEnumerable<T> source) { return source; }
        public static T[] ToArray<T>(this IEnumerable<T> source) { Need(source); ICollection<T> c = source as ICollection<T>; if (c != null) { T[] r = new T[c.Count]; c.CopyTo(r, 0); return r; } return new List<T>(source).ToArray(); }
        public static List<T> ToList<T>(this IEnumerable<T> source) { Need(source); return new List<T>(source); }
        public static HashSet<T> ToHashSet<T>(this IEnumerable<T> source) { Need(source); return new HashSet<T>(source); }
        public static Dictionary<K, T> ToDictionary<T, K>(this IEnumerable<T> source, Func<T, K> keySelector) { return ToDictionary(source, keySelector, x => x, null); }
        public static Dictionary<K, T> ToDictionary<T, K>(this IEnumerable<T> source, Func<T, K> keySelector, IEqualityComparer<K> comparer) { return ToDictionary(source, keySelector, x => x, comparer); }
        public static Dictionary<K, E> ToDictionary<T, K, E>(this IEnumerable<T> source, Func<T, K> keySelector, Func<T, E> elementSelector) { return ToDictionary(source, keySelector, elementSelector, null); }
        public static Dictionary<K, E> ToDictionary<T, K, E>(this IEnumerable<T> source, Func<T, K> keySelector, Func<T, E> elementSelector, IEqualityComparer<K> comparer) { Need(source, keySelector, "keySelector"); Dictionary<K, E> d = new Dictionary<K, E>(comparer); foreach (T v in source) d.Add(keySelector(v), elementSelector(v)); return d; }
        public static IEnumerable<T> DefaultIfEmpty<T>(this IEnumerable<T> source) { return DefaultIfEmpty(source, default(T)); }
        public static IEnumerable<T> DefaultIfEmpty<T>(this IEnumerable<T> source, T defaultValue) { Need(source); return DefaultOf(source, defaultValue); }
        static IEnumerable<T> DefaultOf<T>(IEnumerable<T> s, T d) { bool any = false; foreach (T v in s) { any = true; yield return v; } if (!any) yield return d; }
        public static IEnumerable<T> OfType<T>(this IEnumerable source) { Need(source); return OfTypeOf<T>(source); }
        static IEnumerable<T> OfTypeOf<T>(IEnumerable s) { foreach (object o in s) if (o is T) yield return (T)o; }
        public static IEnumerable<T> Cast<T>(this IEnumerable source) { IEnumerable<T> t = source as IEnumerable<T>; if (t != null) return t; Need(source); return CastOf<T>(source); }
        static IEnumerable<T> CastOf<T>(IEnumerable s) { foreach (object o in s) yield return (T)o; }

        static bool Head<T>(IEnumerable<T> s, Func<T, bool> f, out T r) { foreach (T v in s) if (f == null || f(v)) { r = v; return true; } r = default(T); return false; }
        static bool Tail<T>(IEnumerable<T> s, Func<T, bool> f, out T r) { bool ok = false; r = default(T); IList<T> l = s as IList<T>; if (f == null && l != null) { if (l.Count == 0) return false; r = l[l.Count - 1]; return true; } foreach (T v in s) if (f == null || f(v)) { r = v; ok = true; } return ok; }
        static int Only<T>(IEnumerable<T> s, Func<T, bool> f, out T r) { int n = 0; r = default(T); foreach (T v in s) if (f == null || f(v)) { if (++n == 1) r = v; else if (f == null) break; } if (n > 1) r = default(T); return n; }
        public static T First<T>(this IEnumerable<T> source) { Need(source); T r; if (!Head(source, null, out r)) throw None(); return r; }
        public static T First<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); T r; if (!Head(source, predicate, out r)) throw NoMatch(); return r; }
        public static T FirstOrDefault<T>(this IEnumerable<T> source) { Need(source); T r; Head(source, null, out r); return r; }
        public static T FirstOrDefault<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); T r; Head(source, predicate, out r); return r; }
        public static T Last<T>(this IEnumerable<T> source) { Need(source); T r; if (!Tail(source, null, out r)) throw None(); return r; }
        public static T Last<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); T r; if (!Tail(source, predicate, out r)) throw NoMatch(); return r; }
        public static T LastOrDefault<T>(this IEnumerable<T> source) { Need(source); T r; Tail(source, null, out r); return r; }
        public static T LastOrDefault<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); T r; Tail(source, predicate, out r); return r; }
        public static T Single<T>(this IEnumerable<T> source) { Need(source); T r; int n = Only(source, null, out r); if (n == 0) throw None(); if (n > 1) throw Many(); return r; }
        public static T Single<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); T r; int n = Only(source, predicate, out r); if (n == 0) throw NoMatch(); if (n > 1) throw ManyMatch(); return r; }
        public static T SingleOrDefault<T>(this IEnumerable<T> source) { Need(source); T r; if (Only(source, null, out r) > 1) throw Many(); return r; }
        public static T SingleOrDefault<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); T r; if (Only(source, predicate, out r) > 1) throw ManyMatch(); return r; }
        static bool Nth<T>(IEnumerable<T> s, int i, out T r) { r = default(T); if (i < 0) return false; IList<T> l = s as IList<T>; if (l != null) { if (i >= l.Count) return false; r = l[i]; return true; } foreach (T v in s) if (i-- == 0) { r = v; return true; } return false; }
        public static T ElementAt<T>(this IEnumerable<T> source, int index) { Need(source); T r; if (!Nth(source, index, out r)) throw new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection."); return r; }
        public static T ElementAtOrDefault<T>(this IEnumerable<T> source, int index) { Need(source); T r; Nth(source, index, out r); return r; }
        public static bool Any<T>(this IEnumerable<T> source) { Need(source); using (IEnumerator<T> e = source.GetEnumerator()) return e.MoveNext(); }
        public static bool Any<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); foreach (T v in source) if (predicate(v)) return true; return false; }
        public static bool All<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); foreach (T v in source) if (!predicate(v)) return false; return true; }
        public static int Count<T>(this IEnumerable<T> source) { Need(source); ICollection<T> c = source as ICollection<T>; if (c != null) return c.Count; int n = 0; foreach (T v in source) n++; return n; }
        public static int Count<T>(this IEnumerable<T> source, Func<T, bool> predicate) { Need(source, predicate, "predicate"); int n = 0; foreach (T v in source) if (predicate(v)) n++; return n; }
        public static long LongCount<T>(this IEnumerable<T> source) { return Count(source); }
        public static long LongCount<T>(this IEnumerable<T> source, Func<T, bool> predicate) { return Count(source, predicate); }
        public static bool Contains<T>(this IEnumerable<T> source, T value) { ICollection<T> c = source as ICollection<T>; return c != null ? c.Contains(value) : Contains(source, value, null); }
        public static bool Contains<T>(this IEnumerable<T> source, T value, IEqualityComparer<T> comparer) { Need(source); if (comparer == null) comparer = EqualityComparer<T>.Default; foreach (T v in source) if (comparer.Equals(v, value)) return true; return false; }
        public static T Aggregate<T>(this IEnumerable<T> source, Func<T, T, T> func) { Need(source, func, "func"); bool any = false; T r = default(T); foreach (T v in source) { r = any ? func(r, v) : v; any = true; } if (!any) throw None(); return r; }
        public static A Aggregate<T, A>(this IEnumerable<T> source, A seed, Func<A, T, A> func) { Need(source, func, "func"); foreach (T v in source) seed = func(seed, v); return seed; }
        public static R Aggregate<T, A, R>(this IEnumerable<T> source, A seed, Func<A, T, A> func, Func<A, R> resultSelector) { return resultSelector(Aggregate(source, seed, func)); }
        public static int Sum(this IEnumerable<int> source) { Need(source); int n = 0; foreach (int v in source) checked { n += v; } return (int)n; }
        public static int? Sum(this IEnumerable<int?> source) { Need(source); int n = 0; foreach (int? v in source) if (v != null) checked { n += v.Value; } return (int)n; }
        public static double Average(this IEnumerable<int> source) { Need(source); long n = 0; long k = 0; foreach (int v in source) checked { n += v; k++; } if (k == 0) throw None(); return (double)((double)n / k); }
        public static double? Average(this IEnumerable<int?> source) { Need(source); long n = 0; long k = 0; foreach (int? v in source) if (v != null) checked { n += v.Value; k++; } if (k == 0) return null; return (double)((double)n / k); }
        public static int Sum<T>(this IEnumerable<T> source, Func<T, int> selector) { return Sum(Select(source, selector)); }
        public static double Average<T>(this IEnumerable<T> source, Func<T, int> selector) { return Average(Select(source, selector)); }
        public static int? Sum<T>(this IEnumerable<T> source, Func<T, int?> selector) { return Sum(Select(source, selector)); }
        public static double? Average<T>(this IEnumerable<T> source, Func<T, int?> selector) { return Average(Select(source, selector)); }
        public static int Max(this IEnumerable<int> source) { return Max<int>(source); }
        public static int Max<T>(this IEnumerable<T> source, Func<T, int> selector) { return Max<int>(Select(source, selector)); }
        public static int Min(this IEnumerable<int> source) { return Min<int>(source); }
        public static int Min<T>(this IEnumerable<T> source, Func<T, int> selector) { return Min<int>(Select(source, selector)); }
        public static int? Max(this IEnumerable<int?> source) { return Max<int?>(source); }
        public static int? Max<T>(this IEnumerable<T> source, Func<T, int?> selector) { return Max<int?>(Select(source, selector)); }
        public static int? Min(this IEnumerable<int?> source) { return Min<int?>(source); }
        public static int? Min<T>(this IEnumerable<T> source, Func<T, int?> selector) { return Min<int?>(Select(source, selector)); }
        public static long Sum(this IEnumerable<long> source) { Need(source); long n = 0; foreach (long v in source) checked { n += v; } return (long)n; }
        public static long? Sum(this IEnumerable<long?> source) { Need(source); long n = 0; foreach (long? v in source) if (v != null) checked { n += v.Value; } return (long)n; }
        public static double Average(this IEnumerable<long> source) { Need(source); long n = 0; long k = 0; foreach (long v in source) checked { n += v; k++; } if (k == 0) throw None(); return (double)((double)n / k); }
        public static double? Average(this IEnumerable<long?> source) { Need(source); long n = 0; long k = 0; foreach (long? v in source) if (v != null) checked { n += v.Value; k++; } if (k == 0) return null; return (double)((double)n / k); }
        public static long Sum<T>(this IEnumerable<T> source, Func<T, long> selector) { return Sum(Select(source, selector)); }
        public static double Average<T>(this IEnumerable<T> source, Func<T, long> selector) { return Average(Select(source, selector)); }
        public static long? Sum<T>(this IEnumerable<T> source, Func<T, long?> selector) { return Sum(Select(source, selector)); }
        public static double? Average<T>(this IEnumerable<T> source, Func<T, long?> selector) { return Average(Select(source, selector)); }
        public static long Max(this IEnumerable<long> source) { return Max<long>(source); }
        public static long Max<T>(this IEnumerable<T> source, Func<T, long> selector) { return Max<long>(Select(source, selector)); }
        public static long Min(this IEnumerable<long> source) { return Min<long>(source); }
        public static long Min<T>(this IEnumerable<T> source, Func<T, long> selector) { return Min<long>(Select(source, selector)); }
        public static long? Max(this IEnumerable<long?> source) { return Max<long?>(source); }
        public static long? Max<T>(this IEnumerable<T> source, Func<T, long?> selector) { return Max<long?>(Select(source, selector)); }
        public static long? Min(this IEnumerable<long?> source) { return Min<long?>(source); }
        public static long? Min<T>(this IEnumerable<T> source, Func<T, long?> selector) { return Min<long?>(Select(source, selector)); }
        public static float Sum(this IEnumerable<float> source) { Need(source); double n = 0; foreach (float v in source) checked { n += v; } return (float)n; }
        public static float? Sum(this IEnumerable<float?> source) { Need(source); double n = 0; foreach (float? v in source) if (v != null) checked { n += v.Value; } return (float)n; }
        public static float Average(this IEnumerable<float> source) { Need(source); double n = 0; long k = 0; foreach (float v in source) checked { n += v; k++; } if (k == 0) throw None(); return (float)((double)n / k); }
        public static float? Average(this IEnumerable<float?> source) { Need(source); double n = 0; long k = 0; foreach (float? v in source) if (v != null) checked { n += v.Value; k++; } if (k == 0) return null; return (float)((double)n / k); }
        public static float Sum<T>(this IEnumerable<T> source, Func<T, float> selector) { return Sum(Select(source, selector)); }
        public static float Average<T>(this IEnumerable<T> source, Func<T, float> selector) { return Average(Select(source, selector)); }
        public static float? Sum<T>(this IEnumerable<T> source, Func<T, float?> selector) { return Sum(Select(source, selector)); }
        public static float? Average<T>(this IEnumerable<T> source, Func<T, float?> selector) { return Average(Select(source, selector)); }
        public static float Max(this IEnumerable<float> source) { return Max<float>(source); }
        public static float Max<T>(this IEnumerable<T> source, Func<T, float> selector) { return Max<float>(Select(source, selector)); }
        public static float Min(this IEnumerable<float> source) { return Min<float>(source); }
        public static float Min<T>(this IEnumerable<T> source, Func<T, float> selector) { return Min<float>(Select(source, selector)); }
        public static float? Max(this IEnumerable<float?> source) { return Max<float?>(source); }
        public static float? Max<T>(this IEnumerable<T> source, Func<T, float?> selector) { return Max<float?>(Select(source, selector)); }
        public static float? Min(this IEnumerable<float?> source) { return Min<float?>(source); }
        public static float? Min<T>(this IEnumerable<T> source, Func<T, float?> selector) { return Min<float?>(Select(source, selector)); }
        public static double Sum(this IEnumerable<double> source) { Need(source); double n = 0; foreach (double v in source) checked { n += v; } return (double)n; }
        public static double? Sum(this IEnumerable<double?> source) { Need(source); double n = 0; foreach (double? v in source) if (v != null) checked { n += v.Value; } return (double)n; }
        public static double Average(this IEnumerable<double> source) { Need(source); double n = 0; long k = 0; foreach (double v in source) checked { n += v; k++; } if (k == 0) throw None(); return (double)((double)n / k); }
        public static double? Average(this IEnumerable<double?> source) { Need(source); double n = 0; long k = 0; foreach (double? v in source) if (v != null) checked { n += v.Value; k++; } if (k == 0) return null; return (double)((double)n / k); }
        public static double Sum<T>(this IEnumerable<T> source, Func<T, double> selector) { return Sum(Select(source, selector)); }
        public static double Average<T>(this IEnumerable<T> source, Func<T, double> selector) { return Average(Select(source, selector)); }
        public static double? Sum<T>(this IEnumerable<T> source, Func<T, double?> selector) { return Sum(Select(source, selector)); }
        public static double? Average<T>(this IEnumerable<T> source, Func<T, double?> selector) { return Average(Select(source, selector)); }
        public static double Max(this IEnumerable<double> source) { return Max<double>(source); }
        public static double Max<T>(this IEnumerable<T> source, Func<T, double> selector) { return Max<double>(Select(source, selector)); }
        public static double Min(this IEnumerable<double> source) { return Min<double>(source); }
        public static double Min<T>(this IEnumerable<T> source, Func<T, double> selector) { return Min<double>(Select(source, selector)); }
        public static double? Max(this IEnumerable<double?> source) { return Max<double?>(source); }
        public static double? Max<T>(this IEnumerable<T> source, Func<T, double?> selector) { return Max<double?>(Select(source, selector)); }
        public static double? Min(this IEnumerable<double?> source) { return Min<double?>(source); }
        public static double? Min<T>(this IEnumerable<T> source, Func<T, double?> selector) { return Min<double?>(Select(source, selector)); }
        public static decimal Sum(this IEnumerable<decimal> source) { Need(source); decimal n = 0; foreach (decimal v in source) checked { n += v; } return (decimal)n; }
        public static decimal? Sum(this IEnumerable<decimal?> source) { Need(source); decimal n = 0; foreach (decimal? v in source) if (v != null) checked { n += v.Value; } return (decimal)n; }
        public static decimal Average(this IEnumerable<decimal> source) { Need(source); decimal n = 0; long k = 0; foreach (decimal v in source) checked { n += v; k++; } if (k == 0) throw None(); return (decimal)((decimal)n / k); }
        public static decimal? Average(this IEnumerable<decimal?> source) { Need(source); decimal n = 0; long k = 0; foreach (decimal? v in source) if (v != null) checked { n += v.Value; k++; } if (k == 0) return null; return (decimal)((decimal)n / k); }
        public static decimal Sum<T>(this IEnumerable<T> source, Func<T, decimal> selector) { return Sum(Select(source, selector)); }
        public static decimal Average<T>(this IEnumerable<T> source, Func<T, decimal> selector) { return Average(Select(source, selector)); }
        public static decimal? Sum<T>(this IEnumerable<T> source, Func<T, decimal?> selector) { return Sum(Select(source, selector)); }
        public static decimal? Average<T>(this IEnumerable<T> source, Func<T, decimal?> selector) { return Average(Select(source, selector)); }
        public static decimal Max(this IEnumerable<decimal> source) { return Max<decimal>(source); }
        public static decimal Max<T>(this IEnumerable<T> source, Func<T, decimal> selector) { return Max<decimal>(Select(source, selector)); }
        public static decimal Min(this IEnumerable<decimal> source) { return Min<decimal>(source); }
        public static decimal Min<T>(this IEnumerable<T> source, Func<T, decimal> selector) { return Min<decimal>(Select(source, selector)); }
        public static decimal? Max(this IEnumerable<decimal?> source) { return Max<decimal?>(source); }
        public static decimal? Max<T>(this IEnumerable<T> source, Func<T, decimal?> selector) { return Max<decimal?>(Select(source, selector)); }
        public static decimal? Min(this IEnumerable<decimal?> source) { return Min<decimal?>(source); }
        public static decimal? Min<T>(this IEnumerable<T> source, Func<T, decimal?> selector) { return Min<decimal?>(Select(source, selector)); }
        // 값 형이면 비었을 때 예외, 참조 형이면 null. null은 건너뛴다
        static bool Pick<T>(IEnumerable<T> s, int sign, out T r) {
            Need(s);
            Comparer<T> c = Comparer<T>.Default;
            bool any = false;
            r = default(T);
            foreach (T v in s) { if (v == null) continue; if (!any || c.Compare(v, r) * sign > 0) r = v; any = true; }
            if (!any && default(T) != null) throw None();
            return any;
        }
        public static T Max<T>(this IEnumerable<T> source) { T r; Pick(source, 1, out r); return r; }
        public static T Min<T>(this IEnumerable<T> source) { T r; Pick(source, -1, out r); return r; }
        public static R Max<T, R>(this IEnumerable<T> source, Func<T, R> selector) { return Max(Select(source, selector)); }
        public static R Min<T, R>(this IEnumerable<T> source, Func<T, R> selector) { return Min(Select(source, selector)); }
    }
}
