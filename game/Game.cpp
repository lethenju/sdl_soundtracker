#include "game/Game.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

bool Game::init() {
    if (!m_engine.init("La Team du Lundi - Le Platformer", SCREEN_W, SCREEN_H))
        return false;

    m_renderer.init(m_engine.renderer());
    m_audio.init();

    m_scenario.init();
    loadLevel(0);

    return true;
}

void Game::loadLevel(int index) {
    m_levelIndex = index;
    m_currentLevel = m_scenario.getLevel(index);
    m_bossTriggered = false;

    resetPlayer();

    // Start intro dialogue if any
    if (!m_currentLevel.introDialogue.empty()) {
        m_dialogue.start(m_currentLevel.introDialogue);
        m_state = GameState::Intro;
    } else {
        m_state = GameState::Playing;
    }

    m_levelTitleTimer = 3.0f;
}

void Game::nextLevel() {
    if (m_levelIndex + 1 < m_scenario.levelCount()) {
        loadLevel(m_levelIndex + 1);
    } else {
        m_state = GameState::GameWon;
    }
}

void Game::resetPlayer() {
    m_player.init(m_currentLevel.playerStart);
    m_player.coins = 0;

    // Reset coins
    for (auto& c : m_currentLevel.coins)
        c.collected = false;

    // Reset boss
    if (m_currentLevel.hasBoss) {
        m_currentLevel.boss.hp = m_currentLevel.boss.maxHp;
        m_currentLevel.boss.defeated = false;
        m_currentLevel.boss.activated = false;
        m_currentLevel.boss.projectiles.clear();
        m_currentLevel.boss.phaseTimer = 0;
        m_currentLevel.boss.moveTimer = 0;
        m_currentLevel.boss.shootTimer = 0;
    }

    // Reset NPCs
    for (auto& npc : m_currentLevel.npcs)
        npc.talked = false;
}

void Game::run() {
    Uint64 lastTime = SDL_GetPerformanceCounter();
    Uint64 freq = SDL_GetPerformanceFrequency();

    bool running = true;
    while (running) {
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = static_cast<float>(now - lastTime) / static_cast<float>(freq);
        lastTime = now;
        if (dt > 0.05f) dt = 0.05f;

        m_input.beginFrame();
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            m_input.processEvent(e);
        }

        if (m_input.quitRequested() || m_input.isKeyPressed(SDL_SCANCODE_ESCAPE)) {
            running = false;
            break;
        }

        m_time += dt;
        update(dt);
        render();
    }
}

void Game::update(float dt) {
    if (m_levelTitleTimer > 0) m_levelTitleTimer -= dt;

    // --- Intro dialogue ---
    if (m_state == GameState::Intro) {
        m_dialogue.update(m_input, m_audio, dt);
        if (!m_dialogue.isActive()) {
            m_state = GameState::Playing;
        }
        return;
    }

    // --- Boss victory dialogue ---
    if (m_state == GameState::BossVictory) {
        m_dialogue.update(m_input, m_audio, dt);
        if (!m_dialogue.isActive()) {
            m_state = GameState::Won;
        }
        return;
    }

    // --- Dead ---
    if (m_state == GameState::Dead) {
        if (m_input.isKeyPressed(SDL_SCANCODE_R)) {
            resetPlayer();
            m_state = GameState::Playing;
        }
        return;
    }

    // --- Won (level complete) ---
    if (m_state == GameState::Won) {
        if (m_input.isKeyPressed(SDL_SCANCODE_SPACE) || m_input.isKeyPressed(SDL_SCANCODE_RETURN)) {
            m_totalCoins += m_player.coins;
            nextLevel();
        }
        return;
    }

    // --- Game Won ---
    if (m_state == GameState::GameWon) {
        return; // just show final screen
    }

    // --- Playing / BossFight ---
    bool inBossFight = (m_state == GameState::BossFight);

    // Check if dialogue is active (NPC interaction)
    if (m_dialogue.isActive()) {
        m_dialogue.update(m_input, m_audio, dt);
        return;
    }

    // Player input
    m_player.handleInput(m_input, dt);

    // Audio for jumps
    if (m_input.isKeyPressed(SDL_SCANCODE_SPACE) || m_input.isKeyPressed(SDL_SCANCODE_UP) || m_input.isKeyPressed(SDL_SCANCODE_W)) {
        if (m_player.jumpCount == 1) m_audio.playJump();
        else if (m_player.jumpCount == 2) m_audio.playDoubleJump();
    }

    // Physics
    m_physics.applyGravity(m_player.entity, dt);
    m_physics.moveEntity(m_player.entity, dt);
    m_player.grounded = m_physics.resolveCollisions(
        m_player.entity, m_currentLevel.platforms);

    // Fall into pit
    if (m_player.entity.position.y > SCREEN_H + 50) {
        m_state = GameState::Dead;
        m_audio.playDeath();
        return;
    }

    // Coin collection
    Rect playerBounds = m_player.entity.bounds();
    for (auto& coin : m_currentLevel.coins) {
        if (coin.collected) continue;
        Rect coinRect = {coin.position.x - 8, coin.position.y - 8, 16, 16};
        if (playerBounds.overlaps(coinRect)) {
            coin.collected = true;
            m_player.coins++;
            m_audio.playCoin();
        }
    }

    // Spike check
    for (const auto& spike : m_currentLevel.spikes) {
        Rect expanded = {spike.bounds.x, spike.bounds.y - 6,
                         spike.bounds.w, spike.bounds.h + 6};
        if (playerBounds.overlaps(expanded)) {
            m_state = GameState::Dead;
            m_audio.playDeath();
            return;
        }
    }

    // NPC interaction (press E or Space near NPC)
    for (auto& npc : m_currentLevel.npcs) {
        if (npc.talked) continue;
        npc.bobTimer += dt;
        Rect npcBounds = npc.entity.bounds();
        Rect interactZone = {npcBounds.x - 20, npcBounds.y - 10,
                             npcBounds.w + 40, npcBounds.h + 10};
        if (playerBounds.overlaps(interactZone)) {
            if (m_input.isKeyPressed(SDL_SCANCODE_E) || m_input.isKeyPressed(SDL_SCANCODE_RETURN)) {
                npc.talked = true;
                m_dialogue.start(npc.dialogue);
            }
        }
    }

    // Boss logic
    if (m_currentLevel.hasBoss && !m_currentLevel.boss.defeated) {
        auto& boss = m_currentLevel.boss;

        // Activate boss when player gets close
        if (!boss.activated) {
            float dist = std::abs(m_player.entity.position.x - boss.entity.position.x);
            if (dist < 250) {
                boss.activated = true;
                m_bossTriggered = true;
                m_state = GameState::BossFight;
                m_audio.playBossAppear();
            }
        }

        if (boss.activated) {
            updateBoss(boss, m_player.entity.position, dt);

            // Check if player stomps boss (landing on top)
            Rect bossRect = boss.entity.bounds();
            if (playerBounds.overlaps(bossRect)) {
                // Player falling from above?
                float playerBottom = playerBounds.bottom();
                float bossTop = bossRect.top();
                if (m_player.entity.velocity.y > 0 && playerBottom < bossTop + 20) {
                    // Stomp!
                    boss.hp--;
                    m_player.entity.velocity.y = -400; // bounce
                    m_audio.playBossHit();
                    if (boss.hp <= 0) {
                        boss.defeated = true;
                        boss.entity.active = false;
                        m_audio.playWin();
                        if (!m_currentLevel.victoryDialogue.empty()) {
                            m_dialogue.start(m_currentLevel.victoryDialogue);
                            m_state = GameState::BossVictory;
                        } else {
                            m_state = GameState::Won;
                        }
                    }
                } else {
                    // Hit by boss body (not from top)
                    m_state = GameState::Dead;
                    m_audio.playDeath();
                    return;
                }
            }

            // Check projectiles hitting player
            for (auto& p : boss.projectiles) {
                if (!p.active) continue;
                Rect projRect = {p.position.x - 6, p.position.y - 6, 12, 12};
                if (playerBounds.overlaps(projRect)) {
                    m_state = GameState::Dead;
                    m_audio.playDeath();
                    return;
                }
            }
        }
    }

    // Goal zone (only if no boss, or boss defeated)
    if (!m_currentLevel.hasBoss || m_currentLevel.boss.defeated) {
        if (playerBounds.overlaps(m_currentLevel.goalZone)) {
            m_audio.playWin();
            if (!m_currentLevel.victoryDialogue.empty() && m_state != GameState::BossVictory) {
                m_dialogue.start(m_currentLevel.victoryDialogue);
                m_state = GameState::BossVictory;
            } else {
                m_state = GameState::Won;
            }
        }
    }

    // Camera
    float maxX = 0;
    for (const auto& p : m_currentLevel.platforms) {
        if (p.right() > maxX) maxX = p.right();
    }
    float camX = m_player.entity.position.x - SCREEN_W * 0.35f;
    camX = std::max(0.0f, std::min(camX, maxX - static_cast<float>(SCREEN_W)));
    m_renderer.setCameraOffset({camX, 0});
}

void Game::render() {
    m_renderer.clear(Color::tdlNightSky());
    float camX = m_renderer.cameraOffset().x;

    // Stars
    for (int i = 0; i < 40; i++) {
        float sx = static_cast<float>((i * 137 + 53) % 2400) - camX * 0.1f;
        float sy = static_cast<float>((i * 97 + 29) % 350);
        float twinkle = 0.5f + 0.5f * std::sin(m_time * 2.0f + i * 0.7f);
        uint8_t brightness = static_cast<uint8_t>(150 + twinkle * 105);
        Color starColor;
        if (i % 5 == 0)
            starColor = {brightness, static_cast<uint8_t>(brightness * 0.7f), brightness};
        else if (i % 7 == 0)
            starColor = {brightness, brightness, static_cast<uint8_t>(brightness * 0.6f)};
        else
            starColor = {brightness, brightness, brightness};
        int sz = (i % 3 == 0) ? 2 : 1;
        renderer_drawStarAt(sx, sy, sz, starColor);
    }

    // City silhouette
    for (int i = 0; i < 15; i++) {
        float bx = i * 180.0f - camX * 0.2f;
        float bh = 60 + (i * 47 % 80);
        float bw = 30 + (i * 31 % 50);
        float by = 520 - bh;
        Color buildingColor = {static_cast<uint8_t>(35 + (i * 13) % 20),
                               static_cast<uint8_t>(20 + (i * 7) % 15),
                               static_cast<uint8_t>(60 + (i * 11) % 30)};
        m_renderer.drawRect({bx + camX, by, bw, bh}, buildingColor);
        for (float wy = by + 8; wy < by + bh - 10; wy += 14) {
            for (float wx = bx + 6; wx < bx + bw - 8; wx += 12) {
                if (((int)(wx + wy) * 37) % 5 != 0) {
                    Color winColor;
                    int c = ((int)(wx * wy)) % 4;
                    if (c == 0) winColor = Color::tdlOrange();
                    else if (c == 1) winColor = Color::tdlYellow();
                    else if (c == 2) winColor = Color::tdlNeon();
                    else winColor = Color::tdlPink();
                    m_renderer.drawRect({wx + camX, wy, 5, 6}, winColor);
                }
            }
        }
    }

    // Draw platforms
    for (const auto& p : m_currentLevel.platforms) {
        m_renderer.drawRect(p, Color::tdlDarkPurple());
        Rect topGlow = {p.x, p.y, p.w, std::min(p.h, 4.0f)};
        m_renderer.drawRect(topGlow, Color::tdlOrange());
        if (p.h > 6) {
            m_renderer.drawRect({p.x, p.y + 4, p.w, 2}, Color::tdlNeon());
        }
    }

    // Draw spikes
    for (const auto& s : m_currentLevel.spikes) {
        m_renderer.drawRect(s.bounds, Color::tdlPink());
        float triW = 12;
        for (float tx = s.bounds.x; tx < s.bounds.right(); tx += triW) {
            float w = std::min(triW, s.bounds.right() - tx);
            m_renderer.drawRect({tx + 2, s.bounds.y - 8, w - 4, 8}, Color::tdlPink());
        }
    }

    // Draw coins
    for (const auto& c : m_currentLevel.coins) {
        if (!c.collected) {
            m_renderer.drawCircle(c.position, 11, {255, 210, 0, 60}, true);
            m_renderer.drawCircle(c.position, 8, Color::tdlYellow(), true);
            m_renderer.drawRect({c.position.x - 3, c.position.y - 5, 6, 10}, Color::tdlOrange());
            m_renderer.drawRect({c.position.x - 5, c.position.y - 3, 10, 6}, Color::tdlOrange());
            m_renderer.drawRect({c.position.x - 2, c.position.y - 3, 2, 2}, Color::white());
        }
    }

    // Draw goal
    m_renderer.drawRect({m_currentLevel.goalZone.x + 16, m_currentLevel.goalZone.y, 6, m_currentLevel.goalZone.h}, Color::gray());
    m_renderer.drawRect({m_currentLevel.goalZone.x + 22, m_currentLevel.goalZone.y, 30, 22}, Color::tdlPurple());
    m_renderer.drawRect({m_currentLevel.goalZone.x + 22, m_currentLevel.goalZone.y + 8, 30, 4}, Color::tdlNeon());
    m_renderer.drawRect({m_currentLevel.goalZone.x + 33, m_currentLevel.goalZone.y + 3, 6, 6}, Color::tdlYellow());

    // Draw NPCs
    for (const auto& npc : m_currentLevel.npcs) {
        drawNPC(m_renderer, npc);
    }

    // Draw Boss
    if (m_currentLevel.hasBoss && !m_currentLevel.boss.defeated) {
        drawBoss(m_renderer, m_currentLevel.boss, m_time);
    }

    // Draw player
    m_player.draw(m_renderer);

    // Draw boss health bar
    if (m_currentLevel.hasBoss) {
        drawBossHealthBar(m_renderer, m_currentLevel.boss, camX, SCREEN_W);
    }

    // HUD
    drawHUD();

    // Level title
    if (m_levelTitleTimer > 0) {
        drawLevelTitle();
    }

    // Dialogue box (on top of everything)
    m_dialogue.draw(m_renderer, camX, SCREEN_W);

    // State overlays
    if (m_state == GameState::Won) {
        Rect banner = {static_cast<float>(SCREEN_W / 2 - 140 + camX), 180, 280, 80};
        m_renderer.drawRect(banner, Color::tdlPurple());
        m_renderer.drawRect({banner.x, banner.y, banner.w, 4}, Color::tdlYellow());
        m_renderer.drawRect({banner.x, banner.bottom() - 4, banner.w, 4}, Color::tdlYellow());
        // Star
        float cx = banner.x + banner.w / 2;
        float cy = banner.y + banner.h / 2 - 6;
        m_renderer.drawRect({cx - 8, cy - 8, 16, 16}, Color::tdlYellow());
        m_renderer.drawRect({cx - 12, cy - 4, 24, 8}, Color::tdlYellow());
        m_renderer.drawRect({cx - 4, cy - 12, 8, 24}, Color::tdlYellow());
        // "SPACE" hint
        Rect spaceHint = {cx - 20, banner.bottom() - 24, 40, 16};
        m_renderer.drawRect(spaceHint, Color::tdlDarkPurple());
        m_renderer.drawRect({spaceHint.x + 4, spaceHint.y + 4, 32, 8}, Color::tdlNeon());
    }

    if (m_state == GameState::Dead) {
        Rect banner = {static_cast<float>(SCREEN_W / 2 - 110 + camX), 190, 220, 70};
        m_renderer.drawRect(banner, {80, 20, 20, 210});
        m_renderer.drawRect({banner.x + 3, banner.y + 3, banner.w - 6, banner.h - 6},
                            Color::tdlPink(), false);
        float cx = banner.x + banner.w / 2;
        float cy = banner.y + banner.h / 2;
        for (int d = -8; d <= 8; d++) {
            m_renderer.drawRect({cx + d - 1, cy + d - 1, 3, 3}, Color::tdlPink());
            m_renderer.drawRect({cx - d - 1, cy + d - 1, 3, 3}, Color::tdlPink());
        }
        // R hint
        Rect rBox = {cx - 18, banner.bottom() + 10, 36, 36};
        m_renderer.drawRect(rBox, Color::tdlPurple());
        m_renderer.drawRect({rBox.x + 2, rBox.y + 2, 32, 32}, Color::tdlDarkPurple());
        m_renderer.drawRect({rBox.x + 8, rBox.y + 6, 4, 24}, Color::tdlOrange());
        m_renderer.drawRect({rBox.x + 12, rBox.y + 6, 14, 4}, Color::tdlOrange());
        m_renderer.drawRect({rBox.x + 22, rBox.y + 10, 4, 4}, Color::tdlOrange());
        m_renderer.drawRect({rBox.x + 12, rBox.y + 14, 14, 4}, Color::tdlOrange());
        m_renderer.drawRect({rBox.x + 16, rBox.y + 18, 4, 12}, Color::tdlOrange());
    }

    if (m_state == GameState::GameWon) {
        // Final celebration screen
        Rect bg = {camX, 0, static_cast<float>(SCREEN_W), static_cast<float>(SCREEN_H)};
        m_renderer.drawRect(bg, {20, 10, 40, 200});

        // Draw all characters in a row
        float startX = camX + 80;
        float charY = 280;
        for (int i = 0; i < static_cast<int>(CharacterID::Count); i++) {
            drawCharacter(m_renderer, static_cast<CharacterID>(i),
                         {startX + i * 80.0f, charY});
        }

        // Victory banner
        Rect banner = {camX + SCREEN_W / 2 - 180.0f, 100, 360, 80};
        m_renderer.drawRect(banner, Color::tdlPurple());
        m_renderer.drawRect({banner.x, banner.y, banner.w, 5}, Color::tdlYellow());
        m_renderer.drawRect({banner.x, banner.bottom() - 5, banner.w, 5}, Color::tdlYellow());
        m_renderer.drawRect({banner.x, banner.y + 5, 5, banner.h - 10}, Color::tdlYellow());
        m_renderer.drawRect({banner.right() - 5, banner.y + 5, 5, banner.h - 10}, Color::tdlYellow());

        // Big star
        float scx = banner.x + banner.w / 2;
        float scy = banner.y + banner.h / 2;
        m_renderer.drawRect({scx - 14, scy - 14, 28, 28}, Color::tdlYellow());
        m_renderer.drawRect({scx - 20, scy - 6, 40, 12}, Color::tdlYellow());
        m_renderer.drawRect({scx - 6, scy - 20, 12, 40}, Color::tdlYellow());

        // Coin total
        float coinY = 220;
        m_renderer.drawCircle({camX + SCREEN_W / 2.0f - 30, coinY}, 10, Color::tdlYellow(), true);
        for (int i = 0; i < std::min(m_totalCoins + m_player.coins, 20); i++) {
            m_renderer.drawRect({camX + SCREEN_W / 2.0f - 10 + i * 12.0f, coinY - 6, 8, 12},
                               Color::tdlOrange());
        }

        // Confetti-like particles
        for (int i = 0; i < 30; i++) {
            float px = camX + static_cast<float>((i * 137 + 53) % SCREEN_W);
            float py = static_cast<float>((i * 97 + 29) % SCREEN_H);
            py += std::sin(m_time * 2.0f + i) * 20;
            Color confetti;
            switch (i % 4) {
                case 0: confetti = Color::tdlOrange(); break;
                case 1: confetti = Color::tdlYellow(); break;
                case 2: confetti = Color::tdlPink(); break;
                default: confetti = Color::tdlNeon(); break;
            }
            m_renderer.drawRect({px, py, 6, 6}, confetti);
        }
    }

    m_renderer.present();
}

void Game::renderer_drawStarAt(float x, float y, int size, Color c) {
    float camX = m_renderer.cameraOffset().x;
    m_renderer.drawRect({x + camX, y, static_cast<float>(size), static_cast<float>(size)}, c);
}

void Game::drawLevelTitle() {
    float camX = m_renderer.cameraOffset().x;
    float alpha = std::min(m_levelTitleTimer, 1.0f);
    uint8_t a = static_cast<uint8_t>(alpha * 200);

    Rect bg = {camX + SCREEN_W / 2 - 160.0f, 60, 320, 50};
    m_renderer.drawRect(bg, {20, 10, 40, a});
    m_renderer.drawRect({bg.x, bg.y, bg.w, 3}, {255, 165, 30, a});
    m_renderer.drawRect({bg.x, bg.bottom() - 3, bg.w, 3}, {255, 165, 30, a});

    // Level number
    float numX = bg.x + 20;
    float numY = bg.y + 12;
    m_renderer.drawRect({numX, numY, 14, 20}, Color::tdlYellow());
    m_renderer.drawRect({numX + 20, numY, 8, 20}, Color::tdlOrange());

    // Level name as pixel blocks
    const char* name = m_currentLevel.name.c_str();
    float textX = bg.x + 60;
    float textY = bg.y + 16;
    for (int i = 0; name[i]; i++) {
        if (name[i] != ' ') {
            m_renderer.drawRect({textX + i * 7.0f, textY, 5, 12}, Color::white());
        }
    }
}

void Game::drawHUD() {
    float camX = m_renderer.cameraOffset().x;

    // HUD background strip
    m_renderer.drawRect({camX, 0, static_cast<float>(SCREEN_W), 36}, {15, 10, 35, 180});

    // Coin icon
    float ix = 14 + camX;
    float iy = 18;
    m_renderer.drawRect({ix - 5, iy - 3, 10, 6}, Color::tdlYellow());
    m_renderer.drawRect({ix - 3, iy - 5, 6, 10}, Color::tdlYellow());

    // Coin count
    for (int i = 0; i < m_player.coins; i++) {
        Rect bar = {34.0f + i * 14.0f + camX, 10, 10, 16};
        m_renderer.drawRect(bar, Color::tdlOrange());
        m_renderer.drawRect({bar.x + 2, bar.y + 2, 6, 4}, Color::tdlYellow());
    }

    // Level indicator
    float rx = SCREEN_W - 80.0f + camX;
    m_renderer.drawRect({rx, 8, 70, 20}, Color::tdlPurple());
    m_renderer.drawRect({rx + 2, 10, 66, 16}, Color::tdlDarkPurple());
    // Level dots
    for (int i = 0; i < m_scenario.levelCount(); i++) {
        Color dotColor = (i <= m_levelIndex) ? Color::tdlOrange() : Color::gray();
        m_renderer.drawRect({rx + 10 + i * 16.0f, 14, 10, 8}, dotColor);
    }
}

void Game::shutdown() {
    m_audio.shutdown();
    m_engine.shutdown();
}
