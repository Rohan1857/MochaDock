#pragma once
// {6B0B6F5E-3C0F-4B57-9D53-7B1E2E5C1D0A}
static constexpr GUID CLSID_MochaDock = {0x6b0b6f5e,0x3c0f,0x4b57,{0x9d,0x53,0x7b,0x1e,0x2e,0x5c,0x1d,0x0a}};
#define MOCHADOCK_STOP_EVENT L"Local\\MochaDockStop"
#define MOCHADOCK_READ_EVENT L"Local\\MochaDockRead"   // the dock has finished its first look, the glass may listen now
#define MOCHADOCK_START_STOP_EVENT L"Local\\MochaDockStartStop"
