#ifndef HOMM3_SPELL_TYPE_H
#define HOMM3_SPELL_TYPE_H

// The spell-id domain, shared by the spell, hero, army and window
// consumers. This header contains only the domain.

enum SpellID {
    // The default type_spell_choice constructor passes this sentinel to
    // type_enchant_data.
    eSpellNone = -1,
    eSpellSummonBoat = 0x0,
    eSpellScuttleBoat = 0x1,
    // IsInIdentifyRange indexes this row's mastery bonus and multiplies it by
    // spell power to derive the scouting radius.
    eSpellVisions = 0x2,
    // Each arm then charges `GetManaCost(<that id>, ...)`, so the traits row
    // and the id agree twice over.
    eSpellViewEarth = 0x3,
    eSpellDisguise = 0x4,
    eSpellViewAir = 0x5,
    eSpellQuicksand = 0xa,
    // Tower's moat with ComputeSpellDamage(11, ...) and builds each
    // moat hex out of the obstacle shape whose sprite is C09spF1.def -
    // i.e. the Tower's moat IS a minefield, which is what identifies
    // the spell. The id also sits one below eSpellEarthquake 0xe in the
    // battlefield-obstacle run this enum already anchors at that end.
    eSpellLandMine = 0xb,
    eSpellForceField = 0xc,
    eSpellFireWall = 0xd,
    // hero::Fly passes 6 to get_spell_level and indexes the
    // corresponding 0x88-byte traits row's per-mastery mana-cost band.
    eSpellFly = 0x6,
    // AI_AttemptMove's two path-mode helpers pass these ids, and its
    // town-portal arm independently charges spell 9's mana cost.
    eSpellWaterWalk = 0x7,
    // attempt_teleport passes 8 to all three spell helpers and indexes row
    // 8's per-mastery cast-count limit before the TeleportTo call.
    eSpellDimensionDoor = 0x8,
    eSpellTownPortal = 0x9,
    // Read by check_wall_archery_penalty out of hero::available_spells
    // - a hero who can bring the town wall down is modeled as taking no
    // wall archery penalty.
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
    // The pair sits immediately below FIRE_SHIELD.
    eSpellShield = 0x1b,
    eSpellAirShield = 0x1c,
    // compute_fire_shield_damage prices the shield's retaliation
    // through ModifySpellDamage under THIS id.
    eSpellFireShield = 0x1d,
    // The anti-magic family ai_combat's get_enchantment_value writes
    // off against a side that cannot cast.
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

    eSpellSacrifice = 0x28,
    eSpellBless = 0x29,
    eSpellCurse = 0x2a,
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
    // from the other side. The one consumer in this tree is
    // combatManager::SetNextArmy, where 0x36 is the FIRST of the four
    // spells the Armor of the Damned auto-casts - Slow, Curse,
    // Weakness, Misfortune.
    eSpellSlow = 0x36,
    eSpellSlayer = 0x37,
    eSpellTitansLightningBolt = 0x39,
    eSpellCounterstrike = 0x3a,
    eSpellBerserk = 0x3b,
    eSpellHypnotize = 0x3c,
    eSpellForgetfulness = 0x3d,
    eSpellBlind = 0x3e,
    eSpellTeleport = 0x3f,
    eSpellRemoveObstacle = 0x40,
    eSpellSummonFireElemental = 0x42,
    eSpellSummonEarthElemental = 0x43,
    eSpellSummonWaterElemental = 0x44,
    eSpellSummonAirElemental = 0x45,
    eSpellStone = 0x46,
    eSpellPoison = 0x47,
    eSpellMagicArrow = 0xf,
    eSpellImplosion = 0x12,
    eSpellHaste = 0x35,
    eSpellFrenzy = 0x38,
    eSpellClone = 0x41,
    eSpellBind = 0x48,
    eSpellDisease = 0x49,
    eSpellParalyze = 0x4a,
    eSpellAge = 0x4b,
    // The Lich shot's pseudo-spell row: army::range_attack reads
    // akSpellTraits[0x4c].m_sample/m_effect for the death-cloud
    // animation over the target hex. NH3API's eSpellDeathCloud at the
    // same value; the neighbours 0x4a/0x4b above and 0x4e below bracket
    // it.
    eSpellDeathCloud = 0x4c,
    eSpellDispelHelpful = 0x4e,
    // The Mighty Gorgon's pseudo-spell row: army::do_post_attack plays
    // akSpellTraits[0x4f].m_sample over its death stare, exactly as the
    // Rust Dragon plays row 0x50's below.
    eSpellDeathStare = 0x4f,
    eSpellAcidBreathDefense = 0x50,
    kNumSpellsAndCreatureEffects = eSpellAcidBreathDefense + 1,
    // Ten adventure spells from 0, sixty combat spells from 10, then the
    // creature effects.
    kNumSpells = 70,
    eSpellFirstAdventureSpell = eSpellSummonBoat,
    eSpellFirstCombatSpell = eSpellQuicksand,
    kNumAdventureSpells = eSpellFirstCombatSpell - eSpellFirstAdventureSpell,
    kNumCombatSpells = kNumSpells - eSpellFirstCombatSpell,
    kNumCreatureEffects = kNumSpellsAndCreatureEffects - kNumSpells
};

#endif
