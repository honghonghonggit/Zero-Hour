// 정규식. 글을 나무로 읽고(Parser), 나무를 작은 명령으로 바꾸고(Writer), 되돌아가기 더미를 따로 둔 실행기(Runner)로 맞춘다.
// 재귀로 맞추지 않는 까닭은 긴 글에서 스택이 넘치지 않게 하려는 것이다.
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.Serialization;
using System.Text;

namespace System.Text.RegularExpressions {
    [Flags] public enum RegexOptions { None = 0, IgnoreCase = 1, Multiline = 2, ExplicitCapture = 4, Compiled = 8, Singleline = 16, IgnorePatternWhitespace = 32, RightToLeft = 64, ECMAScript = 256, CultureInvariant = 512 }
    public delegate string MatchEvaluator(Match match);
    [Serializable] public class RegexMatchTimeoutException : TimeoutException {
        public RegexMatchTimeoutException() { }
        public RegexMatchTimeoutException(string message) : base(message) { }
        public RegexMatchTimeoutException(string message, Exception inner) : base(message, inner) { }
        public RegexMatchTimeoutException(string regexInput, string regexPattern, TimeSpan matchTimeout) : base("The RegEx engine has timed out while trying to match a pattern to an input string. This can occur for many reasons, including very large inputs or excessive backtracking caused by nested quantifiers, back-references and other factors.") { Input = regexInput; Pattern = regexPattern; MatchTimeout = matchTimeout; }
        public string Input { get; private set; }
        public string Pattern { get; private set; }
        public TimeSpan MatchTimeout { get; private set; }
    }

    [Serializable] public class Capture {
        internal string _text; internal int _index, _length;
        internal Capture(string text, int i, int l) { _text = text; _index = i; _length = l; }
        public int Index { get { return _index; } }
        public int Length { get { return _length; } }
        public string Value { get { return _text.Substring(_index, _length); } }
        public override string ToString() { return Value; }
    }
    [Serializable] public class Group : Capture {
        internal static readonly Group None = new Group("", new int[0], 0, "0");
        internal int[] _caps; internal int _count; string _name; CaptureCollection _all;
        internal Group(string text, int[] caps, int count, string name) : base(text, count == 0 ? 0 : caps[count * 2 - 2], count == 0 ? 0 : caps[count * 2 - 1]) { _caps = caps; _count = count; _name = name; }
        public bool Success { get { return _count != 0; } }
        public string Name { get { return _name; } }
        public CaptureCollection Captures { get { return _all ?? (_all = new CaptureCollection(this)); } }
        public static Group Synchronized(Group inner) { if (inner == null) throw new ArgumentNullException("inner"); return inner; }
    }
    [Serializable] public class CaptureCollection : ICollection, IList<Capture>, IReadOnlyList<Capture> {
        Capture[] _v;
        internal CaptureCollection(Group g) { _v = new Capture[g._count]; for (int i = 0; i < _v.Length; i++) _v[i] = i == _v.Length - 1 ? g : new Capture(g._text, g._caps[i * 2], g._caps[i * 2 + 1]); }
        public int Count { get { return _v.Length; } }
        public Capture this[int i] { get { if (i < 0 || i >= _v.Length) throw new ArgumentOutOfRangeException("i"); return _v[i]; } }
        public object SyncRoot { get { return this; } }
        public bool IsSynchronized { get { return false; } }
        public bool IsReadOnly { get { return true; } }
        public void CopyTo(Array array, int arrayIndex) { Array.Copy(_v, 0, array, arrayIndex, _v.Length); }
        public void CopyTo(Capture[] array, int arrayIndex) { Array.Copy(_v, 0, array, arrayIndex, _v.Length); }
        public IEnumerator GetEnumerator() { return _v.GetEnumerator(); }
        IEnumerator<Capture> IEnumerable<Capture>.GetEnumerator() { return ((IEnumerable<Capture>)_v).GetEnumerator(); }
        int IList<Capture>.IndexOf(Capture item) { return Array.IndexOf(_v, item); }
        bool ICollection<Capture>.Contains(Capture item) { return Array.IndexOf(_v, item) >= 0; }
        Capture IList<Capture>.this[int i] { get { return this[i]; } set { throw Fixed(); } }
        void IList<Capture>.Insert(int index, Capture item) { throw Fixed(); }
        void IList<Capture>.RemoveAt(int index) { throw Fixed(); }
        void ICollection<Capture>.Add(Capture item) { throw Fixed(); }
        void ICollection<Capture>.Clear() { throw Fixed(); }
        bool ICollection<Capture>.Remove(Capture item) { throw Fixed(); }
        internal static Exception Fixed() { return new NotSupportedException("Collection is read-only."); }
    }
    [Serializable] public class GroupCollection : ICollection, IList<Group>, IReadOnlyList<Group> {
        Match _m; Group[] _v;
        internal GroupCollection(Match m) { _m = m; }
        Group[] V { get { if (_v == null) { Regex r = _m._regex; int n = r == null ? 1 : r._count; Group[] v = new Group[n]; v[0] = _m; for (int i = 1; i < n; i++) v[i] = new Group(_m._text, _m._groups[i], _m._counts[i], r._names[i]); _v = v; } return _v; } }
        public int Count { get { return V.Length; } }
        public Group this[int groupnum] { get { int s = _m._regex == null ? (groupnum == 0 ? 0 : -1) : _m._regex.SlotOf(groupnum); return s < 0 ? Group.None : V[s]; } }
        public Group this[string groupname] { get { if (_m._regex == null) return Group.None; int n = _m._regex.GroupNumberFromName(groupname); return n < 0 ? Group.None : this[n]; } }
        public object SyncRoot { get { return _m; } }
        public bool IsSynchronized { get { return false; } }
        public bool IsReadOnly { get { return true; } }
        public void CopyTo(Array array, int arrayIndex) { Array.Copy(V, 0, array, arrayIndex, V.Length); }
        public void CopyTo(Group[] array, int arrayIndex) { Array.Copy(V, 0, array, arrayIndex, V.Length); }
        public IEnumerator GetEnumerator() { return V.GetEnumerator(); }
        IEnumerator<Group> IEnumerable<Group>.GetEnumerator() { return ((IEnumerable<Group>)V).GetEnumerator(); }
        int IList<Group>.IndexOf(Group item) { return Array.IndexOf(V, item); }
        bool ICollection<Group>.Contains(Group item) { return Array.IndexOf(V, item) >= 0; }
        Group IList<Group>.this[int i] { get { return V[i]; } set { throw CaptureCollection.Fixed(); } }
        void IList<Group>.Insert(int index, Group item) { throw CaptureCollection.Fixed(); }
        void IList<Group>.RemoveAt(int index) { throw CaptureCollection.Fixed(); }
        void ICollection<Group>.Add(Group item) { throw CaptureCollection.Fixed(); }
        void ICollection<Group>.Clear() { throw CaptureCollection.Fixed(); }
        bool ICollection<Group>.Remove(Group item) { throw CaptureCollection.Fixed(); }
    }
    [Serializable] public class Match : Group {
        static readonly Match _empty = new Match(null, "", new int[][] { new int[0] }, new int[1], 0, 0, 0);
        internal Regex _regex; internal int[][] _groups; internal int[] _counts; internal int _end, _from, _to; GroupCollection _all;
        internal Match(Regex r, string text, int[][] groups, int[] counts, int end, int from, int to) : base(text, groups[0], counts[0], "0") { _regex = r; _groups = groups; _counts = counts; _end = end; _from = from; _to = to; }
        public static Match Empty { get { return _empty; } }
        public virtual GroupCollection Groups { get { return _all ?? (_all = new GroupCollection(this)); } }
        public Match NextMatch() { return _regex == null ? this : _regex.Run(_text, _from, _to, _end, _length == 0); }
        public virtual string Result(string replacement) { if (replacement == null) throw new ArgumentNullException("replacement"); if (_regex == null) throw new NotSupportedException("Result cannot be called on a failed Match."); StringBuilder b = new StringBuilder(); new Replacement(_regex, replacement).Put(b, this); return b.ToString(); }
        public static Match Synchronized(Match inner) { if (inner == null) throw new ArgumentNullException("inner"); return inner; }
    }
    [Serializable] public class MatchCollection : ICollection, IList<Match>, IReadOnlyList<Match> {
        List<Match> _v = new List<Match>(); Match _next;
        internal MatchCollection(Match first) { _next = first; }
        // 필요한 만큼만 찾는다. 끝없이 찾는 자리에서 앞의 몇 개만 쓰는 프로그램이 있다
        bool Up(int i) { while (_v.Count <= i) { if (!_next.Success) return false; _v.Add(_next); _next = _next.NextMatch(); } return true; }
        public int Count { get { Up(int.MaxValue); return _v.Count; } }
        public virtual Match this[int i] { get { if (i < 0 || !Up(i)) throw new ArgumentOutOfRangeException("i"); return _v[i]; } }
        public object SyncRoot { get { return this; } }
        public bool IsSynchronized { get { return false; } }
        public bool IsReadOnly { get { return true; } }
        public void CopyTo(Array array, int arrayIndex) { int n = Count; ((ICollection)_v).CopyTo(array, arrayIndex); }
        public void CopyTo(Match[] array, int arrayIndex) { int n = Count; _v.CopyTo(array, arrayIndex); }
        public IEnumerator GetEnumerator() { return Each(); }
        IEnumerator<Match> IEnumerable<Match>.GetEnumerator() { return Each(); }
        IEnumerator<Match> Each() { for (int i = 0; Up(i); i++) yield return _v[i]; }
        int IList<Match>.IndexOf(Match item) { Up(int.MaxValue); return _v.IndexOf(item); }
        bool ICollection<Match>.Contains(Match item) { Up(int.MaxValue); return _v.Contains(item); }
        Match IList<Match>.this[int i] { get { return this[i]; } set { throw CaptureCollection.Fixed(); } }
        void IList<Match>.Insert(int index, Match item) { throw CaptureCollection.Fixed(); }
        void IList<Match>.RemoveAt(int index) { throw CaptureCollection.Fixed(); }
        void ICollection<Match>.Add(Match item) { throw CaptureCollection.Fixed(); }
        void ICollection<Match>.Clear() { throw CaptureCollection.Fixed(); }
        bool ICollection<Match>.Remove(Match item) { throw CaptureCollection.Fixed(); }
    }

    [Serializable] public class Regex : ISerializable {
        public static readonly TimeSpan InfiniteMatchTimeout = System.Threading.Timeout.InfiniteTimeSpan;
        internal string pattern_; internal RegexOptions _options; TimeSpan _limit = InfiniteMatchTimeout;
        internal int _count; internal int[] _nums; internal string[] _names; Dictionary<string, int> _byName; bool _dense;
        internal int[] _code; internal CharSet[] _sets; internal string[] _strings; internal int _regs; internal CharSet _first; internal int _lead = -1; internal bool _anchored;
        Runner _idle;
        protected Regex() { }
        public Regex(string pattern) : this(pattern, RegexOptions.None) { }
        public Regex(string pattern, RegexOptions options, TimeSpan matchTimeout) : this(pattern, options) { Check(matchTimeout); _limit = matchTimeout; }
        public Regex(string pattern, RegexOptions options) {
            if (pattern == null) throw new ArgumentNullException("pattern");
            if (options < 0 || ((int)options >> 10) != 0) throw new ArgumentOutOfRangeException("options");
            if ((options & RegexOptions.ECMAScript) != 0 && (options & ~(RegexOptions.ECMAScript | RegexOptions.IgnoreCase | RegexOptions.Multiline | RegexOptions.Compiled | RegexOptions.CultureInvariant)) != 0) throw new ArgumentOutOfRangeException("options");
            pattern_ = pattern; _options = options;
            Parser p = new Parser(pattern, options);
            Node root = p.Whole();
            _count = p.Nums.Count; _nums = p.Nums.ToArray(); _names = p.Names; _byName = p.ByName;
            _dense = _nums[_count - 1] == _count - 1;
            new Writer(this).Whole(root);
        }
        protected Regex(SerializationInfo info, StreamingContext context) : this(info.GetString("pattern"), (RegexOptions)info.GetInt32("options")) { }
        void ISerializable.GetObjectData(SerializationInfo si, StreamingContext context) { si.AddValue("pattern", pattern_); si.AddValue("options", (int)_options); }
        static void Check(TimeSpan t) { if (t != InfiniteMatchTimeout && (t <= TimeSpan.Zero || t.TotalMilliseconds > int.MaxValue - 1)) throw new ArgumentOutOfRangeException("matchTimeout"); }
        public RegexOptions Options { get { return _options; } }
        public TimeSpan MatchTimeout { get { return _limit; } }
        public bool RightToLeft { get { return (_options & RegexOptions.RightToLeft) != 0; } }
        public override string ToString() { return pattern_; }
        public string[] GetGroupNames() { return (string[])_names.Clone(); }
        public int[] GetGroupNumbers() { return (int[])_nums.Clone(); }
        internal int SlotOf(int n) { return _dense ? (n >= 0 && n < _count ? n : -1) : Array.IndexOf(_nums, n); }
        public string GroupNameFromNumber(int i) { int s = SlotOf(i); return s < 0 ? "" : _names[s]; }
        public int GroupNumberFromName(string name) {
            if (name == null) throw new ArgumentNullException("name");
            int n; if (_byName.TryGetValue(name, out n)) return n;
            if (name.Length == 0) return -1;
            n = 0; foreach (char c in name) { if (c > '9' || c < '0') return -1; n = n * 10 + c - '0'; }
            return SlotOf(n) >= 0 ? n : -1;
        }

        static readonly Dictionary<string, Regex> _cache = new Dictionary<string, Regex>(); static int _cacheSize = 15;
        public static int CacheSize { get { return _cacheSize; } set { if (value < 0) throw new ArgumentOutOfRangeException("value"); _cacheSize = value; } }
        static Regex Get(string p, RegexOptions o) {
            if (p == null) throw new ArgumentNullException("pattern");
            string k = (int)o + ":" + p; Regex r;
            lock (_cache) {
                if (_cache.TryGetValue(k, out r)) return r;
                r = new Regex(p, o);
                if (_cache.Count >= _cacheSize * 4) _cache.Clear();
                _cache[k] = r;
            }
            return r;
        }
        static Regex Get(string p, RegexOptions o, TimeSpan t) { Check(t); return Get(p, o); }

        // 실행기는 배열을 여럿 들고 있어 다시 쓴다. 다른 스레드가 쓰는 중이면 새로 만든다
        internal Match Run(string text, int from, int to, int start, bool bump) {
            if (bump) { if (RightToLeft) { if (start == from) return System.Text.RegularExpressions.Match.Empty; start--; } else { if (start == to) return System.Text.RegularExpressions.Match.Empty; start++; } }
            Runner r = System.Threading.Interlocked.Exchange(ref _idle, null) ?? new Runner(this);
            Match m = r.Scan(text, from, to, start, bump ? (RightToLeft ? start + 1 : start - 1) : start);
            _idle = r;
            return m;
        }
        int Start(string s) { if (s == null) throw new ArgumentNullException("input"); return RightToLeft ? s.Length : 0; }
        static void In(string s, int at) { if (s == null) throw new ArgumentNullException("input"); if (at < 0 || at > s.Length) throw new ArgumentOutOfRangeException("startat", "Start index cannot be less than 0 or greater than input length."); }
        public bool IsMatch(string input) { return Run(input, 0, input == null ? 0 : input.Length, Start(input), false).Success; }
        public bool IsMatch(string input, int startat) { In(input, startat); return Run(input, 0, input.Length, startat, false).Success; }
        public Match Match(string input) { int s = Start(input); return Run(input, 0, input.Length, s, false); }
        public Match Match(string input, int startat) { In(input, startat); return Run(input, 0, input.Length, startat, false); }
        public Match Match(string input, int beginning, int length) { if (input == null) throw new ArgumentNullException("input"); if (beginning < 0 || beginning > input.Length) throw new ArgumentOutOfRangeException("beginning"); if (length < 0 || length > input.Length - beginning) throw new ArgumentOutOfRangeException("length"); return Run(input, beginning, beginning + length, RightToLeft ? beginning + length : beginning, false); }
        public MatchCollection Matches(string input) { return new MatchCollection(Match(input)); }
        public MatchCollection Matches(string input, int startat) { return new MatchCollection(Match(input, startat)); }
        public string Replace(string input, string replacement) { return Replace(input, replacement, -1, Start(input)); }
        public string Replace(string input, string replacement, int count) { return Replace(input, replacement, count, Start(input)); }
        public string Replace(string input, string replacement, int count, int startat) { In(input, startat); if (replacement == null) throw new ArgumentNullException("replacement"); return Swap(input, new Replacement(this, replacement), null, count, startat); }
        public string Replace(string input, MatchEvaluator evaluator) { return Replace(input, evaluator, -1, Start(input)); }
        public string Replace(string input, MatchEvaluator evaluator, int count) { return Replace(input, evaluator, count, Start(input)); }
        public string Replace(string input, MatchEvaluator evaluator, int count, int startat) { In(input, startat); if (evaluator == null) throw new ArgumentNullException("evaluator"); return Swap(input, null, evaluator, count, startat); }
        string Swap(string s, Replacement r, MatchEvaluator f, int count, int at) {
            if (count < -1) throw new ArgumentOutOfRangeException("count", "Count cannot be less than -1.");
            if (count == 0) return s;
            Match m = Match(s, at);
            if (!m.Success) return s;
            StringBuilder b = new StringBuilder();
            if (!RightToLeft) {
                int p = 0;
                do { b.Append(s, p, m._index - p); p = m._index + m._length; if (f != null) b.Append(f(m)); else r.Put(b, m); if (--count == 0) break; m = m.NextMatch(); } while (m.Success);
                return b.Append(s, p, s.Length - p).ToString();
            }
            List<string> parts = new List<string>(); int q = s.Length;
            do { parts.Add(s.Substring(m._index + m._length, q - m._index - m._length)); q = m._index; if (f != null) parts.Add(f(m)); else { b.Length = 0; r.Put(b, m); parts.Add(b.ToString()); } if (--count == 0) break; m = m.NextMatch(); } while (m.Success);
            parts.Add(s.Substring(0, q)); parts.Reverse();
            return string.Concat(parts.ToArray());
        }
        public string[] Split(string input) { return Split(input, 0, Start(input)); }
        public string[] Split(string input, int count) { return Split(input, count, Start(input)); }
        public string[] Split(string input, int count, int startat) {
            In(input, startat);
            if (count < 0) throw new ArgumentOutOfRangeException("count", "Count cannot be less than -1.");
            if (count == 1) return new string[] { input };
            Match m = Match(input, startat);
            if (!m.Success) return new string[] { input };
            List<string> v = new List<string>(); int p = RightToLeft ? input.Length : 0;
            count--;
            for (; m.Success; m = m.NextMatch()) {
                if (RightToLeft) { v.Add(input.Substring(m._index + m._length, p - m._index - m._length)); p = m._index; } else { v.Add(input.Substring(p, m._index - p)); p = m._index + m._length; }
                for (int i = 1; i < _count; i++) { Group g = m.Groups[_nums[i]]; if (g.Success) v.Add(g.Value); }
                if (--count == 0) break;
            }
            v.Add(RightToLeft ? input.Substring(0, p) : input.Substring(p));
            if (RightToLeft) v.Reverse();
            return v.ToArray();
        }
        public static bool IsMatch(string input, string pattern) { return Get(pattern, 0).IsMatch(input); }
        public static bool IsMatch(string input, string pattern, RegexOptions options) { return Get(pattern, options).IsMatch(input); }
        public static bool IsMatch(string input, string pattern, RegexOptions options, TimeSpan matchTimeout) { return Get(pattern, options, matchTimeout).IsMatch(input); }
        public static Match Match(string input, string pattern) { return Get(pattern, 0).Match(input); }
        public static Match Match(string input, string pattern, RegexOptions options) { return Get(pattern, options).Match(input); }
        public static Match Match(string input, string pattern, RegexOptions options, TimeSpan matchTimeout) { return Get(pattern, options, matchTimeout).Match(input); }
        public static MatchCollection Matches(string input, string pattern) { return Get(pattern, 0).Matches(input); }
        public static MatchCollection Matches(string input, string pattern, RegexOptions options) { return Get(pattern, options).Matches(input); }
        public static MatchCollection Matches(string input, string pattern, RegexOptions options, TimeSpan matchTimeout) { return Get(pattern, options, matchTimeout).Matches(input); }
        public static string Replace(string input, string pattern, string replacement) { return Get(pattern, 0).Replace(input, replacement); }
        public static string Replace(string input, string pattern, string replacement, RegexOptions options) { return Get(pattern, options).Replace(input, replacement); }
        public static string Replace(string input, string pattern, string replacement, RegexOptions options, TimeSpan matchTimeout) { return Get(pattern, options, matchTimeout).Replace(input, replacement); }
        public static string Replace(string input, string pattern, MatchEvaluator evaluator) { return Get(pattern, 0).Replace(input, evaluator); }
        public static string Replace(string input, string pattern, MatchEvaluator evaluator, RegexOptions options) { return Get(pattern, options).Replace(input, evaluator); }
        public static string Replace(string input, string pattern, MatchEvaluator evaluator, RegexOptions options, TimeSpan matchTimeout) { return Get(pattern, options, matchTimeout).Replace(input, evaluator); }
        public static string[] Split(string input, string pattern) { return Get(pattern, 0).Split(input); }
        public static string[] Split(string input, string pattern, RegexOptions options) { return Get(pattern, options).Split(input); }
        public static string[] Split(string input, string pattern, RegexOptions options, TimeSpan matchTimeout) { return Get(pattern, options, matchTimeout).Split(input); }
        public static string Escape(string str) {
            if (str == null) throw new ArgumentNullException("str");
            StringBuilder b = new StringBuilder();
            foreach (char c in str) switch (c) {
                case '\n': b.Append("\\n"); break;
                case '\r': b.Append("\\r"); break;
                case '\t': b.Append("\\t"); break;
                case '\f': b.Append("\\f"); break;
                default: if ("\\*+?|{[()^$.# ".IndexOf(c) >= 0) b.Append('\\'); b.Append(c); break;
            }
            return b.ToString();
        }
        public static string Unescape(string str) { if (str == null) throw new ArgumentNullException("str"); return new Parser(str, 0).Unescape(); }
    }

    // 바꿔 넣을 글. $1, ${이름}, $&, $`, $', $+, $_, $$
    sealed class Replacement {
        List<string> _s = new List<string>(); List<int> _n = new List<int>(); Regex _r;
        internal Replacement(Regex r, string t) {
            _r = r; StringBuilder b = new StringBuilder();
            for (int i = 0; i < t.Length; i++) {
                if (t[i] != '$' || i + 1 == t.Length) { b.Append(t[i]); continue; }
                char c = t[i + 1]; int n = int.MinValue, end = i + 2;
                if (c == '$') { b.Append('$'); i++; continue; }
                if (c == '&') n = 0; else if (c == '`') n = -1; else if (c == '\'') n = -2; else if (c == '+') n = -3; else if (c == '_') n = -4;
                else if (c >= '0' && c <= '9') {
                    int v = 0; int j = i + 1;
                    // 가장 길게 읽되 그런 번호의 그룹이 있는 데까지만 받는다
                    if ((r._options & RegexOptions.ECMAScript) != 0) { for (; j < t.Length && t[j] >= '0' && t[j] <= '9'; j++) { v = v * 10 + t[j] - '0'; if (r.SlotOf(v) >= 0) { n = v; end = j + 1; } } }
                    else { for (; j < t.Length && t[j] >= '0' && t[j] <= '9' && v < 100000000; j++) v = v * 10 + t[j] - '0'; if (r.SlotOf(v) >= 0) { n = v; end = j; } }
                } else if (c == '{') {
                    int e = t.IndexOf('}', i);
                    if (e > i + 2) { int g = r.GroupNumberFromName(t.Substring(i + 2, e - i - 2)); if (g >= 0) { n = g; end = e + 1; } }
                }
                if (n == int.MinValue) { b.Append('$'); continue; }
                _s.Add(b.ToString()); _n.Add(n); b.Length = 0; i = end - 1;
            }
            _s.Add(b.ToString());
        }
        internal void Put(StringBuilder b, Match m) {
            for (int i = 0; i < _n.Count; i++) {
                b.Append(_s[i]); int n = _n[i];
                if (n >= 0) { int s = _r.SlotOf(n), k = m._counts[s]; if (k > 0) b.Append(m._text, m._groups[s][k * 2 - 2], m._groups[s][k * 2 - 1]); }
                else if (n == -1) b.Append(m._text, 0, m._index);
                else if (n == -2) b.Append(m._text, m._index + m._length, m._text.Length - m._index - m._length);
                else if (n == -4) b.Append(m._text);
                else for (int s = _r._count - 1; s >= 0; s--) if (m._counts[s] > 0) { int k = m._counts[s]; b.Append(m._text, m._groups[s][k * 2 - 2], m._groups[s][k * 2 - 1]); break; }
            }
            b.Append(_s[_n.Count]);
        }
    }

    // 글자 모음. 범위와 유니코드 갈래, 그리고 빼는 모음. 영문자 범위의 답은 미리 적어 둔다
    sealed class CharSet {
        List<char> _r = new List<char>(); List<int> _cat = new List<int>(); // 갈래는 30비트 묶음, 최상위 비트가 서면 "그 갈래가 아닌 것"
        internal bool Not; internal CharSet Minus; ulong _lo, _hi; bool _ready;
        internal static readonly int Letter = 0x1f, Word = 0x1f | 1 << 5 | 1 << 8 | 1 << 18, Digit = 1 << 8;
        internal const int Space = 1 << 30;
        internal CharSet Range(char a, char b) { _r.Add(a); _r.Add(b); return this; }
        internal CharSet Cat(int bits, bool not) { _cat.Add(not ? bits | int.MinValue : bits); return this; }
        internal void Add(CharSet s) { _r.AddRange(s._r); _cat.AddRange(s._cat); }
        internal bool Plain { get { return !Not && Minus == null; } }
        internal int One { get { return Plain && _cat.Count == 0 && _r.Count == 2 && _r[0] == _r[1] ? _r[0] : -1; } }
        internal void Lower() {
            for (int i = 0, n = _r.Count; i < n; i += 2) {
                char a = _r[i], b = _r[i + 1];
                if (a <= 'A' && b >= 'Z') { Range('a', 'z'); if (b < 0xc0) continue; a = (char)Math.Max(a, (char)0xc0); }
                if (b - a > 0x600) { Range(a, b); continue; } // 아주 넓은 범위는 소문자도 이미 품고 있다
                for (int c = a; c <= b; c++) { char l = char.ToLowerInvariant((char)c); if (l != c && !(l >= a && l <= b)) Range(l, l); }
            }
            if (Minus != null) Minus.Lower();
        }
        bool Slow(char c) {
            bool x = false;
            for (int i = 0; i < _r.Count && !x; i += 2) x = c >= _r[i] && c <= _r[i + 1];
            if (!x && _cat.Count > 0) {
                int bit = 1 << (int)char.GetUnicodeCategory(c);
                foreach (int k in _cat) {
                    bool y = (k & Space) != 0 ? char.IsWhiteSpace(c) : (k & bit) != 0;
                    if (y != k < 0) { x = true; break; }
                }
            }
            return x != Not && (Minus == null || !Minus.Slow(c));
        }
        internal bool Has(char c) {
            if (c >= 128) return Slow(c);
            if (!_ready) { for (int i = 0; i < 128; i++) if (Slow((char)i)) { if (i < 64) _lo |= 1UL << i; else _hi |= 1UL << i - 64; } _ready = true; }
            return ((c < 64 ? _lo : _hi) >> (c & 63) & 1) != 0;
        }
    }

    enum N { Empty, Never, Str, Set, Assert, Cat, Alt, Loop, Group, Ref, Atomic, Look, Cond, CondLook }
    sealed class Node {
        internal N K; internal string S; internal CharSet C; internal int A, B, Min, Max; internal bool Lazy, Not, Back, Fold; internal List<Node> V;
        internal Node(N k) { K = k; }
        internal Node(N k, params Node[] v) { K = k; V = new List<Node>(v); }
    }

    sealed class Parser {
        string p; int at; RegexOptions o; Stack<RegexOptions> keep = new Stack<RegexOptions>();
        internal List<int> Nums = new List<int>(); internal string[] Names; internal Dictionary<string, int> ByName = new Dictionary<string, int>(); int auto = 1;
        internal Parser(string s, RegexOptions options) { p = s; o = options; }
        Exception Bad(string m) { return new ArgumentException("parsing \"" + p + "\" - " + m); }
        bool Is(RegexOptions x) { return (o & x) != 0; }
        static bool WordChar(char c) { return char.IsLetterOrDigit(c) || c == '_' || char.GetUnicodeCategory(c) == UnicodeCategory.ConnectorPunctuation || char.GetUnicodeCategory(c) == UnicodeCategory.NonSpacingMark; }

        // 그룹의 번호를 먼저 다 매긴다. 뒤에 나올 그룹을 앞에서 가리킬 수 있고, 이름 붙은 그룹은 이름 없는 것 뒤에 온다
        void Number() {
            List<string> names = new List<string>(); SortedSet nums = new SortedSet(); nums.Add(0); RegexOptions o0 = o; Stack<RegexOptions> st = new Stack<RegexOptions>(); int n = 1;
            List<int> plain = new List<int>();
            for (int i = 0; i < p.Length; i++) {
                char c = p[i];
                if (c == '\\') { i++; continue; }
                if (c == '#' && Is(RegexOptions.IgnorePatternWhitespace)) { while (i < p.Length && p[i] != '\n') i++; continue; }
                if (c == '[') { i++; if (i < p.Length && p[i] == '^') i++; if (i < p.Length && p[i] == ']') i++; int d = 1; for (; i < p.Length; i++) { if (p[i] == '\\') i++; else if (p[i] == '[' && i + 1 < p.Length && p[i + 1] == ':' ) { int e = p.IndexOf(":]", i + 2, StringComparison.Ordinal); if (e > 0) i = e + 1; } else if (p[i] == '[' && p[i - 1] == '-') { d++; if (i + 1 < p.Length && p[i + 1] == '^') i++; if (i + 1 < p.Length && p[i + 1] == ']') i++; } else if (p[i] == ']' && --d == 0) break; } continue; }
                if (c == ')') { if (st.Count > 0) o = st.Pop(); continue; }
                if (c != '(') continue;
                if (i + 1 < p.Length && p[i + 1] == '?') {
                    if (i + 2 < p.Length && p[i + 2] == '#') { while (i < p.Length && p[i] != ')') i++; continue; }
                    st.Push(o);
                    if (i + 3 < p.Length && (p[i + 2] == '<' || p[i + 2] == '\'') && p[i + 3] != '=' && p[i + 3] != '!') {
                        int j = i + 3; while (j < p.Length && WordChar(p[j])) j++;
                        string s = p.Substring(i + 3, j - i - 3); int k;
                        if (s.Length > 0) if (s[0] >= '0' && s[0] <= '9') { if (int.TryParse(s, out k)) nums.Add(k); } else if (!names.Contains(s)) names.Add(s);
                    } else if (i + 2 < p.Length && p[i + 2] == '(') { st.Push(o); i += 2; if (i + 1 < p.Length && p[i + 1] == '?') i--; }
                    else { int j = i + 2; bool on = true; RegexOptions x = o; for (; j < p.Length; j++) { if (p[j] == '-') on = false; else if (p[j] == '+') on = true; else { RegexOptions f = Flag(p[j]); if (f == 0) break; if (on) x |= f; else x &= ~f; } } if (j < p.Length && p[j] == ':') o = x; else if (j < p.Length && p[j] == ')') { st.Pop(); o = x; i = j; } }
                } else { st.Push(o); if (!Is(RegexOptions.ExplicitCapture)) plain.Add(n++); }
            }
            foreach (int k in plain) nums.Add(k);
            n = 1;
            foreach (string s in names) { while (nums.Has(n)) n++; ByName[s] = n; nums.Add(n); }
            Nums = nums.V; Names = new string[Nums.Count];
            for (int i = 0; i < Names.Length; i++) { Names[i] = Nums[i].ToString(CultureInfo.InvariantCulture); foreach (string s in names) if (ByName[s] == Nums[i]) Names[i] = s; }
            foreach (string s in Names) if (!ByName.ContainsKey(s)) ByName[s] = int.Parse(s);
            o = o0;
        }
        sealed class SortedSet { internal List<int> V = new List<int>(); internal void Add(int n) { int i = V.BinarySearch(n); if (i < 0) V.Insert(~i, n); } internal bool Has(int n) { return V.BinarySearch(n) >= 0; } }
        static RegexOptions Flag(char c) { switch (char.ToLowerInvariant(c)) { case 'i': return RegexOptions.IgnoreCase; case 'm': return RegexOptions.Multiline; case 'n': return RegexOptions.ExplicitCapture; case 's': return RegexOptions.Singleline; case 'x': return RegexOptions.IgnorePatternWhitespace; default: return 0; } }

        internal Node Whole() {
            Number();
            Node n = Alternation();
            if (at < p.Length) throw Bad("Too many )'s.");
            Node g = new Node(N.Group, n); g.A = 0; g.B = -1;
            return g;
        }
        Node Alternation() {
            List<Node> alts = new List<Node>(); List<Node> v = new List<Node>();
            for (;;) {
                Blank();
                if (at >= p.Length || p[at] == ')') break;
                if (p[at] == '|') { at++; alts.Add(Seq(v)); v = new List<Node>(); continue; }
                Node n = Atom();
                if (n == null) continue;
                Blank();
                n = Times(n);
                // 낱글자를 이어 한 덩어리로
                Node last = v.Count > 0 ? v[v.Count - 1] : null;
                if (n.K == N.Str && last != null && last.K == N.Str && last.Fold == n.Fold && last.Back == n.Back && !Repeats()) last.S = n.Back ? n.S + last.S : last.S + n.S;
                else v.Add(n);
            }
            if (alts.Count == 0) return Seq(v);
            alts.Add(Seq(v));
            Node a = new Node(N.Alt); a.V = alts; return a;
        }
        bool Repeats() { return false; }
        Node Seq(List<Node> v) { if (v.Count == 1) return v[0]; if (v.Count == 0) return new Node(N.Empty); if (Is(RegexOptions.RightToLeft)) v.Reverse(); Node n = new Node(N.Cat); n.V = v; return n; }
        void Blank() {
            for (;;) {
                if (Is(RegexOptions.IgnorePatternWhitespace)) while (at < p.Length && (char.IsWhiteSpace(p[at]))) at++;
                if (Is(RegexOptions.IgnorePatternWhitespace) && at < p.Length && p[at] == '#') { while (at < p.Length && p[at] != '\n') at++; }
                else if (at + 2 < p.Length && p[at] == '(' && p[at + 1] == '?' && p[at + 2] == '#') { while (at < p.Length && p[at] != ')') at++; if (at >= p.Length) throw Bad("Unterminated (?#...) comment."); at++; }
                else return;
            }
        }
        bool Braces() { int i = at + 1, s = i; while (i < p.Length && p[i] >= '0' && p[i] <= '9') i++; if (i == s) return false; if (i < p.Length && p[i] == ',') { i++; while (i < p.Length && p[i] >= '0' && p[i] <= '9') i++; } return i < p.Length && p[i] == '}'; }
        int Digits() { long n = 0; int s = at; while (at < p.Length && p[at] >= '0' && p[at] <= '9') { n = n * 10 + p[at++] - '0'; if (n > int.MaxValue) throw Bad("Capture group numbers must be less than or equal to Int32.MaxValue."); } return at == s ? -1 : (int)n; }
        Node Times(Node n) {
            while (at < p.Length) {
                char c = p[at]; int a, b;
                if (c == '*') { a = 0; b = int.MaxValue; at++; } else if (c == '+') { a = 1; b = int.MaxValue; at++; } else if (c == '?') { a = 0; b = 1; at++; }
                else if (c == '{' && Braces()) { at++; a = Digits(); b = a; if (p[at] == ',') { at++; b = Digits(); if (b < 0) b = int.MaxValue; } at++; if (a > b) throw Bad("Illegal {x,y} with x > y."); }
                else break;
                if (looped) throw Bad("Nested quantifier " + c + ".");
                Blank();
                bool lazy = at < p.Length && p[at] == '?'; if (lazy) at++;
                Node l = new Node(N.Loop, n); l.Min = a; l.Max = b; l.Lazy = lazy; n = l;
                Blank();
                if (at < p.Length && (p[at] == '*' || p[at] == '+' || p[at] == '?' || p[at] == '{' && Braces())) throw Bad("Nested quantifier " + p[at] + ".");
                break;
            }
            return n;
        }
        bool looped = false;
        Node Ch(char c) {
            if (Is(RegexOptions.IgnoreCase)) { char l = char.ToLowerInvariant(c); if (l != c || char.ToUpperInvariant(c) != c) return Put(new Node(N.Str) { S = l.ToString(), Fold = true }); }
            return Put(new Node(N.Str) { S = c.ToString() });
        }
        Node Put(Node n) { n.Back = Is(RegexOptions.RightToLeft); return n; }
        Node Set(CharSet s) { if (Is(RegexOptions.IgnoreCase)) s.Lower(); return Put(new Node(N.Set) { C = s, Fold = Is(RegexOptions.IgnoreCase) }); }
        static Node Mark(char c) { return new Node(N.Assert) { A = c }; }
        Node Atom() {
            char c = p[at++];
            switch (c) {
                case '^': return Mark(Is(RegexOptions.Multiline) ? '^' : 'A');
                case '$': return Mark(Is(RegexOptions.Multiline) ? '$' : 'Z');
                case '.': return Set(Is(RegexOptions.Singleline) ? new CharSet().Range('\0', '\uffff') : new CharSet { Not = true }.Range('\n', '\n'));
                case '[': { CharSet s = Class(Is(RegexOptions.IgnoreCase)); int one = s.One; if (one >= 0) return Ch((char)one); return Set(s); }
                case '(': return Paren();
                case '*': case '+': case '?': throw Bad("Quantifier {x,y} following nothing.");
                case '{': at--; if (Braces()) throw Bad("Quantifier {x,y} following nothing."); at++; return Ch('{');
                case '\\': return Slash();
                default: return Ch(c);
            }
        }
        Node Paren() {
            RegexOptions was = o;
            Node r;
            if (at >= p.Length || p[at] != '?' || at + 1 < p.Length && p[at + 1] == ')') {
                if (at < p.Length && p[at] == '?') throw Bad("Unrecognized grouping construct.");
                if (Is(RegexOptions.ExplicitCapture)) r = Alternation(); else { int n = auto++; r = new Node(N.Group, Alternation()); r.A = n; r.B = -1; }
                return Close(r, was);
            }
            at++;
            if (at >= p.Length) throw Bad("Unrecognized grouping construct.");
            char c = p[at++];
            switch (c) {
                case ':': return Close(Alternation(), was);
                case '=': case '!': o &= ~RegexOptions.RightToLeft; r = new Node(N.Look, Alternation()); r.Not = c == '!'; return Close(r, was);
                case '>': return Close(new Node(N.Atomic, Alternation()), was);
                case '\'': case '<': {
                    if (at >= p.Length) throw Bad("Unrecognized grouping construct.");
                    if (c == '<' && (p[at] == '=' || p[at] == '!')) { bool not = p[at++] == '!'; o |= RegexOptions.RightToLeft; r = new Node(N.Look, Alternation()); r.Not = not; return Close(r, was); }
                    char end = c == '<' ? '>' : '\''; int a = -1, b = -1;
                    if (p[at] != '-') { a = Named(true); }
                    if (at < p.Length && p[at] == '-') { at++; b = Named(false); }
                    if (at >= p.Length) throw Bad("Unrecognized grouping construct.");
                    if (p[at] != end) throw Bad("Invalid group name: Group names must begin with a word character.");
                    at++;
                    r = new Node(N.Group, Alternation()); r.A = a; r.B = b; return Close(r, was);
                }
                case '(': {
                    // (?(1)예|아니오), (?(이름)예|아니오), (?(식)예|아니오)
                    int s = at, g = -1; while (at < p.Length && WordChar(p[at])) at++;
                    if (at < p.Length && p[at] == ')' && at > s) {
                        string name = p.Substring(s, at - s);
                        if (name[0] >= '0' && name[0] <= '9') { int k; if (!int.TryParse(name, out k)) throw Bad("Malformed (?(...)|...)."); if (Nums.BinarySearch(k) < 0) throw Bad("(?(" + name + ") ) reference to undefined group."); g = k; } else { int k; if (ByName.TryGetValue(name, out k)) g = k; }
                    }
                    Node test = null;
                    if (g >= 0) at++; else {
                        at = s; if (at < p.Length && p[at] == '?' && at + 1 < p.Length) { at--; RegexOptions w = o; at++; test = Paren2(w); } else { RegexOptions w = o; o = o & ~RegexOptions.RightToLeft; test = Close(Alternation(), w); }
                    }
                    Node yn = Alternation(); Node yes = yn, no = null;
                    if (yn.K == N.Alt) { if (yn.V.Count > 2) throw Bad("Too many | in (?()|)."); yes = yn.V[0]; no = yn.V[1]; }
                    r = new Node(g >= 0 ? N.Cond : N.CondLook, yes, no ?? new Node(N.Empty)); r.A = g; if (test != null) r.V.Add(test);
                    return Close(r, was);
                }
                default: {
                    at--; bool on = true; RegexOptions x = o;
                    for (; at < p.Length; at++) { char d = p[at]; if (d == '-') on = false; else if (d == '+') on = true; else { RegexOptions f = Flag(d); if (f == 0) break; if (on) x |= f; else x &= ~f; } }
                    if (at >= p.Length) throw Bad("Unrecognized grouping construct.");
                    if (p[at] == ')') { at++; o = x; return null; }
                    if (p[at] != ':') throw Bad("Unrecognized grouping construct.");
                    at++; o = x; return Close(Alternation(), was);
                }
            }
        }
        Node Paren2(RegexOptions w) { Node n = Paren(); o = w; return n; }
        Node Close(Node n, RegexOptions was) { if (at >= p.Length) throw Bad("Not enough )'s."); at++; o = was; return n; }
        int Named(bool define) {
            int s = at; while (at < p.Length && WordChar(p[at])) at++;
            if (s == at) throw Bad("Invalid group name: Group names must begin with a word character.");
            string n = p.Substring(s, at - s); int k;
            if (n[0] >= '0' && n[0] <= '9') { if (!int.TryParse(n, out k)) throw Bad("Invalid group name: Group names must begin with a word character."); if (define && k == 0) throw Bad("Capture number cannot be zero."); if (Nums.BinarySearch(k) < 0) throw Bad("Reference to undefined group number " + n + "."); return k; }
            if (!ByName.TryGetValue(n, out k)) throw Bad("Reference to undefined group name " + n + ".");
            return k;
        }
        Node Ref(int n) { return Put(new Node(N.Ref) { A = n, Fold = Is(RegexOptions.IgnoreCase) }); }
        CharSet Kind(char c) {
            bool e = Is(RegexOptions.ECMAScript); CharSet s = new CharSet();
            switch (c) {
                case 'd': return e ? s.Range('0', '9') : s.Cat(CharSet.Digit, false);
                case 'D': if (e) { s.Not = true; return s.Range('0', '9'); } return s.Cat(CharSet.Digit, true);
                case 's': return e ? s.Range('\t', '\r').Range(' ', ' ') : s.Cat(CharSet.Space, false);
                case 'S': if (e) { s.Not = true; return s.Range('\t', '\r').Range(' ', ' '); } return s.Cat(CharSet.Space, true);
                case 'w': return e ? s.Range('0', '9').Range('A', 'Z').Range('_', '_').Range('a', 'z') : s.Cat(CharSet.Word, false);
                case 'W': if (e) { s.Not = true; return s.Range('0', '9').Range('A', 'Z').Range('_', '_').Range('a', 'z'); } return s.Cat(CharSet.Word, true);
                case 'p': case 'P': return Property(c == 'P');
                default: return null;
            }
        }
        const string Cats = "Lu Ll Lt Lm Lo Mn Mc Me Nd Nl No Zs Zl Zp Cc Cf Cs Co Pc Pd Ps Pe Pi Pf Po Sm Sc Sk So Cn ";
        const string Blocks = "BasicLatin 0000 007F Latin-1Supplement 0080 00FF LatinExtended-A 0100 017F LatinExtended-B 0180 024F IPAExtensions 0250 02AF CombiningDiacriticalMarks 0300 036F Greek 0370 03FF GreekandCoptic 0370 03FF Cyrillic 0400 04FF CyrillicSupplement 0500 052F Armenian 0530 058F Hebrew 0590 05FF Arabic 0600 06FF Syriac 0700 074F Thaana 0780 07BF Devanagari 0900 097F Bengali 0980 09FF Tamil 0B80 0BFF Thai 0E00 0E7F Lao 0E80 0EFF Tibetan 0F00 0FFF Myanmar 1000 109F Georgian 10A0 10FF HangulJamo 1100 11FF Ethiopic 1200 137F Khmer 1780 17FF Mongolian 1800 18AF PhoneticExtensions 1D00 1D7F LatinExtendedAdditional 1E00 1EFF GreekExtended 1F00 1FFF GeneralPunctuation 2000 206F SuperscriptsandSubscripts 2070 209F CurrencySymbols 20A0 20CF LetterlikeSymbols 2100 214F NumberForms 2150 218F Arrows 2190 21FF MathematicalOperators 2200 22FF MiscellaneousTechnical 2300 23FF BoxDrawing 2500 257F BlockElements 2580 259F GeometricShapes 25A0 25FF MiscellaneousSymbols 2600 26FF Dingbats 2700 27BF CJKRadicalsSupplement 2E80 2EFF CJKSymbolsandPunctuation 3000 303F Hiragana 3040 309F Katakana 30A0 30FF Bopomofo 3100 312F HangulCompatibilityJamo 3130 318F CJKUnifiedIdeographsExtensionA 3400 4DBF CJKUnifiedIdeographs 4E00 9FFF HangulSyllables AC00 D7AF HighSurrogates D800 DB7F HighPrivateUseSurrogates DB80 DBFF LowSurrogates DC00 DFFF PrivateUse E000 F8FF PrivateUseArea E000 F8FF CJKCompatibilityIdeographs F900 FAFF AlphabeticPresentationForms FB00 FB4F ArabicPresentationForms-A FB50 FDFF CombiningHalfMarks FE20 FE2F CJKCompatibilityForms FE30 FE4F SmallFormVariants FE50 FE6F ArabicPresentationForms-B FE70 FEFF HalfwidthandFullwidthForms FF00 FFEF Specials FFF0 FFFF ";
        CharSet Property(bool not) {
            if (at >= p.Length || p[at] != '{') throw Bad(at + 1 >= p.Length ? "Incomplete \\p{X} character escape." : "Malformed \\p{X} character escape.");
            int e = p.IndexOf('}', at); if (e < 0) throw Bad("Incomplete \\p{X} character escape.");
            string n = p.Substring(at + 1, e - at - 1); at = e + 1; CharSet s = new CharSet();
            int i, bits = 0;
            if (n.Length == 2 && (i = Cats.IndexOf(n + " ", StringComparison.Ordinal)) >= 0) bits = 1 << i / 3;
            else if (n.Length == 1) for (i = 0; i < 30; i++) if (Cats[i * 3] == n[0]) bits |= 1 << i;
            if (bits != 0) return s.Cat(bits, not);
            if (n.StartsWith("Is", StringComparison.Ordinal) && (i = (" " + Blocks).IndexOf(" " + n.Substring(2) + " ", StringComparison.Ordinal)) >= 0) { i += n.Length - 1; s.Not = not; return s.Range((char)Convert.ToInt32(Blocks.Substring(i, 4), 16), (char)Convert.ToInt32(Blocks.Substring(i + 5, 4), 16)); }
            throw Bad("Unknown property '" + n + "'.");
        }
        Node Slash() {
            if (at >= p.Length) throw Bad("Illegal \\ at end of pattern.");
            char c = p[at];
            switch (c) {
                case 'b': case 'B': at++; return Mark(Is(RegexOptions.ECMAScript) ? (c == 'b' ? 'e' : 'E') : c);
                case 'A': case 'G': case 'Z': case 'z': at++; return Mark(c);
                case 'd': case 'D': case 's': case 'S': case 'w': case 'W': case 'p': case 'P': at++; return Set(Kind(c));
                case 'k': {
                    if (at + 1 >= p.Length || p[at + 1] != '<' && p[at + 1] != '\'') throw Bad("Malformed \\k<...> named back reference.");
                    char end = p[at + 1] == '<' ? '>' : '\''; at += 2; int s = at; while (at < p.Length && WordChar(p[at])) at++;
                    if (at >= p.Length || p[at] != end || at == s) throw Bad("Malformed \\k<...> named back reference.");
                    int e = at; at = s; int g = Named(false); at = e + 1; return Ref(g);
                }
                case '<': case '\'': {
                    int s = at + 1, e = s; while (e < p.Length && WordChar(p[e])) e++;
                    if (e < p.Length && e > s && p[e] == (c == '<' ? '>' : '\'')) { int k; string n = p.Substring(s, e - s); if (ByName.TryGetValue(n, out k)) { at = e + 1; return Ref(k); } }
                    break;
                }
            }
            if (c >= '1' && c <= '9') {
                int s = at, n = Digits();
                if (Is(RegexOptions.ECMAScript)) { at = s; int best = -1, end = s, v = 0; for (int i = s; i < p.Length && p[i] >= '0' && p[i] <= '9' && v < 100000; i++) { v = v * 10 + p[i] - '0'; if (Nums.BinarySearch(v) >= 0) { best = v; end = i + 1; } } if (best > 0) { at = end; return Ref(best); } }
                else { if (Nums.BinarySearch(n) >= 0) return Ref(n); if (n <= 9) throw Bad("Reference to undefined group number " + n + "."); }
                at = s;
            }
            return Ch(Escaped());
        }
        // \ 뒤의 글자 하나를 나타내는 것들
        char Escaped() {
            char c = p[at++];
            if (c >= '0' && c <= '7') { at--; int n = 0; for (int i = 0; i < 3 && at < p.Length && p[at] >= '0' && p[at] <= '7'; i++) { n = n * 8 + p[at++] - '0'; if (Is(RegexOptions.ECMAScript) && n >= 0x20) break; } return (char)(n & 0xff); }
            switch (c) {
                case 'x': return Hex(2);
                case 'u': return Hex(4);
                case 'a': return '\a'; case 'b': return '\b'; case 'e': return '\x1b'; case 'f': return '\f'; case 'n': return '\n'; case 'r': return '\r'; case 't': return '\t'; case 'v': return '\v';
                case 'c': { if (at >= p.Length) throw Bad("Missing control character."); char d = char.ToUpperInvariant(p[at++]); if (d < '@' || d > '_') throw Bad("Unrecognized control character."); return (char)(d - '@'); }
                default: if (!Is(RegexOptions.ECMAScript) && WordChar(c)) throw Bad("Unrecognized escape sequence \\" + c + "."); return c;
            }
        }
        char Hex(int n) { int v = 0; if (at + n > p.Length) throw Bad("Insufficient hexadecimal digits."); while (n-- > 0) { int d = "0123456789abcdef".IndexOf(char.ToLowerInvariant(p[at++])); if (d < 0) throw Bad("Insufficient hexadecimal digits."); v = v * 16 + d; } return (char)v; }
        CharSet Class(bool fold) {
            CharSet s = new CharSet(); bool first = true;
            if (at < p.Length && p[at] == '^') { s.Not = true; at++; if (Is(RegexOptions.ECMAScript) && at < p.Length && p[at] == ']') first = false; }
            for (; ; first = false) {
                if (at >= p.Length) throw Bad("Unterminated [] set.");
                char c = p[at++]; bool lit = false;
                if (c == ']' && !first) return s;
                if (c == '\\') {
                    if (at >= p.Length) throw Bad("Illegal \\ at end of pattern.");
                    char d = p[at];
                    if ("dDsSwWpP".IndexOf(d) >= 0) {
                        at++; CharSet k = Kind(d);
                        if (k.Not) { k = Flip(d, k); }
                        if (at + 1 < p.Length && p[at] == '-' && p[at + 1] != ']' && p[at + 1] != '[') throw Bad("Cannot include class \\" + d + " in character range.");
                        s.Add(k); continue;
                    }
                    if (d == '-') { at++; s.Range('-', '-'); continue; }
                    c = Escaped(); lit = true;
                } else if (c == '[' && at < p.Length && p[at] == ':') { int e = p.IndexOf(":]", at + 1, StringComparison.Ordinal); if (e > 0) { at = e + 2; continue; } }
                if (!lit && c == '-' && !first && at < p.Length && p[at] == '[') { at++; s.Minus = Class(fold); if (at < p.Length && p[at] != ']') throw Bad("A subtraction must be the last element in a character class."); continue; }
                if (at + 1 < p.Length && p[at] == '-' && p[at + 1] != ']') {
                    if (p[at + 1] == '[') { s.Range(c, c); continue; }
                    at++; char b = p[at++];
                    if (b == '\\') { if (at < p.Length && "dDsSwWpP".IndexOf(p[at]) >= 0) throw Bad("Cannot include class \\" + p[at] + " in character range."); if (at < p.Length && p[at] == '-') { at++; b = '-'; } else b = Escaped(); }
                    if (c > b) throw Bad("[x-y] range in reverse order.");
                    s.Range(c, b);
                } else s.Range(c, c);
            }
        }
        // 묶음 안의 "숫자가 아닌 것" 따위를 뒤집지 않은 범위로 편다(ECMAScript와 \P{Is..}에서만)
        static CharSet Flip(char d, CharSet k) { CharSet s = new CharSet(); int from = -1; for (int c = 0; c <= 0x10000; c++) { bool x = c < 0x10000 && k.Has((char)c); if (x && from < 0) from = c; if (!x && from >= 0) { s.Range((char)from, (char)(c - 1)); from = -1; } } return s; }
        internal string Unescape() { int i = p.IndexOf('\\'); if (i < 0) return p; StringBuilder b = new StringBuilder(); while (at < p.Length) { if (p[at] != '\\') { b.Append(p[at++]); continue; } at++; if (at >= p.Length) throw Bad("Illegal \\ at end of pattern."); b.Append(Escaped()); } return b.ToString(); }
    }

    // 명령: 번호 하나와 값 몇 개. 방향이 거꾸로면 번호에 Back을 더한다
    static class Op { internal const int Stop = 0, Str = 1, Set = 2, Assert = 3, Jump = 4, Fork = 5, Zero = 6, Loop = 7, Save = 8, Cap = 9, Ref = 10, Hold = 11, Cut = 12, Never = 13, Many = 14, HasCap = 15, Look = 16, LookEnd = 17, NotEnd = 18, Back = 64, Fold = 128, Lazy = 256; }
    sealed class Writer {
        Regex r; List<int> c = new List<int>(); List<CharSet> sets = new List<CharSet>(); List<string> strs = new List<string>(); int regs;
        internal Writer(Regex x) { r = x; }
        internal void Whole(Node n) {
            Go(n); c.Add(Op.Stop);
            r._code = c.ToArray(); r._sets = sets.ToArray(); r._strings = strs.ToArray(); r._regs = regs;
            if (!r.RightToLeft) {
                Node f = n; while (f.K == N.Group || f.K == N.Cat || f.K == N.Atomic) f = f.V[0];
                r._anchored = f.K == N.Assert && (f.A == 'A' || f.A == 'G');
                if (f.K == N.Str && !f.Fold && !f.Back) r._lead = f.S[0];
                else { CharSet s = new CharSet(); if (First(n, s)) r._first = s; }
            }
        }
        // 맞는 글의 첫 글자가 될 수 있는 것을 모은다. 빈 글도 맞을 수 있으면 거짓
        static bool First(Node n, CharSet s) {
            switch (n.K) {
                case N.Str: if (n.Back) return false; { char a = n.S[0]; s.Range(a, a); if (n.Fold) { char u = char.ToUpperInvariant(a); s.Range(u, u); if (a > 127 || a == 'k' || a == 's' || a == 'i') return false; } return true; }
                case N.Set: if (n.Back || n.Fold || !n.C.Plain) return false; s.Add(n.C); return true;
                case N.Cat: foreach (Node x in n.V) { if (x.K == N.Assert || x.K == N.Look) continue; return First(x, s); } return false;
                case N.Alt: foreach (Node x in n.V) if (!First(x, s)) return false; return true;
                case N.Loop: return n.Min > 0 && First(n.V[0], s);
                case N.Group: case N.Atomic: return First(n.V[0], s);
                case N.Never: return true;
                default: return false;
            }
        }
        int SetOf(CharSet s) { sets.Add(s); return sets.Count - 1; }
        int Bits(Node n) { return (n.Back ? Op.Back : 0) | (n.Fold ? Op.Fold : 0); }
        void Go(Node n) {
            switch (n.K) {
                case N.Empty: break;
                case N.Never: c.Add(Op.Never); break;
                case N.Str: strs.Add(n.S); c.Add(Op.Str | Bits(n)); c.Add(strs.Count - 1); break;
                case N.Set: c.Add(Op.Set | Bits(n)); c.Add(SetOf(n.C)); break;
                case N.Assert: c.Add(Op.Assert); c.Add(n.A); break;
                case N.Cat: foreach (Node x in n.V) Go(x); break;
                case N.Alt: {
                    List<int> ends = new List<int>();
                    for (int i = 0; i < n.V.Count; i++) {
                        if (i == n.V.Count - 1) { Go(n.V[i]); break; }
                        c.Add(Op.Fork); int f = c.Count; c.Add(0); Go(n.V[i]); c.Add(Op.Jump); ends.Add(c.Count); c.Add(0); c[f] = c.Count;
                    }
                    foreach (int e in ends) c[e] = c.Count;
                    break;
                }
                case N.Loop: {
                    Node x = n.V[0];
                    if (n.Max == 0) break;
                    if (n.Min == 1 && n.Max == 1) { Go(x); break; }
                    if (x.K == N.Set || x.K == N.Str && x.S.Length == 1) {
                        // 글자 하나의 되풀이가 가장 흔하다. 한 명령으로 달린다
                        CharSet s = x.C ?? new CharSet().Range(x.S[0], x.S[0]);
                        c.Add(Op.Many | Bits(x) | (n.Lazy ? Op.Lazy : 0)); c.Add(SetOf(s)); c.Add(n.Min); c.Add(n.Max); break;
                    }
                    if (n.Min == 0 && n.Max == 1) {
                        if (n.Lazy) { c.Add(Op.Fork); int f = c.Count; c.Add(0); c.Add(Op.Jump); int j = c.Count; c.Add(0); c[f] = c.Count; Go(x); c[j] = c.Count; }
                        else { c.Add(Op.Fork); int f = c.Count; c.Add(0); Go(x); c[f] = c.Count; }
                        break;
                    }
                    int g = regs; regs += 2;
                    c.Add(Op.Zero); c.Add(g); int top = c.Count;
                    c.Add(Op.Loop | (n.Lazy ? Op.Lazy : 0)); c.Add(g); c.Add(n.Min); c.Add(n.Max); int exit = c.Count; c.Add(0);
                    Go(x); c.Add(Op.Jump); c.Add(top); c[exit] = c.Count;
                    break;
                }
                case N.Group: {
                    bool back = false; int g = regs++;
                    c.Add(Op.Save); c.Add(g); Go(n.V[0]);
                    c.Add(Op.Cap | (back ? Op.Back : 0)); c.Add(n.A < 0 ? -1 : r.SlotOf(n.A)); c.Add(n.B < 0 ? -1 : r.SlotOf(n.B)); c.Add(g);
                    break;
                }
                case N.Ref: c.Add(Op.Ref | Bits(n)); c.Add(r.SlotOf(n.A)); break;
                case N.Atomic: { int g = regs; regs += 2; c.Add(Op.Hold); c.Add(g); Go(n.V[0]); c.Add(Op.Cut); c.Add(g); break; }
                case N.Look: {
                    int g = regs; regs += 2;
                    c.Add(Op.Look); c.Add(g); int f = c.Count; c.Add(n.Not ? 0 : -1); Go(n.V[0]); c.Add(n.Not ? Op.NotEnd : Op.LookEnd); c.Add(g);
                    if (n.Not) c[f] = c.Count;
                    break;
                }
                case N.Cond: { c.Add(Op.HasCap); c.Add(r.SlotOf(n.A)); int f = c.Count; c.Add(0); Go(n.V[0]); c.Add(Op.Jump); int j = c.Count; c.Add(0); c[f] = c.Count; Go(n.V[1]); c[j] = c.Count; break; }
                case N.CondLook: {
                    int g = regs; regs += 2;
                    c.Add(Op.Look); c.Add(g); int f = c.Count; c.Add(0); Go(n.V[2]); c.Add(Op.LookEnd); c.Add(g); Go(n.V[0]); c.Add(Op.Jump); int j = c.Count; c.Add(0); c[f] = c.Count; Go(n.V[1]); c[j] = c.Count; break;
                }
            }
        }
    }

    // 되돌아가기 더미의 한 칸은 넷이다: (돌아갈 명령, 자리, 잡은 기록의 길이, 남은 되풀이). 명령이 음수면 레지스터를 되돌리는 칸이다
    sealed class Runner {
        Regex r; int[] c; int[] st = new int[256]; int sp; int[] log = new int[64]; int lp; int[] reg; string t; int lo, hi, g;
        internal Runner(Regex x) { r = x; c = x._code; reg = new int[x._regs]; }
        void Push(int pc, int pos, int n, int m) { if (sp + 4 > st.Length) { int[] b = new int[st.Length * 2]; Array.Copy(st, 0, b, 0, sp); st = b; } st[sp] = pc; st[sp + 1] = pos; st[sp + 2] = n; st[sp + 3] = m; sp += 4; }
        void Put(int i, int v) { Push(-1, i, reg[i], 0); reg[i] = v; }
        void Note(int slot, int a, int b) { if (lp + 3 > log.Length) { int[] x = new int[log.Length * 2]; Array.Copy(log, 0, x, 0, lp); log = x; } log[lp] = slot; log[lp + 1] = a; log[lp + 2] = b; lp += 3; }
        // 그룹의 마지막으로 잡힌 자리. 균형 그룹이 꺼낸 것(~번호)만큼 건너뛴다
        int Last(int slot) { int skip = 0; for (int i = lp - 3; i >= 0; i -= 3) { if (log[i] == slot) { if (skip == 0) return i; skip--; } else if (log[i] == ~slot) skip++; } return -1; }
        static bool Word(char x) { return x < 128 ? x >= 'a' && x <= 'z' || x >= 'A' && x <= 'Z' || x >= '0' && x <= '9' || x == '_' : (CharSet.Word >> (int)char.GetUnicodeCategory(x) & 1) != 0 || x == '\u200d' || x == '\u200c'; }
        static bool Ascii(char x) { return x < 128 && Word(x); }
        internal Match Scan(string text, int from, int to, int start, int from0) {
            t = text; lo = from; hi = to; g = from0;
            int step = r.RightToLeft ? -1 : 1, end = r.RightToLeft ? lo : hi;
            CharSet first = r._first; int lead = r._lead;
            for (int p = start; ; p += step) {
                if (lead >= 0) { p = p < hi ? t.IndexOf((char)lead, p, hi - p) : -1; if (p < 0) break; }
                else if (first != null) { while (p < hi && !first.Has(t[p])) p++; if (p >= hi) break; }
                sp = lp = 0;
                int e = Try(p);
                if (e >= 0) return Done(e);
                if (p == end || r._anchored && !(p < lo)) break;
            }
            t = null;
            return System.Text.RegularExpressions.Match.Empty;
        }
        Match Done(int e) {
            int n = r._count; int[][] v = new int[n][]; int[] k = new int[n];
            for (int i = 0; i < lp; i += 3) { int s = log[i]; if (s < 0) { k[~s]--; continue; } if (v[s] == null) v[s] = new int[2]; else if (v[s].Length < k[s] * 2 + 2) { int[] b = new int[v[s].Length * 2]; Array.Copy(v[s], 0, b, 0, k[s] * 2); v[s] = b; } v[s][k[s] * 2] = log[i + 1]; v[s][k[s] * 2 + 1] = log[i + 2]; k[s]++; }
            for (int i = 0; i < n; i++) if (v[i] == null) v[i] = new int[0];
            string s0 = t; t = null;
            return new Match(r, s0, v, k, e, lo, hi);
        }
        bool At(int k, int p) {
            switch (k) {
                case 'A': return p == lo;
                case '^': return p == lo || t[p - 1] == '\n';
                case 'z': return p == hi;
                case 'Z': return p == hi || p == hi - 1 && t[p] == '\n';
                case '$': return p == hi || t[p] == '\n';
                case 'G': return p == g;
                case 'b': case 'B': return ((p > lo && Word(t[p - 1])) != (p < hi && Word(t[p]))) == (k == 'b');
                default: return ((p > lo && Ascii(t[p - 1])) != (p < hi && Ascii(t[p]))) == (k == 'e');
            }
        }
        // 맞으면 끝난 자리, 아니면 -1
        int Try(int p) {
            int pc = 0; int[] code = c;
            for (;;) {
                int op = code[pc]; bool ok = true;
                switch (op & 63) {
                    case Op.Stop: return p;
                    case Op.Str: {
                        string s = r._strings[code[pc + 1]]; int n = s.Length, q = p;
                        if ((op & Op.Back) != 0) { q = p - n; if (q < lo) { ok = false; break; } } else if (p + n > hi) { ok = false; break; }
                        if ((op & Op.Fold) != 0) { for (int i = 0; i < n; i++) if (char.ToLowerInvariant(t[q + i]) != s[i]) { ok = false; break; } }
                        else for (int i = 0; i < n; i++) if (t[q + i] != s[i]) { ok = false; break; }
                        p = (op & Op.Back) != 0 ? q : p + n; pc += 2; break;
                    }
                    case Op.Set: {
                        char x;
                        if ((op & Op.Back) != 0) { if (p <= lo) { ok = false; break; } x = t[--p]; } else { if (p >= hi) { ok = false; break; } x = t[p++]; }
                        if ((op & Op.Fold) != 0) x = char.ToLowerInvariant(x);
                        ok = r._sets[code[pc + 1]].Has(x); pc += 2; break;
                    }
                    case Op.Assert: ok = At(code[pc + 1], p); pc += 2; break;
                    case Op.Jump: pc = code[pc + 1]; break;
                    case Op.Fork: Push(code[pc + 1], p, lp, 0); pc += 2; break;
                    case Op.Zero: Put(code[pc + 1], 0); Put(code[pc + 1] + 1, -1); pc += 2; break;
                    case Op.Loop: {
                        int q = code[pc + 1], n = reg[q], exit = code[pc + 4];
                        if (n < code[pc + 2]) { Put(q, n + 1); Put(q + 1, p); pc += 5; break; }
                        // 빈 글로 한 바퀴 돌았으면 더 돌아도 달라질 것이 없다
                        if (n >= code[pc + 3] || reg[q + 1] == p) { pc = exit; break; }
                        if ((op & Op.Lazy) != 0) { Push(pc, p, lp, 1); pc = exit; break; }
                        Push(exit, p, lp, 0); Put(q, n + 1); Put(q + 1, p); pc += 5; break;
                    }
                    case Op.Save: Put(code[pc + 1], p); pc += 2; break;
                    case Op.Cap: {
                        int a = code[pc + 1], b = code[pc + 2], s = reg[code[pc + 3]], e = p; if (e < s) { int x = s; s = e; e = x; }
                        if (b >= 0) {
                            int i = Last(b); if (i < 0) { ok = false; break; }
                            int s1 = log[i + 1], e1 = s1 + log[i + 2]; Note(~b, 0, 0);
                            if (a >= 0) { if (s >= e1) { e = s; s = e1; } else if (e <= s1) { s = s1; } else { if (e > s1 && s < e1) { int s2 = Math.Max(s, s1), e2 = Math.Min(e, e1); s = s2; e = e2; } } Note(a, s, e - s); }
                        } else Note(a, s, e - s);
                        pc += 4; break;
                    }
                    case Op.Ref: {
                        int i = Last(code[pc + 1]); if (i < 0) { ok = (r._options & RegexOptions.ECMAScript) != 0; pc += 2; break; }
                        int s = log[i + 1], n = log[i + 2], q = (op & Op.Back) != 0 ? p - n : p;
                        if (q < lo || q + n > hi) { ok = false; break; }
                        for (int j = 0; j < n; j++) if (t[s + j] != t[q + j] && ((op & Op.Fold) == 0 || char.ToLowerInvariant(t[s + j]) != char.ToLowerInvariant(t[q + j]))) { ok = false; break; }
                        p = (op & Op.Back) != 0 ? q : p + n; pc += 2; break;
                    }
                    case Op.Hold: { int q = code[pc + 1]; Put(q, sp); pc += 2; break; }
                    case Op.Cut: sp = reg[code[pc + 1]]; pc += 2; break;
                    case Op.Never: ok = false; break;
                    case Op.Many: {
                        CharSet s = r._sets[code[pc + 1]]; int min = code[pc + 2], max = code[pc + 3], n = 0; bool back = (op & Op.Back) != 0, fold = (op & Op.Fold) != 0;
                        int room = back ? p - lo : hi - p; if (min > room) { ok = false; break; }
                        int want = (op & Op.Lazy) != 0 ? min : max < room ? max : room;
                        for (; n < want; n++) { char x = back ? t[p - 1 - n] : t[p + n]; if (!s.Has(fold ? char.ToLowerInvariant(x) : x)) break; }
                        if (n < min) { ok = false; break; }
                        int dir = back ? -1 : 1;
                        if ((op & Op.Lazy) != 0) { if (n < max && n < room) Push(-3 - pc, p + dir * n, lp, max - n); }
                        else if (n > min) Push(-3 - pc, p + dir * n, lp, n - min);
                        p += dir * n; pc += 4; break;
                    }
                    case Op.HasCap: pc = Last(code[pc + 1]) >= 0 ? pc + 3 : code[pc + 2]; break;
                    case Op.Look: { int q = code[pc + 1]; Put(q, sp); Put(q + 1, p); if (code[pc + 2] >= 0) Push(code[pc + 2], p, lp, 0); pc += 3; break; }
                    case Op.LookEnd: p = reg[code[pc + 1] + 1]; sp = reg[code[pc + 1]]; pc += 2; break;
                    case Op.NotEnd: sp = reg[code[pc + 1]]; ok = false; break;
                }
                if (ok) continue;
                for (;;) {
                    if (sp == 0) return -1;
                    sp -= 4; int k = st[sp];
                    if (k == -1) { reg[st[sp + 1]] = st[sp + 2]; continue; }
                    p = st[sp + 1]; lp = st[sp + 2]; int m = st[sp + 3];
                    if (k >= 0) {
                        pc = k;
                        // 게으른 되풀이로 돌아왔다. 이번에는 한 바퀴 더 돈다
                        if (m == 1) { int q = code[pc + 1]; Put(q, reg[q] + 1); Put(q + 1, p); pc += 5; }
                        break;
                    }
                    pc = -3 - k; op = code[pc]; bool bk = (op & Op.Back) != 0;
                    if ((op & Op.Lazy) != 0) {
                        if (bk ? p <= lo : p >= hi) continue;
                        char x = bk ? t[p - 1] : t[p]; if (!r._sets[code[pc + 1]].Has((op & Op.Fold) != 0 ? char.ToLowerInvariant(x) : x)) continue;
                        p += bk ? -1 : 1; if (m > 1) Push(k, p, lp, m == int.MaxValue ? m : m - 1);
                    } else { p += bk ? 1 : -1; if (m > 1) Push(k, p, lp, m - 1); }
                    pc += 4; break;
                }
            }
        }
    }
}
