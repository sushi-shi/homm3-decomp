// The player traits table: each player's display name and colour name,
// from plcolors.txt.
#include "Editor/common.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "messages.h"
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
    TResourcePtr<TTextResource> text(ResourceManager::GetText("plcolors.txt"));
    if (!text.get())
        throw TRuntimeError();
    for (i32 i = 0; i < kNumPlayers; ++i) {
        auto color = text->GetText(i);
        aPlayerTraitsImp[i].m_pColorName = ResourceManager::KeepText(color);
        aPlayerTraitsImp[i].m_pName = ResourceManager::KeepText(language::FormatText(kPlayerNameFmtStr, i + 1, color));
    }
    return true;
}
