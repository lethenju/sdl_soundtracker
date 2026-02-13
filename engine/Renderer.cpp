#include "engine/Renderer.h"
#include <cmath>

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

SDL_Rect Renderer::toScreen(const Rect& r) const {
    return SDL_Rect{
        static_cast<int>(r.x - m_cameraOffset.x),
        static_cast<int>(r.y - m_cameraOffset.y),
        static_cast<int>(r.w),
        static_cast<int>(r.h)
    };
}

void Renderer::drawRect(const Rect& rect, Color c, bool filled) {
    SDL_SetRenderDrawColor(m_renderer, c.r, c.g, c.b, c.a);
    SDL_Rect sr = toScreen(rect);
    if (filled)
        SDL_RenderFillRect(m_renderer, &sr);
    else
        SDL_RenderDrawRect(m_renderer, &sr);
}

void Renderer::drawLine(Vec2 a, Vec2 b, Color c) {
    SDL_SetRenderDrawColor(m_renderer, c.r, c.g, c.b, c.a);
    SDL_RenderDrawLine(m_renderer,
        static_cast<int>(a.x - m_cameraOffset.x),
        static_cast<int>(a.y - m_cameraOffset.y),
        static_cast<int>(b.x - m_cameraOffset.x),
        static_cast<int>(b.y - m_cameraOffset.y));
}

void Renderer::drawCircle(Vec2 center, float radius, Color c, bool filled) {
    SDL_SetRenderDrawColor(m_renderer, c.r, c.g, c.b, c.a);
    int cx = static_cast<int>(center.x - m_cameraOffset.x);
    int cy = static_cast<int>(center.y - m_cameraOffset.y);
    int r  = static_cast<int>(radius);

    if (filled) {
        for (int dy = -r; dy <= r; dy++) {
            int dx = static_cast<int>(std::sqrt(r * r - dy * dy));
            SDL_RenderDrawLine(m_renderer, cx - dx, cy + dy, cx + dx, cy + dy);
        }
    } else {
        int x = 0, y = r;
        int d = 3 - 2 * r;
        auto plot8 = [&](int px, int py) {
            SDL_RenderDrawPoint(m_renderer, cx+px, cy+py);
            SDL_RenderDrawPoint(m_renderer, cx-px, cy+py);
            SDL_RenderDrawPoint(m_renderer, cx+px, cy-py);
            SDL_RenderDrawPoint(m_renderer, cx-px, cy-py);
            SDL_RenderDrawPoint(m_renderer, cx+py, cy+px);
            SDL_RenderDrawPoint(m_renderer, cx-py, cy+px);
            SDL_RenderDrawPoint(m_renderer, cx+py, cy-px);
            SDL_RenderDrawPoint(m_renderer, cx-py, cy-px);
        };
        while (y >= x) {
            plot8(x, y);
            x++;
            if (d > 0) { y--; d += 4 * (x - y) + 10; }
            else        { d += 4 * x + 6; }
        }
    }
}
