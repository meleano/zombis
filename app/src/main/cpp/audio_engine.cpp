#include "audio_engine.h"
#include "math3d.h"
#include <aaudio/AAudio.h>
#include <android/log.h>
#include <cmath>
#include <algorithm>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "HZ_Audio", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "HZ_Audio", __VA_ARGS__)

namespace hz {

static aaudio_data_callback_result_t aaudioCallback(
    AAudioStream* /*stream*/,
    void* userData,
    void* audioData,
    int32_t numFrames) {
    auto* engine = static_cast<AudioEngine*>(userData);
    engine->renderAudio(static_cast<float*>(audioData), numFrames);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

AudioEngine::~AudioEngine() {
    stop();
}

void AudioEngine::start() {
    if (stream_) return;

    AAudioStreamBuilder* builder = nullptr;
    if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK || !builder) {
        LOGE("Failed to create AAudioStreamBuilder");
        return;
    }

    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(builder, 2);
    AAudioStreamBuilder_setSampleRate(builder, 48000);
    AAudioStreamBuilder_setDataCallback(builder, aaudioCallback, this);

    aaudio_result_t res = AAudioStreamBuilder_openStream(builder, &stream_);
    AAudioStreamBuilder_delete(builder);

    if (res != AAUDIO_OK || !stream_) {
        LOGE("Failed to open AAudio stream: %d", res);
        stream_ = nullptr;
        return;
    }

    sampleRate_ = static_cast<float>(AAudioStream_getSampleRate(stream_));
    if (sampleRate_ < 8000.0f) sampleRate_ = 48000.0f;

    res = AAudioStream_requestStart(stream_);
    if (res != AAUDIO_OK) {
        LOGE("Failed to start AAudio stream: %d", res);
        AAudioStream_close(stream_);
        stream_ = nullptr;
    } else {
        LOGI("AAudio started at %.0f Hz", sampleRate_);
    }
}

void AudioEngine::stop() {
    if (!stream_) return;
    AAudioStream_requestStop(stream_);
    AAudioStream_close(stream_);
    stream_ = nullptr;
}

void AudioEngine::setIntensity(float intensity01) {
    intensity_.store(clampf(intensity01, 0.0f, 1.0f), std::memory_order_relaxed);
}

void AudioEngine::setInCombat(bool combat) {
    inCombat_.store(combat, std::memory_order_relaxed);
}

void AudioEngine::play(SoundId id, float volume, float pitch) {
    if (!sfxEnabled_.load(std::memory_order_relaxed)) return;

    std::lock_guard<std::mutex> lock(voiceMutex_);
    int idx = static_cast<int>(id);
    if (idx < 0 || idx >= 18) return;

    // Rate-limit high-frequency sounds to prevent harsh distortion
    float minGap = 0.035f;
    switch (id) {
        case SoundId::RIFLE: minGap = 0.045f; break;
        case SoundId::MINIGUN: minGap = 0.032f; break;
        case SoundId::FLAME: minGap = 0.075f; break;
        case SoundId::ZOMBIE_POP: minGap = 0.045f; break;
        case SoundId::EXPLOSION: minGap = 0.055f; break;
        default: minGap = 0.02f; break;
    }
    if (static_cast<float>(globalTime_) - lastPlayTime_[idx] < minGap) {
        return;
    }
    lastPlayTime_[idx] = static_cast<float>(globalTime_);

    // Find free voice or steal oldest
    int slot = -1;
    float maxAge = -1.0f;
    for (int i = 0; i < MAX_VOICES; ++i) {
        if (!voices_[i].active) {
            slot = i;
            break;
        }
        if (voices_[i].time > maxAge) {
            maxAge = voices_[i].time;
            slot = i;
        }
    }
    if (slot < 0) return;

    Voice& v = voices_[slot];
    v.active = true;
    v.id = id;
    v.time = 0.0f;
    v.volume = clampf(volume, 0.05f, 1.4f);
    v.pitch = clampf(pitch, 0.5f, 2.0f);
    v.phase = 0.0f;
    v.phase2 = 0.0f;
    v.lpState = 0.0f;

    switch (id) {
        case SoundId::RIFLE:        v.duration = 0.09f; break;
        case SoundId::SHOTGUN:      v.duration = 0.22f; break;
        case SoundId::MINIGUN:      v.duration = 0.065f; break;
        case SoundId::FLAME:        v.duration = 0.16f; break;
        case SoundId::ROCKET:       v.duration = 0.28f; break;
        case SoundId::TESLA:        v.duration = 0.15f; break;
        case SoundId::EXPLOSION:    v.duration = 0.55f; break;
        case SoundId::GATE_UPGRADE: v.duration = 0.08f; break;
        case SoundId::GATE_GOOD:    v.duration = 0.36f; break;
        case SoundId::GATE_BAD:     v.duration = 0.32f; break;
        case SoundId::MERGE:        v.duration = 0.48f; break;
        case SoundId::ZOMBIE_POP:   v.duration = 0.10f; break;
        case SoundId::BOSS_ROAR:    v.duration = 0.95f; break;
        case SoundId::ULTIMATE:     v.duration = 0.65f; break;
        case SoundId::ACHIEVEMENT:  v.duration = 0.72f; break;
        case SoundId::CRATE_OPEN:   v.duration = 0.26f; break;
        case SoundId::VICTORY:      v.duration = 0.95f; break;
        case SoundId::DEFEAT:       v.duration = 0.85f; break;
    }
}

float AudioEngine::evalVoice(Voice& v, float dt) {
    v.time += dt;
    if (v.time >= v.duration) {
        v.active = false;
        return 0.0f;
    }

    float t = v.time / v.duration;
    float env = 1.0f - t;
    float s = 0.0f;

    switch (v.id) {
        case SoundId::RIFLE: {
            float freq = lerpf(420.0f, 95.0f, t) * v.pitch;
            v.phase += freq * TWO_PI * dt;
            float n = fastNoise();
            v.lpState += 0.35f * (n - v.lpState);
            s = (std::sin(v.phase) * 0.45f + v.lpState * 0.85f) * (env * env);
            break;
        }
        case SoundId::SHOTGUN: {
            float freq = lerpf(240.0f, 48.0f, t) * v.pitch;
            v.phase += freq * TWO_PI * dt;
            float n = fastNoise();
            v.lpState += 0.25f * (n - v.lpState);
            s = (std::sin(v.phase) * 0.65f + v.lpState * 1.1f) * std::pow(env, 1.5f);
            break;
        }
        case SoundId::MINIGUN: {
            float freq = lerpf(620.0f, 180.0f, t) * v.pitch;
            v.phase += freq * TWO_PI * dt;
            float sq = std::sin(v.phase) > 0.0f ? 0.5f : -0.5f;
            s = (sq * 0.4f + fastNoise() * 0.55f) * (env * env);
            break;
        }
        case SoundId::FLAME: {
            float n = fastNoise();
            v.lpState += 0.14f * (n - v.lpState);
            float bell = std::sin(t * PI);
            s = v.lpState * 0.85f * bell;
            break;
        }
        case SoundId::ROCKET: {
            float freq = lerpf(220.0f, 760.0f, t) * v.pitch;
            v.phase += freq * TWO_PI * dt;
            float n = fastNoise();
            v.lpState += 0.20f * (n - v.lpState);
            s = (std::sin(v.phase) * 0.3f + v.lpState * 0.9f) * std::sin(t * PI);
            break;
        }
        case SoundId::TESLA: {
            float freq = (950.0f + 500.0f * std::sin(v.time * 140.0f)) * v.pitch;
            v.phase += freq * TWO_PI * dt;
            float saw = std::fmod(v.phase / TWO_PI, 1.0f) * 2.0f - 1.0f;
            s = (saw * 0.55f + fastNoise() * 0.35f) * env;
            break;
        }
        case SoundId::EXPLOSION: {
            float freq = lerpf(115.0f, 28.0f, t) * v.pitch;
            v.phase += freq * TWO_PI * dt;
            float n = fastNoise();
            v.lpState += 0.10f * (n - v.lpState);
            s = (std::sin(v.phase) * 0.9f + v.lpState * 1.4f) * std::pow(env, 1.3f);
            break;
        }
        case SoundId::GATE_UPGRADE: {
            float freq = lerpf(520.0f, 820.0f, t) * v.pitch;
            v.phase += freq * TWO_PI * dt;
            s = std::sin(v.phase) * 0.45f * env;
            break;
        }
        case SoundId::GATE_GOOD: {
            float step = t < 0.33f ? 523.25f : (t < 0.66f ? 659.25f : 783.99f);
            v.phase += step * v.pitch * TWO_PI * dt;
            v.phase2 += step * 1.5f * v.pitch * TWO_PI * dt;
            s = (std::sin(v.phase) * 0.55f + std::sin(v.phase2) * 0.25f) * env;
            break;
        }
        case SoundId::GATE_BAD: {
            float freq = lerpf(210.0f, 110.0f, t);
            v.phase += freq * TWO_PI * dt;
            float sq = std::sin(v.phase) > 0.0f ? 0.45f : -0.45f;
            s = sq * env;
            break;
        }
        case SoundId::MERGE: {
            static constexpr float notes[4] = {440.0f, 554.37f, 659.25f, 880.0f};
            int ni = std::min(3, static_cast<int>(t * 4.0f));
            v.phase += notes[ni] * TWO_PI * dt;
            v.phase2 += notes[ni] * 2.0f * TWO_PI * dt;
            s = (std::sin(v.phase) * 0.55f + std::sin(v.phase2) * 0.25f) * env;
            break;
        }
        case SoundId::ZOMBIE_POP: {
            float freq = lerpf(280.0f, 85.0f, t) * v.pitch;
            v.phase += freq * TWO_PI * dt;
            s = (std::sin(v.phase) * 0.45f + fastNoise() * 0.3f) * (env * env);
            break;
        }
        case SoundId::BOSS_ROAR: {
            float freq = lerpf(110.0f, 44.0f, t) * (1.0f + 0.14f * std::sin(v.time * 38.0f));
            v.phase += freq * TWO_PI * dt;
            v.phase2 += freq * 1.49f * TWO_PI * dt;
            float raw = std::tanh((std::sin(v.phase) + std::sin(v.phase2) * 0.6f + fastNoise() * 0.45f) * 2.4f);
            s = raw * 0.75f * std::sin(t * PI);
            break;
        }
        case SoundId::ULTIMATE: {
            float freq = lerpf(160.0f, 1100.0f, std::min(1.0f, t * 1.6f));
            v.phase += freq * TWO_PI * dt;
            float n = fastNoise();
            v.lpState += 0.16f * (n - v.lpState);
            s = (std::sin(v.phase) * 0.5f + v.lpState * 0.9f) * std::sin(t * PI);
            break;
        }
        case SoundId::ACHIEVEMENT: {
            static constexpr float notes[4] = {523.25f, 659.25f, 783.99f, 1046.50f};
            int ni = std::min(3, static_cast<int>(t * 4.0f));
            v.phase += notes[ni] * TWO_PI * dt;
            v.phase2 += notes[ni] * 0.5f * TWO_PI * dt;
            s = (std::sin(v.phase) * 0.5f + std::sin(v.phase2) * 0.3f) * std::pow(env, 0.7f);
            break;
        }
        case SoundId::CRATE_OPEN: {
            float freq = t < 0.45f ? 392.0f : 587.33f;
            v.phase += freq * TWO_PI * dt;
            s = std::sin(v.phase) * 0.5f * env;
            break;
        }
        case SoundId::VICTORY: {
            static constexpr float notes[5] = {523.25f, 659.25f, 783.99f, 1046.5f, 1318.5f};
            int ni = std::min(4, static_cast<int>(t * 5.0f));
            v.phase += notes[ni] * TWO_PI * dt;
            s = std::sin(v.phase) * 0.55f * (1.0f - t * 0.6f);
            break;
        }
        case SoundId::DEFEAT: {
            static constexpr float notes[3] = {293.66f, 246.94f, 174.61f};
            int ni = std::min(2, static_cast<int>(t * 3.0f));
            v.phase += notes[ni] * TWO_PI * dt;
            s = std::tanh(std::sin(v.phase) * 1.8f) * 0.45f * env;
            break;
        }
    }

    return s * v.volume;
}

float AudioEngine::evalMusic(float dt) {
    if (!musicEnabled_.load(std::memory_order_relaxed)) return 0.0f;

    bool combat = inCombat_.load(std::memory_order_relaxed);
    float inten = intensity_.load(std::memory_order_relaxed);
    float bpm = combat ? lerpf(126.0f, 146.0f, inten) : 96.0f;
    double stepDur = 60.0 / (bpm * 4.0); // 16th-note grid

    musicClock_ += dt;
    int step = static_cast<int>(musicClock_ / stepDur) % 32;
    float stepFrac = static_cast<float>(std::fmod(musicClock_, stepDur) / stepDur);

    // Dark heroic D-minor action bassline (D2, D2, F2, G2, A2, G2, F2, C2)
    static constexpr float bassScale[8] = {
        73.42f, 73.42f, 87.31f, 98.00f, 110.00f, 98.00f, 87.31f, 65.41f
    };
    float bassFreq = bassScale[(step / 4) % 8];
    if (combat && (step % 2 == 1)) bassFreq *= 1.0f;

    musicBassPhase_ += bassFreq * TWO_PI * dt;
    if (musicBassPhase_ > TWO_PI) musicBassPhase_ -= TWO_PI;

    float bassSaw = (musicBassPhase_ / PI) - 1.0f;
    float bassEnv = std::exp(-stepFrac * (combat ? 4.5f : 2.2f));
    musicLp_ += (combat ? 0.14f : 0.07f) * (bassSaw - musicLp_);
    float mix = musicLp_ * bassEnv * (combat ? 0.14f : 0.09f);

    // Kick on 0, 4, 8, 12...
    if (combat && (step % 4 == 0)) {
        float kickFreq = lerpf(125.0f, 38.0f, std::min(1.0f, stepFrac * 2.5f));
        float kickEnv = std::exp(-stepFrac * 9.0f);
        mix += std::sin(stepFrac * kickFreq * 0.25f) * kickEnv * 0.16f;
    }

    // Crisp hi-hat on off-beats when intense
    if (combat && (step % 2 == 1)) {
        float hhEnv = std::exp(-stepFrac * 18.0f);
        mix += fastNoise() * hhEnv * (0.03f + 0.03f * inten);
    }

    // Heroic tension synth arpeggio during heavy hordes/bosses
    if (combat && inten > 0.25f) {
        static constexpr float arpNotes[8] = {
            293.66f, 349.23f, 440.00f, 523.25f, 587.33f, 523.25f, 440.00f, 349.23f
        };
        float leadFreq = arpNotes[step % 8];
        musicLeadPhase_ += leadFreq * TWO_PI * dt;
        if (musicLeadPhase_ > TWO_PI) musicLeadPhase_ -= TWO_PI;
        float leadEnv = std::exp(-stepFrac * 5.0f);
        mix += std::sin(musicLeadPhase_) * leadEnv * 0.06f * inten;
    } else if (!combat) {
        // Subtle moody pad in menu
        musicPadPhase_ += 146.83f * TWO_PI * dt;
        if (musicPadPhase_ > TWO_PI) musicPadPhase_ -= TWO_PI;
        mix += std::sin(musicPadPhase_) * 0.045f;
    }

    return mix;
}

void AudioEngine::renderAudio(float* output, int32_t numFrames) {
    const float dt = 1.0f / sampleRate_;
    std::lock_guard<std::mutex> lock(voiceMutex_);

    for (int32_t f = 0; f < numFrames; ++f) {
        globalTime_ += dt;
        float sample = evalMusic(dt);

        for (int i = 0; i < MAX_VOICES; ++i) {
            if (voices_[i].active) {
                sample += evalVoice(voices_[i], dt) * 0.26f;
            }
        }

        // Soft limiter prevents any digital clipping even during nuclear chaos
        sample = std::tanh(sample * 1.15f);
        output[f * 2 + 0] = sample;
        output[f * 2 + 1] = sample;
    }
}

} // namespace hz
