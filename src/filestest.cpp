// filestest.exe pid dll : attaches MochaFiles to one File Explorer process; filestest.exe pid -off
#include "files_common.h"
#include <stdio.h>
int wmain(int c, wchar_t** v) { if (c < 3) return 1; DWORD p = _wtoi(v[1]); if (!wcscmp(v[2], L"-off")) { HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, FilesEvent(p).c_str()); if (e) SetEvent(e); return !e; } HRESULT h = AttachFiles(p, v[2]); wprintf(L"attach %08lX\n", h); return FAILED(h); }
