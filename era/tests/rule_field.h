namespace RuleTests {

static void brood()
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    Era::Rules::Battle battle;
    army& mother = b.Armies[0][0];
    mother.Init(eCreatureScorpicore, 4, NULL, COMBAT_ATTACKER, 0, 87, 0);
    b.Armies[1][0].Init(eCreaturePikeman, 40, NULL, COMBAT_DEFENDER, 0, 98, 0);
    b.InPlacementPhase = 1;
    Era::Rules::startRound(1);
    Era::Rules::field(b, false);
    check(b.numArmies[0] == 1, "no reinforcements during tactics");
    b.InPlacementPhase = 0;
    Era::Rules::field(b, true);
    check(b.numArmies[0] == 1, "no round effect during deployment");
    Era::Rules::field(b, false);
    army& child = b.Armies[0][1];
    check(b.numArmies[0] == 2 && child.armyType == eCreatureScorpicore &&
          child.numTroops == 2 && child.Is(creatureSummoned) && child.origPos == -1,
          "one permanent Scorpicore group calls a temporary pair");
    check(child.Is(creatureDoubleWide) && b.cell[child.gridIndex].get_army() == &child &&
          b.cell[child.get_second_grid_index()].get_army() == &child &&
          b.cell[mother.gridIndex].get_army() == &mother && b.cell[mother.get_second_grid_index()].get_army() == &mother,
          "wide summons occupy both free halves without displacing their source");
    Era::Rules::field(b, false);
    check(b.numArmies[0] == 2, "repeated round notification is inert");
    Era::Rules::startRound(2);
    Era::Rules::field(b, false);
    check(b.numArmies[0] == 3, "the reinforcements never call their own brood");
    for (int i = 0; i < COMBAT_GRID_CELLS; ++i)
        if (!b.cell[i].HasArmy() && i != 120)
            b.cell[i].attributes |= hexcell::IS_BLOCKED;
    Era::Rules::startRound(3);
    Era::Rules::field(b, false);
    check(b.numArmies[0] == 3 && !b.cell[120].HasArmy(), "a single free cell cannot hold a wide arrival");
    b.cell[121].attributes = 0;
    Era::Rules::field(b, false);
    check(!b.cell[120].HasArmy(), "making room later never retries a blocked summon");
    Era::Rules::startRound(4);
    Era::Rules::field(b, false);
    check(b.numArmies[0] == 3, "no fourth round brood");
    battle.settle();
}

static void artillery()
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    Era::Rules::Battle battle;
    army& a = b.Armies[0][0];
    hero* captain = b.Heroes[0] = mapHero(eHeroSorsha, 0, 1, eSecSkillBattlefieldBallistics, eMasteryBasic);
    a.Init(eCreatureBallista, 1, captain, COMBAT_ATTACKER, 0, 86, 7);
    army& d = b.Armies[1][0];
    d.Init(eCreaturePikeman, 80, NULL, COMBAT_DEFENDER, 0, 97, 0);
    heavy(a, 20);
    const int ammo = a.sMonInfo.numShots;
    b.Heroes[0] = NULL;
    Era::Rules::grantOrder(a, Era::Rules::Shot, true);
    check(d.numTroops == 80 && !d.residualDamage, "an orphaned Ballista cannot fire without its controller");
    b.Heroes[0] = captain;
    b.currControl = b.currArmyGroup = COMBAT_DEFENDER;
    b.giNextActionExtra = 17;
    b.giNextActionGridIndex2 = 55;
    Era::Rules::field(b, true);
    const int alive = d.numTroops, wounds = d.residualDamage;
    check(alive < 80 || wounds > 0, "deployment fires one real shot at the opponent");
    check(a.sMonInfo.numShots == ammo && !a.Is(creatureDone) &&
          b.currArmyGroup == COMBAT_DEFENDER && b.currControl == COMBAT_DEFENDER &&
          b.giNextAction == COMBAT_ACTION_ARMY_MELEE_ATTACK &&
          b.giNextActionExtra == 17 && b.giNextActionGridIndex == 90 && b.giNextActionGridIndex2 == 55,
          "the opening shot preserves the turn, original order and ammunition");
    Era::Rules::field(b, true);
    Era::Rules::startRound(1);
    Era::Rules::field(b, false);
    check(alive == d.numTroops && wounds == d.residualDamage, "deployment never repeats during the first round");
    battle.settle();
}

}
