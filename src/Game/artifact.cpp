// Artifact traits, slot classes and combination recipes. Adjacent bitset
// bodies are Dinkumware COMDATs, not authored game routines.

#include <algorithm>
#include <assert.h>
#include <bitset>
#include <functional>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "artifact.h"

#include "const_bitset_iterator.h"
#include "ownership.h"
#include "resourcemanager.h"
#include "textresource.h"

namespace {
// Column 2 of artraits.txt names the final physical slot, while column 20
// names slot zero. The one exception is column 7, the two-handed weapon
// class (slot 18), which sits between slots 13 and 12 in the file.
static const int g_artifactSlotColumnBits[kNumArtifactSlots + 1] = {
    17, 16, 15, 14, 13, 18, 12, 11, 10, 9,
    8, 7, 6, 5, 4, 3, 2, 1, 0
};

static const int g_disabledArtifacts[] = {
    eArtifactDiplomatsSuit,
    eArtifactMiredInNeutrality,
    eArtifactIronfistOfTheOgre
};

static const int g_spellGivingArtifacts[] = {
    eArtifactSpellScroll,
    eArtifactArmageddonsBlade,
    eArtifactSeaCaptainsHat,
    eArtifactSpellbindersHat,
    eArtifactTomeOfFireMagic,
    eArtifactTomeOfAirMagic,
    eArtifactTomeOfWaterMagic,
    eArtifactTomeOfEarthMagic,
    eArtifactTitansThunder
};

// Complete traits storage. The two recipe/mask cinits below are separate
// table owners.
static TArtifactTraits g_artifactTraitsStorage[kNumArtifacts];

TArtifactSlotTraits aArtifactSlotTraitsImp[kNumArtifactSlots + 1];
} // namespace

// Both helpers have external linkage.
std::bitset<kNumArtifactSlots + 1> makeArtifactSlotMask(unsigned count, ...)
{
    std::bitset<kNumArtifactSlots + 1> mask;
    va_list slots;
    va_start(slots, count);
    try {
        while (count > 0) {
            mask[va_arg(slots, int)] = true;
            --count;
        }
    } catch (...) {
        va_end(slots);
        throw;
    }
    va_end(slots);
    return mask;
}

std::bitset<kNumArtifacts> makeArtifactComponentMask(unsigned count, ...)
{
    std::bitset<kNumArtifacts> mask;
    va_list components;
    va_start(components, count);
    try {
        while (count > 0) {
            mask[va_arg(components, int)] = true;
            --count;
        }
    } catch (...) {
        va_end(components);
        throw;
    }
    va_end(components);
    return mask;
}

// A single ordinary function-template factory preserves both bodies but
// does not fix the slot cinit: its variadic calls still fail the non-EH
// caller-state gate (0x788 versus the ordinary bodies' 0x708).

// Read straight out of the cinit.
const TCombinationArtifact g_combinationArtifactTable[12] = {
    TCombinationArtifact(eArtifactAngelicAlliance,
        makeArtifactComponentMask(6,
            eArtifactHelmOfHeavenlyEnlightenment,
            eArtifactCelestialNecklaceOfBliss,
            eArtifactSwordOfJudgement,
            eArtifactArmorOfWonder,
            eArtifactSandalsOfTheSaint,
            eArtifactLionsShieldOfCourage)),
    TCombinationArtifact(eArtifactCloakOfTheUndeadKing,
        makeArtifactComponentMask(3,
            eArtifactAmuletOfTheUndertaker,
            eArtifactVampiresCowl,
            eArtifactDeadMansBoots)),
    TCombinationArtifact(eArtifactElixirOfLife,
        makeArtifactComponentMask(3,
            eArtifactRingOfLife,
            eArtifactVialOfLifeblood,
            eArtifactRingOfVitality)),
    TCombinationArtifact(eArtifactArmorOfTheDamned,
        makeArtifactComponentMask(4,
            eArtifactSkullHelmet,
            eArtifactBlackshardOfTheDeadKnight,
            eArtifactRibCage,
            eArtifactShieldOfTheYawningDead)),
    TCombinationArtifact(eArtifactStatueOfLegion,
        makeArtifactComponentMask(5,
            eArtifactLegsOfLegion,
            eArtifactHipsOfLegion,
            eArtifactTorsoOfLegion,
            eArtifactArmsOfLegion,
            eArtifactHeadOfLegion)),
    TCombinationArtifact(eArtifactPowerOfTheDragonFather,
        makeArtifactComponentMask(9,
            eArtifactCrownOfDragonTooth,
            eArtifactNecklaceOfDragonteeth,
            eArtifactDragonWingTabard,
            eArtifactRedDragonFlameTongue,
            eArtifactDragonScaleShield,
            eArtifactQuietEyeOfTheDragon,
            eArtifactStillEyeOfTheDragon,
            eArtifactDragonboneGreaves,
            eArtifactDragonScaleArmor)),
    TCombinationArtifact(eArtifactTitansThunder,
        makeArtifactComponentMask(4,
            eArtifactThunderHelmet,
            eArtifactTitansGladius,
            eArtifactTitansCuirass,
            eArtifactSentinelsShield)),
    TCombinationArtifact(eArtifactAdmiralsHat,
        makeArtifactComponentMask(2,
            eArtifactSeaCaptainsHat,
            eArtifactNecklaceOfOceanGuidance)),
    TCombinationArtifact(eArtifactBowOfTheSharpshooter,
        makeArtifactComponentMask(3,
            eArtifactBowOfElvenCherrywood,
            eArtifactBowstringOfTheUnicornsMane,
            eArtifactAngelFeatherArrows)),
    TCombinationArtifact(eArtifactWizardsWell,
        makeArtifactComponentMask(3,
            eArtifactCharmOfMana,
            eArtifactTalismanOfMana,
            eArtifactMysticOrbOfMana)),
    TCombinationArtifact(eArtifactRingOfTheMagi,
        makeArtifactComponentMask(3,
            eArtifactCollarOfConjuring,
            eArtifactCapeOfConjuring,
            eArtifactRingOfConjuring)),
    TCombinationArtifact(eArtifactCornucopia,
        makeArtifactComponentMask(4,
            eArtifactEverpouringVialOfMercury,
            eArtifactEverflowingCrystalCloak,
            eArtifactRingOfInfiniteGems,
            eArtifactEversmokingRingOfSulfur)),
};

// Class 0 is empty; classes 7 and 9 are the ring pair (6, 7) and
// misc/backpack group (9, 10, 11, 12, 18). Each entry is a
// TArtifactSlotMask built from its mask, as the combination table above
// builds TCombinationArtifact records. The empty mask's constructor is the
// first of sixteen depth-2 candidates.
const TArtifactSlotMask g_artifactSlotMasks[15] = {
    TArtifactSlotMask(std::bitset<kNumArtifactSlots + 1>()),
    TArtifactSlotMask(makeArtifactSlotMask(1, 0)),
    TArtifactSlotMask(makeArtifactSlotMask(1, 1)),
    TArtifactSlotMask(makeArtifactSlotMask(1, 2)),
    TArtifactSlotMask(makeArtifactSlotMask(1, 3)),
    TArtifactSlotMask(makeArtifactSlotMask(1, 4)),
    TArtifactSlotMask(makeArtifactSlotMask(1, 5)),
    TArtifactSlotMask(makeArtifactSlotMask(2, 6, 7)),
    TArtifactSlotMask(makeArtifactSlotMask(1, 8)),
    TArtifactSlotMask(makeArtifactSlotMask(5, 9, 10, 11, 12, 18)),
    TArtifactSlotMask(makeArtifactSlotMask(1, 13)),
    TArtifactSlotMask(makeArtifactSlotMask(1, 14)),
    TArtifactSlotMask(makeArtifactSlotMask(1, 15)),
    TArtifactSlotMask(makeArtifactSlotMask(1, 16)),
    TArtifactSlotMask(makeArtifactSlotMask(1, 17)),
};

const TArtifactSlotTraits (&akArtifactSlotTraits)[19] = aArtifactSlotTraitsImp;

const TArtifactTraits (&akArtifactTraits)[kNumArtifacts] = g_artifactTraitsStorage;

const TCombinationArtifact* g_combinationArtifacts = g_combinationArtifactTable;

static inline void InitializeArtifactTraits(int id,
    const TSpreadsheetResource::TStringVector& resource);

// Complete requires 146 rows,
// packs names/descriptions into one owned buffer, derives the slot classes,
// applies disabled/spell/combination metadata, and loads 19 slot names.
//
// The spreadsheet is held only through its TResourcePtr.
bool InitializeArtifactTraitsTable()
{
    {
        TResourcePtr<TSpreadsheetResource> traitsSheet(
            ResourceManager::GetSpreadsheet(
                "artraits.txt"));
        if (!traitsSheet.get() || traitsSheet->GetNumberOfRows() < 146) {
            return false;
        }

        unsigned stringBytes = 0;
        int id;
        for (id = 0; id < kNumArtifacts; ++id) {
            const char* name = traitsSheet->GetSpreadsheet(id + 2, 0);
            const char* description = traitsSheet->GetSpreadsheet(id + 2, 22);
            stringBytes += strlen(description) + strlen(name) + 2;
        }

        static TAutoArrayPtr<char> artifactStrings(new char[stringBytes]);
        if (!artifactStrings.get())
            return false;

        char* destination = artifactStrings.get();
        int row = 2;
        for (id = 0; id < kNumArtifacts; ++id) {
            const TSpreadsheetResource::TStringVector& values =
                traitsSheet->GetRow(row);
            TArtifactTraits& traits = g_artifactTraitsStorage[id];
            const char* source = values[0];
            unsigned length = strlen(source) + 1;
            memcpy(destination, source, length);
            traits.m_name = destination;
            destination += length;

            source = values[22];
            length = strlen(source) + 1;
            memcpy(destination, source, length);
            traits.m_description = destination;
            destination += length;

            InitializeArtifactTraits(id, values);
            ++row;
            traits.m_comboType = -1;
            traits.m_targetCombo = -1;
            traits.m_disabled = 0;
            traits.m_givesSpells = false;
        }
    }

    unsigned artifactId;
    for (artifactId = 0; artifactId < sizeof(g_disabledArtifacts) / sizeof(g_disabledArtifacts[0]); ++artifactId)
        g_artifactTraitsStorage[g_disabledArtifacts[artifactId]].m_disabled = 1;
    for (artifactId = 0; artifactId < sizeof(g_spellGivingArtifacts) / sizeof(g_spellGivingArtifacts[0]); ++artifactId)
        g_artifactTraitsStorage[g_spellGivingArtifacts[artifactId]].m_givesSpells = true;

    int combo;
    for (combo = 0; combo < static_cast<int>(sizeof(g_combinationArtifactTable) / sizeof(g_combinationArtifactTable[0])); ++combo) {
        const TCombinationArtifact& combination =
            g_combinationArtifacts[combo];
        TArtifactTraits& assembled =
            g_artifactTraitsStorage[combination.m_artifactId];
        assembled.m_comboType = combo;
        assembled.m_cost = 0;
        TConstBitsetIterator<kNumArtifacts> current(combination.m_components, 0);
        TConstBitsetIterator<kNumArtifacts> end(combination.m_components, kNumArtifacts);
        for (; (current = std::find_if(current, end,
                    std::bind2nd(std::not_equal_to<bool>(), false))) != end;
             ++current) {
            int component = current.position();
            TArtifactTraits& componentTraits = g_artifactTraitsStorage[component];
            componentTraits.m_targetCombo = combo;
            assembled.m_cost += componentTraits.m_cost;
        }
    }

    TResourcePtr<TSpreadsheetResource> slotsSheet(
        ResourceManager::GetSpreadsheet(
            "artslots.txt"));
    if (!slotsSheet.get() || slotsSheet->GetNumberOfRows() < kNumArtifactSlots + 1) {
        return false;
    }

    unsigned stringBytes = 0;
    int slot;
    for (slot = 0; slot < kNumArtifactSlots + 1; ++slot)
        stringBytes += strlen(slotsSheet->GetRow(slot)[0]) + 1;

    // The editors' placements cannot tell this teardown from
    // artifactStrings' masked twin.
    static TAutoArrayPtr<char> artifactSlotStrings(new char[stringBytes]);
    if (!artifactSlotStrings.get())
        return false;

    char* destination = artifactSlotStrings.get();
    for (slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
        const char* source = slotsSheet->GetRow(slot)[0];
        unsigned length = strlen(source) + 1;
        memcpy(destination, source, length);
        aArtifactSlotTraitsImp[slot].m_name = destination;
        destination += length;

        int mask = 0;
        while (!g_artifactSlotMasks[mask].test(slot))
            ++mask;
        aArtifactSlotTraitsImp[slot].m_type = mask;
    }
    return true;
}

static inline void InitializeArtifactTraits(int id,
    const TSpreadsheetResource::TStringVector& resource)
{
    assert(id >= 0 && id < kNumArtifacts);
    assert(resource.size() >= 23);
    TArtifactTraits& traits = g_artifactTraitsStorage[id];
    std::bitset<kNumArtifactSlots + 1> allowableSlots;
    traits.m_cost = atoi(resource[1]);
    int column;
    for (column = 0; column < kNumArtifactSlots + 1; ++column) {
        int bit = g_artifactSlotColumnBits[column];
        allowableSlots[bit] = resource[column + 2][0] != 0
            && resource[column + 2][0] != ' ';
    }
    int mask = 0;
    while (allowableSlots != g_artifactSlotMasks[mask])
        ++mask;
    traits.m_allowableSlotMask = mask;

    const char* classCell = resource[21];
    if (classCell[0] == 'R')
        traits.m_class = ArtifactClassRelic;
    else if (classCell[0] == 'J')
        traits.m_class = ArtifactClassMajor;
    else if (classCell[0] == 'N')
        traits.m_class = ArtifactClassMinor;
    else if (classCell[0] == 'T')
        traits.m_class = ArtifactClassTreasure;
    else {
        assert(classCell[0] == 'S');
        traits.m_class = ArtifactClassSpecial;
    }
}
