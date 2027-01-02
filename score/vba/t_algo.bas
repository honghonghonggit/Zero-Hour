Option Explicit
Private g As String
Private Const KEY As String = "zero"
Private Sub P(x)
  g = g & x & "|"
End Sub
Private Sub QSort(a, ByVal lo As Long, ByVal hi As Long)
  Dim i As Long, j As Long, p0, t
  i = lo: j = hi: p0 = a((lo + hi) \ 2)
  Do While i <= j
    Do While a(i) < p0: i = i + 1: Loop
    Do While a(j) > p0: j = j - 1: Loop
    If i <= j Then t = a(i): a(i) = a(j): a(j) = t: i = i + 1: j = j - 1
  Loop
  If lo < j Then QSort a, lo, j
  If i < hi Then QSort a, i, hi
End Sub
Private Function XorText(s As String) As String
  Dim i As Long
  For i = 1 To Len(s)
    XorText = XorText & Right("0" & Hex(Asc(Mid(s, i, 1)) Xor Asc(Mid(KEY, (i - 1) Mod Len(KEY) + 1, 1))), 2)
  Next
End Function
Private Function UnHex(s As String) As String
  Dim i
  For i = 1 To Len(s) Step 2
    UnHex = UnHex & Chr(CInt("&H" & Mid(s, i, 2)) Xor Asc(Mid(KEY, ((i - 1) \ 2) Mod Len(KEY) + 1, 1)))
  Next
End Function
Private Function B64(s As String) As String
  Const T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
  Dim i As Long, n As Long
  For i = 1 To Len(s) Step 3
    n = Asc(Mid(s, i, 1)) * 65536
    If i + 1 <= Len(s) Then n = n + Asc(Mid(s, i + 1, 1)) * 256&
    If i + 2 <= Len(s) Then n = n + Asc(Mid(s, i + 2, 1))
    B64 = B64 & Mid(T, n \ 262144 + 1, 1) & Mid(T, ((n \ 4096) And 63) + 1, 1)
    B64 = B64 & IIf(i + 1 <= Len(s), Mid(T, ((n \ 64) And 63) + 1, 1), "=") & IIf(i + 2 <= Len(s), Mid(T, (n And 63) + 1, 1), "=")
  Next
End Function
Private Function Crc(s As String) As Long
  Dim i, j, c As Long
  c = &HFFFFFFFF
  For i = 1 To Len(s)
    c = c Xor Asc(Mid(s, i, 1))
    For j = 1 To 8
      If c And 1 Then c = (((c And &HFFFFFFFE) \ 2) And &H7FFFFFFF) Xor &HEDB88320 Else c = ((c And &HFFFFFFFE) \ 2) And &H7FFFFFFF
    Next
  Next
  Crc = Not c
End Function
Private Function Gcd(a, b): If b = 0 Then Gcd = a Else Gcd = Gcd(b, a Mod b)
End Function
Function t_algo() As String
  Dim a, i, s As String, sieve(100) As Boolean, j, r As Double
  g = ""
  a = Array(5, 3, 9, 1, 7, 3, 8): QSort a, 0, UBound(a): P Join(a, " ")
  s = XorText("attack"): P s: P UnHex(s): P B64("Hello!"): P B64("ab"): P Hex(Crc("123456789")): P Gcd(1071, 462)
  s = "": For i = 2 To 100
    If Not sieve(i) Then s = s & i & " ": For j = i * i To 100 Step i: sieve(j) = True: Next
  Next: P s
  r = 1: For i = 1 To 20: r = r * i: Next: P r
  r = 0: For i = 1 To 1000: r = r + 1 / i: Next: P r
  s = "": i = 2024: Do While i > 0: s = (i Mod 2) & s: i = i \ 2: Loop: P s
  t_algo = g
End Function
