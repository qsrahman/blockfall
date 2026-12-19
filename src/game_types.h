#pragma once

namespace blockfall {

enum class GameMode {
    Marathon,
    Sprint,
};

enum class GameState {
    MainMenu,
    Playing,
    Paused,
    GameOver,
    Completed,
};

}  // namespace blockfall
