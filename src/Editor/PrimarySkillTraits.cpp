// PrimarySkillTraits.cpp - the primary skill names, filled from
// priskill.txt.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <string.h>

#include "autoarrayptr.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/Hero.h"

namespace {
THero::TPrimarySkillTraits aHeroPrimarySkillTraitsImp[kNumPrimarySkills];
}

THero::TPrimarySkillTraits* akHeroPrimarySkillTraits = aHeroPrimarySkillTraitsImp;

void InitializePrimarySkillTraitsTable()
{
    static TAutoArrayPtr<char> pNames(NULL);
    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("priskill.txt"));
    if (!pTextResource.get())
        throw TRuntimeError();
    int size = 0;
    unsigned int i;
    for (i = 0; i < kNumPrimarySkills; i++)
        size += strlen(pTextResource->GetText(i)) + 1;
    pNames = TAutoArrayPtr<char>(new char[size]);
    if (!pNames.get())
        throw TAllocationFailure();
    char* p = pNames.get();
    for (i = 0; i < kNumPrimarySkills; i++) {
        const char* text = pTextResource->GetText(i);
        int length = strlen(text) + 1;
        memcpy(p, text, length);
        aHeroPrimarySkillTraitsImp[i].m_name = p;
        p += length;
    }
}
