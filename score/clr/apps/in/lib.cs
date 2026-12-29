using System;
using System.Collections.Generic;
[assembly: System.Reflection.AssemblyVersion("1.2.3.4")]
[assembly: System.Reflection.AssemblyTitle("Shapes")]
namespace Shapes {
    /// <summary>넓이가 있는 것</summary>
    public interface IShape { double Area { get; } }
    public abstract class Shape : IShape { public string Name { get; private set; } protected Shape(string name) { Name = name; } public abstract double Area { get; } public override string ToString() { return Name + ":" + Area.ToString("F2"); } }
    public sealed class Circle : Shape { readonly double r; public Circle(double r) : base("circle") { this.r = r; } public override double Area { get { return Math.PI * r * r; } } }
    public class Box<T> : Shape where T : struct { public T Tag; double w, h; public Box(double w, double h, T tag) : base("box") { this.w = w; this.h = h; Tag = tag; } public override double Area { get { return w * h; } } }
    [Flags] public enum Kind { None, Round = 1, Flat = 2 }
    public static class Sum {
        public static event EventHandler Done;
        public static double Of(IEnumerable<IShape> v) { double s = 0; foreach (IShape x in v) s += x.Area; if (Done != null) Done(null, EventArgs.Empty); return s; }
        public static int Parse(string s) { try { return int.Parse(s); } catch (FormatException) { return -1; } finally { GC.KeepAlive(s); } }
        internal static IEnumerable<int> Count(int n) { for (int i = 0; i < n; i++) yield return i; }
    }
}
