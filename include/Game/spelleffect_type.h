#ifndef HOMM3_SPELLEFFECT_TYPE_H
#define HOMM3_SPELLEFFECT_TYPE_H

#include "va.h"

// Original global TSpellEffectID, Dreamcast NB11 enum record 0x1f15.
// TSpellTraits.m_effect (+0x08) references this record directly.
// Complete retains the Dreamcast ordinals 0..80 and int-wide storage, then
// inserts one row: akSpellEffectTraits (.rdata 0x641e08) has 83 rows, row 81
// is "c0acid.def"/"AcidBreath" and row 82 is "poof.def"/"Poof", and both
// combatManager::SpellEffect overloads (0x496840 and its hex twin) reject
// `effect >= 83`. kNumSpellEffects (DC 82) therefore counts 83 here.
enum TSpellEffectID {
    eSpellEffectNone = -1,
    eSpellEffectPrayer = 0,
    eSpellEffectLightning_Bolt = 1,
    eSpellEffectAirShield = 2,
    eSpellEffectBacklash = 3,
    eSpellEffectAnimateDead = 4,
    eSpellEffectAntiMagic = 5,
    eSpellEffectBlind = 6,
    eSpellEffectCounterstroke = 7,
    eSpellEffectDeathRipple = 8,
    eSpellEffectFireblast = 9,
    eSpellEffectDecay = 10,
    eSpellEffectFireShield = 11,
    eSpellEffectFirestorm = 12,
    eSpellEffectDisruptiveRay_Ray = 13,
    eSpellEffectDisruptiveRay_Burst = 14,
    eSpellEffectFear = 15,
    eSpellEffectMeteorShower = 16,
    eSpellEffectFrenzy = 17,
    eSpellEffectFortune = 18,
    eSpellEffectMuckAndMire = 19,
    eSpellEffectMirth = 20,
    eSpellEffectHypnotize = 21,
    eSpellEffectProtectionFromAir = 22,
    eSpellEffectProtectionFromWater = 23,
    eSpellEffectProtectionFromFire = 24,
    eSpellEffectPrecision = 25,
    eSpellEffectProtectionFromEarth = 26,
    eSpellEffectShield = 27,
    eSpellEffectSlayer = 28,
    eSpellEffectSacredBreath = 29,
    eSpellEffectSorrow = 30,
    eSpellEffectTailWind = 31,
    eSpellEffectForcefield_2 = 32,
    eSpellEffectForcefield_3 = 33,
    eSpellEffectRemoveObstacle = 34,
    eSpellEffectBerserk = 35,
    eSpellEffectBless = 36,
    eSpellEffectChainLightning_Bolt = 37,
    eSpellEffectChainLightning_Dust = 38,
    eSpellEffectCure = 39,
    eSpellEffectCurse = 40,
    eSpellEffectDispel = 41,
    eSpellEffectForgetfulness = 42,
    eSpellEffectFirewall_2 = 43,
    eSpellEffectFirewall_3 = 44,
    eSpellEffectFrostRing = 45,
    eSpellEffectIceRay_Burst = 46,
    eSpellEffectLandMine = 47,
    eSpellEffectMisfortune = 48,
    eSpellEffectLightning_Dust = 49,
    eSpellEffectResurrection = 50,
    eSpellEffectSacrifice_Slay = 51,
    eSpellEffectSacrifice_Resurrect = 52,
    eSpellEffectSpontaneousCombustion = 53,
    eSpellEffectToughSkin = 54,
    eSpellEffectQuicksand = 55,
    eSpellEffectWeakness = 56,
    eSpellEffectLandMineExplosion = 57,
    eSpellEffectDispelQuicksand = 58,
    eSpellEffectDispelLandMine = 59,
    eSpellEffectDispelForcefield_2 = 60,
    eSpellEffectDispelForcefield_3 = 61,
    eSpellEffectDispelFirewall_2 = 62,
    eSpellEffectDispelFirewall_3 = 63,
    eSpellEffectMagicBolt_Burst = 64,
    eSpellEffectFirewall_1 = 65,
    eSpellEffectDispelFirewall_1 = 66,
    eSpellEffectPoison = 67,
    eSpellEffectBind = 68,
    eSpellEffectDisease = 69,
    eSpellEffectParalyze = 70,
    eSpellEffectAge = 71,
    eSpellEffectDeathCloud = 72,
    eSpellEffectDeathBlow = 73,
    eSpellEffectDrainLife = 74,
    eSpellEffectMagicChannel_Suck = 75,
    eSpellEffectMagicChannel_Spew = 76,
    eSpellEffectMagicDrain = 77,
    eSpellEffectMagicResistance = 78,
    eSpellEffectRegenerate = 79,
    eSpellEffectDeathStare = 80,
    // Complete inserts row 81, "AcidBreath" (the name is the table's; no
    // native enumerator survives), and Poof moves to row 82 (see above).
    eSpellEffectAcidBreath = 81,
    eSpellEffectPoof = 82,
    kNumSpellEffects = 83,
};

// One spell-effect row, at .rdata 0x641e08 with a TWELVE-byte stride.
// Two retail bodies fix the layout between them and neither needs the
// other: LoadSpellEffect (0x5a92f0) forms `[12*effect + 0x641e08]` and
// hands +0 to ResourceManager::GetSprite, so +0 is a .def sprite name;
// PowEffect (0x468990) forms the same row and hands +4 to the
// Immersion helper at 0x4b69f0, so +4 is a force-feedback effect name.
// The remaining dword is unread by anything decoded here and stays a
// pad. The Dreamcast record is EIGHT bytes (m_name at 0), so the +4 Immersion slot is a
// retail insertion and its name is a bootstrap invention.
struct TSpellEffectTraits {
public:
    const char* m_name;  // +0x0, the .def sprite
    const char* m_immName;  // +0x4, the Immersion effect
    // +0x8: army::DrawToBuffer (0x43e140)
    // reads it as the pow overlay's placement word - bits 0..3 select
    // a TSpellEffectPlacement anchor mode over the stack and bit 8 is
    // the draw-alpha flag it hands to DrawSpellEffect.
    unsigned int m_flags;  // +0x8
};
SIZE(TSpellEffectTraits, 0xc);
extern const TSpellEffectTraits akSpellEffectTraits[kNumSpellEffects];

#endif
