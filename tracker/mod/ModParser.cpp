/**
 * @file ModParser.cpp
 * @brief Implementation of ModParser.
 *
 * MOD binary layout (standard 4-channel ProTracker "M.K." format):
 *
 *   Offset   Size   Content
 *   ------   ----   -------
 *        0     20   Song title (null-padded ASCII)
 *       20  31×30   Sample info headers (30 bytes each)
 *      950      1   Song length (number of active order positions)
 *      951      1   Restart position (often 0x7F, ProTracker ignores it)
 *      952    128   Order table (each byte is a pattern index)
 *     1080      4   Format tag ("M.K.", "FLT8", "8CHN", …)
 *     1084   N×1024  Pattern data (N = highest pattern index + 1)
 *     1084+N×1024  …  Raw 8-bit signed PCM sample data (one block per sample)
 *
 * Each sample header (30 bytes at offset 20 + i×30):
 *   0-21   Sample name (22 ASCII chars, null-padded)
 *   22-23  Length in words (BE uint16; ×2 = byte count)
 *   24     Finetune nibble (signed 4-bit, stored in lower nibble)
 *   25     Volume (0-64)
 *   26-27  Loop start in words (BE uint16)
 *   28-29  Loop length in words (BE uint16; ≤1 = no loop)
 *
 * Each cell (4 bytes, row-major across channels):
 *   b[0]  = (sample_hi_nibble << 4) | (period >> 8)
 *   b[1]  = period & 0xFF
 *   b[2]  = (sample_lo_nibble << 4) | effect_nibble
 *   b[3]  = effectParam
 */

#include "tracker/mod/ModParser.h"
#include "tracker/mod/ModFormatInfo.h"

#include <algorithm>
#include <cstring>

namespace mod {

// ============================================================================
// File-layout constants (ProTracker / MOD standard)
// ============================================================================

namespace {
    inline constexpr size_t kTitleLength        = 20;
    inline constexpr size_t kSampleNameLength   = 22;
    inline constexpr size_t kSampleHeaderSize   = 30;
    inline constexpr size_t kOrderTableSize     = 128;
    inline constexpr size_t kFormatTagSize      = 4;
    inline constexpr size_t kCellBytes          = 4;
    inline constexpr size_t kMinimumFileSize    = 1084;  // title + 31 hdrs + order + tag
}  // namespace

// ============================================================================
// Static factory methods (public API)
// ============================================================================

ParseResult<ModFile> ModParser::parse(std::span<const uint8_t> data) {
    if (data.size() < kMinimumFileSize) {
        return ParseResult<ModFile>::error(
            "File too small to be a valid MOD file "
            "(minimum " + std::to_string(kMinimumFileSize) + " bytes required)");
    }

    ModBinaryReader reader(data);
    ModParser       parser(reader);

    parser.parseTitle();
    parser.parseSampleInfos();
    parser.parseSongHeader();
    parser.parseFormatTag();
    parser.parsePatterns();
    parser.parseSampleData();

    return ParseResult<ModFile>::ok(std::move(parser.m_file));
}

ParseResult<ModFile> ModParser::parseFile(const std::filesystem::path& path) {
    const auto bytes = ModBinaryReader::loadFile(path);
    if (bytes.empty()) {
        return ParseResult<ModFile>::error(
            "Could not load file: " + path.string());
    }
    return parse(bytes);
}

// ============================================================================
// Constructor
// ============================================================================

ModParser::ModParser(ModBinaryReader& reader) noexcept
    : m_reader(reader) {}

// ============================================================================
// Parsing stages
// ============================================================================

void ModParser::parseTitle() {
    // 20 ASCII bytes, null-padded. Copy into the fixed-width title field.
    const std::string t = m_reader.readString(kTitleLength);
    const size_t copyLen = std::min(t.size(), sizeof(m_file.title) - 1u);
    std::memcpy(m_file.title, t.data(), copyLen);
    m_file.title[copyLen] = '\0';
}

void ModParser::parseSampleInfos() {
    // ProTracker stores 31 sample slots even if most are empty.
    // Slot 0 is unused by convention; we fill slots 1-31.
    for (int i = 1; i <= kMaxSamples; ++i) {
        ModSampleInfo& info = m_file.samples[i].info;

        const std::string name = m_reader.readString(kSampleNameLength);
        const size_t copyLen   = std::min(name.size(), sizeof(info.name) - 1u);
        std::memcpy(info.name, name.data(), copyLen);
        info.name[copyLen] = '\0';

        info.length     = m_reader.readU16BE();

        // The finetune byte stores a signed 4-bit value in the lower nibble.
        // Values 0-7 = fine tune up; 8-15 = fine tune down (sign-extend from 4 bits).
        const uint8_t rawFineTune = m_reader.readU8() & 0x0Fu;
        info.fineTune = (rawFineTune > 7)
            ? static_cast<int8_t>(static_cast<int>(rawFineTune) - 16)
            : static_cast<int8_t>(rawFineTune);

        info.volume     = m_reader.readU8();
        info.loopStart  = m_reader.readU16BE();
        info.loopLength = m_reader.readU16BE();
    }
}

void ModParser::parseSongHeader() {
    m_file.songLength  = m_reader.readU8();
    m_file.restartPos  = m_reader.readU8();

    // The order table is always 128 bytes. Only the first songLength
    // entries are meaningful, but we store all 128 for fidelity.
    for (auto& entry : m_file.order) {
        entry = m_reader.readU8();
    }
}

void ModParser::parseFormatTag() {
    // The 4-byte format tag sits at offset 1080 (right after title + 31 sample
    // headers + song header + order table). It identifies the format variant
    // and determines the channel count.
    const std::string tag = m_reader.readString(kFormatTagSize);
    m_file.channelCount = ModFormatRegistry::channelCount(tag);
}

void ModParser::parsePatterns() {
    // Count unique patterns: highest index referenced in the order table + 1.
    // Only look at the active portion of the order (first songLength entries).
    const int activeLength = std::max(1, static_cast<int>(m_file.songLength));
    const uint8_t maxPattern = *std::max_element(
        m_file.order.begin(),
        m_file.order.begin() + activeLength);

    const int numPatterns = static_cast<int>(maxPattern) + 1;

    m_file.patterns.reserve(numPatterns);
    for (int p = 0; p < numPatterns; ++p) {
        m_file.patterns.push_back(parseOnePattern());
    }
}

ModPattern ModParser::parseOnePattern() {
    ModPattern pattern;
    pattern.channelCount = m_file.channelCount;

    const size_t cellCount =
        static_cast<size_t>(kRowsPerPattern) * m_file.channelCount;
    pattern.cells.resize(cellCount);

    for (size_t i = 0; i < cellCount; ++i) {
        pattern.cells[i] = parseOneCell();
    }

    return pattern;
}

ModCell ModParser::parseOneCell() {
    // Read the 4 raw bytes.
    const uint8_t b0 = m_reader.readU8();
    const uint8_t b1 = m_reader.readU8();
    const uint8_t b2 = m_reader.readU8();
    const uint8_t b3 = m_reader.readU8();

    ModCell cell;

    // Sample number: upper nibble of b0 (hi) + upper nibble of b2 (lo).
    cell.sample = static_cast<uint8_t>(((b0 & 0xF0u) >> 0u) | ((b2 & 0xF0u) >> 4u));

    // Period: lower nibble of b0 (high 2 bits) concatenated with b1.
    cell.period = static_cast<uint16_t>(((b0 & 0x0Fu) << 8u) | b1);

    // Effect: lower nibble of b2.
    cell.effect      = b2 & 0x0Fu;

    // Effect parameter: full b3.
    cell.effectParam = b3;

    return cell;
}

void ModParser::parseSampleData() {
    // Sample audio data immediately follows all pattern data.
    // We read each non-empty slot's bytes in declaration order (1-31).
    for (int i = 1; i <= kMaxSamples; ++i) {
        ModSample& sample = m_file.samples[i];
        if (!sample.info.hasData()) continue;

        sample.data = m_reader.readSamples(sample.info.byteCount());
    }
}

}  // namespace mod
