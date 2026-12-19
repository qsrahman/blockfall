#include "board.h"

namespace blockfall {

Board::Board() {
    clear();
}

void Board::clear() {
    cells_.fill(kEmpty);
}

void Board::fill(Cell value) {
    cells_.fill(value);
}

bool Board::isInside(int x, int y) {
    return x >= 0 && x < kBoardWidth && y >= 0 && y < kBoardHeight;
}

bool Board::isEmpty(int x, int y) const {
    return isInside(x, y) && cells_[index(x, y)] == kEmpty;
}

Board::Cell Board::at(int x, int y) const {
    if (!isInside(x, y)) {
        return kEmpty;
    }
    return cells_[index(x, y)];
}

void Board::set(int x, int y, Cell value) {
    if (!isInside(x, y)) {
        return;
    }
    cells_[index(x, y)] = value;
}

}  // namespace blockfall
