#include "board.h"
#include "piece.h"
#include "test_support.h"

#include <array>

namespace {

using blockfall::Board;
using blockfall::test::counts;
using blockfall::Piece;
using blockfall::PieceType;
using blockfall::Position;
using blockfall::Rotation;

void fillBoard(Board& board, Board::Cell value) {
    for (int y = 0; y < Board::height(); ++y) {
        for (int x = 0; x < Board::width(); ++x) {
            board.set(x, y, value);
        }
    }
}

constexpr std::array<PieceType, 7> kAllTypes = {
    PieceType::I, PieceType::O, PieceType::T, PieceType::J,
    PieceType::L, PieceType::S, PieceType::Z,
};

constexpr std::array<Rotation, 4> kAllRotations = {
    Rotation::Spawn, Rotation::Right, Rotation::Reverse, Rotation::Left,
};

// Independent SRS oracle: clockwise tables with +Y up. CCW is the inverse of CW
// from the opposite rotation, so its offsets are just negated.
constexpr std::array<std::array<Position, 5>, 4> kJlstzExpectedCw = { {
    { { {0, 0}, {-1, 0}, {-1, 1}, {0, -2}, {-1, -2} } },
    { { {0, 0}, {1, 0}, {1, -1}, {0, 2}, {1, 2} } },
    { { {0, 0}, {1, 0}, {1, 1}, {0, -2}, {1, -2} } },
    { { {0, 0}, {-1, 0}, {-1, -1}, {0, 2}, {-1, 2} } },
} };

constexpr std::array<std::array<Position, 5>, 4> kIExpectedCw = { {
    { { {0, 0}, {-2, 0}, {1, 0}, {-2, -1}, {1, 2} } },
    { { {0, 0}, {-1, 0}, {2, 0}, {-1, 2}, {2, -1} } },
    { { {0, 0}, {2, 0}, {-1, 0}, {2, 1}, {-1, -2} } },
    { { {0, 0}, {1, 0}, {-2, 0}, {1, -2}, {-2, 1} } },
} };

constexpr std::size_t rotationIndex(Rotation rotation) {
    return static_cast<std::size_t>(rotation);
}

Position expectedKick(const std::array<std::array<Position, 5>, 4>& table,
                      Rotation from, bool clockwise, std::size_t index) {
    const Rotation source = clockwise ? from : blockfall::rotateCcw(from);
    const Position kick = table[rotationIndex(source)][index];
    return clockwise ? kick : Position{-kick.x, -kick.y};
}

void expectPiece(const Piece& piece, Rotation rotation, int x, int y) {
    BF_TEST_EQ(piece.rotation, rotation);
    BF_TEST_EQ(piece.origin.x, x);
    BF_TEST_EQ(piece.origin.y, y);
}

void test_no_kick_when_unobstructed() {
    for (PieceType type : kAllTypes) {
        for (Rotation rotation : kAllRotations) {
            const Board board;
            Piece cw{type, rotation, Position{3, 3}};
            BF_TEST(blockfall::tryRotateCwDetailed(board, cw).success);
            expectPiece(cw, blockfall::rotateCw(rotation), 3, 3);

            Piece ccw{type, rotation, Position{3, 3}};
            BF_TEST(blockfall::tryRotateCcwDetailed(board, ccw).success);
            expectPiece(ccw, blockfall::rotateCcw(rotation), 3, 3);
        }
    }
}

void test_jlstz_cw_right_wall_kick() {
    const Board board;
    // T in Left state at x=8 fits (local x max 1); rotating to Spawn would reach x=10.
    Piece piece{PieceType::T, Rotation::Left, Position{8, 3}};
    BF_TEST(blockfall::canPlace(board, piece));

    BF_TEST(blockfall::tryRotateCwDetailed(board, piece).success);
    expectPiece(piece, Rotation::Spawn, 7, 3);
}

void test_jlstz_ccw_right_wall_kick() {
    const Board board;
    Piece piece{PieceType::T, Rotation::Left, Position{8, 3}};
    BF_TEST(blockfall::canPlace(board, piece));

    BF_TEST(blockfall::tryRotateCcwDetailed(board, piece).success);
    expectPiece(piece, Rotation::Reverse, 7, 3);
}

void test_i_ccw_right_wall_kick() {
    const Board board;
    // I Left has local x=1; rotating to Reverse would span x=7..10 at origin 7.
    Piece piece{PieceType::I, Rotation::Left, Position{7, 3}};
    BF_TEST(blockfall::canPlace(board, piece));

    BF_TEST(blockfall::tryRotateCcwDetailed(board, piece).success);
    expectPiece(piece, Rotation::Reverse, 5, 3);
}

void test_i_left_wall_kick_uses_dx_two() {
    const Board board;
    // I Right has local x=2, so origin -1 is legal; rotating to Spawn spans x=-1..2.
    Piece piece{PieceType::I, Rotation::Right, Position{-1, 3}};
    BF_TEST(blockfall::canPlace(board, piece));

    BF_TEST(blockfall::tryRotateCcwDetailed(board, piece).success);
    expectPiece(piece, Rotation::Spawn, 1, 3);
}

void test_i_kick_dx_two_after_earlier_tests_blocked() {
    Board board;
    Piece piece{PieceType::I, Rotation::Right, Position{3, 10}};
    BF_TEST(blockfall::canPlace(board, piece));

    // Block the first, second, fourth, and fifth I R->2 candidates.
    board.set(3, 12, 1);
    board.set(2, 12, 1);
    board.set(3, 10, 1);
    board.set(6, 13, 1);

    BF_TEST(blockfall::tryRotateCwDetailed(board, piece).success);
    expectPiece(piece, Rotation::Reverse, 5, 10);
}

void test_floor_kick_converts_y_sign() {
    const Board board;
    // T Spawn at y=20 fits in hidden/bottom rows; Right would reach y=22.
    Piece piece{PieceType::T, Rotation::Spawn, Position{3, 20}};
    BF_TEST(blockfall::canPlace(board, piece));

    // Kick (-1, +1 up) must move the piece one row up on the board.
    BF_TEST(blockfall::tryRotateCwDetailed(board, piece).success);
    expectPiece(piece, Rotation::Right, 2, 19);
}

void test_blocked_rotation_leaves_piece_unchanged() {
    Board board;
    Piece piece{PieceType::T, Rotation::Spawn, Position{3, 10}};
    BF_TEST(blockfall::canPlace(board, piece));

    // One blocker for each of the five JLSTZ 0->R candidates. A +2 dx (I-table-only)
    // landing would be clear, so success here would mean the wrong table was used.
    board.set(4, 12, 1);
    board.set(3, 10, 1);
    board.set(3, 9, 1);
    board.set(4, 13, 1);
    board.set(3, 13, 1);

    BF_TEST(!blockfall::tryRotateCwDetailed(board, piece).success);
    expectPiece(piece, Rotation::Spawn, 3, 10);
}

void test_o_rotation_is_invariant() {
    Board board;
    Piece piece{PieceType::O, Rotation::Spawn, Position{3, 10}};
    BF_TEST(blockfall::canPlace(board, piece));

    // Surround the O so any translated placement would collide.
    for (int y = 9; y <= 13; ++y) {
        for (int x = 2; x <= 6; ++x) {
            board.set(x, y, 1);
        }
    }
    board.set(4, 10, 0);
    board.set(5, 10, 0);
    board.set(4, 11, 0);
    board.set(5, 11, 0);

    BF_TEST(blockfall::tryRotateCwDetailed(board, piece).success);
    expectPiece(piece, Rotation::Right, 3, 10);
    BF_TEST(blockfall::canPlace(board, piece));

    BF_TEST(blockfall::tryRotateCcwDetailed(board, piece).success);
    expectPiece(piece, Rotation::Spawn, 3, 10);
}

void test_all_kick_candidates() {
    for (PieceType type : kAllTypes) {
        if (type == PieceType::O) {
            continue;
        }
        const auto& table = type == PieceType::I ? kIExpectedCw : kJlstzExpectedCw;
        for (Rotation from : kAllRotations) {
            for (bool clockwise : {true, false}) {
                for (std::size_t i = 0; i < 5; ++i) {
                    const Position kick = expectedKick(table, from, clockwise, i);
                    const Rotation to =
                        clockwise ? blockfall::rotateCw(from) : blockfall::rotateCcw(from);

                    // Isolate candidate selection: every cell is blocked except the
                    // four the expected candidate needs. Any other candidate is a
                    // translation of the same four cells, so it must collide.
                    Board board;
                    fillBoard(board, 1);
                    Piece piece{type, from, Position{3, 10}};
                    const Position target{3 + kick.x, 10 - kick.y};  // +Y up -> +Y down.
                    for (const Position& cell :
                         blockfall::boardCells(type, to, target.x, target.y)) {
                        board.set(cell.x, cell.y, 0);
                    }

                    const bool rotated = clockwise ? blockfall::tryRotateCwDetailed(board, piece).success
                                                   : blockfall::tryRotateCcwDetailed(board, piece).success;
                    BF_TEST(rotated);
                    expectPiece(piece, to, target.x, target.y);
                }
            }
        }
    }
}

}  // namespace

int run_srs_tests() {
    counts().reset();

    test_no_kick_when_unobstructed();
    test_jlstz_cw_right_wall_kick();
    test_jlstz_ccw_right_wall_kick();
    test_i_ccw_right_wall_kick();
    test_i_left_wall_kick_uses_dx_two();
    test_i_kick_dx_two_after_earlier_tests_blocked();
    test_floor_kick_converts_y_sign();
    test_blocked_rotation_leaves_piece_unchanged();
    test_o_rotation_is_invariant();
    test_all_kick_candidates();

    std::cout << "srs_tests: " << (counts().run - counts().failed) << "/" << counts().run
              << " assertions passed\n";
    return counts().failed;
}
