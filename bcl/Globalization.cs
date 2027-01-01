// 나라별 모양. 가짜 PC는 en-US라 en-US와 언어 중립 두 가지만 다르고, 다른 이름을 달라면 이름만 다른 en-US를 준다.
using System.Collections;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

namespace System.Globalization {
    [Flags] public enum NumberStyles { None = 0, AllowLeadingWhite = 1, AllowTrailingWhite = 2, AllowLeadingSign = 4, AllowTrailingSign = 8, AllowParentheses = 16, AllowDecimalPoint = 32, AllowThousands = 64, AllowExponent = 128, AllowCurrencySymbol = 256, AllowHexSpecifier = 512, Integer = 7, HexNumber = 515, Number = 111, Float = 167, Currency = 383, Any = 511 }
    [Flags] public enum DateTimeStyles { None = 0, AllowLeadingWhite = 1, AllowTrailingWhite = 2, AllowInnerWhite = 4, AllowWhiteSpaces = 7, NoCurrentDateDefault = 8, AdjustToUniversal = 16, AssumeLocal = 32, AssumeUniversal = 64, RoundtripKind = 128 }
    [Flags] public enum CompareOptions { None = 0, IgnoreCase = 1, IgnoreNonSpace = 2, IgnoreSymbols = 4, IgnoreKanaType = 8, IgnoreWidth = 16, OrdinalIgnoreCase = 268435456, StringSort = 536870912, Ordinal = 1073741824 }
    public enum UnicodeCategory { UppercaseLetter, LowercaseLetter, TitlecaseLetter, ModifierLetter, OtherLetter, NonSpacingMark, SpacingCombiningMark, EnclosingMark, DecimalDigitNumber, LetterNumber, OtherNumber, SpaceSeparator, LineSeparator, ParagraphSeparator, Control, Format, Surrogate, PrivateUse, ConnectorPunctuation, DashPunctuation, OpenPunctuation, ClosePunctuation, InitialQuotePunctuation, FinalQuotePunctuation, OtherPunctuation, MathSymbol, CurrencySymbol, ModifierSymbol, OtherSymbol, OtherNotAssigned }
    public enum CalendarWeekRule { FirstDay, FirstFullWeek, FirstFourDayWeek }
    public enum DigitShapes { Context, None, NativeNational }
    [Flags] public enum CultureTypes { NeutralCultures = 1, SpecificCultures = 2, InstalledWin32Cultures = 4, AllCultures = 7, UserCustomCulture = 8 }
    [Flags] public enum TimeSpanStyles { None, AssumeNegative }

    [Serializable] public sealed class NumberFormatInfo : ICloneable, IFormatProvider {
        static NumberFormatInfo _inv;
        internal static NumberFormatInfo Us() { NumberFormatInfo n = new NumberFormatInfo(); n.CurrencySymbol = "$"; return n; }
        internal static NumberFormatInfo From(string[] r) {
            NumberFormatInfo n = new NumberFormatInfo();
            n.NumberDecimalSeparator = n.PercentDecimalSeparator = r[6]; n.NumberGroupSeparator = n.PercentGroupSeparator = r[7];
            n._ng = n._cg = n._pg = Array.ConvertAll(r[8].Split(';'), int.Parse);
            n.CurrencyDecimalSeparator = r[9]; n.CurrencyGroupSeparator = r[10]; n.CurrencySymbol = r[11]; n.CurrencyDecimalDigits = int.Parse(r[12]);
            n.CurrencyPositivePattern = int.Parse(r[13]); n.CurrencyNegativePattern = int.Parse(r[14]); n.PercentPositivePattern = int.Parse(r[15]); n.PercentNegativePattern = int.Parse(r[16]); n.NegativeSign = r[17];
            return n;
        }
        int[] _ng = { 3 }, _cg = { 3 }, _pg = { 3 };
        public NumberFormatInfo() {
            NumberDecimalDigits = CurrencyDecimalDigits = PercentDecimalDigits = 2;
            NumberDecimalSeparator = CurrencyDecimalSeparator = PercentDecimalSeparator = ".";
            NumberGroupSeparator = CurrencyGroupSeparator = PercentGroupSeparator = ",";
            NumberNegativePattern = 1;
            CurrencySymbol = "\u00a4"; PercentSymbol = "%"; PerMilleSymbol = "\u2030";
            NegativeSign = "-"; PositiveSign = "+";
            NaNSymbol = "NaN"; PositiveInfinitySymbol = "Infinity"; NegativeInfinitySymbol = "-Infinity";
        }
        public int NumberDecimalDigits { get; set; } public int CurrencyDecimalDigits { get; set; } public int PercentDecimalDigits { get; set; }
        public string NumberDecimalSeparator { get; set; } public string CurrencyDecimalSeparator { get; set; } public string PercentDecimalSeparator { get; set; }
        public string NumberGroupSeparator { get; set; } public string CurrencyGroupSeparator { get; set; } public string PercentGroupSeparator { get; set; }
        public int NumberNegativePattern { get; set; } public int CurrencyNegativePattern { get; set; } public int CurrencyPositivePattern { get; set; } public int PercentNegativePattern { get; set; } public int PercentPositivePattern { get; set; }
        public string CurrencySymbol { get; set; } public string PercentSymbol { get; set; } public string PerMilleSymbol { get; set; }
        public string NegativeSign { get; set; } public string PositiveSign { get; set; }
        public string NaNSymbol { get; set; } public string PositiveInfinitySymbol { get; set; } public string NegativeInfinitySymbol { get; set; }
        public int[] NumberGroupSizes { get { return _ng; } set { _ng = value; } }
        public int[] CurrencyGroupSizes { get { return _cg; } set { _cg = value; } }
        public int[] PercentGroupSizes { get { return _pg; } set { _pg = value; } }
        public string[] NativeDigits { get { return new string[] { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" }; } }
        public bool IsReadOnly { get { return false; } }
        public static NumberFormatInfo InvariantInfo { get { return _inv ?? (_inv = new NumberFormatInfo()); } }
        public static NumberFormatInfo CurrentInfo { get { return CultureInfo.CurrentCulture.NumberFormat; } }
        public static NumberFormatInfo GetInstance(IFormatProvider p) {
            if (p == null) return CurrentInfo;
            CultureInfo c = p as CultureInfo;
            if (c != null) return c.NumberFormat;
            return p as NumberFormatInfo ?? p.GetFormat(typeof(NumberFormatInfo)) as NumberFormatInfo ?? CurrentInfo;
        }
        public object GetFormat(Type formatType) { return formatType == typeof(NumberFormatInfo) ? this : null; }
        public object Clone() { return MemberwiseClone(); }
        public static NumberFormatInfo ReadOnly(NumberFormatInfo nfi) { return nfi; }
    }
    [Serializable] public sealed class DateTimeFormatInfo : ICloneable, IFormatProvider {
        static DateTimeFormatInfo _inv;
        bool _us;
        internal static DateTimeFormatInfo Us() { DateTimeFormatInfo d = new DateTimeFormatInfo(); d._us = true; d.ShortDatePattern = "M/d/yyyy"; d.LongDatePattern = "dddd, MMMM d, yyyy"; d.ShortTimePattern = "h:mm tt"; d.LongTimePattern = "h:mm:ss tt"; d.MonthDayPattern = "MMMM d"; d.YearMonthPattern = "MMMM yyyy"; return d; }
        internal static DateTimeFormatInfo From(string[] r) {
            DateTimeFormatInfo d = new DateTimeFormatInfo();
            d.ShortDatePattern = r[18]; d.LongDatePattern = r[19]; d.ShortTimePattern = r[20]; d.LongTimePattern = r[21]; d.MonthDayPattern = r[22]; d.YearMonthPattern = r[23];
            d.DateSeparator = r[24]; d.TimeSeparator = r[25]; d.AMDesignator = r[26]; d.PMDesignator = r[27]; d.FirstDayOfWeek = (DayOfWeek)int.Parse(r[28]);
            d.DayNames = r[29].Split(';'); d.AbbreviatedDayNames = r[30].Split(';'); d.ShortestDayNames = r[31].Split(';'); d.MonthNames = r[32].Split(';'); d.AbbreviatedMonthNames = r[33].Split(';'); d.MonthGenitiveNames = r[34].Split(';'); d.AbbreviatedMonthGenitiveNames = r[35].Split(';');
            return d;
        }
        public DateTimeFormatInfo() {
            ShortDatePattern = "MM/dd/yyyy"; LongDatePattern = "dddd, dd MMMM yyyy"; ShortTimePattern = "HH:mm"; LongTimePattern = "HH:mm:ss"; MonthDayPattern = "MMMM dd"; YearMonthPattern = "yyyy MMMM";
            DateSeparator = "/"; TimeSeparator = ":"; AMDesignator = "AM"; PMDesignator = "PM";
            DayNames = new string[] { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
            AbbreviatedDayNames = new string[] { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
            ShortestDayNames = new string[] { "Su", "Mo", "Tu", "We", "Th", "Fr", "Sa" };
            MonthNames = MonthGenitiveNames = new string[] { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December", "" };
            AbbreviatedMonthNames = AbbreviatedMonthGenitiveNames = new string[] { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec", "" };
        }
        string _full;
        public string ShortDatePattern { get; set; } public string LongDatePattern { get; set; } public string ShortTimePattern { get; set; } public string LongTimePattern { get; set; } public string MonthDayPattern { get; set; } public string YearMonthPattern { get; set; }
        public string FullDateTimePattern { get { return _full ?? LongDatePattern + " " + LongTimePattern; } set { _full = value; } }
        public string DateSeparator { get; set; } public string TimeSeparator { get; set; } public string AMDesignator { get; set; } public string PMDesignator { get; set; }
        public string[] DayNames { get; set; } public string[] AbbreviatedDayNames { get; set; } public string[] ShortestDayNames { get; set; } public string[] MonthNames { get; set; } public string[] AbbreviatedMonthNames { get; set; } public string[] MonthGenitiveNames { get; set; } public string[] AbbreviatedMonthGenitiveNames { get; set; }
        public DayOfWeek FirstDayOfWeek { get; set; }
        public CalendarWeekRule CalendarWeekRule { get; set; }
        public Calendar Calendar { get { return new GregorianCalendar(); } set { } }
        public string RFC1123Pattern { get { return "ddd, dd MMM yyyy HH':'mm':'ss 'GMT'"; } }
        public string SortableDateTimePattern { get { return "yyyy'-'MM'-'dd'T'HH':'mm':'ss"; } }
        public string UniversalSortableDateTimePattern { get { return "yyyy'-'MM'-'dd HH':'mm':'ss'Z'"; } }
        public bool IsReadOnly { get { return false; } }
        public string GetDayName(DayOfWeek d) { return DayNames[(int)d]; }
        public string GetAbbreviatedDayName(DayOfWeek d) { return AbbreviatedDayNames[(int)d]; }
        public string GetShortestDayName(DayOfWeek d) { return ShortestDayNames[(int)d]; }
        public string GetMonthName(int m) { if (m < 1 || m > 13) throw new ArgumentOutOfRangeException("month", "Valid values are between 1 and 13, inclusive."); return MonthNames[m - 1]; }
        public string GetAbbreviatedMonthName(int m) { if (m < 1 || m > 13) throw new ArgumentOutOfRangeException("month", "Valid values are between 1 and 13, inclusive."); return AbbreviatedMonthNames[m - 1]; }
        public string GetEraName(int era) { return "A.D."; }
        public string GetAbbreviatedEraName(int era) { return "AD"; }
        public static DateTimeFormatInfo InvariantInfo { get { return _inv ?? (_inv = new DateTimeFormatInfo()); } }
        public static DateTimeFormatInfo CurrentInfo { get { return CultureInfo.CurrentCulture.DateTimeFormat; } }
        public static DateTimeFormatInfo GetInstance(IFormatProvider p) { if (p == null) return CurrentInfo; CultureInfo c = p as CultureInfo; if (c != null) return c.DateTimeFormat; return p as DateTimeFormatInfo ?? p.GetFormat(typeof(DateTimeFormatInfo)) as DateTimeFormatInfo ?? CurrentInfo; }
        public object GetFormat(Type formatType) { return formatType == typeof(DateTimeFormatInfo) ? this : null; }
        public object Clone() { return MemberwiseClone(); }
        public static DateTimeFormatInfo ReadOnly(DateTimeFormatInfo d) { return d; }
        public string[] GetAllDateTimePatterns() { return new string[] { ShortDatePattern, LongDatePattern, LongDatePattern + " " + ShortTimePattern, FullDateTimePattern, ShortDatePattern + " " + ShortTimePattern, ShortDatePattern + " " + LongTimePattern, MonthDayPattern, "yyyy'-'MM'-'dd'T'HH':'mm':'ss.fffffffK", RFC1123Pattern, SortableDateTimePattern, ShortTimePattern, LongTimePattern, UniversalSortableDateTimePattern, YearMonthPattern }; }
        internal bool American { get { return _us; } }
    }

    [Serializable] public class CultureInfo : ICloneable, IFormatProvider {
        public CultureInfo GetConsoleFallbackUICulture() { return this; } public CultureTypes CultureTypes { get { return Name.Length == 0 || IsNeutralCulture ? CultureTypes.NeutralCultures : CultureTypes.SpecificCultures | CultureTypes.InstalledWin32Cultures; } }

        static CultureInfo _inv, _us;
        string _name; int _id;
        NumberFormatInfo _n; DateTimeFormatInfo _d; bool _ro;
        string[] _row;   // CultureTable의 한 줄. 미국과 불변 문화권은 표에 없다
        static string[] Row(string name, int id) {
            foreach (string r in CultureTable.Rows) {
                int a = r.IndexOf('|');
                if (id == 0 ? a == name.Length && string.Compare(r, 0, name, 0, a, StringComparison.OrdinalIgnoreCase) == 0 : string.CompareOrdinal(r, a + 1, id + "|", 0, id.ToString().Length + 1) == 0) return r.Split('|');
            }
            return null;
        }
        public CultureInfo(string name) : this(name, true) { }
        public CultureInfo(string name, bool useUserOverride) {
            if (name == null) throw new ArgumentNullException("name");
            string low = name.ToLowerInvariant();
            if (low == "") { _name = ""; _id = 127; return; }
            if (low == "en-us" || low == "en") { _name = low == "en" ? "en" : "en-US"; _id = low == "en" ? 9 : 1033; return; }
            _row = Row(name, 0);
            if (_row != null) { _name = _row[0]; _id = int.Parse(_row[1]); return; }
            foreach (char c in name) if (!char.IsLetterOrDigit(c) && c != '-') throw new CultureNotFoundException("name", name, "Culture is not supported.");
            if (name.Length < 2 || name.IndexOf('-') < 0 && name.Length > 3) throw new CultureNotFoundException("name", name, "Culture is not supported.");
            _name = name;
            _id = 4096;
        }
        public CultureInfo(int culture) : this(culture, true) { }
        public CultureInfo(int culture, bool useUserOverride) {
            if (culture < 0) throw new ArgumentOutOfRangeException("culture", "Positive number required.");
            _id = culture;
            if (culture == 127 || culture == 9 || culture == 1033) { _name = culture == 127 ? "" : culture == 9 ? "en" : "en-US"; return; }
            _row = Row(null, culture);
            if (_row == null) throw new CultureNotFoundException("culture", culture, "Culture is not supported.");
            _name = _row[0];
        }
        CultureInfo(string name, int id) { _name = name; _id = id; _ro = true; }
        public static CultureInfo InvariantCulture { get { return _inv ?? (_inv = new CultureInfo("", 127)); } }
        static CultureInfo Us { get { return _us ?? (_us = new CultureInfo("en-US", 1033)); } }
        [ThreadStatic] static CultureInfo _cur;
        [ThreadStatic] static CultureInfo _ui;
        static CultureInfo _all, _allUi;
        public static CultureInfo CurrentCulture { get { return _cur ?? _all ?? Us; } set { if (value == null) throw new ArgumentNullException("value"); _cur = value; } }
        public static CultureInfo CurrentUICulture { get { return _ui ?? _allUi ?? Us; } set { if (value == null) throw new ArgumentNullException("value"); _ui = value; } }
        public static CultureInfo DefaultThreadCurrentCulture { get { return _all; } set { _all = value; } }
        public static CultureInfo DefaultThreadCurrentUICulture { get { return _allUi; } set { _allUi = value; } }
        public static CultureInfo InstalledUICulture { get { return Us; } }
        public static CultureInfo GetCultureInfo(string name) { return name == "" ? InvariantCulture : name == "en-US" ? Us : new CultureInfo(name); }
        public static CultureInfo GetCultureInfo(int culture) { return culture == 127 ? InvariantCulture : culture == 1033 ? Us : new CultureInfo(culture); }
        public static CultureInfo CreateSpecificCulture(string name) { CultureInfo c = new CultureInfo(name); if (!c.IsNeutralCulture) return c; if (c._id == 9) return Us; foreach (string r in CultureTable.Rows) if (r.StartsWith(c._name + "-", StringComparison.Ordinal)) return new CultureInfo(r.Substring(0, r.IndexOf('|'))); return c; }
        public static CultureInfo[] GetCultures(CultureTypes types) {
            List<CultureInfo> l = new List<CultureInfo>();
            if ((types & CultureTypes.NeutralCultures) != 0) { l.Add(InvariantCulture); l.Add(new CultureInfo("en")); }
            if ((types & CultureTypes.SpecificCultures) != 0) l.Add(Us);
            foreach (string r in CultureTable.Rows) if ((types & (r[2] == '|' ? CultureTypes.NeutralCultures : CultureTypes.SpecificCultures)) != 0) l.Add(new CultureInfo(r.Substring(0, r.IndexOf('|'))));
            return l.ToArray();
        }
        public virtual string Name { get { return _name; } }
        public string IetfLanguageTag { get { return _name; } }
        public virtual int LCID { get { return _id; } }
        public virtual string EnglishName { get { return _row != null ? _row[2] : _name == "" ? "Invariant Language (Invariant Country)" : _id == 9 ? "English" : _id == 1033 ? "English (United States)" : _name; } }
        public virtual string DisplayName { get { return EnglishName; } }
        public virtual string NativeName { get { return _row != null ? _row[3] : EnglishName; } }
        public virtual string TwoLetterISOLanguageName { get { return _name == "" ? "iv" : _name.Split('-')[0]; } }
        public virtual string ThreeLetterISOLanguageName { get { return _row != null ? _row[4] : _name == "" ? "ivl" : TwoLetterISOLanguageName == "en" ? "eng" : TwoLetterISOLanguageName; } }
        public virtual string ThreeLetterWindowsLanguageName { get { return _row != null ? _row[5] : _name == "" ? "IVL" : "ENU"; } }
        public virtual CultureInfo Parent { get { int i = _name.IndexOf('-'); return i < 0 ? InvariantCulture : new CultureInfo(_name.Substring(0, i)); } }
        public virtual bool IsNeutralCulture { get { return _name != "" && _name.IndexOf('-') < 0; } }
        public bool IsReadOnly { get { return _ro; } }
        public bool UseUserOverride { get { return !_ro; } }
        public virtual NumberFormatInfo NumberFormat { get { return _n ?? (_n = _id == 127 ? new NumberFormatInfo() : _row != null ? NumberFormatInfo.From(_row) : NumberFormatInfo.Us()); } set { _n = value; } }
        public virtual DateTimeFormatInfo DateTimeFormat { get { return _d ?? (_d = _id == 127 ? new DateTimeFormatInfo() : _row != null ? DateTimeFormatInfo.From(_row) : DateTimeFormatInfo.Us()); } set { _d = value; } }
        public virtual CompareInfo CompareInfo { get { return CompareInfo.One; } }
        public virtual TextInfo TextInfo { get { return new TextInfo(this); } }
        public virtual Calendar Calendar { get { return new GregorianCalendar(); } }
        public virtual Calendar[] OptionalCalendars { get { return new Calendar[] { Calendar }; } }
        public virtual object GetFormat(Type t) { return t == typeof(NumberFormatInfo) ? NumberFormat : t == typeof(DateTimeFormatInfo) ? (object)DateTimeFormat : null; }
        public void ClearCachedData() { }
        public virtual object Clone() { CultureInfo c = (CultureInfo)MemberwiseClone(); c._n = (NumberFormatInfo)NumberFormat.Clone(); c._d = (DateTimeFormatInfo)DateTimeFormat.Clone(); c._ro = false; return c; }
        public static CultureInfo ReadOnly(CultureInfo ci) { return ci; }
        public override bool Equals(object o) { CultureInfo c = o as CultureInfo; return c != null && c._name == _name; }
        public override int GetHashCode() { return _name.GetHashCode(); }
        public override string ToString() { return _name; }
    }
    [Serializable] public class CultureNotFoundException : ArgumentException {
        object _bad;
        public CultureNotFoundException() : base("Culture is not supported.") { }
        public CultureNotFoundException(string message) : base(message) { }
        public CultureNotFoundException(string paramName, object invalid, string message) : base(message, paramName) { _bad = invalid; }
        public virtual string InvalidCultureName { get { return _bad as string; } }
        public override string Message { get { return _bad == null ? base.Message : base.Message + "\r\n" + (_bad is string ? _bad + " is an invalid culture identifier." : _bad + " (0x" + ((int)_bad).ToString("x4") + ") is an invalid culture identifier."); } }
    }
    [Serializable] public class RegionInfo { string _n; public RegionInfo(string name) { _n = name; } public static RegionInfo CurrentRegion { get { return new RegionInfo("US"); } } public virtual string Name { get { return _n; } } public virtual string TwoLetterISORegionName { get { return _n.Length > 2 ? _n.Substring(_n.Length - 2) : _n; } } public virtual string ThreeLetterISORegionName { get { return "USA"; } } public virtual string EnglishName { get { return "United States"; } } public virtual string DisplayName { get { return "United States"; } } public virtual string CurrencySymbol { get { return "$"; } } public virtual string ISOCurrencySymbol { get { return "USD"; } } public virtual bool IsMetric { get { return false; } } public override string ToString() { return _n; } }
    [Serializable] public unsafe class CompareInfo {
        internal static readonly CompareInfo One = new CompareInfo();
        [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern int CompareStringW(int lcid, uint flags, char* a, int na, char* b, int nb);
        public virtual int Compare(string a, string b) { return Compare(a, b, CompareOptions.None); }
        public virtual int Compare(string a, string b, CompareOptions options) {
            if ((object)a == (object)b) return 0;
            if (a == null) return -1;
            if (b == null) return 1;
            if (options == CompareOptions.Ordinal) return string.CompareOrdinal(a, b);
            if (options == CompareOptions.OrdinalIgnoreCase) return string.Compare(a, b, StringComparison.OrdinalIgnoreCase);
            fixed (char* p = a) fixed (char* q = b) return CompareStringW(1033, ((uint)options & 7) | ((options & CompareOptions.IgnoreKanaType) != 0 ? 0x10000u : 0) | ((options & CompareOptions.IgnoreWidth) != 0 ? 0x20000u : 0) | ((options & CompareOptions.StringSort) != 0 ? 0x1000u : 0), p, a.Length, q, b.Length) - 2;
        }
        public virtual int Compare(string a, int i, int n, string b, int j, int m, CompareOptions options) { return Compare(a.Substring(i, n), b.Substring(j, m), options); }
        public virtual int Compare(string a, int i, string b, int j) { return Compare(a.Substring(i), b.Substring(j), CompareOptions.None); }
        public virtual int Compare(string a, int i, string b, int j, CompareOptions options) { return Compare(a.Substring(i), b.Substring(j), options); }
        static StringComparison Way(CompareOptions o) { return (o & (CompareOptions.IgnoreCase | CompareOptions.OrdinalIgnoreCase)) != 0 ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal; }
        public virtual int IndexOf(string s, string v) { return s.IndexOf(v, StringComparison.Ordinal); }
        public virtual int IndexOf(string s, char v) { return s.IndexOf(v); }
        public virtual int IndexOf(string s, string v, CompareOptions o) { return s.IndexOf(v, Way(o)); }
        public virtual int IndexOf(string s, string v, int i, CompareOptions o) { return s.IndexOf(v, i, Way(o)); }
        public virtual int IndexOf(string s, string v, int i, int n, CompareOptions o) { return s.IndexOf(v, i, n, Way(o)); }
        public virtual int IndexOf(string s, char v, CompareOptions o) { return IndexOf(s, v.ToString(), o); }
        public virtual int IndexOf(string s, char v, int i) { return s.IndexOf(v, i); }
        public virtual int IndexOf(string s, char v, int i, CompareOptions o) { return IndexOf(s, v.ToString(), i, o); }
        public virtual int IndexOf(string s, char v, int i, int n) { return s.IndexOf(v, i, n); }
        public virtual int IndexOf(string s, char v, int i, int n, CompareOptions o) { return IndexOf(s, v.ToString(), i, n, o); }
        public virtual int IndexOf(string s, string v, int i) { return IndexOf(s, v, i, CompareOptions.None); }
        public virtual int IndexOf(string s, string v, int i, int n) { return IndexOf(s, v, i, n, CompareOptions.None); }
        public virtual int LastIndexOf(string s, char v) { return s.LastIndexOf(v); }
        public virtual int LastIndexOf(string s, char v, CompareOptions o) { return LastIndexOf(s, v.ToString(), o); }
        public virtual int LastIndexOf(string s, char v, int i) { return s.LastIndexOf(v, i); }
        public virtual int LastIndexOf(string s, char v, int i, CompareOptions o) { return LastIndexOf(s, v.ToString(), i, i + 1, o); }
        public virtual int LastIndexOf(string s, char v, int i, int n) { return s.LastIndexOf(v, i, n); }
        public virtual int LastIndexOf(string s, char v, int i, int n, CompareOptions o) { return LastIndexOf(s, v.ToString(), i, n, o); }
        public virtual int LastIndexOf(string s, string v) { return LastIndexOf(s, v, CompareOptions.None); }
        public virtual int LastIndexOf(string s, string v, int i) { return LastIndexOf(s, v, i, i + 1, CompareOptions.None); }
        public virtual int LastIndexOf(string s, string v, int i, CompareOptions o) { return LastIndexOf(s, v, i, i + 1, o); }
        public virtual int LastIndexOf(string s, string v, int i, int n) { return LastIndexOf(s, v, i, n, CompareOptions.None); }
        public virtual int LastIndexOf(string s, string v, int i, int n, CompareOptions o) { return s.LastIndexOf(v, i, n, Way(o)); }
        public virtual int Compare(string a, int i, int n, string b, int j, int m) { return Compare(a, i, n, b, j, m, CompareOptions.None); }
        public virtual int GetHashCode(string s, CompareOptions o) { if (s == null) throw new ArgumentNullException("source"); return (Way(o) == StringComparison.OrdinalIgnoreCase ? s.ToUpperInvariant() : s).GetHashCode(); }
        public static bool IsSortable(char c) { return !char.IsSurrogate(c); }
        public static bool IsSortable(string s) { if (s == null) throw new ArgumentNullException("text"); return s.Length > 0; }
        [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern int LCMapStringW(int lcid, uint flags, char* a, int na, byte* b, int nb);
        public virtual SortKey GetSortKey(string s) { return GetSortKey(s, CompareOptions.None); }
        public virtual SortKey GetSortKey(string s, CompareOptions o) {
            if (s == null) throw new ArgumentNullException("source");
            uint f = 0x400 | (uint)o & 7;
            fixed (char* p = s) {
                byte[] b = new byte[s.Length == 0 ? 0 : LCMapStringW(1033, f, p, s.Length, null, 0)];
                fixed (byte* q = b) if (b.Length > 0) LCMapStringW(1033, f, p, s.Length, q, b.Length);
                return new SortKey(s, b);
            }
        }
        public virtual int LastIndexOf(string s, string v, CompareOptions o) { return s.LastIndexOf(v, Way(o)); }
        public virtual bool IsPrefix(string s, string v) { return s.StartsWith(v, StringComparison.Ordinal); }
        public virtual bool IsPrefix(string s, string v, CompareOptions o) { return s.StartsWith(v, Way(o)); }
        public virtual bool IsSuffix(string s, string v) { return s.EndsWith(v, StringComparison.Ordinal); }
        public virtual bool IsSuffix(string s, string v, CompareOptions o) { return s.EndsWith(v, Way(o)); }
        public virtual string Name { get { return "en-US"; } }
        public int LCID { get { return 1033; } }
        public static CompareInfo GetCompareInfo(string name) { return One; }
        public static CompareInfo GetCompareInfo(int culture) { return One; }
    }
    [Serializable] public class TextInfo : ICloneable {
        CultureInfo _c;
        internal TextInfo(CultureInfo c) { _c = c; }
        public virtual int ANSICodePage { get { return 1252; } }
        public virtual int OEMCodePage { get { return 437; } }
        public int LCID { get { return _c.LCID; } }
        public string CultureName { get { return _c.Name; } }
        public virtual string ListSeparator { get { return ","; } set { } }
        public bool IsRightToLeft { get { return false; } }
        public virtual char ToLower(char c) { return char.ToLower(c); }
        public virtual char ToUpper(char c) { return char.ToUpper(c); }
        public virtual string ToLower(string s) { return s.ToLower(); }
        public virtual string ToUpper(string s) { return s.ToUpper(); }
        public string ToTitleCase(string s) {
            if (s == null) throw new ArgumentNullException("str");
            StringBuilder b = new StringBuilder(s);
            for (int i = 0; i < b.Length;) {
                if (!char.IsLetter(b[i])) { i++; continue; }
                int j = i;
                bool lower = false;
                while (j < b.Length && (char.IsLetter(b[j]) || b[j] == '\'' || char.IsDigit(b[j]))) { if (char.IsLower(b[j])) lower = true; j++; }
                // 모두 대문자인 낱말은 줄임말로 보고 그대로 둔다
                if (lower) { b[i] = char.ToUpper(b[i]); for (int k = i + 1; k < j; k++) b[k] = char.ToLower(b[k]); }
                i = j;
            }
            return b.ToString();
        }
        public object Clone() { return MemberwiseClone(); }
        public override string ToString() { return "TextInfo - " + _c.Name; }
    }
    /// 글자 줄을 견주기 쉬운 바이트로 바꾼 것
    [Serializable] public class SortKey {
        readonly string _s; readonly byte[] _k;
        internal SortKey(string s, byte[] k) { _s = s; _k = k; }
        public virtual string OriginalString { get { return _s; } }
        public virtual byte[] KeyData { get { return (byte[])_k.Clone(); } }
        public static int Compare(SortKey a, SortKey b) {
            if (a == null || b == null) throw new ArgumentNullException(a == null ? "sortkey1" : "sortkey2");
            for (int i = 0; i < a._k.Length && i < b._k.Length; i++) if (a._k[i] != b._k[i]) return a._k[i] < b._k[i] ? -1 : 1;
            return a._k.Length.CompareTo(b._k.Length);
        }
        public override bool Equals(object o) { SortKey k = o as SortKey; return k != null && Compare(this, k) == 0; }
        public override int GetHashCode() { int h = 0; foreach (byte b in _k) h = h * 31 + b; return h; }
        public override string ToString() { return "SortKey - 1033, None, " + _s; }
    }
    [Serializable] public class StringInfo {
        string _s;
        public StringInfo(string value) { _s = value; }
        public string String { get { return _s; } set { _s = value; } }
        public int LengthInTextElements { get { return ParseCombiningCharacters(_s).Length; } }
        static int Next(string s, int i) { i += char.IsSurrogatePair(s, i) ? 2 : 1; while (i < s.Length) { UnicodeCategory c = char.GetUnicodeCategory(s, i); if (c != UnicodeCategory.NonSpacingMark && c != UnicodeCategory.SpacingCombiningMark && c != UnicodeCategory.EnclosingMark) break; i += char.IsSurrogatePair(s, i) ? 2 : 1; } return i; }
        public static int[] ParseCombiningCharacters(string s) { System.Collections.Generic.List<int> r = new System.Collections.Generic.List<int>(); for (int i = 0; i < s.Length; i = Next(s, i)) r.Add(i); return r.ToArray(); }
        public static string GetNextTextElement(string s) { return s.Length == 0 ? "" : s.Substring(0, Next(s, 0)); }
        public static string GetNextTextElement(string s, int i) { return s.Substring(i, Next(s, i) - i); }
        public StringInfo() : this("") { }
        public override bool Equals(object value) { StringInfo o = value as StringInfo; return o != null && o._s == _s; }
        public override int GetHashCode() { return _s.GetHashCode(); }
        public string SubstringByTextElements(int startingTextElement, int lengthInTextElements) {
            int[] at = ParseCombiningCharacters(_s);
            if (startingTextElement < 0 || startingTextElement >= at.Length) throw new ArgumentOutOfRangeException("startingTextElement", "Arg_ArgumentOutOfRangeException");
            if (lengthInTextElements < 0 || startingTextElement > at.Length - lengthInTextElements) throw new ArgumentOutOfRangeException("lengthInTextElements", "Arg_ArgumentOutOfRangeException");
            int end = startingTextElement + lengthInTextElements == at.Length ? _s.Length : at[startingTextElement + lengthInTextElements];
            return _s.Substring(at[startingTextElement], end - at[startingTextElement]);
        }
        public string SubstringByTextElements(int i) { return _s.Substring(ParseCombiningCharacters(_s)[i]); }
        public static TextElementEnumerator GetTextElementEnumerator(string s) { return new TextElementEnumerator(s, ParseCombiningCharacters(s)); }
    }
    [Serializable] public class TextElementEnumerator : IEnumerator { string _s; int[] _at; int _i = -1; internal TextElementEnumerator(string s, int[] at) { _s = s; _at = at; } public bool MoveNext() { return ++_i < _at.Length; } public object Current { get { return GetTextElement(); } } public int ElementIndex { get { return _at[_i]; } } public string GetTextElement() { return _s.Substring(_at[_i], (_i + 1 < _at.Length ? _at[_i + 1] : _s.Length) - _at[_i]); } public void Reset() { _i = -1; } }
    [Serializable] public abstract class Calendar : ICloneable {
        public const int CurrentEra = 0;
        public virtual DateTime MinSupportedDateTime { get { return DateTime.MinValue; } }
        public virtual DateTime MaxSupportedDateTime { get { return DateTime.MaxValue; } }
        public virtual int[] Eras { get { return new int[] { 1 }; } }
        public virtual int TwoDigitYearMax { get { return 2029; } set { } }
        public virtual DateTime AddMilliseconds(DateTime t, double n) { return t.AddMilliseconds(n); }
        public virtual DateTime AddMinutes(DateTime t, int n) { return t.AddMinutes(n); }
        public virtual DateTime AddSeconds(DateTime t, int n) { return t.AddSeconds(n); }
        static void Era(int era) { if (era != 0 && era != 1) throw new ArgumentOutOfRangeException("era", "Era value was not valid."); }
        public virtual int GetDaysInMonth(int year, int month, int era) { Era(era); return GetDaysInMonth(year, month); }
        public virtual int GetDaysInYear(int year, int era) { Era(era); return GetDaysInYear(year); }
        public virtual int GetMonthsInYear(int year, int era) { Era(era); return GetMonthsInYear(year); }
        public virtual int GetLeapMonth(int year) { return 0; }
        public virtual int GetLeapMonth(int year, int era) { Era(era); return 0; }
        public virtual bool IsLeapDay(int year, int month, int day) { return month == 2 && day == 29 && IsLeapYear(year); }
        public virtual bool IsLeapDay(int year, int month, int day, int era) { Era(era); return IsLeapDay(year, month, day); }
        public virtual bool IsLeapMonth(int year, int month) { return false; }
        public virtual bool IsLeapMonth(int year, int month, int era) { Era(era); return false; }
        public virtual bool IsLeapYear(int year, int era) { Era(era); return IsLeapYear(year); }
        public virtual DateTime ToDateTime(int y, int mo, int d, int h, int mi, int s, int ms, int era) { Era(era); return ToDateTime(y, mo, d, h, mi, s, ms); }
        public virtual CalendarAlgorithmType AlgorithmType { get { return CalendarAlgorithmType.SolarCalendar; } }
        public static Calendar ReadOnly(Calendar calendar) { return calendar; }
        public virtual int GetEra(DateTime t) { return 1; }
        public virtual int GetYear(DateTime t) { return t.Year; }
        public virtual int GetMonth(DateTime t) { return t.Month; }
        public virtual int GetDayOfMonth(DateTime t) { return t.Day; }
        public virtual int GetDayOfYear(DateTime t) { return t.DayOfYear; }
        public virtual DayOfWeek GetDayOfWeek(DateTime t) { return t.DayOfWeek; }
        public virtual int GetHour(DateTime t) { return t.Hour; }
        public virtual int GetMinute(DateTime t) { return t.Minute; }
        public virtual int GetSecond(DateTime t) { return t.Second; }
        public virtual double GetMilliseconds(DateTime t) { return t.Millisecond; }
        public virtual DateTime AddDays(DateTime t, int n) { return t.AddDays(n); }
        public virtual DateTime AddWeeks(DateTime t, int n) { return t.AddDays(7 * n); }
        public virtual DateTime AddMonths(DateTime t, int n) { return t.AddMonths(n); }
        public virtual DateTime AddYears(DateTime t, int n) { return t.AddYears(n); }
        public virtual DateTime AddHours(DateTime t, int n) { return t.AddHours(n); }
        public virtual int GetDaysInMonth(int y, int m) { return DateTime.DaysInMonth(y, m); }
        public virtual int GetDaysInYear(int y) { return DateTime.IsLeapYear(y) ? 366 : 365; }
        public virtual int GetMonthsInYear(int y) { return 12; }
        public virtual bool IsLeapYear(int y) { return DateTime.IsLeapYear(y); }
        public virtual int ToFourDigitYear(int y) { return y < 100 ? y > 29 ? 1900 + y : 2000 + y : y; }
        public virtual DateTime ToDateTime(int y, int mo, int d, int h, int mi, int s, int ms) { return new DateTime(y, mo, d, h, mi, s, ms); }
        public virtual int GetWeekOfYear(DateTime t, CalendarWeekRule rule, DayOfWeek first) {
            int day = t.DayOfYear - 1, jan1 = ((int)t.DayOfWeek - day % 7 + 14) % 7, off = (jan1 - (int)first + 7) % 7;
            if (rule == CalendarWeekRule.FirstDay) return (day + off) / 7 + 1;
            int full = rule == CalendarWeekRule.FirstFullWeek ? 7 : 4, head = (7 - off) % 7;
            if (head != 0 && head >= full) head -= 7;
            if (day - head >= 0) {
                // 해가 바뀌는 주는 다음 해의 첫 주일 수 있다
                int left = GetDaysInYear(t.Year) - 1 - day, wd = ((int)t.DayOfWeek - (int)first + 7) % 7;
                if (rule == CalendarWeekRule.FirstFourDayWeek && 6 - wd - left >= 4) return 1;
                return (day - head) / 7 + 1;
            }
            return GetWeekOfYear(t.AddDays(-day - 1), rule, first);
        }
        public virtual object Clone() { return MemberwiseClone(); }
        public bool IsReadOnly { get { return false; } }
    }
    [Serializable] public class GregorianCalendar : Calendar { public const int ADEra = 1; public GregorianCalendar() { } GregorianCalendarTypes _t = GregorianCalendarTypes.Localized; public GregorianCalendar(GregorianCalendarTypes type) { _t = type; } public virtual GregorianCalendarTypes CalendarType { get { return _t; } set { _t = value; } } }
    public enum CalendarAlgorithmType { Unknown, SolarCalendar, LunarCalendar, LunisolarCalendar }
    public enum GregorianCalendarTypes { Localized = 1, USEnglish = 2, MiddleEastFrench = 9, Arabic = 10, TransliteratedEnglish = 11, TransliteratedFrench = 12 }
}
