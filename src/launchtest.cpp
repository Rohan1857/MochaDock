#include "dock_v2.cpp"
int wmain() { SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); init_apartment(); g = new State; g->tray = FindWindowW(L"Shell_TrayWnd", nullptr); auto m = new Music;
    auto mgr = mc::GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get(); m->mgr = mgr; m->s = Pick(m); if (!m->s) { puts("no music session"); return 1; } OpenCard(m); Sleep(300); OpenCard(m); Sleep(1500); return 0; }
