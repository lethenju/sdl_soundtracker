#include "game/Dialogue.h"
#include <algorithm>

void Dialogue::start(const std::vector<DialogueLine>& lines) {
    m_lines = lines;
    m_currentLine = 0;
    m_revealedChars = 0;
    m_charTimer = 0;
    m_bleepTimer = 0;
    m_lineComplete = false;
    m_active = true;
}

void Dialogue::update(const Input& input, Audio& audio, float dt) {
    if (!m_active) return;

    const auto& line = m_lines[m_currentLine];
    int totalChars = static_cast<int>(line.text.size());

    if (!m_lineComplete) {
        m_charTimer += dt * CHAR_SPEED;
        int newRevealed = static_cast<int>(m_charTimer);
        if (newRevealed > totalChars) newRevealed = totalChars;

        // Bleep sound while revealing
        if (newRevealed > m_revealedChars) {
            m_bleepTimer += dt;
            if (m_bleepTimer >= BLEEP_INTERVAL) {
                audio.playBleep();
                m_bleepTimer = 0;
            }
        }

        m_revealedChars = newRevealed;
        if (m_revealedChars >= totalChars) {
            m_lineComplete = true;
        }

        // Press space to skip to end of line
        if (input.isKeyPressed(SDL_SCANCODE_SPACE) || input.isKeyPressed(SDL_SCANCODE_RETURN)) {
            m_revealedChars = totalChars;
            m_lineComplete = true;
        }
    } else {
        // Press space to advance to next line
        if (input.isKeyPressed(SDL_SCANCODE_SPACE) || input.isKeyPressed(SDL_SCANCODE_RETURN)) {
            advanceLine();
        }
    }
}

void Dialogue::advanceLine() {
    m_currentLine++;
    if (m_currentLine >= static_cast<int>(m_lines.size())) {
        m_active = false;
        return;
    }
    m_revealedChars = 0;
    m_charTimer = 0;
    m_bleepTimer = 0;
    m_lineComplete = false;
}

void Dialogue::draw(Renderer& renderer, float camX, int screenW) const {
    if (!m_active) return;

    const auto& line = m_lines[m_currentLine];

    // Dialogue box background
    float boxX = camX + 20;
    float boxY = 400;
    float boxW = screenW - 40.0f;
    float boxH = 120;

    // Outer border (neon orange)
    renderer.drawRect({boxX - 2, boxY - 2, boxW + 4, boxH + 4}, Color::tdlOrange());
    // Inner dark bg
    renderer.drawRect({boxX, boxY, boxW, boxH}, {20, 12, 45, 230});
    // Top accent line
    renderer.drawRect({boxX, boxY, boxW, 3}, Color::tdlNeon());

    // Portrait
    drawPortrait(renderer, line.speaker, {boxX + 10, boxY + 12});

    // Name
    const char* name = getCharacterName(line.speaker);
    float nameX = boxX + 48;
    float nameY = boxY + 10;
    // Name background
    renderer.drawRect({nameX, nameY, static_cast<float>(std::strlen(name)) * 8.0f + 8, 16},
                      Color::tdlPurple());
    // Name text as pixel blocks (crude but visible)
    for (int i = 0; name[i]; i++) {
        // Each "letter" is a colored block to suggest text
        renderer.drawRect({nameX + 4 + i * 7.0f, nameY + 3, 5, 10}, Color::tdlYellow());
    }

    // Dialogue text (revealed chars as pixel blocks per line)
    std::string revealed = line.text.substr(0, m_revealedChars);
    float textX = boxX + 48;
    float textY = boxY + 34;
    int col = 0;
    int row = 0;
    int maxCol = static_cast<int>((boxW - 60) / 6);

    for (char ch : revealed) {
        if (ch == '\n' || col >= maxCol) {
            col = 0;
            row++;
            if (ch == '\n') continue;
        }
        if (ch != ' ') {
            Color textColor = Color::white();
            // Highlight special words in orange
            renderer.drawRect({textX + col * 6.0f, textY + row * 14.0f, 5, 10}, textColor);
        }
        col++;
    }

    // "Press SPACE" indicator when line is complete
    if (m_lineComplete) {
        float indX = boxX + boxW - 60;
        float indY = boxY + boxH - 20;
        // Blinking triangle
        renderer.drawRect({indX, indY, 8, 4}, Color::tdlOrange());
        renderer.drawRect({indX + 2, indY + 4, 4, 4}, Color::tdlOrange());
    }
}
