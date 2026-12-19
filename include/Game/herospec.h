#ifndef HOMM3_HEROSPEC_H
#define HOMM3_HEROSPEC_H

#include "va.h"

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
    eHeroAbilityDragons = 7
};

struct THeroSpecificAbility {
    int m_type;                   // +0x00 - a THeroAbilityKind or -1
    // One subject can name a skill, creature, resource or spell.
    union {
        int m_subject;
        TSecondarySkill m_skill;       // +0x04
        enum TCreatureType m_creature; // +0x04
    };
    // Universal creature and dragon specialties give fixed bonuses.
    // The damage bonus applies to both ends of the damage range.
    int m_creatureAttackBonus;    // +0x08
    int m_creatureDefenseBonus;   // +0x0c
    int m_creatureDamageBonus;    // +0x10
    // Either subject and its upgrade can become the result.
    enum TCreatureType m_upgradeAlternateSubject;  // +0x14
    enum TCreatureType m_upgradeResult;            // +0x18
    // The three columns in herospec.txt. The hero screen shows the
    // first as a label and the last in the description box.
    const char* m_shortText;      // +0x1c
    const char* m_mediumText;     // +0x20
    const char* m_longText;       // +0x24
};
SIZE(THeroSpecificAbility, 40);

bool InitializeHeroSpecificAbilitiesTable();

extern const THeroSpecificAbility (&akHeroSpecificAbilities)[kNumHeroes];

#endif  /* HOMM3_HEROSPEC_H */
