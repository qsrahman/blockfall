#include <raylib.h>

#include <algorithm>
#include <string>

#include "app_controller.h"
#include "audio.h"
#include "game.h"
#include "input.h"
#include "input_mapping.h"
#include "persistence.h"
#include "renderer.h"
#include "ui_layout.h"

namespace {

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
            for (int i = 0; i < blockfall::kPauseItemCount; ++i) {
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
    if (cues.moved) audio.play(blockfall::Sfx::Move);
    if (cues.softDropped) audio.play(blockfall::Sfx::SoftDrop);
    if (cues.hardDropped) audio.play(blockfall::Sfx::HardDrop);
    if (cues.held) audio.play(blockfall::Sfx::Hold);
    if (cues.rotated) audio.play(blockfall::Sfx::Rotate);
    if (cues.locked) audio.play(blockfall::Sfx::Lock);
    if (cues.tSpin) audio.play(blockfall::Sfx::TSpin);
    if (cues.tetrisClear) {
        audio.play(blockfall::Sfx::TetrisClear);
    } else if (cues.lineClear) {
        audio.play(blockfall::Sfx::LineClear);
    }
    if (cues.levelUp) audio.play(blockfall::Sfx::LevelUp);
    if (cues.sprintComplete) audio.play(blockfall::Sfx::SprintComplete);
    if (cues.gameOver) audio.play(blockfall::Sfx::GameOver);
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
    const bool bundled = useBundledAssetsIfPresent();
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(blockfall::kVirtualWidth, blockfall::kVirtualHeight, "Blockfall");
    if (!bundled) {
        applyWindowIcon();
    }
    SetWindowMinSize(800, 600);
    SetExitKey(0);  // Escape is used for pause/back.
    SetTargetFPS(60);

    blockfall::loadRenderer();

    blockfall::Game game;
    blockfall::InputMapper input;
    blockfall::UiViewState ui{};

    const std::filesystem::path savePath = blockfall::defaultSavePath();
    ui.save = blockfall::loadSaveData(savePath);

    blockfall::AudioManager audio;
    audio.setEnabled(ui.save.soundEnabled);
    audio.setMusicEnabled(ui.save.musicEnabled);
    audio.load();

    blockfall::AppController controller(game, ui);

    double previous = GetTime();
    double accumulator = 0.0;
    bool cursorHidden = false;
    std::string windowTitle;

    auto syncPresentation = [&](bool focused) {
        if (audio.enabled() != ui.save.soundEnabled) {
            audio.setEnabled(ui.save.soundEnabled);
        }
        if (audio.musicEnabled() != ui.save.musicEnabled) {
            audio.setMusicEnabled(ui.save.musicEnabled);
        }
        if (controller.saveDirty()) {
            blockfall::saveSaveData(savePath, ui.save);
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
        audio.update();

        const blockfall::RawInput rawInput = blockfall::pollRawInput();
        const blockfall::MappedInput mappedInput = input.poll(rawInput, frameDelta);
        const blockfall::InputFrame frameInput = mappedInput.gameplay;
        blockfall::UiInput uiInput = mappedInput.ui;
        ui.pointerX = uiInput.mouseX;
        ui.pointerY = uiInput.mouseY;
        ui.pointerDown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        updateMouseCursor(game, ui, uiInput.mouseX, uiInput.mouseY);
        if (uiInput.fullscreen) {
            ToggleFullscreen();
        }
        const bool focused = uiInput.windowFocused;
        const blockfall::GameState stateBeforeFrame = game.state();
        const blockfall::FrameOutcome outcome = controller.handleFrame(uiInput, frameInput);
        syncPresentation(focused);
        if (outcome.uiHandled) {
            if (game.state() != stateBeforeFrame) {
                input.rebaseUiNavigation(rawInput);
            }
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

        if (game.state() != stateBeforeFrame) {
            input.rebaseUiNavigation(rawInput);
        }
        syncPresentation(focused);
        blockfall::drawFrame(game, ui);
    }

    blockfall::saveSaveData(savePath, ui.save);
    audio.unload();
    blockfall::unloadRenderer();
    CloseWindow();
    return 0;
}
