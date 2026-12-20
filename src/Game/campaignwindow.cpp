#include "va.h"

#include "campaignwindow.h"

#include "binkmanager.h"
#include "border.h"
#include "button.h"
#include "font.h"
#include "game.h"
#include "netmsg.h"
#include "inputmgr.h"
#include "kb.h"
#include "message.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// Each box gives the CampaignSmacks index of a 200 x 116 preview.
// The table follows save order. Here are the three pages on screen,
// with the top edge of each row measured in pixels.
//
//    y    Restoration of Erathia   Armageddon's Blade   Shadow of Death
//   72        [ 0]      [ 4]         [ 7]      [ 8]      [15]      [16]
//  244       [ 1]  [ 2]  [ 5]       [ 9]  [10]  [12]    [13]  [17]  [14]
//  414       [ 3]     [ 6]          [11]                [18]     [19]
DATA(0x0066c498) CampaignSmackStruct CampaignSmacks[CAMPAIGN_CUSTOM] = {
    { 7, 90, 72, 58, 192, 270, "campgd1s.pcx", TCampaignWindow::CAMPAIGN1_ID, { NULL } },
    { 8, 42, 244, 8, 364, 270, "campgd2s.pcx", TCampaignWindow::CAMPAIGN2_ID, { NULL } },
    { 10, 313, 244, 276, 364, 270, "campneus.pcx", TCampaignWindow::CAMPAIGN3_ID, { NULL } },
    { 9, 33, 414, 0, 532, 270, "campgd3s.pcx", TCampaignWindow::CAMPAIGN4_ID, { NULL } },
    { 11, 539, 72, 504, 192, 270, "campev1s.pcx", TCampaignWindow::CAMPAIGN5_ID, { NULL } },
    { 12, 585, 244, 565, 364, 235, "campev2s.pcx", TCampaignWindow::CAMPAIGN6_ID, { NULL } },
    { 13, 404, 414, 368, 532, 270, "campscts.pcx", TCampaignWindow::CAMPAIGN_SECRET_ID, { NULL } },
    { 14, 90, 72, 58, 192, 270, "camp1ab7.pcx", TCampaignWindow::CAMPAIGN_AB_ID, { NULL } },
    { 15, 539, 72, 504, 192, 270, "Camp1DB2.pcx", TCampaignWindow::CAMPAIGN_BLOOD_ID, { NULL } },
    { 16, 42, 244, 8, 364, 270, "camp1ds1.pcx", TCampaignWindow::CAMPAIGN_SLAYER_ID, { NULL } },
    { 17, 313, 244, 276, 364, 270, "camp1fl3.pcx", TCampaignWindow::CAMPAIGN_FESTIVAL_ID, { NULL } },
    { 18, 33, 414, 0, 532, 270, "camp1fw1.pcx", TCampaignWindow::CAMPAIGN_FOOL_ID, { NULL } },
    { 19, 585, 244, 565, 364, 235, "camp1pf2.pcx", TCampaignWindow::CAMPAIGN_FIRE_ID, { NULL } },
    { 20, 42, 244, 8, 364, 270, "camphs1.pcx", TCampaignWindow::CAMPAIGN_CRAG_ID, { NULL } },
    { 21, 585, 244, 565, 364, 235, "campbb1.pcx", TCampaignWindow::CAMPAIGN_YOG_ID, { NULL } },
    { 22, 90, 72, 58, 192, 270, "campnb1.pcx", TCampaignWindow::CAMPAIGN_GEM_ID, { NULL } },
    { 23, 539, 72, 504, 192, 270, "campel1.pcx", TCampaignWindow::CAMPAIGN_GELU_ID, { NULL } },
    { 24, 313, 244, 276, 364, 270, "camprn1.pcx", TCampaignWindow::CAMPAIGN_SANDRO_ID, { NULL } },
    { 25, 33, 414, 0, 532, 270, "campua1.pcx", TCampaignWindow::CAMPAIGN_FINAL_ID, { NULL } },
    { 26, 404, 414, 368, 532, 270, "campsp1.pcx", TCampaignWindow::CAMPAIGN_SOD_SECRET_ID, { NULL } }
};

// Evidence: Dreamcast keeps the active dialog pointer local to this file.
DATA(0x00694e2c) static TCampaignWindow* g_campaignWindow;

// Armageddon's Blade has six campaigns, so its seventh caption is absent.
//
// Evidence: Dreamcast hides all seven captions unconditionally. Chinese SoD
// 0x4ac490 and the Windows expansions test each lookup first.
DC_ADDRESS(0x05b53c, 0x34)
MAC_ADDRESS(0x069d8c, 0x60)
DC_LOC(78, 5)
void TCampaignWindow::HideText()
{
    for (int line = CAMP1_TEXT_ID; line <= SECRET_TEXT_ID; ++line) {
        widget* text = GetWidget(line);
        if (text)
            text->hide();
    }
}

// Start the movie and save its playback state in the row. Detach the
// handle so the next preview can open its own movie. Until the player
// points at this row, the window displays its still image.
VA(0x0045e7c0, 0x27A)
MAC_ADDRESS(0x069dec, 0x190)
OD_ADDRESS(0x4ac4f0, 0x118)
void TCampaignWindow::openPreview(int campaignIndex)
{
    CampaignSmackStruct* preview = &CampaignSmacks[campaignIndex];

    VideoOpen(preview->m_video, preview->m_x, preview->m_y, PREVIEW_WIDTH,
              PREVIEW_HEIGHT, 1, false, true);
    BinkManager::playingBINK.paused = 0;
    BinkPause(BinkManager::playingBINK.bink, 0);
    preview->m_binkState = BinkManager::playingBINK;
    BinkManager::playingBINK.bink = NULL;

    Widgets.push_back(new bitmapBorder16(preview->m_x, preview->m_y,
        PREVIEW_WIDTH, PREVIEW_HEIGHT, preview->m_widgetId, preview->m_image,
        widget::BITMAP_BORDER));
}

// Starting a new campaign resets the saved state. Revisiting the chooser
// after a win keeps the progress used to unlock the next campaigns.
//
// Evidence: Dreamcast calls clear(). Chinese SoD 0x4ac650 constructs a temporary,
// assigns it and destroys it before fill_n. All fourteen tests call the
// completion accessor at 0x4ad0d0.
VA(0x0045ea40, 0x692)
DC_ADDRESS(0x05b570, 0x790)
MAC_ADDRESS(0x069f7c, 0xb58)
OD_ADDRESS(0x4ac650, 0x85f)
DC_LOC(86, 173)
TCampaignWindow::TCampaignWindow(bool newCampaign, int campaignSet)
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
{
    g_campaignWindow = this;
    lastActive = 0;
    currentCampVideo = -1;

    if (newCampaign)
        gpGame->sCampaign = t_campaign_state();

    std::fill_n(m_campaignAvailable, sizeof(m_campaignAvailable), false);

    switch (campaignSet) {
    case CAMPAIGN_SET_ROE:
        m_firstCampaign = CAMPAIGN_GOOD1;
        m_campaignAvailable[CAMPAIGN_GOOD1] = true;
        m_campaignAvailable[CAMPAIGN_NEUTRAL1] = true;
        m_campaignAvailable[CAMPAIGN_EVIL1] = true;
        if (gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_GOOD1)
                && gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_NEUTRAL1)
                && gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_EVIL1)) {
            m_campaignAvailable[CAMPAIGN_GOOD2] = true;
            m_campaignAvailable[CAMPAIGN_EVIL2] = true;
        }
        if (gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_GOOD2)
                && gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_EVIL2))
            m_campaignAvailable[CAMPAIGN_GOOD3] = true;
        if (gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_GOOD3))
            m_campaignAvailable[CAMPAIGN_SECRET1] = true;
        break;
    case CAMPAIGN_SET_AB: {
        m_firstCampaign = CAMPAIGN_AB;
        m_campaignAvailable[CAMPAIGN_AB] = true;
        m_campaignAvailable[CAMPAIGN_BLOOD] = true;
        m_campaignAvailable[CAMPAIGN_SLAYER] = true;
        m_campaignAvailable[CAMPAIGN_FESTIVAL] = true;
        m_campaignAvailable[CAMPAIGN_FIRE] = true;
        m_campaignAvailable[CAMPAIGN_FOOL] = true;
        // Foolhardy Waywardness unlocks after all five other campaigns.
        for (int chain = CAMPAIGN_AB; chain <= CAMPAIGN_FIRE; ++chain) {
            if (!gpGame->sCampaign.isCampaignCompleted(chain)
                    && chain != CAMPAIGN_FOOL) {
                m_campaignAvailable[CAMPAIGN_FOOL] = false;
                break;
            }
        }
        break;
    }
    case CAMPAIGN_SET_SOD:
        m_firstCampaign = CAMPAIGN_CRAG;
        m_campaignAvailable[CAMPAIGN_CRAG] = true;
        m_campaignAvailable[CAMPAIGN_YOG] = true;
        m_campaignAvailable[CAMPAIGN_GEM] = true;
        m_campaignAvailable[CAMPAIGN_GELU] = true;
        if (gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_CRAG)
                && gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_YOG)
                && gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_GEM)
                && gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_GELU))
            m_campaignAvailable[CAMPAIGN_SANDRO] = true;
        if (gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_SANDRO))
            m_campaignAvailable[CAMPAIGN_FINAL] = true;
        if (gpGame->sCampaign.isCampaignCompleted(CAMPAIGN_FINAL))
            m_campaignAvailable[CAMPAIGN_SECRET] = true;
        break;
    }

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new bitmapBorder16(0, 0, SCREEN_WIDTH,
        SCREEN_HEIGHT, BACKGROUND_ID,
        campaignSet == CAMPAIGN_SET_SOD ? "campbkx2.pcx" : "campback.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new button(658, 480, 132, 106, DIALOG_RETURN_CANCEL,
        "cmpscan.def", 0, 1, false, 0, widget::BUTTON));

    int campaign;
    for (campaign = 0; campaign < CAMPAIGN_CUSTOM; ++campaign) {
        if (m_campaignAvailable[campaign])
            openPreview(campaign);
    }

    if ((campaignSet == CAMPAIGN_SET_ROE && !m_campaignAvailable[CAMPAIGN_SECRET1])
            || campaignSet == CAMPAIGN_SET_AB
            || (campaignSet == CAMPAIGN_SET_SOD && !m_campaignAvailable[CAMPAIGN_SECRET]))
        Widgets.push_back(new bitmapBorder16(385, 401, 238, 143,
            BACKGROUND_ID, "campnosc.pcx", widget::BITMAP_BORDER));

    if (!m_campaignAvailable[CAMPAIGN_FOOL]
            && campaignSet == CAMPAIGN_SET_AB)
        Widgets.push_back(new bitmapBorder16(30, 414, 204, 119,
            BACKGROUND_ID, "camp1fwX.pcx", widget::BITMAP_BORDER));

    int last;
    switch (campaignSet) {
    case CAMPAIGN_SET_ROE:
        last = CAMPAIGN_SECRET1;
        break;
    case CAMPAIGN_SET_AB:
        last = CAMPAIGN_FIRE;
        break;
    case CAMPAIGN_SET_SOD:
        last = CAMPAIGN_SECRET;
        break;
    }

    for (campaign = m_firstCampaign; campaign <= last; ++campaign) {
        CampaignSmackStruct* preview = &CampaignSmacks[campaign];
        if (gpGame->sCampaign.isCampaignCompleted(campaign))
            Widgets.push_back(new bitmapBorder(
                preview->m_x + 6,
                preview->m_y + 74, 42, 40,
                campaign + FIRST_CHECK_ID - m_firstCampaign,
                "CampChk.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new textWidget(
            preview->m_textX,
            preview->m_textY,
            preview->m_textWidth, 34,
            gCampaignWindowHelp[campaign + 1].Rollover, "medfont.fnt",
            font::HEADING_HIGHLIGHT,
            campaign + CAMP1_TEXT_ID - m_firstCampaign,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    HideText();
}

VA_COMPGEN(0x0045f0e0, 0x21, SCALAR_DELETING_DTOR, TCampaignWindow)

VA_COMPGEN(0x0045f110, 0x100, IMPLICIT_DTOR, t_campaign_state)
MAC_COMPGEN_ADDRESS(0x06aaf4, 0xc8, IMPLICIT_DTOR, t_campaign_state)

VA_COMPGEN(0x0045f9e0, 0x265, VECTOR_COPY_ASSIGN, t_scenario_state)

VA(0x0045f210, 0xAE)
DC_ADDRESS(0x05bd00, 0x68)
MAC_ADDRESS(0x06abbc, 0x18c)
OD_ADDRESS(0x4ad330, 0x110)
DC_LOC(261, 17)
TCampaignWindow::~TCampaignWindow()
{
    // Retail bug: only the first six movies are closed. The secret
    // Restoration of Erathia campaign and both expansions keep their
    // handles open.
    for (int preview = 0; preview < 6; ++preview) {
        if (CampaignSmacks[preview].m_binkState.bink) {
            BinkManager::playingBINK = CampaignSmacks[preview].m_binkState;
            BinkManager::CloseBink();
            CampaignSmacks[preview].m_binkState = BinkManager::playingBINK;
        }
    }

    g_campaignWindow = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x0045f2c0, 0x2C)
DC_ADDRESS(0x05bd68, 0x2c)
MAC_ADDRESS(0x06ad48, 0x58)
OD_ADDRESS(0x4ad490, 0x3d)
DC_LOC(284, 5)
void TCampaignWindow::DoModal()
{
    gpSoundManager->StartMP3("MainMenu", 0, true);
    gpWindowManager->DoDialog(this, CampaignWindowHandler, 0);
}

// On hover, restore the selected preview and show its caption. Escape
// and Cancel both leave the chooser without selecting a campaign.
//
// Evidence: Dreamcast and Android have a file-local or free callback. The Windows
// private static member fits Chinese SoD jump bucket 3969 and places x
// and q between the observed terrain masks in both Windows builds.
VA(0x0045f2f0, 0x26C)
DC_ADDRESS(0x05bd94, 0x1b0)
MAC_ADDRESS(0x06ada0, 0x318)
OD_ADDRESS(0x4ad4e0, 0x2c6)
DC_LOC(291, 125)
int TCampaignWindow::CampaignWindowHandler(message& msg)
{
    // Dead in retail (never used; confirmed in Complete): x and q.
    DATA(0x00694e3c) static int x;
    DATA(0x00694e48) static int q;
    DATA(0x0066cad8) static int lastIMHoverID = -1;

    bool exitFlag = false;

    if (BinkManager::needsUpdate) {
        g_campaignWindow->DrawWindow(false, TCampaignWindow::FIRST_CHECK_ID,
                                     TCampaignWindow::LAST_CHECK_ID);
        gpWindowManager->UpdateScreen(BinkManager::playingBINK.x, BinkManager::playingBINK.y,
            BinkManager::playingBINK.w, BinkManager::playingBINK.h);
    }
    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case TCampaignWindow::CAMPAIGN1_ID:
            case TCampaignWindow::CAMPAIGN2_ID:
            case TCampaignWindow::CAMPAIGN3_ID:
            case TCampaignWindow::CAMPAIGN4_ID:
            case TCampaignWindow::CAMPAIGN5_ID:
            case TCampaignWindow::CAMPAIGN6_ID:
            case TCampaignWindow::CAMPAIGN_SECRET_ID:
            case TCampaignWindow::CAMPAIGN_AB_ID:
            case TCampaignWindow::CAMPAIGN_BLOOD_ID:
            case TCampaignWindow::CAMPAIGN_SLAYER_ID:
            case TCampaignWindow::CAMPAIGN_FESTIVAL_ID:
            case TCampaignWindow::CAMPAIGN_FOOL_ID:
            case TCampaignWindow::CAMPAIGN_FIRE_ID:
            case TCampaignWindow::CAMPAIGN_CRAG_ID:
            case TCampaignWindow::CAMPAIGN_YOG_ID:
            case TCampaignWindow::CAMPAIGN_GEM_ID:
            case TCampaignWindow::CAMPAIGN_GELU_ID:
            case TCampaignWindow::CAMPAIGN_SANDRO_ID:
            case TCampaignWindow::CAMPAIGN_FINAL_ID:
            case TCampaignWindow::CAMPAIGN_SOD_SECRET_ID: {
                int campaign = msg.codeY - TCampaignWindow::CAMPAIGN1_ID;
                gpGame->sCampaign.selectCampaign(
                    campaign, campaignMapNames[campaign]);
                BinkManager::playingBINK.paused = 1;
                BinkPause(BinkManager::playingBINK.bink, 1);
                exitFlag = true;
                break;
            }
            case DIALOG_RETURN_CANCEL:
                exitFlag = true;
                break;
            }
            break;
        }
    } else if (msg.id == MESSAGE_KEY_DOWN) {
        switch (msg.codeX) {
        case KEYCODE_ESCAPE:
            exitFlag = true;
            msg.codeY = DIALOG_RETURN_CANCEL;
            break;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        int hoverID = g_campaignWindow->findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            lastIMHoverID = hoverID;

            switch (hoverID) {
            case TCampaignWindow::CAMPAIGN1_ID:
            case TCampaignWindow::CAMPAIGN2_ID:
            case TCampaignWindow::CAMPAIGN3_ID:
            case TCampaignWindow::CAMPAIGN4_ID:
            case TCampaignWindow::CAMPAIGN5_ID:
            case TCampaignWindow::CAMPAIGN6_ID:
            case TCampaignWindow::CAMPAIGN_SECRET_ID:
            case TCampaignWindow::CAMPAIGN_AB_ID:
            case TCampaignWindow::CAMPAIGN_BLOOD_ID:
            case TCampaignWindow::CAMPAIGN_SLAYER_ID:
            case TCampaignWindow::CAMPAIGN_FESTIVAL_ID:
            case TCampaignWindow::CAMPAIGN_FOOL_ID:
            case TCampaignWindow::CAMPAIGN_FIRE_ID:
            case TCampaignWindow::CAMPAIGN_CRAG_ID:
            case TCampaignWindow::CAMPAIGN_YOG_ID:
            case TCampaignWindow::CAMPAIGN_GEM_ID:
            case TCampaignWindow::CAMPAIGN_GELU_ID:
            case TCampaignWindow::CAMPAIGN_SANDRO_ID:
            case TCampaignWindow::CAMPAIGN_FINAL_ID:
            case TCampaignWindow::CAMPAIGN_SOD_SECRET_ID: {
                CampaignSmackStruct* preview =
                    &CampaignSmacks[hoverID
                        - TCampaignWindow::CAMPAIGN1_ID];
                g_campaignWindow->HideText();
                g_campaignWindow->GetWidget(hoverID
                        - TCampaignWindow::CAMPAIGN1_ID
                        - g_campaignWindow->m_firstCampaign
                        + TCampaignWindow::CAMP1_TEXT_ID)->show();
                BinkManager::playingBINK = preview->m_binkState;
                BinkManager::playingBINK.paused = 0;
                BinkPause(BinkManager::playingBINK.bink, 0);
                BinkManager::RestartBink();
                break;
            }
            default:
                BinkManager::playingBINK.paused = 1;
                BinkPause(BinkManager::playingBINK.bink, 1);
                g_campaignWindow->HideText();
                break;
            }

            if (hoverID == DIALOG_RETURN_CANCEL)
                g_campaignWindow->GetWidget(DIALOG_RETURN_CANCEL)->send_message(
                    widget::WIDGET_SET_STATUS, widget::WIDGET_HIGHLIGHTED);
            else
                g_campaignWindow->GetWidget(DIALOG_RETURN_CANCEL)->send_message(
                    widget::WIDGET_CLEAR_STATUS, widget::WIDGET_HIGHLIGHTED);
            g_campaignWindow->DrawWindow(false,
                heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            gpWindowManager->UpdateScreen();
        }
    }
    if (exitFlag) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Evidence: The first seven filenames match Dreamcast in this order.
DATA(0x0066cadc) char* campaignMapNames[CAMPAIGN_CUSTOM] = {
    "Good1.h3c", "Good2.h3c", "Neutral1.h3c", "Good3.h3c", "Evil1.h3c", "Evil2.h3c", "Secret1.h3c", "AB.h3c",
    "blood.h3c", "slayer.h3c", "festival.h3c", "fool.h3c", "fire.h3c", "crag.h3c", "yog.h3c", "gem.h3c",
    "gelu.h3c", "sandro.h3c", "final.h3c", "secret.h3c"
};

VA_COMPGEN(0x004601f0, 0x1A4, VECTOR_COPY_ASSIGN, type_artifact)
