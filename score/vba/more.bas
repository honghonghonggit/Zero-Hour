Attribute VB_Name = "more"
' 기본 함수를 문서의 보기와 가장자리 값으로 넓게 두드려 본다(score/vba.py own). 답은 answers.json
Option Explicit
Private g As String
Private Sub P(x)
  g = g & x & "|"
End Sub
Function u_abs() As String
  g = ""
  P Abs("-5.5")
  P Abs(Empty)
  P Abs(True)
  P Abs(CDbl(-3))
  P Abs(CLng(-3))
  P TypeName(Abs("5"))
  u_abs = g
End Function
Function u_asc() As String
  g = ""
  P Asc("~")
  P Asc("abc")
  P Asc(" ")
  P AscW("가")
  u_asc = g
End Function
Function u_cdate() As String
  g = ""
  P CDate("2024-02-29")
  P CDate("1/2/2024")
  P CDate("12:30")
  P CDate(45000.5)
  P CDate("Jan 5, 2020")
  P CDate("5 January 2020")
  P CDate("2020-01-05 13:14:15")
  P CDate(0)
  P CDate("1:02 PM")
  P CDate(-1.5)
  P CDbl(CDate("12/31/1899"))
  P CDate("January 2020")
  P CDate("13/1/2020")
  u_cdate = g
End Function
Function u_cdbl() As String
  g = ""
  P CDbl("1,234.5")
  P CDbl("-1e3")
  P CDbl(" 5 ")
  P CDbl("(5)")
  P CDbl("$5")
  P CDbl(True)
  P CDbl("&H10")
  P CDbl("5-")
  P CDbl(CDate("1/1/1900"))
  u_cdbl = g
End Function
Function u_cdec() As String
  g = ""
  P CDec("1.10")
  P CDec("12345678901234567890")
  P CDec("0.1") + CDec("0.2")
  P CDec(1)/3
  P CDec("79228162514264337593543950335")
  P TypeName(CDec(1))
  P CDec("1234567.89") * 100
  P CDec(-5) \ 2
  u_cdec = g
End Function
Function u_chr() As String
  g = ""
  P Chr(0) = vbNullChar
  P Chr("65")
  P Len(Chr(200))
  P ChrW(-21504)
  P ChrW("97")
  u_chr = g
End Function
Function u_cint() As String
  g = ""
  P CInt("12.5")
  P CInt("13.5")
  P CInt(True)
  P CInt(#1/1/1900#)
  P CInt("&HF")
  P CInt(-0.5)
  P CInt(32767.4)
  P CLng("&HFFFFFFFF")
  P CLng(1234567.5)
  P CInt(1.5)
  P CByte(254.5)
  P CByte("1")
  u_cint = g
End Function
Function u_color() As String
  g = ""
  P QBColor(0)
  P QBColor(7)
  P QBColor(15)
  P RGB(255, 0, 0)
  P RGB(300, 1, 2)
  P RGB(1, 2, 3)
  u_color = g
End Function
Function u_conv() As String
  g = ""
  P StrConv("abc EFG hij", 1)
  P StrConv("abc EFG hij", 2)
  P StrConv("abc EFG hij", 3)
  P StrConv("o'neil mc-donald a.b", 3)
  P StrConv("ABC", 64) = "A" & Chr(0) & "B" & Chr(0) & "C" & Chr(0)
  P LenB(StrConv("ABC", 128))
  u_conv = g
End Function
Function u_cstr() As String
  g = ""
  P CStr(1.10)
  P CStr(#1/2/2024#)
  P CStr(#1/2/2024 3:04:05 PM#)
  P CStr(#3:04:05 PM#)
  P CStr(1/3)
  P CStr(CSng(1.1))
  P CStr(1E15)
  P CStr(1E16)
  P CStr(-0.0001)
  P CStr(CCur(1.5))
  P CStr(CVErr(2007))
  P CStr(Empty)
  P CStr(123456789012#)
  u_cstr = g
End Function
Function u_cverr() As String
  g = ""
  P CStr(CVErr(1))
  P IsError(CVErr(1))
  P TypeName(CVErr(3))
  P CVErr(5) = CVErr(5)
  P CInt(CVErr(2042))
  u_cverr = g
End Function
Function u_dadd() As String
  g = ""
  P DateAdd("yyyy", 1, #2/29/2024#)
  P DateAdd("m", -1, #3/31/2023#)
  P DateAdd("q", 2, #11/30/2023#)
  P DateAdd("d", 400, #1/1/2000#)
  P DateAdd("ww", 2, #1/1/2000#)
  P DateAdd("w", 3, #1/1/2000#)
  P DateAdd("y", 3, #1/1/2000#)
  P DateAdd("n", 90, #1/1/2000#)
  P DateAdd("h", 1.6, #1/1/2000#)
  P DateAdd("m", 2.5, #1/1/2000#)
  P DateAdd("s", 1, "1/1/2000")
  u_dadd = g
End Function
Function u_ddiff() As String
  g = ""
  P DateDiff("yyyy", #12/31/2023#, #1/1/2024#)
  P DateDiff("m", #1/31/2024#, #2/1/2024#)
  P DateDiff("q", #3/31/2024#, #4/1/2024#)
  P DateDiff("d", #1/1/2024 23:00#, #1/2/2024 1:00#)
  P DateDiff("ww", #1/6/2024#, #1/7/2024#)
  P DateDiff("w", #1/1/2024#, #1/15/2024#)
  P DateDiff("h", #1/1/2024 1:59#, #1/1/2024 3:01#)
  P DateDiff("n", #1:00#, #2:30#)
  P DateDiff("s", #1:00#, #1:01#)
  P DateDiff("y", #1/1/2024#, #3/1/2024#)
  P DateDiff("d", #1/5/2024#, #1/1/2024#)
  P DateDiff("ww", #1/7/2024#, #1/8/2024#, vbMonday)
  P DateDiff("ww", #1/10/2024#, #1/1/2024#)
  P DateDiff("w", #1/10/2024#, #1/1/2024#)
  u_ddiff = g
End Function
Function u_dget() As String
  g = ""
  P Day("2/12/1969")
  P Month(0)
  P Year(0)
  P Weekday(#5/6/2024#)
  P Weekday(#5/6/2024#, vbMonday)
  P Weekday(#5/5/2024#, 2)
  P Hour("17:05")
  P Minute(0.5)
  P Second(#1:02:03#)
  P WeekdayName(1)
  P WeekdayName(1, True)
  P WeekdayName(2, False, vbMonday)
  P MonthName(2)
  P MonthName(12, True)
  u_dget = g
End Function
Function u_dpart() As String
  g = ""
  P DatePart("yyyy", #5/6/2024#)
  P DatePart("q", #5/6/2024#)
  P DatePart("m", #5/6/2024#)
  P DatePart("y", #5/6/2024#)
  P DatePart("d", #5/6/2024#)
  P DatePart("w", #5/6/2024#)
  P DatePart("ww", #5/6/2024#)
  P DatePart("h", #5:06:07 PM#)
  P DatePart("n", #5:06:07 PM#)
  P DatePart("s", #5:06:07 PM#)
  P DatePart("ww", #12/31/2023#)
  P DatePart("ww", #1/1/2023#, vbMonday, vbFirstFourDays)
  P DatePart("ww", #1/4/2021#, vbMonday, vbFirstFullWeek)
  P DatePart("w", #5/6/2024#, vbMonday)
  P DatePart("ww", #12/30/2024#, vbMonday, vbFirstFourDays)
  u_dpart = g
End Function
Function u_dser() As String
  g = ""
  P DateSerial(2024, 14, 1)
  P DateSerial(2024, 1, 0)
  P DateSerial(99, 1, 1)
  P DateSerial(29, 1, 1)
  P DateSerial(30, 1, 1)
  P DateSerial(2024, 0, 0)
  P DateSerial(2024, -1, -1)
  P DateSerial(100, 1, 1)
  P TimeSerial(25, 0, 0)
  P TimeSerial(0, -15, 0)
  P TimeSerial(6 - 6, 90, 75)
  P CDbl(TimeSerial(12, 0, 0))
  u_dser = g
End Function
Function u_dval() As String
  g = ""
  P DateValue("1/2/2024 3:04")
  P DateValue("February 12, 1969")
  P DateValue("12-Feb-69")
  P DateValue("2024/5/6")
  P TimeValue("2:24PM")
  P TimeValue("14:24")
  P TimeValue("1/1/2000 3:00")
  P TimeValue("2:24:31 am")
  u_dval = g
End Function
Function u_err() As String
  g = ""
  P Error(11)
  P Error(13)
  P Error(5)
  P Error(9)
  P Error(91)
  P Error(999)
  u_err = g
End Function
Function u_fin() As String
  g = ""
  P Format(Pmt(0.1 / 12, 48, -20000), "0.0000")
  P Format(PV(0.05, 10, -100), "0.0000")
  P Format(FV(0.05, 10, -100, 0, 1), "0.0000")
  P Format(NPer(0.01, -100, 1000), "0.0000")
  P Format(Rate(48, -500, 20000), "0.000000")
  P Format(IPmt(0.1 / 12, 3, 48, -20000), "0.0000")
  P Format(PPmt(0.1 / 12, 3, 48, -20000), "0.0000")
  P DDB(10000, 1000, 5, 2)
  P SLN(10000, 1000, 5)
  P SYD(10000, 1000, 5, 2)
  u_fin = g
End Function
Function u_fmt1() As String
  g = ""
  P Format(1234567.891, "Standard")
  P Format(0.5, "Percent")
  P Format(5, "Currency")
  P Format(1234.5, "Fixed")
  P Format(12345.678, "Scientific")
  P Format(1, "Yes/No")
  P Format(0, "True/False")
  P Format(1, "On/Off")
  P Format(5459.4, "##,##0.00")
  P Format(334.9, "###0.00")
  P Format(5, "0.00%")
  P Format("HELLO", "<")
  P Format("This is it", ">")
  P Format(0.05, "0%")
  P Format(-5, "0.0")
  P Format(-1234.5, "#,##0.0;(#,##0.0)")
  P Format(1e10, "0")
  P Format(12, "\\a0")
  P Format(12, "0 ""kg""")
  P Format("", "@@")
  P Format(123, "@@@@@")
  P Format(1234, "#,")
  P Format(1234567, "0.0,,")
  P Format(0, "#")
  P Format(0.1, "0.")
  P Format(1.5, "")
  P Format(True, "")
  P Format(Empty, "0")
  u_fmt1 = g
End Function
Function u_fmt2() As String
  g = ""
  P Format(#1/2/2003 4:05:06 PM#, "General Date")
  P Format(#1/2/2003#, "Long Date")
  P Format(#1/2/2003#, "Medium Date")
  P Format(#1/2/2003#, "Short Date")
  P Format(#4:05:06 PM#, "Long Time")
  P Format(#4:05:06 PM#, "Medium Time")
  P Format(#4:05:06 PM#, "Short Time")
  P Format(#1/2/2003#, "d dd ddd dddd")
  P Format(#1/2/2003#, "m mm mmm mmmm")
  P Format(#1/2/2003#, "yy yyyy")
  P Format(#1/2/2003#, "w ww y")
  P Format(#4:05:06 PM#, "h hh")
  P Format(#4:05:06 PM#, "h hh AM/PM")
  P Format(#4:05:06 AM#, "h a/p")
  P Format(#1/2/2003#, "ddddd")
  P Format(#1/2/2003#, "dddddd")
  P Format(#4:05:06 PM#, "ttttt")
  P Format(#1/2/2003#, "c")
  P Format("2003-01-02", "mm/dd/yyyy")
  P Format(37623, "yyyy")
  u_fmt2 = g
End Function
Function u_fnum() As String
  g = ""
  P FormatNumber("12.2", 2, vbFalse, vbFalse, vbFalse)
  P FormatNumber("-.2", 20, vbTrue, vbFalse, vbFalse)
  P FormatNumber("-0.2", 20, vbFalse, vbFalse, vbFalse)
  P FormatNumber("-0.2", -1, vbTrue, vbTrue, vbFalse)
  P FormatNumber("-12345678", -1, vbUseDefault, vbUseDefault, vbTrue)
  P FormatPercent("12.2", 2, vbFalse, vbFalse, vbFalse)
  P FormatPercent("-.2", 20, vbTrue, vbFalse, vbFalse)
  P FormatCurrency(5.5)
  P FormatDateTime(#1/2/2003 4:05:06 PM#)
  P FormatDateTime(#1/2/2003#, vbLongDate)
  P FormatDateTime(#1/2/2003#, vbShortDate)
  P FormatDateTime(#4:05:06 PM#, vbLongTime)
  P FormatDateTime(#4:05:06 PM#, vbShortTime)
  u_fnum = g
End Function
Function u_hex() As String
  g = ""
  P Hex(9)
  P Hex(10)
  P Hex(459)
  P Hex("16")
  P Hex(0)
  P Hex(-5.5)
  P Hex(2147483647)
  P Oct(4)
  P Oct(459)
  P Oct(-1)
  P Hex(CByte(200))
  u_hex = g
End Function
Function u_instr() As String
  g = ""
  P InStr(4, "XXpXXpXXPXXP", "P", 1)
  P InStr(1, "XXpXX", "W")
  P InStr("", "a")
  P InStr(0 + 1, "", "")
  P InStr(20, "abc", "b")
  P InStr(3, "abc", "")
  P InStrRev("the quick", "")
  P InStrRev("", "a")
  P InStrRev("abcabc", "C", -1, 1)
  P InStrRev("abcabc", "b", 1)
  P InStrRev("abc", "c", 9)
  P InStrB("abc", "b")
  u_instr = g
End Function
Function u_isnum() As String
  g = ""
  P IsNumeric("45")
  P IsNumeric("45 Help")
  P IsNumeric("1.2.3")
  P IsNumeric("$1")
  P IsNumeric(Empty)
  P IsNumeric(True)
  P IsNumeric(#1/1/2000#)
  P IsNumeric(" 12 ")
  P IsNumeric("-5")
  P IsNumeric("5-")
  P IsNumeric("+")
  P IsDate("12/1/2009")
  P IsDate("February 29, 2009")
  P IsDate("13:00")
  P IsDate("25:00")
  P IsDate(5)
  P IsDate("hello")
  P IsDate("2024-13-01")
  P IsDate("1/1")
  P IsNull(Null)
  P IsNull("")
  P IsEmpty("")
  P IsObject(Nothing)
  P IsArray("a")
  u_isnum = g
End Function
Function u_like() As String
  g = ""
  P "aBBBa" Like "a*a"
  P "F" Like "[A-Z]"
  P "F" Like "[!A-Z]"
  P "a2a" Like "a#a"
  P "aM5b" Like "a[L-P]#[!c-e]"
  P "BAT123khg" Like "B?T*"
  P "CAT123khg" Like "B?T*"
  P "" Like ""
  P "" Like "*"
  P "a" Like ""
  P "a-b" Like "a[-]b"
  P "]" Like "]"
  P "x?" Like "x[?]"
  P "ab" Like "a[]b"
  u_like = g
End Function
Function u_ops() As String
  g = ""
  P 5 & "a"
  P "5" + 3
  P "5" & 3
  P 7 / 2
  P -7 \ 2
  P 7 Mod 2.6
  P -7 Mod 3
  P 1.5 + True
  P Null & "a"
  P IsNull(Null + 1)
  P "b" > "a"
  P "a" = "A"
  P True = -1
  P "1" = 1
  P Empty = ""
  P Empty = 0
  P #1/2/2000# - #1/1/2000#
  P #1/1/2000# + 1
  P 2 ^ -1
  P (-8) ^ 3
  P 10 \ 2.5
  P 9.9 \ 3
  P 5 + "2.5"
  P "10" > 9
  P 1 = 1.0000000001
  u_ops = g
End Function
Function u_part() As String
  g = ""
  P Partition(20, 0, 98, 5)
  P Partition(-1, 0, 99, 5)
  P Partition(100, 0, 99, 5)
  P Partition(0, 0, 99, 5)
  P Partition(267, 0, 1000, 10)
  P Partition(5, 1, 10, 1)
  u_part = g
End Function
Function u_round() As String
  g = ""
  P Round(0.5)
  P Round(1.5)
  P Round(-0.5)
  P Round(2.675, 2)
  P Round(1.005, 2)
  P Round(25, 0)
  P Round(123.456, 1)
  P Int("5.7")
  P Fix(-99.8)
  P Int(-99.2)
  P Fix("3.9")
  P Int(Empty)
  P Sgn("-4")
  P Sgn(0.1)
  u_round = g
End Function
Function u_sel() As String
  g = ""
  P Choose(1, "a", "b")
  P IsNull(Choose(3, "a", "b"))
  P Choose(2.9, "a", "b", "c")
  P Switch(False, 1, 1 = 1, "x")
  P IsNull(Switch(False, 1))
  P IIf(0, 1, 2)
  P IIf("True", 1, 2)
  P IIf(Null, 1, 2)
  u_sel = g
End Function
Function u_split() As String
  g = ""
  P Join(Split("Hello world"), "/")
  P Join(Split("a,b,c", ",", -1), "/")
  P UBound(Split("a,b", ",", 0))
  P Join(Split("aXbxc", "x", -1, 1), "/")
  P Join(Split("abc", ""), "/")
  P Join(Array("a", 1, True), "-")
  P Join(Array("a", "b"))
  P Join(Array("a", "b"), "")
  P UBound(Filter(Array("a", "b"), "z"))
  P Join(Filter(Array("ab", "b", "Ac"), "a", False), ",")
  P Join(Filter(Array("ab", "b", "Ac"), "a", True, 1), ",")
  u_split = g
End Function
Function u_str() As String
  g = ""
  P Left("sir", 10)
  P Left("sir", 0)
  P Right("abc", 9)
  P Mid("London", 2, 3)
  P Mid("abc", 2, 0)
  P LCase("ABC Def")
  P LTrim(" a ") & "."
  P Str(-5.3)
  P Str(0)
  P Str(1e20)
  P Str(459.65)
  P Str(#1/1/2000#)
  P StrComp("A", "a")
  P StrComp("A", "a", 1)
  P StrComp("", "")
  P StrComp("a", "B", 0)
  P StrComp("a", "B", 1)
  P StrReverse("")
  P String(3, "abc")
  P String(0, "a")
  P String(2, 321)
  P Space(0) & "x"
  P Replace("abcbcdBc", "bc", "ef")
  P Replace("abcbcdbc", "bc", "ef", 1, 2)
  P Replace("abcbcdBc", "BC", "ef", 3, -1, 1)
  P Replace("", "a", "b")
  P Replace("abc", "", "x")
  P Replace("abcabc", "b", "", 3)
  P UCase("abc 1")
  P Len(5)
  P Len(5.5)
  P Len(True)
  P LenB("ab")
  u_str = g
End Function
Function u_val() As String
  g = ""
  P Val("2457")
  P Val(" 2 45 7")
  P Val("24 and 57")
  P Val("&HFFFF")
  P Val("&O10")
  P Val("1e")
  P Val("1e-2")
  P Val("")
  P Val(".")
  P Val("-")
  P Val("1.2.3")
  P Val("&HFFFF&")
  P Val("1d2")
  P Val("$5")
  u_val = g
End Function
Function u_vart() As String
  g = ""
  P VarType(1)
  P VarType(1&)
  P VarType(1.5)
  P VarType("a")
  P VarType(True)
  P VarType(Empty)
  P VarType(Null)
  P VarType(Array(1))
  P VarType(Nothing)
  P VarType(#1/1/2000#)
  P VarType(CVErr(1))
  P VarType(CByte(1))
  P VarType(CCur(1))
  P VarType(CDec(1))
  P VarType(1!)
  P TypeName(Null)
  P TypeName(Empty)
  P TypeName(Array(1))
  P TypeName(Nothing)
  P TypeName(#1/1/2000#)
  P TypeName(CCur(1))
  u_vart = g
End Function
