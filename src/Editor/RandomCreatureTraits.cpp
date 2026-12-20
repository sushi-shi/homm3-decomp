// The map editor's random-creature names: fourteen {name, creatureType}
// rows from crgenerc.txt, for the random creature ids -2 through -15 in
// that order.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <string.h>

#include "va.h"
#include "autoarrayptr.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/Army.h"
#include "Editor/MapEditorText.h"

namespace {
TRandomCreatureTraits g_randomCreatureTraits[kNumRandomCreatureTypes] = {
    {NULL, randomBaseCreatureLevel1},
    {NULL, randomUpgradedCreatureLevel1},
    {NULL, randomBaseCreatureLevel2},
    {NULL, randomUpgradedCreatureLevel2},
    {NULL, randomBaseCreatureLevel3},
    {NULL, randomUpgradedCreatureLevel3},
    {NULL, randomBaseCreatureLevel4},
    {NULL, randomUpgradedCreatureLevel4},
    {NULL, randomBaseCreatureLevel5},
    {NULL, randomUpgradedCreatureLevel5},
    {NULL, randomBaseCreatureLevel6},
    {NULL, randomUpgradedCreatureLevel6},
    {NULL, randomBaseCreatureLevel7},
    {NULL, randomUpgradedCreatureLevel7}
};
}

const TRandomCreatureTraits* akRandomCreatureTraits = g_randomCreatureTraits;

void InitializeRandomCreatureTraitsTable()
{
    TResourcePtr<TTextResource> textResource(ResourceManager::GetText("crgenerc.txt"));
    if (!textResource.get())
        throw TRuntimeError();
    int size = 0;
    unsigned int i;
    for (i = 0; i < kNumRandomCreatureTypes; ++i)
        size += strlen(textResource->GetText(i)) + 1;
    static TAutoArrayPtr<char> names(new char[size]);
    if (!names.get())
        throw TAllocationFailure();
    char* p = names.get();
    for (i = 0; i < kNumRandomCreatureTypes; ++i) {
        const char* text = textResource->GetText(i);
        int length = strlen(text) + 1;
        memcpy(p, text, length);
        g_randomCreatureTraits[i].m_name = p;
        p += length;
    }
}
