#include "era_rounds.h"
#include "../bridge.h"

static void checkBattlePrepare()
{
    TestBattle context;
    gpGame->is_tutorial = false;
    gpGame->sSetup.difficulty = 1;
    giCurPlayer = 0;
    gpCurPlayer = &gpGame->player[0];
    hero* lead = mapHero(eHeroSorsha, 5, 1, eSecSkillOffense, eMasteryBasic);
    hero* rival = mapHero(eHeroCuthbert, 0, 1, eSecSkillOffense, eMasteryBasic);
    lead->SetPrimarySkill(ePriSkillKnowledge, 10);
    lead->mana = 45;
    lead->heroArmy.Initialize();
    lead->heroArmy.Add(eCreaturePikeman, 10, 0);
    rival->heroArmy.Initialize();
    rival->heroArmy.Add(eCreaturePikeman, 10, 0);
    check(lead->GetMaxMana() == 100 &&
          lead->add_to_backpack(type_artifact(eSpellMagicBolt), -1) &&
          lead->add_to_backpack(type_artifact(eSpellMagicBolt), -1) &&
          lead->add_to_backpack(type_artifact(eSpellMagicBolt), -1),
          "An attacking computer brings three first-level scrolls");
    gConfig.QuickCombat = 0;
    gConfig.AutoSpells = 1;
    Era::settings().quickCombatType = Era::QuickCombatWithoutSpells;
    Headless::silence();
    {
        Era::BattlePreparation first(lead, 0);
        check(gConfig.QuickCombat && !gConfig.AutoSpells && Headless::said.empty(),
              "The system preference is applied before supplies");
        first.supplies(lead, rival, &lead->heroArmy, &rival->heroArmy);
        check(lead->mana == 75 && lead->get_number_in_backpack(true) == 1 &&
              lead->get_backpack(0).type == eArtifactNone && lead->get_backpack(1).type == eArtifactNone &&
              lead->get_backpack(2).type == eArtifactSpellScroll,
              "The first pass skips, the next two spend distinct scrolls");
        Headless::answers.push_back(DIALOG_RETURN_DECLINE);
        first.route(lead, rival, &lead->heroArmy, &rival->heroArmy);
        check(!gConfig.QuickCombat && !first.fullBattle() && first.shortcut() == COMBAT_WINNER_NONE &&
              Headless::said.size() == 1 && Headless::heard("Resolve this battle with Quick Combat?"),
              "The player can decline the later WoG quick battle prompt");
        first.byHand();
        check(!gConfig.QuickCombat && gConfig.AutoSpells && lead->mana == 75 && lead->get_number_in_backpack(true) == 1,
              "A manual retry spends no more scrolls and restores spell control");
    }
    check(!gConfig.QuickCombat && gConfig.AutoSpells, "The original settings survive the encounter");
    Headless::silence();
    {
        rival->playerOwner = 5;
        combatManager& board = *context.battle;
        gbSurrenderWin = true;
        board.SkeletonsCreated = 21;
        Era::BattlePreparation autoBattle(lead, 5);
        check(!gbSurrenderWin && !board.SkeletonsCreated && board.winner == COMBAT_WINNER_NONE,
              "An estimate starts without a previous surrender or raised army");
        autoBattle.supplies(lead, rival, &lead->heroArmy, &rival->heroArmy);
        autoBattle.route(lead, rival, &lead->heroArmy, &rival->heroArmy);
        check(autoBattle.fullBattle() && lead->mana == 75 && lead->get_number_in_backpack(true) == 1 &&
              Headless::said.empty(), "Two computers fight unseen and leave their scrolls alone");
        board.winner = COMBAT_WINNER_LEFT;
        board.SkeletonsCreated = 11;
        board.skeleton_type = eCreatureSkeleton;
        gbRetreatWin = true;
        gbInCombat = 1;
        {
            Era::BattlePreparation nested(NULL, NO_PLAYER);
            check(!Era::unseenBattle() && !gbRetreatWin && !gbInCombat && !board.SkeletonsCreated,
                  "A nested encounter starts with its own controls and outcome");
            board.winner = COMBAT_WINNER_RIGHT;
            board.SkeletonsCreated = 33;
            board.skeleton_type = eCreaturePikeman;
            gbSurrenderWin = true;
        }
        check(Era::unseenBattle() && gbRetreatWin && !gbSurrenderWin && gbInCombat &&
              board.winner == COMBAT_WINNER_LEFT && board.SkeletonsCreated == 11 &&
              board.skeleton_type == eCreatureSkeleton,
              "The parent keeps its own winner, escape and necromancy after a nested fight");
        autoBattle.retry();
        check(!gbRetreatWin && !gbSurrenderWin && gbInCombat && !board.SkeletonsCreated &&
              board.winner == COMBAT_WINNER_NONE, "Retry discards the outcome while combat continues");
    }
    check(!Era::unseenBattle(), "Leaving combat drops the AI presentation choice");
    {
        gpGame->is_tutorial = true;
        rival->heroArmy.Initialize();
        gbRetreatWin = true;
        Era::BattlePreparation tutorial(lead, 5);
        tutorial.route(lead, rival, &lead->heroArmy, &rival->heroArmy);
        check(!gbRetreatWin && !gbSurrenderWin && !gbInCombat &&
              !tutorial.fullBattle() && tutorial.shortcut() == COMBAT_WINNER_LEFT,
              "A tutorial bypasses forced AI combat and an unarmed opponent yields immediately");
    }

    {
        gpGame->is_tutorial = false;
        rival->playerOwner = 0;
        gpGame->playerDead[0] = false;
        rival->SetPrimarySkill(ePriSkillAttack, 1);
        rival->SetPrimarySkill(ePriSkillPower, 6);
        rival->mana = 45;
        const int base = rival->id * 800;
        Era::store(Era::PersonalState, base + 30*8, 3);
        Era::store(Era::PersonalState, base + 48*8, 2);
        Era::store(Era::PersonalState, base + 2*8, 1);
        Headless::silence();
        Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
        Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
        Headless::answers.push_back(DIALOG_RETURN_DECLINE);
        Era::BattlePreparation flasks(rival, NO_PLAYER);
        flasks.effects(rival, NULL);
        check(Headless::said.size() == 3 && Headless::said[0].find("Hydromel") != std::string::npos &&
              Headless::said[1].find("Berserker") != std::string::npos &&
              Headless::said[2].find("Venus") != std::string::npos &&
              rival->GetStoredPrimarySkill(ePriSkillAttack) == 13 && !rival->mana,
              "The hero drinks two potions in order and declines Venus");
        {
            Era::BattlePreparation nested(NULL, NO_PLAYER);
            nested.effects(NULL, NULL);
            nested.restore();
        }
        flasks.retry();
        rival->AdjustPrimarySkill(ePriSkillAttack, 1);
        rival->mana = 3;
        flasks.restore();
        check(rival->GetStoredPrimarySkill(ePriSkillAttack) == 2 && rival->mana == 48 &&
              Era::read(Era::PersonalState, base + 30*8) == 2 &&
              Era::read(Era::PersonalState, base + 48*8) == 1 &&
              Era::read(Era::PersonalState, base + 2*8) == 1,
              "Nested battles and retries preserve spent charges and leave earned stats and mana intact");
        int seed = 0;
        for (;; ++seed) {
            SRand(seed);
            if (SRandom(0, 100) > 50)
                break;
        }
        SRandom(0, 100);
        const int nextDraw = SRandom(0, 32767);
        SRand(seed);
        Era::BattleOutcome(0, rival, NULL).aftermath(flasks);
        check(rival->GetStoredPrimarySkill(ePriSkillPower) == 5 && Headless::heard("bad reaction") &&
              SRandom(0, 32767) == nextDraw,
              "The accepted mix costs one Power and still draws for the empty side");
        Headless::silence();
    }

    army& stack = context.battle->Armies[1][0];
    stack.Init(eCreatureOgre, 4, NULL, COMBAT_DEFENDER, 0, 97, 6);
    Era::BattleStack before, dead, next;
    check(Era::snapshotStack(before, &stack) && before.life == 1 && before.origin == 1 &&
          before.side == 1 && before.slot == 0 && before.original == 6 && before.initial == 4,
          "The defending stack has distinct map and battle slots");
    stack.sMonInfo.attributes |= creatureSummoned;
    stack.numTroops = 0;
    check(Era::snapshotStack(dead, &stack) && dead.life == 2 && dead.origin == 2 &&
          dead.generation == before.generation && Era::resolveStack(dead) == &stack,
          "A fallen summon keeps its origin and identity");
    stack.Init(eCreatureOgre, 4, NULL, COMBAT_DEFENDER, 0, 97, 6);
    check(Era::snapshotStack(next, &stack) && next.generation != before.generation &&
          !Era::resolveStack(before) && Era::resolveStack(next) == &stack,
          "An identical replacement cannot receive an earlier stack's effect");
}
