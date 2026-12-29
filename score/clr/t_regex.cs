// 정규식: 되돌아가기, 그룹, 둘러보기, 바꾸기, 나누기, 잘못된 식의 글
using System;
using System.Linq;
using System.Text.RegularExpressions;

static class P {
    static void Show(string pat, string s, RegexOptions o = 0) {
        try {
            Regex r = new Regex(pat, o);
            Console.WriteLine("/" + pat + "/ " + o);
            int n = 0;
            foreach (Match m in r.Matches(s)) {
                Console.Write("  [" + m.Index + "," + m.Length + "] " + m.Value.Replace("\n", "\\n"));
                foreach (string g in r.GetGroupNames()) if (g != "0") Console.Write(" " + g + "=" + (m.Groups[g].Success ? string.Join("|", m.Groups[g].Captures.Cast<Capture>().Select(c => c.Index + ":" + c.Value)) : "없음"));
                Console.WriteLine();
                if (++n > 20) break;
            }
        } catch (ArgumentException e) { Console.WriteLine(pat + " -> " + e.Message); }
    }
    static void Main() {
        Show("a+b", "aab ab b aaab"); Show("(a|ab)(c|bcd)(d*)", "abcd"); Show("(?<y>\\d{4})-(?<m>\\d\\d)", "2026-12 and 1999-01"); Show("(\\w+)\\s(\\1)", "the the cat cat sat");
        Show("a.*?c", "abcabc ac"); Show("(a*)*", "aab"); Show("(a*)+b", "aaab"); Show("(?:a|b)*?c", "ababc"); Show("^\\w+$", "one\ntwo\nthree", RegexOptions.Multiline); Show("^\\w+$", "one\n");
        Show("(?i)HeLLo\\b", "hello HELLO helloo"); Show("[A-Z]+", "abCDef", RegexOptions.IgnoreCase); Show("[^A-C]+", "abcdABCD", RegexOptions.IgnoreCase); Show("(?<=\\$)\\d+(?!\\d|\\.)", "$100 $25.5 300 $7");
        Show("(?<!a)b", "ab cb b"); Show("(?>a+)ab", "aaab"); Show("(?>a+)b", "aaab"); Show("(?<n>a)(b)(?<k>c)(d)", "abcd"); Show("(?<5>a)(b)", "ab"); Show("(a)?b(?(1)c|d)", "abc bd abd bc"); Show("(?(?=\\d)\\d{2}|[a-z]+)", "12abc3");
        Show("^(?:(?<open>\\()|(?<-open>\\))|[^()])*(?(open)(?!))$", "(a(b)c)"); Show("^(?:(?<open>\\()|(?<-open>\\))|[^()])*(?(open)(?!))$", "(a(b)c"); Show("(?<q>['\"])(?<t>.*?)\\k<q>", "say 'hi' and \"yo's\"");
        Show("\\p{Lu}\\p{Ll}*", "Hello World 가나 Éa"); Show("\\p{IsHangulSyllables}+", "abc 한글 def 가"); Show("[a-z-[aeiou]]+", "hello world"); Show("[\\w-]+@[\\w.]+", "me-x@ex.com, b@c"); Show("\\x41\\u0042\\103\\t", "ABC\t");
        Show("a b # c\n c", "abc", RegexOptions.IgnorePatternWhitespace); Show("a(?#hi)b", "ab"); Show("(a)(b)?", "ab a", RegexOptions.ExplicitCapture); Show("\\d+", "12 345 6", RegexOptions.RightToLeft); Show("(\\w)(\\w*)", "abc de", RegexOptions.RightToLeft);
        Show("", "ab"); Show("x*", "axb"); Show("\\b", "ab cd"); Show("\\Ba", "aa ba"); Show("a{2}", "aaaaa"); Show("a{2,}", "aaaaa"); Show("a{1,2}?", "aaa"); Show("a{,3}", "a{,3}"); Show("(ab){2,3}", "abababab"); Show("(ab|a){2,}?b", "aabab");
        Show("\\Ga", "aaba"); Show("a\\Z", "a\n"); Show("a\\z", "a\n"); Show(".", "a\nb", RegexOptions.Singleline); Show("(?s:.)(?-s:.)", "a\nb\nc"); Show("(?:(a)|b)+", "abab"); Show("((a)|(b))+", "aba"); Show("[]a]+", "a]b"); Show("[^]a]+", "a]bc"); Show("[a\\-z]+", "a-z b"); Show("[\\d\\s]+", "1 2a3");
        Show("\\d+", "١٢ 34", RegexOptions.ECMAScript); Show("(?=(a+))a*b\\1", "baaabac"); Show("(.)\\1{2,}", "aaabbbbcc"); Show("^((?!no).)*$", "yes sir"); Show("^((?!no).)*$", "oh no sir");
        foreach (string bad in new[] { "(", ")", "[a", "a**", "*a", "(?<n", "\\", "(?z)", "a{3,1}", "[z-a]", "\\1", "(?<1a>x)", "\\k<no>", "\\p{Xx}", "\\xg", "(?(1)a|b|c)", "\\c", "\\_", "[a-\\d]", "(?'n>a)", "(?#x" }) Show(bad, "a");
        Console.WriteLine(Regex.Replace("a1b22", "\\d+", "<$&>") + Regex.Replace("John Smith", "(\\w+) (\\w+)", "$2, $1") + Regex.Replace("ab", "(?<x>a)(b)", "${x}${2}$1$$$3$+$_$`$'") + Regex.Replace("aaa", "a", m => (m.Index * 2).ToString()) + new Regex("a").Replace("aaaa", "b", 2));
        Console.WriteLine(Regex.Replace("abc", "", "-") + Regex.Replace("abc def", "\\w+", m => m.Value.ToUpper(), RegexOptions.RightToLeft) + Regex.Replace("a.b", Regex.Escape("."), "\\."));
        Console.WriteLine(string.Join("|", Regex.Split("a1b2c", "\\d")) + " " + string.Join("|", Regex.Split("a1b2c", "(\\d)")) + " " + string.Join("|", Regex.Split("abc", "")) + " " + string.Join("|", new Regex(",").Split("a,b,c,d", 2)) + " " + string.Join("|", Regex.Split("a,b,c", ",", RegexOptions.RightToLeft)));
        Console.WriteLine(Regex.Escape("a.b*c[d]{e}(f)+g?h|i^j$k#l m\\n\t") + " " + Regex.Unescape("a\\.b\\t\\x41\\u0042") + "|");
        Match z = Regex.Match("key=value; k2=v2", "(?<k>\\w+)=(?<v>\\w+)");
        while (z.Success) { Console.WriteLine(z.Result("$2:$1 ${k}") + " " + z.Groups.Count + " " + z.Groups["nope"].Success + " " + z.Groups[7].Success + " " + z.Groups[1].Captures[0]); z = z.NextMatch(); }
        Regex q = new Regex("(a)(?<n>b)(c)"); Console.WriteLine(string.Join(",", q.GetGroupNames()) + " " + string.Join(",", q.GetGroupNumbers()) + " " + q.GroupNumberFromName("n") + q.GroupNumberFromName("zz") + q.GroupNameFromNumber(3) + "|" + q.GroupNameFromNumber(9) + "|" + q);
        Console.WriteLine(new Regex("b").Match("abab", 2).Index + " " + new Regex("^b").Match("abab", 1).Success + " " + new Regex("^b").Match("abab", 1, 2).Success + " " + new Regex("a").IsMatch("ba", 1) + " " + new Regex("a").Matches("banana").Count);
        string big = string.Concat(Enumerable.Repeat("The quick brown fox; ", 500)); Console.WriteLine(Regex.Matches(big, "\\b\\w{5}\\b").Count + " " + Regex.Replace(big, "\\s+", " ").Length + " " + Regex.Match(big, "(?:\\w+\\W+){900}").Length);
        try { Regex.Match(null, "a"); } catch (ArgumentNullException e) { Console.WriteLine(e.Message); }
        try { new Regex("a").Match("a", 5); } catch (ArgumentOutOfRangeException e) { Console.WriteLine(e.Message); }
    }
}
