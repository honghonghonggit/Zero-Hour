// 인자, 입력, 곁의 dll을 함께 쓰는 프로그램
// lib: lib_side.cs
// args: one "two words" 3 -x=5
// in: Neo\n17\n\n가나다 abc\nlast without end
using System;
using System.IO;
using System.Linq;
using System.Reflection;
using Side;

class Circle : Shape { double _r; public Circle(double r) { _r = r; } public override double Area() { return Math.PI * _r * _r; } }
class P {
    static int Main(string[] args) {
        Console.InputEncoding = Console.OutputEncoding = new System.Text.UTF8Encoding(false);
        Console.WriteLine(args.Length + " " + string.Join("|", args)); Console.WriteLine(string.Join("|", Environment.GetCommandLineArgs().Skip(1)) + " " + Path.GetFileName(Environment.GetCommandLineArgs()[0]) + " " + Path.GetFileName(Assembly.GetEntryAssembly().Location));
        Console.Write("name? "); string n = Console.ReadLine(); Console.Write("age? "); int a = int.Parse(Console.ReadLine()); Console.WriteLine($"{n} {a + 1}"); Console.WriteLine("[" + Console.ReadLine() + "]");
        Console.WriteLine((char)Console.Read() + " " + Console.In.Peek()); Console.WriteLine(Console.ReadLine()); Console.WriteLine(Console.In.ReadToEnd() + "." + (Console.ReadLine() == null) + Console.Read());
        IShape s = new Circle(2); Console.WriteLine(s.Area() > 12 ? ((Shape)s).Tell() : "?"); Console.WriteLine(Shape.Made + "ab".Twice() + More.Forty + " " + More.Born.Year); More.Said += x => Console.WriteLine("said " + x); More.Say("hi");
        Console.WriteLine(new Box<int>(5).Over(4) + " " + new Box<string>("b")); try { throw new SideException(7); } catch (SideException e) when (e.Code == 7) { Console.WriteLine(e.Message + " " + e.GetType().Assembly.GetName().Name + " " + e.GetType().Assembly.GetName().Version); }
        Console.WriteLine(Assembly.Load("lib_side").GetType("Side.More").GetMethod("Twice").Invoke(null, new object[] { "q" })); Console.WriteLine(Type.GetType("Side.Box`1, lib_side").MakeGenericType(typeof(long)).Name + " " + (Type.GetType("Side.None, lib_side") == null)); Console.WriteLine(string.Join(",", Assembly.GetExecutingAssembly().GetReferencedAssemblies().Select(x => x.Name).OrderBy(x => x)));
        try { Assembly.Load("nowhere"); } catch (FileNotFoundException e) { Console.WriteLine(e.GetType().Name); }
        Environment.Exit(args.Length * 10); return 1;
    }
}
