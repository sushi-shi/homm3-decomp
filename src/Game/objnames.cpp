#include <string.h>
#include <string>

#include "objnames.h"
#include "autoarrayptr.h"

#include "exceptions.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"

// The pointer cell holds this address; readers and the loader share the same
// record.
TAdvObjectTraits aAdvObjectTypeTraitsImp[ADVENTURE_OBJECT_TRAIT_COUNT];
const TAdvObjectTraits* akAdvObjectTypeTraits =
    aAdvObjectTypeTraitsImp;

// Each is a list of adventure-object ids; only the first carries a
// second column, the objnames.txt row that id reads its name from.
static const TAdvObjectNameRow g_adventureObjectNameRows[] = {
    {165, 114}, {166, 115}, {167, 116}, {168, 117}, {169, 118}, {170,
    119}, {171, 120}, {172, 121}, {173, 122}, {174, 123}, {175, 124},
    {176, 125}, {177, 126}, {178, 127}, {179, 128}, {180, 129}, {181,
    130}, {182, 131}, {183, 132}, {184, 133}, {185, 134}, {186, 135},
    {187, 136}, {188, 137}, {189, 138}, {190, 143}, {191, 147}, {192,
    148}, {193, 149}, {194, 150}, {195, 151}, {196, 152}, {197, 153},
    {198, 154}, {199, 155}, {200, 156}, {201, 157}, {202, 158}, {203,
    159}, {204, 160}, {205, 161}, {219, 33}, {220, 53}, {221, 99}, {223,
    21}, {230, 46}
};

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

static const int g_adventureObjectClearedOnVisitIds[] = {
    5, 6, 9, 12, 26, 29, 34, 54, 59, 62, 65, 66, 67, 68, 69, 70, 71, 72,
    73, 74, 75, 162, 163, 164, 76, 79, 81, 82, 86, 93, 101, 212, 214,
    215
};

static const int g_adventureObjectLandBlockedIds[] = {
    3, 5, 6, 8, 9, 11, 12, 22, 26, 29, 34, 36, 52, 54, 59, 62, 65, 66,
    67, 68, 69, 70, 71, 72, 73, 74, 75, 162, 163, 164, 76, 79, 81, 82,
    85, 86, 92, 93, 95, 101, 214, 215
};

static const int g_adventureObjectEnterableFromNorthIds[] = {
    3, 5, 6, 8, 9, 11, 12, 22, 26, 29, 33, 34, 36, 54, 59, 65, 66, 67,
    68, 69, 70, 71, 72, 73, 74, 75, 162, 163, 164, 76, 79, 81, 82, 85,
    86, 93, 101, 111, 212, 214, 215, 219
};

// Its throw uses the shared derived-exception initialization, whose body
// lives in exceptions.h so both this TU and gzinflatebuf see it.
void InitializeAdvObjectTypeTraitsTable()
{
    // The function-local static's destructor is registered with _atexit.

    static TAutoArrayPtr<char> nameBuffer;

    int i;
    TAdvObjectTraits* row = aAdvObjectTypeTraitsImp;
    for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; ++i, ++row) {
        row->m_enterableFromNorth = false;
        row->m_clearedOnVisit = false;
        row->m_blocksLanding = false;
        row->m_isDecoration = false;
        row->m_name = "";
        row->m_nameRow = i;
    }

    for (i = 0; i < sizeof(g_adventureObjectNameRows)
                        / sizeof(g_adventureObjectNameRows[0]); ++i) {
        aAdvObjectTypeTraitsImp[g_adventureObjectNameRows[i].m_objectType]
            .m_nameRow = g_adventureObjectNameRows[i].m_nameRow;
    }
    for (i = 0; i < sizeof(g_adventureObjectDecorationIds)
                        / sizeof(g_adventureObjectDecorationIds[0]); ++i) {
        aAdvObjectTypeTraitsImp[g_adventureObjectDecorationIds[i]].m_isDecoration = true;
    }
    for (i = 0; i < sizeof(g_adventureObjectClearedOnVisitIds)
                        / sizeof(g_adventureObjectClearedOnVisitIds[0]); ++i) {
        aAdvObjectTypeTraitsImp[g_adventureObjectClearedOnVisitIds[i]].m_clearedOnVisit = true;
    }
    for (i = 0; i < sizeof(g_adventureObjectLandBlockedIds)
                        / sizeof(g_adventureObjectLandBlockedIds[0]); ++i) {
        aAdvObjectTypeTraitsImp[g_adventureObjectLandBlockedIds[i]]
            .m_blocksLanding = true;
    }
    for (i = 0; i < sizeof(g_adventureObjectEnterableFromNorthIds)
                        / sizeof(g_adventureObjectEnterableFromNorthIds[0]); ++i) {
        aAdvObjectTypeTraitsImp[g_adventureObjectEnterableFromNorthIds[i]].m_enterableFromNorth = true;
    }

    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText(
        "objnames.txt"));
    if (!pTextResource.get())
        throw TRuntimeError();

    unsigned int total = 0;
    unsigned int line;
    for (line = 0; line < ADVENTURE_OBJECT_TRAIT_COUNT; ++line)
        total += strlen(pTextResource->GetText(line)) + 1;

    nameBuffer = TAutoArrayPtr<char>(new char[total]);
    if (nameBuffer.get() == NULL)
        throw TAllocationFailure();

    char* next = nameBuffer.get();
    for (line = 0; line < ADVENTURE_OBJECT_TRAIT_COUNT; ++line) {
        const char* text = pTextResource->GetText(line);
        unsigned int size = strlen(text) + 1;
        memcpy(next, text, size);
        aAdvObjectTypeTraitsImp[line].m_name = next;
        next += size;
    }
}
