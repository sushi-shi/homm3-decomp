#include "era_merit_windows.h"
#include "../bridge.h"

namespace RewardChecks {
static int notices;

static void notice(const hero* who, int kind, const Era::AchievementResult& card)
{
    check(who->id == eHeroSorsha && kind == Era::Slayer && card.rank == 1,
          "The defending human receives the Slayer notice on the enemy's turn");
    ++notices;
}

static int earned(const hero* who, Era::Merit kind)
{
    return Era::read(Era::Achievements, who->id * 16 + kind);
}
} // namespace RewardChecks

static void checkBattleRewards()
{
    using namespace RewardChecks;
    TestBattle context;
    Headless::replace(Era::showAward, notice);
    giCurPlayer = 5;
    gpCurPlayer = &gpGame->player[giCurPlayer];
    gpGame->playerDead[0] = gpGame->playerDead[5] = false;
    gpGame->player[0].isHuman = true;
    gpGame->player[5].isHuman = false;
    hero* winner = mapHero(eHeroSorsha, 0, 1, eSecSkillOffense, eMasteryBasic);
    hero* zero = mapHero(THeroID(0), 5, 1, eSecSkillOffense, eMasteryBasic);
    town city;
    city.townType = eTownCastle;
    city.set_mask(0);
    Era::store(Era::LastEscape, 0, 1);
    Era::BattleRewards attack(winner, zero, &city);
    zero->playerOwner = NO_PLAYER;
    attack.complete(0, true, true, false, false, NULL);
    check(earned(winner, Era::Invader) == 1 && earned(winner, Era::Slayer) == 1 &&
          !earned(zero, Era::Slayer) && !notices,
          "An estimated victory over hero zero takes the unwalled town regardless of a previous retreat");

    city.set_mask(bitNumber[CASTLE_FORT_ID]);
    gpCombatManager->fortificationLevel = eFortificationNone;
    Era::BattleRewards defense(NULL, winner, &city);
    defense.complete(1, true, true, false, false, NULL);
    check(earned(winner, Era::Defender) == 1,
          "The defending hero holds this town's fort in an estimated battle");
    gpCombatManager->fortificationLevel = eFortificationFort;
    Era::BattleRewards(winner, NULL, NULL).complete(0, true, true, false, false, NULL);
    Era::BattleRewards(NULL, winner, NULL).complete(1, true, true, false, false, NULL);
    check(earned(winner, Era::Invader) == 1 && earned(winner, Era::Defender) == 1,
          "Two field battles ignore the previous siege in the combat manager");

    for (int outcome = 0; outcome < 3; ++outcome) {
        zero->playerOwner = 5;
        Era::BattleRewards fight(zero, winner, NULL);
        zero->playerOwner = NO_PLAYER;
        fight.complete(1, false, true, outcome == 0, outcome == 1, NULL);
        check(earned(winner, Era::Slayer) == (outcome == 2 ? 2 : 1),
              "A defending victor gains Slayer only for a defeat without retreat or surrender");
    }
    check(notices == 1, "The defending human sees one promotion");
    Era::BattleRewards invalid(winner, NULL, &city);
    winner->playerOwner = 5;
    invalid.complete(0, true, true, false, false, NULL);
    check(earned(winner, Era::Invader) == 1, "The old owner cannot reward a reassigned hero");
}

static void checkBattleCells()
{
    Era::Listener who;
    if (!Era::firstListener(Era::onBattleAction, who)) {
        check(false, "The battle memory test needs an action listener");
        return;
    }
    Era::BattlePreparation outer(NULL, NO_PLAYER);
    int left[32], right[32];
    Era::MemoryEdit a[32] = {{0}}, b[32] = {{0}};
    a[0].write = b[31].write = true;
    a[0].value = INT_MIN;
    b[31].value = INT_MAX;
    Era::BattleMemory first(who, left, right);
    check(first.prepare(a, b) && !left[0] && !right[31],
          "A fresh battle has two empty sets of private cells");
    first.commit();
    Era::BattleMemory latest(who, left, right);
    check(!first.current() && left[0] == INT_MIN && right[31] == INT_MAX && !left[31] && !right[0],
          "An accepted write retires its snapshot and preserves both signed limits");
    {
        Era::BattlePreparation inner(NULL, NO_PLAYER);
        Era::BattleMemory nested(who, left, right);
        check(!latest.current() && !left[0] && !right[31] && nested.prepare(b, a),
              "A nested encounter cannot see or modify its parent's values");
        nested.commit();
    }
    Era::BattleMemory restored(who, left, right);
    check(latest.current() && left[0] == INT_MIN && right[31] == INT_MAX && !left[31] && !right[0],
          "Returning restores the original cells and their revision");
    check(restored.prepare(b, a), "The current snapshot accepts an edit");
    outer.retry();
    check(!restored.current(), "A retry invalidates pending writes");
    Era::BattleMemory next(who, left, right);
    check(next.current() && !left[0] && !left[31] && !right[0] && !right[31],
          "Both sides start the next attempt with empty cells");
}

// Extra subscribers are staged only for this process. Profile order is
// deliberately the reverse of the four priorities.
static void checkRewardOrder()
{
    TestBattle context;
    checkBattleCells();
    gpGame->playerDead[5] = false;
    hero* worker = mapHero(eHeroRislav, 5, 1, eSecSkillBattlefieldBallistics, eMasteryBasic);
    worker->currMobility = 1000;
    worker->heroArmy.Initialize();
    worker->heroArmy.Add(eCreaturePikeman, 3, 0);
    i32& gold = gpGame->player[5].resources[GOLD];
    gpGame->player[5].resources[WOOD] = gold = 0;
    hero* recipients[] = {worker, mapHero(THeroID(0), 0, 1, eSecSkillOffense, eMasteryBasic)};
    i32& ore = gpGame->player[0].resources[ORE];
    ore = 0;
    Headless::expectedReport = "reward_bad onBattleReward: invalid field award or continuation";
    check(Era::fieldRewards(Era::FieldSupplies, recipients, 0, true) &&
          Headless::expectedReport.empty() && ore == 5 && !gold,
          "The next listener sees the defender's new balance and its own private battle cells");
    check(worker->equip_artifact(eArtifactBallista, eArtifactSlotWarMachine1), "Deploy the Ballista");
    Era::BattleRewards first(worker, NULL, NULL);
    worker->DestroySiegeWeaponArtifact(eCreatureBallista);
    Headless::expectedReport = "reward_bad onBattleReward: invalid battle reward or insufficient funds";
    first.complete(0, true, true, false, false, NULL);
    check(Headless::expectedReport.empty() && !gpGame->player[5].resources[WOOD] &&
          gold == 7 && worker->heroArmy.numTroops[0] == 5 && worker->currMobility == 600 &&
          worker->IsWieldingArtifact(eArtifactBallista),
          "A rejected payment leaves the next grant, exact-price repair and final listener in order");
    Era::BattleRewards second(worker, NULL, NULL);
    second.complete(0, true, true, false, false, NULL);
    check(gold == 31 && worker->heroArmy.numTroops[0] == 5 && worker->currMobility == 600,
          "Only the accepted grant wrote its private memory, and the repaired weapon needs no further work");

    combatManager& board = *context.battle;
    board.ArmyGroups[0]->Add(eCreatureCavalier, 3, 2);
    board.ArmyGroups[0]->Add(eCreaturePikeman, 1, 4);
    board.ArmyGroups[1]->Add(eCreatureCrusader, 5, 5);
    board.cell[73].attributes |= hexcell::IS_BLOCKED;
    for (int test = 1; test <= 6; ++test) {
        board.ArmyGroups[0]->numTroops[4] = test;
        Headless::expectedReport = "reward_bad onBattleDeploy: invalid battle placement, count or phase";
        const Era::OpeningFormation plan(board, false);
        check(Headless::expectedReport.empty() && plan.hex[2] == 137 && plan.hex[4] == 35 &&
              plan.hex[12] == 117 && !board.cell[89].HasArmy(),
              "A bad layout changes no hex before a valid swap and responding defender");
    }

    worker->SSLevel[eSecSkillPathfinding] = 0;
    Headless::expectedReport = "reward_bad onBattleDeploy: invalid battle placement, count or phase";
    {
        Era::BattleSkills skills(worker, NULL);
        check(Headless::expectedReport.empty() && worker->SSLevel[eSecSkillBattlefieldBallistics] == eMasteryAdvanced &&
              worker->SSLevel[eSecSkillPathfinding] == eMasteryBasic,
              "An absent hero rejects the entire change before two ordered deployment listeners adjust skills");
    }
    check(worker->SSLevel[eSecSkillBattlefieldBallistics] == eMasteryBasic && !worker->SSLevel[eSecSkillPathfinding],
          "Temporary deployment ranks expire at the end of the attempt");

    gpGame->player[5].isHuman = true;
    worker->experience = 10;
    for (int method = 0; method < 2; ++method) {
        Era::BattleOutcome result(0, worker, NULL, false, method != 0);
        Headless::expectedReport = "reward_bad onBattleResult: invalid battle result or unavailable replay";
        const int xp = result.experience(17);
        check(Headless::expectedReport.empty() && xp == (method ? 21 : 35) && worker->experience == 10,
              "The proposed award stays within range and later listeners see it before the hero receives it");
    }
    {
        Era::Rematch outer(worker, &worker->heroArmy, -1, NULL, NULL, board.ArmyGroups[1]);
        Era::BattleOutcome(0, worker, NULL).screen();
        check(Era::rematchOffered() && !Era::rematchAsked(), "The first result offers a retry");
        Era::answerResults(Era::FightAgain);
        {
            Era::Rematch nested(worker, &worker->heroArmy, -1, NULL, NULL, board.ArmyGroups[1]);
            Era::BattleOutcome(0, worker, NULL).screen();
            Era::answerResults(Era::FightAgain);
            check(!Era::rematchOffered() && !Era::rematchAsked() && !nested.again(),
                  "A nested fight cannot see or consume the outer answer");
        }
        check(Era::rematchAsked() && outer.again() && Era::rematchRuns(),
              "The accepted retry restores the original fight exactly once");
        Era::BattleOutcome(0, worker, NULL).screen();
        Era::answerResults(Era::FightAgain);
        check(!Era::rematchOffered() && !Era::rematchAsked() && !outer.again(),
              "The later listener hides the second offer and a stale button answer has no effect");
    }
    check(!Era::rematchOffered() && !Era::rematchAsked() && !Era::rematchRuns(),
          "Replay status ends with the fight");

    board.currControl = board.currArmyGroup = COMBAT_ATTACKER;
    board.currArmyIndex = 0;
    board.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    board.giNextActionGridIndex = 97;
    board.giNextActionExtra = -1;
    army& actor = board.Armies[0][0];
    actor.Init(eCreaturePikeman, 12, NULL, COMBAT_ATTACKER, 0, 87, 0);
    board.Armies[1][0].Init(eCreatureOgre, 15, NULL, COMBAT_DEFENDER, 0, 97, 0);
    board.IsSurrounded = false;
    actor.sMonInfo.attackSkill = 6;
    actor.sMonInfo.defenseSkill = 20;
    Headless::expectedReport = "reward_bad onBattleDeploy: invalid battle placement, count or phase";
    Era::fieldDeployment(board);
    check(Headless::expectedReport.empty() && !board.cell[18].HasArmy() && board.numArmies[0] == 1 &&
          actor.sMonInfo.attackSkill == 10,
          "A rejected pair of carts changes neither stats nor occupancy before two valid field listeners");
    Era::clearRounds();
    Headless::expectedReport = "reward_bad onBattleAction: invalid battle action or unavailable stack";
    Era::battleAction(board, Era::EnvironmentRound, NULL);
    check(Headless::expectedReport.empty() && !board.cell[18].HasArmy() &&
          board.numArmies[0] == 2 && board.numArmies[1] == 2 &&
          board.cell[19].get_army() == &board.Armies[1][1] &&
          board.cell[20].get_army() == &board.Armies[0][1],
          "A missing target rejects the whole proposal and later listeners see each accepted reinforcement");
    Headless::expectedReport = "reward_bad onBattleAction: invalid battle action or unavailable stack";
    board.turn_number = 3;
    check(Era::countRound(board), "An encounter records the initial round");
    Era::actionScripts(board);
    check(Headless::expectedReport.empty() && actor.sMonInfo.attackSkill == 14 &&
          actor.sMonInfo.defenseSkill == 21 && board.giNextAction == COMBAT_ACTION_ARMY_DEFENSE,
          "The before phase updates the actor before a later listener chooses the final order");
    Era::BattleContext turn = {0};
    Era::snapshotBattle(turn, board);
    check(turn.round == 0 && turn.action == 1, "The attack belongs to the first round and first order");
    {
        Era::BattleStorage inner;
        Era::snapshotBattle(turn, board);
        check(turn.round == -1 && !turn.action && Era::countRound(board),
              "A nested fight starts before its own first turn even with the same game round number");
        ++board.turn_number;
        check(Era::countRound(board) && Era::roundNow() == 1, "Only the inner battle advances");
        --board.turn_number;
        Era::clearRounds();
    }
    Era::snapshotBattle(turn, board);
    check(turn.round == 0 && turn.action == 1 && !Era::countRound(board),
          "Returning restores the previous round and its unfinished order");
    Era::actionEnds(board);
    check(actor.sMonInfo.attackSkill == 17, "The concluding listener sees only its own accepted memory");
    actor.Init(eCreaturePikeman, 12, NULL, COMBAT_ATTACKER, 0, 87, 0);
    actor.sMonInfo.attackSkill = 30;
    board.currControl = board.currArmyGroup = COMBAT_DEFENDER;
    board.giNextAction = COMBAT_ACTION_NONE;
    Era::afterAction(board);
    check(actor.sMonInfo.attackSkill == 30, "The next turn cannot apply a delayed effect to a replacement");
    Headless::expectedReport = "reward_bad onBattleResult: invalid battle result or unavailable replay";
    check(Era::BattleOutcome(0, worker, NULL).experience(17) == 42 && Headless::expectedReport.empty(),
          "The same listener sees its action cells in the accepted result");
    context.retry();
    Era::snapshotBattle(turn, board);
    check(turn.round == -1 && !turn.action && Era::countRound(board),
          "The retry starts its own turn sequence even when the last game turn repeats");
    {
        TestBattle trial;
        combatManager& board = *trial.battle;
        board.Heroes[0] = worker;
        board.Armies[1][0].Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 97, 0);
        const i32 before = gold;
        Era::store(Era::KarmicBattles, worker->id, 7);
        Era::MonsterEncounter encounter(*worker, eCreaturePikeman, 10);
        {
            Era::BattlePreparation preparation(worker, NO_PLAYER, &encounter);
            Headless::expectedReport = "reward_bad onBattlePrepare: invalid battle preparation or phase";
            preparation.encounter(worker, NULL, true, false);
            check(Headless::expectedReport.empty() && Era::read(Era::KarmicBattles, worker->id) == 9,
                  "A rejected seed changes no counter before the encounter listeners continue");
            Headless::expectedReport = "reward_bad onBattleDeploy: invalid battle placement, count or phase";
            Era::reinforce(board);
            check(Headless::expectedReport.empty() && board.numArmies[1] == 2 &&
                  board.cell[92].get_army() == &board.Armies[1][1] && board.Armies[1][1].numTroops == 9,
                  "A rejected overlapping wave leaves both the board and listener cells untouched");
        }
        check(encounter.settle(true, true) && encounter.settle(true, true) && gold == before + 16,
              "The map reward reads each listener's final deployment once after DoCombat returns");
    }

}
