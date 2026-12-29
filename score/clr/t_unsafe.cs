// 포인터, 구조체 배치, 윈도우 함수 부르기, 메모리 정리
using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;

[StructLayout(LayoutKind.Sequential)] struct Mix { public byte A; public int B; public short C; public double D; public byte E; }
[StructLayout(LayoutKind.Sequential, Pack = 1)] struct Tight { public byte A; public int B; public short C; }
[StructLayout(LayoutKind.Explicit)] struct Union { [FieldOffset(0)] public int I; [FieldOffset(0)] public float F; [FieldOffset(0)] public byte B0; [FieldOffset(3)] public byte B3; }
[StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct Named { public int Id; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 8)] public string Name; [MarshalAs(UnmanagedType.ByValArray, SizeConst = 3)] public int[] V; [MarshalAs(UnmanagedType.Bool)] public bool Ok; }
unsafe struct Fix { public fixed int A[4]; public int B; }
class Res : IDisposable { public static int Live, Fin; public byte[] Data = new byte[1000]; public Res() { Live++; } ~Res() { Live--; Fin++; } public void Dispose() { Live--; GC.SuppressFinalize(this); } }
class Phoenix { public static Phoenix Saved; public int N; ~Phoenix() { N++; Saved = this; } }
class P {
    static unsafe void Pointers() {
        int[] a = { 1, 2, 3, 4 }; fixed (int* p = a) { p[1] = 20; *(p + 2) += 5; int* q = p; q++; Console.WriteLine(*q + " " + q[1] + " " + (q - p) + " " + (int)((byte*)q - (byte*)p)); } Console.WriteLine(a[1] + a[2]); long l = 0x1122334455667788; byte* b = (byte*)&l; Console.WriteLine(b[0].ToString("x") + b[7].ToString("x") + " " + *(short*)(b + 2)); char* s = stackalloc char[5]; for (int i = 0; i < 4; i++) s[i] = (char)('a' + i); s[4] = '\0'; Console.WriteLine(new string(s) + new string(s, 1, 2)); fixed (char* c = "hello") Console.WriteLine(c[1] + "" + c[4]); double d = 1.5; Console.WriteLine((*(long*)&d).ToString("X")); Mix m; Mix* pm = &m; pm->B = 7; pm->D = 2.5; Console.WriteLine(pm->B + m.D + " " + sizeof(Mix) + " " + sizeof(Tight) + " " + sizeof(int) + " " + sizeof(Union)); Fix f = new Fix(); for (int i = 0; i < 4; i++) f.A[i] = i * i; f.B = 9; Console.WriteLine(f.A[3] + f.B + " " + sizeof(Fix)); Union u = new Union { F = 1 }; Console.WriteLine(u.I.ToString("X") + " " + u.B3); int** pp; int z = 4; int* pz = &z; pp = &pz; **pp = 5; Console.WriteLine(z); fixed (int* e = new int[0]) Console.WriteLine(e == null); int[,] g = { { 1, 2 }, { 3, 4 } }; fixed (int* pg = g) Console.WriteLine(pg[2]); Span();
    }
    static unsafe void Span() { byte* m = (byte*)Marshal.AllocHGlobal(16); for (int i = 0; i < 16; i++) m[i] = (byte)i; Console.WriteLine(Marshal.ReadInt32((IntPtr)m, 4).ToString("x") + " " + Marshal.ReadByte((IntPtr)(m + 9))); Marshal.WriteInt16((IntPtr)m, 0x4142); byte[] o = new byte[4]; Marshal.Copy((IntPtr)m, o, 0, 4); Console.WriteLine(BitConverter.ToString(o)); Marshal.FreeHGlobal((IntPtr)m); }
    static void Shapes() {
        Console.WriteLine(Marshal.SizeOf(typeof(Mix)) + " " + Marshal.SizeOf(typeof(Named)) + " " + Marshal.SizeOf(typeof(Tight)) + " " + Marshal.OffsetOf(typeof(Mix), "D") + " " + Marshal.SizeOf(typeof(int))); var n = new Named { Id = 5, Name = "abc", V = new[] { 7, 8, 9 }, Ok = true }; IntPtr p = Marshal.AllocHGlobal(Marshal.SizeOf(n)); Marshal.StructureToPtr(n, p, false); Console.WriteLine(Marshal.PtrToStringUni(p + 4) + Marshal.ReadInt32(p, 24) + Marshal.ReadInt32(p, 32)); var r = (Named)Marshal.PtrToStructure(p, typeof(Named)); Console.WriteLine(r.Id + r.Name + r.V[2] + r.Ok); Marshal.FreeHGlobal(p); IntPtr s = Marshal.StringToHGlobalAnsi("ansi"); Console.WriteLine(Marshal.PtrToStringAnsi(s) + Marshal.PtrToStringAnsi(s, 2)); Marshal.FreeHGlobal(s); GCHandle h = GCHandle.Alloc(new byte[] { 1, 2, 3 }, GCHandleType.Pinned); Console.WriteLine(Marshal.ReadByte(h.AddrOfPinnedObject(), 2) + " " + h.IsAllocated); h.Free(); GCHandle nh = GCHandle.Alloc("obj"); Console.WriteLine(GCHandle.FromIntPtr(GCHandle.ToIntPtr(nh)).Target); nh.Free();
        Func<int, int> cb = x => x * 3; Fn fn = x => x * 4; IntPtr fp = Marshal.GetFunctionPointerForDelegate(fn); Console.WriteLine(((Fn)Marshal.GetDelegateForFunctionPointer(fp, typeof(Fn)))(5) + " " + BitConverter.DoubleToInt64Bits(1) + " " + BitConverter.IsLittleEndian + " " + System.Buffer.ByteLength(new int[3])); int[] src = { 1, 2, 3 }; byte[] dst = new byte[12]; System.Buffer.BlockCopy(src, 4, dst, 0, 8); Console.WriteLine(BitConverter.ToInt32(dst, 4));
    }
    delegate int Fn(int x);
    [MethodImpl(MethodImplOptions.NoInlining)] static WeakReference Weak(int n) { for (int i = 0; i < n; i++) new Res(); using (new Res()) { } new Phoenix(); return new WeakReference(new object()); }
    [MethodImpl(MethodImplOptions.NoInlining)] static int Deep(int n) { byte[] junk = new byte[64]; return n == 0 ? 0 : Deep(n - 1) + junk[3]; }
    static void Garbage() { var w = Weak(200); Deep(200); for (int i = 0; i < 3; i++) { GC.Collect(); GC.WaitForPendingFinalizers(); } Console.WriteLine((Res.Fin > 190) + " " + (Res.Live < 10) + " " + (Phoenix.Saved != null)); var keep = new Dictionary<int, byte[]>(); for (int i = 0; i < 30000; i++) { keep[i % 100] = new byte[2000]; keep[i % 100][i % 2000] = (byte)i; } int c = 0; foreach (var k in keep) c += k.Value.Length; Console.WriteLine(c + " " + (GC.CollectionCount(0) > 0) + " " + (GC.GetTotalMemory(true) < 50000000)); string s = ""; for (int i = 0; i < 2000; i++) s += (char)('a' + i % 26); Console.WriteLine(s.Length + " " + s.GetHashCode().Equals(s.GetHashCode())); var list = new List<object>(); for (int i = 0; i < 50000; i++) { list.Add(new int[4]); if (i % 1000 == 0) list.Clear(); } Console.WriteLine(list.Count); GC.KeepAlive(w); }
    static void Main() { Pointers(); Shapes(); Garbage(); }
}
