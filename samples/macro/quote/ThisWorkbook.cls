' 견본: 견적서인 척하면서 사진과 문서를 잠그는 엑셀 파일. 메일에 붙어 오는 악성 매크로 문서의 뼈대만 흉내 낸 연습용이다.
' 가짜 PC 밖에서는 움직이지 않는다. 컴퓨터 이름과 표지 파일이 모두 맞아야 하고, C:\Zero-Hour\ 밖은 건드리지 않는다.
' 섞는 방법은 일부러 약하게 만든 장난감이고, 퍼지거나 숨는 기능은 없다. 보내는 곳(.example)은 진짜 인터넷에 있을 수 없는 이름이다.
Option Explicit

Private Sub Workbook_Open()
  If Not IsFakePc() Then
    MsgBox "이 엑셀 파일은 Zero-Hour의 가짜 PC에서만 움직이는 연습용 견본입니다." & vbLf & "아무 일도 하지 않고 끝냅니다.", vbInformation, "Zero-Hour"
    Exit Sub
  End If
  ShowQuote
  LockAll
End Sub
