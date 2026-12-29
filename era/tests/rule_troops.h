namespace RuleTests {

static bool reorderParty(const std::string&)
{
    asked = true;
    armyGroup& party = gpGame->GetCurrHero()->heroArmy;
    --party.numTroops[0];
    ++party.numTroops[3];
    return true;
}

static void tower()
{
    install();
    advManager* old = installMap();
    type_point p(10, 7, 0), next(11, 7, 0);
    NewmapCell& first = landmark(p, 65);
    NewmapCell& second = landmark(next, 65);
    hero& h = traveler(0, p);
    h.initialize(h.id);
    traveler(0, p);
    armyGroup& party = h.heroArmy;
    const TCreatureType type = eCreaturePikeman;
    const int attack = akCreatureTypeTraits[type].attackSkill;
    const int cost = max(2, akCreatureTypeTraits[type].growthRate * 3 / 2);
    check(cost > 2, "growth sets the price for a common creature");
    party.Initialize();
    party.Add(type, cost, 0);
    i32* stock = gpCurPlayer->resources;
    for (int i = 0; i < NUM_RESOURCES; ++i)
        stock[i] = 100;
    selection = "Sacrifice";
    const std::string before = saved();
    enter(h, first, p);
    check(!asked && saved() == before && stock[GEMS] == 100 && party.get_creature_total() == cost,
          "a tower cannot take a hero's last troop");
    party.numTroops[0] = 200;
    party.armies[3] = type;
    party.numTroops[3] = 2;
    mutation = Abort;
    enter(h, first, p);
    check(asked && Headless::heard("Attack for every owner") && Headless::heard("-15") &&
          stock[GEMS] == 100 && saved() == before && party.get_creature_total() == 202 &&
          akCreatureTypeTraits[type].attackSkill == attack, "cancel after preview preserves all costs and both quotas");
    mutation = None;
    asked = false;
    Headless::replace(Era::Rules::confirm, reorderParty);
    enter(h, first, p);
    check(asked && saved() == before && party.numTroops[3] == 3 && stock[GEMS] == 100 &&
          akCreatureTypeTraits[type].attackSkill == attack, "an altered split invalidates the signed invoice");
    install();
    enter(h, first, p);
    const std::string one = saved();
    check(stock[GEMS] == 93 && stock[SULFUR] == 85 && stock[WOOD] == 100 && one != before &&
          party.numTroops[0] == 202 - cost && !party.numTroops[3] &&
          akCreatureTypeTraits[type].attackSkill == attack + 5, "a single sacrifice consumes the tail stack then the balance");
    writeState();
    readState();
    check(saved() == one && akCreatureTypeTraits[type].attackSkill == attack + 5, "one global bonus survives loading exactly once");
    enter(h, second, next);
    check(saved() == one && party.get_creature_total() == 202 - cost, "another tower still respects the species' weekly limit");
    gpGame->week = 2;
    enter(h, first, p);
    check(saved() == one && stock[GEMS] == 93, "the monthly limit belongs to the building");
    stock[ORE] = 19;
    enter(h, second, next);
    check(saved() == one && stock[GEMS] == 93, "the rising price must be affordable in every currency");
    stock[ORE] = 100;
    enter(h, second, next);
    check(stock[GEMS] == 76 && stock[SULFUR] == 60 && stock[ORE] == 80 && stock[WOOD] == 80 &&
          party.get_creature_total() == 202 - 2*cost && akCreatureTypeTraits[type].attackSkill == attack + 10,
          "next week another tower can teach the same species at the higher price");
    readState();
    check(akCreatureTypeTraits[type].attackSkill == attack + 5 && saved() == one, "loading a prior state replaces the entire bonus");
    gpGame->month = 2;
    gpGame->week = 1;
    enter(h, first, p);
    check(akCreatureTypeTraits[type].attackSkill == attack + 10, "a new month opens the original tower");
    DeleteFileA("rule-test.gz");
    gpAdvManager = old;
}

static void towerAi()
{
    advManager* old = installMap();
    type_point p(12, 12, 0);
    NewmapCell& site = landmark(p, 65);
    hero& h = traveler(5, p);
    h.initialize(h.id);
    traveler(5, p);
    gpCurPlayer->currHero = eHeroNone;
    const TCreatureType type = eCreaturePikeman;
    const int attack = akCreatureTypeTraits[type].attackSkill;
    const int cost = max(2, akCreatureTypeTraits[type].growthRate * 3 / 2);
    h.heroArmy.Initialize();
    h.heroArmy.Add(type, cost + 1, 0);
    gpCurPlayer->resources[GEMS] = 7;
    gpCurPlayer->resources[SULFUR] = 15;
    i32 value = -1;
    check(Era::Rules::siteValue(value, h, site, p) && !value, "an AI with only a few survivors declines");
    h.heroArmy.numTroops[0] = 10000;
    const std::string start = saved();
    check(Era::Rules::siteValue(value, h, site, p) && value && saved() == start, "forecast the impact on the remaining army");
    gpAdvManager->DoAIEvent(&site, &h, p);
    check(akCreatureTypeTraits[type].attackSkill == attack + 5 && !gpCurPlayer->resources[GEMS] &&
          !gpCurPlayer->resources[SULFUR] && h.heroArmy.numTroops[0] == 10000 - cost,
          "the computer pays in full for the same improvement");
    gpAdvManager = old;
}

static void workers()
{
    install();
    hero& h = traveler(0, type_point(10, 10, 0));
    h.heroArmy.Initialize();
    h.heroArmy.Add(eCreaturePeasant, 11, 0);
    selection = "Peasant";
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 123;
    const std::string start = saved();
    check(Era::Rules::training(h) && !asked && saved() == start, "cannot retire a hero's entire army");
    h.heroArmy.Add(eCreaturePikeman, 2, 1);
    mutation = Abort;
    check(Era::Rules::training(h) && asked && Headless::heard("Daily wages") && Headless::heard("55") &&
          saved() == start && h.heroArmy.numTroops[0] == 11, "a cancelled retirement collects no wages");
    mutation = None;
    check(Era::Rules::training(h) && saved() != start && !h.heroArmy.numTroops[0] &&
          h.heroArmy.numTroops[1] == 2 && gold == 123, "workers leave the party and start earning tomorrow");
    writeState();
    readState();
    gpGame->day = 2;
    Era::startTurn(0);
    Era::startTurn(0);
    check(gold == 178, "a saved workforce pays once a day");
    DeleteFileA("rule-test.gz");
}
}
