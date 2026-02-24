/**
 * @file ModTypes.h
 * @brief Data types representing the contents of a ProTracker MOD file.
 *
 * These are pure value types: no I/O, no SDL, no logic beyond field access.
 * They form the hand-off boundary between the parser and the player.
 *
 * Design:
 * - All types use C++20 aggregate initialisation and defaulted members.
 * - Fixed-size arrays match ProTracker limits (31 samples, 128 order slots).
 * - Variable-length pattern data uses vectors to support extended formats
 *   (6CHN, 8CHN) without wasting memory for the common 4-channel case.
 *
 * MOD format constraints:
 * - 31 sample slots (1-indexed; slot 0 is intentionally unused)
 * - 64 rows per pattern
 * - Up to 128 positions in the order table
 * - 4 channels (standard M.K.) or up to 8 (FLT8 / 8CHN)
 */

#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace mod {

inline constexpr int kMaxSamples     = 31;   ///< Sample slots per file (ProTracker)
inline constexpr int kRowsPerPattern = 64;   ///< Rows per pattern (MOD constant)
inline constexpr int kMaxOrderLength = 128;  ///< Maximum order table entries

// ============================================================================
// ModSampleInfo — header metadata for one sample slot
// ============================================================================

/**
 * @brief Metadata for a single sample slot, read from the MOD file header.
 *
 * All length/offset fields are measured in "words" (2 bytes each).
 * An empty slot has length == 0.
 *
 * Loop region: a sample loops when loopLength > 1.
 * Loop byte range: [loopStart*2, (loopStart + loopLength)*2).
 */
struct ModSampleInfo {
    char     name[23]   = {};  ///< Sample name (22 ASCII chars + null terminator)
    uint16_t length     = 0;   ///< Sample length in words (0 = empty slot)
    int8_t   fineTune   = 0;   ///< Pitch offset in 1/8 semitone units [-8, +7]
    uint8_t  volume     = 0;   ///< Default playback volume [0, 64]
    uint16_t loopStart  = 0;   ///< Loop start offset in words
    uint16_t loopLength = 1;   ///< Loop region length in words (≤1 = no loop)

    /// @brief True if this slot contains audio data.
    [[nodiscard]] bool hasData()  const noexcept { return length > 0; }

    /// @brief True if the sample should loop during playback.
    [[nodiscard]] bool isLooped() const noexcept { return loopLength > 1; }

    /// @brief Total byte count of the audio data for this slot.
    [[nodiscard]] uint32_t byteCount() const noexcept {
        return static_cast<uint32_t>(length) * 2u;
    }
};

// ============================================================================
// ModSample — header info + raw PCM audio
// ============================================================================

/**
 * @brief One sample slot: its header metadata plus the raw 8-bit PCM data.
 *
 * Audio is stored as signed 8-bit integers. During playback each value is
 * normalised to [-1.0, +1.0] by dividing by 128.0f.
 */
struct ModSample {
    ModSampleInfo       info;  ///< Name, length, volume, loop info
    std::vector<int8_t> data;  ///< Raw 8-bit signed PCM audio bytes

    /// @brief True if this slot has non-empty audio data loaded.
    [[nodiscard]] bool hasData() const noexcept {
        return info.hasData() && !data.empty();
    }
};

// ============================================================================
// ModCell — one decoded cell (4 bytes in the binary file)
// ============================================================================

/**
 * @brief Decoded content of a single pattern cell.
 *
 * On-disk encoding (4 bytes):
 *   b[0] = (sample_hi_nibble << 4) | (period >> 8)
 *   b[1] =  period & 0xFF
 *   b[2] = (sample_lo_nibble << 4) | effect_nibble
 *   b[3] =  effectParam
 *
 * After decoding:
 *   sample      = (sample_hi_nibble << 4) | sample_lo_nibble  [0 = no change, 1-31]
 *   period      = 10-bit Amiga period value                   [0 = no note]
 *   effect      = lower nibble of b[2]                        [0x0-0xF]
 *   effectParam = b[3]
 */
struct ModCell {
    uint8_t  sample      = 0;  ///< Sample number (1-31); 0 = no change
    uint16_t period      = 0;  ///< Amiga period value; 0 = no note trigger
    uint8_t  effect      = 0;  ///< Effect number (0x0-0xF)
    uint8_t  effectParam = 0;  ///< Effect parameter byte

    [[nodiscard]] bool hasNote()   const noexcept { return period != 0; }
    [[nodiscard]] bool hasSample() const noexcept { return sample != 0; }
    [[nodiscard]] bool hasEffect() const noexcept {
        return effect != 0 || effectParam != 0;
    }
};

// ============================================================================
// ModPattern — 64 rows × N channels of cells
// ============================================================================

/**
 * @brief One pattern: kRowsPerPattern rows by channelCount channels.
 *
 * Stored as a flat row-major vector to support variable channel counts.
 * Access cell (row, ch) with: cells[row * channelCount + ch].
 */
struct ModPattern {
    uint8_t              channelCount = 4;
    std::vector<ModCell> cells;  ///< Flat row-major layout

    [[nodiscard]] const ModCell& at(int row, int ch) const {
        return cells[static_cast<size_t>(row) * channelCount + ch];
    }
    [[nodiscard]] ModCell& at(int row, int ch) {
        return cells[static_cast<size_t>(row) * channelCount + ch];
    }
};

// ============================================================================
// ModFile — the fully parsed MOD file
// ============================================================================

/**
 * @brief Complete in-memory representation of a parsed MOD file.
 *
 * Samples are 1-indexed (slot 0 is unused), following ProTracker convention.
 * The patterns vector holds every unique pattern referenced by the order table.
 */
struct ModFile {
    char    title[21]    = {};  ///< Song title (20 chars + null terminator)
    uint8_t channelCount = 4;   ///< Channels per row (4 for M.K., up to 8)
    uint8_t songLength   = 0;   ///< Number of active positions in the order table
    uint8_t restartPos   = 0;   ///< Order position to restart at after the last entry

    std::array<uint8_t, kMaxOrderLength>   order    = {};  ///< Pattern order table
    std::array<ModSample, kMaxSamples + 1> samples  = {};  ///< 1-indexed sample bank
    std::vector<ModPattern>                patterns;        ///< Unique patterns

    [[nodiscard]] int patternCount() const noexcept {
        return static_cast<int>(patterns.size());
    }
};

}  // namespace mod
