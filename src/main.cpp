#include <raylib.h>

#include <algorithm>

#include "game.h"
#include "input.h"
#include "renderer.h"

namespace {

void mergePressed(blockfall::InputFrame& pending, const blockfall::InputFrame& frame) {
    pending.moveLeftPressed |= frame.moveLeftPressed;
    pending.moveRightPressed |= frame.moveRightPressed;
    pending.rotateCwPressed |= frame.rotateCwPressed;
    pending.rotateCcwPressed |= frame.rotateCcwPressed;
    pending.hardDropPressed |= frame.hardDropPressed;
    pending.holdPressed |= frame.holdPressed;
    pending.pausePressed |= frame.pausePressed;
    pending.restartPressed |= frame.restartPressed;
}

void copyHeld(blockfall::InputFrame& pending, const blockfall::InputFrame& frame) {
    pending.moveLeftHeld = frame.moveLeftHeld;
    pending.moveRightHeld = frame.moveRightHeld;
    pending.softDropHeld = frame.softDropHeld;
}

}  // namespace

int main() {
    constexpr int kScreenWidth = 960;
    constexpr int kScreenHeight = 720;

    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(kScreenWidth, kScreenHeight, "Blockfall");
    SetWindowMinSize(800, 600);
    SetExitKey(0);  // Escape pauses instead of closing the window.
    SetTargetFPS(60);

    blockfall::loadRenderer();

    blockfall::Game game;
    blockfall::InputMapper input;
    game.start(blockfall::GameMode::Marathon);

    blockfall::InputFrame pending{};
    double previous = GetTime();
    double accumulator = 0.0;

    while (!WindowShouldClose()) {
        const double now = GetTime();
        const double frameDelta = std::clamp(now - previous, 0.0, blockfall::kMaxFrameDeltaSeconds);
        previous = now;

        const blockfall::InputFrame frameInput = input.poll();
        mergePressed(pending, frameInput);
        copyHeld(pending, frameInput);

        if (pending.pausePressed) {
            pending.pausePressed = false;
            if (game.state() == blockfall::GameState::Playing) {
                game.pause();
            } else if (game.state() == blockfall::GameState::Paused) {
                game.resume();
            }
        }
        if (pending.restartPressed) {
            pending.restartPressed = false;
            if (game.state() == blockfall::GameState::GameOver ||
                game.state() == blockfall::GameState::Completed) {
                game.restart();
            }
        }
        if (game.state() != blockfall::GameState::Playing) {
            blockfall::clearPressedEdges(pending);
        }

        accumulator += frameDelta;
        while (accumulator >= blockfall::kFixedStepSeconds) {
            game.update(blockfall::kFixedStepSeconds, pending);
            blockfall::clearPressedEdges(pending);
            accumulator -= blockfall::kFixedStepSeconds;
        }

        blockfall::drawGame(game);
    }

    blockfall::unloadRenderer();
    CloseWindow();
    return 0;
}
