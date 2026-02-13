#pragma once

#include "engine/Engine.h"
#include "engine/Input.h"
#include "engine/Renderer.h"
#include "engine/Physics.h"
#include "engine/Audio.h"
#include "game/Player.h"
#include "game/Level.h"
#include "game/Scenario.h"
#include "game/NPC.h"
#include "game/Dialogue.h"
#include "game/Characters.h"

enum class GameState {
    Intro,       // Level intro dialogue
    Playing,
    BossFight,
    BossVictory, // Post-boss dialogue
    Won,         // Level complete
    GameWon,     // All levels done — final celebration
    Dead
};

class Game {
public:
    bool init();
    void run();
    void shutdown();

private:
    void update(float dt);
    void render();
    void resetPlayer();
    void loadLevel(int index);
    void nextLevel();
    void drawHUD();
    void drawLevelTitle();
    void renderer_drawStarAt(float x, float y, int size, Color c);

    // Game systems
    Engine   m_engine;
    Input    m_input;
    Renderer m_renderer;
    Physics  m_physics;
    Audio    m_audio;

    // Game objects
    Player    m_player;
    Scenario  m_scenario;
    Dialogue  m_dialogue;

    // Current level data (copied from scenario)
    LevelData m_currentLevel;
    int       m_levelIndex = 0;

    // State
    GameState m_state = GameState::Intro;
    float     m_time  = 0.0f;
    float     m_levelTitleTimer = 0.0f;
    int       m_totalCoins = 0;
    bool      m_bossTriggered = false;

    static constexpr int SCREEN_W = 800;
    static constexpr int SCREEN_H = 560;
};
