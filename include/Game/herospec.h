// herospec.h - the secondary-skill domain and the hero specialty table.

#ifndef HOMM3_HEROSPEC_H
#define HOMM3_HEROSPEC_H

#include "secondaryskill.h"
#include "creaturetype_fwd.h"
#include "heroid.h"

enum TSkillMastery {
    eMasteryInvalid = -1,
    eMasteryNone = 0,
    eMasteryBasic = 1,
    eMasteryAdvanced = 2,
    eMasteryExpert = 3,
    kNumMasteries = 4
};

// The hero-specialty record. akHeroSpecificAbilities is a REFERENCE to
// const THeroSpecificAbility[128]. The remaining 32 bytes stay a pad.
// Kept as plain ints in the record so a consumer can compare `type`
// against whichever domain the kind selects for `skill`.
enum THeroAbilityKind {
    eHeroAbilitySecondarySkill = 0,
    // The subject shares the dword `skill` occupies for kind 0.
    eHeroAbilityCreature = 1,
    eHeroAbilityResource = 2,
    eHeroAbilitySpell = 3,
    // The SPEED specialty: hero::get_combat_speed_bonus adds +2 speed to
    // every creature for kind 5 and does not look at the subject dword at
    // all. Its one table row is Sir Mullich's (hero 144), whose specialty
    // is +2 speed to all units.
    eHeroAbilitySpeed = 5
    ,
    // Kind 4 shares kind 1's creature-match path but takes the FLAT-bonus
    // arm where kind 1 takes the scaled one; kind 7 skips the creature
    // match entirely and gates on the target's own dragon attribute bit.
    // NH3API spells them SPECIALITY_CREATURE_UNIVERSAL and
    // SPECIALITY_DRAGONS.
    eHeroAbilityCreatureUniversal = 4,
    eHeroAbilityCreatureUpgrade = 6,
    eHeroAbilityDragons = 7
};

struct THeroSpecificAbility {
    int m_type;                   // a THeroAbilityKind
    // GetMobility uses the creature view; the specialty factor getters use
    // the skill view. The raw subject also represents the other two domains.
    union {
        // The initializer domain depends on m_type: skill, creature, resource
        // or spell.
        int m_subject;
        TSecondarySkill m_skill;       // valid for kind 0
        enum TCreatureType m_creature; // valid for kind 1
    };
    int m_creatureAttackBonus;
    int m_creatureDefenseBonus;
    int m_creatureDamageBonus;
    enum TCreatureType m_upgradeAlternateSubject;
    enum TCreatureType m_upgradeResult;
    // The one-line specialty label.
    const char* m_shortText;
    // The MIDDLE of the three consecutive herospec.txt columns
    // InitializeHeroSpecificAbilitiesTable copies into every row. Nothing in
    // the admitted surface reads it.
    const char* m_mediumText;
    const char* m_longText;
};

extern const THeroSpecificAbility (&akHeroSpecificAbilities)[kNumHeroes];

#endif
