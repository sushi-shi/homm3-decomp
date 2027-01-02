#ifndef HOMM3_CAMPAIGNWINDOW_H
#define HOMM3_CAMPAIGNWINDOW_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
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

    i32 lastActive;
    i32 currentCampVideo;
    void* saveVideoFile;
    Bitmap816* CheckMark;

private:
    const widget* RolloverWidget;

public:
    // The save flags include a custom slot. Only the campaigns before
    // that slot have previews here.
    bool m_campaignAvailable[CAMPAIGN_CUSTOM + 1];
    // Index of the first built-in campaign on the current page.
    i32 m_firstCampaign;

    TCampaignWindow(bool newCampaign, i32 campaignSet);
    virtual ~TCampaignWindow();
    using heroWindow::DoModal;
    void DoModal();
    void openPreview(i32 campaignIndex);
    void HideText();

private:
    static i32 CampaignWindowHandler(message& msg);

    i32 convertID2HelpID(i32 id) const;
};

// Every row owns a still image and a saved playback state. Hovering
// a preview restores that row's state and restarts its movie.
struct CampaignSmackStruct {
    i32 m_video;
    i32 m_x;
    i32 m_y;
    i32 m_textX;
    i32 m_textY;
    i32 m_textWidth;
    utf8::View m_image;
    i32 m_widgetId;
    BinkManager::BinkManagerStruct m_binkState;
};
extern CampaignSmackStruct CampaignSmacks[CAMPAIGN_CUSTOM];

extern THelpText gCampaignWindowHelp[24];

// Indexed in the same order as CampaignSmacks.
extern const utf8::View campaignMapNames[CAMPAIGN_CUSTOM];

#endif
