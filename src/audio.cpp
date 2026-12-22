#include "audio.h"

#include <raylib.h>

namespace blockfall {
namespace {

struct LoadedSound {
    Sound sound{};
    bool loaded = false;
};

LoadedSound gMove;
LoadedSound gSoftDrop;
LoadedSound gHardDrop;
LoadedSound gHold;
LoadedSound gRotate;
LoadedSound gLock;
LoadedSound gLineClear;
LoadedSound gTetrisClear;
LoadedSound gLevelUp;
LoadedSound gGameOver;
LoadedSound gSprintComplete;

LoadedSound loadSoundIfPresent(const char* path) {
    LoadedSound slot{};
    if (FileExists(path)) {
        slot.sound = LoadSound(path);
        slot.loaded = slot.sound.frameCount > 0;
    }
    return slot;
}

void unloadSlot(LoadedSound& slot) {
    if (slot.loaded) {
        UnloadSound(slot.sound);
        slot = {};
    }
}

void playSlot(const LoadedSound& slot, bool enabled, bool ready) {
    if (enabled && ready && slot.loaded) {
        PlaySound(slot.sound);
    }
}

}  // namespace

void AudioManager::load() {
    // Best-effort audio init; missing device/audio must not crash the game.
    InitAudioDevice();
    ready_ = IsAudioDeviceReady();
    if (ready_) {
        SetMasterVolume(enabled_ ? 1.0f : 0.0f);
    }
    gMove = loadSoundIfPresent("assets/sounds/move.wav");
    gSoftDrop = loadSoundIfPresent("assets/sounds/soft-drop.wav");
    gHardDrop = loadSoundIfPresent("assets/sounds/hard-drop.wav");
    gHold = loadSoundIfPresent("assets/sounds/hold.wav");
    gRotate = loadSoundIfPresent("assets/sounds/rotate.wav");
    gLock = loadSoundIfPresent("assets/sounds/lock.wav");
    gLineClear = loadSoundIfPresent("assets/sounds/line-clear.wav");
    gTetrisClear = loadSoundIfPresent("assets/sounds/tetris-clear.wav");
    gLevelUp = loadSoundIfPresent("assets/sounds/level-up.wav");
    gGameOver = loadSoundIfPresent("assets/sounds/game-over.wav");
    gSprintComplete = loadSoundIfPresent("assets/sounds/sprint-complete.wav");
}

void AudioManager::unload() {
    unloadSlot(gMove);
    unloadSlot(gSoftDrop);
    unloadSlot(gHardDrop);
    unloadSlot(gHold);
    unloadSlot(gRotate);
    unloadSlot(gLock);
    unloadSlot(gLineClear);
    unloadSlot(gTetrisClear);
    unloadSlot(gLevelUp);
    unloadSlot(gGameOver);
    unloadSlot(gSprintComplete);
    if (ready_ || IsAudioDeviceReady()) {
        CloseAudioDevice();
    }
    ready_ = false;
}

void AudioManager::setEnabled(bool enabled) {
    enabled_ = enabled;
    if (ready_) {
        SetMasterVolume(enabled_ ? 1.0f : 0.0f);
    }
}

void AudioManager::playMove() { playSlot(gMove, enabled_, ready_); }

void AudioManager::playSoftDrop() {
    // Soft drop ticks per cell (60/s); throttle so held drop reads as a soft tick, not a buzz.
    const double now = GetTime();
    if (now - lastSoftDropPlayedAt_ < 0.10) {
        return;
    }
    lastSoftDropPlayedAt_ = now;
    playSlot(gSoftDrop, enabled_, ready_);
}

void AudioManager::playHardDrop() { playSlot(gHardDrop, enabled_, ready_); }
void AudioManager::playHold() { playSlot(gHold, enabled_, ready_); }
void AudioManager::playRotate() { playSlot(gRotate, enabled_, ready_); }
void AudioManager::playLock() { playSlot(gLock, enabled_, ready_); }
void AudioManager::playLineClear() { playSlot(gLineClear, enabled_, ready_); }
void AudioManager::playTetrisClear() { playSlot(gTetrisClear, enabled_, ready_); }
void AudioManager::playLevelUp() { playSlot(gLevelUp, enabled_, ready_); }
void AudioManager::playGameOver() { playSlot(gGameOver, enabled_, ready_); }
void AudioManager::playSprintComplete() { playSlot(gSprintComplete, enabled_, ready_); }

}  // namespace blockfall
