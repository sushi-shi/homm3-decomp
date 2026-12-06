#ifndef HOMM3_ARTIFACT_H
#define HOMM3_ARTIFACT_H

#include <assert.h>
#include <bitset>

#include "artifact_type.h"

enum TArtifactSlot {
    eArtifactSlotHead = 0,
    eArtifactSlotShoulders,
    eArtifactSlotNeck,
    eArtifactSlotRightHand,
    eArtifactSlotLeftHand,
    eArtifactSlotTorso,
    eArtifactSlotRightRing,
    eArtifactSlotLeftRing,
    eArtifactSlotFeet,
    eArtifactSlotMisc1,
    eArtifactSlotMisc2,
    eArtifactSlotMisc3,
    eArtifactSlotMisc4,
    eArtifactSlotWarMachine1,
    eArtifactSlotWarMachine2,
    eArtifactSlotWarMachine3,
    eArtifactSlotWarMachine4,
    eArtifactSlotSpellbook,
    // Complete's fifth misc position follows the spellbook, so its
    // equipped arrays and slot masks are kNumArtifactSlots + 1 long
    // (NH3API MAX_ARTIFACT_SLOTS_SOD); a separate enumerator for that
    // count reschedules advManager::DoCombat.
    kNumArtifactSlots,
    const_first_artifact_slot = eArtifactSlotHead
};

// The per-artifact traits record.
enum {
    ArtifactClassSpecial = 1,
    ArtifactClassTreasure = 2,
    ArtifactClassMinor = 4,
    ArtifactClassMajor = 8,
    ArtifactClassRelic = 0x10
};

struct TArtifactTraits {
    // armyGroup::get_luck_description indexes artifact 0x55 at stride
    // 0x20 and passes +0 directly to format_string: the display name.
    const char* m_name;
    int m_cost;
    // Equipped-slot class. remove_artifact compares this between the
    // combination artifact and each component, then uses it to index the
    // hero's per-slot equipped counts.
    int m_allowableSlotMask;
    int m_class;
    const char* m_description;
    // comboType is set on an assembled artifact; targetCombo is set on each
    // component. Both are indices into gCombinationArtifacts, or -1.
    int m_comboType;
    int m_targetCombo;
    unsigned char m_disabled;
    // Removing this artifact requires rebuilding the available-spell list.
    bool m_givesSpells;
};

// The artslots.txt table: 19 display names paired with the first of the 15
// allowable-slot masks containing that physical equipment slot.
struct TArtifactSlotTraits {
    const char* m_name;
    int m_type;
};

// The combination-artifact record. This is the record used by the
// artifact table and all its consumers.
struct TCombinationArtifact {
    // The cinit builds each of the twelve records in a 24-byte stack
    // temporary - the id dword stored FIRST, then the component builder's
    // five-word result copied in behind it.
    TCombinationArtifact(int id, const std::bitset<kNumArtifacts>& usedComponents)
        : m_artifactId(id), m_components(usedComponents) {}

    int m_artifactId;
    std::bitset<kNumArtifacts> m_components;
};

// One allowable-slot class: the slots an artifact of that class may occupy.
// Like TCombinationArtifact, each table entry is constructed from a
// separately built mask. Readers use each entry as the bitset itself, as the
// game-context table's readers must (see gamecontext.cpp); a bitset member
// here leaves the hero and swapmgr readers unchanged.
struct TArtifactSlotMask : public std::bitset<kNumArtifactSlots + 1> {
    TArtifactSlotMask(const std::bitset<kNumArtifactSlots + 1>& slots) : std::bitset<kNumArtifactSlots + 1>(slots) {}
};

// Cinit-owned tables consumed by artifact.cpp's ordinary source body.
extern const TArtifactSlotMask g_artifactSlotMasks[15];
extern const TCombinationArtifact g_combinationArtifactTable[12];

extern const TArtifactTraits (&akArtifactTraits)[kNumArtifacts];
extern const TCombinationArtifact* g_combinationArtifacts;
extern const TArtifactSlotTraits (&akArtifactSlotTraits)[19];

inline bool artifactAllowedInSlot(TArtifact artifact, TArtifactSlot slot)
{
    assert(artifact >= 0 && artifact < kNumArtifacts);
    assert(slot >= 0 && slot < kNumArtifactSlots);
    const std::bitset<kNumArtifactSlots + 1>& allowable =
        g_artifactSlotMasks[akArtifactTraits[artifact].m_allowableSlotMask];
    return allowable[slot];
}

// The record itself is completed by hero.h.
struct type_artifact;
extern const type_artifact blacksmithArtifactType[];

// Four signed primary-skill deltas per artifact. remove_artifact walks
// all 144 rows when dismantling a combination. The one-past-end address
// coincides with the start of GetLuck's separate luck_bonus table.
extern const signed char g_artifactPrimarySkillBonuses[][4];

#endif
