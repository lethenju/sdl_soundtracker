/**
 * @file Color.h
 * @brief RGBA color type with named factory methods.
 *
 * Provides a simple color struct used throughout the renderer.
 * Factory methods return commonly-used colors to avoid magic numbers.
 * The tracker palette section provides the ProTracker-inspired dark
 * color scheme used for the tracker UI.
 */

#pragma once
#include <cstdint>

struct Color {
    uint8_t r = 255, g = 255, b = 255, a = 255;

    Color() = default;
    constexpr Color(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
        : r(r), g(g), b(b), a(a) {}

    // --- Basic colors ---
    static constexpr Color white()  { return {255, 255, 255}; }
    static constexpr Color black()  { return {0, 0, 0}; }
    static constexpr Color red()    { return {220, 50, 50}; }
    static constexpr Color green()  { return {50, 200, 50}; }
    static constexpr Color blue()   { return {50, 100, 220}; }
    static constexpr Color gray()   { return {140, 140, 140}; }
    static constexpr Color yellow() { return {255, 220, 50}; }

    // =========================================================================
    // Tracker UI palette
    // =========================================================================
    // Inspired by ProTracker's dark blue/gray aesthetic on the Amiga.
    // The background is very dark, text is light gray, and accent colors
    // highlight the cursor, current row, and channel separators.

    /// Main background: very dark blue-gray (like ProTracker's backdrop).
    static constexpr Color trkBackground()   { return {20, 20, 40}; }

    /// Slightly lighter background for alternating rows (improves readability).
    static constexpr Color trkRowAlt()       { return {28, 28, 52}; }

    /// Highlighted row (every 16th row in ProTracker is brighter).
    static constexpr Color trkRowHighlight() { return {40, 40, 70}; }

    /// The current playback row — bright accent so user can track position.
    static constexpr Color trkPlayRow()      { return {60, 60, 100}; }

    /// Cursor cell background — vivid blue to show edit position.
    static constexpr Color trkCursor()       { return {60, 80, 160}; }

    /// Primary text color: light gray (high contrast on dark background).
    static constexpr Color trkText()         { return {190, 190, 210}; }

    /// Dim text: row numbers, empty cells, less important info.
    static constexpr Color trkTextDim()      { return {100, 100, 130}; }

    /// Bright text: note names, active data.
    static constexpr Color trkTextBright()   { return {230, 230, 250}; }

    /// Note text color: slightly warm white for note names.
    static constexpr Color trkNote()         { return {255, 255, 200}; }

    /// Instrument number color: ProTracker used a distinct color for these.
    static constexpr Color trkInstrument()   { return {120, 200, 255}; }

    /// Volume column color.
    static constexpr Color trkVolume()       { return {100, 255, 150}; }

    /// Effect command color.
    static constexpr Color trkEffect()       { return {255, 150, 100}; }

    /// Channel separator lines.
    static constexpr Color trkSeparator()    { return {50, 50, 80}; }

    /// Header/title bar background.
    static constexpr Color trkHeader()       { return {40, 40, 80}; }

    /// Status bar background.
    static constexpr Color trkStatusBar()    { return {30, 30, 60}; }

    /// Accent color for buttons, active selections.
    static constexpr Color trkAccent()       { return {100, 130, 255}; }

    /// Waveform preview color in instrument editor.
    static constexpr Color trkWaveform()     { return {80, 200, 120}; }

    /// Envelope graph color in instrument editor.
    static constexpr Color trkEnvelope()     { return {255, 180, 80}; }
};
