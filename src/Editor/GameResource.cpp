// The resource type traits table, filled from restypes.txt.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <string.h>

#include "autoarrayptr.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/GameResource.h"

namespace {
TGameResourceTypeTraits aGameResourceTypeTraitsImp[kNumGameResourceTypes];
}

const TGameResourceTypeTraits* akGameResourceTypeTraits = aGameResourceTypeTraitsImp;

void InitializeGameResourceTypeTraitsTable()
{
    static TAutoArrayPtr<char> pNames(NULL);
    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("restypes.txt"));
    if (!pTextResource.get())
        throw TRuntimeError();
    i32 size = 0;
    u32 i;
    for (i = 0; i < kNumGameResourceTypes; i++)
        size += strlen(pTextResource->GetText(i)) + 1;
    pNames = TAutoArrayPtr<char>(new char[size]);
    if (!pNames.get())
        throw TAllocationFailure();
    char* p = pNames.get();
    for (i = 0; i < kNumGameResourceTypes; i++) {
        const char* text = pTextResource->GetText(i);
        i32 length = strlen(text) + 1;
        memcpy(p, text, length);
        aGameResourceTypeTraitsImp[i].m_name = p;
        p += length;
    }
}
