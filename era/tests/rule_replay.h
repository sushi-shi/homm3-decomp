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
    gpCurPlayer->resources[WOOD] = 11;
    // Use the two native cave rooms with rule-owned encounters. The
    // campaign normally chooses the passages when generating the cave.
    const int base = Era::tile(p) * 8;
    const int den = 2, graves = 4;
    Era::store(Era::LandmarkState, base, 2);
    Era::store(Era::LandmarkState, base + 1, graves);
    Era::store(Era::LandmarkState, base + 2, den);
    const int crystal = gpCurPlayer->resources[CRYSTAL];
    selection = "Leave";
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    const std::string start = saved();
    enter(h, cave, p);
    check(!fields && saved() == start && Headless::heard("Troglodytes") &&
          !Era::read(Era::LandmarkState, base + 5), "declining the guards leaves the entrance locked");
    enter(h, cave, p);
    check(fields == 1 && answers == 1 && gold == 700 && Era::read(Era::LandmarkState, base + 5),
          "defeating the guards opens the passages without awarding a room prize");
    writeState();
    readState();
    // The entrance and each passage are independent battles. Quick combat
    // can spend mana normally during the accepted attempt.
    h.mana = 18;
    const std::string fork = saved();
    selection = "Haunted graves";
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    enter(h, cave, p);
    check(saved() == fork && fields == 1 && gold == 700 && Era::read(Era::LandmarkState, base + 1) == graves,
          "returning from the graves preview keeps the room available");
    replay = true;
    enter(h, cave, p);
    check(answers == 3 && fields == 3 && Era::Rules::encounter() < 0,
          "both tactical attempts end before settling the encounter");
    check(gold == 3700 && gpCurPlayer->resources[CRYSTAL] == crystal + 5 &&
          !Era::read(Era::LandmarkState, base + 1), "the graves pay exactly once");
    check(h.mana == keptMana, "only the accepted attempt spends mana");
    writeState();
    readState();
    const std::string claimed = saved();
    enter(h, cave, p);
    check(gold == 3700 && saved() == claimed && fields == 3 && answers == 3 &&
          Era::read(Era::LandmarkState, base + 2) == den,
          "after a reload the graves stay cleared and the other passage remains available");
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
