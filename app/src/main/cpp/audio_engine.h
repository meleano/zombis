#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>

struct AAudioStreamStruct;
typedef struct AAudioStreamStruct AAudioStream;

namespace hz {

enum class SoundId : uint8_t {
    RIFLE = 0,
    SHOTGUN,
    MINIGUN,
    FLAME,
    ROCKET,
    TESLA,
    EXPLOSION,
    GATE_UPGRADE,
    GATE_GOOD,
    GATE_BAD,
    MERGE,
    ZOMBIE_POP,
    BOSS_ROAR,
    ULTIMATE,
    ACHIEVEMENT,
    CRATE_OPEN,
    VICTORY,
    DEFEAT
};

class AudioEngine {
public:
    AudioEngine() = default;
    ~AudioEngine();

    void start();
    void stop();

    void play(SoundId id, float volume = 1.0f, float pitch = 1.0f);
    void setIntensity(float intensity01); // 0=menu/calm, 0.5=combat, 1.0=massive horde/boss
    void setInCombat(bool combat);
    void setSfxEnabled(bool enabled) { sfxEnabled_.store(enabled, std::memory_order_relaxed); }
    void setMusicEnabled(bool enabled) { musicEnabled_.store(enabled, std::memory_order_relaxed); }

    // Called from AAudio callback thread
    void renderAudio(float* output, int32_t numFrames);

private:
    struct Voice {
        bool active = false;
        SoundId id = SoundId::RIFLE;
        float time = 0.0f;
        float duration = 0.1f;
        float volume = 1.0f;
        float pitch = 1.0f;
        float phase = 0.0f;
        float phase2 = 0.0f;
        float lpState = 0.0f;
    };

    static constexpr int MAX_VOICES = 32;
    Voice voices_[MAX_VOICES];
    std::mutex voiceMutex_;

    AAudioStream* stream_ = nullptr;
    float sampleRate_ = 48000.0f;
    uint32_t noiseState_ = 0xCAFEBABEu;
    double musicClock_ = 0.0;
    float musicBassPhase_ = 0.0f;
    float musicLeadPhase_ = 0.0f;
    float musicPadPhase_ = 0.0f;
    float musicLp_ = 0.0f;

    std::atomic<bool> sfxEnabled_{true};
    std::atomic<bool> musicEnabled_{true};
    std::atomic<bool> inCombat_{false};
    std::atomic<float> intensity_{0.2f};

    // Per-sound throttle so 50 soldiers firing don't clip the mixer
    float lastPlayTime_[18] = {};
    double globalTime_ = 0.0;

    inline float fastNoise() {
        uint32_t x = noiseState_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        noiseState_ = x;
        return (static_cast<float>(x & 0xFFFFu) / 32768.0f) - 1.0f;
    }

    float evalVoice(Voice& v, float dt);
    float evalMusic(float dt);
};

} // namespace hz
