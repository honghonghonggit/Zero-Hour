Option Explicit
Private g As String
Private Sub P(x)
  g = g & x & "|"
End Sub
Private Sub Thrower(n)
  Err.Raise n, "me", "custom " & n
End Sub
Private Function Safe(a, b)
  On Error GoTo bad
  Safe = a / b
  Exit Function
bad:
  Safe = "E" & Err.Number
End Function
Private Sub Deep(n)
  If n = 0 Then Thrower 1000 Else Deep n - 1
End Sub
Function t_err() As String
  Dim a(3) As Integer, i As Integer, v, o As Object, n, tries, by As Byte
  g = ""
  On Error Resume Next
  i = 1 / 0: P Err.Number: Err.Clear: P Err.Number
  a(9) = 1: P Err.Number: Err.Clear
  i = "abc": P Err.Number: Err.Clear
  i = 40000: P Err.Number: Err.Clear
  by = 256: P Err.Number: Err.Clear
  o.Foo: P Err.Number: Err.Clear
  v = CLng("99999999999"): P Err.Number: Err.Clear
  v = Sqr(-1): P Err.Number: Err.Clear
  v = Mid("abc", 0): P Err.Number: Err.Clear
  v = Chr(-1): P Err.Number: Err.Clear
  Thrower 1234: P Err.Number: P Err.Description: P Err.Source: Err.Clear
  Deep 5: P Err.Number: Err.Clear
  v = 5: v = 1 \ 0: P v: Err.Clear
  On Error GoTo 0
  P Safe(6, 3): P Safe(1, 0): P Safe("x", 1)
  On Error GoTo h1
  n = 0
  P 10 / n
  P "skipped?"
  GoTo nxt
h1:
  tries = tries + 1: P "h" & Err.Number
  If tries = 1 Then n = 5: Resume
  Resume Next
nxt:
  On Error GoTo h2
  Error 53
  P "next"
  Error 13
  P "no"
out:
  P Err.Number
  t_err = g
  Exit Function
h2:
  P Err.Number: P Err.Description
  If Err.Number = 53 Then Resume Next
  Resume out
End Function
