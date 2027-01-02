Option Explicit
Private g As String
Private Sub P(x)
  g = g & x & "|"
End Sub
Function t_date() As String
  Dim d As Date, e
  g = ""
  d = DateSerial(2024, 2, 29) + TimeSerial(13, 5, 9)
  P Year(d): P Month(d): P Day(d): P Hour(d): P Minute(d): P Second(d): P Weekday(d): P Weekday(d, 2)
  P CDbl(d): P CLng(DateSerial(1900, 1, 1)): P CDbl(DateSerial(1899, 12, 30)): P CDbl(TimeSerial(6, 0, 0)): P CDbl(DateSerial(1899, 12, 1))
  P Format(d, "yyyy-mm-dd hh:nn:ss"): P Format(d, "yy/m/d"): P Format(d, "h:nn AM/PM"): P Format(d, "dddd, mmmm d"): P Format(d, "ddd mmm"): P Format(d, "hh:mm"): P Format(d, "y"): P Format(d, "q"): P Format(d, "w")
  P Format(DateAdd("m", 12, d), "yyyymmdd"): P Format(DateAdd("m", -1, DateSerial(2024, 3, 31)), "yyyymmdd"): P Format(DateAdd("d", 1, d), "yyyymmdd"): P Format(DateAdd("h", 11, d), "yyyymmddhhnnss"): P Format(DateAdd("ww", 2, d), "yyyymmdd"): P Format(DateAdd("q", 1, d), "yyyymmdd"): P Format(DateAdd("s", -10, d), "hhnnss")
  e = DateSerial(2025, 1, 1)
  P DateDiff("d", d, e): P DateDiff("m", d, e): P DateDiff("yyyy", d, e): P DateDiff("h", d, e): P DateDiff("n", d, e): P DateDiff("s", d, e): P DateDiff("q", d, e): P DateDiff("w", d, e): P DateDiff("ww", d, e)
  P DatePart("q", d): P DatePart("y", d): P DatePart("ww", d): P DatePart("w", d): P DatePart("yyyy", d)
  P Format(DateSerial(2024, 13, 1), "yyyymmdd"): P Format(DateSerial(2024, 1, 0), "yyyymmdd"): P Format(DateSerial(2024, 0, 10), "yyyymmdd"): P Format(DateSerial(99, 1, 1), "yyyy")
  P IsDate("2024-02-30"): P IsDate("2024-02-28"): P IsDate("hello"): P IsDate("12:30"): P IsDate(d)
  P TypeName(d + 1): P TypeName(d - d): P d > e: P TypeName(Now): P TypeName(Date)
  P #1/2/2024# = DateSerial(2024, 1, 2): P #3:04:05 PM# = TimeSerial(15, 4, 5)
  P MonthName(3): P WeekdayName(1): P MonthName(12, True): P CDbl(DateValue("2024-03-05")): P CDbl(TimeValue("18:00:00"))
  t_date = g
End Function
