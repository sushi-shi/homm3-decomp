// herotraits.h - the static per-hero and per-hero-class traits tables
// (hero.cpp's records; herodefs.cpp defines the hero storage). Split from
// hero.h so the map editor's hero code can read them without the game's
// adventure-object headers.
#ifndef HOMM3_HEROTRAITS_H
#define HOMM3_HEROTRAITS_H

#include "armygrp.h"
#include "heroclass.h"
#include "herospec.h"
#include "primaryskill.h"
#include "secondaryskill.h"
#include "town_type.h"

// The race values order the fourteen hero races alphabetically.
enum TSex {
    eSexMale = 0,
    eSexFemale = 1
};

enum TRace {
    eRaceDemon = 0,
    eRaceDwarf = 1,
    eRaceEfreet = 2,
    eRaceElf = 3,
    eRaceGenie = 4,
    eRaceGnoll = 5,
    eRaceGoblin = 6,
    eRaceHuman = 7,
    eRaceLich = 8,
    eRaceLizardman = 9,
    eRaceMinotaur = 10,
    eRaceOgre = 11,
    eRaceTroglodyte = 12,
    eRaceVampire = 13
};

// The members below follow their consumers and reference layouts.
struct THeroTraits {
public:
    TSex m_sex;
    TRace m_race;
    THeroClass m_class;
    TSecondarySkill m_1stSkill;
    TSkillMastery m_1stSkillLevel;
    TSecondarySkill m_2ndSkill;
    TSkillMastery m_2ndSkillLevel;
    bool m_startsWithSpellbook;
    SpellID m_startingSpell;
    TCreatureType m_1stStack;
    TCreatureType m_2ndStack;
    TCreatureType m_3rdStack;
    // UpdateHeroLocator sends this pointer to the portrait widget.
    const char* m_small_portrait_name;  // image name for locator portraits
    const char* m_large_portrait_name;  // image name for WIDGET_SET_IMAGE
    // Complete's RMG and map editor read three independent byte flags.
    bool m_availableInOriginal;
    bool m_availableInExpansion;
    bool m_special;
    unsigned int m_pad3c;
    const char* m_name;
    int m_1stStackLow;
    int m_1stStackHigh;
    int m_2ndStackLow;
    int m_2ndStackHigh;
    int m_3rdStackLow;
    int m_3rdStackHigh;
};

// The class-name getter reaches only the pointer at +4.
struct THeroClassTraits {
public:
    int m_townType;
    const char* m_name;
    float m_aggression;
    char m_initialPrimarySkill[kNumPrimarySkills];
    char m_gainPrimarySkillChance[kNumPrimarySkills];
    char m_gainPrimarySkillChance10P[kNumPrimarySkills];
    char m_gainSecondarySkillChance[kNumSecSkills];
    char m_foundInTownType[kNumTownTypes];
};

extern THeroClassTraits g_heroClassTraits[kNumHeroClasses];
extern const THeroClassTraits (&akHeroClassTraits)[kNumHeroClasses];

// The parser loads the first 156 playable heroes at stride 0x5c. Seven
// additional portrait records follow, ending before the aligned class table.
// The complete array has 163 rows.
const unsigned int kNumHeroPortraits = 163;
extern THeroTraits g_heroTraitsStorage[kNumHeroPortraits];
extern const THeroTraits (&akHeroTraits)[kNumHeroPortraits];

#endif
