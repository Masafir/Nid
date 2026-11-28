#include "core/guard.h"

#include <algorithm>

#include "core/window_ops.h"

namespace nid::guard {
namespace {

struct Pending {
    HWND hwnd;
    ULONGLONG due;
    int checks; // une fenêtre est revérifiée : beaucoup d'applications se repositionnent après l'affichage
};

HWND owner = nullptr;
std::vector<Monitor> current;
std::vector<HWINEVENTHOOK> hooks;
std::vector<Pending> pending;

bool AnyHidden() {
    return std::any_of(current.begin(), current.end(), [](const Monitor& m) { return m.hidden; });
}

const Monitor* Find(HMONITOR h) {
    for (const auto& m : current)
        if (m.handle == h)
            return &m;
    return nullptr;
}

void Queue(HWND hwnd, ULONGLONG delay, int checks) {
    ULONGLONG due = GetTickCount64() + delay;
    for (auto& p : pending)
        if (p.hwnd == hwnd) {
            p.due = std::min(p.due, due);
            p.checks = std::max(p.checks, checks);
            return;
        }
    pending.push_back({hwnd, due, checks});
    SetTimer(owner, kPendingTimer, static_cast<UINT>(delay), nullptr);
}

void CALLBACK OnEvent(HWINEVENTHOOK, DWORD, HWND hwnd, LONG object, LONG child, DWORD, DWORD) {
    if (object != OBJID_WINDOW || child != CHILDID_SELF || !hwnd)
        return;
    Queue(hwnd, 60, 3);
}

// Renvoie vrai si la fenêtre était sur un écran masqué.
bool Check(HWND hwnd) {
    if (!IsGuardable(hwnd, owner))
        return false;
    const Monitor* on = Find(MonitorOfWindow(hwnd));
    if (!on || !on->hidden)
        return false;
    const Monitor* home = Home(current);
    return home && Rescue(hwnd, *home);
}

void InstallHooks() {
    if (!hooks.empty())
        return;
    constexpr DWORD flags = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS;
    hooks.push_back(SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_SHOW, nullptr, OnEvent, 0, 0, flags));
    hooks.push_back(SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, OnEvent, 0, 0, flags));
    hooks.push_back(SetWinEventHook(EVENT_SYSTEM_MOVESIZEEND, EVENT_SYSTEM_MOVESIZEEND, nullptr, OnEvent, 0, 0, flags));
    hooks.push_back(SetWinEventHook(EVENT_SYSTEM_MINIMIZEEND, EVENT_SYSTEM_MINIMIZEEND, nullptr, OnEvent, 0, 0, flags));
    // Filet de sécurité pour les déplacements qui ne déclenchent aucun évènement.
    SetTimer(owner, kSweepTimer, 1500, nullptr);
}

void RemoveHooks() {
    for (auto h : hooks)
        if (h)
            UnhookWinEvent(h);
    hooks.clear();
    pending.clear();
    if (owner) {
        KillTimer(owner, kSweepTimer);
        KillTimer(owner, kPendingTimer);
    }
}

} // namespace

void Init(HWND hwnd) {
    owner = hwnd;
}

void Shutdown() {
    RemoveHooks();
    owner = nullptr;
}

const Monitor* Home(const std::vector<Monitor>& monitors) {
    for (const auto& m : monitors)
        if (m.primary && !m.hidden)
            return &m;
    for (const auto& m : monitors)
        if (!m.hidden)
            return &m;
    return monitors.empty() ? nullptr : &monitors.front();
}

void Update(const std::vector<Monitor>& monitors) {
    current = monitors;
    if (AnyHidden() && Home(current) && !Home(current)->hidden) {
        InstallHooks();
        RescueAll(current, false);
    } else {
        RemoveHooks();
    }
}

void OnTimer(UINT_PTR id) {
    if (id == kSweepTimer) {
        RescueAll(current, false);
        return;
    }
    if (id != kPendingTimer)
        return;
    KillTimer(owner, kPendingTimer);
    ULONGLONG now = GetTickCount64(), next = ~0ull;
    std::vector<Pending> later;
    for (auto p : pending) {
        if (p.due > now) {
            later.push_back(p);
            next = std::min(next, p.due);
            continue;
        }
        if (!IsWindow(p.hwnd))
            continue;
        Check(p.hwnd);
        if (--p.checks > 0) {
            p.due = now + 400;
            later.push_back(p);
            next = std::min(next, p.due);
        }
    }
    pending = std::move(later);
    if (!pending.empty())
        SetTimer(owner, kPendingTimer, static_cast<UINT>(std::max<ULONGLONG>(next - now, 10)), nullptr);
}

int RescueAll(const std::vector<Monitor>& monitors, bool everything) {
    const Monitor* home = Home(monitors);
    if (!home || home->hidden)
        return 0;
    struct Ctx {
        const std::vector<Monitor>* monitors;
        const Monitor* home;
        bool everything;
        int moved;
    } ctx{&monitors, home, everything, 0};
    EnumWindows(
        [](HWND hwnd, LPARAM param) -> BOOL {
            auto& c = *reinterpret_cast<Ctx*>(param);
            if (!IsGuardable(hwnd, owner))
                return TRUE;
            HMONITOR on = MonitorOfWindow(hwnd);
            if (on == c.home->handle)
                return TRUE;
            bool hidden = std::any_of(c.monitors->begin(), c.monitors->end(),
                                      [&](const Monitor& m) { return m.handle == on && m.hidden; });
            if ((c.everything || hidden) && Rescue(hwnd, *c.home))
                ++c.moved;
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&ctx));
    return ctx.moved;
}

} // namespace nid::guard
