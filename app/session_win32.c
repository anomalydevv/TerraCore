#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <stdio.h>

// All release launchers share the same slot, regardless of the current path.
// Keep the handle until after final autosave and graphics/audio shutdown.
static HANDLE session;
static void ReleaseSession(void) { CloseHandle(session); }

int AcquireSession(const char *title)
{
    session = CreateMutexW(NULL, FALSE, L"Local\\deneme03.Relay.Play");
    DWORD error = GetLastError();
    if (!session) {
        fprintf(stderr, "TerraCore session check failed (%lu).\n", error);
        return -1;
    }
    if (error == ERROR_ALREADY_EXISTS) {
        HWND window = FindWindowA(NULL, title);
        if (window) {
            if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
            SetForegroundWindow(window);
        }
        CloseHandle(session);
        puts("TerraCore is already running.");
        return 0;
    }
    if (atexit(ReleaseSession) != 0) {
        CloseHandle(session);
        return -1;
    }
    return 1;
}
