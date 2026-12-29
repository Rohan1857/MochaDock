// The heart: likes the song playing in Aeri through Aeri's own local remote control (Aeri > Settings > Connections > Stream Deck).
// ws://127.0.0.1:26540, this computer only. Connected for a moment at a time, on a thread of its own.
#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#include <winrt/Windows.Data.Json.h>
namespace like {
static constexpr int Off = -2, Unknown = -1;   // remote control switched off in Aeri; not known yet
struct Ask { Music* m; hstring title; int want, turn; Windows::UI::Core::CoreDispatcher disp{nullptr}; };   // want: -1 only look, 0 unlike, 1 like
static int Port() {
#ifdef MOCHA_TEST
    if (auto p = _wgetenv(L"MOCHA_PORT")) return _wtoi(p);
#endif
    return 26540;
}
static bool Read(SOCKET s, char* p, size_t n, ULONGLONG until) {
    while (n) { ULONGLONG t = GetTickCount64(); if (t >= until) return false; DWORD wait = DWORD(until - t); setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&wait, sizeof(wait)); int k = recv(s, p, int(min(n, size_t(65536))), 0); if (k <= 0) return false; p += k; n -= k; } return true;
}
static bool Message(SOCKET s, std::string& text, ULONGLONG until) {   // one whole text message
    text.clear(); for (;;) { unsigned char h[2], e[8]; if (!Read(s, (char*)h, 2, until)) return false; uint64_t n = h[1] & 127; int op = h[0] & 15;
        if (n == 126) { if (!Read(s, (char*)e, 2, until)) return false; n = e[0] << 8 | e[1]; } else if (n == 127) { if (!Read(s, (char*)e, 8, until)) return false; n = 0; for (auto b : e) n = n << 8 | b; }
        if (op == 8 || (h[1] & 128) || n > 1 << 20 || text.size() + n > 1 << 20) return false; size_t at = text.size(); std::string skip; auto& to = op < 3 ? text : skip; if (op >= 3) at = 0; to.resize(at + size_t(n)); if (n && !Read(s, to.data() + at, size_t(n), until)) return false;
        if (op < 3 && (h[0] & 128)) return true; }
}
static bool Say(SOCKET s, std::string const& text) { std::string f{char(0x81), char(0x80 | text.size()), 0, 0, 0, 0}; f += text; return text.size() < 126 && send(s, f.data(), int(f.size()), 0) == int(f.size()); }   // mask of zeros
static void Tell(Ask const& a, int state, bool done);
static DWORD WINAPI Work(void* p) {
    std::unique_ptr<Ask> a(static_cast<Ask*>(p)); try { init_apartment(); } catch (...) {} WSADATA w; if (WSAStartup(MAKEWORD(2, 2), &w)) return 1;
    int state = Unknown; bool sent = false, known = false; SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); sockaddr_in to{AF_INET, htons(u_short(Port()))}; to.sin_addr.s_addr = htonl(INADDR_LOOPBACK); ULONGLONG until = GetTickCount64() + (a->want < 0 ? 2600 : 4000);
    if (connect(s, (sockaddr*)&to, sizeof(to))) state = Off;
    else { until = GetTickCount64() + (a->want < 0 ? 2600 : 4000); std::string hi = "GET / HTTP/1.1\r\nHost: 127.0.0.1:26540\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: TW9jaGFEb2NrTGlrZUtleQ==\r\nSec-WebSocket-Version: 13\r\n\r\n", head, msg;
        send(s, hi.data(), int(hi.size()), 0); char c; while (head.size() < 4096 && !head.ends_with("\r\n\r\n") && Read(s, &c, 1, until)) head += c;
        if (head.find(" 101 ") != std::string::npos) while (Message(s, msg, until)) try {
            auto o = Windows::Data::Json::JsonObject::Parse(to_hstring(msg)); if (o.GetNamedString(L"title", L"") != a->title) continue;   // Aeri is at another song: never like the wrong one
            int now = o.GetNamedBoolean(L"liked", false); if (now != state || !known) { state = now; known = true; if (a->want < 0) Tell(*a, state, false); }
            if (a->want >= 0) { if (state == a->want) break; if (!sent) { if (!Say(s, a->want ? R"({"cmd":"like","value":true})" : R"({"cmd":"like","value":false})")) break; sent = true; } } } catch (...) {} }
    closesocket(s); WSACleanup(); Tell(*a, state, true); return 0;
}
static void Go(Music* m, hstring const& title, int want, int turn, Windows::UI::Core::CoreDispatcher const& d) { auto a = new Ask{m, title, want, turn, d}; if (HANDLE t = CreateThread(nullptr, 0, Work, a, 0, nullptr)) CloseHandle(t); else delete a; }
}
