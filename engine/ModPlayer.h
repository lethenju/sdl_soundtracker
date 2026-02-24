/**
 * @file ModPlayer.h
 * @brief Sample-based ProTracker MOD player using SDL audio.
 *
 * ModPlayer drives real-time playback of a parsed ModFile using ProTracker's
 * tick-based sequencer and Amiga-style sample mixing:
 *
 *   Sequencer  →  per-row note/effect init  →  per-tick effect processing
 *              →  linear-interpolated sample read  →  volume mix  →  SDL output
 *
 * Key concepts:
 *  - Period: Amiga hardware timer reload value. Lower period = higher pitch.
 *    Frequency (Hz) = PAL_CLOCK / period  (PAL_CLOCK = 3,546,895 Hz).
 *  - Step: advance through sample data per output sample.
 *    step = sampleFrequency / outputRate = PAL_CLOCK / (period × 44100).
 *  - ProTracker timing: samplesPerTick = 44100 × 2.5 / BPM.
 *    Default 125 BPM, speed 6: each row ≈ 0.12 s (882 × 6 = 5292 samples).
 *
 * Thread safety: The SDL audio callback runs on a dedicated audio thread.
 * Call lock() / unlock() before modifying any player state from the UI thread.
 *
 * ModPlayer owns its own SDL audio device, independent of TrackerAudio.
 */

#pragma once

#include "tracker/mod/ModTypes.h"

#include <SDL2/SDL.h>
#include <array>
#include <cstdint>

class ModPlayer {
public:
    /// @brief Open an SDL audio device (44100 Hz, float32, mono).
    [[nodiscard]] bool init();

    /// @brief Close the audio device and free all resources.
    void shutdown();

    /**
     * @brief Attach a parsed MOD file for playback.
     *
     * Non-owning: the ModFile must outlive the player.
     * Call with audio locked if the player is already running.
     */
    void load(const mod::ModFile* mod);

    // --- Transport controls (lock/unlock internally) ---
    void play();
    void stop();

    /**
     * @brief Seek to a specific position in the song.
     * @param orderPos Position in the order table (0-based).
     * @param row      Row within that pattern (0-63).
     */
    void setPosition(int orderPos, int row);

    // --- State queries (safe from the UI thread) ---
    [[nodiscard]] int  currentOrderPos() const noexcept { return m_seq.orderPos; }
    [[nodiscard]] int  currentRow()      const noexcept { return m_seq.row; }
    [[nodiscard]] bool isPlaying()       const noexcept { return m_seq.playing; }

    /// @brief Lock the SDL audio device before mutating state from the UI thread.
    void lock();

    /// @brief Unlock the SDL audio device.
    void unlock();

private:
    static constexpr int kMaxChannels = 8;  ///< Supports up to 8-channel MODs

    // =========================================================================
    // ChannelState — per-channel sample playback and effect processing
    // =========================================================================

    struct ChannelState {
        // --- Playback ---
        const mod::ModSample* sample     = nullptr; ///< Currently loaded sample (non-owning)
        float    samplePos   = 0.0f;  ///< Fractional playback position (byte index)
        float    sampleStep  = 0.0f;  ///< Bytes to advance per output sample
        uint8_t  volume      = 0;     ///< Current volume [0, 64]
        uint16_t period      = 0;     ///< Current Amiga period
        uint16_t basePeriod  = 0;     ///< Period before vibrato/arpeggio modulation
        int      lastSampleIdx = 0;   ///< Last sample slot index (for rows with no sample column)
        bool     active      = false; ///< True if this channel is producing sound

        // --- Tone portamento (3xx / 5xy) ---
        uint16_t targetPeriod = 0;    ///< Target period for portamento
        uint8_t  portaSpeed   = 0;    ///< Period delta per tick

        // --- Volume slide (Axy / 5xy / 6xy) ---
        uint8_t  volSlideParam = 0;   ///< Hi nibble = up rate, lo nibble = down rate

        // --- Vibrato (4xy / 6xy) ---
        uint8_t  vibratoSpeed = 0;    ///< LFO advance per tick [0-15]
        uint8_t  vibratoDepth = 0;    ///< LFO amplitude units [0-15]
        uint8_t  vibratoPhase = 0;    ///< LFO phase accumulator [0-63]

        // --- Arpeggio (0xy) ---
        uint8_t  arpParam = 0;        ///< xy byte: semitone offsets
        int      arpStep  = 0;        ///< Current arpeggio step (0, 1, 2)

        // --- Sample offset (9xx) ---
        uint16_t sampleOffset = 0;    ///< Start offset in words; consumed on trigger

        // --- Note cut / retrigger (ECx, E9x) ---
        uint8_t  cutTick       = 0;   ///< Tick at which to silence (0 = disabled)
        uint8_t  retrigInterval = 0;  ///< Retrigger every N ticks (0 = disabled)

        /// @brief Generate one output sample (linear interpolation + volume).
        [[nodiscard]] float generateSample();

        /**
         * @brief Trigger a new note.
         * @param smp    New sample to load (nullptr = keep current).
         * @param period Amiga period for pitch.
         * @param vol    Volume [0,64]; 0xFF = inherit current volume.
         */
        void trigger(const mod::ModSample* smp, uint16_t period, uint8_t vol);

        /// @brief Recompute sampleStep from the current period value.
        void updateStep() noexcept;

        /// @brief Initialise effect state at row start (tick 0).
        void initEffect(uint8_t effect, uint8_t param);

        /// @brief Apply per-tick effect modulation (tick ≥ 1).
        void processEffect(uint8_t effect, uint8_t param, int tick, int speed);
    };

    // =========================================================================
    // Sequencer — tick / row / order counter
    // =========================================================================

    struct Sequencer {
        const mod::ModFile* mod = nullptr;

        bool  playing     = false;
        int   orderPos    = 0;
        int   row         = 0;
        int   tick        = 0;
        int   speed       = 6;    ///< Ticks per row
        int   bpm         = 125;  ///< Tempo
        float tickAccum   = 0.0f; ///< Sample count toward the next tick

        // Pending pattern break / jump targets (effects Bxx / Dxy)
        int nextOrderPos  = -1;   ///< -1 = no pending jump
        int nextRow       = 0;

        [[nodiscard]] float samplesPerTick() const noexcept {
            return 44100.0f * 2.5f / static_cast<float>(bpm);
        }

        /// @brief Advance by one output sample; returns true when a new tick fires.
        [[nodiscard]] bool advanceSample() noexcept;
    };

    // =========================================================================
    // Audio pipeline
    // =========================================================================

    static void audioCallback(void* userdata, Uint8* stream, int len);

    void renderAudio(float* output, int frames);

    /// @brief Advance to the next row (handles order wrap and pattern breaks).
    void advanceRow();

    /// @brief Read the current row, trigger notes, and arm effect state (tick 0).
    void processRow();

    /// @brief Apply ongoing effect modulation for tick ≥ 1.
    void processTick();

    // =========================================================================
    // Member data
    // =========================================================================

    std::array<ChannelState, kMaxChannels> m_channels;
    Sequencer         m_seq;
    SDL_AudioDeviceID m_device = 0;
};
