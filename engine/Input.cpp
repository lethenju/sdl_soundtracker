#include "engine/Input.h"
#include <cstring>

void Input::beginFrame() {
    int numKeys = 0;
    const Uint8* state = SDL_GetKeyboardState(&numKeys);
    if (m_currentKeys) {
        std::memcpy(m_prevKeys, m_currentKeys, SDL_NUM_SCANCODES);
    }
    m_currentKeys = state;
}

void Input::processEvent(const SDL_Event& e) {
    if (e.type == SDL_QUIT) {
        m_quit = true;
    }
}

bool Input::isKeyDown(SDL_Scancode key) const {
    return m_currentKeys && m_currentKeys[key];
}

bool Input::isKeyPressed(SDL_Scancode key) const {
    return m_currentKeys && m_currentKeys[key] && !m_prevKeys[key];
}

bool Input::isKeyReleased(SDL_Scancode key) const {
    return m_currentKeys && !m_currentKeys[key] && m_prevKeys[key];
}
