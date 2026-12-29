#pragma once
// One dark, quiet colour out of a cover: its strongest hue, always dark enough for white text. Grey covers give none.
// With 'two': a clearer pair for the see-through taskbar gradient, the second being the cover's next most present hue.
static Windows::UI::Color Tone(uint8_t const* p, size_t n, Windows::UI::Color* two = nullptr) {
    double hue[12][4]{}, all = 0;   // per twelfth of the colour wheel: weight, r, g, b
    for (size_t i = 0; i + 3 < n; i += 4) { double b = p[i] / 255., g = p[i + 1] / 255., r = p[i + 2] / 255., hi = max(r, max(g, b)), lo = min(r, min(g, b)), c = hi - lo; all++; if (c < .08) continue;
        double h = hi == r ? std::fmod((g - b) / c + 6, 6) : hi == g ? (b - r) / c + 2 : (r - g) / c + 4, w = c * (.35 + hi); auto& k = hue[int(h * 2) % 12]; k[0] += w; k[1] += r * w; k[2] += g * w; k[3] += b * w; }
    int best = 0; double top = 0; for (int i = 0; i < 12; i++) { double s = hue[i][0] + .5 * (hue[(i + 1) % 12][0] + hue[(i + 11) % 12][0]); if (s > top) { top = s; best = i; } }
    if (!all || hue[best][0] / all < .012) return {0, 0, 0, 0};
    auto make = [&](int at, double pale, uint8_t alpha) -> Windows::UI::Color {
    auto& k = hue[at]; double r = k[1] / k[0], g = k[2] / k[0], b = k[3] / k[0], hi = max(r, max(g, b)), lo = min(r, min(g, b)), c = hi - lo, h = hi == r ? std::fmod((g - b) / c + 6, 6) : hi == g ? (b - r) / c + 2 : (r - g) / c + 4;
    double deg = h * 60, s = min(c / hi, .62); if (deg > 255 && deg < 348) s *= .35;   // pink and purple: only a hint
    if (two && deg > 195 && deg <= 255) s *= .6;   // no strong blue in the taskbar
    s *= pale; double most = two ? .30 : .21;
    double light = .2126 * r + .7152 * g + .0722 * b, v = two ? .62 : .30; double f = s / (c / hi); auto mix = [&](double x) { return (hi - (hi - x) * f) / hi * v; };
    r = mix(r); g = mix(g); b = mix(b); light = .2126 * r + .7152 * g + .0722 * b; if (light > most) { double q = most / light; r *= q; g *= q; b *= q; }   // greens and yellows look brighter
    return {alpha, uint8_t(r * 255), uint8_t(g * 255), uint8_t(b * 255)}; };
    if (!two) return make(best, 1, 0xB8);
    int next = -1; double most = .15 * hue[best][0]; for (int i = 0; i < 12; i++) { int gap = std::abs(i - best); gap = min(gap, 12 - gap); if (gap > 1 && hue[i][0] > most) { most = hue[i][0]; next = i; } }
    *two = next < 0 ? make(best, .45, 0x38) : make(next, 1, 0x48); return make(best, 1, 0x66);
}
