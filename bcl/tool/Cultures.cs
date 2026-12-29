// 나라별 수와 날짜의 모양을 mono에서 뽑아 bcl/Cultures.cs를 만든다. 만드는 법은 docs/RUN.md의 ".NET" 부분
using System;
using System.Globalization;
using System.Linq;
using System.Text;

class P {
    static string Q(string s) { var b = new StringBuilder("\""); foreach (char c in s) if (c == '"' || c == '\\') b.Append('\\').Append(c); else if (c < 32 || c > 126 && !char.IsLetter(c) && c != '₩' && c != '€') b.Append("\\u" + ((int)c).ToString("x4")); else b.Append(c); return b + "\""; }
    static void Main() {
        Console.OutputEncoding = new UTF8Encoding(false);
        Console.WriteLine("// bcl/tool/Cultures.cs가 mono 6.8의 표에서 뽑아 만든다. 손으로 고치지 않는다\nnamespace System.Globalization {\n    static class CultureTable {\n        internal static readonly string[] Rows = {");
        foreach (string n in "ko-KR ko ja-JP ja zh-CN zh-TW zh-HK de-DE de de-AT de-CH fr-FR fr fr-CA fr-CH fr-BE es-ES es es-MX it-IT it pt-BR pt pt-PT ru-RU ru pl-PL pl nl-NL nl nl-BE sv-SE sv da-DK da nb-NO fi-FI fi cs-CZ cs sk-SK hu-HU hu tr-TR tr uk-UA uk el-GR el he-IL he vi-VN vi id-ID id ro-RO bg-BG hr-HR en-GB en-CA en-AU en-NZ en-IE en-IN en-ZA".Split(' ')) {
            var c = new CultureInfo(n, false); var a = c.NumberFormat; var d = c.DateTimeFormat; Func<string[], string> J = x => string.Join(";", x);
            bool ko = n.StartsWith("ko");   // 한국어는 윈도우의 것을 안다
            string[] f = { n, c.LCID.ToString(), c.EnglishName, c.NativeName, c.ThreeLetterISOLanguageName, c.ThreeLetterWindowsLanguageName,
                a.NumberDecimalSeparator, a.NumberGroupSeparator, J(a.NumberGroupSizes.Select(x => x.ToString()).ToArray()), a.CurrencyDecimalSeparator, a.CurrencyGroupSeparator, a.CurrencySymbol, a.CurrencyDecimalDigits.ToString(), a.CurrencyPositivePattern.ToString(), a.CurrencyNegativePattern.ToString(), a.PercentPositivePattern.ToString(), a.PercentNegativePattern.ToString(), a.NegativeSign,
                ko ? "yyyy-MM-dd" : d.ShortDatePattern, ko ? "yyyy'년' M'월' d'일' dddd" : d.LongDatePattern, ko ? "tt h:mm" : d.ShortTimePattern, ko ? "tt h:mm:ss" : d.LongTimePattern, ko ? "M'월' d'일'" : d.MonthDayPattern, ko ? "yyyy'년' M'월'" : d.YearMonthPattern, d.DateSeparator, d.TimeSeparator, d.AMDesignator, d.PMDesignator, ((int)d.FirstDayOfWeek).ToString(),
                J(d.DayNames), J(d.AbbreviatedDayNames), J(d.ShortestDayNames), J(d.MonthNames), J(d.AbbreviatedMonthNames), J(d.MonthGenitiveNames), J(d.AbbreviatedMonthGenitiveNames) };
            Console.WriteLine("            " + Q(string.Join("|", f)) + ",");
        }
        Console.WriteLine("        };\n    }\n}");
    }
}
