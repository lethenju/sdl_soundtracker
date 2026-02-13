#pragma once

#include "Color.h"
#include "Rect.h"
#include "Vec2.h"
#include <SDL2/SDL.h>

class Renderer {
public:
    void init(SDL_Renderer* sdlRenderer);

    void clear(Color c = Color::sky());
    void present();

    void drawRect(const Rect& rect, Color c, bool filled = true);
    void drawLine(Vec2 a, Vec2 b, Color c);
    void drawCircle(Vec2 center, float radius, Color c, bool filled = true);

    // Camera
    void setCameraOffset(Vec2 offset) { m_cameraOffset = offset; }
    Vec2 cameraOffset() const { return m_cameraOffset; }

private:
    SDL_Renderer* m_renderer = nullptr;
    Vec2 m_cameraOffset;

    SDL_Rect toScreen(const Rect& r) const;
};
