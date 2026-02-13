/**
 * @file Renderer.h
 * @brief SDL2 2D rendering with bitmap font text support.
 *
 * Wraps SDL2's renderer API with convenient drawing primitives
 * (rectangles, lines, circles) and adds text rendering using the
 * constexpr bitmap font from BitmapFont.h.
 *
 * Unlike the original game version, the camera system has been removed —
 * a tracker UI uses absolute screen coordinates exclusively.
 */

#pragma once

#include "engine/Color.h"
#include "engine/Rect.h"
#include "engine/Vec2.h"
#include <SDL2/SDL.h>

class Renderer {
public:
    /// @brief Initialize with an SDL renderer obtained from Engine.
    void init(SDL_Renderer* sdlRenderer);

    /// @brief Clear the screen with the given color.
    void clear(Color c = Color::trkBackground());

    /// @brief Present the back buffer to the screen (double-buffered, vsync).
    void present();

    // --- Drawing primitives ---

    /// @brief Draw a rectangle (filled or outline).
    void drawRect(const Rect& rect, Color c, bool filled = true);

    /// @brief Draw a line between two points.
    void drawLine(Vec2 a, Vec2 b, Color c);

    /// @brief Draw a circle (filled or outline) using Bresenham's algorithm.
    void drawCircle(Vec2 center, float radius, Color c, bool filled = true);

    /// @brief Draw a single pixel at integer coordinates.
    void drawPixel(int x, int y, Color c);

    // --- Text rendering (bitmap font) ---

    /**
     * @brief Draw a null-terminated string using the 8x8 bitmap font.
     *
     * Each character is rendered as an 8x8 grid of pixels (or scaled
     * rectangles if scale > 1). Characters outside printable ASCII are
     * rendered as spaces.
     *
     * @param x      Left edge in pixels.
     * @param y      Top edge in pixels.
     * @param text   Null-terminated string to render.
     * @param c      Text color.
     * @param scale  Pixel scale factor (1 = native 8x8, 2 = 16x16, etc.).
     */
    void drawText(int x, int y, const char* text, Color c, int scale = 1);

    /**
     * @brief Draw a formatted string (printf-style) using the bitmap font.
     *
     * Convenience wrapper around drawText that accepts printf format args.
     * Uses a fixed 256-char buffer — longer strings are silently truncated.
     *
     * @param x      Left edge in pixels.
     * @param y      Top edge in pixels.
     * @param c      Text color.
     * @param scale  Pixel scale factor.
     * @param fmt    Printf format string.
     * @param ...    Format arguments.
     */
    void drawTextf(int x, int y, Color c, int scale, const char* fmt, ...);

    /// @brief Get the underlying SDL_Renderer for advanced operations.
    [[nodiscard]] SDL_Renderer* sdlRenderer() const { return m_renderer; }

private:
    SDL_Renderer* m_renderer = nullptr;
};
