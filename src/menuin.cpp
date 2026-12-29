// menuin dll pid class : loads the menu part into one program, by the thread of one window of that program. Used for tests; the launcher does the same.
#include <windows.h>
#include <stdio.h>
#include "menu_common.h"
int wmain(int n, wchar_t** a) { if (n < 4) return 2; DWORD pid = wcstoul(a[2], nullptr, 10); EnumWindows([](HWND h, LPARAM p) -> BOOL { DWORD id; wchar_t c[64]; DWORD th = GetWindowThreadProcessId(h, &id); if (id == DWORD(p)) { GetClassNameW(h, c, 64); printf("%ls thread %lu; ", c, th); } return TRUE; }, pid); HMODULE t = LoadLibraryExW(a[1], nullptr, DONT_RESOLVE_DLL_REFERENCES); printf("\ndll %p err %lu proc %p\n", t, GetLastError(), t ? GetProcAddress(t, "MochaMenuHook") : nullptr); bool k = MenuFor(pid, a[3], a[1]); printf("in %d err %lu\n", k, GetLastError()); fflush(stdout); return !k; }
