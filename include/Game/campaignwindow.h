#ifndef HOMM3_CAMPAIGNWINDOW_H
#define HOMM3_CAMPAIGNWINDOW_H

#include "binkmanager.h"
// EKeyCodes: the handler closes on KEYCODE_ESCAPE.
#include "inputmgr.h"
#include "window.h"

class message;
class Bitmap816;

class TCampaignWindow : public heroWindow {
public:
    // The three plates and the backdrop all answer 100.
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 100,
        PREVIEW_FIRST_ID = 101,
        PREVIEW_LAST_ID = 107,
        CAMPAIGN_FIRST_ID = 108,
        CAMPAIGN_LAST_ID = 127,
        CHECK_FIRST_ID = 128
    };

    enum { NWIDGETS = 77 };

    // Every preview still is 200x116, in OpenPreview's VideoOpen call and
    // again in the bitmapBorder16 it builds for the same row.
    enum EPreviewSize {
        PREVIEW_WIDTH = 200,
        PREVIEW_HEIGHT = 116
    };

    // The pages of campaigns the dialog selects between, and the
    // constructor's second argument. Seven, six and seven rows are
    // exactly Restoration of Erathia's, Armageddon's Blade's and Shadow
    // of Death's campaign counts, in shipping order.
    enum ECampaignSets {
        CAMPAIGN_SET_ROE = 0,
        CAMPAIGN_SET_AB = 1,
        CAMPAIGN_SET_SOD = 2
    };

    // The one campaign row that unlocks only when every other row on its
    // page is finished: the constructor seeds it available with the rest
    // of the Armageddon's Blade page and then clears it on the first
    // incomplete sibling, skipping itself in that test. Its state is
    // also what gates the page's forward plate.
    enum ECampaignRows {
        CAMPAIGN_ROW_AB_SEALED = 11
    };

    // The handler dispatches on the escape key (KEYCODE_ESCAPE) with a
    // switch.

    // The constructor seeds 0 and -1 into them before any other derived store.
    int lastActive;
    int currentCampVideo;
    void* saveVideoFile;
    Bitmap816* CheckMark;

private:
    const widget* RolloverWidget;

public:
    unsigned char m_campaignAvailable[21];
    // The handler subtracts it (plus 7) from a campaign id to reach that
    // campaign's preview widget, so it is the ordinal of the first
    // campaign the current page shows; the constructor seeds 0, 7 or 13.
    int m_firstCampaign;

    // Complete narrows that flag to a byte and adds the campaign-set slot.
    // Native bool versus unsigned char remains unresolved.
    TCampaignWindow(bool newGame, int newCampaign);
    virtual ~TCampaignWindow();
    void DoModal();
    void openPreview(int campaignIndex);
    void HideText();

private:
    int convertID2HelpID(int id) const;
};

struct SCampaignPreview {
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
extern SCampaignPreview CampaignSmacks[20];

extern THelpText gCampaignWindowHelp[24];

// The twenty campaign data-file names the handler hands to
// SCampaign::select_campaign.
extern char* campaignMapNames[20];

#endif
