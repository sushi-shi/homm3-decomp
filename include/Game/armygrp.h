#ifndef HOMM3_ARMYGRP_H
#define HOMM3_ARMYGRP_H

#include "va.h"

#include "artifact_type.h"
#include "creature_flags.h"
#include "spellschool.h"
#include "spelleffect_type.h"
#include "spell_type.h"
#include "struct.h"
#include "terrain_type.h"
#include "town_type.h"

class TAbstractFile;

// DC LF_ENUM `EGameResource` (T_INT4, 37 enumerators). The first seven
// resources name the columns of every cost row. get_gold_income reads GOLD
// at 0x688ecc (the silo table at 0x688eb4 + 6*4). Values past GOLD name
// rewards and dialog icons.
enum EGameResource {
    const_no_resource = -1,
    WOOD = 0,
    MERCURY = 1,
    ORE = 2,
    SULFUR = 3,
    CRYSTAL = 4,
    GEMS = 5,
    GOLD = 6,
    ABANDONED = 7,
    RES_ARTIFACT = 8,
    RES_SPELL = 9,
    RES_COLOR = 10,
    RES_GOOD_LUCK = 11,
    RES_NEUTRAL_LUCK = 12,
    RES_BAD_LUCK = 13,
    RES_GOOD_MORALE = 14,
    RES_NEUTRAL_MORALE = 15,
    RES_BAD_MORALE = 16,
    RES_EXPERIENCE = 17,
    RES_HERO = 18,
    RES_ARTIFACT_W_TEXT = 19,
    RES_SECONDARY_SKILL = 20,
    RES_MONSTER = 21,
    RES_BUILDING_TT_0 = 22,
    RES_BUILDING_TT_1 = 23,
    RES_BUILDING_TT_2 = 24,
    RES_BUILDING_TT_3 = 25,
    RES_BUILDING_TT_4 = 26,
    RES_BUILDING_TT_5 = 27,
    RES_BUILDING_TT_6 = 28,
    RES_BUILDING_TT_7 = 29,
    // Complete inserts Conflux ahead of the four primary-skill icons.
    // Retail type_dialog_icon::set proves this shifted tail through its
    // nine-town jump-table arm and frame = resource - 31 lowering.
    RES_BUILDING_TT_8 = 30,
    RES_PRIMARY_SKILL_ATTACK = 31,
    RES_PRIMARY_SKILL_DEFENSE = 32,
    RES_PRIMARY_SKILL_POWER = 33,
    RES_PRIMARY_SKILL_KNOWLEDGE = 34,
    RES_MANA = 35,
    RES_SMALL_GOLD = 36
};

// The creature cost row is the first table NUM_RESOURCES sizes.
// Dreamcast's complete EGameResource carries no count.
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
    // Dreamcast counts the fourteen slots of each of the original eight towns.
    kNumAlignedCreatureTypes = 112,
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
    // 0x8f, used by hero.obj's hero::get_identify_level (0x4e5de0) and the same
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
    unsigned long m_flags;    // bit 10 gates one immunity family;
                              // bit 12 (byte +0xd & 0x10) blocks the
                              // spell against siege weapons
    // +0x10 is the display name. SetShrineHelpText passes it as the string
    // argument to the central shrine format after indexing this 136-byte row.
    const char* m_name;
    // Dreamcast-attested m_abbreviated_name; retail's loader duplicates
    // sptraits.txt column 1 into this pointer.
    const char* m_abbreviated_name;
    int m_level;                // the dragons' magic-immunity gate
    TSpellSchool m_school;      // +0x1c, Dreamcast TSpellTraits (0x1f65)
    // +0x20, the per-mastery MANA COST row: GetManaCost indexes it
    // `[base + 4*(mastery + spell*34) + 0x20]` with the mastery
    // get_spell_level just returned.
    int m_manaCost[4];         // +0x20
    // Spell-power multiplier (NH3API m_power_factor): multiplied by the
    // caster's power in get_resurrection_value (0x423d60),
    // get_mass_damage_value (0x42540a) and ai_tactical's
    // get_damage_spell_value (0x436f60: traits[spell*136 + 0x30]).
    long m_power_factor;        // +0x30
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

bool SpellTargetsASingleArmy(int spell, int sslevel);

// The battlefield's special (magic) terrain, which GetArmyMorale/GetArmyLuck
// dispatch on: cursed ground zeroes the stat, holy ground/evil fog swing
// morale by town alignment, the clover field lifts neutral-town luck.
// NewmapCell::getMagicTerrainType (0x4fcf40) proves the remaining values
// against its five-way special-terrain switch. The enumerators keep NH3API
// terrain.hpp's EMagicTerrain spellings; no native enumerator name survives.
//
// Evidence: the type name fits the SoD 3.1 jump table in ten members that
// take it (hero get_spell_level, GetSpellSchoolLevel and GetManaCost,
// armyGroup GetArmyLuck, GetArmyMorale and both descriptions, army SetLuck
// and SetMorale, the TSpellbookWindow constructor).
enum TSpecialTerrainType {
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
    TTownType townType;
    int level;
    const char* cSamplePrefix;
    const char* m_sprite_name;
    unsigned long attributes;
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
    // Complete-only column (CRTRAITS "Spells"): the casts a stack has left.
    // A creature cast and each Phoenix rebirth decrement the stack's copy.
    int m_numSpells;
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

// GetAlignments reads one game field, game::iGameType (nonzero ->
// elementals keep their town alignment; zero -> they census as neutral).

class armyGroup {
public:
    enum { ARMY_GROUP_SLOT_COUNT = 7 };

    armyGroup();
    armyGroup(TCreatureType type, int amount);

    // Dreamcast armyGroup (0x633d), offset 0.
    TCreatureType armies[ARMY_GROUP_SLOT_COUNT];
    int numTroops[ARMY_GROUP_SLOT_COUNT];
    void Initialize();
    void DamageGroup(float casualtyRate);
    int GetAlignments(unsigned char (*alignments)[kNumTownTypes + 1]) const;
    long get_AI_value() const;
    int get_creature_total() const;
    int get_creature_total(TCreatureType monType) const;
    bool IsMember(TCreatureType monType) const;
    int GetHomogeneityMoraleAdjust() const;
    int CanJoin(int monType) const;
    bool HasAllUndead() const;
    // Dreamcast armygrp.cpp:668. Complete retains the same source helper at
    // its morale consumers; VC6 /Ob2 expands the loop and /OPT:REF removes
    // the unreferenced out-of-line copy from retail.
    bool HasSomeUndead() const;
    bool Merge(armyGroup* ag);
    void merge_armies(armyGroup& source);
    void SplitArmy(int srcIndex, armyGroup* ag, int destIndex,
                   bool inSrcRestricted,
                   bool inDestRestricted);
    bool HasCreatures() const;
    TTerrainType GetNativeTerrain() const;
    // Original DC GetLuck/GetMorale publics end in _N3@Z: both the
    // cursed-ground and apply-limits flags are bool, despite CodeView's
    // lowered unsigned-char display. Complete's added Angelic Alliance flag
    // is bool as well (the SoD 3.1 jump fits GetMorale's _N33@Z).
    int GetLuck(const class hero* ownerHero, const class town* ownerTown,
                const class hero* otherHero, const armyGroup* otherGroup,
                bool on_cursed_ground,
                bool apply_limits) const;
    int GetMorale(const class hero* ownerHero, const class town* ownerTown,
                  const class hero* otherHero, const armyGroup* otherGroup,
                  bool on_cursed_ground,
                  bool hasAngelicAlliance,
                  bool apply_limits) const;
    int GetArmyMorale(int index, const class hero* ownerHero,
                      const class town* ownerTown,
                      TSpecialTerrainType magicTerrain,
                      bool hasAngelicAlliance,
                      bool apply_limits) const;
    int GetArmyLuck(int index, const class hero* ownerHero,
                    const class town* ownerTown,
                    TSpecialTerrainType magicTerrain,
                    bool apply_limits) const;
    // The older DC description publics also use _N for cursed ground.
    // Complete replaces it with the battlefield's special terrain.
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        get_morale_description(TCreatureType creature, int morale,
                               const class hero* ownerHero,
                               const class town* ownerTown,
                               const class hero* other_hero,
                               const armyGroup* other_group,
                               TSpecialTerrainType magicTerrain,
                               bool hasAngelicAlliance) const;
    // Retail Complete added CREATURE and widened the final magic-terrain
    // parameter relative to the older Dreamcast prototype. The body indexes
    // creature traits from the first argument and returns with `ret 20h`.
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        get_luck_description(TCreatureType creature, int luck,
                             const class hero* our_hero,
                             const class town* our_town,
                             const class hero* enemy_hero,
                             const armyGroup* enemy_group,
                             TSpecialTerrainType magicTerrain) const;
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
