// 배열. 한 줄 배열이 IList<T>로 쓰일 때의 메서드는 ArrayOf<T>에 있고, 본체(types.rs)가 거기로 이어 준다.
using System.Collections;
using System.Collections.Generic;
using System.Runtime.CompilerServices;

namespace System {
    [Serializable] public abstract unsafe class Array : ICloneable, IList, IStructuralComparable, IStructuralEquatable {
        static int[] Small(long[] v) { if (v == null) throw new ArgumentNullException("indices"); int[] r = new int[v.Length]; for (int i = 0; i < r.Length; i++) { if (v[i] != (int)v[i]) throw new ArgumentOutOfRangeException("index", "Arrays larger than 2GB are not supported."); r[i] = (int)v[i]; } return r; }
        public static Array CreateInstance(Type elementType, params long[] lengths) { return CreateInstance(elementType, Small(lengths)); }
        public object GetValue(long index1, long index2) { return GetValue((int)index1, (int)index2); }
        public object GetValue(long index1, long index2, long index3) { return GetValue((int)index1, (int)index2, (int)index3); }
        public object GetValue(params long[] indices) { return GetValue(Small(indices)); }
        public void SetValue(object value, long index) { SetValue(value, (int)index); }
        public void SetValue(object value, long index1, long index2) { SetValue(value, (int)index1, (int)index2); }
        public void SetValue(object value, long index1, long index2, long index3) { SetValue(value, (int)index1, (int)index2, (int)index3); }
        public void SetValue(object value, params long[] indices) { SetValue(value, Small(indices)); }
        public static int LastIndexOf(Array array, object value, int startIndex) { return LastIndexOf(array, value, startIndex, startIndex + 1); }
        public static int LastIndexOf(Array array, object value, int startIndex, int count) {
            if (array == null) throw new ArgumentNullException("array");
            if (array.Length == 0) return -1;
            if (startIndex < 0 || startIndex >= array.Length) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (count < 0 || count > startIndex + 1) throw new ArgumentOutOfRangeException("count", "Count must be positive and count must refer to a location within the string/array/collection.");
            for (int i = startIndex; i > startIndex - count; i--) if (object.Equals(array.GetValue(i), value)) return i;
            return -1;
        }
        public static void Sort(Array keys, Array items, int index, int length) { Sort(keys, items, index, length, null); }
        public static int FindLastIndex<T>(T[] array, int startIndex, Predicate<T> match) { return FindLastIndex(array, startIndex, startIndex + 1, match); }
        public static int FindLastIndex<T>(T[] array, int startIndex, int count, Predicate<T> match) {
            if (array == null) throw new ArgumentNullException("array");
            if (match == null) throw new ArgumentNullException("match");
            if (array.Length == 0 ? startIndex != -1 : (uint)startIndex >= (uint)array.Length) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (count < 0 || startIndex - count + 1 < 0) throw new ArgumentOutOfRangeException("count", "Count must be positive and count must refer to a location within the string/array/collection.");
            for (int i = startIndex; i > startIndex - count; i--) if (match(array[i])) return i;
            return -1;
        }

        // 본체가 아는 칸(ldlen)
        int _length;
        // 0이면 됨, 1은 담을 수 없는 물건, 2는 형이 맞지 않는 배열
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Move(Array from, int i, Array to, int j, int n);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Zero(Array a, int i, int n);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern Array Make(int type, int rank, int* sizes, int* lows);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern object Get(Array a, int i);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern bool Put(Array a, int i, object v);
        // d차원의 크기와 시작. d가 -1이면 차원 수
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Size(Array a, int d);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Low(Array a, int d);

        public int Length { get { return _length; } }
        public long LongLength { get { return _length; } }
        public int Rank { get { return Size(this, -1); } }
        void Dim(int d) { if ((uint)d >= (uint)Rank) throw new IndexOutOfRangeException("Array does not have that many dimensions."); }
        public int GetLength(int dimension) { Dim(dimension); return Size(this, dimension); }
        public long GetLongLength(int dimension) { return GetLength(dimension); }
        public int GetLowerBound(int dimension) { Dim(dimension); return Low(this, dimension); }
        public int GetUpperBound(int dimension) { Dim(dimension); return Low(this, dimension) + Size(this, dimension) - 1; }
        public bool IsFixedSize { get { return true; } }
        public bool IsReadOnly { get { return false; } }
        public bool IsSynchronized { get { return false; } }
        public object SyncRoot { get { return this; } }
        int ICollection.Count { get { return _length; } }
        object IList.this[int index] { get { return GetValue(index); } set { SetValue(value, index); } }
        int IList.Add(object value) { throw new NotSupportedException("Collection was of a fixed size."); }
        bool IList.Contains(object value) { return IndexOf(this, value) >= 0; }
        void IList.Clear() { Clear(this, 0, _length); }
        int IList.IndexOf(object value) { return IndexOf(this, value); }
        void IList.Insert(int index, object value) { throw new NotSupportedException("Collection was of a fixed size."); }
        void IList.Remove(object value) { throw new NotSupportedException("Collection was of a fixed size."); }
        void IList.RemoveAt(int index) { throw new NotSupportedException("Collection was of a fixed size."); }
        public object Clone() { return MemberwiseClone(); }
        public void CopyTo(Array array, int index) { if (array != null && array.Rank != 1) throw new ArgumentException("Only single dimensional arrays are supported for the requested action."); Copy(this, 0, array, index, _length); }
        public void CopyTo(Array array, long index) { CopyTo(array, (int)index); }
        public IEnumerator GetEnumerator() { return new Walk(this); }
        [Serializable] sealed class Walk : IEnumerator, ICloneable {
            Array _a; int _i = -1;
            public Walk(Array a) { _a = a; }
            public bool MoveNext() { if (_i < _a._length) _i++; return _i < _a._length; }
            public object Current { get { if (_i < 0) throw new InvalidOperationException("Enumeration has not started. Call MoveNext."); if (_i >= _a._length) throw new InvalidOperationException("Enumeration already finished."); return Get(_a, _i); } }
            public void Reset() { _i = -1; }
            public object Clone() { return MemberwiseClone(); }
        }

        int Flat(params int[] at) {
            if (at == null) throw new ArgumentNullException("indices");
            int rank = Rank, r = 0;
            if (at.Length != rank) throw new ArgumentException(rank == 1 ? "Array was not a one-dimensional array." : rank == 2 ? "Array was not a two-dimensional array." : rank == 3 ? "Array was not a three-dimensional array." : "Indices length does not match the array rank.");
            for (int d = 0; d < rank; d++) {
                int i = at[d] - Low(this, d), n = Size(this, d);
                if ((uint)i >= (uint)n) throw new IndexOutOfRangeException();
                r = r * n + i;
            }
            return r;
        }
        public object GetValue(int index) { return Get(this, Flat(index)); }
        public object GetValue(long index) { return Get(this, Flat((int)index)); }
        public object GetValue(int index1, int index2) { return Get(this, Flat(index1, index2)); }
        public object GetValue(int index1, int index2, int index3) { return Get(this, Flat(index1, index2, index3)); }
        public object GetValue(params int[] indices) { return Get(this, Flat(indices)); }
        void Set(object v, int i) { if (!Put(this, i, v)) throw new InvalidCastException(v == null || v is ValueType ? "Cannot widen from source type to target type either because the source type is a not a primitive type or the conversion cannot be accomplished." : "Object cannot be stored in an array of this type."); }
        public void SetValue(object value, int index) { Set(value, Flat(index)); }
        public void SetValue(object value, int index1, int index2) { Set(value, Flat(index1, index2)); }
        public void SetValue(object value, int index1, int index2, int index3) { Set(value, Flat(index1, index2, index3)); }
        public void SetValue(object value, params int[] indices) { Set(value, Flat(indices)); }
        public static Array CreateInstance(Type elementType, int length) { return CreateInstance(elementType, new int[] { length }); }
        public static Array CreateInstance(Type elementType, int length1, int length2) { return CreateInstance(elementType, new int[] { length1, length2 }); }
        public static Array CreateInstance(Type elementType, int length1, int length2, int length3) { return CreateInstance(elementType, new int[] { length1, length2, length3 }); }
        public static Array CreateInstance(Type elementType, params int[] lengths) {
            if (elementType == null) throw new ArgumentNullException("elementType");
            if (lengths == null) throw new ArgumentNullException("lengths");
            foreach (int n in lengths) if (n < 0) throw new ArgumentOutOfRangeException("length", "Non-negative number required.");
            fixed (int* p = lengths) return Make(elementType._id, lengths.Length, p, null);
        }
        public static Array CreateInstance(Type elementType, int[] lengths, int[] lowerBounds) {
            if (elementType == null) throw new ArgumentNullException("elementType");
            bool zero = true;
            foreach (int i in lowerBounds) if (i != 0) zero = false;
            if (zero) return CreateInstance(elementType, lengths);
            fixed (int* p = lengths) fixed (int* q = lowerBounds) return Make(elementType._id, lengths.Length, p, q);
        }

        public static void Copy(Array sourceArray, Array destinationArray, int length) {
            if (sourceArray == null) throw new ArgumentNullException("sourceArray");
            if (destinationArray == null) throw new ArgumentNullException("destinationArray");
            Copy(sourceArray, Low(sourceArray, 0), destinationArray, Low(destinationArray, 0), length);
        }
        public static void Copy(Array sourceArray, int sourceIndex, Array destinationArray, int destinationIndex, int length) {
            if (sourceArray == null) throw new ArgumentNullException("sourceArray");
            if (destinationArray == null) throw new ArgumentNullException("destinationArray");
            if (length < 0) throw new ArgumentOutOfRangeException("length", "Non-negative number required.");
            if (sourceArray.Rank != destinationArray.Rank) throw new RankException("The specified arrays must have the same number of dimensions.");
            sourceIndex -= Low(sourceArray, 0);
            destinationIndex -= Low(destinationArray, 0);
            if (sourceIndex < 0) throw new ArgumentOutOfRangeException("sourceIndex", "Number was less than the array's lower bound in the first dimension.");
            if (destinationIndex < 0) throw new ArgumentOutOfRangeException("destinationIndex", "Number was less than the array's lower bound in the first dimension.");
            if (sourceIndex > sourceArray._length - length) throw new ArgumentException("Source array was not long enough. Check srcIndex and length, and the array's lower bounds.");
            if (destinationIndex > destinationArray._length - length) throw new ArgumentException("Destination array was not long enough. Check destIndex and length, and the array's lower bounds.");
            int e = Move(sourceArray, sourceIndex, destinationArray, destinationIndex, length);
            if (e == 1) throw new InvalidCastException("At least one element in the source array could not be cast down to the destination array type.");
            if (e == 2) throw new ArrayTypeMismatchException("Source array type cannot be assigned to destination array type.");
        }
        public static void Copy(Array sourceArray, long sourceIndex, Array destinationArray, long destinationIndex, long length) { Copy(sourceArray, (int)sourceIndex, destinationArray, (int)destinationIndex, (int)length); }
        public static void Copy(Array sourceArray, Array destinationArray, long length) { Copy(sourceArray, destinationArray, (int)length); }
        public static void ConstrainedCopy(Array sourceArray, int sourceIndex, Array destinationArray, int destinationIndex, int length) { Copy(sourceArray, sourceIndex, destinationArray, destinationIndex, length); }
        public static void Clear(Array array, int index, int length) {
            if (array == null) throw new ArgumentNullException("array");
            index -= Low(array, 0);
            if (index < 0 || length < 0 || index > array._length - length) throw new IndexOutOfRangeException();
            Zero(array, index, length);
        }
        public static void Resize<T>(ref T[] array, int newSize) {
            if (newSize < 0) throw new ArgumentOutOfRangeException("newSize", "Non-negative number required.");
            if (array == null) { array = new T[newSize]; return; }
            if (array.Length == newSize) return;
            T[] r = new T[newSize];
            Move(array, 0, r, 0, Math.Min(newSize, array.Length));
            array = r;
        }
        static class None<T> { internal static readonly T[] Value = new T[0]; }
        public static T[] Empty<T>() { return None<T>.Value; }

        // ---- 찾기 ----

        static void Range(Array a, int i, int n) {
            if (a == null) throw new ArgumentNullException("array");
            if (i < 0 || i > a._length) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (n < 0 || n > a._length - i) throw new ArgumentOutOfRangeException("count", "Count must be positive and count must refer to a location within the string/array/collection.");
        }
        public static int IndexOf<T>(T[] array, T value) { if (array == null) throw new ArgumentNullException("array"); return IndexOf(array, value, 0, array.Length); }
        public static int IndexOf<T>(T[] array, T value, int startIndex) { if (array == null) throw new ArgumentNullException("array"); return IndexOf(array, value, startIndex, array.Length - startIndex); }
        public static int IndexOf<T>(T[] array, T value, int startIndex, int count) {
            Range(array, startIndex, count);
            EqualityComparer<T> c = EqualityComparer<T>.Default;
            for (int i = startIndex; i < startIndex + count; i++) if (c.Equals(array[i], value)) return i;
            return -1;
        }
        public static int IndexOf(Array array, object value) { if (array == null) throw new ArgumentNullException("array"); return IndexOf(array, value, Low(array, 0), array._length); }
        public static int IndexOf(Array array, object value, int startIndex) { if (array == null) throw new ArgumentNullException("array"); return IndexOf(array, value, startIndex, array._length - startIndex + Low(array, 0)); }
        public static int IndexOf(Array array, object value, int startIndex, int count) {
            int low = array == null ? 0 : Low(array, 0);
            Range(array, startIndex - low, count);
            for (int i = startIndex - low; i < startIndex - low + count; i++) if (object.Equals(Get(array, i), value)) return i + low;
            return low - 1;
        }
        public static int LastIndexOf<T>(T[] array, T value) { if (array == null) throw new ArgumentNullException("array"); return LastIndexOf(array, value, array.Length - 1, array.Length); }
        public static int LastIndexOf<T>(T[] array, T value, int startIndex) { return LastIndexOf(array, value, startIndex, array.Length == 0 ? 0 : startIndex + 1); }
        public static int LastIndexOf<T>(T[] array, T value, int startIndex, int count) {
            if (array == null) throw new ArgumentNullException("array");
            if (array.Length == 0) return -1;
            if ((uint)startIndex >= (uint)array.Length) throw new ArgumentOutOfRangeException("startIndex", "Index was out of range. Must be non-negative and less than the size of the collection.");
            if (count < 0 || startIndex - count + 1 < 0) throw new ArgumentOutOfRangeException("count", "Count must be positive and count must refer to a location within the string/array/collection.");
            EqualityComparer<T> c = EqualityComparer<T>.Default;
            for (int i = startIndex; i > startIndex - count; i--) if (c.Equals(array[i], value)) return i;
            return -1;
        }
        public static int LastIndexOf(Array array, object value) { if (array == null) throw new ArgumentNullException("array"); for (int i = array._length - 1; i >= 0; i--) if (object.Equals(Get(array, i), value)) return i; return -1; }
        public static int BinarySearch<T>(T[] array, T value) { return BinarySearch(array, 0, array == null ? 0 : array.Length, value, null); }
        public static int BinarySearch<T>(T[] array, T value, IComparer<T> comparer) { return BinarySearch(array, 0, array == null ? 0 : array.Length, value, comparer); }
        public static int BinarySearch<T>(T[] array, int index, int length, T value) { return BinarySearch(array, index, length, value, null); }
        public static int BinarySearch<T>(T[] array, int index, int length, T value, IComparer<T> comparer) {
            if (array == null) throw new ArgumentNullException("array");
            if (index < 0 || length < 0) throw new ArgumentOutOfRangeException(index < 0 ? "index" : "length", "Non-negative number required.");
            if (array.Length - index < length) throw new ArgumentException("Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection.");
            if (comparer == null) comparer = Comparer<T>.Default;
            int a = index, b = index + length - 1;
            while (a <= b) {
                int m = a + (b - a >> 1), c;
                try { c = comparer.Compare(array[m], value); }
                catch (Exception e) { throw new InvalidOperationException("Failed to compare two elements in the array.", e); }
                if (c == 0) return m;
                if (c < 0) a = m + 1; else b = m - 1;
            }
            return ~a;
        }
        public static int BinarySearch(Array array, object value) { return BinarySearch(array, value, null); }
        public static int BinarySearch(Array array, object value, IComparer comparer) { if (array == null) throw new ArgumentNullException("array"); return BinarySearch(array, 0, array._length, value, comparer); }
        public static int BinarySearch(Array array, int index, int length, object value) { return BinarySearch(array, index, length, value, null); }
        public static int BinarySearch(Array array, int index, int length, object value, IComparer comparer) {
            if (array == null) throw new ArgumentNullException("array");
            if (comparer == null) comparer = Comparer.Default;
            int a = index, b = index + length - 1;
            while (a <= b) {
                int m = a + (b - a >> 1), c;
                try { c = comparer.Compare(Get(array, m), value); }
                catch (Exception e) { throw new InvalidOperationException("Failed to compare two elements in the array.", e); }
                if (c == 0) return m;
                if (c < 0) a = m + 1; else b = m - 1;
            }
            return ~a;
        }
        static void Need(object a, object f, string name) { if (a == null) throw new ArgumentNullException("array"); if (f == null) throw new ArgumentNullException(name); }
        public static bool Exists<T>(T[] array, Predicate<T> match) { return FindIndex(array, match) >= 0; }
        public static T Find<T>(T[] array, Predicate<T> match) { int i = FindIndex(array, match); return i < 0 ? default(T) : array[i]; }
        public static T[] FindAll<T>(T[] array, Predicate<T> match) { Need(array, match, "match"); List<T> r = new List<T>(); foreach (T v in array) if (match(v)) r.Add(v); return r.ToArray(); }
        public static int FindIndex<T>(T[] array, Predicate<T> match) { Need(array, match, "match"); return FindIndex(array, 0, array.Length, match); }
        public static int FindIndex<T>(T[] array, int startIndex, Predicate<T> match) { Need(array, match, "match"); return FindIndex(array, startIndex, array.Length - startIndex, match); }
        public static int FindIndex<T>(T[] array, int startIndex, int count, Predicate<T> match) { Need(array, match, "match"); Range(array, startIndex, count); for (int i = startIndex; i < startIndex + count; i++) if (match(array[i])) return i; return -1; }
        public static T FindLast<T>(T[] array, Predicate<T> match) { int i = FindLastIndex(array, match); return i < 0 ? default(T) : array[i]; }
        public static int FindLastIndex<T>(T[] array, Predicate<T> match) { Need(array, match, "match"); for (int i = array.Length - 1; i >= 0; i--) if (match(array[i])) return i; return -1; }
        public static bool TrueForAll<T>(T[] array, Predicate<T> match) { Need(array, match, "match"); foreach (T v in array) if (!match(v)) return false; return true; }
        public static void ForEach<T>(T[] array, Action<T> action) { Need(array, action, "action"); foreach (T v in array) action(v); }
        public static TOutput[] ConvertAll<TInput, TOutput>(TInput[] array, Converter<TInput, TOutput> converter) { Need(array, converter, "converter"); TOutput[] r = new TOutput[array.Length]; for (int i = 0; i < r.Length; i++) r[i] = converter(array[i]); return r; }
        public static System.Collections.ObjectModel.ReadOnlyCollection<T> AsReadOnly<T>(T[] array) { if (array == null) throw new ArgumentNullException("array"); return new System.Collections.ObjectModel.ReadOnlyCollection<T>(array); }
        public static void Reverse(Array array) { if (array == null) throw new ArgumentNullException("array"); Reverse(array, Low(array, 0), array._length); }
        public static void Reverse(Array array, int index, int length) {
            if (array == null) throw new ArgumentNullException("array");
            if (array.Rank != 1) throw new RankException("Only single dimension arrays are supported here.");
            index -= Low(array, 0);
            if (index < 0 || length < 0) throw new ArgumentOutOfRangeException(index < 0 ? "index" : "length", "Non-negative number required.");
            if (array._length - index < length) throw new ArgumentException("Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection.");
            object[] o = array as object[];
            int[] n = array as int[];
            byte[] b = array as byte[];
            char[] c = array as char[];
            if (o != null) Turn(o, index, length); else if (n != null) Turn(n, index, length); else if (b != null) Turn(b, index, length); else if (c != null) Turn(c, index, length);
            else for (int i = index, j = index + length - 1; i < j; i++, j--) { object t = Get(array, i); Put(array, i, Get(array, j)); Put(array, j, t); }
        }
        internal static void Turn<T>(T[] a, int index, int length) { for (int i = index, j = index + length - 1; i < j; i++, j--) { T t = a[i]; a[i] = a[j]; a[j] = t; } }

        // ---- 차례 세우기 ----

        public static void Sort<T>(T[] array) { if (array == null) throw new ArgumentNullException("array"); Sort<T>(array, 0, array.Length, null); }
        public static void Sort<T>(T[] array, IComparer<T> comparer) { if (array == null) throw new ArgumentNullException("array"); Sort<T>(array, 0, array.Length, comparer); }
        public static void Sort<T>(T[] array, int index, int length) { Sort<T>(array, index, length, null); }
        public static void Sort<T>(T[] array, int index, int length, IComparer<T> comparer) { Check(array, index, length); Order<T, int>.Sort(array, null, index, length, comparer == null || comparer == Comparer<T>.Default ? Comparer<T>.Default.Compare : (Comparison<T>)comparer.Compare); }
        public static void Sort<T>(T[] array, Comparison<T> comparison) { Need(array, comparison, "comparison"); Order<T, int>.Sort(array, null, 0, array.Length, comparison); }
        public static void Sort<TKey, TValue>(TKey[] keys, TValue[] items) { Sort(keys, items, null); }
        public static void Sort<TKey, TValue>(TKey[] keys, TValue[] items, IComparer<TKey> comparer) { if (keys == null) throw new ArgumentNullException("keys"); Sort(keys, items, 0, keys.Length, comparer); }
        public static void Sort<TKey, TValue>(TKey[] keys, TValue[] items, int index, int length) { Sort(keys, items, index, length, null); }
        public static void Sort<TKey, TValue>(TKey[] keys, TValue[] items, int index, int length, IComparer<TKey> comparer) { Check(keys, index, length); Order<TKey, TValue>.Sort(keys, items, index, length, (comparer ?? Comparer<TKey>.Default).Compare); }
        static void Check(Array a, int index, int length) {
            if (a == null) throw new ArgumentNullException("array");
            if (index < 0 || length < 0) throw new ArgumentOutOfRangeException(index < 0 ? "index" : "length", "Non-negative number required.");
            if (a._length - index < length) throw new ArgumentException("Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection.");
        }
        public static void Sort(Array array) { Sort(array, null, null); }
        public static void Sort(Array array, IComparer comparer) { Sort(array, null, comparer); }
        public static void Sort(Array keys, Array items) { Sort(keys, items, null); }
        public static void Sort(Array keys, Array items, IComparer comparer) { if (keys == null) throw new ArgumentNullException("keys"); Sort(keys, items, 0, keys._length, comparer); }
        public static void Sort(Array array, int index, int length) { Sort(array, null, index, length, null); }
        public static void Sort(Array array, int index, int length, IComparer comparer) { Sort(array, null, index, length, comparer); }
        public static void Sort(Array keys, Array items, int index, int length, IComparer comparer) {
            Check(keys, index, length);
            object[] k = new object[length], v = items == null ? null : new object[length];
            for (int i = 0; i < length; i++) { k[i] = Get(keys, index + i); if (v != null) v[i] = Get(items, index + i); }
            Order<object, object>.Sort(k, v, 0, length, (comparer ?? Comparer.Default).Compare);
            for (int i = 0; i < length; i++) { Put(keys, index + i, k[i]); if (v != null) Put(items, index + i, v[i]); }
        }
        /// 4.5부터의 .NET Framework와 같은 섞어 세우기(introsort). 같은 값끼리의 차례까지 같아진다
        static class Order<K, V> {
            internal static void Sort(K[] k, V[] v, int index, int length, Comparison<K> c) {
                if (length < 2) return;
                try {
                    int depth = 0;
                    for (int n = k.Length; n >= 1; n /= 2) depth++;
                    Intro(k, v, index, index + length - 1, 2 * depth, c);
                }
                catch (IndexOutOfRangeException) { throw new ArgumentException("Unable to sort because the IComparer.Compare() method returns inconsistent results. Either a value does not compare equal to itself, or one value repeatedly compared to another value yields different results. IComparer: 'null'."); }
                catch (Exception e) { throw new InvalidOperationException("Failed to compare two elements in the array.", e); }
            }
            static void Swap(K[] k, V[] v, int i, int j) { if (i == j) return; K t = k[i]; k[i] = k[j]; k[j] = t; if (v != null) { V u = v[i]; v[i] = v[j]; v[j] = u; } }
            static void SwapIf(K[] k, V[] v, Comparison<K> c, int i, int j) { if (i != j && c(k[i], k[j]) > 0) Swap(k, v, i, j); }
            static void Intro(K[] k, V[] v, int lo, int hi, int depth, Comparison<K> c) {
                while (hi > lo) {
                    int n = hi - lo + 1;
                    if (n <= 16) {
                        if (n == 1) return;
                        if (n == 2) { SwapIf(k, v, c, lo, hi); return; }
                        if (n == 3) { SwapIf(k, v, c, lo, hi - 1); SwapIf(k, v, c, lo, hi); SwapIf(k, v, c, hi - 1, hi); return; }
                        for (int i = lo; i < hi; i++) {
                            int j = i;
                            K t = k[i + 1];
                            V u = v == null ? default(V) : v[i + 1];
                            while (j >= lo && c(t, k[j]) < 0) { k[j + 1] = k[j]; if (v != null) v[j + 1] = v[j]; j--; }
                            k[j + 1] = t;
                            if (v != null) v[j + 1] = u;
                        }
                        return;
                    }
                    if (depth-- == 0) { Heap(k, v, lo, hi, c); return; }
                    int mid = lo + (hi - lo) / 2;
                    SwapIf(k, v, c, lo, mid); SwapIf(k, v, c, lo, hi); SwapIf(k, v, c, mid, hi);
                    K pivot = k[mid];
                    Swap(k, v, mid, hi - 1);
                    int a = lo, b = hi - 1;
                    while (a < b) {
                        while (c(k[++a], pivot) < 0) { }
                        while (c(pivot, k[--b]) < 0) { }
                        if (a >= b) break;
                        Swap(k, v, a, b);
                    }
                    Swap(k, v, a, hi - 1);
                    Intro(k, v, a + 1, hi, depth, c);
                    hi = a - 1;
                }
            }
            static void Heap(K[] k, V[] v, int lo, int hi, Comparison<K> c) {
                int n = hi - lo + 1;
                for (int i = n / 2; i >= 1; i--) Down(k, v, i, n, lo, c);
                for (int i = n; i > 1; i--) { Swap(k, v, lo, lo + i - 1); Down(k, v, 1, i - 1, lo, c); }
            }
            static void Down(K[] k, V[] v, int i, int n, int lo, Comparison<K> c) {
                K d = k[lo + i - 1];
                V e = v == null ? default(V) : v[lo + i - 1];
                while (i <= n / 2) {
                    int j = 2 * i;
                    if (j < n && c(k[lo + j - 1], k[lo + j]) < 0) j++;
                    if (c(d, k[lo + j - 1]) >= 0) break;
                    k[lo + i - 1] = k[lo + j - 1];
                    if (v != null) v[lo + i - 1] = v[lo + j - 1];
                    i = j;
                }
                k[lo + i - 1] = d;
                if (v != null) v[lo + i - 1] = e;
            }
        }
        int IStructuralComparable.CompareTo(object other, IComparer comparer) {
            Array o = other as Array;
            if (other == null) return 1;
            if (o == null || o._length != _length) throw new ArgumentException("Object is not a array with the same number of elements as the array to compare it to.", "other");
            for (int i = 0; i < _length; i++) { int c = comparer.Compare(Get(this, i), Get(o, i)); if (c != 0) return c; }
            return 0;
        }
        bool IStructuralEquatable.Equals(object other, IEqualityComparer comparer) {
            Array o = other as Array;
            if (o == null || o._length != _length) return false;
            for (int i = 0; i < _length; i++) if (!comparer.Equals(Get(this, i), Get(o, i))) return false;
            return true;
        }
        int IStructuralEquatable.GetHashCode(IEqualityComparer comparer) { int r = 0; for (int i = Math.Max(0, _length - 8); i < _length; i++) r = (r << 5) + r ^ comparer.GetHashCode(Get(this, i)); return r; }
        public void Initialize() { }
    }

    /// 이 형의 물건은 없다. this는 언제나 T[]다
    abstract class ArrayOf<T> : Array, IList<T>, IReadOnlyList<T> {
        T[] A { get { return (T[])(object)this; } }
        int ICollection<T>.Count { get { return A.Length; } }
        int IReadOnlyCollection<T>.Count { get { return A.Length; } }
        bool ICollection<T>.IsReadOnly { get { return true; } }
        T IList<T>.this[int i] { get { T[] a = A; if ((uint)i >= (uint)a.Length) throw new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection."); return a[i]; } set { T[] a = A; if ((uint)i >= (uint)a.Length) throw new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection."); a[i] = value; } }
        T IReadOnlyList<T>.this[int i] { get { T[] a = A; if ((uint)i >= (uint)a.Length) throw new ArgumentOutOfRangeException("index", "Index was out of range. Must be non-negative and less than the size of the collection."); return a[i]; } }
        static Exception No() { return new NotSupportedException("Collection was of a fixed size."); }
        void ICollection<T>.Add(T item) { throw No(); }
        void ICollection<T>.Clear() { throw new NotSupportedException("Collection is read-only."); }
        bool ICollection<T>.Remove(T item) { throw No(); }
        void IList<T>.Insert(int index, T item) { throw No(); }
        void IList<T>.RemoveAt(int index) { throw No(); }
        bool ICollection<T>.Contains(T item) { return Array.IndexOf<T>(A, item) >= 0; }
        int IList<T>.IndexOf(T item) { return Array.IndexOf<T>(A, item); }
        void ICollection<T>.CopyTo(T[] array, int index) { Array.Copy(A, 0, array, index, A.Length); }
        IEnumerator<T> IEnumerable<T>.GetEnumerator() { return new ArrayWalk<T>(A); }
    }
    [Serializable] sealed class ArrayWalk<T> : IEnumerator<T> {
        T[] _a; int _i = -1;
        internal ArrayWalk(T[] a) { _a = a; }
        public bool MoveNext() { if (_i < _a.Length) _i++; return _i < _a.Length; }
        public T Current { get { if (_i < 0) throw new InvalidOperationException("Enumeration has not started. Call MoveNext."); if (_i >= _a.Length) throw new InvalidOperationException("Enumeration already finished."); return _a[_i]; } }
        object IEnumerator.Current { get { return Current; } }
        public void Reset() { _i = -1; }
        public void Dispose() { }
    }

    public static unsafe class Buffer {
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern void Move(byte* to, byte* from, int n);
        // 원소 하나의 크기. 기본 형의 배열이 아니면 0
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int ItemSize(Array a);
        static int Bytes(Array a, string name) {
            if (a == null) throw new ArgumentNullException(name);
            int n = ItemSize(a);
            if (n == 0) throw new ArgumentException("Object must be an array of primitives.", name);
            return n * a.Length;
        }
        public static void BlockCopy(Array src, int srcOffset, Array dst, int dstOffset, int count) {
            int a = Bytes(src, "src"), b = Bytes(dst, "dst");
            if (srcOffset < 0) throw new ArgumentOutOfRangeException("srcOffset", "Non-negative number required.");
            if (dstOffset < 0) throw new ArgumentOutOfRangeException("dstOffset", "Non-negative number required.");
            if (count < 0) throw new ArgumentOutOfRangeException("count", "Non-negative number required.");
            if (srcOffset > a - count || dstOffset > b - count) throw new ArgumentException("Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection.");
            if (count > 0) Move((byte*)Runtime.InteropServices.Marshal.Inside(dst) + dstOffset, (byte*)Runtime.InteropServices.Marshal.Inside(src) + srcOffset, count);
        }
        public static int ByteLength(Array array) { return Bytes(array, "array"); }
        public static byte GetByte(Array array, int index) { if ((uint)index >= (uint)Bytes(array, "array")) throw new ArgumentOutOfRangeException("index"); return *((byte*)Runtime.InteropServices.Marshal.Inside(array) + index); }
        public static void SetByte(Array array, int index, byte value) { if ((uint)index >= (uint)Bytes(array, "array")) throw new ArgumentOutOfRangeException("index"); *((byte*)Runtime.InteropServices.Marshal.Inside(array) + index) = value; }
        public static void MemoryCopy(void* source, void* destination, long destinationSizeInBytes, long sourceBytesToCopy) { if (sourceBytesToCopy > destinationSizeInBytes) throw new ArgumentOutOfRangeException("sourceBytesToCopy"); Move((byte*)destination, (byte*)source, (int)sourceBytesToCopy); }
    }
}
