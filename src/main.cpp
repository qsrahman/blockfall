#include <raylib.h>

#include <algorithm>
#include <string>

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
}

void copyHeld(blockfall::InputFrame& pending, const blockfall::InputFrame& frame) {
    pending.moveLeftHeld = frame.moveLeftHeld;
    pending.moveRightHeld = frame.moveRightHeld;
    pending.softDropHeld = frame.softDropHeld;
}

struct UiInput {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool confirm = false;
    bool back = false;
    bool quit = false;
    bool toggleSound = false;
    bool restart = false;
    bool mouseClicked = false;
    int mouseX = 0;
    int mouseY = 0;
};

UiInput pollUiInput() {
    UiInput ui{};
    ui.up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    ui.down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    ui.left = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A);
    ui.right = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D);
    ui.confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
    ui.back = IsKeyPressed(KEY_ESCAPE);
    ui.quit = IsKeyPressed(KEY_Q);
    ui.toggleSound = IsKeyPressed(KEY_M);
    ui.restart = IsKeyPressed(KEY_R);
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

void updateMouseCursor(const blockfall::Game& game, const blockfall::UiViewState& ui, int mouseX,
                       int mouseY) {
    bool interactive = false;
    if (game.state() == blockfall::GameState::MainMenu) {
        interactive = blockfall::uiMainMenuMarathonHit(mouseX, mouseY) ||
                      blockfall::uiMainMenuSprintHit(mouseX, mouseY);
    } else if (game.state() == blockfall::GameState::Paused) {
        if (ui.pauseRestartConfirm) {
            interactive = blockfall::uiPauseConfirmHit(0, mouseX, mouseY) ||
                          blockfall::uiPauseConfirmHit(1, mouseX, mouseY);
        } else {
            for (int i = 0; i < 4; ++i) {
                interactive = interactive || blockfall::uiPauseItemHit(i, mouseX, mouseY);
            }
        }
    } else if (game.state() == blockfall::GameState::GameOver ||
               game.state() == blockfall::GameState::Completed) {
        interactive = blockfall::uiResultItemHit(0, mouseX, mouseY) ||
                      blockfall::uiResultItemHit(1, mouseX, mouseY);
    }

    static bool pointerCursor = false;
    if (interactive != pointerCursor) {
        pointerCursor = interactive;
        SetMouseCursor(interactive ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
    }
}

void resetTransientUi(blockfall::UiViewState& ui) {
    ui.statusLine.clear();
    ui.statusSecondsLeft = 0.0;
    ui.levelUpSecondsLeft = 0.0;
    ui.flashSecondsLeft = 0.0;
    ui.flashAlpha = 0.0;
}

void beginNewRun(blockfall::Game& game, blockfall::UiViewState& ui, blockfall::GameMode mode) {
    resetTransientUi(ui);
    game.setRandomSeed();
    game.start(mode);
}

void restartRun(blockfall::Game& game, blockfall::UiViewState& ui) {
    resetTransientUi(ui);
    game.setRandomSeed();
    game.restart();
}

void returnToMenu(blockfall::Game& game, blockfall::UiViewState& ui) {
    game.returnToMainMenu();
    game.setRandomSeed();
    resetTransientUi(ui);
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

void showStatus(blockfall::UiViewState& ui, std::string text, double seconds) {
    ui.statusLine = std::move(text);
    ui.statusSecondsLeft = seconds;
}

void handleTickFeedback(const blockfall::GameTickEvents& ev, blockfall::UiViewState& ui) {
    if (ev.locked) {
        ui.flashAlpha = 0.10;
        ui.flashSecondsLeft = 0.06;
    }
    if (ev.linesCleared > 0 || ev.tSpin) {
        std::string text;
        if (ev.tSpin) {
            text = ev.tSpinMini ? "T-SPIN MINI" : "T-SPIN";
        }
        switch (ev.lineClearKind) {
            case blockfall::LineClearKind::Single:
                text += text.empty() ? "SINGLE" : " SINGLE";
                break;
            case blockfall::LineClearKind::Double:
                text += text.empty() ? "DOUBLE" : " DOUBLE";
                break;
            case blockfall::LineClearKind::Triple:
                text += text.empty() ? "TRIPLE" : " TRIPLE";
                break;
            case blockfall::LineClearKind::Tetris:
                text = "TETRIS";
                break;
            case blockfall::LineClearKind::None:
                break;
        }
        if (ev.backToBack && (ev.lineClearKind == blockfall::LineClearKind::Tetris ||
                              (ev.tSpin && !ev.tSpinMini && ev.linesCleared > 0))) {
            text += " B2B";
        }
        if (ev.combo > 0) {
            text += "  COMBO x" + std::to_string(ev.combo);
        }
        if (!text.empty()) {
            showStatus(ui, text, 1.1);
        }
        ui.flashAlpha = ev.lineClearKind == blockfall::LineClearKind::Tetris ? 0.20 : 0.14;
        ui.flashSecondsLeft = 0.10;
    }
    if (ev.levelUp) {
        ui.levelUpSecondsLeft = 1.2;
    }
}

// macOS bundles keep assets in Contents/Resources; switching there keeps the
// relative "assets/..." paths working regardless of the launch directory.
void useBundledAssetsIfPresent() {
    const std::string appDir = GetApplicationDirectory();
    const std::string resources = appDir + "../Resources";
    if (DirectoryExists((resources + "/assets").c_str())) {
        ChangeDirectory(resources.c_str());
    }
}

}  // namespace

int main() {
    constexpr int kScreenWidth = 960;
    constexpr int kScreenHeight = 720;

    useBundledAssetsIfPresent();
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(kScreenWidth, kScreenHeight, "Blockfall");
    SetWindowMinSize(800, 600);
    SetExitKey(0);  // Escape is used for pause/back.
    SetTargetFPS(60);

    blockfall::loadRenderer();

    blockfall::Game game;
    game.setRandomSeed();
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

        if (ui.statusSecondsLeft > 0.0) {
            ui.statusSecondsLeft = std::max(0.0, ui.statusSecondsLeft - frameDelta);
        }
        if (ui.levelUpSecondsLeft > 0.0) {
            ui.levelUpSecondsLeft = std::max(0.0, ui.levelUpSecondsLeft - frameDelta);
        }
        if (ui.flashSecondsLeft > 0.0) {
            ui.flashSecondsLeft = std::max(0.0, ui.flashSecondsLeft - frameDelta);
            if (ui.flashSecondsLeft == 0.0) ui.flashAlpha = 0.0;
        }

        const blockfall::InputFrame frameInput = input.poll();
        UiInput uiInput = pollUiInput();
        ui.pointerX = uiInput.mouseX;
        ui.pointerY = uiInput.mouseY;
        ui.pointerDown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        updateMouseCursor(game, ui, uiInput.mouseX, uiInput.mouseY);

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
                    beginNewRun(game, ui, blockfall::GameMode::Marathon);
                    clearPending(pending);
                    previousState = game.state();
                } else if (blockfall::uiMainMenuSprintHit(uiInput.mouseX, uiInput.mouseY)) {
                    ui.mainMenuIndex = 1;
                    beginNewRun(game, ui, blockfall::GameMode::Sprint);
                    clearPending(pending);
                    previousState = game.state();
                }
            } else if (uiInput.confirm) {
                const blockfall::GameMode mode = (ui.mainMenuIndex == 0)
                                                     ? blockfall::GameMode::Marathon
                                                     : blockfall::GameMode::Sprint;
                beginNewRun(game, ui, mode);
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
            if (uiInput.restart && !ui.pauseRestartConfirm) {
                ui.pauseRestartConfirm = true;
                ui.pauseRestartConfirmIndex = 0; // R implies confirm intent; Enter confirms.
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
                            returnToMenu(game, ui);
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
                if (uiInput.up || uiInput.down || uiInput.left || uiInput.right) {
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
                        restartRun(game, ui);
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
            if (uiInput.restart) {
                restartRun(game, ui);
                clearPending(pending);
                previousState = game.state();
                blockfall::drawFrame(game, ui);
                continue;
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
                    restartRun(game, ui);
                    clearPending(pending);
                    previousState = game.state();
                } else {
                    returnToMenu(game, ui);
                    ui.resultIndex = 0;
                    clearPending(pending);
                    previousState = game.state();
                }
            } else if (uiInput.back) {
                returnToMenu(game, ui);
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
        if (uiInput.restart) {
            game.pause();
            ui.pauseIndex = 1;
            ui.pauseRestartConfirm = true;
            ui.pauseRestartConfirmIndex = 0;
            clearPending(pending);
            previousState = game.state();
            blockfall::drawFrame(game, ui);
            continue;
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
            if (ev.moved) audio.playMove();
            if (ev.softDropped) audio.playSoftDrop();
            if (ev.hardDropped) audio.playHardDrop();
            if (ev.held) audio.playHold();
            if (ev.rotated) audio.playRotate();
            if (ev.locked && !ev.hardDropped) audio.playLock();
            if (ev.tetrisCleared) {
                audio.playTetrisClear();
            } else if (ev.linesCleared > 0) {
                audio.playLineClear();
            }
            if (ev.levelUp) audio.playLevelUp();
            if (ev.sprintCompleted) audio.playSprintComplete();
            if (ev.gameOver) audio.playGameOver();
            handleTickFeedback(ev, ui);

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
