// The glass look (glassmorphism), shared by the dock and all panels. Change it here and everything stays matched.
#pragma once
#include <winrt/Windows.Graphics.Effects.h>
#include <windows.graphics.effects.interop.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Xaml.Media.h>
namespace look {
    static constexpr float Blur = 60, Through = 0.43f, Colour = 1.85f;     // panels and File Explorer: strong enough that lines of text behind melt together; how much light comes through; how rich its colours are
    static constexpr float Light[3] = {0.050f, 0.050f, 0.055f};            // even light added on top; white text stays readable over a white page
    static constexpr float BarBlur = 24;
    static constexpr float FilesThrough = 0.23f, FilesColour = 2.1f;       // File Explorer is full of small white text: names must stay sharp even over a white page
    static constexpr float BarThrough = 0.36f, BarColour = 1.8f, BarLight[3] = {0.110f, 0.112f, 0.120f};   // taskbar: lighter, clearer Mac glass; white text stays readable over a white page
    static constexpr Windows::UI::Color Solid{0xF2, 0x1E, 0x1E, 0x2E};     // if blur is not possible
}
namespace fx = ABI::Windows::Graphics::Effects;
namespace wge = Windows::Graphics::Effects;
namespace comp = Windows::UI::Composition;
using ABIProp = ABI::Windows::Foundation::IPropertyValue;
template <class D> struct Effect : implements<D, wge::IGraphicsEffect, wge::IGraphicsEffectSource, fx::IGraphicsEffectD2D1Interop> {
    wge::IGraphicsEffectSource source{nullptr}; hstring name;   // must be unique within one effect
    hstring Name() { return name; } void Name(hstring const& n) { name = n; }
    HRESULT __stdcall GetNamedPropertyMapping(LPCWSTR, UINT*, fx::GRAPHICS_EFFECT_PROPERTY_MAPPING*) noexcept override { return E_INVALIDARG; }
    HRESULT __stdcall GetPropertyCount(UINT* n) noexcept override { *n = 3; return S_OK; }
    HRESULT __stdcall GetSource(UINT i, fx::IGraphicsEffectSource** s) noexcept override { if (i) return E_BOUNDS; copy_to_abi(source, *reinterpret_cast<void**>(s)); return S_OK; }
    HRESULT __stdcall GetSourceCount(UINT* n) noexcept override { *n = 1; return S_OK; }
    static HRESULT Give(Windows::Foundation::IInspectable const& x, ABIProp** v) { *v = reinterpret_cast<ABIProp*>(detach_abi(x.as<Windows::Foundation::IPropertyValue>())); return S_OK; }
};
using PV = Windows::Foundation::PropertyValue;
struct Blur : Effect<Blur> { bool bar = false;
    HRESULT __stdcall GetEffectId(GUID* id) noexcept override { *id = {0x1FEB6D69, 0x2FE6, 0x4AC9, {0x8C, 0x58, 0x1D, 0x7F, 0x93, 0xE7, 0xA6, 0xA5}}; return S_OK; }
    HRESULT __stdcall GetProperty(UINT i, ABIProp** v) noexcept override { if (i > 2) return E_BOUNDS; try { return Give(i == 0 ? PV::CreateSingle(bar ? look::BarBlur : look::Blur) : PV::CreateUInt32(1), v); } catch (...) { return to_hresult(); } }
};
struct Cover : Effect<Cover> { bool bar = false, files = false;   // always opaque (at the edge of the screen the blur alone would let sharp text through); colour matrix: richer colours, dimmed enough for white text, plus a little Mocha light
    HRESULT __stdcall GetEffectId(GUID* id) noexcept override { *id = {0x921F03D6, 0x641C, 0x47DF, {0x85, 0x2D, 0xB4, 0xBB, 0x61, 0x53, 0xAE, 0x11}}; return S_OK; }
    HRESULT __stdcall GetProperty(UINT i, ABIProp** v) noexcept override {
        if (i > 2) return E_BOUNDS; const float k = bar ? look::BarThrough : files ? look::FilesThrough : look::Through, s = bar ? look::BarColour : files ? look::FilesColour : look::Colour, *add = bar ? look::BarLight : look::Light, r = k * (1 - s) * .2126f, g = k * (1 - s) * .7152f, b = k * (1 - s) * .0722f, m = k * s;
        try { if (i == 0) return Give(PV::CreateSingleArray({r + m, r, r, 0, g, g + m, g, 0, b, b, b + m, 0, 0, 0, 0, 0, add[0], add[1], add[2], 1}), v);
            return Give(i == 1 ? PV::CreateUInt32(1) : PV::CreateBoolean(false), v); } catch (...) { return to_hresult(); } }
};
struct Glass : XamlCompositionBrushBaseT<Glass> {
    comp::Compositor c; bool bar; Glass(comp::Compositor const& x, bool taskbar = false) : c(x), bar(taskbar) {}
    void OnConnected() { if (CompositionBrush()) return;
        try { auto b = make_self<Blur>(); b->name = L"Blur"; b->bar = bar; b->source = comp::CompositionEffectSourceParameter(L"behind"); auto t = make_self<Cover>(); t->name = L"Cover"; t->bar = bar; t->source = b.as<wge::IGraphicsEffectSource>();
            auto q = c.CreateEffectFactory(t.as<wge::IGraphicsEffect>()).CreateBrush(); q.SetSourceParameter(L"behind", c.CreateBackdropBrush()); CompositionBrush(q); }
        catch (...) { CompositionBrush(c.CreateColorBrush(look::Solid)); } }
    void OnDisconnected() { if (auto b = CompositionBrush()) { CompositionBrush(nullptr); b.Close(); } }
};

static LinearGradientBrush Blend(std::initializer_list<std::pair<double, Windows::UI::Color>> stops, bool across = false) {   // corner to corner, or left to right
    LinearGradientBrush b; b.StartPoint({0, across ? .5f : 0}); b.EndPoint({1, across ? .5f : 1});
    for (auto& [at, col] : stops) { GradientStop s; s.Offset(at); s.Color(col); b.GradientStops().Append(s); } return b;
}
// Dark graphite glass. The user rejected pink, purple and strong blue: keep it neutral.
// The user chose "2+3": clear glass, a very soft fade from the whole top edge, a thin bright line on top. No light in a corner.
static LinearGradientBrush Down(LinearGradientBrush b) { b.StartPoint({.5f, 0}); b.EndPoint({.5f, 1}); return b; }
static LinearGradientBrush Shine() { return Down(Blend({{0, {0x10, 0xFF, 0xFF, 0xFF}}, {.45, {0x05, 0xFF, 0xFF, 0xFF}}, {1, {0x00, 0xFF, 0xFF, 0xFF}}})); }
static LinearGradientBrush Rim() { return Down(Blend({{0, {0x80, 0xFF, 0xFF, 0xFF}}, {.06, {0x34, 0xFF, 0xFF, 0xFF}}, {1, {0x28, 0xFF, 0xFF, 0xFF}}})); }
static LinearGradientBrush Accent() { return Blend({{0, {0xFF, 0xD5, 0xDA, 0xE4}}, {1, {0xFF, 0xFF, 0xFF, 0xFF}}}, true); }
// Taskbar: plain glass with a thin even edge; its gradient comes from the song (Wash in dock_v2.cpp).
static SolidColorBrush BarRim() { return SolidColorBrush(Windows::UI::Color{0x30, 0xFF, 0xFF, 0xFF}); }
