#include "engine/Physics.h"
#include <cmath>
#include <algorithm>

void Physics::applyGravity(Entity& e, float dt) const {
    if (!e.isStatic) {
        e.velocity.y += gravity * dt;
    }
}

void Physics::moveEntity(Entity& e, float dt) const {
    if (!e.isStatic) {
        e.position += e.velocity * dt;
    }
}

CollisionInfo Physics::checkCollision(const Rect& a, const Rect& b) const {
    CollisionInfo info;
    if (!a.overlaps(b)) return info;

    info.collided = true;

    float overlapLeft   = a.right()  - b.left();
    float overlapRight  = b.right()  - a.left();
    float overlapTop    = a.bottom() - b.top();
    float overlapBottom = b.bottom() - a.top();

    // Find smallest overlap axis
    float minOverlapX = (overlapLeft < overlapRight) ? -overlapLeft : overlapRight;
    float minOverlapY = (overlapTop < overlapBottom) ? -overlapTop  : overlapBottom;

    if (std::abs(minOverlapX) < std::abs(minOverlapY)) {
        info.overlap = {minOverlapX, 0};
        info.fromLeft  = minOverlapX > 0;
        info.fromRight = minOverlapX < 0;
    } else {
        info.overlap = {0, minOverlapY};
        info.fromTop    = minOverlapY > 0;
        info.fromBottom = minOverlapY < 0;
    }

    return info;
}

bool Physics::resolveCollisions(Entity& entity, const std::vector<Rect>& statics) {
    bool grounded = false;

    for (const auto& platform : statics) {
        auto info = checkCollision(entity.bounds(), platform);
        if (!info.collided) continue;

        entity.position += info.overlap;

        if (info.fromBottom) {
            // Landed on top of platform
            if (entity.velocity.y > 0) entity.velocity.y = 0;
            grounded = true;
        }
        if (info.fromTop) {
            // Hit ceiling
            if (entity.velocity.y < 0) entity.velocity.y = 0;
        }
        if (info.fromLeft || info.fromRight) {
            entity.velocity.x = 0;
        }
    }

    return grounded;
}
