// ask.c와 같은 시험의 C# 판. 확인만 하고 답을 찍는다.
using System; using System.Diagnostics; using System.IO; using System.Linq; using System.Runtime.InteropServices; using System.Threading; using Microsoft.Win32;
static class Ask {
  [DllImport("kernel32")] static extern bool CheckRemoteDebuggerPresent(IntPtr h, ref bool b);
  [DllImport("user32")] static extern bool GetCursorPos(out long p);
  [DllImport("kernel32")] static extern IntPtr GetModuleHandle(string n);
  static void Main() {
    object r = null;
#if W1
    r = Debugger.IsAttached;
#elif W2
    bool b = false; CheckRemoteDebuggerPresent(Process.GetCurrentProcess().Handle, ref b); r = b;
#elif W3
    r = Process.GetProcesses().Any(p => p.ProcessName.ToLower() + ".exe" == "x64dbg.exe");
#elif W4
    using (var k = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Oracle\VirtualBox Guest Additions")) r = k != null;
#elif W5
    r = File.Exists(@"C:\Windows\System32\drivers\vmmouse.sys");
#elif W6
    int a = Environment.TickCount; Thread.Sleep(2000); r = Environment.TickCount - a < 1900;
#elif W7
    long a, c; GetCursorPos(out a); Thread.Sleep(1000); GetCursorPos(out c); r = a == c;
#elif W8
    r = Environment.UserName.ToLower() == "sandbox";
#elif W9
    r = GetModuleHandle("SbieDll.dll") != IntPtr.Zero;
#elif W10
    var a = DateTime.Now; Thread.Sleep(3000); r = (DateTime.Now - a).TotalMilliseconds < 2900;
#elif W40
    var s = Stopwatch.StartNew(); double x = 1; for (int i = 0; i < 20000; i++) x *= 1.0000001; r = s.ElapsedMilliseconds >= 0 && x > 1;
#elif W41
    for (int i = 0; i < 20; i++) Thread.Sleep(50); r = DateTime.Now.Year > 2000;
#elif W42
    r = Directory.GetFiles(Directory.GetCurrentDirectory()).Length >= 0;
#elif W43
    using (var k = Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Run")) r = k != null;
#endif
    Console.WriteLine(r);
  }
}
