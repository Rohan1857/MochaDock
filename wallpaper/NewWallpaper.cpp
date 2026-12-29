// NewWallpaper.exe "folder" : sets a random picture from the folder as wallpaper and another one as lock screen, then exits. Started at sign-in (HKCU Run).
// Every picture is shown once before any comes back; the lists are kept in shown.txt and shown-lock.txt beside the exe. -test: choose only, change nothing on screen.
#include <windows.h>
#include <shobjidl_core.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <set>
#include <string>
#include <vector>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.System.UserProfile.h>
namespace fs = std::filesystem;
using List = std::vector<std::wstring>;
template <class F> static std::wstring Next(List const& all, fs::path const& list, std::wstring const& avoid, F use) {   // picks, uses and notes one picture
    List shown; { std::ifstream in(list, std::ios::binary); std::string b((std::istreambuf_iterator<char>(in)), {}); std::wstring line; for (size_t i = 0; i + 1 < b.size(); i += 2) { wchar_t c; memcpy(&c, &b[i], 2); if (c == L'\n') { shown.push_back(line); line.clear(); } else line += c; } }
    std::set<std::wstring> seen(shown.begin(), shown.end()); List left; for (auto& f : all) if (!seen.count(f)) left.push_back(f);
    if (left.empty()) { auto last = shown.back(); shown.clear(); for (auto& f : all) if (f != last || all.size() == 1) left.push_back(f); }   // new round, never the same one twice in a row
    std::random_device rd; std::shuffle(left.begin(), left.end(), std::mt19937(rd())); std::wstring used;
    if (left.size() > 1 && left[0] == avoid) std::swap(left[0], left[1]);
    for (auto& f : left) { shown.push_back(f); if (use(f)) { used = f; break; } }   // a broken picture is skipped
    if (used.empty()) return used;
    std::ofstream out(list, std::ios::binary | std::ios::trunc); for (auto& f : shown) { out.write((char const*)f.c_str(), f.size() * 2); out.write("\n\0", 2); } return used;
}
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    try {
        int n; auto a = CommandLineToArgvW(GetCommandLineW(), &n); if (n < 2) return 1;
        bool test = n > 2 && !wcscmp(a[2], L"-test"), lockOnly = n > 2 && !wcscmp(a[2], L"-lock"); List all; std::error_code e;
        for (int t = 0; t < 20 && !fs::is_directory(a[1], e); t++) Sleep(500);   // the drive may still be waking up
        for (auto& f : fs::directory_iterator(a[1], e)) { auto x = f.path().extension().wstring(); CharLowerW(x.data()); if (f.is_regular_file(e) && (x == L".jpg" || x == L".jpeg" || x == L".png" || x == L".bmp")) all.push_back(f.path().filename().wstring()); }
        if (all.empty()) return 2;   // keep the pictures as they are
        wchar_t self[MAX_PATH]; GetModuleFileNameW(nullptr, self, MAX_PATH); fs::path dir = fs::path(self).parent_path(), from = fs::absolute(a[1]); winrt::init_apartment(); std::wstring wall;
        if (!lockOnly) { IDesktopWallpaper* d = nullptr; if (!test && FAILED(CoCreateInstance(__uuidof(DesktopWallpaper), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&d)))) return 3;
            wall = Next(all, dir / (test ? L"shown-test.txt" : L"shown.txt"), L"", [&](auto& f) { return test || SUCCEEDED(d->SetWallpaper(nullptr, (from / f).c_str())); }); if (wall.empty()) return 4; }
        auto lock = Next(all, dir / (test ? L"shown-lock-test.txt" : L"shown-lock.txt"), wall, [&](auto& f) { if (test) return true;   // seen the next time the PC locks or starts
            try { winrt::Windows::System::UserProfile::LockScreen::SetImageFileAsync(winrt::Windows::Storage::StorageFile::GetFileFromPathAsync((from / f).c_str()).get()).get(); return true; } catch (...) { return false; } });
        return lock.empty() ? 6 : 0;
    } catch (...) { return 5; }
}