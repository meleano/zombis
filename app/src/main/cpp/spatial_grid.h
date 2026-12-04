#pragma once

#include <cstdint>
#include <vector>
#include <algorithm>
#include <cmath>

namespace hz {

// Zero-allocation per-frame Uniform Spatial Hash Grid (counting-sort flat CSR layout)
// Enables O(1) neighbor flocking & bullet/explosion hit checks even with 20,000+ zombies!
class SpatialGrid {
public:
    static constexpr int COLS = 32;   // Covers X in [-16, +16] -> 1.0m cell width
    static constexpr int ROWS = 128;  // Covers Z in [-12, +116] -> 1.0m cell depth
    static constexpr int CELLS = COLS * ROWS;
    static constexpr float MIN_X = -16.0f;
    static constexpr float MIN_Z = -12.0f;
    static constexpr float CELL_SIZE = 1.0f;
    static constexpr float INV_CELL = 1.0f / CELL_SIZE;

    int cellStart[CELLS + 1];
    int cellCursor[CELLS];
    std::vector<uint32_t> indices;

    void clear() {
        for (int i = 0; i <= CELLS; ++i) cellStart[i] = 0;
        indices.clear();
    }

    inline int cellCoordX(float x) const {
        int cx = static_cast<int>(std::floor((x - MIN_X) * INV_CELL));
        return cx < 0 ? 0 : (cx >= COLS ? COLS - 1 : cx);
    }

    inline int cellCoordZ(float z) const {
        int cz = static_cast<int>(std::floor((z - MIN_Z) * INV_CELL));
        return cz < 0 ? 0 : (cz >= ROWS ? ROWS - 1 : cz);
    }

    inline int cellIndex(float x, float z) const {
        return cellCoordZ(z) * COLS + cellCoordX(x);
    }

    void build(const float* xs, const float* zs, size_t count) {
        for (int i = 0; i <= CELLS; ++i) cellStart[i] = 0;

        // Pass 1: count entities per cell
        for (size_t i = 0; i < count; ++i) {
            int cid = cellIndex(xs[i], zs[i]);
            cellStart[cid + 1]++;
        }

        // Prefix sum
        for (int i = 0; i < CELLS; ++i) {
            cellStart[i + 1] += cellStart[i];
            cellCursor[i] = cellStart[i];
        }

        indices.resize(count);

        // Pass 2: scatter indices
        for (size_t i = 0; i < count; ++i) {
            int cid = cellIndex(xs[i], zs[i]);
            indices[cellCursor[cid]++] = static_cast<uint32_t>(i);
        }
    }

    template <typename Fn>
    void queryRadius(float x, float z, float radius, Fn&& fn) const {
        int x0 = cellCoordX(x - radius);
        int x1 = cellCoordX(x + radius);
        int z0 = cellCoordZ(z - radius);
        int z1 = cellCoordZ(z + radius);
        for (int cz = z0; cz <= z1; ++cz) {
            int rowOff = cz * COLS;
            for (int cx = x0; cx <= x1; ++cx) {
                int cid = rowOff + cx;
                int start = cellStart[cid];
                int end = cellStart[cid + 1];
                for (int k = start; k < end; ++k) {
                    if (!fn(indices[k])) return;
                }
            }
        }
    }
};

} // namespace hz
