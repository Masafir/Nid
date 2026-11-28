#include "core/layout.h"

#include <algorithm>
#include <cmath>

namespace nid {

std::vector<RECT> TileRects(const RECT& area, int count) {
    std::vector<RECT> out;
    if (count <= 0)
        return out;
    const int w = area.right - area.left, h = area.bottom - area.top;
    const bool portrait = h > w;

    int cols, rows;
    if (count <= 3) {
        cols = portrait ? 1 : count;
        rows = portrait ? count : 1;
    } else {
        cols = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(count))));
        rows = (count + cols - 1) / cols;
        if (portrait)
            std::swap(cols, rows);
    }

    // Découpe sur des bornes entières pour que les fenêtres se touchent sans se chevaucher.
    auto edge = [](int origin, int length, int i, int n) { return origin + static_cast<int>(std::lround(double(length) * i / n)); };
    int placed = 0;
    for (int r = 0; r < rows && placed < count; ++r) {
        int inRow = std::min(cols, count - placed);
        if (portrait) {
            // Sur un écran vertical, on remplit par colonnes.
            inRow = std::min(rows, count - placed);
            for (int i = 0; i < inRow; ++i)
                out.push_back({edge(area.left, w, r, cols), edge(area.top, h, i, inRow),
                               edge(area.left, w, r + 1, cols), edge(area.top, h, i + 1, inRow)});
            placed += inRow;
            continue;
        }
        for (int c = 0; c < inRow; ++c)
            out.push_back({edge(area.left, w, c, inRow), edge(area.top, h, r, rows), edge(area.left, w, c + 1, inRow),
                           edge(area.top, h, r + 1, rows)});
        placed += inRow;
    }
    return out;
}

} // namespace nid
