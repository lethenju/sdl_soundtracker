#include "engine/Input.h"
#include <algorithm>
#include <cstring>

void Input::beginFrame() {
    // Keyboard: snapshot the previous frame's state then grab the current one.
    const Uint8* state = SDL_GetKeyboardState(nullptr);
    if (m_currentKeys) {
        std::memcpy(m_prevKeys, m_currentKeys, SDL_NUM_SCANCODES);
    }
    m_currentKeys = state;

    // Mouse: clear one-shot "pressed this frame" flags.
    std::fill(std::begin(m_mousePressed), std::end(m_mousePressed), false);

    // Update mouse position using SDL's immediate query.
    Uint32 buttons = SDL_GetMouseState(&m_mouseX, &m_mouseY);
    for (int b = 1; b < kMaxMouseButtons; ++b) {
        m_mouseDown[b] = (buttons & SDL_BUTTON(b)) != 0;
    }
}

void Input::processEvent(const SDL_Event& e) {
    switch (e.type) {
        case SDL_QUIT:
            m_quit = true;
            break;

        case SDL_MOUSEBUTTONDOWN:
            if (e.button.button < kMaxMouseButtons) {
                m_mouseDown[e.button.button]    = true;
                m_mousePressed[e.button.button] = true;  // one-shot
                m_mouseX = e.button.x;
                m_mouseY = e.button.y;
            }
            break;

        case SDL_MOUSEBUTTONUP:
            if (e.button.button < kMaxMouseButtons) {
                m_mouseDown[e.button.button] = false;
            }
            break;

        case SDL_MOUSEMOTION:
            m_mouseX = e.motion.x;
            m_mouseY = e.motion.y;
            break;

        default:
            break;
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

bool Input::isMouseButtonPressed(int button) const noexcept {
    if (button < 0 || button >= kMaxMouseButtons) return false;
    return m_mousePressed[button];
}

bool Input::isMouseButtonDown(int button) const noexcept {
    if (button < 0 || button >= kMaxMouseButtons) return false;
    return m_mouseDown[button];
}
