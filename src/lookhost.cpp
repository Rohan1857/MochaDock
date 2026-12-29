// Test window for the taskbar glass and the song's gradient: lookhost.exe cover.bgra background.jpg y   (build_v2.cmd look)
#include "dock_v2.cpp"
#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); init_apartment(apartment_type::single_threaded); int n; auto a = CommandLineToArgvW(GetCommandLineW(), &n); int y = _wtoi(a[3]), W = 940, H = 93;
    WNDCLASSW w{}; w.lpfnWndProc = DefWindowProcW; w.hInstance = h; w.lpszClassName = L"MochaLookHost"; RegisterClassW(&w);
    HWND top = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, w.lpszClassName, L"Mocha look", WS_POPUP, 40, y, W, H, nullptr, nullptr, h, nullptr);
    auto mgr = Hosting::WindowsXamlManager::InitializeForCurrentThread(); Hosting::DesktopWindowXamlSource src; auto nat = src.as<IDesktopWindowXamlSourceNative>(); check_hresult(nat->AttachToWindow(top)); HWND in; nat->get_WindowHandle(&in); SetWindowPos(in, nullptr, 0, 0, W, H, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    Grid root, bar; if (a[2][0] == L'#') { uint32_t c = wcstoul(a[2] + 1, nullptr, 16); root.Background(SolidColorBrush(Windows::UI::Color{0xFF, uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)})); } else { ImageBrush b; b.ImageSource(Imaging::BitmapImage(Windows::Foundation::Uri(a[2]))); b.Stretch(Stretch::UniformToFill); root.Background(b); }
    bar.Height(kBar); bar.VerticalAlignment(VerticalAlignment::Bottom); bar.Margin({0, 0, 0, kFloat}); root.Children().Append(bar); src.Content(root);
    g = new State; g->tray = top; double x[4][2]{{8, 304}, {330, 570}, {590, 744}}; for (int i = 0; i < 3; i++) { auto p = Pill(kRadius); auto t = Line(12.5, {0xFF, 0xFF, 0xFF, 0xFF}); t.Text(i ? L"2:46 PM  ENG  80%" : L"Evening by the pond  -  Test Artist"); t.Margin({16, 0, 0, 0}); t.VerticalAlignment(VerticalAlignment::Center); p.Child().as<Border>().Child(t); bar.Children().Append(p); Place(p, x[i][0], x[i][1]); }
    Windows::UI::Color c{}, d{}; if (FILE* f; !_wfopen_s(&f, a[1], L"rb")) { std::vector<uint8_t> v(32 * 32 * 4); size_t k = fread(v.data(), 1, v.size(), f); fclose(f); c = Tone(v.data(), k, &d); }
    ShowWindow(top, SW_SHOWNOACTIVATE); DispatcherTimer t; t.Interval(std::chrono::milliseconds(700)); int step = 0;
    t.Tick([&](auto&&, auto&&) { if (step == 0) Wash({0x66, 0x90, 0x50, 0x20}, {0x48, 0x20, 0x70, 0x60}); if (step == 1) Wash({}, {}); if (step == 2) Wash(c, d); if (++step == 11) ExitProcess(0); }); t.Start();   // changes mid-fade on purpose
    MSG m; while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); } return 0;
}
