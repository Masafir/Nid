#include <windows.h>

#include <objbase.h>
#include <shellapi.h>

#include "ui/app.h"
#include "ui/update.h"

// Nid.exe [--tray]   --tray : démarre dans la zone de notification, sans fenêtre.
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool tray = false;
    for (int i = 1; i < argc; ++i)
        if (_wcsicmp(argv[i], L"--tray") == 0)
            tray = true;
    LocalFree(argv);
    int code = nid::ui::Run(tray);
    update::LaunchInstaller();
    CoUninitialize();
    return code;
}
