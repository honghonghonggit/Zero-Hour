Option Explicit
Private g As String
Private Sub P(x)
  g = g & TypeName(x) & ":" & x & "|"
End Sub
Function t_num() As String
  Dim i As Integer, l As Long, d As Double, s As Single, c As Currency, b As Byte, v, w
  g = ""
  i = 7: l = 100000: d = 2.5: s = 1.5: c = 3.25: b = 200
  P i + i: P i + l: P i + d: P i * s: P l * d: P c + i: P b + i: P i / 2: P i \ 2: P l \ 3: P 7.5 \ 2: P -7 \ 2
  P -7 Mod 3: P 7 Mod -3: P 7.6 Mod 3: P 2 ^ 3: P 2 ^ 0.5: P -2 ^ 2: P 2 ^ 3 ^ 2
  P CInt(2.5): P CInt(3.5): P CInt(-2.5): P CLng(1.5): P CLng(0.5): P Int(-2.5): P Fix(-2.5): P Int(2.7)
  P Round(2.5): P Round(3.5): P Round(2.345, 2): P Round(-1.25, 1): P Round(1234.5678, 3)
  P Abs(-5): P Abs(-5.5): P Sgn(-3): P Sgn(0): P Sqr(16): P Sqr(2)
  v = 32767: v = v + 1: P v
  v = 2147483647: v = v + 1: P v
  P 1 / 3: P 2 / 3: P 1E+20: P 1.5E-10: P 123456789012345#: P 1234567890123456#: P 0.1 + 0.2: P 100000 * 100000#
  P CSng(1 / 3): P CSng(16777217): P CSng(0.1)
  P &HFF: P &HFFFF: P &H10000: P &H7FFFFFFF: P &O17: P &HFFFF&
  P Hex(255): P Hex(-1): P Hex(65536): P Oct(8): P Hex(-1&)
  P Val("12abc"): P Val(" 1 2 3"): P Val("&HFF"): P Val("1.5e3x"): P Val("abc"): P Val("-.5")
  P True + 1: P True And 6: P Not 5: P 5 And 3: P 5 Or 3: P 5 Xor 3: P Not True: P 5 Eqv 3: P 5 Imp 3
  P "3" + 4: P "3" * "4": P "3" + "4": P "10" / 4: P 1 & 2
  P CBool("True"): P CBool(5): P CBool("0"): P CByte(255): P CCur(1.23456): P CCur(1) * 3: P CCur(10) / 4
  P 10 > 9: P "10" > "9": P 10 > "9": v = "10": w = 9: P v > w: P 1 = 1.0
  P Exp(1): P Log(10): P Atn(1) * 4: P Sin(1): P Cos(1): P Tan(1)
  P IIf(1 > 2, "a", "b"): P Choose(2, "x", "y", "z"): P Switch(False, 1, True, 2)
  P Empty + 5: P Len(Empty): P IsNumeric("1e5"): P IsNumeric("abc"): P IsNumeric("&HFF"): P IsNumeric("1,234"): P IsNumeric("")
  t_num = g
End Function
