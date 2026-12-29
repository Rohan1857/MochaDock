// MochaStart: makes the Start menu smaller and lifts it above the dock (one transform on its outer frame).
#include <windows.h>
#include <unknwn.h>
#include <ocidl.h>
#include <xamlOM.h>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include "common.h"
using namespace winrt;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Media;
static constexpr double kMenuScale = 0.82, kLiftMenu = 18;
struct State { FrameworkElement root{nullptr}; Transform old{nullptr}; Windows::Foundation::Point oldO{}; HANDLE stop = nullptr, found = nullptr; bool on = false; };
static State* g = nullptr;
struct Watch : implements<Watch, IVisualTreeServiceCallback2, non_agile> {
    com_ptr<IXamlDiagnostics> diag;
    HRESULT __stdcall OnVisualTreeChange(ParentChildRelation, VisualElement el, VisualMutationType t) noexcept override {
        try { if (t == Add && g && !g->root && el.Name && !wcscmp(el.Name, L"FrameRoot")) {
            Windows::Foundation::IInspectable i{nullptr}; check_hresult(diag->GetIInspectableFromHandle(el.Handle, reinterpret_cast<::IInspectable**>(put_abi(i))));
            if (auto f = i.try_as<FrameworkElement>()) { g->root = f; SetEvent(g->found); } } } catch (...) {}
        return S_OK;
    }
    HRESULT __stdcall OnElementStateChanged(InstanceHandle, VisualElementState, LPCWSTR) noexcept override { return S_OK; }
};
static void OnUi(Windows::UI::Core::DispatchedHandler const& h) { try { g->root.Dispatcher().RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, h).get(); } catch (...) {} }
static DWORD WINAPI Attach(void* p) {
    com_ptr<Watch> w; w.attach(static_cast<Watch*>(p)); try { init_apartment(); } catch (...) {}
    try {
        auto s = w->diag.as<IVisualTreeService3>(); s->AdviseVisualTreeChange(w.get());
        HANDLE e[] = {g->found, g->stop}; WaitForMultipleObjects(2, e, FALSE, INFINITE);   // Start may not be built until first opened
        s->UnadviseVisualTreeChange(w.get());
        if (g->root) OnUi([] { try { CompositeTransform t; t.ScaleX(kMenuScale); t.ScaleY(kMenuScale); t.TranslateY(-kLiftMenu); g->old = g->root.RenderTransform(); g->oldO = g->root.RenderTransformOrigin(); g->root.RenderTransformOrigin({.5f, 1.f}); g->root.RenderTransform(t); g->on = true; } catch (...) {} });
        WaitForSingleObject(g->stop, INFINITE);
        if (g->on) OnUi([] { try { g->root.RenderTransform(g->old); g->root.RenderTransformOrigin(g->oldO); } catch (...) {} });
    } catch (...) {}
    CloseHandle(g->stop); CloseHandle(g->found); delete g; g = nullptr; return 0;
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
