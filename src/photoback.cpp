// photoback x y w h seconds : a picture (MOCHA_BACK) behind what is being photographed, never takes the focus.
#include "testback.h"
#include <stdlib.h>
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); auto a = __wargv; if (__argc < 6 || !Backdrop(_wtoi(a[1]), _wtoi(a[2]), _wtoi(a[3]), _wtoi(a[4]))) return 1; SetTimer(nullptr, 0, _wtoi(a[5]) * 1000, [](HWND, UINT, UINT_PTR, DWORD) { ExitProcess(0); }); MSG m; while (GetMessageW(&m, nullptr, 0, 0)) DispatchMessageW(&m); return 0; }
