// 우리 클래스 라이브러리에 빠진 것을 진짜의 표(참조 어셈블리)와 견주어 찾는다. 만드는 동안 쓰는 도구이고 bcl.dll에는 들어가지 않는다.
// 쓰는 법: python3 bcl/missing.py [형 이름의 일부]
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
    public string GetTypeFromDefinition(MetadataReader r, TypeDefinitionHandle h, byte k) => Full(r, h).Split('.').Last();
    public string GetTypeFromReference(MetadataReader r, TypeReferenceHandle h, byte k) => r.GetString(r.GetTypeReference(h).Name);
    public string GetTypeFromSpecification(MetadataReader r, object c, TypeSpecificationHandle h, byte k) => r.GetTypeSpecification(h).DecodeSignature(this, c);
    public static string Full(MetadataReader r, TypeDefinitionHandle h) {
        var t = r.GetTypeDefinition(h);
        var o = t.GetDeclaringType();
        if (!o.IsNil) return Full(r, o) + "+" + r.GetString(t.Name);
        string ns = r.GetString(t.Namespace);
        return ns == "" ? r.GetString(t.Name) : ns + "." + r.GetString(t.Name);
    }
}
class P {
    static bool Seen(MetadataReader r, TypeDefinitionHandle h) {
        var t = r.GetTypeDefinition(h);
        var v = t.Attributes & TypeAttributes.VisibilityMask;
        return v == TypeAttributes.Public || (v == TypeAttributes.NestedPublic || v == TypeAttributes.NestedFamily || v == TypeAttributes.NestedFamORAssem) && Seen(r, t.GetDeclaringType());
    }
    static Dictionary<string, HashSet<string>> Load(string path, bool all) {
        var pe = new PEReader(new MemoryStream(File.ReadAllBytes(path)));
        var r = pe.GetMetadataReader();
        var names = new Names();
        var res = new Dictionary<string, HashSet<string>>();
        foreach (var h in r.TypeDefinitions) {
            if (!all && !Seen(r, h)) continue;
            var t = r.GetTypeDefinition(h);
            var set = new HashSet<string>();
            foreach (var m in t.GetMethods()) {
                var d = r.GetMethodDefinition(m);
                var a = d.Attributes & MethodAttributes.MemberAccessMask;
                if (!all && a != MethodAttributes.Public && a != MethodAttributes.Family && a != MethodAttributes.FamORAssem) continue;
                var s = d.DecodeSignature(names, null);
                set.Add(r.GetString(d.Name) + (s.GenericParameterCount > 0 ? "`" + s.GenericParameterCount : "") + "(" + string.Join(", ", s.ParameterTypes) + ") " + s.ReturnType);
            }
            foreach (var f in t.GetFields()) {
                var d = r.GetFieldDefinition(f);
                var a = d.Attributes & FieldAttributes.FieldAccessMask;
                if (all || a == FieldAttributes.Public || a == FieldAttributes.Family) set.Add("." + r.GetString(d.Name) + " " + d.DecodeSignature(names, null));
            }
            res[Names.Full(r, h)] = set;
        }
        return res;
    }
    // 앞은 우리 것, 뒤는 진짜 표들. 이름을 주면 그 이름이 든 형만 자세히 보여 준다
    static void Main(string[] a) {
        var mine = Load(a[0], true);
        string want = a[1];
        foreach (string path in a.Skip(2)) {
            var real = Load(path, false);
            var none = real.Keys.Where(k => !mine.ContainsKey(k)).OrderBy(x => x, StringComparer.Ordinal).ToList();
            Console.WriteLine("## " + Path.GetFileName(path) + ": 형 " + (real.Count - none.Count) + "/" + real.Count);
            if (want != "") Console.WriteLine("없는 형: " + string.Join(" ", none.Where(n => n.Contains(want))));
            foreach (var kv in real.OrderBy(k => k.Key, StringComparer.Ordinal)) {
                if (!mine.TryGetValue(kv.Key, out var have) || !kv.Key.Contains(want)) continue;
                var lack = kv.Value.Where(m => !have.Contains(m)).OrderBy(x => x, StringComparer.Ordinal).ToList();
                if (lack.Count > 0) Console.WriteLine(kv.Key + ": " + string.Join(" | ", lack));
            }
        }
    }
}
