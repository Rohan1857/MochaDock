// menutest dll|- made|shell folder x y out.bmp truecap keys : opens a menu of its own, presses Down, takes a picture, closes it.
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <stdio.h>
#include <string>
static HWND g_w; static std::wstring g_cmd; static int g_step, g_keys, g_x, g_y; static bool g_sub; static IContextMenu2* g_c2;
static void CALLBACK Tick(HWND h, UINT, UINT_PTR, DWORD) {
    g_step++; if (g_step <= g_keys) PostMessageW(h, WM_KEYDOWN, VK_DOWN, 1); else if (g_step == g_keys + 1 && g_sub) PostMessageW(h, WM_KEYDOWN, VK_RIGHT, 1);
    else if (g_step == g_keys + 5) { STARTUPINFOW s{sizeof(s)}; s.dwFlags = STARTF_USESHOWWINDOW; PROCESS_INFORMATION p; if (g_cmd.size() && CreateProcessW(nullptr, g_cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p)) { WaitForSingleObject(p.hProcess, 6000); CloseHandle(p.hProcess); CloseHandle(p.hThread); } }
    else if (g_step > g_keys + 6) { KillTimer(h, 1); EndMenu(); }
}
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (g_c2 && (m == WM_INITMENUPOPUP || m == WM_DRAWITEM || m == WM_MEASUREITEM)) { g_c2->HandleMenuMsg(m, w, l); return m == WM_INITMENUPOPUP ? 0 : TRUE; } return DefWindowProcW(h, m, w, l); }
#include "testback.h"
static HBITMAP Icon(int i) { SHFILEINFOW f{}; SHSTOCKICONINFO s{sizeof(s)}; SHGetStockIconInfo(SHSTOCKICONID(i), SHGSI_ICON | SHGSI_SMALLICON, &s); BITMAPINFO b{{sizeof(BITMAPINFOHEADER), 20, -20, 1, 32}}; void* p; HBITMAP x = CreateDIBSection(nullptr, &b, 0, &p, nullptr, 0); HDC d = CreateCompatibleDC(nullptr); auto o = SelectObject(d, x); DrawIconEx(d, 0, 0, s.hIcon, 20, 20, 0, nullptr, DI_NORMAL); SelectObject(d, o); DeleteDC(d); DestroyIcon(s.hIcon); return x; }
int wmain(int n, wchar_t** a) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); OleInitialize(nullptr); HMODULE u = LoadLibraryW(L"uxtheme.dll"); reinterpret_cast<int(WINAPI*)(int)>(GetProcAddress(u, MAKEINTRESOURCEA(135)))(2); reinterpret_cast<void(WINAPI*)()>(GetProcAddress(u, MAKEINTRESOURCEA(136)))();
    if (wcscmp(a[1], L"-")) { HMODULE m = LoadLibraryW(a[1]); auto f = m ? reinterpret_cast<BOOL(*)()>(GetProcAddress(m, "MochaMenuStart")) : nullptr; printf("loaded %d started %d\n", !!m, f ? f() : -1); }
    WNDCLASSW c{0, Proc, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr, L"MochaMenuTest"}; RegisterClassW(&c); g_w = CreateWindowExW(WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, c.hInstance, nullptr); ShowWindow(g_w, SW_SHOWNOACTIVATE);
    g_x = _wtoi(a[4]); g_y = _wtoi(a[5]); g_keys = _wtoi(a[8]); g_sub = n > 9; if (wcscmp(a[6], L"-")) g_cmd = std::wstring(L"\"") + a[7] + L"\" \"" + a[6] + L"\" " + std::to_wstring(g_x - 60) + L" " + std::to_wstring(g_y - 40) + L" 900 800";
    HMENU m = CreatePopupMenu(); Backdrop(g_x - 60, g_y - 40, 900, 800);
    if (!wcscmp(a[2], L"made")) { HMENU s = CreatePopupMenu(); AppendMenuW(s, 0, 20, L"Small icons"); AppendMenuW(s, MF_CHECKED, 21, L"Medium icons"); AppendMenuW(s, 0, 22, L"Large icons"); AppendMenuW(m, MF_POPUP, (UINT_PTR)s, L"&View"); AppendMenuW(m, 0, 2, L"Sort by name\tCtrl+N"); AppendMenuW(m, 0, 3, L"Refresh"); AppendMenuW(m, MF_SEPARATOR, 0, nullptr); AppendMenuW(m, MF_GRAYED, 4, L"Paste"); AppendMenuW(m, MF_CHECKED, 5, L"Show names"); AppendMenuW(m, 0, 6, L"New folder"); AppendMenuW(m, 0, 7, L"Properties");
        MENUITEMINFOW i{sizeof(i), MIIM_BITMAP}; i.hbmpItem = Icon(3); SetMenuItemInfoW(m, 6, FALSE, &i); i.hbmpItem = Icon(79); SetMenuItemInfoW(m, 3, FALSE, &i); }
    else { IShellItem* i; IContextMenu* x; if (FAILED(SHCreateItemFromParsingName(a[3], nullptr, IID_PPV_ARGS(&i))) || FAILED(i->BindToHandler(nullptr, BHID_SFUIObject, IID_PPV_ARGS(&x)))) return 2; x->QueryInterface(&g_c2); x->QueryContextMenu(m, 0, 1, 0x7FFF, CMF_NORMAL); }
    SetTimer(g_w, 1, 130, Tick); int r = TrackPopupMenuEx(m, TPM_RETURNCMD, g_x, g_y, g_w, nullptr); printf("closed, picked %d\n", r); return 0;
}
