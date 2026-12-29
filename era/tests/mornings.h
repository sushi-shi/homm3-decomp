// Exercise the weekly dispatch across player changes on the same calendar.
namespace MorningChecks {

static void start(int owner)
{
    giCurPlayer = owner;
    gpCurPlayer = &gpGame->player[owner];
    Era::startTurn(owner);
}

// Option 764 runs for timerOwner on the opening Monday, including the
// computer players. A later turn gets its two draws immediately before
// that player can consider hiring the candidate.
static void taverns()
{
    firstDay();
    strcpy(gpGame->sSetup.m_path, "Random_Maps");
    hero& red = gpGame->heroPool[eHeroCuthbert];
    hero& other = gpGame->heroPool[eHeroAdela];
    red.playerOwner = other.playerOwner = -1;
    red.mapX = other.mapX = 0;
    red.heroArmy.Initialize();
    other.heroArmy.Initialize();
    gpGame->player[0].recruits[0] = red.id;
    gpGame->player[5].recruits[0] = other.id;
    gpGame->player[0].recruits[1] = gpGame->player[5].recruits[1] = eHeroNone;
    gpGame->playerDead[0] = gpGame->playerDead[5] = false;
    Era::newDay();
    check(!red.heroArmy.HasCreatures() && !other.heroArmy.HasCreatures(),
          "opening the calendar does not deal all the tavern armies");
    start(0);
    check(red.heroArmy.numTroops[2] > 0 && !other.heroArmy.HasCreatures(),
          "only Red's recruit receives a balanced starting army");
    red.heroArmy.Initialize();
    start(5);
    check(other.heroArmy.numTroops[2] > 0 && !red.heroArmy.HasCreatures(),
          "the computer rolls its tavern on its own first turn");
}

// DaylyAIExperience repairs the roster even with stack experience disabled.
static void repairRosters()
{
    firstDay();
    playerData& red = gpGame->player[0];
    hero& repeated = gpGame->heroPool[eHeroCuthbert];
    hero& missing = gpGame->heroPool[eHeroAdela];
    hero& guard = gpGame->heroPool[eHeroSolmyr];
    repeated.playerOwner = missing.playerOwner = guard.playerOwner = 0;
    repeated.mapX = repeated.mapY = 3;
    repeated.mapZ = 0;
    repeated.obscure_cell();
    missing.mapX = missing.mapY = 5;
    missing.mapZ = 0;
    red.numHeroes = playerData::HERO_SLOT_COUNT;
    int i;
    for (i = 0; i < red.numHeroes; ++i)
        red.heroes[i] = repeated.id;
    red.recruits[0] = eHeroGelu;
    red.recruits[1] = missing.id;
    gpGame->playerDead[7] = false;
    playerData& pink = gpGame->player[7];
    pink.numHeroes = 4;
    pink.heroes[0] = eHeroGelu;
    pink.heroes[1] = missing.id;
    pink.heroes[2] = pink.heroes[3] = repeated.id;
    pink.heroes[7] = missing.id;
    pink.recruits[0] = guard.id;

    gpGame->townPool.resize(2);
    for (i = 0; i < 2; ++i) {
        town& city = gpGame->townPool[i];
        city.id = i;
        city.townType = eTownCastle;
        city.playerOwner = 0;
        city.mapX = 7 + i;
        city.mapY = 8;
        city.mapZ = 0;
        city.occupyingHero = city.garrisonHero = eHeroNone;
    }
    gpGame->townPool[0].garrisonHero = guard.id;
    guard.mapX = 7;
    guard.mapY = 8;
    guard.mapZ = 0;
    town& second = gpGame->townPool[1];
    second.occupyingHero = missing.id;
    NewmapCell& entrance = *gpGame->get_cell(second.get_location());
    entrance.type = HERO;
    entrance.extraInfo = missing.id;
    entrance.is_trigger = false;

    start(0);
    check(red.numHeroes == 2 && red.heroes[0] == repeated.id && red.heroes[1] == missing.id &&
          red.heroes[2] == eHeroNone && !repeated.is_on_map() && gpGame->townPool[0].garrisonHero == guard.id,
          "The morning removes duplicates, restores a missing hero and leaves the garrison in town");
    check(red.recruits[0] == eHeroGelu && red.recruits[1] == eHeroNone &&
          !pink.numHeroes && pink.heroes[0] == eHeroNone && pink.heroes[7] == eHeroNone &&
          pink.recruits[0] == eHeroNone,
          "A full roster keeps Gelu's offer and Pink loses stale offers and duplicate heroes");
    check(second.occupyingHero == eHeroNone && entrance.type == TOWN && entrance.is_trigger &&
          entrance.extraInfo == 1, "A town entrance left behind by a hero becomes a visitable town again");
    guard.playerOwner = NO_PLAYER;
    for (int count = 0; count <= 8; count += 8) {
        gpGame->townPool.resize(count);
        for (i = 0; i < count; ++i) {
            town& city = gpGame->townPool[i];
            city.mapX = 7 + i;
            city.mapY = 8;
            city.mapZ = 0;
            city.garrisonHero = city.occupyingHero = eHeroNone;
        }
        red.numHeroes = 1;
        pink.numHeroes = 1;
        pink.heroes[0] = missing.id;
        for (int pass = 0; pass < 2; ++pass) {
            Era::repairHeroLists();
            check(red.numHeroes == 2 && red.heroes[1] == missing.id && !pink.numHeroes &&
                  red.recruits[0] == eHeroGelu,
                  "Town count cannot skip Pink when a missing Red hero is restored twice");
        }
    }
}

static void neutralGrowth()
{
    // Two hot seat players. Red is out, so the first turn belongs to Tan.
    gpGame->playerDead[0] = true;
    gpGame->playerDead[2] = false;
    gpGame->player[2].isHuman = gpGame->player[2].isLocal = true;
    gpGame->player[5].isHuman = gpGame->player[5].isLocal = true;
    giCurPlayer = 2;
    gpCurPlayer = &gpGame->player[2];

    // Supply the one-cell masks missing from the headless sprite archive.
    NewfullMap& map = gpGame->worldMap;
    CSprite blank("stack", RType_advobj, 32, 32);
    const int type = map.ObjectTypes.size();
    const int units[] = { eCreaturePikeman, eCreatureLightCrossbowman, eCreatureHeavyCrossbowman };
    for (int i = 0; i < 3; ++i) {
        CObjectType shape = Maps::triggerShape(MONSTER, units[i], 1);
        map.m_objectTypeTemplates[MONSTER].push_back(shape);
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(&blank);
    }
    map.set_base_type_ids();
    const int id = map.Objects.size();
    map.Objects.push_back(CObject(2, 2, 0, type, 0));
    map.PlaceObject(id, true);
    NewmapCell& stack = *map.cell(2, 2, 0);
    stack.extraInfo = 0;
    stack.monster_info.disposition = 4;
    stack.monster_info.qty = 100;

    Era::newDay();
    check(stack.objectIndex == eCreatureLightCrossbowman && stack.monster_info.qty == 200 &&
          gpGame->recordedEventCount() == 1 && !gpGame->replay_available(),
          "the opening day promotes and doubles the stack with the first player already active");
    start(2);
    start(5);
    check(stack.monster_info.qty == 200 && gpGame->replay_available(),
          "the second seat can replay the opening promotion");

    // NextPlayer finishes the calendar before it chooses the incoming player.
    gpGame->week = 2;
    giCurPlayer = kNumPlayers;
    Era::newDay();
    giCurPlayer = 2;
    gpGame->clear_event_records(static_cast<char>(giCurPlayer));
    check(stack.monster_info.qty == 200 && !gpGame->recordedEventCount(),
          "the old replay expires before the new week's upgrade");
    // ERA draws 428562073 for R5 (new game difficulty.erm 2348).
    // The full word gives 1, while the low 15 bits would give 5.
    const int replacement = map.Objects.size();
    SRand(9);
    start(2);
    check(stack.objectIndex == eCreatureHeavyCrossbowman && stack.monster_info.qty == 210 &&
          gpGame->recordedEventCount() == 1 && !gpGame->replay_available(),
          "the new stack grows by five percent and the removal belongs to Tan");
    check(stack.object_type_index == replacement && int(map.Objects.size()) == replacement + 1 &&
          map.Objects[replacement].frameOffset == 69,
          "the upgraded stack uses the next ERA draw for its animation frame");
    start(5);
    check(stack.monster_info.qty == 210 && gpGame->recordedEventCount() == 1 && gpGame->replay_available(),
          "the next player can replay the removal without a second round of growth");
    gpGame->day = 2;
    giCurPlayer = kNumPlayers;
    Era::newDay();
    start(2);
    check(stack.monster_info.qty == 210, "Tuesday starts without weekly growth");
    map.Sprites.clear();
}

static void lead(THeroID id, int owner, int rank)
{
    hero* who = gpGame->GetHero(id);
    who->playerOwner = owner;
    who->SSLevel[eSecSkillLeadership] = rank;
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreaturePikeman, 100, -1);
    who->heroArmy.Add(eCreatureSkeleton, 100, -1);
    playerData& p = gpGame->player[owner];
    p.heroes[0] = id;
    p.numHeroes = 1;
}

static bool offered(int id)
{
    return id >= 0 && id < kNumArtifacts && akArtifactTraits[id].m_cost > 0 &&
           (akArtifactTraits[id].m_class & (ArtifactClassTreasure | ArtifactClassMinor));
}

static void week()
{
    int i;
    lead(eHeroLordHaart, 0, eMasteryExpert);
    lead(eHeroLoynis, 5, eMasteryAdvanced);
    const armyGroup& red = gpGame->GetHero(eHeroLordHaart)->heroArmy;
    const armyGroup& opponent = gpGame->GetHero(eHeroLoynis)->heroArmy;

    // The older town has a basic guardhouse. Only the next one has
    // halberdiers. A neutral unit in the same dwelling cannot transfer.
    gpGame->townPool.resize(3);
    for (i = 0; i < 3; ++i) {
        town& city = gpGame->townPool[i];
        city.id = i;
        city.playerOwner = i == 2 ? 5 : 0;
        city.townType = eTownCastle;
        city.set_mask(bitNumber[DWELLING_0_ID] | (i == 1 ? bitNumber[DWELLING_0_UPG_ID] : 0));
        memset(city.population, 0, sizeof(city.population));
    }
    playerData& owner = gpGame->player[0];
    owner.numTowns = 2;
    owner.towns[0] = 0;
    owner.towns[1] = 1;
    gpGame->player[5].numTowns = 1;
    gpGame->player[5].towns[0] = 2;
    gpGame->generatorPool.resize(2);
    generator& four = gpGame->generatorPool[0];
    four.genClass = CREATURE_GENERATOR_4;
    four.type[0] = eCreaturePikeman;
    four.population[0] = 7;
    four.type[1] = eCreatureHalberdier;
    four.population[1] = 12;
    four.type[2] = eCreatureRogue;
    four.population[2] = 3;
    four.set_owner(0);
    generator& one = gpGame->generatorPool[1];
    one.genClass = CREATURE_GENERATOR_1;
    one.type[0] = eCreaturePikeman;
    one.population[0] = 6;
    one.set_owner(5);

    memset(gpGame->artifactAllocInfo, 0, sizeof(gpGame->artifactAllocInfo));
    memset(gpGame->reservedArtifactInfo, 0, sizeof(gpGame->reservedArtifactInfo));
    gpGame->BlackMarkets.resize(2);
    TArtifact* stock = gpGame->marketArtifacts;
    TArtifact* west = gpGame->BlackMarkets[0].artifacts;
    TArtifact* east = gpGame->BlackMarkets[1].artifacts;
    for (i = 0; i < 7; ++i)
        stock[i] = west[i] = east[i] = eArtifactCentaursAxe;
    stock[0] = west[3] = east[6] = eArtifactNone;

    gpGame->week = 4;
    gpGame->day = 6;
    Era::newDay();
    start(0);
    check(four.population[0] == 7 && red.numTroops[0] == 100,
          "no military duty or Leadership growth on Saturday");
    gpGame->day = 7;
    Era::newDay();
    start(0);
    check(four.population[0] == 0 && gpGame->townPool[0].population[0] == 7 &&
          gpGame->townPool[1].population[7] == 12 && !four.population[1] &&
          !gpGame->townPool[1].population[0] && four.population[2] == 3,
          "Sunday reserves enter the first eligible town at the building's tier");
    four.population[0] = 4;
    gpGame->townPool[0].population[0] = 32764;
    Era::TurnOrder(Era::TurnPhaseReady, 0, false).finish();
    check(four.population[0] == 4 && gpGame->townPool[0].population[0] == 32764 &&
          gpGame->townPool[1].population[7] == 12,
          "The first eligible town cannot overflow or forward its claim to a later town");
    gpGame->townPool[0].population[0] = 32763;
    Era::TurnOrder(Era::TurnPhaseReady, 0, false).finish();
    check(!four.population[0] && gpGame->townPool[0].population[0] == 32767,
          "An exact fit consumes the entire source once");
    four.population[0] = 2;
    gpGame->townPool[0].playerOwner = 5;
    Era::TurnOrder(Era::TurnPhaseReady, 0, false).finish();
    check(!four.population[0] && gpGame->townPool[0].population[0] == 32767 &&
          gpGame->townPool[1].population[7] == 14,
          "A stale town roster cannot hand the recruits to a new owner");
    gpGame->townPool[0].playerOwner = 0;
    check(one.population[0] == 6 && !gpGame->townPool[2].population[0],
          "an opponent keeps the stock in the dwelling until their own turn");
    start(5);
    check(!one.population[0] && gpGame->townPool[2].population[0] == 6,
          "the computer collects its own recruits");
    check(stock[0] == eArtifactNone && west[3] == eArtifactNone && east[6] == eArtifactNone,
          "Sunday leaves empty market slots alone");

    gpGame->month = 2;
    gpGame->week = gpGame->day = 1;
    Era::newDay();
    check(stock[0] == eArtifactNone && west[3] == eArtifactNone && east[6] == eArtifactNone,
          "The calendar alone does not run the market timer");
    check(red.numTroops[0] == 100 && opponent.numTroops[0] == 100,
          "the new month itself does not grow the two armies");
    start(0);
    check(offered(stock[0]) && offered(west[3]) && offered(east[6]) &&
          stock[1] == eArtifactCentaursAxe && west[4] == eArtifactCentaursAxe &&
          east[5] == eArtifactCentaursAxe,
          "Monday fills only empty slots in the guild and every black market");
    check(red.numTroops[0] == 106 && red.numTroops[1] == 100 && opponent.numTroops[0] == 100,
          "Expert Leadership increases only the living stack on its owner's turn");
    west[3] = eArtifactNone;
    start(5);
    check(red.numTroops[0] == 106 && opponent.numTroops[0] == 104 &&
          opponent.numTroops[1] == 100 && west[3] == eArtifactNone,
          "Advanced Leadership grows the second army without restocking an item just bought");
}

}
