// 모든 것의 뿌리: object, 값 형, 열거형, 대리자. extern은 본체(core/src/il/icall.rs)가 채운다.
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;

namespace System {
    [Serializable] public class Object {
        public Object() { }
        [MethodImpl(MethodImplOptions.InternalCall)] extern int Kind();
        public Type GetType() { return Type.Of(Kind()); }
        public virtual bool Equals(object obj) { return RuntimeHelpers.Equals(this, obj); }
        public static bool Equals(object objA, object objB) { return (object)objA == objB || objA != null && objB != null && objA.Equals(objB); }
        public static bool ReferenceEquals(object objA, object objB) { return objA == objB; }
        public virtual int GetHashCode() { return RuntimeHelpers.GetHashCode(this); }
        public virtual string ToString() { return GetType().ToString(); }
        [MethodImpl(MethodImplOptions.InternalCall)] protected extern object MemberwiseClone();
        ~Object() { }
    }
    public struct Void { }
    [Serializable] public abstract class ValueType {
        // 필드마다 견준다. 글자나 다른 물건이 든 칸은 그 물건의 Equals로
        public override bool Equals(object obj) {
            if (obj == null || obj.GetType() != GetType()) return false;
            if (RuntimeHelpers.SameBytes(this, obj)) return true;
            object[] a = RuntimeHelpers.Fields(this), b = RuntimeHelpers.Fields(obj);
            for (int i = 0; i < a.Length; i++) if (!Object.Equals(a[i], b[i])) return false;
            return true;
        }
        public override int GetHashCode() {
            foreach (object o in RuntimeHelpers.Fields(this)) if (o != null) return o.GetHashCode() ^ GetType().GetHashCode();
            return GetType().GetHashCode();
        }
        public override string ToString() { return GetType().ToString(); }
    }

    [Serializable] public struct Boolean : IComparable, IConvertible, IComparable<bool>, IEquatable<bool> {
        internal bool _v;
        public static readonly string TrueString = "True", FalseString = "False";
        public override string ToString() { return _v ? "True" : "False"; }
        public string ToString(IFormatProvider provider) { return ToString(); }
        public override int GetHashCode() { return _v ? 1 : 0; }
        public override bool Equals(object obj) { return obj is bool && (bool)obj == _v; }
        public bool Equals(bool obj) { return _v == obj; }
        public int CompareTo(object obj) {
            if (obj == null) return 1;
            if (!(obj is bool)) throw new ArgumentException("Object must be of type Boolean.");
            return CompareTo((bool)obj);
        }
        public int CompareTo(bool value) { return _v == value ? 0 : _v ? 1 : -1; }
        public static bool Parse(string value) {
            if (value == null) throw new ArgumentNullException("value");
            bool r;
            if (!TryParse(value, out r)) throw new FormatException("String was not recognized as a valid Boolean.");
            return r;
        }
        public static bool TryParse(string value, out bool result) {
            result = false;
            if (value == null) return false;
            value = value.Trim().Trim('\0');
            if (value.Equals("True", StringComparison.OrdinalIgnoreCase)) return result = true;
            return value.Equals("False", StringComparison.OrdinalIgnoreCase);
        }
        public TypeCode GetTypeCode() { return TypeCode.Boolean; }
        bool IConvertible.ToBoolean(IFormatProvider p) { return _v; }
        char IConvertible.ToChar(IFormatProvider p) { throw new InvalidCastException("Invalid cast from 'Boolean' to 'Char'."); }
        sbyte IConvertible.ToSByte(IFormatProvider p) { return Convert.ToSByte(_v); }
        byte IConvertible.ToByte(IFormatProvider p) { return Convert.ToByte(_v); }
        short IConvertible.ToInt16(IFormatProvider p) { return Convert.ToInt16(_v); }
        ushort IConvertible.ToUInt16(IFormatProvider p) { return Convert.ToUInt16(_v); }
        int IConvertible.ToInt32(IFormatProvider p) { return Convert.ToInt32(_v); }
        uint IConvertible.ToUInt32(IFormatProvider p) { return Convert.ToUInt32(_v); }
        long IConvertible.ToInt64(IFormatProvider p) { return Convert.ToInt64(_v); }
        ulong IConvertible.ToUInt64(IFormatProvider p) { return Convert.ToUInt64(_v); }
        float IConvertible.ToSingle(IFormatProvider p) { return _v ? 1 : 0; }
        double IConvertible.ToDouble(IFormatProvider p) { return _v ? 1 : 0; }
        decimal IConvertible.ToDecimal(IFormatProvider p) { return _v ? 1 : 0; }
        DateTime IConvertible.ToDateTime(IFormatProvider p) { throw new InvalidCastException("Invalid cast from 'Boolean' to 'DateTime'."); }
        object IConvertible.ToType(Type type, IFormatProvider p) { return Convert.Through(this, type, p); }
    }

    [Serializable] public unsafe struct IntPtr : IEquatable<IntPtr> {
        internal void* _v;
        public static readonly IntPtr Zero;
        public IntPtr(int value) { _v = (void*)value; }
        public IntPtr(long value) { _v = sizeof(void*) == 4 ? (void*)checked((int)value) : (void*)value; }
        public IntPtr(void* value) { _v = value; }
        public static int Size { get { return sizeof(void*); } }
        public int ToInt32() { return sizeof(void*) == 4 ? (int)_v : checked((int)(long)_v); }
        public long ToInt64() { return sizeof(void*) == 4 ? (long)(int)_v : (long)_v; }
        public void* ToPointer() { return _v; }
        public static explicit operator IntPtr(int v) { return new IntPtr(v); }
        public static explicit operator IntPtr(long v) { return new IntPtr(v); }
        public static explicit operator IntPtr(void* v) { return new IntPtr(v); }
        public static explicit operator void*(IntPtr v) { return v._v; }
        public static explicit operator int(IntPtr v) { return v.ToInt32(); }
        public static explicit operator long(IntPtr v) { return v.ToInt64(); }
        public static bool operator ==(IntPtr a, IntPtr b) { return a._v == b._v; }
        public static bool operator !=(IntPtr a, IntPtr b) { return a._v != b._v; }
        public static IntPtr operator +(IntPtr a, int b) { return new IntPtr((byte*)a._v + b); }
        public static IntPtr operator -(IntPtr a, int b) { return new IntPtr((byte*)a._v - b); }
        public static IntPtr Add(IntPtr a, int b) { return a + b; }
        public static IntPtr Subtract(IntPtr a, int b) { return a - b; }
        public override bool Equals(object obj) { return obj is IntPtr && ((IntPtr)obj)._v == _v; }
        public bool Equals(IntPtr o) { return o._v == _v; }
        public override int GetHashCode() { return unchecked((int)(long)_v); }
        public override string ToString() { return ToInt64().ToString(CultureInfo.InvariantCulture); }
        public string ToString(string format) { return sizeof(void*) == 4 ? ToInt32().ToString(format) : ToInt64().ToString(format); }
    }
    [Serializable] public unsafe struct UIntPtr : IEquatable<UIntPtr> {
        internal void* _v;
        public static readonly UIntPtr Zero;
        public UIntPtr(uint value) { _v = (void*)value; }
        public UIntPtr(ulong value) { _v = sizeof(void*) == 4 ? (void*)checked((uint)value) : (void*)value; }
        public UIntPtr(void* value) { _v = value; }
        public static int Size { get { return sizeof(void*); } }
        public uint ToUInt32() { return checked((uint)(ulong)_v); }
        public ulong ToUInt64() { return (ulong)_v; }
        public void* ToPointer() { return _v; }
        public static explicit operator UIntPtr(uint v) { return new UIntPtr(v); }
        public static explicit operator UIntPtr(ulong v) { return new UIntPtr(v); }
        public static explicit operator UIntPtr(void* v) { return new UIntPtr(v); }
        public static explicit operator void*(UIntPtr v) { return v._v; }
        public static explicit operator uint(UIntPtr v) { return v.ToUInt32(); }
        public static explicit operator ulong(UIntPtr v) { return v.ToUInt64(); }
        public static bool operator ==(UIntPtr a, UIntPtr b) { return a._v == b._v; }
        public static bool operator !=(UIntPtr a, UIntPtr b) { return a._v != b._v; }
        public static UIntPtr operator +(UIntPtr a, int b) { return new UIntPtr((byte*)a._v + b); }
        public static UIntPtr operator -(UIntPtr a, int b) { return new UIntPtr((byte*)a._v - b); }
        public override bool Equals(object obj) { return obj is UIntPtr && ((UIntPtr)obj)._v == _v; }
        public bool Equals(UIntPtr o) { return o._v == _v; }
        public override int GetHashCode() { return unchecked((int)(ulong)_v); }
        public override string ToString() { return ToUInt64().ToString(CultureInfo.InvariantCulture); }
    }

    [Serializable] public struct Nullable<T> where T : struct {
        // 본체(run.rs의 boxed와 UnboxAny)가 이 순서를 안다
        bool _has;
        internal T _value;
        public Nullable(T value) { _has = true; _value = value; }
        public bool HasValue { get { return _has; } }
        public T Value { get { if (!_has) throw new InvalidOperationException("Nullable object must have a value."); return _value; } }
        public T GetValueOrDefault() { return _value; }
        public T GetValueOrDefault(T defaultValue) { return _has ? _value : defaultValue; }
        public override bool Equals(object other) { return !_has ? other == null : other != null && _value.Equals(other); }
        public override int GetHashCode() { return _has ? _value.GetHashCode() : 0; }
        public override string ToString() { return _has ? _value.ToString() : ""; }
        public static implicit operator T?(T value) { return new T?(value); }
        public static explicit operator T(T? value) { return value.Value; }
    }
    public static class Nullable {
        public static int Compare<T>(T? a, T? b) where T : struct { return a.HasValue ? b.HasValue ? Comparer<T>.Default.Compare(a._value, b._value) : 1 : b.HasValue ? -1 : 0; }
        public static bool Equals<T>(T? a, T? b) where T : struct { return a.HasValue ? b.HasValue && EqualityComparer<T>.Default.Equals(a._value, b._value) : !b.HasValue; }
        public static Type GetUnderlyingType(Type t) {
            if (t == null) throw new ArgumentNullException("nullableType");
            return t.IsGenericType && !t.IsGenericTypeDefinition && t.GetGenericTypeDefinition() == typeof(Nullable<>) ? t.GetGenericArguments()[0] : null;
        }
    }

    [Serializable] public abstract class Delegate : ICloneable {
        // 본체(call.rs)가 이 세 칸을 직접 읽는다. _method는 본체의 메서드 번호, _list는 여럿을 묶었을 때의 목록
        internal object _target;
        internal IntPtr _method;
        internal object[] _list;
        public object Target { get { return _list == null ? _target : ((Delegate)_list[_list.Length - 1]).Target; } }
        public MethodInfo Method { get { return _list == null ? (MethodInfo)MethodBase.Of((int)_method) : ((Delegate)_list[_list.Length - 1]).Method; } }
        public static Delegate Combine(Delegate a, Delegate b) { return a == null ? b : b == null ? a : a.CombineImpl(b); }
        public static Delegate Combine(params Delegate[] delegates) {
            Delegate r = null;
            if (delegates != null) foreach (Delegate d in delegates) r = Combine(r, d);
            return r;
        }
        protected abstract Delegate CombineImpl(Delegate d);
        protected abstract Delegate RemoveImpl(Delegate d);
        public static Delegate Remove(Delegate source, Delegate value) { return source == null ? null : value == null ? source : source.RemoveImpl(value); }
        public static Delegate RemoveAll(Delegate source, Delegate value) {
            for (;;) {
                Delegate r = Remove(source, value);
                if ((object)r == source || r == null) return r;
                source = r;
            }
        }
        public virtual Delegate[] GetInvocationList() { return new Delegate[] { this }; }
        public object DynamicInvoke(params object[] args) { return GetType().GetMethod("Invoke").Invoke(this, args); }
        public virtual object Clone() { return MemberwiseClone(); }
        public static Delegate CreateDelegate(Type type, MethodInfo method) { return CreateDelegate(type, null, method, true); }
        public static Delegate CreateDelegate(Type type, MethodInfo method, bool throwOnBindFailure) { return CreateDelegate(type, null, method, throwOnBindFailure); }
        public static Delegate CreateDelegate(Type type, object target, MethodInfo method) { return CreateDelegate(type, target, method, true); }
        public static Delegate CreateDelegate(Type type, object target, MethodInfo method, bool throwOnBindFailure) {
            if (type == null) throw new ArgumentNullException("type");
            if (method == null) throw new ArgumentNullException("method");
            method = Reflection.Emit.MethodBuilder.Real(method);
            Delegate d = (Delegate)RuntimeHelpers.GetUninitializedObject(type);
            d._target = target;
            d._method = (IntPtr)method._id;
            return d;
        }
        public static Delegate CreateDelegate(Type type, object target, string method) { return CreateDelegate(type, target, target.GetType().GetMethod(method, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic)); }
        public static Delegate CreateDelegate(Type type, Type target, string method) { return CreateDelegate(type, null, target.GetMethod(method, BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic)); }
        public override bool Equals(object obj) {
            Delegate d = obj as Delegate;
            if (d == null || d.GetType() != GetType()) return false;
            if (_list == null) return d._list == null && _target == d._target && _method == d._method;
            if (d._list == null || d._list.Length != _list.Length) return false;
            for (int i = 0; i < _list.Length; i++) if (!_list[i].Equals(d._list[i])) return false;
            return true;
        }
        public override int GetHashCode() { return _list != null ? _list[0].GetHashCode() + _list.Length : (int)_method * 31 + (_target == null ? 0 : RuntimeHelpers.GetHashCode(_target)); }
        public static bool operator ==(Delegate a, Delegate b) { return (object)a == null ? (object)b == null : a.Equals(b); }
        public static bool operator !=(Delegate a, Delegate b) { return !(a == b); }
    }
    [Serializable] public abstract class MulticastDelegate : Delegate {
        object[] All() { return _list ?? new object[] { this }; }
        Delegate With(object[] list) {
            if (list.Length == 0) return null;
            if (list.Length == 1) return (Delegate)list[0];
            MulticastDelegate d = (MulticastDelegate)MemberwiseClone();
            d._target = null;
            d._method = IntPtr.Zero;
            d._list = list;
            return d;
        }
        protected sealed override Delegate CombineImpl(Delegate follow) {
            if (follow.GetType() != GetType()) throw new ArgumentException("Delegates must be of the same type.");
            object[] a = All(), b = ((MulticastDelegate)follow).All(), r = new object[a.Length + b.Length];
            Array.Copy(a, 0, r, 0, a.Length);
            Array.Copy(b, 0, r, a.Length, b.Length);
            return With(r);
        }
        protected sealed override Delegate RemoveImpl(Delegate value) {
            object[] a = All(), b = ((MulticastDelegate)value).All();
            for (int i = a.Length - b.Length; i >= 0; i--) {
                int j = 0;
                while (j < b.Length && a[i + j].Equals(b[j])) j++;
                if (j < b.Length) continue;
                object[] r = new object[a.Length - b.Length];
                Array.Copy(a, 0, r, 0, i);
                Array.Copy(a, i + b.Length, r, i, a.Length - i - b.Length);
                return With(r);
            }
            return this;
        }
        public sealed override Delegate[] GetInvocationList() {
            object[] a = All();
            Delegate[] r = new Delegate[a.Length];
            for (int i = 0; i < a.Length; i++) r[i] = (Delegate)a[i];
            return r;
        }
    }

    [Serializable] public abstract class Enum : ValueType, IComparable, IFormattable, IConvertible {
        /// 이름과 값. 값은 모두 64비트로 늘린 것이고, 부호 없이 작은 것부터다
        internal sealed class Table { public string[] names; public ulong[] values; public bool flags; public TypeCode code; }
        static readonly Dictionary<Type, Table> _tables = new Dictionary<Type, Table>();
        [MethodImpl(MethodImplOptions.InternalCall)] static extern string[] Names(int type, out ulong[] values);
        internal static Table Of(Type t) {
            if (t == null) throw new ArgumentNullException("enumType");
            if (!t.IsEnum) throw new ArgumentException("Type provided must be an Enum.", "enumType");
            Table r;
            lock (_tables) {
                if (_tables.TryGetValue(t, out r)) return r;
                r = new Table();
                r.names = Names(t._id, out r.values);
                // 값이 같으면 먼저 적힌 이름이 앞에 온다
                for (int i = 1; i < r.values.Length; i++)
                    for (int j = i; j > 0 && r.values[j - 1] > r.values[j]; j--) {
                        ulong v = r.values[j]; r.values[j] = r.values[j - 1]; r.values[j - 1] = v;
                        string s = r.names[j]; r.names[j] = r.names[j - 1]; r.names[j - 1] = s;
                    }
                r.flags = t.IsDefined(typeof(FlagsAttribute), false);
                r.code = Type.GetTypeCode(t);
                return _tables[t] = r;
            }
        }
        internal static ulong Bits(object v) {
            switch (Convert.GetTypeCode(v)) {
                case TypeCode.SByte: case TypeCode.Int16: case TypeCode.Int32: case TypeCode.Int64: return (ulong)Convert.ToInt64(v);
                case TypeCode.Boolean: case TypeCode.Char: case TypeCode.Byte: case TypeCode.UInt16: case TypeCode.UInt32: case TypeCode.UInt64: return Convert.ToUInt64(v);
            }
            throw new InvalidOperationException("Unknown enum type.");
        }
        [MethodImpl(MethodImplOptions.InternalCall)] internal extern object Bare();
        static string Number(ulong v, TypeCode c) { return c == TypeCode.Byte || c == TypeCode.UInt16 || c == TypeCode.UInt32 || c == TypeCode.UInt64 ? v.ToString() : ((long)v).ToString(); }
        static string Text(Table t, ulong v, bool flags) {
            int i = Array.BinarySearch(t.values, v);
            if (i >= 0) {
                while (i > 0 && t.values[i - 1] == v) i--;
                return t.names[i];
            }
            if (!flags) return Number(v, t.code);
            ulong left = v;
            string r = null;
            for (i = t.values.Length - 1; i >= 0; i--) {
                ulong x = t.values[i];
                if (x == 0 || (left & x) != x) continue;
                left -= x;
                r = r == null ? t.names[i] : t.names[i] + ", " + r;
            }
            return left != 0 || r == null ? Number(v, t.code) : r;
        }
        public override string ToString() { Table t = Of(GetType()); return Text(t, Bits(Bare()), t.flags); }
        public string ToString(string format) { return Format(GetType(), this, string.IsNullOrEmpty(format) ? "G" : format); }
        public string ToString(IFormatProvider provider) { return ToString(); }
        public string ToString(string format, IFormatProvider provider) { return ToString(format); }
        public static string Format(Type enumType, object value, string format) {
            if (value == null) throw new ArgumentNullException("value");
            if (format == null) throw new ArgumentNullException("format");
            Table t = Of(enumType);
            Enum e = value as Enum;
            object b = e == null ? value : e.Bare();
            switch (format) {
                case "G": case "g": return Text(t, Bits(b), t.flags);
                case "F": case "f": return Text(t, Bits(b), true);
                case "D": case "d": return Number(Bits(b), t.code);
                case "X": case "x":
                    int n = Marshal.SizeOf(b) * 2;
                    return Bits(b).ToString("X16").Substring(16 - n);
            }
            throw new FormatException("Format String can be only \"G\", \"g\", \"X\", \"x\", \"F\", \"f\", \"D\" or \"d\".");
        }
        public static string[] GetNames(Type enumType) { return (string[])Of(enumType).names.Clone(); }
        public static Array GetValues(Type enumType) {
            Table t = Of(enumType);
            Array r = Array.CreateInstance(enumType, t.values.Length);
            for (int i = 0; i < t.values.Length; i++) r.SetValue(ToObject(enumType, t.values[i]), i);
            return r;
        }
        public static string GetName(Type enumType, object value) {
            Table t = Of(enumType);
            if (value == null) throw new ArgumentNullException("value");
            Enum e = value as Enum;
            int i = Array.IndexOf(t.values, Bits(e == null ? value : e.Bare()));
            return i < 0 ? null : t.names[i];
        }
        public static Type GetUnderlyingType(Type enumType) {
            if (enumType == null) throw new ArgumentNullException("enumType");
            return enumType.GetEnumUnderlyingType();
        }
        public static bool IsDefined(Type enumType, object value) {
            Table t = Of(enumType);
            if (value == null) throw new ArgumentNullException("value");
            string s = value as string;
            if (s != null) return Array.IndexOf(t.names, s) >= 0;
            Enum e = value as Enum;
            return Array.IndexOf(t.values, Bits(e == null ? value : e.Bare())) >= 0;
        }
        [MethodImpl(MethodImplOptions.InternalCall)] static extern object Make(int type, ulong v);
        public static object ToObject(Type enumType, object value) {
            Enum e = value as Enum;
            return ToObject(enumType, Bits(e == null ? value : e.Bare()));
        }
        public static object ToObject(Type enumType, int value) { return ToObject(enumType, (ulong)value); }
        public static object ToObject(Type enumType, long value) { return ToObject(enumType, (ulong)value); }
        public static object ToObject(Type enumType, short value) { return ToObject(enumType, (long)value); } public static object ToObject(Type enumType, sbyte value) { return ToObject(enumType, (long)value); } public static object ToObject(Type enumType, ushort value) { return ToObject(enumType, (ulong)value); } public static object ToObject(Type enumType, uint value) { return ToObject(enumType, (ulong)value); } public static object ToObject(Type enumType, byte value) { return ToObject(enumType, (ulong)value); }
        public static object ToObject(Type enumType, ulong value) {
            if (enumType == null) throw new ArgumentNullException("enumType");
            if (!enumType.IsEnum) throw new ArgumentException("Type provided must be an Enum.", "enumType");
            return Make(enumType._id, value);
        }
        public static object Parse(Type enumType, string value) { return Parse(enumType, value, false); }
        public static object Parse(Type enumType, string value, bool ignoreCase) {
            if (value == null) throw new ArgumentNullException("value");
            ulong v;
            string bad;
            Table t = Of(enumType);
            int e = Read(t, value, ignoreCase, out v, out bad);
            if (e == 1) throw new ArgumentException("Must specify valid information for parsing in the string.");
            if (e == 2) throw new ArgumentException("Requested value '" + bad + "' was not found.");
            return ToObject(enumType, v);
        }
        static int Read(Table t, string s, bool ignoreCase, out ulong v, out string bad) {
            v = 0;
            bad = null;
            s = s.Trim();
            if (s.Length == 0) return 1;
            if (char.IsDigit(s[0]) || s[0] == '-' || s[0] == '+') {
                long l;
                if (long.TryParse(s, out l)) { v = (ulong)l; return 0; }
                if (ulong.TryParse(s, out v)) return 0;
            }
            foreach (string part in s.Split(',')) {
                string p = part.Trim();
                int i = 0;
                while (i < t.names.Length && !string.Equals(t.names[i], p, ignoreCase ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal)) i++;
                if (i == t.names.Length) { bad = s; return 2; }
                v |= t.values[i];
            }
            return 0;
        }
        public static bool TryParse<TEnum>(string value, out TEnum result) where TEnum : struct { return TryParse(value, false, out result); }
        public static bool TryParse<TEnum>(string value, bool ignoreCase, out TEnum result) where TEnum : struct {
            result = default(TEnum);
            ulong v;
            string bad;
            if (value == null || Read(Of(typeof(TEnum)), value, ignoreCase, out v, out bad) != 0) return false;
            result = (TEnum)ToObject(typeof(TEnum), v);
            return true;
        }
        public bool HasFlag(Enum flag) {
            if (flag == null) throw new ArgumentNullException("flag");
            if (GetType() != flag.GetType()) throw new ArgumentException("The argument type, '" + flag.GetType() + "', is not the same as the enum type '" + GetType() + "'.");
            ulong f = Bits(flag.Bare());
            return (Bits(Bare()) & f) == f;
        }
        public override bool Equals(object obj) { return obj != null && obj.GetType() == GetType() && Bits(Bare()) == Bits(((Enum)obj).Bare()); }
        public override int GetHashCode() { return Bare().GetHashCode(); }
        public int CompareTo(object target) {
            if (target == null) return 1;
            if (target.GetType() != GetType()) throw new ArgumentException("Object must be the same type as the enum. The type passed in was '" + target.GetType() + "'; the enum type was '" + GetType() + "'.");
            return ((IComparable)Bare()).CompareTo(((Enum)target).Bare());
        }
        public TypeCode GetTypeCode() { return Convert.GetTypeCode(Bare()); }
        bool IConvertible.ToBoolean(IFormatProvider p) { return Convert.ToBoolean(Bare(), p); }
        char IConvertible.ToChar(IFormatProvider p) { return Convert.ToChar(Bare(), p); }
        sbyte IConvertible.ToSByte(IFormatProvider p) { return Convert.ToSByte(Bare(), p); }
        byte IConvertible.ToByte(IFormatProvider p) { return Convert.ToByte(Bare(), p); }
        short IConvertible.ToInt16(IFormatProvider p) { return Convert.ToInt16(Bare(), p); }
        ushort IConvertible.ToUInt16(IFormatProvider p) { return Convert.ToUInt16(Bare(), p); }
        int IConvertible.ToInt32(IFormatProvider p) { return Convert.ToInt32(Bare(), p); }
        uint IConvertible.ToUInt32(IFormatProvider p) { return Convert.ToUInt32(Bare(), p); }
        long IConvertible.ToInt64(IFormatProvider p) { return Convert.ToInt64(Bare(), p); }
        ulong IConvertible.ToUInt64(IFormatProvider p) { return Convert.ToUInt64(Bare(), p); }
        float IConvertible.ToSingle(IFormatProvider p) { return Convert.ToSingle(Bare(), p); }
        double IConvertible.ToDouble(IFormatProvider p) { return Convert.ToDouble(Bare(), p); }
        decimal IConvertible.ToDecimal(IFormatProvider p) { return Convert.ToDecimal(Bare(), p); }
        DateTime IConvertible.ToDateTime(IFormatProvider p) { throw new InvalidCastException("Invalid cast from 'Enum' to 'DateTime'."); }
        object IConvertible.ToType(Type type, IFormatProvider p) { return Convert.Through(this, type, p); }
    }
    public enum TypeCode { Empty = 0, Object = 1, DBNull = 2, Boolean = 3, Char = 4, SByte = 5, Byte = 6, Int16 = 7, UInt16 = 8, Int32 = 9, UInt32 = 10, Int64 = 11, UInt64 = 12, Single = 13, Double = 14, Decimal = 15, DateTime = 16, String = 18 }
    [Serializable] public sealed class DBNull : IConvertible {
        public static readonly DBNull Value = new DBNull();
        DBNull() { }
        public override string ToString() { return ""; }
        public string ToString(IFormatProvider provider) { return ""; }
        public TypeCode GetTypeCode() { return TypeCode.DBNull; }
        static Exception No() { return new InvalidCastException("Object cannot be cast from DBNull to other types."); }
        bool IConvertible.ToBoolean(IFormatProvider p) { throw No(); }
        char IConvertible.ToChar(IFormatProvider p) { throw No(); }
        sbyte IConvertible.ToSByte(IFormatProvider p) { throw No(); }
        byte IConvertible.ToByte(IFormatProvider p) { throw No(); }
        short IConvertible.ToInt16(IFormatProvider p) { throw No(); }
        ushort IConvertible.ToUInt16(IFormatProvider p) { throw No(); }
        int IConvertible.ToInt32(IFormatProvider p) { throw No(); }
        uint IConvertible.ToUInt32(IFormatProvider p) { throw No(); }
        long IConvertible.ToInt64(IFormatProvider p) { throw No(); }
        ulong IConvertible.ToUInt64(IFormatProvider p) { throw No(); }
        float IConvertible.ToSingle(IFormatProvider p) { throw No(); }
        double IConvertible.ToDouble(IFormatProvider p) { throw No(); }
        decimal IConvertible.ToDecimal(IFormatProvider p) { throw No(); }
        DateTime IConvertible.ToDateTime(IFormatProvider p) { throw No(); }
        object IConvertible.ToType(Type type, IFormatProvider p) { return Convert.Through(this, type, p); }
    }

    public interface ICloneable { object Clone(); }
    public interface IDisposable { void Dispose(); }
    public interface IComparable { int CompareTo(object obj); }
    public interface IComparable<in T> { int CompareTo(T other); }
    public interface IEquatable<T> { bool Equals(T other); }
    public interface IFormattable { string ToString(string format, IFormatProvider formatProvider); }
    public interface IFormatProvider { object GetFormat(Type formatType); }
    public interface ICustomFormatter { string Format(string format, object arg, IFormatProvider formatProvider); }
    public interface IServiceProvider { object GetService(Type serviceType); }
    public interface IAsyncResult { bool IsCompleted { get; } Threading.WaitHandle AsyncWaitHandle { get; } object AsyncState { get; } bool CompletedSynchronously { get; } }
    public interface IObserver<in T> { void OnNext(T value); void OnError(Exception error); void OnCompleted(); }
    public interface IObservable<out T> { IDisposable Subscribe(IObserver<T> observer); }
    public interface IProgress<in T> { void Report(T value); }
    public interface IConvertible {
        TypeCode GetTypeCode();
        bool ToBoolean(IFormatProvider provider);
        char ToChar(IFormatProvider provider);
        sbyte ToSByte(IFormatProvider provider);
        byte ToByte(IFormatProvider provider);
        short ToInt16(IFormatProvider provider);
        ushort ToUInt16(IFormatProvider provider);
        int ToInt32(IFormatProvider provider);
        uint ToUInt32(IFormatProvider provider);
        long ToInt64(IFormatProvider provider);
        ulong ToUInt64(IFormatProvider provider);
        float ToSingle(IFormatProvider provider);
        double ToDouble(IFormatProvider provider);
        decimal ToDecimal(IFormatProvider provider);
        DateTime ToDateTime(IFormatProvider provider);
        string ToString(IFormatProvider provider);
        object ToType(Type conversionType, IFormatProvider provider);
    }

    [Serializable] public delegate void AsyncCallback(IAsyncResult ar);
    public delegate void EventHandler(object sender, EventArgs e);
    [Serializable] public delegate void EventHandler<TEventArgs>(object sender, TEventArgs e);
    public delegate bool Predicate<in T>(T obj);
    public delegate int Comparison<in T>(T x, T y);
    public delegate TOutput Converter<in TInput, out TOutput>(TInput input);
    public delegate void UnhandledExceptionEventHandler(object sender, UnhandledExceptionEventArgs e);
    public delegate Assembly ResolveEventHandler(object sender, ResolveEventArgs args);
    [Serializable] public class EventArgs { public static readonly EventArgs Empty = new EventArgs(); }
    [Serializable] public class UnhandledExceptionEventArgs : EventArgs {
        object _e; bool _end;
        public UnhandledExceptionEventArgs(object exception, bool isTerminating) { _e = exception; _end = isTerminating; }
        public object ExceptionObject { get { return _e; } }
        public bool IsTerminating { get { return _end; } }
    }
    public class ResolveEventArgs : EventArgs {
        string _name;
        public ResolveEventArgs(string name) { _name = name; } public ResolveEventArgs(string name, Assembly requestingAssembly) { _name = name; _by = requestingAssembly; } Assembly _by;
        public string Name { get { return _name; } }
        public Assembly RequestingAssembly { get { return _by; } }
    }
    public delegate void Action();
    public delegate void Action<in T1>(T1 a);
    public delegate void Action<in T1, in T2>(T1 a, T2 b);
    public delegate void Action<in T1, in T2, in T3>(T1 a, T2 b, T3 c);
    public delegate void Action<in T1, in T2, in T3, in T4>(T1 a, T2 b, T3 c, T4 d);
    public delegate void Action<in T1, in T2, in T3, in T4, in T5>(T1 a, T2 b, T3 c, T4 d, T5 e);
    public delegate void Action<in T1, in T2, in T3, in T4, in T5, in T6>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f);
    public delegate void Action<in T1, in T2, in T3, in T4, in T5, in T6, in T7>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g);
    public delegate void Action<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h);
    public delegate TResult Func<out TResult>();
    public delegate TResult Func<in T1, out TResult>(T1 a);
    public delegate TResult Func<in T1, in T2, out TResult>(T1 a, T2 b);
    public delegate TResult Func<in T1, in T2, in T3, out TResult>(T1 a, T2 b, T3 c);
    public delegate TResult Func<in T1, in T2, in T3, in T4, out TResult>(T1 a, T2 b, T3 c, T4 d);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, in T6, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, in T6, in T7, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h);

    public delegate void Action<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i);
    public delegate void Action<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j);
    public delegate void Action<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k);
    public delegate void Action<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11, in T12>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k, T12 l);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11, in T12, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k, T12 l);
    public delegate void Action<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11, in T12, in T13>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k, T12 l, T13 m);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11, in T12, in T13, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k, T12 l, T13 m);
    public delegate void Action<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11, in T12, in T13, in T14>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k, T12 l, T13 m, T14 n);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11, in T12, in T13, in T14, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k, T12 l, T13 m, T14 n);
    public delegate void Action<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11, in T12, in T13, in T14, in T15>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k, T12 l, T13 m, T14 n, T15 o);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11, in T12, in T13, in T14, in T15, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k, T12 l, T13 m, T14 n, T15 o);
    public delegate void Action<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11, in T12, in T13, in T14, in T15, in T16>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k, T12 l, T13 m, T14 n, T15 o, T16 p);
    public delegate TResult Func<in T1, in T2, in T3, in T4, in T5, in T6, in T7, in T8, in T9, in T10, in T11, in T12, in T13, in T14, in T15, in T16, out TResult>(T1 a, T2 b, T3 c, T4 d, T5 e, T6 f, T7 g, T8 h, T9 i, T10 j, T11 k, T12 l, T13 m, T14 n, T15 o, T16 p);

    public ref struct TypedReference { IntPtr _v, _t; }
    public ref struct RuntimeArgumentHandle { IntPtr _v; }
    public ref struct ArgIterator { IntPtr _v; }
    [Serializable] public struct RuntimeTypeHandle {
        public static bool operator ==(RuntimeTypeHandle left, object right) { return left.Equals(right); }
        public static bool operator !=(RuntimeTypeHandle left, object right) { return !left.Equals(right); }
        public static bool operator ==(object left, RuntimeTypeHandle right) { return right.Equals(left); }
        public static bool operator !=(object left, RuntimeTypeHandle right) { return !right.Equals(left); }

        internal IntPtr _v;
        public IntPtr Value { get { return _v; } }
        public override bool Equals(object o) { return o is RuntimeTypeHandle && ((RuntimeTypeHandle)o)._v == _v; }
        public bool Equals(RuntimeTypeHandle o) { return o._v == _v; }
        public override int GetHashCode() { return (int)_v; }
    }
    [Serializable] public struct RuntimeMethodHandle {
        public bool Equals(RuntimeMethodHandle handle) { return handle._v == _v; }
        public override bool Equals(object obj) { return obj is RuntimeMethodHandle && ((RuntimeMethodHandle)obj)._v == _v; }
        public override int GetHashCode() { return (int)_v; }
        public static bool operator ==(RuntimeMethodHandle left, RuntimeMethodHandle right) { return left._v == right._v; }
        public static bool operator !=(RuntimeMethodHandle left, RuntimeMethodHandle right) { return left._v != right._v; }

        internal IntPtr _v;
        public IntPtr Value { get { return _v; } }
        public IntPtr GetFunctionPointer() { return _v; }
    }
    [Serializable] public struct RuntimeFieldHandle {
        public bool Equals(RuntimeFieldHandle handle) { return handle._v == _v; }
        public override bool Equals(object obj) { return obj is RuntimeFieldHandle && ((RuntimeFieldHandle)obj)._v == _v; }
        public override int GetHashCode() { return (int)_v; }
        public static bool operator ==(RuntimeFieldHandle left, RuntimeFieldHandle right) { return left._v == right._v; }
        public static bool operator !=(RuntimeFieldHandle left, RuntimeFieldHandle right) { return left._v != right._v; }
 internal IntPtr _v; public IntPtr Value { get { return _v; } } }
    [Serializable] public class MarshalByRefObject {
        public virtual object InitializeLifetimeService() { return null; }
        public object GetLifetimeService() { return null; }
    }
    public interface _AppDomain { }

    [Serializable] public class WeakReference {
        internal GCHandle _h;
        bool _long;
        public WeakReference(object target) : this(target, false) { }
        public WeakReference(object target, bool trackResurrection) { _long = trackResurrection; _h = GCHandle.Alloc(target, trackResurrection ? GCHandleType.WeakTrackResurrection : GCHandleType.Weak); }
        public virtual bool IsAlive { get { return _h.Target != null; } }
        public virtual bool TrackResurrection { get { return _long; } }
        public virtual object Target { get { return _h.Target; } set { _h.Target = value; } }
        ~WeakReference() { if (_h.IsAllocated) _h.Free(); }
    }
    [Serializable] public sealed class WeakReference<T> where T : class {
        GCHandle _h;
        public WeakReference(T target) : this(target, false) { }
        public WeakReference(T target, bool trackResurrection) { _h = GCHandle.Alloc(target, trackResurrection ? GCHandleType.WeakTrackResurrection : GCHandleType.Weak); }
        public bool TryGetTarget(out T target) { target = (T)_h.Target; return target != null; }
        public void SetTarget(T target) { _h.Target = target; }
        ~WeakReference() { if (_h.IsAllocated) _h.Free(); }
    }
    public enum GCCollectionMode { Default, Forced, Optimized }
    public static class GC {
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Run();
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Runs();
        [MethodImpl(MethodImplOptions.InternalCall)] static extern long Used();
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern void SuppressFinalize(object obj);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern void ReRegisterForFinalize(object obj);
        public static void Collect() { Run(); Zh.Rt.Bury(); }
        public static void Collect(int generation) { Collect(); }
        public static void Collect(int generation, GCCollectionMode mode) { Collect(); }
        public static void Collect(int generation, GCCollectionMode mode, bool blocking) { Collect(); }
        public static int CollectionCount(int generation) { return Runs(); }
        public static long GetTotalMemory(bool forceFullCollection) { if (forceFullCollection) Collect(); return Used(); }
        public static int GetGeneration(object obj) { return MaxGeneration; }
        public static int MaxGeneration { get { return 2; } }
        public static void WaitForPendingFinalizers() { Zh.Rt.Bury(); }
        public static void KeepAlive(object obj) { }
        public static void AddMemoryPressure(long bytesAllocated) { }
        public static void RemoveMemoryPressure(long bytesAllocated) { }
    }

    [Serializable] public class Lazy<T> {
        Func<T> _make;
        T _value;
        bool _has;
        Exception _failed;
        public Lazy() : this(() => Activator.CreateInstance<T>()) { }
        public Lazy(bool isThreadSafe) : this() { } public Lazy(Threading.LazyThreadSafetyMode mode) : this() { }
        public Lazy(Func<T> valueFactory) { if (valueFactory == null) throw new ArgumentNullException("valueFactory"); _make = valueFactory; }
        public Lazy(Func<T> valueFactory, bool isThreadSafe) : this(valueFactory) { }
        public Lazy(Func<T> valueFactory, Threading.LazyThreadSafetyMode mode) : this(valueFactory) { }
        public bool IsValueCreated { get { return _has; } }
        public T Value {
            get {
                if (_has) return _value;
                lock (this) {
                    if (_has) return _value;
                    if (_failed != null) throw _failed;
                    Func<T> f = _make;
                    if (f == null) throw new InvalidOperationException("ValueFactory attempted to access the Value property of this instance.");
                    _make = null;
                    try { _value = f(); } catch (Exception e) { _failed = e; throw; }
                    _has = true;
                    return _value;
                }
            }
        }
        public override string ToString() { return _has ? Value.ToString() : "Value is not created."; }
    }
    public class Progress<T> : IProgress<T> {
        Action<T> _f;
        public Progress() { }
        public Progress(Action<T> handler) { _f = handler; }
        public event EventHandler<T> ProgressChanged;
        protected virtual void OnReport(T value) { Threading.ThreadPool.QueueUserWorkItem(o => { if (_f != null) _f(value); if (ProgressChanged != null) ProgressChanged(this, value); }); }
        void IProgress<T>.Report(T value) { OnReport(value); }
    }
    [Serializable] public struct ArraySegment<T> : IList<T> {
        public override bool Equals(object obj) { return obj is ArraySegment<T> && Equals((ArraySegment<T>)obj); }
        public bool Equals(ArraySegment<T> obj) { return obj._a == _a && obj._o == _o && obj._n == _n; }
        public override int GetHashCode() { return _a == null ? 0 : _a.GetHashCode() ^ _o ^ _n; }
        public static bool operator ==(ArraySegment<T> a, ArraySegment<T> b) { return a.Equals(b); }
        public static bool operator !=(ArraySegment<T> a, ArraySegment<T> b) { return !a.Equals(b); }

        T[] _a; int _o, _n;
        public ArraySegment(T[] array) { if (array == null) throw new ArgumentNullException("array"); _a = array; _o = 0; _n = array.Length; }
        public ArraySegment(T[] array, int offset, int count) {
            if (array == null) throw new ArgumentNullException("array");
            if (offset < 0) throw new ArgumentOutOfRangeException("offset", "Non-negative number required.");
            if (count < 0) throw new ArgumentOutOfRangeException("count", "Non-negative number required.");
            if (array.Length - offset < count) throw new ArgumentException("Offset and length were out of bounds for the array or count is greater than the number of elements from index to the end of the source collection.");
            _a = array; _o = offset; _n = count;
        }
        public T[] Array { get { return _a; } }
        public int Offset { get { return _o; } }
        public int Count { get { return _n; } }
        public T this[int i] { get { if ((uint)i >= (uint)_n) throw new ArgumentOutOfRangeException("index"); return _a[_o + i]; } set { if ((uint)i >= (uint)_n) throw new ArgumentOutOfRangeException("index"); _a[_o + i] = value; } }
        public int IndexOf(T item) { int i = System.Array.IndexOf(_a, item, _o, _n); return i < 0 ? -1 : i - _o; }
        public bool Contains(T item) { return IndexOf(item) >= 0; }
        public void CopyTo(T[] array, int index) { System.Array.Copy(_a, _o, array, index, _n); }
        bool ICollection<T>.IsReadOnly { get { return true; } }
        void ICollection<T>.Add(T item) { throw new NotSupportedException(); }
        void ICollection<T>.Clear() { throw new NotSupportedException(); }
        bool ICollection<T>.Remove(T item) { throw new NotSupportedException(); }
        void IList<T>.Insert(int i, T item) { throw new NotSupportedException(); }
        void IList<T>.RemoveAt(int i) { throw new NotSupportedException(); }
        public IEnumerator<T> GetEnumerator() { for (int i = 0; i < _n; i++) yield return _a[_o + i]; }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
    }
    [Serializable] public sealed class Version : ICloneable, IComparable, IComparable<Version>, IEquatable<Version> {
        int _a, _b, _c = -1, _d = -1;
        public Version() { }
        public Version(int major, int minor) { _a = Check(major, "major"); _b = Check(minor, "minor"); }
        public Version(int major, int minor, int build) : this(major, minor) { _c = Check(build, "build"); }
        public Version(int major, int minor, int build, int revision) : this(major, minor, build) { _d = Check(revision, "revision"); }
        public Version(string version) { Version v = Parse(version); _a = v._a; _b = v._b; _c = v._c; _d = v._d; }
        static int Check(int v, string n) { if (v < 0) throw new ArgumentOutOfRangeException(n, "Version's parameters must be greater than or equal to zero."); return v; }
        public int Major { get { return _a; } }
        public int Minor { get { return _b; } }
        public int Build { get { return _c; } }
        public int Revision { get { return _d; } }
        public short MajorRevision { get { return (short)(_d >> 16); } }
        public short MinorRevision { get { return (short)_d; } }
        public object Clone() { return MemberwiseClone(); }
        public static Version Parse(string input) {
            if (input == null) throw new ArgumentNullException("input");
            string[] p = input.Split('.');
            if (p.Length < 2 || p.Length > 4) throw new ArgumentException("Version string portion was too short or too long.", "input");
            Version v = new Version();
            for (int i = 0; i < p.Length; i++) {
                int n = int.Parse(p[i], NumberStyles.Integer, CultureInfo.InvariantCulture);
                if (n < 0) throw new ArgumentOutOfRangeException("input", "Version's parameters must be greater than or equal to zero.");
                if (i == 0) v._a = n; else if (i == 1) v._b = n; else if (i == 2) v._c = n; else v._d = n;
            }
            return v;
        }
        public static bool TryParse(string input, out Version result) {
            try { result = Parse(input); return true; } catch (Exception) { result = null; return false; }
        }
        public int CompareTo(object o) {
            if (o == null) return 1;
            Version v = o as Version;
            if (v == null) throw new ArgumentException("Object must be of type Version.");
            return CompareTo(v);
        }
        public int CompareTo(Version v) {
            if (v == null) return 1;
            return _a != v._a ? _a.CompareTo(v._a) : _b != v._b ? _b.CompareTo(v._b) : _c != v._c ? _c.CompareTo(v._c) : _d.CompareTo(v._d);
        }
        public bool Equals(Version v) { return (object)v != null && _a == v._a && _b == v._b && _c == v._c && _d == v._d; }
        public override bool Equals(object o) { return Equals(o as Version); }
        public override int GetHashCode() { return (_a & 15) << 28 | (_b & 255) << 20 | (_c & 255) << 12 | _d & 0xfff; }
        public override string ToString() { return ToString(_c < 0 ? 2 : _d < 0 ? 3 : 4); }
        public string ToString(int fieldCount) {
            string s = fieldCount > 0 ? _a.ToString() : "";
            if (fieldCount > 1) s += "." + _b;
            if (fieldCount > 2) s += "." + _c;
            if (fieldCount > 3) s += "." + _d;
            return s;
        }
        public static bool operator ==(Version a, Version b) { return (object)a == null ? (object)b == null : a.Equals(b); }
        public static bool operator !=(Version a, Version b) { return !(a == b); }
        public static bool operator <(Version a, Version b) { if ((object)a == null) throw new ArgumentNullException("v1"); return a.CompareTo(b) < 0; }
        public static bool operator <=(Version a, Version b) { if ((object)a == null) throw new ArgumentNullException("v1"); return a.CompareTo(b) <= 0; }
        public static bool operator >(Version a, Version b) { return b < a; }
        public static bool operator >=(Version a, Version b) { return b <= a; }
    }
}
