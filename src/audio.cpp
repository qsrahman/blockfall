#include "audio.h"

#include <raylib.h>

#include <array>
#include <cstddef>

namespace blockfall {
namespace {

struct SfxSpec {
    const char* path;
    float volume;  // balances measured WAV loudness (RMS) so no cue clips past full scale
};

// Indexed by Sfx. Frequent movement ticks sit below placement and reward cues.
constexpr std::array<SfxSpec, static_cast<std::size_t>(Sfx::Count)> kSfxSpecs = {{
    {"assets/sounds/move.wav", 0.47f},            // Move: raw -13.5 dBFS -> about -20.0
    {"assets/sounds/soft-drop.wav", 0.21f},       // SoftDrop: raw -11.4 dBFS -> about -25.0
    {"assets/sounds/hard-drop.wav", 0.63f},       // HardDrop: raw -7.0 dBFS -> about -11.0
    {"assets/sounds/hold.wav", 0.53f},            // Hold: raw -10.5 dBFS -> about -16.0
    {"assets/sounds/rotate.wav", 0.40f},          // Rotate: raw -12.4 dBFS -> about -20.4
    {"assets/sounds/lock.wav", 0.50f},            // Lock: raw -8.2 dBFS -> about -14.2
    {"assets/sounds/t-spin.wav", 0.95f},          // TSpin: raw -13.8 dBFS -> about -14.2
    {"assets/sounds/line-clear.wav", 0.89f},      // LineClear: raw -12.0 dBFS -> about -13.0
    {"assets/sounds/tetris-clear.wav", 1.00f},    // TetrisClear: raw -13.1 dBFS -> about -13.1
    {"assets/sounds/level-up.wav", 0.65f},        // LevelUp: raw -10.3 dBFS -> about -14.0
    {"assets/sounds/game-over.wav", 1.00f},       // GameOver: raw -16.0 dBFS -> about -16.0
    {"assets/sounds/sprint-complete.wav", 0.85f}, // SprintComplete: raw -10.6 dBFS -> about -12.0
}};

// Original looping track peaks around 0.64 full scale at unity; 0.45 keeps it
// clearly underneath the SFX mix. Master mute still controls everything.
constexpr float kMusicVolume = 0.45f;

// Soft drop ticks per cell (60/s); throttle so held drop reads as a soft tick, not a buzz.
constexpr double kSoftDropMinIntervalSeconds = 0.10;

}  // namespace

void AudioManager::load() {
    // Best-effort audio init; missing device/audio must not crash the game.
    InitAudioDevice();
    ready_ = IsAudioDeviceReady();
    if (ready_) {
        SetMasterVolume(enabled_ ? 1.0f : 0.0f);
    }
    for (std::size_t i = 0; i < sounds_.size(); ++i) {
        Slot& slot = sounds_[i];
        slot = {};
        if (FileExists(kSfxSpecs[i].path)) {
            slot.sound = LoadSound(kSfxSpecs[i].path);
            slot.loaded = slot.sound.frameCount > 0;
            if (slot.loaded) {
                SetSoundVolume(slot.sound, kSfxSpecs[i].volume);
            }
        }
    }

    if (ready_) {
        const char* musicPath = "assets/music/blockfall-theme.wav";
        if (FileExists(musicPath)) {
            music_ = LoadMusicStream(musicPath);
            musicLoaded_ = IsMusicValid(music_);
            if (musicLoaded_) {
                music_.looping = true;
                SetMusicVolume(music_, kMusicVolume);
                if (musicEnabled_) {
                    PlayMusicStream(music_);
                    musicStarted_ = true;
                    musicPaused_ = false;
                }
            } else {
                UnloadMusicStream(music_);
                music_ = {};
            }
        }
    }
}

void AudioManager::unload() {
    if (musicLoaded_) {
        StopMusicStream(music_);
        UnloadMusicStream(music_);
        music_ = {};
        musicLoaded_ = false;
        musicStarted_ = false;
        musicPaused_ = false;
    }
    for (Slot& slot : sounds_) {
        if (slot.loaded) {
            UnloadSound(slot.sound);
        }
        slot = {};
    }
    if (ready_ || IsAudioDeviceReady()) {
        CloseAudioDevice();
    }
    ready_ = false;
}

void AudioManager::update() {
    if (ready_ && musicLoaded_) {
        UpdateMusicStream(music_);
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
    if (!ready_ || !musicLoaded_) {
        return;
    }
    if (enabled) {
        if (!musicStarted_) {
            PlayMusicStream(music_);
            musicStarted_ = true;
            musicPaused_ = false;
        } else if (musicPaused_) {
            ResumeMusicStream(music_);
            musicPaused_ = false;
        }
    } else if (musicStarted_ && !musicPaused_) {
        PauseMusicStream(music_);
        musicPaused_ = true;
    }
}

void AudioManager::play(Sfx sfx) {
    if (sfx == Sfx::SoftDrop) {
        const double now = GetTime();
        if (now - lastSoftDropPlayedAt_ < kSoftDropMinIntervalSeconds) {
            return;
        }
        lastSoftDropPlayedAt_ = now;
    }
    const Slot& slot = sounds_[static_cast<std::size_t>(sfx)];
    if (enabled_ && ready_ && slot.loaded) {
        PlaySound(slot.sound);
    }
}

}  // namespace blockfall
