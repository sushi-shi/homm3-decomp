// customcampaign_legacy.h - fixed pre-v28 campaign save records.
#ifndef HOMM3_CUSTOMCAMPAIGN_LEGACY_H
#define HOMM3_CUSTOMCAMPAIGN_LEGACY_H

#include "hero.h"

// Complete constructs sixteen 0x462-byte heroes inside the 0x66a9-byte
// legacy campaign record before reading it wholesale. Retail then promotes
// only the fields shared with the current 0x492-byte hero representation.
// Dreamcast hero's complete field order, with one-byte packing after the
// proven 0x18-byte base, reproduces every retail conversion offset and the
// 0x462 stride exactly. The gaps below therefore retain the old fields,
// including identifyLevel, which the current hero stores elsewhere.
#pragma pack(push, 1)
struct LegacyCampaignHero : public type_obscuring_object {
    short m_mana;                              // +0x018
    THeroID m_id;                               // +0x01a, DC THeroID id
    signed char m_owner;                       // +0x01e
    char m_name[13];                           // +0x01f
    THeroClass m_heroClass;                    // +0x02c, DC THeroClass hero_class
    unsigned char m_portrait;                  // +0x030
    int m_targetX; // +0x031
    int m_targetY; // +0x035
    short m_targetZ; // +0x039
    short m_lastMagicSchoolLevel;              // +0x03b
    unsigned short m_targetDistance; // +0x03d
    unsigned char m_targetIsCritical; // +0x03f
    unsigned char m_patrolX; // +0x040
    unsigned char m_patrolY; // +0x041
    signed char m_patrolRadius; // +0x042
    unsigned char m_facing; // +0x043
    unsigned char m_formation; // +0x044
    int m_maxMobility; // +0x045
    int m_currMobility; // +0x049
    int m_experience;                          // +0x04d
    short m_level;                             // +0x051
    unsigned long m_trainingGroundFlags; // +0x053
    unsigned long m_defenseTowerFlags; // +0x057
    unsigned long m_gardenOfRevelationFlags; // +0x05b
    unsigned long m_mercCampFlags; // +0x05f
    unsigned long m_powerSchoolFlags; // +0x063
    unsigned long m_treeOfKnowledgeFlags; // +0x067
    unsigned long m_libraryFlags; // +0x06b
    unsigned long m_arenaFlags; // +0x06f
    unsigned long m_magicSchoolFlags; // +0x073
    unsigned long m_warSchoolFlags; // +0x077
    unsigned long m_universityFlags; // +0x07b
    unsigned long m_shrine1Flags; // +0x07f
    unsigned long m_shrine2Flags; // +0x083
    unsigned long m_shrine3Flags; // +0x087
    unsigned char m_levelSeed;                 // +0x08b
    unsigned char m_lastWisdom;                // +0x08c
    armyGroup m_army;                          // +0x08d
    signed char m_skillLevel[kNumSecSkills];              // +0x0c5
    unsigned char m_skillOrder[kNumSecSkills];            // +0x0e1
    int m_skillCount;                          // +0x0fd
    unsigned long m_flags; // +0x101
    float m_turnExperienceToRvRatio; // +0x105
    signed char m_dWalkSpellsCast; // +0x109
    TSkillMastery m_disguiseLevel; // +0x10a
    TSkillMastery m_flightLevel; // +0x10e
    TSkillMastery m_waterWalkLevel; // +0x112
    TSkillMastery m_identifyLevel; // +0x116
    signed char m_moraleBonus; // +0x11a
    signed char m_luckBonus; // +0x11b
    unsigned char m_isSleeping; // +0x11c
    long m_bounty; // +0x11d
    std::bitset<48> m_townSpecialGrantedMask;  // +0x121
    type_artifact m_equipped[kNumArtifactSlots];              // +0x129
    type_artifact m_backpack[HERO_BACKPACK_CAPACITY];              // +0x1b9
    signed char m_backpackCount;               // +0x3b9
    unsigned char m_inSpellbook[kNumSpells];           // +0x3ba
    unsigned char m_availableSpells[kNumSpells];       // +0x400
    signed char m_stats[kNumPrimarySkills];                    // +0x446
    float m_aggression; // +0x44a
    long m_valueOfPower; // +0x44e
    long m_valueOfDuration; // +0x452
    long m_valueOfKnowledge; // +0x456
    long m_valueOfSpring; // +0x45a
    long m_valueOfWell; // +0x45e
};
SIZE(LegacyCampaignHero, 0x462);

// Mac retains this pre-v28 conversion at 0x98cb0. Complete expands it
// into t_campaign_state::read. Chinese SoD at 0x4f63e0 reuses one loop
// index for the backpack, spells and primary skills. Its body precedes
// the two record constructors at 0x4f6670 and 0x4f66b0.
MAC_ADDRESS(0x098cb0, 0x218)
static void convertLegacyCampaignHero(hero& newHero,
                                      const LegacyCampaignHero& oldHero)
{
    newHero.id = oldHero.m_id;
    newHero.playerOwner = oldHero.m_owner;
    strcpy(newHero.name, oldHero.m_name);
    newHero.hero_class = oldHero.m_heroClass;
    newHero.portrait = oldHero.m_portrait;
    newHero.last_magic_school_level = oldHero.m_lastMagicSchoolLevel;
    newHero.experience = oldHero.m_experience;
    newHero.Level = oldHero.m_level;
    newHero.iLevelSeed = oldHero.m_levelSeed;
    newHero.lastWisdom = oldHero.m_lastWisdom;
    newHero.heroArmy = oldHero.m_army;
    memcpy(newHero.SSLevel, oldHero.m_skillLevel,
           sizeof(newHero.SSLevel));
    memcpy(newHero.SSOrder, oldHero.m_skillOrder,
           sizeof(newHero.SSOrder));
    newHero.numSSs = oldHero.m_skillCount;

    for (int equippedSlot = 0; equippedSlot < kNumArtifactSlots + 1; ++equippedSlot) {
        type_artifact artifact = oldHero.m_equipped[equippedSlot];
        if (artifact.type != eArtifactNone)
            newHero.equip_artifact(artifact, TArtifactSlot(equippedSlot));
    }
    int index;
    for (index = 0; index < HERO_BACKPACK_CAPACITY; ++index) {
        type_artifact artifact = oldHero.m_backpack[index];
        if (artifact.type != eArtifactNone)
            newHero.add_to_backpack(artifact, index);
    }
    for (index = 0; index < kNumSpells; ++index) {
        if (oldHero.m_inSpellbook[index])
            newHero.AddSpell(index);
    }
    for (index = 0; index < kNumPrimarySkills; ++index)
        newHero.SetPrimarySkill(index, oldHero.m_stats[index]);
}

// Dreamcast CodeView TCarryOverPoolNumber, spelling and values.
enum TCarryOverPoolNumber {
    e_pool_1 = 0,
    e_pool_2 = 1,
    e_pool_choice = 2,
    e_pool_both = 3
};

// Packed saved counterpart of Dreamcast TArtifactRequirement. These old
// data records are read wholesale; no current runtime constructor is implied.
struct LegacyCampaignArtifactRequirement {
    TArtifact m_artifact;
    signed char m_guardBit;
};
SIZE(LegacyCampaignArtifactRequirement, 5);

// Dreamcast TCustomCampaignTraits, packed to 27 bytes in the old PC file.
// Eight-by-32 records plus the five-byte carryover_artifact fill exactly
// +0x057a..+0x207e before the retail-proven carryover hero array.
struct LegacyCampaignMapTraits {
    int m_expCap;
    signed char m_numIncomingHeroes;
    signed char m_numOutgoingHeroes;
    TCarryOverPoolNumber m_incomingHeroPool;
    TCarryOverPoolNumber m_outgoingHeroPool;
    LegacyCampaignArtifactRequirement m_artifactReq[2];
    signed char m_startingPosition[2];
    signed char m_difficulty;
};
SIZE(LegacyCampaignMapTraits, 27);

struct LegacyCampaignSave {
    // Dreamcast's SCampaign (CustomCampaign.h:977); the /Od SoD 3.1 game
    // names this constructor (0x4f6670, sixteen hero constructions through
    // `??_H`). Written in the class, it is compiled where the header is
    // parsed, so adventuremapwindow.obj emits `??_H` behind terrain.h's
    // masks and ahead of Open, as retail (0x4013d0) and /Od (ahead of
    // 0x41acb0) do.
    LegacyCampaignSave() {}

    signed char m_currentMap;                   // +0x0000
    // +0x0001 and +0x0576 are the CAMPAIGN ORDINAL and the BRIEFING CHOICE
    // in that order, not the reverse: retail's pre-v28 arm sign-extends the
    // byte at +0x0001 into t_campaign_state+0x04 (0x48a377/0x48a396) and loads the
    // dword at +0x0576 into t_campaign_state+0x10 (0x48a38a/0x48a393), and
    // t_campaign_state+0x04 is the subscript the same arm shifts by 5 to index
    // scenarioDays/scenarioScores/legacyCampaignScenarioIndices at
    // 0x48a465 - i.e. it is currentCampaign.
    signed char m_currentCampaign;              // +0x0001
    unsigned char m_isCheater;                  // +0x0002
    unsigned char m_secretActive;
    unsigned char m_customCampaign;
    int m_numScenarios;                         // +0x0005
    char m_campaignFilename[61];                // +0x0009
    unsigned char m_scenarioChoosable[8];        // +0x0046
    unsigned char m_mapChoosable[32];            // +0x004e
    // Retail t_campaign_state::Load copies this byte directly into the current
    // record's bool. An unsigned-char source makes VC6 insert test/setne.
    bool m_scenarioCompleted[8][32];            // +0x006e
    short m_scenarioDays[8][32];                // +0x016e
    short m_scenarioScores[8][32];              // +0x036e
    // Dreamcast bCampaignCompleted has eight slots (the last at +0x0575).
    // Retail promotion copies only the seven built-in campaign flags. The
    // Chinese SoD 3.1 loop (0x4f5ab0) copies each byte into the current
    // record's bool without a test, so these are bools as well.
    bool m_campaignCompleted[8];                // +0x056e
    int m_briefingChoice;                       // +0x0576
    LegacyCampaignMapTraits m_mapTraits[8][32]; // +0x057a
    LegacyCampaignArtifactRequirement m_carryoverArtifact; // +0x207a
    LegacyCampaignHero m_carryOverHeroes[2][8]; // +0x207f
    signed char m_carryOverHeroCounts[2];       // +0x669f
    signed char m_assignedCarryover[8];          // +0x66a1
};
SIZE(LegacyCampaignSave, 0x66a9);
#pragma pack(pop)

#endif  // HOMM3_CUSTOMCAMPAIGN_LEGACY_H
