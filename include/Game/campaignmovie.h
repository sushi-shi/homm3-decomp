// The campaign movie table (campaignmovie.cpp). The game declares the table
// beside the music cues and never reads it; only the campaign editor calls
// the loader.
#ifndef HOMM3_CAMPAIGNMOVIE_H
#define HOMM3_CAMPAIGNMOVIE_H

// One movie: its preview image (a static PCX name) and the display name the
// loader copies from CmpMovie.txt.
struct TCampaignMovieTraits {
    const char* m_imageName;
    char* m_name;
};

// The loader's bound: 0x194 bytes of text-line pointers, 101 rows.
enum ECampaignMovieConstants {
    CAMPAIGN_MOVIE_COUNT = 101,
    // The movies an Armageddon's Blade campaign may use.
    CAMPAIGN_MOVIE_COUNT_AB = 57
};

bool initializeCampaignMovieTraitsTable();

extern const TCampaignMovieTraits (&g_campaignMovieTraits)[CAMPAIGN_MOVIE_COUNT];
extern TCampaignMovieTraits g_campaignMovieTraitsImp[CAMPAIGN_MOVIE_COUNT];

#endif
