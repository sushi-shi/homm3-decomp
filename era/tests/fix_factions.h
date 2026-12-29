// Invasions and replacement tavern offers both select actual free hero IDs.
static void checkFixFactions()
{
    game& g = *gpGame;
    int i;
    for (i = 0; i < kNumHeroes; ++i)
        g.heroAllocInfo[i] = hero::HERO_AVAILABILITY_PRISON;
    for (i = 0; i < kNumPlayers; ++i)
        g.player[i].recruits[0] = g.player[i].recruits[1] = eHeroNone;
    const THeroID choices[2] = { eHeroCuthbert, eHeroSandro };
    for (i = 0; i < 2; ++i) {
        THeroID id = choices[i];
        hero& who = *g.GetHero(id);
        who.id = id;
        who.mapX = who.mapY = who.mapZ = who.playerOwner = -1;
        g.heroAllocInfo[id] = hero::HERO_AVAILABILITY_FREE;
        g.m_heroPoolMap[id] = std::bitset<kNumPlayers>(1 << i);
    }
    bool right = true;
    int endpoints = 0;
    for (i = 1; i <= 64 && endpoints != 3; ++i) {
        SRand(i);
        int index = Random(0,1);
        SRand(i);
        if (Era::spareHero(-1, NO_PLAYER) != choices[index])
            right = false;
        endpoints |= 1 << index;
    }
    check(right && endpoints == 3, "both invasion draws select free heroes instead of their pool indexes");
    check(Era::spareHero(-1,0) == choices[0] && Era::spareHero(-1,1) == choices[1] &&
          Era::spareHero(-1,2) == -1 && Era::spareHero(choices[0],0) == -1,
          "replacement tavern offers respect the player mask and the Hourglass reserve");
    g.heroAllocInfo[choices[0]] = hero::HERO_AVAILABILITY_RESERVED;
    check(Era::spareHero(-1,NO_PLAYER) == choices[1] && Era::spareHero(-1,0) == -1,
          "one eligible hero remains after another is reserved");
    for (i = 0; i < 2; ++i) {
        g.player[5].recruits[i] = choices[1];
        check(Era::spareHero(-1,1) == -1 && Era::spareHero(-1,NO_PLAYER) == -1,
              "either tavern offer removes a hero from both selection pools");
        g.player[5].recruits[i] = eHeroNone;
    }
    hero& last = *g.GetHero(choices[1]);
    last.playerOwner = 5;
    check(Era::spareHero(-1,NO_PLAYER) == -1 && last.playerOwner == 5,
          "an empty invasion pool never takes another player's hero");
    last.playerOwner = -1;
    last.mapX = 3;
    check(Era::spareHero(-1,1) == -1, "an unowned hero on the map is not a tavern candidate");
    last.mapX = -1;
    g.heroAllocInfo[choices[1]] = hero::HERO_AVAILABILITY_PRISON;
    check(Era::spareHero(-1,1) == -1, "a prisoner cannot replace the summoner's tavern offer");
}

// A player with a hero can keep playing after the last town is lost.
static void checkTownless()
{
    game& g = *gpGame;
    playerData& p = g.player[0];
    gbThisNetGotAdventureControl = 1;
    gbInNewGameSetup = gbGameOver = 0;
    giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &p;
    g.sMapHeader.teamInfo[0] = 0;
    g.sMapHeader.teamInfo[5] = 1;
    g.sMapHeader.m_victoryCondition.Type = eVCNone;
    g.sMapHeader.m_lossCondition.GameLost = false;
    p.numHeroes = g.player[5].numHeroes = 1;
    p.heroes[0] = eHeroCuthbert;
    g.player[5].heroes[0] = eHeroSandro;
    p.numTowns = g.player[5].numTowns = 0;
    p.iDeathCountDown = -6;
    {
        TGzFile save("townless.gz", "wb6");
        check(p.save(&save) == 0, "write the signed countdown from a legacy option 250 save");
    }
    p.iDeathCountDown = 1;
    {
        TGzFile save("townless.gz", "rb");
        check(p.load(&save, 37) == 0 && p.iDeathCountDown == -6, "read the legacy countdown unchanged");
    }
    DeleteFileA("townless.gz");
    const int days[] = {7, 8, 251};
    for (int i = 0; i < 3; ++i) {
        g.month = (days[i]-1) / 28 + 1;
        g.week = (days[i]-1) / 7 % 4 + 1;
        g.day = (days[i]-1) % 7 + 1;
        CheckEndGame(END_GAME_FORCE_NONE);
        check(Era::allowTownless() && !gbGameOver && !g.playerDead[0] && p.iDeathCountDown == -1,
              "option 250 skips banishment on days seven, eight and 251");
    }
    p.numTowns = 1;
    CheckEndGame(END_GAME_FORCE_NONE);
    p.numTowns = 0;
    CheckEndGame(END_GAME_FORCE_NONE);
    check(p.iDeathCountDown == -1, "losing a newly acquired town starts no deadline");
    p.numTowns = 1;
    Era::endScenario();
    CheckEndGame(END_GAME_FORCE_NONE);
    check(!Era::allowTownless() && g.player[5].iDeathCountDown == DAYS_PER_WEEK,
          "without option 250 a townless computer gets the usual week to recover");
    gbThisNetGotAdventureControl = 0;
}

// The eight Rust Dragon lairs come first in map order, the eight Pyres
// first in script order. A converted dwelling must not change back.
//
//     .......    empty row
//     ..D#...    D = entrance, # = blocked cell to the right
//
// Gorynych dwellings extend one cell right of D. The Rust Dragon
// variant ends at D, leaving the adjacent scenery alone.
static void checkNeutralDwellings()
{
    if (!Era::neutralTown())
        return;
    NewfullMap& map = gpGame->worldMap;
    const int sites[] = {61, 65, 91};
    const int type = map.ObjectTypes.size();
    CSprite blank("dwelling", RType_advobj, 96, 64);
    map.Sprites.resize(type, &blank);
    int i;
    for (i = 0; i < 3; ++i) {
        if (!Era::hasTemplate(CREATURE_GENERATOR_1, sites[i])) {
            check(false, "Neutral Town has both Pyre replacements installed");
            map.Sprites.clear();
            return;
        }
        CObjectType& shape = *map.get_type(CREATURE_GENERATOR_1, sites[i]);
        shape.Width = 3;
        shape.Height = 2;
        shape.PlacementMask.set();
        shape.TriggerMask.reset();
        shape.TriggerMask.set(CObjectType::_getBitPos(i == 2 ? 1 : 0, 0));
        shape.PassableMask.set();
        shape.PassableMask.reset(CObjectType::_getBitPos(0, 0));
        if (i == 2)
            shape.PassableMask.reset(CObjectType::_getBitPos(1, 0));
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(&blank);
    }
    map.set_base_type_ids();
    const int first = gpGame->generatorPool.size();
    const int object = map.Objects.size();
    gpGame->generatorPool.resize(first + 16);
    for (i = 0; i < 16; ++i) {
        const int x = 4 + 4*(i%8), y = i < 8 ? 8 : 20, site = i < 8 ? 1 : 0;
        map.Objects.push_back(CObject(x, y, 0, type + site, first+i));
        map.PlaceObject(object+i, true);
        generator& home = gpGame->generatorPool[first+i];
        home.mapX = x;
        home.mapY = y;
        home.mapZ = 0;
        home.genClass = CREATURE_GENERATOR_1;
        home.genType = sites[site];
        home.Initialize(NO_PLAYER);
        map.cell(x+1, y, 0)->IsBlocked = 1;
    }
    // A replacement consumes one upgrade roll and one frame roll. At
    // this seed both groups contain upgrades for all 1..20 warmup counts.
    SRand(3);
    Era::setupSettlements();
    int rust = 0, phoenix = 0;
    for (i = 0; i < 16; ++i) {
        const int x = 4 + 4*(i%8), y = i < 8 ? 8 : 20;
        const generator& home = gpGame->generatorPool[first+i];
        check(home.mapX == x && home.mapY == y && map.cell(x,y,0)->is_trigger &&
              map.cell(x,y,0)->extraInfo == first+i && map.Objects[object+i].get_trigger() == type_point(x,y,0),
              "each replacement keeps its original entrance and generator");
        if (i >= 8 && home.type[0] == eCreatureRustDragon) {
            ++rust;
            check(home.genType == 65 && map.cell(x+1,y,0)->IsBlocked,
                  "the Rust Dragon lair leaves the blocked square to its right intact");
        }
        if (i < 8 && home.type[0] == eCreaturePhoenix) {
            ++phoenix;
            check(home.genType == 61 && home.guards.armies[0] == eCreaturePhoenix &&
                  home.guards.numTroops[0] == 3*akCreatureTypeTraits[eCreatureFirebird].growthRate,
                  "upgraded Pyre guards change to Phoenixes without changing their number");
        }
    }
    check(rust > 0 && phoenix > 0, "both directions produced upgraded dwellings");
    gpGame->generatorPool.resize(first);
    map.Sprites.clear();
}
