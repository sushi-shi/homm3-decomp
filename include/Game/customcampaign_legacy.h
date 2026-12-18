// customcampaign_legacy.h - fixed pre-v28 campaign save records.
#ifndef HOMM3_CUSTOMCAMPAIGN_LEGACY_H
#define HOMM3_CUSTOMCAMPAIGN_LEGACY_H

#include "hero.h"

// Complete constructs sixteen 0x462-byte heroes inside the 0x66a9-byte
// legacy campaign record before reading it wholesale. Retail then promotes
// only the fields shared with the current 0x492-byte hero representation.
// Dreamcast hero's complete field order, with one-byte packing after the
// proven 0x18-byte base, reproduces every retail conversion offset and the
// 0x462 stride exactly. All four saved records use the member names
// of their Dreamcast counterparts, including identifyLevel, which the
// current hero stores elsewhere.
#pragma pack(push, 1)
struct LegacyCampaignHero : public type_obscuring_object {
    short mana;                                     // +0x018
    THeroID id;                                     // +0x01a
    signed char playerOwner;                        // +0x01e
    char name[13];                                  // +0x01f
    THeroClass hero_class;                          // +0x02c
    unsigned char portrait;                         // +0x030
    int targetX;                                    // +0x031
    int targetY;                                    // +0x035
    short targetZ;                                  // +0x039
    short last_magic_school_level;                  // +0x03b
    unsigned short target_distance;                 // +0x03d
    unsigned char target_is_critical;               // +0x03f
    unsigned char patrolX;                          // +0x040
    unsigned char patrolY;                          // +0x041
    signed char patrolRadius;                       // +0x042
    unsigned char facing;                           // +0x043
    unsigned char formation;                        // +0x044
    int maxMobility;                                // +0x045
    int currMobility;                               // +0x049
    int experience;                                 // +0x04d
    short Level;                                    // +0x051
    unsigned long TrainingGroundFlags;              // +0x053
    unsigned long DefenseTowerFlags;                // +0x057
    unsigned long GardenOfRevelationFlags;          // +0x05b
    unsigned long MercCampFlags;                    // +0x05f
    unsigned long PowerSchoolFlags;                 // +0x063
    unsigned long TreeOfKnowledgeFlags;             // +0x067
    unsigned long LibraryFlags;                     // +0x06b
    unsigned long ArenaFlags;                       // +0x06f
    unsigned long MagicSchoolFlags;                 // +0x073
    unsigned long WarSchoolFlags;                   // +0x077
    unsigned long UniversityFlags;                  // +0x07b
    unsigned long Shrine1Flags;                     // +0x07f
    unsigned long Shrine2Flags;                     // +0x083
    unsigned long Shrine3Flags;                     // +0x087
    unsigned char iLevelSeed;                       // +0x08b
    unsigned char lastWisdom;                       // +0x08c
    armyGroup heroArmy;                             // +0x08d
    signed char SSLevel[kNumSecSkills];             // +0x0c5
    unsigned char SSOrder[kNumSecSkills];           // +0x0e1
    int numSSs;                                     // +0x0fd
    unsigned long flags;                            // +0x101
    float turnExperienceToRVRatio;                  // +0x105
    signed char dWalkSpellsCast;                    // +0x109
    TSkillMastery disguiseLevel;                    // +0x10a
    TSkillMastery flightLevel;                      // +0x10e
    TSkillMastery waterWalkLevel;                   // +0x112
    TSkillMastery identifyLevel;                    // +0x116
    signed char moraleBonus;                        // +0x11a
    signed char luckBonus;                          // +0x11b
    unsigned char IsSleeping;                       // +0x11c
    long bounty;                                    // +0x11d
    std::bitset<48> TownSpecialGrantedMask;         // +0x121
    type_artifact equipped[kNumArtifactSlots];      // +0x129
    type_artifact backpack[HERO_BACKPACK_CAPACITY]; // +0x1b9
    signed char backpack_count;                     // +0x3b9
    unsigned char in_spellbook[kNumSpells];         // +0x3ba
    unsigned char available_spells[kNumSpells];     // +0x400
    signed char stats[kNumPrimarySkills];           // +0x446
    float aggression;                               // +0x44a
    long value_of_power;                            // +0x44e
    long value_of_duration;                         // +0x452
    long value_of_knowledge;                        // +0x456
    long value_of_spring;                           // +0x45a
    long value_of_well;                             // +0x45e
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
    newHero.id = oldHero.id;
    newHero.playerOwner = oldHero.playerOwner;
    strcpy(newHero.name, oldHero.name);
    newHero.hero_class = oldHero.hero_class;
    newHero.portrait = oldHero.portrait;
    newHero.last_magic_school_level = oldHero.last_magic_school_level;
    newHero.experience = oldHero.experience;
    newHero.Level = oldHero.Level;
    newHero.iLevelSeed = oldHero.iLevelSeed;
    newHero.lastWisdom = oldHero.lastWisdom;
    newHero.heroArmy = oldHero.heroArmy;
    memcpy(newHero.SSLevel, oldHero.SSLevel, sizeof(newHero.SSLevel));
    memcpy(newHero.SSOrder, oldHero.SSOrder, sizeof(newHero.SSOrder));
    newHero.numSSs = oldHero.numSSs;

    for (int equippedSlot = 0; equippedSlot < kNumArtifactSlots + 1; ++equippedSlot) {
        type_artifact artifact = oldHero.equipped[equippedSlot];
        if (artifact.type != eArtifactNone)
            newHero.equip_artifact(artifact, TArtifactSlot(equippedSlot));
    }
    int index;
    for (index = 0; index < HERO_BACKPACK_CAPACITY; ++index) {
        type_artifact artifact = oldHero.backpack[index];
        if (artifact.type != eArtifactNone)
            newHero.add_to_backpack(artifact, index);
    }
    for (index = 0; index < kNumSpells; ++index) {
        if (oldHero.in_spellbook[index])
            newHero.AddSpell(index);
    }
    for (index = 0; index < kNumPrimarySkills; ++index)
        newHero.SetPrimarySkill(index, oldHero.stats[index]);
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
    TArtifact artifact;
    signed char guard_bit;
};
SIZE(LegacyCampaignArtifactRequirement, 5);

// Dreamcast TCustomCampaignTraits, packed to 27 bytes in the old PC file.
// Eight-by-32 records plus the five-byte carryover_artifact fill exactly
// +0x057a..+0x207e before the retail-proven carryover hero array.
struct LegacyCampaignMapTraits {
    int exp_cap;
    signed char num_incoming_heroes;
    signed char num_outgoing_heroes;
    TCarryOverPoolNumber incoming_hero_pool;
    TCarryOverPoolNumber outgoing_hero_pool;
    LegacyCampaignArtifactRequirement artifact_req[2];
    signed char starting_position[2];
    signed char difficulty;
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

    signed char iCurMap;                                    // +0x0000
    // +0x0001 and +0x0576 are the CAMPAIGN ORDINAL and the BRIEFING CHOICE
    // in that order, not the reverse: retail's pre-v28 arm sign-extends the
    // byte at +0x0001 into t_campaign_state+0x04 (0x48a377/0x48a396) and loads the
    // dword at +0x0576 into t_campaign_state+0x10 (0x48a38a/0x48a393), and
    // t_campaign_state+0x04 is the subscript the same arm shifts by 5 to index
    // iCurDays, score and g_legacyCampaignScenarioIndices at 0x48a465.
    signed char iCurrentCampaign;                           // +0x0001
    bool bIsCheater;                                        // +0x0002
    unsigned char bSecretActive;                            // +0x0003
    unsigned char bCustomCampaign;                          // +0x0004
    int NumMapRegions;                                      // +0x0005
    char CampaignFilename[61];                              // +0x0009
    unsigned char bScenarioChoosable[8];                    // +0x0046
    unsigned char bMapChoosable[32];                        // +0x004e
    // Retail t_campaign_state::read copies this byte directly into the current
    // record's bool. An unsigned-char source makes VC6 insert test/setne.
    bool bMapWon[8][32];                                    // +0x006e
    short iCurDays[8][32];                                  // +0x016e
    short score[8][32];                                     // +0x036e
    // The old record has eight slots (the last at +0x0575).
    // Retail promotion copies only the seven built-in campaign flags. The
    // Chinese SoD 3.1 loop (0x4f5ab0) copies each byte into the current
    // record's bool without a test, so these are bools as well.
    bool bCampaignCompleted[8];                             // +0x056e
    int briefing_choice;                                    // +0x0576
    LegacyCampaignMapTraits map_traits[8][32];              // +0x057a
    LegacyCampaignArtifactRequirement carryover_artifact;   // +0x207a
    LegacyCampaignHero carryover_pool[2][8];                // +0x207f
    signed char carryover_pool_size[2];                     // +0x669f
    signed char assigned_carryover[8];                      // +0x66a1
};
SIZE(LegacyCampaignSave, 0x66a9);
#pragma pack(pop)

#endif  // HOMM3_CUSTOMCAMPAIGN_LEGACY_H
