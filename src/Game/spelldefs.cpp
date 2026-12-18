#include "va.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "spelldefs.h"

#include "resource.h"
#include "resourcemanager.h"
#include "textresource.h"

// Retail initial spell traits retain sample names, effects and flags before
// sptraits.txt supplies localized text, costs and probabilities.
DATA(0x00685450)
TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects] = {
    { 0, "SummBoat.wav", eSpellEffectNone, 0x100002, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "ScutBoat.wav", eSpellEffectNone, 0x2, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Visions.wav", eSpellEffectNone, 0x2, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, NULL, eSpellEffectNone, 0x2, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Disguise.wav", eSpellEffectNone, 0x2, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, NULL, eSpellEffectNone, 0x2, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "FlySpell.wav", eSpellEffectNone, 0x100002, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "WatrWalk.wav", eSpellEffectNone, 0x100002, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Telptout.wav", eSpellEffectNone, 0x100002, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Telptout.wav", eSpellEffectNone, 0x100002, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, NULL, eSpellEffectQuicksand, 0x81, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, NULL, eSpellEffectLandMine, 0x81, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Forcefld.wav", eSpellEffectNone, 0x81, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Firewall.wav", eSpellEffectFirewall_1, 0x81, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Erthquak.wav", eSpellEffectNone, 0x100001, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "MagicBlt.wav", eSpellEffectMagicBolt_Burst, 0x8211, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "IceRay.wav", eSpellEffectIceRay_Burst, 0x8211, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "LightBlt.wav", eSpellEffectLightning_Dust, 0x8211, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Decay.wav", eSpellEffectDecay, 0x9211, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Chainlte.wav", eSpellEffectChainLightning_Dust, 0x10211, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Frosting.wav", eSpellEffectFrostRing, 0x8281, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Spontcomb.wav", eSpellEffectSpontaneousCombustion, 0x8281, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Fireblst.wav", eSpellEffectFireblast, 0x10281, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Meteor.wav", eSpellEffectMeteorShower, 0x8281, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Deathrip.wav", eSpellEffectDeathRipple, 0x21201, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Sacbreth.wav", eSpellEffectSacredBreath, 0x20201, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Firestrm.wav", eSpellEffectFirestorm, 0x20201, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Shield.wav", eSpellEffectShield, 0x44845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Airsheld.wav", eSpellEffectAirShield, 0x44845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Fireshld.wav", eSpellEffectFireShield, 0x44815, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Protecta.wav", eSpellEffectProtectionFromAir, 0x44845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Protectf.wav", eSpellEffectProtectionFromFire, 0x44845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Protectw.wav", eSpellEffectProtectionFromWater, 0x44845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Protecte.wav", eSpellEffectProtectionFromEarth, 0x44845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Antimagk.wav", eSpellEffectAntiMagic, 0x44815, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Dispell.wav", eSpellEffectDispel, 0x40041, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Backlash.wav", eSpellEffectBacklash, 0x44815, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Cure.wav", eSpellEffectCure, 0x40841, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Resurect.wav", eSpellEffectResurrection, 0x81011, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Animdead.wav", eSpellEffectAnimateDead, 0x81011, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Sacrif1.wav", eSpellEffectSacrifice_Resurrect, 0x1011, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Bless.wav", eSpellEffectBless, 0x40845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Curse", eSpellEffectCurse, 0x40045, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "BloodLus.wav", eSpellEffectNone, 0x41845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Precison.wav", eSpellEffectPrecision, 0x40845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Weakness.wav", eSpellEffectWeakness, 0x40045, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Tuffskin.wav", eSpellEffectToughSkin, 0x44845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Disruptr.wav", eSpellEffectDisruptiveRay_Burst, 0x40011, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Prayer.wav", eSpellEffectPrayer, 0x40845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Mirth.wav", eSpellEffectMirth, 0x40c45, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Sorrow.wav", eSpellEffectSorrow, 0x40445, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Fortune.wav", eSpellEffectFortune, 0x40845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Misfort.wav", eSpellEffectMisfortune, 0x40045, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Tailwind.wav", eSpellEffectTailWind, 0x41845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Muckmire.wav", eSpellEffectMuckAndMire, 0x41045, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Slayer.wav", eSpellEffectSlayer, 0x40815, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Frenzy.wav", eSpellEffectFrenzy, 0x40c15, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "LightBlt.wav", eSpellEffectLightning_Dust, 0x10a211, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Cntrstrk.wav", eSpellEffectCounterstroke, 0x45845, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Berserk.wav", eSpellEffectBerserk, 0x41485, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Hypnotiz.wav", eSpellEffectHypnotize, 0x81415, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Forget.wav", eSpellEffectForgetfulness, 0x1425, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Blind.wav", eSpellEffectBlind, 0x41415, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "TelptOut.wav", eSpellEffectNone, 0x41011, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Removeob.wav", eSpellEffectRemoveObstacle, 0x101, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 1, "Clone.wav", eSpellEffectNone, 0x41011, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "SumnElm.wav", eSpellEffectNone, 0x80001, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "SumnElm.wav", eSpellEffectNone, 0x80001, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "SumnElm.wav", eSpellEffectNone, 0x80001, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "SumnElm.wav", eSpellEffectNone, 0x80001, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Paralyze.wav", eSpellEffectNone, 0x101c, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Poison.wav", eSpellEffectPoison, 0x101c, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Bind.wav", eSpellEffectBind, 0x1018, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Disease.wav", eSpellEffectDisease, 0x101c, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Paralyze.wav", eSpellEffectParalyze, 0x101c, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Age.wav", eSpellEffectAge, 0x101c, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { 0, "Deathcld.wav", eSpellEffectDeathCloud, 0x18, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "LightBlt.wav", eSpellEffectLightning_Dust, 0x218, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Dispell.wav", eSpellEffectDispel, 0x18, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Deathstr.wav", eSpellEffectDeathStare, 0x18, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
    { -1, "Acid.wav", eSpellEffectAcidBreath, 0x18, NULL, NULL, 0, const_invalid_school, { 0, 0, 0, 0 }, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
};

DATA(0x00687f58) const TSpellTraits (&akSpellTraits)[kNumSpellsAndCreatureEffects] = g_spellTraitsImp;

// One row per spell effect (spelldefs.h): its .def sprite, its
// Immersion effect and its overlay placement word (83 rows of 12 bytes).
// The table is spelldefs.obj's, not spells.obj's: it is the object's only
// .rdata (game 0x641e08, between spellbookwindow's and spells' data;
// campaign editor 0x48b130; map editor 0x542890), and its strings open
// the object's .data right before g_spellTraitsImp in all three images
// (game 0x684c00..0x685450, campaign editor 0x4bd771..0x4bdfc8, map
// editor up to 0x58fa18). Neither editor links spells.cpp or reads the
// table; LINK keeps it with the object. It is defined behind the spell
// traits: VC6 creates an object's sections in reverse definition order,
// so only there do its .rdata and its string literals come ahead of
// g_spellTraitsImp's .data; defined ahead of the traits, its strings
// follow the traits' strings instead.
DATA(0x00641e08) const TSpellEffectTraits akSpellEffectTraits[kNumSpellEffects] = {
    { "C10spW.def", "Prayer", 256 },
    { "C11spA0.def", "Lightning_Bolt", 2 },
    { "C01spA0.def", "AirShield", 1 },
    { "C02spA0.def", "Backlash", 1 },
    { "C01spE0.def", "AnimateDead", 1 },
    { "C02spE0.def", "AntiMagic", 1 },
    { "C02spF0.def", "Blind", 1 },
    { "C04spA0.def", "Counterstroke", 1 },
    { "C04spE0.def", "DeathRipple", 1 },
    { "C04spF0.def", "Fireblast", 1 },
    { "C05spE0.def", "Decay", 0 },
    { "C05spF0.def", "FireShield", 1 },
    { "C06spF0.def", "Firestorm", 15 },
    { "C07spA0.def", "DisruptiveRay_Ray", 15 },
    { "C07spA1.def", "DisruptiveRay_Burst", 257 },
    { "C0fear.def", "Fear", 257 },
    { "C08spE0.def", "MeteorShower", 1 },
    { "C08spF0.def", "Frenzy", 1 },
    { "C09spA0.def", "Fortune", 1 },
    { "C09spE0.def", "MuckAndMire", 0 },
    { "C09spW0.def", "Mirth", 1 },
    { "C10spA0.def", "Hypnotize", 1 },
    { "C11spE0.def", "ProtectionFromAir", 0 },
    { "C11spF0.def", "ProtectionFromWater", 0 },
    { "C11spW0.def", "ProtectionFromFire", 0 },
    { "C12spA0.def", "Precision", 1 },
    { "C13spA0.def", "ProtectionFromEarth", 0 },
    { "C13spE0.def", "Shield", 1 },
    { "C13spW0.def", "Slayer", 1 },
    { "C14spA0.def", "SacredBreath", 257 },
    { "C14spE0.def", "Sorrow", 1 },
    { "C15spA0.def", "TailWind", 0 },
    { "C15spE0.def", "Forcefield_2", 0 },
    { "C15spE9.def", "Forcefield_3", 0 },
    { "C18spW0.def", "RemoveObstacle", 0 },
    { "C01spF0.def", "Berserk", 1 },
    { "C01spW0.def", "Bless", 1 },
    { "C03spA0.def", "ChainLightning_Bolt", 2 },
    { "C03spA1.def", "ChainLightning_Dust", 1 },
    { "C03spW0.def", "Cure", 1 },
    { "C04spW0.def", "Curse", 1 },
    { "C05spW0.def", "Dispel", 1 },
    { "C06spW0.def", "Forgetfulness", 1 },
    { "C07spF0.def", "Firewall_2", 4 },
    { "C07spF9.def", "Firewall_3", 4 },
    { "C07spW0.def", "FrostRing", 1 },
    { "C08spW5.def", "IceRay_Burst", 257 },
    { "C09spF0.def", "LandMine", 4 },
    { "C10spF0.def", "Misfortune", 1 },
    { "C11spA1.def", "Lightning_Dust", 0 },
    { "C12spE0.def", "Resurrection", 257 },
    { "C12spF0.def", "Sacrifice_Slay", 1 },
    { "C12spF1.def", "Sacrifice_Resurrect", 257 },
    { "C13spF.def", "SpontaneousCombustion", 1 },
    { "C16spE0.def", "ToughSkin", 1 },
    { "C17spE0.def", "Quicksand", 4 },
    { "C17spW0.def", "Weakness", 1 },
    { "C09spF3.def", "LandMineExplosion", 0 },
    { "C17spE2.def", "DispelQuicksand", 4 },
    { "C09spF2.def", "DispelLandMine", 4 },
    { "C15spE2.def", "DispelForcefield_2", 4 },
    { "C15spE11.def", "DispelForcefield_3", 4 },
    { "C07spF2.def", "DispelFirewall_2", 4 },
    { "C07spF11.def", "DispelFirewall_3", 4 },
    { "C20SPX.DEF", "MagicBolt_Burst", 1 },
    { "C07spF60.def", "Firewall_1", 4 },
    { "C07spF62.def", "DispelFirewall_1", 4 },
    { "sp11_.def", "Poison", 1 },
    { "sp02_.def", "Bind", 0 },
    { "sp05_.def", "Disease", 1 },
    { "sp10_.def", "Paralyze", 0 },
    { "sp01_.def", "Age", 1 },
    { "sp04_.def", "DeathCloud", 271 },
    { "sp03_.def", "DeathBlow", 1 },
    { "sp06_.def", "DrainLife", 257 },
    { "sp07_A.def", "MagicChannel_Suck", 1 },
    { "sp07_B.def", "MagicChannel_Spew", 1 },
    { "sp08_.def", "MagicDrain", 0 },
    { "sp09_.def", "MagicResistance", 3 },
    { "sp12_.def", "Regenerate", 257 },
    { "c07spe0.def", "DeathStare", 1 },
    { "c0acid.def", "AcidBreath", 1 },
    { "poof.def", "Poof", 0 }
};

static void InitializeSpellTraits(
    int id, const std::vector<char*, std::allocator<char*> >& resource);

VA(0x0059e060, 0x30)
DC_ADDRESS(0x14e278, 0x50)
MAC_ADDRESS(0x18e73c, 0x7c)
OD_ADDRESS(0x699400, 0x63)
DC_LOC(215, 6)
bool SpellTargetsASingleArmy(int spell, int sslevel)
{
    unsigned int flags = akSpellTraits[spell].m_flags;
    return (flags & SPELL_TARGET_ALWAYS_SINGLE)
        || ((flags & SPELL_TARGET_MASS_AT_EXPERT) && sslevel <= 2)
        || ((flags & SPELL_TARGET_MASS_AT_ADVANCED) && sslevel <= 1);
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
    for (i = 0; i < 10; i++) {
        InitializeSpellTraits(spell, resource->GetRow(row));
        spell++;
        row++;
    }
    row += 3;
    for (i = 0; i < 60; i++) {
        InitializeSpellTraits(spell, resource->GetRow(row));
        spell++;
        row++;
    }
    row += 3;
    for (i = 0; i < 11; i++) {
        InitializeSpellTraits(spell, resource->GetRow(row));
        spell++;
        row++;
    }

    ResourceManager::Dispose(resource);
    return true;
}

namespace {

// CodeView names the setter parameter pStr. This loader owns a private string class.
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
    int id, const std::vector<char*, std::allocator<char*> >& resource)
{
    assert(id >= 0 && id < kNumSpellsAndCreatureEffects);
    assert(resource.size() >= 33);
    TSpellTraits& traits = g_spellTraitsImp[id];

    // The three string owners carry Dreamcast's local-static names
    // (aNameAutoStrs, aAbbNameAutoStrs, aDescAutoStrs in InitializeSpellTraits).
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
    int column = 7;
    for (i = 0; i <= 3; ++i) {
        traits.m_manaCost[i] = atoi(resource[column]);
        ++column;
    }

    assert(column == SPELL_TRAITS_COLUMN_POWER_FACTOR);
    traits.m_power_factor = atoi(resource[column++]);

    assert(column == SPELL_TRAITS_COLUMN_MASTERY_BONUS);
    for (i = 0; i <= 3; ++i) {
        traits.m_mastery_bonus[i] = atoi(resource[column]);
        ++column;
    }

    assert(column == SPELL_TRAITS_COLUMN_TOWN_CHANCE);
    for (i = 0; i < 9; ++i) {
        traits.m_townGetsItChance[i] = atoi(resource[column]);
        ++column;
    }

    assert(column == SPELL_TRAITS_COLUMN_AI_VALUE);
    for (i = 0; i <= 3; ++i) {
        traits.m_AI_value[i] = atoi(resource[column]);
        ++column;
    }

    DATA(0x006a3798)
    static TAutoStrPtr aDescAutoStrs[kNumSpellsAndCreatureEffects][4];
    assert(column == SPELL_TRAITS_COLUMN_DESCRIPTION);
    for (i = 0; i <= 3; ++i) {
        aDescAutoStrs[id][i].set(
            new char[strlen(resource[column]) + 1]);
        strcpy(aDescAutoStrs[id][i].get(), resource[column]);
        traits.m_description[i] = aDescAutoStrs[id][i].get();
        ++column;
    }
}

VA_COMPGEN(0x0059e4b0, 0x17, STATIC_DTOR, aDescAutoStrs)

VA_COMPGEN(0x0059e4d0, 0x14, STATIC_DTOR, aAbbNameAutoStrs)

VA_COMPGEN(0x0059e4f0, 0x14, STATIC_DTOR, aNameAutoStrs)
