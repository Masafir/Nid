// Icône de la zone de notification et menu principal (partagé avec le bouton « ⋯ »).
#include <windows.h>

#include <shellapi.h>

#include "core/guard.h"
#include "ui/app.h"
#include "ui/update.h"

namespace nid::ui {
namespace {

constexpr UINT kTrayId = 1;
constexpr update::Product kProduct{L"Nid", L"Nid", NID_VERSION};

enum MenuId : UINT {
    kOpen = 100,
    kRescue,
    kToggleSecondary,
    kAutostart,
    kElevate,
    kUpdate,
    kDaily,
    kQuit,
    kHideBase = 200, // + index d'écran
};

NOTIFYICONDATAW BaseData() {
    NOTIFYICONDATAW nid{sizeof(nid)};
    nid.hWnd = app->hwnd;
    nid.uID = kTrayId;
    return nid;
}

std::wstring Tip() {
    std::wstring tip = L"Nid";
    for (const auto& m : app->monitors)
        if (m.hidden)
            tip += L" · écran " + std::to_wstring(m.number) + L" masqué";
    return tip.substr(0, 127);
}

} // namespace

void WatchUpdates() {
    update::Watch(app->hwnd, WM_UPDATE, kProduct);
}

void SearchUpdate() {
    if (update::Check(app->hwnd, kProduct)) {
        update::InstallOnExit();
        Quit();
    }
}

void AddTrayIcon() {
    auto nid = BaseData();
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    nid.uCallbackMessage = WM_TRAY;
    nid.hIcon = app->appIcon;
    wcscpy_s(nid.szTip, Tip().c_str());
    Shell_NotifyIconW(NIM_ADD, &nid);
    nid.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &nid);
}

void RemoveTrayIcon() {
    auto nid = BaseData();
    Shell_NotifyIconW(NIM_DELETE, &nid);
}

void UpdateTrayTip() {
    auto nid = BaseData();
    nid.uFlags = NIF_TIP | NIF_SHOWTIP;
    wcscpy_s(nid.szTip, Tip().c_str());
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void TrayBalloon(const std::wstring& title, const std::wstring& text) {
    auto nid = BaseData();
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON | NIIF_NOSOUND | NIIF_RESPECT_QUIET_TIME;
    nid.hBalloonIcon = app->appIcon;
    wcsncpy_s(nid.szInfoTitle, title.c_str(), _TRUNCATE);
    wcsncpy_s(nid.szInfo, text.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void ShowMainMenu(POINT at) {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, kOpen, L"Ouvrir Nid\tCtrl+Alt+N");
    SetMenuDefaultItem(menu, kOpen, FALSE);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    for (size_t i = 0; i < app->monitors.size(); ++i) {
        const auto& m = app->monitors[i];
        std::wstring label = L"Masquer l'écran " + std::to_wstring(m.number) + L" (" + m.name + L")";
        AppendMenuW(menu, MF_STRING | (m.hidden ? MF_CHECKED : 0), kHideBase + static_cast<UINT>(i), label.c_str());
    }
    if (app->monitors.size() > 1)
        AppendMenuW(menu, MF_STRING, kToggleSecondary, L"Basculer les écrans secondaires\tCtrl+Alt+H");
    AppendMenuW(menu, MF_STRING, kRescue, L"Tout rapatrier sur l'écran principal\tCtrl+Alt+R");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (AutostartEnabled() ? MF_CHECKED : 0), kAutostart, L"Lancer à l'ouverture de session");
    if (!SelfElevated())
        AppendMenuW(menu, MF_STRING, kElevate, L"Relancer en administrateur");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    update::AddToMenu(menu, kUpdate, kDaily, kProduct);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kQuit, L"Quitter Nid");

    SetForegroundWindow(app->hwnd); // sinon le menu ne se ferme pas en cliquant ailleurs
    UINT cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, at.x, at.y, app->hwnd, nullptr);
    DestroyMenu(menu);
    PostMessageW(app->hwnd, WM_NULL, 0, 0);

    if (cmd >= kHideBase && cmd < kHideBase + app->monitors.size())
        ToggleScreenHidden(static_cast<int>(cmd - kHideBase));
    else if (cmd == kOpen)
        ShowUi();
    else if (cmd == kRescue)
        RescueEverything();
    else if (cmd == kToggleSecondary)
        ToggleSecondaryHidden();
    else if (cmd == kAutostart)
        SetAutostart(!AutostartEnabled());
    else if (cmd == kElevate)
        RelaunchElevated();
    else if (cmd == kUpdate)
        SearchUpdate();
    else if (cmd == kDaily)
        update::SetDaily(kProduct, !update::Daily(kProduct));
    else if (cmd == kQuit)
        Quit();
}

} // namespace nid::ui
