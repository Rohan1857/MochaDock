// The glow that flows around the music pill and the card while music plays: two soft lights in the song's colours.
// Drawn and moved by Windows' compositor, so no code of ours runs per frame. It is stopped, not only hidden, when not needed.
#pragma once
#include <winrt/Windows.UI.ViewManagement.h>
namespace glow { static constexpr float Edge = 1.f, Line = 1.6f; static float Speed = 100, Fill = .24f, Wide = 110; static bool Layer = false; }   // Layer: draw the inner light at full strength and fade it as a whole; very faint wide light shows rings otherwise   // DIP per second; strength on the edge; edge width; strength inside the glass and how wide the light is (Start is larger: softer and wider)
namespace glow { static int Rate = 30; }   // moves per second (0 = every frame): the light is so soft that fewer steps still look smooth, for much less work
struct Glow {
    Border host{nullptr}; float r = 0, wide = glow::Wide, speed = glow::Speed; bool on = false; Windows::UI::Color a{1}, b{1}; comp::Compositor c{nullptr}; comp::ShapeVisual v{nullptr}; comp::CompositionRoundedRectangleGeometry shape{nullptr};
    std::vector<comp::CompositionRadialGradientBrush> lamp; std::vector<comp::CompositionColorGradientStop> stop;   // inside A, inside B, edge A, edge B; three stops each
    double at = 0, all = 0; ULONGLONG born = 0; DispatcherTimer calm{nullptr};   // where on its way the light is, so a new width does not make it jump; calm: waits until the size has settled
};
using V2 = Windows::Foundation::Numerics::float2;
static V2 Along(float s, float w, float h, float r) {   // point at distance s on a rounded rectangle, clockwise from the top left
    float a = w - 2 * r, b = h - 2 * r, q = r * 1.5707963f; struct { float len; V2 from, dir; } side[4]{{a, {r, 0}, {1, 0}}, {b, {w, r}, {0, 1}}, {a, {w - r, h}, {-1, 0}}, {b, {0, h - r}, {0, -1}}};
    V2 mid[4]{{w - r, r}, {w - r, h - r}, {r, h - r}, {r, r}};
    for (int i = 0; i < 4; i++) { if (s <= side[i].len) return side[i].from + side[i].dir * s; s -= side[i].len; if (s <= q) { float t = s / r + (i - 1) * 1.5707963f; return mid[i] + V2{std::cos(t), std::sin(t)} * r; } s -= q; }
    return side[0].from;
}
static void Move(Glow* q) {
    float w = q->v.Size().x, h = q->v.Size().y, r = min(q->r, min(w, h) / 2), all = 2 * (w + h) - 8 * r + 6.2831853f * r; if (w < 20 || h < 20) return; auto even = q->c.CreateLinearEasingFunction(); constexpr int n = 64;
    ULONGLONG now = GetTickCount64(); if (q->born && q->all > 0) q->at = std::fmod(q->at + q->speed * double(now - q->born) / 1000, q->all) / q->all * all; q->born = now; q->all = all; float from = float(q->at);
    for (int i = 0; i < 4; i++) { auto k = q->c.CreateVector2KeyFrameAnimation(); for (int j = 0; j <= n; j++) k.InsertKeyFrame(float(j) / n, Along(std::fmod(all * j / n + (i % 2 ? all / 2 : 0) + from, all), w, h, r), even);
        int ms = int(all / q->speed * 1000);
        if (glow::Rate) { int steps = ms * glow::Rate / 1000; k = q->c.CreateVector2KeyFrameAnimation(); auto hold = q->c.CreateStepEasingFunction(1); hold.IsInitialStepSingleFrame(true); for (int j = 0; j <= steps; j++) k.InsertKeyFrame(float(j) / steps, Along(std::fmod(all * j / steps + (i % 2 ? all / 2 : 0) + from, all), w, h, r), hold); }
        k.Duration(std::chrono::milliseconds(ms)); k.IterationBehavior(comp::AnimationIterationBehavior::Forever); q->lamp[i].StartAnimation(L"EllipseCenter", k); }
}
static void Run(Glow* q, bool on) {
    if (!q || q->on == on) return; if (on) try { if (!Windows::UI::ViewManagement::UISettings().AnimationsEnabled()) return; } catch (...) {}
    q->on = on; if (on) { q->born = 0; Move(q); } auto end = q->c.CreateScopedBatch(comp::CompositionBatchTypes::Animation); auto f = q->c.CreateScalarKeyFrameAnimation(); f.InsertKeyFrame(1, on ? 1.f : 0.f); f.Duration(std::chrono::milliseconds(on ? 900 : 500)); q->v.StartAnimation(L"Opacity", f); end.End();
    if (!on) end.Completed([q](auto&&, auto&&) { if (!q->on) for (auto& l : q->lamp) l.StopAnimation(L"EllipseCenter"); });
}
static void Tint(Glow* q, Windows::UI::Color a, Windows::UI::Color b) {   // clear, light versions of the song's two colours; silver for grey covers
    if (!q || (q->a == a && q->b == b)) return; bool first = q->a.A == 1; q->a = a; q->b = b;
    auto clear = [](Windows::UI::Color c, float alpha) -> Windows::UI::Color { double hi = max(c.R, max(c.G, c.B)); if (!c.A || hi < 1) return {uint8_t(alpha * 255), 0xE4, 0xE9, 0xF2}; auto f = [&](uint8_t x) { return uint8_t(x / hi * 255 * .82 + 255 * .18); }; return {uint8_t(alpha * 255), f(c.R), f(c.G), f(c.B)}; };
    for (int i = 0; i < 12; i++) { int l = i / 3, s = i % 3; float full = l < 2 ? (glow::Layer ? 1.f : glow::Fill) : glow::Edge; auto to = clear(l % 2 ? b : a, s == 0 ? full : s == 1 ? full * .38f : 0);
        if (first) q->stop[i].Color(to); else { auto k = q->c.CreateColorKeyFrameAnimation(); k.InsertKeyFrame(1, to); k.Duration(std::chrono::milliseconds(900)); q->stop[i].StartAnimation(L"Color", k); } }
}
static Glow* MakeGlow(double r, bool calm = false) {
    auto q = new Glow; q->r = float(r); q->host = Border(); q->host.IsHitTestVisible(false); auto c = q->c = Hosting::ElementCompositionPreview::GetElementVisual(q->host).Compositor(); q->v = c.CreateShapeVisual(); q->v.Opacity(0); q->shape = c.CreateRoundedRectangleGeometry();
    for (int i = 0; i < 4; i++) { auto b = c.CreateRadialGradientBrush(); b.MappingMode(comp::CompositionMappingMode::Absolute); for (float at : {0.f, .45f, 1.f}) { auto s = c.CreateColorGradientStop(at, {0, 255, 255, 255}); b.ColorStops().Append(s); q->stop.push_back(s); } q->lamp.push_back(b); }
    auto in = q->v; if (glow::Layer) { in = c.CreateShapeVisual(); in.RelativeSizeAdjustment({1, 1}); in.Opacity(glow::Fill); q->v.Children().InsertAtBottom(in); }
    for (int i = 0; i < 4; i++) { auto s = c.CreateSpriteShape(q->shape); if (i < 2) s.FillBrush(q->lamp[i]); else { s.StrokeBrush(q->lamp[i]); s.StrokeThickness(glow::Line); } (i < 2 ? in : q->v).Shapes().Append(s); }
    Hosting::ElementCompositionPreview::SetElementChildVisual(q->host, q->v);
    q->host.SizeChanged([q](auto&&, SizeChangedEventArgs const& a) { float w = a.NewSize().Width, h = a.NewSize().Height, in = glow::Line / 2; if (w < 20 || h < 20) return; q->v.Size({w, h}); q->shape.Offset({in, in}); q->shape.Size({w - 2 * in, h - 2 * in}); q->shape.CornerRadius({q->r - in, q->r - in});
        float wide = min(q->wide, w * .3f), high = min(wide, h * 1.1f); for (int i = 0; i < 4; i++) q->lamp[i].EllipseRadius(i < 2 ? V2{wide, high} : V2{wide * 1.15f, max(high, 60.f)}); if (!q->on) return; if (q->calm) { q->calm.Stop(); q->calm.Start(); } else Move(q); });
    if (calm) { q->calm = DispatcherTimer(); q->calm.Interval(std::chrono::milliseconds(220)); q->calm.Tick([q](auto&&, auto&&) { q->calm.Stop(); if (q->on) Move(q); }); }
    return q;
}

// The soft light under the icon of the app that plays: rises from the bottom edge of the dock and breathes slowly (few steps a second, so it costs next to nothing).
struct Lamp { Border host{nullptr}; bool on = false; Windows::UI::Color a{1}, b{1}; comp::Compositor c{nullptr}; comp::SpriteVisual v{nullptr}; comp::CompositionColorGradientStop stop[3]{nullptr, nullptr, nullptr}; };
static constexpr float kLampW = 78, kLampH = 40;
static Lamp* MakeLamp() {
    auto q = new Lamp; q->host = Border(); q->host.IsHitTestVisible(false); auto c = q->c = Hosting::ElementCompositionPreview::GetElementVisual(q->host).Compositor(); q->v = c.CreateSpriteVisual(); q->v.Opacity(0); q->v.Size({kLampW, kLampH});
    auto b = c.CreateRadialGradientBrush(); b.EllipseCenter({.5f, 1.f}); b.EllipseRadius({.5f, 1.f}); float at[]{0, .5f, 1}; for (int i = 0; i < 3; i++) { q->stop[i] = c.CreateColorGradientStop(at[i], {0, 255, 255, 255}); b.ColorStops().Append(q->stop[i]); } q->v.Brush(b);
    Hosting::ElementCompositionPreview::SetElementChildVisual(q->host, q->v); return q;
}
static void Light(Lamp* q, bool on, Windows::UI::Color a, Windows::UI::Color b) {
    if (!q) return; if (on && !(q->a == a && q->b == b)) { q->a = a; q->b = b; auto clear = [](Windows::UI::Color c, float alpha) -> Windows::UI::Color { double hi = max(c.R, max(c.G, c.B)); if (!c.A || hi < 1) return {uint8_t(alpha * 255), 0xE4, 0xE9, 0xF2}; auto f = [&](uint8_t x) { return uint8_t(x / hi * 255 * .82 + 255 * .18); }; return {uint8_t(alpha * 255), f(c.R), f(c.G), f(c.B)}; };
        q->stop[0].Color(clear(a, .72f)); q->stop[1].Color(clear(b, .30f)); auto end = clear(b, 0); q->stop[2].Color(end); }
    if (q->on == on) return; if (on) try { if (!Windows::UI::ViewManagement::UISettings().AnimationsEnabled()) { q->on = true; q->v.Opacity(.85f); return; } } catch (...) {} q->on = on; auto f = q->c.CreateScalarKeyFrameAnimation();
    if (!on) { f.InsertKeyFrame(1, 0); f.Duration(std::chrono::milliseconds(500)); q->v.StartAnimation(L"Opacity", f); return; }
    auto hold = q->c.CreateStepEasingFunction(1); hold.IsInitialStepSingleFrame(true); constexpr int n = 36; for (int j = 0; j <= n; j++) f.InsertKeyFrame(float(j) / n, .80f - .20f * float(std::cos(6.2831853 * j / n)), hold); f.Duration(std::chrono::milliseconds(3600)); f.IterationBehavior(comp::AnimationIterationBehavior::Forever); q->v.StartAnimation(L"Opacity", f);
}
