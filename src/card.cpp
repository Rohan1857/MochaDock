// MochaCard.exe x y: the music card, a program of its own so it can never take Explorer down.
// Started by a click on the song in the taskbar, exits when the card closes. Same code as the pill.
#define MOCHA_CARD
#include "dock_v2.cpp"
#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR args, int) {
    HANDLE one = CreateMutexW(nullptr, TRUE, L"Local\\MochaCard"); if (!one || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    int x = 8, y = 0; swscanf_s(args, L"%d %d", &x, &y);
    try {
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); init_apartment(apartment_type::single_threaded);
        if (y <= 0) y = GetSystemMetrics(SM_CYSCREEN) - 90;
        WNDCLASSW w{}; w.lpfnWndProc = DefWindowProcW; w.hInstance = h; w.lpszClassName = L"MochaCard"; RegisterClassW(&w);
        HWND top = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP, w.lpszClassName, L"Now playing", WS_POPUP, x, y, 2, 2, nullptr, nullptr, h, nullptr);   // unseen: only the place the card hangs from
        auto mgr = Hosting::WindowsXamlManager::InitializeForCurrentThread(); Hosting::DesktopWindowXamlSource src; auto n = src.as<IDesktopWindowXamlSourceNative>(); check_hresult(n->AttachToWindow(top)); HWND in; n->get_WindowHandle(&in); SetWindowPos(in, nullptr, 0, 0, 2, 2, SWP_SHOWWINDOW);
        Grid outer, root; root.Name(L"RootGrid"); root.Opacity(0); outer.Children().Append(root); src.Content(outer);
        g = new State; g->tray = top; auto d = new Dock; d->frame = outer; ShowWindow(top, SW_SHOW); SetForegroundWindow(top);
        DispatcherTimer t; t.Interval(std::chrono::milliseconds(40));
        t.Tick([d](auto&&, auto&&) { static int n = 0; static bool open = false; n++;
            try { if (!g->music) { StartMusic(d); return; } auto m = g->music;
                if (!open) { if (m->s && !m->shown.empty()) { OpenCard(m); open = true; } else if (n > 60) ExitProcess(2); }
                else if (!m->card) ExitProcess(0);
                else { static int away = 0; DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); away = pid == GetCurrentProcessId() ? 0 : away + 1; if (away > 30) ExitProcess(0); } }   /* never left behind when another window is in use */ catch (...) { ExitProcess(3); } }); t.Start();
        MSG m; while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); }
    } catch (...) { return 3; } return 0;
}
