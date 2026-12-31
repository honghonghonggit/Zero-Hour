// 단추를 누르면 인사하는 작은 창. 웹 화면에서 눌러 본다
using System; using System.Drawing; using System.Windows.Forms;
class Hello : Form {
    readonly TextBox name = new TextBox { Location = new Point(60, 14), Width = 130, TabIndex = 0 }; readonly Label say = new Label { Location = new Point(14, 48), AutoSize = true, Text = "이름을 적고 단추를 눌러 보세요." };
    Hello() { Button go = new Button { Text = "인사", Location = new Point(200, 12) }; go.Click += (s, e) => { say.Text = "안녕하세요, " + name.Text + "님!"; Text = say.Text; }; Controls.AddRange(new Control[] { new Label { Text = "이름", Location = new Point(14, 17), AutoSize = true }, name, go, say }); AcceptButton = go; ClientSize = new Size(290, 80); Text = "C#으로 만든 창"; FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; }
    [STAThread] static void Main() { Application.EnableVisualStyles(); Application.Run(new Hello()); }
}
