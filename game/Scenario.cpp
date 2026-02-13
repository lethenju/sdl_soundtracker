#include "game/Scenario.h"

void Scenario::init() {
    m_levels.clear();
    m_levels.resize(4);
    buildLevel1();
    buildLevel2();
    buildLevel3();
    buildLevel4();
}

void Scenario::buildLevel1() {
    auto& L = m_levels[0];
    L.name = "Le Salon de JDG";

    // Ground
    L.platforms.push_back({0, 520, 500, 40});
    L.platforms.push_back({580, 520, 400, 40});
    L.platforms.push_back({1060, 520, 500, 40});

    // Floating platforms
    L.platforms.push_back({200, 430, 100, 16});
    L.platforms.push_back({400, 380, 120, 16});
    L.platforms.push_back({650, 340, 100, 16});
    L.platforms.push_back({880, 400, 120, 16});
    L.platforms.push_back({1100, 350, 100, 16});
    L.platforms.push_back({1300, 420, 120, 16});

    // Walls
    L.platforms.push_back({-20, 0, 20, 600});
    L.platforms.push_back({1560, 0, 20, 600});

    // Coins
    L.coins.push_back({{230, 400}});
    L.coins.push_back({{440, 350}});
    L.coins.push_back({{680, 310}});
    L.coins.push_back({{920, 370}});
    L.coins.push_back({{1130, 320}});

    // No spikes — tutorial level
    L.spikes.push_back({{510, 545, 60, 15}});

    L.playerStart = {50, 460};
    L.goalZone = {1400, 420, 40, 100};

    // NPC: Antoine at the middle of the level
    NPC antoine;
    antoine.entity.position = {700, 472};
    antoine.entity.size = {32, 48};
    antoine.entity.isStatic = true;
    antoine.entity.active = true;
    antoine.character = CharacterID::Antoine;
    antoine.dialogue = {
        {CharacterID::Antoine, "Ah JDG ! Tu tombes bien..."},
        {CharacterID::Antoine, "Quelqu'un a vole le GO XLR ! Sans lui, pas de soiree du lundi !"},
        {CharacterID::JDG, "QUOI ?! Mais c'est lundi ce soir ! Faut le retrouver !"},
        {CharacterID::Antoine, "J'ai vu Mynthos trainer avec un air suspect... Cherche les autres, ils ont peut-etre des indices."},
        {CharacterID::JDG, "OK je fonce. La Team du Lundi compte sur moi !"},
    };
    L.npcs.push_back(antoine);

    L.hasBoss = false;

    L.introDialogue = {
        {CharacterID::JDG, "Bon, c'est lundi soir. Il est 20h. L'heure de lancer le stream..."},
        {CharacterID::JDG, "Attends... OU EST LE GO XLR ?!"},
    };

    L.victoryDialogue = {};
}

void Scenario::buildLevel2() {
    auto& L = m_levels[1];
    L.name = "Le Serveur Discord";

    // Ground with more gaps
    L.platforms.push_back({0, 520, 250, 40});
    L.platforms.push_back({340, 520, 200, 40});
    L.platforms.push_back({630, 520, 250, 40});
    L.platforms.push_back({980, 520, 200, 40});
    L.platforms.push_back({1280, 520, 300, 40});
    L.platforms.push_back({1700, 520, 400, 40});

    // Floating
    L.platforms.push_back({150, 430, 80, 16});
    L.platforms.push_back({300, 360, 100, 16});
    L.platforms.push_back({500, 300, 80, 16});
    L.platforms.push_back({700, 380, 100, 16});
    L.platforms.push_back({900, 320, 80, 16});
    L.platforms.push_back({1100, 400, 100, 16});
    L.platforms.push_back({1300, 340, 80, 16});
    L.platforms.push_back({1500, 280, 100, 16});
    L.platforms.push_back({1700, 380, 120, 16});
    L.platforms.push_back({1900, 300, 100, 16});

    // Boss arena platform
    L.platforms.push_back({1850, 440, 250, 16});

    // Walls
    L.platforms.push_back({-20, 0, 20, 600});
    L.platforms.push_back({2100, 0, 20, 600});

    // Coins
    L.coins.push_back({{180, 400}});
    L.coins.push_back({{340, 330}});
    L.coins.push_back({{530, 270}});
    L.coins.push_back({{740, 350}});
    L.coins.push_back({{930, 290}});
    L.coins.push_back({{1140, 370}});
    L.coins.push_back({{1340, 310}});
    L.coins.push_back({{1540, 250}});

    // Spikes
    L.spikes.push_back({{255, 545, 80, 15}});
    L.spikes.push_back({{545, 545, 80, 15}});
    L.spikes.push_back({{885, 545, 90, 15}});
    L.spikes.push_back({{1185, 545, 90, 15}});

    L.playerStart = {50, 460};
    L.goalZone = {2020, 420, 40, 100};

    // NPC: Baghera
    NPC baghera;
    baghera.entity.position = {650, 472};
    baghera.entity.size = {32, 48};
    baghera.entity.isStatic = true;
    baghera.entity.active = true;
    baghera.character = CharacterID::Baghera;
    baghera.dialogue = {
        {CharacterID::Baghera, "JDG ! J'etais en train de lurk tranquille et j'ai vu Horty qui trollait dans le Discord !"},
        {CharacterID::JDG, "Il sait peut-etre quelque chose sur le GO XLR..."},
        {CharacterID::Baghera, "Fais gaffe, il est en mode troll maximum ce soir !"},
    };
    L.npcs.push_back(baghera);

    // Boss: Horty (the troll)
    L.hasBoss = true;
    L.boss.entity.position = {1920, 376};
    L.boss.entity.size = {48, 64};
    L.boss.entity.isStatic = true;
    L.boss.entity.active = true;
    L.boss.character = CharacterID::Horty;
    L.boss.hp = 3;
    L.boss.maxHp = 3;

    L.introDialogue = {
        {CharacterID::JDG, "Le serveur Discord... C'est le bazar comme d'habitude."},
    };

    L.victoryDialogue = {
        {CharacterID::Horty, "OK OK j'avoue, c'etait drole mais c'est pas moi qui ai le GO XLR !"},
        {CharacterID::Horty, "J'ai vu ZeratoR en mode tryhard dans l'arene... Va voir la-bas !"},
        {CharacterID::JDG, "Merci... je crois. Allez, next !"},
    };
}

void Scenario::buildLevel3() {
    auto& L = m_levels[2];
    L.name = "L'Arene de ZeratoR";

    // Ground
    L.platforms.push_back({0, 520, 200, 40});
    L.platforms.push_back({300, 520, 180, 40});
    L.platforms.push_back({580, 520, 200, 40});
    L.platforms.push_back({900, 520, 180, 40});
    L.platforms.push_back({1200, 520, 200, 40});
    L.platforms.push_back({1500, 520, 200, 40});
    L.platforms.push_back({1800, 520, 400, 40});

    // Floating
    L.platforms.push_back({100, 420, 80, 16});
    L.platforms.push_back({250, 340, 100, 16});
    L.platforms.push_back({430, 280, 80, 16});
    L.platforms.push_back({600, 380, 80, 16});
    L.platforms.push_back({780, 300, 100, 16});
    L.platforms.push_back({950, 360, 80, 16});
    L.platforms.push_back({1100, 280, 100, 16});
    L.platforms.push_back({1300, 400, 80, 16});
    L.platforms.push_back({1450, 320, 100, 16});
    L.platforms.push_back({1650, 260, 80, 16});

    // Boss arena
    L.platforms.push_back({1900, 420, 250, 16});

    // Walls
    L.platforms.push_back({-20, 0, 20, 600});
    L.platforms.push_back({2200, 0, 20, 600});

    // Coins
    L.coins.push_back({{130, 390}});
    L.coins.push_back({{280, 310}});
    L.coins.push_back({{460, 250}});
    L.coins.push_back({{630, 350}});
    L.coins.push_back({{810, 270}});
    L.coins.push_back({{980, 330}});
    L.coins.push_back({{1130, 250}});

    // Spikes (more dangerous)
    L.spikes.push_back({{205, 545, 90, 15}});
    L.spikes.push_back({{485, 545, 90, 15}});
    L.spikes.push_back({{785, 545, 110, 15}});
    L.spikes.push_back({{1085, 545, 110, 15}});
    L.spikes.push_back({{1405, 545, 90, 15}});
    L.spikes.push_back({{1705, 545, 90, 15}});

    L.playerStart = {50, 460};
    L.goalZone = {2100, 420, 40, 100};

    // NPC: MisterMV
    NPC misterMV;
    misterMV.entity.position = {580, 472};
    misterMV.entity.size = {32, 48};
    misterMV.entity.isStatic = true;
    misterMV.entity.active = true;
    misterMV.character = CharacterID::MisterMV;
    misterMV.dialogue = {
        {CharacterID::MisterMV, "Yo Fred. Tu cherches le GO XLR aussi ?"},
        {CharacterID::JDG, "Ouais ! T'as vu quelque chose ?"},
        {CharacterID::MisterMV, "ZeratoR est en PLS dans l'arene. Il croit que c'est un tournoi ou un truc du genre..."},
        {CharacterID::MisterMV, "Fais gaffe, il est en mode tryhard ultime. Saute lui sur la tete pour le calmer."},
    };
    L.npcs.push_back(misterMV);

    // Boss: ZeratoR
    L.hasBoss = true;
    L.boss.entity.position = {1970, 356};
    L.boss.entity.size = {48, 64};
    L.boss.entity.isStatic = true;
    L.boss.entity.active = true;
    L.boss.character = CharacterID::ZeratoR;
    L.boss.hp = 4;
    L.boss.maxHp = 4;

    L.introDialogue = {
        {CharacterID::JDG, "L'arene de ZeratoR... Ca sent le tryhard a plein nez."},
    };

    L.victoryDialogue = {
        {CharacterID::ZeratoR, "GG... Je me suis un peu emporte. C'est l'esprit de competition."},
        {CharacterID::JDG, "T'as vu le GO XLR ?"},
        {CharacterID::ZeratoR, "Non mais Etoiles m'a dit un truc bizarre... Va le voir au stream final."},
    };
}

void Scenario::buildLevel4() {
    auto& L = m_levels[3];
    L.name = "Le Stream Final";

    // Ground
    L.platforms.push_back({0, 520, 200, 40});
    L.platforms.push_back({320, 520, 150, 40});
    L.platforms.push_back({580, 520, 180, 40});
    L.platforms.push_back({880, 520, 150, 40});
    L.platforms.push_back({1150, 520, 200, 40});
    L.platforms.push_back({1500, 520, 150, 40});
    L.platforms.push_back({1800, 520, 500, 40});

    // Floating (chaotic layout)
    L.platforms.push_back({100, 400, 80, 16});
    L.platforms.push_back({250, 320, 70, 16});
    L.platforms.push_back({400, 260, 80, 16});
    L.platforms.push_back({550, 340, 70, 16});
    L.platforms.push_back({700, 280, 80, 16});
    L.platforms.push_back({850, 380, 70, 16});
    L.platforms.push_back({1000, 300, 80, 16});
    L.platforms.push_back({1150, 240, 70, 16});
    L.platforms.push_back({1300, 360, 80, 16});
    L.platforms.push_back({1450, 280, 70, 16});
    L.platforms.push_back({1600, 200, 80, 16});
    L.platforms.push_back({1750, 340, 100, 16});

    // Final boss arena
    L.platforms.push_back({1900, 400, 300, 16});
    L.platforms.push_back({1950, 300, 80, 16});
    L.platforms.push_back({2100, 300, 80, 16});

    // Walls
    L.platforms.push_back({-20, 0, 20, 600});
    L.platforms.push_back({2300, 0, 20, 600});

    // Coins
    L.coins.push_back({{130, 370}});
    L.coins.push_back({{280, 290}});
    L.coins.push_back({{430, 230}});
    L.coins.push_back({{580, 310}});
    L.coins.push_back({{730, 250}});
    L.coins.push_back({{880, 350}});
    L.coins.push_back({{1030, 270}});
    L.coins.push_back({{1180, 210}});
    L.coins.push_back({{1330, 330}});
    L.coins.push_back({{1480, 250}});

    // Spikes everywhere
    L.spikes.push_back({{205, 545, 110, 15}});
    L.spikes.push_back({{475, 545, 100, 15}});
    L.spikes.push_back({{765, 545, 110, 15}});
    L.spikes.push_back({{1035, 545, 110, 15}});
    L.spikes.push_back({{1355, 545, 140, 15}});
    L.spikes.push_back({{1655, 545, 140, 15}});

    L.playerStart = {50, 460};
    L.goalZone = {2200, 350, 40, 100};

    // NPC: Etoiles
    NPC etoiles;
    etoiles.entity.position = {900, 472};
    etoiles.entity.size = {32, 48};
    etoiles.entity.isStatic = true;
    etoiles.entity.active = true;
    etoiles.character = CharacterID::Etoiles;
    etoiles.dialogue = {
        {CharacterID::Etoiles, "HAHA JDG ! Tu vas jamais me croire..."},
        {CharacterID::JDG, "Dis moi que tu sais ou est le GO XLR."},
        {CharacterID::Etoiles, "C'est Mynthos ! Il l'a pris pour faire une blague ! Il est la-bas au bout !"},
        {CharacterID::JDG, "JE LE SAVAIS. Bon... c'est l'heure du boss final."},
    };
    L.npcs.push_back(etoiles);

    // Final Boss: Mynthos
    L.hasBoss = true;
    L.boss.entity.position = {2020, 336};
    L.boss.entity.size = {48, 64};
    L.boss.entity.isStatic = true;
    L.boss.entity.active = true;
    L.boss.character = CharacterID::Mynthos;
    L.boss.hp = 5;
    L.boss.maxHp = 5;

    L.introDialogue = {
        {CharacterID::JDG, "Le stream final... C'est maintenant ou jamais !"},
        {CharacterID::JDG, "Mynthos, rends le GO XLR !!"},
    };

    L.victoryDialogue = {
        {CharacterID::Mynthos, "D'accord d'accord ! C'etait juste une blague !"},
        {CharacterID::Mynthos, "Tiens, reprends le GO XLR..."},
        {CharacterID::JDG, "ENFIN ! Bon allez, tout le monde en stream, IL EST 21H !"},
        {CharacterID::Antoine, "La Team du Lundi est au complet ! LET'S GOOO !"},
        {CharacterID::Baghera, "CE SOIR ON JOUE A QUOI ?!"},
        {CharacterID::ZeratoR, "Pummel Party. Et je vais TOUT DEFONCER."},
        {CharacterID::Etoiles, "HAHAHA c'est parti !!!"},
        {CharacterID::JDG, "... C'est bon d'etre lundi."},
    };
}
