// The starting choices and the rules they leave active on the adventure map.
namespace ReachMaps {

static void neutralHeroes()
{
    hero* erdamon = gpGame->GetHero(eHeroErdamon);
    hero* kalt = gpGame->GetHero(eHeroKalt);
    erdamon->playerOwner = 0;
    kalt->playerOwner = 5;
    kalt->experience = 0;
    erdamon->SetSS(eSecSkillEstates, eMasteryBasic);
    erdamon->SetSS(eSecSkillBattleTactics, eMasteryBasic);
    armyGroup& troops = erdamon->heroArmy;
    troops.Initialize();
    troops.Add(eCreaturePixie, 11, 0);
    troops.Add(eCreatureAirElemental, 4, 1);
    troops.Add(eCreatureWaterElemental, 3, 3);
    troops.Add(eCreaturePikeman, 1, 4);
    Era::prepareHeroes(true);
    check(troops.armies[0] == eCreaturePixie && erdamon->SSLevel[eSecSkillBattleTactics] &&
          !Era::fated(kalt, Era::GainsExperience), "loading leaves the saved party and skills alone");

    Era::startHeroes();
    if (!Era::unitAvailable(eCreatureWerewolf)) {
        check(troops.armies[0] == eCreaturePixie && !Era::fated(kalt, Era::GainsExperience),
              "a stock creature table keeps the old Conflux heroes");
        return;
    }
    check(troops.armies[0] == eCreatureHalfling && troops.numTroops[0] == 11 &&
          troops.armies[1] == eCreatureBoar && troops.numTroops[1] == 4 &&
          troops.armies[2] == eCreatureNone && troops.armies[3] == eCreatureFireMessenger &&
          troops.numTroops[3] == 3 && troops.armies[4] == eCreaturePikeman,
          "Neutral Town replaces the three Conflux stacks in place");
    check(!erdamon->SSLevel[eSecSkillEstates] && !erdamon->SSLevel[eSecSkillBattleTactics] &&
          erdamon->SSLevel[eSecSkillDefense] == eMasteryAdvanced,
          "Erdamon exchanges Tactics and Estates for Advanced Armorer");
    gpGame->day = 2;
    Era::fatesMorning(0);
    check(Era::fated(kalt, Era::GainsExperience) && !Era::fated(erdamon, Era::GainsExperience) &&
          !kalt->experience, "Kalt waits for his owner's turn");
    Era::fatesMorning(5);
    check(kalt->experience == 100, "Kalt earns his daily hundred experience");
}

static void openMap()
{
    for (int i = 0; i < kNumPlayers; ++i)
        gpGame->sMapHeader.teamInfo[i] = char(i);
    const int cells = MAP_WIDTH * MAP_HEIGHT * gpGame->GetNumMapLevels();
    unsigned short* old = mapExtra;
    std::vector<unsigned short> bits(cells, MAP_EXTRA_MONSTER);
    mapExtra = &bits[0];
    Headless::silence();
    Era::newGame();
    check(Headless::said.size() == 1 && std::count(bits.begin(), bits.end(), MAP_EXTRA_MONSTER | 1) == cells,
          "the open map dialog initially marks only the human player");
    std::fill(bits.begin(), bits.end(), MAP_EXTRA_MONSTER);
    Headless::silence();
    Headless::answers.push_back(kNumPlayers);
    Era::newGame();
    check(Headless::answers.empty() && std::count(bits.begin(), bits.end(), MAP_EXTRA_MONSTER | 0x21) == cells,
          "marking every row reveals the map to players 0 and 5 but no empty seats");
    mapExtra = old;
    gpGame->clear_event_records();
}

static void neutralTowns()
{
    const char* names[] = {"Castle", "Rampart", "Tower", "Inferno", "Necropolis",
                           "Dungeon", "Stronghold", "Fortress", "Conflux"};
    for (int i = 0; i < kNumTownTypes; ++i)
        gTownTypeNames[i + 1] = names[i];

    // The test surface has no town drawings. The picker still uses the map
    // entrances and real town records, including the owner's garrison.
    gpGame->townPool.resize(2);
    for (int id = 0; id < 2; ++id) {
        town& city = gpGame->townPool[id];
        city.townType = eTownRampart;
        city.playerOwner = id - 1;
        city.garrisonHero = city.occupyingHero = eHeroNone;
        city.ownTroops().Initialize();
        city.ownTroops().Add(eCreatureCentaur, 13, 0);
        NewmapCell* gate = gpGame->worldMap.cell(6 + id * 8, 6, 0);
        gate->type = TOWN;
        gate->is_trigger = true;
        gate->objectIndex = city.townType;
        gate->extraInfo = id;
    }
    Headless::silence();
    Headless::answers.push_back(0);
    Headless::answers.push_back(1);
    Era::changeNeutralTowns();
    town& neutral = gpGame->townPool[0];
    town& owned = gpGame->townPool[1];
    check(Headless::said.size() == 3 && Headless::answers.empty() &&
          Headless::heard("at least one type of town"), "an empty town selection asks again");
    check(neutral.townType == eTownCastle && gpGame->worldMap.cell(6, 6, 0)->objectIndex == eTownCastle &&
          neutral.ownTroops().numTroops[0] == 13 && (neutral.ownTroops().armies[0] == eCreaturePikeman ||
          neutral.ownTroops().armies[0] == eCreatureHalberdier) && owned.townType == eTownRampart &&
          owned.ownTroops().armies[0] == eCreatureCentaur, "only the neutral garrison changes to Castle troops");

    // On the next map, accept the remembered choice unchanged. The profile's
    // original default was Tower. The previous map's selection takes precedence.
    owned.playerOwner = -1;
    Headless::silence();
    Era::changeNeutralTowns();
    check(Headless::said.size() == 1 && owned.townType == eTownCastle,
          "the next neutral town picker remembers Castle in the profile");
}

static void choices()
{
    openMap();
    neutralTowns();
    neutralHeroes();

    static advManager view;
    type_point place(18, 19, 0);
    NewmapCell* bottle = gpGame->worldMap.cell(place);
    bottle->type = CREATURE_BANK;
    bottle->objectIndex = 19;
    bottle->GroundSet = eTerrainWater;
    bottle->is_trigger = true;
    bottle->extraInfo = 0;
    Headless::silence();
    view.pickUpBottle(bottle, place);
    check(Headless::said.empty(), "the bottle cannot be picked up before its battle is won");
    bottle->creature_bank_info.empty = true;
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    view.pickUpBottle(bottle, place);
    check(Headless::answers.empty() && Headless::heard("pick up the bottle") &&
          bottle->type == CREATURE_BANK && bottle->is_trigger && bottle->creature_bank_info.empty,
          "declining leaves the cleared bottle for a later visit");
    std::string note;
    check(Era::bottleText("Avoid the whirlpools", note) && note.find("hidden message") != std::string::npos &&
          note.find("Avoid the whirlpools") != std::string::npos, "the bottle's message contains the tavern rumor");
}

static int itemsOfClass(const hero& who, int quality)
{
    int count = 0;
    for (int i = 0; i < kNumArtifacts; ++i)
        if ((akArtifactTraits[i].m_class & quality) && who.HasArtifact(TArtifact(i)))
            ++count;
    return count;
}

static void levelGifts()
{
    memset(gpGame->reservedArtifactInfo, 0, sizeof(gpGame->reservedArtifactInfo));
    gpGame->InitRandomArtifacts();
    hero& human = *gpGame->GetHero(eHeroHalon);
    hero& rival = *gpGame->GetHero(eHeroGier);
    human.playerOwner = 0;
    rival.playerOwner = 5;
    Headless::silence();
    human.Level = 6;
    rival.Level = 6;
    enterLevel(&human);
    enterLevel(&rival);
    check(itemsOfClass(rival, ArtifactClassTreasure) == 1 && !itemsOfClass(human, ArtifactClassMinor) &&
          Headless::said.empty(), "at level six the computer gets a Treasure while the player waits");
    Era::LevelPlan batch(&human, 0, 4);
    Era::runLevel(&human, batch, Era::HeroLevelPhaseBatch);
    check(itemsOfClass(human, ArtifactClassTreasure) == 1 && itemsOfClass(human, ArtifactClassMinor) == 1 &&
          Headless::said.size() == 1 && Headless::heard(human.name),
          "levels five and six award a Treasure and a Minor artifact in one message");
    rival.Level = 12;
    enterLevel(&rival);
    check(itemsOfClass(rival, ArtifactClassMinor) == 1 && Headless::said.size() == 1,
          "the computer reaches the same artifact class at level twelve");

    // Restrict the real draw to another copy of the occupied weapon.
    // The artifact may still be drawn when the hero cannot carry it.
    memset(gpGame->reservedArtifactInfo, 1, sizeof(gpGame->reservedArtifactInfo));
    gpGame->reservedArtifactInfo[eArtifactCentaursAxe] = false;
    gpGame->InitRandomArtifacts();
    hero full;
    full.initialize(eHeroRion);
    full.playerOwner = 0;
    full.Level = 3;
    check(full.GiveArtifact(type_artifact(eArtifactCentaursAxe), false, false) &&
          full.IsWieldingArtifact(eArtifactCentaursAxe), "The only permitted weapon is already equipped");
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        full.add_to_backpack(type_artifact(eArtifactTargOfTheRampagingOgre), -1);
    Headless::silence();
    Era::LevelPlan noRoom(&full, 0, 2);
    Era::runLevel(&full, noRoom, Era::HeroLevelPhaseBatch);
    check(gpGame->artifactAllocInfo[eArtifactCentaursAxe] && Headless::said.empty() &&
          full.get_number_in_backpack(true) == HERO_BACKPACK_CAPACITY,
          "The level award does not announce a gift that failed to enter a full backpack");
    full.clearBackpackSlot(HERO_BACKPACK_CAPACITY-1);
    ++full.Level;
    Era::LevelPlan oneSpace(&full, 0, 3);
    Era::runLevel(&full, oneSpace, Era::HeroLevelPhaseBatch);
    check(Headless::said.size() == 1 &&
          full.get_backpack(HERO_BACKPACK_CAPACITY-1).type == eArtifactCentaursAxe,
          "The next level puts the gift in the freed slot and announces it once");
}

static void charter()
{
    game& g = *gpGame;
    NewfullMap& map = g.worldMap;
    const type_point place(7, 8, 0);
    const TArtifact item = eArtifactTargOfTheRampagingOgre;
    NewmapCell* pickup = map.cell(place);
    pickup->type = ARTIFACT;
    pickup->is_trigger = true;
    pickup->objectIndex = item;

    // Castle's Warlord's Banner is generated by the rule. The other banner
    // has a custom garrison from the map, independent of the town guards.
    const bool banners = Era::hasTemplate(ARTIFACT, eArtifactWarlordsBanner);
    CSprite blank("banner", RType_advobj, 32, 32);
    NewmapCell* gate = map.cell(14, 11, 0);
    if (banners) {
        CObjectType shape = Maps::triggerShape(ARTIFACT, eArtifactWarlordsBanner, 1);
        shape.ImageName = map.get_type(ARTIFACT, eArtifactWarlordsBanner)->ImageName;
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(&blank);
        map.set_base_type_ids();
        g.townPool.resize(1);
        town& city = g.townPool[0];
        city.townType = eTownCastle;
        city.playerOwner = 0;
        city.mapX = 14;
        city.mapY = 10;
        city.mapZ = 0;
        gate->Passable = true;
        map.CustomTreasureList.resize(1);
        TreasureData& treasure = map.CustomTreasureList[0];
        treasure.HasCustomGuardians = true;
        treasure.Guardians.Initialize();
        treasure.Guardians.Add(eCreaturePikeman, 3, 0);
        NewmapCell* custom = map.cell(19, 16, 0);
        custom->type = ARTIFACT;
        custom->objectIndex = eArtifactWarlordsBanner;
        custom->is_trigger = true;
        custom->extraInfo = 0;
        custom->custom_artifact_info.custom = 1;
    }
    g.sSetup.difficulty = 1;
    Era::startCharter(false);
    if (banners) {
        const armyGroup& defenders = map.CustomTreasureList[0].Guardians;
        check(gate->type == ARTIFACT && gate->objectIndex == eArtifactWarlordsBanner &&
              gate->artifact_info.price == const_free_artifact && gate->artifact_info.guard == eCreatureCavalier &&
              gate->artifact_info.guard_qty == 1, "an owned Castle starts with a free banner and one Cavalier");
        g.week = 3;
        Era::charterDay();
        check(gate->artifact_info.guard_qty == 1 && defenders.numTroops[0] == 3,
              "Normal difficulty skips banner growth in week three");
        g.month = 2;
        g.week = 1;
        Era::charterDay();
        check(gate->artifact_info.guard_qty == 2 && gate->artifact_info.price == const_artifact_defended &&
              map.Objects.size() == 1 && map.Objects[0].extraInfo == gate->extraInfo &&
              defenders.numTroops[0] == 4, "a new month guards both the town banner and the map maker's banner");
        map.Sprites.clear();
    } else {
        check(!(Era::activeMapRules() & (1 << 20)), "a map without the banner template excludes this rule");
    }

    hero& who = *g.GetHero(eHeroXeron);
    who.playerOwner = 0;
    check(who.GiveArtifact(type_artifact(item), false, false) && Era::read(Era::OriginalItem, Era::tile(place)) == item,
          "the first copy comes from an artifact present on the starting map");
    Headless::silence();
    Era::duplicatePickup(&who, place, item, true);
    Era::duplicatePickup(&who, place, item, true);
    check(who.get_artifact(eArtifactSlotLeftHand).type == item && who.get_backpack(0).type == item &&
          who.get_backpack(1).type == eArtifactNone && Headless::said.size() == 1 &&
          Headless::heard(akArtifactTraits[item].m_name) && Headless::firstIcon.resource == RES_ARTIFACT &&
          Headless::firstIcon.qualifier == item && !Era::read(Era::OriginalItem, Era::tile(place)),
          "the player sees one named duplicate and keeps it in the backpack");
    levelGifts();
}

} // namespace ReachMaps
