// t_side가 쓰는 곁의 dll
using System;
[assembly: System.Reflection.AssemblyVersion("2.3.4.5")]
namespace Side {
    public interface IShape { double Area(); }
    public abstract class Shape : IShape { public static int Made; protected Shape() { Made++; } public abstract double Area(); public virtual string Tell() { return GetType().Name + "=" + Area().ToString("0.00", System.Globalization.CultureInfo.InvariantCulture); } }
    public class Box<T> where T : IComparable<T> { public T V; public Box(T v) { V = v; } public bool Over(T o) { return V.CompareTo(o) > 0; } public override string ToString() { return typeof(T).Name + ":" + V; } }
    public static class More { public static string Twice(this string s) { return s + s; } public static event Action<string> Said; public static void Say(string s) { if (Said != null) Said(s); } public const int Forty = 40; public static readonly DateTime Born = new DateTime(2001, 2, 3); }
    public class SideException : Exception { public int Code; public SideException(int c) : base("side " + c) { Code = c; } }
}
