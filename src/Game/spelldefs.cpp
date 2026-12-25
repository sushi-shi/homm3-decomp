#include "va.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "spelldefs.h"

#include "resource.h"
#include "resourcemanager.h"
#include "spelleffect_flags.h"
#include "textresource.h"

// Each row starts with karma, sound, effect and flags. The rest starts
// at zero until the loader reads SPTRAITS.TXT.
//
// Evidence: Loki exports akSpellTraits at 0x84206a0. Only InitializeSpellTraits
// at 0x817c57a and the public reference use the private array at 0x841dd60.
DATA(0x00685450)
TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects] = {
    { 0, "SummBoat.wav", eSpellEffectNone, SPELL_FLAG_ADVENTURE | SPELL_FLAG_AI_SPECIAL },
    { 0, "ScutBoat.wav", eSpellEffectNone, SPELL_FLAG_ADVENTURE },
    { 0, "Visions.wav", eSpellEffectNone, SPELL_FLAG_ADVENTURE },
    { 0, NULL, eSpellEffectNone, SPELL_FLAG_ADVENTURE },
    { 0, "Disguise.wav", eSpellEffectNone, SPELL_FLAG_ADVENTURE },
    { 0, NULL, eSpellEffectNone, SPELL_FLAG_ADVENTURE },
    { 0, "FlySpell.wav", eSpellEffectNone, SPELL_FLAG_ADVENTURE | SPELL_FLAG_AI_SPECIAL },
    { 0, "WatrWalk.wav", eSpellEffectNone, SPELL_FLAG_ADVENTURE | SPELL_FLAG_AI_SPECIAL },
    { 0, "Telptout.wav", eSpellEffectNone, SPELL_FLAG_ADVENTURE | SPELL_FLAG_AI_SPECIAL },
    { 0, "Telptout.wav", eSpellEffectNone, SPELL_FLAG_ADVENTURE | SPELL_FLAG_AI_SPECIAL },
    { 0, NULL, eSpellEffectQuicksand, SPELL_FLAG_COMBAT | SPELL_TARGET_AREA },
    { 0, NULL, eSpellEffectLandMine, SPELL_FLAG_COMBAT | SPELL_TARGET_AREA },
    { 0, "Forcefld.wav", eSpellEffectNone, SPELL_FLAG_COMBAT | SPELL_TARGET_AREA },
    { 0, "Firewall.wav", eSpellEffectFirewall_1, SPELL_FLAG_COMBAT | SPELL_TARGET_AREA },
    { 0, "Erthquak.wav", eSpellEffectNone, SPELL_FLAG_COMBAT | SPELL_FLAG_AI_SPECIAL },
    { -1, "MagicBlt.wav", eSpellEffectMagicBolt_Burst,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_DAMAGE
        | SPELL_FLAG_AI_DAMAGE },
    { -1, "IceRay.wav", eSpellEffectIceRay_Burst,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_DAMAGE
        | SPELL_FLAG_AI_DAMAGE },
    { -1, "LightBlt.wav", eSpellEffectLightning_Dust,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_DAMAGE
        | SPELL_FLAG_AI_DAMAGE },
    { -1, "Decay.wav", eSpellEffectDecay,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_DAMAGE
        | SPELL_FLAG_NOT_ON_SIEGE_WEAPON | SPELL_FLAG_AI_DAMAGE },
    { 0, "Chainlte.wav", eSpellEffectChainLightning_Dust,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_DAMAGE
        | SPELL_FLAG_AI_DAMAGE_ONCE },
    { 0, "Frosting.wav", eSpellEffectFrostRing,
        SPELL_FLAG_COMBAT | SPELL_TARGET_AREA | SPELL_FLAG_DAMAGE | SPELL_FLAG_AI_DAMAGE },
    { 0, "Spontcomb.wav", eSpellEffectSpontaneousCombustion,
        SPELL_FLAG_COMBAT | SPELL_TARGET_AREA | SPELL_FLAG_DAMAGE | SPELL_FLAG_AI_DAMAGE },
    { 0, "Fireblst.wav", eSpellEffectFireblast,
        SPELL_FLAG_COMBAT | SPELL_TARGET_AREA | SPELL_FLAG_DAMAGE
        | SPELL_FLAG_AI_DAMAGE_ONCE },
    { 0, "Meteor.wav", eSpellEffectMeteorShower,
        SPELL_FLAG_COMBAT | SPELL_TARGET_AREA | SPELL_FLAG_DAMAGE | SPELL_FLAG_AI_DAMAGE },
    { 0, "Deathrip.wav", eSpellEffectDeathRipple,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DAMAGE | SPELL_FLAG_NOT_ON_SIEGE_WEAPON
        | SPELL_FLAG_AI_MASS_DAMAGE },
    { 0, "Sacbreth.wav", eSpellEffectSacredBreath,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DAMAGE | SPELL_FLAG_AI_MASS_DAMAGE },
    { 0, "Firestrm.wav", eSpellEffectFirestorm,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DAMAGE | SPELL_FLAG_AI_MASS_DAMAGE },
    { 1, "Shield.wav", eSpellEffectShield,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_CAST_AT_ONCE | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Airsheld.wav", eSpellEffectAirShield,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_CAST_AT_ONCE | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Fireshld.wav", eSpellEffectFireShield,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_CAST_AT_ONCE | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Protecta.wav", eSpellEffectProtectionFromAir,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_CAST_AT_ONCE | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Protectf.wav", eSpellEffectProtectionFromFire,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_CAST_AT_ONCE | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Protectw.wav", eSpellEffectProtectionFromWater,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_CAST_AT_ONCE | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Protecte.wav", eSpellEffectProtectionFromEarth,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_CAST_AT_ONCE | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Antimagk.wav", eSpellEffectAntiMagic,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_CAST_AT_ONCE | SPELL_FLAG_AI_ENCHANTMENT },
    { 0, "Dispell.wav", eSpellEffectDispel,
        SPELL_FLAG_COMBAT | SPELL_TARGET_MASS_AT_EXPERT | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Backlash.wav", eSpellEffectBacklash,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_CAST_AT_ONCE | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Cure.wav", eSpellEffectCure,
        SPELL_FLAG_COMBAT | SPELL_TARGET_MASS_AT_EXPERT | SPELL_FLAG_CALIPH_SPELL
        | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Resurect.wav", eSpellEffectResurrection,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_NOT_ON_SIEGE_WEAPON
        | SPELL_FLAG_AI_SUMMONING },
    { 1, "Animdead.wav", eSpellEffectAnimateDead,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_NOT_ON_SIEGE_WEAPON
        | SPELL_FLAG_AI_SUMMONING },
    { 1, "Sacrif1.wav", eSpellEffectSacrifice_Resurrect,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_NOT_ON_SIEGE_WEAPON },
    { 1, "Bless.wav", eSpellEffectBless,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_ENCHANTMENT },
    { -1, "Curse", eSpellEffectCurse,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "BloodLus.wav", eSpellEffectNone,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_NOT_ON_SIEGE_WEAPON
        | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Precison.wav", eSpellEffectPrecision,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_ENCHANTMENT },
    { -1, "Weakness.wav", eSpellEffectWeakness,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Tuffskin.wav", eSpellEffectToughSkin,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_CAST_AT_ONCE | SPELL_FLAG_AI_ENCHANTMENT },
    { -1, "Disruptr.wav", eSpellEffectDisruptiveRay_Burst,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Prayer.wav", eSpellEffectPrayer,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Mirth.wav", eSpellEffectMirth,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_MIND | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_ENCHANTMENT },
    { -1, "Sorrow.wav", eSpellEffectSorrow,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_MIND | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Fortune.wav", eSpellEffectFortune,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_ENCHANTMENT },
    { -1, "Misfort.wav", eSpellEffectMisfortune,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Tailwind.wav", eSpellEffectTailWind,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_NOT_ON_SIEGE_WEAPON
        | SPELL_FLAG_AI_ENCHANTMENT },
    { -1, "Muckmire.wav", eSpellEffectMuckAndMire,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_NOT_ON_SIEGE_WEAPON | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Slayer.wav", eSpellEffectSlayer,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "Frenzy.wav", eSpellEffectFrenzy,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_MIND | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_AI_ENCHANTMENT },
    { -1, "LightBlt.wav", eSpellEffectLightning_Dust,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_DAMAGE
        | SPELL_FLAG_DISABLED_BY_DEFAULT | SPELL_FLAG_AI_DAMAGE | SPELL_FLAG_AI_SPECIAL },
    { 1, "Cntrstrk.wav", eSpellEffectCounterstroke,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_EXPERT
        | SPELL_FLAG_CALIPH_SPELL | SPELL_FLAG_NOT_ON_SIEGE_WEAPON
        | SPELL_FLAG_AI_CAST_AT_ONCE | SPELL_FLAG_AI_ENCHANTMENT },
    { -1, "Berserk.wav", eSpellEffectBerserk,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_AREA | SPELL_FLAG_MIND
        | SPELL_FLAG_NOT_ON_SIEGE_WEAPON | SPELL_FLAG_AI_ENCHANTMENT },
    { -1, "Hypnotiz.wav", eSpellEffectHypnotize,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_MIND | SPELL_FLAG_NOT_ON_SIEGE_WEAPON | SPELL_FLAG_AI_SUMMONING },
    // Retail bug: Advanced Forgetfulness hits every enemy, as Expert does.
    // Its description says that it hits the selected enemy only.
    { -1, "Forget.wav", eSpellEffectForgetfulness,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_MASS_AT_ADVANCED
        | SPELL_FLAG_MIND | SPELL_FLAG_NOT_ON_SIEGE_WEAPON },
    { -1, "Blind.wav", eSpellEffectBlind,
        SPELL_FLAG_COMBAT | SPELL_FLAG_DURATION | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_MIND | SPELL_FLAG_NOT_ON_SIEGE_WEAPON | SPELL_FLAG_AI_ENCHANTMENT },
    { 1, "TelptOut.wav", eSpellEffectNone,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_NOT_ON_SIEGE_WEAPON
        | SPELL_FLAG_AI_ENCHANTMENT },
    { 0, "Removeob.wav", eSpellEffectRemoveObstacle,
        SPELL_FLAG_COMBAT | SPELL_TARGET_OBSTACLE },
    { 1, "Clone.wav", eSpellEffectNone,
        SPELL_FLAG_COMBAT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_NOT_ON_SIEGE_WEAPON
        | SPELL_FLAG_AI_ENCHANTMENT },
    { 0, "SumnElm.wav", eSpellEffectNone, SPELL_FLAG_COMBAT | SPELL_FLAG_AI_SUMMONING },
    { 0, "SumnElm.wav", eSpellEffectNone, SPELL_FLAG_COMBAT | SPELL_FLAG_AI_SUMMONING },
    { 0, "SumnElm.wav", eSpellEffectNone, SPELL_FLAG_COMBAT | SPELL_FLAG_AI_SUMMONING },
    { 0, "SumnElm.wav", eSpellEffectNone, SPELL_FLAG_COMBAT | SPELL_FLAG_AI_SUMMONING },
    { -1, "Paralyze.wav", eSpellEffectNone,
        SPELL_FLAG_DURATION | SPELL_FLAG_CREATURE_EFFECT | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_NOT_ON_SIEGE_WEAPON },
    { -1, "Poison.wav", eSpellEffectPoison,
        SPELL_FLAG_DURATION | SPELL_FLAG_CREATURE_EFFECT | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_NOT_ON_SIEGE_WEAPON },
    { -1, "Bind.wav", eSpellEffectBind,
        SPELL_FLAG_CREATURE_EFFECT | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_NOT_ON_SIEGE_WEAPON },
    { -1, "Disease.wav", eSpellEffectDisease,
        SPELL_FLAG_DURATION | SPELL_FLAG_CREATURE_EFFECT | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_NOT_ON_SIEGE_WEAPON },
    { -1, "Paralyze.wav", eSpellEffectParalyze,
        SPELL_FLAG_DURATION | SPELL_FLAG_CREATURE_EFFECT | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_NOT_ON_SIEGE_WEAPON },
    { -1, "Age.wav", eSpellEffectAge,
        SPELL_FLAG_DURATION | SPELL_FLAG_CREATURE_EFFECT | SPELL_TARGET_ALWAYS_SINGLE
        | SPELL_FLAG_NOT_ON_SIEGE_WEAPON },
    { 0, "Deathcld.wav", eSpellEffectDeathCloud,
        SPELL_FLAG_CREATURE_EFFECT | SPELL_TARGET_ALWAYS_SINGLE },
    { -1, "LightBlt.wav", eSpellEffectLightning_Dust,
        SPELL_FLAG_CREATURE_EFFECT | SPELL_TARGET_ALWAYS_SINGLE | SPELL_FLAG_DAMAGE },
    { -1, "Dispell.wav", eSpellEffectDispel,
        SPELL_FLAG_CREATURE_EFFECT | SPELL_TARGET_ALWAYS_SINGLE },
    { -1, "Deathstr.wav", eSpellEffectDeathStare,
        SPELL_FLAG_CREATURE_EFFECT | SPELL_TARGET_ALWAYS_SINGLE },
    { -1, "Acid.wav", eSpellEffectAcidBreath,
        SPELL_FLAG_CREATURE_EFFECT | SPELL_TARGET_ALWAYS_SINGLE },
};

DATA(0x00687f58) const TSpellTraits (&akSpellTraits)[kNumSpellsAndCreatureEffects] = g_spellTraitsImp;

// The combat code reads these sprites, Immersion effects and placement flags.
//
// Both editors retain this table even though they omit spells.cpp.
// Placing it after the spell traits gives the observed string order in
// all three images. The table starts at 0x641e08 in the game, 0x48b130
// in the campaign editor and 0x542890 in the map editor.
DATA(0x00641e08) const TSpellEffectTraits akSpellEffectTraits[kNumSpellEffects] = {
    { "C10spW.def", "Prayer", SPELL_EFFECT_PLACE_BOTTOM | SPELL_EFFECT_ALPHA_BLEND },
    { "C11spA0.def", "Lightning_Bolt", SPELL_EFFECT_PLACE_ABOVE },
    { "C01spA0.def", "AirShield", SPELL_EFFECT_PLACE_CENTERED },
    { "C02spA0.def", "Backlash", SPELL_EFFECT_PLACE_CENTERED },
    { "C01spE0.def", "AnimateDead", SPELL_EFFECT_PLACE_CENTERED },
    { "C02spE0.def", "AntiMagic", SPELL_EFFECT_PLACE_CENTERED },
    { "C02spF0.def", "Blind", SPELL_EFFECT_PLACE_CENTERED },
    { "C04spA0.def", "Counterstroke", SPELL_EFFECT_PLACE_CENTERED },
    { "C04spE0.def", "DeathRipple", SPELL_EFFECT_PLACE_CENTERED },
    { "C04spF0.def", "Fireblast", SPELL_EFFECT_PLACE_CENTERED },
    { "C05spE0.def", "Decay", SPELL_EFFECT_PLACE_BOTTOM },
    { "C05spF0.def", "FireShield", SPELL_EFFECT_PLACE_CENTERED },
    { "C06spF0.def", "Firestorm", SPELL_EFFECT_PLACE_MANUAL },
    { "C07spA0.def", "DisruptiveRay_Ray", SPELL_EFFECT_PLACE_MANUAL },
    { "C07spA1.def", "DisruptiveRay_Burst",
        SPELL_EFFECT_PLACE_CENTERED | SPELL_EFFECT_ALPHA_BLEND },
    { "C0fear.def", "Fear", SPELL_EFFECT_PLACE_CENTERED | SPELL_EFFECT_ALPHA_BLEND },
    { "C08spE0.def", "MeteorShower", SPELL_EFFECT_PLACE_CENTERED },
    { "C08spF0.def", "Frenzy", SPELL_EFFECT_PLACE_CENTERED },
    { "C09spA0.def", "Fortune", SPELL_EFFECT_PLACE_CENTERED },
    { "C09spE0.def", "MuckAndMire", SPELL_EFFECT_PLACE_BOTTOM },
    { "C09spW0.def", "Mirth", SPELL_EFFECT_PLACE_CENTERED },
    { "C10spA0.def", "Hypnotize", SPELL_EFFECT_PLACE_CENTERED },
    { "C11spE0.def", "ProtectionFromAir", SPELL_EFFECT_PLACE_BOTTOM },
    { "C11spF0.def", "ProtectionFromWater", SPELL_EFFECT_PLACE_BOTTOM },
    { "C11spW0.def", "ProtectionFromFire", SPELL_EFFECT_PLACE_BOTTOM },
    { "C12spA0.def", "Precision", SPELL_EFFECT_PLACE_CENTERED },
    { "C13spA0.def", "ProtectionFromEarth", SPELL_EFFECT_PLACE_BOTTOM },
    { "C13spE0.def", "Shield", SPELL_EFFECT_PLACE_CENTERED },
    { "C13spW0.def", "Slayer", SPELL_EFFECT_PLACE_CENTERED },
    { "C14spA0.def", "SacredBreath",
        SPELL_EFFECT_PLACE_CENTERED | SPELL_EFFECT_ALPHA_BLEND },
    { "C14spE0.def", "Sorrow", SPELL_EFFECT_PLACE_CENTERED },
    { "C15spA0.def", "TailWind", SPELL_EFFECT_PLACE_BOTTOM },
    { "C15spE0.def", "Forcefield_2", SPELL_EFFECT_PLACE_BOTTOM },
    { "C15spE9.def", "Forcefield_3", SPELL_EFFECT_PLACE_BOTTOM },
    { "C18spW0.def", "RemoveObstacle", SPELL_EFFECT_PLACE_BOTTOM },
    { "C01spF0.def", "Berserk", SPELL_EFFECT_PLACE_CENTERED },
    { "C01spW0.def", "Bless", SPELL_EFFECT_PLACE_CENTERED },
    { "C03spA0.def", "ChainLightning_Bolt", SPELL_EFFECT_PLACE_ABOVE },
    { "C03spA1.def", "ChainLightning_Dust", SPELL_EFFECT_PLACE_CENTERED },
    { "C03spW0.def", "Cure", SPELL_EFFECT_PLACE_CENTERED },
    { "C04spW0.def", "Curse", SPELL_EFFECT_PLACE_CENTERED },
    { "C05spW0.def", "Dispel", SPELL_EFFECT_PLACE_CENTERED },
    { "C06spW0.def", "Forgetfulness", SPELL_EFFECT_PLACE_CENTERED },
    { "C07spF0.def", "Firewall_2", SPELL_EFFECT_PLACE_HEX },
    { "C07spF9.def", "Firewall_3", SPELL_EFFECT_PLACE_HEX },
    { "C07spW0.def", "FrostRing", SPELL_EFFECT_PLACE_CENTERED },
    { "C08spW5.def", "IceRay_Burst",
        SPELL_EFFECT_PLACE_CENTERED | SPELL_EFFECT_ALPHA_BLEND },
    { "C09spF0.def", "LandMine", SPELL_EFFECT_PLACE_HEX },
    { "C10spF0.def", "Misfortune", SPELL_EFFECT_PLACE_CENTERED },
    { "C11spA1.def", "Lightning_Dust", SPELL_EFFECT_PLACE_BOTTOM },
    { "C12spE0.def", "Resurrection",
        SPELL_EFFECT_PLACE_CENTERED | SPELL_EFFECT_ALPHA_BLEND },
    { "C12spF0.def", "Sacrifice_Slay", SPELL_EFFECT_PLACE_CENTERED },
    { "C12spF1.def", "Sacrifice_Resurrect",
        SPELL_EFFECT_PLACE_CENTERED | SPELL_EFFECT_ALPHA_BLEND },
    { "C13spF.def", "SpontaneousCombustion", SPELL_EFFECT_PLACE_CENTERED },
    { "C16spE0.def", "ToughSkin", SPELL_EFFECT_PLACE_CENTERED },
    { "C17spE0.def", "Quicksand", SPELL_EFFECT_PLACE_HEX },
    { "C17spW0.def", "Weakness", SPELL_EFFECT_PLACE_CENTERED },
    { "C09spF3.def", "LandMineExplosion", SPELL_EFFECT_PLACE_BOTTOM },
    { "C17spE2.def", "DispelQuicksand", SPELL_EFFECT_PLACE_HEX },
    { "C09spF2.def", "DispelLandMine", SPELL_EFFECT_PLACE_HEX },
    { "C15spE2.def", "DispelForcefield_2", SPELL_EFFECT_PLACE_HEX },
    { "C15spE11.def", "DispelForcefield_3", SPELL_EFFECT_PLACE_HEX },
    { "C07spF2.def", "DispelFirewall_2", SPELL_EFFECT_PLACE_HEX },
    { "C07spF11.def", "DispelFirewall_3", SPELL_EFFECT_PLACE_HEX },
    { "C20SPX.DEF", "MagicBolt_Burst", SPELL_EFFECT_PLACE_CENTERED },
    { "C07spF60.def", "Firewall_1", SPELL_EFFECT_PLACE_HEX },
    { "C07spF62.def", "DispelFirewall_1", SPELL_EFFECT_PLACE_HEX },
    { "sp11_.def", "Poison", SPELL_EFFECT_PLACE_CENTERED },
    { "sp02_.def", "Bind", SPELL_EFFECT_PLACE_BOTTOM },
    { "sp05_.def", "Disease", SPELL_EFFECT_PLACE_CENTERED },
    { "sp10_.def", "Paralyze", SPELL_EFFECT_PLACE_BOTTOM },
    { "sp01_.def", "Age", SPELL_EFFECT_PLACE_CENTERED },
    // The lich attack positions Death Cloud itself and skips the flag tests.
    { "sp04_.def", "DeathCloud", SPELL_EFFECT_PLACE_MANUAL | SPELL_EFFECT_ALPHA_BLEND },
    { "sp03_.def", "DeathBlow", SPELL_EFFECT_PLACE_CENTERED },
    { "sp06_.def", "DrainLife", SPELL_EFFECT_PLACE_CENTERED | SPELL_EFFECT_ALPHA_BLEND },
    { "sp07_A.def", "MagicChannel_Suck", SPELL_EFFECT_PLACE_CENTERED },
    { "sp07_B.def", "MagicChannel_Spew", SPELL_EFFECT_PLACE_CENTERED },
    { "sp08_.def", "MagicDrain", SPELL_EFFECT_PLACE_BOTTOM },
    { "sp09_.def", "MagicResistance", SPELL_EFFECT_PLACE_FLANK },
    { "sp12_.def", "Regenerate", SPELL_EFFECT_PLACE_CENTERED | SPELL_EFFECT_ALPHA_BLEND },
    { "c07spe0.def", "DeathStare", SPELL_EFFECT_PLACE_CENTERED },
    { "c0acid.def", "AcidBreath", SPELL_EFFECT_PLACE_CENTERED },
    { "poof.def", "Poof", SPELL_EFFECT_PLACE_BOTTOM }
};

static void InitializeSpellTraits(
    int id, const TSpreadsheetResource::TStringVector& resource);

VA(0x0059e060, 0x30)
DC_ADDRESS(0x14e278, 0x50)
MAC_ADDRESS(0x18e73c, 0x7c)
OD_ADDRESS(0x699400, 0x63)
DC_LOC(215, 6)
bool SpellTargetsASingleArmy(int spell, int sslevel)
{
    unsigned int flags = akSpellTraits[spell].m_flags;
    return (flags & SPELL_TARGET_ALWAYS_SINGLE)
        || ((flags & SPELL_TARGET_MASS_AT_EXPERT) && sslevel <= eMasteryAdvanced)
        || ((flags & SPELL_TARGET_MASS_AT_ADVANCED) && sslevel <= eMasteryBasic);
}

VA(0x0059e090, 0xB7)
DC_ADDRESS(0x14e2c8, 0xd4)
MAC_ADDRESS(0x18e7b8, 0x13c)
DC_LOC(230, 79)
bool InitializeSpellTraitsTable()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x0068830c, spellTraitsSpreadsheetName,
                     "sptraits.txt"));
    if (!resource)
        return false;

    if (resource->GetNumberOfRows() < 92) {
        ResourceManager::Dispose(resource);
        return false;
    }

    int i;
    int row = 0;
    int spell = 0;
    row += 5;
    for (i = 0; i < kNumAdventureSpells; i++) {
        InitializeSpellTraits(spell, resource->GetRow(row));
        spell++;
        row++;
    }
    row += 3;
    for (i = 0; i < kNumCombatSpells; i++) {
        InitializeSpellTraits(spell, resource->GetRow(row));
        spell++;
        row++;
    }
    row += 3;
    for (i = 0; i < kNumCreatureEffects; i++) {
        InitializeSpellTraits(spell, resource->GetRow(row));
        spell++;
        row++;
    }

    ResourceManager::Dispose(resource);
    return true;
}

namespace {

class TAutoStrPtr {
public:

    DC_ADDRESS(0x14e78c, 0x8)
    DC_LOC(320, 1)
    TAutoStrPtr() : m_string(NULL) {}

    DC_ADDRESS(0x14e794, 0x18)
    DC_LOC(321, 1)
    ~TAutoStrPtr() { delete[] m_string; }

    DC_ADDRESS(0x14e7ac, 0x4)
    DC_LOC(323, 1)  // DC stub
    void set(char* pStr) { m_string = pStr; }

    DC_ADDRESS(0x14e7b0, 0x4)
    DC_LOC(325, 1)  // DC stub
    char* get() const { return m_string; }

private:
    char* m_string;
};

}

VA(0x0059e150, 0x35F)
DC_ADDRESS(0x14e39c, 0x362)
MAC_ADDRESS(0x18e8f4, 0x3a4)
DC_LOC(335, 90)
static void InitializeSpellTraits(
    int id, const TSpreadsheetResource::TStringVector& resource)
{
    // Loki SpellDefs.cpp:336..417 checks 32 columns and starts AI values
    // at 24 and descriptions at 28. Conflux adds one town column.
    assert(id >= 0 && id < kNumSpellsAndCreatureEffects);
    assert(resource.size() >= 33);
    TSpellTraits& traits = g_spellTraitsImp[id];

    DATA_COMPGEN_GUARD(0x006a3650, spellStringsGuard, aNameAutoStrs)
    DATA(0x006a350c)
    static TAutoStrPtr aNameAutoStrs[kNumSpellsAndCreatureEffects];

    aNameAutoStrs[id].set(new char[strlen(resource[0]) + 1]);
    strcpy(aNameAutoStrs[id].get(), resource[0]);
    traits.m_name = aNameAutoStrs[id].get();

    DATA(0x006a3654)
    static TAutoStrPtr aAbbNameAutoStrs[kNumSpellsAndCreatureEffects];

    aAbbNameAutoStrs[id].set(new char[strlen(resource[1]) + 1]);
    strcpy(aAbbNameAutoStrs[id].get(), resource[1]);
    traits.m_abbreviated_name = aAbbNameAutoStrs[id].get();

    traits.m_level = atoi(resource[2]);
    traits.m_school = const_invalid_school;
    if (resource[3][0] && resource[3][0] != ' ')
        traits.m_school = static_cast<TSpellSchool>(traits.m_school | eSchoolEarth);
    if (resource[4][0] && resource[4][0] != ' ')
        traits.m_school = static_cast<TSpellSchool>(traits.m_school | eSchoolWater);
    if (resource[5][0] && resource[5][0] != ' ')
        traits.m_school = static_cast<TSpellSchool>(traits.m_school | eSchoolFire);
    if (resource[6][0] && resource[6][0] != ' ')
        traits.m_school = static_cast<TSpellSchool>(traits.m_school | eSchoolAir);

    int i;
    int col = 7;
    for (i = 0; i <= eMasteryExpert; ++i) {
        traits.m_manaCost[i] = atoi(resource[col]);
        ++col;
    }

    assert(col == 11);
    traits.m_power_factor = atoi(resource[col++]);

    assert(col == 12);
    for (i = 0; i <= eMasteryExpert; ++i) {
        traits.m_mastery_bonus[i] = atoi(resource[col]);
        ++col;
    }

    assert(col == 16);
    for (i = 0; i < kNumTownTypes; ++i) {
        traits.m_townGetsItChance[i] = atoi(resource[col]);
        ++col;
    }

    assert(col == 25);
    for (i = 0; i <= eMasteryExpert; ++i) {
        traits.m_AI_value[i] = atoi(resource[col]);
        ++col;
    }

    DATA(0x006a3798)
    static TAutoStrPtr aDescAutoStrs[kNumSpellsAndCreatureEffects][kNumMasteries + 1];
    assert(col == 29);
    for (i = 0; i <= eMasteryExpert; ++i) {
        aDescAutoStrs[id][i].set(
            new char[strlen(resource[col]) + 1]);
        strcpy(aDescAutoStrs[id][i].get(), resource[col]);
        traits.m_description[i] = aDescAutoStrs[id][i].get();
        ++col;
    }
}

VA_COMPGEN(0x0059e4b0, 0x17, STATIC_DTOR, aDescAutoStrs)

VA_COMPGEN(0x0059e4d0, 0x14, STATIC_DTOR, aAbbNameAutoStrs)

VA_COMPGEN(0x0059e4f0, 0x14, STATIC_DTOR, aNameAutoStrs)
