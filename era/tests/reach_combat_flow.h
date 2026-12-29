// The combat rules below need particular combinations of players and options.
#include "combatwindow.h"

namespace CombatReach {

// The estimated fight first raises troops in the game and then Human AI
// raises more from the army saved before the fight. GEM would bypass this
// estimate and play out the fight instead.
static void necromancy()
{
    TestBattle context;
    giCurPlayer = 5;
    gpCurPlayer = &gpGame->player[5];
    gpCurPlayer->currHero = eHeroNone;
    gpAdvManager->bCurHeroMobile = true;
    hero* lead = mapHero(eHeroSorsha, 5, 1, eSecSkillNecromancy, eMasteryAdvanced);
    Era::BattlePreparation mode(lead, NO_PLAYER);
    mode.route(lead, NULL, NULL, NULL);
    check(!mode.fullBattle() && lead->GetNecromancyFactor(true) == 0.2f,
          "The computer can estimate the fight with Advanced Necromancy");
    // Four Pikemen give the game's minimum of one. Sixty give thirteen
    // at 22 percent, then the script adds twelve less one at 20 percent.
    for (int fight = 0; fight < 2; ++fight) {
        lead->heroArmy.Initialize();
        lead->heroArmy.Add(eCreatureArchangel, 10, 0);
        armyGroup guards;
        guards.Initialize();
        guards.Add(eCreaturePikeman, fight ? 60 : 4, 0);
        const int result = gpAdvManager->DoCombat(type_point(2, 2, 0), lead, &lead->heroArmy,
                                                 -1, NULL, NULL, &guards, 123, false, false);
        check(result == COMBAT_WINNER_LEFT && !guards.HasCreatures() &&
              lead->heroArmy.get_creature_total(eCreatureSkeleton) == (fight ? 24 : 1),
              fight ? "Human AI adds eleven Skeletons to the thirteen raised by the game"
                    : "Human AI adds nothing below the threshold for one Skeleton");
    }
}

// Preserve the combat log line, sound and the target mask without drawing a window.
static std::string curse, sample;
static bool both;

struct AuraView {
    void message(const char* line, bool keep, bool)
    {
        if (keep)
            curse = line;
    }
    void animation(bool (&affected)[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES],
                   int effect, bool)
    {
        both = effect == 40 && affected[0][0] && affected[1][0];
    }
};

static void sound(const char* name, int, int)
{
    sample = name ? name : "";
}

static void mortalAura()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    hero* lead = gpGame->GetHero(eHeroGem);
    // ES 788 uses the battle seed plus prior births. Seed 18 gives this
    // druid the minimum damage aura and seed 3 gives her the speed aura.
    SRand(18);
    check(Era::revive(lead), "The defeated druid returns with a new specialty");
    lead->playerOwner = 0;
    battle.Heroes[0] = lead;
    army& friends = battle.Armies[0][0];
    army& foes = battle.Armies[1][0];
    friends.Init(eCreaturePikeman, 12, lead, COMBAT_ATTACKER, 0, 87, 0);
    foes.Init(eCreatureLightCrossbowman, 8, NULL, COMBAT_DEFENDER, 0, 97, 0);
    check(friends.sMonInfo.damageLowBound < friends.sMonInfo.damageHighBound &&
          foes.sMonInfo.damageLowBound < foes.sMonInfo.damageHighBound,
          "Both stacks begin with a damage range");

    replaceMember(&TCombatWindow::combat_message, &AuraView::message);
    replaceMember(&combatManager::ShowMassSpell, &AuraView::animation);
    Headless::replace(launch_sample, sound);
    AuraView view;
    gConfig.QuickCombat = 0;
    battle.mainWindow = reinterpret_cast<TCombatWindow*>(&view);
    Era::battleAuras(battle);
    battle.mainWindow = NULL;
    check(friends.sMonInfo.damageHighBound == friends.sMonInfo.damageLowBound &&
          foes.sMonInfo.damageHighBound == foes.sMonInfo.damageLowBound,
          "The reborn hero forces friend and foe to deal minimum damage");
    check(curse.find(lead->name) != std::string::npos && curse.find("minimum damage") != std::string::npos &&
          sample == "CURSE.82M" && both, "The battle names the hero and shows the curse over both stacks");

    // A quick battle still applies the speed aura at the first round.
    gConfig.QuickCombat = 1;
    sample = "";
    lead->playerOwner = NO_PLAYER;
    SRand(2);
    check(Era::revive(lead), "The second defeat gives the druid another specialty");
    lead->playerOwner = 0;
    const int speed = friends.sMonInfo.speed;
    foes.sMonInfo.speed = 1;
    Era::firstRound(battle, 0);
    check(speed >= 2 && friends.sMonInfo.speed == speed / 2 && foes.sMonInfo.speed == 1 && sample.empty(),
          "Quick combat halves speed silently and leaves a speed of one alone");
    Era::clearRounds();
}

// The map keeps the artifact on the square even when a fight leaves only one survivor.
static void encounter()
{
    const type_point place(4, 6, 0);
    NewmapCell stack = *gpGame->get_cell(place);
    stack.type = MONSTER;
    stack.objectIndex = eCreaturePikeman;
    stack.extraInfo = 0;
    stack.monster_info.qty = 100;
    stack.monster_info.disposition = 10;
    const int key = Era::tile(place);
    Headless::silence();
    Era::announceMonster(&stack, place);
    check(Headless::said.empty(), "Ordinary guards have no artifact to announce");
    SRand(4); // 11 out of 100, inside the one-in-four chance for a drop.
    Era::SiteScan(Era::SiteStageConvert).visit(stack, place);
    const int id = Era::read(Era::MonsterLoot, key) - 1;
    check(unsigned(id) < kNumArtifacts, "A hundred hostile Pikemen receive an artifact");
    if (unsigned(id) >= kNumArtifacts)
        return;
    for (int visit = 0; visit < 2; ++visit) {
        if (visit)
            stack.monster_info.qty = 1;
        Headless::silence();
        Era::announceMonster(&stack, place);
        check(Headless::said.size() == 1 && Headless::heard(visit ? "it's jealously" : "they're jealously") &&
              Headless::heard(GetArmyName(eCreaturePikeman, stack.monster_info.qty)) &&
              Headless::heard(akArtifactTraits[id].m_name) &&
              Headless::firstIcon.resource == RES_MONSTER && Headless::firstIcon.qualifier == eCreaturePikeman &&
              Era::read(Era::MonsterLoot, key) == id + 1,
              visit ? "The surviving Pikeman guards the same artifact" : "The Pikemen reveal the artifact without surrendering it");
    }
}

// WoG 38, setting 2. At the second point of karma roll nine selects
// two matching stacks of four, one in each eight-hex interval.
static void karma(bool blocked)
{
    TestBattle context;
    combatManager& battle = *context.battle;
    hero* lead = gpGame->GetHero(eHeroGem);
    lead->playerOwner = 0;
    battle.Heroes[0] = lead;
    battle.Armies[0][0].Init(eCreaturePikeman, 12, lead, COMBAT_ATTACKER, 0, 87, 0);
    battle.Armies[1][0].Init(eCreatureLightCrossbowman, 8, NULL, COMBAT_DEFENDER, 0, 97, 0);
    if (blocked)
        for (int i = 0; i < 8; ++i) {
            battle.cell[73+i].attributes |= hexcell::IS_OBSTACLIZED;
            if (i < 7)
                battle.cell[107+i].attributes |= hexcell::IS_OBSTACLIZED;
        }
    Era::store(Era::KarmicBattles, lead->id, 1);
    Era::MonsterEncounter encounter(*lead, eCreatureLightCrossbowman, 8);
    {
        Era::BattlePreparation preparation(lead, NO_PLAYER, &encounter);
        SRand(2);
        preparation.encounter(lead, NULL, true, false);
        Era::BattleEncounter before = {0}, after = {0};
        check(Era::BattlePreparation::wandering(before) && before.counter == 2 && before.roll >= 8,
              "Encounter captures the wandering defender and a single roll");
        {
            Era::BattlePreparation trial(lead, NO_PLAYER);
            Era::reinforce(battle);
            check(!Era::BattlePreparation::wandering(after) && battle.numArmies[1] == 1,
                  "A trial inside the encounter cannot borrow the wandering guard's reinforcements");
        }
        preparation.retry();
        preparation.encounter(lead, NULL, true, false);
        check(Era::BattlePreparation::wandering(after) && after.counter == before.counter &&
              after.seed == before.seed && after.roll == before.roll,
              "A rematch reuses the encounter roll without incrementing the counter");
        Era::endTactics(battle);
        const army& first = battle.Armies[1][1];
        const army& second = battle.Armies[1][2];
        check(Era::read(Era::KarmicBattles, lead->id) == 2 &&
              (first.armyType == eCreaturePeasant || first.armyType == eCreaturePixie) &&
              first.numTroops == 4 && !first.Is(creatureSummoned),
              "Tougher Karmic Battles brings twice the hero's karma in permanent defenders");
        if (blocked)
            check(battle.numArmies[1] == 2 && first.gridIndex == 114 && battle.cell[114].get_army() == &first,
                  "Obstacles bar the first band and force the second to its last free hex");
        else
            check(battle.numArmies[1] == 3 && first.gridIndex >= 73 && first.gridIndex <= 80 &&
                  second.armyType == first.armyType && second.numTroops == first.numTroops &&
                  second.gridIndex >= 107 && second.gridIndex <= 114,
                  "Both bands of karma enter their own rows after tactics");
    }
    check(encounter.settle(true, true), "The original encounter accepts its final result");
}

static void monsters()
{
    encounter();
    karma(false);
    karma(true);

    // Check both the traits used in combat and the cost of recruiting
    // Champions. Reload a profile without option 41 for the ordinary values.
    const TCreatureTypeTraits champion = akCreatureTypeTraits[eCreatureChampion];
    const TCreatureTypeTraits archer = akCreatureTypeTraits[eCreatureLightCrossbowman];
    const TCreatureTypeTraits ballista = akCreatureTypeTraits[eCreatureBallista];
    check(Era::beginScenario(true, "es_monster_artifacts\nwog_karmic_battles 2\n"),
          "Reload the encounter profile without Battle Extender");
    const TCreatureTypeTraits& regular = akCreatureTypeTraits[eCreatureChampion];
    const TCreatureTypeTraits& machine = akCreatureTypeTraits[eCreatureBallista];
    check(champion.cost[ORE] == 2 && !regular.cost[ORE] && champion.cost[GOLD] == regular.cost[GOLD] &&
          champion.hitPoints == regular.hitPoints * (16 - regular.level) / 10 &&
          champion.defenseSkill == regular.defenseSkill * 13 / 10 + 1 && champion.speed == regular.speed * 7 / 10 + 1,
          "Battle Extender strengthens and slows Champions and adds two ore to their price");
    check(archer.numShots > 0 && archer.numShots == akCreatureTypeTraits[eCreatureLightCrossbowman].numShots * 3 / 4 &&
          ballista.hitPoints == machine.hitPoints && ballista.defenseSkill == machine.defenseSkill &&
          ballista.speed == machine.speed && ballista.numShots == machine.numShots,
          "Battle Extender cuts the Archer's shots and leaves the Ballista alone");
}

} // namespace CombatReach
