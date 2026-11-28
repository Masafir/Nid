#pragma once
#include <windows.h>

#include <vector>

namespace nid {

// Partage une zone entre n fenêtres :
//  1 → tout l'écran ; 2 → deux moitiés ; 3 → trois colonnes (trois rangées sur un écran vertical) ;
//  4 → quatre carrés ; au-delà, une grille dont la dernière rangée s'étire.
std::vector<RECT> TileRects(const RECT& area, int count);

} // namespace nid
