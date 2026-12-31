// 이름과 모양이 전부인 형(열거형, 대리자, 인터페이스, 값만 담는 이름표와 사건 인자)을 .NET Framework 4.7.2의 참조 표에서 옮겨 적는다.
// 손으로 쓴 것이 bcl.dll에 이미 있으면 건너뛰고, 우리에게 없는 형을 쓰는 것도 건너뛴다. 결과는 bcl/Shapes.cs
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Reflection.Metadata;
using System.Reflection.PortableExecutable;
using System.Text;
using System.Text.RegularExpressions;

class P {
    static HashSet<string> have = new HashSet<string>(), pick = new HashSet<string>();
    static string Key(Type t) => t.IsGenericType ? (t.IsGenericTypeDefinition ? t : t.GetGenericTypeDefinition()).FullName : t.FullName ?? t.Name;
    // 곧 손으로 쓸 형의 이름을 파일로 주면(ZH_PLAN) 있는 셈 친다. 서로 물린 형을 한 번에 넣을 때 쓴다
    static readonly HashSet<string> plan = new HashSet<string>(Environment.GetEnvironmentVariable("ZH_PLAN") is string f && File.Exists(f) ? File.ReadAllLines(f) : new string[0]);
    static bool Known(Type t) { if (t.HasElementType) return Known(t.GetElementType()); if (t.IsGenericParameter) return true; if (t.IsGenericType && !t.IsGenericTypeDefinition && !t.GetGenericArguments().All(Known)) return false; string k = Key(t); return have.Contains(k) || pick.Contains(k) || plan.Contains(k); }
    static string N(Type t) {
        if (t.IsByRef) return N(t.GetElementType()); if (t.IsPointer) return N(t.GetElementType()) + "*"; if (t.IsArray) return N(t.GetElementType()) + "[" + new string(',', t.GetArrayRank() - 1) + "]"; if (t.IsGenericParameter) return t.Name;
        if (t.FullName == "System.Void") return "void";
        string s = ""; var args = t.GetGenericArguments(); int used = 0; var chain = new List<Type>(); for (var x = t; x != null; x = x.DeclaringType) chain.Insert(0, x);
        foreach (var x in chain) { string n = x.Name; int i = n.IndexOf('`'); if (i > 0) { int k = int.Parse(n.Substring(i + 1)); n = n.Substring(0, i) + "<" + string.Join(", ", args.Skip(used).Take(k).Select(N)) + ">"; used += k; } s += "." + n; }
        return "global::" + (string.IsNullOrEmpty(t.Namespace) ? s.Substring(1) : t.Namespace + s);
    }
    static readonly HashSet<string> Words = new HashSet<string>("object string params ref out in event base class default operator checked fixed lock namespace new null this delegate enum interface continue return is as if else for foreach while do switch case break char int long short byte bool float double decimal void public private protected internal static virtual override abstract sealed const readonly extern unsafe volatile using struct typeof sizeof true false try catch finally throw goto explicit implicit stackalloc unchecked uint ulong ushort sbyte".Split(' '));
    static string Id(string s) => Words.Contains(s) ? "@" + s : s;
    static string Ps(ParameterInfo[] v) => string.Join(", ", v.Select((p, i) => (p.ParameterType.IsByRef ? (p.IsOut ? "out " : "ref ") : p.GetCustomAttributesData().Any(a => a.AttributeType.Name == "ParamArrayAttribute") ? "params " : "") + N(p.ParameterType) + " " + Id(string.IsNullOrEmpty(p.Name) ? "p" + i : p.Name)));
    static string Lit(object o, Type t) { if (o == null) return "null"; if (o is string s) return "\"" + s + "\""; if (o is bool b) return b ? "true" : "false"; return "(" + N(t) + ")" + (Convert.ToDecimal(o) < 0 ? "(" + o + ")" : o.ToString()); }
    static string Vary(Type t) => string.Join(", ", t.GetGenericArguments().Select(a => ((a.GenericParameterAttributes & GenericParameterAttributes.Covariant) != 0 ? "out " : (a.GenericParameterAttributes & GenericParameterAttributes.Contravariant) != 0 ? "in " : "") + a.Name));
    static string Bare(Type t) { int i = t.Name.IndexOf('`'); return i < 0 ? t.Name : t.Name.Substring(0, i) + "<" + Vary(t) + ">"; }
    static bool Deleg(Type t) => t.BaseType?.FullName == "System.MulticastDelegate";
    const BindingFlags Own = BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly;
    static IEnumerable<Type> Needs(Type t) {
        if (t.IsEnum) yield break;
        if (Deleg(t)) { var m = t.GetMethod("Invoke"); yield return m.ReturnType; foreach (var p in m.GetParameters()) yield return p.ParameterType; yield break; }
        if (t.IsInterface) { foreach (var i in t.GetInterfaces()) yield return i; } else yield return t.BaseType;
        foreach (var m in t.GetMethods(Own)) { yield return m.ReturnType; foreach (var p in m.GetParameters()) yield return p.ParameterType; }
        if (!t.IsInterface) foreach (var c in t.GetConstructors()) foreach (var p in c.GetParameters()) yield return p.ParameterType;
    }
    // 이름표와 사건 인자 가운데 생성자가 받은 것을 같은 이름의 속성에 담기만 하는 것
    static bool Bag(Type t) {
        if (!t.IsClass || t.IsGenericType) return false;
        bool tag = false; for (var b = t.BaseType; b != null; b = b.BaseType) tag |= b.FullName == "System.Attribute" || b.FullName == "System.EventArgs";
        for (var b = t.BaseType; b != null; b = b.BaseType) if (b.Name == "AsyncCompletedEventArgs") return false;
        if (!tag || t.IsAbstract || t.GetConstructors().Length == 0) return false;
        var ps = t.GetProperties(BindingFlags.Public | BindingFlags.Instance).Select(p => p.Name.ToLowerInvariant()).ToHashSet();
        foreach (var c in t.GetConstructors()) foreach (var p in c.GetParameters()) foreach (var q in t.GetProperties(BindingFlags.Public | BindingFlags.Instance)) if (q.Name.ToLowerInvariant() == (p.Name ?? "").ToLowerInvariant() && q.PropertyType != p.ParameterType) return false;
        return t.GetConstructors().All(c => c.GetParameters().All(p => ps.Contains((p.Name ?? "").ToLowerInvariant()))) && t.GetMethods(Own).All(m => m.IsSpecialName || m.Name == "Equals" || m.Name == "GetHashCode" || m.Name == "Match" || m.Name == "IsDefaultAttribute") && t.GetFields(BindingFlags.Public | BindingFlags.Static | BindingFlags.DeclaredOnly).Length == 0 && t.GetProperties(Own).All(p => p.GetIndexParameters().Length == 0);
    }
    static string Member(PropertyInfo p, bool iface) {
        var ix = p.GetIndexParameters(); bool g = p.GetGetMethod() != null, s = p.GetSetMethod() != null;
        return $"{N(p.PropertyType)} {(ix.Length > 0 ? "this[" + Ps(ix) + "]" : Id(p.Name))} {{ {(g ? "get; " : "")}{(s ? "set; " : "")}}}";
    }
    static string Write(Type t) {
        var b = new StringBuilder(); string flags = t.GetCustomAttributesData().Any(a => a.AttributeType.Name == "FlagsAttribute") ? "[global::System.Flags] " : "";
        if (t.IsEnum) {
            var u = t.GetEnumUnderlyingType().Name; string cs = u switch { "Byte" => " : byte", "SByte" => " : sbyte", "Int16" => " : short", "UInt16" => " : ushort", "UInt32" => " : uint", "Int64" => " : long", "UInt64" => " : ulong", _ => "" };
            return $"{flags}public enum {t.Name}{cs} {{ {string.Join(", ", t.GetFields(BindingFlags.Public | BindingFlags.Static).Select(f => Id(f.Name) + " = " + f.GetRawConstantValue()))} }}";
        }
        if (Deleg(t)) { var m = t.GetMethod("Invoke"); return $"public delegate {N(m.ReturnType)} {Bare(t)}({Ps(m.GetParameters())});"; }
        if (t.IsInterface) {
            var mine = t.GetInterfaces(); mine = mine.Where(i => !mine.Any(j => j != i && j.GetInterfaces().Contains(i))).ToArray();
            b.Append($"public interface {Bare(t)}{(mine.Length > 0 ? " : " + string.Join(", ", mine.Select(N)) : "")} {{ ");
            foreach (var p in t.GetProperties(Own)) b.Append((Hides(t, p.Name) ? "new " : "") + Member(p, true) + " ");
            foreach (var e in t.GetEvents(Own)) b.Append($"event {N(e.EventHandlerType)} {Id(e.Name)}; ");
            foreach (var m in t.GetMethods(Own)) if (!m.IsSpecialName) b.Append((Hides(t, m.Name) ? "new " : "") + $"{N(m.ReturnType)} {Id(m.Name)}{(m.IsGenericMethod ? "<" + string.Join(", ", m.GetGenericArguments().Select(N)) + ">" : "")}({Ps(m.GetParameters())}); ");
            return b.Append("}").ToString();
        }
        string usage = ""; var au = t.GetCustomAttributesData().FirstOrDefault(a => a.AttributeType.Name == "AttributeUsageAttribute");
        if (au != null) usage = $"[global::System.AttributeUsage((global::System.AttributeTargets){au.ConstructorArguments[0].Value}{string.Concat(au.NamedArguments.Select(n => ", " + n.MemberName + " = " + ((bool)n.TypedValue.Value ? "true" : "false")))})] ";
        b.Append($"{usage}public {(t.IsSealed ? "sealed " : "")}class {t.Name} : {N(t.BaseType)} {{ ");
        var props = t.GetProperties(Own); var all = t.GetProperties(BindingFlags.Public | BindingFlags.Instance);
        foreach (var p in props) { var gm = p.GetGetMethod() ?? p.GetSetMethod(); string v = gm.IsVirtual && !gm.IsFinal ? ((gm.Attributes & MethodAttributes.NewSlot) == 0 ? "override " : "virtual ") : ""; if (v == "override " && p.Name == "TypeId") continue; b.Append($"public {v}{N(p.PropertyType)} {Id(p.Name)} {{ get; {(p.GetSetMethod() == null ? "internal " : "")}set; }} "); }
        foreach (var c in t.GetConstructors()) {
            // 위 형의 속성은 위 형의 생성자에 넘긴다
            var ps = c.GetParameters(); var up = ps.Where(p => !props.Any(q => string.Equals(q.Name, p.Name, StringComparison.OrdinalIgnoreCase))).ToArray();
            b.Append($"public {t.Name}({Ps(ps)}){(up.Length > 0 ? " : base(" + string.Join(", ", up.Select(p => Id(p.Name))) + ")" : "")} {{ ");
            foreach (var p in ps) { var q = props.FirstOrDefault(x => string.Equals(x.Name, p.Name, StringComparison.OrdinalIgnoreCase)); if (q != null) b.Append($"this.{Id(q.Name)} = {(q.PropertyType != p.ParameterType ? "(" + N(q.PropertyType) + ")" : "")}{Id(p.Name)}; "); }
            b.Append("} ");
        }
        return b.Append("}").ToString();
    }
    static bool Hides(Type t, string n) => t.GetInterfaces().Any(i => i.GetMembers().Any(m => m.Name == n));
    static void Main(string[] a) {
        // a: bcl.dll Shapes.cs 참조폴더 어셈블리...
        using (var pe = new PEReader(File.OpenRead(a[0]))) {
            var r = pe.GetMetadataReader();
            string Full(TypeDefinitionHandle h) { var t = r.GetTypeDefinition(h); var o = t.GetDeclaringType(); string n = r.GetString(t.Name), s = r.GetString(t.Namespace); return !o.IsNil ? Full(o) + "+" + n : s == "" ? n : s + "." + n; }
            foreach (var h in r.TypeDefinitions) if ((r.GetTypeDefinition(h).Attributes & TypeAttributes.VisibilityMask) is TypeAttributes.Public or TypeAttributes.NestedPublic) have.Add(Full(h));
        }
        if (File.Exists(a[1])) foreach (Match m in Regex.Matches(File.ReadAllText(a[1]), @"^namespace (\S+) \{ .*?public (?:sealed )?(?:enum|interface|class|delegate \S+(?:<.*?>)?) (\w+)(<[^>]*>)?", RegexOptions.Multiline)) have.Remove(m.Groups[1].Value + "." + m.Groups[2].Value + (m.Groups[3].Success ? "`" + m.Groups[3].Value.Split(',').Length : ""));
        var cx = new MetadataLoadContext(new PathAssemblyResolver(Directory.GetFiles(a[2], "*.dll")), "mscorlib"); var cand = new List<Type>();
        foreach (var n in a.Skip(3)) foreach (var t in cx.LoadFromAssemblyPath(Path.Combine(a[2], n + ".dll")).GetTypes()) {
            if (!t.IsPublic || have.Contains(t.FullName) || string.IsNullOrEmpty(t.Namespace) || !t.Namespace.StartsWith("System") && !t.Namespace.StartsWith("Microsoft.") || Regex.IsMatch(t.Namespace, @"EnterpriseServices|\.Design\b|\.Hosting|Deployment|DirectoryServices")) continue;
            if (!t.Name.EndsWith("DescriptionAttribute") && (t.IsEnum || Deleg(t) || t.IsInterface || Bag(t))) if (pick.Add(t.FullName)) cand.Add(t);
        }
        for (bool more = true; more;) { more = false; foreach (var t in cand.ToList()) if (!Needs(t).All(Known)) { cand.Remove(t); pick.Remove(t.FullName); more = true; } }
        var o = new StringBuilder("// python3 bcl/shapes.py가 .NET Framework 4.7.2의 참조 표에서 옮겨 적은 것이다. 손으로 고치지 않는다\n");
        foreach (var t in cand.OrderBy(t => t.FullName, StringComparer.Ordinal)) o.Append("namespace " + t.Namespace + " { " + Write(t) + " }\n");
        File.WriteAllText(a[1], o.ToString()); Console.WriteLine(cand.Count + "개");
    }
}
