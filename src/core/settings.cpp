#include "core/settings.h"

#include <shlobj.h>

#include <algorithm>

namespace nid {
namespace {

constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

std::wstring IniPath() {
    return AppDataDir() + L"\\settings.ini";
}

} // namespace

std::wstring AppDataDir() {
    PWSTR base = nullptr;
    std::wstring dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_CREATE, nullptr, &base)))
        dir = std::wstring(base) + L"\\Nid";
    CoTaskMemFree(base);
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

Settings LoadSettings() {
    Settings s;
    auto ini = IniPath();
    s.placement = static_cast<Placement>(std::min<UINT>(GetPrivateProfileIntW(L"Nid", L"placement", 1, ini.c_str()), 2));
    s.trayHintShown = GetPrivateProfileIntW(L"Nid", L"trayHint", 0, ini.c_str()) != 0;
    std::wstring buf(8192, L'\0');
    DWORD n = GetPrivateProfileStringW(L"Nid", L"hidden", L"", buf.data(), static_cast<DWORD>(buf.size()), ini.c_str());
    buf.resize(n);
    size_t start = 0;
    while (start < buf.size()) {
        size_t end = buf.find(L'|', start);
        if (end == std::wstring::npos)
            end = buf.size();
        if (end > start)
            s.hidden.push_back(buf.substr(start, end - start));
        start = end + 1;
    }
    return s;
}

void SaveSettings(const Settings& s) {
    auto ini = IniPath();
    WritePrivateProfileStringW(L"Nid", L"placement", std::to_wstring(static_cast<int>(s.placement)).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"Nid", L"trayHint", s.trayHintShown ? L"1" : L"0", ini.c_str());
    std::wstring joined;
    for (const auto& id : s.hidden)
        joined += (joined.empty() ? L"" : L"|") + id;
    WritePrivateProfileStringW(L"Nid", L"hidden", joined.c_str(), ini.c_str());
}

bool AutostartEnabled() {
    return RegGetValueW(HKEY_CURRENT_USER, kRunKey, L"Nid", RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}

void SetAutostart(bool enabled) {
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
        return;
    if (enabled) {
        wchar_t path[MAX_PATH * 2];
        GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
        std::wstring cmd = L"\"" + std::wstring(path) + L"\" --tray";
        RegSetValueExW(key, L"Nid", 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd.c_str()),
                       static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(key, L"Nid");
    }
    RegCloseKey(key);
}

} // namespace nid
