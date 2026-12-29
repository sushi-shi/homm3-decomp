namespace RuleTests {

static void linkNeighbors(combatManager& b, int hex)
{
    b.gAdjacentIndex[hex][COMBAT_DIRECTION_EAST] = short(hex + 1);
    b.gAdjacentIndex[hex + 1][COMBAT_DIRECTION_WEST] = short(hex);
}

static void attack(army& a, army& d, bool ranged = false)
{
    combatManager& b = *gpCombatManager;
    b.currArmyGroup = b.currControl = ECombatSide(a.group);
    b.currArmyIndex = a.index;
    b.giNextAction = ranged ? COMBAT_ACTION_ARMY_SHOOT_ATTACK : COMBAT_ACTION_ARMY_MELEE_ATTACK;
    b.giNextActionGridIndex = d.gridIndex;
    b.giNextActionExtra = -1;
    b.giNextActionGridIndex2 = -1;
    Era::Rules::Order order(b);
    int damage = 0, kills = 0;
    a.DamageEnemy(&d, &damage, &kills, ranged);
    order.finish();
    order.finish();
}

static void rage()
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    Era::Rules::Battle battle;
    Era::Rules::startRound(1);
    army& a = b.Armies[0][0];
    army& d = b.Armies[1][0];
    linkNeighbors(b, 87);
    a.Init(eCreatureDualHornedDemon, 4, NULL, COMBAT_ATTACKER, 0, 87, 0);
    heavy(a, 2);
    a.sMonInfo.defenseSkill = 2;
    d.Init(eCreaturePikeman, 100, NULL, COMBAT_DEFENDER, 0, 88, 0);
    d.sMonInfo.defenseSkill = 1;
    b.giNextActionGridIndex = d.gridIndex;
    Era::Rules::Order order(b);
    int first = 0, second = 0, kills = 0;
    a.DamageEnemy(&d, &first, &kills, false);
    a.DamageEnemy(&d, &second, &kills, false);
    check(first > 0 && second == first && a.sMonInfo.attackSkill == 1 && a.sMonInfo.defenseSkill == 2,
          "all hits of a melee order use the same starting strength");
    order.finish();
    order.finish();
    check(a.sMonInfo.attackSkill == 4 && a.sMonInfo.defenseSkill == 1,
          "a completed order trades one defense for three attack once");
    {
        Era::StrikeFrame counter(&a, &d, false, Era::StrikeCounter, 1);
        a.DamageEnemy(&d, &second, &kills, false);
    }
    check(a.sMonInfo.attackSkill == 4 && a.sMonInfo.defenseSkill == 1,
          "retaliation never earns a second stack of rage");
    Era::Rules::startRound(2);
    attack(a, d);
    check(a.sMonInfo.attackSkill == 7 && !a.sMonInfo.defenseSkill, "the next order can trade the last point");
    attack(a, d);
    check(a.sMonInfo.attackSkill == 7 && !a.sMonInfo.defenseSkill, "zero defense stops the exchange");
    a.Init(eCreatureSingleHornedDemon, 4, NULL, COMBAT_ATTACKER, 0, 87, 0);
    const int ordinary = a.sMonInfo.attackSkill;
    attack(a, d);
    check(a.sMonInfo.attackSkill == ordinary, "a different creature in the same slot gets no benefit");
    a.Init(eCreatureDualHornedDemon, 4, NULL, COMBAT_ATTACKER, 0, 87, 0);
    const int initial = a.sMonInfo.attackSkill;
    Era::Rules::Order lost(b);
    a.numTroops = 0;
    lost.finish();
    check(a.sMonInfo.attackSkill == initial, "a casualty earns no activation");
    battle.settle();
}

static void follow()
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    Era::Rules::Battle battle;
    army& a = b.Armies[0][0];
    army& d = b.Armies[1][0];
    army& next = b.Armies[1][1];
    b.numArmies[1] = 2;
    linkNeighbors(b, 87);
    linkNeighbors(b, 88);
    a.Init(eCreatureRogue, 3, NULL, COMBAT_ATTACKER, 0, 88, 0);
    heavy(a, 10);
    d.Init(eCreaturePikeman, 1, NULL, COMBAT_DEFENDER, 0, 87, 0);
    next.Init(eCreaturePikeman, 100, NULL, COMBAT_DEFENDER, 1, 89, 1);
    next.sMonInfo.defenseSkill = 1;
    d.sMonInfo.attributes |= creatureSummoned;
    attack(a, d);
    check(!d.numTroops && next.numTroops == 100 && !next.residualDamage,
          "a summoned casualty never earns a pursuit");
    d.Init(eCreaturePikeman, 1, NULL, COMBAT_DEFENDER, 0, 87, 0);
    attack(a, d);
    check(!d.numTroops && next.numTroops == 97 && !next.residualDamage,
          "a real kill grants just one new strike even when it kills three more");
    battle.settle();
}

static void moved(combatManager& b, army& a, int distance)
{
    b.giNextAction = COMBAT_ACTION_ARMY_MOVE;
    b.giNextActionGridIndex = a.gridIndex + distance;
    Era::Rules::Order order(b);
    b.cell[a.gridIndex].armyGroup = -1;
    a.gridIndex += distance;
    b.cell[a.gridIndex].armyGroup = 0;
    b.cell[a.gridIndex].armyIndex = 0;
    order.finish();
}

static void maneuver()
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    Era::Rules::Battle battle;
    army& a = b.Armies[0][0];
    army& d = b.Armies[1][0];
    a.Init(eCreatureSharpshooter, 5, NULL, COMBAT_ATTACKER, 0, 87, 0);
    d.Init(eCreaturePikeman, 100, NULL, COMBAT_DEFENDER, 0, 98, 0);
    heavy(a, 6);
    a.sMonInfo.numShots = 1;
    moved(b, a, 2);
    check(a.sMonInfo.numShots == 1 && d.numTroops == 100, "a two-cell move earns no shot");
    moved(b, a, 1);
    const int left = d.numTroops;
    check(!a.sMonInfo.numShots && left < 100, "a one-cell move consumes a real arrow");
    moved(b, a, 1);
    check(!a.sMonInfo.numShots && d.numTroops == left, "an empty quiver cannot spend twice");
    battle.settle();
}

static void momentum()
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    Era::Rules::Battle battle;
    army& a = b.Armies[0][0];
    army& d = b.Armies[1][0];
    a.Init(eCreatureCavalier, 3, NULL, COMBAT_ATTACKER, 0, 87, 0);
    d.Init(eCreaturePikeman, 80, NULL, COMBAT_DEFENDER, 0, 98, 0);
    moved(b, a, 4);
    check(Era::Rules::physical(a, d, 100, true) == 108 && Era::Rules::physical(a, d, 100, false) == 108,
          "a completed movement changes the next forecast and the actual strike");
    a.Init(eCreatureCavalier, 1, NULL, COMBAT_ATTACKER, 0, 91, 0);
    check(Era::Rules::physical(a, d, 100, false) == 100, "a new occupant never inherits the prior movement");
    moved(b, a, 3);
    check(Era::Rules::physical(a, d, 100, true) == 106, "the fresh group earns its own momentum");
    battle.retry();
    check(Era::Rules::physical(a, d, 100, true) == 100, "aborted movement disappears on rematch");
    battle.settle();
}

static void officers()
{
    install();
    seat(0);
    hero* captain = mapHero(eHeroSorsha, 0, 1, eSecSkillOffense, eMasteryBasic);
    captain->heroArmy.Initialize();
    captain->heroArmy.Add(eCreaturePikeman, 10);
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    b.Heroes[0] = captain;
    b.Armies[0][0].Init(eCreaturePikeman, 10, captain, COMBAT_ATTACKER, 0, 89, 0);
    army& enemy = b.Armies[1][0];
    enemy.Init(eCreaturePikeman, 500, NULL, COMBAT_DEFENDER, 0, 98, 0);
    Era::store(Era::RuleCredits, captain->id, 26);
    {
        Era::Rules::Battle battle;
        Era::Rules::field(b, true);
        army& a = b.Armies[0][1];
        check(b.numArmies[0] == 2 && b.numArmies[1] == 1 && Era::Rules::companion(a) &&
              !Era::Rules::permanent(a) && a.origPos == -1 && captain->heroArmy.get_creature_total(eCreaturePikeman) == 10,
              "only the hero deploys a companion, outside the permanent army");
        if (b.numArmies[0] != 2)
            return;
        heavy(a, 90);
        attack(a, enemy);
        attack(a, enemy);
        check(Era::Rules::attempt()->earned[0].increments[Era::Rules::Credit] == 4 &&
              Era::read(Era::RuleCredits, captain->id) == 26, "credits cap at four and stay provisional before acceptance");
        battle.retry();
        check(!Era::Rules::attempt()->earned[0].increments[Era::Rules::Credit] &&
              !Era::Rules::companion(a) && Era::read(Era::RuleCredits, captain->id) == 26,
              "a retry discards the old battlefield identity and unaccepted kills");
        b.cell[a.gridIndex].armyGroup = -1;
        b.numArmies[0] = 1;
        a.armyType = eCreatureNone;
        Era::Rules::field(b, true);
        check(Era::Rules::companion(a), "retry can deploy a fresh companion");
        heavy(a, 90);
        attack(a, enemy);
        battle.settle();
        battle.settle();
    }
    check(Era::read(Era::RuleCredits, captain->id) == 30, "the accepted battle pays once and crosses the threshold");
    writeState();
    readState();
    check(Era::read(Era::RuleCredits, captain->id) == 30, "saved credits survive loading");
    selection = "Warden";
    check(Era::Rules::training(*captain), "choose a Warden from the same saved interval");
    writeState();
    readState();
    {
        TestBattle later;
        combatManager& next = *later.battle;
        board(next);
        next.Heroes[0] = captain;
        Era::Rules::Battle battle;
        army& ordinary = next.Armies[0][0];
        ordinary.Init(eCreaturePikeman, 10, captain, COMBAT_ATTACKER, 0, 89, 0);
        army& foe = next.Armies[1][0];
        foe.Init(eCreaturePikeman, 20, NULL, COMBAT_DEFENDER, 0, 98, 0);
        Era::Rules::field(next, true);
        army& guard = next.Armies[0][1];
        check(Era::Rules::physical(foe, guard, 100, true) == 50 &&
              Era::Rules::physical(foe, guard, 100, false) == 50 &&
              Era::Rules::physical(foe, ordinary, 100, true) == 100,
              "only the promoted Warden has the new resistance after loading");
        battle.settle();
    }
    DeleteFileA("rule-test.gz");
}

}
