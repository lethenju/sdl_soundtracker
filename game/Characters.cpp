#include "game/Characters.h"

CharacterVisual getCharacterVisual(CharacterID id) {
    switch (id) {
        case CharacterID::JDG:
            return {{200, 50, 50}, {255, 220, 50}, {80, 50, 30}, true, true, false};
        case CharacterID::Antoine:
            return {{60, 60, 180}, {255, 100, 50}, {40, 30, 20}, false, true, false};
        case CharacterID::MisterMV:
            return {{80, 160, 80}, {200, 200, 200}, {60, 60, 60}, false, true, true};
        case CharacterID::ZeratoR:
            return {{50, 50, 50}, {255, 50, 50}, {30, 30, 30}, false, false, true};
        case CharacterID::Baghera:
            return {{180, 50, 120}, {255, 180, 50}, {150, 80, 40}, false, false, false};
        case CharacterID::Etoiles:
            return {{255, 180, 30}, {100, 65, 165}, {200, 170, 50}, false, false, false};
        case CharacterID::Horty:
            return {{100, 65, 165}, {255, 165, 30}, {80, 50, 30}, true, false, false};
        case CharacterID::Mynthos:
            return {{40, 120, 100}, {180, 255, 180}, {60, 40, 30}, false, false, true};
        default:
            return {{200, 200, 200}, {100, 100, 100}, {50, 50, 50}, false, false, false};
    }
}

const char* getCharacterName(CharacterID id) {
    switch (id) {
        case CharacterID::JDG:      return "JDG";
        case CharacterID::Antoine:  return "Antoine Daniel";
        case CharacterID::MisterMV: return "MisterMV";
        case CharacterID::ZeratoR:  return "ZeratoR";
        case CharacterID::Baghera:  return "Baghera Jones";
        case CharacterID::Etoiles:  return "Etoiles";
        case CharacterID::Horty:    return "Horty";
        case CharacterID::Mynthos:  return "Mynthos";
        default: return "???";
    }
}

void drawCharacter(Renderer& renderer, CharacterID id, Vec2 pos, bool flipX) {
    auto v = getCharacterVisual(id);
    float x = pos.x;
    float y = pos.y;

    // Body (32x48)
    renderer.drawRect({x, y + 16, 32, 32}, v.bodyColor);

    // Head
    renderer.drawRect({x + 4, y, 24, 20}, {230, 190, 150});

    // Hair
    renderer.drawRect({x + 2, y - 2, 28, 8}, v.hairColor);

    // Cap
    if (v.hasCap) {
        renderer.drawRect({x, y - 4, 32, 6}, v.accentColor);
        float brimX = flipX ? x - 4 : x + 16;
        renderer.drawRect({brimX, y - 2, 16, 4}, v.accentColor);
    }

    // Eyes
    float eyeL = flipX ? x + 17 : x + 8;
    float eyeR = flipX ? x + 10 : x + 17;
    renderer.drawRect({eyeL, y + 6, 5, 5}, Color::white());
    renderer.drawRect({eyeR, y + 6, 5, 5}, Color::white());
    float pupilOff = flipX ? 0 : 2;
    renderer.drawRect({eyeL + pupilOff, y + 8, 3, 3}, Color::black());
    renderer.drawRect({eyeR + pupilOff, y + 8, 3, 3}, Color::black());

    // Glasses
    if (v.hasGlasses) {
        renderer.drawRect({eyeL - 1, y + 5, 7, 7}, Color::black(), false);
        renderer.drawRect({eyeR - 1, y + 5, 7, 7}, Color::black(), false);
        renderer.drawRect({eyeL + 6, y + 7, eyeR - eyeL - 6, 2}, Color::black());
    }

    // Beard
    if (v.hasBeard) {
        renderer.drawRect({x + 8, y + 14, 16, 6}, {v.hairColor.r, v.hairColor.g, v.hairColor.b, 180});
    }

    // Mouth
    renderer.drawRect({x + 12, y + 14, 8, 2}, {180, 80, 80});

    // Accent stripe on body
    renderer.drawRect({x + 4, y + 20, 24, 4}, v.accentColor);

    // Legs
    renderer.drawRect({x + 6, y + 42, 8, 6}, {60, 60, 100});
    renderer.drawRect({x + 18, y + 42, 8, 6}, {60, 60, 100});

    // Arms
    renderer.drawRect({x - 2, y + 20, 4, 16}, v.bodyColor);
    renderer.drawRect({x + 30, y + 20, 4, 16}, v.bodyColor);
}

void drawPortrait(Renderer& renderer, CharacterID id, Vec2 pos) {
    auto v = getCharacterVisual(id);
    float x = pos.x;
    float y = pos.y;

    // Mini head background
    renderer.drawRect({x, y, 28, 28}, Color::tdlDarkPurple());
    renderer.drawRect({x + 1, y + 1, 26, 26}, {230, 190, 150});

    // Mini hair
    renderer.drawRect({x + 1, y + 1, 26, 8}, v.hairColor);

    // Mini cap
    if (v.hasCap) {
        renderer.drawRect({x, y, 28, 6}, v.accentColor);
    }

    // Mini eyes
    renderer.drawRect({x + 5, y + 10, 4, 4}, Color::white());
    renderer.drawRect({x + 17, y + 10, 4, 4}, Color::white());
    renderer.drawRect({x + 6, y + 11, 2, 2}, Color::black());
    renderer.drawRect({x + 18, y + 11, 2, 2}, Color::black());

    // Mini glasses
    if (v.hasGlasses) {
        renderer.drawRect({x + 4, y + 9, 6, 6}, Color::black(), false);
        renderer.drawRect({x + 16, y + 9, 6, 6}, Color::black(), false);
    }

    // Mini mouth
    renderer.drawRect({x + 10, y + 18, 8, 2}, {180, 80, 80});

    // Body color stripe at bottom
    renderer.drawRect({x, y + 24, 28, 4}, v.bodyColor);
}
