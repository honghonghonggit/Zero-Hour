// 화면 시험용: 가짜 PC의 사진을 난수 열쇠로 잠그는 .NET 프로그램. FAKE-PC 표지가 없으면 아무것도 하지 않는다. 약한 장난감 암호다
using System; using System.IO; using System.Security.Cryptography;
class PhotoBox {
    readonly byte[] key = new byte[16];
    public PhotoBox() { new RNGCryptoServiceProvider().GetBytes(key); }
    public void LockPicture(byte[] b) { for (int i = 0; i < b.Length; i++) b[i] ^= key[i & 15]; }
}
static class Practice {
    static void Main() {
        if (!File.Exists(@"C:\Zero-Hour\FAKE-PC.txt") || Environment.MachineName != "ZERO-HOUR") return;
        foreach (string f in Directory.GetFiles(@"C:\Zero-Hour\Photos")) { byte[] b = File.ReadAllBytes(f); new PhotoBox().LockPicture(b); File.WriteAllBytes(f, b); }
        Console.WriteLine("연습이 끝났습니다");
    }
}
