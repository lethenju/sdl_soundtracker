#pragma once

#include "engine/Entity.h"
#include "engine/Input.h"
#include "engine/Renderer.h"

class Player {
public:
    Entity entity;
    bool grounded = false;

    float moveSpeed  = 300.0f;
    float jumpForce  = -500.0f;
    int   jumpCount  = 0;
    int   maxJumps   = 2;      // double jump
    int   coins      = 0;

    void init(Vec2 startPos);
    void handleInput(const Input& input, float dt);
    void draw(Renderer& renderer) const;
};
