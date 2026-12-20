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

    static void setHeldType(Game& game, std::optional<PieceType> type) {
        game.heldType_ = type;
    }

    static void setLockDelayElapsed(Game& game, double seconds) {
        game.lockDelayElapsedSeconds_ = seconds;
    }

    static void setLockResetsUsed(Game& game, int used) {
        game.lockResetsUsed_ = used;
    }

    static double lockDelayElapsed(const Game& game) {
        return game.lockDelayElapsedSeconds_;
    }

    static int lockResetsUsed(const Game& game) {
        return game.lockResetsUsed_;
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

void setPlaceableActivePiece(Game& game, const Piece& piece) {
    GameTestAccess::setActivePiece(game, piece);
    BF_TEST(blockfall::canPlace(game.board(), piece));
}

void fillRowExcept(Game& game, int y, int skipA, int skipB = -1) {
    for (int x = 0; x < Board::width(); ++x) {
        if (x != skipA && x != skipB) {
            GameTestAccess::setBoardCell(game, x, y, blockfall::cellFor(PieceType::J));
        }
    }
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

void test_horizontal_movement_and_collision() {
    Game game(GameRules{}, 11u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 10}});

    InputFrame right;
    right.moveRightPressed = true;
    right.moveRightHeld = true;
    game.update(kFixedStepSeconds, right);
    BF_TEST_EQ(game.activePiece().origin.x, 4);

    // From x=4 the O piece occupies columns 5-6; column 7 blocks the next move.
    GameTestAccess::setBoardCell(game, 7, 10, 1);
    game.update(kFixedStepSeconds, right);
    BF_TEST_EQ(game.activePiece().origin.x, 4);

    GameTestAccess::setBoardCell(game, 7, 10, 0);
    InputFrame left;
    left.moveLeftPressed = true;
    left.moveLeftHeld = true;
    game.update(kFixedStepSeconds, left);
    BF_TEST_EQ(game.activePiece().origin.x, 3);

    // Held-only (no press edge) must not move until DAS elapses.
    Game heldGame(GameRules{}, 111u);
    heldGame.start(GameMode::Marathon);
    setPlaceableActivePiece(heldGame, Piece{PieceType::O, Rotation::Spawn, Position{4, 10}});
    InputFrame holdLeft;
    holdLeft.moveLeftHeld = true;
    for (int i = 0; i < 18; ++i) {  // 150ms DAS at 120Hz
        heldGame.update(kFixedStepSeconds, holdLeft);
    }
    BF_TEST_EQ(heldGame.activePiece().origin.x, 4);
    heldGame.update(kFixedStepSeconds, holdLeft);  // crosses DAS
    BF_TEST_EQ(heldGame.activePiece().origin.x, 3);
    for (int i = 0; i < 4; ++i) {  // 33ms > 30ms ARR
        heldGame.update(kFixedStepSeconds, holdLeft);
    }
    BF_TEST_EQ(heldGame.activePiece().origin.x, 2);
}

void test_rotation_cw_and_ccw() {
    Game game(GameRules{}, 24u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Spawn, Position{3, 10}});

    InputFrame cw;
    cw.rotateCwPressed = true;
    game.update(kFixedStepSeconds, cw);
    BF_TEST_EQ(game.activePiece().rotation, Rotation::Right);
    BF_TEST_EQ(game.activePiece().origin.x, 3);
    BF_TEST_EQ(game.activePiece().origin.y, 10);

    InputFrame ccw;
    ccw.rotateCcwPressed = true;
    game.update(kFixedStepSeconds, ccw);
    BF_TEST_EQ(game.activePiece().rotation, Rotation::Spawn);
    BF_TEST_EQ(game.activePiece().origin.x, 3);
    BF_TEST_EQ(game.activePiece().origin.y, 10);
}

void test_o_rotation_keeps_visible_geometry() {
    Game game(GameRules{}, 25u);
    game.start(GameMode::Marathon);
    const Piece o{PieceType::O, Rotation::Spawn, Position{3, 10}};
    const auto before = blockfall::boardCells(o);
    setPlaceableActivePiece(game, o);

    InputFrame cw;
    cw.rotateCwPressed = true;
    game.update(kFixedStepSeconds, cw);

    BF_TEST_EQ(game.activePiece().rotation, Rotation::Right);
    BF_TEST_EQ(game.activePiece().origin.x, o.origin.x);
    BF_TEST_EQ(game.activePiece().origin.y, o.origin.y);
    const auto after = blockfall::boardCells(game.activePiece());
    for (std::size_t i = 0; i < before.size(); ++i) {
        BF_TEST_EQ(after[i].x, before[i].x);
        BF_TEST_EQ(after[i].y, before[i].y);
    }
}

void test_rotation_wall_kick() {
    Game game(GameRules{}, 26u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Right, Position{-1, 10}});

    InputFrame ccw;
    ccw.rotateCcwPressed = true;
    game.update(kFixedStepSeconds, ccw);

    BF_TEST_EQ(game.activePiece().rotation, Rotation::Spawn);
    BF_TEST_EQ(game.activePiece().origin.x, 0);
    BF_TEST_EQ(game.activePiece().origin.y, 10);
}

void test_rotation_floor_kick() {
    Game game(GameRules{}, 27u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});

    InputFrame cw;
    cw.rotateCwPressed = true;
    game.update(kFixedStepSeconds, cw);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.activePiece().rotation, Rotation::Right);
    BF_TEST_EQ(game.activePiece().origin.x, 4);
    BF_TEST_EQ(game.activePiece().origin.y, 18);
}

void test_blocked_rotation_is_rejected() {
    Game game(GameRules{}, 28u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});
    GameTestAccess::setBoardCell(game, 6, 20, 1);

    InputFrame cw;
    cw.rotateCwPressed = true;
    game.update(kFixedStepSeconds, cw);

    BF_TEST_EQ(game.activePiece().rotation, Rotation::Spawn);
    BF_TEST_EQ(game.activePiece().origin.x, 3);
    BF_TEST_EQ(game.activePiece().origin.y, 20);
}

void test_gravity_steps_at_level_interval() {
    Game game(GameRules{}, 12u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 0}});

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
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 0}});

    // Level 2: 43 frames at 60 Hz == 86 fixed steps at 120 Hz.
    for (int i = 0; i < 85; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().origin.y, 0);
    game.update(kFixedStepSeconds, InputFrame{});
    BF_TEST_EQ(game.activePiece().origin.y, 1);
}

void test_gravity_lands_then_locks_after_delay() {
    Game game(GameRules{}, 29u);
    game.start(GameMode::Marathon);
    const PieceType expectedNext = game.queue().preview()[0];
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 19}});

    for (int i = 0; i < 96; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.activePiece().type, PieceType::O);
    BF_TEST_EQ(game.activePiece().origin.y, 20);
    BF_TEST_EQ(game.board().isEmpty(4, 20), true);

    // 500 ms lock delay at 120 Hz = 60 fixed steps total while grounded.
    // The landing tick also advances lock delay, so 59 more updates reach 0.5s.
    for (int i = 0; i < 58; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().type, PieceType::O);
    BF_TEST_EQ(game.board().isEmpty(4, 20), true);

    game.update(kFixedStepSeconds, InputFrame{});
    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.activePiece().type, expectedNext);
    BF_TEST_EQ(game.board().isEmpty(4, 20), false);
    BF_TEST_EQ(game.stats().score, 0);

    // New piece is airborne and should continue falling under gravity.
    for (int i = 0; i < 96; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().origin.y, 1);
}

void test_soft_drop_replaces_gravity_at_fast_level() {
    Game game(GameRules{}, 30u);
    game.start(GameMode::Marathon);
    GameTestAccess::setLevel(game, 15);
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});

    InputFrame held;
    held.softDropHeld = true;

    for (int i = 0; i < 2; ++i) {
        game.update(kFixedStepSeconds, held);
    }
    BF_TEST_EQ(game.activePiece().origin.y, 1);
    BF_TEST_EQ(game.stats().score, 1);

    for (int i = 0; i < 2; ++i) {
        game.update(kFixedStepSeconds, held);
    }
    BF_TEST_EQ(game.activePiece().origin.y, 2);
    BF_TEST_EQ(game.stats().score, 2);
}

void test_soft_drop_scores_only_successful_cells() {
    Game blocked(GameRules{}, 14u);
    blocked.start(GameMode::Marathon);
    const PieceType blockedNext = blocked.queue().preview()[0];
    setPlaceableActivePiece(
        blocked, Piece{PieceType::O, Rotation::Spawn, Position{3, 20}});
    InputFrame held;
    held.softDropHeld = true;
    for (int i = 0; i < 2; ++i) {
        blocked.update(kFixedStepSeconds, held);
    }
    BF_TEST_EQ(blocked.state(), GameState::Playing);
    BF_TEST_EQ(blocked.activePiece().type, PieceType::O);
    BF_TEST_EQ(blocked.activePiece().origin.y, 20);
    BF_TEST_EQ(blocked.stats().score, 0);

    // Grounded soft drop does not award points, but the lock delay still applies.
    for (int i = 0; i < 58; ++i) {
        blocked.update(kFixedStepSeconds, held);
    }
    BF_TEST_EQ(blocked.activePiece().type, PieceType::O);
    BF_TEST_EQ(blocked.stats().score, 0);

    blocked.update(kFixedStepSeconds, held);
    BF_TEST_EQ(blocked.state(), GameState::Playing);
    BF_TEST_EQ(blocked.activePiece().type, blockedNext);
    BF_TEST_EQ(blocked.board().isEmpty(4, 20), false);
    BF_TEST_EQ(blocked.stats().score, 0);

    Game moving(GameRules{}, 15u);
    moving.start(GameMode::Marathon);
    setPlaceableActivePiece(moving, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});
    moving.update(kFixedStepSeconds, held);
    moving.update(kFixedStepSeconds, held);
    BF_TEST_EQ(moving.activePiece().origin.y, 1);
    BF_TEST_EQ(moving.stats().score, 1);

    moving.update(kFixedStepSeconds, held);
    moving.update(kFixedStepSeconds, held);
    BF_TEST_EQ(moving.activePiece().origin.y, 2);
    BF_TEST_EQ(moving.stats().score, 2);
}

void test_lock_delay_resets_on_grounded_horizontal_move() {
    Game game(GameRules{}, 40u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 20}});

    for (int i = 0; i < 50; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().type, PieceType::O);
    BF_TEST_EQ(game.activePiece().origin.x, 3);

    InputFrame moveRight;
    moveRight.moveRightPressed = true;
    moveRight.moveRightHeld = true;
    game.update(kFixedStepSeconds, moveRight);
    BF_TEST_EQ(game.activePiece().origin.x, 4);
    BF_TEST_EQ(game.activePiece().type, PieceType::O);

    // 59 more grounded ticks from the reset point: still within 500ms lock delay.
    for (int i = 0; i < 58; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().type, PieceType::O);

    game.update(kFixedStepSeconds, InputFrame{});
    BF_TEST_EQ(game.board().isEmpty(5, 20), false);  // locked at moved position
    BF_TEST_EQ(game.stats().score, 0);
}

void test_lock_delay_resets_on_grounded_rotation() {
    Game game(GameRules{}, 41u);
    game.start(GameMode::Marathon);
    // T on floor: grounded, rotation changes orientation in place.
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Spawn, Position{3, 20}});

    for (int i = 0; i < 50; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().type, PieceType::T);

    InputFrame rotate;
    rotate.rotateCwPressed = true;
    game.update(kFixedStepSeconds, rotate);
    BF_TEST_EQ(game.activePiece().rotation, Rotation::Right);
    BF_TEST_EQ(game.activePiece().type, PieceType::T);

    for (int i = 0; i < 58; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().type, PieceType::T);

    game.update(kFixedStepSeconds, InputFrame{});
    BF_TEST(game.activePiece().type != PieceType::T);  // locked and spawned next
}

void test_lock_reset_cap_prevents_further_resets() {
    Game game(GameRules{}, 42u);
    game.start(GameMode::Marathon);
    // O piece can slide left/right on the floor to consume resets.
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{4, 20}});

    for (int i = 0; i < 10; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }

    InputFrame left;
    left.moveLeftPressed = true;
    left.moveLeftHeld = true;
    InputFrame right;
    right.moveRightPressed = true;
    right.moveRightHeld = true;

    for (int i = 0; i < 15; ++i) {
        game.update(kFixedStepSeconds, (i % 2 == 0) ? left : right);
        BF_TEST_EQ(game.activePiece().type, PieceType::O);
    }
    BF_TEST_EQ(GameTestAccess::lockResetsUsed(game), 15);

    // 16th move succeeds but should not reset lock delay.
    game.update(kFixedStepSeconds, right);
    BF_TEST_EQ(game.activePiece().type, PieceType::O);
    BF_TEST_EQ(GameTestAccess::lockResetsUsed(game), 15);

    // Let the original delay expire (it was not reset by the capped move).
    for (int i = 0; i < 120; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
        if (game.activePiece().type != PieceType::O) {
            break;
        }
    }
    BF_TEST(game.activePiece().type != PieceType::O);
}

void test_failed_grounded_move_does_not_reset_lock_delay() {
    Game game(GameRules{}, 43u);
    game.start(GameMode::Marathon);
    // O origin x=-1 places cells at x=0,1 (left wall).
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{-1, 20}});

    for (int i = 0; i < 50; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().type, PieceType::O);

    InputFrame left;
    left.moveLeftPressed = true;
    left.moveLeftHeld = true;
    game.update(kFixedStepSeconds, left);  // blocked by left wall
    BF_TEST_EQ(game.activePiece().origin.x, -1);

    // No reset: remaining 10 ticks from the original 60 should lock.
    for (int i = 0; i < 8; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST_EQ(game.activePiece().type, PieceType::O);
    game.update(kFixedStepSeconds, InputFrame{});
    BF_TEST_EQ(game.board().isEmpty(0, 20), false);  // locked at left wall
    BF_TEST_EQ(game.board().isEmpty(1, 20), false);
}

void test_lock_delay_stops_off_ground_and_resumes() {
    Game game(GameRules{}, 44u);
    game.start(GameMode::Marathon);
    // O at x=3,y=19 occupies (4,19),(5,19),(4,20),(5,20).
    // Support exists under (4,20) only; moving right overhangs the gap at x=5/6.
    for (int x = 0; x < Board::width(); ++x) {
        if (x != 5 && x != 6) {
            GameTestAccess::setBoardCell(game, x, 21, blockfall::cellFor(PieceType::I));
        }
    }
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 19}});

    for (int i = 0; i < 30; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
    }
    BF_TEST(GameTestAccess::lockDelayElapsed(game) > 0.0);

    InputFrame moveRight;
    moveRight.moveRightPressed = true;
    moveRight.moveRightHeld = true;
    game.update(kFixedStepSeconds, moveRight);
    BF_TEST_EQ(game.activePiece().origin.x, 4);
    BF_TEST_EQ(game.activePiece().origin.y, 19);
    BF_TEST_EQ(game.activePiece().type, PieceType::O);
    BF_TEST_EQ(GameTestAccess::lockResetsUsed(game), 1);
    BF_TEST_EQ(GameTestAccess::lockDelayElapsed(game), 0.0);

    // Off-ground: gravity lowers it, but lock delay must not accumulate.
    for (int i = 0; i < 96; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
        BF_TEST_EQ(game.activePiece().type, PieceType::O);
    }
    BF_TEST_EQ(game.activePiece().origin.y, 20);  // fell one row, now grounded on floor
    BF_TEST(GameTestAccess::lockDelayElapsed(game) < 0.5);

    // Remaining lock delay should lock it (not a fresh full 500ms from landing).
    for (int i = 0; i < 120; ++i) {
        game.update(kFixedStepSeconds, InputFrame{});
        if (game.activePiece().type != PieceType::O) {
            break;
        }
    }
    BF_TEST(game.activePiece().type != PieceType::O);
}

void test_das_arr_horizontal_repeat() {
    Game game(GameRules{}, 45u);
    game.start(GameMode::Marathon);
    // I spawn at y=0, x=3: occupies x=3..6. Room to move right.
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 0}});

    InputFrame pressRight;
    pressRight.moveRightHeld = true;
    pressRight.moveRightPressed = true;
    game.update(kFixedStepSeconds, pressRight);
    BF_TEST_EQ(game.activePiece().origin.x, 4);  // immediate move

    InputFrame holdRight;
    holdRight.moveRightHeld = true;
    for (int i = 0; i < 17; ++i) {  // 141.7ms < 150ms DAS
        game.update(kFixedStepSeconds, holdRight);
    }
    BF_TEST_EQ(game.activePiece().origin.x, 4);

    game.update(kFixedStepSeconds, holdRight);  // 18th tick reaches DAS (150ms)
    BF_TEST_EQ(game.activePiece().origin.x, 5);

    for (int i = 0; i < 3; ++i) {  // 25ms < 30ms ARR
        game.update(kFixedStepSeconds, holdRight);
    }
    BF_TEST_EQ(game.activePiece().origin.x, 5);

    game.update(kFixedStepSeconds, holdRight);  // ARR tick
    BF_TEST_EQ(game.activePiece().origin.x, 6);
}

void test_horizontal_neutralization_blocks_repeat() {
    Game game(GameRules{}, 46u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 0}});

    InputFrame both;
    both.moveLeftHeld = true;
    both.moveRightHeld = true;
    both.moveLeftPressed = true;
    both.moveRightPressed = true;
    for (int i = 0; i < 30; ++i) {
        game.update(kFixedStepSeconds, both);
    }
    BF_TEST_EQ(game.activePiece().origin.x, 3);
    BF_TEST_EQ(game.activePiece().origin.y, 0);
}

void test_large_frame_delta_is_capped() {
    Game game(GameRules{}, 16u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});

    InputFrame held;
    held.softDropHeld = true;
    game.update(10.0, held);

    BF_TEST_EQ(game.stats().score, 15);
    BF_TEST_EQ(game.activePiece().origin.y, 15);
}

void test_hard_drop_locks_four_cells_and_scores() {
    Game game(GameRules{}, 21u);
    game.start(GameMode::Marathon);
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});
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

int run_game_tests() {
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
    test_horizontal_movement_and_collision();
    test_rotation_cw_and_ccw();
    test_o_rotation_keeps_visible_geometry();
    test_rotation_wall_kick();
    test_rotation_floor_kick();
    test_blocked_rotation_is_rejected();
    test_gravity_steps_at_level_interval();
    test_gravity_interval_changes_with_level();
    test_gravity_lands_then_locks_after_delay();
    test_soft_drop_replaces_gravity_at_fast_level();
    test_soft_drop_scores_only_successful_cells();
    test_lock_delay_resets_on_grounded_horizontal_move();
    test_lock_delay_resets_on_grounded_rotation();
    test_lock_reset_cap_prevents_further_resets();
    test_failed_grounded_move_does_not_reset_lock_delay();
    test_lock_delay_stops_off_ground_and_resumes();
    test_das_arr_horizontal_repeat();
    test_horizontal_neutralization_blocks_repeat();
    test_large_frame_delta_is_capped();
    test_hard_drop_locks_four_cells_and_scores();
    test_ghost_matches_hard_drop_destination();
    test_line_clear_spawns_next();
    test_hidden_row_lock_tops_out();
    test_full_hidden_row_is_cleared_before_top_out();
    test_hidden_occupancy_after_clear_tops_out();

    std::cout << "game_tests: " << (counts().run - counts().failed) << "/" << counts().run
              << " assertions passed\n";
    return counts().failed;
}
