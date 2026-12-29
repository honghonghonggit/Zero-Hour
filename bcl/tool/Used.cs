// 진짜 프로그램들이 부르는 .NET 기능 가운데 우리 bcl.dll에 없는 것을 센다. 만드는 동안 쓰는 도구다.
// 쓰는 법: python3 bcl/used.py 폴더... [-v 이름의 일부]   (폴더 하나를 프로그램 하나로 친다)
using System;
using System.Collections.Generic;
using System.Collections.Immutable;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Reflection.Metadata;
using System.Reflection.PortableExecutable;

class Names : ISignatureTypeProvider<string, object> {
    public string GetArrayType(string e, ArrayShape s) => e + "[" + new string(',', s.Rank - 1) + "]";
    public string GetByReferenceType(string e) => e + "&";
    public string GetFunctionPointerType(MethodSignature<string> s) => "fn";
    public string GetGenericInstantiation(string g, ImmutableArray<string> a) => g + "<" + string.Join(",", a) + ">";
    public string GetGenericMethodParameter(object c, int i) => "!!" + i;
    public string GetGenericTypeParameter(object c, int i) => "!" + i;
    public string GetModifiedType(string m, string u, bool r) => u;
    public string GetPinnedType(string e) => e;
    public string GetPointerType(string e) => e + "*";
    public string GetPrimitiveType(PrimitiveTypeCode c) => c.ToString();
    public string GetSZArrayType(string e) => e + "[]";
    public string GetTypeFromDefinition(MetadataReader r, TypeDefinitionHandle h, byte k) => r.GetString(r.GetTypeDefinition(h).Name);
    public string GetTypeFromReference(MetadataReader r, TypeReferenceHandle h, byte k) => r.GetString(r.GetTypeReference(h).Name);
    public string GetTypeFromSpecification(MetadataReader r, object c, TypeSpecificationHandle h, byte k) => r.GetTypeSpecification(h).DecodeSignature(this, c);
}
class P {
    static readonly Names N = new Names();
    static string Full(MetadataReader r, TypeDefinitionHandle h) { var t = r.GetTypeDefinition(h); var o = t.GetDeclaringType(); string n = r.GetString(t.Name), s = r.GetString(t.Namespace); return !o.IsNil ? Full(r, o) + "+" + n : s == "" ? n : s + "." + n; }
    // 다른 어셈블리의 형이면 (이름, 그 어셈블리)
    static (string, string) Ref(MetadataReader r, TypeReferenceHandle h) {
        var t = r.GetTypeReference(h); string n = r.GetString(t.Name), s = r.GetString(t.Namespace);
        if (t.ResolutionScope.Kind == HandleKind.TypeReference) { var o = Ref(r, (TypeReferenceHandle)t.ResolutionScope); return (o.Item1 + "+" + n, o.Item2); }
        return (s == "" ? n : s + "." + n, t.ResolutionScope.Kind == HandleKind.AssemblyReference ? r.GetString(r.GetAssemblyReference((AssemblyReferenceHandle)t.ResolutionScope).Name) : "");
    }
    static string Sig(MethodSignature<string> s) => "(" + string.Join(",", s.ParameterTypes) + ")" + s.ReturnType;
    static void Main(string[] a) {
        var have = new Dictionary<string, HashSet<string>>(); var up = new Dictionary<string, List<string>>();
        using (var pe = new PEReader(File.OpenRead(a[0]))) {
            var r = pe.GetMetadataReader();
            foreach (var h in r.TypeDefinitions) {
                var t = r.GetTypeDefinition(h); var s = have[Full(r, h)] = new HashSet<string>();
                foreach (var m in t.GetMethods()) { var d = r.GetMethodDefinition(m); s.Add(r.GetString(d.Name) + Sig(d.DecodeSignature(N, null))); }
                foreach (var f in t.GetFields()) s.Add(r.GetString(r.GetFieldDefinition(f).Name));
                var b = new List<string>(); up[Full(r, h)] = b;
                var hs = t.GetInterfaceImplementations().Select(i => r.GetInterfaceImplementation(i).Interface).ToList(); if (!t.BaseType.IsNil) hs.Add(t.BaseType);
                foreach (var x in hs) b.Add(Named(r, x));
            }
        }
        string view = null; int least = 1; var dirs = new List<string>();
        for (int i = 1; i < a.Length; i++) if (a[i] == "-v") view = a[++i]; else if (a[i] == "-n") least = int.Parse(a[++i]); else dirs.Add(a[i]);
        var miss = new Dictionary<string, HashSet<string>>(); var types = new Dictionary<string, HashSet<string>>();
        void Put(Dictionary<string, HashSet<string>> d, string k, string who) { if (!d.TryGetValue(k, out var s)) d[k] = s = new HashSet<string>(); s.Add(who); }
        bool Has(string t, string m) { if (!have.TryGetValue(t, out var s)) return false; if (s.Contains(m)) return true; foreach (var b in up[t]) if (Has(b, m)) return true; return false; }
        foreach (var dir in dirs) {
            var fs = Directory.GetFiles(dir, "*.*", SearchOption.TopDirectoryOnly).Where(f => f.EndsWith(".exe", StringComparison.OrdinalIgnoreCase) || f.EndsWith(".dll", StringComparison.OrdinalIgnoreCase)).ToList();
            var own = fs.Select(f => Path.GetFileNameWithoutExtension(f)).ToHashSet(StringComparer.OrdinalIgnoreCase);
            string who = Path.GetFileName(dir.TrimEnd('/'));
            foreach (var f in fs) try {
                using var pe = new PEReader(File.OpenRead(f)); if (!pe.HasMetadata) continue; var r = pe.GetMetadataReader();
                bool Ours(string asm) => (asm == "mscorlib" || asm == "netstandard" || asm.StartsWith("System") || asm.StartsWith("Microsoft.CSharp") || asm == "WindowsBase" || asm.StartsWith("Microsoft.VisualBasic")) && !own.Contains(asm);
                foreach (var h in r.TypeReferences) { var (n, asm) = Ref(r, h); if (Ours(asm) && !have.ContainsKey(n)) Put(types, n, who); }
                foreach (var h in r.MemberReferences) {
                    var m = r.GetMemberReference(h); EntityHandle p = m.Parent;
                    if (p.Kind == HandleKind.TypeSpecification) p = Open(r, (TypeSpecificationHandle)p);
                    if (p.Kind != HandleKind.TypeReference) continue;
                    var (n, asm) = Ref(r, (TypeReferenceHandle)p); if (!Ours(asm) || !have.ContainsKey(n)) continue;
                    string k = r.GetString(m.Name); if (m.GetKind() == MemberReferenceKind.Method) k += Sig(m.DecodeMethodSignature(N, null));
                    if (!Has(n, k)) Put(miss, n + "::" + k, who);
                }
            } catch (BadImageFormatException) { }
        }
        if (view != null) { foreach (var k in miss.Concat(types).Where(x => x.Key.Contains(view)).OrderBy(x => x.Key)) if (k.Value.Count >= least) Console.WriteLine(k.Key + "  " + k.Value.Count + " " + string.Join(",", k.Value.Take(3))); return; }
        Console.WriteLine("없는 형 " + types.Count + "개");
        foreach (var g in types.GroupBy(x => x.Key.Split('+')[0].Contains('.') ? x.Key.Split('+')[0][..x.Key.Split('+')[0].LastIndexOf('.')] : "").OrderByDescending(g => g.SelectMany(x => x.Value).Distinct().Count())) Console.WriteLine("  " + g.Key + " 형 " + g.Count() + " 프로그램 " + g.SelectMany(x => x.Value).Distinct().Count());
        Console.WriteLine("없는 멤버 " + miss.Count + "개");
    }
    static string Named(MetadataReader r, EntityHandle h) => h.Kind == HandleKind.TypeDefinition ? Full(r, (TypeDefinitionHandle)h) : h.Kind == HandleKind.TypeReference ? Ref(r, (TypeReferenceHandle)h).Item1 : Named(r, Open(r, (TypeSpecificationHandle)h));
    static EntityHandle Open(MetadataReader r, TypeSpecificationHandle h) {
        var b = r.GetBlobReader(r.GetTypeSpecification(h).Signature); if (b.ReadByte() != 0x15) return default; b.ReadByte(); return b.ReadTypeHandle();
    }
}
