// Test window for the music card: same code as the dock, but outside Explorer. build_v2.cmd host
#include "dock_v2.cpp"
#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>
static Dock* hd; static int phase = 0, sub = 0; static HWND top;
static void Likes() {   // -like: uses both hearts once and logs what they show; MOCHA_PORT = stand-in for Aeri
    static int k = 0; auto m = g->music; auto say = [&](wchar_t const* w) { Note(std::wstring(_wgetenv(L"MOCHA_PORT")) + L" " + w + L": state " + std::to_wstring(m->liked) + L", shown " + std::to_wstring(int(m->heart.Visibility() == Visibility::Visible)) + L" filled " + std::to_wstring(int(unbox_value<hstring>(m->heart.Content()) == L"\uEB52")) + (m->cHeart ? L", card filled " + std::to_wstring(int(unbox_value<hstring>(m->cHeart.Content()) == L"\uEB52")) + L" [" + std::wstring(m->cArtist.Text()) + L" / " + std::wstring(m->cAlbum.Text()) + L"]" : L"") + L", pill [" + std::wstring(m->artist.Text()) + L"]"); };
    auto push = [](Button const& b) { Automation::Peers::ButtonAutomationPeer(b).Invoke(); };
    switch (k++) { case 0: StartMusic(hd); break; case 10: say(L"first look"); push(m->heart); break; case 12: say(L"after pill click"); break; case 22: say(L"settled"); OpenCard(m); break; case 27: say(L"card open"); push(m->cHeart); break; case 38: say(L"after card click"); break; case 55: say(L"later"); ExitProcess(0); }
}
static void Tick() {
    try {
        if (wcsstr(GetCommandLineW(), L"-like")) { Likes(); return; }
        if (phase == 0) { StartMusic(hd); Note(g->music ? L"host: widget started" : L"host: NO widget"); phase = wcsstr(GetCommandLineW(), L"-vanish") ? 2 : 1; sub = 0; return; }
        if (phase == 1) { if (++sub == 5) { if (!g->music->s) Note(L"host: no test track"); SetEvent(CreateEventW(nullptr, FALSE, FALSE, L"Local\\MochaTestCard")); } if (sub == 45) { phase = 2; sub = 0; } return; }
        if (wcsstr(GetCommandLineW(), L"-vanish")) {   // music ends and the pill disappears while the card is open; then switch off, with the taskbar-like resize
            int q = sub % 8, n = sub / 8; if (q == 0) { StopMusic(); hd->frame.Height(NAN); SetWindowPos(top, nullptr, 40, 760, 420, 70, SWP_NOZORDER | SWP_NOACTIVATE); StartMusic(hd); } if (q == 3) OpenCard(g->music);
            if (q == 5) { auto m = g->music; Drop(m); m->timer.Stop(); m->beat.Stop(); m->running = false; Show(m, false); Note(L"host: pill gone under open card, round " + std::to_wstring(n + 1)); }
            if (q == 6 + n % 2) { StopMusic(); hd->frame.Height(48); SetWindowPos(top, nullptr, 40, 790, 420, 48, SWP_NOZORDER | SWP_NOACTIVATE); Note(L"host: off"); }
            if (++sub == 48) { Note(L"host: finished without a crash"); ExitProcess(0); } return; }
        int k = sub % 6;   // switch off with the card open, several times; odd rounds: closing at the same moment
        if (k == 0) { StopMusic(); StartMusic(hd); } if (k == 3) OpenCard(g->music); if (k == 5) { if ((sub / 6) & 1 && g->music->card) { auto c = g->music->card; c.Hide(); } StopMusic(); Note(L"host: off with card open, round " + std::to_wstring(sub / 6 + 1)); }
        if (++sub == 36) { Note(L"host: finished without a crash"); ExitProcess(0); }
    } catch (hresult_error const& e) { Note(L"host: FAILED " + std::wstring(e.message())); ExitProcess(3); }
}
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); init_apartment(apartment_type::single_threaded);
    WNDCLASSW w{}; w.lpfnWndProc = DefWindowProcW; w.hInstance = h; w.lpszClassName = L"MochaCardHost"; RegisterClassW(&w);
    top = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, w.lpszClassName, L"Mocha test", WS_POPUP, 40 + (_wgetenv(L"MOCHA_PORT") ? (_wtoi(_wgetenv(L"MOCHA_PORT")) - 26550) * 450 : 0), 760, 420, 70, nullptr, nullptr, h, nullptr);
    auto mgr = Hosting::WindowsXamlManager::InitializeForCurrentThread(); Hosting::DesktopWindowXamlSource src; auto n = src.as<IDesktopWindowXamlSourceNative>(); check_hresult(n->AttachToWindow(top)); HWND in; n->get_WindowHandle(&in); SetWindowPos(in, nullptr, 0, 0, 420, 70, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    Grid outer, root; root.Name(L"RootGrid"); root.Background(SolidColorBrush(Windows::UI::Color{0xFF, 0x30, 0x34, 0x40})); if (auto pic = _wgetenv(L"MOCHA_PIC")) { ImageBrush b; b.ImageSource(Imaging::BitmapImage(Windows::Foundation::Uri(std::wstring(pic) + L"/back.jpg"))); b.Stretch(Stretch::UniformToFill); root.Background(b); }
    outer.Children().Append(root); src.Content(outer);
    g = new State; g->tray = top; hd = new Dock; hd->frame = outer; ShowWindow(top, SW_SHOWNOACTIVATE);
    DispatcherTimer t; t.Interval(std::chrono::milliseconds(400)); t.Tick([](auto&&, auto&&) { Tick(); }); t.Start();
    MSG m; while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); } return 0;
}
