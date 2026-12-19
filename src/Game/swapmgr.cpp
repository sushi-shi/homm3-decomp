#include "va.h"
#include "includes.h"

#include "swapmgr.h"

#include "advmgr.h"
#include "bitmap816.h"
#include "border.h"
#include "button.h"
#include "creaturetype.h"
#include "game.h"
#include "hero.h"
#include "herospec.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "netgame.h"
#include "netmsg.h"
#include "questlogwindow.h"
#include "remote.h"
#include "resourcemanager.h"
#include "sskilltraits.h"
#include "text.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "winmgr.h"

// Evidence: the split flag's name is inferred. It affects .bss order.
DATA(0x006a3d08) static int g_divideMode;
DATA(0x006a3d30) static swapManager* g_swapManager = NULL;

// The giver sends both heroes together after a move.
//
//   byte  0          20                 1190              2360
//         +----------+------------------+------------------+
//         | CNetMsg  | left hero        | right hero       |
//         +----------+------------------+------------------+
class CHeroUpdateMsg : public CNetMsg {
public:
    hero m_leftHero;
    hero m_rightHero;

    DC_ADDRESS(0x15efd4, 0x90)
    DC_LOC(120, 4)
    CHeroUpdateMsg(hero* left, hero* right)
        : CNetMsg(RS_HERO_UPDATE, sizeof(CHeroUpdateMsg))
    {
        m_leftHero = *left;
        m_rightHero = *right;
    }
};
SIZE(CHeroUpdateMsg, 0x938);

class CTradeRequestDoneMsg : public CNetMsg {
public:
    DC_ADDRESS(0x15f064, 0x20)
    DC_LOC(130, 2)
    CTradeRequestDoneMsg()
        : CNetMsg(RS_TRADE_REQUEST_DONE, sizeof(CTradeRequestDoneMsg))
    {
    }
};
SIZE(CTradeRequestDoneMsg, 0x14);

class CGiveMeStuffMsg : public CNetMsg {
public:
    DC_ADDRESS(0x15f084, 0x20)
    DC_LOC(151, 2)
    CGiveMeStuffMsg()
        : CNetMsg(RS_GIVE_ME_STUFF, sizeof(CGiveMeStuffMsg))
    {
    }
};
SIZE(CGiveMeStuffMsg, 0x14);

class CSwapManagerChatEdit : public CGameChatEdit {
public:
    DC_ADDRESS(0x15f0a4, 0x98)
    DC_LOC(192, 2)
    CSwapManagerChatEdit(
        int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight,
        int textStringSize, char* textString, char* textFontName,
        int colorIndex, font::EJustify justification, char* backgroundIconName,
        int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType, int textInsetX,
        int textInsetY)
        : CGameChatEdit(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                        textStringSize, textString, textFontName, colorIndex, justification,
                        backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle,
                        iReadType, textInsetX, textInsetY)
    {
    }

    VA(0x005ae370, 0x1D)
    DC_ADDRESS(0x15f13c, 0x28)
    MAC_ADDRESS(0x1aa048, 0x48)
    OD_ADDRESS(0x6b2ad0, 0x30)
    DC_LOC(196, 6)
    virtual void SendChat(const char* sChat, int toWho) OVERRIDE
    {
        ::SendChat(sChat, toWho);
        SendChatCleanup();
    }
};

MAC_COMPGEN_ADDRESS(0x1a9fc8, 0x80, IMPLICIT_DTOR, CSwapManagerChatEdit)

// Each hero has a panel. The center holds their shared primary skill
// icons, the direction of trade and the chat transcript.
//
// Evidence: Chinese SoD 0x6ab40f stores the background choice locally.
// Each Shadow of Death check adds one widget (0x6ae39f, 0x6aeded,
// 0x6af7f6, 0x6b020a). Bracing all four checks changes whether VC6
// inlines the vector insertion.
VA(0x005aaa80, 0x38E9)
DC_ADDRESS(0x159328, 0x2ff8)
MAC_ADDRESS(0x19be6c, 0x9d30)
OD_ADDRESS(0x6ab3b0, 0x5ed4)
DC_LOC(210, 245)
TSwapWindow::TSwapWindow(hero* heroes[])
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                 BACKDROP)
{
    Widgets.reserve(125);

    const char* backgroundName =
        gpGame->iGameType == GAME_TYPE_SOD ? "trade2.pcx" : "trade.pcx";
    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, backgroundName, widget::BITMAP_BORDER));

    m_chatText = new textWidget(
        325, 250, 148, 306, NULL, "smalfont.fnt",
        font::CHAT, kSwapChatText,
        font::BOTTOM_JUSTIFIED, 0, widget::TEXT_WIDGET);
    m_chatEdit = new CSwapManagerChatEdit(
        4, 578, 724, 18, 127, "", "smalfont.fnt",
        font::WHITE, font::LEFT_JUSTIFIED, "TStatBar.pcx",
        0, kSwapChatEdit, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);

    if (gbRemoteOn && g_swapManager->m_humanPlayerTrade) {
        m_leftArrow = new bitmapBorder(
            366, 250, 67, 271, 0, "trarrowl.pcx", widget::BITMAP_BORDER);
        m_rightArrow = new bitmapBorder(
            366, 250, 67, 271, 0, "trarrowr.pcx", widget::BITMAP_BORDER);
        Widgets.push_back(m_leftArrow);
        Widgets.push_back(m_rightArrow);
        m_receiveButton = new button(
            351, 189, 98, 48, kSwapReceiveFromAlly,
            "trrecb.def", 0, 1, false, 0, widget::BUTTON);
        UpdateArrows();
    } else {
        if (heroes[1]->playerOwner != gpGame->GetLocalPlayerGamePos()) {
            Widgets.push_back(new bitmapBorder(
                366, 250, 67, 271, 0,
                "trarrowr.pcx", widget::BITMAP_BORDER));
        }
        m_leftArrow = NULL;
        m_rightArrow = NULL;
        m_receiveButton = NULL;
    }

    Widgets.push_back(m_chatText);

    Widgets.push_back(new iconWidget(
        384, 17, 32, 32, kSwapRolloverPrimaryIcon0, "pskil32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        384, 53, 32, 32, kSwapRolloverPrimaryIcon1, "pskil32.def",
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        384, 89, 32, 32, kSwapRolloverPrimaryIcon2, "pskil32.def",
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        384, 125, 32, 32, kSwapRolloverPrimaryIcon3, "pskil32.def",
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(
        67, 45, 32, 32, kSwapRolloverSpecialtyLeft, "un32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        103, 45, 32, 32, kSwapRolloverExperienceLeft, "pskil32.def",
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        139, 45, 32, 32, kSwapRolloverSpellPointsLeft, "pskil32.def",
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        176, 45, 30, 20, kSwapRolloverMoraleLeft, "imrl30.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        212, 45, 30, 20, kSwapRolloverLuckLeft, "ilck30.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(
        330, 27, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverLeftPrimary0,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        330, 63, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverLeftPrimary1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        330, 99, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverLeftPrimary2,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        330, 135, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverLeftPrimary3,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        44, 17, 200, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapLeftHeroName,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        103, 63, 32, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapLeftExperience,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        139, 63, 32, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapLeftSpellPoints,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new button(
        10, 44, 52, 36, kSwapLeftQuestLog,
        "hsbtns4.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        10, 132, 48, 30, kSwapSplitLeft,
        "tsbtns.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        46, 515, 22, 46, kSwapLeftBackpackLeft,
        "hsbtns3.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        299, 515, 22, 46, kSwapLeftBackpackRight,
        "hsbtns5.def", 0, 1, false, 0, widget::BUTTON));

    Widgets.push_back(new iconWidget(
        558, 45, 32, 32, kSwapRolloverSpecialtyRight, "un32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        593, 45, 32, 32, kSwapRolloverExperienceRight, "pskil32.def",
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        629, 45, 32, 32, kSwapRolloverSpellPointsRight, "pskil32.def",
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        666, 45, 30, 20, kSwapRolloverMoraleRight, "imrl30.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        702, 45, 30, 20, kSwapRolloverLuckRight, "ilck30.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(
        424, 26, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverRightPrimary0,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        424, 62, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverRightPrimary1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        424, 98, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverRightPrimary2,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        424, 134, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverRightPrimary3,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        555, 17, 200, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRightHeroName,
        font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        593, 63, 32, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRightExperience,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        629, 63, 32, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRightSpellPoints,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new button(
        740, 44, 52, 36, kSwapRightQuestLog,
        "hsbtns4.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        740, 132, 48, 30, kSwapSplitRight,
        "tsbtns.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        477, 515, 22, 46, kSwapRightBackpackLeft,
        "hsbtns3.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        730, 515, 22, 46, kSwapRightBackpackRight,
        "hsbtns5.def", 0, 1, false, 0, widget::BUTTON));

    Widgets.push_back(new bitmapBorder(
        257, 13, 58, 64, kSwapRolloverHeroLeft, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        485, 13, 58, 64, kSwapRolloverHeroRight, NULL, widget::BITMAP_BORDER));

    // Each row has seven 32-pixel icons at a 36-pixel pitch. The count
    // starts one pixel to the right and 22 pixels below its icon.
    Widgets.push_back(new iconWidget(
        69, 131, 32, 32, kSwapRolloverLeftArmy0, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        105, 131, 32, 32, kSwapRolloverLeftArmy1, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        141, 131, 32, 32, kSwapRolloverLeftArmy2, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        177, 131, 32, 32, kSwapRolloverLeftArmy3, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        213, 131, 32, 32, kSwapRolloverLeftArmy4, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        249, 131, 32, 32, kSwapRolloverLeftArmy5, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        285, 131, 32, 32, kSwapRolloverLeftArmy6, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(
        70, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount0,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        106, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount1,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        142, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount2,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        178, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount3,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        214, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount4,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        250, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount5,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        286, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount6,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new iconWidget(
        487, 131, 32, 32, kSwapRolloverRightArmy0, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        523, 131, 32, 32, kSwapRolloverRightArmy1, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        559, 131, 32, 32, kSwapRolloverRightArmy2, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        595, 131, 32, 32, kSwapRolloverRightArmy3, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        631, 131, 32, 32, kSwapRolloverRightArmy4, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        667, 131, 32, 32, kSwapRolloverRightArmy5, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        703, 131, 32, 32, kSwapRolloverRightArmy6, "cprsmall.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(
        488, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount0,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        524, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount1,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        560, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount2,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        596, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount3,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        632, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount4,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        668, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount5,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        704, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount6,
        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));

    // Equipment slot numbers on the left hero. The right hero uses
    // the same layout 432 pixels farther right. Each icon is 44 x 44.
    //
    //                 0     13   14
    //    3    6       2          15
    //                 5          16
    //    9
    //      10                4    7
    //        11              1
    //   18    12       8         17
    //
    // Slot 18 is the extra miscellaneous slot in Shadow of Death.
    Widgets.push_back(new iconWidget(
        174, 180, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotHead, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        233, 392, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotShoulders, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        174, 230, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotNeck, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        48, 219, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotRightHand, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        227, 334, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotLeftHand, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        174, 281, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotTorso, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        96, 219, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotRightRing, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        275, 334, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotLeftRing, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        180, 445, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotFeet, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        48, 293, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotMisc1, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        64, 343, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotMisc2, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        80, 394, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotMisc3, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        96, 445, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotMisc4, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        229, 180, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotWarMachine1, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        275, 180, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotWarMachine2, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        275, 226, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotWarMachine3, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        275, 272, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotWarMachine4, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        275, 461, 44, 44,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotSpellbook, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    if (gpGame->iGameType == GAME_TYPE_SOD)
        Widgets.push_back(new iconWidget(
            46, 445, 44, 44,
            kSwapLeftArtifactUnderlay0 + eArtifactSlotMisc5, "artifact.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(
        606, 180, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotHead, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        665, 392, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotShoulders, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        606, 230, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotNeck, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        480, 219, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotRightHand, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        659, 334, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotLeftHand, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        606, 281, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotTorso, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        528, 219, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotRightRing, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        707, 334, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotLeftRing, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 445, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotFeet, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        480, 293, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotMisc1, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        496, 343, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotMisc2, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        512, 394, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotMisc3, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        528, 445, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotMisc4, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        661, 180, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotWarMachine1, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        707, 180, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotWarMachine2, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        707, 226, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotWarMachine3, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        707, 272, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotWarMachine4, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        707, 461, 44, 44,
        kSwapRightArtifactUnderlay0 + eArtifactSlotSpellbook, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    if (gpGame->iGameType == GAME_TYPE_SOD)
        Widgets.push_back(new iconWidget(
            478, 445, 44, 44,
            kSwapRightArtifactUnderlay0 + eArtifactSlotMisc5, "artifact.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    // Repeat the positions for the clickable layer above the underlays.
    Widgets.push_back(new iconWidget(
        174, 180, 44, 44, kSwapRolloverLeftArtifact0, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        233, 392, 44, 44, kSwapRolloverLeftArtifact1, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        174, 230, 44, 44, kSwapRolloverLeftArtifact2, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        48, 219, 44, 44, kSwapRolloverLeftArtifact3, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        227, 334, 44, 44, kSwapRolloverLeftArtifact4, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        174, 281, 44, 44, kSwapRolloverLeftArtifact5, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        96, 219, 44, 44, kSwapRolloverLeftArtifact6, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        275, 334, 44, 44, kSwapRolloverLeftArtifact7, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        180, 445, 44, 44, kSwapRolloverLeftArtifact8, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        48, 293, 44, 44, kSwapRolloverLeftArtifact9, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        64, 343, 44, 44, kSwapRolloverLeftArtifact10, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        80, 394, 44, 44, kSwapRolloverLeftArtifact11, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        96, 445, 44, 44, kSwapRolloverLeftArtifact12, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        229, 180, 44, 44, kSwapRolloverLeftArtifact13, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        275, 180, 44, 44, kSwapRolloverLeftArtifact14, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        275, 226, 44, 44, kSwapRolloverLeftArtifact15, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        275, 272, 44, 44, kSwapRolloverLeftArtifact16, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        275, 461, 44, 44, kSwapRolloverLeftArtifact17, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    if (gpGame->iGameType == GAME_TYPE_SOD)
        Widgets.push_back(new iconWidget(
            46, 445, 44, 44, kSwapRolloverLeftArtifact18, "artifact.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(
        606, 180, 44, 44, kSwapRolloverRightArtifact0, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        665, 392, 44, 44, kSwapRolloverRightArtifact1, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        606, 230, 44, 44, kSwapRolloverRightArtifact2, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        480, 219, 44, 44, kSwapRolloverRightArtifact3, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        659, 334, 44, 44, kSwapRolloverRightArtifact4, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        606, 281, 44, 44, kSwapRolloverRightArtifact5, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        528, 219, 44, 44, kSwapRolloverRightArtifact6, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        707, 334, 44, 44, kSwapRolloverRightArtifact7, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 445, 44, 44, kSwapRolloverRightArtifact8, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        480, 293, 44, 44, kSwapRolloverRightArtifact9, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        496, 343, 44, 44, kSwapRolloverRightArtifact10, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        512, 394, 44, 44, kSwapRolloverRightArtifact11, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        528, 445, 44, 44, kSwapRolloverRightArtifact12, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        661, 180, 44, 44, kSwapRolloverRightArtifact13, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        707, 180, 44, 44, kSwapRolloverRightArtifact14, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        707, 226, 44, 44, kSwapRolloverRightArtifact15, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        707, 272, 44, 44, kSwapRolloverRightArtifact16, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        707, 461, 44, 44, kSwapRolloverRightArtifact17, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    if (gpGame->iGameType == GAME_TYPE_SOD)
        Widgets.push_back(new iconWidget(
            478, 445, 44, 44, kSwapRolloverRightArtifact18, "artifact.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(
        68, 515, 44, 44, kSwapRolloverLeftBackpack0, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        114, 515, 44, 44, kSwapRolloverLeftBackpack1, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        160, 515, 44, 44, kSwapRolloverLeftBackpack2, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        206, 515, 44, 44, kSwapRolloverLeftBackpack3, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        252, 515, 44, 44, kSwapRolloverLeftBackpack4, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        500, 515, 44, 44, kSwapRolloverRightBackpack0, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        546, 515, 44, 44, kSwapRolloverRightBackpack1, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        592, 515, 44, 44, kSwapRolloverRightBackpack2, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        638, 515, 44, 44, kSwapRolloverRightBackpack3, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        684, 515, 44, 44, kSwapRolloverRightBackpack4, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(
        30, 87, 32, 32, kSwapRolloverLeftSkill0, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        66, 87, 32, 32, kSwapRolloverLeftSkill1, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        102, 87, 32, 32, kSwapRolloverLeftSkill2, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        138, 87, 32, 32, kSwapRolloverLeftSkill3, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        174, 87, 32, 32, kSwapRolloverLeftSkill4, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        210, 87, 32, 32, kSwapRolloverLeftSkill5, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        246, 87, 32, 32, kSwapRolloverLeftSkill6, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        282, 87, 32, 32, kSwapRolloverLeftSkill7, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        484, 87, 32, 32, kSwapRolloverRightSkill0, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        520, 87, 32, 32, kSwapRolloverRightSkill1, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        556, 87, 32, 32, kSwapRolloverRightSkill2, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        592, 87, 32, 32, kSwapRolloverRightSkill3, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        628, 87, 32, 32, kSwapRolloverRightSkill4, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        664, 87, 32, 32, kSwapRolloverRightSkill5, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        700, 87, 32, 32, kSwapRolloverRightSkill6, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        736, 87, 32, 32, kSwapRolloverRightSkill7, "secsk32.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new bitmapBorder(
        4, 578, 724, 18, kSwapStatusBar, "TStatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        4, 578, 724, 18, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapStatusText,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new button(
        732, 567, 64, 30, kSwapTradeRequestDone,
        "iOkay.def", 0, 1, true, KEYCODE_ENTER, widget::BUTTON));

    Widgets.push_back(m_chatEdit);
    if (m_receiveButton)
        Widgets.push_back(m_receiveButton);

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x005ae390, 0x21, SCALAR_DELETING_DTOR, TSwapWindow)

VA(0x005ae3c0, 0x6B)
DC_ADDRESS(0x15c320, 0x62)
MAC_ADDRESS(0x1a5b9c, 0xb0)
DC_LOC(457, 5)
TSwapWindow::~TSwapWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it)
        delete *it;
}

VA(0x005ae430, 0xCB)
DC_ADDRESS(0x15c384, 0xec)
MAC_ADDRESS(0x1a5c4c, 0x12c)
OD_ADDRESS(0x6b2cc0, 0xe8)
DC_LOC(465, 40)
void TSwapWindow::UpdateArrows()
{
    if (m_leftArrow && m_rightArrow)
    {
        if (g_swapManager->m_givingToAlly)
        {
            if (g_swapManager->IsLeftHero())
            {
                m_leftArrow->hide();
                m_rightArrow->show();
            }
            else
            {
                m_leftArrow->show();
                m_rightArrow->hide();
            }
            m_receiveButton->enable(true);
        }
        else
        {
            if (g_swapManager->IsLeftHero())
            {
                m_leftArrow->show();
                m_rightArrow->hide();
            }
            else
            {
                m_leftArrow->hide();
                m_rightArrow->show();
            }
            m_receiveButton->enable(false);
        }
    }
}

class CSwapMgrNetMsgHandler : public CNetMsgHandler {
public:

    DC_ADDRESS(0x15f1e4, 0x44)
    DC_LOC(512, 4)
    CSwapMgrNetMsgHandler() { m_exitRequested = false; }

    VA(0x005aeb00, 0x213)
    DC_ADDRESS(0x15f228, 0x100)
    MAC_ADDRESS(0x1a9e84, 0x144)
    DC_LOC(518, 55)
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg) OVERRIDE
    {
        switch (pNetMsg->m_subType)
        {
        case RS_PLAYER_DROPPED: {
            if (m_inPopup)
            {
                m_pAbortPopupMsg = pNetMsg;
                return NULL;
            }
            int otherPlayer = g_swapManager->GetOtherHero()->playerOwner;
            if (gpGame->GetGamePosFromDPID(pNetMsg->m_dpidFrom)
                == otherPlayer)
                m_exitRequested = true;
            HandlePlayerDrop(pNetMsg->m_dpidFrom);
            break;
        }

        case RS_HERO_UPDATE:
            g_swapManager->HandleHeroUpdateMsg(pNetMsg);
            break;

        case RS_TRADE_REQUEST_DONE:
            if (m_inPopup)
            {
                m_pAbortPopupMsg = pNetMsg;
                return NULL;
            }
            m_exitRequested = true;
            break;

        case RS_CHAT_MSG: {
            CChatMsg* chatMsg = static_cast<CChatMsg*>(pNetMsg);
            ReceiveChat(chatMsg->m_sMsg, chatMsg->m_from);
            break;
        }

        case RS_GIVE_ME_STUFF:
            g_swapManager->OnGiveMeStuffMsg();
            break;

        default:
            // Retail bug: the base handler normally deletes this message.
            // The common cleanup below then deletes it again. If a popup
            // defers a host change, cleanup frees the pending message.
            //
            // Evidence: 0x5aec9d calls the base handler, whose normal exit
            // deletes at 0x557a66. DestroyMsg at 0x5aeca8 uses the same pointer.
            CNetMsgHandler::HandleNetMsg(pNetMsg);
            break;
        }

        if (pNetMsg)
            DestroyMsg(pNetMsg);
        return NULL;
    }

    bool m_exitRequested;  // The trade ended or the other player disconnected.
};
SIZE(CSwapMgrNetMsgHandler, 0x10);

MAC_COMPGEN_ADDRESS(0x1a6778, 0x60, IMPLICIT_DTOR, CSwapMgrNetMsgHandler)

VA(0x005ae500, 0xA9)
DC_ADDRESS(0x15c470, 0xc4)
MAC_ADDRESS(0x1a5d78, 0x13c)
OD_ADDRESS(0x6b2df0, 0x11d)
DC_LOC(583, 32)
swapManager::swapManager(hero* leftHero, hero* rightHero)
{
    m_heroes[0] = leftHero;
    m_heroes[1] = rightHero;
    m_parent = NULL;
    m_border = NULL;
    m_sourceHeroIndex = -1;
    m_destinationHeroIndex = -1;
    m_armySelectionPending = kSwapArmyAwaitingSource;
    m_sourceArmySlot = -1;
    m_destinationArmySlot = -1;
    m_givingToAlly = true;
    m_humanPlayerTrade = false;
    if (gbRemoteOn
        && leftHero->playerOwner != rightHero->playerOwner
        && gpGame->IsHuman(leftHero->playerOwner)
        && gpGame->IsHuman(rightHero->playerOwner))
    {
        m_humanPlayerTrade = true;
        if (IsLeftHero())
            m_givingToAlly = true;
        else
            m_givingToAlly = false;
    }
    g_swapManager = this;
    m_netMsgHandler = NULL;
}

// Cancel any pending split and recalculate morale and luck after the swap.
//
// Evidence: Dreamcast calls limit at 0x1ef5c for all four indicators.
VA(0x005ae5b0, 0x19B)
DC_ADDRESS(0x15c534, 0x114)
MAC_ADDRESS(0x1a5eb4, 0x2c0)
OD_ADDRESS(0x6b2f60, 0x187)
DC_LOC(617, 36)
void swapManager::Reset()
{
    message msg;

    m_sourceHeroIndex = m_destinationHeroIndex = m_armySelectionPending = m_sourceArmySlot = m_destinationArmySlot = -1;
    g_divideMode = 0;

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_DIMMED_NODRAW;
    msg.codeY = kSwapSplitLeft;
    m_parent->BroadcastMessage(msg);

    msg.codeY = kSwapSplitRight;
    m_parent->BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = kSwapRolloverMoraleLeft;
    msg.extra = limit(-3, m_heroes[0]->GetMorale(NULL, false, true), 3) + 3;
    m_parent->BroadcastMessage(msg);

    msg.codeY = kSwapRolloverMoraleRight;
    msg.extra = limit(-3, m_heroes[1]->GetMorale(NULL, false, true), 3) + 3;
    m_parent->BroadcastMessage(msg);

    msg.codeY = kSwapRolloverLuckLeft;
    msg.extra = limit(-3, m_heroes[0]->GetLuck(NULL, false, true), 3) + 3;
    m_parent->BroadcastMessage(msg);

    msg.codeY = kSwapRolloverLuckRight;
    msg.extra = limit(-3, m_heroes[1]->GetLuck(NULL, false, true), 3) + 3;
    m_parent->BroadcastMessage(msg);
}

DC_ADDRESS(0x15c648, 0x24)
MAC_ADDRESS(0x1a6174, 0x64)
DC_LOC(655, 7)
int swapManager::DrawSwapWin()
{
    m_parent->DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                         heroWindow::MAX_WIDGET_ID);
    gpWindowManager->UpdateScreen();
    return 0;
}

VA(0x005ae750, 0x3A2)
DC_ADDRESS(0x15c66c, 0x3d8)
MAC_ADDRESS(0x1a61d8, 0x478)
DC_LOC(665, 120)
int swapManager::Open(int newPriority)
{
    int skillIndex;
    int hero;
    holding_artifact.type = eArtifactNone;
    m_parent = new TSwapWindow(m_heroes);
    if (!m_parent)
        MemError();

    Reset();

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    m_parent->BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_DIMMED_NODRAW;
    msg.codeY = kSwapSplitLeft;
    m_parent->BroadcastMessage(msg);
    msg.codeY = kSwapSplitRight;
    m_parent->BroadcastMessage(msg);

    for (hero = 0; hero < 2; hero++) {
        m_parent->BroadcastMessage(
            MESSAGE_WIDGET, widget::WIDGET_SET_IMAGE, kSwapRolloverHeroLeft + hero,
            reinterpret_cast<int>(
                akHeroTraits[m_heroes[hero]->portrait].m_large_portrait_name));

        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_NAME_LEVEL_CLASS_FORMAT],
                m_heroes[hero]->name, m_heroes[hero]->Level,
                m_heroes[hero]->get_class_name());
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = kSwapLeftHeroName + hero;
        msg.extra = reinterpret_cast<int>(gText);
        m_parent->BroadcastMessage(msg);

        if (m_heroes[hero]->experience < 10000)
            sprintf(gText, "%d", m_heroes[hero]->experience);
        else
            sprintf(gText, "%dk", m_heroes[hero]->experience / 1000);
        msg.codeY = kSwapLeftExperience + hero;
        m_parent->BroadcastMessage(msg);

        sprintf(gText, "%d", m_heroes[hero]->mana);
        msg.codeY = kSwapLeftSpellPoints + hero;
        m_parent->BroadcastMessage(msg);

        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = kSwapRolloverSpecialtyLeft + hero;
        msg.extra = m_heroes[hero]->id;
        m_parent->BroadcastMessage(msg);

        for (skillIndex = 0; skillIndex < kNumSecSkillsPerHero; ++skillIndex) {
            if (skillIndex < m_heroes[hero]->numSSs) {
                int skill = m_heroes[hero]->GetNthSS(skillIndex);
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = kSwapRolloverLeftSkill0
                          + hero * kNumSecSkillsPerHero + skillIndex;
                msg.extra = 3 * skill + m_heroes[hero]->SSLevel[skill] + 2;
                m_parent->BroadcastMessage(msg);
            } else {
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = kSwapRolloverLeftSkill0
                          + hero * kNumSecSkillsPerHero + skillIndex;
                msg.extra = widget::WIDGET_DRAWN;
                m_parent->BroadcastMessage(msg);
            }
        }
    }

    UpdateBackpack(0);
    UpdateBackpack(1);
    gpAdvManager->DisableButtons();
    Update();

    gpWindowManager->AddWindow(m_parent, -1, true);
    KBChangeMenu(gDefaultMenu);
    m_border = ResourceManager::GetBitmap816(
        DATA_COMPGEN(0x00688524, swapTradeSelectorBitmapName,
                     "TradeSel.pcx"));
    gpWindowManager->UpdateScreen();
    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);

    id = 0x100;
    priority = newPriority;
    status = STATUS_ACTIVE;
    strcpy(cMgrName,
           DATA_COMPGEN(0x00688518, swapManagerName, "swapManager"));

    if (pDPlay) {
        m_previousNetMsgHandler = pDPlay->GetNetMsgHandler();
        m_netMsgHandler = new CSwapMgrNetMsgHandler;
        pDPlay->SetNetMsgHandler(m_netMsgHandler);
    }
    return 0;
}

// Always give a dragged item to the left hero when closing, even when
// the right hero supplied it. The game ignores a failed transfer.
VA(0x005aed20, 0x9B)
DC_ADDRESS(0x15ca44, 0x98)
MAC_ADDRESS(0x1a6650, 0x128)
DC_LOC(789, 24)
void swapManager::Close()
{
    if (holding_artifact.type != eArtifactNone)
    {
        m_heroes[0]->GiveArtifact(holding_artifact, false, false);
        holding_artifact.type = eArtifactNone;
    }
    ResourceManager::Dispose(m_border);
    gpWindowManager->RemoveWindow(m_parent);
    delete m_parent;
    status = 0;
    if (pDPlay)
        pDPlay->SetNetMsgHandler(m_previousNetMsgHandler);
    if (m_netMsgHandler)
        delete m_netMsgHandler;
    gpAdvManager->SetStatus(STATUS_ACTIVE);
    gpAdvManager->EnableButtons();
    gpAdvManager->Reseed(0, 0);
}

// In split mode, highlight every other slot that can take this type
// of creature. An ordinary move highlights just the selected stack.
VA(0x005aedc0, 0x140)
DC_ADDRESS(0x15cadc, 0x1ee)
MAC_ADDRESS(0x1a67d8, 0x204)
OD_ADDRESS(0x6b3ba0, 0x219)
DC_LOC(816, 94)
void swapManager::DrawSelector()
{
    // Dead in retail (never read; SoD 3.1 /Od 0x6b3ba0, unconfirmed in Complete):
    // Only the stored copies go unused. The drawing code uses each
    // coordinate and the slot width as immediate constants.
    const short kLeftArmyX = 0x43;
    const short kRightArmyX = 0x1e5;
    const short kArmyY = 0x83;
    const short kSlotSize = 0x24;
    int x = 0;
    int y = 0;

    if (m_sourceHeroIndex != -1 && m_sourceArmySlot != -1) {
        if (g_divideMode)
        {
            int hero;
            int armyX;
            int slot;
            TCreatureType selected_creature = m_heroes[m_sourceHeroIndex]->heroArmy.armies[m_sourceArmySlot];
            armyX = kLeftArmyX;
            for (hero = 0; hero < 2; hero++)
            {
                for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++)
                {
                    if (hero == m_sourceHeroIndex && slot == m_sourceArmySlot)
                        continue;
                    if (m_heroes[hero]->heroArmy.armies[slot] != eCreatureNone
                        && m_heroes[hero]->heroArmy.armies[slot] != selected_creature)
                        continue;
                    x = armyX + slot * kSlotSize - 2;
                    y = kArmyY - 2;
                    m_border->Draw(0, 0, kSlotSize, kSlotSize,
                                 gpWindowManager->screenBitmap,
                                 x, y, true);
                    gpWindowManager->UpdateScreen(x, y, kSlotSize, kSlotSize);
                }
                armyX = kRightArmyX;
            }
        }
        else
        {
            switch (m_sourceHeroIndex)
            {
            case kSwapSelectLeft:
                switch (m_armySelectionPending)
                {
                case kSwapArmySourceSelected:
                    x = m_sourceArmySlot * kSlotSize + kLeftArmyX - 2;
                    y = kArmyY - 2;
                    break;
                }
                break;
            case kSwapSelectRight:
                switch (m_armySelectionPending)
                {
                case kSwapArmySourceSelected:
                    x = m_sourceArmySlot * kSlotSize + kRightArmyX - 2;
                    y = kArmyY - 2;
                    break;
                }
                break;
            }
            m_border->Draw(0, 0, kSlotSize, kSlotSize, gpWindowManager->screenBitmap,
                         x, y, true);
            gpWindowManager->UpdateScreen(x, y, kSlotSize, kSlotSize);
        }
    }
}

DC_ADDRESS(0x15cccc, 0x5e)
MAC_ADDRESS(0x1a69dc, 0xc4)
DC_LOC(914, 24)
void swapManager::update_artifact_widget(long id, TArtifact artifact)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = id;
    if (artifact == eArtifactNone)
    {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    }
    else
    {
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = artifact;
        m_parent->BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    }
    m_parent->BroadcastMessage(msg);
}

// Locks are counted by slot type. Display them on the highest-numbered
// empty slots first, using frame 145. When an item fits, draw the old
// contents underneath the highlight in frame 144.
//
// Evidence: Chinese SoD 0x6b3eff loads the ID. Dreamcast keeps a
// complete type_artifact in this local.
VA(0x005aef00, 0x24C)
DC_ADDRESS(0x15cd2c, 0x8e)
MAC_ADDRESS(0x1a6aa0, 0x17c)
DC_LOC(940, 20)
void swapManager::UpdateSlot(int iHero, TArtifactSlot slot)
{
    TArtifact artifact = m_heroes[iHero]->get_artifact(slot).type;
    if (artifact == eArtifactNone)
    {
        int type = akArtifactSlotTraits[slot].m_type;
        unsigned int remaining = m_heroes[iHero]->getLockedSlotCount(type);
        if (remaining > 0)
        {
            const std::bitset<kNumArtifactSlots>& slots = aArtifactSlotMasks[type];
            for (int i = kNumArtifactSlots; ; )
            {
                --i;
                if (!slots[i])
                    continue;
                if (i == slot)
                {
                    artifact = TArtifact(0x91);
                    break;
                }
                if (m_heroes[iHero]->get_artifact(TArtifactSlot(i)).type == eArtifactNone
                    && --remaining == 0)
                    break;
            }
        }
    }

    if (holding_artifact.type != eArtifactNone
        && m_heroes[iHero]->canReplaceArtifactInSlot(
               holding_artifact.type, slot))
    {
        update_artifact_widget(
            kSwapLeftArtifactUnderlay0 + iHero * kNumArtifactSlots + slot,
            artifact);
        update_artifact_widget(
            kSwapRolloverLeftArtifact0 + iHero * kNumArtifactSlots + slot,
            TArtifact(0x90));
    }
    else
    {
        update_artifact_widget(
            kSwapLeftArtifactUnderlay0 + iHero * kNumArtifactSlots + slot,
            eArtifactNone);
        update_artifact_widget(
            kSwapRolloverLeftArtifact0 + iHero * kNumArtifactSlots + slot,
            artifact);
    }
}

// Evidence: Dreamcast gives update_all_slots private access. The same
// signature fits the Chinese SoD jump table at 0x6b40b0.
DC_ADDRESS(0x15cdbc, 0x64)
MAC_ADDRESS(0x1a6c1c, 0x70)
DC_LOC(962, 10)
void swapManager::update_all_slots()
{
    int slot;
    int hero;
    for (hero = 0; hero < 2; ++hero)
        for (slot = const_first_artifact_slot;
             slot < kNumArtifactSlots;
             slot++)
            UpdateSlot(hero, static_cast<TArtifactSlot>(slot));
}

DC_ADDRESS(0x15ce20, 0x84)
MAC_ADDRESS(0x1a6c8c, 0x108)
DC_LOC(977, 25)
void swapManager::UpdateBackpackItem(int iHero, int i)
{
    message msg;
    type_artifact artifact = m_heroes[iHero]->get_backpack(i);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = kSwapRolloverLeftBackpack0 + 5 * iHero + i;
    if (artifact.type == eArtifactNone)
    {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    }
    else
    {
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = artifact.type;
        m_parent->BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    }
    m_parent->BroadcastMessage(msg);
}

VA(0x005af150, 0x157)
DC_ADDRESS(0x15cea4, 0xb0)
MAC_ADDRESS(0x1a6d94, 0x160)
OD_ADDRESS(0x6b4200, 0xfc)
DC_LOC(1004, 25)
void swapManager::UpdateBackpack(int iHero)
{
    int i;
    message msg;
    msg.id = MESSAGE_WIDGET;

    for (i = 0; i < 5; ++i)
        UpdateBackpackItem(iHero, i);

    msg.codeX = (m_heroes[iHero]->get_last_backpack_index() + 1 > 5)
        ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_DIMMED_NODRAW;
    msg.codeY = kSwapLeftBackpackLeft + iHero;
    m_parent->BroadcastMessage(msg);

    msg.codeY = kSwapLeftBackpackRight + iHero;
    m_parent->BroadcastMessage(msg);

    msg.codeX = (m_heroes[iHero]->get_last_backpack_index() + 1 <= 5)
        ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_ACTIVE;
    msg.codeY = kSwapLeftBackpackLeft + iHero;
    m_parent->BroadcastMessage(msg);

    msg.codeY = kSwapLeftBackpackRight + iHero;
    m_parent->BroadcastMessage(msg);
}

VA(0x005af2b0, 0x2DD)
DC_ADDRESS(0x15cf54, 0x1fc)
MAC_ADDRESS(0x1a6ef4, 0x2b0)
DC_LOC(1031, 70)
void swapManager::HandleMonster(int iHero, int iMonster, int bRightMouse, bool bShift)
{
    if (bRightMouse)
    {
        if (m_heroes[iHero]->heroArmy.armies[iMonster] != eCreatureNone)
            gpGame->ViewArmy(m_heroes[iHero]->heroArmy, iMonster, m_heroes[iHero],
                             NULL, 0x77, 0x14, false, true);
        return;
    }

    if (m_armySelectionPending)
    {
        if (m_heroes[iHero]->heroArmy.armies[iMonster] != eCreatureNone
            && CanModHero(iHero))
        {
            m_sourceHeroIndex = iHero;
            m_destinationHeroIndex = -1;
            m_armySelectionPending = kSwapArmySourceSelected;
            m_sourceArmySlot = iMonster;
            m_destinationArmySlot = -1;

            if (m_heroes[m_sourceHeroIndex]->playerOwner == giCurPlayer)
            {
                gpWindowManager->BroadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                    kSwapSplitLeft,
                    widget::WIDGET_DIMMED | widget::WIDGET_UPDATE);
                gpWindowManager->BroadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                    kSwapSplitRight,
                    widget::WIDGET_DIMMED | widget::WIDGET_UPDATE);
            }
        }
        else
            Reset();
        return;
    }

    m_destinationHeroIndex = iHero;
    m_destinationArmySlot = iMonster;
    if (m_sourceHeroIndex == iHero && m_sourceArmySlot == m_destinationArmySlot)
        ViewMon();
    else if (m_heroes[m_sourceHeroIndex]->playerOwner == giCurPlayer)
    {
        if ((g_divideMode || bShift)
            && (m_heroes[m_destinationHeroIndex]->heroArmy.armies[m_destinationArmySlot] == eCreatureNone
                || m_heroes[m_destinationHeroIndex]->heroArmy.armies[m_destinationArmySlot]
                       == m_heroes[m_sourceHeroIndex]->heroArmy.armies[m_sourceArmySlot]))
        {
            g_divideMode = 0;
            if (CanModHero(m_destinationHeroIndex))
                m_heroes[m_sourceHeroIndex]->heroArmy.SplitArmy(
                    m_sourceArmySlot, &m_heroes[m_destinationHeroIndex]->heroArmy, m_destinationArmySlot, true, true);
        }
        else
            SwapMons();
    }

    Reset();
}

// Evidence: Chinese SoD 0x6b4640 adds combination artifacts and the
// campaign check to the older Dreamcast click handler.
VA(0x005af590, 0x3F7)
DC_ADDRESS(0x15d150, 0x190)
MAC_ADDRESS(0x1a71a4, 0x450)
DC_LOC(1106, 57)
void swapManager::handle_artifact_click(long side, long id, bool right_click)
{
    TArtifactSlot slot = static_cast<TArtifactSlot>(id);
    hero* ourHero = m_heroes[side];
    type_artifact old_artifact = ourHero->get_artifact(slot);

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type != eArtifactNone) {
            if (right_click) {
                if (old_artifact.type == eArtifactSpellbook) {
                    NormalDialog(
                        (*GameText)[GENERAL_TEXT_ITEM_CANNOT_BE_TRADED],
                        NORMAL_DIALOG_POPUP, -1, 28, -1, 0, -1, 0, -1, 0, -1, 0);
                } else if (gpGame->iGameType >= GAME_TYPE_SOD) {
                    int comboType =
                        akArtifactTraits[old_artifact.type].m_comboType;
                    int targetCombo =
                        akArtifactTraits[old_artifact.type].m_targetCombo;
                    if (comboType != -1) {
                        if (ourHero->showDisassembleArtifactDialog(
                                old_artifact.type)
                            == DIALOG_RETURN_ACCEPT) {
                            ourHero->disassembleCombinationArtifact(slot);
                            this->Update();
                            DrawSwapWin();
                        }
                    } else if (targetCombo != -1
                               && ourHero->hasCombinationArtifactComponents(targetCombo)) {
                        if (ourHero->showAssembleArtifactDialog(
                                old_artifact.type)
                            == DIALOG_RETURN_ACCEPT) {
                            ourHero->assembleCombinationArtifact(targetCombo, slot);
                            this->Update();
                            DrawSwapWin();
                        }
                    } else {
                        ourHero->ViewArtifact(old_artifact, right_click);
                    }
                } else {
                    ourHero->ViewArtifact(old_artifact, right_click);
                }
            } else if (slot == eArtifactSlotSpellbook
                       || slot == eArtifactSlotWarMachine4) {
                NormalDialog((*GameText)[GENERAL_TEXT_ITEM_CANNOT_BE_TRADED],
                             NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                             -1, 0);
            } else if (CanModHero(side)) {
                holding_artifact = old_artifact;
                ourHero->remove_artifact(slot);
                this->Update();
                gpMouseManager->SetPointer(
                    holding_artifact.type,
                    mouseManager::ARTIFACT_SET);
                Reset();
            }
        }
    } else if (!right_click
               && ourHero->canReplaceArtifactInSlot(holding_artifact.type, slot)) {
        // Retail bug: the warning says only Gelu can carry the blade.
        // This checks the item already equipped, so it blocks replacing
        // the blade on another hero and allows giving it to that hero.
        if (gbInCampaign
            && old_artifact.type == eArtifactArmageddonsBlade
            && gpGame->sCampaign.getCurrentCampaign() == CAMPAIGN_AB
            && gpGame->sCampaign.get_scenario_id() == ARMAGEDDONS_BLADE_MAP
            && ourHero->id != eHeroGelu) {
            NormalDialog(
                (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE_GELU_ONLY],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else if (old_artifact.type == eArtifactNone) {
            ourHero->equip_artifact(holding_artifact, slot);
            if (gpGame->iGameType >= GAME_TYPE_SOD)
                ourHero->offerCombinationArtifactAssembly(slot);
            holding_artifact.type = eArtifactNone;
            this->Update();
            gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
            Reset();
        } else if (CanModHero(side)) {
            ourHero->remove_artifact(slot);
            ourHero->equip_artifact(holding_artifact, slot);
            if (gpGame->iGameType >= GAME_TYPE_SOD)
                ourHero->offerCombinationArtifactAssembly(slot);
            holding_artifact = old_artifact;
            this->Update();
            gpMouseManager->SetPointer(
                holding_artifact.type,
                mouseManager::ARTIFACT_SET);
            Reset();
        }
    }
}

VA(0x005af990, 0x251)
DC_ADDRESS(0x15d2e0, 0x160)
MAC_ADDRESS(0x1a75f4, 0x1a8)
DC_LOC(1168, 38)
void swapManager::handle_backpack_click(long side, long id, bool right_click)
{
    hero* our_hero = m_heroes[side];
    type_artifact old_artifact = our_hero->get_backpack(id);

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type == eArtifactNone || !CanModHero(side))
            return;
        if (right_click) {
            our_hero->ViewArtifact(old_artifact, right_click);
            return;
        }
        holding_artifact = old_artifact;
        our_hero->remove_backpack_artifact(id);
        UpdateBackpack(side);
        update_all_slots();
        gpMouseManager->SetPointer(
            holding_artifact.type,
            mouseManager::ARTIFACT_SET);
    } else if (!right_click) {
        if (!our_hero->add_to_backpack(holding_artifact, id)) {
            NormalDialog(
                our_hero
                    ->get_backpack_error(
                        holding_artifact.type)
                    .c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
        holding_artifact.type = eArtifactNone;
        UpdateBackpack(side);
        update_all_slots();
        gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
    }
}

VA(0x005afbf0, 0x17A)
DC_ADDRESS(0x15d440, 0x6a)
MAC_ADDRESS(0x1a779c, 0x144)
DC_LOC(1208, 12)
void swapManager::SendHeroUpdate()
{
    if (!gbRemoteOn || !m_humanPlayerTrade)
        return;
    if (!m_givingToAlly)
        return;

    int otherPlayer = GetOtherHero()->playerOwner;
    if (!m_netMsgHandler->GetAbortPopupMsg())
        TransmitRemoteData(&CHeroUpdateMsg(m_heroes[0], m_heroes[1]), otherPlayer, true, true);
}

VA_COMPGEN(0x005afd70, 0x7B, IMPLICIT_DTOR, CHeroUpdateMsg)

VA(0x005afdf0, 0xABB)
DC_ADDRESS(0x15d4ac, 0x986)
MAC_ADDRESS(0x1a7954, 0xdc0)
OD_ADDRESS(0x6b4f60, 0xbf0)
DC_LOC(1222, 433)
int swapManager::Main(message& msg)
{
    int exitFlag = 0;
    bool rightMouse;
    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT)
        rightMouse = true;
    else
        rightMouse = false;
    bool shift;
    if (msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS)
        shift = true;
    else
        shift = false;

    if (g_turnDuration.IsExpired())
    {
        if (gbRemoteOn)
        {
            TransmitRemoteData(&CTradeRequestDoneMsg(), GetOtherHero()->playerOwner, false, true);
        }
        return ExitSwapManager(msg);
    }

    if (gbRemoteOn)
    {
        m_netMsgHandler->CheckHandleNet(false, NULL);
        if (static_cast<CSwapMgrNetMsgHandler*>(m_netMsgHandler)->m_exitRequested)
        {
            if (IsLeftHero())
            {
                TransmitRemoteData(&CTradeRequestDoneMsg(), GetOtherHero()->playerOwner, false, true);
            }
            exitFlag = 1;
        }
    }

    if (!exitFlag)
    {
        switch (msg.id)
        {
        case MESSAGE_RIGHT_BUTTON_DOWN:
            if (rightMouse)
                break;
            Reset();
            this->Update();
            DrawSwapWin();
            break;

        case MESSAGE_WIDGET:
            switch (msg.codeX)
            {
            case widget::WIDGET_DESELECT:
                if (rightMouse)
                    break;
                OnWidgetDeselect(msg, exitFlag);
                break;

            case widget::WIDGET_END_DIALOG:
                if (gbRemoteOn && m_humanPlayerTrade)
                {
                    TransmitRemoteData(&CTradeRequestDoneMsg(), GetOtherHero()->playerOwner,
                                       false, true);
                }
                exitFlag = 1;
                break;

            case widget::WIDGET_SELECT:
            case widget::WIDGET_RIGHT_SELECT:
                switch (msg.codeY)
                {
                    int skillHero;
                    int skillIndex;

                case kSwapRolloverLeftSkill0:
                case kSwapRolloverLeftSkill1:
                case kSwapRolloverLeftSkill2:
                case kSwapRolloverLeftSkill3:
                case kSwapRolloverLeftSkill4:
                case kSwapRolloverLeftSkill5:
                case kSwapRolloverLeftSkill6:
                case kSwapRolloverLeftSkill7:
                    if (holding_artifact.type == eArtifactNone) {
                        skillHero = 0;
                        skillIndex = msg.codeY - kSwapRolloverLeftSkill0;
                        goto show_secondary_skill;
                    }
                    break;

                case kSwapRolloverRightSkill0:
                case kSwapRolloverRightSkill1:
                case kSwapRolloverRightSkill2:
                case kSwapRolloverRightSkill3:
                case kSwapRolloverRightSkill4:
                case kSwapRolloverRightSkill5:
                case kSwapRolloverRightSkill6:
                case kSwapRolloverRightSkill7:
                    if (holding_artifact.type == eArtifactNone) {
                        skillHero = 1;
                        skillIndex = msg.codeY - kSwapRolloverRightSkill0;

                    // Evidence: the left skill cases jump here in Chinese
                    // SoD 0x6b4f60. Both sides share one GetNthSS call.
                    show_secondary_skill:
                        if (skillIndex >= m_heroes[skillHero]->numSSs)
                            break;
                        int skill = m_heroes[skillHero]->GetNthSS(skillIndex);
                        strcpy(gText,
                               akSSkillTraits[skill].m_levelDescriptions[
                                   m_heroes[skillHero]->SSLevel[skill] - 1]);
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                            -1, -1, RES_SECONDARY_SKILL,
                            3 * skill + m_heroes[skillHero]->SSLevel[skill]
                                + 2,
                            -1, 0, -1, 0, -1, 0);
                    }
                    break;

                case kSwapRolloverHeroLeft:
                    if (holding_artifact.type == eArtifactNone
                        && IsLeftHero() && m_givingToAlly)
                    {
                        HeroView(m_heroes[0]->id, 1, 0, false);
                        DrawSwapWin();
                        Reset();
                        SendHeroUpdate();
                    }
                    break;

                case kSwapRolloverHeroRight:
                    if (holding_artifact.type == eArtifactNone
                        && IsRightHero() && m_givingToAlly)
                    {
                        HeroView(m_heroes[1]->id, 1, 0, false);
                        DrawSwapWin();
                        Reset();
                        SendHeroUpdate();
                    }
                    break;

                case kSwapRolloverLeftArtifact0:
                case kSwapRolloverLeftArtifact1:
                case kSwapRolloverLeftArtifact2:
                case kSwapRolloverLeftArtifact3:
                case kSwapRolloverLeftArtifact4:
                case kSwapRolloverLeftArtifact5:
                case kSwapRolloverLeftArtifact6:
                case kSwapRolloverLeftArtifact7:
                case kSwapRolloverLeftArtifact8:
                case kSwapRolloverLeftArtifact9:
                case kSwapRolloverLeftArtifact10:
                case kSwapRolloverLeftArtifact11:
                case kSwapRolloverLeftArtifact12:
                case kSwapRolloverLeftArtifact13:
                case kSwapRolloverLeftArtifact14:
                case kSwapRolloverLeftArtifact15:
                case kSwapRolloverLeftArtifact16:
                case kSwapRolloverLeftArtifact17:
                case kSwapRolloverLeftArtifact18:
                    handle_artifact_click(
                        0, msg.codeY - kSwapRolloverLeftArtifact0,
                        rightMouse);
                    SendHeroUpdate();
                    break;

                case kSwapRolloverRightArtifact0:
                case kSwapRolloverRightArtifact1:
                case kSwapRolloverRightArtifact2:
                case kSwapRolloverRightArtifact3:
                case kSwapRolloverRightArtifact4:
                case kSwapRolloverRightArtifact5:
                case kSwapRolloverRightArtifact6:
                case kSwapRolloverRightArtifact7:
                case kSwapRolloverRightArtifact8:
                case kSwapRolloverRightArtifact9:
                case kSwapRolloverRightArtifact10:
                case kSwapRolloverRightArtifact11:
                case kSwapRolloverRightArtifact12:
                case kSwapRolloverRightArtifact13:
                case kSwapRolloverRightArtifact14:
                case kSwapRolloverRightArtifact15:
                case kSwapRolloverRightArtifact16:
                case kSwapRolloverRightArtifact17:
                case kSwapRolloverRightArtifact18:
                    handle_artifact_click(
                        1, msg.codeY - kSwapRolloverRightArtifact0,
                        rightMouse);
                    SendHeroUpdate();
                    break;

                case kSwapRolloverLeftBackpack0:
                case kSwapRolloverLeftBackpack1:
                case kSwapRolloverLeftBackpack2:
                case kSwapRolloverLeftBackpack3:
                case kSwapRolloverLeftBackpack4:
                    handle_backpack_click(
                        0, msg.codeY - kSwapRolloverLeftBackpack0,
                        rightMouse);
                    SendHeroUpdate();
                    break;

                case kSwapRolloverRightBackpack0:
                case kSwapRolloverRightBackpack1:
                case kSwapRolloverRightBackpack2:
                case kSwapRolloverRightBackpack3:
                case kSwapRolloverRightBackpack4:
                    handle_backpack_click(
                        1, msg.codeY - kSwapRolloverRightBackpack0,
                        rightMouse);
                    SendHeroUpdate();
                    break;

                case kSwapRolloverLeftArmy0:
                case kSwapRolloverLeftArmy1:
                case kSwapRolloverLeftArmy2:
                case kSwapRolloverLeftArmy3:
                case kSwapRolloverLeftArmy4:
                case kSwapRolloverLeftArmy5:
                case kSwapRolloverLeftArmy6:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        HandleMonster(
                            0, msg.codeY - kSwapRolloverLeftArmy0,
                            rightMouse, shift);
                        SendHeroUpdate();
                    }
                    break;

                case kSwapRolloverLeftArmyCount0:
                case kSwapRolloverLeftArmyCount1:
                case kSwapRolloverLeftArmyCount2:
                case kSwapRolloverLeftArmyCount3:
                case kSwapRolloverLeftArmyCount4:
                case kSwapRolloverLeftArmyCount5:
                case kSwapRolloverLeftArmyCount6:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        HandleMonster(
                            0, msg.codeY - kSwapRolloverLeftArmyCount0,
                            rightMouse, shift);
                        SendHeroUpdate();
                    }
                    break;

                case kSwapRolloverRightArmy0:
                case kSwapRolloverRightArmy1:
                case kSwapRolloverRightArmy2:
                case kSwapRolloverRightArmy3:
                case kSwapRolloverRightArmy4:
                case kSwapRolloverRightArmy5:
                case kSwapRolloverRightArmy6:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        HandleMonster(
                            1, msg.codeY - kSwapRolloverRightArmy0,
                            rightMouse, shift);
                        SendHeroUpdate();
                    }
                    break;

                case kSwapRolloverRightArmyCount0:
                case kSwapRolloverRightArmyCount1:
                case kSwapRolloverRightArmyCount2:
                case kSwapRolloverRightArmyCount3:
                case kSwapRolloverRightArmyCount4:
                case kSwapRolloverRightArmyCount5:
                case kSwapRolloverRightArmyCount6:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        HandleMonster(
                            1, msg.codeY - kSwapRolloverRightArmyCount0,
                            rightMouse, shift);
                        SendHeroUpdate();
                    }
                    break;

                case kSwapRolloverMoraleLeft:
                    if (holding_artifact.type == eArtifactNone)
                        gpGame->ShowMoraleInfo(
                            m_heroes[0],
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                    break;

                case kSwapRolloverLuckLeft:
                    if (holding_artifact.type == eArtifactNone)
                        gpGame->ShowLuckInfo(
                            m_heroes[0],
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                    break;

                case kSwapRolloverExperienceLeft:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        int level = m_heroes[0]->Level;
                        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_DETAILS_FORMAT],
                                level, hero::GetExperience(level + 1),
                                m_heroes[0]->experience);
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                            -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    }
                    break;

                case kSwapRolloverSpellPointsLeft:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT],
                                m_heroes[0]->name, m_heroes[0]->mana,
                                m_heroes[0]->GetMaxMana());
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                            -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    }
                    break;

                case kSwapRolloverSpecialtyLeft:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        strcpy(gText,
                               akHeroSpecificAbilities[m_heroes[0]->id].m_longText);
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                            -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    }
                    break;

                case kSwapRolloverMoraleRight:
                    if (holding_artifact.type == eArtifactNone)
                        gpGame->ShowMoraleInfo(
                            m_heroes[1],
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                    break;

                case kSwapRolloverLuckRight:
                    if (holding_artifact.type == eArtifactNone)
                        gpGame->ShowLuckInfo(
                            m_heroes[1],
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                    break;

                case kSwapRolloverExperienceRight:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        int level = m_heroes[1]->Level;
                        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_DETAILS_FORMAT],
                                level, hero::GetExperience(level + 1),
                                m_heroes[1]->experience);
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                            -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    }
                    break;

                case kSwapRolloverSpellPointsRight:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT],
                                m_heroes[1]->name, m_heroes[1]->mana,
                                m_heroes[1]->GetMaxMana());
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                            -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    }
                    break;

                case kSwapRolloverSpecialtyRight:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        strcpy(gText,
                               akHeroSpecificAbilities[m_heroes[1]->id].m_longText);
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                            -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    }
                    break;

                case kSwapRolloverLeftPrimary0:
                case kSwapRolloverLeftPrimary1:
                case kSwapRolloverLeftPrimary2:
                case kSwapRolloverLeftPrimary3:
                    if (holding_artifact.type == eArtifactNone)
                        m_heroes[0]->ViewStat(
                            msg.codeY - kSwapRolloverLeftPrimary0,
                            rightMouse);
                    break;

                case kSwapRolloverRightPrimary0:
                case kSwapRolloverRightPrimary1:
                case kSwapRolloverRightPrimary2:
                case kSwapRolloverRightPrimary3:
                    if (holding_artifact.type == eArtifactNone)
                        m_heroes[1]->ViewStat(
                            msg.codeY - kSwapRolloverRightPrimary0,
                            rightMouse);
                    break;

                case kSwapRolloverPrimaryIcon0:
                case kSwapRolloverPrimaryIcon1:
                case kSwapRolloverPrimaryIcon2:
                case kSwapRolloverPrimaryIcon3:
                    if (holding_artifact.type == eArtifactNone)
                        m_heroes[1]->ViewStat(
                            msg.codeY - kSwapRolloverPrimaryIcon0,
                            rightMouse);
                    break;

                case kSwapSplitLeft:
                case kSwapSplitRight:
                    if (rightMouse)
                        NormalDialog(cHeroScreen[32], NORMAL_DIALOG_POPUP,
                                     -1, -1, -1, 0,
                                     -1, 0, -1, 0, -1, 0);
                    break;
                }

                if (!rightMouse && msg.codeY != kSwapChatEdit)
                {
                    this->Update();
                    DrawSwapWin();
                    DrawSelector();
                }
                break;
            }
            break;

        case MESSAGE_MOUSE_MOVE:
            gpWindowManager->ConvertToHover(msg);
            if (msg.codeY == gpWindowManager->lastHover)
                return MESSAGE_DISPATCH_CONSUME;
            gpWindowManager->lastHover = msg.codeY;
            SetRolloverText(msg.codeY);
            break;
        }
    }

    if (chatMan.ChatChanged() || chatMan.HasOldChat())
    {
        chatMan.UpdateWidget(m_parent->m_chatText, true, 20);
        OnChatUpdate();
    }

    if (exitFlag == 1)
        return ExitSwapManager(msg);
    return MESSAGE_DISPATCH_CONSUME;
}

DC_ADDRESS(0x15de34, 0xc)
MAC_ADDRESS(0x1a8714, 0x18)
DC_LOC(1660, 3)
int swapManager::ExitSwapManager(message& msg)
{
    msg.id = MESSAGE_EXECUTIVE;
    msg.codeX = EXECUTIVE_COMMAND_RETURN_RESULT;
    return MESSAGE_DISPATCH_FORWARD;
}

// The status line and the chat editor occupy the same rectangle.
// Leave the line alone while the player types a message.
VA(0x005b08b0, 0x4EF)
DC_ADDRESS(0x15e308, 0x552)
MAC_ADDRESS(0x1a872c, 0x5a8)
DC_LOC(1793, 229)
void swapManager::SetRolloverText(int codeY)
{
    int index;
    if (m_parent->m_chatEdit->focus)
        return;

    switch (codeY)
    {
    case kSwapRolloverPrimaryIcon0: case kSwapRolloverPrimaryIcon1:
    case kSwapRolloverPrimaryIcon2: case kSwapRolloverPrimaryIcon3:
        sprintf(gText, cHeroScreen[1], gStatNames[codeY - kSwapRolloverPrimaryIcon0]);
        break;

    case kSwapRolloverLeftPrimary0: case kSwapRolloverLeftPrimary1:
    case kSwapRolloverLeftPrimary2: case kSwapRolloverLeftPrimary3:
        sprintf(gText, cHeroScreen[1],
                gStatNames[codeY - kSwapRolloverLeftPrimary0]);
        break;

    case kSwapRolloverRightPrimary0: case kSwapRolloverRightPrimary1:
    case kSwapRolloverRightPrimary2: case kSwapRolloverRightPrimary3:
        sprintf(gText, cHeroScreen[1],
                gStatNames[codeY - kSwapRolloverRightPrimary0]);
        break;

    case kSwapRolloverHeroLeft: case kSwapRolloverHeroRight:
        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                m_heroes[codeY - kSwapRolloverHeroLeft]->name,
                m_heroes[codeY - kSwapRolloverHeroLeft]->get_class_name());
        break;

    case kSwapRolloverMoraleLeft: case kSwapRolloverMoraleRight:
        if (m_heroes[codeY - kSwapRolloverMoraleLeft]->GetMorale(NULL, false, true) > 0)
            strcpy(gText, cHeroScreen[3]);
        else if (m_heroes[codeY - kSwapRolloverMoraleLeft]->GetMorale(NULL, false, true) == 0)
            strcpy(gText, cHeroScreen[4]);
        else
            strcpy(gText, cHeroScreen[5]);
        break;

    case kSwapRolloverLuckLeft: case kSwapRolloverLuckRight:
        if (m_heroes[codeY - kSwapRolloverLuckLeft]->GetLuck(NULL, false, true) > 0)
            strcpy(gText, cHeroScreen[6]);
        else if (m_heroes[codeY - kSwapRolloverLuckLeft]->GetLuck(NULL, false, true) == 0)
            strcpy(gText, cHeroScreen[7]);
        else
            strcpy(gText, cHeroScreen[8]);
        break;

    case kSwapRolloverSpecialtyLeft: case kSwapRolloverSpecialtyRight:
        strcpy(gText, cHeroScreen[27]);
        break;

    case kSwapRolloverExperienceLeft: case kSwapRolloverExperienceRight:
        strcpy(gText, cHeroScreen[9]);
        break;

    case kSwapRolloverSpellPointsLeft: case kSwapRolloverSpellPointsRight:
        strcpy(gText, cHeroScreen[22]);
        break;

    case kSwapSplitLeft: case kSwapSplitRight:
        sprintf(gText, cHeroScreen[20],
                (*GameText)[GENERAL_TEXT_GENERIC_CREATURE_PLURAL]);
        break;

    case kSwapLeftQuestLog: case kSwapRightQuestLog:
        strcpy(gText, cHeroScreen[0]);
        break;

    case kSwapRolloverLeftArmy0: case kSwapRolloverLeftArmy1:
    case kSwapRolloverLeftArmy2: case kSwapRolloverLeftArmy3:
    case kSwapRolloverLeftArmy4: case kSwapRolloverLeftArmy5:
    case kSwapRolloverLeftArmy6:
        if (m_heroes[0]->heroArmy.armies[codeY - kSwapRolloverLeftArmy0] == eCreatureNone)
            strcpy(gText, "");
        else
            sprintf(gText, cHeroScreen[1],
                    GetArmyName(m_heroes[0]->heroArmy.armies[
                                    codeY - kSwapRolloverLeftArmy0]));
        break;

    case kSwapRolloverRightArmy0: case kSwapRolloverRightArmy1:
    case kSwapRolloverRightArmy2: case kSwapRolloverRightArmy3:
    case kSwapRolloverRightArmy4: case kSwapRolloverRightArmy5:
    case kSwapRolloverRightArmy6:
        if (m_heroes[1]->heroArmy.armies[codeY - kSwapRolloverRightArmy0] == eCreatureNone)
            strcpy(gText, "");
        else
            sprintf(gText, cHeroScreen[1],
                    GetArmyName(m_heroes[1]->heroArmy.armies[
                                    codeY - kSwapRolloverRightArmy0]));
        break;

    case kSwapRolloverLeftSkill0: case kSwapRolloverLeftSkill1:
    case kSwapRolloverLeftSkill2: case kSwapRolloverLeftSkill3:
    case kSwapRolloverLeftSkill4: case kSwapRolloverLeftSkill5:
    case kSwapRolloverLeftSkill6: case kSwapRolloverLeftSkill7:
        index = codeY - kSwapRolloverLeftSkill0;
        if (index < m_heroes[0]->numSSs) {
            int skill = m_heroes[0]->GetNthSS(index);
            sprintf(gText, cHeroScreen[21],
                    gSecondarySkillLevels[
                        m_heroes[0]->SSLevel[skill] - 1],
                    akSSkillTraits[skill].m_name);
        }
        break;

    case kSwapRolloverRightSkill0: case kSwapRolloverRightSkill1:
    case kSwapRolloverRightSkill2: case kSwapRolloverRightSkill3:
    case kSwapRolloverRightSkill4: case kSwapRolloverRightSkill5:
    case kSwapRolloverRightSkill6: case kSwapRolloverRightSkill7:
        index = codeY - kSwapRolloverRightSkill0;
        if (index < m_heroes[1]->numSSs) {
            int skill = m_heroes[1]->GetNthSS(index);
            sprintf(gText, cHeroScreen[21],
                    gSecondarySkillLevels[
                        m_heroes[1]->SSLevel[skill] - 1],
                    akSSkillTraits[skill].m_name);
        }
        break;

    case kSwapRolloverLeftArtifact0: case kSwapRolloverLeftArtifact1:
    case kSwapRolloverLeftArtifact2: case kSwapRolloverLeftArtifact3:
    case kSwapRolloverLeftArtifact4: case kSwapRolloverLeftArtifact5:
    case kSwapRolloverLeftArtifact6: case kSwapRolloverLeftArtifact7:
    case kSwapRolloverLeftArtifact8: case kSwapRolloverLeftArtifact9:
    case kSwapRolloverLeftArtifact10: case kSwapRolloverLeftArtifact11:
    case kSwapRolloverLeftArtifact12: case kSwapRolloverLeftArtifact13:
    case kSwapRolloverLeftArtifact14: case kSwapRolloverLeftArtifact15:
    case kSwapRolloverLeftArtifact16: case kSwapRolloverLeftArtifact17:
    case kSwapRolloverLeftArtifact18: {
        TArtifactSlot slot = static_cast<TArtifactSlot>(codeY - kSwapRolloverLeftArtifact0);
        m_heroes[0]->get_artifact(slot).get_rollover_text(gText);
        break;
    }

    case kSwapRolloverLeftBackpack0: case kSwapRolloverLeftBackpack1:
    case kSwapRolloverLeftBackpack2: case kSwapRolloverLeftBackpack3:
    case kSwapRolloverLeftBackpack4: {
        long slot = codeY - kSwapRolloverLeftBackpack0;
        m_heroes[0]->get_backpack(slot).get_rollover_text(gText);
        break;
    }

    case kSwapRolloverRightArtifact0: case kSwapRolloverRightArtifact1:
    case kSwapRolloverRightArtifact2: case kSwapRolloverRightArtifact3:
    case kSwapRolloverRightArtifact4: case kSwapRolloverRightArtifact5:
    case kSwapRolloverRightArtifact6: case kSwapRolloverRightArtifact7:
    case kSwapRolloverRightArtifact8: case kSwapRolloverRightArtifact9:
    case kSwapRolloverRightArtifact10: case kSwapRolloverRightArtifact11:
    case kSwapRolloverRightArtifact12: case kSwapRolloverRightArtifact13:
    case kSwapRolloverRightArtifact14: case kSwapRolloverRightArtifact15:
    case kSwapRolloverRightArtifact16: case kSwapRolloverRightArtifact17:
    case kSwapRolloverRightArtifact18: {
        TArtifactSlot slot = static_cast<TArtifactSlot>(codeY - kSwapRolloverRightArtifact0);
        m_heroes[1]->get_artifact(slot).get_rollover_text(gText);
        break;
    }

    case kSwapRolloverRightBackpack0: case kSwapRolloverRightBackpack1:
    case kSwapRolloverRightBackpack2: case kSwapRolloverRightBackpack3:
    case kSwapRolloverRightBackpack4: {
        long slot = codeY - kSwapRolloverRightBackpack0;
        m_heroes[1]->get_backpack(slot).get_rollover_text(gText);
        break;
    }

    default:
        strcpy(gText, "");
        break;
    }

    m_parent->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                             kSwapStatusText, reinterpret_cast<int>(gText));
    m_parent->DrawWindow(false, kSwapStatusBar, kSwapStatusText);
    gpWindowManager->UpdateScreen(4, 578, 724, 18);
}

DC_ADDRESS(0x15e85c, 0x5e)
MAC_ADDRESS(0x1a8cd4, 0xa0)
DC_LOC(2024, 3)
void swapManager::ViewMon()
{
    gpGame->ViewArmy(m_heroes[m_sourceHeroIndex]->heroArmy, m_destinationArmySlot, m_heroes[m_sourceHeroIndex],
                     NULL, 0x77, 0x14,
                     m_heroes[m_sourceHeroIndex]->heroArmy.GetNumArmies() > 1, false);
}

VA(0x005b0da0, 0x141)
DC_ADDRESS(0x15e8bc, 0x142)
MAC_ADDRESS(0x1a8d74, 0x1ac)
OD_ADDRESS(0x6b6710, 0x17b)
DC_LOC(2030, 39)
void swapManager::SwapMons()
{
    // Dead in retail (never used; SoD 3.1 /Od 0x6b6710, confirmed in Complete):
    // The count goes unused. The checks below call GetNumArmies again.
    int slot;
    int nonemptyStacks = 0;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
        if (m_heroes[m_sourceHeroIndex]->heroArmy.armies[slot] != eCreatureNone
            && m_heroes[m_sourceHeroIndex]->heroArmy.numTroops[slot] > 0)
            ++nonemptyStacks;

    armyGroup* source = &m_heroes[m_sourceHeroIndex]->heroArmy;
    armyGroup* destination = &m_heroes[m_destinationHeroIndex]->heroArmy;

    if (destination->armies[m_destinationArmySlot] == source->armies[m_sourceArmySlot]) {
        if (source->GetNumArmies() == 1)
            return;
        destination->numTroops[m_destinationArmySlot] += source->numTroops[m_sourceArmySlot];
        source->armies[m_sourceArmySlot] = eCreatureNone;
        source->numTroops[m_sourceArmySlot] = 0;
        return;
    }

    if (source != destination) {
        if (source->GetNumArmies() == 1
            && destination->armies[m_destinationArmySlot] == eCreatureNone)
            return;
        if (!CanModHero(m_destinationHeroIndex)
            && destination->armies[m_destinationArmySlot] != eCreatureNone)
            return;
    }
    source->Swap(m_sourceArmySlot, destination, m_destinationArmySlot);
}

VA(0x005b0ef0, 0x1D4)
DC_ADDRESS(0x15ea00, 0x190)
MAC_ADDRESS(0x1a8f20, 0x2a4)
OD_ADDRESS(0x6b68f0, 0x216)
DC_LOC(2072, 63)
void swapManager::Update()
{
    int i;
    int side;
    message msg;
    msg.id = MESSAGE_WIDGET;

    for (side = 0; side < 2; ++side)
    {
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.extra = reinterpret_cast<int>(gText);
        for (i = 0; i < kNumPrimarySkills; ++i)
        {
            // ID 7 separates the two groups of four values.
            msg.codeY = kSwapRolloverLeftPrimary0 + side * 5 + i;
            sprintf(gText,
                    DATA_COMPGEN(0x00660a1c, swapDecimalFormat, "%d"),
                    m_heroes[side]->GetPrimarySkill(i));
            m_parent->BroadcastMessage(msg);
        }

        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        {
            msg.codeY = kSwapRolloverLeftArmy0
                      + side * armyGroup::ARMY_GROUP_SLOT_COUNT + i;
            if (m_heroes[side]->heroArmy.armies[i] == eCreatureNone)
            {
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.extra = widget::WIDGET_DRAWN;
            }
            else
            {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.extra = widget::WIDGET_DRAWN;
                m_parent->BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.extra = m_heroes[side]->heroArmy.armies[i] + 2;
            }
            m_parent->BroadcastMessage(msg);
        }

        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        {
            msg.codeY = kSwapRolloverLeftArmyCount0
                      + side * armyGroup::ARMY_GROUP_SLOT_COUNT + i;
            if (m_heroes[side]->heroArmy.armies[i] == eCreatureNone)
            {
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.extra = widget::WIDGET_DRAWN;
            }
            else
            {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.extra = widget::WIDGET_DRAWN;
                m_parent->BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                sprintf(gText,
                        DATA_COMPGEN(0x00660a1c, swapDecimalFormat, "%d"),
                        m_heroes[side]->heroArmy.numTroops[i]);
                msg.extra = reinterpret_cast<int>(gText);
            }
            m_parent->BroadcastMessage(msg);
        }
    }

    update_all_slots();
}

DC_ADDRESS(0x15eb90, 0x1a)
MAC_ADDRESS(0x1a91c4, 0x34)
DC_LOC(2140, 4)
void swapManager::OnChatUpdate()
{
    DrawSwapWin();
    Update();
}

// Apply the new hero data immediately. A popup delays the redraw.
DC_ADDRESS(0x15ebac, 0xaa)
MAC_ADDRESS(0x1a91f8, 0x7a0)
DC_LOC(2147, 16)
void swapManager::HandleHeroUpdateMsg(CNetMsg* pNetMsg)
{
    CHeroUpdateMsg* update = static_cast<CHeroUpdateMsg*>(pNetMsg);
    gpGame->heroPool[update->m_leftHero.id] = update->m_leftHero;
    gpGame->heroPool[update->m_rightHero.id] = update->m_rightHero;

    if (!m_netMsgHandler->IsInPopup())
    {
        UpdateBackpack(0);
        UpdateBackpack(1);
        this->Update();
        DrawSwapWin();
    }
}

VA(0x005b10d0, 0x2A8)
DC_ADDRESS(0x15ec58, 0x1a0)
MAC_ADDRESS(0x1a9998, 0x234)
DC_LOC(2165, 64)
void swapManager::OnWidgetDeselect(message& msg, int& exitFlag)
{
    switch (msg.codeY)
    {
    case kSwapLeftBackpackLeft:
        m_heroes[0]->rotate_backpack_left();
        UpdateBackpack(0);
        DrawSwapWin();
        SendHeroUpdate();
        break;

    case kSwapLeftBackpackRight:
        m_heroes[0]->rotate_backpack_right();
        UpdateBackpack(0);
        DrawSwapWin();
        SendHeroUpdate();
        break;

    case kSwapRightBackpackLeft:
        m_heroes[1]->rotate_backpack_left();
        UpdateBackpack(1);
        DrawSwapWin();
        SendHeroUpdate();
        break;

    case kSwapRightBackpackRight:
        m_heroes[1]->rotate_backpack_right();
        UpdateBackpack(1);
        DrawSwapWin();
        SendHeroUpdate();
        break;

    case kSwapLeftQuestLog:
        if (IsLeftHero())
            DoQuestLog(giCurPlayer);
        break;

    case kSwapRightQuestLog:
        if (IsRightHero())
            DoQuestLog(giCurPlayer);
        break;

    case kSwapSplitLeft:
    case kSwapSplitRight:
        g_divideMode = 1;
        this->Update();
        DrawSwapWin();
        DrawSelector();
        break;

    case kSwapReceiveFromAlly:
        OnReceiveFromAlly();
        break;

    case kSwapTradeRequestDone:
        if (gbRemoteOn
            && gpCurPlayer->IsLocalHuman()
            && m_humanPlayerTrade)
        {
            TransmitRemoteData(&CTradeRequestDoneMsg(), GetOtherHero()->playerOwner, false, true);
        }
        exitFlag = 1;
        break;
    }
}

VA(0x005b1380, 0x1C)
DC_ADDRESS(0x15edf8, 0x2a)
MAC_ADDRESS(0x1a9bcc, 0x4c)
OD_ADDRESS(0x6b6f60, 0x32)
DC_LOC(2231, 5)
bool swapManager::IsLeftHero()
{
    if (m_heroes[0]->playerOwner == gpGame->GetLocalPlayerGamePos())
        return true;
    return false;
}

DC_ADDRESS(0x15ee24, 0x2a)
MAC_ADDRESS(0x1a9c18, 0x4c)
DC_LOC(2241, 5)
bool swapManager::IsRightHero()
{
    if (m_heroes[1]->playerOwner == gpGame->GetLocalPlayerGamePos())
        return true;
    return false;
}

DC_ADDRESS(0x15ee50, 0x22)
MAC_ADDRESS(0x1a9c64, 0x40)
DC_LOC(2251, 3)
hero* swapManager::GetOtherHero()
{
    if (IsLeftHero())
        return m_heroes[1];
    return m_heroes[0];
}

// Dead in retail (never called; SoD 3.1 /Od 0x6b7020, unconfirmed in Complete):
// The trade messages address the other hero's owner.
DC_ADDRESS(0x15ee74, 0x22)
OD_ADDRESS(0x6b7020, 0x32)
DC_LOC(2259, 3)
hero* swapManager::GetOurHero()
{
    if (IsLeftHero())
        return m_heroes[0];
    return m_heroes[1];
}

DC_ADDRESS(0x15ee98, 0x82)
MAC_ADDRESS(0x1a9ca4, 0x110)
DC_LOC(2267, 11)
bool swapManager::CanModHero(int hero)
{
    // Hotseat allies can edit both heroes. During a network trade,
    // the receiver waits for the giver's updates.
    if (iMPNetProtocol == MP_HOTSEAT) {
        if (gpGame->OnSameTeam(
                m_heroes[hero]->playerOwner,
                gpGame->GetLocalPlayerGamePos()))
            return true;
        return false;
    }
    if (m_humanPlayerTrade && !m_givingToAlly)
        return false;
    return m_heroes[hero]->playerOwner == gpGame->GetLocalPlayerGamePos();
}

DC_ADDRESS(0x15ef1c, 0x44)
MAC_ADDRESS(0x1a9db4, 0x90)
DC_LOC(2287, 9)
void swapManager::OnReceiveFromAlly()
{
    m_givingToAlly = false;
    m_parent->UpdateArrows();
    DrawSwapWin();

    TransmitRemoteData(&CGiveMeStuffMsg(), GetOtherHero()->playerOwner, false, true);
}

DC_ADDRESS(0x15ef60, 0x70)
MAC_ADDRESS(0x1a9e44, 0x40)
DC_LOC(2298, 5)
void swapManager::OnGiveMeStuffMsg()
{
    m_givingToAlly = true;
    m_parent->UpdateArrows();
    DrawSwapWin();
}
