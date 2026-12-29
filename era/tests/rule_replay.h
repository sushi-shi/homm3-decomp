namespace RuleTests {

static void replayCave()
{
    TestBattle context;
    advManager* old = installMap();
    install();
    engineTurns();
    localFight = true;
    replaceMember(&combatManager::DoVictory, &EngineTurns::results);
    const type_point p(5, 6, 0);
    NewmapCell& cave = landmark(p, 57);
    seat(0);
    gpCurPlayer->currHero = eHeroNone;
    gpCurPlayer->isHuman = gpCurPlayer->isLocal = true;
    gbThisNetGotAdventureControl = 0;
    giNumHumanPlayers = 1;
    gpGame->sMapHeader.Name = "Cave trial";
    gpGame->sMapHeader.IsPlayable = 1;
    gpGame->sMapHeader.numTeams = 0;
    gpGame->sMapHeader.m_maxHeroLevel = 0;
    strcpy(gpGame->sSetup.cFilename, "Cave.h3m");
    gpGame->numPlayers = 2;
    gpGame->numDeadPlayers = 0;
    hero& h = *mapHero(eHeroSorsha, 0, 1, eSecSkillOffense, eMasteryBasic);
    h.mapX = 4;
    h.mapY = 6;
    h.mapZ = 0;
    h.mana = 18;
    h.currMobility = 1000;
    h.heroArmy.Initialize();
    h.heroArmy.Add(eCreatureArchangel, 25, 0);
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 700;
    selection = "Challenge";
    mutation = Abort;
    const std::string start = saved();
    enter(h, cave, p);
    check(!fields && saved() == start && Headless::heard("Guards"), "inspecting the guards does not enter the cave");
    mutation = None;
    enter(h, cave, p);
    check(fields == 1 && answers == 1 && gold == 700 && saved() != start &&
          Headless::heard("passage to the basilisk den") && Headless::heard("Descend into the graves"),
          "the first local victory reveals the fork and leaves the reward for later");
    writeState();
    readState();
    const std::string fork = saved();
    selection = "Descend";
    mutation = Abort;
    enter(h, cave, p);
    check(saved() == fork && fields == 1 && gold == 700, "returning from the graves preview keeps both choices");
    mutation = None;
    replay = true;
    enter(h, cave, p);
    check(answers == 3 && fields == 3 && gold == 1200 && h.mana == 18 && Era::Rules::encounter() < 0,
          "reviewing two tactical attempts settles the graves only once");
    writeState();
    readState();
    const std::string claimed = saved();
    selection = "basilisk";
    enter(h, cave, p);
    check(gold == 1200 && saved() == claimed && fields == 3 && answers == 3,
          "the other passage stays closed after loading a completed cave");
    char autosave[MAX_PATH];
    const char* slot = "BATTLE!.GM1";
    check(completeSaveStream(slot), "the game's real pre-combat save has a continuous checksum");
    check(gpGame->LoadGame(slot, 0, 0) && saved() == fork &&
          gpGame->player[0].resources[GOLD] == 700, "loading the full pre-combat game restores the exact fork");
    if (Era::savePath(autosave, slot))
        DeleteFileA(autosave);
    DeleteFileA("rule-test.gz");
    gpAdvManager = old;
}
}
