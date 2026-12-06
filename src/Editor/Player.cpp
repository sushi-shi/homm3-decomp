// Player.cpp - the player traits table.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "autoarrayptr.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/MapEditorText.h"
#include "Editor/Player.h"

namespace {
TPlayerTraits aPlayerTraitsImp[kNumPlayers];
}

const TPlayerTraits* akPlayerTraits = aPlayerTraitsImp;

bool InitializePlayerTraitsTable()
{
    assert(kPlayerNameFmtStr != NULL);
    // One guard byte holds both arrays' bits; each array's teardown runs
    // ??_M over its eight elements.

    static TAutoArrayPtr<char> aNames[kNumPlayers];
    static TAutoArrayPtr<char> aColorNames[kNumPlayers];
    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("plcolors.txt"));
    if (!pTextResource.get())
        throw TRuntimeError();
    assert(pTextResource->GetNumberOfStrings() >= kNumPlayers);
    for (int i = 0; i < kNumPlayers; i++) {
        aColorNames[i] = TAutoArrayPtr<char>(new char[strlen(pTextResource->GetText(i)) + 1]);
        if (!aColorNames[i].get())
            throw TAllocationFailure();
        strcpy(aColorNames[i].get(), pTextResource->GetText(i));
        aPlayerTraitsImp[i].m_pColorName = aColorNames[i].get();
        char name[256];
        sprintf(name, kPlayerNameFmtStr, i + 1, pTextResource->GetText(i));
        aNames[i] = TAutoArrayPtr<char>(new char[strlen(name) + 1]);
        if (!aNames[i].get())
            throw TAllocationFailure();
        strcpy(aNames[i].get(), name);
        aPlayerTraitsImp[i].m_pName = aNames[i].get();
    }
    return true;
}
