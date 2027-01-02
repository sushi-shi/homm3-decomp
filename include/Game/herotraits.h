#ifndef HOMM3_HEROTRAITS_H
#define HOMM3_HEROTRAITS_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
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
    utf8::View m_small_portrait_name;  // image name for locator portraits
    utf8::View m_large_portrait_name;  // image name for WIDGET_SET_IMAGE
    // The editor and random map generator distinguish between base,
    // expansion and special heroes.
    bool m_availableInOriginal;
    bool m_availableInExpansion;
    bool m_special;
    u32 m_pad3c;           // unknown, initially zero
    utf8::View m_name;
    // Three pairs of low and high stack counts from hotraits.txt.
    i32 m_1stStackLow;
    i32 m_1stStackHigh;
    i32 m_2ndStackLow;
    i32 m_2ndStackHigh;
    i32 m_3rdStackLow;
    i32 m_3rdStackHigh;
};

struct THeroClassTraits {
public:
    TTownType m_townType;
    utf8::View m_name;
    float m_aggression;
    char m_initialPrimarySkill[kNumPrimarySkills];
    char m_gainPrimarySkillChance[kNumPrimarySkills];
    char m_gainPrimarySkillChance10P[kNumPrimarySkills];
    char m_gainSecondarySkillChance[kNumSecSkills];
    char m_foundInTownType[kNumTownTypes];
};

bool InitializeHeroTraitsTable();
bool InitializeHeroClassTraitsTable();

extern const THeroClassTraits (&akHeroClassTraits)[kNumHeroClasses];

// Seven additional portrait rows follow the playable heroes.
const u32 kNumHeroPortraits = 163;
extern const THeroTraits (&akHeroTraits)[kNumHeroPortraits];
// Hotraits.txt has two rows of headings.
const i32 kFirstHeroTraitsRow = 2;

#endif
