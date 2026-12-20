#ifndef HOMM3_SPELL_TYPE_H
#define HOMM3_SPELL_TYPE_H

const int MAX_SPELL_LEVEL = 5;
const int MAX_SPELL_LEVEL_ON_CURSED_GROUND = 1;
const int MAX_SPELL_LEVEL_WITH_RECANTERS_CLOAK = 2;

// The combat panel and the stack window both show the last three active
// spells. In spellint.def, frame zero clears an unused slot.
#define ACTIVE_SPELL_ICON_COUNT 3
#define ACTIVE_SPELL_ICON_WIDTH 48
#define ACTIVE_SPELL_ICON_HEIGHT 36
#define ACTIVE_SPELL_EMPTY_FRAME 0
#define ACTIVE_SPELL_FIRST_FRAME 1

// The first ten rows of SPTRAITS.TXT are adventure spells, followed by
// sixty combat spells and the creature abilities. Some display names
// differ from these identifiers. Tail Wind appears as Haste and Muck
// and Mire as Slow.
//
// Evidence: Dreamcast SpellID (0x1b61) supplies the order and shared names.
// Windows changes row 57 and adds row 80. The sample and effect agree
// for the other 79 original rows. See docs/cleanup/enum-census.md.
enum SpellID {
    eSpellNone = -1,

    eSpellSummonBoat = 0x0,
    eSpellSkuttleBoat = 0x1,
    eSpellIdentify = 0x2,
    eSpellViewEarth = 0x3,
    eSpellDisguise = 0x4,
    eSpellViewAir = 0x5,
    eSpellFlight = 0x6,
    eSpellWaterWalk = 0x7,
    eSpellDimensionWalk = 0x8,
    eSpellPortal = 0x9,

    eSpellQuicksand = 0xa,
    eSpellLandMine = 0xb,
    eSpellStoneWall = 0xc,
    eSpellFireWall = 0xd,
    eSpellEarthquake = 0xe,
    eSpellMagicBolt = 0xf,
    eSpellIceRay = 0x10,
    eSpellLightningBolt = 0x11,
    eSpellDecay = 0x12,
    eSpellChainLightning = 0x13,
    eSpellFrostRing = 0x14,
    eSpellSpontaneousCombustion = 0x15,
    eSpellFireblast = 0x16,
    eSpellMeteorShower = 0x17,
    eSpellDeathRipple = 0x18,
    eSpellSacredBreath = 0x19,
    eSpellFirestorm = 0x1a,
    eSpellShield = 0x1b,
    eSpellAirShield = 0x1c,
    eSpellFireShield = 0x1d,
    eSpellProtectionFromAir = 0x1e,
    eSpellProtectionFromFire = 0x1f,
    eSpellProtectionFromWater = 0x20,
    eSpellProtectionFromEarth = 0x21,
    eSpellAntiMagic = 0x22,
    eSpellDispel = 0x23,
    eSpellBacklash = 0x24,
    eSpellCure = 0x25,
    eSpellResurrection = 0x26,
    eSpellAnimateDead = 0x27,
    eSpellSacrifice = 0x28,
    eSpellBless = 0x29,
    eSpellCurse = 0x2a,
    eSpellBloodLust = 0x2b,
    eSpellPrecision = 0x2c,
    eSpellWeakness = 0x2d,
    eSpellToughSkin = 0x2e,
    eSpellDisruptiveRay = 0x2f,
    eSpellPrayer = 0x30,
    eSpellMirth = 0x31,
    eSpellSorrow = 0x32,
    eSpellFortune = 0x33,
    eSpellMisfortune = 0x34,
    eSpellTailWind = 0x35,
    eSpellMuckAndMire = 0x36,
    eSpellSlayer = 0x37,
    eSpellFrenzy = 0x38,
    // Titan's Thunder grants this spell. The Dreamcast row was Fear.
    eSpellTitansLightningBolt = 0x39,
    eSpellCounterstroke = 0x3a,
    eSpellBerserk = 0x3b,
    eSpellHypnotize = 0x3c,
    eSpellForgetfulness = 0x3d,
    eSpellBlind = 0x3e,
    eSpellTeleport = 0x3f,
    eSpellRemoveObstacle = 0x40,
    eSpellClone = 0x41,
    eSpellSummonFireElemental = 0x42,
    eSpellSummonEarthElemental = 0x43,
    eSpellSummonWaterElemental = 0x44,
    eSpellSummonAirElemental = 0x45,
    kNumSpells = 70,

    eSpellStoneGaze = 0x46,
    eSpellPoison = 0x47,
    eSpellBind = 0x48,
    eSpellDisease = 0x49,
    eSpellParalyze = 0x4a,
    eSpellAge = 0x4b,
    eSpellDeathCloud = 0x4c,
    eSpellThunderBolt = 0x4d,
    eSpellDispelHelpful = 0x4e,
    eSpellDeathStare = 0x4f,
    // A Rust Dragon can reduce its target's defense with this attack.
    //
    // Evidence: check_special_attack at 0x440500 applies the row 80
    // defense penalty. Dreamcast's SpellID ends at eSpellDeathStare and
    // NH3API calls this row SPELL_ACID_BREATH; Defense is our word.
    eSpellAcidBreathDefense = 0x50,
    kNumSpellsAndCreatureEffects = eSpellAcidBreathDefense + 1,
    eSpellFirstAdventureSpell = eSpellSummonBoat,
    eSpellFirstCombatSpell = eSpellQuicksand,
    kNumAdventureSpells = eSpellFirstCombatSpell - eSpellFirstAdventureSpell,
    kNumCombatSpells = kNumSpells - eSpellFirstCombatSpell,
    kNumCreatureEffects = kNumSpellsAndCreatureEffects - kNumSpells
};

#endif  /* HOMM3_SPELL_TYPE_H */
