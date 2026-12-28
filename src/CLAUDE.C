/*
 * Claude 3.1
 * A 16-bit Windows 3.1 chat client.  It knows nothing about networks:
 * it talks to a bridge program on the far end of COM1 at 9600 baud.
 *
 * Wire protocol:  client sends one line per message, ending in \n.
 *                 A line holding only 0x18 means "new chat".
 *                 bridge replies with text and ends it with 0x04 (EOT).
 */
#define USECOMM
#include <windows.h>
#include <dos.h>

#define APPNAME     "Claude 3.1"

#define IDC_LOG     100
#define IDC_IN      101
#define IDC_SEND    102
#define IDM_NEW     200
#define IDM_EXIT    201
#define IDM_HAIKU   210
#define IDM_SONNET  211
#define IDM_OPUS    212
#define IDM_ABOUT   220

#define EOT         4
#define CAN         0x18
#define BANNER_CY   62
#define STATUS_CY   22
#define INPUT_CY    28

HANDLE  hInst;
HWND    hMain, hLog, hIn, hSend;
HICON   hIcon;
HBRUSH  hbrPaper, hbrClay, hbrWhite;
HBITMAP hbmChk;
WORD    wChk[8] = { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 };
HFONT   hfTitle, hfGreet, hfText, hfSmall;
HCURSOR hWait, hArrow;
FARPROC lpOldIn, lpInProc;
int     idCom = -1;
BOOL    fWaiting = FALSE;
int     nMsgs = 0, nTick = 0, nVerb = 0;
char    szIn[420], rx[260], tmp[540], szStat[120];

char *aVerb[] = { "Pondering", "Cogitating", "Defragmenting", "Consulting the manual",
                  "Swapping to disk", "Reticulating", "Negotiating baud rate", "Thinking" };
#define NVERB 8

void Append(char *s)
{
    int n = GetWindowTextLength(hLog);
    if (n > 24000) { SetWindowText(hLog, ""); n = 0; }
    SendMessage(hLog, EM_SETSEL, 0, MAKELONG(n, n));
    SendMessage(hLog, EM_REPLACESEL, 0, (LONG)(LPSTR)s);
}

void StatusChanged(void)
{
    RECT rc;
    GetClientRect(hMain, &rc);
    rc.top = rc.bottom - STATUS_CY;
    InvalidateRect(hMain, &rc, TRUE);
}

void SetBusy(BOOL f)
{
    fWaiting = f;
    EnableWindow(hSend, !f);
    SetCursor(f ? hWait : hArrow);
    StatusChanged();
}

void DoSend(void)
{
    int n;
    if (fWaiting) return;
    n = GetWindowText(hIn, szIn, 400);
    if (n <= 0) return;
    if (nMsgs) Append("\r\n");
    Append("You:  ");
    Append(szIn);
    Append("\r\n\r\nClaude:  ");
    SetWindowText(hIn, "");
    if (idCom < 0) { Append("NO CARRIER.  COM1 is not available.\r\n"); return; }
    WriteComm(idCom, szIn, n);
    WriteComm(idCom, "\n", 1);
    nMsgs++;
    nVerb = (nVerb + 3) % NVERB;
    SetBusy(TRUE);
}

void NewChat(void)
{
    char c[2];
    SetWindowText(hLog, "");
    nMsgs = 0;
    if (idCom >= 0) { c[0] = CAN; c[1] = '\n'; WriteComm(idCom, c, 2); }
    SetBusy(FALSE);
    SetFocus(hIn);
}

void Poll(void)
{
    int n, i, j;
    BOOL fDone = FALSE;
    if (fWaiting) { nTick++; if ((nTick & 3) == 0) StatusChanged(); }
    if (idCom < 0) return;
    n = ReadComm(idCom, rx, 250);
    if (n < 0) { n = -n; GetCommError(idCom, NULL); }
    if (n == 0) return;
    for (i = 0, j = 0; i < n; i++) {
        if (rx[i] == EOT) fDone = TRUE;
        else if (rx[i] == '\n') { tmp[j++] = '\r'; tmp[j++] = '\n'; }
        else if (rx[i] != '\r') tmp[j++] = rx[i];
    }
    tmp[j] = 0;
    if (j) Append(tmp);
    if (fDone) { Append("\r\n"); SetBusy(FALSE); SetFocus(hIn); }
}

char *Greeting(void)
{
    struct dostime_t t;
    _dos_gettime(&t);
    if (t.hour < 5)  return "Burning the midnight oil?";
    if (t.hour < 12) return "Good morning.  How can I help you today?";
    if (t.hour < 18) return "Good afternoon.  How can I help you today?";
    return "Good evening.  How can I help you today?";
}

void Paint(HWND h)
{
    PAINTSTRUCT ps;
    RECT rc;
    HDC hdc;
    HFONT hfOld;
    HPEN hpOld;
    int i;

    hdc = BeginPaint(h, &ps);
    GetClientRect(h, &rc);
    SetBkMode(hdc, TRANSPARENT);

    /* banner */
    DrawIcon(hdc, 14, 14, hIcon);
    hfOld = SelectObject(hdc, hfTitle);
    SetTextColor(hdc, RGB(0, 0, 0));
    TextOut(hdc, 58, 6, "Claude", 6);
    SelectObject(hdc, hfGreet);
    SetTextColor(hdc, RGB(128, 0, 0));
    TextOut(hdc, 60, 38, Greeting(), lstrlen(Greeting()));

    /* status bar */
    hpOld = SelectObject(hdc, GetStockObject(BLACK_PEN));
    MoveTo(hdc, 0, rc.bottom - STATUS_CY);
    LineTo(hdc, rc.right, rc.bottom - STATUS_CY);
    SelectObject(hdc, hpOld);
    SelectObject(hdc, hfSmall);
    SetTextColor(hdc, RGB(0, 0, 0));
    if (idCom < 0)
        lstrcpy(szStat, "NO CARRIER");
    else if (fWaiting) {
        lstrcpy(szStat, "*  ");
        lstrcat(szStat, aVerb[nVerb]);
        for (i = 0; i < ((nTick >> 2) & 3); i++) lstrcat(szStat, ".");
    } else
        wsprintf(szStat, "Ready    |    COM1  9600,N,8,1    |    Claude Haiku    |    Messages: %d", nMsgs);
    TextOut(hdc, 8, rc.bottom - STATUS_CY + 5, szStat, lstrlen(szStat));
    SelectObject(hdc, hfOld);
    EndPaint(h, &ps);
}

void DrawSend(LPDRAWITEMSTRUCT d)
{
    RECT rc;
    HPEN hp, hpOld;
    int cx, cy, o, k;

    rc = d->rcItem;
    FrameRect(d->hDC, &rc, GetStockObject(BLACK_BRUSH));
    InflateRect(&rc, -1, -1);
    SetTextColor(d->hDC, RGB(255, 0, 0));       /* red and yellow checkerboard = 16-colour orange */
    SetBkColor(d->hDC, RGB(255, 255, 0));
    FillRect(d->hDC, &rc, (d->itemState & ODS_DISABLED) ? GetStockObject(GRAY_BRUSH) : hbrClay);
    o = (d->itemState & ODS_SELECTED) ? 1 : 0;
    cx = (rc.left + rc.right) / 2 + o;
    cy = (rc.top + rc.bottom) / 2 + o;
    hp = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
    hpOld = SelectObject(d->hDC, hp);
    for (k = -1; k <= 1; k++) {                 /* an up arrow, three pixels thick */
        MoveTo(d->hDC, cx + k, cy - 7); LineTo(d->hDC, cx + k, cy + 8);
        MoveTo(d->hDC, cx - 6, cy - 1 + k); LineTo(d->hDC, cx, cy - 7 + k);
        MoveTo(d->hDC, cx + 6, cy - 1 + k); LineTo(d->hDC, cx, cy - 7 + k);
    }
    SelectObject(d->hDC, hpOld);
    DeleteObject(hp);
    if (!o) {                                   /* period highlight on the top and left edge */
        hpOld = SelectObject(d->hDC, GetStockObject(WHITE_PEN));
        MoveTo(d->hDC, rc.left, rc.bottom - 1); LineTo(d->hDC, rc.left, rc.top); LineTo(d->hDC, rc.right, rc.top);
        SelectObject(d->hDC, hpOld);
    }
}

LONG FAR PASCAL InProc(HWND h, unsigned m, WORD w, LONG l)
{
    if (m == WM_CHAR && w == VK_RETURN) {
        PostMessage(hMain, WM_COMMAND, IDC_SEND, 0L);
        return 0L;
    }
    return CallWindowProc(lpOldIn, h, m, w, l);
}

LONG FAR PASCAL WndProc(HWND h, unsigned m, WORD w, LONG l)
{
    DCB dcb;
    int cx, cy;

    switch (m) {
    case WM_CREATE:
        hMain = h;
        hLog = CreateWindow("EDIT", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_BORDER |
                            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
                            0, 0, 0, 0, h, IDC_LOG, hInst, 0L);
        hIn = CreateWindow("EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                            0, 0, 0, 0, h, IDC_IN, hInst, 0L);
        hSend = CreateWindow("BUTTON", "", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                            0, 0, 0, 0, h, IDC_SEND, hInst, 0L);
        SendMessage(hLog, WM_SETFONT, hfText, 0L);
        SendMessage(hIn, WM_SETFONT, hfText, 0L);
        SendMessage(hIn, EM_LIMITTEXT, 380, 0L);
        lpInProc = MakeProcInstance((FARPROC)InProc, hInst);
        lpOldIn = (FARPROC)SetWindowLong(hIn, GWL_WNDPROC, (LONG)lpInProc);
        idCom = OpenComm("COM1", 2048, 512);
        if (idCom >= 0) {
            BuildCommDCB("COM1:9600,n,8,1", &dcb);
            SetCommState(&dcb);
        }
        SetTimer(h, 1, 100, NULL);
        return 0L;

    case WM_SIZE:
        cx = LOWORD(l); cy = HIWORD(l);
        MoveWindow(hLog, 8, BANNER_CY, cx - 16, cy - BANNER_CY - STATUS_CY - INPUT_CY - 14, TRUE);
        MoveWindow(hIn, 8, cy - STATUS_CY - INPUT_CY - 7, cx - 16 - 40, INPUT_CY, TRUE);
        MoveWindow(hSend, cx - 8 - 34, cy - STATUS_CY - INPUT_CY - 7, 34, INPUT_CY, TRUE);
        return 0L;

    case WM_PAINT:
        Paint(h);
        return 0L;

    case WM_CTLCOLOR:
        if (HIWORD(l) == CTLCOLOR_EDIT || HIWORD(l) == CTLCOLOR_MSGBOX) {
            SetBkColor((HDC)w, RGB(255, 255, 255));
            SetTextColor((HDC)w, RGB(0, 0, 0));
            return (LONG)(WORD)hbrWhite;
        }
        break;

    case WM_DRAWITEM:
        DrawSend((LPDRAWITEMSTRUCT)l);
        return 1L;

    case WM_SETFOCUS:
        SetFocus(hIn);
        return 0L;

    case WM_SETCURSOR:
        if (fWaiting) { SetCursor(hWait); return 1L; }
        break;

    case WM_TIMER:
        Poll();
        return 0L;

    case WM_COMMAND:
        switch (w) {
        case IDC_SEND:  DoSend(); return 0L;
        case IDM_NEW:   NewChat(); return 0L;
        case IDM_EXIT:  DestroyWindow(h); return 0L;
        case IDM_ABOUT:
            MessageBox(h, APPNAME " for Microsoft Windows\n\n"
                "A 16-bit client for Microsoft Windows 3.1.\n\n"
                "Requires a serial port, a null modem cable and,\n"
                "on the other end of it, a rather large computer.\n\n"
                "An unofficial fan project.  Not affiliated with\nAnthropic or Microsoft.", "About Claude", MB_OK | MB_ICONINFORMATION);
            return 0L;
        }
        break;

    case WM_DESTROY:
        KillTimer(h, 1);
        if (idCom >= 0) CloseComm(idCom);
        PostQuitMessage(0);
        return 0L;
    }
    return DefWindowProc(h, m, w, l);
}

HFONT MkFont(int cy, int wt, BOOL it, char *face)
{
    return CreateFont(cy, 0, 0, 0, wt, (BYTE)it, 0, 0, ANSI_CHARSET, OUT_DEFAULT_PRECIS,
                      CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, VARIABLE_PITCH, face);
}

int PASCAL WinMain(HANDLE hI, HANDLE hPrev, LPSTR lpCmd, int nShow)
{
    WNDCLASS wc;
    MSG msg;
    HWND h;

    hInst = hI;
    hWait = LoadCursor(NULL, IDC_WAIT);
    hArrow = LoadCursor(NULL, IDC_ARROW);
    hIcon = LoadIcon(hI, "ClaudeIcon");
    hbrPaper = CreateSolidBrush(RGB(255, 251, 232));    /* dithers on a 16-colour display */
    hbmChk = CreateBitmap(8, 8, 1, 1, (LPSTR)wChk);
    hbrClay = CreatePatternBrush(hbmChk);
    hbrWhite = GetStockObject(WHITE_BRUSH);
    hfTitle = MkFont(35, 700, FALSE, "MS Serif");
    hfGreet = MkFont(19, 400, TRUE, "MS Serif");
    hfText = MkFont(16, 400, FALSE, "MS Serif");
    hfSmall = MkFont(13, 400, FALSE, "MS Sans Serif");
    if (!hPrev) {
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WndProc;
        wc.cbClsExtra = 0; wc.cbWndExtra = 0;
        wc.hInstance = hI;
        wc.hIcon = hIcon;
        wc.hCursor = hArrow;
        wc.hbrBackground = hbrPaper;
        wc.lpszMenuName = "ClaudeMenu";
        wc.lpszClassName = "Claude31";
        if (!RegisterClass(&wc)) return 1;
    }
    h = CreateWindow("Claude31", APPNAME, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                     60, 24, 520, 410, NULL, NULL, hI, 0L);
    if (!h) return 1;
    ShowWindow(h, nShow);
    UpdateWindow(h);
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return msg.wParam;
}
