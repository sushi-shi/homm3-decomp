#ifndef HOMM3_ARMYGRP_H
#define HOMM3_ARMYGRP_H

#include <string>

#include "fixed_ints.h"
#include "creature_flags.h"
#include "secondaryskill.h"
#include "spellschool.h"
#include "spelleffect_type.h"
#include "spell_type.h"
#include "struct.h"
#include "terrain_type.h"
#include "town_type.h"

class TAbstractFile;

// The first seven resources are cost columns. Later values also select
// reward and dialog icons.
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
    // Conflux adds one building icon before the primary skills.
    RES_BUILDING_TT_8 = 30,
    RES_PRIMARY_SKILL_ATTACK = 31,
    RES_PRIMARY_SKILL_DEFENSE = 32,
    RES_PRIMARY_SKILL_POWER = 33,
    RES_PRIMARY_SKILL_KNOWLEDGE = 34,
    RES_MANA = 35,
    RES_SMALL_GOLD = 36,
    // Pictures of the ERA dialogs: a town's icon with its faction's name, and
    // the seven small resources.
    RES_TOWN_ICON = 37,
    RES_SMALL_RESOURCE = 38,
    // A frame of Dlg_NPC2.def, after the eight small resources.
    RES_COMMANDER_SKILL = 46
};

enum EGameResourceCount {
    NUM_RESOURCES = 7
};

const i32 kNumCreatureLevels = 7;

// The attacker starts on the left. Only the defender can occupy a town.
enum ECombatSide {
    COMBAT_ATTACKER = 0,
    COMBAT_DEFENDER = 1
};

inline ECombatSide opposite_combat_side(ECombatSide side)
{
    return side == COMBAT_ATTACKER ? COMBAT_DEFENDER : COMBAT_ATTACKER;
}

// Creature IDs in the order used by saved armies and CRTRAITS.TXT.
// Internal and displayed names can differ. IDs 58 and 59 appear in the
// game as Walking Dead and Zombie.
enum TCreatureType {
    eCreatureNone = -1,
    // Random choices in the map editor alternate base and upgraded units.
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
    eCreaturePikeman = 0,
    eCreatureHalberdier = 1,
    eCreatureLightCrossbowman = 2,
    eCreatureHeavyCrossbowman = 3,
    eCreatureGriffin = 4,
    eCreatureRoyalGriffin = 5,
    eCreatureSwordsman = 6,
    eCreatureCrusader = 7,
    eCreatureMonk = 8,
    eCreatureZealot = 9,
    eCreatureCavalier = 10,
    eCreatureChampion = 11,
    eCreatureAngel = 12,
    eCreatureArchangel = 13,
    eCreatureCentaur = 14,
    eCreatureEliteCentaur = 15,
    eCreatureDwarf = 16,
    eCreatureBattleDwarf = 17,
    eCreatureWoodElf = 18,
    eCreatureGrandElf = 19,
    eCreaturePegasus = 20,
    eCreatureSilverPegasus = 21,
    eCreatureTreefolk = 22,
    eCreatureBriarTreefolk = 23,
    eCreatureUnicorn = 24,
    eCreatureWarUnicorn = 25,
    eCreatureGreenDragon = 26,
    eCreatureGoldDragon = 27,
    eCreatureApprenticeGremlin = 28,
    eCreatureMasterGremlin = 29,
    eCreatureStoneGargoyle = 30,
    eCreatureObsidianGargoyle = 31,
    eCreatureStoneGolem = 32,
    eCreatureIronGolem = 33,
    eCreatureMage = 34,
    eCreatureArchMage = 35,
    eCreatureGenie = 36,
    eCreatureCaliph = 37,
    eCreatureNagaSentinel = 38,
    eCreatureNagaGuardian = 39,
    eCreatureLesserTitan = 40,
    eCreatureGreaterTitan = 41,
    eCreatureImp = 42,
    eCreatureFamiliar = 43,
    eCreatureGog = 44,
    eCreatureMagog = 45,
    eCreatureHellHound = 46,
    eCreatureCerberus = 47,
    eCreatureSingleHornedDemon = 48,
    eCreatureDualHornedDemon = 49,
    eCreaturePitFiend = 50,
    eCreaturePitFoe = 51,
    eCreatureEfreet = 52,
    eCreatureEfreetSultan = 53,
    eCreatureDevil = 54,
    eCreatureArchDevil = 55,
    eCreatureSkeleton = 56,
    eCreatureSkeletonWarrior = 57,
    eCreatureZombie = 58,
    eCreatureZombieLord = 59,
    eCreatureWight = 60,
    eCreatureWraith = 61,
    eCreatureVampire = 62,
    eCreatureNosferatu = 63,
    eCreatureLich = 64,
    eCreaturePowerLich = 65,
    eCreatureBlackKnight = 66,
    eCreatureBlackLord = 67,
    eCreatureBoneDragon = 68,
    eCreatureGhostDragon = 69,
    eCreatureTroglodyte = 70,
    eCreatureInfernalTroglodyte = 71,
    eCreatureHarpy = 72,
    eCreatureHarpyHag = 73,
    eCreatureBeholder = 74,
    eCreatureEvilEye = 75,
    eCreatureMedusa = 76,
    eCreatureMedusaQueen = 77,
    eCreatureMinotaur = 78,
    eCreatureMinotaurKing = 79,
    eCreatureManticore = 80,
    eCreatureScorpicore = 81,
    eCreatureRedDragon = 82,
    eCreatureBlackDragon = 83,
    eCreatureGoblin = 84,
    eCreatureHobgoblin = 85,
    eCreatureGoblinWolfRider = 86,
    eCreatureHobgoblinWolfRider = 87,
    eCreatureOrc = 88,
    eCreatureOrcChieftain = 89,
    eCreatureOgre = 90,
    eCreatureOgreMage = 91,
    eCreatureRoc = 92,
    eCreatureThunderbird = 93,
    eCreatureCyclops = 94,
    eCreatureCyclopsLord = 95,
    eCreatureYoungBehemoth = 96,
    eCreatureAncientBehemoth = 97,
    eCreatureGnoll = 98,
    eCreatureGnollMarauder = 99,
    eCreaturePrimitiveLizardman = 100,
    eCreatureAdvancedLizardman = 101,
    eCreatureCopperGorgon = 102,
    eCreatureBronzeGorgon = 103,
    eCreatureSerpentFly = 104,
    eCreatureDragonFly = 105,
    eCreatureBasilisk = 106,
    eCreatureGreaterBasilisk = 107,
    eCreatureWyvern = 108,
    eCreatureWyvernMonarch = 109,
    eCreatureHydra = 110,
    eCreatureChaosHydra = 111,
    kNumAlignedCreatureTypes = 112,
    eCreatureAirElemental = 112,
    eCreatureEarthElemental = 113,
    eCreatureFireElemental = 114,
    eCreatureWaterElemental = 115,
    eCreatureGoldGolem = 116,
    eCreatureDiamondGolem = 117,
    // Armageddon's Blade introduced the Pixie and later creatures.
    eCreaturePixie = 118,
    eCreatureSprite = 119,
    eCreaturePsychicElemental = 120,
    eCreatureMagicElemental = 121,
    eCreatureIceElemental = 123,
    eCreatureMagmaElemental = 125,
    eCreatureStormElemental = 127,
    eCreatureEnergyElemental = 129,
    eCreatureFirebird = 130,
    eCreaturePhoenix = 131,
    eCreatureAzureDragon = 132,
    eCreatureCrystalDragon = 133,
    eCreatureFaerieDragon = 134,
    eCreatureRustDragon = 135,
    eCreatureEnchanter = 136,
    eCreatureSharpshooter = 137,
    eCreatureHalfling = 138,
    eCreaturePeasant = 139,
    eCreatureBoar = 140,
    eCreatureMummy = 141,
    eCreatureNomad = 142,
    eCreatureRogue = 143,
    eCreatureTroll = 144,
    kNumCreatureTypes = 145,
    eCreatureCatapult = 145,
    eCreatureBallista = 146,
    eCreatureFirstAidTent = 147,
    eCreatureAmmoCart = 148,
    // Only the four siege weapons have animation rows. The Arrow Tower
    // follows them in the creature traits and names.
    kNumSiegeWeaponTypes = 4,
    eCreatureArrowTower = 149,
    // The original random pools and campaign bitsets retain their 145
    // regular creatures. Expansion units follow the five siege entries.
    eCreatureSupremeArchangel = 150,
    eCreatureDiamondDragon, eCreatureLordOfThunder, eCreatureHellBaron,
    eCreatureBloodDragon, eCreatureDarknessDragon, eCreatureGhostBehemoth,
    eCreatureHellHydra, eCreatureSacredPhoenix, eCreatureGhost,
    eCreatureEmissaryOfWar, eCreatureEmissaryOfPeace, eCreatureEmissaryOfMana,
    eCreatureEmissaryOfLore, eCreatureFireMessenger, eCreatureEarthMessenger,
    eCreatureAirMessenger, eCreatureWaterMessenger, eCreatureGorynych,
    eCreatureWarZealot, eCreatureArcticSharpshooter, eCreatureLavaSharpshooter,
    eCreatureNightmare, eCreatureSantaGremlin,
    eCreatureCommanderAttacker = 174,
    eCreatureCommanderDefender = 183,
    eCreatureSylvanCentaur = 192,
    eCreatureSorceress, eCreatureWerewolf, eCreatureHellSteed, eCreatureDracolich,
    kNumCreatureAndSiegeWeaponTypes = eCreatureDracolich + 1,
    kNumRoECreatureTypes = eCreaturePixie
};

const i32 STACK_COUNT_ABBREVIATION_THRESHOLD = 10000;

// Pass these counts to GetArmyName or army::GetName when the text
// calls for a particular form regardless of the actual stack size.
const i32 CREATURE_NAME_SINGULAR = 1;
const i32 CREATURE_NAME_PLURAL = 2;

// TwCrPort.def draws the selection highlight over a creature portrait.
const i32 CREATURE_PORTRAIT_SELECTION_FRAME = 1;
// In both TwCrPort.def and cprsmall.def, Pikeman (creature 0) is frame 2.
const i32 CREATURE_PORTRAIT_FIRST_FRAME = 2;

// The middle frame on both icon strips represents a neutral score.
//
//   morale or luck   -3  -2  -1   0   1   2   3
//   icon frame        0   1   2   3   4   5   6
const i32 MORALE_LUCK_LIMIT = 3;
const i32 MORALE_LUCK_NEUTRAL_FRAME = MORALE_LUCK_LIMIT;

// Each positive point gives one chance in 24 to trigger its effect.
const i32 GOOD_MORALE_LUCK_ROLL = 24;

struct TSpellTraits {
    i32 m_karma;              // Negative for harmful spells, positive for beneficial spells.
    const char* m_sample;
    TSpellEffectID m_effect;
    u32 m_flags;
    const char* m_name;
    const char* m_abbreviated_name;
    i32 m_level;                // the dragons' magic-immunity gate
    TSpellSchool m_school;
    i32 m_manaCost[kNumMasteries + 1];
    i32 m_power_factor;
    i32 m_mastery_bonus[kNumMasteries + 1];
    // nine faction weights used by town::initialize_spells.
    i32 m_townGetsItChance[kNumTownTypes];
    i32 m_AI_value[kNumMasteries + 1];
    const char* m_description[kNumMasteries + 1];
};

// The built-in spell table supplies these flags before SPTRAITS.TXT loads.
enum ESpellTraitFlags {
    // The spell book filters on these two bits. Creature effects
    // have neither bit.
    SPELL_FLAG_COMBAT = 0x1,
    SPELL_FLAG_ADVENTURE = 0x2,
    // The caster's duration bonus applies only to lasting effects.
    SPELL_FLAG_DURATION = 0x4,
    // Creature effects bypass Anti-Magic.
    SPELL_FLAG_CREATURE_EFFECT = 0x8,
    SPELL_TARGET_ALWAYS_SINGLE = 0x10,
    SPELL_TARGET_MASS_AT_ADVANCED = 0x20,
    SPELL_TARGET_MASS_AT_EXPERT = 0x40,
    SPELL_TARGET_AREA = 0x80,
    SPELL_TARGET_OBSTACLE = 0x100,
    SPELL_FLAG_DAMAGE = 0x200,
    // Area previews also handle Berserk separately.
    SPELL_TARGET_MARK_AREA = SPELL_TARGET_AREA | SPELL_FLAG_DAMAGE,
    SPELL_FLAG_MIND = 0x400,
    // Spells a Master Genie can cast on allies.
    SPELL_FLAG_CALIPH_SPELL = 0x800,
    SPELL_FLAG_NOT_ON_SIEGE_WEAPON = 0x1000,
    SPELL_FLAG_DISABLED_BY_DEFAULT = 0x2000,
    // The AI casts these on allies without waiting for their turn.
    SPELL_FLAG_AI_CAST_AT_ONCE = 0x4000,
    // Quick combat casts DAMAGE_ONCE spells only in the opening round.
    SPELL_FLAG_AI_DAMAGE = 0x8000,
    SPELL_FLAG_AI_DAMAGE_ONCE = 0x10000,
    SPELL_FLAG_AI_MASS_DAMAGE = 0x20000,
    SPELL_FLAG_AI_ENCHANTMENT = 0x40000,
    SPELL_FLAG_AI_SUMMONING = 0x80000,
    SPELL_FLAG_AI_SPECIAL = 0x100000,
    SPELL_FLAG_AI_ANY_DAMAGE = SPELL_FLAG_AI_DAMAGE | SPELL_FLAG_AI_DAMAGE_ONCE
                               | SPELL_FLAG_AI_MASS_DAMAGE,
    SPELL_FLAG_AI_CLASS_MASK = SPELL_FLAG_AI_ANY_DAMAGE | SPELL_FLAG_AI_ENCHANTMENT
                               | SPELL_FLAG_AI_SUMMONING | SPELL_FLAG_AI_SPECIAL
};

extern const TSpellTraits (&akSpellTraits)[kNumSpellsAndCreatureEffects];

bool SpellTargetsASingleArmy(i32 spell, i32 sslevel);

// Magic terrain can change morale, luck and spell mastery.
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

// Magic Plains grant expert mastery in all schools. Four other terrains
// boost just their matching school.
inline TSpellSchool boostedSpellSchools(TSpecialTerrainType terrain)
{
    switch (terrain) {
    case MAGIC_TERRAIN_MAGIC_PLAINS:
        return eSchoolAll;
    case MAGIC_TERRAIN_LUCID_POOLS:
        return eSchoolWater;
    case MAGIC_TERRAIN_FIERY_FIELDS:
        return eSchoolFire;
    case MAGIC_TERRAIN_ROCKLANDS:
        return eSchoolEarth;
    case MAGIC_TERRAIN_MAGIC_CLOUDS:
        return eSchoolAir;
    case MAGIC_TERRAIN_INVALID:
    case MAGIC_TERRAIN_COAST:
    case MAGIC_TERRAIN_CURSED_GROUND:
    case MAGIC_TERRAIN_HOLY_GROUND:
    case MAGIC_TERRAIN_EVIL_FOG:
    case MAGIC_TERRAIN_CLOVER_FIELD:
        break;
    }
    return const_invalid_school;
}

struct TCreatureTypeTraits {
    TTownType townType;
    i32 level;
    const char* cSamplePrefix;
    const char* m_sprite_name;
    u32 attributes;
    const char* m_name;
    const char* m_plural_name;
    const char* special_ability;
    i32 cost[NUM_RESOURCES];
    i32 baseFightValue;
    i32 AI_value;
    i32 growthRate;
    // The CRTRAITS.TXT reader stores this value as a short.
    i16 horde_growth_rate;
    i32 hitPoints;
    i32 speed;
    i32 attackSkill;
    i32 defenseSkill;
    i32 damageLowBound;
    i32 damageHighBound;
    i32 numShots;
    // Creature spells and Phoenix rebirth each consume a charge.
    i32 m_numSpells;
    i32 wanderingLow;
    i32 wanderingHigh;
};

extern const TCreatureTypeTraits (&akCreatureTypeTraits)[kNumCreatureAndSiegeWeaponTypes];

// CreatureBackgroundNames: neutral first, then the nine town alignments.
// Index with alignment + 1 so neutral alignment -1 selects the first entry.
extern const char* CreatureBackgroundNames[kNumTownTypes + 1];

// No slot of an army: none is free, none is chosen, or the army's portrait
// is meant.
#define NO_ARMY_SLOT (-1)

class armyGroup {
public:
    enum { ARMY_GROUP_SLOT_COUNT = 7 };

    armyGroup();
    armyGroup(TCreatureType type, i32 amount);

    TCreatureType armies[ARMY_GROUP_SLOT_COUNT];
    i32 numTroops[ARMY_GROUP_SLOT_COUNT];
    void Initialize();
    void DamageGroup(float casualtyRate);
    i32 GetAlignments(u8 (*alignments)[kNumTownTypes + 1]) const;
    i32 get_AI_value() const;
    i32 get_creature_value() const;
    i32 get_creature_total() const;
    i32 get_creature_total(TCreatureType monType) const;
    bool IsMember(TCreatureType monType) const;
    i32 GetHomogeneityMoraleAdjust() const;
    i32 CanJoin(TCreatureType monType) const;
    bool HasAllUndead() const;
    bool HasSomeUndead() const;
    bool Merge(armyGroup* ag);
    bool Combine(i32 from, armyGroup& target, i32 to, bool incomingOrder = true);
    void merge_armies(armyGroup& source);
    void SplitArmy(i32 srcIndex, armyGroup* ag, i32 destIndex,
                   bool inSrcRestricted,
                   bool inDestRestricted);
    bool HasCreatures() const;
    TTerrainType GetNativeTerrain() const;
    i32 GetLuck(const class hero* ownerHero, const class town* ownerTown,
                const class hero* otherHero, const armyGroup* otherGroup,
                bool on_cursed_ground,
                bool apply_limits) const;
    i32 GetMorale(const class hero* ownerHero, const class town* ownerTown,
                  const class hero* otherHero, const armyGroup* otherGroup,
                  bool on_cursed_ground,
                  bool hasAngelicAlliance,
                  bool apply_limits) const;
    i32 GetArmyMorale(i32 index, const class hero* ownerHero,
                      const class town* ownerTown,
                      TSpecialTerrainType magicTerrain,
                      bool hasAngelicAlliance,
                      bool apply_limits) const;
    i32 GetArmyLuck(i32 index, const class hero* ownerHero,
                    const class town* ownerTown,
                    TSpecialTerrainType magicTerrain,
                    bool apply_limits) const;
    // Windows passes the full terrain type in place of a cursed-ground flag.
    std::string get_morale_description(TCreatureType creature, i32 morale,
                               const class hero* ownerHero,
                               const class town* ownerTown,
                               const class hero* other_hero,
                               const armyGroup* other_group,
                               TSpecialTerrainType magicTerrain,
                               bool hasAngelicAlliance) const;
    std::string get_luck_description(TCreatureType creature, i32 luck,
                             const class hero* our_hero,
                             const class town* our_town,
                             const class hero* enemy_hero,
                             const armyGroup* enemy_group,
                             TSpecialTerrainType magicTerrain) const;
    i32 save(TAbstractFile* outfile);
    i32 load(TAbstractFile* infile);
    // By default, join a matching stack or take the first empty slot.
    i32 Add(TCreatureType armyType, i32 newNumTroops, i32 newIndex = -1);
    void Dismiss(i32 whichIndex);
    void Swap(i32 srcIndex, armyGroup* destGroup, i32 destIndex);
    i32 GetNumArmies() const;
    static const char* GetArmySizeName(i32 howMany, i32 iNameSet);

    // The moves of the quick army management (armyshortcuts.h). None
    // makes or loses a creature: each result can also be reached with
    // the split window and dragging. Each returns whether the army
    // changed.
    //
    // Where a stack sent to another army lands.
    enum EStackLanding {
        // On the first stack of the same creature (one of more than one
        // creature if there is such a stack), else in the same slot when
        // it is empty, else in the first empty slot.
        LAND_ON_SAME_CREATURE = 0,
        // In the same slot when it is empty, else in the first empty
        // slot, else on the first stack of the same creature.
        LAND_IN_SAME_SLOT = 1
    };
    i32 GetFirstEmptySlot() const;
    // One creature of the stack into the first empty slot.
    bool SplitOffOne(i32 slot);
    // Half of the stack, rounded down, into the first empty slot.
    bool SplitInHalf(i32 slot);
    // Even out the stacks of this creature that hold more than one;
    // when they are already even, give the creature one more stack.
    bool SplitEvenly(i32 slot);
    // Every other stack of the creature joins this one.
    bool Combine(i32 slot);
    // The whole stack, or with keepLast all but one creature when it is
    // the army's only stack, to another army.
    bool MoveStack(i32 slot, armyGroup& destination, EStackLanding landing,
                   bool keepLast);
    // Every stack to another army, strongest first. With keepLast the
    // army keeps one creature of keepSlot's stack (of the weakest stack
    // when keepSlot is empty or NO_ARMY_SLOT). Stacks with no room stay.
    void MoveArmy(armyGroup& destination, EStackLanding landing,
                  bool keepLast, i32 keepSlot);
    // One creature into the first empty slot of another army.
    bool MoveOne(i32 slot, armyGroup& destination);
    // One creature onto the largest stack of its kind in another army,
    // else into the first empty slot.
    bool GiveOne(i32 slot, armyGroup& destination);
    // All but one creature of the stack into another army's slot, which
    // must be empty or hold the same creature.
    bool MoveAllButOne(i32 slot, armyGroup& destination, i32 destinationSlot);
    // Swap the two armies slot by slot.
    void SwapArmies(armyGroup& other);
    // Recruits join the largest stack of their kind, else the first
    // empty slot. Returns false, adding nothing, when there is no room.
    bool AddToLargestStack(TCreatureType creature, i32 count);

private:
    // count creatures of the stack to a slot, of this or of another army,
    // that is empty or holds the same creature. What rules keep with the
    // troops goes along (Era::Troops). incomingOrder as in Combine.
    bool MoveTroops(i32 slot, armyGroup& destination, i32 target, i32 count,
                    bool incomingOrder);
    i32 FindLanding(i32 slot, TCreatureType creature,
                    EStackLanding landing) const;
};

float get_spell_work_chance(SpellID spell, TCreatureType target_army_type,
                            const class hero* const casting_hero,
                            const class hero* const target_hero,
                            const class army* target_army = NULL, bool hostile = false);
i32 modify_spell_damage(i32 damage, SpellID spell, TCreatureType creature);

#endif
