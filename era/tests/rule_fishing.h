namespace RuleTests {

// Stop at the boundary between the paid draw and its continuation. On
// the map the well normally resolves both in the same visit.
struct WellOffers {
    Era::Wallet wallet;
    Era::Rules::Call view;
    Era::Rules::Menu menu;

    WellOffers(const hero& h, const type_point& point) : menu(h.playerOwner, h.id, true)
    {
        using namespace Era::Rules;
        const Api* api = active();
        Facts facts = {0};
        if (api && snapshotHero(h, facts) && snapshotDay(h.playerOwner, wallet, facts.day)) {
            for (unsigned i = 0; i < api->triggerCount; ++i) {
                const Trigger& t = api->triggers[i];
                if (t.source == Visit && t.staged && t.object == MAGIC_WELL) {
                    view = invoice(i, h, Era::tile(point), facts);
                    menu.add(wallet, view);
                    return;
                }
            }
        }
        check(false, "find the linked well visit");
    }

    int find(const char* name) const
    {
        for (int i = 0; i < menu.size(); ++i) {
            const Era::Rules::Option& row = menu.option(i);
            if (!strcmp(Era::Rules::active()->triggers[row.index].choices[row.choice], name))
                return i;
        }
        return -1;
    }

    bool price(const char* name, unsigned count, int movement) const
    {
        using namespace Era::Rules;
        const int row = find(name);
        if (row < 0 || menu.offer(row).count() != count)
            return false;
        for (unsigned i = 0; i < count; ++i) {
            const Branch& b = menu.offer(row).branch(i);
            if (b.count != 1 || b.effects[0].op != Pool || b.effects[0].id != Movement ||
                b.effects[0].amount != -movement)
                return false;
        }
        return true;
    }

    bool guards() const
    {
        using namespace Era::Rules;
        const int row = find("beast");
        if (row < 0 || menu.offer(row).count() != 1)
            return false;
        const Branch& battle = menu.offer(row).branch(0);
        if (battle.count != 1 || battle.effects[0].op != Fight ||
            unsigned(battle.effects[0].id) >= active()->encounterCount)
            return false;
        const Encounter& force = active()->encounters[battle.effects[0].id];
        return force.creature[0] == eCreatureWaterElemental && force.count[0] == 8;
    }

    bool cast(const char* name)
    {
        const int row = find(name);
        return row >= 0 && menu.commit(row, wallet, view);
    }

    enum Catch { NonePending, Oddity = 1, Beast = 2, Chest = 4, Tunnel = 8 };
    int pending() const
    {
        if (menu.size() != 1)
            return NonePending;
        if (find("oddity") >= 0) return Oddity;
        if (find("beast") >= 0) return Beast;
        if (find("chest") >= 0) return Chest;
        if (find("tunnel") >= 0) return Tunnel;
        return NonePending;
    }
};

static void visitWell(hero& h, const type_point& point)
{
    Era::AdventureVisit meet(h, *gpGame->get_cell(point), point, true);
    check(meet.enter() && meet.use(), "a fishing offer leaves the native well visit in place");
    check(!meet.landmark(), "the well owns a second decision after refilling");
    meet.finish();
}

static void computerWell(NewmapCell& well, const type_point& point, const std::string& pending)
{
    seat(5);
    gpCurPlayer->currHero = eHeroNone;
    hero& ai = *mapHero(eHeroRion, 5, 5, eSecSkillOffense, eMasteryBasic);
    ai.mapX = point.x;
    ai.mapY = point.y;
    ai.mapZ = point.z;
    ai.currMobility = 1000;
    ai.mana = 1;
    ai.flags &= ~hero::HERO_FLAG_VISITED_MAGIC_WELL;
    ai.heroArmy.Initialize();
    ai.heroArmy.Add(eCreatureArchangel, 25, 0);
    gpCurPlayer->resources[GOLD] = 100;
    i32 price = 9999;
    check(!Era::Rules::siteValue(price, ai, well, point) && saved() == pending,
          "the staged catch leaves the native mana goal available to the AI");
    // DoAIEvent spends one movement for every adventure event.
    gpAdvManager->DoAIEvent(&well, &ai, point);
    check(ai.mana == ai.GetMaxMana() && gpCurPlayer->resources[GOLD] == 100 &&
          ai.currMobility == 999 && saved() == pending && !fields,
          "the computer refills without fishing or collecting the visitor's paid encounter");
    seat(0);
}

static void fishing()
{
    TestBattle context;
    advManager* old = installMap();
    engineTurns();
    localFight = true;
    replaceMember(&combatManager::DoVictory, &EngineTurns::results);
    gpAdvManager->OverrideBottomView(advManager::BVTYPE_HOLD, 0);
    const type_point point(10, 7, 0), other(11, 7, 0);
    NewmapCell& well = *gate(point);
    well.type = gate(other)->type = MAGIC_WELL;
    seat(0);
    gpCurPlayer->currHero = eHeroNone;
    gbThisNetGotAdventureControl = 0;
    giNumHumanPlayers = 1;
    gpGame->sMapHeader.Name = "Fishing trial";
    gpGame->sMapHeader.IsPlayable = 1;
    gpGame->sMapHeader.numTeams = 0;
    gpGame->sMapHeader.m_maxHeroLevel = 0;
    strcpy(gpGame->sSetup.cFilename, "Well.h3m");
    gpGame->numPlayers = 2;
    gpGame->numDeadPlayers = 0;
    hero& h = *mapHero(eHeroSorsha, 0, 1, eSecSkillOffense, eMasteryBasic);
    h.mapX = point.x - 1;
    h.mapY = point.y;
    h.mapZ = point.z;
    h.heroArmy.Initialize();
    h.heroArmy.Add(eCreatureArchangel, 25, 0);
    h.currMobility = 5500;
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 18;

    const std::string start = saved();
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    visitWell(h, point);
    check(Headless::heard("Spend up to 5000 movement") && Headless::answers.empty() &&
          h.currMobility == 5500 && saved() == start, "declining the cast preserves movement and deck");
    {
        WellOffers today(h, point);
        const int cast = today.find("cast");
        ++gpGame->day;
        WellOffers tomorrow(h, point);
        check(cast >= 0 && !today.menu.commit(cast, tomorrow.wallet, tomorrow.view) &&
              h.currMobility == 5500 && saved() == start, "a different day invalidates the quoted draw");
        --gpGame->day;
    }
    int seen = 0;
    for (int left = 3; left > 0; --left) {
        const int cost = left == 3 ? 5000 : 963;
        const int remaining = left == 3 ? 500 : 0;
        h.currMobility = cost + remaining;
        {
            WellOffers offers(h, point);
            check(offers.price("cast", left, cost) && offers.cast("cast") && h.currMobility == remaining,
                  "every remaining outcome charges the same movement once");
        }
        const int kind = WellOffers(h, point).pending();
        const std::string pending = saved();
        check(kind && kind != WellOffers::Tunnel && !(seen & kind), "a fresh catch from the ordinary deck");
        if (!kind || (seen & kind))
            break;
        seen |= kind;
        writeState();
        readState();
        check(WellOffers(h, point).pending() == kind && saved() == pending,
              "only the paid catch is available after loading");
        if (kind == WellOffers::Beast) {
            computerWell(well, point, pending);
            check(WellOffers(h, point).guards() && saved() == pending &&
                  h.currMobility == remaining && !fields, "revealing the guards cannot reroll or settle the catch");
        }

        const int before = gold;
        Headless::silence();
        if (kind == WellOffers::Chest)
            Headless::answers.push_back(DIALOG_RETURN_CANCEL);
        visitWell(h, point);
        check(!Headless::heard("Spend up to 5000 movement") && h.currMobility == remaining &&
              saved() != pending && !WellOffers(h, point).pending(),
              "a paid catch resumes once without a new cast, even with no movement left");
        if (kind == WellOffers::Chest)
            check(Headless::heard("sealed chest") && Headless::answers.empty() && gold == before,
                  "walking away from a trapped chest still removes it from the deck");
        if (kind == WellOffers::Beast)
            check(fields == 1 && turns > 0 && answers == 1 && gold == before + 1200 &&
                  Era::Rules::encounter() < 0, "one accepted undertow battle pays the successful visitor once");
    }
    h.currMobility = 700;
    const std::string empty = saved();
    Headless::silence();
    visitWell(h, point);
    check(seen == (WellOffers::Oddity | WellOffers::Beast | WellOffers::Chest) &&
          Headless::heard("fished out") && saved() == empty && h.currMobility == 700 && fields == 1,
          "an exhausted well charges nothing and cannot repeat the encounter");
    {
        WellOffers spare(h, other);
        check(spare.price("cast", 3, 700) && spare.price("explore", 4, 700) &&
              spare.cast("explore") && !h.currMobility,
              "a separate well has its own deck, with a fourth card on generated maps");
    }
    check(WellOffers(h, other).pending() && !WellOffers(h, point).menu.size(),
          "a pending catch is local to the other well");
    gpGame->month = 2;
    h.currMobility = 963;
    check(WellOffers(h, other).price("explore", 4, 963) && WellOffers(h, point).price("cast", 3, 963),
          "the new month replaces both pending and exhausted decks");
    visitWell(h, point);
    check(!h.currMobility && !WellOffers(h, point).pending(), "a short cast resolves even at zero movement");
    h.currMobility = 100;
    check(WellOffers(h, point).price("cast", 2, 100), "the short cast took exactly one new card");
    char autosave[MAX_PATH];
    if (Era::savePath(autosave, "BATTLE!.GM1"))
        DeleteFileA(autosave);
    DeleteFileA("rule-test.gz");
    gpAdvManager = old;
}
}
