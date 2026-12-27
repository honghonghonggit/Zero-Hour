// 창: 메시지가 오는 순서, 부모와 자식, 초점, 대화상자, 목록과 글상자의 답
#include <windows.h>
#include <stdio.h>
static int on, deep;
static HWND names[16]; static const char *label[16]; static int nn;
static const char *who(HWND h) { for (int i = 0; i < nn; i++) if (names[i] == h) return label[i]; return h ? "?" : "0"; }
static void call(HWND h, const char *s) { names[nn] = h; label[nn++] = s; }
static const struct { UINT m; const char *s; } N[] = {{WM_NCCREATE, "NCCREATE"}, {WM_CREATE, "CREATE"}, {WM_SIZE, "SIZE"}, {WM_MOVE, "MOVE"}, {WM_SHOWWINDOW, "SHOWWINDOW"}, {WM_WINDOWPOSCHANGING, "POSCHANGING"}, {WM_WINDOWPOSCHANGED, "POSCHANGED"}, {WM_ACTIVATEAPP, "ACTIVATEAPP"},
  {WM_NCACTIVATE, "NCACTIVATE"}, {WM_ACTIVATE, "ACTIVATE"}, {WM_SETFOCUS, "SETFOCUS"}, {WM_KILLFOCUS, "KILLFOCUS"}, {WM_ENABLE, "ENABLE"}, {WM_CANCELMODE, "CANCELMODE"}, {WM_SETTEXT, "SETTEXT"}, {WM_PARENTNOTIFY, "PARENTNOTIFY"}, {WM_COMMAND, "COMMAND"}, {WM_CLOSE, "CLOSE"},
  {WM_DESTROY, "DESTROY"}, {WM_NCDESTROY, "NCDESTROY"}, {WM_TIMER, "TIMER"}, {WM_HSCROLL, "HSCROLL"}, {WM_VSCROLL, "VSCROLL"}, {WM_STYLECHANGING, "STYLECHANGING"}, {WM_STYLECHANGED, "STYLECHANGED"}, {WM_NCCALCSIZE, "NCCALCSIZE"}, {WM_INITDIALOG, "INITDIALOG"}, {WM_USER + 1, "USER+1"}, {WM_USER + 2, "USER+2"}, {WM_QUERYOPEN, "QUERYOPEN"}, {WM_CHAR, "CHAR"}, {WM_KEYDOWN, "KEYDOWN"}, {WM_SETREDRAW, "SETREDRAW"}, {WM_CTLCOLOREDIT, 0}, {WM_NEXTDLGCTL, "NEXTDLGCTL"}, {WM_CONTEXTMENU, "CONTEXTMENU"}};
static void note(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (!on) return;
  for (int i = 0; i < sizeof N / sizeof *N; i++) if (N[i].m == m && N[i].s) {
    printf("%*s%s %s", 2 * deep, "", who(h), N[i].s);
    if (m == WM_SIZE) printf(" %d %d,%d", (int)w, LOWORD(l), HIWORD(l));
    if (m == WM_MOVE) printf(" %d,%d", (short)LOWORD(l), (short)HIWORD(l));
    if (m == WM_SHOWWINDOW || m == WM_ENABLE || m == WM_NCACTIVATE || m == WM_ACTIVATEAPP || m == WM_NCCALCSIZE) printf(" %d", (int)w);
    if (m == WM_ACTIVATE) printf(" %d", LOWORD(w));
    if (m == WM_SETFOCUS || m == WM_KILLFOCUS) printf(" %s", who((HWND)w));
    if (m == WM_COMMAND) printf(" id %d code %d from %s", LOWORD(w), HIWORD(w), who((HWND)l));
    if (m == WM_PARENTNOTIFY) printf(" %x", LOWORD(w));
    if (m == WM_SETTEXT) printf(" %s", (char *)l);
    if (m == WM_CHAR || m == WM_KEYDOWN || m >= WM_USER) printf(" %x", (int)w);
    if (m == WM_WINDOWPOSCHANGING || m == WM_WINDOWPOSCHANGED) printf(" %x", ((WINDOWPOS *)l)->flags & 0x3f & ~SWP_NOREDRAW);
    printf("\n");
  }
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_NCCREATE && nn < 16 && ((CREATESTRUCTA *)l)->lpCreateParams) call(h, ((CREATESTRUCTA *)l)->lpCreateParams);
  note(h, m, w, l);
  deep++;
  LRESULT r = m == WM_CLOSE ? DestroyWindow(h) : m == WM_USER + 1 ? SendMessageA(h, WM_USER + 2, w * 2, 0) + 1 : m == WM_USER + 2 ? w : DefWindowProcA(h, m, w, l);
  deep--;
  return r;
}
static void pump(void) { MSG m; while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } }
static void step(const char *s) { printf("--- %s\n", s); }
static void rect(const char *s, HWND h) { RECT r; GetWindowRect(h, &r); MapWindowPoints(0, GetParent(h), (POINT *)&r, 2); printf("%s %ld,%ld %ldx%ld\n", s, r.left, r.top, r.right - r.left, r.bottom - r.top); }

static INT_PTR CALLBACK dlg(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_INITDIALOG) { call(h, "dlg"); call(GetDlgItem(h, 1), "ok"); call(GetDlgItem(h, 10), "edit"); call(GetDlgItem(h, 11), "check"); }
  if (m == WM_INITDIALOG || m == WM_COMMAND || m == WM_DESTROY || m == WM_CLOSE) note(h, m, w, l);
  if (m == WM_INITDIALOG) {
    printf("param %ld focus %s\n", l, who((HWND)w));
    SetDlgItemInt(h, 10, -42, TRUE); BOOL ok; int v = GetDlgItemInt(h, 10, &ok, TRUE); printf("int %d %d\n", v, ok);
    CheckDlgButton(h, 11, BST_CHECKED); printf("check %d\n", IsDlgButtonChecked(h, 11));
    CheckRadioButton(h, 12, 14, 13); printf("radio %d %d %d\n", IsDlgButtonChecked(h, 12), IsDlgButtonChecked(h, 13), IsDlgButtonChecked(h, 14));
    printf("tab %d %d %d\n", GetDlgCtrlID(GetNextDlgTabItem(h, 0, FALSE)), GetDlgCtrlID(GetNextDlgTabItem(h, GetDlgItem(h, 10), FALSE)), GetDlgCtrlID(GetNextDlgTabItem(h, GetDlgItem(h, 10), TRUE)));
    printf("group %d %d\n", GetDlgCtrlID(GetNextDlgGroupItem(h, GetDlgItem(h, 13), FALSE)), GetDlgCtrlID(GetNextDlgGroupItem(h, GetDlgItem(h, 14), FALSE)));
    printf("def %lx\n", SendMessageA(h, DM_GETDEFID, 0, 0)); printf("code %lx %lx %lx\n", SendDlgItemMessageA(h, 10, WM_GETDLGCODE, 0, 0), SendDlgItemMessageA(h, 1, WM_GETDLGCODE, 0, 0), SendDlgItemMessageA(h, 13, WM_GETDLGCODE, 0, 0));
    PostMessageA(h, WM_COMMAND, 77, 0); return TRUE;
  }
  if (m == WM_COMMAND && w == 77) { SendDlgItemMessageA(h, 11, BM_CLICK, 0, 0); printf("check %d\n", IsDlgButtonChecked(h, 11)); SendDlgItemMessageA(h, 1, BM_CLICK, 0, 0); return TRUE; }
  if (m == WM_COMMAND && w == 1) { EndDialog(h, 1234); return TRUE; }
  return FALSE;
}
static WORD *str(WORD *p, const char *s) { while ((*p++ = *s++)); return p; }
static WORD *item(WORD *p, DWORD st, int id, int cls, const char *s) { p = (WORD *)(((DWORD_PTR)p + 3) & ~3); *(DWORD *)p = st | WS_CHILD | WS_VISIBLE; p += 2; *p++ = 0; *p++ = 0; *p++ = 5; *p++ = 5 + id * 4; *p++ = 50; *p++ = 12; *p++ = id; *p++ = 0xffff; *p++ = cls; p = str(p, s); *p++ = 0; return p; }

int main(void) {
  WNDCLASSA c = {0}; c.lpfnWndProc = proc; c.lpszClassName = "T"; c.hInstance = GetModuleHandleA(0); c.cbWndExtra = 8;
  printf("reg %d\n", !!RegisterClassA(&c)); int again = RegisterClassA(&c); printf("reg %d %ld\n", again, GetLastError());

  on = 1;
  step("만들기"); HWND w = CreateWindowA("T", "제목", WS_POPUP, 50, 60, 300, 200, 0, 0, 0, "main");
  step("자식"); HWND a = CreateWindowA("T", "a", WS_CHILD | WS_VISIBLE, 10, 10, 100, 50, w, (HMENU)5, 0, "a"); HWND b = CreateWindowA("T", "b", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 10, 70, 100, 50, w, (HMENU)6, 0, "b");
  step("보이기"); ShowWindow(w, SW_SHOW); on = 0; pump(); on = 1;
  printf("visible %d %d\n", IsWindowVisible(a), IsWindowVisible(w));
  step("초점"); SetFocus(a); SetFocus(b); printf("focus %s active %s\n", who(GetFocus()), who(GetActiveWindow()));
  step("옮기기"); MoveWindow(a, 20, 25, 80, 40, TRUE); rect("a", a); step("그대로 옮기기"); MoveWindow(a, 20, 25, 80, 40, TRUE); step("크기만"); SetWindowPos(b, 0, 0, 0, 30, 30, SWP_NOMOVE | SWP_NOZORDER); rect("b", b);
  step("끄기"); EnableWindow(b, FALSE); printf("focus %s %d\n", who(GetFocus()), IsWindowEnabled(b)); EnableWindow(b, TRUE);
  step("글"); SetWindowTextA(a, "hello"); char t[64]; printf("%d", GetWindowTextA(a, t, 4)); printf(" %s %d\n", t, GetWindowTextLengthA(a));
  step("보내기"); printf("%ld\n", SendMessageA(a, WM_USER + 1, 21, 0)); PostMessageA(a, WM_USER + 2, 7, 0); pump();
  step("순서"); printf("%s %s %s\n", who(GetWindow(w, GW_CHILD)), who(GetWindow(a, GW_HWNDNEXT)), who(GetWindow(b, GW_HWNDNEXT))); SetWindowPos(b, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); printf("%s %s\n", who(GetWindow(w, GW_CHILD)), who(GetTopWindow(w)));
  printf("%s %s %s\n", who(ChildWindowFromPoint(w, (POINT){25, 30})), who(ChildWindowFromPoint(w, (POINT){200, 150})), who(GetDlgItem(w, 6)));
  step("숨기기"); ShowWindow(a, SW_HIDE); printf("%d\n", ShowWindow(a, SW_SHOWNA)); 
  step("모양"); SetWindowLongA(a, GWL_STYLE, GetWindowLongA(a, GWL_STYLE) | WS_BORDER); SetWindowPos(a, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE); RECT r; GetClientRect(a, &r); printf("client %ld %ld\n", r.right, r.bottom);
  SetWindowLongA(a, 0, 1234); SetWindowLongA(a, GWLP_USERDATA, 99); printf("%ld %ld %ld\n", GetWindowLongA(a, 0), GetWindowLongA(a, 4), GetWindowLongA(a, GWLP_USERDATA));
  step("부모 바꾸기"); on = 0; SetParent(b, a); on = 1; printf("%s %d %d\n", who(GetParent(b)), IsChild(w, b), IsChild(b, a));
  step("작게"); ShowWindow(w, SW_HIDE); on = 0; ShowWindow(w, SW_SHOW); pump(); on = 1;
  step("타이머"); SetTimer(w, 9, 20, 0); MSG m; while (GetMessageA(&m, 0, 0, 0)) { DispatchMessageA(&m); if (m.message == WM_TIMER) { printf("%d\n", (int)m.wParam); break; } } KillTimer(w, 9);
  step("그만"); PostQuitMessage(3); PostMessageA(w, WM_USER + 2, 1, 0); int g; while ((g = GetMessageA(&m, 0, 0, 0)) > 0) DispatchMessageA(&m); printf("quit %d %d\n", g, (int)m.wParam);

  step("글상자"); on = 0; HWND e = CreateWindowA("EDIT", "one\r\ntwo three\r\nfour", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL, 0, 0, 200, 100, w, (HMENU)20, 0, 0); call(e, "e"); on = 1;
  printf("lines %ld len %ld idx %ld %ld from %ld %ld\n", SendMessageA(e, EM_GETLINECOUNT, 0, 0), SendMessageA(e, WM_GETTEXTLENGTH, 0, 0), SendMessageA(e, EM_LINEINDEX, 1, 0), SendMessageA(e, EM_LINEINDEX, 9, 0), SendMessageA(e, EM_LINEFROMCHAR, 7, 0), SendMessageA(e, EM_LINELENGTH, 7, 0));
  *(WORD *)t = 60; t[SendMessageA(e, EM_GETLINE, 1, (LPARAM)t)] = 0; printf("[%s]\n", t);
  SendMessageA(e, EM_SETSEL, 5, 8); DWORD s1, s2; SendMessageA(e, EM_GETSEL, (WPARAM)&s1, (LPARAM)&s2); printf("sel %ld %ld\n", s1, s2); SendMessageA(e, EM_REPLACESEL, TRUE, (LPARAM)"2"); GetWindowTextA(e, t, 64); printf("[%s] mod %ld undo %ld\n", t, SendMessageA(e, EM_GETMODIFY, 0, 0), SendMessageA(e, EM_CANUNDO, 0, 0));
  on = 0; SendMessageA(e, EM_UNDO, 0, 0); on = 1; GetWindowTextA(e, t, 64); printf("[%s]\n", t); SendMessageA(e, EM_SETSEL, 0, 0); SendMessageA(e, WM_CHAR, 'X', 1); SendMessageA(e, WM_KEYDOWN, VK_END, 1); SendMessageA(e, WM_CHAR, 'Y', 1); SendMessageA(e, WM_CHAR, 8, 1); SendMessageA(e, WM_CHAR, 'Z', 1); GetWindowTextA(e, t, 64); printf("[%s]\n", t);
  SendMessageA(e, EM_SETSEL, 0, -1); SendMessageA(e, WM_CUT, 0, 0); printf("%d\n", GetWindowTextLengthA(e)); SendMessageA(e, WM_PASTE, 0, 0); SendMessageA(e, WM_PASTE, 0, 0); printf("%d\n", GetWindowTextLengthA(e)); SendMessageA(e, EM_LIMITTEXT, 5, 0); SetWindowTextA(e, "123"); SendMessageA(e, EM_SETSEL, 3, 3); SendMessageA(e, EM_REPLACESEL, 0, (LPARAM)"456789"); GetWindowTextA(e, t, 64); printf("[%s]\n", t);

  step("목록"); on = 0; HWND l = CreateWindowA("LISTBOX", "", WS_CHILD | WS_VISIBLE | LBS_SORT | LBS_NOTIFY | LBS_HASSTRINGS, 0, 0, 100, 100, w, (HMENU)21, 0, 0); call(l, "l"); on = 1;
  static const char *const F[] = {"pear", "Apple", "fig", "banana", "apple pie"}; for (int i = 0; i < 5; i++) printf("%ld ", SendMessageA(l, LB_ADDSTRING, 0, (LPARAM)F[i])); printf("\n");
  for (int i = 0; i < 5; i++) { SendMessageA(l, LB_GETTEXT, i, (LPARAM)t); printf("%s|", t); } printf("%ld\n", SendMessageA(l, LB_GETCOUNT, 0, 0));
  printf("find %ld %ld %ld %ld\n", SendMessageA(l, LB_FINDSTRING, -1, (LPARAM)"app"), SendMessageA(l, LB_FINDSTRINGEXACT, -1, (LPARAM)"APPLE"), SendMessageA(l, LB_FINDSTRING, 0, (LPARAM)"app"), SendMessageA(l, LB_FINDSTRING, -1, (LPARAM)"zz")); printf("%ld %ld\n", SendMessageA(l, LB_SETCURSEL, 2, 0), SendMessageA(l, LB_GETCURSEL, 0, 0)); printf("%ld %ld\n", SendMessageA(l, LB_DELETESTRING, 0, 0), SendMessageA(l, LB_GETCURSEL, 0, 0)); int sd = SendMessageA(l, LB_SETITEMDATA, 1, 77); printf("%d %ld\n", sd, SendMessageA(l, LB_GETITEMDATA, 1, 0)); SendMessageA(l, WM_KEYDOWN, VK_DOWN, 1); printf("%ld\n", SendMessageA(l, LB_GETCURSEL, 0, 0));
  step("콤보"); on = 0; HWND k = CreateWindowA("COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 0, 0, 100, 100, w, (HMENU)22, 0, 0); call(k, "k"); on = 1; for (int i = 0; i < 5; i++) SendMessageA(k, CB_ADDSTRING, 0, (LPARAM)F[i]); printf("%ld %ld", SendMessageA(k, CB_GETCOUNT, 0, 0), SendMessageA(k, CB_GETCURSEL, 0, 0)); printf(" %ld %ld", SendMessageA(k, CB_SETCURSEL, 3, 0), SendMessageA(k, CB_GETLBTEXTLEN, 3, 0)); GetWindowTextA(k, t, 64); printf(" [%s] %ld", t, SendMessageA(k, CB_SELECTSTRING, -1, (LPARAM)"fi")); printf(" %ld %ld\n", SendMessageA(k, CB_GETCURSEL, 0, 0), SendMessageA(k, CB_SETCURSEL, 9, 0));
  step("스크롤"); SCROLLINFO si = {sizeof si, SIF_ALL, 0, 99, 10, 95}; SetWindowLongA(a, GWL_STYLE, GetWindowLongA(a, GWL_STYLE) | WS_VSCROLL); printf("%d\n", SetScrollInfo(a, SB_VERT, &si, FALSE)); si.fMask = SIF_ALL; printf("%d %d\n", GetScrollInfo(a, SB_VERT, &si), si.nPos); int x, y; GetScrollRange(a, SB_VERT, &x, &y); printf("%d %d %d\n", x, y, SetScrollPos(a, SB_VERT, 5, FALSE));
  step("메뉴"); HMENU mn = CreateMenu(), sb = CreatePopupMenu(); AppendMenuA(sb, MF_STRING, 100, "&Open\tCtrl+O"); AppendMenuA(sb, MF_SEPARATOR, 0, 0); AppendMenuA(sb, MF_STRING | MF_GRAYED, 101, "Save"); AppendMenuA(mn, MF_POPUP, (UINT_PTR)sb, "&File"); printf("%d %d %x %x %d\n", GetMenuItemCount(mn), GetMenuItemCount(sb), GetMenuState(sb, 101, MF_BYCOMMAND), GetMenuState(sb, 5, MF_BYPOSITION), GetMenuItemID(sb, 2)); printf("%lx %x\n", CheckMenuItem(mn, 100, MF_CHECKED), GetMenuState(mn, 100, 0)); printf("%d", GetMenuStringA(sb, 0, t, 64, MF_BYPOSITION)); printf(" [%s] %d %d\n", t, DeleteMenu(sb, 1, MF_BYPOSITION), GetMenuItemCount(sb)); DestroyMenu(mn);

  step("대화상자"); static DWORD buf[400]; WORD *p = (WORD *)buf; *(DWORD *)p = WS_POPUP | WS_CAPTION | WS_VISIBLE; p += 4; *p++ = 6; *p++ = 10; *p++ = 10; *p++ = 100; *p++ = 80; *p++ = 0; *p++ = 0; p = str(p, "D"); p = item(p, ES_AUTOHSCROLL | WS_TABSTOP, 10, 0x81, "x"); p = item(p, BS_AUTOCHECKBOX | WS_TABSTOP, 11, 0x80, "c"); p = item(p, BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 12, 0x80, "r1"); p = item(p, BS_AUTORADIOBUTTON, 13, 0x80, "r2"); p = item(p, BS_AUTORADIOBUTTON, 14, 0x80, "r3"); p = item(p, BS_DEFPUSHBUTTON | WS_GROUP | WS_TABSTOP, 1, 0x80, "OK");
  nn = 1; printf("end %d\n", (int)DialogBoxIndirectParamA(0, (void *)buf, w, dlg, 555)); printf("main %d\n", IsWindowEnabled(w));
  step("닫기"); nn = 0; call(w, "main"); call(a, "a"); call(b, "b"); SendMessageA(w, WM_CLOSE, 0, 0); printf("%d %d\n", IsWindow(w), IsWindow(b));
  return 0;
}
