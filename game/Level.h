#pragma once

#include "engine/Rect.h"
#include "engine/Color.h"
#include "engine/Renderer.h"
#include "engine/Vec2.h"
#include <vector>

struct Coin {
    Vec2 position;
    bool collected = false;
};

struct Spike {
    Rect bounds;
};

class Level {
public:
    std::vector<Rect>  platforms;
    std::vector<Coin>  coins;
    std::vector<Spike> spikes;
    Vec2 playerStart;
    Rect goalZone;

    void buildLevel();
    void draw(Renderer& renderer) const;

    std::vector<Rect>& getColliders() { return platforms; }
};
