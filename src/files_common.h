// Shared by MochaFiles, the glass DLL (which attaches it to new File Explorer windows) and the launcher.
#pragma once
#include <windows.h>
#include <ocidl.h>
#include <xamlOM.h>
#include <tlhelp32.h>
#include <string>
#include "common.h"
inline std::wstring FilesEvent(DWORD pid) { return L"Local\\MochaFiles-" + std::to_wstring(pid); }
inline bool FilesOn(DWORD pid) { HANDLE e = OpenEventW(SYNCHRONIZE, FALSE, FilesEvent(pid).c_str()); if (e) CloseHandle(e); return !!e; }
inline HRESULT AttachFiles(DWORD pid, wchar_t const* dll) {   // uses the very WinUI File Explorer has loaded, so Windows updates don't matter
    wchar_t udk[MAX_PATH] = L""; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid); if (s == INVALID_HANDLE_VALUE) return E_FAIL; MODULEENTRY32W m{sizeof(m)};
    for (BOOL k = Module32FirstW(s, &m); k; k = Module32NextW(s, &m)) if (!_wcsicmp(m.szModule, L"Microsoft.Internal.FrameworkUdk.dll")) { wcscpy_s(udk, m.szExePath); break; }
    CloseHandle(s); if (!*udk) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND); HMODULE lib = LoadLibraryExW(udk, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH); if (!lib) return HRESULT_FROM_WIN32(GetLastError());
    auto f = reinterpret_cast<decltype(&InitializeXamlDiagnosticsEx)>(GetProcAddress(lib, "InitializeXamlDiagnosticsEx")); HRESULT h = E_FAIL;
    if (f) for (int i = 1; i <= 60; i++) { wchar_t n[64]; swprintf_s(n, L"WinUIVisualDiagConnection%d", i); h = f(n, pid, L"", dll, CLSID_MochaDock, nullptr); if (h != HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) break; }
    FreeLibrary(lib); return h;
}
