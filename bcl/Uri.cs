// Uri와 주소 글자의 풀기, 싸기. 절대 주소는 만들 때 조각으로 나누고, 상대 주소는 적힌 그대로 들고 있는다.
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Net.Sockets;
using System.Runtime.Serialization;
using System.Text;

namespace System {
    [Serializable] public class Uri : ISerializable {
        public static readonly string UriSchemeFile = "file", UriSchemeFtp = "ftp", UriSchemeGopher = "gopher", UriSchemeHttp = "http", UriSchemeHttps = "https", UriSchemeMailto = "mailto", UriSchemeNews = "news", UriSchemeNntp = "nntp", UriSchemeNetTcp = "net.tcp", UriSchemeNetPipe = "net.pipe", SchemeDelimiter = "://";
        string _raw; bool _abs, _slashes, _dos, _unc; bool _escaped; string _scheme, _user = "", _host = "", _path = "", _query = "", _frag = ""; int _port = -1; UriHostNameType _kind = UriHostNameType.Unknown;
        Uri() { }
        public Uri(string uriString) : this(uriString, UriKind.Absolute) { }
        public Uri(string uriString, bool dontEscape) : this(uriString, UriKind.Absolute) { _escaped = dontEscape; }
        public Uri(string uriString, UriKind uriKind) { if (uriString == null) throw new ArgumentNullException("uriString"); string e = Set(uriString, uriKind); if (e != null) throw new UriFormatException(e); }
        public Uri(Uri baseUri, string relativeUri) { if (baseUri == null) throw new ArgumentNullException("baseUri"); if (!baseUri._abs) throw new ArgumentOutOfRangeException("baseUri"); string e = Join(baseUri, relativeUri ?? ""); if (e != null) throw new UriFormatException(e); }
        public Uri(Uri baseUri, string relativeUri, bool dontEscape) : this(baseUri, relativeUri) { }
        public Uri(Uri baseUri, Uri relativeUri) : this(baseUri, relativeUri == null ? "" : relativeUri._raw) { }
        protected Uri(SerializationInfo serializationInfo, StreamingContext streamingContext) { string s = serializationInfo.GetString("AbsoluteUri"); if (s.Length != 0) Set(s, UriKind.Absolute); else Set(serializationInfo.GetString("RelativeUri"), UriKind.Relative); }
        void ISerializable.GetObjectData(SerializationInfo info, StreamingContext context) { GetObjectData(info, context); }
        protected void GetObjectData(SerializationInfo info, StreamingContext context) { if (_abs) info.AddValue("AbsoluteUri", AbsoluteUri); else { info.AddValue("AbsoluteUri", ""); info.AddValue("RelativeUri", _raw); } }

        static int DefaultPort(string s) { switch (s) { case "http": case "ws": return 80; case "https": case "wss": return 443; case "ftp": return 21; case "gopher": return 70; case "nntp": return 119; case "mailto": return 25; case "ldap": return 389; case "telnet": return 23; case "net.tcp": return 808; default: return -1; } }
        static bool Special(string s) { return s == "http" || s == "https" || s == "ftp" || s == "file" || s == "gopher" || s == "nntp" || s == "ws" || s == "wss" || s == "net.tcp" || s == "net.pipe" || s == "ldap" || s == "telnet"; }
        static bool Alpha(char c) { return c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z'; }
        static bool Num(char c) { return c >= '0' && c <= '9'; }
        public static bool CheckSchemeName(string schemeName) { if (string.IsNullOrEmpty(schemeName) || !Alpha(schemeName[0])) return false; foreach (char c in schemeName) if (!Alpha(c) && !Num(c) && c != '+' && c != '-' && c != '.') return false; return true; }
        const string Bad = "Invalid URI: The format of the URI could not be determined.";
        // 잘못되었으면 까닭을 돌려준다
        string Set(string s, UriKind k) {
            _raw = s;
            if (k < UriKind.RelativeOrAbsolute || k > UriKind.Relative) throw new ArgumentException("The value '" + k + "' passed for the UriKind parameter is invalid.");
            string t = s.Trim(' ', '\t', '\r', '\n'), e;
            if (k == UriKind.Relative) { if (t.Length > 0 && Absolute(t, out e) && e == null) return "A relative URI cannot be created because the 'uriString' parameter represents an absolute URI."; Clear(); return null; }
            if (t.Length == 0) return k == UriKind.Absolute ? "Invalid URI: The URI is empty." : null;
            bool yes = Absolute(t, out e);
            if (yes && e == null) { _abs = true; return null; }
            Clear();
            return k == UriKind.Absolute || yes && e != Bad && t.IndexOf("://", StringComparison.Ordinal) > 0 ? e ?? Bad : null;
        }
        void Clear() { _scheme = null; _user = _host = _path = _query = _frag = ""; _port = -1; _dos = _unc = _slashes = _abs = false; }
        // 절대 주소로 보이면 참. 그래도 틀린 데가 있으면 error에 까닭
        bool Absolute(string s, out string error) {
            error = null;
            if (s.Length >= 2 && Alpha(s[0]) && s[1] == ':' && (s.Length == 2 || s[2] == '\\' || s[2] == '/')) {
                if (s.Length == 2) { error = Bad; return false; }
                _scheme = "file"; _dos = _slashes = true; _kind = UriHostNameType.Basic; Tail(s.Replace('\\', '/'), true); _path = "/" + _path; return true;
            }
            if (s.StartsWith("\\\\", StringComparison.Ordinal) || s.StartsWith("//", StringComparison.Ordinal) && false) {
                _scheme = "file"; _slashes = _unc = true; string u = s.Substring(2).Replace('\\', '/'); int i = u.IndexOf('/'); if (i < 0) i = u.Length; error = Site(u.Substring(0, i)); if (_host == "") error = "Invalid URI: The hostname could not be parsed."; Tail(u.Substring(i), true); if (_path == "") _path = "/"; return true;
            }
            int c = s.IndexOf(':');
            if (c <= 0) { error = Bad; return false; }
            string sch = s.Substring(0, c);
            if (!CheckSchemeName(sch)) { error = sch.IndexOfAny(new char[] { '/', '?', '#', '\\' }) >= 0 ? Bad : "Invalid URI: The URI scheme is not valid."; return false; }
            _scheme = sch.ToLowerInvariant(); string r = s.Substring(c + 1); bool sp = Special(_scheme);
            if (sp && _scheme != "net.pipe" || _scheme == "file") { int q = r.IndexOfAny(new char[] { '?', '#' }); r = (q < 0 ? r : r.Substring(0, q)).Replace('\\', '/') + (q < 0 ? "" : r.Substring(q)); }
            if (_scheme == "file") {
                _slashes = true; _kind = UriHostNameType.Basic; int n = 0; while (n < r.Length && r[n] == '/') n++;
                string p = r.Substring(n);
                if (n != 1 && p.Length >= 2 && Alpha(p[0]) && (p[1] == ':' || p[1] == '|')) { _dos = true; Tail(p[0] + ":" + p.Substring(2), true); _path = "/" + (_path.Length == 2 ? _path + "/" : _path); return true; }
                if (n == 1 && p.Length >= 2 && Alpha(p[0]) && p[1] == ':') { _dos = true; Tail(p, true); _path = "/" + _path; return true; }
                if (n == 2 || n >= 4) { int i = p.IndexOfAny(new char[] { '/', '?', '#' }); if (i < 0) i = p.Length; error = Site(p.Substring(0, i)); _unc = _host != ""; Tail(p.Substring(i), true); if (_path == "") _path = "/"; return true; }
                if (n == 0) { error = Bad; return true; }
                Tail("/" + p, true); return true;
            }
            if (r.StartsWith("//", StringComparison.Ordinal)) {
                _slashes = true; r = r.Substring(2); int i = r.IndexOfAny(new char[] { '/', '?', '#' }); if (i < 0) i = r.Length;
                error = Site(r.Substring(0, i)); if (error == null && _host == "" && sp) error = "Invalid URI: The hostname could not be parsed.";
                Tail(r.Substring(i), sp || _path.StartsWith("/", StringComparison.Ordinal)); if (_path == "" && (sp || _host != "")) _path = "/";
                return true;
            }
            if (sp && _scheme != "mailto") { error = _scheme == "http" || _scheme == "https" || _scheme == "ftp" ? "Invalid URI: The hostname could not be parsed." : Bad; return true; }
            if (_scheme == "mailto") { int a = r.IndexOf('@'); int q = r.IndexOf('?'); string b = q < 0 ? r : r.Substring(0, q); if (a >= 0 && a < b.Length) { _user = b.Substring(0, a); error = Site(b.Substring(a + 1)); } Tail(q < 0 ? "" : r.Substring(q), false); return true; }
            Tail(r, r.StartsWith("/", StringComparison.Ordinal)); return true;
        }
        string Site(string h) {
            int a = h.LastIndexOf('@'); if (a >= 0) { _user = Escape(h.Substring(0, a), true); h = h.Substring(a + 1); }
            int p = h.LastIndexOf(':');
            if (p >= 0 && h.IndexOf(']', p) < 0 && _scheme != "file") {
                string n = h.Substring(p + 1); h = h.Substring(0, p); int v = 0;
                foreach (char c in n) { if (!Num(c)) return "Invalid URI: Invalid port specified."; v = v * 10 + c - '0'; if (v > 65535) return "Invalid URI: Invalid port specified."; }
                _port = n.Length == 0 ? DefaultPort(_scheme) : v;
            } else _port = DefaultPort(_scheme);
            if (h.Length == 0) { _kind = UriHostNameType.Basic; return null; }
            _kind = CheckHostName(h);
            if (_kind == UriHostNameType.Unknown) { if (Special(_scheme)) return "Invalid URI: The hostname could not be parsed."; foreach (char c in h) if (c <= ' ' || c == '%' && false) return "Invalid URI: The hostname could not be parsed."; _kind = UriHostNameType.Basic; }
            _host = h.ToLowerInvariant();
            if (_kind == UriHostNameType.IPv6 && _host[0] != '[') _host = "[" + _host + "]";
            return null;
        }
        void Tail(string s, bool compact) {
            int f = s.IndexOf('#'); if (_dos && _raw.IndexOf("file:", StringComparison.OrdinalIgnoreCase) != 0 && _raw.IndexOf(" file:", StringComparison.OrdinalIgnoreCase) < 0) f = -1;
            if (f >= 0) { _frag = Escape(s.Substring(f), true); s = s.Substring(0, f); }
            int q = f < 0 && _dos && !_raw.TrimStart().StartsWith("file:", StringComparison.OrdinalIgnoreCase) ? -1 : s.IndexOf('?'); if (q >= 0) { _query = Escape(s.Substring(q), true); s = s.Substring(0, q); }
            bool raw = (_dos || _unc) && !_raw.TrimStart().StartsWith("file:", StringComparison.OrdinalIgnoreCase);
            s = Escape(s, !raw);
            if (raw) s = s.Replace("#", "%23").Replace("?", "%3F");
            _path = compact ? Dots(s) : s;
        }
        static string Dots(string s) {
            if (s.IndexOf('.') < 0) return s;
            List<string> v = new List<string>(); string[] p = s.Split('/'); bool dir = false; int keep = p[0].Length == 2 && p[0][1] == ':' ? 1 : p[0] == "" ? 1 : 0;
            for (int i = 0; i < p.Length; i++) { dir = false; if (p[i] == ".") { dir = true; continue; } if (p[i] == "..") { if (v.Count > keep) v.RemoveAt(v.Count - 1); dir = true; continue; } v.Add(p[i]); }
            if (dir) v.Add("");
            return string.Join("/", v.ToArray());
        }
        string Join(Uri b, string r) {
            string t = r.Trim(' ', '\t', '\r', '\n'), e;
            _raw = t;
            int c = t.IndexOf(':');
            if (c > 0 && CheckSchemeName(t.Substring(0, c)) || t.StartsWith("\\\\", StringComparison.Ordinal)) {
                // http:abc 처럼 같은 방식의 이름만 붙은 상대 주소는 이름을 떼고 본다
                if (c > 1 && t.Substring(0, c).Equals(b._scheme, StringComparison.OrdinalIgnoreCase) && Special(b._scheme) && b._scheme != "file" && !(c + 1 < t.Length && (t[c + 1] == '/' || t[c + 1] == '\\') && c + 2 < t.Length && (t[c + 2] == '/' || t[c + 2] == '\\'))) t = t.Substring(c + 1);
                else { bool y = Absolute(t, out e); if (y && e == null) { _abs = true; return null; } if (y) return e; Clear(); }
            }
            _scheme = b._scheme; _slashes = b._slashes; _user = b._user; _host = b._host; _port = b._port; _kind = b._kind; _dos = b._dos; _unc = b._unc; _abs = true;
            if (Special(_scheme) || _dos || _unc) { int q = t.IndexOfAny(new char[] { '?', '#' }); t = (q < 0 ? t : t.Substring(0, q)).Replace('\\', '/') + (q < 0 ? "" : t.Substring(q)); }
            string path = t; int f = path.IndexOf('#'); if (f >= 0) { _frag = Escape(path.Substring(f), true); path = path.Substring(0, f); }
            int k = path.IndexOf('?'); if (k >= 0) { _query = Escape(path.Substring(k), true); path = path.Substring(0, k); }
            if (t.Length == 0) { _path = b._path; _query = b._query; _frag = b._frag; _raw = Text(true); return null; }
            if (path.Length == 0) { _path = b._path; if (k < 0) _query = b._query; _raw = Text(true); return null; }
            if (path.StartsWith("//", StringComparison.Ordinal)) { int i = path.IndexOf('/', 2); if (i < 0) i = path.Length; _user = _host = ""; e = Site(path.Substring(2, i - 2)); if (e != null) return e; if (_scheme == "file") { _unc = _host != ""; _dos = false; } _path = Dots(Escape(path.Substring(i), true)); if (_path == "") _path = "/"; _raw = Text(true); return null; }
            path = Escape(path, true);
            if (path[0] == '/') _path = Dots(_dos && !(path.Length > 2 && path[2] == ':') ? b._path.Substring(0, 3) + path : path);
            else _path = Dots(b._path.Substring(0, b._path.LastIndexOf('/') + 1) + path);
            _raw = Text(true);
            return null;
        }
        // 주소에 그대로 둘 수 없는 글자를 %XX로. keep이면 이미 싸인 것은 두고, 풀어도 되는 것은 풀지 않는다
        static string Escape(string s, bool keep) {
            StringBuilder b = null;
            for (int i = 0; i < s.Length; i++) {
                char c = s[i];
                bool ok = c > ' ' && c < 127 && "\"<>\\^`{|}".IndexOf(c) < 0 && (c != '%' || keep && i + 2 < s.Length && Hexed(s[i + 1]) && Hexed(s[i + 2]));
                // 싸지 않아도 되는 글자를 싸 둔 것은 풀어 한 모양으로 만든다
                int h; if (ok && c == '%' && (Alpha((char)(h = FromHex(s[i + 1]) * 16 + FromHex(s[i + 2]))) || Num((char)h) || h == '-' || h == '_' || h == '.' || h == '~')) { if (b == null) b = new StringBuilder(s, 0, i, s.Length + 16); b.Append((char)h); i += 2; continue; }
                if (ok) { if (b != null) b.Append(c); continue; }
                if (b == null) b = new StringBuilder(s, 0, i, s.Length + 16);
                int n = char.IsHighSurrogate(c) && i + 1 < s.Length && char.IsLowSurrogate(s[i + 1]) ? 2 : 1;
                Hex(b, Encoding.UTF8.GetBytes(s.Substring(i, n))); i += n - 1;
            }
            return b == null ? s : b.ToString();
        }
        static void Hex(StringBuilder b, byte[] v) { foreach (byte x in v) b.Append('%').Append("0123456789ABCDEF"[x >> 4]).Append("0123456789ABCDEF"[x & 15]); }
        static bool Hexed(char c) { return Num(c) || c >= 'a' && c <= 'f' || c >= 'A' && c <= 'F'; }
        string Auth(bool port) { return (_user != "" ? _user + "@" : "") + _host + (port && _port != -1 && _port != DefaultPort(_scheme) ? ":" + _port : ""); }
        string Text(bool esc) { string s = _scheme + ":" + (_scheme == "mailto" ? "" : _slashes ? "//" : "") + Auth(true) + _path + _query + _frag; return s; }
        void Need() { if (!_abs) throw new InvalidOperationException("This operation is not supported for a relative URI."); }
        public string OriginalString { get { return _raw; } }
        public bool IsAbsoluteUri { get { return _abs; } }
        public bool UserEscaped { get { return _escaped; } }
        public string AbsoluteUri { get { Need(); return Text(true); } }
        public string Scheme { get { Need(); return _scheme; } }
        public string UserInfo { get { Need(); return _user; } }
        public string Host { get { Need(); return _host; } }
        public string DnsSafeHost { get { Need(); return _kind == UriHostNameType.IPv6 ? _host.Trim('[', ']') : _host; } }
        public string IdnHost { get { return DnsSafeHost; } }
        public int Port { get { Need(); return _port; } }
        public bool IsDefaultPort { get { Need(); return _port == DefaultPort(_scheme); } }
        public string Authority { get { Need(); return _host + (_port != -1 && _port != DefaultPort(_scheme) ? ":" + _port : ""); } }
        public string AbsolutePath { get { Need(); return _dos ? _path.Substring(1) : _path; } }
        public string PathAndQuery { get { Need(); return AbsolutePath + _query; } }
        public string Query { get { Need(); return _query; } }
        public string Fragment { get { Need(); return _frag; } }
        public bool IsFile { get { Need(); return _scheme == "file"; } }
        public bool IsUnc { get { Need(); return _unc; } }
        public bool IsLoopback { get { Need(); return _host == "" && _scheme == "file" || _host == "localhost" || _host == "loopback" || _host == "127.0.0.1" || _host == "[::1]"; } }
        public UriHostNameType HostNameType { get { Need(); return _kind; } }
        public string LocalPath { get { Need(); if (_scheme != "file") return UnescapeDataString(_path); string p = UnescapeDataString(_dos ? _path.Substring(1) : _path); return _unc ? "\\\\" + _host + p.Replace('/', '\\') : _dos ? p.Replace('/', '\\') : p; } }
        public string[] Segments { get { Need(); string p = _path; List<string> v = new List<string>(); int i = 0; while (i < p.Length) { int j = p.IndexOf('/', i); if (j < 0) j = p.Length - 1; v.Add(p.Substring(i, j - i + 1)); i = j + 1; } return v.ToArray(); } }
        public override string ToString() { return _abs ? Loose(Text(true)) : _raw; }
        // 사람에게 보일 글. 풀면 뜻이 달라지는 글자(%, /, ?, # 따위)는 싸인 채로 둔다
        static string Loose(string s) { return Unwrap(s, true); }
        static string Unwrap(string s, bool shy) {
            int at = s.IndexOf('%'); if (at < 0) return s;
            StringBuilder b = new StringBuilder(s, 0, at, s.Length); byte[] v = null;
            while (at < s.Length) {
                if (s[at] != '%' || at + 2 >= s.Length || !Hexed(s[at + 1]) || !Hexed(s[at + 2])) { b.Append(s[at++]); continue; }
                int from = at, n = 0; if (v == null) v = new byte[s.Length / 3 + 1];
                while (at + 2 < s.Length && s[at] == '%' && Hexed(s[at + 1]) && Hexed(s[at + 2])) { v[n++] = Convert.ToByte(s.Substring(at + 1, 2), 16); at += 3; }
                for (int i = 0; i < n;) {
                    int c = v[i];
                    if (c < 128) { if (shy && (c < 32 || c == 127 || "%/?#\\@:".IndexOf((char)c) >= 0)) b.Append(s, from + i * 3, 3); else b.Append((char)c); i++; continue; }
                    int k = c >= 0xf0 && c < 0xf5 ? 4 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xc2 && c < 0xe0 ? 2 : 0; bool ok = k > 0 && i + k <= n; for (int j = 1; ok && j < k; j++) ok = (v[i + j] & 0xc0) == 0x80;
                    if (ok) { b.Append(Encoding.UTF8.GetString(v, i, k)); i += k; } else { b.Append(s, from + i * 3, 3); i++; }
                }
            }
            return b.ToString();
        }
        public static string UnescapeDataString(string stringToUnescape) { if (stringToUnescape == null) throw new ArgumentNullException("stringToUnescape"); return Unwrap(stringToUnescape, false); }
        static string Wrap(string s, string safe, string name) {
            if (s == null) throw new ArgumentNullException(name);
            if (s.Length > 65519) throw new UriFormatException("Invalid URI: The Uri string is too long.");
            StringBuilder b = new StringBuilder(s.Length + 16);
            for (int i = 0; i < s.Length; i++) {
                char c = s[i];
                if (Alpha(c) || Num(c) || safe.IndexOf(c) >= 0) { b.Append(c); continue; }
                if (c == '%' && safe.Length > 10 && i + 2 < s.Length && Hexed(s[i + 1]) && Hexed(s[i + 2])) { b.Append(c); continue; }
                int n = 1; if (char.IsHighSurrogate(c)) { if (i + 1 < s.Length && char.IsLowSurrogate(s[i + 1])) n = 2; else throw new UriFormatException("Invalid URI: There is an invalid sequence in the string."); }
                Hex(b, Encoding.UTF8.GetBytes(s.Substring(i, n))); i += n - 1;
            }
            return b.ToString();
        }
        public static string EscapeDataString(string stringToEscape) { return Wrap(stringToEscape, "-_.~", "stringToEscape"); }
        public static string EscapeUriString(string stringToEscape) { return Wrap(stringToEscape, "-_.~!*'();/?:@&=+$,#[]", "stringToEscape"); }
        protected static string EscapeString(string str) { return str == null ? "" : EscapeUriString(str); }
        public static bool IsHexDigit(char character) { return Hexed(character); }
        public static int FromHex(char digit) { if (!Hexed(digit)) throw new ArgumentException("digit"); return digit <= '9' ? digit - '0' : (digit | 32) - 'a' + 10; }
        public static string HexEscape(char character) { if (character > 255) throw new ArgumentOutOfRangeException("character"); return "%" + ((int)character).ToString("X2"); }
        public static bool IsHexEncoding(string pattern, int index) { return pattern.Length - index >= 3 && pattern[index] == '%' && Hexed(pattern[index + 1]) && Hexed(pattern[index + 2]); }
        public static char HexUnescape(string pattern, ref int index) { if (index < 0 || index >= pattern.Length) throw new ArgumentOutOfRangeException("index"); if (IsHexEncoding(pattern, index)) { index += 3; return (char)(FromHex(pattern[index - 2]) * 16 + FromHex(pattern[index - 1])); } return pattern[index++]; }
        public static UriHostNameType CheckHostName(string name) {
            if (string.IsNullOrEmpty(name) || name.Length > 32767) return UriHostNameType.Unknown;
            if (name.IndexOf(':') >= 0) { string t = name[0] == '[' && name[name.Length - 1] == ']' ? name.Substring(1, name.Length - 2) : name; int g = 0; foreach (string p in t.Split('%')[0].Split(':')) { g++; if (p.IndexOf('.') >= 0) continue; if (p.Length > 4) return UriHostNameType.Unknown; foreach (char c in p) if (!Hexed(c)) return UriHostNameType.Unknown; } return g > 8 && t.IndexOf("::", StringComparison.Ordinal) < 0 || g < 3 ? UriHostNameType.Unknown : UriHostNameType.IPv6; }
            string[] q = name.Split('.'); bool four = q.Length == 4; if (four) foreach (string p in q) { int v; if (p.Length == 0 || p.Length > 3 || !int.TryParse(p, NumberStyles.None, null, out v) || v > 255) four = false; } if (four) return UriHostNameType.IPv4;
            if (name[name.Length - 1] == '.') name = name.Substring(0, name.Length - 1);
            foreach (string p in name.Split('.')) { if (p.Length == 0 || p.Length > 63 || p[0] == '-' ) return UriHostNameType.Unknown; foreach (char c in p) if (!char.IsLetterOrDigit(c) && c != '-' && c != '_') return UriHostNameType.Unknown; }
            return UriHostNameType.Dns;
        }
        public static bool TryCreate(string uriString, UriKind uriKind, out Uri result) { result = null; if (uriString == null) return false; Uri u = new Uri(); if (u.Set(uriString, uriKind) != null) return false; result = u; return true; }
        public static bool TryCreate(Uri baseUri, string relativeUri, out Uri result) { result = null; if (baseUri == null || !baseUri._abs || relativeUri == null) return false; Uri u = new Uri(); if (u.Join(baseUri, relativeUri) != null) return false; result = u; return true; }
        public static bool TryCreate(Uri baseUri, Uri relativeUri, out Uri result) { result = null; return relativeUri != null && TryCreate(baseUri, relativeUri._raw, out result); }
        public static bool IsWellFormedUriString(string uriString, UriKind uriKind) { Uri u; return TryCreate(uriString, uriKind, out u) && u.IsWellFormedOriginalString(); }
        public bool IsWellFormedOriginalString() { if (_raw.IndexOf('\\') >= 0 || _raw != _raw.Trim()) return false; foreach (char c in _raw) if (c <= ' ' || c == 127 || "\"<>^`{|}".IndexOf(c) >= 0) return false; return Escape(_raw, true).Length >= _raw.Length && !(_raw.IndexOf('%') >= 0 && Escape(_raw, true) != _raw && _raw.IndexOf("%", StringComparison.Ordinal) >= 0 && Escape(_raw.Replace("%", ""), true) == _raw.Replace("%", "")) && (!_abs || !_dos || _raw.StartsWith("file:", StringComparison.OrdinalIgnoreCase)); }
        public string GetLeftPart(UriPartial part) {
            Need(); string s = _scheme + (_scheme == "mailto" ? ":" : _slashes ? "://" : ":");
            switch (part) { case UriPartial.Scheme: return s; case UriPartial.Authority: return _scheme == "mailto" || !_slashes ? "" : s + Auth(true); case UriPartial.Path: return s + Auth(true) + _path; case UriPartial.Query: return s + Auth(true) + _path + _query; }
            throw new ArgumentException("part");
        }
        public string GetComponents(UriComponents components, UriFormat format) {
            if (components == UriComponents.SerializationInfoString) return _abs ? AbsoluteUri : _raw;
            Need(); StringBuilder b = new StringBuilder(); bool d = (components & UriComponents.KeepDelimiter) != 0; UriComponents c = components & ~UriComponents.KeepDelimiter;
            bool more = (c & (c - 1)) != 0;
            if ((c & UriComponents.Scheme) != 0) { b.Append(_scheme); if (more || d) b.Append(_slashes && _scheme != "mailto" ? "://" : ":"); }
            if ((c & UriComponents.UserInfo) != 0 && _user != "") { b.Append(_user); if (more || d) b.Append('@'); }
            if ((c & (UriComponents.Host)) != 0) b.Append(_host); if ((c & UriComponents.NormalizedHost) != 0) b.Append(_host);
            if ((c & UriComponents.StrongPort) != 0) { if (_port != -1) b.Append(more || d ? ":" : "").Append(_port); } else if ((c & UriComponents.Port) != 0 && _port != -1 && _port != DefaultPort(_scheme)) b.Append(more || d ? ":" : "").Append(_port);
            if ((c & UriComponents.Path) != 0) { string p = _path; if (!d && (c == UriComponents.Path || c == (UriComponents.Path | UriComponents.Query) && false) && p.StartsWith("/", StringComparison.Ordinal)) p = p.Substring(1); b.Append(p); }
            if ((c & UriComponents.Query) != 0 && _query != "") b.Append(more || d ? _query : _query.Substring(1));
            if ((c & UriComponents.Fragment) != 0 && _frag != "") b.Append(more || d ? _frag : _frag.Substring(1));
            string s = b.ToString();
            return format == UriFormat.Unescaped ? UnescapeDataString(s) : format == UriFormat.SafeUnescaped ? Loose(s) : s;
        }
        public Uri MakeRelativeUri(Uri uri) {
            Need(); if (uri == null) throw new ArgumentNullException("uri");
            if (!uri._abs) throw new InvalidOperationException("This operation is not supported for a relative URI.");
            if (_scheme != uri._scheme || _host != uri._host || _port != uri._port || _dos && char.ToLowerInvariant(_path[1]) != char.ToLowerInvariant(uri._path[1])) return uri;
            string a = _path, b = uri._path; int i = 0, slash = -1; bool cs = !(_dos || _unc);
            for (; i < a.Length && i < b.Length && (a[i] == b[i] || !cs && char.ToLowerInvariant(a[i]) == char.ToLowerInvariant(b[i])); i++) if (a[i] == '/') slash = i;
            string r;
            if (i == a.Length && i == b.Length) r = ""; else { StringBuilder s = new StringBuilder(); for (int j = slash + 1; j < a.Length; j++) if (a[j] == '/') s.Append("../"); string rest = b.Substring(slash + 1); if (s.Length == 0 && rest == "") s.Append("./"); r = s.Append(rest).ToString(); int k = r.IndexOf(':'), l = r.IndexOf('/'); if (k >= 0 && (l < 0 || k < l)) r = "./" + r; }
            Uri u = new Uri(); u.Set(r + uri._query + uri._frag, UriKind.Relative); return u;
        }
        public string MakeRelative(Uri toUri) { return MakeRelativeUri(toUri).ToString(); }
        public bool IsBaseOf(Uri uri) { Need(); if (uri == null) throw new ArgumentNullException("uri"); if (!uri._abs) uri = new Uri(this, uri); return _scheme == uri._scheme && _host == uri._host && _port == uri._port && uri._path.StartsWith(_path.Substring(0, _path.LastIndexOf('/') + 1), _dos || _unc ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal); }
        public override bool Equals(object comparand) {
            Uri u = comparand as Uri; if (u == null) { string s = comparand as string; if (s == null || !TryCreate(s, UriKind.RelativeOrAbsolute, out u)) return false; }
            if (_abs != u._abs) return false; if (!_abs) return _raw == u._raw;
            return _scheme == u._scheme && _host == u._host && _port == u._port && string.Equals(_path, u._path, _dos || _unc ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal) && _query == u._query;
        }
        public override int GetHashCode() { return !_abs ? _raw.GetHashCode() : (_scheme + _host + _port + (_dos || _unc ? _path.ToLowerInvariant() : _path) + _query).GetHashCode(); }
        public static bool operator ==(Uri uri1, Uri uri2) { return (object)uri1 == uri2 || (object)uri1 != null && (object)uri2 != null && uri1.Equals(uri2); }
        public static bool operator !=(Uri uri1, Uri uri2) { return !(uri1 == uri2); }
        public static int Compare(Uri uri1, Uri uri2, UriComponents partsToCompare, UriFormat compareFormat, StringComparison comparisonType) { if ((object)uri1 == null) return (object)uri2 == null ? 0 : -1; if ((object)uri2 == null) return 1; if (!uri1._abs || !uri2._abs) return uri1._abs ? 1 : uri2._abs ? -1 : string.Compare(uri1._raw, uri2._raw, comparisonType); return string.Compare(uri1.GetComponents(partsToCompare, compareFormat), uri2.GetComponents(partsToCompare, compareFormat), comparisonType); }
    }
    public class UriBuilder {
        string _s = "http", _h = "localhost", _u = "", _w = "", _p = "/", _q = "", _f = ""; int _port = -1;
        public UriBuilder() { }
        public UriBuilder(string uri) { Uri u; if (Uri.TryCreate(uri, UriKind.Absolute, out u)) Take(u); else Take(new Uri("http://" + uri)); }
        public UriBuilder(Uri uri) { if (uri == null) throw new ArgumentNullException("uri"); Take(uri.IsAbsoluteUri ? uri : new Uri("http://" + uri.OriginalString)); }
        public UriBuilder(string schemeName, string hostName) { Scheme = schemeName; Host = hostName; }
        public UriBuilder(string scheme, string host, int portNumber) : this(scheme, host) { Port = portNumber; }
        public UriBuilder(string scheme, string host, int port, string pathValue) : this(scheme, host, port) { Path = pathValue; }
        public UriBuilder(string scheme, string host, int port, string path, string extraValue) : this(scheme, host, port, path) { if (!string.IsNullOrEmpty(extraValue)) { if (extraValue[0] == '#') Fragment = extraValue.Substring(1); else if (extraValue[0] == '?') { int i = extraValue.IndexOf('#'); Query = extraValue.Substring(1, (i < 0 ? extraValue.Length : i) - 1); if (i >= 0) Fragment = extraValue.Substring(i + 1); } else throw new ArgumentException("Extra portion of URI not valid.", "extraValue"); } }
        void Take(Uri u) { _s = u.Scheme; _h = u.Host; _port = u.Port; _p = u.AbsolutePath; _q = u.Query; _f = u.Fragment; string w = u.UserInfo; int i = w.IndexOf(':'); _u = i < 0 ? w : w.Substring(0, i); _w = i < 0 ? "" : w.Substring(i + 1); }
        public string Scheme { get { return _s; } set { value = value ?? ""; int i = value.IndexOf(':'); if (i >= 0) value = value.Substring(0, i); if (value.Length > 0 && !Uri.CheckSchemeName(value)) throw new ArgumentException("Invalid URI: The URI scheme is not valid.", "value"); _s = value.ToLowerInvariant(); } }
        public string Host { get { return _h; } set { _h = value ?? ""; if (_h.IndexOf(':') >= 0 && _h[0] != '[') _h = "[" + _h + "]"; } }
        public int Port { get { return _port; } set { if (value < -1 || value > 65535) throw new ArgumentOutOfRangeException("value"); _port = value; } }
        public string Path { get { return _p; } set { value = string.IsNullOrEmpty(value) ? "/" : value.Replace('\\', '/'); _p = Uri.EscapeUriString(value).Replace("#", "%23").Replace("?", "%3F"); if (_h.Length > 0 && _p[0] != '/' && false) _p = "/" + _p; } }
        public string Query { get { return _q; } set { _q = string.IsNullOrEmpty(value) ? "" : "?" + value; } }
        public string Fragment { get { return _f; } set { _f = string.IsNullOrEmpty(value) ? "" : "#" + value; } }
        public string UserName { get { return _u; } set { _u = value ?? ""; } }
        public string Password { get { return _w; } set { _w = value ?? ""; } }
        public Uri Uri { get { return new Uri(ToString()); } }
        public override string ToString() {
            if (_u.Length == 0 && _w.Length != 0) throw new UriFormatException("Invalid URI: The username:password construct is badly formed.");
            string d = _s.Length == 0 ? "" : _s == "mailto" || _s == "news" ? _s + ":" : _s + "://";
            return d + _u + (_w.Length > 0 ? ":" + _w : "") + (_u.Length > 0 ? "@" : "") + _h + (_port != -1 && _h.Length > 0 ? ":" + _port : "") + (_h.Length > 0 && _p.Length > 0 && _p[0] != '/' ? "/" : "") + _p + _q + _f;
        }
        public override bool Equals(object rparam) { return rparam != null && Uri.Equals(rparam.ToString()); }
        public override int GetHashCode() { return Uri.GetHashCode(); }
    }
    public class UriParser { }
}

namespace System.Net {
    public static class WebUtility {
        // 이름 있는 HTML 글자. 이름과 번호를 번갈아 적었다
        const string Table = "quot 34 amp 38 apos 39 lt 60 gt 62 nbsp 160 iexcl 161 cent 162 pound 163 curren 164 yen 165 brvbar 166 sect 167 uml 168 copy 169 ordf 170 laquo 171 not 172 shy 173 reg 174 macr 175 deg 176 plusmn 177 sup2 178 sup3 179 acute 180 micro 181 para 182 middot 183 cedil 184 sup1 185 ordm 186 raquo 187 frac14 188 frac12 189 frac34 190 iquest 191 Agrave 192 Aacute 193 Acirc 194 Atilde 195 Auml 196 Aring 197 AElig 198 Ccedil 199 Egrave 200 Eacute 201 Ecirc 202 Euml 203 Igrave 204 Iacute 205 Icirc 206 Iuml 207 ETH 208 Ntilde 209 Ograve 210 Oacute 211 Ocirc 212 Otilde 213 Ouml 214 times 215 Oslash 216 Ugrave 217 Uacute 218 Ucirc 219 Uuml 220 Yacute 221 THORN 222 szlig 223 agrave 224 aacute 225 acirc 226 atilde 227 auml 228 aring 229 aelig 230 ccedil 231 egrave 232 eacute 233 ecirc 234 euml 235 igrave 236 iacute 237 icirc 238 iuml 239 eth 240 ntilde 241 ograve 242 oacute 243 ocirc 244 otilde 245 ouml 246 divide 247 oslash 248 ugrave 249 uacute 250 ucirc 251 uuml 252 yacute 253 thorn 254 yuml 255 OElig 338 oelig 339 Scaron 352 scaron 353 Yuml 376 fnof 402 circ 710 tilde 732 Alpha 913 Beta 914 Gamma 915 Delta 916 Epsilon 917 Zeta 918 Eta 919 Theta 920 Iota 921 Kappa 922 Lambda 923 Mu 924 Nu 925 Xi 926 Omicron 927 Pi 928 Rho 929 Sigma 931 Tau 932 Upsilon 933 Phi 934 Chi 935 Psi 936 Omega 937 alpha 945 beta 946 gamma 947 delta 948 epsilon 949 zeta 950 eta 951 theta 952 iota 953 kappa 954 lambda 955 mu 956 nu 957 xi 958 omicron 959 pi 960 rho 961 sigmaf 962 sigma 963 tau 964 upsilon 965 phi 966 chi 967 psi 968 omega 969 thetasym 977 upsih 978 piv 982 ensp 8194 emsp 8195 thinsp 8201 zwnj 8204 zwj 8205 lrm 8206 rlm 8207 ndash 8211 mdash 8212 lsquo 8216 rsquo 8217 sbquo 8218 ldquo 8220 rdquo 8221 bdquo 8222 dagger 8224 Dagger 8225 bull 8226 hellip 8230 permil 8240 prime 8242 Prime 8243 lsaquo 8249 rsaquo 8250 oline 8254 frasl 8260 euro 8364 image 8465 weierp 8472 real 8476 trade 8482 alefsym 8501 larr 8592 uarr 8593 rarr 8594 darr 8595 harr 8596 crarr 8629 lArr 8656 uArr 8657 rArr 8658 dArr 8659 hArr 8660 forall 8704 part 8706 exist 8707 empty 8709 nabla 8711 isin 8712 notin 8713 ni 8715 prod 8719 sum 8721 minus 8722 lowast 8727 radic 8730 prop 8733 infin 8734 ang 8736 and 8743 or 8744 cap 8745 cup 8746 int 8747 there4 8756 sim 8764 cong 8773 asymp 8776 ne 8800 equiv 8801 le 8804 ge 8805 sub 8834 sup 8835 nsub 8836 sube 8838 supe 8839 oplus 8853 otimes 8855 perp 8869 sdot 8901 lceil 8968 rceil 8969 lfloor 8970 rfloor 8971 lang 9001 rang 9002 loz 9674 spades 9824 clubs 9827 hearts 9829 diams 9830";
        static Dictionary<string, char> _names;
        static Dictionary<string, char> Names { get { if (_names == null) { Dictionary<string, char> d = new Dictionary<string, char>(); string[] v = Table.Split(' '); for (int i = 0; i < v.Length; i += 2) d[v[i]] = (char)int.Parse(v[i + 1]); _names = d; } return _names; } }
        public static string HtmlEncode(string value) { if (string.IsNullOrEmpty(value)) return value; StringWriter w = new StringWriter(); HtmlEncode(value, w); return w.ToString(); }
        public static void HtmlEncode(string value, TextWriter output) {
            if (value == null) return;
            for (int i = 0; i < value.Length; i++) {
                char c = value[i];
                switch (c) {
                    case '<': output.Write("&lt;"); break; case '>': output.Write("&gt;"); break; case '&': output.Write("&amp;"); break; case '"': output.Write("&quot;"); break; case '\'': output.Write("&#39;"); break;
                    default:
                        if (c >= 160 && c < 256) output.Write("&#" + (int)c + ";");
                        else if (char.IsHighSurrogate(c) && i + 1 < value.Length && char.IsLowSurrogate(value[i + 1])) output.Write("&#" + char.ConvertToUtf32(c, value[++i]) + ";");
                        else output.Write(c); break;
                }
            }
        }
        public static string HtmlDecode(string value) { if (string.IsNullOrEmpty(value) || value.IndexOf('&') < 0) return value; StringWriter w = new StringWriter(); HtmlDecode(value, w); return w.ToString(); }
        public static void HtmlDecode(string value, TextWriter output) {
            if (value == null) return;
            for (int i = 0; i < value.Length; i++) {
                if (value[i] != '&') { output.Write(value[i]); continue; }
                int e = value.IndexOfAny(new char[] { ';', '&' }, i + 1);
                if (e > 0 && value[e] == ';') {
                    string n = value.Substring(i + 1, e - i - 1);
                    if (n.Length > 1 && n[0] == '#') { uint v; bool ok = n[1] == 'x' || n[1] == 'X' ? uint.TryParse(n.Substring(2), NumberStyles.AllowHexSpecifier, NumberFormatInfo.InvariantInfo, out v) : uint.TryParse(n.Substring(1), NumberStyles.Integer, NumberFormatInfo.InvariantInfo, out v); if (ok && v != 0 && (v < 0xd800 || v > 0xdfff && v <= 0x10ffff)) { output.Write(v < 65536 ? ((char)v).ToString() : char.ConvertFromUtf32((int)v)); i = e; continue; } }
                    else { char c; if (Names.TryGetValue(n, out c)) { output.Write(c); i = e; continue; } }
                }
                output.Write('&');
            }
        }
        public static byte[] UrlEncodeToBytes(byte[] value, int offset, int count) { if (value == null) return null; return Encoding.ASCII.GetBytes(Enc(value, offset, count)); }
        static string Enc(byte[] v, int at, int n) { StringBuilder b = new StringBuilder(); for (int i = at; i < at + n; i++) { char c = (char)v[i]; if (c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z' || c >= '0' && c <= '9' || "-_.!*()".IndexOf(c) >= 0) b.Append(c); else if (c == ' ') b.Append('+'); else b.Append('%').Append(((int)c).ToString("X2")); } return b.ToString(); }
        public static string UrlEncode(string value) { if (value == null) return null; byte[] b = Encoding.UTF8.GetBytes(value); return Enc(b, 0, b.Length); }
        public static byte[] UrlDecodeToBytes(byte[] encodedValue, int offset, int count) { if (encodedValue == null) return null; List<byte> r = new List<byte>(); for (int i = offset; i < offset + count; i++) { byte c = encodedValue[i]; if (c == '+') r.Add(32); else if (c == '%' && i + 2 < offset + count && Uri.IsHexDigit((char)encodedValue[i + 1]) && Uri.IsHexDigit((char)encodedValue[i + 2])) { r.Add((byte)(Uri.FromHex((char)encodedValue[i + 1]) * 16 + Uri.FromHex((char)encodedValue[i + 2]))); i += 2; } else r.Add(c); } return r.ToArray(); }
        public static string UrlDecode(string encodedValue) { if (encodedValue == null) return null; byte[] b = Encoding.UTF8.GetBytes(encodedValue); return Encoding.UTF8.GetString(UrlDecodeToBytes(b, 0, b.Length)); }
    }
}
