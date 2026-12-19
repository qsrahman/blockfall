#include "game.h"
#include "test_support.h"

namespace blockfall {

class GameTestAccess {
public:
    static void setBoardCell(Game& game, int x, int y, Board::Cell value) {
        game.board_.set(x, y, value);
    }

    static void setActivePiece(Game& game, const Piece& piece) {
        game.activePiece_ = piece;
    }

    static void setLevel(Game& game, int level) {
        game.stats_.level = level;
    }

    static bool spawnActivePiece(Game& game) {
        return game.spawnActivePiece();
    }

    static void lockActivePiece(Game& game) {
        game.lockActivePiece();
    }
};

}  // namespace blockfall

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

PieceType firstQueuePiece(std::uint32_t seed) {
    PieceQueue queue(seed);
    return queue.takeNext();
}

int countOccupied(const Game& game) {
    int occupied = 0;
    for (int y = 0; y < Board::height(); ++y) {
        for (int x = 0; x < Board::width(); ++x) {
            if (!game.board().isEmpty(x, y)) {
                ++occupied;
            }
        }
    }
    return occupied;
}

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

void test_update_is_noop_when_not_playing() {
    Game game(GameRules{}, 5u);
    game.start(GameMode::Marathon);
    game.pause();
    const auto before = game.activePiece();
    InputFrame input;
    input.moveRightPressed = true;
    input.softDropHeld = true;
    input.hardDropPressed = true;
    game.update(kFixedStepSeconds, input);
    BF_TEST_EQ(game.state(), GameState::Paused);
    BF_TEST_EQ(game.activePiece().type, before.type);
    BF_TEST_EQ(game.activePiece().origin.x, before.origin.x);
    BF_TEST_EQ(game.activePiece().origin.y, before.origin.y);
    BF_TEST_EQ(game.stats().score, 0);
}

void test_horizontal_movement_and_collision() {
    Game game(GameRules{}, 11u);
    game.start(GameMode::Marathon);
    GameTestAccess::setActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 10}});

    InputFrame right;
    right.moveRightPressed = true;
    game.update(kFixedStepSeconds, right);
    BF_TEST_EQ(game.activePiece().origin.x, 4);

    // From x=4 the O piece occupies columns 5-6; column 7 blocks the next move.
    GameTestAccess::setBoardCell(game, 7, 10, 1);
    game.update(kFixedStepSeconds, right);
    BF_TEST_EQ(game.activePiece().origin.x, 4);

    GameTestAccess::setBoardCell(game, 7, 10, 0);
    InputFrame left;
    left.moveLeftPressed = true;
    game.update(kFixedStepSeconds, left);
    BF_TEST_EQ(game.activePiece().origin.x, 3);

    InputFrame held;
    held.moveLeftHeld = true;
    game.update(kFixedStepSeconds, held);
    BF_TEST_EQ(game.activePiece().origin.x, 3);
}

void test_gravity_steps_at_level_interval() {
    Game game(GameRules{}, 12u);
    game.start(GameMode::Marathon);
    GameTestAccess::setActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 0}});

    // Level 1: 48 frames at 60 Hz == 96 fixed steps at 120 Hz.
    for (int i = 0; i < 96; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().origin.y, 1);

    for (int i = 0; i < 96; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().origin.y, 2);
    BF_TEST_EQ(game.stats().score, 0);
}

void test_gravity_interval_changes_with_level() {
    Game game(GameRules{}, 13u);
    game.start(GameMode::Marathon);
    GameTestAccess::setLevel(game, 2);
    GameTestAccess::setActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 0}});

    // Level 2: 43 frames at 60 Hz == 86 fixed steps at 120 Hz.
    for (int i = 0; i < 85; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().origin.y, 0);
    game.update(kFixedStepSeconds, InputFrame{});
    BF_TEST_EQ(game.activePiece().origin.y, 1);
}

void test_soft_drop_scores_only_successful_cells() {
    Game blocked(GameRules{}, 14u);
    blocked.start(GameMode::Marathon);
    GameTestAccess::setActivePiece(
        blocked, Piece{PieceType::O, Rotation::Spawn, Position{3, 20}});
    InputFrame held;
    held.softDropHeld = true;
    for (int i = 0; i < 4; ++i) {
        blocked.update(kFixedStepSeconds, held);
    }
    BF_TEST_EQ(blocked.activePiece().origin.y, 20);
    BF_TEST_EQ(blocked.stats().score, 0);

    Game moving(GameRules{}, 15u);
    moving.start(GameMode::Marathon);
    GameTestAccess::setActivePiece(moving, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});
    moving.update(kFixedStepSeconds, held);
    moving.update(kFixedStepSeconds, held);
    BF_TEST_EQ(moving.activePiece().origin.y, 1);
    BF_TEST_EQ(moving.stats().score, 1);

    moving.update(kFixedStepSeconds, held);
    moving.update(kFixedStepSeconds, held);
    BF_TEST_EQ(moving.activePiece().origin.y, 2);
    BF_TEST_EQ(moving.stats().score, 2);
}

void test_large_frame_delta_is_capped() {
    Game game(GameRules{}, 16u);
    game.start(GameMode::Marathon);
    GameTestAccess::setActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});

    InputFrame held;
    held.softDropHeld = true;
    game.update(10.0, held);

    BF_TEST_EQ(game.stats().score, 15);
    BF_TEST_EQ(game.activePiece().origin.y, 15);
}

void test_hard_drop_locks_four_cells_and_scores() {
    Game game(GameRules{}, 21u);
    game.start(GameMode::Marathon);
    GameTestAccess::setActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});
    const PieceType expectedNext = game.queue().preview()[0];

    InputFrame input;
    input.hardDropPressed = true;
    game.update(kFixedStepSeconds, input);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.stats().score, 40);
    BF_TEST_EQ(game.stats().lines, 0);
    BF_TEST_EQ(game.activePiece().type, expectedNext);
    BF_TEST_EQ(game.activePiece().origin.y, 0);
    BF_TEST_EQ(countOccupied(game), 4);

    const Board::Cell color = cellFor(PieceType::O);
    BF_TEST_EQ(game.board().at(4, 20), color);
    BF_TEST_EQ(game.board().at(5, 20), color);
    BF_TEST_EQ(game.board().at(4, 21), color);
    BF_TEST_EQ(game.board().at(5, 21), color);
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
    GameTestAccess::setActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 9}});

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
    GameTestAccess::setActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::GameOver);
    BF_TEST_EQ(game.board().isEmpty(4, 0), false);
}

}  // namespace

int run_game_tests() {
    counts().reset();

    test_start_spawns_first_piece_from_queue();
    test_start_resets_stats_and_board();
    test_blocked_spawn_tops_out();
    test_update_is_noop_when_not_playing();
    test_horizontal_movement_and_collision();
    test_gravity_steps_at_level_interval();
    test_gravity_interval_changes_with_level();
    test_soft_drop_scores_only_successful_cells();
    test_large_frame_delta_is_capped();
    test_hard_drop_locks_four_cells_and_scores();
    test_line_clear_spawns_next();
    test_hidden_row_lock_tops_out();

    std::cout << "game_tests: " << (counts().run - counts().failed) << "/" << counts().run
              << " passed\n";
    return counts().failed;
}
