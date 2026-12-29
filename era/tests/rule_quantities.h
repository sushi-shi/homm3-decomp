namespace RuleTests {

static void renewal()
{
    seat(0);
    hero& h = *mapHero(eHeroSorsha, 0, 1, eSecSkillMysticism, eMasteryExpert);
    h.SSLevel[eSecSkillIntelligence] = eMasteryNone;
    h.SetPrimarySkill(ePriSkillKnowledge, 10);
    h.mana = 10;
    check(h.GetMaxMana() == 100 && h.GetMysticismBonus() == 15 && Era::manaHint(&h, true) == 15 &&
          strstr(gText, "+15") && h.mana == 10, "preview the Mysticism floor without filling the pool");
    check(h.equip_artifact(eArtifactCharmOfMana, eArtifactSlotMisc1) &&
          h.equip_artifact(eArtifactTalismanOfMana, eArtifactSlotMisc2) &&
          h.equip_artifact(eArtifactMysticOrbOfMana, eArtifactSlotMisc3), "equip the three mana artifacts");
    check(h.GetMysticismBonus() == 22, "artifact increases beat the skill floor without double counting the native bonus");
    gpGame->PerDay();
    check(h.mana == 32, "the native morning applies the forecast");
    h.mana = 99;
    check(Era::manaHint(&h, true) && strstr(gText, "+1"), "the last point is the whole remaining gain");
    gpGame->PerDay();
    check(h.mana == 100, "normal recovery stops at capacity");
    h.mana = 135;
    gpGame->PerDay();
    check(h.mana == 135 && Era::manaHint(&h, true) && strstr(gText, "+0"),
          "double well overflow survives daily recovery with a zero-gain preview");
    h.SetPrimarySkill(ePriSkillKnowledge, 1);
    check(h.GetMysticismBonus() == 10, "a small pool retains the flat benefit");
}

static void bargains()
{
    install();
    loadEmptySurface(true);
    advManager* old = installMap();
    type_point top(10, 8, 0), bottom(14, 11, 1), p(9, 8, 0);
    NewmapCell* source = gate(top);
    gate(bottom);
    gpGame->RandomizeEvents();
    hero& h = traveler(0, top);
    h.initialize(h.id);
    traveler(0, top);
    h.SSLevel[eSecSkillDiplomacy] = eMasteryExpert;
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 75;
    check(!Era::Rules::canCross(h, *source, top), "a skill discount alone does not cover this crossing");
    check(h.equip_artifact(eArtifactStatesmansMedal, eArtifactSlotNeck) && Era::Rules::canCross(h, *source, top),
          "two discounts use the original bill and total exactly twenty five percent");
    mutation = Abort;
    check(!Era::Rules::crossing(h, *source, top, bottom, true) && Headless::heard("-75") && gold == 75,
          "show the actual discounted toll on the route");
    gpGame->week = 2;
    gold = 149;
    check(!Era::Rules::canCross(h, *source, top), "a second week uses the modified base price");
    ++gold;
    check(Era::Rules::canCross(h, *source, top), "route search agrees with the exact two-week fare");
    selection = "Boots";
    NewmapCell& site = landmark(p, 52);
    gpGame->reservedArtifactInfo[eArtifactBootsOfSpeed] = false;
    gold = 7000;
    mutation = None;
    enter(h, site, p);
    check(gold == 4750 && Headless::heard("-2250"), "a workshop accepts the same modifiers as a toll");
    enter(h, site, p);
    check(gold == 250 && Headless::heard("-4500"), "the script reads the discounted invoice for the second job");
    gpAdvManager = old;
}

static void partyGrowth()
{
    seat(0);
    hero& h = *mapHero(eHeroSorsha, 0, 1, eSecSkillLeadership, eMasteryExpert);
    armyGroup& troops = h.heroArmy;
    troops.Initialize();
    troops.Add(eCreatureMinotaur, 37, 0);
    troops.Add(eCreatureArchangel, 50, 1);
    troops.Add(eCreatureIronGolem, 50, 2);
    troops.Add(eCreatureSkeleton, 80, 3);
    troops.Add(eCreaturePeasant, 80, 4);
    troops.armies[6] = eCreatureMinotaur;
    troops.numTroops[6] = 13;
    gpGame->week = 2;
    Era::startTurn(0);
    check(troops.get_creature_total(eCreatureMinotaur) == 53 &&
          troops.get_creature_total(eCreatureArchangel) == 53 &&
          troops.get_creature_total(eCreaturePeasant) == 84, "all living species count and a split leaves growth unchanged");
    check(troops.get_creature_total(eCreatureIronGolem) == 50 && troops.get_creature_total(eCreatureSkeleton) == 80,
          "undead and constructs cannot attract living recruits");
}

static void seer()
{
    install();
    seat(0);
    hero& h = *mapHero(eHeroSorsha, 0, 1, eSecSkillOffense, eMasteryBasic);
    h.heroArmy.Initialize();
    h.heroArmy.Add(eCreaturePikeman, 20);
    Era::store(Era::RuleCredits, h.id, 26);
    int increment[Era::Rules::Tracks] = {0};
    increment[Era::Rules::Credit] = 4;
    Era::Rules::award(h, increment);
    selection = "Seer";
    check(Era::Rules::training(h), "credit awards make a Seer available");
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    b.Heroes[0] = &h;
    b.Armies[0][0].Init(eCreaturePikeman, 20, &h, COMBAT_ATTACKER, 0, 89, 0);
    army& enemy = b.Armies[1][0];
    enemy.Init(eCreaturePikeman, 500, NULL, COMBAT_DEFENDER, 0, 98, 0);
    const i32 hp = enemy.get_total_hit_points(false);
    const int mana = h.mana;
    Era::Rules::Battle battle;
    Era::Rules::field(b, true);
    check(b.numArmies[0] == 2 && Era::Rules::companion(b.Armies[0][1]), "the Seer arrives in a free slot");
    check(b.can_cast_spells(COMBAT_ATTACKER, false) &&
          b.ValidSpellTargetArmy(eSpellMagicBolt, COMBAT_ATTACKER, &enemy, true, combatManager::eCasterCreature),
          "the opposing formation can receive Magic Arrow");
    Era::Rules::startRound(1);
    Era::Rules::field(b, false);
    const i32 hit = enemy.get_total_hit_points(false);
    check(hit < hp, "the Seer damages the target");
    check(h.mana == mana && !b.bSpellsCast[0], "the hero retains mana and the right to cast");
    Era::Rules::field(b, false);
    Era::Rules::startRound(2);
    Era::Rules::field(b, false);
    check(enemy.get_total_hit_points(false) == hit, "the bolt only fires once");
    battle.settle();
}

}
