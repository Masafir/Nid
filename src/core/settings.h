#pragma once
#include <string>
#include <vector>

#include "core/window_ops.h"

namespace nid {

struct Settings {
    Placement placement = Placement::Tile;
    std::vector<std::wstring> hidden; // identifiants des écrans masqués
    bool trayHintShown = false;
};

std::wstring AppDataDir();
Settings LoadSettings();
void SaveSettings(const Settings& s);

bool AutostartEnabled();
void SetAutostart(bool enabled);

} // namespace nid
