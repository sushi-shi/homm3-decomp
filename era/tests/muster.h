// Run the checked-in author example as an ordinary external module.
static void checkMuster()
{
    using namespace TurnOrderChecks;
    setup();
    hero& visitor = subject(0);
    hero& garrison = subject(2);
    armyGroup& troops = visitor.heroArmy;
    troops.Initialize();
    troops.Add(eCreatureWight, 12, 0);
    troops.Add(eCreaturePikeman, 6, 4);
    i32& gold = gpGame->player[0].resources[GOLD];
    gold = 74;

    gpGame->week = 1;
    Era::TurnOrder(Era::TurnPhaseReady, 0, true).finish();
    gpGame->week = 2;
    Era::TurnOrder(Era::TurnPhaseReady, 0, true).finish();
    check(gold == 74 && troops.numTroops[4] == 6 &&
          cell("weekly_muster", Era::MemoryActor::forHero(0, 0), 0, 0),
          "Insufficient gold leaves troops, payment and weekly receipt untouched");
    gold = 150;
    gpGame->day = 2;
    Era::TurnOrder(Era::TurnPhaseReady, 0, true).finish();
    gpGame->day = 1;
    Era::TurnOrder(Era::TurnPhaseBegin, 0, true).finish();
    check(gold == 150 && troops.numTroops[4] == 6, "Muster only runs on Monday after settlement");
    Era::TurnOrder(Era::TurnPhaseReady, 0, false).finish();
    check(!gold && troops.numTroops[0] == 12 && troops.numTroops[4] == 7 &&
          subject(1).heroArmy.numTroops[0] == 8 && garrison.heroArmy.numTroops[0] == 13 &&
          cell("weekly_muster", Era::MemoryActor::forHero(0, 0), 0, 2) &&
          cell("weekly_muster", Era::MemoryActor::forHero(2, 0), 0, 2),
          "A hero and a garrison each buy the first living unit with room");
    FixMemory::Trailer file;
    std::string choice;
    if (!Era::saveChoice(&file) || !Era::saveState(&file) || !Era::loadChoice(&file, choice) ||
        choice.empty() || !Era::beginScenario(true, choice) || !Era::loadState(&file)) {
        check(false, "Reload the pack and its receipts");
        return;
    }
    gold = 150;
    Era::TurnOrder(Era::TurnPhaseReady, 0, false).finish();
    check(gold == 150 && troops.numTroops[4] == 7 && garrison.heroArmy.numTroops[0] == 13,
          "The same week cannot pay twice after loading a save");
    seat(5);
    gpGame->playerDead[5] = 0;
    subject(1).heroArmy.Initialize();
    visitor.playerOwner = 5;
    gpCurPlayer->resources[GOLD] = 75;
    Era::TurnOrder(Era::TurnPhaseReady, 5, false).finish();
    check(troops.numTroops[4] == 7 && gpCurPlayer->resources[GOLD] == 75,
          "The receipt moves with the hero and an empty army spends nothing");
    gpGame->week = 3;
    troops.numTroops[4] = INT_MAX;
    Era::TurnOrder(Era::TurnPhaseReady, 5, true).finish();
    check(troops.numTroops[4] == INT_MAX && gpCurPlayer->resources[GOLD] == 75 &&
          cell("weekly_muster", Era::MemoryActor::forHero(0, 5), 0, 2),
          "A full living stack cannot overflow or charge for a missing recruit");
    troops.numTroops[4] = 7;
    Era::TurnOrder(Era::TurnPhaseReady, 5, true).finish();
    check(troops.numTroops[4] == 8 && !gpCurPlayer->resources[GOLD],
          "A later week uses the new owner's treasury");
    Era::changeModuleSetting("weekly_muster", 0);
    gpGame->week = 4;
    Era::TurnOrder(Era::TurnPhaseReady, 5, true).finish();
    check(troops.numTroops[4] == 9 && !gpCurPlayer->resources[GOLD],
          "An explicit zero setting makes the muster free");
}
