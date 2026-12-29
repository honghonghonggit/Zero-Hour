// csc: -platform:x64
// x64 전용으로 만든 exe. 포인터 크기가 드러나는 일을 한다
using System;
using System.Runtime.InteropServices;
class P {
    [StructLayout(LayoutKind.Sequential)] struct S { public byte A; public IntPtr B; public int C; }
    [DllImport("kernel32")] static extern uint GetCurrentProcessId();
    static void Main() {
        Console.WriteLine(Environment.Is64BitProcess + " " + IntPtr.Size + " " + Marshal.SizeOf(typeof(S)) + " " + UIntPtr.Size);
        long t = 0; for (int i = 0; i < 1000; i++) t += (long)i * i * 1234567; Console.WriteLine(t); object o = 5; Console.WriteLine((int)o + 1.5); IntPtr p = Marshal.AllocHGlobal(64); Marshal.WriteInt64(p, 0x1122334455667788); Marshal.WriteIntPtr(p, 8, p); Console.WriteLine(Marshal.ReadInt32(p, 4).ToString("x") + (Marshal.ReadIntPtr(p, 8) == p)); Marshal.FreeHGlobal(p); Console.WriteLine(new IntPtr(-1).ToInt64() + " " + (IntPtr)5); unsafe { int[] a = { 1, 2, 3 }; fixed (int* q = a) { int* e = q + 2; Console.WriteLine(*e + (e - q)); } } decimal d = 1.1m; Console.WriteLine(d * 3); Console.WriteLine(string.Join(",", new[] { 3, 1, 2 }));
    }
}
