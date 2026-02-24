#pragma once

#include <SDL2/SDL.h>

class Input {
public:
    void beginFrame();
    void processEvent(const SDL_Event& e);

    // --- Keyboard ---
    [[nodiscard]] bool isKeyDown(SDL_Scancode key)     const;
    [[nodiscard]] bool isKeyPressed(SDL_Scancode key)  const;  ///< Rising edge this frame
    [[nodiscard]] bool isKeyReleased(SDL_Scancode key) const;  ///< Falling edge this frame

    // --- Mouse ---
    [[nodiscard]] int  mouseX() const noexcept { return m_mouseX; }
    [[nodiscard]] int  mouseY() const noexcept { return m_mouseY; }

    /// @brief True if the given button was clicked this frame (SDL_BUTTON_LEFT/MIDDLE/RIGHT).
    [[nodiscard]] bool isMouseButtonPressed(int button) const noexcept;

    /// @brief True if the given button is currently held down.
    [[nodiscard]] bool isMouseButtonDown(int button) const noexcept;

    // --- App lifecycle ---
    [[nodiscard]] bool quitRequested() const { return m_quit; }

private:
    // Keyboard state
    const Uint8* m_currentKeys = nullptr;
    Uint8 m_prevKeys[SDL_NUM_SCANCODES] = {};

    // Mouse state (SDL button indices are 1-based; we keep slots 0-5)
    static constexpr int kMaxMouseButtons = 6;
    int  m_mouseX = 0;
    int  m_mouseY = 0;
    bool m_mouseDown[kMaxMouseButtons]    = {};  ///< Button held this frame
    bool m_mousePressed[kMaxMouseButtons] = {};  ///< Button clicked this frame (one-shot)

    bool m_quit = false;
};
