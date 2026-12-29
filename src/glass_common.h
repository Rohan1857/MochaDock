// Shared by the glass DLL and the launcher.
#pragma once
#include <windows.h>
#include <securityappcontainer.h>
#include <string>
static const std::wstring MOCHAGLASS_EVENT = L"MochaGlass-";
inline std::wstring ExeOf(DWORD pid) {
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) return L"";
    wchar_t n[MAX_PATH]; DWORD c = MAX_PATH; bool ok = QueryFullProcessImageNameW(p, 0, n, &c); CloseHandle(p); wchar_t* s = ok ? wcsrchr(n, L'\\') : nullptr; return s ? s + 1 : L"";
}
// Sandboxed processes keep their named events in a folder of their own.
inline HANDLE GlassEvent(DWORD pid, DWORD access) {
    auto exe = ExeOf(pid); if (exe.empty()) return nullptr; std::wstring name = MOCHAGLASS_EVENT + exe; HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid), t = nullptr;
    if (p && OpenProcessToken(p, TOKEN_QUERY, &t)) { DWORD box = 0, n = 0; wchar_t path[256]; if (GetTokenInformation(t, TokenIsAppContainer, &box, sizeof(box), &n) && box && GetAppContainerNamedObjectPath(t, nullptr, 256, path, &n)) name = std::wstring(path) + L"\\" + name; CloseHandle(t); }
    if (p) CloseHandle(p); return OpenEventW(access, FALSE, name.c_str());
}
inline bool GlassOn(DWORD pid) {   // one that is just being switched off is waited for, then counts as off
    for (int i = 0; i < 30; i++) { HANDLE e = GlassEvent(pid, SYNCHRONIZE); if (!e) return false; bool leaving = WaitForSingleObject(e, 0) == WAIT_OBJECT_0; CloseHandle(e); if (!leaving) return true; Sleep(50); }
    return true;
}
inline HRESULT AttachTo(DWORD pid, wchar_t const* dll) {
    static auto f = reinterpret_cast<decltype(&InitializeXamlDiagnosticsEx)>(GetProcAddress(LoadLibraryExW(L"Windows.UI.Xaml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), "InitializeXamlDiagnosticsEx"));
    HRESULT hr = E_FAIL; if (f) for (int i = 1; i <= 200; i++) { wchar_t c[64]; swprintf_s(c, L"VisualDiagConnection%d", i); hr = f(c, pid, L"", dll, CLSID_MochaDock, nullptr); if (hr != HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) break; }
    return hr;
}
