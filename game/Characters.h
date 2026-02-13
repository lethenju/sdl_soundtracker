#pragma once

#include "engine/Renderer.h"
#include "engine/Rect.h"
#include "engine/Color.h"
#include "engine/Vec2.h"
#include <string>

// Each TDL member has a unique look drawn procedurally
enum class CharacterID {
    JDG,            // Joueur du Grenier — retro gaming legend
    Antoine,        // Antoine Daniel — voice changer chaos master
    MisterMV,       // MisterMV — the chill wise one
    ZeratoR,        // ZeratoR — competitive tryhard
    Baghera,        // Baghera Jones — chaotic energy
    Etoiles,        // Etoiles — the improv comedian
    Horty,          // Horty — the troll
    Mynthos,        // Mynthos — the sneaky one
    Count
};

struct CharacterVisual {
    Color bodyColor;
    Color accentColor;
    Color hairColor;
    bool hasGlasses = false;
    bool hasBeard   = false;
    bool hasCap     = false;
};

CharacterVisual getCharacterVisual(CharacterID id);
const char* getCharacterName(CharacterID id);

// Draw a character at a given position (32x48 sprite-like)
void drawCharacter(Renderer& renderer, CharacterID id, Vec2 pos, bool flipX = false);

// Draw a smaller character portrait for dialogue box (24x24)
void drawPortrait(Renderer& renderer, CharacterID id, Vec2 pos);
