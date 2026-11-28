#include "core/window_ops.h"

#include <dwmapi.h>

#include <algorithm>
#include <map>

#include "core/layout.h"

namespace nid {
namespace {

// Fenêtres de l'interface Windows elle-même : bureau, barres des tâches, menus, aperçus…
constexpr const wchar_t* kShellClasses[] = {
    L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"#32768", L"tooltips_class32",
    L"NotifyIconOverflowWindow", L"TopLevelWindowForOverflowXamlIsland", L"XamlExplorerHostIslandWindow",
    L"Shell_InputSwitchTopLevelWindow", L"ForegroundStaging", L"MultitaskingViewFrame", L"TaskListThumbnailWnd",
    L"Windows.UI.Core.CoreWindow", L"Windows.UI.Composition.DesktopWindowContentBridge", L"SysShadow",
    L"IME", L"MSCTFIME UI", L"EdgeUiInputTopWndClass", L"NativeHWNDHost",
};

bool IsShellClass(HWND hwnd) {
    wchar_t cls[128];
    if (!GetClassNameW(hwnd, cls, ARRAYSIZE(cls)))
        return true;
    for (auto c : kShellClasses)
        if (_wcsicmp(cls, c) == 0)
            return true;
    return false;
}

bool IsCloaked(HWND hwnd) {
    DWORD cloaked = 0;
    return SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked;
}

RECT VisibleFrame(HWND hwnd) {
    RECT r{};
    if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof(r))))
        GetWindowRect(hwnd, &r);
    return r;
}

// Décalage entre coordonnées « espace de travail » (WINDOWPLACEMENT) et coordonnées écran.
POINT WorkspaceOffset(HWND hwnd) {
    if (GetWindowLongW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)
        return {0, 0};
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &mi);
    return {mi.rcWork.left - mi.rcMonitor.left, mi.rcWork.top - mi.rcMonitor.top};
}

RECT Offset(RECT r, int dx, int dy) {
    OffsetRect(&r, dx, dy);
    return r;
}

std::wstring Title(HWND hwnd) {
    wchar_t buf[512];
    int n = GetWindowTextW(hwnd, buf, ARRAYSIZE(buf));
    return std::wstring(buf, std::max(n, 0));
}

bool ProcessElevated(DWORD pid) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process)
        return false;
    bool elevated = false;
    HANDLE token = nullptr;
    if (OpenProcessToken(process, TOKEN_QUERY, &token)) {
        TOKEN_ELEVATION e{};
        DWORD size = 0;
        if (GetTokenInformation(token, TokenElevation, &e, sizeof(e), &size))
            elevated = e.TokenIsElevated != 0;
        CloseHandle(token);
    } else if (GetLastError() == ERROR_ACCESS_DENIED) {
        elevated = true; // jeton inaccessible : processus plus privilégié que nous
    }
    CloseHandle(process);
    return elevated;
}

std::wstring Describe(const std::wstring& path) {
    DWORD handle = 0, size = GetFileVersionInfoSizeW(path.c_str(), &handle);
    if (size) {
        std::vector<BYTE> data(size);
        if (GetFileVersionInfoW(path.c_str(), 0, size, data.data())) {
            struct Lang {
                WORD lang, cp;
            }* langs = nullptr;
            UINT len = 0;
            if (VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&langs), &len) &&
                len >= sizeof(Lang)) {
                wchar_t key[64];
                swprintf_s(key, L"\\StringFileInfo\\%04x%04x\\FileDescription", langs[0].lang, langs[0].cp);
                wchar_t* value = nullptr;
                if (VerQueryValueW(data.data(), key, reinterpret_cast<void**>(&value), &len) && value && *value)
                    return value;
            }
        }
    }
    auto slash = path.find_last_of(L"\\/");
    std::wstring name = slash == std::wstring::npos ? path : path.substr(slash + 1);
    if (auto dot = name.find_last_of(L'.'); dot != std::wstring::npos)
        name.resize(dot);
    return name;
}

struct ProcessInfo {
    std::wstring app;
    bool locked = false;
    bool frameHost = false;
};

const ProcessInfo& InfoFor(DWORD pid) {
    static std::map<DWORD, ProcessInfo> cache;
    if (auto it = cache.find(pid); it != cache.end())
        return it->second;
    if (cache.size() > 512)
        cache.clear();
    ProcessInfo info;
    if (HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        wchar_t path[MAX_PATH * 2];
        DWORD len = ARRAYSIZE(path);
        if (QueryFullProcessImageNameW(process, 0, path, &len)) {
            info.app = Describe(path);
            std::wstring p(path, len);
            info.frameHost = p.size() >= 24 && _wcsicmp(p.c_str() + p.size() - 24, L"ApplicationFrameHost.exe") == 0;
        }
        CloseHandle(process);
    }
    info.locked = !SelfElevated() && ProcessElevated(pid);
    return cache.emplace(pid, std::move(info)).first->second;
}

bool Hung(HWND hwnd) {
    return IsHungAppWindow(hwnd) != FALSE;
}

// Place la fenêtre pour que ses bords visibles occupent `want`. Deux passes quand elle change
// d'écran : la nouvelle échelle (DPI) peut lui faire changer de taille d'elle-même.
void SetVisibleFrame(HWND hwnd, const RECT& want, HWND below) {
    HMONITOR before = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    // Synchrone (les fenêtres bloquées sont écartées avant) : la passe suivante mesure le résultat.
    UINT flags = SWP_NOACTIVATE | SWP_NOOWNERZORDER | (below ? 0 : SWP_NOZORDER);
    for (int pass = 0; pass < 2; ++pass) {
        RECT outer{};
        GetWindowRect(hwnd, &outer);
        RECT vis = VisibleFrame(hwnd);
        int l = vis.left - outer.left, t = vis.top - outer.top;
        int r = outer.right - vis.right, b = outer.bottom - vis.bottom;
        // Marges invisibles (ombres) : jamais négatives ni démesurées.
        if (l < 0 || l > 32 || t < 0 || t > 32 || r < 0 || r > 32 || b < 0 || b > 32)
            l = t = r = b = 0;
        SetWindowPos(hwnd, below ? below : nullptr, want.left - l, want.top - t, Width(want) + l + r,
                     Height(want) + t + b, flags);
        if (MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) == before)
            break;
        before = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    }
}

RECT Centered(const RECT& frame, const RECT& work) {
    int w = std::min(Width(frame), Width(work)), h = std::min(Height(frame), Height(work));
    int x = work.left + (Width(work) - w) / 2, y = work.top + (Height(work) - h) / 2;
    return {x, y, x + w, y + h};
}

// Même position relative sur l'écran d'arrivée, réduite si besoin pour tenir.
RECT Mapped(const RECT& frame, const MONITORINFO& from, const RECT& work) {
    int w = std::min(Width(frame), Width(work)), h = std::min(Height(frame), Height(work));
    double fx = Width(from.rcWork) > w ? double(frame.left - from.rcWork.left) / (Width(from.rcWork) - w) : 0.5;
    double fy = Height(from.rcWork) > h ? double(frame.top - from.rcWork.top) / (Height(from.rcWork) - h) : 0.5;
    fx = std::clamp(fx, 0.0, 1.0);
    fy = std::clamp(fy, 0.0, 1.0);
    int x = work.left + static_cast<int>((Width(work) - w) * fx);
    int y = work.top + static_cast<int>((Height(work) - h) * fy);
    return {x, y, x + w, y + h};
}

} // namespace

bool SelfElevated() {
    static int elevated = -1;
    if (elevated < 0)
        elevated = ProcessElevated(GetCurrentProcessId()) ? 1 : 0;
    return elevated == 1;
}

bool IsGuardable(HWND hwnd, HWND self) {
    if (!hwnd || hwnd == self || !IsWindowVisible(hwnd) || GetAncestor(hwnd, GA_ROOT) != hwnd)
        return false;
    LONG style = GetWindowLongW(hwnd, GWL_STYLE), ex = GetWindowLongW(hwnd, GWL_EXSTYLE);
    if (style & WS_CHILD)
        return false;
    if ((ex & WS_EX_TOOLWINDOW) && !(ex & WS_EX_APPWINDOW))
        return false;
    if (ex & (WS_EX_NOACTIVATE | WS_EX_TRANSPARENT))
        return false;
    if (IsShellClass(hwnd) || IsCloaked(hwnd))
        return false;
    RECT r = VisibleFrame(hwnd);
    if (!IsIconic(hwnd) && (Width(r) < 40 || Height(r) < 40))
        return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    return pid != GetCurrentProcessId();
}

HMONITOR MonitorOfWindow(HWND hwnd) {
    if (IsIconic(hwnd)) {
        WINDOWPLACEMENT wp{sizeof(wp)};
        if (GetWindowPlacement(hwnd, &wp)) {
            POINT o = WorkspaceOffset(hwnd);
            RECT r = Offset(wp.rcNormalPosition, o.x, o.y);
            return MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST);
        }
    }
    return MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
}

std::vector<AppWindow> EnumerateWindows(HWND self) {
    struct Ctx {
        HWND self;
        std::vector<AppWindow> list;
    } ctx{self, {}};
    EnumWindows(
        [](HWND hwnd, LPARAM param) -> BOOL {
            auto& c = *reinterpret_cast<Ctx*>(param);
            if (!IsGuardable(hwnd, c.self))
                return TRUE;
            // Comme Alt+Tab : les fenêtres possédées (boîtes de dialogue) suivent leur propriétaire.
            LONG ex = GetWindowLongW(hwnd, GWL_EXSTYLE);
            if (GetWindow(hwnd, GW_OWNER) && !(ex & WS_EX_APPWINDOW))
                return TRUE;
            AppWindow w;
            w.hwnd = hwnd;
            w.title = Title(hwnd);
            if (w.title.empty())
                return TRUE;
            GetWindowThreadProcessId(hwnd, &w.pid);
            const auto& info = InfoFor(w.pid);
            w.app = info.frameHost || info.app.empty() ? w.title : info.app;
            w.locked = info.locked;
            w.minimized = IsIconic(hwnd) != FALSE;
            w.maximized = IsZoomed(hwnd) != FALSE;
            if (w.minimized) {
                WINDOWPLACEMENT wp{sizeof(wp)};
                GetWindowPlacement(hwnd, &wp);
                POINT o = WorkspaceOffset(hwnd);
                w.frame = Offset(wp.rcNormalPosition, o.x, o.y);
            } else {
                w.frame = VisibleFrame(hwnd);
            }
            c.list.push_back(std::move(w));
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&ctx));
    return ctx.list;
}

int Arrange(const std::vector<HWND>& windows, const Monitor& target, Placement placement, HWND below) {
    int refused = 0;
    std::vector<HWND> movable;
    for (HWND h : windows) {
        if (!IsWindow(h) || Hung(h)) {
            ++refused;
            continue;
        }
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (InfoFor(pid).locked) {
            ++refused;
            continue;
        }
        movable.push_back(h);
    }
    auto tiles = placement == Placement::Tile ? TileRects(target.work, static_cast<int>(movable.size()))
                                              : std::vector<RECT>{};
    for (size_t i = 0; i < movable.size(); ++i) {
        HWND h = movable[i];
        // Une fenêtre réduite ou agrandie est d'abord rendue à sa taille normale.
        if (IsIconic(h) || IsZoomed(h))
            ShowWindow(h, SW_SHOWNOACTIVATE);
        RECT frame = VisibleFrame(h);
        switch (placement) {
        case Placement::Tile:
            SetVisibleFrame(h, tiles[i], below);
            break;
        case Placement::Keep:
            SetVisibleFrame(h, Centered(frame, target.work), below);
            break;
        case Placement::Maximize: {
            // Taille raisonnable à la restauration, puis plein écran sur cet écran.
            RECT normal = frame;
            if (Width(normal) > Width(target.work) * 9 / 10 || Height(normal) > Height(target.work) * 9 / 10)
                normal = {0, 0, Width(target.work) * 2 / 3, Height(target.work) * 2 / 3};
            SetVisibleFrame(h, Centered(normal, target.work), below);
            ShowWindow(h, SW_MAXIMIZE);
            break;
        }
        }
        // Rangée juste sous Nid : visible dès que l'interface est fermée.
        if (below)
            SetWindowPos(h, below, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
    }
    if (placement == Placement::Maximize && below && IsWindowVisible(below))
        SetForegroundWindow(below); // SW_MAXIMIZE active la fenêtre : Nid reprend la main.
    return refused;
}

bool Rescue(HWND hwnd, const Monitor& target) {
    if (Hung(hwnd))
        return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (InfoFor(pid).locked)
        return false;
    WINDOWPLACEMENT wp{sizeof(wp)};
    if (!GetWindowPlacement(hwnd, &wp))
        return false;
    POINT o = WorkspaceOffset(hwnd);
    RECT normal = Offset(wp.rcNormalPosition, o.x, o.y);
    MONITORINFO from{sizeof(from)};
    GetMonitorInfoW(MonitorFromRect(&normal, MONITOR_DEFAULTTONEAREST), &from);
    RECT moved = Mapped(normal, from, target.work);

    if (!IsIconic(hwnd) && !IsZoomed(hwnd)) {
        RECT vis = VisibleFrame(hwnd);
        GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &from);
        SetVisibleFrame(hwnd, Mapped(vis, from, target.work), nullptr);
        return true;
    }
    if (IsZoomed(hwnd)) {
        // Agrandie : sans la restaurer (ce qui l'activerait), on déplace sa position de restauration
        // puis la fenêtre agrandie elle-même ; Windows la garde agrandie sur l'écran cible.
        wp.rcNormalPosition = Offset(moved, -o.x, -o.y);
        wp.showCmd = SW_SHOWNA;
        SetWindowPlacement(hwnd, &wp);
        RECT outer{}, vis = VisibleFrame(hwnd);
        GetWindowRect(hwnd, &outer);
        int l = vis.left - outer.left, t = vis.top - outer.top;
        int r = outer.right - vis.right, b = outer.bottom - vis.bottom;
        SetWindowPos(hwnd, nullptr, target.work.left - l, target.work.top - t, Width(target.work) + l + r,
                     Height(target.work) + t + b, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        return true;
    }
    // Réduite : seule sa position de restauration change, elle reste dans la barre des tâches.
    wp.rcNormalPosition = Offset(moved, -o.x, -o.y);
    wp.showCmd = SW_SHOWMINNOACTIVE;
    wp.flags |= WPF_ASYNCWINDOWPLACEMENT;
    return SetWindowPlacement(hwnd, &wp) != FALSE;
}

} // namespace nid
