// MochaPeek: the small window previews above the dock as a list on glass. A little picture, the window's name and its state, one under the other, with the song's light round the edge.
// Only moves and dresses the parts Windows already has. The glass part hands over every preview; each change remembers how to go back.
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
#include <winrt/Windows.UI.Xaml.Markup.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <string>
#include <vector>
#include "common.h"
using namespace winrt;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Media;
#pragma warning(disable: 4505)
#include "glass_look.h"
#include "glow.h"
using Any = Windows::Foundation::IInspectable;
static constexpr double kPicW = 92, kPicH = 54, kIn = 7, kWide = 312, kRowGap = 4, kRound = 18, kPadding = 8;
using Back = std::vector<std::function<void()>>;
struct Row { weak_ref<FrameworkElement> view; TextBlock name{nullptr}, state{nullptr}; Back back; };   // goes away together with its preview, so nothing piles up
struct State { Back back; Back* to = &back; std::vector<Row> rows; Glow* glow = nullptr; FrameworkElement frame{nullptr}; XamlRoot root{nullptr}; event_token changed{}; };
static State* g = nullptr;
#ifdef MOCHA_TEST
static FILE* g_log;
#endif

static FrameworkElement Find(DependencyObject const& o, wchar_t const* name) { for (int i = 0, n = VisualTreeHelper::GetChildrenCount(o); i < n; i++) { auto c = VisualTreeHelper::GetChild(o, i); if (auto e = c.try_as<FrameworkElement>(); e && e.Name() == name) return e; if (auto r = Find(c, name)) return r; } return nullptr; }
static void Put(DependencyObject const& o, DependencyProperty const& p, Any const& v) {   // set, and remember what was set there before
    auto old = o.ReadLocalValue(p); DependencyObject firm{nullptr}; if (!o.try_as<UIElement>()) firm = o;   // rows and columns lose their weak reference at once
    g->to->push_back([w = make_weak(o), firm, p, old] { if (auto x = firm ? firm : w.get()) { if (old == DependencyProperty::UnsetValue()) x.ClearValue(p); else x.SetValue(p, old); } }); o.SetValue(p, v);
}
static void Join(Panel const& p, UIElement const& e) { p.Children().Append(e); g->to->push_back([w = make_weak(p), e] { if (auto x = w.get()) { uint32_t i; if (x.Children().IndexOf(e, i)) x.Children().RemoveAt(i); } }); }
static void Undo(Back& b) { for (auto i = b.rbegin(); i != b.rend(); ++i) try { (*i)(); } catch (...) {} b.clear(); }
static void Keep(FrameworkElement const& v, TextBlock const& name, TextBlock const& state, Back&& b) { g->rows.push_back({make_weak(v), name, state, std::move(b)}); }
static hstring Now(hstring const& name) {   // in use, open or minimised: by the window that carries this name
    struct Q { wchar_t const* n; int seen, mini; bool front; } q{name.c_str(), 0, 0, false}; if (name.empty()) return L"";
    EnumWindows([](HWND h, LPARAM l) -> BOOL { auto& q = *reinterpret_cast<Q*>(l); if (!IsWindowVisible(h)) return TRUE; wchar_t t[512]; if (GetWindowTextW(h, t, 512) && !wcscmp(t, q.n)) { q.seen++; q.mini += IsIconic(h) != 0; q.front |= h == GetForegroundWindow(); } return TRUE; }, reinterpret_cast<LPARAM>(&q));
    return q.front ? L"in use" : q.seen && q.mini == q.seen ? L"minimised" : L"open";
}
static void Light() {   // the dock leaves the song's two colours on the taskbar window while music plays
    if (!g || !g->glow) return; HWND bar = FindWindowW(L"Shell_TrayWnd", nullptr); auto a = ULONG_PTR(GetPropW(bar, L"MochaA")), b = ULONG_PTR(GetPropW(bar, L"MochaB")); bool on = a && g->root && g->root.IsHostVisible();
#ifdef MOCHA_TEST
    a = 0xFFC8783C; b = 0xFF4678C8; on = true;
#endif
    auto c = [](ULONG_PTR v) -> Windows::UI::Color { return {uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)}; }; if (on) Tint(g->glow, c(a), c(b)); Run(g->glow, on);
}
static void Tell() { std::erase_if(g->rows, [](Row& r) { return !r.view.get(); }); for (auto& r : g->rows) if (r.name) { auto s = Now(r.name.Text()); if (r.state.Text() != s) r.state.Text(s); } }
static void Fit(FrameworkElement const& box, FrameworkElement const& pic) {   // Windows sizes the picture; it is shown smaller, in the middle of its place
    double w = pic.Width(), h = pic.Height(), bw = box.Width(), bh = box.Height(); if (!(w > 1 && h > 1 && bw > 1 && bh > 1)) return; double z = min(kPicW / w, kPicH / h), W = max(bw, w + 16), H = bh + 8;
    auto grid = VisualTreeHelper::GetParent(box).as<FrameworkElement>(); auto t = grid.RenderTransform().try_as<CompositeTransform>(); if (!t) return; if (grid.Width() != W) grid.Width(W); if (grid.Height() != H) grid.Height(H); Thickness m{kIn, kIn, kPicW - W, kPicH - H}, o = grid.Margin(); if (std::abs(o.Right - m.Right) > .5 || std::abs(o.Bottom - m.Bottom) > .5 || o.Left != m.Left) grid.Margin(m);
    t.ScaleX(z); t.ScaleY(z); t.TranslateX((kPicW - W * z) / 2); t.TranslateY((kPicH - bh * z) / 2);
}
static void DressIn(FrameworkElement const& view, TextBlock& name, TextBlock& st) {
    if (!VisualTreeHelper::GetChildrenCount(view)) return;
    auto grid = VisualTreeHelper::GetChild(view, 0).try_as<Grid>(); auto label = Find(view, L"DisplayNameTextBlock"); name = label ? label.try_as<TextBlock>() : nullptr; auto box = Find(view, L"ThumbnailVisualHostWrapper"), pic = Find(view, L"ThumbnailVisualHost"), all = Find(view, L"DetailedViewGrid"), icon = Find(view, L"IconsRepeater"), shut = Find(view, L"CloseButton"), back = Find(view, L"BackgroundBorder");
    if (!grid || !name || !box || !pic || !all || grid.RowDefinitions().Size() != 2 || grid.ColumnDefinitions().Size() != 3) throw hresult_not_implemented();   // built differently: this one stays as Windows made it
    Put(view, FrameworkElement::MaxWidthProperty(), box_value(kWide)); Put(view, FrameworkElement::WidthProperty(), box_value(kWide)); Put(view, FrameworkElement::HeightProperty(), box_value(kPicH + 2 * kIn));
    for (int i = 0; i < 2; i++) Put(grid.RowDefinitions().GetAt(i), RowDefinition::HeightProperty(), box_value(GridLengthHelper::FromValueAndType(1, GridUnitType::Star))); Put(grid.ColumnDefinitions().GetAt(2), ColumnDefinition::WidthProperty(), box_value(GridLengthHelper::FromPixels(40)));
    auto cell = [](FrameworkElement const& e, int c, int r, int cs, int rs) { Put(e, Grid::ColumnProperty(), box_value(c)); Put(e, Grid::RowProperty(), box_value(r)); Put(e, Grid::ColumnSpanProperty(), box_value(cs)); Put(e, Grid::RowSpanProperty(), box_value(rs)); };
    if (icon) Put(icon, UIElement::VisibilityProperty(), box_value(Visibility::Collapsed)); if (back) Put(back, Border::CornerRadiusProperty(), box_value(CornerRadius{12, 12, 12, 12})); if (shut) { cell(shut, 2, 0, 1, 2); Put(shut, FrameworkElement::VerticalAlignmentProperty(), box_value(VerticalAlignment::Center)); Put(shut, Control::CornerRadiusProperty(), box_value(CornerRadius{10, 10, 10, 10})); }
    cell(all, 0, 0, 1, 2); Put(all, FrameworkElement::HorizontalAlignmentProperty(), box_value(HorizontalAlignment::Left)); Put(all, FrameworkElement::VerticalAlignmentProperty(), box_value(VerticalAlignment::Top)); Put(all, FrameworkElement::MarginProperty(), box_value(Thickness{})); Put(all, FrameworkElement::WidthProperty(), box_value(std::numeric_limits<double>::quiet_NaN())); Put(all, FrameworkElement::HeightProperty(), box_value(std::numeric_limits<double>::quiet_NaN())); Put(all, UIElement::RenderTransformProperty(), CompositeTransform()); Put(all, UIElement::RenderTransformOriginProperty(), box_value(Windows::Foundation::Point{0, 0}));
    for (auto const& c : all.as<Panel>().Children()) if (c != box) Put(c, UIElement::VisibilityProperty(), box_value(Visibility::Collapsed));   // the player buttons some apps add: the music player beside the dock has them
    cell(name, 1, 0, 1, 1); Put(name, FrameworkElement::VerticalAlignmentProperty(), box_value(VerticalAlignment::Bottom)); Put(name, FrameworkElement::MarginProperty(), box_value(Thickness{kIn + 5, 0, 0, 0})); Put(name, TextBlock::FontWeightProperty(), box_value(Windows::UI::Text::FontWeight{600})); Put(name, TextBlock::FontSizeProperty(), box_value(13.5));
    st = TextBlock(); st.FontSize(12); st.Foreground(SolidColorBrush(Windows::UI::Color{0xFF, 0xA9, 0xB8, 0xCC})); st.Margin({kIn + 5, 0, 0, 0}); st.IsHitTestVisible(false); Grid::SetColumn(st, 1); Grid::SetRow(st, 1); Join(grid, st);
    auto b = make_weak(box), p = make_weak(pic); auto fit = [b, p](auto&&, auto&&) { try { auto x = b.get(), y = p.get(); if (g && x && y) Fit(x, y); } catch (...) {} };
    for (auto& e : {box, pic}) { auto t1 = e.RegisterPropertyChangedCallback(FrameworkElement::WidthProperty(), fit), t2 = e.RegisterPropertyChangedCallback(FrameworkElement::HeightProperty(), fit); g->to->push_back([w = make_weak(e), t1, t2] { if (auto x = w.get()) { x.UnregisterPropertyChangedCallback(FrameworkElement::WidthProperty(), t1); x.UnregisterPropertyChangedCallback(FrameworkElement::HeightProperty(), t2); } }); }
    auto t3 = name.RegisterPropertyChangedCallback(TextBlock::TextProperty(), [](auto&&, auto&&) { try { if (g) Tell(); } catch (...) {} }); g->to->push_back([w = make_weak(name), t3] { if (auto x = w.get()) x.UnregisterPropertyChangedCallback(TextBlock::TextProperty(), t3); });
    Fit(box, pic);
}
static void Dress(FrameworkElement const& view) {
    for (auto& r : g->rows) if (r.view.get() == view) return; if (!VisualTreeHelper::GetChildrenCount(view)) return; Back b; TextBlock name{nullptr}, st{nullptr}; g->to = &b;
    try { DressIn(view, name, st); } catch (...) { Undo(b); name = nullptr; st = nullptr;
#ifdef MOCHA_TEST
        fprintf(g_log, "FAIL: a row could not be dressed: %ls\n", to_message().c_str()); fflush(g_log);
#endif
    } g->to = &g->back; Keep(view, name, st, std::move(b)); Tell();   // kept also when it failed, so it is tried only once
}
static void Shell(FrameworkElement const& frame) {   // the glass, the light, and one row under the other
    if (!g->glow) { auto edge = Find(frame, L"HoverFlyoutBackground").try_as<Border>(); auto fill = Find(frame, L"HoverFlyoutBackgroundControl"); auto host = fill && VisualTreeHelper::GetChildrenCount(fill) ? VisualTreeHelper::GetChild(fill, 0).try_as<Panel>() : nullptr; auto in = Find(frame, L"HoverFlyoutContent"); if (!edge || !host || !in) return;
        CornerRadius r{kRound, kRound, kRound, kRound}, r1{kRound - 1, kRound - 1, kRound - 1, kRound - 1}; for (auto n : {L"BackgroundFill", L"BackgroundStroke"}) if (auto e = Find(host, n)) Put(e, UIElement::OpacityProperty(), box_value(0.));
        Put(edge, Border::BackgroundProperty(), make<Glass>(Hosting::ElementCompositionPreview::GetElementVisual(edge).Compositor())); Put(edge, Border::BorderBrushProperty(), Rim()); Put(edge, Border::BorderThicknessProperty(), box_value(Thickness{1, 1, 1, 1})); Put(edge, Border::CornerRadiusProperty(), box_value(r));
        Put(in, FrameworkElement::MarginProperty(), box_value(Thickness{kPadding, kPadding, kPadding, kPadding})); Border shine; shine.Background(Shine()); shine.CornerRadius(r1); shine.IsHitTestVisible(false); Join(host, shine);
        glow::Fill = .26f; glow::Wide = 120; g->glow = MakeGlow(kRound - 1, true); Join(host, g->glow->host); g->frame = frame; }
    if (!g->root) if (auto x = frame.XamlRoot()) { g->root = x; g->changed = x.Changed([](auto&&, auto&&) { try { if (g) { Light(); if (g->root.IsHostVisible()) Tell(); } } catch (...) {} }); }
    auto rep = Find(frame, L"TaskItemThumbnailListRepeater"); if (!rep) return;
    for (auto& r : g->rows) if (r.view.get() == rep) return; Back b; g->to = &b; try {
        if (auto s = rep.try_as<StackPanel>()) Put(s, StackPanel::OrientationProperty(), box_value(Orientation::Vertical));   // only in my test window
        else { auto st = Markup::XamlReader::Load(L"<Style xmlns=\"http://schemas.microsoft.com/winfx/2006/xaml/presentation\" xmlns:m=\"using:Microsoft.UI.Xaml.Controls\" TargetType=\"m:ItemsRepeater\"><Setter Property=\"Layout\"><Setter.Value><m:StackLayout Orientation=\"Vertical\" Spacing=\"4\"/></Setter.Value></Setter></Style>").as<Windows::UI::Xaml::Style>();
            auto set = st.Setters().GetAt(0).as<Setter>(); Put(rep, set.Property(), set.Value()); } } catch (...) { Undo(b); } g->to = &g->back; Keep(rep, nullptr, nullptr, std::move(b));
}
extern "C" void __stdcall PeekOff() {
    auto q = g; if (!q) return; try { if (q->root) q->root.Changed(q->changed); } catch (...) {} try { if (q->glow) { Run(q->glow, false); if (q->glow->calm) q->glow->calm.Stop(); } } catch (...) {}
    for (auto& r : q->rows) Undo(r.back); Undo(q->back); g = nullptr; delete q;
}
extern "C" void __stdcall PeekAdd(void* p) {
    try { FrameworkElement e{nullptr}; copy_from_abi(e, p); if (!e) return; if (!g) g = new State; FrameworkElement view{nullptr}, frame{nullptr};
        for (DependencyObject q = e; q; q = VisualTreeHelper::GetParent(q)) if (auto x = q.try_as<FrameworkElement>()) { auto n = get_class_name(x);
#ifdef MOCHA_TEST
            if (x.Name() == L"TestView") n = L"Taskbar.TaskItemThumbnailView"; if (x.Name() == L"TestFrame") n = L"Taskbar.FlyoutFrame";
#endif
            if (n == L"Taskbar.TaskItemThumbnailView") view = x; if (n == L"Taskbar.FlyoutFrame") frame = x; }
        if (frame && g->frame && g->frame != frame) { PeekOff(); g = new State; }   // Windows made a new preview window
        if (view) Dress(view); if (frame) { Shell(frame); Light(); } }
#ifdef MOCHA_TEST
    catch (hresult_error const& e) { fprintf(g_log, "FAIL: %08X %ls (after %zu changes)\n", unsigned(e.code()), e.message().c_str(), g ? g->back.size() : 0); fflush(g_log); }
#endif
    catch (...) {}
}
#ifndef MOCHA_TEST
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void*) { if (r == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
#endif
