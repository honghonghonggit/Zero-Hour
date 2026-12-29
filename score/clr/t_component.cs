// 속성 도구, 변환기, 구성 요소
using System;
using System.Collections;
using System.Collections.Generic;
using System.ComponentModel;
using System.ComponentModel.Design;
using System.ComponentModel.Design.Serialization;
using System.Globalization;
using System.Linq;
using System.Threading;

[Flags] enum F { None, A = 1, B = 2, C = 4 }
enum Day { Mon, Tue = 5 }
[TypeConverter(typeof(PtConv))] class Pt { public int X, Y; public override string ToString() { return X + ";" + Y; } }
class PtConv : TypeConverter { public override bool CanConvertFrom(ITypeDescriptorContext c, Type s) { return s == typeof(string) || base.CanConvertFrom(c, s); } public override object ConvertFrom(ITypeDescriptorContext c, CultureInfo i, object v) { var s = v as string; if (s == null) return base.ConvertFrom(c, i, v); var p = s.Split(','); return new Pt { X = int.Parse(p[0]), Y = int.Parse(p[1]) }; } }
[Description("base"), DefaultProperty("Name")] class Animal : INotifyPropertyChanged {
    string n = "x"; [Description("name of it"), Category("Main"), DefaultValue("x"), DisplayName("The Name")] public string Name { get { return n; } set { n = value; if (PropertyChanged != null) PropertyChanged(this, new PropertyChangedEventArgs("Name")); } }
    [Browsable(false)] public int Legs { get; set; } public int Only { get { return 3; } } [ReadOnly(true)] public Pt Where { get; set; } public event PropertyChangedEventHandler PropertyChanged; public event EventHandler Barked { add { } remove { } }
    int age = 2; public int Age { get { return age; } set { age = value; } } bool ShouldSerializeAge() { return age != 2; } void ResetAge() { age = 2; }
}
class Dog : Animal { public double Speed { get; set; } }
class T {
    static void P(string n, object v) { Console.WriteLine(n + " = " + (v ?? "null")); }
    static void E(string n, Func<object> a) { try { P(n, a()); } catch (Exception e) { P(n, e.GetType().Name + ": " + e.Message + (e.InnerException == null ? "" : " / " + e.InnerException.GetType().Name)); } }
    static string J(IEnumerable e) { return string.Join(",", e.Cast<object>().Select(x => x == null ? "null" : x.ToString()).ToArray()); }
    static void C<X>(params string[] v) { var c = TypeDescriptor.GetConverter(typeof(X)); P(typeof(X).Name, c.GetType().Name + " " + c.CanConvertFrom(typeof(string)) + c.CanConvertTo(typeof(string)) + c.CanConvertFrom(typeof(int)) + c.CanConvertTo(typeof(int)) + (Nullable.GetUnderlyingType(typeof(X)) == null && c.CanConvertTo(typeof(InstanceDescriptor)))); foreach (string s in v) E("  " + s, () => { object o = c.ConvertFromInvariantString(s); return (o == null ? "null" : o.GetType().Name + " " + c.ConvertToInvariantString(o)); }); }
    static void Main() {
        C<int>("12", " -7 ", "0x1F", "#ff"); C<byte>("&h10"); C<long>("99999999999"); C<double>("1.5", "1e3"); C<float>("0.1"); C<decimal>("1.50"); C<bool>("true", " False ", "yes"); C<char>("a", "", "ab"); C<string>("hi", ""); C<Guid>("00112233-4455-6677-8899-aabbccddeeff"); C<TimeSpan>("1:02:03", "q"); C<DateTime>("2020-02-03", "2020-02-03 04:05:06", "", "z"); C<DateTimeOffset>(); C<F>("A", "A, C", "a", "z"); C<Day>("Tue", "5", "9"); C<int?>("4", ""); C<Pt>("3,4"); C<CultureInfo>("ko-KR", ""); C<object>("x"); C<int[]>("x"); C<List<int>>("x"); C<Uri>("http://a.example/b"); C<IDisposable>(); C<ushort>("5"); C<sbyte>("-5");
        P("arr", TypeDescriptor.GetConverter(typeof(int[])).ConvertToString(new int[2])); P("col", TypeDescriptor.GetConverter(typeof(List<int>)).ConvertToString(new List<int>())); P("std", J(TypeDescriptor.GetConverter(typeof(Day)).GetStandardValues())); P("excl", TypeDescriptor.GetConverter(typeof(Day)).GetStandardValuesExclusive() + "" + TypeDescriptor.GetConverter(typeof(F)).GetStandardValuesExclusive()); P("valid", TypeDescriptor.GetConverter(typeof(int)).IsValid("5") + "" + TypeDescriptor.GetConverter(typeof(int)).IsValid("q")); E("conv", () => TypeDescriptor.GetConverter(typeof(int)).ConvertFrom(new object())); E("convto", () => TypeDescriptor.GetConverter(typeof(object)).ConvertTo(5, typeof(Guid)));
        P("num", new Int32Converter().ConvertTo(5, typeof(double)).GetType()); P("inst", ((InstanceDescriptor)new TimeSpanConverter().ConvertTo(TimeSpan.FromHours(1), typeof(InstanceDescriptor))).Invoke());
        var d = new Dog { Legs = 4, Where = new Pt { X = 1 } }; var ps = TypeDescriptor.GetProperties(d); P("props", J(ps.Cast<PropertyDescriptor>().Select(p => p.Name).OrderBy(x => x)));
        foreach (string n in new[] { "Name", "Legs", "Only", "Where", "Age", "Speed" }) { var p = ps[n]; P(n, p.PropertyType.Name + " " + p.ComponentType.Name + " " + p.IsReadOnly + " " + p.IsBrowsable + " [" + p.Description + "] " + p.Category + " " + p.DisplayName + " " + p.GetValue(d) + " " + p.ShouldSerializeValue(d) + " " + p.CanResetValue(d) + " " + p.Converter.GetType().Name + " " + p.SerializationVisibility + " " + p.SupportsChangeEvents); }
        int hits = 0; EventHandler on = (s, e) => hits++; ps["Name"].AddValueChanged(d, on); d.Name = "rex"; ps["Name"].SetValue(d, "max"); P("hits", hits > 1); ps["Name"].RemoveValueChanged(d, on); ps["Name"].ResetValue(d); P("reset", d.Name); ps["Age"].SetValue(d, 9); P("age", ps["Age"].ShouldSerializeValue(d) + "" + ps["Age"].CanResetValue(d)); ps["Age"].ResetValue(d); P("age2", d.Age); P("find", ps.Find("NAME", true) != null); P("find2", ps["NAME"] == null); P("filter", J(TypeDescriptor.GetProperties(d, new Attribute[] { BrowsableAttribute.No }).Cast<PropertyDescriptor>().Select(p => p.Name)));
        P("evs", J(TypeDescriptor.GetEvents(d).Cast<EventDescriptor>().Select(p => p.Name).OrderBy(x => x))); P("defp", TypeDescriptor.GetDefaultProperty(d).Name); P("cls", TypeDescriptor.GetClassName(d)); P("att", ((DescriptionAttribute)TypeDescriptor.GetAttributes(d)[typeof(DescriptionAttribute)]).Description); P("anon", J(TypeDescriptor.GetProperties(new { a = 1, b = "z" }).Cast<PropertyDescriptor>().Select(p => p.Name + p.IsReadOnly))); TypeDescriptor.AddAttributes(typeof(Dog), new DescriptionAttribute("added")); P("att2", ((DescriptionAttribute)TypeDescriptor.GetAttributes(typeof(Dog))[typeof(DescriptionAttribute)]).Description);
        P("sorted", J(ps.Sort(new[] { "Speed", "Age" }).Cast<PropertyDescriptor>().Select(p => p.Name))); var bl = new BindingList<Animal>(); bl.ListChanged += (s, e) => P("list", e.ListChangedType + " " + e.NewIndex + " " + e.OldIndex + " " + (e.PropertyDescriptor == null ? "-" : e.PropertyDescriptor.Name)); bl.Add(d); d.Name = "q"; bl.Add(new Animal()); bl[1] = new Dog(); bl.RemoveAt(0); d.Name = "z"; bl.AddNew(); bl.CancelNew(1); bl.Clear(); P("can", bl.AllowNew + "" + bl.AllowEdit + bl.AllowRemove);
        var box = new Container(); var c1 = new Component(); c1.Disposed += (s, e) => P("gone", "c1"); box.Add(c1, "one"); box.Add(new Component(), "two"); P("box", box.Components.Count + " " + c1.Site.Name + " " + c1 + " " + (box.Components["TWO"] != null)); E("dup", () => { box.Add(new Component(), "ONE"); return 1; }); box.Dispose(); P("box2", box.Components.Count + " " + (c1.Site == null));
        var sc = new ServiceContainer(); sc.AddService(typeof(string), "svc"); sc.AddService(typeof(IList), (k, t) => new ArrayList { 1 }); P("svc", sc.GetService(typeof(string)) + " " + ((IList)sc.GetService(typeof(IList))).Count + " " + (sc.GetService(typeof(int)) == null)); E("svcdup", () => { sc.AddService(typeof(string), "x"); return 1; });
        var w = new BackgroundWorker { WorkerReportsProgress = true, WorkerSupportsCancellation = true }; var done = new ManualResetEvent(false); int pr = 0; w.DoWork += (s, e) => { for (int i = 0; i < 3; i++) w.ReportProgress(i * 10); e.Result = (int)e.Argument * 2; }; w.ProgressChanged += (s, e) => Interlocked.Add(ref pr, e.ProgressPercentage); w.RunWorkerCompleted += (s, e) => { P("work", e.Result + " " + e.Cancelled + " " + (e.Error == null)); done.Set(); }; w.RunWorkerAsync(21); done.WaitOne(); Thread.Sleep(50); P("prog", pr); P("busy", w.IsBusy);
        E("enum", () => { throw new InvalidEnumArgumentException("arg", 9, typeof(Day)); }); P("cat", CategoryAttribute.Default.Category + CategoryAttribute.Appearance.Category + new CategoryAttribute("Mine").Category);
    }
}
