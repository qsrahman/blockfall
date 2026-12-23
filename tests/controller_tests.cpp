#include "app_controller.h"
#include "game_test_access.h"
#include "test_support.h"
#include "ui_layout.h"

#include <iostream>

namespace {

using blockfall::AppController;
using blockfall::FrameOutcome;
using blockfall::Game;
using blockfall::GameMode;
using blockfall::GameRules;
using blockfall::GameState;
using blockfall::GameTestAccess;
using blockfall::GameTickEvents;
using blockfall::InputFrame;
using blockfall::kFixedStepSeconds;
using blockfall::LineClearKind;
using blockfall::TickCues;
using blockfall::UiInput;
using blockfall::UiViewState;
using blockfall::cellFor;
using blockfall::PieceType;
using blockfall::test::counts;

UiInput noInput() { return UiInput{}; }

InputFrame noGameplay() { return InputFrame{}; }

UiInput pauseKey() {
    UiInput input;
    input.pause = true;
    return input;
}

void test_main_menu_navigation_start_and_quit() {
    Game game(GameRules{}, 7u);
    UiViewState ui{};
    AppController controller(game, ui);

    UiInput input = noInput();
    input.down = true;
    FrameOutcome outcome = controller.handleFrame(input, noGameplay());
    BF_TEST(outcome.uiHandled);
    BF_TEST_EQ(ui.mainMenuIndex, 1);
    BF_TEST_EQ(game.state(), GameState::MainMenu);

    input = noInput();
    input.confirm = true;
    outcome = controller.handleFrame(input, noGameplay());
    BF_TEST(outcome.uiHandled);
    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.mode(), GameMode::Sprint);

    Game quitGame(GameRules{}, 1u);
    UiViewState quitUi{};
    AppController quitController(quitGame, quitUi);
    input = noInput();
    input.quit = true;
    outcome = quitController.handleFrame(input, noGameplay());
    BF_TEST(outcome.uiHandled);
    BF_TEST(quitController.quitRequested());

    // Mouse click starts the clicked mode.
    Game mouseGame(GameRules{}, 1u);
    UiViewState mouseUi{};
    AppController mouseController(mouseGame, mouseUi);
    input = noInput();
    input.mouseClicked = true;
    input.mouseX = 300;
    input.mouseY = 300;  // inside the Sprint card
    outcome = mouseController.handleFrame(input, noGameplay());
    BF_TEST(outcome.uiHandled);
    BF_TEST_EQ(mouseGame.state(), GameState::Playing);
    BF_TEST_EQ(mouseGame.mode(), GameMode::Sprint);
}

void test_controller_pause_resume_and_restart_confirmation() {
    Game game(GameRules{}, 3u);
    game.start(GameMode::Marathon);
    UiViewState ui{};
    AppController controller(game, ui);

    InputFrame gameplay = noGameplay();
    FrameOutcome outcome = controller.handleFrame(pauseKey(), gameplay);
    BF_TEST(outcome.uiHandled);
    BF_TEST_EQ(game.state(), GameState::Paused);

    // Escape resumes and clears pending gameplay edges.
    UiInput input = noInput();
    input.back = true;
    outcome = controller.handleFrame(input, noGameplay());
    BF_TEST(outcome.uiHandled);
    BF_TEST_EQ(game.state(), GameState::Playing);

    // Pause again, open restart confirmation with R (defaults to YES), then confirm.
    gameplay = noGameplay();
    controller.handleFrame(pauseKey(), gameplay);
    BF_TEST_EQ(game.state(), GameState::Paused);

    GameTestAccess::setScore(game, 500);
    input = noInput();
    input.restart = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST(ui.pauseRestartConfirm);
    BF_TEST_EQ(ui.pauseRestartConfirmIndex, 0);

    input = noInput();
    input.confirm = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST(!ui.pauseRestartConfirm);
    BF_TEST_EQ(game.stats().score, 0);

    // Restart confirm defaults to NO when chosen from the pause menu.
    gameplay = noGameplay();
    controller.handleFrame(pauseKey(), gameplay);
    input = noInput();
    input.down = true;  // pauseIndex -> RESTART
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.pauseIndex, 1);
    input = noInput();
    input.confirm = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST(ui.pauseRestartConfirm);
    BF_TEST_EQ(ui.pauseRestartConfirmIndex, 1);
    input = noInput();
    input.confirm = true;  // NO keeps the run paused
    controller.handleFrame(input, noGameplay());
    BF_TEST(!ui.pauseRestartConfirm);
    BF_TEST_EQ(game.state(), GameState::Paused);
}

void test_controller_pause_menu_sound_and_main_menu() {
    Game game(GameRules{}, 5u);
    game.start(GameMode::Marathon);
    UiViewState ui{};
    AppController controller(game, ui);

    InputFrame gameplay = noGameplay();
    controller.handleFrame(pauseKey(), gameplay);

    UiInput input = noInput();
    input.toggleSound = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.save.soundEnabled, false);
    BF_TEST(controller.saveDirty());
    controller.clearSaveDirty();

    // Music has its own toggle and persists separately from the master sound.
    input = noInput();
    input.toggleMusic = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.save.musicEnabled, false);
    BF_TEST_EQ(ui.save.soundEnabled, false);
    BF_TEST(controller.saveDirty());
    controller.clearSaveDirty();
    input = noInput();
    input.toggleMusic = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.save.musicEnabled, true);
    BF_TEST(controller.saveDirty());
    controller.clearSaveDirty();

    // Move to SOUND and activate it.
    input = noInput();
    input.down = true;
    controller.handleFrame(input, noGameplay());
    input = noInput();
    input.down = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.pauseIndex, 2);
    input = noInput();
    input.confirm = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.save.soundEnabled, true);
    BF_TEST(controller.saveDirty());

    // Move to MUSIC and activate it.
    input = noInput();
    input.down = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.pauseIndex, 3);
    const bool musicBefore = ui.save.musicEnabled;
    controller.clearSaveDirty();
    input = noInput();
    input.confirm = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.save.musicEnabled, !musicBefore);
    BF_TEST(controller.saveDirty());

    // Move to MAIN MENU and confirm.
    input = noInput();
    input.down = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.pauseIndex, 4);
    input = noInput();
    input.confirm = true;
    FrameOutcome outcome = controller.handleFrame(input, noGameplay());
    BF_TEST(outcome.uiHandled);
    BF_TEST_EQ(game.state(), GameState::MainMenu);
    BF_TEST_EQ(ui.pauseIndex, 0);
    BF_TEST(!ui.pauseRestartConfirm);
}

void test_controller_result_records_and_retry() {
    Game game(GameRules{}, 11u);
    game.start(GameMode::Marathon);
    UiViewState ui{};
    AppController controller(game, ui);

    GameTestAccess::setScore(game, 4321);
    GameTestAccess::setBoardCell(game, 0, 1, cellFor(PieceType::J));
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.state(), GameState::GameOver);

    FrameOutcome outcome = controller.handleFrame(noInput(), noGameplay());
    BF_TEST(outcome.uiHandled);
    BF_TEST_EQ(ui.save.marathonBestScore, 4321);
    BF_TEST(ui.newRecord);
    BF_TEST(controller.saveDirty());
    controller.clearSaveDirty();

    // Confirm is swallowed briefly so a mashed hard-drop key can't skip the result screen.
    UiInput input = noInput();
    input.confirm = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(game.state(), GameState::GameOver);
    controller.updateTimers(1.0);

    input = noInput();
    input.confirm = true;  // resultIndex 0 = RETRY
    outcome = controller.handleFrame(input, noGameplay());
    BF_TEST(outcome.uiHandled);
    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.mode(), GameMode::Marathon);
    BF_TEST_EQ(game.stats().score, 0);
    BF_TEST(!ui.newRecord);

    // Top out again and choose MAIN MENU via keyboard.
    GameTestAccess::setScore(game, 100);
    GameTestAccess::setBoardCell(game, 0, 1, cellFor(PieceType::J));
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.state(), GameState::GameOver);
    controller.handleFrame(noInput(), noGameplay());  // state-entry sync
    BF_TEST_EQ(ui.save.marathonBestScore, 4321);           // lower score keeps record
    BF_TEST(!ui.newRecord);

    controller.updateTimers(1.0);
    input = noInput();
    input.down = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.resultIndex, 1);
    input = noInput();
    input.confirm = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(game.state(), GameState::MainMenu);
    BF_TEST_EQ(ui.resultIndex, 0);
}

void test_controller_sprint_completion_record() {
    Game game(GameRules{}, 23u);
    game.start(GameMode::Sprint);
    UiViewState ui{};
    AppController controller(game, ui);

    GameTestAccess::setLines(game, 40);
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.state(), GameState::Completed);
    controller.handleFrame(noInput(), noGameplay());
    BF_TEST(ui.save.sprintHasBestTime);
    BF_TEST_EQ(ui.save.sprintBestTimeMs, 0);
    BF_TEST(ui.newRecord);

    // R on the result screen starts a fresh run in the same mode.
    UiInput input = noInput();
    input.restart = true;
    FrameOutcome outcome = controller.handleFrame(input, noGameplay());
    BF_TEST(outcome.uiHandled);
    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.mode(), GameMode::Sprint);
    BF_TEST_EQ(game.displayLines(), 0);
}

void test_controller_playing_focus_auto_pause_and_input_merge() {
    Game game(GameRules{}, 9u);
    game.start(GameMode::Marathon);
    UiViewState ui{};
    AppController controller(game, ui);

    InputFrame gameplay = noGameplay();
    gameplay.moveLeftPressed = true;
    gameplay.moveLeftHeld = true;
    FrameOutcome outcome = controller.handleFrame(noInput(), gameplay);
    BF_TEST(!outcome.uiHandled);
    BF_TEST(controller.pending().moveLeftPressed);
    BF_TEST(controller.pending().moveLeftHeld);

    UiInput focusLost = noInput();
    focusLost.windowFocused = false;
    outcome = controller.handleFrame(focusLost, noGameplay());
    BF_TEST(outcome.uiHandled);
    BF_TEST_EQ(game.state(), GameState::Paused);
    BF_TEST_EQ(ui.pauseIndex, 0);
    BF_TEST(!ui.pauseRestartConfirm);
    BF_TEST(!controller.pending().moveLeftPressed);
    BF_TEST(!controller.pending().moveLeftHeld);

    // Sound toggle during play updates state and marks save dirty.
    game.resume();
    controller.handleFrame(noInput(), noGameplay());
    UiInput sound = noInput();
    sound.toggleSound = true;
    controller.handleFrame(sound, noGameplay());
    BF_TEST_EQ(ui.save.soundEnabled, false);
    BF_TEST(controller.saveDirty());
}

void test_controller_step_fixed_clears_edges_and_updates_feedback() {
    Game game(GameRules{}, 13u);
    game.start(GameMode::Marathon);
    UiViewState ui{};
    AppController controller(game, ui);

    InputFrame gameplay = noGameplay();
    gameplay.hardDropPressed = true;
    FrameOutcome outcome = controller.handleFrame(noInput(), gameplay);
    BF_TEST(!outcome.uiHandled);
    BF_TEST(controller.pending().hardDropPressed);

    TickCues cues{};
    const bool stillPlaying = controller.stepFixed(kFixedStepSeconds, cues);
    BF_TEST(stillPlaying);
    BF_TEST(cues.hardDropped);
    BF_TEST(!cues.locked);  // hard drop suppresses the separate lock cue
    BF_TEST(!controller.pending().hardDropPressed);
    BF_TEST(ui.flashSecondsLeft > 0.0);
    BF_TEST(ui.flashAlpha > 0.0);

    controller.updateTimers(1.0);
    BF_TEST_EQ(ui.flashSecondsLeft, 0.0);
    BF_TEST_EQ(ui.flashAlpha, 0.0);
}

void test_tick_cues_mapping() {
    GameTickEvents events{};
    events.locked = true;
    events.hardDropped = true;
    TickCues cues = blockfall::tickCuesFor(events);
    BF_TEST(cues.hardDropped);
    BF_TEST(!cues.locked);

    events = GameTickEvents{};
    events.locked = true;
    events.tSpin = true;
    events.linesCleared = 2;
    events.lineClearKind = LineClearKind::Double;
    cues = blockfall::tickCuesFor(events);
    BF_TEST(cues.locked);
    BF_TEST(cues.tSpin);
    BF_TEST(!cues.lineClear);

    events = GameTickEvents{};
    events.locked = true;
    events.tetrisCleared = true;
    events.linesCleared = 4;
    events.lineClearKind = LineClearKind::Tetris;
    cues = blockfall::tickCuesFor(events);
    BF_TEST(cues.tetrisClear);
    BF_TEST(!cues.lineClear);

    events = GameTickEvents{};
    events.linesCleared = 1;
    events.lineClearKind = LineClearKind::Single;
    cues = blockfall::tickCuesFor(events);
    BF_TEST(cues.lineClear);
    BF_TEST(!cues.tetrisClear);

    events = GameTickEvents{};
    events.tSpin = true;  // zero-line T-spin still cues the accent
    cues = blockfall::tickCuesFor(events);
    BF_TEST(cues.tSpin);
    BF_TEST(!cues.lineClear);
}

void test_main_menu_hover_does_not_override_keyboard() {
    Game game(GameRules{}, 5u);
    UiViewState ui{};
    AppController controller(game, ui);

    // Moving onto the Sprint card selects it.
    UiInput input = noInput();
    input.mouseX = 300;
    input.mouseY = 300;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.mainMenuIndex, 1);

    // Cursor parked on Sprint: keyboard Up must stick across frames.
    input.up = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.mainMenuIndex, 0);
    input.up = false;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.mainMenuIndex, 0);
}

void test_controller_uses_injected_seed_source() {
    auto startWithSeed = [](std::uint32_t seed) {
        Game game(GameRules{}, 1u);
        UiViewState ui{};
        AppController controller(game, ui, [seed] { return seed; });
        UiInput input = noInput();
        input.confirm = true;
        controller.handleFrame(input, noGameplay());
        return game.queue().preview();
    };
    BF_TEST(startWithSeed(42u) == startWithSeed(42u));
    BF_TEST(startWithSeed(42u) != startWithSeed(43u));
}

void test_controller_menu_repeat_events() {
    Game game(GameRules{}, 17u);
    UiViewState ui{};
    AppController controller(game, ui);

    UiInput input = noInput();
    input.downRepeat = true;
    FrameOutcome outcome = controller.handleFrame(input, noGameplay());
    BF_TEST(outcome.uiHandled);
    BF_TEST_EQ(ui.mainMenuIndex, 1);
    input = noInput();
    input.upRepeat = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.mainMenuIndex, 0);

    // Menu lists accept repeats; the two-way restart confirmation does not.
    game.start(GameMode::Marathon);
    InputFrame gameplay = noGameplay();
    controller.handleFrame(pauseKey(), gameplay);
    BF_TEST_EQ(game.state(), GameState::Paused);
    input = noInput();
    input.downRepeat = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.pauseIndex, 1);
    input = noInput();
    input.upRepeat = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.pauseIndex, 0);

    ui.pauseRestartConfirm = true;
    ui.pauseRestartConfirmIndex = 1;
    input = noInput();
    input.upRepeat = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.pauseRestartConfirmIndex, 1);
    input = noInput();
    input.left = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.pauseRestartConfirmIndex, 0);

    ui.pauseRestartConfirm = false;
    game.resume();
    game.pause();
    GameTestAccess::setBoardCell(game, 0, 1, cellFor(PieceType::J));
    game.resume();
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.state(), GameState::GameOver);
    controller.handleFrame(noInput(), noGameplay());
    input = noInput();
    input.downRepeat = true;
    controller.handleFrame(input, noGameplay());
    BF_TEST_EQ(ui.resultIndex, 1);
}

void test_ui_layout_hit_testing() {
    BF_TEST(blockfall::uiMainMenuMarathonHit(300, 200));
    BF_TEST(!blockfall::uiMainMenuMarathonHit(10, 10));
    BF_TEST(blockfall::uiMainMenuSprintHit(300, 300));
    BF_TEST(blockfall::uiPauseItemHit(0, 400, 280));
    BF_TEST(blockfall::uiPauseItemHit(3, 400, 430));
    BF_TEST(blockfall::uiPauseItemHit(4, 400, 480));
    BF_TEST(!blockfall::uiPauseItemHit(5, 400, 480));
    BF_TEST(blockfall::uiPauseConfirmHit(0, 350, 360));
    BF_TEST(blockfall::uiPauseConfirmHit(1, 550, 360));
    BF_TEST(blockfall::uiResultItemHit(0, 320, 480));
    BF_TEST(blockfall::uiResultItemHit(1, 520, 480));
    BF_TEST(!blockfall::uiResultItemHit(2, 520, 480));
}

}  // namespace

int run_controller_tests() {
    counts().reset();

    test_main_menu_navigation_start_and_quit();
    test_controller_pause_resume_and_restart_confirmation();
    test_controller_pause_menu_sound_and_main_menu();
    test_controller_result_records_and_retry();
    test_controller_sprint_completion_record();
    test_controller_playing_focus_auto_pause_and_input_merge();
    test_controller_step_fixed_clears_edges_and_updates_feedback();
    test_tick_cues_mapping();
    test_main_menu_hover_does_not_override_keyboard();
    test_controller_uses_injected_seed_source();
    test_controller_menu_repeat_events();
    test_ui_layout_hit_testing();

    std::cout << "controller_tests: " << (counts().run - counts().failed) << "/" << counts().run
              << " assertions passed\n";
    return counts().failed;
}
