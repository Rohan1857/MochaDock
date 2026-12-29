// Shared by the launcher and the tests: brings the menu part into exactly one program.
#pragma once
#include <windows.h>
#include <string>
inline bool MenuOn(DWORD pid) { HANDLE e = OpenEventW(SYNCHRONIZE, FALSE, (L"MochaMenu-" + std::to_wstring(pid)).c_str()); if (e) CloseHandle(e); return !!e; }
inline bool MenuFor(DWORD pid, wchar_t const* cls, wchar_t const* dll) {
    if (!pid) return false; if (MenuOn(pid)) return true; struct Ask { DWORD pid; wchar_t const* cls; HWND h; } q{pid, cls, nullptr};
    EnumWindows([](HWND h, LPARAM p) -> BOOL { auto q = reinterpret_cast<Ask*>(p); DWORD id; wchar_t c[64]; GetWindowThreadProcessId(h, &id); if (id == q->pid && GetClassNameW(h, c, 64) && !_wcsnicmp(c, q->cls, wcslen(q->cls))) { q->h = h; return FALSE; } return TRUE; }, reinterpret_cast<LPARAM>(&q));
    HMODULE m = q.h ? LoadLibraryExW(dll, nullptr, DONT_RESOLVE_DLL_REFERENCES) : nullptr; auto f = m ? reinterpret_cast<HOOKPROC>(GetProcAddress(m, "MochaMenuHook")) : nullptr; DWORD thread = q.h ? GetWindowThreadProcessId(q.h, nullptr) : 0; if (!f || !thread) return false;   // never thread 0: that would mean every program
    HHOOK k = SetWindowsHookExW(WH_GETMESSAGE, f, m, thread); if (!k) return false; bool on = false; for (int i = 0; i < 60 && !on; i++) { PostMessageW(q.h, WM_NULL, 0, 0); Sleep(50); on = MenuOn(pid); } UnhookWindowsHookEx(k); return on;
}
