#include "board.h"
#include "piece.h"
#include "test_support.h"

namespace {

int tests_run = 0;
int tests_failed = 0;

using blockfall::Board;

void fillRow(Board& board, int y, Board::Cell value = 1) {
    for (int x = 0; x < Board::width(); ++x) {
        board.set(x, y, value);
    }
}

int countOccupiedInRow(const Board& board, int y) {
    int count = 0;
    for (int x = 0; x < Board::width(); ++x) {
        if (!board.isEmpty(x, y)) {
            ++count;
        }
    }
    return count;
}

void test_empty_board() {
    Board board;

    BF_TEST(board.width() == 10);
    BF_TEST(board.height() == 22);
    BF_TEST(board.visibleHeight() == 20);
    BF_TEST(board.hiddenRows() == 2);

    for (int y = 0; y < board.height(); ++y) {
        for (int x = 0; x < board.width(); ++x) {
            BF_TEST(board.isInside(x, y));
            BF_TEST(board.isEmpty(x, y));
            BF_TEST(board.at(x, y) == Board::kEmpty);
        }
    }
}

void test_bounds() {
    const Board board;

    BF_TEST(!Board::isInside(-1, 0));
    BF_TEST(!Board::isInside(0, -1));
    BF_TEST(!Board::isInside(blockfall::kBoardWidth, 0));
    BF_TEST(!Board::isInside(0, blockfall::kBoardHeight));
    BF_TEST(!Board::isInside(blockfall::kBoardWidth, blockfall::kBoardHeight));

    // Out-of-bounds cells are not empty/playable and read as empty value.
    BF_TEST(!board.isEmpty(-1, 0));
    BF_TEST(!board.isEmpty(10, 0));
    BF_TEST(!board.isEmpty(0, -1));
    BF_TEST(!board.isEmpty(0, 22));
    BF_TEST(board.at(-1, 0) == Board::kEmpty);
    BF_TEST(board.at(10, 21) == Board::kEmpty);
}

void test_set_and_read() {
    Board board;

    board.set(3, 2, static_cast<Board::Cell>(blockfall::TetrominoType::T) + 1);
    BF_TEST(board.at(3, 2) == 3);
    BF_TEST(!board.isEmpty(3, 2));
    BF_TEST(board.isEmpty(2, 2));

    // Hidden rows are valid storage (rows 0-1 are above visible playfield).
    board.set(0, 0, 7);
    board.set(9, 1, 5);
    BF_TEST(board.at(0, 0) == 7);
    BF_TEST(board.at(9, 1) == 5);

    // Out-of-bounds writes are ignored (no crash, no mutation of valid cells).
    board.set(-1, 0, 9);
    board.set(10, 0, 9);
    board.set(0, 22, 9);
    BF_TEST(board.at(0, 0) == 7);

    board.clear();
    BF_TEST(board.isEmpty(3, 2));
    BF_TEST(board.isEmpty(0, 0));
    BF_TEST(board.isEmpty(9, 1));
}

void test_lock_writes_four_cells() {
    Board board;
    const blockfall::Piece piece = blockfall::spawnPiece(blockfall::TetrominoType::T);
    board.lock(piece);

    int occupied = 0;
    for (int y = 0; y < Board::height(); ++y) {
        for (int x = 0; x < Board::width(); ++x) {
            if (!board.isEmpty(x, y)) {
                ++occupied;
                BF_TEST(board.at(x, y) == blockfall::cellFor(blockfall::TetrominoType::T));
            }
        }
    }
    BF_TEST(occupied == 4);

    // Locked cells match the piece's board cells (including hidden rows).
    BF_TEST(board.at(4, 0) == blockfall::cellFor(blockfall::TetrominoType::T));
    BF_TEST(board.at(3, 1) == blockfall::cellFor(blockfall::TetrominoType::T));
    BF_TEST(board.at(4, 1) == blockfall::cellFor(blockfall::TetrominoType::T));
    BF_TEST(board.at(5, 1) == blockfall::cellFor(blockfall::TetrominoType::T));
}

void test_single_line_clear() {
    Board board;
    fillRow(board, 21, 2);
    board.set(0, 20, 7);  // marker above cleared row

    const int cleared = board.clearFullRows();
    BF_TEST(cleared == 1);
    BF_TEST(board.at(0, 21) == 7);  // marker fell one row
    BF_TEST(countOccupiedInRow(board, 20) == 0);
    BF_TEST(countOccupiedInRow(board, 0) == 0);
}

void test_double_line_clear() {
    Board board;
    fillRow(board, 21, 1);
    fillRow(board, 20, 2);
    board.set(3, 19, 9);

    const int cleared = board.clearFullRows();
    BF_TEST(cleared == 2);
    BF_TEST(board.at(3, 21) == 9);
    BF_TEST(countOccupiedInRow(board, 20) == 0);
    BF_TEST(countOccupiedInRow(board, 19) == 0);
}

void test_triple_line_clear() {
    Board board;
    fillRow(board, 21, 1);
    fillRow(board, 20, 2);
    fillRow(board, 19, 3);
    board.set(5, 18, 8);

    const int cleared = board.clearFullRows();
    BF_TEST(cleared == 3);
    BF_TEST(board.at(5, 21) == 8);
    BF_TEST(countOccupiedInRow(board, 20) == 0);
    BF_TEST(countOccupiedInRow(board, 19) == 0);
    BF_TEST(countOccupiedInRow(board, 18) == 0);
}

void test_tetris_line_clear() {
    Board board;
    fillRow(board, 21, 1);
    fillRow(board, 20, 2);
    fillRow(board, 19, 3);
    fillRow(board, 18, 4);
    board.set(1, 17, 6);

    const int cleared = board.clearFullRows();
    BF_TEST(cleared == 4);
    BF_TEST(board.at(1, 21) == 6);
    for (int y = 17; y <= 20; ++y) {
        BF_TEST(countOccupiedInRow(board, y) == 0);
    }
}

void test_multi_row_compaction_non_contiguous() {
    Board board;
    // Full rows separated by a non-full row; both should clear in one pass.
    fillRow(board, 21, 1);
    board.set(0, 20, 2);  // non-full row with marker
    fillRow(board, 19, 3);
    board.set(9, 18, 4);  // marker above

    const int cleared = board.clearFullRows();
    BF_TEST(cleared == 2);
    BF_TEST(board.at(0, 21) == 2);  // row 20 fell past two cleared rows
    BF_TEST(board.at(9, 20) == 4);  // row 18 fell past two cleared rows
    BF_TEST(countOccupiedInRow(board, 19) == 0);
    BF_TEST(countOccupiedInRow(board, 18) == 0);
    BF_TEST(countOccupiedInRow(board, 0) == 0);
}

void test_clear_full_rows_preserves_hidden_rows() {
    Board board;
    board.set(4, 0, 7);  // hidden row marker
    board.set(5, 1, 8);  // hidden row marker
    board.set(2, 2, 9);  // visible row marker above clear
    fillRow(board, 21, 1);

    const int cleared = board.clearFullRows();
    BF_TEST(cleared == 1);
    BF_TEST(board.at(4, 1) == 7);  // moved down by one
    BF_TEST(board.at(5, 2) == 8);
    BF_TEST(board.at(2, 3) == 9);
    BF_TEST(board.isEmpty(4, 0));
    BF_TEST(board.isEmpty(5, 1));
}

void test_top_rows_become_empty_after_clear() {
    Board board;
    for (int y = 0; y < Board::height(); ++y) {
        board.set(0, y, static_cast<Board::Cell>(y + 1)); // make every row non-empty/non-full
    }
    fillRow(board, 21, 1);  // now bottom is full

    const int cleared = board.clearFullRows();
    BF_TEST(cleared == 1);
    for (int x = 0; x < Board::width(); ++x) {
        BF_TEST(board.isEmpty(x, 0));  // top row became empty
    }
    BF_TEST(board.at(0, 1) == 1);  // old row 0 moved down
}

void test_hidden_row_occupancy() {
    Board board;
    BF_TEST(!board.hasOccupiedCellInHiddenRows());

    board.set(0, 0, 1);
    BF_TEST(board.hasOccupiedCellInHiddenRows());

    board.clear();
    board.set(9, 1, 2);
    BF_TEST(board.hasOccupiedCellInHiddenRows());

    board.clear();
    board.set(0, 2, 3);  // first visible row is not hidden
    BF_TEST(!board.hasOccupiedCellInHiddenRows());
}

}  // namespace

int run_board_tests() {
    tests_run = 0;
    tests_failed = 0;

    test_empty_board();
    test_bounds();
    test_set_and_read();
    test_lock_writes_four_cells();
    test_single_line_clear();
    test_double_line_clear();
    test_triple_line_clear();
    test_tetris_line_clear();
    test_multi_row_compaction_non_contiguous();
    test_clear_full_rows_preserves_hidden_rows();
    test_top_rows_become_empty_after_clear();
    test_hidden_row_occupancy();

    std::cout << "board_tests: " << (tests_run - tests_failed) << "/" << tests_run << " passed\n";
    return tests_failed;
}
