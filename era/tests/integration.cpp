// Console entry point linked against the same objects as H3ERA.EXE. No
// graphics, audio, control-panel or campaign archives are needed here.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "customcampaign.h"
#include "ai_combat.h"
#include "ai_player.h"
#include "townmgr.h"
#include "global.h"
#include "gzfile.h"
#include "netgame.h"
#include "town.h"
#include "mapcell.h"
#include "findpath.h"
#include "era.h"
#include "era_charter.h"
#include "era_field.h"
#include "era_training.h"
#include "era_sorcery.h"
#include "era_spies.h"
#include "era_town.h"
#include "era_town_menu.h"
#include "era_festival.h"
#include "era_repairs.h"
#include "era_garrison.h"
#include "message.h"
#include "era_input.h"
#include "era_party.h"
#include "era_actions.h"
#include "era_instinct.h"
#include "era_specialist.h"
#include "era_machines.h"
#include "prefs.h"
#include "era_skills.h"
#include "era_landmarks.h"
#include "era_cave.h"
#include "era_site_battle.h"
#include "era_battle.h"
#include "era_calendar.h"
#include "era_sites.h"
#include "era_mithril.h"
#include "era_balance.h"
#include "era_options.h"
#include "era_neutral.h"
#include "era_mixed.h"
#include "era_human_ai.h"
#include "era_difficulty.h"
#include "era_challenge.h"
#include "era_enhancement.h"
#include "era_research.h"
#include "misc.h"
#include "era_modes.h"
#include "era_career.h"
#include "era_arcana.h"
#include "era_mastery.h"
#include "era_engineering.h"
#include "era_officers.h"
#include "era_field_training.h"
#include "era_conversion.h"
#include "era_editor.h"
#include "era_trainer.h"
#include "kb.h"
#include "creature_bank.h"
#include "era_profile.h"
#include "expansion.h"
#include "herotraits.h"
#include "initialize.h"
#include "era_randomizer.h"
#include "era_inventory.h"
#include "era_bank.h"
#include "era_magic.h"
#include "era_classes.h"
#include "era_mortality.h"
#include "herotraits.h"
#include "era_ranks.h"
#include "era_commanders.h"
#include "era_henchmen.h"
#include "era_gear.h"
#include "era_factions.h"
#include "era_events.h"
#include "era_reference.h"
#include "era_night.h"
#include "era_achievements.h"
#include "cmbtmgr.h"
#include "csprite.h"
#include "era_shop.h"
#include "recruit.h"
#include "army.h"
#include "message.h"
#include "../state.h"
#include "textresource.h"
#include "resourcemanager.h"
#include "herotraits.h"
#include "herospec.h"
#include "artifact.h"
#include "creaturetype.h"
#include "monframeinfo.h"
#include "era_creatures.h"
bool InitializeCreatureAnimationTraitsTable();
#include "sskilltraits.h"
#include "spelldefs.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

#ifdef __clang__
// LLD uses the newer delay-import ABI, which the VC6 SDK does not have.
// Any call into the optional graphics, audio or input DLLs is a test error.
extern "C" FARPROC WINAPI __delayLoadHelper2(void*, FARPROC*)
{
    fputs("Unexpected call to a media or force-feedback DLL\n", stderr);
    exit(1);
}
#endif

static int checks, failures;

static void check(bool result, const char* message)
{
    ++checks;
    printf("Checking %s\n", message);
    if (!result) {
        ++failures;
        printf("FAIL %s\n", message);
    }
}

static void referenceCheck(bool ok, int line, const char* action)
{
    ++checks;
    if (!ok) {
        ++failures;
        printf("FAIL %s at era-2.306.tsv line %d\n", action, line);
    }
}

static void checkStartingResources()
{
    const Recorded::Start& s=Recorded::start[0];
    const int delta[]={s.wood,s.mercury,s.ore,s.sulfur,s.crystal,s.gems,s.gold};
    for (int i=0; i<7; ++i)
        referenceCheck(gpGame->player[s.player].resources[i]==50+delta[i],s.line,"First Money");
}

static void startingPlayers()
{
    for (int i = 0; i < kNumPlayers; ++i) {
        gpGame->player[i].Init();
        gpGame->player[i].color = i;
        gpGame->player[i].isLocal = gpGame->player[i].isHuman = (i == 0);
        gpGame->playerDead[i] = i != 0 && i != 5;
        for (int r = 0; r < NUM_RESOURCES; ++r)
            gpGame->player[i].resources[r] = 50;
    }
}

static void checkTraits()
{
    check(akCreatureTypeTraits[eCreaturePixie].growthRate == 15, "Conflux weekly growth");
    check(!(akCreatureTypeTraits[eCreaturePhoenix].attributes & creatureAlive) &&
          (akCreatureTypeTraits[eCreaturePhoenix].attributes & creatureNoMorale), "elemental Phoenix");
    check(akCreatureTypeTraits[eCreatureSharpshooter].townType == eTownRampart, "Rampart sharpshooter");
    check(Era::hillFort(eCreatureHalberdier) == eCreatureCrusader &&
          Era::hillFort(eCreatureRogue) == eCreatureNomad, "Hill Fort options");
    check(Era::hillFort(eCreaturePikeman) == eCreatureHalberdier &&
          Era::hillFort(eCreatureNone) == eCreatureNone, "Hill Fort defaults");
    check(!strcmp(akSSkillTraits[eSecSkillSiegeBallistics].m_name, "{Siegecraft}"), "skill name");
    check(strstr(akArtifactTraits[eArtifactRingOfLife].m_description, "5%") != NULL, "artifact text");

    hero* healer = gpGame->GetHero(eHeroRion);
    healer->id = eHeroRion;
    healer->Level = 10;
    memset(healer->SSLevel, 0, sizeof(healer->SSLevel));
    healer->SSLevel[eSecSkillFirstAid] = eMasteryExpert;
    healer->SSLevel[eSecSkillSiegeBallistics] = eMasteryAdvanced;
    healer->SSLevel[eSecSkillNecromancy] = eMasteryExpert;
    for (int skill = 0; skill < kNumPrimarySkills; ++skill)
        healer->SetPrimarySkill(skill, 0);
    check(healer->equip_artifact(eArtifactRingOfLife, eArtifactSlotRightRing), "equip ring");
    check(healer->get_hit_point_bonus(eCreatureAngel) == 14, "Medicine with percentage artifacts");
    check(healer->get_hit_point_bonus(eCreatureSkeleton) == 0, "nonliving health");
    int low = 1, high = 25;
    Era::tentHealing(healer, 2, low, high);
    check(low == 202 && high == 250, "two tents and First Aid specialty");
    check(Era::siegeDamage(healer, 70, true) == 84, "moat bonus");
    check(healer->GetNecromancyFactor(true) == 0.5f && Era::raiseOwnDead(), "own casualties");
    check(healer->equip_artifact(eArtifactArmorOfTheDamned, eArtifactSlotTorso), "equip armor");
    check(healer->GetPrimarySkill(ePriSkillAttack) == 5, "artifact and level bonuses");
    healer->remove_artifact(eArtifactSlotTorso);
    check(healer->GetPrimarySkill(ePriSkillAttack) == 0, "remove armor");

    check(healer->equip_artifact(eArtifactCentaursAxe, eArtifactSlotRightHand),
          "occupy a component slot");
    check(healer->equip_artifact(eArtifactArmorOfTheDamned, eArtifactSlotTorso),
          "single-slot combination");
    healer->disassembleCombinationArtifact(eArtifactSlotTorso);
    check(healer->get_artifact(eArtifactSlotRightHand).type == eArtifactCentaursAxe &&
          healer->get_backpack(0).type == eArtifactBlackshardOfTheDeadKnight,
          "disassembly preserves displaced components");

    giCurPlayer = 5;
    gpGame->playerDead[2] = 0;
    gpGame->sMapHeader.teamInfo[5] = gpGame->sMapHeader.teamInfo[2] = 1;
    Era::endTurn();
    check(gpGame->player[5].resources[GOLD] == 0 &&
          gpGame->player[2].resources[GOLD] == 12100, "AI handoff wraps around");
    giCurPlayer = 0;
}

static void checkMapRules(bool data)
{
    hero* who = gpGame->GetHero(eHeroLordHaart);
    who->id = THeroID(4);
    who->SetPrimarySkill(ePriSkillKnowledge, 3);
    who->SSLevel[eSecSkillIntelligence] = eMasteryNone;
    who->mana = 25;
    gpGame->day = gpGame->week = gpGame->month = 1;
    type_point home(5, 6, 0), underground(5, 6, 1);
    Era::shrine(who, home, 3);
    check(who->mana == 30, "shrine caps at maximum mana");
    who->mana = 0;
    Era::shrine(who, home, 3);
    check(who->mana == 0, "one visit at a shrine each day");
    Era::shrine(who, underground, 2);
    check(who->mana == 10, "independent underground shrine");
    {
        TGzFile save("state-test.gz", "wb6");
        check(Era::saveState(&save), "save shrine days");
    }
    Era::clearState();
    {
        TGzFile save("state-test.gz", "rb");
        check(Era::loadState(&save), "load shrine days");
    }
    Era::shrine(who, home, 3);
    check(who->mana == 10, "reload cannot reset the shrine");
    gpGame->day++;
    Era::shrine(who, home, 3);
    check(who->mana == 25, "shrine renews tomorrow");
    {
        TGzFile save("short-test.gz", "wb6");
        save.write("ERAL", 4);
    }
    {
        TGzFile save("short-test.gz", "rb");
        check(!Era::loadState(&save), "reject truncated save extension");
    }
    Era::shrine(who, home, 3);
    check(who->mana == 25, "bad record cannot replace valid state");
    {
        TGzFile save("player-test.gz", "wb6");
        save.write("x", 1);
    }
    {
        TGzFile save("player-test.gz", "rb");
        char x;
        save.read(&x, 1);
        check(Era::loadState(&save), "a save without an extension is accepted");
    }
    Era::shrine(who, home, 1);
    check(who->mana == 30, "a stock save imports empty visit history");
    gpGame->month = 3;
    gpGame->week = 2;
    gpGame->player[5].resources[GOLD] = 900;
    check(Era::useMonolith(5, false) && gpGame->player[5].resources[GOLD] == 400,
          "AI monolith toll counts all weeks");
    check(Era::useMonolith(5, false) && !gpGame->player[5].resources[GOLD],
          "AI may pay its remaining gold");
    if (data) {
        generator site;
        site.genClass = CREATURE_GENERATOR_1;
        site.guards.Initialize();
        for (int i = 0; i < 4; ++i) {
            site.type[i] = eCreatureNone;
            site.population[i] = 0;
        }
        site.type[0] = eCreatureBoar;
        site.population[0] = 8;
        Era::setupDwelling(site);
        check(site.type[1] == eCreatureNomad && site.population[1] == 7 &&
              site.type[2] == eCreatureRogue && site.population[2] == 8,
              "neutral dwelling slots");
    }
}

static void checkInteractions(bool data)
{
    playerData& p = gpGame->player[0];
    p.numHeroes = 4;
    p.numTowns = 7;
    int i;
    for (i = 0; i < p.numHeroes; ++i)
        p.heroes[i] = THeroID(i + 1);
    for (i = 0; i < p.numTowns; ++i)
        p.towns[i] = i;
    check(Era::reorder(&p, false, 1, 3, MESSAGE_MODIFIER_ALT) &&
          p.heroes[0] == 4 && p.heroes[3] == 1, "Alt sends a hero to the top");
    check(Era::reorder(&p, true, 2, 6, MESSAGE_MODIFIER_SHIFT) &&
          p.towns[0] == 0 && p.towns[2] == 6 && p.towns[6] == 2, "Shift uses the first visible town");
    check(!Era::reorder(&p, true, 2, 7, MESSAGE_MODIFIER_ALT) &&
          !Era::reorder(&p, false, 1, 2, 0), "ignore empty or unmodified clicks");
    p.numHeroes = p.numTowns = 0;
    if (!data)
        return;

    Era::store(Era::DisableNecromancy, eHeroRion, 1);
    check(gpGame->GetHero(eHeroRion)->GetNecromancyFactor(false) == 0.0f,
          "disable Necromancy for one hero");
    Era::store(Era::DisableNecromancy, eHeroRion, 0);
    check(gpGame->GetHero(eHeroRion)->GetNecromancyFactor(true) == 0.5f,
          "restore Necromancy with no skill loss");

    hero* student = gpGame->GetHero(eHeroCuthbert);
    student->clear_spellbook();
    long gold = 124;
    check(student->equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook) &&
          student->equip_artifact(type_artifact(eSpellMagicBolt), eArtifactSlotMisc1),
          "equip a spellbook and scroll");
    check(!Era::studySpell(student, eSpellMagicBolt, gold, 125) && gold == 124 &&
          student->get_artifact(eArtifactSlotMisc1).type == eArtifactSpellScroll &&
          !student->is_in_spellbook(eSpellMagicBolt), "insufficient funds preserve the scroll");
    gold++;
    check(Era::studySpell(student, eSpellMagicBolt, gold, 125) && !gold &&
          student->get_artifact(eArtifactSlotMisc1).type == eArtifactNone &&
          student->is_in_spellbook(eSpellMagicBolt) && student->SpellIsAvailable(eSpellMagicBolt),
          "consume an equipped scroll and learn the spell");
    check(!Era::studySpell(student, eSpellMagicBolt, gold, 0), "cannot learn the same spell twice");
}

static void checkBattleRules(bool data)
{
    check(Era::fortune(-30) == -12 && Era::fortune(23) == 23 && Era::fortune(25) == 24,
          "extended luck and morale bounds");
    check(Era::captureMachines(), "war machine capture");
    if (!data)
        return;

    army attacker, defender;
    attacker.armyType = eCreatureHeavyCrossbowman;
    defender.armyType = eCreatureBattleDwarf;
    const TCreatureTypeTraits& marksman = akCreatureTypeTraits[eCreatureHeavyCrossbowman];
    check(!(marksman.attributes & creatureTwoAttacks) && marksman.damageHighBound == 5 &&
          !strcmp(akCreatureTypeTraits[eCreatureLightCrossbowman].m_name, "Crossbowman"),
          "marksman trades its second shot for penetration");
    check(Era::armor(&defender,&attacker,25,true) == 12 && Era::armor(&defender,&attacker,25,false) == 18,
          "before-action penalty and the defense query both affect ranged attacks");
    attacker.armyType = eCreatureLightCrossbowman;
    check(Era::armor(&defender,&attacker,25,true) == 21, "crossbow ignores a tenth at both stages");
    memset(attacker.spellInfluence, 0, sizeof(attacker.spellInfluence));
    memset(defender.spellInfluence, 0, sizeof(defender.spellInfluence));
    attacker.armyType = eCreatureBoar;
    attacker.numTroops = attacker.origNumTroops = 20;
    attacker.residualDamage = 0;
    attacker.sMonInfo = akCreatureTypeTraits[attacker.armyType];
    attacker.group = COMBAT_ATTACKER;
    attacker.index = 0;
    defender.armyType = eCreatureBattleDwarf;
    defender.numTroops = defender.origNumTroops = 2;
    defender.residualDamage = 0;
    defender.sMonInfo = akCreatureTypeTraits[defender.armyType];
    defender.eraReinforced = false;
    int defense = defender.sMonInfo.defenseSkill;
    Era::afterHit(&attacker, &defender, false, 40, false);
    check(defender.Is(creatureDone) && !defender.retaliationCount, "certain boar stun");
    check(defender.sMonInfo.defenseSkill == defense + 2, "dwarf gains defense");
    Era::afterHit(&attacker, &defender, false, 40, false);
    check(defender.sMonInfo.defenseSkill == defense + 2, "reinforce at most once per round");

    attacker.armyType = eCreatureZombieLord;
    attacker.numTroops = 3;
    attacker.origNumTroops = 5;
    attacker.sMonInfo = akCreatureTypeTraits[attacker.armyType];
    attacker.sMonInfo.hitPoints = 20;
    attacker.residualDamage = 2;
    defender.numTroops = 2;
    defender.sMonInfo.hitPoints = 11;
    bool devour = false;
    Era::physicalDamage(&attacker, &defender, 22, false, false, &devour);
    check(devour, "lethal attack consumes living defender");
    defender.numTroops = 0;
    Era::afterHit(&attacker, &defender, false, 22, devour);
    check(attacker.numTroops == 4 && attacker.residualDamage == 0,
          "devour reconstructs full creatures without an extra one");
    Era::afterHit(&attacker, &defender, false, 500, true);
    check(attacker.numTroops == 5 && !attacker.residualDamage, "devour caps at starting strength");

    attacker.armyType = eCreatureRogue;
    attacker.sMonInfo = akCreatureTypeTraits[attacker.armyType];
    attacker.sMonInfo.attributes |= creatureDone;
    Era::afterMelee(&attacker, &defender);
    check(!attacker.Is(creatureDone) && attacker.Is(creatureMorale) && attacker.Is(creatureNoMorale),
          "cutthroats receive a bonus action");
    attacker.sMonInfo.attributes |= creatureDone;
    Era::afterMelee(&attacker, &defender);
    check(attacker.Is(creatureDone), "no infinite cutthroat turns");

    hero* leader = gpGame->GetHero(eHeroLordHaart);
    leader->heroArmy.Initialize();
    leader->heroArmy.Add(eCreatureRogue, 100, -1);
    leader->heroArmy.Add(eCreatureWight, 100, -1);
    leader->SSLevel[eSecSkillLeadership] = eMasteryExpert;
    Era::growArmy(leader, 1);
    Era::growArmy(leader, 2);
    check(leader->heroArmy.numTroops[0] == 106 && leader->heroArmy.numTroops[1] == 100,
          "weekly leadership growth for living recruits");
}

static void checkSpecialActions()
{
    army a, b;
    memset(a.spellInfluence, 0, sizeof(a.spellInfluence));
    memset(b.spellInfluence, 0, sizeof(b.spellInfluence));
    a.gridIndex = 95;
    a.eraAlternate = a.eraManeuver = false;
    a.armyType = eCreatureGrandElf;
    a.sMonInfo = akCreatureTypeTraits[a.armyType];
    a.group = COMBAT_ATTACKER;
    a.facing = FACING_LEFT;
    a.index = a.residualDamage = 0;
    a.numTroops = a.origNumTroops = 5;
    check(Era::maneuver(&a, 96, true) && !Era::maneuver(&a, 97, true) &&
          !Era::maneuver(&a, 96, false), "Grand Maneuver is one hex and human only");
    a.eraManeuver = true;
    check(!Era::maneuver(&a, 96, true), "no repeated extra movement");
    b.armyType = eCreatureHalfling;
    b.group = COMBAT_DEFENDER;
    b.facing = FACING_LEFT;
    b.index = b.residualDamage = 0;
    b.gridIndex = 97;
    b.sMonInfo = akCreatureTypeTraits[b.armyType];
    b.numTroops = b.origNumTroops = 50;
    b.spellInfluence[eSpellBlind] = 1;
    check(Era::physicalDamage(&a, &b, 20, true, false, NULL) == 20 &&
          !Era::physicalDamage(&a, &b, 20, true, false, NULL, true) &&
          Era::avoidSpell(&b, true) && !Era::avoidSpell(&b, false), "indirect damage evasion");
    b.spellInfluence[eSpellBlind] = 0;
    a.armyType = eCreatureBronzeGorgon;
    a.sMonInfo = akCreatureTypeTraits[a.armyType];
    std::string hint;
    check(!Era::stackAction(&a, &b, false, false, &hint) && Era::toggleMode(&a) &&
          Era::stackAction(&a, &b, false, false, &hint) && !hint.empty() && b.numTroops == 50,
          "ranged stare previews without damage");
    check(Era::stackAction(&a, &b, false, true, NULL) && b.numTroops == 32,
          "five Mighty Gorgons take eighteen tier-one units");
    a.armyType = eCreatureArchDevil;
    a.sMonInfo = akCreatureTypeTraits[a.armyType];
    a.numTroops = 3;
    b.group = a.group;
    b.numTroops = a.sMonInfo.hitPoints / b.sMonInfo.hitPoints + 1;
    int hp = a.sMonInfo.hitPoints;
    int total = 3 * hp + b.numTroops * b.sMonInfo.hitPoints;
    int casts = a.sMonInfo.m_numSpells;
    check(Era::stackAction(&a, &b, true, true, NULL) && b.Is(creatureSacrificed) &&
          !b.numTroops && a.numTroops * hp - a.residualDamage == total &&
          a.sMonInfo.m_numSpells == casts - 1, "sacrifice conserves hit points and uses one charge");
    hero* worker = gpGame->GetHero(eHeroRion);
    worker->playerOwner = 5;
    worker->SSLevel[eSecSkillSiegeBallistics] = eMasteryNone;
    worker->SSLevel[eSecSkillFirstAid] = eMasteryNone;
    worker->SSLevel[eSecSkillBattlefieldBallistics] = eMasteryBasic;
    worker->currMobility = 1000;
    check(worker->equip_artifact(eArtifactBallista, eArtifactSlotWarMachine1), "deploy ballista");
    int machines = Era::machines(worker);
    worker->DestroySiegeWeaponArtifact(eCreatureBallista);
    int fee = akCreatureTypeTraits[eCreatureBallista].cost[GOLD] * 180 / 100;
    long gold = gpGame->player[5].resources[GOLD];
    gpGame->player[5].resources[GOLD] = fee;
    check(!worker->IsWieldingArtifact(eArtifactBallista) && (machines & 1), "combat loses the deployed weapon");
    Era::repair(worker, machines, false);
    check(worker->IsWieldingArtifact(eArtifactBallista), "restore the original machine slot");
    check(worker->currMobility == 640, "repair time includes Rion's specialty");
    check(gpGame->player[5].resources[GOLD] == 0, "repair cost includes specialty at exact gold");
    worker->remove_artifact(eArtifactBallista);
    worker->playerOwner = -1;
    gpGame->player[5].resources[GOLD] = gold;
}

static void checkMagic()
{
    hero* caster = gpGame->GetHero(eHeroCiele);
    hero* target = gpGame->GetHero(eHeroThorgrim);
    caster->id = eHeroCiele;
    target->id = eHeroThorgrim;
    memset(caster->SSLevel, 0, sizeof(caster->SSLevel));
    memset(target->SSLevel, 0, sizeof(target->SSLevel));
    caster->SetPrimarySkill(ePriSkillPower, 7);
    caster->Level = 10;
    caster->mana = 101;
    caster->SSLevel[eSecSkillSchoolOfEarthMagic] = eMasteryExpert;
    target->Level = 0;
    target->SSLevel[eSecSkillMagicResistance] = eMasteryExpert;
    target->SSLevel[eSecSkillEagleEye] = eMasteryAdvanced;
    check(!Era::canLearnInBattle(), "Elemental Suppression replaces Eagle Eye");
    check(Era::manaArrow(caster, true, false) == 984 && caster->mana == 101,
          "AI arrow proposal uses specialist and full mana before charging");
    check(!Era::manaArrow(caster, false, false), "no invisible human prompt");
    Era::suppressMagic(caster, target);
    check(caster->get_spell_level(eSpellMagicBolt, MAGIC_TERRAIN_INVALID) == eMasteryBasic &&
          caster->get_spell_level(eSpellMagicBolt, MAGIC_TERRAIN_MAGIC_PLAINS) == eMasteryExpert &&
          caster->SSLevel[eSecSkillSchoolOfEarthMagic] == eMasteryExpert, "temporary school suppression");
    check(Era::manaArrow(caster, true, true) == 681, "suppression affects arrow");
    Era::suppressMagic(NULL, NULL);
    check(caster->get_spell_level(eSpellMagicBolt, MAGIC_TERRAIN_INVALID) == eMasteryExpert,
          "mastery restored on return to adventure map");
    check(target->GetMagicResistanceFactor() > 0.849f && target->GetMagicResistanceFactor() < 0.851f,
          "Expert Resistance is fifteen percent before the distinct damage adjustment");
    bool critical;
    check(Era::magicDamage(NULL, target, eSpellIceRay, 120, 45, &critical) == 21 && !critical,
          "specialist resistance stacks with existing protection");
    check(!Era::Cast::active(eSpellMagicBolt), "no critical roll in previews");
    {
        Era::Cast scope(caster, eSpellMagicBolt);
        check(Era::Cast::active(eSpellMagicBolt) && Era::Cast::source() == caster, "casting hero scope");
    }
    check(!Era::Cast::active(eSpellMagicBolt), "spell resolution ends");
}

static void checkTraining()
{
    hero* who = gpGame->GetHero(eHeroAlagar);
    who->initialize(eHeroAlagar);
    who->Level = 1;
    who->hero_class = eClassElementalist;
    who->playerOwner = 0;
    who->experience = 0;
    who->currMobility = 1999;
    who->SetPrimarySkill(ePriSkillAttack, 2);
    who->SetPrimarySkill(ePriSkillKnowledge, 12);
    memset(who->SSLevel, 0, sizeof(who->SSLevel));
    who->SSLevel[eSecSkillMagicScholar] = eMasteryBasic;
    gpGame->sSetup.difficulty = 4;
    gpGame->sMapHeader.m_maxHeroLevel = 0;
    check(Era::levelUp(who, 0) && Era::read(Era::PrimaryCredit, who->id) == 125,
          "Scholar banks fractional primary skill points");
    check(Era::read(Era::ScholarPool, who->id) == 25, "Scholar accrues experience separately");
    hero* peer = gpGame->GetHero(eHeroRion);
    peer->Level = 1;
    peer->experience = 0;
    peer->currMobility = 8;
    peer->SSLevel[eSecSkillMagicScholar] = eMasteryAdvanced;
    Era::store(Era::ScholarPool, peer->id, 12);
    peer->playerOwner = 5;
    Era::heroMeeting(who, peer, false);
    check(peer->experience == 0 && peer->currMobility == 8, "allies cannot spend another owner's credit");
    peer->playerOwner = 0;
    Era::heroMeeting(who, peer, false);
    check(peer->experience == 16 && !peer->currMobility && who->currMobility == 1991 &&
          Era::read(Era::ScholarPool, who->id) == 9 && Era::read(Era::ScholarPool, peer->id) == 12,
          "first lesson is limited by the slower hero");
    peer->currMobility = 30;
    Era::heroMeeting(who, peer, false);
    check(peer->experience == 25 && who->experience == 12 && peer->currMobility == 23 &&
          !Era::read(Era::ScholarPool, peer->id), "both directions use remaining movement");
    peer->playerOwner = -1;
    who->currMobility = 1999;
    who->experience = 0;
    check(!Era::spendPrimary(who, 0, 2) && Era::spendPrimary(who, 0, 1) &&
          who->GetPrimarySkill(0) == 3 && Era::read(Era::PrimaryCredit, who->id) == 25,
          "primary spending rejects overdrafts and preserves remainder");
    check(!Era::studyMovement(who, false, 2), "no outdoor study without Learning");
    check(Era::studyMovement(who, true, 2) && who->experience == 95 && !who->currMobility,
          "town education spends whole hundreds of movement");
    who->currMobility = 490;
    who->SSLevel[eSecSkillLearning] = eMasteryExpert;
    check(!Era::studyMovement(who, true, 1) && Era::studyMovement(who, false, 2) &&
          who->experience == 215, "learning after last-opponent check");
    who->mana = 0;
    check(Era::manaRate(who, 0, false) == 3 && Era::manaWell(who) == 24,
          "fractional outdoor recovery and well");
    who->SSLevel[eSecSkillMysticism] = eMasteryBasic;
    check(Era::manaRate(who, 2, false) == 72 && Era::manaRate(who, 5, false) == 120,
          "guild recovery scales and caps");
    who->mana = 241;
    check(Era::manaWell(who) == 241, "well preserves excess mana");
    who->playerOwner = 5;
    check(Era::manaRate(who, 0, false) == 21, "AI difficulty mana bonus");
    who->SetPrimarySkill(ePriSkillPower, 5);
    check(!Era::levelUp(who, 1) && who->GetPrimarySkill(2) + who->GetPrimarySkill(3) == 18,
          "Impossible AI gets the class draw in addition to the normal roll");
    check(akArtifactTraits[eArtifactMysticOrbOfMana].m_class == ArtifactClassMinor &&
          akArtifactTraits[eArtifactMysticOrbOfMana].m_cost == 3000, "orb of mana price and rarity");
    Era::carryHero(who->id);
    Era::store(Era::PrimaryCredit, eHeroRion, 100);
    {
        TGzFile save("state-test.gz", "wb6");
        check(Era::saveState(&save), "save campaign hero balances");
    }
    Era::clearState();
    {
        TGzFile save("state-test.gz", "rb");
        check(Era::loadState(&save), "read campaign hero balances");
    }
    Era::clearMapState();
    Era::transferHero(who->id);
    Era::transferHero(eHeroRion);
    check(Era::read(Era::PrimaryCredit, who->id) == 25 &&
          Era::read(Era::PrimaryCredit, eHeroRion) == 0,
          "only campaign crossover heroes keep unspent credits");
}

static void checkMovement()
{
    check(Era::terrainCost(0, 0, 100) == 130 && Era::terrainCost(3, 1, 125) == 140 &&
          Era::terrainCost(10, 3, 75) == 80, "terrain, mastery and road costs");
    check(Era::seaMovement(2, 3000, 1500) == 1800, "twenty percent of the original sea bonus");
    hero* sailor = gpGame->GetHero(eHeroCuthbert);
    sailor->id = eHeroCuthbert;
    sailor->currMobility = 600;
    sailor->numSSs = 0;
    memset(sailor->SSLevel, 0, sizeof(sailor->SSLevel));
    memset(sailor->SSOrder, 0, sizeof(sailor->SSOrder));
    sailor->SetSS(eSecSkillNavigation, eMasteryAdvanced);
    sailor->SetSS(eSecSkillLogistics, eMasteryAdvanced);
    check(Era::board(sailor) == 300, "specialist boarding discount");
    gpGame->m_ssDisabled[eSecSkillNavigation] = false;
    Era::waterRules(1000, 150);
    check(!gpGame->m_ssDisabled[eSecSkillNavigation], "fifteen percent is a sailing map");
    Era::waterRules(1000, 149);
    Era::landSkills(sailor);
    check(gpGame->m_ssDisabled[eSecSkillNavigation] &&
          gpGame->artifactAllocInfo[eArtifactSeaCaptainsHat] &&
          gpGame->m_spellDisabledInfo[eSpellWaterWalk], "dry map generation exclusions");
    check(sailor->SSLevel[eSecSkillLogistics] == eMasteryExpert &&
          sailor->SSLevel[eSecSkillNavigation] == 0 && sailor->numSSs == 1 &&
          akHeroSpecificAbilities[sailor->id].m_skill == eSecSkillLogistics,
          "merge land skills, order and specialty");
}

static bool modFile(const char* mod, const char* name)
{
    std::string file = std::string("Tables\\") + name;
    if (GetFileAttributesA(file.c_str()) != (DWORD)-1)
        return true;
    file = std::string("Mods\\") + mod + "\\Data\\" + name;
    if (GetFileAttributesA(file.c_str()) != (DWORD)-1)
        return true;
    const char* root = ResourceManager::ExpansionDirectory();
    return root && GetFileAttributesA((std::string(root) + "\\" + file).c_str()) != (DWORD)-1;
}

static void checkEquipment()
{
    hero* who = gpGame->GetHero(eHeroSanya);
    who->id = eHeroSanya;
    who->playerOwner = 0;
    int i;
    for (i = 0; i < kNumPrimarySkills; ++i)
        who->SetPrimarySkill(i, 1);
    check(who->add_to_backpack(eArtifactBootsOfSpeed, -1) &&
          who->add_to_backpack(eArtifactBootsOfSpeed, -1) &&
          who->add_to_backpack(eArtifactEquestriansGloves, -1) &&
          who->add_to_backpack(eArtifactAdmiralsHat, -1) &&
          who->add_to_backpack(eArtifactNecklaceOfOceanGuidance, -1),
          "backpack travel items");
    check(Era::packMobility(who, false) == 900 && Era::packMobility(who, true) == 1500,
          "backpack movement does not double-count matching items");
    check(who->equip_artifact(eArtifactBootsOfSpeed, eArtifactSlotFeet) &&
          Era::packMobility(who, false) == 300, "worn boots override backpack copy");
    who->add_to_backpack(eArtifactEndlessBagOfGold, -1);
    who->add_to_backpack(eArtifactEndlessBagOfGold, -1);
    playerData& p = gpGame->player[0];
    int count = p.numHeroes;
    THeroID first = p.heroes[0];
    p.numHeroes = 1;
    p.heroes[0] = who->id;
    check(p.NumOfGivenArtifact(eArtifactEndlessBagOfGold) == 2, "backpack income stacks");
    p.numHeroes = count;
    p.heroes[0] = first;

    int combo = akArtifactTraits[eArtifactSwordOfHellfire].m_targetCombo;
    if (!modFile("WoG","hmm35wog.pac")) {
        check(combo == -1, "Buckler unavailable without WoG assets");
        return;
    }
    check(combo == kNumStockCombinations && !strcmp(akArtifactTraits[eArtifactBlankShield].m_name,
          "Buckler of Beelzebub"), "optional shield recipe and name");
    if (combo < 0)
        return;
    check(who->equip_artifact(eArtifactSwordOfHellfire, eArtifactSlotRightHand) &&
          who->equip_artifact(eArtifactShieldOfTheDamned, eArtifactSlotLeftHand) &&
          who->equip_artifact(eArtifactHellstormHelmet, eArtifactSlotHead) &&
          who->equip_artifact(eArtifactBreastplateOfBrimstone, eArtifactSlotTorso),
          "equip recipe components");
    int before[kNumPrimarySkills];
    for (i = 0; i < kNumPrimarySkills; ++i)
        before[i] = who->GetPrimarySkill(i);
    if (!who->hasCombinationArtifactComponents(combo)) {
        check(false, "find all components");
        return;
    }
    check(who->assembleCombinationArtifact(combo, -1) &&
          who->get_artifact(eArtifactSlotLeftHand).type == eArtifactBlankShield &&
          who->SpellIsAvailable(eSpellDimensionWalk) && Era::freeAttack(who),
          "assemble, spell and free attack");
    if (who->get_artifact(eArtifactSlotLeftHand).type != eArtifactBlankShield)
        return;
    for (i = 0; i < kNumPrimarySkills; ++i)
        check(who->GetPrimarySkill(i) == before[i] + 2, "Buckler adds two beyond components");
    who->disassembleCombinationArtifact(eArtifactSlotLeftHand);
    check(who->hasCombinationArtifactComponents(combo) && !who->SpellIsAvailable(eSpellDimensionWalk)
          && !Era::freeAttack(who) && who->GetPrimarySkill(0) == before[0],
          "restore components and remove Buckler effects");
}

static void loadEmptySurface()
{
    // One surface of dirt, no templates, no objects, no timed events.
    MAP_WIDTH = MAP_HEIGHT = 36;
    {
        static char map[36 * 36 * 7 + 3 * sizeof(int)];
        TGzFile file("surface-test.gz", "wb6");
        file.write(map, sizeof(map));
    }
    {
        TGzFile file("surface-test.gz", "rb");
        check(gpGame->worldMap.Read(&file, 36, false, game::MapVersion) == 0,
              "load headless scenario surface");
    }
}

static void checkEconomy()
{
    gpGame->townPool.resize(2);
    town& home = gpGame->townPool[0];
    town& second = gpGame->townPool[1];
    home.id = 0;
    second.id = 1;
    home.playerOwner = second.playerOwner = 5;
    home.set_mask(bitNumber[HALL_TOWN_ID]);
    second.set_mask(bitNumber[HALL_CAPITOL_ID]);
    playerData& p = gpGame->player[5];
    p.numTowns = 2;
    p.towns[0] = 0;
    p.towns[1] = 1;
    hero* worker = gpGame->GetHero(eHeroLoynis);
    worker->initialize(eHeroLoynis);
    worker->experience = 0;
    worker->playerOwner = 5;
    worker->SSLevel[eSecSkillEstates] = eMasteryAdvanced;
    p.numHeroes = 1;
    p.heroes[0] = eHeroLoynis;
    check(worker->GetEstatesBonus() == 10,
          "Advanced Estates keeps the WoG level bonus when Economy removes flat income");
    check(home.get_gold_income(false) == 1100,
          "Advanced Estates adds ten percent to town income");
    home.get_army().Initialize();
    home.get_army().Add(eCreaturePeasant, 100, 0);
    int daily = akCreatureTypeTraits[eCreaturePeasant].baseFightValue * 10;
    check(Era::hireWorkers(home, 0, false) && !home.get_army().HasCreatures() &&
          !Era::hireWorkers(home, 0, false) && Era::read(Era::Peons, 0) == daily,
          "move a stack to permanent work once");
    check(home.get_gold_income(false) == (1000 + daily) * 110 / 100, "Economy includes peons");

    gpGame->sSetup.difficulty = 2;
    gpGame->sMapHeader.teamInfo[5] = 1;
    gpGame->sMapHeader.teamInfo[0] = 0;
    long oldGold = p.resources[GOLD];
    long playerGold = gpGame->player[0].resources[GOLD];
    p.resources[GOLD] = 1001;
    Era::store(Era::Mithril, 5, 100);
    Era::treasury(home, 0, false);
    check(p.resources[GOLD] == 811 && gpGame->player[0].resources[GOLD] == playerGold + 190 &&
          Era::read(Era::Mithril, 5) == 81 && Era::read(Era::Mithril, 0) == 19,
          "capture transfers a truncated share of gold and mithril");
    check(home.get_gold_income(false) == (1000 + daily) * 110 / 100, "workforce belongs to town");
    gpGame->sMapHeader.teamInfo[0] = 1;
    Era::treasury(home, 0, false);
    check(p.resources[GOLD] == 811, "no allied treasury transfer");
    p.resources[GOLD] = oldGold;
    gpGame->player[0].resources[GOLD] = playerGold;
    gpGame->sMapHeader.teamInfo[0] = 0;
    p.numHeroes = p.numTowns = 0;
    gpGame->townPool.clear();

    loadEmptySurface();
    gpGame->minePool.resize(1);
    mine& resource = gpGame->minePool[0];
    resource.mapX = 12;
    resource.mapY = 13;
    resource.mapZ = 0;
    resource.type = GOLD;
    resource.playerOwner = -1;
    NewmapCell* cell = gpGame->worldMap.cell(12, 13, 0);
    cell->type = MINE;
    cell->Passable = true;
    Era::store(Era::MineDays, 0, 2);
    Era::drainMines();
    check(Era::read(Era::MineDays, 0) == 2, "unowned mine retains capacity");
    resource.playerOwner = 5;
    Era::drainMines();
    check(Era::read(Era::MineDays, 0) == 1 && resource.playerOwner == 5, "one production day remains");
    Era::drainMines();
    check(Era::depleted(0) && !cell->Passable && resource.playerOwner == -1, "mine closed at exhaustion");
    gpGame->minePool.clear();
    gpGame->townPool.resize(2);
    town& city = gpGame->townPool[0];
    city.mapX = 12;
    city.mapY = 13;
    city.mapZ = 0;
    city.id = 0;
    city.playerOwner = 0;
    gpGame->townPool[1].id = 1;
    gpGame->townPool[1].playerOwner = -1;
    Era::focusAI();
    check(Era::searchDistance() == 64000 && Era::aiTownValue(5, 0) == 5000000 &&
          Era::aiTownValue(5, 1) == 500000, "AI focuses neutral and enemy towns");
    check((*GetMapExtraPtr(12, 13, 0) & (1 << 5)) != 0,
          "AI sees the targeted town");
    city.playerOwner = 5;
    city.set_mask(bitNumber[CASTLE_CITADEL_ID] | bitNumber[DWELLING_0_ID]);
    memset(city.population, 0, sizeof(city.population));
    city.population[0] = 100;
    int cap = akCreatureTypeTraits[eCreaturePikeman].growthRate * 3 / 2 * 3;
    int surplus = (100 - cap) * akCreatureTypeTraits[eCreaturePikeman].baseFightValue / 50 / 3;
    Era::capTown(city);
    Era::capTown(city);
    check(city.population[0] == cap && Era::read(Era::Peons, 0) == daily + surplus,
          "city cap converts excess AI recruits to peons only once");
    gpGame->townPool.clear();
    hero* lone = gpGame->GetHero(eHeroHester);
    lone->id = eHeroHester;
    lone->playerOwner = 0;
    lone->flags = 0;
    lone->heroArmy.Initialize();
    memset(lone->SSLevel, 0, sizeof(lone->SSLevel));
    check(lone->GetMobility(false) == move_constants.m_land[3] &&
          lone->GetMobility(true) == move_constants.m_sea[0],
          "heroes without armies take a land movement penalty only");
}

static void checkMonsters()
{
    hero* who = gpGame->GetHero(eHeroRion);
    who->playerOwner = 5;
    who->SSLevel[eSecSkillDiplomacy] = eMasteryAdvanced;
    check(Era::disposition(who, 0) == 0 && Era::disposition(who, 2) == 10,
          "Bargaining preserves always-join and blocks other offers");
    int prices[NUM_RESOURCES];
    int full = akCreatureTypeTraits[eCreatureArchangel].cost[GOLD];
    {
        Era::Recruitment visit(who);
        GetMonsterCost(eCreatureArchangel, prices);
        check(prices[GOLD] == full * 8 / 10 &&
              prices[GEMS] == akCreatureTypeTraits[eCreatureArchangel].cost[GEMS],
              "only the gold component of external recruitment is discounted");
    }
    GetMonsterCost(eCreatureArchangel, prices);
    check(prices[GOLD] == full, "town price restored after leaving a dwelling");
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreaturePeasant, 5, 1);
    who->heroArmy.Add(eCreatureHalfling, 15, 2);
    who->heroArmy.Add(eCreatureLightCrossbowman, 3, 5);
    check(Era::exchange(who, 78, false) && who->heroArmy.armies[1] == eCreatureRogue &&
          who->heroArmy.numTroops[1] == 6 && who->heroArmy.armies[2] == eCreatureNone &&
          who->heroArmy.numTroops[5] == 3, "exchange includes every eligible source");
    check(!Era::exchange(who, 78, false), "exchange consumes its inputs once");
    int percent = -1;
    Era::UpgradeVisit shop = { "Archers", {eCreatureHeavyCrossbowman, -1, -1, -1} };
    gpGame->sSetup.difficulty = 4;
    check(shop.target(who, eCreatureLightCrossbowman, true, percent) == eCreatureHeavyCrossbowman &&
          percent == 110 && shop.target(who, eCreaturePikeman, true, percent) == eCreatureNone,
          "external upgrades use the offered creatures and additive discounts");
    check(shop.offer(who, false) && who->heroArmy.armies[5] == eCreatureHeavyCrossbowman &&
          who->heroArmy.numTroops[5] == 3 && !shop.offer(who, false), "free AI upgrade, once per stack");
    who->hero_class = eClassCleric;
    who->SSLevel[eSecSkillFirstAid] = eMasteryBasic;
    strcpy(gpGame->sSetup.m_path, "Maps");
    Era::prepareArmy(who, false);
    check(who->heroArmy.armies[1] == eCreatureRogue && !who->IsWieldingArtifact(eArtifactFirstAidTent),
          "starting army respects the author's setup");
    strcpy(gpGame->sSetup.m_path, "Random_Maps");
    Era::prepareArmy(who, false);
    check(who->heroArmy.armies[0] == eCreaturePikeman &&
          who->heroArmy.numTroops[1] > 0 && who->heroArmy.numTroops[2] > 0 &&
          who->heroArmy.armies[5] == eCreatureHeavyCrossbowman &&
          who->IsWieldingArtifact(eArtifactFirstAidTent), "balanced army retains slot six and grants first aid");
    who->remove_artifact(eArtifactFirstAidTent);
    who->playerOwner = -1;
    who->mapX = 0;
    Era::returnToTavern(who);
    who->heroArmy.Initialize();
    Era::prepareArmy(who, true);
    check(!who->heroArmy.HasCreatures(), "no immediate refill for a fleeing hero");
    strcpy(gpGame->sSetup.m_path, "Maps");
    who->playerOwner = 5;

    type_point point(1, 1, 0);
    NewmapCell* cell = gpGame->worldMap.cell(1, 1, 0);
    cell->type = MONSTER;
    cell->extraInfo = 0;
    cell->objectIndex = eCreatureGoldGolem;
    cell->monster_info.qty = 4;
    long& gold = gpGame->player[5].resources[GOLD];
    long original = gold;
    int reward = akCreatureTypeTraits[eCreatureGoldGolem].cost[GOLD] * 4 / 10;
    who->currMobility = 500;
    Era::encounter(who, cell, point, 4, Era::Won, false);
    check(gold == original && who->currMobility == 500, "AI keeps a full 500 movement");
    who->currMobility = 499;
    Era::encounter(who, cell, point, 4, Era::Joined, false);
    check(gold == original && who->currMobility == 499, "no resource drops on joining");
    Era::encounter(who, cell, point, 4, Era::Won, false);
    check(gold == original + reward && who->currMobility == 0, "AI collects when below 500");
    Era::encounter(who, cell, point, 4, Era::Released, false);
    check(gold == original + reward + reward / 2, "fleeing monsters retain half");
    gold = original;
    Era::store(Era::MonsterLoot, Era::tile(point), eArtifactDiplomatsRing + 1);
    Era::encounter(who, cell, point, 4, Era::Won, false);
    check(gold == original && !Era::read(Era::MonsterLoot, Era::tile(point)) &&
          who->HasArtifact(eArtifactDiplomatsRing), "artifact replaces resource drop and clears marker");
    who->remove_artifact(eArtifactDiplomatsRing);
    who->heroArmy.Initialize();
    who->SSLevel[eSecSkillDiplomacy] = eMasteryNone;
    who->playerOwner = -1;
    cell->type = NOTHING;
}

static void checkSites()
{
    NewfullMap& map = gpGame->worldMap;
    NewmapCell* cell = map.cell(4, 4, 0);
    cell->type = MYSTICAL_GARDEN;
    cell->is_trigger = true;
    cell->object_type_index = 9;
    cell->extraInfo = 0;
    cell->SetGarden(0, GOLD);
    long& gold = gpGame->player[5].resources[GOLD];
    long& gems = gpGame->player[5].resources[GEMS];
    long initial = gold, startGems = gems;
    check(Era::harvest(cell, 5, false) && gold == initial + 500 && !cell->GardenIsFull(),
          "garden collection");
    check(Era::harvest(cell, 5, false) && gold == initial + 500, "only one crop each week");
    cell->SetGarden(0, GEMS);
    check(Era::harvest(cell, -1, false) && gems == startGems + 5, "automatic weekly collection");
    gpGame->sMapHeader.teamInfo[5] = 0;
    check(Era::harvest(cell, 0, false) && Era::read(Era::SiteOwner, 9) == 6, "allied claim");
    gpGame->sMapHeader.teamInfo[5] = 1;
    check(Era::harvest(cell, 0, false) && Era::read(Era::SiteOwner, 9) == 1, "transfer on empty week");
    check(!Era::transferOwner(cell,5,0) && !Era::transferOwner(cell,0,0) &&
          Era::transferOwner(cell,0,5) && Era::read(Era::SiteOwner,9)==6,
          "only a garden owner can transfer it");
    check(Era::transferOwner(cell,5,-1) && !Era::read(Era::SiteOwner,9),
          "return a garden to neutral control");
    int teams[8];
    char original[8], teamCount = gpGame->sMapHeader.numTeams;
    int color;
    for (color = 0; color < 8; ++color) {
        original[color] = gpGame->sMapHeader.teamInfo[color];
        teams[color] = gpGame->playerDead[color] ? -1 : 0;
    }
    check(!Era::setTeams(teams,2), "empty coalition rejected");
    teams[0] = 1;
    // Guard both sides of the 36 x 36 surface while testing unplaced heroes.
    static unsigned short layers[3][36*36];
    unsigned short* surface=mapExtra;
    mapExtra=layers[1];
    gpGame->SetVisibility(1,1,-1,0,3,false);
    gpGame->SetVisibility(1,1,1,0,3,false);
    mapExtra=surface;
    check(!layers[0][37] && !layers[2][37],"off-map heroes reveal no tiles");
    check(Era::setTeams(teams,2) && gpGame->sMapHeader.numTeams == 2 &&
          gpGame->GetTeamMask(0) == 1 && gpGame->GetTeam(5) == 0,
          "replace default teams without dead allies");
    for (color = 0; color < 8; ++color)
        gpGame->sMapHeader.teamInfo[color] = original[color];
    gpGame->sMapHeader.numTeams = teamCount;
    gold = initial;
    gems = startGems;
    cell->is_trigger = false;
    cell->type = NOTHING;

    // The mask loader discards triggers without the image archive.
    // Give the real templates two different entrance offsets here.
    map.read_base_types();
    check(Era::hasTemplate(OBELISK, 0) && Era::hasTemplate(SCHOLAR, 0), "installed object templates");
    if (!Era::hasTemplate(OBELISK, 0) || !Era::hasTemplate(SCHOLAR, 0))
        return;
    int type = map.ObjectTypes.size();
    CSprite blank("site", RType_advobj, 64, 64);
    const TAdventureObjectType kinds[] = { OBELISK, SCHOLAR, CARTOGRAPHER, COVER_OF_DARKNESS };
    for (int i = 0; i < 4; ++i) {
        CObjectType& shape = *map.get_type(kinds[i], 0);
        shape.Width = shape.Height = 2;
        unsigned trigger = CObjectType::_getBitPos(i % 2, 0);
        shape.PlacementMask.set(trigger);
        shape.PassableMask.reset(trigger);
        shape.TriggerMask.reset();
        shape.TriggerMask.set(trigger);
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(&blank);
    }
    map.set_base_type_ids();
    int id = map.Objects.size();
    map.Objects.push_back(CObject(21, 22, 0, type, 0));
    map.PlaceObject(id, true);
    type_point visit = map.Objects[id].get_trigger();
    if (visit.x < 0 || visit.y < 0) {
        map.Sprites.clear();
        check(false, "valid trigger");
        return;
    }
    cell = map.cell(visit.x, visit.y, 0);
    check(cell->is_trigger && cell->type == OBELISK, "placed obelisk");
    Era::seedSite(cell, visit);
    check(cell->type == SCHOLAR && cell->object_type_index == id &&
          map.Objects[id].get_trigger().x == visit.x && map.Objects[id].get_trigger().y == visit.y,
          "replace object, preserve trigger and ID");
    int shop = map.Objects.size();
    map.Objects.push_back(CObject(13, 14, 0, type + 2, 0));
    map.PlaceObject(shop, true);
    type_point center = map.Objects[shop].get_trigger();
    NewmapCell* oldSite = map.cell(center.x, center.y, 0);
    Era::seedSite(oldSite, center);
    check(oldSite->type == COVER_OF_DARKNESS && map.Objects[shop].get_trigger() == center,
          "replace cartographer at the same entrance");
    if (Era::hasTemplate(MONSTER,0)) {
        CObjectType& shape = *map.get_type(MONSTER,0);
        shape.Width = shape.Height = 1;
        unsigned trigger = CObjectType::_getBitPos(0,0);
        shape.PlacementMask.set(trigger);
        shape.PassableMask.reset(trigger);
        shape.TriggerMask.reset();
        shape.TriggerMask.set(trigger);
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(&blank);
        map.set_base_type_ids();
        hero* enemy = gpGame->GetHero(eHeroKyrre);
        hero saved = *enemy;
        enemy->id = eHeroKyrre;
        enemy->playerOwner = 0;
        enemy->mapX = 12;
        enemy->mapY = 28;
        enemy->mapZ = 0;
        gpGame->sMapHeader.teamInfo[0] = 0;
        gpGame->sMapHeader.teamInfo[5] = 1;
        int day = gpGame->day;
        gpGame->day = 1;
        gold = 100000;
        Era::store(Era::OfferedBand,0,1);
        for (int x=4; x<=12; ++x) {
            NewmapCell* path = map.cell(x,28,0);
            path->type = NOTHING;
            path->is_trigger = false;
            path->Passable = true;
            path->IsBlocked = false;
            path->GroundSet = eTerrainGrass;
        }
        hero employer = *gpGame->GetHero(eHeroLoynis);
        employer.playerOwner = 5;
        bool sent = Era::hireBand(&employer,type_point(5,27,0),0,0,eHeroKyrre);
        int hired = Era::read(Era::WanderingTroops,0)-1;
        check(sent && hired>=0 && gold<100000 && !Era::read(Era::OfferedBand,0),
              "hire a company in the open cell southwest of a guild");
        if (sent && hired>=0) {
            gpGame->day = 2;
            Era::pursueBands(0);
            check(map.Objects[hired].x==4,"a hired company waits until the second day after hire");
            gpGame->day = 3;
            Era::pursueBands(0);
            Era::pursueBands(0);
            check(map.Objects[hired].x==5 && map.cell(4,28,0)->type!=MONSTER,
                  "hunt moves one cell per day and lifts the old footprint");
        }
        *enemy = saved;
        gpGame->day = day;
        gold = initial;
        gpGame->sMapHeader.teamInfo[0] = original[0];
        gpGame->sMapHeader.teamInfo[5] = original[5];
    } else check(false,"monster template available");
    map.Sprites.clear();
    if (cell->type != SCHOLAR)
        return;
    hero* who = gpGame->GetHero(eHeroAlagar);
    who->id = eHeroAlagar;
    who->playerOwner = 5;
    check(Era::scholar(who, cell, false) == Era::StandardLesson, "ordinary scholar for AI");
    check(!Era::freeJoin(who, 1, center) && Era::freeJoin(who, -4, center),
          "no free joining except for compliant monsters");
    Era::store(Era::NeutralOwner, Era::tile(center), 6);
    check(Era::freeJoin(who, 7, center), "placed troops can rejoin their owner");
    Era::store(Era::NeutralOwner, Era::tile(center), 0);
    who->playerOwner = 0;
    who->numSSs = 0;
    memset(who->SSOrder, 0, sizeof(who->SSOrder));
    memset(who->SSLevel, 0, sizeof(who->SSLevel));
    cell->SetScholar(const_scholar_secondary_skill, TPrimarySkill(0), eSecSkillLogistics, eSpellNone);
    long& purse = gpGame->player[0].resources[GOLD];
    initial = purse;
    purse = 499;
    check(Era::scholar(who, cell, false) == Era::Stay && purse == 499 &&
          Era::read(Era::ScholarSeen, id) == 1, "unaffordable lesson remains visible");
    purse = 500;
    check(Era::scholar(who, cell, false) == Era::Learned && !purse &&
          who->SSLevel[eSecSkillLogistics] == eMasteryBasic, "purchase a new skill");
    purse = initial;
    who->playerOwner = -1;
}

static void checkFactions()
{
    int month = gpGame->month, week = gpGame->week, day = gpGame->day;
    gpGame->month = gpGame->week = gpGame->day = 1;
    NewmapCell* source = gpGame->worldMap.cell(8, 8, 0);
    source->type = COVER_OF_DARKNESS;
    source->object_type_index = 25;
    source->is_trigger = true;
    hero* visitor = gpGame->GetHero(eHeroAlagar);
    hero* other = gpGame->GetHero(eHeroHester);
    visitor->playerOwner = 0;
    other->playerOwner = 5;
    check(Era::visitCover(visitor, source, false) && Era::covered(visitor) &&
          Era::visitCover(other, source, false) && !Era::covered(other), "single weekly cover charge");
    gpGame->day = 2;
    check(Era::covered(visitor), "darkness lasts through tomorrow");
    gpGame->day = 3;
    check(!Era::covered(visitor), "darkness expires");
    gpGame->week = 2;
    gpGame->day = 1;
    check(Era::visitCover(other, source, false) && Era::covered(other), "cover regenerated on Monday");
    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    city.mapX = 12;
    city.mapY = 16;
    city.mapZ = 0;
    city.id = 0;
    city.townType = eTownNecropolis;
    city.playerOwner = -1;
    city.occupyingHero = city.garrisonHero = eHeroNone;
    city.set_mask(bitNumber[SPECIAL_BUILDING_ID] | bitNumber[TAVERN_ID]);
    city.get_army().Initialize();
    city.get_army().Add(eCreatureSkeleton, 14, 0);
    Era::startSiege(other, &city);
    check(Era::siegePenalty(other) == -1 && !Era::siegePenalty(visitor) &&
          !gpGame->GrowCoverOfDarkness(), "siege penalty without shroud");
    Era::endSiege(other, visitor);
    check(!Era::siegePenalty(other) && !Era::covered(other), "post-combat cover removed");
    visitor->playerOwner = other->playerOwner = -1;
    source->is_trigger = false;
    source->type = NOTHING;
    type_point destination;
    NewmapCell* square = gpGame->worldMap.cell(14, 19, 0);
    square->Passable = true;
    square->IsBlocked = false;
    square->type = NOTHING;
    square->is_trigger = false;
    check(Era::stageArmy(city, destination) && destination.x == 14 && destination.y == 19,
          "open invasion location");
    square->type = MINE;
    check(!Era::stageArmy(city, destination) || destination.x != 14 || destination.y != 19,
          "invader avoids occupied squares");
    square->type = NOTHING;

    int slot = Era::vacantColor();
    check(slot == 7 && Era::freeTeam() == 7, "select unused player color and team");
    gpGame->minePool.resize(1);
    gpGame->minePool[0].mapX = 10;
    gpGame->minePool[0].mapY = 10;
    gpGame->minePool[0].mapZ = 0;
    gpGame->minePool[0].type = ORE;
    gpGame->minePool[0].playerOwner = -1;
    Era::store(Era::MineDays, 0, 40);
    NewmapCell* gate = gpGame->get_cell(city.get_location());
    gate->type = TOWN;
    gate->is_trigger = true;
    gate->extraInfo = 0;
    hero* lord = gpGame->GetHero(eHeroSirMullich);
    lord->id = eHeroSirMullich;
    lord->playerOwner = -1;
    lord->mapX = lord->mapY = lord->mapZ = -1;
    lord->heroArmy.Initialize();
    lord->heroArmy.Add(eCreaturePikeman, 12, 0);
    gpGame->heroAllocInfo[lord->id] = -1;
    for (int id = eHeroSirMullich + 1; id < kNumHeroes; ++id)
        gpGame->heroAllocInfo[id] = hero::HERO_AVAILABILITY_PRISON;
    hero* hired = Era::neutralLeader(city.get_army(),true,true);
    check(hired && gpGame->playerDead[hired->playerOwner] &&
          hired->heroArmy.get_creature_total(eCreatureSkeleton) == 14 &&
          hired != gpGame->GetHero(hired->id) && gpGame->GetHero(hired->id)->playerOwner == -1,
          "neutral encounter borrows only a copy of the adventurer");
    delete hired;
    check(!Era::neutralLeader(city.get_army(),false,true) &&
          !Era::neutralLeader(city.get_army(),true,false), "guest requires a human wandering battle");
    Era::foundKingdom(false);
    check(city.playerOwner == slot && gpGame->minePool[0].playerOwner == slot &&
          city.get_army().get_creature_total(eCreatureSkeleton) == 14, "unopposed transfer preserves defenders");
    check(gpGame->player[slot].resources[GOLD] == 30000 && !gpGame->playerDead[slot] &&
          gpGame->player[slot].numTowns == 1, "tyrant grant and player list");
    check(gate->type == HERO && city.occupyingHero == lord->id && lord->playerOwner == slot &&
          gpGame->player[slot].numHeroes == 1, "legendary hero visits the transferred town");
    Era::foundKingdom(false);
    check(Era::vacantColor() == 6, "no extra AI without a neutral town");
    lord->restore_cell();
    lord->playerOwner = -1;
    gpGame->playerDead[slot] = true;
    gpGame->player[slot].numHeroes = gpGame->player[slot].numTowns = 0;
    gate->type = NOTHING;
    gate->is_trigger = false;
    gpGame->townPool.clear();
    gpGame->minePool.clear();
    gpGame->month = month;
    gpGame->week = week;
    gpGame->day = day;
}

static void checkRandomRules()
{
    hero* who = gpGame->GetHero(eHeroCragHack);
    who->id = eHeroCragHack;
    who->playerOwner = 0;
    who->Level = 1;
    who->mana = 0;
    who->SetPrimarySkill(ePriSkillKnowledge, 3);
    who->SSLevel[eSecSkillIntelligence] = eMasteryNone;
    gpGame->day = gpGame->week = gpGame->month = 1;
    check(who->add_to_backpack(type_artifact(eSpellLightningBolt), -1) &&
          who->add_to_backpack(type_artifact(eSpellMagicBolt), -1) &&
          who->add_to_backpack(type_artifact(eSpellLightningBolt), -1), "two matching scrolls");
    check(Era::sacrifice(who, 2, true, false) && who->mana == 45 &&
          who->get_backpack(0).spell == eSpellLightningBolt && who->get_backpack(1).spell == eSpellMagicBolt &&
          who->get_backpack(2).type == eArtifactNone, "sacrifice selected scroll in place");
    check(!Era::sacrifice(who, 2, true, false) && !Era::sacrifice(who, -1, false, false) &&
          who->mana == 45, "empty and invalid slots cannot pay twice");
    who->add_to_backpack(eArtifactWarlordsBanner, -1);
    who->currMobility = 100;
    check(Era::sacrifice(who, 2, true, false) && who->currMobility == 100, "banner starts tomorrow");
    for (int d = 2; d <= 5; ++d) {
        gpGame->day = d;
        who->currMobility = 100;
        Era::dailyItems(who);
        check(who->currMobility == (d < 5 ? 600 : 100), "three banner days");
    }
    who->playerOwner = 5;
    gpGame->sSetup.difficulty = 2;
    who->mana = 0;
    Era::dailyItems(who);
    check(who->mana == 58 && who->get_backpack(0).spell == eSpellMagicBolt, "AI consumes one morning scroll");
    who->remove_backpack_artifact(0);

    Era::startingSkills(who);
    check(who->SSLevel[eSecSkillOffense] >= 1 && who->numSSs >= 1 && who->numSSs <= 2,
          "randomizer preserves specialty in first skill");
    int key = who->id * 3;
    NewmapCell* source = gpGame->worldMap.cell(8, 8, 0);
    source->type = SCHOLAR;
    Era::store(Era::BannedUntil, key, 5);
    Era::store(Era::BannedVisit, key * 5, SCHOLAR + 1);
    Era::store(Era::DrainMana, key, 3);
    Era::store(Era::DrainMovement, key, 50);
    Era::store(Era::SealedSlot, key, 1);
    who->mana = 1;
    who->currMobility = 55;
    Era::morning(who);
    check(Era::barred(who, source, false) && Era::reservedSlots(who, 0) == 1 &&
          who->mana == 0 && who->currMobility == 5, "curse effects and active seals");
    gpGame->day = 6;
    check(!Era::barred(who, source, false) && Era::reservedSlots(who, 0) == 0,
          "curse expiry");
    source->type = NOTHING;
    who->playerOwner = -1;
    Era::varyMap();
    int growth = akCreatureTypeTraits[eCreaturePikeman].growthRate;
    check(growth >= 9 && growth <= 19 && growth == akCreatureTypeTraits[eCreatureHalberdier].growthRate,
          "town growth stays paired");
    {
        TGzFile save("variation.gz", "wb6");
        check(Era::saveState(&save), "save randomized growth");
    }
    Era::store(Era::Variation, eCreaturePikeman, 2);
    Era::restoreGrowth();
    check(akCreatureTypeTraits[eCreaturePikeman].growthRate == 1, "temporary replacement growth");
    {
        TGzFile save("variation.gz", "rb");
        check(Era::loadState(&save) && akCreatureTypeTraits[eCreaturePikeman].growthRate == growth,
              "restore exact growth on reload");
    }
}

static void checkDragonTowns()
{
    NewfullMap& map = gpGame->worldMap;
    check(Era::hasTemplate(TOWN, eTownCastle) && Era::hasTemplate(DRAGON_CITY, 0), "town templates");
    if (!Era::hasTemplate(TOWN, eTownCastle) || !Era::hasTemplate(DRAGON_CITY, 0))
        return;
    CSprite blank("town", RType_advobj, 160, 96);
    int base = map.ObjectTypes.size();
    int i;
    for (i = 0; i < base; ++i)
        map.Sprites.push_back(&blank);
    for (i = 0; i < 2; ++i) {
        CObjectType& shape = *map.get_type(i ? TOWN : DRAGON_CITY, 0);
        shape.Width = 5;
        shape.Height = 3;
        shape.PlacementMask.set();
        shape.TriggerMask.reset();
        shape.TriggerMask.set(CObjectType::_getBitPos(i ? 2 : 1, 0));
        shape.PassableMask.set();
        for (int x = 0; x < (i ? 5 : 3); ++x)
            shape.PassableMask.reset(CObjectType::_getBitPos(x, 0));
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(&blank);
    }
    map.set_base_type_ids();
    int id = map.Objects.size();
    type_point visit(27, 24, 0);
    map.Objects.push_back(CObject(28, 24, 0, base, 0));
    map.PlaceObject(id, true);
    NewmapCell* source = gpGame->get_cell(visit);
    source->creature_bank_info.empty = true;
    hero* builder = gpGame->GetHero(eHeroAlagar);
    builder->playerOwner = 0;
    builder->hero_class = eClassCleric;
    playerData& p = gpGame->player[0];
    long balance[NUM_RESOURCES];
    for (i = 0; i < NUM_RESOURCES; ++i) {
        balance[i] = p.resources[i];
        p.resources[i] = 50;
    }
    for (i = 24; i <= 28; ++i) {
        NewmapCell* entrance = map.cell(i, 25, 0);
        entrance->GroundSet = eTerrainWater;
        entrance->Passable = true;
        entrance->type = NOTHING;
        entrance->is_trigger = false;
    }
    p.resources[GOLD] = 30000;
    check(!Era::buildTown(builder, source, visit, false) && p.resources[GOLD] == 30000 &&
          source->type == DRAGON_CITY && gpGame->townPool.empty(), "no access below Dragon Utopia");
    map.cell(26, 25, 0)->GroundSet = eTerrainDirt;
    --p.resources[GOLD];
    check(!Era::buildTown(builder, source, visit, false) && p.resources[WOOD] == 50 &&
          gpGame->townPool.empty(), "no partial cost on construction failure");
    ++p.resources[GOLD];
    bool built = Era::buildTown(builder, source, visit, false);
    check(built && gpGame->townPool.size() == 1 && p.numTowns == 1 &&
          p.resources[GOLD] == 0 && p.resources[GEMS] == 30, "construct Dragon Town");
    if (built) {
        town& city = gpGame->townPool.back();
        check(city.townType == eTownCastle && city.playerOwner == 0 && city.mageLevel == 3 &&
              city.HasBuilding(CASTLE_CASTLE_ID, false) && city.HasBuilding(TAVERN_ID, false) &&
              !city.HasBuilding(DWELLING_0_ID, false) && !city.get_army().HasCreatures(),
              "castle, third guild and no defenders");
        check(city.mapX == 26 && city.mapY == 24 && map.cell(26, 24, 0)->type == TOWN &&
              map.cell(26, 24, 0)->object_type_index == id && map.cell(26, 24, 0)->extraInfo == city.id,
              "realigned town entrance and ID");
    }
    map.Sprites.clear();
    builder->playerOwner = -1;
    p.numTowns = 0;
    gpGame->townPool.clear();
    memcpy(p.resources, balance, sizeof(balance));
}

static void checkBank()
{
    playerData& p = gpGame->player[0];
    playerData& ai = gpGame->player[5];
    long original[7], before[7];
    for (int i = 0; i < 7; ++i) {
        original[i] = p.resources[i];
        before[i] = ai.resources[i];
        p.resources[i] = 100;
        ai.resources[i] = 0;
    }
    int w = gpGame->week, m = gpGame->month, d = gpGame->day;
    gpGame->week = gpGame->month = gpGame->day = 1;
    gpGame->sSetup.difficulty = 2;
    check(Era::bank() && Era::transfers() && !Era::smallLoans(), "bank lending precedence");
    Era::bankMorning(0, false);
    check(Era::read(Era::Credit, GOLD) == 3000 && Era::read(Era::Credit, WOOD) == 12 &&
          Era::read(Era::Interest, GOLD) == 4, "initial credit limits");
    check(Era::advance(0, GOLD, 0, false, false) && Era::advance(0, GOLD, 0, false, false)
          && Era::read(Era::Debt, GOLD) == 1250 && Era::read(Era::DailyDue, GOLD) == 126
          && p.resources[GOLD] == 1100, "combine two cash advances");
    Era::bankMorning(0, false);
    check(p.resources[GOLD] == 1100, "no double collection");
    ++gpGame->day;
    Era::bankMorning(0, false);
    check(p.resources[GOLD] == 974 && Era::read(Era::Debt, GOLD) == 1124 &&
          !Era::settle(0, GOLD, false), "installment and unaffordable payoff");
    p.resources[GOLD] = 2000;
    check(Era::settle(0, GOLD, false) && p.resources[GOLD] == 876 && !Era::read(Era::DailyDue, GOLD),
          "early payoff cancels future payments");
    check(Era::advance(0, WOOD, 2, false, false) && Era::read(Era::Debt, WOOD) == 15 &&
          Era::read(Era::DailyDue, WOOD) == 2, "rounded wood repayment");
    p.resources[WOOD] = 1;
    ++gpGame->day;
    Era::bankMorning(0, false);
    check(Era::read(Era::Debt, WOOD) == 14 && p.resources[GOLD] == 826,
          "gold penalty on missing wood");
    p.resources[GOLD] = 15;
    ++gpGame->day;
    Era::bankMorning(0, false);
    check(Era::read(Era::Interest, WOOD) == 3 && p.resources[GOLD] == 0,
          "unaffordable penalty raises interest");
    p.resources[WOOD] = 14;
    check(Era::settle(0, WOOD, false) && Era::read(Era::Interest, WOOD) == 4, "large early payoff lowers rate");
    check(Era::remit(0, 5, SULFUR, 12) && ai.resources[SULFUR] == 12 && p.resources[SULFUR] == 88,
          "transfer one resource");
    ai.resources[GEMS] = LONG_MAX;
    check(!Era::remit(0, 5, -1, 0) && ai.resources[SULFUR] == 12 && p.resources[SULFUR] == 88,
          "failed full transfer has no side effects");
    ai.resources[GEMS] = 0;
    Era::store(Era::Mithril, 0, 27);
    Era::store(Era::Mithril, 5, 10);
    check(Era::remit(0, 5, -1, 0) && ai.resources[SULFUR] == 100 && !p.resources[SULFUR] &&
          !Era::read(Era::Mithril, 0) && Era::read(Era::Mithril, 5) == 37, "full transfer includes Mithril");
    gpGame->week = w;
    gpGame->month = m;
    gpGame->day = d;
    memcpy(p.resources, original, sizeof(original));
    memcpy(ai.resources, before, sizeof(before));
}

static void checkRanks()
{
    hero* who = gpGame->GetHero(eHeroGelu);
    armyGroup& group = who->heroArmy;
    armyGroup before = group;
    group.Initialize();
    group.Add(eCreaturePikeman, 10, 0);
    check(Era::veteran(group, 0, 1000, true) == 2000, "fight value per living unit");
    Era::splitRanks(group, 0, group, 2, 4);
    group.numTroops[0] = 6;
    group.armies[2] = eCreaturePikeman;
    group.numTroops[2] = 4;
    check(Era::veteran(group, 0, 0, true) == 2000 && Era::veteran(group, 2, 0, true) == 2000,
          "split keeps veteran experience on both sides");
    group.Add(eCreaturePikeman, 4, 2);
    check(Era::veteran(group, 2, 0, true) == 1000, "fresh recruits dilute experience");
    Era::splitRanks(group, 0, group, 2, 14);
    group.numTroops[2] = 14;
    group.Dismiss(0);
    check(Era::veteran(group, 2, 0, true) == 1428, "weighted merged experience");
    group.Swap(2, &group, 6);
    check(Era::veteran(group, 6, 0, true) == 1428 && !Era::read(Era::StackXP, 148*7+2),
          "rank follows slot swap");
    group.armies[6] = eCreatureHalberdier;
    check(Era::veteran(group, 6, 0, true) == 1071, "upgrade retains 75 percent");
    check(Era::veteran(group, 6, 1000000, true) == 29750, "cap at rank eleven");
    army stack;
    stack.armyType = eCreatureHalberdier;
    stack.origPos = 6;
    stack.numTroops = 14;
    stack.group = COMBAT_ATTACKER;
    stack.sMonInfo = akCreatureTypeTraits[stack.armyType];
    stack.origHitPoints = stack.sMonInfo.hitPoints;
    stack.origSpeed = stack.sMonInfo.speed;
    stack.retaliationCount = 1;
    Era::prepareRank(stack, &group);
    check(stack.origHitPoints == akCreatureTypeTraits[stack.armyType].hitPoints * 3 / 2 &&
          stack.sMonInfo.attackSkill == akCreatureTypeTraits[stack.armyType].attackSkill + 3,
          "rank raises combat stats");
    if (Era::unitAvailable(eCreatureBloodDragon)) {
        check(who->add_to_backpack(type_artifact(eArtifactWarlordsBanner), -1) &&
              Era::bannerSlot(who, 6, false), "equip a standard from backpack");
        check(Era::bannerOrders(who, 5) && Era::bannerOrders(who, 9) &&
              Era::bannerOrders(who, 2) && Era::bannerOrders(who, 10) &&
              Era::read(Era::StackBanner, 148*7+6) == 6, "restore saved banner orders");
        group.Add(eCreatureHalberdier, 2, 1);
        check(who->add_to_backpack(type_artifact(eArtifactWarlordsBanner), -1) &&
              Era::bannerSlot(who, 1, false), "equip a second standard");
        Era::splitRanks(group, 1, group, 6, 16);
        group.numTroops[6] = 16;
        group.Dismiss(1);
        check(Era::bannerSlot(who, 6, true) && Era::read(Era::StackBanner, 148*7+6) == 6 &&
              Era::bannerSlot(who, 6, true) && !Era::read(Era::StackBanner, 148*7+6),
              "recover both standards after merge");
        for (int i = HERO_BACKPACK_CAPACITY - 1; i >= 0; --i)
            if (who->get_backpack(i).type == eArtifactWarlordsBanner)
                who->remove_backpack_artifact(short(i));
    }
    group.Dismiss(6);
    check(!Era::read(Era::StackXP, 148*7+6), "dismissal removes rank");
    armyGroup& guest = gpGame->GetHero(eHeroKilgor)->heroArmy;
    armyGroup previous = guest;
    guest.Initialize();
    guest.Add(eCreaturePikeman, 5, 1);
    Era::veteran(guest, 1, 1000, true);
    group.Add(eCreaturePikeman, 15, 5);
    check(group.Merge(&guest) && Era::veteran(group, 5, 0, true) == 1000 &&
          !Era::read(Era::StackXP, 149*7+1), "group absorption carries veteran credit");
    group.Dismiss(5);
    guest = previous;
    group = before;
    Era::resetRanks();
}

static void checkReMagic()
{
    check(Era::reMagic() && akSpellTraits[eSpellLightningBolt].m_level == 3 &&
          akSpellTraits[eSpellLightningBolt].m_power_factor == 40 &&
          (akSpellTraits[eSpellFireWall].m_flags & SPELL_FLAG_DAMAGE), "ReMagic spell data");
    check(Era::castQuantity(eSpellQuicksand, 10, eMasteryNone, 4) == 8 &&
          Era::castQuantity(eSpellQuicksand, 10, eMasteryExpert, 8) == 14 &&
          Era::castQuantity(eSpellStoneWall, 13, eMasteryExpert, 2) == 8 &&
          Era::castQuantity(eSpellPortal, 1800, eMasteryBasic, 300) == 1440, "ReMagic casting rules");
    int type = eCreatureFireElemental;
    int count = Era::elemental(NULL, eSpellSummonFireElemental, 10, 0, type);
    int hp = akCreatureTypeTraits[type].hitPoints;
    check(count == (1440 + hp - 1) / hp &&
          type == (Era::unitAvailable(eCreatureFireMessenger) ? eCreatureFireMessenger : eCreatureFireElemental),
          "summon messengers when installed");
    if (modFile("ERA Scripts","ERA Scripts.pac"))
        check(strstr(akSpellTraits[eSpellSummonFireElemental].m_name, "Fire Messenger") != NULL &&
              strstr(akSpellTraits[eSpellPortal].m_description[3], "40%") != NULL,
              "multiline spell text loaded from the ERA Scripts archive");
    Era::setupHeroes();
    check(gpGame->GetHero(eHeroGaldwyn)->GetPrimarySkill(ePriSkillKnowledge) == 3 &&
          gpGame->GetHero(eHeroGaldwyn)->mana == 30, "ReMagic starting knowledge and mana");
}

static void checkPromotion()
{
    hero* who = gpGame->GetHero(eHeroCragHack);
    who->id = eHeroCragHack;
    who->hero_class = eClassBarbarian;
    who->playerOwner = 0;
    who->Level = 3;
    memset(who->SSLevel, 0, sizeof(who->SSLevel));
    memset(who->SSOrder, 0, sizeof(who->SSOrder));
    who->numSSs = 0;
    int i;
    for (i = 0; i < 4; ++i)
        who->SetPrimarySkill(i, 2);
    int balance = Era::read(Era::PrimaryCredit, who->id);
    check(!strcmp(who->get_class_name(), "Barbarian") && Era::promotion(who, false) &&
          who->numSSs == 1 && who->SSLevel[eSecSkillNecromancy] == 0,
          "class offer grants an eligible skill");
    int total = 0;
    for (i = 0; i < 4; ++i)
        total += who->GetPrimarySkill(i);
    check(total == 9 && Era::read(Era::PrimaryCredit, who->id) == balance,
          "third class replaces primary banking");
    for (i = 0; i < kNumSecSkills; ++i)
        who->GiveSS(i, 3);
    check(Era::promotion(who, false) && who->numSSs == Era::maxSkills(),
          "a full set of expert skills still grants the primary");
}

static void checkMortality()
{
    const int id = eHeroGem;
    hero* who = gpGame->GetHero(THeroID(id));
    who->initialize(THeroID(id));
    who->Level = 12;
    who->experience = 13432;
    Era::store(Era::PrimaryCredit, id, 100);
    Era::fallen(who, true);
    check(who->Level == 12 && !Era::read(Era::Reborn, id), "retreat preserves hero progression");
    who->playerOwner = 0;
    check(!Era::revive(who) && who->Level == 12, "cannot replace an active hero");
    who->playerOwner = -1;
    Era::fallen(who, false);
    check(who->Level == 1 && !who->experience && !Era::read(Era::PrimaryCredit, id) &&
          who->heroArmy.HasCreatures() && who->numSSs >= 1 && who->numSSs <= 2,
          "fallen hero returns with a fresh army and skills");
    int flags = Era::read(Era::Reborn, id);
    int kind = akHeroSpecificAbilities[id].m_type, subject = akHeroSpecificAbilities[id].m_subject;
    check(flags > 0 && strstr(akHeroSpecificAbilities[id].m_longText, "Reborn Hero"),
          "new specialty is visible");
    Era::carryHero(id);
    {
        TGzFile save("reborn-test.gz", "wb6");
        check(Era::saveState(&save), "save reborn hero");
    }
    Era::restoreHeroes();
    Era::clearState();
    {
        TGzFile save("reborn-test.gz", "rb");
        check(Era::loadState(&save) && Era::read(Era::Reborn, id) == flags &&
              akHeroSpecificAbilities[id].m_type == kind && akHeroSpecificAbilities[id].m_subject == subject,
              "restore reborn specialty");
    }
    Era::clearMapState();
    Era::restoreHeroes();
    Era::transferHero(id);
    check(Era::read(Era::Reborn, id) == flags && strstr(akHeroSpecificAbilities[id].m_longText, "Reborn Hero"),
          "campaign transfer keeps the replacement specialty");
}

static void checkBounties()
{
    const int id = eHeroSandro;
    hero* outlaw = gpGame->GetHero(THeroID(id));
    outlaw->initialize(THeroID(id));
    outlaw->mapX = outlaw->mapY = outlaw->mapZ = outlaw->playerOwner = -1;
    gpGame->heroAllocInfo[id] = -1;
    int slot = Era::vacantColor();
    type_point home(25, 25, 0);
    for (int y = 24; y <= 26; ++y)
        for (int x = 24; x <= 26; ++x) {
            NewmapCell* tile = gpGame->worldMap.cell(x, y, 0);
            tile->GroundSet = eTerrainGrass;
            tile->Passable = true;
            tile->IsBlocked = tile->is_trigger = false;
            tile->type = NOTHING;
        }
    Era::BountyResult rule = {0};
    rule.grant.gold = 30000;
    rule.reward = 1500;
    rule.patrol = 10;
    rule.experience = 2400;
    rule.equipment = 1;
    rule.nextDay = 11;
    gpGame->get_cell(home)->type = MINE;
    check(!Era::rogueSite(home) && !Era::spawnRogue(slot, id, home, 8, rule), "outlaws avoid occupied tiles");
    gpGame->get_cell(home)->type = NOTHING;
    if (!Era::spawnRogue(slot, id, home, 8, rule)) {
        check(false, "place an outlaw");
        return;
    }
    playerData& p = gpGame->player[slot];
    check(outlaw->playerOwner == slot && !outlaw->currMobility && p.numHeroes == 1 &&
          Era::read(Era::PriceOnHead, id) == 1500 && outlaw->heroArmy.HasCreatures() &&
          !Era::rogueSite(home), "wanted hero has soldiers and waits one turn");
    int xp = outlaw->experience;
    Era::bountyTurn(slot, false);
    check(outlaw->experience > xp && p.resources[GOLD] == 31000, "outlaw supplies");
    outlaw->restore_cell();
    outlaw->playerOwner = -1;
    p.numHeroes = 0;
    hero* victor = gpGame->GetHero(eHeroCuthbert);
    victor->playerOwner = 0;
    victor->Level = 3;
    int balance = gpGame->player[0].resources[GOLD];
    check(Era::claimBounty(victor, outlaw, home, false) &&
          !Era::claimBounty(victor, outlaw, home, false) &&
          gpGame->player[0].resources[GOLD] == balance+1500, "cash the bounty only once");
    gpGame->player[0].resources[GOLD] = balance;
    Era::store(Era::PriceOnHead, id, 1500);
    victor->playerOwner = 5;
    outlaw->Level = 15;
    int recruits = gpGame->player[5].numHeroes;
    balance = gpGame->player[5].resources[GOLD];
    check(Era::claimBounty(victor, outlaw, home, false) && outlaw->playerOwner == 5 &&
          gpGame->player[5].numHeroes == recruits+1 && gpGame->player[5].resources[GOLD] == balance &&
          !Era::read(Era::PriceOnHead, id), "AI recruits a stronger outlaw and forfeits the gold");
    if (outlaw->playerOwner == 5)
        outlaw->restore_cell();
    outlaw->playerOwner = victor->playerOwner = -1;
    gpGame->player[5].numHeroes = recruits;
    gpGame->playerDead[slot] = true;
}

static void checkAchievements()
{
    hero* who = gpGame->GetHero(eHeroGem);
    who->initialize(eHeroGem);
    who->playerOwner = 0;
    int knowledge = who->GetPrimarySkill(ePriSkillKnowledge);
    for (int i = 0; i < 3; ++i) {
        check(Era::treasure(who, 1500) == 1500, "chest bonus starts with the fourth chest");
        Era::achieve(who, Era::TreasureHunter, false);
        Era::achieve(who, Era::WisdomSeeker, false);
    }
    check(Era::treasure(who, 1500) == 2000 && Era::treasure(who, 6500) == 7000 &&
          who->GetPrimarySkill(ePriSkillKnowledge) == knowledge+1, "treasure hunter and wisdom seeker");
    Era::achieve(who, Era::TreasureHunter, false, 40);
    check(Era::treasure(who, 2000) == 6500 && Era::treasure(who, 5000) == 7500, "chest limits");
    Era::achieve(who, Era::Collector, false, 20);
    check(Era::extraResources(who, GOLD) == 100 && Era::extraResources(who, WOOD) == 1, "collector uses gold units");
    int cash = gpGame->player[0].resources[GOLD];
    Era::inspectMine(who, GOLD, false);
    Era::inspectMine(who, GOLD, false);
    Era::inspectMine(who, GOLD, false);
    check(gpGame->player[0].resources[GOLD] == cash+1000, "inspector pays using the preceding rank");
    gpGame->player[0].resources[GOLD] = cash;
    int speed = who->GetMobility(false);
    Era::achieve(who, Era::Courier, false);
    check(who->GetMobility(false) == speed+200, "courier land movement");
    Era::defeatedMonsters(who, eCreaturePikeman, 40000, false);
    check(Era::merit(who, Era::Punisher) > 0 && !Era::merit(who, Era::Ruffian),
          "neutral fight value charged to the appropriate faction");
    Era::achieve(who, Era::Dragonbane, false, 3);
    combatManager* battle = new combatManager;
    battle->Heroes[0] = who;
    battle->Heroes[1] = NULL;
    battle->numArmies[0] = 0;
    battle->numArmies[1] = 1;
    army& dragon = battle->Armies[1][0];
    dragon.armyType = eCreatureRedDragon;
    dragon.numTroops = 5;
    dragon.sMonInfo = akCreatureTypeTraits[dragon.armyType];
    dragon.origSpeed = dragon.sMonInfo.speed;
    const int normalSpeed = dragon.sMonInfo.speed;
    const int defense = dragon.sMonInfo.defenseSkill;
    Era::battleMerits(*battle, type_point(21, 21, 0));
    check(dragon.sMonInfo.speed == normalSpeed-3 && dragon.origSpeed == normalSpeed-3 &&
          dragon.sMonInfo.defenseSkill == defense-3, "dragonbane battle modifiers");
    delete battle;
    who->playerOwner = -1;
}

static void checkNight()
{
    hero* who = gpGame->GetHero(eHeroGem);
    who->initialize(eHeroGem);
    who->playerOwner = 5;
    who->mapX = who->mapY = 15;
    who->mapZ = 0;
    who->SSLevel[eSecSkillScouting] = 0;
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreaturePikeman, 100, 0);
    playerData& p = gpGame->player[5];
    int cash = p.resources[GOLD];
    p.resources[GOLD] = 0;
    for (int i = 13; i < 18; ++i) {
        NewmapCell* tile = gpGame->worldMap.cell(15, i, 0);
        tile->GroundSet = eTerrainGrass;
        tile->Passable = true;
        tile->IsBlocked = tile->is_trigger = false;
        tile->type = NOTHING;
    }
    type_point center(15, 15, 0), north(15, 14, 0), distant(15, 13, 0);
    Era::NightSite stash = {0, GOLD, 2600, eCreaturePikeman, -1, 21};
    Era::NightSite contract = {8, GOLD, 500, -1, -1, 18};
    check(!Era::plantNight(type_point(-1,15,0), stash), "night coordinates must be on the map");
    check(Era::plantNight(center, contract) && Era::plantNight(north, stash) &&
          Era::plantNight(distant, stash), "place three hidden events");
    check(Era::searchNight(who, false) && p.resources[GOLD] == 2600 &&
          !Era::read(Era::AssassinsHired, who->id), "skip unaffordable event and locate one cache");
    {
        TGzFile save("night-test.gz", "wb6");
        check(Era::saveState(&save), "save hidden encounters");
    }
    Era::clearState();
    {
        TGzFile save("night-test.gz", "rb");
        check(Era::loadState(&save), "restore hidden encounters");
    }
    check(Era::searchNight(who, false) && p.resources[GOLD] == 2350 &&
          Era::read(Era::AssassinsHired, who->id) == 18, "same contract, AI pays half price");
    check(!Era::searchNight(who, false), "no duplicate or distant event");
    who->SSLevel[eSecSkillScouting] = eMasteryAdvanced;
    check(Era::searchNight(who, false) && p.resources[GOLD] == 4950, "advanced scouting reaches two squares north");
    Era::NightSite mentor = {3, GOLD, 1000, -1, -1, 0, 1};
    int before = who->GetPrimarySkill(0);
    who->currMobility = 550;
    check(Era::plantNight(center, mentor) && Era::searchNight(who, false) &&
          who->GetPrimarySkill(0) == before+1 && who->currMobility == 250 &&
          p.resources[GOLD] == 3950, "mentor charges resource and movement together");
    Era::NightSite instructor = {2, GOLD, 0, -1, -1, 0, 1};
    p.resources[GOLD] = 100000;
    who->heroArmy.numTroops[0] = 300;
    check(Era::plantNight(center, instructor) && Era::searchNight(who, false) &&
          who->currMobility == 0 && Era::veteran(who->heroArmy, 0, 0, false) == 29750,
          "instructor reaches the stack experience cap");
    who->playerOwner = 0;
    check(Era::plantNight(center, stash) && Era::searchNight(who, false) &&
          !Era::searchNight(who, false), "declined encounter disappears");
    who->playerOwner = -1;
    hero* victor = gpGame->GetHero(eHeroCuthbert);
    victor->playerOwner = 5;
    Era::captureAssassins(victor, who, false);
    Era::captureAssassins(victor, who, false);
    check(!Era::read(Era::AssassinsHired, who->id) && Era::read(Era::AssassinsHired, victor->id) == 18,
          "captured assassins change employer only once");
    victor->playerOwner = -1;
    who->mapX = who->mapY = who->mapZ = -1;
    p.resources[GOLD] = cash;
}

static void checkInput()
{
    std::string alias("  AnGeLs ");
    check(!Era::chat(alias, false) && alias == "nwctrinity", "single-player cheat alias");
    alias = "rep";
    check(!Era::chat(alias, false) && alias == "nwctrinity", "repeat chat command");
    alias = "angels";
    check(!Era::chat(alias, true) && alias == "angels", "adventure command excluded in combat");
    alias = "spells";
    check(!Era::chat(alias, true) && alias == "nwcthereisnospoon", "combat command translation");
    alias = "ordinary text";
    check(!Era::chat(alias, false) && alias == "ordinary text", "regular chat");
    message msg;
    msg.id = MESSAGE_KEY_DOWN;
    msg.codeX = 0x3f;
    msg.qualifier = MESSAGE_MODIFIER_CONTROL;
    check(!Era::screenInput(Era::AdventureScreen, msg), "modified quick save key goes to the game");
    msg.qualifier = 0;
    check(!Era::screenInput(Era::MeetingScreen, msg), "quick save outside adventure screen");
}

static void checkWarfare()
{
    hero* who = gpGame->GetHero(eHeroRion);
    hero previous = *who;
    int choice = Era::read(Era::EstateChoice, who->id);
    who->initialize(eHeroRion);
    who->playerOwner = 5;
    who->Level = 12;
    who->numSSs = 0;
    memset(who->SSOrder, 0, sizeof(who->SSOrder));
    memset(who->SSLevel, 0, sizeof(who->SSLevel));
    who->GiveSS(eSecSkillWisdom, 1);
    who->GiveSS(eSecSkillSiegeBallistics, 1);
    who->GiveSS(eSecSkillEstates, 2);
    check(who->GiveSS(eSecSkillFirstAid, 1) == 1 && who->numSSs == 3 &&
          who->SSLevel[eSecSkillBattlefieldBallistics] == 2 &&
          who->SSLevel[eSecSkillSiegeBallistics] == 2 &&
          who->HasSecondarySkill(eSecSkillFirstAid), "Warfare upgrades three skills together");
    Era::organizeSkills();
    check(Era::warfareOffer(who) == eSecSkillBattlefieldBallistics &&
          who->GetNthSS(1) == eSecSkillBattlefieldBallistics &&
          who->GetNthSS(2) == eSecSkillEstates, "Warfare display and level-up slot");
    int slots[8], pages;
    Era::heroSkills(who, 0, slots, pages);
    check(slots[0] == eSecSkillWisdom && slots[1] == eSecSkillBattlefieldBallistics &&
          slots[2] == eSecSkillEstates && slots[3] == -1, "aliases use a single page entry");
    int base = who->IsWieldingArtifact(eArtifactFirstAidTent) ? 1 : 0;
    check(Era::tentCount(who) == base + 8, "level 12 First Aid specialist reinforcements");
    who->SetSpellAccess(eSpellResurrection, false, false);
    who->SetSpellAccess(eSpellAnimateDead, false, false);
    {
        Era::HospitalSpells access(who);
        check(who->SpellIsAvailable(eSpellResurrection) &&
              !who->SpellIsAvailable(eSpellAnimateDead), "advanced specialist combat spells");
    }
    check(!who->SpellIsAvailable(eSpellResurrection), "temporary resurrection removed");
    check(who->TakeSS(eSecSkillFirstAid, 3) == 2 && who->numSSs == 2 &&
          who->GetNthSS(1) == eSecSkillEstates && !who->SSLevel[eSecSkillSiegeBallistics],
          "removing Warfare compacts subsequent slots");
    long& gold = gpGame->player[5].resources[GOLD];
    int before = gold;
    gold = 500;
    check(Era::witchHut(who, eSecSkillFirstAid, false) && !gold && who->numSSs == 3 &&
          who->SSLevel[eSecSkillSiegeBallistics] == 2, "AI buys Advanced Warfare for 500 gold");
    gold = before;
    who->experience = 600000;
    check(Era::estateIncome(who) == 420, "Estates bonuses stack");
    int day = gpGame->day;
    gpGame->day = 1;
    int wood = gpGame->player[5].resources[WOOD], ore = gpGame->player[5].resources[ORE];
    // Other scenario checks can leave newly hired heroes with random
    // Estates income. Isolate this player's roster for the daily payout.
    int owner[kNumHeroes];
    int h;
    for (h = 0; h < kNumHeroes; ++h) {
        hero* peer = gpGame->GetHero(THeroID(h));
        owner[h] = peer->playerOwner;
        if (peer != who && owner[h] == 5)
            peer->playerOwner = -1;
    }
    Era::store(Era::EstateChoice, who->id, 0);
    Era::estateDay();
    for (h = 0; h < kNumHeroes; ++h)
        gpGame->GetHero(THeroID(h))->playerOwner = owner[h];
    check(Era::read(Era::EstateChoice, who->id) == 8 &&
          gpGame->player[5].resources[WOOD] == wood + 1 &&
          gpGame->player[5].resources[ORE] == ore + 1, "Monday Estates payout");
    gpGame->player[5].resources[WOOD] = wood;
    gpGame->player[5].resources[ORE] = ore;
    gpGame->day = day;
    Era::store(Era::EstateChoice, who->id, choice);
    *who = previous;
    check(Era::growthReduction(eTownConflux, 13) == 1 &&
          !Era::growthReduction(eTownConflux, 5), "weekly Conflux roster adjustment");
    if (Era::unitAvailable(eCreatureDiamondDragon))
        check(gDwellingType[eTownRampart][6] == eCreatureFaerieDragon &&
              gDwellingType[eTownRampart][13] == eCreatureDiamondDragon,
              "installed Rampart rosters");
}

static void checkCreatureBanks()
{
    check(Era::fliesBack(eCreatureDragonFly) && Era::fliesBack(eCreatureHarpyHag) &&
          !Era::fliesBack(eCreatureSerpentFly) &&
          (akCreatureTypeTraits[eCreatureDragonFly].attributes & creatureFreeAttack),
          "Berserker Fly abilities and stock Harpy behavior");
    army stack;
    memset(stack.spellInfluence, 0, sizeof(stack.spellInfluence));
    stack.spellInfluence[eSpellProtectionFromFire] = 5;
    stack.spell_level[eSpellProtectionFromFire] = eMasteryAdvanced;
    check(Era::protectedDuration(&stack, eSpellCurse, 9) == 5 &&
          Era::protectedDuration(&stack, eSpellBless, 9) == 9, "protect against harmful effects only");
    hero* who = gpGame->GetHero(eHeroRion);
    hero old = *who;
    who->hero_class = eClassKnight;
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreaturePikeman, 40, 0);
    who->heroArmy.Add(eCreaturePeasant, 8, 1);
    int day = gpGame->day, week = gpGame->week, month = gpGame->month;
    gpGame->day = gpGame->week = gpGame->month = 1;
    Era::morningArmy(who);
    check(who->heroArmy.armies[0] == eCreaturePikeman, "first day preserves starting troops");
    gpGame->day = 2;
    Era::morningArmy(who);
    check(who->heroArmy.armies[0] == eCreatureHalberdier &&
          who->heroArmy.armies[1] == eCreatureHalberdier &&
          who->heroArmy.numTroops[0] == 40 && who->heroArmy.numTroops[1] == 8,
          "Masters of Life upgrades peasants and native first tier");
    *who = old;
    gpGame->day = day;
    gpGame->week = week;
    gpGame->month = month;

    int index = gpGame->creature_banks.size();
    gpGame->creature_banks.resize(index+1);
    type_creature_bank& bank = gpGame->creature_banks[index];
    bank.guards.Initialize();
    bank.guards.Add(eCreatureBlackDragon, 4, 0);
    memset(bank.resources, 0, sizeof(bank.resources));
    bank.resources[GOLD] = 20000;
    type_point loc(5, 6, 0);
    NewmapCell* cell = gpGame->get_cell(loc);
    TAdventureObjectType savedType = cell->type;
    int savedInfo = cell->extraInfo;
    cell->type = DRAGON_CITY;
    cell->extraInfo = 0;
    cell->creature_bank_info.index = index;
    Era::seedBank(cell, loc);
    check(bank.resources[GOLD] == 25000 && bank.guards.get_creature_total() == 18 &&
          bank.guards.armies[3] == eCreatureGreenDragon, "Dragonmaster first group");
    Era::enterBank(loc);
    stack.group = COMBAT_DEFENDER;
    stack.sMonInfo.attributes = 0;
    Era::guard(stack);
    check(stack.Is(creatureNoMorale), "defending dragons ignore morale");
    Era::leaveBank();
    stack.sMonInfo.attributes = 0;
    Era::guard(stack);
    check(!stack.Is(creatureNoMorale), "bank morale ends with combat");
    bank.resources[GOLD] = 40000;
    Era::seedBank(cell, loc);
    if (Era::unitAvailable(eCreatureDracolich))
        check(bank.resources[GOLD] == 70000 && bank.guards.armies[0] == eCreatureDracolich &&
              bank.guards.get_creature_total() == 20, "Dragonmaster undead group");
    else
        check(bank.resources[GOLD] == 40000 && bank.guards.armies[0] == eCreatureBlackDragon,
              "unavailable dragon group retains stock guards");
    gpGame->creature_banks.resize(index);
    cell->type = savedType;
    cell->extraInfo = savedInfo;
    Era::store(Era::BankNoMorale, Era::tile(loc), 0);
}

static void checkLandmarks()
{
    NewfullMap& map = gpGame->worldMap;
    type_point loc(5, 6, 0);
    NewmapCell* cell = gpGame->get_cell(loc);
    TAdventureObjectType previous = cell->type;
    int extra = cell->objectIndex;
    cell->type = PYRAMID;
    cell->objectIndex = 0;
    char help[512];
    check(!Era::landmarkHint(help, cell, " "), "ordinary pyramid keeps its original hint");
    cell->objectIndex = 66;
    check(Era::landmarkHint(help, cell, " ") && strstr(help, "Mirror of the Home-Way"),
          "WoG landmark subtype selects its own hint");
    if (Era::unitAvailable(eCreatureDracolich))
        check(Era::hasTemplate(PYRAMID, 66) &&
              !stricmp(map.get_type(PYRAMID, 66)->ImageName.c_str(), "SFzerk.def") &&
              Era::hasTemplate(PYRAMID, 9) && Era::hasTemplate(PYRAMID, 24),
              "WoG object descriptions imported separately");
    hero* who = gpGame->GetHero(eHeroRion);
    hero old = *who;
    who->initialize(eHeroRion);
    who->playerOwner = 5;
    who->currMobility = 1000;
    who->experience = 600;
    who->SetPrimarySkill(ePriSkillAttack, 0);
    who->SetPrimarySkill(ePriSkillDefense, 2);
    int day = gpGame->day, week = gpGame->week, month = gpGame->month;
    gpGame->week = gpGame->month = 1;
    gpGame->day = 5;
    long& gold = gpGame->player[5].resources[GOLD];
    int originalGold = gold;
    gold = 0;
    {
        town city;
        city.townType = eTownCastle;
        city.playerOwner = who->playerOwner;
        city.garrisonHero = eHeroNone;
        city.get_army().Initialize();
        memset(city.population, 0, sizeof(city.population));
        city.population[0] = 3;
        who->heroArmy.Initialize();
        int due = 3 * akCreatureTypeTraits[eCreaturePikeman].cost[GOLD];
        gold = due-1;
        check(!Era::orderFromTown(who,&city,false,false) && gold==due-1 &&
              city.population[0]==3 && !who->heroArmy.HasCreatures(),
              "reject an unaffordable order without changing town or hero");
        gold = due;
        check(Era::orderFromTown(who,&city,false,false) && !gold && !city.population[0] &&
              who->heroArmy.armies[0]==eCreaturePikeman && who->heroArmy.numTroops[0]==3,
              "summon one dwelling's entire stock at its current price");
        city.get_army().Add(eCreaturePikeman, 40000, 4);
        check(Era::orderFromTown(who,&city,false,true) && !city.get_army().HasCreatures() &&
              who->heroArmy.numTroops[0]==40003, "transfer large garrison without narrowing");
        who->heroArmy.Initialize();
    }
    {
        type_point remote(2,0,0);
        NewmapCell* target = gpGame->get_cell(remote);
        NewmapCell original = *target;
        target->type = SPELL_SCROLL;
        target->extraInfo = 15;
        target->is_trigger = true;
        Era::Visit query = {0};
        query.x = loc.x;
        query.y = loc.y;
        Era::VisitResult request = {0};
        request.search = 1;
        request.target = 15;
        Era::locate(query,request);
        check(query.found && query.targetX == 2 && !query.targetY && query.match == 15,
              "locate a particular scroll by its spell");
        request.target = 16;
        Era::locate(query,request);
        check(!query.found && query.match == -1, "reject a scroll of a different spell");
        target->type = ARTIFACT;
        target->objectIndex = 42;
        request.search = 0;
        request.target = 42;
        Era::locate(query,request);
        check(query.found && query.match == 42, "artifact search uses the object subtype");
        target->type = RESOURCE;
        target->objectIndex = CRYSTAL;
        target->object_type_index = 102;
        Era::store(Era::MithrilCache,102,12);
        int stock = Era::read(Era::Mithril,5);
        check(Era::takeMithril(who,target,false) && Era::read(Era::Mithril,5) == stock+12 &&
              !Era::takeMithril(who,target,false), "a delivery leaves one collectible mithril payment");
        Era::store(Era::Mithril,5,stock);
        *target = original;
    }
    {
        type_point tower(3,0,0);
        const TCreatureTypeTraits& t=akCreatureTypeTraits[eCreaturePikeman];
        int before=t.AI_value;
        std::string label=t.m_name;
        who->heroArmy.Initialize();
        who->heroArmy.Add(eCreaturePikeman,42,0);
        {
            TGzFile save("before-tower.gz","wb6");
            check(Era::saveState(&save),"save a map before the wizard improves a species");
        }
        check(Era::improveSpecies(who,tower,false) && before<t.AI_value &&
              label!=t.m_name && who->heroArmy.numTroops[0]==42,
              "free AI improvement changes species name and value");
        std::string changed=t.m_name;
        int value=t.AI_value;
        check(!Era::improveSpecies(who,tower,false) && t.AI_value==value,
              "wizard works once per month");
        {
            TGzFile save("after-tower.gz","wb6");
            check(Era::saveState(&save),"save the wizard's improvement");
        }
        Era::resetSpecies();
        check(label==t.m_name && t.AI_value==before,"remove all species changes before reload");
        {
            TGzFile save("after-tower.gz","rb");
            check(Era::loadState(&save) && changed==t.m_name && t.AI_value==value,
                  "restore exactly one permanent species improvement");
        }
        {
            TGzFile save("before-tower.gz","rb");
            check(Era::loadState(&save) && label==t.m_name && t.AI_value==before,
                  "load an earlier save without the improvement");
        }
        who->heroArmy.Initialize();
        cell->objectIndex=52;
        gold=1000;
        int attack=who->GetPrimarySkill(ePriSkillAttack);
        int difficulty=gpGame->sSetup.difficulty;
        gpGame->sSetup.difficulty=1;
        check(who->equip_artifact(eArtifactCentaursAxe,eArtifactSlotRightHand),
              "equip an upgradeable Centaur's Axe");
        check(Era::visitLandmark(who,cell,loc,false) && !gold &&
              who->get_artifact(eArtifactSlotRightHand).type==eArtifactBlackshardOfTheDeadKnight &&
              who->GetPrimarySkill(ePriSkillAttack)==attack+3,
              "one equipped upgrade pays once and replaces the old attack bonus");
        who->remove_artifact(eArtifactSlotRightHand);
        gpGame->sSetup.difficulty=difficulty;
        who->currMobility=1000;
        gold=0;
        cell->objectIndex=66;
        Era::store(Era::LandmarkState,Era::tile(loc)*8,0);
        Era::store(Era::LandmarkState,Era::tile(loc)*8+1,0);
    }
    type_point coffer(2,0,0);
    NewmapCell* chest = gpGame->get_cell(coffer);
    chest->objectIndex = 1;
    Era::seedChest(chest,coffer);
    int entry = Era::tile(coffer);
    check(Era::read(Era::Coffer,entry) == 1, "set up an inscribed chest");
    Era::store(Era::CofferSeed,entry*8,50 << 16);
    Era::store(Era::CofferSeed,entry*8+1,0);
    long& mercury = gpGame->player[5].resources[MERCURY];
    int originalMercury = mercury;
    check(Era::openChest(who,chest,coffer,false) && mercury == originalMercury+4 &&
          !Era::read(Era::Coffer,entry), "trade the two-unit chest for four mercury");
    mercury = originalMercury;
    chest->objectIndex = 5;
    int oldMana = who->mana;
    Era::seedChest(chest,coffer);
    Era::store(Era::CofferSeed,entry*8,4);
    Era::store(Era::CofferSeed,entry*8+1,6);
    Era::store(Era::CofferSeed,entry*8+4,1 << 16);
    int xp = who->experience;
    check(Era::openChest(who,chest,coffer,false) && gold == 900 &&
          who->experience > xp && who->mana == oldMana, "AI converts spell points into experience");
    who->experience = xp;
    chest->objectIndex = 0;
    gold = 0;
    cell->objectIndex = 24;
    check(Era::visitLandmark(who, cell, loc, false) && gold == 100 && !who->currMobility &&
          who->GetPrimarySkill(ePriSkillAttack) == 1 && who->GetPrimarySkill(ePriSkillDefense) == 2,
          "alms help only with missing resources and minimal skills");
    who->currMobility = 500;
    gold = 0;
    check(Era::visitLandmark(who, cell, loc, false) && !gold && who->currMobility == 500,
          "alms granted once per hero");
    Era::store(Era::PersonalState, (who->id*100+24)*8, 0);
    gold = originalGold;

    cell->objectIndex = 14;
    who->SetSS(eSecSkillSchoolOfAirMagic, 1);
    check(Era::visitLandmark(who, cell, loc, false) &&
          who->SSLevel[eSecSkillSchoolOfAirMagic] == 3, "temporary Expert Air Magic");
    Era::expireSkills();
    check(who->SSLevel[eSecSkillSchoolOfAirMagic] == 1, "restore exact mushroom mastery");
    Era::store(Era::PersonalState, (who->id*100+14)*8, 0);

    cell->objectIndex = 8;
    gold = 0;
    who->add_to_backpack(type_artifact(SpellID(15)), -1);
    who->add_to_backpack(TArtifact(7), -1);
    who->add_to_backpack(TArtifact(53), -1);
    who->add_to_backpack(TArtifact(53), -1);
    check(Era::visitLandmark(who, cell, loc, false) && gold == 2330 &&
          who->get_backpack(0).type == 7 && who->get_backpack(1).type == 53 &&
          who->get_backpack(2).type == eArtifactNone,
          "merchant sells the scroll then one amulet and skips AI troop trades");
    check(Era::visitLandmark(who, cell, loc, false) && gold == 4160 &&
          who->get_backpack(0).type == 7 && who->get_backpack(1).type == eArtifactNone,
          "a second visit sells the remaining duplicate");
    gold = originalGold;

    cell->objectIndex = 20;
    who->heroArmy.armies[0] = eCreatureCentaur;
    who->heroArmy.numTroops[0] = 77;
    check(Era::visitLandmark(who, cell, loc, false) && who->heroArmy.armies[0] == eCreaturePikeman &&
          who->heroArmy.numTroops[0] == 77, "altar converts non-native stacks without losing troops");
    who->heroArmy.armies[0] = eCreatureCentaur;
    check(Era::visitLandmark(who, cell, loc, false) && who->heroArmy.armies[0] == eCreatureCentaur,
          "altar closed until next week");
    Era::store(Era::LandmarkState, Era::tile(loc)*8, 0);

    cell->objectIndex = 22;
    int key = who->id*100*8;
    who->currMobility = 201;
    check(Era::visitLandmark(who, cell, loc, false) && !who->currMobility &&
          Era::read(Era::PersonalState, key+22*8) >= 27, "Forgotten Shrine stores a pending blessing");
    cell->objectIndex = 2;
    Era::visitLandmark(who, cell, loc, false);
    cell->objectIndex = 48;
    Era::visitLandmark(who, cell, loc, false);
    cell->type = FOUNTAIN_OF_FORTUNE;
    cell->objectIndex = 0;
    Era::visitLandmark(who, cell, loc, false);
    who->mana = 44;
    who->moraleBonus = who->luckBonus = 0;
    Era::prepareBlessings(who, NULL);
    check(who->GetPrimarySkill(0) == 3 && who->GetPrimarySkill(1) == 4 &&
          who->mana == 44 && who->luckBonus == 3 && who->moraleBonus == 3 &&
          Era::read(Era::PersonalState, key+48*8) == 3 &&
          Era::read(Era::PersonalState, key+30*8) == 2 &&
          Era::read(Era::PersonalState, key+2*8) == 2, "AI drinks Hydromel and Venus, saves Berserker");
    combatManager* battle = new combatManager;
    battle->Heroes[0] = who;
    battle->Heroes[1] = NULL;
    battle->m_magicTerrain = MAGIC_TERRAIN_INVALID;
    battle->numArmies[0] = 2;
    Era::store(Era::PersonalState, key+22*8, eSpellBless);
    for (int i = 0; i < 2; ++i) {
        army& a = battle->Armies[0][i];
        a.armyType = i ? TCreatureType(56) : eCreaturePikeman;
        a.numTroops = 5;
        a.numSpellInfluences = 0;
        memset(a.spellInfluence, 0, sizeof(a.spellInfluence));
    }
    Era::castPrayers(*battle);
    check(battle->Armies[0][0].get_spell_time(eSpellBless) == 50 &&
          battle->Armies[0][0].spell_level[eSpellBless] == eMasteryExpert &&
          !battle->Armies[0][1].get_spell_time(eSpellBless), "shrine Bless skips undead");
    delete battle;
    who->AdjustPrimarySkill(0, 1);
    who->ApplyBattleWinTemps();
    Era::finishBlessings();
    check(who->GetPrimarySkill(0) == 2 && who->GetPrimarySkill(1) == 2 &&
          !Era::read(Era::PersonalState, key+22*8) && !who->moraleBonus && !who->luckBonus,
          "blessings expire while preserving a level gained during combat");
    Era::prepareBlessings(NULL, who);
    Era::finishBlessings();
    check(Era::read(Era::PersonalState, key+30*8) == 1 &&
          Era::read(Era::PersonalState, key+2*8) == 2 && who->GetPrimarySkill(0) == 2,
          "AI defender uses one dose without a combat window");
    Era::store(Era::PersonalState, key+30*8, 0);
    Era::store(Era::PersonalState, key+48*8, 0);
    Era::store(Era::PersonalState, key+2*8, 0);
    Era::store(Era::KarmicBattles,who->id,28);
    int before = who->experience;
    Era::beginKarma(who, false);
    Era::endKarma(who,true,false);
    check(who->experience == before+900, "AI karmic victory awards quadratic experience");
    Era::beginKarma(who,true);
    Era::endKarma(who,false,false);
    check(Era::read(Era::KarmicBattles,who->id) == 1, "karma resets on defeat");
    Era::store(Era::KarmicBattles,who->id,0);
    gpGame->day = day;
    gpGame->week = week;
    gpGame->month = month;
    *who = old;
    cell->type = previous;
    cell->objectIndex = extra;
}

static void checkAdventureMagic()
{
    hero* who = gpGame->GetHero(eHeroRion);
    hero old = *who;
    who->initialize(eHeroRion);
    who->heroArmy = armyGroup();
    who->playerOwner = 5;
    who->mapX = who->mapY = 12;
    who->mapZ = 0;
    who->mana = 2000;
    who->SetPrimarySkill(ePriSkillPower, 12);
    who->SSLevel[eSecSkillSchoolOfEarthMagic] = eMasteryExpert;
    who->AddSpell(eSpellSummonEarthElemental);
    int cost = akSpellTraits[eSpellSummonEarthElemental].m_manaCost[3];
    check(Era::bookCost(*who, eSpellSummonEarthElemental, cost, true, -1) == cost*10 &&
          Era::bookCost(*who, eSpellSummonEarthElemental, cost, false, -1) == cost &&
          Era::bookCost(*who, eSpellMagicBolt, 5, true, -1) == 5,
          "adventure summons show ten times the combat price");
    check(Era::summon(who, -1, false) && who->mana == 2000-cost*10 &&
          who->heroArmy.armies[0] == eCreatureEarthElemental && who->heroArmy.numTroops[0] == 48,
          "AI summons at Expert Earth Magic");
    check(Era::summon(who, -1, false) && who->mana == 2000-cost*10 &&
          who->heroArmy.numTroops[0] == 48, "one summoning per week");
    Era::store(Era::SummonedWeek, who->id, 0);
    int i;
    for (i = 0; i < kNumSpells; ++i)
        who->SetSpellAccess(SpellID(i), false, false);
    Era::foundSpellbook(who, type_point(12,12,0), false);
    int spells = 0;
    for (i = 0; i < kNumSpells; ++i)
        spells += who->is_in_spellbook(SpellID(i));
    check(spells >= 6 && spells <= 11 && !who->is_in_spellbook(eSpellTitansLightningBolt),
          "map books contain distinct ordinary spells");
    Era::store(Era::RuneSpell, 7, eSpellViewEarth);
    who->mana = 3;
    Era::obelisk(who, 7, false);
    char hint[512] = "Obelisk";
    Era::runeHint(hint,7);
    check(who->mana == 13 && strstr(hint, akSpellTraits[eSpellViewEarth].m_name),
          "remembered rune and AI alternative");
    Era::store(Era::RuneSpell, 7, 0);
    *who = old;
}

static void checkCalendar()
{
    int original[4];
    int i;
    for (i = 0; i < 4; ++i)
        original[i] = Era::read(Era::WeekSchedule,i);
    int id = eCreaturePikeman;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[id];
    int attack = t.attackSkill, growth = t.growthRate;
    Era::store(Era::WeekSchedule,2,1);
    Era::store(Era::WeekSchedule,3,id);
    char text[512];
    check(Era::advanceWeek() == id && Era::refugee(eCreatureBoar) == id &&
          Era::weekMessage(text) && strstr(text,"Pikeman"),
          "forecast is applied to refugee camps and the weekly report");
    check(t.attackSkill == attack+attack/3 && t.growthRate == growth+growth/2 &&
          Era::read(Era::WeekSchedule,2) == 2, "weekly attack and growth boost, resources next");
    int resource = Era::read(Era::WeekSchedule,3);
    {
        TGzFile save("week-test.gz","wb6");
        check(Era::saveState(&save), "save the forecast and active week");
    }
    {
        TGzFile save("week-test.gz","rb");
        check(Era::loadState(&save) && t.attackSkill == attack+attack/3 &&
              t.growthRate == growth+growth/2 && Era::read(Era::WeekSchedule,3) == resource,
              "reloading a weekly effect cannot apply it twice");
    }
    check(Era::advanceWeek() == -1 && t.attackSkill == attack && t.growthRate == growth &&
          Era::refugee(eCreatureBoar) == eCreatureBoar && Era::production(resource,1000) == 2000 &&
          Era::production((resource+1)%7,1000) == 1000, "resource week restores all bonuses and doubles selected mines");
    Era::clearWeek();
    for (i = 0; i < 4; ++i)
        Era::store(Era::WeekSchedule,i,original[i]);
    hero* who = gpGame->GetHero(eHeroRion);
    hero old = *who;
    who->initialize(eHeroRion);
    who->SSLevel[eSecSkillMysticism] = 3;
    who->SetPrimarySkill(ePriSkillKnowledge,10);
    who->SSLevel[eSecSkillIntelligence] = eMasteryNone;
    who->playerOwner = 5;
    who->mana = 0;
    Era::recoverMystics();
    check(who->mana == 22, "AI gains twice the additional Mysticism regeneration");
    who->mana = 201;
    Era::recoverMystics();
    check(who->mana == 201, "Mysticism preserves excess mana");
    *who = old;
}

static void checkParty()
{
    hero* who = gpGame->GetHero(eHeroRion);
    hero old = *who;
    who->initialize(eHeroRion);
    who->playerOwner = 0;
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreatureImp,10,0);
    who->SetPrimarySkill(ePriSkillAttack,11);
    who->SetPrimarySkill(ePriSkillDefense,12);
    who->SetPrimarySkill(ePriSkillPower,8);
    who->SetPrimarySkill(ePriSkillKnowledge,14);
    who->mana = 240;
    check(who->equip_artifact(eArtifactCardsOfProphecy,eArtifactSlotMisc1),
          "equip Cards of Prophecy");
    for (int attempt = 0; attempt < 4; ++attempt) {
        Era::Cards session;
        session.draw(who,false);
        who->mana -= 3;
        session.restore();
        session.restore();
        check(who->GetPrimarySkill(0) == 11 && who->GetPrimarySkill(1) == 12 &&
              who->GetPrimarySkill(2) == 8 && who->GetPrimarySkill(3) == 14 &&
              who->mana == 240 - 3*(attempt+1), "prophecy restores only borrowed points");
    }
    check(who->equip_artifact(eArtifactHourglassOfTheEvilHour,eArtifactSlotMisc2),
          "equip Hourglass");
    hero* lord = gpGame->GetHero(eHeroRoland);
    int owner = lord->playerOwner;
    lord->playerOwner = -1;
    int allocation = gpGame->heroAllocInfo[eHeroRoland];
    gpGame->heroAllocInfo[eHeroRoland] = -1;
    std::bitset<8> previous = gpGame->m_heroPoolMap[eHeroRoland];
    gpGame->m_heroPoolMap[eHeroRoland].reset();
    hero* guest = Era::asmodeus(who,false);
    check(guest && guest != lord && guest->id == eHeroRoland && guest->numSSs == 10 &&
          guest->GetPrimarySkill(0) == 13 && guest->mana == 260 &&
          guest->heroArmy.get_creature_total(eCreatureImp) == 10 && lord->playerOwner == -1,
          "summon Asmodeus without recruiting another hero");
    if (guest) {
        check(!Era::collect(who,guest,true,false) && who->GetPrimarySkill(2)==7 &&
              Era::read(Era::AsmodeusPower,0)==1, "victory charges spell power and improves the substitute");
        who->heroArmy.Initialize();
        who->SetPrimarySkill(ePriSkillPower,1);
        check(Era::collect(who,guest,false,false)==3 &&
              !who->IsWieldingArtifact(eArtifactHourglassOfTheEvilHour) &&
              who->heroArmy.get_creature_total(eCreatureImp)==3,
              "loss replaces an empty army and surrenders the hourglass");
        delete guest;
    }
    Era::store(Era::AsmodeusPower,0,0);
    gpGame->m_heroPoolMap[eHeroRoland] = previous;
    gpGame->heroAllocInfo[eHeroRoland] = char(allocation);
    lord->playerOwner = char(owner);
    *who = old;
}

class TestBattle {
    combatManager* saved;
    int previous;
public:
    combatManager* battle;
    TestBattle()
    {
        saved = gpCombatManager;
        previous = gConfig.QuickCombat;
        gConfig.QuickCombat = 1;
        battle = new combatManager;
        gpCombatManager = battle;
        // No adjacent aura sources in this isolated two-stack combat.
        memset(battle->gAdjacentIndex,-1,sizeof(battle->gAdjacentIndex));
        battle->m_magicTerrain = MAGIC_TERRAIN_INVALID;
        battle->Heroes[0] = battle->Heroes[1] = NULL;
        battle->iPlayer[0] = 0;
        battle->iPlayer[1] = -1;
        battle->numArmies[0] = battle->numArmies[1] = 1;
        battle->InPlacementPhase = 0;
        int i;
        for (i = 0; i < COMBAT_GRID_CELLS; ++i) {
            battle->cell[i].armyGroup = -1;
            battle->cell[i].armyIndex = -1;
            battle->cell[i].attributes = 0;
            battle->cell[i].obstacleIndex = -1;
        }
        for (i = 0; i < combatManager::MAX_COMBAT_ARMIES; ++i) {
            battle->Armies[0][i].armyType = eCreatureNone;
            battle->Armies[1][i].armyType = eCreatureNone;
        }
    }
    ~TestBattle()
    {
        delete battle;
        gpCombatManager = saved;
        gConfig.QuickCombat = previous;
    }
};

static void checkReferenceRules()
{
    hero own,other;
    own.initialize(eHeroSolmyr);
    other.initialize(eHeroHalon);
    own.playerOwner=0;
    other.playerOwner=5;
    int i;
    for (i=0; i<sizeof(Recorded::resource)/sizeof(Recorded::resource[0]); ++i) {
        const Recorded::Resource& row=Recorded::resource[i];
        own.Level=row.level;
        own.SSLevel[eSecSkillSorcery]=row.mastery;
        int unit=row.resource==GOLD ? 100 : 1;
        int total=Era::enrich(&own,row.resource,5*unit);
        referenceCheck(total==(5+row.bonus)*unit,row.line,"Sorcery pickup");
    }
    for (i=0; i<sizeof(Recorded::mysticism)/sizeof(Recorded::mysticism[0]); ++i) {
        const Recorded::Mysticism& row=Recorded::mysticism[i];
        own.SSLevel[eSecSkillMysticism]=row.mastery;
        other.mana=row.mana;
        Era::FieldSkills combat;
        combat.begin(&own,&other,NULL,NULL);
        referenceCheck(other.mana==row.remaining,row.line,"Mysticism at battle start");
        int spent=other.mana>0 ? 1 : 0;
        other.mana-=spent;
        combat.finish(-1);
        referenceCheck(other.mana==row.mana-spent,row.line,"Restore only the withheld mana");
    }
}

static void checkReferenceCreatures()
{
    hero archer;
    archer.initialize(eHeroRislav); // Valeska
    archer.playerOwner=0;
    archer.SetPrimarySkill(ePriSkillAttack,0);
    archer.SetPrimarySkill(ePriSkillDefense,0);
    for (int i=0; i<sizeof(Recorded::creature)/sizeof(Recorded::creature[0]); ++i) {
        const Recorded::Creature& row=Recorded::creature[i];
        const TCreatureTypeTraits& original=akCreatureTypeTraits[row.unit];
        TCreatureTypeTraits t=original;
        bool applied=Era::specialty(row.level,row.unit,t);
        referenceCheck(applied && original.attackSkill==row.baseAttack &&
                       original.defenseSkill==row.baseDefense && original.level==row.tier &&
                       t.attackSkill-original.attackSkill==row.attack &&
                       t.defenseSkill-original.defenseSkill==row.defense &&
                       t.damageLowBound-original.damageLowBound==row.damage &&
                       t.damageHighBound-original.damageHighBound==row.damage &&
                       t.hitPoints-original.hitPoints==original.hitPoints*row.hpPercent/100,
                       row.line,"Creature specialty stats");
        if (row.unit==eCreatureLightCrossbowman || row.unit==eCreatureHeavyCrossbowman || row.unit==eCreaturePikeman) {
            archer.Level=row.level;
            TCreatureTypeTraits actual=original;
            archer.applyCreatureStatBonuses(TCreatureType(row.unit),&actual);
            const TCreatureTypeTraits& expected=row.unit==eCreaturePikeman ? original : t;
            referenceCheck(actual.attackSkill==expected.attackSkill && actual.defenseSkill==expected.defenseSkill &&
                           actual.hitPoints==expected.hitPoints && actual.damageLowBound==expected.damageLowBound &&
                           actual.damageHighBound==expected.damageHighBound && actual.speed==expected.speed,
                           row.line,"Valeska specialty and upgraded units");
        }
    }
}

static void checkReferenceBolts()
{
    TestBattle match;
    combatManager& battle=*match.battle;
    hero lead;
    lead.initialize(eHeroGier); // Orrin
    lead.playerOwner=0;
    Era::resetCareer(lead.id);
    battle.Heroes[0]=&lead;
    battle.turn_number=1;
    army& victim=battle.Armies[1][0];
    for (int i=0; i<sizeof(Recorded::magic)/sizeof(Recorded::magic[0]); ++i) {
        const Recorded::Magic& row=Recorded::magic[i];
        lead.SetPrimarySkill(ePriSkillPower,row.power);
        Era::setRank(&lead,eSecSkillEagleEye,row.eagle);
        Era::setRank(&lead,eSecSkillSiegeBallistics,row.ballistics);
        victim.Init(eCreaturePikeman,5000,NULL,COMBAT_DEFENDER,0,97,4);
        Era::fieldTraining(battle,false);
        Era::trainingRound(battle);
        int amount=(5000-victim.numTroops)*victim.sMonInfo.hitPoints+victim.residualDamage;
        referenceCheck(amount>=row.minimum && amount<=row.maximum,row.line,"Eagle Eye damage");
    }
    Era::clearTraining();
}

static void checkReferenceArtillery()
{
    checkReferenceCreatures();
    checkReferenceBolts();
    TestBattle match;
    combatManager& battle=*match.battle;
    hero lead;
    battle.Heroes[0]=&lead;
    battle.turn_number=1;
    army& machine=battle.Armies[0][0];
    army& victim=battle.Armies[1][0];
    int current=-1;
    for (int i=0; i<sizeof(Recorded::artillery)/sizeof(Recorded::artillery[0]); ++i) {
        const Recorded::Artillery& row=Recorded::artillery[i];
        if (row.hero!=current) {
            current=row.hero;
            Era::resetCareer(current);
            lead.initialize(THeroID(current));
            lead.playerOwner=0;
            lead.numSSs=0;
            memset(lead.SSOrder,0,sizeof(lead.SSOrder));
            memset(lead.SSLevel,0,sizeof(lead.SSLevel));
            if (!lead.IsWieldingArtifact(eArtifactBallista))
                check(lead.equip_artifact(eArtifactBallista,eArtifactSlotWarMachine1),
                      "Equip the reference hero with a Ballista");
            const THeroSpecificAbility& ability=akHeroSpecificAbilities[current];
            referenceCheck(ability.m_type==row.ability && ability.m_subject==row.subject,
                           row.line,"Original hero specialty");
        }
        lead.Level=row.level;
        lead.SetPrimarySkill(ePriSkillAttack,row.attack);
        Era::setRank(&lead,eSecSkillBattlefieldBallistics,row.artillery);
        Era::setRank(&lead,eSecSkillSiegeBallistics,row.ballistics);
        Era::setCareerValue(current,Era::MachineUpgrades+1,row.upgrade);
        machine.Init(eCreatureBallista,1,&lead,COMBAT_ATTACKER,0,52,1);
        victim.Init(eCreaturePikeman,5000,NULL,COMBAT_DEFENDER,0,97,4);
        Era::fieldTraining(battle,false);
        const Era::BattleTrainingResult* bonus=Era::fieldBonuses(&lead);
        referenceCheck(bonus && bonus->shots==row.shots && bonus->machines.efficiency==row.efficiency &&
                       bonus->volleyMin==row.minimum && bonus->volleyMax==row.maximum,
                       row.line,"Ballista training");
        // Draw the same game roll inside the independently recorded bounds.
        // One eligible target means SRandom(0,0) consumes no draw.
        SRand(i);
        int expected=SRandom(row.minimum,row.maximum);
        SRand(i);
        Era::trainingRound(battle);
        int amount=(5000-victim.numTroops)*victim.sMonInfo.hitPoints+victim.residualDamage;
        referenceCheck(amount==expected,row.line,"Opening shot damage");
    }
    // The trigger needs a living machine. Equipping the artifact alone
    // must not deal damage if the machine was destroyed before round one.
    victim.Init(eCreaturePikeman,5000,NULL,COMBAT_DEFENDER,0,97,4);
    machine.numTroops=0;
    Era::trainingRound(battle);
    check(victim.numTroops==5000 && victim.residualDamage==0,
          "A lost Ballista cannot take an opening shot");
    machine.numTroops=1;
    victim.armyType=TCreatureType(124);
    Era::trainingRound(battle);
    check(victim.numTroops==5000 && victim.residualDamage==0,
          "The reserved creature slot 124 is excluded from opening attacks");
    victim.armyType=eCreaturePikeman;
    hero enemy;
    enemy.initialize(eHeroSolmyr);
    enemy.playerOwner=5;
    check(enemy.equip_artifact(eArtifactEmblemOfCognizance,eArtifactSlotMisc2),
          "Equip the opposing hero with the Emblem");
    battle.Heroes[1]=&enemy;
    Era::trainingRound(battle);
    check(victim.numTroops==5000 && victim.residualDamage==0,
          "The opposing Emblem prevents opening shots");
    battle.Heroes[1]=NULL;
    if (Era::relicAvailable(142)) {
        check(lead.equip_artifact(TArtifact(142),eArtifactSlotMisc2),
              "Equip the Golden Arrow for a second opening shot");
        army& other=battle.Armies[1][1];
        other.Init(eCreaturePikeman,5000,NULL,COMBAT_DEFENDER,1,101,4);
        battle.numArmies[1]=2;
        Era::fieldTraining(battle,false);
        const Era::BattleTrainingResult* bonus=Era::fieldBonuses(&lead);
        if (bonus && bonus->volleyMin>0) {
            SRand(2306);
            int chosen=SRandom(0,1);
            int first=SRandom(bonus->volleyMin,bonus->volleyMax);
            int second=SRandom(bonus->volleyMin,bonus->volleyMax);
            SRand(2306);
            Era::trainingRound(battle);
            const army& hit=battle.Armies[1][chosen];
            const army& missed=battle.Armies[1][1-chosen];
            check(first!=second && (5000-hit.numTroops)*hit.sMonInfo.hitPoints+hit.residualDamage==first+second &&
                  missed.numTroops==5000 && missed.residualDamage==0,
                  "Golden Arrow rolls twice against one target");
        } else
            check(false,"Golden Arrow has an opening damage range");
        battle.numArmies[1]=1;
    }
    victim.Init(eCreaturePikeman,1,NULL,COMBAT_DEFENDER,0,97,4);
    battle.cell[97].armyGroup=1;
    battle.cell[97].armyIndex=0;
    battle.cell[97].iBodiesInHex=0;
    Era::trainingRound(battle);
    check(!victim.numTroops && victim.Is(creatureDead) && battle.cell[97].armyGroup==-1,
          "Lethal opening artillery clears the defeated stack");
    victim.Init(eCreaturePikeman,1,NULL,COMBAT_DEFENDER,0,97,4);
    Era::setRank(&lead,eSecSkillBattlefieldBallistics,0);
    Era::setRank(&lead,eSecSkillEagleEye,3);
    lead.SetPrimarySkill(ePriSkillPower,20);
    Era::fieldTraining(battle,false);
    Era::trainingRound(battle);
    check(victim.numTroops==1 && victim.residualDamage==victim.sMonInfo.hitPoints-1,
          "Eagle Eye's opening bolt leaves the final hit point");
    Era::clearTraining();
}

static void checkActions()
{
    check(Era::scrollHint(eSpellMagicBolt) && !Era::scrollHint(eSpellResurrection) &&
          !Era::scrollHint(eSpellSummonBoat) && !Era::scrollHint(eSpellClone),
          "scroll eligibility uses the active spell table");
    if (!Era::unitAvailable(eCreatureEarthMessenger))
        return;
    TestBattle match;
    combatManager* battle = match.battle;
    army& stack = battle->Armies[0][0];
    army& victim = battle->Armies[1][0];
    int i;
    stack.Init(eCreatureEarthMessenger,12,NULL,COMBAT_ATTACKER,0,87,1);
    victim.Init(eCreaturePikeman,3,NULL,COMBAT_DEFENDER,0,97,4);
    {
        hero caster=*gpGame->GetHero(eHeroRion);
        hero guard=*gpGame->GetHero(eHeroThorgrim);
        caster.id=eHeroRion;
        guard.id=eHeroThorgrim;
        battle->Heroes[0]=&caster;
        battle->Heroes[1]=&guard;
        int a=(caster.id*100+57)*8, d=(guard.id*100+57)*8;
        Era::store(Era::PersonalState,a+2,3);
        Era::store(Era::PersonalState,a+3,3);
        Era::store(Era::PersonalState,d+1,3);
        unsigned flags=victim.sMonInfo.attributes;
        int counters=victim.retaliationCount=1;
        victim.sMonInfo.attributes |= creatureFlyingArmy|creatureShootingArmy;
        battle->turn_number=1;
        battle->currControl=COMBAT_ATTACKER;
        Era::caveRound(*battle);
        Era::caveStrike(&stack,&victim);
        check(!victim.Is(creatureFlyingArmy) && !victim.Is(creatureShootingArmy),
              "voodoo lesson strips flight and shooting after melee");
        check(victim.retaliationCount==counters+1,"combat lesson restores a retaliation");
        battle->bSpellsCast[0]=1;
        Era::caveSpell(*battle,eSpellBless,87);
        check(!battle->bSpellsCast[0],"extra spell on the first round");
        battle->bSpellsCast[0]=1;
        Era::caveSpell(*battle,eSpellBless,87);
        check(battle->bSpellsCast[0]!=0,"hermit grants only one extra cast");
        Era::store(Era::PersonalState,a+2,0);
        Era::store(Era::PersonalState,a+3,0);
        Era::store(Era::PersonalState,d+1,0);
        victim.sMonInfo.attributes=flags;
        victim.retaliationCount=counters;
        battle->Heroes[0]=battle->Heroes[1]=NULL;
        Era::caveRound(*battle);
    }
    stack.retaliationCount = 4;
    Era::actionSetup(*battle,type_point(3,3,0));
    Era::transform(&stack,NULL);
    check(stack.armyType != eCreatureEarthMessenger && stack.numTroops > 0 &&
          stack.origPos==1 && stack.retaliationCount==4 && battle->cell[87].get_army() == &stack,
          "first transformation keeps army slot, occupied hex and counters");
    victim.numTroops = 0;
    Era::transform(&stack,&victim);
    check(stack.armyType == eCreaturePikeman, "mimic a defeated stack");
    Era::restoreForms(*battle);
    check(stack.armyType == eCreatureEarthMessenger && stack.numTroops == 12 &&
          stack.origNumTroops == 12, "recover full stack without rounding drift");

    hero* who = gpGame->GetHero(eHeroRion);
    hero old = *who;
    who->initialize(eHeroRion);
    who->playerOwner = 0;
    Era::resetCommander(who->id);
    Era::Commander c = {0};
    check(Era::commanderState(who,c) && c.status == 1 && c.faction == 0 &&
          c.equipment[0] == -1 && c.abilities == 32, "Paladin begins with unlimited retaliation");
    Era::commanderXP(who,1000,false);
    check(Era::commanderState(who,c) && c.experience == 1500 && c.level == 1,
          "Paladin receives one and a half times the hero award");
    check(Era::commanderVisit(who,Era::WitchLesson,NULL,1,false) &&
          !Era::commanderVisit(who,Era::WitchLesson,NULL,1,false), "commander learns shooting once");
    check(Era::commanderVisit(who,Era::PowerStone,NULL,7,false), "opal grants a new ability");
    Era::commanderState(who,c);
    c.equipment[0] = 146;
    Era::saveCommander(who->id,c);
    Era::carryHero(who->id);
    Era::resetCommander(who->id);
    Era::transferHero(who->id);
    Era::CommanderStatsResult stats;
    check(Era::commanderStats(who,stats) && stats.attack >= 10 && stats.spell == eSpellCure &&
          stats.additional == eSpellBless && stats.ranged && stats.unlimited, "campaign retains commander skills and gear");
    battle->Heroes[0] = who;
    battle->currControl = COMBAT_ATTACKER;
    battle->currArmyGroup = COMBAT_ATTACKER;
    battle->currArmyIndex = 1;
    Era::putCommanders(*battle);
    army& npc = battle->Armies[0][1];
    check(battle->numArmies[0] == 2 && npc.armyType == eCreatureCommanderAttacker &&
          npc.Is(creatureSummoned) && npc.Is(creatureShootingArmy) && npc.sMonInfo.hitPoints == stats.hp &&
          npc.retaliationCount >= 1000 && npc.origPos == -1 && Era::commanderSpell(npc) == eSpellCure,
          "commander gets a separate combat hex and no map slot");
    Era::finishCommanders(*battle);
    check(Era::commanderState(who,c) && c.battles[0] == 1, "surviving commander gains gear experience");
    Era::putCommanders(*battle);
    army& dead = battle->Armies[0][2];
    dead.numTroops = 0;
    dead.sMonInfo.attributes |= creatureDead;
    army* recycled = battle->AddArmy(COMBAT_ATTACKER,eCreaturePikeman,3,121,creatureSummoned,0);
    check(recycled == &dead && Era::commanderSpell(dead) < 0, "a recycled summoned slot loses commander abilities");
    Era::finishCommanders(*battle);
    check(Era::commanderState(who,c) && c.status == 2 && !c.battles[0], "fallen commander loses gear experience");
    Era::commanderXP(who,5000,false);
    check(Era::commanderVisit(who,Era::Sanctuary,NULL,0,false) &&
          Era::commanderState(who,c) && c.status == 1 && c.experience == 1500,
          "sanctuary revives commander without experience for missed fights");
    Era::resetCommander(who->id);
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreaturePikeman,1,0);
    Era::resetHench(who->id);
    check(!Era::selectHench(who,0,true) && who->heroArmy.numTroops[0]==1,
          "henchman selection keeps the last troop");
    who->heroArmy.Add(eCreatureCentaur,8,1);
    Era::Henchman n;
    check(Era::selectHench(who,1,true) && who->heroArmy.numTroops[1]==7 &&
          Era::henchState(who->id,n) && n.unit==eCreatureCentaur, "enlist one centaur");
    check(Era::selectHench(who,0,true) && who->heroArmy.numTroops[1]==8 &&
          who->heroArmy.armies[0]==eCreatureNone, "return the old henchman to its stack");
    for (i=0;i<7;++i)
        if (i!=1) who->heroArmy.Add(TCreatureType(eCreatureUnicorn+i),2,i);
    check(!Era::selectHench(who,1,true) && who->heroArmy.numTroops[1]==8 &&
          Era::henchState(who->id,n) && n.unit==eCreaturePikeman, "reject a replacement that would discard a henchman");
    Era::HenchStatsResult hs;
    check(Era::henchStats(who,hs,true) && hs.health>=50 && hs.level>0, "calculate henchman stats");
    battle->combatTown = NULL;
    int slot = battle->numArmies[0];
    Era::putHenchmen(*battle);
    army& recruit = battle->Armies[0][slot];
    check(recruit.armyType == eCreaturePikeman && recruit.origPos==-1 &&
          recruit.sMonInfo.hitPoints>=akCreatureTypeTraits[eCreaturePikeman].hitPoints+50,
          "deploy henchman separately from the army");
    who->experience += 10000;
    Era::finishHenchmen(*battle);
    check(Era::henchState(who->id,n) && n.experience>=11 && n.experience<=15 && n.stackXP==8750,
          "henchman receives battle experience and capped stack training");
    Era::carryHero(who->id);
    Era::resetHench(who->id);
    Era::transferHero(who->id);
    check(Era::henchState(who->id,n) && n.unit==eCreaturePikeman && n.stackXP==8750,
          "campaign transfer persists henchman training");
    slot = battle->numArmies[0];
    Era::putHenchmen(*battle);
    battle->Armies[0][slot].numTroops=0;
    Era::finishHenchmen(*battle);
    check(Era::henchState(who->id,n) && n.status==3 && !n.stackXP && Era::raiseHench(who,false),
          "fallen henchman loses stack experience and can be revived");
    Era::resetHench(who->id);
    Era::resetRanks();
    *who = old;
}

static void checkWeeklyGear()
{
    hero* who = gpGame->GetHero(eHeroRion);
    hero old = *who;
    who->initialize(eHeroRion);
    who->playerOwner = 0;
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreatureSkeleton,20,0);
    long gold = gpGame->player[0].resources[GOLD];
    gpGame->player[0].resources[GOLD] = 0;
    check(who->equip_artifact(eArtifactDeadMansBoots,eArtifactSlotFeet) &&
          who->equip_artifact(eArtifactSurcoatOfCounterpoise,eArtifactSlotShoulders) &&
          who->equip_artifact(eArtifactBirdOfPerception,eArtifactSlotMisc1) &&
          who->equip_artifact(eArtifactEmblemOfCognizance,eArtifactSlotMisc2),
          "equip weekly artifacts");
    Era::weeklyGear(who,false);
    check(who->heroArmy.armies[0] == eCreatureSkeletonWarrior &&
          who->heroArmy.armies[1] == eCreatureRoyalGriffin && who->heroArmy.numTroops[1]==12,
          "boots upgrade skeletons and surcoat doubles griffins");
    check(gpGame->player[0].resources[GOLD] == 960 && who->get_backpack(0).type == eArtifactDeadMansBoots,
          "emblem counts new troops and boots give one spare");
    Era::weeklyGear(who,false);
    check(who->get_backpack(1).type == eArtifactNone, "no duplicate spare boots");
    who->remove_artifact(eArtifactSlotShoulders);
    who->SetSS(eSecSkillDiplomacy,0);
    check(who->equip_artifact(eArtifactStatesmansMedal,eArtifactSlotNeck) &&
          who->equip_artifact(eArtifactAmbassadorsSash,eArtifactSlotShoulders) &&
          who->equip_artifact(eArtifactDiplomatsRing,eArtifactSlotRightRing), "three diplomacy items");
    long strength = 300;
    check(Era::negotiate(who,strength)==3 && strength==900, "diplomacy applies to level and strength");
    strength = LONG_MAX;
    check(Era::negotiate(who,strength)==3 && strength==LONG_MAX, "diplomacy strength saturates");
    if (Era::unitAvailable(eCreatureCommanderAttacker)) {
        Era::configureGear(false);
        int packed = Era::read(Era::GearSeed,1);
        int skill = (packed>>12)-1;
        check(unsigned(skill)<kNumSecSkills && (packed&15)==4, "uniform commander item assignment");
        if (unsigned(skill)<kNumSecSkills) {
            who->SetSS(skill,0);
            int raw = who->GetStoredPrimarySkill(ePriSkillAttack);
            int bonus = (packed>>4)&7;
            check(who->equip_artifact(eArtifactAxeOfSmashing,eArtifactSlotRightHand) &&
                  who->GetStoredPrimarySkill(ePriSkillAttack)==raw+bonus && who->SSLevel[skill]==1,
                  "hero equips a commander axe");
            Era::configureGear(true);
            who->remove_artifact(eArtifactSlotRightHand);
            check(!who->SSLevel[skill] && who->GetStoredPrimarySkill(ePriSkillAttack)==raw,
                  "reloading preserves reversible item bonuses");
            who->SetSS(skill,2);
            who->equip_artifact(eArtifactAxeOfSmashing,eArtifactSlotRightHand);
            who->remove_artifact(eArtifactSlotRightHand);
            check(who->SSLevel[skill]==3, "expert rank learned from gear becomes permanent");
        }
    }
    gpGame->player[0].resources[GOLD] = gold;
    *who = old;
}

static void checkMithril()
{
    NewfullMap& map = gpGame->worldMap;
    type_point p(6,7,0);
    NewmapCell* cell = map.cell(p);
    cell->type = MINE;
    cell->extraInfo = 0;
    cell->object_type_index = 804;
    cell->is_trigger = true;
    gpGame->minePool.resize(1);
    gpGame->minePool[0].playerOwner = 5;
    gpGame->minePool[0].type = GOLD;
    Era::store(Era::Mithril,5,6);
    check(!Era::enhance(cell,p,5,false) && Era::read(Era::Mithril,5) == 6, "mine upgrade is all or nothing");
    Era::store(Era::Mithril,5,17);
    const int normal = Era::mineYield(0,GOLD,1000);
    check(Era::enhance(cell,p,5,false) && !Era::enhance(cell,p,5,false) &&
          Era::read(Era::Mithril,5)==10 && Era::mineYield(0,GOLD,1000)==normal*2,
          "gold mine upgrade cost and non-stacking bonus");
    Era::ageMines();
    {
        TGzFile save("state-test.gz","wb6");
        check(Era::saveState(&save), "save active improvements");
    }
    Era::clearState();
    {
        TGzFile save("state-test.gz","rb");
        check(Era::loadState(&save) && Era::read(Era::Mithril,5)==10 &&
              Era::read(Era::MineBoost,0)==6, "reload balance and remaining mine days");
    }
    for (int i=0; i<5; ++i)
        Era::ageMines();
    check(Era::mineYield(0,GOLD,1000)==normal*2, "mine pays double on day seven");
    Era::ageMines();
    check(Era::mineYield(0,GOLD,1000)==normal, "mine reverts on day eight");
    gpGame->minePool.clear();
    gpGame->townPool.resize(1);
    gpGame->townPool[0].playerOwner = 5;
    cell->type = TOWN;
    check(Era::enhance(cell,p,5,false,8) && Era::siegeTerrain(0,0) == CURSED_GROUND &&
          Era::read(Era::Mithril,5)==7, "three-bar siege terrain");
    gpGame->townPool.clear();
    Era::store(Era::TownTerrain,0,0);
    hero* who = gpGame->GetHero(eHeroHester);
    hero old(*who);
    who->playerOwner = 5;
    who->mapX = 7; who->mapY = 8; who->mapZ = 0;
    cell->type = WITCH_HUT;
    cell->extraInfo = 0;
    cell->set_witch_skill(eSecSkillNavigation);
    check(!Era::enhance(cell,p,5,false), "unvisited huts cannot be rerolled");
    cell->SetCellVisited(5);
    check(Era::enhance(cell,p,5,false) && cell->get_witch_skill() != eSecSkillNavigation &&
          cell->PlayerKnowsCell(5) && Era::read(Era::Mithril,5)==5, "replace only the lesson in a visited hut");
    cell->type = WATER_WHEEL;
    cell->extraInfo = 0;
    check(Era::enhance(cell,p,5,false) && !Era::read(Era::Mithril,5), "enhance adjacent water wheel");
    cell->set_wheel_gold(1000);
    Era::refreshMill(cell);
    check(cell->get_wheel_gold()==2000, "enhanced weekly delivery");
    cell->type = CAMPFIRE;
    Era::store(Era::MithrilCache,804,5);
    check(Era::takeMithril(who,cell,false) && !Era::takeMithril(who,cell,false) &&
          Era::read(Era::Mithril,5)==5, "campfire with Mithril cannot pay twice");
    Era::store(Era::EnhancedSite,804,0);
    cell->is_trigger = false;
    cell->type = NOTHING;
    cell->object_type_index = -1;
    cell->extraInfo = 0;
    *who = old;
}

// Load mutually exclusive rule combinations without modifying the test
// runner's installed configuration. Each callback runs its own scenario.
static void testProfile(const char* modules, void (*run)())
{
    Era::endScenario();
    char tmp[MAX_PATH], dir[MAX_PATH];
    DWORD length = GetTempPathA(MAX_PATH,tmp);
    if (!length || length > 150 || !GetTempFileNameA(tmp,"era",0,dir) ||
        !DeleteFileA(dir) || !CreateDirectoryA(dir,NULL)) {
        check(false,"create temporary rule profile");
        return;
    }
    std::string path(dir);
    FILE* config = fopen((path+"\\era.cfg").c_str(),"wb");
    if (config) {
        fputs(modules,config);
        fclose(config);
    }
    SetEnvironmentVariableA("H3ERA_PROFILE",dir);
    bool ok = config && Era::setupProfile() && Era::preflightProfile();
    check(ok,modules);
    if (ok) {
        Era::beginScenario(false);
        run();
        Era::endScenario();
    }
    SetEnvironmentVariableA("H3ERA_PROFILE",NULL);
    Era::setupProfile();
    DeleteFileA((path+"\\era.cfg").c_str());
    DeleteFileA((path+"\\era.log").c_str());
    RemoveDirectoryA((path+"\\Games").c_str());
    RemoveDirectoryA((path+"\\random_maps").c_str());
    check(RemoveDirectoryA(dir)!=0,"release temporary rule profile");
}

static void checkSpellSpecialists()
{
    bool prayer = false, slayer = false, ordinary = true, expanded = true;
    for (int id = 0; id < kNumHeroes; ++id) {
        const THeroSpecificAbility& skill = akHeroSpecificAbilities[id];
        if (skill.m_type != eHeroAbilitySpell ||
            (skill.m_subject != eSpellPrayer && skill.m_subject != eSpellSlayer))
            continue;
        hero caster;
        caster.initialize(THeroID(id));
        SpellID spell = SpellID(skill.m_subject);
        if (spell == eSpellPrayer)
            prayer = true;
        else
            slayer = true;
        for (int level = 0; level < kNumCreatureLevels; ++level) {
            int bonus = spell == eSpellPrayer ? 3 - level / 2 : max(0, 4 - level);
            if (caster.GetHeroSpellBonus(spell, level, 5) != bonus)
                ordinary = false;
        }
        for (int unit = eCreatureSupremeArchangel; unit <= eCreatureDracolich; ++unit) {
            int level = akCreatureTypeTraits[unit].level;
            if (level >= kNumCreatureLevels && caster.GetHeroSpellBonus(spell, level, 5) != 0)
                expanded = false;
        }
        if (caster.GetHeroSpellBonus(spell, -1, 5) != 0)
            expanded = false;
    }
    check(prayer && slayer && ordinary, "Prayer and Slayer specialties at the seven original levels");
    check(expanded, "spell specialists give no tier bonus past the end of the creature table");
}

static void checkRosterAI()
{
    hero leader;
    leader.initialize(eHeroGier);
    leader.playerOwner = 5; // Computer opponent from startingPlayers().
    leader.Level = 1;
    leader.experience = 0;
    leader.heroArmy.Initialize();
    leader.heroArmy.Add(eCreaturePikeman, 20, 0);
    armyGroup empty;
    do_monster_join_dialog(&leader, empty, false);
    do_monster_join_dialog(&leader, eCreaturePikeman, 0);
    check(!empty.HasCreatures() && leader.heroArmy.get_creature_total() == 20,
          "Empty join offers do not open a window or change the hero's army");

    bool exchange = true;
    bool survived = true;
    int neutral = 0;
    for (int id = eCreatureSupremeArchangel; id <= eCreatureDracolich; ++id) {
        TCreatureType type = TCreatureType(id);
        if (gpGame->get_creature_alignment(type) == eTownNeutral) {
            ++neutral;
            armyGroup offered(type, 20);
            type_AI_creature_swapper swapper;
            long ordinary = swapper.get_swap_value(&leader, &offered, NULL, false);
            long alliance = swapper.get_swap_value(&leader, &offered, NULL, true);
            if (ordinary != alliance || offered.get_creature_total(type) != 20 ||
                leader.heroArmy.get_creature_total(eCreaturePikeman) != 20) {
                printf("Unexpected neutral swap for unit %d: %ld, %ld\n", id, ordinary, alliance);
                exchange = false;
            }
        }
        // Exercise the actual auto-combat resolver with an empty gap
        // before the last stack. Swapping sides also changes the hero.
        for (int side = 0; side < 2; ++side) {
            for (int round = 0; round < 3; ++round) {
                armyGroup force[2];
                int count = round == 2 ? 200 : 5;
                int pikemen = round == 0 ? 200 : 1;
                force[side].Add(type, count, 6);
                force[1 - side].Add(eCreaturePikeman, pikemen, 2);
                SRand(2306 + 6 * id + 3 * side + round);
                AI_auto_combat(&leader, NULL, force[0], force[1], NULL, NULL);
                int left = force[side].get_creature_total(type);
                int right = force[1 - side].get_creature_total(eCreaturePikeman);
                if (left < 0 || left > count || right < 0 || right > pikemen ||
                    (left && right) || (round == 2 && !left) ||
                    left != force[side].get_creature_total() ||
                    right != force[1 - side].get_creature_total()) {
                    printf("Invalid auto combat for unit %d side %d round %d: %d and %d\n",
                           id, side, round, left, right);
                    survived = false;
                }
            }
        }
    }
    check(neutral > 0 && exchange, "Angelic Alliance leaves neutral WoG troops outside the town mask");
    check(survived, "Auto combat preserves valid survivors with all 47 WoG units on either side");

    // An AI victory clears the defeated array before the original
    // Necromancy calculation. None of its seven slots is a creature.
    leader.heroArmy.Initialize();
    leader.heroArmy.Add(eCreatureArchangel, 20, 1);
    leader.SSLevel[eSecSkillNecromancy] = eMasteryExpert;
    armyGroup foe;
    foe.Add(eCreaturePikeman, 1, 6);
    check(AI_quick_combat(&leader, NULL, foe, NULL, NULL) && !foe.HasCreatures()
          && leader.heroArmy.get_creature_total(eCreatureSkeleton) == 1,
          "AI Necromancy handles an emptied army without reading creature -1");
}

static void checkCrossoverArmy()
{
    t_scenario scenario;
    armyGroup source, next;
    source.Initialize();
    source.Add(eCreaturePikeman, 20, 0);
    source.Add(eCreatureSupremeArchangel, 2, 1);
    source.Add(eCreatureDracolich, 3, 2);
    source.Add(eCreatureTroll, 4, 3);

    scenario.m_crossoverCreatures.set();
    scenario.copyCrossoverArmy(source, next);
    check(next.get_creature_total() == 24 && next.get_creature_total(eCreatureTroll) == 4 &&
          source.get_creature_total() == 29,
          "Campaign allows every original unit without indexing the mask with WoG IDs");
    scenario.m_crossoverCreatures.reset(eCreaturePikeman);
    scenario.copyCrossoverArmy(source, next);
    check(next.get_creature_total() == 4 && next.get_creature_total(eCreatureTroll) == 4,
          "A listed stack after an expansion unit still crosses to the next scenario");
    scenario.m_crossoverCreatures.reset();
    scenario.copyCrossoverArmy(source, next);
    check(next.get_creature_total() == 0,
          "An empty campaign selection leaves the starting army fallback available");
}

// A WoG stack can enter combat even when the optional balance and GEM
// modules are disabled. Drive army::Init and the combat decisions that
// consume the resulting state, in addition to checking CRTRAITS.
static void checkExpansionCombat()
{
    checkCrossoverArmy();
    checkSpellSpecialists();
    checkRosterAI();
    TestBattle match;
    combatManager& battle = *match.battle;
    army& actor = battle.Armies[0][0];
    army& target = battle.Armies[1][0];
    target.Init(eCreaturePikeman, 40, NULL, COMBAT_DEFENDER, 0, 100, 4);
    bool firing = true;
    for (int id = eCreatureSupremeArchangel; id <= eCreatureDracolich; ++id) {
        actor.Init(TCreatureType(id), 2, NULL, COMBAT_ATTACKER, 0, 87, 1);
        bool hasAmmo = akCreatureTypeTraits[id].numShots > 0;
        if (actor.can_shoot(NULL) != hasAmmo) {
            printf("unexpected ranged status for unit %d\n",id);
            firing = false;
        }
        actor.sMonInfo.numShots = 0;
        if (actor.can_shoot(NULL))
            firing = false;
    }
    check(firing, "all 47 expansion stacks use their ammunition and stop firing when empty");

    actor.Init(eCreatureDracolich, 2, NULL, COMBAT_ATTACKER, 0, 87, 1);
    check(actor.Is(creatureFlyingArmy) && actor.can_shoot(NULL)
          && actor.Is(creatureFireballAttack) && battle.ShotIsNotOptimal(&actor, &target),
          "Dracoliches can fire a long-range death cloud from the starting hex");
    actor.Init(eCreatureLavaSharpshooter, 2, NULL, COMBAT_ATTACKER, 0, 87, 1);
    check(actor.can_shoot(NULL) && !battle.ShotIsNotOptimal(&actor, &target)
          && !battle.ShotIsThroughWall(&actor, 87, 100),
          "Lava Sharpshooters ignore the range and wall penalties");

    actor.Init(eCreatureSupremeArchangel, 2, NULL, COMBAT_ATTACKER, 0, 87, 1);
    target.numTroops = 5;
    check(actor.sMonInfo.m_numSpells == 2 && actor.can_cast_resurrect()
          && actor.get_resurrection_size(&target) == 200 / target.sMonInfo.hitPoints,
          "Supreme Archangels have two 100-HP resurrection casts per stack member");
    target.numTroops = 39;
    check(actor.get_resurrection_size(&target) == 1, "resurrection cannot exceed the starting stack");
    actor.sMonInfo.m_numSpells = 0;
    check(!actor.can_cast_resurrect(), "resurrection is unavailable without a cast");

    actor.Init(eCreatureGhostBehemoth, 2, NULL, COMBAT_ATTACKER, 0, 87, 1);
    check(actor.retaliationCount == 2 && Era::monsterArmor(actor.armyType, 33) == 0,
          "Ghost Behemoths counter twice and ignore defense without Enhanced Monsters");
    check(Era::fliesBack(eCreatureDarknessDragon) && !Era::fliesBack(eCreatureDiamondDragon)
          && Era::isDevil(eCreatureHellBaron) && !Era::isDevil(eCreatureLordOfThunder),
          "Darkness Dragons return after striking and Hell Barons teleport");
    check(get_spell_work_chance(eSpellMagicBolt, eCreatureDarknessDragon, NULL, NULL) == 0
          && get_spell_work_chance(eSpellMagicBolt, eCreatureDiamondDragon, NULL, NULL) == 0
          && get_spell_work_chance(eSpellMagicBolt, eCreatureDracolich, NULL, NULL) == 0.8f
          && get_spell_work_chance(eSpellBless, eCreatureDracolich, NULL, NULL) == 0,
          "WoG dragon immunities, hostile spell resistance and undead exclusion");
    armyGroup team;
    team.Add(eCreatureSupremeArchangel, 1, 0);
    team.Add(eCreatureGhostBehemoth, 1, 1);
    team.Add(eCreatureHellBaron, 1, 2);
    team.Add(eCreatureDracolich, 1, 3);
    check(Era::influence(&team, Era::MoraleAura) == 2 && Era::influence(&team, Era::LuckAura) == 2
          && Era::influence(&team, Era::MoralePenalty) == 1 && Era::influence(&team, Era::LuckPenalty) == 2,
          "WoG morale and luck auras work without the GEM module");
    team.Add(eCreatureBloodDragon, 1, 4);
    check(Era::influence(&team, Era::MoralePenalty) == 2, "use the strongest enemy morale penalty");
}

static void checkNeutralTown()
{
    if (!Era::unitAvailable(eCreatureWerewolf)) {
        check(!Era::neutralTown() && gDwellingType[eTownConflux][0]==eCreaturePixie,
              "neutral town skips stock installation");
        return;
    }
    check(Era::neutralTown() && gDwellingType[eTownConflux][0]==eCreatureHalfling &&
          UpgradedCreatureType(eCreatureWerewolf)==eCreatureTroll &&
          get_base_creature(eCreatureRustDragon)==eCreatureGorynych,"neutral town upgrades");
    check(akCreatureTypeTraits[eCreatureFireMessenger].baseFightValue ==
          akCreatureTypeTraits[eCreatureGriffin].baseFightValue &&
          (akCreatureTypeTraits[eCreatureAirMessenger].attributes & creatureFlyingArmy) &&
          !(akCreatureTypeTraits[eCreatureFireMessenger].attributes & creatureFlyingArmy),
          "messengers use creature table peers and retain distinct flight rules");
    check(akHeroSpecificAbilities[eHeroKalt].m_skill == eSecSkillLearning &&
          akHeroSpecificAbilities[eHeroPasis].m_subject == eCreatureWerewolf,"neutral town hero specialties");
    Era::mature(1);
    THeroTraits row = akHeroTraits[eHeroFiur];
    Era::recruitTable(eHeroFiur,row);
    check(row.m_1stStack == eCreatureHalfling && row.m_1stStackLow == 30 &&
          row.m_2ndStackHigh == 6 && row.m_3rdStack == eCreatureNone, "Conflux recruit ranges");
    NewfullMap& map = gpGame->worldMap;
    if (!Era::hasTemplate(CREATURE_GENERATOR_1,59) || !Era::hasTemplate(CREATURE_GENERATOR_1,73)) {
        check(false,"neutral dwelling templates installed");
        return;
    }
    int type = map.ObjectTypes.size();
    CSprite blank("dwelling",RType_advobj,96,64);
    map.Sprites.resize(type,&blank);
    for (int i=0; i<2; ++i) {
        CObjectType& shape = *map.get_type(CREATURE_GENERATOR_1,i ? 73 : 59);
        shape.Width = 3;
        shape.Height = 2;
        shape.PlacementMask.set();
        shape.TriggerMask.reset();
        shape.TriggerMask.set(CObjectType::_getBitPos(i,0));
        shape.PassableMask.set();
        shape.PassableMask.reset(CObjectType::_getBitPos(i,0));
        if (i)
            shape.PassableMask.reset(CObjectType::_getBitPos(0,0));
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(&blank);
    }
    map.set_base_type_ids();
    int id = map.Objects.size();
    map.Objects.push_back(CObject(13,25,0,type,0));
    map.PlaceObject(id,true);
    generator home;
    home.mapX = 13; home.mapY = 25; home.mapZ = 0;
    home.genClass = CREATURE_GENERATOR_1;
    home.genType = 59;
    home.type[0] = eCreaturePixie;
    NewmapCell* beside = map.cell(14,25,0);
    beside->Passable = true;
    beside->IsBlocked = false;
    check(Era::convertSettlement(home,0) && home.genType==73 && home.type[0]==eCreatureHalfling &&
          home.population[0]==14 && map.Objects[id].get_trigger()==type_point(13,25,0) &&
          beside->Passable && !beside->IsBlocked,"swap dwelling without cutting off adjacent passage");
    map.Sprites.clear();
}

static void checkBalance()
{
    check(!Era::neutralTown() && gDwellingType[eTownConflux][0]==eCreaturePixie,
          "previous roster cleared before balance profile");
    check(Era::freePromotion(eCreatureCrystalDragon) &&
          Era::hillFort(eCreatureCrystalDragon) == eCreatureFaerieDragon &&
          Era::hillFort(eCreatureRustDragon) == eCreatureCrystalDragon, "free dragon cycle");
    check(akHeroSpecificAbilities[eHeroThant].m_type == eHeroAbilityCreatureUpgrade &&
          akHeroSpecificAbilities[eHeroThant].m_upgradeResult==eCreatureSkeletonWarrior,
          "Thant upgrades skeletons");
    check(akCreatureTypeTraits[eCreatureMagog].attributes & creatureTwoAttacks,
          "Magog gains a second attack");
    const TCreatureTypeTraits& wyvern = akCreatureTypeTraits[eCreatureWyvernMonarch];
    int hp = wyvern.hitPoints, cost = wyvern.cost[GOLD];
    Era::mature(14);
    check(wyvern.hitPoints == hp, "Wyvern Monarch original health for two weeks");
    Era::mature(15);
    Era::mature(21);
    check(wyvern.hitPoints == hp+20 && wyvern.cost[GOLD] == cost+25, "first Wyvern maturation");
    Era::mature(22);
    Era::mature(71);
    check(wyvern.hitPoints == hp+40 && wyvern.cost[GOLD] == cost+50, "second Wyvern maturation only once");
    THeroTraits row = akHeroTraits[eHeroStraker];
    Era::recruitTable(eHeroStraker,row);
    check(row.m_1stStack == eCreatureZombieLord && row.m_2ndStackLow == 4 && row.m_3rdStackHigh == 5,
          "Straker recruits Zombies");
    check(strstr(Era::biography(eHeroInteus,""),"Inteus") != NULL,"alternate biography");
}

static void checkEnhancedMonsters()
{
    check(akCreatureTypeTraits[eCreatureRoyalGriffin].hitPoints==30 &&
          akCreatureTypeTraits[eCreatureRoyalGriffin].cost[6]==275,
          "enhanced Griffin health and recruitment cost");
    if (Era::unitAvailable(eCreatureGhostBehemoth))
        check(Era::monsterCounters(eCreatureGhostBehemoth)==3 &&
              Era::monsterArmor(eCreatureGhostBehemoth,50)==30,
              "Enhanced Monsters adds counters and replaces Ghost Behemoth penetration");
    check(Era::monsterCounters(97)==1 && Era::monsterArmor(97,50)==30 &&
          Era::ignoresSlow(142),"monster enhancements recognize active stack experience");
    check(Era::exposure(eCreatureMummy,21,19)==38 && Era::exposure(eCreatureMummy,17,19)==19,
          "Mummies vulnerable to fire, resistant to ordinary damage");
    TestBattle match;
    combatManager& battle = *match.battle;
    army& stack = battle.Armies[0][0];
    army& victim = battle.Armies[1][0];
    stack.Init(eCreatureDevil,8,NULL,COMBAT_ATTACKER,0,87,1);
    victim.Init(eCreatureGhostDragon,3,NULL,COMBAT_DEFENDER,0,97,4);
    int speed = stack.GetSpeed();
    Era::wards(battle);
    check(stack.get_spell_time(SpellID(31))>0, "Devil receives its fire ward");
    Era::activeMonster(&stack);
    check(stack.GetSpeed()==speed+30,"teleport reaches across the battlefield");
    Era::recoverMonster(&stack);
    check(stack.GetSpeed()==speed && Era::physicalDamage(&stack,&victim,23,false,false,NULL)==11,
          "normal initiative restored and Ghost Dragon halves damage");
    stack.armyType = eCreatureHydra;
    stack.residualDamage = 28;
    Era::recoverMonster(&stack);
    check(stack.residualDamage==8,"Hydra restores a partial wound");
    if (Era::unitAvailable(eCreatureGhost)) {
        hero* h = gpGame->GetHero(eHeroRion);
        hero saved = *h;
        h->initialize(eHeroRion);
        h->playerOwner = 0;
        h->heroArmy.Initialize();
        h->heroArmy.Add(eCreatureGhost,999,0);
        h->heroArmy.Add(eCreatureGhost,100,1);
        Era::monsterMorning(0);
        check(h->heroArmy.numTroops[0]==918 && h->heroArmy.numTroops[1]==100,
              "only the Ghost stack above the threshold suffers attrition");
        *h = saved;
    }
}

static void checkSpecialists()
{
    hero own = *gpGame->GetHero(eHeroHalon);
    hero other = *gpGame->GetHero(eHeroThorgrim);
    own.initialize(eHeroHalon);
    other.initialize(eHeroThorgrim);
    own.Level = 4;
    own.mana = 25;
    other.Level = 2;
    other.mana = 30;
    TestBattle match;
    combatManager& b = *match.battle;
    b.OnAntiMagicGarrison = false;
    b.Heroes[0] = &own;
    b.Heroes[1] = &other;
    Era::startSpecialties(b);
    check(own.mana==31,"combine Mysticism with opposing Resistance before clamping");
    own.mana -= 10;
    Era::endSpecialties();
    check(own.mana==21,"a hero spends the temporary pool first");
    own.initialize(eHeroSolmyr);
    own.mana = 8;
    Era::startSpecialties(b);
    check(!own.mana && Era::castInterval(&own)==28,"Chain Lightning becomes a free Magic Arrow");
    Era::endSpecialties();
    check(own.mana==8 && !Era::castInterval(&own),"release only the mana actually removed");
    own.initialize(eHeroSorsha);
    own.Level = 6;
    TCreatureTypeTraits t = akCreatureTypeTraits[eCreatureSwordsman];
    int hp=t.hitPoints, low=t.damageLowBound;
    Era::troopSpecialist(own,t);
    check(t.hitPoints==hp+hp*30/100 && t.damageLowBound==low+4,"add specialty health and damage");
    own.initialize(eHeroGurnisson);
    check(Era::commandAbility(own)==16,"Ballista specialists grant the shooting ability");
    // Use real specialties. The replay covers all spell and creature
    // IDs, including those with no specialist in the Complete roster.
    b.Heroes[1] = NULL;
    int spellCases = 0, troopCases = 0;
    for (int id = 0; id < kNumHeroes; ++id) {
        const THeroSpecificAbility& ability = akHeroSpecificAbilities[id];
        if (ability.m_type == eHeroAbilitySpell) {
            own.initialize(THeroID(id));
            for (int s = 0; s < sizeof(Recorded::automatic)/sizeof(Recorded::automatic[0]); ++s) {
                const Recorded::Automatic& row = Recorded::automatic[s];
                if (row.original != ability.m_subject)
                    continue;
                Era::startSpecialties(b);
                referenceCheck(Era::castInterval(&own) == row.interval, row.line,
                               "Spell specialty uses the original casting interval");
                Era::endSpecialties();
                ++spellCases;
            }
        } else if (ability.m_type == eHeroAbilityCreature ||
                   ability.m_type == eHeroAbilityCreatureUniversal) {
            own.initialize(THeroID(id));
            for (int j = 0; j < sizeof(Recorded::troop)/sizeof(Recorded::troop[0]); ++j) {
                const Recorded::Troop& row = Recorded::troop[j];
                if (row.unit != ability.m_subject)
                    continue;
                own.Level = row.level;
                const TCreatureTypeTraits& base = akCreatureTypeTraits[row.unit];
                TCreatureTypeTraits unit = base;
                Era::troopSpecialist(own,unit);
                referenceCheck(unit.hitPoints == base.hitPoints + row.hp &&
                               unit.damageLowBound == base.damageLowBound + row.damage &&
                               unit.damageHighBound == base.damageHighBound + row.damage,
                               row.line,"Creature specialty adds WoG damage and hit points");
                ++troopCases;
            }
        }
    }
    check(spellCases > 0 && troopCases > 0,"Reference includes native spell and creature specialists");
    b.Heroes[0] = b.Heroes[1] = NULL;
}

static void checkUpgrades()
{
    hero own = *gpGame->GetHero(eHeroHalon);
    own.initialize(eHeroHalon);
    own.playerOwner = 0;
    own.Level = 8;
    own.SSLevel[eSecSkillBattlefieldBallistics] = eMasteryAdvanced;
    own.SSLevel[eSecSkillFirstAid] = eMasteryAdvanced;
    own.equip_artifact(eArtifactBallista,eArtifactSlotWarMachine1);
    town city;
    city.id = 8;
    city.townType = eTownCastle;
    city.playerOwner = 0;
    check(Era::blacksmith(&city,&own,eCreatureBallista,true) && Era::machineAmount(&own,0)==4,
          "AI upgrades three times per town");
    check(Era::blacksmith(&city,&own,eCreatureBallista,true) && Era::machineAmount(&own,0)==4,
          "workshop cap also applies on a second visit");
    TestBattle match;
    combatManager& b = *match.battle;
    b.Heroes[0] = &own;
    Era::machineStart(b);
    army& gun = b.Armies[0][0];
    check(Era::deployMachine(gun,&own,eCreatureBallista,1,0,0,52)==1 &&
          gun.sMonInfo.hitPoints==400 && Era::machineDamage(&gun,200)==400,"upgrade Ballista power");
    army& target = b.Armies[1][0];
    target.Init(eCreaturePikeman,20,NULL,COMBAT_DEFENDER,0,97,4);
    int speed = target.sMonInfo.speed;
    Era::machineShot(&gun,&target);
    check(target.sMonInfo.speed==speed-2,"Artillery slows the target once per volley");
    target.numTroops = 5;
    target.residualDamage = 3;
    int hp = target.sMonInfo.hitPoints;
    check(Era::healTroops(&target,&own,1)==105 && target.numTroops*hp-target.residualDamage==5*hp+102,
          "first aid restores whole troops and a partial wound");
    check(Era::healTroops(&target,&own,1)==15*hp-102 && target.numTroops==20 && !target.residualDamage,
          "healing stops at initial count");
    Era::collectMachines(b);
    b.Heroes[0] = NULL;
}

static void checkFieldEngines()
{
    hero own = *gpGame->GetHero(eHeroHalon);
    own.initialize(eHeroHalon);
    own.SSLevel[eSecSkillSiegeBallistics] = eMasteryExpert;
    TestBattle match;
    combatManager& b = *match.battle;
    b.Heroes[0] = &own;
    Era::machineStart(b);
    army& engine = b.Armies[0][0];
    check(Era::deployMachine(engine,&own,eCreatureCatapult,0,0,0,119) && engine.numTroops==3 &&
          engine.sMonInfo.hitPoints==250 && engine.can_shoot(NULL) && Era::fieldCatapult(&engine),
          "field catapults at Expert Ballistics shoot normal targets");
    check(akCreatureTypeTraits[eCreatureBallista].damageHighBound==6 &&
          akCreatureTypeTraits[eCreatureFirstAidTent].hitPoints==150 &&
          akCreatureTypeTraits[eCreatureAmmoCart].cost[GOLD]==1000,
          "second war machine rules change base price, damage and health");
    Era::collectMachines(b);
    b.Heroes[0] = NULL;
}

static void checkBulkEngines()
{
    hero own = *gpGame->GetHero(eHeroHalon);
    hero other = *gpGame->GetHero(eHeroThorgrim);
    own.initialize(eHeroHalon);
    other.initialize(eHeroThorgrim);
    own.playerOwner = other.playerOwner = 0;
    long saved = gpGame->player[0].resources[GOLD];
    gpGame->player[0].resources[GOLD] = 10000;
    town city;
    city.id = 9;
    city.townType = eTownCastle;
    city.playerOwner = 0;
    Era::store(Era::MachineStock,18,4);
    Era::store(Era::MachineWeek,18,(gpGame->get_current_turn()-1)/7+1);
    check(Era::blacksmith(&city,&own,eCreatureBallista,true) && Era::machineAmount(&own,0)==4 &&
          gpGame->player[0].resources[GOLD]==4000 && !Era::read(Era::MachineStock,18),
          "weekly stock pays for each machine once");
    check(Era::splitMachine(&own,&other,0,2) && Era::machineAmount(&other,0)==2 &&
          Era::machineAmount(&own,0)==2 && !Era::splitMachine(&own,&other,0,3),
          "split an equipped machine stack without duplicates");
    TestBattle match;
    combatManager& b = *match.battle;
    b.Heroes[0] = &own;
    b.SideRetreated[0] = false;
    Era::machineStart(b);
    army& engine = b.Armies[0][0];
    check(Era::deployMachine(engine,&own,eCreatureBallista,1,0,0,52) && engine.numTroops==2,
          "purchased machine count reaches the field");
    engine.numTroops = 1;
    Era::collectMachines(b);
    check(Era::machineAmount(&own,0)==1,"save only surviving machines");
    check(Era::collectExtraMachine(&own,eArtifactBallista) && Era::machineAmount(&own,0)==2,
          "guarded pickup joins an existing machine stack");
    Era::carryHero(own.id);
    Era::store(Era::MachineLevel,own.id*3,0);
    Era::transferHero(own.id);
    check(Era::machineAmount(&own,0)==2,"campaign carries extra machines");
    b.Heroes[0] = NULL;
    gpGame->player[0].resources[GOLD] = saved;
}

static void checkGarrisons()
{
    NewfullMap& map=gpGame->worldMap;
    if (!Era::hasTemplate(GARRISON,0) || !Era::hasTemplate(GARRISON,1)) {
        check(false,"garrison templates");
        return;
    }
    CSprite blank("pass",RType_advobj,96,32);
    map.Sprites.resize(map.ObjectTypes.size(),&blank);
    for (int i=0; i<2; ++i) {
        CObjectType& shape=*map.get_type(GARRISON,i);
        shape.Width=3;
        shape.Height=1;
        shape.TriggerMask.reset();
        shape.TriggerMask.set(CObjectType::_getBitPos(1,0));
        shape.PlacementMask.set();
        shape.PassableMask.reset();
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(&blank);
    }
    map.set_base_type_ids();
    for (int dy=-1; dy<=1; ++dy)
        for (int dx=-2; dx<=2; ++dx) {
            NewmapCell& c=*map.cell(21+dx,31+dy,0);
            c.type=NOTHING;
            c.is_trigger=false;
            c.GroundSet=eTerrainGrass;
            c.IsBlocked=dx*dx==4 && !dy;
            c.Passable=!c.IsBlocked;
        }
    Era::postGuards();
    map.Sprites.clear();
    NewmapCell& gate=*map.cell(21,31,0);
    check(gate.type==GARRISON && gate.is_trigger,"real object and trigger across a three-wide pass");
    if (gate.type!=GARRISON)
        return;
    int id=gate.extraInfo;
    garrison& g=*gpGame->GetGarrison(id);
    int line=g.garrisonArmy.numTroops[1];
    check(g.playerOwner<0 && line>0 && g.garrisonArmy.numTroops[5]==line &&
          g.garrisonArmy.numTroops[0]==g.garrisonArmy.numTroops[6],"neutral formation");
    Era::growGuards();
    check(g.garrisonArmy.numTroops[1]==line+1,"minimum weekly growth");
    Era::enterPass(id,eTerrainGrass,true);
    int hex=0;
    check(Era::defendingPass() && Era::passObstacle(1,hex)==21 && hex==13 &&
          Era::passMine(21,hex) && hex==185,"grass fort layout");
    hero* winner=gpGame->GetHero(eHeroKyrre);
    winner->playerOwner=0;
    long& gold=gpGame->player[0].resources[GOLD];
    long previous[7];
    memcpy(previous,gpGame->player[0].resources,sizeof(previous));
    gold=0;
    Era::leavePass(id,winner);
    int first=gold;
    Era::leavePass(id,winner);
    Era::growGuards();
    check(!Era::defendingPass() && first>=625 && gold==first &&
          g.garrisonArmy.numTroops[1]==line+1,"captured post stops growing and pays once");
    memcpy(gpGame->player[0].resources,previous,sizeof(previous));
}

static void checkInvestment()
{
    static town city;
    city.id=15;
    city.mapX=city.mapY=10;
    city.mapZ=0;
    city.townType=eTownCastle;
    city.playerOwner=5;
    city.garrisonHero=city.occupyingHero=eHeroNone;
    city.set_mask(bitNumber[HALL_CITY_ID] | bitNumber[DWELLING_0_ID] | bitNumber[DWELLING_0_UPG_ID]);
    long* res=gpGame->player[5].resources;
    long saved[7];
    memcpy(saved,res,sizeof(saved));
    int date=gpGame->day;
    gpGame->day=2;
    for (int i=0; i<7; ++i)
        res[i]=100;
    check(!Era::expand(city,-1,false) && res[0]==100 && !Era::investment(city,-1),
          "decline an unfunded reserve without removing wood");
    res[GOLD]=500000;
    check(Era::expand(city,-1,false) && city.get_gold_income(false)==3000 &&
          res[GOLD]==495000 && res[0]==95 && res[2]==95 && res[5]==95,"City Hall reserve");
    check(!Era::expand(city,0,false),"one expansion per town per day");
    ++gpGame->day;
    int before=city.get_growth_rate(7);
    int increment=(akCreatureTypeTraits[gDwellingType[eTownCastle][7]].growthRate+1)/2;
    check(Era::expand(city,0,false) && city.get_growth_rate(7)==before+increment &&
          city.get_growth_rate(0)==0 && res[0]==90 && res[2]==90,"expand only the upgraded dwelling");
    ++gpGame->day;
    int gold=res[GOLD];
    check(Era::expand(city,-1,false,25) && res[GOLD]==gold &&
          city.get_gold_income(false)==4000,"computer investment is free");
    gpGame->day=date;
    memcpy(res,saved,sizeof(saved));
}

static void checkSpies()
{
    int size=gpGame->townPool.size(), day=gpGame->day;
    gpGame->townPool.resize(size+1);
    town& city=gpGame->townPool[size];
    city.townType=eTownCastle;
    city.mapX=city.mapY=7;
    city.mapZ=0;
    city.playerOwner=1;
    gpGame->day=2;
    hero agent;
    agent.id=eHeroLoynis;
    agent.playerOwner=2;
    agent.SSLevel[eSecSkillScouting]=eMasteryNone;
    unsigned short& bits=*GetMapExtraPtr(7,7,0);
    unsigned short saved=bits;
    bits=0;
    Era::recruitSpy(&agent);
    agent.SSLevel[eSecSkillScouting]=eMasteryExpert;
    check(!Era::sendSpy(&agent,size,false),"Scouting acquired after level-up waits for next level");
    Era::recruitSpy(&agent);
    check(!Era::sendSpy(&agent,size,false) && !Era::sendSpy(&agent,size,true),
          "no unseen foreign towns or friendly counter-spy duty abroad");
    bits|=4;
    check(Era::sendSpy(&agent,size,false) && !Era::sendSpy(&agent,size,false),"send one spy to a discovered town");
    gpGame->day=4;
    check(!Era::mission(&agent,Era::Report,0,false),"spy in transit for three days");
    gpGame->day=5;
    check(Era::mission(&agent,Era::Report,0,false),"infiltrated town can be inspected");
    long& src=gpGame->player[1].resources[GOLD];
    long& dst=gpGame->player[2].resources[GOLD];
    int a=src,b=dst;
    src=10000;
    dst=0;
    check(Era::mission(&agent,Era::StealResource,GOLD,false) && src+dst==10000 &&
          (dst==500 || dst==0),"spy cannot mint gold");
    src=a;
    dst=b;
    city.playerOwner=2;
    check(!Era::mission(&agent,Era::StealResource,GOLD,false),"spy cannot steal from own town");
    Era::forgetSpy(agent.id);
    gpGame->day=day;
    gpGame->townPool.resize(size);
    bits=saved;
}

static void checkSorcery()
{
    hero mage;
    mage.id=eHeroSolmyr;
    mage.playerOwner=3;
    mage.Level=13;
    mage.SSLevel[eSecSkillSorcery]=eMasteryAdvanced;
    check(Era::enrich(&mage,GOLD,400)==700 && Era::enrich(&mage,GEMS,3)==5 &&
          Era::treasure(&mage,1500)==2000,"Advanced Sorcery prices");
    mage.SSLevel[eSecSkillSorcery]=eMasteryExpert;
    check(Era::enrich(&mage,7,5)==8 && Era::treasure(&mage,7000)==7500,"Expert Sorcery and chest limit");
    type_point loc(16,19,0);
    NewmapCell& c=*gpGame->worldMap.cell(16,19,0);
    unsigned short& bits=*GetMapExtraPtr(16,19,0);
    unsigned short saved=bits;
    c.type=WITCH_HUT;
    c.is_trigger=true;
    c.extraInfo=0;
    c.set_witch_skill(eSecSkillEstates);
    mage.mapZ=0;
    mage.mapX=7;
    mage.mapY=19;
    bits=0;
    Era::scry(&mage,loc,false);
    check(!c.PlayerKnowsCell(3),"Sorcery respects fog");
    bits=8;
    mage.mapX=6;
    Era::scry(&mage,loc,false);
    check(!c.PlayerKnowsCell(3),"Sorcery excludes the radius itself");
    mage.mapX=7;
    Era::scry(&mage,loc,false);
    check(c.PlayerKnowsCell(3) && c.get_witch_skill()==eSecSkillEstates,"Sorcery shares a known skill without visiting");
    bits=saved;
    c.type=NOTHING;
    c.is_trigger=false;
    c.extraInfo=0;
}

static void checkSkillMorning()
{
    hero own;
    own.initialize(eHeroSolmyr);
    own.playerOwner=3;
    own.Level=1;
    own.experience=0;
    own.heroArmy.Initialize();
    own.SetSS(eSecSkillScouting,eMasteryAdvanced);
    own.SetSS(eSecSkillEagleEye,eMasteryBasic);
    if (!own.IsWieldingArtifact(eArtifactSpellbook))
        own.GiveArtifact(type_artifact(eArtifactSpellbook),false,false);
    int id;
    for (id=0; id<kNumSpells; ++id)
        own.SetSpellAccess(SpellID(id),false,false);
    bool bans[kNumSpells];
    memcpy(bans,gpGame->m_spellDisabledInfo,sizeof(bans));
    memset(gpGame->m_spellDisabledInfo,true,sizeof(bans));
    gpGame->m_spellDisabledInfo[eSpellCure]=false;
    Era::teachSpell(&own,false,false);
    memcpy(gpGame->m_spellDisabledInfo,bans,sizeof(bans));
    int learned=0;
    for (id=0; id<kNumSpells; ++id)
        if (own.is_in_spellbook(SpellID(id)) && akSpellTraits[id].m_level<=2)
            ++learned;
    check(learned==1 && own.is_in_spellbook(eSpellCure),"Eagle Eye level-up offers the only permitted spell");
    own.SetSS(eSecSkillBattleTactics,eMasteryExpert);
    check(Era::replaceTactics() && Era::tacticsSpeed(&own)==3,"Tactics trades the placement phase for speed");
    own.SetSS(eSecSkillLearning,eMasteryBasic);
    int week=gpGame->week,day=gpGame->day,month=gpGame->month;
    gpGame->month=1;
    gpGame->week=2;
    gpGame->day=2;
    Era::skillMorning(&own,true);
    check(own.heroArmy.armies[0]==eCreatureRogue && own.heroArmy.numTroops[0]==3 &&
          own.experience==100,"Scouting recruits and Learning experience");
    Era::skillMorning(&own,false);
    check(own.experience==100,"Learning stops after the last opponent");
    gpGame->month=month;
    gpGame->day=day;
    gpGame->week=week;
    own.SetSS(eSecSkillMagicResistance,eMasteryBasic);
    armyGroup guards;
    guards.Initialize();
    guards.Add(eCreatureHalberdier,40,0);
    guards.Add(eCreatureHalberdier,10,1);
    Era::Disarmed weakened;
    weakened.apply(&own,&guards);
    check(guards.armies[0]==eCreatureHalberdier && guards.armies[1]==eCreaturePikeman,
          "Resistance downgrades the least costly defenders");
    guards.numTroops[1]=7;
    weakened.restore();
    check(guards.armies[1]==eCreatureHalberdier && guards.numTroops[1]==7,
          "restore surviving defenders without undoing casualties");
}

static void checkFieldSkills()
{
    hero own,other;
    own.initialize(eHeroSolmyr);
    other.initialize(eHeroHalon);
    own.playerOwner=3;
    other.playerOwner=4;
    own.Level=20;
    own.SetSS(eSecSkillMysticism,eMasteryExpert);
    other.SetSS(eSecSkillMysticism,eMasteryBasic);
    own.mana=other.mana=101;
    own.GiveArtifact(type_artifact(eArtifactFirstAidTent),false,false);
    own.SetSS(eSecSkillFirstAid,eMasteryExpert);
    own.heroArmy.Initialize();
    own.heroArmy.Add(eCreaturePikeman,20,0);
    Era::FieldSkills combat;
    combat.begin(&own,&other,&own.heroArmy,&other.heroArmy);
    check(own.mana==80 && other.mana==60,"opposing Mysticism uses original mana");
    own.mana-=5;
    own.heroArmy.numTroops[0]=17;
    combat.finish(0);
    check(own.mana==96 && other.mana==101,"keep mana spent through temporary suppression");
    check(own.heroArmy.numTroops[0]==20,"rescue surviving troops with the tent");
    own.SetSS(eSecSkillDefense,eMasteryExpert);
    other.SetSS(eSecSkillMagicResistance,eMasteryExpert);
    own.SetSS(eSecSkillSorcery,eMasteryExpert);
    float armor=own.GetDefenseFactor(), resistance=other.GetMagicResistanceFactor();
    float sorcery=own.GetSorceryFactor();
    check(armor>0.79999f && armor<0.80001f,"Armorer reduces incoming damage");
    check(resistance>0.69999f && resistance<0.70001f,"Resistance reduces an enemy spell's success rate");
    check(sorcery>1.29999f && sorcery<1.30001f,"Sorcery raises spell damage");
    other.GiveArtifact(type_artifact(eArtifactBootsOfPolarity),false,false);
    other.GiveArtifact(type_artifact(eArtifactGarnitureOfInterference),false,false);
    other.GiveArtifact(type_artifact(eArtifactSurcoatOfCounterpoise),false,false);
    float factor=other.GetMagicResistanceFactor();
    check(factor>0.199f && factor<0.201f,"complete resistance set adds the extra twenty percent");
    check(Era::pathSpeed(1,7)==6 && Era::pathSpeed(3,3)==8 && Era::pathSpeed(1,10)==10,
          "Pathfinding selects the matching movement row only below eight");
    TestBattle match;
    combatManager& b=*match.battle;
    b.Heroes[0]=&own;
    own.flags|=hero::HERO_FLAG_IN_BOAT;
    own.SetSS(eSecSkillNavigation,eMasteryExpert);
    own.SetSS(eSecSkillLuck,0);
    army& staff=b.Armies[0][0];
    staff.Init(eCreaturePikeman,10,&own,COMBAT_ATTACKER,0,87,1);
    staff.origPos=0;
    b.Armies[1][0].Init(eCreatureGhostDragon,3,NULL,COMBAT_DEFENDER,0,97,4);
    int before=staff.sMonInfo.attackSkill;
    Era::battleSkills(b);
    check(staff.sMonInfo.attackSkill==before+3,"Navigation strengthens the ship's crew");
}

static void checkTooltips()
{
    const char* text=akSSkillTraits[eSecSkillEagleEye].m_levelDescriptions[0];
    check(strstr(text,"counter enemy beneficial spell")!=NULL &&
          strstr(text,"10%")!=NULL,"Eagle Eye compact description includes the counterspell option");
    check(strstr(akSSkillTraits[eSecSkillEstates].m_levelDescriptions[0],"+18 Gold")!=NULL,
          "Estates description reads the enabled module's gold scale");
    check(strstr(akArtifactTraits[eArtifactBirdOfPerception].m_description,"Royal Griffins")!=NULL,
          "enhanced artifact text reaches the game table");
}

static void checkCharter()
{
    hero* h=gpGame->GetHero(eHeroHalon);
    h->initialize(eHeroHalon);
    h->playerOwner=0;
    h->heroArmy.Initialize();
    h->heroArmy.Add(eCreatureArchangel,50,0);
    h->heroArmy.Add(eCreaturePikeman,24,1);
    h->currMobility=1200;
    h->maxMobility=1800;
    h->MagicSchoolFlags=1;
    h->UniversityFlags=7;
    int day=gpGame->day,week=gpGame->week,month=gpGame->month;
    gpGame->month=gpGame->day=gpGame->week=1;
    const TCreatureTypeTraits& archer=akCreatureTypeTraits[eCreatureLightCrossbowman];
    int full=archer.cost[GOLD], health=archer.hitPoints;
    const TCreatureTypeTraits& griffin=akCreatureTypeTraits[eCreatureGriffin];
    int speed=griffin.speed;
    int count=gpGame->generatorPool.size();
    gpGame->generatorPool.resize(count+1);
    generator& dwelling=gpGame->generatorPool[count];
    dwelling.genClass=CREATURE_GENERATOR_1;
    dwelling.type[0]=eCreatureGriffin;
    Era::startCharter(false);
    check(Era::read(Era::RuleMask,0)==425335 && Era::manyCapitols() && Era::changingMines(),
          "selected rules survive initial setup");
    check(archer.hitPoints==health*3/2 && !(archer.attributes&creatureShootingArmy),
          "trade shooting for extra health");
    check((griffin.attributes&creatureFreeAttack) && !(griffin.attributes&creatureFlyingArmy) &&
          (griffin.attributes&creatureHasExtendedAttack) && (griffin.attributes&creatureTwoAttacks) &&
          griffin.speed!=speed,"combine independent map rules");
    check(h->currMobility==2400 && h->maxMobility==3600 && Era::travelAllowance(1500)==3000,
          "double starting and subsequent movement");
    check(dwelling.type[1]==eCreatureBoar && dwelling.population[1]==12,"add boars at external dwellings");
    gpGame->generatorPool.resize(count);
    gpGame->day=7;
    Era::charterPrices(0);
    check(archer.cost[GOLD]==full/2,"Sunday price");
    gpGame->month=2;
    gpGame->day=1;
    Era::charterPrices(0);
    check(archer.cost[GOLD]==full,"restore exact weekday price");
    Era::charterDay();
    check(h->heroArmy.numTroops[0]==52 && h->heroArmy.numTroops[1]==24 &&
          h->heroArmy.armies[0]==(Era::unitAvailable(eCreatureSupremeArchangel) ?
          eCreatureSupremeArchangel : eCreatureArchangel),"grow and upgrade at dawn");
    check(!h->MagicSchoolFlags && h->UniversityFlags==7,"monthly training excludes universities");
    {
        TGzFile save("rules-test.gz","wb6");
        check(Era::saveState(&save),"save map choices");
    }
    {
        TGzFile save("rules-test.gz","rb");
        check(Era::loadState(&save) && archer.hitPoints==health*3/2 &&
              h->currMobility==2400 && h->heroArmy.numTroops[0]==52,
              "reloading restores the chosen rules without repeating per-map or daily awards");
    }
    Era::resetCharter();
    check(archer.hitPoints==health && griffin.speed==speed && !Era::manyCapitols() &&
          (archer.attributes&creatureShootingArmy),"end map restores charter effects");
    gpGame->day=day;
    gpGame->week=week;
    gpGame->month=month;
}

static void checkOptions()
{
    int player=giCurPlayer;
    int human=gpGame->player[0].isHuman;
    giCurPlayer=0;
    gpGame->player[0].isHuman=1;
    town city;
    city.id=16;
    city.townType=eTownCastle;
    city.garrisonHero=city.occupyingHero=eHeroNone;
    city.playerOwner=0;
    city.builtThisTurn=1;
    Era::construction(city,TAVERN_ID);
    check(!city.builtThisTurn,"first real building permits one more");
    city.builtThisTurn=1;
    Era::construction(city,HALL_CITY_ID);
    check(city.builtThisTurn && Era::read(Era::ConstructionCount,16)==2,"second building consumes the daily allowance");
    int day=gpGame->day;
    gpGame->day=day==7 ? 1 : day+1;
    Era::construction(city,CASTLE_FORT_ID);
    check(!city.builtThisTurn,"next morning restores double construction");
    gpGame->day=day;
    armyGroup& group=city.get_army();
    group.Initialize();
    int i;
    for (i=0; i<7; ++i)
        group.Add(eCreaturePikeman,3+i,i);
    memset(city.population,0,sizeof(city.population));
    city.population[0]=4;
    city.population[8]=3;
    int marksman=gDwellingType[eTownCastle][8];
    long* resources=gpGame->player[0].resources;
    long saved[NUM_RESOURCES];
    memcpy(saved,resources,sizeof(saved));
    memset(resources,0,sizeof(saved));
    resources[GOLD]=3*akCreatureTypeTraits[marksman].cost[GOLD]+2*akCreatureTypeTraits[eCreaturePikeman].cost[GOLD];
    check(Era::purchase(city,false) && group.armies[0]==eCreaturePikeman &&
          group.numTroops[0]==44 && group.armies[1]==marksman && group.numTroops[1]==3 &&
          group.GetNumArmies()==2 && !resources[GOLD] && !city.population[8] && city.population[0]==2,
          "recruit upgraded stacks first and merge seven existing stacks");
    check(Era::purchase(city,false) && group.numTroops[0]==44 && city.population[0]==2,
          "zero budget leaves the remaining population intact");
    memcpy(resources,saved,sizeof(saved));

    TownExtra data;
    data.townType=eTownRampart;
    data.playerOwner=-1;
    data.bCustomArmies=1;
    data.bCustomBuildings=0;
    data.townArmy.Initialize();
    data.townArmy.Add(eCreatureArchangel,2,0);
    check(Era::chooseNeutralTown(data) && data.townType==eTownCastle &&
          data.townArmy.numTroops[0]==2 && akCreatureTypeTraits[data.townArmy.armies[0]].level==6 &&
          !Era::chooseNeutralTown(data),"restricted neutral faction and corresponding garrison tier");
    data.playerOwner=0;
    data.townType=eTownRampart;
    check(!Era::chooseNeutralTown(data),"owned towns are never replaced");
    check(akArtifactTraits[90].m_disabled && akArtifactTraits[7].m_targetCombo<0,
          "artifact restrictions applied after loading combination recipes");
    check(!Era::showMessage(0,Era::CardsNotice) && Era::showMessage(0,Era::LoanNotice),
          "profile supplies initial message preferences");
    Era::store(Era::MessageMask,0,1);
    check(Era::showMessage(0,Era::CardsNotice) && !Era::showMessage(1,Era::CardsNotice),
          "message settings are personal, including an explicit unmute");

    hero* h=gpGame->GetHero(eHeroGem);
    h->initialize(eHeroGem);
    h->playerOwner=0;
    if (Era::relicAvailable(141)) {
        check(!akArtifactTraits[141].m_disabled && !akArtifactTraits[142].m_disabled &&
              !akArtifactTraits[143].m_disabled && !strcmp(akArtifactTraits[141].m_name,"Magic Wand"),
              "installed WoG relics occupy the three unused slots");
        check(h->equip_artifact(TArtifact(141),eArtifactSlotMisc1) &&
              h->equip_artifact(TArtifact(142),eArtifactSlotMisc2) &&
              h->equip_artifact(TArtifact(143),eArtifactSlotMisc3) &&
              h->equip_artifact(eArtifactHellstormHelmet,eArtifactSlotHead),"equip the three WoG relics");
        TestBattle match;
        combatManager& b=*match.battle;
        b.Armies[0][0].Init(eCreaturePikeman,3,NULL,COMBAT_ATTACKER,0,85,1);
        b.Armies[1][0].Init(eCreaturePikeman,3,NULL,COMBAT_DEFENDER,0,97,4);
        b.Heroes[1]=h;
        h->SSLevel[eSecSkillSiegeBallistics]=eMasteryExpert;
        check(Era::towerShots(b)==5,"defending arrow scales with Ballistics");
        b.Heroes[0]=h;
        check(Era::towerShots(b)==0,"attacker arrow takes precedence");
        b.Heroes[0]=b.Heroes[1]=NULL;
        h->heroArmy.Initialize();
        h->heroArmy.Add(eCreaturePikeman,2,0);
        gpGame->day=1;
        Era::dailyRelics(h);
        Era::gearAuras(b);
        check(b.Armies[0][0].spellInfluence[eSpellPrayer] &&
              b.Armies[1][0].spellInfluence[eSpellPrayer],"Monster's Power affects the entire species");
        gpGame->day=2;
        Era::dailyRelics(h);
        check(h->get_artifact(eArtifactSlotHead).type!=eArtifactHellstormHelmet &&
              h->get_artifact(eArtifactSlotHead).type!=eArtifactNone,"Wand changes the helmet from slot one");
        gpGame->day=day;
    } else {
        check(akArtifactTraits[141].m_disabled && akArtifactTraits[142].m_disabled &&
              akArtifactTraits[143].m_disabled,"Complete's missing relics remain disabled");
    }
    h->AddSpell(eSpellSummonBoat);
    h->SetSpellAccess(eSpellCure,false,false);
    bool disabled[kNumSpells],allocated[kNumSpells];
    memcpy(disabled,gpGame->m_spellDisabledInfo,sizeof(disabled));
    memcpy(allocated,gpGame->spellAllocInfo,sizeof(allocated));
    memset(gpGame->m_spellDisabledInfo,0,sizeof(disabled));
    Era::applyRestrictions(false);
    check(Era::guildBan(eSpellSummonBoat) && gpGame->m_spellDisabledInfo[eSpellSummonBoat] &&
          !Era::guildBan(eSpellIdentify),"only selected spells banned");
    NewmapCell* shrine=gpGame->worldMap.cell(13,13,0);
    NewmapCell old=*shrine;
    shrine->type=SHRINE1;
    shrine->is_trigger=1;
    shrine->shrine_info.spell=eSpellSummonBoat;
    Era::restrictSources();
    check(!h->is_in_spellbook(eSpellSummonBoat) && h->is_in_spellbook(eSpellCure),
          "starting substitution in a real spellbook");
    check(shrine->GetShrineSpell()!=eSpellSummonBoat && akSpellTraits[shrine->GetShrineSpell()].m_level==1,
          "shrine keeps the right spell level");
    *shrine=old;
    memcpy(gpGame->m_spellDisabledInfo,disabled,sizeof(disabled));
    memcpy(gpGame->spellAllocInfo,allocated,sizeof(allocated));
    h->numSSs=10;
    memset(h->SSOrder,0,sizeof(h->SSOrder));
    memset(h->SSLevel,0,sizeof(h->SSLevel));
    for (i=0; i<10; ++i) {
        h->SSOrder[i]=i+1;
        h->SSLevel[i]=eMasteryBasic;
    }
    check(Era::skillOrder(h,true,false,false) && h->GetNthSS(0)==7 && h->GetNthSS(8)==8,
          "Shift rotates just the visible eight");
    check(Era::skillOrder(h,false,true,false) && h->GetNthSS(0)==8 && h->GetNthSS(1)==9 &&
          h->numSSs==10 && h->GetNthSS(9)==6,"page in hidden skills without erasing any mastery");
    giCurPlayer=player;
    gpGame->player[0].isHuman=human;
}

static void checkNeutralGrowth()
{
    int oldDay=gpGame->day, oldWeek=gpGame->week, oldMonth=gpGame->month;
    gpGame->month=1;
    gpGame->week=3;
    gpGame->day=1;
    type_point loc(5,6,0);
    NewmapCell* cell=gpGame->get_cell(loc);
    NewmapCell backup=*cell;
    cell->type=MONSTER;
    cell->is_trigger=1;
    cell->objectIndex=eCreaturePikeman;
    cell->extraInfo=0;
    cell->monster_info.qty=73;
    cell->monster_info.disposition=4;
    cell->monster_info.dont_grow=1;
    Era::wildStack(cell);
    check(cell->monster_info.qty==73,"no-growth survives neutral stack generation");
    cell->monster_info.dont_grow=0;
    Era::wildStack(cell);
    check(cell->monster_info.qty>=93 && cell->monster_info.qty<=97,"wandering level one grows by 20 to 24");

    TestBattle match;
    combatManager& b=*match.battle;
    b.combatTown=NULL;
    b.IsHuman[0]=1;
    b.IsHuman[1]=0;
    army& left=b.Armies[0][0];
    army& right=b.Armies[1][0];
    left.Init(eCreaturePikeman,3,NULL,COMBAT_ATTACKER,0,85,1);
    right.Init(eCreatureLightCrossbowman,5,NULL,COMBAT_DEFENDER,0,97,4);
    int power=right.sMonInfo.attackSkill;
    int original=left.sMonInfo.attackSkill;
    Era::guardBattle(b,loc);
    check(left.sMonInfo.attackSkill==original && right.sMonInfo.attackSkill>=power+4 &&
          right.spellInfluence[eSpellBless] && right.spellInfluence[eSpellPrecision],
          "neutral shooters start with Bless, Precision and fifteen days of bonuses");

    mine shaft;
    shaft.m_guards.Initialize();
    shaft.is_abandoned=1;
    shaft.playerOwner=-1;
    Era::guardMine(shaft,false);
    int first=shaft.m_guards.numTroops[0];
    check(shaft.m_guards.GetNumArmies()==7 && first>=52 && first<=55 &&
          shaft.m_guards.armies[0]==(Era::unitAvailable(eCreatureGhost) ? eCreatureGhost : eCreatureTroglodyte),
          "abandoned mine grows seven guard stacks");
    Era::guardMine(shaft,true);
    check(shaft.m_guards.GetNumArmies()==1 && shaft.m_guards.numTroops[0]>first &&
          shaft.m_guards.armies[0]==eCreatureTroglodyte,"computer encounters the reduced mine army");

    int index=gpGame->creature_banks.size();
    gpGame->creature_banks.resize(index+1);
    type_creature_bank& bank=gpGame->creature_banks[index];
    bank.guards.Initialize();
    bank.guards.Add(eCreaturePikeman,14,0);
    bank.reward_creature=eCreaturePikeman;
    bank.reward_creatures=10;
    memset(bank.resources,0,sizeof(bank.resources));
    bank.resources[GOLD]=3500;
    bank.resources[WOOD]=3;
    cell->type=DRAGON_CITY;
    cell->extraInfo=0;
    cell->creature_bank_info.index=index;
    Era::growBank(cell,loc,3,true);
    check(bank.resources[GOLD]==3850 && bank.resources[WOOD]==4 && bank.reward_creatures==11 &&
          bank.guards.numTroops[0]==15 && bank.guards.numTroops[1]==8,
          "third week increases small rewards and divides spare guards");
    cell->creature_bank_info.empty=1;
    for (int d=1; d<=27; ++d)
        Era::growBank(cell,loc,3,false);
    check(cell->creature_bank_info.empty && Era::read(Era::BankTimer,Era::tile(loc))==1,
          "looted Utopia still empty after day 27");
    Era::growBank(cell,loc,3,false);
    check(!cell->creature_bank_info.empty && bank.resources[GOLD]==93170 &&
          bank.guards.armies[0]==eCreatureFaerieDragon && bank.guards.numTroops[0]==6 &&
          bank.artifacts.size()==7,"day 28 regenerates the Utopia and catches up three weeks");
    gpGame->creature_banks.resize(index);
    *cell=backup;
    gpGame->day=oldDay;
    gpGame->week=oldWeek;
    gpGame->month=oldMonth;
}

static void checkSummons()
{
    TestBattle match;
    combatManager& b=*match.battle;
    b.fortificationLevel=eFortificationNone;
    const int dragon=eCreatureGhostDragon;
    check(Era::summonPosition(b,86,0,dragon,0)==86 && Era::summonPosition(b,86,1,dragon,0)==-1 &&
          Era::summonPosition(b,100,0,dragon,0)==-1 && Era::summonPosition(b,100,1,dragon,0)==100,
          "wide summons face the center without entering hidden columns");
    b.Armies[1][0].Init(TCreatureType(dragon),2,NULL,COMBAT_DEFENDER,0,93,4);
    check(Era::summonPosition(b,92,0,eCreaturePikeman,0)==-1 &&
          Era::summonPosition(b,94,1,dragon,0)==-1 && Era::summonPosition(b,94,0,dragon,0)==94,
          "reinforcements respect both halves of an occupied stack");
    for (int i=0; i<COMBAT_GRID_CELLS; ++i)
        b.cell[i].attributes=hexcell::IS_BLOCKED;
    check(Era::summonPosition(b,93,0,dragon,19)==-1,"no room for summoned stack");
    b.cell[109].attributes=b.cell[110].attributes=0;
    check(Era::summonPosition(b,93,0,dragon,1)==109 && Era::summonPosition(b,93,1,dragon,1)==110,
          "cave summons fall back to an available pair in the first search pass");
    b.cell[109].obstacleIndex=1;
    check(Era::summonPosition(b,93,1,dragon,1)==-1,"a single obstacle blocks a wide summon");
    b.cell[109].obstacleIndex=-1;
}

static void checkConversions()
{
    Era::expansionBanks();
    if (Era::unitAvailable(eCreatureDracolich)) {
        check(const_creature_bank_traits[11].m_name=="Hunting Lodge" &&
              const_creature_bank_traits[20].m_name=="Grotto","WoG bank table bounds");
        type_creature_bank bank;
        initialize_creature_bank(bank,type_creature_bank_type(20));
        check(bank.guards.armies[0]==73 && bank.guards.armies[1]==75 &&
              bank.guards.numTroops[0]>=3 && bank.resources[GOLD]>=1000,"Grotto armies and loot");
        generator dwelling;
        dwelling.genType=80;
        dwelling.genClass=CREATURE_GENERATOR_1;
        dwelling.Initialize(-1);
        check(dwelling.type[0]==eCreatureSupremeArchangel &&
              dwelling.population[0]>0,"elite dwelling population");
    }
    hero* h=gpGame->GetHero(eHeroGem);
    h->initialize(eHeroGem);
    h->playerOwner=5;
    gpGame->player[5].isHuman=0;
    h->heroArmy.Initialize();
    h->heroArmy.Add(eCreaturePikeman,3,0);
    h->experience=100;
    int size=gpGame->townPool.size();
    gpGame->townPool.resize(size+1);
    town& city=gpGame->townPool[size];
    city.playerOwner=5;
    city.garrisonHero=THeroID(-1);
    city.get_army().Initialize();
    city.get_army().Add(eCreaturePikeman,5,0);
    Era::rememberTraining(5);
    h->experience+=600;
    Era::finishTraining(5);
    int cap=0;
    check(Era::training(h->heroArmy,0,false,cap)==650,"AI army turn experience and base bonus");
    check(Era::training(city.get_army(),0,false,cap)>=65,"AI garrison shares training");
    gpGame->townPool.resize(size);
    h->playerOwner=-1;
    NewmapCell* source=gpGame->get_cell(type_point(9,8,0));
    NewmapCell saved=*source;
    source->type=MONSTER;
    source->objectIndex=eCreatureArchangel;
    source->is_trigger=1;
    source->extraInfo=0;
    source->monster_info.qty=101;
    source->monster_info.disposition=4;
    Era::convertWorld(false);
    check(source->type==MONSTER && source->objectIndex==eCreatureArchangel &&
          source->monster_info.qty==101,"keep encounter when destination sprite is missing");
    *source=saved;
}

static void checkEditor()
{
    hero* h=gpGame->GetHero(eHeroGem);
    h->initialize(eHeroGem);
    h->playerOwner=5;
    h->heroArmy.Initialize();
    h->heroArmy.Add(eCreaturePikeman,3,0);
    Era::EditDialogResult r={0};
    r.command=Era::EditTroops;
    strcpy(r.target,"pike");
    r.mode=2;
    r.value=3;
    check(!Era::applyEdit(h,NULL,0,r,false) && h->heroArmy.numTroops[0]==3,
          "keep the last stack on removal");
    strcpy(r.target,"halberdiers");
    r.mode=0;
    r.value=15;
    check(Era::applyEdit(h,NULL,-1,r,false) && h->heroArmy.get_creature_total(eCreatureHalberdier)==15,
          "add a stack by plural name");
    r.command=Era::EditRanks;
    r.mode=1;
    r.value=3;
    int cap;
    check(Era::applyEdit(h,NULL,0,r,false) && Era::training(h->heroArmy,0,false,cap)==3200 &&
          Era::training(h->heroArmy,1,false,cap)==0,"set one rank without changing the others");
    r.command=Era::EditSkills;
    strcpy(r.target,"Eagle Eye");
    r.value=2;
    check(Era::applyEdit(h,NULL,-1,r,false) && h->SSLevel[eSecSkillEagleEye]==2,"teach by exact skill name");
    r.value=0;
    check(Era::applyEdit(h,NULL,-1,r,false) && !h->SSLevel[eSecSkillEagleEye],"remove a learned skill");
    r.command=Era::EditSpells;
    strcpy(r.target,"Slow");
    r.mode=0;
    check(Era::applyEdit(h,NULL,-1,r,false) && h->is_in_spellbook(SpellID(54)),"add a spell");
    r.mode=2;
    check(Era::applyEdit(h,NULL,-1,r,false) && !h->is_in_spellbook(SpellID(54)),"remove a spell");
    r.command=Era::EditResources;
    r.index=GOLD;
    r.mode=0;
    int gold=gpGame->player[5].resources[GOLD];
    gpGame->player[5].resources[GOLD]=24;
    r.value=2147483647;
    check(Era::applyEdit(h,NULL,-1,r,false) && gpGame->player[5].resources[GOLD]==2147483647,
          "adding resources saturates safely");
    gpGame->player[5].resources[GOLD]=gold;
    int previous=gpGame->player[3].numHeroes;
    int dead=gpGame->playerDead[3];
    gpGame->playerDead[3]=0;
    gpGame->player[3].numHeroes=8;
    r.command=Era::EditOwner;
    strcpy(r.target,"green");
    check(!Era::applyEdit(h,NULL,-1,r,false) && h->playerOwner==5,
          "decline a hero transfer to a full roster");
    gpGame->player[3].numHeroes=previous;
    gpGame->playerDead[3]=dead;
    h->playerOwner=-1;
}

static void checkTrainer()
{
    hero* h=gpGame->GetHero(eHeroGem);
    h->initialize(eHeroGem);
    h->playerOwner=5;
    gpGame->player[5].isHuman=1;
    h->heroArmy.Initialize();
    h->heroArmy.Add(eCreaturePikeman,3,0);
    Era::startTrainer(true,false);
    Era::EditDialogResult r={0};
    check(Era::trainerShortcut(VK_F2) && !Era::trainerShortcut('1') &&
          !Era::trainerShortcut(VK_F4) && !Era::trainerShortcut(VK_TAB),
          "Alt+F2 opens the roster without taking Windows or scanner shortcuts");
    r.command=Era::EditScanner;
    check(Era::trainerAction(h,NULL,NULL,r,false) && Era::trainerShortcut('0') &&
          Era::trainerShortcut('9') && Era::trainerShortcut(0xc0) && !Era::trainerShortcut('W'),
          "An active scanner takes the number row and tilde");
    check(Era::trainerAction(h,NULL,NULL,r,false) && !Era::trainerShortcut('1') &&
          !Era::trainerShortcut(0xc0),"Closing the scanner returns its Alt shortcuts");
    r.command=Era::EditCoordinates;
    check(Era::trainerAction(h,NULL,NULL,r,false) && Era::trainingOption(Era::Coordinates),
          "enable trainer coordinates");
    type_point p(14,15,0);
    NewmapCell* tile=gpGame->get_cell(p);
    NewmapCell saved=*tile;
    tile->type=TOWN;
    tile->objectIndex=1;
    tile->extraInfo=23;
    strcpy(gText,"Town");
    Era::tileHint(14,15,0);
    check(!strcmp(gText,"Town  (14, 15, 0)  98/1 [23]"),"town hint has actual coordinates and town id");
    tile->type=EVENT;
    tile->is_trigger=1;
    tile->extraInfo=0;
    int player=giCurPlayer;
    giCurPlayer=5;
    r.command=Era::EditMap;
    r.index=5;
    check(Era::trainerAction(h,NULL,&p,r,false) && tile->event_info.allow_player==32,
          "scanner enables just one player");
    r.index=6;
    check(Era::trainerAction(h,NULL,&p,r,false) && tile->event_info.allow_player==0,
          "scanner disables the same player");
    *tile=saved;
    giCurPlayer=player;
    int month=gpGame->month,week=gpGame->week,day=gpGame->day;
    r.command=Era::EditDay;
    r.month=5;
    r.week=4;
    r.day=7;
    check(Era::trainerAction(h,NULL,NULL,r,false) && gpGame->get_current_turn()==140,
          "trainer month, week and weekday");
    gpGame->month=month;
    gpGame->week=week;
    gpGame->day=day;
    r.command=Era::EditHenchUnit;
    r.value=eCreaturePikeman;
    Era::Henchman hench;
    check(Era::trainerAction(h,NULL,NULL,r,false) && Era::henchState(h->id,hench) &&
          hench.status==2 && hench.unit==eCreaturePikeman,"henchman through trainer");
    r.command=Era::EditHenchLevel;
    r.value=12;
    Era::HenchStatsResult stats={0};
    check(Era::trainerAction(h,NULL,NULL,r,false) && Era::henchStats(h,stats,true) &&
          stats.level==12,"setting a henchman level respects the creature's rate");
    if (Era::unitAvailable(eCreatureCommanderAttacker)) {
        r.command=Era::EditCommandClass;
        r.value=3;
        Era::Commander commander;
        check(Era::trainerAction(h,NULL,NULL,r,false) && Era::commanderState(h,commander) &&
              commander.status==1 && commander.faction==3,"change commander class");
        r.command=Era::EditCommandAbility;
        r.value=8;
        check(Era::trainerAction(h,NULL,NULL,r,false) && Era::commanderState(h,commander) &&
              (commander.abilities&128),"enable a commander ability");
    }
    {
        TestBattle test;
        combatManager& battle=*test.battle;
        battle.currControl=COMBAT_ATTACKER;
        battle.bBattleOver=false;
        battle.IsLocalHuman[0]=1;
        battle.DebugNoSpellLimit=false;
        battle.bSpellsCast[0]=1;
        r.command=Era::EditTerrain;
        r.index=9;
        check(Era::trainerAction(h,NULL,NULL,r,false) && battle.m_magicTerrain==MAGIC_TERRAIN_MAGIC_CLOUDS,
              "F2 chooses the game's special terrain");
        r.command=Era::EditMulticast;
        check(Era::trainerAction(h,NULL,NULL,r,false) && battle.DebugNoSpellLimit &&
              !battle.bSpellsCast[0],"new spell allowed during same turn");
        battle.Armies[0][0].Init(eCreatureDevil,8,NULL,COMBAT_ATTACKER,0,87,1);
        battle.Armies[1][0].Init(eCreatureGhostDragon,3,NULL,COMBAT_DEFENDER,0,97,4);
        r.command=Era::EditDamage;
        check(Era::trainerAction(h,NULL,NULL,r,false) && battle.Armies[1][0].numTroops==0 &&
              battle.Armies[0][0].numTroops==8,"trainer clears only opposing creatures");
        battle.IsLocalHuman[0]=0;
        check(!Era::trainerAction(h,NULL,NULL,r,false),"battle controls require a local human");
    }
    h->playerOwner=-1;
    Era::startTrainer(false,false);
    check(!Era::trainerShortcut(VK_F2),"Disabling TrainerX releases Alt+F2");
}

static void checkMixed()
{
    // The full roster can take all 83 bytes of each input name. Include
    // the title, a blank line and seven ten-digit counts in the popup.
    Era::MixView view={0};
    view.count=4095;
    view.scale=100;
    memset(view.name,'H',sizeof(view.name)-1);
    std::string expected="{";
    expected+=view.name;
    expected+="}\n";
    for (int slot=0;slot<7;++slot) {
        view.units[slot]=slot;
        view.counts[slot]=2147483647;
        memset(view.names[slot],'A'+slot,sizeof(view.names[slot])-1);
        expected+="\n2147483647 ";
        expected+=view.names[slot];
    }
    Era::MixViewResult full={{0}};
    check(Era::emit(view,full) && full.exact && !full.single && expected==full.text &&
          sizeof(full.text)<=sizeof(gText),"Exact mixed roster fits the game text buffer");

    NewmapCell cell;
    cell.type=MONSTER;
    cell.objectIndex=eCreaturePikeman;
    cell.extraInfo=0;
    cell.monster_info.qty=1012;
    type_point loc(5,9,0);
    Era::seedMix(&cell,loc);
    check(Era::showMix(&cell,loc,false) && strstr(gText,"Pikemen")!=NULL,"mixed neutral hover names the source group");
    armyGroup army;
    Era::MixedBattle encounter;
    bool started=encounter.begin(&cell,loc,army);
    check(started && Era::mixedArmy(&army),"mixed neutral army enters the battle");
    if (!started) return;
    check(army.GetNumArmies()>=1 && army.GetNumArmies()<=7 &&
          encounter.finish(&cell,loc,army)==1012 && !Era::mixedArmy(&army),"mixed neutral retreat with no losses");
    int first=army.numTroops[0];
    check(encounter.begin(&cell,loc,army) && army.numTroops[0]==first,"mixed encounter survives repeated previews");
    for (int i=0;i<7;++i) army.numTroops[i]/=2;
    int count=encounter.finish(&cell,loc,army);
    check(count>0 && count<=507,"mixed losses converted to adventure stack strength");
    encounter.begin(&cell,loc,army);
    army.Initialize();
    check(!encounter.finish(&cell,loc,army) && !encounter.begin(&cell,loc,army),"cleared mixed formation no longer available");
}

static void checkHumanAI()
{
    playerData& p=gpGame->player[5];
    p.isHuman=false;
    gpGame->playerDead[5]=false;
    gpGame->day=6; gpGame->week=gpGame->month=1;
    p.numHeroes=2; p.heroes[0]=eHeroGem; p.heroes[1]=eHeroAdela;
    hero* lead=gpGame->GetHero(p.heroes[0]);
    hero* donor=gpGame->GetHero(p.heroes[1]);
    int i;
    for (i=0;i<2;++i) {
        hero* h=gpGame->GetHero(p.heroes[i]);
        h->initialize(p.heroes[i]);
        h->playerOwner=5;
        h->heroArmy.Initialize();
        h->heroArmy.Add(eCreaturePikeman,i ? 25 : 50,0);
    }
    lead->Level=27;
    donor->Level=1;
    p.resources[WOOD]=124;
    p.resources[GOLD]=90;
    for (i=1;i<6;++i) p.resources[i]=0;
    lead->add_to_backpack(type_artifact(eArtifactAmuletOfTheUndertaker),-1);
    lead->add_to_backpack(type_artifact(eArtifactVampiresCowl),-1);
    lead->add_to_backpack(type_artifact(eArtifactDeadMansBoots),-1);
    Era::aiTurn(5,false);
    check(lead->heroArmy.numTroops[0]==74 && donor->heroArmy.numTroops[0]==1,
          "AI reinforces its best hero and keeps a mobile donor");
    check(lead->IsWieldingArtifact(eArtifactCloakOfTheUndeadKing) ||
          lead->get_backpack(0).type==eArtifactCloakOfTheUndeadKing,"AI assembles a complete recipe from the backpack");
    Era::aiTurn(5,true);
    check(p.resources[WOOD]==120 && p.resources[GOLD]==390,"AI sells only the surplus at turn end");
    armyGroup source=lead->heroArmy,enemy;
    enemy.Initialize();
    enemy.Add(eCreaturePikeman,3,0);
    lead->heroArmy.numTroops[0]=44;
    lead->mana=0;
    Era::aiRecovery(lead,source,enemy,51);
    check(lead->heroArmy.numTroops[0]==64 && lead->mana==51,"AI restores neutral battle mana and two thirds of tier one losses");
    for (i=0;i<4;++i) {
        lead->currMobility=105-i;
        Era::aiPassage(lead);
    }
    check(lead->currMobility==0,"AI stops the third consecutive one-point monolith trip");
    p.numHeroes=0;
    p.heroes[0]=p.heroes[1]=eHeroNone;
    lead->playerOwner=donor->playerOwner=-1;
}

static void checkStackModes()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero* lead=gpGame->GetHero(eHeroIsra);
    lead->initialize(eHeroIsra);
    lead->playerOwner=giCurPlayer;
    lead->SetSS(eSecSkillNecromancy,3);
    lead->heroArmy.Initialize();
    lead->heroArmy.Add(eCreatureSkeleton,500,0);
    lead->heroArmy.Add(eCreatureSkeletonWarrior,300,1);
    b.currArmyGroup=b.currControl=COMBAT_ATTACKER;
    b.currArmyIndex=0;
    b.Heroes[0]=lead;
    b.ArmyGroups[0]=&lead->heroArmy;
    army& actor=b.Armies[0][0];
    army& target=b.Armies[1][0];
    actor.Init(eCreatureBallista,1,lead,COMBAT_ATTACKER,0,87,1);
    target.Init(eCreatureLightCrossbowman,3,NULL,COMBAT_DEFENDER,0,88,4);
    Era::setupModes(b);
    target.SetSpellInfluence(eSpellBlind,3,eMasteryAdvanced,NULL);
    check(Era::keepBlind(actor,target),"A hero's Ballista preserves the Blind effect");
    actor.sMonInfo.numShots=8;
    actor.sMonInfo.m_numSpells=2;
    check(Era::switchMode(b,1) && !actor.sMonInfo.numShots && !actor.sMonInfo.m_numSpells &&
          Era::switchMode(b,2) && actor.sMonInfo.numShots==8 && !actor.sMonInfo.m_numSpells,
          "Action keys hide shots and spell charges while targeting");
    Era::switchMode(b,1);
    Era::switchMode(b,3);
    check(!actor.sMonInfo.numShots && actor.sMonInfo.m_numSpells==2,
          "The spell key preserves a previous melee selection");
    Era::restoreMode(b);
    check(actor.sMonInfo.numShots==8 && actor.sMonInfo.m_numSpells==2,
          "Restoring capabilities does not consume ammunition");
    lead->heroArmy.numTroops[0]-=25;
    b.SkeletonsCreated=350;
    b.skeleton_type=eCreatureSkeleton;
    b.RaiseUndead(0);
    check(b.SkeletonsCreated==105 && lead->heroArmy.numTroops[0]==580,
          "The skeleton cap counts upgrades and replaces losses first");
    if (Era::unitAvailable(eCreatureSantaGremlin)) {
        actor.armyType=eCreatureSantaGremlin;
        actor.numTroops=11;
        b.gAdjacentIndex[87][COMBAT_DIRECTION_NORTHEAST]=88;
        b.cell[88].armyGroup=1;
        b.cell[88].armyIndex=0;
        Era::setupModes(b);
        check(Era::stackSpell(actor)==eSpellIceRay && Era::stackSpellDamage(actor,eSpellIceRay,70)==55 &&
            Era::stackSpellDamage(actor,eSpellIceRay,0)==0 && target.sMonInfo.hitPoints==2 &&
            target.sMonInfo.numShots==1,"Santa's neutral guards, scaled Ice Bolt and spell immunity");
    }
    lead->playerOwner=-1;
}

static void checkCareer()
{
    hero* lead=gpGame->GetHero(eHeroCuthbert);
    hero old=*lead;
    check(Era::advancedClasses() && !Era::reMagic(),"Advanced Classes suppresses incompatible spell rules");
    lead->initialize(eHeroCuthbert);
    check(lead->SSLevel[5]==1 && lead->SSLevel[4]==1,"Chaplain starting skills");
    int initial=lead->GetStoredPrimarySkill(0);
    check(lead->equip_artifact(eArtifactSpeculum,eArtifactSlotMisc1) &&
          lead->equip_artifact(eArtifactSpyglass,eArtifactSlotMisc2) &&
          lead->GetStoredPrimarySkill(0)==initial+1,"The Ancient Spyglass set increases primary skills");
    check(lead->equip_artifact(eArtifactSpyglass,eArtifactSlotMisc3) &&
          lead->GetStoredPrimarySkill(0)==initial+1,"Duplicate equipped pieces count once");
    lead->remove_artifact(eArtifactSlotMisc2);
    check(lead->GetStoredPrimarySkill(0)==initial+1,"A spare equipped piece keeps the set");
    lead->remove_artifact(eArtifactSlotMisc1);
    lead->remove_artifact(eArtifactSlotMisc3);
    check(lead->GetStoredPrimarySkill(0)==initial && akArtifactTraits[108].m_class==ArtifactClassRelic,
          "Breaking the set removes its bonus and preserves ACM artifact rarity");
    lead->playerOwner=5;
    lead->Level=20;
    lead->numSSs=0;
    memset(lead->SSOrder,0,sizeof(lead->SSOrder));
    memset(lead->SSLevel,0,sizeof(lead->SSLevel));
    lead->SetSS(eSecSkillFirstAid,1);
    check(!lead->SSLevel[eSecSkillSiegeBallistics],"ACM machinery overrides shared Warfare in either order");
    lead->SetSS(eSecSkillFirstAid,0);
    Era::setRank(lead,eSecSkillSiegeBallistics,5);
    Era::setRank(lead,eSecSkillLeadership,4);
    check(Era::volleyRange(lead)==3 && Era::unityBonus(lead)==2,
          "Ballistics extends full damage range and Leadership groups alignments");
    Era::setRank(lead,eSecSkillSiegeBallistics,0);
    Era::setRank(lead,eSecSkillLeadership,0);
    check(!Era::volleyRange(lead) && !Era::unityBonus(lead) && !lead->numSSs,
          "Forgetting a skill clears its native slot and extra ranks");
    int skills[]={22,23,1,19,6};
    int i;
    for (i=0; i<5; ++i)
        lead->SetSS(skills[i],3);
    signed char levels[kNumSecSkills];
    int primary=1;
    Era::prepareLevel(lead,primary,levels);
    check(Era::careerValue(3,Era::ActivePath)==1 && Era::careerValue(3,Era::ActiveLevel)==4 &&
          levels[22]==2 && lead->SSLevel[22]==3,"35 class points unlock Master Warrior offers");
    check(Era::careerPromotion(lead,primary,22,-1,levels) && Era::skillRank(lead,22)==4 &&
          lead->SSLevel[22]==3 && *Era::skillText(lead,22),"Master Offense stays outside the original tables");
    check(lead->GetOffenseFactor()>0.349f && lead->GetOffenseFactor()<0.351f,
          "The native combat formula uses Master Offense");
    Era::moveCareer(3,false);
    Era::resetCareer(3);
    check(Era::skillRank(lead,22)==3,"New heroes start with no class bonuses");
    Era::moveCareer(3,true);
    check(Era::skillRank(lead,22)==4,"Campaign carryover restores mastery");
    lead->TakeSS(22,1);
    lead->SetSS(22,3);
    check(Era::skillRank(lead,22)==3,"Relearning a lost skill does not restore a saved Master rank");
    Era::setRank(lead,eSecSkillEstates,5);
    Era::setRank(lead,eSecSkillMagicScholar,5);
    Era::setRank(lead,eSecSkillNecromancy,3);
    check(lead->GetEstatesBonus()==2000 && Era::teachLevel(lead)==5,
          "Grandmaster Estates and Scholar use their fifth rates");
    Era::setCareerValue(3,Era::NecroTarget,1);
    check(lead->getNecromancyCreature()==eCreatureZombie &&
          Era::raisingFactor(lead,0.3f)>0.119f && Era::raisingFactor(lead,0.3f)<0.121f,
          "Alternative Necromancy applies the 80 percent Walking Dead ratio before halving");
    check(Era::minimumMovement(lead,1530)==1530 && !Era::deployTactics() && !Era::classicDiplomacy(),
          "Class settings replace Tactics deployment and classic Diplomacy");
    Era::setRank(lead,eSecSkillArchery,5);
    check(lead->GetArcheryFactor()>0.749f && lead->GetArcheryFactor()<0.751f,
          "Grandmaster Archery reads a per-hero rate");
    lead->SetSS(eSecSkillLeadership,0);
    Era::setRank(lead,eSecSkillNavigation,5);
    static town city;
    city.id=15;
    city.townType=eTownCastle;
    city.playerOwner=5;
    city.occupyingHero=city.garrisonHero=eHeroNone;
    city.set_mask(bitNumber[HALL_CITY_ID] | bitNumber[DWELLING_0_ID] | bitNumber[DWELLING_0_UPG_ID]);
    memset(city.population,0,sizeof(city.population));
    Era::nobleVisit(lead,city,false,false);
    Era::nobleVisit(lead,city,false,false);
    // Sylvia's specialty adds 3% per level (25 * 1.60).
    check(city.population[0]==0 && city.population[7]==40,"Nobility fills the upgraded dwelling once per week");
    long& gold=gpGame->player[5].resources[GOLD];
    long balance=gold;
    gold=1000;
    Era::setCareerValue(3,Era::ActivePath,4);
    Era::setCareerValue(3,Era::ActiveLevel,5);
    Era::nobleVisit(lead,city,true,false);
    Era::nobleVisit(lead,city,true,false);
    check(city.population[7]==120 && gold==16000,"Plundering a town has a separate fourteen-day cooldown");
    gold=balance;
    lead->numSSs=0;
    memset(lead->SSOrder,0,sizeof(lead->SSOrder));
    memset(lead->SSLevel,0,sizeof(lead->SSLevel));
    Era::resetCareer(3);
    Era::setRank(lead,eSecSkillLogistics,4);
    Era::setRank(lead,eSecSkillBattleTactics,5);
    Era::setRank(lead,eSecSkillFirstAid,5);
    Era::setRank(lead,eSecSkillBattlefieldBallistics,5);
    Era::setRank(lead,eSecSkillSiegeBallistics,4);
    TestBattle match;
    combatManager& battle=*match.battle;
    battle.Heroes[0]=lead;
    battle.Heroes[1]=NULL;
    army& stack=battle.Armies[0][0];
    stack.Init(eCreatureDevil,8,lead,COMBAT_ATTACKER,0,87,1);
    battle.Armies[1][0].Init(eCreatureGhostDragon,3,NULL,COMBAT_DEFENDER,0,97,4);
    int priorSpeed=stack.sMonInfo.speed, priorAttack=stack.sMonInfo.attackSkill;
    Era::fieldTraining(battle,true);
    check(stack.sMonInfo.speed==priorSpeed+3 && stack.sMonInfo.attackSkill==priorAttack+10,
          "Warfare, Logistics and siege bonuses combine after deployment");
    battle.turn_number=2;
    Era::trainingRound(battle);
    check(stack.sMonInfo.speed==priorSpeed+2 && Era::trainedShots(&stack,1)==4,
          "First-round speed expires while Warfare and Artillery continue");
    --stack.numTroops;
    stack.residualDamage=2;
    int missing=stack.sMonInfo.hitPoints+2;
    int capacity=Era::tentBudget(lead);
    check(Era::healTroops(&stack,lead,1)==missing && stack.numTroops==8 &&
          stack.residualDamage==0 && Era::tentBudget(lead)==capacity-missing,
          "First Aid spends exactly the hit points restored, including raised troops");
    if (Era::unitAvailable(eCreatureCommanderAttacker)) {
        Era::Commander npc={0};
        Era::resetCommander(lead->id);
        check(Era::commanderState(lead,npc) && npc.status==1,"Advanced Classes Commander recruited");
        npc.level=7;
        npc.faction=5;
        Era::saveCommander(lead->id,npc);
        battle.currControl=COMBAT_ATTACKER;
        battle.currArmyGroup=COMBAT_ATTACKER;
        battle.currArmyIndex=1;
        Era::putCommanders(battle);
        army& captain=battle.Armies[0][1];
        check(battle.numArmies[0]==2 && captain.armyType==eCreatureCommanderAttacker+5,
              "Brute enters with the hero");
        army& enemy=battle.Armies[1][0];
        enemy.numTroops=0;
        long before=gold;
        for (i=0; i<5; ++i)
            Era::afterHit(&captain,&enemy,false,100,false);
        check(Era::careerValue(lead->id,Era::CommanderKills)==4 &&
              Era::careerValue(lead->id,Era::CommanderPath)==1,
              "A Commander chooses a class on the first kill and earns up to four credits per battle");
        // At level eight, 31 kills have unlocked the master's defense
        // against level seven attackers. Previews and actual hits agree.
        Era::setCareerValue(lead->id,Era::CommanderPath,11);
        Era::setCareerValue(lead->id,Era::CommanderKills,31);
        Era::CommanderStatsResult officer={0};
        Era::officerTraits(lead,npc,officer,true);
        enemy.numTroops=3;
        check(Era::officerDamage(&enemy,&captain,101,false,true)==50 &&
              Era::officerDamage(&enemy,&captain,101,false,false)==50,
              "Commander mastery halves a Ghost Dragon hit in the preview and in combat");
        int speedBefore=stack.sMonInfo.speed;
        check(Era::officerCast(captain,stack.gridIndex,eSpellTailWind,3) &&
              stack.sMonInfo.speed>speedBefore && !stack.get_spell_time(eSpellTailWind),
              "A Commander replaces temporary Haste with the class speed bonus");
        Era::finishCommanders(battle);
        check(gold==before+400,"Brute receives gold for each hit including the fifth");
        gold=before;
        Era::setCareerValue(lead->id,Era::CommanderPath,12);
        Era::setCareerValue(lead->id,Era::CommanderKills,31);
        Era::CommanderStatsResult stats;
        check(Era::commanderStats(lead,stats) && stats.ranged && !stats.twice &&
              !strcmp(stats.title,"Sniper"),"A Sniper fires one shot and keeps the selected specialization");
        Era::resetCommander(lead->id);
        check(!Era::careerValue(lead->id,Era::CommanderKills) && !Era::careerValue(lead->id,Era::CommanderPath),
              "A newly hired Commander has no inherited combat credit");
    }
    long original[7];
    for (i=0; i<7; ++i) {
        original[i]=gpGame->player[5].resources[i];
        gpGame->player[5].resources[i]=i==6 ? 15000 : 5;
    }
    check(lead->equip_artifact(eArtifactBallista,eArtifactSlotWarMachine1),
          "An equipped Ballista grants access to the Blacksmith");
    gpGame->player[5].resources[4]=4;
    check(!Era::buyImprovement(lead,0,2,false) && gold==15000 && gpGame->player[5].resources[0]==5,
          "Insufficient crystal leaves the other resource balances untouched");
    gpGame->player[5].resources[4]=5;
    check(Era::buyImprovement(lead,0,2,false) && !gold && !gpGame->player[5].resources[4] &&
          Era::careerValue(lead->id,Era::MachineUpgrades+2)==1,
          "Crippling Blow charges all seven balances once");
    Era::setCareerValue(lead->id,Era::MachineUpgrades+10,1);
    lead->remove_artifact(eArtifactSlotWarMachine1);
    lead->currMobility=500;
    Era::serviceEquipment(lead,1,true);
    check(lead->IsWieldingArtifact(eArtifactBallista) && lead->currMobility==200,
          "Basic Maintainability trades 300 movement for the destroyed Ballista");
    for (i=0; i<7; ++i)
        gpGame->player[5].resources[i]=original[i];
    *lead=old;
}

static void checkMagicMonday()
{
    int day = gpGame->day, week = gpGame->week, month = gpGame->month;
    gpGame->month = gpGame->week = gpGame->day = 1;
    char text[768] = "Growth";
    Era::appendMagicWeek(0, text, sizeof(text));
    gpGame->day = 7;
    Era::appendMagicWeek(0, text, sizeof(text));
    gpGame->week = 2;
    gpGame->day = 1;
    Era::appendMagicWeek(5, text, sizeof(text));
    check(!strcmp(text, "Growth") && !Era::read(Era::CurrentMagicWeek, 1),
          "Magic weeks skip the opening day, weekdays and computer turns");
    Era::appendMagicWeek(0, text, sizeof(text));
    check(strstr(text, "Growth\n\n{Week of Magic}") == text &&
          Era::read(Era::CurrentMagicWeek, 1) == 8,
          "The human's Monday combines growth and magic in the same announcement");
    Era::store(Era::CurrentMagicWeek, 0, 0);
    SRand(2306);
    int expected = SRandom(0, 32767);
    SRand(2306);
    strcpy(text, "Growth");
    Era::appendMagicWeek(0, text, sizeof(text));
    check(!strcmp(text, "Growth") && !Era::read(Era::CurrentMagicWeek, 0)
          && SRandom(0, 32767) == expected,
          "Re-entering the human turn cannot reroll a week without an effect");
    Era::store(Era::CurrentMagicWeek, 1, 0);
    gpGame->day = day;
    gpGame->week = week;
    gpGame->month = month;
}

static void checkStudyVisit()
{
    hero student;
    student.initialize(eHeroGier);
    student.playerOwner = 0;
    student.SSLevel[eSecSkillLearning] = eMasteryBasic;
    int before[4];
    for (int i = 0; i < 4; ++i)
        before[i] = student.GetStoredPrimarySkill(i);
    Era::claimStudy(&student, MAGIC_SCHOOL, before, false);
    check(student.GetStoredPrimarySkill(ePriSkillKnowledge) == before[3],
          "No Learning bonus when a school visit gave no primary skill");
    student.AdjustPrimarySkill(ePriSkillPower, 1);
    // VC6 seed 305 rolls 24 out of 0..100 and picks Knowledge.
    SRand(305);
    Era::claimStudy(&student, MAGIC_SCHOOL, before, false);
    check(student.GetStoredPrimarySkill(ePriSkillPower) == before[2] + 1 &&
          student.GetStoredPrimarySkill(ePriSkillKnowledge) == before[3] + 1,
          "The school can grant Power while Learning independently grants Knowledge");
    // A real roll of 100 must remain outside the bonus range.
    SRand(19);
    Era::claimStudy(&student, MAGIC_SCHOOL, before, false);
    check(student.GetStoredPrimarySkill(ePriSkillPower) == before[2] + 1 &&
          student.GetStoredPrimarySkill(ePriSkillKnowledge) == before[3] + 1,
          "The upper endpoint of the Learning roll gives no bonus");
}

static int survivors(hero& leader, bool attacker)
{
    leader.heroArmy.Initialize();
    leader.heroArmy.Add(eCreaturePikeman, 201, 0);
    Era::FieldSkills combat;
    if (attacker)
        combat.begin(&leader, NULL, &leader.heroArmy, NULL);
    else
        combat.begin(NULL, &leader, NULL, &leader.heroArmy);
    leader.heroArmy.numTroops[0] = 1;
    SRand(6);
    combat.finish(attacker ? 0 : 1);
    return leader.heroArmy.numTroops[0];
}

static void checkSkillLoot()
{
    hero leader;
    leader.initialize(eHeroGier);
    leader.playerOwner = 3;
    leader.Level = 50;
    leader.numSSs = 0;
    memset(leader.SSLevel, 0, sizeof(leader.SSLevel));
    memset(leader.SSOrder, 0, sizeof(leader.SSOrder));
    Era::resetCareer(leader.id);
    // Seed 6 picks ore. The original Estates trigger reads only the attacker.
    long& ore = gpGame->player[leader.playerOwner].resources[ORE];
    long previous = ore;
    Era::setRank(&leader, eSecSkillEstates, 1);
    check(survivors(leader, false) == 1 && ore == previous,
          "The defending winner does not earn the attacker's Estates reward");
    ore = previous;
    check(survivors(leader, true) == 1 && ore == previous + 6,
          "Basic Estates adds one ore plus one per ten hero levels on victory");
    ore = previous;
    Era::setRank(&leader, eSecSkillEstates, 0);

    // Seed 6 gives 25 + 2 * 50 base healing. A single ballista shot
    // subtracts five percentage points from the war machine efficiency.
    int hp = akCreatureTypeTraits[eCreaturePikeman].hitPoints;
    Era::setCareerValue(leader.id, Era::ActivePath, 6);
    Era::setCareerValue(leader.id, Era::ActiveLevel, 4);
    check(survivors(leader, false) == 1 + 475 / hp,
          "A Druid recovers casualties without a tent or the First Aid skill");
    Era::setCareerValue(leader.id, Era::ActivePath, 0);
    Era::setCareerValue(leader.id, Era::ActiveLevel, 0);
    leader.GiveArtifact(type_artifact(eArtifactFirstAidTent), false, false);
    Era::setRank(&leader, eSecSkillFirstAid, 5);
    check(survivors(leader, false) == 1 + 712 / hp,
          "Grandmaster First Aid increases one recovery without a second attempt");
    Era::setRank(&leader, eSecSkillFirstAid, 3);
    Era::setCareerValue(leader.id, Era::MachineUpgrades + 7, 3);
    check(survivors(leader, false) == 1 + 1200 / hp,
          "Ultimate Heal Capacity doubles recovery after applying 120 percent efficiency");
    Era::resetCareer(leader.id);
}

static void checkDiplomacyOffer()
{
    hero leader;
    leader.initialize(eHeroGier);
    leader.playerOwner = 3;
    leader.heroArmy.Initialize();
    leader.heroArmy.Add(eCreatureArchangel, 100, 0);
    Era::resetCareer(leader.id);
    Era::setRank(&leader, eSecSkillDiplomacy, 1);
    long* resources = gpGame->player[leader.playerOwner].resources;
    long gold = resources[GOLD], gems = resources[GEMS];
    const TCreatureTypeTraits& t = akCreatureTypeTraits[eCreatureArchangel];
    // Seed 6 passes the 20% roll and picks a two percent increase.
    // Leave one unit of each resource after paying for two archangels.
    resources[GOLD] = 4 * t.cost[GOLD] + 1;
    resources[GEMS] = 2 * t.cost[GEMS] + 1;
    Era::FieldSkills combat;
    combat.begin(&leader, NULL, &leader.heroArmy, NULL);
    SRand(6);
    combat.finish(0);
    check(t.cost[GEMS] > 0 && leader.heroArmy.numTroops[0] == 102 &&
          resources[GOLD] == 1 && resources[GEMS] == 1,
          "Diplomacy doubles only the gold cost and charges the ordinary gem price");

    resources[GOLD] = 4 * t.cost[GOLD] + 1;
    resources[GEMS] = 2 * t.cost[GEMS];
    combat.begin(&leader, NULL, &leader.heroArmy, NULL);
    SRand(6);
    combat.finish(0);
    check(leader.heroArmy.numTroops[0] == 102 && resources[GOLD] == 4 * t.cost[GOLD] + 1 &&
          resources[GEMS] == 2 * t.cost[GEMS],
          "An AI offer cannot spend the last gem or debit only the gold");

    resources[GEMS] += 1;
    combat.begin(&leader, NULL, &leader.heroArmy, NULL);
    leader.heroArmy.numTroops[0] = 1;
    SRand(6);
    combat.finish(0);
    check(leader.heroArmy.numTroops[0] == 1 && resources[GOLD] == 4 * t.cost[GOLD] + 1 &&
          resources[GEMS] == 2 * t.cost[GEMS] + 1,
          "A lone survivor cannot recruit after the fight");
    resources[GOLD] = gold;
    resources[GEMS] = gems;
    Era::resetCareer(leader.id);
}

static void checkAdventurer()
{
    hero traveler;
    traveler.initialize(eHeroGier);
    traveler.playerOwner = 3;
    traveler.Level = 31;
    Era::resetCareer(traveler.id);
    int month = gpGame->month;
    gpGame->month = 2;
    Era::setCareerValue(traveler.id, Era::ActivePath, 4);
    Era::setCareerValue(traveler.id, Era::ActiveLevel, 4);
    NewmapCell pile;
    pile.type = RESOURCE;
    pile.objectIndex = ORE;
    pile.extraInfo = 8;
    check(Era::adventureStep(&traveler, &pile, 100) == 100 && pile.extraInfo == 8,
          "Passing a non-trigger square does not plunder an object");
    pile.is_trigger = true;
    NewmapCell artifact;
    artifact.type=ARTIFACT;
    artifact.is_trigger=true;
    for (int i=0; i<sizeof(Recorded::movement)/sizeof(Recorded::movement[0]); ++i) {
        const Recorded::Movement& row=Recorded::movement[i];
        SRand(1);
        int refund=Era::adventureStep(&traveler,&artifact,row.cost);
        SRand(4);
        int full=Era::adventureStep(&traveler,&artifact,row.cost);
        referenceCheck(refund==row.minimum && full==row.maximum,row.line,"Artifact Plunder movement");
    }
    // Seed 1 rolls 41. The original restores all movement below 150
    // and leaves half the cost, rounded down, on more expensive ground.
    SRand(1);
    check(Era::adventureStep(&traveler, &pile, 149) == 0 && pile.extraInfo == 8,
          "A Master Adventurer visits a pickup for free below 150 movement");
    SRand(1);
    check(Era::adventureStep(&traveler, &pile, 150) == 75,
          "Plunder halves the charge starting at exactly 150 movement");
    SRand(1);
    check(Era::adventureStep(&traveler, &pile, 151) == 75,
          "Plunder rounds down the remaining movement charge");
    // Seed 4 instead rolls 51 and adds two units in month two.
    SRand(4);
    check(Era::adventureStep(&traveler, &pile, 100) == 100 && pile.extraInfo == 10,
          "Plunder adds ore instead of refunding movement on the second branch");
    pile.custom_resource_info.custom = 1;
    pile.custom_resource_info.index = 17;
    SRand(4);
    check(Era::adventureStep(&traveler, &pile, 100) == 100 && pile.custom_resource_info.qty == 12 &&
          pile.IsCustomized() && pile.get_custom_index() == 17,
          "A plundered guarded pile keeps its original guard index");
    pile.custom_resource_info.qty = (1 << 19) - 1;
    SRand(4);
    Era::adventureStep(&traveler, &pile, 100);
    check(pile.custom_resource_info.qty == (1 << 19) - 1 && pile.get_custom_index() == 17,
          "A full resource quantity cannot spill into the custom guard index");
    pile.type = MONSTER;
    pile.extraInfo = 0;
    SRand(1);
    check(Era::adventureStep(&traveler, &pile, 100) == 100,
          "Master Adventurers still pay movement to attack a monster");
    Era::setCareerValue(traveler.id, Era::ActiveLevel, 5);
    SRand(1);
    check(Era::adventureStep(&traveler, &pile, 100) == 0,
          "A Grandmaster Adventurer can plunder a monster approach");
    gpGame->month = month;

    Era::setRank(&traveler, eSecSkillEstates, 2);
    check(Era::enrich(&traveler, GOLD, 400) == 900 && Era::enrich(&traveler, ORE, 6) == 10,
          "Advanced Estates uses different level intervals for gold and ore");
    Era::setCareerValue(traveler.id, Era::MachineUpgrades + 3, 3);
    check(Era::supplyDistance(&traveler) == 0, "A supply upgrade alone grants no movement");
    traveler.GiveArtifact(type_artifact(eArtifactAmmoCart), false, false);
    check(Era::supplyDistance(&traveler) == 300, "The equipped supply cart grants 100 movement per rank");
    long& gold = gpGame->player[traveler.playerOwner].resources[GOLD];
    long previous = gold;
    gold = 0;
    traveler.GiveArtifact(type_artifact(eArtifactStatesmansMedal), false, false);
    Era::bankMedal(&traveler, false);
    check(gold == 7200, "The Statesman's Medal pays 1000 gold plus 200 per level for a bank");
    traveler.GiveArtifact(type_artifact(eArtifactDiplomatsRing), false, false);
    traveler.GiveArtifact(type_artifact(eArtifactAmbassadorsSash), false, false);
    Era::bankMedal(&traveler, false);
    check(gold == 21600, "Wearing all three diplomatic pieces doubles the next bank reward");
    gold = previous;
    Era::resetCareer(traveler.id);
}

static void checkBallistaImpact()
{
    hero gunner;
    gunner.initialize(eHeroGier);
    gunner.playerOwner = 3;
    Era::resetCareer(gunner.id);
    Era::setCareerValue(gunner.id, Era::MachineUpgrades + 2, 3);
    TestBattle match;
    combatManager& battle = *match.battle;
    battle.Heroes[0] = &gunner;
    army& engine = battle.Armies[0][0];
    army& defenders = battle.Armies[1][0];
    engine.Init(eCreatureBallista, 1, &gunner, COMBAT_ATTACKER, 0, 87, 0);
    defenders.Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 97, 0);
    Era::startEquipment(battle);
    TCreatureTypeTraits before = defenders.sMonInfo;
    int hp = defenders.numTroops * before.hitPoints;
    Era::machineImpact(&engine, &defenders, true, hp);
    check(defenders.sMonInfo.attackSkill == before.attackSkill && defenders.sMonInfo.hitPoints == before.hitPoints,
          "A blocked shot cannot consume the first Crippling Blow");
    --defenders.numTroops;
    Era::machineImpact(&engine, &defenders, true, hp);
    check(defenders.sMonInfo.attackSkill == max(0, before.attackSkill - 4) &&
          defenders.sMonInfo.defenseSkill == max(0, before.defenseSkill - 4) &&
          defenders.sMonInfo.speed == before.speed - 1 &&
          defenders.sMonInfo.hitPoints == before.hitPoints - 1 &&
          defenders.origHitPoints == defenders.sMonInfo.hitPoints,
          "The first damaging shot from a fully upgraded ballista cripples a Pikeman stack");
    Era::resetCareer(gunner.id);
}

static void checkGrimoire()
{
    checkBallistaImpact();
    checkAdventurer();
    checkSkillLoot();
    checkDiplomacyOffer();
    checkMagicMonday();
    checkStudyVisit();
    hero* caster=gpGame->GetHero(eHeroAdela);
    hero old=*caster;
    caster->initialize(eHeroAdela);
    caster->playerOwner=0;
    caster->Level=38;
    caster->numSSs=0;
    memset(caster->SSLevel,0,sizeof(caster->SSLevel));
    memset(caster->SSOrder,0,sizeof(caster->SSOrder));
    Era::resetCareer(9);
    for (int i=14; i<=18; ++i)
        Era::setRank(caster,i,5);
    Era::setRank(caster,eSecSkillWisdom,5);
    Era::setRank(caster,eSecSkillSorcery,5);
    Era::setCareerValue(9,Era::ActivePath,2);
    Era::setCareerValue(9,Era::ActiveLevel,5);
    Era::setCareerValue(9,Era::SpellUpgrade+53,1);
    Era::setCareerValue(9,Era::SpellProgress+53,4);
    Era::setCareerValue(9,Era::SpellUpgrade+66,2);
    check(akSpellTraits[eSpellLightningBolt].m_power_factor==30 &&
          akSpellTraits[eSpellTailWind].m_manaCost[3]==14,"Advanced Classes installs the spell rules");
    TestBattle match;
    combatManager& b=*match.battle;
    b.Heroes[0]=caster;
    army& ally=b.Armies[0][0];
    army& foe=b.Armies[1][0];
    ally.Init(eCreatureDevil,5,caster,COMBAT_ATTACKER,0,87,1);
    foe.Init(eCreatureGhostDragon,2,NULL,COMBAT_DEFENDER,0,97,4);
    caster->SetSpellAccess(eSpellMagicBolt,true,true);
    caster->SetSpellAccess(eSpellTailWind,true,true);
    check(akHeroSpecificAbilities[13].m_type==eHeroAbilitySecondarySkill &&
          akHeroSpecificAbilities[13].m_subject==16 &&
          akHeroSpecificAbilities[38].m_type==eHeroAbilityCreature &&
          akHeroSpecificAbilities[38].m_subject==28,"ACM applies Sanya's Water Magic and Rissa's Gremlins");
    TCreatureTypeTraits gremlin=akCreatureTypeTraits[28];
    check(Era::specialty(32,28,gremlin) && gremlin.damageLowBound==akCreatureTypeTraits[28].damageLowBound+2 &&
          gremlin.hitPoints==akCreatureTypeTraits[28].hitPoints*141/100 &&
          gremlin.speed==akCreatureTypeTraits[28].speed+1,"Specialists improve damage, speed and health by tier");
    Era::studyMagic(b,0,120);
    b.turn_number=1;
    check(Era::spellTurn(b,caster,15) && Era::spellPermitted(caster,53) &&
          Era::spellTurn(b,caster,53) && !Era::spellTurn(b,caster,15),
          "Adela and Grandmaster Mage each grant a bonus cast");
    ++b.turn_number;
    check(Era::spellPermitted(caster,15) && Era::spellTurn(b,caster,53) && !Era::spellTurn(b,caster,15),
          "Only the Grandmaster cast refreshes every round");
    hero* solmyr=gpGame->GetHero(eHeroSolmyr);
    hero saved=*solmyr;
    solmyr->initialize(eHeroSolmyr);
    solmyr->playerOwner=1;
    solmyr->Level=15;
    solmyr->SetSpellAccess(SpellID(19),true,true);
    solmyr->SetSpellAccess(eSpellMagicBolt,true,true);
    b.Heroes[1]=solmyr;
    Era::studyMagic(b,1,80);
    check(Era::spellTurn(b,solmyr,15) && Era::spellPermitted(solmyr,19) &&
          !Era::spellPermitted(solmyr,15) && !Era::spellTurn(b,solmyr,19),
          "A level 15 Solmyr has one extra Chain Lightning");
    ++b.turn_number;
    check(Era::spellPermitted(solmyr,15) && solmyr->SpellIsAvailable(15) &&
          !Era::spellTurn(b,solmyr,15),"Specialty limits never remove spells from the book");
    b.Heroes[1]=NULL;
    *solmyr=saved;
    Era::store(Era::CurrentMagicWeek,0,9);
    Era::studyMagic(b,0,120);
    check(Era::arcaneDamage(caster,15,83)==166 && Era::arcaneDamage(caster,16,83)==83,
          "The Magic Arrow week doubles only Magic Arrow damage");
    Era::store(Era::CurrentMagicWeek,0,44);
    int mana=caster->mana;
    Era::studyMagic(b,0,120);
    check(caster->mana==mana+10,"Week of Mana gives ten points on entering combat");
    // AC_Function_84 limits the one-time speed change to monster IDs below
    // 145. Spell effects still apply normally outside this weekly bonus.
    int oldSpeed=ally.sMonInfo.speed, oldFoe=foe.sMonInfo.speed;
    bool installed=Era::unitAvailable(eCreatureDracolich);
    if (installed) {
        b.Armies[0][1].Init(eCreatureDracolich,2,caster,COMBAT_ATTACKER,1,104,1);
        b.Armies[1][1].Init(eCreatureDracolich,2,NULL,COMBAT_DEFENDER,1,114,4);
        b.numArmies[0]=b.numArmies[1]=2;
    }
    int speed0=installed ? b.Armies[0][1].sMonInfo.speed : 0;
    int speed1=installed ? b.Armies[1][1].sMonInfo.speed : 0;
    Era::store(Era::CurrentMagicWeek,0,30);
    Era::studyMagic(b,0,120);
    Era::spellTurn(b,caster,eSpellTailWind);
    ++b.turn_number;
    Era::spellTurn(b,caster,eSpellTailWind);
    check(ally.sMonInfo.speed==oldSpeed+1 && foe.sMonInfo.speed==oldFoe &&
          (!installed || b.Armies[0][1].sMonInfo.speed==speed0),
          "Haste week grants one speed to ordinary allies only, once per battle");
    Era::store(Era::CurrentMagicWeek,0,29);
    Era::studyMagic(b,0,120);
    foe.sMonInfo.speed=2;
    Era::spellTurn(b,caster,eSpellMuckAndMire);
    check(foe.sMonInfo.speed==2 && ally.sMonInfo.speed==oldSpeed+1 &&
          (!installed || b.Armies[1][1].sMonInfo.speed==speed1),
          "Slow week respects the speed floor and ignores expansion enemies");
    Era::studyMagic(b,0,120);
    foe.sMonInfo.speed=oldFoe;
    Era::spellTurn(b,caster,eSpellMuckAndMire);
    ++b.turn_number;
    Era::spellTurn(b,caster,eSpellMuckAndMire);
    check(foe.sMonInfo.speed==oldFoe-1, "Slow week removes one speed only once per battle");
    b.numArmies[0]=b.numArmies[1]=1;
    ally.sMonInfo.speed=oldSpeed;
    foe.sMonInfo.speed=oldFoe;
    Era::store(Era::CurrentMagicWeek,0,31);
    Era::studyMagic(b,0,120);
    Era::inheritMagic(b,0);
    check(ally.get_spell_time(eSpellBless)==99 && !foe.get_spell_time(eSpellBless),
          "Week of Bless applies to troops led by a hero");
    Era::store(Era::CurrentMagicWeek,0,0);
    Era::studyMagic(b,0,120);
    int countBefore=ally.numTroops, manaBefore=caster->mana;
    caster->mana=32;
    ally.numTroops=40;
    Era::cloneCost(caster,&ally);
    check(caster->mana==32-40*ally.sMonInfo.hitPoints/2000,"Clone charges mana for the whole stack");
    ally.numTroops=1000;
    Era::cloneCost(caster,&ally);
    check(caster->mana==18,"Clone keeps the ordinary casting reserve");
    caster->mana=short(manaBefore);
    ally.numTroops=countBefore;
    int def=foe.sMonInfo.defenseSkill;
    int cold=foe.sMonInfo.speed;
    check(Era::impact(&foe,caster,16,10)==10 && foe.sMonInfo.speed==max(3,cold-2),
          "Grandmaster Ice Bolt permanently reduces speed");
    Era::impact(&foe,caster,23,10);
    check(foe.sMonInfo.defenseSkill==def-4,"Grandmaster Meteor Shower crushes armor");
    Era::impact(&foe,caster,21,30);
    int hit=foe.residualDamage;
    ++b.turn_number;
    Era::enchantedRound(b);
    check(foe.residualDamage==hit+15,"Grandmaster Fireball burns at the end of the round");
    Era::enchantedRound(b);
    check(foe.residualDamage==hit+15,"Fire damage is consumed once");
    ally.SetSpellInfluence(eSpellShield,5,eMasteryExpert,caster);
    check(Era::enchantedDamage(&foe,&ally,50,false,true)==0 &&
          Era::enchantedDamage(&foe,&ally,50,false,false)==0 &&
          Era::enchantedDamage(&foe,&ally,50,false,false)==50,
          "Previewing damage preserves an unspent shield, the first attack consumes it");
    ally.CancelIndividualSpell(eSpellShield);
    ally.SetSpellInfluence(eSpellToughSkin,6,eMasteryExpert,caster);
    int tough=ally.sMonInfo.defenseSkill;
    Era::enchantedRound(b);
    check(ally.sMonInfo.defenseSkill==tough-5,"Stone Skin's first round bonus expires separately");
    ally.CancelIndividualSpell(eSpellToughSkin);
    foe.SetSpellInfluence(eSpellBlind,3,eMasteryExpert,caster);
    check(Era::keepSpell(foe,eSpellBlind,NULL,true) && foe.get_spell_time(eSpellBlind)==1 &&
          !Era::keepSpell(foe,eSpellBlind,NULL,true),"Improved Blind resists one dispel");
    foe.CancelIndividualSpell(eSpellBlind);
    int base=akSpellTraits[eSpellTailWind].m_mastery_bonus[3];
    int speed=ally.sMonInfo.speed;
    ally.SetSpellInfluence(eSpellTailWind,3,eMasteryExpert,caster);
    check(ally.sMonInfo.speed>speed+base && akSpellTraits[eSpellTailWind].m_mastery_bonus[3]==base,
          "The caster's training changes only the affected stack");
    int boosted=ally.sMonInfo.speed;
    ally.SetSpellInfluence(eSpellTailWind,1,eMasteryBasic,caster);
    check(ally.get_spell_time(eSpellTailWind)==1 && ally.get_spell_level(eSpellTailWind)==eMasteryBasic &&
          ally.sMonInfo.speed<=boosted,
          "Recasting Haste replaces both the strength and duration of the first spell");
    ally.CancelIndividualSpell(eSpellTailWind);
    check(ally.sMonInfo.speed==speed+1,"Only one undispellable Master Haste step survives a recast");
    ally.SetSpellInfluence(eSpellMuckAndMire,1,eMasteryExpert,caster);
    ally.CancelIndividualSpell(eSpellMuckAndMire);
    check(ally.sMonInfo.speed==speed,"Master Slow cancels the undispellable Haste step");
    check(Era::duration(caster,55)<55 && Era::duration(NULL,55)==55,"Optional duration uses the caster");
    int unit=eCreatureFireElemental;
    int count=Era::elemental(caster,eSpellSummonFireElemental,1,3,unit);
    check(unit==eCreatureEnergyElemental && count>20,"Grandmaster summoning uses total health and upgraded elementals");
    {
        Era::Practice exercise(b,caster,eSpellMagicBolt,eMasteryExpert);
        Era::Practice::strike(&foe,eSpellMagicBolt,1);
    }
    check(!Era::careerValue(9,Era::SpellUpgrade+15),"A surviving enemy grants no Magic Arrow rank");
    {
        Era::Practice exercise(b,caster,eSpellMagicBolt,eMasteryExpert);
        Era::Practice::strike(&foe,eSpellMagicBolt,9999);
        foe.numTroops=0;
    }
    check(Era::careerValue(9,Era::SpellUpgrade+15)==1 &&
          Era::arcaneDamage(caster,15,1000)==1010,"A lethal Magic Arrow upgrades once for the next cast");
    check(Era::careerValue(9,Era::ArrowWins)==1,"A lethal arrow also trains school mastery independently");
    Era::clearTraining();
    Era::moveCareer(9,false);
    Era::resetCareer(9);
    Era::moveCareer(9,true);
    check(Era::careerValue(9,Era::SpellProgress+53)==4 &&
          Era::careerValue(9,Era::SpellUpgrade+15)==1,"Campaign carryover preserves casts and ranks");
    Era::setCareerValue(9,Era::ActivePath,6);
    Era::setCareerValue(9,Era::ActiveLevel,4);
    Era::studyMagic(b,0,80);
    Era::setCareerValue(9,Era::DruidMemory,1+8*eCreatureDevil);
    Era::setCareerValue(9,Era::DruidMemory+1,4);
    Era::inheritMagic(b,0);
    check(ally.get_spell_time(eSpellShield)==2 && ally.get_spell_level(eSpellShield)==eMasteryExpert &&
          !Era::careerValue(9,Era::DruidMemory),"Druid restores matching buffs for two rounds and consumes the memory");
    Era::resetCareer(9);
    Era::clearTraining();
    *caster=old;
}

static void checkRivals()
{
    playerData& p=gpGame->player[5];
    p.isHuman=false;
    gpGame->playerDead[5]=false;
    gpGame->day=gpGame->week=gpGame->month=1;
    hero* lead=gpGame->GetHero(eHeroGem);
    hero old=*lead;
    lead->initialize(eHeroGem);
    lead->playerOwner=5;
    // Granting experience before placement can start an AI level-up. A
    // partially assigned position is still off the map, even at (0,0).
    lead->mapX=lead->mapY=0;
    lead->mapZ=gpGame->GetNumMapLevels();
    check(lead->get_special_terrain()==NOTHING &&
          lead->get_location_special_terrain()==MAGIC_TERRAIN_INVALID,
          "AI spell evaluation ignores missing map levels");
    lead->mapZ=-1;
    check(lead->get_special_terrain()==NOTHING &&
          lead->get_location_special_terrain()==MAGIC_TERRAIN_INVALID,
          "An unplaced AI hero has no terrain bonuses");
    lead->heroArmy.Initialize();
    lead->heroArmy.Add(eCreaturePikeman,50,0);
    lead->SetSpellAccess(eSpellDimensionWalk,true,true);
    lead->mana=5;
    lead->currMobility=1200;
    lead->experience=0;
    lead->Level=1;
    p.resources[GOLD]=90;
    p.resources[WOOD]=3;
    Era::rivalTurn(5);
    check(p.resources[GOLD]==90 && lead->heroArmy.numTroops[0]==90 && lead->currMobility==1200,
          "Opening forces arrive before the first payday");
    check(lead->is_in_spellbook(eSpellFlight) && !lead->is_in_spellbook(eSpellDimensionWalk),
          "AI Dimension Door is exchanged for Fly");
    gpGame->day=2;
    Era::rivalTurn(5);
    check(p.resources[GOLD]==3090 && p.resources[WOOD]==5 && lead->heroArmy.numTroops[0]==93,
          "Payday pays the player once and adds reinforcements by tier");
    check(lead->experience==1000 && lead->mana==15 && lead->currMobility==1500 &&
          lead->is_in_spellbook(eSpellTailWind) && lead->is_in_spellbook(eSpellCure),
          "AI heroes receive daily training, movement, mana and useful spells");
    Era::rivalTurn(5);
    check(p.resources[GOLD]==3090 && lead->heroArmy.numTroops[0]==93,"A resumed turn cannot pay twice");
    armyGroup before=lead->heroArmy;
    lead->heroArmy.numTroops[0]=59;
    Era::rivalRecovery(lead,before);
    check(lead->heroArmy.numTroops[0]==77,"Only surviving creatures receive the loss refund");
    check(Era::battleExperience(lead,999)==999,"An AI army can keep its normal experience");
    lead->playerOwner=0;
    check(Era::battleExperience(lead,999)==1498,"Battle experience is truncated after the percentage");
    type_point pnt(2,2,0);
    NewmapCell* tile=gpGame->get_cell(pnt);
    NewmapCell original=*tile;
    tile->type=MONSTER;
    tile->objectIndex=eCreaturePikeman;
    tile->extraInfo=0;
    tile->is_trigger=1;
    tile->monster_info.qty=4000;
    tile->monster_info.disposition=4;
    gpGame->day=1;
    Era::store(Era::ChallengeChoice,1,1+8192+4+512);
    Era::challengeDay();
    check(Era::crowd(tile,pnt)==4000,"Growth records the week a neutral stack reaches the map cap");
    gpGame->week=2;
    Era::challengeDay();
    check(tile->monster_info.qty==4000 && Era::crowd(tile,pnt)==4400,
          "Extra neutral creatures survive beyond the twelve-bit map quantity");
    Era::crowdLeft(tile,pnt,3032);
    check(Era::crowd(tile,pnt)==3032,"Retreating against a damaged stack clears its surplus");
    *tile=original;
    armyGroup guards;
    guards.Initialize();
    guards.Add(eCreaturePikeman,90,0);
    guards.Add(eCreatureLightCrossbowman,90,1);
    Era::bankGrowth(guards);
    check(guards.numTroops[0]==105 && guards.numTroops[1]==102,
          "The starting creature bank bonus is divided among eligible stacks");
    TestBattle match;
    combatManager& b=*match.battle;
    b.Heroes[0]=lead;
    b.IsHuman[0]=true;
    b.IsHuman[1]=false;
    b.combatTown=NULL;
    army& ally=b.Armies[0][0];
    army& enemy=b.Armies[1][0];
    ally.Init(eCreaturePikeman,90,lead,COMBAT_ATTACKER,0,87,0);
    enemy.Init(eCreatureOgreMage,12,NULL,COMBAT_DEFENDER,0,97,0);
    Era::store(Era::ChallengeChoice,1,1+2048+(4<<18));
    // After the 14 encounter rolls, VC6 produces 12010, 3653, 42909,
    // 56178. These pick magic reduction, double damage, strike and
    // return, and Ice Bolt from the shrinking list of melee abilities.
    SRand(14287);
    Era::beginChallenge(b,pnt);
    check(enemy.sMonInfo.m_numSpells==0,"Neutral casting option suppresses Ogre Mage Bloodlust");
    check(Era::guardReturn(&enemy) && Era::guardMagic(&enemy,24)==12,
          "Neutral stack abilities include return after striking and resistance");
    SRand(301);
    int expected=SRandom(1,100);
    SRand(301);
    int preview=Era::guardDamage(&enemy,&ally,55,true);
    check(preview==110 && expected==SRandom(1,100) && ally.numTroops==90,
          "Damage previews apply guaranteed bonuses without rolling spells");
    enemy.Init(eCreatureOgreMage,12,NULL,COMBAT_DEFENDER,0,97,0);
    check(!Era::guardReturn(&enemy) && Era::guardMagic(&enemy,24)==24 &&
          Era::guardDamage(&enemy,&ally,55,false)==55,"A reused stack slot releases all temporary talents");
    *lead=old;
}

static void checkEnhancements()
{
    int human=gpGame->player[0].isHuman;
    gpGame->player[0].isHuman=true;
    TestBattle match;
    combatManager& b=*match.battle;
    b.currArmyGroup=b.currControl=COMBAT_ATTACKER;
    b.currArmyIndex=0;
    b.IsLocalHuman[0]=b.IsHuman[0]=true;
    b.IsLocalHuman[1]=b.IsHuman[1]=false;
    b.autoCombatOn=0;
    b.giNextAction=COMBAT_ACTION_NONE;
    b.gbThisNetHasControl=0;
    army& ally=b.Armies[0][0];
    army& other=b.Armies[1][0];
    ally.Init(eCreaturePikeman,90,NULL,COMBAT_ATTACKER,0,87,0);
    other.Init(eCreatureOgreMage,12,NULL,COMBAT_DEFENDER,0,97,0);
    Era::clearOrder();
    check(!Era::orderAll(b,false),"Quick combat cannot queue a local order");
    gConfig.QuickCombat=0;
    check(Era::orderAll(b,false) && b.giNextAction==COMBAT_ACTION_ARMY_DEFENSE,
          "Defend all starts with the selected human stack");
    b.giNextAction=COMBAT_ACTION_NONE;
    b.currArmyGroup=b.currControl=COMBAT_DEFENDER;
    Era::nextOrder(b);
    b.currArmyGroup=b.currControl=COMBAT_ATTACKER;
    Era::nextOrder(b);
    check(b.giNextAction==COMBAT_ACTION_NONE,"Controlled orders stop when the opponent acts");
    Era::store(Era::EnhancementOptions,0,1+511-4);
    check(Era::orderAll(b,false),"A map can override the default controlled order");
    b.giNextAction=COMBAT_ACTION_NONE;
    b.currArmyGroup=b.currControl=COMBAT_DEFENDER;
    Era::nextOrder(b);
    check(b.giNextAction==COMBAT_ACTION_NONE,"Defend all skips the opponent");
    b.currArmyGroup=b.currControl=COMBAT_ATTACKER;
    Era::nextOrder(b);
    check(b.giNextAction==COMBAT_ACTION_ARMY_DEFENSE,"The order resumes with the next friendly stack");
    Era::clearOrder();
    b.giNextAction=COMBAT_ACTION_NONE;
    Era::nextOrder(b);
    check(b.giNextAction==COMBAT_ACTION_NONE,"Whole-side orders never cross rounds");
    gConfig.QuickCombat=1;
    hero* lead=gpGame->GetHero(eHeroGem);
    hero old=*lead;
    lead->initialize(eHeroGem);
    lead->playerOwner=0;
    town city;
    city.playerOwner=0;
    city.ManaVortexFull=true;
    check(!Era::automaticVortex(city,*lead),"The human player chooses when to spend a Mana Vortex");
    gpGame->player[0].isHuman=false;
    check(Era::automaticVortex(city,*lead),"Computer keeps automatic Mana Vortex on its own turn");
    city.playerOwner=1;
    check(!Era::automaticVortex(city,*lead),"A passing computer hero cannot consume a foreign vortex");
    int n=gpGame->BlackMarkets.size();
    gpGame->BlackMarkets.resize(n+1);
    for (int i=0;i<7;++i)
        gpGame->BlackMarkets[n].artifacts[i]=TArtifact(i ? -1 : 7);
    NewmapCell c;
    c.type=BLACK_MARKET;
    c.extraInfo=n;
    type_point pnt(1,1,0);
    strcpy(gText,"Black Market");
    check(!Era::preview(&c,pnt,0,false),"An unknown market does not disclose its inventory");
    Era::rememberSite(*lead,&c,pnt);
    check(Era::preview(&c,pnt,0,false) && strstr(gText,"Available artifacts: 1"),
          "A team can check a visited market without entering the shop");
    gpGame->BlackMarkets.resize(n);
    if (modFile("Game Enhancement Mod","gem_hota.pac")) {
        int loaded=0;
        for (int cls=0;cls<18;++cls)
            for (int sex=0;sex<2;++sex) {
                lead->hero_class=THeroClass(cls);
                lead->set_sex(TSex(sex));
                CSprite* sprite=Era::combatPortrait(*lead);
                if (sprite) {
                    if (sprite->GetWidth()>0 && sprite->GetNumSeqs()>0 && sprite->GetNumFrames(0)>0)
                        ++loaded;
                    sprite->Dispose();
                }
            }
        check(loaded==36,"GEM archive resolves every hero class and sex to a battle sprite");
    }
    *lead=old;
    gpGame->player[0].isHuman=human;
}

static void checkResearch()
{
    int player=giCurPlayer;
    giCurPlayer=0;
    playerData& p=gpGame->player[0];
    bool human=p.isHuman;
    bool local=p.isLocal;
    p.isHuman=p.isLocal=true;
    gpGame->day=gpGame->week=gpGame->month=1;
    town city;
    city.id=11;
    city.mapX=city.mapY=6;
    city.mapZ=0;
    city.townType=eTownTower;
    city.playerOwner=0;
    city.occupyingHero=eHeroGem;
    city.garrisonHero=eHeroNone;
    city.set_mask(bitNumber[MAGE_GUILD_ID]);
    city.mageLevel=1;
    memset(city.townSpells,-1,sizeof(city.townSpells));
    int n=0;
    city.SpellDisabledMask.reset();
    for (int id=0;id<kNumSpells;++id)
        if (akSpellTraits[id].m_level==1 && akSpellTraits[id].m_townGetsItChance[eTownTower]>0 &&
            !gpGame->m_spellDisabledInfo[id]) {
            if (n<6)
                city.townSpells[0][n]=SpellID(id);
            if (++n>6)
                city.SpellDisabledMask.set(id);
        }
    check(n>=6,"The Tower has a library reserve at spell level one");
    if (n>=6) {
        SpellID fixed=city.townSpells[0][0];
        SpellID old=city.townSpells[0][1];
        SpellID library=city.townSpells[0][5];
        TownExtra setup;
        setup.m_fixedSpells.reset();
        setup.m_fixedSpells.set(fixed);
        city.set_spells_available();
        Era::setupResearch(city,setup);
        hero* h=gpGame->GetHero(eHeroGem);
        hero saved=*h;
        h->initialize(eHeroGem);
        h->playerOwner=0;
        if (!h->IsWieldingArtifact(eArtifactSpellbook))
            h->GiveArtifact(type_artifact(eArtifactSpellbook),true,true);
        h->ForgetSpell(library);
        long resources[7];
        memcpy(resources,p.resources,sizeof(resources));
        for (int i=0;i<7;++i)
            p.resources[i]=2;
        p.resources[GOLD]=1001;
        check(!Era::researchSpell(city,0,0,0,true) && city.townSpells[0][0]==fixed,
              "Map-mandated scrolls cannot be replaced");
        p.resources[GEMS]=1;
        check(!Era::researchSpell(city,0,1,0,false) && p.resources[GOLD]==1001 && p.resources[CRYSTAL]==2,
              "Research charges nothing when one resource is short");
        p.resources[GEMS]=2;
        check(Era::researchSpell(city,0,1,0,false) && city.townSpells[0][1]==library &&
              city.townSpells[0][5]==old && p.resources[WOOD]==2 && p.resources[ORE]==2 &&
              !p.resources[MERCURY] && !p.resources[SULFUR] && !p.resources[CRYSTAL] && !p.resources[GEMS] &&
              p.resources[GOLD]==1,"Research consumes the Tower reserve and all five costs atomically");
        city.GiveSpells(NULL);
        check(Era::pendingResearch(city,0,1) && !h->is_in_spellbook(library),
              "An open scroll remains unavailable to the visiting hero");
        {
            TGzFile file("research-test.gz","wb6");
            check(Era::saveState(&file),"Save open research and its queue");
        }
        Era::clearMapState();
        {
            TGzFile file("research-test.gz","rb");
            check(Era::loadState(&file) && Era::pendingResearch(city,0,1) &&
                  Era::read(Era::ResearchQueue,city.id*5*71+1)==old+1,"Restore the paid scroll and queue order");
        }
        DeleteFileA("research-test.gz");
        for (int j=0;j<7;++j)
            p.resources[j]=5000;
        check(!Era::researchSpell(city,0,1,0,true) && !Era::researchSpell(city,0,2,0,true),
              "One paid research per town per day");
        ++gpGame->day;
        check(!Era::researchSpell(city,0,2,0,true),"Complete one scroll before opening another");
        check(Era::researchSpell(city,0,1,-1,true) && p.resources[GOLD]==5000 &&
              h->is_in_spellbook(library) && !Era::researchSpell(city,0,1,0,true),
              "Free completion teaches the spell and permanently locks its slot");
        check(Era::researchSpell(city,0,2,0,false),"Another scroll can open after free completion");
        city.set_mask(bitNumber[MAGE_GUILD_ID]|bitNumber[LIBRARY_ID]);
        city.set_spells_available();
        Era::researchLibrary(city);
        check(!Era::pendingResearch(city,0,2) && city.maxTownSpellAvailable[0]==6 &&
              Era::read(Era::ResearchQueue,city.id*5*71)==0,
              "A new Library removes the final reserve and closes exhausted research");
        memcpy(p.resources,resources,sizeof(resources));
        *h=saved;
    }
    p.isHuman=human;
    p.isLocal=local;
    giCurPlayer=player;
}

static void checkTownCommands()
{
    int player=giCurPlayer;
    giCurPlayer=0;
    playerData& p=gpGame->player[0];
    bool human=p.isHuman;
    bool local=p.isLocal;
    p.isHuman=p.isLocal=true;
    long resources[7];
    memcpy(resources,p.resources,sizeof(resources));
    memset(p.resources,0,sizeof(resources));
    hero* h=gpGame->GetHero(eHeroGem);
    hero saved=*h;
    h->initialize(eHeroGem);
    h->playerOwner=0;
    h->heroArmy.Initialize();
    h->heroArmy.Add(eCreaturePikeman,5,6);
    town city;
    city.id=12;
    city.mapX=city.mapY=6;
    city.mapZ=0;
    city.townType=eTownCastle;
    city.playerOwner=0;
    city.occupyingHero=eHeroGem;
    city.garrisonHero=eHeroNone;
    city.set_mask(bitNumber[HALL_CITY_ID]|bitNumber[DWELLING_0_ID]);
    armyGroup& home=city.get_army();
    home.Initialize();
    home.Add(eCreaturePikeman,3,0);
    int cost=akCreatureTypeTraits[eCreatureHalberdier].cost[GOLD]-akCreatureTypeTraits[eCreaturePikeman].cost[GOLD];
    p.resources[GOLD]=8*cost-1;
    check(cost>0 && !Era::upgradeUnits(city,115,false,false),"Town upgrades require the upgraded dwelling");
    city.set_mask(bitNumber[HALL_CITY_ID]|bitNumber[DWELLING_0_ID]|bitNumber[DWELLING_0_UPG_ID]);
    check(Era::upgradeUnits(city,-1,true,false) && p.resources[GOLD]==8*cost-1 &&
          home.armies[0]==eCreaturePikeman && h->heroArmy.armies[6]==eCreaturePikeman,
          "Insufficient gold leaves both armies and the wallet unchanged");
    p.resources[GOLD]=8*cost;
    check(Era::upgradeUnits(city,146,false,false) && p.resources[GOLD]==3*cost &&
          home.armies[0]==eCreaturePikeman && h->heroArmy.armies[6]==eCreatureHalberdier,
          "A-click upgrades just the visiting hero's last slot");
    h->heroArmy.armies[6]=eCreaturePikeman;
    p.resources[GOLD]=8*cost;
    check(Era::upgradeUnits(city,-1,true,false) && !p.resources[GOLD] &&
          home.armies[0]==eCreatureHalberdier && h->heroArmy.armies[6]==eCreatureHalberdier &&
          home.numTroops[0]==3 && h->heroArmy.numTroops[6]==5,
          "A single purchase upgrades both rows at the native price");
    memcpy(p.resources,resources,sizeof(resources));
    *h=saved;
    p.isHuman=human;
    p.isLocal=local;
    giCurPlayer=player;
}

static void checkFestival()
{
    TCreatureType original[kNumTownTypes][TOWN_DWELLING_SLOTS];
    memcpy(original,gDwellingType,sizeof(original));
    unsigned elf=akCreatureTypeTraits[eCreatureGrandElf].attributes;
    unsigned dragon=akCreatureTypeTraits[eCreatureRedDragon].attributes;
    int speed=akCreatureTypeTraits[eCreatureSkeleton].speed;
    check(Era::mixFestival(832) && Era::read(Era::FestivalSeed,0)==832 &&
          !(akCreatureTypeTraits[eCreatureGrandElf].attributes&creatureShootingArmy) &&
          (akCreatureTypeTraits[eCreatureRedDragon].attributes&creatureUndead) &&
          akCreatureTypeTraits[eCreatureSkeleton].speed==2 && Era::spellDiscount(2)==-2,
          "The optional April roster changes traits and reverses the Mage discount");
    bool valid=true;
    for (int t=0;t<kNumTownTypes;++t)
        for (int i=0;i<kNumCreatureTypesPerTown;++i) {
            TCreatureType mon=gDwellingType[t][i];
            if (akCreatureTypeTraits[mon].townType!=t ||
                UpgradedCreatureType(mon)!=gDwellingType[t][i+kNumCreatureTypesPerTown])
                valid=false;
        }
    check(valid && memcmp(original,gDwellingType,sizeof(original))!=0,"Every shuffled dwelling retains a valid upgrade");
    TCreatureType shuffled[kNumTownTypes][TOWN_DWELLING_SLOTS];
    memcpy(shuffled,gDwellingType,sizeof(shuffled));
    Era::endFestival();
    check(Era::mixFestival(-832) && Era::spellDiscount(2)==2 &&
          memcmp(shuffled,gDwellingType,sizeof(shuffled))==0,
          "An expired festival keeps the saved lineup and ends combat jokes");
    Era::endFestival();
    check(!memcmp(original,gDwellingType,sizeof(original)) &&
          elf==akCreatureTypeTraits[eCreatureGrandElf].attributes &&
          dragon==akCreatureTypeTraits[eCreatureRedDragon].attributes &&
          speed==akCreatureTypeTraits[eCreatureSkeleton].speed,
          "The next scenario gets its own town and creature tables");
}

static void checkRepairs()
{
    int player=giCurPlayer;
    giCurPlayer=0;
    playerData& p=gpGame->player[0];
    bool human=p.isHuman;
    bool local=p.isLocal;
    p.isHuman=p.isLocal=true;
    hero* h=gpGame->GetHero(eHeroGem);
    hero saved=*h;
    h->initialize(eHeroGem);
    h->playerOwner=0;
    check(Era::expandedEquipment() && Era::longDescription() && Era::combatPrice(eCreatureBallista)==1 &&
          Era::combatClamp(-1)==INT_MAX && Era::combatClamp(80)==80,"GEM combat and inventory options");
    std::string info=Era::artifactDetails(eArtifactRingOfLife,"Ring");
    check(info.find(akArtifactTraits[eArtifactElixirOfLife].m_name)!=std::string::npos &&
          info.find(akArtifactTraits[eArtifactVialOfLifeblood].m_name)!=std::string::npos,
          "Artifact details list the target and components of a recipe");
    Era::store(Era::EnhancementOptions,0,1);
    check(Era::artifactDetails(eArtifactRingOfLife,"Ring")=="Ring",
          "Disabling combination hints respects the in-game setting");
    Era::store(Era::EnhancementOptions,0,0);
    generator gen;
    gen.genClass=CREATURE_GENERATOR_1;
    gen.genType=25;
    Era::classicRules(false,"Good1.h3c",3);
    bool personal=false;
    check(Era::limitGenerators(gen,personal) && personal,"Griffin Cliff checks player-owned Griffin Towers");
    gen.genType=24;
    check(!Era::limitGenerators(gen,personal),"Unrelated dwellings do not block Griffin Cliff");
    Era::classicRules(false,"Good1.h3c",2);
    check(Era::limitGenerators(gen,personal) && !personal,"Other scenarios retain team victory requirements");
    if (modFile("WoG","hmm35wog.pac")) {
        armyGroup party,opponents;
        party.Initialize();
        opponents.Initialize();
        party.Add(eCreatureGhostBehemoth,1,0);
        party.Add(eCreatureSupremeArchangel,1,1);
        opponents.Add(eCreatureBloodDragon,1,0);
        opponents.Add(eCreatureBoneDragon,1,1);
        opponents.Add(eCreatureDevil,1,2);
        opponents.Add(eCreatureHellBaron,1,3);
        check(party.GetLuck(NULL,NULL,NULL,NULL,false,false)==2 &&
              party.GetLuck(NULL,NULL,NULL,&opponents,false,false)==0,
              "Hell Barons supersede the Devil penalty and offset Ghost Behemoth luck");
        int base=party.GetMorale(NULL,NULL,NULL,NULL,false,false,false);
        check(party.GetMorale(NULL,NULL,NULL,&opponents,false,false,false)==base-2,
              "Blood Dragon and Bone Dragon morale penalties do not stack");
    }
    {
        TestBattle test;
        army& a=test.battle->Armies[0][0];
        a.Init(eCreaturePikeman,3,NULL,COMBAT_ATTACKER,0,87,1);
        a.sMonInfo.defenseSkill=10;
        a.DefendBonus=3;
        a.sMonInfo.attributes|=creatureDefending;
        Era::regainTurn(a);
        Era::regainTurn(a);
        check(a.sMonInfo.defenseSkill==7 && !a.Is(creatureDefending),
              "A revived stack can defend again and loses the old defense only once");
    }
    int level=gpGame->sMapHeader.m_maxHeroLevel;
    gpGame->sMapHeader.m_maxHeroLevel=8;
    h->experience=hero::GetExperience(7);
    h->GiveExperience(INT_MAX,0,false);
    check(h->experience==hero::GetExperience(8) && Era::levelNotice(h->id) && !Era::levelNotice(h->id),
          "Cap an overflowing experience award with one notice per hero");
    gpGame->sMapHeader.m_maxHeroLevel=level;
    check(h->equip_artifact(eArtifactRingOfLife,eArtifactSlotRightRing) &&
          h->add_to_backpack(eArtifactVialOfLifeblood,-1) &&
          h->add_to_backpack(eArtifactRingOfVitality,-1),"Prepare mixed Elixir components");
    check(Era::workArtifact(*h,0,true,false) && h->get_number_in_backpack(true)==1 &&
          h->get_backpack(0).type==eArtifactElixirOfLife &&
          h->get_artifact(eArtifactSlotRightRing).type==eArtifactNone,
          "The clicked component puts the whole Elixir into the backpack");
    check(Era::workArtifact(*h,0,true,false) && h->get_number_in_backpack(true)==3 &&
          h->HasArtifact(eArtifactRingOfVitality) && h->HasArtifact(eArtifactRingOfLife) &&
          h->HasArtifact(eArtifactVialOfLifeblood),"Split the packed Elixir into three packed parts");
    check(Era::workArtifact(*h,1,true,false),"Assemble from a nonzero backpack slot");
    h->equip_artifact(eArtifactRingOfVitality,eArtifactSlotRightRing);
    h->equip_artifact(eArtifactRingOfVitality,eArtifactSlotLeftRing);
    for (int i=1;i<HERO_BACKPACK_CAPACITY;++i)
        h->add_to_backpack(eArtifactRingOfLife,-1);
    check(!Era::workArtifact(*h,0,true,false) && h->get_number_in_backpack(true)==HERO_BACKPACK_CAPACITY &&
          h->get_backpack(0).type==eArtifactElixirOfLife && !h->HasArtifact(eArtifactVialOfLifeblood),
          "A full backpack and blocked ring slots leave the combination intact");
    *h=saved;
    p.isHuman=human;
    p.isLocal=local;
    giCurPlayer=player;
}

class TestTownBudget : public type_AI_player {
public:
    long demand(int resource) const { return resource_demand[resource]; }
};

static void checkDragonBudget()
{
    playerData& p = gpGame->player[5];
    int count = p.numTowns, first = p.towns[0], day = gpGame->day;
    double values[NUM_RESOURCES];
    memcpy(values, p.ai.resource_value, sizeof(values));
    int average = p.ai.average_resource_value;
    p.towns[0] = 0;
    p.numTowns = 1;
    gpGame->day = 1;
    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    city.id = 0;
    city.townType = eTownRampart;
    city.playerOwner = 5;
    city.set_legal_buildings(~__int64(0));
    city.set_mask(bitNumber[HALL_VILLAGE_ID] | bitNumber[DWELLING_6_ID] | bitNumber[DWELLING_6_UPG_ID]);
    memset(city.population, 0, sizeof(city.population));
    city.population[6] = 2;
    city.population[13] = 3;
    TestTownBudget budget;
    budget.init(5);
    budget.calculate_demand();
    const TCreatureTypeTraits& faerie = akCreatureTypeTraits[eCreatureFaerieDragon];
    const TCreatureTypeTraits& diamond = akCreatureTypeTraits[eCreatureDiamondDragon];
    check(budget.demand(GOLD) == 2 * faerie.cost[GOLD] + 3 * diamond.cost[GOLD] &&
          budget.demand(CRYSTAL) == 2 * faerie.cost[CRYSTAL] + 3 * diamond.cost[CRYSTAL] &&
          !budget.demand(GEMS), "AI budgets for both ordinary and expansion dwelling populations");
    gpGame->townPool.clear();
    p.numTowns = count;
    p.towns[0] = first;
    memcpy(p.ai.resource_value, values, sizeof(values));
    p.ai.average_resource_value = average;
    gpGame->day = day;
}

static void checkDragonCliff(bool enhanced)
{
    if (!Era::unitAvailable(eCreatureDiamondDragon))
        return;
    const TCreatureTypeTraits& faerie = akCreatureTypeTraits[eCreatureFaerieDragon];
    const TCreatureTypeTraits& diamond = akCreatureTypeTraits[eCreatureDiamondDragon];
    check(faerie.cost[GOLD] == 12000 && faerie.cost[CRYSTAL] == (enhanced ? 8 : 5) &&
          faerie.cost[GEMS] == 0 && diamond.cost[GOLD] == (enhanced ? 16000 : 12000) &&
          diamond.cost[CRYSTAL] == (enhanced ? 15 : 5), "Rampart dragon prices");
    check(Era::hillFort(eCreatureGreenDragon) == eCreatureGoldDragon,
          "original Green Dragon upgrade at Hill Fort");
    int exchange = enhanced ? eCreatureNone : eCreatureFaerieDragon;
    check(Era::hillFort(eCreatureDiamondDragon) == exchange, "Hill Fort Diamond Dragon exchange");
    static town city;
    city.townType = eTownRampart;
    city.garrisonHero = city.occupyingHero = eHeroNone;
    city.set_mask(bitNumber[HALL_CITY_ID] | bitNumber[DWELLING_6_ID]);
    check(Era::upgradeTarget(&city, NULL, eCreatureDiamondDragon) == eCreatureNone,
          "no exchange before upgrading Dragon Cliffs");
    city.set_mask(bitNumber[HALL_CITY_ID] | bitNumber[DWELLING_6_ID] | bitNumber[DWELLING_6_UPG_ID]);
    check(Era::upgradeTarget(&city, NULL, eCreatureFaerieDragon) == eCreatureDiamondDragon,
          "Faerie Dragon to Diamond Dragon at upgraded Dragon Cliffs");
    check(Era::upgradeTarget(&city, NULL, eCreatureDiamondDragon) == exchange,
          "reverse exchange follows Enhanced Monsters option");
    checkDragonBudget();
}

static void checkOrdinaryCliff() { checkDragonCliff(false); }
static void checkEnhancedCliff() { checkDragonCliff(true); }

#include "wog.h"
#include "profiles.h"

int __cdecl main(int argc, char** argv)
{
    setbuf(stdout, NULL);
    if (argc > 1) {
        bool media = argc == 3 && !strcmp(argv[2], "--check-media");
        if (!strcmp(argv[1], "--check-profile") && (argc == 2 || media))
            return inspectProfile(media);
        if (argc == 3 && !strcmp(argv[1], "--check-save") && argv[2][0]
            && !strpbrk(argv[2], "\\/:") && strcmp(argv[2], ".") && strcmp(argv[2], ".."))
            return inspectProfile(true, argv[2]);
        fprintf(stderr, "Usage: EraIntegration.exe [--check-profile [--check-media] | --check-save SLOT]\n");
        return 2;
    }
    // playerData::Init reads the localized default player name.
    std::string rows;
    for (int line = 0; line <= GENERAL_TEXT_DEFAULT_PLAYER_NAME; ++line)
        rows += "Player\r\n";
    TTextResource text("GENRLTXT.TXT", rows.size(), rows.c_str());
    GameText = &text;
    gpGame = new game;
    static TSpellTraits originals[kNumSpellsAndCreatureEffects];
    bool data = GetFileAttributesA("Tables\\crtraits.txt") != (DWORD)-1;
    if (data) {
        ResourceManager::SetPath(".\\Tables\\");
        check(Era::setupProfile(), "resource directory fits the game file readers");
        Era::prepareResources();
        check(InitializeCreatureTypeTraitsTable(), "creatures");
        check(InitializeCreatureAnimationTraitsTable(), "animations");
        check(InitializeArtifactTraitsTable(), "artifacts");
        check(InitializeSSkillTraitsTable(), "skills");
        check(InitializeSpellTraitsTable(), "spells");
        bool validSpells=true;
        for (int spell=0; spell<kNumSpellsAndCreatureEffects; ++spell) {
            const TSpellTraits& info=akSpellTraits[spell];
            if (info.m_level<0 || info.m_level>5) {
                printf("spell %d level %d\n",spell,info.m_level);
                validSpells=false;
            }
            for (int town=0; town<kNumTownTypes; ++town)
                if (unsigned(info.m_townGetsItChance[town])>100) {
                    printf("spell %d town %d chance %d\n",spell,town,info.m_townGetsItChance[town]);
                    validSpells=false;
                }
        }
        check(validSpells,"spell data fits the script interface");
        memcpy(originals,akSpellTraits,sizeof(originals));
        check(initialize_ballistics_table(), "movement table");
        check(InitializeHeroClassTraitsTable(), "class traits");
        check(InitializeHeroTraitsTable(), "hero traits");
        check(InitializeHeroSpecificAbilitiesTable(), "specialties");
        initialize_game_data();
        // Map loading would populate these restrictions before the first turn.
        memset(gpGame->m_spellDisabledInfo,false,sizeof(gpGame->m_spellDisabledInfo));
    }
    startingPlayers();
    Era::beginScenario(false);
    if (data && modFile("WoG","hmm35wog.pac")) {
        check(rosterSheets(true), "WoG portraits and both map attack facings cover the full roster");
        check(expansionAnimations(), "WoG creature movement, attacks, damage and death animations");
        const TCreatureTypeTraits& dracolich = akCreatureTypeTraits[eCreatureDracolich];
        check(dracolich.numShots == 5 && (dracolich.attributes & creatureFlyingArmy)
              && (dracolich.attributes & creatureFireballAttack) && Era::deathCloud(eCreatureDracolich)
              && !Era::deathCloud(eCreatureBloodDragon), "Dracoliches fly and shoot death clouds");
        check((akCreatureTypeTraits[eCreatureWarZealot].attributes & creatureTwoAttacks)
              && Era::sharpshooter(eCreatureArcticSharpshooter)
              && Era::sharpshooter(eCreatureLavaSharpshooter)
              && !Era::sharpshooter(eCreatureWarZealot), "WoG double shots and range exemptions");
        check((akCreatureTypeTraits[eCreatureGorynych].attributes & creatureFlyingArmy)
              && (akCreatureTypeTraits[eCreatureGorynych].attributes & creatureFreeAttack)
              && (akCreatureTypeTraits[eCreatureNightmare].attributes & creatureHasExtendedAttack)
              && (akCreatureTypeTraits[eCreatureNightmare].attributes & creatureImmuneToMindSpells)
              && (akCreatureTypeTraits[eCreatureHellSteed].attributes & creatureHasExtendedAttack)
              && (akCreatureTypeTraits[eCreatureHellSteed].attributes & creatureImmuneToFireSpells),
              "WoG melee movement, breath attacks and immunities");
        check(Era::unitAvailable(eCreatureDracolich) &&
              akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue == 12000,
              "extended WoG data columns");
        check(gMonFrameInfo[eCreatureSupremeArchangel].iWalkCycleTime == 410 &&
              akCreatureTypeTraits[eCreatureSupremeArchangel].townType == eTownCastle,
              "extended creature timing and alignment");
        check(Era::hillFort(eCreatureEliteCentaur) == eCreatureSylvanCentaur &&
              Era::hillFort(eCreatureBloodDragon) == eCreatureDracolich,
              "extended creature upgrades");
        check(UpgradedCreatureType(eCreatureSupremeArchangel) == eCreatureNone, "level eight is an external unit");
    } else {
        check(!Era::unitAvailable(eCreatureDracolich) &&
              Era::hillFort(eCreatureEliteCentaur) == eCreatureNone, "no uninstalled upgrades");
    }
    check(Era::maxHeroes() == 5 && Era::maxSkills() == 12, "configured limits");
    check(Era::allowTownless(), "townless rule");
    check(Era::learningStone(7) == 1600, "stone scaling");

    gpGame->player[5].resources[GOLD] = LONG_MAX;
    Era::newGame();
    check(gpGame->player[0].resources[GOLD] == 50 &&
          gpGame->player[5].resources[WOOD] == 50, "overflow cancels the entire award");
    gpGame->player[5].resources[GOLD] = 50;
    Era::newGame();
    checkStartingResources();
    check(gpGame->player[0].resources[GOLD] == 12050 &&
          gpGame->player[0].resources[GEMS] == 60, "human starting grant");
    check(gpGame->player[5].resources[ORE] == 70 &&
          gpGame->player[5].resources[GOLD] == 12050, "AI starting grant");
    check(gpGame->player[2].resources[WOOD] == 50, "empty seat");

    if (data)
        checkTraits();
    if (data) checkEconomy();
    if (data) checkSites();
    if (data) checkSummons();
    if (data) checkMithril();
    if (data) checkActions();
    if (data) checkWeeklyGear();
    if (data) checkParty();
    if (data) checkCalendar();
    if (data) checkAdventureMagic();
    if (data) checkLandmarks();
    if (data) checkCreatureBanks();
    if (data) checkInput();
    if (data) checkReMagic();
    if (data) checkRanks();
    if (data) checkPromotion();
    if (data) checkFactions();
    if (data) checkDragonTowns();
    if (data) checkBank();
    if (data) checkMonsters();
    if (data) checkEquipment();
    if (data) checkMovement();
    if (data) checkTraining();
    if (data) checkMagic();
    if (data) checkWarfare();
    checkBattleRules(data);
    if (data) checkSpecialActions();
    checkInteractions(data);
    checkMapRules(data);
    if (data) checkRandomRules();
    if (data) checkAchievements();
    if (data) checkNight();
    if (data) checkMortality();
    if (data) checkBounties();
    {
        TGzFile save("player-test.gz", "wb6");
        check(gpGame->player[0].save(&save) == 0, "save player");
    }
    Era::endScenario();
    if (data)
        check(memcmp(originals,akSpellTraits,sizeof(originals))==0,"restore the complete spell table after a scenario");
    if (data)
        check(akCreatureTypeTraits[eCreaturePixie].growthRate == 20 &&
              akCreatureTypeTraits[eCreatureSharpshooter].townType == eTownNeutral, "restore creature traits");
    check(Era::terrainCost(0, 0, 100) == 100 &&
          akHeroSpecificAbilities[eHeroCuthbert].m_skill == eSecSkillNavigation,
          "restore movement and specialties");
    check(Era::maxHeroes() == 8 && Era::maxSkills() == 8 && !Era::allowTownless(),
          "restore defaults");
    startingPlayers();
    Era::beginScenario(true);
    {
        TGzFile save("player-test.gz", "rb");
        check(gpGame->player[0].load(&save, 37) == 0, "load player");
    }
    check(gpGame->player[0].resources[GOLD] == 12050 &&
          gpGame->player[5].resources[GOLD] == 50, "load keeps awards and skips new game");

    hero* h = gpGame->GetHero(eHeroGier);
    h->numSSs = 0;
    memset(h->SSOrder, 0, sizeof(h->SSOrder));
    memset(h->SSLevel, 0, sizeof(h->SSLevel));
    for (int i = 0; i < kNumSecSkills; ++i)
        h->GiveSS(i, 1);
    check(h->numSSs == 12 && h->GetNthSS(11) == 11 && h->GetNthSS(12) == -1,
          "actual secondary skill acquisition limit");

    int page[8], pages;
    check(Era::heroSkills(h, -1, page, pages) == 1 && pages == 2 &&
          page[0] == 8 && page[3] == 11 && page[4] == -1, "scroll to last skill page");
    check(Era::heroSkills(h, 2, page, pages) == 0 && page[0] == 0 && page[7] == 7 &&
          h->numSSs == 12 && h->GetNthSS(11) == 11, "wrap without changing learned skills");
    check(Era::artifactInfo() && Era::singleSlot() && Era::tavernPreview(), "interface flags");

    if (data && modFile("WoG","hmm35wog.pac"))
        testProfile("wogify 100\nwog_world 127\n",checkExpansionCombat);
    if (data) testProfile("wog_neutral_town\n",checkNeutralTown);
    if (data) testProfile("wog_rebalanced_factions\n",checkBalance);
    if (data) testProfile("wog_enhanced_monsters\nes_battle_experience\n",checkEnhancedMonsters);
    if (data) testProfile("wog_specialization\n",checkSpecialists);
    if (data) testProfile("wog_war_machines_1\n",checkUpgrades);
    if (data) testProfile("wog_war_machines_2\n",checkFieldEngines);
    if (data) testProfile("wog_war_machines_3\n",checkBulkEngines);
    if (data) testProfile("wog_garrisons 3\n",checkGarrisons);
    if (data) testProfile("wog_castle_upgrading\n",checkInvestment);
    if (data) testProfile("wog_espionage\n",checkSpies);
    if (data) testProfile("wog_sorcery\n",checkSorcery);
    if (data) testProfile("wog_sorcery\nwog_mysticism_ii\n",checkReferenceRules);
    if (data) testProfile("advanced_classes\n",checkReferenceArtillery);
    if (data) testProfile("wog_eagle_eye_i\nwog_scouting_i\nwog_learning_i\nwog_resistance_i\nwog_tactics\nwog_estates_i\nwog_learning_ii\nwog_scholar\n",checkSkillMorning);
    if (data) testProfile("wog_armorer\nwog_sorcery_ii\nwog_resistance_ii\nwog_pathfinding\nwog_navigation\nwog_luck\nwog_mysticism_ii\nwog_eagle_eye_ii\nwog_artillery\nwog_first_aid\nwog_scouting_ii\n",checkFieldSkills);
    if (data) testProfile("wog_skill_text 1\nwog_eagle_eye_ii\nwog_estates_ii 75\nwog_artifact_boost\n",checkTooltips);
    if (data) testProfile("wog_map_rules 425335\n",checkCharter);
    if (data) testProfile("wog_spell_bans 63489\nwog_artifact_bans 33554433\nwog_extended_upgrades\nwog_neutral_towns 1\nwog_build_twice\nwog_buy_all\nwog_hero_bars\nwog_message_settings 2\nwog_hidden_skills\nwog_signs\nwog_quick_combat\n",checkOptions);
    if (data) testProfile("wog_neutral_units\n",checkNeutralGrowth);
    if (data) testProfile("wog_world 127\nwog_ai_experience 2\nes_battle_experience\n",checkConversions);
    if (data) testProfile("wog_cheat_menu\nes_battle_experience\n",checkEditor);
    if (data) testProfile("trainer\ntrainer_tile_hint 0\ntrainer_battlefield\nwog_commanders\nwog_henchmen\n",checkTrainer);
    if (data) testProfile("mixed_neutrals\nmix_view 2\n",checkMixed);
    if (data) testProfile("human_ai 0\nai_hiring\nai_handicaps\nai_troops 4\nai_behavior\nai_artifacts\n",checkHumanAI);
    if (data) testProfile("ac_switching_actions\nac_santa_guards\nac_ballista_blind\nac_necromancy_limit\n",checkStackModes);
    if (data) testProfile("es_remagic\nadvanced_classes 4\nwog_warfare\nac_switching_actions\nwog_commanders\nes_battle_experience\n",checkCareer);
    if (data) testProfile("advanced_classes 9\n",checkGrimoire);
    if (data) testProfile("difficulty_ai 4218\ndifficulty_guards 31465472\ndifficulty_neutrals 2\nes_battle_experience\n",checkRivals);
    if (data) testProfile("gem_settings\ngem_orders\ngem_darkness\ngem_monoliths\ngem_hota\ngem_hints\n",checkEnhancements);
    if (data) testProfile("gem_spell_research\ngem_settings\n",checkResearch);
    if (data) testProfile("gem_town\ngem_scripts\ngem_settings\n",checkTownCommands);
    if (data) testProfile("gem_scripts\n",checkFestival);
    if (data) testProfile("gem_fixes\ngem_hints\ngem_settings\n",checkRepairs);
    if (data) testProfile("wog_rampart_dragons\n",checkOrdinaryCliff);
    if (data) testProfile("wog_enhanced_monsters\nwog_rampart_dragons\n",checkEnhancedCliff);
    if (data) testProfile("es_unarmed\n", checkUnarmedCombat);
    if (data) testProfile(wogPreset, checkWoG);
    checkProfiles(data);
    iMPNetProtocol = MP_HOTSEAT;
    Era::beginScenario(false);
    Era::newGame();
    check(!Era::allowTownless() && Era::maxSkills() == 8 &&
          gpGame->player[0].resources[GOLD] == 12050, "disabled for multiplayer");
    Era::endScenario();
    delete gpGame;
    gpGame = NULL;
    GameText = NULL;
    // The test VM can supply arbitrary legal values. Also check what
    // the actual VC6 game can produce before dispatch to a script.
    int bands = 0;
    for (int draw = 0; draw < 1024; ++draw)
        bands |= 1 << (Era::roll16() >> 12);
    check(bands == 0xffff, "native script rolls reach every sixteenth of the 16-bit range");
    printf("%d/%d game checks passed\n", checks - failures, checks);
    return failures ? 1 : 0;
}
