#pragma once
#include <windows.h>

#include <string>
#include <vector>

#include "core/monitors.h"

namespace nid {

// Une fenêtre d'application, comme dans Alt+Tab.
struct AppWindow {
    HWND hwnd = nullptr;
    DWORD pid = 0;
    std::wstring title;
    std::wstring app;  // « Google Chrome », « Explorateur Windows »…
    RECT frame{};      // bords visibles ; position restaurée si la fenêtre est réduite
    bool minimized = false;
    bool maximized = false;
    bool locked = false; // lancée en administrateur alors que Nid ne l'est pas : Windows refuse de la déplacer
};

enum class Placement {
    Keep,     // même taille, centrée sur l'écran
    Tile,     // l'écran est partagé entre les fenêtres
    Maximize, // chacune prend tout l'écran
};

std::vector<AppWindow> EnumerateWindows(HWND self);

// Fenêtres visibles de premier niveau (boîtes de dialogue et écrans de démarrage compris) :
// celles que la protection d'écran masqué doit rapatrier.
bool IsGuardable(HWND hwnd, HWND self);

// Écran qui contient la fenêtre, ou celui où elle reviendra si elle est réduite.
HMONITOR MonitorOfWindow(HWND hwnd);

// Place les fenêtres sur l'écran. `below` : fenêtre sous laquelle les ranger (Nid lui-même,
// pour qu'elles apparaissent juste derrière l'interface). Renvoie le nombre de fenêtres refusées.
int Arrange(const std::vector<HWND>& windows, const Monitor& target, Placement placement, HWND below);

// Ramène une fenêtre sur l'écran cible sans l'activer, en gardant sa taille et son état
// (agrandie, réduite). Utilisé par la protection et par « Tout rapatrier ».
bool Rescue(HWND hwnd, const Monitor& target);

bool SelfElevated();

} // namespace nid
