// a window with the wallpaper behind the thing being photographed
#pragma once
#include <windows.h>
#include <string>
inline HWND Backdrop(int x, int y, int w, int h) {
    static HBITMAP b; wchar_t f[MAX_PATH]; if (!GetEnvironmentVariableW(L"MOCHA_BACK", f, MAX_PATH)) return nullptr; b = (HBITMAP)LoadImageW(nullptr, f, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
    WNDCLASSW c{0, [](HWND h, UINT m, WPARAM a, LPARAM l) -> LRESULT { if (m == WM_PAINT) { PAINTSTRUCT p; HDC d = BeginPaint(h, &p), s = CreateCompatibleDC(d); SelectObject(s, b); BitBlt(d, 0, 0, 2000, 2000, s, 300, 100, SRCCOPY); DeleteDC(s); EndPaint(h, &p); return 0; } return DefWindowProcW(h, m, a, l); }, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr, L"MochaBack"}; RegisterClassW(&c);
    HWND q = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"MochaBack", L"", WS_POPUP, x, y, w, h, nullptr, nullptr, c.hInstance, nullptr); ShowWindow(q, SW_SHOWNOACTIVATE); UpdateWindow(q); return q;
}
