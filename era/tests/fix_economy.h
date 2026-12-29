// Paid upgrades without option 171. Keep the saved improvement, and
// double the actual week's goods without a random replacement roll.
static void checkFixEconomy()
{
    hero* worker = gpGame->GetHero(eHeroLoynis);
    worker->initialize(eHeroLoynis);
    worker->playerOwner = 5;
    worker->SSLevel[eSecSkillEstates] = eMasteryBasic;
    gpGame->player[5].numTowns = 0;
    Headless::silence();
    int slot, part;
    check(Era::findSkillItem(79, slot, part) && inspectEstate(worker, slot, part, false) &&
          Era::findSkillItem(102, slot, part) && inspectEstate(worker, slot, part, true) &&
          inspectEstate(worker, 0, Era::SkillPartPicture, false, 0) &&
          inspectEstate(worker, 7, Era::SkillPartPicture, true, 1) &&
          Headless::heard("{0} gold per day"), "both ends of the hero and meeting skill rows show Economy");
    check(!Era::findSkillItem(78, slot, part) && !Era::findSkillItem(103, slot, part) &&
          !inspectEstate(worker, -1, Era::SkillPartPicture, false, 0) &&
          !inspectEstate(worker, 8, Era::SkillPartPicture, false, 1),
          "Economy leaves controls beyond the skill rows alone");
    Headless::silence();
    NewfullMap& map = gpGame->worldMap;
    NewmapCell* wheel = map.cell(6,7,0);
    NewmapCell* mill = map.cell(7,7,0);
    wheel->type = WATER_WHEEL;
    wheel->object_type_index = 804;
    wheel->is_trigger = true;
    mill->type = WINDMILL;
    mill->object_type_index = 805;
    mill->is_trigger = true;
    wheel->set_wheel_gold(500);
    mill->set_windmill(GEMS, 4);
    Era::store(Era::EnhancedSite, 804, 1);
    Era::mithrilWeek();
    check(wheel->get_wheel_gold() == 1000 && mill->get_windmill_amount() == 4,
          "only the improved wheel pays double before the mill is purchased");
    Era::store(Era::EnhancedSite, 805, 1);
    {
        TGzFile save("state-test.gz","wb6");
        check(Era::saveState(&save), "save the mill and wheel improvements");
    }
    Era::clearState();
    {
        TGzFile save("state-test.gz","rb");
        check(Era::loadState(&save), "load the mill and wheel improvements");
    }
    wheel->set_wheel_gold(1000);
    mill->set_windmill(MERCURY, 5);
    Era::RandomStream after(109);
    SRand(109);
    Era::mithrilWeek();
    check(wheel->get_wheel_gold() == 2000 && mill->get_windmill_resource() == MERCURY &&
          mill->get_windmill_amount() == 10 && !Era::read(Era::MithrilCache, 805) &&
          Random(1,12) == after.between(1,12),
          "saved mill and wheel upgrades double the new week without option 171");
}

// The computer must restore its town before it can hire from a tavern.
// A failed order keeps the old faction, dwelling restrictions and ghosts.
static void checkRuinOrder(town& city, hero& visitor)
{
    playerData& owner = gpGame->player[city.playerOwner];
    const bool human = owner.isHuman;
    owner.isHuman = false;
    city.set_mask(bitNumber[BLACKSMITH_ID]);
    city.set_legal_buildings(~__int64(0));
    city.occupyingHero = eHeroHalon;
    visitor.hero_class = THeroClass(eTownCastle * 2);
    visitor.heroArmy.Initialize();
    visitor.heroArmy.Add(eCreaturePikeman, 10, 0);
    Era::store(Era::TownRuin, 0, -1);
    Era::store(Era::TownRuin, 5, 37);
    int* costs = city.get_build_cost_array(HALL_VILLAGE_ID);
    const int price = costs[GOLD];
    costs[GOLD] = price > 0 ? price : 1;
    for (int i = 0; i < NUM_RESOURCES; ++i)
        owner.resources[i] = costs[i];
    city.builtThisTurn = 1;
    check(!city.buy_building(TAVERN_ID) && owner.resources[GOLD] == costs[GOLD] &&
          Era::needsRestoration(city) && Era::read(Era::TownRuin, 5) == 37 &&
          city.townType == eTownTower && visitor.heroArmy.armies[1] == eCreatureNone,
          "an already spent building day does not release the ghosts");
    city.builtThisTurn = 0;
    --owner.resources[GOLD];
    check(!city.buy_building(TAVERN_ID) && owner.resources[GOLD] == costs[GOLD]-1 &&
          Era::needsRestoration(city) && Era::read(Era::TownRuin, 5) == 37 && city.townType == eTownTower &&
          city.HasBuilding(BLACKSMITH_ID, false) && !city.is_legal_building(EXTRA_1_ID) &&
          visitor.heroArmy.armies[1] == eCreatureNone &&
          gpGame->get_cell(city.get_location())->objectIndex == eTownTower,
          "an unaffordable AI repair leaves the town and visitor unchanged");
    ++owner.resources[GOLD];
    owner.isHuman = true;
    check(!city.buy_building(HALL_VILLAGE_ID) && Era::needsRestoration(city) &&
          owner.resources[GOLD] == costs[GOLD], "a human cannot bypass restoration with an ordinary order");
    owner.isHuman = false;
    check(!city.buy_building(TAVERN_ID) && !Era::needsRestoration(city) &&
          city.townType == eTownCastle && city.HasBuilding(HALL_VILLAGE_ID, false) &&
          !city.HasBuilding(BLACKSMITH_ID, false) && !city.HasBuilding(TAVERN_ID, false) && city.builtThisTurn &&
          !owner.resources[GOLD] && !Era::read(Era::TownRuin, 5) &&
          visitor.heroArmy.armies[1] == eCreatureGhost && visitor.heroArmy.numTroops[1] == 37 &&
          gpGame->get_cell(city.get_location())->objectIndex == eTownCastle,
          "a paid hall restores the town and awards ghosts once without promising the AI its tavern");
    costs[GOLD] = price;
    owner.isHuman = human;
}

static void checkFixDemolition()
{
    game& g = *gpGame;
    giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &g.player[0];
    g.townPool.resize(1);
    town& city = g.townPool[0];
    city.id = 0;
    city.mapX = 12;
    city.mapY = 14;
    city.mapZ = 0;
    city.townType = eTownCastle;
    city.playerOwner = 0;
    city.occupyingHero = eHeroHalon;
    city.garrisonHero = eHeroGem;
    city.set_mask(bitNumber[HALL_VILLAGE_ID]);
    city.set_legal_buildings(0);
    city.get_army().Initialize();
    hero* visitor = g.GetHero(eHeroHalon);
    visitor->playerOwner = 0;
    visitor->experience = 2000;
    visitor->heroArmy.Initialize();
    visitor->heroArmy.Add(eCreaturePikeman, 100, 0);
    const i32 gold = gpCurPlayer->resources[GOLD];
    Headless::silence();
    check(Era::demolition() && Era::townClick(city, HALL_VILLAGE_ID, true, "") &&
          !Headless::said.empty() && city.HasBuilding(HALL_VILLAGE_ID, false) &&
          city.garrisonHero == eHeroGem && !Era::read(Era::TownRuin, 0) && gpCurPlayer->resources[GOLD] == gold,
          "a visiting hero cannot destroy the last hall over a garrison hero");

    Era::store(Era::TownRuin, 0, -1);
    city.set_mask(bitNumber[BLACKSMITH_ID]);
    Era::leaveTowns();
    Era::ruinMorning(0);
    check(city.garrisonHero == eHeroGem && city.occupyingHero == eHeroHalon && city.playerOwner == 0 &&
          !g.get_cell(city.get_location())->IsBlocked, "a loaded ruin with an occupied exit keeps both heroes");
    city.occupyingHero = eHeroNone;
    gpCurPlayer->numHeroes = Era::maxHeroes();
    city.get_army().Add(eCreaturePikeman, 10, 0);
    Era::leaveTowns();
    Era::ruinMorning(0);
    check(city.garrisonHero == eHeroGem && city.playerOwner == 0, "a full hero roster postpones evacuation");
    gpCurPlayer->numHeroes = 0;
    city.garrisonHero = eHeroNone;
    city.occupyingHero = eHeroHalon;

    check(!Era::hasHall(city),
          "the ruined smithy excludes both masters");
    for (int hall = HALL_VILLAGE_ID; hall <= HALL_CAPITOL_ID; ++hall) {
        city.set_mask(bitNumber[hall] | bitNumber[BLACKSMITH_ID] | bitNumber[MAGE_GUILD3_ID]);
        check(Era::hasHall(city), "every hall tier allows the smith and enchantment masters");
    }
    city.set_mask(bitNumber[BLACKSMITH_ID]);
    if (!modFile("WoG","hmm35wog.pac"))
        return;
    g.InsertObject(city.mapX + 2, city.mapY, city.mapZ, TOWN, eTownCastle, city.id);
    NewmapCell* gate = g.get_cell(city.get_location());
    check(gate->type == TOWN && gate->object_type_index >= 0, "use the entrance and picture of a Castle");
    if (gate->type != TOWN || gate->object_type_index < 0)
        return;
    check(town::InitializeBuildingCostsTables(), "load demolition building prices");
    city.mageLevel = 0;
    city.set_legal_buildings(~__int64(0));
    city.ownTroops().Initialize();
    visitor->hero_class = THeroClass(eTownTower * 2);
    // 0 decline the second question, 1 short experience, 2 short army,
    // 3 short funds, 4 refuse payment. None may change the build mask.
    for (int attempt = 0; attempt < 5; ++attempt) {
        Headless::silence();
        Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
        Headless::answers.push_back(DIALOG_RETURN_CHOICE_2);
        Headless::answers.push_back(attempt ? DIALOG_RETURN_ACCEPT : DIALOG_RETURN_CANCEL);
        if (attempt == 4)
            Headless::answers.push_back(DIALOG_RETURN_CANCEL);
        visitor->experience = attempt == 1 ? 1999 : 2000;
        visitor->heroArmy.numTroops[0] = attempt == 2 ? 99 : 100;
        i32 purse = attempt == 3 ? 499 : 500;
        gpCurPlayer->resources[GOLD] = purse;
        check(Era::townClick(city, BLACKSMITH_ID, true, "") && Headless::answers.empty() &&
              city.townType == eTownCastle && !city.is_legal_building(EXTRA_1_ID) &&
              city.HasBuilding(BLACKSMITH_ID, false) && Era::read(Era::TownRuin, 0) == -1 &&
              gpCurPlayer->resources[GOLD] == purse, "restoration changes nothing on refusal or unmet requirements");
        if (attempt == 1 || attempt == 2)
            check(Headless::heard(Era::wogText(attempt == 1 ? 30 : 19)), "ordinary demolition checks both experience and army strength");
    }
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_2);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(Era::townClick(city, BLACKSMITH_ID, true, "") && Headless::answers.empty() &&
          city.townType == eTownTower && city.is_legal_building(EXTRA_1_ID) &&
          city.HasBuilding(HALL_VILLAGE_ID, false) && !Era::read(Era::TownRuin, 0) &&
          !gpCurPlayer->resources[GOLD], "the chosen faction, limits and price commit together");
    check(gate->objectIndex == eTownTower &&
          g.worldMap.ObjectTypes[g.worldMap.Objects[gate->object_type_index].TypeID].ImageName == gTownSpriteNames[eTownTower],
          "a restored Tower without a fort immediately displays the ordinary village");
    city.set_mask(bitNumber[HALL_VILLAGE_ID] | bitNumber[DWELLING_6_UPG_ID]);
    memset(city.population, 0, sizeof(city.population));
    for (int r = 0; r < NUM_RESOURCES; ++r)
        gpCurPlayer->resources[r] = r == GOLD ? 100000 : 0;
    Headless::silence();
    check(Era::townClick(city, DWELLING_6_UPG_ID, true, "") &&
          !city.HasBuilding(DWELLING_6_UPG_ID, false) && gpCurPlayer->resources[MERCURY] == 5 &&
          gpCurPlayer->resources[SULFUR] == 5 && gpCurPlayer->resources[CRYSTAL] == 5 &&
          gpCurPlayer->resources[GEMS] == 5 && !gpCurPlayer->resources[WOOD] &&
          !gpCurPlayer->resources[ORE] && Headless::heard(Era::wogText(15)) &&
          Headless::firstIcon.resource == CRYSTAL && Headless::firstIcon.qualifier == 5,
          "the upgraded seventh dwelling pays and shows both pairs of rare resources");
    checkRuinOrder(city, *visitor);
}

static void checkPairedArtifact()
{
    game& g = *gpGame;
    NewfullMap& map = g.worldMap;
    const type_point p(12, 14, 0);
    const TArtifact item = eArtifactTargOfTheRampagingOgre;
    ExtraInfoUnion guarded;
    guarded.extraInfo = 0;
    guarded.artifact_info.price = const_artifact_defended;
    guarded.artifact_info.guard = eCreaturePikeman;
    guarded.artifact_info.guard_qty = 2;
    g.InsertObject(p.x, p.y, p.z, ARTIFACT, item, guarded.extraInfo);
    NewmapCell* cell = map.cell(p);
    check(cell->type == ARTIFACT && cell->IsDefendedArtifact(), "place a guarded shield for the paired pickup");
    if (cell->type != ARTIFACT)
        return;
    const int key = Era::tile(p);
    Era::store(Era::OriginalItem, key, item);
    Era::store(Era::GuardedBanner, key, 1);
    hero& visitor = *g.GetHero(eHeroXeron);
    visitor.initialize(eHeroXeron);
    visitor.playerOwner = 0;
    bool ready = visitor.equip_artifact(type_artifact(eArtifactShieldOfTheDwarvenLords), eArtifactSlotLeftHand);
    for (int i = 0; i < HERO_BACKPACK_CAPACITY - 1; ++i)
        ready = ready && visitor.add_to_backpack(type_artifact(eArtifactCentaursAxe), -1);
    check(ready && visitor.GiveArtifact(type_artifact(item), false, false) &&
          visitor.get_number_in_backpack(true) == HERO_BACKPACK_CAPACITY,
          "the first shield fills the last backpack slot");
    Headless::silence();
    check(Era::duplicatePickup(&visitor,p,item,true) == Era::PairOnGround &&
          !cell->extraInfo && !map.Objects[cell->object_type_index].extraInfo &&
          !Era::read(Era::OriginalItem, key) && !Era::read(Era::GuardedBanner, key) && Headless::said.empty(),
          "a full bag leaves a free copy without the defeated guards or a false receipt");
    bool ok;
    {
        TGzFile file("maps-pair.gz", "wb6");
        ok = map.Save(&file, 36, true) == 0 && Era::saveState(&file);
    }
    Era::clearState();
    if (ok) {
        TGzFile file("maps-pair.gz", "rb");
        ok = map.Load(&file, 36, true, game::SavedGameVersion) == 0 && Era::loadState(&file);
    }
    cell = map.cell(p);
    visitor.clearBackpackSlot(0);
    check(ok && cell->type == ARTIFACT && !cell->extraInfo && cell->GetArtifactIndex() == item &&
          visitor.GiveArtifact(type_artifact(item), false, false) &&
          Era::duplicatePickup(&visitor,p,item,true) == Era::SingleItem &&
          visitor.get_backpack(0).type == item && visitor.get_backpack(HERO_BACKPACK_CAPACITY - 1).type == item,
          "after reload a freed slot takes the unclaimed second shield, without a new pair");
    visitor.clearBackpackSlot(1);
    Era::store(Era::OriginalItem, key, item);
    check(Era::duplicatePickup(&visitor,p,item,true) == Era::SingleItem &&
          visitor.get_backpack(1).type == eArtifactNone, "two existing shields still exclude a third copy");
}

static void checkChangingMines()
{
    game& g = *gpGame;
    NewfullMap& map = g.worldMap;
    g.minePool.resize(3);
    const int kinds[] = {SULFUR, WOOD, ABANDONED};
    int objects[3];
    for (int i = 0; i < 3; ++i) {
        mine& m = g.minePool[i];
        m.mapX = 8 + 8 * i;
        m.mapY = 22;
        m.mapZ = 1;
        m.playerOwner = i ? NO_PLAYER : 1;
        m.is_abandoned = i == 2;
        m.type = i == 2 ? ORE : kinds[i];
        g.InsertObject(m.mapX + 1, m.mapY, m.mapZ, MINE, kinds[i], i);
        NewmapCell* gate = map.cell(m.mapX, m.mapY, m.mapZ);
        objects[i] = gate->object_type_index;
        check(gate->type == MINE && gate->extraInfo == i && objects[i] >= 0, "use the mine's actual entrance");
        if (objects[i] < 0)
            return;
    }
    const int id = objects[0];
    const unsigned frame = map.Objects[id].frameOffset;
    mine& site = g.minePool[0];
    site.m_guards.Add(eCreaturePikeman, 12, 0);
    Era::store(Era::MineBoost, 1, 2);
    hero* who = g.GetHero(eHeroGem);
    who->mapX = site.mapX;
    who->mapY = site.mapY;
    who->mapZ = site.mapZ;
    who->obscure_cell();
    g.day = 1;
    g.week = 2;
    Era::RandomStream rolls(1);
    SRand(1);
    Era::charterDay();
    NewmapCell* gate = map.cell(8, 22, 1);
    check(site.type == WOOD && site.type == rolls.between(WOOD, GOLD) &&
          gate->type == HERO && gate->get_map_object() == MINE && gate->get_map_extraInfo() == 0 &&
          site.playerOwner == 1 && site.m_guards.numTroops[0] == 12 && map.Objects[id].frameOffset == frame,
          "the Monday sawmill still has its visitor, owner, guards and animation phase");
    who->restore_cell();
    const CObjectType& mill = map.ObjectTypes[map.Objects[id].TypeID];
    check(gate->type == MINE && gate->objectIndex == WOOD && gate->object_type_index == id &&
          Era::mineImage(&map.ObjectTypes[map.Objects[id].TypeID])->Extra == WOOD &&
          mill.Width == 5 && map.cell(6, 22, 1)->Passable && !map.cell(7, 22, 1)->Passable,
          "the sawmill picture does not close the road beside the old sulfur mine");
    check(g.minePool[1].type == WOOD && !Era::read(Era::MineBoost, 1) &&
          g.minePool[2].is_abandoned && g.minePool[2].type == rolls.between(WOOD, GOLD) &&
          map.cell(24,22,1)->objectIndex == ABANDONED &&
          Random(1,1000) == rolls.between(1,1000),
          "one week's protection skips a roll, and the abandoned mine conceals its new yield");
    g.sSetup.difficulty = 1;
    memset(g.sSetup.handicap, 0, sizeof(g.sSetup.handicap));
    g.calculate_production();
    check(g.player[1].ai.turnProductionResource[WOOD] == 2 && !g.player[1].ai.turnProductionResource[SULFUR],
          "the new map picture agrees with actual daily production");

    g.ClaimMine(2, 1, const_initialization_action);
    CObjectType& claimed = map.ObjectTypes[map.Objects[objects[2]].TypeID];
    check(claimed.Extra == ABANDONED && Era::mineImage(&claimed)->Extra == g.minePool[2].type,
          "capture reveals the resource and preserves the abandoned subtype for combat");
    g.week = 3;
    SRand(8); // Sulfur again. The old 5-column image occupied more tiles than this sprite.
    Era::charterDay();
    CObjectType& narrower = map.ObjectTypes[map.Objects[id].TypeID];
    check(site.type == SULFUR && gate->objectIndex == SULFUR && Era::mineImage(&narrower)->Width == 3 &&
          map.cell(6, 22, 1)->Passable && gate->extraInfo == 0, "a narrower sprite uses its own drawing origin");
    // The map stream contains the drawing. The game loads minePool
    // separately after NewfullMap::Load clears all the site pools.
    std::vector<mine> sites(g.minePool);
    bool ok;
    {
        TGzFile file("maps-mine.gz", "wb6");
        ok = map.Save(&file, 36, true) == 0;
    }
    if (ok) {
        TGzFile file("maps-mine.gz", "rb");
        ok = map.Load(&file, 36, true, game::SavedGameVersion) == 0;
    }
    g.minePool.swap(sites);
    gate = map.cell(8,22,1);
    check(ok && gate->objectIndex == SULFUR && gate->object_type_index == id &&
          Era::mineImage(&map.ObjectTypes[map.Objects[id].TypeID])->Width == 3 &&
          map.cell(6,22,1)->Passable, "a reloaded mine keeps its drawing origin, footprint and pool index");
    if (!ok)
        return;
    mine& restored = g.minePool[0];
    restored.type = GOLD; // The frozen version changed production but left the picture unchanged.
    Era::RandomStream next(735);
    SRand(735);
    Era::loadCharter();
    check(gate->objectIndex == GOLD && gate->extraInfo == 0 && restored.type == GOLD &&
          restored.m_guards.numTroops[0] == 12 && Random(0,10000) == next.between(0,10000),
          "loading a legacy rule set synchronizes the actual mine yield without another weekly roll");
    g.minePool.clear();
}

static void checkFixMapRules()
{
    game& g = *gpGame;
    check(Maps::loadGround(36, true), "load both levels for the map rules");
    g.sMapHeader.HasTwoLayers = true;
    unsigned short* const saved = mapExtra;
    std::vector<unsigned short> fog(2 * MAP_WIDTH * MAP_HEIGHT);
    mapExtra = &fog[0];
    g.day = g.week = g.month = 1;
    Era::startCharter(false);
    check(Era::activeMapRules() == 2816, "paired artifacts, Perpetual Darkness and changing mines are active");
    hero* mover = g.GetHero(eHeroHalon);
    mover->initialize(eHeroHalon);
    mover->mapX = mover->mapY = 16;
    mover->mapZ = 1;
    hero* rival = g.GetHero(eHeroGem);
    rival->initialize(eHeroGem);
    rival->playerOwner = 5;
    rival->mapX = rival->mapY = 4;
    rival->mapZ = 0;
    const int teams[kNumPlayers] = {0, 1, 2, 0, 1, 3, 0, 3};
    for (int i = 0; i < kNumPlayers; ++i) {
        g.sMapHeader.teamInfo[i] = teams[i];
        g.playerDead[i] = false;
        g.player[i].isLocal = g.player[i].isHuman = i != 5;
    }
    const int seats[] = {7, 0, 1, 2, 5};
    const int charts[] = {0xa0, 0x49, 0x12, 0x04, 0xff};
    for (int day = 1; day <= 2; ++day) {
        g.day = day;
        for (int turn = 0; turn < 5; ++turn) {
            mover->playerOwner = seats[turn];
            std::fill(fog.begin(), fog.end(), 0xff | MAP_EXTRA_MONSTER);
            Era::conceal(mover);
            int visible = MAP_EXTRA_MONSTER | charts[turn];
            check(*GetMapExtraPtr(33, 33, 0) == visible && *GetMapExtraPtr(33, 33, 1) == visible,
                  "Perpetual Darkness protects the current seat and its allies on both layers, skipping the AI");
            check((*GetMapExtraPtr(4, 4, 0) & 0xa0) == 0xa0,
                  "opponents still see their own hero and share direct sight with allies");
        }
    }
    mover->playerOwner = 0;
    g.player[0].isLocal = false;
    Era::conceal(mover);
    check((*GetMapExtraPtr(33, 33, 1) & 255) == 255, "a remote human step does not run a local shroud");
    g.clear_event_records();
    mapExtra = saved;
    checkPairedArtifact();
    checkChangingMines();
    g.sMapHeader.HasTwoLayers = false;
    loadEmptySurface();
}
