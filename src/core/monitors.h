#pragma once
#include <windows.h>

#include <string>
#include <vector>

namespace nid {

// Un écran tel que Windows le voit. `id` est stable d'un démarrage à l'autre (chemin du
// périphérique d'affichage), contrairement à \\.\DISPLAYn qui peut changer.
struct Monitor {
    HMONITOR handle = nullptr;
    std::wstring id;
    std::wstring device; // \\.\DISPLAY1
    std::wstring name;   // « DELL U2720Q », ou « Écran 2 » à défaut
    RECT bounds{};       // pixels physiques
    RECT work{};         // sans la barre des tâches
    bool primary = false;
    bool hidden = false; // masqué par l'utilisateur : utilisé par un autre ordinateur
    int number = 0;      // numéro affiché (1, 2…)
};

std::vector<Monitor> EnumerateMonitors();

int Width(const RECT& r);
int Height(const RECT& r);

} // namespace nid
