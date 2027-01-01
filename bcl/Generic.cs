// 제네릭 목록들.
using System.Collections.ObjectModel;
using System.Runtime.CompilerServices;
using System.Runtime.Serialization;

namespace System.Collections.Generic {
    public interface IEnumerator<out T> : IDisposable, IEnumerator { new T Current { get; } }
    public interface IEnumerable<out T> : IEnumerable { new IEnumerator<T> GetEnumerator(); }
    public interface ICollection<T> : IEnumerable<T> { int Count { get; } bool IsReadOnly { get; } void Add(T item); void Clear(); bool Contains(T item); void CopyTo(T[] array, int arrayIndex); bool Remove(T item); }
    public interface IList<T> : ICollection<T> { T this[int index] { get; set; } int IndexOf(T item); void Insert(int index, T item); void RemoveAt(int index); }
    public interface IReadOnlyCollection<out T> : IEnumerable<T> { int Count { get; } }
    public interface IReadOnlyList<out T> : IReadOnlyCollection<T> { T this[int index] { get; } }
    public interface IDictionary<TKey, TValue> : ICollection<KeyValuePair<TKey, TValue>> { TValue this[TKey key] { get; set; } ICollection<TKey> Keys { get; } ICollection<TValue> Values { get; } bool ContainsKey(TKey key); void Add(TKey key, TValue value); bool Remove(TKey key); bool TryGetValue(TKey key, out TValue value); }
    public interface IReadOnlyDictionary<TKey, TValue> : IReadOnlyCollection<KeyValuePair<TKey, TValue>> { bool ContainsKey(TKey key); bool TryGetValue(TKey key, out TValue value); TValue this[TKey key] { get; } IEnumerable<TKey> Keys { get; } IEnumerable<TValue> Values { get; } }
    public interface ISet<T> : ICollection<T> { new bool Add(T item); void UnionWith(IEnumerable<T> other); void IntersectWith(IEnumerable<T> other); void ExceptWith(IEnumerable<T> other); void SymmetricExceptWith(IEnumerable<T> other); bool IsSubsetOf(IEnumerable<T> other); bool IsSupersetOf(IEnumerable<T> other); bool IsProperSupersetOf(IEnumerable<T> other); bool IsProperSubsetOf(IEnumerable<T> other); bool Overlaps(IEnumerable<T> other); bool SetEquals(IEnumerable<T> other); }
    public interface IComparer<in T> { int Compare(T x, T y); }
    public interface IEqualityComparer<in T> { bool Equals(T x, T y); int GetHashCode(T obj); }
    [Serializable] public struct KeyValuePair<TKey, TValue> {
        TKey _k; TValue _v;
        public KeyValuePair(TKey key, TValue value) { _k = key; _v = value; }
        public TKey Key { get { return _k; } }
        public TValue Value { get { return _v; } }
        public override string ToString() { return "[" + (_k == null ? "" : _k.ToString()) + ", " + (_v == null ? "" : _v.ToString()) + "]"; }
    }

    [Serializable] public abstract class Comparer<T> : IComparer, IComparer<T> {
        static Comparer<T> _d;
        public static Comparer<T> Default { get { return _d ?? (_d = Pick()); } }
        static Comparer<T> Pick() {
            Type t = typeof(T);
            if (typeof(IComparable<T>).IsAssignableFrom(t)) return (Comparer<T>)Type.Bare(typeof(Direct<>), t);
            Type u = Nullable.GetUnderlyingType(t);
            if (u != null && Type.Fill(typeof(IComparable<>), u).IsAssignableFrom(u)) return (Comparer<T>)Type.Bare(typeof(Maybe<>), u);
            return new Any();
        }
        public static Comparer<T> Create(Comparison<T> comparison) { if (comparison == null) throw new ArgumentNullException("comparison"); return new By(comparison); }
        public abstract int Compare(T x, T y);
        int IComparer.Compare(object x, object y) { if (x == null) return y == null ? 0 : -1; if (y == null) return 1; if (x is T && y is T) return Compare((T)x, (T)y); throw new ArgumentException("Type of argument is not compatible with the generic comparer."); }
        [Serializable] sealed class Any : Comparer<T> { public override int Compare(T x, T y) { return Comparer.Default.Compare(x, y); } }
        [Serializable] sealed class By : Comparer<T> { Comparison<T> _c; public By(Comparison<T> c) { _c = c; } public override int Compare(T x, T y) { return _c(x, y); } }
    }
    [Serializable] sealed class Direct<T> : Comparer<T> where T : IComparable<T> { public override int Compare(T x, T y) { return x != null ? y != null ? x.CompareTo(y) : 1 : y != null ? -1 : 0; } }
    [Serializable] sealed class Maybe<T> : Comparer<T?> where T : struct, IComparable<T> { public override int Compare(T? x, T? y) { return x.HasValue ? y.HasValue ? x._value.CompareTo(y._value) : 1 : y.HasValue ? -1 : 0; } }
    [Serializable] public abstract class EqualityComparer<T> : IEqualityComparer, IEqualityComparer<T> {
        static EqualityComparer<T> _d;
        public static EqualityComparer<T> Default { get { return _d ?? (_d = Pick()); } }
        static EqualityComparer<T> Pick() {
            Type t = typeof(T);
            if (typeof(IEquatable<T>).IsAssignableFrom(t)) return (EqualityComparer<T>)Type.Bare(typeof(Same<>), t);
            Type u = Nullable.GetUnderlyingType(t);
            if (u != null && Type.Fill(typeof(IEquatable<>), u).IsAssignableFrom(u)) return (EqualityComparer<T>)Type.Bare(typeof(SameMaybe<>), u);
            return new Any();
        }
        public abstract bool Equals(T x, T y);
        public abstract int GetHashCode(T obj);
        bool IEqualityComparer.Equals(object x, object y) { if (x == y) return true; if (x == null || y == null) return false; if (x is T && y is T) return Equals((T)x, (T)y); throw new ArgumentException("Type of argument is not compatible with the generic comparer."); }
        int IEqualityComparer.GetHashCode(object o) { if (o == null) return 0; if (o is T) return GetHashCode((T)o); throw new ArgumentException("Type of argument is not compatible with the generic comparer."); }
        [Serializable] sealed class Any : EqualityComparer<T> { public override bool Equals(T x, T y) { return x != null ? y != null && x.Equals(y) : y == null; } public override int GetHashCode(T o) { return o == null ? 0 : o.GetHashCode(); } }
    }
    [Serializable] sealed class Same<T> : EqualityComparer<T> where T : IEquatable<T> { public override bool Equals(T x, T y) { return x != null ? y != null && x.Equals(y) : y == null; } public override int GetHashCode(T o) { return o == null ? 0 : o.GetHashCode(); } }
    [Serializable] sealed class SameMaybe<T> : EqualityComparer<T?> where T : struct, IEquatable<T> { public override bool Equals(T? x, T? y) { return x.HasValue ? y.HasValue && x._value.Equals(y._value) : !y.HasValue; } public override int GetHashCode(T? o) { return o.GetHashCode(); } }

    [Serializable] public class List<T> : IList<T>, IList, IReadOnlyList<T> {
        public int FindLastIndex(int startIndex, Predicate<T> match) { return FindLastIndex(startIndex, startIndex + 1, match); }
        public int FindLastIndex(int startIndex, int count, Predicate<T> match) {
            if (match == null) throw new ArgumentNullException("match");
            if (_n == 0 ? startIndex != -1 : (uint)startIndex >= (uint)_n) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (count < 0 || startIndex - count + 1 < 0) throw new ArgumentOutOfRangeException("count", "Count must be positive and count must refer to a location within the string/array/collection.");
            for (int i = startIndex; i > startIndex - count; i--) if (match(_a[i])) return i;
            return -1;
        }
        public int LastIndexOf(T item, int index, int count) { return _n == 0 ? -1 : Array.LastIndexOf(_a, item, index, count); }

        T[] _a; int _n, _ver;
        static readonly T[] None = new T[0];
        public List() { _a = None; }
        public List(int capacity) { if (capacity < 0) throw new ArgumentOutOfRangeException("capacity", "Non-negative number required."); _a = capacity == 0 ? None : new T[capacity]; }
        public List(IEnumerable<T> collection) {
            if (collection == null) throw new ArgumentNullException("collection");
            ICollection<T> c = collection as ICollection<T>;
            _a = None;
            if (c != null) { int n = c.Count; if (n > 0) { _a = new T[n]; c.CopyTo(_a, 0); _n = n; } }
            else foreach (T v in collection) Add(v);
        }
        static Exception Out() { return new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection."); }
        static Exception Short() { return new ArgumentException("Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection."); }
        void Range(int index, int count) { if (index < 0) throw new ArgumentOutOfRangeException("index", "Non-negative number required."); if (count < 0) throw new ArgumentOutOfRangeException("count", "Non-negative number required."); if (_n - index < count) throw Short(); }
        public int Capacity { get { return _a.Length; } set { if (value < _n) throw new ArgumentOutOfRangeException("value", "capacity was less than the current size."); if (value != _a.Length) { T[] a = new T[value]; Array.Copy(_a, a, _n); _a = a; } } }
        public int Count { get { return _n; } }
        public T this[int index] { get { if ((uint)index >= (uint)_n) throw Out(); return _a[index]; } set { if ((uint)index >= (uint)_n) throw Out(); _a[index] = value; _ver++; } }
        void Room(int n) { if (_a.Length < n) Capacity = Math.Max(n, _a.Length == 0 ? 4 : _a.Length * 2); }
        public void Add(T item) { if (_n == _a.Length) Room(_n + 1); _a[_n++] = item; _ver++; }
        public void AddRange(IEnumerable<T> collection) { InsertRange(_n, collection); }
        public ReadOnlyCollection<T> AsReadOnly() { return new ReadOnlyCollection<T>(this); }
        public int BinarySearch(T item) { return Array.BinarySearch(_a, 0, _n, item, null); }
        public int BinarySearch(T item, IComparer<T> comparer) { return Array.BinarySearch(_a, 0, _n, item, comparer); }
        public int BinarySearch(int index, int count, T item, IComparer<T> comparer) { Range(index, count); return Array.BinarySearch(_a, index, count, item, comparer); }
        public void Clear() { if (_n > 0) { Array.Clear(_a, 0, _n); _n = 0; } _ver++; }
        public bool Contains(T item) { return _n > 0 && IndexOf(item) >= 0; }
        public List<TOutput> ConvertAll<TOutput>(Converter<T, TOutput> converter) { if (converter == null) throw new ArgumentNullException("converter"); List<TOutput> r = new List<TOutput>(_n); for (int i = 0; i < _n; i++) r.Add(converter(_a[i])); return r; }
        public void CopyTo(T[] array) { CopyTo(array, 0); }
        public void CopyTo(T[] array, int arrayIndex) { Array.Copy(_a, 0, array, arrayIndex, _n); }
        public void CopyTo(int index, T[] array, int arrayIndex, int count) { if (_n - index < count) throw Short(); Array.Copy(_a, index, array, arrayIndex, count); }
        public bool Exists(Predicate<T> match) { return FindIndex(match) >= 0; }
        public T Find(Predicate<T> match) { int i = FindIndex(match); return i < 0 ? default(T) : _a[i]; }
        public List<T> FindAll(Predicate<T> match) { if (match == null) throw new ArgumentNullException("match"); List<T> r = new List<T>(); for (int i = 0; i < _n; i++) if (match(_a[i])) r.Add(_a[i]); return r; }
        public int FindIndex(Predicate<T> match) { return FindIndex(0, _n, match); }
        public int FindIndex(int startIndex, Predicate<T> match) { return FindIndex(startIndex, _n - startIndex, match); }
        public int FindIndex(int startIndex, int count, Predicate<T> match) {
            if ((uint)startIndex > (uint)_n) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (count < 0 || startIndex > _n - count) throw new ArgumentOutOfRangeException("count", "Count must be positive and count must refer to a location within the string/array/collection.");
            if (match == null) throw new ArgumentNullException("match");
            for (int i = startIndex; i < startIndex + count; i++) if (match(_a[i])) return i;
            return -1;
        }
        public T FindLast(Predicate<T> match) { int i = FindLastIndex(match); return i < 0 ? default(T) : _a[i]; }
        public int FindLastIndex(Predicate<T> match) { if (match == null) throw new ArgumentNullException("match"); for (int i = _n - 1; i >= 0; i--) if (match(_a[i])) return i; return -1; }
        public void ForEach(Action<T> action) { if (action == null) throw new ArgumentNullException("action"); int v = _ver; for (int i = 0; i < _n; i++) { if (v != _ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute."); action(_a[i]); } }
        public List<T> GetRange(int index, int count) { Range(index, count); List<T> r = new List<T>(count); Array.Copy(_a, index, r._a, 0, count); r._n = count; return r; }
        public int IndexOf(T item) { return Array.IndexOf(_a, item, 0, _n); }
        public int IndexOf(T item, int index) { if (index > _n) throw Out(); return Array.IndexOf(_a, item, index, _n - index); }
        public int IndexOf(T item, int index, int count) { if (index > _n) throw Out(); return Array.IndexOf(_a, item, index, count); }
        public int LastIndexOf(T item) { return _n == 0 ? -1 : Array.LastIndexOf(_a, item, _n - 1, _n); }
        public int LastIndexOf(T item, int index) { return _n == 0 ? -1 : Array.LastIndexOf(_a, item, index, index + 1); }
        public void Insert(int index, T item) { if ((uint)index > (uint)_n) throw new ArgumentOutOfRangeException("index", "Index must be within the bounds of the List."); Room(_n + 1); if (index < _n) Array.Copy(_a, index, _a, index + 1, _n - index); _a[index] = item; _n++; _ver++; }
        public void InsertRange(int index, IEnumerable<T> collection) {
            if (collection == null) throw new ArgumentNullException("collection");
            if ((uint)index > (uint)_n) throw Out();
            ICollection<T> c = collection as ICollection<T>;
            if (c != null) {
                int k = c.Count;
                if (k > 0) {
                    // 자기 자신을 넣는 경우도 있어 먼저 따로 담는다
                    T[] t = new T[k];
                    c.CopyTo(t, 0);
                    Room(_n + k);
                    if (index < _n) Array.Copy(_a, index, _a, index + k, _n - index);
                    Array.Copy(t, 0, _a, index, k);
                    _n += k;
                }
            }
            else foreach (T v in collection) Insert(index++, v);
            _ver++;
        }
        public bool Remove(T item) { int i = IndexOf(item); if (i < 0) return false; RemoveAt(i); return true; }
        public int RemoveAll(Predicate<T> match) {
            if (match == null) throw new ArgumentNullException("match");
            int j = 0;
            for (int i = 0; i < _n; i++) if (!match(_a[i])) _a[j++] = _a[i];
            int r = _n - j;
            Array.Clear(_a, j, r);
            _n = j;
            _ver++;
            return r;
        }
        public void RemoveAt(int index) { if ((uint)index >= (uint)_n) throw Out(); _n--; if (index < _n) Array.Copy(_a, index + 1, _a, index, _n - index); _a[_n] = default(T); _ver++; }
        public void RemoveRange(int index, int count) { Range(index, count); if (count == 0) return; _n -= count; if (index < _n) Array.Copy(_a, index + count, _a, index, _n - index); Array.Clear(_a, _n, count); _ver++; }
        public void Reverse() { Reverse(0, _n); }
        public void Reverse(int index, int count) { Range(index, count); Array.Turn(_a, index, count); _ver++; }
        public void Sort() { Array.Sort<T>(_a, 0, _n, null); _ver++; }
        public void Sort(IComparer<T> comparer) { Array.Sort<T>(_a, 0, _n, comparer); _ver++; }
        public void Sort(int index, int count, IComparer<T> comparer) { Range(index, count); Array.Sort<T>(_a, index, count, comparer); _ver++; }
        public void Sort(Comparison<T> comparison) { if (comparison == null) throw new ArgumentNullException("comparison"); if (_n > 0) Array.Sort<T>(_a, 0, _n, Comparer<T>.Create(comparison)); }
        public T[] ToArray() { T[] r = new T[_n]; Array.Copy(_a, r, _n); return r; }
        public void TrimExcess() { if (_n < (int)(_a.Length * 0.9)) Capacity = _n; }
        public bool TrueForAll(Predicate<T> match) { if (match == null) throw new ArgumentNullException("match"); for (int i = 0; i < _n; i++) if (!match(_a[i])) return false; return true; }
        bool ICollection<T>.IsReadOnly { get { return false; } }
        bool IList.IsReadOnly { get { return false; } }
        bool IList.IsFixedSize { get { return false; } }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        static T Cast(object v) { try { return (T)v; } catch (InvalidCastException) { throw new ArgumentException("The value \"" + v + "\" is not of type \"" + typeof(T) + "\" and cannot be used in this generic collection.", "value"); } }
        static bool Fits(object v) { return v is T || v == null && default(T) == null; }
        object IList.this[int index] { get { return this[index]; } set { this[index] = Cast(value); } }
        int IList.Add(object item) { Add(Cast(item)); return _n - 1; }
        bool IList.Contains(object item) { return Fits(item) && Contains((T)item); }
        int IList.IndexOf(object item) { return Fits(item) ? IndexOf((T)item) : -1; }
        void IList.Insert(int index, object item) { Insert(index, Cast(item)); }
        void IList.Remove(object item) { if (Fits(item)) Remove((T)item); }
        void ICollection.CopyTo(Array array, int index) { Array.Copy(_a, 0, array, index, _n); }
        public Enumerator GetEnumerator() { return new Enumerator(this); }
        IEnumerator<T> IEnumerable<T>.GetEnumerator() { return new Enumerator(this); }
        IEnumerator IEnumerable.GetEnumerator() { return new Enumerator(this); }
        [Serializable] public struct Enumerator : IEnumerator<T> {
            List<T> _l; int _i, _v; T _c;
            internal Enumerator(List<T> l) { _l = l; _i = 0; _v = l._ver; _c = default(T); }
            public void Dispose() { }
            public bool MoveNext() {
                List<T> l = _l;
                if (_v == l._ver && (uint)_i < (uint)l._n) { _c = l._a[_i++]; return true; }
                if (_v != l._ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute.");
                _i = l._n + 1;
                _c = default(T);
                return false;
            }
            public T Current { get { return _c; } }
            object IEnumerator.Current { get { if (_i == 0 || _i == _l._n + 1) throw new InvalidOperationException("Enumeration has either not started or has already finished."); return _c; } }
            void IEnumerator.Reset() { if (_v != _l._ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute."); _i = 0; _c = default(T); }
        }
    }

    [Serializable] public class Dictionary<TKey, TValue> : IDictionary<TKey, TValue>, IDictionary, IReadOnlyDictionary<TKey, TValue>, ISerializable, IDeserializationCallback {
        struct Entry { public int hash, next; public TKey key; public TValue value; }
        int[] _b; Entry[] _e; int _used, _ver, _free = -1, _frees;
        IEqualityComparer<TKey> _c;
        public Dictionary() : this(0, null) { }
        public Dictionary(int capacity) : this(capacity, null) { }
        public Dictionary(IEqualityComparer<TKey> comparer) : this(0, comparer) { }
        public Dictionary(int capacity, IEqualityComparer<TKey> comparer) { if (capacity < 0) throw new ArgumentOutOfRangeException("capacity", "Non-negative number required."); if (capacity > 0) Start(capacity); _c = comparer ?? EqualityComparer<TKey>.Default; }
        public Dictionary(IDictionary<TKey, TValue> dictionary) : this(dictionary, null) { }
        public Dictionary(IDictionary<TKey, TValue> dictionary, IEqualityComparer<TKey> comparer) : this(dictionary == null ? 0 : dictionary.Count, comparer) { if (dictionary == null) throw new ArgumentNullException("dictionary"); foreach (KeyValuePair<TKey, TValue> p in dictionary) Add(p.Key, p.Value); }
        SerializationInfo _si;
        // 열쇠의 해시는 다 되살아난 뒤에야 알 수 있어 OnDeserialization까지 미룬다
        protected Dictionary(SerializationInfo info, StreamingContext context) { _si = info; }
        public virtual void GetObjectData(SerializationInfo info, StreamingContext context) { if (info == null) throw new ArgumentNullException("info"); info.AddValue("Version", _ver); info.AddValue("Comparer", _c, typeof(IEqualityComparer<TKey>)); info.AddValue("HashSize", _b == null ? 0 : _b.Length); if (_b != null) { KeyValuePair<TKey, TValue>[] a = new KeyValuePair<TKey, TValue>[Count]; ((ICollection<KeyValuePair<TKey, TValue>>)this).CopyTo(a, 0); info.AddValue("KeyValuePairs", a, typeof(KeyValuePair<TKey, TValue>[])); } }
        public virtual void OnDeserialization(object sender) { SerializationInfo i = _si; if (i == null) return; _si = null; _c = (IEqualityComparer<TKey>)i.GetValue("Comparer", typeof(IEqualityComparer<TKey>)) ?? EqualityComparer<TKey>.Default; int n = i.GetInt32("HashSize"); if (n != 0) { Start(n); foreach (KeyValuePair<TKey, TValue> p in (KeyValuePair<TKey, TValue>[])i.GetValue("KeyValuePairs", typeof(KeyValuePair<TKey, TValue>[]))) Insert(p.Key, p.Value, true); } _ver = i.GetInt32("Version"); }
        void Start(int n) { n = Primes.Next(n); _b = new int[n]; for (int i = 0; i < n; i++) _b[i] = -1; _e = new Entry[n]; _free = -1; }
        public IEqualityComparer<TKey> Comparer { get { return _c; } }
        public int Count { get { return _used - _frees; } }
        int Find(TKey key) {
            if (key == null) throw new ArgumentNullException("key");
            if (_b == null) return -1;
            int h = _c.GetHashCode(key) & int.MaxValue;
            for (int i = _b[h % _b.Length]; i >= 0; i = _e[i].next) if (_e[i].hash == h && _c.Equals(_e[i].key, key)) return i;
            return -1;
        }
        void Insert(TKey key, TValue value, bool add) {
            if (key == null) throw new ArgumentNullException("key");
            if (_b == null) Start(0);
            int h = _c.GetHashCode(key) & int.MaxValue, k = h % _b.Length;
            for (int i = _b[k]; i >= 0; i = _e[i].next)
                if (_e[i].hash == h && _c.Equals(_e[i].key, key)) {
                    if (add) throw new ArgumentException("An item with the same key has already been added.");
                    _e[i].value = value;
                    _ver++;
                    return;
                }
            int at;
            if (_frees > 0) { at = _free; _free = _e[at].next; _frees--; }
            else {
                if (_used == _e.Length) {
                    int n = Primes.Expand(_used);
                    int[] b = new int[n];
                    for (int i = 0; i < n; i++) b[i] = -1;
                    Entry[] e = new Entry[n];
                    Array.Copy(_e, e, _used);
                    for (int i = 0; i < _used; i++) if (e[i].hash >= 0) { int j = e[i].hash % n; e[i].next = b[j]; b[j] = i; }
                    _b = b; _e = e;
                    k = h % n;
                }
                at = _used++;
            }
            _e[at].hash = h; _e[at].next = _b[k]; _e[at].key = key; _e[at].value = value;
            _b[k] = at;
            _ver++;
        }
        public TValue this[TKey key] { get { int i = Find(key); if (i < 0) throw new KeyNotFoundException(); return _e[i].value; } set { Insert(key, value, false); } }
        public void Add(TKey key, TValue value) { Insert(key, value, true); }
        public bool ContainsKey(TKey key) { return Find(key) >= 0; }
        public bool ContainsValue(TValue value) { EqualityComparer<TValue> c = EqualityComparer<TValue>.Default; for (int i = 0; i < _used; i++) if (_e[i].hash >= 0 && c.Equals(_e[i].value, value)) return true; return false; }
        public bool TryGetValue(TKey key, out TValue value) { int i = Find(key); value = i < 0 ? default(TValue) : _e[i].value; return i >= 0; }
        public bool Remove(TKey key) {
            if (key == null) throw new ArgumentNullException("key");
            if (_b == null) return false;
            int h = _c.GetHashCode(key) & int.MaxValue, k = h % _b.Length, last = -1;
            for (int i = _b[k]; i >= 0; last = i, i = _e[i].next)
                if (_e[i].hash == h && _c.Equals(_e[i].key, key)) {
                    if (last < 0) _b[k] = _e[i].next; else _e[last].next = _e[i].next;
                    _e[i].hash = -1; _e[i].next = _free; _e[i].key = default(TKey); _e[i].value = default(TValue);
                    _free = i; _frees++; _ver++;
                    return true;
                }
            return false;
        }
        public void Clear() { if (_used == 0) return; for (int i = 0; i < _b.Length; i++) _b[i] = -1; Array.Clear(_e, 0, _used); _free = -1; _used = _frees = 0; _ver++; }
        public KeyCollection Keys { get { return new KeyCollection(this); } }
        public ValueCollection Values { get { return new ValueCollection(this); } }
        ICollection<TKey> IDictionary<TKey, TValue>.Keys { get { return Keys; } }
        ICollection<TValue> IDictionary<TKey, TValue>.Values { get { return Values; } }
        IEnumerable<TKey> IReadOnlyDictionary<TKey, TValue>.Keys { get { return Keys; } }
        IEnumerable<TValue> IReadOnlyDictionary<TKey, TValue>.Values { get { return Values; } }
        ICollection IDictionary.Keys { get { return Keys; } }
        ICollection IDictionary.Values { get { return Values; } }
        bool ICollection<KeyValuePair<TKey, TValue>>.IsReadOnly { get { return false; } }
        void ICollection<KeyValuePair<TKey, TValue>>.Add(KeyValuePair<TKey, TValue> p) { Add(p.Key, p.Value); }
        bool Has(KeyValuePair<TKey, TValue> p) { int i = Find(p.Key); return i >= 0 && EqualityComparer<TValue>.Default.Equals(_e[i].value, p.Value); }
        bool ICollection<KeyValuePair<TKey, TValue>>.Contains(KeyValuePair<TKey, TValue> p) { return Has(p); }
        bool ICollection<KeyValuePair<TKey, TValue>>.Remove(KeyValuePair<TKey, TValue> p) { return Has(p) && Remove(p.Key); }
        void ICollection<KeyValuePair<TKey, TValue>>.CopyTo(KeyValuePair<TKey, TValue>[] array, int index) { foreach (KeyValuePair<TKey, TValue> p in this) array[index++] = p; }
        void ICollection.CopyTo(Array array, int index) { if (array is DictionaryEntry[]) foreach (KeyValuePair<TKey, TValue> p in this) array.SetValue(new DictionaryEntry(p.Key, p.Value), index++); else foreach (KeyValuePair<TKey, TValue> p in this) array.SetValue(p, index++); }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        bool IDictionary.IsFixedSize { get { return false; } }
        bool IDictionary.IsReadOnly { get { return false; } }
        object IDictionary.this[object key] { get { TValue v; return key is TKey && TryGetValue((TKey)key, out v) ? (object)v : null; } set { this[(TKey)key] = (TValue)value; } }
        void IDictionary.Add(object key, object value) { Add((TKey)key, (TValue)value); }
        bool IDictionary.Contains(object key) { if (key == null) throw new ArgumentNullException("key"); return key is TKey && ContainsKey((TKey)key); }
        void IDictionary.Remove(object key) { if (key is TKey) Remove((TKey)key); }
        IDictionaryEnumerator IDictionary.GetEnumerator() { return new Enumerator(this, true); }
        public Enumerator GetEnumerator() { return new Enumerator(this, false); }
        IEnumerator<KeyValuePair<TKey, TValue>> IEnumerable<KeyValuePair<TKey, TValue>>.GetEnumerator() { return new Enumerator(this, false); }
        IEnumerator IEnumerable.GetEnumerator() { return new Enumerator(this, false); }
        [Serializable] public struct Enumerator : IEnumerator<KeyValuePair<TKey, TValue>>, IDictionaryEnumerator {
            Dictionary<TKey, TValue> _d; int _i, _v; bool _old; KeyValuePair<TKey, TValue> _c;
            internal Enumerator(Dictionary<TKey, TValue> d, bool old) { _d = d; _i = 0; _v = d._ver; _old = old; _c = new KeyValuePair<TKey, TValue>(); }
            public bool MoveNext() {
                if (_v != _d._ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute.");
                while (_i < _d._used) { int i = _i++; if (_d._e[i].hash >= 0) { _c = new KeyValuePair<TKey, TValue>(_d._e[i].key, _d._e[i].value); return true; } }
                _i = _d._used + 1;
                _c = new KeyValuePair<TKey, TValue>();
                return false;
            }
            public KeyValuePair<TKey, TValue> Current { get { return _c; } }
            public void Dispose() { }
            void Here() { if (_i == 0 || _i == _d._used + 1) throw new InvalidOperationException("Enumeration has either not started or has already finished."); }
            object IEnumerator.Current { get { Here(); return _old ? new DictionaryEntry(_c.Key, _c.Value) : (object)_c; } }
            void IEnumerator.Reset() { if (_v != _d._ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute."); _i = 0; _c = new KeyValuePair<TKey, TValue>(); }
            DictionaryEntry IDictionaryEnumerator.Entry { get { Here(); return new DictionaryEntry(_c.Key, _c.Value); } }
            object IDictionaryEnumerator.Key { get { Here(); return _c.Key; } }
            object IDictionaryEnumerator.Value { get { Here(); return _c.Value; } }
        }
        [Serializable] public sealed class KeyCollection : ICollection<TKey>, ICollection, IReadOnlyCollection<TKey> {
            Dictionary<TKey, TValue> _d;
            public KeyCollection(Dictionary<TKey, TValue> dictionary) { if (dictionary == null) throw new ArgumentNullException("dictionary"); _d = dictionary; }
            public int Count { get { return _d.Count; } }
            public void CopyTo(TKey[] array, int index) { if (array == null) throw new ArgumentNullException("array"); for (int i = 0; i < _d._used; i++) if (_d._e[i].hash >= 0) array[index++] = _d._e[i].key; }
            void ICollection.CopyTo(Array array, int index) { foreach (TKey k in this) array.SetValue(k, index++); }
            bool ICollection<TKey>.IsReadOnly { get { return true; } }
            void ICollection<TKey>.Add(TKey item) { throw new NotSupportedException("Mutating a key collection derived from a dictionary is not allowed."); }
            void ICollection<TKey>.Clear() { throw new NotSupportedException("Mutating a key collection derived from a dictionary is not allowed."); }
            bool ICollection<TKey>.Remove(TKey item) { throw new NotSupportedException("Mutating a key collection derived from a dictionary is not allowed."); }
            bool ICollection<TKey>.Contains(TKey item) { return _d.ContainsKey(item); }
            bool ICollection.IsSynchronized { get { return false; } }
            object ICollection.SyncRoot { get { return _d; } }
            public Enumerator GetEnumerator() { return new Enumerator(_d); }
            IEnumerator<TKey> IEnumerable<TKey>.GetEnumerator() { return new Enumerator(_d); }
            IEnumerator IEnumerable.GetEnumerator() { return new Enumerator(_d); }
            [Serializable] public struct Enumerator : IEnumerator<TKey> {
                Dictionary<TKey, TValue>.Enumerator _e;
                internal Enumerator(Dictionary<TKey, TValue> d) { _e = d.GetEnumerator(); }
                public bool MoveNext() { return _e.MoveNext(); }
                public TKey Current { get { return _e.Current.Key; } }
                object IEnumerator.Current { get { return ((IDictionaryEnumerator)_e).Key; } }
                public void Dispose() { }
                void IEnumerator.Reset() { ((IEnumerator)_e).Reset(); }
            }
        }
        [Serializable] public sealed class ValueCollection : ICollection<TValue>, ICollection, IReadOnlyCollection<TValue> {
            Dictionary<TKey, TValue> _d;
            public ValueCollection(Dictionary<TKey, TValue> dictionary) { if (dictionary == null) throw new ArgumentNullException("dictionary"); _d = dictionary; }
            public int Count { get { return _d.Count; } }
            public void CopyTo(TValue[] array, int index) { if (array == null) throw new ArgumentNullException("array"); for (int i = 0; i < _d._used; i++) if (_d._e[i].hash >= 0) array[index++] = _d._e[i].value; }
            void ICollection.CopyTo(Array array, int index) { foreach (TValue k in this) array.SetValue(k, index++); }
            bool ICollection<TValue>.IsReadOnly { get { return true; } }
            void ICollection<TValue>.Add(TValue item) { throw new NotSupportedException("Mutating a value collection derived from a dictionary is not allowed."); }
            void ICollection<TValue>.Clear() { throw new NotSupportedException("Mutating a value collection derived from a dictionary is not allowed."); }
            bool ICollection<TValue>.Remove(TValue item) { throw new NotSupportedException("Mutating a value collection derived from a dictionary is not allowed."); }
            bool ICollection<TValue>.Contains(TValue item) { return _d.ContainsValue(item); }
            bool ICollection.IsSynchronized { get { return false; } }
            object ICollection.SyncRoot { get { return _d; } }
            public Enumerator GetEnumerator() { return new Enumerator(_d); }
            IEnumerator<TValue> IEnumerable<TValue>.GetEnumerator() { return new Enumerator(_d); }
            IEnumerator IEnumerable.GetEnumerator() { return new Enumerator(_d); }
            [Serializable] public struct Enumerator : IEnumerator<TValue> {
                Dictionary<TKey, TValue>.Enumerator _e;
                internal Enumerator(Dictionary<TKey, TValue> d) { _e = d.GetEnumerator(); }
                public bool MoveNext() { return _e.MoveNext(); }
                public TValue Current { get { return _e.Current.Value; } }
                object IEnumerator.Current { get { return ((IDictionaryEnumerator)_e).Value; } }
                public void Dispose() { }
                void IEnumerator.Reset() { ((IEnumerator)_e).Reset(); }
            }
        }
    }

    [Serializable] public class HashSet<T> : ISet<T>, IReadOnlyCollection<T>, ISerializable, IDeserializationCallback {
        struct Slot { public int hash, next; public T value; }
        int[] _b; Slot[] _s; int _n, _last, _free = -1, _ver;
        IEqualityComparer<T> _c;
        public HashSet() : this((IEqualityComparer<T>)null) { }
        public HashSet(IEqualityComparer<T> comparer) { _c = comparer ?? EqualityComparer<T>.Default; }
        public HashSet(IEnumerable<T> collection) : this(collection, null) { }
        public HashSet(IEnumerable<T> collection, IEqualityComparer<T> comparer) : this(comparer) { if (collection == null) throw new ArgumentNullException("collection"); ICollection<T> c = collection as ICollection<T>; if (c != null && c.Count > 0) Start(c.Count); UnionWith(collection); }
        SerializationInfo _si;
        protected HashSet(SerializationInfo info, StreamingContext context) { _si = info; }
        public virtual void GetObjectData(SerializationInfo info, StreamingContext context) { if (info == null) throw new ArgumentNullException("info"); info.AddValue("Version", _ver); info.AddValue("Comparer", _c, typeof(IEqualityComparer<T>)); info.AddValue("Capacity", _b == null ? 0 : _b.Length); if (_b != null) { T[] a = new T[Count]; CopyTo(a); info.AddValue("Elements", a, typeof(T[])); } }
        public virtual void OnDeserialization(object sender) { SerializationInfo i = _si; if (i == null) return; _si = null; _c = (IEqualityComparer<T>)i.GetValue("Comparer", typeof(IEqualityComparer<T>)) ?? EqualityComparer<T>.Default; int n = i.GetInt32("Capacity"); if (n != 0) { Start(n); foreach (T v in (T[])i.GetValue("Elements", typeof(T[]))) Add(v); } _ver = i.GetInt32("Version"); }
        void Start(int n) { n = Primes.Next(n); _b = new int[n]; _s = new Slot[n]; }
        int Hash(T v) { return v == null ? 0 : _c.GetHashCode(v) & int.MaxValue; }
        int Find(T v) { if (_b == null) return -1; int h = Hash(v); for (int i = _b[h % _b.Length] - 1; i >= 0; i = _s[i].next) if (_s[i].hash == h && _c.Equals(_s[i].value, v)) return i; return -1; }
        public bool Add(T item) {
            if (_b == null) Start(0);
            if (Find(item) >= 0) return false;
            int h = Hash(item), at;
            if (_free >= 0) { at = _free; _free = _s[at].next; }
            else {
                if (_last == _s.Length) {
                    int n = Primes.Expand(_n);
                    Slot[] s = new Slot[n];
                    Array.Copy(_s, s, _last);
                    int[] b = new int[n];
                    for (int i = 0; i < _last; i++) { int j = s[i].hash % n; s[i].next = b[j] - 1; b[j] = i + 1; }
                    _s = s; _b = b;
                }
                at = _last++;
            }
            int k = h % _b.Length;
            _s[at].hash = h; _s[at].value = item; _s[at].next = _b[k] - 1;
            _b[k] = at + 1;
            _n++; _ver++;
            return true;
        }
        void ICollection<T>.Add(T item) { Add(item); }
        public bool Remove(T item) {
            if (_b == null) return false;
            int h = Hash(item), k = h % _b.Length, last = -1;
            for (int i = _b[k] - 1; i >= 0; last = i, i = _s[i].next)
                if (_s[i].hash == h && _c.Equals(_s[i].value, item)) {
                    if (last < 0) _b[k] = _s[i].next + 1; else _s[last].next = _s[i].next;
                    _s[i].hash = -1; _s[i].value = default(T); _s[i].next = _free;
                    _n--; _ver++;
                    if (_n == 0) { _last = 0; _free = -1; } else _free = i;
                    return true;
                }
            return false;
        }
        public void Clear() { if (_last > 0) { Array.Clear(_s, 0, _last); Array.Clear(_b, 0, _b.Length); _last = _n = 0; _free = -1; } _ver++; }
        public bool Contains(T item) { return Find(item) >= 0; }
        public bool TryGetValue(T equalValue, out T actualValue) { int i = Find(equalValue); actualValue = i < 0 ? default(T) : _s[i].value; return i >= 0; }
        public int Count { get { return _n; } }
        public IEqualityComparer<T> Comparer { get { return _c; } }
        bool ICollection<T>.IsReadOnly { get { return false; } }
        public void CopyTo(T[] array) { CopyTo(array, 0, _n); }
        public void CopyTo(T[] array, int arrayIndex) { CopyTo(array, arrayIndex, _n); }
        public void CopyTo(T[] array, int arrayIndex, int count) { if (array == null) throw new ArgumentNullException("array"); foreach (T v in this) { if (count-- <= 0) break; array[arrayIndex++] = v; } }
        public void TrimExcess() { }
        static void Need(object o) { if (o == null) throw new ArgumentNullException("other"); }
        public void UnionWith(IEnumerable<T> other) { Need(other); foreach (T v in other) Add(v); }
        public void ExceptWith(IEnumerable<T> other) { Need(other); if (_n == 0) return; if (other == this) { Clear(); return; } foreach (T v in other) Remove(v); }
        HashSet<T> Of(IEnumerable<T> o) { HashSet<T> h = o as HashSet<T>; return h != null && h._c.Equals(_c) ? h : new HashSet<T>(o, _c); }
        public void IntersectWith(IEnumerable<T> other) { Need(other); if (_n == 0) return; HashSet<T> o = Of(other); RemoveWhere(v => !o.Contains(v)); }
        public void SymmetricExceptWith(IEnumerable<T> other) { Need(other); if (other == this) { Clear(); return; } foreach (T v in Of(other)) if (!Remove(v)) Add(v); }
        public bool IsSubsetOf(IEnumerable<T> other) { Need(other); HashSet<T> o = Of(other); foreach (T v in this) if (!o.Contains(v)) return false; return true; }
        public bool IsProperSubsetOf(IEnumerable<T> other) { Need(other); return Of(other)._n > _n && IsSubsetOf(other); }
        public bool IsSupersetOf(IEnumerable<T> other) { Need(other); foreach (T v in other) if (!Contains(v)) return false; return true; }
        public bool IsProperSupersetOf(IEnumerable<T> other) { Need(other); return Of(other)._n < _n && IsSupersetOf(other); }
        public bool Overlaps(IEnumerable<T> other) { Need(other); if (_n > 0) foreach (T v in other) if (Contains(v)) return true; return false; }
        public bool SetEquals(IEnumerable<T> other) { Need(other); HashSet<T> o = Of(other); return o._n == _n && IsSubsetOf(o); }
        public int RemoveWhere(Predicate<T> match) { if (match == null) throw new ArgumentNullException("match"); int r = 0; for (int i = 0; i < _last; i++) if (_s[i].hash >= 0) { T v = _s[i].value; if (match(v) && Remove(v)) r++; } return r; }
        public Enumerator GetEnumerator() { return new Enumerator(this); }
        IEnumerator<T> IEnumerable<T>.GetEnumerator() { return new Enumerator(this); }
        IEnumerator IEnumerable.GetEnumerator() { return new Enumerator(this); }
        [Serializable] public struct Enumerator : IEnumerator<T> {
            HashSet<T> _h; int _i, _v; T _c;
            internal Enumerator(HashSet<T> h) { _h = h; _i = 0; _v = h._ver; _c = default(T); }
            public bool MoveNext() { if (_v != _h._ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute."); while (_i < _h._last) { int i = _i++; if (_h._s[i].hash >= 0) { _c = _h._s[i].value; return true; } } _i = _h._last + 1; _c = default(T); return false; }
            public T Current { get { return _c; } }
            object IEnumerator.Current { get { if (_i == 0 || _i == _h._last + 1) throw new InvalidOperationException("Enumeration has either not started or has already finished."); return _c; } }
            public void Dispose() { }
            void IEnumerator.Reset() { _i = 0; _c = default(T); }
        }
    }

    [Serializable] public class Stack<T> : ICollection, IReadOnlyCollection<T> {
        T[] _a = new T[0]; int _n, _ver;
        public Stack() { }
        public Stack(int capacity) { if (capacity < 0) throw new ArgumentOutOfRangeException("capacity", "Non-negative number required."); _a = new T[capacity]; }
        public Stack(IEnumerable<T> collection) { if (collection == null) throw new ArgumentNullException("collection"); foreach (T v in collection) Push(v); }
        public int Count { get { return _n; } }
        public void Push(T item) { if (_n == _a.Length) Array.Resize(ref _a, _n == 0 ? 4 : 2 * _n); _a[_n++] = item; _ver++; }
        public T Pop() { if (_n == 0) throw new InvalidOperationException("Stack empty."); _ver++; T r = _a[--_n]; _a[_n] = default(T); return r; }
        public T Peek() { if (_n == 0) throw new InvalidOperationException("Stack empty."); return _a[_n - 1]; }
        public void Clear() { Array.Clear(_a, 0, _n); _n = 0; _ver++; }
        public bool Contains(T item) { return Array.IndexOf(_a, item, 0, _n) >= 0; }
        public T[] ToArray() { T[] r = new T[_n]; for (int i = 0; i < _n; i++) r[i] = _a[_n - 1 - i]; return r; }
        public void CopyTo(T[] array, int arrayIndex) { ToArray().CopyTo(array, arrayIndex); }
        void ICollection.CopyTo(Array array, int index) { ToArray().CopyTo(array, index); }
        public void TrimExcess() { }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        public Enumerator GetEnumerator() { return new Enumerator(this); }
        IEnumerator<T> IEnumerable<T>.GetEnumerator() { return new Enumerator(this); }
        IEnumerator IEnumerable.GetEnumerator() { return new Enumerator(this); }
        [Serializable] public struct Enumerator : IEnumerator<T> {
            Stack<T> _s; int _i, _v;
            internal Enumerator(Stack<T> s) { _s = s; _i = -2; _v = s._ver; }
            public bool MoveNext() { if (_v != _s._ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute."); if (_i == -2) _i = _s._n; if (_i == -1) return false; return --_i >= 0; }
            public T Current { get { if (_i == -2) throw new InvalidOperationException("Enumeration has not started. Call MoveNext."); if (_i == -1) throw new InvalidOperationException("Enumeration already finished."); return _s._a[_i]; } }
            object IEnumerator.Current { get { return Current; } }
            public void Dispose() { _i = -1; }
            void IEnumerator.Reset() { _i = -2; }
        }
    }
    [Serializable] public class Queue<T> : ICollection, IReadOnlyCollection<T> {
        T[] _a = new T[0]; int _head, _n, _ver;
        public Queue() { }
        public Queue(int capacity) { if (capacity < 0) throw new ArgumentOutOfRangeException("capacity", "Non-negative number required."); _a = new T[capacity]; }
        public Queue(IEnumerable<T> collection) { if (collection == null) throw new ArgumentNullException("collection"); foreach (T v in collection) Enqueue(v); }
        public int Count { get { return _n; } }
        T At(int i) { return _a[(_head + i) % _a.Length]; }
        public void Enqueue(T item) { if (_n == _a.Length) { T[] a = new T[Math.Max(4, 2 * _n)]; for (int i = 0; i < _n; i++) a[i] = At(i); _a = a; _head = 0; } _a[(_head + _n++) % _a.Length] = item; _ver++; }
        public T Dequeue() { if (_n == 0) throw new InvalidOperationException("Queue empty."); T r = _a[_head]; _a[_head] = default(T); _head = (_head + 1) % _a.Length; _n--; _ver++; return r; }
        public T Peek() { if (_n == 0) throw new InvalidOperationException("Queue empty."); return _a[_head]; }
        public void Clear() { Array.Clear(_a, 0, _a.Length); _head = _n = 0; _ver++; }
        public bool Contains(T item) { for (int i = 0; i < _n; i++) if (EqualityComparer<T>.Default.Equals(At(i), item)) return true; return false; }
        public T[] ToArray() { T[] r = new T[_n]; for (int i = 0; i < _n; i++) r[i] = At(i); return r; }
        public void CopyTo(T[] array, int arrayIndex) { ToArray().CopyTo(array, arrayIndex); }
        void ICollection.CopyTo(Array array, int index) { ToArray().CopyTo(array, index); }
        public void TrimExcess() { }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        public Enumerator GetEnumerator() { return new Enumerator(this); }
        IEnumerator<T> IEnumerable<T>.GetEnumerator() { return new Enumerator(this); }
        IEnumerator IEnumerable.GetEnumerator() { return new Enumerator(this); }
        [Serializable] public struct Enumerator : IEnumerator<T> {
            Queue<T> _q; int _i, _v;
            internal Enumerator(Queue<T> q) { _q = q; _i = -1; _v = q._ver; }
            public bool MoveNext() { if (_v != _q._ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute."); if (_i == -2) return false; if (++_i >= _q._n) { _i = -2; return false; } return true; }
            public T Current { get { if (_i == -1) throw new InvalidOperationException("Enumeration has not started. Call MoveNext."); if (_i == -2) throw new InvalidOperationException("Enumeration already finished."); return _q.At(_i); } }
            object IEnumerator.Current { get { return Current; } }
            public void Dispose() { _i = -2; }
            void IEnumerator.Reset() { _i = -1; }
        }
    }
    public sealed class LinkedListNode<T> {
        internal LinkedList<T> _l; internal LinkedListNode<T> _p, _q; internal T _v;
        public LinkedListNode(T value) { _v = value; }
        internal LinkedListNode(LinkedList<T> l, T value) { _l = l; _v = value; }
        public LinkedList<T> List { get { return _l; } }
        public LinkedListNode<T> Next { get { return _q == null || _q == _l._h ? null : _q; } }
        public LinkedListNode<T> Previous { get { return _p == null || this == _l._h ? null : _p; } }
        public T Value { get { return _v; } set { _v = value; } }
    }
    [Serializable] public class LinkedList<T> : ICollection<T>, ICollection, IReadOnlyCollection<T> {
        internal LinkedListNode<T> _h; int _n, _ver;
        public LinkedList() { }
        public LinkedList(IEnumerable<T> collection) { if (collection == null) throw new ArgumentNullException("collection"); foreach (T v in collection) AddLast(v); }
        public int Count { get { return _n; } }
        public LinkedListNode<T> First { get { return _h; } }
        public LinkedListNode<T> Last { get { return _h == null ? null : _h._p; } }
        bool ICollection<T>.IsReadOnly { get { return false; } }
        void ICollection<T>.Add(T value) { AddLast(value); }
        void Mine(LinkedListNode<T> n) { if (n == null) throw new ArgumentNullException("node"); if (n._l != this) throw new InvalidOperationException("The LinkedList node does not belong to current LinkedList."); }
        static void New(LinkedListNode<T> n) { if (n == null) throw new ArgumentNullException("node"); if (n._l != null) throw new InvalidOperationException("The LinkedList node already belongs to a LinkedList."); }
        void Before(LinkedListNode<T> at, LinkedListNode<T> n) { n._l = this; if (at == null) { n._p = n._q = n; _h = n; } else { n._q = at; n._p = at._p; at._p._q = n; at._p = n; } _n++; _ver++; }
        public LinkedListNode<T> AddAfter(LinkedListNode<T> node, T value) { Mine(node); LinkedListNode<T> n = new LinkedListNode<T>(value); Before(node._q, n); return n; }
        public void AddAfter(LinkedListNode<T> node, LinkedListNode<T> newNode) { Mine(node); New(newNode); Before(node._q, newNode); }
        public LinkedListNode<T> AddBefore(LinkedListNode<T> node, T value) { LinkedListNode<T> n = new LinkedListNode<T>(value); AddBefore(node, n); return n; }
        public void AddBefore(LinkedListNode<T> node, LinkedListNode<T> newNode) { Mine(node); New(newNode); Before(node, newNode); if (node == _h) _h = newNode; }
        public LinkedListNode<T> AddFirst(T value) { LinkedListNode<T> n = new LinkedListNode<T>(value); AddFirst(n); return n; }
        public void AddFirst(LinkedListNode<T> node) { New(node); Before(_h, node); _h = node; }
        public LinkedListNode<T> AddLast(T value) { LinkedListNode<T> n = new LinkedListNode<T>(value); Before(_h, n); return n; }
        public void AddLast(LinkedListNode<T> node) { New(node); Before(_h, node); }
        public void Clear() { while (_h != null) Remove(_h); _ver++; }
        public bool Contains(T value) { return Find(value) != null; }
        public void CopyTo(T[] array, int index) { foreach (T v in this) array[index++] = v; }
        void ICollection.CopyTo(Array array, int index) { foreach (T v in this) array.SetValue(v, index++); }
        public LinkedListNode<T> Find(T value) { for (LinkedListNode<T> n = First; n != null; n = n.Next) if (EqualityComparer<T>.Default.Equals(n._v, value)) return n; return null; }
        public LinkedListNode<T> FindLast(T value) { for (LinkedListNode<T> n = Last; n != null; n = n.Previous) if (EqualityComparer<T>.Default.Equals(n._v, value)) return n; return null; }
        public bool Remove(T value) { LinkedListNode<T> n = Find(value); if (n == null) return false; Remove(n); return true; }
        public void Remove(LinkedListNode<T> node) { Mine(node); if (node._q == node) _h = null; else { node._q._p = node._p; node._p._q = node._q; if (_h == node) _h = node._q; } node._l = null; node._p = node._q = null; _n--; _ver++; }
        public void RemoveFirst() { if (_h == null) throw new InvalidOperationException("The LinkedList is empty."); Remove(_h); }
        public void RemoveLast() { if (_h == null) throw new InvalidOperationException("The LinkedList is empty."); Remove(_h._p); }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        public Enumerator GetEnumerator() { return new Enumerator(this); }
        IEnumerator<T> IEnumerable<T>.GetEnumerator() { return new Enumerator(this); }
        IEnumerator IEnumerable.GetEnumerator() { return new Enumerator(this); }
        [Serializable] public struct Enumerator : IEnumerator<T> {
            LinkedList<T> _l; LinkedListNode<T> _i; int _v; T _c; bool _on;
            internal Enumerator(LinkedList<T> l) { _l = l; _i = l._h; _v = l._ver; _c = default(T); _on = false; }
            public bool MoveNext() { if (_v != _l._ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute."); if (_i == null) { _on = false; return false; } _c = _i._v; _i = _i.Next; return _on = true; }
            public T Current { get { return _c; } }
            object IEnumerator.Current { get { if (!_on) throw new InvalidOperationException("Enumeration has either not started or has already finished."); return _c; } }
            public void Dispose() { }
            void IEnumerator.Reset() { _i = _l._h; _on = false; }
        }
    }
    [Serializable] public class SortedList<TKey, TValue> : IDictionary<TKey, TValue>, IDictionary, IReadOnlyDictionary<TKey, TValue> {
        List<TKey> _k = new List<TKey>(); List<TValue> _v = new List<TValue>(); IComparer<TKey> _c;
        public SortedList() : this((IComparer<TKey>)null) { }
        public SortedList(int capacity) : this((IComparer<TKey>)null) { }
        public SortedList(IComparer<TKey> comparer) { _c = comparer ?? Comparer<TKey>.Default; }
        public SortedList(IDictionary<TKey, TValue> dictionary) : this() { foreach (KeyValuePair<TKey, TValue> p in dictionary) Add(p.Key, p.Value); }
        public SortedList(IDictionary<TKey, TValue> dictionary, IComparer<TKey> comparer) : this(comparer) { foreach (KeyValuePair<TKey, TValue> p in dictionary) Add(p.Key, p.Value); }
        int Find(TKey key) { if (key == null) throw new ArgumentNullException("key"); return _k.BinarySearch(key, _c); }
        public IComparer<TKey> Comparer { get { return _c; } }
        public int Capacity { get { return _k.Capacity; } set { _k.Capacity = value; } }
        public int Count { get { return _k.Count; } }
        public IList<TKey> Keys { get { return _k.AsReadOnly(); } }
        public IList<TValue> Values { get { return _v.AsReadOnly(); } }
        public void Add(TKey key, TValue value) { int i = Find(key); if (i >= 0) throw new ArgumentException("An entry with the same key already exists."); _k.Insert(~i, key); _v.Insert(~i, value); }
        public TValue this[TKey key] { get { int i = Find(key); if (i < 0) throw new KeyNotFoundException(); return _v[i]; } set { int i = Find(key); if (i >= 0) _v[i] = value; else { _k.Insert(~i, key); _v.Insert(~i, value); } } }
        public bool ContainsKey(TKey key) { return Find(key) >= 0; }
        public bool ContainsValue(TValue value) { return _v.IndexOf(value) >= 0; }
        public int IndexOfKey(TKey key) { int i = Find(key); return i < 0 ? -1 : i; }
        public int IndexOfValue(TValue value) { return _v.IndexOf(value); }
        public bool TryGetValue(TKey key, out TValue value) { int i = Find(key); value = i < 0 ? default(TValue) : _v[i]; return i >= 0; }
        public bool Remove(TKey key) { int i = Find(key); if (i < 0) return false; RemoveAt(i); return true; }
        public void RemoveAt(int index) { _k.RemoveAt(index); _v.RemoveAt(index); }
        public void Clear() { _k.Clear(); _v.Clear(); }
        public void TrimExcess() { }
        ICollection<TKey> IDictionary<TKey, TValue>.Keys { get { return Keys; } }
        ICollection<TValue> IDictionary<TKey, TValue>.Values { get { return Values; } }
        IEnumerable<TKey> IReadOnlyDictionary<TKey, TValue>.Keys { get { return Keys; } }
        IEnumerable<TValue> IReadOnlyDictionary<TKey, TValue>.Values { get { return Values; } }
        ICollection IDictionary.Keys { get { return _k; } }
        ICollection IDictionary.Values { get { return _v; } }
        bool ICollection<KeyValuePair<TKey, TValue>>.IsReadOnly { get { return false; } }
        void ICollection<KeyValuePair<TKey, TValue>>.Add(KeyValuePair<TKey, TValue> p) { Add(p.Key, p.Value); }
        bool ICollection<KeyValuePair<TKey, TValue>>.Contains(KeyValuePair<TKey, TValue> p) { TValue v; return TryGetValue(p.Key, out v) && EqualityComparer<TValue>.Default.Equals(v, p.Value); }
        bool ICollection<KeyValuePair<TKey, TValue>>.Remove(KeyValuePair<TKey, TValue> p) { return ((ICollection<KeyValuePair<TKey, TValue>>)this).Contains(p) && Remove(p.Key); }
        void ICollection<KeyValuePair<TKey, TValue>>.CopyTo(KeyValuePair<TKey, TValue>[] array, int index) { foreach (KeyValuePair<TKey, TValue> p in this) array[index++] = p; }
        void ICollection.CopyTo(Array array, int index) { foreach (KeyValuePair<TKey, TValue> p in this) array.SetValue(p, index++); }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        bool IDictionary.IsFixedSize { get { return false; } }
        bool IDictionary.IsReadOnly { get { return false; } }
        object IDictionary.this[object key] { get { TValue v; return key is TKey && TryGetValue((TKey)key, out v) ? (object)v : null; } set { this[(TKey)key] = (TValue)value; } }
        void IDictionary.Add(object key, object value) { Add((TKey)key, (TValue)value); }
        bool IDictionary.Contains(object key) { return key is TKey && ContainsKey((TKey)key); }
        void IDictionary.Remove(object key) { if (key is TKey) Remove((TKey)key); }
        IDictionaryEnumerator IDictionary.GetEnumerator() { return new Pairs(new ArrayList(_k).ToArray(), new ArrayList(_v).ToArray()); }
        public IEnumerator<KeyValuePair<TKey, TValue>> GetEnumerator() { IEnumerator<TKey> e = ((IEnumerable<TKey>)_k).GetEnumerator(); for (int i = 0; e.MoveNext(); i++) yield return new KeyValuePair<TKey, TValue>(_k[i], _v[i]); }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
    }
    /// 왼쪽으로 기운 빨강검정 대신 AA 나무로 균형을 잡는다. 꺼내는 차례는 크기 순이라 같다
    [Serializable] public class SortedSet<T> : ISet<T>, ICollection, IReadOnlyCollection<T> {
        internal class Node { public T v; public Node l, r; public int h = 1; }
        Node _root; int _n, _ver; IComparer<T> _c;
        public SortedSet() : this((IComparer<T>)null) { }
        public SortedSet(IComparer<T> comparer) { _c = comparer ?? Comparer<T>.Default; }
        public SortedSet(IEnumerable<T> collection) : this(collection, null) { }
        public SortedSet(IEnumerable<T> collection, IComparer<T> comparer) : this(comparer) { if (collection == null) throw new ArgumentNullException("collection"); foreach (T v in collection) Add(v); }
        public IComparer<T> Comparer { get { return _c; } }
        public int Count { get { return _n; } }
        internal Node Find(T v) { Node n = _root; while (n != null) { int c = _c.Compare(v, n.v); if (c == 0) return n; n = c < 0 ? n.l : n.r; } return null; }
        public bool Contains(T item) { return Find(item) != null; }
        static Node Skew(Node t) { if (t != null && t.l != null && t.l.h == t.h) { Node l = t.l; t.l = l.r; l.r = t; return l; } return t; }
        static Node Split(Node t) { if (t != null && t.r != null && t.r.r != null && t.r.r.h == t.h) { Node r = t.r; t.r = r.l; r.l = t; r.h++; return r; } return t; }
        Node Put(Node t, T v, ref bool done) { if (t == null) { done = true; Node n = new Node(); n.v = v; return n; } int c = _c.Compare(v, t.v); if (c < 0) t.l = Put(t.l, v, ref done); else if (c > 0) t.r = Put(t.r, v, ref done); else return t; return Split(Skew(t)); }
        public bool Add(T item) { bool d = false; _root = Put(_root, item, ref d); if (d) { _n++; _ver++; } return d; }
        void ICollection<T>.Add(T item) { Add(item); }
        static int H(Node t) { return t == null ? 0 : t.h; }
        Node Cut(Node t, T v, ref bool done) {
            if (t == null) return null;
            int c = _c.Compare(v, t.v);
            if (c < 0) t.l = Cut(t.l, v, ref done);
            else if (c > 0) t.r = Cut(t.r, v, ref done);
            else {
                done = true;
                if (t.l == null) return t.r;
                if (t.r == null) return t.l;
                Node s = t.r;
                while (s.l != null) s = s.l;
                t.v = s.v;
                t.r = Cut(t.r, s.v, ref done);
            }
            int h = Math.Min(H(t.l), H(t.r)) + 1;
            if (h < t.h) { t.h = h; if (t.r != null && t.r.h > h) t.r.h = h; }
            t = Skew(t);
            t.r = Skew(t.r);
            if (t.r != null) t.r.r = Skew(t.r.r);
            t = Split(t);
            t.r = Split(t.r);
            return t;
        }
        public bool Remove(T item) { bool d = false; _root = Cut(_root, item, ref d); if (d) { _n--; _ver++; } return d; }
        public void Clear() { _root = null; _n = 0; _ver++; }
        public T Min { get { Node n = _root; if (n == null) return default(T); while (n.l != null) n = n.l; return n.v; } }
        public T Max { get { Node n = _root; if (n == null) return default(T); while (n.r != null) n = n.r; return n.v; } }
        public void CopyTo(T[] array) { CopyTo(array, 0); }
        public void CopyTo(T[] array, int index) { foreach (T v in this) array[index++] = v; }
        void ICollection.CopyTo(Array array, int index) { foreach (T v in this) array.SetValue(v, index++); }
        bool ICollection<T>.IsReadOnly { get { return false; } }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        SortedSet<T> Of(IEnumerable<T> o) { if (o == null) throw new ArgumentNullException("other"); return o as SortedSet<T> ?? new SortedSet<T>(o, _c); }
        public void UnionWith(IEnumerable<T> other) { foreach (T v in Of(other)) Add(v); }
        public void ExceptWith(IEnumerable<T> other) { if (other == this) { Clear(); return; } foreach (T v in Of(other)) Remove(v); }
        public void IntersectWith(IEnumerable<T> other) { SortedSet<T> o = Of(other); RemoveWhere(v => !o.Contains(v)); }
        public void SymmetricExceptWith(IEnumerable<T> other) { if (other == this) { Clear(); return; } foreach (T v in Of(other)) if (!Remove(v)) Add(v); }
        public bool IsSubsetOf(IEnumerable<T> other) { SortedSet<T> o = Of(other); foreach (T v in this) if (!o.Contains(v)) return false; return true; }
        public bool IsProperSubsetOf(IEnumerable<T> other) { SortedSet<T> o = Of(other); return o._n > _n && IsSubsetOf(o); }
        public bool IsSupersetOf(IEnumerable<T> other) { foreach (T v in Of(other)) if (!Contains(v)) return false; return true; }
        public bool IsProperSupersetOf(IEnumerable<T> other) { SortedSet<T> o = Of(other); return o._n < _n && IsSupersetOf(o); }
        public bool Overlaps(IEnumerable<T> other) { foreach (T v in Of(other)) if (Contains(v)) return true; return false; }
        public bool SetEquals(IEnumerable<T> other) { SortedSet<T> o = Of(other); return o._n == _n && IsSubsetOf(o); }
        public int RemoveWhere(Predicate<T> match) { if (match == null) throw new ArgumentNullException("match"); int r = 0; foreach (T v in new List<T>(this)) if (match(v) && Remove(v)) r++; return r; }
        public IEnumerable<T> Reverse() { List<T> l = new List<T>(this); l.Reverse(); return l; }
        public SortedSet<T> GetViewBetween(T lowerValue, T upperValue) { SortedSet<T> r = new SortedSet<T>(_c); foreach (T v in this) if (_c.Compare(v, lowerValue) >= 0 && _c.Compare(v, upperValue) <= 0) r.Add(v); return r; }
        public Enumerator GetEnumerator() { return new Enumerator(this); }
        IEnumerator<T> IEnumerable<T>.GetEnumerator() { return new Enumerator(this); }
        IEnumerator IEnumerable.GetEnumerator() { return new Enumerator(this); }
        public struct Enumerator : IEnumerator<T> {
            SortedSet<T> _s; Stack<Node> _p; int _v; T _c;
            internal Enumerator(SortedSet<T> s) { _s = s; _v = s._ver; _c = default(T); _p = new Stack<Node>(); Down(s._root); }
            void Down(Node n) { while (n != null) { _p.Push(n); n = n.l; } }
            public bool MoveNext() { if (_v != _s._ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute."); if (_p.Count == 0) { _c = default(T); return false; } Node n = _p.Pop(); _c = n.v; Down(n.r); return true; }
            public T Current { get { return _c; } }
            object IEnumerator.Current { get { return _c; } }
            public void Dispose() { }
            void IEnumerator.Reset() { _p.Clear(); Down(_s._root); }
        }
    }
    [Serializable] public class SortedDictionary<TKey, TValue> : IDictionary<TKey, TValue>, IDictionary, IReadOnlyDictionary<TKey, TValue> {
        class ByKey : IComparer<KeyValuePair<TKey, TValue>> { internal IComparer<TKey> _c; public int Compare(KeyValuePair<TKey, TValue> a, KeyValuePair<TKey, TValue> b) { return _c.Compare(a.Key, b.Key); } }
        SortedSet<KeyValuePair<TKey, TValue>> _s; IComparer<TKey> _c; int _ver;
        public SortedDictionary() : this((IComparer<TKey>)null) { }
        public SortedDictionary(IComparer<TKey> comparer) { ByKey b = new ByKey(); b._c = _c = comparer ?? Comparer<TKey>.Default; _s = new SortedSet<KeyValuePair<TKey, TValue>>(b); }
        public SortedDictionary(IDictionary<TKey, TValue> dictionary) : this(dictionary, null) { }
        public SortedDictionary(IDictionary<TKey, TValue> dictionary, IComparer<TKey> comparer) : this(comparer) { if (dictionary == null) throw new ArgumentNullException("dictionary"); foreach (KeyValuePair<TKey, TValue> p in dictionary) Add(p.Key, p.Value); }
        SortedSet<KeyValuePair<TKey, TValue>>.Node Find(TKey key) { if (key == null) throw new ArgumentNullException("key"); return _s.Find(new KeyValuePair<TKey, TValue>(key, default(TValue))); }
        public IComparer<TKey> Comparer { get { return _c; } }
        public int Count { get { return _s.Count; } }
        public void Add(TKey key, TValue value) { if (key == null) throw new ArgumentNullException("key"); if (!_s.Add(new KeyValuePair<TKey, TValue>(key, value))) throw new ArgumentException("An entry with the same key already exists."); }
        public TValue this[TKey key] { get { SortedSet<KeyValuePair<TKey, TValue>>.Node n = Find(key); if (n == null) throw new KeyNotFoundException(); return n.v.Value; } set { SortedSet<KeyValuePair<TKey, TValue>>.Node n = Find(key); if (n == null) Add(key, value); else n.v = new KeyValuePair<TKey, TValue>(n.v.Key, value); } }
        public bool ContainsKey(TKey key) { return Find(key) != null; }
        public bool ContainsValue(TValue value) { foreach (KeyValuePair<TKey, TValue> p in _s) if (EqualityComparer<TValue>.Default.Equals(p.Value, value)) return true; return false; }
        public bool TryGetValue(TKey key, out TValue value) { SortedSet<KeyValuePair<TKey, TValue>>.Node n = Find(key); value = n == null ? default(TValue) : n.v.Value; return n != null; }
        public bool Remove(TKey key) { if (key == null) throw new ArgumentNullException("key"); return _s.Remove(new KeyValuePair<TKey, TValue>(key, default(TValue))); }
        public void Clear() { _s.Clear(); }
        public KeyCollection Keys { get { return new KeyCollection(this); } }
        public ValueCollection Values { get { return new ValueCollection(this); } }
        ICollection<TKey> IDictionary<TKey, TValue>.Keys { get { return Keys; } }
        ICollection<TValue> IDictionary<TKey, TValue>.Values { get { return Values; } }
        IEnumerable<TKey> IReadOnlyDictionary<TKey, TValue>.Keys { get { return Keys; } }
        IEnumerable<TValue> IReadOnlyDictionary<TKey, TValue>.Values { get { return Values; } }
        ICollection IDictionary.Keys { get { return Keys; } }
        ICollection IDictionary.Values { get { return Values; } }
        bool ICollection<KeyValuePair<TKey, TValue>>.IsReadOnly { get { return false; } }
        void ICollection<KeyValuePair<TKey, TValue>>.Add(KeyValuePair<TKey, TValue> p) { Add(p.Key, p.Value); }
        bool ICollection<KeyValuePair<TKey, TValue>>.Contains(KeyValuePair<TKey, TValue> p) { TValue v; return TryGetValue(p.Key, out v) && EqualityComparer<TValue>.Default.Equals(v, p.Value); }
        bool ICollection<KeyValuePair<TKey, TValue>>.Remove(KeyValuePair<TKey, TValue> p) { return ((ICollection<KeyValuePair<TKey, TValue>>)this).Contains(p) && Remove(p.Key); }
        public void CopyTo(KeyValuePair<TKey, TValue>[] array, int index) { _s.CopyTo(array, index); }
        void ICollection.CopyTo(Array array, int index) { foreach (KeyValuePair<TKey, TValue> p in _s) array.SetValue(p, index++); }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        bool IDictionary.IsFixedSize { get { return false; } }
        bool IDictionary.IsReadOnly { get { return false; } }
        object IDictionary.this[object key] { get { TValue v; return key is TKey && TryGetValue((TKey)key, out v) ? (object)v : null; } set { this[(TKey)key] = (TValue)value; } }
        void IDictionary.Add(object key, object value) { Add((TKey)key, (TValue)value); }
        bool IDictionary.Contains(object key) { return key is TKey && ContainsKey((TKey)key); }
        void IDictionary.Remove(object key) { if (key is TKey) Remove((TKey)key); }
        IDictionaryEnumerator IDictionary.GetEnumerator() { return new Pairs(new ArrayList(new List<TKey>(Keys)).ToArray(), new ArrayList(new List<TValue>(Values)).ToArray()); }
        public Enumerator GetEnumerator() { return new Enumerator(this); }
        IEnumerator<KeyValuePair<TKey, TValue>> IEnumerable<KeyValuePair<TKey, TValue>>.GetEnumerator() { return _s.GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return _s.GetEnumerator(); }
        public struct Enumerator : IEnumerator<KeyValuePair<TKey, TValue>> {
            SortedSet<KeyValuePair<TKey, TValue>>.Enumerator _e;
            internal Enumerator(SortedDictionary<TKey, TValue> d) { _e = d._s.GetEnumerator(); }
            public bool MoveNext() { return _e.MoveNext(); }
            public KeyValuePair<TKey, TValue> Current { get { return _e.Current; } }
            object IEnumerator.Current { get { return _e.Current; } }
            public void Dispose() { }
            void IEnumerator.Reset() { ((IEnumerator)_e).Reset(); }
        }
        public abstract class Side<X> : ICollection<X>, ICollection, IReadOnlyCollection<X> {
            internal SortedDictionary<TKey, TValue> _d;
            internal abstract X Take(KeyValuePair<TKey, TValue> p);
            public int Count { get { return _d.Count; } }
            public IEnumerator<X> GetEnumerator() { foreach (KeyValuePair<TKey, TValue> p in _d._s) yield return Take(p); }
            IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
            public void CopyTo(X[] array, int index) { foreach (X x in this) array[index++] = x; }
            void ICollection.CopyTo(Array array, int index) { foreach (X x in this) array.SetValue(x, index++); }
            bool ICollection<X>.Contains(X x) { foreach (X y in this) if (EqualityComparer<X>.Default.Equals(x, y)) return true; return false; }
            bool ICollection<X>.IsReadOnly { get { return true; } }
            void ICollection<X>.Add(X x) { throw new NotSupportedException(); }
            void ICollection<X>.Clear() { throw new NotSupportedException(); }
            bool ICollection<X>.Remove(X x) { throw new NotSupportedException(); }
            bool ICollection.IsSynchronized { get { return false; } }
            object ICollection.SyncRoot { get { return _d; } }
        }
        public sealed class KeyCollection : Side<TKey> { public KeyCollection(SortedDictionary<TKey, TValue> dictionary) { _d = dictionary; } internal override TKey Take(KeyValuePair<TKey, TValue> p) { return p.Key; }
            public new Enumerator GetEnumerator() { return new Enumerator(((IEnumerable<TKey>)this).GetEnumerator()); }
            public struct Enumerator : IEnumerator<TKey> { IEnumerator<TKey> _e; internal Enumerator(IEnumerator<TKey> e) { _e = e; } public bool MoveNext() { return _e.MoveNext(); } public TKey Current { get { return _e.Current; } } object IEnumerator.Current { get { return _e.Current; } } public void Dispose() { _e.Dispose(); } void IEnumerator.Reset() { _e.Reset(); } }
        }
        public sealed class ValueCollection : Side<TValue> { public ValueCollection(SortedDictionary<TKey, TValue> dictionary) { _d = dictionary; } internal override TValue Take(KeyValuePair<TKey, TValue> p) { return p.Value; }
            public new Enumerator GetEnumerator() { return new Enumerator(((IEnumerable<TValue>)this).GetEnumerator()); }
            public struct Enumerator : IEnumerator<TValue> { IEnumerator<TValue> _e; internal Enumerator(IEnumerator<TValue> e) { _e = e; } public bool MoveNext() { return _e.MoveNext(); } public TValue Current { get { return _e.Current; } } object IEnumerator.Current { get { return _e.Current; } } public void Dispose() { _e.Dispose(); } void IEnumerator.Reset() { _e.Reset(); } }
        }
    }
}
namespace System.Collections.ObjectModel {
    using System.Collections.Generic;
    [Serializable] public class Collection<T> : IList<T>, IList, IReadOnlyList<T> {
        IList<T> _l;
        public Collection() { _l = new List<T>(); }
        public Collection(IList<T> list) { if (list == null) throw new ArgumentNullException("list"); _l = list; }
        protected IList<T> Items { get { return _l; } }
        public int Count { get { return _l.Count; } }
        static Exception Out() { return new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection."); }
        public T this[int index] { get { return _l[index]; } set { if ((uint)index >= (uint)_l.Count) throw Out(); SetItem(index, value); } }
        public void Add(T item) { InsertItem(_l.Count, item); }
        public void Clear() { ClearItems(); }
        public void CopyTo(T[] array, int index) { _l.CopyTo(array, index); }
        public bool Contains(T item) { return _l.Contains(item); }
        public int IndexOf(T item) { return _l.IndexOf(item); }
        public void Insert(int index, T item) { if ((uint)index > (uint)_l.Count) throw new ArgumentOutOfRangeException("index", "Index must be within the bounds of the List."); InsertItem(index, item); }
        public bool Remove(T item) { int i = _l.IndexOf(item); if (i < 0) return false; RemoveItem(i); return true; }
        public void RemoveAt(int index) { if ((uint)index >= (uint)_l.Count) throw Out(); RemoveItem(index); }
        protected virtual void ClearItems() { _l.Clear(); }
        protected virtual void InsertItem(int index, T item) { _l.Insert(index, item); }
        protected virtual void RemoveItem(int index) { _l.RemoveAt(index); }
        protected virtual void SetItem(int index, T item) { _l[index] = item; }
        public IEnumerator<T> GetEnumerator() { return _l.GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return _l.GetEnumerator(); }
        bool ICollection<T>.IsReadOnly { get { return _l.IsReadOnly; } }
        bool IList.IsReadOnly { get { return _l.IsReadOnly; } }
        bool IList.IsFixedSize { get { return false; } }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        void ICollection.CopyTo(Array array, int index) { foreach (T v in _l) array.SetValue(v, index++); }
        object IList.this[int index] { get { return _l[index]; } set { this[index] = (T)value; } }
        int IList.Add(object value) { Add((T)value); return Count - 1; }
        bool IList.Contains(object value) { return value is T && Contains((T)value); }
        int IList.IndexOf(object value) { return value is T ? IndexOf((T)value) : -1; }
        void IList.Insert(int index, object value) { Insert(index, (T)value); }
        void IList.Remove(object value) { if (value is T) Remove((T)value); }
    }
    [Serializable] public class ReadOnlyCollection<T> : IList<T>, IList, IReadOnlyList<T> {
        IList<T> _l;
        public ReadOnlyCollection(IList<T> list) { if (list == null) throw new ArgumentNullException("list"); _l = list; }
        protected IList<T> Items { get { return _l; } }
        public int Count { get { return _l.Count; } }
        public T this[int index] { get { return _l[index]; } }
        public bool Contains(T value) { return _l.Contains(value); }
        public void CopyTo(T[] array, int index) { _l.CopyTo(array, index); }
        public int IndexOf(T value) { return _l.IndexOf(value); }
        public IEnumerator<T> GetEnumerator() { return _l.GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return _l.GetEnumerator(); }
        static Exception No() { return new NotSupportedException("Collection is read-only."); }
        T IList<T>.this[int index] { get { return _l[index]; } set { throw No(); } }
        bool ICollection<T>.IsReadOnly { get { return true; } }
        void ICollection<T>.Add(T value) { throw No(); }
        void ICollection<T>.Clear() { throw No(); }
        bool ICollection<T>.Remove(T value) { throw No(); }
        void IList<T>.Insert(int index, T value) { throw No(); }
        void IList<T>.RemoveAt(int index) { throw No(); }
        bool IList.IsReadOnly { get { return true; } }
        bool IList.IsFixedSize { get { return true; } }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        void ICollection.CopyTo(Array array, int index) { foreach (T v in _l) array.SetValue(v, index++); }
        object IList.this[int index] { get { return _l[index]; } set { throw No(); } }
        int IList.Add(object value) { throw No(); }
        void IList.Clear() { throw No(); }
        bool IList.Contains(object value) { return value is T && Contains((T)value); }
        int IList.IndexOf(object value) { return value is T ? IndexOf((T)value) : -1; }
        void IList.Insert(int index, object value) { throw No(); }
        void IList.Remove(object value) { throw No(); }
        void IList.RemoveAt(int index) { throw No(); }
    }
    [Serializable] public class ReadOnlyDictionary<TKey, TValue> : IDictionary<TKey, TValue>, IReadOnlyDictionary<TKey, TValue>, IDictionary {
        IDictionary<TKey, TValue> _d;
        public ReadOnlyDictionary(IDictionary<TKey, TValue> dictionary) { if (dictionary == null) throw new ArgumentNullException("dictionary"); _d = dictionary; }
        protected IDictionary<TKey, TValue> Dictionary { get { return _d; } }
        static Exception No() { return new NotSupportedException("Collection is read-only."); }
        public int Count { get { return _d.Count; } }
        public TValue this[TKey key] { get { return _d[key]; } }
        TValue IDictionary<TKey, TValue>.this[TKey key] { get { return _d[key]; } set { throw No(); } }
        public KeyCollection Keys { get { return new KeyCollection(_d.Keys); } }
        public ValueCollection Values { get { return new ValueCollection(_d.Values); } }
        ICollection<TKey> IDictionary<TKey, TValue>.Keys { get { return Keys; } }
        ICollection<TValue> IDictionary<TKey, TValue>.Values { get { return Values; } }
        ICollection IDictionary.Keys { get { return Keys; } }
        ICollection IDictionary.Values { get { return Values; } }
        void IDictionary.Add(object key, object value) { throw No(); }
        void IDictionary.Clear() { throw No(); }
        void IDictionary.Remove(object key) { throw No(); }
        bool IDictionary.Contains(object key) { return key is TKey && ContainsKey((TKey)key); }
        bool IDictionary.IsFixedSize { get { return true; } }
        bool IDictionary.IsReadOnly { get { return true; } }
        object IDictionary.this[object key] { get { TValue v; return key is TKey && TryGetValue((TKey)key, out v) ? (object)v : null; } set { throw No(); } }
        IDictionaryEnumerator IDictionary.GetEnumerator() { return ((IDictionary)new Dictionary<TKey, TValue>(_d)).GetEnumerator(); }
        void ICollection.CopyTo(Array array, int index) { foreach (KeyValuePair<TKey, TValue> p in _d) array.SetValue(p, index++); }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        public sealed class KeyCollection : ICollection<TKey>, ICollection, IReadOnlyCollection<TKey> {
            ICollection<TKey> _c; internal KeyCollection(ICollection<TKey> c) { _c = c; }
            public int Count { get { return _c.Count; } }
            public void CopyTo(TKey[] array, int arrayIndex) { _c.CopyTo(array, arrayIndex); }
            public IEnumerator<TKey> GetEnumerator() { return _c.GetEnumerator(); }
            IEnumerator IEnumerable.GetEnumerator() { return _c.GetEnumerator(); }
            bool ICollection<TKey>.Contains(TKey x) { return _c.Contains(x); }
            bool ICollection<TKey>.IsReadOnly { get { return true; } }
            void ICollection<TKey>.Add(TKey x) { throw No(); }
            void ICollection<TKey>.Clear() { throw No(); }
            bool ICollection<TKey>.Remove(TKey x) { throw No(); }
            void ICollection.CopyTo(Array array, int index) { foreach (TKey x in _c) array.SetValue(x, index++); }
            bool ICollection.IsSynchronized { get { return false; } }
            object ICollection.SyncRoot { get { return this; } }
        }
        public sealed class ValueCollection : ICollection<TValue>, ICollection, IReadOnlyCollection<TValue> {
            ICollection<TValue> _c; internal ValueCollection(ICollection<TValue> c) { _c = c; }
            public int Count { get { return _c.Count; } }
            public void CopyTo(TValue[] array, int arrayIndex) { _c.CopyTo(array, arrayIndex); }
            public IEnumerator<TValue> GetEnumerator() { return _c.GetEnumerator(); }
            IEnumerator IEnumerable.GetEnumerator() { return _c.GetEnumerator(); }
            bool ICollection<TValue>.Contains(TValue x) { return _c.Contains(x); }
            bool ICollection<TValue>.IsReadOnly { get { return true; } }
            void ICollection<TValue>.Add(TValue x) { throw No(); }
            void ICollection<TValue>.Clear() { throw No(); }
            bool ICollection<TValue>.Remove(TValue x) { throw No(); }
            void ICollection.CopyTo(Array array, int index) { foreach (TValue x in _c) array.SetValue(x, index++); }
            bool ICollection.IsSynchronized { get { return false; } }
            object ICollection.SyncRoot { get { return this; } }
        }
        IEnumerable<TKey> IReadOnlyDictionary<TKey, TValue>.Keys { get { return _d.Keys; } }
        IEnumerable<TValue> IReadOnlyDictionary<TKey, TValue>.Values { get { return _d.Values; } }
        public bool ContainsKey(TKey key) { return _d.ContainsKey(key); }
        public bool TryGetValue(TKey key, out TValue value) { return _d.TryGetValue(key, out value); }
        void IDictionary<TKey, TValue>.Add(TKey key, TValue value) { throw No(); }
        bool IDictionary<TKey, TValue>.Remove(TKey key) { throw No(); }
        bool ICollection<KeyValuePair<TKey, TValue>>.IsReadOnly { get { return true; } }
        void ICollection<KeyValuePair<TKey, TValue>>.Add(KeyValuePair<TKey, TValue> p) { throw No(); }
        void ICollection<KeyValuePair<TKey, TValue>>.Clear() { throw No(); }
        bool ICollection<KeyValuePair<TKey, TValue>>.Contains(KeyValuePair<TKey, TValue> p) { return _d.Contains(p); }
        bool ICollection<KeyValuePair<TKey, TValue>>.Remove(KeyValuePair<TKey, TValue> p) { throw No(); }
        void ICollection<KeyValuePair<TKey, TValue>>.CopyTo(KeyValuePair<TKey, TValue>[] array, int index) { _d.CopyTo(array, index); }
        public IEnumerator<KeyValuePair<TKey, TValue>> GetEnumerator() { return _d.GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return _d.GetEnumerator(); }
    }
    [Serializable] public abstract class KeyedCollection<TKey, TItem> : Collection<TItem> {
        Dictionary<TKey, TItem> _d;
        protected KeyedCollection() : this(null) { }
        protected KeyedCollection(IEqualityComparer<TKey> comparer) { _d = new Dictionary<TKey, TItem>(comparer); }
        protected KeyedCollection(IEqualityComparer<TKey> comparer, int threshold) : this(comparer) { }
        public IEqualityComparer<TKey> Comparer { get { return _d.Comparer; } }
        protected IDictionary<TKey, TItem> Dictionary { get { return _d; } }
        public TItem this[TKey key] { get { return _d[key]; } }
        public bool Contains(TKey key) { return _d.ContainsKey(key); }
        public bool Remove(TKey key) { TItem v; return _d.TryGetValue(key, out v) && Remove(v); }
        protected abstract TKey GetKeyForItem(TItem item);
        protected void ChangeItemKey(TItem item, TKey newKey) { _d.Remove(GetKeyForItem(item)); _d.Add(newKey, item); }
        protected override void ClearItems() { base.ClearItems(); _d.Clear(); }
        protected override void InsertItem(int index, TItem item) { _d.Add(GetKeyForItem(item), item); base.InsertItem(index, item); }
        protected override void RemoveItem(int index) { _d.Remove(GetKeyForItem(Items[index])); base.RemoveItem(index); }
        protected override void SetItem(int index, TItem item) { _d.Remove(GetKeyForItem(Items[index])); _d.Add(GetKeyForItem(item), item); base.SetItem(index, item); }
    }
}
