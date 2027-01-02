Option Explicit
Private g As String
Private Type Item
  Name As String
  Qty As Long
  Sub_ As String
End Type
Private m(1 To 2, 0 To 2) As Integer
Private Sub P(x)
  g = g & x & "|"
End Sub
Private Sub Fill(a() As Long)
  Dim i
  For i = LBound(a) To UBound(a): a(i) = i * i: Next
End Sub
Private Function Sum(ParamArray v())
  Dim x, t: For Each x In v: t = t + x: Next: Sum = t
End Function
Private Function Opt(a, Optional b, Optional c As Long = 9)
  If IsMissing(b) Then Opt = a & "-" & c Else Opt = a & b & c
End Function
Private Sub Bump(ByRef q As Item)
  q.Qty = q.Qty + 1
End Sub
Function t_arr() As String
  Dim a() As Long, b, c, i, j, it As Item, jt As Item, list(3) As Item, col As New Collection
  g = ""
  ReDim a(5): Fill a: P a(5): P UBound(a): P LBound(a)
  ReDim Preserve a(7): P a(5): P a(7): ReDim a(2): P a(2)
  For i = 1 To 2: For j = 0 To 2: m(i, j) = i * 10 + j: Next: Next: P m(2, 1): P UBound(m, 1): P UBound(m, 2): P LBound(m, 1)
  b = Array(1, 2, 3): c = b: c(0) = 99: P b(0): P c(0): P UBound(b): P IsArray(b): P IsArray(5)
  b = Array(Array(1, 2), Array(3, 4)): P b(1)(0)
  P Sum(1, 2, 3, 4): P Sum(): P Opt(1): P Opt(1, 2): P Opt(1, , 3): P Opt(a:=1, c:=5)
  it.Name = "pen": it.Qty = 3: jt = it: jt.Qty = 8: P it.Qty: P jt.Name: Bump it: P it.Qty
  list(2) = jt: list(2).Name = "cap": P list(2).Name: P list(2).Qty: P jt.Name: P list(1).Qty
  With list(2): .Qty = .Qty * 2: P .Qty: End With
  col.Add "a": col.Add "b", "kb": col.Add "c", , 1: P col(1): P col("kb"): P col.Count: col.Remove 1: P col(1): col.Add 5, "n", , 1: P col(2): P col.Item("N")
  For Each i In col: P i: Next
  For Each i In m: P i: Next
  Dim d(): ReDim d(1 To 3): d(1) = "x": d(2) = 5: P d(1) & d(2) & d(3): P TypeName(d(3))
  Erase a: Erase m: P m(1, 1)
  ReDim b(2): b(1) = 4: P b(1)
  t_arr = g
End Function
