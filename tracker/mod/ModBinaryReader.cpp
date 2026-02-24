/**
 * @file ModBinaryReader.cpp
 * @brief Implementation of ModBinaryReader.
 */

#include "tracker/mod/ModBinaryReader.h"

#include <algorithm>
#include <fstream>

namespace mod {

// ============================================================================
// Constructor
// ============================================================================

ModBinaryReader::ModBinaryReader(std::span<const uint8_t> data) noexcept
    : m_data(data), m_pos(0) {}

// ============================================================================
// Sequential reads
// ============================================================================

uint8_t ModBinaryReader::readU8() {
    if (m_pos >= m_data.size()) return 0;
    return m_data[m_pos++];
}

uint16_t ModBinaryReader::readU16BE() {
    const uint16_t hi = readU8();
    const uint16_t lo = readU8();
    return static_cast<uint16_t>((hi << 8u) | lo);
}

int8_t ModBinaryReader::readS8() {
    return static_cast<int8_t>(readU8());
}

std::string ModBinaryReader::readString(size_t len) {
    std::string result;
    result.reserve(len);

    for (size_t i = 0; i < len; ++i) {
        result += static_cast<char>(readU8());
    }

    // Strip trailing null bytes (MOD strings are null-padded to fixed width).
    while (!result.empty() && result.back() == '\0') {
        result.pop_back();
    }

    return result;
}

std::vector<int8_t> ModBinaryReader::readSamples(size_t count) {
    const size_t available = std::min(count, remaining());
    std::vector<int8_t> samples;
    samples.reserve(available);

    for (size_t i = 0; i < available; ++i) {
        samples.push_back(static_cast<int8_t>(m_data[m_pos++]));
    }

    return samples;
}

// ============================================================================
// Cursor control
// ============================================================================

void ModBinaryReader::seek(size_t offset) noexcept {
    m_pos = std::min(offset, m_data.size());
}

// ============================================================================
// Static factory: file I/O
// ============================================================================

std::vector<uint8_t> ModBinaryReader::loadFile(
    const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return {};

    const auto fileSize = file.tellg();
    if (fileSize <= 0) return {};

    file.seekg(0);

    std::vector<uint8_t> data(static_cast<size_t>(fileSize));
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    file.read(reinterpret_cast<char*>(data.data()), fileSize);
    if (!file) return {};

    return data;
}

}  // namespace mod
