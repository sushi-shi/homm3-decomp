// objnames.cpp - the Complete-only compiland between advmgr and advspells
// that owns the adventure-object trait rows, their five .rdata override
// tables and the objnames.txt name buffer.

// The whole span 0x41b250..0x41c2f0 is this compiland: besides the loader
// below it holds the Dinkumware string COMDATs retail calls from it
// (append at 0x41b340, runtime_error's string constructor at 0x41ba90)
// and the two TRuntimeError copy constructors at 0x41b7b0/0x41b920 whose
// `[src+0x1d]` byte copy exceptions.h already cites.
#include "va.h"

#include <string.h>
#include <string>

#include "objnames.h"
#include "autoarrayptr.h"

#include "exceptions.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"

// Loki's AdvObjectTypeTraits.cpp keeps the rows in its anonymous
// namespace and exports the pointer below.
namespace {
DATA(0x00691698)
TAdvObjectTypeTraits aAdvObjectTypeTraitsImp[ADVENTURE_OBJECT_TRAIT_COUNT];
} // namespace

// Initial contents recovered from the pinned Complete image.
// Retail pointer cell used by the readers; the loader owns the rows.
DATA(0x00660428) const TAdvObjectTypeTraits* akAdvObjectTypeTraits =
    aAdvObjectTypeTraitsImp;


// The five .rdata override tables the loader replays over the zeroed
// rows, in the order it walks them. Each is a list of adventure-object
// ids; only the first carries a second column, the base object type the
// variant id maps to (TAdvObjectTypeTraits::m_baseType): the ids and base
// types alternate in one flat int array, which the loader walks two at a
// time. It is not an array of a two-int struct: VC6 places an array of an
// 8-byte class on 8 (docs/vc6/data-layout.md), and retail's table opens the
// object's .rdata at 0x63a6e4, 4 modulo 8, directly behind advmgr's
// CAdvPopup vtable; the SoD 3.1 /Od loader (0x4441bb) steps its index by 2.
DATA(0x0063a6e4)
static const int g_adventureObjectBaseTypes[] = {
    165, 114, 166, 115, 167, 116, 168, 117, 169, 118, 170, 119,
    171, 120, 172, 121, 173, 122, 174, 123, 175, 124, 176, 125,
    177, 126, 178, 127, 179, 128, 180, 129, 181, 130, 182, 131,
    183, 132, 184, 133, 185, 134, 186, 135, 187, 136, 188, 137,
    189, 138, 190, 143, 191, 147, 192, 148, 193, 149, 194, 150,
    195, 151, 196, 152, 197, 153, 198, 154, 199, 155, 200, 156,
    201, 157, 202, 158, 203, 159, 204, 160, 205, 161, 219, 33,
    220, 53, 221, 99, 223, 21, 230, 46
};

DATA(0x0063a854)
static const int g_adventureObjectDecorationIds[] = {
    114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126,
    127, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139,
    140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152,
    153, 154, 155, 156, 157, 158, 159, 160, 161, 165, 166, 167, 168,
    169, 170, 171, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181,
    182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 192, 193, 194,
    195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207,
    208, 209, 210, 211
};

DATA(0x0063a9d0)
static const int g_adventureObjectClearedOnVisitIds[] = {
    5, 6, 9, 12, 26, 29, 34, 54, 59, 62, 65, 66, 67, 68, 69, 70, 71, 72,
    73, 74, 75, 162, 163, 164, 76, 79, 81, 82, 86, 93, 101, 212, 214,
    215
};

DATA(0x0063aa58)
static const int g_stopOnTriggerIds[] = {
    3, 5, 6, 8, 9, 11, 12, 22, 26, 29, 34, 36, 52, 54, 59, 62, 65, 66,
    67, 68, 69, 70, 71, 72, 73, 74, 75, 162, 163, 164, 76, 79, 81, 82,
    85, 86, 92, 93, 95, 101, 214, 215
};

DATA(0x0063ab00)
static const int g_approachFromAnyDirectionIds[] = {
    3, 5, 6, 8, 9, 11, 12, 22, 26, 29, 33, 34, 36, 54, 59, 65, 66, 67,
    68, 69, 70, 71, 72, 73, 74, 75, 162, 163, 164, 76, 79, 81, 82, 85,
    86, 93, 101, 111, 212, 214, 215, 219
};

// It zeroes all 232 rows (pointing every name at the shared empty
// literal and seeding nameRow with the row's own index), replays five
// .rdata override tables over them, then loads objnames.txt, measures
// the total length of its first 232 lines, buys ONE buffer for all of them
// through a function-local TAutoArrayPtr<char>, and re-points each row's
// name into it.

// Its throw uses the shared derived-exception initialization, whose body
// lives in exceptions.h so both this TU and gzinflatebuf see it.
VA(0x0041b500, 0x28B)
MAC_ADDRESS(0x21d350, 0x6dc)
void InitializeAdvObjectTypeTraitsTable()
{
    // The function-local static's destructor is registered with _atexit.
    DATA_COMPGEN_GUARD(0x00691690, nameBufferGuard, pAutoNameBuf)

    VA_COMPGEN(0x0041b790, 0x16, STATIC_DTOR, pAutoNameBuf)
    DATA(0x00691688)
    static TAutoArrayPtr<char> pAutoNameBuf;

    TAdvObjectTypeTraits* row = aAdvObjectTypeTraitsImp;
    int i;
    for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; i++, row++) {
        row->m_approachFromAnyDirection = false;
        row->m_clearedOnVisit = false;
        row->m_stopOnTrigger = false;
        row->m_isDecoration = false;
        row->m_name = "";
        row->m_baseType = i;
    }

    int j;
    for (j = 0; j < sizeof(g_adventureObjectBaseTypes)
                        / sizeof(g_adventureObjectBaseTypes[0]); j += 2) {
        aAdvObjectTypeTraitsImp[g_adventureObjectBaseTypes[j]]
            .m_baseType = g_adventureObjectBaseTypes[j + 1];
    }
    for (j = 0; j < sizeof(g_adventureObjectDecorationIds)
                        / sizeof(g_adventureObjectDecorationIds[0]); j++) {
        aAdvObjectTypeTraitsImp[g_adventureObjectDecorationIds[j]].m_isDecoration = true;
    }
    for (j = 0; j < sizeof(g_adventureObjectClearedOnVisitIds)
                        / sizeof(g_adventureObjectClearedOnVisitIds[0]); j++) {
        aAdvObjectTypeTraitsImp[g_adventureObjectClearedOnVisitIds[j]].m_clearedOnVisit = true;
    }
    for (j = 0; j < sizeof(g_stopOnTriggerIds)
                        / sizeof(g_stopOnTriggerIds[0]); j++) {
        aAdvObjectTypeTraitsImp[g_stopOnTriggerIds[j]]
            .m_stopOnTrigger = true;
    }
    for (j = 0; j < sizeof(g_approachFromAnyDirectionIds)
                        / sizeof(g_approachFromAnyDirectionIds[0]); j++) {
        aAdvObjectTypeTraitsImp[g_approachFromAnyDirectionIds[j]].m_approachFromAnyDirection = true;
    }

    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText(
        DATA_COMPGEN(0x006604b4, objectNamesFileName, "objnames.txt")));
    if (!pTextResource.get())
        throw TRuntimeError();

    unsigned int total = 0;
    unsigned int line;
    for (line = 0; line < ADVENTURE_OBJECT_TRAIT_COUNT; ++line)
        total += strlen(pTextResource->GetText(line)) + 1;

    pAutoNameBuf = TAutoArrayPtr<char>(new char[total]);
    if (pAutoNameBuf.get() == NULL)
        throw TAllocationFailure();

    char* next = pAutoNameBuf.get();
    for (line = 0; line < ADVENTURE_OBJECT_TRAIT_COUNT; ++line) {
        const char* text = pTextResource->GetText(line);
        unsigned int size = strlen(text) + 1;
        memcpy(next, text, size);
        aAdvObjectTypeTraitsImp[line].m_name = next;
        next += size;
    }
}
