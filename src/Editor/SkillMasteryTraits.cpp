// SkillMasteryTraits.cpp - the secondary skill mastery names, basic
// mastery first, filled from skilllev.txt.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <string.h>

#include "autoarrayptr.h"
#include "herospec.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/Hero.h"

namespace {
THero::TSkillMasteryTraits aHeroSkillMasteryTraitsImp[kNumMasteries - eMasteryBasic];
}

THero::TSkillMasteryTraits* akHeroSkillMasteryTraits = aHeroSkillMasteryTraitsImp;

void InitializeSkillMasteryTraitsTable()
{
    static TAutoArrayPtr<char> pNames(NULL);
    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("skilllev.txt"));
    if (!pTextResource.get())
        throw TRuntimeError();
    int size = 0;
    unsigned int i;
    for (i = 0; i < kNumMasteries - eMasteryBasic; i++)
        size += strlen(pTextResource->GetText(i)) + 1;
    pNames = TAutoArrayPtr<char>(new char[size]);
    if (!pNames.get())
        throw TAllocationFailure();
    char* p = pNames.get();
    for (i = 0; i < kNumMasteries - eMasteryBasic; i++) {
        const char* text = pTextResource->GetText(i);
        int length = strlen(text) + 1;
        memcpy(p, text, length);
        aHeroSkillMasteryTraitsImp[i].m_name = p;
        p += length;
    }
}
