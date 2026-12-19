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

    void lock(const PieceCells& cells, Cell value);
    void lock(const Piece& piece);

    bool isRowFull(int y) const;
    int clearFullRows();
    bool hasOccupiedCellInHiddenRows() const;

private:
    static constexpr std::size_t index(int x, int y) {
        return static_cast<std::size_t>(y * kBoardWidth + x);
    }

    void clearRow(int y);
    void copyRow(int fromY, int toY);

    std::array<Cell, kBoardWidth * kBoardHeight> cells_{};
};

}  // namespace blockfall
