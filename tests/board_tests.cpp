#include "board.h"
#include "test_support.h"

namespace {

int tests_run = 0;
int tests_failed = 0;

void test_empty_board() {
    blockfall::Board board;

    BF_TEST(board.width() == 10);
    BF_TEST(board.height() == 22);
    BF_TEST(board.visibleHeight() == 20);
    BF_TEST(board.hiddenRows() == 2);

    for (int y = 0; y < board.height(); ++y) {
        for (int x = 0; x < board.width(); ++x) {
            BF_TEST(board.isInside(x, y));
            BF_TEST(board.isEmpty(x, y));
            BF_TEST(board.at(x, y) == blockfall::Board::kEmpty);
        }
    }
}

void test_bounds() {
    const blockfall::Board board;

    BF_TEST(!blockfall::Board::isInside(-1, 0));
    BF_TEST(!blockfall::Board::isInside(0, -1));
    BF_TEST(!blockfall::Board::isInside(blockfall::kBoardWidth, 0));
    BF_TEST(!blockfall::Board::isInside(0, blockfall::kBoardHeight));
    BF_TEST(!blockfall::Board::isInside(blockfall::kBoardWidth, blockfall::kBoardHeight));

    // Out-of-bounds cells are not empty/playable and read as empty value.
    BF_TEST(!board.isEmpty(-1, 0));
    BF_TEST(!board.isEmpty(10, 0));
    BF_TEST(!board.isEmpty(0, -1));
    BF_TEST(!board.isEmpty(0, 22));
    BF_TEST(board.at(-1, 0) == blockfall::Board::kEmpty);
    BF_TEST(board.at(10, 21) == blockfall::Board::kEmpty);
}

void test_set_and_read() {
    blockfall::Board board;

    board.set(3, 2, static_cast<blockfall::Board::Cell>(blockfall::TetrominoType::T) + 1);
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

}  // namespace

int run_board_tests() {
    tests_run = 0;
    tests_failed = 0;

    test_empty_board();
    test_bounds();
    test_set_and_read();

    std::cout << "board_tests: " << (tests_run - tests_failed) << "/" << tests_run << " passed\n";
    return tests_failed;
}
