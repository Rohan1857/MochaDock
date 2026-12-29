// Cost of the glow, alone in a window: glowbench.exe variant seconds   (build_v2.cmd bench)
// 7 dock without glow, 8 dock with the light around it, 9 also the light under one icon
// 0 no glow, 1 glow, 2 glow in 30 steps a second, 3 glow in 20 steps, 4 glow without glass behind, 5 inside only, 6 edge only
#include "dock_v2.cpp"
#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); init_apartment(apartment_type::single_threaded); int k = _wtoi(__wargv[1]), sec = _wtoi(__wargv[2]), W = k > 6 ? 700 : 390, H = 93;
    WNDCLASSW w{}; w.lpfnWndProc = DefWindowProcW; w.hInstance = h; w.lpszClassName = L"MochaBench"; RegisterClassW(&w);
    HWND top = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, w.lpszClassName, L"Mocha bench", WS_POPUP, 40, 60, W, H, nullptr, nullptr, h, nullptr);
    auto mgr = Hosting::WindowsXamlManager::InitializeForCurrentThread(); Hosting::DesktopWindowXamlSource src; auto nat = src.as<IDesktopWindowXamlSourceNative>(); check_hresult(nat->AttachToWindow(top)); HWND in; nat->get_WindowHandle(&in); SetWindowPos(in, nullptr, 0, 0, W, H, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    Grid root; root.Background(Blend({{0, {255, 40, 60, 90}}, {.5, {255, 120, 110, 100}}, {1, {255, 20, 20, 30}}}, true)); if (auto pic = _wgetenv(L"MOCHA_PIC")) { ImageBrush b; b.ImageSource(Imaging::BitmapImage(Windows::Foundation::Uri(std::wstring(pic) + L"/back.jpg"))); b.Stretch(Stretch::UniformToFill); b.AlignmentY(AlignmentY::Center); root.Background(b); }
    src.Content(root); g = new State; g->tray = top;
    auto p = Pill(16); p.Width(k > 6 ? 520 : 296); p.Height(50); p.VerticalAlignment(VerticalAlignment::Center); p.Margin({8, 0, 0, 0}); p.Visibility(Visibility::Visible); if (k == 4) p.Background(SolidColorBrush(Windows::UI::Color{255, 50, 50, 60})); root.Children().Append(p);
    if (k == 2) glow::Rate = 30; if (k == 3) glow::Rate = 20; if (k == 1 || k > 3) glow::Rate = 0;
    if (k > 6) {
        Grid both; auto q = MakeGlow(15, true); auto lamp = MakeLamp(); if (k == 9) both.Children().Append(lamp->host); if (k > 7) both.Children().Append(q->host); StackPanel icons; icons.Orientation(Orientation::Horizontal); icons.HorizontalAlignment(HorizontalAlignment::Center);
        for (int i = 0; i < 11; i++) { Border b; b.Width(28); b.Height(28); b.CornerRadius({7, 7, 7, 7}); b.Margin({8, 0, 8, 0}); b.VerticalAlignment(VerticalAlignment::Center); if (auto pic = _wgetenv(L"MOCHA_PIC"); pic && i < 7) { wchar_t const* name[]{L"thispc", L"folder", L"downloads", L"music", L"videos", L"pictures", L"drive"}; ImageBrush q; q.ImageSource(Imaging::BitmapImage(Windows::Foundation::Uri(std::wstring(pic) + L"/" + name[i] + L".png"))); b.Background(q); b.CornerRadius({0, 0, 0, 0}); b.Width(34); b.Height(34); }
            else if (pic) continue;
            else b.Background(SolidColorBrush(Windows::UI::Color{255, uint8_t(70 + 14 * i), 110, uint8_t(200 - 11 * i)})); icons.Children().Append(b); } both.Children().Append(icons); p.Child().as<Border>().Child(both);
        Windows::UI::Color a{0x66, 0x9E, 0x60, 0x38}, b{0x48, 0x60, 0x70, 0x80}; Tint(q, a, b); DispatcherTimer t; t.Interval(std::chrono::milliseconds(300)); t.Tick([q, lamp, a, b, k, t](auto&&, auto&&) { t.Stop(); if (k > 7) Run(q, true); if (k == 9) { lamp->v.Offset({260.f + 2 * 44 - kLampW / 2, float(lamp->host.ActualHeight()) - kLampH, 0}); Light(lamp, true, a, b); } }); t.Start();
    } else if (k) { auto q = MakeGlow(15); p.Child().as<Border>().Child(q->host); Tint(q, {0x66, 0x9E, 0x60, 0x38}, {0x48, 0x60, 0x70, 0x80}); if (k == 5) { q->v.Shapes().RemoveAt(3); q->v.Shapes().RemoveAt(2); } if (k == 6) { q->v.Shapes().RemoveAt(1); q->v.Shapes().RemoveAt(0); } DispatcherTimer t; t.Interval(std::chrono::milliseconds(200)); t.Tick([q, t](auto&&, auto&&) { t.Stop(); Run(q, true); }); t.Start(); }
    ShowWindow(top, SW_SHOWNOACTIVATE); SetTimer(nullptr, 0, sec * 1000, [](HWND, UINT, UINT_PTR, DWORD) { ExitProcess(0); }); MSG m; while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); } return 0;
}
