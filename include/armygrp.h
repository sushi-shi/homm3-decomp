#ifndef HOMM3_ARMYGRP_H
#define HOMM3_ARMYGRP_H

#include "va.h"

#include "abstractfile.h"
#include "artifact_type.h"
#include "creature_flags.h"
#include "spellschool.h"
#include "spelleffect_type.h"
#include "struct.h"
#include "terrain_type.h"

// The seven primary resources (wood .. gold), the width of every cost
// row; town.h's EGameResource names the columns. Dreamcast's complete
// EGameResource carries no count, so this enum stands beside it.
enum EGameResourceCount {
    NUM_RESOURCES = 7
};

namespace std {
template<class T> class allocator;
template<class E> struct char_traits;
template<class E, class Tr, class A> class basic_string;
}

// Creature IDs shared by the game and the editor's serialized stacks.
// Dreamcast CodeView types armies[] and IsMember's parameter as
// TCreatureType; retail compares empty slots against -1.
// Spelling, all in Dreamcast's eCreature* style:
// - Dreamcast CodeView's own enumerator where it names the same creature
//   at the same value: eCreatureNone and the town creatures 0..117.
// - NH3API's creature name otherwise, with Complete's identity deciding:
//   Complete's ids from 118 (Dreamcast numbers its war machines from 118:
//   its eCreatureCatapult is 118, Complete's 145), the walking dead pair
//   (Complete 58 eCreatureWalkingDead, 59 eCreatureZombie, where
//   Dreamcast has eCreatureZombie 58, eCreatureZombieLord 59), and the
//   ids Dreamcast spells with beta names. Those beta spellings, for
//   reference: 2 eCreatureLightCrossbowman, 3 eCreatureHeavyCrossbowman,
//   15 eCreatureEliteCentaur, 22 eCreatureTreefolk, 23
//   eCreatureBriarTreefolk, 28 eCreatureApprenticeGremlin, 37
//   eCreatureCaliph, 39 eCreatureNagaGuardian, 40 eCreatureLesserTitan,
//   41 eCreatureGreaterTitan, 48 eCreatureSingleHornedDemon, 49
//   eCreatureDualHornedDemon, 51 eCreaturePitFoe, 52 eCreatureEfreet, 63
//   eCreatureNosferatu, 67 eCreatureBlackLord, 86 eCreatureGoblinWolfRider,
//   87 eCreatureHobgoblinWolfRider, 95 eCreatureCyclopsLord, 96
//   eCreatureYoungBehemoth, 100 eCreaturePrimitiveLizardman, 101
//   eCreatureAdvancedLizardman, 102 eCreatureCopperGorgon, 103
//   eCreatureBronzeGorgon.
// The notes below that say "NH3API spellings" predate the respelling;
// they now mean NH3API's creature names.
enum TCreatureType {
    eCreatureNone = -1,
    // Complete's editor table at 0x58b100 stores these fourteen choices
    // as -2..-15. Its crgenerc.txt rows are base/upgraded pairs for levels
    // 1..7, also consumed by TIndeterminateGeneratorTraits. These names
    // are inferred; the older DC enum 0x1bac has only -1 below zero.
    randomBaseCreatureLevel1 = -2,
    randomUpgradedCreatureLevel1 = -3,
    randomBaseCreatureLevel2 = -4,
    randomUpgradedCreatureLevel2 = -5,
    randomBaseCreatureLevel3 = -6,
    randomUpgradedCreatureLevel3 = -7,
    randomBaseCreatureLevel4 = -8,
    randomUpgradedCreatureLevel4 = -9,
    randomBaseCreatureLevel5 = -10,
    randomUpgradedCreatureLevel5 = -11,
    randomBaseCreatureLevel6 = -12,
    randomUpgradedCreatureLevel6 = -13,
    randomBaseCreatureLevel7 = -14,
    randomUpgradedCreatureLevel7 = -15,
    // Original TCreatureType::Pikeman, ordinal zero; Dreamcast GetBaseCreature
    // returns this value on its out-of-range dwelling arm.
    eCreaturePikeman = 0,
    // The two griffins, byte-proven by ai_tactical's
    // get_counterstroke_value (0x439e80): it doubles the counterstrike
    // multiplier for 4 and refuses the spell outright for 5, which is
    // exactly the retaliation ladder (the Griffin retaliates twice, the
    // Royal Griffin already retaliates without limit, so buying it more
    // retaliations is worth nothing).
    eCreatureGriffin = 0x4,
    eCreatureRoyalGriffin = 0x5,
    // The four base elementals (NH3API enum spellings; IDs proven by
    // GetAlignments' compare chain at 0x44ac08).
    eCreatureAirElemental = 0x70,
    eCreatureEarthElemental = 0x71,
    eCreatureFireElemental = 0x72,
    eCreatureWaterElemental = 0x73,
    // Proven by GetArmyLuck's min-luck clamp at 0x44b415 (NH3API
    // spelling; the +1-luck special).
    eCreatureHalfling = 0x8a,
    // Proven by GetArmyMorale's min-morale clamp at 0x44b221 (the
    // always-positive-morale pair).
    eCreatureMinotaur = 0x4e,
    eCreatureMinotaurKing = 0x4f,
    // Proven by GetLuck's enemy-group scans at 0x44b32b (the -1
    // enemy-luck special).
    eCreatureDevil = 0x36,
    eCreatureArchDevil = 0x37,
    // Complete CastSpell's post-cast mana-channel walk compares every
    // opposing stack against 0x2b before returning one fifth of the mana
    // cost to the opposing hero. Dreamcast spells.cpp:1764 independently
    // names the same source comparison as Familiar.
    eCreatureFamiliar = 0x2b,
    // Proven by GetMorale's two inlined IsMember scans: 0xc/0xd in the
    // OWN group add +1 morale (0x44af9c) and 0x44/0x45 in the ENEMY
    // group subtract 1 (0x44afd1) - exactly the Angel/Archangel and
    // Bone/Ghost Dragon morale rules, at the Complete ids those rules
    // belong to (NH3API spellings).
    // The two JOUSTERS, byte-proven by ai_tactical's
    // check_adjacent_hexes (0x436300): when the attacker's creatureType
    // is 10 or 11 AND the side is being played by the AI, a tie between
    // two candidate hexes is broken toward the one that costs MORE to
    // reach, and toward the cheaper one for every other creature. That
    // is the Champion's per-hex charge bonus and nothing else's - the
    // same joustBonus army.h already carries at +0x490 - and 10/11 is
    // where the Castle dwelling order puts the pair, immediately below
    // the Angel/Archangel 0xc/0xd this enum already proves.
    eCreatureCavalier = 0xa,
    eCreatureChampion = 0xb,
    eCreatureAngel = 0xc,
    eCreatureArchangel = 0xd,
    eCreatureBoneDragon = 0x44,
    eCreatureGhostDragon = 0x45,
    // Proven by modify_spell_damage's dispatch table at 0x44b58c:
    // the golem spell-damage ladder (1/2, 1/4, 15/100, 1/20) and the
    // upgraded elementals pairing with their base forms' counter-
    // spell lists.
    eCreatureStoneGolem = 0x20,
    eCreatureIronGolem = 0x21,
    eCreatureGoldGolem = 0x74,
    eCreatureDiamondGolem = 0x75,
    eCreatureIceElemental = 0x7b,
    eCreatureMagmaElemental = 0x7d,
    eCreatureStormElemental = 0x7f,
    eCreatureEnergyElemental = 0x81,
    // NH3API-lineage names for the Complete-numbering ids the AI and
    // spell-work code compare (the DC enum carries the older AB
    // numbering - Catapult=118 there vs 145 here).
    eCreatureStoneGargoyle = 0x1e,
    eCreatureObsidianGargoyle = 0x1f,
    eCreatureTroglodyte = 0x46,
    eCreatureInfernalTroglodyte = 0x47,
    // The one creature with an innate Fire Shield: army::
    // get_fire_shield_strength (0x443130) and combatManager::
    // compute_fire_shield_damage (0x422440) both accept it in place of
    // a live fireShieldRounds counter. NH3API spelling, Complete
    // numbering (0x34 is the plain Efreeti).
    eCreatureEfreetSultan = 0x35,
    // The two remaining creature CASTERS, byte-proven by
    // army::cast_spell (0x448260): its creature switch routes 0x25 to
    // cast_caliph_spell - the Master Genie's random-beneficial roll -
    // and 0x5b to CastSpell(eSpellBloodLust, ...), the Ogre Mage's one
    // spell. NH3API spellings, Complete numbering (0x24 the plain
    // Genie, 0x5a the plain Ogre).
    eCreatureMasterGenie = 0x25,
    eCreatureOgreMage = 0x5b,
    // The on-attack debuff roster, byte-proven in one function:
    // army::check_special_attack (0x440500) switches over the
    // ATTACKER's creatureType and applies BIND for the dendroids,
    // BLIND for the unicorns, DISEASE for the zombie, CURSE for the
    // two knights and the mummy, AGE for the ghost dragon, STONE for
    // the medusas and basilisks, PARALYZE for the scorpicore, POISON
    // for the wyvern monarch and the SoD acid effect (spell id 80) for
    // the rust dragon. Every id lands where the Complete dwelling runs
    // this enum already anchors put it (POWER_LICH 65 and
    // BONE/GHOST_DRAGON 0x44/0x45 pin the Necropolis run, the
    // TROGLODYTE/MINOTAUR pairs pin Dungeon, HALFLING/ROGUE pin the
    // neutrals). NH3API spellings.
    // Three more of do_attack's own witnesses (0x441610): 0x2f takes
    // the Cerberus arm - the three-headed cleave that widens the
    // attack mask by the two ring neighbours - and 0x6e/0x6f are the
    // two ids its attack-frame chooser pins to cs_attack_r, the
    // hydras, at the Fortress top exactly where the Complete run ends.
    // NH3API spellings.
    eCreatureCerberus = 0x2f,
    eCreatureHydra = 0x6e,
    eCreatureChaosHydra = 0x6f,
    eCreatureDendroidGuard = 0x16,
    eCreatureDendroidSoldier = 0x17,
    eCreatureZombie = 0x3b,
    eCreatureBlackKnight = 0x42,
    eCreatureDreadKnight = 0x43,
    eCreatureMedusa = 0x4c,
    eCreatureMedusaQueen = 0x4d,
    eCreatureScorpicore = 0x51,
    eCreatureBasilisk = 0x6a,
    eCreatureGreaterBasilisk = 0x6b,
    eCreatureWyvernMonarch = 0x6d,
    // Creature-bank table owners (DC guard_types/reward_types, 0x5601/0x5602).
    // Complete's 0x6702a0/0x67037c tables corroborate these stored values.
    eCreatureCyclops = 94,
    eCreatureImp = 42,
    eCreatureNagaSentinel = 38,
    eCreatureDragonFly = 105,
    eCreatureVampire = 62,
    eCreatureWyvern = 108,
    eCreatureMummy = 0x8d,
    // Retail army::get_mirror_effect floors this creature's backlash chance
    // at Magic Mirror's base value. NH3API supplies the Complete-era spelling.
    eCreatureFaerieDragon = 0x86,
    // The other two war machines, used by recruit.obj's
    // siege_artifact_to_creature (0x550360), whose jump table returns
    // 0x91..0x94 for the four siege artifacts in order. The numbering
    // is corroborated by its own neighbours - 0x93/0x94 below were
    // already byte-proven - and by the creature->artifact switch
    // inlined into recruitUnit::Update, which maps 0x91->3 and
    // 0x92->4. NH3API spellings, Complete numbering.
    // 0x8f, used by hero.obj's hero::getIdentifyLevel (0x4e5de0) and the same
    // block inlined into hero::IsInIdentifyRange
    // (0x4e5e10): both `push 0x8f` into armyGroup::get_creature_total
    // and, when the count is nonzero, force a mastery field that is
    // otherwise below 3 up to 3. The id is INTERPOLATED between two ids
    // this enum already byte-proves, and the gap admits exactly one
    // ordering: Halfling 0x8a and Catapult 0x91 bracket six slots
    // (0x8b..0x90), which is exactly the six neutrals HoMM3 places
    // between them - Peasant, Boar, Mummy, Nomad, Rogue, Troll - so
    // Rogue lands on 0x8f. The role corroborates it from the other
    // side: Rogues are the army that reveals enemy hero detail, and the
    // only consumer of this compare is the identify-range gate. NH3API
    // spelling.
    eCreatureRogue = 0x8f,
    eCreatureCatapult = 0x91,
    // Dreamcast TCreatureType::kNumCreatureTypes (= eCreatureCatapult): the
    // creature types before the war machines, 145 in Complete. It sizes the
    // AI's creature value tables and the campaign crossover creature mask
    // (NH3API MAX_CREATURES).
    kNumCreatureTypes = eCreatureCatapult,
    eCreatureBallista = 0x92,
    eCreatureFirstAidTent = 0x93,
    eCreatureAmmoCart = 0x94,
    eCreatureArrowTower = 0x95,
    // The four shooters combatManager::ShotIsThroughWall lets past its
    // wall gate alongside the Arrow Tower: the compare chain at
    // 0x46753d tests 0x22, 0x23, 0x88, 0x89, 0x95 in that order and
    // answers "no wall between us" for each. That set is exactly
    // HoMM3's no-obstacle-penalty shooters - Mage/Arch Mage and
    // Enchanter/Sharpshooter - at Complete numbering, and the ids the
    // enum already byte-proves on both sides bracket them: the Tower
    // dwelling order puts the Mage pair straight after Stone/Iron
    // Golem (0x20/0x21 above), and the neutral block runs Azure
    // Dragon 0x84 / Crystal Dragon 0x85 ... Halfling 0x8a, leaving
    // 0x88/0x89 exactly where Enchanter/Sharpshooter sit in it.
    // NH3API spellings; values retail-proven.
    // Gelu's retail specialty upgrades Wood Elves (0x12) to Sharpshooters.
    eCreatureWoodElf = 0x12,
    eCreatureMage = 0x22,
    eCreatureArchMage = 0x23,
    eCreatureEnchanter = 0x88,
    eCreatureSharpshooter = 0x89,
    // The rest of the two blocks the note above already brackets, added
    // 2026-08-20 for game::GetRandomMonster (0x4c92c0). That body strikes
    // ids out of its roll domain with PUSHED IMMEDIATES, so every value
    // here is retail-proven at the byte, and the two sets it forms are
    // each semantically closed. 0x84..0x89 is the six Armageddon's Blade
    // neutral specials - the same block this header already runs "Azure
    // Dragon 0x84 / Crystal Dragon 0x85 ... Halfling 0x8a" through, with
    // Enchanter/Sharpshooter already pinned inside it. 0x76..0x83, with
    // 0x7a/0x7c/0x7e/0x80 skipped, is every Conflux-exclusive creature:
    // the upgrade half of each elemental pair plus the two Phoenix rungs.
    // The four BASE elementals are deliberately absent from that set -
    // they are generic neutrals and GetRandomMonster leaves them in the
    // domain, which is what makes the skipped ids evidence rather than a
    // gap. Existing neighbours 0x7b/0x7d/0x7f/0x81/0x86/0x88/0x89/0x8a
    // bracket the new values with no slack. NH3API Complete spellings.
    // MAGIC_ELEMENTAL 0x79, AZURE_DRAGON 0x84 and CRYSTAL_DRAGON 0x85 are
    // NOT repeated here - get_spell_work_chance's immunity switch already
    // carries all three below, at the same values this body proves.
    eCreaturePixie = 0x76,
    eCreatureSprite = 0x77,
    eCreaturePsychicElemental = 0x78,
    eCreatureFirebird = 0x82,
    eCreaturePhoenix = 0x83,
    eCreatureRustDragon = 0x87,
    // hero::GetManaCost (0x4e5240) crosses two pairs: 0x14/0x15 in the
    // ENEMY group add 2 to the cost, 0x22/0x23 in the caster's own
    // group take 2 off. The second pair is the Mage/Arch Mage above -
    // HoMM3's spell-cost reducers - so the first is the pair that
    // RAISES enemy spell cost, Pegasus/Silver Pegasus, and 0x14/0x15
    // is exactly where the Rampart dwelling order puts them (after
    // Wood Elf/Grand Elf 0x12/0x13, before Dendroid Guard 0x16).
    eCreaturePegasus = 0x14,
    eCreatureSilverPegasus = 0x15,
    // hero::GetNecromancyCreature (0x4e3c60) returns exactly these four
    // off the Necromancy mastery byte, in this order - HoMM3's
    // Necropolis undead ladder, and the Cloak of the Undead King's own
    // basic/advanced/expert upgrades. Dreamcast names 58 and 59
    // eCreatureZombie / eCreatureZombieLord; Complete's Walking Dead /
    // Zombie decide the names here (see the spelling note above).
    eCreatureSkeleton = 0x38,
    eCreatureWalkingDead = 0x3a,
    eCreatureWight = 0x3c,
    eCreatureLich = 0x40,
    // get_spell_work_chance's per-creature immunity switch (0x44a9xx):
    // the magic-resistant dwarves/Crystal Dragon, the level-gated
    // dragons, and the spell-immune Magic Elemental (NH3API spellings;
    // Complete numbering).
    eCreatureDwarf = 0x10,
    eCreatureBattleDwarf = 0x11,
    eCreatureGreenDragon = 0x1a,
    eCreatureGoldDragon = 0x1b,
    eCreatureRedDragon = 0x52,
    eCreatureBlackDragon = 0x53,
    eCreatureMagicElemental = 0x79,
    eCreatureAzureDragon = 0x84,
    eCreatureCrystalDragon = 0x85,
    // 0x8e, one slot below Rogue in the six-slot run the eCreatureRogue
    // note above reconstructs (Peasant, Boar, Mummy, NOMAD, Rogue,
    // Troll). Retail pins the ROLE independently: findpath's
    // GetTerrainCost (0x4b18c0) asks get_creature_total(0x8e) > 0 and
    // hands the answer to CalcTerrainCost as the flag whose only effect
    // is `terrain == 1 -> terrain = 0` - it erases terrain 1's movement
    // penalty, terrain 1 is Sand (terrain.h's ten-mask permutation),
    // and Nomads are the creature that cancels the sand penalty.
    eCreatureNomad = 0x8e,
    // The rest of the roster, which the editors' town generator tables and
    // the game's per-creature switches name. Dreamcast TCreatureType gives
    // every town creature 0..117 at these ids (eCreatureHalberdier ..
    // eCreatureBronzeGorgon), spelled as above; NH3API's Complete
    // numbering for the neutrals.
    eCreatureHalberdier = 1,
    eCreatureArcher = 2,
    eCreatureMarksman = 3,
    eCreatureSwordsman = 6,
    eCreatureCrusader = 7,
    eCreatureMonk = 8,
    eCreatureZealot = 9,
    eCreatureCentaur = 14,
    eCreatureCentaurCaptain = 15,
    eCreatureGrandElf = 19,
    eCreatureUnicorn = 24,
    eCreatureWarUnicorn = 25,
    eCreatureGremlin = 28,
    eCreatureMasterGremlin = 29,
    eCreatureGenie = 36,
    eCreatureNagaQueen = 39,
    eCreatureGiant = 40,
    eCreatureTitan = 41,
    eCreatureGog = 44,
    eCreatureMagog = 45,
    eCreatureHellHound = 46,
    eCreatureDemon = 48,
    eCreatureHornedDemon = 49,
    eCreaturePitFiend = 50,
    eCreaturePitLord = 51,
    eCreatureEfreeti = 52,
    eCreatureSkeletonWarrior = 57,
    eCreatureWraith = 61,
    eCreatureVampireLord = 63,
    eCreaturePowerLich = 65,
    eCreatureHarpy = 72,
    eCreatureHarpyHag = 73,
    eCreatureBeholder = 74,
    eCreatureEvilEye = 75,
    eCreatureManticore = 80,
    eCreatureGoblin = 84,
    eCreatureHobgoblin = 85,
    eCreatureWolfRider = 86,
    eCreatureWolfRaider = 87,
    eCreatureOrc = 88,
    eCreatureOrcChieftain = 89,
    eCreatureOgre = 90,
    eCreatureRoc = 92,
    eCreatureThunderbird = 93,
    eCreatureCyclopsKing = 95,
    eCreatureBehemoth = 96,
    eCreatureAncientBehemoth = 97,
    eCreatureGnoll = 98,
    eCreatureGnollMarauder = 99,
    eCreatureLizardman = 100,
    eCreatureLizardWarrior = 101,
    eCreatureGorgon = 102,
    eCreatureMightyGorgon = 103,
    eCreatureSerpentFly = 104,
    eCreaturePeasant = 139,
    eCreatureBoar = 140,
    eCreatureTroll = 144,
    // Dreamcast TCreatureType::kNumSiegeWeaponTypes and
    // kNumCreatureAndSiegeWeaponTypes: the war machines that follow
    // kNumCreatureTypes, and the creature ids through the Ammo Cart.
    kNumSiegeWeaponTypes = 4,
    kNumCreatureAndSiegeWeaponTypes = kNumCreatureTypes + kNumSiegeWeaponTypes,
    // The creature types Restoration of Erathia offers: the ids before the
    // Pixie, Armageddon's Blade's first. Dreamcast's own kNumCreatureTypes
    // (its eCreatureCatapult) is this count, 118.
    kNumRoECreatureTypes = eCreaturePixie
};

// The spell-id domain (the full roster gets its own header when spell
// work begins in earnest); DC CodeView types the parameters SpellID.
typedef int SpellID;

// Named spell ids as retail compares and case labels surface them,
// grown per consumer (armygrp's work-chance/damage switches,
// ai_combat's damage-spell dispatch). Dreamcast's CodeView enum SpellID
// (0x1b61) corroborates every value through 79. Members take its
// spellings where its name is Complete's spell; the rest take NH3API's
// names in the same eSpell style. Dreamcast's beta spellings of those:
// 1 eSpellSkuttleBoat, 2 eSpellIdentify, 6 eSpellFlight, 8
// eSpellDimensionWalk, 9 eSpellPortal, 12 eSpellStoneWall, 15
// eSpellMagicBolt, 16 eSpellIceRay, 18 eSpellDecay, 21
// eSpellSpontaneousCombustion, 22 eSpellFireblast, 25 eSpellSacredBreath,
// 26 eSpellFirestorm, 36 eSpellBacklash, 46 eSpellToughSkin, 47
// eSpellDisruptiveRay, 53 eSpellTailWind, 54 eSpellMuckAndMire, 57
// eSpellFear, 58 eSpellCounterstroke, 70 eSpellStoneGaze. Complete adds
// eSpellAcidBreathDefense at 80 (Dreamcast's kNumSpellsAndCreatureEffects).
// The type keeps the tree's name ESpellId: Dreamcast's type name SpellID
// is already the int typedef above, which most spell interfaces use.
enum ESpellId {
    // Original DC LF_ENUM SpellID 0x1b61 uses signed int (0x74) and
    // eSpellNone = -1. The default type_spell_choice constructor passes
    // this sentinel to type_enchant_data; retain the signed domain through
    // canonical enum spell interfaces as well as the Complete positive IDs.
    eSpellNone = -1,
    eSpellSummonBoat = 0x0,
    // advManager::SkuttleBoat (0x41cdf0) is the witness and it proves the
    // id twice in one body: it takes its traits row at `akSpellTraits +
    // 0x88` (one 136-byte record past SUMMON_BOAT's) for the per-mastery
    // success chance, and charges the cast with
    // `hero::GetManaCost(1, 0, get_special_terrain())`.
    eSpellScuttleBoat = 0x1,
    // IsInIdentifyRange indexes this row's mastery bonus and multiplies it by
    // spell power to derive the scouting radius; retail displacement 0x144
    // proves spell id 2 independently of the Dreamcast spelling.
    eSpellVisions = 0x2,
    // advManager::CastSpell (0x41c490) dispatches the ten adventure spells
    // through one ascending jump table, which fixes every id in the run: its
    // arms 3 and 5 both play "view.wav" and hand their OWN case value to
    // advManager::ViewWorld, and arm 4 writes hero::disguiseLevel. Each arm
    // then charges `GetManaCost(<that id>, ...)`, so the traits row and the
    // id agree twice over.
    eSpellViewEarth = 0x3,
    eSpellDisguise = 0x4,
    eSpellViewAir = 0x5,
    // Dreamcast's first combat spell and CastSpell's first jump-table arm;
    // retail indexes the mastery row at 0x642214 and places QuicksandInfo.
    eSpellQuicksand = 0xa,
    // 11. combatManager::SetupAndLoadObstacles (0x466290) prices the
    // Tower's moat with ComputeSpellDamage(11, ...) and builds each
    // moat hex out of the obstacle shape whose sprite is C09spF1.def -
    // i.e. the Tower's moat IS a minefield, which is what identifies
    // the spell. The id also sits one below eSpellEarthquake 0xe in the
    // battlefield-obstacle run this enum already anchors at that end.
    eSpellLandMine = 0xb,
    // The two WALL spells, byte-proven by combatManager::ValidSpellTarget
    // (0x5a39c0): its tail tests the spell against 0xc and then 0xd and
    // gives each one its own placement rule - 0xc walks the two spell
    // obstacle-shape rows cmbtmgr.h declares (whose sprites are the
    // C15spE pair) and 0xd walks a hard-coded two-or-three cell column
    // at -17 / -34 with a row-parity nudge. Both sit inside the
    // battlefield-obstacle run this enum already anchors at both ends
    // (LAND_MINE 0xb above, EARTHQUAKE 0xe below), which is what fixes
    // WHICH is which: 0xc is one below Fire Wall, i.e. Force Field.
    eSpellForceField = 0xc,
    eSpellFireWall = 0xd,
    // hero::Fly at 0x4e59a0 passes 6 to get_spell_level and indexes the
    // corresponding 0x88-byte traits row's per-mastery mana-cost band.
    eSpellFly = 0x6,
    // AI_AttemptMove's two path-mode helpers pass these ids, and its
    // town-portal arm independently charges spell 9's mana cost.
    eSpellWaterWalk = 0x7,
    // attempt_teleport passes 8 to all three spell helpers and indexes row
    // 8's per-mastery cast-count limit before the retained TeleportTo call.
    // Dreamcast independently names the same SpellID rung.
    eSpellDimensionDoor = 0x8,
    eSpellTownPortal = 0x9,
    // DC eSpellEarthquake = 14. Read by check_wall_archery_penalty
    // (0x42482b) out of hero::available_spells - a hero who can bring
    // the town wall down is modeled as taking no wall archery penalty.
    eSpellEarthquake = 0xe,
    eSpellIceBolt = 0x10,
    eSpellLightningBolt = 0x11,
    eSpellChainLightning = 0x13,
    eSpellFrostRing = 0x14,
    eSpellFireball = 0x15,
    eSpellInferno = 0x16,
    eSpellMeteorShower = 0x17,
    eSpellDeathRipple = 0x18,
    eSpellDestroyUndead = 0x19,
    eSpellArmageddon = 0x1a,
    // The two damage-reduction shields, byte-proven 2026-08-08 by the
    // pricers' traits displacement `K*136 + 0x34` (the mastery_bonus
    // row): get_shield_value (0x438c60) indexes +0xe8c = 27*136 + 0x34
    // and get_air_shield_value (0x438bc0) indexes +0xf14 = 28*136 +
    // 0x34. The pair sits immediately below FIRE_SHIELD, which the
    // surrounding roster already pins.
    eSpellShield = 0x1b,
    eSpellAirShield = 0x1c,
    // compute_fire_shield_damage (0x422440) prices the shield's
    // retaliation through ModifySpellDamage under THIS id, which fixes
    // it against the surrounding roster (0x1e is the first protection).
    eSpellFireShield = 0x1d,
    // The anti-magic family ai_combat's get_enchantment_value
    // (0x425510) writes off against a side that cannot cast. Their
    // values are fixed by the surrounding roster, which is already
    // byte-proven at both ends (DISPEL 0x23, RESURRECTION 0x26).
    eSpellProtectionFromAir = 0x1e,
    eSpellProtectionFromFire = 0x1f,
    eSpellProtectionFromWater = 0x20,
    eSpellProtectionFromEarth = 0x21,
    eSpellAntiMagic = 0x22,
    eSpellDispel = 0x23,
    eSpellMagicMirror = 0x24,
    eSpellCure = 0x25,
    eSpellResurrection = 0x26,
    eSpellAnimateDead = 0x27,
    // The gap between ANIMATE_DEAD and BLESS, byte-proven by
    // combatManager::find_spell_target (0x5a3950): its three-way jump
    // chain is `sub edx, 0x26 / dec / dec`, so the third arm is 0x28, and
    // that arm is the one gated on `first_target` before it reaches
    // find_resurrection_target - the sacrifice beneficiary lookup.

    // Corroborated independently by ai_tactical's consider_spell, whose
    // 56-entry byte table sends `spell - 14 == 26` to the arm that calls
    // type_AI_spellcaster::consider_sacrifice and nothing else, and a
    // third time by combatManager::SpellTargetMessage (0x5a8690), whose
    // 0x28 arm is the one gated on `first_target`.
    eSpellSacrifice = 0x28,
    eSpellBless = 0x29,
    eSpellCurse = 0x2a,
    // The 41..52 enchantment ladder, byte-proven end to end by the
    // ai_tactical pricers' `K*136 + 0x34` mastery_bonus displacement;
    // PRECISION 44, MIRTH 49, SORROW 50 and MISFORTUNE 52 anchor both ends:
    //   get_blood_lust_value    0x438100  +0x170c = 43*136 + 0x34
    //   get_weakness_value      0x438ed0  +0x181c = 45*136 + 0x34
    //   get_tough_skin_value    0x438d90  +0x18a4 = 46*136 + 0x34
    //   get_disruptive_ray_value 0x438dc0 +0x192c = 47*136 + 0x34
    //   get_prayer_value        0x438ac0  +0x19b4 = 48*136 + 0x34
    // DISRUPTING_RAY corroborates independently: 0x438dc0 also PUSHES
    // the literal 0x2f into the work-chance leaf at 0x5a8090.
    // STONE_SKIN is the DC roster's get_tough_skin_value; the spell it
    // prices is Stone Skin (the HD crossbuild names that same body
    // get_stone_skin_value), so the enumerator takes the spell's name.
    eSpellBloodLust = 0x2b,
    eSpellPrecision = 0x2c,
    eSpellWeakness = 0x2d,
    eSpellStoneSkin = 0x2e,
    eSpellDisruptingRay = 0x2f,
    eSpellPrayer = 0x30,
    eSpellMirth = 0x31,
    eSpellSorrow = 0x32,
    eSpellFortune = 0x33,
    eSpellMisfortune = 0x34,
    // 54, and army.h's spell-influence block already fixes the value
    // from the other side: "+0x198 + 54*4 == +0x270" is the word that
    // header reads for Slow. The one consumer in this tree is
    // combatManager::SetNextArmy (0x465330), where 0x36 is the FIRST of
    // the four spells the Armor of the Damned auto-casts - Slow, Curse,
    // Weakness, Misfortune - which is also what corroborates it, since
    // the other three are already byte-proven enumerators above.
    // Corroborated a third time by combatManager::ShowSpellMessage
    // (0x5a8950): its artifact arm groups exactly 0x36 with CURSE 0x2a,
    // WEAKNESS 0x2d and MISFORTUNE 0x34 onto one Armor-of-the-Damned
    // line, which is the same four-spell set from the other side.
    eSpellSlow = 0x36,
    eSpellSlayer = 0x37,
    eSpellTitansLightningBolt = 0x39,
    // 58, byte-proven by ai_tactical's get_counterstroke_value
    // (0x439e80), which folds the row into the displacement as
    // `[akSpellTraits + 4*mastery + 0x1f04]` = 58*136 + 0x34 - the
    // constant form, so the enumerator is what the source names.
    eSpellCounterstrike = 0x3a,
    eSpellBerserk = 0x3b,
    eSpellHypnotize = 0x3c,
    eSpellForgetfulness = 0x3d,
    eSpellBlind = 0x3e,
    eSpellTeleport = 0x3f,
    // 64, byte-proven by combatManager::SpellTargetMessage (0x5a8690).
    // Its jump table covers exactly 0xc..0x40 and the TOP entry, 0x40,
    // gets an arm of its own: `strcpy(gText, <the row two above the two
    // target-naming rows the sacrifice arms use>)` and nothing else -
    // a fixed line with no target to name, which is what a spell that
    // removes a battlefield obstacle prints. It sits one above
    // eSpellTeleport 0x3f and one below eSpellClone 0x41, both already
    // proven, so no other value fits.
    eSpellRemoveObstacle = 0x40,
    // get_elemental_type's 0x5a9360 jump table independently proves this
    // contiguous summon family and its mapping to the four base elementals.
    // Dreamcast CodeView supplies the enumerator spellings.
    eSpellSummonFireElemental = 0x42,
    eSpellSummonEarthElemental = 0x43,
    eSpellSummonWaterElemental = 0x44,
    eSpellSummonAirElemental = 0x45,
    eSpellStone = 0x46,
    eSpellPoison = 0x47,
    // The nine rows ai_tactical's enchantment dispatch
    // get_enchantment_function (0x43b690) needs and this roster did
    // not carry. Each is byte-proven by that function's own two
    // tables: the 61-entry BYTE index table at +0x214 maps
    // `spell - 15` onto a slot of the 39-entry dword table at +0x178,
    // and every slot's target is a `mov eax, offset get_<x>_value`
    // whose relocation names the handler outright. So the value ->
    // handler pairing is READ, not inferred, and the enumerator takes
    // the handler's spell:
    //   15, 18 -> get_damage_spell_value, the two flanks of the
    //             already-proven ICE_BOLT 16 / LIGHTNING_BOLT 17
    //   53 -> get_haste_value      56 -> get_frenzy_value
    //   65 -> get_clone_value      73 -> get_disease_value
    //   74 -> get_blind_value      75 -> get_age_value
    //   72 -> the table's second default slot (no pricer of its own)
    // Four of the nine are independently corroborated by army.h's
    // +0x198 spell-influence row, which already fixes FRENZY 0x38,
    // BIND 0x48 and AGE 0x4b from the round-counter side and puts
    // PARALYZE on 74. (eSpellSacrifice 0x28 belongs to this set too and
    // is declared once, in value order, above.)
    eSpellMagicArrow = 0xf,
    eSpellImplosion = 0x12,
    eSpellHaste = 0x35,
    // Round-side corroboration: the one influence row ResetRound
    // (0x447120) refuses to decrement, paired with army.h's frenzyRounds
    // (+0x278 == +0x198 + 56*4) by ComputeAttackerDamageReduction.
    eSpellFrenzy = 0x38,
    eSpellClone = 0x41,
    // Round-side corroboration: remove_binding (0x43ee10) cancels this
    // row the moment a bound stack's `binders` list empties - `push 0x48
    // / call CancelIndividualSpell` - the same index 72 army.h's +0x2b8
    // bindRounds field pairs. Also the folded `akSpellTraits + 0x2650`
    // row address in viewarmywindow.cpp's Dendroid-hold arm.
    eSpellBind = 0x48,
    eSpellDisease = 0x49,
    eSpellParalyze = 0x4a,
    eSpellAge = 0x4b,
    // The Lich shot's pseudo-spell row: army::range_attack (0x43f900)
    // reads akSpellTraits[0x4c].m_sample/m_effect for the death-cloud
    // animation over the target hex. NH3API's eSpellDeathCloud at the
    // same value; the neighbours 0x4a/0x4b above and 0x4e below bracket
    // it.
    eSpellDeathCloud = 0x4c,
    // 78, byte-proven by combatManager::ShowSpellMessage (0x5a8950).
    // Its creature-spell dispatch is a jump table over 0x2a..0x4e and
    // 0x4e is the TOP entry, with an arm of its own that prints one
    // text row over the affected stack's name and nothing else - the
    // shape every other creature-ability arm in that table has. The
    // value is fixed at both ends by the same table: 0x4b AGE is the
    // last already-proven rung below it, and the window closes at 0x4e.
    eSpellDispelHelpful = 0x4e,
    // The Mighty Gorgon's pseudo-spell row: army::do_post_attack
    // (0x440bc0) plays akSpellTraits[0x4f].m_sample over its death
    // stare, exactly as the Rust Dragon plays row 0x50's below.
    // Bracketed by the proven 0x4e above and 0x50 below.
    eSpellDeathStare = 0x4f,
    // 80, the one row Complete's 81-wide influence table carries past
    // the Dreamcast build's kNumSpellsAndCreatureEffects = 80: the
    // Rust Dragon's acid. Byte-proven by check_special_attack
    // (0x440500), whose rust-dragon arm stores 0x50 into the pending
    // iPostPowSpellToCast gated on the victim's defenseSkill being
    // positive - the defense-eating half of Acid Breath. NH3API
    // spelling.
    eSpellAcidBreathDefense = 0x50,
    // Dreamcast SpellID::kNumSpellsAndCreatureEffects (80 there, before Acid
    // Breath): spell ids 0 .. eSpellAcidBreathDefense, the rows of the
    // spell-traits table and the width of each stack's influence/level
    // arrays.
    kNumSpellsAndCreatureEffects = eSpellAcidBreathDefense + 1,
    // Dreamcast SpellID's range enumerators: ten adventure spells from 0,
    // sixty combat spells from 10, then the creature effects.
    kNumSpells = 70,
    eSpellFirstAdventureSpell = eSpellSummonBoat,
    eSpellFirstCombatSpell = eSpellQuicksand,
    kNumAdventureSpells = eSpellFirstCombatSpell - eSpellFirstAdventureSpell,
    kNumCombatSpells = kNumSpells - eSpellFirstCombatSpell,
    kNumCreatureEffects = kNumSpellsAndCreatureEffects - kNumSpells
};

// The spell-traits record (136-byte stride proven by
// get_spell_work_chance's spell*17*8 indexing at 0x44a4e2).
struct TSpellTraits {
    int m_karma;              // <= 0 short-circuits to certain-work
    // DC TSpellTraits.m_sample (members.csv TSpellTraits@4) - the WAV
    // this spell plays. army::do_fire_shield (0x4409c0) is the witness:
    // it hands `akSpellTraits[eSpellFireShield].m_sample` straight to
    // LoadPlaySample as `[akSpellTraits + 29*136 + 4]`. The record's
    // first seven fields are UNSHIFTED against the DC roster (m_flags
    // 12/+0xc, m_name 16/+0x10, m_abbreviated_name 20/+0x14,
    // m_level 24/+0x18 all already agree here), so 4 is 4.

    // +0x08 IS THE DC's m_effect: the SPRITE-EFFECT id this spell plays over
    // its target. combatManager::AreaEffect
    // (0x5a4970) is the witness - it loads
    // `[akSpellTraits + spell*136 + 8]` and hands it straight to
    // drawing.obj's hex-taking SpellEffect overload (0x496a10) as the
    // effect argument, exactly as do_fire_shield hands +0x04 to
    // LoadPlaySample. Both names are byte-proven.
    const char* m_sample;     // +0x04
    // DC TSpellTraits record 0x1f65: member type 0x1f15, TSpellEffectID.
    TSpellEffectID m_effect;  // +0x08, int-wide enum
    unsigned int m_flags;     // bit 10 gates one immunity family;
                              // bit 12 (byte +0xd & 0x10) blocks the
                              // spell against siege weapons
    // +0x10 is the display name. SetShrineHelpText passes it as the string
    // argument to the central shrine format after indexing this 136-byte row.
    const char* m_name;
    // Dreamcast-attested m_abbreviated_name; retail's loader duplicates
    // sptraits.txt column 1 into this pointer.
    const char* m_abbreviated_name;
    int m_level;                // the dragons' magic-immunity gate
    union {
        TSpellSchool m_school;  // typed consumer view
        unsigned int m_schoolBits;  // loader's OR-accumulator view
    };                        // +0x1c
    // +0x20, the per-mastery MANA COST row: GetManaCost indexes it
    // `[base + 4*(mastery + spell*34) + 0x20]` with the mastery
    // get_spell_level just returned.
    int m_manaCost[4];         // +0x20
    // Spell-power multiplier (NH3API m_power_factor): multiplied by the
    // caster's power in get_resurrection_value (0x423d60),
    // get_mass_damage_value (0x42540a) and ai_tactical's
    // get_damage_spell_value (0x436f60: traits[spell*136 + 0x30]).
    int m_power_factor;         // +0x30
    // Per-mastery flat bonus row (NH3API m_mastery_bonus):
    // get_damage_spell_value adds [spell*136 + mastery*4 + 0x34].
    int m_mastery_bonus[4];     // +0x34
    // +0x44, nine faction weights used by town::initialize_spells.
    int m_townGetsItChance[9];
    // A SECOND per-mastery dword row: get_enchantment_value indexes it
    // as spell*34 + mastery dwords from the table base (0x423cab) =
    // record +0x68 + mastery*4. Distinct from mastery_bonus - both
    // rows are byte-proven by their own consumers. Name provisional.
    int m_AI_value[4];    // +0x68
    // Complete's four per-mastery descriptions. Dreamcast names this
    // m_description at +0x74 before the added ninth town-probability dword;
    // retail InitializeSpellTraits writes the shifted +0x78 row.
    const char* m_description[4];  // +0x78
};
SIZE(TSpellTraits, 136);

// TSpellTraits::m_flags bits: one enum for the one field. It sits beside
// the record, not in spelldefs.h, so that every reader of akSpellTraits
// sees it. Names are behavior-derived; the three target values and their
// mastery thresholds are byte-proven by SpellTargetsASingleArmy.
enum ESpellTraitFlags {
    // A spell with a duration (every enchantment and curse, and the
    // creature effects that last): combatManager::CastSpell adds the
    // caster's duration bonus to the power for it alone. Spells without
    // one (damage, Dispel, Cure, Disrupting Ray, Bind) lack the bit.
    SPELL_FLAG_DURATION = 0x4,
    // Exactly the eleven creature-effect rows past the 70 spells
    // (Paralyze .. Acid Breath): Anti-Magic neither cancels them
    // (army::SetSpellInfluence) nor blocks them (SpellCastWorkChance).
    SPELL_FLAG_CREATURE_EFFECT = 0x8,
    SPELL_TARGET_ALWAYS_SINGLE = 0x10,
    SPELL_TARGET_MASS_AT_ADVANCED = 0x20,
    SPELL_TARGET_MASS_AT_EXPERT = 0x40,
    // Cast on a hex rather than at a stack: the four battlefield spells
    // (Quicksand, Land Mine, Force Field, Fire Wall) and the four area
    // damage spells (Frost Ring .. Meteor Shower), and Berserk.
    SPELL_TARGET_AREA = 0x80,
    // Cast on an obstacle (Remove Obstacle): ValidSpellTarget wants an
    // obstacle in the target hex.
    SPELL_TARGET_OBSTACLE = 0x100,
    // A damage spell: the spell book prints its damage for the caster's
    // power, and the AI's damage-spell scans admit only these.
    SPELL_FLAG_DAMAGE = 0x200,
    // mark_area_highlights owns the rollover preview: retail tests the
    // two bits as one value before also admitting Berserk explicitly.
    SPELL_TARGET_MARK_AREA = SPELL_TARGET_AREA | SPELL_FLAG_DAMAGE,
    // A mind spell (Dreamcast IsMindSpell, spelldefs.h's IsMindSpell).
    SPELL_FLAG_MIND = 0x400,
    // A beneficial spell a Caliph (Master Genie) may cast on an ally
    // (is_valid_caliph_spell): the shields, protections, Anti-Magic, Magic
    // Mirror, Cure, Bless .. Fortune, Slayer, Frenzy and Counterstrike.
    SPELL_FLAG_CALIPH_SPELL = 0x800,
    // No effect on a siege weapon: get_spell_work_chance returns 0 for a
    // war machine target (Bloodlust, Berserk, Blind, the resurrections,
    // Paralyze ...).
    SPELL_FLAG_NOT_ON_SIEGE_WEAPON = 0x1000,
    // The map loader turns this bit into a disabled spell on every map
    // (game::LoadMap's default m_spellDisabledInfo), and the random-map
    // generator and the editors never offer such a spell.
    SPELL_FLAG_DISABLED_BY_DEFAULT = 0x2000,
    // An enchantment the AI casts on its own side at once, not only on the
    // stack about to act (consider_single_enchantment): Shield, Air Shield,
    // Fire Shield, the protections, Anti-Magic, Magic Mirror, Stone Skin,
    // Counterstrike.
    SPELL_FLAG_AI_CAST_AT_ONCE = 0x4000,
    // The AI's class of the spell, one bit of 15..20 per spell. Both
    // appraisers switch on `m_flags & SPELL_FLAG_AI_CLASS_MASK`:
    // type_spellvalue::get_raw_spell_value (0x5273d0) picks one valuation per
    // class, and type_AI_combat_data::cast_spell picks the quick-combat
    // cast (it has no arm for SPECIAL). DAMAGE_ONCE is a damage spell
    // counted for one cast only: quick combat casts it in the opening
    // round. Names are role-derived from those arms; the values are retail
    // immediates. AI_get_spell_value's 0x38000 is the three damage classes.
    SPELL_FLAG_AI_DAMAGE = 0x8000,
    SPELL_FLAG_AI_DAMAGE_ONCE = 0x10000,
    SPELL_FLAG_AI_MASS_DAMAGE = 0x20000,
    SPELL_FLAG_AI_ENCHANTMENT = 0x40000,
    SPELL_FLAG_AI_SUMMONING = 0x80000,
    SPELL_FLAG_AI_SPECIAL = 0x100000,
    SPELL_FLAG_AI_ANY_DAMAGE = 0x38000,
    SPELL_FLAG_AI_CLASS_MASK = 0x1f8000
};

// The spell table is reached through a stored pointer, exactly like
// akCreatureTypeTraits: retail loads [0x687f58] before indexing.
// The 81-entry count is now retail-proven: spelldefs constructs 81 strings
// and writes the contiguous 136-byte backing rows at 0x685450, whose exact
// end is this pointer cell (0x685450 + 81*136 == 0x687f58).
extern const TSpellTraits (&akSpellTraits)[81];

unsigned char SpellTargetsASingleArmy(int spell, int sslevel);

// The special-ground MODE GetArmyMorale/GetArmyLuck dispatch on (the
// dword param with sentinels 2..5): cursed ground zeroes the stat,
// holy ground/evil fog swing morale by town alignment, the clover
// field lifts neutral-town luck. NH3API terrain.hpp EMagicTerrain
// spellings. NewmapCell::get_magic_terrain_type (0x4fcf40) proves the
// remaining return values against its five-way special-terrain switch.
enum EMagicTerrain {
    MAGIC_TERRAIN_INVALID = -1,
    MAGIC_TERRAIN_COAST = 0,
    MAGIC_TERRAIN_MAGIC_PLAINS = 0x1,
    MAGIC_TERRAIN_CURSED_GROUND = 0x2,
    MAGIC_TERRAIN_HOLY_GROUND = 0x3,
    MAGIC_TERRAIN_EVIL_FOG = 0x4,
    MAGIC_TERRAIN_CLOVER_FIELD = 0x5,
    MAGIC_TERRAIN_LUCID_POOLS = 0x6,
    MAGIC_TERRAIN_FIERY_FIELDS = 0x7,
    MAGIC_TERRAIN_ROCKLANDS = 0x8,
    MAGIC_TERRAIN_MAGIC_CLOUDS = 0x9
};

// PROVEN layout: Dreamcast CodeView class size 56 with
// armies @0 and numTroops @28, corroborated by retail codegen - the
// 7-slot loops and the eCreatureNone sentinel in
// GetNumArmies (0x44acc0) / IsMember (0x44ab80).
// PROVEN layout: stride 116 from the retail index math
// (idx*29 dwords in HasAllUndead/get_AI_value), attributes @0x10 and
// AI_value @0x40 from the same bodies; field names are the NH3API
// roster, which lands exactly on those offsets with cost[7].
struct TCreatureTypeTraits {
    int townType;
    int level;
    const char* cSamplePrefix;
    const char* m_sprite_name;
    unsigned int attributes;
    const char* m_name;
    const char* m_plural_name;
    const char* special_ability;
    int cost[NUM_RESOURCES];
    int baseFightValue;
    int AI_value;
    int growthRate;
    // SIXTEEN BITS, not 32: the crtraits.txt parser (0x47b480) stores this
    // column's atoi result with `mov word ptr [esi+0x48], ax` where every
    // neighbouring column takes a dword.
    short horde_growth_rate;
    // Dreamcast declares horde_growth_rate as a short; retail parser 0x47b480
    // writes a word at +0x48. NH3API widens that field, so its int32 facade is
    // not used here.
    int hitPoints;
    int speed;
    int attackSkill;
    int defenseSkill;
    int damageLowBound;
    int damageHighBound;
    int numShots;
    int m_hasSpell;
    int wanderingLow;
    int wanderingHigh;
};
SIZE(TCreatureTypeTraits, 116);

// TCreatureTypeTraits::attributes holds creature_flags.h's creatureFlags.
// Retail witnesses of four of them: creatureUndead by HasAllUndead
// (0x44ab20); creatureSiegeWeapon by GetAlignments (0x44abb0), which skips
// such creatures in the alignment census; creatureNoMorale zeroes a stack's
// morale outright (GetArmyMorale 0x44b11e); creatureAlive by army::new_turn
// (0x446e30), where the Elixir of Life regenerates only a stack whose row
// carries it.

// The artifact ids (artifact.h) as the IsWieldingArtifact gates surface
// them (NH3API artifact.hpp spellings; every name is corroborated by the
// byte-proven behavior at its call site). 0x54 zeroes POSITIVE morale
// (GetArmyMorale 0x44b23a); 0x55 zeroes luck for BOTH sides when
// either hero wields it (GetLuck 0x44b2e4). The rest are
// get_spell_work_chance's immunity gates: the eight pendants block
// exactly their lore spells, the Badge blocks the mind family, the
// Sphere of Permanence blocks Dispel, the Orb of Vulnerability makes
// work certain, and 0x86 - Power of the Dragon Father - blocks
// level<=4 spells (the decode note's "Orb of Inhibition" inference
// does not survive the NH3API roster: inhibition is 0x7e).

// The traits table is reached through a stored pointer (reference
// global): retail loads [0x6747b0] before indexing. NH3API names it
// akCreatureTypeTraits (a const reference to the 150-entry array).
extern const TCreatureTypeTraits (&akCreatureTypeTraits)[150];

// CreatureBackgroundNames: neutral first, then the nine town alignments.
// Index with alignment + 1 so neutral alignment -1 selects the first entry.
extern const char* CreatureBackgroundNames[10];

// GetArmySizeName's name table, gArmySizeNames (text.h; BSS at
// 0x6a5bb8, runtime-filled from game text): nine threshold bands x three
// name sets, 12-byte row stride proven by GetArmySizeName's nine reloc
// targets. No Dreamcast/NH3API name survives for it.

// GetMorale's two town-building tests are bitNumber[5] and bitNumber[22]
// (0x66cdc0 and 0x66ce48; `bitNumber[i] == 1i64 << i` for every i < 48 in
// the pinned image), spelled `built & bitNumber[TAVERN_ID]` and
// `active & bitNumber[EXTRA_1_ID]` off town.h's own table - the Tavern and,
// for a Castle, the Brotherhood of the Sword.

// GetAlignments reads one game field, game::m_gameVersion (nonzero ->
// elementals keep their town alignment; zero -> they census as neutral).

class armyGroup {
public:
    enum { ARMY_GROUP_SLOT_COUNT = 7 };

    // Spelled int (not TCreatureType) so slot writes from int-typed
    // parameters (Add) stay cast-free; the enum appears where the
    // Dreamcast prototypes demand it - and game::ViewArmy (0x4c6c50) is
    // the first body that needs the READING side typed as well, because
    // it hands a slot straight to UpgradedCreatureType and
    // get_upgrade_cost and both take the enum. A union of the two views
    // over ONE storage keeps readers and writers alike cast-free, which
    // this tree's zero enum-cast floor requires; `armyTypes` is the
    // Dreamcast's own typing of the array and `armies` the writers'
    // convenience. Retyping the array outright was measured and does
    // NOT work: it breaks five int-typed slot writes in armygrp.cpp and
    // one in townmgr.cpp.
    union {
        int m_armies[ARMY_GROUP_SLOT_COUNT];
        TCreatureType armies[ARMY_GROUP_SLOT_COUNT];
    };

    armyGroup();
    armyGroup(TCreatureType type, int amount);
    int numTroops[ARMY_GROUP_SLOT_COUNT];
    void Initialize();
    int GetAlignments(unsigned char* alignments) const;
    int GetHomogeneityMoraleAdjust() const;
    void DamageGroup(float casualtyRate);
    long get_AI_value() const;
    int get_creature_total() const;
    int get_creature_total(TCreatureType monType) const;
    unsigned char IsMember(TCreatureType monType) const;
    int CanJoin(int monType) const;
    unsigned char HasAllUndead() const;
    // Dreamcast armygrp.cpp:668. Complete retains the same source helper at
    // its morale consumers; VC6 /Ob2 expands the loop and /OPT:REF removes
    // the unreferenced out-of-line copy from retail.
    unsigned char HasSomeUndead() const;
    unsigned char Merge(armyGroup* ag);
    void merge_armies(armyGroup& source);
    void SplitArmy(int srcIndex, armyGroup* ag, int destIndex,
                   unsigned char inSrcRestricted,
                   unsigned char inDestRestricted);
    bool HasCreatures() const;
    TTerrainType GetNativeTerrain() const;
    // Original DC GetLuck/GetMorale publics end in _N3@Z: both the
    // cursed-ground and apply-limits flags are bool, despite CodeView's
    // lowered unsigned-char display. Complete's added grouping byte is
    // independent of those two native flags.
    int GetLuck(const class hero* ownerHero, const class town* ownerTown,
                const class hero* otherHero, const armyGroup* otherGroup,
                bool on_cursed_ground,
                bool apply_limits) const;
    int GetMorale(const class hero* ownerHero, const class town* ownerTown,
                  const class hero* otherHero, const armyGroup* otherGroup,
                  bool onCursedGround,
                  unsigned char groupAlignments,
                  bool applyLimits) const;
    int GetArmyMorale(int index, const class hero* ownerHero,
                      const class town* ownerTown, int mode,
                      unsigned char groupAlignments,
                      unsigned char applyLimits) const;
    int GetArmyLuck(int index, const class hero* ownerHero,
                    const class town* ownerTown, int mode,
                    unsigned char applyLimits) const;
    // The older DC description publics also use _N for cursed ground.
    // Complete replaces it with the multi-valued magicTerrain argument.
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        get_morale_description(TCreatureType creature, int morale,
                               const class hero* ownerHero,
                               const class town* ownerTown,
                               const class hero* otherHero,
                               const armyGroup* otherGroup,
                               int magicTerrain,
                               unsigned char groupAlignments) const;
    // Retail Complete added CREATURE and widened the final magic-terrain
    // parameter relative to the older Dreamcast prototype. The body indexes
    // creature traits from the first argument and returns with `ret 20h`.
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        get_luck_description(TCreatureType creature, int luck,
                             const class hero* ourHero,
                             const class town* ourTown,
                             const class hero* enemyHero,
                             const armyGroup* enemyGroup,
                             int magicTerrain) const;
    int save(TAbstractFile* outfile);
    int load(TAbstractFile* infile);
    int Add(int armyType, int newNumTroops, int newIndex);
    void Dismiss(int whichIndex);
    void Swap(int srcIndex, armyGroup* destGroup, int destIndex);
    int GetNumArmies() const;
    static const char* GetArmySizeName(int howMany, int iNameSet);
};
SIZE(armyGroup, 56);

// Live prototypes (claimed armygrp.cpp bodies; ai_combat's spell-work
// chain calls both).
float get_spell_work_chance(SpellID spell, TCreatureType target_army_type,
                            const class hero* const casting_hero,
                            const class hero* const target_hero);            // 0x44a4d0
long modify_spell_damage(long damage, SpellID spell, TCreatureType creature);  // 0x44b4b0

#endif  /* HOMM3_ARMYGRP_H */
