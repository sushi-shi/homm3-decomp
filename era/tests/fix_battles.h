// Interactions between independent ERA Scripts during a single blow.
namespace BattleFixes {

static void consume()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    battle.giNextActionGridIndex = 88;
    army& eater = battle.Armies[0][0];
    army& prey = battle.Armies[1][0];
    eater.Init(eCreatureZombieLord, 5, NULL, COMBAT_ATTACKER, 0, 87, 0);
    eater.numTroops = 3;
    eater.sMonInfo.hitPoints = 20;
    eater.sMonInfo.damageLowBound = eater.sMonInfo.damageHighBound = 100;
    int damage = 0, killed = 0;
    bool stopped = false;
    for (int seed = 1; seed <= 48 && !stopped; ++seed) {
        // A living target with the Dracolich's innate block exercises a
        // real defense that runs after the script predicts a lethal hit.
        prey.Init(eCreatureDracolich, 2, NULL, COMBAT_DEFENDER, 0, 88, 0);
        prey.sMonInfo.attributes |= creatureAlive;
        prey.sMonInfo.hitPoints = 10;
        prey.sMonInfo.m_numSpells = 2;
        int devoured = 0;
        SRand(seed);
        eater.DamageEnemy(&prey, &damage, &killed, false, false, &devoured);
        if (!killed) {
            stopped = true;
            check(!devoured && prey.numTroops == 2 && prey.sMonInfo.m_numSpells == 2 &&
                  !prey.Is(creatureClone | creatureSacrificed | creatureRedColoring),
                  "blocking a predicted Flesheater kill preserves the living target and its casts");
            Era::afterHit(&eater, &prey, false, devoured);
            check(!prey.Damage(1) && prey.numTroops == 2 && prey.residualDamage == 1 && eater.numTroops == 3,
                  "a surviving target can take a scratch and no healing leaked from a blocked blow");
        }
    }
    check(stopped, "the attempted lethal strikes exercised a full block");

    for (int summon = 0; summon <= 1; ++summon) {
        prey.Init(eCreaturePikeman, 2, NULL, COMBAT_DEFENDER, 0, 88, 0);
        if (summon)
            prey.sMonInfo.attributes |= creatureSummoned;
        prey.sMonInfo.hitPoints = 10;
        prey.sMonInfo.m_numSpells = 2;
        int devoured = 0;
        eater.DamageEnemy(&prey, &damage, &killed, false, false, &devoured);
        check(killed == 2 && devoured == 20 && !prey.numTroops && !prey.sMonInfo.m_numSpells &&
              prey.Is(creatureSacrificed) && !prey.Is(creatureClone),
              "a lethal hit consumes only the victim's remaining life, including a summoned victim");
        if (summon)
            eater.numTroops = 0;
        Era::afterHit(&eater, &prey, false, devoured);
        check(eater.numTroops == (summon ? 0 : 4),
              "only the surviving Flesheaters heal and only for the current blow");
    }
}

static void gnollResponse()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    army& boars = battle.Armies[0][0];
    army& gnolls = battle.Armies[1][0];
    boars.Init(eCreatureBoar, 20, NULL, COMBAT_ATTACKER, 0, 87, 0);
    // A wide attacker checks its eastern neighbor from the front hex.
    const int front = boars.get_second_grid_index();
    const int hex = front + 1;
    gnolls.Init(eCreatureGnollMarauder, 1, NULL, COMBAT_DEFENDER, 0, hex, 0);
    battle.giNextActionGridIndex = hex;
    battle.gAdjacentIndex[front][COMBAT_DIRECTION_EAST] = hex;
    battle.gAdjacentIndex[hex][COMBAT_DIRECTION_WEST] = front;
    check(boars.get_adjacent_hex(COMBAT_DIRECTION_EAST) == hex &&
          battle.cell[front].get_army() == &boars && battle.cell[hex].get_army() == &gnolls,
          "the Gnolls stand beside the Boars without overlapping their front hex");
    boars.sMonInfo.damageLowBound = boars.sMonInfo.damageHighBound = 1;
    gnolls.sMonInfo.damageLowBound = gnolls.sMonInfo.damageHighBound = 1;
    gnolls.sMonInfo.hitPoints = 100;
    gnolls.retaliationCount = 1;
    check(Era::strikeResponse(&boars, &gnolls, false), "the Gnolls qualify for a single preemptive strike");
    boars.do_attack(COMBAT_DIRECTION_EAST);
    check(boars.residualDamage > 0, "the Gnolls' preemptive strike damages the Boars");
    check(gnolls.numTroops == 1 && gnolls.residualDamage > 0 && gnolls.Is(creatureDone),
          "the surviving Gnolls lose their turn on the return blow");
    check(!gnolls.retaliationCount && !Era::strikeResponse(&boars, &gnolls, false),
          "a Boar stun after a Gnoll response leaves zero available retaliations");
}

} // namespace BattleFixes

static void checkFixBattles()
{
    BattleFixes::gnollResponse();
    BattleFixes::consume();
}
