// AI values from the ERA release. Exercise the decisions that consume them
// even when two computers would choose the same move on a full map.
#include <math.h>

namespace AIValueChecks {

class Budget : public type_AI_player {
public:
    i32 supply(int kind) const { return resource_supply[kind]; }
    i32 demand(int kind) const { return resource_demand[kind]; }
};

static void stock()
{
    playerData& p = gpGame->player[5];
    p.numTowns = 1;
    p.towns[0] = 0;
    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    city.id = 0;
    city.townType = eTownRampart;
    city.playerOwner = 5;
    city.set_mask(bitNumber[HALL_VILLAGE_ID] | bitNumber[DWELLING_0_ID]);
    city.set_legal_buildings(~__int64(0));
    memset(city.population, 0, sizeof(city.population));
    city.population[0] = 12;
    const int price = akCreatureTypeTraits[eCreatureCentaur].cost[GOLD];
    p.resources[GOLD] = 8 * price;
    p.ai.turnProductionResource[GOLD] = 2 * price;
    Budget ai;
    ai.init(5);
    ai.calculate_demand();
    check(price > 0 && ai.demand(GOLD) == 12 * price && ai.supply(GOLD) == 12 * price &&
          ai.get_resource_value(GOLD) == 1 && p.ai.resource_value[GOLD] == 1,
          "eight Centaurs in gold and two days of income cover all twelve recruits");
    check(p.ai.average_resource_value == 50,
          "two common and four rare resources at the first market rate total 250 divided by five");
    p.resources[GOLD] = 2 * price;
    ai.calculate_demand();
    check(ai.supply(GOLD) == 6 * price && p.ai.resource_value[GOLD] == 2,
          "a computer short of half its gold values each coin twice");
    p.resources[GOLD] = 20 * price;
    ai.calculate_demand();
    check(ai.supply(GOLD) == 24 * price && fabs(p.ai.resource_value[GOLD] - 0.55) < 0.000001,
          "only the surplus half of the treasury takes the ten percent market rate");

    // The last town's legal buildings must never become values for
    // unoccupied expansion slots, even with a large mask at 0x428801.
    city.set_mask(bitNumber[HALL_VILLAGE_ID] | bitNumber[DWELLING_6_ID] | bitNumber[DWELLING_6_UPG_ID]);
    city.set_legal_buildings(0);
    ai.calculate_demand();
    const i32 needed = ai.demand(GOLD);
    city.population[0] = 0;
    ai.calculate_demand();
    const i32 empty = ai.demand(GOLD);
    check(i32(city.get_buildable_mask()) > 12 * akCreatureTypeTraits[eCreatureCentaur].AI_value &&
          needed - empty == 12 * price,
          "waiting recruits count even with a large mask of available buildings");
    const int dragon = gDwellingType[eTownRampart][13];
    if (Era::unitAvailable(eCreatureDiamondDragon)) {
        const int cost = akCreatureTypeTraits[dragon].cost[GOLD];
        city.population[13] = 2;
        ai.calculate_demand();
        check(dragon == eCreatureDiamondDragon && cost > 0 && ai.demand(GOLD) == empty + cost * 2,
              "an expansion dwelling contributes the full price of its waiting dragons");
    }
    gpGame->townPool.resize(2);
    town& second = gpGame->townPool[1];
    second.id = 1;
    second.playerOwner = 5;
    second.townType = eTownRampart;
    second.set_mask(bitNumber[HALL_VILLAGE_ID] | bitNumber[DWELLING_0_ID]);
    second.set_legal_buildings(~__int64(0));
    memset(second.population, 0, sizeof(second.population));
    second.population[0] = 12;
    p.numTowns = 2;
    p.towns[1] = 1;
    ai.calculate_demand();
    const i32 forward = ai.demand(GOLD);
    p.towns[0] = 1;
    p.towns[1] = 0;
    ai.calculate_demand();
    check(ai.demand(GOLD) == forward && forward >= needed,
          "reversing the AI town order preserves the same recruitment demand");
    p.numTowns = 0;
    gpGame->townPool.clear();
}

static void retreat()
{
    TestBattle match;
    combatManager& b = *match.battle;
    b.currControl = b.currArmyGroup = COMBAT_DEFENDER;
    b.currArmyIndex = 0;
    b.highlighterOn = false;
    b.numArmies[COMBAT_ATTACKER] = 0;
    // A neutral leader uses a vacant color but the side still has no
    // player. Give the archer no target so the action needs no other draw.
    hero* lead = gpGame->GetHero(eHeroGem);
    lead->playerOwner = 1;
    gpGame->player[1].numTowns = 0;
    b.Heroes[COMBAT_DEFENDER] = lead;
    army& archer = b.Armies[COMBAT_DEFENDER][0];
    archer.Init(eCreatureLightCrossbowman, 1, lead, COMBAT_DEFENDER, 0, 97, -1);
    const int difficulty = gpGame->sSetup.difficulty;
    gpGame->sSetup.difficulty = GAME_DIFFICULTY_NORMAL;
    check(b.iPlayer[COMBAT_DEFENDER] < 0 && archer.can_shoot(NULL),
          "the archer fights for a neutral leader without a town");
    // On Normal seed 82 gives 50, then 77. Seed 15 gives 51, then 59.
    SRand(82);
    b.CheckGetAIMove();
    check(b.giNextAction == COMBAT_ACTION_ARMY_DEFENSE && Random(1,100) == 77,
          "a neutral leader still takes the Normal retreat roll that stops at fifty");
    SRand(15);
    b.CheckGetAIMove();
    check(b.giNextAction == COMBAT_ACTION_ARMY_DEFENSE && Random(1,100) == 59,
          "a roll of fifty-one reaches the tavern check but the neutral leader cannot flee");
    b.Heroes[COMBAT_DEFENDER] = NULL;
    SRand(15);
    b.CheckGetAIMove();
    check(b.giNextAction == COMBAT_ACTION_ARMY_DEFENSE && Random(1,100) == 51,
          "a leaderless stack skips the retreat draw");
    b.Heroes[COMBAT_DEFENDER] = lead;
    gpGame->sSetup.difficulty = GAME_DIFFICULTY_EASY;
    SRand(82);
    b.CheckGetAIMove();
    check(b.giNextAction == COMBAT_ACTION_ARMY_DEFENSE && Random(1,100) == 50,
          "Easy skips the retreat draw even with a leader");
    gpGame->sSetup.difficulty = difficulty;
}

static void health()
{
    hero* healer = gpGame->GetHero(eHeroRion);
    healer->playerOwner = 5;
    healer->Level = 10;
    healer->SSLevel[eSecSkillFirstAid] = eMasteryExpert;
    healer->SetPrimarySkill(ePriSkillAttack, 0);
    healer->SetPrimarySkill(ePriSkillDefense, 0);
    armyGroup angels;
    angels.Initialize();
    angels.Add(eCreatureAngel, 3, 0);
    const TCreatureTypeTraits& angel = akCreatureTypeTraits[eCreatureAngel];
    TCreatureTypeTraits deployed = angel;
    healer->applyCreatureStatBonuses(eCreatureAngel, &deployed);
    type_AI_combat_data bare(healer, &angels, 1.0, NULL, NULL, NULL);
    check(angel.hitPoints == 200 && deployed.hitPoints == 204 &&
          bare.get_total() == 3 * i32(angel.baseFightValue * sqrt(204.0 / 200.0)),
          "expert First Aid adds four HP to both the battle and the computed Angel value");
    check(healer->equip_artifact(eArtifactRingOfLife, eArtifactSlotRightRing), "give Rion the Ring of Life");
    deployed = angel;
    healer->applyCreatureStatBonuses(eCreatureAngel, &deployed);
    type_AI_combat_data ring(healer, &angels, 1.0, NULL, NULL, NULL);
    const i32 one = i32(angel.baseFightValue * sqrt(214.0 / 200.0));
    check(deployed.hitPoints == 214 && ring.get_total() == 3 * one && ring.get_total() > bare.get_total(),
          "the AI values the ring on top of First Aid using the same 214 HP as combat");
    healer->SSLevel[eSecSkillFirstAid] = eMasteryNone;
    deployed = angel;
    healer->applyCreatureStatBonuses(eCreatureAngel, &deployed);
    type_AI_combat_data alone(healer, &angels, 1.0, NULL, NULL, NULL);
    check(deployed.hitPoints == 210 && alone.get_total() == 3 * i32(angel.baseFightValue * sqrt(210.0 / 200.0)),
          "removing First Aid leaves the same percentage ring bonus for both values");
}

static void mithril()
{
    static advManager view;
    advManager* previous = gpAdvManager;
    NewfullMap& map = gpGame->worldMap;
    view.map = &map;
    gpAdvManager = &view;
    hero* who = gpGame->GetHero(eHeroRion);
    who->playerOwner = 5;
    gpGame->player[5].ai.resource_value[CRYSTAL] = 500;
    const type_point p(2, 1, 0);
    NewmapCell* cell = map.cell(p);
    cell->type = RESOURCE;
    cell->is_trigger = true;
    cell->object_type_index = 804;
    cell->objectIndex = CRYSTAL;
    cell->extraInfo = 3;
    check(AI_value_of_event(who, p) == 1500, "an ordinary pile of three crystals is worth 1500");

    // AIthinkAboutRes used to return the cell address. The five-day
    // value is 500 gold per bar, weighted by this player's gold price.
    double& goldWeight = gpGame->player[5].ai.resource_value[GOLD];
    const double oldWeight = goldWeight;
    goldWeight = 2.0;
    const i32 oldBase = Era::g_mapInMemory;
    Era::g_mapInMemory = 0x10000000;
    Era::store(Era::MithrilCache, 804, 3);
    check(AI_value_of_event(who, p) == 3000, "a converted pile is worth three bars at the hero's gold rate");
    Era::store(Era::MithrilCache, 804, 0);
    cell->objectIndex = 7;
    cell->extraInfo = 12;
    check(AI_value_of_event(who, p) == 12000, "a hand-placed pile is worth all twelve bars");
    Era::g_mapInMemory += 4096;
    check(AI_value_of_event(who, p) == 12000, "moving the map by 4096 does not change the Mithril value");
    Era::g_mapInMemory = oldBase;
    goldWeight = oldWeight;
    gpAdvManager = previous;
}

}

static void checkAIFindings()
{
    AIValueChecks::stock();
    AIValueChecks::health();
    AIValueChecks::mithril();
    AIValueChecks::retreat();
}
