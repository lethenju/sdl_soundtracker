#pragma once

#include <SDL2/SDL.h>
#include <cmath>
#include <vector>
#include <functional>

// Procedural audio system — no external files needed
class Audio {
public:
    bool init();
    void shutdown();

    // Procedural sound triggers
    void playJump();
    void playDoubleJump();
    void playCoin();
    void playDeath();
    void playWin();
    void playBleep();          // dialogue bleep
    void playBossHit();
    void playBossAppear();

private:
    struct Sound {
        std::vector<float> samples;
        int position = 0;
        bool playing = false;
        float volume = 0.5f;
    };

    static constexpr int SAMPLE_RATE = 44100;
    static constexpr int MAX_SOUNDS  = 8;

    Sound m_sounds[MAX_SOUNDS];
    SDL_AudioDeviceID m_device = 0;

    static void audioCallback(void* userdata, Uint8* stream, int len);
    void mixAudio(float* output, int frames);

    // Generators
    std::vector<float> generateTone(float freqStart, float freqEnd, float duration,
                                     float volume = 0.3f, bool square = false);
    std::vector<float> generateNoise(float duration, float volume = 0.2f);
    std::vector<float> generateArpeggio(const std::vector<float>& freqs,
                                         float noteLen, float volume = 0.3f);

    void playSound(std::vector<float>&& samples, float volume = 0.5f);
};
