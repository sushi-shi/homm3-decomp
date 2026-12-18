#ifndef HOMM3_CAMPAIGNWINDOW_H
#define HOMM3_CAMPAIGNWINDOW_H

#include "binkmanager.h"
// EKeyCodes: the handler closes on KEYCODE_ESCAPE.
#include "inputmgr.h"
#include "window.h"

struct message;
class Bitmap816;

// Retail's constructor initializes heroWindow directly, installs vtable
// 0x63bca4, and accesses derived storage through +0x78. That tail differs
// substantially from Dreamcast's smaller campaign roster; the members below
// follow the retail accesses.
class TCampaignWindow : public heroWindow {
public:
    // Widget ids, byte-proven by the handler: the seven caption texts
    // (gCampaignWindowHelp's rollover line, hidden by HideText and shown on
    // hover) live at 101..107, and the campaign selector answers 108..127 -
    // twenty campaigns, exactly the twenty 0x50-byte rows of
    // CampaignSmacks (the handler's `lea edi,[edi+4*edi-0x21c]; shl
    // edi,4` is &CampaignSmacks[id - 108]).
    // The three plates and the backdrop all answer 100, and the
    // per-campaign completion check marks answer 128..134 - the
    // constructor's `i - firstCampaign + 0x80`, one per visible row.
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 100,
        CAPTION_FIRST_ID = 101,
        CAPTION_LAST_ID = 107,
        CAMPAIGN_FIRST_ID = 108,
        CAMPAIGN_LAST_ID = 127,
        CHECK_FIRST_ID = 128
    };

    // The constructor's inlined reserve allocates 0x134 bytes for the
    // widget vector, i.e. 77 pointers.
    enum { NWIDGETS = 77 };

    // Every preview still is 200x116, in OpenPreview's VideoOpen call and
    // again in the bitmapBorder16 it builds for the same row.
    enum EPreviewSize {
        PREVIEW_WIDTH = 200,
        PREVIEW_HEIGHT = 116
    };

    // The pages of campaigns the dialog selects between, and the
    // constructor's second argument. Its switch is the proof of the
    // split: page 0 seeds firstCampaign 0 and gates rows 0..6, page 1
    // seeds 7 and gates rows 7..12, page 2 seeds 13, gates rows 13..19
    // and swaps the backdrop to campbkx2.pcx. Seven, six and seven rows
    // are exactly Restoration of Erathia's, Armageddon's Blade's and
    // Shadow of Death's campaign counts, in shipping order.
    enum ECampaignSets {
        CAMPAIGN_SET_ROE = 0,
        CAMPAIGN_SET_AB = 1,
        CAMPAIGN_SET_SOD = 2
    };

    // The one campaign row that unlocks only when every other row on its
    // page is finished: the constructor seeds it available with the rest
    // of the Armageddon's Blade page and then clears it on the first
    // incomplete sibling, skipping itself in that test. Its state also
    // gates camp1fwX.pcx, the locked overlay for Foolhardy Waywardness.
    // The filename table selects fool.h3c at the same index.
    enum ECampaignRows {
        CAMPAIGN_ROW_FOOLHARDY_WAYWARDNESS = 11
    };

    // The handler dispatches on the escape key (KEYCODE_ESCAPE) with a
    // switch: retail's `mov eax,[esi+4]; dec eax` is a switch selector
    // load, not a `cmp mem,1`, and keeping it a switch is what stops VC6
    // caching the literal 1 in a callee-saved register.

    // +0x4c/+0x50: the constructor seeds 0 and -1 into them before any
    // other derived store. Dreamcast names these two retained words;
    // +0x54..+0x5f is untouched by every body carved here.
    // Dreamcast lastActive at +0x44 maps to PC +0x4c. Both constructors
    // clear it before the campaign state; no further retail use is reconstructed.
    int lastActive;
    // Dreamcast currentCampVideo at +0x48 maps to PC +0x50. Both
    // constructors initialize it to -1 in the same statement order.
    int currentCampVideo;
    // Dreamcast's three-member tail follows currentCampVideo at +0x48:
    // saveVideoFile (+0x4c, void*), CheckMark (+0x50, Bitmap816*), and
    // RolloverWidget (+0x54, const widget*). The retained PC members
    // above shift by +8, leaving exactly this tail before the new
    // campaignAvailable array at +0x60. No retail uses of this tail are
    // located; declarations follow source/layout evidence.
    void* saveVideoFile;               // +0x54
    Bitmap816* CheckMark;              // +0x58

private:
    const widget* RolloverWidget;      // +0x5c

public:
    // +0x60. One byte per campaign row, cleared as a single inlined
    // 21-byte memset (five dwords plus a byte) and then filled by the
    // constructor's three-way switch; the widget loop walks 0..19 and the
    // page switch writes as high as index 19, so the block is the same
    // 21 wide as t_campaign_state::campaignCompleted, which every gate reads.
    bool m_campaignAvailable[21];
    // The PC constructor clears 21 campaign bytes at +0x60, then stores
    // firstCampaign at +0x78.
    // +0x78. The handler subtracts it (plus 7) from a campaign id to reach
    // that campaign's caption widget, so it is the ordinal of the first
    // campaign the current page shows; the constructor seeds 0, 7 or 13.
    int m_firstCampaign;

    // DC's sole int newCampaign is the reset flag (test at dc 0x5b5c0), so
    // it keeps that name. Complete narrows that flag to a byte and adds the
    // campaign set (CAMPAIGN_SET_ROE/AB/SOD) as a second parameter, which
    // DoCampaignWindow passes as campaignSet. Native bool versus unsigned
    // char remains unresolved.
    TCampaignWindow(bool newCampaign, int campaignSet);
    virtual ~TCampaignWindow();
    void DoModal();
    void openPreview(int campaignIndex);
    // Retail emits no out-of-line body: every caller expands it under /Ob2,
    // and the expansion is register-visible - the hoisted `this` is the EBX
    // the handler's two preview sweeps share (see campaignwindow.cpp).
    void HideText();

private:
    static int CampaignWindowHandler(message& msg);

    // Dreamcast declares convertID2HelpID last in the class record and never
    // calls it; no native image has a body.
    int convertID2HelpID(int id) const;
};

// Dreamcast's ?CampaignSmacks@@3PAUCampaignSmackStruct@@A at 0x1bc104
// holds seven 0x48-byte rows. Complete retains the opening video IDs
// (7, 8, 10, 9, 11, 12, 13) and adjusts the video and text coordinates.
// Complete adds a still image and widget ID before the playback snapshot.
//
// The twenty 0x50-byte rows at 0x66c498 are indexed by
// `id - CAMPAIGN_FIRST_ID`. openPreview (0x45e7c0) hands
// +0x00/+0x04/+0x08 to VideoOpen and then builds the row's still as
// `bitmapBorder16(+0x04, +0x08, 200, 116, +0x1c, +0x18, 0x800)`, which
// fixes the image name and the widget id; the constructor reads
// +0x04/+0x08 again for the check-mark plate and +0x0c/+0x10/+0x14 for
// the caption box. The 12-dword tail is the row's private snapshot of
// BinkManager::playingBINK aggregate, written by
// openPreview and restored by the destructor and the hover handler.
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
extern CampaignSmackStruct CampaignSmacks[20];

extern THelpText gCampaignWindowHelp[24];

// The twenty campaign data-file names the handler hands to
// t_campaign_state::select_campaign. Retail addresses them as
// `[4*id + 0x66c92c]` with id in 108..127, i.e. base 0x66cadc indexed by
// id - CAMPAIGN_FIRST_ID - the constant-folded form of a twenty-entry
// table that starts immediately after the 0x66cad8 hover latch
// (campaignwindow.cpp claims it at 0x66cadc).
extern char* campaignMapNames[20];

#endif  /* HOMM3_CAMPAIGNWINDOW_H */
