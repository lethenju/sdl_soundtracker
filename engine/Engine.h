#pragma once

#include <SDL2/SDL.h>
#include <string>

class Engine {
public:
    bool init(const std::string& title, int width, int height);
    void shutdown();

    SDL_Window*   window()   const { return m_window; }
    SDL_Renderer* renderer() const { return m_renderer; }
    int screenWidth()  const { return m_width; }
    int screenHeight() const { return m_height; }

private:
    SDL_Window*   m_window   = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    int m_width  = 0;
    int m_height = 0;
};
