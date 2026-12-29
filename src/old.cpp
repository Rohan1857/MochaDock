// Glass for Windows' small old windows (Run, Properties) and for Everything. One dark colour of the window is made the hole that shows the glass behind it,
// so letters and buttons stay solid. Each window is dressed once, just before it appears; nothing runs in between.
#include <windows.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <vssym32.h>
#include <dwmapi.h>
#include <string>
#include <algorithm>
#include "minhook/include/MinHook.h"
void* GlassBehind(HWND h, bool clearer, bool keyed = false); bool ThemeIs(HTHEME h, wchar_t const* name);
#ifdef MENU_LOG
void LogLine(wchar_t const* f, ...);
#else
#define LogLine(...) (void)0
#endif
bool MenuOff();   // menu.cpp
thread_local int t_old = 0;   // dressed windows on this thread
namespace {
constexpr COLORREF Hole = RGB(24, 27, 36), Field = RGB(33, 37, 47), White = RGB(0xEE, 0xF1, 0xF6), Soft = RGB(0xA0, 0xAA, 0xBA), Line = RGB(0x4A, 0x50, 0x5C); constexpr wchar_t const* Mine = L"MochaOld"; enum { Run = 1, Sheet, Every, Copy }; constexpr COLORREF CopyBack = RGB(0x2C, 0x2C, 0x2C);
HBRUSH hole, field;
bool Is(HWND h, wchar_t const* n) { wchar_t c[64]; return GetClassNameW(h, c, 64) && !_wcsicmp(c, n); }
bool Main(HWND h) { wchar_t c[64]; return GetClassNameW(h, c, 64) && (!wcscmp(c, L"EVERYTHING") || !wcsncmp(c, L"EVERYTHING_(", 12)); }   // Everything's window; other copies of it carry their name in brackets
int Kind(HWND h) { return Main(h) ? Every : !Is(h, L"#32770") ? 0 : Is(GetDlgItem(h, 12320), L"SysTabControl32") ? Sheet : GetDlgItem(h, 12298) && Is(GetDlgItem(h, 12298), L"ComboBox") ? Run : 0; }
LRESULT CALLBACK OnTab(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
void Dark(HWND k) { static auto f = reinterpret_cast<BOOL(WINAPI*)(HWND, BOOL)>(GetProcAddress(GetModuleHandleW(L"uxtheme.dll"), MAKEINTRESOURCEA(133))); if (f) f(k, TRUE); }   // allow the dark versions in this window
BOOL CALLBACK Paint(HWND k, LPARAM kind) {   // Windows' own dark versions of the controls
    wchar_t c[64]; GetClassNameW(k, c, 64); auto is = [&](wchar_t const* n) { return !_wcsicmp(c, n); }; Dark(k);
    if (is(L"ComboBox") || is(L"Edit")) SetWindowTheme(k, L"DarkMode_CFD", nullptr); else if (is(L"Button")) SetWindowTheme(k, L"DarkMode_Explorer", nullptr);
    else if (is(L"SysTabControl32") || is(L"msctls_progress32") || is(L"msctls_statusbar32")) SetWindowTheme(k, L"DarkMode_DarkTheme", nullptr); else if (is(L"SysHeader32")) SetWindowTheme(k, L"DarkMode_ItemsView", nullptr);
    else if (is(L"SysListView32")) { SetWindowTheme(k, L"DarkMode_Explorer", nullptr); SendMessageW(k, LVM_SETBKCOLOR, 0, Hole); SendMessageW(k, LVM_SETTEXTBKCOLOR, 0, Hole); SendMessageW(k, LVM_SETTEXTCOLOR, 0, White); }
    else if (is(L"SysTreeView32")) { SetWindowTheme(k, L"DarkMode_Explorer", nullptr); SendMessageW(k, TVM_SETBKCOLOR, 0, Hole); SendMessageW(k, TVM_SETTEXTCOLOR, 0, White); }
    if (is(L"SysTabControl32")) SetWindowSubclass(k, OnTab, 0x4D72, 1); else if (is(L"msctls_statusbar32")) SetWindowSubclass(k, OnTab, 0x4D72, 3); else if (is(L"SysListView32")) SetWindowSubclass(k, OnTab, 0x4D72, 4); else if (kind == Every && is(L"SysHeader32")) SetWindowSubclass(k, OnTab, 0x4D72, 5); else if (kind == Every && is(L"Edit")) SetWindowSubclass(k, OnTab, 0x4D72, 6); else if (is(L"EVERYTHING_TOOLBAR")) SetWindowSubclass(k, OnTab, 0x4D72, 0); else if (RECT r; is(L"Static") && GetWindowRect(k, &r) && r.bottom - r.top <= 4 && r.right - r.left > 40) SetWindowSubclass(k, OnTab, 0x4D72, 2);
    return TRUE;
}
LRESULT CALLBACK OnTab(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR what) {   // 1: the strip beside the tabs, 2: a dividing line, 0: a strip of tools
    if (m == WM_ERASEBKGND && what != 4 && what != 6) { RECT r; GetClientRect(h, &r); FillRect(reinterpret_cast<HDC>(w), &r, hole); return 1; }
    if ((m == WM_PAINT || m == WM_NCPAINT) && what == 2) { ValidateRect(h, nullptr); HDC d = GetWindowDC(h); RECT r; GetWindowRect(h, &r); OffsetRect(&r, -r.left, -r.top); FillRect(d, &r, hole); r.bottom = r.top + 1; HBRUSH b = CreateSolidBrush(Line); FillRect(d, &r, b); DeleteObject(b); ReleaseDC(h, d); return 0; }
    if (m == WM_CTLCOLOREDIT || m == WM_CTLCOLORLISTBOX) { auto d = reinterpret_cast<HDC>(w); SetTextColor(d, White); SetBkColor(d, Field); return reinterpret_cast<LRESULT>(field); }
    if (m == WM_CTLCOLORSTATIC || m == WM_CTLCOLORBTN) { auto d = reinterpret_cast<HDC>(w); SetTextColor(d, White); SetBkColor(d, Hole); return reinterpret_cast<LRESULT>(hole); }
    if (m == WM_NOTIFY && Is(reinterpret_cast<NMHDR*>(l)->hwndFrom, L"SysHeader32") && reinterpret_cast<NMHDR*>(l)->code == NM_CUSTOMDRAW) { auto c = reinterpret_cast<NMCUSTOMDRAW*>(l); if (c->dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW; if (c->dwDrawStage == CDDS_ITEMPREPAINT) { SetTextColor(c->hdc, White); return CDRF_DODEFAULT; } }
    if (m == WM_PAINT && what == 0) { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); FillRect(d, &p.rcPaint, hole); if (HWND e = FindWindowExW(h, nullptr, L"Edit", nullptr)) { RECT r; GetWindowRect(e, &r); MapWindowPoints(nullptr, h, reinterpret_cast<POINT*>(&r), 2); InflateRect(&r, 1, 1); HBRUSH b = CreateSolidBrush(RGB(0x5E, 0x67, 0x78)); FrameRect(d, &r, b); DeleteObject(b); } EndPaint(h, &p); return 0; }
    if (m == WM_NCPAINT && what == 6) { HDC d = GetWindowDC(h); RECT o, c; GetWindowRect(h, &o); GetClientRect(h, &c); MapWindowPoints(h, nullptr, reinterpret_cast<POINT*>(&c), 2); OffsetRect(&c, -o.left, -o.top); OffsetRect(&o, -o.left, -o.top); ExcludeClipRect(d, c.left, c.top, c.right, c.bottom); FillRect(d, &o, field); HBRUSH b = CreateSolidBrush(RGB(0x5E, 0x67, 0x78)); FrameRect(d, &o, b); DeleteObject(b); ReleaseDC(h, d); return 0; }   // frame of the search box
    if (m == WM_PAINT && what == 5) { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); RECT all; GetClientRect(h, &all); FillRect(d, &all, hole); auto f = SelectObject(d, reinterpret_cast<HFONT>(SendMessageW(h, WM_GETFONT, 0, 0))); SetBkMode(d, TRANSPARENT); SetTextColor(d, Soft); HBRUSH b = CreateSolidBrush(Line);   // column titles
        for (int i = 0, n = Header_GetItemCount(h); i < n; i++) { wchar_t s[128]{}; HDITEMW q{HDI_TEXT | HDI_FORMAT}; q.pszText = s; q.cchTextMax = 127; RECT t; if (!SendMessageW(h, HDM_GETITEMW, i, reinterpret_cast<LPARAM>(&q)) || !Header_GetItemRect(h, i, &t)) continue; RECT e{t.right - 1, t.top + 5, t.right, t.bottom - 5}; FillRect(d, &e, b); t.left += 7; t.right -= 8;
            if (q.fmt & (HDF_SORTUP | HDF_SORTDOWN)) wcscat_s(s, q.fmt & HDF_SORTUP ? L"  \x25B4" : L"  \x25BE"); DrawTextW(d, s, -1, &t, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS | ((q.fmt & HDF_JUSTIFYMASK) == HDF_RIGHT ? DT_RIGHT : (q.fmt & HDF_JUSTIFYMASK) == HDF_CENTER ? DT_CENTER : 0)); }
        DeleteObject(b); SelectObject(d, f); EndPaint(h, &p); return 0; }
    if (m == WM_PAINT && what == 3) { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); RECT r; GetClientRect(h, &r); FillRect(d, &r, hole); auto f = SelectObject(d, reinterpret_cast<HFONT>(SendMessageW(h, WM_GETFONT, 0, 0))); SetBkMode(d, TRANSPARENT); SetTextColor(d, White); int n = int(SendMessageW(h, SB_GETPARTS, 0, 0));   // the bottom strip
        for (int i = 0; i < (std::max)(n, 1); i++) { LRESULT q = SendMessageW(h, SB_GETTEXTLENGTHW, i, 0); if (HIWORD(q) & SBT_OWNERDRAW) continue; std::wstring s(LOWORD(q) + 1, 0); SendMessageW(h, SB_GETTEXTW, i, reinterpret_cast<LPARAM>(s.data())); RECT t; SendMessageW(h, SB_GETRECT, i, reinterpret_cast<LPARAM>(&t)); t.left += 4; DrawTextW(d, s.c_str(), -1, &t, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS); } SelectObject(d, f); EndPaint(h, &p); return 0; }
    if (m == WM_PAINT && what == 1) { LRESULT r = DefSubclassProc(h, m, w, l); RECT c; GetClientRect(h, &c); HRGN rest = CreateRectRgnIndirect(&c); int n = TabCtrl_GetItemCount(h), on = TabCtrl_GetCurSel(h); LONG low = 0; for (int i = 0; i < n; i++) { RECT t; TabCtrl_GetItemRect(h, i, &t); low = (std::max)(low, t.bottom); if (i == on) InflateRect(&t, 2, 2); else if (i == n - 1) t.right -= 2; HRGN a = CreateRectRgnIndirect(&t); CombineRgn(rest, rest, a, RGN_DIFF); DeleteObject(a); }
        HRGN page = CreateRectRgn(0, low, c.right, c.bottom); CombineRgn(rest, rest, page, RGN_DIFF); HDC d = GetDC(h); FillRgn(d, rest, hole); ReleaseDC(h, d); DeleteObject(page); DeleteObject(rest); return r; }
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, OnTab, id); return DefSubclassProc(h, m, w, l);
}
struct BarItem { DRAWITEMSTRUCT d; HMENU m; HDC dc; DWORD f, gap; int at; };
LRESULT CALLBACK On(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    bool mine = GetPropW(h, Mine) != nullptr;
    if (!mine && (m == WM_SHOWWINDOW && w || m == WM_WINDOWPOSCHANGING && reinterpret_cast<WINDOWPOS*>(l)->flags & SWP_SHOWWINDOW)) {
        HWND top = GetAncestor(h, GA_ROOT); int k = top == h ? Kind(h) : GetPropW(top, Mine) || Kind(top) == Sheet ? 9 : 0; LogLine(L"old kind %d", k); if (!k) { RemoveWindowSubclass(h, On, id); return DefSubclassProc(h, m, w, l); }
        SetPropW(h, Mine, reinterpret_cast<HANDLE>(LONG_PTR(k))); mine = true; t_old++; if (!hole) { hole = CreateSolidBrush(Hole); field = CreateSolidBrush(Field); } if (k == Every) if (auto f = reinterpret_cast<int(WINAPI*)(int)>(GetProcAddress(GetModuleHandleW(L"uxtheme.dll"), MAKEINTRESOURCEA(135)))) { f(2); if (auto q = reinterpret_cast<void(WINAPI*)()>(GetProcAddress(GetModuleHandleW(L"uxtheme.dll"), MAKEINTRESOURCEA(136)))) q(); }
        Dark(h); EnumChildWindows(h, Paint, k); EnableThemeDialogTexture(h, ETDT_DISABLE);
        if (k != 9) { BOOL dark = TRUE; COLORREF cap = Hole, edge = Line, text = White; DwmSetWindowAttribute(h, 20, &dark, 4); DwmSetWindowAttribute(h, 35, &cap, 4); DwmSetWindowAttribute(h, 34, &edge, 4); DwmSetWindowAttribute(h, 36, &text, 4);
            SetWindowLongPtrW(h, GWL_EXSTYLE, GetWindowLongPtrW(h, GWL_EXSTYLE) | WS_EX_LAYERED); SetLayeredWindowAttributes(h, Hole, 255, LWA_COLORKEY); if (!GlassBehind(h, false, true)) SetLayeredWindowAttributes(h, 0, 255, LWA_ALPHA); }
    }
    if (mine) switch (m) {
        case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect(reinterpret_cast<HDC>(w), &r, hole); return 1; }
        case WM_PAINT: if (GetPropW(h, Mine) == reinterpret_cast<HANDLE>(LONG_PTR(Run))) { PAINTSTRUCT p; FillRect(BeginPaint(h, &p), &p.rcPaint, hole); EndPaint(h, &p); return 0; } break;
        case WM_CTLCOLORDLG: return reinterpret_cast<LRESULT>(hole);
        case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: { DefSubclassProc(h, m, w, l); auto d = reinterpret_cast<HDC>(w); SetTextColor(d, IsWindowEnabled(reinterpret_cast<HWND>(l)) ? White : Soft); SetBkColor(d, Hole); return reinterpret_cast<LRESULT>(hole); }
        case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: { auto d = reinterpret_cast<HDC>(w); SetTextColor(d, White); SetBkColor(d, Field); return reinterpret_cast<LRESULT>(field); }
        case WM_NOTIFY: { auto n = reinterpret_cast<NMHDR*>(l);
            if (n->code == NM_CUSTOMDRAW && Is(n->hwndFrom, L"Button")) { auto c = reinterpret_cast<NMCUSTOMDRAW*>(l); auto t = GetWindowLongW(n->hwndFrom, GWL_STYLE) & BS_TYPEMASK;   // tick boxes write their text in black
                if (c->dwDrawStage == CDDS_PREPAINT && (t == BS_AUTOCHECKBOX || t == BS_CHECKBOX || t == BS_AUTORADIOBUTTON || t == BS_RADIOBUTTON || t == BS_AUTO3STATE || t == BS_3STATE)) {
                    wchar_t s[256]; int n1 = GetWindowTextW(n->hwndFrom, s, 256); RECT r = c->rc; HTHEME th = OpenThemeData(n->hwndFrom, L"Button"); int st = int(SendMessageW(n->hwndFrom, BM_GETCHECK, 0, 0)); bool on = IsWindowEnabled(n->hwndFrom), hot = c->uItemState & CDIS_HOT; bool radio = t == BS_AUTORADIOBUTTON || t == BS_RADIOBUTTON;
                    FillRect(c->hdc, &r, hole); SIZE z{16, 16}; GetThemePartSize(th, c->hdc, radio ? BP_RADIOBUTTON : BP_CHECKBOX, 1, nullptr, TS_DRAW, &z); RECT b{r.left, r.top + (r.bottom - r.top - z.cy) / 2, r.left + z.cx, 0}; b.bottom = b.top + z.cy; DrawThemeBackground(th, c->hdc, radio ? BP_RADIOBUTTON : BP_CHECKBOX, st * 4 + (!on ? 4 : hot ? 2 : 1), &b, nullptr); CloseThemeData(th);
                    auto f = SelectObject(c->hdc, reinterpret_cast<HFONT>(SendMessageW(n->hwndFrom, WM_GETFONT, 0, 0))); SetBkMode(c->hdc, TRANSPARENT); SetTextColor(c->hdc, on ? White : Soft); r.left = b.right + z.cx / 4; DrawTextW(c->hdc, s, n1, &r, DT_SINGLELINE | DT_VCENTER | (SendMessageW(n->hwndFrom, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL ? DT_HIDEPREFIX : 0)); SelectObject(c->hdc, f);
                    return CDRF_SKIPDEFAULT; } } break; }
        case 0x91: { auto p = reinterpret_cast<HDC*>(l + 8); MENUBARINFO b{sizeof(b)}; RECT o; if (GetMenuBarInfo(h, OBJID_MENU, 0, &b)) { GetWindowRect(h, &o); OffsetRect(&b.rcBar, -o.left, -o.top); FillRect(*p, &b.rcBar, hole); } return 1; }   // menu bar
        case 0x92: { auto i = reinterpret_cast<BarItem*>(l); wchar_t s[128]{}; MENUITEMINFOW q{sizeof(q), MIIM_STRING}; q.dwTypeData = s; q.cch = 127; GetMenuItemInfoW(i->m, i->at, TRUE, &q); bool hot = i->d.itemState & (ODS_HOTLIGHT | ODS_SELECTED); FillRect(i->dc, &i->d.rcItem, hot ? field : hole);
            SetBkMode(i->dc, TRANSPARENT); SetTextColor(i->dc, i->d.itemState & (ODS_GRAYED | ODS_DISABLED) ? Soft : White); DrawTextW(i->dc, s, -1, &i->d.rcItem, DT_CENTER | DT_SINGLELINE | DT_VCENTER | (i->d.itemState & ODS_NOACCEL ? DT_HIDEPREFIX : 0)); return 1; }
        case WM_NCPAINT: case WM_NCACTIVATE: { LRESULT r = DefSubclassProc(h, m, w, l); if (GetMenu(h)) { POINT o{0, 0}; RECT a, c; ClientToScreen(h, &o); GetWindowRect(h, &a); GetClientRect(h, &c); RECT line{o.x - a.left, o.y - a.top - 1, o.x - a.left + c.right, o.y - a.top}; HDC d = GetWindowDC(h); FillRect(d, &line, hole); ReleaseDC(h, d); } return r; }   // light line under the menu bar
        case WM_NCDESTROY: t_old--; RemovePropW(h, Mine); RemoveWindowSubclass(h, On, id); break;
    }
    return DefSubclassProc(h, m, w, l);
}
thread_local HHOOK t_watch = nullptr;
LRESULT CALLBACK Watch(int code, WPARAM w, LPARAM l) {   // only on this thread, only while a dialog is being made
    if (code == HC_ACTION) { auto m = reinterpret_cast<CWPSTRUCT*>(l); if (m->message == WM_INITDIALOG && Is(m->hwnd, L"#32770")) { SetWindowSubclass(m->hwnd, On, 0x4D71, 0); if (t_watch) { UnhookWindowsHookEx(t_watch); t_watch = nullptr; } } }
    return CallNextHookEx(nullptr, code, w, l);
}
using Make = INT_PTR(WINAPI*)(HINSTANCE, LPCDLGTEMPLATEW, HWND, DLGPROC, LPARAM, DWORD); Make oShow, oMake;
void DressCopy(HWND h) {   // already dark: its plain background becomes the hole
    SetPropW(h, Mine, reinterpret_cast<HANDLE>(LONG_PTR(Copy))); LogLine(L"copy window"); COLORREF cap = Hole, edge = Line; DwmSetWindowAttribute(h, 35, &cap, 4); DwmSetWindowAttribute(h, 34, &edge, 4);
    SetWindowLongPtrW(h, GWL_EXSTYLE, GetWindowLongPtrW(h, GWL_EXSTYLE) | WS_EX_LAYERED); SetLayeredWindowAttributes(h, CopyBack, 255, LWA_COLORKEY); if (!GlassBehind(h, false, true)) SetLayeredWindowAttributes(h, 0, 255, LWA_ALPHA);
}
thread_local HWND t_copy = nullptr; thread_local HHOOK t_wait = nullptr;
LRESULT CALLBACK Shown(int code, WPARAM w, LPARAM l) {   // on the copy window's own thread, from its creation until it appears (it changes its message handling in between)
    if (code == HC_ACTION && t_copy) { auto m = reinterpret_cast<CWPSTRUCT*>(l); if (m->hwnd == t_copy && (m->message == WM_SHOWWINDOW && m->wParam || m->message == WM_WINDOWPOSCHANGING && reinterpret_cast<WINDOWPOS*>(m->lParam)->flags & SWP_SHOWWINDOW || m->message == WM_NCDESTROY)) { HWND h = t_copy; t_copy = nullptr; if (t_wait) { UnhookWindowsHookEx(t_wait); t_wait = nullptr; } if (m->message != WM_NCDESTROY) DressCopy(h); } }
    return CallNextHookEx(nullptr, code, w, l);
}
decltype(&CreateWindowExW) oNew; HWND WINAPI hNew(DWORD x, LPCWSTR c, LPCWSTR n, DWORD s, int X, int Y, int W, int H, HWND p, HMENU m, HINSTANCE i, void* l) { HWND h = oNew(x, c, n, s, X, Y, W, H, p, m, i, l);
    if (h && !(s & WS_CHILD) && !MenuOff() && Is(h, L"OperationStatusWindow")) { t_copy = h; if (!t_wait) t_wait = SetWindowsHookExW(WH_CALLWNDPROC, Shown, nullptr, GetCurrentThreadId()); } return h; }
struct Eye { HHOOK mine = nullptr; Eye() { if (!t_watch && !MenuOff()) mine = t_watch = SetWindowsHookExW(WH_CALLWNDPROC, Watch, nullptr, GetCurrentThreadId()); } ~Eye() { if (mine && t_watch == mine) { UnhookWindowsHookEx(mine); t_watch = nullptr; } } };
INT_PTR WINAPI hShow(HINSTANCE i, LPCDLGTEMPLATEW t, HWND o, DLGPROC p, LPARAM l, DWORD f) { Eye e; return oShow(i, t, o, p, l, f); }
INT_PTR WINAPI hMake(HINSTANCE i, LPCDLGTEMPLATEW t, HWND o, DLGPROC p, LPARAM l, DWORD f) { Eye e; return oMake(i, t, o, p, l, f); }
}
bool OldBack(HTHEME h, HDC d, int part, int, RECT const* r) {   // the white and grey areas of Run, and the page of Properties
    if (!r) return false; HWND w = WindowFromDC(d); if (w && !GetPropW(GetAncestor(w, GA_ROOT), Mine)) return false;
    if (ThemeIs(h, L"TaskDialog") && (part == TDLG_PRIMARYPANEL || part == TDLG_SECONDARYPANEL || part == TDLG_FOOTNOTEPANE || part == TDLG_EXPANDEDFOOTERAREA) || ThemeIs(h, L"Tab") && (part == TABP_PANE || part == TABP_BODY)) { FillRect(d, r, hole); return true; } return false;
}
void CALLBACK Front(HWINEVENTHOOK, DWORD, HWND h, LONG, LONG, DWORD, DWORD) {
    if (!h || MenuOff() || !Main(h)) return; DWORD pid = 0; GetWindowThreadProcessId(h, &pid); if (HANDLE e = OpenEventW(SYNCHRONIZE, FALSE, (L"MochaMenu-" + std::to_wstring(pid)).c_str())) { CloseHandle(e); return; }
    HMODULE me; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&Front), &me); wchar_t f[MAX_PATH]; GetModuleFileNameW(me, f, MAX_PATH); std::wstring dir(f); dir.resize(dir.find_last_of(L'\\') + 1);
    std::wstring cmd = L"\"" + dir + L"MochaDock.exe\" -menu " + std::to_wstring(pid); STARTUPINFOW s{sizeof(s)}; PROCESS_INFORMATION p; if (CreateProcessW((dir + L"MochaDock.exe").c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p)) { CloseHandle(p.hThread); CloseHandle(p.hProcess); }
}
void OldWatch() {   // a sleeping thread in the taskbar's process; Windows wakes it only when another window comes to the front
    DWORD pid = 0; GetWindowThreadProcessId(FindWindowW(L"Shell_TrayWnd", nullptr), &pid); if (pid != GetCurrentProcessId()) return;
    if (HANDLE t = CreateThread(nullptr, 64 * 1024, [](void*) -> DWORD { SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, Front, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m); return 0; }, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr)) CloseHandle(t);
}
void OldNow() {   // on Everything's window thread: its window is already there
    EnumThreadWindows(GetCurrentThreadId(), [](HWND h, LPARAM) -> BOOL { if (Main(h)) { SetWindowSubclass(h, On, 0x4D71, 0); if (IsWindowVisible(h)) { SendMessageW(h, WM_SHOWWINDOW, TRUE, 0); SetWindowPos(h, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED); RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN); } } return TRUE; }, 0);
}
bool OldStart() {   // this process only
    HMODULE u = GetModuleHandleW(L"user32.dll"); struct { char const* n; void* mine; void** was; } all[]{{"DialogBoxIndirectParamAorW", &hShow, reinterpret_cast<void**>(&oShow)}, {"CreateDialogIndirectParamAorW", &hMake, reinterpret_cast<void**>(&oMake)}, {"CreateWindowExW", &hNew, reinterpret_cast<void**>(&oNew)}};
    for (auto& e : all) { auto f = reinterpret_cast<void*>(GetProcAddress(u, e.n)); auto r = f ? MH_CreateHook(f, e.mine, e.was) : MH_UNKNOWN; LogLine(L"dialogs %d", int(r)); if (r != MH_OK) return false; } return true;
}
