#include "core/monitors.h"

#include <algorithm>
#include <map>

namespace nid {
namespace {

struct DisplayInfo {
    std::wstring path;
    std::wstring friendly;
};

// Associe \\.\DISPLAYn au nom commercial et au chemin stable de l'écran.
std::map<std::wstring, DisplayInfo> QueryDisplays() {
    std::map<std::wstring, DisplayInfo> out;
    UINT32 pathCount = 0, modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS)
        return out;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr) !=
        ERROR_SUCCESS)
        return out;
    paths.resize(pathCount);
    for (const auto& p : paths) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        source.header.size = sizeof(source);
        source.header.adapterId = p.sourceInfo.adapterId;
        source.header.id = p.sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS)
            continue;
        DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
        target.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
        target.header.size = sizeof(target);
        target.header.adapterId = p.targetInfo.adapterId;
        target.header.id = p.targetInfo.id;
        if (DisplayConfigGetDeviceInfo(&target.header) != ERROR_SUCCESS)
            continue;
        out[source.viewGdiDeviceName] = {target.monitorDevicePath, target.monitorFriendlyDeviceName};
    }
    return out;
}

BOOL CALLBACK Collect(HMONITOR handle, HDC, LPRECT, LPARAM param) {
    auto& list = *reinterpret_cast<std::vector<Monitor>*>(param);
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(handle, &info))
        return TRUE;
    Monitor m;
    m.handle = handle;
    m.device = info.szDevice;
    m.bounds = info.rcMonitor;
    m.work = info.rcWork;
    m.primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
    list.push_back(std::move(m));
    return TRUE;
}

} // namespace

int Width(const RECT& r) {
    return r.right - r.left;
}
int Height(const RECT& r) {
    return r.bottom - r.top;
}

std::vector<Monitor> EnumerateMonitors() {
    std::vector<Monitor> list;
    EnumDisplayMonitors(nullptr, nullptr, Collect, reinterpret_cast<LPARAM>(&list));
    // Ordre de lecture : de gauche à droite, puis de haut en bas.
    std::sort(list.begin(), list.end(), [](const Monitor& a, const Monitor& b) {
        if (a.bounds.left != b.bounds.left)
            return a.bounds.left < b.bounds.left;
        return a.bounds.top < b.bounds.top;
    });
    auto displays = QueryDisplays();
    for (size_t i = 0; i < list.size(); ++i) {
        auto& m = list[i];
        m.number = static_cast<int>(i) + 1;
        // Le numéro Windows (\\.\DISPLAY2 → 2) est celui que montre « Identifier » dans les paramètres.
        if (auto pos = m.device.find_last_not_of(L"0123456789"); pos != std::wstring::npos && pos + 1 < m.device.size())
            m.number = _wtoi(m.device.c_str() + pos + 1);
        auto it = displays.find(m.device);
        if (it != displays.end()) {
            m.id = it->second.path;
            m.name = it->second.friendly;
        }
        if (m.id.empty())
            m.id = m.device;
        if (m.name.empty())
            m.name = L"Écran " + std::to_wstring(m.number);
    }
    return list;
}

} // namespace nid
