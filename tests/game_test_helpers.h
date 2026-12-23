#pragma once

#include <cstdint>

#include "game.h"
#include "game_test_access.h"
#include "test_support.h"

namespace blockfall {
namespace test {

inline PieceType firstQueuePiece(std::uint32_t seed) {
    PieceQueue queue(seed);
    return queue.takeNext();
}

inline int countOccupied(const Game& game) {
    int occupied = 0;
    for (int y = 0; y < Board::height(); ++y) {
        for (int x = 0; x < Board::width(); ++x) {
            if (!game.board().isEmpty(x, y)) {
                ++occupied;
            }
        }
    }
    return occupied;
}

inline void setPlaceableActivePiece(Game& game, const Piece& piece) {
    blockfall::GameTestAccess::setActivePiece(game, piece);
    BF_TEST(blockfall::canPlace(game.board(), piece));
}

inline void fillRowExcept(Game& game, int y, int skipA, int skipB = -1) {
    for (int x = 0; x < Board::width(); ++x) {
        if (x != skipA && x != skipB) {
            blockfall::GameTestAccess::setBoardCell(game, x, y, blockfall::cellFor(PieceType::J));
        }
    }
}

}  // namespace test
}  // namespace blockfall
