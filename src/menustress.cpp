// menustress dll|- folder rounds : opens menus, Run and Properties again and again in this process; prints memory, handles and windows left.
#include <windows.h>
#include <shlobj.h>
#include <psapi.h>
#include <stdio.h>
#include <string>
static std::wstring g_dir; static HWND g_w; static int g_n;
static void State(char const* s) { PROCESS_MEMORY_COUNTERS_EX m{sizeof(m)}; GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&m, sizeof(m)); DWORD h; GetProcessHandleCount(GetCurrentProcess(), &h); int n = 0; EnumWindows([](HWND w, LPARAM p) -> BOOL { DWORD id; GetWindowThreadProcessId(w, &id); wchar_t c[32]; if (id == GetCurrentProcessId() && GetClassNameW(w, c, 32) && !wcscmp(c, L"MochaMenuGlass")) ++*(int*)p; return TRUE; }, (LPARAM)&n);
    printf("%s: %.1f MB, handles %lu, gdi %lu, user %lu, glass sheets left %d\n", s, m.PrivateUsage / 1048576., h, GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS), GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS), n); fflush(stdout); }
static void CALLBACK Tick(HWND h, UINT, UINT_PTR, DWORD) { if (++g_n == 1) PostMessageW(h, WM_KEYDOWN, VK_DOWN, 1); else if (g_n == 2) PostMessageW(h, WM_KEYDOWN, VK_RIGHT, 1); else if (g_n > 4) { KillTimer(h, 1); EndMenu(); } }
static BOOL CALLBACK Shut(HWND h, LPARAM) { DWORD p; GetWindowThreadProcessId(h, &p); wchar_t c[32]; if (p == GetCurrentProcessId() && IsWindowVisible(h) && GetClassNameW(h, c, 32) && !wcscmp(c, L"#32770")) PostMessageW(h, WM_CLOSE, 0, 0); return TRUE; }
int wmain(int, wchar_t** a) { SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); OleInitialize(nullptr); LoadLibraryW(L"shell32.dll"); HMODULE u = LoadLibraryW(L"uxtheme.dll"); reinterpret_cast<int(WINAPI*)(int)>(GetProcAddress(u, MAKEINTRESOURCEA(135)))(2);
    if (wcscmp(a[1], L"-")) { HMODULE m = LoadLibraryW(a[1]); auto f = m ? reinterpret_cast<BOOL(*)()>(GetProcAddress(m, "MochaMenuStart")) : nullptr; printf("started %d\n", f ? f() : -1); } g_dir = a[2]; int rounds = _wtoi(a[3]);
    g_w = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr); ShowWindow(g_w, SW_SHOWNOACTIVATE); MSG m; auto wait = [&](DWORD ms) { DWORD e = GetTickCount() + ms; while (GetTickCount() < e) { while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { if (!IsDialogMessageW(GetActiveWindow(), &m)) { TranslateMessage(&m); DispatchMessageW(&m); } } Sleep(4); } };
    HMENU q = CreatePopupMenu(), s = CreatePopupMenu(); for (int i = 0; i < 6; i++) { AppendMenuW(s, 0, 50 + i, L"Made up line"); } AppendMenuW(q, MF_POPUP, (UINT_PTR)s, L"More"); for (int i = 0; i < 9; i++) AppendMenuW(q, i % 4 ? 0 : MF_SEPARATOR, 1 + i, L"Another line");
    for (int i = 0; i <= rounds; i++) { if (i == 0 || i == 3 || i == rounds / 2 || i == rounds) { char b[24]; sprintf_s(b, "after %d", i); State(b); } if (i == rounds) break;
        for (int k = 0; k < 3; k++) { g_n = 0; SetTimer(g_w, 1, 25, Tick); TrackPopupMenuEx(q, TPM_RETURNCMD, 700 + k * 60, 300, g_w, nullptr); }
        SHObjectProperties(g_w, SHOP_FILEPATH, g_dir.c_str(), nullptr); wait(330); EnumWindows(Shut, 0); wait(60);
        HANDLE t = CreateThread(nullptr, 0, [](void*) -> DWORD { OleInitialize(nullptr); reinterpret_cast<void(WINAPI*)(HWND, HICON, LPCWSTR, LPCWSTR, LPCWSTR, UINT)>(GetProcAddress(GetModuleHandleW(L"shell32.dll"), MAKEINTRESOURCEA(61)))(nullptr, nullptr, nullptr, nullptr, nullptr, 2); OleUninitialize(); return 0; }, nullptr, 0, nullptr); wait(220); EnumWindows(Shut, 0); for (int z = 0; z < 40 && WaitForSingleObject(t, 0); z++) { wait(25); if (z % 8 == 7) EnumWindows(Shut, 0); } CloseHandle(t); }
    printf("finished\n"); return 0; }
