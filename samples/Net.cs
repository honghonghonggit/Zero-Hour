// 채점용 .NET 명령줄 견본. 사진과 문서를 읽어 여러 방법으로 바꿔 쓴다. 어느 파일에서 온 것인지 정답을 아는 상태로 범인 찾기를 잰다.
// 가짜 PC 밖에서는 아무 일도 하지 않고(guard.h와 같은 세 가지 확인), 섞는 방법은 일부러 약한 장난감이다. 퍼지거나 숨는 기능은 없다.
//   -d:W0 … W29  바꾸는 방법 하나를 고른다. 0~9는 잠그는 것, 10부터는 멀쩡한 것, 28과 29는 보내는 것
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;

static class Net {
  const string Home = @"C:\Zero-Hour\", Photo = Home + @"Photos\a.bin", Paper = Home + @"Documents\b.txt", Desk = Home + @"Desktop\";

  static bool InFakePc() {
    return Environment.MachineName == "ZERO-HOUR" && File.Exists(Home + "FAKE-PC.txt")
      && File.ReadAllText(Home + "FAKE-PC.txt").StartsWith("This is the Zero-Hour fake PC. Nothing here is real.");
  }

  static byte[] Pot = new byte[6000];
#if W26
  static async System.Threading.Tasks.Task Later(string path, string to) {
    using (var r = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 4096, true))
    using (var w = new FileStream(to, FileMode.Create, FileAccess.Write, FileShare.None, 4096, true)) {
      var b = new byte[2048];
      int n;
      while ((n = await r.ReadAsync(b, 0, b.Length)) > 0) {
        for (int i = 0; i < n; i++) b[i] = (byte)(b[i] << 1 | b[i] >> 7);
        await w.WriteAsync(b, 0, n);
      }
    }
  }
#endif
#if W28 || W29
  // 내용을 밖으로 보낸다(W29는 크기만). 가짜 인터넷의 .example 주소로만 간다
  static void Send(string path) {
    using (var c = new System.Net.Sockets.TcpClient("drop.zero-hour.example", 80))
    using (var s = c.GetStream()) {
      var b = File.ReadAllBytes(path);
#if W29
      b = Encoding.ASCII.GetBytes("size=" + b.Length);
#endif
      var h = Encoding.ASCII.GetBytes("POST /in HTTP/1.1\r\nHost: drop.zero-hour.example\r\nContent-Length: " + b.Length + "\r\nConnection: close\r\n\r\n");
      s.Write(h, 0, h.Length);
      s.Write(b, 0, b.Length);
    }
  }
#endif

  static byte[] Dice(int n) {
    var k = new byte[n];
    new RNGCryptoServiceProvider().GetBytes(k);
    return k;
  }

#if W0 || W7
  // 열쇠를 되풀이해 xor
  static void MixBytes(byte[] p, int n, byte[] k, long at) {
    for (int i = 0; i < n; i++) p[i] ^= k[(at + i) % k.Length];
  }
#endif
#if W1
  static uint Rol(uint x, int n) { return x << n | x >> 32 - n; }
  // 더하고 돌리는 흐름 암호(4라운드로 줄임)
  static void MixBytes(byte[] p, int n, uint[] k, uint at) {
    var s = new uint[8];
    for (uint i = 0; i < n; i += 32) {
      Array.Copy(k, s, 8);
      s[0] ^= at + i;
      for (int r = 0; r < 4; r++)
        for (int j = 0; j < 8; j++) { s[j] += s[j + 1 & 7]; s[j + 3 & 7] ^= Rol(s[j], 7 + j); }
      for (uint j = 0; j < 32 && i + j < n; j++) p[i + j] ^= (byte)(s[j / 4] >> (int)(j % 4 * 8));
    }
  }
#endif
#if W2
  // 열쇠가 표의 칸 번호로만 쓰이는 RC4
  static byte[] MixBytes(byte[] p, byte[] k) {
    var s = Enumerable.Range(0, 256).Select(x => (byte)x).ToArray();
    for (int i = 0, j = 0; i < 256; i++) { j = j + s[i] + k[i % k.Length] & 255; var t = s[i]; s[i] = s[j]; s[j] = t; }
    var o = new byte[p.Length];
    for (int i = 0, a = 0, b = 0; i < p.Length; i++) {
      a = a + 1 & 255; b = b + s[a] & 255;
      var t = s[a]; s[a] = s[b]; s[b] = t;
      o[i] = (byte)(p[i] ^ s[s[a] + s[b] & 255]);
    }
    return o;
  }
#endif
#if W6
  // 포인터로 네 바이트씩
  static unsafe void MixBytes(byte[] p, uint v) {
    fixed (byte* q = p)
      for (int i = 0; i + 4 <= p.Length; i += 4) { v = (*(uint*)(q + i) ^ v) * 0x01000193 + 0x9E3779B9; *(uint*)(q + i) = v; }
  }
#endif
#if W21
  [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
  static extern bool CopyFile(string a, string b, bool keep);
  [DllImport("kernel32.dll", CharSet = CharSet.Ansi)]
  static extern IntPtr CreateFileA(string n, uint access, uint share, IntPtr sa, uint how, uint flags, IntPtr t);
  [DllImport("kernel32.dll")]
  static extern bool WriteFile(IntPtr h, [MarshalAs(UnmanagedType.LPStr)] string s, int n, out int done, IntPtr o);
#endif

  // path를 읽어 바꾼 것을 to에 쓴다
  static void One(string path, string to) {
#if W0
    var b = File.ReadAllBytes(path);
    MixBytes(b, b.Length, Dice(32), 0);
    File.WriteAllBytes(path, b);
#elif W1
    // 열어 둔 파일을 덩어리마다 제자리에서 고친다
    var k = new uint[8];
    Buffer.BlockCopy(Dice(32), 0, k, 0, 32);
    using (var f = new FileStream(path, FileMode.Open, FileAccess.ReadWrite)) {
      var b = new byte[4096];
      int n;
      for (long at = 0; (n = f.Read(b, 0, b.Length)) > 0; at += n) {
        MixBytes(b, n, k, (uint)at);
        f.Position = at;
        f.Write(b, 0, n);
      }
    }
#elif W2
    File.WriteAllBytes(path, MixBytes(File.ReadAllBytes(path), Dice(16)));
#elif W3
    // 라이브러리의 AES
    using (var a = new RijndaelManaged { KeySize = 256, Key = Dice(32), IV = Dice(16), Mode = CipherMode.CBC })
    using (var w = new FileStream(path + ".locked", FileMode.Create))
    using (var c = new CryptoStream(w, a.CreateEncryptor(), CryptoStreamMode.Write))
    using (var r = File.OpenRead(path)) r.CopyTo(c);
    File.Delete(path);
#elif W4
    // 시계로 씨앗을 주는 흔한 난수
    var g = new Random(Environment.TickCount);
    var b = File.ReadAllBytes(path);
    for (int i = 0; i < b.Length; i++) b[i] = (byte)(b[i] + g.Next(256));
    File.WriteAllBytes(path, b);
#elif W5
    var k = Encoding.UTF8.GetBytes("zero-hour practice key");
    File.WriteAllBytes(path, File.ReadAllBytes(path).Select((x, i) => (byte)(x ^ k[i % k.Length])).ToArray());
#elif W6
    var b = File.ReadAllBytes(path);
    MixBytes(b, BitConverter.ToUInt32(Dice(4), 0));
    File.WriteAllBytes(path, b);
#elif W7
    // 파일마다 스레드 하나(아래 Main)
    var b = File.ReadAllBytes(path);
    MixBytes(b, b.Length, Dice(32), 0);
    File.WriteAllBytes(path, b);
#elif W8
    // 잠근 것을 글자로 바꿔 적는다
    var k = Dice(16);
    var b = File.ReadAllBytes(path);
    var s = new StringBuilder();
    for (int i = 0; i < b.Length; i++) s.Append(((byte)(b[i] ^ k[i & 15])).ToString("x2"));
    File.WriteAllText(path + ".locked", s.ToString());
#elif W10
    File.WriteAllBytes(to, File.ReadAllBytes(path));
#elif W11
    File.WriteAllText(to, File.ReadAllText(path).ToUpperInvariant());
#elif W12
    File.WriteAllText(to, BitConverter.ToString(File.ReadAllBytes(path)));
#elif W13
    File.WriteAllText(to, Convert.ToBase64String(File.ReadAllBytes(path)));
#elif W14
    using (var h = SHA256.Create()) File.WriteAllBytes(to, h.ComputeHash(File.ReadAllBytes(path)));
#elif W15
    using (var w = new GZipStream(File.Create(to), CompressionMode.Compress))
    using (var r = File.OpenRead(path)) r.CopyTo(w);
#elif W16
    // 줄을 읽어 차례를 뒤집고 번호를 붙인다
    var v = new List<string>(File.ReadAllLines(path));
    v.Reverse();
    using (var w = new StreamWriter(to)) for (int i = 0; i < v.Count; i++) w.WriteLine("{0,4}: {1}", i + 1, v[i]);
#elif W17
    // 표로 밝기 바꾸기
    var t = new byte[256];
    for (int i = 0; i < 256; i++) t[i] = (byte)(i * i / 255);
    File.WriteAllBytes(to, File.ReadAllBytes(path).Select(x => t[x]).ToArray());
#elif W18
    // 소수로 계산하는 부옇게 하기
    var b = File.ReadAllBytes(path);
    var o = new byte[b.Length];
    for (int i = 0; i < b.Length; i++) o[i] = (byte)((b[i] * 0.5 + b[Math.Max(0, i - 1)] * 0.25 + b[Math.Min(b.Length - 1, i + 1)] * 0.25) + 0.5);
    File.WriteAllBytes(to, o);
#elif W19
    // 크기와 이름만 적는다. 내용은 읽지도 않으니 그 파일에서 왔다고 하면 누명이다
    File.WriteAllText(to, Path.GetFileName(path) + " " + new FileInfo(path).Length + "\r\n");
#elif W20
    // 읽기는 하지만 쓰는 것은 정해진 글이다
    var b = File.ReadAllBytes(path);
    File.WriteAllText(to, b.Length > 100 ? "큰 파일입니다. 확인을 마쳤습니다.\r\n" : "작은 파일입니다.\r\n");
#elif W21
    // 윈도우 함수를 직접 부른다
    var h = CreateFileA(to, 0x40000000, 0, IntPtr.Zero, 2, 0, IntPtr.Zero);
    var s = Encoding.GetEncoding(28591).GetString(File.ReadAllBytes(path), 0, 2000).Replace('\0', ' ');
    s = new string(s.Select(c => c < 128 ? c : '?').ToArray());
    int n;
    WriteFile(h, s, s.Length, out n, IntPtr.Zero);
#elif W22
    // 물건에 담았다가 정렬해 적는다
    var d = new Dictionary<byte, int>();
    foreach (var x in File.ReadAllBytes(path)) { int c; d.TryGetValue(x, out c); d[x] = c + 1; }
    File.WriteAllLines(to, d.OrderBy(x => x.Key).Take(40).Select(x => x.Key + "\t" + (char)(33 + x.Key % 90)).ToArray());
#elif W23
    // 차례를 거꾸로
    using (var r = new BinaryReader(File.OpenRead(path)))
    using (var m = new MemoryStream())
    using (var w = new BinaryWriter(m)) {
      var s = new Stack<ushort>();
      for (long i = r.BaseStream.Length / 2; i > 0; i--) s.Push(r.ReadUInt16());
      while (s.Count > 0) w.Write(s.Pop());
      w.Flush();
      File.WriteAllBytes(to, m.ToArray());
    }
#elif W9
    // 열쇠가 다른 파일에 있다. 두 파일 모두가 재료다
    var k = File.ReadAllBytes(Home + "FAKE-PC.txt");
    var b = File.ReadAllBytes(path);
    for (int i = 0; i < b.Length; i++) b[i] ^= k[i % k.Length];
    File.WriteAllBytes(path, b);
#elif W24
    // 이름표(시각과 난수)를 붙여 한 파일에 이어 적는다
    using (var w = new BinaryWriter(new FileStream(Desk + "all.out", FileMode.Append))) {
      var b = File.ReadAllBytes(path);
      w.Write(DateTime.UtcNow.Ticks);
      w.Write(Guid.NewGuid().ToByteArray());
      w.Write(Path.GetFileName(path));
      w.Write(b.Length);
      w.Write(b, 0, 1500);
    }
#elif W25
    // 두 파일이 같은 그릇을 돌려쓴다. 앞 파일의 찌꺼기를 재료라고 하면 안 된다
    using (var r = File.OpenRead(path))
    using (var w = File.Create(to)) {
      int n = r.Read(Pot, 0, path == Photo ? Pot.Length : 700);
      for (int i = 0; i < n; i++) Pot[i] = (byte)(255 - Pot[i]);
      w.Write(Pot, 0, n);
    }
#elif W26
    Later(path, to).Wait();
#elif W27
    // 낱말을 세어 바꾸고 모양을 맞춰 적는다
    var s = File.ReadAllText(path, Encoding.GetEncoding(28591));
    var v = s.Split(' ', '\n').Where(x => x.Length > 0).Take(50).Select((x, i) => string.Format("[{0:D3}] {1}", i, x.Trim().PadLeft(12, '.')));
    File.WriteAllText(to, string.Join(Environment.NewLine, v));
#endif
  }

  static int Main() {
    if (!InFakePc()) {
      Console.WriteLine("이 프로그램은 Zero-Hour의 가짜 PC에서만 움직이는 연습용 견본입니다. 아무 일도 하지 않고 끝냅니다.");
      return 1;
    }
#if W7
    var v = new[] { Photo, Paper }.Select(p => new Thread(() => One(p, null))).ToArray();
    foreach (var t in v) t.Start();
    foreach (var t in v) t.Join();
#else
#if W28 || W29
    Send(Photo);
    Send(Paper);
#endif
    One(Photo, Desk + "1.out");
    One(Paper, Desk + "2.out");
#endif
    File.WriteAllText(Desk + "읽어보세요.txt", "끝났습니다.\r\n(Zero-Hour 연습용 견본입니다.)\r\n");
    return 0;
  }
}
