// The game looks up music by its engine name. The campaign editor
// displays the corresponding title from CmpMusic.txt.
#ifndef HOMM3_CAMPAIGNMUSIC_H
#define HOMM3_CAMPAIGNMUSIC_H
#include "Platform/Utf8.h"

// The engine name is fixed. The loader reads the display title
// from CmpMusic.txt.
struct SCampaignMusicCue {
    utf8::View m_name;
    utf8::View m_track;
};

enum ECampaignMusicConstants {
    CAMPAIGN_MUSIC_CUE_COUNT = 49
};

extern const SCampaignMusicCue* g_campaignMusicTraits;

bool InitializeCampaignMusicTraitsTable();

#endif
