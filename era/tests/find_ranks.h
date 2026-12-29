namespace RankFindings {

// 59. A gain below the next threshold must leave live spells alone.
static void spells(hero& lead)
{
    TestBattle context;
    combatManager& battle = *context.battle;
    armyGroup& troops = lead.heroArmy;
    troops.Initialize();
    troops.Add(eCreatureArchangel, 19, 0);
    Era::clearRank(troops, 0);
    Era::resetRanks();
    Era::FieldTraining fight(&lead, NULL, NULL, true);
    battle.Heroes[0] = &lead;
    battle.IsHuman[0] = 1;
    army& angels = battle.Armies[0][0];
    army& enemy = battle.Armies[1][0];
    angels.Init(eCreatureArchangel, 19, &lead, COMBAT_ATTACKER, 0, 87, 0);
    enemy.Init(eCreaturePikeman, 3, NULL, COMBAT_DEFENDER, 0, 97, 0);
    Era::prepareRank(angels, &troops);
    Era::rewardAction(false);

    angels.SetSpellInfluence(eSpellBless, 7, eMasteryBasic, NULL);
    angels.SetSpellInfluence(eSpellBless, 3, eMasteryAdvanced, NULL);
    angels.SetSpellInfluence(eSpellFortune, 4, eMasteryBasic, &lead);
    Era::measureAction(&angels, COMBAT_ACTION_ARMY_MELEE_ATTACK, 97);
    Era::rewardAction(false);
    check(angels.spell_level[eSpellBless] == eMasteryAdvanced && angels.ComputeBaseDamage(true) == 950 &&
          angels.fortuneBonus == 3 && !Era::read(Era::StackXP, lead.id * 7),
          "A blow without a kill leaves Basic Bless and Melodia's Fortune bonus in effect");

    Era::measureAction(&angels, COMBAT_ACTION_ARMY_MELEE_ATTACK, 97);
    --enemy.numTroops;
    Era::rewardAction(false);
    check(Era::read(Era::StackXP, lead.id * 7) > 0 && Era::currentRank(angels) == 0 &&
          angels.spellInfluence[eSpellBless] == 7 && angels.spell_level[eSpellBless] == eMasteryAdvanced &&
          angels.ComputeBaseDamage(true) == 950,
          "The first experience leaves all nineteen Archangels' active Bless and remaining turns untouched");
    check(angels.spellInfluence[eSpellFortune] == 4 && angels.spell_level[eSpellFortune] == eMasteryBasic &&
          angels.fortuneBonus == 3 && angels.numSpellInfluences == 2,
          "Melodia's specialty stays active for the remaining four turns of Fortune");
    fight.finish(false);
    Era::resetRanks();
}

// A replacement must be independent of creature kind and redraw timing.
static void replacement(hero& lead)
{
    TestBattle context;
    combatManager& battle = *context.battle;
    armyGroup& troops = lead.heroArmy;
    troops.Initialize();
    const int first = lead.id * 7;
    for (int i = 0; i < 2; ++i) {
        troops.Add(eCreatureGoblin, 10, i);
        Era::setTraining(troops, i, 17500);
        Era::store(Era::StackBanner, first + i, 2);
        troops.Dismiss(i);
        check(!Era::read(Era::StackXP, first + i) && !Era::read(Era::StackBanner, first + i),
              "Dismissal clears the departing troop's training and banner");
    }
    troops.Add(eCreatureGoblin, 10, 0);
    troops.Add(eCreatureHalberdier, 3, 1);
    int maximum;
    check(!Era::training(troops, 0, maximum) && !Era::training(troops, 1, maximum),
          "Neither a new Goblin nor a Halberdier inherits dismissed Goblins' experience");
    Era::resetRanks();
    Era::FieldTraining fight(&lead, NULL, NULL, true);
    battle.Heroes[0] = &lead;
    battle.numArmies[0] = 2;
    for (int slot = 0; slot < 2; ++slot) {
        army& actor = battle.Armies[0][slot];
        actor.Init(troops.armies[slot], troops.numTroops[slot], &lead, COMBAT_ATTACKER, slot, 87 + slot, slot);
        Era::prepareRank(actor, &troops);
        check(!Era::currentRank(actor) && Era::bannerKind(actor) < 0 && !Era::read(Era::StackType, first + slot),
              "An immediate battle uses neither the old rank nor its banner");
    }
    fight.finish(false);
    Era::resetRanks();
}

static void run()
{
    hero& lead = *gpGame->GetHero(eHeroMelodia);
    lead.playerOwner = 0;
    spells(lead);
    replacement(lead);
}

} // namespace RankFindings
