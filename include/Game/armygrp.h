#ifndef HOMM3_ARMYGRP_H
#define HOMM3_ARMYGRP_H

#include "abstractfile.h"
#include "artifact_type.h"
#include "creature_flags.h"
#include "spellschool.h"
#include "spelleffect_type.h"
#include "spell_type.h"
#include "struct.h"
#include "terrain_type.h"

// The seven primary resources (wood .. gold), the width of every cost
// row; town.h's EGameResource names the columns.
enum EGameResourceCount {
    NUM_RESOURCES = 7
};

namespace std {
template<class T> class allocator;
template<class E> struct char_traits;
template<class E, class Tr, class A> class basic_string;
}

// Creature IDs shared by the game and the editor's serialized stacks.
// - NH3API's creature name otherwise, with Complete's identity deciding.
enum TCreatureType {
    eCreatureNone = -1,
    // Complete's editor table stores these fourteen choices as -2..-15.
    // Its crgenerc.txt rows are base/upgraded pairs for levels 1..7, also
    // consumed by TIndeterminateGeneratorTraits.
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
    eCreatureGriffin = 0x4,
    eCreatureRoyalGriffin = 0x5,
    // The four base elementals.
    eCreatureAirElemental = 0x70,
    eCreatureEarthElemental = 0x71,
    eCreatureFireElemental = 0x72,
    eCreatureWaterElemental = 0x73,
    eCreatureHalfling = 0x8a,
    eCreatureMinotaur = 0x4e,
    eCreatureMinotaurKing = 0x4f,
    eCreatureDevil = 0x36,
    eCreatureArchDevil = 0x37,
    // Complete CastSpell's post-cast mana-channel walk compares every
    // opposing stack against 0x2b before returning one fifth of the mana
    // cost to the opposing hero.
    eCreatureFamiliar = 0x2b,
    eCreatureCavalier = 0xa,
    eCreatureChampion = 0xb,
    eCreatureAngel = 0xc,
    eCreatureArchangel = 0xd,
    eCreatureBoneDragon = 0x44,
    eCreatureGhostDragon = 0x45,
    eCreatureStoneGolem = 0x20,
    eCreatureIronGolem = 0x21,
    eCreatureGoldGolem = 0x74,
    eCreatureDiamondGolem = 0x75,
    eCreatureIceElemental = 0x7b,
    eCreatureMagmaElemental = 0x7d,
    eCreatureStormElemental = 0x7f,
    eCreatureEnergyElemental = 0x81,
    // NH3API-lineage names for the Complete-numbering ids the AI and
    // spell-work code compare.
    eCreatureStoneGargoyle = 0x1e,
    eCreatureObsidianGargoyle = 0x1f,
    eCreatureTroglodyte = 0x46,
    eCreatureInfernalTroglodyte = 0x47,
    // The one creature with an innate Fire Shield: army::
    // get_fire_shield_strength and combatManager::
    // compute_fire_shield_damage both accept it in place of a live
    // fireShieldRounds counter.
    eCreatureEfreetSultan = 0x35,
    eCreatureMasterGenie = 0x25,
    eCreatureOgreMage = 0x5b,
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
    // Creature-bank table owners.
    eCreatureCyclops = 94,
    eCreatureImp = 42,
    eCreatureNagaSentinel = 38,
    eCreatureDragonFly = 105,
    eCreatureVampire = 62,
    eCreatureWyvern = 108,
    eCreatureMummy = 0x8d,
    eCreatureFaerieDragon = 0x86,
    eCreatureRogue = 0x8f,
    eCreatureCatapult = 0x91,
    // The creature types before the war machines, 145 in Complete. It sizes
    // the AI's creature value tables and the campaign crossover creature
    // mask (NH3API MAX_CREATURES).
    kNumCreatureTypes = eCreatureCatapult,
    eCreatureBallista = 0x92,
    eCreatureFirstAidTent = 0x93,
    eCreatureAmmoCart = 0x94,
    eCreatureArrowTower = 0x95,
    // The four shooters combatManager::ShotIsThroughWall lets past its
    // wall gate alongside the Arrow Tower: the compare chain tests 0x22,
    // 0x23, 0x88, 0x89, 0x95 in that order and answers "no wall between
    // us" for each. That set is exactly HoMM3's no-obstacle-penalty
    // shooters - Mage/Arch Mage and Enchanter/Sharpshooter. Halfling 0x8a,
    // leaving 0x88/0x89 exactly where Enchanter/Sharpshooter sit in it.
    // Gelu's specialty upgrades Wood Elves (0x12) to Sharpshooters.
    eCreatureWoodElf = 0x12,
    eCreatureMage = 0x22,
    eCreatureArchMage = 0x23,
    eCreatureEnchanter = 0x88,
    eCreatureSharpshooter = 0x89,
    // That body strikes ids out of its roll domain with PUSHED
    // IMMEDIATES. 0x84..0x89 is the six Armageddon's Blade neutral
    // specials - the same block this header already runs "Azure Dragon
    // 0x84 / Crystal Dragon 0x85 ... Halfling 0x8a" through. 0x76..0x83,
    // with 0x7a/0x7c/0x7e/0x80 skipped, is every Conflux-exclusive
    // creature: the upgrade half of each elemental pair plus the two
    // Phoenix rungs. The four BASE elementals are deliberately absent
    // from that set - they are generic neutrals and GetRandomMonster
    // leaves them in the domain. Existing neighbours
    // 0x7b/0x7d/0x7f/0x81/0x86/0x88/0x89/0x8a bracket the new values with
    // no slack. MAGIC_ELEMENTAL 0x79, AZURE_DRAGON 0x84 and
    // CRYSTAL_DRAGON 0x85 are NOT repeated here - get_spell_work_chance's
    // immunity switch already carries all three below.
    eCreaturePixie = 0x76,
    eCreatureSprite = 0x77,
    eCreaturePsychicElemental = 0x78,
    eCreatureFirebird = 0x82,
    eCreaturePhoenix = 0x83,
    eCreatureRustDragon = 0x87,
    // hero::GetManaCost crosses two pairs: 0x14/0x15 in the ENEMY group
    // add 2 to the cost, 0x22/0x23 in the caster's own group take 2
    // off. The second pair is the Mage/Arch Mage above - HoMM3's
    // spell-cost reducers - so the first is the pair that RAISES enemy
    // spell cost, Pegasus/Silver Pegasus, and 0x14/0x15 is exactly
    // where the Rampart dwelling order puts them (after Wood Elf/Grand
    // Elf 0x12/0x13, before Dendroid Guard 0x16).
    eCreaturePegasus = 0x14,
    eCreatureSilverPegasus = 0x15,
    // hero::GetNecromancyCreature returns exactly these four off the
    // Necromancy mastery byte, in this order - HoMM3's Necropolis
    // undead ladder, and the Cloak of the Undead King's own
    // basic/advanced/expert upgrades.
    eCreatureSkeleton = 0x38,
    eCreatureWalkingDead = 0x3a,
    eCreatureWight = 0x3c,
    eCreatureLich = 0x40,
    // get_spell_work_chance's per-creature immunity switch (0x44a9xx):
    // the magic-resistant dwarves/Crystal Dragon, the level-gated
    // dragons, and the spell-immune Magic Elemental.
    eCreatureDwarf = 0x10,
    eCreatureBattleDwarf = 0x11,
    eCreatureGreenDragon = 0x1a,
    eCreatureGoldDragon = 0x1b,
    eCreatureRedDragon = 0x52,
    eCreatureBlackDragon = 0x53,
    eCreatureMagicElemental = 0x79,
    eCreatureAzureDragon = 0x84,
    eCreatureCrystalDragon = 0x85,
    eCreatureNomad = 0x8e,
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
    // The war machines that follow kNumCreatureTypes, and the creature
    // ids through the Ammo Cart.
    kNumSiegeWeaponTypes = 4,
    kNumCreatureAndSiegeWeaponTypes = kNumCreatureTypes + kNumSiegeWeaponTypes,
    // The creature types Restoration of Erathia offers: the ids before the
    // Pixie, Armageddon's Blade's first.
    kNumRoECreatureTypes = eCreaturePixie
};

// The spell-traits record.
struct TSpellTraits {
    int m_karma;              // <= 0 short-circuits to certain-work

    const char* m_sample;
    TSpellEffectID m_effect;  // int-wide enum
    unsigned long m_flags;    // bit 10 gates one immunity family; bit
                              // 12 blocks the spell against siege
                              // weapons
    // SetShrineHelpText passes it as the string argument to the central
    // shrine format after indexing this 136-byte row.
    const char* m_name;
    const char* m_abbreviated_name;
    int m_level;                // the dragons' magic-immunity gate
    TSpellSchool m_school;
    int m_manaCost[4];
    // Spell-power multiplier (NH3API m_power_factor): multiplied by the
    // caster's power in get_resurrection_value, get_mass_damage_value
    // and ai_tactical's get_damage_spell_value.
    long m_power_factor;
    // Per-mastery flat bonus row (NH3API m_mastery_bonus):
    // get_damage_spell_value adds.
    int m_mastery_bonus[4];
    // nine faction weights used by town::initialize_spells.
    int m_townGetsItChance[9];
    int m_AI_value[4];
    // Complete's four per-mastery descriptions.
    const char* m_description[4];
};

// TSpellTraits::m_flags bits: one enum for the one field. It sits beside
// the record, not in spelldefs.h, so that every reader of akSpellTraits
// sees it. Names are behavior-derived.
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
    SPELL_TARGET_MARK_AREA = SPELL_TARGET_AREA | SPELL_FLAG_DAMAGE,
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
    // type_spellvalue::get_raw_spell_value picks one valuation per class, and
    // type_AI_combat_data::cast_spell picks the quick-combat cast (it has no
    // arm for SPECIAL). DAMAGE_ONCE is a damage spell counted for one cast
    // only: quick combat casts it in the opening round.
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
// akCreatureTypeTraits.
extern const TSpellTraits (&akSpellTraits)[81];

bool SpellTargetsASingleArmy(int spell, int sslevel);

// The special-ground MODE GetArmyMorale/GetArmyLuck dispatch on (the
// dword param with sentinels 2..5): cursed ground zeroes the stat, holy
// ground/evil fog swing morale by town alignment, the clover field
// lifts neutral-town luck.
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

struct TCreatureTypeTraits {
    int townType;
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
    short horde_growth_rate;
    // NH3API widens that field, so its int32 facade is not used here.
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

// TCreatureTypeTraits::attributes holds creature_flags.h's creatureFlags.

// The artifact ids (artifact.h) as the IsWieldingArtifact gates surface
// them. 0x54 zeroes POSITIVE morale; 0x55 zeroes luck for BOTH sides
// when either hero wields it. The rest are get_spell_work_chance's
// immunity gates: the eight pendants block exactly their lore spells,
// the Badge blocks the mind family, the Sphere of Permanence blocks
// Dispel, the Orb of Vulnerability makes work certain, and 0x86 - Power
// of the Dragon Father - blocks level<=4 spells.

// The traits table is reached through a stored pointer (reference
// global). NH3API names it akCreatureTypeTraits (a const reference to
// the 150-entry array).
extern const TCreatureTypeTraits (&akCreatureTypeTraits)[150];

// CreatureBackgroundNames: neutral first, then the nine town alignments.
// Index with alignment + 1 so neutral alignment -1 selects the first entry.
extern const char* CreatureBackgroundNames[10];

// GetArmySizeName's name table, gArmySizeNames (text.h; BSS,
// runtime-filled from game text).

// GetMorale's two town-building tests are bitNumber[5] and bitNumber[22],
// spelled `built & bitNumber[TAVERN_ID]` and `active &
// bitNumber[EXTRA_1_ID]` off town.h's own table - the Tavern and, for a
// Castle, the Brotherhood of the Sword.

// GetAlignments reads one game field, game::m_gameVersion.

class armyGroup {
public:
    enum { ARMY_GROUP_SLOT_COUNT = 7 };

    armyGroup();
    armyGroup(TCreatureType type, int amount);

    TCreatureType armies[ARMY_GROUP_SLOT_COUNT];
    int numTroops[ARMY_GROUP_SLOT_COUNT];
    void Initialize();
    void DamageGroup(float casualtyRate);
    int GetAlignments(unsigned char* alignments) const;
    long get_AI_value() const;
    int get_creature_total() const;
    int get_creature_total(TCreatureType monType) const;
    bool IsMember(TCreatureType monType) const;
    int GetHomogeneityMoraleAdjust() const;
    int CanJoin(int monType) const;
    bool HasAllUndead() const;
    bool HasSomeUndead() const;
    bool Merge(armyGroup* ag);
    void merge_armies(armyGroup& source);
    void SplitArmy(int srcIndex, armyGroup* ag, int destIndex,
                   bool inSrcRestricted,
                   bool inDestRestricted);
    bool HasCreatures() const;
    TTerrainType GetNativeTerrain() const;
    // Complete's added grouping byte is independent of those two flags.
    int GetLuck(const class hero* ownerHero, const class town* ownerTown,
                const class hero* otherHero, const armyGroup* otherGroup,
                bool on_cursed_ground,
                bool apply_limits) const;
    int GetMorale(const class hero* ownerHero, const class town* ownerTown,
                  const class hero* otherHero, const armyGroup* otherGroup,
                  bool on_cursed_ground,
                  unsigned char groupAlignments,
                  bool apply_limits) const;
    int GetArmyMorale(int index, const class hero* ownerHero,
                      const class town* ownerTown, int mode,
                      unsigned char groupAlignments,
                      bool apply_limits) const;
    int GetArmyLuck(int index, const class hero* ownerHero,
                    const class town* ownerTown, int mode,
                    bool apply_limits) const;
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        get_morale_description(TCreatureType creature, int morale,
                               const class hero* ownerHero,
                               const class town* ownerTown,
                               const class hero* otherHero,
                               const armyGroup* otherGroup,
                               int magicTerrain,
                               unsigned char groupAlignments) const;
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

float get_spell_work_chance(SpellID spell, TCreatureType target_army_type,
                            const class hero* const casting_hero,
                            const class hero* const target_hero);
long modify_spell_damage(long damage, SpellID spell, TCreatureType creature);

#endif
