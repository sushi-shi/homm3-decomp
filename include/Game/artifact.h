#ifndef HOMM3_ARTIFACT_H
#define HOMM3_ARTIFACT_H

#include "va.h"

#include <assert.h>
#include <bitset>

#include "artifact_type.h"

// Dreamcast's public wearable-position type. Complete adds a nineteenth
// equipped position, but retains the same dword parameter ABI and may pass
// that retail-only ordinal through functions which use this shared type.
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
    // The Dreamcast count. Complete's fifth misc position follows the
    // spellbook, so its equipped arrays and slot masks are
    // kNumArtifactSlots + 1 long (NH3API MAX_ARTIFACT_SLOTS_SOD); a
    // separate enumerator for that count reschedules advManager::DoCombat.
    kNumArtifactSlots,
    const_first_artifact_slot = eArtifactSlotHead
};

// The per-artifact traits record. The 32-byte STRIDE is byte-proven by
// hero::IsWieldingArtifact's `shl esi,5` index, and +0x18 by the same
// body: it holds the index (into g_combinationArtifacts) of the
// combination this piece belongs to, -1 when the artifact is not a
// component of one.
// The DC's own TArtifactTraits (NB11 member records) is only
// 20 bytes - m_name 0, m_cost 4, m_allowableSlotMask 8, m_class 12,
// m_description 16 - i.e. the AB-era record without the Shadow of Death
// combination column. Retail's artraits.txt parser at 0x44cd50 independently
// confirms every DC-era member at the same offset, then writes the four
// Complete-era fields at +0x14..+0x1d. hero::remove_artifact corroborates the
// allowable-slot class, combination indices and spell-list flag.
// The artifact classes artraits.txt names by letter: S(pecial),
// T(reasure), N (minor), J (major), R(elic), as m_class bits. Loki's
// asserts spell ArtifactClassSpecial; the other four follow it.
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
    const char* m_name;           // +0x00
    int m_cost;                   // +0x04
    // Equipped-slot class. remove_artifact compares this between the
    // combination artifact and each component, then uses it to index the
    // hero's per-slot equipped counts.
    int m_allowableSlotMask;      // +0x08
    int m_class;          // +0x0c
    const char* m_description;    // +0x10
    // comboType is set on an assembled artifact; targetCombo is set on each
    // component. Both are indices into gCombinationArtifacts, or -1.
    int m_comboType;              // +0x14
    int m_targetCombo;            // +0x18
    // bool: SoD 3.1 game::load_map (/Od 0x547cb7) copies it into the bool
    // reservedArtifactInfo with a plain byte move, no conversion.
    bool m_disabled;              // +0x1c
    // Removing this artifact requires rebuilding the available-spell list.
    bool m_givesSpells;               // +0x1d

    // The slots this artifact's class may occupy, from the shared mask
    // table below. The name is inferred.
    //
    // Evidence: SoD 3.1 /Od 0x57b600, called by artifactAllowedInSlot
    // (0x57b5c0).
    const std::bitset<kNumArtifactSlots + 1>& getAllowableSlots() const;
};
SIZE(TArtifactTraits, 32);

// The retail artslots.txt table: 19 display names paired with the first of
// the 15 allowable-slot masks containing that physical equipment slot.
// Its 8-byte stride and both fields are written by 0x44cd50; the public name
// is preserved by the retail symbol at 0x660b64.
struct TArtifactSlotTraits {
    const char* m_name;
    int m_type;
};
SIZE(TArtifactSlotTraits, 8);

// SoD instantiates the 19-slot mask before the 144-artifact mask
// (mutable subscripts at 0x48e6a0 and 0x48e7c0).
// One allowable-slot class: the slots an artifact of that class may occupy.
// Like TCombinationArtifact, each table entry is constructed from a
// separately built mask. The cinit at 0x44cc00 proves the one-argument
// constructor: its sixteen inline candidate sites divide the budget so that
// the empty entry's nested bitset::_Tidy stays a call (0x44cc09), which a
// plain bitset array expands. Mac 0x5ba74..0x5bbe0 reserves the matching
// second stack temporary per entry (0x108, 0x100, 0xf8, ...), as CodeWarrior
// does for this type and not for bitset elements. Readers use each entry as
// the bitset itself, as the game-context table's readers must (see
// gamecontext.cpp); a bitset member here leaves the hero and swapmgr readers
// unchanged. The original type name is unknown.
struct TArtifactSlotMask : public std::bitset<kNumArtifactSlots + 1> {
    TArtifactSlotMask(const std::bitset<kNumArtifactSlots + 1>& slots) : std::bitset<kNumArtifactSlots + 1>(slots) {}
};
SIZE(TArtifactSlotMask, 4);

// Shared equipment masks, indexed by TArtifactTraits::m_allowableSlotMask.
DATA(0x00693898)
extern const TArtifactSlotMask aArtifactSlotMasks[15];

inline const std::bitset<kNumArtifactSlots + 1>& TArtifactTraits::getAllowableSlots() const
{
    return aArtifactSlotMasks[m_allowableSlotMask];
}

// The recipe table and the saved game's mask of offered combinations
// have one entry per assembled artifact.
const int kNumCombinationArtifacts = 12;

// The combination-artifact record. The 24-byte stride is byte-proven by
// IsWieldingArtifact's `lea r,[id + 2*id]` / `[base + 8*r]` chain, and
// +0x00 by the same body - it is the assembled artifact's own id, which
// IsWieldingArtifact recurses on. The remaining 20 bytes are the
// component mask the four retail-only combination bodies at
// 0x4dbe80..0x4dc100 walk as a bitset<144> (five dwords). This is the
// canonical record used by the artifact table and all its consumers.
struct TCombinationArtifact {
    // The cinit at 0x44c960 builds each of the twelve records in a 24-byte
    // stack temporary - the id dword stored FIRST, then the component
    // builder's five-word result copied in behind it - and only then
    // `rep movsd`s the whole temporary into the table. That is an inlined
    // two-argument constructor plus the implicit copy, and VC6 cannot
    // spell it any other way: brace initialization of a record carrying a
    // bitset member is a hard C2440 for this compiler.
    TCombinationArtifact(int id, const std::bitset<kNumArtifacts>& usedComponents)
        : m_artifactId(id), m_components(usedComponents) {}

    int m_artifactId;             // +0x00
    std::bitset<kNumArtifacts> m_components;
};
SIZE(TCombinationArtifact, 24);

bool InitializeArtifactTraitsTable();

// DC akArtifactTraits and akArtifactSlotTraits are references to const arrays
// of 127/18 records. Complete extends those domains to 144/19; its reference
// cells at 0x660b68/0x660b64 point to storage at 0x6939f8/0x694bf8.
// Preserve that reference-to-array interface with the Complete-era bounds.
// The combination table is Complete-only; its inferred pointer interface is
// independent of the two DC declarations. artifact.cpp owns all three tables.
extern const TArtifactTraits (&akArtifactTraits)[kNumArtifacts];
extern const TCombinationArtifact* g_combinationArtifacts;
extern const TArtifactSlotTraits (&akArtifactSlotTraits)[19];

// DC233 indexes the artifact's bitset18 with operator[]. Complete replaces
// that inline mask with a slot-class index into bitset19; the primitive
// survives as the initial mask test in hero::canReplaceArtifactInSlot. The
// richer hero member also checks displaced/combination artifacts.
DC_ADDRESS(0x037d88, 0x2c)
DC_LOC(229, 5)
inline bool artifactAllowedInSlot(TArtifact artifact, TArtifactSlot slot)
{
    assert(artifact >= 0 && artifact < kNumArtifacts);
    assert(slot >= 0 && slot < kNumArtifactSlots);
    return akArtifactTraits[artifact].getAllowableSlots()[slot];
}

// Retail .data 0x6aa9f8, defined by townmgr.cpp and consumed by the AI
// town-entry path. The record itself is completed by hero.h; an extern
// array of unknown bound can retain that single owning declaration here.
struct type_artifact;
extern const type_artifact blacksmithArtifactType[];

// Four signed primary-skill deltas per artifact (hero.cpp defines it: it
// opens hero.obj's .rdata). remove_artifact walks all
// 144 rows when dismantling a combination. The one-past-end address
// coincides with the start of GetLuck's separate luck_bonus table.
extern const signed char g_artifactPrimarySkillBonuses[][4];

#endif  /* HOMM3_ARTIFACT_H */
