#pragma once

#include "game/Level.h"
#include "game/NPC.h"
#include "game/Dialogue.h"
#include "game/Characters.h"
#include <vector>
#include <string>

// The story: It's Monday evening. The stream is about to start, but
// someone has stolen the GO XLR voice changer! Without it, the soiree
// can't happen. You play as JDG, platforming through themed worlds
// to find each team member and ultimately recover the GO XLR.
//
// Level 1: "Le Salon de JDG" — Tutorial, meet Antoine
// Level 2: "Le Serveur Discord" — Meet Baghera, fight troll boss (Horty)
// Level 3: "L'Arene de ZeratoR" — Meet MisterMV, boss fight (ZeratoR tryhard mode)
// Level 4: "Le Stream Final" — Meet Etoiles, final boss (Mynthos, the thief!)

struct LevelData {
    std::string name;
    std::vector<Rect>  platforms;
    std::vector<Coin>  coins;
    std::vector<Spike> spikes;
    Vec2 playerStart;
    Rect goalZone;

    std::vector<NPC>  npcs;
    Boss boss;
    bool hasBoss = false;

    // Intro dialogue
    std::vector<DialogueLine> introDialogue;
    // Post-boss dialogue
    std::vector<DialogueLine> victoryDialogue;
};

class Scenario {
public:
    void init();

    int levelCount() const { return static_cast<int>(m_levels.size()); }
    LevelData& getLevel(int index) { return m_levels[index]; }
    const LevelData& getLevel(int index) const { return m_levels[index]; }

private:
    std::vector<LevelData> m_levels;

    void buildLevel1();
    void buildLevel2();
    void buildLevel3();
    void buildLevel4();
};
