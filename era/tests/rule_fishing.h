namespace RuleTests {

enum Catch { Empty, Shoal = 1, Treasure = 2, Beast = 4 };
static int catchSeen, menuCount;
static int pickCatch(const char* title, const char* const* options, int n)
{
    ++menuCount;
    for (int i = 0; i < n; ++i) {
        if (strstr(options[i], "Sell the catch")) catchSeen = Shoal;
        if (strstr(options[i], "Take the coins")) catchSeen = Treasure;
        if (strstr(options[i], "Cut the line")) catchSeen = Beast;
    }
    return pick(title, options, n);
}

static void fish(hero& h, NewmapCell& well, const type_point& point, const char* choice)
{
    catchSeen = Empty;
    menuCount = 0;
    selection = choice;
    Era::AdventureVisit meet(h, well, point, true);
    check(meet.enter() && meet.use(), "a fishing offer leaves the native well visit in place");
    check(!meet.landmark(), "the well owns a second decision after refilling");
    meet.finish();
}

static void fishing()
{
    TestBattle context;
    engineTurns();
    advManager* old = installMap();
    gpAdvManager->OverrideBottomView(advManager::BVTYPE_HOLD, 0);
    Headless::replace(Era::choose, pickCatch);
    Headless::replace(Era::Rules::confirm, sign);
    const type_point p(10, 7, 0), other(11, 7, 0);
    NewmapCell& well = *gate(p);
    NewmapCell& spare = *gate(other);
    well.type = spare.type = MAGIC_WELL;
    hero& h = traveler(0, p);
    h.initialize(h.id);
    traveler(0, p);
    h.heroArmy.Initialize();
    h.heroArmy.Add(eCreatureArchangel, 25, 0);
    h.currMobility = 5500;
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 18;
    gpGame->reservedArtifactInfo[eArtifactNecklaceOfOceanGuidance] = false;
    const int count = h.get_number_in_backpack(true);
    const std::string start = saved();
    i32 price = 9999;
    check(!Era::Rules::siteValue(price, h, well, p) && saved() == start,
          "an optional, expensive draw leaves the ordinary mana goal available to the AI");
    mutation = Abort;
    fish(h, well, p, "Cast");
    check(asked && Headless::heard("-5000 movement") && !Headless::heard("33.33%") &&
          h.currMobility == 5500 && saved() == start && menuCount == 1,
          "show the shared cost once, a decline leaves every catch in the well");
    mutation = Day;
    fish(h, well, p, "Cast");
    check(h.currMobility == 5500 && saved() == start, "the next day invalidates a signed cast");
    mutation = None;
    int seen = Empty;
    for (int i = 0; i < 3; ++i) {
        h.currMobility = i ? 963 : 5500;
        fish(h, well, p, "Cast");
        const int kind = catchSeen;
        check(menuCount == 2 && kind && !(seen & kind) && h.currMobility == (i ? 0 : 500),
              "pay once, then immediately offer a different kind of catch without a second cast");
        if (!kind || seen & kind)
            break;
        seen |= kind;
        const std::string pending = saved();
        writeState();
        readState();
        fish(h, well, p, "Cast");
        check(catchSeen == kind && menuCount == 1 && saved() == pending,
              "an unclaimed catch survives a save and cannot be rerolled");
        if (kind == Shoal) {
            fish(h, well, p, "Invite");
            check(h.heroArmy.get_creature_total(eCreatureWaterElemental) == 3 && gold == 18,
                  "water spirits can join a party with a free slot");
        } else if (kind == Treasure) {
            gpGame->reservedArtifactInfo[eArtifactNecklaceOfOceanGuidance] = true;
            fish(h, well, p, "Keep");
            check(catchSeen == Treasure && saved() == pending && h.get_number_in_backpack(true) == count,
                  "the necklace cannot bypass the map's artifact bans");
            gpGame->reservedArtifactInfo[eArtifactNecklaceOfOceanGuidance] = false;
            fish(h, well, p, "Keep");
            check(h.get_number_in_backpack(true) == count + 1 &&
                  h.get_backpack(count).type == eArtifactNecklaceOfOceanGuidance && gold == 18,
                  "a visitor may keep the necklace in lieu of coins");
        } else {
            seat(5);
            gpCurPlayer->currHero = eHeroNone;
            hero& ai = *mapHero(eHeroSorsha, 5, 5, eSecSkillOffense, eMasteryBasic);
            ai.mapX = p.x;
            ai.mapY = p.y;
            ai.mapZ = p.z;
            ai.currMobility = 1000;
            ai.SetPrimarySkill(ePriSkillKnowledge, 3);
            ai.mana = 1;
            ai.flags &= ~hero::HERO_FLAG_VISITED_MAGIC_WELL;
            ai.heroArmy.Initialize();
            ai.heroArmy.Add(eCreatureArchangel, 25, 0);
            gpCurPlayer->resources[GOLD] = 100;
            check(Era::Rules::siteValue(price, ai, well, p) && price > 0 && saved() == pending,
                  "an AI visitor can evaluate the revealed guards without spending");
            gpAdvManager->DoAIEvent(&well, &ai, p);
            check(ai.mana == ai.GetMaxMana() && gpCurPlayer->resources[GOLD] == 1300 && gold == 18 &&
                  Era::Rules::encounter() < 0 && ai.playerOwner == 5,
                  "the ordinary refill and a single battle reward belong to the successful visitor");
            const std::string settled = saved();
            gpAdvManager->DoAIEvent(&well, &ai, p);
            check(gpCurPlayer->resources[GOLD] == 1300 && saved() == settled, "no repeat victory prize");
            seat(0);
        }
        check(saved() != pending && h.currMobility == (i ? 0 : 500), "claiming a catch spends no movement");
    }
    h.currMobility = 700;
    const std::string empty = saved();
    fish(h, well, p, "Cast");
    check(seen == 7 && menuCount == 0 && saved() == empty && h.currMobility == 700,
          "the fourth cast is unavailable");
    fish(h, spare, other, "Cast");
    check(menuCount == 2 && catchSeen && h.currMobility == 0, "nearby wells have independent decks");
    const int waiting = catchSeen;
    gpGame->month = 2;
    h.currMobility = 1200;
    fish(h, spare, other, "Cast");
    check(menuCount == 1 && catchSeen == waiting && h.currMobility == 1200,
          "a month boundary cannot silently discard a pending catch");
    fish(h, well, p, "Cast");
    check(menuCount == 2 && catchSeen && h.currMobility == 0, "a new month refills an exhausted well");
    gpAdvManager = old;
}
}
