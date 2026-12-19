// The campaign editor lists these movie titles and shows the selected
// preview image. The game uses its own playback table.
//
// Evidence: The type and loader names follow the campaign map table by analogy.
#ifndef HOMM3_CAMPAIGNMOVIE_H
#define HOMM3_CAMPAIGNMOVIE_H

#include "va.h"

// Each static preview filename is paired with a title from CmpMovie.txt.
struct TCampaignMovieTraits {
    const char* m_imageName;
    char* m_name;
};
SIZE(TCampaignMovieTraits, 8);

enum ECampaignMovieConstants {
    CAMPAIGN_MOVIE_COUNT = 101,
    // Armageddon's Blade campaigns offer only the first 57 movies.
    CAMPAIGN_MOVIE_COUNT_AB = 57
};

bool InitializeCampaignMovieTraitsTable();

extern const TCampaignMovieTraits (&g_campaignMovieTraits)[CAMPAIGN_MOVIE_COUNT];
extern TCampaignMovieTraits g_campaignMovieTraitsImp[CAMPAIGN_MOVIE_COUNT];

#endif  /* HOMM3_CAMPAIGNMOVIE_H */
