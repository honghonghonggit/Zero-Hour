// 통신: 자격, 대리 서버, 머리글
using System;
using System.Collections;
using System.Collections.Generic;

namespace System.Net {
    public interface ICredentials { NetworkCredential GetCredential(Uri uri, string authType); }
    public interface ICredentialsByHost { NetworkCredential GetCredential(string host, int port, string authenticationType); }
    public class NetworkCredential : ICredentials, ICredentialsByHost {
        string _u, _p, _d; public NetworkCredential() : this("", "", "") { } public NetworkCredential(string userName, string password) : this(userName, password, "") { } public NetworkCredential(string userName, string password, string domain) { UserName = userName; Password = password; Domain = domain; } public NetworkCredential(string userName, System.Security.SecureString password) : this(userName, "") { SecurePassword = password; }
        public string UserName { get { return _u; } set { _u = value ?? ""; } } public string Password { get { return _p; } set { _p = value ?? ""; } } public string Domain { get { return _d; } set { _d = value ?? ""; } }
        public System.Security.SecureString SecurePassword { get { System.Security.SecureString s = new System.Security.SecureString(); foreach (char c in _p) s.AppendChar(c); return s; } set { if (value == null) { _p = ""; return; } IntPtr p = System.Runtime.InteropServices.Marshal.SecureStringToGlobalAllocUnicode(value); try { _p = System.Runtime.InteropServices.Marshal.PtrToStringUni(p); } finally { System.Runtime.InteropServices.Marshal.ZeroFreeGlobalAllocUnicode(p); } } }
        public NetworkCredential GetCredential(Uri uri, string authType) { return this; } public NetworkCredential GetCredential(string host, int port, string authenticationType) { return this; }
    }
    public class CredentialCache : ICredentials, ICredentialsByHost, IEnumerable {
        class Item { internal Uri U; internal string H, T; internal int P; internal NetworkCredential C; } readonly List<Item> _l = new List<Item>(); static readonly NetworkCredential Mine = new NetworkCredential(); public static ICredentials DefaultCredentials { get { return Mine; } } public static NetworkCredential DefaultNetworkCredentials { get { return Mine; } }
        public void Add(Uri uriPrefix, string authType, NetworkCredential cred) { if (uriPrefix == null) throw new ArgumentNullException("uriPrefix"); if (authType == null) throw new ArgumentNullException("authType"); if (_l.Exists(i => i.U != null && i.U.Equals(uriPrefix) && string.Equals(i.T, authType, StringComparison.OrdinalIgnoreCase))) throw new ArgumentException("An item with the same key has already been added."); _l.Add(new Item { U = uriPrefix, T = authType, C = cred }); }
        public void Add(string host, int port, string authenticationType, NetworkCredential credential) { if (host == null) throw new ArgumentNullException("host"); if (port < 0) throw new ArgumentOutOfRangeException("port"); _l.Add(new Item { H = host, P = port, T = authenticationType, C = credential }); }
        public void Remove(Uri uriPrefix, string authType) { _l.RemoveAll(i => i.U != null && i.U.Equals(uriPrefix) && string.Equals(i.T, authType, StringComparison.OrdinalIgnoreCase)); } public void Remove(string host, int port, string authenticationType) { _l.RemoveAll(i => i.H == host && i.P == port && string.Equals(i.T, authenticationType, StringComparison.OrdinalIgnoreCase)); }
        // 앞부분이 가장 길게 맞는 것을 고른다
        public NetworkCredential GetCredential(Uri uriPrefix, string authType) { if (uriPrefix == null) throw new ArgumentNullException("uriPrefix"); if (authType == null) throw new ArgumentNullException("authType"); Item best = null; foreach (Item i in _l) if (i.U != null && string.Equals(i.T, authType, StringComparison.OrdinalIgnoreCase) && i.U.Scheme == uriPrefix.Scheme && i.U.Host == uriPrefix.Host && i.U.Port == uriPrefix.Port) { string p = i.U.AbsolutePath; p = p.Substring(0, p.LastIndexOf('/') + 1); if (uriPrefix.AbsolutePath.StartsWith(p, StringComparison.OrdinalIgnoreCase) && (best == null || i.U.AbsolutePath.Length > best.U.AbsolutePath.Length)) best = i; } return best == null ? null : best.C; }
        public NetworkCredential GetCredential(string host, int port, string authenticationType) { Item i = _l.Find(x => string.Equals(x.H, host, StringComparison.OrdinalIgnoreCase) && x.P == port && string.Equals(x.T, authenticationType, StringComparison.OrdinalIgnoreCase)); return i == null ? null : i.C; } public IEnumerator GetEnumerator() { return _l.ConvertAll(i => i.C).GetEnumerator(); }
    }
    public interface IWebProxy { Uri GetProxy(Uri destination); bool IsBypassed(Uri host); ICredentials Credentials { get; set; } }
}
namespace System.Net.Cache {
    public class RequestCachePolicy { public RequestCachePolicy() { } public RequestCachePolicy(RequestCacheLevel level) { if (level < RequestCacheLevel.Default || level > RequestCacheLevel.NoCacheNoStore) throw new ArgumentOutOfRangeException("level"); Level = level; } public RequestCacheLevel Level { get; private set; } public override string ToString() { return "Level:" + Level; } }
    public class HttpRequestCachePolicy : RequestCachePolicy { readonly HttpRequestCacheLevel _l; public HttpRequestCachePolicy() { } public HttpRequestCachePolicy(HttpRequestCacheLevel level) { _l = level; } public new HttpRequestCacheLevel Level { get { return _l; } } public TimeSpan MaxAge { get { return TimeSpan.MaxValue; } } public TimeSpan MinFresh { get { return TimeSpan.MinValue; } } public TimeSpan MaxStale { get { return TimeSpan.MinValue; } } public override string ToString() { return "Level:" + _l; } }
}
namespace System.Net {
    [Serializable] public class WebException : InvalidOperationException {
        public WebException() { Status = WebExceptionStatus.UnknownError; } public WebException(string message) : this(message, (Exception)null) { } public WebException(string message, Exception innerException) : base(message, innerException) { Status = WebExceptionStatus.UnknownError; } public WebException(string message, WebExceptionStatus status) : this(message, null, status, null) { } public WebException(string message, Exception innerException, WebExceptionStatus status, WebResponse response) : base(message, innerException) { Status = status; Response = response; } protected WebException(System.Runtime.Serialization.SerializationInfo info, System.Runtime.Serialization.StreamingContext context) : base(info, context) { }
        public WebExceptionStatus Status { get; private set; } public WebResponse Response { get; private set; }
    }
    public interface IWebRequestCreate { WebRequest Create(Uri uri); }
}
