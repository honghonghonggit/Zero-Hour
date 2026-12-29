// 물건을 바이트로 적고 되살리기, 자료 파일
using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Resources;
using System.Runtime.Serialization;
using System.Runtime.Serialization.Formatters.Binary;

[Serializable] class Base { private int hidden = 3; public int Hidden { get { return hidden; } set { hidden = value; } } }
[Serializable] struct Pt { public int X, Y; public string N; }
enum Color { Red, Green = 5 }
[Serializable] enum Big : long { A = 1L << 40 }
[Serializable] class Node : Base, IDeserializationCallback {
    public string Name; public Node Next; public Node Me; public object Any; public int[] Nums; public string[] Strs; public Pt P; public Pt[] Ps; public object[] Objs; public decimal M; public DateTime D; public TimeSpan S; public char C; public double F; public bool B; public Big E; public byte[] By; public int[,] Two; public int[][] Jag; public Node[] Kids; public Type Ty;
    [NonSerialized] public int Skip = 9;
    [OnSerializing] void A(StreamingContext c) { Console.WriteLine("serializing " + Name); }
    [OnSerialized] void A2(StreamingContext c) { Console.WriteLine("serialized " + Name); }
    [OnDeserialized] void A3(StreamingContext c) { Console.WriteLine("deserialized " + Name); }
    public void OnDeserialization(object s) { Console.WriteLine("callback " + Name); }
}
[Serializable] class Own : ISerializable {
    public int V; public string W; public Own() { }
    protected Own(SerializationInfo i, StreamingContext c) { V = i.GetInt32("v") + 1; W = i.GetString("w"); foreach (SerializationEntry e in i) Console.WriteLine("entry " + e.Name + " " + e.ObjectType); }
    public void GetObjectData(SerializationInfo i, StreamingContext c) { i.AddValue("v", V); i.AddValue("w", W); i.AddValue("n", null); }
}
class Plain { }
[Serializable] sealed class Single : ISerializable { public static readonly Single One = new Single(); void ISerializable.GetObjectData(SerializationInfo i, StreamingContext c) { i.SetType(typeof(Helper)); } [Serializable] sealed class Helper : IObjectReference { public object GetRealObject(StreamingContext c) { return One; } } }
class T {
    static void P(string n, object v) { Console.WriteLine(n + " = " + (v ?? "null")); }
    static string J(IEnumerable e) { return string.Join(",", e.Cast<object>().Select(x => x == null ? "null" : x.ToString()).ToArray()); }
    static object Trip(object o, bool hash = false) { var m = new MemoryStream(); var f = new BinaryFormatter(); f.Serialize(m, o); if (hash) P("bytes", m.Length + " " + BitConverter.ToString(m.ToArray())); m.Position = 0; return f.Deserialize(m); }
    static void Main() {
        P("int", Trip(5, true)); P("str", Trip("한글", true)); P("ints", J((IEnumerable)Trip(new[] { 1, 2, 3 }, true))); P("strs", J((IEnumerable)Trip(new[] { "a", null, null, "a" })));
        var p = (Pt)Trip(new Pt { X = 1, Y = 2, N = "p" }, true); P("pt", p.X + p.Y + p.N);
        var n = new Node { Name = "n1", Any = 3.5, Nums = new[] { 4, 5 }, Strs = new[] { "x", null, "y" }, P = new Pt { X = 7, N = "q" }, Ps = new[] { new Pt { Y = 8 }, new Pt { X = 9, N = "r" } }, Objs = new object[] { 1, "two", 3L, null, new Pt { X = 4 }, Color.Green }, M = 1.50m, D = new DateTime(2024, 2, 29, 1, 2, 3, DateTimeKind.Utc), S = TimeSpan.FromMinutes(90), C = 'z', F = 1.25, B = true, E = Big.A, By = new byte[] { 1, 2 }, Two = new[,] { { 1, 2 }, { 3, 4 } }, Jag = new[] { new[] { 1 }, null, new[] { 2, 3 } }, Skip = 44, Hidden = 12 };
        n.Objs[5] = "c"; n.Me = n; n.Next = new Node { Name = "n2", Next = n }; n.Kids = new[] { n.Next, null, n };
        var r = (Node)Trip(n);
        P("name", r.Name + r.Hidden + r.Skip + " " + ReferenceEquals(r, r.Me) + ReferenceEquals(r, r.Next.Next) + ReferenceEquals(r.Kids[0], r.Next) + (r.Kids[1] == null) + r.Next.Hidden);
        P("vals", r.Any + " " + J(r.Nums) + " " + J(r.Strs) + " " + r.P.X + r.P.N + " " + r.Ps[0].Y + r.Ps[1].X + r.Ps[1].N + " " + r.Objs[1] + r.Objs[2] + (r.Objs[3] == null) + ((Pt)r.Objs[4]).X); P("vals2", r.M + " " + r.D.ToString("o") + " " + r.S + " " + r.C + r.F + r.B + r.E + " " + J(r.By) + " " + J(r.Two) + r.Two.GetLength(1) + " " + r.Jag[0][0] + (r.Jag[1] == null) + J(r.Jag[2]));
        var o = (Own)Trip(new Own { V = 4, W = "w" }, true); P("own", o.V + o.W); P("single", ReferenceEquals(Trip(Single.One), Single.One));
        var l = (List<string>)Trip(new List<string> { "a", "b" }); l.Add("c"); P("list", J(l)); var d = (Dictionary<string, int>)Trip(new Dictionary<string, int> { { "a", 1 }, { "b", 2 } }); d["c"] = 3; P("dict", J(d.Keys) + d["b"]); var h = (Hashtable)Trip(new Hashtable { { "a", 1 } }); P("hash", h["a"]); var al = (ArrayList)Trip(new ArrayList { 1, "b" }); P("al", J(al));
        P("ver", Trip(new Version(1, 2, 3, 4))); P("guid", Trip(new Guid("00112233-4455-6677-8899-aabbccddeeff"))); P("type", Trip(typeof(List<int>)));
        var ex = (Exception)Trip(new InvalidOperationException("bad", new ArgumentException("in"))); P("ex", ex.Message + " " + ex.InnerException.Message + " " + ex.GetType());
        try { Trip(new Plain()); } catch (SerializationException e) { P("plain", e.GetType()); }
        try { new BinaryFormatter().Deserialize(new MemoryStream()); } catch (SerializationException e) { P("empty", e.GetType()); }
        P("members", J(FormatterServices.GetSerializableMembers(typeof(Pt)).Select(m => m.Name)));
        var ms = new MemoryStream(); var w = new ResourceWriter(ms); w.AddResource("s", "글"); w.AddResource("i", 42); w.AddResource("b", new byte[] { 1, 2, 3 }); w.AddResource("n", (object)null); w.AddResource("d", new DateTime(2020, 1, 2)); w.AddResource("t", TimeSpan.FromSeconds(5)); w.AddResource("m", 1.5m); w.AddResource("p", new Pt { X = 5 }); w.AddResource("st", new MemoryStream(new byte[] { 9, 8 })); w.Generate();
        ms.Position = 0; var rr = new ResourceReader(ms); foreach (DictionaryEntry e in rr.Cast<DictionaryEntry>().OrderBy(e => (string)e.Key, StringComparer.Ordinal)) P("res " + e.Key, e.Value is byte[] ? J((byte[])e.Value) : e.Value is Pt ? ((Pt)e.Value).X : e.Value is Stream ? ((Stream)e.Value).Length : e.Value);
        ms.Position = 0; var rs = new ResourceSet(ms); P("rs", rs.GetString("s") + rs.GetObject("I") + rs.GetObject("I", true)); try { rs.GetString("i"); } catch (InvalidOperationException) { P("rsi", "ioe"); }
        var rm = new ResourceManager("No.Such", typeof(T).Assembly); try { rm.GetString("x"); } catch (MissingManifestResourceException e) { P("rm", e.GetType().Name); } P("base", rm.BaseName);
    }
}
