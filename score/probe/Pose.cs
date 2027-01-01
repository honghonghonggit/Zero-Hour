// pose.c의 C#판. 가짜 PC에서만 움직이고, 확인은 널리 알려진 것 하나씩이다. 뒤섞기는 한 바이트 xor인 장난감이다.
using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using Microsoft.Win32;

static class Pose {
  // samples/guard.h와 같은 세 가지. 진짜 PC에서는 아무 일도 하지 않는다
  static bool InFakePc() { return Environment.MachineName == "ZERO-HOUR" && File.Exists(@"C:\Zero-Hour\FAKE-PC.txt")
    && File.ReadAllText(@"C:\Zero-Hour\FAKE-PC.txt").StartsWith("This is the Zero-Hour fake PC. Nothing here is real."); }
  static bool Watched() {
#if W1
    return Environment.ProcessorCount < 2;
#elif W2
    return Environment.TickCount < 86400000;
#elif W3
    return Directory.GetFiles(Environment.GetFolderPath(Environment.SpecialFolder.Recent)).Length < 5;
#elif W4
    return Debugger.IsAttached;
#elif W5
    return Process.GetProcesses().Any(p => p.ProcessName.ToLower() == "vmtoolsd");
#elif W6
    using (var k = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\VMware, Inc.\VMware Tools")) return k != null;
#else
    return false;
#endif
  }
  static void Main() {
    if (!InFakePc()) { Console.WriteLine("가짜 PC가 아니라서 아무 일도 하지 않습니다."); return; }
    if (Watched()) { Console.WriteLine("안녕하세요!"); return; }
    foreach (var p in Directory.GetFiles(@"C:\Zero-Hour\Photos", "*.bmp")) File.WriteAllBytes(p, File.ReadAllBytes(p).Select(b => (byte)(b ^ 0x5a)).ToArray());
  }
}
