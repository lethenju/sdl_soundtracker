#pragma once

#include <SDL2/SDL.h>

class Input {
public:
    void beginFrame();
    void processEvent(const SDL_Event& e);

    bool isKeyDown(SDL_Scancode key) const;
    bool isKeyPressed(SDL_Scancode key) const;   // just pressed this frame
    bool isKeyReleased(SDL_Scancode key) const;  // just released this frame
    bool quitRequested() const { return m_quit; }

private:
    const Uint8* m_currentKeys = nullptr;
    Uint8 m_prevKeys[SDL_NUM_SCANCODES] = {};
    bool m_quit = false;
};
