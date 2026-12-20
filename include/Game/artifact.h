#ifndef HOMM3_ARTIFACT_H
#define HOMM3_ARTIFACT_H

#include "va.h"

#include <assert.h>
#include <bitset>

#include "artifact_type.h"
#include "primaryskill.h"

enum EHeroBackpackLimit {
    HERO_BACKPACK_CAPACITY = 64
};

// artifact.def appends two overlays after the item portraits.
enum EArtifactSlotFrame {
    ARTIFACT_HIGHLIGHT_FRAME = kNumArtifacts,
    ARTIFACT_LOCKED_FRAME
};

enum TArtifactSlot {
    eArtifactSlotAny = -1,  // Equip in the first available slot.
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
    // Shadow of Death adds one equipment slot after the spellbook.
    eArtifactSlotMisc5,
    kNumArtifactSlots,
    kNumRoEArtifactSlots = eArtifactSlotMisc5,
    const_first_artifact_slot = eArtifactSlotHead
};

// Artifact class bits correspond to S, T, N, J and R in ARTRAITS.TXT.
enum {
    ArtifactClassSpecial = 1,
    ArtifactClassTreasure = 2,
    ArtifactClassMinor = 4,
    ArtifactClassMajor = 8,
    ArtifactClassRelic = 0x10
};

struct TArtifactTraits {
    const char* m_name;           // +0x00
    int m_cost;                   // +0x04
    // Index into the shared table of slot masks.
    int m_allowableSlotMask;      // +0x08
    int m_class;          // +0x0c
    const char* m_description;    // +0x10
    // An assembled artifact names its own recipe. A component names the
    // recipe it belongs to. A value of -1 means no recipe.
    int m_comboType;              // +0x14
    int m_targetCombo;            // +0x18
    bool m_disabled;              // +0x1c
    // Removing this artifact requires rebuilding the available-spell list.
    bool m_givesSpells;               // +0x1d

    const std::bitset<kNumArtifactSlots>& getAllowableSlots() const;
};
SIZE(TArtifactTraits, 32);

// ARTSLOTS.TXT names each equipment slot. Its type is the first
// allowable-slot mask containing that position.
struct TArtifactSlotTraits {
    const char* m_name;
    int m_type;
};
SIZE(TArtifactSlotTraits, 8);

// Each class is built from a separate slot mask.
//
// Evidence: SoD 0x48dad0 constructs a mask from a bitset. Mac 0x5ba74
// and Windows 0x44cc00 show the extra temporary for each entry.
struct TArtifactSlotMask : public std::bitset<kNumArtifactSlots> {
    TArtifactSlotMask(const std::bitset<kNumArtifactSlots>& slots) : std::bitset<kNumArtifactSlots>(slots) {}
};
SIZE(TArtifactSlotMask, 4);

// A class can cover several equipment slots, such as both rings.
const int kNumArtifactSlotClasses = 15;

// Shared equipment masks, indexed by TArtifactTraits::m_allowableSlotMask.
DATA(0x00693898)
extern const TArtifactSlotMask aArtifactSlotMasks[kNumArtifactSlotClasses];

inline const std::bitset<kNumArtifactSlots>& TArtifactTraits::getAllowableSlots() const
{
    return aArtifactSlotMasks[m_allowableSlotMask];
}

// The recipe table and the saved game's mask of offered combinations
// have one entry per assembled artifact.
const int kNumCombinationArtifacts = 12;
const int NO_ARTIFACT_COMBINATION = -1;

// An artifact ID identifies an item. A combination number selects a row.
// Each component has a bit in that row and points back to it. For example,
//
//     Amulet of the Undertaker --+
//     Vampire's Cowl ------------+--> recipe 1 --> Cloak of the Undead King
//     Dead Man's Boots ----------+
//
//     m_targetCombo = 1          m_components      m_comboType = 1
//
// The assembled cost is the sum of the component costs.
//
// Evidence: At 0x48d7f0 in Chinese SoD the constructor's name must
// fall in bucket 4523. TArtifactComboTraits(TArtifact, const
// std::bitset<144>&) fits both hash-table sizes. The name is inferred
// from the other traits records and the constructor's two arguments.
struct TArtifactComboTraits {
    TArtifactComboTraits(TArtifact id, const std::bitset<kNumArtifacts>& usedComponents)
        : m_artifactId(id), m_components(usedComponents) {}

    TArtifact m_artifactId;             // +0x00
    std::bitset<kNumArtifacts> m_components;
};
SIZE(TArtifactComboTraits, 24);

bool InitializeArtifactTraitsTable();

extern const TArtifactTraits (&akArtifactTraits)[kNumArtifacts];
extern const TArtifactComboTraits* g_combinationArtifacts;
extern const TArtifactSlotTraits (&akArtifactSlotTraits)[kNumArtifactSlots];

// The slot class selects a mask of allowed equipment positions.
//
// Evidence: Loki h3maped 0x8365060 checks the artifact and slot indices
// against the older limits of 127 and 18. SoD 0x57b5c0 reads a 19-bit mask.
DC_ADDRESS(0x037d88, 0x2c)
DC_LOC(229, 5)
inline bool artifactAllowedInSlot(TArtifact artifact, TArtifactSlot slot)
{
    assert(artifact >= 0 && artifact < kNumArtifacts);
    assert(slot >= 0 && slot < kNumArtifactSlots);
    return akArtifactTraits[artifact].getAllowableSlots()[slot];
}

struct type_artifact;
extern const type_artifact blacksmithArtifactType[];

// One adjustment for each primary skill.
extern const signed char g_artifactPrimarySkillBonuses[][kNumPrimarySkills];

#endif  /* HOMM3_ARTIFACT_H */
