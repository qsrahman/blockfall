#include "game.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace blockfall {
namespace {

// 60 Hz frame intervals indexed by level (level 1 uses 48 frames).
constexpr std::array<double, 15> kGravityIntervalsSeconds = { {
    48.0 / 60.0,
    43.0 / 60.0,
    38.0 / 60.0,
    33.0 / 60.0,
    28.0 / 60.0,
    23.0 / 60.0,
    18.0 / 60.0,
    13.0 / 60.0,
    8.0 / 60.0,
    6.0 / 60.0,
    5.0 / 60.0,
    4.0 / 60.0,
    3.0 / 60.0,
    2.0 / 60.0,
    1.0 / 60.0,
} };

constexpr double kAccumulatorEpsilon = 1e-9;

double cappedDeltaSeconds(double fixedDeltaSeconds) {
    return std::clamp(fixedDeltaSeconds, 0.0, kMaxFrameDeltaSeconds);
}

}  // namespace

Game::Game(GameRules rules, std::uint32_t seed) : rules_(rules), seed_(seed), queue_(seed) {
    resetRun();
}

/**
 * Resets the current run, clearing the board and resetting the piece queue and statistics.
 */
void Game::resetRun() {
    board_.clear();
    queue_ = PieceQueue(seed_);
    activePiece_ = Piece{};
    heldType_.reset();
    holdUsed_ = false;
    stats_ = GameStats{};
    gravityAccumulatorSeconds_ = 0.0;
    softDropAccumulatorSeconds_ = 0.0;
}

/**
 * Spawns a specific piece type at the standard spawn position.
 * @return True if the piece was successfully spawned, false if it caused a top-out.
 */
bool Game::spawnPieceType(PieceType type) {
    const Piece candidate = spawnPiece(type);
    if (!canPlace(board_, candidate)) {
        state_ = GameState::GameOver;
        return false;
    }
    activePiece_ = candidate;
    gravityAccumulatorSeconds_ = 0.0;
    softDropAccumulatorSeconds_ = 0.0;
    return true;
}

/**
 * Spawns the next active piece from the queue, consuming it only on a valid spawn.
 * @return True if the piece was successfully spawned, false if it caused a top-out.
 */
bool Game::spawnActivePiece() {
    const PieceType next = queue_.preview()[0];
    if (!spawnPieceType(next)) {
        return false;
    }
    queue_.takeNext();
    return true;
}

/**
 * Stores or swaps the active piece once per lock.
 */
void Game::tryHold() {
    if (holdUsed_) {
        return;
    }

    if (!heldType_) {
        const PieceType outgoing = activePiece_.type;
        if (!spawnActivePiece()) {
            return;
        }
        heldType_ = outgoing;
        holdUsed_ = true;
        return;
    }

    const PieceType outgoing = activePiece_.type;
    if (!spawnPieceType(*heldType_)) {
        return;
    }
    heldType_ = outgoing;
    holdUsed_ = true;
}

/**
 * Attempts a one-cell horizontal move.
 * @param dx -1 for left, 1 for right.
 * @return True if the move succeeded, false if the destination was blocked.
 */
bool Game::tryMoveHorizontal(int dx) {
    Piece candidate = activePiece_;
    candidate.origin.x += dx;
    if (!canPlace(board_, candidate)) {
        return false;
    }
    activePiece_ = candidate;
    return true;
}

/**
 * Attempts a one-cell downward move.
 * @param fromSoftDrop True when the move came from soft drop, which scores one point.
 * @return True if the move succeeded, false if the destination was blocked.
 */
bool Game::tryMoveDown(bool fromSoftDrop) {
    Piece candidate = activePiece_;
    ++candidate.origin.y;
    if (!canPlace(board_, candidate)) {
        return false;
    }
    activePiece_ = candidate;
    if (fromSoftDrop) {
        ++stats_.score;
    }
    return true;
}

/**
 * Returns whether moving the active piece down one cell would collide.
 */
bool Game::isGrounded() const {
    return !canPlace(board_, activePiece_.type, activePiece_.rotation, activePiece_.origin.x,
                     activePiece_.origin.y + 1);
}

/**
 * Advances the active piece one cell downward, locking it when it lands.
 * @param fromSoftDrop True when the move came from soft drop, which scores one point.
 * @return True if the piece is still active, false if it locked or topped out.
 */
bool Game::advanceDown(bool fromSoftDrop) {
    if (!tryMoveDown(fromSoftDrop) || isGrounded()) {
        lockActivePiece();
        return false;
    }
    return true;
}

/**
 * Returns how many cells the active piece can fall before colliding.
 * @return The hard-drop distance in cells.
 */
int Game::dropDistance() const {
    Piece candidate = activePiece_;
    int distance = 0;
    while (canPlace(board_, Piece{candidate.type, candidate.rotation,
                                  Position{candidate.origin.x, candidate.origin.y + 1}})) {
        ++candidate.origin.y;
        ++distance;
    }
    return distance;
}

/**
 * Drops the active piece to its lowest legal position and locks it immediately.
 */
void Game::hardDrop() {
    const int distance = dropDistance();
    activePiece_.origin.y += distance;
    stats_.score += 2 * distance;
    lockActivePiece();
}

/**
 * Locks the active piece, clears full rows, checks top-out, and spawns the next piece.
 */
void Game::lockActivePiece() {
    board_.lock(activePiece_);
    stats_.lines += board_.clearFullRows();
    if (board_.hasOccupiedCellInHiddenRows()) {
        state_ = GameState::GameOver;
        return;
    }
    holdUsed_ = false;
    spawnActivePiece();
}

/**
 * Returns the gravity interval for a level, capped at the fastest table entry.
 * @param level The current level, starting at 1.
 * @return Seconds between automatic downward steps.
 */
double Game::gravityIntervalSeconds(int level) {
    const std::size_t index = static_cast<std::size_t>(std::max(level, 1) - 1);
    return kGravityIntervalsSeconds[std::min(index, kGravityIntervalsSeconds.size() - 1)];
}

/**
 * Starts a new game with the specified mode.
 * @param mode The game mode.
 */
void Game::start(GameMode mode) {
    mode_ = mode;
    resetRun();
    state_ = GameState::Playing;
    spawnActivePiece();
}

/**
 * Updates the game state based on the fixed time step and player input.
 * @param fixedDeltaSeconds The fixed time step in seconds.
 * @param input The current input frame.
 */
void Game::update(double fixedDeltaSeconds, const InputFrame& input) {
    if (state_ != GameState::Playing) {
        return;
    }
    const double delta = cappedDeltaSeconds(fixedDeltaSeconds);

    // A hard drop resolves the whole lock flow, so other inputs this tick are ignored.
    if (input.hardDropPressed) {
        hardDrop();
        return;
    }

    // A hold resolves the whole piece transition, so other inputs this tick are ignored.
    if (input.holdPressed && holdAvailable()) {
        tryHold();
        return;
    }

    // DAS/ARR is Phase 3.4; for now horizontal movement is one cell per press edge.
    if (input.moveLeftPressed) {
        tryMoveHorizontal(-1);
    }
    if (input.moveRightPressed) {
        tryMoveHorizontal(1);
    }

    // One rotation per tick; clockwise wins if both edges arrive together.
    if (input.rotateCwPressed) {
        tryRotateCw(board_, activePiece_);
    } else if (input.rotateCcwPressed) {
        tryRotateCcw(board_, activePiece_);
    }

    // Soft drop replaces gravity while held, so the two sources cannot both move this tick.
    if (input.softDropHeld) {
        const int cellsPerSecond = std::max(1, rules_.softDropCellsPerSecond);
        const double softDropInterval = 1.0 / static_cast<double>(cellsPerSecond);
        softDropAccumulatorSeconds_ += delta;
        while (softDropAccumulatorSeconds_ + kAccumulatorEpsilon >= softDropInterval) {
            softDropAccumulatorSeconds_ -= softDropInterval;
            if (!advanceDown(true)) {
                return;
            }
        }
        gravityAccumulatorSeconds_ = 0.0;
        return;
    }

    softDropAccumulatorSeconds_ = 0.0;
    gravityAccumulatorSeconds_ += delta;
    const double gravityInterval = gravityIntervalSeconds(stats_.level);
    while (gravityAccumulatorSeconds_ + kAccumulatorEpsilon >= gravityInterval) {
        gravityAccumulatorSeconds_ -= gravityInterval;
        if (!advanceDown(false)) {
            return;
        }
    }
}

/**
 * Pauses the game if it is currently playing.
 */
void Game::pause() {
    if (state_ == GameState::Playing) {
        state_ = GameState::Paused;
    }
}

/**
 * Resumes the game if it is currently paused.
 */
void Game::resume() {
    if (state_ == GameState::Paused) {
        state_ = GameState::Playing;
    }
}

/**
 * Restarts the current game mode.
 */
void Game::restart() {
    start(mode_);
}

}  // namespace blockfall
