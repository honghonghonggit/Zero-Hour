// 실행 중에 형과 메서드를 만들어 쓰기
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Reflection.Emit;
using System.Runtime.InteropServices;

public interface IShape { double Area(); string Name { get; } }
public abstract class Base { protected int _seed = 7; public int Seed { get { return _seed; } } public abstract string Say(string who); public virtual int Twice(int x) { return 2 * x; } protected Base(int s) { _seed = s; } protected Base() { } }
[AttributeUsage(AttributeTargets.All, AllowMultiple = true)] public class TagAttribute : Attribute { public string Text; public int Level { get; set; } public Type[] Types; public TagAttribute(string t) { Text = t; } public override string ToString() { return Text + "/" + Level + "/" + (Types == null ? "-" : string.Join("+", Types.Select(z => z.Name))); } }

static class P {
    static int _n;
    static void T(string name, Func<object> f) { object r; try { r = f(); } catch (Exception e) { if (e is TargetInvocationException) e = e.InnerException; r = e.GetType().Name + ": " + e.Message; } Console.WriteLine("{0:d2} {1}: {2}", ++_n, name, r ?? "null"); }
    delegate int RefAdd(ref int a, int b);
    static string Hello(string a, int b) { return a + "#" + b; }

    static void Dynamic() {
        T("add", () => { var d = new DynamicMethod("Add", typeof(int), new[] { typeof(int), typeof(int) }); var g = d.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Add); g.Emit(OpCodes.Ret); var f = (Func<int, int, int>)d.CreateDelegate(typeof(Func<int, int, int>)); return f(3, 4) + " " + d.Invoke(null, new object[] { 10, 20 }) + " " + d.Name + " " + d.ReturnType + " " + d.GetParameters().Length; });
        T("loop", () => { var d = new DynamicMethod("Sum", typeof(long), new[] { typeof(int) }, typeof(P).Module); var g = d.GetILGenerator(); var s = g.DeclareLocal(typeof(long)); var i = g.DeclareLocal(typeof(int)); var top = g.DefineLabel(); var end = g.DefineLabel(); g.Emit(OpCodes.Ldc_I4_0); g.Emit(OpCodes.Conv_I8); g.Emit(OpCodes.Stloc, s); g.Emit(OpCodes.Ldc_I4_1); g.Emit(OpCodes.Stloc, i); g.MarkLabel(top); g.Emit(OpCodes.Ldloc, i); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Bgt_S, end); g.Emit(OpCodes.Ldloc, s); g.Emit(OpCodes.Ldloc, i); g.Emit(OpCodes.Conv_I8); g.Emit(OpCodes.Add); g.Emit(OpCodes.Stloc, s); g.Emit(OpCodes.Ldloc, i); g.Emit(OpCodes.Ldc_I4_1); g.Emit(OpCodes.Add); g.Emit(OpCodes.Stloc, i); g.Emit(OpCodes.Br, top); g.MarkLabel(end); g.Emit(OpCodes.Ldloc, s); g.Emit(OpCodes.Ret); return ((Func<int, long>)d.CreateDelegate(typeof(Func<int, long>)))(1000); });
        T("private call", () => { var d = new DynamicMethod("Call", typeof(string), new[] { typeof(object[]) }, typeof(P), true); var g = d.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldc_I4_0); g.Emit(OpCodes.Ldelem_Ref); g.Emit(OpCodes.Castclass, typeof(string)); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldc_I4_1); g.Emit(OpCodes.Ldelem_Ref); g.Emit(OpCodes.Unbox_Any, typeof(int)); g.Emit(OpCodes.Call, typeof(P).GetMethod("Hello", BindingFlags.NonPublic | BindingFlags.Static)); g.Emit(OpCodes.Ret); return ((Func<object[], string>)d.CreateDelegate(typeof(Func<object[], string>)))(new object[] { "x", 5 }); });
        T("bound", () => { var d = new DynamicMethod("B", typeof(int), new[] { typeof(int[]), typeof(int) }); var g = d.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Ldelem_I4); g.Emit(OpCodes.Ret); return ((Func<int, int>)d.CreateDelegate(typeof(Func<int, int>), new[] { 5, 6, 7 }))(2); });
        T("recursion", () => { var d = new DynamicMethod("Fact", typeof(long), new[] { typeof(long) }); var g = d.GetILGenerator(); var one = g.DefineLabel(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldc_I4_1); g.Emit(OpCodes.Conv_I8); g.Emit(OpCodes.Ble, one); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldc_I8, 1L); g.Emit(OpCodes.Sub); g.Emit(OpCodes.Call, d); g.Emit(OpCodes.Mul); g.Emit(OpCodes.Ret); g.MarkLabel(one); g.Emit(OpCodes.Ldc_I8, 1L); g.Emit(OpCodes.Ret); return ((Func<long, long>)d.CreateDelegate(typeof(Func<long, long>)))(20); });
        T("try", () => { var d = new DynamicMethod("Div", typeof(string), new[] { typeof(int), typeof(int), typeof(List<string>) }); var g = d.GetILGenerator(); var r = g.DeclareLocal(typeof(string)); g.BeginExceptionBlock(); g.BeginExceptionBlock(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Div); g.Emit(OpCodes.Box, typeof(int)); g.Emit(OpCodes.Callvirt, typeof(object).GetMethod("ToString")); g.Emit(OpCodes.Stloc, r); g.BeginCatchBlock(typeof(DivideByZeroException)); g.Emit(OpCodes.Callvirt, typeof(Exception).GetProperty("Message").GetGetMethod()); g.Emit(OpCodes.Stloc, r); g.EndExceptionBlock(); g.BeginFinallyBlock(); g.Emit(OpCodes.Ldarg_2); g.Emit(OpCodes.Ldstr, "fin"); g.Emit(OpCodes.Callvirt, typeof(List<string>).GetMethod("Add")); g.EndExceptionBlock(); g.Emit(OpCodes.Ldloc, r); g.Emit(OpCodes.Ret); var f = (Func<int, int, List<string>, string>)d.CreateDelegate(typeof(Func<int, int, List<string>, string>)); var l = new List<string>(); return f(7, 2, l) + "|" + f(1, 0, l) + "|" + l.Count; });
        T("catch and finally", () => { var d = new DynamicMethod("C", typeof(void), new[] { typeof(bool) }); var g = d.GetILGenerator(); g.BeginExceptionBlock(); var no = g.DefineLabel(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Brfalse, no); g.ThrowException(typeof(InvalidOperationException)); g.MarkLabel(no); g.EmitWriteLine("  fine"); g.BeginCatchBlock(typeof(Exception)); g.Emit(OpCodes.Callvirt, typeof(object).GetMethod("GetType")); g.Emit(OpCodes.Call, typeof(Console).GetMethod("WriteLine", new[] { typeof(object) })); g.BeginFinallyBlock(); g.EmitWriteLine("  done"); g.EndExceptionBlock(); g.Emit(OpCodes.Ret); var f = (Action<bool>)d.CreateDelegate(typeof(Action<bool>)); f(false); f(true); return "ok"; });
        T("switch", () => { var d = new DynamicMethod("S", typeof(string), new[] { typeof(int) }); var g = d.GetILGenerator(); var ls = new[] { g.DefineLabel(), g.DefineLabel(), g.DefineLabel() }; g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Switch, ls); g.Emit(OpCodes.Ldstr, "many"); g.Emit(OpCodes.Ret); for (int i = 0; i < 3; i++) { g.MarkLabel(ls[i]); g.Emit(OpCodes.Ldstr, "n" + i); g.Emit(OpCodes.Ret); } var f = (Func<int, string>)d.CreateDelegate(typeof(Func<int, string>)); return f(0) + f(1) + f(2) + f(3) + f(-1); });
        T("ref", () => { var d = new DynamicMethod("R", typeof(int), new[] { typeof(int).MakeByRefType(), typeof(int) }); var g = d.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldind_I4); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Add); g.Emit(OpCodes.Stind_I4); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldind_I4); g.Emit(OpCodes.Ret); int v = 5; var f = (RefAdd)d.CreateDelegate(typeof(RefAdd)); int r = f(ref v, 6); return v + " " + r; });
        T("generic call", () => { var d = new DynamicMethod("G", typeof(int), new[] { typeof(IEnumerable<string>) }); var g = d.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Call, typeof(Enumerable).GetMethods().First(m => m.Name == "Count" && m.GetParameters().Length == 1).MakeGenericMethod(typeof(string))); g.Emit(OpCodes.Ret); return ((Func<IEnumerable<string>, int>)d.CreateDelegate(typeof(Func<IEnumerable<string>, int>)))(new[] { "a", "b" }); });
        T("double", () => { var d = new DynamicMethod("D", typeof(double), new[] { typeof(double) }); var g = d.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldc_R8, 1.5); g.Emit(OpCodes.Mul); g.Emit(OpCodes.Ldc_R4, 0.25f); g.Emit(OpCodes.Conv_R8); g.Emit(OpCodes.Add); g.Emit(OpCodes.Ret); return ((Func<double, double>)d.CreateDelegate(typeof(Func<double, double>)))(10); });
        T("nullable", () => { var d = new DynamicMethod("N", typeof(int?), new[] { typeof(Dictionary<string, int>), typeof(string) }); var g = d.GetILGenerator(); var v = g.DeclareLocal(typeof(int)); var n = g.DeclareLocal(typeof(int?)); var no = g.DefineLabel(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Ldloca, v); g.Emit(OpCodes.Callvirt, typeof(Dictionary<string, int>).GetMethod("TryGetValue")); g.Emit(OpCodes.Brfalse, no); g.Emit(OpCodes.Ldloc, v); g.Emit(OpCodes.Newobj, typeof(int?).GetConstructor(new[] { typeof(int) })); g.Emit(OpCodes.Ret); g.MarkLabel(no); g.Emit(OpCodes.Ldloca, n); g.Emit(OpCodes.Initobj, typeof(int?)); g.Emit(OpCodes.Ldloc, n); g.Emit(OpCodes.Ret); var f = (Func<Dictionary<string, int>, string, int?>)d.CreateDelegate(typeof(Func<Dictionary<string, int>, string, int?>)); var x = new Dictionary<string, int> { { "k", 9 } }; return f(x, "k") + "|" + f(x, "z"); });
    }

    static ModuleBuilder Mod(string n, out AssemblyBuilder a) { a = AppDomain.CurrentDomain.DefineDynamicAssembly(new AssemblyName(n), AssemblyBuilderAccess.RunAndSave); return a.DefineDynamicModule(n, n + ".dll"); }

    static void Types() {
        AssemblyBuilder ab; ModuleBuilder mb = Mod("Made", out ab);
        TypeBuilder tb = mb.DefineType("My.Circle", TypeAttributes.Public, typeof(object), new[] { typeof(IShape) });
        FieldBuilder r = tb.DefineField("_r", typeof(double), FieldAttributes.Private);
        ConstructorBuilder cb = tb.DefineConstructor(MethodAttributes.Public, CallingConventions.Standard, new[] { typeof(double) });
        ILGenerator g = cb.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Call, typeof(object).GetConstructor(Type.EmptyTypes)); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Stfld, r); g.Emit(OpCodes.Ret);
        cb.DefineParameter(1, ParameterAttributes.None, "radius");
        MethodBuilder area = tb.DefineMethod("Area", MethodAttributes.Public | MethodAttributes.Virtual, typeof(double), Type.EmptyTypes);
        g = area.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldfld, r); g.Emit(OpCodes.Dup); g.Emit(OpCodes.Mul); g.Emit(OpCodes.Ldc_R8, 3.0); g.Emit(OpCodes.Mul); g.Emit(OpCodes.Ret);
        MethodBuilder name = tb.DefineMethod("get_Name", MethodAttributes.Public | MethodAttributes.Virtual | MethodAttributes.SpecialName | MethodAttributes.HideBySig, typeof(string), Type.EmptyTypes);
        g = name.GetILGenerator(); g.Emit(OpCodes.Ldstr, "원 circle"); g.Emit(OpCodes.Ret);
        PropertyBuilder pb = tb.DefineProperty("Name", PropertyAttributes.None, typeof(string), null); pb.SetGetMethod(name);
        pb.SetCustomAttribute(new CustomAttributeBuilder(typeof(TagAttribute).GetConstructor(new[] { typeof(string) }), new object[] { "prop" }, new[] { typeof(TagAttribute).GetProperty("Level") }, new object[] { 4 }, new[] { typeof(TagAttribute).GetField("Types") }, new object[] { new[] { typeof(int), typeof(List<string>) } }));
        T("before", () => tb.IsCreated() + " " + tb.FullName + " " + tb.BaseType + " " + tb.IsClass + " " + tb.Assembly.GetName().Name + " " + tb.GetInterfaces().Length);
        Type t = tb.CreateType();
        T("create", () => t.FullName + " " + t.Name + " " + t.Namespace + " " + t.IsPublic + " " + tb.IsCreated());
        IShape s = (IShape)Activator.CreateInstance(t, 2.0);
        T("call", () => s.Area() + " " + s.Name + " " + s.GetType().Name + " " + (s.GetType() == t));
        T("members", () => string.Join(",", t.GetMembers(BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.DeclaredOnly).Select(m => m.MemberType + ":" + m.Name).OrderBy(z => z, StringComparer.Ordinal)));
        T("param", () => t.GetConstructors()[0].GetParameters()[0].Name);
        T("attr", () => string.Join(";", t.GetProperty("Name").GetCustomAttributes(false)));
        T("asm", () => t.Assembly.FullName + " " + (t.Assembly.GetType("My.Circle") == t) + " " + t.Assembly.GetTypes().Length);
        T("find", () => AppDomain.CurrentDomain.GetAssemblies().Count(a => a.GetName().Name == "Made"));
        T("again", () => { tb.DefineField("x", typeof(int), FieldAttributes.Public); return "?"; });

        // 물려받기와 다른 형 부르기
        TypeBuilder kid = mb.DefineType("My.Kid", TypeAttributes.Public, typeof(Base));
        cb = kid.DefineConstructor(MethodAttributes.Public, CallingConventions.Standard, Type.EmptyTypes); g = cb.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldc_I4, 1234); g.Emit(OpCodes.Call, typeof(Base).GetConstructor(BindingFlags.NonPublic | BindingFlags.Instance, null, new[] { typeof(int) }, null)); g.Emit(OpCodes.Ret);
        MethodBuilder say = kid.DefineMethod("Say", MethodAttributes.Public | MethodAttributes.Virtual | MethodAttributes.HideBySig, typeof(string), new[] { typeof(string) }); g = say.GetILGenerator(); g.Emit(OpCodes.Ldstr, "hi {0} {1}"); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldfld, typeof(Base).GetField("_seed", BindingFlags.NonPublic | BindingFlags.Instance)); g.Emit(OpCodes.Box, typeof(int)); g.Emit(OpCodes.Call, typeof(string).GetMethod("Format", new[] { typeof(string), typeof(object), typeof(object) })); g.Emit(OpCodes.Ret);
        MethodBuilder tw = kid.DefineMethod("Twice", MethodAttributes.Public | MethodAttributes.Virtual | MethodAttributes.HideBySig, typeof(int), new[] { typeof(int) }); g = tw.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Call, typeof(Base).GetMethod("Twice")); g.Emit(OpCodes.Ldc_I4_S, (sbyte)-3); g.Emit(OpCodes.Mul); g.Emit(OpCodes.Ret);
        Base b = (Base)Activator.CreateInstance(kid.CreateType());
        T("override", () => b.Say("you") + " " + b.Twice(5) + " " + b.Seed + " " + b.GetType().BaseType.Name);

        // 서로 가리키는 두 형. 하나가 먼저 굳는다
        TypeBuilder x = mb.DefineType("X", TypeAttributes.Public), y = mb.DefineType("Y", TypeAttributes.Public);
        FieldBuilder fy = x.DefineField("Other", y, FieldAttributes.Public), fv = y.DefineField("V", typeof(int), FieldAttributes.Public);
        MethodBuilder mk = x.DefineMethod("Make", MethodAttributes.Public | MethodAttributes.Static, y, new[] { typeof(int) }); ConstructorBuilder yc = y.DefineDefaultConstructor(MethodAttributes.Public); g = mk.GetILGenerator(); g.Emit(OpCodes.Newobj, yc); g.Emit(OpCodes.Dup); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Stfld, fv); g.Emit(OpCodes.Ret);
        MethodBuilder use = y.DefineMethod("Use", MethodAttributes.Public | MethodAttributes.Static, typeof(int), Type.EmptyTypes); g = use.GetILGenerator(); g.Emit(OpCodes.Ldc_I4, 77); g.Emit(OpCodes.Call, mk); g.Emit(OpCodes.Ldfld, fv); g.Emit(OpCodes.Ret);
        Type xt = x.CreateType(), yt = y.CreateType();
        T("mutual", () => yt.GetMethod("Use").Invoke(null, null) + " " + xt.GetField("Other").FieldType.Name + " " + (xt.GetField("Other").FieldType == yt) + " " + (xt.GetMethod("Make").ReturnType == yt));

        // 열거형, 안쪽 형, 값 형
        EnumBuilder eb = mb.DefineEnum("Color", TypeAttributes.Public, typeof(int)); eb.DefineLiteral("Red", 1); eb.DefineLiteral("Blue", 5); Type et = eb.CreateType();
        T("enum", () => string.Join(",", Enum.GetNames(et)) + " " + Enum.Parse(et, "Blue") + " " + (int)Enum.Parse(et, "Blue") + " " + Enum.GetUnderlyingType(et));
        TypeBuilder outer = mb.DefineType("Outer", TypeAttributes.Public), inner = outer.DefineNestedType("Inner", TypeAttributes.NestedPublic | TypeAttributes.SequentialLayout | TypeAttributes.Sealed, typeof(ValueType)); inner.DefineField("A", typeof(byte), FieldAttributes.Public); inner.DefineField("B", typeof(int), FieldAttributes.Public); Type ot = outer.CreateType(), it = inner.CreateType();
        T("nested", () => it.FullName + " " + it.DeclaringType + " " + it.IsNested + " " + it.IsValueType + " " + Marshal.SizeOf(it) + " " + Activator.CreateInstance(it));

        // 제네릭 형
        TypeBuilder box = mb.DefineType("Box`1", TypeAttributes.Public); GenericTypeParameterBuilder tp = box.DefineGenericParameters("T")[0]; FieldBuilder val = box.DefineField("Value", tp, FieldAttributes.Public); FieldBuilder list = box.DefineField("Many", typeof(List<>).MakeGenericType(tp), FieldAttributes.Public);
        cb = box.DefineConstructor(MethodAttributes.Public, CallingConventions.Standard, new Type[] { tp }); g = cb.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Call, typeof(object).GetConstructor(Type.EmptyTypes)); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Stfld, val); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Newobj, TypeBuilder.GetConstructor(typeof(List<>).MakeGenericType(tp), typeof(List<>).GetConstructor(Type.EmptyTypes))); g.Emit(OpCodes.Stfld, list); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldfld, list); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Callvirt, TypeBuilder.GetMethod(typeof(List<>).MakeGenericType(tp), typeof(List<>).GetMethod("Add"))); g.Emit(OpCodes.Ret);
        MethodBuilder conv = box.DefineMethod("Pair", MethodAttributes.Public | MethodAttributes.Static); GenericTypeParameterBuilder up = conv.DefineGenericParameters("U")[0]; Type kv = typeof(KeyValuePair<,>).MakeGenericType(tp, up); conv.SetReturnType(kv); conv.SetParameters(tp, up); g = conv.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Newobj, TypeBuilder.GetConstructor(kv, typeof(KeyValuePair<,>).GetConstructors()[0])); g.Emit(OpCodes.Ret);
        Type bt = box.CreateType();
        T("generic", () => { Type c = bt.MakeGenericType(typeof(string)); object o = Activator.CreateInstance(c, "v"); return c + " " + c.GetField("Value").GetValue(o) + " " + ((List<string>)c.GetField("Many").GetValue(o)).Count + " " + c.GetMethod("Pair").MakeGenericMethod(typeof(int)).Invoke(null, new object[] { "k", 3 }); });
        T("generic def", () => bt.IsGenericTypeDefinition + " " + bt.GetGenericArguments()[0].Name + " " + bt.GetField("Many").FieldType.Name);

        // 대리자, 사건, 명시적 재정의
        TypeBuilder del = mb.DefineType("Cb", TypeAttributes.Public | TypeAttributes.Sealed, typeof(MulticastDelegate)); del.DefineConstructor(MethodAttributes.RTSpecialName | MethodAttributes.HideBySig | MethodAttributes.Public, CallingConventions.Standard, new[] { typeof(object), typeof(IntPtr) }).SetImplementationFlags(MethodImplAttributes.Runtime | MethodImplAttributes.Managed); del.DefineMethod("Invoke", MethodAttributes.Public | MethodAttributes.HideBySig | MethodAttributes.NewSlot | MethodAttributes.Virtual, typeof(string), new[] { typeof(string), typeof(int) }).SetImplementationFlags(MethodImplAttributes.Runtime | MethodImplAttributes.Managed); Type dt = del.CreateType();
        T("delegate", () => Delegate.CreateDelegate(dt, typeof(P).GetMethod("Hello", BindingFlags.NonPublic | BindingFlags.Static)).DynamicInvoke("z", 8));
        TypeBuilder ex = mb.DefineType("Ex", TypeAttributes.Public, typeof(object), new[] { typeof(IComparable) }); MethodBuilder cm = ex.DefineMethod("System.IComparable.CompareTo", MethodAttributes.Private | MethodAttributes.Virtual | MethodAttributes.Final | MethodAttributes.HideBySig | MethodAttributes.NewSlot, typeof(int), new[] { typeof(object) }); g = cm.GetILGenerator(); g.Emit(OpCodes.Ldc_I4, 42); g.Emit(OpCodes.Ret); ex.DefineMethodOverride(cm, typeof(IComparable).GetMethod("CompareTo"));
        T("explicit", () => ((IComparable)Activator.CreateInstance(ex.CreateType())).CompareTo(null));
        TypeBuilder bad = mb.DefineType("Bad"); bad.DefineMethod("Empty", MethodAttributes.Public, typeof(void), null);
        T("no body", () => { try { return bad.CreateType(); } catch (InvalidOperationException e) { return e.Message.Contains("Empty' does not have a method body"); } });
        T("duplicate", () => mb.DefineType("X"));
        TypeBuilder data = mb.DefineType("Data", TypeAttributes.Public | TypeAttributes.Abstract | TypeAttributes.Sealed); FieldBuilder st = data.DefineField("Count", typeof(int), FieldAttributes.Public | FieldAttributes.Static); FieldBuilder li = data.DefineField("Max", typeof(string), FieldAttributes.Public | FieldAttributes.Static | FieldAttributes.Literal); li.SetConstant("top"); cb = data.DefineTypeInitializer(); g = cb.GetILGenerator(); g.Emit(OpCodes.Ldc_I4, 31); g.Emit(OpCodes.Stsfld, st); g.Emit(OpCodes.Ret); MethodBuilder opt = data.DefineMethod("Opt", MethodAttributes.Public | MethodAttributes.Static, typeof(int), new[] { typeof(int) }); opt.DefineParameter(1, ParameterAttributes.Optional | ParameterAttributes.HasDefault, "n").SetConstant(6); g = opt.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ret); Type da = data.CreateType();
        T("static", () => da.GetField("Count").GetValue(null) + " " + da.GetField("Max").GetRawConstantValue() + " " + da.GetMethod("Opt").GetParameters()[0].DefaultValue + " " + da.IsAbstract + da.IsSealed);
        T("typeof", () => { var d = new DynamicMethod("K", typeof(Type), Type.EmptyTypes); var k = d.GetILGenerator(); k.Emit(OpCodes.Ldtoken, t); k.Emit(OpCodes.Call, typeof(Type).GetMethod("GetTypeFromHandle")); k.Emit(OpCodes.Ret); return ((Func<Type>)d.CreateDelegate(typeof(Func<Type>)))(); });
    }

    static void Save() {
        AssemblyBuilder a = AppDomain.CurrentDomain.DefineDynamicAssembly(new AssemblyName("Saved") { Version = new Version(1, 2, 3, 4) }, AssemblyBuilderAccess.RunAndSave); ModuleBuilder m = a.DefineDynamicModule("Saved", "Saved.dll");
        TypeBuilder t = m.DefineType("Tool", TypeAttributes.Public); TypeBuilder n = t.DefineNestedType("Part", TypeAttributes.NestedPublic); FieldBuilder nf = n.DefineField("Z", typeof(int[]), FieldAttributes.Public | FieldAttributes.Static); MethodBuilder f = t.DefineMethod("Go", MethodAttributes.Public | MethodAttributes.Static, typeof(string), new[] { typeof(string[]) }); ILGenerator g = f.GetILGenerator(); g.BeginExceptionBlock(); LocalBuilder r = g.DeclareLocal(typeof(string)); g.Emit(OpCodes.Ldstr, "<"); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldc_I4_0); g.Emit(OpCodes.Ldelem_Ref); g.Emit(OpCodes.Ldstr, ">"); g.Emit(OpCodes.Call, typeof(string).GetMethod("Concat", new[] { typeof(string), typeof(string), typeof(string) })); g.Emit(OpCodes.Stloc, r); g.BeginCatchBlock(typeof(IndexOutOfRangeException)); g.Emit(OpCodes.Pop); g.Emit(OpCodes.Ldstr, "none"); g.Emit(OpCodes.Stloc, r); g.EndExceptionBlock(); g.Emit(OpCodes.Ldloc, r); g.Emit(OpCodes.Ret);
        a.SetCustomAttribute(new CustomAttributeBuilder(typeof(AssemblyTitleAttribute).GetConstructor(new[] { typeof(string) }), new object[] { "Title!" }));
        t.CreateType(); n.CreateType(); string p = Path.Combine(Environment.CurrentDirectory, "Saved.dll"); if (File.Exists(p)) File.Delete(p); a.Save("Saved.dll");
        T("saved", () => { byte[] b = File.ReadAllBytes(p); return (char)b[0] + "" + (char)b[1] + " " + (b.Length > 1000); });
        T("load", () => { Assembly l = Assembly.Load(File.ReadAllBytes(p)); Type k = l.GetType("Tool"); return l.GetName().Version + " " + k.GetMethod("Go").Invoke(null, new object[] { new[] { "in" } }) + " " + k.GetMethod("Go").Invoke(null, new object[] { new string[0] }) + " " + l.GetType("Tool+Part").GetField("Z").FieldType + " " + ((AssemblyTitleAttribute)l.GetCustomAttributes(typeof(AssemblyTitleAttribute), false)[0]).Title; });
        File.Delete(p);
    }
    static void Codes() {
        T("opcodes", () => { int h = 17, c = 0; foreach (FieldInfo f in typeof(OpCodes).GetFields().OrderBy(x => x.Name, StringComparer.Ordinal)) { OpCode o = (OpCode)f.GetValue(null); foreach (char ch in o.Name + o.Value + o.Size + (int)o.OperandType + (int)o.FlowControl + (int)o.StackBehaviourPop + (int)o.StackBehaviourPush + (int)o.OpCodeType) h = unchecked(h * 31 + ch); c++; } return c + " " + h; });
        T("offset", () => { var d = new DynamicMethod("O", typeof(void), null); var g = d.GetILGenerator(); int a = g.ILOffset; g.Emit(OpCodes.Ldc_I4, 5); int b = g.ILOffset; g.Emit(OpCodes.Pop); g.Emit(OpCodes.Ceq); return a + " " + b + " " + g.ILOffset; });
        T("bad il", () => { var d = new DynamicMethod("E", typeof(void), null); return d.CreateDelegate(typeof(Action)); });
        T("null arg", () => { var d = new DynamicMethod("E", typeof(void), null); d.GetILGenerator().Emit(OpCodes.Call, (MethodInfo)null); return "?"; });
        T("empty name", () => { AssemblyBuilder a; try { return Mod("Zed", out a).DefineType(""); } catch (ArgumentException) { return "no"; } });
    }
    static void Main() { Dynamic(); Types(); Save(); Codes(); }
}
