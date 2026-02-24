/**
 * @file ModFormatInfo.h
 * @brief Registry of known MOD file format tags and their channel counts.
 *
 * MOD files carry a 4-byte identifier tag at byte offset 1080. Different
 * trackers used different tags, but the byte layout otherwise follows the
 * same ProTracker structure.
 *
 * OCP design: adding support for a new format variant means extending the
 * kKnownFormats table in ModFormatInfo.cpp — no other code needs touching.
 *
 * Known formats handled:
 *   M.K. / M!K!   — ProTracker 4-channel (31 samples, the common case)
 *   4CHN / FLT4   — Generic / Startrekker 4-channel
 *   6CHN / CD61   — 6-channel
 *   8CHN / FLT8 / CD81 — 8-channel
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace mod {

/**
 * @brief Describes one known MOD format variant.
 */
struct ModFormatInfo {
    std::string_view tag;          ///< The 4-character magic tag
    uint8_t          channelCount; ///< Number of channels this variant uses
};

/**
 * @brief Registry of all known MOD format variants.
 *
 * All format-specific knowledge lives here. The parser and player query
 * this class rather than embedding format strings in their own logic.
 */
class ModFormatRegistry {
public:
    /**
     * @brief Look up format info for a given 4-character tag.
     *
     * @param tag A string_view of exactly 4 characters from offset 1080.
     * @return The matching ModFormatInfo, or std::nullopt if unrecognised.
     */
    [[nodiscard]] static std::optional<ModFormatInfo> lookup(
        std::string_view tag) noexcept;

    /**
     * @brief Determine channel count for a tag, defaulting to 4 if unknown.
     *
     * Defaulting to 4 is intentional: many real-world files use non-standard
     * tags while still following the 4-channel layout.
     */
    [[nodiscard]] static uint8_t channelCount(std::string_view tag) noexcept;

    /// @brief True if the tag appears in the registry.
    [[nodiscard]] static bool isKnownTag(std::string_view tag) noexcept;
};

}  // namespace mod
