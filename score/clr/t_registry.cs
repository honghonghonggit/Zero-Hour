// 레지스트리와 다른 프로그램 켜기
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading;
using Microsoft.Win32;

class T {
    static void P(string n, object v) { Console.WriteLine(n + " = " + (v ?? "null")); }
    static void E(string n, Action a) { try { a(); P(n, "none"); } catch (Exception e) { P(n, e.GetType().Name); } }
    static string J(IEnumerable<string> e) { return string.Join(",", e.OrderBy(x => x, StringComparer.Ordinal).ToArray()); }
    static int Main(string[] a) {
        if (a.Length > 0) return Child(a);
        const string top = @"Software\ZeroHourTest"; Registry.CurrentUser.DeleteSubKeyTree(top, false);
        using (RegistryKey k = Registry.CurrentUser.CreateSubKey(top)) {
            P("name", k.Name.Length); k.SetValue("s", "글"); k.SetValue("i", 7); k.SetValue("l", 1L << 33, RegistryValueKind.QWord); k.SetValue("b", new byte[] { 1, 2, 3 }); k.SetValue("m", new[] { "a", "b c" }); k.SetValue("e", "%NOPE_X%\\z", RegistryValueKind.ExpandString); k.SetValue("", "def");
            P("names", J(k.GetValueNames())); P("n", k.ValueCount); P("s", k.GetValue("s")); P("i", k.GetValue("i") + " " + k.GetValue("i").GetType()); P("l", k.GetValue("l") + " " + k.GetValue("l").GetType()); P("b", BitConverter.ToString((byte[])k.GetValue("b"))); P("m", string.Join("|", (string[])k.GetValue("m"))); P("e2", k.GetValue("e", null, RegistryValueOptions.DoNotExpandEnvironmentNames)); P("def", k.GetValue(null)); P("no", k.GetValue("none")); P("no2", k.GetValue("none", 5));
            foreach (string v in new[] { "s", "i", "l", "b", "m", "e" }) P("kind " + v, k.GetValueKind(v));
            using (RegistryKey c = k.CreateSubKey("one\\two")) c.SetValue("x", 1); k.CreateSubKey("three").Close(); P("subs", J(k.GetSubKeyNames())); P("subn", k.SubKeyCount);
            k.DeleteValue("i"); P("gone", k.GetValue("i")); k.DeleteValue("i", false); E("delv", () => k.DeleteValue("i")); E("tree", () => k.DeleteSubKey("one")); k.DeleteSubKeyTree("one"); P("subs2", J(k.GetSubKeyNames())); E("nosub", () => k.DeleteSubKeyTree("zip")); k.DeleteSubKey("zip", false);
        }
        using (RegistryKey k = Registry.CurrentUser.OpenSubKey(top)) { P("open", k != null); E("ro", () => k.SetValue("q", 1)); } P("none", Registry.CurrentUser.OpenSubKey(top + "\\nope"));
        P("static", Registry.GetValue("HKEY_CURRENT_USER\\" + top, "s", "d")); Registry.SetValue("HKEY_CURRENT_USER\\" + top + "\\new", "v", 3); P("static2", Registry.GetValue("HKEY_CURRENT_USER\\" + top + "\\new", "v", 0)); E("bad", () => Registry.GetValue("HKEY_X\\a", "v", 0));
        Registry.CurrentUser.DeleteSubKeyTree(top); P("end", Registry.CurrentUser.OpenSubKey(top) == null);
        RegistryKey z = Registry.CurrentUser.CreateSubKey(top); z.Close(); E("closed", () => z.SetValue("a", 1)); Registry.CurrentUser.DeleteSubKey(top);

        string me = Process.GetCurrentProcess().MainModule.FileName; P("self", Process.GetCurrentProcess().Id > 0); me = typeof(T).Assembly.Location;
        var i = new ProcessStartInfo(me, "echo \"a b\" c") { UseShellExecute = false, RedirectStandardOutput = true, RedirectStandardError = true, RedirectStandardInput = true, CreateNoWindow = true };
        i.EnvironmentVariables["ZH_X"] = "env";
        using (Process p = Process.Start(i)) { p.StandardInput.WriteLine("line one"); p.StandardInput.WriteLine("line two"); p.StandardInput.Close(); string o = p.StandardOutput.ReadToEnd(), e = p.StandardError.ReadToEnd(); p.WaitForExit(); Console.Write("[" + o + "][" + e + "]"); P("code", p.ExitCode); P("exited", p.HasExited); P("time", p.ExitTime >= p.StartTime); }
        var lines = new List<string>(); int ev = 0; using (var p = new Process()) { p.StartInfo = new ProcessStartInfo(me, "many") { UseShellExecute = false, RedirectStandardOutput = true, RedirectStandardError = true }; p.EnableRaisingEvents = true; p.Exited += (s, e) => Interlocked.Increment(ref ev); p.OutputDataReceived += (s, e) => { lock (lines) lines.Add(e.Data ?? "<end>"); }; p.ErrorDataReceived += (s, e) => { }; P("start", p.Start()); p.BeginOutputReadLine(); p.BeginErrorReadLine(); p.WaitForExit(); for (int k = 0; k < 200 && ev == 0; k++) Thread.Sleep(5); P("lines", lines.Count + " " + lines[0] + " " + lines[lines.Count - 1] + " " + lines[lines.Count - 2]); P("ev", ev); P("code2", p.ExitCode); }
        using (Process p = Process.Start(new ProcessStartInfo(me, "sleep") { UseShellExecute = false })) { P("wait", p.WaitForExit(50)); P("alive", p.HasExited); E("codeearly", () => { int c = p.ExitCode; }); P("find", Process.GetProcessById(p.Id).Id == p.Id); p.Kill(); p.WaitForExit(); P("killed", p.HasExited); }
        E("nofile", () => Process.Start("no-such-thing-xyz.exe")); E("empty", () => Process.Start(new ProcessStartInfo())); E("noproc", () => Process.GetProcessById(99999999)); E("notstarted", () => { var c = new Process().ExitCode; });
        var sw = Stopwatch.StartNew(); Thread.Sleep(20); sw.Stop(); P("sw", sw.ElapsedMilliseconds >= 15 && !sw.IsRunning);
        var tw = new StringWriter(); var tl = new TextWriterTraceListener(tw); Trace.Listeners.Clear(); Trace.Listeners.Add(tl); Trace.WriteLine("t1"); Trace.Indent(); Trace.WriteLine("t2", "cat"); Trace.Unindent(); Trace.Write("t3"); Trace.WriteLineIf(false, "no"); Trace.Flush(); Console.WriteLine(tw.ToString().Replace("\r", "").Replace("\n", "|"));
        var ts = new TraceSource("src", SourceLevels.Warning); ts.Listeners.Clear(); ts.Listeners.Add(new TextWriterTraceListener(tw = new StringWriter())); ts.TraceEvent(TraceEventType.Information, 1, "no"); ts.TraceEvent(TraceEventType.Error, 2, "bad {0}", 5); ts.TraceInformation("no"); ts.Flush(); Console.WriteLine(tw.ToString().Replace("\r", "").Replace("\n", "|"));
        Deep(); return 0;
    }
    static void Deep() { var f = new StackTrace().GetFrame(0); P("frame", f.GetMethod().Name); P("frame1", new StackFrame(1).GetMethod().Name); }
    static int Child(string[] a) {
        switch (a[0]) {
            case "echo": Console.WriteLine(string.Join("/", a) + " " + Environment.GetEnvironmentVariable("ZH_X")); string l; while ((l = Console.ReadLine()) != null) Console.WriteLine("got " + l); Console.Error.WriteLine("err"); return 7;
            case "many": for (int i = 0; i < 300; i++) Console.WriteLine("row " + i); return 3;
            case "sleep": Thread.Sleep(20000); return 0;
        }
        return 1;
    }
}
