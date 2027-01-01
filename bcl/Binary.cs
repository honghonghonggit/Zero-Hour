// 물건을 통째로 글자열(바이트)로 적고 되살리는 BinaryFormatter. 형식은 공개된 [MS-NRBF]를 따른다.
// 기본 형들의 안 필드 이름은 진짜와 달라서, 우리끼리 적고 읽는 것과 진짜가 적은 간단한 물건을 읽는 데까지만 맞는다.
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Text;

namespace System.Runtime.Serialization {
    public static class FormatterServices {
        public static object GetUninitializedObject(Type type) { return RuntimeHelpers.GetUninitializedObject(type); }
        public static object GetSafeUninitializedObject(Type type) { return RuntimeHelpers.GetUninitializedObject(type); }
        public static MemberInfo[] GetSerializableMembers(Type type) { return GetSerializableMembers(type, new StreamingContext(StreamingContextStates.All)); }
        public static MemberInfo[] GetSerializableMembers(Type type, StreamingContext context) { List<MemberInfo> l = new List<MemberInfo>(); for (Type t = type; t != null && t != typeof(object); t = t.BaseType) { if (!t.IsSerializable) throw new SerializationException("Type '" + t + "' in Assembly '" + t.Assembly + "' is not marked as serializable."); foreach (FieldInfo f in t.GetFields(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly)) if (!f.IsNotSerialized) l.Add(f); } return l.ToArray(); }
        public static object[] GetObjectData(object obj, MemberInfo[] members) { object[] r = new object[members.Length]; for (int i = 0; i < r.Length; i++) r[i] = ((FieldInfo)members[i]).GetValue(obj); return r; }
        public static object PopulateObjectMembers(object obj, MemberInfo[] members, object[] data) { for (int i = 0; i < members.Length; i++) if (data[i] != null) ((FieldInfo)members[i]).SetValue(obj, data[i]); return obj; }
        public static Type GetTypeFromAssembly(Assembly assem, string name) { return assem.GetType(name); }
        internal static void Call(object o, Type mark, StreamingContext c) { List<MethodInfo> l = new List<MethodInfo>(); for (Type t = o.GetType(); t != null && t != typeof(object); t = t.BaseType) foreach (MethodInfo m in t.GetMethods(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly)) if (m.IsDefined(mark, false)) l.Insert(0, m); foreach (MethodInfo m in l) m.Invoke(o, new object[] { c }); }
    }
    [Serializable] public abstract class SerializationBinder { public abstract Type BindToType(string assemblyName, string typeName); public virtual void BindToName(Type serializedType, out string assemblyName, out string typeName) { assemblyName = null; typeName = null; } }
    [Serializable] public class ObjectIDGenerator { Dictionary<object, long> _d = new Dictionary<object, long>(Same.One); long _n; sealed class Same : IEqualityComparer<object> { internal static readonly Same One = new Same(); bool IEqualityComparer<object>.Equals(object a, object b) { return ReferenceEquals(a, b); } int IEqualityComparer<object>.GetHashCode(object o) { return RuntimeHelpers.GetHashCode(o); } } public virtual long GetId(object obj, out bool firstTime) { long v; firstTime = !_d.TryGetValue(obj, out v); if (firstTime) _d[obj] = v = ++_n; return v; } public virtual long HasId(object obj, out bool firstTime) { long v; firstTime = !_d.TryGetValue(obj, out v); return firstTime ? 0 : v; } }
    public class SurrogateSelector : ISurrogateSelector { Dictionary<Type, ISerializationSurrogate> _d = new Dictionary<Type, ISerializationSurrogate>(); ISurrogateSelector _next; public virtual void AddSurrogate(Type type, StreamingContext context, ISerializationSurrogate surrogate) { _d.Add(type, surrogate); } public virtual void RemoveSurrogate(Type type, StreamingContext context) { _d.Remove(type); } public virtual void ChainSelector(ISurrogateSelector selector) { _next = selector; } public virtual ISurrogateSelector GetNextSelector() { return _next; } public virtual ISerializationSurrogate GetSurrogate(Type type, StreamingContext context, out ISurrogateSelector selector) { ISerializationSurrogate s; if (_d.TryGetValue(type, out s)) { selector = this; return s; } if (_next != null) return _next.GetSurrogate(type, context, out selector); selector = null; return null; } }
}
namespace System {
    using System.Runtime.Serialization;
    // 형, 어셈블리, DBNull은 이름만 적었다가 되살릴 때 다시 찾는다
    [Serializable] sealed class UnitySerializationHolder : ISerializable, IObjectReference {
        string _d, _a; int _k; internal UnitySerializationHolder(string data, int kind, string asm) { _d = data; _k = kind; _a = asm; }
        UnitySerializationHolder(SerializationInfo i, StreamingContext c) { _d = i.GetString("Data"); _k = i.GetInt32("UnityType"); _a = i.GetString("AssemblyName"); }
        void ISerializable.GetObjectData(SerializationInfo i, StreamingContext c) { i.AddValue("Data", _d, typeof(string)); i.AddValue("UnityType", _k); i.AddValue("AssemblyName", _a, typeof(string)); }
        object IObjectReference.GetRealObject(StreamingContext c) { if (_k == 2) return DBNull.Value; if (_k == 6) return Assembly.Load(_a); Type t = Type.GetType(_d) ?? Type.GetType(_d + ", " + _a); if (t == null) throw new SerializationException("Unable to load type " + _d + " required for deserialization."); return t; }
    }
    [Serializable] sealed class DelegateSerializationHolder : ISerializable, IObjectReference {
        [Serializable] internal class DelegateEntry { internal string type, assembly; internal object target; internal string targetTypeAssembly, targetTypeName, methodName; internal DelegateEntry delegateEntry; }
        DelegateEntry _e; Delegate _d; internal DelegateSerializationHolder(Delegate d) { _d = d; }
        DelegateSerializationHolder(SerializationInfo i, StreamingContext c) { _e = (DelegateEntry)i.GetValue("Delegate", typeof(DelegateEntry)); }
        void ISerializable.GetObjectData(SerializationInfo i, StreamingContext c) { foreach (Delegate d in _d.GetInvocationList()) { MethodInfo m = d.Method; _e = new DelegateEntry { type = d.GetType().FullName, assembly = d.GetType().Assembly.FullName, target = d.Target, targetTypeAssembly = m.DeclaringType.Assembly.FullName, targetTypeName = m.DeclaringType.FullName, methodName = m.Name, delegateEntry = _e }; } i.AddValue("Delegate", _e, typeof(DelegateEntry)); }
        object IObjectReference.GetRealObject(StreamingContext c) { Delegate all = null; for (DelegateEntry e = _e; e != null; e = e.delegateEntry) { Type t = Type.GetType(e.type + ", " + e.assembly, true), on = Type.GetType(e.targetTypeName + ", " + e.targetTypeAssembly, true); all = Delegate.Combine(e.target != null ? Delegate.CreateDelegate(t, e.target, e.methodName) : Delegate.CreateDelegate(t, on, e.methodName), all); } return all; }
    }
}
namespace System.Runtime.Remoting.Messaging { [Serializable] public class Header { public string HeaderNamespace; public bool MustUnderstand; public string Name; public object Value; public Header(string _Name, object _Value) { Name = _Name; Value = _Value; } } public delegate object HeaderHandler(Header[] headers); }
namespace System.Runtime.Serialization {
    public interface IFormatter { object Deserialize(Stream serializationStream); void Serialize(Stream serializationStream, object graph); ISurrogateSelector SurrogateSelector { get; set; } SerializationBinder Binder { get; set; } StreamingContext Context { get; set; } }
}
namespace System.Runtime.Remoting.Messaging { public interface IRemotingFormatter : System.Runtime.Serialization.IFormatter { object Deserialize(Stream serializationStream, HeaderHandler handler); void Serialize(Stream serializationStream, object graph, Header[] headers); } }
namespace System.Runtime.Serialization.Formatters.Binary {
    public sealed class BinaryFormatter : System.Runtime.Remoting.Messaging.IRemotingFormatter {
        public BinaryFormatter() : this(null, new StreamingContext(StreamingContextStates.All)) { }
        public BinaryFormatter(ISurrogateSelector selector, StreamingContext context) { SurrogateSelector = selector; Context = context; AssemblyFormat = FormatterAssemblyStyle.Simple; TypeFormat = FormatterTypeStyle.TypesAlways; FilterLevel = TypeFilterLevel.Full; }
        public ISurrogateSelector SurrogateSelector { get; set; }
        public SerializationBinder Binder { get; set; }
        public StreamingContext Context { get; set; }
        public FormatterAssemblyStyle AssemblyFormat { get; set; }
        public FormatterTypeStyle TypeFormat { get; set; }
        public TypeFilterLevel FilterLevel { get; set; }
        public void Serialize(Stream serializationStream, object graph) { if (serializationStream == null) throw new ArgumentNullException("serializationStream"); if (graph == null) throw new ArgumentNullException("graph"); new Out(this, serializationStream).Run(graph); }
        public void Serialize(Stream serializationStream, object graph, System.Runtime.Remoting.Messaging.Header[] headers) { Serialize(serializationStream, graph); }
        public object Deserialize(Stream serializationStream) { if (serializationStream == null) throw new ArgumentNullException("serializationStream"); if (serializationStream.CanSeek && serializationStream.Length == 0) throw new SerializationException("Attempting to deserialize an empty stream."); return new In(this, serializationStream).Run(); }
        public object Deserialize(Stream serializationStream, System.Runtime.Remoting.Messaging.HeaderHandler handler) { return Deserialize(serializationStream); }

        // 기본 값의 번호
        static readonly Type[] Prim = { null, typeof(bool), typeof(byte), typeof(char), null, typeof(decimal), typeof(double), typeof(short), typeof(int), typeof(long), typeof(sbyte), typeof(float), typeof(TimeSpan), typeof(DateTime), typeof(ushort), typeof(uint), typeof(ulong) };
        static int Code(Type t) { return t == null || t.IsEnum ? 0 : Math.Max(0, Array.IndexOf(Prim, t, 1)); }

        sealed class Out {
            BinaryFormatter f; BinaryWriter w; Dictionary<object, int> ids = new Dictionary<object, int>(new Same()); Queue<object> todo = new Queue<object>(); Dictionary<string, int> libs = new Dictionary<string, int>(), classes = new Dictionary<string, int>(); int next = 1;
            sealed class Same : IEqualityComparer<object> { bool IEqualityComparer<object>.Equals(object a, object b) { return ReferenceEquals(a, b); } int IEqualityComparer<object>.GetHashCode(object o) { return RuntimeHelpers.GetHashCode(o); } }
            internal Out(BinaryFormatter x, Stream s) { f = x; w = new BinaryWriter(s, Encoding.UTF8); }
            internal void Run(object g) { w.Write((byte)0); w.Write(1); w.Write(-1); w.Write(1); w.Write(0); Id(g); while (todo.Count > 0) One(todo.Dequeue()); w.Write((byte)11); w.Flush(); }
            int Id(object o) { int i; if (!ids.TryGetValue(o, out i)) { ids[o] = i = next++; todo.Enqueue(o); if (!(o is string || o is Array)) FormatterServices.Call(o, typeof(OnSerializingAttribute), f.Context); } return i; }
            static bool Core(Type t) { return t.Assembly == typeof(object).Assembly; }
            int Lib(Type t) { string a = t.Assembly.FullName; int i; if (!libs.TryGetValue(a, out i)) { libs[a] = i = next++; w.Write((byte)12); w.Write(i); w.Write(a); } return i; }
            void Prime(object v, int c) { switch (c) { case 1: w.Write((bool)v); break; case 2: w.Write((byte)v); break; case 3: w.Write((char)v); break; case 5: w.Write(((decimal)v).ToString(CultureInfo.InvariantCulture)); break; case 6: w.Write((double)v); break; case 7: w.Write((short)v); break; case 8: w.Write((int)v); break; case 9: w.Write((long)v); break; case 10: w.Write((sbyte)v); break; case 11: w.Write((float)v); break; case 12: w.Write(((TimeSpan)v).Ticks); break; case 13: w.Write(((DateTime)v).ToBinary()); break; case 14: w.Write((ushort)v); break; case 15: w.Write((uint)v); break; case 16: w.Write((ulong)v); break; } }
            // 값 하나. 문자열과 값 형은 그 자리에, 나머지는 번호만 적고 뒤로 미룬다
            void Item(object v, Type want) {
                if (v == null) { w.Write((byte)10); return; }
                Type t = v.GetType(); int c = Code(t);
                if (c != 0) { if (want == t) { Prime(v, c); return; } w.Write((byte)8); w.Write((byte)c); Prime(v, c); return; }
                if (t.IsValueType) { Class(v, next++); return; }
                int i; if (v is string && !ids.TryGetValue(v, out i)) { ids[v] = i = next++; w.Write((byte)6); w.Write(i); w.Write((string)v); return; }
                w.Write((byte)9); w.Write(Id(v));
            }
            void One(object o) {
                int id = ids[o]; string s = o as string; if (s != null) { w.Write((byte)6); w.Write(id); w.Write(s); return; }
                Array a = o as Array; if (a != null) { Arr(a, id); return; }
                Class(o, id);
            }
            void Kind(Type t, out int k, out int c) { c = Code(t); k = c != 0 ? 0 : t == typeof(string) ? 1 : t == typeof(object) ? 2 : t == typeof(object[]) ? 5 : t == typeof(string[]) ? 6 : t.IsArray && t.GetArrayRank() == 1 && (c = Code(t.GetElementType())) != 0 ? 7 : Core(t) ? 3 : 4; }
            void Kinds(Type[] v) { int k, c; foreach (Type t in v) { Kind(t, out k, out c); w.Write((byte)k); } foreach (Type t in v) { Kind(t, out k, out c); if (k == 0 || k == 7) w.Write((byte)c); else if (k == 3) w.Write(t.FullName); else if (k == 4) { w.Write(t.FullName); w.Write(libs[t.Assembly.FullName]); } } }
            void Libs(Type[] v) { int k, c; foreach (Type t in v) { Kind(t, out k, out c); if (k == 4) Lib(t); } }
            void Arr(Array a, int id) {
                Type e = a.GetType().GetElementType(); int c = Code(e), n = a.Length;
                if (a.Rank == 1 && a.GetLowerBound(0) == 0 && (c != 0 || e == typeof(object) || e == typeof(string))) {
                    w.Write((byte)(c != 0 ? 15 : e == typeof(object) ? 16 : 17)); w.Write(id); w.Write(n);
                    if (c != 0) { w.Write((byte)c); byte[] b = a as byte[]; if (b != null) w.Write(b); else foreach (object v in a) Prime(v, c); } else foreach (object v in a) Item(v, null);
                    return;
                }
                Libs(new Type[] { e }); w.Write((byte)7); w.Write(id); bool low = false; for (int i = 0; i < a.Rank; i++) low |= a.GetLowerBound(i) != 0; w.Write((byte)((a.Rank > 1 ? 2 : e.IsArray ? 1 : 0) + (low ? 3 : 0))); w.Write(a.Rank);
                for (int i = 0; i < a.Rank; i++) w.Write(a.GetLength(i)); if (low) for (int i = 0; i < a.Rank; i++) w.Write(a.GetLowerBound(i));
                Kinds(new Type[] { e }); foreach (object v in a) Item(v, e);
            }
            void Class(object o, int id) {
                Type t = o.GetType(); string asm = null, name = null; List<string> names = new List<string>(); List<Type> types = new List<Type>(); List<object> vals = new List<object>(); bool stable = true;
                if (t.IsValueType) FormatterServices.Call(o, typeof(OnSerializingAttribute), f.Context);
                ISerializationSurrogate g = null; ISurrogateSelector z; if (f.SurrogateSelector != null) g = f.SurrogateSelector.GetSurrogate(t, f.Context, out z);
                ISerializable s = o as ISerializable; Type shown = t;
                if (o is Type) s = new UnitySerializationHolder(((Type)o).FullName, 4, ((Type)o).Assembly.FullName); else if (o is Assembly) s = new UnitySerializationHolder(((Assembly)o).FullName, 6, ((Assembly)o).FullName); else if (o is DBNull) s = new UnitySerializationHolder("", 2, ""); else if (o is Delegate) s = new DelegateSerializationHolder((Delegate)o); if (s != null && !ReferenceEquals(s, o)) t = s.GetType();
                if (g != null || s != null) {
                    if (g == null && !t.IsSerializable) throw new SerializationException("Type '" + t + "' in Assembly '" + t.Assembly + "' is not marked as serializable.");
                    SerializationInfo i = new SerializationInfo(t, new FormatterConverter()); if (g != null) g.GetObjectData(o, i, f.Context); else s.GetObjectData(i, f.Context); shown = i.ObjectType; if (i.FullTypeName != shown.FullName) name = i.FullTypeName; stable = false;
                    foreach (SerializationEntry e in i) { names.Add(e.Name); vals.Add(e.Value); types.Add(e.ObjectType); }
                } else foreach (FieldInfo m in FormatterServices.GetSerializableMembers(t, f.Context)) { names.Add(In.Named(m, t)); types.Add(m.FieldType); vals.Add(m.GetValue(o)); }
                if (f.Binder != null) { string a2, n2; f.Binder.BindToName(shown, out a2, out n2); asm = a2; name = n2 ?? name; }
                string key = shown.AssemblyQualifiedName; int was;
                if (stable && classes.TryGetValue(key, out was)) { w.Write((byte)1); w.Write(id); w.Write(was); }
                else {
                    bool core = Core(shown) && asm == null; int lib = 0; if (!core) { if (asm != null) { if (!libs.TryGetValue(asm, out lib)) { libs[asm] = lib = next++; w.Write((byte)12); w.Write(lib); w.Write(asm); } } else lib = Lib(shown); }
                    Type[] v = types.ToArray(); Libs(v); w.Write((byte)(core ? 4 : 5)); w.Write(id); w.Write(name ?? shown.FullName); w.Write(v.Length); foreach (string n in names) w.Write(n); Kinds(v); if (!core) w.Write(lib); if (stable) classes[key] = id;
                }
                for (int i = 0; i < vals.Count; i++) Item(vals[i], Code(types[i]) != 0 ? types[i] : null);
                FormatterServices.Call(o, typeof(OnSerializedAttribute), f.Context);
            }
        }

        sealed class In {
            sealed class Shape { internal string Name; internal string[] Names; internal int[] Kinds; internal object[] More; internal int Lib; internal Type T; internal FieldInfo[] F; }
            sealed class Made { internal object V; internal Shape S; internal object[] Data; internal bool Done, Busy; internal int Id; }
            sealed class Ref { internal int Id; }
            sealed class Nulls { internal int N; }
            BinaryFormatter f; BinaryReader r; Dictionary<int, string> libs = new Dictionary<int, string>(); Dictionary<int, Shape> shapes = new Dictionary<int, Shape>(); Dictionary<int, object> all = new Dictionary<int, object>(); Dictionary<int, object[]> slots = new Dictionary<int, object[]>(); List<Made> order = new List<Made>(); int root; List<object> after = new List<object>();
            internal In(BinaryFormatter x, Stream s) { f = x; r = new BinaryReader(s, Encoding.UTF8); }
            static Exception Bad() { return new SerializationException("The input stream is not a valid binary format. The starting contents (in bytes) are not recognized."); }
            internal object Run() {
                if (r.ReadByte() != 0) throw Bad(); root = r.ReadInt32(); r.ReadInt32(); r.ReadInt32(); r.ReadInt32();
                while (Record() != this) { }
                foreach (KeyValuePair<int, object[]> p in slots) FillArray(p.Key, p.Value);
                foreach (Made m in order) Finish(m);
                object v = Real(new Ref { Id = root });
                for (int i = order.Count - 1; i >= 0; i--) FormatterServices.Call(order[i].V, typeof(OnDeserializedAttribute), f.Context);
                foreach (Made m in order) { IDeserializationCallback c = m.V as IDeserializationCallback; if (c != null) c.OnDeserialization(null); }
                return v;
            }
            object Prime(int c) { switch (c) { case 1: return r.ReadBoolean(); case 2: return r.ReadByte(); case 3: return r.ReadChar(); case 5: return decimal.Parse(r.ReadString(), CultureInfo.InvariantCulture); case 6: return r.ReadDouble(); case 7: return r.ReadInt16(); case 8: return r.ReadInt32(); case 9: return r.ReadInt64(); case 10: return r.ReadSByte(); case 11: return r.ReadSingle(); case 12: return new TimeSpan(r.ReadInt64()); case 13: return DateTime.FromBinary(r.ReadInt64()); case 14: return r.ReadUInt16(); case 15: return r.ReadUInt32(); case 16: return r.ReadUInt64(); case 17: return null; case 18: return r.ReadString(); } throw Bad(); }
            object More(int k) { switch (k) { case 0: case 7: return (int)r.ReadByte(); case 3: return r.ReadString(); case 4: { string n = r.ReadString(); return new KeyValuePair<string, int>(n, r.ReadInt32()); } } return null; }
            object Value(Shape s, int i) { return s.Kinds != null && s.Kinds[i] == 0 ? Prime((int)s.More[i]) : Next(); }
            object Next() { object v; do v = Record(); while (v == (object)libs); return v; }
            Type Find(string name, int lib) {
                string a = lib == 0 ? "mscorlib" : libs[lib]; if (f.Binder != null) { Type b = f.Binder.BindToType(lib == 0 ? typeof(object).Assembly.FullName : a, name); if (b != null) return b; }
                Type t = lib == 0 ? Type.GetType(name) : null; if (t != null) return t;
                string simple = new AssemblyName(a).Name; foreach (Assembly x in AppDomain.CurrentDomain.GetAssemblies()) if (x.GetName().Name == simple && (t = x.GetType(name)) != null) return t;
                t = Type.GetType(name + ", " + a); if (t != null) return t; t = Type.GetType(name); if (t != null) return t;
                throw new SerializationException("Unable to find assembly '" + a + "'.");
            }
            object Body(int id, Shape s) {
                Made m = new Made(); m.S = s; m.Id = id; all[id] = m; if (s.T == null) s.T = Find(s.Name, s.Lib);
                m.V = FormatterServices.GetUninitializedObject(s.T); m.Data = new object[s.Names.Length];
                for (int i = 0; i < m.Data.Length; i++) { m.Data[i] = Value(s, i); }
                FormatterServices.Call(m.V, typeof(OnDeserializingAttribute), f.Context);
                order.Add(m); return m;
            }
            object Record() {
                int k = r.ReadByte();
                switch (k) {
                    case 1: { int id = r.ReadInt32(); return Body(id, shapes[r.ReadInt32()]); }
                    case 2: case 3: case 4: case 5: {
                        int id = r.ReadInt32(); Shape s = new Shape(); s.Name = r.ReadString(); s.Names = new string[r.ReadInt32()]; for (int i = 0; i < s.Names.Length; i++) s.Names[i] = r.ReadString();
                        if (k > 3) { s.Kinds = new int[s.Names.Length]; s.More = new object[s.Names.Length]; for (int i = 0; i < s.Kinds.Length; i++) s.Kinds[i] = r.ReadByte(); for (int i = 0; i < s.Kinds.Length; i++) s.More[i] = More(s.Kinds[i]); }
                        if ((k & 1) != 0) s.Lib = r.ReadInt32(); shapes[id] = s;
                        if (k < 4) { s.T = Find(s.Name, s.Lib); s.Kinds = new int[s.Names.Length]; s.More = new object[s.Names.Length]; MemberInfo[] v = FormatterServices.GetSerializableMembers(s.T); for (int i = 0; i < s.Names.Length; i++) { s.Kinds[i] = 2; foreach (FieldInfo x in v) if (Named(x, s.T) == s.Names[i] && Code(x.FieldType) != 0) { s.Kinds[i] = 0; s.More[i] = Code(x.FieldType); } } }
                        return Body(id, s);
                    }
                    case 6: { int id = r.ReadInt32(); return all[id] = r.ReadString(); }
                    case 7: {
                        int id = r.ReadInt32(), shape = r.ReadByte(); int[] n = new int[r.ReadInt32()], low = new int[n.Length]; int total = 1; for (int i = 0; i < n.Length; i++) total *= n[i] = r.ReadInt32(); if (shape > 2) for (int i = 0; i < n.Length; i++) low[i] = r.ReadInt32();
                        int e = r.ReadByte(); object more = More(e); Type t = e == 0 ? Prim[(int)more] : e == 1 ? typeof(string) : e == 2 ? typeof(object) : e == 3 ? Find((string)more, 0) : e == 4 ? Find(((KeyValuePair<string, int>)more).Key, ((KeyValuePair<string, int>)more).Value) : e == 5 ? typeof(object[]) : e == 6 ? typeof(string[]) : Prim[(int)more].MakeArrayType();
                        all[id] = n.Length == 1 && low[0] == 0 ? Array.CreateInstance(t, total) : Array.CreateInstance(t, n, low); Items(id, total, e == 0 ? (int)more : 0); return all[id];
                    }
                    case 8: return Prime(r.ReadByte());
                    case 9: return new Ref { Id = r.ReadInt32() };
                    case 10: return null;
                    case 11: return this;
                    case 12: { int id = r.ReadInt32(); libs[id] = r.ReadString(); return libs; }
                    case 13: return new Nulls { N = r.ReadByte() };
                    case 14: return new Nulls { N = r.ReadInt32() };
                    case 15: { int id = r.ReadInt32(), n = r.ReadInt32(), c = r.ReadByte(); if (c == 2) return all[id] = r.ReadBytes(n); Array a = Array.CreateInstance(Prim[c], n); for (int i = 0; i < n; i++) a.SetValue(Prime(c), i); return all[id] = a; }
                    case 16: case 17: { int id = r.ReadInt32(), n = r.ReadInt32(); all[id] = k == 16 ? new object[n] : (Array)new string[n]; Items(id, n, 0); return all[id]; }
                }
                throw Bad();
            }
            void Items(int id, int n, int c) { object[] v = new object[n]; for (int i = 0; i < n; i++) { if (c != 0) { v[i] = Prime(c); continue; } object x = Next(); Nulls z = x as Nulls; if (z != null) { i += z.N - 1; continue; } v[i] = x; } slots[id] = v; }
            void FillArray(int id, object[] v) { Array a = (Array)all[id]; if (a.Rank == 1) { int b = a.GetLowerBound(0); for (int i = 0; i < v.Length; i++) if (v[i] != null) a.SetValue(Real(v[i]), b + i); return; } int[] at = new int[a.Rank]; for (int i = 0; i < at.Length; i++) at[i] = a.GetLowerBound(i); for (int i = 0; i < v.Length; i++) { if (v[i] != null) a.SetValue(Real(v[i]), at); for (int d = at.Length - 1; d >= 0 && ++at[d] > a.GetUpperBound(d); d--) at[d] = a.GetLowerBound(d); } }
            object Real(object v) { Ref x = v as Ref; if (x != null && !all.TryGetValue(x.Id, out v)) throw new SerializationException("The object with ID " + x.Id + " was referenced in a fixup but does not exist."); Made m = v as Made; if (m == null) return v; if (m.V.GetType().IsValueType || m.V is IObjectReference || m.V is ISerializable) Finish(m); return m.V; }
            // 진짜 수, 글자 형의 안 필드는 m_value다
            internal static string Named(FieldInfo x, Type t) { return t.IsPrimitive ? "m_value" : x.DeclaringType == t ? x.Name : x.DeclaringType.Name + "+" + x.Name; }
            void Finish(Made m) {
                if (m.Done || m.Busy) return; m.Busy = true; Type t = m.S.T;
                ISerializationSurrogate g = null; ISurrogateSelector z = null; if (f.SurrogateSelector != null) g = f.SurrogateSelector.GetSurrogate(t, f.Context, out z);
                if (g != null || m.V is ISerializable) {
                    SerializationInfo i = new SerializationInfo(t, new FormatterConverter()); for (int k = 0; k < m.Data.Length; k++) i.AddValue(m.S.Names[k], Real(m.Data[k]));
                    if (g != null) m.V = g.SetObjectData(m.V, i, f.Context, z) ?? m.V;
                    else { ConstructorInfo c = t.GetConstructor(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic, null, new Type[] { typeof(SerializationInfo), typeof(StreamingContext) }, null); if (c == null) throw new SerializationException("The constructor to deserialize an object of type '" + t + "' was not found."); try { c.Invoke(m.V, new object[] { i, f.Context }); } catch (TargetInvocationException e) { throw e.InnerException; } }
                } else {
                    if (m.S.F == null) { MemberInfo[] v = FormatterServices.GetSerializableMembers(t); m.S.F = new FieldInfo[m.Data.Length]; for (int k = 0; k < m.Data.Length; k++) foreach (FieldInfo x in v) if (Named(x, t) == m.S.Names[k]) m.S.F[k] = x; }
                    for (int k = 0; k < m.Data.Length; k++) if (m.S.F[k] != null && m.Data[k] != null) m.S.F[k].SetValue(m.V, Real(m.Data[k]));
                }
                IObjectReference o = m.V as IObjectReference; if (o != null) m.V = o.GetRealObject(f.Context);
                m.Done = true;
            }
        }
    }
}
