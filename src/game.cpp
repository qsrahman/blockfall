#include "game.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <random>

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

LineClearKind lineClearKindFor(int linesCleared) {
    switch (linesCleared) {
        case 1:
            return LineClearKind::Single;
        case 2:
            return LineClearKind::Double;
        case 3:
            return LineClearKind::Triple;
        case 4:
            return LineClearKind::Tetris;
        default:
            return LineClearKind::None;
    }
}

int lineClearBaseScore(int linesCleared) {
    switch (linesCleared) {
        case 1:
            return 100;
        case 2:
            return 300;
        case 3:
            return 500;
        case 4:
            return 800;
        default:
            return 0;
    }
}

int levelForTotalLines(int totalLines) {
    return 1 + (std::max(0, totalLines) / 10);
}

struct TSpinResult {
    bool isTSpin = false;
    bool isMini = false;
};

bool isOccupiedOrOutOfBounds(const Board& board, int x, int y) {
    return !board.isInside(x, y) || !board.isEmpty(x, y);
}

TSpinResult classifyTSpin(const Board& board, const Piece& piece, bool lastActionWasRotation,
                          bool usedFifthKick) {
    if (piece.type != PieceType::T || !lastActionWasRotation) {
        return {};
    }

    const int pivotX = piece.origin.x + 1;
    const int pivotY = piece.origin.y + 1;
    const bool topLeft = isOccupiedOrOutOfBounds(board, pivotX - 1, pivotY - 1);
    const bool topRight = isOccupiedOrOutOfBounds(board, pivotX + 1, pivotY - 1);
    const bool bottomLeft = isOccupiedOrOutOfBounds(board, pivotX - 1, pivotY + 1);
    const bool bottomRight = isOccupiedOrOutOfBounds(board, pivotX + 1, pivotY + 1);

    const int occupiedCorners = static_cast<int>(topLeft) + static_cast<int>(topRight) +
                                static_cast<int>(bottomLeft) + static_cast<int>(bottomRight);
    if (occupiedCorners < 3) {
        return {};
    }

    bool frontLeft = false;
    bool frontRight = false;
    switch (piece.rotation) {
        case Rotation::Spawn:
            frontLeft = topLeft;
            frontRight = topRight;
            break;
        case Rotation::Right:
            frontLeft = topRight;
            frontRight = bottomRight;
            break;
        case Rotation::Reverse:
            frontLeft = bottomRight;
            frontRight = bottomLeft;
            break;
        case Rotation::Left:
            frontLeft = bottomLeft;
            frontRight = topLeft;
            break;
    }

    const bool full = (frontLeft && frontRight) || usedFifthKick;
    return TSpinResult{true, !full};
}

int tSpinBaseScore(int linesCleared, bool mini) {
    if (mini) {
        switch (linesCleared) {
            case 0: return 100;
            case 1: return 200;
            case 2: return 400;
            default: return 0;
        }
    }
    switch (linesCleared) {
        case 0: return 400;
        case 1: return 800;
        case 2: return 1200;
        case 3: return 1600;
        default: return 0;
    }
}

}  // namespace

Game::Game(GameRules rules, std::uint32_t seed) : rules_(rules), seed_(seed), queue_(seed) {
    resetRun();
}

void Game::setRandomSeed() {
    std::random_device rd;
    std::uint32_t s = static_cast<std::uint32_t>(rd());
    if (s == 0u) {
        s = 1u;
    }
    seed_ = s;
}

void Game::returnToMainMenu() {
    mode_ = GameMode::Marathon;
    state_ = GameState::MainMenu;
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
    dasElapsedSeconds_ = 0.0;
    arrElapsedSeconds_ = 0.0;
    horizontalHeldDirection_ = 0;
    lockDelayElapsedSeconds_ = 0.0;
    lockResetsUsed_ = 0;
    lastActionWasRotation_ = false;
    lastRotationUsedFifthKick_ = false;
    comboIndex_ = -1;
    backToBackActive_ = false;
    elapsedSeconds_ = 0.0;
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
    lockDelayElapsedSeconds_ = 0.0;
    lockResetsUsed_ = 0;
    lastActionWasRotation_ = false;
    lastRotationUsedFifthKick_ = false;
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
bool Game::tryHold() {
    if (holdUsed_) {
        return false;
    }

    if (!heldType_) {
        const PieceType outgoing = activePiece_.type;
        if (!spawnActivePiece()) {
            return false;
        }
        heldType_ = outgoing;
        holdUsed_ = true;
        return true;
    }

    const PieceType outgoing = activePiece_.type;
    if (!spawnPieceType(*heldType_)) {
        return false;
    }
    heldType_ = outgoing;
    holdUsed_ = true;
    return true;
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
    lastActionWasRotation_ = false;
    lastRotationUsedFifthKick_ = false;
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

void Game::onSuccessfulHorizontalMove(bool wasGrounded) {
    lastActionWasRotation_ = false;
    lastRotationUsedFifthKick_ = false;
    if ((wasGrounded || isGrounded()) && lockResetsUsed_ < rules_.lockResetLimit) {
        lockDelayElapsedSeconds_ = 0.0;
        ++lockResetsUsed_;
    }
}

void Game::onSuccessfulRotation(bool wasGrounded) {
    if ((wasGrounded || isGrounded()) && lockResetsUsed_ < rules_.lockResetLimit) {
        lockDelayElapsedSeconds_ = 0.0;
        ++lockResetsUsed_;
    }
}

void Game::applyHorizontalMovement(double deltaSeconds, const InputFrame& input) {
    // Accept press-only frames (tests) and held frames (real input).
    const bool leftHeld = input.moveLeftHeld || input.moveLeftPressed;
    const bool rightHeld = input.moveRightHeld || input.moveRightPressed;
    int dir = 0;
    if (leftHeld != rightHeld) {
        dir = leftHeld ? -1 : 1;
    }

    if (dir == 0) {
        horizontalHeldDirection_ = 0;
        dasElapsedSeconds_ = 0.0;
        arrElapsedSeconds_ = 0.0;
        return;
    }

    const bool pressed = (dir == -1) ? input.moveLeftPressed : input.moveRightPressed;
    const double das = static_cast<double>(rules_.dasMs) / 1000.0;
    const double arr = static_cast<double>(rules_.arrMs) / 1000.0;
    auto move = [&]() -> bool {
        const bool wasGrounded = isGrounded();
        if (!tryMoveHorizontal(dir)) {
            return false;
        }
        onSuccessfulHorizontalMove(wasGrounded);
        return true;
    };

    if (dir != horizontalHeldDirection_ || pressed) {
        horizontalHeldDirection_ = dir;
        dasElapsedSeconds_ = 0.0;
        arrElapsedSeconds_ = 0.0;
        if (pressed && move()) {
            lastTickEvents_.moved = true;
        }
        return;
    }

    const double before = dasElapsedSeconds_;
    dasElapsedSeconds_ += deltaSeconds;
    if (dasElapsedSeconds_ + kAccumulatorEpsilon < das) {
        return;
    }

    if (before + kAccumulatorEpsilon < das) {
        if (!move()) {
            arrElapsedSeconds_ = 0.0;
            return;
        }
        arrElapsedSeconds_ = dasElapsedSeconds_ - das;
    } else {
        arrElapsedSeconds_ += deltaSeconds;
    }

    if (arr <= 0.0) {
        while (move()) {
        }
        return;
    }

    while (arrElapsedSeconds_ + kAccumulatorEpsilon >= arr) {
        if (!move()) {
            arrElapsedSeconds_ = 0.0;
            return;
        }
        arrElapsedSeconds_ -= arr;
    }
}

void Game::applyRotation(const InputFrame& input) {
    const bool wasGrounded = isGrounded();
    if (input.rotateCwPressed) {
        const RotationResult result = tryRotateCwDetailed(board_, activePiece_);
        if (result.success) {
            lastActionWasRotation_ = true;
            lastRotationUsedFifthKick_ = result.usedFifthKick;
            lastTickEvents_.rotated = true;
            onSuccessfulRotation(wasGrounded);
        }
    } else if (input.rotateCcwPressed) {
        const RotationResult result = tryRotateCcwDetailed(board_, activePiece_);
        if (result.success) {
            lastActionWasRotation_ = true;
            lastRotationUsedFifthKick_ = result.usedFifthKick;
            lastTickEvents_.rotated = true;
            onSuccessfulRotation(wasGrounded);
        }
    }
}

void Game::updateLockDelay(double deltaSeconds) {
    if (!isGrounded()) {
        // Timer stops while off-ground; elapsed/resets are preserved.
        return;
    }
    lockDelayElapsedSeconds_ += deltaSeconds;
    const double lockDelaySeconds = static_cast<double>(rules_.lockDelayMs) / 1000.0;
    if (lockDelayElapsedSeconds_ + kAccumulatorEpsilon >= lockDelaySeconds) {
        lockActivePiece();
    }
}

/**
 * Returns how many cells the active piece can fall before colliding.
 * @return The hard-drop distance in cells.
 */
int Game::dropDistance() const {
    int distance = 0;
    while (canPlace(board_, activePiece_.type, activePiece_.rotation, activePiece_.origin.x,
                    activePiece_.origin.y + distance + 1)) {
        ++distance;
    }
    return distance;
}

/**
 * Returns the active piece projected to its lowest legal landing position.
 */
Piece Game::ghostPiece() const {
    Piece ghost = activePiece_;
    ghost.origin.y += dropDistance();
    return ghost;
}

/**
 * Drops the active piece to its lowest legal position and locks it immediately.
 */
void Game::hardDrop() {
    const Piece landed = ghostPiece();
    stats_.score += 2 * (landed.origin.y - activePiece_.origin.y);
    activePiece_ = landed;
    lastTickEvents_.hardDropped = true;
    lockActivePiece();
}

/**
 * Locks the active piece, clears full rows, checks top-out, and spawns the next piece.
 */
void Game::lockActivePiece() {
    const TSpinResult tSpin = classifyTSpin(board_, activePiece_, lastActionWasRotation_,
                                            lastRotationUsedFifthKick_);

    board_.lock(activePiece_);

    const int cleared = board_.clearFullRows();
    const int levelBeforeClear = stats_.level;

    int baseScore = tSpin.isTSpin ? tSpinBaseScore(cleared, tSpin.isMini)
                                  : lineClearBaseScore(cleared);
    const bool difficult = (cleared == 4) || (tSpin.isTSpin && !tSpin.isMini && cleared > 0);
    const bool backToBackBonusApplied = difficult && backToBackActive_;
    if (backToBackBonusApplied) {
        baseScore = (baseScore * 3) / 2;
    }

    stats_.score += baseScore * levelBeforeClear;

    if (cleared > 0) {
        ++comboIndex_;
        if (comboIndex_ > 0) {
            stats_.score += 50 * comboIndex_ * levelBeforeClear;
        }
    } else {
        comboIndex_ = -1;
    }
    stats_.combo = comboIndex_;

    if (difficult) {
        backToBackActive_ = true;
    } else if (cleared > 0) {
        // A normal clear (including mini T-spin line clears) breaks B2B; zero-line locks do not.
        backToBackActive_ = false;
    }
    stats_.backToBack = backToBackActive_;

    stats_.lines += cleared;
    const int newLevel = levelForTotalLines(stats_.lines);
    const bool leveledUp = newLevel > stats_.level;
    stats_.level = newLevel;

    lastTickEvents_.locked = true;
    lastTickEvents_.linesCleared = cleared;
    lastTickEvents_.lineClearKind = lineClearKindFor(cleared);
    lastTickEvents_.tSpin = tSpin.isTSpin;
    lastTickEvents_.tSpinMini = tSpin.isTSpin && tSpin.isMini;
    lastTickEvents_.tetrisCleared = (cleared == 4);
    lastTickEvents_.combo = comboIndex_;
    lastTickEvents_.backToBack = backToBackBonusApplied;
    lastTickEvents_.levelUp = leveledUp;

    lastActionWasRotation_ = false;
    lastRotationUsedFifthKick_ = false;

    if (mode_ == GameMode::Sprint && stats_.lines >= kSprintLineGoal) {
        state_ = GameState::Completed;
        lastTickEvents_.sprintCompleted = true;
        return;
    }

    if (board_.hasOccupiedCellInHiddenRows()) {
        state_ = GameState::GameOver;
        lastTickEvents_.gameOver = true;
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

int Game::displayLines() const {
    if (mode_ == GameMode::Sprint) {
        return std::min(stats_.lines, kSprintLineGoal);
    }
    return stats_.lines;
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
    lastTickEvents_ = {};
    if (state_ != GameState::Playing) {
        return;
    }
    const double delta = cappedDeltaSeconds(fixedDeltaSeconds);
    elapsedSeconds_ += delta;

    // A hard drop resolves the whole lock flow, so other inputs this tick are ignored.
    if (input.hardDropPressed) {
        hardDrop();
        return;
    }

    // A hold resolves the whole piece transition, so other inputs this tick are ignored.
    if (input.holdPressed && holdAvailable()) {
        lastTickEvents_.held = tryHold();
        return;
    }

    applyHorizontalMovement(delta, input);
    applyRotation(input);

    const bool softDrop = input.softDropHeld;
    const double interval = softDrop
                                ? 1.0 / static_cast<double>(std::max(1, rules_.softDropCellsPerSecond))
                                : gravityIntervalSeconds(stats_.level);
    double& accumulator = softDrop ? softDropAccumulatorSeconds_ : gravityAccumulatorSeconds_;
    double& idleAccumulator = softDrop ? gravityAccumulatorSeconds_ : softDropAccumulatorSeconds_;
    idleAccumulator = 0.0;
    accumulator += delta;
    while (accumulator + kAccumulatorEpsilon >= interval) {
        accumulator -= interval;
        if (!tryMoveDown(softDrop)) {
            break;  // Grounded: lock delay decides when to lock.
        }
        if (softDrop) {
            lastTickEvents_.softDropped = true;
        }
    }

    updateLockDelay(delta);
    if (state_ != GameState::Playing) {
        return;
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
