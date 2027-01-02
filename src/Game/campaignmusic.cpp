// Campaign music cues. The loader measures the track names in CmpMusic.txt
// and copies them into one buffer.

#include <string.h>
#include <string>

#include "campaignmusic.h"

#include "resourceptr.h"
#include "resourcemanager.h"
#include "textresource.h"

SCampaignMusicCue g_campaignMusicCues[CAMPAIGN_MUSIC_CUE_COUNT] = {
    { "CampainMusic01", NULL },
    { "CampainMusic02", NULL },
    { "CampainMusic03", NULL },
    { "CampainMusic04", NULL },
    { "CampainMusic05", NULL },
    { "CampainMusic06", NULL },
    { "CampainMusic07", NULL },
    { "CampainMusic08", NULL },
    { "CampainMusic09", NULL },
    { "AiTheme0", NULL },
    { "AiTheme1", NULL },
    { "AiTheme2", NULL },
    { "Combat01", NULL },
    { "Combat02", NULL },
    { "Combat03", NULL },
    { "Combat04", NULL },
    { "CstleTown", NULL },
    { "TowerTown", NULL },
    { "Rampart", NULL },
    { "InfernoTown", NULL },
    { "NecroTown", NULL },
    { "Dungeon", NULL },
    { "Stronghold", NULL },
    { "FortressTown", NULL },
    { "ElemTown", NULL },
    { "Dirt", NULL },
    { "Sand", NULL },
    { "Grass", NULL },
    { "Snow", NULL },
    { "Swamp", NULL },
    { "Rough", NULL },
    { "Underground", NULL },
    { "Lava", NULL },
    { "Water", NULL },
    { "GoodTheme", NULL },
    { "NeutralTheme", NULL },
    { "EvilTheme", NULL },
    { "SecretTheme", NULL },
    { "LoopLepr", NULL },
    { "MainMenu", NULL },
    { "Win Scenario", NULL },
    { "CampainMusic10", NULL },
    { "BladeABCampaign", NULL },
    { "BladeDBCampaign", NULL },
    { "BladeDSCampaign", NULL },
    { "BladeFLCampaign", NULL },
    { "BladeFWCampaign", NULL },
    { "BladePFCampaign", NULL },
    { "CampainMusic11", NULL }
};

const SCampaignMusicCue* g_campaignMusicTraits = g_campaignMusicCues;

bool InitializeCampaignMusicTraitsTable()
{
    TResourcePtr<TTextResource> textResource(
        ResourceManager::GetText(
            "CmpMusic.txt"));
    if (!textResource.get())
        return false;

    for (u32 cue = 0; cue < CAMPAIGN_MUSIC_CUE_COUNT; ++cue)
        g_campaignMusicCues[cue].m_track = ResourceManager::KeepText(textResource->GetText(cue));
    return true;
}
