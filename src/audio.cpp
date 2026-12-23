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
LoadedSound gTSpin;
LoadedSound gLineClear;
LoadedSound gTetrisClear;
LoadedSound gLevelUp;
LoadedSound gGameOver;
LoadedSound gSprintComplete;

Music gMusic{};
bool gMusicLoaded = false;
bool gMusicStarted = false;
bool gMusicPaused = false;

// Original looping track peaks around 0.64 full scale at unity; 0.45 keeps it
// clearly underneath the SFX mix. Master mute still controls everything.
constexpr float kMusicVolume = 0.45f;

// Per-cue levels balance measured WAV loudness (RMS) so frequent movement ticks
// sit below placement and reward cues, and no cue clips past full scale.
constexpr float kMoveVolume = 0.47f;          // raw -13.5 dBFS -> about -20.0
constexpr float kSoftDropVolume = 0.21f;      // raw -11.4 dBFS -> about -25.0
constexpr float kHardDropVolume = 0.63f;      // raw  -7.0 dBFS -> about -11.0
constexpr float kHoldVolume = 0.53f;          // raw -10.5 dBFS -> about -16.0
constexpr float kRotateVolume = 0.40f;        // raw -12.4 dBFS -> about -20.4
constexpr float kLockVolume = 0.50f;          // raw  -8.2 dBFS -> about -14.2
constexpr float kTSpinVolume = 0.95f;         // raw -13.8 dBFS -> about -14.2
constexpr float kLineClearVolume = 0.89f;     // raw -12.0 dBFS -> about -13.0
constexpr float kTetrisClearVolume = 1.00f;   // raw -13.1 dBFS -> about -13.1
constexpr float kLevelUpVolume = 0.65f;       // raw -10.3 dBFS -> about -14.0
constexpr float kGameOverVolume = 1.00f;      // raw -16.0 dBFS -> about -16.0
constexpr float kSprintCompleteVolume = 0.85f; // raw -10.6 dBFS -> about -12.0

LoadedSound loadSoundIfPresent(const char* path, float volume) {
    LoadedSound slot{};
    if (FileExists(path)) {
        slot.sound = LoadSound(path);
        slot.loaded = slot.sound.frameCount > 0;
        if (slot.loaded) {
            SetSoundVolume(slot.sound, volume);
        }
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
    gMove = loadSoundIfPresent("assets/sounds/move.wav", kMoveVolume);
    gSoftDrop = loadSoundIfPresent("assets/sounds/soft-drop.wav", kSoftDropVolume);
    gHardDrop = loadSoundIfPresent("assets/sounds/hard-drop.wav", kHardDropVolume);
    gHold = loadSoundIfPresent("assets/sounds/hold.wav", kHoldVolume);
    gRotate = loadSoundIfPresent("assets/sounds/rotate.wav", kRotateVolume);
    gLock = loadSoundIfPresent("assets/sounds/lock.wav", kLockVolume);
    gTSpin = loadSoundIfPresent("assets/sounds/t-spin.wav", kTSpinVolume);
    gLineClear = loadSoundIfPresent("assets/sounds/line-clear.wav", kLineClearVolume);
    gTetrisClear = loadSoundIfPresent("assets/sounds/tetris-clear.wav", kTetrisClearVolume);
    gLevelUp = loadSoundIfPresent("assets/sounds/level-up.wav", kLevelUpVolume);
    gGameOver = loadSoundIfPresent("assets/sounds/game-over.wav", kGameOverVolume);
    gSprintComplete = loadSoundIfPresent("assets/sounds/sprint-complete.wav", kSprintCompleteVolume);

    if (ready_) {
        const char* musicPath = "assets/music/blockfall-theme.wav";
        if (FileExists(musicPath)) {
            gMusic = LoadMusicStream(musicPath);
            gMusicLoaded = IsMusicValid(gMusic);
            if (gMusicLoaded) {
                gMusic.looping = true;
                SetMusicVolume(gMusic, kMusicVolume);
                if (musicEnabled_) {
                    PlayMusicStream(gMusic);
                    gMusicStarted = true;
                    gMusicPaused = false;
                }
            } else {
                UnloadMusicStream(gMusic);
                gMusic = {};
            }
        }
    }
}

void AudioManager::unload() {
    if (gMusicLoaded) {
        StopMusicStream(gMusic);
        UnloadMusicStream(gMusic);
        gMusic = {};
        gMusicLoaded = false;
        gMusicStarted = false;
        gMusicPaused = false;
    }
    unloadSlot(gMove);
    unloadSlot(gSoftDrop);
    unloadSlot(gHardDrop);
    unloadSlot(gHold);
    unloadSlot(gRotate);
    unloadSlot(gLock);
    unloadSlot(gTSpin);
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

void AudioManager::update() {
    if (ready_ && gMusicLoaded) {
        UpdateMusicStream(gMusic);
    }
}

void AudioManager::setEnabled(bool enabled) {
    enabled_ = enabled;
    if (ready_) {
        SetMasterVolume(enabled_ ? 1.0f : 0.0f);
    }
}

void AudioManager::setMusicEnabled(bool enabled) {
    musicEnabled_ = enabled;
    if (!ready_ || !gMusicLoaded) {
        return;
    }
    if (enabled) {
        if (!gMusicStarted) {
            PlayMusicStream(gMusic);
            gMusicStarted = true;
            gMusicPaused = false;
        } else if (gMusicPaused) {
            ResumeMusicStream(gMusic);
            gMusicPaused = false;
        }
    } else if (gMusicStarted && !gMusicPaused) {
        PauseMusicStream(gMusic);
        gMusicPaused = true;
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
void AudioManager::playTSpin() { playSlot(gTSpin, enabled_, ready_); }
void AudioManager::playLineClear() { playSlot(gLineClear, enabled_, ready_); }
void AudioManager::playTetrisClear() { playSlot(gTetrisClear, enabled_, ready_); }
void AudioManager::playLevelUp() { playSlot(gLevelUp, enabled_, ready_); }
void AudioManager::playGameOver() { playSlot(gGameOver, enabled_, ready_); }
void AudioManager::playSprintComplete() { playSlot(gSprintComplete, enabled_, ready_); }

}  // namespace blockfall
