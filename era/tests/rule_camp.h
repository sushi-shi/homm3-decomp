namespace RuleTests {

static NewmapCell& wander(const type_point& point, int n)
{
    NewmapCell& cell = *gpGame->get_cell(point);
    cell.type = MONSTER;
    cell.is_trigger = 1;
    cell.objectIndex = eCreatureGoldGolem;
    cell.extraInfo = 0;
    cell.monster_info.qty = n;
    cell.monster_info.disposition = 10;
    cell.monster_info.never_flee = 1;
    return cell;
}

static void resolveCamp(hero& visitor, const type_point& point, Era::MonsterOutcome outcome, bool adjacent)
{
    NewmapCell& cell = *gpGame->get_cell(point);
    Era::AdventureVisit meet(visitor, cell, point, true, adjacent);
    check(meet.enter() && meet.use(), "native encounter decides what happens to the army");
    Era::resolveMonsters(outcome, point);
    Era::resolveMonsters(Era::MonsterDefeated, point);
    Era::Rules::forgetSite(point);
    cell.type = NOTHING;
    cell.is_trigger = 0;
    cell.extraInfo = 0;
    meet.finish();
    meet.finish();
}

static void camp()
{
    install();
    advManager* old = installMap();
    type_point p(7, 6, 0), step(7, 5, 0);
    hero& h = traveler(0, step);
    h.initialize(h.id);
    traveler(0, step);
    selection = "Search";
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 100;
    const int value = akCreatureTypeTraits[eCreatureGoldGolem].cost[GOLD] * 4 / 10;
    const std::string start = saved();
    NewmapCell& band = wander(p, 4);
    i32 score;
    char title[128];
    check(!Era::Rules::siteName(title, band) && !Era::Rules::siteValue(score, h, band, p),
          "no camp appears on the map in place of a wandering army");
    resolveCamp(h, p, Era::MonsterRecruited, true);
    check(!asked && saved() == start && gold == 100, "even an immediately dismissed recruit yields no loot");
    wander(p, 4).monster_info.custom = 1;
    resolveCamp(h, p, Era::MonsterDefeated, false);
    check(!asked && saved() == start, "a custom map reward takes precedence");
    wander(p, 4);
    h.currMobility = 99;
    resolveCamp(h, p, Era::MonsterDefeated, false);
    check(!asked && saved() == start && h.currMobility == 99 && gold == 100, "an unaffordable search expires");
    h.currMobility = 300;
    mutation = Abort;
    wander(p, 4);
    resolveCamp(h, p, Era::MonsterDefeated, false);
    check(asked && Headless::heard("-100 movement") && h.currMobility == 300 && saved() == start && gold == 100,
          "show the movement cost and discard a declined search before departure");
    mutation = None;
    wander(p, 4);
    resolveCamp(h, p, Era::MonsterFled, true);
    check(h.currMobility == 200 && gold == 100 + value/2 && saved() == start, "a peaceful encounter leaves half the reward once");
    wander(p, 4);
    resolveCamp(h, p, Era::MonsterDefeated, false);
    check(h.currMobility == 100 && gold == 100 + value/2 + value && saved() == start, "a fresh battle on the same square pays full value once");
    gpAdvManager = old;
}

struct ClearBand {
    void paint(int, int) {}
    void draw(bool) {}
};

static void campAi()
{
    TestBattle context;
    engineTurns();
    // Exercise the real map erasure. Only skip the screen refresh.
    void (advManager::*draw)(bool) = &advManager::CompleteDraw;
    replaceMember(draw, &ClearBand::draw);
    replaceMember(&advManager::UpdateScreen, &ClearBand::paint);
    advManager* old = installMap();
    type_point point(5, 6, 0);
    ExtraInfoUnion neutral;
    neutral.extraInfo = 0;
    neutral.monster_info.qty = 4;
    neutral.monster_info.disposition = 10;
    neutral.monster_info.never_flee = 1;
    gpGame->InsertObject(point.x, point.y, 0, MONSTER, eCreatureGoldGolem, neutral.extraInfo);
    NewmapCell& cell = *gpGame->get_cell(point);
    if (cell.type != MONSTER || cell.object_type_index < 0 || !cell.is_trigger) {
        check(false, "load an actual wandering group");
        gpAdvManager = old;
        return;
    }
    seat(5);
    gpCurPlayer->currHero = eHeroNone;
    hero& h = *mapHero(eHeroSorsha, 5, 5, eSecSkillOffense, eMasteryBasic);
    h.mapX = 5;
    h.mapY = 5;
    h.mapZ = 0;
    h.currMobility = 1000;
    h.heroArmy.Initialize();
    h.heroArmy.Add(eCreatureArchangel, 25);
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 400;
    const int value = akCreatureTypeTraits[eCreatureGoldGolem].cost[GOLD] * 4 / 10;
    gpAdvManager->DoAIEvent(&cell, &h, point);
    check(cell.type != MONSTER && !cell.is_trigger && h.playerOwner == 5, "the native battle removes the defeated group");
    check(gold == 400 + value, "the winner collects the full value of the original army");
    check(h.currMobility == 899, "the AI pays one point to enter and a hundred to search");
    gpAdvManager = old;
}

}
