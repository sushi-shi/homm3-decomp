#ifndef HOMM3_CAMPAIGNWINDOW_H
#define HOMM3_CAMPAIGNWINDOW_H

#include "binkmanager.h"
#include "savegame.h"
#include "window.h"

struct message;
class Bitmap816;

// The player chooses a built-in campaign from one of three pages.
class TCampaignWindow : public heroWindow {
public:
    // Each campaign has its own preview ID. The seven captions and
    // check marks are shared across pages.
    //
    // Evidence: Dreamcast names the captions, first seven campaigns and checks.
    // Windows inserts thirteen more campaigns before FIRST_CHECK_ID.
    // Their names follow the filenames in campaignMapNames.
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 100,
        CAMP1_TEXT_ID = 101,
        CAMP2_TEXT_ID = 102,
        CAMP3_TEXT_ID = 103,
        CAMP4_TEXT_ID = 104,
        CAMP5_TEXT_ID = 105,
        CAMP6_TEXT_ID = 106,
        SECRET_TEXT_ID = 107,
        CAMPAIGN1_ID = 108,
        CAMPAIGN2_ID = 109,
        CAMPAIGN3_ID = 110,
        CAMPAIGN4_ID = 111,
        CAMPAIGN5_ID = 112,
        CAMPAIGN6_ID = 113,
        CAMPAIGN_SECRET_ID = 114,
        CAMPAIGN_AB_ID = 115,
        CAMPAIGN_BLOOD_ID = 116,
        CAMPAIGN_SLAYER_ID = 117,
        CAMPAIGN_FESTIVAL_ID = 118,
        CAMPAIGN_FOOL_ID = 119,
        CAMPAIGN_FIRE_ID = 120,
        CAMPAIGN_CRAG_ID = 121,
        CAMPAIGN_YOG_ID = 122,
        CAMPAIGN_GEM_ID = 123,
        CAMPAIGN_GELU_ID = 124,
        CAMPAIGN_SANDRO_ID = 125,
        CAMPAIGN_FINAL_ID = 126,
        CAMPAIGN_SOD_SECRET_ID = 127,
        FIRST_CHECK_ID = 128,
        SECOND_CHECK_ID = 129,
        THIRD_CHECK_ID = 130,
        FOURTH_CHECK_ID = 131,
        FIFTH_CHECK_ID = 132,
        SIXTH_CHECK_ID = 133,
        LAST_CHECK_ID = 134
    };

    enum { NWIDGETS = 77 };

    // The movie and its still image occupy the same rectangle.
    enum EPreviewSize {
        PREVIEW_WIDTH = 200,
        PREVIEW_HEIGHT = 116
    };

    // Each page covers consecutive entries in CampaignSmacks.
    enum ECampaignSets {
        CAMPAIGN_SET_ROE = 0,
        CAMPAIGN_SET_AB = 1,
        CAMPAIGN_SET_SOD = 2
    };

    // Evidence: Dreamcast places these five members at +0x44 through +0x54.
    // Windows initializes the first two at +0x4c and +0x50. The remaining
    // pointers account for the unused space before the availability flags.
    int lastActive;
    int currentCampVideo;
    void* saveVideoFile;               // +0x54
    Bitmap816* CheckMark;              // +0x58

private:
    const widget* RolloverWidget;      // +0x5c

public:
    // The save flags include a custom slot. Only the campaigns before
    // that slot have previews here.
    bool m_campaignAvailable[CAMPAIGN_CUSTOM + 1];
    // Index of the first built-in campaign on the current page.
    int m_firstCampaign;

    // Dreamcast takes only an int newCampaign. The Windows constructor
    // tests a byte and takes a separate page number. The bool signature
    // fits the Chinese SoD jump interval at 0x4ac650.
    TCampaignWindow(bool newCampaign, int campaignSet);
    virtual ~TCampaignWindow();
    void DoModal();
    void openPreview(int campaignIndex);
    void HideText();

private:
    static int CampaignWindowHandler(message& msg);

    // Evidence: Declared on Dreamcast. No implementation has been located.
    int convertID2HelpID(int id) const;
};

// Every row owns a still image and a saved playback state. Hovering
// a preview restores that row's state and restarts its movie.
//
// Dreamcast names CampaignSmackStruct and CampaignSmacks. It has seven
// 0x48-byte rows. Windows adds the image and widget ID before the
// 0x30-byte playback state and keeps twenty rows at 0x66c498.
struct CampaignSmackStruct {
    int m_video;
    int m_x;
    int m_y;
    int m_textX;
    int m_textY;
    int m_textWidth;
    const char* m_image;
    int m_widgetId;
    BinkManager::BinkManagerStruct m_binkState;
};
SIZE(CampaignSmackStruct, 0x50);
extern CampaignSmackStruct CampaignSmacks[CAMPAIGN_CUSTOM];

extern THelpText gCampaignWindowHelp[24];

// Indexed in the same order as CampaignSmacks.
extern char* campaignMapNames[CAMPAIGN_CUSTOM];

#endif  /* HOMM3_CAMPAIGNWINDOW_H */
