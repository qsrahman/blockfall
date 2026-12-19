#include "game_types.h"

#include <iostream>

int main() {
    const bool modeOk = blockfall::GameMode::Marathon != blockfall::GameMode::Sprint;
    const bool stateOk = blockfall::GameState::MainMenu != blockfall::GameState::Playing;

    if (!modeOk || !stateOk) {
        std::cerr << "blockfall_tests: basic enum smoke test failed\n";
        return 1;
    }

    std::cout << "blockfall_tests: ok\n";
    return 0;
}
