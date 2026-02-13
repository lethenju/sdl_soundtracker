#pragma once

#include "Vec2.h"
#include "Rect.h"
#include "Color.h"

// Lightweight entity with transform + optional physics + visual
struct Entity {
    Vec2  position;
    Vec2  size;
    Vec2  velocity;
    Color color = Color::white();
    bool  active = true;
    bool  isStatic = false;   // static entities don't move

    Rect bounds() const {
        return {position.x, position.y, size.x, size.y};
    }
};
