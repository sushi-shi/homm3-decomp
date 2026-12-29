#include "era_editor.h"
#include "era_sites.h"
#include "era_trainer_window.h"
#include "text.h"
#include "soundmgr.h"

namespace FixTrainer {

struct Input {
    int keys() { return 0; }
};

static void owners()
{
    static const char* colors[] = {"Red", "Blue", "Tan", "Green", "Orange", "Purple", "Teal", "Pink"};
    const char* saved[kNumPlayers];
    memcpy(saved, gColors, sizeof(saved));
    memcpy(gColors, colors, sizeof(saved));
    const type_point spot(4, 4, 0);
    NewmapCell* tile = gpGame->get_cell(spot);
    tile->type = MYSTICAL_GARDEN;
    tile->is_trigger = true;
    tile->object_type_index = 9;
    tile->extraInfo = 0;
    tile->SetGarden(0, GOLD);
    Era::store(Era::SiteOwner, 9, 6);
    Era::store(Era::TrainerState, 9, 2);
    Era::Trainer trainer(&spot);
    Headless::silence();
    Headless::answers.push_back(10);
    trainer.perform(Era::EditMap, 2);
    check(Headless::answers.empty() && Era::harvestOwner(tile) == 5 && tile->GardenIsFull() &&
          Era::read(Era::TrainerState, 9) == 2, "Cancel keeps the garden, crop and remembered player");
    Headless::answers.push_back(1);
    trainer.perform(Era::EditMap, 2);
    check(Headless::answers.empty() && Era::harvestOwner(tile) == 0 && tile->GardenIsFull() &&
          Era::read(Era::TrainerState, 9) == 1, "Selecting Red transfers the garden and remembers Red");
    Era::store(Era::TrainerState, 9, 2);
    Headless::answers.push_back(1);
    trainer.perform(Era::EditMap, 2);
    check(Headless::answers.empty() && Era::read(Era::TrainerState, 9) == 2,
          "Selecting the current owner leaves the remembered player alone");
    tile->type = HERO;
    tile->extraInfo = eHeroGem;
    hero* target = gpGame->GetHero(eHeroGem);
    target->initialize(eHeroGem);
    target->playerOwner = 0;
    strcpy(target->name, "Gem");
    Headless::silence();
    Headless::answers.push_back(10);
    trainer.perform(Era::EditMap, 2);
    check(Headless::answers.empty() && Headless::heard("Choose a new owner for Gem.") &&
          !Headless::heard("owner for Pink") && target->playerOwner == 0, "The question names the clicked hero");
    memcpy(gColors, saved, sizeof(saved));
}

// The same two entrances occur on both levels. Each object gets its own
// drawing. The corner (@) is one tile to the right of, or below, the trigger (+).
//     .  .  #
//     #  +  @     horizontal
//     .  .  +     vertical
//     .  .  @
static void shape(TAdventureObjectType kind, int subtype, int dx, int dy,
                  const char* picture, CSprite& blank)
{
    NewfullMap& map = gpGame->worldMap;
    CObjectType form = Maps::triggerShape(kind, subtype, dx ? 3 : 1);
    form.ImageName = picture;
    form.Height = dy ? 3 : 1;
    form.TriggerMask.reset();
    form.TriggerMask.set(CObjectType::_getBitPos(dx, dy));
    form.m_mapTypeId = map.ObjectTypes.size();
    map.m_objectTypeTemplates[kind].push_back(form);
    if (kind == ABANDONED_MINE)
        form.Type = MINE;
    if (kind == GARRISON2)
        form.Type = GARRISON;
    map.ObjectTypes.push_back(form);
    map.Sprites.push_back(&blank);
}

static bool place(const type_point& spot, int object, int subtype)
{
    Era::EditDialogResult r = {0};
    r.command = Era::EditMap;
    r.index = 4;
    r.object = object;
    r.subtype = subtype;
    return Era::trainerAction(NULL, NULL, &spot, r, false);
}

static void sound(const char*, int, int) {}

static void guarded()
{
    NewfullMap& map = gpGame->worldMap;
    const type_point first(5, 6, 0), second(9, 6, 1);
    bool both = place(first, MINE, ABANDONED) && place(second, ABANDONED_MINE, ABANDONED);
    check(both && gpGame->minePool.size() == 2, "Both abandoned mine templates can start with an empty pool");
    if (!both || gpGame->minePool.size() != 2)
        return;
    for (int i = 0; i < 2; ++i) {
        const mine& source = gpGame->minePool[i];
        const NewmapCell& cell = *map.cell(i ? 8 : 4, 6, i);
        check(cell.is_trigger && cell.type == MINE && cell.extraInfo == i && source.is_abandoned &&
              source.type >= MERCURY && source.type <= GOLD && source.mapX == (i ? 8 : 4) &&
              source.mapY == 6 && source.mapZ == i && source.m_guards.armies[0] == eCreatureTroglodyte &&
              source.m_guards.numTroops[0] >= 100 && source.m_guards.numTroops[0] <= 200,
              "Abandoned mines get independent guards, resources and trigger coordinates");
    }
    const type_point target(8, 6, 1);
    Era::EditDialogResult transfer = {0};
    transfer.command = Era::EditMap;
    transfer.index = 2;
    transfer.value = 8;
    gpGame->minePool[0].playerOwner = 5;
    gpGame->minePool[1].playerOwner = 6;
    check(Era::trainerAction(NULL, NULL, &target, transfer, false) &&
          gpGame->minePool[0].playerOwner == 5 && gpGame->minePool[1].playerOwner == NO_PLAYER,
          "Neutralizing the underground mine leaves the first owner alone");
    check(!place(type_point(0, 6, 1), MINE, ABANDONED) && !place(second, MINE, ABANDONED) &&
          gpGame->minePool.size() == 2, "Outside and occupied entrances consume no mine records");

    const type_point next(13, 6, 1);
    Era::Trainer trainer(&next);
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("", false));
    trainer.perform(Era::EditMap, 4);
    check(Headless::lines.empty() && gpGame->minePool.size() == 2, "Escape cancels repeat placement");
    Headless::lines.push_back(Headless::TypedLine(""));
    trainer.perform(Era::EditMap, 4);
    check(Headless::lines.empty() && gpGame->minePool.size() == 3 && map.cell(12, 6, 1)->type == MINE &&
          map.cell(12, 6, 1)->extraInfo == 2, "OK on an empty line repeats the last successful object");

    both = place(type_point(17, 10, 0), GARRISON, 1) && place(type_point(16, 11, 1), GARRISON2, 1);
    check(both && gpGame->garrisonPool.size() == 2, "Place horizontal and vertical gates at matching entrances");
    if (!both || gpGame->garrisonPool.size() != 2)
        return;
    for (int z = 0; z < 2; ++z) {
        const NewmapCell* gate = map.cell(16, 10, z);
        const garrison& record = gpGame->garrisonPool[z];
        check(gate->type == GARRISON && gate->objectIndex == 1 && gate->extraInfo == z &&
              record.mapX == 16 && record.mapY == 10 && record.mapZ == z,
              "Each gate keeps the anti-magic subtype and its own level");
    }
    gpGame->garrisonPool[0].playerOwner = 0;
    gpGame->garrisonPool[1].playerOwner = 5;
    gpGame->garrisonPool[1].garrisonArmy.Add(eCreaturePikeman, 7, 0);
    Era::store(Era::FortGuard, 1, 1);
    const type_point lower(16, 10, 1);
    transfer.value = 8;
    check(Era::trainerAction(NULL, NULL, &lower, transfer, false) &&
          gpGame->garrisonPool[0].playerOwner == 0 && !gpGame->garrisonPool[0].garrisonArmy.HasCreatures() &&
          gpGame->garrisonPool[1].playerOwner == NO_PLAYER &&
          gpGame->garrisonPool[1].garrisonArmy.numTroops[0] == 7 && !Era::read(Era::FortGuard, 1),
          "An edited gate changes ownership without loot or changes to the other level");
}

static void chests()
{
    game& g = *gpGame;
    const bool tutorial = g.is_tutorial;
    g.is_tutorial = true;
    check(place(type_point(21, 14, 0), TREASURE_CHEST, 0) &&
          g.worldMap.cell(21, 14, 0)->GetTreasureSize() == 1500,
          "The tutorial's placed chest gets the normal tutorial contents");
    g.is_tutorial = false;
    memset(g.reservedArtifactInfo, 1, sizeof(g.reservedArtifactInfo));
    const int oldSeed = lastSeed();
    int seed = 0;
    for (; seed < 1000; ++seed) {
        SRand(seed);
        if (Random(0, 99) >= 95)
            break;
    }
    SRand(seed);
    const bool placed = place(type_point(21, 14, 1), TREASURE_CHEST, 0);
    SRand(oldSeed);
    NewmapCell* gate = g.worldMap.cell(21, 14, 1);
    check(seed < 1000 && placed && !gate->TreasureIsArtifact() &&
          gate->GetTreasureSize() >= 1000 && gate->GetTreasureSize() <= 2000 &&
          unsigned(gate->object_type_index) < g.worldMap.Objects.size() &&
          gate->extraInfo == g.worldMap.Objects[gate->object_type_index].extraInfo,
          "An artifact roll with no allowed artifacts falls back to a normal gold reward");
    g.is_tutorial = tutorial;
}

static void prisons()
{
    game& g = *gpGame;
    memset(g.heroAllocInfo, hero::HERO_AVAILABILITY_RESERVED, sizeof(g.heroAllocInfo));
    for (int player = 0; player < kNumPlayers; ++player)
        g.player[player].recruits[0] = g.player[player].recruits[1] = eHeroNone;
    const THeroID candidates[] = {eHeroRislav, eHeroDesslock, eHeroCuthbert,
                                   eHeroSorsha, eHeroTyris, eHeroSirMullich};
    for (unsigned i = 0; i < sizeof(candidates) / sizeof(*candidates); ++i) {
        const THeroID id = candidates[i];
        g.GetHero(id)->initialize(id);
        g.heroAllocInfo[id] = hero::HERO_AVAILABILITY_FREE;
        g.sMapHeader.m_availableHeroes.set(id);
        g.m_heroPoolMap[id].set();
    }
    g.heroAllocInfo[eHeroRislav] = hero::HERO_AVAILABILITY_RESERVED;
    g.heroAllocInfo[eHeroDesslock] = hero::HERO_AVAILABILITY_PRISON;
    g.sMapHeader.m_availableHeroes.reset(eHeroCuthbert);
    g.m_heroPoolMap[eHeroSorsha].reset(7);
    g.player[6].recruits[1] = eHeroTyris;
    const type_point spot(23, 16, 1);
    const unsigned before = g.worldMap.Objects.size();
    check(!place(spot, PRISON, 0) && before == g.worldMap.Objects.size(),
          "Reservations, restricted heroes, tavern offers and campaign heroes stay unavailable");
    g.player[6].recruits[1] = eHeroNone;
    hero* captive = g.GetHero(eHeroTyris);
    captive->heroArmy.Initialize();
    captive->heroArmy.Add(eCreaturePikeman, 17, 0);
    check(!place(type_point(0, 16, 1), PRISON, 0) && g.heroAllocInfo[eHeroTyris] == -1,
          "An invalid entrance cannot reserve the only eligible hero");
    NewmapCell* gate = g.worldMap.cell(22, 16, 1);
    check(place(spot, PRISON, 0) && gate->GetHeroId() == eHeroTyris && gate->is_trigger &&
          g.heroAllocInfo[eHeroTyris] == hero::HERO_AVAILABILITY_PRISON &&
          captive->mapX == 22 && captive->mapY == 16 && captive->mapZ == 1 &&
          captive->playerOwner == NO_PLAYER && captive->heroArmy.numTroops[0] == 17 &&
          !place(type_point(27, 16, 1), PRISON, 0),
          "A prison holds exactly one eligible hero at its actual gate and preserves the hero's army");
    if (gate->type != PRISON)
        return;
    static soundManager silent;
    soundManager* oldSound = gpSoundManager;
    gpSoundManager = &silent;
    Era::EditDialogResult erase = {0};
    erase.command = Era::EditMap;
    erase.index = 3;
    const type_point entrance(22, 16, 1);
    check(Era::trainerAction(NULL, NULL, &entrance, erase, false) && gate->type != PRISON &&
          g.heroAllocInfo[eHeroTyris] == hero::HERO_AVAILABILITY_FREE && captive->mapX < 0,
          "Erasing the prison frees its occupant");
    gpSoundManager = oldSound;
    g.clear_event_records();
}

struct MapScreen {
    void teleport(hero* who, type_point point, const char*, bool, bool, bool)
    {
        who->mapX = point.x;
        who->mapY = point.y;
        who->mapZ = point.z;
    }
    void initialize(const TownExtra*) {}
    void picture(NewmapCell*) {}
};

static void towns()
{
    game& g = *gpGame;
    g.townPool.reserve(48);
    const char* firstName = gTownNames[eTownCastle][0];
    const char* nextName = gTownNames[eTownCastle][1];
    gTownNames[eTownCastle][0] = "Moor";
    gTownNames[eTownCastle][1] = "Falls";
    replaceMember(&town::initialize, &MapScreen::initialize);
    const type_point first(7, 23, 0), next(9, 23, 1);
    const bool both = place(first, TOWN, eTownCastle) && place(next, TOWN, eTownCastle);
    gTownNames[eTownCastle][0] = firstName;
    gTownNames[eTownCastle][1] = nextName;
    check(both && g.townPool.size() == 2 && g.GetTown(0)->cName == "Moor" && g.GetTown(1)->cName == "Falls",
          "Placed towns take distinct names from the faction's localized list");
    if (!both || g.townPool.size() != 2)
        return;
    hero* guest = g.GetHero(eHeroGem);
    g.player[0].currHero = guest->id;
    guest->playerOwner = 0;
    replaceMember(&advManager::TeleportTo, &MapScreen::teleport);
    Era::EditDialogResult move = {0};
    move.command = Era::EditMap;
    move.index = 1;
    move.value = 1;
    check(Era::trainerAction(NULL, NULL, &first, move, false) &&
          g.GetTown(0)->occupyingHero == guest->id && guest->mapZ == 0,
          "Alt records the current hero as a town guest");
    move.value = 0;
    sprintf(move.target, "%d", int(guest->id));
    check(Era::trainerAction(NULL, NULL, &next, move, false) &&
          g.GetTown(0)->occupyingHero == eHeroNone && g.GetTown(1)->occupyingHero == guest->id &&
          guest->mapZ == 1, "A named move clears the old guest and fills the new town");
    g.GetTown(0)->occupyingHero = eHeroDesslock;
    move.value = 1;
    check(!Era::trainerAction(NULL, NULL, &first, move, false) && guest->mapZ == 1 &&
          g.GetTown(0)->occupyingHero == eHeroDesslock && g.GetTown(1)->occupyingHero == guest->id,
          "Alt cannot replace an existing town guest");
}

static void buildings()
{
    replaceMember(&game::ConvertObject, &MapScreen::picture);
    for (int kind = 0; kind < kNumTownTypes; ++kind) {
        town& city = *gpGame->GetTown(0);
        city.townType = static_cast<signed char>(kind);
        city.playerOwner = NO_PLAYER;
        city.garrisonHero = city.occupyingHero = eHeroNone;
        city.boatX = city.boatY = town::TOWN_DOCK_SITE_NONE;
        city.clearBuildings();
        city.set_legal_buildings(0);
        memset(city.population, 0, sizeof(city.population));
        memset(city.townSpells, 0, sizeof(city.townSpells));
        const int cap = kind == eTownCastle ? 4 : kind == eTownStronghold || kind == eTownFortress ? 3 : 5;
        const bool extra = kind == eTownTower || kind == eTownInferno ||
                           kind == eTownDungeon || kind == eTownStronghold;
        const bool second = kind == eTownRampart || kind == eTownInferno;
        Era::editBuildings(city, true, false);
        check(city.mageLevel == cap && city.maxTownSpellAvailable[cap - 1] > 0 &&
              city.HasBuilding(cap - 1, false) && !city.HasBuilding(DOCK_ID, true),
              "Build All respects the guild limit and the absence of a berth");
        check(city.HasBuilding(HORDE_2_UPG_ID, true) == second &&
              (kind != eTownCastle || !city.HasBuilding(EXTRA_2_ID, true)) &&
              (!extra || city.HasBuilding(EXTRA_2_ID, true)) &&
              (kind != eTownInferno || !city.HasBuilding(SPECIAL_BUILDING_ID, true)),
              "Hordes, special buildings and hall decorations use their own faction slots");
        const int stock = DWELLING_6_UPG_ID - DWELLING_0_ID;
        city.population[stock] = 9;
        Era::editBuildings(city, true, true);
        check(city.population[stock] == 9, "Repeating Build All leaves recruits in their upgraded dwelling");
        Era::editBuilding(city, DWELLING_6_UPG_ID, false, true);
        check(city.HasBuilding(DWELLING_6_ID, false) && !city.HasBuilding(DWELLING_6_UPG_ID, true) &&
              !city.population[stock] && city.population[6] == 9, "Removal restores the dwelling with its stock");
        Era::editBuilding(city, cap - 1, false, true);
        check(city.mageLevel == cap - 1 && city.HasBuilding(cap - 2, false) &&
              !city.HasBuilding(cap - 1, true) && city.maxTownSpellAvailable[cap - 1] == 0 &&
              city.maxTownSpellAvailable[cap - 2] > 0, "One guild downgrade preserves the preceding level");
        Era::editBuildings(city, false, true);
        check(city.HasBuilding(HALL_VILLAGE_ID, false) && !city.HasBuilding(HALL_TOWN_ID, true) &&
              !city.HasBuilding(MAGE_GUILD_ID, true) && !city.mageLevel && !city.population[6] &&
              !city.maxTownSpellAvailable[0] && !city.HasBuilding(HORDE_ID, true),
              "Remove All leaves the Village Hall without stale guild spells or dwelling stock");
    }
}

static void placements()
{
    NewfullMap& map = gpGame->worldMap;
    static char ground[36 * 36 * 7 * 2 + 3 * sizeof(int)];
    {
        TGzFile file("trainer-map.gz", "wb6");
        file.write(ground, sizeof(ground));
    }
    gpGame->sMapHeader.HasTwoLayers = true;
    {
        TGzFile file("trainer-map.gz", "rb");
        if (map.Read(&file, 36, true, game::MapVersion) < 0) {
            check(false, "Start a two-layer trainer map");
            return;
        }
    }
    advManager view;
    advManager* oldView = gpAdvManager;
    gpAdvManager = &view;
    view.map = &map;
    view.advWindow = NULL;
    unsigned short* oldExtra = mapExtra;
    static unsigned short marks[36 * 36 * 2];
    mapExtra = marks;
    Headless::replace(launch_sample, sound);
    Headless::trainerPrompts();
    CSprite blank("guard", RType_advobj, 32, 32);
    const unsigned before = map.Sprites.size();
    shape(MINE, ABANDONED, 1, 0, "mine.def", blank);
    shape(ABANDONED_MINE, ABANDONED, 1, 0, "mine2.def", blank);
    shape(GARRISON, 1, 1, 0, "gate.def", blank);
    shape(GARRISON2, 1, 0, 1, "gate2.def", blank);
    shape(TREASURE_CHEST, 0, 0, 0, "box.def", blank);
    shape(PRISON, 0, 1, 0, "cell.def", blank);
    shape(TOWN, eTownCastle, 0, 0, "castle.def", blank);
    guarded();
    chests();
    prisons();
    towns();
    if (!gpGame->townPool.empty())
        buildings();
    map.Sprites.resize(before);
    mapExtra = oldExtra;
    gpAdvManager = oldView;
}

}

static void checkFixTrainer()
{
    inputManager keys;
    inputManager* oldKeys = gpInputManager;
    playerData* oldPlayer = gpCurPlayer;
    const int oldOwner = giCurPlayer;
    gpInputManager = &keys;
    giCurPlayer = 0;
    gpCurPlayer = &gpGame->player[0];
    gpCurPlayer->isHuman = gpCurPlayer->isLocal = true;
    replaceMember(&inputManager::GetCurrQuals, &FixTrainer::Input::keys);
    Era::startTrainer(true, false);
    FixTrainer::owners();
    FixTrainer::placements();
    gpInputManager = oldKeys;
    gpCurPlayer = oldPlayer;
    giCurPlayer = oldOwner;
}
