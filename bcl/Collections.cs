// 목록, 사전, 집합. 꺼내는 차례가 .NET Framework와 같도록 안쪽 모양(사슬과 빈칸 목록)도 같게 했다.
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Runtime.Serialization;

namespace System.Collections {
    public interface IEnumerator { bool MoveNext(); object Current { get; } void Reset(); }
    public interface IEnumerable { IEnumerator GetEnumerator(); }
    public interface ICollection : IEnumerable { void CopyTo(Array array, int index); int Count { get; } object SyncRoot { get; } bool IsSynchronized { get; } }
    public interface IList : ICollection {
        object this[int index] { get; set; }
        int Add(object value); bool Contains(object value); void Clear(); bool IsReadOnly { get; } bool IsFixedSize { get; }
        int IndexOf(object value); void Insert(int index, object value); void Remove(object value); void RemoveAt(int index);
    }
    public interface IDictionaryEnumerator : IEnumerator { object Key { get; } object Value { get; } DictionaryEntry Entry { get; } }
    public interface IDictionary : ICollection {
        object this[object key] { get; set; }
        ICollection Keys { get; } ICollection Values { get; }
        bool Contains(object key); void Add(object key, object value); void Clear(); bool IsReadOnly { get; } bool IsFixedSize { get; }
        new IDictionaryEnumerator GetEnumerator(); void Remove(object key);
    }
    public interface IComparer { int Compare(object x, object y); }
    public interface IEqualityComparer { bool Equals(object x, object y); int GetHashCode(object obj); }
    public interface IStructuralComparable { int CompareTo(object other, IComparer comparer); }
    public interface IStructuralEquatable { bool Equals(object other, IEqualityComparer comparer); int GetHashCode(IEqualityComparer comparer); }
    [Serializable] public struct DictionaryEntry {
        object _k, _v;
        public DictionaryEntry(object key, object value) { _k = key; _v = value; }
        public object Key { get { return _k; } set { _k = value; } }
        public object Value { get { return _v; } set { _v = value; } }
    }
    public static class StructuralComparisons {
        class E : IEqualityComparer {
            public new bool Equals(object x, object y) { IStructuralEquatable s = x as IStructuralEquatable; return s != null ? s.Equals(y, this) : object.Equals(x, y); }
            public int GetHashCode(object o) { IStructuralEquatable s = o as IStructuralEquatable; return s != null ? s.GetHashCode(this) : o == null ? 0 : o.GetHashCode(); }
        }
        class C : IComparer { public int Compare(object x, object y) { IStructuralComparable s = x as IStructuralComparable; return s != null ? s.CompareTo(y, this) : Comparer.Default.Compare(x, y); } }
        public static IEqualityComparer StructuralEqualityComparer { get { return new E(); } }
        public static IComparer StructuralComparer { get { return new C(); } }
    }
    [Serializable] public sealed class Comparer : IComparer {
        public static readonly Comparer Default = new Comparer(), DefaultInvariant = new Comparer();
        Comparer() { }
        public Comparer(Globalization.CultureInfo culture) { }
        public int Compare(object a, object b) {
            if (a == b) return 0;
            if (a == null) return -1;
            if (b == null) return 1;
            IComparable c = a as IComparable;
            if (c != null) return c.CompareTo(b);
            c = b as IComparable;
            if (c != null) return -c.CompareTo(a);
            throw new ArgumentException("At least one object must implement IComparable.");
        }
    }
    [Serializable] public class CaseInsensitiveComparer : IComparer {
        public CaseInsensitiveComparer() { }
        public CaseInsensitiveComparer(System.Globalization.CultureInfo culture) { if (culture == null) throw new ArgumentNullException("culture"); }
        public static CaseInsensitiveComparer Default { get { return new CaseInsensitiveComparer(); } }
        public static CaseInsensitiveComparer DefaultInvariant { get { return new CaseInsensitiveComparer(); } }
        public int Compare(object a, object b) { string x = a as string, y = b as string; return x != null && y != null ? string.Compare(x, y, true) : Comparer.Default.Compare(a, b); }
    }
    public interface IHashCodeProvider { int GetHashCode(object obj); }
    [Serializable] public class CaseInsensitiveHashCodeProvider : IHashCodeProvider {
        public CaseInsensitiveHashCodeProvider() { }
        public CaseInsensitiveHashCodeProvider(System.Globalization.CultureInfo culture) { if (culture == null) throw new ArgumentNullException("culture"); }
        public static CaseInsensitiveHashCodeProvider Default { get { return new CaseInsensitiveHashCodeProvider(); } }
        public static CaseInsensitiveHashCodeProvider DefaultInvariant { get { return new CaseInsensitiveHashCodeProvider(); } }
        public int GetHashCode(object obj) { if (obj == null) throw new ArgumentNullException("obj"); string s = obj as string; return s == null ? obj.GetHashCode() : s.ToLowerInvariant().GetHashCode(); }
    }

    [Serializable] public class ArrayList : IList, ICloneable {
        object[] _a;
        int _n, _ver;
        public ArrayList() { _a = new object[0]; }
        public ArrayList(int capacity) { if (capacity < 0) throw new ArgumentOutOfRangeException("capacity", "'capacity' must be non-negative."); _a = new object[capacity]; }
        public ArrayList(ICollection c) { if (c == null) throw new ArgumentNullException("c", "Collection cannot be null."); _a = new object[c.Count]; AddRange(c); }
        public virtual int Capacity { get { return _a.Length; } set { if (value < _n) throw new ArgumentOutOfRangeException("value", "capacity was less than the current size."); Array.Resize(ref _a, value); } }
        public virtual int Count { get { return _n; } }
        public virtual bool IsFixedSize { get { return false; } }
        public virtual bool IsReadOnly { get { return false; } }
        public virtual bool IsSynchronized { get { return false; } }
        public virtual object SyncRoot { get { return this; } }
        static Exception Out() { return new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection."); }
        public virtual object this[int index] { get { if ((uint)index >= (uint)_n) throw Out(); return _a[index]; } set { if ((uint)index >= (uint)_n) throw Out(); _a[index] = value; _ver++; } }
        void Room(int n) { if (_a.Length < n) Array.Resize(ref _a, Math.Max(n, _a.Length == 0 ? 4 : _a.Length * 2)); }
        public virtual int Add(object value) { Room(_n + 1); _a[_n] = value; _ver++; return _n++; }
        public virtual void AddRange(ICollection c) { InsertRange(_n, c); }
        public virtual void Clear() { Array.Clear(_a, 0, _n); _n = 0; _ver++; }
        public virtual object Clone() { ArrayList r = new ArrayList(_n); Array.Copy(_a, r._a, _n); r._n = _n; return r; }
        public virtual bool Contains(object item) { return IndexOf(item) >= 0; }
        public virtual void CopyTo(Array array) { CopyTo(array, 0); }
        public virtual void CopyTo(Array array, int arrayIndex) { Array.Copy(_a, 0, array, arrayIndex, _n); }
        public virtual void CopyTo(int index, Array array, int arrayIndex, int count) { Array.Copy(_a, index, array, arrayIndex, count); }
        public virtual IEnumerator GetEnumerator() { int v = _ver; return new Walk(this, v); }
        class Walk : IEnumerator {
            ArrayList _l; int _i = -1, _v;
            public Walk(ArrayList l, int v) { _l = l; _v = v; }
            void Same() { if (_v != _l._ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute."); }
            public bool MoveNext() { Same(); if (_i < _l._n) _i++; return _i < _l._n; }
            public object Current { get { if (_i < 0) throw new InvalidOperationException("Enumeration has not started. Call MoveNext."); if (_i >= _l._n) throw new InvalidOperationException("Enumeration already finished."); return _l._a[_i]; } }
            public void Reset() { Same(); _i = -1; }
        }
        public virtual int IndexOf(object value) { return Array.IndexOf<object>(_a, value, 0, _n); }
        public virtual int IndexOf(object value, int startIndex) { return Array.IndexOf<object>(_a, value, startIndex, _n - startIndex); }
        public virtual int LastIndexOf(object value) { return _n == 0 ? -1 : Array.LastIndexOf<object>(_a, value, _n - 1, _n); }
        public virtual void Insert(int index, object value) { if (index < 0 || index > _n) throw new ArgumentOutOfRangeException("index", "Insertion index was out of range. Must be non-negative and less than or equal to size."); Room(_n + 1); Array.Copy(_a, index, _a, index + 1, _n - index); _a[index] = value; _n++; _ver++; }
        public virtual void InsertRange(int index, ICollection c) {
            if (c == null) throw new ArgumentNullException("c", "Collection cannot be null.");
            if (index < 0 || index > _n) throw Out();
            int k = c.Count;
            if (k == 0) return;
            object[] t = new object[k];
            c.CopyTo(t, 0);
            Room(_n + k);
            Array.Copy(_a, index, _a, index + k, _n - index);
            Array.Copy(t, 0, _a, index, k);
            _n += k; _ver++;
        }
        public virtual void Remove(object obj) { int i = IndexOf(obj); if (i >= 0) RemoveAt(i); }
        public virtual void RemoveAt(int index) { if ((uint)index >= (uint)_n) throw Out(); _n--; Array.Copy(_a, index + 1, _a, index, _n - index); _a[_n] = null; _ver++; }
        public virtual void RemoveRange(int index, int count) { if (index < 0 || count < 0 || _n - index < count) throw new ArgumentException("Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection."); Array.Copy(_a, index + count, _a, index, _n - index - count); Array.Clear(_a, _n - count, count); _n -= count; _ver++; }
        public virtual ArrayList GetRange(int index, int count) { ArrayList r = new ArrayList(count); Array.Copy(_a, index, r._a, 0, count); r._n = count; return r; }
        public virtual void Reverse() { Array.Turn(_a, 0, _n); _ver++; }
        public virtual void Reverse(int index, int count) { Array.Turn(_a, index, count); _ver++; }
        public virtual void Sort() { Sort(0, _n, null); }
        public virtual void Sort(IComparer comparer) { Sort(0, _n, comparer); }
        public virtual void Sort(int index, int count, IComparer comparer) { Array.Sort((Array)_a, null, index, count, comparer); _ver++; }
        public virtual int BinarySearch(object value) { return Array.BinarySearch((Array)_a, 0, _n, value, null); }
        public virtual int BinarySearch(object value, IComparer comparer) { return Array.BinarySearch((Array)_a, 0, _n, value, comparer); }
        public virtual object[] ToArray() { object[] r = new object[_n]; Array.Copy(_a, r, _n); return r; }
        public virtual Array ToArray(Type type) { Array r = Array.CreateInstance(type, _n); Array.Copy(_a, r, _n); return r; }
        public virtual void TrimToSize() { Capacity = _n; }
        public static ArrayList Adapter(IList list) { return new ArrayList(list); }
        public virtual int IndexOf(object value, int startIndex, int count) { return Array.IndexOf<object>(_a, value, startIndex, count); }
        public virtual int LastIndexOf(object value, int startIndex) { return LastIndexOf(value, startIndex, startIndex + 1); }
        public virtual int LastIndexOf(object value, int startIndex, int count) { return _n == 0 ? -1 : Array.LastIndexOf<object>(_a, value, startIndex, count); }
        public virtual int BinarySearch(int index, int count, object value, IComparer comparer) { return Array.BinarySearch((Array)_a, index, count, value, comparer); }
        public virtual IEnumerator GetEnumerator(int index, int count) { return GetRange(index, count).GetEnumerator(); }
        public virtual void SetRange(int index, ICollection c) { if (c == null) throw new ArgumentNullException("c", "Collection cannot be null."); if (index < 0 || index > _n - c.Count) throw Out(); c.CopyTo(_a, index); _ver++; }
        public static ArrayList FixedSize(ArrayList list) { if (list == null) throw new ArgumentNullException("list"); return new Same(list); }
        public static IList FixedSize(IList list) { return FixedSize(new ArrayList(list)); }
        public static IList ReadOnly(IList list) { return ReadOnly(new ArrayList(list)); }
        public static IList Synchronized(IList list) { return Synchronized(new ArrayList(list)); }
        public static ArrayList Synchronized(ArrayList list) { if (list == null) throw new ArgumentNullException("list"); return new Shared(list); }
        /// 크기를 바꿀 수 없는 목록
        class Same : ArrayList {
            public Same(ArrayList l) { _a = l._a; _n = l._n; }
            static Exception No() { return new NotSupportedException("Collection was of a fixed size."); }
            public override bool IsFixedSize { get { return true; } }
            public override int Add(object v) { throw No(); }
            public override void Clear() { throw No(); }
            public override void Insert(int i, object v) { throw No(); }
            public override void InsertRange(int i, ICollection c) { throw No(); }
            public override void Remove(object v) { throw No(); }
            public override void RemoveAt(int i) { throw No(); }
            public override void RemoveRange(int i, int n) { throw No(); }
        }
        /// 여러 스레드가 함께 써도 되는 목록. 원래 목록을 잠그고 부른다
        class Shared : ArrayList {
            readonly ArrayList _l;
            public Shared(ArrayList l) { _l = l; }
            public override object SyncRoot { get { return _l.SyncRoot; } }
            public override bool IsSynchronized { get { return true; } }
            public override bool IsReadOnly { get { return _l.IsReadOnly; } }
            public override bool IsFixedSize { get { return _l.IsFixedSize; } }
            public override int Count { get { lock (SyncRoot) return _l.Count; } }
            public override int Capacity { get { lock (SyncRoot) return _l.Capacity; } set { lock (SyncRoot) _l.Capacity = value; } }
            public override object this[int i] { get { lock (SyncRoot) return _l[i]; } set { lock (SyncRoot) _l[i] = value; } }
            public override int Add(object v) { lock (SyncRoot) return _l.Add(v); }
            public override void AddRange(ICollection c) { lock (SyncRoot) _l.AddRange(c); }
            public override void Clear() { lock (SyncRoot) _l.Clear(); }
            public override object Clone() { lock (SyncRoot) return new Shared((ArrayList)_l.Clone()); }
            public override void CopyTo(Array a, int i) { lock (SyncRoot) _l.CopyTo(a, i); }
            public override void CopyTo(int k, Array a, int i, int n) { lock (SyncRoot) _l.CopyTo(k, a, i, n); }
            public override IEnumerator GetEnumerator() { lock (SyncRoot) return _l.GetEnumerator(); }
            public override int IndexOf(object v) { lock (SyncRoot) return _l.IndexOf(v); }
            public override int IndexOf(object v, int i) { lock (SyncRoot) return _l.IndexOf(v, i); }
            public override int LastIndexOf(object v) { lock (SyncRoot) return _l.LastIndexOf(v); }
            public override void Insert(int i, object v) { lock (SyncRoot) _l.Insert(i, v); }
            public override void InsertRange(int i, ICollection c) { lock (SyncRoot) _l.InsertRange(i, c); }
            public override void RemoveAt(int i) { lock (SyncRoot) _l.RemoveAt(i); }
            public override void Remove(object v) { lock (SyncRoot) _l.Remove(v); }
            public override void RemoveRange(int i, int n) { lock (SyncRoot) _l.RemoveRange(i, n); }
            public override ArrayList GetRange(int i, int n) { lock (SyncRoot) return _l.GetRange(i, n); }
            public override void Reverse() { lock (SyncRoot) _l.Reverse(); }
            public override void Reverse(int i, int n) { lock (SyncRoot) _l.Reverse(i, n); }
            public override void Sort(int i, int n, IComparer c) { lock (SyncRoot) _l.Sort(i, n, c); }
            public override void Sort() { lock (SyncRoot) _l.Sort(); }
            public override void Sort(IComparer c) { lock (SyncRoot) _l.Sort(c); }
            public override int BinarySearch(object v) { lock (SyncRoot) return _l.BinarySearch(v); }
            public override int BinarySearch(object v, IComparer c) { lock (SyncRoot) return _l.BinarySearch(v, c); }
            public override object[] ToArray() { lock (SyncRoot) return _l.ToArray(); }
            public override Array ToArray(Type t) { lock (SyncRoot) return _l.ToArray(t); }
        }
        public static ArrayList ReadOnly(ArrayList list) { return new Fixed(list); }
        public static ArrayList Repeat(object value, int count) { ArrayList r = new ArrayList(count); while (count-- > 0) r.Add(value); return r; }
        class Fixed : ArrayList {
            public Fixed(ArrayList l) { _a = l._a; _n = l._n; }
            static Exception No() { return new NotSupportedException("Collection is read-only."); }
            public override bool IsReadOnly { get { return true; } }
            public override bool IsFixedSize { get { return true; } }
            public override int Add(object v) { throw No(); }
            public override void Clear() { throw No(); }
            public override void Insert(int i, object v) { throw No(); }
            public override void Remove(object v) { throw No(); }
            public override void RemoveAt(int i) { throw No(); }
            public override object this[int i] { get { return base[i]; } set { throw No(); } }
        }
    }

    [Serializable] public class Hashtable : IDictionary, ICloneable, System.Runtime.Serialization.ISerializable, System.Runtime.Serialization.IDeserializationCallback {
        System.Runtime.Serialization.SerializationInfo _si;
        protected Hashtable(System.Runtime.Serialization.SerializationInfo info, System.Runtime.Serialization.StreamingContext context) { _si = info; }
        public virtual void GetObjectData(System.Runtime.Serialization.SerializationInfo info, System.Runtime.Serialization.StreamingContext context) { if (info == null) throw new ArgumentNullException("info"); info.AddValue("LoadFactor", _load / 0.72f); info.AddValue("Version", _ver); info.AddValue("Comparer", null, typeof(IComparer)); info.AddValue("HashCodeProvider", null, typeof(IHashCodeProvider)); if (_c != null) info.AddValue("KeyComparer", _c, typeof(IEqualityComparer)); info.AddValue("HashSize", _b.Length); object[] k = new object[_n], v = new object[_n]; Keys.CopyTo(k, 0); Values.CopyTo(v, 0); info.AddValue("Keys", k, typeof(object[])); info.AddValue("Values", v, typeof(object[])); }
        public virtual void OnDeserialization(object sender) { System.Runtime.Serialization.SerializationInfo i = _si; if (i == null) return; _si = null; _load = 0.72f * i.GetSingle("LoadFactor"); IComparer o = (IComparer)i.Seek("Comparer"); IHashCodeProvider h = (IHashCodeProvider)i.Seek("HashCodeProvider"); _c = (IEqualityComparer)i.Seek("KeyComparer") ?? (o != null || h != null ? new Pair(h, o) : null); _b = new Bucket[i.GetInt32("HashSize")]; _limit = (int)(_load * _b.Length); object[] k = (object[])i.Seek("Keys"), v = (object[])i.Seek("Values"); for (int j = 0; j < k.Length; j++) Insert(k[j], v[j], true); _ver = i.GetInt32("Version"); }
        // 이중 해시. 자리 수와 걸음이 .NET Framework와 같아야 꺼내는 차례가 같다
        struct Bucket { public object key, val; public int hash; }
        static readonly object Gone = new object();
        Bucket[] _b;
        int _n, _used, _limit, _ver;
        float _load;
        IEqualityComparer _c;
        public Hashtable() : this(0, 1.0f) { }
        public Hashtable(int capacity) : this(capacity, 1.0f) { }
        public Hashtable(int capacity, float loadFactor) {
            if (capacity < 0) throw new ArgumentOutOfRangeException("capacity", "Non-negative number required.");
            _load = 0.72f * loadFactor;
            double raw = capacity / _load;
            _b = new Bucket[raw > 3 ? Primes.Next((int)raw) : 3];
            _limit = (int)(_load * _b.Length);
        }
        public Hashtable(IEqualityComparer equalityComparer) : this(0, 1.0f) { _c = equalityComparer; }
        public Hashtable(int capacity, IEqualityComparer equalityComparer) : this(capacity, 1.0f) { _c = equalityComparer; }
        public Hashtable(IDictionary d) : this(d == null ? 0 : d.Count, 1.0f) { if (d == null) throw new ArgumentNullException("d", "Dictionary cannot be null."); foreach (DictionaryEntry e in d) Add(e.Key, e.Value); }
        public Hashtable(IDictionary d, IEqualityComparer equalityComparer) : this(d == null ? 0 : d.Count, 1.0f, equalityComparer) { if (d == null) throw new ArgumentNullException("d", "Dictionary cannot be null."); foreach (DictionaryEntry e in d) Add(e.Key, e.Value); } [Obsolete] public Hashtable(IDictionary d, IHashCodeProvider hcp, IComparer comparer) : this(d, 1.0f, hcp, comparer) { } [Obsolete] public Hashtable(IDictionary d, float loadFactor, IHashCodeProvider hcp, IComparer comparer) : this(d.Count, loadFactor, hcp, comparer) { foreach (DictionaryEntry e in d) Add(e.Key, e.Value); }
        protected virtual int GetHash(object key) { return _c != null ? _c.GetHashCode(key) : key.GetHashCode(); }
        protected virtual bool KeyEquals(object item, object key) { return item == key || (_c != null ? _c.Equals(item, key) : item != null && item.Equals(key)); }
        int Find(object key) {
            if (key == null) throw new ArgumentNullException("key", "Key cannot be null.");
            uint h = (uint)GetHash(key) & int.MaxValue, step = 1 + h * 101 % (uint)(_b.Length - 1);
            int i = (int)(h % (uint)_b.Length), k = 0;
            Bucket b;
            do {
                b = _b[i];
                if (b.key == null) return -1;
                if ((b.hash & int.MaxValue) == h && KeyEquals(b.key, key)) return i;
                i = (int)((i + step) % (uint)_b.Length);
            } while (b.hash < 0 && ++k < _b.Length);
            return -1;
        }
        void Grow(int size) {
            Bucket[] o = _b;
            _used = 0;
            _b = new Bucket[size];
            foreach (Bucket b in o) if (b.key != null && b.key != Gone) Place(b.key, b.val, b.hash & int.MaxValue);
            _limit = (int)(_load * size);
        }
        void Place(object key, object val, int hash) {
            uint step = 1 + (uint)hash * 101 % (uint)(_b.Length - 1);
            int i = (int)((uint)hash % (uint)_b.Length);
            while (_b[i].key != null && _b[i].key != Gone) {
                if (_b[i].hash >= 0) { _b[i].hash |= int.MinValue; _used++; }
                i = (int)((i + step) % (uint)_b.Length);
            }
            _b[i].key = key; _b[i].val = val; _b[i].hash |= hash;
        }
        void Insert(object key, object val, bool add) {
            if (key == null) throw new ArgumentNullException("key", "Key cannot be null.");
            if (_n >= _limit) Grow(Primes.Expand(_b.Length)); else if (_used > _limit && _n > 100) Grow(_b.Length);
            uint h = (uint)GetHash(key) & int.MaxValue, step = 1 + h * 101 % (uint)(_b.Length - 1);
            int i = (int)(h % (uint)_b.Length), empty = -1, k = 0;
            do {
                if (empty == -1 && _b[i].key == Gone && _b[i].hash < 0) empty = i;
                if (_b[i].key == null || _b[i].key == Gone && _b[i].hash >= 0) {
                    if (empty != -1) i = empty;
                    _b[i].val = val; _b[i].key = key; _b[i].hash |= (int)h; _n++; _ver++;
                    return;
                }
                if ((_b[i].hash & int.MaxValue) == h && KeyEquals(_b[i].key, key)) {
                    if (add) throw new ArgumentException("Item has already been added. Key in dictionary: '" + _b[i].key + "'  Key being added: '" + key + "'");
                    _b[i].val = val; _ver++;
                    return;
                }
                if (empty == -1 && _b[i].hash >= 0) { _b[i].hash |= int.MinValue; _used++; }
                i = (int)((i + step) % (uint)_b.Length);
            } while (++k < _b.Length);
            if (empty == -1) throw new InvalidOperationException("Hashtable insert failed. Load factor too high.");
            _b[empty].val = val; _b[empty].key = key; _b[empty].hash |= (int)h; _n++; _ver++;
        }
        public virtual void Add(object key, object value) { Insert(key, value, true); }
        public virtual object this[object key] { get { int i = Find(key); return i < 0 ? null : _b[i].val; } set { Insert(key, value, false); } }
        public virtual void Remove(object key) {
            int i = Find(key);
            if (i < 0) return;
            _b[i].hash &= int.MinValue;
            _b[i].key = _b[i].hash != 0 ? Gone : null;
            _b[i].val = null;
            _n--; _ver++;
        }
        public virtual void Clear() { Array.Clear(_b, 0, _b.Length); _n = _used = 0; _ver++; }
        public virtual bool Contains(object key) { return Find(key) >= 0; }
        public virtual bool ContainsKey(object key) { return Find(key) >= 0; }
        public virtual bool ContainsValue(object value) { foreach (Bucket b in _b) if (b.key != null && b.key != Gone && Equals(b.val, value)) return true; return false; }
        public virtual int Count { get { return _n; } }
        public virtual bool IsReadOnly { get { return false; } }
        public virtual bool IsFixedSize { get { return false; } }
        public virtual bool IsSynchronized { get { return false; } }
        public virtual object SyncRoot { get { return this; } }
        public virtual ICollection Keys { get { return new Side(this, true); } }
        public virtual ICollection Values { get { return new Side(this, false); } }
        public virtual void CopyTo(Array array, int index) { foreach (DictionaryEntry e in this) array.SetValue(e, index++); }
        public virtual object Clone() { Hashtable r = (Hashtable)MemberwiseClone(); r._b = (Bucket[])_b.Clone(); return r; }
        public Hashtable(int capacity, float loadFactor, IEqualityComparer equalityComparer) : this(capacity, loadFactor) { _c = equalityComparer; }
        public Hashtable(IDictionary d, float loadFactor) : this(d) { }
        public Hashtable(IDictionary d, float loadFactor, IEqualityComparer equalityComparer) : this(d.Count, loadFactor, equalityComparer) { foreach (DictionaryEntry e in d) Add(e.Key, e.Value); }
        public Hashtable(IHashCodeProvider hcp, IComparer comparer) : this(0, 1.0f, hcp, comparer) { }
        public Hashtable(int capacity, IHashCodeProvider hcp, IComparer comparer) : this(capacity, 1.0f, hcp, comparer) { }
        public Hashtable(int capacity, float loadFactor, IHashCodeProvider hcp, IComparer comparer) : this(capacity, loadFactor) { if (hcp != null || comparer != null) _c = new Pair(hcp, comparer); }
        protected IEqualityComparer EqualityComparer { get { return _c; } }
        [Serializable] class Pair : IEqualityComparer {
            readonly IHashCodeProvider _h; readonly IComparer _o;
            public Pair(IHashCodeProvider h, IComparer o) { _h = h; _o = o; }
            public new bool Equals(object a, object b) { return a == b || a != null && b != null && (_o != null ? _o.Compare(a, b) == 0 : a.Equals(b)); }
            public int GetHashCode(object o) { return _h != null ? _h.GetHashCode(o) : o.GetHashCode(); }
        }
        public static Hashtable Synchronized(Hashtable table) { if (table == null) throw new ArgumentNullException("table"); return new Shared(table); }
        class Shared : Hashtable {
            readonly Hashtable _t;
            public Shared(Hashtable t) { _t = t; }
            public override object SyncRoot { get { return _t.SyncRoot; } }
            public override bool IsSynchronized { get { return true; } }
            public override int Count { get { return _t.Count; } }
            public override object this[object key] { get { return _t[key]; } set { lock (SyncRoot) _t[key] = value; } }
            public override void Add(object key, object value) { lock (SyncRoot) _t.Add(key, value); }
            public override void Clear() { lock (SyncRoot) _t.Clear(); }
            public override bool Contains(object key) { return _t.Contains(key); }
            public override bool ContainsKey(object key) { return _t.ContainsKey(key); }
            public override bool ContainsValue(object value) { lock (SyncRoot) return _t.ContainsValue(value); }
            public override void Remove(object key) { lock (SyncRoot) _t.Remove(key); }
            public override void CopyTo(Array a, int i) { lock (SyncRoot) _t.CopyTo(a, i); }
            public override object Clone() { lock (SyncRoot) return new Shared((Hashtable)_t.Clone()); }
            public override IDictionaryEnumerator GetEnumerator() { return _t.GetEnumerator(); }
            public override ICollection Keys { get { lock (SyncRoot) return _t.Keys; } }
            public override ICollection Values { get { lock (SyncRoot) return _t.Values; } }
        }
        public virtual IDictionaryEnumerator GetEnumerator() { return new Walk(this, 2); }
        IEnumerator IEnumerable.GetEnumerator() { return new Walk(this, 2); }
        class Walk : IDictionaryEnumerator {
            Hashtable _h; int _i, _v, _k; bool _on;
            public Walk(Hashtable h, int k) { _h = h; _i = h._b.Length; _v = h._ver; _k = k; }
            void Same() { if (_v != _h._ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute."); }
            public bool MoveNext() { Same(); while (_i > 0) { _i--; object k = _h._b[_i].key; if (k != null && k != Gone) return _on = true; } return _on = false; }
            void Here() { if (!_on) throw new InvalidOperationException("Enumeration has either not started or has already finished."); }
            public object Key { get { Here(); return _h._b[_i].key; } }
            public object Value { get { Here(); return _h._b[_i].val; } }
            public DictionaryEntry Entry { get { return new DictionaryEntry(Key, Value); } }
            public object Current { get { return _k == 0 ? Key : _k == 1 ? Value : (object)Entry; } }
            public void Reset() { Same(); _i = _h._b.Length; _on = false; }
        }
        class Side : ICollection {
            Hashtable _h; bool _k;
            public Side(Hashtable h, bool k) { _h = h; _k = k; }
            public IEnumerator GetEnumerator() { return new Walk(_h, _k ? 0 : 1); }
            public int Count { get { return _h._n; } }
            public void CopyTo(Array a, int i) { foreach (object o in this) a.SetValue(o, i++); }
            public object SyncRoot { get { return _h; } }
            public bool IsSynchronized { get { return false; } }
        }
    }
    static class Primes {
        static readonly int[] _p = { 3, 7, 11, 17, 23, 29, 37, 47, 59, 71, 89, 107, 131, 163, 197, 239, 293, 353, 431, 521, 631, 761, 919, 1103, 1327, 1597, 1931, 2333, 2801, 3371, 4049, 4861, 5839, 7013, 8419, 10103, 12143, 14591, 17519, 21023, 25229, 30293, 36353, 43627, 52361, 62851, 75431, 90523, 108631, 130363, 156437, 187751, 225307, 270371, 324449, 389357, 467237, 560689, 672827, 807403, 968897, 1162687, 1395263, 1674319, 2009191, 2411033, 2893249, 3471899, 4166287, 4999559, 5999471, 7199369 };
        internal static int Next(int min) {
            foreach (int p in _p) if (p >= min) return p;
            for (int i = min | 1; i < int.MaxValue; i += 2) {
                if ((i - 1) % 101 == 0) continue;
                int d = 3;
                while (d * (long)d <= i && i % d != 0) d += 2;
                if (d * (long)d > i) return i;
            }
            return min;
        }
        internal static int Expand(int old) { return Next(2 * old); }
    }
    [Serializable] public class Stack : ICollection, ICloneable {
        public static Stack Synchronized(Stack stack) { if (stack == null) throw new ArgumentNullException("stack"); return new Shared(stack); }
        class Shared : Stack {
            readonly Stack _l;
            public Shared(Stack l) { _l = l; }
            public override object SyncRoot { get { return _l.SyncRoot; } }
            public override bool IsSynchronized { get { return true; } }
            public override int Count { get { lock (SyncRoot) return _l.Count; } }
            public override void Push(object o) { lock (SyncRoot) _l.Push(o); }
            public override object Pop() { lock (SyncRoot) return _l.Pop(); }
            public override object Peek() { lock (SyncRoot) return _l.Peek(); }
            public override void Clear() { lock (SyncRoot) _l.Clear(); }
            public override bool Contains(object o) { lock (SyncRoot) return _l.Contains(o); }
            public override object[] ToArray() { lock (SyncRoot) return _l.ToArray(); }
            public override void CopyTo(Array a, int i) { lock (SyncRoot) _l.CopyTo(a, i); }
            public override IEnumerator GetEnumerator() { lock (SyncRoot) return _l.GetEnumerator(); }
            public override object Clone() { lock (SyncRoot) return new Shared((Stack)_l.Clone()); }
        }

        object[] _a = new object[10]; int _n, _ver;
        public Stack() { }
        public Stack(int initialCapacity) { _a = new object[Math.Max(10, initialCapacity)]; }
        public Stack(ICollection col) { if (col == null) throw new ArgumentNullException("col"); foreach (object o in col) Push(o); }
        public virtual int Count { get { return _n; } }
        public virtual void Push(object obj) { if (_n == _a.Length) Array.Resize(ref _a, 2 * _n); _a[_n++] = obj; _ver++; }
        public virtual object Pop() { if (_n == 0) throw new InvalidOperationException("Stack empty."); _ver++; object r = _a[--_n]; _a[_n] = null; return r; }
        public virtual object Peek() { if (_n == 0) throw new InvalidOperationException("Stack empty."); return _a[_n - 1]; }
        public virtual void Clear() { Array.Clear(_a, 0, _n); _n = 0; _ver++; }
        public virtual bool Contains(object obj) { return Array.IndexOf<object>(_a, obj, 0, _n) >= 0; }
        public virtual object[] ToArray() { object[] r = new object[_n]; for (int i = 0; i < _n; i++) r[i] = _a[_n - 1 - i]; return r; }
        public virtual void CopyTo(Array array, int index) { ToArray().CopyTo(array, index); }
        public virtual object Clone() { Stack s = (Stack)MemberwiseClone(); s._a = (object[])_a.Clone(); return s; }
        public virtual bool IsSynchronized { get { return false; } }
        public virtual object SyncRoot { get { return this; } }
        public virtual IEnumerator GetEnumerator() { int v = _ver; for (int i = _n - 1; i >= 0; i--) { if (v != _ver) throw new InvalidOperationException("Collection was modified; enumeration operation may not execute."); yield return _a[i]; } }
    }
    [Serializable] public class Queue : ICollection, ICloneable {
        Generic.Queue<object> _q;
        public Queue() { _q = new Generic.Queue<object>(); }
        public Queue(int capacity) { _q = new Generic.Queue<object>(capacity); }
        public Queue(ICollection col) : this() { if (col == null) throw new ArgumentNullException("col"); foreach (object o in col) Enqueue(o); }
        public virtual int Count { get { return _q.Count; } }
        public virtual void Enqueue(object obj) { _q.Enqueue(obj); }
        public virtual object Dequeue() { return _q.Dequeue(); }
        public virtual object Peek() { return _q.Peek(); }
        public virtual void Clear() { _q.Clear(); }
        public virtual bool Contains(object obj) { return _q.Contains(obj); }
        public virtual object[] ToArray() { return _q.ToArray(); }
        public virtual void CopyTo(Array array, int index) { ToArray().CopyTo(array, index); }
        public virtual object Clone() { return new Queue(this); }
        public virtual bool IsSynchronized { get { return false; } }
        public virtual object SyncRoot { get { return this; } }
        public virtual IEnumerator GetEnumerator() { return _q.GetEnumerator(); }
        public Queue(int capacity, float growFactor) : this(capacity) { }
        public virtual void TrimToSize() { _q.TrimExcess(); }
        public static Queue Synchronized(Queue queue) { if (queue == null) throw new ArgumentNullException("queue"); return new Shared(queue); }
        class Shared : Queue {
            readonly Queue _l;
            public Shared(Queue l) { _l = l; }
            public override object SyncRoot { get { return _l.SyncRoot; } }
            public override bool IsSynchronized { get { return true; } }
            public override int Count { get { lock (SyncRoot) return _l.Count; } }
            public override void Enqueue(object o) { lock (SyncRoot) _l.Enqueue(o); }
            public override object Dequeue() { lock (SyncRoot) return _l.Dequeue(); }
            public override object Peek() { lock (SyncRoot) return _l.Peek(); }
            public override void Clear() { lock (SyncRoot) _l.Clear(); }
            public override bool Contains(object o) { lock (SyncRoot) return _l.Contains(o); }
            public override object[] ToArray() { lock (SyncRoot) return _l.ToArray(); }
            public override void CopyTo(Array a, int i) { lock (SyncRoot) _l.CopyTo(a, i); }
            public override IEnumerator GetEnumerator() { lock (SyncRoot) return _l.GetEnumerator(); }
            public override object Clone() { lock (SyncRoot) return new Shared((Queue)_l.Clone()); }
        }
    }
    [Serializable] public class SortedList : IDictionary, ICloneable {
        public SortedList(IComparer comparer, int capacity) : this(comparer) { }
        public SortedList(IDictionary d, IComparer comparer) : this(comparer) { if (d == null) throw new ArgumentNullException("d", "Dictionary cannot be null."); foreach (DictionaryEntry e in d) Add(e.Key, e.Value); }
        public virtual int Capacity { get { return Math.Max(_k.Capacity, 16); } set { if (value < Count) throw new ArgumentOutOfRangeException("value", "capacity was less than the current size."); } }
        public virtual void TrimToSize() { }

        ArrayList _k = new ArrayList(), _v = new ArrayList();
        IComparer _c = Comparer.Default;
        public SortedList() { }
        public SortedList(int initialCapacity) { }
        public SortedList(IComparer comparer) { if (comparer != null) _c = comparer; }
        public SortedList(IDictionary d) { foreach (DictionaryEntry e in d) Add(e.Key, e.Value); }
        public virtual int Count { get { return _k.Count; } }
        public virtual ICollection Keys { get { return _k; } }
        public virtual ICollection Values { get { return _v; } }
        public virtual IList GetKeyList() { return ArrayList.ReadOnly(_k); }
        public virtual IList GetValueList() { return ArrayList.ReadOnly(_v); }
        public virtual object GetByIndex(int i) { return _v[i]; }
        public virtual void SetByIndex(int i, object value) { _v[i] = value; }
        public virtual object GetKey(int i) { return _k[i]; }
        public virtual int IndexOfKey(object key) { if (key == null) throw new ArgumentNullException("key", "Key cannot be null."); int i = _k.BinarySearch(key, _c); return i < 0 ? -1 : i; }
        public virtual int IndexOfValue(object value) { return _v.IndexOf(value); }
        public virtual void Add(object key, object value) { if (key == null) throw new ArgumentNullException("key", "Key cannot be null."); int i = _k.BinarySearch(key, _c); if (i >= 0) throw new ArgumentException("Item has already been added. Key in dictionary: '" + _k[i] + "'  Key being added: '" + key + "'"); _k.Insert(~i, key); _v.Insert(~i, value); }
        public virtual object this[object key] { get { int i = IndexOfKey(key); return i < 0 ? null : _v[i]; } set { int i = IndexOfKey(key); if (i >= 0) _v[i] = value; else Add(key, value); } }
        public virtual void Remove(object key) { int i = IndexOfKey(key); if (i >= 0) RemoveAt(i); }
        public virtual void RemoveAt(int i) { _k.RemoveAt(i); _v.RemoveAt(i); }
        public virtual void Clear() { _k.Clear(); _v.Clear(); }
        public virtual bool Contains(object key) { return IndexOfKey(key) >= 0; }
        public virtual bool ContainsKey(object key) { return IndexOfKey(key) >= 0; }
        public virtual bool ContainsValue(object value) { return IndexOfValue(value) >= 0; }
        public virtual bool IsReadOnly { get { return false; } }
        public virtual bool IsFixedSize { get { return false; } }
        public virtual bool IsSynchronized { get { return false; } }
        public virtual object SyncRoot { get { return this; } }
        public virtual void CopyTo(Array array, int index) { for (int i = 0; i < Count; i++) array.SetValue(new DictionaryEntry(_k[i], _v[i]), index + i); }
        public virtual object Clone() { return new SortedList(this); }
        public virtual IDictionaryEnumerator GetEnumerator() { return new Pairs(_k.ToArray(), _v.ToArray()); }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
    }
    class Pairs : IDictionaryEnumerator {
        object[] _k, _v; int _i = -1;
        public Pairs(object[] k, object[] v) { _k = k; _v = v; }
        public bool MoveNext() { return _i < _k.Length && ++_i < _k.Length; }
        public object Key { get { return _k[_i]; } }
        public object Value { get { return _v[_i]; } }
        public DictionaryEntry Entry { get { return new DictionaryEntry(_k[_i], _v[_i]); } }
        public object Current { get { return Entry; } }
        public void Reset() { _i = -1; }
    }
    /// Exception.Data와 ListDictionary의 속. 넣은 차례 그대로다
    [Serializable] class ListDictionaryInternal : IDictionary {
        protected ArrayList _k = new ArrayList(), _v = new ArrayList();
        public object this[object key] { get { if (key == null) throw new ArgumentNullException("key"); int i = _k.IndexOf(key); return i < 0 ? null : _v[i]; } set { if (key == null) throw new ArgumentNullException("key"); int i = _k.IndexOf(key); if (i >= 0) _v[i] = value; else { _k.Add(key); _v.Add(value); } } }
        public ICollection Keys { get { return _k; } }
        public ICollection Values { get { return _v; } }
        public bool Contains(object key) { return _k.Contains(key); }
        public void Add(object key, object value) { if (key == null) throw new ArgumentNullException("key"); if (_k.Contains(key)) throw new ArgumentException("An item with the same key has already been added."); _k.Add(key); _v.Add(value); }
        public void Clear() { _k.Clear(); _v.Clear(); }
        public bool IsReadOnly { get { return false; } }
        public bool IsFixedSize { get { return false; } }
        public int Count { get { return _k.Count; } }
        public bool IsSynchronized { get { return false; } }
        public object SyncRoot { get { return this; } }
        public void Remove(object key) { int i = _k.IndexOf(key); if (i >= 0) { _k.RemoveAt(i); _v.RemoveAt(i); } }
        public void CopyTo(Array array, int index) { for (int i = 0; i < Count; i++) array.SetValue(new DictionaryEntry(_k[i], _v[i]), index + i); }
        public IDictionaryEnumerator GetEnumerator() { return new Pairs(_k.ToArray(), _v.ToArray()); }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
    }
    [Serializable] public sealed class BitArray : ICollection, ICloneable {
        bool[] _b;
        public BitArray(int length) : this(length, false) { }
        public BitArray(int length, bool defaultValue) { if (length < 0) throw new ArgumentOutOfRangeException("length", "Non-negative number required."); _b = new bool[length]; if (defaultValue) SetAll(true); }
        public BitArray(byte[] bytes) { if (bytes == null) throw new ArgumentNullException("bytes"); _b = new bool[bytes.Length * 8]; for (int i = 0; i < _b.Length; i++) _b[i] = (bytes[i / 8] >> i % 8 & 1) != 0; }
        public BitArray(int[] values) { if (values == null) throw new ArgumentNullException("values"); _b = new bool[values.Length * 32]; for (int i = 0; i < _b.Length; i++) _b[i] = (values[i / 32] >> i % 32 & 1) != 0; }
        public BitArray(bool[] values) { if (values == null) throw new ArgumentNullException("values"); _b = (bool[])values.Clone(); }
        public BitArray(BitArray bits) { if (bits == null) throw new ArgumentNullException("bits"); _b = (bool[])bits._b.Clone(); }
        public bool this[int index] { get { return Get(index); } set { Set(index, value); } }
        public bool Get(int index) { if ((uint)index >= (uint)_b.Length) throw new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection."); return _b[index]; }
        public void Set(int index, bool value) { if ((uint)index >= (uint)_b.Length) throw new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection."); _b[index] = value; }
        public void SetAll(bool value) { for (int i = 0; i < _b.Length; i++) _b[i] = value; }
        void Same(BitArray o) { if (o == null) throw new ArgumentNullException("value"); if (o._b.Length != _b.Length) throw new ArgumentException("Array lengths must be the same."); }
        public BitArray And(BitArray value) { Same(value); for (int i = 0; i < _b.Length; i++) _b[i] &= value._b[i]; return this; }
        public BitArray Or(BitArray value) { Same(value); for (int i = 0; i < _b.Length; i++) _b[i] |= value._b[i]; return this; }
        public BitArray Xor(BitArray value) { Same(value); for (int i = 0; i < _b.Length; i++) _b[i] ^= value._b[i]; return this; }
        public BitArray Not() { for (int i = 0; i < _b.Length; i++) _b[i] = !_b[i]; return this; }
        public int Length { get { return _b.Length; } set { Array.Resize(ref _b, value); } }
        public int Count { get { return _b.Length; } }
        public object SyncRoot { get { return this; } }
        public bool IsSynchronized { get { return false; } }
        public bool IsReadOnly { get { return false; } }
        public object Clone() { return new BitArray(this); }
        public IEnumerator GetEnumerator() { return _b.GetEnumerator(); }
        public void CopyTo(Array array, int index) {
            bool[] a = array as bool[];
            byte[] b = array as byte[];
            int[] c = array as int[];
            if (a != null) Array.Copy(_b, 0, a, index, _b.Length);
            else if (b != null) { for (int i = 0; i < _b.Length; i++) { if (i % 8 == 0) b[index + i / 8] = 0; if (_b[i]) b[index + i / 8] |= (byte)(1 << i % 8); } }
            else if (c != null) { for (int i = 0; i < _b.Length; i++) { if (i % 32 == 0) c[index + i / 32] = 0; if (_b[i]) c[index + i / 32] |= 1 << i % 32; } }
            else throw new ArgumentException("Only supported array types for CopyTo on BitArrays are Boolean[], Int32[] and Byte[].");
        }
    }
    [Serializable] public abstract class CollectionBase : IList {
        ArrayList _l = new ArrayList();
        protected CollectionBase() { }
        protected CollectionBase(int capacity) { }
        protected ArrayList InnerList { get { return _l; } }
        protected IList List { get { return this; } }
        public int Capacity { get { return _l.Capacity; } set { _l.Capacity = value; } }
        public int Count { get { return _l.Count; } }
        public void Clear() { OnClear(); _l.Clear(); OnClearComplete(); }
        public void RemoveAt(int index) { object v = _l[index]; OnValidate(v); OnRemove(index, v); _l.RemoveAt(index); OnRemoveComplete(index, v); }
        bool IList.IsReadOnly { get { return false; } }
        bool IList.IsFixedSize { get { return false; } }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        void ICollection.CopyTo(Array array, int index) { _l.CopyTo(array, index); }
        object IList.this[int index] { get { return _l[index]; } set { OnValidate(value); object old = _l[index]; OnSet(index, old, value); _l[index] = value; OnSetComplete(index, old, value); } }
        bool IList.Contains(object value) { return _l.Contains(value); }
        int IList.Add(object value) { OnValidate(value); OnInsert(_l.Count, value); int i = _l.Add(value); OnInsertComplete(i, value); return i; }
        void IList.Remove(object value) { OnValidate(value); int i = _l.IndexOf(value); if (i < 0) throw new ArgumentException("Cannot remove the specified item because it was not found in the specified Collection."); OnRemove(i, value); _l.RemoveAt(i); OnRemoveComplete(i, value); }
        int IList.IndexOf(object value) { return _l.IndexOf(value); }
        void IList.Insert(int index, object value) { OnValidate(value); OnInsert(index, value); _l.Insert(index, value); OnInsertComplete(index, value); }
        public IEnumerator GetEnumerator() { return _l.GetEnumerator(); }
        protected virtual void OnSet(int index, object oldValue, object newValue) { }
        protected virtual void OnInsert(int index, object value) { }
        protected virtual void OnClear() { }
        protected virtual void OnRemove(int index, object value) { }
        protected virtual void OnValidate(object value) { if (value == null) throw new ArgumentNullException("value"); }
        protected virtual void OnSetComplete(int index, object oldValue, object newValue) { }
        protected virtual void OnInsertComplete(int index, object value) { }
        protected virtual void OnClearComplete() { }
        protected virtual void OnRemoveComplete(int index, object value) { }
    }
    [Serializable] public abstract class ReadOnlyCollectionBase : ICollection {
        ArrayList _l = new ArrayList();
        protected ArrayList InnerList { get { return _l; } }
        public virtual int Count { get { return _l.Count; } }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        void ICollection.CopyTo(Array array, int index) { _l.CopyTo(array, index); }
        public virtual IEnumerator GetEnumerator() { return _l.GetEnumerator(); }
    }
    [Serializable] public abstract class DictionaryBase : IDictionary {
        Hashtable _h = new Hashtable();
        protected Hashtable InnerHashtable { get { return _h; } }
        protected IDictionary Dictionary { get { return this; } }
        public int Count { get { return _h.Count; } }
        public void Clear() { OnClear(); _h.Clear(); OnClearComplete(); }
        public void CopyTo(Array array, int index) { _h.CopyTo(array, index); }
        public IDictionaryEnumerator GetEnumerator() { return _h.GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return _h.GetEnumerator(); }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        bool IDictionary.IsReadOnly { get { return false; } }
        bool IDictionary.IsFixedSize { get { return false; } }
        ICollection IDictionary.Keys { get { return _h.Keys; } }
        ICollection IDictionary.Values { get { return _h.Values; } }
        object IDictionary.this[object key] { get { return OnGet(key, _h[key]); } set {
                OnValidate(key, value);
                bool had = _h.Contains(key); object old = _h[key];
                OnSet(key, old, value);
                _h[key] = value;
                try { OnSetComplete(key, old, value); } catch { if (had) _h[key] = old; else _h.Remove(key); throw; }
            }
        }
        bool IDictionary.Contains(object key) { return _h.Contains(key); }
        void IDictionary.Add(object key, object value) { OnValidate(key, value); OnInsert(key, value); _h.Add(key, value); try { OnInsertComplete(key, value); } catch { _h.Remove(key); throw; } }
        void IDictionary.Remove(object key) {
            if (!_h.Contains(key)) return;
            object old = _h[key];
            OnValidate(key, old); OnRemove(key, old);
            _h.Remove(key);
            try { OnRemoveComplete(key, old); } catch { _h.Add(key, old); throw; }
        }
        protected virtual void OnClear() { }
        protected virtual void OnClearComplete() { }
        protected virtual void OnInsertComplete(object key, object value) { }
        protected virtual void OnRemove(object key, object value) { }
        protected virtual void OnRemoveComplete(object key, object value) { }
        protected virtual void OnSet(object key, object oldValue, object newValue) { }
        protected virtual void OnSetComplete(object key, object oldValue, object newValue) { }
        protected virtual object OnGet(object key, object currentValue) { return currentValue; }
        protected virtual void OnInsert(object key, object value) { }
        protected virtual void OnValidate(object key, object value) { }
    }
}
namespace System.Collections.Specialized {
    [Serializable] public class ListDictionary : IDictionary {
        ListDictionaryInternal _d = new ListDictionaryInternal();
        public ListDictionary() { }
        public ListDictionary(IComparer comparer) { }
        public object this[object key] { get { return _d[key]; } set { _d[key] = value; } }
        public ICollection Keys { get { return _d.Keys; } }
        public ICollection Values { get { return _d.Values; } }
        public bool Contains(object key) { return _d.Contains(key); }
        public void Add(object key, object value) { _d.Add(key, value); }
        public void Clear() { _d.Clear(); }
        public bool IsReadOnly { get { return false; } }
        public bool IsFixedSize { get { return false; } }
        public int Count { get { return _d.Count; } }
        public bool IsSynchronized { get { return false; } }
        public object SyncRoot { get { return this; } }
        public void Remove(object key) { _d.Remove(key); }
        public void CopyTo(Array array, int index) { _d.CopyTo(array, index); }
        public IDictionaryEnumerator GetEnumerator() { return _d.GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return _d.GetEnumerator(); }
    }
    [Serializable] public class StringCollection : IList {
        ArrayList _l = new ArrayList();
        public string this[int index] { get { return (string)_l[index]; } set { _l[index] = value; } }
        object IList.this[int index] { get { return _l[index]; } set { _l[index] = (string)value; } }
        public int Count { get { return _l.Count; } }
        public int Add(string value) { return _l.Add(value); }
        public void AddRange(string[] value) { _l.AddRange(value); }
        public void Clear() { _l.Clear(); }
        public bool Contains(string value) { return _l.Contains(value); }
        public void CopyTo(string[] array, int index) { _l.CopyTo(array, index); }
        public int IndexOf(string value) { return _l.IndexOf(value); }
        public void Insert(int index, string value) { _l.Insert(index, value); }
        public void Remove(string value) { _l.Remove(value); }
        public void RemoveAt(int index) { _l.RemoveAt(index); }
        public bool IsReadOnly { get { return false; } }
        bool IList.IsFixedSize { get { return false; } }
        public bool IsSynchronized { get { return false; } }
        public object SyncRoot { get { return this; } }
        int IList.Add(object value) { return _l.Add(value); }
        bool IList.Contains(object value) { return _l.Contains(value); }
        int IList.IndexOf(object value) { return _l.IndexOf(value); }
        void IList.Insert(int index, object value) { _l.Insert(index, value); }
        void IList.Remove(object value) { _l.Remove(value); }
        void ICollection.CopyTo(Array array, int index) { _l.CopyTo(array, index); }
        IEnumerator IEnumerable.GetEnumerator() { return _l.GetEnumerator(); }
        public StringEnumerator GetEnumerator() { return new StringEnumerator(_l.GetEnumerator()); }
    }
    public class StringEnumerator { IEnumerator _e; internal StringEnumerator(IEnumerator e) { _e = e; } public string Current { get { return (string)_e.Current; } } public bool MoveNext() { return _e.MoveNext(); } public void Reset() { _e.Reset(); } }
    [Serializable] public class StringDictionary : IEnumerable {
        Hashtable _h = new Hashtable();
        static string Low(string k) { if (k == null) throw new ArgumentNullException("key"); return k.ToLowerInvariant(); }
        public virtual int Count { get { return _h.Count; } }
        public virtual string this[string key] { get { return (string)_h[Low(key)]; } set { _h[Low(key)] = value; } }
        public virtual ICollection Keys { get { return _h.Keys; } }
        public virtual ICollection Values { get { return _h.Values; } }
        public virtual void Add(string key, string value) { _h.Add(Low(key), value); }
        public virtual void Clear() { _h.Clear(); }
        public virtual bool ContainsKey(string key) { return _h.ContainsKey(Low(key)); }
        public virtual bool ContainsValue(string value) { return _h.ContainsValue(value); }
        public virtual void Remove(string key) { _h.Remove(Low(key)); }
        public virtual IEnumerator GetEnumerator() { return _h.GetEnumerator(); }
    }
    [Serializable] public abstract class NameObjectCollectionBase : ICollection, System.Runtime.Serialization.ISerializable, System.Runtime.Serialization.IDeserializationCallback {
        // 넣은 차례를 지키고, 이름은 대소문자를 가리지 않는다
        List<string> _k = new List<string>(); List<object> _v = new List<object>();
        IEqualityComparer _c = StringComparer.InvariantCultureIgnoreCase;
        protected NameObjectCollectionBase() { }
        protected NameObjectCollectionBase(int capacity) { } protected NameObjectCollectionBase(int capacity, IEqualityComparer equalityComparer) : this(equalityComparer) { }
        System.Runtime.Serialization.SerializationInfo _si; protected NameObjectCollectionBase(System.Runtime.Serialization.SerializationInfo info, System.Runtime.Serialization.StreamingContext context) { _si = info; }
        public virtual void GetObjectData(System.Runtime.Serialization.SerializationInfo info, System.Runtime.Serialization.StreamingContext context) { if (info == null) throw new ArgumentNullException("info"); info.AddValue("ReadOnly", IsReadOnly); info.AddValue("KeyComparer", _c, typeof(IEqualityComparer)); info.AddValue("Count", _k.Count); info.AddValue("Keys", _k.ToArray(), typeof(string[])); object[] v = new object[_v.Count]; for (int i = 0; i < v.Length; i++) v[i] = _v[i] is List<string> ? new ArrayList(((List<string>)_v[i]).ToArray()) : _v[i]; info.AddValue("Values", v, typeof(object[])); }
        public virtual void OnDeserialization(object sender) { System.Runtime.Serialization.SerializationInfo i = _si; if (i == null) return; _si = null; IsReadOnly = i.GetBoolean("ReadOnly"); _c = (IEqualityComparer)i.GetValue("KeyComparer", typeof(IEqualityComparer)); _k.AddRange((string[])i.GetValue("Keys", typeof(string[]))); foreach (object v in (object[])i.GetValue("Values", typeof(object[]))) _v.Add(this is NameValueCollection && v is ArrayList ? new List<string>((string[])((ArrayList)v).ToArray(typeof(string))) : v); }
        protected NameObjectCollectionBase(IEqualityComparer equalityComparer) { if (equalityComparer != null) _c = equalityComparer; }
        int Find(string name) { for (int i = 0; i < _k.Count; i++) if (name == null ? _k[i] == null : _k[i] != null && _c.Equals(_k[i], name)) return i; return -1; }
        protected bool IsReadOnly { get; set; }
        protected void BaseAdd(string name, object value) { _k.Add(name); _v.Add(value); }
        protected void BaseRemove(string name) { for (int i; (i = Find(name)) >= 0;) BaseRemoveAt(i); }
        protected void BaseRemoveAt(int index) { _k.RemoveAt(index); _v.RemoveAt(index); }
        protected void BaseClear() { _k.Clear(); _v.Clear(); }
        protected object BaseGet(string name) { int i = Find(name); return i < 0 ? null : _v[i]; }
        protected object BaseGet(int index) { return _v[index]; }
        protected string BaseGetKey(int index) { return _k[index]; }
        protected void BaseSet(string name, object value) { int i = Find(name); if (i < 0) BaseAdd(name, value); else _v[i] = value; }
        protected void BaseSet(int index, object value) { _v[index] = value; }
        protected string[] BaseGetAllKeys() { return _k.ToArray(); }
        protected object[] BaseGetAllValues() { return _v.ToArray(); }
        protected bool BaseHasKeys() { return _k.Exists(k => k != null); }
        public virtual int Count { get { return _k.Count; } }
        void ICollection.CopyTo(Array array, int index) { ((ICollection)_k).CopyTo(array, index); }
        object ICollection.SyncRoot { get { return this; } }
        bool ICollection.IsSynchronized { get { return false; } }
        public virtual IEnumerator GetEnumerator() { return _k.GetEnumerator(); }
        public virtual KeysCollection Keys { get { return new KeysCollection(this); } }
        public class KeysCollection : ICollection {
            NameObjectCollectionBase _b;
            internal KeysCollection(NameObjectCollectionBase b) { _b = b; }
            public virtual string Get(int index) { return _b._k[index]; }
            public string this[int index] { get { return _b._k[index]; } }
            public int Count { get { return _b._k.Count; } }
            public IEnumerator GetEnumerator() { return _b._k.GetEnumerator(); }
            void ICollection.CopyTo(Array array, int index) { ((ICollection)_b._k).CopyTo(array, index); }
            object ICollection.SyncRoot { get { return this; } }
            bool ICollection.IsSynchronized { get { return false; } }
        }
    }
    [Serializable] public class NameValueCollection : NameObjectCollectionBase {
        public NameValueCollection() { }
        public NameValueCollection(int capacity) { }
        public NameValueCollection(IEqualityComparer c) : base(c) { } public NameValueCollection(int capacity, IEqualityComparer equalityComparer) : base(equalityComparer) { } public NameValueCollection(int capacity, NameValueCollection col) { Add(col); } protected NameValueCollection(System.Runtime.Serialization.SerializationInfo info, System.Runtime.Serialization.StreamingContext context) : base(info, context) { }
        public NameValueCollection(NameValueCollection col) { Add(col); }
        public void Add(NameValueCollection c) { if (c == null) throw new ArgumentNullException("c"); for (int i = 0; i < c.Count; i++) { string[] v = c.GetValues(i); if (v == null) Add(c.GetKey(i), null); else foreach (string s in v) Add(c.GetKey(i), s); } }
        public virtual void Add(string name, string value) { List<string> l = (List<string>)BaseGet(name); if (l == null) BaseAdd(name, l = new List<string>()); if (value != null) l.Add(value); }
        public virtual void Clear() { BaseClear(); }
        static string Join(object l) { List<string> v = (List<string>)l; return v == null || v.Count == 0 ? null : string.Join(",", v); }
        static string[] All(object l) { List<string> v = (List<string>)l; return v == null || v.Count == 0 ? null : v.ToArray(); }
        public virtual string Get(string name) { return Join(BaseGet(name)); }
        public virtual string Get(int index) { return Join(BaseGet(index)); }
        public virtual string[] GetValues(string name) { return All(BaseGet(name)); }
        public virtual string[] GetValues(int index) { return All(BaseGet(index)); }
        public virtual void Set(string name, string value) { List<string> l = new List<string>(); if (value != null) l.Add(value); BaseSet(name, l); }
        public virtual void Remove(string name) { BaseRemove(name); }
        public string this[string name] { get { return Get(name); } set { Set(name, value); } }
        public string this[int index] { get { return Get(index); } }
        public virtual string GetKey(int index) { return BaseGetKey(index); }
        public virtual string[] AllKeys { get { return BaseGetAllKeys(); } }
        public bool HasKeys() { return BaseHasKeys(); }
    }
    public interface IOrderedDictionary : IDictionary { object this[int index] { get; set; } void Insert(int index, object key, object value); void RemoveAt(int index); }
    [Serializable] public class OrderedDictionary : IOrderedDictionary {
        ArrayList _k = new ArrayList(), _v = new ArrayList();
        public object this[int index] { get { return _v[index]; } set { _v[index] = value; } }
        public object this[object key] { get { int i = _k.IndexOf(key); return i < 0 ? null : _v[i]; } set { int i = _k.IndexOf(key); if (i < 0) { _k.Add(key); _v.Add(value); } else _v[i] = value; } }
        public void Insert(int index, object key, object value) { _k.Insert(index, key); _v.Insert(index, value); }
        public void RemoveAt(int index) { _k.RemoveAt(index); _v.RemoveAt(index); }
        public ICollection Keys { get { return _k; } }
        public ICollection Values { get { return _v; } }
        public bool Contains(object key) { return _k.Contains(key); }
        public void Add(object key, object value) { if (Contains(key)) throw new ArgumentException("Item has already been added. Key in dictionary: '" + key + "'  Key being added: '" + key + "'"); _k.Add(key); _v.Add(value); }
        public void Clear() { _k.Clear(); _v.Clear(); }
        public bool IsReadOnly { get { return false; } }
        bool IDictionary.IsFixedSize { get { return false; } }
        public int Count { get { return _k.Count; } }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { return this; } }
        public void Remove(object key) { int i = _k.IndexOf(key); if (i >= 0) RemoveAt(i); }
        public void CopyTo(Array array, int index) { for (int i = 0; i < Count; i++) array.SetValue(new DictionaryEntry(_k[i], _v[i]), index + i); }
        public IDictionaryEnumerator GetEnumerator() { return new Pairs(_k.ToArray(), _v.ToArray()); }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
    }
}
