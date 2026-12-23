#include <iostream>

int run_board_tests();
int run_piece_tests();
int run_srs_tests();
int run_queue_tests();
int run_game_tests();
int runPersistenceTests();
int run_controller_tests();
int run_input_tests();

int main() {
    int failed = 0;
    failed += run_board_tests();
    failed += run_piece_tests();
    failed += run_srs_tests();
    failed += run_queue_tests();
    failed += run_game_tests();
    failed += runPersistenceTests();
    failed += run_controller_tests();
    failed += run_input_tests();

    if (failed != 0) {
        std::cerr << "blockfall_tests: FAILED (" << failed << " failed assertion(s))\n";
        return 1;
    }

    std::cout << "blockfall_tests: ok\n";
    return 0;
}
