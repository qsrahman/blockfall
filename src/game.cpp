#include "game.h"

#include <utility>

namespace blockfall {

Game::Game(GameRules rules, std::uint32_t seed)
    : rules_(rules), seed_(seed), queue_(seed) {
    resetRun();
}

void Game::resetRun() {
    board_.clear();
    queue_ = PieceQueue(seed_);
    activePiece_ = spawnPiece(PieceType::I);
    stats_ = GameStats{};
}

bool Game::spawnActivePiece() {
    activePiece_ = spawnPiece(queue_.takeNext());
    if (!canPlace(board_, activePiece_)) {
        state_ = GameState::GameOver;
        return false;
    }
    return true;
}

void Game::start(GameMode mode) {
    mode_ = mode;
    resetRun();
    state_ = GameState::Playing;
    spawnActivePiece();
}

void Game::update(double /*fixedDeltaSeconds*/, const InputFrame& /*input*/) {
    if (state_ != GameState::Playing) {
        return;
    }
    // Phase 2.1: spawn and top-out only. Movement, gravity, and lock flow land later.
}

void Game::pause() {
    if (state_ == GameState::Playing) {
        state_ = GameState::Paused;
    }
}

void Game::resume() {
    if (state_ == GameState::Paused) {
        state_ = GameState::Playing;
    }
}

void Game::restart() {
    start(mode_);
}

}  // namespace blockfall
