#include "va.h"

#include "campaignwindow.h"

#include "binkmanager.h"
#include "border.h"
#include "button.h"
#include "font.h"
#include "game.h"
#include "netmsg.h"
#include "kb.h"
#include "message.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

DATA(0x0066c498) CampaignSmackStruct CampaignSmacks[20] = {
    { 7, 90, 72, 58, 192, 270, "campgd1s.pcx", 108, { NULL } },
    { 8, 42, 244, 8, 364, 270, "campgd2s.pcx", 109, { NULL } },
    { 10, 313, 244, 276, 364, 270, "campneus.pcx", 110, { NULL } },
    { 9, 33, 414, 0, 532, 270, "campgd3s.pcx", 111, { NULL } },
    { 11, 539, 72, 504, 192, 270, "campev1s.pcx", 112, { NULL } },
    { 12, 585, 244, 565, 364, 235, "campev2s.pcx", 113, { NULL } },
    { 13, 404, 414, 368, 532, 270, "campscts.pcx", 114, { NULL } },
    { 14, 90, 72, 58, 192, 270, "camp1ab7.pcx", 115, { NULL } },
    { 15, 539, 72, 504, 192, 270, "Camp1DB2.pcx", 116, { NULL } },
    { 16, 42, 244, 8, 364, 270, "camp1ds1.pcx", 117, { NULL } },
    { 17, 313, 244, 276, 364, 270, "camp1fl3.pcx", 118, { NULL } },
    { 18, 33, 414, 0, 532, 270, "camp1fw1.pcx", 119, { NULL } },
    { 19, 585, 244, 565, 364, 235, "camp1pf2.pcx", 120, { NULL } },
    { 20, 42, 244, 8, 364, 270, "camphs1.pcx", 121, { NULL } },
    { 21, 585, 244, 565, 364, 235, "campbb1.pcx", 122, { NULL } },
    { 22, 90, 72, 58, 192, 270, "campnb1.pcx", 123, { NULL } },
    { 23, 539, 72, 504, 192, 270, "campel1.pcx", 124, { NULL } },
    { 24, 313, 244, 276, 364, 270, "camprn1.pcx", 125, { NULL } },
    { 25, 33, 414, 0, 532, 270, "campua1.pcx", 126, { NULL } },
    { 26, 404, 414, 368, 532, 270, "campsp1.pcx", 127, { NULL } }
};
// Source-private in the Dreamcast compiland. Retail's constructor stores the
// active dialog here and its destructor clears it before destroying the base.
DATA(0x00694e2c) static TCampaignWindow* g_campaignWindow;

// Complete-only campaign-preview table. Each 0x50-byte row has eight
// descriptor dwords followed by a 12-dword snapshot of the
// BinkManager::playingBINK aggregate. The constructor/helper own the
// initialized rows; this TU view intentionally makes no DATA claim yet. The
// row type and the caption block live in campaignwindow.h.

// Dreamcast emits it out of line; inlined at all three call sites. DC line
// 81 calls widget::hide. Complete adds a null guard: both handler copies
// test GetWidget's result before sending WIDGET_CLEAR_STATUS (DC has no
// guard).
DC_ADDRESS(0x05b53c, 0x34)
MAC_ADDRESS(0x069d8c, 0x60)
DC_LOC(78, 5)
void TCampaignWindow::HideText()
{
    for (int line = CAPTION_FIRST_ID; line <= CAPTION_LAST_ID; ++line) {
        widget* text = GetWidget(line);
        if (text)
            text->hide();
    }
}

// One preview row's video: open it at the row's own position, pause the
// track, snapshot the Bink playback state into the row and clear
// its first track so the next row opens a fresh one, then hang the row's still on
// the window. The destructor and the hover handler restore that snapshot.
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
        0x800));
}

// E:\gamedcs\campaignwindow.cpp:86
// `ret 8` against two parameters: +8 byte-domain reset flag, +0xc int
// campaign-set selector, both slots reused as temps once dead. DC's single
// int newCampaign is the reset flag, not the added campaign-set selector.
// EH frame with twelve unwind states and `sub esp, 0x8c`.

// Retail's t_campaign_state copy assignment and destructor are compiler-generated;
// this constructor expands them for the newCampaign (reset) arm, while game::Load calls
// the same COMDATs (0x4bdc70, 0x45f110) out of line. DC 93 calls
// t_campaign_state::clear(); an inline `clear() { *this = t_campaign_state(); }` call site
// measured 94.12% (87.06% later), so the direct assignment stays.
// Mac clears campaignAvailable as a counted, unguarded byte loop that
// reloads its value from a constant each store: std::fill_n's const-ref
// value (Mac's memset is a bzero call, and its std::fill keeps a range
// guard). VC6 folds the loop into the same 21-byte store run.
// The row loop reads its preview through one row pointer, as openPreview
// and the hover handler do.
// Retail calls ~vector<t_scenario_state> under the temporary's ~t_campaign_state where the
// direct member reads expanded it: the inline replay fits retail only with
// two or more free (cb <= 40) root candidates between the temporary and the
// reserve. The statements between them are the fill and the thirteen
// completed-campaign tests of the switch, so those tests go through
// t_campaign_state's accessor. The accessor is inferred from that count (this
// constructor is the only reader outside t_campaign_state); its name is not proven.
// Failed probes: named t_campaign_state local (94.42%), std::fill (93.82%), `last`
// default (96.53%), caption local (96.43%), two invented derived-vector
// shadow types cast onto t_campaign_state (retired: they suppressed ~t_campaign_state);
// braces on the reset arm, help-row pointer, id operand order,
// reference/const preview: flat.
VA(0x0045ea40, 0x692)
DC_ADDRESS(0x05b570, 0x790)
MAC_ADDRESS(0x069f7c, 0xb58)  // campbkx2.pcx + vtable/global stores; Complete narrows the reset flag and adds the campaign-set slot;
DC_LOC(86, 173)
TCampaignWindow::TCampaignWindow(bool newCampaign, int campaignSet)
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    g_campaignWindow = this;
    lastActive = 0;
    currentCampVideo = -1;

    if (newCampaign)
        gpGame->sCampaign = t_campaign_state();

    std::fill_n(m_campaignAvailable, sizeof(m_campaignAvailable), false);

    // Retail dispatches this three ways with `sub eax,0; je / dec; je /
    // dec; jne`, the switch selector form, not a compare chain.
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

    Widgets.push_back(new bitmapBorder16(0, 0, WINDOW_SCREEN_WIDTH,
        WINDOW_SCREEN_HEIGHT, BACKGROUND_ID,
        campaignSet == CAMPAIGN_SET_SOD ? "campbkx2.pcx" : "campback.pcx",
        0x800));
    Widgets.push_back(new button(658, 480, 132, 106, DIALOG_RETURN_CANCEL,
        "cmpscan.def", 0, 1, false, 0, 2));

    for (int campaign = 0; campaign < 20; ++campaign) {
        if (m_campaignAvailable[campaign])
            openPreview(campaign);
    }

    if ((campaignSet == CAMPAIGN_SET_ROE && !m_campaignAvailable[CAMPAIGN_SECRET1])
            || campaignSet == CAMPAIGN_SET_AB
            || (campaignSet == CAMPAIGN_SET_SOD && !m_campaignAvailable[CAMPAIGN_SECRET]))
        Widgets.push_back(new bitmapBorder16(385, 401, 238, 143,
            BACKGROUND_ID, "campnosc.pcx", 0x800));

    if (!m_campaignAvailable[CAMPAIGN_FOOL]
            && campaignSet == CAMPAIGN_SET_AB)
        Widgets.push_back(new bitmapBorder16(30, 414, 204, 119,
            BACKGROUND_ID, "camp1fwX.pcx", 0x800));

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
                campaign + CHECK_FIRST_ID - m_firstCampaign,
                "CampChk.pcx", 0x800));
        Widgets.push_back(new textWidget(
            preview->m_textX,
            preview->m_textY,
            preview->m_textWidth, 34,
            gCampaignWindowHelp[campaign + 1].Rollover, "medfont.fnt",
            font::HEADING_HIGHLIGHT,
            campaign + CAPTION_FIRST_ID - m_firstCampaign,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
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
DC_LOC(261, 17)
TCampaignWindow::~TCampaignWindow()
{
    // Six Complete campaign previews retain independent copies of the Bink
    // playback state. Restore each live copy, close it, then preserve the cleared
    // state back into its row.
    // Retail bug: only rows 0..5 are visited, so the seventh Restoration of
    // Erathia row and every Armageddon's Blade and Shadow of Death row
    // (6..19) never close the Bink handle openPreview left in them.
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

// Dreamcast has a file-local callback. In SoD the private static member
// gives the observed jump bucket 3969. At function scope x and q also
// land between the observed terrain masks in both Windows builds.
// SoD 3.1 stores the switch selectors at EBP - 0x14, -0x18, -0x1c
// and -0x20. The selection arm saves the campaign index at -8.
// The flag is one byte at 0x4ad4e9 and Mac tests its low byte at 0x6b070.
VA(0x0045f2f0, 0x26C)
DC_ADDRESS(0x05bd94, 0x1b0)
MAC_ADDRESS(0x06ada0, 0x318)  // DoModal address-take + Complete video/widget CFG
OD_ADDRESS(0x4ad4e0, 0x2c6)
DC_LOC(291, 125)
int TCampaignWindow::CampaignWindowHandler(message& msg)
{
    // Dead in retail (never used; confirmed in Complete):
    DATA(0x00694e3c) static int x;
    DATA(0x00694e48) static int q;
    DATA(0x0066cad8) static int lastIMHoverID = -1;

    bool exitFlag = false;

    if (BinkManager::needsUpdate) {
        g_campaignWindow->DrawWindow(false, TCampaignWindow::CHECK_FIRST_ID,
                                     TCampaignWindow::CHECK_FIRST_ID + 6);
        gpWindowManager->UpdateScreen(BinkManager::playingBINK.x, BinkManager::playingBINK.y,
            BinkManager::playingBINK.w, BinkManager::playingBINK.h);
    }
    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case TCampaignWindow::CAMPAIGN_FIRST_ID:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 1:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 2:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 3:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 4:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 5:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 6:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 7:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 8:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 9:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 10:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 11:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 12:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 13:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 14:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 15:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 16:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 17:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 18:
            case TCampaignWindow::CAMPAIGN_LAST_ID: {
                int campaign = msg.codeY - TCampaignWindow::CAMPAIGN_FIRST_ID;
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
            case TCampaignWindow::CAMPAIGN_FIRST_ID:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 1:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 2:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 3:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 4:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 5:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 6:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 7:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 8:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 9:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 10:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 11:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 12:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 13:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 14:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 15:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 16:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 17:
            case TCampaignWindow::CAMPAIGN_FIRST_ID + 18:
            case TCampaignWindow::CAMPAIGN_LAST_ID: {
                // Keep the preview row across HideText and GetWidget.
                CampaignSmackStruct* preview =
                    &CampaignSmacks[hoverID
                        - TCampaignWindow::CAMPAIGN_FIRST_ID];
                g_campaignWindow->HideText();
                g_campaignWindow->GetWidget(hoverID
                        - TCampaignWindow::CAMPAIGN_FIRST_ID
                        - g_campaignWindow->m_firstCampaign
                        + TCampaignWindow::CAPTION_FIRST_ID)->show();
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

// Retail initial data; dimensions follow the typed table consumers.
// The first seven filenames match DC campaignMapNames in campaign order.
DATA(0x0066cadc) char* campaignMapNames[20] = {
    "Good1.h3c", "Good2.h3c", "Neutral1.h3c", "Good3.h3c", "Evil1.h3c", "Evil2.h3c", "Secret1.h3c", "AB.h3c",
    "blood.h3c", "slayer.h3c", "festival.h3c", "fool.h3c", "fire.h3c", "crag.h3c", "yog.h3c", "gem.h3c",
    "gelu.h3c", "sandro.h3c", "final.h3c", "secret.h3c"
};

// E:\gamedcs\campaignwindow.cpp:258
VA_COMPGEN(0x004601f0, 0x1A4, VECTOR_COPY_ASSIGN, type_artifact)
