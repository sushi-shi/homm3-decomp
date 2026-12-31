#ifndef HOMM3_ARTIFACT_H
#define HOMM3_ARTIFACT_H

#include <assert.h>
#include <bitset>

#include "fixed_ints.h"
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
    const char* m_name;
    i32 m_cost;
    // Index into the shared table of slot masks.
    i32 m_allowableSlotMask;
    i32 m_class;
    const char* m_description;
    // An assembled artifact names its own recipe. A component names the
    // recipe it belongs to. A value of -1 means no recipe.
    i32 m_comboType;
    i32 m_targetCombo;
    bool m_disabled;
    // Removing this artifact requires rebuilding the available-spell list.
    bool m_givesSpells;

    const std::bitset<kNumArtifactSlots>& getAllowableSlots() const;
};

// ARTSLOTS.TXT names each equipment slot. Its type is the first
// allowable-slot mask containing that position.
struct TArtifactSlotTraits {
    const char* m_name;
    i32 m_type;
};

// Each class is built from a separate slot mask.
struct TArtifactSlotMask : public std::bitset<kNumArtifactSlots> {
    TArtifactSlotMask(const std::bitset<kNumArtifactSlots>& slots) : std::bitset<kNumArtifactSlots>(slots) {}
};

// A class can cover several equipment slots, such as both rings.
const i32 kNumArtifactSlotClasses = 15;

// Shared equipment masks, indexed by TArtifactTraits::m_allowableSlotMask.
extern const TArtifactSlotMask aArtifactSlotMasks[kNumArtifactSlotClasses];

inline const std::bitset<kNumArtifactSlots>& TArtifactTraits::getAllowableSlots() const
{
    return aArtifactSlotMasks[m_allowableSlotMask];
}

// The recipe table and the saved game's mask of offered combinations
// have one entry per assembled artifact.
// The original mask occupies two bytes. Four additional recipes can
// coexist with it without changing player serialization.
const i32 kNumStockCombinations = 12;
const i32 kNumCombinationArtifacts = 16;
const i32 NO_ARTIFACT_COMBINATION = -1;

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
struct TArtifactComboTraits {
    TArtifactComboTraits() : m_artifactId(eArtifactNone) {}
    TArtifactComboTraits(TArtifact id, const std::bitset<kNumArtifactTypes>& usedComponents)
        : m_artifactId(id), m_components(usedComponents) {}

    TArtifact m_artifactId;
    std::bitset<kNumArtifactTypes> m_components;
};

bool InitializeArtifactTraitsTable();
// Take the names of the selected language; keep the numbers.
void RefreshArtifactTraitsText();

extern const TArtifactTraits (&akArtifactTraits)[kNumArtifactTypes];
extern const TArtifactComboTraits* g_combinationArtifacts;
extern const TArtifactSlotTraits (&akArtifactSlotTraits)[kNumArtifactSlots];

// The slot class selects a mask of allowed equipment positions.
inline bool artifactAllowedInSlot(TArtifact artifact, TArtifactSlot slot)
{
    assert(artifact >= 0 && artifact < kNumArtifactTypes);
    assert(slot >= 0 && slot < kNumArtifactSlots);
    return akArtifactTraits[artifact].getAllowableSlots()[slot];
}

struct type_artifact;
extern const type_artifact blacksmithArtifactType[];

// One adjustment for each primary skill.
extern const i8 g_artifactPrimarySkillBonuses[][kNumPrimarySkills];

#endif
