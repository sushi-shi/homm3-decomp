// The game looks up music by its engine name. The campaign editor
// displays the corresponding title from CmpMusic.txt.
#ifndef HOMM3_CAMPAIGNMUSIC_H
#define HOMM3_CAMPAIGNMUSIC_H

#include "va.h"

// The Windows table at 0x66c090 holds a static engine name in each row.
// The loader fills the second pointer. The type and field names are inferred.
struct SCampaignMusicCue {
    const char* m_name;
    char* m_track;
};
SIZE(SCampaignMusicCue, 8);

#include "campaignmovie.h"

enum ECampaignMusicConstants {
    CAMPAIGN_MUSIC_CUE_COUNT = 49,
    // TCampaign::_TImpl starts a new campaign with GoodTheme.
    // The scenario prologue stores its own music selection.
    CAMPAIGN_MUSIC_DEFAULT_CUE = 0x22
};

extern SCampaignMusicCue g_campaignMusicCues[CAMPAIGN_MUSIC_CUE_COUNT];
extern const SCampaignMusicCue* g_campaignMusicTraits;

bool InitializeCampaignMusicTraitsTable();

#endif  /* HOMM3_CAMPAIGNMUSIC_H */
