// Artifact traits, slot classes and combination recipes. The static traits
// helper and ownership wrappers expand into the table initializer. Adjacent
// bitset bodies are Dinkumware COMDATs, not authored game routines.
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
#include "ownership.h"
#include "resourcemanager.h"
#include "textresource.h"

namespace {

// Column 2 of artraits.txt names the final physical slot, while column 20
// names slot zero. The one exception is column 7, Complete's fifth misc
// slot (18), which sits between slots 13 and 12 in the file.
DATA(0x0063b940)
static const int g_artifactSlotColumnBits[kNumArtifactSlots + 1] = {
    17, 16, 15, 14, 13, 18, 12, 11, 10, 9,
    8, 7, 6, 5, 4, 3, 2, 1, 0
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

// Dreamcast and Loki h3maped spelling ({anonymous}::aArtifactSlotTraitsImp),
// mangled in this file's anonymous namespace without `static`
// (`?aArtifactSlotTraitsImp@?%E:\gamedcs\artifact.cpp2645527351@@3PAUTArtifactSlotTraits@@A`).
// Former project name g_artifactSlotTraitsStorage.
DATA(0x00694bf8)
TArtifactSlotTraits aArtifactSlotTraitsImp[kNumArtifactSlots + 1];

// The name aArtifactTraitsImp is inferred from aArtifactSlotTraitsImp.
// These addresses and enlarged record counts are
// proved by the table parser and its consumers. DC's per-record bitset field
// becomes a compact slot-class index; its old constructor is not a Windows
// source claim. The two recipe/mask cinits below are separate table owners.
DATA(0x006939f8)
static TArtifactTraits aArtifactTraitsImp[kNumArtifacts];

} // namespace

// Both helpers have external linkage: retail (and both editors) emit them in
// source order ahead of the table initializers that call them, while VC6
// defers a file-static body behind its first caller (_$E, then the helper).
VA(0x0044c720, 0x10B)
MAC_ADDRESS(0x05a534, 0xdc)
std::bitset<kNumArtifactSlots + 1> makeArtifactSlotMask(unsigned count, ...)
{
    std::bitset<kNumArtifactSlots + 1> mask;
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

// A single ordinary function-template factory preserves both bodies but
// does not fix the slot cinit: its variadic calls still fail the non-EH
// caller-state gate (0x788 versus the ordinary bodies' 0x708). The empty
// mask's nested _Tidy still receives 742 units and expands. No template
// source spelling or convenience wrapper is established by that control.

namespace {

// The twelve Shadow of Death combination artifacts, ids 129..140, each with
// the component set the assembled artifact consumes. Read straight out of
// the cinit at 0x44c960: the 24-byte record is built in a stack temporary
// (the id dword plus the builder's five-word result) and copied to
// 0x6938d8 + 24*i by a six-dword `rep movsd`, which is the record's own
// two-argument constructor inlined plus its implicit copy.
DATA(0x006938d8)
const TCombinationArtifact kCombinationArtifacts[kNumCombinationArtifacts] = {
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

VA_COMPGEN(0x0044c960, 0x298, STATIC_CTOR, kCombinationArtifacts)

} // namespace

// The fifteen allowable-slot classes searched by the traits initializer,
// recovered from 0x44cc00. Class 0 is empty; classes 7 and 9 are the ring
// pair (6, 7) and the five misc slots (9, 10, 11, 12, 18).
// Each entry is a TArtifactSlotMask built from its mask, as the combination
// table above builds TCombinationArtifact records. The empty mask's
// constructor is the first of sixteen depth-2 candidates (cb 363
// initializer, budget 637), so its nested bitset::_Tidy(0) gets 637/16 = 39
// and retail keeps the call at 0x44cc09; the entry constructors (cb 30)
// expand into the plain copies. This reproduces all 336 bytes. Failed
// controls, all of which expand _Tidy (budget 742 or 644) because the
// variadic builder is never a candidate (callee flags 0x708, or 0x8 without
// its try block): a plain bitset array (const or not, sized or not),
// explicit std::bitset<19>(...) element casts, zero-value construction of
// the empty entry, and moving or removing the explicit bitset<19>
// instantiation.
DATA(0x00693898)
const TArtifactSlotMask aArtifactSlotMasks[15] = {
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

VA_COMPGEN(0x0044cc00, 0x145, STATIC_CTOR, aArtifactSlotMasks)

DATA(0x00660b64)
const TArtifactSlotTraits (&akArtifactSlotTraits)[19] = aArtifactSlotTraitsImp;

DATA(0x00660b68)
const TArtifactTraits (&akArtifactTraits)[kNumArtifacts] = aArtifactTraitsImp;

DATA(0x00660b6c)
const TCombinationArtifact* g_combinationArtifacts = kCombinationArtifacts;

// Complete requires 146 rows,
// packs names/descriptions into one owned buffer, derives the slot classes,
// applies disabled/spell/combination metadata, and loads 19 slot names.
//
// The body follows the /Od SoD 3.1 game's (0x48db00): six constant column
// locals stored at entry (0, 1, 2, 19, 21, 22, folded at every use), the
// sizing loop's two strlen calls in one expression, the rows read as
// GetRow(id + 2), the row parse written in the loop (no call; Dreamcast's
// InitializeArtifactTraits, DC 0x050058, and Loki's are separate functions)
// through the loop's one traits record, the slot column held in its own
// local, both class searches `for (mask = 0; true; ++mask)` with a break,
// and separate counters for the disabled and spell-giving loops. Each of
// these is byte-identical in all three images. Complete changes kept: the
// bitset iterator API (SoD calls free begin/end/==/difference helpers), and
// GetRow(slot)[0] in both slot loops where SoD calls GetSpreadsheet(slot, 0)
// (the game falls to 93.09, h3ccmped to 97.15, from the sizing loop alone).
// SoD destroys slotsSheet before returning true. The two sheets have
// separate scopes, each with its own static buffer for the copied text.
//
// Its bitset is declared after the cost (Complete-only local; DC kept the
// mask in the record): declared before atoi, retail's zero store moves ahead
// of the string copies (game 98.81, h3maped 95.35, h3ccmped 98.67). The
// search tests slots == mask, as Mac retail calls bitset<19>::operator==
// there. As an ordinary or inline function the row parse measured game
// 90.20, h3maped 68.35, h3ccmped 89.89: the map editor's /O1 never
// considers a 318-cb callee (docs/vc6/inliner.md, "A row helper that no
// editor budget reaches").
//
// The spreadsheet is held only through its TResourcePtr: retail and Mac
// keep the pointer in the guard slot and reload it for every query.
// The sizing loop counts the artifact id and adds 2 for the row, as Mac's
// r25/r20 counters do. Dreamcast's parsing loop (artifact.cpp:70..78) has a
// separate row counter beside the id; that is byte-identical to SoD's
// id + 2 in all three images, and the row as loop owner lowers the game to
// 84.31% (h3maped 69.19%).
// Restoring strcpy at the pooled copies makes VC6 scan each source twice:
// once for the cursor's length and again inside intrinsic strcpy. Retail
// scans once and reuses that count for copying, supporting memcpy here.
// DC uses Dispose and per-string TAutoStrPtr arrays. Complete's resources
// dispose through vtable+4; its two pooled owners have an ownership byte and
// pointer, proved by the retained 0x44d340/0x44d360 destructors.
// Mac 0x5a9a0 stages the bitset pointer and index before calling set,
// preserving operator[]'s reference proxy; a direct set(bit, value) call
// lets the game expand set. DC153/155/157/159 each subscript the row before
// testing R/J/N/T; retail has one subscript and one byte load, kept in AL
// in all three images. The class letter in a char local gives that; a
// pointer local (classCell) took EDI in h3maped (95.92) and Loki's
// repeated *resource[20] tests reload it in the game (98.14). The
// for-scope column index keeps the game and h3ccmped roots at cost 1386,
// inside the 1384..1468 inline window (the hoisted index is 1383). Mac
// (0x5aa64/0x5aa74) and the h3maped /O1 body (0x4038a7..0x4038b7) both store
// the four Complete-only defaults as combo, target, disabled, spells, in
// field order; only the game's /O2 schedule hoists the disabled byte. Mac
// stores the combination's type before its cost.
// Retail retains bitset<19> set (game, h3ccmped) and ==, const [], flip and
// none (h3maped) out of line. An explicit bitset<19> instantiation used to
// emit them; DC artifact.obj holds only the bitset members it calls, so no
// native evidence supports it and those COMDAT bodies are now absent.
// 2026-11-29: moving the combination loop into a static helper lets the
// row parser's reference assignment expand to retail's set() call but drops
// find_if and the slot search out of line (90.20 -> 76.91%).
// The first component iterator is copy-initialized from a constructed
// iterator, as the map editor's combination checks spell it
// (EditArtifactDlg.cpp, TEditArtifactDlg::_isAllowed): its zero position
// then no longer lends a register to the assembled cost, which retail
// zeroes with an immediate, and the spreadsheet's vtable load moves to
// EDX (direct construction: game 99.46, h3maped 97.75, h3ccmped 99.43;
// constructing both iterators ahead of the stores: game 97.94). The search
// loop is also _isAllowed's: Mac 0x5abcc..0x5aca4 builds the end iterator
// afresh for the find_if call and again for the test, and with those
// constructed ends the map editor's out-of-line find_if result shares the
// spent traits sheet's slot (retail's 0x28 frame; a named end gave 0x30).
// Game and h3ccmped, which expand find_if, keep their bytes.
// The slot-class search: the Chinese build's /Od body tests
// `aArtifactSlotMasks[mask][slot]` through the const subscript with no
// copy, and English SoD 3.1 has Complete's instructions.
// LEVER (flagged; it makes the map editor's body exact, 99.97 -> 100, and
// keeps the game and h3ccmped exact): Complete tests the copy `slotType`,
// which neither SoD's /Od body nor Mac has. Without it h3maped
// tests [word + mask] where retail has [mask + word]: the operand-rank tie
// at that address (HOMM3_VC6_RANK_TRACE, docs/vc6/behavior-catalog.md D29)
// is decided by the two value symbols' hashes, (key & 0x3ff) << 6, and the
// hoisted word offset's value number is 0x3e9 against the mask pointer's
// 0x680, so the word leads. Retail needs the word's number past 0x3ff (any
// 23..383 more value-numbered expressions ahead of it); the copy moves it to
// 0x4e5 (pointer 0x68b). The source those numbers come from is open: every
// SoD restoration above, a separate naming-loop counter, a for-loop search,
// a hoisted mask, const [] and a slot-traits reference leave 0x3e9.
// FLAGGED FOR CLEANUP (accepted for 100%, 2026-12-14): Complete's slotType
// copy and test() call. The Chinese form makes the SoD body exact and keeps
// h3maped, but the game falls to 93.09% and h3ccmped to 97.15%.
// Complete returns only AL 0/1, and the sole kb caller tests that Boolean
// result.
VA_AT(h3maped, 0x004036a8, 0x457)
VA_AT(h3ccmped, 0x004028d0, 0x5f7)
VA(0x0044cd50, 0x5E8)
DC_ADDRESS(0x04fec0, 0x126)
MAC_ADDRESS(0x05a70c, 0x7ec)  // anchor-strings/caller
DC_LOC(56, 53)
bool InitializeArtifactTraitsTable()
{
    const int kNameColumn = 0;
    const int kCostColumn = 1;
    const int kFirstSlotColumn = 2;
    const int kNumSlotColumns = kNumArtifactSlots + 1;
    const int kClassColumn = 21;
    const int kDescriptionColumn = 22;
    {
        TResourcePtr<TSpreadsheetResource> traitsSheet(
            ResourceManager::GetSpreadsheet(
                DATA_COMPGEN(0x00660b80, artifactTraitsSpreadsheetName,
                             "artraits.txt")));
        if (!traitsSheet.get() || traitsSheet->GetNumberOfRows() < 146) {
            return false;
        }

        unsigned stringBytes = 0;
        int id;
        for (id = 0; id < kNumArtifacts; ++id) {
            stringBytes += strlen(traitsSheet->GetSpreadsheet(id + 2, kNameColumn))
                + strlen(traitsSheet->GetSpreadsheet(id + 2, kDescriptionColumn)) + 2;
        }

        // DC artifact.cpp:33..38 used an anonymous four-byte TAutoStrPtr:
        // null construction, a direct pointer set/get, and unconditional
        // destruction. Complete replaces it with TAutoArrayPtr<char>.
        // The retained destructor 0x44d360 tests ownership at 0x694c90
        // before deleting the pointer at 0x694c94; the second buffer uses
        // the same eight-byte layout and conditional destructor 0x44d340.
        DATA_COMPGEN_GUARD(0x006938d4, artifactStringsGuard, pAutoStringBuffer)

        VA_COMPGEN(0x0044d360, 0x16, STATIC_DTOR, pAutoStringBuffer)
        VA_COMPGEN_AT(h3maped, 0x00403b15, 0x16, STATIC_DTOR, pAutoStringBuffer)
        VA_COMPGEN_AT(h3ccmped, 0x00402ef0, 0x16, STATIC_DTOR, pAutoStringBuffer)
        DATA(0x00694c90)
        static TAutoArrayPtr<char> pAutoStringBuffer(new char[stringBytes]);
        if (!pAutoStringBuffer.get())
            return false;

        char* destination = pAutoStringBuffer.get();
        for (id = 0; id < kNumArtifacts; ++id) {
            const TSpreadsheetResource::TStringVector& values =
                traitsSheet->GetRow(id + 2);
            TArtifactTraits& traits = aArtifactTraitsImp[id];
            const char* source = values[kNameColumn];
            unsigned length = strlen(source) + 1;
            memcpy(destination, source, length);
            traits.m_name = destination;
            destination += length;

            source = values[kDescriptionColumn];
            length = strlen(source) + 1;
            memcpy(destination, source, length);
            traits.m_description = destination;
            destination += length;

            traits.m_cost = atoi(values[kCostColumn]);
            std::bitset<kNumArtifactSlots + 1> allowableSlots;
            for (int column = 0; column < kNumSlotColumns; ++column) {
                int resourceColumn = column + kFirstSlotColumn;
                int bit = g_artifactSlotColumnBits[column];
                allowableSlots[bit] = values[resourceColumn][0] != 0 && values[resourceColumn][0] != ' ';
            }
            int mask;
            for (mask = 0; true; ++mask) {
                if (allowableSlots == aArtifactSlotMasks[mask])
                    break;
            }
            traits.m_allowableSlotMask = mask;
            char artifactClass = *values[kClassColumn];
            if (artifactClass == 'R')
                traits.m_class = ArtifactClassRelic;
            else if (artifactClass == 'J')
                traits.m_class = ArtifactClassMajor;
            else if (artifactClass == 'N')
                traits.m_class = ArtifactClassMinor;
            else if (artifactClass == 'T')
                traits.m_class = ArtifactClassTreasure;
            else
                traits.m_class = ArtifactClassSpecial;
            traits.m_comboType = -1;
            traits.m_targetCombo = -1;
            traits.m_disabled = false;
            traits.m_givesSpells = false;
        }
    }

    for (unsigned disabled = 0; disabled < sizeof(g_disabledArtifacts) / sizeof(g_disabledArtifacts[0]); ++disabled)
        aArtifactTraitsImp[g_disabledArtifacts[disabled]].m_disabled = true;
    for (unsigned spellGiving = 0; spellGiving < sizeof(g_spellGivingArtifacts) / sizeof(g_spellGivingArtifacts[0]); ++spellGiving)
        aArtifactTraitsImp[g_spellGivingArtifacts[spellGiving]].m_givesSpells = true;

    int combo;
    for (combo = 0; combo < kNumCombinationArtifacts; ++combo) {
        const TCombinationArtifact& combination =
            g_combinationArtifacts[combo];
        TArtifactTraits& assembled =
            aArtifactTraitsImp[combination.m_artifactId];
        assembled.m_comboType = combo;
        assembled.m_cost = 0;
        bitset_const_iterator_type<kNumArtifacts> current = begin(combination.m_components);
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
        if (!slotsSheet.get() || slotsSheet->GetNumberOfRows() < kNumArtifactSlots + 1) {
            return false;
        }

        unsigned stringBytes = 0;
        int slot;
        for (slot = 0; slot < kNumArtifactSlots + 1; ++slot)
            stringBytes += strlen(slotsSheet->GetSpreadsheet(slot, 0)) + 1;

        // The slot buffer has its own teardown. Both editors retain it
        // immediately before the teardown of the traits buffer.
        VA_COMPGEN(0x0044d340, 0x16, STATIC_DTOR, pAutoStringBuffer)
        VA_COMPGEN_AT(h3maped, 0x00403aff, 0x16, STATIC_DTOR, pAutoStringBuffer)
        VA_COMPGEN_AT(h3ccmped, 0x00402ed0, 0x16, STATIC_DTOR, pAutoStringBuffer)
        DATA(0x00694c98)
        static TAutoArrayPtr<char> pAutoStringBuffer(new char[stringBytes]);
        if (!pAutoStringBuffer.get())
            return false;

        char* destination = pAutoStringBuffer.get();
        for (slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
            int slotType = slot;
            const char* source = slotsSheet->GetSpreadsheet(slot, 0);
            unsigned length = strlen(source) + 1;
            memcpy(destination, source, length);
            aArtifactSlotTraitsImp[slot].m_name = destination;
            destination += length;

            int mask;
            for (mask = 0; true; ++mask) {
                if (aArtifactSlotMasks[mask].test(slotType))
                    break;
            }
            aArtifactSlotTraitsImp[slot].m_type = mask;
        }
    }
    return true;
}

VA_COMPGEN(0x0044D380, 0x60, BITSET_SET, Bitset19)

VA_COMPGEN(0x0044d3e0, 0x17, BITSET_TIDY, Bitset19)

VA_COMPGEN(0x0044d400, 0xCB, BITSET_XRAN, Bitset19)
