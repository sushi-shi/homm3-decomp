#include "era_rule_travel.h"
extern int gbInPollSound;
namespace RuleTests {

static advManager* installMap()
{
    static advManager view;
    advManager* prior = gpAdvManager;
    view.map = &gpGame->worldMap;
    view.bCurHeroMobile = true;
    bShowIt = 0;
    gpAdvManager = &view;
    gConfig.BlackoutComputer = true;
    return prior;
}

static hero& traveler(int player, const type_point& point)
{
    seat(player);
    gpCurPlayer->currHero = THeroID(player);
    gpCurPlayer->numHeroes = 1;
    gpCurPlayer->heroes[0] = gpCurPlayer->currHero;
    hero& h = *gpGame->GetHero(gpCurPlayer->currHero);
    h.playerOwner = player;
    h.mapX = point.x;
    h.mapY = point.y;
    h.mapZ = point.z;
    h.currMobility = 1200;
    return h;
}

static NewmapCell* gate(const type_point& p)
{
    NewmapCell* cell = gpGame->get_cell(p);
    cell->type = UNDERGROUND_GATE;
    cell->is_trigger = 1;
    cell->objectIndex = 0;
    return cell;
}

static NewmapCell* destination;
static int disruption;
static bool changeExit(const std::string& question)
{
    Headless::said.push_back(question);
    switch (disruption) {
    case 1: destination->is_trigger = 0; break;
    case 2: destination->object_type_index = int(destination->object_type_index) + 1; break;
    case 3: ++gpCurPlayer->resources[GOLD]; break;
    case 4: ++gpGame->GetCurrHero()->mapX; break;
    case 5: return false;
    }
    return true;
}

static void gates()
{
    loadEmptySurface(true);
    advManager* old = installMap();
    type_point top(10, 8, 0), bottom(14, 11, 1);
    NewmapCell* source = gate(top);
    destination = gate(bottom);
    gpGame->RandomizeEvents();
    check(gpGame->get_underground_gate_exit(source) == bottom &&
          gpGame->get_underground_gate_exit(destination) == top, "native gate scan pairs real levels");
    hero& player = traveler(0, top);
    gpCurPlayer->resources[GOLD] = 99;
    check(!Era::Rules::canCross(player, *source, top), "path search excludes an unaffordable gate");
    gpCurPlayer->resources[GOLD] = 100;
    const std::string start = saved();
    check(Era::Rules::canCross(player, *source, top) && gpCurPlayer->resources[GOLD] == 100 && saved() == start,
          "path search quotes a passable gate without spending");
    Headless::replace(Era::Rules::confirm, changeExit);
    const int instance = destination->object_type_index;
    for (disruption = 1; disruption <= 5; ++disruption) {
        check(!Era::Rules::crossing(player, *source, top, bottom, true) &&
              gpCurPlayer->resources[GOLD] == 100 + (disruption == 3 ? 1 : 0) &&
              player.mapZ == 0 && saved() == start, "invalidated endpoints, cost, origin or cancellation block the toll");
        destination->is_trigger = 1;
        destination->object_type_index = instance;
        gpCurPlayer->resources[GOLD] = 100;
        player.mapX = top.x;
    }
    check(Headless::heard("-100"), "crossing confirmation shows the actual charge");
    static soundManager silent;
    soundManager* oldSound = gpSoundManager;
    gpSoundManager = &silent;
    int polling = gbInPollSound;
    gbInPollSound = 1;
    gpAdvManager->bHeroMoving = true;
    gpAdvManager->lastTerrain = source->GroundSet;
    hero& ai = traveler(5, top);
    gpGame->week = 2;
    gpCurPlayer->resources[GOLD] = 199;
    gpAdvManager->DoAIEvent(source, &ai, top);
    check(ai.get_location() == top && gpCurPlayer->resources[GOLD] == 199,
          "an underfunded AI cannot use the gate");
    gpCurPlayer->resources[GOLD] = 235;
    const int history = gpGame->recordedEventCount();
    gpAdvManager->DoAIEvent(source, &ai, top);
    check(ai.get_location() == bottom && gpCurPlayer->resources[GOLD] == 35 &&
          gpGame->recordedEventCount() > history, "the native teleport and its replay record use exactly one week-two toll");
    check(gpGame->player[0].resources[GOLD] == 100, "travel has no access to the other seat's wallet");
    gbInPollSound = polling;
    gpSoundManager = oldSound;
    gpAdvManager = old;
}

static void monoliths()
{
    advManager* old = installMap();
    type_point here(7, 7, 0), there(14, 11, 0), elsewhere(19, 13, 0);
    NewmapCell* source = gate(here);
    destination = gate(there);
    NewmapCell* other = gate(elsewhere);
    source->type = destination->type = other->type = LITH_TWOWAY;
    const int extraColor = MONOLITH_POOL_COUNT;
    source->objectIndex = destination->objectIndex = extraColor;
    other->objectIndex = 2;
    gpGame->RandomizeEvents();
    check(gpGame->get_liths(extraColor).size() == 2 && gpGame->get_liths(2).size() == 1,
          "native map scan groups the monoliths by colour");
    Headless::replace(Era::Rules::confirm, changeExit);
    hero& h = traveler(0, here);
    gpGame->week = 3;
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 299;
    check(!Era::Rules::canCross(h, *source, here), "the pathfinder uses the week-three fare");
    gold = 300;
    const std::string start = saved();
    check(Era::Rules::canCross(h, *source, here) && gold == 300 &&
          !Era::Rules::crossing(h, *source, here, elsewhere, true) && saved() == start,
          "a quote never opens a monolith of another colour");
    disruption = 1;
    check(!Era::Rules::crossing(h, *source, here, there, true) && gold == 300 &&
          Headless::heard("-300") && saved() == start, "a lost exit invalidates an accepted toll");
    destination->is_trigger = 1;
    const unsigned link = destination->extraInfo;
    destination->extraInfo = source->extraInfo;
    disruption = 0;
    check(!Era::Rules::crossing(h, *source, here, there, true) && gold == 300,
          "both ends must still be in the native link table");
    destination->extraInfo = link;
    static soundManager silent;
    soundManager* oldSound = gpSoundManager;
    gpSoundManager = &silent;
    int polling = gbInPollSound;
    gbInPollSound = 1;
    gpAdvManager->bHeroMoving = true;
    gpAdvManager->lastTerrain = source->GroundSet;
    hero& ai = traveler(5, here);
    gpCurPlayer->resources[GOLD] = 299;
    gpAdvManager->DoAIEvent(source, &ai, here);
    check(ai.get_location() == here && gpCurPlayer->resources[GOLD] == 299,
          "an underfunded AI cannot use a monolith");
    gpCurPlayer->resources[GOLD] = 347;
    const int history = gpGame->recordedEventCount();
    gpAdvManager->DoAIEvent(source, &ai, here);
    check(ai.get_location() == there && gpCurPlayer->resources[GOLD] == 47 && gold == 300 &&
          gpGame->recordedEventCount() > history, "one week-three toll for the actual monolith teleport");
    gbInPollSound = polling;
    gpSoundManager = oldSound;
    gpAdvManager = old;
}

static void stone()
{
    advManager* old = installMap();
    const type_point origin(10, 7, 0);
    NewmapCell* site = gpGame->get_cell(origin);
    site->type = TRAINING_GROUNDS;
    site->is_trigger = 1;
    site->objectIndex = 0;
    gpGame->RandomizeEvents();
    hero& h = traveler(5, origin);
    h.SSLevel[eSecSkillLearning] = 0;
    h.Level = 1;
    check(Era::adventureExperience(h, *site, origin, true) == 1000, "a novice gets the ordinary lesson");
    h.Level = 5;
    check(Era::adventureExperience(h, *site, origin, true) == 1400, "level five adds four hundred before Learning");
    h.Level = 10;
    h.experience = hero::GetExperience(10);
    int prior = h.experience;
    check(Era::adventureExperience(h, *site, origin, false) == 1900 &&
          Era::adventureExperience(h, *site, origin, true) == 1900 && h.experience == prior,
          "one Learning Stone value for human, AI and preview");
    gpAdvManager->DoAIEvent(site, &h, origin);
    check(h.experience == prior + 1900 && !Era::adventureExperience(h, *site, origin, false),
          "native visit credits the forecast and records the per-hero claim");
    gpAdvManager->DoAIEvent(site, &h, origin);
    check(h.experience == prior + 1900, "claimed lesson is not repeated");
    gpAdvManager = old;
}
}
