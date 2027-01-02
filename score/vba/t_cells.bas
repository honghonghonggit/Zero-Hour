Attribute VB_Name = "t_cells"
Option Explicit
Private o As String
Private Sub P(ParamArray a())
  Dim i
  For i = LBound(a) To UBound(a)
    If IsError(a(i)) Then
      o = o & CStr(a(i)) & "|"
    Else
      o = o & a(i) & "|"
    End If
  Next
End Sub
Private Function Fresh(nm) As Worksheet
  Set Fresh = Worksheets.Add(After:=Worksheets(Worksheets.Count))
  Fresh.Name = nm
End Function
Function t_cell_values()
  Dim w As Worksheet, r As Range, v, i
  o = "": Set w = Fresh("v")
  w.Range("A1").Value = "hello": w.Cells(2, 1) = 3.5: w.[A3] = True: w.Range("A4") = "12": w.Range("A5") = "1,234": w.Range("A6") = "50%"
  P w.Range("A1"), w.Cells(2, "A").Value, w.Range("A3").Value, TypeName(w.Range("A4").Value), w.Range("A5").Value, w.Range("A6").Value, w.Range("A6").Text
  w.Range("B1").NumberFormat = "@": w.Range("B1") = "0012": P w.Range("B1").Value, TypeName(w.Range("B1").Value), IsEmpty(w.Range("Z9")), Len(w.Range("Z9").Value)
  w.Range("C1") = DateSerial(2024, 3, 5): P TypeName(w.Range("C1").Value), w.Range("C1").Value2, w.Range("C1").Text, TypeName(w.Range("C1").Value2)
  w.Range("C2") = CVErr(2042): P IsError(w.Range("C2").Value), w.Range("C2").Text
  Set r = w.Range("D1:F2"): r.Value = Array(1, 2, 3): v = r.Value: P UBound(v, 1), UBound(v, 2), v(2, 3), r.Count, r.Rows.Count, r.Columns.Count
  w.Range("D3:E4").Value = [{1,2;3,4}]: P w.Range("D4"), w.Range("E3"), WorksheetFunction.Sum(w.Range("D1:F4"))
  Dim a(1 To 2, 1 To 2): a(1, 1) = "x": a(2, 2) = 9: w.Range("H1").Resize(2, 2) = a: P w.Range("H1"), w.Range("I2"), IsEmpty(w.Range("H2"))
  w.Range("A1:A3").ClearContents: P IsEmpty(w.Range("A1")), w.Range("A4").Value, WorksheetFunction.CountA(w.Range("A:A"))
  For Each v In w.Range("D1:E2"): i = i * 10 + v: Next: P i
  For Each r In w.Range("D1:E2").Cells: P r.Address(False, False): Next
  t_cell_values = o
End Function
Function t_cell_places()
  Dim w As Worksheet, r As Range
  o = "": Set w = Fresh("p"): w.Range("B2:D5").Value = 1: w.Range("F9") = 2
  Set r = w.Range("B2:D5"): P r.Address, r.Address(0, 0), r.Address(True, False), r.Address(ReferenceStyle:=xlR1C1), r.Row, r.Column
  P w.UsedRange.Address, w.Range("C3").CurrentRegion.Address, w.Cells(Rows.Count, 2).End(xlUp).Row, w.Range("B2").End(xlDown).Row, w.Range("B2").End(xlToRight).Column, w.Cells(2, Columns.Count).End(xlToLeft).Address
  P r.Offset(1, 2).Address, r.Resize(1).Address, r.Cells(2, 2).Address, r.Cells(4).Address, r(1, 0).Address, r.Rows(2).Address, r.Columns(3).Address, r.EntireRow.Address, r.EntireColumn.Address
  P Intersect(r, w.Range("C:C")).Address, Union(r, w.Range("F9")).Address, Union(r, w.Range("F9")).Areas.Count, (Intersect(r, w.Range("Z1")) Is Nothing), w.Range("B2", "D5").Address, w.Range(w.Cells(1, 1), w.Cells(3, 2)).Address
  P w.Range("A1,C3:D4").Address, w.Range("A1,C3:D4").Count, w.Columns(2).Address, w.Columns("B:C").Address, w.Rows("2:3").Address, w.Rows(4).Address, r.Parent.Name, r.Worksheet.Index = Worksheets.Count
  P w.UsedRange.SpecialCells(xlCellTypeLastCell).Address, w.UsedRange.SpecialCells(xlCellTypeConstants).Count, w.Range("B2:B5").Find(1).Address, (w.Range("B2:B5").Find(77) Is Nothing), w.Range("AA10").Column, w.Range("XFD1").Column
  t_cell_places = o
End Function
Function t_cell_formulas()
  Dim w As Worksheet, i
  o = "": Set w = Fresh("f"): For i = 1 To 5: w.Cells(i, 1) = i * 10: Next
  w.Range("B1").Formula = "=SUM(A1:A5)": w.Range("B2") = "=A1*2": w.Range("B3").FormulaR1C1 = "=RC[-1]+R1C1": P w.Range("B1"), w.Range("B2"), w.Range("B3"), w.Range("B3").Formula, w.Range("B2").FormulaR1C1, w.Range("B1").HasFormula
  w.Range("A1") = 100: P w.Range("B1"), w.Range("B2"), w.Range("B3")
  w.Range("C1:C5").Formula = "=A1+$A$1": P w.Range("C5").Formula, w.Range("C5"), w.Range("C2")
  w.Range("D1").Formula = "=IF(A1>50,""big"",""small"")&TEXT(0.5,""0.0%"")": P w.Range("D1")
  w.Range("D2").Formula = "=VLOOKUP(30,A1:C5,3,FALSE)": w.Range("D3").Formula = "=1/0": w.Range("D4").Formula = "=IFERROR(D3,""none"")": P w.Range("D2"), w.Range("D3"), w.Range("D4"), w.Range("D3").Text
  w.Range("D5").Formula = "=twice(A2)+1": P w.Range("D5")
  w.Range("A2:C2").Copy w.Range("A7"): P w.Range("C7").Formula, w.Range("C7")
  w.Rows(1).Insert: P w.Range("B2").Formula, w.Range("C3").Formula, w.Range("B2"): w.Rows(1).Delete: P w.Range("B1").Formula
  w.Range("E1") = 1: w.Range("E2") = 2: w.Range("E1:E2").AutoFill w.Range("E1:E6"): P w.Range("E6")
  w.Range("F1:F3").FormulaArray = "=A1:A3*2": P w.Range("F1"), w.Range("F3")
  P Evaluate("2+3*4"), w.Evaluate("SUM(A1:A2)"), [1+1], Application.Sum(1, 2, w.Range("A1")), WorksheetFunction.Max(w.Range("A1:A5")), IsError(Application.Match(999, w.Range("A1:A5"), 0)), Application.Match(30, w.Range("A1:A5"), 0)
  w.Range("B1:B3").Value = w.Range("B1:B3").Value: P w.Range("B1").HasFormula, w.Range("B1")
  w.Range("A3").Value = "": P w.Range("C3").Value
  t_cell_formulas = o
End Function
Public Function twice(x)
  twice = x * 2
End Function
Function t_cell_sheets()
  Dim w As Worksheet, n, s
  o = "": n = Sheets.Count: Set w = Fresh("s1"): P Sheets.Count - n, ActiveSheet.Name, w.Name, TypeName(w), TypeName(Sheets("s1"))
  Fresh "s2": P ActiveSheet.Name: w.Activate: P ActiveSheet.Name, ActiveCell.Address, Selection.Address, TypeName(Selection)
  Range("B3").Select: ActiveCell.Value = 5: P w.Range("B3"), ActiveCell.Row: ActiveCell.Offset(1, 0).Select: P Selection.Address
  Range("A1").Value = "from active": P Sheets("s1").Range("A1"), IsEmpty(Sheets("s2").Range("A1"))
  w.Visible = xlSheetVeryHidden: P w.Visible, Sheets("s1").Visible = 2: w.Visible = True: P w.Visible
  w.Copy After:=Sheets("s2"): P ActiveSheet.Name, ActiveSheet.Range("B3").Value
  Application.DisplayAlerts = False: ActiveSheet.Delete: Sheets("s2").Delete: P Sheets.Count - n
  On Error Resume Next: Set w = Nothing: Set w = Sheets("nope"): P Err.Number, (w Is Nothing): Err.Clear
  Sheets("s1").Name = "a/b": P Err.Number: Err.Clear: On Error GoTo 0
  For Each w In ThisWorkbook.Worksheets: If w.Name = "s1" Then s = s & w.Name
  Next: P s, ThisWorkbook.Name = ActiveWorkbook.Name, Application.Name, TypeName(ThisWorkbook)
  With Sheets("s1").Range("A1"): .Font.Bold = True: .Font.Color = vbRed: .Interior.Color = RGB(1, 2, 3): P .Font.Bold, .Font.Color, .Interior.Color, .Interior.ColorIndex <> xlNone: .ClearFormats: P .Font.Bold, .Value, .Interior.ColorIndex = xlNone: End With
  Sheets("s1").Range("A1:C1").Merge: P Sheets("s1").Range("B1").MergeCells, Sheets("s1").Range("B1").MergeArea.Address: Sheets("s1").Range("A1").UnMerge: P Sheets("s1").Range("B1").MergeCells
  Sheets("s1").Columns(1).ColumnWidth = 20: P Sheets("s1").Columns(1).ColumnWidth: Sheets("s1").Rows(2).Hidden = True: P Sheets("s1").Rows(2).Hidden, Sheets("s1").Rows(3).Hidden
  ThisWorkbook.Names.Add Name:="tax", RefersTo:="=s1!$B$3": P Range("tax").Value, Sheets("s1").Evaluate("tax*2"), ThisWorkbook.Names("tax").RefersTo
  t_cell_sheets = o
End Function
Function t_cell_tools()
  Dim w As Worksheet, i, v, c As Range, f
  o = "": Set w = Fresh("t"): v = Array("kim", 30, "lee", 10, "park", 20, "choi", 40)
  w.Range("A1") = "name": w.Range("B1") = "n": For i = 0 To 3: w.Cells(i + 2, 1) = v(i * 2): w.Cells(i + 2, 2) = v(i * 2 + 1): Next
  w.Range("A1:B5").Sort Key1:=w.Range("B1"), Order1:=xlAscending, Header:=xlYes: P w.Range("A2"), w.Range("A5"), w.Range("A1")
  w.Range("A1:B5").Sort Key1:=w.Range("A1"), Order1:=xlDescending, Header:=xlYes: P w.Range("A2"), w.Range("B5")
  Set c = w.Cells.Find(What:="ark", LookIn:=xlValues, LookAt:=xlPart): P c.Address, c.Offset(0, 1)
  P (w.Cells.Find(What:="ark", LookAt:=xlWhole) Is Nothing): w.Range("A:A").Replace What:="k", Replacement:="K", LookAt:=xlPart: P w.Range("A2"), w.Range("A3")
  Set c = w.Range("B1:B5").Find(2, LookAt:=xlPart): f = c.Address: Set c = w.Range("B1:B5").FindNext(c): P f, c.Address
  w.Range("A1:B5").AutoFilter Field:=2, Criteria1:=">15": i = 0: For Each c In w.Range("A2:A5").SpecialCells(xlCellTypeVisible): i = i + 1: Next: P i: w.AutoFilterMode = False
  w.Range("A1:B5").Copy: w.Range("D1").PasteSpecial xlPasteValues: w.Range("D8").PasteSpecial Paste:=xlPasteAll, Transpose:=True: P w.Range("E2"), w.Range("E8"), Application.CutCopyMode = xlCopy: Application.CutCopyMode = False
  w.Range("D1:D2").Cut w.Range("G1"): P IsEmpty(w.Range("D1")), w.Range("G1"): w.Range("A2:A3").Delete Shift:=xlUp: P w.Range("A2"), w.Range("B2")
  w.Range("H1") = "a,b;c": w.Range("H1").TextToColumns Destination:=w.Range("H1"), DataType:=xlDelimited, Comma:=True, Semicolon:=True: P w.Range("H1"), w.Range("I1"), w.Range("J1")
  w.Range("K1:K4") = Application.Transpose(Array(1, 1, 2, 2)): w.Range("K1:K4").RemoveDuplicates Columns:=1, Header:=xlNo: P WorksheetFunction.Count(w.Range("K1:K4"))
  t_cell_tools = o
End Function
Function t_cell_formats()
  Dim w As Worksheet, a, i
  o = "": Set w = Fresh("n")
  a = Array(1234.567, "#,##0.00", 1234.567, "0", 0.256, "0.0%", 45000.75, "yyyy-mm-dd hh:mm", 45000, "yyyy""년"" m""월"" d""일""", 45000, "ddd", 45000, "aaaa", -5, "0;(0)", 0, "0;-0;""zero""", "ab", "@""!""", 1234567, "#,##0,""천""", 0.5, "h:mm AM/PM", 12345.678, "0.00E+00", 5, "000", 0.75, "# ?/?", 1.5, "[h]:mm", 1000, """₩""#,##0", 3, "General", 1 / 3, "General", 123456789012#, "General", 0.00001, "General")
  For i = 0 To UBound(a) Step 2: w.Cells(i + 1, 1).NumberFormat = a(i + 1): w.Cells(i + 1, 1).Value2 = a(i): w.Cells(i + 1, 1).ColumnWidth = 30: P w.Cells(i + 1, 1).Text: Next
  t_cell_formats = o
End Function
Function t_cell_errors()
  Dim w As Worksheet, v
  o = "": Set w = Fresh("e"): On Error Resume Next
  v = w.Range("A0"): P Err.Number: Err.Clear: v = w.Cells(0, 1): P Err.Number: Err.Clear: v = w.Range("A1").Offset(-1): P Err.Number: Err.Clear
  v = Workbooks("none.xlsx").Name: P Err.Number: Err.Clear: w.Range("A1").Formula = "=SUM(": P Err.Number: Err.Clear
  v = WorksheetFunction.VLookup("x", w.Range("A1:B2"), 2, False): P Err.Number: Err.Clear: v = w.NoSuch: P Err.Number: Err.Clear
  w.Range("A1") = "text": v = w.Range("A1") + 1: P Err.Number: Err.Clear: w.Range("A2").Formula = "=NoFunc(1)": P w.Range("A2").Text: w.Range("A3").Formula = "=A3+1": P Err.Number
  w.Protect "pw": Err.Clear: w.Range("B1") = 1: P Err.Number, w.ProtectContents: Err.Clear: w.Unprotect "pw": w.Range("B1") = 1: P Err.Number, w.Range("B1")
  t_cell_errors = o
End Function
