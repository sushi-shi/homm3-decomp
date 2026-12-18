// herospec.h - the secondary-skill domain and the hero specialty table.

#ifndef HOMM3_HEROSPEC_H
#define HOMM3_HEROSPEC_H

#include "va.h"

#include "secondaryskill.h"
#include "creaturetype_fwd.h"
#include "heroid.h"

// Five TSecondarySkill values are independently retail-proven here:
// hero.obj's specialty factor getters each read hero::skillLevel at a fixed
// offset and require the specialty record to name the same skill id:
//   Learning      21  0x4e4840 reads +0xde (0xc9 + 21), tests id 0x15
//   Offense       22  0x4e42b0 reads +0xdf (0xc9 + 22), tests id 0x16
//   Defense       23  0x4e4310 reads +0xe0 (0xc9 + 23), tests id 0x17
//   Intelligence  24  0x4e48b0 reads +0xe1 (0xc9 + 24), tests id 0x18
//   First Aid     27  0x4e4920 reads +0xe4 (0xc9 + 27), tests id 0x1b
// Wisdom 7, Ballistics 10 and Eagle Eye 11 agree with that shared ladder.

// DC LF_ENUM `TSkillMastery`. Retail corroborates the extent from the
// data side: every per-skill factor table in hero.obj's .rdata run
// (0x63e9e8 onward) is exactly FOUR floats wide, indexed by the
// skillLevel byte.
enum TSkillMastery {
    eMasteryInvalid = -1,
    eMasteryNone = 0,
    eMasteryBasic = 1,
    eMasteryAdvanced = 2,
    eMasteryExpert = 3,
    kNumMasteries = 4
};

// The first four bytes of a specialty record select the meaning of the
// subject at +0x04. Depending on the kind, that subject identifies a
// secondary skill, creature, resource or spell.
//
// Dreamcast's akHeroSpecificAbilities referred to 128 heroes. Complete
// extends the table to all 156 heroes. The getters load the reference
// at 0x679c80 and multiply the hero ID by 40. The remaining fields
// hold the stat adjustments, upgrade subjects and three text columns.
enum THeroAbilityKind {
    // Byte-proven by all eight specialty getters in hero.obj: each one
    // requires kind 0 and then matches the record's second dword
    // against its OWN TSecondarySkill id.
    eHeroAbilitySecondarySkill = 0,
    // Byte-proven by hero::GetMobility (0x4e4990): kind 1 with the
    // subject dword equal to a stack's creature type - or to that
    // creature's UPGRADE - adds one to the stack's speed, i.e. the
    // CREATURE specialty. The subject shares the dword `skill` occupies
    // for kind 0.
    eHeroAbilityCreature = 1,
    // Byte-proven by hero::GetEstatesBonus (0x4e4390): kind 2 with the
    // subject dword equal to 6 - EGameResource GOLD - is
    // worth a flat +350 gold a day, i.e. the RESOURCE specialty.
    eHeroAbilityResource = 2,
    // Byte-proven by hero::GetHeroSpellBonus (0x4e5ff0): kind 3 with the
    // subject dword equal to the spell being cast selects the whole
    // per-spell bonus switch - the SPELL specialty.
    eHeroAbilitySpell = 3,
    // Sir Mullich (hero 144) grants every creature two extra points
    // of speed. get_combat_speed_bonus (0x4e5aa0) ignores the subject.
    eHeroAbilitySpeed = 5,
    // applyCreatureStatBonuses (0x4e6120) checks the creature as for
    // kind 1, then adds the fixed attack, defense and damage bonuses
    // at +0x08, +0x0c and +0x10. Kind 7 checks the dragon attribute.
    // NH3API calls these SPECIALITY_CREATURE_UNIVERSAL and
    // SPECIALITY_DRAGONS.
    eHeroAbilityCreatureUniversal = 4,
    // game::ViewArmy (0x4c6c50) checks the two subjects at +0x04 and
    // +0x14 and each one's upgraded creature. Any of them can upgrade
    // directly to the result at +0x18.
    eHeroAbilityCreatureUpgrade = 6,
    eHeroAbilityDragons = 7
};

struct THeroSpecificAbility {
    int m_type;                   // +0x00 - a THeroAbilityKind
    // +0x04 selects a skill, creature, resource or spell according to m_type.
    // GetMobility uses the creature view; the specialty factor getters use
    // the skill view. The raw subject also represents the other two domains.
    union {
        // The initializer domain depends on m_type: skill, creature, resource
        // or spell. Preserve the typed aliases used by each consumer.
        int m_subject;
        TSecondarySkill m_skill;       // +0x04 - valid for kind 0
        enum TCreatureType m_creature; // +0x04 - valid for kind 1
    };
    // +0x08/+0x0c/+0x10, the FLAT creature bonuses kinds 4 and 7 add.
    // Byte-proven by hero::applyCreatureStatBonuses, which reads them at exactly
    // these displacements off the stride-40 row and adds the third to
    // BOTH damage bounds. NH3API supplies the spellings.
    int m_creatureAttackBonus;    // +0x08
    int m_creatureDefenseBonus;   // +0x0c
    int m_creatureDamageBonus;    // +0x10
    // +0x14 / +0x18, proven by game::ViewArmy
    // (0x4c6c50) - the only reader of either. For kind 6 the record
    // names TWO creatures it will upgrade, the one at +0x04 and this
    // second one, and +0x18 is what both become. Elaborated enum for the
    // reason the union above is: herospec.h does not include armygrp.h.
    enum TCreatureType m_upgradeAlternateSubject;  // +0x14
    enum TCreatureType m_upgradeResult;            // +0x18
    // +0x1c, the one-line specialty label. Retail's own 17-byte getter at
    // 0x4d7220 is nothing but `return akHeroSpecificAbilities[id].<+0x1c>;`,
    // and THeroScreenWindow::SetupHeroView sprintf's it into widget 0x8b,
    // a 90x18 smalfont one-liner. The LONG description is a second char*
    // at +0x24 (read by THeroScreenWindow::WindowHandler at 0x4dd7af and
    // by 0x51f41e / 0x5b038f / 0x5b050a). WHICH of the DC pair (GetSpecificAbilityText
    // / GetSpecificAbilityTextShort) owns which offset is an INFERENCE -
    // only "the 17-byte retail getter returns +0x1c" is proof, so the
    // name here is role-derived.
    const char* m_shortText;      // +0x1c
    // +0x20, the MIDDLE of the three consecutive herospec.txt columns
    // InitializeHeroSpecificAbilitiesTable (0x4d71a0) copies into every row -
    // it writes +0x1c, +0x20 and +0x24 from cells 0, 1 and 2 of the row's
    // spreadsheet line. Nothing in the admitted surface reads it, so the name
    // is role-derived from its position between the short label and the long
    // description.
    const char* m_mediumText;     // +0x20
    // +0x24, the LONG description, proven by the consumer the note above
    // names: THeroScreenWindow::WindowHandler's specialty arm strcpy's
    // exactly this displacement into gText before the describe dialog.
    const char* m_longText;       // +0x24
};
SIZE(THeroSpecificAbility, 40);

bool InitializeHeroSpecificAbilitiesTable();

extern const THeroSpecificAbility (&akHeroSpecificAbilities)[kNumHeroes];

#endif  /* HOMM3_HEROSPEC_H */
