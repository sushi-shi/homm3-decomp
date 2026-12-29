namespace RuleTests {

static void heavy(army& a, int damage)
{
    a.sMonInfo.damageLowBound = a.sMonInfo.damageHighBound = damage;
    a.sMonInfo.attackSkill = 1;
    a.joustBonus = 0;
}

static void reactions()
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    Era::Rules::Battle battle;
    Era::Rules::startRound(1);
    army& a = b.Armies[0][0];
    army& d = b.Armies[1][0];
    a.Init(eCreatureBoar, 20, NULL, COMBAT_ATTACKER, 0, 87, 0);
    heavy(a, 1);
    d.Init(eCreatureBattleDwarf, 6, NULL, COMBAT_DEFENDER, 0, 88, 0);
    int prior = d.sMonInfo.defenseSkill;
    int damage = 0, killed = 0;
    a.DamageEnemy(&d, &damage, &killed, false);
    check(damage > 0 && d.numTroops > 0 && d.Is(creatureDone) && !d.retaliationCount &&
          d.sMonInfo.defenseSkill == prior + 2, "one actual blow stuns and braces the surviving target");
    d.sMonInfo.attributes &= ~creatureDone;
    d.retaliationCount = 1;
    {
        Era::StrikeFrame counter(&a, &d, false, Era::StrikeCounter, 1);
        a.DamageEnemy(&d, &damage, &killed, false);
    }
    check(!d.Is(creatureDone) && d.retaliationCount && d.sMonInfo.defenseSkill == prior + 2,
          "a counter cannot stun and a second hit cannot double the brace");
    d.ResetRound();
    Era::Rules::startRound(2);
    a.DamageEnemy(&d, &damage, &killed, true);
    check(!d.Is(creatureDone) && d.sMonInfo.defenseSkill == prior + 4,
          "next round's shot earns a fresh brace but no stun");
    d.Init(eCreatureSkeleton, 80, NULL, COMBAT_DEFENDER, 0, 88, 0);
    a.DamageEnemy(&d, &damage, &killed, false);
    check(!d.Is(creatureDone), "a living-target effect cannot stun undead");

    a.Init(eCreatureZombieLord, 12, NULL, COMBAT_ATTACKER, 0, 87, 0);
    a.numTroops = 5;
    a.sMonInfo.hitPoints = 20;
    heavy(a, 100);
    a.residualDamage = 17;
    d.Init(eCreaturePikeman, 1, NULL, COMBAT_DEFENDER, 0, 88, 0);
    d.sMonInfo.hitPoints = 7;
    a.DamageEnemy(&d, &damage, &killed, false);
    check(killed == 1 && damage > 7 && a.numTroops == 5 && a.residualDamage == 10,
          "Flesheaters recover only the seven remaining HP despite lethal overkill");
    d.Init(eCreaturePikeman, 8, NULL, COMBAT_DEFENDER, 0, 88, 0);
    d.sMonInfo.attributes |= creatureSummoned;
    a.DamageEnemy(&d, &damage, &killed, false);
    check(killed == 8 && a.residualDamage == 10, "summoned prey cannot feed permanent soldiers");
    d.Init(eCreaturePikeman, 8, NULL, COMBAT_DEFENDER, 0, 88, 0);
    a.DamageEnemy(&d, &damage, &killed, false);
    check(killed == 8 && a.numTroops == 5 && !a.residualDamage, "wound recovery cannot resurrect dead troops");
    battle.settle();
}

static unsigned offers(const army& a, const army& d)
{
    const Era::Rules::Api* api = Era::Rules::active();
    Era::Rules::Facts view = {0};
    view.sourceHP = view.targetHP = 100;
    view.lostHP = 1;
    std::vector<Era::Rules::Call> calls;
    for (unsigned i = 0; i < api->triggerCount; ++i)
        if (api->triggers[i].source == Era::Rules::Melee)
            Era::Rules::attach(calls, i, NULL, &a, &d, Era::Rules::slot(&d), view);
    Era::Rules::Decision decision;
    return decision.prepare(calls) ? decision.count() : 0;
}

static void flock()
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    Era::Rules::Battle battle;
    Era::Rules::startRound(1);
    b.numArmies[0] = 7;
    b.numArmies[1] = 2;
    army& first = b.Armies[0][0];
    army& d = b.Armies[1][0];
    army& other = b.Armies[1][1];
    d.Init(eCreaturePikeman, 500, NULL, COMBAT_DEFENDER, 0, 90, 0);
    other.Init(eCreaturePikeman, 8, NULL, COMBAT_DEFENDER, 1, 91, 1);
    for (int i = 0; i < 7; ++i) {
        b.currArmyIndex = i;
        army& a = b.Armies[0][i];
        a.Init(eCreatureDragonFly, 1, NULL, COMBAT_ATTACKER, i, 70 + i, i);
        heavy(a, 1);
        check(offers(a, d) == (i ? 1 : 2), "split attackers see just one shared chance before contact");
        int damage = 0, killed = 0;
        a.DamageEnemy(&d, &damage, &killed, false);
        check(offers(a, d) == 1 && offers(a, other) == 2,
              "hit or miss consumes one opportunity, another target remains available");
    }
    Era::Rules::startRound(1);
    check(offers(first, d) == 1, "duplicate opening of the same round grants no chance");
    Era::Rules::startRound(2);
    check(offers(first, d) == 2, "the relationship expires at the new round");
    b.currArmyIndex = 0;
    Era::Rules::contact(first, d, 0, false, false);
    check(offers(first, d) == 2, "a prevented hit consumes no attempt");
    Era::Rules::contact(first, d, 1, false, false);
    check(offers(first, d) == 1, "second round has a single chance");
    d.Init(eCreaturePikeman, 8, NULL, COMBAT_DEFENDER, 0, 90, 0);
    check(offers(first, d) == 2, "a different spawn in the same slot owns its own chance");
    Era::Rules::contact(first, d, 1, false, false);
    battle.retry();
    check(offers(first, d) == 2, "a discarded attempt leaves no marks");
    battle.settle();
}

}
