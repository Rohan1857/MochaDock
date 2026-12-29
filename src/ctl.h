// The notch's buttons and sliders: Wi-Fi, Bluetooth, night light, flight mode, screen brightness. Nothing here waits on the taskbar's own thread.
#pragma once
#include <windows.h>
#include <winioctl.h>
#include <ntddvdeo.h>
#include <vector>
#include <winrt/Windows.Devices.Radios.h>
namespace ctl {
namespace rad = winrt::Windows::Devices::Radios;
static int Screen(int set = -1) {   // brightness of the built-in screen in %; -1: this screen has none
    HANDLE h = CreateFileW(L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return -1;
    DISPLAY_BRIGHTNESS b{}; DWORD n = 0; int now = -1;
    if (set >= 0) { b = {DISPLAYPOLICY_BOTH, uint8_t(min(set, 100)), uint8_t(min(set, 100))}; DeviceIoControl(h, IOCTL_VIDEO_SET_DISPLAY_BRIGHTNESS, &b, sizeof(b), nullptr, 0, &n, nullptr); }
    else if (DeviceIoControl(h, IOCTL_VIDEO_QUERY_DISPLAY_BRIGHTNESS, nullptr, 0, &b, sizeof(b), &n, nullptr) && n >= sizeof(b)) { SYSTEM_POWER_STATUS p{}; GetSystemPowerStatus(&p); now = p.ACLineStatus == 1 ? b.ucACBrightness : b.ucDCBrightness; }
    CloseHandle(h); return now;
}
static constexpr wchar_t kNight[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\CloudStore\\Store\\DefaultAccount\\Current\\default$windows.data.bluelightreduction.bluelightreductionstate\\windows.data.bluelightreduction.bluelightreductionstate";
static std::vector<uint8_t> NightData() { DWORD n = 0; if (RegGetValueW(HKEY_CURRENT_USER, kNight, L"Data", RRF_RT_REG_BINARY, nullptr, nullptr, &n)) return {}; std::vector<uint8_t> d(n); if (RegGetValueW(HKEY_CURRENT_USER, kNight, L"Data", RRF_RT_REG_BINARY, nullptr, d.data(), &n)) return {}; d.resize(n); return d; }
static bool Known(std::vector<uint8_t> const& d) { return d.size() > 25 && d[0] == 0x43 && d[1] == 0x42 && (d[18] == 0x13 || (d[18] == 0x15 && d[23] == 0x10 && d[24] == 0)); }   // only the shape we know is ever changed
static int Night() { auto d = NightData(); return Known(d) ? d[18] == 0x15 : -1; }
}
#include <atomic>
#include <string>
namespace ctl {
static std::atomic<int> g_sun{-1};
static void ScreenSoon(int v) {   // while the slider moves only the newest value counts
    if (g_sun.exchange(v) >= 0) return; if (!TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE, void*) { for (int v = g_sun.load(); v >= 0;) { Screen(v); if (g_sun.compare_exchange_strong(v, -1)) break; } }, nullptr, nullptr)) g_sun = -1;
}
static bool NightSet(bool on) {   // Windows has no official way; this writes the same record its own switch writes, and only if it looks exactly as expected
    auto d = NightData(); if (!Known(d) || (d[18] == 0x15) == on) return false;
    if (on) { d[18] = 0x15; d.insert(d.begin() + 23, {0x10, 0x00}); } else { d[18] = 0x13; d.erase(d.begin() + 23, d.begin() + 25); }
    for (int i = 10; i < 15; i++) if (d[i] != 0xFF) { d[i]++; break; }   // the record's own time stamp: must be newer
    return !RegSetKeyValueW(HKEY_CURRENT_USER, kNight, L"Data", REG_BINARY, d.data(), DWORD(d.size()));
}
static bool Flying() { DWORD v = 0, n = sizeof(v); return !RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\RadioManagement\\SystemRadioState", nullptr, RRF_RT_REG_DWORD, nullptr, &v, &n) && v == 1; }
}
