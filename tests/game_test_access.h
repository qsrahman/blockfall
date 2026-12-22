#pragma once

#include <optional>

#include "game.h"

namespace blockfall {

class GameTestAccess {
public:
    static void setBoardCell(Game& game, int x, int y, Board::Cell value) {
        game.board_.set(x, y, value);
    }

    static void setActivePiece(Game& game, const Piece& piece) {
        game.activePiece_ = piece;
    }

    static void setLevel(Game& game, int level) {
        game.stats_.level = level;
    }

    static void setLines(Game& game, int lines) {
        game.stats_.lines = lines;
    }

    static void setScore(Game& game, int score) {
        game.stats_.score = score;
    }

    static void setLastActionWasRotation(Game& game, bool value) {
        game.lastActionWasRotation_ = value;
    }

    static void setLastRotationUsedFifthKick(Game& game, bool value) {
        game.lastRotationUsedFifthKick_ = value;
    }

    static void setComboIndex(Game& game, int value) {
        game.comboIndex_ = value;
    }

    static void setBackToBackActive(Game& game, bool value) {
        game.backToBackActive_ = value;
    }

    static void setHeldType(Game& game, std::optional<PieceType> type) {
        game.heldType_ = type;
    }

    static void setLockDelayElapsed(Game& game, double seconds) {
        game.lockDelayElapsedSeconds_ = seconds;
    }

    static void setLockResetsUsed(Game& game, int used) {
        game.lockResetsUsed_ = used;
    }

    static double lockDelayElapsed(const Game& game) {
        return game.lockDelayElapsedSeconds_;
    }

    static int lockResetsUsed(const Game& game) {
        return game.lockResetsUsed_;
    }

    static bool spawnActivePiece(Game& game) {
        return game.spawnActivePiece();
    }

    static void lockActivePiece(Game& game) {
        game.lockActivePiece();
    }
};

}  // namespace blockfall
