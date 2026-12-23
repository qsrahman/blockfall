#include "game.h"
#include "game_test_access.h"
#include "game_test_helpers.h"
#include "test_support.h"

namespace {

using blockfall::Board;
using blockfall::Game;
using blockfall::GameMode;
using blockfall::GameRules;
using blockfall::GameState;
using blockfall::GameTestAccess;
using blockfall::cellFor;
using blockfall::InputFrame;
using blockfall::kFixedStepSeconds;
using blockfall::kMaxFrameDeltaSeconds;
using blockfall::Piece;
using blockfall::PieceQueue;
using blockfall::PieceType;
using blockfall::Position;
using blockfall::Rotation;
using blockfall::test::counts;
using blockfall::test::countOccupied;
using blockfall::test::fillRowExcept;
using blockfall::test::firstQueuePiece;
using blockfall::test::setPlaceableActivePiece;

void test_start_spawns_first_piece_from_queue() {
    Game game(GameRules{}, 1234u);
    game.start(GameMode::Marathon);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.mode(), GameMode::Marathon);
    BF_TEST_EQ(game.activePiece().type, firstQueuePiece(1234u));
    BF_TEST_EQ(game.activePiece().rotation, Rotation::Spawn);
    BF_TEST_EQ(game.activePiece().origin.x, 3);
    BF_TEST_EQ(game.activePiece().origin.y, 0);
    BF_TEST(game.board().isEmpty(4, 1));
}

void test_start_resets_stats_and_board() {
    Game game(GameRules{}, 7u);
    game.start(GameMode::Sprint);
    game.pause();
    game.restart();

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.mode(), GameMode::Sprint);
    BF_TEST_EQ(game.stats().score, 0);
    BF_TEST_EQ(game.stats().lines, 0);
    BF_TEST_EQ(game.stats().level, 1);
    BF_TEST_EQ(game.stats().combo, -1);
    BF_TEST_EQ(game.stats().backToBack, false);

    BF_TEST_EQ(countOccupied(game), 0);
}

void test_blocked_spawn_tops_out() {
    Game game(GameRules{}, 99u);
    game.start(GameMode::Marathon);
    BF_TEST_EQ(game.state(), GameState::Playing);

    const PieceType next = game.queue().preview()[0];
    const auto cells = blockfall::boardCells(next, Rotation::Spawn, 3, 0);
    for (const auto& cell : cells) {
        GameTestAccess::setBoardCell(game, cell.x, cell.y, 1);
    }

    BF_TEST_EQ(GameTestAccess::spawnActivePiece(game), false);
    BF_TEST_EQ(game.state(), GameState::GameOver);
}

void test_hard_drop_blocked_spawn_tops_out_without_consuming_queue() {
    Game game(GameRules{}, 36u);
    game.start(GameMode::Marathon);
    const PieceType next = game.queue().preview()[0];
    const Piece moved{game.activePiece().type, Rotation::Spawn, Position{0, 10}};
    setPlaceableActivePiece(game, moved);

    for (const Position& cell : blockfall::boardCells(next, Rotation::Spawn, 3, 0)) {
        GameTestAccess::setBoardCell(game, cell.x, cell.y, blockfall::cellFor(next));
    }

    InputFrame hardDrop;
    hardDrop.hardDropPressed = true;
    game.update(kFixedStepSeconds, hardDrop);

    const auto previewAfter = game.queue().preview();
    BF_TEST_EQ(game.state(), GameState::GameOver);
    BF_TEST_EQ(previewAfter[0], next);
    BF_TEST_EQ(game.activePiece().type, moved.type);
    BF_TEST(game.activePiece().origin.y > moved.origin.y);
    BF_TEST(countOccupied(game) >= 4);
}

void test_hold_stores_active_and_spawns_next_once() {
    Game game(GameRules{}, 31u);
    game.start(GameMode::Marathon);
    const PieceType first = game.activePiece().type;
    const PieceType next = game.queue().preview()[0];

    InputFrame hold;
    hold.holdPressed = true;
    game.update(kFixedStepSeconds, hold);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST(game.heldPiece() == first);
    BF_TEST_EQ(game.activePiece().type, next);
    BF_TEST_EQ(game.activePiece().rotation, Rotation::Spawn);
    BF_TEST_EQ(game.activePiece().origin.x, 3);
    BF_TEST_EQ(game.activePiece().origin.y, 0);
    BF_TEST_EQ(game.holdAvailable(), false);

    game.update(kFixedStepSeconds, hold);
    BF_TEST(game.heldPiece() == first);
    BF_TEST_EQ(game.activePiece().type, next);
}

void test_hold_swap_uses_spawn_orientation() {
    Game game(GameRules{}, 32u);
    game.start(GameMode::Marathon);
    const PieceType activeBefore = game.activePiece().type;
    const PieceType incoming = activeBefore == PieceType::T ? PieceType::L : PieceType::T;
    GameTestAccess::setHeldType(game, incoming);
    setPlaceableActivePiece(
        game, Piece{activeBefore, Rotation::Right, Position{5, 10}});

    InputFrame hold;
    hold.holdPressed = true;
    game.update(kFixedStepSeconds, hold);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.activePiece().type, incoming);
    BF_TEST_EQ(game.activePiece().rotation, Rotation::Spawn);
    BF_TEST_EQ(game.activePiece().origin.x, 3);
    BF_TEST_EQ(game.activePiece().origin.y, 0);
    BF_TEST(game.heldPiece() == activeBefore);
    BF_TEST_EQ(game.holdAvailable(), false);
}

void test_hold_resets_after_lock() {
    Game game(GameRules{}, 33u);
    game.start(GameMode::Marathon);
    const PieceType first = game.activePiece().type;
    const PieceType next = game.queue().preview()[0];

    InputFrame hold;
    hold.holdPressed = true;
    game.update(kFixedStepSeconds, hold);
    BF_TEST(game.heldPiece() == first);
    BF_TEST_EQ(game.activePiece().type, next);

    InputFrame hardDrop;
    hardDrop.hardDropPressed = true;
    game.update(kFixedStepSeconds, hardDrop);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.holdAvailable(), true);
    BF_TEST(game.heldPiece() == first);
    const PieceType reclaimed = game.activePiece().type;

    game.update(kFixedStepSeconds, hold);
    BF_TEST_EQ(game.activePiece().type, first);
    BF_TEST(game.heldPiece() == reclaimed);
    BF_TEST_EQ(game.holdAvailable(), false);
}

void test_blocked_hold_is_ignored_and_tops_out() {
    Game game(GameRules{}, 34u);
    game.start(GameMode::Marathon);
    const PieceType activeBefore = game.activePiece().type;
    const PieceType incoming = activeBefore == PieceType::J ? PieceType::L : PieceType::J;
    setPlaceableActivePiece(
        game, Piece{activeBefore, Rotation::Spawn, Position{3, 10}});
    GameTestAccess::setHeldType(game, incoming);
    for (const Position& cell : blockfall::boardCells(incoming, Rotation::Spawn, 3, 0)) {
        GameTestAccess::setBoardCell(game, cell.x, cell.y, blockfall::cellFor(incoming));
    }

    InputFrame hold;
    hold.holdPressed = true;
    game.update(kFixedStepSeconds, hold);

    BF_TEST_EQ(game.state(), GameState::GameOver);
    BF_TEST_EQ(game.activePiece().type, activeBefore);
    BF_TEST_EQ(game.activePiece().origin.x, 3);
    BF_TEST_EQ(game.activePiece().origin.y, 10);
    BF_TEST(game.heldPiece() == incoming);
    BF_TEST_EQ(game.holdAvailable(), true);
}

void test_update_is_noop_when_not_playing() {
    Game game(GameRules{}, 5u);
    game.start(GameMode::Marathon);
    game.pause();
    const auto before = game.activePiece();
    InputFrame input;
    input.moveRightPressed = true;
    input.rotateCwPressed = true;
    input.softDropHeld = true;
    input.hardDropPressed = true;
    game.update(kFixedStepSeconds, input);
    BF_TEST_EQ(game.state(), GameState::Paused);
    BF_TEST_EQ(game.activePiece().type, before.type);
    BF_TEST_EQ(game.activePiece().rotation, before.rotation);
    BF_TEST_EQ(game.activePiece().origin.x, before.origin.x);
    BF_TEST_EQ(game.activePiece().origin.y, before.origin.y);
    BF_TEST_EQ(game.stats().score, 0);
}

void test_return_to_main_menu_resets_run_state() {
    Game game(GameRules{}, 932u);
    game.start(GameMode::Marathon);
    GameTestAccess::setScore(game, 999);
    GameTestAccess::setLines(game, 12);
    GameTestAccess::setLevel(game, 3);

    game.returnToMainMenu();

    BF_TEST_EQ(game.state(), GameState::MainMenu);
    BF_TEST_EQ(game.mode(), GameMode::Marathon);
    BF_TEST_EQ(game.stats().score, 0);
    BF_TEST_EQ(game.stats().lines, 0);
    BF_TEST_EQ(game.stats().level, 1);
    BF_TEST_EQ(game.stats().combo, -1);
    BF_TEST_EQ(game.stats().backToBack, false);
    BF_TEST_EQ(countOccupied(game), 0);
}

void test_sprint_completes_at_40_lines_and_caps_display() {
    Game game(GameRules{}, 930u);
    game.start(GameMode::Sprint);
    for (int x = 0; x < Board::width(); ++x) {
        if (x < 3 || x > 6) {
            GameTestAccess::setBoardCell(game, x, 21, blockfall::cellFor(PieceType::J));
        }
    }
    GameTestAccess::setLines(game, 39);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 1);
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::Completed);
    BF_TEST_EQ(game.stats().lines, 40);
    BF_TEST_EQ(game.displayLines(), 40);
    BF_TEST_EQ(game.stats().score, 100);  // single at level 1
}

void test_sprint_overclear_awards_full_score_and_caps_lines() {
    Game game(GameRules{}, 931u);
    game.start(GameMode::Sprint);
    for (int row = 18; row <= 21; ++row) {
        for (int x = 0; x < Board::width(); ++x) {
            GameTestAccess::setBoardCell(game, x, row,
                                         (x != 5) ? blockfall::cellFor(PieceType::J) : Board::kEmpty);
        }
    }
    GameTestAccess::setLines(game, 38);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 1);
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Right, Position{3, 18}});

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::Completed);
    BF_TEST_EQ(game.stats().lines, 42);    // full clear counted internally
    BF_TEST_EQ(game.displayLines(), 40);    // capped for Sprint display
    BF_TEST_EQ(game.stats().score, 800);    // full Tetris score awarded
}

void test_sprint_top_out_before_goal_is_game_over() {
    Game game(GameRules{}, 932u);
    game.start(GameMode::Sprint);
    // Hidden-row occupancy remains after lock, and Sprint goal was not reached.
    GameTestAccess::setBoardCell(game, 0, 1, blockfall::cellFor(PieceType::J));
    GameTestAccess::setLines(game, 39);
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::GameOver);
    BF_TEST_EQ(game.stats().lines, 39);
    BF_TEST_EQ(game.displayLines(), 39);
}

void test_sprint_completion_wins_over_hidden_row_top_out() {
    Game game(GameRules{}, 935u);
    game.start(GameMode::Sprint);
    // Hidden-row cell will shift down after the clear but completion is checked first.
    GameTestAccess::setBoardCell(game, 0, 0, blockfall::cellFor(PieceType::J));
    for (int x = 0; x < Board::width(); ++x) {
        if (x < 3 || x > 6) {
            GameTestAccess::setBoardCell(game, x, 21, blockfall::cellFor(PieceType::J));
        }
    }
    GameTestAccess::setLines(game, 39);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 1);
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::Completed);
    BF_TEST_EQ(game.stats().lines, 40);
    BF_TEST_EQ(game.displayLines(), 40);
    BF_TEST_EQ(game.stats().score, 100);
}

void test_elapsed_time_runs_only_while_playing() {
    Game game(GameRules{}, 933u);
    game.start(GameMode::Sprint);
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});

    BF_TEST_EQ(game.elapsedSeconds(), 0.0);
    game.update(kFixedStepSeconds, InputFrame{});
    BF_TEST(game.elapsedSeconds() > 0.0);

    const double afterTick = game.elapsedSeconds();
    game.pause();
    game.update(kFixedStepSeconds, InputFrame{});
    BF_TEST_EQ(game.elapsedSeconds(), afterTick);

    game.resume();
    game.update(kFixedStepSeconds, InputFrame{});
    BF_TEST(game.elapsedSeconds() > afterTick);
}

void test_sprint_timer_stops_on_completion() {
    Game game(GameRules{}, 934u);
    game.start(GameMode::Sprint);
    for (int x = 0; x < Board::width(); ++x) {
        if (x < 3 || x > 6) {
            GameTestAccess::setBoardCell(game, x, 21, blockfall::cellFor(PieceType::J));
        }
    }
    GameTestAccess::setLines(game, 39);
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});
    game.update(kFixedStepSeconds, InputFrame{});
    const double beforeLock = game.elapsedSeconds();

    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.state(), GameState::Completed);
    const double atCompletion = game.elapsedSeconds();

    game.update(kFixedStepSeconds, InputFrame{});
    BF_TEST_EQ(game.elapsedSeconds(), atCompletion);
    BF_TEST(atCompletion >= beforeLock);
}

void test_ghost_matches_hard_drop_destination() {
    Game game(GameRules{}, 35u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 8}});
    const Piece activeBefore = game.activePiece();
    const Piece ghost = game.ghostPiece();

    BF_TEST_EQ(ghost.type, activeBefore.type);
    BF_TEST_EQ(ghost.rotation, activeBefore.rotation);
    BF_TEST_EQ(ghost.origin.x, activeBefore.origin.x);
    BF_TEST_EQ(ghost.origin.y, 20);
    BF_TEST_EQ(game.activePiece().origin.y, activeBefore.origin.y);
    BF_TEST_EQ(game.activePiece().origin.x, activeBefore.origin.x);

    GameTestAccess::setBoardCell(game, 4, 18, blockfall::cellFor(PieceType::J));
    const Piece blockedGhost = game.ghostPiece();
    BF_TEST_EQ(blockedGhost.origin.y, 16);
    BF_TEST_EQ(game.activePiece().origin.y, activeBefore.origin.y);
}

void test_line_clear_spawns_next() {
    Game game(GameRules{}, 22u);
    game.start(GameMode::Marathon);
    const PieceType expectedNext = game.queue().preview()[0];

    for (int x = 0; x < Board::width(); ++x) {
        if (x != 4 && x != 5) {
            GameTestAccess::setBoardCell(game, x, 10, 1);
        }
    }
    GameTestAccess::setBoardCell(game, 4, 11, 1);
    GameTestAccess::setBoardCell(game, 5, 11, 1);
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 9}});

    InputFrame input;
    input.hardDropPressed = true;
    game.update(kFixedStepSeconds, input);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.stats().lines, 1);
    BF_TEST_EQ(game.activePiece().type, expectedNext);
    BF_TEST_EQ(game.board().isRowFull(10), false);
    BF_TEST_EQ(game.board().isEmpty(4, 10), false);
}

void test_hidden_row_lock_tops_out() {
    Game game(GameRules{}, 23u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::GameOver);
    BF_TEST_EQ(game.board().isEmpty(4, 0), false);
}

void test_full_hidden_row_is_cleared_before_top_out() {
    Game game(GameRules{}, 37u);
    game.start(GameMode::Marathon);
    const PieceType expectedNext = game.queue().preview()[0];

    fillRowExcept(game, 1, 5);
    fillRowExcept(game, 2, 5);
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Right, Position{3, 0}});
    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.stats().lines, 2);
    BF_TEST_EQ(game.board().isEmpty(0, 1), true);
    BF_TEST_EQ(game.board().isEmpty(5, 1), true);
    BF_TEST_EQ(game.activePiece().type, expectedNext);
}

void test_hidden_occupancy_after_clear_tops_out() {
    Game game(GameRules{}, 38u);
    game.start(GameMode::Marathon);

    fillRowExcept(game, 1, 5, 9);
    fillRowExcept(game, 2, 5);
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Right, Position{3, 0}});
    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::GameOver);
    BF_TEST_EQ(game.stats().lines, 1);
    BF_TEST_EQ(game.board().isEmpty(5, 1), false);
}

}  // namespace

int run_game_lifecycle_tests() {
    counts().reset();

    test_start_spawns_first_piece_from_queue();
    test_start_resets_stats_and_board();
    test_blocked_spawn_tops_out();
    test_hard_drop_blocked_spawn_tops_out_without_consuming_queue();
    test_hold_stores_active_and_spawns_next_once();
    test_hold_swap_uses_spawn_orientation();
    test_hold_resets_after_lock();
    test_blocked_hold_is_ignored_and_tops_out();
    test_update_is_noop_when_not_playing();
    test_return_to_main_menu_resets_run_state();
    test_sprint_completes_at_40_lines_and_caps_display();
    test_sprint_overclear_awards_full_score_and_caps_lines();
    test_sprint_top_out_before_goal_is_game_over();
    test_sprint_completion_wins_over_hidden_row_top_out();
    test_elapsed_time_runs_only_while_playing();
    test_sprint_timer_stops_on_completion();
    test_ghost_matches_hard_drop_destination();
    test_line_clear_spawns_next();
    test_hidden_row_lock_tops_out();
    test_full_hidden_row_is_cleared_before_top_out();
    test_hidden_occupancy_after_clear_tops_out();

    std::cout << "game_lifecycle_tests: " << (counts().run - counts().failed) << "/" << counts().run
              << " assertions passed\n";
    return counts().failed;
}
