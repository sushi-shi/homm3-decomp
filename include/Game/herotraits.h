#ifndef HOMM3_HEROTRAITS_H
#define HOMM3_HEROTRAITS_H

#include "va.h"

#include "armygrp.h"
#include "heroclass.h"
#include "herospec.h"
#include "primaryskill.h"
#include "secondaryskill.h"
#include "town_type.h"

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

struct THeroTraits {
public:
    TSex m_sex;  // +0x00
    TRace m_race;  // +0x04
    THeroClass m_class;  // +0x08
    TSecondarySkill m_1stSkill;  // +0x0c
    TSkillMastery m_1stSkillLevel;  // +0x10
    TSecondarySkill m_2ndSkill;  // +0x14
    TSkillMastery m_2ndSkillLevel;  // +0x18
    bool m_startsWithSpellbook;  // +0x1c
    SpellID m_startingSpell;  // +0x20
    TCreatureType m_1stStack;  // +0x24
    TCreatureType m_2ndStack;  // +0x28
    TCreatureType m_3rdStack;  // +0x2c
    const char* m_small_portrait_name;  // +0x30 image name for locator portraits
    const char* m_large_portrait_name;  // +0x34 image name for WIDGET_SET_IMAGE
    // The editor and random map generator distinguish between base,
    // expansion and special heroes.
    bool m_availableInOriginal;   // +0x38
    bool m_availableInExpansion;  // +0x39
    bool m_special;               // +0x3a
    unsigned int m_pad3c;  // +0x3c unknown, initially zero
    const char* m_name;  // +0x40
    // Three pairs of low and high stack counts from hotraits.txt.
    int m_1stStackLow;  // +0x44
    int m_1stStackHigh;  // +0x48
    int m_2ndStackLow;  // +0x4c
    int m_2ndStackHigh;  // +0x50
    int m_3rdStackLow;  // +0x54
    int m_3rdStackHigh;  // +0x58
};
SIZE(THeroTraits, 0x5c);

struct THeroClassTraits {
public:
    TTownType m_townType;  // +0x00
    const char* m_name;  // +0x04
    float m_aggression;  // +0x08
    char m_initialPrimarySkill[kNumPrimarySkills];  // +0x0c
    char m_gainPrimarySkillChance[kNumPrimarySkills];  // +0x10
    char m_gainPrimarySkillChance10P[kNumPrimarySkills];  // +0x14
    char m_gainSecondarySkillChance[kNumSecSkills];  // +0x18
    char m_foundInTownType[kNumTownTypes];  // +0x34
};
SIZE(THeroClassTraits, 0x40);

bool InitializeHeroTraitsTable();
bool InitializeHeroClassTraitsTable();

extern const THeroClassTraits (&akHeroClassTraits)[kNumHeroClasses];

// Seven additional portrait rows follow the playable heroes.
const unsigned int kNumHeroPortraits = 163;
extern const THeroTraits (&akHeroTraits)[kNumHeroPortraits];

#endif  /* HOMM3_HEROTRAITS_H */
