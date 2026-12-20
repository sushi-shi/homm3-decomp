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
#include "expansion.h"

#include "const_bitset_iterator.h"
#include "autoarrayptr.h"
#include "resourceptr.h"
#include "resourcemanager.h"
#include "textresource.h"

namespace {
// artraits.txt lists equipment in reverse order starting with the
// spellbook. The fifth miscellaneous slot follows the war machines.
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

TArtifactSlotTraits aArtifactSlotTraitsImp[kNumArtifactSlots];

static TArtifactTraits aArtifactTraitsImp[kNumArtifactTypes];
} // namespace

namespace Era {
TArtifactTraits (&artifactTable)[kNumArtifactTypes] = aArtifactTraitsImp;
}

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

std::bitset<kNumArtifactTypes> makeArtifactComponentMask(unsigned count, ...)
{
    std::bitset<kNumArtifactTypes> mask;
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
TArtifactComboTraits kCombinationArtifacts[kNumCombinationArtifacts] = {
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
} // namespace

// The first entry allows no slots. Rings share a mask, as do the five
// miscellaneous positions. Every other slot has a mask of its own.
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

const TArtifactSlotTraits (&akArtifactSlotTraits)[kNumArtifactSlots] = aArtifactSlotTraitsImp;

const TArtifactTraits (&akArtifactTraits)[kNumArtifactTypes] = aArtifactTraitsImp;

const TArtifactComboTraits* g_combinationArtifacts = kCombinationArtifacts;

namespace Era {
TArtifactComboTraits (&recipeTable)[kNumCombinationArtifacts] = kCombinationArtifacts;
}

namespace Era {
static int s_relics;
bool relicAvailable(int id)
{
    return id>=141 && id<=143 && (s_relics & (1<<(id-141)))!=0;
}
}

// WoG reuses the three disabled relics. The two UI-only icons at
// 144 and 145 still separate them from the new Commander equipment.
static void expansionItems()
{
    Era::s_relics=0;
    static char names[kNumArtifactTypes - 141][64];
    static char details[kNumArtifactTypes - 141][1024];
    for (int id = kNumArtifacts; id < kNumArtifactTypes; ++id) {
        TArtifactTraits& t = aArtifactTraitsImp[id];
        t.m_name = t.m_description = "";
        t.m_comboType = t.m_targetCombo = -1;
        t.m_disabled = true;
        t.m_allowableSlotMask = 0;
    }
    TSpreadsheetResource* sheet = ResourceManager::ExpansionSheet("artraits.txt");
    if (!sheet)
        return;
    id = 0;
    // Some releases contain unescaped quotes and wrapped lines in the
    // Commander descriptions. Only complete records advance the item ID.
    for (int row = 2; row < sheet->GetNumberOfRows() && id < kNumArtifactTypes; ++row) {
        if (sheet->GetNumberOfColumns(row) < 23)
            continue;
        int item = id++;
        if (item < 141 || (item >= kNumArtifacts && item < eArtifactAxeOfSmashing))
            continue;
        const TSpreadsheetResource::TStringVector& cells = sheet->GetRow(row);
        int index = item - 141;
        if (strlen(cells[0]) >= sizeof(names[index]) || strlen(cells[22]) >= sizeof(details[index]))
            continue;
        TArtifactTraits& t = aArtifactTraitsImp[item];
        strcpy(names[index], cells[0]);
        strcpy(details[index], cells[22]);
        t.m_name = names[index];
        t.m_description = details[index];
        t.m_class = *cells[21] == 'T' ? ArtifactClassTreasure :
                    *cells[21] == 'N' ? ArtifactClassMinor :
                    *cells[21] == 'J' ? ArtifactClassMajor : ArtifactClassRelic;
        t.m_cost = atoi(cells[1]);
        std::bitset<kNumArtifactSlots> allowed;
        for (int col = 0; col < kNumArtifactSlots; ++col)
            if (cells[2 + col][0] == 'x' || cells[2 + col][0] == 'X')
                allowed[g_artifactSlotColumnBits[col]] = true;
        for (int mask = 1; mask < 15; ++mask)
            if (aArtifactSlotMasks[mask] == allowed) {
                t.m_allowableSlotMask = mask;
                if (item<kNumArtifacts)
                    Era::s_relics|=1<<(item-141);
                t.m_disabled = false;
                break;
            }
    }
    delete sheet;
}

// Load each sheet into a separate string buffer so the text survives
// the spreadsheet. Derive a combination's cost from its components
// and record the recipe on each component.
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
                "artraits.txt"));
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

    expansionItems();
    for (unsigned disabled = 0;
         disabled < sizeof(g_disabledArtifacts) / sizeof(g_disabledArtifacts[0]);
         ++disabled)
        aArtifactTraitsImp[g_disabledArtifacts[disabled]].m_disabled = true;
    for (unsigned spellGiving = 0;
         spellGiving < sizeof(g_spellGivingArtifacts) / sizeof(g_spellGivingArtifacts[0]);
         ++spellGiving)
        aArtifactTraitsImp[g_spellGivingArtifacts[spellGiving]].m_givesSpells = true;

    for (int combo = 0; combo < kNumStockCombinations; ++combo) {
        const TArtifactComboTraits& combination =
            g_combinationArtifacts[combo];
        TArtifactTraits& assembled =
            aArtifactTraitsImp[combination.m_artifactId];
        assembled.m_comboType = combo;
        assembled.m_cost = 0;
        bitset_const_iterator_type<kNumArtifactTypes> current =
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
                "artslots.txt"));
        if (slotsSheet.get() == NULL
            || slotsSheet->GetNumberOfRows() < kNumArtifactSlots) {
            return false;
        }

        unsigned stringBytes = 0;
        int slot;
        for (slot = 0; slot < kNumArtifactSlots; ++slot)
            stringBytes += strlen(slotsSheet->GetSpreadsheet(slot, 0)) + 1;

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
