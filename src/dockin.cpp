// dockin dll : one try to bring a dock file into the taskbar; prints Windows' answer and how long the dock's event lived. Changes nothing else.
#include <windows.h>
#include <ocidl.h>
#include <xamlOM.h>
#include <stdio.h>
#include <string>
#include "common.h"
#include "glass_common.h"
static HANDLE done; static LONG64 seen, first, last;
int wmain(int n, wchar_t** a) {
    HWND t = FindWindowW(L"Shell_TrayWnd", nullptr); DWORD pid = 0; GetWindowThreadProcessId(t, &pid); done = CreateEventW(nullptr, TRUE, FALSE, nullptr); LARGE_INTEGER f, z; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&z);
    printf("taskbar process %lu, answers messages %d, visible %d\n", pid, SendMessageTimeoutW(t, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 1000, nullptr) != 0, IsWindowVisible(t)); fflush(stdout);
    static LONG64 z0; z0 = z.QuadPart; static double q; q = 1000. / f.QuadPart;
    HANDLE w = CreateThread(nullptr, 0, [](void*) -> DWORD { while (WaitForSingleObject(done, 0)) { if (HANDLE e = OpenEventW(SYNCHRONIZE, FALSE, MOCHADOCK_STOP_EVENT)) { CloseHandle(e); LARGE_INTEGER x; QueryPerformanceCounter(&x); if (!seen++) first = x.QuadPart; last = x.QuadPart; } YieldProcessor(); } return 0; }, nullptr, 0, nullptr);
    HRESULT h = AttachTo(pid, a[1]); LARGE_INTEGER e; QueryPerformanceCounter(&e); printf("answer %08lx after %.0f ms\n", h, (e.QuadPart - z0) * q); fflush(stdout); Sleep(2500); SetEvent(done); WaitForSingleObject(w, 1000);
    if (seen) printf("event seen from %.1f to %.1f ms\n", (first - z0) * q, (last - z0) * q); else printf("event never seen\n"); return 0; }
