// The glass behind a right-click menu or a small old window (made from filesglass.cpp): a thin sheet directly behind it that shows a blurred, tinted view of whatever lies further back.
// The window itself is made see-through; the sheet follows it when it moves, is sized, minimised or closed.
// Same blur and colour recipe as the taskbar and the card (glass_look.h). Runs on the window's own thread.
#include <windows.h>
#include <unknwn.h>
#include <dwmapi.h>
#include <commctrl.h>
#include <DispatcherQueue.h>
#include <windows.ui.composition.interop.h>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Composition.Desktop.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.Graphics.Effects.h>
#include <windows.graphics.effects.interop.h>
using namespace winrt;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Media;
#pragma warning(disable: 4505)
#include "glass_look_menu.h"
namespace uic = Windows::UI::Composition;
namespace {
struct Sheet { HWND of, h; int backdrop = 0, checks = 0; bool clear = false, keyed = false; uic::Compositor c{nullptr}; uic::Desktop::DesktopWindowTarget target{nullptr}; };
void See(HWND h, bool through, int backdrop) {   // lets Windows honour the empty parts of the window
    DWM_BLURBEHIND b{DWM_BB_ENABLE | DWM_BB_BLURREGION, through}; HRGN none = CreateRectRgn(0, 0, -1, -1); b.hRgnBlur = none; if (!through) { b.dwFlags = DWM_BB_ENABLE; b.hRgnBlur = nullptr; } DwmEnableBlurBehindWindow(h, &b); DeleteObject(none);
    COLORREF edge = through ? RGB(0x55, 0x58, 0x5F) : 0xFFFFFFFF; DwmSetWindowAttribute(h, DWMWA_BORDER_COLOR, &edge, sizeof(edge)); int t = through ? DWMSBT_NONE : backdrop; DwmSetWindowAttribute(h, DWMWA_SYSTEMBACKDROP_TYPE, &t, sizeof(t));
    MARGINS m{-1, -1, -1, -1}; if (!through) { RECT a, b; HWND tab = FindWindowExW(h, nullptr, L"ShellTabWindowClass", nullptr); m = {}; if (tab && GetWindowRect(h, &a) && GetWindowRect(tab, &b)) m.cyTopHeight = b.top - a.top; } DwmExtendFrameIntoClientArea(h, &m);   // otherwise the title area turns black
}
bool Behind(Sheet* s) {   // is the sheet the next visible window under ours?
    HWND n = s->of; do n = GetWindow(n, GW_HWNDNEXT); while (n && n != s->h && !IsWindowVisible(n)); return n == s->h && IsWindowVisible(s->h);
}
void Follow(Sheet* s) {
    if (!s->h) return; if (!IsWindowVisible(s->of) || IsIconic(s->of)) { ShowWindow(s->h, SW_HIDE); return; } RECT r; if (FAILED(DwmGetWindowAttribute(s->of, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof(r)))) GetWindowRect(s->of, &r);
    int corner = IsZoomed(s->of) ? DWMWCP_DONOTROUND : DWMWCP_ROUND;  DwmSetWindowAttribute(s->h, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    bool top = GetWindowLongW(s->of, GWL_EXSTYLE) & WS_EX_TOPMOST, mine = GetWindowLongW(s->h, GWL_EXSTYLE) & WS_EX_TOPMOST; constexpr UINT still = SWP_NOACTIVATE | SWP_NOSENDCHANGING;
    if (top != mine) SetWindowPos(s->h, top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, still | SWP_NOMOVE | SWP_NOSIZE);   // both must be in the same layer before one can go under the other
    SetWindowPos(s->h, s->of, r.left, r.top, r.right - r.left, r.bottom - r.top, still | SWP_SHOWWINDOW);
    bool ok = Behind(s); if (ok != s->clear) { s->clear = ok; if (!s->keyed) See(s->of, ok, s->backdrop); }   // never see-through without the blur behind it
}
LRESULT CALLBACK OnWindow(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR p) {
    auto s = reinterpret_cast<Sheet*>(p); LRESULT r = DefSubclassProc(h, m, w, l);
    if ((m == WM_ACTIVATE || m == WM_SIZE || m == WM_SETTINGCHANGE) && s->clear && !s->keyed) See(h, true, 0);   // File Explorer sets its own values again at these moments
    if (m == WM_WINDOWPOSCHANGED || m == WM_SHOWWINDOW || m == WM_EXITSIZEMOVE || m == WM_ACTIVATE || m == WM_NCACTIVATE) { Follow(s); s->checks = 0; SetTimer(h, 0x4D91, 120, nullptr); }
    // the timer looks again a few times, then rests
    else if (m == WM_TIMER && w == 0x4D91) { if (!Behind(s)) Follow(s); if (++s->checks >= 4) KillTimer(h, 0x4D91); } else if (m == WM_NCDESTROY) { RemoveWindowSubclass(h, OnWindow, id); DestroyWindow(s->h); try { s->target = nullptr; s->c.Close(); } catch (...) {} delete s; } return r;   // Windows keeps the process after its window closes: nothing of ours may stay behind
}
}
void* GlassBehind(HWND h, bool clearer, bool keyed) {   // keyed: one colour of the window is the hole, so its own drawing needs no opacity   // returns what GlassAway needs
    try {
        static thread_local Windows::System::DispatcherQueueController queue{nullptr}; auto s = new Sheet; s->of = h; s->keyed = keyed; if (!Windows::System::DispatcherQueue::GetForCurrentThread()) { DispatcherQueueOptions o{sizeof(o), DQTYPE_THREAD_CURRENT, DQTAT_COM_NONE}; check_hresult(CreateDispatcherQueueController(o, reinterpret_cast<ABI::Windows::System::IDispatcherQueueController**>(put_abi(queue)))); }
        HMODULE me; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&OnWindow), &me); WNDCLASSW k{}; k.lpfnWndProc = DefWindowProcW; k.hInstance = me; k.lpszClassName = L"MochaMenuGlass"; RegisterClassW(&k);
        s->h = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | (keyed ? 0 : WS_EX_TRANSPARENT), k.lpszClassName, L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, me, nullptr); if (!s->h) throw_last_error();
        s->c = uic::Compositor(); auto i = s->c.as<ABI::Windows::UI::Composition::Desktop::ICompositorDesktopInterop>(); check_hresult(i->CreateDesktopWindowTarget(s->h, FALSE, reinterpret_cast<ABI::Windows::UI::Composition::Desktop::IDesktopWindowTarget**>(put_abi(s->target))));
        auto b = make_self<Blur>(); b->name = L"Blur"; b->source = uic::CompositionEffectSourceParameter(L"behind"); auto t = make_self<Cover>(); t->name = L"Cover"; t->files = true; t->clear = clearer; t->source = b.as<wge::IGraphicsEffectSource>();
        auto q = s->c.CreateEffectFactory(t.as<wge::IGraphicsEffect>()).CreateBrush(); q.SetSourceParameter(L"behind", s->c.CreateBackdropBrush());
        auto root = s->c.CreateSpriteVisual(); root.RelativeSizeAdjustment({1, 1}); root.Brush(q);
        auto shine = s->c.CreateLinearGradientBrush(); shine.StartPoint({.5f, 0}); shine.EndPoint({.5f, 1}); for (auto& p : std::initializer_list<std::pair<float, uint8_t>>{{0.f, 0x10}, {.45f, 0x05}, {1.f, 0x00}}) shine.ColorStops().Append(s->c.CreateColorGradientStop(p.first, {p.second, 0xFF, 0xFF, 0xFF}));
        auto light = s->c.CreateSpriteVisual(); light.RelativeSizeAdjustment({1, 1}); light.Brush(shine); root.Children().InsertAtTop(light);   // the same soft fade from the top as on the panels
        auto line = s->c.CreateSpriteVisual(); line.RelativeSizeAdjustment({1, 0}); line.Size({0, 1}); line.Offset({0, 1, 0}); line.Brush(s->c.CreateColorBrush({0x5C, 0xFF, 0xFF, 0xFF})); root.Children().InsertAtTop(line);
        s->target.Root(root);
        DwmGetWindowAttribute(h, DWMWA_SYSTEMBACKDROP_TYPE, &s->backdrop, sizeof(int)); SetWindowSubclass(h, OnWindow, 0x4D70, reinterpret_cast<DWORD_PTR>(s)); Follow(s); return s;
    } catch (...) { return nullptr; }
}
void GlassAway(HWND h, void* p) {   // on the window's own thread
    auto s = static_cast<Sheet*>(p); if (!s) return; try { if (IsWindow(h)) { RemoveWindowSubclass(h, OnWindow, 0x4D70); KillTimer(h, 0x4D91); if (!s->keyed) See(h, false, s->backdrop); } s->target = nullptr; if (s->h) DestroyWindow(s->h); s->c.Close(); } catch (...) {} delete s;
}
