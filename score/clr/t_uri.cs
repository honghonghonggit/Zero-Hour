// 주소: 나누기, 합치기, 싸고 풀기, HTML 글자
using System;
using System.Net;
static class P {
    static void Show(string s) {
        Uri u; if (!Uri.TryCreate(s, UriKind.RelativeOrAbsolute, out u)) { Console.WriteLine(s + " -> 못 만듦"); return; }
        if (!u.IsAbsoluteUri) { Console.WriteLine(s + " -> 상대 " + u); return; }
        Console.WriteLine(s + " -> " + u.AbsoluteUri + " | " + u + " | " + u.Scheme + "|" + u.UserInfo + "|" + u.Host + "|" + u.Port + "|" + u.Authority + "|" + u.AbsolutePath + "|" + u.Query + "|" + u.Fragment + "|" + u.LocalPath + "|" + string.Join(",", u.Segments) + "|" + u.IsFile + u.IsUnc + u.IsDefaultPort + u.HostNameType + "|" + u.PathAndQuery);
    }
    static void Join(string b, string r) { try { Console.WriteLine(b + " + " + r + " = " + new Uri(new Uri(b), r).AbsoluteUri); } catch (UriFormatException e) { Console.WriteLine(b + " + " + r + " ! " + e.Message); } }
    static void Main() {
        foreach (string s in new[] { "http://Example.COM", "https://user:pw@ex.example:8443/a/b/../c?x=1&y=2#top", "ftp://ftp.example/file.txt", "http://ex.example/a b/한글?q=가 나", "http://ex.example/%41%20%2F%3f", "mailto:me@ex.example?subject=hi", "file:///C:/Dir/a%20b.txt", "urn:isbn:123", "http://127.0.0.1:80/", "http://[::1]:8080/x", "http://ex.example:99999/", "http://", "a/b/c", "../x", "", "http:/abc", "data:text/plain,hi there", "custom://thing/path?q", "HTTP://A.B/./c/../../d/", "http://ex.example?q=1", "javascript:alert(1)" }) Show(s);
        Join("http://a.example/b/c/d?q", "g"); Join("http://a.example/b/c/d?q", "./g/"); Join("http://a.example/b/c/d?q", "/g"); Join("http://a.example/b/c/d?q", "//h.example/x"); Join("http://a.example/b/c/d?q", "?y"); Join("http://a.example/b/c/d?q", "#s"); Join("http://a.example/b/c/d?q", "../../../g"); Join("http://a.example/b/c/d?q", "ftp://z.example/1"); Join("http://a.example/b/c/d?q", ""); Join("http://a.example/b/c/", "..");
        Console.WriteLine(new Uri("http://a.example/b/c/d").MakeRelativeUri(new Uri("http://a.example/b/x/y")) + " " + new Uri("http://a.example/b/c").MakeRelativeUri(new Uri("http://a.example/b/c/d/e")) + " " + new Uri("http://a.example/b/").MakeRelativeUri(new Uri("http://q.example/b/")) + " " + new Uri("http://a.example/a/").IsBaseOf(new Uri("http://a.example/a/b/c")));
        Console.WriteLine(Uri.EscapeDataString("a b&c=d/e?f+g~한'()*!") + " " + Uri.EscapeUriString("http://a.example/a b?x=한&y=[1]#z") + " " + Uri.UnescapeDataString("%41%20%ED%95%9C+%zz%2F"));
        Console.WriteLine(new Uri("http://a.example/x?y#z").GetLeftPart(UriPartial.Authority) + " " + new Uri("http://a.example/x?y#z").GetLeftPart(UriPartial.Path) + " " + new Uri("http://a.example/x?y#z").GetLeftPart(UriPartial.Query) + " " + (new Uri("http://A.example/x") == new Uri("http://a.example:80/x")) + " " + new Uri("http://a.example/X").Equals(new Uri("http://a.example/x")));
        foreach (string s in new[] { "", "abc", "http://a:b:c/", "1http://x", "http://a.example:x/" }) try { new Uri(s); Console.WriteLine("?"); } catch (UriFormatException e) { Console.WriteLine(e.Message); }
        try { string x = new Uri("a/b", UriKind.Relative).AbsoluteUri; } catch (InvalidOperationException e) { Console.WriteLine(e.Message); }
        UriBuilder b = new UriBuilder("http", "h.example", 8080, "/p q"); b.Query = "a=1"; b.Fragment = "f"; b.UserName = "u"; b.Password = "p"; Console.WriteLine(b + " " + b.Uri + " " + new UriBuilder("ex.example/x").Uri + " " + new UriBuilder().Uri);
        Console.WriteLine(Uri.CheckHostName("a.example") + " " + Uri.CheckHostName("1.2.3.4") + " " + Uri.CheckHostName("a b") + " " + Uri.CheckSchemeName("ht-tp") + Uri.CheckSchemeName("1a") + " " + Uri.IsWellFormedUriString("http://a.example/a b", UriKind.Absolute) + Uri.IsWellFormedUriString("http://a.example/a%20b", UriKind.Absolute));
        Console.WriteLine(WebUtility.HtmlEncode("<a href=\"x\">'&' é 😀</a>") + " " + WebUtility.HtmlDecode("&lt;b&gt; &amp;amp; &copy;&#65;&#x42;&nope; &hellip; & x&") + " " + WebUtility.UrlEncode("a b&c/한*(x)") + " " + WebUtility.UrlDecode("a+b%26%ED%95%9C%zz"));
    }
}
