// The campaign editor lists these movie titles and shows the selected
// preview image. The game uses its own playback table.
#ifndef HOMM3_CAMPAIGNMOVIE_H
#define HOMM3_CAMPAIGNMOVIE_H
#include "Platform/Utf8.h"

// Each static preview filename is paired with a title from CmpMovie.txt.
struct TCampaignMovieTraits {
    utf8::View m_imageName;
    utf8::View m_name;
};

enum ECampaignMovieConstants {
    CAMPAIGN_MOVIE_COUNT = 101,
    // Armageddon's Blade campaigns offer only the first 57 movies.
    CAMPAIGN_MOVIE_COUNT_AB = 57
};

bool InitializeCampaignMovieTraitsTable();

extern const TCampaignMovieTraits (&g_campaignMovieTraits)[CAMPAIGN_MOVIE_COUNT];

#endif
