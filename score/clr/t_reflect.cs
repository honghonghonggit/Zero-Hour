// 형 정보, 이름표, 동적 부르기
using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using System.Runtime.CompilerServices;

[AttributeUsage(AttributeTargets.All, AllowMultiple = true)] class TagAttribute : Attribute { public string Name; public int Order { get; set; } public Type T; public TagAttribute(string n) { Name = n; } public TagAttribute(int[] v) { Name = v.Length + "개"; } }
[Tag("cls", Order = 3, T = typeof(List<int>)), Serializable] public class Sample<T> : IDisposable where T : new() {
    public int A = 1; private string b = "sec"; public static readonly double S = 2.5; public const int K = 9; protected T t;
    [Tag("prop")] public string Prop { get; private set; } public int this[int i] { get { return i * A; } set { A = value; } }
    public event EventHandler Ev; public Sample() { Prop = "p"; } public Sample(int a, string p = "dflt") { A = a; Prop = p; }
    [Obsolete("old"), Tag("m1"), Tag("m2", Order = 1)] public virtual int Add(int x, int y = 5) { return A + x + y; } public static string Join(string a, params object[] r) { return a + r.Length; } private int Hidden(ref int z) { z++; return z * 2; } public U Gen<U>(U u, List<T> l) { return u; } public void Dispose() { if (Ev != null) Ev(this, EventArgs.Empty); }
    public class Inner { public T V; }
}
class Kid : Sample<int> { public override int Add(int x, int y) { return base.Add(x, y) * 10; } public new int A = 77; }
enum E : short { X = 1, Y = -2 }
struct V { public int A; public string B; public override string ToString() { return A + B; } }
abstract class Abs { public abstract void F(); internal Abs() { } }
class P {
    static string N(Type t) { return t == null ? "null" : t.ToString(); }
    static void Shapes() {
        foreach (Type t in new[] { typeof(int), typeof(string), typeof(int[]), typeof(int[,]), typeof(List<>), typeof(Dictionary<string, int[]>), typeof(Sample<int>.Inner), typeof(E), typeof(V), typeof(Abs), typeof(IDisposable), typeof(int?), typeof(Action<string>), typeof(void), typeof(int*), typeof(P) })
            Console.WriteLine(t + "|" + t.Name + "|" + t.Namespace + "|" + N(t.BaseType) + "|" + (t.IsClass ? "C" : "") + (t.IsValueType ? "V" : "") + (t.IsEnum ? "E" : "") + (t.IsArray ? "A" : "") + (t.IsAbstract ? "a" : "") + (t.IsSealed ? "s" : "") + (t.IsInterface ? "I" : "") + (t.IsGenericType ? "G" : "") + (t.IsPrimitive ? "P" : "") + (t.IsPublic ? "p" : "") + (t.IsNested ? "n" : "") + (t.ContainsGenericParameters ? "g" : "") + "|" + Type.GetTypeCode(t) + "|" + (t.HasElementType ? N(t.GetElementType()) : "-"));
        Console.WriteLine(typeof(Sample<int>).FullName.Split('[')[0] + " " + typeof(Sample<>).GetGenericArguments()[0] + " " + typeof(Sample<int>).GetGenericTypeDefinition() + " " + typeof(Sample<>).MakeGenericType(typeof(V)) + " " + typeof(Dictionary<,>).MakeGenericType(typeof(int), typeof(string)));
        Console.WriteLine(Type.GetType("System.Int32") + " " + N(Type.GetType("No.Such")) + " " + Type.GetType("P").Name + " " + typeof(Kid).IsSubclassOf(typeof(Sample<int>)) + typeof(IDisposable).IsAssignableFrom(typeof(Kid)) + typeof(object).IsAssignableFrom(typeof(int)) + " " + typeof(E).GetEnumUnderlyingType() + " " + typeof(int[]).GetArrayRank() + " " + typeof(Kid).GetInterfaces().Length + " " + (typeof(List<int>) == new List<int>().GetType()) + " " + N(typeof(List<int>).GetInterface("IEnumerable`1")));
    }
    static void Parts() {
        var f = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly; Type t = typeof(Sample<int>);
        foreach (var x in t.GetFields(f).OrderBy(y => y.Name, StringComparer.Ordinal)) Console.WriteLine(x.FieldType + " " + x.Name + "|" + (int)x.Attributes + "|" + x.IsPublic + x.IsStatic + x.IsInitOnly + x.IsLiteral); foreach (var x in t.GetMethods(f).OrderBy(y => y.Name, StringComparer.Ordinal)) Console.WriteLine(x.Name + "|" + (int)x.Attributes + "|" + x.IsGenericMethod);
        foreach (var x in t.GetProperties()) Console.WriteLine(x + "|" + x.CanRead + x.CanWrite + "|" + x.GetIndexParameters().Length + "|" + (x.GetSetMethod() == null)); foreach (var x in t.GetConstructors()) Console.WriteLine(x + "|" + string.Join(",", x.GetParameters().Select(p => p.ParameterType.Name + " " + p.Name + (p.IsOptional ? "=" + p.DefaultValue : "")))); foreach (var x in t.GetEvents()) Console.WriteLine(x + "|" + x.EventHandlerType);
        foreach (var x in typeof(Kid).GetMembers().OrderBy(y => y.Name + y.DeclaringType.Name, StringComparer.Ordinal)) Console.WriteLine(x.MemberType + " " + (x is FieldInfo ? x.Name : x.ToString()) + " " + x.DeclaringType.Name);
    }
    static void Calls() {
        Type t = typeof(Sample<int>); object o = Activator.CreateInstance(t, 10, "q"); Console.WriteLine(t.GetMethod("Add").Invoke(o, new object[] { 1, 2 }) + " " + t.GetProperty("Prop").GetValue(o, null) + " " + t.GetField("b", BindingFlags.NonPublic | BindingFlags.Instance).GetValue(o) + " " + t.GetField("S").GetValue(null) + " " + t.GetField("K").GetRawConstantValue() + " " + t.GetProperty("Item").GetValue(o, new object[] { 3 }));
        t.GetField("A").SetValue(o, 50); t.GetProperty("Prop").SetValue(o, "new", null); Console.WriteLine(((Sample<int>)o).A + ((Sample<int>)o).Prop); var a = new object[] { 5 }; Console.WriteLine(t.GetMethod("Hidden", BindingFlags.NonPublic | BindingFlags.Instance).Invoke(o, a) + " " + a[0]); Console.WriteLine(t.GetMethod("Join").Invoke(null, new object[] { "x", new object[] { 1, 2 } }) + " " + t.GetMethod("Gen").MakeGenericMethod(typeof(string)).Invoke(o, new object[] { "gen", null }) + " " + t.GetMethod("Add").Invoke(new Kid(), new object[] { 1, 1 }));
        try { t.GetMethod("Add").Invoke(o, new object[] { 1 }); } catch (TargetParameterCountException e) { Console.WriteLine(e.GetType().Name); } try { typeof(P).GetMethod("Fail", BindingFlags.NonPublic | BindingFlags.Static).Invoke(null, null); } catch (TargetInvocationException e) { Console.WriteLine(e.InnerException.Message); } try { Activator.CreateInstance(typeof(Abs)); } catch (MissingMethodException e) { Console.WriteLine(e.GetType().Name); }
        var d = (Func<int, int, int>)Delegate.CreateDelegate(typeof(Func<int, int, int>), o, t.GetMethod("Add")); Console.WriteLine(d(1, 1) + " " + d.Method.Name + " " + (d.Target == o)); object v = Activator.CreateInstance<V>(); typeof(V).GetField("A").SetValue(v, 4); Console.WriteLine(v + " " + Activator.CreateInstance(typeof(List<>).MakeGenericType(typeof(int))).GetType() + " " + typeof(V).GetMethod("ToString").Invoke(v, null));
        Array ar = Array.CreateInstance(typeof(int), 2, 3); ar.SetValue(5, 1, 2); Console.WriteLine(((int[,])ar)[1, 2] + " " + ar.GetValue(1, 2) + " " + ar.Rank + ar.GetUpperBound(1)); Array lo = Array.CreateInstance(typeof(string), new[] { 2 }, new[] { 5 }); lo.SetValue("z", 6); Console.WriteLine(lo.GetLowerBound(0) + "" + lo.GetValue(6) + lo.GetType());
    }
    static void Fail() { throw new ApplicationException("inside"); }
    static void Tags() {
        foreach (TagAttribute g in typeof(Sample<int>).GetCustomAttributes(typeof(TagAttribute), false)) Console.WriteLine(g.Name + g.Order + g.T); var m = typeof(Sample<int>).GetMethod("Add"); Console.WriteLine(string.Join(",", m.GetCustomAttributes(true).Select(x => x.GetType().Name).OrderBy(x => x)) + " " + m.GetCustomAttribute<ObsoleteAttribute>().Message + " " + m.IsDefined(typeof(TagAttribute), false) + " " + Attribute.IsDefined(typeof(P), typeof(TagAttribute)) + " " + typeof(Sample<int>).IsSerializable + " " + CustomAttributeData.GetCustomAttributes(m).Count);
        Assembly a = Assembly.GetExecutingAssembly(); Console.WriteLine(a.GetName().Name + " " + a.GetTypes().Length + " " + a.EntryPoint + " " + (a == typeof(P).Assembly) + " " + a.GetName().Version + " " + a.GetType("Kid") + " " + a.GetManifestResourceNames().Length + " " + typeof(int).Assembly.GetName().Name); Console.WriteLine(MethodBase.GetCurrentMethod().Name + " " + Who() + " " + new Action(Tags).Method.Name);
    }
    static string Who([CallerMemberName] string n = null, [CallerLineNumber] int l = 0) { return n + (l > 0); }
    static void Main() { Console.OutputEncoding = new System.Text.UTF8Encoding(false); Shapes(); Parts(); Calls(); Tags(); }
}
