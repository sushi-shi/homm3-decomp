// Real town, army and map actions for the GEM and WoG rules.
namespace RelicChecks {

static void rebuild(TTownType faction, bool fourth, bool fifth)
{
    town city;
    city.playerOwner = 0;
    city.townType = faction;
    city.clearBuildings();
    city.set_legal_buildings(bitNumber[MAGE_GUILD4_ID] | bitNumber[MAGE_GUILD5_ID]);
    city.BuildBuilding(HALL_VILLAGE_ID, true, true);
    check(city.HasBuilding(HALL_VILLAGE_ID, false) &&
          city.is_legal_building(MAGE_GUILD4_ID) == fourth &&
          city.is_legal_building(MAGE_GUILD5_ID) == fifth,
          "rebuilding the village hall restores only the guild floors of a generated town's faction");
}

static void guilds()
{
    char path[sizeof(gpGame->sSetup.m_path)];
    memcpy(path, gpGame->sSetup.m_path, sizeof(path));
    strcpy(gpGame->sSetup.m_path, "Maps");
    rebuild(eTownTower, false, false);
    strcpy(gpGame->sSetup.m_path, "Random_Maps");
    rebuild(eTownStronghold, false, false);
    rebuild(eTownCastle, true, false);
    rebuild(eTownTower, true, true);
    memcpy(gpGame->sSetup.m_path, path, sizeof(path));
}

// Keep BuildObj's construction step without the town panorama or the fade.
struct TownScreen {
    void build(int id)
    {
        town* city = gpTownManager->currTown;
        if (!city->HasBuilding(id, true))
            city->BuildBuilding(id, true, true);
    }
};

// A nested dialog may change the equipment while a construction
// question is open. Leave the replacement at the same physical slot.
static int changePrice(const char* text, const std::vector<type_dialog_resource>& pictures,
                       int type, const char (*captions)[24], Era::PictureLayout layout)
{
    hero* payer = gpGame->GetHero(gpTownManager->currTown->garrisonHero);
    payer->remove_artifact(eArtifactSlotNeck);
    payer->equip_artifact(eArtifactPendantOfLife, eArtifactSlotNeck);
    return Headless::onPictures(text,pictures,type,captions,layout);
}

static void medal(hero* who)
{
    town city;
    city.playerOwner = who->playerOwner;
    city.garrisonHero = who->id;
    city.boatX = city.boatY = town::TOWN_DOCK_SITE_NONE;
    city.set_legal_buildings(~__int64(0));
    city.allow_building(DWELLING_0_ID);
    townManager screen;
    townManager* previous = gpTownManager;
    gpTownManager = &screen;
    screen.SetTown(&city);
    replaceMember(&townManager::BuildObj, &TownScreen::build);
    check(who->equip_artifact(eArtifactStatesmansMedal, eArtifactSlotAny),
          "the garrison hero wears the Statesman's Medal");

    Headless::silence();
    check(!Era::activateBuilding(city,HALL_VILLAGE_ID) && Headless::said.empty() && who->IsWieldingArtifact(eArtifactStatesmansMedal),
          "A forbidden Fort blocks the Medal's Guardhouse offer");
    city.allow_building(CASTLE_FORT_ID);
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(!Era::activateBuilding(city,HALL_VILLAGE_ID) && Headless::heard("Statesman's Medal") &&
          !city.HasBuilding(DWELLING_0_ID, true) && who->IsWieldingArtifact(eArtifactStatesmansMedal),
          "The Medal offers a legal Guardhouse even when its upgrade is banned");

    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    int (*pictures)(const char*, const std::vector<type_dialog_resource>&, int, const char (*)[24],
                    Era::PictureLayout) = Era::askPictures;
    Headless::replace(pictures, changePrice);
    const bool stopped = Era::activateBuilding(city,HALL_VILLAGE_ID);
    Headless::replace(pictures, Headless::onPictures);
    check(stopped && Headless::heard("Statesman's Medal") && who->IsWieldingArtifact(eArtifactPendantOfLife) &&
          !city.HasBuilding(DWELLING_0_ID, true),
          "A replaced Medal cannot pay for the Guardhouse with the new pendant");
    who->remove_artifact(eArtifactSlotNeck);
    check(who->equip_artifact(eArtifactStatesmansMedal,eArtifactSlotNeck), "Restore the original construction price");
    city.set_legal_buildings(0);
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(!Era::activateBuilding(city,HALL_VILLAGE_ID) && Headless::heard("Statesman's Medal") &&
          Headless::lastPictures.size() == 1 && Headless::lastPictures[0].resource == RES_ARTIFACT &&
          Headless::lastPictures[0].qualifier == eArtifactStatesmansMedal &&
          !city.HasBuilding(DWELLING_0_UPG_ID, true) && who->IsWieldingArtifact(eArtifactStatesmansMedal),
          "declining the town's offer keeps the Medal and builds nothing");
    // The Medal also builds Stables. The garrison hero's visit opens a
    // second dialog whose text is past the end of the short startup table.
    TTextResource* words = ResourceManager::GetText("genrltxt.txt");
    const bool loaded = words && words->GetNumberOfStrings() > GENERAL_TEXT_STABLES_VISIT;
    check(loaded, "load the town's Stables message");
    if (loaded) {
        const TTextResource* previousText = GameText;
        GameText = words;
        const int movement = who->currMobility;
        Headless::silence();
        Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
        check(Era::activateBuilding(city,HALL_VILLAGE_ID) && city.HasBuilding(DWELLING_0_UPG_ID, true) &&
              !who->IsWieldingArtifact(eArtifactStatesmansMedal),
              "accepting the offer builds the upgraded Guardhouse and consumes the garrison hero's Medal");
        check(city.HasBuilding(DWELLING_0_ID, true) &&
              who->equip_artifact(eArtifactStatesmansMedal, eArtifactSlotAny),
              "An upgraded Guardhouse includes the base dwelling");
        check(!Era::activateBuilding(city,HALL_VILLAGE_ID) && city.HasBuilding(DWELLING_0_ID, true),
              "A second Medal cannot erase a Guardhouse prerequisite");
        who->remove_artifact(eArtifactSlotNeck);
        check(city.HasBuilding(STABLES_ID, false) && Headless::heard((*words)[GENERAL_TEXT_STABLES_VISIT]) &&
              who->currMobility == movement + stables_bonus,
              "the new Stables grant the garrison hero the movement bonus once");
        GameText = previousText;
    }
    if (words)
        ResourceManager::Dispose(words);
    gpTownManager = previous;
}

static void banners(hero* who)
{
    BYTE saved[256], pressed[256] = {0};
    if (!GetKeyboardState(saved)) {
        check(false, "read the keys before opening banner orders");
        return;
    }
    inputManager keys;
    inputManager* previous = gpInputManager;
    gpInputManager = &keys;
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreaturePikeman, 10, 0);
    Headless::silence();
    pressed[VK_CONTROL] = pressed[VK_LCONTROL] = pressed[VK_SHIFT] = pressed[VK_LSHIFT] = 0x80;
    check(SetKeyboardState(pressed) && !Era::rankControl(who, -1, false) && Headless::said.empty(),
          "Ctrl-Shift does not open banner orders");
    pressed[VK_SHIFT] = pressed[VK_LSHIFT] = 0;
    check(SetKeyboardState(pressed) && Era::rankControl(who, -1, false) && Headless::heard(who->name) &&
          Headless::firstIcon.resource == RES_ARTIFACT && Headless::firstIcon.qualifier == eArtifactWarlordsBanner,
          "Ctrl-click identifies the hero whose troops have no banners");
    if (Era::unitAvailable(eCreatureBloodDragon)) {
        check(Era::dropOnStack(who, 0, eArtifactWarlordsBanner), "give the Pikemen a banner");
        Headless::silence();
        check(Era::rankControl(who, -1, false) && Headless::heard(who->name) &&
              Era::read(Era::StackBanner, who->id * 7) == 1,
              "Cancel is initially selected and leaves the banner on health");
        Headless::answers.push_back(6);
        check(Era::rankControl(who, -1, false) && Era::read(Era::StackBanner, who->id * 7) == 6,
              "the sixth row orders the Pikemen's banner to increase experience");
        const int key = who->id * 7;
        Era::store(Era::BannerCount, key, 3);
        Era::ScreenCommand click = {0};
        click.screen = Era::HeroScreen;
        click.device = Era::InputRight;
        click.down = click.ctrl = click.leftCtrl = true;
        click.role = Era::TargetArmy;
        click.hero = who->id;
        Era::ScreenCommandResult choice = {0}, right = {0};
        check(commandBy("gem_scripts", click, choice) && choice.action == Era::RequestBanner,
              "GEM requests the banner on the same Ctrl-right-click as WoG banner orders");
        click.leftCtrl = false;
        check(commandBy("gem_scripts", click, right) && right.action == Era::RequestNone,
              "right Ctrl alone leaves the banner to WoG");
        const int before = who->get_number_in_backpack(true);
        check(Era::takeBanner(who, 0) && who->get_number_in_backpack(true) == before + 1 &&
              Era::read(Era::BannerCount, key) == 2 && Era::read(Era::StackBanner, key) == 6,
              "One Ctrl-right-click with both handlers returns one copy and keeps the mode");
        for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
            who->add_to_backpack(type_artifact(eArtifactBootsOfSpeed), -1);
        check(!Era::rankControl(who, 0, true) && Era::read(Era::BannerCount, key) == 2,
              "A full backpack blocks the WoG shortcut without consuming a banner");
        who->remove_backpack_artifact(0);
        check(Era::rankControl(who, 0, true) && Era::read(Era::BannerCount, key) == 1 &&
              Era::read(Era::StackBanner, key) == 6,
              "One free slot accepts one copy through the WoG shortcut");
    }
    check(SetKeyboardState(saved) != 0, "restore the keys after banner orders");
    gpInputManager = previous;
}

static int order(combatManager& b, int seed, int action, int hex)
{
    b.giNextAction = action;
    b.giNextActionGridIndex = hex;
    b.giNextActionExtra = action == COMBAT_ACTION_CAST_SPELL ? eSpellSpontaneousCombustion : 0;
    SRand(seed);
    Era::beforeAction(b);
    int result = action == COMBAT_ACTION_CAST_SPELL ? b.giNextActionExtra : b.giNextActionGridIndex;
    Era::afterAction(b);
    return result;
}

static void battleOrders()
{
    TestBattle match;
    combatManager& b = *match.battle;
    hero caster;
    caster.initialize(eHeroSolmyr);
    caster.playerOwner = b.iPlayer[1] = 5;
    caster.SetSS(eSecSkillSchoolOfFireMagic, eMasteryAdvanced);
    caster.AddSpell(eSpellSpontaneousCombustion);
    caster.AddSpell(eSpellBerserk);
    caster.mana = 50;
    b.Heroes[1] = &caster;
    b.IsLocalHuman[0] = true;
    b.IsLocalHuman[1] = false;
    b.bBattleOver = 0;
    b.currArmyGroup = b.currControl = COMBAT_DEFENDER;
    b.currArmyIndex = 0;
    b.numArmies[1] = 2;
    b.Armies[0][0].Init(eCreatureLightCrossbowman, 12, NULL, COMBAT_ATTACKER, 0, 88, 0);
    b.Armies[1][0].Init(eCreaturePikeman, 20, &caster, COMBAT_DEFENDER, 0, 97, 0);
    b.Armies[1][1].Init(eCreatureCavalier, 5, &caster, COMBAT_DEFENDER, 1, 114, 1);
    check(Era::cancelWalk(b.Armies[1][1], 114) && !Era::cancelWalk(b.Armies[1][1], 113) &&
          !Era::cancelWalk(b.Armies[1][0], 97),
          "only a wide stack's move onto its own front hex is cancelled");

    int seed = 1;
    while (seed <= 64 && order(b, seed, COMBAT_ACTION_CAST_SPELL, 88) != eSpellBerserk)
        ++seed;
    check(seed <= 64 && b.giNextActionGridIndex == 88 && caster.mana == 50,
          "changing an AI Fireball to Berserk leaves mana payment to the actual cast");
    caster.SetSS(eSecSkillSchoolOfFireMagic, eMasteryBasic);
    caster.mana = 50;
    check(order(b, seed, COMBAT_ACTION_CAST_SPELL, 88) == eSpellSpontaneousCombustion && caster.mana == 50,
          "Basic Fire Magic leaves Fireball and the hero's mana alone on the same roll");

    b.currArmyGroup = b.currControl = COMBAT_ATTACKER;
    Era::store(Era::FestivalSeed, 2, 0);
    check(Era::mixFestival(false), "start the April festival");
    seed = 1;
    while (seed <= 128 && order(b, seed, COMBAT_ACTION_ARMY_SHOOT_ATTACK, 97) != 114)
        ++seed;
    check(seed <= 128, "the festival redirects the Archers' shot from Pikemen to Cavaliers on the same side");
    Era::endFestival();
    check(order(b, seed, COMBAT_ACTION_ARMY_SHOOT_ATTACK, 97) == 97,
          "the same shot keeps its target outside the festival");
    Era::clearRounds();
}

static std::vector<type_point> views;
static std::vector<int> pauses;
struct MapScreen {
    void draw(bool) { views.push_back(gpAdvManager->get_map_center()); }
    void stop(bool, bool) {}
    void radar(bool, bool, bool, bool, bool) {}
    void update(int, int) {}
    void hover() {}
};
static void skipDelay(int duration) { pauses.push_back(duration); }

static void monolith(int x, TAdventureObjectType kind, int color, bool seen)
{
    NewmapCell* tile = gpGame->worldMap.cell(x, 12, 0);
    tile->type = kind;
    tile->objectIndex = color;
    tile->is_trigger = true;
    *GetMapExtraPtr(x, 12, 0) = seen ? 1 : 0;
}

static void portals()
{
    advManager screen;
    advManager* previous = gpAdvManager;
    gpAdvManager = &screen;
    screen.map = &gpGame->worldMap;
    void (advManager::*draw)(bool) = &advManager::CompleteDraw;
    void (advManager::*radar)(bool,bool,bool,bool,bool) = &advManager::UpdateRadar;
    replaceMember(&advManager::DemobilizeCurrHero, &MapScreen::stop);
    replaceMember(radar, &MapScreen::radar);
    replaceMember(draw, &MapScreen::draw);
    replaceMember(&advManager::UpdateScreen, &MapScreen::update);
    replaceMember(&advManager::ForceNewHover, &MapScreen::hover);
    Headless::replace(GameTime::Delay, skipDelay);
    const type_point source(12, 12, 0);
    monolith(12, LITH_ONEWAY_ENTRANCE, 1, true);
    monolith(13, LITH_ONEWAY_EXIT, 1, true);
    monolith(18, LITH_TWOWAY, 1, true);
    monolith(21, LITH_ONEWAY_EXIT, 2, true);
    monolith(24, LITH_ONEWAY_EXIT, 1, false);
    check(!Era::portalTour(source) && views.empty() && pauses.empty(),
          "a hidden exit, adjacent exit, different color and two-way gate give no tour");
    *GetMapExtraPtr(24, 12, 0) |= 1;
    // ShowThis draws each destination before and after the pause.
    check(Era::portalTour(source) && views.size() == 4 && views[0] == type_point(24, 12, 0) &&
          views[1] == views[0] && views[2] == source && views[3] == source,
          "revealing the matching exit shows it and returns the view to the entrance");
    check(pauses.size() == 2 && pauses[0] == 1500 && pauses[1] == 10,
          "the exit stays in view for 1500 ms and the return for 10 ms");
    gpAdvManager = previous;
}

static void run()
{
    giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &gpGame->player[0];
    hero* who = gpGame->GetHero(eHeroGelu);
    who->playerOwner = 0;
    guilds();
    medal(who);
    banners(who);
    battleOrders();
    portals();
}

} // namespace RelicChecks
