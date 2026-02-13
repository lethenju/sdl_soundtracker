#include "game/Player.h"

void Player::init(Vec2 startPos) {
    entity.position = startPos;
    entity.size     = {28, 40};
    entity.color    = Color::tdlOrange();
    entity.isStatic = false;
}

void Player::handleInput(const Input& input, float dt) {
    // Horizontal movement
    entity.velocity.x = 0;
    if (input.isKeyDown(SDL_SCANCODE_LEFT) || input.isKeyDown(SDL_SCANCODE_A)) {
        entity.velocity.x = -moveSpeed;
    }
    if (input.isKeyDown(SDL_SCANCODE_RIGHT) || input.isKeyDown(SDL_SCANCODE_D)) {
        entity.velocity.x = moveSpeed;
    }

    // Jump (with double jump)
    if (grounded) {
        jumpCount = 0;
    }
    if (input.isKeyPressed(SDL_SCANCODE_SPACE) || input.isKeyPressed(SDL_SCANCODE_UP) || input.isKeyPressed(SDL_SCANCODE_W)) {
        if (jumpCount < maxJumps) {
            entity.velocity.y = jumpForce;
            jumpCount++;
            grounded = false;
        }
    }
}

void Player::draw(Renderer& renderer) const {
    // Body (TDL orange)
    renderer.drawRect(entity.bounds(), entity.color);

    // Darker outline on top/bottom
    Rect b = entity.bounds();
    renderer.drawRect({b.x, b.y, b.w, 3}, Color::tdlWarm());
    renderer.drawRect({b.x, b.bottom() - 3, b.w, 3}, Color::tdlWarm());

    // Eyes (big, expressive — streaming character style)
    float ex = entity.position.x + 5;
    float ey = entity.position.y + 10;
    // Eye whites
    renderer.drawRect({ex, ey, 8, 8}, Color::white());
    renderer.drawRect({ex + 12, ey, 8, 8}, Color::white());
    // Pupils
    renderer.drawRect({ex + 3, ey + 3, 4, 4}, Color::tdlDarkPurple());
    renderer.drawRect({ex + 15, ey + 3, 4, 4}, Color::tdlDarkPurple());
    // Glint
    renderer.drawRect({ex + 5, ey + 2, 2, 2}, Color::white());
    renderer.drawRect({ex + 17, ey + 2, 2, 2}, Color::white());

    // Mouth (little grin)
    renderer.drawRect({ex + 4, ey + 14, 10, 2}, Color::tdlDarkPurple());
    renderer.drawRect({ex + 12, ey + 12, 3, 2}, Color::tdlDarkPurple());
}
