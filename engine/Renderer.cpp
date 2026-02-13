/**
 * @file Renderer.cpp
 * @brief Implementation of the SDL2 2D renderer with bitmap font text.
 */

#include "engine/Renderer.h"
#include "engine/BitmapFont.h"
#include <cmath>
#include <cstdarg>
#include <cstdio>

void Renderer::init(SDL_Renderer* sdlRenderer) {
    m_renderer = sdlRenderer;
}

void Renderer::clear(Color c) {
    SDL_SetRenderDrawColor(m_renderer, c.r, c.g, c.b, c.a);
    SDL_RenderClear(m_renderer);
}

void Renderer::present() {
    SDL_RenderPresent(m_renderer);
}

void Renderer::drawRect(const Rect& rect, Color c, bool filled) {
    SDL_SetRenderDrawColor(m_renderer, c.r, c.g, c.b, c.a);
    SDL_Rect sr{
        static_cast<int>(rect.x),
        static_cast<int>(rect.y),
        static_cast<int>(rect.w),
        static_cast<int>(rect.h)
    };
    if (filled) {
        SDL_RenderFillRect(m_renderer, &sr);
    } else {
        SDL_RenderDrawRect(m_renderer, &sr);
    }
}

void Renderer::drawLine(Vec2 a, Vec2 b, Color c) {
    SDL_SetRenderDrawColor(m_renderer, c.r, c.g, c.b, c.a);
    SDL_RenderDrawLine(m_renderer,
        static_cast<int>(a.x), static_cast<int>(a.y),
        static_cast<int>(b.x), static_cast<int>(b.y));
}

void Renderer::drawCircle(Vec2 center, float radius, Color c, bool filled) {
    SDL_SetRenderDrawColor(m_renderer, c.r, c.g, c.b, c.a);
    int cx = static_cast<int>(center.x);
    int cy = static_cast<int>(center.y);
    int r  = static_cast<int>(radius);

    if (filled) {
        // Draw filled circle by scanning horizontal lines at each y offset.
        // For each dy from -r to +r, compute the x extent using the circle
        // equation: dx = sqrt(r^2 - dy^2), then draw a horizontal line.
        for (int dy = -r; dy <= r; dy++) {
            int dx = static_cast<int>(std::sqrt(r * r - dy * dy));
            SDL_RenderDrawLine(m_renderer, cx - dx, cy + dy, cx + dx, cy + dy);
        }
    } else {
        // Draw circle outline using Bresenham's midpoint circle algorithm.
        // This is efficient: only integer additions, no sqrt per pixel.
        // The algorithm exploits 8-fold symmetry — we compute one octant
        // and mirror it to all 8 positions.
        int x = 0, y = r;
        int d = 3 - 2 * r;  // Initial decision parameter
        auto plot8 = [&](int px, int py) {
            SDL_RenderDrawPoint(m_renderer, cx + px, cy + py);
            SDL_RenderDrawPoint(m_renderer, cx - px, cy + py);
            SDL_RenderDrawPoint(m_renderer, cx + px, cy - py);
            SDL_RenderDrawPoint(m_renderer, cx - px, cy - py);
            SDL_RenderDrawPoint(m_renderer, cx + py, cy + px);
            SDL_RenderDrawPoint(m_renderer, cx - py, cy + px);
            SDL_RenderDrawPoint(m_renderer, cx + py, cy - px);
            SDL_RenderDrawPoint(m_renderer, cx - py, cy - px);
        };
        while (y >= x) {
            plot8(x, y);
            x++;
            if (d > 0) { y--; d += 4 * (x - y) + 10; }
            else        { d += 4 * x + 6; }
        }
    }
}

void Renderer::drawPixel(int x, int y, Color c) {
    SDL_SetRenderDrawColor(m_renderer, c.r, c.g, c.b, c.a);
    SDL_RenderDrawPoint(m_renderer, x, y);
}

void Renderer::drawText(int x, int y, const char* text, Color c, int scale) {
    // Iterate each character in the string. For each one, look up the
    // 8x8 bitmap glyph and render set bits as pixels (scale=1) or
    // filled rectangles (scale>1).
    //
    // The glyph data uses MSB-left encoding: bit 7 of each byte is the
    // leftmost pixel in that row. We test each bit with a shifting mask.
    SDL_SetRenderDrawColor(m_renderer, c.r, c.g, c.b, c.a);

    for (int i = 0; text[i] != '\0'; ++i) {
        const auto& glyph = BitmapFont::getGlyph(text[i]);
        int gx = x + i * (BitmapFont::kGlyphWidth * scale);

        for (int row = 0; row < BitmapFont::kGlyphHeight; ++row) {
            uint8_t bits = glyph[row];
            for (int col = 0; col < BitmapFont::kGlyphWidth; ++col) {
                if (bits & (0x80 >> col)) {
                    if (scale == 1) {
                        // Single pixel — fastest path for the common case.
                        SDL_RenderDrawPoint(m_renderer, gx + col, y + row);
                    } else {
                        // Scaled: draw a filled rectangle for each "pixel".
                        SDL_Rect sr{
                            gx + col * scale,
                            y + row * scale,
                            scale,
                            scale
                        };
                        SDL_RenderFillRect(m_renderer, &sr);
                    }
                }
            }
        }
    }
}

void Renderer::drawTextf(int x, int y, Color c, int scale, const char* fmt, ...) {
    // Format into a fixed buffer. 256 chars is plenty for tracker UI labels
    // (row numbers, note names, effect codes, etc.).
    char buf[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    drawText(x, y, buf, c, scale);
}
