/**
 * @file ModBinaryReader.h
 * @brief Type-safe big-endian binary reader over an in-memory byte span.
 *
 * Provides sequential read access over a raw byte buffer using a simple
 * cursor. All multi-byte integers are read in big-endian order (the Amiga
 * hardware standard, also used throughout the MOD file format).
 *
 * Overflow behaviour: reads that would exceed the buffer silently return
 * zero / empty. The caller can perform a batch of reads and validate the
 * final state with eof() / remaining() rather than checking after every
 * single byte — this matches the parse-then-validate idiom used in ModParser.
 *
 * ModBinaryReader is deliberately non-owning. Call loadFile() to load a
 * file into an owned vector, then construct a reader over that vector's span.
 * This separates I/O (loadFile) from parsing (ModParser) cleanly.
 */

#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace mod {

/**
 * @brief Non-owning, cursor-based reader over a contiguous byte buffer.
 *
 * Invariant: m_pos ≤ m_data.size() at all times.
 */
class ModBinaryReader {
public:
    /// @brief Construct from a non-owning span. The span must outlive the reader.
    explicit ModBinaryReader(std::span<const uint8_t> data) noexcept;

    // -------------------------------------------------------------------------
    // Sequential reads (all advance the internal cursor)
    // -------------------------------------------------------------------------

    /// @brief Read and return one unsigned byte (returns 0 on overflow).
    [[nodiscard]] uint8_t readU8();

    /// @brief Read a big-endian 16-bit unsigned integer (returns 0 on overflow).
    [[nodiscard]] uint16_t readU16BE();

    /// @brief Read one signed byte — used for sample finetune fields.
    [[nodiscard]] int8_t readS8();

    /**
     * @brief Read exactly 'len' bytes as a trimmed ASCII string.
     *
     * Trailing null bytes and null-padded slack are stripped.
     * The result is at most 'len' characters long.
     *
     * @param len Number of bytes to consume from the buffer.
     */
    [[nodiscard]] std::string readString(size_t len);

    /**
     * @brief Read 'count' bytes as raw signed PCM sample data.
     * @param count Number of bytes to read.
     * @return A vector of int8_t values; may be shorter than 'count' on eof.
     */
    [[nodiscard]] std::vector<int8_t> readSamples(size_t count);

    // -------------------------------------------------------------------------
    // Cursor control
    // -------------------------------------------------------------------------

    /// @brief Seek to an absolute byte offset (clamped to buffer end).
    void seek(size_t offset) noexcept;

    [[nodiscard]] size_t tell()      const noexcept { return m_pos; }
    [[nodiscard]] size_t size()      const noexcept { return m_data.size(); }
    [[nodiscard]] bool   eof()       const noexcept { return m_pos >= m_data.size(); }
    [[nodiscard]] size_t remaining() const noexcept {
        return (m_pos < m_data.size()) ? m_data.size() - m_pos : 0u;
    }

    // -------------------------------------------------------------------------
    // Static factory: file I/O (separated from parsing for SRP)
    // -------------------------------------------------------------------------

    /**
     * @brief Load an entire file from disk into an owned byte vector.
     *
     * Returns an empty vector if the file cannot be opened, is empty,
     * or reading fails. No exceptions are thrown.
     *
     * Typical usage pattern:
     *   auto bytes  = ModBinaryReader::loadFile(path);   // I/O
     *   auto result = ModParser::parse(bytes);            // parse
     */
    [[nodiscard]] static std::vector<uint8_t> loadFile(
        const std::filesystem::path& path);

private:
    std::span<const uint8_t> m_data;
    size_t                   m_pos = 0;
};

}  // namespace mod
