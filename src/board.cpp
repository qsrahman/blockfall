#include "board.h"

#include "piece.h"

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
    // Out-of-bounds writes are a safe no-op so callers need no separate bounds guard.
    if (!isInside(x, y)) {
        return;
    }
    cells_[index(x, y)] = value;
}

void Board::lock(const PieceCells& cells, Cell value) {
    for (const CellPosition& cell : cells) {
        set(cell.x, cell.y, value);
    }
}

void Board::lock(const Piece& piece) {
    lock(boardCells(piece), cellFor(piece.type));
}

bool Board::isRowFull(int y) const {
    if (y < 0 || y >= kBoardHeight) {
        return false;
    }
    for (int x = 0; x < kBoardWidth; ++x) {
        if (cells_[index(x, y)] == kEmpty) {
            return false;
        }
    }
    return true;
}

void Board::clearRow(int y) {
    for (int x = 0; x < kBoardWidth; ++x) {
        cells_[index(x, y)] = kEmpty;
    }
}

void Board::copyRow(int fromY, int toY) {
    if (fromY == toY) {
        return;
    }
    for (int x = 0; x < kBoardWidth; ++x) {
        cells_[index(x, toY)] = cells_[index(x, fromY)];
    }
}

int Board::clearFullRows() {
    // Compact in one bottom-up pass: skip full rows, copy remaining rows down, clear top.
    int writeY = kBoardHeight - 1;
    int cleared = 0;

    for (int readY = kBoardHeight - 1; readY >= 0; --readY) {
        if (isRowFull(readY)) {
            ++cleared;
            continue;
        }
        if (writeY != readY) {
            copyRow(readY, writeY);
        }
        --writeY;
    }

    while (writeY >= 0) {
        clearRow(writeY);
        --writeY;
    }

    return cleared;
}

bool Board::hasOccupiedCellInHiddenRows() const {
    // Locked cells above the visible field mean the stack reached the ceiling (top-out).
    for (int y = 0; y < kHiddenRows; ++y) {
        for (int x = 0; x < kBoardWidth; ++x) {
            if (cells_[index(x, y)] != kEmpty) {
                return true;
            }
        }
    }
    return false;
}

}  // namespace blockfall

