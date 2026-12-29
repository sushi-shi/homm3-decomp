#include "era_rule_sites.h"

namespace RuleTests {

static NewmapCell& landmark(const type_point& p, int kind)
{
    NewmapCell& cell = *gpGame->get_cell(p);
    cell.type = PYRAMID;
    cell.objectIndex = kind;
    cell.is_trigger = 1;
    return cell;
}

static void enter(hero& h, NewmapCell& cell, const type_point& point)
{
    Era::AdventureVisit visit(h, cell, point, true);
    check(visit.enter() && !visit.use(), "the linked site takes the visit");
    visit.finish();
}

static void workshop()
{
    install();
    advManager* old = installMap();
    type_point p(10, 7, 0), other(11, 7, 0);
    NewmapCell& site = landmark(p, 52);
    NewmapCell& second = landmark(other, 52);
    hero& h = traveler(0, p);
    h.initialize(h.id);
    traveler(0, p);
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 15000;
    gpGame->reservedArtifactInfo[eArtifactBootsOfSpeed] = false;
    gpGame->reservedArtifactInfo[eArtifactRingOfVitality] = false;
    selection = "Boots";
    const std::string start = saved();
    const int count = h.get_number_in_backpack(true);
    mutation = Abort;
    enter(h, site, p);
    check(asked && Headless::heard("-3000") && saved() == start && gold == 15000 &&
          h.get_number_in_backpack(true) == count, "declining a craft keeps the gold, space and daily rate");
    mutation = Spend;
    enter(h, site, p);
    check(gold == 15001 && saved() == start, "a different balance invalidates the signed offer");
    gold = 15000;
    mutation = None;
    gpGame->reservedArtifactInfo[eArtifactBootsOfSpeed] = true;
    enter(h, site, p);
    check(gold == 15000 && saved() == start, "a banned artifact cannot be made");
    gpGame->reservedArtifactInfo[eArtifactBootsOfSpeed] = false;
    enter(h, site, p);
    check(gold == 12000 && h.get_number_in_backpack(true) == count + 1 &&
          h.get_backpack(count).type == eArtifactBootsOfSpeed, "pay the posted bill and collect the actual artifact");
    writeState();
    readState();
    selection = "Ring";
    enter(h, site, p);
    check(gold == 6000 && Headless::heard("-6000") && h.get_backpack(count + 1).type == eArtifactRingOfVitality,
          "second job includes the surcharge across a save");
    enter(h, site, p);
    check(gold == 6000 && h.get_number_in_backpack(true) == count + 2, "third job refused");
    enter(h, second, other);
    check(gold == 3000, "another workshop has its own day");
    ++gpGame->day;
    enter(h, site, p);
    check(gold == 0 && h.get_number_in_backpack(true) == count + 4, "next day starts again at the regular rate");
    for (int j = h.get_number_in_backpack(true); j < HERO_BACKPACK_CAPACITY; ++j)
        h.add_to_backpack(type_artifact(eArtifactRingOfVitality));
    gold = 12000;
    const std::string full = saved();
    enter(h, site, p);
    check(gold == 12000 && saved() == full, "a full backpack spends neither the bill nor the last job");
    gpAdvManager = old;
}

static void caves()
{
    TestBattle context;
    engineTurns();
    advManager* old = installMap();
    const type_point point(5, 6, 0), spare(6, 6, 0);
    NewmapCell& cave = landmark(point, 57);
    NewmapCell& next = landmark(spare, 57);
    seat(5);
    gpCurPlayer->currHero = eHeroNone;
    hero& h = *mapHero(eHeroSorsha, 5, 5, eSecSkillOffense, eMasteryBasic);
    h.mapX = 5;
    h.mapY = 6;
    h.mapZ = 0;
    h.currMobility = 1000;
    h.heroArmy.Initialize();
    h.heroArmy.Add(eCreaturePikeman, 1, 0);
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 700;
    char title[128];
    check(Era::Rules::siteName(title, cave) && !strcmp(title, "Adventure Cave"), "site name for the map");
    i32 value = -1;
    const std::string start = saved();
    check(Era::Rules::siteValue(value, h, cave, point) && !value, "an impossible encounter is not an AI goal");
    gpAdvManager->DoAIEvent(&cave, &h, point);
    check(saved() == start && h.playerOwner == 5 && gold == 700, "a weak AI declines the cave");
    h.heroArmy.Initialize();
    h.heroArmy.Add(eCreatureArchangel, 25, 0);
    i32 price = 1;
    check((value = AI_value_of_event(&h, point, price)) > 0 && saved() == start,
          "a strong AI can plan to enter without advancing the cave");
    gpAdvManager->DoAIEvent(&cave, &h, point);
    const std::string fork = saved();
    check(fork != start && gold == 700 && Era::Rules::encounter() < 0 && h.playerOwner == 5,
          "the first real AI combat unlocks the fork but pays no treasure");
    writeState();
    readState();
    check(saved() == fork && !fields, "the cave resumes at the fork after an ordinary estimated battle");
    gpAdvManager->DoAIEvent(&cave, &h, point);
    check(gold == 1200 && h.playerOwner == 5 && fields == 1 && turns > 0, "win the chosen tactical battle and collect the treasure");
    const std::string claimed = saved();
    gpAdvManager->DoAIEvent(&cave, &h, point);
    check(gold == 1200 && saved() == claimed && Era::Rules::siteValue(value, h, cave, point) && !value,
          "both branches close after a single claim");
    check(Era::Rules::siteValue(value, h, next, spare) && value, "an unrelated cave is still guarded");
    Era::Rules::forgetSite(point);
    check(Era::Rules::siteValue(value, h, cave, point) && value, "a replacement has a new site lifetime");
    gpAdvManager = old;
}
}
