#include <windows.h>
#include <ocidl.h>
#include <xamlOM.h>
#include <stdio.h>
#include <string>
#include "common.h"
#include "glass_common.h"
#include "menu_common.h"
int wmain(int n, wchar_t** a) { DWORD pid = wcstoul(a[2], nullptr, 10); for (int i = 0; i < 6 && !MenuOn(pid); i++) { HRESULT h = AttachTo(pid, a[1]); printf("%08lx ", h); for (int k = 0; k < 20 && !MenuOn(pid); k++) Sleep(100); } printf("in %d\n", MenuOn(pid)); return !MenuOn(pid); }
