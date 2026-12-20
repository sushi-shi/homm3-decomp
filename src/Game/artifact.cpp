// Artifact traits, equipment slots and combination recipes.
#include "va.h"

#include <algorithm>
#include <assert.h>
#include <bitset>
#include <functional>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "artifact.h"

#include "const_bitset_iterator.h"
#include "autoarrayptr.h"
#include "resourceptr.h"
#include "resourcemanager.h"
#include "textresource.h"

namespace {

// artraits.txt lists equipment in reverse order starting with the
// spellbook. The fifth miscellaneous slot follows the war machines.
DATA(0x0063b940)
static const int g_artifactSlotColumnBits[kNumArtifactSlots] = {
    eArtifactSlotSpellbook,
    eArtifactSlotWarMachine4, eArtifactSlotWarMachine3,
    eArtifactSlotWarMachine2, eArtifactSlotWarMachine1,
    eArtifactSlotMisc5, eArtifactSlotMisc4, eArtifactSlotMisc3,
    eArtifactSlotMisc2, eArtifactSlotMisc1,
    eArtifactSlotFeet, eArtifactSlotLeftRing, eArtifactSlotRightRing,
    eArtifactSlotTorso, eArtifactSlotLeftHand, eArtifactSlotRightHand,
    eArtifactSlotNeck, eArtifactSlotShoulders, eArtifactSlotHead
};

DATA(0x0063b98c)
static const int g_disabledArtifacts[] = {
    eArtifactDiplomatsSuit,
    eArtifactMiredInNeutrality,
    eArtifactIronfistOfTheOgre
};

DATA(0x0063b998)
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

DATA(0x00694bf8)
TArtifactSlotTraits aArtifactSlotTraitsImp[kNumArtifactSlots];

DATA(0x006939f8)
static TArtifactTraits aArtifactTraitsImp[kNumArtifacts];

} // namespace

// Evidence: All three Windows programs emit the two mask builders before
// the table initializers. VC6 would defer a file-static builder until
// after its first caller.
VA(0x0044c720, 0x10B)
MAC_ADDRESS(0x05a534, 0xdc)
std::bitset<kNumArtifactSlots> makeArtifactSlotMask(unsigned count, ...)
{
    std::bitset<kNumArtifactSlots> mask;
    va_list slots;
    va_start(slots, count);
    try {
        while (count > 0) {
            int slot = va_arg(slots, int);
            mask[slot] = true;
            --count;
        }
    } catch (...) {
        va_end(slots);
        throw;
    }
    va_end(slots);
    return mask;
}

VA(0x0044c830, 0x122)
MAC_ADDRESS(0x05a610, 0xfc)
std::bitset<kNumArtifacts> makeArtifactComponentMask(unsigned count, ...)
{
    std::bitset<kNumArtifacts> mask;
    va_list components;
    va_start(components, count);
    try {
        while (count > 0) {
            int component = va_arg(components, int);
            mask[component] = true;
            --count;
        }
    } catch (...) {
        va_end(components);
        throw;
    }
    va_end(components);
    return mask;
}

namespace {

// Each combination consumes the components in its mask.
DATA(0x006938d8)
const TArtifactComboTraits kCombinationArtifacts[kNumCombinationArtifacts] = {
    TArtifactComboTraits(eArtifactAngelicAlliance,
        makeArtifactComponentMask(6,
            eArtifactHelmOfHeavenlyEnlightenment,
            eArtifactCelestialNecklaceOfBliss,
            eArtifactSwordOfJudgement,
            eArtifactArmorOfWonder,
            eArtifactSandalsOfTheSaint,
            eArtifactLionsShieldOfCourage)),
    TArtifactComboTraits(eArtifactCloakOfTheUndeadKing,
        makeArtifactComponentMask(3,
            eArtifactAmuletOfTheUndertaker,
            eArtifactVampiresCowl,
            eArtifactDeadMansBoots)),
    TArtifactComboTraits(eArtifactElixirOfLife,
        makeArtifactComponentMask(3,
            eArtifactRingOfLife,
            eArtifactVialOfLifeblood,
            eArtifactRingOfVitality)),
    TArtifactComboTraits(eArtifactArmorOfTheDamned,
        makeArtifactComponentMask(4,
            eArtifactSkullHelmet,
            eArtifactBlackshardOfTheDeadKnight,
            eArtifactRibCage,
            eArtifactShieldOfTheYawningDead)),
    TArtifactComboTraits(eArtifactStatueOfLegion,
        makeArtifactComponentMask(5,
            eArtifactLegsOfLegion,
            eArtifactHipsOfLegion,
            eArtifactTorsoOfLegion,
            eArtifactArmsOfLegion,
            eArtifactHeadOfLegion)),
    TArtifactComboTraits(eArtifactPowerOfTheDragonFather,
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
    TArtifactComboTraits(eArtifactTitansThunder,
        makeArtifactComponentMask(4,
            eArtifactThunderHelmet,
            eArtifactTitansGladius,
            eArtifactTitansCuirass,
            eArtifactSentinelsShield)),
    TArtifactComboTraits(eArtifactAdmiralsHat,
        makeArtifactComponentMask(2,
            eArtifactSeaCaptainsHat,
            eArtifactNecklaceOfOceanGuidance)),
    TArtifactComboTraits(eArtifactBowOfTheSharpshooter,
        makeArtifactComponentMask(3,
            eArtifactBowOfElvenCherrywood,
            eArtifactBowstringOfTheUnicornsMane,
            eArtifactAngelFeatherArrows)),
    TArtifactComboTraits(eArtifactWizardsWell,
        makeArtifactComponentMask(3,
            eArtifactCharmOfMana,
            eArtifactTalismanOfMana,
            eArtifactMysticOrbOfMana)),
    TArtifactComboTraits(eArtifactRingOfTheMagi,
        makeArtifactComponentMask(3,
            eArtifactCollarOfConjuring,
            eArtifactCapeOfConjuring,
            eArtifactRingOfConjuring)),
    TArtifactComboTraits(eArtifactCornucopia,
        makeArtifactComponentMask(4,
            eArtifactEverpouringVialOfMercury,
            eArtifactEverflowingCrystalCloak,
            eArtifactRingOfInfiniteGems,
            eArtifactEversmokingRingOfSulfur)),
};

VA_COMPGEN(0x0044c960, 0x298, STATIC_CTOR, kCombinationArtifacts)

} // namespace

// The first entry allows no slots. Rings share a mask, as do the five
// miscellaneous positions. Every other slot has a mask of its own.
//
// Evidence: Mac 0x5ba74 constructs two temporaries per entry and the
// game keeps the empty mask's _Tidy call at 0x44cc09. A plain bitset
// array expands it, even with a templated builder or an explicit cast.
DATA(0x00693898)
const TArtifactSlotMask aArtifactSlotMasks[kNumArtifactSlotClasses] = {
    TArtifactSlotMask(std::bitset<kNumArtifactSlots>()),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotHead)),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotShoulders)),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotNeck)),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotRightHand)),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotLeftHand)),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotTorso)),
    TArtifactSlotMask(makeArtifactSlotMask(2,
        eArtifactSlotRightRing, eArtifactSlotLeftRing)),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotFeet)),
    TArtifactSlotMask(makeArtifactSlotMask(5,
        eArtifactSlotMisc1, eArtifactSlotMisc2, eArtifactSlotMisc3,
        eArtifactSlotMisc4, eArtifactSlotMisc5)),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotWarMachine1)),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotWarMachine2)),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotWarMachine3)),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotWarMachine4)),
    TArtifactSlotMask(makeArtifactSlotMask(1, eArtifactSlotSpellbook)),
};

VA_COMPGEN(0x0044cc00, 0x145, STATIC_CTOR, aArtifactSlotMasks)

DATA(0x00660b64)
const TArtifactSlotTraits (&akArtifactSlotTraits)[kNumArtifactSlots] = aArtifactSlotTraitsImp;

DATA(0x00660b68)
const TArtifactTraits (&akArtifactTraits)[kNumArtifacts] = aArtifactTraitsImp;

DATA(0x00660b6c)
const TArtifactComboTraits* g_combinationArtifacts = kCombinationArtifacts;

// Load each sheet into a separate string buffer so the text survives
// the spreadsheet. Derive a combination's cost from its components
// and record the recipe on each component.
//
// Evidence: SoD 3.1 /Od 0x48db00 parses each row in the loop. Loki
// Artifact.cpp 113, 114 and 163 check the ID, size and special class.
// The fifth miscellaneous slot shifts the class column from 20 to 21
// and the row minimum from 22 to 23.
//
// Evidence: A separate row helper stays out of line in the map editor. strcpy
// scans each string twice under VC6. All three Windows builds scan
// once and load the class letter once. Mac 0x5a9a0 uses the bitset
// reference proxy and 0x5abcc constructs each end iterator at its use.
VA_AT(h3maped, 0x004036a8, 0x457)
VA_AT(h3ccmped, 0x004028d0, 0x5f7)
VA(0x0044cd50, 0x5E8)
DC_ADDRESS(0x04fec0, 0x126)
MAC_ADDRESS(0x05a70c, 0x7ec)
DC_LOC(56, 53)
bool InitializeArtifactTraitsTable()
{
    const int kFirstArtifactRow = 2;
    const int kNameColumn = 0;
    const int kCostColumn = 1;
    const int kFirstSlotColumn = 2;
    const int kNumSlotColumns = kNumArtifactSlots;
    const int kClassColumn = kFirstSlotColumn + kNumSlotColumns;
    const int kDescriptionColumn = kClassColumn + 1;
    {
        TResourcePtr<TSpreadsheetResource> traitsSheet(
            ResourceManager::GetSpreadsheet(
                DATA_COMPGEN(0x00660b80, artifactTraitsSpreadsheetName,
                             "artraits.txt")));
        if (traitsSheet.get() == NULL
            || traitsSheet->GetNumberOfRows() < kFirstArtifactRow + kNumArtifacts) {
            return false;
        }

        unsigned stringBytes = 0;
        int id;
        for (id = 0; id < kNumArtifacts; ++id) {
            stringBytes += strlen(traitsSheet->GetSpreadsheet(
                id + kFirstArtifactRow, kNameColumn))
                + strlen(traitsSheet->GetSpreadsheet(
                    id + kFirstArtifactRow, kDescriptionColumn)) + 2;
        }

        DATA_COMPGEN_GUARD(0x006938d4, artifactStringsGuard, pAutoStringBuffer)

        VA_COMPGEN(0x0044d360, 0x16, STATIC_DTOR, pAutoStringBuffer)
        VA_COMPGEN_AT(h3maped, 0x00403b15, 0x16, STATIC_DTOR, pAutoStringBuffer)
        VA_COMPGEN_AT(h3ccmped, 0x00402ef0, 0x16, STATIC_DTOR, pAutoStringBuffer)
        DATA(0x00694c90)
        static TAutoArrayPtr<char> pAutoStringBuffer(new char[stringBytes]);
        if (pAutoStringBuffer.get() == NULL)
            return false;

        char* destination = pAutoStringBuffer.get();
        for (id = 0; id < kNumArtifacts; ++id) {
            const TSpreadsheetResource::TStringVector& resource =
                traitsSheet->GetRow(id + kFirstArtifactRow);
            assert(id >= 0 && id < kNumArtifacts);
            assert(resource.size() >= kDescriptionColumn + 1);
            TArtifactTraits& traits = aArtifactTraitsImp[id];
            const char* source = resource[kNameColumn];
            int length = strlen(source) + 1;
            memcpy(destination, source, length);
            traits.m_name = destination;
            destination += length;

            source = resource[kDescriptionColumn];
            length = strlen(source) + 1;
            memcpy(destination, source, length);
            traits.m_description = destination;
            destination += length;

            traits.m_cost = atoi(resource[kCostColumn]);
            std::bitset<kNumArtifactSlots> allowableSlots;
            for (int column = 0; column < kNumSlotColumns; ++column) {
                int resourceColumn = column + kFirstSlotColumn;
                int bit = g_artifactSlotColumnBits[column];
                allowableSlots[bit] = resource[resourceColumn][0] != 0
                    && resource[resourceColumn][0] != ' ';
            }
            int mask;
            for (mask = 0; true; ++mask)
                if (allowableSlots == aArtifactSlotMasks[mask])
                    break;
            traits.m_allowableSlotMask = mask;
            char artifactClass = *resource[kClassColumn];
            if (artifactClass == 'R')
                traits.m_class = ArtifactClassRelic;
            else if (artifactClass == 'J')
                traits.m_class = ArtifactClassMajor;
            else if (artifactClass == 'N')
                traits.m_class = ArtifactClassMinor;
            else if (artifactClass == 'T')
                traits.m_class = ArtifactClassTreasure;
            else {
                assert(*resource[kClassColumn] == 'S');
                traits.m_class = ArtifactClassSpecial;
            }
            traits.m_comboType = NO_ARTIFACT_COMBINATION;
            traits.m_targetCombo = NO_ARTIFACT_COMBINATION;
            traits.m_disabled = false;
            traits.m_givesSpells = false;
        }
    }

    for (unsigned disabled = 0;
         disabled < sizeof(g_disabledArtifacts) / sizeof(g_disabledArtifacts[0]);
         ++disabled)
        aArtifactTraitsImp[g_disabledArtifacts[disabled]].m_disabled = true;
    for (unsigned spellGiving = 0;
         spellGiving < sizeof(g_spellGivingArtifacts) / sizeof(g_spellGivingArtifacts[0]);
         ++spellGiving)
        aArtifactTraitsImp[g_spellGivingArtifacts[spellGiving]].m_givesSpells = true;

    for (int combo = 0; combo < kNumCombinationArtifacts; ++combo) {
        const TArtifactComboTraits& combination =
            g_combinationArtifacts[combo];
        TArtifactTraits& assembled =
            aArtifactTraitsImp[combination.m_artifactId];
        assembled.m_comboType = combo;
        assembled.m_cost = 0;
        bitset_const_iterator_type<kNumArtifacts> current =
            begin(combination.m_components);
        for (;;) {
            current = std::find_if(current, end(combination.m_components),
                                   std::bind2nd(std::not_equal_to<bool>(), false));
            if (current == end(combination.m_components))
                break;
            int component = current - begin(combination.m_components);
            TArtifactTraits& componentTraits = aArtifactTraitsImp[component];
            componentTraits.m_targetCombo = combo;
            assembled.m_cost += componentTraits.m_cost;
            ++current;
        }
    }

    {
        TResourcePtr<TSpreadsheetResource> slotsSheet(
            ResourceManager::GetSpreadsheet(
                DATA_COMPGEN(0x00660b70, artifactSlotsSpreadsheetName,
                             "artslots.txt")));
        if (slotsSheet.get() == NULL
            || slotsSheet->GetNumberOfRows() < kNumArtifactSlots) {
            return false;
        }

        unsigned stringBytes = 0;
        int slot;
        for (slot = 0; slot < kNumArtifactSlots; ++slot)
            stringBytes += strlen(slotsSheet->GetSpreadsheet(slot, 0)) + 1;

        VA_COMPGEN(0x0044d340, 0x16, STATIC_DTOR, pAutoStringBuffer)
        VA_COMPGEN_AT(h3maped, 0x00403aff, 0x16, STATIC_DTOR, pAutoStringBuffer)
        VA_COMPGEN_AT(h3ccmped, 0x00402ed0, 0x16, STATIC_DTOR, pAutoStringBuffer)
        DATA(0x00694c98)
        static TAutoArrayPtr<char> pAutoStringBuffer(new char[stringBytes]);
        if (pAutoStringBuffer.get() == NULL)
            return false;

        char* destination = pAutoStringBuffer.get();
        for (slot = 0; slot < kNumArtifactSlots; ++slot) {
            const char* source = slotsSheet->GetSpreadsheet(slot, 0);
            int length = strlen(source) + 1;
            memcpy(destination, source, length);
            aArtifactSlotTraitsImp[slot].m_name = destination;
            destination += length;

            int mask;
            for (mask = 0; true; ++mask)
                if (aArtifactSlotMasks[mask][slot])
                    break;
            aArtifactSlotTraitsImp[slot].m_type = mask;
        }
    }
    return true;
}

VA_COMPGEN(0x0044D380, 0x60, BITSET_SET, Bitset19)

VA_COMPGEN(0x0044d3e0, 0x17, BITSET_TIDY, Bitset19)

VA_COMPGEN(0x0044d400, 0xCB, BITSET_XRAN, Bitset19)
