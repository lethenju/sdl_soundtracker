#include "game/NPC.h"
#include <cmath>

void drawNPC(Renderer& renderer, const NPC& npc) {
    if (!npc.entity.active) return;

    float bob = std::sin(npc.bobTimer * 2.0f) * 3.0f;
    Vec2 drawPos = {npc.entity.position.x, npc.entity.position.y + bob};

    drawCharacter(renderer, npc.character, drawPos);

    // Speech indicator if not yet talked (little "!" above head)
    if (!npc.talked) {
        float ex = drawPos.x + 12;
        float ey = drawPos.y - 16;
        renderer.drawRect({ex, ey, 6, 10}, Color::tdlYellow());
        renderer.drawRect({ex + 1, ey + 12, 4, 4}, Color::tdlYellow());
    }
}

void drawBoss(Renderer& renderer, const Boss& boss, float time) {
    if (!boss.entity.active || boss.defeated) return;

    float shake = boss.activated ? std::sin(time * 15.0f) * 2.0f : 0;
    Vec2 drawPos = {boss.entity.position.x + shake, boss.entity.position.y};

    // Boss is drawn bigger (48x64)
    auto v = getCharacterVisual(boss.character);

    // Dark aura
    renderer.drawRect({drawPos.x - 6, drawPos.y - 6, 60, 76}, {80, 20, 80, 100});

    // Body (larger)
    renderer.drawRect({drawPos.x, drawPos.y + 20, 48, 44}, v.bodyColor);

    // Head (larger)
    renderer.drawRect({drawPos.x + 6, drawPos.y, 36, 28}, {230, 190, 150});

    // Hair
    renderer.drawRect({drawPos.x + 4, drawPos.y - 4, 40, 10}, v.hairColor);

    // Cap
    if (v.hasCap) {
        renderer.drawRect({drawPos.x + 2, drawPos.y - 6, 44, 8}, v.accentColor);
    }

    // Angry eyes
    renderer.drawRect({drawPos.x + 10, drawPos.y + 8, 8, 8}, Color::white());
    renderer.drawRect({drawPos.x + 28, drawPos.y + 8, 8, 8}, Color::white());
    // Red pupils
    renderer.drawRect({drawPos.x + 13, drawPos.y + 10, 4, 5}, {255, 50, 50});
    renderer.drawRect({drawPos.x + 31, drawPos.y + 10, 4, 5}, {255, 50, 50});
    // Angry eyebrows
    renderer.drawRect({drawPos.x + 8, drawPos.y + 5, 10, 3}, v.hairColor);
    renderer.drawRect({drawPos.x + 28, drawPos.y + 5, 10, 3}, v.hairColor);

    // Mouth (angry)
    renderer.drawRect({drawPos.x + 16, drawPos.y + 20, 14, 4}, {180, 50, 50});

    // Accent
    renderer.drawRect({drawPos.x + 6, drawPos.y + 28, 36, 6}, v.accentColor);

    // Neon glow outline
    Color glow = Color::tdlPink();
    renderer.drawRect({drawPos.x - 2, drawPos.y - 2, 52, 2}, glow);
    renderer.drawRect({drawPos.x - 2, drawPos.y + 64, 52, 2}, glow);
    renderer.drawRect({drawPos.x - 2, drawPos.y, 2, 64}, glow);
    renderer.drawRect({drawPos.x + 48, drawPos.y, 2, 64}, glow);

    // Draw projectiles
    for (const auto& p : boss.projectiles) {
        if (!p.active) continue;
        renderer.drawCircle(p.position, 6, Color::tdlPink(), true);
        renderer.drawCircle(p.position, 4, Color::tdlOrange(), true);
    }
}

void drawBossHealthBar(Renderer& renderer, const Boss& boss, float camX, int screenW) {
    if (!boss.activated || boss.defeated) return;

    float barW = 200;
    float barH = 14;
    float barX = camX + (screenW - barW) / 2;
    float barY = 50;

    // Background
    renderer.drawRect({barX - 2, barY - 2, barW + 4, barH + 4}, Color::tdlPurple());
    renderer.drawRect({barX, barY, barW, barH}, {30, 15, 50});

    // Health fill
    float fillW = barW * (static_cast<float>(boss.hp) / boss.maxHp);
    renderer.drawRect({barX, barY, fillW, barH}, Color::tdlPink());

    // Shine
    renderer.drawRect({barX, barY, fillW, 3}, Color::tdlOrange());

    // Name blocks
    const char* name = getCharacterName(boss.character);
    for (int i = 0; name[i]; i++) {
        renderer.drawRect({barX + i * 7.0f, barY - 14, 5, 10}, Color::tdlYellow());
    }
}

void updateBoss(Boss& boss, Vec2 playerPos, float dt) {
    if (!boss.activated || boss.defeated) return;

    boss.phaseTimer += dt;
    boss.moveTimer += dt;
    boss.shootTimer += dt;

    // Patrol movement (back and forth)
    float speed = 80.0f + boss.phaseTimer * 5.0f; // gets faster over time
    boss.entity.velocity.x = std::sin(boss.moveTimer * 1.5f) * speed;
    boss.entity.position.x += boss.entity.velocity.x * dt;

    // Shoot projectiles towards player
    float shootInterval = 1.5f - std::min(boss.phaseTimer * 0.05f, 0.8f);
    if (boss.shootTimer >= shootInterval) {
        boss.shootTimer = 0;
        Vec2 dir = playerPos - boss.entity.position;
        float len = std::sqrt(dir.lengthSq());
        if (len > 0) {
            dir.x /= len;
            dir.y /= len;
        }
        boss.projectiles.push_back({
            {boss.entity.position.x + 24, boss.entity.position.y + 32},
            dir * 200.0f,
            true
        });
    }

    // Update projectiles
    for (auto& p : boss.projectiles) {
        if (!p.active) continue;
        p.position += p.velocity * dt;
        // Remove off-screen
        if (p.position.x < boss.entity.position.x - 600 ||
            p.position.x > boss.entity.position.x + 600 ||
            p.position.y < -50 || p.position.y > 700) {
            p.active = false;
        }
    }
}
