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

// Initial contents recovered from the pinned Complete image. One row per
// artifact: hero.cpp's combination walks read rows 0..143, and retail bounds
// that pointer walk at 0x63e998, exactly ARTIFACT_COUNT rows past the start.
DATA(0x0063e758) const signed char g_artifactPrimarySkillBonuses[ARTIFACT_COUNT][4] = {
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 2, 0, 0, 0 },
    { 3, 0, 0, 0 },
    { 4, 0, 0, 0 },
    { 5, 0, 0, 0 },
    { 6, 0, 0, 0 },
    { 12, -3, 0, 0 },
    { 0, 2, 0, 0 },
    { 0, 3, 0, 0 },
    { 0, 4, 0, 0 },
    { 0, 5, 0, 0 },
    { 0, 6, 0, 0 },
    { -3, 12, 0, 0 },
    { 0, 0, 0, 1 },
    { 0, 0, 0, 2 },
    { 0, 0, 0, 3 },
    { 0, 0, 0, 4 },
    { 0, 0, 0, 5 },
    { 0, 0, -2, 10 },
    { 0, 0, 1, 0 },
    { 0, 0, 2, 0 },
    { 0, 0, 3, 0 },
    { 0, 0, 4, 0 },
    { 0, 0, 5, 0 },
    { 0, 0, 10, -2 },
    { 1, 1, 1, 1 },
    { 2, 2, 2, 2 },
    { 3, 3, 3, 3 },
    { 4, 4, 4, 4 },
    { 5, 5, 5, 5 },
    { 6, 6, 6, 6 },
    { 1, 1, 0, 0 },
    { 2, 2, 0, 0 },
    { 3, 3, 0, 0 },
    { 4, 4, 0, 0 },
    { 0, 0, 1, 1 },
    { 0, 0, 2, 2 },
    { 0, 0, 3, 3 },
    { 0, 0, 4, 4 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 3, 3, 3, 6 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 6, 6, 6, 6 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 }
};

namespace {

// Column 2 of artraits.txt names the final physical slot, while column 20
// names slot zero. The one exception is column 7, the two-handed weapon
// class (slot 18), which sits between slots 13 and 12 in the file.
DATA(0x0063b940)
static const int g_artifactSlotColumnBits[kNumArtifactSlots + 1] = {
    17, 16, 15, 14, 13, 18, 12, 11, 10, 9,
    8, 7, 6, 5, 4, 3, 2, 1, 0
};

DATA(0x0063b98c)
static const int g_disabledArtifacts[3] = {
    ARTIFACT_DIPLOMATS_SUIT,
    ARTIFACT_MIRED_IN_NEUTRALITY,
    ARTIFACT_IRONFIST_OF_THE_OGRE
};

DATA(0x0063b998)
static const int g_spellGivingArtifacts[9] = {
    ARTIFACT_SPELL_SCROLL,
    ARTIFACT_ARMAGEDDONS_BLADE,
    ARTIFACT_SEA_CAPTAINS_HAT,
    ARTIFACT_SPELLBINDERS_HAT,
    ARTIFACT_TOME_OF_FIRE_MAGIC,
    ARTIFACT_TOME_OF_AIR_MAGIC,
    ARTIFACT_TOME_OF_WATER_MAGIC,
    ARTIFACT_TOME_OF_EARTH_MAGIC,
    ARTIFACT_TITANS_THUNDER
};

// Complete traits storage. These addresses and enlarged record counts are
// proved by the table parser and its consumers. DC's per-record bitset field
// becomes a compact slot-class index; its old constructor is not a Windows
// source claim. The two recipe/mask cinits below are separate table owners.
DATA(0x006939f8)
static TArtifactTraits g_artifactTraitsStorage[ARTIFACT_COUNT];

// Dreamcast original: aArtifactSlotTraitsImp, mangled in this file's
// anonymous namespace without `static`
// (`?aArtifactSlotTraitsImp@?%E:\gamedcs\artifact.cpp2645527351@@3PAUTArtifactSlotTraits@@A`).
DATA(0x00694bf8)
TArtifactSlotTraits g_artifactSlotTraitsStorage[kNumArtifactSlots + 1];

} // namespace

VA(0x0044c720, 0x10B)
MAC_ADDRESS(0x05a534, 0xdc)
static std::bitset<kNumArtifactSlots + 1> makeArtifactSlotMask(unsigned count, ...)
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

VA(0x0044c830, 0x122)
MAC_ADDRESS(0x05a610, 0xfc)
static std::bitset<ARTIFACT_COUNT> makeArtifactComponentMask(unsigned count, ...)
{
    std::bitset<ARTIFACT_COUNT> mask;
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
// caller-state gate (0x788 versus the ordinary bodies' 0x708). The empty
// mask's nested _Tidy still receives 742 units and expands. No template
// source spelling or convenience wrapper is established by that control.

// The twelve Shadow of Death combination artifacts, ids 129..140, each with
// the component set the assembled artifact consumes. Read straight out of
// the cinit at 0x44c960: the 24-byte record is built in a stack temporary
// (the id dword plus the builder's five-word result) and copied to
// 0x6938d8 + 24*i by a six-dword `rep movsd`, which is the record's own
// two-argument constructor inlined plus its implicit copy.
DATA(0x006938d8)
const TCombinationArtifact g_combinationArtifactTable[12] = {
    TCombinationArtifact(ARTIFACT_ANGELIC_ALLIANCE,
        makeArtifactComponentMask(6,
            ARTIFACT_HELM_OF_HEAVENLY_ENLIGHTENMENT,
            ARTIFACT_CELESTIAL_NECKLACE_OF_BLISS,
            ARTIFACT_SWORD_OF_JUDGEMENT,
            ARTIFACT_ARMOR_OF_WONDER,
            ARTIFACT_SANDALS_OF_THE_SAINT,
            ARTIFACT_LIONS_SHIELD_OF_COURAGE)),
    TCombinationArtifact(ARTIFACT_CLOAK_OF_THE_UNDEAD_KING,
        makeArtifactComponentMask(3,
            ARTIFACT_AMULET_OF_THE_UNDERTAKER,
            ARTIFACT_VAMPIRES_COWL,
            ARTIFACT_DEAD_MANS_BOOTS)),
    TCombinationArtifact(ARTIFACT_ELIXIR_OF_LIFE,
        makeArtifactComponentMask(3,
            ARTIFACT_RING_OF_LIFE,
            ARTIFACT_VIAL_OF_LIFEBLOOD,
            ARTIFACT_RING_OF_VITALITY)),
    TCombinationArtifact(ARTIFACT_ARMOR_OF_THE_DAMNED,
        makeArtifactComponentMask(4,
            ARTIFACT_SKULL_HELMET,
            ARTIFACT_BLACKSHARD_OF_THE_DEAD_KNIGHT,
            ARTIFACT_RIB_CAGE,
            ARTIFACT_SHIELD_OF_THE_YAWNING_DEAD)),
    TCombinationArtifact(ARTIFACT_STATUE_OF_LEGION,
        makeArtifactComponentMask(5,
            ARTIFACT_LEGS_OF_LEGION,
            ARTIFACT_LOINS_OF_LEGION,
            ARTIFACT_TORSO_OF_LEGION,
            ARTIFACT_ARMS_OF_LEGION,
            ARTIFACT_HEAD_OF_LEGION)),
    TCombinationArtifact(ARTIFACT_POWER_OF_THE_DRAGON_FATHER,
        makeArtifactComponentMask(9,
            ARTIFACT_CROWN_OF_DRAGONTOOTH,
            ARTIFACT_NECKLACE_OF_DRAGONTEETH,
            ARTIFACT_DRAGON_WING_TABARD,
            ARTIFACT_RED_DRAGON_FLAME_TONGUE,
            ARTIFACT_DRAGON_SCALE_SHIELD,
            ARTIFACT_QUIET_EYE_OF_THE_DRAGON,
            ARTIFACT_STILL_EYE_OF_THE_DRAGON,
            ARTIFACT_DRAGONBONE_GREAVES,
            ARTIFACT_DRAGON_SCALE_ARMOR)),
    TCombinationArtifact(ARTIFACT_TITANS_THUNDER,
        makeArtifactComponentMask(4,
            ARTIFACT_THUNDER_HELMET,
            ARTIFACT_TITANS_GLADIUS,
            ARTIFACT_TITANS_CUIRASS,
            ARTIFACT_SENTINELS_SHIELD)),
    TCombinationArtifact(ARTIFACT_ADMIRALS_HAT,
        makeArtifactComponentMask(2,
            ARTIFACT_SEA_CAPTAINS_HAT,
            ARTIFACT_NECKLACE_OF_OCEAN_GUIDANCE)),
    TCombinationArtifact(ARTIFACT_BOW_OF_THE_SHARPSHOOTER,
        makeArtifactComponentMask(3,
            ARTIFACT_BOW_OF_ELVEN_CHERRYWOOD,
            ARTIFACT_BOWSTRING_OF_THE_UNICORNS_MANE,
            ARTIFACT_ANGEL_FEATHER_ARROWS)),
    TCombinationArtifact(ARTIFACT_WIZARDS_WELL,
        makeArtifactComponentMask(3,
            ARTIFACT_CHARM_OF_MANA,
            ARTIFACT_TALISMAN_OF_MANA,
            ARTIFACT_MYSTIC_ORB_OF_MANA)),
    TCombinationArtifact(ARTIFACT_RING_OF_THE_MAGI,
        makeArtifactComponentMask(3,
            ARTIFACT_COLLAR_OF_CONJURING,
            ARTIFACT_CAPE_OF_CONJURING,
            ARTIFACT_RING_OF_CONJURING)),
    TCombinationArtifact(ARTIFACT_CORNUCOPIA,
        makeArtifactComponentMask(4,
            ARTIFACT_EVERPOURING_VIAL_OF_MERCURY,
            ARTIFACT_EVERFLOWING_CRYSTAL_CLOAK,
            ARTIFACT_RING_OF_INFINITE_GEMS,
            ARTIFACT_EVERSMOKING_RING_OF_SULFUR)),
};

VA_COMPGEN(0x0044c960, 0x298, STATIC_CTOR, g_combinationArtifactTable)

// The fifteen allowable-slot classes searched by the traits initializer,
// recovered from 0x44cc00. Class 0 is empty; classes 7 and 9 are the ring
// pair (6, 7) and misc/backpack group (9, 10, 11, 12, 18).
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

VA_COMPGEN(0x0044cc00, 0x145, STATIC_CTOR, g_artifactSlotMasks)

DATA(0x00660b64)
const TArtifactSlotTraits (&akArtifactSlotTraits)[19] = g_artifactSlotTraitsStorage;

DATA(0x00660b68)
const TArtifactTraits (&akArtifactTraits)[ARTIFACT_COUNT] = g_artifactTraitsStorage;

DATA(0x00660b6c)
const TCombinationArtifact* g_combinationArtifacts = g_combinationArtifactTable;

static inline void InitializeArtifactTraits(int id,
    const TSpreadsheetResource::TStringVector& resource);

// E:\gamedcs\artifact.cpp:56 Complete requires 146 rows,
// packs names/descriptions into one owned buffer, derives the slot classes,
// applies disabled/spell/combination metadata, and loads 19 slot names.
//
// Keep the ordinary row-parser boundary proved by DC and represented by a
// recognizable expansion in Complete Mac. Every retail image expands it. The
// campaign editor compiles this file /O2 without /Ob2, where only
// inline-marked callees are candidates, so its expansion there marks the
// helper inline; the game's /Ob2 treats it as before, and the 318-cb helper
// is never an /O1 candidate in the map editor (docs/vc6/inliner.md, "A row
// helper that no editor budget reaches"). Failed probe: __forceinline is
// flat in h3maped and lowers the game initializer.
//
// The spreadsheet is held only through its TResourcePtr: retail and Mac
// keep the pointer in the guard slot and reload it for every query.
// The Complete-only sizing loop counts the artifact id and adds 2 for the
// row, as Mac's r25/r20 counters do. In the DC-attested parsing loop
// (artifact.cpp:70..78) the id and the spreadsheet row have separate owners:
// 0x4fef8 starts the id at zero, 0x4ff12 passes it to the row parser and
// 0x4ff16/0x4ff18 increment id and row independently. With the id as the
// loop owner this is byte-identical to deriving id + 2 in all three images;
// the row as loop owner lowers the game to 84.31% (h3maped 69.19%).
// Restoring strcpy at the pooled copies makes VC6 scan each source twice:
// once for the cursor's length and again inside intrinsic strcpy. Retail
// scans once and reuses that count for copying, supporting memcpy here.
// DC uses Dispose and per-string TAutoStrPtr arrays. Complete's resources
// dispose through vtable+4; its two pooled owners have an ownership byte and
// pointer, proved by the retained 0x44d340/0x44d360 destructors.
// Mac 0x5a9a0 stages the bitset pointer and index before calling set,
// preserving operator[]'s reference proxy; a direct set(bit, value) call
// lets the game expand set. DC153/155/157/159 each subscript the row before
// testing R/J/N/T; retail has one subscript and one byte load, which the
// named classCell reproduces. Mac (0x5aa64/0x5aa74) and the h3maped /O1
// body (0x4038a7..0x4038b7) both store the four Complete-only defaults as
// combo, target, disabled, spells, in field order; only the game's /O2
// schedule hoists the disabled byte. Mac stores the combination's type
// before its cost.
// Retail retains bitset<19> set (game, h3ccmped) and ==, const [], flip and
// none (h3maped) out of line. An explicit bitset<19> instantiation used to
// emit them; DC artifact.obj holds only the bitset members it calls, so no
// native evidence supports it and those COMDAT bodies are now absent.
// 2026-11-29: moving the combination loop into a static helper lets the
// row parser's reference assignment expand to retail's set() call but drops
// find_if and the slot search out of line (90.20 -> 76.91%).
// Residual: the slot-mask search keeps its counter in a register and the
// equality word index in memory where h3maped does the reverse; the
// editors' data labels for the traits tables are not yet claimed.
// DC public ?InitializeArtifactTraitsTable@@YA_NXZ proves bool; the SH4
// dossier renders its byte-sized procedure result as unsigned char. Complete
// returns only AL 0/1, and the sole kb caller tests that Boolean result.
VA_AT(h3maped, 0x004036a8, 0x457)
VA_AT(h3ccmped, 0x004028d0, 0x5f7)
VA(0x0044cd50, 0x5E8)
DC_ADDRESS(0x04fec0, 0x126)
MAC_ADDRESS(0x05a70c, 0x7ec)  // anchor-strings/caller
bool InitializeArtifactTraitsTable()
{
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
        for (id = 0; id < ARTIFACT_COUNT; ++id) {
            const char* name = traitsSheet->GetSpreadsheet(id + 2, 0);
            const char* description = traitsSheet->GetSpreadsheet(id + 2, 22);
            stringBytes += strlen(description) + strlen(name) + 2;
        }

        // DC artifact.cpp:33..38 used an anonymous four-byte TAutoStrPtr:
        // null construction, a direct pointer set/get, and unconditional
        // destruction. Complete replaces it with TAutoArrayPtr<char>.
        // The retained destructor 0x44d360 tests ownership at 0x694c90
        // before deleting the pointer at 0x694c94; the second buffer uses
        // the same eight-byte layout and conditional destructor 0x44d340.
        DATA_COMPGEN_GUARD(0x006938d4, artifactStringsGuard, artifactStrings)

        VA_COMPGEN(0x0044d360, 0x16, STATIC_DTOR, artifactStrings)
        DATA(0x00694c90)
        static TAutoArrayPtr<char> artifactStrings(new char[stringBytes]);
        if (!artifactStrings.get())
            return false;

        char* destination = artifactStrings.get();
        int row = 2;
        for (id = 0; id < ARTIFACT_COUNT; ++id) {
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
            traits.m_givesSpells = 0;
        }
    }

    unsigned artifactId;
    for (artifactId = 0; artifactId < 3; ++artifactId)
        g_artifactTraitsStorage[g_disabledArtifacts[artifactId]].m_disabled = 1;
    for (artifactId = 0; artifactId < 9; ++artifactId)
        g_artifactTraitsStorage[g_spellGivingArtifacts[artifactId]].m_givesSpells = 1;

    int combo;
    for (combo = 0; combo < 12; ++combo) {
        const TCombinationArtifact& combination =
            g_combinationArtifacts[combo];
        TArtifactTraits& assembled =
            g_artifactTraitsStorage[combination.m_artifactId];
        assembled.m_comboType = combo;
        assembled.m_cost = 0;
        TConstBitsetIterator<ARTIFACT_COUNT> current(combination.m_components, 0);
        TConstBitsetIterator<ARTIFACT_COUNT> end(combination.m_components, ARTIFACT_COUNT);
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
            DATA_COMPGEN(0x00660b70, artifactSlotsSpreadsheetName,
                         "artslots.txt")));
    if (!slotsSheet.get() || slotsSheet->GetNumberOfRows() < kNumArtifactSlots + 1) {
        return false;
    }

    unsigned stringBytes = 0;
    int slot;
    for (slot = 0; slot < kNumArtifactSlots + 1; ++slot)
        stringBytes += strlen(slotsSheet->GetRow(slot)[0]) + 1;

    VA_COMPGEN(0x0044d340, 0x16, STATIC_DTOR, artifactSlotStrings)
    // The editors' placements cannot tell this teardown from
    // artifactStrings' masked twin.
    VA_COMPGEN_AT(h3maped, 0x00403aff, 0x16, STATIC_DTOR, artifactSlotStrings)
    VA_COMPGEN_AT(h3ccmped, 0x00402ed0, 0x16, STATIC_DTOR, artifactSlotStrings)
    DATA(0x00694c98)
    static TAutoArrayPtr<char> artifactSlotStrings(new char[stringBytes]);
    if (!artifactSlotStrings.get())
        return false;

    char* destination = artifactSlotStrings.get();
    for (slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
        const char* source = slotsSheet->GetRow(slot)[0];
        unsigned length = strlen(source) + 1;
        memcpy(destination, source, length);
        g_artifactSlotTraitsStorage[slot].m_name = destination;
        destination += length;

        int mask = 0;
        while (!g_artifactSlotMasks[mask].test(slot))
            ++mask;
        g_artifactSlotTraitsStorage[slot].m_type = mask;
    }
    return true;
}

// DC 0x050058 proves the ordinary static two-argument row parser; the
// pooled string copies and added default fields remain owned by the caller.
DC_ADDRESS(0x050058, 0x7ba)
static inline void InitializeArtifactTraits(int id,
    const TSpreadsheetResource::TStringVector& resource)
{
    assert(id >= 0 && id < ARTIFACT_COUNT);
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

VA_COMPGEN(0x0044D380, 0x60, BITSET_SET, Bitset19)

VA_COMPGEN(0x0044d3e0, 0x17, BITSET_TIDY, Bitset19)

VA_COMPGEN(0x0044d400, 0xCB, BITSET_XRAN, Bitset19)
