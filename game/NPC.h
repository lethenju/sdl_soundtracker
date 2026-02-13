#pragma once

#include "game/Characters.h"
#include "game/Dialogue.h"
#include "engine/Entity.h"
#include "engine/Renderer.h"
#include <vector>

struct NPC {
    Entity entity;
    CharacterID character;
    std::vector<DialogueLine> dialogue;
    bool talked = false;
    float bobTimer = 0;
};

struct Boss {
    Entity entity;
    CharacterID character;
    int   hp        = 3;
    int   maxHp     = 3;
    float moveTimer = 0;
    float shootTimer = 0;
    bool  defeated  = false;
    bool  activated = false;
    float phaseTimer = 0;

    // Boss projectiles
    struct Projectile {
        Vec2 position;
        Vec2 velocity;
        bool active = true;
    };
    std::vector<Projectile> projectiles;
};

void drawNPC(Renderer& renderer, const NPC& npc);
void drawBoss(Renderer& renderer, const Boss& boss, float time);
void drawBossHealthBar(Renderer& renderer, const Boss& boss, float camX, int screenW);
void updateBoss(Boss& boss, Vec2 playerPos, float dt);
