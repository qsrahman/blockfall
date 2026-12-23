#pragma once

#include <cstdint>
#include <optional>

#include "board.h"
#include "game_types.h"
#include "piece.h"

namespace blockfall {

class GameTestAccess;

class Game {
public:
    explicit Game(GameRules rules = {}, std::uint32_t seed = 1u);

    // Starts a run. Without a seed, the previous one is reused (deterministic replays/tests).
    void start(GameMode mode);
    void start(GameMode mode, std::uint32_t seed);
    void update(double fixedDeltaSeconds, const InputFrame& input);
    void pause();
    void resume();
    void restart();
    void restart(std::uint32_t seed);
    void returnToMainMenu();

    GameState state() const { return state_; }
    GameMode mode() const { return mode_; }
    const Board& board() const { return board_; }
    const Piece& activePiece() const { return activePiece_; }
    Piece ghostPiece() const;
    const GameStats& stats() const { return stats_; }
    const PieceQueue& queue() const { return queue_; }
    const GameRules& rules() const { return rules_; }
    std::optional<PieceType> heldPiece() const { return heldType_; }
    bool holdAvailable() const { return !holdUsed_; }
    double elapsedSeconds() const { return elapsedSeconds_; }
    int displayLines() const;
    const GameTickEvents& lastTickEvents() const { return lastTickEvents_; }

private:
    friend class GameTestAccess;

    void resetRun();
    bool spawnPieceType(PieceType type);
    bool spawnActivePiece();
    bool tryHold();
    void applyHorizontalMovement(double deltaSeconds, const InputFrame& input);
    void applyRotation(const InputFrame& input);
    bool tryMoveHorizontal(int dx);
    bool tryMoveDown(bool fromSoftDrop);
    bool isGrounded() const;
    void clearRotationFlags();
    void resetLockDelayIfGrounded(bool wasGrounded);
    void updateLockDelay(double deltaSeconds);
    int dropDistance() const;
    void hardDrop();
    void lockActivePiece();
    static double gravityIntervalSeconds(int level);

    double gravityAccumulatorSeconds_ = 0.0;
    double softDropAccumulatorSeconds_ = 0.0;
    double dasElapsedSeconds_ = 0.0;
    double arrElapsedSeconds_ = 0.0;
    int horizontalHeldDirection_ = 0;  // -1 left, +1 right, 0 neutral
    double lockDelayElapsedSeconds_ = 0.0;
    int lockResetsUsed_ = 0;
    bool lastActionWasRotation_ = false;
    bool lastRotationUsedFifthKick_ = false;
    int comboIndex_ = -1;  // -1 inactive
    bool backToBackActive_ = false;
    double elapsedSeconds_ = 0.0;

    GameRules rules_{};
    std::uint32_t seed_ = 1u;
    GameMode mode_ = GameMode::Marathon;
    GameState state_ = GameState::MainMenu;
    Board board_{};
    PieceQueue queue_;
    Piece activePiece_{};
    std::optional<PieceType> heldType_{};
    bool holdUsed_ = false;
    GameStats stats_{};
    GameTickEvents lastTickEvents_{};
};

}  // namespace blockfall
