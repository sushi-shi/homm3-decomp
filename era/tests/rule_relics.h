namespace RuleTests {

static void incomeRelics()
{
    seat(0);
    hero& h = *mapHero(eHeroSorsha, 0, 1, eSecSkillLeadership, eMasteryExpert);
    armyGroup& troops = h.heroArmy;
    troops.Initialize();
    troops.Add(eCreaturePikeman, 100, 0);
    troops.Add(eCreatureSkeleton, 50, 1);
    check(h.equip_artifact(eArtifactEmblemOfCognizance, eArtifactSlotMisc1), "wear the Emblem");
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 100;
    Era::startTurn(0);
    check(gold == 100 && troops.get_creature_total() == 150, "no grant on the first day");
    gpGame->week = 2;
    Era::startTurn(0);
    check(gold == 100 + 150 * 15 && troops.get_creature_total() == 156,
          "only living troops grow, and dividends use the army before either grant");
    gpGame->day = 2;
    Era::startTurn(0);
    check(gold == 2350, "the emblem is weekly");
    troops.numTroops[0] = 100000;
    gpGame->week = 3;
    gpGame->day = 1;
    Era::startTurn(0);
    check(gold == 12350, "the weekly dividend has one cap per bearer");
    h.remove_artifact(eArtifactSlotMisc1);
    gpGame->week = 4;
    Era::startTurn(0);
    check(gold == 12350, "an unequipped artifact has no income");
}

static void fieldRelics()
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    hero* lead = b.Heroes[0] = mapHero(eHeroSorsha, 0, 1, eSecSkillOffense, eMasteryBasic);
    check(lead->equip_artifact(eArtifactVampiresCowl, eArtifactSlotShoulders) &&
          lead->equip_artifact(eArtifactOgresClubOfHavoc, eArtifactSlotRightHand), "wear both combat artifacts");
    const Era::Rules::Api* api = Era::Rules::active();
    api->start(api->session, 11);
    Era::Rules::Battle battle;
    Era::Rules::startRound(1);
    army& a = b.Armies[0][0];
    army& d = b.Armies[1][0];
    a.Init(eCreatureArchangel, 2, lead, COMBAT_ATTACKER, 0, 87, 0);
    d.Init(eCreaturePikeman, 100, NULL, COMBAT_DEFENDER, 0, 88, 0);
    heavy(a, 100);
    a.residualDamage = 30;
    int damage = 0, killed = 0;
    a.DamageEnemy(&d, &damage, &killed, false);
    check(damage >= 100 && d.numTroops > 0 && a.residualDamage == 30 - damage / 100,
          "the Cowl heals a wound on a surviving target's actual HP loss");
    a.residualDamage = 10;
    d.Init(eCreaturePikeman, 1, NULL, COMBAT_DEFENDER, 0, 88, 0);
    a.DamageEnemy(&d, &damage, &killed, false);
    check(killed == 1 && damage >= 100 && a.residualDamage == 10, "overkill earns no extra healing");
    d.Init(eCreatureSkeleton, 100, NULL, COMBAT_DEFENDER, 0, 88, 0);
    a.DamageEnemy(&d, &damage, &killed, false);
    check(damage >= 100 && a.residualDamage == 10 && !d.Is(creatureDone),
          "neither artifact draws power from an undead group");

    d.Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 88, 0);
    int stuns = 0;
    for (int round = 0; round < 120; ++round) {
        d.sMonInfo.attributes &= ~creatureDone;
        d.retaliationCount = 1;
        Era::Rules::contact(a, d, 1, false, false);
        stuns += d.Is(creatureDone) ? 1 : 0;
    }
    check(stuns > 0 && stuns < 120, "a mundane melee unit can stun with the Club");
    lead->remove_artifact(eArtifactSlotRightHand);
    lead->remove_artifact(eArtifactSlotShoulders);
    d.sMonInfo.attributes &= ~creatureDone;
    d.retaliationCount = 1;
    for (int i = 0; i < 120; ++i)
        Era::Rules::contact(a, d, 100, false, false);
    check(!d.Is(creatureDone) && a.residualDamage == 10, "removing the Club and Cowl removes both powers");
    battle.settle();
}

} // namespace RuleTests
