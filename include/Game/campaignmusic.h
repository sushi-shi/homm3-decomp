#ifndef HOMM3_CAMPAIGNMUSIC_H
#define HOMM3_CAMPAIGNMUSIC_H

// One row of the game's music-cue table: the cue's engine name and the track
// name CmpMusic.txt supplies for it.
struct SCampaignMusicCue {
    const char* m_name;
    char* m_track;
};

#include "campaignmovie.h"

// Forty-nine cues, and the loader's own loop bound twice over: its first pass
// walks the text resource to a byte offset of 0xc4 (49 * 4) and its second
// stops the table cursor.
enum ECampaignMusicConstants {
    CAMPAIGN_MUSIC_CUE_COUNT = 49,
    // The cue a new campaign scenario starts with (TScenario's constructor).
    CAMPAIGN_MUSIC_DEFAULT_CUE = 0x22
};

extern SCampaignMusicCue g_campaignMusicCues[CAMPAIGN_MUSIC_CUE_COUNT];
extern const SCampaignMusicCue* g_campaignMusicTraits;

bool initializeCampaignMusicTable();

#endif
