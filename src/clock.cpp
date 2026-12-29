// MochaClock.scr: the screen while you are away. Your wallpaper, a glass card with the clock and the playing song, and the song's light round the card and the screen.
// Windows starts it like any screen saver and it ends at the first touch of mouse or keyboard, so it uses nothing while the PC is in use.
#include <windows.h>
#include <unknwn.h>
#include <ocidl.h>
#include <xamlOM.h>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>
using namespace winrt;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Media;
#pragma warning(disable: 4505)
namespace comp = Windows::UI::Composition; namespace mc = Windows::Media::Control; namespace im = Windows::Graphics::Imaging; namespace st = Windows::Storage::Streams;
#include "glow.h"
#include "tone.h"
static constexpr wchar_t kFavourite[] = L"ytm-rs.exe";   // Aeri first, like in the dock
struct Clock { Grid screen{nullptr}, song{nullptr}; Border card{nullptr}, glass{nullptr}, art{nullptr}; Windows::UI::Xaml::Shapes::Rectangle line{nullptr}; ImageBrush wall{nullptr}, soft{nullptr}; TextBlock time{nullptr}, day{nullptr}, title{nullptr}, artist{nullptr}; Glow *round = nullptr, *edge = nullptr;
    double k = 1, W = 0, H = 0; std::vector<uint8_t> blur; int bw = 0, bh = 0; mc::GlobalSystemMediaTransportControlsSessionManager mgr{nullptr}; hstring shown; bool busy = false, test = false; std::wstring cover; };
static Clock* q = nullptr;   // heap on purpose: nothing of XAML is taken apart at exit

static Brush Solid(uint8_t a, uint8_t r, uint8_t gr, uint8_t b) { return SolidColorBrush(Windows::UI::Color{a, r, gr, b}); }
static Brush Down(Windows::UI::Color a, Windows::UI::Color b) { LinearGradientBrush l; l.StartPoint({.5f, 0}); l.EndPoint({.5f, 1}); GradientStop s, e; s.Color(a); e.Color(b); e.Offset(1); l.GradientStops().Append(s); l.GradientStops().Append(e); return l; }
static TextBlock Text(double size, uint16_t weight, Brush const& ink) { TextBlock t; t.FontFamily(FontFamily(L"Segoe UI Variable Display, Segoe UI")); t.FontSize(size * q->k); t.FontWeight({weight}); t.Foreground(ink); t.TextLineBounds(TextLineBounds::Tight); return t; }
static void Tick() {   // the time, written the way this PC writes it, without seconds
    wchar_t t[32]{}, d[80]{}; DWORD day = 0; GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_ITIME | LOCALE_RETURN_NUMBER, (wchar_t*)&day, 2);
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0, nullptr, day ? L"HH':'mm" : L"h':'mm", t, 32); GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, nullptr, L"dddd, d MMMM", d, 80, nullptr);
    if (q->time.Text() != t) q->time.Text(t); if (q->day.Text() != d) q->day.Text(d);
}
static void Frost() {   // the piece of the blurred wallpaper that lies behind the card
    if (q->blur.empty() || q->card.ActualWidth() < 20) return; auto o = q->card.TransformToVisual(q->screen).TransformPoint({0, 0}); double w = q->card.ActualWidth(), h = q->card.ActualHeight();
    double z = max(q->W / q->bw, q->H / q->bh), ox = (q->bw * z - q->W) / 2, oy = (q->bh * z - q->H) / 2; int cw = max(2, int(w / z)), ch = max(2, int(h / z)), x0 = int((o.X + ox) / z), y0 = int((o.Y + oy) / z);
    Imaging::WriteableBitmap b(cw, ch); auto p = b.PixelBuffer().data(); for (int y = 0; y < ch; y++) for (int x = 0; x < cw; x++) memcpy(p + (y * cw + x) * 4, &q->blur[(std::clamp(y0 + y, 0, q->bh - 1) * q->bw + std::clamp(x0 + x, 0, q->bw - 1)) * 4], 4);
    b.Invalidate(); ImageBrush br; br.ImageSource(b); br.Stretch(Stretch::Fill); q->glass.Background(br);
}
static void Blur(std::vector<uint8_t>& px, int w, int h, int r) {   // three passes of a plain average look like real frosted glass
    std::vector<uint8_t> t(px.size()); for (int pass = 0; pass < 3; pass++) for (int dir = 0; dir < 2; dir++) { int n = dir ? h : w, m = dir ? w : h, s = dir ? w * 4 : 4, l = dir ? 4 : w * 4;
        for (int j = 0; j < m; j++) for (int c = 0; c < 4; c++) { auto a = &px[size_t(j) * l + c]; auto b = &t[size_t(j) * l + c]; int sum = 0; for (int i = -r; i <= r; i++) sum += a[size_t(std::clamp(i, 0, n - 1)) * s];
            for (int i = 0; i < n; i++) { b[size_t(i) * s] = uint8_t(sum / (2 * r + 1)); sum += a[size_t(min(i + r + 1, n - 1)) * s] - a[size_t(max(i - r, 0)) * s]; } }
        px.swap(t); }
}
static fire_and_forget Wall() {
    wchar_t p[2][MAX_PATH]{}; SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, p[0], 0); ExpandEnvironmentStringsW(L"%APPDATA%\\Microsoft\\Windows\\Themes\\TranscodedWallpaper", p[1], MAX_PATH);
    if (q->test) if (auto own = _wgetenv(L"MOCHA_WALL")) wcsncpy_s(p[0], own, _TRUNCATE);
    for (auto path : p) if (*path) try {
        auto f = co_await st::FileRandomAccessStream::OpenAsync(path, Windows::Storage::FileAccessMode::Read); auto dec = co_await im::BitmapDecoder::CreateAsync(f); double w = dec.OrientedPixelWidth(), h = dec.OrientedPixelHeight(); if (w < 2 || h < 2) continue;
        im::BitmapTransform tf; q->bw = 480; q->bh = max(2, int(480 * h / w)); bool turned = dec.OrientedPixelWidth() != dec.PixelWidth(); tf.ScaledWidth(turned ? q->bh : q->bw); tf.ScaledHeight(turned ? q->bw : q->bh); tf.InterpolationMode(im::BitmapInterpolationMode::Fant);
        auto px = co_await dec.GetPixelDataAsync(im::BitmapPixelFormat::Bgra8, im::BitmapAlphaMode::Ignore, tf, im::ExifOrientationMode::RespectExifOrientation, im::ColorManagementMode::DoNotColorManage); auto raw = px.DetachPixelData(); std::vector<uint8_t> soft(raw.begin(), raw.end()); for (size_t i = 3; i < soft.size(); i += 4) soft[i] = 255; Blur(soft, q->bw, q->bh, 7); q->blur = std::move(soft);
        f.Seek(0); Imaging::BitmapImage bi; double scale = q->screen.XamlRoot() ? q->screen.XamlRoot().RasterizationScale() : 1; if (w > q->W * scale) { if (w / h > q->W / q->H) bi.DecodePixelHeight(int(q->H * scale)); else bi.DecodePixelWidth(int(q->W * scale)); }
        co_await bi.SetSourceAsync(f); q->wall.ImageSource(bi); Frost(); break; } catch (...) {}
    auto v = Hosting::ElementCompositionPreview::GetElementVisual(q->screen); auto a = v.Compositor().CreateScalarKeyFrameAnimation(); a.InsertKeyFrame(1, 1); a.Duration(std::chrono::milliseconds(700)); v.StartAnimation(L"Opacity", a);
}
static void Song(bool on) { auto v = on ? Visibility::Visible : Visibility::Collapsed; if (q->song.Visibility() != v) { q->song.Visibility(v); q->line.Visibility(v); } Run(q->round, on); Run(q->edge, on); }
static fire_and_forget Listen() {
    if (q->busy) co_return; q->busy = true; try {
        st::IRandomAccessStreamWithContentType pic{nullptr}; st::IRandomAccessStream str{nullptr}; hstring song, title, artist; bool plays = false;
        if (q->test) { if (!q->cover.empty()) { plays = true; song = title = L"Moonlit Hills"; artist = L"Mocha Demo"; if (song != q->shown) str = co_await st::FileRandomAccessStream::OpenAsync(q->cover, Windows::Storage::FileAccessMode::Read); } }
        else { if (!q->mgr) q->mgr = co_await mc::GlobalSystemMediaTransportControlsSessionManager::RequestAsync(); mc::GlobalSystemMediaTransportControlsSession s{nullptr};
            for (auto const& x : q->mgr.GetSessions()) { auto i = x.GetPlaybackInfo(); if (!i || i.PlaybackStatus() != mc::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing) continue; if (!_wcsicmp(x.SourceAppUserModelId().c_str(), kFavourite)) { s = x; break; } if (!s) s = x; }
            if (s) if (auto p = co_await s.TryGetMediaPropertiesAsync(); p && !p.Title().empty()) { plays = true; title = p.Title(); artist = p.Artist(); song = title + L"|" + artist; if (song != q->shown) if (auto th = p.Thumbnail()) str = pic = co_await th.OpenReadAsync(); } }
        if (plays && song != q->shown) { Windows::UI::Color a{}, b{}; q->title.Text(title); q->artist.Text(artist);
            if (str) { auto dec = co_await im::BitmapDecoder::CreateAsync(str); im::BitmapTransform tf; tf.ScaledWidth(32); tf.ScaledHeight(32); tf.InterpolationMode(im::BitmapInterpolationMode::Fant);
                auto px = co_await dec.GetPixelDataAsync(im::BitmapPixelFormat::Bgra8, im::BitmapAlphaMode::Ignore, tf, im::ExifOrientationMode::IgnoreExifOrientation, im::ColorManagementMode::DoNotColorManage); auto raw = px.DetachPixelData(); a = Tone(raw.data(), raw.size(), &b);
                str.Seek(0); Imaging::BitmapImage bi; bi.DecodePixelHeight(int(118 * q->k * 1.5)); co_await bi.SetSourceAsync(str); ImageBrush br; br.ImageSource(bi); br.Stretch(Stretch::UniformToFill); q->art.Background(br); q->shown = song; }   // without a cover: look again next time
            else q->art.Background(Solid(0xFF, 0x45, 0x47, 0x5A));
            Tint(q->round, a, b); Tint(q->edge, a, b); }
        Song(plays); } catch (...) {} q->busy = false;
}
static void Build(Grid const& all, double x, double y, double w, double h) {
    q->W = w; q->H = h; double k = q->k = min(w / 864, h / 540); auto s = q->screen = Grid(); s.HorizontalAlignment(HorizontalAlignment::Left); s.VerticalAlignment(VerticalAlignment::Top); s.Margin({x, y, 0, 0}); s.Width(w); s.Height(h);
    q->wall = ImageBrush(); q->wall.Stretch(Stretch::UniformToFill); Border back; back.Background(Down({255, 0x1A, 0x22, 0x36}, {255, 0x0B, 0x10, 0x20})); Border pic; pic.Background(q->wall); Border dim; dim.Background(Solid(0x38, 0x0B, 0x10, 0x20)); s.Children().Append(back); s.Children().Append(pic); s.Children().Append(dim);
    glow::Layer = true; glow::Fill = .66f; glow::Wide = float(270 * k); glow::Speed = 170; q->edge = MakeGlow(1); s.Children().Append(q->edge->host);
    Grid in; in.Padding({38 * k, 0, 38 * k, 0}); for (int i = 0; i < 3; i++) { ColumnDefinition c; c.Width(GridLengthHelper::Auto()); in.ColumnDefinitions().Append(c); }
    auto white = Solid(0xFF, 0xF0, 0xF3, 0xF8), quiet = Solid(0xFF, 0xA9, 0xB8, 0xCC); q->time = Text(112, 300, white); q->time.CharacterSpacing(-27); q->day = Text(19, 400, Solid(0xFF, 0xDF, 0xE7, 0xF3)); q->day.Margin({3 * k, 22 * k, 0, 0});
    StackPanel left; left.VerticalAlignment(VerticalAlignment::Center); left.Children().Append(q->time); left.Children().Append(q->day); in.Children().Append(left);
    auto ln = q->line = Windows::UI::Xaml::Shapes::Rectangle(); ln.Width(1); ln.Height(150 * k); ln.Fill(Solid(0x28, 255, 255, 255)); ln.Margin({34 * k, 0, 34 * k, 0}); ln.Visibility(Visibility::Collapsed); Grid::SetColumn(ln, 1); in.Children().Append(ln);
    q->art = Border(); q->art.Width(118 * k); q->art.Height(118 * k); q->art.CornerRadius({18 * k, 18 * k, 18 * k, 18 * k}); q->art.HorizontalAlignment(HorizontalAlignment::Left); q->title = Text(14.5, 600, white); q->artist = Text(12.5, 400, quiet);
    for (auto t : {q->title, q->artist}) { t.MaxWidth(150 * k); t.TextTrimming(TextTrimming::CharacterEllipsis); t.TextLineBounds(TextLineBounds::Full); t.HorizontalAlignment(HorizontalAlignment::Left); } q->title.Margin({0, 9 * k, 0, 0});
    StackPanel right; right.VerticalAlignment(VerticalAlignment::Center); right.Children().Append(q->art); right.Children().Append(q->title); right.Children().Append(q->artist); q->song = Grid(); q->song.Children().Append(right); q->song.Visibility(Visibility::Collapsed); Grid::SetColumn(q->song, 2); in.Children().Append(q->song);
    double r = 30 * k; q->glass = Border(); q->glass.CornerRadius({r, r, r, r}); Border tint; tint.CornerRadius({r, r, r, r}); tint.Background(Down({0x9E, 0x3E, 0x40, 0x4A}, {0xA8, 0x28, 0x2A, 0x34})); tint.BorderBrush(Solid(0x2B, 255, 255, 255)); tint.BorderThickness({1, 1, 1, 1});
    glow::Fill = .38f; glow::Wide = float(120 * k); glow::Speed = 100; q->round = MakeGlow(r); Grid parts; for (UIElement e : std::initializer_list<UIElement>{q->glass, tint, q->round->host, in}) parts.Children().Append(e);
    q->card = Border(); q->card.Child(parts); q->card.Height(228 * k); q->card.HorizontalAlignment(HorizontalAlignment::Center); q->card.VerticalAlignment(VerticalAlignment::Center); q->card.SizeChanged([](auto&&, auto&&) { q->card.Dispatcher().RunAsync(Windows::UI::Core::CoreDispatcherPriority::Low, [] { try { Frost(); } catch (...) {} }); });
    s.Children().Append(q->card); Hosting::ElementCompositionPreview::GetElementVisual(s).Opacity(0); all.Children().Append(s); Tick();
}
static DWORD Touched() { LASTINPUTINFO l{sizeof(l)}; GetLastInputInfo(&l); return l.dwTime; }
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR args, int) {   // /s: run. /p and /c come from Windows' settings window: there is nothing to set. /t cover: my own test, beside the screen and without taking the keyboard
    wchar_t c = 0; for (auto p = args; *p; p++) if (*p == L'/' || *p == L'-') { c = towlower(p[1]); break; } if (c == L'p') return 0; if (c != L's' && c != L't') { MessageBoxW(nullptr, L"This clock has no settings. Windows shows it when you are away.", L"MochaDock clock", MB_OK); return 0; }
    HANDLE one = CreateMutexW(nullptr, TRUE, c == L't' ? L"Local\\MochaClockTest" : L"Local\\MochaClock"); if (!one || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    try {
        q = new Clock; q->test = c == L't'; if (q->test) if (auto p = wcschr(args, L't'); p && p[1] && p[2]) q->cover = p + 2;
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); init_apartment(apartment_type::single_threaded); DWORD first = Touched();
        int X = GetSystemMetrics(SM_XVIRTUALSCREEN), Y = GetSystemMetrics(SM_YVIRTUALSCREEN), W = GetSystemMetrics(SM_CXVIRTUALSCREEN), H = GetSystemMetrics(SM_CYVIRTUALSCREEN), PW = GetSystemMetrics(SM_CXSCREEN), PH = GetSystemMetrics(SM_CYSCREEN), at = q->test ? X + W + 200 : X;
        WNDCLASSW w{}; w.lpfnWndProc = DefWindowProcW; w.hInstance = h; w.lpszClassName = L"MochaClock"; RegisterClassW(&w);
        HWND top = CreateWindowExW((q->test ? WS_EX_NOACTIVATE : WS_EX_TOPMOST) | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP, w.lpszClassName, L"Clock", WS_POPUP, at, Y, W, H, nullptr, nullptr, h, nullptr);
        auto mgr = Hosting::WindowsXamlManager::InitializeForCurrentThread(); Hosting::DesktopWindowXamlSource src; auto n = src.as<IDesktopWindowXamlSourceNative>(); check_hresult(n->AttachToWindow(top)); HWND in; n->get_WindowHandle(&in); SetWindowPos(in, nullptr, 0, 0, W, H, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        double z = GetDpiForWindow(top) / 96.; Grid all; if (W > PW || H > PH) all.Background(Solid(255, 0, 0, 0)); Build(all, -X / z, -Y / z, PW / z, PH / z); src.Content(all);
        ShowWindow(top, q->test ? SW_SHOWNOACTIVATE : SW_SHOW); if (!q->test) { SetForegroundWindow(top); ShowCursor(FALSE); try { Windows::UI::Core::CoreWindow::GetForCurrentThread().PointerCursor(nullptr); } catch (...) {} }
        Wall(); Listen(); static HANDLE stop = q->test ? CreateEventW(nullptr, FALSE, FALSE, L"Local\\MochaClockTestStop") : nullptr;
        DispatcherTimer t; t.Interval(std::chrono::milliseconds(100)); t.Tick([first](auto&&, auto&&) { static int n = 0, end = 0; n++; if (end) { if (++end > 3) ExitProcess(0); return; }
            if (q->test ? n > 400 || WaitForSingleObject(stop, 0) == WAIT_OBJECT_0 : Touched() != first) { end = 1; auto v = Hosting::ElementCompositionPreview::GetElementVisual(q->screen); auto a = v.Compositor().CreateScalarKeyFrameAnimation(); a.InsertKeyFrame(1, 0); a.Duration(std::chrono::milliseconds(200)); v.StartAnimation(L"Opacity", a); return; }
            if (n % 10 == 0) Tick(); if (n % 20 == 0) Listen(); }); t.Start();
        MSG m; while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); }
    } catch (hresult_error const& e) { return e.code(); } catch (...) { return 3; } return 0;
}
