// MochaFiles: gives File Explorer windows real glass, like the taskbar. Lives only inside File Explorer's own process and goes with it.
// Top bar and details pane (WinUI 3) through XAML diagnostics; file list and side pane through Windows' own public colour functions. Letters() is the one place that touches drawing.
#include <windows.h>
#include <atomic>
#include <chrono>
#include <unknwn.h>
#include <ocidl.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <commctrl.h>
#include <xamlOM.h>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Shapes.h>
#include <uxtheme.h>
#include <algorithm>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "common.h"
#include "files_common.h"
using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Media;
using Colour = Windows::UI::Color;
// Black without alpha is what Windows lets the glass shine through; filesglass.cpp puts the glass behind it.
static constexpr Colour kSheet{0, 0, 0, 0}, kTab{0x26, 0xFF, 0xFF, 0xFF};
void* GlassBehind(HWND h); void GlassAway(HWND h, void* p);

#ifdef FILES_LOG
#include <cstdarg>
static void Log(wchar_t const* f, ...) { wchar_t p[MAX_PATH]; GetTempPathW(MAX_PATH, p); wcscat_s(p, L"mochafiles.txt"); FILE* o; if (!_wfopen_s(&o, p, L"a")) { fwprintf(o, L"%llu [%lu] ", GetTickCount64() % 1000000, GetCurrentProcessId()); va_list v; va_start(v, f); vfwprintf(o, f, v); va_end(v); fputws(L"\n", o); fclose(o); } }
#else
#define Log(...) ((void)0)
#endif
struct Done { weak_ref<DependencyObject> e; DependencyProperty p{nullptr}; Windows::Foundation::IInspectable old{nullptr}; DWORD thread; };
struct Pane { HWND h; COLORREF old; };
struct Glassed { HWND h; void* glass; };
struct State { std::vector<Glassed> windows; HANDLE stop = nullptr, again = nullptr; std::vector<HWND> seen; std::mutex m; std::vector<Done> done; std::vector<Pane> trees; std::vector<weak_ref<FrameworkElement>> strips, panes; HWINEVENTHOOK hook = nullptr; bool off = false, more = false; };
static State* g; static HMODULE g_mod; static UINT g_msg, g_event;

static void Set(DependencyObject const& e, DependencyProperty const& p, Windows::Foundation::IInspectable const& v) {
    bool known = false; auto me = GetCurrentThreadId(); auto old = e.ReadLocalValue(p); { std::lock_guard l(g->m); for (auto i = g->done.begin(); i != g->done.end();) { if (i->thread != me) { ++i; continue; } auto x = i->e.get(); if (!x) { i = g->done.erase(i); continue; } if (x == e && i->p == p) { known = true; break; } ++i; } if (!known) g->done.push_back({make_weak(e), p, old, me}); }   // closed parts are forgotten
    e.SetValue(p, v);
}
static void Clear(DependencyObject const& e) { Set(e, e.try_as<Controls::Panel>() ? Controls::Panel::BackgroundProperty() : e.try_as<Controls::Border>() ? Controls::Border::BackgroundProperty() : Controls::Control::BackgroundProperty(), SolidColorBrush(Colour{0, 0, 0, 0})); }
static void Restyle(FrameworkElement const& e, std::wstring const& type) {
    auto name = e.Name(); Log(L"restyle %ls '%ls' %dx%d loaded %d", type.c_str(), name.c_str(), int(e.ActualWidth()), int(e.ActualHeight()), int(e.IsLoaded()));
    if (type == L"FileExplorerExtensions.FileExplorerTabControl") {   // one sheet of colour behind tabs, address bar and commands
        if (auto sheet = VisualTreeHelper::GetParent(e).try_as<Controls::Grid>()) Set(sheet, Controls::Panel::BackgroundProperty(), SolidColorBrush(kSheet));
        Clear(e); { std::lock_guard l(g->m); std::erase_if(g->strips, [](weak_ref<FrameworkElement> const& w) { return !w.get(); }); g->strips.push_back(make_weak(e)); } }
    else if (name == L"TabView" || name == L"NavigationBarControlGrid" || name == L"FileExplorerCommandBar" || name == L"FileExplorerSecondaryCommandBar" || type == L"FileExplorerExtensions.NavigationBarControl") Clear(e);
    else if (type == L"FileExplorerExtensions.CommandBarControl_Wave1") { Clear(e); if (VisualTreeHelper::GetChildrenCount(e)) Clear(VisualTreeHelper::GetChild(e, 0));
        else { auto k = std::make_shared<event_token>(); *k = e.Loaded([k](Windows::Foundation::IInspectable const& o, auto&&) { try { auto x = o.as<FrameworkElement>(); x.Loaded(*k); if (g && !g->off && VisualTreeHelper::GetChildrenCount(x)) Clear(VisualTreeHelper::GetChild(x, 0)); } catch (...) {} }); } }   // not built yet
    else if (name == L"DetailsViewControlRootGrid" || name == L"HomeViewRootGrid") {
        if (name[0] == L'D') if (auto r = e.XamlRoot()) if (auto c = r.Content().try_as<FrameworkElement>()) { std::lock_guard l(g->m); std::erase_if(g->panes, [](weak_ref<FrameworkElement> const& w) { return !w.get(); }); bool have = false; for (auto& w : g->panes) if (w.get() == c) have = true; if (!have) g->panes.push_back(make_weak(c)); }
        Set(e, Controls::Panel::BackgroundProperty(), SolidColorBrush(kSheet)); }
    else if (!type.rfind(L"FileExplorerExtensions.GalleryViewControl", 0)) { if (VisualTreeHelper::GetChildrenCount(e)) if (auto p = VisualTreeHelper::GetChild(e, 0).try_as<Controls::Panel>()) Set(p, Controls::Panel::BackgroundProperty(), SolidColorBrush(kSheet)); }
    else if (name == L"SelectedBackgroundPath") { if (auto p = e.try_as<Shapes::Path>()) Set(p, Shapes::Shape::FillProperty(), SolidColorBrush(kTab)); }
}
static void Tabs(DependencyObject const& o, int depth) {   // gives every tab in the strip the glass highlight
    if (auto e = o.try_as<Shapes::Path>(); e && e.Name() == L"SelectedBackgroundPath") { Set(e, Shapes::Shape::FillProperty(), SolidColorBrush(kTab)); return; }
    if (depth < 24) for (int i = 0, n = VisualTreeHelper::GetChildrenCount(o); i < n; i++) Tabs(VisualTreeHelper::GetChild(o, i), depth + 1);
}
static void Details(DependencyObject const& o, int depth) {   // the pane is rebuilt now and then inside the same frame
    if (auto e = o.try_as<Controls::Panel>(); e && e.Name() == L"DetailsViewControlRootGrid") { Set(e, Controls::Panel::BackgroundProperty(), SolidColorBrush(kSheet)); return; }
    if (depth < 8) for (int i = 0, n = VisualTreeHelper::GetChildrenCount(o); i < n; i++) Details(VisualTreeHelper::GetChild(o, i), depth + 1);
}
static void AllTabs() {
    { std::vector<FrameworkElement> p; { std::lock_guard l(g->m); for (auto& w : g->panes) if (auto e = w.get()) p.push_back(e); } for (auto& e : p) e.DispatcherQueue().TryEnqueue([e] { try { if (g && !g->off) Details(e, 0); } catch (...) {} }); }
    std::vector<FrameworkElement> all; { std::lock_guard l(g->m); for (auto& w : g->strips) if (auto e = w.get()) all.push_back(e); }
    for (auto& e : all) e.DispatcherQueue().TryEnqueue([e] { try { if (g && !g->off) Tabs(e, 0); } catch (...) {} });
}
// Windows' inspection service holds on to every part it reports, so each part is handed back, one by one and on its own window's thread, as soon as a page has finished building.
// Without this, closed windows would never be freed. Same way as the open-source Windows 11 File Explorer Styler (windhawk-mods issue 7662); newer Windows versions use the second id.
struct IPartRelease : ::IUnknown { virtual HRESULT STDMETHODCALLTYPE UnregisterInstance(InstanceHandle) = 0; };
static constexpr GUID kRelease[] = {{0x735941a2, 0x3ee3, 0x495a, {0x8d, 0xa9, 0x97, 0x26, 0x27, 0x00, 0x30, 0x75}}, {0x7776037b, 0xcbbe, 0x4de1, {0xad, 0x6f, 0x0d, 0xbf, 0x1d, 0x58, 0x17, 0xb4}}};
struct Burst { std::vector<InstanceHandle> parts; Microsoft::UI::Dispatching::DispatcherQueueTimer timer{nullptr}; };
static thread_local Burst* t_burst;   // one small record per window thread, never freed: a thread may end at any moment
struct Watch : implements<Watch, IVisualTreeServiceCallback2, non_agile> {
    com_ptr<IXamlDiagnostics> diag; com_ptr<IPartRelease> release;
    void HandBack(InstanceHandle part, InstanceHandle parent) {   // reporting a part takes hold of its parent again, so both go back
        if (!release) return; if (!t_burst) { auto q = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread(); if (!q) { Log(L"no queue"); return; } auto b = new Burst; b->timer = q.CreateTimer(); b->timer.IsRepeating(false); b->timer.Interval(std::chrono::milliseconds{250});
            b->timer.Tick([r = release, b](auto&&, auto&&) { auto all = std::move(b->parts); b->parts.clear(); std::sort(all.begin(), all.end()); all.erase(std::unique(all.begin(), all.end()), all.end()); int bad = 0; for (auto h : all) if (FAILED(r->UnregisterInstance(h))) bad++; Log(L"handed back %d", int(all.size())); if (bad) Log(L"refused %d", bad); }); t_burst = b; }
        if (part) t_burst->parts.push_back(part); if (parent) t_burst->parts.push_back(parent); t_burst->timer.Stop(); t_burst->timer.Start();
    }
    HRESULT __stdcall OnVisualTreeChange(ParentChildRelation rel, VisualElement el, VisualMutationType t) noexcept override {
#ifdef FILES_LOG
        if (t == Add) try { static std::mutex cm; static std::vector<std::pair<weak_ref<Windows::Foundation::IInspectable>, std::wstring>> all; static ULONGLONG last; Windows::Foundation::IInspectable i{nullptr}; if (SUCCEEDED(diag->GetIInspectableFromHandle(el.Handle, reinterpret_cast<::IInspectable**>(put_abi(i)))) && i) { std::lock_guard l(cm); all.push_back({make_weak(i), el.Type ? el.Type : L""});
            if (GetTickCount64() - last > 4000) { last = GetTickCount64(); size_t n = 0, bars = 0; for (auto& x : all) { bool on = !!x.first.get(); n += on; if (on && x.second.find(L"TabView") != std::wstring::npos && x.second.find(L"TabViewItem") == std::wstring::npos && x.second.find(L"List") == std::wstring::npos) bars++; } Log(L"alive %d of %d, tab bars %d", int(n), int(all.size()), int(bars)); } } } catch (...) {}
#endif
        try { HandBack(t == Add ? el.Handle : 0, rel.Parent); } catch (...) {}
        try { if (t != Add || !g || g->off || !el.Type) return S_OK; std::wstring type = el.Type, name = el.Name ? el.Name : L"";
#ifdef FILES_LOG
            { Windows::Foundation::IInspectable i{nullptr}; if (SUCCEEDED(diag->GetIInspectableFromHandle(el.Handle, reinterpret_cast<::IInspectable**>(put_abi(i))))) if (auto f = i.try_as<FrameworkElement>()) f.DispatcherQueue().TryEnqueue(Microsoft::UI::Dispatching::DispatcherQueuePriority::Low, [f, type] { try { Say(f, type); } catch (...) {} }); }
#endif
            if (type.rfind(L"FileExplorerExtensions.", 0) && name != L"TabView" && name != L"NavigationBarControlGrid" && name != L"FileExplorerCommandBar" && name != L"FileExplorerSecondaryCommandBar" && name != L"DetailsViewControlRootGrid" && name != L"HomeViewRootGrid" && name != L"SelectedBackgroundPath") return S_OK;
            Windows::Foundation::IInspectable i{nullptr}; check_hresult(diag->GetIInspectableFromHandle(el.Handle, reinterpret_cast<::IInspectable**>(put_abi(i))));
            if (auto f = i.try_as<FrameworkElement>()) f.DispatcherQueue().TryEnqueue([f, type] { try { if (g && !g->off) Restyle(f, type); } catch (...) {} }); } catch (...) {}
        return S_OK;
    }
#ifdef FILES_LOG
    static void Say(FrameworkElement const& f, std::wstring const& type) { Brush b{nullptr}; if (auto p = f.try_as<Controls::Panel>()) b = p.Background(); else if (auto q = f.try_as<Controls::Border>()) b = q.Background(); else if (auto c = f.try_as<Controls::Control>()) b = c.Background();
        if (!b || f.ActualWidth() < 200 || f.ActualHeight() < 60) return; unsigned c = 0; if (auto x = b.try_as<SolidColorBrush>()) { auto k = x.Color(); c = k.A << 24 | k.R << 16 | k.G << 8 | k.B; if (!k.A) return; }
        wchar_t p[MAX_PATH]; GetTempPathW(MAX_PATH, p); wcscat_s(p, L"mochaparts.txt"); FILE* o; if (!_wfopen_s(&o, p, L"a")) { fwprintf(o, L"%ls '%ls' %dx%d %08x %ls\n", type.c_str(), f.Name().c_str(), int(f.ActualWidth()), int(f.ActualHeight()), c, get_class_name(b).c_str()); fclose(o); } }
#endif
    HRESULT __stdcall OnElementStateChanged(InstanceHandle, VisualElementState, LPCWSTR) noexcept override { return S_OK; }
};

// ---- file list and side pane, always on the window's own thread
static COLORREF Ref(Colour c) { return RGB(c.R, c.G, c.B); }
static bool Is(HWND h, wchar_t const* c) { wchar_t n[64]; return GetClassNameW(h, n, 64) && !wcscmp(n, c); }
// Windows draws names in the list and the side pane without opacity. With automatic colour management or HDR such letters vanish on glass (screenshots still show them),
// so just before a finished picture goes to the window, every coloured pixel without opacity gets the opacity its brightness stands for.
static bool Glassy(HDC d, wchar_t const* only = nullptr) { HWND w = d && g && !g->off ? WindowFromDC(d) : nullptr; return w && (!only || Is(w, only)) && Is(GetAncestor(w, GA_ROOT), L"CabinetWClass"); }
static void Firm(HDC d, int X, int Y, int W, int H) {   // d: the finished picture, still in memory
    if (W <= 0 || H <= 0 || W > 16000 || H > 16000) return; HDC m = CreateCompatibleDC(d); BITMAPINFO i{{sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB}}; DWORD* p = nullptr; HBITMAP x = CreateDIBSection(m, &i, DIB_RGB_COLORS, reinterpret_cast<void**>(&p), nullptr, 0);
    if (x) { auto was = SelectObject(m, x); int n = 0; if (BitBlt(m, 0, 0, W, H, d, X, Y, SRCCOPY)) { GdiFlush(); for (size_t k = 0, e = size_t(W) * H; k < e; k++) { DWORD c = p[k], v = c & 0xFF; if (v >= 0x19 && v <= 0x1C && (c & 0xFFFFFF) == v * 0x010101) { p[k] = 0; n++; }   // the plain dark grey some parts still have behind them
        else if (c && c < 0x01000000) { p[k] = c | (std::max)({c & 0xFF, c >> 8 & 0xFF, c >> 16}) << 24; n++; } } if (n) BitBlt(d, X, Y, W, H, m, 0, 0, SRCCOPY); } SelectObject(m, was); DeleteObject(x); Log(L"firm %dx%d %d", W, H, n); }
    DeleteDC(m);
}
static HRESULT WINAPI EndPaintSolid(HPAINTBUFFER b, BOOL update) {   // file list, column names, bottom strip
    RECT r; if (update && Glassy(GetBufferedPaintTargetDC(b)) && SUCCEEDED(GetBufferedPaintTargetRect(b, &r))) Firm(GetBufferedPaintDC(b), r.left, r.top, r.right - r.left, r.bottom - r.top); return EndBufferedPaint(b, update);
}
static BOOL WINAPI BlitSolid(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, DWORD how) {   // side pane
    if (how == SRCCOPY && s && Glassy(d, L"SysTreeView32")) Firm(s, sx, sy, w, h); return BitBlt(d, x, y, w, h, s, sx, sy, how);
}
struct Entry { wchar_t const* lib; char const *from, *name; void* mine; void** at = nullptr; void* was = nullptr; };
static void** Find(HMODULE m, char const* from, char const* name) {   // where a library keeps the address of a function it uses
    auto at = reinterpret_cast<BYTE*>(m); auto& all = reinterpret_cast<IMAGE_NT_HEADERS*>(at + reinterpret_cast<IMAGE_DOS_HEADER*>(at)->e_lfanew)->OptionalHeader.DataDirectory;
    auto look = [&](DWORD names, DWORD places) -> void** { auto n = reinterpret_cast<IMAGE_THUNK_DATA*>(at + names); auto f = reinterpret_cast<void**>(at + places); for (; n->u1.AddressOfData; n++, f++) if (!IMAGE_SNAP_BY_ORDINAL(n->u1.Ordinal) && !strcmp(reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(at + n->u1.AddressOfData)->Name, name)) return f; return nullptr; };
    if (all[IMAGE_DIRECTORY_ENTRY_IMPORT].Size) for (auto d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(at + all[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress); d->Name; d++) if (!_stricmp(reinterpret_cast<char*>(at + d->Name), from) && d->OriginalFirstThunk) if (auto f = look(d->OriginalFirstThunk, d->FirstThunk)) return f;
    if (all[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT].Size) for (auto d = reinterpret_cast<IMAGE_DELAYLOAD_DESCRIPTOR*>(at + all[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT].VirtualAddress); d->DllNameRVA; d++) if (!_stricmp(reinterpret_cast<char*>(at + d->DllNameRVA), from)) if (auto f = look(d->ImportNameTableRVA, d->ImportAddressTableRVA)) return f;
    return nullptr;
}
static void Letters(bool on) {   // only the two drawing libraries in this process, and back again
    static Entry all[] = {{L"duser.dll", "uxtheme.dll", "EndBufferedPaint", reinterpret_cast<void*>(&EndPaintSolid)}, {L"dui70.dll", "uxtheme.dll", "EndBufferedPaint", reinterpret_cast<void*>(&EndPaintSolid)}, {L"comctl32.dll", "gdi32.dll", "BitBlt", reinterpret_cast<void*>(&BlitSolid)}};
    for (auto& e : all) { if (on && !e.at) if (HMODULE m = GetModuleHandleW(e.lib)) e.at = Find(m, e.from, e.name); if (!e.at || (on ? *e.at == e.mine : *e.at != e.mine)) continue;
        DWORD old; if (VirtualProtect(e.at, sizeof(void*), PAGE_READWRITE, &old)) { if (on) e.was = *e.at; *e.at = on ? e.mine : e.was; VirtualProtect(e.at, sizeof(void*), old, &old); Log(L"letters %d %ls", int(on), e.lib); } }
}
// Windows draws the side pane's scrollbar track and its highlighted rows as solid grey. After each drawing the grey becomes glass; thumb, text and icons stay.
static void Wipe(HWND h) {
    if (!g || g->off) return; RECT w, c; GetWindowRect(h, &w); GetClientRect(h, &c); POINT o{0, 0}; ClientToScreen(h, &o); int W = w.right - w.left, H = w.bottom - w.top; if (W < 20 || H < 20) return;
    SCROLLBARINFO b{sizeof(b)}; bool bar = GetScrollBarInfo(h, OBJID_VSCROLL, &b) && !(b.rgstate[0] & (STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN)); int from = bar ? b.rcScrollBar.left - w.left : W, left = o.x - w.left;
    HDC d = GetWindowDC(h), m = CreateCompatibleDC(d); BITMAPINFO i{{sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB}}; DWORD* p = nullptr; HBITMAP x = CreateDIBSection(m, &i, DIB_RGB_COLORS, reinterpret_cast<void**>(&p), nullptr, 0);
    if (x) { auto was = SelectObject(m, x); BitBlt(m, 0, 0, W, H, d, 0, 0, SRCCOPY); GdiFlush(); bool changed = false;
        for (int y = 0; y < H; y++) { DWORD* r = p + size_t(y) * W; for (int k = from; k < W; k++) { DWORD v = r[k] & 0xFF; if (r[k] && v < 0x40) { r[k] = 0; changed = true; } }
            DWORD row = left + 10 < from ? r[left + 10] : 0, v = row & 0xFF; if ((row >> 24) == v || v < 0x1C || v > 0x60 || ((row >> 8) & 0xFF) != v || ((row >> 16) & 0xFF) != v) continue; DWORD a = (v - 0x10) * 255 / (255 - 0x10), glass = a * 0x01010101u; for (int k = 0; k < from; k++) if (r[k] == row) { r[k] = glass; changed = true; } }
        if (changed) BitBlt(d, 0, 0, W, H, m, 0, 0, SRCCOPY); SelectObject(m, was); DeleteObject(x); }
    DeleteDC(m); ReleaseDC(h, d);
}
static LRESULT CALLBACK OnTree(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    LRESULT r = DefSubclassProc(h, m, w, l); static thread_local int left;
    switch (m) {
    case WM_PAINT: case WM_NCPAINT: case WM_VSCROLL: case WM_MOUSEWHEEL: case WM_NCMOUSEMOVE: case WM_NCMOUSELEAVE: case WM_MOUSELEAVE: case WM_SIZE: Wipe(h); left = 6; SetTimer(h, 0x4D92, 50, nullptr); break;   // the scrollbar fades for a moment
    case WM_TIMER: if (w == 0x4D92) { Wipe(h); if (--left <= 0) KillTimer(h, 0x4D92); } break;
    case WM_NCDESTROY: RemoveWindowSubclass(h, OnTree, id); break;
    }
    return r;
}
static void ColourTree(HWND h) {
    if (!Is(GetParent(h), L"NamespaceTreeControl")) return; COLORREF old = (COLORREF)SendMessageW(h, TVM_SETBKCOLOR, 0, Ref(kSheet)); SetWindowSubclass(h, OnTree, 0x4D70, 0); InvalidateRect(h, nullptr, TRUE);
    std::lock_guard l(g->m); for (auto& p : g->trees) if (p.h == h) return; g->trees.push_back({h, old});
}
// The list and the bottom strip are drawn by Windows' DirectUI; its own public functions set their background.
template <class F> static F Dui(char const* n) { return reinterpret_cast<F>(GetProcAddress(GetModuleHandleW(L"dui70.dll"), n)); }
static void Paint(void* e, bool on) {
    static auto set = Dui<HRESULT (*)(void*, ULONG)>("?SetBackgroundColor@Element@DirectUI@@QEAAJK@Z"); static auto drop = Dui<HRESULT (*)(void*, void const* (*)())>("?RemoveLocalValue@Element@DirectUI@@QEAAJP6APEBUPropertyInfo@2@XZ@Z"); static auto what = Dui<void const* (*)()>("?BackgroundProp@Element@DirectUI@@SAPEBUPropertyInfo@2@XZ");
    static auto now = Dui<unsigned const* (*)(void*, void**)>("?GetBackgroundColor@Element@DirectUI@@QEAAPEBUFill@2@PEAPEAVValue@2@@Z"); static auto rel = Dui<void (*)(void*)>("?Release@Value@DirectUI@@QEAAXXZ");
    if (!set || !drop || !what || !now || !rel) return; if (on) { void* v = nullptr; auto f = now(e, &v); bool same = f && (f[0] & 0xFF) == 2 && f[2] == (0xFF000000 | Ref(kSheet)); if (v) rel(v); if (same) return; }   // already ours
    HRESULT h = on ? set(e, 0xFF000000 | Ref(kSheet)) : drop(e, what); Log(L"painted %llx", h);
}
static void PaintParts(HWND h, bool on, wchar_t const* const* names, int count) {   // names: parts inside it that have a background of their own
        static auto id = Dui<ATOM (*)(wchar_t const*)>("StrToID"); static auto find = Dui<void* (*)(void*, ATOM)>("?FindDescendent@Element@DirectUI@@QEAAPEAV12@G@Z");
        void* e = h ? reinterpret_cast<void*>(GetWindowLongPtrW(h, 0)) : nullptr; if (!e) return; Paint(e, on); if (!id || !find) return; for (int i = 0; i < count; i++) if (void* k = find(e, id(names[i]))) Paint(k, on);
        if (count) return; static auto up = Dui<void* (*)(void*)>("?GetParent@Element@DirectUI@@QEAAPEAV12@XZ"); static auto kids = Dui<unsigned long long* (*)(void*, void**)>("?GetChildren@Element@DirectUI@@QEAAPEAV?$DynamicArray@PEAVElement@DirectUI@@$0A@@2@PEAPEAVValue@2@@Z"); static auto rel = Dui<void (*)(void*)>("?Release@Value@DirectUI@@QEAAXXZ");
        void* cell = find(e, id(L"SortArrow")); cell = cell && up && kids && rel ? up(cell) : nullptr; void* strip = cell ? up(cell) : nullptr; if (!strip || strip == e) return;   // the strip with the column names, and each name's cell
        Paint(strip, on); void* v = nullptr; if (auto a = kids(strip, &v)) { void* one = reinterpret_cast<void*>(a[1]); auto all = a[0] & 0x10000000 ? reinterpret_cast<void**>(a[1]) : &one; for (unsigned i = 0, n = unsigned(a[0] & 0xFFFF); i < n && i < 64; i++) if (all[i] && find(all[i], id(L"SortArrow"))) Paint(all[i], on); } if (v) rel(v);
}
static bool g_paintOff;   // after one failure in here this process is left alone
static void PaintWindow(HWND h, bool on, wchar_t const* const* names, int count) { if (g_paintOff) return; __try { PaintParts(h, on, names, count); } __except (EXCEPTION_EXECUTE_HANDLER) { g_paintOff = true; Log(L"paint failed"); } }
static void ColourView(HWND view, bool on = true) {
    static wchar_t const* const strip[] = {L"FolderLayoutContainer", L"ProperTree", L"StatusBarModuleInner", L"PropertyFieldList"};
    PaintWindow(FindWindowExW(view, nullptr, L"DirectUIHWND", nullptr), on, nullptr, 0); HWND o = GetParent(view); while (o && !Is(o, L"DirectUIHWND")) o = GetParent(o); PaintWindow(o, on, strip, 4);
}
static LRESULT CALLBACK OnHost(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {   // the window under the details pane: its grey would shine through the glass
    if (m == WM_ERASEBKGND) { RECT r; GetClientRect(h, &r); FillRect(reinterpret_cast<HDC>(w), &r, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH))); return 1; }
    LRESULT r = DefSubclassProc(h, m, w, l); if (m == WM_PAINT) { HDC d = GetDC(h); RECT c; GetClientRect(h, &c); FillRect(d, &c, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH))); ReleaseDC(h, d); } else if (m == WM_NCDESTROY) RemoveWindowSubclass(h, OnHost, id); return r;
}
static void WipeBar(HWND h) {   // the file list's own scrollbars: the track becomes glass, the thumb stays
    if (!g || g->off) return; RECT c; GetClientRect(h, &c); int W = c.right, H = c.bottom; if (W < 4 || H < 4 || !IsWindowVisible(h)) return;
    HDC d = GetDC(h), m = CreateCompatibleDC(d); BITMAPINFO i{{sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB}}; DWORD* p = nullptr; HBITMAP x = CreateDIBSection(m, &i, DIB_RGB_COLORS, reinterpret_cast<void**>(&p), nullptr, 0);
    if (x) { auto was = SelectObject(m, x); BitBlt(m, 0, 0, W, H, d, 0, 0, SRCCOPY); GdiFlush(); bool changed = false; for (int k = 0; k < W * H; k++) if (p[k] && (p[k] & 0xFF) < 0x40) { p[k] = 0; changed = true; } if (changed) BitBlt(d, 0, 0, W, H, m, 0, 0, SRCCOPY); SelectObject(m, was); DeleteObject(x); }
    DeleteDC(m); ReleaseDC(h, d);
}
static LRESULT CALLBACK OnBar(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    LRESULT r = DefSubclassProc(h, m, w, l);
    switch (m) {
    case WM_PAINT: case SBM_SETSCROLLINFO: case SBM_SETPOS: case SBM_SETRANGE: case SBM_SETRANGEREDRAW: case WM_MOUSEMOVE: case WM_MOUSELEAVE: case WM_LBUTTONUP: case WM_ENABLE: case WM_SIZE: WipeBar(h); SetPropW(h, L"MochaLeft", reinterpret_cast<HANDLE>(6)); SetTimer(h, 0x4D92, 50, nullptr); break;
    case WM_TIMER: if (w == 0x4D92) { WipeBar(h); auto n = reinterpret_cast<INT_PTR>(GetPropW(h, L"MochaLeft")) - 1; if (n <= 0) { KillTimer(h, 0x4D92); RemovePropW(h, L"MochaLeft"); } else SetPropW(h, L"MochaLeft", reinterpret_cast<HANDLE>(n)); } break;
    case WM_NCDESTROY: RemovePropW(h, L"MochaLeft"); RemoveWindowSubclass(h, OnBar, id); break;
    }
    return r;
}
static bool Known(HWND h) { static wchar_t const* const all[] = {L"DirectUIHWND", L"CtrlNotifySink", L"NamespaceTreeControl", L"SysTreeView32", L"SHELLDLL_DefView", L"DUIViewWndClassName", L"ShellTabWindowClass", L"DetailsPaneHwndHostClass", L"ScrollBar", L"FileExplorer_FolderViewIsland", L"CabinetWClass", L"InputNonClientPointerSource", L"InputSiteWindowClass", L"TITLE_BAR_SCAFFOLDING_WINDOW_CLASS"}; for (auto c : all) if (Is(h, c)) return true; wchar_t n[64]; return !GetClassNameW(h, n, 64) || !wcsncmp(n, L"Microsoft.UI.", 13); }
static bool Foreign(HWND h) { HWND p = GetAncestor(h, GA_PARENT); RECT r; return p && IsWindowVisible(h) && GetWindowRect(h, &r) && r.right > r.left && r.bottom > r.top && !Known(h) && Known(p) && !Is(p, L"CabinetWClass"); }   // rename box, preview and the like: they draw everything without opacity
static void Firmly(HWND h) { LONG_PTR x = GetWindowLongPtrW(h, GWL_EXSTYLE); if (x & WS_EX_LAYERED) return; SetWindowLongPtrW(h, GWL_EXSTYLE, x | WS_EX_LAYERED); if (!SetLayeredWindowAttributes(h, 0, 255, LWA_ALPHA)) { SetWindowLongPtrW(h, GWL_EXSTYLE, x); return; } SetPropW(h, L"MochaSolid", reinterpret_cast<HANDLE>(1)); RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN); wchar_t n[64] = L""; GetClassNameW(h, n, 64); Log(L"solid %ls", n); }
static void Hosts(HWND root) {
    EnumChildWindows(root, [](HWND c, LPARAM) -> BOOL { DWORD_PTR x; if (Foreign(c)) Firmly(c); if (Is(c, L"DetailsPaneHwndHostClass") && !GetWindowSubclass(c, OnHost, 0x4D71, &x)) { SetWindowSubclass(c, OnHost, 0x4D71, 0); }
        if (Is(c, L"DetailsPaneHwndHostClass")) { HDC d = GetDCEx(c, nullptr, DCX_CACHE); RECT r; GetClientRect(c, &r); FillRect(d, &r, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH))); ReleaseDC(c, d);
            if (HWND b = FindWindowExW(c, nullptr, L"Microsoft.UI.Content.DesktopChildSiteBridge", nullptr)) { std::lock_guard l(g->m); bool have = false; for (auto y : g->seen) if (y == b) have = true; if (!have) { g->seen.push_back(b); SetEvent(g->again); } } }   // a pane that was built after the first look
        else if (Is(c, L"ScrollBar") && !GetWindowSubclass(c, OnBar, 0x4D72, &x)) { SetWindowSubclass(c, OnBar, 0x4D72, 0); InvalidateRect(c, nullptr, TRUE); } return TRUE; }, 0);
}
static LRESULT CALLBACK OnRoot(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR);
static void ColourWindow(HWND h) {   // once per File Explorer window
    h = GetAncestor(h, GA_ROOT); if (!Is(h, L"CabinetWClass")) return; { std::lock_guard l(g->m); std::erase_if(g->windows, [](Glassed const& w) { return !IsWindow(w.h); }); for (auto& w : g->windows) if (w.h == h) return; }
    if (!g->windows.empty()) SetEvent(g->again); SetWindowSubclass(h, OnRoot, 0x4D73, 0); void* p = GlassBehind(h); Log(L"glass %llx", (long long)p); std::lock_guard l(g->m); g->windows.push_back({h, p});
}
static void NewTab(HWND h) {   // every tab has its own buttons and details pane, so each one is looked at once
    HWND root = GetAncestor(h, GA_ROOT), tab = h; if (!Is(root, L"CabinetWClass")) return; while (tab && !Is(tab, L"ShellTabWindowClass")) tab = GetParent(tab); if (!tab) return;
    std::lock_guard l(g->m); std::erase_if(g->seen, [](HWND x) { return !IsWindow(x); }); bool first = true; for (auto x : g->seen) { if (x == tab) return; if (x != root && GetAncestor(x, GA_ROOT) == root) first = false; } g->seen.push_back(tab); if (!first) SetEvent(g->again);
}
static void Pages(HWND view) {   // Home and Gallery are modern pages inside the list's place; each is looked at once
    HWND page = FindWindowExW(view, nullptr, L"FileExplorer_FolderViewIsland", nullptr); if (!page || !FindWindowExW(page, nullptr, L"Microsoft.UI.Content.DesktopChildSiteBridge", nullptr)) return; std::lock_guard l(g->m); std::erase_if(g->seen, [](HWND x) { return !IsWindow(x); }); for (auto x : g->seen) if (x == page) return; g->seen.push_back(page); SetEvent(g->again);
}
static void Look(HWND h) { if (!Is(GetAncestor(h, GA_ROOT), L"CabinetWClass")) return; ColourWindow(h); NewTab(h); if (Is(h, L"SHELLDLL_DefView")) Pages(h); if (Is(h, L"SysTreeView32")) ColourTree(h); else if (Is(h, L"SHELLDLL_DefView")) ColourView(h); }
static void CALLBACK Later(HWND h, UINT, UINT_PTR id, DWORD) {   // 10, 80, 300 and 1500 ms after a new list appears: at once if possible, and again when it has settled
    KillTimer(h, id); if (!g || g->off) return; Look(h); Hosts(GetAncestor(h, GA_ROOT));
    if (id == 0x4D6F + 3) { HWND r = GetAncestor(h, GA_ROOT); std::lock_guard l(g->m); bool have = false; for (auto x : g->seen) if (x == r) have = true; if (!have && Is(r, L"CabinetWClass")) { g->seen.push_back(r); SetEvent(g->again); Log(L"second look asked"); } }   // a second look at a new window: its buttons may be built after the first
    if (id < 0x4D6F + 3) SetTimer(h, id + 1, id == 0x4D6F ? 70 : id == 0x4D70 ? 220 : 1200, Later); else if (Is(h, L"SHELLDLL_DefView")) try { AllTabs(); } catch (...) {}
}
static void CALLBACK Header(HWND h, UINT, UINT_PTR id, DWORD) { KillTimer(h, id); if (g && !g->off) { ColourView(h); Hosts(GetAncestor(h, GA_ROOT)); } }   // changes only what is not ours yet, so it cannot set itself off
static void CALLBACK Again(HWND h, UINT, UINT_PTR id, DWORD) { if (id == 0x4D83) KillTimer(h, id); else { KillTimer(h, id); SetTimer(h, id + 1, id == 0x4D81 ? 300 : 1200, Again); } if (g && !g->off) { Hosts(GetAncestor(h, GA_ROOT)); try { AllTabs(); } catch (...) {} } }   // after switching tabs, or when the details pane comes up
// Signals come to the worker thread first (a hook inside File Explorer's own threads can be refused by Windows, error 126); the window itself then acts on them.
static constexpr DWORD kLayout = 0x10000;
static void Act(DWORD ev, HWND h) {   // on the window's own thread; every folder change makes a new list, every tab its own part
    if (!g || g->off || !IsWindow(h)) return; if (ev & kLayout) { SetTimer(h, 0x4D80, 120, Header); return; }   // the list changed its layout, for example icons to details
    if (Is(h, L"SysTreeView32") || Is(h, L"SHELLDLL_DefView")) { if (ev == EVENT_OBJECT_SHOW) Look(h); SetTimer(h, 0x4D6F, 10, Later); return; }
    if (Foreign(h)) { Firmly(h); return; } HWND r = GetAncestor(h, GA_ROOT); if (Is(r, L"CabinetWClass")) SetTimer(r, 0x4D81, 60, Again);
}
static LRESULT CALLBACK OnRoot(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    if (m == g_event) { Act(DWORD(w), reinterpret_cast<HWND>(l)); return 0; } if (m == WM_NCDESTROY) RemoveWindowSubclass(h, OnRoot, id); return DefSubclassProc(h, m, w, l);
}
static void CALLBACK OnShow(HWINEVENTHOOK, DWORD ev, HWND h, LONG obj, LONG, DWORD, DWORD) {
    if (!g || g->off || ev == EVENT_OBJECT_DESTROY || ev == EVENT_OBJECT_HIDE) return;
    if (obj != OBJID_WINDOW) { HWND v = Is(h, L"DirectUIHWND") ? GetParent(h) : nullptr; if (!v || !Is(v, L"SHELLDLL_DefView")) return; h = v; ev = kLayout; }
    else { if (Is(h, L"DirectUIHWND") || Is(h, L"FileExplorer_FolderViewIsland")) h = GetParent(h); if (!Is(h, L"ShellTabWindowClass") && !Is(h, L"SysTreeView32") && !Is(h, L"SHELLDLL_DefView") && !Is(h, L"ScrollBar") && !Is(h, L"DetailsPaneHwndHostClass") && !Is(GetParent(h), L"DetailsPaneHwndHostClass") && !Foreign(h)) return; }
    HWND r = GetAncestor(h, GA_ROOT); if (!Is(r, L"CabinetWClass")) return; bool known = false; { std::lock_guard l(g->m); for (auto& x : g->windows) if (x.h == r) known = true; }
    if (known) PostMessageW(r, g_event, ev, reinterpret_cast<LPARAM>(h)); else g->more = true;   // a further window in the same process
}
static LRESULT CALLBACK OnMessage(int code, WPARAM w, LPARAM l) {   // runs once on a window's thread, for windows that were already open
    auto m = reinterpret_cast<MSG*>(l); if (code >= 0 && w == PM_REMOVE && m->message == g_msg && g) { HWND h = reinterpret_cast<HWND>(m->lParam); if (m->wParam) { Look(h); SetTimer(h, 0x4D6F, 10, Later); } else { EnumChildWindows(GetAncestor(h, GA_ROOT), [](HWND c, LPARAM) -> BOOL { if (Is(c, L"SysTreeView32")) { KillTimer(c, 0x4D92); RemoveWindowSubclass(c, OnTree, 0x4D70); } else if (Is(c, L"DetailsPaneHwndHostClass")) RemoveWindowSubclass(c, OnHost, 0x4D71); else if (RemovePropW(c, L"MochaSolid")) SetWindowLongPtrW(c, GWL_EXSTYLE, GetWindowLongPtrW(c, GWL_EXSTYLE) & ~WS_EX_LAYERED); else if (Is(c, L"ScrollBar")) { KillTimer(c, 0x4D92); RemovePropW(c, L"MochaLeft"); RemoveWindowSubclass(c, OnBar, 0x4D72); } return TRUE; }, 0); ColourView(h, false); HWND r = GetAncestor(h, GA_ROOT); void* p = nullptr; { std::lock_guard l(g->m); for (auto& x : g->windows) if (x.h == r) std::swap(p, x.glass); } RemoveWindowSubclass(r, OnRoot, 0x4D73); if (p) GlassAway(r, p); RedrawWindow(r, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_ERASE); } }
    return CallNextHookEx(nullptr, code, w, l);
}
static void ForOpen(bool on) {
    std::vector<HWND> all; EnumWindows([](HWND w, LPARAM p) -> BOOL { DWORD id; GetWindowThreadProcessId(w, &id); if (id == GetCurrentProcessId() && Is(w, L"CabinetWClass")) EnumChildWindows(w, [](HWND h, LPARAM p) -> BOOL { if (Is(h, L"SHELLDLL_DefView") || Is(h, L"SysTreeView32")) reinterpret_cast<std::vector<HWND>*>(p)->push_back(h); return TRUE; }, p); return TRUE; }, reinterpret_cast<LPARAM>(&all));
    std::vector<HHOOK> hooks; for (auto h : all) { DWORD t = GetWindowThreadProcessId(h, nullptr); if (!on && Is(h, L"SysTreeView32")) continue; if (HHOOK k = SetWindowsHookExW(WH_GETMESSAGE, OnMessage, nullptr, t)) hooks.push_back(k); PostMessageW(h, g_msg, on, reinterpret_cast<LPARAM>(h)); }
    Sleep(400); for (auto k : hooks) UnhookWindowsHookEx(k);
}
// One connection to the inspection service stays open; HandBack() returns every part, so closed windows and old pages are freed.
#ifdef FILES_LOG
static void __cdecl Died(int) {
    void* f[40]; USHORT n = RtlCaptureStackBackTrace(0, 40, f, nullptr); for (USHORT i = 0; i < n; i++) { HMODULE m = nullptr; wchar_t p[MAX_PATH] = L"?"; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(f[i]), &m); if (m) GetModuleFileNameW(m, p, MAX_PATH); auto s = wcsrchr(p, L'\\'); Log(L"DIED %02d %ls+%llx", int(i), s ? s + 1 : p, m ? (unsigned long long)f[i] - (unsigned long long)m : 0ull); }
}
#endif
static std::atomic<bool> g_kept = false;
static DWORD WINAPI Work(void*) {
#ifdef FILES_LOG
    if (auto s = reinterpret_cast<void* (__cdecl*)(int, void(__cdecl*)(int))>(GetProcAddress(GetModuleHandleW(L"ucrtbase.dll"), "signal"))) s(22, Died);
#endif
    try { init_apartment(); } catch (...) {}
    try {
        g_msg = RegisterWindowMessageW(L"MochaFilesLook"); g_event = RegisterWindowMessageW(L"MochaFilesEvent"); Letters(true);
        g->hook = SetWinEventHook(EVENT_OBJECT_CREATE, EVENT_OBJECT_REORDER, nullptr, OnShow, GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT); Log(L"hook %llx", (long long)g->hook); ForOpen(true);
        HANDLE e[] = {g->stop, g->again}; for (;;) { DWORD r = MsgWaitForMultipleObjects(2, e, FALSE, INFINITE, QS_ALLINPUT); if (r == WAIT_OBJECT_0 || r == WAIT_FAILED) break;
            if (r == WAIT_OBJECT_0 + 1) { wchar_t me[MAX_PATH]; GetModuleFileNameW(g_mod, me, MAX_PATH); if (g_kept) continue; HRESULT h = AttachFiles(GetCurrentProcessId(), me); Log(L"look again %llx", h); }   // an open connection sees new parts by itself
            MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); if (g->more) { g->more = false; ForOpen(true); } }
        g->off = true; Letters(false); UnhookWinEvent(g->hook); ForOpen(false);
        std::vector<Done> all; std::vector<Pane> trees; { std::lock_guard l(g->m); all.swap(g->done); trees.swap(g->trees); }
        for (auto& t : trees) if (IsWindow(t.h)) { SendMessageW(t.h, TVM_SETBKCOLOR, 0, t.old); InvalidateRect(t.h, nullptr, TRUE); }
        for (auto& d : all) if (auto e = d.e.get()) { auto q = e.DispatcherQueue(); q.TryEnqueue([e = std::move(e), d] { try { if (d.old == DependencyProperty::UnsetValue()) e.ClearValue(d.p); else e.SetValue(d.p, d.old); } catch (...) {} }); }
    } catch (...) {}
    CloseHandle(g->stop); CloseHandle(g->again); g = nullptr; return 0;   // the small record is kept: a late callback may still look at it
}
struct Tap;
struct Turn { com_ptr<Watch> watch; com_ptr<Tap> tap; };
static DWORD WINAPI Listen(void* p);
struct Tap : implements<Tap, IObjectWithSite, non_agile> {
    com_ptr<IUnknown> site;
    HRESULT __stdcall SetSite(IUnknown* s) noexcept override {
        try { site.copy_from(s); if (!s) return S_OK; if (!g) { auto n = new State; n->stop = CreateEventW(nullptr, TRUE, FALSE, FilesEvent(GetCurrentProcessId()).c_str()); n->again = CreateEventW(nullptr, FALSE, FALSE, nullptr); g = n; CloseHandle(CreateThread(nullptr, 0, Work, nullptr, 0, nullptr)); }
            auto t = new Turn{make_self<Watch>(), get_strong()}; t->watch->diag = site.as<IXamlDiagnostics>(); CloseHandle(CreateThread(nullptr, 0, Listen, t, 0, nullptr)); } catch (...) { return to_hresult(); }
        return S_OK;
    }
    HRESULT __stdcall GetSite(REFIID r, void** v) noexcept override { return site ? site->QueryInterface(r, v) : E_FAIL; }
};
static DWORD WINAPI Listen(void* p) {   // one connection per process, open for good: it sees later windows and pages by itself
    auto t = static_cast<Turn*>(p); try { init_apartment(); } catch (...) {} if (g_kept.exchange(true)) { Log(L"not needed"); return 0; }
    for (auto& id : kRelease) if (SUCCEEDED(t->watch->diag->QueryInterface(id, t->watch->release.put_void()))) break; Log(L"release %d", int(!!t->watch->release));
    try { HRESULT a = t->watch->diag.as<IVisualTreeService3>()->AdviseVisualTreeChange(t->watch.get()); Log(L"advise %lx", a); } catch (...) {} return 0;
}
struct Factory : implements<Factory, IClassFactory> {
    HRESULT __stdcall CreateInstance(IUnknown* o, REFIID r, void** v) noexcept override { *v = nullptr; if (o) return CLASS_E_NOAGGREGATION; try { return make<Tap>().as(r, v); } catch (...) { return to_hresult(); } }
    HRESULT __stdcall LockServer(BOOL) noexcept override { return S_OK; }
};
STDAPI DllGetClassObject(REFCLSID c, REFIID r, void** v) { *v = nullptr; if (c != CLSID_MochaDock) return CLASS_E_CLASSNOTAVAILABLE; try { return make<Factory>().as(r, v); } catch (...) { return to_hresult(); } }
STDAPI DllCanUnloadNow() { return S_FALSE; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void*) { if (r == DLL_PROCESS_ATTACH) { g_mod = h; DisableThreadLibraryCalls(h); } return TRUE; }
