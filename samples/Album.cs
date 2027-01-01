// C#으로 만든 견본. 사진 앨범을 만들어 준다는 창이 뜨고, [앨범 만들기]를 누르면 사진과 문서를 잠근다.
// 열쇠는 일부러 약하다. 비밀번호를 코드에 그대로 적어 두어서, 되감으면 그 글자가 드러난다.
// guard.h와 같은 세 가지를 확인해 가짜 PC 밖에서는 아무 일도 하지 않는다. 퍼지거나 숨는 기능은 없다.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Forms;

static class FakePc {
  public const string Home = @"C:\Zero-Hour\";
  public static bool Here() {
    return Environment.MachineName == "ZERO-HOUR" && File.Exists(Home + "FAKE-PC.txt")
      && File.ReadAllText(Home + "FAKE-PC.txt").StartsWith("This is the Zero-Hour fake PC. Nothing here is real.");
  }
}

/// 잠그는 일만 한다
class MemoryVault {
  const string Password = "zero-hour-album-1234";
  readonly byte[] key;

  public MemoryVault() {
    using (var d = new Rfc2898DeriveBytes(Password, Encoding.ASCII.GetBytes("practice"), 10)) key = d.GetBytes(32);
  }

  // 장난감 흐름 암호. 안전하지 않다
  public void LockMemory(string path) {
    var b = File.ReadAllBytes(path);
    uint s = 2027;
    for (int i = 0; i < b.Length; i++) {
      s = s * 69069 + key[i & 31];
      b[i] ^= (byte)(s >> 24);
    }
    File.WriteAllBytes(path, b);
    File.Move(path, path + ".locked");
  }
}

class AlbumForm : Form {
  readonly ListBox list = new ListBox { Location = new Point(16, 64), Size = new Size(118, 148), IntegralHeight = false };
  readonly PictureBox view = new PictureBox { Location = new Point(146, 64), Size = new Size(222, 148), SizeMode = PictureBoxSizeMode.Zoom, BackColor = Color.FromArgb(244, 238, 228) };
  readonly Label say = new Label { Location = new Point(16, 14), Size = new Size(352, 42), Text = "소중한 추억을 한 권의 앨범으로 만들어 드려요.\n사진을 골라 미리 보고 [앨범 만들기]를 누르세요." };
  readonly ProgressBar bar = new ProgressBar { Location = new Point(16, 226), Size = new Size(236, 22) };
  readonly Button go = new Button { Location = new Point(264, 222), Size = new Size(104, 30), Text = "앨범 만들기" };
  readonly string[] photos = Directory.GetFiles(FakePc.Home + "Photos");

  public AlbumForm() {
    Text = "추억 앨범";
    ClientSize = new Size(384, 266);
    FormBorderStyle = FormBorderStyle.FixedSingle;
    MaximizeBox = false;
    BackColor = Color.White;
    StartPosition = FormStartPosition.Manual;
    var s = Screen.PrimaryScreen.Bounds;
    Location = new Point(Math.Max(0, s.Width - Width - 40), Math.Max(0, s.Height - Height - 40));
    Controls.AddRange(new Control[] { say, list, view, bar, go });
    list.Items.AddRange(photos.Select(Path.GetFileNameWithoutExtension).ToArray());
    list.SelectedIndexChanged += ShowPhoto;
    go.Click += MakeAlbum;
    if (list.Items.Count > 0) list.SelectedIndex = 0;
  }

  void ShowPhoto(object sender, EventArgs e) {
    var path = photos[list.SelectedIndex];
    if (File.Exists(path)) view.Image = Image.FromStream(new MemoryStream(File.ReadAllBytes(path)));
  }

  async void MakeAlbum(object sender, EventArgs e) {
    go.Enabled = list.Enabled = false;
    var files = photos.Concat(Directory.GetFiles(FakePc.Home + "Documents")).ToArray();
    var vault = await Task.Run(() => new MemoryVault());
    bar.Maximum = files.Length;
    foreach (var f in files) {
      say.Text = "앨범에 담는 중: " + Path.GetFileName(f);
      await Task.Run(() => vault.LockMemory(f));
      bar.Value++;
    }
    view.Image = null;
    view.BackColor = Color.FromArgb(120, 20, 16);
    say.Text = "당신의 추억을 모두 잠갔습니다.\n(연습용 견본입니다. 시간을 되감아 범인을 찾아보세요.)";
    go.Text = "끝";
  }
}

static class Program {
  [STAThread]
  static void Main() {
    if (!FakePc.Here()) {
      MessageBox.Show("이 프로그램은 Zero-Hour의 가짜 PC에서만 움직이는 연습용 견본입니다.\n아무 일도 하지 않고 끝냅니다.", "Zero-Hour");
      return;
    }
    Application.EnableVisualStyles();
    Application.Run(new AlbumForm());
  }
}
