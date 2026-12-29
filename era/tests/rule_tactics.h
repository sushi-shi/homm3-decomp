#include "era_rule_combat.h"
#include "era_rule_sites.h"

namespace RuleTests {
static int fields, turns;
static bool localFight, replay;
static int answers;
static int keptMana;

struct EngineTurns {
    void point(int, mouseManager::EPointerSet) {}
    void show(bool) {}

    // Replace the graphics / message pump only. The ordinary battlefield,
    // order selection, damage, casualties and victory settlement run here.
    void drive(baseManager* manager)
    {
        combatManager& board = *gpCombatManager;
        if (localFight) {
            check(!Era::unseenBattle() && Era::rematchOffered() && board.Heroes[0]->playerOwner == 0,
                  "local encounters still offer the owner's replay");
            if (replay)
                check(board.Heroes[0]->mana == 18, "both attempts start with the mana brought to the graves");
            gConfig.QuickCombat = 1;
        } else {
            check(manager == &board && Era::unseenBattle() && board.IsQuickCombat(),
                  "a participating AI-only fight uses the tactical engine without presentation");
        }
        ++fields;
        board.InitNonVisualVars();
        board.mainWindow = NULL;
        board.InPlacementPhase = 0;
        board.turn_number = 0;
        board.gbThisNetHasControl = 1;
        Era::endTactics(board);
        board.UpdateArmyLuckAndMorale();
        board.NextArmy(false);
        Era::firstRound(board, 0);
        const int encounter = Era::Rules::encounter();
        if (encounter >= 0) {
            const Era::Rules::Api* api = Era::Rules::active();
            if (!strcmp(api->encounters[encounter].name, "graves")) {
                army& ghosts = board.Armies[1][board.numArmies[1]-1];
                check(ghosts.armyType == eCreatureGhost && ghosts.numTroops == 4 && ghosts.Is(creatureSummoned),
                      "the graves call defenders on round one");
            } else if (!strcmp(api->encounters[encounter].name, "basilisks")) {
                check(board.Armies[0][0].spellInfluence[eSpellStoneGaze] > 0,
                      "the den opens with a petrification attempt against the visiting party");
            }
        }
        int limit = 500;
        while (!board.bBattleOver && limit-- > 0) {
            message msg;
            ++turns;
            board.Main(msg);
        }
        check(board.bBattleOver && limit > 0 && board.winner == COMBAT_WINNER_LEFT,
              "native turns and victory resolve the stronger visiting army");
    }
    // Stand in for the local results screen. The AI-only check above
    // exercises the native victory path, including real casualty handling.
    void results(int group)
    {
        ++answers;
        check(group == COMBAT_WINNER_LEFT && Era::rematchOffered(), "victory can be reviewed");
        gpCombatManager->SkeletonsCreated = 0;
        if (replay && Era::battleAttempt() == 1) {
            gpGame->player[0].resources[GOLD] = 9;
            gpGame->player[0].resources[WOOD] += 3;
            gpCombatManager->Heroes[0]->mana = 0;
            Era::answerResults(Era::FightAgain);
            check(Era::rematchAsked(), "the first attempt was rejected");
        } else if (replay) {
            check(Era::battleAttempt() == 2, "the second attempt is a rematch");
            check(gpGame->player[0].resources[GOLD] == 700, "a rematch refunds discarded gold payments");
            check(gpGame->player[0].resources[WOOD] == 11, "a rematch removes discarded material gains");
            keptMana = gpCombatManager->Heroes[0]->mana;
        }
    }

    void map() {}
};

static void noEnd(int) {}

static void engineTurns()
{
    static searchArray paths;
    gpSearchArray = &paths;
    static mouseManager mouse;
    static soundManager sound;
    gpMouseManager = &mouse;
    gpSoundManager = &sound;
    gbInPollSound = true;
    replaceMember(&executive::CallManager, &EngineTurns::drive);
    replaceMember(&mouseManager::SetPointer, &EngineTurns::point);
    replaceMember(&mouseManager::ShowPointer, &EngineTurns::show);
    replaceMember(&game::ShowComputerScreen, &EngineTurns::map);
    replaceMember(&game::TurnOnAIMusic, &EngineTurns::map);
    Headless::replace(CheckEndGame, noEnd);
    fields = turns = 0;
}
}
