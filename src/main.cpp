#include <raylib.h>

#include <algorithm>
#include <string>

#include "app_controller.h"
#include "audio.h"
#include "game.h"
#include "input.h"
#include "persistence.h"
#include "renderer.h"
#include "ui_layout.h"

namespace {

blockfall::UiInput pollUiInput() {
    blockfall::UiInput ui{};
    ui.up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    ui.down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    ui.left = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A);
    ui.right = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D);
    const bool altDown = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
    ui.confirm = (IsKeyPressed(KEY_ENTER) && !altDown) || IsKeyPressed(KEY_SPACE);
    ui.fullscreen = IsKeyPressed(KEY_F11) || (altDown && IsKeyPressed(KEY_ENTER));
    ui.back = IsKeyPressed(KEY_ESCAPE);
    ui.quit = IsKeyPressed(KEY_Q);
    ui.toggleSound = IsKeyPressed(KEY_M);
    ui.restart = IsKeyPressed(KEY_R);
    ui.mouseClicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    ui.windowFocused = IsWindowFocused();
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

void applyAudioCues(blockfall::AudioManager& audio, const blockfall::TickCues& cues) {
    if (cues.moved) audio.playMove();
    if (cues.softDropped) audio.playSoftDrop();
    if (cues.hardDropped) audio.playHardDrop();
    if (cues.held) audio.playHold();
    if (cues.rotated) audio.playRotate();
    if (cues.locked) audio.playLock();
    if (cues.tSpin) audio.playTSpin();
    if (cues.tetrisClear) {
        audio.playTetrisClear();
    } else if (cues.lineClear) {
        audio.playLineClear();
    }
    if (cues.levelUp) audio.playLevelUp();
    if (cues.sprintComplete) audio.playSprintComplete();
    if (cues.gameOver) audio.playGameOver();
}

void syncWindowChrome(const blockfall::Game& game, bool focused, bool& cursorHidden,
                      std::string& windowTitle) {
    const char* title = "Blockfall";
    switch (game.state()) {
        case blockfall::GameState::MainMenu:
            title = "Blockfall";
            break;
        case blockfall::GameState::Playing:
            title = game.mode() == blockfall::GameMode::Marathon ? "Blockfall - Marathon"
                                                                 : "Blockfall - Sprint";
            break;
        case blockfall::GameState::Paused:
            title = "Blockfall - Paused";
            break;
        case blockfall::GameState::GameOver:
            title = "Blockfall - Game Over";
            break;
        case blockfall::GameState::Completed:
            title = "Blockfall - Sprint Complete";
            break;
    }
    if (windowTitle != title) {
        windowTitle = title;
        SetWindowTitle(windowTitle.c_str());
    }

    // The playfield has no pointer interaction, so hide the cursor while playing.
    const bool hideCursor = game.state() == blockfall::GameState::Playing && focused;
    if (hideCursor != cursorHidden) {
        cursorHidden = hideCursor;
        if (hideCursor) {
            HideCursor();
        } else {
            ShowCursor();
        }
    }
}

#if defined(__APPLE__)
extern "C" void blockfallSetDockIcon(const char* path);
#endif

// macOS bundles keep assets in Contents/Resources; switching there keeps the
// relative "assets/..." paths working regardless of the launch directory.
bool useBundledAssetsIfPresent() {
    const std::string appDir = GetApplicationDirectory();
    const std::string resources = appDir + "../Resources";
    if (DirectoryExists((resources + "/assets").c_str())) {
        ChangeDirectory(resources.c_str());
        return true;
    }
    return false;
}

// Non-bundle runs (dev binaries) need an explicit icon; bundles use Info.plist.
void applyWindowIcon() {
    const char* iconPath = "assets/icon.png";
    if (!FileExists(iconPath)) {
        return;
    }
#if defined(__APPLE__)
    // GLFW has no window-icon API on macOS, so set the Dock icon directly.
    blockfallSetDockIcon(iconPath);
#else
    Image icon = LoadImage(iconPath);
    if (icon.data == nullptr) {
        return;
    }
    SetWindowIcon(icon);
    UnloadImage(icon);
#endif
}

}  // namespace

int main() {
    constexpr int kScreenWidth = 960;
    constexpr int kScreenHeight = 720;

    const bool bundled = useBundledAssetsIfPresent();
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(kScreenWidth, kScreenHeight, "Blockfall");
    if (!bundled) {
        applyWindowIcon();
    }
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

    blockfall::AppController controller(game, ui, save);

    double previous = GetTime();
    double accumulator = 0.0;
    bool cursorHidden = false;
    std::string windowTitle;

    auto syncPresentation = [&](bool focused) {
        if (audio.enabled() != ui.soundEnabled) {
            audio.setEnabled(ui.soundEnabled);
        }
        if (controller.saveDirty()) {
            blockfall::saveSaveData(savePath, save);
            controller.clearSaveDirty();
        }
        syncWindowChrome(game, focused, cursorHidden, windowTitle);
    };

    while (!WindowShouldClose() && !controller.quitRequested()) {
        const double now = GetTime();
        const double frameDelta =
            std::clamp(now - previous, 0.0, blockfall::kMaxFrameDeltaSeconds);
        previous = now;

        controller.updateTimers(frameDelta);

        const blockfall::InputFrame frameInput = input.poll();
        blockfall::UiInput uiInput = pollUiInput();
        ui.pointerX = uiInput.mouseX;
        ui.pointerY = uiInput.mouseY;
        ui.pointerDown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        updateMouseCursor(game, ui, uiInput.mouseX, uiInput.mouseY);
        if (uiInput.fullscreen) {
            ToggleFullscreen();
        }
        const bool focused = uiInput.windowFocused;
        const blockfall::FrameOutcome outcome = controller.handleFrame(uiInput, frameInput);
        syncPresentation(focused);
        if (outcome.uiHandled) {
            blockfall::drawFrame(game, ui);
            continue;
        }

        accumulator += frameDelta;
        while (accumulator >= blockfall::kFixedStepSeconds) {
            blockfall::TickCues cues{};
            const bool stillPlaying = controller.stepFixed(blockfall::kFixedStepSeconds, cues);
            applyAudioCues(audio, cues);
            accumulator -= blockfall::kFixedStepSeconds;
            if (!stillPlaying) {
                break;
            }
        }

        syncPresentation(focused);
        blockfall::drawFrame(game, ui);
    }

    blockfall::saveSaveData(savePath, save);
    audio.unload();
    blockfall::unloadRenderer();
    CloseWindow();
    return 0;
}
