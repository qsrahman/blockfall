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

void test_tick_events_report_movement_actions() {
    Game moveGame(GameRules{}, 41u);
    moveGame.start(GameMode::Marathon);
    setPlaceableActivePiece(moveGame, Piece{PieceType::O, Rotation::Spawn, Position{3, 10}});

    InputFrame right;
    right.moveRightPressed = true;
    right.moveRightHeld = true;
    moveGame.update(kFixedStepSeconds, right);
    BF_TEST_EQ(moveGame.activePiece().origin.x, 4);
    BF_TEST(moveGame.lastTickEvents().moved);

    // A blocked press moves nothing and must not fire the cue.
    Game blockedGame(GameRules{}, 41u);
    blockedGame.start(GameMode::Marathon);
    setPlaceableActivePiece(blockedGame, Piece{PieceType::O, Rotation::Spawn, Position{3, 10}});
    GameTestAccess::setBoardCell(blockedGame, 5, 10, 1);
    blockedGame.update(kFixedStepSeconds, right);
    BF_TEST_EQ(blockedGame.activePiece().origin.x, 3);
    BF_TEST_EQ(blockedGame.lastTickEvents().moved, false);

    // DAS repeats keep moving the piece but stay silent.
    Game dasGame(GameRules{}, 42u);
    dasGame.start(GameMode::Marathon);
    setPlaceableActivePiece(dasGame, Piece{PieceType::O, Rotation::Spawn, Position{4, 10}});
    InputFrame holdRight;
    holdRight.moveRightHeld = true;
    for (int i = 0; i < 19; ++i) {  // 150ms DAS at 120Hz
        dasGame.update(kFixedStepSeconds, holdRight);
    }
    BF_TEST_EQ(dasGame.activePiece().origin.x, 5);
    BF_TEST_EQ(dasGame.lastTickEvents().moved, false);

    Game softDropGame(GameRules{}, 43u);
    softDropGame.start(GameMode::Marathon);
    setPlaceableActivePiece(softDropGame, Piece{PieceType::O, Rotation::Spawn, Position{3, 10}});
    InputFrame softDrop;
    softDrop.softDropHeld = true;
    const int yBefore = softDropGame.activePiece().origin.y;
    for (int i = 0; i < 4 && softDropGame.activePiece().origin.y == yBefore; ++i) {
        softDropGame.update(kFixedStepSeconds, softDrop);
    }
    BF_TEST(softDropGame.activePiece().origin.y > yBefore);
    BF_TEST(softDropGame.lastTickEvents().softDropped);

    Game hardDropGame(GameRules{}, 44u);
    hardDropGame.start(GameMode::Marathon);
    InputFrame hardDrop;
    hardDrop.hardDropPressed = true;
    hardDropGame.update(kFixedStepSeconds, hardDrop);
    BF_TEST(hardDropGame.lastTickEvents().hardDropped);
    BF_TEST(hardDropGame.lastTickEvents().locked);

    Game holdGame(GameRules{}, 45u);
    holdGame.start(GameMode::Marathon);
    InputFrame hold;
    hold.holdPressed = true;
    holdGame.update(kFixedStepSeconds, hold);
    BF_TEST(holdGame.lastTickEvents().held);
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

}  // namespace

int run_game_movement_tests() {
    counts().reset();

    test_horizontal_movement_and_collision();
    test_tick_events_report_movement_actions();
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

    std::cout << "game_movement_tests: " << (counts().run - counts().failed) << "/" << counts().run
              << " assertions passed\n";
    return counts().failed;
}
