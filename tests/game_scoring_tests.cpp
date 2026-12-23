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

void test_line_clear_scoring_and_level_progression() {
    struct Case {
        int lines;
        int expectedScore;
    };
    const Case cases[] = {
        {1, 100},
        {2, 300},
        {3, 500},
        {4, 800},
    };

    for (const Case& c : cases) {
        Game game(GameRules{}, 900u + static_cast<std::uint32_t>(c.lines));
        game.start(GameMode::Marathon);

        // Vertical I at origin (3,18): covers one column across 4 rows (18..21) in SRS.
        const Piece piece{PieceType::I, Rotation::Right, Position{3, 18}};
        const auto cells = blockfall::boardCells(piece);
        BF_TEST_EQ(static_cast<int>(cells.size()), 4);

        // Make the bottom N target rows full except the I's column; leave others empty.
        for (const auto& cell : cells) {
            const int rowFromBottom = 21 - cell.y;
            const bool shouldClear = rowFromBottom < c.lines;
            for (int x = 0; x < Board::width(); ++x) {
                const bool occupied = shouldClear && x != cell.x;
                GameTestAccess::setBoardCell(game, x, cell.y,
                                             occupied ? blockfall::cellFor(PieceType::J) : Board::kEmpty);
            }
        }

        setPlaceableActivePiece(game, piece);
        GameTestAccess::setLines(game, 0);
        GameTestAccess::setScore(game, 0);
        GameTestAccess::setLevel(game, 1);

        GameTestAccess::lockActivePiece(game);

        BF_TEST_EQ(game.state(), GameState::Playing);
        BF_TEST_EQ(game.stats().lines, c.lines);
        BF_TEST_EQ(game.stats().score, c.expectedScore);
        BF_TEST_EQ(game.stats().level, 1);
    }
}

void test_line_clear_uses_level_before_clear_and_updates_after() {
    Game game(GameRules{}, 901u);
    game.start(GameMode::Marathon);
    // Two full rows: will clear on O lock, taking total lines from 9 to 11.
    for (int y = 20; y <= 21; ++y) {
        for (int x = 0; x < Board::width(); ++x) {
            GameTestAccess::setBoardCell(game, x, y, blockfall::cellFor(PieceType::I));
        }
    }
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{4, 0}});
    GameTestAccess::setLines(game, 9);
    GameTestAccess::setScore(game, 50);
    GameTestAccess::setLevel(game, 1);

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.stats().lines, 11);
    // Score uses pre-clear level (1): 300 * 1 + existing 50.
    BF_TEST_EQ(game.stats().score, 350);
    BF_TEST_EQ(game.stats().level, 2);
}

void test_tspin_mini_no_line_scores_100_times_level() {
    Game game(GameRules{}, 910u);
    game.start(GameMode::Marathon);
    // T pointing up with A/C/D occupied; B (top-right/front) empty => mini.
    // Pivot at (1,20) => origin (0,19).
    GameTestAccess::setBoardCell(game, 0, 19, blockfall::cellFor(PieceType::I)); // A
    GameTestAccess::setBoardCell(game, 0, 21, blockfall::cellFor(PieceType::I)); // C
    GameTestAccess::setBoardCell(game, 2, 21, blockfall::cellFor(PieceType::I)); // D
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Spawn, Position{0, 19}});
    GameTestAccess::setLastActionWasRotation(game, true);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 2);

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.stats().score, 200);  // 100 * level 2
    BF_TEST_EQ(game.stats().lines, 0);
}

void test_tspin_full_no_line_scores_400_times_level() {
    Game game(GameRules{}, 911u);
    game.start(GameMode::Marathon);
    // T pointing up with both front corners (A,B) occupied plus C => full.
    GameTestAccess::setBoardCell(game, 0, 19, blockfall::cellFor(PieceType::I)); // A
    GameTestAccess::setBoardCell(game, 2, 19, blockfall::cellFor(PieceType::I)); // B
    GameTestAccess::setBoardCell(game, 0, 21, blockfall::cellFor(PieceType::I)); // C
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Spawn, Position{0, 19}});
    GameTestAccess::setLastActionWasRotation(game, true);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 2);

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.stats().score, 800);  // 400 * level 2
    BF_TEST_EQ(game.stats().lines, 0);
}

void test_tspin_mini_single_scores_200_times_level() {
    Game game(GameRules{}, 912u);
    game.start(GameMode::Marathon);
    // Make row 20 a single clear once T locks at origin (0,19): T fills (0,20),(1,20),(2,20).
    for (int x = 3; x < Board::width(); ++x) {
        GameTestAccess::setBoardCell(game, x, 20, blockfall::cellFor(PieceType::I));
    }
    // Mini T-spin corners: A,C,D occupied; B empty.
    GameTestAccess::setBoardCell(game, 0, 19, blockfall::cellFor(PieceType::I)); // A
    GameTestAccess::setBoardCell(game, 0, 21, blockfall::cellFor(PieceType::I)); // C
    GameTestAccess::setBoardCell(game, 2, 21, blockfall::cellFor(PieceType::I)); // D
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Spawn, Position{0, 19}});
    GameTestAccess::setLastActionWasRotation(game, true);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 2);

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.stats().lines, 1);
    BF_TEST_EQ(game.stats().score, 400);  // 200 * level 2
}

void test_tspin_full_double_scores_1200_times_level() {
    Game game(GameRules{}, 913u);
    game.start(GameMode::Marathon);
    // T spawn at origin (0,19) occupies (1,19),(0,20),(1,20),(2,20) => clears rows 19 and 20.
    for (int x = 0; x < Board::width(); ++x) {
        if (x != 1) {
            GameTestAccess::setBoardCell(game, x, 19, blockfall::cellFor(PieceType::I));
        }
        if (x > 2) {
            GameTestAccess::setBoardCell(game, x, 20, blockfall::cellFor(PieceType::I));
        }
    }
    // Full corners: A,B,C occupied (front corners A,B present).
    GameTestAccess::setBoardCell(game, 0, 19, blockfall::cellFor(PieceType::I)); // A
    GameTestAccess::setBoardCell(game, 2, 19, blockfall::cellFor(PieceType::I)); // B
    GameTestAccess::setBoardCell(game, 0, 21, blockfall::cellFor(PieceType::I)); // C
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Spawn, Position{0, 19}});
    GameTestAccess::setLastActionWasRotation(game, true);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 2);

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.stats().lines, 2);
    BF_TEST_EQ(game.stats().score, 2400);  // 1200 * level 2
}

void test_tspin_full_triple_scores_1600_times_level() {
    Game game(GameRules{}, 914u);
    game.start(GameMode::Marathon);
    // Use a vertical T (rotation Right) at origin (0,18): cells (1,18),(1,19),(2,19),(1,20).
    for (int x = 0; x < Board::width(); ++x) {
        if (x != 1) {
            GameTestAccess::setBoardCell(game, x, 18, blockfall::cellFor(PieceType::I));
        }
        if (x != 1 && x != 2) {
            GameTestAccess::setBoardCell(game, x, 19, blockfall::cellFor(PieceType::I));
        }
        if (x != 1) {
            GameTestAccess::setBoardCell(game, x, 20, blockfall::cellFor(PieceType::I));
        }
    }
    // Pivot for origin (0,18) is (1,19). Corners: A(0,18) B(2,18) C(0,20) D(2,20).
    // Full for rotation Right: front corners are B and D.
    GameTestAccess::setBoardCell(game, 0, 18, blockfall::cellFor(PieceType::I)); // A
    GameTestAccess::setBoardCell(game, 2, 18, blockfall::cellFor(PieceType::I)); // B
    GameTestAccess::setBoardCell(game, 2, 20, blockfall::cellFor(PieceType::I)); // D
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Right, Position{0, 18}});
    GameTestAccess::setLastActionWasRotation(game, true);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 1);

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.stats().lines, 3);
    BF_TEST_EQ(game.stats().score, 1600);  // 1600 * level 1
}

void test_non_rotation_t_drop_is_not_tspin() {
    Game game(GameRules{}, 915u);
    game.start(GameMode::Marathon);
    // Same geometry as full no-line T-spin, but last action was not a rotation.
    GameTestAccess::setBoardCell(game, 0, 19, blockfall::cellFor(PieceType::I)); // A
    GameTestAccess::setBoardCell(game, 2, 19, blockfall::cellFor(PieceType::I)); // B
    GameTestAccess::setBoardCell(game, 0, 21, blockfall::cellFor(PieceType::I)); // C
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Spawn, Position{0, 19}});
    GameTestAccess::setLastActionWasRotation(game, false);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 2);

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.stats().score, 0);
    BF_TEST_EQ(game.stats().lines, 0);
}

void test_fifth_kick_promotion_to_full_tspin() {
    Game game(GameRules{}, 916u);
    game.start(GameMode::Marathon);
    // Mini corner geometry (B front empty), but 5th kick promotes to full.
    GameTestAccess::setBoardCell(game, 0, 19, blockfall::cellFor(PieceType::I)); // A
    GameTestAccess::setBoardCell(game, 0, 21, blockfall::cellFor(PieceType::I)); // C
    GameTestAccess::setBoardCell(game, 2, 21, blockfall::cellFor(PieceType::I)); // D
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Spawn, Position{0, 19}});
    GameTestAccess::setLastActionWasRotation(game, true);
    GameTestAccess::setLastRotationUsedFifthKick(game, true);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 1);

    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.stats().score, 400);  // promoted full T-spin, no lines
}

void test_combo_awards_bonus_after_first_clear() {
    Game game(GameRules{}, 917u);
    game.start(GameMode::Marathon);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLines(game, 10);  // level 2
    GameTestAccess::setLevel(game, 2);

    auto fillSingleRow = [&]() {
        for (int x = 0; x < Board::width(); ++x) {
            const bool pieceCell = (x >= 3 && x <= 6);
            GameTestAccess::setBoardCell(game, x, 21,
                                         pieceCell ? Board::kEmpty : blockfall::cellFor(PieceType::J));
        }
    };

    // First clear in chain: single = 100*2, combo index becomes 0 => no combo bonus.
    fillSingleRow();
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 200);

    // Second consecutive clear: single = 200 + combo 50*1*2 = 300 total delta.
    fillSingleRow();
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 500);

    // Third consecutive clear: single = 200 + combo 50*2*2 = 400 delta.
    fillSingleRow();
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 900);
}

void test_zero_line_lock_resets_combo() {
    Game game(GameRules{}, 918u);
    game.start(GameMode::Marathon);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 1);

    auto fillSingleRow = [&]() {
        for (int x = 0; x < Board::width(); ++x) {
            if (x < 3 || x > 6) {
                GameTestAccess::setBoardCell(game, x, 21, blockfall::cellFor(PieceType::J));
            } else {
                GameTestAccess::setBoardCell(game, x, 21, Board::kEmpty);
            }
        }
    };

    // First clear.
    fillSingleRow();
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 100);

    // Zero-line lock resets combo.
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{0, 19}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 100);

    // Next clear is first in chain again (no combo bonus).
    fillSingleRow();
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 200);
}

void test_line_clear_events_expose_kind_combo_and_tspin() {
    Game game(GameRules{}, 930u);
    game.start(GameMode::Marathon);

    // Single clear.
    for (int x = 0; x < Board::width(); ++x) {
        const bool pieceCell = (x >= 3 && x <= 6);
        GameTestAccess::setBoardCell(game, x, 21,
                                     pieceCell ? Board::kEmpty : blockfall::cellFor(PieceType::J));
    }
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 1);
    GameTestAccess::lockActivePiece(game);

    const auto& ev = game.lastTickEvents();
    BF_TEST_EQ(ev.locked, true);
    BF_TEST_EQ(ev.linesCleared, 1);
    BF_TEST_EQ(ev.lineClearKind, blockfall::LineClearKind::Single);
    BF_TEST_EQ(ev.tSpin, false);
    BF_TEST_EQ(ev.tSpinMini, false);
    BF_TEST_EQ(ev.tetrisCleared, false);
    BF_TEST_EQ(ev.combo, 0);
    BF_TEST_EQ(ev.backToBack, false);
    BF_TEST_EQ(game.stats().combo, 0);

    // Zero-line lock resets combo and exposes it.
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{4, 0}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.lastTickEvents().linesCleared, 0);
    BF_TEST_EQ(game.lastTickEvents().lineClearKind, blockfall::LineClearKind::None);
    BF_TEST_EQ(game.lastTickEvents().combo, -1);
    BF_TEST_EQ(game.stats().combo, -1);
}

void test_first_difficult_clear_starts_b2b_without_bonus() {
    Game game(GameRules{}, 931u);
    game.start(GameMode::Marathon);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 1);

    auto fillTetris = [&]() {
        for (int y = 18; y <= 21; ++y) {
            for (int x = 0; x < Board::width(); ++x) {
                const bool gap = (x == 0);  // vertical I will fill x=0
                GameTestAccess::setBoardCell(game, x, y,
                                             gap ? Board::kEmpty : blockfall::cellFor(PieceType::J));
            }
        }
    };

    fillTetris();
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Right, Position{-2, 18}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 800);  // no B2B bonus on first difficult clear
    BF_TEST_EQ(game.lastTickEvents().tetrisCleared, true);
    BF_TEST_EQ(game.lastTickEvents().backToBack, false);
    BF_TEST_EQ(game.stats().backToBack, true);  // chain started

    fillTetris();
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Right, Position{-2, 18}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 2050);  // +1200 (B2B applied) +50 combo
    BF_TEST_EQ(game.lastTickEvents().combo, 1);
    BF_TEST_EQ(game.lastTickEvents().backToBack, true);
    BF_TEST_EQ(game.stats().backToBack, true);
}

void test_back_to_back_tetris_applies_multiplier() {
    Game game(GameRules{}, 919u);
    game.start(GameMode::Marathon);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 2);
    GameTestAccess::setBackToBackActive(game, true);  // previous difficult clear

    // Tetris (4 lines) = 800 * 1.5 = 1200; * level 2 = 2400. Plus combo bonus (index 0) none.
    for (int row = 18; row <= 21; ++row) {
        for (int x = 0; x < Board::width(); ++x) {
            if (x != 5) GameTestAccess::setBoardCell(game, x, row, blockfall::cellFor(PieceType::J));
        }
    }
    // Vertical I (Right) local x=2 => board x = origin.x+2 = 5.
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Right, Position{3, 18}});
    GameTestAccess::lockActivePiece(game);

    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.stats().lines, 4);
    BF_TEST_EQ(game.stats().score, 2400);
}

void test_back_to_back_broken_by_normal_clear_but_not_zero_line() {
    Game game(GameRules{}, 920u);
    game.start(GameMode::Marathon);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 1);
    GameTestAccess::setBackToBackActive(game, true);

    auto fillSingleRow = [&]() {
        for (int x = 0; x < Board::width(); ++x) {
            if (x < 3 || x > 6) {
                GameTestAccess::setBoardCell(game, x, 21, blockfall::cellFor(PieceType::J));
            } else {
                GameTestAccess::setBoardCell(game, x, 21, Board::kEmpty);
            }
        }
    };
    auto fillTetris = [&]() {
        for (int row = 18; row <= 21; ++row) {
            for (int x = 0; x < Board::width(); ++x) {
                GameTestAccess::setBoardCell(game, x, row,
                                             (x != 5) ? blockfall::cellFor(PieceType::J) : Board::kEmpty);
            }
        }
    };

    // Zero-line lock does not break B2B.
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{0, 19}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 0);

    // Difficult clear should still get B2B multiplier.
    fillTetris();
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Right, Position{3, 18}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 1200); // 800 * 1.5

    // Normal single breaks B2B.
    fillSingleRow();
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Spawn, Position{3, 20}});
    GameTestAccess::lockActivePiece(game);
    const int afterNormal = game.stats().score;
    BF_TEST_EQ(afterNormal, 1200 + 100 + 50); // single 100 + combo bonus (index 1) 50

    // Next Tetris should NOT get B2B (chain broken).
    fillTetris();
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Right, Position{3, 18}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, afterNormal + 800 + 100); // no 1.5x, combo index 2 => +100
}

void test_mini_tspin_does_not_start_or_preserve_b2b() {
    Game game(GameRules{}, 921u);
    game.start(GameMode::Marathon);
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLevel(game, 1);
    GameTestAccess::setBackToBackActive(game, true);

    // Mini T-spin single: should break B2B and should not get multiplier.
    for (int x = 3; x < Board::width(); ++x) {
        GameTestAccess::setBoardCell(game, x, 20, blockfall::cellFor(PieceType::I));
    }
    GameTestAccess::setBoardCell(game, 0, 19, blockfall::cellFor(PieceType::I)); // A
    GameTestAccess::setBoardCell(game, 0, 21, blockfall::cellFor(PieceType::I)); // C
    GameTestAccess::setBoardCell(game, 2, 21, blockfall::cellFor(PieceType::I)); // D
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Spawn, Position{0, 19}});
    GameTestAccess::setLastActionWasRotation(game, true);
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 200); // mini single 200, no B2B, no combo bonus

    // Next Tetris should not get B2B because mini broke/preserved nothing.
    for (int row = 18; row <= 21; ++row) {
        for (int x = 0; x < Board::width(); ++x) {
            GameTestAccess::setBoardCell(game, x, row,
                                         (x != 5) ? blockfall::cellFor(PieceType::J) : Board::kEmpty);
        }
    }
    setPlaceableActivePiece(game, Piece{PieceType::I, Rotation::Right, Position{3, 18}});
    GameTestAccess::lockActivePiece(game);
    BF_TEST_EQ(game.stats().score, 200 + 800 + 50); // tetris base 800 + combo index 1 bonus 50
}

void test_hard_drop_after_rotation_preserves_tspin() {
    Game game(GameRules{}, 922u);
    game.start(GameMode::Marathon);
    // Full T-spin no-line cavity at landing y=19.
    // T spawn origin (0,19) occupies (1,19),(0,20),(1,20),(2,20); pivot (1,20).
    // Corners A(0,19),B(2,19),C(0,21) occupied => full T-spin; D(2,21) empty.
    GameTestAccess::setBoardCell(game, 0, 19, blockfall::cellFor(PieceType::I)); // A
    GameTestAccess::setBoardCell(game, 2, 19, blockfall::cellFor(PieceType::I)); // B
    GameTestAccess::setBoardCell(game, 0, 21, blockfall::cellFor(PieceType::I)); // C
    setPlaceableActivePiece(game, Piece{PieceType::T, Rotation::Spawn, Position{0, 19}});

    InputFrame rotate;
    rotate.rotateCwPressed = true;
    game.update(kFixedStepSeconds, rotate);
    BF_TEST_EQ(game.activePiece().rotation, Rotation::Right);

    InputFrame rotateBack;
    rotateBack.rotateCcwPressed = true;
    game.update(kFixedStepSeconds, rotateBack);
    BF_TEST_EQ(game.activePiece().rotation, Rotation::Spawn);
    BF_TEST_EQ(game.activePiece().origin.x, 0);
    BF_TEST_EQ(game.activePiece().origin.y, 19);

    InputFrame drop;
    drop.hardDropPressed = true;
    game.update(kFixedStepSeconds, drop);

    // Hard drop distance 0 (already grounded) but preserves rotation marker => full T-spin.
    BF_TEST_EQ(game.stats().lines, 0);
    BF_TEST_EQ(game.stats().score, 400);
}

void test_hard_drop_and_line_clear_scores_compose() {
    Game game(GameRules{}, 902u);
    game.start(GameMode::Marathon);
    // Leave only the O landing columns empty in the bottom row so hard drop completes a single.
    for (int x = 0; x < Board::width(); ++x) {
        if (x != 4 && x != 5) {
            GameTestAccess::setBoardCell(game, x, 21, blockfall::cellFor(PieceType::I));
        }
    }
    setPlaceableActivePiece(game, Piece{PieceType::O, Rotation::Spawn, Position{3, 0}});
    GameTestAccess::setScore(game, 0);
    GameTestAccess::setLines(game, 0);
    GameTestAccess::setLevel(game, 1);

    InputFrame input;
    input.hardDropPressed = true;
    game.update(kFixedStepSeconds, input);

    // Hard drop: 20 cells * 2 = 40. Single clear at level 1: 100.
    BF_TEST_EQ(game.state(), GameState::Playing);
    BF_TEST_EQ(game.stats().score, 140);
    BF_TEST_EQ(game.stats().lines, 1);
    BF_TEST_EQ(game.stats().level, 1);
}

}  // namespace

int run_game_scoring_tests() {
    counts().reset();

    test_hard_drop_locks_four_cells_and_scores();
    test_line_clear_scoring_and_level_progression();
    test_line_clear_uses_level_before_clear_and_updates_after();
    test_tspin_mini_no_line_scores_100_times_level();
    test_tspin_full_no_line_scores_400_times_level();
    test_tspin_mini_single_scores_200_times_level();
    test_tspin_full_double_scores_1200_times_level();
    test_tspin_full_triple_scores_1600_times_level();
    test_non_rotation_t_drop_is_not_tspin();
    test_fifth_kick_promotion_to_full_tspin();
    test_combo_awards_bonus_after_first_clear();
    test_zero_line_lock_resets_combo();
    test_line_clear_events_expose_kind_combo_and_tspin();
    test_first_difficult_clear_starts_b2b_without_bonus();
    test_back_to_back_tetris_applies_multiplier();
    test_back_to_back_broken_by_normal_clear_but_not_zero_line();
    test_mini_tspin_does_not_start_or_preserve_b2b();
    test_hard_drop_after_rotation_preserves_tspin();
    test_hard_drop_and_line_clear_scores_compose();

    std::cout << "game_scoring_tests: " << (counts().run - counts().failed) << "/" << counts().run
              << " assertions passed\n";
    return counts().failed;
}
