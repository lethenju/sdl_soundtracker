#pragma once

#include "game/Characters.h"
#include "engine/Renderer.h"
#include "engine/Input.h"
#include "engine/Audio.h"
#include <string>
#include <vector>

struct DialogueLine {
    CharacterID speaker;
    std::string text;
};

class Dialogue {
public:
    void start(const std::vector<DialogueLine>& lines);
    void update(const Input& input, Audio& audio, float dt);
    void draw(Renderer& renderer, float camX, int screenW) const;

    bool isActive() const { return m_active; }

private:
    std::vector<DialogueLine> m_lines;
    int   m_currentLine   = 0;
    int   m_revealedChars = 0;
    float m_charTimer     = 0.0f;
    float m_bleepTimer    = 0.0f;
    bool  m_lineComplete  = false;
    bool  m_active        = false;

    static constexpr float CHAR_SPEED  = 30.0f;  // chars per second
    static constexpr float BLEEP_INTERVAL = 0.08f;

    void advanceLine();
};
