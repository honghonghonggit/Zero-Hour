// 프로그램에 든 자료(.resources)를 읽고 쓰기. ResourceManager는 문화권 폴더의 자료부터 찾고 없으면 프로그램 안의 것을 쓴다.
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Text;

namespace System.Resources {
    [Serializable] public class MissingSatelliteAssemblyException : SystemException { string _c; public MissingSatelliteAssemblyException() { } public MissingSatelliteAssemblyException(string message) : base(message) { } public MissingSatelliteAssemblyException(string message, string cultureName) : base(message) { _c = cultureName; } public MissingSatelliteAssemblyException(string message, Exception inner) : base(message, inner) { } public string CultureName { get { return _c; } } }
    public sealed class ResourceReader : IResourceReader {
        BinaryReader _r; string[] _names, _types; int[] _at; long _data; int _ver;
        public ResourceReader(string fileName) : this(new FileStream(fileName, FileMode.Open, FileAccess.Read, FileShare.Read)) { }
        public ResourceReader(Stream stream) {
            if (stream == null) throw new ArgumentNullException("stream"); if (!stream.CanRead) throw new ArgumentException("Stream was not readable.");
            BinaryReader r = _r = new BinaryReader(stream, Encoding.UTF8);
            try {
                if (r.ReadInt32() != unchecked((int)0xBEEFCACE)) throw new ArgumentException("Stream is not a valid resource file.");
                int v = r.ReadInt32(), skip = r.ReadInt32(); if (v > 1) stream.Seek(skip, SeekOrigin.Current); else { r.ReadString(); r.ReadString(); }
                _ver = r.ReadInt32(); int n = r.ReadInt32(); _types = new string[r.ReadInt32()]; for (int i = 0; i < _types.Length; i++) _types[i] = r.ReadString();
                while ((stream.Position & 7) != 0) r.ReadByte();
                for (int i = 0; i < n; i++) r.ReadInt32();
                int[] pos = new int[n]; for (int i = 0; i < n; i++) pos[i] = r.ReadInt32();
                _data = r.ReadInt32(); long names = stream.Position; _names = new string[n]; _at = new int[n];
                for (int i = 0; i < n; i++) { stream.Position = names + pos[i]; byte[] b = r.ReadBytes(Size()); _names[i] = Encoding.Unicode.GetString(b); _at[i] = r.ReadInt32(); }
            } catch (EndOfStreamException e) { throw new BadImageFormatException("Resource data is corrupt.", e); }
        }
        int Size() { int v = 0, s = 0, b; do { b = _r.ReadByte(); v |= (b & 0x7f) << s; s += 7; } while ((b & 0x80) != 0); return v; }
        internal object Value(int i) {
            Stream s = _r.BaseStream; s.Position = _data + _at[i]; int t = Size();
            if (_ver == 1) { if (t == -1 || t >= _types.Length) return null; string n = _types[t]; int c = n.IndexOf(','); switch (c < 0 ? n : n.Substring(0, c)) { case "System.String": t = 1; break; case "System.Int32": t = 8; break; case "System.Boolean": t = 2; break; case "System.Byte": t = 4; break; case "System.Int64": t = 10; break; case "System.Double": t = 13; break; case "System.DateTime": return new DateTime(_r.ReadInt64()); case "System.TimeSpan": t = 16; break; default: t += 64; break; } }
            switch (t) {
                case 0: return null; case 1: return _r.ReadString(); case 2: return _r.ReadBoolean(); case 3: return (char)_r.ReadUInt16(); case 4: return _r.ReadByte(); case 5: return _r.ReadSByte(); case 6: return _r.ReadInt16(); case 7: return _r.ReadUInt16(); case 8: return _r.ReadInt32(); case 9: return _r.ReadUInt32(); case 10: return _r.ReadInt64(); case 11: return _r.ReadUInt64(); case 12: return _r.ReadSingle(); case 13: return _r.ReadDouble(); case 14: return _r.ReadDecimal();
                case 15: return DateTime.FromBinary(_r.ReadInt64()); case 16: return new TimeSpan(_r.ReadInt64()); case 32: return _r.ReadBytes(_r.ReadInt32()); case 33: return new MemoryStream(_r.ReadBytes(_r.ReadInt32()), false);
            }
            if (t < 64 || t - 64 >= _types.Length) throw new BadImageFormatException("Resource data is corrupt.");
            return new System.Runtime.Serialization.Formatters.Binary.BinaryFormatter().Deserialize(s);
        }
        internal string[] Names { get { return _names; } }
        public void GetResourceData(string resourceName, out string resourceType, out byte[] resourceData) {
            int i = Array.IndexOf(_names, resourceName); if (i < 0) throw new ArgumentException("The specified resource name \"" + resourceName + "\" does not exist in the resource file.");
            long end = _r.BaseStream.Length - _data; foreach (int p in _at) if (p > _at[i] && p < end) end = p;
            _r.BaseStream.Position = _data + _at[i]; int t = Size(); string[] c = { "Null", "String", "Boolean", "Char", "Byte", "SByte", "Int16", "UInt16", "Int32", "UInt32", "Int64", "UInt64", "Single", "Double", "Decimal", "DateTime", "TimeSpan" };
            resourceType = t < c.Length ? "ResourceTypeCode." + c[t] : t == 32 ? "ResourceTypeCode.ByteArray" : t == 33 ? "ResourceTypeCode.Stream" : _types[t - 64]; resourceData = _r.ReadBytes((int)(_data + end - _r.BaseStream.Position));
        }
        public IDictionaryEnumerator GetEnumerator() { return new Each(this); }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
        sealed class Each : IDictionaryEnumerator {
            ResourceReader _r; int _i = -1; internal Each(ResourceReader r) { _r = r; }
            public bool MoveNext() { return ++_i < _r._names.Length; }
            public object Key { get { return _r._names[_i]; } }
            public object Value { get { return _r.Value(_i); } }
            public DictionaryEntry Entry { get { return new DictionaryEntry(Key, Value); } }
            public object Current { get { return Entry; } }
            public void Reset() { _i = -1; }
        }
        public void Close() { if (_r != null) _r.Close(); _r = null; }
        public void Dispose() { Close(); }
    }
    public sealed class ResourceWriter : IResourceWriter {
        Stream _s; SortedDictionary<string, object> _v = new SortedDictionary<string, object>(StringComparer.Ordinal); bool _done;
        public ResourceWriter(string fileName) : this(new FileStream(fileName, FileMode.Create)) { }
        public ResourceWriter(Stream stream) { if (stream == null) throw new ArgumentNullException("stream"); _s = stream; }
        void Put(string n, object v) { if (n == null) throw new ArgumentNullException("name"); _v.Add(n, v); }
        public void AddResource(string name, string value) { Put(name, value); }
        public void AddResource(string name, object value) { Put(name, value); }
        public void AddResource(string name, byte[] value) { Put(name, value); }
        public void AddResource(string name, Stream value) { Put(name, value); }
        public void AddResource(string name, Stream value, bool closeAfterWrite) { Put(name, value); }
        static int Hash(string s) { uint h = 5381; foreach (char c in s) h = (h << 5) + h ^ c; return (int)h; }
        static void Size(BinaryWriter w, int v) { uint u = (uint)v; for (; u >= 0x80; u >>= 7) w.Write((byte)(u | 0x80)); w.Write((byte)u); }
        public void Generate() {
            if (_done) return; _done = true;
            BinaryWriter w = new BinaryWriter(_s, Encoding.UTF8); string rt = "System.Resources.ResourceReader, mscorlib, Version=4.0.0.0, Culture=neutral, PublicKeyToken=b77a5c561934e089", st = "System.Resources.RuntimeResourceSet";
            w.Write(unchecked((int)0xBEEFCACE)); w.Write(1); MemoryStream hm = new MemoryStream(); BinaryWriter hw = new BinaryWriter(hm); hw.Write(rt); hw.Write(st); hw.Flush(); w.Write((int)hm.Length); w.Write(hm.ToArray());
            w.Write(2); w.Write(_v.Count); List<string> types = new List<string>(); MemoryStream dm = new MemoryStream(), nm = new MemoryStream(); BinaryWriter d = new BinaryWriter(dm, Encoding.UTF8), n = new BinaryWriter(nm, Encoding.Unicode);
            int k = _v.Count, i = 0; int[] hash = new int[k], pos = new int[k];
            foreach (KeyValuePair<string, object> p in _v) { hash[i] = Hash(p.Key); pos[i++] = (int)nm.Position; byte[] b = Encoding.Unicode.GetBytes(p.Key); Size(n, b.Length); n.Write(b); n.Write((int)dm.Position); Value(d, p.Value, types); d.Flush(); n.Flush(); }
            w.Write(types.Count); foreach (string t in types) w.Write(t); w.Flush();
            for (int g = (int)_s.Position & 7, j = 0; g > 0 && j < 8 - g; j++) w.Write("PAD"[j % 3] is char c ? (byte)c : (byte)0);
            Array.Sort(hash, pos); foreach (int h in hash) w.Write(h); foreach (int h in pos) w.Write(h);
            w.Flush(); w.Write((int)(_s.Position + 4 + nm.Length)); w.Write(nm.ToArray()); w.Write(dm.ToArray()); w.Flush();
        }
        static void Value(BinaryWriter w, object v, List<string> types) {
            if (v == null) { w.Write((byte)0); return; }
            if (v is string) { w.Write((byte)1); w.Write((string)v); } else if (v is bool) { w.Write((byte)2); w.Write((bool)v); } else if (v is char) { w.Write((byte)3); w.Write((ushort)(char)v); } else if (v is byte) { w.Write((byte)4); w.Write((byte)v); } else if (v is sbyte) { w.Write((byte)5); w.Write((sbyte)v); } else if (v is short) { w.Write((byte)6); w.Write((short)v); } else if (v is ushort) { w.Write((byte)7); w.Write((ushort)v); } else if (v is int) { w.Write((byte)8); w.Write((int)v); } else if (v is uint) { w.Write((byte)9); w.Write((uint)v); } else if (v is long) { w.Write((byte)10); w.Write((long)v); } else if (v is ulong) { w.Write((byte)11); w.Write((ulong)v); } else if (v is float) { w.Write((byte)12); w.Write((float)v); } else if (v is double) { w.Write((byte)13); w.Write((double)v); } else if (v is decimal) { w.Write((byte)14); w.Write((decimal)v); } else if (v is DateTime) { w.Write((byte)15); w.Write(((DateTime)v).ToBinary()); } else if (v is TimeSpan) { w.Write((byte)16); w.Write(((TimeSpan)v).Ticks); }
            else if (v is byte[]) { byte[] b = (byte[])v; w.Write((byte)32); w.Write(b.Length); w.Write(b); }
            else if (v is Stream) { MemoryStream m = new MemoryStream(); ((Stream)v).CopyTo(m); w.Write((byte)33); w.Write((int)m.Length); w.Write(m.ToArray()); }
            else { string t = v.GetType().AssemblyQualifiedName; int i = types.IndexOf(t); if (i < 0) { i = types.Count; types.Add(t); } Size(w, 64 + i); MemoryStream m = new MemoryStream(); new System.Runtime.Serialization.Formatters.Binary.BinaryFormatter().Serialize(m, v); w.Write(m.ToArray()); }
        }
        public void Close() { Generate(); _s.Close(); }
        public void Dispose() { Close(); }
    }
    [Serializable] public class ResourceSet : IDisposable, IEnumerable {
        protected IResourceReader Reader; protected Hashtable Table; Dictionary<string, string> _fold;
        protected ResourceSet() { Table = new Hashtable(); }
        public ResourceSet(string fileName) : this(new ResourceReader(fileName)) { }
        public ResourceSet(Stream stream) : this(new ResourceReader(stream)) { }
        public ResourceSet(IResourceReader reader) { if (reader == null) throw new ArgumentNullException("reader"); Reader = reader; Table = new Hashtable(); ReadResources(); }
        // 값은 처음 찾을 때 읽는다. 그림처럼 우리가 못 푸는 값이 섞여 있어도 글은 읽을 수 있어야 한다
        sealed class Lazy { internal ResourceReader R; internal int I; }
        protected virtual void ReadResources() { ResourceReader r = Reader as ResourceReader; if (r != null) { string[] n = r.Names; for (int i = 0; i < n.Length; i++) { Lazy l = new Lazy(); l.R = r; l.I = i; Table[n[i]] = l; } return; } foreach (DictionaryEntry e in Reader) Table[e.Key] = e.Value; }
        object Open(object k) { object v = Table[k]; Lazy l = v as Lazy; if (l != null) { v = l.R.Value(l.I); if (!(v is Stream)) Table[k] = v; } return v; }
        public virtual void Close() { Dispose(true); }
        public void Dispose() { Dispose(true); }
        protected virtual void Dispose(bool disposing) { if (disposing && Reader != null) Reader.Close(); Reader = null; Table = null; }
        public virtual Type GetDefaultReader() { return typeof(ResourceReader); }
        public virtual Type GetDefaultWriter() { return typeof(ResourceWriter); }
        void Live() { if (Table == null) throw new ObjectDisposedException(null, "Cannot access a closed resource set."); }
        public virtual IDictionaryEnumerator GetEnumerator() { Live(); Hashtable h = new Hashtable(); foreach (object k in new ArrayList(Table.Keys)) h[k] = Open(k); return h.GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
        string Key(string n, bool fold) { if (!fold || Table.ContainsKey(n)) return n; if (_fold == null) { _fold = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase); foreach (string k in Table.Keys) _fold[k] = k; } string r; return _fold.TryGetValue(n, out r) ? r : n; }
        public virtual object GetObject(string name) { return GetObject(name, false); }
        public virtual object GetObject(string name, bool ignoreCase) { if (name == null) throw new ArgumentNullException("name"); Live(); return Open(Key(name, ignoreCase)); }
        public virtual string GetString(string name) { return GetString(name, false); }
        public virtual string GetString(string name, bool ignoreCase) { object o = GetObject(name, ignoreCase); if (o != null && !(o is string)) throw new InvalidOperationException("Resource '" + name + "' was not a String - call GetObject instead."); return (string)o; }
    }
    [Serializable] public class ResourceManager {
        public static readonly int MagicNumber = unchecked((int)0xBEEFCACE), HeaderVersionNumber = 1;
        protected string BaseNameField; protected Assembly MainAssembly; protected Hashtable ResourceSets; Type _from; Type _set; bool _fold; string _dir; Dictionary<string, ResourceSet> _all = new Dictionary<string, ResourceSet>();
        protected ResourceManager() { }
        [MethodImpl(MethodImplOptions.NoInlining)] public ResourceManager(Type resourceSource) { if (resourceSource == null) throw new ArgumentNullException("resourceSource"); _from = resourceSource; MainAssembly = resourceSource.Assembly; BaseNameField = resourceSource.FullName; }
        public ResourceManager(string baseName, Assembly assembly) { if (baseName == null) throw new ArgumentNullException("baseName"); if (assembly == null) throw new ArgumentNullException("assembly"); MainAssembly = assembly; BaseNameField = baseName; }
        public ResourceManager(string baseName, Assembly assembly, Type usingResourceSet) : this(baseName, assembly) { _set = usingResourceSet; }
        public static ResourceManager CreateFileBasedResourceManager(string baseName, string resourceDir, Type usingResourceSet) { ResourceManager m = new ResourceManager(); m.BaseNameField = baseName; m._dir = resourceDir; m._set = usingResourceSet; return m; }
        public virtual string BaseName { get { return BaseNameField; } }
        public virtual bool IgnoreCase { get { return _fold; } set { _fold = value; } }
        public virtual Type ResourceSetType { get { return _set ?? typeof(ResourceSet); } }
        protected UltimateResourceFallbackLocation FallbackLocation { get; set; }
        protected static CultureInfo GetNeutralResourcesLanguage(Assembly a) { NeutralResourcesLanguageAttribute n = (NeutralResourcesLanguageAttribute)Attribute.GetCustomAttribute(a, typeof(NeutralResourcesLanguageAttribute)); return n == null ? CultureInfo.InvariantCulture : new CultureInfo(n.CultureName); }
        protected static Version GetSatelliteContractVersion(Assembly a) { return null; }
        protected virtual string GetResourceFileName(CultureInfo culture) { return BaseNameField + (culture.Name.Length > 0 ? "." + culture.Name : "") + ".resources"; }
        ResourceSet Open(Assembly a, string file) {
            Stream s = a.GetManifestResourceStream(file);
            if (s == null) foreach (string n in a.GetManifestResourceNames()) if (string.Equals(n, file, StringComparison.OrdinalIgnoreCase)) s = a.GetManifestResourceStream(n);
            return s == null ? null : _set == null || _set == typeof(ResourceSet) ? new ResourceSet(s) : (ResourceSet)Activator.CreateInstance(_set, s);
        }
        protected virtual ResourceSet InternalGetResourceSet(CultureInfo culture, bool createIfNotExists, bool tryParents) {
            for (CultureInfo c = culture; ; c = c.Parent) {
                ResourceSet r;
                lock (_all) if (!_all.TryGetValue(c.Name, out r)) {
                    string file = GetResourceFileName(c);
                    if (_dir != null) { string p = Path.Combine(_dir, file); r = File.Exists(p) ? new ResourceSet(p) : null; }
                    else if (c.Name.Length == 0) r = Open(MainAssembly, file);
                    else { Assembly a = null; try { a = MainAssembly.GetSatelliteAssembly(c); } catch (FileNotFoundException) { } r = a == null ? null : Open(a, file); }
                    _all[c.Name] = r;
                }
                if (r != null) return r;
                if (!tryParents) return null;
                if (c.Name.Length == 0) break;
            }
            string want = GetResourceFileName(CultureInfo.InvariantCulture);
            if (_dir != null) throw new MissingManifestResourceException("Could not find any resources appropriate for the specified culture (or the neutral culture) on disk.\r\nbaseName: " + BaseNameField + "  locationInfo: " + (_from == null ? "<null>" : _from.FullName) + "  fileName: " + want);
            throw new MissingManifestResourceException("Could not find any resources appropriate for the specified culture or the neutral culture.  Make sure \"" + want + "\" was correctly embedded or linked into assembly \"" + MainAssembly.GetName().Name + "\" at compile time, or that all the satellite assemblies required are loadable and fully signed.");
        }
        public virtual ResourceSet GetResourceSet(CultureInfo culture, bool createIfNotExists, bool tryParents) { if (culture == null) throw new ArgumentNullException("culture"); return InternalGetResourceSet(culture, createIfNotExists, tryParents); }
        object Find(string name, CultureInfo c, bool text) {
            if (name == null) throw new ArgumentNullException("name");
            c = c ?? CultureInfo.CurrentUICulture;
            for (; ; c = c.Parent) { ResourceSet s = InternalGetResourceSet(c, true, c.Name.Length == 0); if (s != null) { object v = text ? s.GetString(name, _fold) : s.GetObject(name, _fold); if (v != null) return v; } if (c.Name.Length == 0) return null; }
        }
        public virtual string GetString(string name) { return GetString(name, null); }
        public virtual string GetString(string name, CultureInfo culture) { return (string)Find(name, culture, true); }
        public virtual object GetObject(string name) { return GetObject(name, null); }
        public virtual object GetObject(string name, CultureInfo culture) { return Find(name, culture, false); }
        public UnmanagedMemoryStream GetStream(string name) { return GetStream(name, null); }
        public UnmanagedMemoryStream GetStream(string name, CultureInfo culture) { object o = Find(name, culture, false); if (o == null) return null; UnmanagedMemoryStream u = o as UnmanagedMemoryStream; if (u == null) throw new InvalidOperationException("Resource '" + name + "' was not a Stream - call GetObject instead."); return u; }
        public virtual void ReleaseAllResources() { lock (_all) { foreach (ResourceSet s in _all.Values) if (s != null) s.Close(); _all.Clear(); } }
    }
}
