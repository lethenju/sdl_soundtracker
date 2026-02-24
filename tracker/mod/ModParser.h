/**
 * @file ModParser.h
 * @brief ProTracker MOD file parser: binary bytes → ModFile.
 *
 * SOLID principles applied:
 *
 *  SRP — This class has exactly one job: transform a raw byte buffer in
 *        ProTracker MOD format into a ModFile value. I/O is delegated to
 *        ModBinaryReader::loadFile; format detection is delegated to
 *        ModFormatRegistry. The parser owns neither.
 *
 *  OCP — New format variants (6CHN, FLT8, …) extend ModFormatRegistry
 *        without touching this parser.
 *
 *  DIP — The parser operates on ModBinaryReader (an abstraction over the
 *        byte buffer) rather than directly on std::ifstream or a raw pointer.
 *
 * Usage example:
 *   auto result = mod::ModParser::parseFile("mysong.mod");
 *   if (result) {
 *       mod::ModFile mod = std::move(result).take();
 *   } else {
 *       std::cerr << result.error() << '\n';
 *   }
 */

#pragma once

#include "tracker/mod/ModBinaryReader.h"
#include "tracker/mod/ModTypes.h"

#include <filesystem>
#include <span>
#include <string>

namespace mod {

// ============================================================================
// ParseResult<T> — lightweight result/error type
// ============================================================================

/**
 * @brief Discriminated union: either a value of type T or an error string.
 *
 * Models std::expected<T, std::string> for C++20 compatibility.
 * Upgrade path: replace with std::expected<T, std::string> when C++23
 * is the project baseline.
 */
template <typename T>
class ParseResult {
public:
    /// @brief Construct a successful result.
    static ParseResult ok(T value) {
        ParseResult r;
        r.m_value = std::move(value);
        return r;
    }

    /// @brief Construct a failed result with an explanatory message.
    static ParseResult error(std::string msg) {
        ParseResult r;
        r.m_error = std::move(msg);
        return r;
    }

    [[nodiscard]] bool hasValue() const noexcept { return m_error.empty(); }
    [[nodiscard]] bool hasError() const noexcept { return !m_error.empty(); }

    /// @brief Access the value (precondition: hasValue()).
    [[nodiscard]] const T& value() const& { return m_value; }

    /// @brief Move the value out (precondition: hasValue()).
    [[nodiscard]] T&& take() && { return std::move(m_value); }

    [[nodiscard]] const std::string& error() const noexcept { return m_error; }

    /// @brief Contextual bool — true when a value is present.
    explicit operator bool() const noexcept { return hasValue(); }

private:
    T           m_value{};
    std::string m_error{};
};

// ============================================================================
// ModParser
// ============================================================================

/**
 * @brief Parses raw bytes in ProTracker MOD format into a ModFile.
 *
 * Instances are created only through the static factory methods. Each call
 * to parse() / parseFile() constructs a fresh internal instance so that
 * parse state never leaks between invocations.
 *
 * Parsing proceeds in five strictly ordered stages:
 *   1. parseTitle()       — 20-byte song title
 *   2. parseSampleInfos() — 31 × 30-byte sample header slots
 *   3. parseSongHeader()  — song length, restart byte, 128-byte order table
 *   4. parseFormatTag()   — 4-byte magic tag (determines channel count)
 *   5. parsePatterns()    — N × 64-row × C-channel pattern data
 *   6. parseSampleData()  — raw 8-bit PCM for every non-empty sample
 */
class ModParser {
public:
    /**
     * @brief Parse a MOD file from an in-memory byte buffer.
     *
     * @param data The complete file contents as a read-only byte span.
     * @return ParseResult<ModFile> — holds the ModFile on success,
     *         or a descriptive error string on failure.
     */
    [[nodiscard]] static ParseResult<ModFile> parse(
        std::span<const uint8_t> data);

    /**
     * @brief Convenience: load a file from disk and parse it in one call.
     *
     * @param path Filesystem path to the .mod file.
     * @return ParseResult<ModFile> — value on success, error on failure.
     */
    [[nodiscard]] static ParseResult<ModFile> parseFile(
        const std::filesystem::path& path);

private:
    explicit ModParser(ModBinaryReader& reader) noexcept;

    // Non-copyable, non-movable — each parse() call gets a fresh instance.
    ModParser(const ModParser&)            = delete;
    ModParser& operator=(const ModParser&) = delete;

    // -------------------------------------------------------------------------
    // Parsing stages — each function has exactly one named responsibility
    // -------------------------------------------------------------------------

    void parseTitle();       ///< Read the 20-byte null-padded song title
    void parseSampleInfos(); ///< Read 31 × 30-byte sample header entries
    void parseSongHeader();  ///< Read song length + restart byte + order table
    void parseFormatTag();   ///< Read the 4-byte magic tag; set channelCount
    void parsePatterns();    ///< Read all unique patterns referenced by order
    void parseSampleData();  ///< Read raw PCM for every non-empty sample slot

    ModPattern parseOnePattern(); ///< Parse one 64-row × N-channel pattern
    ModCell    parseOneCell();    ///< Decode one 4-byte cell

    // -------------------------------------------------------------------------
    // Collaborators (injected, non-owning)
    // -------------------------------------------------------------------------
    ModBinaryReader& m_reader;  ///< Source of binary data
    ModFile          m_file;    ///< Accumulates the result
};

}  // namespace mod
