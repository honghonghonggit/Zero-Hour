// 실행 중에 형과 메서드를 만드는 도구(Reflection.Emit). 만든 것은 EmitImage.cs가 PE로 적고, 그것을 여느 어셈블리처럼 싣는다.
using System.Collections.Generic;
using System.Diagnostics.SymbolStore;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Security;
using System.Security.Permissions;

namespace System.Reflection.Emit {
    public struct Label : IEquatable<Label> { internal int _n; public bool Equals(Label obj) { return obj._n == _n; } public override bool Equals(object obj) { return obj is Label && ((Label)obj)._n == _n; } public override int GetHashCode() { return _n; } public static bool operator ==(Label a, Label b) { return a._n == b._n; } public static bool operator !=(Label a, Label b) { return a._n != b._n; } }
    [Serializable] public struct TypeToken : IEquatable<TypeToken> { public static readonly TypeToken Empty; internal int _v; public int Token { get { return _v; } } public bool Equals(TypeToken obj) { return obj._v == _v; } public override bool Equals(object obj) { return obj is TypeToken && ((TypeToken)obj)._v == _v; } public override int GetHashCode() { return _v; } public static bool operator ==(TypeToken a, TypeToken b) { return a._v == b._v; } public static bool operator !=(TypeToken a, TypeToken b) { return a._v != b._v; } }
    [Serializable] public struct MethodToken : IEquatable<MethodToken> { public static readonly MethodToken Empty; internal int _v; public int Token { get { return _v; } } public bool Equals(MethodToken obj) { return obj._v == _v; } public override bool Equals(object obj) { return obj is MethodToken && ((MethodToken)obj)._v == _v; } public override int GetHashCode() { return _v; } public static bool operator ==(MethodToken a, MethodToken b) { return a._v == b._v; } public static bool operator !=(MethodToken a, MethodToken b) { return a._v != b._v; } }
    [Serializable] public struct FieldToken : IEquatable<FieldToken> { public static readonly FieldToken Empty; internal int _v; public int Token { get { return _v; } } public bool Equals(FieldToken obj) { return obj._v == _v; } public override bool Equals(object obj) { return obj is FieldToken && ((FieldToken)obj)._v == _v; } public override int GetHashCode() { return _v; } public static bool operator ==(FieldToken a, FieldToken b) { return a._v == b._v; } public static bool operator !=(FieldToken a, FieldToken b) { return a._v != b._v; } }
    [Serializable] public struct ParameterToken { public static readonly ParameterToken Empty; internal int _v; public int Token { get { return _v; } } }
    [Serializable] public struct PropertyToken { public static readonly PropertyToken Empty; internal int _v; public int Token { get { return _v; } } }
    [Serializable] public struct EventToken { public static readonly EventToken Empty; internal int _v; public int Token { get { return _v; } } }
    [Serializable] public struct StringToken { internal int _v; public int Token { get { return _v; } } }
    public struct SignatureToken { public static readonly SignatureToken Empty; internal int _v; public int Token { get { return _v; } } }
    public sealed class LocalBuilder : LocalVariableInfo {
        readonly Type _t; readonly int _i; readonly bool _p; internal readonly ILGenerator _g; internal string _n;
        internal LocalBuilder(Type t, int i, bool p, ILGenerator g) { _t = t; _i = i; _p = p; _g = g; }
        public override Type LocalType { get { return _t; } } public override int LocalIndex { get { return _i; } } public override bool IsPinned { get { return _p; } }
        public void SetLocalSymInfo(string name) { _n = name; } public void SetLocalSymInfo(string name, int startOffset, int endOffset) { _n = name; }
    }
    public struct ExceptionHandler : IEquatable<ExceptionHandler> {
        readonly int _a, _b, _f, _c, _d, _t; readonly ExceptionHandlingClauseOptions _k;
        public ExceptionHandler(int tryOffset, int tryLength, int filterOffset, int handlerOffset, int handlerLength, ExceptionHandlingClauseOptions kind, int exceptionTypeToken) { _a = tryOffset; _b = tryLength; _f = filterOffset; _c = handlerOffset; _d = handlerLength; _k = kind; _t = exceptionTypeToken; }
        public int ExceptionTypeToken { get { return _t; } } public int TryOffset { get { return _a; } } public int TryLength { get { return _b; } } public int FilterOffset { get { return _f; } } public int HandlerOffset { get { return _c; } } public int HandlerLength { get { return _d; } } public ExceptionHandlingClauseOptions Kind { get { return _k; } }
        public bool Equals(ExceptionHandler o) { return o._a == _a && o._b == _b && o._f == _f && o._c == _c && o._d == _d && o._k == _k && o._t == _t; } public override bool Equals(object obj) { return obj is ExceptionHandler && Equals((ExceptionHandler)obj); } public override int GetHashCode() { return _t ^ _a ^ _b ^ _f ^ _c ^ _d ^ (int)_k; } public static bool operator ==(ExceptionHandler a, ExceptionHandler b) { return a.Equals(b); } public static bool operator !=(ExceptionHandler a, ExceptionHandler b) { return !a.Equals(b); }
    }

    // ---- 명령 적기 ----
    public class ILGenerator {
        /// 예외 구역 한 줄. Kind는 파일에 적는 값(0 잡기, 1 거르기, 2 마무리, 4 실패)
        internal sealed class Clause { internal int Kind, Try, TryEnd, At, End, Filter; internal object Type; }
        sealed class Block { internal int Start, TryEnd = -1; internal Label End; internal Clause Now; internal bool Filtering; internal List<Clause> All = new List<Clause>(); }
        struct Jump { internal int At, Size, From, To; }
        internal byte[] _b = new byte[64]; int _n; internal int _max; int _cur;
        internal readonly List<KeyValuePair<int, object>> _fix = new List<KeyValuePair<int, object>>();
        readonly List<int> _labels = new List<int>(), _depth = new List<int>(); readonly List<Jump> _jumps = new List<Jump>(); readonly Stack<Block> _open = new Stack<Block>();
        internal readonly List<Clause> _clauses = new List<Clause>(); internal readonly List<LocalBuilder> _locals = new List<LocalBuilder>();
        internal ILGenerator() { }
        public virtual int ILOffset { get { return _n; } }
        void P(int v) { if (_n == _b.Length) Array.Resize(ref _b, _n * 2); _b[_n++] = (byte)v; }
        void P4(int v) { P(v); P(v >> 8); P(v >> 16); P(v >> 24); }
        void Fix(object o) { if (o == null) throw new ArgumentNullException("arg"); _fix.Add(new KeyValuePair<int, object>(_n, o)); P4(0); }
        static readonly sbyte[] Takes = { 0, 1, 2, 1, 2, 2, 2, 3, 2, 2, 1, 2, 2, 3, 3, 3, 3, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3 }, Gives = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 1, 1, 1, 1, 1, 0, 0, 0 };
        void Stack(int d) { _cur += d; if (_cur < 0) _cur = 0; if (_cur > _max) _max = _cur; }
        void Op(OpCode o, int extra) {
            if (o.Size == 2) P(o._v >> 8);
            P(o._v);
            int up = Gives[o._q];
            Stack(-Takes[o._p]); Stack(extra < 0 ? extra : 0); Stack(up + (extra > 0 ? extra : 0));
            FlowControl f = o.FlowControl;
            if (f == FlowControl.Return || f == FlowControl.Throw) _cur = 0;
        }
        public virtual void Emit(OpCode opcode) { Op(opcode, 0); }
        public virtual void Emit(OpCode opcode, byte arg) { Op(opcode, 0); P(arg); }
        public void Emit(OpCode opcode, sbyte arg) { Op(opcode, 0); P(arg); }
        public virtual void Emit(OpCode opcode, short arg) { Op(opcode, 0); P(arg); P(arg >> 8); }
        public virtual void Emit(OpCode opcode, int arg) { Op(opcode, 0); P4(arg); }
        public virtual void Emit(OpCode opcode, long arg) { Op(opcode, 0); P4((int)arg); P4((int)(arg >> 32)); }
        public virtual void Emit(OpCode opcode, float arg) { Op(opcode, 0); foreach (byte b in BitConverter.GetBytes(arg)) P(b); }
        public virtual void Emit(OpCode opcode, double arg) { Emit(opcode, BitConverter.DoubleToInt64Bits(arg)); }
        public virtual void Emit(OpCode opcode, string str) { Op(opcode, 0); Fix(str); }
        public virtual void Emit(OpCode opcode, Type cls) { if (cls == null) throw new ArgumentNullException("cls"); Op(opcode, 0); Fix(opcode._v == 0xd0 ? new Open { O = cls } : (object)cls); }
        public virtual void Emit(OpCode opcode, FieldInfo field) { if (field == null) throw new ArgumentNullException("field"); Op(opcode, 0); Fix(field); }
        public virtual void Emit(OpCode opcode, ConstructorInfo con) { if (con == null) throw new ArgumentNullException("con"); int n = con.GetParameters().Length; Op(opcode, opcode._v == 0x73 ? -n : opcode._v == 0x28 ? -n - 1 : 0); Fix(con); }
        public virtual void Emit(OpCode opcode, MethodInfo meth) { if (meth == null) throw new ArgumentNullException("meth"); if (opcode._v == 0x28 || opcode._v == 0x6f || opcode._v == 0x73) EmitCall(opcode, meth, null); else { Op(opcode, 0); Fix(meth); } }
        public virtual void Emit(OpCode opcode, SignatureHelper signature) { Op(opcode, 0); Fix(signature); }
        public virtual void Emit(OpCode opcode, LocalBuilder local) {
            if (local == null) throw new ArgumentNullException("local");
            if (local._g != this) throw new ArgumentException("LocalBuilder not owned by this ILGenerator.", "local");
            int i = local.LocalIndex, v = opcode._v;
            if (v == 0xfe0c || v == 0x11) { if (i < 4) { Emit(i == 0 ? OpCodes.Ldloc_0 : i == 1 ? OpCodes.Ldloc_1 : i == 2 ? OpCodes.Ldloc_2 : OpCodes.Ldloc_3); return; } opcode = i < 256 ? OpCodes.Ldloc_S : OpCodes.Ldloc; }
            else if (v == 0xfe0e || v == 0x13) { if (i < 4) { Emit(i == 0 ? OpCodes.Stloc_0 : i == 1 ? OpCodes.Stloc_1 : i == 2 ? OpCodes.Stloc_2 : OpCodes.Stloc_3); return; } opcode = i < 256 ? OpCodes.Stloc_S : OpCodes.Stloc; }
            else if (v == 0xfe0d || v == 0x12) opcode = i < 256 ? OpCodes.Ldloca_S : OpCodes.Ldloca;
            Op(opcode, 0);
            if (opcode.OperandType == OperandType.InlineNone) return;
            P(i); if (opcode.OperandType == OperandType.InlineVar) P(i >> 8);
        }
        void To(int label, int size, int from) { _jumps.Add(new Jump { At = _n, Size = size, From = from, To = label }); if (_depth[label] < _cur) _depth[label] = _cur; for (int i = 0; i < size; i++) P(0); }
        public virtual void Emit(OpCode opcode, Label label) {
            Op(opcode, 0);
            int size = OpCodes.TakesSingleByteArgument(opcode) ? 1 : 4;
            if (opcode._v == 0xdd || opcode._v == 0xde) _cur = 0;
            To(label._n, size, _n + size);
            if (opcode.FlowControl == FlowControl.Branch) _cur = 0;
        }
        public virtual void Emit(OpCode opcode, Label[] labels) { if (labels == null) throw new ArgumentNullException("labels"); Op(opcode, 0); P4(labels.Length); int end = _n + 4 * labels.Length; foreach (Label l in labels) To(l._n, 4, end); }
        public virtual void EmitCall(OpCode opcode, MethodInfo methodInfo, Type[] optionalParameterTypes) {
            if (methodInfo == null) throw new ArgumentNullException("methodInfo");
            int n = methodInfo.GetParameters().Length + (optionalParameterTypes == null ? 0 : optionalParameterTypes.Length) + (methodInfo.IsStatic || opcode._v == 0x73 ? 0 : 1);
            Op(opcode, -n); if (methodInfo.ReturnType != typeof(void)) Stack(1);
            Fix(optionalParameterTypes == null || optionalParameterTypes.Length == 0 ? methodInfo : (object)new Vararg { M = methodInfo, More = optionalParameterTypes });
        }
        public virtual void EmitCalli(OpCode opcode, CallingConventions callingConvention, Type returnType, Type[] parameterTypes, Type[] optionalParameterTypes) { SignatureHelper h = SignatureHelper.GetMethodSigHelper(null, callingConvention, returnType); h.AddArguments(parameterTypes, null, null); if (optionalParameterTypes != null && optionalParameterTypes.Length > 0) { h.AddSentinel(); h.AddArguments(optionalParameterTypes, null, null); } Op(OpCodes.Calli, -(parameterTypes == null ? 0 : parameterTypes.Length) - ((callingConvention & CallingConventions.HasThis) != 0 ? 1 : 0) - 1); if (returnType != null && returnType != typeof(void)) Stack(1); Fix(h); }
        public virtual void EmitCalli(OpCode opcode, CallingConvention unmanagedCallConv, Type returnType, Type[] parameterTypes) { SignatureHelper h = SignatureHelper.GetMethodSigHelper((Module)null, unmanagedCallConv, returnType); h.AddArguments(parameterTypes, null, null); Op(OpCodes.Calli, -(parameterTypes == null ? 0 : parameterTypes.Length) - 1); if (returnType != null && returnType != typeof(void)) Stack(1); Fix(h); }
        public virtual void EmitWriteLine(string value) { Emit(OpCodes.Ldstr, value); Emit(OpCodes.Call, typeof(Console).GetMethod("WriteLine", new[] { typeof(string) })); }
        void Line(Type t) { MethodInfo m = typeof(IO.TextWriter).GetMethod("WriteLine", new[] { t }); if (m == null) throw new ArgumentException("EmitWriteLine does not support this field or local type."); Emit(OpCodes.Callvirt, m); }
        public virtual void EmitWriteLine(LocalBuilder localBuilder) { Emit(OpCodes.Call, typeof(Console).GetMethod("get_Out")); Emit(OpCodes.Ldloc, localBuilder); Line(localBuilder.LocalType); }
        public virtual void EmitWriteLine(FieldInfo fld) { Emit(OpCodes.Call, typeof(Console).GetMethod("get_Out")); if (fld.IsStatic) Emit(OpCodes.Ldsfld, fld); else { Emit(OpCodes.Ldarg_0); Emit(OpCodes.Ldfld, fld); } Line(fld.FieldType); }
        public virtual void ThrowException(Type excType) { if (excType == null) throw new ArgumentNullException("excType"); ConstructorInfo c = excType.GetConstructor(Type.EmptyTypes); if (c == null) throw new ArgumentException("The type does not have a default constructor."); Emit(OpCodes.Newobj, c); Emit(OpCodes.Throw); }
        public virtual Label DefineLabel() { _labels.Add(-1); _depth.Add(0); return new Label { _n = _labels.Count - 1 }; }
        public virtual void MarkLabel(Label loc) { int l = loc._n; if (l < 0 || l >= _labels.Count) throw new ArgumentException("Invalid Label."); if (_labels[l] != -1) throw new ArgumentException("Label multiply defined."); _labels[l] = _n; if (_depth[l] > _cur) _cur = _depth[l]; }
        public virtual LocalBuilder DeclareLocal(Type localType) { return DeclareLocal(localType, false); }
        public virtual LocalBuilder DeclareLocal(Type localType, bool pinned) { if (localType == null) throw new ArgumentNullException("localType"); LocalBuilder l = new LocalBuilder(localType, _locals.Count, pinned, this); _locals.Add(l); return l; }
        public virtual void BeginScope() { } public virtual void EndScope() { } public virtual void UsingNamespace(string usingNamespace) { } public virtual void MarkSequencePoint(ISymbolDocumentWriter document, int startLine, int startColumn, int endLine, int endColumn) { }
        // ---- 예외 구역 ----
        Block Top() { if (_open.Count == 0) throw new NotSupportedException("Not currently in an exception block."); return _open.Peek(); }
        public virtual Label BeginExceptionBlock() { Block b = new Block { Start = _n, End = DefineLabel() }; _open.Push(b); _cur = 0; return b.End; }
        void Close(Block b) { if (b.TryEnd < 0) b.TryEnd = _n; if (b.Now != null) { b.Now.End = _n; b.Now = null; } }
        void Begin(Block b, int kind, int from, int to) { b.Now = new Clause { Kind = kind, Try = from, TryEnd = to, At = _n }; b.All.Add(b.Now); }
        public virtual void BeginExceptFilterBlock() { Block b = Top(); Emit(OpCodes.Leave, b.End); Close(b); Begin(b, 1, b.Start, b.TryEnd); b.Now.Filter = _n; b.Filtering = true; _cur = 0; Stack(1); }
        public virtual void BeginCatchBlock(Type exceptionType) {
            Block b = Top();
            if (b.Filtering) { if (exceptionType != null) throw new ArgumentException("Should not specify exception type for catch clause for filter block."); Emit(OpCodes.Endfilter); b.Filtering = false; b.Now.At = _n; }
            else { if (exceptionType == null) throw new ArgumentNullException("exceptionType"); Emit(OpCodes.Leave, b.End); Close(b); Begin(b, 0, b.Start, b.TryEnd); b.Now.Type = exceptionType; }
            _cur = 0; Stack(1);
        }
        public virtual void BeginFaultBlock() { Block b = Top(); Emit(OpCodes.Leave, b.End); Close(b); Begin(b, 4, b.Start, b.TryEnd); _cur = 0; }
        public virtual void BeginFinallyBlock() {
            // 잡는 구역이 이미 있으면 마무리는 그것까지 감싼다
            Block b = Top(); bool caught = b.TryEnd >= 0;
            if (caught) Emit(OpCodes.Leave, b.End);
            if (caught) Close(b);
            MarkLabel(b.End); b.End = DefineLabel(); Emit(OpCodes.Leave, b.End);
            int end = _n; if (!caught) b.TryEnd = _n;
            Begin(b, 2, b.Start, end); _cur = 0;
        }
        public virtual void EndExceptionBlock() { Block b = Top(); if (b.Now == null) throw new InvalidOperationException("Incorrect code generation for exception block."); _open.Pop(); if (b.Now.Kind >= 2) Emit(OpCodes.Endfinally); else Emit(OpCodes.Leave, b.End); Close(b); _clauses.AddRange(b.All); MarkLabel(b.End); _cur = 0; }
        internal byte[] Finish() {
            if (_open.Count > 0) throw new NotSupportedException("The IL Generator cannot be used while there are unclosed exceptions.");
            foreach (Jump j in _jumps) {
                if (_labels[j.To] < 0) throw new ArgumentException("Label " + (j.To + 1) + " has not been marked.");
                int d = _labels[j.To] - j.From;
                if (j.Size == 1) { if (d < -128 || d > 127) throw new NotSupportedException("Illegal one-byte branch at position: " + j.At + ". Requested branch was: " + d + "."); _b[j.At] = (byte)d; }
                else for (int i = 0; i < 4; i++) _b[j.At + i] = (byte)(d >> 8 * i);
            }
            byte[] r = new byte[_n]; Buffer.BlockCopy(_b, 0, r, 0, _n); return r;
        }
    }
    public sealed class SignatureHelper {
        // 토큰은 적을 때에야 정해지므로 형을 그대로 모아 둔다
        readonly List<object> _p = new List<object>(); int _head, _n; bool _done; Type _ret; readonly bool _local; internal static readonly object Mark = new object();
        sealed class Raw { internal byte[] B; }
        SignatureHelper(int head, Type ret, bool local) { _head = head; _ret = ret; _local = local; }
        public static SignatureHelper GetLocalVarSigHelper() { return new SignatureHelper(7, null, true); } public static SignatureHelper GetLocalVarSigHelper(Module mod) { return new SignatureHelper(7, null, true); } public static SignatureHelper GetFieldSigHelper(Module mod) { return new SignatureHelper(6, null, true) { _n = -1 }; }
        public static SignatureHelper GetMethodSigHelper(Module mod, Type returnType, Type[] parameterTypes) { SignatureHelper h = new SignatureHelper(0, returnType ?? typeof(void), false); h.AddArguments(parameterTypes, null, null); return h; }
        public static SignatureHelper GetMethodSigHelper(Module mod, CallingConventions c, Type returnType) { return new SignatureHelper(((c & CallingConventions.VarArgs) != 0 ? 5 : 0) | ((c & CallingConventions.HasThis) != 0 ? 0x20 : 0), returnType ?? typeof(void), false); } public static SignatureHelper GetMethodSigHelper(CallingConventions c, Type returnType) { return GetMethodSigHelper(null, c, returnType); }
        public static SignatureHelper GetMethodSigHelper(Module mod, CallingConvention c, Type returnType) { return new SignatureHelper(c == CallingConvention.Cdecl ? 1 : c == CallingConvention.ThisCall ? 3 : c == CallingConvention.FastCall ? 4 : 2, returnType ?? typeof(void), false); } public static SignatureHelper GetMethodSigHelper(CallingConvention c, Type returnType) { return GetMethodSigHelper((Module)null, c, returnType); }
        public static SignatureHelper GetPropertySigHelper(Module mod, Type returnType, Type[] parameterTypes) { SignatureHelper h = new SignatureHelper(8, returnType, false); h.AddArguments(parameterTypes, null, null); return h; } public static SignatureHelper GetPropertySigHelper(Module mod, CallingConventions c, Type returnType, Type[] req, Type[] opt, Type[] parameterTypes, Type[][] preq, Type[][] popt) { SignatureHelper h = GetPropertySigHelper(mod, returnType, parameterTypes); if ((c & CallingConventions.HasThis) != 0) h._head |= 0x20; return h; }
        public void AddArgument(Type clsArgument) { AddArgument(clsArgument, false); }
        public void AddArgument(Type argument, bool pinned) { if (argument == null) throw new ArgumentNullException("argument"); if (_done) throw new ArgumentException("The signature is finalized."); if (pinned) _p.Add(new Raw { B = new byte[] { 0x45 } }); _p.Add(argument); if (_n >= 0) _n++; }
        public void AddArgument(Type argument, Type[] req, Type[] opt) { AddArgument(argument); }
        public void AddArguments(Type[] arguments, Type[][] req, Type[][] opt) { if (arguments != null) foreach (Type t in arguments) AddArgument(t); }
        public void AddSentinel() { _p.Add(new Raw { B = new byte[] { 0x41 } }); }
        internal byte[] Write(Image g) { Bytes b = new Bytes(); b.P1(_head); if (_n >= 0) b.Num(_n); if (!_local) g.Enc(b, _ret); foreach (object o in _p) { Raw r = o as Raw; if (r != null) b.Put(r.B); else g.Enc(b, (Type)o); } return b.Take(); }
        public byte[] GetSignature() { _done = true; return Write(new Image(new AssemblyBuilder(new AssemblyName("sig"), 0, null, false), "sig", false)); }
        public override bool Equals(object obj) { return ReferenceEquals(this, obj); } public override int GetHashCode() { return _head + _n; } public override string ToString() { return "Length: " + GetSignature().Length; }
    }
    public class CustomAttributeBuilder {
        internal ConstructorInfo Ctor; internal byte[] Blob; internal object[] Args; internal readonly List<KeyValuePair<string, object>> Names = new List<KeyValuePair<string, object>>();
        internal CustomAttributeBuilder(ConstructorInfo c, byte[] b) { if (c == null) throw new ArgumentNullException("con"); if (b == null) throw new ArgumentNullException("binaryAttribute"); Ctor = c; Blob = b; }
        public CustomAttributeBuilder(ConstructorInfo con, object[] constructorArgs) : this(con, constructorArgs, new PropertyInfo[0], new object[0], new FieldInfo[0], new object[0]) { }
        public CustomAttributeBuilder(ConstructorInfo con, object[] constructorArgs, PropertyInfo[] namedProperties, object[] propertyValues) : this(con, constructorArgs, namedProperties, propertyValues, new FieldInfo[0], new object[0]) { }
        public CustomAttributeBuilder(ConstructorInfo con, object[] constructorArgs, FieldInfo[] namedFields, object[] fieldValues) : this(con, constructorArgs, new PropertyInfo[0], new object[0], namedFields, fieldValues) { }
        public CustomAttributeBuilder(ConstructorInfo con, object[] constructorArgs, PropertyInfo[] namedProperties, object[] propertyValues, FieldInfo[] namedFields, object[] fieldValues) {
            if (con == null) throw new ArgumentNullException("con"); if (constructorArgs == null) throw new ArgumentNullException("constructorArgs"); if (namedProperties == null) throw new ArgumentNullException("namedProperties"); if (propertyValues == null) throw new ArgumentNullException("propertyValues"); if (namedFields == null) throw new ArgumentNullException("namedFields"); if (fieldValues == null) throw new ArgumentNullException("fieldValues");
            if (namedProperties.Length != propertyValues.Length || namedFields.Length != fieldValues.Length) throw new ArgumentException("Array lengths must be the same.");
            ParameterInfo[] p = con.GetParameters();
            if (p.Length != constructorArgs.Length) throw new ArgumentException("Parameter count does not match passed in argument value count.");
            Ctor = con; Args = constructorArgs;
            Bytes b = new Bytes(); b.P2(1);
            for (int i = 0; i < p.Length; i++) Value(b, p[i].ParameterType, constructorArgs[i]);
            b.P2(namedProperties.Length + namedFields.Length);
            for (int i = 0; i < namedProperties.Length; i++) { b.P1(0x54); Name(b, namedProperties[i].PropertyType, namedProperties[i].Name, propertyValues[i]); }
            for (int i = 0; i < namedFields.Length; i++) { b.P1(0x53); Name(b, namedFields[i].FieldType, namedFields[i].Name, fieldValues[i]); }
            Blob = b.Take();
        }
        void Name(Bytes b, Type t, string n, object v) { Tag(b, t); b.Text(n); Value(b, t, v); Names.Add(new KeyValuePair<string, object>(n, v)); }
        static readonly Type[] Simple = { typeof(bool), typeof(char), typeof(sbyte), typeof(byte), typeof(short), typeof(ushort), typeof(int), typeof(uint), typeof(long), typeof(ulong), typeof(float), typeof(double), typeof(string) };
        static void Tag(Bytes b, Type t) { int i = Array.IndexOf(Simple, t); if (i >= 0) b.P1(i + 2); else if (t == typeof(Type)) b.P1(0x50); else if (t == typeof(object)) b.P1(0x51); else if (t.IsArray) { b.P1(0x1d); Tag(b, t.GetElementType()); } else if (t.IsEnum) { b.P1(0x55); b.Text(t.AssemblyQualifiedName); } else throw new ArgumentException("Type '" + t + "' is not supported in a custom attribute."); }
        internal static void Value(Bytes b, Type t, object v) {
            if (t.IsEnum) { Value(b, t.GetEnumUnderlyingType(), v is Enum ? Convert.ChangeType(v, Enum.GetUnderlyingType(v.GetType()), CultureInfo.InvariantCulture) : v); return; }
            if (t == typeof(string)) { b.Text((string)v); return; }
            if (t == typeof(Type)) { Type x = (Type)v; b.Text(x == null ? null : x.AssemblyQualifiedName); return; }
            if (t == typeof(object)) { Type x = v == null ? typeof(string) : v is Type ? typeof(Type) : v.GetType(); Tag(b, x); Value(b, x, v); return; }
            if (t.IsArray) { Array a = (Array)v; if (a == null) { b.P4(-1); return; } b.P4(a.Length); foreach (object o in a) Value(b, t.GetElementType(), o); return; }
            if (v == null) throw new ArgumentNullException("constructorArgs");
            if (v.GetType() != t) v = Convert.ChangeType(v, t, CultureInfo.InvariantCulture);
            switch (Type.GetTypeCode(t)) {
                case TypeCode.Boolean: b.P1((bool)v ? 1 : 0); break; case TypeCode.Char: b.P2((char)v); break; case TypeCode.SByte: b.P1((sbyte)v); break; case TypeCode.Byte: b.P1((byte)v); break; case TypeCode.Int16: b.P2((short)v); break; case TypeCode.UInt16: b.P2((ushort)v); break;
                case TypeCode.Int32: b.P4((int)v); break; case TypeCode.UInt32: b.P4((int)(uint)v); break; case TypeCode.Int64: b.P8((long)v); break; case TypeCode.UInt64: b.P8((long)(ulong)v); break; case TypeCode.Single: b.Put(BitConverter.GetBytes((float)v)); break; case TypeCode.Double: b.P8(BitConverter.DoubleToInt64Bits((double)v)); break;
                default: throw new ArgumentException("Type '" + t + "' is not supported in a custom attribute.");
            }
        }
        /// 덩어리로만 준 것도 첫 정수 인자 정도는 읽어야 할 때가 있다
        internal int First() { if (Args != null) return Args.Length > 0 && !(Args[0] is string) && Args[0] != null ? Convert.ToInt32(Args[0], CultureInfo.InvariantCulture) : 0; return Blob.Length >= 6 ? BitConverter.ToInt32(Blob, 2) : Blob.Length >= 4 ? Blob[2] | Blob[3] << 8 : 0; }
        internal object Get(string n) { foreach (KeyValuePair<string, object> k in Names) if (k.Key == n) return k.Value; return null; }
        internal bool Is(string n) { return Ctor.DeclaringType.FullName == n; }
        internal byte[] Marshal() { return Is("System.Runtime.InteropServices.MarshalAsAttribute") ? new[] { (byte)First() } : null; }
    }

    // ---- 아직 안 굳은 형 ----
    public abstract class Unbaked : TypeInfo {
        internal Unbaked() { }
        static int _seq; readonly int _hash = System.Threading.Interlocked.Increment(ref _seq); readonly Dictionary<string, Type> _made = new Dictionary<string, Type>();
        internal override int At { get { return -1; } } internal override int Token { get { return 0; } } internal override int Holes { get { return 0; } } internal override string Tail() { return null; } internal override MemberInfo Up { get { return null; } }
        internal override MemberInfo[] Members() { throw new NotSupportedException("The invoked member is not supported before the type is created."); }
        public override int GetHashCode() { return _hash * 16777619; }
        Type Once(string k, Func<Type> f) { lock (_made) { Type t; return _made.TryGetValue(k, out t) ? t : _made[k] = f(); } }
        public override Type MakeArrayType() { return Once("[]", () => new WrapType(this, 4, 1)); } public override Type MakeArrayType(int rank) { if (rank <= 0) throw new IndexOutOfRangeException(); return Once("[" + rank, () => new WrapType(this, 5, rank)); } public override Type MakePointerType() { return Once("*", () => new WrapType(this, 6, 0)); } public override Type MakeByRefType() { return Once("&", () => new WrapType(this, 7, 0)); }
        public override Type[] GetInterfaces() { return EmptyTypes; } public override Type[] GetGenericArguments() { return EmptyTypes; } public override Type[] GenericTypeArguments { get { return IsConstructedGenericType ? GetGenericArguments() : EmptyTypes; } }
        public override bool IsGenericType { get { return false; } } public override bool IsGenericTypeDefinition { get { return false; } } public override bool IsConstructedGenericType { get { return IsGenericType && !IsGenericTypeDefinition; } } public override bool ContainsGenericParameters { get { if (IsGenericTypeDefinition || IsGenericParameter) return true; foreach (Type t in GetGenericArguments()) if (t.ContainsGenericParameters) return true; return false; } }
        public override Type GetGenericTypeDefinition() { throw new InvalidOperationException("This operation is only valid on generic types."); }
        public override RuntimeTypeHandle TypeHandle { get { throw new NotSupportedException("The invoked member is not supported in a dynamic module."); } }
        public override object[] GetCustomAttributes(Type attributeType, bool inherit) { return Values.Pack(new List<object>(), attributeType); } public override bool IsDefined(Type attributeType, bool inherit) { return false; } public override IList<CustomAttributeData> GetCustomAttributesData() { return new List<CustomAttributeData>(); }
        public override Type GetEnumUnderlyingType() { foreach (FieldInfo f in GetFields((BindingFlags)52)) return f.FieldType; throw new ArgumentException("Type provided must be an Enum.", "enumType"); }
        public override bool IsAssignableFrom(Type c) { return c != null && Fits(c, this); }
        public override string ToString() { if (IsGenericParameter) return Name; Type[] a = GetGenericArguments(); string s = IsNested ? DeclaringType.FullName + "+" + Name : string.IsNullOrEmpty(Namespace) ? Name : Namespace + "." + Name; return a.Length == 0 ? s : s + "[" + string.Join<Type>(",", a) + "]"; }
        /// c가 to의 한 가지인가. 형의 관계를 이름표로만 따라간다
        internal static bool Fits(Type c, Type to) {
            if ((object)c == to || to == typeof(object)) return true;
            TypeBuilder b = c as TypeBuilder; if ((object)b != null && (object)b._made_ != null && (object)b._made_ == to) return true;
            foreach (Type i in c.GetInterfaces()) if ((object)i == to || i is Unbaked && Fits(i, to) || !(i is Unbaked) && !(to is Unbaked) && to.IsAssignableFrom(i)) return true;
            return (object)c.BaseType != null && (c.BaseType is Unbaked || to is Unbaked ? Fits(c.BaseType, to) : to.IsAssignableFrom(c.BaseType));
        }
        /// 형 속의 빈자리를 채운다
        internal static Type Fill(Type t, Type[] ta, Type[] ma) {
            if (t == null) return null;
            if (t.IsGenericParameter) { Type[] a = t.DeclaringMethod != null ? ma : ta; return a == null || a.Length == 0 ? t : a[t.GenericParameterPosition]; }
            if (t.HasElementType) { Type e = t.GetElementType(), f = Fill(e, ta, ma); return (object)e == f ? t : t.IsByRef ? f.MakeByRefType() : t.IsPointer ? f.MakePointerType() : t.IsSZArray ? f.MakeArrayType() : f.MakeArrayType(t.GetArrayRank()); }
            if (t.IsGenericType) { Type[] g = t.GetGenericArguments(), h = new Type[g.Length]; bool same = true; for (int i = 0; i < g.Length; i++) { h[i] = Fill(g[i], ta, ma); same &= (object)g[i] == h[i]; } return same ? t : t.GetGenericTypeDefinition().MakeGenericType(h); }
            return t;
        }
    }
    /// 안 굳은 형의 배열, 포인터, 참조
    sealed class WrapType : Unbaked {
        readonly Type _e; readonly int _k, _r;
        internal WrapType(Type e, int k, int r) { _e = e; _k = k; _r = r; }
        internal override int Shape { get { return _k; } } internal override string Tail() { return _k == 4 ? "[]" : _k == 6 ? "*" : _k == 7 ? "&" : _r == 1 ? "[*]" : "[" + new string(',', _r - 1) + "]"; }
        public override Type GetElementType() { return _e; } public override int GetArrayRank() { if (_k > 5) throw new ArgumentException("Must be an array type."); return _r; }
        public override string Name { get { return _e.Name + Tail(); } } public override string Namespace { get { return _e.Namespace; } } public override string FullName { get { return _e.FullName == null ? null : _e.FullName + Tail(); } } public override string ToString() { return _e + Tail(); }
        public override Type BaseType { get { return _k <= 5 ? typeof(Array) : null; } } public override Type DeclaringType { get { return null; } } public override Assembly Assembly { get { return _e.Assembly; } } public override Module Module { get { return _e.Module; } }
        public override TypeAttributes Attributes { get { return TypeAttributes.Public; } } public override bool ContainsGenericParameters { get { return _e.ContainsGenericParameters; } }
        internal override MemberInfo[] Members() { return new MemberInfo[0]; }
    }
    /// 안 굳은 형이 끼어 있는 제네릭 형
    sealed class InstType : Unbaked {
        readonly Type _d; readonly Type[] _a; static readonly List<InstType> All = new List<InstType>();
        InstType(Type d, Type[] a) { _d = d; _a = a; }
        internal static Type Of(Type d, Type[] a) { lock (All) { foreach (InstType t in All) if ((object)t._d == d && t._a.Length == a.Length) { bool same = true; for (int i = 0; i < a.Length && same; i++) same = (object)a[i] == t._a[i]; if (same) return t; } InstType n = new InstType(d, (Type[])a.Clone()); All.Add(n); return n; } }
        internal override int Shape { get { return _d.Shape; } }
        public override string Name { get { return _d.Name; } } public override string Namespace { get { return _d.Namespace; } } public override string FullName { get { if (ContainsGenericParameters) return null; string s = _d.FullName + "["; for (int i = 0; i < _a.Length; i++) s += (i > 0 ? "," : "") + "[" + _a[i].AssemblyQualifiedName + "]"; return s + "]"; } }
        public override Type BaseType { get { return Fill(_d.BaseType, _a, null); } } public override Type DeclaringType { get { return _d.DeclaringType; } } public override Assembly Assembly { get { return _d.Assembly; } } public override Module Module { get { return _d.Module; } } public override TypeAttributes Attributes { get { return _d.Attributes; } }
        public override Type[] GetInterfaces() { return Array.ConvertAll(_d.GetInterfaces(), t => Fill(t, _a, null)); } public override Type[] GetGenericArguments() { return (Type[])_a.Clone(); } public override bool IsGenericType { get { return true; } } public override Type GetGenericTypeDefinition() { return _d; }
        internal override MemberInfo[] Members() { throw new NotSupportedException("Specified method is not supported."); }
        // 굳은 형의 원형에 안 굳은 인자를 채운 것은 멤버를 볼 수 있어야 식 나무(Expression) 같은 것이 돈다
        internal MemberInfo Of(MemberInfo m) { MethodInfo i = m as MethodInfo; if (i != null) return new Placed(this, i); ConstructorInfo c = m as ConstructorInfo; if (c != null) return new PlacedCtor(this, c); return new PlacedField(this, (FieldInfo)m); }
        internal Type[] Args { get { return _a; } }
    }
    sealed class Slot : ParameterInfo {
        readonly MemberInfo _o; readonly int _n; readonly Type _ty; readonly string _na; readonly ParameterAttributes _f;
        internal Slot(MemberInfo o, int i, Type t, string n, ParameterAttributes f) { _o = o; _n = i; _ty = t; _na = n; _f = f; }
        internal static ParameterInfo[] All(MemberInfo o, Type[] t, IList<ParameterBuilder> b) { ParameterInfo[] r = new ParameterInfo[t.Length]; for (int i = 0; i < r.Length; i++) { ParameterBuilder p = null; if (b != null) foreach (ParameterBuilder x in b) if (x.Position == i + 1) p = x; r[i] = new Slot(o, i, t[i], p == null ? null : p.Name, p == null ? 0 : p._f); } return r; }
        internal static ParameterInfo[] Fill(MemberInfo o, ParameterInfo[] p, Type[] ta, Type[] ma) { return Array.ConvertAll(p, x => (ParameterInfo)new Slot(o, x.Position, Unbaked.Fill(x.ParameterType, ta, ma), x.Name, x.Attributes)); }
        public override string Name { get { return _na; } } public override Type ParameterType { get { return _ty; } } public override int Position { get { return _n; } } public override MemberInfo Member { get { return _o; } } public override ParameterAttributes Attributes { get { return _f; } } public override object RawDefaultValue { get { return DBNull.Value; } } public override object DefaultValue { get { return DBNull.Value; } } public override bool HasDefaultValue { get { return false; } } public override int MetadataToken { get { return 0x8000000; } }
        public override object[] GetCustomAttributes(Type t, bool inherit) { return Values.Pack(new List<object>(), t); } public override bool IsDefined(Type t, bool inherit) { return false; } public override IList<CustomAttributeData> GetCustomAttributesData() { return new List<CustomAttributeData>(); } public override string ToString() { return _ty.Short() + " " + Name; }
    }
    /// 인자를 채운 제네릭 형의 메서드
    sealed class Placed : MethodInfo {
        internal readonly Type T; internal readonly MethodInfo Root;
        internal Placed(Type t, MethodInfo r) { T = t; Root = r; }
        internal override int At { get { return -1; } } internal override int Token { get { return 0; } } public override string Name { get { return Root.Name; } } public override Type DeclaringType { get { return T; } } public override Module Module { get { return Root.Module; } } public override MethodAttributes Attributes { get { return Root.Attributes; } } public override CallingConventions CallingConvention { get { return Root.CallingConvention; } } public override MethodImplAttributes GetMethodImplementationFlags() { return Root.GetMethodImplementationFlags(); }
        public override Type ReturnType { get { return Unbaked.Fill(Root.ReturnType, T.GetGenericArguments(), null); } } public override ParameterInfo[] GetParameters() { return Slot.Fill(this, Root.GetParameters(), T.GetGenericArguments(), null); } public override bool IsGenericMethod { get { return Root.IsGenericMethod; } } public override bool IsGenericMethodDefinition { get { return Root.IsGenericMethodDefinition; } } public override bool ContainsGenericParameters { get { return IsGenericMethodDefinition || T.ContainsGenericParameters; } } public override Type[] GetGenericArguments() { return Root.GetGenericArguments(); }
        public override MethodInfo GetGenericMethodDefinition() { return this; } public override MethodInfo MakeGenericMethod(params Type[] typeArguments) { return new MethodInst(this, typeArguments); } public override object[] GetCustomAttributes(Type t, bool inherit) { return Root.GetCustomAttributes(t, inherit); } public override bool IsDefined(Type t, bool inherit) { return Root.IsDefined(t, inherit); } public override object Invoke(object obj, BindingFlags f, Binder b, object[] p, CultureInfo c) { throw new NotSupportedException("Specified method is not supported."); }
        public override bool Equals(object o) { Placed p = o as Placed; return p != null && (object)p.T == T && p.Root == Root; } public override int GetHashCode() { return T.GetHashCode() ^ Root.GetHashCode(); }
    }
    sealed class PlacedCtor : ConstructorInfo {
        internal readonly Type T; internal readonly ConstructorInfo Root;
        internal PlacedCtor(Type t, ConstructorInfo r) { T = t; Root = r; }
        internal override int At { get { return -1; } } internal override int Token { get { return 0; } } public override string Name { get { return Root.Name; } } public override Type DeclaringType { get { return T; } } public override Module Module { get { return Root.Module; } } public override MethodAttributes Attributes { get { return Root.Attributes; } } public override CallingConventions CallingConvention { get { return Root.CallingConvention; } } public override MethodImplAttributes GetMethodImplementationFlags() { return Root.GetMethodImplementationFlags(); }
        public override ParameterInfo[] GetParameters() { return Slot.Fill(this, Root.GetParameters(), T.GetGenericArguments(), null); } public override bool IsGenericMethod { get { return false; } } public override bool IsGenericMethodDefinition { get { return false; } } public override Type[] GetGenericArguments() { return Type.EmptyTypes; }
    }
    sealed class PlacedField : FieldInfo {
        internal readonly Type T; internal readonly FieldInfo Root;
        internal PlacedField(Type t, FieldInfo r) { T = t; Root = r; }
        internal override int At { get { return -1; } } internal override int Token { get { return 0; } } public override string Name { get { return Root.Name; } } public override Type DeclaringType { get { return T; } } public override Module Module { get { return Root.Module; } } public override FieldAttributes Attributes { get { return Root.Attributes; } } public override Type FieldType { get { return Unbaked.Fill(Root.FieldType, T.GetGenericArguments(), null); } }
    }
    /// 형 인자를 채운 제네릭 메서드(안 굳은 것이 끼어 있을 때)
    sealed class MethodInst : MethodInfo {
        readonly MethodInfo _d; readonly Type[] _a;
        internal MethodInst(MethodInfo d, Type[] a) { _d = d; _a = (Type[])a.Clone(); }
        Type[] T { get { Type t = _d.DeclaringType; return t == null ? null : t.GetGenericArguments(); } }
        internal override int At { get { return -1; } } internal override int Token { get { return 0; } } public override string Name { get { return _d.Name; } } public override Type DeclaringType { get { return _d.DeclaringType; } } public override Module Module { get { return _d.Module; } } public override MethodAttributes Attributes { get { return _d.Attributes; } } public override CallingConventions CallingConvention { get { return _d.CallingConvention; } } public override MethodImplAttributes GetMethodImplementationFlags() { return _d.GetMethodImplementationFlags(); }
        public override Type ReturnType { get { return Unbaked.Fill(_d.ReturnType, null, _a); } } public override ParameterInfo[] GetParameters() { return Slot.Fill(this, _d.GetParameters(), null, _a); } public override bool IsGenericMethod { get { return true; } } public override bool IsGenericMethodDefinition { get { return false; } } public override bool ContainsGenericParameters { get { return true; } } public override Type[] GetGenericArguments() { return (Type[])_a.Clone(); } public override MethodInfo GetGenericMethodDefinition() { return _d; }
    }
    /// 배열에 숨은 Get, Set, Address, 생성자
    sealed class ArrayMethod : MethodInfo {
        readonly Type _t, _r; readonly string _n; readonly Type[] _p; readonly CallingConventions _c; readonly Module _m;
        internal ArrayMethod(Module m, Type t, string n, CallingConventions c, Type r, Type[] p) { _m = m; _t = t; _n = n; _c = c; _r = r ?? typeof(void); _p = p ?? Type.EmptyTypes; }
        internal override int At { get { return -1; } } internal override int Token { get { return 0; } } public override string Name { get { return _n; } } public override Type DeclaringType { get { return _t; } } public override Module Module { get { return _m; } } public override MethodAttributes Attributes { get { return MethodAttributes.Public; } } public override CallingConventions CallingConvention { get { return _c | CallingConventions.HasThis; } } public override MethodImplAttributes GetMethodImplementationFlags() { return 0; }
        public override Type ReturnType { get { return _r; } } public override ParameterInfo[] GetParameters() { return Slot.All(this, _p, null); } public override bool IsGenericMethod { get { return false; } } public override bool IsGenericMethodDefinition { get { return false; } } public override Type[] GetGenericArguments() { return Type.EmptyTypes; }
    }
}
