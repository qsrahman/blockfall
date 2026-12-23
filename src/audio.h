#pragma once

namespace blockfall {

class AudioManager {
public:
    void load();
    void unload();

    void update();

    void setEnabled(bool enabled);
    bool enabled() const { return enabled_; }

    void setMusicEnabled(bool enabled);
    bool musicEnabled() const { return musicEnabled_; }

    void playMove();
    void playSoftDrop();
    void playHardDrop();
    void playHold();
    void playRotate();
    void playLock();
    void playTSpin();
    void playLineClear();
    void playTetrisClear();
    void playLevelUp();
    void playGameOver();
    void playSprintComplete();

private:
    bool enabled_ = true;
    bool musicEnabled_ = true;
    bool ready_ = false;
    double lastSoftDropPlayedAt_ = -1.0;
};

}  // namespace blockfall
