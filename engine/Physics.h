#pragma once

#include "Entity.h"
#include <vector>

struct CollisionInfo {
    bool collided = false;
    Vec2 overlap;       // penetration vector
    bool fromTop    = false;
    bool fromBottom = false;
    bool fromLeft   = false;
    bool fromRight  = false;
};

class Physics {
public:
    float gravity = 980.0f;  // pixels/s^2

    void applyGravity(Entity& e, float dt) const;
    void moveEntity(Entity& e, float dt) const;

    CollisionInfo checkCollision(const Rect& a, const Rect& b) const;

    // Resolve a moving entity against a list of static platforms.
    // Returns true if entity is standing on something (grounded).
    bool resolveCollisions(Entity& entity, const std::vector<Rect>& statics);
};
