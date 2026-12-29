#include "era_rule_combat.h"

namespace RuleTests {

static void board(combatManager& b)
{
    b.currArmyGroup = b.currControl = COMBAT_ATTACKER;
    b.currArmyIndex = 0;
    b.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    b.giNextActionGridIndex = 90;
    b.iPlayer[1] = 5;
    b.iSideSpellPower[0] = 5;
    b.iSideSpellPower[1] = 1;
    b.combatTerrain = eTerrainGrass;
    b.OnAntiMagicGarrison = false;
    b.bSpellsCast[0] = b.bSpellsCast[1] = 0;
}

static void sorcery()
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    hero* caster = b.Heroes[0] = mapHero(eHeroSorsha, 0, 1, eSecSkillSorcery, eMasteryAdvanced);
    hero* guard = b.Heroes[1] = mapHero(eHeroRion, 5, 1, eSecSkillMagicResistance, eMasteryAdvanced);
    check(guard->equip_artifact(eArtifactSurcoatOfCounterpoise, eArtifactSlotShoulders), "put the ward on the defender");
    army& target = b.Armies[1][0];
    target.Init(eCreaturePikeman, 40, guard, COMBAT_DEFENDER, 0, 90, 0);
    b.giNextAction = COMBAT_ACTION_CAST_SPELL;
    const std::string start = saved();
    const int original = lastSeed();
    Era::Rules::Prediction range;
    int estimate = Era::Rules::spell(b, caster, NULL, target, 100, true);
    check(range.low == 45 && range.high == 70 && estimate == 50 && range.mean == 50.0,
          "20 percent critical, 10 percent resistance and a half ward compose before rounding");
    check(Era::Rules::spell(b, caster, NULL, target, 0, true) == 0, "immunity cannot be undone by a modifier");
    const int base = caster->modify_spell_damage(eSpellMagicBolt, 100, &target);
    int expected = b.ModifySpellDamage(100, eSpellMagicBolt, caster, guard, &target, combatManager::EstimateDamage);
    const int low = base * 9 / 20, high = base * 14 / 20;
    check(range.low == low && range.high == high && expected == (low * 8 + high * 2 + 5) / 10,
          "native spell scoring uses the mean of the delivered amounts");
    char hint[256] = "Magic Arrow";
    check(Era::Rules::forecastSpell(b, eSpellMagicBolt, &target, hint, sizeof(hint)) &&
          strstr(hint, "damage on hit, mean") && strstr(hint, "Magic Arrow"), "target cursor shows the range and the mean");
    guard->remove_artifact(eArtifactSlotShoulders);
    check(Era::Rules::spell(b, caster, NULL, target, 100, true) == 100 &&
          range.low == 90 && range.high == 140, "removing the ward changes the entire forecast");
    guard->equip_artifact(eArtifactSurcoatOfCounterpoise, eArtifactSlotShoulders);
    check(saved() == start && lastSeed() == original, "cursor and AI estimates change neither random stream");
    int first[32];
    int critical = 0;
    {
        Era::Rules::Battle battle;
        for (int i = 0; i < 32; ++i) {
            b.ModifySpellDamage(100, eSpellMagicBolt, caster, guard, &target, combatManager::EstimateDamage);
            first[i] = b.ModifySpellDamage(100, eSpellMagicBolt, caster, guard, &target, combatManager::SilentDamage);
            critical += first[i] == high;
            check(first[i] == low || first[i] == high, "every applied spell was a quoted branch");
        }
        check(critical && critical < 32, "both branches are reachable on repeat hits");
        battle.retry();
        for (int j = 0; j < 32; ++j)
            check(first[j] == b.ModifySpellDamage(100, eSpellMagicBolt, caster, guard, &target, combatManager::SilentDamage),
                  "retry with fewer previews keeps the ticket sequence");
    }
    check(saved() == start, "leaving combat without accepting restores all rule data");
    Era::Rules::Battle repeat;
    check(first[0] == b.ModifySpellDamage(100, eSpellMagicBolt, caster, guard, &target, combatManager::SilentDamage),
          "returning from the same world cannot reroll");
    repeat.settle();
    check(saved() != start && lastSeed() == original, "accepted rolls advance just the rule stream");
}

static void ghosts()
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    army& a = b.Armies[0][0];
    army& target = b.Armies[1][0];
    a.Init(eCreaturePikeman, 8, NULL, COMBAT_ATTACKER, 0, 87, 0);
    target.Init(eCreatureGhost, 40, NULL, COMBAT_DEFENDER, 0, 90, 0);
    const std::string start = saved();
    Era::Rules::Prediction range;
    i32 mean = a.adjust_damage(&target, 100, false, true, 0, NULL);
    int high = range.high;
    check(range.low == 0 && high > 0 && mean == (high * 7 + 5) / 10 && saved() == start,
          "melee preview and AI scoring include a possible complete block");
    Era::Rules::Battle battle;
    int hits = 0;
    for (int i = 0; i < 32; ++i) {
        i32 n = a.adjust_damage(&target, 100, false, false, 0, NULL);
        hits += n > 0;
        check(n == 0 || n == high, "a delivered strike is never an invented average");
    }
    check(hits && hits < 32, "a Ghost blocks only some hits");
    int blocked = 0;
    for (int j = 0; j < 32; ++j) {
        target.Init(eCreatureGhost, 40, NULL, COMBAT_DEFENDER, 0, 90, 0);
        target.sMonInfo.attributes |= creatureClone;
        int damage = 0, killed = 0;
        a.DamageEnemy(&target, &damage, &killed, false);
        if (!damage) {
            ++blocked;
            check(!killed && target.numTroops == 40 && !target.bSomeUnitsDamaged,
                  "a fully blocked hit leaves the image intact");
        } else {
            check(killed == 40 && !target.numTroops, "the first real hit removes the image");
        }
    }
    check(blocked && blocked < 32, "both branches reached the image damage path");
    battle.settle();
}
}
