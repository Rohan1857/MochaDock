// MochaGlass: the dock's frosted glass for Start, quick settings, notifications/calendar and the volume popup.
// One DLL for all four processes. It only replaces the background brush of the panels named below.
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
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.Graphics.Effects.h>
#include <windows.graphics.effects.interop.h>
#include <mutex>
#include <string>
#include <vector>
#include "common.h"
#include "glass_common.h"
#include "files_common.h"
using namespace winrt;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Media;

#pragma warning(disable: 4505)
#include "glass_look.h"
struct Host { wchar_t const* exe; std::vector<std::wstring> names; bool once; std::vector<std::wstring> types; };   // by name, or by type where a panel has no name
static Host const kHosts[] = {
    {L"StartMenuExperienceHost.exe", {L"AcrylicBorder"}, true, {}},
    {L"ShellHost.exe", {L"ControlCenterRegion", L"MediaTransportControlsRegion"}, false, {}},
    {L"ShellExperienceHost.exe", {L"NotificationCenterGrid", L"CalendarCenterGrid", L"JumpListRestyledAcrylic"}, false, {}},
    {L"explorer.exe", {L"ConfirmatorMainGrid", L"BackgroundElement"}, false, {L"Windows.UI.Xaml.Controls.MenuFlyoutPresenter"}},   // volume popup, Alt+Tab, menus: the last two are built anew each time
};

struct Done { weak_ref<FrameworkElement> e; Brush old{nullptr}, rim{nullptr}; CornerRadius corner{}; Thickness edge{}; Controls::Border shine{nullptr}; DWORD thread = 0; };
struct State { Host const* host = nullptr; HANDLE stop = nullptr, found = nullptr; std::mutex m; std::vector<Done> done; };
static State* g = nullptr; static HMODULE g_mod = nullptr;
static DependencyProperty Prop(FrameworkElement const& e) {
    if (e.try_as<Controls::Border>()) return Controls::Border::BackgroundProperty();
    if (e.try_as<Controls::Panel>()) return Controls::Panel::BackgroundProperty();
    if (e.try_as<Controls::Control>()) return Controls::Control::BackgroundProperty();
    return nullptr;
}
static bool InSwitcher(FrameworkElement const& e) {   // "BackgroundElement" is a common name: only the one in Alt+Tab
    for (DependencyObject q = e; q; q = VisualTreeHelper::GetParent(q)) if (wcsstr(get_class_name(q).c_str(), L"Switcher.")) return true; return false;
}
static void Apply(FrameworkElement const& e) {
    if (e.Name() == L"BackgroundElement" && !InSwitcher(e)) return;
    auto p = Prop(e); if (!p) return; auto me = GetCurrentThreadId(); std::vector<Done> gone;   // panels live on several threads: each only touches its own
    { std::lock_guard l(g->m); for (auto i = g->done.begin(); i != g->done.end();) { if (i->thread != me) { ++i; continue; } auto x = i->e.get(); if (x == e) return; if (x) ++i; else { gone.push_back(std::move(*i)); i = g->done.erase(i); } } }   // closed menus are forgotten
    gone.clear();
    auto old = e.GetValue(p).try_as<Brush>(); e.SetValue(p, make<Glass>(Hosting::ElementCompositionPreview::GetElementVisual(e).Compositor()));
    Done d{make_weak(e), old}; d.thread = me; auto menu = e.try_as<Controls::MenuFlyoutPresenter>(); double r = e.Name() == L"ConfirmatorMainGrid" ? 22 : menu || e.Name() == L"JumpListRestyledAcrylic" ? 12 : 16; CornerRadius round{r, r, r, r};
    Controls::Border sh; sh.Background(Shine()); sh.CornerRadius({r - 1, r - 1, r - 1, r - 1}); sh.IsHitTestVisible(false);
    if (auto v = e.try_as<Controls::Grid>()) { d.corner = v.CornerRadius(); d.rim = v.BorderBrush(); d.edge = v.BorderThickness(); v.CornerRadius(round); v.BorderBrush(Rim()); v.BorderThickness({1, 1, 1, 1});
        Controls::Grid::SetRowSpan(sh, 99); Controls::Grid::SetColumnSpan(sh, 99); Controls::Canvas::SetZIndex(sh, -1); v.Children().Append(sh); d.shine = sh; }
    else if (auto v = e.try_as<Controls::Border>()) { d.corner = v.CornerRadius(); d.rim = v.BorderBrush(); d.edge = v.BorderThickness(); v.CornerRadius(round); v.BorderBrush(Rim()); v.BorderThickness({1, 1, 1, 1});
        if (!v.Child()) { v.Child(sh); d.shine = sh; } }
    else if (menu) { d.corner = menu.CornerRadius(); d.rim = menu.BorderBrush(); d.edge = menu.BorderThickness(); menu.CornerRadius(round); menu.BorderBrush(Rim()); menu.BorderThickness({1, 1, 1, 1}); }
    { std::lock_guard l(g->m); g->done.push_back(d); } SetEvent(g->found);
}
// ---- window previews: a small part of its own (MochaPeek1.dll beside this file; without it Windows' own previews stay) ----
using PeekAdd_t = void(__stdcall*)(void*); using PeekOff_t = void(__stdcall*)(); static HMODULE g_peek = nullptr; static std::vector<weak_ref<FrameworkElement>> g_peeks; static Windows::UI::Core::CoreDispatcher g_peekUi{nullptr};   // parts seen so far; only touched on the taskbar's own thread, XAML refuses any other
static void PeekLoad(wchar_t const* name) { wchar_t p[MAX_PATH]; GetModuleFileNameW(g_mod, p, MAX_PATH); std::wstring f(p); f.resize(f.find_last_of(L'\\') + 1); g_peek = LoadLibraryW((f + name).c_str()); }
static void PeekGive(FrameworkElement const& e) { if (g_peek) if (auto f = reinterpret_cast<PeekAdd_t>(GetProcAddress(g_peek, "PeekAdd"))) f(get_abi(e)); }   // always on the element's own thread
static void PeekKeep(FrameworkElement const& e) { std::erase_if(g_peeks, [](auto& w) { return !w.get(); }); g_peeks.push_back(make_weak(e)); g_peekUi = e.Dispatcher(); PeekGive(e); }
static void PeekOff() {
    auto off = g_peek ? reinterpret_cast<PeekOff_t>(GetProcAddress(g_peek, "PeekOff")) : nullptr; if (off && g_peekUi) try { g_peekUi.RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, [off] { off(); }).get(); } catch (...) {}
}
struct Watch : implements<Watch, IVisualTreeServiceCallback2, non_agile> {
    com_ptr<IXamlDiagnostics> diag;
    HRESULT __stdcall OnVisualTreeChange(ParentChildRelation, VisualElement el, VisualMutationType t) noexcept override {
        try { if (t != Add || !g) return S_OK; bool ours = false; if (el.Name && *el.Name) for (auto& n : g->host->names) ours |= n == el.Name; if (el.Type) for (auto& n : g->host->types) ours |= n == el.Type;
            bool peek = el.Type && g_peek && (!wcscmp(el.Type, L"Taskbar.FlyoutFrame") || !wcscmp(el.Type, L"Taskbar.TaskItemThumbnailView"));
            if (ours || peek) {
            Windows::Foundation::IInspectable i{nullptr}; check_hresult(diag->GetIInspectableFromHandle(el.Handle, reinterpret_cast<::IInspectable**>(put_abi(i))));
            if (auto f = i.try_as<FrameworkElement>()) f.Dispatcher().RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, [f, peek] { try { if (g) { if (peek) PeekKeep(f); else Apply(f); } } catch (...) {} }); } } catch (...) {}
        return S_OK;
    }
    HRESULT __stdcall OnElementStateChanged(InstanceHandle, VisualElementState, LPCWSTR) noexcept override { return S_OK; }
};
// ---- in Explorer only: panel processes sleep while closed, so they are reached when their window comes up ----
static void CALLBACK OnFront(HWINEVENTHOOK, DWORD, HWND h, LONG, LONG, DWORD, DWORD) {
    wchar_t c[64]; if (!GetClassNameW(h, c, 64)) return;
    if (!wcscmp(c, L"CabinetWClass")) {   // a File Explorer window: a short helper gives it its look, then ends
        DWORD id = 0; GetWindowThreadProcessId(h, &id); if (!id || FilesOn(id)) return; wchar_t exe[MAX_PATH]; GetModuleFileNameW(g_mod, exe, MAX_PATH); wcscpy_s(wcsrchr(exe, L'\\'), 16, L"\\MochaDock.exe");
        std::wstring line = L"\"" + std::wstring(exe) + L"\" -files " + std::to_wstring(id); STARTUPINFOW s{sizeof(s)}; PROCESS_INFORMATION p{}; if (CreateProcessW(exe, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) { CloseHandle(p.hThread); CloseHandle(p.hProcess); } return; }
    if ((wcscmp(c, L"Windows.UI.Core.CoreWindow") && wcscmp(c, L"ControlCenterWindow"))) return;
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid); if (GlassOn(pid)) return;
    auto exe = ExeOf(pid); if (_wcsicmp(exe.c_str(), L"ShellExperienceHost.exe") && _wcsicmp(exe.c_str(), L"ShellHost.exe")) return;
    wchar_t dll[MAX_PATH]; GetModuleFileNameW(g_mod, dll, MAX_PATH); AttachTo(pid, dll);
}
static DWORD WINAPI Attach(void* p) {
    com_ptr<Watch> w; w.attach(static_cast<Watch*>(p)); try { init_apartment(); } catch (...) {}
    try {
        bool isExp = !_wcsicmp(g->host->exe, L"explorer.exe"); if (isExp) PeekLoad(L"MochaPeek2.dll");
        if (HANDLE e = isExp ? OpenEventW(SYNCHRONIZE, FALSE, MOCHADOCK_READ_EVENT) : nullptr) { WaitForSingleObject(e, 10000); CloseHandle(e); }   // the dock looks first; when it stops listening, everyone in this program stops
        auto s = w->diag.as<IVisualTreeService3>(); bool listening = false; for (int n = 0; n < 100 && !listening; n++) { listening = SUCCEEDED(s->AdviseVisualTreeChange(w.get())); if (!listening && WaitForSingleObject(g->stop, 100) == WAIT_OBJECT_0) break; }   // refused while the dock still holds the one place Windows gives: ask again
        bool exp = !_wcsicmp(g->host->exe, L"explorer.exe");
        HWINEVENTHOOK hook = exp ? SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, OnFront, 0, 0, WINEVENT_OUTOFCONTEXT) : nullptr;
        for (;;) {
            HANDLE e[] = {g->stop, g->found}; DWORD n = listening && g->host->once ? 2 : 1, r = MsgWaitForMultipleObjects(n, e, FALSE, INFINITE, QS_ALLINPUT);
            if (r == WAIT_OBJECT_0 || r == WAIT_FAILED) break;
            if (n == 2 && r == WAIT_OBJECT_0 + 1) { s->UnadviseVisualTreeChange(w.get()); listening = false; continue; }   // found: no more listening
            MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        }
        if (hook) UnhookWinEvent(hook); if (listening) s->UnadviseVisualTreeChange(w.get());
        if (isExp) PeekOff();
        std::vector<Done> all; { std::lock_guard l(g->m); all.swap(g->done); }
        for (auto& d : all) if (auto f = d.e.get()) try { f.Dispatcher().RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, [f, d] { try { f.SetValue(Prop(f), d.old);
            if (auto v = f.try_as<Controls::Grid>()) { v.CornerRadius(d.corner); v.BorderBrush(d.rim); v.BorderThickness(d.edge); uint32_t n; if (d.shine && v.Children().IndexOf(d.shine, n)) v.Children().RemoveAt(n); }
            else if (auto v = f.try_as<Controls::Border>()) { v.CornerRadius(d.corner); v.BorderBrush(d.rim); v.BorderThickness(d.edge); if (d.shine) v.Child(nullptr); }
            else if (auto v = f.try_as<Controls::Control>()) { v.CornerRadius(d.corner); v.BorderBrush(d.rim); v.BorderThickness(d.edge); } } catch (...) {} }).get(); } catch (...) {}
    } catch (...) {}
    CloseHandle(g->stop); CloseHandle(g->found); g = nullptr; return 0;   // the small record is kept: a late callback may still look at it
}
struct Tap : implements<Tap, IObjectWithSite, non_agile> {
    com_ptr<IUnknown> site;
    HRESULT __stdcall SetSite(IUnknown* s) noexcept override {
        try { site.copy_from(s); if (s && !g) {
            Host const* host = nullptr; auto exe = ExeOf(GetCurrentProcessId()); for (auto& h : kHosts) if (!_wcsicmp(h.exe, exe.c_str())) host = &h; if (!host) return S_OK;
            auto n = new State; n->host = host; n->stop = CreateEventW(nullptr, TRUE, FALSE, (MOCHAGLASS_EVENT + exe).c_str()); n->found = CreateEventW(nullptr, TRUE, FALSE, nullptr); g = n;
            auto w = make_self<Watch>(); w->diag = site.as<IXamlDiagnostics>(); CloseHandle(CreateThread(nullptr, 0, Attach, w.detach(), 0, nullptr)); } } catch (...) { return to_hresult(); }
        return S_OK;
    }
    HRESULT __stdcall GetSite(REFIID r, void** v) noexcept override { return site ? site->QueryInterface(r, v) : E_FAIL; }
};
struct Factory : implements<Factory, IClassFactory> {
    HRESULT __stdcall CreateInstance(IUnknown* o, REFIID r, void** v) noexcept override { *v = nullptr; if (o) return CLASS_E_NOAGGREGATION; try { return make<Tap>().as(r, v); } catch (...) { return to_hresult(); } }
    HRESULT __stdcall LockServer(BOOL) noexcept override { return S_OK; }
};
STDAPI DllGetClassObject(REFCLSID c, REFIID r, void** v) { *v = nullptr; if (c != CLSID_MochaDock) return CLASS_E_CLASSNOTAVAILABLE; try { return make<Factory>().as(r, v); } catch (...) { return to_hresult(); } }
STDAPI DllCanUnloadNow() { return S_FALSE; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void*) { if (r == DLL_PROCESS_ATTACH) { g_mod = h; DisableThreadLibraryCalls(h); } return TRUE; }
