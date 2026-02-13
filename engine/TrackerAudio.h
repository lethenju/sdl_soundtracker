/**
 * @file TrackerAudio.h
 * @brief Real-time tracker audio engine with pattern sequencer and 4-channel synthesis.
 *
 * This is the heart of the tracker — a real-time audio engine that runs on
 * SDL's audio callback thread at 44100 Hz. It consists of three layers:
 *
 * 1. **Sequencer**: Steps through pattern rows using a tick-based clock.
 *    ProTracker timing: each tick = (2.5 / BPM) seconds. Speed defines how
 *    many ticks per row. At the default speed=6 and BPM=125, one row takes
 *    6 * (2.5/125) = 0.12 seconds, yielding ~8.33 rows/second.
 *
 * 2. **ChannelState**: Per-channel real-time oscillator with ADSR envelope.
 *    Generates waveform samples (sine, square, saw, triangle, noise) and
 *    applies amplitude shaping. Also processes per-tick effects (portamento,
 *    vibrato, arpeggio).
 *
 * 3. **Mixer**: Sums all 4 channels into the output buffer with clamping.
 *
 * Thread safety model:
 * The audio callback reads Song data on the audio thread. When the UI thread
 * modifies Song data, it must call lock()/unlock() (which wrap SDL_LockAudioDevice).
 * This is the same pattern used by the original Audio.cpp.
 */

#pragma once

#include "tracker/Types.h"
#include <SDL2/SDL.h>
#include <cstdint>
#include <numbers>

/**
 * @brief Real-time tracker audio engine.
 *
 * Owns the SDL audio device and drives pattern playback through the
 * Sequencer → ChannelState → Mixer pipeline.
 */
class TrackerAudio {
public:
    /// @brief Initialize the SDL audio device (44100 Hz, float32, mono).
    [[nodiscard]] bool init();

    /// @brief Close the audio device and release resources.
    void shutdown();

    /**
     * @brief Attach a song for playback.
     *
     * The song pointer is stored and read by the audio callback.
     * The caller must ensure the Song outlives the TrackerAudio instance.
     * Must be called with audio locked or before init().
     */
    void setSong(const tracker::Song* song);

    // --- Transport controls ---
    // All methods lock the audio device internally for thread safety.

    /// @brief Start playback from the current position.
    void play();

    /// @brief Stop playback and silence all channels.
    void stop();

    /**
     * @brief Jump to a specific position in the song.
     * @param orderPos Position in the song order list.
     * @param row      Row within the pattern at that position.
     */
    void setPosition(int orderPos, int row);

    // --- Playback state queries (safe to call from UI thread) ---

    [[nodiscard]] int  currentOrderPos() const { return m_sequencer.orderPos; }
    [[nodiscard]] int  currentRow()      const { return m_sequencer.row; }
    [[nodiscard]] bool isPlaying()       const { return m_sequencer.playing; }

    /**
     * @brief Play a single note immediately for preview (e.g. when editing).
     *
     * Uses a dedicated preview channel that doesn't interfere with the
     * 4 pattern playback channels.
     */
    void previewNote(tracker::Note note, int instrumentIndex);

    /// @brief Stop the preview note.
    void stopPreview();

    /// @brief Lock the audio device (call before modifying Song data from UI).
    void lock();

    /// @brief Unlock the audio device.
    void unlock();

private:
    static constexpr int kSampleRate = 44100;
    static constexpr int kChannels   = 4;  ///< ProTracker = 4 channels

    // =========================================================================
    // ChannelState — per-channel real-time synthesizer
    // =========================================================================

    /**
     * @brief Per-channel synthesizer state.
     *
     * Each channel maintains an oscillator (phase + frequency), an ADSR
     * envelope state machine, and effect processing state. The oscillator
     * generates raw waveform samples; the envelope shapes the amplitude;
     * effects modulate frequency/volume per tick.
     */
    struct ChannelState {
        bool     active    = false;    ///< Whether this channel is producing sound
        float    frequency = 0.0f;     ///< Current oscillator frequency in Hz
        float    phase     = 0.0f;     ///< Oscillator phase accumulator [0, 2*pi)
        float    volume    = 1.0f;     ///< Current volume level [0, 1]
        tracker::Waveform waveform = tracker::Waveform::Square;

        // --- ADSR envelope state machine ---
        enum class EnvStage { Attack, Decay, Sustain, Release, Off };
        EnvStage envStage = EnvStage::Off;
        float    envLevel = 0.0f;      ///< Current envelope amplitude [0, 1]
        float    envTime  = 0.0f;      ///< Time spent in current envelope stage
        tracker::Envelope envelope{};  ///< The envelope parameters from the instrument

        // --- Effect state ---
        float    targetFreq   = 0.0f;  ///< For tone portamento (effect 3xx)
        float    portaSpeed   = 0.0f;  ///< Portamento speed
        float    vibratoPhase = 0.0f;  ///< Vibrato LFO phase
        float    vibratoDepth = 0.0f;  ///< Vibrato depth in Hz
        float    vibratoSpeed = 0.0f;  ///< Vibrato LFO speed
        float    baseFreq     = 0.0f;  ///< Base frequency before effects
        uint8_t  arpParam     = 0;     ///< Arpeggio xy parameter
        int      arpTick      = 0;     ///< Which arpeggio step we're on (0, 1, or 2)

        /// Noise LFSR state for noise waveform generation.
        uint32_t noiseLfsr = 0xACE1;

        /**
         * @brief Generate one audio sample from this channel.
         *
         * Computes the oscillator output based on the current waveform type,
         * multiplied by the envelope level and volume. Also advances the
         * phase accumulator and envelope state by one sample period.
         *
         * @return The sample value, typically in [-1, 1].
         */
        [[nodiscard]] float generateSample();

        /**
         * @brief Trigger a new note on this channel.
         *
         * Resets the oscillator phase, sets the frequency, copies the
         * instrument's envelope parameters, and starts the attack stage.
         *
         * @param freq Frequency in Hz for the new note.
         * @param inst Instrument whose waveform and envelope to use.
         */
        void triggerNote(float freq, const tracker::Instrument& inst);

        /// @brief Begin the release stage of the ADSR envelope (note-off).
        void releaseNote();

        /**
         * @brief Process an effect command for one tick.
         *
         * Called once per tick by the sequencer. On tick 0 (the row tick),
         * some effects initialize; on subsequent ticks, they modulate.
         *
         * @param fx   The effect command.
         * @param tick The current tick within the row (0 = row tick).
         */
        void processEffect(const tracker::Effect& fx, int tick);

    private:
        /// @brief Advance the ADSR envelope by one sample period (1/44100 s).
        void advanceEnvelope();
    };

    // =========================================================================
    // Sequencer — tick/row/order advancement
    // =========================================================================

    /**
     * @brief Pattern playback sequencer.
     *
     * Drives the timing of pattern playback using ProTracker's tick-based
     * clock. The sequencer counts samples to determine when ticks occur,
     * and counts ticks to determine when rows advance.
     *
     * ProTracker timing formula:
     *   samplesPerTick = sampleRate * 2.5 / BPM
     *
     * At 125 BPM: 44100 * 2.5 / 125 = 882 samples per tick.
     * At speed 6: each row = 6 ticks = 5292 samples = ~0.12 seconds.
     */
    struct Sequencer {
        const tracker::Song* song = nullptr;
        bool  playing   = false;
        int   orderPos  = 0;    ///< Current position in the song order list
        int   row       = 0;    ///< Current row in the current pattern
        int   tick      = 0;    ///< Current tick within the current row
        int   speed     = 6;    ///< Ticks per row (Fxx where xx < 0x20)
        int   bpm       = 125;  ///< Tempo in BPM (Fxx where xx >= 0x20)
        float tickAccum = 0.0f; ///< Sample accumulator for tick timing

        /// @brief Compute samples per tick using ProTracker CIA timer formula.
        [[nodiscard]] float samplesPerTick() const {
            return static_cast<float>(kSampleRate) * 2.5f
                   / static_cast<float>(bpm);
        }

        /**
         * @brief Advance by one sample.
         * @return True if a new tick just occurred.
         */
        bool advanceSample();

        /**
         * @brief Advance by one tick.
         * @return True if a new row was reached (tick wrapped to 0).
         */
        bool advanceTick();
    };

    // =========================================================================
    // Member data
    // =========================================================================

    ChannelState m_channels[kChannels];   ///< The 4 pattern playback channels
    ChannelState m_previewChannel;        ///< Dedicated channel for note preview
    Sequencer    m_sequencer;             ///< The pattern sequencer
    SDL_AudioDeviceID m_device = 0;       ///< SDL audio device handle

    // =========================================================================
    // Audio callback
    // =========================================================================

    /// @brief SDL audio callback (static, casts userdata to this).
    static void audioCallback(void* userdata, Uint8* stream, int len);

    /**
     * @brief Render audio for the given number of frames.
     *
     * Called from the audio callback. For each sample frame:
     * 1. Advance the sequencer (may trigger new ticks/rows)
     * 2. On new rows, read pattern data and trigger notes
     * 3. Generate samples from all channels and the preview channel
     * 4. Sum and clamp to [-1, 1]
     *
     * @param output Pointer to the output buffer (float32 mono).
     * @param frames Number of sample frames to render.
     */
    void renderAudio(float* output, int frames);

    /**
     * @brief Process a new row: read cells from the pattern and trigger events.
     *
     * Called when the sequencer advances to a new row. For each channel,
     * reads the Cell from the current pattern and:
     * - Triggers a new note if one is present
     * - Changes instrument if specified
     * - Sets volume if specified
     * - Initializes effect processing
     */
    void processRow();
};
