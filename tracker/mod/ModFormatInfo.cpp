/**
 * @file ModFormatInfo.cpp
 * @brief Implementation of ModFormatRegistry.
 *
 * The kKnownFormats table is the single authoritative place that maps
 * 4-byte MOD tags to channel counts. Extend it here to add new formats;
 * no other code needs to change (OCP).
 */

#include "tracker/mod/ModFormatInfo.h"

#include <algorithm>
#include <array>

namespace mod {

namespace {

// Table of all known format tags with their channel counts.
// To add a new variant: append a row here. No other file changes needed.
inline constexpr std::array<ModFormatInfo, 9> kKnownFormats = {{
    { "M.K.", 4 },  // ProTracker — the standard, most common format
    { "M!K!", 4 },  // ProTracker with >64 patterns
    { "4CHN", 4 },  // Generic 4-channel
    { "FLT4", 4 },  // Startrekker 4-channel
    { "6CHN", 6 },  // Generic 6-channel
    { "CD61", 6 },  // Octalyser 6-channel
    { "8CHN", 8 },  // Generic 8-channel
    { "FLT8", 8 },  // Startrekker 8-channel
    { "CD81", 8 },  // Octalyser 8-channel
}};

}  // namespace

// ============================================================================

std::optional<ModFormatInfo> ModFormatRegistry::lookup(
    std::string_view tag) noexcept
{
    const auto it = std::find_if(
        kKnownFormats.begin(), kKnownFormats.end(),
        [tag](const ModFormatInfo& f) { return f.tag == tag; });

    if (it != kKnownFormats.end()) return *it;
    return std::nullopt;
}

uint8_t ModFormatRegistry::channelCount(std::string_view tag) noexcept {
    const auto info = lookup(tag);
    return info ? info->channelCount : 4u;  // Graceful fallback to 4
}

bool ModFormatRegistry::isKnownTag(std::string_view tag) noexcept {
    return lookup(tag).has_value();
}

}  // namespace mod
