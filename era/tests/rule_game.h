#include "era_rule_world.h"
#include "era_rule_events.h"

namespace RuleTests {
static std::string selection;
static int quantity;
enum Mutation { None, Spend, Lose, Occupy, Day, Abort };
static Mutation mutation;
static bool asked;

static int pick(const char*, const char* const* choices, int n)
{
    for (int i = 0; i < n; ++i)
        if (strstr(choices[i], selection.c_str()))
            return i;
    return -1;
}

static int amount(const char*, const char*, int minimum, int maximum)
{
    return quantity < minimum || quantity > maximum ? -1 : quantity;
}

static bool sign(const std::string& question)
{
    asked = true;
    Headless::said.push_back(question);
    switch (mutation) {
    case None: break;
    case Spend: ++gpGame->player[0].resources[GOLD]; break;
    case Lose: gpGame->townPool[0].playerOwner = 5; break;
    case Occupy: gpGame->townPool[0].builtThisTurn = 1; break;
    case Day: ++gpGame->day; break;
    case Abort: return false;
    }
    return true;
}

static void install()
{
    Headless::replace(Era::choose, pick);
    Headless::replace(Era::boundedInput, amount);
    Headless::replace(Era::Rules::confirm, sign);
}

static void seat(int player)
{
    giCurPlayer = giThisGamePos = giCurWatchPlayer = player;
    gpCurPlayer = &gpGame->player[player];
}

static town& city(int player, int index = 0)
{
    seat(player);
    check(town::InitializeBuildingCostsTables(), "load building prices");
    gpGame->townPool.resize(index + 1);
    town& home = gpGame->townPool[index];
    home.id = index;
    home.playerOwner = player;
    home.occupyingHero = home.garrisonHero = eHeroNone;
    home.townType = eTownCastle;
    home.builtThisTurn = 0;
    home.set_mask(bitNumber[TAVERN_ID] | bitNumber[MARKETPLACE_ID] | bitNumber[BLACKSMITH_ID] |
                  bitNumber[MAGE_GUILD_ID] | bitNumber[HALL_TOWN_ID]);
    home.set_legal_buildings(~bitNumber[HALL_CITY_ID]);
    gNeutralBuildingNames[HALL_CITY_ID] = "City Hall";
    gpCurPlayer->towns[0] = home.id;
    gpCurPlayer->numTowns = 1;
    return home;
}

static std::string saved()
{
    const Era::Rules::Api* api = Era::Rules::active();
    Era::Error error = {0};
    const int size = api ? api->save(api->session, NULL, 0, &error) : 0;
    if (size <= 0) {
        check(false, "get rule state");
        return "";
    }
    std::string bytes(size, ' ');
    check(api->save(api->session, &bytes[0], size, &error) == size, "get complete rule state");
    return bytes;
}

static void writeState()
{
    TGzFile file("rule-test.gz", "wb6");
    check(Era::saveState(&file), "serialize rule state through the game save trailer");
}

static void readState()
{
    Era::clearState();
    TGzFile file("rule-test.gz", "rb");
    check(Era::loadState(&file), "restore the game save trailer");
}

static void projects()
{
    install();
    town& home = city(0);
    int cost[NUM_RESOURCES];
    home.get_build_cost(HALL_CITY_ID, cost);
    playerData& p = gpGame->player[0];
    for (int i = 0; i < NUM_RESOURCES; ++i)
        p.resources[i] = cost[i];
    check(Era::transfers() && Era::Rules::available(Era::Rules::Project) && home.can_build(HALL_CITY_ID),
          "market actions attached to a real, legal town");
    selection = "City Hall";
    const std::string empty = saved();
    Era::Rules::marketplace(home);
    check(!asked && saved() == empty, "no financing offer at full price");
    const Mutation alter[] = { Abort, Spend, Lose, Occupy, Day };
    for (int j = 0; j < 5; ++j) {
        asked = false;
        mutation = alter[j];
        p.resources[GOLD] = cost[GOLD] - 1000;
        Era::Rules::marketplace(home);
        check(asked && saved() == empty && !home.HasBuilding(HALL_CITY_ID, true) &&
              p.resources[GOLD] == cost[GOLD] - 1000 + (mutation == Spend ? 1 : 0),
              "cancellation, changed stock, owner, quota or day leaves no price, building or debt");
        home.playerOwner = 0;
        home.builtThisTurn = 0;
        gpGame->day = 1;
    }
    asked = false;
    mutation = None;
    home.set_legal_buildings(~__int64(0));
    Era::Rules::marketplace(home);
    check(!asked && saved() == empty, "disabled project is absent from the marketplace");
    home.set_legal_buildings(~bitNumber[HALL_CITY_ID]);
    Headless::silence();
    Era::startTurn(0);
    Era::Rules::marketplace(home);
    check(asked && Headless::heard("outstanding 1250") && Headless::heard("per day 125"),
          "confirmation names the debt and its schedule");
    check(!p.resources[GOLD] && home.HasBuilding(HALL_CITY_ID, true) && home.builtThisTurn && saved() != empty,
          "confirmed finance paid the building price exactly once");
    p.resources[GOLD] = 2000;
    Era::startTurn(0);
    check(p.resources[GOLD] == 2000, "today's income was already posted before the loan");
    ++gpGame->day;
    Era::startTurn(0);
    check(p.resources[GOLD] == 1875, "a single installment on the next morning");
    writeState();
    const std::string due = saved();
    ++gpGame->day;
    Era::startTurn(0);
    check(p.resources[GOLD] == 1750 && saved() != due, "next day advances the account");
    --gpGame->day;
    p.resources[GOLD] = 1875;
    readState();
    Era::startTurn(0);
    check(p.resources[GOLD] == 1875 && saved() == due, "loading a day cannot repeat its debit");
    ++gpGame->day;
    Era::startTurn(0);
    check(p.resources[GOLD] == 1750, "resume the saved schedule");
    DeleteFileA("rule-test.gz");
}

static void lending()
{
    install();
    town& home = city(0);
    playerData& p = gpGame->player[0];
    p.resources[WOOD] = 0;
    selection = "Borrow wood";
    quantity = 6;
    Era::Rules::marketplace(home);
    check(!p.resources[WOOD] && !asked, "over-limit loan declined before signing");
    quantity = 4;
    Era::Rules::marketplace(home);
    check(asked && p.resources[WOOD] == 4 && Headless::heard("outstanding 6"), "rounded interest on four wood");
    Era::Rules::marketplace(home);
    check(p.resources[WOOD] == 4, "only one live account");
    gpGame->day = 2;
    Era::startTurn(0);
    check(p.resources[WOOD] == 2, "repay half of stock");
    seat(5);
    int wood = gpCurPlayer->resources[WOOD];
    Era::startTurn(5);
    check(gpCurPlayer->resources[WOOD] == wood && p.resources[WOOD] == 2, "private principal across player handoff");
    seat(0);
    p.resources[WOOD] = 10;
    gpGame->day = 3;
    Era::startTurn(0);
    check(p.resources[WOOD] == 6, "repayment capped at outstanding balance");
    Era::Rules::marketplace(home);
    check(p.resources[WOOD] == 10, "new order after final repayment");
}

static void computer()
{
    town& home = city(5);
    int cost[NUM_RESOURCES];
    home.get_build_cost(HALL_CITY_ID, cost);
    for (int i = 0; i < NUM_RESOURCES; ++i)
        gpCurPlayer->resources[i] = cost[i];
    check(!Era::financeProject(home, HALL_CITY_ID), "AI has no need for an advance");
    gpCurPlayer->resources[GOLD] -= 800;
    check(Era::financeProject(home, HALL_CITY_ID) && !gpCurPlayer->resources[GOLD] &&
          home.HasBuilding(HALL_CITY_ID, true), "AI and human use the same financing decision");
    gpCurPlayer->resources[GOLD] = 200;
    gpGame->day = 2;
    Era::startTurn(5);
    check(gpCurPlayer->resources[GOLD] == 100, "AI pays the same interest");
}

static void earnings()
{
    town& home = city(0);
    playerData& p = gpGame->player[0];
    hero& h = *gpGame->GetHero(THeroID(0));
    h.playerOwner = 0;
    h.SSLevel[eSecSkillEstates] = eMasteryAdvanced;
    h.SSLevel[eSecSkillLeadership] = eMasteryExpert;
    h.SSLevel[eSecSkillScouting] = eMasteryAdvanced;
    h.SSLevel[eSecSkillLearning] = eMasteryBasic;
    h.heroArmy.Initialize();
    h.heroArmy.Add(eCreaturePikeman, 100);
    home.garrisonHero = h.id;
    p.numHeroes = 0;
    gpGame->week = 2;
    int gold = p.resources[GOLD];
    const int bonus = gpGame->ComputeDailyGold(0, true) / 10;
    Era::startTurn(0);
    check(p.resources[GOLD] == gold + bonus && bonus > 0, "a garrison steward uses recurring income");
    check(h.heroArmy.get_creature_total(eCreatureRogue) == 3 &&
          h.heroArmy.get_creature_total(eCreaturePikeman) == 106, "weekly and daily grants share starting troops");
    Era::startTurn(0);
    check(p.resources[GOLD] == gold + bonus && h.heroArmy.get_creature_total(eCreatureRogue) == 3,
          "repeated morning does not mint a second grant");
    for (int i = 0; i < 7; ++i) {
        h.heroArmy.armies[i] = TCreatureType(i);
        h.heroArmy.numTroops[i] = 1;
    }
    gpGame->day = 2;
    Era::startTurn(0);
    check(!h.heroArmy.get_creature_total(eCreatureRogue) && h.heroArmy.get_creature_total() == 7 &&
          p.resources[GOLD] == gold + 2 * bonus, "full army skips free arrival but pays the steward");
    h.currMobility = 252;
    int xp = h.experience;
    p.resources[WOOD] = 32;
    p.resources[GEMS] = 11;
    gold = p.resources[GOLD];
    Era::endTurn();
    check(p.resources[WOOD] == 30 && p.resources[GEMS] == 10 && p.resources[GOLD] == gold + 300,
          "end-of-turn reserve sale");
    check(h.currMobility == 52 && h.experience == xp + 20, "leftover movement purchases experience");
    Era::endTurn();
    check(h.currMobility == 52 && h.experience == xp + 20 && p.resources[GOLD] == gold + 300, "one dusk");
}
}

#include "rule_training.h"

#include "rule_travel.h"

#include "rule_tactics.h"
#include "rule_sites.h"

#include "rule_placement.h"

#include "rule_damage.h"

#include "rule_reactions.h"

#include "rule_field.h"

#include "rule_actions.h"

#include "rule_replay.h"

#include "rule_troops.h"

#include "rule_quantities.h"

#include "rule_camp.h"

#include "rule_banks.h"

#include "rule_relics.h"
#include "rule_example.h"

#include "rule_book.h"

#include "rule_fishing.h"

#include "rule_hotseat.h"

#include "rule_roster.h"

#include "rule_shrines.h"
#include "rule_groups.h"

static bool rulePack()
{
    char path[MAX_PATH];
    const DWORD n = GetModuleFileNameA(NULL, path, sizeof(path));
    if (!n || n >= sizeof(path) - 10)
        return false;
    char* slash = strrchr(path, '\\');
    if (!slash)
        return false;
    strcpy(slash + 1, "era.pack");
    FILE* file = fopen(path, "rb");
    if (!file)
        return false;
    char line[80];
    bool rules = fgets(line, sizeof(line), file) && !strncmp(line, "ERA-LUAU-2 ", 11);
    fclose(file);
    return rules;
}
