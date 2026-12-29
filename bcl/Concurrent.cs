// 여러 스레드가 함께 쓰는 모음, 바뀌면 알리는 모음, 그 밖의 작은 모음들.
// 가짜 PC에서는 한 번에 한 스레드만 돌므로 잘게 나눈 자물쇠 없이 하나로 잠근다.
using System.Collections;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Collections.Specialized;
using System.ComponentModel;
using System.Runtime.Serialization;
using System.Threading;

namespace System.Collections.Concurrent {
    [Serializable] public class ConcurrentDictionary<TKey, TValue> : IDictionary<TKey, TValue>, IDictionary, IReadOnlyDictionary<TKey, TValue> {
        Dictionary<TKey, TValue> _d; IEqualityComparer<TKey> _c;
        public ConcurrentDictionary() : this((IEqualityComparer<TKey>)null, 0) { }
        ConcurrentDictionary(IEqualityComparer<TKey> c, int n) { _c = c ?? EqualityComparer<TKey>.Default; _d = new Dictionary<TKey, TValue>(_c); }
        public ConcurrentDictionary(IEqualityComparer<TKey> comparer) : this(Need(comparer, "comparer"), 0) { }
        public ConcurrentDictionary(int concurrencyLevel, int capacity) : this(null, 0) { Check(concurrencyLevel, capacity); }
        public ConcurrentDictionary(int concurrencyLevel, int capacity, IEqualityComparer<TKey> comparer) : this(Need(comparer, "comparer"), 0) { Check(concurrencyLevel, capacity); }
        public ConcurrentDictionary(IEnumerable<KeyValuePair<TKey, TValue>> collection) : this(null, 0) { Fill(collection); }
        public ConcurrentDictionary(IEnumerable<KeyValuePair<TKey, TValue>> collection, IEqualityComparer<TKey> comparer) : this(Need(comparer, "comparer"), 0) { Fill(collection); }
        public ConcurrentDictionary(int concurrencyLevel, IEnumerable<KeyValuePair<TKey, TValue>> collection, IEqualityComparer<TKey> comparer) : this(collection, comparer) { }
        static T Need<T>(T v, string n) where T : class { if (v == null) throw new ArgumentNullException(n); return v; }
        static void Check(int l, int c) { if (l < 1) throw new ArgumentOutOfRangeException("concurrencyLevel", "The concurrencyLevel argument must be positive."); if (c < 0) throw new ArgumentOutOfRangeException("capacity", "The capacity argument must be greater than or equal to zero."); }
        void Fill(IEnumerable<KeyValuePair<TKey, TValue>> c) { if (c == null) throw new ArgumentNullException("collection"); foreach (KeyValuePair<TKey, TValue> p in c) { if (p.Key == null) throw new ArgumentNullException("key"); if (!TryAdd(p.Key, p.Value)) throw new ArgumentException("The source argument contains duplicate keys."); } }
        static void K(TKey k) { if (k == null) throw new ArgumentNullException("key"); }
        public bool TryAdd(TKey key, TValue value) { K(key); lock (_c) { if (_d.ContainsKey(key)) return false; _d.Add(key, value); return true; } }
        public bool ContainsKey(TKey key) { K(key); lock (_c) return _d.ContainsKey(key); }
        public bool TryRemove(TKey key, out TValue value) { K(key); lock (_c) { if (!_d.TryGetValue(key, out value)) return false; return _d.Remove(key); } }
        public bool TryGetValue(TKey key, out TValue value) { K(key); lock (_c) return _d.TryGetValue(key, out value); }
        public bool TryUpdate(TKey key, TValue newValue, TValue comparisonValue) { K(key); lock (_c) { TValue v; if (!_d.TryGetValue(key, out v) || !EqualityComparer<TValue>.Default.Equals(v, comparisonValue)) return false; _d[key] = newValue; return true; } }
        public void Clear() { lock (_c) _d.Clear(); }
        public KeyValuePair<TKey, TValue>[] ToArray() { lock (_c) { KeyValuePair<TKey, TValue>[] a = new KeyValuePair<TKey, TValue>[_d.Count]; int i = 0; foreach (KeyValuePair<TKey, TValue> p in _d) a[i++] = p; return a; } }
        public IEnumerator<KeyValuePair<TKey, TValue>> GetEnumerator() { return ((IEnumerable<KeyValuePair<TKey, TValue>>)ToArray()).GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
        public TValue this[TKey key] { get { TValue v; if (!TryGetValue(key, out v)) throw new KeyNotFoundException(); return v; } set { K(key); lock (_c) _d[key] = value; } }
        public int Count { get { lock (_c) return _d.Count; } }
        public bool IsEmpty { get { return Count == 0; } }
        // 만드는 함수는 자물쇠 밖에서 부른다. 진짜도 그래서 두 번 불릴 수 있다
        public TValue GetOrAdd(TKey key, Func<TKey, TValue> valueFactory) { Need(valueFactory, "valueFactory"); TValue v; if (TryGetValue(key, out v)) return v; return GetOrAdd(key, valueFactory(key)); }
        public TValue GetOrAdd<TArg>(TKey key, Func<TKey, TArg, TValue> valueFactory, TArg factoryArgument) { Need(valueFactory, "valueFactory"); TValue v; if (TryGetValue(key, out v)) return v; return GetOrAdd(key, valueFactory(key, factoryArgument)); }
        public TValue GetOrAdd(TKey key, TValue value) { K(key); lock (_c) { TValue v; if (_d.TryGetValue(key, out v)) return v; _d.Add(key, value); return value; } }
        public TValue AddOrUpdate(TKey key, Func<TKey, TValue> addValueFactory, Func<TKey, TValue, TValue> updateValueFactory) { K(key); Need(addValueFactory, "addValueFactory"); Need(updateValueFactory, "updateValueFactory"); for (;;) { TValue v, n; if (TryGetValue(key, out v)) { n = updateValueFactory(key, v); if (TryUpdate(key, n, v)) return n; } else { n = addValueFactory(key); if (TryAdd(key, n)) return n; } } }
        public TValue AddOrUpdate(TKey key, TValue addValue, Func<TKey, TValue, TValue> updateValueFactory) { return AddOrUpdate(key, k => addValue, updateValueFactory); }
        public ICollection<TKey> Keys { get { lock (_c) return new ReadOnlyCollection<TKey>(new List<TKey>(_d.Keys)); } }
        public ICollection<TValue> Values { get { lock (_c) return new ReadOnlyCollection<TValue>(new List<TValue>(_d.Values)); } }
        IEnumerable<TKey> IReadOnlyDictionary<TKey, TValue>.Keys { get { return Keys; } }
        IEnumerable<TValue> IReadOnlyDictionary<TKey, TValue>.Values { get { return Values; } }
        void IDictionary<TKey, TValue>.Add(TKey key, TValue value) { if (!TryAdd(key, value)) throw new ArgumentException("The key already existed in the dictionary."); }
        bool IDictionary<TKey, TValue>.Remove(TKey key) { TValue v; return TryRemove(key, out v); }
        void ICollection<KeyValuePair<TKey, TValue>>.Add(KeyValuePair<TKey, TValue> p) { ((IDictionary<TKey, TValue>)this).Add(p.Key, p.Value); }
        bool ICollection<KeyValuePair<TKey, TValue>>.Contains(KeyValuePair<TKey, TValue> p) { TValue v; return TryGetValue(p.Key, out v) && EqualityComparer<TValue>.Default.Equals(v, p.Value); }
        bool ICollection<KeyValuePair<TKey, TValue>>.Remove(KeyValuePair<TKey, TValue> p) { lock (_c) return ((ICollection<KeyValuePair<TKey, TValue>>)this).Contains(p) && _d.Remove(p.Key); }
        void ICollection<KeyValuePair<TKey, TValue>>.CopyTo(KeyValuePair<TKey, TValue>[] array, int index) { ToArray().CopyTo(array, index); }
        bool ICollection<KeyValuePair<TKey, TValue>>.IsReadOnly { get { return false; } }
        void IDictionary.Add(object key, object value) { ((IDictionary<TKey, TValue>)this).Add((TKey)key, (TValue)value); }
        bool IDictionary.Contains(object key) { return key is TKey && ContainsKey((TKey)key); }
        IDictionaryEnumerator IDictionary.GetEnumerator() { lock (_c) return ((IDictionary)new Dictionary<TKey, TValue>(_d, _c)).GetEnumerator(); }
        bool IDictionary.IsFixedSize { get { return false; } }
        bool IDictionary.IsReadOnly { get { return false; } }
        ICollection IDictionary.Keys { get { return (ICollection)Keys; } }
        ICollection IDictionary.Values { get { return (ICollection)Values; } }
        void IDictionary.Remove(object key) { TValue v; if (key is TKey) TryRemove((TKey)key, out v); }
        object IDictionary.this[object key] { get { TValue v; return key is TKey && TryGetValue((TKey)key, out v) ? (object)v : null; } set { this[(TKey)key] = (TValue)value; } }
        void ICollection.CopyTo(Array array, int index) { ToArray().CopyTo(array, index); }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { throw new NotSupportedException("The SyncRoot property may not be used for the synchronization of concurrent collections."); } }
    }
    [Serializable] public class ConcurrentQueue<T> : IProducerConsumerCollection<T>, IReadOnlyCollection<T> {
        Queue<T> _q;
        public ConcurrentQueue() { _q = new Queue<T>(); }
        public ConcurrentQueue(IEnumerable<T> collection) { if (collection == null) throw new ArgumentNullException("collection"); _q = new Queue<T>(collection); }
        public void Enqueue(T item) { lock (_q) _q.Enqueue(item); }
        public bool TryDequeue(out T result) { lock (_q) { bool ok = _q.Count > 0; result = ok ? _q.Dequeue() : default(T); return ok; } }
        public bool TryPeek(out T result) { lock (_q) { bool ok = _q.Count > 0; result = ok ? _q.Peek() : default(T); return ok; } }
        public int Count { get { lock (_q) return _q.Count; } }
        public bool IsEmpty { get { return Count == 0; } }
        public T[] ToArray() { lock (_q) return _q.ToArray(); }
        public void CopyTo(T[] array, int index) { lock (_q) _q.CopyTo(array, index); }
        public IEnumerator<T> GetEnumerator() { return ((IEnumerable<T>)ToArray()).GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
        bool IProducerConsumerCollection<T>.TryAdd(T item) { Enqueue(item); return true; }
        bool IProducerConsumerCollection<T>.TryTake(out T item) { return TryDequeue(out item); }
        void ICollection.CopyTo(Array array, int index) { ToArray().CopyTo(array, index); }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { throw new NotSupportedException("The SyncRoot property may not be used for the synchronization of concurrent collections."); } }
    }
    [Serializable] public class ConcurrentStack<T> : IProducerConsumerCollection<T>, IReadOnlyCollection<T> {
        Stack<T> _s;
        public ConcurrentStack() { _s = new Stack<T>(); }
        public ConcurrentStack(IEnumerable<T> collection) { if (collection == null) throw new ArgumentNullException("collection"); _s = new Stack<T>(collection); }
        public void Push(T item) { lock (_s) _s.Push(item); }
        public void PushRange(T[] items) { PushRange(items, 0, items.Length); }
        public void PushRange(T[] items, int startIndex, int count) { lock (_s) for (int i = 0; i < count; i++) _s.Push(items[startIndex + i]); }
        public bool TryPop(out T result) { lock (_s) { bool ok = _s.Count > 0; result = ok ? _s.Pop() : default(T); return ok; } }
        public int TryPopRange(T[] items) { return TryPopRange(items, 0, items.Length); }
        public int TryPopRange(T[] items, int startIndex, int count) { lock (_s) { int i = 0; while (i < count && _s.Count > 0) items[startIndex + i++] = _s.Pop(); return i; } }
        public bool TryPeek(out T result) { lock (_s) { bool ok = _s.Count > 0; result = ok ? _s.Peek() : default(T); return ok; } }
        public void Clear() { lock (_s) _s.Clear(); }
        public int Count { get { lock (_s) return _s.Count; } }
        public bool IsEmpty { get { return Count == 0; } }
        public T[] ToArray() { lock (_s) return _s.ToArray(); }
        public void CopyTo(T[] array, int index) { ToArray().CopyTo(array, index); }
        public IEnumerator<T> GetEnumerator() { return ((IEnumerable<T>)ToArray()).GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
        bool IProducerConsumerCollection<T>.TryAdd(T item) { Push(item); return true; }
        bool IProducerConsumerCollection<T>.TryTake(out T item) { return TryPop(out item); }
        void ICollection.CopyTo(Array array, int index) { ToArray().CopyTo(array, index); }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { throw new NotSupportedException("The SyncRoot property may not be used for the synchronization of concurrent collections."); } }
    }
    // 같은 스레드가 넣은 것은 나중 것부터 나온다. 그 순서에 기대는 프로그램이 있어 그대로 따른다
    [Serializable] public class ConcurrentBag<T> : IProducerConsumerCollection<T>, IReadOnlyCollection<T> {
        List<T> _v = new List<T>();
        public ConcurrentBag() { }
        public ConcurrentBag(IEnumerable<T> collection) { if (collection == null) throw new ArgumentNullException("collection"); _v.AddRange(collection); }
        public void Add(T item) { lock (_v) _v.Add(item); }
        bool IProducerConsumerCollection<T>.TryAdd(T item) { Add(item); return true; }
        public bool TryTake(out T result) { lock (_v) { int n = _v.Count; result = n > 0 ? _v[n - 1] : default(T); if (n > 0) _v.RemoveAt(n - 1); return n > 0; } }
        public bool TryPeek(out T result) { lock (_v) { int n = _v.Count; result = n > 0 ? _v[n - 1] : default(T); return n > 0; } }
        public int Count { get { lock (_v) return _v.Count; } }
        public bool IsEmpty { get { return Count == 0; } }
        public T[] ToArray() { lock (_v) { T[] a = _v.ToArray(); Array.Reverse(a); return a; } }
        public void CopyTo(T[] array, int index) { ToArray().CopyTo(array, index); }
        public IEnumerator<T> GetEnumerator() { return ((IEnumerable<T>)ToArray()).GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
        void ICollection.CopyTo(Array array, int index) { ToArray().CopyTo(array, index); }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { throw new NotSupportedException("The SyncRoot property may not be used for the synchronization of concurrent collections."); } }
    }
    public class BlockingCollection<T> : IEnumerable<T>, ICollection, IDisposable, IReadOnlyCollection<T> {
        IProducerConsumerCollection<T> _c; int _max; bool _done, _gone; object _lock = new object();
        public BlockingCollection() : this(new ConcurrentQueue<T>()) { }
        public BlockingCollection(int boundedCapacity) : this(new ConcurrentQueue<T>(), boundedCapacity) { }
        public BlockingCollection(IProducerConsumerCollection<T> collection) { if (collection == null) throw new ArgumentNullException("collection"); _c = collection; _max = -1; }
        public BlockingCollection(IProducerConsumerCollection<T> collection, int boundedCapacity) : this(collection) { if (boundedCapacity < 1) throw new ArgumentOutOfRangeException("boundedCapacity", boundedCapacity, "The boundedCapacity argument must be positive."); _max = boundedCapacity; }
        public int BoundedCapacity { get { return _max; } }
        public bool IsAddingCompleted { get { return _done; } }
        public bool IsCompleted { get { return _done && _c.Count == 0; } }
        public int Count { get { return _c.Count; } }
        public void Add(T item) { TryAdd(item, -1, CancellationToken.None); }
        public void Add(T item, CancellationToken cancellationToken) { TryAdd(item, -1, cancellationToken); }
        public bool TryAdd(T item) { return TryAdd(item, 0, CancellationToken.None); }
        public bool TryAdd(T item, TimeSpan timeout) { return TryAdd(item, (int)timeout.TotalMilliseconds, CancellationToken.None); }
        public bool TryAdd(T item, int millisecondsTimeout) { return TryAdd(item, millisecondsTimeout, CancellationToken.None); }
        public bool TryAdd(T item, int millisecondsTimeout, CancellationToken cancellationToken) {
            if (_gone) throw new ObjectDisposedException("BlockingCollection");
            using (cancellationToken.Register(Wake)) lock (_lock) {
                int end = Environment.TickCount + millisecondsTimeout;
                for (;;) {
                    cancellationToken.ThrowIfCancellationRequested();
                    if (_done) throw new InvalidOperationException("The collection has been marked as complete with regards to additions.");
                    if (_max < 0 || _c.Count < _max) { if (!_c.TryAdd(item)) throw new InvalidOperationException("The underlying collection didn't accept the item."); Monitor.PulseAll(_lock); return true; }
                    int left = millisecondsTimeout < 0 ? -1 : end - Environment.TickCount; if (millisecondsTimeout >= 0 && left <= 0) return false;
                    Monitor.Wait(_lock, left);
                }
            }
        }
        void Wake() { lock (_lock) Monitor.PulseAll(_lock); }
        public T Take() { return Take(CancellationToken.None); }
        public T Take(CancellationToken cancellationToken) { T v; if (!TryTake(out v, -1, cancellationToken)) throw new InvalidOperationException("The collection argument is empty and has been marked as complete with regards to additions."); return v; }
        public bool TryTake(out T item) { return TryTake(out item, 0, CancellationToken.None); }
        public bool TryTake(out T item, TimeSpan timeout) { return TryTake(out item, (int)timeout.TotalMilliseconds, CancellationToken.None); }
        public bool TryTake(out T item, int millisecondsTimeout) { return TryTake(out item, millisecondsTimeout, CancellationToken.None); }
        public bool TryTake(out T item, int millisecondsTimeout, CancellationToken cancellationToken) {
            if (_gone) throw new ObjectDisposedException("BlockingCollection");
            using (cancellationToken.Register(Wake)) lock (_lock) {
                int end = Environment.TickCount + millisecondsTimeout;
                for (;;) {
                    cancellationToken.ThrowIfCancellationRequested();
                    if (_c.TryTake(out item)) { Monitor.PulseAll(_lock); return true; }
                    if (_done) return false;
                    int left = millisecondsTimeout < 0 ? -1 : end - Environment.TickCount; if (millisecondsTimeout >= 0 && left <= 0) return false;
                    Monitor.Wait(_lock, left);
                }
            }
        }
        public void CompleteAdding() { lock (_lock) { _done = true; Monitor.PulseAll(_lock); } }
        public IEnumerable<T> GetConsumingEnumerable() { return GetConsumingEnumerable(CancellationToken.None); }
        public IEnumerable<T> GetConsumingEnumerable(CancellationToken cancellationToken) { T v; while (TryTake(out v, -1, cancellationToken)) yield return v; }
        public T[] ToArray() { return _c.ToArray(); }
        public void CopyTo(T[] array, int index) { _c.CopyTo(array, index); }
        void ICollection.CopyTo(Array array, int index) { _c.ToArray().CopyTo(array, index); }
        bool ICollection.IsSynchronized { get { return false; } }
        object ICollection.SyncRoot { get { throw new NotSupportedException("The SyncRoot property may not be used for the synchronization of concurrent collections."); } }
        IEnumerator<T> IEnumerable<T>.GetEnumerator() { return _c.GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return _c.GetEnumerator(); }
        public void Dispose() { Dispose(true); }
        protected virtual void Dispose(bool disposing) { _gone = true; }
    }
}
namespace System.Collections.Specialized {
    public class NotifyCollectionChangedEventArgs : EventArgs {
        NotifyCollectionChangedAction _a; IList _new, _old; int _ni = -1, _oi = -1;
        public NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction action) { if (action != NotifyCollectionChangedAction.Reset) throw new ArgumentException("Wrong action for constructor.", "action"); _a = action; }
        public NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction action, object changedItem) : this(action, new object[] { changedItem }, -1) { }
        public NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction action, object changedItem, int index) : this(action, new object[] { changedItem }, index) { }
        public NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction action, IList changedItems) : this(action, changedItems, -1) { }
        public NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction action, IList changedItems, int startingIndex) { _a = action; if (action == NotifyCollectionChangedAction.Add) { _new = ArrayList.ReadOnly(changedItems); _ni = startingIndex; } else if (action == NotifyCollectionChangedAction.Remove) { _old = ArrayList.ReadOnly(changedItems); _oi = startingIndex; } }
        public NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction action, object newItem, object oldItem) : this(action, new object[] { newItem }, new object[] { oldItem }, -1) { }
        public NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction action, object newItem, object oldItem, int index) : this(action, new object[] { newItem }, new object[] { oldItem }, index) { }
        public NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction action, IList newItems, IList oldItems) : this(action, newItems, oldItems, -1) { }
        public NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction action, IList newItems, IList oldItems, int startingIndex) { if (action != NotifyCollectionChangedAction.Replace) throw new ArgumentException("Wrong action for constructor.", "action"); _a = action; _new = ArrayList.ReadOnly(newItems); _old = ArrayList.ReadOnly(oldItems); _ni = _oi = startingIndex; }
        public NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction action, object changedItem, int index, int oldIndex) : this(action, new object[] { changedItem }, index, oldIndex) { }
        public NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction action, IList changedItems, int index, int oldIndex) { _a = action; _new = _old = ArrayList.ReadOnly(changedItems); _ni = index; _oi = oldIndex; }
        public NotifyCollectionChangedAction Action { get { return _a; } }
        public IList NewItems { get { return _new; } }
        public IList OldItems { get { return _old; } }
        public int NewStartingIndex { get { return _ni; } }
        public int OldStartingIndex { get { return _oi; } }
    }
    public delegate void NotifyCollectionChangedEventHandler(object sender, NotifyCollectionChangedEventArgs e);
    public interface INotifyCollectionChanged { event NotifyCollectionChangedEventHandler CollectionChanged; }
    public class CollectionsUtil {
        public static Hashtable CreateCaseInsensitiveHashtable() { return new Hashtable(StringComparer.CurrentCultureIgnoreCase); }
        public static Hashtable CreateCaseInsensitiveHashtable(int capacity) { return new Hashtable(capacity, StringComparer.CurrentCultureIgnoreCase); }
        public static Hashtable CreateCaseInsensitiveHashtable(IDictionary d) { return new Hashtable(d, StringComparer.CurrentCultureIgnoreCase); }
        public static SortedList CreateCaseInsensitiveSortedList() { return new SortedList(CaseInsensitiveComparer.Default); }
    }
    // 적으면 줄로, 많아지면 해시로. 차례가 겉으로 드러나므로 진짜와 같은 9에서 바꾼다
    [Serializable] public class HybridDictionary : IDictionary {
        ListDictionary _l; Hashtable _h; bool _fold;
        public HybridDictionary() { }
        public HybridDictionary(int initialSize) : this(initialSize, false) { }
        public HybridDictionary(bool caseInsensitive) { _fold = caseInsensitive; }
        public HybridDictionary(int initialSize, bool caseInsensitive) { _fold = caseInsensitive; if (initialSize >= 6) _h = Hash(); }
        Hashtable Hash() { return _fold ? new Hashtable(StringComparer.OrdinalIgnoreCase) : new Hashtable(); }
        ListDictionary L { get { return _l ?? (_l = _fold ? new ListDictionary(StringComparer.OrdinalIgnoreCase) : new ListDictionary()); } }
        IDictionary D { get { return _h != null ? (IDictionary)_h : L; } }
        void Grow() { if (_h != null || L.Count + 1 < 9) return; _h = Hash(); foreach (DictionaryEntry e in _l) _h.Add(e.Key, e.Value); _l = null; }
        public object this[object key] { get { return D[key]; } set { if (!D.Contains(key)) Grow(); D[key] = value; } }
        public ICollection Keys { get { return D.Keys; } }
        public ICollection Values { get { return D.Values; } }
        public int Count { get { return D.Count; } }
        public bool IsReadOnly { get { return false; } }
        public bool IsFixedSize { get { return false; } }
        public bool IsSynchronized { get { return false; } }
        public object SyncRoot { get { return this; } }
        public void Add(object key, object value) { Grow(); D.Add(key, value); }
        public void Clear() { _h = null; _l = null; }
        public bool Contains(object key) { return D.Contains(key); }
        public void Remove(object key) { D.Remove(key); }
        public void CopyTo(Array array, int index) { D.CopyTo(array, index); }
        public IDictionaryEnumerator GetEnumerator() { return D.GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return D.GetEnumerator(); }
    }
    public struct BitVector32 {
        uint _v;
        public BitVector32(int data) { _v = (uint)data; }
        public BitVector32(BitVector32 value) { _v = value._v; }
        public struct Section {
            internal short _mask, _offset;
            internal Section(short m, short o) { _mask = m; _offset = o; }
            public short Mask { get { return _mask; } }
            public short Offset { get { return _offset; } }
            public bool Equals(Section obj) { return obj._mask == _mask && obj._offset == _offset; }
            public override bool Equals(object o) { return o is Section && Equals((Section)o); }
            public override int GetHashCode() { return _mask ^ _offset; }
            public static bool operator ==(Section a, Section b) { return a.Equals(b); }
            public static bool operator !=(Section a, Section b) { return !a.Equals(b); }
            public override string ToString() { return "Section{0x" + _mask.ToString("x") + ", 0x" + _offset.ToString("x") + "}"; }
        }
        public bool this[int bit] { get { return (_v & bit) == (uint)bit; } set { if (value) _v |= (uint)bit; else _v &= ~(uint)bit; } }
        public int this[Section section] { get { return (int)((_v & (uint)(section._mask << section._offset)) >> section._offset); } set { uint m = (uint)(0xffff & section._mask) << section._offset; _v = _v & ~m | (uint)(value << section._offset) & m; } }
        public int Data { get { return (int)_v; } }
        public static int CreateMask() { return 1; }
        public static int CreateMask(int previous) { if (previous == 0) return 1; if (previous == int.MinValue) throw new InvalidOperationException("Bit vector is full."); return previous << 1; }
        public static Section CreateSection(short maxValue) { return Next(maxValue, 0, 0); }
        public static Section CreateSection(short maxValue, Section previous) { return Next(maxValue, previous._mask, previous._offset); }
        static int Bits(short m) { int n = 0; while (m != 0) { n++; m >>= 1; } return n; }
        static Section Next(short max, short prior, short at) { if (max < 1) throw new ArgumentException("maxValue"); short o = (short)(at + Bits(prior)); if (o >= 32) throw new InvalidOperationException("Bit vector is full."); return new Section((short)((1 << Bits(max)) - 1), o); }
        public override bool Equals(object o) { return o is BitVector32 && ((BitVector32)o)._v == _v; }
        public override int GetHashCode() { return (int)_v; }
        public override string ToString() { char[] c = new char[32]; for (int i = 0; i < 32; i++) c[i] = (_v >> 31 - i & 1) != 0 ? '1' : '0'; return "BitVector32{" + new string(c) + "}"; }
    }
}
namespace System.Collections.ObjectModel {
    [Serializable] public class ReadOnlyObservableCollection<T> : ReadOnlyCollection<T>, INotifyCollectionChanged, INotifyPropertyChanged {
        public ReadOnlyObservableCollection(ObservableCollection<T> list) : base(list) { ((INotifyCollectionChanged)list).CollectionChanged += (s, e) => OnCollectionChanged(e); ((INotifyPropertyChanged)list).PropertyChanged += (s, e) => OnPropertyChanged(e); }
        protected virtual event NotifyCollectionChangedEventHandler CollectionChanged; protected virtual event PropertyChangedEventHandler PropertyChanged;
        event NotifyCollectionChangedEventHandler INotifyCollectionChanged.CollectionChanged { add { CollectionChanged += value; } remove { CollectionChanged -= value; } } event PropertyChangedEventHandler INotifyPropertyChanged.PropertyChanged { add { PropertyChanged += value; } remove { PropertyChanged -= value; } }
        protected virtual void OnCollectionChanged(NotifyCollectionChangedEventArgs args) { if (CollectionChanged != null) CollectionChanged(this, args); } protected virtual void OnPropertyChanged(PropertyChangedEventArgs args) { if (PropertyChanged != null) PropertyChanged(this, args); }
    }
    [Serializable] public class ObservableCollection<T> : Collection<T>, INotifyCollectionChanged, INotifyPropertyChanged {
        int _busy;
        public ObservableCollection() { }
        public ObservableCollection(List<T> list) : base(list != null ? new List<T>(list) : new List<T>()) { }
        public ObservableCollection(IEnumerable<T> collection) { if (collection == null) throw new ArgumentNullException("collection"); foreach (T x in collection) Items.Add(x); }
        public virtual event NotifyCollectionChangedEventHandler CollectionChanged;
        protected virtual event PropertyChangedEventHandler PropertyChanged;
        event PropertyChangedEventHandler INotifyPropertyChanged.PropertyChanged { add { PropertyChanged += value; } remove { PropertyChanged -= value; } }
        sealed class Hold : IDisposable { internal ObservableCollection<T> _o; public void Dispose() { _o._busy--; } }
        protected IDisposable BlockReentrancy() { _busy++; Hold h = new Hold(); h._o = this; return h; }
        protected void CheckReentrancy() { if (_busy > 0 && CollectionChanged != null && CollectionChanged.GetInvocationList().Length > 1) throw new InvalidOperationException("Cannot change ObservableCollection during a CollectionChanged event."); }
        protected virtual void OnPropertyChanged(PropertyChangedEventArgs e) { if (PropertyChanged != null) PropertyChanged(this, e); }
        protected virtual void OnCollectionChanged(NotifyCollectionChangedEventArgs e) { if (CollectionChanged != null) using (BlockReentrancy()) CollectionChanged(this, e); }
        void Say(bool count, NotifyCollectionChangedEventArgs e) { if (count) OnPropertyChanged(new PropertyChangedEventArgs("Count")); OnPropertyChanged(new PropertyChangedEventArgs("Item[]")); OnCollectionChanged(e); }
        public void Move(int oldIndex, int newIndex) { MoveItem(oldIndex, newIndex); }
        protected virtual void MoveItem(int oldIndex, int newIndex) { CheckReentrancy(); T x = this[oldIndex]; base.RemoveItem(oldIndex); base.InsertItem(newIndex, x); Say(false, new NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction.Move, x, newIndex, oldIndex)); }
        protected override void ClearItems() { CheckReentrancy(); base.ClearItems(); Say(true, new NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction.Reset)); }
        protected override void RemoveItem(int index) { CheckReentrancy(); T x = this[index]; base.RemoveItem(index); Say(true, new NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction.Remove, x, index)); }
        protected override void InsertItem(int index, T item) { CheckReentrancy(); base.InsertItem(index, item); Say(true, new NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction.Add, item, index)); }
        protected override void SetItem(int index, T item) { CheckReentrancy(); T x = this[index]; base.SetItem(index, item); Say(false, new NotifyCollectionChangedEventArgs(NotifyCollectionChangedAction.Replace, item, x, index)); }
    }
}
namespace System.Collections.Concurrent {
    public abstract class Partitioner<TSource> { public abstract IList<IEnumerator<TSource>> GetPartitions(int partitionCount); public virtual bool SupportsDynamicPartitions { get { return false; } } public virtual IEnumerable<TSource> GetDynamicPartitions() { throw new NotSupportedException("Dynamic partitions are not supported by this partitioner."); } }
    public abstract class OrderablePartitioner<TSource> : Partitioner<TSource> {
        protected OrderablePartitioner(bool keysOrderedInEachPartition, bool keysOrderedAcrossPartitions, bool keysNormalized) { KeysOrderedInEachPartition = keysOrderedInEachPartition; KeysOrderedAcrossPartitions = keysOrderedAcrossPartitions; KeysNormalized = keysNormalized; }
        public bool KeysOrderedInEachPartition { get; private set; } public bool KeysOrderedAcrossPartitions { get; private set; } public bool KeysNormalized { get; private set; }
        public abstract IList<IEnumerator<KeyValuePair<long, TSource>>> GetOrderablePartitions(int partitionCount);
        public virtual IEnumerable<KeyValuePair<long, TSource>> GetOrderableDynamicPartitions() { throw new NotSupportedException("Dynamic partitions are not supported by this partitioner."); }
        static IEnumerator<TSource> Bare(IEnumerator<KeyValuePair<long, TSource>> e) { using (e) while (e.MoveNext()) yield return e.Current.Value; }
        static IEnumerable<TSource> Bare(IEnumerable<KeyValuePair<long, TSource>> e) { foreach (KeyValuePair<long, TSource> p in e) yield return p.Value; }
        public override IList<IEnumerator<TSource>> GetPartitions(int partitionCount) { List<IEnumerator<TSource>> l = new List<IEnumerator<TSource>>(); foreach (IEnumerator<KeyValuePair<long, TSource>> e in GetOrderablePartitions(partitionCount)) l.Add(Bare(e)); return l; }
        public override IEnumerable<TSource> GetDynamicPartitions() { return Bare(GetOrderableDynamicPartitions()); }
    }
    public static class Partitioner {
        // 하나의 줄에서 여럿이 하나씩 받아 간다
        sealed class Shared<T> : OrderablePartitioner<T> {
            IEnumerable<T> _s; internal Shared(IEnumerable<T> s) : base(true, false, true) { _s = s; }
            public override bool SupportsDynamicPartitions { get { return true; } }
            sealed class Line : IEnumerable<KeyValuePair<long, T>> { IEnumerator<T> _e; long _n; internal Line(IEnumerator<T> e) { _e = e; } public IEnumerator<KeyValuePair<long, T>> GetEnumerator() { for (;;) { KeyValuePair<long, T> p; lock (this) { if (!_e.MoveNext()) yield break; p = new KeyValuePair<long, T>(_n++, _e.Current); } yield return p; } } IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); } }
            public override IEnumerable<KeyValuePair<long, T>> GetOrderableDynamicPartitions() { return new Line(_s.GetEnumerator()); }
            public override IList<IEnumerator<KeyValuePair<long, T>>> GetOrderablePartitions(int partitionCount) { if (partitionCount <= 0) throw new ArgumentOutOfRangeException("partitionCount"); IEnumerable<KeyValuePair<long, T>> l = GetOrderableDynamicPartitions(); IEnumerator<KeyValuePair<long, T>>[] r = new IEnumerator<KeyValuePair<long, T>>[partitionCount]; for (int i = 0; i < r.Length; i++) r[i] = l.GetEnumerator(); return r; }
        }
        static int Step(long n) { long r = n / (Environment.ProcessorCount * 3); return r == 0 ? 1 : (int)Math.Min(r, int.MaxValue); }
        public static OrderablePartitioner<TSource> Create<TSource>(IList<TSource> list, bool loadBalance) { if (list == null) throw new ArgumentNullException("list"); return new Shared<TSource>(list); }
        public static OrderablePartitioner<TSource> Create<TSource>(TSource[] array, bool loadBalance) { if (array == null) throw new ArgumentNullException("array"); return new Shared<TSource>(array); }
        public static OrderablePartitioner<TSource> Create<TSource>(IEnumerable<TSource> source) { if (source == null) throw new ArgumentNullException("source"); return new Shared<TSource>(source); }
        public static OrderablePartitioner<TSource> Create<TSource>(IEnumerable<TSource> source, EnumerablePartitionerOptions partitionerOptions) { return Create(source); }
        static IEnumerable<Tuple<int, int>> Cut(int a, int b, int n) { for (int i = a; i < b; i = b - i > n ? i + n : b) yield return new Tuple<int, int>(i, b - i > n ? i + n : b); }
        static IEnumerable<Tuple<long, long>> Cut(long a, long b, long n) { for (long i = a; i < b; i = b - i > n ? i + n : b) yield return new Tuple<long, long>(i, b - i > n ? i + n : b); }
        public static OrderablePartitioner<Tuple<int, int>> Create(int fromInclusive, int toExclusive) { return Create(fromInclusive, toExclusive, Step((long)toExclusive - fromInclusive)); }
        public static OrderablePartitioner<Tuple<int, int>> Create(int fromInclusive, int toExclusive, int rangeSize) { if (toExclusive <= fromInclusive) throw new ArgumentOutOfRangeException("toExclusive"); if (rangeSize <= 0) throw new ArgumentOutOfRangeException("rangeSize"); return new Shared<Tuple<int, int>>(Cut(fromInclusive, toExclusive, rangeSize)); }
        public static OrderablePartitioner<Tuple<long, long>> Create(long fromInclusive, long toExclusive) { return Create(fromInclusive, toExclusive, (long)Step(toExclusive - fromInclusive)); }
        public static OrderablePartitioner<Tuple<long, long>> Create(long fromInclusive, long toExclusive, long rangeSize) { if (toExclusive <= fromInclusive) throw new ArgumentOutOfRangeException("toExclusive"); if (rangeSize <= 0) throw new ArgumentOutOfRangeException("rangeSize"); return new Shared<Tuple<long, long>>(Cut(fromInclusive, toExclusive, rangeSize)); }
    }
}
