Attribute VB_Name = "host"
' 매크로가 쓰는 윈도우 기능의 시험. 바라는 답을 나란히 적고, 다르면 그것만 알린다(score/vba.py own).
' 가짜 PC에서만 돌고 C:\Zero-Hour\Temp 아래만 건드린다
Option Explicit
Private Declare PtrSafe Function GetTickCount Lib "kernel32" () As Long
Private Declare PtrSafe Function lstrlenA Lib "kernel32" (ByVal s As String) As Long
Private Declare PtrSafe Function GetEnvA Lib "kernel32" Alias "GetEnvironmentVariableA" (ByVal n As String, ByVal b As String, ByVal z As Long) As Long
Private Declare PtrSafe Function SetEnvA Lib "kernel32" Alias "SetEnvironmentVariableA" (ByVal n As String, ByVal v As String) As Long
Private Declare PtrSafe Sub Fill Lib "kernel32" Alias "RtlFillMemory" (p As Any, ByVal n As Long, ByVal b As Byte)
Private Declare PtrSafe Sub CopyMemory Lib "kernel32" Alias "RtlMoveMemory" (d As Any, s As Any, ByVal n As Long)
Private Declare PtrSafe Function GetCursorPos Lib "user32" (p As POINTAPI) As Long
Private Declare PtrSafe Function EnumWindows Lib "user32" (ByVal f As LongPtr, ByVal l As LongPtr) As Long
Private Declare PtrSafe Sub Nope Lib "kernel32" Alias "NoSuchThingA" ()
Private Type POINTAPI
  x As Long
  y As Long
End Type
Private Type Rec
  id As Integer
  v As Double
  tag As String * 4
End Type
Private n As Long, bad As String
Private Const D As String = "C:\Zero-Hour\Temp\vbtest"
Private Sub T(name As String, got, want)
  n = n + 1
  If CStr(got) <> CStr(want) Or Err.Number <> 0 Then bad = bad & name & ": " & got & " <> " & want & IIf(Err.Number, " E" & Err.Number & " " & Err.Description, "") & vbLf
  Err.Clear
End Sub
Private Sub E(name As String, want As Long)
  n = n + 1
  If Err.Number <> want Then bad = bad & name & ": E" & Err.Number & " <> E" & want & vbLf
  Err.Clear
End Sub
Private Function Text(f As String) As String
  Dim k As Integer: k = FreeFile
  Open f For Binary Access Read As #k: Text = Space(LOF(k)): Get #k, , Text: Close #k
End Function
Function t_host() As String
  Dim f As Integer, s As String, i As Long, b() As Byte, c() As Byte, v, o As Object, fso As Object, x As Object, r As Rec, q As Rec, a, e1, g As POINTAPI
  n = 0: bad = ""
  If Environ("COMPUTERNAME") <> "ZERO-HOUR" Or Dir("C:\t\FAKE-PC.txt") = "" Then t_host = "not the fake PC": Exit Function
  On Error Resume Next
  Set fso = CreateObject("Scripting.FileSystemObject"): T "fso", TypeName(fso), "FileSystemObject"
  If fso.FolderExists(D) Then fso.DeleteFolder D, True
  MkDir D: T "mkdir", fso.FolderExists(D), True
  MkDir D: E "mkdir again", 75
  MkDir D & "\no\deep": E "mkdir deep", 76
  ' 글로 쓰고 읽기
  f = FreeFile: T "freefile", f, 1
  Open D & "\a.txt" For Output As #f
  Print #f, "one"; 2; "three", 4: Print #f, "한글": Write #f, "q", 5, True, #1/2/2024#, Null
  Print #f, Tab(5); "x"; Spc(3); "y": Print #f,: Print #f, "last";
  Close #f
  T "print", Text(D & "\a.txt"), "one 2 three    4 " & vbCrLf & "한글" & vbCrLf & """q"",5,#TRUE#,#2024-01-02#,#NULL#" & vbCrLf & "    x   y" & vbCrLf & vbCrLf & "last"
  T "filelen", FileLen(D & "\a.txt"), 76
  Open D & "\a.txt" For Append As #1: Print #1, "+more": Close
  Open D & "\a.txt" For Input As #1: i = 0: Do Until EOF(1): Line Input #1, s: i = i + 1: Loop: Close #1: T "lines", i & s, "6last+more"
  Open D & "\c.csv" For Output As #1: Write #1, "a,b", 1.5, False: Close #1
  Open D & "\c.csv" For Input As #1: Input #1, s, v, a: Close #1: T "input", s & v & a, "a,b1.5False"
  Open D & "\none.txt" For Input As #1: E "open none", 53
  Print #9, "x": E "bad number", 52
  Open D & "\a.txt" For Input As #1: Open D & "\a.txt" For Output As #1: E "already open", 55: Print #1, "x": E "bad mode", 54: Close
  ' 바이트로
  ReDim b(0 To 255): For i = 0 To 255: b(i) = i: Next
  Open D & "\b.bin" For Binary As #1: Put #1, , b: Put #1, 11, &H4142: T "seek", Seek(1), 13: T "loc", Loc(1), 12: T "lof", LOF(1), 256: Close #1
  Open D & "\b.bin" For Binary As #1: ReDim c(0 To LOF(1) - 1): Get #1, , c: Close #1: T "get", c(0) & "," & c(10) & "," & c(11) & "," & c(255), "0,66,65,255"
  For i = 0 To UBound(c): c(i) = c(i) Xor &H5A: Next
  Open D & "\b.bin" For Binary As #1: Put #1, 1, c: Close #1: T "xor", Asc(Mid(Text(D & "\b.bin"), 1, 1)), 90
  r.id = 7: r.v = 2.5: r.tag = "abcdef": T "fixed", r.tag, "abcd"
  Open D & "\r.dat" For Random As #1 Len = Len(r): Put #1, 3, r: Get #1, 3, q: Close #1: T "random", q.id & q.v & q.tag & FileLen(D & "\r.dat"), "72.5abcd42"
  b = "가A": T "bytes of text", UBound(b) & "," & b(0) & "," & b(1) & "," & b(2), "3,0,172,65": s = b: T "text of bytes", s, "가A"
  b = StrConv("가A", vbFromUnicode): T "ansi", UBound(b) & "," & b(0) & "," & b(1), "2,176,161": T "unicode", StrConv(b, vbUnicode), "가A"
  ' 파일 이름, 지우기, 옮기기
  T "dir", Dir(D & "\*.txt"), "a.txt": T "dir next", Dir, ""
  s = "": v = Dir(D & "\*"): Do While v <> "": s = s & v & " ": v = Dir: Loop: T "dir all", s, "a.txt b.bin c.csv r.dat "
  Name D & "\a.txt" As D & "\a2.txt": T "name", Dir(D & "\a2.txt") & Dir(D & "\a.txt"), "a2.txt"
  FileCopy D & "\a2.txt", D & "\a3.txt": T "copy", FileLen(D & "\a3.txt"), FileLen(D & "\a2.txt")
  Kill D & "\a2.txt": T "kill", Dir(D & "\a2.txt"), "": Kill D & "\a2.txt": E "kill none", 53
  Kill D & "\*.csv": T "kill many", fso.FileExists(D & "\c.csv"), False
  SetAttr D & "\a3.txt", vbReadOnly: T "attr", GetAttr(D & "\a3.txt") And 1, 1: SetAttr D & "\a3.txt", vbNormal: T "dir attr", GetAttr(D) And vbDirectory, 16
  RmDir D: E "rmdir full", 75
  ChDir D: T "curdir", CurDir, D: ChDir "C:\"
  T "datetime", Int(FileDateTime(D & "\a3.txt")) = Date, True
  ' 물건들
  With fso.CreateTextFile(D & "\t.txt", True): .WriteLine "first": .Write "second": .Close: End With
  T "ts", fso.OpenTextFile(D & "\t.txt").ReadAll, "first" & vbCrLf & "second"
  s = "": For Each x In fso.GetFolder(D).Files: s = s & x.Name & x.Size & " ": Next: T "each file", s, "a3.txt83 b.bin256 r.dat42 t.txt13 "
  Set o = CreateObject("Scripting.Dictionary"): o.Add "k", 1: o("z") = 2: o("k") = o("k") + 5
  s = "": For Each v In o: s = s & v & o(v): Next: T "dict", s & o.Count & o.Exists("q"), "k6z22False": a = o.Keys: T "keys", a(1) & UBound(a), "z1": o.Add "k", 1: E "dict twice", 457
  Set o = CreateObject("WScript.Shell"): T "expand", o.ExpandEnvironmentStrings("%COMPUTERNAME%"), "ZERO-HOUR"
  T "run", o.Run("cmd /c echo hi> " & D & "\cmd.txt", 0, True), 0: T "cmd", Text(D & "\cmd.txt"), "hi" & vbCrLf
  T "exec", o.Exec("cmd /c echo out").StdOut.ReadAll, "out" & vbCrLf
  o.RegWrite "HKCU\Software\ZeroHourTest\a", 5, "REG_DWORD": T "reg", o.RegRead("HKCU\Software\ZeroHourTest\a"), 5
  T "desktop", o.SpecialFolders("Desktop"), "C:\Zero-Hour\Desktop"
  T "shell", Shell("cmd /c echo s> " & D & "\s.txt", vbHide) <> 0, True
  For i = 1 To 50: If fso.FileExists(D & "\s.txt") Then If FileLen(D & "\s.txt") Then Exit For
    Sleepy 100: Next: T "shell out", Text(D & "\s.txt"), "s" & vbCrLf
  v = Shell("no-such-program.exe"): E "shell none", 53
  SaveSetting "ZH", "s", "k", "v1": T "setting", GetSetting("ZH", "s", "k") & GetSetting("ZH", "s", "none", "def"), "v1def"
  Set o = CreateObject("ADODB.Stream"): o.Type = 1: o.Open: b = StrConv("bytes", vbFromUnicode): o.Write b: o.SaveToFile D & "\st.bin", 2: o.Close: T "stream", Text(D & "\st.bin"), "bytes"
  o.Type = 1: o.Open: o.LoadFromFile D & "\st.bin": b = o.Read: T "stream read", UBound(b) & Chr(b(0)), "4b"
  Set o = CreateObject("MSXML2.DOMDocument"): Set x = o.createElement("b"): x.DataType = "bin.base64": x.Text = "aGVsbG8=": b = x.nodeTypedValue: T "base64", StrConv(b, vbUnicode), "hello"
  x.nodeTypedValue = b: T "base64 back", x.Text, "aGVsbG8="
  Set o = CreateObject("No.Such.Thing"): E "no object", 429
  Set o = CreateObject("VBScript.RegExp"): o.Pattern = "(\d+)-(\w)": o.Global = True: T "regexp", o.Replace("a12-b 3-c", "$2$1") & o.Execute("a12-b 3-c").Count & o.Execute("a12-b")(0).SubMatches(0), "ab12 c3212"
  ' 윈도우 함수를 곧바로
  T "lstrlen", lstrlenA("abc가"), 5: s = String(64, vbNullChar): i = GetEnvA("COMPUTERNAME", s, 64): T "buffer", Left(s, i), "ZERO-HOUR"
  T "hangul api", SetEnvA("ZHK", "가나") & Environ("ZHK"), "1가나"
  T "tick", GetTickCount() > 0, True: ReDim b(3): Fill b(0), 4, 9: T "fill", b(0) + b(3), 18
  i = &H1020304: CopyMemory b(0), i, 4: T "copy memory", b(0) & b(3), "41": T "last error", Err.LastDllError >= 0, True
  T "struct", GetCursorPos(g), 1: T "ptrsafe", LenB(g), 8
  Call Nope: E "no entry", 453
  T "callback", EnumWindows(AddressOf Seen, 5) <> 2, True
  T "user", Environ("USERNAME") <> "", True: T "app", Application.Name & TypeName(Application), "Microsoft ExcelApplication"
  Close: fso.DeleteFolder D, True: T "gone", fso.FolderExists(D), False
  t_host = n - Lines(bad) & "/" & n & vbLf & bad
End Function
Private Function Lines(s As String) As Long
  Lines = Len(s) - Len(Replace(s, vbLf, ""))
End Function
Function Seen(ByVal h As LongPtr, ByVal l As LongPtr) As Long
  Seen = IIf(l = 5, 1, 0)
End Function
Private Sub Sleepy(ms As Long)
  Application.Wait Now + ms / 86400000#
End Sub
