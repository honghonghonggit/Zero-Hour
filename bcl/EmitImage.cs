// 만들어 낸 코드를 진짜 PE 파일의 모양으로 적는다(ECMA-335 II.22~II.25). 실행할 때도 저장할 때도 같은 길을 쓴다.
// 실행할 때는 형 하나가 숨은 어셈블리 하나다. 형을 하나씩 굳혀 가며 쓰는 것이 Reflection.Emit의 약속이라, 아직 안 굳은 형은 이름으로만 가리켜 두고 부를 때 찾게 한다.
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace System.Reflection.Emit {
    /// 늘어나는 바이트 줄
    sealed class Bytes {
        internal byte[] B = new byte[64]; internal int N;
        internal void P1(int v) { if (N == B.Length) Array.Resize(ref B, N * 2); B[N++] = (byte)v; }
        internal void P2(int v) { P1(v); P1(v >> 8); }
        internal void P4(int v) { P2(v); P2(v >> 16); }
        internal void P8(long v) { P4((int)v); P4((int)(v >> 32)); }
        internal void Put(byte[] b) { Put(b, 0, b.Length); }
        internal void Put(byte[] b, int at, int n) { if (N + n > B.Length) Array.Resize(ref B, Math.Max(N + n, B.Length * 2)); Buffer.BlockCopy(b, at, B, N, n); N += n; }
        internal void Put(Bytes b) { Put(b.B, 0, b.N); }
        internal void Set4(int at, int v) { B[at] = (byte)v; B[at + 1] = (byte)(v >> 8); B[at + 2] = (byte)(v >> 16); B[at + 3] = (byte)(v >> 24); }
        internal void Pad(int a) { while (N % a != 0) P1(0); }
        /// 짧게 적은 수(II.23.2)
        internal void Num(int v) { if (v < 0x80) P1(v); else if (v < 0x4000) { P1(v >> 8 | 0x80); P1(v); } else { P1(v >> 24 | 0xc0); P1(v >> 16); P1(v >> 8); P1(v); } }
        internal void Text(string s) { if (s == null) { P1(0xff); return; } byte[] b = Encoding.UTF8.GetBytes(s); Num(b.Length); Put(b); }
        internal byte[] Take() { byte[] r = new byte[N]; Buffer.BlockCopy(B, 0, r, 0, N); return r; }
    }

    sealed class Image {
        const int Module = 0, TypeRef = 1, TypeDef = 2, Field = 4, Method = 6, Param = 8, Iface = 9, Member = 10, Constant = 11, Attr = 12, Marshal = 13, Security = 14, Layout = 15, FieldAt = 16, Alone = 17, EventMap = 18, Event = 20, PropMap = 21, Prop = 23, Sem = 24, Impl = 25, ModRef = 26, Spec = 27, PInvoke = 28, FieldRva = 29, Asm = 32, AsmRef = 35, FileT = 38, Export = 39, Res = 40, Nested = 41, GenParam = 42, MSpec = 43, Where = 44;
        // 칸의 꼴. 1 2 4 바이트 수, s 글, g GUID, b 덩어리, @n; 표 n의 줄, 소문자가 아닌 글자는 여러 표를 가리키는 칸
        static readonly string[] Shape = { "2sggg", "Rss", "4ssT@4;@6;", null, "2sb", null, "422sb@8;", null, "22s", "@2;T", "Psb", "2Cb", "AKb", "Mb", "2Db", "24@2;", "4@4;", "b", "@2;@20;", null, "2sT", "@2;@23;", null, "2sb", "2@6;H", "@2;QQ", "s", "b", "2Fs@26;", "4@4;", null, null, "422224bss", null, null, "22224bssb", null, null, "4sb", "44ssI", "44sI", "@2;@2;", "22Os", "Qb", "@42;T" };
        static readonly Dictionary<char, int[]> Codes = new Dictionary<char, int[]> {
            { 'T', new[] { 2, TypeDef, TypeRef, Spec } }, { 'C', new[] { 2, Field, Param, Prop } }, { 'A', new[] { 5, Method, Field, TypeRef, TypeDef, Param, Iface, Member, Module, Security, Prop, Event, Alone, ModRef, Spec, Asm, AsmRef, FileT, Export, Res, GenParam, Where, MSpec } },
            { 'M', new[] { 1, Field, Param } }, { 'D', new[] { 2, TypeDef, Method, Asm } }, { 'P', new[] { 3, TypeDef, TypeRef, ModRef, Method, Spec } }, { 'H', new[] { 1, Event, Prop } }, { 'Q', new[] { 1, Method, Member } }, { 'F', new[] { 1, Field, Method } },
            { 'I', new[] { 2, FileT, AsmRef, Export } }, { 'K', new[] { 3, -1, -1, Method, Member } }, { 'R', new[] { 2, Module, ModRef, AsmRef, TypeRef } }, { 'O', new[] { 1, TypeDef, Method } } };
        readonly List<int[]>[] _t = new List<int[]>[45];
        readonly Bytes _s = new Bytes(), _b = new Bytes(), _u = new Bytes(), _g = new Bytes(), _il = new Bytes(), _res = new Bytes(), _data = new Bytes();
        readonly Dictionary<string, int> _si = new Dictionary<string, int>(), _ui = new Dictionary<string, int>(), _bi = new Dictionary<string, int>(), _keys = new Dictionary<string, int>();
        readonly Dictionary<object, int> _at = new Dictionary<object, int>();
        readonly AssemblyBuilder _a; readonly bool _whole; readonly string _name;
        /// 이 그림이 가리켰지만 아직 굳지 않은 동적 메서드들
        internal readonly List<DynamicMethod> Later = new List<DynamicMethod>();

        internal Image(AssemblyBuilder a, string name, bool whole) { _a = a; _name = name; _whole = whole; for (int i = 0; i < _t.Length; i++) _t[i] = new List<int[]>(); _s.P1(0); _b.P1(0); _u.P1(0); }

        // ---- 더미 ----
        int S(string s) { if (string.IsNullOrEmpty(s)) return 0; int i; if (_si.TryGetValue(s, out i)) return i; i = _s.N; _s.Put(Encoding.UTF8.GetBytes(s)); _s.P1(0); return _si[s] = i; }
        int B(byte[] b) { if (b == null || b.Length == 0) return 0; string k = Encoding.Latin.GetString(b); int i; if (_bi.TryGetValue(k, out i)) return i; i = _b.N; _b.Num(b.Length); _b.Put(b); return _bi[k] = i; }
        int B(Bytes b) { return B(b.Take()); }
        int G(Guid g) { _g.Put(g.ToByteArray()); return _g.N / 16; }
        int U(string s) { int i; if (_ui.TryGetValue(s, out i)) return i; i = _u.N; _u.Num(s.Length * 2 + 1); bool odd = false; foreach (char c in s) { _u.P2(c); if (c >= 0x7f || c < 9 || c > 13 && c < 32 || c == 39 || c == 45) odd = true; } _u.P1(odd ? 1 : 0); return _ui[s] = i; }
        int Row(int t, params int[] v) { _t[t].Add(v); return _t[t].Count; }
        /// 같은 줄이 있으면 그것을 쓴다
        int Once(int t, params int[] v) { string k = t + ":" + string.Join(",", v); int i; return _keys.TryGetValue(k, out i) ? i : _keys[k] = Row(t, v); }

        // ---- 가리키기 ----
        int Refer(Assembly a) {
            AssemblyName n = a.GetName();
            byte[] tok = n.GetPublicKeyToken(); Version v = n.Version ?? new Version(0, 0, 0, 0);
            return AsmRef << 24 | Once(AsmRef, v.Major, v.Minor, Math.Max(v.Build, 0), Math.Max(v.Revision, 0), 0, B(tok), S(n.Name), S(n.CultureName), 0);
        }
        int Hidden(string name) { return AsmRef << 24 | Once(AsmRef, 0, 0, 0, 0, 0, 0, S(name), 0, 0); }
        static string Ns(Type t) { return t.IsNested ? null : t.Namespace; }
        /// 형의 정의를 가리키는 값(제네릭이면 원형)
        int Plain(Type t) {
            TypeBuilder b = TypeBuilder.Back(t);
            int i;
            if ((object)b != null) {
                if (_at.TryGetValue(b, out i)) return i;
                if (!_whole) return _at[b] = TypeRef << 24 | Row(TypeRef, Hidden(b.HiddenName), S(b.Name), S(b.IsNested ? null : b.Namespace));
                t = b;
            }
            else if (_at.TryGetValue(t, out i)) return i;
            int from = t.IsNested ? Plain(t.DeclaringType) : Refer(t.Assembly);
            return _at[t] = TypeRef << 24 | Row(TypeRef, from, S(t.Name), S(Ns(t)));
        }
        /// 명령에 적는 형. open이면 제네릭의 원형 그대로
        internal int TypeToken(Type t, bool open) {
            if (t.HasElementType || t.IsGenericParameter || t.IsGenericType && !(open && t.IsGenericTypeDefinition)) { Bytes b = new Bytes(); Enc(b, t); return Spec << 24 | Once(Spec, B(b)); }
            return Plain(t);
        }
        static readonly Type[] Simple = { null, typeof(void), typeof(bool), typeof(char), typeof(sbyte), typeof(byte), typeof(short), typeof(ushort), typeof(int), typeof(uint), typeof(long), typeof(ulong), typeof(float), typeof(double), typeof(string) };
        internal void Enc(Bytes b, Type t) {
            if (t.IsByRef) { b.P1(0x10); Enc(b, t.GetElementType()); return; }
            if (t.IsPointer) { b.P1(0x0f); Enc(b, t.GetElementType()); return; }
            if (t.IsArray) { bool sz = t.IsSZArray; b.P1(sz ? 0x1d : 0x14); Enc(b, t.GetElementType()); if (!sz) { int r = t.GetArrayRank(); b.Num(r); b.Num(0); b.Num(r); for (int i = 0; i < r; i++) b.Num(0); } return; }
            if (t.IsGenericParameter) { b.P1(t.DeclaringMethod != null || !(t is Unbaked) && t.DeclaringType == null && t.N(5) != 0 ? 0x1e : 0x13); b.Num(t.GenericParameterPosition); return; }
            if (t.IsGenericType) { b.P1(0x15); Def(b, t.IsGenericTypeDefinition ? t : t.GetGenericTypeDefinition()); Type[] a = t.GetGenericArguments(); b.Num(a.Length); foreach (Type x in a) Enc(b, x); return; }
            if (!(t is Unbaked)) {
                for (int i = 1; i < Simple.Length; i++) if ((object)Simple[i] == t) { b.P1(i); return; }
                if (t == typeof(object)) { b.P1(0x1c); return; }
                if (t == typeof(IntPtr)) { b.P1(0x18); return; }
                if (t == typeof(UIntPtr)) { b.P1(0x19); return; }
                if (t == typeof(TypedReference)) { b.P1(0x16); return; }
            }
            Def(b, t);
        }
        void Def(Bytes b, Type t) { b.P1(t.IsValueType ? 0x11 : 0x12); Coded(b, Plain(t)); }
        static void Coded(Bytes b, int tok) { int k = tok >> 24; b.Num((tok & 0xffffff) << 2 | (k == TypeDef ? 0 : k == TypeRef ? 1 : 2)); }
        static Type[] Of(ParameterInfo[] p) { return Type.TypesOf(p); }
        void Mods(Bytes b, Type[] req, Type[] opt) { if (req != null) foreach (Type t in req) { b.P1(0x1f); Coded(b, Plain(t)); } if (opt != null) foreach (Type t in opt) { b.P1(0x20); Coded(b, Plain(t)); } }
        Bytes MethodSig(bool stat, CallingConventions c, int gen, Type ret, Type[] p, Type[] more) {
            Bytes b = new Bytes();
            b.P1((stat ? 0 : 0x20) | ((c & CallingConventions.ExplicitThis) != 0 ? 0x40 : 0) | (gen > 0 ? 0x10 : 0) | ((c & CallingConventions.VarArgs) != 0 && gen == 0 && (c & CallingConventions.Standard) == 0 ? 5 : 0));
            if (gen > 0) b.Num(gen);
            b.Num(p.Length + (more == null ? 0 : more.Length));
            Enc(b, ret ?? typeof(void));
            foreach (Type t in p) Enc(b, t);
            if (more != null) { b.P1(0x41); foreach (Type t in more) Enc(b, t); }
            return b;
        }
        int Parent(Type t) { return t.IsGenericType || t.HasElementType ? TypeToken(t, false) : Plain(t); }
        internal int MethodToken(MethodBase m, bool open, Type[] more) {
            DynamicMethod d = m as DynamicMethod;
            if ((object)d != null) { if (!d.Done) Later.Add(d); m = d._m; }
            if (m.IsGenericMethod && !(open && m.IsGenericMethodDefinition)) {
                Type[] a = m.GetGenericArguments();
                Bytes b = new Bytes(); b.P1(0x0a); b.Num(a.Length); foreach (Type t in a) Enc(b, t);
                MethodBase o = m.IsGenericMethodDefinition ? m : ((MethodInfo)m).GetGenericMethodDefinition();
                return MSpec << 24 | Once(MSpec, MethodToken(o, true, null), B(b));
            }
            int i; Type owner = m.DeclaringType;
            MethodBase def = Root(m);
            MethodBuilder key = MethodBuilder.Back(def);
            if (key != null && owner == null) owner = key._t;
            if (more == null && key != null && _at.TryGetValue(key, out i) && (open || !owner.IsGenericType)) return i;
            if (key != null) def = key;
            MethodInfo mi = def as MethodInfo;
            Bytes sig = MethodSig(m.IsStatic, m.CallingConvention, m.IsGenericMethod ? m.GetGenericArguments().Length : 0, mi == null ? typeof(void) : mi.ReturnType, Of(def.GetParameters()), more);
            return Member << 24 | Once(Member, owner == null ? Refer(m.Module.Assembly) : Parent(owner), S(m.Name), B(sig));
        }
        /// 인자를 채운 제네릭 형의 메서드가 서명에서 따르는 원래 메서드
        static MethodBase Root(MethodBase m) {
            Placed p = m as Placed; if (p != null) return (MethodBase)p.Root; PlacedCtor c = m as PlacedCtor; if (c != null) return c.Root;
            Type t = m.DeclaringType;
            return m._id != 0 && t != null && t.IsGenericType && !t.IsGenericTypeDefinition ? MethodBase.Of(Look.MethodAt(t.GetGenericTypeDefinition()._id, m.N(1), new int[0])) : m;
        }
        internal int FieldToken(FieldInfo f) {
            int i; Type owner = f.DeclaringType;
            PlacedField p = f as PlacedField;
            FieldInfo def = p != null ? p.Root : f is FieldBuilder || !owner.IsGenericType || owner.IsGenericTypeDefinition ? f : new RuntimeFieldInfo(owner.GetGenericTypeDefinition()._id, f._row);
            FieldBuilder k = FieldBuilder.Back(def);
            if ((object)k != null) { if (_at.TryGetValue(k, out i) && !owner.IsGenericType) return i; def = k; }
            Bytes b = new Bytes(); b.P1(6); Enc(b, def.FieldType);
            return Member << 24 | Once(Member, Parent(owner), S(f.Name), B(b));
        }
        internal int Token(object o) {
            string s = o as string; if (s != null) return 0x70 << 24 | U(s);
            Open op = o as Open; if (op != null) return op.O is Type ? TypeToken((Type)op.O, true) : MethodToken((MethodBase)op.O, true, null);
            Type t = o as Type; if ((object)t != null) return TypeToken(t, false);
            FieldInfo f = o as FieldInfo; if ((object)f != null) return FieldToken(f);
            MethodBase m = o as MethodBase; if ((object)m != null) return MethodToken(m, false, null);
            Vararg v = o as Vararg; if (v != null) return MethodToken(v.M, false, v.More);
            SignatureHelper h = o as SignatureHelper; if (h != null) return Alone << 24 | Once(Alone, B(h.Write(this)));
            throw new NotSupportedException();
        }

        // ---- 형 적기 ----
        /// 먼저 번호를 모두 매긴 뒤 몸을 적는다. 몸이 서로를 가리키기 때문이다.
        internal byte[] Build(List<TypeBuilder> types, MethodInfo entry, PEFileKinds kind, string file, List<KeyValuePair<string, byte[]>> resources, bool pe64) {
            Row(Module, 0, S(file), G(_whole ? _a.Mvid : new Guid(_name.GetHashCode(), 0, 0, new byte[8])), 0, 0);
            AssemblyName n = _a.GetName();
            if (_whole) { byte[] key = n.GetPublicKey(); Version v = n.Version ?? new Version(0, 0, 0, 0); Row(Asm, 0x8004, v.Major, v.Minor, Math.Max(v.Build, 0), Math.Max(v.Revision, 0), key == null ? 0 : 1, B(key), S(n.Name), S(n.CultureName)); }
            else Row(Asm, 0x8004, 0, 0, 0, 0, 0, 0, S(_name), 0);
            List<TypeBuilder> all = new List<TypeBuilder>();
            foreach (TypeBuilder t in types) if (t.Global) all.Add(t);
            if (all.Count == 0) all.Add(null);
            foreach (TypeBuilder t in types) if (!t.Global) all.Add(t);
            for (int i = 0; i < all.Count; i++) if (all[i] != null) _at[all[i]] = TypeDef << 24 | i + 1;
            int fr = 1, mr = 1, pr = 1;
            foreach (TypeBuilder t in all) {
                if (t == null) { Row(TypeDef, 0, S("<Module>"), 0, 0, 1, 1); continue; }
                Row(TypeDef, (int)t.Attributes, S(t.Name), t.Global ? 0 : S(t.IsNested ? null : t.Namespace), 0, fr, mr);
                foreach (FieldBuilder f in t._fields) _at[f] = Field << 24 | fr++;
                foreach (MethodBuilder m in t._methods) { _at[m] = Method << 24 | mr++; _t[Method].Add(null); }
            }
            for (int i = 0; i < all.Count; i++) if (all[i] != null) Put(all[i], i + 1, ref pr);
            if (_whole) foreach (CustomAttributeBuilder c in _a._attrs) Mark(Asm << 24 | 1, c);
            if (_whole) foreach (CustomAttributeBuilder c in _a.Main._attrs) Mark(Module << 24 | 1, c);
            if (resources != null) foreach (KeyValuePair<string, byte[]> r in resources) { _res.Pad(8); Row(Res, _res.N, r.Key[0] == '-' ? 2 : 1, S(r.Key.Substring(1)), 0); _res.P4(r.Value.Length); _res.Put(r.Value); }
            return File(entry == null ? 0 : MethodToken(entry, true, null), kind, pe64);
        }
        void Mark(int on, CustomAttributeBuilder c) { Row(Attr, on, MethodToken(c.Ctor, false, null), B(c.Blob)); }
        void Marks(int on, List<CustomAttributeBuilder> l) { foreach (CustomAttributeBuilder c in l) Mark(on, c); }
        void Fixed(int on, object v) {
            if (v == DBNull.Value) return;
            Bytes b = new Bytes(); int k = 0x12;
            if (v == null) b.P4(0);
            else if (v is string) { k = 14; foreach (char c in (string)v) b.P2(c); if (((string)v).Length == 0) { Row(Constant, k, on, 0); return; } }
            else { if (v is Enum) v = Convert.ChangeType(v, Enum.GetUnderlyingType(v.GetType()), Globalization.CultureInfo.InvariantCulture); if (v is DateTime || v is decimal) return; k = Array.IndexOf(Simple, v.GetType()); CustomAttributeBuilder.Value(b, v.GetType(), v); }
            Row(Constant, k, on, B(b));
        }
        void Holes(int on, GenericTypeParameterBuilder[] g) {
            if (g == null) return;
            for (int i = 0; i < g.Length; i++) {
                int r = Row(GenParam, i, (int)g[i].GenericParameterAttributes, on, S(g[i].Name));
                if ((object)g[i]._base != null && g[i]._base != typeof(object)) Row(Where, r, TypeToken(g[i]._base, false));
                foreach (Type t in g[i]._ifaces) Row(Where, r, TypeToken(t, false));
                Marks(GenParam << 24 | r, g[i]._attrs);
            }
        }
        void Put(TypeBuilder t, int row, ref int pr) {
            int me = TypeDef << 24 | row;
            if ((object)t.BaseType != null) _t[TypeDef][row - 1][3] = TypeToken(t.BaseType, false);
            foreach (Type i in t._ifaces) Row(Iface, row, TypeToken(i, false));
            if (t._size > 0 || t._pack > 0) Row(Layout, t._pack, t._size, row);
            if (_whole && t.IsNested) Row(Nested, row, Plain(t.DeclaringType) & 0xffffff);
            Holes(me, t._holes); Marks(me, t._attrs);
            foreach (FieldBuilder f in t._fields) {
                Bytes b = new Bytes(); b.P1(6); Mods(b, f._req, f._opt); Enc(b, f.FieldType);
                int r = Row(Field, (int)f.Attributes, S(f.Name), B(b)), on = Field << 24 | r;
                if (f._const != DBNull.Value) Fixed(on, f._const);
                if (f._offset >= 0) Row(FieldAt, f._offset, r);
                if (f._data != null) { _data.Pad(8); Row(FieldRva, _data.N, r); _data.Put(f._data); }
                if (f._marshal != null) Row(Marshal, on, B(f._marshal));
                Marks(on, f._attrs);
            }
            foreach (MethodBuilder m in t._methods) {
                int r = _at[m] & 0xffffff, on = Method << 24 | r, rva = 0;
                if (m._il != null || m._raw != null) { _il.Pad(4); rva = _il.N + 1; Body(m); }
                Bytes sig = MethodSig(m.IsStatic, m._conv, m._holes == null ? 0 : m._holes.Length, m.ReturnType, m._types, null);
                _t[Method][r - 1] = new[] { rva, (int)m.GetMethodImplementationFlags(), (int)m.Attributes, S(m.Name), B(sig), pr };
                foreach (ParameterBuilder p in m.Sorted()) {
                    int pt = Param << 24 | pr++;
                    Row(Param, (int)p._f, p.Position, S(p.Name));
                    if (p._const != DBNull.Value) Fixed(pt, p._const);
                    if (p._marshal != null) Row(Marshal, pt, B(p._marshal));
                    Marks(pt, p._attrs);
                }
                Holes(on, m._holes); Marks(on, m._attrs);
                if (m._dll != null) Row(PInvoke, m._dllFlags, on, S(m._entry ?? m.Name), Once(ModRef, S(m._dll)));
            }
            foreach (KeyValuePair<MethodInfo, MethodInfo> o in t._overs) Row(Impl, row, MethodToken(o.Key, true, null), MethodToken(o.Value, true, null));
            if (t._props.Count > 0) {
                Row(PropMap, row, _t[Prop].Count + 1);
                foreach (PropertyBuilder p in t._props) {
                    Bytes b = new Bytes(); b.P1(p._stat ? 8 : 0x28); b.Num(p._types.Length); Enc(b, p.PropertyType); foreach (Type x in p._types) Enc(b, x);
                    int on = Prop << 24 | Row(Prop, (int)p.Attributes, S(p.Name), B(b));
                    if (p._const != DBNull.Value) Fixed(on, p._const);
                    if (p._get != null) Row(Sem, 2, _at[p._get] & 0xffffff, on);
                    if (p._set != null) Row(Sem, 1, _at[p._set] & 0xffffff, on);
                    foreach (MethodBuilder m in p._others) Row(Sem, 4, _at[m] & 0xffffff, on);
                    Marks(on, p._attrs);
                }
            }
            if (t._events.Count > 0) {
                Row(EventMap, row, _t[Event].Count + 1);
                foreach (EventBuilder e in t._events) {
                    int on = Event << 24 | Row(Event, (int)e._f, S(e._n), TypeToken(e._type, false));
                    if (e._add != null) Row(Sem, 8, _at[e._add] & 0xffffff, on);
                    if (e._remove != null) Row(Sem, 16, _at[e._remove] & 0xffffff, on);
                    if (e._raise != null) Row(Sem, 32, _at[e._raise] & 0xffffff, on);
                    foreach (MethodBuilder m in e._others) Row(Sem, 4, _at[m] & 0xffffff, on);
                    Marks(on, e._attrs);
                }
            }
        }
        void Body(MethodBuilder m) {
            ILGenerator g = m._il; byte[] code; int locals = 0, max;
            if (g == null) { code = m.Patch(this, m._raw); max = m._rawMax; if (m._rawLocals != null && m._rawLocals.Length > 1) locals = Alone << 24 | Once(Alone, B(m._rawLocals)); }
            else {
                code = g.Finish(); max = g._max;
                foreach (KeyValuePair<int, object> f in g._fix) { int v = Token(f.Value); for (int i = 0; i < 4; i++) code[f.Key + i] = (byte)(v >> 8 * i); }
                if (g._locals.Count > 0) { Bytes b = new Bytes(); b.P1(7); b.Num(g._locals.Count); foreach (LocalBuilder l in g._locals) { if (l.IsPinned) b.P1(0x45); Enc(b, l.LocalType); } locals = Alone << 24 | Once(Alone, B(b)); }
            }
            List<ILGenerator.Clause> c = g == null ? m._rawClauses : g._clauses;
            bool more = c != null && c.Count > 0;
            _il.P2(0x3003 | (more ? 8 : 0) | (m.InitLocals ? 16 : 0)); _il.P2(max); _il.P4(code.Length); _il.P4(locals); _il.Put(code);
            if (!more) return;
            _il.Pad(4); _il.P4(0x41 | c.Count * 24 + 4 << 8);
            foreach (ILGenerator.Clause x in c) { _il.P4(x.Kind); _il.P4(x.Try); _il.P4(x.TryEnd - x.Try); _il.P4(x.At); _il.P4(x.End - x.At); _il.P4(x.Kind == 0 ? TypeToken(x.Type is int ? m.Caught((int)x.Type) : (Type)x.Type, false) : x.Kind == 1 ? x.Filter : 0); }
        }

        // ---- 파일로 ----
        int Wide(char c) { int[] k = Codes[c]; int top = 0; for (int i = 1; i < k.Length; i++) if (k[i] >= 0) top = Math.Max(top, _t[k[i]].Count); return top < 1 << 16 - k[0] ? 2 : 4; }
        static int Code(char c, int tok) { int[] k = Codes[c]; return (tok & 0xffffff) << k[0] | (tok == 0 ? 0 : Array.IndexOf(k, tok >> 24, 1) - 1); }
        void Order(int t, char kind, int col) { List<int[]> l = new List<int[]>(); foreach (int[] r in _t[t]) l.Add(r); _t[t].Clear(); _t[t].AddRange(Linq.Enumerable.OrderBy(l, r => kind == '-' ? r[col] : Code(kind, r[col]))); }
        byte[] Tables(int ilAt, int dataAt) {
            // 제네릭 자리는 차례를 바꾸면 그것을 가리키던 줄도 고쳐야 한다
            List<int[]> old = new List<int[]>(_t[GenParam]);
            _t[GenParam].Clear(); _t[GenParam].AddRange(Linq.Enumerable.OrderBy(old, r => (long)Code('O', r[2]) << 16 | (uint)r[0]));
            foreach (int[] r in _t[Where]) r[0] = _t[GenParam].IndexOf(old[r[0] - 1]) + 1;
            foreach (int[] r in _t[Attr]) if (r[0] >> 24 == GenParam) r[0] = GenParam << 24 | _t[GenParam].IndexOf(old[(r[0] & 0xffffff) - 1]) + 1;
            Order(Iface, '-', 0); Order(Constant, 'C', 1); Order(Attr, 'A', 0); Order(Marshal, 'M', 0); Order(Layout, '-', 2); Order(FieldAt, '-', 1); Order(Sem, 'H', 2); Order(Impl, '-', 0); Order(PInvoke, 'F', 1); Order(FieldRva, '-', 1); Order(Nested, '-', 0); Order(Where, '-', 0);
            Bytes o = new Bytes();
            bool s4 = _s.N >= 65536, b4 = _b.N >= 65536;
            o.P4(0); o.P1(2); o.P1(0); o.P1((s4 ? 1 : 0) | (b4 ? 4 : 0)); o.P1(1);
            long valid = 0; for (int i = 0; i < _t.Length; i++) if (_t[i].Count > 0) valid |= 1L << i;
            o.P8(valid); o.P8(0x16003301fa00);
            foreach (List<int[]> t in _t) if (t.Count > 0) o.P4(t.Count);
            for (int i = 0; i < _t.Length; i++) {
                if (_t[i].Count == 0) continue;
                List<int[]> cols = new List<int[]>(); // (꼴, 너비)
                string sh = Shape[i];
                for (int c = 0; c < sh.Length; c++) {
                    char k = sh[c];
                    if (k == '@') { int e = sh.IndexOf(';', c); cols.Add(new[] { '-', _t[int.Parse(sh.Substring(c + 1, e - c - 1))].Count < 65536 ? 2 : 4 }); c = e; }
                    else if (k <= '9') cols.Add(new[] { '-', k - '0' });
                    else if (k == 's') cols.Add(new[] { '-', s4 ? 4 : 2 });
                    else if (k == 'b') cols.Add(new[] { '-', b4 ? 4 : 2 });
                    else if (k == 'g') cols.Add(new[] { '-', 2 });
                    else cols.Add(new[] { k, Wide(k) });
                }
                foreach (int[] r in _t[i]) for (int c = 0; c < cols.Count; c++) {
                    int v = r[c];
                    if (i == Method && c == 0 && v > 0) v = ilAt + v - 1;
                    if (i == FieldRva && c == 0) v += dataAt;
                    if (cols[c][0] != '-') v = Code((char)cols[c][0], v);
                    if (cols[c][1] == 2) o.P2(v); else o.P4(v);
                }
            }
            o.Pad(4);
            return o.Take();
        }
        byte[] File(int entry, PEFileKinds kind, bool pe64) {
            const int Rva = 0x2000, Head = 0x200;
            Bytes x = new Bytes();
            if (!pe64) { x.P8(0); } // 불러올 주소 표(뒤에서 채움)
            int cli = x.N; for (int i = 0; i < 72; i++) x.P1(0);
            x.Pad(4); int il = x.N; x.Put(_il);
            x.Pad(8); int data = x.N; x.Put(_data);
            x.Pad(4); int res = x.N; x.Put(_res);
            x.Pad(4); int meta = x.N;
            byte[] tables = Tables(Rva + il, Rva + data);
            _s.Pad(4); _u.Pad(4); _b.Pad(4);
            Bytes m = new Bytes(); m.P4(0x424a5342); m.P2(1); m.P2(1); m.P4(0); m.P4(12); m.Put(Encoding.ASCII.GetBytes("v4.0.30319\0\0")); m.P2(0); m.P2(5);
            string[] nm = { "#~", "#Strings", "#US", "#GUID", "#Blob" }; int[] sz = { tables.Length, _s.N, _u.N, _g.N, _b.N };
            int at = m.N; foreach (string s in nm) at += 8 + (s.Length + 4) / 4 * 4;
            for (int i = 0; i < 5; i++) { m.P4(at); m.P4(sz[i]); m.Put(Encoding.ASCII.GetBytes(nm[i])); m.P1(0); m.Pad(4); at += sz[i]; }
            m.Put(tables); m.Put(_s); m.Put(_u); m.Put(_g); m.Put(_b);
            x.Put(m); int metaLen = x.N - meta;
            // 윈도우가 .NET 실행기를 부르게 하는 불러오기 표와 첫 명령
            int imp = 0, start = 0, impLen = 0;
            if (!pe64) {
                x.Pad(4); imp = x.N; string fn = kind == PEFileKinds.Dll ? "_CorDllMain" : "_CorExeMain";
                int look = imp + 40, name = look + 8, dll = name + 14;
                x.P4(Rva + look); x.P4(0); x.P4(0); x.P4(Rva + dll); x.P4(Rva); for (int i = 0; i < 5; i++) x.P4(0);
                x.P4(Rva + name); x.P4(0); x.P2(0); x.Put(Encoding.ASCII.GetBytes(fn)); x.P1(0); x.Put(Encoding.ASCII.GetBytes("mscoree.dll")); x.P1(0); impLen = x.N - imp;
                x.Pad(4); x.P2(0); start = x.N; x.P1(0xff); x.P1(0x25); x.P4(0x400000 + Rva); x.Set4(0, Rva + name);
            }
            x.Set4(cli, 72); x.Set4(cli + 4, 2 | 5 << 16); x.Set4(cli + 8, Rva + meta); x.Set4(cli + 12, metaLen); x.Set4(cli + 16, 1); x.Set4(cli + 20, entry); x.Set4(cli + 24, _res.N == 0 ? 0 : Rva + res); x.Set4(cli + 28, _res.N);
            int size = x.N; x.Pad(512);
            int relocRva = Rva + (x.N + 0x1fff) / 0x2000 * 0x2000;
            Bytes o = new Bytes();
            byte[] dos = new byte[128]; dos[0] = (byte)'M'; dos[1] = (byte)'Z'; dos[0x3c] = 0x80; o.Put(dos);
            o.P4(0x4550); o.P2(pe64 ? 0x8664 : 0x14c); o.P2(pe64 ? 1 : 2); o.P4(0); o.P4(0); o.P4(0); o.P2(pe64 ? 0xf0 : 0xe0); o.P2((pe64 ? 0x22 : 0x102) | (kind == PEFileKinds.Dll ? 0x2000 : 0));
            o.P2(pe64 ? 0x20b : 0x10b); o.P2(8); o.P4(x.N); o.P4(pe64 ? 0 : 512); o.P4(0); o.P4(pe64 ? 0 : Rva + start); o.P4(Rva); if (!pe64) o.P4(relocRva);
            if (pe64) o.P8(0x400000); else o.P4(0x400000); o.P4(0x2000); o.P4(512); o.P4(4); o.P4(0); o.P4(4); o.P4(0); o.P4(pe64 ? relocRva : relocRva + 0x2000); o.P4(Head); o.P4(0); o.P2(kind == PEFileKinds.WindowApplication ? 2 : 3); o.P2(0x8540);
            if (pe64) { o.P8(0x400000); o.P8(0x4000); o.P8(0x100000); o.P8(0x2000); } else { o.P4(0x100000); o.P4(0x1000); o.P4(0x100000); o.P4(0x1000); }
            o.P4(0); o.P4(16);
            for (int i = 0; i < 16; i++) { if (i == 1 && !pe64) { o.P4(Rva + imp); o.P4(impLen); } else if (i == 5 && !pe64) { o.P4(relocRva); o.P4(12); } else if (i == 12 && !pe64) { o.P4(Rva); o.P4(8); } else if (i == 14) { o.P4(Rva + cli); o.P4(72); } else o.P8(0); }
            o.Put(Encoding.ASCII.GetBytes(".text\0\0\0")); o.P4(size); o.P4(Rva); o.P4(x.N); o.P4(Head); o.P8(0); o.P4(0); o.P4(0x60000020);
            if (!pe64) { o.Put(Encoding.ASCII.GetBytes(".reloc\0\0")); o.P4(12); o.P4(relocRva); o.P4(512); o.P4(Head + x.N); o.P8(0); o.P4(0); o.P4(0x42000040); }
            o.Pad(Head); o.Put(x);
            if (!pe64) { int r = Rva + start + 2; o.P4(r & ~0xfff); o.P4(12); o.P2(0x3000 | r & 0xfff); o.P2(0); o.Pad(512); }
            return o.Take();
        }
    }
    /// 원형 그대로 가리키라는 표시(ldtoken)
    sealed class Open { internal object O; }
    sealed class Vararg { internal MethodBase M; internal Type[] More; }
}
