Option Explicit
Private g As String
Private Sub P(x)
  g = g & x & "|"
End Sub
Function t_str() As String
  Dim s As String, i, a, f As String * 5
  g = ""
  s = "Hello World"
  P Len(s): P Left(s, 3): P Right(s, 3): P Mid(s, 3, 4): P Mid(s, 7): P Mid(s, 50): P UCase(s): P LCase(s)
  P InStr(s, "o"): P InStr(6, s, "o"): P InStr(s, "zz"): P InStr(1, s, "WORLD", 1): P InStr(s, ""): P InStrRev(s, "o"): P InStrRev(s, "o", 7): P InStrRev(s, "x")
  P Replace(s, "l", "L"): P Replace(s, "l", "", 1, 2): P Replace(s, "L", "_", 1, -1, 1): P Replace(s, "World", "")
  P Trim("  a b  "): P LTrim("  a "): P RTrim(" a  ") & "<"
  P StrReverse("abc"): P String(3, "x"): P Space(3) & "|": P String(2, 65)
  P Asc("A"): P Chr(66): P AscW("B"): P ChrW(44032): P AscW(ChrW(44032))
  P StrComp("a", "B"): P StrComp("a", "A", 1): P StrComp("b", "a")
  P Join(Split("a,b,,c", ","), "/"): P UBound(Split("a,b,c", ",")): P UBound(Split("", ",")): P Join(Split("a-b-c-d", "-", 2), "/")
  Mid(s, 1, 5) = "HELLO": P s: Mid(s, 7) = "xy": P s
  f = "abcdefgh": P f: f = "ab": P "[" & f & "]"
  P "abc" Like "a*": P "abc" Like "a?c": P "a1c" Like "a#c": P "abc" Like "[a-c]bc": P "abc" Like "[!a]bc": P "ABC" Like "abc": P "a*c" Like "a[*]c"
  P StrConv("hello world", 3): P StrConv("Abc", 1): P StrConv("Abc", 2)
  P Str(5): P Str(-5): P Str(0.5): P Str(1.5): P CStr(0.5): P CStr(True): P CStr(1000000)
  P Format(1234.5, "0.00"): P Format(1234.5, "#,##0"): P Format(0.256, "0.0%"): P Format(5, "000"): P Format(-5, "0;(0)"): P Format(0, "0;(0);zero")
  P Format(1234.5, "#,##0.00"): P Format(0.5, "#.##"): P Format(12, "0.0#"): P Format(1234567, "0.00E+00"): P Format("abc", ">@@@@"): P Format("abc", "@@@@@")
  P Filter(Array("apple", "bob", "ape"), "ap")(1)
  For Each i In Array(3, "x", 2.5): P i: Next
  P "a" & vbTab & "b": P "q""q": P "a" < "b": P "a" < "B": P "Z" < "a"
  P Len("한글"): P Mid("가나다라", 2, 2): P InStr("가나다", "다")
  P FormatNumber(1234.567, 1): P FormatPercent(0.1234, 1)
  P Hex(Asc("z")): P Chr(Asc("a") + 1): P LCase(ChrW(192) & ChrW(201)): P UCase("stra" & ChrW(223) & "e")
  t_str = g
End Function
