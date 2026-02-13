#include "engine/Audio.h"
#include <cstring>
#include <algorithm>

bool Audio::init() {
    SDL_AudioSpec want{}, have{};
    want.freq = SAMPLE_RATE;
    want.format = AUDIO_F32SYS;
    want.channels = 1;
    want.samples = 1024;
    want.callback = audioCallback;
    want.userdata = this;

    m_device = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (m_device == 0) {
        std::string myError = std::string(SDL_GetError());
        return false;
    }

    SDL_PauseAudioDevice(m_device, 0);
    return true;
}

void Audio::shutdown() {
    if (m_device) {
        SDL_CloseAudioDevice(m_device);
        m_device = 0;
    }
}

void Audio::audioCallback(void* userdata, Uint8* stream, int len) {
    auto* audio = static_cast<Audio*>(userdata);
    int frames = len / sizeof(float);
    auto* output = reinterpret_cast<float*>(stream);
    std::memset(output, 0, len);
    audio->mixAudio(output, frames);
}

void Audio::mixAudio(float* output, int frames) {
    for (auto& s : m_sounds) {
        if (!s.playing) continue;
        int remaining = static_cast<int>(s.samples.size()) - s.position;
        int toWrite = std::min(frames, remaining);
        for (int i = 0; i < toWrite; i++) {
            output[i] += s.samples[s.position + i] * s.volume;
        }
        s.position += toWrite;
        if (s.position >= static_cast<int>(s.samples.size())) {
            s.playing = false;
        }
    }
    // Clamp
    for (int i = 0; i < frames; i++) {
        output[i] = std::max(-1.0f, std::min(1.0f, output[i]));
    }
}

std::vector<float> Audio::generateTone(float freqStart, float freqEnd,
                                        float duration, float volume, bool square) {
    int n = static_cast<int>(SAMPLE_RATE * duration);
    std::vector<float> buf(n);
    for (int i = 0; i < n; i++) {
        float t = static_cast<float>(i) / SAMPLE_RATE;
        float progress = static_cast<float>(i) / n;
        float freq = freqStart + (freqEnd - freqStart) * progress;
        float phase = 2.0f * M_PI * freq * t;
        float sample = square ? (std::sin(phase) > 0 ? 1.0f : -1.0f) : std::sin(phase);
        float envelope = 1.0f - progress; // fade out
        buf[i] = sample * volume * envelope;
    }
    return buf;
}

std::vector<float> Audio::generateNoise(float duration, float volume) {
    int n = static_cast<int>(SAMPLE_RATE * duration);
    std::vector<float> buf(n);
    for (int i = 0; i < n; i++) {
        float t = static_cast<float>(i) / n;
        float envelope = 1.0f - t;
        buf[i] = (static_cast<float>(rand()) / RAND_MAX * 2.0f - 1.0f) * volume * envelope;
    }
    return buf;
}

std::vector<float> Audio::generateArpeggio(const std::vector<float>& freqs,
                                            float noteLen, float volume) {
    std::vector<float> buf;
    for (float freq : freqs) {
        auto note = generateTone(freq, freq, noteLen, volume, true);
        buf.insert(buf.end(), note.begin(), note.end());
    }
    return buf;
}

void Audio::playSound(std::vector<float>&& samples, float volume) {
    SDL_LockAudioDevice(m_device);
    for (auto& s : m_sounds) {
        if (!s.playing) {
            s.samples = std::move(samples);
            s.position = 0;
            s.volume = volume;
            s.playing = true;
            break;
        }
    }
    SDL_UnlockAudioDevice(m_device);
}

void Audio::playJump() {
    playSound(generateTone(250, 500, 0.12f, 0.25f, true), 0.5f);
}

void Audio::playDoubleJump() {
    // Higher pitch ascending
    auto s = generateTone(400, 800, 0.1f, 0.2f, true);
    auto s2 = generateTone(600, 1000, 0.08f, 0.2f, true);
    s.insert(s.end(), s2.begin(), s2.end());
    playSound(std::move(s), 0.5f);
}

void Audio::playCoin() {
    playSound(generateArpeggio({880, 1100}, 0.06f, 0.2f), 0.6f);
}

void Audio::playDeath() {
    // Descending sad tone + noise
    auto tone = generateTone(400, 100, 0.4f, 0.3f, true);
    auto noise = generateNoise(0.2f, 0.15f);
    tone.insert(tone.end(), noise.begin(), noise.end());
    playSound(std::move(tone), 0.6f);
}

void Audio::playWin() {
    // Victory fanfare arpeggio
    playSound(generateArpeggio({523, 659, 784, 1047, 1047}, 0.1f, 0.25f), 0.7f);
}

void Audio::playBleep() {
    // Short chirpy bleep for dialogue
    playSound(generateTone(600, 700, 0.04f, 0.15f, true), 0.4f);
}

void Audio::playBossHit() {
    auto hit = generateNoise(0.08f, 0.3f);
    auto tone = generateTone(200, 80, 0.15f, 0.25f, true);
    hit.insert(hit.end(), tone.begin(), tone.end());
    playSound(std::move(hit), 0.6f);
}

void Audio::playBossAppear() {
    // Dramatic low rumble + ascending
    auto rumble = generateTone(60, 60, 0.3f, 0.3f, false);
    auto rise = generateTone(100, 400, 0.3f, 0.25f, true);
    rumble.insert(rumble.end(), rise.begin(), rise.end());
    playSound(std::move(rumble), 0.7f);
}
