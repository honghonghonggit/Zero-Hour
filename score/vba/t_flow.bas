Option Explicit
Private g As String
Private Sub P(x)
  g = g & x & "|"
End Sub
Function Fib(ByVal n As Integer) As Long
  If n < 2 Then
    Fib = n
  Else
    Fib = Fib(n - 1) + Fib(n - 2)
  End If
End Function
Sub Swap(a, b)
  Dim t: t = a: a = b: b = t
End Sub
Sub Keep(ByVal a)
  a = a * 2
End Sub
Function Early(n)
  Dim i
  For i = 1 To 100
    If i * i > n Then Early = i: Exit Function
  Next
  Early = -1
End Function
Function t_flow() As String
  Dim i, j, s, k As Integer, a, b, x As Double
  g = ""
  For i = 1 To 10 Step 3: s = s & i & " ": Next: P s: P i
  s = "": For i = 5 To 1 Step -2: s = s & i: Next i: P s
  s = "": For i = 3 To 1: s = "never": Next: P s
  For x = 0 To 1 Step 0.25: P x: Next
  For i = 1 To 3: For j = 1 To 3
    If j = 2 Then Exit For
    P i * 10 + j
  Next j, i
  i = 0: Do While i < 3: i = i + 1: If i = 2 Then Exit Do
  Loop: P i
  i = 0: Do: i = i + 1: Loop Until i >= 4: P i
  i = 10: Do Until i < 7: i = i - 1: Loop: P i
  i = 0: Do: i = i + 2: Loop While i < 7: P i
  i = 0: While i < 5: i = i + 1: Wend: P i
  For i = 1 To 9
    Select Case i
      Case 1: P "one"
      Case 2, 3: P "few"
      Case 4 To 6: P "some"
      Case Is >= 8: P "many"
      Case Else: P "seven"
    End Select
  Next
  Select Case "banana"
    Case "apple": P 1
    Case "a" To "c": P 2
  End Select
  a = 1: b = "two": Swap a, b: P a: P b
  Keep b: P b
  k = 7: Keep k: P k
  P Fib(15): P Early(50): P Early(99999)
  i = 0
again:
  i = i + 1
  If i < 4 Then GoTo again
  P i
  For i = 1 To 4
    On i GoTo l1, l2, l3
    P "over": GoTo fin
l1: P "L1": GoTo fin
l2: P "L2": GoTo fin
l3: P "L3"
fin:
  Next
  GoSub subr: GoSub subr: P "after"
  If True Then P "t" Else P "f"
  If 0 Then P "t" Else If 1 Then P "ei" Else P "f"
  If Not (1 > 2) And 3 <> 4 Then
    P "and"
  ElseIf 1 Then
    P "no"
  End If
  t_flow = g
  Exit Function
subr:
  P "sub"
  Return
End Function
