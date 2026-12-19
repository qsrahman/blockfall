#include "board.h"
#include "piece.h"
#include "test_support.h"

#include <array>

namespace {

int tests_run = 0;
int tests_failed = 0;

using blockfall::Board;
using blockfall::Piece;
using blockfall::PieceType;
using blockfall::Position;
using blockfall::Rotation;

constexpr std::array<PieceType, 7> kAllTypes = {
    PieceType::I, PieceType::O, PieceType::T, PieceType::J,
    PieceType::L, PieceType::S, PieceType::Z,
};

constexpr std::array<Rotation, 4> kAllRotations = {
    Rotation::Spawn, Rotation::Right, Rotation::Reverse, Rotation::Left,
};

void expectPiece(const Piece& piece, Rotation rotation, int x, int y) {
    BF_TEST(piece.rotation == rotation);
    BF_TEST(piece.origin.x == x);
    BF_TEST(piece.origin.y == y);
}

void test_no_kick_when_unobstructed() {
    for (PieceType type : kAllTypes) {
        for (Rotation rotation : kAllRotations) {
            const Board board;
            Piece cw{type, rotation, Position{3, 3}};
            BF_TEST(blockfall::tryRotateCw(board, cw));
            expectPiece(cw, blockfall::rotateCw(rotation), 3, 3);

            Piece ccw{type, rotation, Position{3, 3}};
            BF_TEST(blockfall::tryRotateCcw(board, ccw));
            expectPiece(ccw, blockfall::rotateCcw(rotation), 3, 3);
        }
    }
}

void test_jlstz_cw_right_wall_kick() {
    const Board board;
    // T in Left state at x=8 fits (local x max 1); rotating to Spawn would reach x=10.
    Piece piece{PieceType::T, Rotation::Left, Position{8, 3}};
    BF_TEST(blockfall::canPlace(board, piece));

    BF_TEST(blockfall::tryRotateCw(board, piece));
    expectPiece(piece, Rotation::Spawn, 7, 3);
}

void test_jlstz_ccw_right_wall_kick() {
    const Board board;
    Piece piece{PieceType::T, Rotation::Left, Position{8, 3}};
    BF_TEST(blockfall::canPlace(board, piece));

    BF_TEST(blockfall::tryRotateCcw(board, piece));
    expectPiece(piece, Rotation::Reverse, 7, 3);
}

void test_i_ccw_right_wall_kick() {
    const Board board;
    // I Left has local x=1; rotating to Reverse would span x=7..10 at origin 7.
    Piece piece{PieceType::I, Rotation::Left, Position{7, 3}};
    BF_TEST(blockfall::canPlace(board, piece));

    BF_TEST(blockfall::tryRotateCcw(board, piece));
    expectPiece(piece, Rotation::Reverse, 5, 3);
}

void test_i_left_wall_kick_uses_dx_two() {
    const Board board;
    // I Right has local x=2, so origin -1 is legal; rotating to Spawn spans x=-1..2.
    Piece piece{PieceType::I, Rotation::Right, Position{-1, 3}};
    BF_TEST(blockfall::canPlace(board, piece));

    BF_TEST(blockfall::tryRotateCcw(board, piece));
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

    BF_TEST(blockfall::tryRotateCw(board, piece));
    expectPiece(piece, Rotation::Reverse, 5, 10);
}

void test_floor_kick_converts_y_sign() {
    const Board board;
    // T Spawn at y=20 fits in hidden/bottom rows; Right would reach y=22.
    Piece piece{PieceType::T, Rotation::Spawn, Position{3, 20}};
    BF_TEST(blockfall::canPlace(board, piece));

    // Kick (-1, +1 up) must move the piece one row up on the board.
    BF_TEST(blockfall::tryRotateCw(board, piece));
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

    BF_TEST(!blockfall::tryRotateCw(board, piece));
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

    BF_TEST(blockfall::tryRotateCw(board, piece));
    expectPiece(piece, Rotation::Right, 3, 10);
    BF_TEST(blockfall::canPlace(board, piece));

    BF_TEST(blockfall::tryRotateCcw(board, piece));
    expectPiece(piece, Rotation::Spawn, 3, 10);
}

}  // namespace

int run_srs_tests() {
    tests_run = 0;
    tests_failed = 0;

    test_no_kick_when_unobstructed();
    test_jlstz_cw_right_wall_kick();
    test_jlstz_ccw_right_wall_kick();
    test_i_ccw_right_wall_kick();
    test_i_left_wall_kick_uses_dx_two();
    test_i_kick_dx_two_after_earlier_tests_blocked();
    test_floor_kick_converts_y_sign();
    test_blocked_rotation_leaves_piece_unchanged();
    test_o_rotation_is_invariant();

    std::cout << "srs_tests: " << (tests_run - tests_failed) << "/" << tests_run << " passed\n";
    return tests_failed;
}
