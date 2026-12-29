#ifndef HOMM3_HEROSPEC_H
#define HOMM3_HEROSPEC_H

#include "fixed_ints.h"
#include "secondaryskill.h"
#include "creaturetype_fwd.h"
#include "heroid.h"

// The specialty determines how to interpret the subject in each hero's row.
enum THeroAbilityKind {
    eHeroAbilitySecondarySkill = 0,
    eHeroAbilityCreature = 1,
    eHeroAbilityResource = 2,
    eHeroAbilitySpell = 3,
    // Sir Mullich gives all creatures two extra points of speed.
    eHeroAbilitySpeed = 5,
    eHeroAbilityCreatureUniversal = 4,
    eHeroAbilityCreatureUpgrade = 6,
    eHeroAbilityDragons = 7,
    // WoG gives Nagash and Jeddite powers of their own.
    eHeroAbilityWoG = 8
};
enum { eWoGDarkness = 1, eWoGTowns = 2 };

struct THeroSpecificAbility {
    i32 m_type;                   // a THeroAbilityKind or -1
    // One subject can name a skill, creature, resource or spell.
    union {
        i32 m_subject;
        TSecondarySkill m_skill;
        enum TCreatureType m_creature;
    };
    // Universal creature and dragon specialties give fixed bonuses.
    // The damage bonus applies to both ends of the damage range.
    i32 m_creatureAttackBonus;
    i32 m_creatureDefenseBonus;
    i32 m_creatureDamageBonus;
    // Either subject and its upgrade can become the result.
    enum TCreatureType m_upgradeAlternateSubject;
    enum TCreatureType m_upgradeResult;
    // The three columns in herospec.txt. The hero screen shows the
    // first as a label and the last in the description box.
    const char* m_shortText;
    const char* m_mediumText;
    const char* m_longText;
};

bool InitializeHeroSpecificAbilitiesTable();

extern const THeroSpecificAbility (&akHeroSpecificAbilities)[kNumHeroes];

#endif
