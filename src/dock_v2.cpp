// MochaDock: draws a centre dock pill and a tray pill behind the Windows 11 taskbar items.
// The full-width bar is hidden, buttons are scaled up, the taskbar window is made taller,
// and a music pill appears on the left while something plays. No Explorer code is patched.
// Attach method (XAML diagnostics) learned from TranslucentTB's ExplorerTAP and
// Windhawk's Windows 11 Taskbar Styler; this code is a separate, smaller implementation.
#include <winsock2.h>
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
#include <winrt/Windows.UI.Input.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>
#include <winrt/Windows.UI.Xaml.Automation.h>
#include <winrt/Windows.UI.Xaml.Automation.Peers.h>
#include <winrt/Windows.UI.Xaml.Automation.Provider.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.UI.Xaml.Media.Animation.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <shobjidl_core.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <shlobj_core.h>
#include <commctrl.h>
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <cmath>
#include <windows.graphics.effects.interop.h>
#include <winrt/Windows.Graphics.Effects.h>
#include "common.h"
using namespace winrt;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Media;
using namespace Windows::UI::Xaml::Controls;

// ---- look ----
static constexpr Windows::UI::Color kEdge{0xFF, 0x45, 0x47, 0x5A};   // Mocha surface1
static constexpr double kPad = 9, kRadius = 16, kScreenGap = 8;
static constexpr double kOut = 1;           // all three parts: this much taller than Windows' bar, above and below
static constexpr double kDrop = 5.5, kDotDrop = 3.5;   // icons and dots down, into the middle of the glass
static constexpr double kScale = 1.25;      // buttons, incl. highlight and running mark
static constexpr double kPitch = 1.045;     // distance between buttons
static constexpr double kGrow = 1.45, kReach = 120;   // icon under the pointer, and how far the effect reaches
static constexpr double kDot = 4;           // running dot
static constexpr double kIcon = 34;        // app icon size on screen
static constexpr double kStartIcon = 29;
static constexpr double kLift = 2;         // icon up, away from the running mark
static constexpr double kBar = 48;         // Windows' own bar height
static constexpr double kFloat = 8;        // gap under the bar
static constexpr double kTall = 74;        // height of the taskbar window

struct Glow; struct Lamp;
struct Item { FrameworkElement el{nullptr}, icon{nullptr}; CompositeTransform t{nullptr}, it{nullptr}; Transform oldT{nullptr}, oldI{nullptr};
    Windows::Foundation::Point oldIO{}; ImageSource orig{nullptr};
    FrameworkElement back{nullptr}, multi{nullptr}; Shapes::Rectangle mark{nullptr}; Windows::UI::Composition::Visual mv{nullptr}; RectangleGeometry clip{nullptr}, oldClip{nullptr}; double oldRX = 0, oldRY = 0;
    std::vector<std::pair<VisualStateGroup, event_token>> states; Lamp* wait = nullptr; Border dot{nullptr}; CompositeTransform dotAt{nullptr}; std::vector<std::pair<UIElement, Windows::UI::Composition::Visual>> red; };   // wait, dot: the light and the mark of an app that wants to be looked at
struct Dock {
    FrameworkElement frame{nullptr}, repeater{nullptr};
    Panel host{nullptr};
    Border apps{nullptr}, tray{nullptr}; Glow *glow = nullptr, *tGlow = nullptr; Lamp* lamp = nullptr; Grid under{nullptr}; std::wstring player; double lampAt = -1;   // the light around the dock, and under the playing app
    std::vector<std::pair<UIElement, double>> hidden;   // element, original opacity
    event_token layout{};
    FrameworkElement scroller{nullptr}, border{nullptr};
    std::vector<Item> items;
    FrameworkElement times{nullptr}, lang{nullptr}, bell{nullptr}; StackPanel mine{nullptr}; TextBlock hour{nullptr}, date{nullptr}; event_token tHour{}; TextBlock theirs{nullptr}; int tries = 0;   // the right corner: our clock in the place of Windows' own
    FrameworkElement corner{nullptr}; double cornerAt = 1e9; bool cornerOn = false;   // with the notch: the bottom right corner is only there under the pointer
    double amt = 0, goal = 0, mx = 0, aim = 0, left = 0, right = 0; bool ticking = false; int64_t last = 0; event_token tick{};   // growing under the pointer
    Windows::Foundation::IInspectable moved{nullptr}, gone{nullptr};
    VerticalAlignment oldVA{}; Thickness oldM{}; double oldS = 48, oldB = 48;
};
struct Music; struct Notch;
static HANDLE g_read;   // set when the first look at the taskbar is over
struct State { Music* music = nullptr; Notch* notch = nullptr; std::vector<FrameworkElement> found; std::vector<Dock*> docks; HANDLE stop = nullptr, wait = nullptr;
    HWND tray = nullptr, bridge = nullptr; std::map<std::wstring, Imaging::WriteableBitmap> icons; std::set<std::wstring> asked;
    LinearGradientBrush wash{nullptr}; Animation::Storyboard fade{nullptr}; Windows::UI::Color a{}, b{}; };   // the song's gradient, one brush for all parts
static State* g = nullptr;   // heap on purpose: no XAML objects are destroyed at process exit

static FrameworkElement Find(DependencyObject const& root, wchar_t const* name) {
    int n = VisualTreeHelper::GetChildrenCount(root);
    for (int i = 0; i < n; i++) {
        auto c = VisualTreeHelper::GetChild(root, i);
        if (auto e = c.try_as<FrameworkElement>(); e && e.Name() == name) return e;
        if (auto r = Find(c, name)) return r;
    }
    return nullptr;
}
#include "glass_look.h"
static void Wash(Windows::UI::Color a, Windows::UI::Color b) {   // fade all parts to new colours; nothing runs afterwards
    if (!g || !g->wash || (a == g->a && b == g->b)) return; g->a = a; g->b = b; auto stops = g->wash.GradientStops(); Windows::UI::Color now[2]{stops.GetAt(0).Color(), stops.GetAt(1).Color()}, to[2]{a, b};
    if (g->fade) g->fade.Stop(); Animation::Storyboard s;
    for (int i = 0; i < 2; i++) { auto from = now[i], end = to[i]; if (!from.A) from = {0, end.R, end.G, end.B}; if (!end.A) to[i] = end = {0, from.R, from.G, from.B};   // not through black
        Animation::ColorAnimation c; c.From(from); c.To(end); c.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds(900))); c.EnableDependentAnimation(true); c.FillBehavior(Animation::FillBehavior::Stop);
        Animation::Storyboard::SetTarget(c, stops.GetAt(i)); Animation::Storyboard::SetTargetProperty(c, L"Color"); s.Children().Append(c); stops.GetAt(i).Color(to[i]); }
    g->fade = s; s.Begin();
}
#include "glow.h"
static void GlowCheck(); static bool PlaysIn(FrameworkElement const& e, std::wstring const& player); static void PutLamp(Dock* d, double at);
static Border Pill(double r, bool bar = true) {
    if (bar && !g->wash) g->wash = Blend({{0, {0, 0, 0, 0}}, {1, {0, 0, 0, 0}}}, true);
    Border b; b.Background(make<Glass>(Hosting::ElementCompositionPreview::GetElementVisual(b).Compositor(), bar).as<Brush>()); b.BorderBrush(bar ? BarRim().as<Brush>() : Rim().as<Brush>());
    Border tint; tint.Background(bar ? g->wash : Shine()); tint.CornerRadius({r - 1, r - 1, r - 1, r - 1}); b.Child(tint);
    b.BorderThickness({1, 1, 1, 1}); b.CornerRadius({r, r, r, r});
    b.HorizontalAlignment(HorizontalAlignment::Left); b.VerticalAlignment(VerticalAlignment::Stretch);
    b.IsHitTestVisible(false); b.Visibility(Visibility::Collapsed); return b;
}
static void Place(Border const& b, double l, double r) {
    if (r - l < 1) { if (b.Visibility() != Visibility::Collapsed) b.Visibility(Visibility::Collapsed); return; }
    if (std::abs(b.Margin().Left - l) > 0.5) b.Margin({l, -kOut, 0, -kOut});
    if (std::isnan(b.Width()) || std::abs(b.Width() - (r - l)) > 0.5) b.Width(r - l);
    if (b.Visibility() != Visibility::Visible) b.Visibility(Visibility::Visible);
}

// ---- taller taskbar window (plain window subclass, runs on the taskbar's own thread) ----
static int Px(HWND h, double v) { return (int)std::lround(v * GetDpiForWindow(h) / 96.0); }
// Explorer believes the bar is kBar high. Sliding in: each of its steps moves ours most of the way up.
// Sliding out: it starts from the real position, so nothing is changed. A one-shot timer checks the resting place.
static ULONGLONG g_inUntil = 0; static bool g_force = false, g_busy = false;
static constexpr UINT_PTR kSettle = 0x4D45;
static int Bottom(HWND h) { MONITORINFO mi{sizeof(mi)}; GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY), &mi); return mi.rcMonitor.bottom; }
static void Settle(HWND h) {
    RECT r; GetWindowRect(h, &r); int tall = Px(h, kTall), v = Bottom(h) - r.top; bool in = g_inUntil && v > 6; g_inUntil = 0;
    if (v == Px(h, kBar) || (in && v != tall) || r.bottom - r.top != tall) { g_force = true; SetWindowPos(h, nullptr, r.left, v > 6 ? Bottom(h) - tall : r.top, r.right - r.left, tall, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED); g_force = false; }
}
static void CALLBACK SettleTick(HWND h, UINT, UINT_PTR id, DWORD) { KillTimer(h, id); if (g) { Settle(h); GlowCheck(); } }
static LRESULT CALLBACK TraySub(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (m == WM_WINDOWPOSCHANGED) {
        LRESULT q = DefSubclassProc(h, m, w, l); if (g_busy) return q; RECT c, r;
        if (GetWindowRgnBox(h, &c) > 1) {   // Explorer clips the shown bar to its old height; widen that clip
            GetWindowRect(h, &r); int H = r.bottom - r.top, bar = Px(h, kBar), keep = c.bottom >= bar ? H : MulDiv(H, c.bottom, bar);
            if (c.top == 0 && c.bottom < H && keep > c.bottom) { g_busy = true; SetWindowRgn(h, CreateRectRgn(c.left, 0, c.right, keep), TRUE); g_busy = false; }
        }
        SetTimer(h, kSettle, 120, SettleTick);
        return q;
    }
    if (m != WM_WINDOWPOSCHANGING) return DefSubclassProc(h, m, w, l);
    auto p = reinterpret_cast<WINDOWPOS*>(l); int wantX = p->x, wantY = p->y;
    LRESULT res = DefSubclassProc(h, m, w, l);   // Explorer first puts its own size and place in
    int tall = Px(h, kTall), bar = Px(h, kBar), B = Bottom(h); RECT now; GetWindowRect(h, &now);
    if (g_force) { p->x = wantX; p->y = wantY; p->cx = now.right - now.left; p->cy = tall; p->flags &= ~(SWP_NOSIZE | SWP_NOMOVE); return res; }
    if (!(p->flags & SWP_NOMOVE)) {
        int raw = p->y, T = B - tall, shown = B - bar; ULONGLONG t = GetTickCount64();
        if (now.top >= B - 6 && raw < now.top) g_inUntil = t + 450;            // starts to come in
        if (raw == shown && (t < g_inUntil || now.top == T)) p->y = T;          // Explorer's "fully shown"
        else if (t < g_inUntil && raw < B - 6) { int d = now.top - T; p->y = d < 5 ? T : now.top - (d * 55 + 50) / 100; }
    }
    if (!(p->flags & SWP_NOSIZE)) p->cy = tall;
    return res;
}static LRESULT CALLBACK BridgeSub(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (m == WM_WINDOWPOSCHANGING) { auto p = reinterpret_cast<WINDOWPOS*>(l); if (!(p->flags & SWP_NOSIZE)) p->cy = Px(h, kTall); }
    return DefSubclassProc(h, m, w, l);
}
static void Resize(HWND h) { RECT r; if (!h) return; GetWindowRect(h, &r); POINT o{r.left, r.top};
    if (h == g->bridge) { ScreenToClient(g->tray, &o); SetWindowPos(h, nullptr, 0, 0, r.right - r.left, r.bottom - r.top + 1, SWP_NOZORDER | SWP_NOACTIVATE); }
    else SetWindowPos(h, nullptr, o.x, o.y, r.right - r.left, r.bottom - r.top + 1, SWP_NOZORDER | SWP_NOACTIVATE); }

// ---- sharp icons from the system's app list, loaded off the UI thread ----
static void Kick(Dock* d);
struct Req { std::wstring id; int px; Windows::UI::Core::CoreDispatcher disp{nullptr}; };
static DWORD WINAPI LoadIconWork(void* p) {
    std::unique_ptr<Req> q(static_cast<Req*>(p)); try { init_apartment(); } catch (...) {}
    std::vector<uint8_t> bits; int px = q->px;
    try {
        com_ptr<IShellItemImageFactory> f;
        if (SUCCEEDED(SHCreateItemFromParsingName((L"shell:AppsFolder\\" + q->id).c_str(), nullptr, IID_PPV_ARGS(f.put())))) {
            HBITMAP b = nullptr; if (SUCCEEDED(f->GetImage({px, px}, SIIGBF_ICONONLY, &b)) && b) {
                BITMAP bm{}; GetObjectW(b, sizeof(bm), &bm);
                if (bm.bmWidth == px && std::abs(bm.bmHeight) == px && bm.bmBitsPixel == 32) {
                    BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), px, -px, 1, 32, BI_RGB}; bits.resize((size_t)px * px * 4);
                    HDC dc = GetDC(nullptr); if (!GetDIBits(dc, b, 0, px, bits.data(), &bi, DIB_RGB_COLORS)) bits.clear(); ReleaseDC(nullptr, dc);
                }
                DeleteObject(b);
            }
        }
    } catch (...) {}
    // soft edges must be stored multiplied by their opacity, or they are drawn too bright and look jagged
    bool raw = false; for (size_t k = 0; k + 3 < bits.size() && !raw; k += 4) raw = max(bits[k], max(bits[k + 1], bits[k + 2])) > bits[k + 3];
    if (raw) for (size_t k = 0; k + 3 < bits.size(); k += 4) for (int c = 0; c < 3; c++) bits[k + c] = uint8_t((bits[k + c] * bits[k + 3] + 127) / 255);
    if (!bits.empty()) try { q->disp.RunAsync(Windows::UI::Core::CoreDispatcherPriority::Low, [id = q->id, px, bits = std::move(bits)] {
        if (!g) return; try { Imaging::WriteableBitmap w(px, px); memcpy(w.PixelBuffer().data(), bits.data(), bits.size()); w.Invalidate();
            g->icons.insert_or_assign(id, w); for (auto d : g->docks) Kick(d); } catch (...) {} }); } catch (...) {}
    return 0;
}
static CompositeTransform Tf() { return CompositeTransform(); }
static void Set(CompositeTransform const& t, double sx, double sy, double x, double y) {
    if (std::abs(t.ScaleX() - sx) > .001) t.ScaleX(sx); if (std::abs(t.ScaleY() - sy) > .001) t.ScaleY(sy);
    if (std::abs(t.TranslateX() - x) > .1) t.TranslateX(x); if (std::abs(t.TranslateY() - y) > .1) t.TranslateY(y);
}
static Item& Track(Dock* d, FrameworkElement const& e) {
    for (auto& i : d->items) if (i.el == e) return i;
    Item i; i.el = e; i.oldT = e.RenderTransform(); i.t = Tf(); e.RenderTransform(i.t);
    if (auto ic = Find(e, L"Icon")) { i.icon = ic; i.oldI = ic.RenderTransform(); i.oldIO = ic.RenderTransformOrigin(); i.it = Tf(); ic.RenderTransformOrigin({.5f, .5f}); ic.RenderTransform(i.it); }
    i.back = Find(e, L"BackgroundElement"); i.multi = Find(e, L"MultiWindowElement");
    d->items.push_back(i); return d->items.back();
}
static void Dot(Item& i, double S, double ty) {   // turn Windows' running bar into a round dot; same size and height while its button grows
    if (!i.mark) { auto m = Find(i.el, L"RunningIndicator"); auto r = m ? m.try_as<Shapes::Rectangle>() : nullptr; if (!r) return;
        i.mark = r; i.oldRX = r.RadiusX(); i.oldRY = r.RadiusY(); i.mv = Hosting::ElementCompositionPreview::GetElementVisual(r); Hosting::ElementCompositionPreview::SetIsTranslationEnabled(r, true); }
    float w = (float)i.mark.ActualWidth(), h = (float)i.mark.ActualHeight(); if (w < 1 || h < 1) return;
    if (std::abs(i.mark.RadiusX() - w / 2) > .01) i.mark.RadiusX(w / 2); if (std::abs(i.mark.RadiusY() - h / 2) > .01) i.mark.RadiusY(h / 2);
    float d = float(kDot / S); double y = i.mark.ActualOffset().y + h / 2, rest = kBar - kBar * kScale + y * kScale + kDotDrop;
    i.mv.CenterPoint({w / 2, h / 2, 0}); i.mv.Scale({d / w, d / h, 1}); i.mv.Properties().InsertVector3(L"Translation", {0, float((rest - ty) / S - y), 0});
}
static void Sharp(Item& i) {
    auto im = i.icon.try_as<Image>(); if (!im) return;
    std::wstring id(Automation::AutomationProperties::GetAutomationId(i.el)); if (id.rfind(L"Appid: ", 0) != 0) return; id = id.substr(7); if (id.empty()) return;
    if (auto it = g->icons.find(id); it != g->icons.end()) {
        auto cur = im.Source(); if (cur != it->second) { bool ours = false; for (auto& k : g->icons) if (cur == k.second) ours = true; if (!ours) i.orig = cur; im.Source(it->second); }
    } else {
        if (g->asked.insert(id).second) { auto q = new Req{id, Px(g->tray, kIcon * kGrow), i.el.Dispatcher()}; HANDLE t = CreateThread(nullptr, 0, LoadIconWork, q, 0, nullptr); if (t) CloseHandle(t); else delete q; }
        // a reused button may still show another app's picture
        auto cur = im.Source(); for (auto& k : g->icons) if (cur == k.second && i.orig) { im.Source(i.orig); break; }
    }
}
static void Clear(double dockLeft);
// ---- an app wants to be looked at (a new message; Claude Code, Codex or agy ringing Terminal's bell): soft light under its icon and a small mark on it, until its window is opened ----
static constexpr Windows::UI::Color kWaitA{0xFF, 0xCF, 0xE0, 0xFB}, kWaitB{0xFF, 0xA9, 0xC4, 0xEE}; static constexpr double kMark = 8;
static bool Wants(Dock* d, Item& i) {   // Windows itself tells it through the button's look; nobody has to keep asking
    if (i.states.empty() && VisualTreeHelper::GetChildrenCount(i.el)) if (auto p = VisualTreeHelper::GetChild(i.el, 0).try_as<FrameworkElement>()) if (auto all = VisualStateManager::GetVisualStateGroups(p)) for (auto const& s : all)
        i.states.push_back({s, s.CurrentStateChanged([d](auto&&, VisualStateChangedEventArgs const& a) { auto odd = [](VisualState const& x) { return x && wcsstr(x.Name().c_str(), L"RequestingAttention"); }; if (g && (odd(a.OldState()) || odd(a.NewState()))) Kick(d); })});
    for (auto& s : i.states) if (auto c = s.first.CurrentState(); c && wcsstr(c.Name().c_str(), L"RequestingAttention")) return true; return false;
}
static void Mark(Dock* d, Item& i, double at, double size, double top) {   // at: middle of the icon in the bar
    bool on = Wants(d, i); if (!on && !i.wait) return;
    if (on) { auto hide = [&](UIElement const& u) { for (auto& x : i.red) if (x.first == u) return; auto v = Hosting::ElementCompositionPreview::GetElementVisual(u); v.Scale({0, 0, 1}); i.red.push_back({u, v}); };   // Windows' own red square, made zero size: its opacity is blinked by Windows in the compositor, and changing Clip there makes Explorer crash. Looked for each time, a second window adds another layer
        if (auto p = VisualTreeHelper::GetChild(i.el, 0).try_as<Panel>()) for (auto const& c : p.Children()) if (c.try_as<Border>()) hide(c); if (i.mv) i.mv.Scale({0, 0, 1}); }
    else if (!i.red.empty()) { for (auto& x : i.red) x.second.Scale({1, 1, 1}); i.red.clear(); }
    if (!i.wait) { i.wait = MakeLamp(); d->under.Children().Append(i.wait->host); i.dot = Border(); i.dot.Width(kMark); i.dot.Height(kMark); i.dot.CornerRadius({kMark / 2, kMark / 2, kMark / 2, kMark / 2}); i.dot.Background(SolidColorBrush(kWaitA)); i.dot.BorderBrush(SolidColorBrush(Windows::UI::Color{0x59, 0x10, 0x16, 0x24})); i.dot.BorderThickness({1, 1, 1, 1});
        i.dot.IsHitTestVisible(false); i.dot.HorizontalAlignment(HorizontalAlignment::Left); i.dot.VerticalAlignment(VerticalAlignment::Top); i.dotAt = Tf(); i.dot.RenderTransform(i.dotAt); Grid::SetColumnSpan(i.dot, 100); Grid::SetRowSpan(i.dot, 100); if (auto r = Find(d->frame, L"RootGrid").try_as<Panel>()) r.Children().Append(i.dot); }
    auto v = on ? Visibility::Visible : Visibility::Collapsed; if (i.dot.Visibility() != v) i.dot.Visibility(v);
    if (on) { i.wait->v.Offset({float(at - d->left) - kLampW / 2, float(d->under.ActualHeight()) - kLampH, 0}); Set(i.dotAt, 1, 1, at + size / 2 - kMark * .62, top - kMark * .3); } Light(i.wait, on, kWaitA, kWaitB);
}
// ---- the right corner: time without seconds, short date under it; language and bell are left out. Windows' own texts stay alive unseen and tell us when to write anew ----
static void Hour(Dock* d) {
    wchar_t t[40]{}, y[40]{}; GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, nullptr, nullptr, t, 40); GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, nullptr, L"ddd, d MMM", y, 40, nullptr); if (d->hour.Text() != t) d->hour.Text(t); if (d->date.Text() != y) d->date.Text(y);
}
static FrameworkElement Up(DependencyObject q, wchar_t const* name) { for (; q; q = VisualTreeHelper::GetParent(q)) if (auto e = q.try_as<FrameworkElement>(); e && e.Name() == name) return e; return nullptr; }
static void Corner(Dock* d) {
    if (!d->mine && d->tries < 40) { d->tries++; auto theirs = Find(d->frame, L"TimeInnerTextBlock").try_as<TextBlock>(); auto box = Up(theirs, L"DateTimeStackPanel"); auto grid = box ? VisualTreeHelper::GetParent(box).try_as<Panel>() : nullptr; if (!grid) return;
        auto line = [](double size, uint16_t w, Windows::UI::Color c) { TextBlock t; t.FontFamily(FontFamily(L"Segoe UI Variable Text, Segoe UI")); t.FontSize(size); t.FontWeight({w}); t.Foreground(SolidColorBrush(c)); t.HorizontalAlignment(HorizontalAlignment::Right); return t; };
        d->hour = line(14.5, 600, {0xFF, 0xF4, 0xF6, 0xFA}); d->date = line(11, 400, {0xFF, 0xB9, 0xC6, 0xD8}); d->date.Margin({0, -2, 0, 0}); d->mine = StackPanel(); d->mine.VerticalAlignment(VerticalAlignment::Center); d->mine.Margin({4, 0, 5, 1}); d->mine.Children().Append(d->hour); d->mine.Children().Append(d->date);
        d->times = box; d->theirs = theirs; Hour(d); grid.Children().Append(d->mine); box.Visibility(Visibility::Collapsed); d->tHour.value = theirs.RegisterPropertyChangedCallback(TextBlock::TextProperty(), [d](auto&&, auto&&) { try { if (g && d->mine) Hour(d); } catch (...) {} });
        if (auto l = Find(d->frame, L"LanguageInnerTextBlock")) d->lang = Up(l, L"SystemTrayIcon");
        if (auto c = Up(box, L"NotificationCenterButton")) { std::vector<DependencyObject> todo{c}; auto own = Up(box, L"SystemTrayIcon"); while (!todo.empty()) { auto x = todo.back(); todo.pop_back(); if (auto e = x.try_as<FrameworkElement>(); e && e.Name() == L"SystemTrayIcon") { if (e != own) d->bell = e; continue; } for (int k = VisualTreeHelper::GetChildrenCount(x); k--;) todo.push_back(VisualTreeHelper::GetChild(x, k)); } } }
    for (auto& e : {d->lang, d->bell, d->times}) if (e && e.Visibility() != Visibility::Collapsed && d->tries < 400) { d->tries++; e.Visibility(Visibility::Collapsed); }   // Windows may show them again; never fight it without end
}
static void CornerBack(Dock* d) {
    d->tries = 1000; try { if (d->theirs) d->theirs.UnregisterPropertyChangedCallback(TextBlock::TextProperty(), d->tHour.value); } catch (...) {}
    try { if (d->mine) if (auto p = VisualTreeHelper::GetParent(d->mine).try_as<Panel>()) { uint32_t i; if (p.Children().IndexOf(d->mine, i)) p.Children().RemoveAt(i); } } catch (...) {} d->mine = nullptr;
    for (auto& e : {d->times, d->lang, d->bell}) try { if (e) e.Visibility(Visibility::Visible); } catch (...) {}
}
static void Update(Dock* d) {
    if (d->scroller.Height() != kTall) d->scroller.Height(kTall);
    if (d->border.Height() != kTall) d->border.Height(kTall);
    double l = 1e9, r = -1, tl = 0, tr = 0, full = d->repeater.ActualWidth(); std::vector<FrameworkElement> apps;
    int n = VisualTreeHelper::GetChildrenCount(d->repeater);
    for (int i = 0; i < n; i++) {
        auto e = VisualTreeHelper::GetChild(d->repeater, i).try_as<FrameworkElement>();
        if (!e || e.Visibility() != Visibility::Visible) continue;
        double x = e.ActualOffset().x, w = e.ActualWidth();
        if (x < 0 || w < 1 || x >= full) continue;
        if (get_class_name(e) == L"Taskbar.TaskbarExtensionElement"
#ifdef MOCHA_TEST
            || e.Name() == L"TestTray"
#endif
            ) { tl = x; tr = x + w; d->corner = e; }
        else { l = min(l, x); r = max(r, x + w); apps.push_back(e); }
    }
    std::sort(apps.begin(), apps.end(), [](auto& a, auto& b) { return a.ActualOffset().x < b.ActualOffset().x; });
    double lampAt = -1, c = (l + r) / 2, nl = 1e9, nr = -1, before = 0, anchor = 0; std::vector<double> mid(apps.size()), m(apps.size());
    for (size_t k = 0; k < apps.size(); k++) {   // size of each icon; the spot under the pointer stays where it is
        double w = apps[k].ActualWidth(), step = w * kPitch; mid[k] = c + (apps[k].ActualOffset().x + w / 2 - c) * kPitch;
        double far_ = std::abs(mid[k] - d->mx); m[k] = 1 + (far_ < kReach ? (kGrow - 1) * d->amt * (std::cos(far_ / kReach * 3.14159265) + 1) / 2 : 0);
        anchor += kIcon * (m[k] - 1) * std::clamp((d->mx - mid[k] + step / 2) / step, 0., 1.);
    }
    struct Spot { size_t i; double at, size, top; }; std::vector<Spot> where;
    for (size_t k = 0; k < apps.size(); k++) {
        // The whole button grows, not only its picture: Windows trims whatever leaves the button's box.
        auto& e = apps[k]; auto& i = Track(d, e); double x = e.ActualOffset().x, w = e.ActualWidth(), extra = kIcon * (m[k] - 1), S = kScale * m[k];
        double at = mid[k] + before + extra / 2 - anchor; before += extra;
        double size = i.icon && i.icon.try_as<Image>() ? kIcon : kStartIcon, foot = kBar / 2 - kLift + size / 2 / kScale;   // the picture's bottom edge stays put
        double ty = kBar - kBar * kScale + foot * kScale - foot * S + kDrop;
        if (e.RenderTransform() != i.t) e.RenderTransform(i.t);
        Set(i.t, S, S, at - w * S / 2 - x, ty);
        double half = (kIcon * m[k] + w * kPitch - kIcon) / 2 / S;   // clicks: only its own share of the dock
        if (!i.clip) { i.oldClip = e.Clip(); i.clip = RectangleGeometry(); }
        if (std::abs(i.clip.Rect().Width - 2 * half) > .05) i.clip.Rect({float(w / 2 - half), -20, float(2 * half), 100}); if (e.Clip() != i.clip) e.Clip(i.clip);
        if (i.icon) { double z = size / 24 / kScale; if (i.icon.RenderTransform() != i.it) i.icon.RenderTransform(i.it); Set(i.it, z, z, 0, -kLift); Sharp(i); }
        if (i.back && i.back.Opacity() != 0) i.back.Opacity(0); if (i.multi && i.multi.Opacity() != 0) i.multi.Opacity(0);
        if (!i.multi) i.multi = Find(e, L"MultiWindowElement"); Dot(i, S, ty);
        if (!d->player.empty() && lampAt < 0 && PlaysIn(e, d->player)) lampAt = at;
        where.push_back({size_t(&i - d->items.data()), at, size * m[k], kBar - kBar * kScale + foot * kScale + kDrop - size * m[k]});
        nl = min(nl, at - (w * kScale + extra) / 2); nr = max(nr, at + (w * kScale + extra) / 2);
    }
    d->left = nl; d->right = nr;
    for (auto& w : where) Mark(d, d->items[w.i], w.at, w.size, w.top);
    Corner(d);
    Place(d->apps, nr > 0 ? nl : 0, nr > 0 ? nr : 0);
    PutLamp(d, lampAt < 0 ? -1 : lampAt - nl);
    if (nr > 0) Clear(nl);
    d->cornerAt = tr > tl ? tl - 8 : 1e9; bool corner = !g->notch || d->cornerOn; if (d->corner && d->corner.Opacity() != (corner ? 1. : 0.)) d->corner.Opacity(corner ? 1 : 0);
    Place(d->tray, corner && tr > tl ? tl - 8 : 0, corner && tr > tl ? min(tr, full - kScreenGap) : 0);
}
// ---- icons grow under the pointer; the frame callback exists only while something is moving ----
static void Rest(Dock* d) { if (d->ticking) { CompositionTarget::Rendering(d->tick); d->ticking = false; } }
static void Step(Dock* d) {
    LARGE_INTEGER f, now; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&now); double dt = min(.05, double(now.QuadPart - d->last) / f.QuadPart); d->last = now.QuadPart;
    d->amt += (d->goal - d->amt) * (1 - std::exp(-dt / .06)); d->mx += (d->aim - d->mx) * (1 - std::exp(-dt / .025));
    if (std::abs(d->goal - d->amt) < .004 && (std::abs(d->aim - d->mx) < .2 || d->goal == 0)) { d->amt = d->goal; d->mx = d->aim; Rest(d); }
    Update(d);
}
static void Point(Dock* d, double x, bool on, bool over = false) {
    if (over != d->cornerOn && g->notch) { d->cornerOn = over; Update(d); }
    on = on && x > d->left - 6 && x < d->right + 6; if (!on && d->goal == 0) return;
    d->goal = on ? 1 : 0; if (on) { d->aim = x; if (d->amt < .01) d->mx = x; }
    if (!d->ticking) { LARGE_INTEGER n; QueryPerformanceCounter(&n); d->last = n.QuadPart; d->ticking = true; d->tick = CompositionTarget::Rendering([d](auto&&, auto&&) { try { Step(d); } catch (...) {} }); }
}
static void Kick(Dock* d) { try { Update(d); } catch (...) {} }

// ---- music pill: shown while something plays, and for a short time after pausing ----
namespace mc = Windows::Media::Control;
using Session = mc::GlobalSystemMediaTransportControlsSession;
static constexpr double kMusicWidth = 326;
static constexpr int kPausedSeconds = 30;
static constexpr wchar_t kFavourite[] = L"ytm-rs.exe";   // Aeri: shown first whenever it plays
struct Music {
    Panel root{nullptr}; Border pill{nullptr}, art{nullptr}; TextBlock title{nullptr}, artist{nullptr}, note{nullptr}; Button prev{nullptr}, play{nullptr}, next{nullptr};
    DispatcherTimer timer{nullptr}; Windows::UI::Core::CoreDispatcher disp{nullptr};
    mc::GlobalSystemMediaTransportControlsSessionManager mgr{nullptr}; Session s{nullptr};
    event_token tCur{}, tList{}, tMedia{}, tPlay{}, tTime{}; std::vector<std::pair<Session, event_token>> all; bool due = false; bool want = false; int turn = 0;
    Border track{nullptr}, fill{nullptr}; CompositeTransform bar{nullptr}; DispatcherTimer beat{nullptr};   // progress line
    Windows::UI::Color a{}, b{};   // this song's two colours
    bool running = false; double base = 0, length = 0; clock::time_point since{}, stamp{}; hstring shown;
    hstring who; bool hover = false; DispatcherTimer tip{nullptr};   // second line: artist, or times under the pointer, or the volume just set
    Flyout card{nullptr}; Slider seek{nullptr}, vol{nullptr}; TextBlock cTitle{nullptr}, cArtist{nullptr}, cAlbum{nullptr}, cPos{nullptr}, cLen{nullptr}; Border cArt{nullptr}; Glow *glow = nullptr, *cGlow = nullptr; Button heart{nullptr}, cHeart{nullptr}; int liked = -1, asked = 0; HANDLE told = nullptr; hstring album; int cTurn = 0; Button cPrev{nullptr}, cPlay{nullptr}, cNext{nullptr}, cBack{nullptr}, cFwd{nullptr};
    bool mine = false, drag = false;   // slider moved by us / being dragged
};
static Button Key(wchar_t const* glyph) {
    Button b; b.Content(box_value(glyph)); b.FontFamily(FontFamily(L"Segoe Fluent Icons")); b.FontSize(13); b.Width(30); b.Height(30);
    b.Padding({0, 0, 0, 0}); b.BorderThickness({0, 0, 0, 0}); b.CornerRadius({15, 15, 15, 15}); b.IsTabStop(false);
    b.Background(SolidColorBrush(Windows::UI::Color{0, 0, 0, 0})); b.Foreground(SolidColorBrush(Windows::UI::Color{0xFF, 0xEC, 0xEF, 0xF5})); b.VerticalAlignment(VerticalAlignment::Center);
    b.Resources().Insert(box_value(L"ButtonBackgroundDisabled"), SolidColorBrush(Windows::UI::Color{0, 0, 0, 0})); return b;   // no grey disc when a player has no such button
}
static TextBlock Line(double size, Windows::UI::Color c) {
    TextBlock t; t.FontSize(size); t.Foreground(SolidColorBrush(c)); t.TextTrimming(TextTrimming::CharacterEllipsis); t.TextWrapping(TextWrapping::NoWrap); t.MaxLines(1); return t;
}
static bool Alive(Music* m) { return g && g->music == m; }
static void Drop(Music* m) { if (m->s) try { m->s.MediaPropertiesChanged(m->tMedia); m->s.PlaybackInfoChanged(m->tPlay); m->s.TimelinePropertiesChanged(m->tTime); } catch (...) {} m->s = nullptr; }
static void NotchChanged(); static void NotchInk(Windows::UI::Color a, Windows::UI::Color b); static bool Seen();
static void Show(Music* m, bool on) { m->want = on; if (on) Wash(m->a, m->b); else if (!m->card) Wash({}, {}); m->pill.Visibility(on ? Visibility::Visible : Visibility::Collapsed); NotchChanged(); GlowCheck(); }
// A player that is just closing answers with nothing; using that answer crashes Explorer, and try/catch does not help.
static bool Playing(Session const& s) { auto i = s ? s.GetPlaybackInfo() : nullptr; return i && i.PlaybackStatus() == mc::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing; }
static Session Pick(Music* m) {
#ifdef MOCHA_TEST   // test build: only ever touches the silent test track
    for (auto const& s : m->mgr.GetSessions()) if (wcsstr(s.SourceAppUserModelId().c_str(), L"owershell")) return s; return nullptr;
#endif
    Session cur = m->mgr.GetCurrentSession(), fav{nullptr};
    for (auto const& s : m->mgr.GetSessions()) if (!_wcsicmp(s.SourceAppUserModelId().c_str(), kFavourite)) { fav = s; if (Playing(s)) return s; }
    if (!Playing(cur)) for (auto const& s : m->mgr.GetSessions()) if (Playing(s)) return s;   // something else plays while Aeri is paused
    return Playing(cur) || !fav ? cur : fav;
}
// Position: players report it rarely, so it is counted on from the last report.
static double Now(Music* m) { double p = m->base; if (m->running) p += std::chrono::duration<double>(clock::now() - m->since).count(); return std::clamp(p, 0., m->length); }
static hstring Clock(double s) { int t = int(s); wchar_t b[24]; if (t >= 3600) swprintf_s(b, L"%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60); else swprintf_s(b, L"%d:%02d", t / 60, t % 60); return hstring(b); }
static float Volume(float set = -1) {   // of the current output device; -1 = could not be read
    com_ptr<IMMDeviceEnumerator> e; com_ptr<IMMDevice> dev; com_ptr<IAudioEndpointVolume> v; float now = -1;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), e.put_void())) || FAILED(e->GetDefaultAudioEndpoint(eRender, eMultimedia, dev.put()))
        || FAILED(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, v.put_void()))) return -1;
    if (set >= 0) { v->SetMasterVolumeLevelScalar(std::clamp(set, 0.f, 1.f), nullptr); if (set > 0) v->SetMute(FALSE, nullptr); }
    return SUCCEEDED(v->GetMasterVolumeLevelScalar(&now)) ? now : -1;
}
static void Second(Music* m) {
    if (m->tip && m->tip.IsEnabled()) return; hstring t = m->hover && m->length > 1 ? Clock(Now(m)) + L" / " + Clock(m->length) : m->who;
    if (m->artist.Text() != t) m->artist.Text(t); m->artist.Visibility(t.empty() ? Visibility::Collapsed : Visibility::Visible);
}
#include "like.h"
static bool Aeri(Music* m) {
#ifdef MOCHA_TEST
    return !!m->s;
#else
    return m->s && !_wcsicmp(m->s.SourceAppUserModelId().c_str(), kFavourite);
#endif
}
static void Hearts(Music* m) {   // filled when liked, faint while it cannot be used, gone for other players
    bool show = Aeri(m); for (auto& b : {m->heart, m->cHeart}) if (b) { b.Visibility(show ? Visibility::Visible : Visibility::Collapsed); b.Content(box_value(m->liked == 1 ? L"\uEB52" : L"\uEB51")); b.Opacity(m->liked == like::Off ? .45 : 1); Automation::AutomationProperties::SetName(b, m->liked == 1 ? L"Unlike" : L"Like"); }
}
static void Say(Music* m, wchar_t const* pill, wchar_t const* one, wchar_t const* two);
static void LookUp(Music* m) { if (Aeri(m) && !m->title.Text().empty()) like::Go(m, m->title.Text(), -1, ++m->asked, m->disp); }
static void Heart(Music* m) { if (!Aeri(m)) return; int want = m->liked == 1 ? 0 : 1; if (m->liked != like::Off) { m->liked = want; Hearts(m); } else Say(m, L"Turn on Stream Deck in Aeri", L"Turn on Stream Deck", L"Aeri > Settings > Connections"); like::Go(m, m->title.Text(), want, ++m->asked, m->disp); }
static void Say(Music* m, wchar_t const* pill, wchar_t const* one, wchar_t const* two) {   // a short notice in place of the artist
    m->tip.Stop(); m->tip.Interval(std::chrono::seconds(5)); m->artist.Text(pill); m->artist.Visibility(Visibility::Visible); if (m->card) { m->cArtist.Text(one); m->cAlbum.Text(two); m->cAlbum.Visibility(Visibility::Visible); } m->tip.Start();
}
static void like::Tell(Ask const& a, int state, bool done) {
    try { a.disp.RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, [m = a.m, title = a.title, want = a.want, turn = a.turn, state, done] { if (!Alive(m) || turn != m->asked || m->title.Text() != title) return;
        try { m->liked = state; Hearts(m); if (!done || want < 0) return;
            if (state == Off) Say(m, L"Turn on Stream Deck in Aeri", L"Turn on Stream Deck", L"Aeri > Settings > Connections"); else if (state == Unknown) Say(m, L"Aeri didn't answer", L"Aeri didn't answer", L"Try again in a moment"); else if (state != want) Say(m, L"Aeri didn't save the like", L"Aeri didn't save the like", L"Are you signed in there?"); else if (m->told) SetEvent(m->told); } catch (...) {} }); } catch (...) {}
}
static void Draw(Music* m) {
    Second(m);
    if (m->seek) { bool can = m->length > 1; m->seek.IsEnabled(can); if (m->cBack) { m->cBack.IsEnabled(can); m->cFwd.IsEnabled(can); }
        if (!m->drag) { m->mine = true; m->seek.Maximum(can ? m->length : 1); m->seek.Value(can ? Now(m) : 0); m->mine = false; }
        m->cPos.Text(can ? Clock(m->drag ? m->seek.Value() : Now(m)) : L""); m->cLen.Text(can ? Clock(m->length) : L""); }
    bool has = m->length > 1; auto v = has ? Visibility::Visible : Visibility::Collapsed; if (m->track.Visibility() != v) m->track.Visibility(v);
    if (has) m->bar.ScaleX(max(.001, Now(m) / m->length));
}
static void Timeline(Music* m, bool playing, bool newSong) {
    double was = Now(m); auto t = m->s ? m->s.GetTimelineProperties() : nullptr; if (!t) return; auto sec = [](auto d) { return std::chrono::duration<double>(d).count(); };
    m->length = sec(t.EndTime() - t.StartTime());
    if (t.LastUpdatedTime() != m->stamp) { m->stamp = t.LastUpdatedTime(); m->base = sec(t.Position() - t.StartTime()); m->since = playing ? m->stamp : clock::now(); }
    else if (newSong) { m->base = 0; m->since = clock::now(); }
    else if (playing != m->running) { m->base = was; m->since = clock::now(); }   // paused or resumed without a new report
    m->running = playing; Draw(m);
    if (playing && m->length > 1) m->beat.Start(); else m->beat.Stop();
    GlowCheck();
}
static HWND WindowOf(std::wstring const& exe) {   // the player's own main window
    struct Q { std::wstring const& exe; HWND h; } q{exe, nullptr};
    EnumWindows([](HWND h, LPARAM l) -> BOOL {
        auto& q = *reinterpret_cast<Q*>(l); if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER) || !GetWindowTextLengthW(h)) return TRUE;
        DWORD pid = 0; GetWindowThreadProcessId(h, &pid); HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) return TRUE;
        wchar_t n[MAX_PATH]; DWORD c = MAX_PATH; bool hit = QueryFullProcessImageNameW(p, 0, n, &c) && wcsrchr(n, L'\\') && !_wcsicmp(wcsrchr(n, L'\\') + 1, q.exe.c_str()); CloseHandle(p);
        if (hit) q.h = h; return !hit; }, reinterpret_cast<LPARAM>(&q));
    return q.h;
}
static void OpenPlayer(Music* m) {
    if (!m->s) return; HWND h = WindowOf(std::wstring(m->s.SourceAppUserModelId())); if (!h) return;
    if (IsIconic(h)) ShowWindowAsync(h, SW_RESTORE); SetForegroundWindow(h);
}
static fire_and_forget Seek(Music* m, double to) {
    auto s = m->s; if (!s || m->length <= 1) co_return; double was = Now(m); to = std::clamp(to, 0., m->length - 1); m->base = to; m->since = clock::now(); Draw(m);
    bool ok = false; try { auto tl = s ? s.GetTimelineProperties() : nullptr; if (!tl) co_return; auto at = tl.StartTime() + std::chrono::duration_cast<Windows::Foundation::TimeSpan>(std::chrono::duration<double>(to)); ok = co_await s.TryChangePlaybackPositionAsync(at.count()); } catch (...) {}
    if (!ok && Alive(m) && s == m->s) { m->base = was; m->since = clock::now(); Draw(m); }   // the player refused: show the truth again
}
#include "tone.h"
static fire_and_forget Cover(Music* m, mc::GlobalSystemMediaTransportControlsSessionMediaProperties p) {   // larger picture, only while the card is open
    auto card = m->card; int turn = ++m->cTurn; auto here = [&] { return Alive(m) && card && m->card == card && turn == m->cTurn; };
    bool pic = false;
    try { if (auto th = p.Thumbnail()) { auto str = co_await th.OpenReadAsync(); if (!here()) co_return;
        Imaging::BitmapImage bi; bi.DecodePixelHeight(Px(g->tray, 84)); co_await bi.SetSourceAsync(str); if (!here()) co_return;
        ImageBrush br; br.ImageSource(bi); br.Stretch(Stretch::UniformToFill); m->cArt.Background(br); pic = true; } } catch (...) {}
    if (!here()) co_return; if (!pic) m->cArt.Background(SolidColorBrush(kEdge));
}
static fire_and_forget Refresh(Music* m, bool media = true) {
    if (!Alive(m)) co_return;
    auto disp = m->disp; co_await resume_foreground(disp);
    if (!Alive(m) || !m->mgr) co_return;
    int turn = ++m->turn; if (media) m->due = true;   // a later, smaller update must not lose the cover
    try {
        auto s = Pick(m);
        if (s != m->s) { Drop(m); m->s = s; if (s) { m->tMedia = s.MediaPropertiesChanged([m](auto&&, auto&&) { Refresh(m); }); m->tPlay = s.PlaybackInfoChanged([m](auto&&, auto&&) { Refresh(m, false); }); m->tTime = s.TimelinePropertiesChanged([m](auto&&, auto&&) { Refresh(m, false); }); } }
        if (!s) { m->timer.Stop(); m->beat.Stop(); m->running = false; Show(m, false); if (auto c = m->card) c.Hide(); co_return; }
        auto info = s.GetPlaybackInfo(); auto c = info ? info.Controls() : nullptr; if (!c) co_return; auto st = info.PlaybackStatus();
        bool playing = st == mc::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
        m->play.Content(box_value(playing ? L"\uE769" : L"\uE768")); m->prev.IsEnabled(c.IsPreviousEnabled()); m->next.IsEnabled(c.IsNextEnabled());
        auto p = co_await s.TryGetMediaPropertiesAsync(); if (!Alive(m) || turn != m->turn || !p) co_return;
        auto who = p.Artist(); hstring song = s.SourceAppUserModelId() + L"|" + p.Title() + L"|" + who; bool fresh = song != m->shown;
        Timeline(m, playing, fresh); m->title.Text(p.Title()); m->who = who; m->album = p.AlbumTitle(); Second(m); if (fresh) { m->liked = -1; Hearts(m); LookUp(m); }
        if (m->card) { m->cPlay.Content(m->play.Content()); m->cPrev.IsEnabled(m->prev.IsEnabled()); m->cNext.IsEnabled(m->next.IsEnabled()); m->cTitle.Text(p.Title()); m->cArtist.Text(who); m->cAlbum.Text(p.AlbumTitle());
            m->cAlbum.Visibility(p.AlbumTitle().empty() ? Visibility::Collapsed : Visibility::Visible); if (m->due || fresh) Cover(m, p); }
        if (playing) { m->timer.Stop(); Show(m, !p.Title().empty()); } else if (m->want && !m->timer.IsEnabled()) m->timer.Start();
        if (!m->due && !fresh) co_return;   // same song: keep its cover
        bool pic = false;
        if (auto th = p.Thumbnail()) { auto str = co_await th.OpenReadAsync(); if (!Alive(m) || turn != m->turn) co_return;
            Imaging::BitmapImage bi; bi.DecodePixelHeight(Px(g->tray, 34)); co_await bi.SetSourceAsync(str); if (!Alive(m) || turn != m->turn) co_return;
            ImageBrush br; br.ImageSource(bi); br.Stretch(Stretch::UniformToFill); m->art.Background(br); pic = true;
            Windows::UI::Color a{}, b{}; try { namespace im = Windows::Graphics::Imaging; str.Seek(0); auto dec = co_await im::BitmapDecoder::CreateAsync(str); im::BitmapTransform tf; tf.ScaledWidth(32); tf.ScaledHeight(32); tf.InterpolationMode(im::BitmapInterpolationMode::Fant);
                auto px = co_await dec.GetPixelDataAsync(im::BitmapPixelFormat::Bgra8, im::BitmapAlphaMode::Ignore, tf, im::ExifOrientationMode::IgnoreExifOrientation, im::ColorManagementMode::DoNotColorManage); auto raw = px.DetachPixelData(); a = Tone(raw.data(), raw.size(), &b); } catch (...) {}
            if (!Alive(m) || turn != m->turn) co_return; m->a = a; m->b = b; }
        else m->a = m->b = {};
        if (m->want || m->card) Wash(m->a, m->b);
        GlowCheck();
        if (!pic) m->art.Background(SolidColorBrush(kEdge)); m->note.Visibility(pic ? Visibility::Collapsed : Visibility::Visible); m->shown = song; m->due = false;   // only now: an interrupted load is tried again
    } catch (...) {}
}
static void Clear(double dockLeft) { auto m = g ? g->music : nullptr; if (!m || !m->want || g->notch) return; auto v = dockLeft < kScreenGap + kMusicWidth + 8 ? Visibility::Collapsed : Visibility::Visible; if (m->pill.Visibility() != v) { m->pill.Visibility(v); GlowCheck(); } }
static bool PlaysIn(FrameworkElement const& e, std::wstring const& player) {   // is this the button of the app that plays?
    std::wstring id(Automation::AutomationProperties::GetAutomationId(e)); if (id.rfind(L"Appid: ", 0) != 0) return false; id = id.substr(7); auto cut = id.find_last_of(L'\\'); return !_wcsicmp(id.c_str(), player.c_str()) || (cut != std::wstring::npos && !_wcsicmp(id.c_str() + cut + 1, player.c_str()));
}
static void PutLamp(Dock* d, double at) {   // at: middle of the icon, from the dock's left edge; -1: its icon is not in the dock
    if (!d->lamp) return; auto m = g->music; bool on = at >= 0 && !d->player.empty(); if (on && std::abs(at - d->lampAt) > .2) { d->lampAt = at; d->lamp->v.Offset({float(at) - kLampW / 2, float(d->lamp->host.ActualHeight()) - kLampH, 0}); } Light(d->lamp, on, m ? m->a : Windows::UI::Color{}, m ? m->b : Windows::UI::Color{});
}
static void GlowCheck() {   // the glow runs only while music plays and there is something to see
    auto m = g ? g->music : nullptr; if (!m) return; RECT r{}; GetWindowRect(g->tray, &r);
    try { for (auto q : {m->glow, m->cGlow}) Tint(q, m->a, m->b); NotchInk(m->a, m->b); Run(m->glow, m->running && m->want && m->pill.Visibility() == Visibility::Visible && Seen()); Run(m->cGlow, m->running && m->card); } catch (...) {}
    { auto put = [](Windows::UI::Color c) { return HANDLE(ULONG_PTR(1) << 32 | ULONG_PTR(c.A) << 24 | c.R << 16 | c.G << 8 | c.B); }; if (m->running) { SetPropW(g->tray, L"MochaA", put(m->a)); SetPropW(g->tray, L"MochaB", put(m->b)); } else { RemovePropW(g->tray, L"MochaA"); RemovePropW(g->tray, L"MochaB"); } }   // for the window previews: the song's colours, only there while it plays
    for (auto d : g->docks) try { bool on = m->running && m->s && r.top < Bottom(g->tray) - 10; for (auto q : {d->glow, d->tGlow}) { Tint(q, m->a, m->b); Run(q, on && (q == d->glow || !g->notch)); } std::wstring who = on ? std::wstring(m->s.SourceAppUserModelId()) : L""; if (who != d->player) { d->player = who; d->lampAt = -1; Kick(d); } else if (d->lamp && d->lamp->on) Light(d->lamp, true, m->a, m->b); } catch (...) {}
}
static void Deaf(Music* m) { for (auto& [s, k] : m->all) try { s.PlaybackInfoChanged(k); } catch (...) {} m->all.clear(); }
static fire_and_forget Listen(Music* m) {   // every player tells when it starts or stops, not only the one shown
    if (!Alive(m)) co_return; auto disp = m->disp; co_await resume_foreground(disp); if (!Alive(m) || !m->mgr) co_return;
    try { Deaf(m); for (auto const& s : m->mgr.GetSessions()) m->all.push_back({s, s.PlaybackInfoChanged([m](auto&&, auto&&) { Refresh(m, false); })}); } catch (...) {}
    Refresh(m);
}
static fire_and_forget Press(Music* m, int what) {
    auto s = m->s; if (!s) co_return;
    try { if (what < 0) co_await s.TrySkipPreviousAsync(); else if (what > 0) co_await s.TrySkipNextAsync(); else co_await s.TryTogglePlayPauseAsync(); } catch (...) {}
}
static void Louder(Music* m, double by) {
    float v = Volume(); if (v < 0) return; v = Volume(float(std::clamp(v + by, 0., 1.))); if (v < 0) return;
    m->tip.Stop(); wchar_t b[24]; swprintf_s(b, L"Volume %d%%", int(v * 100 + .5f)); m->artist.Text(b); m->artist.Visibility(Visibility::Visible); m->tip.Start();
}
#ifdef MOCHA_TEST
static void Note(std::wstring s) { wchar_t p[MAX_PATH]; GetTempPathW(MAX_PATH, p); FILE* o; if (!_wfopen_s(&o, (std::wstring(p) + L"mocha_card.txt").c_str(), L"a, ccs=UTF-8")) { fwprintf(o, L"%s\n", s.c_str()); fclose(o); } }
#else
#define Note(x) ((void)0)
#endif
static Slider Slide(wchar_t const* name) { Slider s; s.IsThumbToolTipEnabled(false); s.IsTabStop(false); s.VerticalAlignment(VerticalAlignment::Center); Automation::AutomationProperties::SetName(s, name);
        for (auto n : {L"SliderTrackValueFill", L"SliderTrackValueFillPointerOver", L"SliderTrackValueFillPressed"}) s.Resources().Insert(box_value(n), Accent());
        for (auto n : {L"SliderThumbBackground", L"SliderThumbBackgroundPointerOver", L"SliderThumbBackgroundPressed"}) s.Resources().Insert(box_value(n), SolidColorBrush(Windows::UI::Color{0xFF, 0xFF, 0xFF, 0xFF}));
        s.Loaded([](Windows::Foundation::IInspectable const& o, auto&&) { o.as<Control>().ApplyTemplate(); if (auto th = Find(o.as<DependencyObject>(), L"HorizontalThumb").try_as<Control>()) { th.Width(14); th.Height(14); th.MinWidth(0); th.MinHeight(0); th.VerticalAlignment(VerticalAlignment::Center); th.CornerRadius({7, 7, 7, 7}); th.ApplyTemplate(); if (VisualTreeHelper::GetChildrenCount(th)) if (auto in = VisualTreeHelper::GetChild(th, 0).try_as<Border>()) in.CornerRadius({7, 7, 7, 7}); } }); return s; }   // small round handle
#ifndef MOCHA_CARD
#include "notch.h"
static void NotchChanged() { if (g && g->notch) try { NotchFit(g->notch); } catch (...) {} }
static bool Seen() { if (g->notch) return g->notch->shown; RECT r; GetWindowRect(g->tray, &r); return r.top < Bottom(g->tray) - 10; }
#else
static void NotchChanged() {}
static void NotchInk(Windows::UI::Color, Windows::UI::Color) {}
static bool Seen() { RECT r; GetWindowRect(g->tray, &r); return r.top < Bottom(g->tray) - 10; }
#endif
#if !defined(MOCHA_CARD) && !defined(MOCHA_TEST)
static void OpenCard(Music* m) {   // in the taskbar: start the card as its own program (a card inside Explorer once took Explorer down)
    static HANDLE last = nullptr; if (!m->s) return;
    if (last) { if (WaitForSingleObject(last, 0) == WAIT_TIMEOUT) return; FILETIME a, e, k, u, now; GetSystemTimeAsFileTime(&now); bool just = GetProcessTimes(last, &a, &e, &k, &u) && reinterpret_cast<ULARGE_INTEGER&>(now).QuadPart - reinterpret_cast<ULARGE_INTEGER&>(e).QuadPart < 4000000;
        CloseHandle(last); last = nullptr; if (just) return; }   // this very click has just closed it
    HMODULE self; wchar_t p[MAX_PATH]; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&OpenCard), &self); GetModuleFileNameW(self, p, MAX_PATH);
    std::wstring dir(p); dir.resize(dir.find_last_of(L'\\') + 1); auto exe = dir + L"MochaCard.exe"; int y = Bottom(g->tray) - Px(g->tray, 64);
    auto cmd = L"\"" + exe + L"\" " + std::to_wstring(Px(g->tray, kScreenGap)) + L" " + std::to_wstring(y); STARTUPINFOW si{sizeof(si)}; PROCESS_INFORMATION pi{};
    if (CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); last = pi.hProcess; }
}
#else
static void OpenCard(Music* m) {   // built when opened, gone when closed
    if (m->card) { m->card.Hide(); return; } if (!m->s) return;
    Flyout f; f.ShouldConstrainToRootBounds(false); f.Placement(Primitives::FlyoutPlacementMode::TopEdgeAlignedLeft);
    Style st(xaml_typename<FlyoutPresenter>()); auto set = [&](DependencyProperty p, Windows::Foundation::IInspectable v) { st.Setters().Append(Setter(p, v)); };
    set(Control::BackgroundProperty(), SolidColorBrush(Windows::UI::Color{0, 0, 0, 0})); set(Control::BorderThicknessProperty(), box_value(Thickness{0, 0, 0, 0})); set(Control::PaddingProperty(), box_value(Thickness{0, 0, 0, 0}));
    set(FlyoutPresenter::IsDefaultShadowEnabledProperty(), box_value(false)); set(FrameworkElement::MinWidthProperty(), box_value(0.)); f.FlyoutPresenterStyle(st);
    Note(L"flyout made"); Windows::UI::Color white{0xFF, 0xFF, 0xFF, 0xFF}, grey{0xD8, 0xFF, 0xFF, 0xFF};
    Border glass = Pill(18);   // same glass and song gradient as the taskbar
    glass.IsHitTestVisible(true); glass.Visibility(Visibility::Visible); glass.Width(310);
    m->cArt = Border(); m->cArt.Width(84); m->cArt.Height(84); m->cArt.CornerRadius({12, 12, 12, 12}); m->cArt.Background(SolidColorBrush(kEdge));
    m->cTitle = Line(15, white); m->cTitle.FontWeight({600}); m->cTitle.TextWrapping(TextWrapping::Wrap); m->cTitle.MaxLines(2); m->cArtist = Line(12.5, grey); m->cAlbum = Line(11.5, grey); m->cAlbum.Opacity(.8);
    StackPanel names; names.VerticalAlignment(VerticalAlignment::Center); names.Margin({12, 0, 4, 0}); for (auto& t : {m->cTitle, m->cArtist, m->cAlbum}) names.Children().Append(t);
    auto key = [](wchar_t const* gl, wchar_t const* name, double size) { Button b = Key(gl); b.Width(size); b.Height(size); b.CornerRadius({size / 2, size / 2, size / 2, size / 2}); b.FontSize(size * .42); Automation::AutomationProperties::SetName(b, name); return b; };
    auto cols = [](std::initializer_list<bool> stars) { Grid r; for (bool s : stars) { ColumnDefinition c; c.Width(s ? GridLength{1, GridUnitType::Star} : GridLength{0, GridUnitType::Auto}); r.ColumnDefinitions().Append(c); } return r; };
    auto add = [](Grid const& r, FrameworkElement const& e, int c) { Grid::SetColumn(e, c); r.Children().Append(e); };
    Button open = key(L"\uE8A7", L"Open player", 28); open.VerticalAlignment(VerticalAlignment::Top); open.Click([m](auto&&, auto&&) { if (!Alive(m)) return; try { OpenPlayer(m); if (m->card) m->card.Hide(); } catch (...) {} });
    Grid top = cols({false, true, false}); m->cHeart = key(L"\uEB51", L"Like", 28); m->cHeart.FontSize(15); m->cHeart.Click([m](auto&&, auto&&) { if (Alive(m)) try { Heart(m); } catch (...) {} });
    StackPanel side; side.Spacing(6); side.Children().Append(open); side.Children().Append(m->cHeart); add(top, m->cArt, 0); add(top, names, 1); add(top, side, 2); Hearts(m);
    auto slide = Slide;
    Note(L"top made"); m->seek = slide(L"Song position"); m->seek.StepFrequency(1); m->seek.Margin({0, 6, 0, 0}); m->drag = false;
    m->seek.AddHandler(UIElement::PointerPressedEvent(), box_value(Input::PointerEventHandler([m](auto&&, auto&&) { m->drag = true; })), true);
    auto done = box_value(Input::PointerEventHandler([m](auto&&, auto&&) { if (!m->drag) return; m->drag = false; if (Alive(m) && m->card) Seek(m, m->seek.Value()); }));
    m->seek.AddHandler(UIElement::PointerReleasedEvent(), done, true); m->seek.AddHandler(UIElement::PointerCaptureLostEvent(), done, true);
    m->seek.ValueChanged([m](auto&&, Primitives::RangeBaseValueChangedEventArgs const& a) { if (m->mine || !Alive(m)) return; if (m->drag) m->cPos.Text(Clock(a.NewValue())); else Seek(m, a.NewValue()); });
    m->cPos = Line(11, grey); m->cLen = Line(11, grey); Grid times = cols({true, false}); times.Margin({0, -6, 0, 0}); add(times, m->cPos, 0); add(times, m->cLen, 1);
    m->cBack = key(L"\uED3C", L"Back 10 seconds", 34); m->cPrev = key(L"\uE892", L"Previous track", 36); m->cPlay = key(L"\uE768", L"Play or pause", 44); m->cNext = key(L"\uE893", L"Next track", 36); m->cFwd = key(L"\uED3D", L"Forward 30 seconds", 34);
    m->cPlay.Background(SolidColorBrush(Windows::UI::Color{0x2A, 0xFF, 0xFF, 0xFF})); m->cPlay.BorderBrush(Rim()); m->cPlay.BorderThickness({1, 1, 1, 1});
    m->cBack.Click([m](auto&&, auto&&) { if (Alive(m)) Seek(m, Now(m) - 10); }); m->cFwd.Click([m](auto&&, auto&&) { if (Alive(m)) Seek(m, Now(m) + 30); });
    m->cPrev.Click([m](auto&&, auto&&) { Press(m, -1); }); m->cPlay.Click([m](auto&&, auto&&) { Press(m, 0); }); m->cNext.Click([m](auto&&, auto&&) { Press(m, 1); });
    StackPanel keys; keys.Orientation(Orientation::Horizontal); keys.Spacing(10); keys.HorizontalAlignment(HorizontalAlignment::Center); keys.Margin({0, 2, 0, 4}); for (auto& b : {m->cBack, m->cPrev, m->cPlay, m->cNext, m->cFwd}) keys.Children().Append(b);
    Note(L"keys made"); m->vol = slide(L"Volume"); m->vol.Maximum(100); float v = Volume(); m->vol.IsEnabled(v >= 0); m->vol.Value(v < 0 ? 0 : std::round(v * 100)); m->vol.ValueChanged([m](auto&&, Primitives::RangeBaseValueChangedEventArgs const& a) { if (Alive(m)) Volume(float(a.NewValue() / 100)); });
    TextBlock spk = Line(14, grey); spk.FontFamily(FontFamily(L"Segoe Fluent Icons")); spk.Text(L"\uE767"); spk.VerticalAlignment(VerticalAlignment::Center); spk.Margin({2, 0, 10, 0});
    Grid sound = cols({false, true}); add(sound, spk, 0); add(sound, m->vol, 1);
    StackPanel all; all.Margin({14, 14, 14, 8}); for (FrameworkElement e : {FrameworkElement(top), FrameworkElement(m->seek), FrameworkElement(times), FrameworkElement(keys), FrameworkElement(sound)}) all.Children().Append(e);
    m->cGlow = MakeGlow(17); Grid both; both.Children().Append(m->cGlow->host); both.Children().Append(all); glass.Child().as<Border>().Child(both); f.Content(glass);
    Note(L"content set"); f.Closed([m](auto&&, auto&&) { Note(L"closed"); Run(m->cGlow, false); m->cGlow = nullptr; m->card = nullptr; m->drag = false; m->seek = m->vol = nullptr; m->cArt = nullptr; m->cHeart = nullptr; m->cTitle = m->cArtist = m->cAlbum = m->cPos = m->cLen = nullptr; m->cPrev = m->cPlay = m->cNext = m->cBack = m->cFwd = nullptr; });
    m->card = f; Wash(m->a, m->b); Draw(m); Note(L"drawn"); f.ShowAt(m->pill); Note(L"shown"); Refresh(m);
}
#endif
static void Wheel(Music* m) {   // under the pointer: times instead of the artist; the wheel changes the volume
    m->pill.PointerEntered([m](auto&&, auto&&) { m->hover = true; if (Alive(m)) { Second(m); LookUp(m); } }); m->pill.PointerExited([m](auto&&, auto&&) { m->hover = false; if (Alive(m)) Second(m); });
    m->pill.PointerWheelChanged([m](auto&&, Input::PointerRoutedEventArgs const& a) { a.Handled(true); if (Alive(m)) try { Louder(m, a.GetCurrentPoint(m->pill).Properties().MouseWheelDelta() / 120. * .02); } catch (...) {} });
}
static void StartMusic(Dock* d) {
    if (g->music) return; auto root = Find(d->frame, L"RootGrid").try_as<Panel>(); if (!root) return;
    auto m = new Music; m->root = root; m->disp = d->frame.Dispatcher();
    m->pill = Pill(kRadius); m->pill.IsHitTestVisible(true); m->pill.Margin({kScreenGap, -kOut, 0, -kOut}); m->pill.Width(kMusicWidth);
    m->art = Border(); m->art.Width(34); m->art.Height(34); m->art.CornerRadius({9, 9, 9, 9}); m->art.Margin({7, 0, 9, 0}); m->art.VerticalAlignment(VerticalAlignment::Center);
    m->note = Line(15, {0xFF, 0xDD, 0xE4, 0xEE}); m->note.FontFamily(FontFamily(L"Segoe Fluent Icons")); m->note.Text(L"\uE8D6"); m->note.HorizontalAlignment(HorizontalAlignment::Center); m->note.VerticalAlignment(VerticalAlignment::Center); m->art.Child(m->note);
    m->title = Line(12.5, {0xFF, 0xFF, 0xFF, 0xFF}); m->artist = Line(11, {0xD0, 0xFF, 0xFF, 0xFF});
    StackPanel text; text.VerticalAlignment(VerticalAlignment::Center); text.Children().Append(m->title); text.Children().Append(m->artist);
    StackPanel keys; keys.Orientation(Orientation::Horizontal); keys.Margin({6, 0, 5, 0});
    m->prev = Key(L"\uE892"); m->play = Key(L"\uE768"); m->next = Key(L"\uE893");
    m->prev.Click([m](auto&&, auto&&) { Press(m, -1); }); m->play.Click([m](auto&&, auto&&) { Press(m, 0); }); m->next.Click([m](auto&&, auto&&) { Press(m, 1); });
    Automation::AutomationProperties::SetName(m->prev, L"Previous track"); Automation::AutomationProperties::SetName(m->play, L"Play or pause"); Automation::AutomationProperties::SetName(m->next, L"Next track");
    m->heart = Key(L"\uEB51"); m->heart.FontSize(14); m->heart.Click([m](auto&&, auto&&) { if (Alive(m)) try { Heart(m); } catch (...) {} }); m->heart.Visibility(Visibility::Collapsed); keys.Children().Append(m->heart);
    
#ifndef MOCHA_TEST
    m->told = CreateEventW(nullptr, FALSE, FALSE, L"Local\\MochaLiked");
#endif
     keys.Children().Append(m->prev); keys.Children().Append(m->play); keys.Children().Append(m->next);
    Grid row; for (auto gl : {GridLength{0, GridUnitType::Auto}, GridLength{1, GridUnitType::Star}, GridLength{0, GridUnitType::Auto}}) { ColumnDefinition c; c.Width(gl); row.ColumnDefinitions().Append(c); }
    Button hit = Key(L""); hit.FontFamily(FontFamily(L"Segoe UI Variable Text")); hit.Content(text); hit.Width(NAN); hit.Height(38); hit.CornerRadius({9, 9, 9, 9}); hit.Padding({5, 0, 5, 0}); hit.Margin({-5, 0, 0, 0});   // text opens the card, cover opens the player
    hit.HorizontalAlignment(HorizontalAlignment::Stretch); hit.HorizontalContentAlignment(HorizontalAlignment::Stretch); Automation::AutomationProperties::SetName(hit, L"Now playing");
    hit.Click([m](auto&&, auto&&) { if (Alive(m)) try {
#ifndef MOCHA_CARD
        if (g->notch) { NotchOpen(g->notch, !g->notch->open); return; }
#endif
        OpenCard(m); } catch (...) { m->card = nullptr; } });
    m->art.Tapped([m](auto&&, Input::TappedRoutedEventArgs const& a) { a.Handled(true); if (Alive(m)) try { OpenPlayer(m); } catch (...) {} });
    m->tip = DispatcherTimer(); m->tip.Interval(std::chrono::milliseconds(1300)); m->tip.Tick([m](auto&&, auto&&) { m->tip.Stop(); m->tip.Interval(std::chrono::milliseconds(1300)); if (!Alive(m)) return; Second(m); if (m->card) { m->cArtist.Text(m->who); m->cAlbum.Text(m->album); m->cAlbum.Visibility(m->album.empty() ? Visibility::Collapsed : Visibility::Visible); } });
    m->bar = Tf(); m->fill = Border(); m->fill.Background(Accent()); m->fill.RenderTransform(m->bar); m->bar.ScaleX(.001);
    m->track = Border(); m->track.Height(2); m->track.CornerRadius({1, 1, 1, 1}); m->track.Background(SolidColorBrush(Windows::UI::Color{0x30, 0xFF, 0xFF, 0xFF})); m->track.Child(m->fill);
    m->track.VerticalAlignment(VerticalAlignment::Bottom); m->track.Margin({50, 0, 16, 3}); m->track.IsHitTestVisible(false); m->track.Visibility(Visibility::Collapsed); Grid::SetColumnSpan(m->track, 3);
    Grid::SetColumn(hit, 1); Grid::SetColumn(keys, 2); 
#ifndef MOCHA_CARD   // in the card's own program the pill is never seen
    if (g->notch) m->glow = g->notch->glow; else { m->glow = MakeGlow(kRadius - 1); Grid::SetColumnSpan(m->glow->host, 3); row.Children().Append(m->glow->host); }
#endif
    row.Children().Append(m->art); row.Children().Append(hit); row.Children().Append(keys); if (!g->notch) row.Children().Append(m->track);
    Border jump; jump.Height(9); jump.Background(SolidColorBrush(Windows::UI::Color{0, 0, 0, 0})); jump.VerticalAlignment(VerticalAlignment::Bottom); jump.Margin({50, 0, 16, 0}); Grid::SetColumnSpan(jump, 3); if (!g->notch) row.Children().Append(jump);   // click the line to jump
    jump.PointerEntered([m](auto&&, auto&&) { m->track.Height(4); }); jump.PointerExited([m](auto&&, auto&&) { m->track.Height(2); });
    jump.Tapped([m, w = make_weak(jump)](auto&&, Input::TappedRoutedEventArgs const& a) { a.Handled(true); auto j = w.get(); if (Alive(m) && j && j.ActualWidth() > 0) Seek(m, a.GetPosition(j).X / j.ActualWidth() * m->length); });
#ifndef MOCHA_CARD
    if (g->notch) { m->pill.Child().as<Border>().Child(nullptr); m->pill = Border(); m->pill.Background(SolidColorBrush(Windows::UI::Color{0, 0, 0, 0})); m->pill.Visibility(Visibility::Collapsed); m->pill.Child(row); m->root = g->notch->slot; row.Margin({5, 0, 0, 0}); NotchSeek(g->notch, m); }   // in the notch the song has no glass of its own
    else
#endif
    m->pill.Child().as<Border>().Child(row); Grid::SetColumnSpan(m->pill, 100); Grid::SetRowSpan(m->pill, 100); Wheel(m); m->root.Children().Append(m->pill);
    m->timer = DispatcherTimer(); m->timer.Interval(std::chrono::seconds(kPausedSeconds)); m->timer.Tick([m](auto&&, auto&&) { if (Alive(m)) { m->timer.Stop(); Show(m, false); } });
    m->beat = DispatcherTimer(); m->beat.Interval(std::chrono::seconds(1));
    m->beat.Tick([m](auto&&, auto&&) { if (!Alive(m)) return;
#ifndef MOCHA_CARD
        if (m->told && WaitForSingleObject(m->told, 0) == WAIT_OBJECT_0) LookUp(m);   // liked in the card, which is its own program
#endif
         if (m->card || Seen()) Draw(m); });   // nothing to draw while the bar is hidden
    g->music = m;
#ifdef MOCHA_TEST
    static DispatcherTimer probe{nullptr}; static HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, L"Local\\MochaTestCard"); probe = DispatcherTimer(); probe.Interval(std::chrono::milliseconds(150));
    static int step = 0, wait = 0; static float vol0 = 0; step = wait = 0;   // opens the card, then uses every control once and logs what the player really did
    probe.Tick([m](auto&&, auto&&) { if (!Alive(m)) { probe.Stop(); return; } if (step == 0 && WaitForSingleObject(ev, 0) != WAIT_OBJECT_0) return; if (step && ++wait < 9) return; wait = 0;
        auto at = [&] { auto t = m->s.GetTimelineProperties(); return L" -> player " + std::to_wstring(int(std::chrono::duration<double>(t.Position()).count())) + L"s, card " + std::wstring(m->cPos ? m->cPos.Text() : L"closed") + (Playing(m->s) ? L", playing" : L", paused"); };
        auto push = [](Button const& b) { Automation::Peers::ButtonAutomationPeer(b).Invoke(); };
        try { switch (step++) { case 0: Note(L"open"); OpenCard(m); break; case 1: break; case 2: m->seek.Value(50); break; case 3: Note(L"seek to 50" + at()); push(m->cBack); break; case 4: Note(L"back 10" + at()); push(m->cFwd); break;
            case 5: Note(L"forward 30" + at()); push(m->cPlay); break; case 6: Note(L"pause" + at()); push(m->cPlay); break; case 7: Note(L"play" + at()); vol0 = Volume(); m->vol.Value(m->vol.Value() - 2); break;
            case 8: Note(L"volume " + std::to_wstring(vol0) + L" -> " + std::to_wstring(Volume())); Volume(vol0); Louder(m, 0); break; case 9: Note(L"volume back " + std::to_wstring(Volume()) + L", pill says " + std::wstring(m->artist.Text())); m->hover = true; break;
            case 10: Second(m); Note(L"hover text " + std::wstring(m->artist.Text())); m->hover = false; m->card.Hide(); break; case 11: Note(m->card ? L"card still open" : L"card gone"); step = 0; } }
        catch (hresult_error const& e) { wchar_t b[24]; swprintf_s(b, L"FAILED %08X ", (unsigned)e.code()); Note(b + std::wstring(e.message())); step = 0; } }); probe.Start();
#endif
    mc::GlobalSystemMediaTransportControlsSessionManager::RequestAsync().Completed([m](auto&& op, Windows::Foundation::AsyncStatus st) {
        if (st != Windows::Foundation::AsyncStatus::Completed || !Alive(m)) return;
        try { m->mgr = op.GetResults(); m->tCur = m->mgr.CurrentSessionChanged([m](auto&&, auto&&) { Refresh(m); }); m->tList = m->mgr.SessionsChanged([m](auto&&, auto&&) { Listen(m); }); Listen(m); } catch (...) {} });
}
static void StopMusic() {   // the small Music record is kept, so a late event can never touch freed memory
    auto m = g->music; if (!m) return; g->music = nullptr; Drop(m); Deaf(m); try { Run(m->glow, false); Run(m->cGlow, false); } catch (...) {}
    RemovePropW(g->tray, L"MochaA"); RemovePropW(g->tray, L"MochaB");
    try { if (auto c = m->card) c.Hide(); m->tip.Stop(); m->timer.Stop(); m->beat.Stop(); if (m->mgr) { m->mgr.CurrentSessionChanged(m->tCur); m->mgr.SessionsChanged(m->tList); } m->mgr = nullptr; uint32_t i; if (m->root.Children().IndexOf(m->pill, i)) m->root.Children().RemoveAt(i); } catch (...) {}
}
static void Dress(Dock* d) {   // the glass parts with their lights
    d->glow = MakeGlow(kRadius - 1, true); d->lamp = MakeLamp(); { Grid both; both.Children().Append(d->lamp->host); both.Children().Append(d->glow->host); d->apps.Child().as<Border>().Child(both); d->under = both; }
    d->tGlow = MakeGlow(kRadius - 1, true); d->tray.Child().as<Border>().Child(d->tGlow->host);
    d->host.Children().Append(d->apps); d->host.Children().Append(d->tray);
}
static void Build(FrameworkElement const& frame) {
    auto bg = Find(frame, L"BackgroundControl"), rep = Find(frame, L"TaskbarFrameRepeater");
    if (!bg || !rep || VisualTreeHelper::GetChildrenCount(bg) < 1) return;
    auto host = VisualTreeHelper::GetChild(bg, 0).try_as<Panel>(); if (!host) return;
    auto d = new Dock; d->frame = frame; d->repeater = rep; d->host = host; d->apps = Pill(kRadius); d->tray = Pill(kRadius);
    d->border = VisualTreeHelper::GetParent(frame).try_as<FrameworkElement>();
    for (DependencyObject q = frame; q; q = VisualTreeHelper::GetParent(q)) if (auto e = q.try_as<ScrollViewer>()) d->scroller = e;
    if (!d->border || !d->scroller) { delete d; return; }
    d->oldS = d->scroller.Height(); d->oldB = d->border.Height(); d->oldVA = frame.VerticalAlignment(); d->oldM = frame.Margin();
    g->tray = FindWindowW(L"Shell_TrayWnd", nullptr); g->bridge = FindWindowExW(g->tray, nullptr, L"Windows.UI.Composition.DesktopWindowContentBridge", nullptr);
    if (GetWindowThreadProcessId(g->tray, nullptr) != GetCurrentThreadId()) { delete d; return; }
    frame.VerticalAlignment(VerticalAlignment::Bottom); frame.Margin({0, 0, 0, kFloat});
    SetWindowSubclass(g->tray, TraySub, 0x4D44, 0); if (g->bridge) SetWindowSubclass(g->bridge, BridgeSub, 0x4D44, 0);
    Settle(g->tray); Resize(g->bridge);
    for (auto name : {L"BackgroundFill", L"BackgroundStroke"})
        if (auto e = Find(host, name)) { d->hidden.push_back({e, e.Opacity()}); e.Opacity(0); }
    Dress(d);
    g->docks.push_back(d);
    d->layout = rep.LayoutUpdated([d](auto&&, auto&&) { try { Update(d); } catch (...) {} });
    d->moved = box_value(Input::PointerEventHandler([d](auto&&, Input::PointerRoutedEventArgs const& a) { try { auto p = a.GetCurrentPoint(d->repeater); Point(d, p.Position().X, !p.Properties().IsLeftButtonPressed(), p.Position().X >= d->cornerAt); } catch (...) {} }));
    d->gone = box_value(Input::PointerEventHandler([d](auto&&, auto&&) { try { Point(d, 0, false); } catch (...) {} }));
    frame.AddHandler(UIElement::PointerMovedEvent(), d->moved, true); frame.AddHandler(UIElement::PointerExitedEvent(), d->gone, true); frame.AddHandler(UIElement::PointerCanceledEvent(), d->gone, true);
    Update(d);
#ifndef MOCHA_CARD
    if (!g->notch && !g->music) try { g->notch = MakeNotch(); } catch (...) {}
#endif
    try { StartMusic(d); } catch (...) {}
#ifndef MOCHA_CARD
    if (g->notch) try { NotchStart(g->notch); Update(d); } catch (...) {}
#endif
}
static void Undo(Dock* d) {
    StopMusic();
#ifndef MOCHA_CARD
    NotchEnd(); try { if (d->corner) d->corner.Opacity(1); } catch (...) {}
#endif
    try { for (auto q : {d->glow, d->tGlow}) { Run(q, false); if (q->calm) q->calm.Stop(); } Light(d->lamp, false, {}, {}); } catch (...) {}
    CornerBack(d);
    try { Rest(d); d->frame.RemoveHandler(UIElement::PointerMovedEvent(), d->moved); d->frame.RemoveHandler(UIElement::PointerExitedEvent(), d->gone); d->frame.RemoveHandler(UIElement::PointerCanceledEvent(), d->gone); } catch (...) {}
    try { d->repeater.LayoutUpdated(d->layout); } catch (...) {}
    for (auto& i : d->items) try { for (auto& x : i.red) x.second.Scale({1, 1, 1}); for (auto& s : i.states) s.first.CurrentStateChanged(s.second); if (i.wait) Light(i.wait, false, {}, {}); if (i.dot) if (auto p = VisualTreeHelper::GetParent(i.dot).try_as<Panel>()) { uint32_t k; if (p.Children().IndexOf(i.dot, k)) p.Children().RemoveAt(k); } } catch (...) {}
    for (auto& i : d->items) try { if (i.back) i.back.Opacity(1); if (i.multi) i.multi.Opacity(1);
        if (i.clip) i.el.Clip(i.oldClip);
        if (i.mark) { i.mv.Scale({1, 1, 1}); i.mv.Properties().InsertVector3(L"Translation", {0, 0, 0}); i.mark.RadiusX(i.oldRX); i.mark.RadiusY(i.oldRY); }
        i.el.RenderTransform(i.oldT); if (i.icon) { i.icon.RenderTransformOrigin(i.oldIO); i.icon.RenderTransform(i.oldI); }
        if (auto im = i.icon ? i.icon.try_as<Image>() : nullptr; im && i.orig) for (auto& k : g->icons) if (im.Source() == k.second) { im.Source(i.orig); break; } } catch (...) {}
    try { d->frame.VerticalAlignment(d->oldVA); d->frame.Margin(d->oldM); d->scroller.Height(d->oldS); d->border.Height(d->oldB); } catch (...) {}
    KillTimer(g->tray, kSettle); RemoveWindowSubclass(g->tray, TraySub, 0x4D44); if (g->bridge) RemoveWindowSubclass(g->bridge, BridgeSub, 0x4D44);
    { RECT r; GetWindowRect(g->tray, &r); int bar = Px(g->tray, kBar), W = r.right - r.left, y = r.bottom - bar; MONITORINFO mi{sizeof(mi)}; GetMonitorInfoW(MonitorFromWindow(g->tray, MONITOR_DEFAULTTOPRIMARY), &mi);
      if (r.bottom > mi.rcMonitor.bottom) y = r.top; SetWindowPos(g->tray, nullptr, r.left, y, W, bar, SWP_NOZORDER | SWP_NOACTIVATE); if (g->bridge) SetWindowPos(g->bridge, nullptr, 0, 0, W, bar, SWP_NOZORDER | SWP_NOACTIVATE); }
    try { for (auto& h : d->hidden) h.first.Opacity(h.second); } catch (...) {}
    for (auto& b : {d->apps, d->tray}) try { uint32_t i; if (d->host.Children().IndexOf(b, i)) d->host.Children().RemoveAt(i); } catch (...) {}
    delete d;
}
static void OnUi(FrameworkElement const& f, Windows::UI::Core::DispatchedHandler const& h) {
    try { f.Dispatcher().RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, h).get(); } catch (...) {}
}
static void CALLBACK OnStop(void*, BOOLEAN) {
    try { init_apartment(); } catch (...) {}
    for (auto d : g->docks) { auto f = d->frame; OnUi(f, [d] { Undo(d); }); }
    UnregisterWait(g->wait); CloseHandle(g->stop);
    g->docks.clear(); delete g; g = nullptr;
}
struct Watch : implements<Watch, IVisualTreeServiceCallback2, non_agile> {
    com_ptr<IXamlDiagnostics> diag;
    HRESULT __stdcall OnVisualTreeChange(ParentChildRelation, VisualElement el, VisualMutationType t) noexcept override {
        try {
            if (t == Add && el.Type && !wcscmp(el.Type, L"Taskbar.TaskbarFrame")) {
                Windows::Foundation::IInspectable i{nullptr};
                check_hresult(diag->GetIInspectableFromHandle(el.Handle, reinterpret_cast<::IInspectable**>(put_abi(i))));
                if (auto f = i.try_as<FrameworkElement>()) g->found.push_back(f);
            }
        } catch (...) {}
        return S_OK;
    }
    HRESULT __stdcall OnElementStateChanged(InstanceHandle, VisualElementState, LPCWSTR) noexcept override { return S_OK; }
};
static DWORD WINAPI Attach(void* p) {
    com_ptr<Watch> w; w.attach(static_cast<Watch*>(p));
    try { init_apartment(); } catch (...) {}
    try {
        auto s = w->diag.as<IVisualTreeService3>();
        // Windows allows one listener per program, and the glass part keeps that place in Explorer: the dock must come in before the glass.
        // So the dock cannot be swapped or switched on again while the taskbar runs, only after the taskbar has restarted.
        s->AdviseVisualTreeChange(w.get());     // replays the current tree once
        s->UnadviseVisualTreeChange(w.get());   // then stop listening: no ongoing cost
        if (g_read) SetEvent(g_read);   // only now may the glass listen: this Unadvise would switch its listening off too
        for (auto& f : g->found) OnUi(f, [f] { try { Build(f); } catch (...) {} });
        g->found.clear();
        if (g->docks.empty()) { CloseHandle(g->stop); delete g; g = nullptr; return 1; }
        RegisterWaitForSingleObject(&g->wait, g->stop, OnStop, nullptr, INFINITE, WT_EXECUTEONLYONCE);
    } catch (...) {}
    return 0;
}
struct Tap : implements<Tap, IObjectWithSite, non_agile> {
    com_ptr<IUnknown> site;
    HRESULT __stdcall SetSite(IUnknown* s) noexcept override {
        try {
            site.copy_from(s);
            if (s && !g) {
                g = new State; if (!g_read) g_read = CreateEventW(nullptr, TRUE, FALSE, MOCHADOCK_READ_EVENT); ResetEvent(g_read); g->stop = CreateEventW(nullptr, TRUE, FALSE, MOCHADOCK_STOP_EVENT);
                auto w = make_self<Watch>(); w->diag = site.as<IXamlDiagnostics>();
                CloseHandle(CreateThread(nullptr, 0, Attach, w.detach(), 0, nullptr));
            }
        } catch (...) { return to_hresult(); }
        return S_OK;
    }
    HRESULT __stdcall GetSite(REFIID r, void** v) noexcept override { return site ? site->QueryInterface(r, v) : E_FAIL; }
};
struct Factory : implements<Factory, IClassFactory> {
    HRESULT __stdcall CreateInstance(IUnknown* o, REFIID r, void** v) noexcept override {
        *v = nullptr; if (o) return CLASS_E_NOAGGREGATION;
        try { return make<Tap>().as(r, v); } catch (...) { return to_hresult(); }
    }
    HRESULT __stdcall LockServer(BOOL) noexcept override { return S_OK; }
};
STDAPI DllGetClassObject(REFCLSID c, REFIID r, void** v) {
    *v = nullptr; if (c != CLSID_MochaDock) return CLASS_E_CLASSNOTAVAILABLE;
    try { return make<Factory>().as(r, v); } catch (...) { return to_hresult(); }
}
STDAPI DllCanUnloadNow() { return S_FALSE; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void*) { if (r == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
