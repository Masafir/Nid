#pragma once
#include <windows.h>

#include <vector>

#include "core/monitors.h"

// Protection des écrans masqués : toute fenêtre qui apparaît (ou atterrit) sur un écran
// marqué « masqué » est ramenée sur l'écran d'accueil, sans prendre le focus.
// Les crochets d'évènements ne sont posés que lorsqu'au moins un écran est masqué.
namespace nid::guard {

constexpr UINT_PTR kPendingTimer = 0x4E01;
constexpr UINT_PTR kSweepTimer = 0x4E02;

void Init(HWND owner);
void Shutdown();

// À appeler à chaque changement d'écrans ou de masquage.
void Update(const std::vector<Monitor>& monitors);

// L'écran d'accueil : le principal s'il est visible, sinon le premier écran visible.
const Monitor* Home(const std::vector<Monitor>& monitors);

void OnTimer(UINT_PTR id);

// Ramène sur l'écran d'accueil les fenêtres des écrans masqués (ou de tous les autres écrans
// si `everything`). Renvoie le nombre de fenêtres déplacées.
int RescueAll(const std::vector<Monitor>& monitors, bool everything);

} // namespace nid::guard
