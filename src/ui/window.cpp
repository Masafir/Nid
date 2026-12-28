// Fenêtre principale : messages Win32, actions, raccourcis globaux et cycle de vie.
#include <windows.h>

#include <shellapi.h>
#include <shellscalingapi.h>
#include <windowsx.h>

#include <algorithm>

#include "core/guard.h"
#include "ui/app.h"

namespace nid::ui {

App* app = nullptr;

namespace {

constexpr wchar_t kClassName[] = L"Nid.Window";
constexpr wchar_t kMutexName[] = L"Local\\Nid.SingleInstance";
constexpr UINT_PTR kRefreshTimer = 1, kNoticeTimer = 2;
constexpr int kHotShow = 1, kHotToggle = 2, kHotRescue = 3;
constexpr float kWidth = 1080.f, kHeight = 780.f, kMinWidth = 820.f, kMinHeight = 600.f;

HANDLE instanceMutex = nullptr;
UINT taskbarCreated = 0;
Action downAction = Action::None;
int downIndex = -1;
unsigned selectionCounter = 0;

void Invalidate() {
    if (app->visible)
        InvalidateRect(app->hwnd, nullptr, FALSE);
}

void Notice(const std::wstring& text, UINT ms = 4500) {
    app->notice = text;
    app->noticeUntil = GetTickCount64() + ms;
    SetTimer(app->hwnd, kNoticeTimer, ms + 50, nullptr);
    Invalidate();
}

std::wstring Plural(int n, const wchar_t* one, const wchar_t* many) {
    return std::to_wstring(n) + L" " + (n > 1 ? many : one);
}

void ApplyWindowTheme() {
    BOOL dark = app->dark;
    DwmSetWindowAttribute(app->hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
    auto c = app->theme.bg;
    COLORREF caption = RGB(static_cast<int>(c.r * 255), static_cast<int>(c.g * 255), static_cast<int>(c.b * 255));
    DwmSetWindowAttribute(app->hwnd, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof(caption));
}

int ScreenIndex(HMONITOR h) {
    for (size_t i = 0; i < app->monitors.size(); ++i)
        if (app->monitors[i].handle == h)
            return static_cast<int>(i);
    return -1;
}

void RefreshMonitors() {
    app->monitors = EnumerateMonitors();
    for (auto& m : app->monitors)
        m.hidden = std::find(app->settings.hidden.begin(), app->settings.hidden.end(), m.id) != app->settings.hidden.end();
    // Jamais tous masqués : l'écran d'accueil doit rester visible.
    if (std::all_of(app->monitors.begin(), app->monitors.end(), [](const Monitor& m) { return m.hidden; }))
        for (auto& m : app->monitors)
            m.hidden = false;
    guard::Update(app->monitors);
    UpdateTrayTip();
}

void ClearCards() {
    for (auto& c : app->cards)
        ReleaseThumbnail(c);
    app->cards.clear();
}

void RefreshWindows() {
    if (!app->visible)
        return;
    auto list = EnumerateWindows(app->hwnd);
    std::vector<Card> next;
    next.reserve(list.size());
    for (auto& w : list) {
        Card c;
        auto old = std::find_if(app->cards.begin(), app->cards.end(), [&](const Card& o) { return o.win.hwnd == w.hwnd; });
        if (old != app->cards.end()) {
            c = std::move(*old);
            old->thumb = nullptr; // transférée
        }
        c.win = std::move(w);
        RECT f = c.win.frame;
        c.screen = ScreenIndex(c.win.minimized ? MonitorFromRect(&f, MONITOR_DEFAULTTONEAREST)
                                               : MonitorOfWindow(c.win.hwnd));
        next.push_back(std::move(c));
    }
    ClearCards();
    app->cards = std::move(next);
    if (app->pressCard >= static_cast<int>(app->cards.size()))
        app->pressCard = -1;
    Invalidate();
}

void ScheduleRefresh() {
    SetTimer(app->hwnd, kRefreshTimer, 200, nullptr); // remis à 1 s au prochain tic
}

std::vector<HWND> SelectedWindows() {
    std::vector<const Card*> chosen;
    for (const auto& c : app->cards)
        if (c.selected)
            chosen.push_back(&c);
    std::stable_sort(chosen.begin(), chosen.end(), [](const Card* a, const Card* b) { return a->selectedAt < b->selectedAt; });
    std::vector<HWND> out;
    for (auto c : chosen)
        out.push_back(c->win.hwnd);
    return out;
}

void Send(const std::vector<HWND>& windows, int screen) {
    if (windows.empty() || screen < 0 || screen >= static_cast<int>(app->monitors.size()))
        return;
    const auto& m = app->monitors[screen];
    if (m.hidden) {
        Notice(L"L'écran " + std::to_wstring(m.number) + L" est masqué : affichez-le d'abord.");
        return;
    }
    int refused = Arrange(windows, m, app->settings.placement, app->hwnd);
    int placed = static_cast<int>(windows.size()) - refused;
    for (auto& c : app->cards)
        c.selected = false;
    if (refused)
        Notice(Plural(refused, L"fenêtre lancée", L"fenêtres lancées") +
               L" en administrateur ne peu" + (refused > 1 ? L"vent" : L"t") +
               L" pas être déplacée" + (refused > 1 ? L"s" : L"") + L". Menu ⋯ → Relancer en administrateur.", 7000);
    else
        Notice(Plural(placed, L"fenêtre placée", L"fenêtres placées") + L" sur l'écran " + std::to_wstring(m.number) + L".");
    ScheduleRefresh();
}

void TileScreen(int screen) {
    std::vector<HWND> windows;
    for (const auto& c : app->cards)
        if (c.screen == screen && !c.win.minimized)
            windows.push_back(c.win.hwnd);
    // Ordre de la pile : la fenêtre du dessus prend la première case.
    auto saved = app->settings.placement;
    app->settings.placement = Placement::Tile;
    Send(windows, screen);
    app->settings.placement = saved;
}

void SetHidden(std::vector<std::wstring> ids) {
    app->settings.hidden = std::move(ids);
    SaveSettings(app->settings);
    RefreshMonitors();
    if (app->visible) {
        // L'interface reste sur l'écran d'accueil.
        const Monitor* home = guard::Home(app->monitors);
        if (home && MonitorFromWindow(app->hwnd, MONITOR_DEFAULTTONEAREST) != home->handle)
            ShowUi();
    }
    ScheduleRefresh();
    Invalidate();
}

void Execute(Action a, int index) {
    switch (a) {
    case Action::Update:
        SearchUpdate();
        break;
    case Action::Menu: {
        POINT p;
        GetCursorPos(&p);
        ShowMainMenu(p);
        break;
    }
    case Action::RescueHere:
        RescueEverything();
        break;
    case Action::Screen:
        Send(SelectedWindows(), index);
        break;
    case Action::ScreenTile:
        TileScreen(index);
        break;
    case Action::ScreenHide:
        ToggleScreenHidden(index);
        break;
    case Action::Mode:
        app->settings.placement = static_cast<Placement>(index);
        SaveSettings(app->settings);
        break;
    case Action::Card:
        if (index >= 0 && index < static_cast<int>(app->cards.size())) {
            auto& c = app->cards[index];
            c.selected = !c.selected;
            c.selectedAt = ++selectionCounter;
        }
        break;
    case Action::SelectAll:
        for (auto& c : app->cards)
            if (!c.selected) {
                c.selected = true;
                c.selectedAt = ++selectionCounter;
            }
        break;
    case Action::SelectNone:
        for (auto& c : app->cards)
            c.selected = false;
        break;
    case Action::SendTo:
        Send(SelectedWindows(), index);
        break;
    default:
        break;
    }
    Invalidate();
}

const Hit* HitAt(float x, float y) {
    for (auto it = app->hits.rbegin(); it != app->hits.rend(); ++it)
        if (x >= it->rect.left && x < it->rect.right && y >= it->rect.top && y < it->rect.bottom)
            return &*it;
    return nullptr;
}

void ActivateWindow(HWND hwnd) {
    if (IsIconic(hwnd))
        ShowWindow(hwnd, SW_RESTORE);
    SetForegroundWindow(hwnd);
}

void CardMenu(int index) {
    if (index < 0 || index >= static_cast<int>(app->cards.size()))
        return;
    HWND target = app->cards[index].win.hwnd;
    HMENU menu = CreatePopupMenu();
    for (size_t i = 0; i < app->monitors.size(); ++i)
        if (!app->monitors[i].hidden)
            AppendMenuW(menu, MF_STRING, 100 + i, (L"Envoyer vers l'" + [&] {
                            auto s = ScreenLabel(static_cast<int>(i));
                            s[0] = L'é';
                            return s;
                        }()).c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 1, L"Afficher cette fenêtre");
    AppendMenuW(menu, MF_STRING, 2, L"Réduire");
    POINT p;
    GetCursorPos(&p);
    UINT cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, app->hwnd, nullptr);
    DestroyMenu(menu);
    if (cmd >= 100)
        Send({target}, static_cast<int>(cmd - 100));
    else if (cmd == 1)
        ActivateWindow(target);
    else if (cmd == 2)
        ShowWindow(target, SW_MINIMIZE), ScheduleRefresh();
}

void UpdateHover(float x, float y) {
    const Hit* h = HitAt(x, y);
    Action a = h ? h->action : Action::None;
    int i = h ? h->index : -1;
    if (a != app->hoverAction || i != app->hoverIndex) {
        app->hoverAction = a;
        app->hoverIndex = i;
        Invalidate();
    }
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == taskbarCreated && taskbarCreated) {
        AddTrayIcon();
        return 0;
    }
    switch (msg) {
    case WM_PAINT:
        Paint();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        if (app->target)
            app->target->Resize(D2D1::SizeU(LOWORD(l), HIWORD(l)));
        Invalidate();
        return 0;
    case WM_GETMINMAXINFO: {
        auto mm = reinterpret_cast<MINMAXINFO*>(l);
        mm->ptMinTrackSize = {static_cast<LONG>(Px(kMinWidth)), static_cast<LONG>(Px(kMinHeight))};
        return 0;
    }
    case WM_DPICHANGED: {
        app->dpi = static_cast<float>(HIWORD(w));
        if (app->target)
            app->target->SetDpi(app->dpi, app->dpi);
        auto r = reinterpret_cast<RECT*>(l);
        SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_MOUSEMOVE: {
        float x = Dip(GET_X_LPARAM(l)), y = Dip(GET_Y_LPARAM(l));
        if (!app->tracking) {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            app->tracking = true;
        }
        if (app->pressCard >= 0 && (w & MK_LBUTTON)) {
            int dx = GET_X_LPARAM(l) - app->pressPt.x, dy = GET_Y_LPARAM(l) - app->pressPt.y;
            if (!app->dragging && dx * dx + dy * dy > static_cast<int>(Px(6) * Px(6)))
                app->dragging = true;
            if (app->dragging) {
                app->dragPt = {x, y};
                app->dropScreen = -1;
                for (const auto* rects : {&app->screenRects, &app->rowRects})
                    for (size_t i = 0; i < rects->size(); ++i) {
                        const auto& r = (*rects)[i];
                        if (!app->monitors[i].hidden && x >= r.left && x < r.right && y >= r.top && y < r.bottom)
                            app->dropScreen = static_cast<int>(i);
                    }
                Invalidate();
                return 0;
            }
        }
        UpdateHover(x, y);
        return 0;
    }
    case WM_MOUSELEAVE:
        app->tracking = false;
        app->hoverAction = Action::None;
        app->hoverIndex = -1;
        Invalidate();
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT) {
            SetCursor(LoadCursorW(nullptr, app->dragging ? IDC_SIZEALL : app->hoverAction != Action::None ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        const Hit* h = HitAt(Dip(GET_X_LPARAM(l)), Dip(GET_Y_LPARAM(l)));
        downAction = h ? h->action : Action::None;
        downIndex = h ? h->index : -1;
        if (downAction == Action::Card) {
            app->pressCard = downIndex;
            app->pressPt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        }
        SetCapture(hwnd);
        return 0;
    }
    case WM_LBUTTONUP: {
        ReleaseCapture();
        if (app->dragging) {
            int drop = app->dropScreen;
            std::vector<HWND> windows;
            if (app->pressCard >= 0 && app->pressCard < static_cast<int>(app->cards.size())) {
                // Glisser une fenêtre choisie emporte toute la sélection.
                if (app->cards[app->pressCard].selected)
                    windows = SelectedWindows();
                else
                    windows = {app->cards[app->pressCard].win.hwnd};
            }
            app->dragging = false;
            app->pressCard = -1;
            app->dropScreen = -1;
            if (drop >= 0)
                Send(windows, drop);
            Invalidate();
            return 0;
        }
        app->pressCard = -1;
        const Hit* h = HitAt(Dip(GET_X_LPARAM(l)), Dip(GET_Y_LPARAM(l)));
        if (h && h->action == downAction && h->index == downIndex)
            Execute(h->action, h->index);
        downAction = Action::None;
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        const Hit* h = HitAt(Dip(GET_X_LPARAM(l)), Dip(GET_Y_LPARAM(l)));
        downAction = Action::None;
        if (h && h->action == Action::Card && h->index < static_cast<int>(app->cards.size())) {
            auto& c = app->cards[h->index];
            c.selected = !c.selected; // annule la bascule du premier clic
            ActivateWindow(c.win.hwnd);
            Invalidate();
        } else if (h) {
            downAction = h->action; // double clic sur un bouton : traité comme un clic
            downIndex = h->index;
        }
        return 0;
    }
    case WM_RBUTTONUP: {
        const Hit* h = HitAt(Dip(GET_X_LPARAM(l)), Dip(GET_Y_LPARAM(l)));
        if (h && h->action == Action::Card)
            CardMenu(h->index);
        return 0;
    }
    case WM_MOUSEWHEEL:
        app->scroll -= GET_WHEEL_DELTA_WPARAM(w) / 120.f * 80.f;
        Invalidate();
        return 0;
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) {
            bool any = std::any_of(app->cards.begin(), app->cards.end(), [](const Card& c) { return c.selected; });
            if (any)
                Execute(Action::SelectNone, -1);
            else
                HideUi();
        } else if (w == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) {
            Execute(Action::SelectAll, -1);
        } else if (w == VK_F5) {
            RefreshWindows();
        }
        return 0;
    case WM_TIMER:
        if (w == guard::kPendingTimer || w == guard::kSweepTimer) {
            guard::OnTimer(w);
        } else if (w == kRefreshTimer) {
            SetTimer(hwnd, kRefreshTimer, 1000, nullptr);
            RefreshWindows();
        } else if (w == kNoticeTimer) {
            KillTimer(hwnd, kNoticeTimer);
            Invalidate();
        }
        return 0;
    case WM_HOTKEY:
        if (w == kHotShow)
            app->visible && GetForegroundWindow() == hwnd ? HideUi() : ShowUi();
        else if (w == kHotToggle)
            ToggleSecondaryHidden();
        else if (w == kHotRescue)
            RescueEverything();
        return 0;
    case WM_TRAY:
        switch (LOWORD(l)) {
        case NIN_SELECT:
        case NIN_KEYSELECT:
            ShowUi();
            break;
        case WM_CONTEXTMENU:
            ShowMainMenu({GET_X_LPARAM(w), GET_Y_LPARAM(w)});
            break;
        }
        return 0;
    case WM_UPDATE:
        Invalidate();
        return 0;
    case WM_NID_SHOW:
        ShowUi();
        return 0;
    case WM_DISPLAYCHANGE:
        RefreshMonitors();
        ScheduleRefresh();
        return 0;
    case WM_SETTINGCHANGE:
        if (l && wcscmp(reinterpret_cast<const wchar_t*>(l), L"ImmersiveColorSet") == 0) {
            ApplyTheme();
            ApplyWindowTheme();
            Invalidate();
        }
        if (w == SPI_SETWORKAREA) {
            RefreshMonitors();
            ScheduleRefresh();
        }
        return 0;
    case WM_CLOSE:
        HideUi();
        return 0;
    case WM_DESTROY:
        ClearCards();
        guard::Shutdown();
        RemoveTrayIcon();
        for (int id : {kHotShow, kHotToggle, kHotRescue})
            UnregisterHotKey(hwnd, id);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

} // namespace

void ShowUi() {
    const Monitor* home = guard::Home(app->monitors);
    if (home) {
        UINT dx = 96, dy = 96;
        GetDpiForMonitor(home->handle, MDT_EFFECTIVE_DPI, &dx, &dy);
        float k = dx / 96.f;
        bool onHome = MonitorFromWindow(app->hwnd, MONITOR_DEFAULTTONULL) == home->handle;
        if (!app->visible || !onHome) {
            int ww = std::min(static_cast<int>(kWidth * k), Width(home->work) * 94 / 100);
            int wh = std::min(static_cast<int>(kHeight * k), Height(home->work) * 94 / 100);
            if (app->visible && onHome) {
                RECT r;
                GetWindowRect(app->hwnd, &r);
                ww = Width(r), wh = Height(r);
            }
            WINDOWPLACEMENT wp{sizeof(wp)};
            GetWindowPlacement(app->hwnd, &wp);
            if (IsZoomed(app->hwnd) || IsIconic(app->hwnd))
                ShowWindow(app->hwnd, SW_RESTORE);
            int x = home->work.left + (Width(home->work) - ww) / 2, y = home->work.top + (Height(home->work) - wh) / 2;
            SetWindowPos(app->hwnd, nullptr, x, y, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE);
            // Deuxième passe : le changement d'écran a pu modifier l'échelle.
            SetWindowPos(app->hwnd, nullptr, x, y, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    if (IsIconic(app->hwnd))
        ShowWindow(app->hwnd, SW_RESTORE);
    ShowWindow(app->hwnd, SW_SHOW);
    SetForegroundWindow(app->hwnd);
    if (!app->visible) {
        app->visible = true;
        app->scroll = 0;
        RefreshWindows();
        SetTimer(app->hwnd, kRefreshTimer, 1000, nullptr);
    }
    Invalidate();
}

void HideUi() {
    if (!app->visible)
        return;
    app->visible = false;
    app->dragging = false;
    app->pressCard = -1;
    KillTimer(app->hwnd, kRefreshTimer);
    ShowWindow(app->hwnd, SW_HIDE);
    ClearCards(); // libère miniatures et icônes : Nid ne garde presque rien en mémoire en arrière-plan
    if (!app->settings.trayHintShown) {
        app->settings.trayHintShown = true;
        SaveSettings(app->settings);
        TrayBalloon(L"Nid reste actif",
                    L"Il veille sur vos écrans depuis la zone de notification. Ctrl+Alt+N pour le rouvrir.");
    }
}

void ToggleScreenHidden(int index) {
    if (index < 0 || index >= static_cast<int>(app->monitors.size()))
        return;
    const auto& m = app->monitors[index];
    auto ids = app->settings.hidden;
    if (m.hidden) {
        ids.erase(std::remove(ids.begin(), ids.end(), m.id), ids.end());
    } else {
        int visible = static_cast<int>(std::count_if(app->monitors.begin(), app->monitors.end(),
                                                     [](const Monitor& x) { return !x.hidden; }));
        if (visible <= 1) {
            Notice(L"Gardez au moins un écran visible.");
            return;
        }
        ids.push_back(m.id);
    }
    int number = m.number;
    bool hide = !m.hidden;
    SetHidden(std::move(ids));
    std::wstring text = hide ? L"Écran " + std::to_wstring(number) + L" masqué : ses fenêtres reviennent sur l'écran principal."
                             : L"Écran " + std::to_wstring(number) + L" de nouveau disponible.";
    if (app->visible)
        Notice(text);
    else
        TrayBalloon(L"Nid", text);
}

void ToggleSecondaryHidden() {
    bool any = std::any_of(app->monitors.begin(), app->monitors.end(), [](const Monitor& m) { return m.hidden; });
    std::vector<std::wstring> ids;
    if (!any)
        for (const auto& m : app->monitors)
            if (!m.primary)
                ids.push_back(m.id);
    if (!any && ids.empty()) {
        Notice(L"Un seul écran est branché : rien à masquer.");
        return;
    }
    SetHidden(std::move(ids));
    std::wstring text = any ? L"Tous les écrans sont de nouveau disponibles."
                            : L"Écrans secondaires masqués : leurs fenêtres reviennent sur l'écran principal.";
    if (app->visible)
        Notice(text);
    else
        TrayBalloon(L"Nid", text);
}

void RescueEverything() {
    int moved = guard::RescueAll(app->monitors, true);
    std::wstring text = moved ? Plural(moved, L"fenêtre rapatriée", L"fenêtres rapatriées") + L" sur l'écran principal."
                              : L"Toutes les fenêtres sont déjà sur l'écran principal.";
    if (app->visible)
        Notice(text);
    else
        TrayBalloon(L"Nid", text);
    ScheduleRefresh();
}

void Quit() {
    DestroyWindow(app->hwnd);
}

void RelaunchElevated() {
    wchar_t path[MAX_PATH * 2];
    GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    // L'instance actuelle cède sa place avant que la nouvelle ne démarre.
    if (instanceMutex) {
        CloseHandle(instanceMutex);
        instanceMutex = nullptr;
    }
    SHELLEXECUTEINFOW sei{sizeof(sei)};
    sei.lpVerb = L"runas";
    sei.lpFile = path;
    sei.lpParameters = app->visible ? L"" : L"--tray";
    sei.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&sei)) {
        Quit();
        return;
    }
    instanceMutex = CreateMutexW(nullptr, FALSE, kMutexName);
}

int Run(bool startHidden) {
    instanceMutex = CreateMutexW(nullptr, FALSE, kMutexName);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        // Une instance tourne déjà : on lui demande de s'afficher.
        if (HWND other = FindWindowW(kClassName, nullptr)) {
            DWORD pid = 0;
            GetWindowThreadProcessId(other, &pid);
            AllowSetForegroundWindow(pid);
            if (!startHidden)
                PostMessageW(other, WM_NID_SHOW, 0, 0);
        }
        return 0;
    }

    App state;
    app = &state;
    state.settings = LoadSettings();
    CreateDeviceIndependent();
    ApplyTheme();
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    HINSTANCE instance = GetModuleHandleW(nullptr);
    state.appIcon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                                 GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
    WNDCLASSEXW wc{sizeof(wc)};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = kClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE));
    wc.hIconSm = state.appIcon;
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, kClassName, L"Nid", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                                static_cast<int>(kWidth), static_cast<int>(kHeight), nullptr, nullptr, instance, nullptr);
    if (!hwnd)
        return 1;
    state.hwnd = hwnd;
    state.dpi = static_cast<float>(GetDpiForWindow(hwnd));
    // Icônes à la taille exacte de l'échelle de l'écran, pour la barre des tâches et Alt+Tab.
    UINT dpi = GetDpiForWindow(hwnd);
    for (auto [which, metric] : {std::pair{ICON_BIG, SM_CXICON}, std::pair{ICON_SMALL, SM_CXSMICON}}) {
        int size = GetSystemMetricsForDpi(metric, dpi);
        if (auto icon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, size, size, 0)))
            SendMessageW(hwnd, WM_SETICON, which, reinterpret_cast<LPARAM>(icon));
    }
    ApplyWindowTheme();
    // Laisse passer les messages des instances non élevées vers une instance administrateur.
    ChangeWindowMessageFilterEx(hwnd, WM_NID_SHOW, MSGFLT_ALLOW, nullptr);
    ChangeWindowMessageFilterEx(hwnd, taskbarCreated, MSGFLT_ALLOW, nullptr);

    guard::Init(hwnd);
    RefreshMonitors();
    AddTrayIcon();
    state.hotkeysOk = RegisterHotKey(hwnd, kHotShow, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'N') &&
                      RegisterHotKey(hwnd, kHotToggle, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'H') &&
                      RegisterHotKey(hwnd, kHotRescue, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'R');
    if (!startHidden)
        ShowUi();
    WatchUpdates();
    if (!state.hotkeysOk)
        Notice(L"Un raccourci Ctrl+Alt (N, H ou R) est déjà pris par une autre application.", 8000);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    app = nullptr;
    if (instanceMutex)
        CloseHandle(instanceMutex);
    return static_cast<int>(msg.wParam);
}

} // namespace nid::ui
