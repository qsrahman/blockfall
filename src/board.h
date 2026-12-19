#pragma once

#include "game_types.h"

#include <array>
#include <cstdint>

namespace blockfall {

class Board {
public:
    using Cell = std::uint8_t;
    static constexpr Cell kEmpty = 0;

    Board();

    void clear();
    void fill(Cell value);

    static constexpr int width() { return kBoardWidth; }
    static constexpr int height() { return kBoardHeight; }
    static constexpr int visibleHeight() { return kVisibleRows; }
    static constexpr int hiddenRows() { return kHiddenRows; }

    static bool isInside(int x, int y);
    bool isEmpty(int x, int y) const;
    Cell at(int x, int y) const;
    void set(int x, int y, Cell value);

private:
    static constexpr std::size_t index(int x, int y) {
        return static_cast<std::size_t>(y * kBoardWidth + x);
    }

    std::array<Cell, kBoardWidth * kBoardHeight> cells_{};
};

}  // namespace blockfall
