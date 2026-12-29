// The notch: one small glass window at the top middle of the screen, part of the dock (no program of its own).
// A song plays: cover, name, buttons, battery, time. No song: date, time, battery. A click opens it: song position, four switches, brightness and volume.
// It steps aside when a window is under it; resting the mouse on the top edge of the screen brings it back. It is a window, not a pop-up: a pop-up card inside Explorer once took Explorer down.
// Switch it off: an empty file "notch off.txt" beside the program, then restart the taskbar.
#pragma once
#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>
#include <dwmapi.h>
#include "ctl.h"
#pragma comment(lib, "dwmapi.lib")
static constexpr double kNW = 540, kNH = 200, kHead = 50, kSeek = 32, kPanel = 80, kSongW = 512, kIdleW = 316, kIdleOpenW = 480, kNR = 20;
static constexpr Windows::UI::Color kSilver{0xFF, 0xA9, 0xB8, 0xCC}, kInk{0xFF, 0x16, 0x1B, 0x26}, kSoft{0xFF, 0xB9, 0xC6, 0xD8}, kWhite{0xFF, 0xF4, 0xF6, 0xFA};
struct Notch {
    HWND top = nullptr, in = nullptr; Hosting::DesktopWindowXamlSource src{nullptr}; Grid root{nullptr}, slot{nullptr}, idle{nullptr}, seek{nullptr}, panel{nullptr}; Border pill{nullptr}, right{nullptr}; CompositeTransform at{nullptr};
    Glow* glow = nullptr; Animation::Storyboard grow{nullptr}, slide{nullptr}; DispatcherTimer look{nullptr}; int growTurn = 0, slideTurn = 0;
    bool open = false, shown = false, peek = false; double w = 0, h = 0; int edge = 0, away = 0, held = 0, beat = 0, minute = -1;
    LinearGradientBrush ink{nullptr}; std::vector<TextBlock> time, date, charge, cell; Slider sun{nullptr}, vol{nullptr}; TextBlock sunN{nullptr}, volN{nullptr}; bool mine = false; Border disc[4]{nullptr, nullptr, nullptr, nullptr}; Button key[4]{nullptr, nullptr, nullptr, nullptr};
    ctl::rad::Radio wifi{nullptr}, blue{nullptr};
};
static bool Here(Notch* n) { return g && g->notch == n; }
static bool SongOn() { auto m = g->music; return m && m->pill && m->pill.Visibility() == Visibility::Visible; }
static void NotchPlace(Notch* n, double w, double h) {   // only this part of the window is there for the mouse
#ifdef MOCHA_TEST
    if (GetEnvironmentVariableW(L"MOCHA_PIC", nullptr, 0)) return;   // for the pictures of the page: the whole window, with a backdrop
#endif
    int W = Px(n->top, kNW), a = Px(n->top, w) / 2 + 1; SetWindowRgn(n->top, CreateRectRgn(W / 2 - a, 0, W / 2 + a, Px(n->top, h) + 1), TRUE);
}
static void NotchHome(Notch* n) {   // top middle of the main screen
    MONITORINFO mi{sizeof(mi)}; GetMonitorInfoW(MonitorFromWindow(g->tray, MONITOR_DEFAULTTOPRIMARY), &mi); int W = Px(n->top, kNW), H = Px(n->top, kNH), x = (mi.rcMonitor.left + mi.rcMonitor.right - W) / 2, y = mi.rcMonitor.top;
#ifdef MOCHA_TEST
    x = GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN) + 200;
#endif
    SetWindowPos(n->top, HWND_TOPMOST, x, y, W, H, SWP_NOACTIVATE); if (n->in) SetWindowPos(n->in, nullptr, 0, 0, W, H, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}
static Animation::DoubleAnimation Glide(DependencyObject const& o, wchar_t const* what, double from, double to, int ms, bool layout) {
    Animation::DoubleAnimation a; a.From(from); a.To(to); a.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds(ms))); a.EnableDependentAnimation(layout); a.FillBehavior(Animation::FillBehavior::Stop); Animation::CubicEase e; e.EasingMode(Animation::EasingMode::EaseOut); a.EasingFunction(e);
    Animation::Storyboard::SetTarget(a, o); Animation::Storyboard::SetTargetProperty(a, what); return a;
}
static void NotchFit(Notch* n) {   // the size that belongs to what is shown now
    bool song = SongOn(); double w = song ? kSongW : n->open ? kIdleOpenW : kIdleW, h = kHead + (n->open ? kPanel + (song ? kSeek : 0) : 0);
    auto see = [](UIElement const& e, bool on) { auto v = on ? Visibility::Visible : Visibility::Collapsed; if (e.Visibility() != v) e.Visibility(v); }; see(n->right, song); see(n->idle, !song); see(n->seek, song && n->open); see(n->panel, n->open);
    if (n->w == w && n->h == h) return; double fw = n->pill.ActualWidth(), fh = n->pill.ActualHeight(); n->w = w; n->h = h; if (n->grow) n->grow.Stop(); n->pill.Width(w); n->pill.Height(h); int turn = ++n->growTurn;
    if (!n->shown || fw < 1) { NotchPlace(n, w, h); return; } NotchPlace(n, max(w, fw), max(h, fh));
    Animation::Storyboard s; s.Children().Append(Glide(n->pill, L"Width", fw, w, 260, true)); s.Children().Append(Glide(n->pill, L"Height", fh, h, 260, true)); n->grow = s;
    s.Completed([n, turn](auto&&, auto&&) { if (Here(n) && turn == n->growTurn) NotchPlace(n, n->w, n->h); }); s.Begin();
}
static void NotchShow(Notch* n, bool on) {
    if (n->shown == on) return; n->shown = on; int turn = ++n->slideTurn; if (n->slide) n->slide.Stop(); double far_ = -n->h - 4; if (on) ShowWindow(n->top, SW_SHOWNOACTIVATE);
    n->at.TranslateY(on ? 0 : far_); Animation::Storyboard s; s.Children().Append(Glide(n->at, L"TranslateY", on ? far_ : 0, on ? 0 : far_, on ? 240 : 170, false)); n->slide = s;
    s.Completed([n, turn, on](auto&&, auto&&) { if (Here(n) && turn == n->slideTurn && !on) ShowWindow(n->top, SW_HIDE); }); s.Begin(); GlowCheck();
}
static void NotchClock(Notch* n) {
    wchar_t t[40]{}, y[40]{}, c[16]{}; GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, nullptr, nullptr, t, 40); GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, nullptr, L"ddd, d MMM", y, 40, nullptr); for (auto& x : n->time) if (x.Text() != t) x.Text(t); for (auto& x : n->date) if (x.Text() != y) x.Text(y);
    SYSTEM_POWER_STATUS p{}; bool has = GetSystemPowerStatus(&p) && !(p.BatteryFlag & 128) && p.BatteryLifePercent <= 100; int full = has ? p.BatteryLifePercent : 0, ten = min(10, full / 10); if (has) swprintf_s(c, L"%d%%", full);
    static constexpr wchar_t plain[]{0xE850, 0xE851, 0xE852, 0xE853, 0xE854, 0xE855, 0xE856, 0xE857, 0xE858, 0xE859, 0xE83F}, fed[]{0xE85A, 0xE85B, 0xE85C, 0xE85D, 0xE85E, 0xE85F, 0xE860, 0xE861, 0xE862, 0xE83E, 0xEA93}; wchar_t gl[2]{(p.ACLineStatus == 1 ? fed : plain)[ten], 0}; if (!has) gl[0] = 0;
    for (auto& x : n->charge) if (x.Text() != c) x.Text(c); for (auto& x : n->cell) if (x.Text() != gl) x.Text(gl);
}
static void Disc(Notch* n, int i, int on) {   // 1 on, 0 off, -1 this PC does not have it
    n->disc[i].Background(SolidColorBrush(on == 1 ? kSilver : Windows::UI::Color{0x1A, 0xFF, 0xFF, 0xFF})); n->key[i].Foreground(SolidColorBrush(on == 1 ? kInk : kWhite)); n->disc[i].Opacity(on < 0 ? .35 : 1); n->key[i].IsEnabled(on >= 0); n->key[i].Tag(box_value(on));
}
static void Levels(Notch* n) {   // sliders show what Windows has now
    if (GetAsyncKeyState(VK_LBUTTON) < 0) return; n->mine = true; float v = Volume(); int s = ctl::Screen(); auto put = [](Slider const& x, TextBlock const& t, int k) { x.IsEnabled(k >= 0); x.Value(max(0, k)); t.Text(k < 0 ? L"" : to_hstring(k)); }; put(n->vol, n->volN, v < 0 ? -1 : int(v * 100 + .5f)); put(n->sun, n->sunN, s); n->mine = false;
}
static fire_and_forget Switches(Notch* n) {
    auto disp = n->root.Dispatcher(); Disc(n, 2, ctl::Night()); Disc(n, 3, ctl::Flying());
    try { if (!n->wifi && !n->blue) { co_await ctl::rad::Radio::RequestAccessAsync(); auto all = co_await ctl::rad::Radio::GetRadiosAsync(); co_await resume_foreground(disp); if (!Here(n)) co_return; for (auto const& r : all) { if (r.Kind() == ctl::rad::RadioKind::WiFi) n->wifi = r; if (r.Kind() == ctl::rad::RadioKind::Bluetooth) n->blue = r; } }
        auto on = [](ctl::rad::Radio const& r) { return !r ? -1 : int(r.State() == ctl::rad::RadioState::On); }; Disc(n, 0, on(n->wifi)); Disc(n, 1, on(n->blue)); } catch (...) {}
}
static fire_and_forget Flip(Notch* n, int i) {
    auto disp = n->root.Dispatcher(); int was = unbox_value_or<int>(n->key[i].Tag(), 0); if (was < 0) co_return; Disc(n, i, !was);
    try { if (i < 2) { auto r = i ? n->blue : n->wifi; if (r) co_await r.SetStateAsync(was ? ctl::rad::RadioState::Off : ctl::rad::RadioState::On); }
        else if (i == 2) ctl::NightSet(!was);
        else { HMODULE self; wchar_t p[MAX_PATH]; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&NotchClock), &self); GetModuleFileNameW(self, p, MAX_PATH); std::wstring exe(p); exe.resize(exe.find_last_of(L'\\') + 1); exe += L"MochaDock.exe"; auto cmd = L"\"" + exe + L"\" -flight " + (was ? L"0" : L"1");   // in a short-lived program of its own: Windows has no official way, so it must not be able to hurt Explorer
#ifndef MOCHA_TEST
            STARTUPINFOW si{sizeof(si)}; PROCESS_INFORMATION pi{}; if (CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
#endif
        }
        co_await resume_after(std::chrono::milliseconds(1200)); co_await resume_foreground(disp); if (Here(n) && n->open) Switches(n); } catch (...) {}   // then show what really happened
}
static void NotchOpen(Notch* n, bool on) { if (n->open == on) return; n->open = on; n->away = 0; if (on) { Levels(n); Switches(n); if (g->music) Draw(g->music); } n->look.Interval(std::chrono::milliseconds(150)); NotchFit(n); }
static int Under(Notch* n) {   // 0 nothing below the notch, 1 a window, 2 something that fills the whole screen
    RECT me, x, r; GetWindowRect(n->top, &me); int mid = (me.left + me.right) / 2, half = Px(n->top, kSongW / 2); me = {mid - half, me.top, mid + half, me.top + Px(n->top, kHead)}; MONITORINFO mi{sizeof(mi)}; GetMonitorInfoW(MonitorFromWindow(n->top, MONITOR_DEFAULTTOPRIMARY), &mi); auto& s = mi.rcMonitor;
    for (HWND h = GetTopWindow(nullptr); h; h = GetWindow(h, GW_HWNDNEXT)) { if (h == n->top || !IsWindowVisible(h) || IsIconic(h) || !GetWindowRect(h, &r) || !IntersectRect(&x, &r, &me)) continue; auto ex = GetWindowLongPtrW(h, GWL_EXSTYLE); bool fills = r.left <= s.left && r.top <= s.top && r.right >= s.right && r.bottom >= s.bottom;
        if (ex & (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE) || (ex & WS_EX_TOOLWINDOW && !(fills && ex & WS_EX_TOPMOST))) continue; wchar_t c[64]{}; GetClassNameW(h, c, 64); bool shell = false; for (auto k : {L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"XamlExplorerHostIslandWindow", L"Windows.UI.Core.CoreWindow"}) shell |= !wcscmp(c, k); if (shell) continue;
        DWORD cloaked = 0; if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked) continue; return fills && !IsZoomed(h) ? 2 : 1; } return 0;
}
static void NotchLook(Notch* n) {
    SYSTEMTIME t; GetLocalTime(&t); if (t.wMinute != n->minute) { n->minute = t.wMinute; NotchClock(n); }
#ifndef MOCHA_TEST
    int under = Under(n); POINT c{}; GetCursorPos(&c); RECT r; GetWindowRect(n->top, &r); int mid = (r.left + r.right) / 2, half = Px(n->top, n->w / 2); bool in = n->shown && c.x >= mid - half && c.x <= mid + half && c.y >= r.top && c.y <= r.top + Px(n->top, n->h); auto m = g->music;
    if (n->open || n->peek) { n->away = in || (m && m->drag) || (GetAsyncKeyState(VK_LBUTTON) < 0 && n->open) ? 0 : n->away + 1; if (n->away >= 6) { n->peek = false; NotchOpen(n, false); } }
    if (under == 1 && !n->peek && !n->open) { n->edge = c.y <= r.top && std::abs(c.x - mid) < Px(n->top, kSongW / 2) && GetAsyncKeyState(VK_LBUTTON) >= 0 ? n->edge + 1 : 0; if (n->edge >= 3) { n->peek = true; n->away = 0; n->edge = 0; } } else n->edge = 0;   // a short rest on the edge, so reaching for a browser tab does not call it
    bool down = GetAsyncKeyState(VK_LBUTTON) < 0; n->held = down && !in && !n->open ? n->held + 1 : 0; if (n->held >= 2 && c.y < r.top + (GetSystemMetrics(SM_CYSCREEN) / 3)) under = 2;   // something is being dragged to the top: Windows' own share bar and window layouts appear there
    if (under == 2) { n->peek = false; if (n->open) NotchOpen(n, false); } NotchShow(n, under == 0 || (under == 1 && (n->peek || n->open)));
    if (n->open && ++n->beat % 5 == 0) Levels(n);
    auto every = std::chrono::milliseconds(under || down || n->open || n->peek ? 150 : 500); if (n->look.Interval() != every) n->look.Interval(every);
#endif
}
static LRESULT CALLBACK NotchProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto n = g ? g->notch : nullptr; if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (n && n->top == h) try { if (m == WM_POWERBROADCAST || m == WM_TIMECHANGE) NotchClock(n); if (m == WM_DISPLAYCHANGE || m == WM_DPICHANGED) { NotchHome(n); NotchPlace(n, n->w, n->h); } } catch (...) {}
    return m == WM_DPICHANGED ? 0 : DefWindowProcW(h, m, w, l);
}
static void NotchSeek(Notch* n, Music* m) {   // the song bar: times left and right, drag the dot
    m->seek = Slide(L"Song position"); m->seek.StepFrequency(1); m->cPos = Line(11, kSoft); m->cLen = Line(11, kSoft); m->cPos.Width(38); m->cLen.Width(38); m->cLen.TextAlignment(TextAlignment::Right); for (auto& t : {m->cPos, m->cLen}) t.VerticalAlignment(VerticalAlignment::Center); m->seek.Margin({6, 0, 6, 0});
    n->ink = Blend({{0, kSilver}, {1, kWhite}}, true); for (auto k : {L"SliderTrackValueFill", L"SliderTrackValueFillPointerOver", L"SliderTrackValueFillPressed"}) m->seek.Resources().Insert(box_value(k), n->ink);   // in the song's colours
    m->play.Width(34); m->play.Height(34); m->play.CornerRadius({17, 17, 17, 17}); m->play.Margin({5, 0, 5, 0}); m->play.Background(SolidColorBrush(Windows::UI::Color{0xFF, 0xE4, 0xEA, 0xF4})); m->play.Foreground(SolidColorBrush(kInk));
    for (auto k : {L"ButtonBackgroundPointerOver", L"ButtonBackgroundPressed"}) m->play.Resources().Insert(box_value(k), SolidColorBrush(kWhite)); for (auto k : {L"ButtonForegroundPointerOver", L"ButtonForegroundPressed"}) m->play.Resources().Insert(box_value(k), SolidColorBrush(kInk));
    m->seek.AddHandler(UIElement::PointerPressedEvent(), box_value(Input::PointerEventHandler([m](auto&&, auto&&) { m->drag = true; })), true); auto done = box_value(Input::PointerEventHandler([m](auto&&, auto&&) { if (!m->drag) return; m->drag = false; if (Alive(m)) Seek(m, m->seek.Value()); }));
    m->seek.AddHandler(UIElement::PointerReleasedEvent(), done, true); m->seek.AddHandler(UIElement::PointerCaptureLostEvent(), done, true); m->seek.ValueChanged([m](auto&&, Primitives::RangeBaseValueChangedEventArgs const& a) { if (m->mine || !Alive(m)) return; if (m->drag) m->cPos.Text(Clock(a.NewValue())); else Seek(m, a.NewValue()); });
    Grid::SetColumn(m->seek, 1); Grid::SetColumn(m->cLen, 2); for (FrameworkElement e : {FrameworkElement(m->cPos), FrameworkElement(m->seek), FrameworkElement(m->cLen)}) n->seek.Children().Append(e);
}
static void NotchInk(Windows::UI::Color a, Windows::UI::Color b) {   // light, clear versions of the song's two colours for the song bar
    auto n = g ? g->notch : nullptr; if (!n || !n->ink) return; auto clear = [](Windows::UI::Color c) -> Windows::UI::Color { double hi = max(c.R, max(c.G, c.B)); if (!c.A || hi < 1) return kWhite; auto f = [&](uint8_t x) { return uint8_t(x / hi * 255 * .82 + 255 * .18); }; return {255, f(c.R), f(c.G), f(c.B)}; };
    auto s = n->ink.GradientStops(); s.GetAt(0).Color(clear(a)); s.GetAt(1).Color(clear(b));
}
static bool OnControl(DependencyObject o, DependencyObject const& end) { for (; o && o != end; o = VisualTreeHelper::GetParent(o)) if (o.try_as<Primitives::ButtonBase>() || o.try_as<Slider>()) return true; return false; }   // buttons do their own work
static Notch* MakeNotch() {
    HMODULE self; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&MakeNotch), &self); wchar_t p[MAX_PATH]; GetModuleFileNameW(self, p, MAX_PATH); std::wstring off(p); off.resize(off.find_last_of(L'\\') + 1); if (GetFileAttributesW((off + L"notch off.txt").c_str()) != INVALID_FILE_ATTRIBUTES) return nullptr;
    auto n = new Notch; WNDCLASSW w{}; w.lpfnWndProc = NotchProc; w.hInstance = self; w.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); w.lpszClassName = L"MochaNotch"; RegisterClassW(&w);
    DWORD ex = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_NOREDIRECTIONBITMAP;
#ifdef MOCHA_TEST
    ex &= ~WS_EX_NOREDIRECTIONBITMAP;
#endif
    n->top = CreateWindowExW(ex, w.lpszClassName, L"Mocha notch", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, self, nullptr); if (!n->top) { delete n; return nullptr; }
    try { n->src = Hosting::DesktopWindowXamlSource(); auto nat = n->src.as<IDesktopWindowXamlSourceNative>(); if (FAILED(nat->AttachToWindow(n->top)) || FAILED(nat->get_WindowHandle(&n->in))) throw 1;   /* not check_hresult: it writes the full folder name into the program */ NotchHome(n);
        auto cols = [](std::initializer_list<bool> stars) { Grid r; for (bool s : stars) { ColumnDefinition c; c.Width(s ? GridLength{1, GridUnitType::Star} : GridLength{0, GridUnitType::Auto}); r.ColumnDefinitions().Append(c); } return r; }; auto put = [](Grid const& r, FrameworkElement const& e, int c) { Grid::SetColumn(e, c); r.Children().Append(e); };
        auto text = [](double size, uint16_t weight, Windows::UI::Color c) { auto t = Line(size, c); t.FontFamily(FontFamily(L"Segoe UI Variable Text, Segoe UI")); t.FontWeight({weight}); t.VerticalAlignment(VerticalAlignment::Center); t.TextTrimming(TextTrimming::None); return t; }; auto icon = [](double size, wchar_t const* gl) { auto t = Line(size, kWhite); t.FontFamily(FontFamily(L"Segoe Fluent Icons")); t.Text(gl); t.VerticalAlignment(VerticalAlignment::Center); return t; };
        auto battery = [&] { StackPanel s; s.Orientation(Orientation::Horizontal); s.Spacing(6); s.VerticalAlignment(VerticalAlignment::Center); auto i = icon(17, L""); auto t = text(12.5, 400, kWhite); n->cell.push_back(i); n->charge.push_back(t); s.Children().Append(i); s.Children().Append(t); return s; };
        n->root = Grid(); n->pill = Pill(kNR); n->pill.Visibility(Visibility::Visible); n->pill.IsHitTestVisible(true); n->pill.HorizontalAlignment(HorizontalAlignment::Center); n->pill.VerticalAlignment(VerticalAlignment::Top); n->pill.CornerRadius({0, 0, kNR, kNR}); n->pill.BorderThickness({1, 0, 1, 1}); n->at = Tf(); n->pill.RenderTransform(n->at); auto tint = n->pill.Child().as<Border>(); tint.CornerRadius({0, 0, kNR - 1, kNR - 1});
        Grid all; for (double h : {kHead, 0., 0.}) { RowDefinition r; r.Height(h ? GridLength{h, GridUnitType::Pixel} : GridLength{0, GridUnitType::Auto}); all.RowDefinitions().Append(r); } all.VerticalAlignment(VerticalAlignment::Top); tint.Child(nullptr); Grid both; n->glow = MakeGlow(kNR - 1, true); n->glow->host.Margin({0, -30, 0, 0}); both.Children().Append(n->glow->host); both.Children().Append(all); tint.Child(both);
        // song: the slot is filled by StartMusic
        Grid head = cols({true, false}); n->slot = Grid(); put(head, n->slot, 0); n->right = Border(); StackPanel info; info.Orientation(Orientation::Horizontal); info.Spacing(12); info.Margin({4, 0, 16, 0}); Border line; line.Width(1); line.Height(26); line.VerticalAlignment(VerticalAlignment::Center); line.Background(SolidColorBrush(Windows::UI::Color{0x2A, 0xFF, 0xFF, 0xFF}));
        StackPanel when; when.VerticalAlignment(VerticalAlignment::Center); auto t1 = text(14.5, 600, kWhite), d1 = text(11, 400, kSoft); t1.HorizontalAlignment(HorizontalAlignment::Right); d1.HorizontalAlignment(HorizontalAlignment::Right); d1.Margin({0, -2, 0, 0}); when.Children().Append(t1); when.Children().Append(d1); n->time.push_back(t1); n->date.push_back(d1); info.Children().Append(line); info.Children().Append(battery()); info.Children().Append(when); n->right.Child(info); put(head, n->right, 1); all.Children().Append(head);
        // no song
        n->idle = cols({true, false, true}); n->idle.Margin({18, 0, 18, 0}); auto d2 = text(12.5, 400, kSoft), t2 = text(18, 600, kWhite); auto b2 = battery(); b2.HorizontalAlignment(HorizontalAlignment::Right); put(n->idle, d2, 0); put(n->idle, t2, 1); put(n->idle, b2, 2); n->time.push_back(t2); n->date.push_back(d2); all.Children().Append(n->idle);
        n->seek = cols({false, true, false}); n->seek.Height(kSeek); n->seek.Margin({16, 0, 16, 0}); Grid::SetRow(n->seek, 1); all.Children().Append(n->seek);
        // switches and sliders
        n->panel = cols({false, true}); n->panel.Height(kPanel); n->panel.Margin({16, 0, 16, 0}); n->panel.BorderThickness({0, 1, 0, 0}); n->panel.BorderBrush(SolidColorBrush(Windows::UI::Color{0x1C, 0xFF, 0xFF, 0xFF})); Grid::SetRow(n->panel, 2); StackPanel row; row.Orientation(Orientation::Horizontal); row.Spacing(10); row.VerticalAlignment(VerticalAlignment::Center);
        wchar_t const* gl[]{L"\uE701", L"\uE702", L"\uE708", L"\uE709"}, *nm[]{L"Wi-Fi", L"Bluetooth", L"Night light", L"Flight mode"}; for (int i = 0; i < 4; i++) { auto b = Key(gl[i]); b.Width(42); b.Height(42); b.CornerRadius({21, 21, 21, 21}); b.FontSize(16); Automation::AutomationProperties::SetName(b, nm[i]); Border c; c.CornerRadius({21, 21, 21, 21}); c.VerticalAlignment(VerticalAlignment::Center); c.Child(b); n->key[i] = b; n->disc[i] = c; b.Click([n, i](auto&&, auto&&) { if (Here(n)) Flip(n, i); }); row.Children().Append(c); Disc(n, i, 0); }
        put(n->panel, row, 0); StackPanel bars; bars.VerticalAlignment(VerticalAlignment::Center); bars.Margin({22, 0, 0, 0}); auto bar = [&](wchar_t const* g2, wchar_t const* name, TextBlock& num) { Grid r = cols({false, true, false}); r.Height(30); auto i = icon(14, g2); i.Margin({0, 0, 10, 0}); auto s = Slide(name); s.Maximum(100); num = text(11, 400, kSoft); num.Width(26); num.TextAlignment(TextAlignment::Right); num.Margin({6, 0, 0, 0}); put(r, i, 0); put(r, s, 1); put(r, num, 2); bars.Children().Append(r); return s; };
        n->sun = bar(L"\uE706", L"Brightness", n->sunN); n->vol = bar(L"\uE767", L"Volume", n->volN); n->sun.Minimum(5);
        n->sun.ValueChanged([n](auto&&, Primitives::RangeBaseValueChangedEventArgs const& a) { if (n->mine || !Here(n)) return; n->sunN.Text(to_hstring(int(a.NewValue()))); ctl::ScreenSoon(int(a.NewValue())); }); n->vol.ValueChanged([n](auto&&, Primitives::RangeBaseValueChangedEventArgs const& a) { if (n->mine || !Here(n)) return; n->volN.Text(to_hstring(int(a.NewValue()))); Volume(float(a.NewValue() / 100)); });
        put(n->panel, bars, 1); all.Children().Append(n->panel);
        n->pill.Tapped([n](auto&&, Input::TappedRoutedEventArgs const& a) { if (Here(n) && !a.Handled() && !OnControl(a.OriginalSource().try_as<DependencyObject>(), n->pill)) { auto p = a.GetPosition(n->pill); if (p.Y <= kHead) NotchOpen(n, !n->open); } });   // the head row opens and closes it
        n->root.Children().Append(n->pill);
#ifdef MOCHA_TEST
        n->root.Background(Blend({{0, {0xFF, 0x3E, 0x54, 0x84}}, {1, {0xFF, 0x9A, 0x78, 0x60}}})); wchar_t pic[MAX_PATH]{}; if (GetEnvironmentVariableW(L"MOCHA_PIC", pic, MAX_PATH)) { ImageBrush b; b.ImageSource(Imaging::BitmapImage(Windows::Foundation::Uri(pic))); b.Stretch(Stretch::Fill); n->root.Background(b); }
#endif
        n->src.Content(n->root); n->look = DispatcherTimer(); n->look.Interval(std::chrono::milliseconds(500)); n->look.Tick([n](auto&&, auto&&) { if (Here(n)) try { NotchLook(n); } catch (...) {} });
    } catch (...) { try { if (n->src) n->src.Close(); } catch (...) {} DestroyWindow(n->top); delete n; return nullptr; }
    return n;
}
static void NotchStart(Notch* n) { NotchClock(n); NotchFit(n); n->look.Start(); NotchLook(n); }
static void NotchEnd() {   // the small record is kept, so a late answer can never touch freed memory
    auto n = g->notch; if (!n) return; g->notch = nullptr; try { n->look.Stop(); if (n->grow) n->grow.Stop(); if (n->slide) n->slide.Stop(); Run(n->glow, false); if (n->glow->calm) n->glow->calm.Stop(); n->src.Content(nullptr); n->src.Close(); } catch (...) {} DestroyWindow(n->top);
}
