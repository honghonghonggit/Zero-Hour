// 형 정보. 본체는 표의 칸을 그대로 보여 주기만 하고(Look), 모으고 고르는 일은 여기서 한다.
using System.Collections;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;

namespace System.Reflection {
    /// 본체(core/src/il/icall.rs)가 채운다. a는 어셈블리 번호, t는 표 번호(ECMA-335 II.22), 형과 메서드는 본체의 번호다.
    static class Look {
        internal const int TypeDef = 2, Field = 4, Method = 6, Param = 8, Constant = 11, Attr = 12, EventMap = 18, Event = 20, PropMap = 21, Prop = 23, Sem = 24, Asm = 32, AsmRef = 35, Res = 40, Nested = 41, GenParam = 42, Constraint = 44;
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Cell(int a, int t, int row, int c);
        /// 여러 표 가운데 하나를 가리키는 칸을 "표 << 24 | 줄"로
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Tok(int a, int t, int row, int c);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern string Str(int a, int t, int row, int c);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern byte[] Blob(int a, int t, int row, int c);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Rows(int a, int t);
        /// 줄 row의 칸 c가 거느린 표 to의 줄들
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int[] Span(int a, int t, int row, int c, int to);
        /// 칸 c의 값이 v인 줄들(여러 표를 가리키는 칸이면 Tok 모양으로)
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int[] Where(int a, int t, int c, int v);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int TypeAt(int a, int tok, int ctx);
        /// kind 0: 어셈블리 a의 형 줄 b에 인자를 채운 것, 1: 배열, 2: b차원 배열, 3: 포인터, 4: 참조
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Make(int kind, int a, int b, int[] args);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Find(int a, string name);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern bool Casts(int from, int to);
        /// 0 어셈블리, 1 줄, 2 부모, 3 모양, 4 속의 형(또는 빈자리 번호), 5 차원(또는 메서드의 빈자리인가), 6 표시, 7 바깥 형의 줄
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Num(int type, int what);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int[] Args(int type);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int[] Ifaces(int type);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int MethodAt(int type, int row, int[] inst);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Callee(int a, int tok, int ctx);
        /// 0 형, 1 줄, 2 어셈블리, 3 표시, 4 구현 표시, 5 돌려주는 형, 6 제네릭 수
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int MNum(int method, int what);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int[] MArgs(int method, bool inst);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int FieldType(int type, int row);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int FieldRow(long h);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern long FieldId(int type, int row);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern object Get(int type, int row, object o);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern void Set(int type, int row, object o, object v);
        /// 가상 메서드면 물건의 것을 부른다. 인자의 형은 이미 맞춰 놓았다
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern object Invoke(int method, object o, object[] args);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Loaded();
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern string AsmPath(int a);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Entry(int asm);
        /// 부른 메서드. 0이면 이 함수를 부른 메서드
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Caller(int skip);
        /// 바이트를 어셈블리로 싣는다. 못 읽으면 -1
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern int Load(byte[] raw, string path);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern byte[] Resource(int a, int offset);
    }
    [Flags] public enum BindingFlags { Default = 0, IgnoreCase = 1, DeclaredOnly = 2, Instance = 4, Static = 8, Public = 16, NonPublic = 32, FlattenHierarchy = 64, InvokeMethod = 256, CreateInstance = 512, GetField = 1024, SetField = 2048, GetProperty = 4096, SetProperty = 8192, PutDispProperty = 16384, PutRefDispProperty = 32768, ExactBinding = 65536, SuppressChangeType = 131072, OptionalParamBinding = 262144, IgnoreReturn = 16777216 }
    [Flags] public enum MemberTypes { Constructor = 1, Event = 2, Field = 4, Method = 8, Property = 16, TypeInfo = 32, Custom = 64, NestedType = 128, All = 191 }
    [Flags] public enum TypeAttributes { VisibilityMask = 7, NotPublic = 0, Public = 1, NestedPublic = 2, NestedPrivate = 3, NestedFamily = 4, NestedAssembly = 5, NestedFamANDAssem = 6, NestedFamORAssem = 7, LayoutMask = 24, AutoLayout = 0, SequentialLayout = 8, ExplicitLayout = 16, ClassSemanticsMask = 32, Class = 0, Interface = 32, Abstract = 128, Sealed = 256, SpecialName = 1024, Import = 4096, Serializable = 8192, StringFormatMask = 196608, AnsiClass = 0, UnicodeClass = 65536, AutoClass = 131072, BeforeFieldInit = 1048576, RTSpecialName = 2048, HasSecurity = 262144 }
    [Flags] public enum MethodAttributes { MemberAccessMask = 7, PrivateScope = 0, Private = 1, FamANDAssem = 2, Assembly = 3, Family = 4, FamORAssem = 5, Public = 6, Static = 16, Final = 32, Virtual = 64, HideBySig = 128, CheckAccessOnOverride = 512, VtableLayoutMask = 256, ReuseSlot = 0, NewSlot = 256, Abstract = 1024, SpecialName = 2048, PinvokeImpl = 8192, UnmanagedExport = 8, RTSpecialName = 4096, HasSecurity = 16384, RequireSecObject = 32768 }
    [Flags] public enum FieldAttributes { FieldAccessMask = 7, PrivateScope = 0, Private = 1, FamANDAssem = 2, Assembly = 3, Family = 4, FamORAssem = 5, Public = 6, Static = 16, InitOnly = 32, Literal = 64, NotSerialized = 128, SpecialName = 512, PinvokeImpl = 8192, RTSpecialName = 1024, HasFieldMarshal = 4096, HasDefault = 32768, HasFieldRVA = 256 }
    [Flags] public enum PropertyAttributes { None = 0, SpecialName = 512, RTSpecialName = 1024, HasDefault = 4096 }
    [Flags] public enum EventAttributes { None = 0, SpecialName = 512, RTSpecialName = 1024 }
    [Flags] public enum ParameterAttributes { None = 0, In = 1, Out = 2, Lcid = 4, Retval = 8, Optional = 16, HasDefault = 4096, HasFieldMarshal = 8192 }
    [Flags] public enum GenericParameterAttributes { None = 0, VarianceMask = 3, Covariant = 1, Contravariant = 2, SpecialConstraintMask = 28, ReferenceTypeConstraint = 4, NotNullableValueTypeConstraint = 8, DefaultConstructorConstraint = 16 }
    [Flags] public enum MethodImplAttributes { IL = 0, Native = 1, Runtime = 3, PreserveSig = 128, InternalCall = 4096, Synchronized = 32, NoInlining = 8, AggressiveInlining = 256, NoOptimization = 64 }
    [Flags] public enum CallingConventions { Standard = 1, VarArgs = 2, Any = 3, HasThis = 32, ExplicitThis = 64 }
    [Flags] public enum PortableExecutableKinds { NotAPortableExecutableImage = 0, ILOnly = 1, Required32Bit = 2, PE32Plus = 4, Unmanaged32Bit = 8, Preferred32Bit = 16 }
    public enum ImageFileMachine { I386 = 332, IA64 = 512, AMD64 = 34404, ARM = 452 }
    public enum ProcessorArchitecture { None, MSIL, X86, IA64, Amd64, Arm }
    public delegate bool TypeFilter(Type m, object filterCriteria);
    public delegate bool MemberFilter(MemberInfo m, object filterCriteria);
    public struct ParameterModifier { bool[] _b; public ParameterModifier(int n) { _b = new bool[n]; } public bool this[int i] { get { return _b[i]; } set { _b[i] = value; } } }
    public struct InterfaceMapping { public Type InterfaceType, TargetType; public MethodInfo[] InterfaceMethods, TargetMethods; }
    public sealed unsafe class Pointer {
        void* _p; Type _t;
        public static object Box(void* ptr, Type type) { if (type == null) throw new ArgumentNullException("type"); if (!type.IsPointer) throw new ArgumentException("Type must be a Pointer.", "ptr"); Pointer p = new Pointer(); p._p = ptr; p._t = type; return p; }
        public static void* Unbox(object ptr) { Pointer p = ptr as Pointer; if (p == null) throw new ArgumentException("Type must be a Pointer.", "ptr"); return p._p; }
    }
    public class Missing { public static readonly Missing Value = new Missing(); }
    public abstract class Binder { }
    public interface ICustomAttributeProvider { object[] GetCustomAttributes(bool inherit); object[] GetCustomAttributes(Type attributeType, bool inherit); bool IsDefined(Type attributeType, bool inherit); }
    public interface IReflect { Type UnderlyingSystemType { get; } }

    /// 부를 메서드 고르기. 인자를 가장 좁게 받는 것을 고르고, 값을 그 형으로 바꿔 놓는다.
    static class Pick {
        static int Rank(TypeCode c) { return c == TypeCode.Char ? 3 : (int)c; }
        /// 0 안 맞음, 1 넓혀서 맞음, 2 그대로 맞음
        internal static int Fit(Type have, Type want) {
            if (want.IsByRef) want = want.GetElementType();
            if (have == null) return !want.IsValueType || Nullable.GetUnderlyingType(want) != null ? 1 : 0;
            if (have == want) return 2;
            if (want.IsAssignableFrom(have)) return 1;
            Type u = Nullable.GetUnderlyingType(want);
            if (u != null) return Fit(have, u);
            if (have.IsPrimitive && want.IsPrimitive) {
                TypeCode a = Type.GetTypeCode(have), b = Type.GetTypeCode(want);
                if (a < TypeCode.Char || b < TypeCode.Char || b == TypeCode.Char) return 0;
                bool signed = a == TypeCode.SByte || a == TypeCode.Int16 || a == TypeCode.Int32 || a == TypeCode.Int64, us = b == TypeCode.Byte || b == TypeCode.UInt16 || b == TypeCode.UInt32 || b == TypeCode.UInt64;
                if (signed && us || a >= TypeCode.Single && b < a) return 0;
                if (a == TypeCode.Char) return b >= TypeCode.UInt16 ? 1 : 0;
                return b > a && !(a == TypeCode.Byte && b == TypeCode.SByte) ? 1 : 0;
            }
            return 0;
        }
        internal static MethodBase By(MethodBase[] all, ref object[] args) {
            MethodBase best = null; int score = -1;
            ParameterInfo[] bp = null;
            foreach (MethodBase m in all) {
                ParameterInfo[] p = m.GetParameters();
                if (p.Length != args.Length) continue;
                int s = 0;
                for (int i = 0; i < p.Length && s >= 0; i++) { int f = Fit(args[i] == null ? null : args[i].GetType(), p[i].ParameterType); s = f == 0 ? -1 : s + f; }
                if (s > score || s == score && s >= 0 && Closer(p, bp)) { best = m; score = s; bp = p; }
            }
            if (best == null && args.Length > 0 || best == null)
                foreach (MethodBase m in all) {
                    // params로 묶는 메서드
                    ParameterInfo[] p = m.GetParameters();
                    if (p.Length == 0 || args.Length < p.Length - 1 || !p[p.Length - 1].IsDefined(typeof(ParamArrayAttribute), false)) continue;
                    Type e = p[p.Length - 1].ParameterType.GetElementType();
                    bool ok = true;
                    for (int i = 0; i < args.Length && ok; i++) ok = Fit(args[i] == null ? null : args[i].GetType(), i < p.Length - 1 ? p[i].ParameterType : e) != 0;
                    if (!ok) continue;
                    object[] a = new object[p.Length];
                    Array.Copy(args, a, p.Length - 1);
                    Array rest = Array.CreateInstance(e, args.Length - p.Length + 1);
                    for (int i = 0; i < rest.Length; i++) rest.SetValue(args[p.Length - 1 + i], i);
                    a[p.Length - 1] = rest;
                    args = a;
                    return m;
                }
            return best;
        }
        static bool Closer(ParameterInfo[] a, ParameterInfo[] b) { bool any = false; for (int i = 0; i < a.Length; i++) { Type x = a[i].ParameterType, y = b[i].ParameterType; if (x == y) continue; if (!y.IsAssignableFrom(x) && Fit(x, y) == 0) return false; any = true; } return any; }
        internal static bool Same(ParameterInfo[] p, Type[] t) { if (p.Length != t.Length) return false; for (int i = 0; i < t.Length; i++) if (p[i].ParameterType != t[i]) return false; return true; }
        internal static T ByTypes<T>(List<T> all, Type[] t) where T : MethodBase {
            foreach (T m in all) if (Same(m.GetParameters(), t)) return m;
            T best = null;
            foreach (T m in all) {
                ParameterInfo[] p = m.GetParameters();
                if (p.Length != t.Length) continue;
                bool ok = true;
                for (int i = 0; i < t.Length && ok; i++) ok = Fit(t[i], p[i].ParameterType) != 0;
                if (ok && (best == null || Closer(p, best.GetParameters()))) best = m;
            }
            return best;
        }
        internal static object Fix(object v, Type want) {
            if (want.IsByRef) want = want.GetElementType();
            if (v == null) return want.IsValueType && Nullable.GetUnderlyingType(want) == null ? RuntimeHelpers.GetUninitializedObject(want) : null;
            Type have = v.GetType();
            if (have == want || want.IsAssignableFrom(have)) return v;
            Type u = Nullable.GetUnderlyingType(want) ?? want;
            if (u == have) return v;
            if (u.IsEnum && have == u.GetEnumUnderlyingType()) return Enum.ToObject(u, v);
            if (have.IsEnum && u == have.GetEnumUnderlyingType()) return Convert.ChangeType(v, u, CultureInfo.InvariantCulture);
            if (Fit(have, u) == 0) throw new ArgumentException("Object of type '" + have + "' cannot be converted to type '" + want + "'.");
            return Convert.ChangeType(v, u, CultureInfo.InvariantCulture);
        }
    }

    /// 이름표(attribute)와 상수의 값 읽기
    sealed class Values {
        byte[] _b; int _i; int _a;
        internal Values(int a, byte[] b) { _a = a; _b = b; }
        long Int(int n) { long v = 0; for (int i = 0; i < n; i++) v |= (long)_b[_i++] << 8 * i; return v; }
        int Num() { int c = _b[_i++]; if (c < 0x80) return c; if (c < 0xc0) return (c & 63) << 8 | _b[_i++]; c = (c & 31) << 24 | _b[_i] << 16 | _b[_i + 1] << 8 | _b[_i + 2]; _i += 3; return c; }
        string Text() { if (_b[_i] == 0xff) { _i++; return null; } int n = Num(); string s = Encoding.UTF8.GetString(_b, _i, n); _i += n; return s; }
        internal object Read(Type t) {
            if (t == typeof(object)) return Read(Tag());
            if (t == typeof(string)) return Text();
            if (t == typeof(Type)) { string s = Text(); return s == null ? null : Type.Named(s, _a, true, false); }
            if (t.IsArray) { int n = (int)Int(4); if (n == -1) return null; Array r = Array.CreateInstance(t.GetElementType(), n); for (int i = 0; i < n; i++) r.SetValue(Read(t.GetElementType()), i); return r; }
            if (t.IsEnum) return Enum.ToObject(t, Read(t.GetEnumUnderlyingType()));
            switch (Type.GetTypeCode(t)) {
                case TypeCode.Boolean: return Int(1) != 0;
                case TypeCode.Char: return (char)Int(2);
                case TypeCode.SByte: return (sbyte)Int(1);
                case TypeCode.Byte: return (byte)Int(1);
                case TypeCode.Int16: return (short)Int(2);
                case TypeCode.UInt16: return (ushort)Int(2);
                case TypeCode.Int32: return (int)Int(4);
                case TypeCode.UInt32: return (uint)Int(4);
                case TypeCode.Int64: return Int(8);
                case TypeCode.UInt64: return (ulong)Int(8);
                case TypeCode.Single: { int v = (int)Int(4); return BitConverter.ToSingle(BitConverter.GetBytes(v), 0); }
                case TypeCode.Double: return BitConverter.Int64BitsToDouble(Int(8));
            }
            throw new BadImageFormatException();
        }
        static readonly Type[] Simple = { typeof(bool), typeof(char), typeof(sbyte), typeof(byte), typeof(short), typeof(ushort), typeof(int), typeof(uint), typeof(long), typeof(ulong), typeof(float), typeof(double), typeof(string) };
        Type Tag() { int c = _b[_i++]; if (c >= 2 && c <= 14) return Simple[c - 2]; if (c == 0x50) return typeof(Type); if (c == 0x51) return typeof(object); if (c == 0x1d) return Tag().MakeArrayType(); if (c == 0x55) return Type.Named(Text(), _a, true, false); throw new BadImageFormatException(); }
        internal static object Constant(int a, int tok) {
            int[] r = Look.Where(a, Look.Constant, 1, tok);
            if (r.Length == 0) return DBNull.Value;
            int k = Look.Cell(a, Look.Constant, r[0], 0) & 255;
            byte[] b = Look.Blob(a, Look.Constant, r[0], 2);
            if (k == 0x12) return null;
            if (k == 14) return Encoding.Unicode.GetString(b);
            return new Values(a, b).Read(Simple[k - 2]);
        }
        /// 이름표 하나의 생성자 인자와, 이름을 대고 준 값들
        internal static List<KeyValuePair<MemberInfo, object>> Parts(int a, int r, ConstructorInfo c, out object[] args) {
            Type t = c.DeclaringType;
            Values v = new Values(a, Look.Blob(a, Look.Attr, r, 2));
            v._i = 2;
            ParameterInfo[] p = c.GetParameters();
            args = new object[p.Length];
            for (int i = 0; i < p.Length; i++) args[i] = v.Read(p[i].ParameterType);
            List<KeyValuePair<MemberInfo, object>> l = new List<KeyValuePair<MemberInfo, object>>();
            int n = v._b.Length >= v._i + 2 ? (int)v.Int(2) : 0;
            while (n-- > 0) {
                int kind = v._b[v._i++];
                Type vt = v.Tag();
                string name = v.Text();
                object x = v.Read(vt);
                l.Add(new KeyValuePair<MemberInfo, object>(kind == 0x53 ? (MemberInfo)t.GetField(name) : t.GetProperty(name), x));
            }
            return l;
        }
        internal static IList<CustomAttributeData> Data(int a, int tok) {
            List<CustomAttributeData> l = new List<CustomAttributeData>();
            foreach (int r in Look.Where(a, Look.Attr, 0, tok)) { int m = Look.Callee(a, Look.Tok(a, Look.Attr, r, 1), 0); if (m != 0) l.Add(new CustomAttributeData(a, r, (ConstructorInfo)MethodBase.Of(m))); }
            return l;
        }
        /// 표의 한 줄에 붙은 이름표 가운데 want의 것들을 만든다
        internal static void Attributes(int a, int tok, Type want, List<object> to) {
            foreach (int r in Look.Where(a, Look.Attr, 0, tok)) {
                int m = Look.Callee(a, Look.Tok(a, Look.Attr, r, 1), 0);
                if (m == 0) continue;
                ConstructorInfo c = (ConstructorInfo)MethodBase.Of(m);
                Type t = c.DeclaringType;
                if (want != null && !want.IsAssignableFrom(t)) continue;
                object[] args;
                List<KeyValuePair<MemberInfo, object>> named = Parts(a, r, c, out args);
                object o = c.Invoke(args);
                foreach (KeyValuePair<MemberInfo, object> x in named) if (x.Key is FieldInfo) ((FieldInfo)x.Key).SetValue(o, x.Value); else ((PropertyInfo)x.Key).SetValue(o, x.Value, null);
                to.Add(o);
            }
        }
        internal static object[] Pack(List<object> l, Type want) { object[] r = want == null || want.IsValueType || want.ContainsGenericParameters ? new object[l.Count] : (object[])Array.CreateInstance(want, l.Count); for (int i = 0; i < r.Length; i++) r[i] = l[i]; return r; }
        internal static bool Any(int a, int tok, Type want) { foreach (int r in Look.Where(a, Look.Attr, 0, tok)) { int m = Look.Callee(a, Look.Tok(a, Look.Attr, r, 1), 0); if (m != 0 && want.IsAssignableFrom(Type.Of(Look.MNum(m, 0)))) return true; } return false; }
    }

    [Serializable] public abstract class MemberInfo : ICustomAttributeProvider {
        public abstract string Name { get; }
        public abstract Type DeclaringType { get; }
        public virtual Type ReflectedType { get { return DeclaringType; } }
        public abstract MemberTypes MemberType { get; }
        internal abstract int At { get; }     // 어셈블리
        internal abstract int Token { get; }  // 표 << 24 | 줄
        internal virtual MemberInfo Up { get { return null; } }
        public virtual int MetadataToken { get { return Token; } }
        public virtual Module Module { get { return Assembly.Of(At).ManifestModule; } }
        public virtual object[] GetCustomAttributes(bool inherit) { return GetCustomAttributes(null, inherit); }
        public virtual object[] GetCustomAttributes(Type attributeType, bool inherit) {
            List<object> l = new List<object>();
            for (MemberInfo m = this; m != null; m = inherit ? m.Up : null) if ((m.Token & 0xffffff) != 0) Values.Attributes(m.At, m.Token, attributeType, l);
            return Values.Pack(l, attributeType);
        }
        public virtual bool IsDefined(Type attributeType, bool inherit) { if (attributeType == null) throw new ArgumentNullException("attributeType"); for (MemberInfo m = this; m != null; m = inherit ? m.Up : null) if ((m.Token & 0xffffff) != 0 && Values.Any(m.At, m.Token, attributeType)) return true; return false; }
        public IEnumerable<CustomAttributeData> CustomAttributes { get { return GetCustomAttributesData(); } }
        public virtual IList<CustomAttributeData> GetCustomAttributesData() { return Values.Data(At, Token); }
        public static bool operator ==(MemberInfo a, MemberInfo b) { return (object)a == b; }
        public static bool operator !=(MemberInfo a, MemberInfo b) { return (object)a != b; }
        public override bool Equals(object o) { return (object)this == o; }
        public override int GetHashCode() { return base.GetHashCode(); }
    }
    /// 이름표를 만들지 않고 적힌 대로만 본 것
    [Serializable] public class CustomAttributeData {
        public static IList<CustomAttributeData> GetCustomAttributes(Module target) { return target.GetCustomAttributesData(); }

        ConstructorInfo _c; IList<CustomAttributeTypedArgument> _args; IList<CustomAttributeNamedArgument> _named;
        protected CustomAttributeData() { }
        internal CustomAttributeData(int a, int row, ConstructorInfo c) {
            _c = c;
            object[] v;
            List<KeyValuePair<MemberInfo, object>> n = Values.Parts(a, row, c, out v);
            ParameterInfo[] p = c.GetParameters();
            _args = new List<CustomAttributeTypedArgument>(); _named = new List<CustomAttributeNamedArgument>();
            for (int i = 0; i < v.Length; i++) _args.Add(new CustomAttributeTypedArgument(p[i].ParameterType, v[i]));
            foreach (KeyValuePair<MemberInfo, object> x in n) _named.Add(new CustomAttributeNamedArgument(x.Key, x.Value));
        }
        public Type AttributeType { get { return _c.DeclaringType; } }
        public virtual ConstructorInfo Constructor { get { return _c; } }
        public virtual IList<CustomAttributeTypedArgument> ConstructorArguments { get { return _args; } }
        public virtual IList<CustomAttributeNamedArgument> NamedArguments { get { return _named; } }
        public static IList<CustomAttributeData> GetCustomAttributes(MemberInfo target) { if (target == null) throw new ArgumentNullException("target"); return target.GetCustomAttributesData(); }
        public static IList<CustomAttributeData> GetCustomAttributes(Assembly target) { if (target == null) throw new ArgumentNullException("target"); return target.GetCustomAttributesData(); }
        public static IList<CustomAttributeData> GetCustomAttributes(ParameterInfo target) { if (target == null) throw new ArgumentNullException("target"); return target.GetCustomAttributesData(); }
        public override string ToString() {
            StringBuilder b = new StringBuilder("[").Append(_c.DeclaringType.FullName).Append('(');
            int n = 0;
            foreach (CustomAttributeTypedArgument a in _args) b.Append(n++ > 0 ? ", " : "").Append(a);
            foreach (CustomAttributeNamedArgument a in _named) b.Append(n++ > 0 ? ", " : "").Append(a);
            return b.Append(")]").ToString();
        }
    }
    [Serializable] public struct CustomAttributeTypedArgument {
        Type _t; object _v;
        public CustomAttributeTypedArgument(Type argumentType, object value) {
            if (argumentType == null) throw new ArgumentNullException("argumentType");
            _t = argumentType; _v = value;
            Array a = value as Array;
            if (a != null) { Type e = _t.IsArray ? _t.GetElementType() : a.GetType().GetElementType(); List<CustomAttributeTypedArgument> l = new List<CustomAttributeTypedArgument>(); foreach (object o in a) l.Add(new CustomAttributeTypedArgument(e, o)); _v = new ReadOnlyCollection<CustomAttributeTypedArgument>(l); }
            else if (value != null && (_t == typeof(object) || value.GetType().IsEnum)) { _t = value is Type ? typeof(Type) : value.GetType(); if (_t.IsEnum) _v = Convert.ChangeType(value, _t.GetEnumUnderlyingType(), CultureInfo.InvariantCulture); }
        }
        public CustomAttributeTypedArgument(object value) : this(value.GetType(), value) { }
        public Type ArgumentType { get { return _t; } }
        public object Value { get { return _v; } }
        public override string ToString() { return Say(false); }
        internal string Say(bool typed) {
            if (_t == null) return base.ToString();
            if (_t.IsEnum) return string.Format(CultureInfo.CurrentCulture, typed ? "{0}" : "({1}){0}", _v, _t.FullName);
            if (_v == null) return string.Format(CultureInfo.CurrentCulture, typed ? "null" : "({0})null", _t.Name);
            if (_t == typeof(string)) return "\"" + _v + "\"";
            if (_t == typeof(char)) return "'" + _v + "'";
            if (_t == typeof(Type)) return "typeof(" + ((Type)_v).FullName + ")";
            if (_t.IsArray) { IList<CustomAttributeTypedArgument> l = (IList<CustomAttributeTypedArgument>)_v; StringBuilder b = new StringBuilder("new ").Append(_t.GetElementType().FullName).Append('[').Append(l.Count).Append("] { "); for (int i = 0; i < l.Count; i++) b.Append(i > 0 ? ", " : "").Append(l[i].Say(_t.GetElementType() != typeof(object))); return b.Append(" }").ToString(); }
            return string.Format(CultureInfo.CurrentCulture, typed ? "{0}" : "({1}){0}", _v, _t.Name);
        }
        public override int GetHashCode() { return base.GetHashCode(); }
        public override bool Equals(object obj) { return obj is CustomAttributeTypedArgument && ((CustomAttributeTypedArgument)obj)._t == _t && Equals(((CustomAttributeTypedArgument)obj)._v, _v); }
        public static bool operator ==(CustomAttributeTypedArgument left, CustomAttributeTypedArgument right) { return left.Equals(right); }
        public static bool operator !=(CustomAttributeTypedArgument left, CustomAttributeTypedArgument right) { return !left.Equals(right); }
    }
    [Serializable] public struct CustomAttributeNamedArgument {
        MemberInfo _m; CustomAttributeTypedArgument _v;
        public CustomAttributeNamedArgument(MemberInfo memberInfo, object value) { if (memberInfo == null) throw new ArgumentNullException("memberInfo"); _m = memberInfo; FieldInfo f = memberInfo as FieldInfo; _v = new CustomAttributeTypedArgument(f != null ? f.FieldType : ((PropertyInfo)memberInfo).PropertyType, value); }
        public CustomAttributeNamedArgument(MemberInfo memberInfo, CustomAttributeTypedArgument typedArgument) { if (memberInfo == null) throw new ArgumentNullException("memberInfo"); _m = memberInfo; _v = typedArgument; }
        public MemberInfo MemberInfo { get { return _m; } }
        public CustomAttributeTypedArgument TypedValue { get { return _v; } }
        public string MemberName { get { return _m.Name; } }
        public bool IsField { get { return _m is FieldInfo; } }
        public override string ToString() { return _m == null ? base.ToString() : _m.Name + " = " + _v.Say(_v.ArgumentType != typeof(object)); }
        public override int GetHashCode() { return base.GetHashCode(); }
        public override bool Equals(object obj) { return obj is CustomAttributeNamedArgument && ((CustomAttributeNamedArgument)obj)._m == _m && ((CustomAttributeNamedArgument)obj)._v == _v; }
        public static bool operator ==(CustomAttributeNamedArgument left, CustomAttributeNamedArgument right) { return left.Equals(right); }
        public static bool operator !=(CustomAttributeNamedArgument left, CustomAttributeNamedArgument right) { return !left.Equals(right); }
    }
    public static class CustomAttributeExtensions {
        public static Attribute GetCustomAttribute(this Assembly element, Type attributeType) { return Attribute.GetCustomAttribute(element, attributeType); }
        public static IEnumerable<Attribute> GetCustomAttributes(this Assembly element) { return Attribute.GetCustomAttributes(element); }
        public static IEnumerable<Attribute> GetCustomAttributes(this Assembly element, Type attributeType) { return Attribute.GetCustomAttributes(element, attributeType); }
        public static IEnumerable<T> GetCustomAttributes<T>(this Assembly element) where T : Attribute { return (T[])element.GetCustomAttributes(typeof(T), false); }
        public static bool IsDefined(this Assembly element, Type attributeType) { return element.IsDefined(attributeType, false); }
        public static Attribute GetCustomAttribute(this Module element, Type attributeType) { return Attribute.GetCustomAttribute(element, attributeType); }
        public static T GetCustomAttribute<T>(this Module element) where T : Attribute { return (T)Attribute.GetCustomAttribute(element, typeof(T)); }
        public static IEnumerable<Attribute> GetCustomAttributes(this Module element) { return Attribute.GetCustomAttributes(element); }
        public static IEnumerable<Attribute> GetCustomAttributes(this Module element, Type attributeType) { return Attribute.GetCustomAttributes(element, attributeType); }
        public static IEnumerable<T> GetCustomAttributes<T>(this Module element) where T : Attribute { return (T[])element.GetCustomAttributes(typeof(T), false); }
        public static bool IsDefined(this Module element, Type attributeType) { return element.IsDefined(attributeType, false); }
        public static Attribute GetCustomAttribute(this MemberInfo element, Type attributeType, bool inherit) { return Attribute.GetCustomAttribute(element, attributeType, inherit); }
        public static IEnumerable<Attribute> GetCustomAttributes(this MemberInfo element, bool inherit) { return Attribute.GetCustomAttributes(element, inherit); }
        public static IEnumerable<Attribute> GetCustomAttributes(this MemberInfo element, Type attributeType) { return Attribute.GetCustomAttributes(element, attributeType); }
        public static IEnumerable<Attribute> GetCustomAttributes(this MemberInfo element, Type attributeType, bool inherit) { return Attribute.GetCustomAttributes(element, attributeType, inherit); }
        public static bool IsDefined(this MemberInfo element, Type attributeType, bool inherit) { return element.IsDefined(attributeType, inherit); }
        public static Attribute GetCustomAttribute(this ParameterInfo element, Type attributeType) { return Attribute.GetCustomAttribute(element, attributeType); }
        public static Attribute GetCustomAttribute(this ParameterInfo element, Type attributeType, bool inherit) { return Attribute.GetCustomAttribute(element, attributeType, inherit); }
        public static T GetCustomAttribute<T>(this ParameterInfo element, bool inherit) where T : Attribute { return (T)Attribute.GetCustomAttribute(element, typeof(T), inherit); }
        public static IEnumerable<Attribute> GetCustomAttributes(this ParameterInfo element) { return Attribute.GetCustomAttributes(element); }
        public static IEnumerable<Attribute> GetCustomAttributes(this ParameterInfo element, bool inherit) { return Attribute.GetCustomAttributes(element, inherit); }
        public static IEnumerable<Attribute> GetCustomAttributes(this ParameterInfo element, Type attributeType) { return Attribute.GetCustomAttributes(element, attributeType); }
        public static IEnumerable<Attribute> GetCustomAttributes(this ParameterInfo element, Type attributeType, bool inherit) { return Attribute.GetCustomAttributes(element, attributeType, inherit); }
        public static IEnumerable<T> GetCustomAttributes<T>(this ParameterInfo element) where T : Attribute { return (T[])element.GetCustomAttributes(typeof(T), true); }
        public static IEnumerable<T> GetCustomAttributes<T>(this ParameterInfo element, bool inherit) where T : Attribute { return (T[])element.GetCustomAttributes(typeof(T), inherit); }
        public static bool IsDefined(this ParameterInfo element, Type attributeType) { return element.IsDefined(attributeType, true); }
        public static bool IsDefined(this ParameterInfo element, Type attributeType, bool inherit) { return element.IsDefined(attributeType, inherit); }

        public static T GetCustomAttribute<T>(this MemberInfo m) where T : Attribute { return GetCustomAttribute<T>(m, true); }
        public static T GetCustomAttribute<T>(this MemberInfo m, bool inherit) where T : Attribute { return (T)Attribute.GetCustomAttribute(m, typeof(T), inherit); }
        public static Attribute GetCustomAttribute(this MemberInfo m, Type t) { return Attribute.GetCustomAttribute(m, t, true); }
        public static T GetCustomAttribute<T>(this Assembly a) where T : Attribute { return (T)Attribute.GetCustomAttribute(a, typeof(T)); }
        public static T GetCustomAttribute<T>(this ParameterInfo p) where T : Attribute { object[] a = p.GetCustomAttributes(typeof(T), true); return a.Length == 0 ? null : (T)a[0]; }
        public static IEnumerable<T> GetCustomAttributes<T>(this MemberInfo m) where T : Attribute { return (T[])m.GetCustomAttributes(typeof(T), true); }
        public static IEnumerable<T> GetCustomAttributes<T>(this MemberInfo m, bool inherit) where T : Attribute { return (T[])m.GetCustomAttributes(typeof(T), inherit); }
        public static IEnumerable<Attribute> GetCustomAttributes(this MemberInfo m) { return Attribute.GetCustomAttributes(m); }
        public static bool IsDefined(this MemberInfo m, Type t) { return m.IsDefined(t, true); }
    }
    public static class IntrospectionExtensions { public static TypeInfo GetTypeInfo(this Type t) { return (TypeInfo)t; } }

    [Serializable] public abstract class MethodBase : MemberInfo {
        public virtual bool IsSecurityCritical { get { return true; } }
        public virtual bool IsSecuritySafeCritical { get { return false; } }
        public virtual bool IsSecurityTransparent { get { return false; } }

        public static bool operator ==(MethodBase left, MethodBase right) { return ReferenceEquals(left, null) ? ReferenceEquals(right, null) : left.Equals(right); }
        public static bool operator !=(MethodBase left, MethodBase right) { return !(left == right); }
        internal int _id; ParameterInfo[] _p;
        static Dictionary<int, MethodBase> _all = new Dictionary<int, MethodBase>();
        internal static MethodBase Of(int id) {
            if (id == 0) return null;
            lock (_all) {
                MethodBase m;
                if (_all.TryGetValue(id, out m)) return m;
                string n = Look.Str(Look.MNum(id, 2), Look.Method, Look.MNum(id, 1), 3);
                m = n == ".ctor" || n == ".cctor" ? new RuntimeConstructorInfo() : (MethodBase)new RuntimeMethodInfo();
                m._id = id;
                return _all[id] = m;
            }
        }
        internal int N(int what) { return Look.MNum(_id, what); }
        internal override int At { get { return N(2); } }
        internal override int Token { get { return Look.Method << 24 | N(1); } }
        public override string Name { get { return Look.Str(At, Look.Method, N(1), 3); } }
        public override Type DeclaringType { get { return Type.Of(N(0)); } }
        public virtual MethodAttributes Attributes { get { return (MethodAttributes)N(3); } }
        public virtual MethodImplAttributes GetMethodImplementationFlags() { return (MethodImplAttributes)N(4); }
        public MethodImplAttributes MethodImplementationFlags { get { return GetMethodImplementationFlags(); } }
        public virtual CallingConventions CallingConvention { get { return IsStatic ? CallingConventions.Standard : CallingConventions.Standard | CallingConventions.HasThis; } }
        public virtual RuntimeMethodHandle MethodHandle { get { RuntimeMethodHandle h; h._v = (IntPtr)_id; return h; } }
        MethodAttributes See { get { return Attributes & MethodAttributes.MemberAccessMask; } }
        public bool IsPublic { get { return See == MethodAttributes.Public; } }
        public bool IsPrivate { get { return See == MethodAttributes.Private; } }
        public bool IsFamily { get { return See == MethodAttributes.Family; } }
        public bool IsAssembly { get { return See == MethodAttributes.Assembly; } }
        public bool IsFamilyOrAssembly { get { return See == MethodAttributes.FamORAssem; } }
        public bool IsFamilyAndAssembly { get { return See == MethodAttributes.FamANDAssem; } }
        public bool IsStatic { get { return (Attributes & MethodAttributes.Static) != 0; } }
        public bool IsVirtual { get { return (Attributes & MethodAttributes.Virtual) != 0; } }
        public bool IsAbstract { get { return (Attributes & MethodAttributes.Abstract) != 0; } }
        public bool IsFinal { get { return (Attributes & MethodAttributes.Final) != 0; } }
        public bool IsHideBySig { get { return (Attributes & MethodAttributes.HideBySig) != 0; } }
        public bool IsSpecialName { get { return (Attributes & MethodAttributes.SpecialName) != 0; } }
        public bool IsConstructor { get { return this is ConstructorInfo && !IsStatic; } }
        public virtual bool IsGenericMethod { get { return N(6) > 0; } }
        public virtual bool IsGenericMethodDefinition { get { return N(6) > 0 && Look.MArgs(_id, true).Length == 0; } }
        public virtual bool ContainsGenericParameters { get { return IsGenericMethodDefinition || DeclaringType.ContainsGenericParameters; } }
        public virtual Type[] GetGenericArguments() { int n = N(6); int[] a = Look.MArgs(_id, true); Type[] r = new Type[n]; for (int i = 0; i < n; i++) r[i] = a.Length > 0 ? Type.Of(a[i]) : Type.Open(this, i); return r; }
        public virtual ParameterInfo[] GetParameters() {
            if (_p == null) { int[] a = Look.MArgs(_id, false); _p = new ParameterInfo[a.Length]; for (int i = 0; i < a.Length; i++) _p[i] = new ParameterInfo(this, i, Type.In(a[i], this)); }
            return (ParameterInfo[])_p.Clone();
        }
        public static MethodBase GetMethodFromHandle(RuntimeMethodHandle handle) { return Of((int)handle._v); }
        public static MethodBase GetMethodFromHandle(RuntimeMethodHandle handle, RuntimeTypeHandle declaringType) { return Of((int)handle._v); }
        [MethodImpl(MethodImplOptions.NoInlining)] public static MethodBase GetCurrentMethod() { return Of(Look.Caller(1)); }
        public virtual MethodBody GetMethodBody() { return null; }
        public object Invoke(object obj, object[] parameters) { return Invoke(obj, BindingFlags.Default, null, parameters, null); }
        public virtual object Invoke(object obj, BindingFlags invokeAttr, Binder binder, object[] parameters, CultureInfo culture) {
            ParameterInfo[] p = GetParameters();
            Type t = DeclaringType;
            if (ContainsGenericParameters) throw new InvalidOperationException("Late bound operations cannot be performed on types or methods for which ContainsGenericParameters is true.");
            if (!IsStatic && !(this is ConstructorInfo)) {
                if (obj == null) throw new TargetException("Non-static method requires a target.");
                if (!t.IsInstanceOfType(obj)) throw new TargetException("Object does not match target type.");
            }
            int n = parameters == null ? 0 : parameters.Length;
            if (n != p.Length) throw new TargetParameterCountException("Parameter count mismatch.");
            object[] a = new object[n];
            for (int i = 0; i < n; i++) a[i] = parameters[i] == Missing.Value && p[i].HasDefaultValue ? p[i].DefaultValue : Pick.Fix(parameters[i], p[i].ParameterType);
            object r;
            try { r = Look.Invoke(_id, obj, a); }
            catch (Exception e) { throw new TargetInvocationException(e); }
            for (int i = 0; i < n; i++) if (p[i].ParameterType.IsByRef) parameters[i] = a[i];
            return r;
        }
        internal string Sig() { StringBuilder b = new StringBuilder(); if (IsGenericMethod) { b.Append('['); Type[] g = GetGenericArguments(); for (int i = 0; i < g.Length; i++) b.Append(i > 0 ? "," : "").Append(g[i]); b.Append(']'); } b.Append('('); ParameterInfo[] p = GetParameters(); for (int i = 0; i < p.Length; i++) b.Append(i > 0 ? ", " : "").Append(p[i].ParameterType.Short()); return b.Append(')').ToString(); }
    }
    public class MethodBody { protected MethodBody() { } public virtual IList<LocalVariableInfo> LocalVariables { get; internal set; } public virtual IList<ExceptionHandlingClause> ExceptionHandlingClauses { get; internal set; } public virtual int LocalSignatureMetadataToken { get { return 0; } } public virtual int MaxStackSize { get; internal set; } public virtual bool InitLocals { get { return true; } } public virtual byte[] GetILAsByteArray() { return null; } }
    [Serializable] public abstract class ConstructorInfo : MethodBase {
        public virtual object Invoke(BindingFlags invokeAttr, Binder binder, object[] parameters, CultureInfo culture) { if ((invokeAttr & (BindingFlags)0x2000000) == 0) return Invoke(parameters); try { return Invoke(parameters); } catch (TargetInvocationException e) { throw e.InnerException; } }

        public static bool operator ==(ConstructorInfo left, ConstructorInfo right) { return ReferenceEquals(left, null) ? ReferenceEquals(right, null) : left.Equals(right); }
        public static bool operator !=(ConstructorInfo left, ConstructorInfo right) { return !(left == right); }
        public static readonly string ConstructorName = ".ctor", TypeConstructorName = ".cctor";
        public override MemberTypes MemberType { get { return MemberTypes.Constructor; } }
        public object Invoke(object[] parameters) {
            Type t = DeclaringType;
            if (t.IsAbstract) throw new MemberAccessException("Cannot create an abstract class.");
            // 글자의 생성자는 새 글자를 돌려주는 정적 메서드다
            if (t == typeof(string)) return typeof(string).GetMethod("Ctor", BindingFlags.Static | BindingFlags.NonPublic, null, Type.TypesOf(GetParameters()), null).Invoke(null, parameters);
            object o = RuntimeHelpers.GetUninitializedObject(t);
            base.Invoke(o, parameters);
            return o;
        }
        public override string ToString() { return "Void " + Name + Sig(); }
    }
    sealed class RuntimeConstructorInfo : ConstructorInfo { }
    [Serializable] public abstract class MethodInfo : MethodBase {
        public static bool operator ==(MethodInfo left, MethodInfo right) { return ReferenceEquals(left, null) ? ReferenceEquals(right, null) : left.Equals(right); }
        public static bool operator !=(MethodInfo left, MethodInfo right) { return !(left == right); }
        public override MemberTypes MemberType { get { return MemberTypes.Method; } }
        public virtual Type ReturnType { get { return Type.In(N(5), this); } }
        public virtual ParameterInfo ReturnParameter { get { return new ParameterInfo(this, -1, ReturnType); } }
        public virtual ICustomAttributeProvider ReturnTypeCustomAttributes { get { return ReturnParameter; } }
        public virtual MethodInfo GetGenericMethodDefinition() { if (!IsGenericMethod) throw new InvalidOperationException(); return (MethodInfo)Of(Look.MethodAt(N(0), N(1), new int[0])); }
        public virtual MethodInfo MakeGenericMethod(params Type[] typeArguments) {
            if (!IsGenericMethodDefinition) throw new InvalidOperationException(this + " is not a GenericMethodDefinition. MakeGenericMethod may only be called on a method for which MethodBase.IsGenericMethodDefinition is true.");
            if (typeArguments.Length != N(6)) throw new ArgumentException("The number of generic arguments provided doesn't equal the arity of the generic method definition.");
            foreach (Type t in typeArguments) if (t is Emit.Unbaked) return new Emit.MethodInst(this, typeArguments);
            return (MethodInfo)Of(Look.MethodAt(N(0), N(1), Type.Ids(typeArguments)));
        }
        internal override MemberInfo Up { get { if (!IsVirtual) return null; for (Type t = DeclaringType.BaseType; t != null; t = t.BaseType) foreach (MethodInfo m in t.Declared<MethodInfo>()) if (m.IsVirtual && m.Name == Name && Pick.Same(m.GetParameters(), Type.TypesOf(GetParameters()))) return m; return null; } }
        public virtual MethodInfo GetBaseDefinition() { MethodInfo m = this; if (_id == 0) return this; while ((m.Attributes & MethodAttributes.NewSlot) == 0) { MethodInfo u = (MethodInfo)m.Up; if (u == null) break; m = u; } return m; }
        public virtual Delegate CreateDelegate(Type delegateType) { return Delegate.CreateDelegate(delegateType, this); }
        public virtual Delegate CreateDelegate(Type delegateType, object target) { return Delegate.CreateDelegate(delegateType, target, this); }
        public override string ToString() { return ReturnType.Short() + " " + Name + Sig(); }
    }
    sealed class RuntimeMethodInfo : MethodInfo { }
    [Serializable] public class ParameterInfo : ICustomAttributeProvider {
        public IEnumerable<CustomAttributeData> CustomAttributes { get { return GetCustomAttributesData(); } }
        public virtual IList<CustomAttributeData> GetCustomAttributesData() { return _row == 0 ? new List<CustomAttributeData>() : Values.Data(_m.At, Look.Param << 24 | _row); }
        public virtual int MetadataToken { get { return Look.Param << 24 | _row; } }
        public bool IsLcid { get { return (Attributes & ParameterAttributes.Lcid) != 0; } }
        public virtual Type[] GetRequiredCustomModifiers() { return Type.EmptyTypes; }
        public virtual Type[] GetOptionalCustomModifiers() { return Type.EmptyTypes; }

        MethodBase _m; int _i, _row; Type _t;
        protected ParameterInfo() { }
        internal ParameterInfo(MethodBase m, int i, Type t) { _m = m; _i = i; _t = t; foreach (int r in Look.Span(m.At, Look.Method, m.N(1), 5, Look.Param)) if (Look.Cell(m.At, Look.Param, r, 1) == i + 1) _row = r; }
        public virtual string Name { get { return _row == 0 ? null : Look.Str(_m.At, Look.Param, _row, 2); } }
        public virtual Type ParameterType { get { return _t; } }
        public virtual int Position { get { return _i; } }
        public virtual MemberInfo Member { get { return _m; } }
        public virtual ParameterAttributes Attributes { get { return (ParameterAttributes)(_row == 0 ? 0 : Look.Cell(_m.At, Look.Param, _row, 0)); } }
        public bool IsIn { get { return (Attributes & ParameterAttributes.In) != 0; } }
        public bool IsOut { get { return (Attributes & ParameterAttributes.Out) != 0; } }
        public bool IsOptional { get { return (Attributes & ParameterAttributes.Optional) != 0; } }
        public bool IsRetval { get { return (Attributes & ParameterAttributes.Retval) != 0; } }
        public virtual bool HasDefaultValue { get { return (Attributes & ParameterAttributes.HasDefault) != 0; } }
        public virtual object DefaultValue { get { return RawDefaultValue is object o && o != DBNull.Value && _t.IsEnum ? Enum.ToObject(_t, o) : RawDefaultValue; } }
        public virtual object RawDefaultValue { get { return _row == 0 ? DBNull.Value : Values.Constant(_m.At, Look.Param << 24 | _row); } }
        public virtual object[] GetCustomAttributes(bool inherit) { return GetCustomAttributes(null, inherit); }
        public virtual object[] GetCustomAttributes(Type t, bool inherit) { List<object> l = new List<object>(); if (_row != 0) Values.Attributes(_m.At, Look.Param << 24 | _row, t, l); return Values.Pack(l, t); }
        public virtual bool IsDefined(Type t, bool inherit) { return _row != 0 && Values.Any(_m.At, Look.Param << 24 | _row, t); }
        public override string ToString() { return _t.Short() + " " + Name; }
    }
    [Serializable] public abstract class FieldInfo : MemberInfo {
        public virtual RuntimeFieldHandle FieldHandle { get { return new RuntimeFieldHandle { _v = (IntPtr)Look.FieldId(_t, _row) }; } }
        public static FieldInfo GetFieldFromHandle(RuntimeFieldHandle handle) { if (handle._v == IntPtr.Zero) throw new ArgumentException("Handle is not initialized."); long v = (long)handle._v; Type t = Type.Of((int)(v >> 12)); int row = Look.FieldRow(v); foreach (FieldInfo f in t.Declared<FieldInfo>()) if (f._row == row) return f; throw new ArgumentException("Handle is not initialized."); }
        public static FieldInfo GetFieldFromHandle(RuntimeFieldHandle handle, RuntimeTypeHandle declaringType) { FieldInfo f = GetFieldFromHandle(handle); Type t = Type.GetTypeFromHandle(declaringType); foreach (FieldInfo g in t.Declared<FieldInfo>()) if (g._row == f._row) return g; return f; }

        public bool IsFamilyAndAssembly { get { return See == FieldAttributes.FamANDAssem; } }
        public bool IsPinvokeImpl { get { return (Attributes & FieldAttributes.PinvokeImpl) != 0; } }
        public virtual bool IsSecurityCritical { get { return true; } }
        public virtual bool IsSecuritySafeCritical { get { return false; } }
        public virtual bool IsSecurityTransparent { get { return false; } }
        public virtual Type[] GetOptionalCustomModifiers() { return Type.EmptyTypes; }

        public static bool operator ==(FieldInfo left, FieldInfo right) { return ReferenceEquals(left, null) ? ReferenceEquals(right, null) : left.Equals(right); }
        public static bool operator !=(FieldInfo left, FieldInfo right) { return !(left == right); }
        internal int _t, _row;
        internal override int At { get { return Look.Num(_t, 0); } }
        internal override int Token { get { return Look.Field << 24 | _row; } }
        public override MemberTypes MemberType { get { return MemberTypes.Field; } }
        public override string Name { get { return Look.Str(At, Look.Field, _row, 1); } }
        public override Type DeclaringType { get { return Type.Of(_t); } }
        public virtual Type FieldType { get { return Type.In(Look.FieldType(_t, _row), DeclaringType); } }
        public virtual FieldAttributes Attributes { get { return (FieldAttributes)Look.Cell(At, Look.Field, _row, 0); } }
        FieldAttributes See { get { return Attributes & FieldAttributes.FieldAccessMask; } }
        public bool IsPublic { get { return See == FieldAttributes.Public; } }
        public bool IsPrivate { get { return See == FieldAttributes.Private; } }
        public bool IsFamily { get { return See == FieldAttributes.Family; } }
        public bool IsAssembly { get { return See == FieldAttributes.Assembly; } }
        public bool IsFamilyOrAssembly { get { return See == FieldAttributes.FamORAssem; } }
        public bool IsStatic { get { return (Attributes & FieldAttributes.Static) != 0; } }
        public bool IsInitOnly { get { return (Attributes & FieldAttributes.InitOnly) != 0; } }
        public bool IsLiteral { get { return (Attributes & FieldAttributes.Literal) != 0; } }
        public bool IsNotSerialized { get { return (Attributes & FieldAttributes.NotSerialized) != 0; } }
        public bool IsSpecialName { get { return (Attributes & FieldAttributes.SpecialName) != 0; } }
        void Check(object obj) { if (IsStatic) return; if (obj == null) throw new TargetException("Non-static field requires a target."); if (!DeclaringType.IsInstanceOfType(obj)) throw new ArgumentException("Field '" + Name + "' defined on type '" + DeclaringType + "' is not a field on the target object which is of type '" + obj.GetType() + "'."); }
        public virtual object GetRawConstantValue() { return Values.Constant(At, Token); }
        public virtual object GetValue(object obj) { if (IsLiteral) { object v = GetRawConstantValue(); return FieldType.IsEnum ? Enum.ToObject(FieldType, v) : v; } Check(obj); return Look.Get(_t, _row, obj); }
        public void SetValue(object obj, object value) { if (IsLiteral) throw new FieldAccessException("Cannot set a constant field."); Check(obj); Look.Set(_t, _row, obj, Pick.Fix(value, FieldType)); }
        public virtual void SetValue(object obj, object value, BindingFlags a, Binder b, CultureInfo c) { SetValue(obj, value); }
        public virtual Type[] GetRequiredCustomModifiers() { return Type.EmptyTypes; }
        public override string ToString() { return FieldType.Short() + " " + Name; }
    }
    sealed class RuntimeFieldInfo : FieldInfo { internal RuntimeFieldInfo(int t, int row) { _t = t; _row = row; } }
    [Serializable] public abstract class PropertyInfo : MemberInfo {
        public virtual Type[] GetRequiredCustomModifiers() { return Type.EmptyTypes; } public virtual Type[] GetOptionalCustomModifiers() { return Type.EmptyTypes; }

        public static bool operator ==(PropertyInfo left, PropertyInfo right) { return ReferenceEquals(left, null) ? ReferenceEquals(right, null) : left.Equals(right); }
        public static bool operator !=(PropertyInfo left, PropertyInfo right) { return !(left == right); }
        internal int _t, _row; internal MethodInfo _get, _set;
        internal override int At { get { return Look.Num(_t, 0); } }
        internal override int Token { get { return Look.Prop << 24 | _row; } }
        internal override MemberInfo Up { get { MethodInfo m = _get ?? _set, u = m == null ? null : (MethodInfo)m.Up; if (u == null) return null; foreach (PropertyInfo p in u.DeclaringType.Declared<PropertyInfo>()) if (p._get == u || p._set == u) return p; return null; } }
        public override MemberTypes MemberType { get { return MemberTypes.Property; } }
        public override string Name { get { return Look.Str(At, Look.Prop, _row, 1); } }
        public override Type DeclaringType { get { return Type.Of(_t); } }
        public virtual PropertyAttributes Attributes { get { return (PropertyAttributes)Look.Cell(At, Look.Prop, _row, 0); } }
        public virtual Type PropertyType { get { if (_get != null) return _get.ReturnType; ParameterInfo[] p = _set.GetParameters(); return p[p.Length - 1].ParameterType; } }
        public virtual bool CanRead { get { return _get != null; } }
        public virtual bool CanWrite { get { return _set != null; } }
        public MethodInfo GetMethod { get { return _get; } }
        public MethodInfo SetMethod { get { return _set; } }
        public MethodInfo GetGetMethod() { return GetGetMethod(false); }
        public MethodInfo GetSetMethod() { return GetSetMethod(false); }
        public virtual MethodInfo GetGetMethod(bool nonPublic) { return _get != null && (nonPublic || _get.IsPublic) ? _get : null; }
        public virtual MethodInfo GetSetMethod(bool nonPublic) { return _set != null && (nonPublic || _set.IsPublic) ? _set : null; }
        public MethodInfo[] GetAccessors() { return GetAccessors(false); }
        public virtual MethodInfo[] GetAccessors(bool nonPublic) { List<MethodInfo> l = new List<MethodInfo>(); if (GetGetMethod(nonPublic) != null) l.Add(_get); if (GetSetMethod(nonPublic) != null) l.Add(_set); return l.ToArray(); }
        public virtual ParameterInfo[] GetIndexParameters() { if (_get != null) return _get.GetParameters(); ParameterInfo[] p = _set.GetParameters(); Array.Resize(ref p, p.Length - 1); return p; }
        public object GetValue(object obj) { return GetValue(obj, null); }
        public virtual object GetValue(object obj, object[] index) { if (_get == null) throw new ArgumentException("Property Get method was not found."); return _get.Invoke(obj, index); }
        public virtual object GetValue(object obj, BindingFlags a, Binder b, object[] index, CultureInfo c) { return GetValue(obj, index); }
        public void SetValue(object obj, object value) { SetValue(obj, value, null); }
        public virtual void SetValue(object obj, object value, object[] index) { if (_set == null) throw new ArgumentException("Property set method not found."); int n = index == null ? 0 : index.Length; object[] a = new object[n + 1]; if (n > 0) index.CopyTo(a, 0); a[n] = value; _set.Invoke(obj, a); }
        public virtual void SetValue(object obj, object value, BindingFlags a, Binder b, object[] index, CultureInfo c) { SetValue(obj, value, index); }
        public virtual object GetConstantValue() { return Values.Constant(At, Token); }
        public bool IsSpecialName { get { return (Attributes & PropertyAttributes.SpecialName) != 0; } }
        public override string ToString() { ParameterInfo[] p = GetIndexParameters(); string s = PropertyType.Short() + " " + Name; if (p.Length > 0) { s += " ["; for (int i = 0; i < p.Length; i++) s += (i > 0 ? ", " : "") + p[i].ParameterType.Short(); s += "]"; } return s; }
    }
    sealed class RuntimePropertyInfo : PropertyInfo { internal RuntimePropertyInfo(int t, int row) { _t = t; _row = row; } }
    [Serializable] public abstract class EventInfo : MemberInfo {
        public bool IsMulticast { get { return true; } }
        public bool IsSpecialName { get { return (Attributes & EventAttributes.SpecialName) != 0; } }
        public virtual MethodInfo RaiseMethod { get { return _raise; } }
        public MethodInfo GetRaiseMethod(bool nonPublic) { return _raise != null && (nonPublic || _raise.IsPublic) ? _raise : null; }
        public MethodInfo[] GetOtherMethods() { return new MethodInfo[0]; }
        public virtual MethodInfo[] GetOtherMethods(bool nonPublic) { return new MethodInfo[0]; }

        public static bool operator ==(EventInfo left, EventInfo right) { return ReferenceEquals(left, null) ? ReferenceEquals(right, null) : left.Equals(right); }
        public static bool operator !=(EventInfo left, EventInfo right) { return !(left == right); }
        internal int _t, _row; internal MethodInfo _add, _remove, _raise;
        internal override int At { get { return Look.Num(_t, 0); } }
        internal override int Token { get { return Look.Event << 24 | _row; } }
        public override MemberTypes MemberType { get { return MemberTypes.Event; } }
        public override string Name { get { return Look.Str(At, Look.Event, _row, 1); } }
        public override Type DeclaringType { get { return Type.Of(_t); } }
        public virtual EventAttributes Attributes { get { return (EventAttributes)Look.Cell(At, Look.Event, _row, 0); } }
        public virtual Type EventHandlerType { get { return _add.GetParameters()[0].ParameterType; } }
        public MethodInfo AddMethod { get { return _add; } }
        public MethodInfo RemoveMethod { get { return _remove; } }
        public MethodInfo GetAddMethod() { return GetAddMethod(false); }
        public MethodInfo GetRemoveMethod() { return GetRemoveMethod(false); }
        public MethodInfo GetAddMethod(bool nonPublic) { return nonPublic || _add.IsPublic ? _add : null; }
        public MethodInfo GetRemoveMethod(bool nonPublic) { return nonPublic || _remove.IsPublic ? _remove : null; }
        public MethodInfo GetRaiseMethod() { return _raise; }
        public virtual void AddEventHandler(object target, Delegate handler) { _add.Invoke(target, new object[] { handler }); }
        public virtual void RemoveEventHandler(object target, Delegate handler) { _remove.Invoke(target, new object[] { handler }); }
        public override string ToString() { return EventHandlerType.Short() + " " + Name; }
    }
    sealed class RuntimeEventInfo : EventInfo { internal RuntimeEventInfo(int t, int row) { _t = t; _row = row; } }

    [Serializable] public sealed class AssemblyName : ICloneable {
        public AssemblyNameFlags Flags { get { return _key == null ? _f : _f | AssemblyNameFlags.PublicKey; } set { _f = value; } } AssemblyNameFlags _f; public Configuration.Assemblies.AssemblyHashAlgorithm HashAlgorithm { get; set; } public Configuration.Assemblies.AssemblyVersionCompatibility VersionCompatibility { get; set; } public AssemblyContentType ContentType { get; set; } public StrongNameKeyPair KeyPair { get; set; }
        public static bool ReferenceMatchesDefinition(AssemblyName reference, AssemblyName definition) { if (reference == null || definition == null) return false; if (reference.FullName == definition.FullName) return true; return string.Equals(reference.Name, definition.Name, StringComparison.OrdinalIgnoreCase); }

        byte[] _token, _key;
        public AssemblyName() { }
        public AssemblyName(string assemblyName) {
            if (assemblyName == null) throw new ArgumentNullException("assemblyName");
            string[] p = assemblyName.Split(',');
            Name = p[0].Trim();
            for (int i = 1; i < p.Length; i++) {
                string[] kv = p[i].Split('=');
                string k = kv[0].Trim().ToLowerInvariant(), v = kv.Length > 1 ? kv[1].Trim() : "";
                if (k == "version") Version = new Version(v);
                else if (k == "culture") CultureName = v == "neutral" ? "" : v;
                else if (k == "publickeytoken") { _token = new byte[v == "null" ? 0 : v.Length / 2]; for (int j = 0; j < _token.Length; j++) _token[j] = Convert.ToByte(v.Substring(2 * j, 2), 16); }
            }
        }
        public string Name { get; set; }
        public Version Version { get; set; }
        public string CultureName { get; set; }
        public CultureInfo CultureInfo { get { return CultureName == null ? null : new CultureInfo(CultureName); } set { CultureName = value == null ? null : value.Name; } }
        public string CodeBase { get; set; }
        public string EscapedCodeBase { get { return CodeBase; } }
        public ProcessorArchitecture ProcessorArchitecture { get; set; }
        public byte[] GetPublicKeyToken() { return _token; }
        public void SetPublicKeyToken(byte[] publicKeyToken) { _token = publicKeyToken; }
        public byte[] GetPublicKey() { return _key; }
        public void SetPublicKey(byte[] publicKey) { _key = publicKey; }
        public string FullName { get { string s = Name; if (Version != null) s += ", Version=" + Version; if (CultureName != null) s += ", Culture=" + (CultureName == "" ? "neutral" : CultureName); if (_token != null) { s += ", PublicKeyToken="; if (_token.Length == 0) s += "null"; foreach (byte b in _token) s += b.ToString("x2"); } return s; } }
        public static AssemblyName GetAssemblyName(string assemblyFile) { return Assembly.LoadFrom(assemblyFile).GetName(); }
        public object Clone() { return MemberwiseClone(); }
        public override string ToString() { return FullName; }
    }
    [Serializable] public class Module : ICustomAttributeProvider {
        public IEnumerable<CustomAttributeData> CustomAttributes { get { return GetCustomAttributesData(); } }
        public virtual IList<CustomAttributeData> GetCustomAttributesData() { return Values.Data(_a._id, 1); } public virtual byte[] ResolveSignature(int metadataToken) { throw new NotSupportedException(); }
        public virtual int MetadataToken { get { return 1; } }
        public virtual int MDStreamVersion { get { return 0x20000; } }
        public virtual bool IsResource() { return false; }
        public virtual Type GetType(string className, bool ignoreCase) { return _a.GetType(className, false, ignoreCase); }
        public virtual Type GetType(string className, bool throwOnError, bool ignoreCase) { return _a.GetType(className, throwOnError, ignoreCase); }
        public virtual Type[] FindTypes(TypeFilter filter, object filterCriteria) { List<Type> l = new List<Type>(); foreach (Type t in GetTypes()) if (filter == null || filter(t, filterCriteria)) l.Add(t); return l.ToArray(); }
        // 형 밖에 놓인 메서드와 필드는 첫 형(<Module>)의 것이다
        Type Outside { get { return Type.Of(Look.TypeAt(_a._id, Look.TypeDef << 24 | 1, 0)); } }
        const BindingFlags Open = BindingFlags.Public | BindingFlags.Static | BindingFlags.Instance;
        public FieldInfo GetField(string name) { return GetField(name, Open); }
        public virtual FieldInfo GetField(string name, BindingFlags bindingAttr) { return Outside.GetField(name, bindingAttr); }
        public FieldInfo[] GetFields() { return GetFields(Open); }
        public virtual FieldInfo[] GetFields(BindingFlags bindingFlags) { return Outside.GetFields(bindingFlags); }
        public MethodInfo GetMethod(string name) { return Outside.GetMethod(name, Open); }
        public MethodInfo GetMethod(string name, Type[] types) { return Outside.GetMethod(name, Open, null, types, null); }
        public MethodInfo[] GetMethods() { return GetMethods(Open); }
        public virtual MethodInfo[] GetMethods(BindingFlags bindingFlags) { return Outside.GetMethods(bindingFlags); }
        public virtual FieldInfo ResolveField(int metadataToken) { foreach (Type t in GetTypes()) foreach (FieldInfo f in t.GetFields((BindingFlags)62)) if (f.MetadataToken == metadataToken) return f; throw new ArgumentException("Token " + metadataToken.ToString("x8") + " is not a valid FieldInfo token in the scope of module " + Name + "."); }
        public MemberInfo ResolveMember(int metadataToken) { switch (metadataToken >> 24) { case 1: case 2: case 27: return ResolveType(metadataToken); case 4: return ResolveField(metadataToken); } return ResolveMethod(metadataToken); }

        public static bool operator ==(Module left, Module right) { return ReferenceEquals(left, null) ? ReferenceEquals(right, null) : left.Equals(right); }
        public static bool operator !=(Module left, Module right) { return !(left == right); }
        Assembly _a;
        internal Module(Assembly a) { _a = a; }
        protected Module() { }
        public virtual Assembly Assembly { get { return _a; } }
        public virtual string Name { get { return Path.GetFileName(FullyQualifiedName); } }
        public virtual string ScopeName { get { return Look.Str(_a._id, 0, 1, 1); } }
        public virtual string FullyQualifiedName { get { return _a.Location == "" ? "<Unknown>" : _a.Location; } }
        public ModuleHandle ModuleHandle { get { return new ModuleHandle(this); } } public Security.Cryptography.X509Certificates.X509Certificate GetSignerCertificate() { return null; }
        public virtual string ResolveString(int metadataToken) { throw new ArgumentException("Token " + metadataToken.ToString("x8") + " is not a valid string token."); }
        public virtual Guid ModuleVersionId { get { return Guid.Empty; } }
        public virtual Type[] GetTypes() { return _a.GetTypes(); }
        public virtual Type GetType(string className) { return _a.GetType(className); }
        public virtual MethodBase ResolveMethod(int metadataToken) { return MethodBase.Of(Look.Callee(_a._id, metadataToken, 0)); }
        public virtual Type ResolveType(int metadataToken) { return Type.Of(Look.TypeAt(_a._id, metadataToken, 0)); }
        public object[] GetCustomAttributes(bool inherit) { return GetCustomAttributes(null, inherit); }
        public object[] GetCustomAttributes(Type t, bool inherit) { List<object> l = new List<object>(); Values.Attributes(_a._id, 1, t, l); return Values.Pack(l, t); }
        public bool IsDefined(Type t, bool inherit) { return false; }
        public void GetPEKind(out PortableExecutableKinds peKind, out ImageFileMachine machine) { peKind = PortableExecutableKinds.ILOnly; machine = ImageFileMachine.I386; }
        public override string ToString() { return ScopeName; }
    }
    [Serializable] public class Assembly : ICustomAttributeProvider {
        public IEnumerable<CustomAttributeData> CustomAttributes { get { return GetCustomAttributesData(); } }
        public virtual IList<CustomAttributeData> GetCustomAttributesData() { return Values.Data(_id, Look.Asm << 24 | 1); }

        public static bool operator ==(Assembly left, Assembly right) { return ReferenceEquals(left, null) ? ReferenceEquals(right, null) : left.Equals(right); }
        public static bool operator !=(Assembly left, Assembly right) { return !(left == right); }
        internal int _id; Module _m;
        static List<Assembly> _all = new List<Assembly>();
        protected Assembly() { }
        internal static Assembly Of(int id) { lock (_all) { while (_all.Count <= id) { Assembly a = new Assembly(); a._id = _all.Count; _all.Add(a); } return _all[id]; } }
        /// 숨은 조각 id를 만들어진 어셈블리 a의 것으로 보이게 한다
        internal static void Stand(int id, Assembly a) { lock (_all) { Of(id); _all[id] = a; } }
        internal static Assembly[] All() { List<Assembly> r = new List<Assembly>(); int n = Look.Loaded(); for (int i = 0; i < n; i++) { Assembly a = Of(i); if (!(a is Emit.AssemblyBuilder)) r.Add(a); } r.AddRange(Emit.AssemblyBuilder.Alive); return r.ToArray(); }
        public static Assembly GetEntryAssembly() { int m = Look.Entry(1); return m == 0 ? null : Of(Look.MNum(m, 2)); }
        [MethodImpl(MethodImplOptions.NoInlining)] public static Assembly GetExecutingAssembly() { return Of(Look.MNum(Look.Caller(1), 2)); }
        [MethodImpl(MethodImplOptions.NoInlining)] public static Assembly GetCallingAssembly() { int m = Look.Caller(2); return m == 0 ? GetEntryAssembly() : Of(Look.MNum(m, 2)); }
        public static Assembly GetAssembly(Type type) { if (type == null) throw new ArgumentNullException("type"); return type.Assembly; }
        internal static Assembly Known(string name) {
            for (int i = Look.Loaded() - 1; i > 0; i--) if (string.Equals(Look.Str(i, Look.Asm, 1, 7), name, StringComparison.OrdinalIgnoreCase)) return Of(i);
            foreach (Emit.AssemblyBuilder b in Emit.AssemblyBuilder.Alive) if (string.Equals(b.GetName().Name, name, StringComparison.OrdinalIgnoreCase)) return b;
            // 우리의 기본 라이브러리는 하나로 묶여 있다
            return name == "mscorlib" || name == "System" || name.StartsWith("System.", StringComparison.OrdinalIgnoreCase) || name == "netstandard" ? Of(0) : null;
        }
        public static Assembly Load(string assemblyString) {
            if (assemblyString == null) throw new ArgumentNullException("assemblyString");
            string n = new AssemblyName(assemblyString).Name;
            Assembly a = Known(n);
            if (a != null) return a;
            foreach (string e in new string[] { ".dll", ".exe" }) { string p = AppDomain.CurrentDomain.BaseDirectory + n + e; if (File.Exists(p)) return LoadFrom(p); }
            a = AppDomain.CurrentDomain.Resolve(assemblyString);
            if (a != null) return a;
            throw new FileNotFoundException("Could not load file or assembly '" + assemblyString + "' or one of its dependencies. The system cannot find the file specified.", assemblyString);
        }
        public static Assembly Load(AssemblyName assemblyRef) { return Load(assemblyRef.FullName); }
        public static Assembly Load(byte[] rawAssembly) { return Load(rawAssembly, ""); }
        public static Assembly Load(byte[] rawAssembly, byte[] rawSymbolStore) { return Load(rawAssembly, ""); }
        static Assembly Load(byte[] raw, string path) { if (raw == null) throw new ArgumentNullException("rawAssembly"); int i = Look.Load(raw, path); if (i < 0) throw new BadImageFormatException("Could not load file or assembly '" + (path == "" ? raw.Length + " bytes loaded" : path) + "' or one of its dependencies. An attempt was made to load a program with an incorrect format."); return Of(i); }
        public static Assembly LoadFrom(string assemblyFile) { if (assemblyFile == null) throw new ArgumentNullException("assemblyFile"); if (assemblyFile.StartsWith("file:", StringComparison.OrdinalIgnoreCase)) assemblyFile = new Uri(assemblyFile).LocalPath; string p = Path.GetFullPath(assemblyFile); foreach (Assembly a in All()) if (string.Equals(a.Location, p, StringComparison.OrdinalIgnoreCase)) return a; if (!File.Exists(p)) throw new FileNotFoundException("Could not load file or assembly '" + assemblyFile + "' or one of its dependencies. The system cannot find the file specified.", assemblyFile); return Load(File.ReadAllBytes(p), p); }
        public static Assembly LoadFile(string path) { return LoadFrom(path); }
        public static Assembly UnsafeLoadFrom(string assemblyFile) { return LoadFrom(assemblyFile); }
        public static Assembly ReflectionOnlyLoadFrom(string assemblyFile) { return LoadFrom(assemblyFile); }
        public static Assembly LoadWithPartialName(string partialName) { return Load(partialName); }
        public virtual string Location { get { return Look.AsmPath(_id) ?? ""; } }
        public virtual string CodeBase { get { return "file:///" + Location.Replace('\\', '/'); } }
        public virtual string EscapedCodeBase { get { return CodeBase; } }
        public virtual string ImageRuntimeVersion { get { return "v4.0.30319"; } }
        public virtual bool GlobalAssemblyCache { get { return _id == 0; } }
        public virtual bool IsDynamic { get { return false; } }
        public bool ReflectionOnly { get { return false; } }
        public bool IsFullyTrusted { get { return true; } }
        int C(int c) { return Look.Cell(_id, Look.Asm, 1, c); }
        public virtual AssemblyName GetName() {
            AssemblyName n = new AssemblyName(_id == 0 ? "mscorlib, PublicKeyToken=b77a5c561934e089" : Look.Str(_id, Look.Asm, 1, 7) + ", PublicKeyToken=null");
            n.Version = _id == 0 ? new Version(4, 0, 0, 0) : new Version(C(1), C(2), C(3), C(4));
            n.CultureName = Look.Str(_id, Look.Asm, 1, 8);
            n.CodeBase = CodeBase;
            // 서명한 것은 열쇠와 그 꼬리표(SHA-1의 끝 8바이트를 거꾸로)를, 안 한 것은 빈 열쇠를 준다
            byte[] k = _id == 0 ? new byte[0] : Look.Blob(_id, Look.Asm, 1, 6) ?? new byte[0]; n.SetPublicKey(k);
            if (k.Length > 0) { byte[] h = new System.Security.Cryptography.SHA1Managed().ComputeHash(k), t = new byte[8]; for (int i = 0; i < 8; i++) t[i] = h[19 - i]; n.SetPublicKeyToken(t); }
            return n;
        }
        public virtual AssemblyName GetName(bool copiedName) { return GetName(); }
        public virtual string FullName { get { return GetName().FullName; } }
        public virtual MethodInfo EntryPoint { get { int m = Look.Entry(_id); return m != 0 && Look.MNum(m, 2) == _id ? (MethodInfo)MethodBase.Of(m) : null; } }
        public virtual Module ManifestModule { get { return _m ?? (_m = new Module(this)); } }
        public virtual Module[] GetModules() { return new Module[] { ManifestModule }; }
        public Module[] GetLoadedModules() { return GetModules(); }
        public IEnumerable<Module> Modules { get { return GetModules(); } }
        public virtual Type[] GetTypes() { Type[] r = new Type[Look.Rows(_id, Look.TypeDef) - 1]; for (int i = 0; i < r.Length; i++) r[i] = Type.Of(Look.Make(0, _id, i + 2, null)); return r; }
        public IEnumerable<TypeInfo> DefinedTypes { get { return Array.ConvertAll(GetTypes(), t => (TypeInfo)t); } }
        public virtual IEnumerable<Type> ExportedTypes { get { return GetExportedTypes(); } }
        public virtual Type[] GetExportedTypes() { return Array.FindAll(GetTypes(), t => t.IsVisible); }
        public virtual Type GetType(string name) { return GetType(name, false, false); }
        public virtual Type GetType(string name, bool throwOnError) { return GetType(name, throwOnError, false); }
        public virtual Type GetType(string name, bool throwOnError, bool ignoreCase) { if (name == null) throw new ArgumentNullException("name"); return Type.Inside(name, this, throwOnError, ignoreCase); }
        public object CreateInstance(string typeName, bool ignoreCase, BindingFlags bindingAttr, Binder binder, object[] args, CultureInfo culture, object[] activationAttributes) { Type t = GetType(typeName, false, ignoreCase); return t == null ? null : Activator.CreateInstance(t, bindingAttr, binder, args, culture); }
        public Module[] GetModules(bool getResourceModules) { return GetModules(); } public Module[] GetLoadedModules(bool getResourceModules) { return GetModules(); } public Module LoadModule(string moduleName, byte[] rawModule) { throw new NotSupportedException(); } public static Assembly ReflectionOnlyLoad(string assemblyString) { return Load(assemblyString); } public static Assembly ReflectionOnlyLoad(byte[] rawAssembly) { return Load(rawAssembly); } public virtual ManifestResourceInfo GetManifestResourceInfo(string resourceName) { return Array.IndexOf(GetManifestResourceNames(), resourceName) < 0 ? null : new ManifestResourceInfo(null, null, ResourceLocation.Embedded | ResourceLocation.ContainedInManifestFile); } public virtual Security.Policy.Evidence Evidence { get { return new Security.Policy.Evidence(); } } public virtual Security.PermissionSet PermissionSet { get { return new Security.PermissionSet(Security.Permissions.PermissionState.Unrestricted); } }
        public object CreateInstance(string typeName) { return CreateInstance(typeName, false); }
        public object CreateInstance(string typeName, bool ignoreCase) { Type t = GetType(typeName, false, ignoreCase); return t == null ? null : Activator.CreateInstance(t); }
        public virtual AssemblyName[] GetReferencedAssemblies() { AssemblyName[] r = new AssemblyName[Look.Rows(_id, Look.AsmRef)]; for (int i = 0; i < r.Length; i++) { r[i] = new AssemblyName(Look.Str(_id, Look.AsmRef, i + 1, 6)); r[i].Version = new Version(Look.Cell(_id, Look.AsmRef, i + 1, 0), Look.Cell(_id, Look.AsmRef, i + 1, 1), Look.Cell(_id, Look.AsmRef, i + 1, 2), Look.Cell(_id, Look.AsmRef, i + 1, 3)); r[i].CultureName = Look.Str(_id, Look.AsmRef, i + 1, 7); byte[] b = Look.Blob(_id, Look.AsmRef, i + 1, 5); r[i].SetPublicKeyToken(b); } return r; }
        public virtual string[] GetManifestResourceNames() { string[] r = new string[Look.Rows(_id, Look.Res)]; for (int i = 0; i < r.Length; i++) r[i] = Look.Str(_id, Look.Res, i + 1, 2); return r; }
        public virtual Stream GetManifestResourceStream(string name) { if (name == null) throw new ArgumentNullException("name"); int i = Array.IndexOf(GetManifestResourceNames(), name); return i < 0 ? null : new MemoryStream(Look.Resource(_id, Look.Cell(_id, Look.Res, i + 1, 0)), false); }
        public virtual Stream GetManifestResourceStream(Type type, string name) { return GetManifestResourceStream(type.Namespace == null ? name : type.Namespace + "." + name); }
        public virtual object[] GetCustomAttributes(bool inherit) { return GetCustomAttributes(null, inherit); }
        public virtual object[] GetCustomAttributes(Type attributeType, bool inherit) { List<object> l = new List<object>(); Values.Attributes(_id, Look.Asm << 24 | 1, attributeType, l); return Values.Pack(l, attributeType); }
        public virtual bool IsDefined(Type attributeType, bool inherit) { return Values.Any(_id, Look.Asm << 24 | 1, attributeType); }
        public virtual Assembly GetSatelliteAssembly(CultureInfo culture) { throw new FileNotFoundException(); }
        public override string ToString() { return FullName; }
    }
    public abstract class TypeInfo : Type { public virtual Type AsType() { return this; } public IEnumerable<MethodInfo> DeclaredMethods { get { return Declared<MethodInfo>(); } } public IEnumerable<FieldInfo> DeclaredFields { get { return Declared<FieldInfo>(); } } public IEnumerable<PropertyInfo> DeclaredProperties { get { return Declared<PropertyInfo>(); } } public IEnumerable<ConstructorInfo> DeclaredConstructors { get { return Declared<ConstructorInfo>(); } } public IEnumerable<EventInfo> DeclaredEvents { get { return Declared<EventInfo>(); } } public IEnumerable<TypeInfo> DeclaredNestedTypes { get { foreach (Type t in GetNestedTypes((BindingFlags)62)) yield return (TypeInfo)t; } } public IEnumerable<MemberInfo> DeclaredMembers { get { return GetMembers((BindingFlags)62); } } public EventInfo GetDeclaredEvent(string name) { return GetEvent(name, (BindingFlags)62); } public FieldInfo GetDeclaredField(string name) { return GetField(name, (BindingFlags)62); } public MethodInfo GetDeclaredMethod(string name) { return GetMethod(name, (BindingFlags)62); } public IEnumerable<MethodInfo> GetDeclaredMethods(string name) { foreach (MethodInfo m in GetMethods((BindingFlags)62)) if (m.Name == name) yield return m; } public PropertyInfo GetDeclaredProperty(string name) { return GetProperty(name, (BindingFlags)62); } public TypeInfo GetDeclaredNestedType(string name) { return (TypeInfo)GetNestedType(name, (BindingFlags)62); } public virtual bool IsAssignableFrom(TypeInfo typeInfo) { return typeInfo != null && IsAssignableFrom(typeInfo.AsType()); } public IEnumerable<Type> ImplementedInterfaces { get { return GetInterfaces(); } } public Type[] GenericTypeParameters { get { return IsGenericTypeDefinition ? GetGenericArguments() : EmptyTypes; } } }
}

namespace System {

    [Serializable] public abstract class Type : MemberInfo, IReflect {
        public static readonly Type[] EmptyTypes = new Type[0];
        public static readonly char Delimiter = '.';
        public static readonly object Missing = Reflection.Missing.Value;
        internal int _id;
        static Type[] _all = new Type[256]; static readonly object Guard = new object();
        // 모양 번호는 icall.rs의 Num(3)과 같다
        const int Class = 0, Iface = 1, Struct = 2, Enum_ = 3, Sz = 4, Md = 5, Ptr = 6, Ref = 7, Var = 8, Fn = 9;
        internal static Type Of(int id) {
            if (id == 0) return null;
            Type[] a = _all;
            if (id < a.Length && a[id] != null) return a[id];
            lock (Guard) {
                if (id >= _all.Length) Array.Resize(ref _all, Math.Max(id + 1, _all.Length * 2));
                if (_all[id] == null) { Type t = new RuntimeType(); t._id = id; _all[id] = t; }
                return _all[id];
            }
        }
        /// 기본 비교기처럼 사전조차 아직 못 쓰는 곳에서 제네릭 형을 채우고 만든다. 생성자가 하는 일이 없는 형에만 쓴다.
        internal static Type Fill(Type d, Type a) { return Of(Look.Make(0, d.N(0), d.N(1), new[] { a._id })); }
        internal static object Bare(Type d, Type a) { return RuntimeHelpers.GetUninitializedObject(Fill(d, a)); }
        internal int N(int what) { return Look.Num(_id, what); }
        internal virtual int Shape { get { return N(3); } }
        internal static int[] Ids(Type[] t) { int[] r = new int[t.Length]; for (int i = 0; i < r.Length; i++) { if (t[i] == null) throw new ArgumentNullException(); r[i] = t[i]._id; } return r; }
        static Type[] Types(int[] t) { Type[] r = new Type[t.Length]; for (int i = 0; i < r.Length; i++) r[i] = Of(t[i]); return r; }
        internal static Type[] TypesOf(ParameterInfo[] p) { Type[] r = new Type[p.Length]; for (int i = 0; i < r.Length; i++) r[i] = p[i].ParameterType; return r; }
        internal override int At { get { return N(0); } }
        internal override int Token { get { return Look.TypeDef << 24 | N(1); } }
        internal override MemberInfo Up { get { return BaseType; } }

        // ---- 제네릭의 빈자리 ----
        // 본체는 빈자리를 "몇 번째"로만 안다. 누구의 빈자리인지는 여기서 붙인다
        sealed class Hole : RuntimeType {
            internal MemberInfo _o; internal int _i, _row;
            public override string Name { get { return Look.Str(_o.At, Look.GenParam, _row, 3); } }
            public override string FullName { get { return null; } }
            public override string Namespace { get { Type t = _o as Type ?? _o.DeclaringType; return t.Namespace; } }
            public override Type DeclaringType { get { return _o as Type ?? _o.DeclaringType; } }
            public override MethodBase DeclaringMethod { get { return _o as MethodBase; } }
            public override GenericParameterAttributes GenericParameterAttributes { get { return (GenericParameterAttributes)Look.Cell(_o.At, Look.GenParam, _row, 1); } }
            public override Type[] GetGenericParameterConstraints() { int[] r = Look.Where(_o.At, Look.Constraint, 0, _row); Type[] t = new Type[r.Length]; for (int i = 0; i < r.Length; i++) t[i] = In(Look.TypeAt(_o.At, Look.Tok(_o.At, Look.Constraint, r[i], 1), 0), _o); return t; }
            internal override Assembly Asm { get { return Assembly.Of(_o.At); } }
            public override string ToString() { return Name; }
        }
        static Dictionary<long, Type> _holes = new Dictionary<long, Type>();
        internal static Type Open(MemberInfo owner, int i) {
            foreach (int r in Look.Where(owner.At, Look.GenParam, 2, owner.Token))
                if (Look.Cell(owner.At, Look.GenParam, r, 0) == i) {
                    long k = (long)owner.At << 32 | (uint)r;
                    lock (_holes) { Type t; if (!_holes.TryGetValue(k, out t)) { Hole h = new Hole(); h._o = owner; h._i = i; h._row = r; h._id = Look.Make(owner is Type ? 5 : 6, i, 0, null); _holes[k] = t = h; } return t; }
                }
            return null;
        }
        /// 메서드나 형의 서명 안에서 본 형. 빈자리 하나만 덩그러니 나오면 이름을 붙여 준다
        internal static Type In(int id, MemberInfo owner) {
            if (Look.Num(id, 3) != Var) return Of(id);
            bool m = Look.Num(id, 5) != 0;
            MemberInfo o = m ? owner : owner as Type ?? owner.DeclaringType;
            return Open(o, Look.Num(id, 4)) ?? Of(id);
        }

        // ---- 이름 ----
        internal virtual Assembly Asm { get { int s = Shape; return s >= Sz && s <= Ref ? GetElementType().Assembly : Reflection.Assembly.Of(At); } }
        public virtual Assembly Assembly { get { return Asm; } }
        internal virtual string Tail() { switch (Shape) { case Sz: return "[]"; case Md: int n = N(5); return n == 1 ? "[*]" : "[" + new string(',', n - 1) + "]"; case Ptr: return "*"; case Ref: return "&"; } return null; }
        public override string Name { get { string s = Tail(); return s != null ? GetElementType().Name + s : Shape == Var ? "!" + N(4) : Look.Str(At, Look.TypeDef, N(1), 1); } }
        public virtual string Namespace { get { if (Tail() != null) return GetElementType().Namespace; Type t = this; while (t.IsNested) t = t.DeclaringType; string s = Look.Str(t.At, Look.TypeDef, t.N(1), 2); return s.Length == 0 ? null : s; } }
        string Bare() { return IsNested ? DeclaringType.Bare() + "+" + Name : Namespace == null ? Name : Namespace + "." + Name; }
        public virtual string FullName {
            get {
                string s = Tail();
                if (s != null) { string e = GetElementType().FullName; return e == null ? null : e + s; }
                int[] a = Look.Args(_id);
                if (a.Length == 0) return Bare();
                if (ContainsGenericParameters) return null;
                StringBuilder b = new StringBuilder(Bare()).Append('[');
                for (int i = 0; i < a.Length; i++) b.Append(i > 0 ? "," : "").Append('[').Append(Of(a[i]).AssemblyQualifiedName).Append(']');
                return b.Append(']').ToString();
            }
        }
        public virtual string AssemblyQualifiedName { get { string s = FullName; return s == null ? null : s + ", " + Assembly.FullName; } }
        public override string ToString() {
            string s = Tail();
            if (s != null) return GetElementType() + s;
            if (Shape == Var) return Name;
            Type[] a = GetGenericArguments();
            if (a.Length == 0) return Bare();
            StringBuilder b = new StringBuilder(Bare()).Append('[');
            for (int i = 0; i < a.Length; i++) b.Append(i > 0 ? "," : "").Append(a[i]);
            return b.Append(']').ToString();
        }
        /// 메서드의 모양을 글로 쓸 때의 이름. 기본 형은 이름만 쓴다
        internal string Short() { if (Tail() != null) return GetElementType().Short() + Tail().Replace("&", " ByRef"); return IsPrimitive || this == typeof(void) ? Name : ToString(); }

        // ---- 이름으로 찾기 ----
        public static Type GetType(string typeName) { return Named(typeName, Look.MNum(Look.Caller(1), 2), false, false); }
        public static Type GetType(string typeName, bool throwOnError) { return Named(typeName, Look.MNum(Look.Caller(1), 2), throwOnError, false); }
        public static Type GetType(string typeName, bool throwOnError, bool ignoreCase) { return Named(typeName, Look.MNum(Look.Caller(1), 2), throwOnError, ignoreCase); }
        internal static Type Named(string s, int near, bool fail, bool ignoreCase) {
            if (s == null) throw new ArgumentNullException("typeName");
            // 어셈블리 이름은 대괄호 밖의 첫 쉼표 뒤에 있다
            int d = 0, i = 0;
            for (; i < s.Length && !(s[i] == ',' && d == 0); i++) if (s[i] == '[') d++; else if (s[i] == ']') d--;
            string name = s.Substring(0, i).Trim();
            if (i < s.Length) {
                Assembly a;
                try { a = Assembly.Load(s.Substring(i + 1).Trim()); } catch (IOException) { if (fail) throw; return null; }
                return Inside(name, a, fail, ignoreCase);
            }
            return Inside(name, Assembly.Of(near), false, ignoreCase) ?? Inside(name, Assembly.Of(0), fail, ignoreCase);
        }
        internal static Type Inside(string s, Assembly a, bool fail, bool ignoreCase) {
            int i = s.IndexOfAny(new char[] { '[', '*', '&' });
            string name = i < 0 ? s : s.Substring(0, i);
            Reflection.Emit.AssemblyBuilder made = a as Reflection.Emit.AssemblyBuilder;
            int id = made != null ? made.Find(name, ignoreCase) : Look.Find(a._id, name);
            if (id == 0 && ignoreCase && made == null) foreach (Type x in a.GetTypes()) if (string.Equals(x.FullName, name, StringComparison.OrdinalIgnoreCase)) { id = x._id; break; }
            if (id == 0) { if (fail) throw new TypeLoadException("Could not load type '" + s + "' from assembly '" + a.FullName + "'."); return null; }
            Type t = Of(id);
            while (i >= 0 && i < s.Length) {
                if (s[i] == '*') { t = t.MakePointerType(); i++; }
                else if (s[i] == '&') { t = t.MakeByRefType(); i++; }
                else if (s[i] == '[' && i + 1 < s.Length && (s[i + 1] == ']' || s[i + 1] == ',' || s[i + 1] == '*')) { int n = 1; for (i++; i < s.Length && s[i] != ']'; i++) if (s[i] == ',') n++; i++; t = n == 1 ? t.MakeArrayType() : t.MakeArrayType(n); }
                else if (s[i] == '[') {
                    List<Type> l = new List<Type>();
                    int d = 0, from = ++i;
                    for (; i < s.Length; i++) {
                        if (d == 0 && (s[i] == ',' || s[i] == ']')) {
                            string p = s.Substring(from, i - from).Trim();
                            if (p.StartsWith("[", StringComparison.Ordinal)) p = p.Substring(1, p.Length - 2);
                            Type g = Named(p, a._id, fail, ignoreCase);
                            if (g == null) return null;
                            l.Add(g);
                            from = i + 1;
                            if (s[i] == ']') { i++; break; }
                        }
                        else if (s[i] == '[') d++; else if (s[i] == ']') d--;
                    }
                    t = t.MakeGenericType(l.ToArray());
                }
                else return null;
            }
            return t;
        }
        public static Type GetTypeFromHandle(RuntimeTypeHandle handle) { return Of((int)handle._v); }
        public virtual RuntimeTypeHandle TypeHandle { get { RuntimeTypeHandle h; h._v = (IntPtr)_id; return h; } }
        public static RuntimeTypeHandle GetTypeHandle(object o) { return o.GetType().TypeHandle; }
        public static Type[] GetTypeArray(object[] args) { return Array.ConvertAll(args, a => a.GetType()); }
        public static Type GetTypeFromProgID(string progID) { return null; }
        public static Type GetTypeFromCLSID(Guid clsid) { return null; }

        // ---- 성질 ----
        public override MemberTypes MemberType { get { return IsNested ? MemberTypes.NestedType : MemberTypes.TypeInfo; } }
        public override Type DeclaringType { get { int r = Tail() != null || Shape == Var ? 0 : N(7); if (r == 0 && Reflection.Emit.TypeBuilder.Outer.Count > 0) { Type t; if (Reflection.Emit.TypeBuilder.Outer.TryGetValue(_id, out t)) return t; } return r == 0 ? null : Of(Look.Make(0, At, r, null)); } }
        public virtual MethodBase DeclaringMethod { get { return null; } }
        public virtual Type BaseType { get { int s = Shape; if (s == Iface || s == Ptr || s == Ref) return null; if (s == Sz || s == Md) return typeof(Array); return Of(N(2)); } }
        public virtual Type UnderlyingSystemType { get { return this; } }
        public virtual TypeAttributes Attributes { get { return Shape == Ptr || Shape == Ref ? TypeAttributes.Public : Shape == Sz || Shape == Md ? TypeAttributes.Public | TypeAttributes.Sealed | TypeAttributes.Serializable : (TypeAttributes)N(6); } }
        TypeAttributes See { get { return Attributes & TypeAttributes.VisibilityMask; } }
        public bool IsPublic { get { return See == TypeAttributes.Public; } }
        public bool IsNotPublic { get { return See == TypeAttributes.NotPublic; } }
        public bool IsNested { get { return DeclaringType != null; } }
        public bool IsNestedPublic { get { return See == TypeAttributes.NestedPublic; } }
        public bool IsNestedPrivate { get { return See == TypeAttributes.NestedPrivate; } }
        public bool IsNestedFamily { get { return See == TypeAttributes.NestedFamily; } }
        public bool IsNestedAssembly { get { return See == TypeAttributes.NestedAssembly; } }
        public bool IsVisible { get { if (Shape == Var) return true; if (HasElementType) return GetElementType().IsVisible; for (Type t = this; ; t = t.DeclaringType) if (!t.IsNested) { if (!t.IsPublic) return false; break; } else if (!t.IsNestedPublic) return false; foreach (int a in Look.Args(_id)) if (!Of(a).IsVisible) return false; return true; } }
        public bool IsClass { get { int s = Shape; return s == Class || s >= Sz; } }
        public bool IsInterface { get { return Shape == Iface; } }
        public bool IsValueType { get { int s = Shape; return s == Struct || s == Enum_; } }
        public virtual bool IsEnum { get { return Shape == Enum_; } }
        public bool IsArray { get { int s = Shape; return s == Sz || s == Md; } }
        public virtual bool IsSZArray { get { return Shape == Sz; } }
        public bool IsPointer { get { return Shape == Ptr; } }
        public bool IsByRef { get { return Shape == Ref; } }
        public bool HasElementType { get { int s = Shape; return s >= Sz && s <= Ref; } }
        public bool IsAbstract { get { return (Attributes & TypeAttributes.Abstract) != 0; } }
        public bool IsSealed { get { return (Attributes & TypeAttributes.Sealed) != 0; } }
        public bool IsSpecialName { get { return (Attributes & TypeAttributes.SpecialName) != 0; } }
        public bool IsImport { get { return (Attributes & TypeAttributes.Import) != 0; } }
        public virtual bool IsSerializable { get { return IsEnum || (Attributes & TypeAttributes.Serializable) != 0; } }
        public bool IsAutoLayout { get { return (Attributes & TypeAttributes.LayoutMask) == 0; } }
        public bool IsLayoutSequential { get { return (Attributes & TypeAttributes.LayoutMask) == TypeAttributes.SequentialLayout; } }
        public bool IsExplicitLayout { get { return (Attributes & TypeAttributes.LayoutMask) == TypeAttributes.ExplicitLayout; } }
        public bool IsAnsiClass { get { return true; } }
        public bool IsCOMObject { get { return false; } }
        public bool IsContextful { get { return false; } }
        public bool IsMarshalByRef { get { return typeof(MarshalByRefObject).IsAssignableFrom(this); } }
        public bool IsPrimitive { get { if (Shape != Struct || At != 0) return false; TypeCode c = GetTypeCode(this); return c >= TypeCode.Boolean && c <= TypeCode.Double || this == typeof(IntPtr) || this == typeof(UIntPtr); } }
        public virtual Guid GUID { get { object[] a = GetCustomAttributes(typeof(GuidAttribute), false); if (a.Length != 0) return new Guid(((GuidAttribute)a[0]).Value);
            // 번호를 안 적은 형은 이름으로 지은 번호를 가진다. 진짜와 값은 다르지만, 형마다 다르고 늘 같아야 하는 것은 지킨다
            ulong x = 14695981039346656037, y = 1099511628211; foreach (char c in AssemblyQualifiedName ?? Name) { x = (x ^ c) * 1099511628211; y = (y ^ x) * 6364136223846793005; }
            byte[] b = new byte[16]; for (int i = 0; i < 8; i++) { b[i] = (byte)(x >> i * 8); b[i + 8] = (byte)(y >> i * 8); } b[7] = (byte)(b[7] & 15 | 48); b[8] = (byte)(b[8] & 63 | 128); return new Guid(b); } }
        public virtual StructLayoutAttribute StructLayoutAttribute { get { return new StructLayoutAttribute(IsExplicitLayout ? LayoutKind.Explicit : IsLayoutSequential ? LayoutKind.Sequential : LayoutKind.Auto); } }
        static Type[] _codes;
        public static TypeCode GetTypeCode(Type type) {
            if (type == null) return TypeCode.Empty;
            if (type.IsEnum) type = type.GetEnumUnderlyingType();
            Type[] c = _codes ?? (_codes = new Type[] { null, null, typeof(DBNull), typeof(bool), typeof(char), typeof(sbyte), typeof(byte), typeof(short), typeof(ushort), typeof(int), typeof(uint), typeof(long), typeof(ulong), typeof(float), typeof(double), typeof(decimal), typeof(DateTime), null, typeof(string) });
            for (int i = 2; i < c.Length; i++) if ((object)c[i] == type) return (TypeCode)i;
            return TypeCode.Object;
        }
        public virtual Type GetElementType() { return HasElementType ? Of(N(4)) : null; }
        public virtual int GetArrayRank() { if (!IsArray) throw new ArgumentException("Must be an array type."); return Shape == Sz ? 1 : N(5); }
        public virtual Type MakeArrayType() { return Of(Look.Make(1, _id, 0, null)); }
        public virtual Type MakeArrayType(int rank) { if (rank <= 0) throw new IndexOutOfRangeException(); return Of(Look.Make(2, _id, rank, null)); }
        public virtual Type MakePointerType() { return Of(Look.Make(3, _id, 0, null)); }
        public virtual Type MakeByRefType() { return Of(Look.Make(4, _id, 0, null)); }

        // ---- 열거형 ----
        public virtual Type GetEnumUnderlyingType() { if (!IsEnum) throw new ArgumentException("Type provided must be an Enum.", "enumType"); return Of(N(4)); }
        public virtual string[] GetEnumNames() { return Enum.GetNames(this); }
        public virtual Array GetEnumValues() { return Enum.GetValues(this); }
        public virtual string GetEnumName(object value) { return Enum.GetName(this, value); }
        public virtual bool IsEnumDefined(object value) { return Enum.IsDefined(this, value); }

        // ---- 제네릭 ----
        internal virtual int Holes { get { return Tail() != null || Shape == Var ? 0 : Look.Where(At, Look.GenParam, 2, Token).Length; } }
        public virtual bool IsGenericType { get { return Look.Args(_id).Length > 0 || Holes > 0; } }
        public virtual bool IsGenericTypeDefinition { get { return Look.Args(_id).Length == 0 && Holes > 0; } }
        public virtual bool IsConstructedGenericType { get { return Look.Args(_id).Length > 0; } }
        public virtual bool IsGenericParameter { get { return Shape == Var; } }
        public virtual int GenericParameterPosition { get { if (Shape != Var) throw new InvalidOperationException("Method may only be called on a Type for which Type.IsGenericParameter is true."); return N(4); } }
        public virtual GenericParameterAttributes GenericParameterAttributes { get { throw new InvalidOperationException("Method may only be called on a Type for which Type.IsGenericParameter is true."); } }
        public virtual Type[] GetGenericParameterConstraints() { throw new InvalidOperationException("Method may only be called on a Type for which Type.IsGenericParameter is true."); }
        public virtual bool ContainsGenericParameters { get { if (Shape == Var) return true; if (HasElementType) return GetElementType().ContainsGenericParameters; int[] a = Look.Args(_id); foreach (int i in a) if (Of(i).ContainsGenericParameters) return true; return a.Length == 0 && Holes > 0; } }
        public virtual Type[] GetGenericArguments() { int[] a = Look.Args(_id); if (a.Length > 0) return Types(a); Type[] r = new Type[Holes]; for (int i = 0; i < r.Length; i++) r[i] = Open(this, i); return r; }
        public virtual Type[] GenericTypeArguments { get { return Types(Look.Args(_id)); } }
        public virtual Type GetGenericTypeDefinition() { if (!IsGenericType) throw new InvalidOperationException("This operation is only valid on generic types."); return Of(Look.Make(0, At, N(1), null)); }
        public virtual Type MakeGenericType(params Type[] typeArguments) {
            if (typeArguments == null) throw new ArgumentNullException("typeArguments");
            if (!IsGenericTypeDefinition) throw new InvalidOperationException(this + " is not a GenericTypeDefinition. MakeGenericType may only be called on a type for which Type.IsGenericTypeDefinition is true.");
            if (typeArguments.Length != Holes) throw new ArgumentException("The number of generic arguments provided doesn't equal the arity of the generic type definition.", "instantiation");
            foreach (Type t in typeArguments) if (t is Reflection.Emit.Unbaked) return Reflection.Emit.InstType.Of(this, typeArguments);
            return Of(Look.Make(0, At, N(1), Ids(typeArguments)));
        }

        // ---- 관계 ----
        public virtual bool IsAssignableFrom(Type c) { if (c == null) return false; if ((object)c == this) return true; Type u = Nullable.GetUnderlyingType(this); return u != null ? c == u : c is Reflection.Emit.Unbaked ? Reflection.Emit.Unbaked.Fits(c, this) : Look.Casts(c._id, _id); }
        public virtual bool IsInstanceOfType(object o) { return o != null && IsAssignableFrom(o.GetType()); }
        public virtual bool IsSubclassOf(Type c) { if ((object)c == this) return false; for (Type t = BaseType; t != null; t = t.BaseType) if ((object)t == c) return true; return c == typeof(object) && !IsInterface; }
        public virtual bool IsEquivalentTo(Type other) { return (object)this == other; }
        public virtual Type[] GetInterfaces() { return Types(Look.Ifaces(_id)); }
        public Type GetInterface(string name) { return GetInterface(name, false); }
        public virtual Type GetInterface(string name, bool ignoreCase) { foreach (Type t in GetInterfaces()) if (string.Compare(t.Name, name, ignoreCase ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal) == 0 || string.Compare(t.Bare(), name, ignoreCase ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal) == 0) return t; return null; }
        public virtual InterfaceMapping GetInterfaceMap(Type interfaceType) { throw new NotSupportedException(); }

        // ---- 구성원 ----
        MemberInfo[] _members;
        internal virtual MemberInfo[] Members() {
            if (_members != null) return _members;
            List<MemberInfo> l = new List<MemberInfo>();
            int a = At, r = N(1);
            if (r != 0 && Tail() == null && Shape != Var) {
                Dictionary<int, MethodInfo> by = new Dictionary<int, MethodInfo>();
                foreach (int m in Look.Span(a, Look.TypeDef, r, 5, Look.Method)) { MethodBase b = MethodBase.Of(Look.MethodAt(_id, m, new int[0])); if (b == null) continue; l.Add(b); if (b is MethodInfo) by[m] = (MethodInfo)b; }
                foreach (int f in Look.Span(a, Look.TypeDef, r, 4, Look.Field)) l.Add(new RuntimeFieldInfo(_id, f));
                foreach (int pm in Look.Where(a, Look.PropMap, 0, r)) foreach (int p in Look.Span(a, Look.PropMap, pm, 1, Look.Prop)) {
                    RuntimePropertyInfo x = new RuntimePropertyInfo(_id, p);
                    foreach (int s in Look.Where(a, Look.Sem, 2, Look.Prop << 24 | p)) { MethodInfo m; by.TryGetValue(Look.Cell(a, Look.Sem, s, 1), out m); int k = Look.Cell(a, Look.Sem, s, 0); if (k == 2) x._get = m; else if (k == 1) x._set = m; }
                    l.Add(x);
                }
                foreach (int em in Look.Where(a, Look.EventMap, 0, r)) foreach (int e in Look.Span(a, Look.EventMap, em, 1, Look.Event)) {
                    RuntimeEventInfo x = new RuntimeEventInfo(_id, e);
                    foreach (int s in Look.Where(a, Look.Sem, 2, Look.Event << 24 | e)) { MethodInfo m; by.TryGetValue(Look.Cell(a, Look.Sem, s, 1), out m); int k = Look.Cell(a, Look.Sem, s, 0); if (k == 8) x._add = m; else if (k == 16) x._remove = m; else if (k == 32) x._raise = m; }
                    l.Add(x);
                }
            }
            return _members = l.ToArray();
        }
        internal List<T> Declared<T>() where T : MemberInfo { List<T> l = new List<T>(); foreach (MemberInfo m in Members()) { T t = m as T; if (t != null) l.Add(t); } return l; }
        static bool Right(MemberInfo m, BindingFlags f, bool own) {
            bool pub, stat, priv;
            MethodBase b = m as MethodBase;
            if (m is PropertyInfo) { PropertyInfo p = (PropertyInfo)m; b = p._get ?? p._set; pub = p._get != null && p._get.IsPublic || p._set != null && p._set.IsPublic; }
            else if (m is EventInfo) { b = ((EventInfo)m)._add; pub = b.IsPublic; }
            else pub = b != null && b.IsPublic;
            if (m is FieldInfo) { FieldInfo i = (FieldInfo)m; pub = i.IsPublic; stat = i.IsStatic; priv = i.IsPrivate; }
            else { stat = b.IsStatic; priv = b.IsPrivate; }
            if ((f & (pub ? BindingFlags.Public : BindingFlags.NonPublic)) == 0 || (f & (stat ? BindingFlags.Static : BindingFlags.Instance)) == 0) return false;
            return own || !priv && (!stat || (f & BindingFlags.FlattenHierarchy) != 0);
        }
        List<T> Pull<T>(BindingFlags f, string name) where T : MemberInfo {
            List<T> l = new List<T>();
            StringComparison how = (f & BindingFlags.IgnoreCase) != 0 ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
            bool ctor = typeof(T) == typeof(ConstructorInfo);
            for (Type t = this; t != null; t = t.BaseType) {
                foreach (T m in t.Declared<T>()) {
                    if (name != null && !string.Equals(m.Name, name, how) || !Right(m, f, (object)t == this)) continue;
                    // 물려받은 가상 메서드는 다시 쓴 것만 보인다
                    if ((object)t != this) { bool hidden = false; foreach (T o in l) if (Hides(o, m)) { hidden = true; break; } if (hidden) continue; }
                    l.Add(m);
                }
                if (ctor || (f & BindingFlags.DeclaredOnly) != 0) break;
            }
            return l;
        }
        static bool Hides(MemberInfo a, MemberInfo b) {
            if (a.Name != b.Name) return false;
            if (a is FieldInfo) return false;
            if (a is EventInfo) return true;
            MethodInfo x = a as MethodInfo, y = b as MethodInfo;
            if (a is PropertyInfo) { x = ((PropertyInfo)a)._get ?? ((PropertyInfo)a)._set; y = ((PropertyInfo)b)._get ?? ((PropertyInfo)b)._set; return x.GetParameters().Length == y.GetParameters().Length && ((PropertyInfo)a).PropertyType == ((PropertyInfo)b).PropertyType; }
            return x != null && y != null && x.IsVirtual && y.IsVirtual && (x.Attributes & MethodAttributes.NewSlot) == 0 && Pick.Same(x.GetParameters(), TypesOf(y.GetParameters()));
        }
        const BindingFlags Usual = BindingFlags.Instance | BindingFlags.Static | BindingFlags.Public;
        public MethodInfo[] GetMethods() { return GetMethods(Usual); }
        public virtual MethodInfo[] GetMethods(BindingFlags bindingAttr) { return Pull<MethodInfo>(bindingAttr, null).ToArray(); }
        public ConstructorInfo[] GetConstructors() { return GetConstructors(BindingFlags.Instance | BindingFlags.Public); }
        public virtual ConstructorInfo[] GetConstructors(BindingFlags bindingAttr) { return Pull<ConstructorInfo>(bindingAttr, null).ToArray(); }
        public FieldInfo[] GetFields() { return GetFields(Usual); }
        public virtual FieldInfo[] GetFields(BindingFlags bindingAttr) { return Pull<FieldInfo>(bindingAttr, null).ToArray(); }
        public PropertyInfo[] GetProperties() { return GetProperties(Usual); }
        public virtual PropertyInfo[] GetProperties(BindingFlags bindingAttr) { return Pull<PropertyInfo>(bindingAttr, null).ToArray(); }
        public EventInfo[] GetEvents() { return GetEvents(Usual); }
        public virtual EventInfo[] GetEvents(BindingFlags bindingAttr) { return Pull<EventInfo>(bindingAttr, null).ToArray(); }
        public Type[] GetNestedTypes() { return GetNestedTypes(BindingFlags.Public); }
        public virtual Type[] GetNestedTypes(BindingFlags bindingAttr) { List<Type> l = new List<Type>(); if (Tail() == null) foreach (int r in Look.Where(At, Look.Nested, 1, N(1))) { Type t = Of(Look.Make(0, At, Look.Cell(At, Look.Nested, r, 0), null)); if ((bindingAttr & (t.IsNestedPublic ? BindingFlags.Public : BindingFlags.NonPublic)) != 0) l.Add(t); } return l.ToArray(); }
        public Type GetNestedType(string name) { return GetNestedType(name, BindingFlags.Public); }
        public virtual Type GetNestedType(string name, BindingFlags bindingAttr) { foreach (Type t in GetNestedTypes(bindingAttr)) if (t.Name == name) return t; return null; }
        public MemberInfo[] GetMembers() { return GetMembers(Usual); }
        public virtual MemberInfo[] GetMembers(BindingFlags bindingAttr) { List<MemberInfo> l = new List<MemberInfo>(); l.AddRange(GetMethods(bindingAttr)); l.AddRange(GetConstructors(bindingAttr)); l.AddRange(GetProperties(bindingAttr)); l.AddRange(GetEvents(bindingAttr)); l.AddRange(GetFields(bindingAttr)); l.AddRange(GetNestedTypes(bindingAttr)); return l.ToArray(); }
        public MemberInfo[] GetMember(string name) { return GetMember(name, Usual); }
        public virtual MemberInfo[] GetMember(string name, MemberTypes type, BindingFlags bindingAttr) { if (name == null) throw new ArgumentNullException("name"); bool star = name.EndsWith("*", StringComparison.Ordinal), ic = (bindingAttr & BindingFlags.IgnoreCase) != 0; string n = star ? name.Substring(0, name.Length - 1) : name; StringComparison c = ic ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal; return Array.FindAll(GetMembers(bindingAttr), m => (m.MemberType & type) != 0 && (star ? m.Name.StartsWith(n, c) : m.Name.Equals(n, c))); }
        public virtual MemberInfo[] FindMembers(MemberTypes memberType, BindingFlags bindingAttr, MemberFilter filter, object filterCriteria) { return Array.FindAll(GetMembers(bindingAttr), m => (m.MemberType & memberType) != 0 && (filter == null || filter(m, filterCriteria))); }
        public virtual Type[] FindInterfaces(TypeFilter filter, object filterCriteria) { if (filter == null) throw new ArgumentNullException("filter"); return Array.FindAll(GetInterfaces(), t => filter(t, filterCriteria)); } public bool IsNestedFamORAssem { get { return ((int)Attributes & 7) == 7; } }
        public static Type GetType(string typeName, Func<AssemblyName, Assembly> assemblyResolver, Func<Assembly, string, bool, Type> typeResolver) { return GetType(typeName, assemblyResolver, typeResolver, false); } public static Type GetType(string typeName, Func<AssemblyName, Assembly> assemblyResolver, Func<Assembly, string, bool, Type> typeResolver, bool throwOnError) { int d = 0, i = 0; for (; i < typeName.Length; i++) { if (typeName[i] == '[') d++; else if (typeName[i] == ']') d--; else if (typeName[i] == ',' && d == 0) break; } Assembly a = null; if (i < typeName.Length) { AssemblyName n = new AssemblyName(typeName.Substring(i + 1).Trim()); a = assemblyResolver != null ? assemblyResolver(n) : Assembly.Load(n); if (a == null) { if (throwOnError) throw new FileNotFoundException("Could not load file or assembly '" + n + "'."); return null; } } string t = typeName.Substring(0, i).Trim(); Type r = typeResolver != null ? typeResolver(a, t, false) : a != null ? a.GetType(t, false) : GetType(t, false); if (r == null && throwOnError) throw new TypeLoadException("Could not load type '" + t + "'."); return r; }
        public virtual MemberInfo[] GetMember(string name, BindingFlags bindingAttr) { return Array.FindAll(GetMembers(bindingAttr), m => m.Name == name); }
        static T One<T>(List<T> l) where T : MemberInfo { if (l.Count == 0) return null; if (l.Count > 1 && (object)l[0].DeclaringType == l[1].DeclaringType) throw new AmbiguousMatchException("Ambiguous match found."); return l[0]; }
        public MethodInfo GetMethod(string name) { return GetMethod(name, Usual); }
        public MethodInfo GetMethod(string name, BindingFlags bindingAttr) { if (name == null) throw new ArgumentNullException("name"); return One(Pull<MethodInfo>(bindingAttr, name)); }
        public MethodInfo GetMethod(string name, Type[] types) { return GetMethod(name, Usual, null, types, null); }
        public MethodInfo GetMethod(string name, Type[] types, ParameterModifier[] modifiers) { return GetMethod(name, Usual, null, types, modifiers); }
        public MethodInfo GetMethod(string name, BindingFlags bindingAttr, Binder binder, Type[] types, ParameterModifier[] modifiers) { if (name == null) throw new ArgumentNullException("name"); if (types == null) throw new ArgumentNullException("types"); return Pick.ByTypes(Pull<MethodInfo>(bindingAttr, name), types); }
        public MethodInfo GetMethod(string name, BindingFlags bindingAttr, Binder binder, CallingConventions c, Type[] types, ParameterModifier[] modifiers) { return GetMethod(name, bindingAttr, binder, types, modifiers); }
        public ConstructorInfo GetConstructor(Type[] types) { return GetConstructor(BindingFlags.Instance | BindingFlags.Public, null, types, null); }
        public ConstructorInfo GetConstructor(BindingFlags bindingAttr, Binder binder, Type[] types, ParameterModifier[] modifiers) { if (types == null) throw new ArgumentNullException("types"); return Pick.ByTypes(Pull<ConstructorInfo>(bindingAttr, null), types); }
        public ConstructorInfo TypeInitializer { get { foreach (ConstructorInfo c in Declared<ConstructorInfo>()) if (c.IsStatic) return c; return null; } }
        public FieldInfo GetField(string name) { return GetField(name, Usual); }
        public virtual FieldInfo GetField(string name, BindingFlags bindingAttr) { if (name == null) throw new ArgumentNullException("name"); List<FieldInfo> l = Pull<FieldInfo>(bindingAttr, name); return l.Count == 0 ? null : l[0]; }
        public PropertyInfo GetProperty(string name) { return GetProperty(name, Usual); }
        public PropertyInfo GetProperty(string name, BindingFlags bindingAttr) { if (name == null) throw new ArgumentNullException("name"); return One(Pull<PropertyInfo>(bindingAttr, name)); }
        public PropertyInfo GetProperty(string name, Type returnType) { PropertyInfo p = GetProperty(name); return p == null || p.PropertyType != returnType ? null : p; }
        public PropertyInfo GetProperty(string name, Type[] types) { return GetProperty(name, Usual, null, null, types, null); }
        public PropertyInfo GetProperty(string name, Type returnType, Type[] types) { return GetProperty(name, Usual, null, returnType, types, null); }
        public PropertyInfo GetProperty(string name, BindingFlags bindingAttr, Binder binder, Type returnType, Type[] types, ParameterModifier[] modifiers) { foreach (PropertyInfo p in Pull<PropertyInfo>(bindingAttr, name)) if ((returnType == null || p.PropertyType == returnType) && Pick.Same(p.GetIndexParameters(), types)) return p; return null; }
        public EventInfo GetEvent(string name) { return GetEvent(name, Usual); }
        public virtual EventInfo GetEvent(string name, BindingFlags bindingAttr) { List<EventInfo> l = Pull<EventInfo>(bindingAttr, name); return l.Count == 0 ? null : l[0]; }
        public virtual MemberInfo[] GetDefaultMembers() { object[] a = GetCustomAttributes(typeof(DefaultMemberAttribute), true); return a.Length == 0 ? new MemberInfo[0] : GetMember(((DefaultMemberAttribute)a[0]).MemberName); }
        public object InvokeMember(string name, BindingFlags invokeAttr, Binder binder, object target, object[] args) { return InvokeMember(name, invokeAttr, binder, target, args, null, null, null); }
        public object InvokeMember(string name, BindingFlags invokeAttr, Binder binder, object target, object[] args, CultureInfo culture) { return InvokeMember(name, invokeAttr, binder, target, args, null, null, null); }
        public virtual object InvokeMember(string name, BindingFlags f, Binder binder, object target, object[] args, ParameterModifier[] modifiers, CultureInfo culture, string[] namedParameters) {
            if (args == null) args = new object[0];
            if ((f & BindingFlags.CreateInstance) != 0) return Activator.CreateInstance(this, args);
            if ((f & (BindingFlags.Public | BindingFlags.NonPublic)) == 0) f |= Usual;
            if ((f & BindingFlags.GetField) != 0) { FieldInfo i = GetField(name, f); if (i != null) return i.GetValue(target); }
            if ((f & BindingFlags.SetField) != 0) { FieldInfo i = GetField(name, f); if (i != null) { i.SetValue(target, args[0]); return null; } }
            List<MethodInfo> l = new List<MethodInfo>();
            if ((f & BindingFlags.InvokeMethod) != 0) l = Pull<MethodInfo>(f, name);
            if (l.Count == 0) foreach (PropertyInfo p in Pull<PropertyInfo>(f, name)) { MethodInfo m = (f & BindingFlags.GetProperty) != 0 ? p._get : (f & BindingFlags.SetProperty) != 0 ? p._set : null; if (m != null) l.Add(m); }
            MethodBase b = Pick.By(l.ToArray(), ref args);
            if (b == null) throw new MissingMethodException("Method '" + FullName + "." + name + "' not found.");
            return b.Invoke(target, args);
        }
        public override bool Equals(object o) { return (object)this == o; }
        public virtual bool Equals(Type o) { return (object)this == o; }
        public override int GetHashCode() { return _id * 16777619 >> 3; }
        public static bool operator ==(Type a, Type b) { return (object)a == b; }
        public static bool operator !=(Type a, Type b) { return (object)a != b; }
        public new Type GetType() { return base.GetType(); }
    }
    class RuntimeType : TypeInfo { }
}
