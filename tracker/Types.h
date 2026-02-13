/**
 * @file Types.h
 * @brief Core data types for the ProTracker-style sound tracker.
 *
 * Defines the fundamental building blocks that every tracker component uses:
 * musical notes, pattern cells, instruments with ADSR envelopes, waveform
 * types, effect commands, and the top-level Song structure.
 *
 * Design rationale:
 * - All types are plain value types with defaulted special members, making
 *   them trivially copyable and movable. This matters because the audio
 *   thread reads Song data while the UI thread writes to it — value
 *   semantics keep the mental model simple.
 * - constexpr is used wherever possible so that note frequency tables,
 *   display strings, and default values are computed at compile time and
 *   live in read-only memory (.rodata).
 * - Sizes match ProTracker conventions: 64 rows per pattern, 4 channels,
 *   31 instruments, 128 patterns max, 128 order positions max.
 */

#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace tracker {

// ============================================================================
// Waveform
// ============================================================================

/**
 * @brief Waveform shapes available for instrument synthesis.
 *
 * Each waveform produces a distinct timbre. The oscillator in the audio
 * engine uses this to select the sample generation algorithm.
 */
enum class Waveform : uint8_t {
    Sine,       ///< Pure sine wave — smooth, mellow tone
    Square,     ///< Square wave (50% duty) — rich in odd harmonics, classic chiptune
    Sawtooth,   ///< Sawtooth wave — bright, buzzy, all harmonics present
    Triangle,   ///< Triangle wave — softer than square, odd harmonics only but weaker
    Noise,      ///< White noise — LFSR-based, for percussion and effects
    Count       ///< Sentinel — number of waveform types
};

/// Display names for each waveform type (indexed by enum value).
inline constexpr std::array<const char*, 5> kWaveformNames = {
    "Sine", "Square", "Sawtooth", "Triangle", "Noise"
};

// ============================================================================
// Notes
// ============================================================================

/**
 * @brief Chromatic note names within one octave.
 *
 * NoteOff signals "stop playing" (shown as "===" in ProTracker).
 * Empty means "no note event in this cell" (shown as "...").
 */
enum class NoteName : uint8_t {
    C = 0, Cs, D, Ds, E, F, Fs, G, Gs, A, As, B,
    NoteOff,  ///< Stop the current note on this channel
    Empty     ///< No note event — channel continues whatever it was doing
};

/**
 * @brief A musical note: name + octave.
 *
 * Octave range 0-7 covers the full audible spectrum. Middle C is C-4
 * (MIDI note 60). The octave field is meaningless for NoteOff and Empty.
 */
struct Note {
    NoteName name   = NoteName::Empty;
    uint8_t  octave = 4;

    /// @brief True if this cell has no note event.
    [[nodiscard]] constexpr bool isEmpty() const noexcept {
        return name == NoteName::Empty;
    }

    /// @brief True if this is a note-off command.
    [[nodiscard]] constexpr bool isNoteOff() const noexcept {
        return name == NoteName::NoteOff;
    }

    /// @brief True if this is an actual pitched note (not empty or note-off).
    [[nodiscard]] constexpr bool isNote() const noexcept {
        return !isEmpty() && !isNoteOff();
    }

    /**
     * @brief Convert to MIDI note number.
     *
     * Uses the standard mapping where C-4 = 60 (middle C).
     * Formula: midi = noteName + (octave + 1) * 12
     *
     * @return MIDI note number in range [0, 127].
     */
    [[nodiscard]] constexpr int toMidi() const noexcept {
        return static_cast<int>(name) + (octave + 1) * 12;
    }

    /// C++20 defaulted equality — compares both name and octave.
    bool operator==(const Note&) const = default;
};

/// Display strings for note names (indexed by NoteName enum value).
/// Includes sharp notes as '#' and natural notes with '-' padding.
inline constexpr std::array<const char*, 14> kNoteStrings = {
    "C-", "C#", "D-", "D#", "E-", "F-", "F#",
    "G-", "G#", "A-", "A#", "B-",
    "===",  // NoteOff
    "..."   // Empty
};

/**
 * @brief Note frequency lookup table (equal temperament, A4=440Hz).
 *
 * Indexed by MIDI note number 0-127. Generated once at program startup
 * using a self-invoking lambda. The formula is:
 *   frequency = 440 * 2^((midiNote - 69) / 12)
 *
 * where MIDI note 69 = A4 = 440 Hz.
 *
 * Note: We use `const` rather than `constexpr` because std::pow is not
 * constexpr in all standard library implementations (notably Apple Clang).
 * The table is still computed once at startup and placed in read-only memory.
 */
inline const auto kNoteFrequencies = [] {
    std::array<float, 128> table{};
    for (int i = 0; i < 128; ++i) {
        // Use double precision for the power calculation, then narrow to float.
        // This avoids accumulated floating-point error in the table.
        table[i] = static_cast<float>(440.0 * std::pow(2.0, (i - 69) / 12.0));
    }
    return table;
}();

// ============================================================================
// Effects
// ============================================================================

/**
 * @brief ProTracker effect command types.
 *
 * A subset of the original ProTracker effects. Each effect is a single
 * hex digit (0-F) with a one-byte parameter. Effects are processed once
 * per tick by the audio engine.
 *
 * Note: Arpeggio and None share value 0x00. When the parameter is 0,
 * it's "no effect". When non-zero, it's arpeggio.
 */
enum class EffectType : uint8_t {
    None         = 0x00,  ///< No effect (or arpeggio when param != 0)
    Arpeggio     = 0x00,  ///< 0xy — cycle note, note+x, note+y semitones
    SlideUp      = 0x01,  ///< 1xx — slide pitch up by xx units per tick
    SlideDown    = 0x02,  ///< 2xx — slide pitch down by xx units per tick
    TonePorta    = 0x03,  ///< 3xx — slide toward target note at speed xx
    Vibrato      = 0x04,  ///< 4xy — vibrato with speed x, depth y
    SetVolume    = 0x0C,  ///< Cxx — set channel volume to xx (0-64)
    SetSpeed     = 0x0F,  ///< Fxx — if xx < 0x20: set speed, else set BPM
};

/**
 * @brief An effect command with its parameter byte.
 *
 * Displayed in ProTracker as three hex digits: "CMD PARAM_HI PARAM_LO"
 * e.g. "C40" means SetVolume with parameter 0x40 = 64.
 */
struct Effect {
    EffectType type  = EffectType::None;
    uint8_t    param = 0x00;
};

// ============================================================================
// ADSR Envelope
// ============================================================================

/**
 * @brief ADSR (Attack-Decay-Sustain-Release) amplitude envelope.
 *
 * Shapes the volume of a note over time:
 * 1. Attack:  ramp from 0 to 1.0 over 'attack' seconds
 * 2. Decay:   ramp from 1.0 to 'sustain' level over 'decay' seconds
 * 3. Sustain: hold at 'sustain' level indefinitely (until note-off)
 * 4. Release: ramp from current level to 0 over 'release' seconds
 *
 * The audio engine processes this per-sample in the ChannelState.
 */
struct Envelope {
    float attack  = 0.01f;   ///< Attack time in seconds (fast default)
    float decay   = 0.1f;    ///< Decay time in seconds
    float sustain = 0.7f;    ///< Sustain level [0.0, 1.0]
    float release = 0.2f;    ///< Release time in seconds
};

// ============================================================================
// Instrument
// ============================================================================

/**
 * @brief Instrument definition: waveform + envelope + tuning.
 *
 * ProTracker supports 31 instruments (1-indexed; index 0 is unused).
 * Each instrument defines how a note sounds — the waveform shape,
 * the amplitude envelope, base volume, and fine tuning.
 */
struct Instrument {
    Waveform  waveform = Waveform::Square;  ///< Default to square for that classic tracker sound
    Envelope  envelope = {};                 ///< ADSR envelope
    float     volume   = 0.8f;              ///< Master volume for this instrument [0.0, 1.0]
    int8_t    fineTune = 0;                 ///< Fine tuning in 1/8 semitones [-8, +7]
    char      name[23] = "New Instrument";  ///< Display name (22 chars + null, ProTracker convention)

    /// ProTracker had 31 instruments (numbered 1-31).
    static constexpr int kMaxInstruments = 31;
};

// ============================================================================
// Pattern Cell
// ============================================================================

/**
 * @brief One cell in the pattern grid.
 *
 * Each cell represents one "event" at a specific row and channel.
 * It can trigger a note, change instrument, set volume, and apply an effect.
 * All fields are optional — an empty cell (all defaults) means "do nothing,
 * let the channel continue what it was doing".
 *
 * ProTracker display format: "C-4 01 40 C40"
 *   note instrument volume effect
 */
struct Cell {
    Note    note       = {};      ///< Note to trigger (Empty = no change)
    uint8_t instrument = 0;       ///< 0 = no instrument change, 1-31 = set instrument
    uint8_t volume     = 0xFF;    ///< 0xFF = no volume change, 0-64 = set volume
    Effect  effect     = {};      ///< Effect command (None = no effect)
};

// ============================================================================
// Pattern
// ============================================================================

/**
 * @brief A pattern: 64 rows x 4 channels of cells.
 *
 * Patterns are the core musical data structure. Each row is played
 * sequentially by the sequencer at a rate determined by speed and BPM.
 * ProTracker uses 64 rows per pattern and 4 channels.
 */
struct Pattern {
    static constexpr int kRows     = 64;  ///< Rows per pattern (ProTracker standard)
    static constexpr int kChannels = 4;   ///< Channels per pattern (ProTracker = 4)

    /// 2D array: [row][channel]. Outer index is row, inner is channel.
    std::array<std::array<Cell, kChannels>, kRows> cells = {};

    /// @brief Access a cell by row and channel.
    [[nodiscard]] Cell&       at(int row, int channel)       { return cells[row][channel]; }
    [[nodiscard]] const Cell& at(int row, int channel) const { return cells[row][channel]; }
};

// ============================================================================
// Song
// ============================================================================

/**
 * @brief Top-level song structure: patterns + instruments + play order.
 *
 * A song is a collection of patterns arranged in a specific order.
 * The order list defines which pattern plays at each position in the song.
 * This allows patterns to be reused (e.g., a chorus pattern can appear
 * multiple times in the order list).
 *
 * ProTracker limits:
 * - 128 patterns max
 * - 128 order positions max
 * - 31 instruments (1-indexed)
 * - Default speed: 6 ticks per row
 * - Default BPM: 125
 */
struct Song {
    static constexpr int kMaxPatterns    = 128;  ///< Maximum number of unique patterns
    static constexpr int kMaxOrderLength = 128;  ///< Maximum positions in song order

    /// All patterns in the song. Indexed by pattern number.
    std::array<Pattern, kMaxPatterns> patterns = {};

    /// Song order: sequence of pattern indices defining playback order.
    /// order[0] is the first pattern played, order[1] the second, etc.
    std::array<uint8_t, kMaxOrderLength> order = {};

    int orderLength  = 1;   ///< Number of active entries in the order list
    int patternCount = 1;   ///< Number of defined patterns

    /// Instrument bank. Index 0 is unused (ProTracker convention: 1-based).
    std::array<Instrument, Instrument::kMaxInstruments + 1> instruments = {};

    char title[21] = "Untitled";  ///< Song title (20 chars + null, ProTracker convention)
    int  speed     = 6;           ///< Ticks per row (ProTracker default)
    int  bpm       = 125;         ///< Tempo in BPM (ProTracker default)
};

}  // namespace tracker
