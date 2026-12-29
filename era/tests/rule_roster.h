namespace RuleTests {

static void roster()
{
    using namespace Era::Rules;
    const TCreatureTypeTraits* live = akCreatureTypeTraits;
    const int attack = live[eCreatureEfreetSultan].attackSkill;
    const int changed = live[eCreatureEfreetSultan].hitPoints;
    const std::string start = saved();
    resetRosterValues();
    const TCreatureTypeTraits efreet = live[eCreatureEfreetSultan];
    const TCreatureTypeTraits lich = live[eCreatureLich];
    const TCreatureTypeTraits machine = live[eCreatureBallista];
    const TCreatureTypeTraits wight = live[eCreatureWight];
    const TCreatureTypeTraits wraith = live[eCreatureWraith];
    const int archDevil = live[eCreatureArchDevil].cost[GOLD];
    const int dog = live[eCreatureCerberus].growthRate;
    const int pixie = live[eCreaturePixie].growthRate;
    const int ice = live[eCreatureIceElemental].growthRate;
    const int magma = live[eCreatureMagmaElemental].growthRate;
    check(efreet.hitPoints > 0 && efreet.hitPoints != changed && lich.numShots > 0,
          "disabling the rules restores the original unit table");
    loadRosterValues();
    const TCreatureTypeTraits& t = live[eCreatureEfreetSultan];
    check(t.hitPoints == (efreet.hitPoints + 10) * (16 - efreet.level) / 10 && t.hitPoints == changed &&
          t.defenseSkill == efreet.defenseSkill * 13 / 10 + 2 && t.attackSkill == attack &&
          t.speed == efreet.speed * 7 / 10 + 1,
          "a flat bonus precedes the tier multiplier and percentage-of-base applies to the original stat");
    check(t.cost[GOLD] == efreet.cost[GOLD] + 50 && t.cost[SULFUR] >= 1 &&
          live[eCreatureArchDevil].cost[GOLD] == archDevil - 600 &&
          live[eCreatureChampion].cost[ORE] >= 2 && live[eCreatureWarUnicorn].cost[GEMS] >= 1 &&
          live[eCreatureNagaGuardian].cost[MERCURY] >= 1 && live[eCreatureBlackLord].cost[CRYSTAL] >= 1 &&
          live[eCreatureScorpicore].cost[CRYSTAL] >= 1 && live[eCreatureCyclopsLord].cost[GEMS] >= 1 &&
          live[eCreatureWyvernMonarch].cost[MERCURY] >= 1 && live[eCreatureMagicElemental].cost[SULFUR] >= 1,
          "independent recruitment prices target all nine upgrades and the right currency");
    check(live[eCreatureLich].numShots == lich.numShots * 3 / 4 &&
          live[eCreatureBallista].numShots == machine.numShots && live[eCreatureBallista].speed == machine.speed &&
          live[eCreatureBallista].hitPoints == machine.hitPoints,
          "troops receive smaller quivers, siege machines stay outside the roster");
    check(live[eCreatureCerberus].growthRate == dog + 1 &&
          live[eCreaturePixie].growthRate == max(1, pixie - 5) &&
          live[eCreatureIceElemental].growthRate == max(1, ice - 1) &&
          live[eCreatureMagmaElemental].growthRate == magma + 1,
          "growth applies to the selected base and upgraded forms");
    check(live[eCreatureWight].hitPoints == wight.hitPoints / 3 * 2 * (16 - wight.level) / 10 &&
          live[eCreatureWraith].hitPoints == wraith.hitPoints / 6 * 5 * (16 - wraith.level) / 10,
          "spectral costs use the unmodified health even under Battle Extender");
    armyGroup veterans;
    veterans.Initialize();
    veterans.Add(eCreatureEfreetSultan, 7, 0);
    check(modified(&veterans) && start == saved(), "a modified party calls for tactical play without spending a draw");
    writeState();
    readState();
    loadRosterValues();
    check(start == saved() && t.hitPoints == changed && t.cost[GOLD] == efreet.cost[GOLD] + 50 &&
          live[eCreatureMagmaElemental].growthRate == magma + 1, "loading a map cannot compound the altered columns");
    DeleteFileA("rule-test.gz");
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    Battle battle;
    army& a = b.Armies[0][0];
    army& d = b.Armies[1][0];
    a.Init(eCreatureEfreetSultan, 7, NULL, COMBAT_ATTACKER, 0, 87, 0);
    d.Init(eCreatureArcticSharpshooter, 6, NULL, COMBAT_DEFENDER, 0, 88, 0);
    check(a.sMonInfo.hitPoints == changed && physical(a, d, 100, true) == 85 &&
          physical(a, d, 100, false) == 85, "battle troops use the modified table and the Arctic armor rule");
    d.Init(eCreatureLavaSharpshooter, 6, NULL, COMBAT_DEFENDER, 0, 88, 0);
    check(physical(a, d, 100, true) == 80 && physical(a, d, 100, false) == 80,
          "Lava armor has a different rate on the same source");
    Prediction range;
    d.Init(eCreatureWraith, 6, NULL, COMBAT_DEFENDER, 0, 88, 0);
    check(physical(a, d, 100, true) == 70 && range.low == 0 && range.high == 100,
          "the Wraith pays for an actual chance of prevention");
    battle.settle();
}

static void economicRoster()
{
    using namespace Era::Rules;
    armyGroup population;
    population.Initialize();
    population.Add(eCreaturePixie, 12, 0);
    check(!modified(&population), "a change to weekly growth alone never forces an AI battle");
    const int n = akCreatureTypeTraits[eCreaturePixie].growthRate;
    resetRosterValues();
    check(n == max(1, akCreatureTypeTraits[eCreaturePixie].growthRate - 5), "the growth applies to this party's kind");
    loadRosterValues();
}
}
