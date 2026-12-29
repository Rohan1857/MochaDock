// Glass for the old-style right-click menus of one process (Explorer). Works only while a menu is open; otherwise nothing runs.
#include <windows.h>
#include <objbase.h>
#include <uxtheme.h>
#include <vssym32.h>
#include <dwmapi.h>
#include <commctrl.h>
#include <shobjidl.h>
#include <thumbcache.h>
#include <string>
#include <cmath>
#include <algorithm>
#include "minhook/include/MinHook.h"
namespace look { static constexpr COLORREF Tint = RGB(20, 23, 31); static double Strong = 0; static constexpr BYTE Hover = 34; static constexpr COLORREF Mark = RGB(0xA9, 0xB8, 0xCC), Edge = RGB(0x4A, 0x50, 0x5C); }
#ifdef MENU_LOG
static void Log(wchar_t const* f, ...) { wchar_t b[400]; va_list a; va_start(a, f); vswprintf_s(b, f, a); va_end(a); if (FILE* o = _wfsopen((std::wstring(_wgetenv(L"TEMP")) + L"\\mochamenu.log").c_str(), L"a", _SH_DENYNO)) { fwprintf(o, L"%s\n", b); fclose(o); } }
void LogLine(wchar_t const* f, ...) { wchar_t b[400]; va_list a; va_start(a, f); vswprintf_s(b, f, a); va_end(a); Log(L"%s", b); }
#else
#define Log(...) (void)0
#endif
struct Accent { int state, flags; DWORD colour; int anim; }; struct Comp { int attr; void* data; SIZE_T size; };
static BOOL(WINAPI* SetComp)(HWND, Comp*); static HRESULT(WINAPI* ClassOf)(HTHEME, wchar_t*, int);
struct Scope { Scope* up; HHOOK hook; HWND seen[16]; void* glass[16]; int n; };
void* GlassBehind(HWND h, bool clearer, bool keyed = false); void GlassAway(HWND h, void* p);   // menuglass.cpp
static thread_local Scope* t = nullptr; static thread_local int t_deep = 0; static volatile LONG g_off = 0, g_open = 0;
struct Deep { Deep() { t_deep++; } ~Deep() { t_deep--; } };
static bool IsMenu(HTHEME h) { wchar_t c[64]; return h && ClassOf && SUCCEEDED(ClassOf(h, c, 64)) && !_wcsicmp(c, L"Menu"); }
static DWORD Pre(COLORREF c, double a);
static void Arrow(HDC d, RECT const& row, double z, bool grey, bool hot) {   // rows that Explorer paints itself get their arrow without opacity, which is invisible on glass
    int S = int(12 * z), X = row.right - int(20 * z), Y = (row.top + row.bottom - S) / 2; RECT r{X, Y, X + S, Y + S}; BP_PAINTPARAMS p{sizeof(p), BPPF_ERASE}; HDC m; HPAINTBUFFER b = BeginBufferedPaint(d, &r, BPBF_TOPDOWNDIB, &p, &m); if (!b) return; RGBQUAD* q; int w;
    if (SUCCEEDED(GetBufferedPaintBits(b, &q, &w))) for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { double px = (x + .5) / z - 4, py = std::abs((y + .5) / z - 6); double off = std::abs(px + py - 4) / 1.4142 * z, a = py > 4.6 || px < -.8 ? 0 : std::clamp(.55 * z + .5 - off, 0., 1.) * (grey ? .4 : .92), base = hot ? look::Hover / 255. : 0; reinterpret_cast<DWORD*>(q)[y * w + x] = Pre(RGB(255, 255, 255), a + base * (1 - a)); }
    EndBufferedPaint(b, TRUE);
}
static LRESULT CALLBACK OnPopup(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    LRESULT r = DefSubclassProc(h, m, w, l); if (m == WM_NCDESTROY) RemoveWindowSubclass(h, OnPopup, id);
    if (t && !g_off && (m == WM_PAINT || m == 0x1E5 || m == WM_PRINTCLIENT)) if (HMENU menu = reinterpret_cast<HMENU>(DefSubclassProc(h, 0x1E1, 0, 0))) {   // after Windows has painted the menu or moved the highlight
        HDC d = m == WM_PRINTCLIENT ? reinterpret_cast<HDC>(w) : GetDC(h); double z = GetDpiForWindow(h) / 96.; Deep n; for (int i = 0, c = GetMenuItemCount(menu); i < c; i++) { MENUITEMINFOW q{sizeof(q), MIIM_SUBMENU | MIIM_FTYPE | MIIM_STATE}; RECT row; if (!GetMenuItemInfoW(menu, i, TRUE, &q) || !q.hSubMenu || !(q.fType & MFT_OWNERDRAW) || !GetMenuItemRect(nullptr, menu, i, &row)) continue; MapWindowPoints(nullptr, h, reinterpret_cast<POINT*>(&row), 2); Arrow(d, row, z, q.fState & MFS_DISABLED, q.fState & MFS_HILITE); }
        if (m != WM_PRINTCLIENT) ReleaseDC(h, d); }
    return r;
}
static void Dress(HWND h) {
    for (int i = 0; i < t->n; i++) if (t->seen[i] == h) return; if (t->n == 16) return; t->seen[t->n++] = h;
    LARGE_INTEGER q, x, y; QueryPerformanceFrequency(&q); QueryPerformanceCounter(&x); SetWindowSubclass(h, OnPopup, 0x4D74, 0); DWORD round = 2; DwmSetWindowAttribute(h, 33, &round, 4); t->glass[t->n - 1] = GlassBehind(h, true); QueryPerformanceCounter(&y); Log(L"dress %d in %d ms", t->glass[t->n - 1] != nullptr, int((y.QuadPart - x.QuadPart) * 1000 / q.QuadPart));
}
static void Undress(HWND h, void* g) { if (IsWindow(h)) { RemoveWindowSubclass(h, OnPopup, 0x4D74); if (g) GlassAway(h, g); } }   // a menu window that is gone has already taken its glass along
static LRESULT CALLBACK Sent(int code, WPARAM w, LPARAM l) {   // just before a menu window appears
    if (code == HC_ACTION && t && !g_off) { auto m = reinterpret_cast<CWPSTRUCT*>(l); if (m->message == 0x1E2 || (m->message == WM_WINDOWPOSCHANGING && reinterpret_cast<WINDOWPOS*>(m->lParam)->flags & SWP_SHOWWINDOW)) { wchar_t c[16]; if (GetClassNameW(m->hwnd, c, 16) && !wcscmp(c, L"#32768")) Dress(m->hwnd); } }
    return CallNextHookEx(nullptr, code, w, l);
}
struct Enter { Scope s{}; Enter() { InterlockedIncrement(&g_open); s.up = t; if (!g_off) { BufferedPaintInit(); s.hook = SetWindowsHookExW(WH_CALLWNDPROC, Sent, nullptr, GetCurrentThreadId()); t = &s; } }
    ~Enter() { if (s.hook) { UnhookWindowsHookEx(s.hook); for (int i = 0; i < s.n; i++) Undress(s.seen[i], s.glass[i]); BufferedPaintUnInit(); } t = s.up; InterlockedDecrement(&g_open); } };
static DWORD Pre(COLORREF c, double a);
static void Clear(HDC d, RECT r, RECT const* clip) {   // the tint is part of the picture, so the blur itself stays clear
    if (clip && !IntersectRect(&r, &r, clip)) return; int W = r.right - r.left, H = r.bottom - r.top; if (W < 1 || H < 1) return; DWORD v = Pre(look::Tint, look::Strong); BITMAPINFO b{{sizeof(BITMAPINFOHEADER), 1, 1, 1, 32, BI_RGB}}; StretchDIBits(d, r.left, r.top, W, H, 0, 0, 1, 1, &v, &b, DIB_RGB_COLORS, SRCCOPY);
}
static DWORD Pre(COLORREF c, double a) { return DWORD(a * 255 + .5) << 24 | DWORD(GetRValue(c) * a + .5) << 16 | DWORD(GetGValue(c) * a + .5) << 8 | DWORD(GetBValue(c) * a + .5); }
static double In(double x, double y, double l, double tp, double r, double b, double q) {   // how much of this pixel lies in the rounded box
    double dx = (std::max)({l + q - x, 0., x - (r - q)}), dy = (std::max)({tp + q - y, 0., y - (b - q)}); if (x < l - .5 || x > r + .5 || y < tp - .5 || y > b + .5) return 0;
    double d = dx > 0 && dy > 0 ? std::sqrt(dx * dx + dy * dy) - q : (std::max)({l - x, x - r, tp - y, y - b}); return std::clamp(.5 - d, 0., 1.);
}
static void Paint(HDC d, RECT const& r, RECT const* clip, bool line) {   // the picked row, or a separator
    int W = r.right - r.left, H = r.bottom - r.top; if (W < 1 || H < 1) return; double z = GetDeviceCaps(d, LOGPIXELSX) / 96.; HWND h = WindowFromDC(d); if (h) z = GetDpiForWindow(h) / 96.;
    int save = SaveDC(d); if (clip) IntersectClipRect(d, clip->left, clip->top, clip->right, clip->bottom); BP_PAINTPARAMS p{sizeof(p), BPPF_ERASE}; HDC m; HPAINTBUFFER b = BeginBufferedPaint(d, &r, BPBF_TOPDOWNDIB, &p, &m);
    if (b) { RGBQUAD* q; int row; if (SUCCEEDED(GetBufferedPaintBits(b, &q, &row))) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double X = x + .5, Y = y + .5; DWORD v = 0;
            if (line) { if (y == H / 2 && x >= 8 * z && x < W - 8 * z) v = Pre(RGB(255, 255, 255), .11); }
            else { double a = In(X, Y, 0, 0, W, H, 5 * z), k = a * std::clamp(2.4 * z - X + .5, 0., 1.); v = k > 0 ? Pre(look::Mark, k) : 0; DWORD u = Pre(RGB(255, 255, 255), a * (1 - k) * look::Hover / 255.); v = (v & 0xFF00FF00) + (u & 0xFF00FF00) + (((v & 0xFF00FF) + (u & 0xFF00FF)) & 0xFF00FF); }
            DWORD base = Pre(look::Tint, look::Strong), left = 255 - (v >> 24), mix = 0; for (int c = 0; c < 32; c += 8) mix |= (std::min)(255u, (unsigned)(v >> c & 255) + (unsigned)((base >> c & 255) * left + 127) / 255) << c; reinterpret_cast<DWORD*>(q)[y * row + x] = mix; } EndBufferedPaint(b, TRUE); }
    RestoreDC(d, save);
}
static bool Back(HTHEME h, HDC d, int part, int state, RECT const* r, RECT const* clip) {
    if (!r || !IsMenu(h)) return false; Deep k;
    switch (part) { case MENU_POPUPBACKGROUND: case MENU_POPUPGUTTER: case MENU_POPUPBORDERS: Clear(d, *r, clip); return true; case MENU_POPUPSEPARATOR: Paint(d, *r, clip, true); return true;
        case MENU_POPUPITEM: case 26: case 27: if (part == 26 || state == MPI_HOT || state == MPI_DISABLEDHOT) Paint(d, *r, clip, false); else Clear(d, *r, clip); return true; }
    { RECT z; GetClipBox(d, &z); Log(L"native part %d state %d rect %d %d %d %d clip %d %d %d %d mem %d", part, state, r->left, r->top, r->right, r->bottom, z.left, z.top, z.right, z.bottom, WindowFromDC(d) == nullptr); } return false;
}
static decltype(&DrawThemeBackground) oBack; static decltype(&DrawThemeBackgroundEx) oBackEx; static decltype(&DrawThemeText) oText; static decltype(&DrawThemeTextEx) oTextEx; static decltype(&TrackPopupMenuEx) oTrackEx; static decltype(&TrackPopupMenu) oTrack;
bool OldBack(HTHEME h, HDC d, int part, int state, RECT const* r); bool OldStart(); void OldNow(); void OldWatch(); bool MenuOff() { return g_off != 0; } extern thread_local int t_old;   // old.cpp
bool ThemeIs(HTHEME h, wchar_t const* name) { wchar_t c[64]; return h && SUCCEEDED(ClassOf(h, c, 64)) && !_wcsicmp(c, name); }
static HRESULT WINAPI hBack(HTHEME h, HDC d, int p, int s, LPCRECT r, LPCRECT c) { if (t_old && !t && !g_off && OldBack(h, d, p, s, r)) return S_OK; return t && !t_deep && !g_off && Back(h, d, p, s, r, c) ? S_OK : oBack(h, d, p, s, r, c); }
static HRESULT WINAPI hBackEx(HTHEME h, HDC d, int p, int s, LPCRECT r, DTBGOPTS const* o) { if (t_old && !t && !g_off && OldBack(h, d, p, s, r)) return S_OK; return t && !t_deep && !g_off && (!o || !(o->dwFlags & ~DTBG_CLIPRECT)) && Back(h, d, p, s, r, o && o->dwFlags & DTBG_CLIPRECT ? &o->rcClip : nullptr) ? S_OK : oBackEx(h, d, p, s, r, o); }
static bool Letters(HTHEME h, HDC d, int part, int state, LPCWSTR s, int n, DWORD f, RECT* r, DTTOPTS const* o, HRESULT* hr) {   // letters need an opacity of their own on glass
    if (!r || IsRectEmpty(r) || f & DT_CALCRECT || (o && o->dwFlags & (DTT_CALCRECT | DTT_COMPOSITED)) || !IsMenu(h)) return false; Deep k;
    BLENDFUNCTION mix{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA}; BP_PAINTPARAMS p{sizeof(p), BPPF_ERASE, nullptr, &mix}; HDC m; HPAINTBUFFER b = BeginBufferedPaint(d, r, BPBF_TOPDOWNDIB, &p, &m); if (!b) return false;
    DTTOPTS q{}; if (o) q = *o; q.dwSize = sizeof(q); q.dwFlags |= DTT_COMPOSITED; SelectObject(m, GetCurrentObject(d, OBJ_FONT)); RECT a = *r; *hr = oTextEx(h, m, part, state, s, n, f, &a, &q); EndBufferedPaint(b, SUCCEEDED(*hr)); return SUCCEEDED(*hr);
}
static HRESULT WINAPI hText(HTHEME h, HDC d, int p, int s, LPCWSTR x, int n, DWORD f, DWORD f2, LPCRECT r) { HRESULT hr; if (t && !t_deep && !g_off && r) { RECT a = *r; if (Letters(h, d, p, s, x, n, f, &a, nullptr, &hr)) return hr; } return oText(h, d, p, s, x, n, f, f2, r); }
static HRESULT WINAPI hTextEx(HTHEME h, HDC d, int p, int s, LPCWSTR x, int n, DWORD f, LPRECT r, DTTOPTS const* o) { HRESULT hr; return t && !t_deep && !g_off && Letters(h, d, p, s, x, n, f, r, o, &hr) ? hr : oTextEx(h, d, p, s, x, n, f, r, o); }
static BOOL WINAPI hTrackEx(HMENU m, UINT f, int x, int y, HWND h, LPTPMPARAMS p) { Enter e; return oTrackEx(m, f, x, y, h, p); }
static BOOL WINAPI hTrack(HMENU m, UINT f, int x, int y, int z, HWND h, RECT const* r) { Enter e; return oTrack(m, f, x, y, z, h, r); }
// Folders with files in them: Explorer asks for a preview, which is always the yellow folder. "None" makes it show the normal folder icon.
using Thumb = HRESULT(STDMETHODCALLTYPE*)(IThumbnailCache*, IShellItem*, UINT, WTS_FLAGS, ISharedBitmap**, WTS_CACHEFLAGS*, WTS_THUMBNAILID*); static Thumb oThumb;
static HRESULT STDMETHODCALLTYPE hThumb(IThumbnailCache* c, IShellItem* i, UINT z, WTS_FLAGS f, ISharedBitmap** b, WTS_CACHEFLAGS* o, WTS_THUMBNAILID* id) {
    SFGAOF a = 0; if (!g_off && i && SUCCEEDED(i->GetAttributes(SFGAO_FOLDER | SFGAO_STREAM, &a)) && (a & (SFGAO_FOLDER | SFGAO_STREAM)) == SFGAO_FOLDER) { if (b) *b = nullptr; if (o) *o = WTS_DEFAULT; if (id) *id = {}; return WTS_E_FAILEDEXTRACTION; }
    return oThumb(c, i, z, f, b, o, id);
}
static void Folders() {   // Explorer only
    wchar_t n[MAX_PATH]{}; GetModuleFileNameW(nullptr, n, MAX_PATH); auto e = wcsrchr(n, L'\\'); if (!e || _wcsicmp(e + 1, L"explorer.exe")) return; HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED); IThumbnailCache* c = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_LocalThumbnailCache, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&c)))) { void* f = (*reinterpret_cast<void***>(c))[3]; HMODULE m; wchar_t w[MAX_PATH]{}; if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, static_cast<LPCWSTR>(f), &m)) GetModuleFileNameW(m, w, MAX_PATH); auto k = wcsrchr(w, L'\\');
        bool ok = k && !_wcsicmp(k + 1, L"thumbcache.dll") && MH_CreateHook(f, &hThumb, reinterpret_cast<void**>(&oThumb)) == MH_OK; Log(L"folder pictures %d %s", ok, w); (void)ok; c->Release(); } if (SUCCEEDED(co)) CoUninitialize();
}
static HANDLE g_stop;
static bool Start() {
    static LONG once = 0; if (InterlockedExchange(&once, 1)) return false; HMODULE me; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&Start), &me);
    HMODULE u = GetModuleHandleW(L"user32.dll"), x = LoadLibraryW(L"uxtheme.dll"); SetComp = reinterpret_cast<decltype(SetComp)>(GetProcAddress(u, "SetWindowCompositionAttribute")); ClassOf = reinterpret_cast<decltype(ClassOf)>(GetProcAddress(x, MAKEINTRESOURCEA(74))); if (!SetComp || !ClassOf || MH_Initialize() != MH_OK) return false;
    struct { HMODULE m; char const* n; void* mine; void** was; } all[]{{x, "DrawThemeBackground", &hBack, reinterpret_cast<void**>(&oBack)}, {x, "DrawThemeBackgroundEx", &hBackEx, reinterpret_cast<void**>(&oBackEx)}, {x, "DrawThemeText", &hText, reinterpret_cast<void**>(&oText)}, {x, "DrawThemeTextEx", &hTextEx, reinterpret_cast<void**>(&oTextEx)}, {u, "TrackPopupMenuEx", &hTrackEx, reinterpret_cast<void**>(&oTrackEx)}, {u, "TrackPopupMenu", &hTrack, reinterpret_cast<void**>(&oTrack)}};
    for (auto& e : all) if (MH_CreateHook(reinterpret_cast<void*>(GetProcAddress(e.m, e.n)), e.mine, e.was) != MH_OK) { MH_Uninitialize(); return false; }
    Folders(); if (!OldStart()) { MH_Uninitialize(); return false; }
    if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK) { MH_Uninitialize(); return false; }
    g_stop = CreateEventW(nullptr, TRUE, FALSE, (L"MochaMenu-" + std::to_wstring(GetCurrentProcessId())).c_str());
    HANDLE w; RegisterWaitForSingleObject(&w, g_stop, [](void*, BOOLEAN) { g_off = 1; CloseHandle(g_stop); }, nullptr, INFINITE, WT_EXECUTEONLYONCE);   // the detours stay but only pass calls on: taking them out while in use could crash
    OldWatch(); Log(L"started %lu", GetCurrentProcessId()); return true;
}
extern "C" __declspec(dllexport) LRESULT CALLBACK MochaMenuHook(int code, WPARAM w, LPARAM l) { if (Start()) OldNow(); return CallNextHookEx(nullptr, code, w, l); }   // the launcher uses this once to get in
extern "C" __declspec(dllexport) BOOL MochaMenuStart() { return Start(); }
#pragma comment(linker, "/EXPORT:DllGetClassObject,PRIVATE")
#include "common.h"
STDAPI DllGetClassObject(REFCLSID c, REFIID, void** v) { *v = nullptr; if (c == CLSID_MochaDock) Start(); return CLASS_E_CLASSNOTAVAILABLE; }   // Explorer: brought in the same way as the dock, nothing else is kept
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) { if (r == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
