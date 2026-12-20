#include <raylib.h>

#include <algorithm>

#include "audio.h"
#include "game.h"
#include "input.h"
#include "persistence.h"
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

struct UiInput {
    bool up = false;
    bool down = false;
    bool confirm = false;
    bool back = false;
    bool quit = false;
    bool toggleSound = false;
    bool mouseClicked = false;
    int mouseX = 0;
    int mouseY = 0;
};

UiInput pollUiInput() {
    UiInput ui{};
    ui.up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    ui.down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    ui.confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
    ui.back = IsKeyPressed(KEY_ESCAPE);
    ui.quit = IsKeyPressed(KEY_Q);
    ui.toggleSound = IsKeyPressed(KEY_M);
    ui.mouseClicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    const Vector2 mouse = GetMousePosition();
    // Map window mouse to virtual 960x720 coordinates.
    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();
    const float scale = std::min(static_cast<float>(screenWidth) / 960.0f,
                                 static_cast<float>(screenHeight) / 720.0f);
    const float viewportWidth = 960.0f * scale;
    const float viewportHeight = 720.0f * scale;
    const float offsetX = (static_cast<float>(screenWidth) - viewportWidth) * 0.5f;
    const float offsetY = (static_cast<float>(screenHeight) - viewportHeight) * 0.5f;
    ui.mouseX = static_cast<int>((mouse.x - offsetX) / scale);
    ui.mouseY = static_cast<int>((mouse.y - offsetY) / scale);
    return ui;
}

void clearPending(blockfall::InputFrame& pending) {
    pending = {};
}

void syncSaveFromUi(blockfall::SaveData& save, const blockfall::UiViewState& ui,
                    const std::filesystem::path& path) {
    save.soundEnabled = ui.soundEnabled;
    save.marathonBestScore = ui.bestMarathonScore;
    save.sprintBestTimeMs = ui.bestSprintTimeMs;
    save.sprintHasBestTime = ui.hasBestSprintTime;
    blockfall::saveSaveData(path, save);
}

void applyResultRecords(const blockfall::Game& game, blockfall::UiViewState& ui) {
    ui.newRecord = false;
    if (game.state() == blockfall::GameState::GameOver &&
        game.mode() == blockfall::GameMode::Marathon) {
        if (game.stats().score > ui.bestMarathonScore) {
            ui.bestMarathonScore = game.stats().score;
            ui.newRecord = true;
        }
        return;
    }
    if (game.state() == blockfall::GameState::Completed &&
        game.mode() == blockfall::GameMode::Sprint) {
        const int timeMs = static_cast<int>(game.elapsedSeconds() * 1000.0);
        if (!ui.hasBestSprintTime || timeMs < ui.bestSprintTimeMs) {
            ui.bestSprintTimeMs = timeMs;
            ui.hasBestSprintTime = true;
            ui.newRecord = true;
        }
    }
}

}  // namespace

int main() {
    constexpr int kScreenWidth = 960;
    constexpr int kScreenHeight = 720;

    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(kScreenWidth, kScreenHeight, "Blockfall");
    SetWindowMinSize(800, 600);
    SetExitKey(0);  // Escape is used for pause/back.
    SetTargetFPS(60);

    blockfall::loadRenderer();

    blockfall::Game game;
    blockfall::InputMapper input;
    blockfall::UiViewState ui{};

    const std::filesystem::path savePath = blockfall::defaultSavePath();
    blockfall::SaveData save = blockfall::loadSaveData(savePath);
    ui.soundEnabled = save.soundEnabled;
    ui.bestMarathonScore = save.marathonBestScore;
    ui.bestSprintTimeMs = save.sprintBestTimeMs;
    ui.hasBestSprintTime = save.sprintHasBestTime;

    blockfall::AudioManager audio;
    audio.load();
    audio.setEnabled(ui.soundEnabled);

    blockfall::InputFrame pending{};
    double previous = GetTime();
    double accumulator = 0.0;
    bool shouldQuit = false;
    blockfall::GameState previousState = game.state();

    while (!WindowShouldClose() && !shouldQuit) {
        const double now = GetTime();
        const double frameDelta = std::clamp(now - previous, 0.0, blockfall::kMaxFrameDeltaSeconds);
        previous = now;

        const blockfall::InputFrame frameInput = input.poll();
        UiInput uiInput = pollUiInput();
        ui.pointerX = uiInput.mouseX;
        ui.pointerY = uiInput.mouseY;
        ui.pointerDown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);

        const blockfall::GameState stateBefore = game.state();
        if (stateBefore != previousState) {
            // Fresh transition: avoid accidental activation from held keys.
            clearPending(pending);
            // reset menu/result selection defaults on entry.
            if (stateBefore == blockfall::GameState::Paused) {
                ui.pauseIndex = 0;
                ui.pauseRestartConfirm = false;
                ui.pauseRestartConfirmIndex = 1;
            }
            if (stateBefore == blockfall::GameState::GameOver ||
                stateBefore == blockfall::GameState::Completed) {
                ui.resultIndex = 0;
                applyResultRecords(game, ui);
                syncSaveFromUi(save, ui, savePath);
            }
            previousState = stateBefore;
        }

        if (stateBefore == blockfall::GameState::MainMenu) {
            if (uiInput.toggleSound) {
                ui.soundEnabled = !ui.soundEnabled;
                audio.setEnabled(ui.soundEnabled);
                syncSaveFromUi(save, ui, savePath);
            }
            if (blockfall::uiMainMenuMarathonHit(uiInput.mouseX, uiInput.mouseY)) {
                ui.mainMenuIndex = 0;
            } else if (blockfall::uiMainMenuSprintHit(uiInput.mouseX, uiInput.mouseY)) {
                ui.mainMenuIndex = 1;
            }
            if (uiInput.up) {
                ui.mainMenuIndex = (ui.mainMenuIndex + 2 - 1) % 2;
            }
            if (uiInput.down) {
                ui.mainMenuIndex = (ui.mainMenuIndex + 1) % 2;
            }
            if (uiInput.mouseClicked) {
                if (blockfall::uiMainMenuMarathonHit(uiInput.mouseX, uiInput.mouseY)) {
                    ui.mainMenuIndex = 0;
                    game.start(blockfall::GameMode::Marathon);
                    clearPending(pending);
                    previousState = game.state();
                } else if (blockfall::uiMainMenuSprintHit(uiInput.mouseX, uiInput.mouseY)) {
                    ui.mainMenuIndex = 1;
                    game.start(blockfall::GameMode::Sprint);
                    clearPending(pending);
                    previousState = game.state();
                }
            } else if (uiInput.confirm) {
                const blockfall::GameMode mode = (ui.mainMenuIndex == 0)
                                                     ? blockfall::GameMode::Marathon
                                                     : blockfall::GameMode::Sprint;
                game.start(mode);
                clearPending(pending);
                previousState = game.state();
            } else if (uiInput.quit || uiInput.back) {
                // Escape or Q on main menu quits.
                shouldQuit = true;
            }

            blockfall::drawFrame(game, ui);
            continue;
        }

        if (stateBefore == blockfall::GameState::Paused) {
            if (uiInput.toggleSound && !ui.pauseRestartConfirm) {
                // M toggles sound globally.
                ui.soundEnabled = !ui.soundEnabled;
                audio.setEnabled(ui.soundEnabled);
                syncSaveFromUi(save, ui, savePath);
            }
            if (!ui.pauseRestartConfirm) {
                if (uiInput.up) ui.pauseIndex = (ui.pauseIndex + 3) % 4;
                if (uiInput.down) ui.pauseIndex = (ui.pauseIndex + 1) % 4;
                if (uiInput.mouseClicked) {
                    for (int i = 0; i < 4; ++i) {
                        if (blockfall::uiPauseItemHit(i, uiInput.mouseX, uiInput.mouseY)) {
                            ui.pauseIndex = i;
                            // activate on click
                            uiInput.confirm = true; // reuse confirm path
                            break;
                        }
                    }
                }
                if (uiInput.confirm) {
                    switch (ui.pauseIndex) {
                        case 0:  // Resume
                            game.resume();
                            clearPending(pending);
                            previousState = game.state();
                            break;
                        case 1:  // Restart (confirm)
                            ui.pauseRestartConfirm = true;
                            ui.pauseRestartConfirmIndex = 1; // default No
                            break;
                        case 2:  // Sound
                            ui.soundEnabled = !ui.soundEnabled;
                            audio.setEnabled(ui.soundEnabled);
                            syncSaveFromUi(save, ui, savePath);
                            break;
                        case 3:  // Main menu
                            game = blockfall::Game{};
                            ui.pauseIndex = 0;
                            ui.pauseRestartConfirm = false;
                            clearPending(pending);
                            previousState = game.state();
                            break;
                        default:
                            break;
                    }
                } else if (uiInput.back) {
                    game.resume();
                    clearPending(pending);
                    previousState = game.state();
                }
            } else {
                if (uiInput.up || uiInput.down) {
                    ui.pauseRestartConfirmIndex = 1 - ui.pauseRestartConfirmIndex;
                }
                if (uiInput.mouseClicked) {
                    if (blockfall::uiPauseConfirmHit(0, uiInput.mouseX, uiInput.mouseY)) {
                        ui.pauseRestartConfirmIndex = 0;
                        uiInput.confirm = true;
                    } else if (blockfall::uiPauseConfirmHit(1, uiInput.mouseX, uiInput.mouseY)) {
                        ui.pauseRestartConfirmIndex = 1;
                        uiInput.confirm = true;
                    }
                }
                if (uiInput.confirm) {
                    if (ui.pauseRestartConfirmIndex == 0) {
                        game.restart();
                        ui.pauseRestartConfirm = false;
                        ui.pauseIndex = 0;
                        clearPending(pending);
                        previousState = game.state();
                    } else {
                        ui.pauseRestartConfirm = false;
                    }
                } else if (uiInput.back) {
                    ui.pauseRestartConfirm = false;
                }
            }

            blockfall::drawFrame(game, ui);
            continue;
        }

        if (stateBefore == blockfall::GameState::GameOver ||
            stateBefore == blockfall::GameState::Completed) {
            if (uiInput.toggleSound) {
                ui.soundEnabled = !ui.soundEnabled;
                audio.setEnabled(ui.soundEnabled);
                syncSaveFromUi(save, ui, savePath);
            }
            if (uiInput.up || uiInput.down) ui.resultIndex = 1 - ui.resultIndex;
            if (uiInput.mouseClicked) {
                if (blockfall::uiResultItemHit(0, uiInput.mouseX, uiInput.mouseY)) {
                    ui.resultIndex = 0;
                    uiInput.confirm = true;
                } else if (blockfall::uiResultItemHit(1, uiInput.mouseX, uiInput.mouseY)) {
                    ui.resultIndex = 1;
                    uiInput.confirm = true;
                }
            }
            if (uiInput.confirm) {
                if (ui.resultIndex == 0) {
                    game.restart();
                    clearPending(pending);
                    previousState = game.state();
                } else {
                    game = blockfall::Game{};
                    ui.resultIndex = 0;
                    clearPending(pending);
                    previousState = game.state();
                }
            } else if (uiInput.back) {
                game = blockfall::Game{};
                ui.resultIndex = 0;
                clearPending(pending);
                previousState = game.state();
            }
            blockfall::drawFrame(game, ui);
            continue;
        }

        // Playing
        mergePressed(pending, frameInput);
        copyHeld(pending, frameInput);

        if (uiInput.toggleSound) {
            ui.soundEnabled = !ui.soundEnabled;
            audio.setEnabled(ui.soundEnabled);
            syncSaveFromUi(save, ui, savePath);
        }
        if (pending.pausePressed) {
            pending.pausePressed = false;
            game.pause();
            ui.pauseIndex = 0;
            ui.pauseRestartConfirm = false;
            clearPending(pending);
            previousState = game.state();
            blockfall::drawFrame(game, ui);
            continue;
        }

        if (game.state() != blockfall::GameState::Playing) {
            blockfall::clearPressedEdges(pending);
        }

        accumulator += frameDelta;
        while (accumulator >= blockfall::kFixedStepSeconds) {
            game.update(blockfall::kFixedStepSeconds, pending);
            const blockfall::GameTickEvents& ev = game.lastTickEvents();
            if (ev.rotated) audio.playRotate();
            if (ev.locked) audio.playLock();
            if (ev.tetrisCleared) {
                audio.playTetrisClear();
            } else if (ev.linesCleared > 0) {
                audio.playLineClear();
            }
            if (ev.levelUp) audio.playLevelUp();
            if (ev.sprintCompleted) audio.playSprintComplete();
            if (ev.gameOver) audio.playGameOver();

            blockfall::clearPressedEdges(pending);
            accumulator -= blockfall::kFixedStepSeconds;
            if (game.state() != blockfall::GameState::Playing) {
                // Entered result state; don't leak old presses.
                clearPending(pending);
                break;
            }
        }

        blockfall::drawFrame(game, ui);
    }

    syncSaveFromUi(save, ui, savePath);
    audio.unload();
    blockfall::unloadRenderer();
    CloseWindow();
    return 0;
}
