#include <windows.h>

#include "app/notes_host.h"
#include "qya/ui/ui.h"

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\QyaNotes.SingleInstance");
    const bool alreadyRunning = mutex != nullptr && GetLastError() == ERROR_ALREADY_EXISTS;
    if (alreadyRunning) {
        HWND window = FindWindowW(L"DesktopAssistantUiWindowHost", L"青芽便签待办");
        if (window != nullptr) {
            PostMessageW(window, WM_APP + 1, 0, 0);
            SetForegroundWindow(window);
        }
        if (mutex != nullptr) CloseHandle(mutex);
        return 0;
    }

    ui::platform::GdiplusSession session;
    if (!session.ok()) {
        if (mutex != nullptr) CloseHandle(mutex);
        return 1;
    }

    app::NotesHost host;
    if (!host.start()) {
        if (mutex != nullptr) CloseHandle(mutex);
        return 2;
    }

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    host.shutdown();
    if (mutex != nullptr) {
        ReleaseMutex(mutex);
        CloseHandle(mutex);
    }
    return 0;
}