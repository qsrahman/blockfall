#pragma once

#include <raylib.h>

#include <array>
#include <cstddef>

namespace blockfall {

enum class Sfx : std::size_t {
    Move,
    SoftDrop,
    HardDrop,
    Hold,
    Rotate,
    Lock,
    TSpin,
    LineClear,
    TetrisClear,
    LevelUp,
    GameOver,
    SprintComplete,
    Count,
};

class AudioManager {
public:
    void load();
    void unload();

    void update();

    void setEnabled(bool enabled);
    bool enabled() const { return enabled_; }

    void setMusicEnabled(bool enabled);
    bool musicEnabled() const { return musicEnabled_; }

    void play(Sfx sfx);

private:
    struct Slot {
        Sound sound{};
        bool loaded = false;
    };

    bool enabled_ = true;
    bool musicEnabled_ = true;
    bool ready_ = false;
    double lastSoftDropPlayedAt_ = -1.0;

    std::array<Slot, static_cast<std::size_t>(Sfx::Count)> sounds_{};
    Music music_{};
    bool musicLoaded_ = false;
    bool musicStarted_ = false;
    bool musicPaused_ = false;
};

}  // namespace blockfall
