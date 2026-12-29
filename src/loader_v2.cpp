// Attaches the dock to the taskbar and the size change to Start, then exits. "-off" removes both.
#include <windows.h>
#include <ocidl.h>
#include <xamlOM.h>
#include <stdio.h>
#include <string>
#include <tlhelp32.h>
#include "common.h"
#include "glass_common.h"
#include "files_common.h"
#include <set>
#include "menu_common.h"
#define DOCK_DLL L"MochaDock37.dll"
#define GLASS_DLL L"MochaGlass20.dll"
#define FILES_DLL L"MochaFiles15.dll"
#define MENU_DLL L"MochaMenu1.dll"
#define START_DLL L"MochaStart4.dll"
static DWORD FindExe(wchar_t const* exe) {
    DWORD me = 0, s = 0, id = 0; ProcessIdToSessionId(GetCurrentProcessId(), &me);
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e{sizeof(e)};
    for (BOOL k = Process32FirstW(h, &e); k; k = Process32NextW(h, &e)) if (!_wcsicmp(e.szExeFile, exe) && ProcessIdToSessionId(e.th32ProcessID, &s) && s == me) id = e.th32ProcessID;
    CloseHandle(h); return id;
}
static DWORD FindStart() { return FindExe(L"StartMenuExperienceHost.exe"); }
static DWORD FindTaskbar() {
    DWORD pid = 0; HWND t = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (t && FindWindowExW(t, nullptr, L"Windows.UI.Composition.DesktopWindowContentBridge", nullptr)) GetWindowThreadProcessId(t, &pid);
    return pid;
}
static bool Active(wchar_t const* ev) { HANDLE e = OpenEventW(SYNCHRONIZE, FALSE, ev); if (e) CloseHandle(e); return !!e; }
static void Off(wchar_t const* ev) { if (HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, ev)) { SetEvent(e); CloseHandle(e); } }
static bool Attach(DWORD (*find)(), std::wstring const& dll, wchar_t const* ev) {
    static auto f = reinterpret_cast<decltype(&InitializeXamlDiagnosticsEx)>(GetProcAddress(LoadLibraryExW(L"Windows.UI.Xaml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), "InitializeXamlDiagnosticsEx"));
    if (!f) return false;
    for (int attempt = 0; attempt < 30; attempt++) {   // at sign-in these may still be starting
        if (Active(ev)) return true;
        if (DWORD pid = find()) {
            for (int i = 1; i <= 200; i++) { wchar_t c[64]; swprintf_s(c, L"VisualDiagConnection%d", i);
                if (f(c, pid, L"", dll.c_str(), CLSID_MochaDock, nullptr) != HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) break; }
        }
        Sleep(2000);   // the DLL keeps its event open only while it is working
    }
    return Active(ev);
}
// Glass: Start and Explorer once; the panels now if they are awake, otherwise Explorer's listener adds it when they open.
static bool GlassFor(DWORD pid, std::wstring const& dll) {
    if (!pid) return false; if (GlassOn(pid)) return true;
    for (int n = 0; n < 8; n++) { AttachTo(pid, dll.c_str()); for (int i = 0; i < 20; i++) { if (GlassOn(pid)) return true; Sleep(100); } } return false;
}
static std::set<DWORD> FilesOpen() {   // processes that show File Explorer windows
    std::set<DWORD> all; EnumWindows([](HWND h, LPARAM p) -> BOOL { wchar_t c[32]; if (GetClassNameW(h, c, 32) && !wcscmp(c, L"CabinetWClass")) { DWORD id = 0; GetWindowThreadProcessId(h, &id); reinterpret_cast<std::set<DWORD>*>(p)->insert(id); } return TRUE; }, reinterpret_cast<LPARAM>(&all)); return all;
}
static bool FilesFor(DWORD pid, std::wstring const& dll) {   // one helper per window process; a new window needs a moment before it can be reached
    HANDLE one = CreateMutexW(nullptr, TRUE, (L"Local\\MochaFilesHelper-" + std::to_wstring(pid)).c_str()); if (one && GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(one); return true; } bool on = false;
    for (int n = 0; n < 40 && !on; n++) { on = FilesOn(pid); if (on) break; if (SUCCEEDED(AttachFiles(pid, dll.c_str()))) for (int i = 0; i < 20 && !on; i++) { on = FilesOn(pid); if (!on) Sleep(50); } else Sleep(75); }
    if (one) CloseHandle(one); return on;
}
static bool MenuInTaskbar(DWORD pid, std::wstring const& dll) {   // the same way in as the dock: needs no place in Windows' list of hook files
    if (!pid) return false; for (int n = 0; n < 6; n++) { if (MenuOn(pid)) return true; AttachTo(pid, dll.c_str()); for (int i = 0; i < 20; i++) { if (MenuOn(pid)) return true; Sleep(100); } } return false;
}
static DWORD EveryWindow() { HWND h = FindWindowW(L"EVERYTHING", nullptr); DWORD p = 0; if (h) GetWindowThreadProcessId(h, &p); return p; }
static void EveryColours(std::wstring const& dir) {   // once: Everything's own colour settings, prepared in a file beside this program; only while Everything is closed (it writes its settings when it closes)
    std::wstring todo = dir + L"theme\\everything colours.txt"; if (GetFileAttributesW(todo.c_str()) == INVALID_FILE_ATTRIBUTES || EveryWindow() || FindWindowW(L"EVERYTHING_TASKBAR_NOTIFICATION", nullptr)) return;
    wchar_t ini[MAX_PATH]; ExpandEnvironmentStringsW(L"%APPDATA%\\Everything\\Everything.ini", ini, MAX_PATH); if (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES || !CopyFileW(ini, (dir + L"theme\\Everything settings before.ini").c_str(), TRUE)) return;
    wchar_t all[8192]; DWORD n = GetPrivateProfileSectionW(L"Everything", all, 8192, todo.c_str()); for (wchar_t* p = all; n && *p; p += wcslen(p) + 1) if (wchar_t* e = wcschr(p, L'=')) { std::wstring k(p, e); WritePrivateProfileStringW(L"Everything", k.c_str(), e + 1, ini); } MoveFileW(todo.c_str(), (dir + L"theme\\everything colours - done.txt").c_str());
}
// Flight mode for the notch's button. Windows has no official way for this; it is the same part of Windows its own switch talks to. A program of its own, so a mistake cannot hurt Explorer.
struct __declspec(uuid("DB3AFBFB-08E6-46C6-AA70-BF9A34C30AB7")) IRadioManager : IUnknown { virtual HRESULT __stdcall IsRMSupported(DWORD*) = 0; virtual HRESULT __stdcall GetUIRadioInstances(void**) = 0; virtual HRESULT __stdcall GetSystemRadioState(int*, int*, int*) = 0; virtual HRESULT __stdcall SetSystemRadioState(int) = 0; };
static int Flight(bool on) {
    static constexpr GUID id{0x581333F6, 0x28DB, 0x41BE, {0xBC, 0x7A, 0xFF, 0x20, 0x1F, 0x12, 0xF3, 0xF6}}; CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); IRadioManager* m = nullptr; HRESULT h = CoCreateInstance(id, nullptr, CLSCTX_LOCAL_SERVER, __uuidof(IRadioManager), reinterpret_cast<void**>(&m)); if (FAILED(h)) return 32; h = m->SetSystemRadioState(on ? 0 : 1); m->Release(); return FAILED(h) ? 33 : 0;
}
int wmain(int argc, wchar_t** argv) {
    if (argc > 1 && !wcscmp(argv[1], L"-off")) { Off(MOCHADOCK_STOP_EVENT); Off(MOCHADOCK_START_STOP_EVENT);
        for (auto n : {L"explorer.exe", L"StartMenuExperienceHost.exe", L"ShellHost.exe", L"ShellExperienceHost.exe"}) if (DWORD p = FindExe(n)) if (HANDLE e = GlassEvent(p, EVENT_MODIFY_STATE)) { SetEvent(e); CloseHandle(e); }
        for (DWORD p : FilesOpen()) Off(FilesEvent(p).c_str());
        for (DWORD p : {FindTaskbar(), EveryWindow()}) if (p) Off((L"MochaMenu-" + std::to_wstring(p)).c_str());
        return 0; }
    wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); std::wstring dir(p); dir.resize(dir.find_last_of(L'\\') + 1);
    if (argc > 2 && !wcscmp(argv[1], L"-flight")) return Flight(_wtoi(argv[2]) != 0);
    if (argc > 2 && !wcscmp(argv[1], L"-files")) return FilesFor(wcstoul(argv[2], nullptr, 10), dir + FILES_DLL) ? 0 : 8;
    if (argc > 2 && !wcscmp(argv[1], L"-menu")) return MenuFor(wcstoul(argv[2], nullptr, 10), L"EVERYTHING", (dir + MENU_DLL).c_str()) ? 0 : 16;
    bool a = Attach(FindTaskbar, dir + DOCK_DLL, MOCHADOCK_STOP_EVENT), b = Attach(FindStart, dir + START_DLL, MOCHADOCK_START_STOP_EVENT);
    for (DWORD p : FilesOpen()) FilesFor(p, dir + FILES_DLL);
    bool d = MenuInTaskbar(FindTaskbar(), dir + MENU_DLL); if (d) EveryColours(dir); if (d && EveryWindow()) MenuFor(EveryWindow(), L"EVERYTHING", (dir + MENU_DLL).c_str());
    bool c = GlassFor(FindTaskbar(), dir + GLASS_DLL) & GlassFor(FindStart(), dir + GLASS_DLL); GlassFor(FindExe(L"ShellHost.exe"), dir + GLASS_DLL);   // last in the taskbar: each part that comes in later would push out the glass's listener
    return (d ? 0 : 16) | (a ? 0 : 1) | (b ? 0 : 2) | (c ? 0 : 4);
}
