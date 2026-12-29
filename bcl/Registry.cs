// 레지스트리. advapi32를 부르므로 가짜 PC의 기록과 되감기가 네이티브 프로그램과 같다.
using System.Collections.Generic;
using System;
using System.ComponentModel;
using System.IO;
using System.Runtime.InteropServices;
using System.Security;
using System.Text;
using Microsoft.Win32.SafeHandles;

namespace Microsoft.Win32.SafeHandles {
    public sealed class SafeRegistryHandle : SafeHandleZeroOrMinusOneIsInvalid { [DllImport("advapi32")] static extern int RegCloseKey(IntPtr h); internal SafeRegistryHandle() : base(true) { } public SafeRegistryHandle(IntPtr preexistingHandle, bool ownsHandle) : base(ownsHandle) { SetHandle(preexistingHandle); } protected override bool ReleaseHandle() { return RegCloseKey(handle) == 0; } }
}
namespace Microsoft.Win32 {
    public static class Registry {
        public static readonly RegistryKey ClassesRoot = Root(0), CurrentUser = Root(1), LocalMachine = Root(2), Users = Root(3), PerformanceData = Root(4), CurrentConfig = Root(5);
        static RegistryKey Root(int i) { return RegistryKey.OpenBaseKey((RegistryHive)(int.MinValue + i), RegistryView.Default); }
        static RegistryKey Split(string s, out string sub) {
            if (s == null) throw new ArgumentNullException("keyName"); int i = s.IndexOf('\\'); string r = (i < 0 ? s : s.Substring(0, i)).ToUpperInvariant(); sub = i < 0 ? "" : s.Substring(i + 1);
            switch (r) { case "HKEY_CURRENT_USER": return CurrentUser; case "HKEY_LOCAL_MACHINE": return LocalMachine; case "HKEY_CLASSES_ROOT": return ClassesRoot; case "HKEY_USERS": return Users; case "HKEY_CURRENT_CONFIG": return CurrentConfig; case "HKEY_PERFORMANCE_DATA": return PerformanceData; }
            throw new ArgumentException("Registry key name must start with a valid base key name.", "keyName");
        }
        public static object GetValue(string keyName, string valueName, object defaultValue) { string s; RegistryKey r = Split(keyName, out s); using (RegistryKey k = r.OpenSubKey(s)) return k == null ? null : k.GetValue(valueName, defaultValue); }
        public static void SetValue(string keyName, string valueName, object value) { SetValue(keyName, valueName, value, RegistryValueKind.Unknown); }
        public static void SetValue(string keyName, string valueName, object value, RegistryValueKind valueKind) { string s; RegistryKey r = Split(keyName, out s); using (RegistryKey k = r.CreateSubKey(s)) k.SetValue(valueName, value, valueKind); }
    }
    public sealed unsafe class RegistryKey : MarshalByRefObject, IDisposable {
        const string A = "advapi32";
        [DllImport(A, CharSet = CharSet.Unicode)] static extern int RegOpenKeyExW(IntPtr h, string sub, int o, int access, out IntPtr r);
        [DllImport(A, CharSet = CharSet.Unicode)] static extern int RegCreateKeyExW(IntPtr h, string sub, int z, string cls, int o, int access, IntPtr sec, out IntPtr r, out int how);
        [DllImport(A, CharSet = CharSet.Unicode)] static extern int RegDeleteKeyW(IntPtr h, string sub);
        [DllImport(A, CharSet = CharSet.Unicode)] static extern int RegDeleteValueW(IntPtr h, string v);
        [DllImport(A, CharSet = CharSet.Unicode)] static extern int RegQueryValueExW(IntPtr h, string v, IntPtr z, out int type, byte* to, ref int n);
        [DllImport(A, CharSet = CharSet.Unicode)] static extern int RegSetValueExW(IntPtr h, string v, int z, int type, byte* b, int n);
        [DllImport(A)] static extern int RegEnumKeyExW(IntPtr h, int i, char* to, ref int n, IntPtr z, IntPtr c, IntPtr cn, IntPtr t);
        [DllImport(A)] static extern int RegEnumValueW(IntPtr h, int i, char* to, ref int n, IntPtr z, IntPtr t, IntPtr d, IntPtr dn);
        [DllImport(A)] static extern int RegQueryInfoKeyW(IntPtr h, IntPtr c, IntPtr cn, IntPtr z, out int keys, IntPtr a, IntPtr b, out int vals, IntPtr d, IntPtr e, IntPtr f, IntPtr g);
        [DllImport(A)] static extern int RegCloseKey(IntPtr h);
        [DllImport(A)] static extern int RegFlushKey(IntPtr h);
        static readonly string[] Names = { "HKEY_CLASSES_ROOT", "HKEY_CURRENT_USER", "HKEY_LOCAL_MACHINE", "HKEY_USERS", "HKEY_PERFORMANCE_DATA", "HKEY_CURRENT_CONFIG" };
        IntPtr _h; string _name; bool _write, _root; int _view;
        RegistryKey(IntPtr h, string n, bool w, bool root, int view) { _h = h; _name = n; _write = w; _root = root; _view = view; }
        public static RegistryKey OpenBaseKey(RegistryHive hKey, RegistryView view) { int i = (int)hKey - int.MinValue; if (i < 0 || i > 5) throw new ArgumentException("Registry HKEY was out of the legal range."); return new RegistryKey((IntPtr)(int)hKey, Names[i], true, true, (int)view); }
        public static RegistryKey OpenRemoteBaseKey(RegistryHive hKey, string machineName) { if (string.IsNullOrEmpty(machineName)) return OpenBaseKey(hKey, RegistryView.Default); throw new IOException("The network path was not found.\r\n"); }
        public static RegistryKey OpenRemoteBaseKey(RegistryHive hKey, string machineName, RegistryView view) { return OpenRemoteBaseKey(hKey, machineName); }
        public static RegistryKey FromHandle(SafeRegistryHandle handle) { return new RegistryKey(handle.DangerousGetHandle(), "", true, false, 0); }
        public string Name { get { Live(); return _name; } }
        public RegistryView View { get { return (RegistryView)_view; } }
        public SafeRegistryHandle Handle { get { Live(); return new SafeRegistryHandle(_h, false); } }
        void Live() { if (_h == IntPtr.Zero) throw new ObjectDisposedException(_name, "Cannot access a closed registry key."); }
        void Writes() { Live(); if (!_write) throw new UnauthorizedAccessException("Cannot write to the registry key."); }
        static string Clean(string s) { if (s == null) throw new ArgumentNullException("name"); while (s.IndexOf("\\\\", StringComparison.Ordinal) >= 0) s = s.Replace("\\\\", "\\"); return s.TrimEnd('\\'); }
        Exception Error(int e, string what) { if (e == 5) return new UnauthorizedAccessException(what == null ? "Attempted to perform an unauthorized operation." : "Access to the registry key '" + _name + "\\" + what + "' is denied."); if (e == 2) return new IOException("The specified registry key does not exist.", e); return new IOException(Native.Message(e) + "\r\n", e); }
        public RegistryKey OpenSubKey(string name) { return OpenSubKey(name, false); }
        public RegistryKey OpenSubKey(string name, bool writable) { name = Clean(name); Live(); IntPtr r; int e = RegOpenKeyExW(_h, name, 0, (writable ? 0x2001f : 0x20019) | _view, out r); if (e == 5) throw new SecurityException("Requested registry access is not allowed."); if (e != 0) return null; return new RegistryKey(r, _name + "\\" + name, writable, false, _view); }
        public RegistryKey OpenSubKey(string name, RegistryKeyPermissionCheck permissionCheck) { return OpenSubKey(name, permissionCheck == RegistryKeyPermissionCheck.ReadWriteSubTree); }
        public RegistryKey CreateSubKey(string subkey) { return CreateSubKey(subkey, true); }
        public RegistryKey CreateSubKey(string subkey, bool writable) { subkey = Clean(subkey); Writes(); IntPtr r; int how, e = RegCreateKeyExW(_h, subkey, 0, null, 0, (writable ? 0x2001f : 0x20019) | _view, IntPtr.Zero, out r, out how); if (e != 0) throw Error(e, subkey); return new RegistryKey(r, subkey.Length == 0 ? _name : _name + "\\" + subkey, writable, false, _view); }
        public RegistryKey CreateSubKey(string subkey, bool writable, RegistryOptions options) { return CreateSubKey(subkey, writable); }
        public RegistryKey CreateSubKey(string subkey, RegistryKeyPermissionCheck permissionCheck) { return CreateSubKey(subkey, permissionCheck != RegistryKeyPermissionCheck.ReadSubTree); }
        public RegistryKey CreateSubKey(string subkey, RegistryKeyPermissionCheck permissionCheck, RegistryOptions options) { return CreateSubKey(subkey, permissionCheck); }
        public void DeleteSubKey(string subkey) { DeleteSubKey(subkey, true); }
        public void DeleteSubKey(string subkey, bool throwOnMissingSubKey) {
            subkey = Clean(subkey); Writes();
            using (RegistryKey k = OpenSubKey(subkey)) { if (k == null) { if (throwOnMissingSubKey) throw new ArgumentException("Cannot delete a subkey tree because the subkey does not exist."); return; } if (k.SubKeyCount > 0) throw new InvalidOperationException("Registry key has subkeys and recursive removes are not supported by this method."); }
            int e = RegDeleteKeyW(_h, subkey); if (e != 0) throw Error(e, subkey);
        }
        public void DeleteSubKeyTree(string subkey) { DeleteSubKeyTree(subkey, true); }
        public void DeleteSubKeyTree(string subkey, bool throwOnMissingSubKey) {
            subkey = Clean(subkey); if (subkey.Length == 0 && _root) throw new ArgumentException("Cannot delete a registry hive's subtree."); Writes();
            using (RegistryKey k = OpenSubKey(subkey, true)) { if (k == null) { if (throwOnMissingSubKey) throw new ArgumentException("Cannot delete a subkey tree because the subkey does not exist."); return; } foreach (string n in k.GetSubKeyNames()) k.DeleteSubKeyTree(n); }
            int e = RegDeleteKeyW(_h, subkey); if (e != 0) throw Error(e, subkey);
        }
        public void DeleteValue(string name) { DeleteValue(name, true); }
        public void DeleteValue(string name, bool throwOnMissingValue) { Writes(); int e = RegDeleteValueW(_h, name); if (e != 0 && throwOnMissingValue) throw new ArgumentException("No value exists with that name."); }
        public int SubKeyCount { get { Live(); int k, v; RegQueryInfoKeyW(_h, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, out k, IntPtr.Zero, IntPtr.Zero, out v, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero); return k; } }
        public int ValueCount { get { Live(); int k, v; RegQueryInfoKeyW(_h, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, out k, IntPtr.Zero, IntPtr.Zero, out v, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero); return v; } }
        public string[] GetSubKeyNames() { Live(); List<string> l = new List<string>(); char* b = stackalloc char[300]; for (int i = 0; ; i++) { int n = 300; if (RegEnumKeyExW(_h, i, b, ref n, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero) != 0) break; l.Add(new string(b, 0, n)); } return l.ToArray(); }
        public string[] GetValueNames() { Live(); List<string> l = new List<string>(); char[] a = new char[16400]; fixed (char* b = a) for (int i = 0; ; i++) { int n = 16400; if (RegEnumValueW(_h, i, b, ref n, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero) != 0) break; l.Add(new string(b, 0, n)); } return l.ToArray(); }
        public object GetValue(string name) { return GetValue(name, null); }
        public object GetValue(string name, object defaultValue) { return GetValue(name, defaultValue, RegistryValueOptions.None); }
        public object GetValue(string name, object defaultValue, RegistryValueOptions options) {
            Live(); int t, n = 0; if (RegQueryValueExW(_h, name, IntPtr.Zero, out t, null, ref n) != 0) return defaultValue;
            byte[] a = new byte[n + 2]; fixed (byte* b = a) if (RegQueryValueExW(_h, name, IntPtr.Zero, out t, b, ref n) != 0) return defaultValue;
            switch (t) {
                case 4: return n >= 4 ? (object)BitConverter.ToInt32(a, 0) : a[0]; case 5: Array.Reverse(a, 0, 4); return BitConverter.ToInt32(a, 0); case 11: return BitConverter.ToInt64(a, 0);
                case 1: case 2: { string s = Encoding.Unicode.GetString(a, 0, n & ~1); if (s.EndsWith("\0", StringComparison.Ordinal)) s = s.Substring(0, s.Length - 1); return t == 2 && (options & RegistryValueOptions.DoNotExpandEnvironmentNames) == 0 ? Environment.ExpandEnvironmentVariables(s) : s; }
                case 7: { string s = Encoding.Unicode.GetString(a, 0, n & ~1); List<string> l = new List<string>(); int i = 0; while (i < s.Length) { int e = s.IndexOf('\0', i); if (e < 0) e = s.Length; if (e == i && e >= s.Length - 1) break; l.Add(s.Substring(i, e - i)); i = e + 1; } return l.ToArray(); }
                default: { byte[] r = new byte[n]; Array.Copy(a, 0, r, 0, n); return r; }
            }
        }
        public RegistryValueKind GetValueKind(string name) { Live(); int t, n = 0; int e = RegQueryValueExW(_h, name, IntPtr.Zero, out t, null, ref n); if (e != 0) throw Error(e, null); return t == 0 ? RegistryValueKind.None : t == 5 ? RegistryValueKind.DWord : (RegistryValueKind)t; }
        public void SetValue(string name, object value) { SetValue(name, value, RegistryValueKind.Unknown); }
        public void SetValue(string name, object value, RegistryValueKind valueKind) {
            if (value == null) throw new ArgumentNullException("value"); Writes();
            if (valueKind == RegistryValueKind.Unknown) valueKind = value is int ? RegistryValueKind.DWord : value is byte[] ? RegistryValueKind.Binary : value is string[] ? RegistryValueKind.MultiString : value is Array ? throw new ArgumentException("RegistryKey.SetValue does not support arrays of type '" + value.GetType().Name + "'. Only Byte[] and String[] are supported.") : RegistryValueKind.String;
            byte[] b;
            try {
                switch (valueKind) {
                    case RegistryValueKind.String: case RegistryValueKind.ExpandString: b = Encoding.Unicode.GetBytes(value + "\0"); break;
                    case RegistryValueKind.MultiString: { StringBuilder s = new StringBuilder(); foreach (string x in (string[])value) { if (x == null) throw new ArgumentException("RegistryKey.SetValue does not allow a String[] that contains a null String reference."); s.Append(x).Append('\0'); } b = Encoding.Unicode.GetBytes(s.Append('\0').ToString()); break; }
                    case RegistryValueKind.DWord: b = BitConverter.GetBytes(Convert.ToInt32(value)); break; case RegistryValueKind.QWord: b = BitConverter.GetBytes(Convert.ToInt64(value)); break;
                    default: b = (byte[])value; break;
                }
            } catch (Exception e) when (e is OverflowException || e is InvalidCastException || e is FormatException) { throw new ArgumentException("The type of the value object did not match the specified RegistryValueKind or the object could not be properly converted."); }
            int r; fixed (byte* p = b) r = RegSetValueExW(_h, name, 0, valueKind == RegistryValueKind.None ? 0 : (int)valueKind, p, b.Length); if (r != 0) throw Error(r, null);
        }
        public void Flush() { if (_h != IntPtr.Zero) RegFlushKey(_h); }
        public void Close() { if (_h != IntPtr.Zero && !_root) { RegCloseKey(_h); _h = IntPtr.Zero; } }
        public void Dispose() { Close(); }
        public override string ToString() { Live(); return _name; }
    }
}
