#include "game/Level.h"
#include <cmath>

void Level::buildLevel() {
    platforms.clear();
    coins.clear();
    spikes.clear();

    // Ground segments with gaps
    platforms.push_back({0, 520, 300, 40});
    platforms.push_back({370, 520, 250, 40});
    platforms.push_back({700, 520, 400, 40});
    platforms.push_back({1200, 520, 300, 40});
    platforms.push_back({1600, 520, 500, 40});

    // Floating platforms
    platforms.push_back({150, 420, 100, 16});
    platforms.push_back({320, 350, 120, 16});
    platforms.push_back({520, 300, 100, 16});
    platforms.push_back({700, 380, 80,  16});
    platforms.push_back({850, 300, 120, 16});
    platforms.push_back({1050, 400, 100, 16});
    platforms.push_back({1250, 340, 120, 16});
    platforms.push_back({1450, 280, 80,  16});
    platforms.push_back({1600, 380, 100, 16});
    platforms.push_back({1800, 320, 120, 16});

    // Walls (boundaries)
    platforms.push_back({-20, 0, 20, 600});
    platforms.push_back({2100, 0, 20, 600});

    // Coins (now styled as Twitch subs/bits)
    coins.push_back({{180, 390}});
    coins.push_back({{360, 320}});
    coins.push_back({{550, 270}});
    coins.push_back({{730, 350}});
    coins.push_back({{880, 270}});
    coins.push_back({{1080, 370}});
    coins.push_back({{1290, 310}});
    coins.push_back({{1480, 250}});
    coins.push_back({{1830, 290}});
    coins.push_back({{420, 490}});

    // Spikes in gaps
    spikes.push_back({{305, 545, 60, 15}});
    spikes.push_back({{640, 545, 55, 15}});
    spikes.push_back({{1110, 545, 80, 15}});

    playerStart = {50, 460};
    goalZone = {1950, 420, 40, 100};
}

void Level::draw(Renderer& renderer) const {
    // Draw platforms — neon purple with orange glow top
    for (const auto& p : platforms) {
        // Main body (dark purple)
        renderer.drawRect(p, Color::tdlDarkPurple());
        // Neon top edge (orange glow)
        Rect topGlow = {p.x, p.y, p.w, std::min(p.h, 4.0f)};
        renderer.drawRect(topGlow, Color::tdlOrange());
        // Subtle purple highlight line below top
        if (p.h > 6) {
            Rect highlight = {p.x, p.y + 4, p.w, 2};
            renderer.drawRect(highlight, Color::tdlNeon());
        }
    }

    // Draw spikes — neon pink danger spikes
    for (const auto& s : spikes) {
        renderer.drawRect(s.bounds, Color::tdlPink());
        float triW = 12;
        for (float tx = s.bounds.x; tx < s.bounds.right(); tx += triW) {
            float w = std::min(triW, s.bounds.right() - tx);
            renderer.drawRect({tx + 2, s.bounds.y - 8, w - 4, 8}, Color::tdlPink());
        }
        // Glow effect underneath
        Rect glow = {s.bounds.x - 2, s.bounds.bottom(), s.bounds.w + 4, 3};
        renderer.drawRect(glow, {230, 80, 150, 80});
    }

    // Draw coins — yellow/orange Twitch-style gems
    for (const auto& c : coins) {
        if (!c.collected) {
            // Outer glow
            renderer.drawCircle(c.position, 11, {255, 210, 0, 60}, true);
            // Main gem
            renderer.drawCircle(c.position, 8, Color::tdlYellow(), true);
            // Inner diamond shape (small rects)
            renderer.drawRect({c.position.x - 3, c.position.y - 5, 6, 10}, Color::tdlOrange());
            renderer.drawRect({c.position.x - 5, c.position.y - 3, 10, 6}, Color::tdlOrange());
            // Shine
            renderer.drawRect({c.position.x - 2, c.position.y - 3, 2, 2}, Color::white());
        }
    }

    // Draw goal — Twitch-purple victory flag
    renderer.drawRect({goalZone.x + 16, goalZone.y, 6, goalZone.h}, Color::gray());
    // Flag body (Twitch purple)
    renderer.drawRect({goalZone.x + 22, goalZone.y, 30, 22}, Color::tdlPurple());
    // Flag accent stripe
    renderer.drawRect({goalZone.x + 22, goalZone.y + 8, 30, 4}, Color::tdlNeon());
    // Star on flag
    renderer.drawRect({goalZone.x + 33, goalZone.y + 3, 6, 6}, Color::tdlYellow());
}
