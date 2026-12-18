#ifndef HOMM3_SPELL_TYPE_H
#define HOMM3_SPELL_TYPE_H

// The spell-id domain, shared by the spell, hero, army and window
// consumers. This header contains only the domain.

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
// The type is Dreamcast's and Loki's SpellID (`W4SpellID@@`, `7SpellID`).
enum SpellID {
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
    eSpellThunderBolt = 0x4d,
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

#endif  /* HOMM3_SPELL_TYPE_H */
