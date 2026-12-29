// MochaStart: the look of the Start menu. Greeting, search, pinned apps, a thin line, then every app in one grid; the dock's glow round the edge while music plays.
// Smaller, and lifted above the dock. Only changes parts Windows already has, keeps their old values and puts them back when switched off. Nothing runs while the menu is closed.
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
#include <winrt/Windows.UI.Xaml.Data.h>
#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include <algorithm>
#include <chrono>
#include <cmath>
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
#include "tone.h"
namespace mc = Windows::Media::Control;
using Any = Windows::Foundation::IInspectable;
static constexpr double kMenuScale = 0.82, kLiftMenu = 18;
static constexpr double kRound = 24, kHello = 82, kSide = 38, kTall = 698;   // corners; room for the greeting above the search box; one straight left and right edge; height that ends on a whole row (sizes before scaling)
static constexpr wchar_t kFavourite[] = L"ytm-rs.exe";            // Aeri: its song decides the colours whenever it plays, like in the dock
struct Old { weak_ref<DependencyObject> o; DependencyProperty p{nullptr}; Any v{nullptr}; Data::Binding b{nullptr}; };
struct Flat { weak_ref<ItemsControl> list; Any source{nullptr}; Windows::Foundation::Collections::IObservableVector<Any> all{nullptr}; std::vector<GroupStyle> heads; };
struct State { FrameworkElement root{nullptr}; HANDLE stop = nullptr, found = nullptr; bool on = false; std::vector<Old> old; std::vector<std::pair<Panel, UIElement>> added;
    StackPanel hello{nullptr}; TextBlock hi{nullptr}, day{nullptr}; Glow* glow = nullptr; Brush box{nullptr}; Flat flat; Window win{nullptr}; event_token seen{}; DispatcherTimer beat{nullptr}; mc::GlobalSystemMediaTransportControlsSessionManager mgr{nullptr}; hstring song; bool busy = false; };
static State* g = nullptr;

static FrameworkElement Find(DependencyObject const& r, wchar_t const* name) {
    if (!r) return nullptr; int n = VisualTreeHelper::GetChildrenCount(r);
    for (int i = 0; i < n; i++) { auto c = VisualTreeHelper::GetChild(r, i); if (auto e = c.try_as<FrameworkElement>(); e && e.Name() == name) return e; if (auto q = Find(c, name)) return q; }
    return nullptr;
}
static void Put(DependencyObject const& o, DependencyProperty const& p, Any const& v) {   // change a value, remembering the first one
    if (!o) return; bool known = false; for (auto& x : g->old) if (x.p == p && x.o.get() == o) known = true;
    if (!known) { Old x{make_weak(o), p, o.ReadLocalValue(p)}; if (auto e = x.v.try_as<Data::BindingExpression>()) x.b = e.ParentBinding(); g->old.push_back(x); }
    o.SetValue(p, v);
}
static void Hide(FrameworkElement const& e) { if (e) Put(e, UIElement::VisibilityProperty(), box_value(Visibility::Collapsed)); }
static void Join(Panel const& p, UIElement const& e) { p.Children().Append(e); g->added.push_back({p, e}); }
static bool Have(wchar_t const* name) { for (auto& [p, e] : g->added) if (auto f = e.try_as<FrameworkElement>(); f && f.Name() == name) return true; return false; }

// Windows starts a new row for every letter. The same apps in one plain list fill the rows.
static void OneGrid(FrameworkElement const& e) {
    auto list = e.try_as<ItemsControl>(); if (!list) return; auto& f = g->flat; auto now = list.ItemsSource(); if (f.all && now != f.all) { f.source = nullptr; f.all = nullptr; f.heads.clear(); }   // Windows gave it a new list
    auto view = (f.all ? f.source : now).try_as<Data::ICollectionView>(); auto groups = view ? view.CollectionGroups() : nullptr; if (!groups || !groups.Size()) return;
    std::vector<Any> all; for (auto const& x : groups) if (auto q = x.try_as<Data::ICollectionViewGroup>()) if (auto items = q.GroupItems()) for (auto const& i : items) all.push_back(i); if (all.empty()) return;
    if (f.all) { bool same = f.all.Size() == all.size(); for (uint32_t i = 0; same && i < all.size(); i++) same = f.all.GetAt(i) == all[i]; if (!same) f.all.ReplaceAll(all); return; }   // an app came or went
    f.list = make_weak(list); f.source = now; f.all = single_threaded_observable_vector(std::move(all)); for (auto const& h : list.GroupStyle()) f.heads.push_back(h);
    list.ItemsSource(f.all); list.GroupStyle().Clear();
}
static void Hello() {
    if (!g->hi) return; SYSTEMTIME t; GetLocalTime(&t); std::wstring s = t.wHour >= 4 && t.wHour < 12 ? L"Good morning" : t.wHour >= 12 && t.wHour < 17 ? L"Good afternoon" : L"Good evening";
    if (auto n = Find(g->root, L"UserTileNameText").try_as<TextBlock>()) { std::wstring w(n.Text()); w = w.substr(0, w.find(L' ')); if (w.size() > 1 && std::all_of(w.begin(), w.end(), iswupper)) CharLowerBuffW(w.data() + 1, DWORD(w.size() - 1)); if (w.size() > 1) s += L", " + w; }
    wchar_t d[80] = L""; GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &t, L"dddd, d MMMM", d, 80, nullptr); g->hi.Text(s); g->day.Text(d);
}
static TextBlock Words(double size, Windows::UI::Color c, bool strong) { TextBlock t; t.FontSize(size); t.Foreground(SolidColorBrush(c)); if (strong) t.FontWeight(Windows::UI::Text::FontWeights::SemiBold()); t.TextTrimming(TextTrimming::CharacterEllipsis); t.MaxLines(1); return t; }
static bool Dress() {   // every part is set again on each opening: Windows builds some of them late or anew. True once all are there
    auto r = g->root; auto menu = Find(r, L"MainMenu").try_as<Grid>(), main = Find(r, L"MainContent").try_as<Grid>(); auto glass = Find(r, L"AcrylicBorder").try_as<Border>(); auto search = Find(r, L"SearchBoxToggleButton"); if (!menu || !main || !glass || !search) return false;
    auto round = [](double x) { return box_value(CornerRadius{x, x, x, x}); };
    Put(glass, Border::CornerRadiusProperty(), round(kRound)); if (auto in = glass.Child().try_as<Border>()) Put(in, Border::CornerRadiusProperty(), round(kRound - 1)); if (auto s = Find(r, L"StartDropShadow").try_as<Border>()) Put(s, Border::CornerRadiusProperty(), round(kRound));
    if (auto o = Find(r, L"AcrylicOverlay")) Put(o, UIElement::OpacityProperty(), box_value(0.0));   // one piece of glass, no darker strips
    if (!g->hello && main.RowDefinitions().Size() > 1) {
        auto bar = VisualTreeHelper::GetParent(search).try_as<FrameworkElement>(); auto row = main.RowDefinitions().GetAt(0); constexpr double h = 64;
        Put(row, RowDefinition::HeightProperty(), box_value(GridLengthHelper::FromPixels(h + kHello))); Put(bar, FrameworkElement::HeightProperty(), box_value(h)); Put(bar, FrameworkElement::VerticalAlignmentProperty(), box_value(VerticalAlignment::Bottom)); Put(bar, FrameworkElement::MarginProperty(), box_value(Thickness{kSide, 0, kSide - 4, 0})); Put(r, FrameworkElement::HeightProperty(), box_value(kTall));
        StackPanel p; p.Name(L"MochaHello"); p.Margin({kSide, 24, kSide, 0}); p.VerticalAlignment(VerticalAlignment::Top); p.IsHitTestVisible(false); g->hi = Words(26, {0xFF, 0xF1, 0xF4, 0xF9}, true); g->day = Words(15, {0xFF, 0xA9, 0xB8, 0xCC}, false); p.Children().Append(g->hi); p.Children().Append(g->day); g->hello = p; Join(main, p); }
    if (auto n = Find(r, L"NavPanePlaceholder")) Put(n, FrameworkElement::MarginProperty(), box_value(Thickness{kSide - 11, 0, kSide - 12, 0}));
    if (auto m = Find(r, L"StartFolderModal")) if (auto box = Find(m, L"Root")) for (int i = 0; i < VisualTreeHelper::GetChildrenCount(box); i++) if (auto b = VisualTreeHelper::GetChild(box, i).try_as<Border>()) {   // the box of an opened folder
        if (!g->box) g->box = make<Glass>(Hosting::ElementCompositionPreview::GetElementVisual(b).Compositor()); if (b.Background() != g->box) Put(b, Border::BackgroundProperty(), g->box); Put(b, Border::CornerRadiusProperty(), round(20)); Put(b, Border::BorderBrushProperty(), Rim()); Put(b, Border::BorderThicknessProperty(), box_value(Thickness{1, 1, 1, 1})); break; }
    if (auto t = Find(search, L"PlaceholderText").try_as<TextBlock>()) Put(t, TextBlock::TextProperty(), box_value(L"Search"));
    if (!g->glow) { glow::Fill = .12f; glow::Wide = 190; glow::Layer = true; g->glow = MakeGlow(kRound); g->glow->host.Name(L"MochaGlow"); Grid::SetRowSpan(g->glow->host, 99); Grid::SetColumnSpan(g->glow->host, 99); Join(menu, g->glow->host); }
    Hello(); auto head = Find(r, L"TopLevelHeader"), all = Find(r, L"AllListHeading"); if (!head || !all) return false;
    Hide(Find(head, L"PinnedListHeaderGrid")); Hide(Find(all, L"AllListHeadingText")); Hide(Find(all, L"ViewSelectionButton"));
    Put(all, FrameworkElement::MarginProperty(), box_value(Thickness{0, 4, 0, 6})); Put(all, FrameworkElement::HeightProperty(), box_value(15.0));
    if (!Have(L"MochaLine")) { Shapes::Rectangle l; l.Name(L"MochaLine"); l.Height(1); l.Margin({kSide, 0, kSide, 0}); l.VerticalAlignment(VerticalAlignment::Center); l.IsHitTestVisible(false); l.Fill(SolidColorBrush(Windows::UI::Color{0x26, 0xDC, 0xE6, 0xF5})); Grid::SetColumnSpan(l, 99); Join(all.as<Panel>(), l); }
    if (auto e = Find(r, L"AllAppsGrid")) OneGrid(e); return true;
}

// ---- music: looked at when the menu opens and every 1.5 s while it is open, never while it is closed ----
static bool Plays(mc::GlobalSystemMediaTransportControlsSession const& s) { auto i = s ? s.GetPlaybackInfo() : nullptr; return i && i.PlaybackStatus() == mc::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing; }
static fire_and_forget Listen() {   // q: this run's own record, also when the look is switched off (and on again) while an answer is on its way
    auto q = g; if (!q) co_return;
    if (!q->on || q->busy || !q->glow) co_return; q->busy = true;
    try {
        if (!q->mgr) q->mgr = co_await mc::GlobalSystemMediaTransportControlsSessionManager::RequestAsync(); mc::GlobalSystemMediaTransportControlsSession s{nullptr};
        if (q->on && q->mgr) for (auto const& x : q->mgr.GetSessions()) if (Plays(x)) { if (!_wcsicmp(x.SourceAppUserModelId().c_str(), kFavourite)) { s = x; break; } if (!s) s = x; }
        if (!s) { if (q->on) Run(q->glow, false); q->busy = false; co_return; }
        auto p = co_await s.TryGetMediaPropertiesAsync(); hstring song = p ? s.SourceAppUserModelId() + L"|" + p.Title() + L"|" + p.Artist() : L""; Windows::UI::Color a{}, b{};
        if (q->on && p && song != q->song) {
            bool got = false; if (auto th = p.Thumbnail()) { namespace im = Windows::Graphics::Imaging; auto str = co_await th.OpenReadAsync(); auto dec = co_await im::BitmapDecoder::CreateAsync(str); im::BitmapTransform tf; tf.ScaledWidth(32); tf.ScaledHeight(32); tf.InterpolationMode(im::BitmapInterpolationMode::Fant);
                auto px = co_await dec.GetPixelDataAsync(im::BitmapPixelFormat::Bgra8, im::BitmapAlphaMode::Ignore, tf, im::ExifOrientationMode::IgnoreExifOrientation, im::ColorManagementMode::DoNotColorManage); auto raw = px.DetachPixelData(); a = Tone(raw.data(), raw.size(), &b); got = true; }
            if (q->on) { Tint(q->glow, a, b); if (got) q->song = song; } }   // no cover yet: silver, and look again
        if (q->on && q->win.Visible()) Run(q->glow, true);
    } catch (...) {}
    q->busy = false;
}
static void Opened(bool open) {
    if (!g || !g->on) return; if (!open) { g->beat.Stop(); if (g->glow) Run(g->glow, false); return; }
    try { Dress(); } catch (...) {} Listen(); g->beat.Start();
}
static void Begin() {
    CompositeTransform t; t.ScaleX(kMenuScale); t.ScaleY(kMenuScale); t.TranslateY(-kLiftMenu); Put(g->root, UIElement::RenderTransformOriginProperty(), box_value(Windows::Foundation::Point{.5f, 1.f})); Put(g->root, UIElement::RenderTransformProperty(), t); g->on = true;
    g->beat = DispatcherTimer(); g->beat.Interval(std::chrono::milliseconds(1500)); g->beat.Tick([](auto&&, auto&&) { if (!g || !g->on) return; try { Dress(); } catch (...) {} Listen(); });
    g->win = Window::Current(); g->seen = g->win.VisibilityChanged([](auto&&, Windows::UI::Core::VisibilityChangedEventArgs const& a) { try { Opened(a.Visible()); } catch (...) {} });
    try { Dress(); } catch (...) {} if (g->win.Visible()) Opened(true);
}
static void End() {
    g->on = false; g->beat.Stop(); g->win.VisibilityChanged(g->seen); if (g->glow) Run(g->glow, false);
    if (auto l = g->flat.list.get(); l && g->flat.all && l.ItemsSource() == g->flat.all) { for (auto& h : g->flat.heads) l.GroupStyle().Append(h); l.ItemsSource(g->flat.source); }
    for (auto& [p, e] : g->added) { uint32_t i; if (p.Children().IndexOf(e, i)) p.Children().RemoveAt(i); }
    for (auto x = g->old.rbegin(); x != g->old.rend(); ++x) if (auto o = x->o.get()) try { if (x->b) Data::BindingOperations::SetBinding(o, x->p, x->b); else if (x->v == DependencyProperty::UnsetValue()) o.ClearValue(x->p); else o.SetValue(x->p, x->v); } catch (...) {}
    g->added.clear(); g->old.clear(); g->flat = {}; g->hello = nullptr; g->box = nullptr; g->hi = g->day = nullptr; g->root = nullptr;
}
struct Watch : implements<Watch, IVisualTreeServiceCallback2, non_agile> {
    com_ptr<IXamlDiagnostics> diag;
    HRESULT __stdcall OnVisualTreeChange(ParentChildRelation, VisualElement el, VisualMutationType t) noexcept override {
        try { if (t == Add && g && !g->root && el.Name && !wcscmp(el.Name, L"FrameRoot")) {
            Any i{nullptr}; check_hresult(diag->GetIInspectableFromHandle(el.Handle, reinterpret_cast<::IInspectable**>(put_abi(i))));
            if (auto f = i.try_as<FrameworkElement>()) { g->root = f; SetEvent(g->found); } } } catch (...) {}
        return S_OK;
    }
    HRESULT __stdcall OnElementStateChanged(InstanceHandle, VisualElementState, LPCWSTR) noexcept override { return S_OK; }
};
static DWORD WINAPI Attach(void* p) {
    com_ptr<Watch> w; w.attach(static_cast<Watch*>(p)); try { init_apartment(); } catch (...) {}
    try {
        auto s = w->diag.as<IVisualTreeService3>(); check_hresult(s->AdviseVisualTreeChange(w.get()));
        HANDLE e[] = {g->found, g->stop}; DWORD r = WaitForMultipleObjects(2, e, FALSE, INFINITE);   // Start may not be built until first opened
        s->UnadviseVisualTreeChange(w.get());
        if (r == WAIT_OBJECT_0) { auto d = g->root.Dispatcher(); auto ui = [&](void (*f)()) { try { d.RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, [f] { try { f(); } catch (...) {} }).get(); } catch (...) {} };
            ui(Begin); WaitForSingleObject(g->stop, INFINITE); ui(End); }
    } catch (...) {}
    CloseHandle(g->found); auto done = g->stop; g = nullptr; CloseHandle(done); return 0;   // the small record is kept: a late answer may still look at it. Ready to be switched on again
}
struct Tap : implements<Tap, IObjectWithSite, non_agile> {
    com_ptr<IUnknown> site;
    HRESULT __stdcall SetSite(IUnknown* s) noexcept override {
        try {
            site.copy_from(s);
            if (s && !g) {
                g = new State; g->stop = CreateEventW(nullptr, TRUE, FALSE, MOCHADOCK_START_STOP_EVENT); g->found = CreateEventW(nullptr, TRUE, FALSE, nullptr);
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
