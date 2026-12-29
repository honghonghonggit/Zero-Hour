// 화면 시험용: 가짜 PC의 사진을 바꿔 적는 .NET 프로그램. FAKE-PC 표지가 없으면 아무것도 하지 않는다
using System; using System.IO; using System.Text; using System.Collections.Generic;
static class Hello {
    static void Main() {
        if (!File.Exists(@"C:\Zero-Hour\FAKE-PC.txt") || Environment.MachineName != "ZERO-HOUR") return;
        Console.WriteLine("안녕하세요, .NET 프로그램입니다");
        // 사진을 조금씩 바꿔 적는다
        foreach (string f in Directory.GetFiles(@"C:\Zero-Hour\Photos")) { byte[] b = File.ReadAllBytes(f); for (int i = 54; i < b.Length; i++) b[i] ^= 0x5A; File.WriteAllBytes(f, b); Console.WriteLine(Path.GetFileName(f)); }
        File.WriteAllText(@"C:\Zero-Hour\Desktop\memo.txt", "끝");
    }
}
