#include "era.h"
#include "era_specialty.h"
#include "era_repairs.h"
#include "era_emissary.h"
#include "era_machines.h"
#include "era_gear.h"
#include "era_specialist.h"
#include "era_input.h"
#include "era_picker.h"
#include "era_career.h"
#include "era_fate.h"
#include "includes.h"

#include <algorithm>
#include <string>

#include "swapmgr.h"

#include "advmgr.h"
#include "armyshortcuts.h"
#include "artifactpicture.h"
#include "bitmap816.h"
#include "border.h"
#include "backpackwindow.h"
#include "button.h"
#include "creaturetype.h"
#include "game.h"
#include "hdoptions.h"
#include "hdtext.h"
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
#include "misc.h"
#include "remote.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "spellbookwindow.h"
#include "sskilltraits.h"
#include "text.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "winmgr.h"
#include "messages.h"
#include "canvas.h"

static i32 g_divideMode;
static swapManager* g_swapManager = NULL;

// The giver sends both heroes together after a move.
//
//   byte  0          20                 1190              2360
//         +----------+------------------+------------------+
//         | CNetMsg  | left hero        | right hero       |
//         +----------+------------------+------------------+
//
// Retail bug: the heroes carry the address of their custom biography, as in
// CTradeRequestMsg.
class CHeroUpdateMsg : public CNetMsg {
public:
    THeroRecord m_leftHero;
    THeroRecord m_rightHero;

    CHeroUpdateMsg(hero* left, hero* right)
        : CNetMsg(RS_HERO_UPDATE, sizeof(CHeroUpdateMsg))
    {
        m_leftHero = *left;
        m_rightHero = *right;
    }
};

class CTradeRequestDoneMsg : public CNetMsg {
public:
    CTradeRequestDoneMsg()
        : CNetMsg(RS_TRADE_REQUEST_DONE, sizeof(CTradeRequestDoneMsg))
    {
    }
};

class CGiveMeStuffMsg : public CNetMsg {
public:
    CGiveMeStuffMsg()
        : CNetMsg(RS_GIVE_ME_STUFF, sizeof(CGiveMeStuffMsg))
    {
    }
};

class CSwapManagerChatEdit : public CGameChatEdit {
public:
    CSwapManagerChatEdit(
        i32 textWidgetX, i32 textWidgetY, i32 textWidgetWidth, i32 textWidgetHeight,
        i32 textStringSize, const char* textString, const char* textFontName,
        i32 colorIndex, font::EJustify justification, const char* backgroundIconName,
        i32 backgroundFrame, i32 textWidgetId, i32 textWidgetStyle, i32 iReadType, i32 textInsetX,
        i32 textInsetY)
        : CGameChatEdit(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                        textStringSize, textString, textFontName, colorIndex, justification,
                        backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle,
                        iReadType, textInsetX, textInsetY)
    {
    }

    virtual void SendChat(const char* sChat, i32 toWho)
    {
        ::SendChat(sChat, toWho);
        SendChatCleanup();
    }
};

// Where the widgets stand. The names with HD are for the HD edition's two
// windows (trade3.pcx and the taller trade626.pcx), those with Tall for what
// differs in the taller one. The others are the original's; HD's windows keep
// its trade arrows and the row of its status line. ArrangeHDLayout has a
// drawing.
enum ESwapLayout {
    // From one small icon to the next: the armies, the secondary skills and
    // the original's primary skills.
    kSwapIconPitch = 36,

    // How much lower the rows of the tall window are: those above the
    // armies, the armies, and the dolls with what stands beside and below
    // them. Its last rows keep their distance from the window's bottom edge
    // (kSwapTallExtraHeight).
    kSwapTallHeadShift = 4,
    kSwapTallArmyShift = 14,
    kSwapTallLowerShift = 25,
    // The middle and the right column of the tall window are a pixel
    // further left. The dolls and the right backpack move by themselves.
    kSwapTallColumnShift = -1,
    kSwapTallLeftDollShift = -2,
    kSwapTallRightDollShift = 4,
    kSwapTallRightBackpackShift = 6,

    kSwapTradeArrowX = 366,
    kSwapTradeArrowY = 250,
    kSwapTallTradeArrowY = kSwapTradeArrowY + kSwapTallLowerShift,
    kSwapTradeArrowWidth = 67,
    kSwapTradeArrowHeight = 271,
    kSwapStatusY = 578,
    kSwapTallStatusY = kSwapStatusY + kSwapTallLowerShift,

    // The split buttons: the original's (tsbtns.def) and HD's (SwSpl.def).
    kSwapSplitY = 132,
    kSwapSplitWidth = 48,
    kSwapSplitHeight = 30,
    kSwapHDSplitWidth = 52,
    kSwapHDSplitHeight = 36,

    // The quest log and split buttons at the window's sides.
    kSwapHDLeftButtonX = 8,
    kSwapHDRightButtonX = 741,
    kSwapTallRightButtonX = kSwapHDRightButtonX + kSwapTallColumnShift,

    // The heroes' names, portraits and quest log buttons, the row of small
    // icons from the specialty to the luck, and the numbers under it.
    kSwapHDNameWidth = 225,
    kSwapHDPortraitY = 9,
    kSwapTallPortraitY = kSwapHDPortraitY + kSwapTallHeadShift,
    kSwapHDNameY = 13,
    kSwapTallNameY = kSwapHDNameY + kSwapTallHeadShift,
    kSwapHDQuestLogY = 40,
    kSwapTallQuestLogY = kSwapHDQuestLogY + kSwapTallHeadShift,
    kSwapHDStatIconY = 41,
    kSwapTallStatIconY = kSwapHDStatIconY + kSwapTallHeadShift,
    kSwapHDStatValueY = 59,
    kSwapTallStatValueY = 66,
    kSwapHDSkillY = 80,
    kSwapTallSkillY = kSwapHDSkillY + kSwapTallHeadShift,

    // The primary skills (pskil21.def), with each value a little below the
    // top of its icon.
    kSwapHDPrimaryIconSize = 21,
    kSwapHDPrimaryPitch = 26,
    kSwapHDPrimaryIconX = 390,
    kSwapTallPrimaryIconX = kSwapHDPrimaryIconX + kSwapTallColumnShift,
    kSwapHDPrimaryIconY = 11,
    kSwapTallPrimaryIconY = kSwapHDPrimaryIconY + kSwapTallHeadShift,
    kSwapHDPrimaryValueY = kSwapHDPrimaryIconY + 2,
    kSwapTallPrimaryValueY = kSwapTallPrimaryIconY + 2,

    // The split buttons share their row with the whole-army buttons. The
    // army icons start just below its top; a stack's count and move button
    // go with its icon.
    kSwapHDArmyButtonsY = 118,
    kSwapTallArmyButtonsY = kSwapHDArmyButtonsY + kSwapTallArmyShift,
    kSwapHDArmyY = kSwapHDArmyButtonsY + 2,
    kSwapTallArmyY = kSwapTallArmyButtonsY + 2,
    kSwapHDLeftArmyX = 68,
    kSwapHDRightArmyX = 486,
    kSwapHDCountOffsetX = 2,
    kSwapHDCountOffsetY = 21,
    kSwapHDMoveButtonOffsetX = -3,
    kSwapHDMoveButtonOffsetY = SMALL_STACK_ICON_SIZE + 1,

    // The two rows of three buttons between the heroes: to the right,
    // exchange, to the left.
    kSwapHDCentreX = 325,
    kSwapTallCentreX = kSwapHDCentreX + kSwapTallColumnShift,
    kSwapHDExchangeOffsetX = 52,
    kSwapHDGiveLeftOffsetX = 100,
    kSwapHDArtifactButtonsY = 154,
    kSwapTallArtifactButtonsY = 205,

    // The backpacks' icons and arrows, the buttons that open the backpack
    // windows, and the buttons beside the status line.
    kSwapHDBackpackY = 515,
    kSwapTallBackpackY = kSwapHDBackpackY + kSwapTallLowerShift,
    kSwapHDBackpackButtonY = 524,
    kSwapTallBackpackButtonY = kSwapHDBackpackButtonY + kSwapTallExtraHeight,
    kSwapHDBottomY = 567,
    kSwapTallBottomY = kSwapHDBottomY + kSwapTallExtraHeight
};

// The first frame of each face of the HD edition's buttons; the pressed one
// follows it. The artifact buttons have a face for the doll alone (Ctrl) and
// one for the backpack alone (Shift), the move buttons a second face for any
// modifier.
enum ESwapButtonFace {
    kSwapFacePlain = 0,
    kSwapFaceDoll = 3,
    kSwapFaceBackpack = 6,
    kSwapFaceMoveModified = 3
};

// Each hero has a panel. The center holds their shared primary skill
// icons, the direction of trade and the chat transcript.
// The high-resolution layout frames the exchange screen and keeps what
// was under it.
TSwapWindow::TSwapWindow(hero* heroes[])
    : heroWindow(gScreen.originX,
                 gScreen.originY - (HasTallLayout() ? kSwapTallRaise : 0),
                 LAYOUT_WIDTH,
                 LAYOUT_HEIGHT + (HasTallLayout() ? kSwapTallExtraHeight : 0),
                 gScreen.highResolutionLayout ? SAVEBACK | FRAMED | DROP_SHADOW
                                              : BACKDROP)
{
    const bool hd = HasHDControls();
    const bool tall = HasTallLayout();
    Widgets.reserve(hd ? 160 : 125);

    const char* backgroundName =
        (gpGame->iGameType == GAME_TYPE_SOD || Era::expandedEquipment()) ? "trade2.pcx" : "trade.pcx";
    if (hd)
        backgroundName = tall ? "trade626.pcx" : "trade3.pcx";
    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, backgroundName, widget::BITMAP_BORDER));

    // In HD's windows the chat ends above the backpack buttons.
    m_chatText = new textWidget(
        325, 250, 148, hd ? (tall ? 300 : 272) : 306, NULL, "smalfont.fnt",
        font::CHAT, kSwapChatText, font::BOTTOM_JUSTIFIED);
    // The HD status line leaves room for the close buttons at its ends.
    const i32 statusX = hd ? 72 : 4;
    const i32 statusWidth = hd ? 588 : 724;
    const char* statusBar = hd ? "HD_TStat.pcx" : "TStatBar.pcx";
    // The bottom row and the trade arrows of the tall window sit lower.
    const i32 statusY = tall ? kSwapTallStatusY : kSwapStatusY;
    const i32 arrowY = tall ? kSwapTallTradeArrowY : kSwapTradeArrowY;
    m_chatEdit = new CSwapManagerChatEdit(
        statusX, statusY, statusWidth, STATUS_BAR_HEIGHT, CHAT_LINE_LIMIT, "", "smalfont.fnt",
        font::WHITE, font::LEFT_JUSTIFIED, statusBar,
        0, kSwapChatEdit, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);

    if (gbRemoteOn && g_swapManager->m_humanPlayerTrade) {
        m_leftArrow = new bitmapBorder(
            kSwapTradeArrowX, arrowY, kSwapTradeArrowWidth, kSwapTradeArrowHeight,
            kSwapDecoration, "trarrowl.pcx", widget::BITMAP_BORDER);
        m_rightArrow = new bitmapBorder(
            kSwapTradeArrowX, arrowY, kSwapTradeArrowWidth, kSwapTradeArrowHeight,
            kSwapDecoration, "trarrowr.pcx", widget::BITMAP_BORDER);
        Widgets.push_back(m_leftArrow);
        Widgets.push_back(m_rightArrow);
        m_receiveButton = new button(
            351, tall ? 241 : 189, 98, 48, kSwapReceiveFromAlly,
            "trrecb.def");
        UpdateArrows();
    } else {
        if (heroes[1]->playerOwner != gpGame->GetLocalPlayerGamePos()) {
            Widgets.push_back(new bitmapBorder(
                kSwapTradeArrowX, arrowY, kSwapTradeArrowWidth, kSwapTradeArrowHeight,
                kSwapDecoration, "trarrowr.pcx", widget::BITMAP_BORDER));
        }
        m_leftArrow = NULL;
        m_rightArrow = NULL;
        m_receiveButton = NULL;
    }

    Widgets.push_back(m_chatText);

    // The HD layout stacks smaller primary skill icons more closely.
    for (i32 primary = 0; primary < kNumPrimarySkills; ++primary) {
        if (hd)
            Widgets.push_back(new iconWidget(
                kSwapHDPrimaryIconX, kSwapHDPrimaryIconY + kSwapHDPrimaryPitch * primary,
                kSwapHDPrimaryIconSize, kSwapHDPrimaryIconSize,
                kSwapRolloverPrimaryIcon0 + primary, "pskil21.def", primary));
        else
            Widgets.push_back(new iconWidget(
                384, 17 + kSwapIconPitch * primary, SMALL_PRIMARY_ICON_SIZE,
                SMALL_PRIMARY_ICON_SIZE, kSwapRolloverPrimaryIcon0 + primary,
                "pskil32.def", ePriSkillAttack + primary));
    }

    Widgets.push_back(new iconWidget(
        67, 45, SMALL_SPECIALTY_ICON_SIZE, SMALL_SPECIALTY_ICON_SIZE,
        kSwapRolloverSpecialtyLeft, "un32.def"));
    Widgets.push_back(new iconWidget(
        103, 45, SMALL_PRIMARY_ICON_SIZE, SMALL_PRIMARY_ICON_SIZE,
        kSwapRolloverExperienceLeft, "pskil32.def", PRIMARY_ICON_EXPERIENCE));
    Widgets.push_back(new iconWidget(
        139, 45, SMALL_PRIMARY_ICON_SIZE, SMALL_PRIMARY_ICON_SIZE,
        kSwapRolloverSpellPointsLeft, "pskil32.def", PRIMARY_ICON_MANA));
    Widgets.push_back(new iconWidget(
        176, 45, SMALL_MORALE_LUCK_WIDTH, SMALL_MORALE_LUCK_HEIGHT,
        kSwapRolloverMoraleLeft, "imrl30.def"));
    Widgets.push_back(new iconWidget(
        212, 45, SMALL_MORALE_LUCK_WIDTH, SMALL_MORALE_LUCK_HEIGHT,
        kSwapRolloverLuckLeft, "ilck30.def"));

    Widgets.push_back(new textWidget(
        330, 27, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverLeftPrimary0, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        330, 63, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverLeftPrimary1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        330, 99, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverLeftPrimary2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        330, 135, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverLeftPrimary3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        44, 17, 200, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapLeftHeroName, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        103, 63, 32, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapLeftExperience, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        139, 63, 32, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapLeftSpellPoints, font::CENTER_JUSTIFIED));

    Widgets.push_back(new button(
        10, 44, 52, 36, kSwapLeftQuestLog,
        "hsbtns4.def"));
    if (hd)
        Widgets.push_back(new button(
            kSwapHDLeftButtonX, kSwapHDArmyButtonsY, kSwapHDSplitWidth, kSwapHDSplitHeight,
            kSwapSplitLeft, "SwSpl.def"));
    else
        Widgets.push_back(new button(10, kSwapSplitY, kSwapSplitWidth, kSwapSplitHeight,
                                     kSwapSplitLeft, "tsbtns.def"));
    Widgets.push_back(new button(
        46, 515, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT, kSwapLeftBackpackLeft,
        "hsbtns3.def"));
    Widgets.push_back(new button(
        299, 515, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT, kSwapLeftBackpackRight,
        "hsbtns5.def"));

    Widgets.push_back(new iconWidget(
        558, 45, SMALL_SPECIALTY_ICON_SIZE, SMALL_SPECIALTY_ICON_SIZE,
        kSwapRolloverSpecialtyRight, "un32.def"));
    Widgets.push_back(new iconWidget(
        593, 45, SMALL_PRIMARY_ICON_SIZE, SMALL_PRIMARY_ICON_SIZE,
        kSwapRolloverExperienceRight, "pskil32.def", PRIMARY_ICON_EXPERIENCE));
    Widgets.push_back(new iconWidget(
        629, 45, SMALL_PRIMARY_ICON_SIZE, SMALL_PRIMARY_ICON_SIZE,
        kSwapRolloverSpellPointsRight, "pskil32.def", PRIMARY_ICON_MANA));
    Widgets.push_back(new iconWidget(
        666, 45, SMALL_MORALE_LUCK_WIDTH, SMALL_MORALE_LUCK_HEIGHT,
        kSwapRolloverMoraleRight, "imrl30.def"));
    Widgets.push_back(new iconWidget(
        702, 45, SMALL_MORALE_LUCK_WIDTH, SMALL_MORALE_LUCK_HEIGHT,
        kSwapRolloverLuckRight, "ilck30.def"));

    Widgets.push_back(new textWidget(
        424, 26, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverRightPrimary0, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        424, 62, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverRightPrimary1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        424, 98, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverRightPrimary2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        424, 134, 46, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRolloverRightPrimary3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        555, 17, 200, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRightHeroName, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        593, 63, 32, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRightExperience, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        629, 63, 32, 20, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapRightSpellPoints, font::CENTER_JUSTIFIED));

    Widgets.push_back(new button(
        740, 44, 52, 36, kSwapRightQuestLog,
        "hsbtns4.def"));
    if (hd)
        Widgets.push_back(new button(
            kSwapHDRightButtonX, kSwapHDArmyButtonsY, kSwapHDSplitWidth, kSwapHDSplitHeight,
            kSwapSplitRight, "SwSpl.def"));
    else
        Widgets.push_back(new button(740, kSwapSplitY, kSwapSplitWidth, kSwapSplitHeight,
                                     kSwapSplitRight, "tsbtns.def"));
    Widgets.push_back(new button(
        477, 515, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT, kSwapRightBackpackLeft,
        "hsbtns3.def"));
    Widgets.push_back(new button(
        730, 515, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT, kSwapRightBackpackRight,
        "hsbtns5.def"));

    Widgets.push_back(new bitmapBorder(
        257, 13, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
        kSwapRolloverHeroLeft, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        485, 13, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
        kSwapRolloverHeroRight, NULL, widget::BITMAP_BORDER));

    // Each row has seven 32-pixel icons at a 36-pixel pitch. The count
    // starts one pixel to the right and 22 pixels below its icon.
    Widgets.push_back(new iconWidget(
        69, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverLeftArmy0, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        105, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverLeftArmy1, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        141, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverLeftArmy2, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        177, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverLeftArmy3, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        213, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverLeftArmy4, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        249, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverLeftArmy5, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        285, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverLeftArmy6, "cprsmall.def"));

    Widgets.push_back(new textWidget(
        70, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount0, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        106, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount1, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        142, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount2, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        178, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount3, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        214, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount4, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        250, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount5, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        286, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverLeftArmyCount6, font::RIGHT_JUSTIFIED));

    Widgets.push_back(new iconWidget(
        487, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverRightArmy0, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        523, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverRightArmy1, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        559, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverRightArmy2, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        595, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverRightArmy3, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        631, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverRightArmy4, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        667, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverRightArmy5, "cprsmall.def"));
    Widgets.push_back(new iconWidget(
        703, 131, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
        kSwapRolloverRightArmy6, "cprsmall.def"));

    Widgets.push_back(new textWidget(
        488, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount0, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        524, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount1, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        560, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount2, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        596, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount3, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        632, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount4, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        668, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount5, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        704, 153, 29, 20, NULL, "tiny.fnt",
        font::PRIMARY, kSwapRolloverRightArmyCount6, font::RIGHT_JUSTIFIED));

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
        174, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotHead, "artifact.def"));
    Widgets.push_back(new iconWidget(
        233, 392, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotShoulders, "artifact.def"));
    Widgets.push_back(new iconWidget(
        174, 230, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotNeck, "artifact.def"));
    Widgets.push_back(new iconWidget(
        48, 219, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotRightHand, "artifact.def"));
    Widgets.push_back(new iconWidget(
        227, 334, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotLeftHand, "artifact.def"));
    Widgets.push_back(new iconWidget(
        174, 281, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotTorso, "artifact.def"));
    Widgets.push_back(new iconWidget(
        96, 219, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotRightRing, "artifact.def"));
    Widgets.push_back(new iconWidget(
        275, 334, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotLeftRing, "artifact.def"));
    Widgets.push_back(new iconWidget(
        180, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotFeet, "artifact.def"));
    Widgets.push_back(new iconWidget(
        48, 293, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotMisc1, "artifact.def"));
    Widgets.push_back(new iconWidget(
        64, 343, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotMisc2, "artifact.def"));
    Widgets.push_back(new iconWidget(
        80, 394, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotMisc3, "artifact.def"));
    Widgets.push_back(new iconWidget(
        96, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotMisc4, "artifact.def"));
    Widgets.push_back(new iconWidget(
        229, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotWarMachine1, "artifact.def"));
    Widgets.push_back(new iconWidget(
        275, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotWarMachine2, "artifact.def"));
    Widgets.push_back(new iconWidget(
        275, 226, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotWarMachine3, "artifact.def"));
    Widgets.push_back(new iconWidget(
        275, 272, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotWarMachine4, "artifact.def"));
    Widgets.push_back(new iconWidget(
        275, 461, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapLeftArtifactUnderlay0 + eArtifactSlotSpellbook, "artifact.def"));
    if (gpGame->iGameType == GAME_TYPE_SOD || Era::expandedEquipment())
        Widgets.push_back(new iconWidget(
            46, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
            kSwapLeftArtifactUnderlay0 + eArtifactSlotMisc5, "artifact.def"));

    Widgets.push_back(new iconWidget(
        606, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotHead, "artifact.def"));
    Widgets.push_back(new iconWidget(
        665, 392, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotShoulders, "artifact.def"));
    Widgets.push_back(new iconWidget(
        606, 230, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotNeck, "artifact.def"));
    Widgets.push_back(new iconWidget(
        480, 219, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotRightHand, "artifact.def"));
    Widgets.push_back(new iconWidget(
        659, 334, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotLeftHand, "artifact.def"));
    Widgets.push_back(new iconWidget(
        606, 281, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotTorso, "artifact.def"));
    Widgets.push_back(new iconWidget(
        528, 219, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotRightRing, "artifact.def"));
    Widgets.push_back(new iconWidget(
        707, 334, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotLeftRing, "artifact.def"));
    Widgets.push_back(new iconWidget(
        612, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotFeet, "artifact.def"));
    Widgets.push_back(new iconWidget(
        480, 293, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotMisc1, "artifact.def"));
    Widgets.push_back(new iconWidget(
        496, 343, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotMisc2, "artifact.def"));
    Widgets.push_back(new iconWidget(
        512, 394, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotMisc3, "artifact.def"));
    Widgets.push_back(new iconWidget(
        528, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotMisc4, "artifact.def"));
    Widgets.push_back(new iconWidget(
        661, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotWarMachine1, "artifact.def"));
    Widgets.push_back(new iconWidget(
        707, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotWarMachine2, "artifact.def"));
    Widgets.push_back(new iconWidget(
        707, 226, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotWarMachine3, "artifact.def"));
    Widgets.push_back(new iconWidget(
        707, 272, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotWarMachine4, "artifact.def"));
    Widgets.push_back(new iconWidget(
        707, 461, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRightArtifactUnderlay0 + eArtifactSlotSpellbook, "artifact.def"));
    if (gpGame->iGameType == GAME_TYPE_SOD || Era::expandedEquipment())
        Widgets.push_back(new iconWidget(
            478, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
            kSwapRightArtifactUnderlay0 + eArtifactSlotMisc5, "artifact.def"));

    // Repeat the positions for the clickable layer above the underlays.
    Widgets.push_back(new iconWidget(
        174, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact0, "artifact.def"));
    Widgets.push_back(new iconWidget(
        233, 392, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact1, "artifact.def"));
    Widgets.push_back(new iconWidget(
        174, 230, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact2, "artifact.def"));
    Widgets.push_back(new iconWidget(
        48, 219, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact3, "artifact.def"));
    Widgets.push_back(new iconWidget(
        227, 334, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact4, "artifact.def"));
    Widgets.push_back(new iconWidget(
        174, 281, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact5, "artifact.def"));
    Widgets.push_back(new iconWidget(
        96, 219, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact6, "artifact.def"));
    Widgets.push_back(new iconWidget(
        275, 334, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact7, "artifact.def"));
    Widgets.push_back(new iconWidget(
        180, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact8, "artifact.def"));
    Widgets.push_back(new iconWidget(
        48, 293, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact9, "artifact.def"));
    Widgets.push_back(new iconWidget(
        64, 343, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact10, "artifact.def"));
    Widgets.push_back(new iconWidget(
        80, 394, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact11, "artifact.def"));
    Widgets.push_back(new iconWidget(
        96, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact12, "artifact.def"));
    Widgets.push_back(new iconWidget(
        229, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact13, "artifact.def"));
    Widgets.push_back(new iconWidget(
        275, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact14, "artifact.def"));
    Widgets.push_back(new iconWidget(
        275, 226, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact15, "artifact.def"));
    Widgets.push_back(new iconWidget(
        275, 272, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact16, "artifact.def"));
    Widgets.push_back(new iconWidget(
        275, 461, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact17, "artifact.def"));
    if (gpGame->iGameType == GAME_TYPE_SOD || Era::expandedEquipment())
        Widgets.push_back(new iconWidget(
            46, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftArtifact18, "artifact.def"));

    Widgets.push_back(new iconWidget(
        606, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact0, "artifact.def"));
    Widgets.push_back(new iconWidget(
        665, 392, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact1, "artifact.def"));
    Widgets.push_back(new iconWidget(
        606, 230, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact2, "artifact.def"));
    Widgets.push_back(new iconWidget(
        480, 219, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact3, "artifact.def"));
    Widgets.push_back(new iconWidget(
        659, 334, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact4, "artifact.def"));
    Widgets.push_back(new iconWidget(
        606, 281, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact5, "artifact.def"));
    Widgets.push_back(new iconWidget(
        528, 219, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact6, "artifact.def"));
    Widgets.push_back(new iconWidget(
        707, 334, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact7, "artifact.def"));
    Widgets.push_back(new iconWidget(
        612, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact8, "artifact.def"));
    Widgets.push_back(new iconWidget(
        480, 293, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact9, "artifact.def"));
    Widgets.push_back(new iconWidget(
        496, 343, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact10, "artifact.def"));
    Widgets.push_back(new iconWidget(
        512, 394, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact11, "artifact.def"));
    Widgets.push_back(new iconWidget(
        528, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact12, "artifact.def"));
    Widgets.push_back(new iconWidget(
        661, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact13, "artifact.def"));
    Widgets.push_back(new iconWidget(
        707, 180, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact14, "artifact.def"));
    Widgets.push_back(new iconWidget(
        707, 226, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact15, "artifact.def"));
    for (i32 side = 0; Era::countsMachines() && side < 2; ++side) {
        i32 labelX = 432 * side;
        if (tall)
            labelX += side ? kSwapTallRightDollShift : kSwapTallLeftDollShift;
        const i32 labelY = tall ? i32(kSwapTallLowerShift) : 0;
        Widgets.push_back(Era::machineLabel(229 + labelX, 180 + labelY, side, Era::BallistaMachine));
        Widgets.push_back(Era::machineLabel(275 + labelX, 180 + labelY, side, Era::CartMachine));
        Widgets.push_back(Era::machineLabel(275 + labelX, 226 + labelY, side, Era::TentMachine));
    }
    Widgets.push_back(new iconWidget(
        707, 272, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact16, "artifact.def"));
    Widgets.push_back(new iconWidget(
        707, 461, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightArtifact17, "artifact.def"));
    if (gpGame->iGameType == GAME_TYPE_SOD || Era::expandedEquipment())
        Widgets.push_back(new iconWidget(
            478, 445, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
            kSwapRolloverRightArtifact18, "artifact.def"));

    Widgets.push_back(new iconWidget(
        68, 515, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftBackpack0, "artifact.def"));
    Widgets.push_back(new iconWidget(
        114, 515, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftBackpack1, "artifact.def"));
    Widgets.push_back(new iconWidget(
        160, 515, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftBackpack2, "artifact.def"));
    Widgets.push_back(new iconWidget(
        206, 515, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftBackpack3, "artifact.def"));
    Widgets.push_back(new iconWidget(
        252, 515, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverLeftBackpack4, "artifact.def"));
    Widgets.push_back(new iconWidget(
        500, 515, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightBackpack0, "artifact.def"));
    Widgets.push_back(new iconWidget(
        546, 515, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightBackpack1, "artifact.def"));
    Widgets.push_back(new iconWidget(
        592, 515, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightBackpack2, "artifact.def"));
    Widgets.push_back(new iconWidget(
        638, 515, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightBackpack3, "artifact.def"));
    Widgets.push_back(new iconWidget(
        684, 515, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        kSwapRolloverRightBackpack4, "artifact.def"));

    const char* skillArt = Era::skillSheet("secsk32.def");
    Widgets.push_back(new iconWidget(
        30, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverLeftSkill0, skillArt));
    Widgets.push_back(new iconWidget(
        66, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverLeftSkill1, skillArt));
    Widgets.push_back(new iconWidget(
        102, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverLeftSkill2, skillArt));
    Widgets.push_back(new iconWidget(
        138, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverLeftSkill3, skillArt));
    Widgets.push_back(new iconWidget(
        174, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverLeftSkill4, skillArt));
    Widgets.push_back(new iconWidget(
        210, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverLeftSkill5, skillArt));
    Widgets.push_back(new iconWidget(
        246, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverLeftSkill6, skillArt));
    Widgets.push_back(new iconWidget(
        282, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverLeftSkill7, skillArt));
    Widgets.push_back(new iconWidget(
        484, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverRightSkill0, skillArt));
    Widgets.push_back(new iconWidget(
        520, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverRightSkill1, skillArt));
    Widgets.push_back(new iconWidget(
        556, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverRightSkill2, skillArt));
    Widgets.push_back(new iconWidget(
        592, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverRightSkill3, skillArt));
    Widgets.push_back(new iconWidget(
        628, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverRightSkill4, skillArt));
    Widgets.push_back(new iconWidget(
        664, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverRightSkill5, skillArt));
    Widgets.push_back(new iconWidget(
        700, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverRightSkill6, skillArt));
    Widgets.push_back(new iconWidget(
        736, 87, SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
        kSwapRolloverRightSkill7, skillArt));

    Widgets.push_back(new bitmapBorder(
        statusX, statusY, statusWidth, STATUS_BAR_HEIGHT, kSwapStatusBar, statusBar,
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        statusX, statusY, statusWidth, STATUS_BAR_HEIGHT, NULL, "smalfont.fnt",
        font::PRIMARY, kSwapStatusText, font::CENTER_JUSTIFIED));
    Widgets.push_back(new button(
        732, 567, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, kSwapTradeRequestDone,
        "iOkay.def", button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ENTER));

    Widgets.push_back(m_chatEdit);
    if (m_receiveButton)
        Widgets.push_back(m_receiveButton);

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
    if (hd)
        ArrangeHDLayout(heroes, tall);
}

bool TSwapWindow::HasHDControls()
{
    return gHDOptions.active && HDSwapWindowExtensions(gScreen.height) != HD_SWAP_ORIGINAL;
}

bool TSwapWindow::HasTallLayout()
{
    return HasHDControls() && gScreen.highResolutionLayout
        && HDSwapWindowExtensions(gScreen.height) == HD_SWAP_TALL;
}

static button* NewHDButton(i32 x, i32 y, i32 id, const char* image,
                           i32 hotkey = KEYCODE_NONE)
{
    button* control = new button(x, y, 0, 0, id, image,
                                 button::eButtonNormal,
                                 button::eButtonSelected, false, hotkey);
    control->FitToImage();
    return control;
}

// The HD edition's exchange window (trade3.pcx). The armies sit higher
// with a move button under each slot; between them the whole-army
// buttons (give right, exchange, give left) and below those the
// artifact buttons; backpack buttons under the dolls; a shorter status
// line between the two close buttons:
//
//   [quest] name [portrait] att  def  [portrait] name  [quest]
//   skills .......  ..  spd .. pow .. knw ..   skills .......
//   [split] army x7         [>>] [<>] [<<]      army x7 [split]
//           move x7         [>>] [<>] [<<]      move x7
//      doll                 chat                   doll
//      < backpack >    [bag]       [bag]      < backpack >
//   [<close]       status line          [close>] [ok]
//
// The tall window (trade626.pcx, 626 rows) spreads the rows apart: the
// artifact buttons go below the move buttons, and the dolls, backpacks
// and the bottom row move down by 25 pixels.
void TSwapWindow::ArrangeHDLayout(hero* heroes[], bool tall)
{
    struct TPlace {
        i32 id;
        i16 x;
        i16 y;
        i16 tallX;
        i16 tallY;
        // Given only for a widget whose width changes.
        i16 width;
    };
    static const TPlace places[] = {
        { kSwapRolloverSpecialtyLeft, 67, kSwapHDStatIconY, 67, kSwapTallStatIconY },
        { kSwapRolloverExperienceLeft, 103, kSwapHDStatIconY, 103, kSwapTallStatIconY },
        { kSwapRolloverSpellPointsLeft, 139, kSwapHDStatIconY, 139, kSwapTallStatIconY },
        { kSwapRolloverMoraleLeft, 176, kSwapHDStatIconY, 176, kSwapTallStatIconY },
        { kSwapRolloverLuckLeft, 212, kSwapHDStatIconY, 212, kSwapTallStatIconY },
        { kSwapRolloverSpecialtyRight, 557, kSwapHDStatIconY, 557, kSwapTallStatIconY },
        { kSwapRolloverExperienceRight, 593, kSwapHDStatIconY, 593, kSwapTallStatIconY },
        { kSwapRolloverSpellPointsRight, 629, kSwapHDStatIconY, 629, kSwapTallStatIconY },
        { kSwapRolloverMoraleRight, 666, kSwapHDStatIconY, 666, kSwapTallStatIconY },
        { kSwapRolloverLuckRight, 702, kSwapHDStatIconY, 702, kSwapTallStatIconY },
        { kSwapLeftExperience, 103, kSwapHDStatValueY, 103, kSwapTallStatValueY },
        { kSwapLeftSpellPoints, 139, kSwapHDStatValueY, 139, kSwapTallStatValueY },
        { kSwapRightExperience, 593, kSwapHDStatValueY, 593, kSwapTallStatValueY },
        { kSwapRightSpellPoints, 629, kSwapHDStatValueY, 629, kSwapTallStatValueY },
        { kSwapLeftHeroName, 25, kSwapHDNameY, 25, kSwapTallNameY, kSwapHDNameWidth },
        { kSwapRightHeroName, 551, kSwapHDNameY, 551, kSwapTallNameY, kSwapHDNameWidth },
        { kSwapLeftQuestLog, kSwapHDLeftButtonX, kSwapHDQuestLogY,
          kSwapHDLeftButtonX, kSwapTallQuestLogY },
        { kSwapRightQuestLog, kSwapHDRightButtonX, kSwapHDQuestLogY,
          kSwapTallRightButtonX, kSwapTallQuestLogY },
        { kSwapSplitLeft, kSwapHDLeftButtonX, kSwapHDArmyButtonsY,
          kSwapHDLeftButtonX, kSwapTallArmyButtonsY },
        { kSwapSplitRight, kSwapHDRightButtonX, kSwapHDArmyButtonsY,
          kSwapTallRightButtonX, kSwapTallArmyButtonsY },
        { kSwapRolloverHeroLeft, 257, kSwapHDPortraitY, 257, kSwapTallPortraitY },
        { kSwapRolloverHeroRight, 485, kSwapHDPortraitY,
          485 + kSwapTallColumnShift, kSwapTallPortraitY },
        { kSwapLeftBackpackLeft, 46, kSwapHDBackpackY, 43, kSwapTallBackpackY },
        { kSwapLeftBackpackRight, 299, kSwapHDBackpackY, 298, kSwapTallBackpackY },
        { kSwapRightBackpackLeft, 477, kSwapHDBackpackY, 481, kSwapTallBackpackY },
        { kSwapRightBackpackRight, 730, kSwapHDBackpackY, 736, kSwapTallBackpackY },
        { kSwapTradeRequestDone, 733, kSwapHDBottomY, 733, kSwapTallBottomY }
    };
    const size_t firstNew = Widgets.size();
    i32 i;
    for (i = 0; i < i32(sizeof(places) / sizeof(places[0])); ++i) {
        widget* placed = GetWidget(places[i].id);
        if (!placed)
            continue;
        placed->x = tall ? places[i].tallX : places[i].x;
        placed->y = tall ? places[i].tallY : places[i].y;
        if (places[i].width)
            placed->width = places[i].width;
    }
    for (i = 0; i < kNumPrimarySkills; ++i) {
        widget* icon = GetWidget(kSwapRolloverPrimaryIcon0 + i);
        icon->x = static_cast<i16>(tall ? kSwapTallPrimaryIconX : kSwapHDPrimaryIconX);
        icon->y = static_cast<i16>((tall ? kSwapTallPrimaryIconY : kSwapHDPrimaryIconY)
                                   + kSwapHDPrimaryPitch * i);
        widget* left = GetWidget(kSwapRolloverLeftPrimary0 + i);
        widget* right = GetWidget(kSwapRolloverRightPrimary0 + i);
        left->x = 323;
        right->x = 420;
        left->y = right->y = static_cast<i16>(
            (tall ? kSwapTallPrimaryValueY : kSwapHDPrimaryValueY) + kSwapHDPrimaryPitch * i);
        left->width = right->width = 58;
    }
    const i32 rightShift = tall ? i32(kSwapTallColumnShift) : 0;
    const i32 armyY = tall ? kSwapTallArmyY : kSwapHDArmyY;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        widget* icon = GetWidget(kSwapRolloverLeftArmy0 + i);
        icon->x = static_cast<i16>(kSwapHDLeftArmyX + kSwapIconPitch * i);
        icon->y = static_cast<i16>(armyY);
        icon = GetWidget(kSwapRolloverRightArmy0 + i);
        icon->x = static_cast<i16>(kSwapHDRightArmyX + rightShift + kSwapIconPitch * i);
        icon->y = static_cast<i16>(armyY);
        widget* count = GetWidget(kSwapRolloverLeftArmyCount0 + i);
        count->x = static_cast<i16>(
            kSwapHDLeftArmyX + kSwapHDCountOffsetX + kSwapIconPitch * i);
        count->y = static_cast<i16>(armyY + kSwapHDCountOffsetY);
        count = GetWidget(kSwapRolloverRightArmyCount0 + i);
        count->x = static_cast<i16>(
            kSwapHDRightArmyX + kSwapHDCountOffsetX + rightShift + kSwapIconPitch * i);
        count->y = static_cast<i16>(armyY + kSwapHDCountOffsetY);
        Widgets.push_back(NewHDButton(
            kSwapHDLeftArmyX + kSwapHDMoveButtonOffsetX + kSwapIconPitch * i,
            armyY + kSwapHDMoveButtonOffsetY, kSwapMoveLeftStack0 + i, "mov1rm.def"));
        Widgets.push_back(NewHDButton(
            kSwapHDRightArmyX + kSwapHDMoveButtonOffsetX + rightShift + kSwapIconPitch * i,
            armyY + kSwapHDMoveButtonOffsetY, kSwapMoveRightStack0 + i, "mov1lm.def"));
    }
    for (i = 0; i < kNumSecSkillsPerHero; ++i) {
        widget* skill = GetWidget(kSwapRolloverLeftSkill0 + i);
        skill->x = static_cast<i16>(31 + kSwapIconPitch * i);
        skill->y = static_cast<i16>(tall ? kSwapTallSkillY : kSwapHDSkillY);
        skill = GetWidget(kSwapRolloverRightSkill0 + i);
        skill->x = static_cast<i16>(485 + rightShift + kSwapIconPitch * i);
        skill->y = static_cast<i16>(tall ? kSwapTallSkillY : kSwapHDSkillY);
    }
    // The dolls and the backpacks of the tall window.
    const i32 backpackPlaces =
        kSwapRolloverLeftBackpack4 - kSwapRolloverLeftBackpack0 + 1;
    if (tall) {
        for (i = 0; i < kNumArtifactSlots; ++i) {
            // The left hero's two sets come first.
            const i32 leftSets = 2;
            const i32 ids[] = {
                kSwapRolloverLeftArtifact0, kSwapLeftArtifactUnderlay0,
                kSwapRolloverRightArtifact0, kSwapRightArtifactUnderlay0
            };
            for (i32 set = 0; set < i32(sizeof(ids) / sizeof(ids[0])); ++set) {
                widget* slot = GetWidget(ids[set] + i);
                if (!slot)
                    continue;
                slot->x = static_cast<i16>(
                    slot->x + (set < leftSets ? kSwapTallLeftDollShift
                                              : kSwapTallRightDollShift));
                slot->y = static_cast<i16>(slot->y + kSwapTallLowerShift);
            }
        }
        for (i = 0; i < 2 * backpackPlaces; ++i) {
            widget* place = GetWidget(kSwapRolloverLeftBackpack0 + i);
            if (i >= backpackPlaces)
                place->x = static_cast<i16>(place->x + kSwapTallRightBackpackShift);
            place->y = static_cast<i16>(place->y + kSwapTallLowerShift);
        }
    }

    const i32 centreX = tall ? kSwapTallCentreX : kSwapHDCentreX;
    const i32 armyButtonsY = tall ? kSwapTallArmyButtonsY : kSwapHDArmyButtonsY;
    const i32 artifactButtonsY =
        tall ? kSwapTallArtifactButtonsY : kSwapHDArtifactButtonsY;
    Widgets.push_back(NewHDButton(centreX, armyButtonsY, kSwapGiveArmyRight,
                                  "SwCMR.def"));
    Widgets.push_back(NewHDButton(centreX + kSwapHDExchangeOffsetX, armyButtonsY,
                                  kSwapExchangeArmies, "SwXCh.def", KEYCODE_F10));
    Widgets.push_back(NewHDButton(centreX + kSwapHDGiveLeftOffsetX, armyButtonsY,
                                  kSwapGiveArmyLeft, "SwCML.def"));
    Widgets.push_back(NewHDButton(centreX, artifactButtonsY,
                                  kSwapGiveArtifactsRight, "SwAMR_M.def"));
    Widgets.push_back(NewHDButton(centreX + kSwapHDExchangeOffsetX, artifactButtonsY,
                                  kSwapExchangeArtifacts, "SwXCh.def", KEYCODE_F11));
    Widgets.push_back(NewHDButton(centreX + kSwapHDGiveLeftOffsetX, artifactButtonsY,
                                  kSwapGiveArtifactsLeft, "SwAML_M.def"));
    Widgets.push_back(NewHDButton(
        tall ? 324 : 322, tall ? kSwapTallBackpackButtonY : kSwapHDBackpackButtonY,
        kSwapLeftBackpackButton, "bckpck.def"));
    Widgets.push_back(NewHDButton(
        424, tall ? kSwapTallBackpackButtonY : kSwapHDBackpackButtonY,
        kSwapRightBackpackButton, "bckpck.def"));
    const i32 bottomY = tall ? kSwapTallBottomY : kSwapHDBottomY;
    Widgets.push_back(NewHDButton(666, bottomY, kSwapCloseSelectRight, "SwFR.def",
                                  KEYCODE_RIGHT));
    button* closeLeft = NewHDButton(4, bottomY, kSwapCloseSelectLeft, "SwFL.def",
                                    KEYCODE_LEFT);
    closeLeft->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(closeLeft);
    for (size_t added = firstNew; added < Widgets.size(); ++added)
        AddWidget(Widgets[added], APPEND_PRIORITY);

    // Without a network trade between two humans, the local player gives
    // from the left. The right hero's artifacts can also be given back in
    // a hotseat game between humans.
    if (m_leftArrow) {
        UpdateArrows();
        return;
    }
    const i32 local = gpGame->GetLocalPlayerGamePos();
    const bool hotseatHuman = iMPNetProtocol == MP_HOTSEAT
        && gpGame->IsHuman(heroes[kSwapSelectRight]->playerOwner);
    if (heroes[kSwapSelectRight]->playerOwner != local) {
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
            SetHDButtonEnabled(kSwapMoveRightStack0 + i, false);
        SetHDButtonEnabled(kSwapGiveArmyLeft, false);
        if (!hotseatHuman) {
            SetHDButtonEnabled(kSwapGiveArtifactsLeft, false);
            SetHDButtonEnabled(kSwapRightBackpackButton, false);
        }
    }
    if (heroes[kSwapSelectLeft]->playerOwner != heroes[kSwapSelectRight]->playerOwner) {
        SetHDButtonEnabled(kSwapCloseSelectRight, false);
        SetHDButtonEnabled(kSwapExchangeArmies, false);
        if (!hotseatHuman)
            SetHDButtonEnabled(kSwapExchangeArtifacts, false);
    }
}

void TSwapWindow::SetHDButtonEnabled(i32 id, bool enable)
{
    widget* control = GetWidget(id);
    if (control)
        control->enable(enable);
}

// In a network trade between two humans only the giving side's buttons
// work.
void TSwapWindow::EnableGiveButtons(i32 side, bool enable)
{
    const i32 first =
        side == kSwapSelectLeft ? kSwapMoveLeftStack0 : kSwapMoveRightStack0;
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        SetHDButtonEnabled(first + i, enable);
    SetHDButtonEnabled(side == kSwapSelectLeft ? kSwapGiveArmyRight : kSwapGiveArmyLeft,
                       enable);
    SetHDButtonEnabled(side == kSwapSelectLeft ? kSwapGiveArtifactsRight
                                               : kSwapGiveArtifactsLeft, enable);
    SetHDButtonEnabled(side == kSwapSelectLeft ? kSwapLeftBackpackButton
                                               : kSwapRightBackpackButton, enable);
}

void TSwapWindow::ShowButtonFace(i32 id, i32 face)
{
    button* control = static_cast<button*>(GetWidget(id));
    if (!control)
        return;
    control->SetFrames(face, face + 1);
    control->send_message(widget::WIDGET_DRAW, 0);
    control->force_update();
}

// Shift alone shows the backpack face of the artifact buttons, Ctrl alone
// the doll face, and any modifier the move buttons' second face. Only the
// buttons are drawn: the status line stays.
void TSwapWindow::ShowModifierFaces(i32 qualifier)
{
    const bool shift = (qualifier & MESSAGE_MODIFIER_SHIFT) != 0;
    const bool ctrl = (qualifier & MESSAGE_MODIFIER_CONTROL) != 0;
    const bool any = shift || ctrl || (qualifier & MESSAGE_MODIFIER_ALT) != 0;
    const i32 face = shift == ctrl ? kSwapFacePlain
                                   : shift ? kSwapFaceBackpack : kSwapFaceDoll;
    ShowButtonFace(kSwapGiveArtifactsRight, face);
    ShowButtonFace(kSwapGiveArtifactsLeft, face);
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        ShowButtonFace(kSwapMoveLeftStack0 + i,
                       any ? kSwapFaceMoveModified : kSwapFacePlain);
        ShowButtonFace(kSwapMoveRightStack0 + i,
                       any ? kSwapFaceMoveModified : kSwapFacePlain);
    }
}

TSwapWindow::~TSwapWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it)
        delete *it;
}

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
    if (m_leftArrow && HasHDControls()) {
        const bool leftIsLocal = g_swapManager->IsLeftHero();
        EnableGiveButtons(kSwapSelectLeft, leftIsLocal);
        EnableGiveButtons(kSwapSelectRight, !leftIsLocal);
    }
}

class CSwapMgrNetMsgHandler : public CNetMsgHandler {
public:

    CSwapMgrNetMsgHandler() { m_exitRequested = false; }

    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg)
    {
        switch (pNetMsg->m_subType)
        {
        case RS_PLAYER_DROPPED: {
            if (m_inPopup)
            {
                m_pAbortPopupMsg = pNetMsg;
                return NULL;
            }
            i32 otherPlayer = g_swapManager->GetOtherHero()->playerOwner;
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
            // The base handler takes the message: it deletes it, or keeps
            // a host change pending while a popup is open. The original
            // went on to the cleanup below, which deleted the message a
            // second time or freed the pending one.
            return CNetMsgHandler::HandleNetMsg(pNetMsg);
        }

        if (pNetMsg)
            DestroyMsg(pNetMsg);
        return NULL;
    }

    bool m_exitRequested;  // The trade ended or the other player disconnected.
};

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
    m_selectRightHero = false;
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
    msg.extra = limit(-MORALE_LUCK_LIMIT,
                      m_heroes[0]->GetMorale(NULL, false, true),
                      MORALE_LUCK_LIMIT) + MORALE_LUCK_NEUTRAL_FRAME;
    m_parent->BroadcastMessage(msg);

    msg.codeY = kSwapRolloverMoraleRight;
    msg.extra = limit(-MORALE_LUCK_LIMIT,
                      m_heroes[1]->GetMorale(NULL, false, true),
                      MORALE_LUCK_LIMIT) + MORALE_LUCK_NEUTRAL_FRAME;
    m_parent->BroadcastMessage(msg);

    msg.codeY = kSwapRolloverLuckLeft;
    msg.extra = limit(-MORALE_LUCK_LIMIT,
                      m_heroes[0]->GetLuck(NULL, false, true),
                      MORALE_LUCK_LIMIT) + MORALE_LUCK_NEUTRAL_FRAME;
    m_parent->BroadcastMessage(msg);

    msg.codeY = kSwapRolloverLuckRight;
    msg.extra = limit(-MORALE_LUCK_LIMIT,
                      m_heroes[1]->GetLuck(NULL, false, true),
                      MORALE_LUCK_LIMIT) + MORALE_LUCK_NEUTRAL_FRAME;
    m_parent->BroadcastMessage(msg);
}

// Heroes.RedrawHeroMeetingScreen refreshes both backpacks before
// updating the skills, armies and worn items.
void swapManager::RefreshMeeting(const heroWindow* top)
{
    swapManager* meeting = g_swapManager;
    if (!meeting || meeting->m_parent != top)
        return;
    meeting->UpdateBackpack(kSwapSelectLeft);
    meeting->UpdateBackpack(kSwapSelectRight);
    meeting->updateSkillCards(kSwapSelectLeft);
    meeting->updateSkillCards(kSwapSelectRight);
    meeting->Update();
    meeting->DrawSwapWin();
}

i32 swapManager::DrawSwapWin()
{
    m_parent->DrawWindow(false);
    gpWindowManager->UpdateScreen();
    return 0;
}

void swapManager::updateSkillCards(i32 side)
{
    Era::sideSkills(m_heroes[side], m_skills[side]);
    for (i32 i = 0; i < kNumSecSkillsPerHero; ++i) {
        const Era::SkillCard& card = m_skills[side][i];
        const i32 widgetId = kSwapRolloverLeftSkill0 + side * kNumSecSkillsPerHero + i;
        if (card.skill >= 0)
            m_parent->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                                       widgetId, Era::offeredFrame(card.picture()));
        m_parent->BroadcastMessage(MESSAGE_WIDGET, card.skill >= 0 ? widget::WIDGET_SET_STATUS
                                                                  : widget::WIDGET_CLEAR_STATUS,
                                   widgetId, widget::WIDGET_DRAWN);
    }
}

i32 swapManager::Open(i32 newPriority)
{
    i32 hero;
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
            reinterpret_cast<intptr_t>(
                akHeroTraits[m_heroes[hero]->portrait].m_large_portrait_name));

        language::FormatText(gText, (*GameText)[GENERAL_TEXT_HERO_NAME_LEVEL_CLASS_FORMAT],
                m_heroes[hero]->get_name(), m_heroes[hero]->Level,
                m_heroes[hero]->get_class_name());
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = kSwapLeftHeroName + hero;
        msg.extra = reinterpret_cast<intptr_t>(gText);
        m_parent->BroadcastMessage(msg);

        if (m_heroes[hero]->experience
                < hero::HERO_EXPERIENCE_ABBREVIATION_THRESHOLD)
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
        msg.extra = Era::specialtyPicture(m_heroes[hero]->id);
        m_parent->BroadcastMessage(msg);

        updateSkillCards(hero);
    }

    UpdateBackpack(0);
    UpdateBackpack(1);
    gpAdvManager->DisableButtons();
    Update();

    gpWindowManager->AddWindow(m_parent, APPEND_PRIORITY, true);
    if (Era::plugins() && !TSwapWindow::HasHDControls()) {
        // "wog native dialogs.era" (0x5AED58): Escape closes the window too.
        // The HD edition's button for the left hero has that key already.
        button* leave = static_cast<button*>(m_parent->GetWidget(DIALOG_RETURN_CLOSE));
        if (leave)
            leave->set_hotkey(KEYCODE_ESCAPE);
    }
    KBChangeMenu(gDefaultMenu);
    m_border = ResourceManager::GetBitmap816(
        "TradeSel.pcx");
    gpWindowManager->UpdateScreen();
    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);

    id = 0x100;
    priority = newPriority;
    status = STATUS_ACTIVE;
    strcpy(cMgrName,
           "swapManager");

    if (pDPlay) {
        m_previousNetMsgHandler = pDPlay->GetNetMsgHandler();
        m_netMsgHandler = new CSwapMgrNetMsgHandler;
        pDPlay->SetNetMsgHandler(m_netMsgHandler);
    }
    return 0;
}

// Always give a dragged item to the left hero when closing, even when
// the right hero supplied it. The game ignores a failed transfer.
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
    m_parent = NULL;
    if (g_swapManager == this)
        g_swapManager = NULL;
    status = STATUS_INACTIVE;
    if (pDPlay)
        pDPlay->SetNetMsgHandler(m_previousNetMsgHandler);
    if (m_netMsgHandler)
        delete m_netMsgHandler;
    gpAdvManager->SetStatus(STATUS_ACTIVE);
    gpAdvManager->EnableButtons();
    gpAdvManager->Reseed();
}

// In split mode, highlight every other slot that can take this type
// of creature. An ordinary move highlights just the selected stack.
void swapManager::DrawSelector()
{
    // The selection frames are drawn on the exchange window.
    TScreenView view(*m_parent);
    // The frames follow the army icons, which the HD layout moves. They
    // sit 4 pixels left of an icon and 2 above it, in the HD edition 3
    // and 3.
    const widget* leftArmy = m_parent->GetWidget(kSwapRolloverLeftArmy0);
    const widget* rightArmy = m_parent->GetWidget(kSwapRolloverRightArmy0);
    const i16 hdShift = TSwapWindow::HasHDControls() ? 1 : 0;
    const i16 kFrameRim = 2;
    const i16 kLeftArmyX = static_cast<i16>(leftArmy->x - kFrameRim + hdShift);
    const i16 kRightArmyX = static_cast<i16>(rightArmy->x - kFrameRim + hdShift);
    const i16 kArmyY = static_cast<i16>(leftArmy->y - hdShift);
    const i16 kSlotSize = 0x24;
    i32 x = 0;
    i32 y = 0;

    if (m_sourceHeroIndex != -1 && m_sourceArmySlot != -1) {
        if (g_divideMode)
        {
            i32 hero;
            i32 armyX;
            i32 slot;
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
                                 &view,
                                 x, y, true);
                    view.Update(x, y, kSlotSize, kSlotSize);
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
            m_border->Draw(0, 0, kSlotSize, kSlotSize, &view,
                         x, y, true);
            view.Update(x, y, kSlotSize, kSlotSize);
        }
    }
}

void swapManager::update_artifact_widget(i32 id, const type_artifact& artifact)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = id;
    if (artifact.type == eArtifactNone)
    {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    }
    else
    {
        SetArtifactIcon(*m_parent, id, artifact);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    }
    m_parent->BroadcastMessage(msg);
}

// Locks are counted by slot type. Display them on the highest-numbered
// empty slots first. When an item fits, draw the old contents
// underneath the highlight.
void swapManager::UpdateSlot(i32 iHero, TArtifactSlot slot)
{
    type_artifact artifact = m_heroes[iHero]->get_artifact(slot);
    if (artifact.type == eArtifactNone)
    {
        i32 type = akArtifactSlotTraits[slot].m_type;
        u32 remaining = Era::reservedSlots(m_heroes[iHero], type);
        if (remaining > 0)
        {
            const std::bitset<kNumArtifactSlots>& slots = aArtifactSlotMasks[type];
            for (i32 i = kNumArtifactSlots; ; )
            {
                --i;
                if (!slots[i])
                    continue;
                if (i == slot)
                {
                    artifact.type = TArtifact(ARTIFACT_LOCKED_FRAME);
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
            TArtifact(ARTIFACT_HIGHLIGHT_FRAME));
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

void swapManager::update_all_slots()
{
    i32 slot;
    i32 hero;
    for (hero = 0; hero < 2; ++hero)
        for (slot = const_first_artifact_slot;
             slot < kNumArtifactSlots;
             slot++)
            UpdateSlot(hero, static_cast<TArtifactSlot>(slot));
    for (hero = 0; hero < 2; ++hero)
        Era::labelMachines(m_parent, hero, m_heroes[hero]);
}

const i32 g_swapBackpackSlots =
    kSwapRolloverLeftBackpack4 - kSwapRolloverLeftBackpack0 + 1;

void swapManager::UpdateBackpackItem(i32 iHero, i32 i)
{
    message msg;
    type_artifact artifact = m_heroes[iHero]->get_backpack(i);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = kSwapRolloverLeftBackpack0 + g_swapBackpackSlots * iHero + i;
    if (artifact.type == eArtifactNone)
    {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    }
    else
    {
        SetArtifactIcon(*m_parent, msg.codeY, artifact);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    }
    m_parent->BroadcastMessage(msg);
}

void swapManager::UpdateBackpack(i32 iHero)
{
    i32 i;
    message msg;
    msg.id = MESSAGE_WIDGET;

    for (i = 0; i < g_swapBackpackSlots; ++i)
        UpdateBackpackItem(iHero, i);

    msg.codeX = (m_heroes[iHero]->get_last_backpack_index() + 1
                 > g_swapBackpackSlots)
        ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_DIMMED_NODRAW;
    msg.codeY = kSwapLeftBackpackLeft + iHero;
    m_parent->BroadcastMessage(msg);

    msg.codeY = kSwapLeftBackpackRight + iHero;
    m_parent->BroadcastMessage(msg);

    msg.codeX = (m_heroes[iHero]->get_last_backpack_index() + 1
                 <= g_swapBackpackSlots)
        ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_ACTIVE;
    msg.codeY = kSwapLeftBackpackLeft + iHero;
    m_parent->BroadcastMessage(msg);

    msg.codeY = kSwapLeftBackpackRight + iHero;
    m_parent->BroadcastMessage(msg);
}

void swapManager::Refresh()
{
    UpdateBackpack(kSwapSelectLeft);
    UpdateBackpack(kSwapSelectRight);
    Reset();
    SendHeroUpdate();
    Update();
    DrawSwapWin();
}

// A Shift click that names a second slot for the selected stack, empty
// or of the same creature, stays the game's split.
static bool CompletesSplit(const swapManager& manager, i32 iHero, i32 slot,
                           i32 qualifier)
{
    if (manager.m_armySelectionPending != kSwapArmySourceSelected
        || manager.m_sourceHeroIndex < 0 || manager.m_sourceArmySlot < 0
        || !(qualifier & MESSAGE_MODIFIER_SHIFT)
        || (manager.m_sourceHeroIndex == iHero
            && manager.m_sourceArmySlot == slot))
        return false;
    TCreatureType selected = manager.m_heroes[manager.m_sourceHeroIndex]
        ->heroArmy.armies[manager.m_sourceArmySlot];
    TCreatureType target = manager.m_heroes[iHero]->heroArmy.armies[slot];
    return target == eCreatureNone || target == selected;
}

bool swapManager::DoArmyShortcut(i32 iHero, i32 slot, i32 qualifier)
{
    if (!TSwapWindow::HasHDControls() || !CanModHero(iHero)
        || CompletesSplit(*this, iHero, slot, qualifier))
        return false;
    if (!ArmyShortcutClick(qualifier, &m_heroes[iHero]->heroArmy, slot,
                           &m_heroes[1 - iHero]->heroArmy, true, NO_ARMY_SLOT))
        return false;
    Refresh();
    return true;
}

bool swapManager::CanModBoth()
{
    return CanModHero(kSwapSelectLeft) && CanModHero(kSwapSelectRight);
}

// Every stack goes to the other hero, strongest first; the giver keeps
// one creature of the selected slot's stack, or of the weakest stack,
// unless a rule lets heroes go without troops.
void swapManager::GiveArmy(i32 from)
{
    if (!CanModHero(from))
        return;
    m_heroes[from]->heroArmy.MoveArmy(m_heroes[1 - from]->heroArmy,
                                      GetArmyShortcutLanding(), !Era::mayGiveAll(),
                                      m_sourceArmySlot);
    Refresh();
}

// The move button under a slot: the stack (all but one creature when
// it is the hero's only one); Alt everything but one creature of it;
// Ctrl one creature into an empty slot; Shift one creature onto the
// largest stack of its kind.
void swapManager::MoveStackButton(i32 from, i32 slot, i32 qualifier)
{
    if (!CanModHero(from))
        return;
    armyGroup& army = m_heroes[from]->heroArmy;
    armyGroup& other = m_heroes[1 - from]->heroArmy;
    if (qualifier & MESSAGE_MODIFIER_ALT)
        army.MoveArmy(other, GetArmyShortcutLanding(), true, slot);
    else if (qualifier & MESSAGE_MODIFIER_CONTROL)
        army.MoveOne(slot, other);
    else if (qualifier & MESSAGE_MODIFIER_SHIFT)
        army.GiveOne(slot, other);
    else
        army.MoveStack(slot, other, GetArmyShortcutLanding(), !Era::mayGiveAll());
    Refresh();
}

static bool IsMiscSlot(i32 slot)
{
    return (slot >= eArtifactSlotMisc1 && slot <= eArtifactSlotMisc4)
        || slot == eArtifactSlotMisc5;
}

static bool IsWarMachineSlot(i32 slot)
{
    return slot >= eArtifactSlotWarMachine1 && slot <= eArtifactSlotWarMachine3;
}

static const i32 NO_FREE_SLOT = -1;

// A free doll slot of the same kind on the receiver, or NO_FREE_SLOT: the
// same slot, either ring, or any free miscellaneous slot (the fifth only in
// Shadow of Death games, where it exists).
static i32 FindFreeSlotLike(const hero& receiver, TArtifact artifact, i32 slot)
{
    for (i32 candidate = 0; candidate < kNumArtifactSlots; ++candidate) {
        if (candidate == eArtifactSlotMisc5 && gpGame->iGameType < GAME_TYPE_SOD
            && !Era::expandedEquipment())
            continue;
        bool sameKind = candidate == slot;
        if (slot == eArtifactSlotRightRing || slot == eArtifactSlotLeftRing)
            sameKind = candidate == eArtifactSlotRightRing
                || candidate == eArtifactSlotLeftRing;
        else if (IsMiscSlot(slot))
            sameKind = IsMiscSlot(candidate);
        if (sameKind
            && receiver.get_artifact(TArtifactSlot(candidate)).type == eArtifactNone
            && receiver.can_equip_artifact(artifact, TArtifactSlot(candidate)))
            return candidate;
    }
    return NO_FREE_SLOT;
}

// Without Shift the doll's artifacts go to free slots of the same kind,
// else to the backpack (war machines stay); without Ctrl the backpack
// follows, as far as there is room. The catapult and the spell book
// stay. No combination is offered.
void swapManager::GiveArtifacts(i32 from, i32 qualifier)
{
    if (!CanModHero(from))
        return;
    hero* giver = m_heroes[from];
    hero* receiver = m_heroes[1 - from];
    if (!(qualifier & MESSAGE_MODIFIER_SHIFT)) {
        for (i32 slot = 0; slot < kNumArtifactSlots; ++slot) {
            if (slot == eArtifactSlotWarMachine4 || slot == eArtifactSlotSpellbook
                || Era::giveMachines(giver, receiver, slot))
                continue;
            type_artifact artifact = giver->get_artifact(TArtifactSlot(slot));
            if (artifact.type == eArtifactNone)
                continue;
            i32 target = FindFreeSlotLike(*receiver, artifact.type, slot);
            if (target != NO_FREE_SLOT) {
                if (receiver->equip_artifact(artifact, TArtifactSlot(target)))
                    giver->remove_artifact(TArtifactSlot(slot));
            } else if (!IsWarMachineSlot(slot)
                       && !receiver->is_backpack_full()
                       && receiver->add_to_backpack(artifact)) {
                giver->remove_artifact(TArtifactSlot(slot));
            }
        }
    }
    if (!(qualifier & MESSAGE_MODIFIER_CONTROL))
        giver->give_backpack(*receiver);
    Refresh();
}

// A slot that a curse holds closed cannot take the other hero's artifact.
// It then goes where there is room.
static void WearTraded(hero& who, hero& other, const type_artifact& artifact,
                       TArtifactSlot slot)
{
    if (artifact.type == eArtifactNone || who.equip_artifact(artifact, slot)
        || who.equip_artifact(artifact, eArtifactSlotAny) || who.add_to_backpack(artifact))
        return;
    other.add_to_backpack(artifact);
}

// Without Shift the dolls trade places slot by slot (the spell books
// stay); without Ctrl the backpacks do.
void swapManager::ExchangeArtifacts(i32 qualifier)
{
    if (!CanModBoth())
        return;
    hero* left = m_heroes[kSwapSelectLeft];
    hero* right = m_heroes[kSwapSelectRight];
    if (!(qualifier & MESSAGE_MODIFIER_SHIFT)) {
        type_artifact leftDoll[kNumArtifactSlots];
        type_artifact rightDoll[kNumArtifactSlots];
        // Where a hero can have several machines of a kind, all of them go along.
        const bool machines = Era::countsMachines();
        if (machines)
            Era::exchangeMachines(*left, *right);
        i32 slot;
        for (slot = 0; slot < kNumArtifactSlots; ++slot) {
            if (slot == eArtifactSlotSpellbook || (machines && IsWarMachineSlot(slot)))
                continue;
            leftDoll[slot] = left->get_artifact(TArtifactSlot(slot));
            rightDoll[slot] = right->get_artifact(TArtifactSlot(slot));
            left->remove_artifact(TArtifactSlot(slot));
            right->remove_artifact(TArtifactSlot(slot));
        }
        for (slot = 0; slot < kNumArtifactSlots; ++slot) {
            if (slot == eArtifactSlotSpellbook || (machines && IsWarMachineSlot(slot)))
                continue;
            WearTraded(*left, *right, rightDoll[slot], TArtifactSlot(slot));
            WearTraded(*right, *left, leftDoll[slot], TArtifactSlot(slot));
        }
    }
    if (!(qualifier & MESSAGE_MODIFIER_CONTROL))
        left->swap_backpack(*right);
    Refresh();
}

bool swapManager::OnHDButton(i32 id, i32 qualifier, i32& exitFlag)
{
    if (id >= kSwapMoveLeftStack0
        && id < kSwapMoveLeftStack0 + armyGroup::ARMY_GROUP_SLOT_COUNT) {
        MoveStackButton(kSwapSelectLeft, id - kSwapMoveLeftStack0, qualifier);
        return true;
    }
    if (id >= kSwapMoveRightStack0
        && id < kSwapMoveRightStack0 + armyGroup::ARMY_GROUP_SLOT_COUNT) {
        MoveStackButton(kSwapSelectRight, id - kSwapMoveRightStack0, qualifier);
        return true;
    }
    switch (id) {
    case kSwapGiveArmyRight:
        GiveArmy(kSwapSelectLeft);
        return true;
    case kSwapGiveArmyLeft:
        GiveArmy(kSwapSelectRight);
        return true;
    case kSwapExchangeArmies:
        if (CanModBoth()) {
            m_heroes[kSwapSelectLeft]->heroArmy.SwapArmies(m_heroes[kSwapSelectRight]->heroArmy);
            Refresh();
        }
        return true;
    case kSwapGiveArtifactsRight:
        GiveArtifacts(kSwapSelectLeft, qualifier);
        return true;
    case kSwapGiveArtifactsLeft:
        GiveArtifacts(kSwapSelectRight, qualifier);
        return true;
    case kSwapExchangeArtifacts:
        ExchangeArtifacts(qualifier);
        return true;
    case kSwapCloseSelectRight:
        if (CanModHero(kSwapSelectRight))
            m_selectRightHero = true;
        // Then close as Done does.
        if (gbRemoteOn && gpCurPlayer->IsLocalHuman() && m_humanPlayerTrade)
            SendTradeRequestDone();
        exitFlag = true;
        return true;
    case kSwapCloseSelectLeft:
        if (gbRemoteOn && gpCurPlayer->IsLocalHuman() && m_humanPlayerTrade)
            SendTradeRequestDone();
        exitFlag = true;
        return true;
    case kSwapLeftBackpackButton:
        OpenBackpackWindow(kSwapSelectLeft);
        return true;
    case kSwapRightBackpackButton:
        OpenBackpackWindow(kSwapSelectRight);
        return true;
    }
    return false;
}

// Modifier clicks on a doll slot of a hero the player may change: Shift
// opens the artifact picker, Alt puts the artifact in this hero's
// backpack, Ctrl gives it to the other hero (on the doll when it fits,
// else in the backpack). A plain click on the spell book opens it to
// read.
bool swapManager::OnHDArtifactClick(i32 side, i32 slot, i32 qualifier)
{
    if (!TSwapWindow::HasHDControls() || !CanModHero(side))
        return false;
    // Several machines of a kind are divided between the heroes; Ctrl
    // gives all of them.
    if (Era::countsMachines() && IsWarMachineSlot(slot)) {
        if (holding_artifact.type != eArtifactNone || !(qualifier & MESSAGE_MODIFIER_CONTROL)
            || !Era::giveMachines(m_heroes[side], m_heroes[1 - side], slot))
            return false;
        Refresh();
        return true;
    }
    if (qualifier & MESSAGE_MODIFIER_SHIFT) {
        OpenArtifactPicker(side, slot);
        return true;
    }
    hero* owner = m_heroes[side];
    hero* other = m_heroes[1 - side];
    if (slot == eArtifactSlotSpellbook) {
        if (owner->get_artifact(eArtifactSlotSpellbook).type == eArtifactNone)
            return false;
        TSpellbookWindow book(*owner, NULL, TSpellbookWindow::eContextNeither,
                              owner->get_location_special_terrain());
        book.DoModal(false);
        DrawSwapWin();
        return true;
    }
    type_artifact artifact = owner->get_artifact(TArtifactSlot(slot));
    if (artifact.type == eArtifactNone || slot == eArtifactSlotWarMachine4
        || holding_artifact.type != eArtifactNone)
        return false;
    bool moved = false;
    if (qualifier & MESSAGE_MODIFIER_ALT) {
        moved = owner->add_to_backpack(artifact, hero::FIRST_BACKPACK_PLACE);
    } else if (qualifier & MESSAGE_MODIFIER_CONTROL) {
        moved = other->can_equip_artifact(artifact.type, eArtifactSlotAny)
            ? other->equip_artifact(artifact, eArtifactSlotAny)
            : other->add_to_backpack(artifact, hero::FIRST_BACKPACK_PLACE);
    }
    if (!moved)
        return false;
    owner->remove_artifact(TArtifactSlot(slot));
    Refresh();
    return true;
}

// Modifier clicks on a visible backpack place: Ctrl gives the item to
// the other hero (on the doll when it fits, else in the backpack),
// Shift puts it in the other hero's backpack, Alt on this hero's doll.
bool swapManager::OnHDBackpackClick(i32 side, i32 index, i32 qualifier)
{
    if (!TSwapWindow::HasHDControls() || !CanModHero(side)
        || holding_artifact.type != eArtifactNone)
        return false;
    hero* owner = m_heroes[side];
    hero* other = m_heroes[1 - side];
    type_artifact artifact = owner->get_backpack(index);
    if (artifact.type == eArtifactNone)
        return false;
    bool moved = false;
    if (qualifier & MESSAGE_MODIFIER_CONTROL) {
        moved = other->can_equip_artifact(artifact.type, eArtifactSlotAny)
            ? other->equip_artifact(artifact, eArtifactSlotAny)
            : other->add_to_backpack(artifact, hero::FIRST_BACKPACK_PLACE);
    } else if (qualifier & MESSAGE_MODIFIER_SHIFT) {
        moved = other->add_to_backpack(artifact, hero::FIRST_BACKPACK_PLACE);
    } else if (qualifier & MESSAGE_MODIFIER_ALT) {
        moved = owner->can_equip_artifact(artifact.type, eArtifactSlotAny)
            && owner->equip_artifact(artifact, eArtifactSlotAny);
    }
    if (!moved)
        return false;
    owner->remove_backpack_artifact(static_cast<i16>(index));
    Refresh();
    return true;
}

// The backpack window opens over the hero's half of the window. A plain
// click on a place picks its item up or drops the held artifact there
// and closes it; Ctrl, Shift and Alt move the item as on the backpack
// places of the exchange window and keep it open.
void swapManager::OpenBackpackWindow(i32 side)
{
    hero& owner = *m_heroes[side];
    const i32 margin = 8;
    const i32 rightOffset = LAYOUT_WIDTH - 2 * margin - BACKPACK_WINDOW_WIDTH;
    const i32 x = m_parent->x + margin + rightOffset * side;
    const i32 y = m_parent->y + m_parent->height - (BACKPACK_WINDOW_HEIGHT + margin);
    for (;;) {
        const i32 place = ShowBackpackWindow(x, y, owner, false, true);
        if (place == BACKPACK_WINDOW_CHANGED) {
            Refresh();
            continue;
        }
        if (place < 0) {
            owner.compact_backpack();
            Refresh();
            return;
        }
        const i32 qualifier = gpInputManager->GetCurrQuals();
        if (qualifier & (MESSAGE_MODIFIER_CONTROL | MESSAGE_MODIFIER_SHIFT
                         | MESSAGE_MODIFIER_ALT)) {
            if (!CanModHero(side) || holding_artifact.type != eArtifactNone
                || owner.get_backpack(place).type == eArtifactNone) {
                Refresh();
                continue;
            }
            if (OnHDBackpackClick(side, place, qualifier))
                continue;
        }
        handle_backpack_click(side, place, false);
        SendHeroUpdate();
        owner.compact_backpack();
        Refresh();
        return;
    }
}

// The picker opens with its first cell right below the slot.
void swapManager::OpenArtifactPicker(i32 side, i32 slot)
{
    const widget* slotWidget =
        m_parent->GetWidget(kSwapRolloverLeftArtifact0 + side * kNumArtifactSlots + slot);
    if (!slotWidget)
        return;
    PickArtifactForSlot(m_parent->x + slotWidget->x - ARTIFACT_PICKER_MARGIN,
                        m_parent->y + slotWidget->y + slotWidget->height
                            - ARTIFACT_PICKER_MARGIN,
                        *m_heroes[side], TArtifactSlot(slot));
    Refresh();
}

// The wheel over a hero's half of the window turns a backpack of more
// than five items, as the arrows under it do: towards the player to the
// right, away to the left.
bool swapManager::OnHDWheel(const message& msg)
{
    if (msg.codeX == 0 || msg.mouseX < m_parent->x || msg.mouseY < m_parent->y
        || msg.mouseX >= m_parent->x + m_parent->width
        || msg.mouseY >= m_parent->y + m_parent->height)
        return false;
    const i32 side = msg.mouseX < m_parent->x + m_parent->width / 2
        ? kSwapSelectLeft : kSwapSelectRight;
    if (m_heroes[side]->get_number_in_backpack(true) <= g_swapBackpackSlots)
        return true;
    if (msg.codeX < 0)
        m_heroes[side]->rotate_backpack_right();
    else
        m_heroes[side]->rotate_backpack_left();
    UpdateBackpack(side);
    DrawSwapWin();
    SendHeroUpdate();
    return true;
}

// Combinations come together or apart in the backpack of a hero the
// player may change; anything else is shown as the game shows it.
bool swapManager::OnHDBackpackRightClick(i32 side, i32 index)
{
    if (!TSwapWindow::HasHDControls() || !CanModHero(side)
        || holding_artifact.type != eArtifactNone
        || m_heroes[side]->get_backpack(index).type == eArtifactNone)
        return false;
    if (BackpackRightClick(*m_heroes[side], index, false))
        Refresh();
    return true;
}

// A middle click released on a doll slot opens the picker.
bool swapManager::OnHDMiddleRelease(const message& msg)
{
    const widget* hit = m_parent->findWidgetPtr(msg.mouseX, msg.mouseY);
    if (!hit || hit->id < kSwapRolloverLeftArtifact0
        || hit->id > kSwapRolloverRightArtifact18)
        return false;
    const i32 side =
        hit->id > kSwapRolloverLeftArtifact18 ? kSwapSelectRight : kSwapSelectLeft;
    if (!CanModHero(side))
        return false;
    OpenArtifactPicker(side, hit->id - kSwapRolloverLeftArtifact0
                                 - side * kNumArtifactSlots);
    return true;
}

// The texts of the HD edition's buttons depend on the modifiers, so every
// key writes the one under the pointer again.
void swapManager::UpdateHDRolloverText(i32 qualifier)
{
    i32 x;
    i32 y;
    gpMouseManager->MouseCoords(x, y);
    if (m_parent->m_chatEdit->focus || !m_parent->Contains(x, y))
        return;
    const char* text = GetHDRolloverText(m_parent->findWidget(x, y), qualifier);
    if (text)
        ShowRolloverText(text);
}

const char* swapManager::GetHDRolloverText(i32 codeY, i32 qualifier) const
{
    static std::string text;
    const bool shift = (qualifier & MESSAGE_MODIFIER_SHIFT) != 0;
    const bool ctrl = (qualifier & MESSAGE_MODIFIER_CONTROL) != 0;
    i32 side = kSwapSelectNone;
    if (codeY >= kSwapMoveLeftStack0
        && codeY < kSwapMoveLeftStack0 + armyGroup::ARMY_GROUP_SLOT_COUNT)
        side = kSwapSelectLeft;
    else if (codeY >= kSwapMoveRightStack0
             && codeY < kSwapMoveRightStack0 + armyGroup::ARMY_GROUP_SLOT_COUNT)
        side = kSwapSelectRight;
    if (side != kSwapSelectNone) {
        const armyGroup& army = m_heroes[side]->heroArmy;
        i32 slot = codeY
            - (side == kSwapSelectLeft ? kSwapMoveLeftStack0 : kSwapMoveRightStack0);
        if (army.armies[slot] == eCreatureNone)
            return NULL;
        if (qualifier & MESSAGE_MODIFIER_ALT)
            text = format_string(HDText("SwapMgr.TransferOneAlt",
                                        "Transfer all creatures except 1 %s"),
                                 GetArmyName(army.armies[slot],
                                             CREATURE_NAME_SINGULAR));
        else
            text = format_string(
                HDText("SwapMgr.TransferOne",
                       "Transfer %s {([Alt] - Transfer all creatures except 1 this)}"),
                GetArmyName(army.armies[slot]));
        return text.c_str();
    }
    switch (codeY) {
    case kSwapGiveArmyRight:
    case kSwapGiveArmyLeft:
        return HDText("SwapMgr.TransferArmy", "Transfer all creatures");
    case kSwapExchangeArmies:
        return HDText("SwapMgr.ExchangeArmy", "Exchange army");
    case kSwapGiveArtifactsRight:
    case kSwapGiveArtifactsLeft:
        if (ctrl)
            return HDText("SwapMgr.TransferArtsCtrl",
                          "Transfer artifacts (from doll only)");
        if (shift)
            return HDText("SwapMgr.TransferArtsShift",
                          "Transfer artifacts (from backpack only)");
        return HDText("SwapMgr.TransferArts",
                      "Transfer all artifacts {([Ctrl] - from doll only, "
                      "[Shift] - from backpack only)}");
    case kSwapExchangeArtifacts:
        if (ctrl)
            return HDText("SwapMgr.ExchangeArtsCtrl", "Exchange doll artifacts");
        if (shift)
            return HDText("SwapMgr.ExchangeArtsShift",
                          "Exchange backpack artifacts");
        return HDText("SwapMgr.ExchangeArts",
                      "Exchange artifacts {([Ctrl] - from doll only, "
                      "[Shift] - from backpack only)}");
    case kSwapCloseSelectRight:
        return HDText("SwapMgr.HeroR", "Close window. Select right hero");
    case kSwapCloseSelectLeft:
        return HDText("SwapMgr.HeroL", "Close window. Select left hero");
    case kSwapLeftBackpackButton:
    case kSwapRightBackpackButton:
        return HDText("OpenBackpack", "Open Backpack");
    }
    return NULL;
}

void swapManager::HandleMonster(i32 iHero, i32 iMonster, i32 bRightMouse,
                                i32 qualifier)
{
    if (!bRightMouse && DoArmyShortcut(iHero, iMonster, qualifier))
        return;
    const bool bShift = (qualifier & MESSAGE_MODIFIER_SHIFT_KEYS) != 0;
    if (bRightMouse)
    {
        if (m_heroes[iHero]->heroArmy.armies[iMonster] != eCreatureNone)
            gpGame->ViewArmy(m_heroes[iHero]->heroArmy, iMonster, m_heroes[iHero],
                             NULL, VIEW_ARMY_X, VIEW_ARMY_Y, false, true);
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
    if (m_sourceHeroIndex == iHero && m_sourceArmySlot == iMonster)
        ViewMon();
    else if (m_heroes[m_sourceHeroIndex]->playerOwner == giCurPlayer)
    {
        // A split can fill an empty slot or join a stack of the same creature.
        if ((g_divideMode || bShift)
            && (m_heroes[iHero]->heroArmy.armies[iMonster] == eCreatureNone
                || m_heroes[iHero]->heroArmy.armies[iMonster]
                       == m_heroes[m_sourceHeroIndex]->heroArmy.armies[m_sourceArmySlot]))
        {
            g_divideMode = 0;
            if (CanModHero(m_destinationHeroIndex)) {
                armyGroup& from = m_heroes[m_sourceHeroIndex]->heroArmy;
                armyGroup& to = m_heroes[m_destinationHeroIndex]->heroArmy;
                Era::EmissaryMove move(from, m_sourceArmySlot, to, m_destinationArmySlot);
                if (move.allowed()) {
                    from.SplitArmy(m_sourceArmySlot, &to, m_destinationArmySlot, true, true);
                    move.done();
                }
            }
        }
        else
            SwapMons();
    }

    Reset();
}

void swapManager::handle_artifact_click(i32 side, i32 id, bool right_click)
{
    TArtifactSlot slot = static_cast<TArtifactSlot>(id);
    hero* ourHero = m_heroes[side];
    type_artifact old_artifact = ourHero->get_artifact(slot);
    if (!right_click && Era::offerMachines(ourHero,m_heroes[1-side],id)) {
        Reset();
        return;
    }

    // The equipment of a hero the player cannot change (an allied computer
    // hero, or the other player's hero in a network trade) a right click only
    // describes. The game offers to assemble or take apart a combination
    // artifact of that hero too; the HD mod does nothing at all.
    if (gHDOptions.active && right_click && !CanModHero(side)) {
        if (holding_artifact.type == eArtifactNone && old_artifact.type != eArtifactNone
            && old_artifact.type != eArtifactSpellbook)
            ourHero->inspectArtifact(old_artifact, right_click);
        return;
    }

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type != eArtifactNone) {
            if (right_click) {
                if (old_artifact.type == eArtifactSpellbook) {
                    NormalDialog((*GameText)[GENERAL_TEXT_ITEM_CANNOT_BE_TRADED],
                                 NORMAL_DIALOG_POPUP,
                                 DIALOG_CENTER, hero::ScreenDialogY());
                } else if (CanModHero(side) && Era::workArtifact(*ourHero,id,false,true)) {
                    Update();
                    DrawSwapWin();
                } else if (gpGame->iGameType >= GAME_TYPE_SOD || Era::expandedEquipment()) {
                    i32 comboType =
                        akArtifactTraits[old_artifact.type].m_comboType;
                    i32 targetCombo =
                        akArtifactTraits[old_artifact.type].m_targetCombo;
                    if (comboType != NO_ARTIFACT_COMBINATION) {
                        if (Era::singleSlot())
                            ourHero->ViewArtifact(old_artifact, right_click);
                        else if (ourHero->showDisassembleArtifactDialog(
                                old_artifact.type)
                            == DIALOG_RETURN_ACCEPT) {
                            ourHero->disassembleCombinationArtifact(slot);
                            this->Update();
                            DrawSwapWin();
                        }
                    } else if (targetCombo != NO_ARTIFACT_COMBINATION
                               && ourHero->hasCombinationArtifactComponents(targetCombo)) {
                        if (ourHero->showAssembleArtifactDialog(
                                old_artifact.type)
                            == DIALOG_RETURN_ACCEPT) {
                            ourHero->assembleCombinationArtifact(targetCombo, slot);
                            this->Update();
                            DrawSwapWin();
                        }
                    } else {
                        ourHero->inspectArtifact(old_artifact, right_click);
                    }
                } else {
                    ourHero->inspectArtifact(old_artifact, right_click);
                }
            } else if (slot == eArtifactSlotSpellbook
                       || slot == eArtifactSlotWarMachine4) {
                NormalDialog((*GameText)[GENERAL_TEXT_ITEM_CANNOT_BE_TRADED],
                             NORMAL_DIALOG_DEFAULT);
            } else if (CanModHero(side)) {
                holding_artifact = old_artifact;
                ourHero->remove_artifact(slot);
                this->Update();
                SetArtifactPointer(holding_artifact);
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
            NormalDialog((*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE_GELU_ONLY],
                         NORMAL_DIALOG_DEFAULT);
        } else if (old_artifact.type == eArtifactNone) {
            ourHero->equip_artifact(holding_artifact, slot);
            if ((gpGame->iGameType >= GAME_TYPE_SOD || Era::expandedEquipment()))
                ourHero->offerCombinationArtifactAssembly(slot);
            holding_artifact.type = eArtifactNone;
            this->Update();
            gpMouseManager->SetPointer(
                mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
            Reset();
        } else if (CanModHero(side)) {
            ourHero->remove_artifact(slot);
            ourHero->equip_artifact(holding_artifact, slot);
            if ((gpGame->iGameType >= GAME_TYPE_SOD || Era::expandedEquipment()))
                ourHero->offerCombinationArtifactAssembly(slot);
            holding_artifact = old_artifact;
            this->Update();
            SetArtifactPointer(holding_artifact);
            Reset();
        }
    }
}

void swapManager::handle_backpack_click(i32 side, i32 id, bool right_click)
{
    hero* our_hero = m_heroes[side];
    type_artifact old_artifact = our_hero->get_backpack(id);

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type == eArtifactNone || !CanModHero(side))
            return;
        if (right_click) {
            if (Era::workArtifact(*our_hero,id,true,true)) {
                Update();
                DrawSwapWin();
            } else {
                our_hero->inspectArtifact(old_artifact, right_click);
            }
            return;
        }
        holding_artifact = old_artifact;
        our_hero->remove_backpack_artifact(id);
        UpdateBackpack(side);
        update_all_slots();
        SetArtifactPointer(holding_artifact);
    } else if (!right_click) {
        if (!our_hero->add_to_backpack(holding_artifact, id)) {
            NormalDialog(
                our_hero
                    ->get_backpack_error(
                        holding_artifact.type)
                    .c_str(),
                NORMAL_DIALOG_DEFAULT);
            return;
        }
        holding_artifact.type = eArtifactNone;
        UpdateBackpack(side);
        update_all_slots();
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                                   mouseManager::DEFAULT_SET);
    }
}

void swapManager::SendHeroUpdate()
{
    if (!gbRemoteOn || !m_humanPlayerTrade)
        return;
    if (!m_givingToAlly)
        return;

    i32 otherPlayer = GetOtherHero()->playerOwner;
    if (!m_netMsgHandler->GetAbortPopupMsg()) {
        CHeroUpdateMsg update(m_heroes[0], m_heroes[1]);
        TransmitRemoteData(&update, otherPlayer, true, true);
    }
}

void swapManager::SendTradeRequestDone()
{
    i32 otherPlayer = GetOtherHero()->playerOwner;
    CTradeRequestDoneMsg done;
    TransmitRemoteData(&done, otherPlayer, false, true);
}

i32 swapManager::Main(message& msg)
{
    if (m_parent && msg.id==MESSAGE_WIDGET && (msg.codeX==widget::WIDGET_SELECT ||
        msg.codeX==widget::WIDGET_RIGHT_SELECT) && Era::rejectOutside(msg.mouseX,msg.mouseY,
        m_parent->x,m_parent->y,m_parent->width,m_parent->height))
        return MESSAGE_DISPATCH_CONSUME;
    // The spell points of the second hero, picture 84 and label 114, and the artifacts there.
    const bool second = msg.id==MESSAGE_WIDGET && (msg.codeY==kSwapRightSpellPoints || msg.codeY==kSwapRolloverSpellPointsRight ||
        u32(msg.codeY - kSwapRolloverRightArtifact0) < kNumArtifactSlots);
    if (Era::screenInput(Era::MeetingScreen, msg, m_heroes[second]))
        return MESSAGE_DISPATCH_CONSUME;
    // The HD edition's picker answers in its window.
    if (m_parent && !TSwapWindow::HasHDControls() && Era::pickerClick(msg)) {
        const widget* receive = m_parent->GetWidget(kSwapReceiveFromAlly);
        const i32 item = m_parent->findWidget(msg.mouseX, msg.mouseY);
        const i32 side = item >= kSwapRolloverRightArtifact0;
        const i32 slot = item - (side ? kSwapRolloverRightArtifact0 : kSwapRolloverLeftArtifact0);
        if (m_humanPlayerTrade ? receive && !(receive->status & widget::WIDGET_DISABLED) : m_givingToAlly) {
            const Era::PickerAnswer answer = Era::pickArtifact(*m_parent, item, m_heroes[side], slot);
            if (answer == Era::PickerChanged) {
                update_all_slots();
                UpdateBackpack(kSwapSelectLeft);
                UpdateBackpack(kSwapSelectRight);
                Update();
                if (m_humanPlayerTrade) {
                    const bool giving = m_givingToAlly;
                    m_givingToAlly = true;
                    SendHeroUpdate();
                    m_givingToAlly = giving;
                }
                m_parent->DrawWindow(true);
            }
            if (answer != Era::PickerNotAsked)
                return MESSAGE_DISPATCH_CONSUME;
        }
    }
    i32 exitFlag = 0;
    bool rightMouse;
    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT)
        rightMouse = true;
    else
        rightMouse = false;

    if (g_turnDuration.IsExpired())
    {
        if (gbRemoteOn)
        {
            SendTradeRequestDone();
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
                SendTradeRequestDone();
            }
            exitFlag = 1;
        }
    }

    if ((msg.id == MESSAGE_KEY_DOWN || msg.id == MESSAGE_KEY_UP)
        && TSwapWindow::HasHDControls())
    {
        UpdateHDRolloverText(msg.qualifier);
        m_parent->ShowModifierFaces(msg.qualifier);
    }
    // Q exchanges the armies and the artifacts (Shift: the backpacks
    // only, Ctrl: the dolls only).
    if (msg.id == MESSAGE_KEY_UP && msg.codeX == KEYCODE_Q
        && TSwapWindow::HasHDControls() && !m_parent->m_chatEdit->focus
        && CanModBoth())
    {
        m_heroes[kSwapSelectLeft]->heroArmy.SwapArmies(m_heroes[kSwapSelectRight]->heroArmy);
        ExchangeArtifacts(msg.qualifier);
        button::PlayClickSound();
    }

    if (!exitFlag)
    {
        switch (msg.id)
        {
        case MESSAGE_MOUSE_WHEEL:
            if (TSwapWindow::HasHDControls())
                OnHDWheel(msg);
            break;

        case MESSAGE_MIDDLE_BUTTON_UP:
            if (TSwapWindow::HasHDControls())
                OnHDMiddleRelease(msg);
            break;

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
                    SendTradeRequestDone();
                }
                exitFlag = 1;
                break;

            case widget::WIDGET_SELECT:
            case widget::WIDGET_RIGHT_SELECT:
                switch (msg.codeY)
                {
                    i32 skillHero;
                    i32 skillIndex;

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

                    show_secondary_skill:
                        if (!m_skills[skillHero][skillIndex].current(m_heroes[skillHero]))
                            break;
                        i32 skill = m_skills[skillHero][skillIndex].skill;
                        if (Era::meetingSkill(*m_heroes[skillHero], skill, rightMouse)) {
                            Reset();
                            break;
                        }
                        strcpy(gText, Era::skillText(m_heroes[skillHero], skill));
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                            DIALOG_CENTER, DIALOG_CENTER, RES_SECONDARY_SKILL,
                            m_skills[skillHero][skillIndex].picture());
                    }
                    break;

                case kSwapRolloverHeroLeft:
                    if (holding_artifact.type == eArtifactNone
                        && IsLeftHero() && m_givingToAlly)
                    {
                        HeroView(m_heroes[0]->id, 1, 0, false);
                        updateSkillCards(kSwapSelectLeft);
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
                        updateSkillCards(kSwapSelectRight);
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
                    if (!rightMouse && OnHDArtifactClick(
                            kSwapSelectLeft, msg.codeY - kSwapRolloverLeftArtifact0,
                            msg.qualifier))
                        break;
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
                    if (!rightMouse && OnHDArtifactClick(
                            kSwapSelectRight, msg.codeY - kSwapRolloverRightArtifact0,
                            msg.qualifier))
                        break;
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
                    if (!rightMouse && OnHDBackpackClick(
                            kSwapSelectLeft, msg.codeY - kSwapRolloverLeftBackpack0,
                            msg.qualifier))
                        break;
                    if (rightMouse && OnHDBackpackRightClick(
                            kSwapSelectLeft, msg.codeY - kSwapRolloverLeftBackpack0))
                        break;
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
                    if (!rightMouse && OnHDBackpackClick(
                            kSwapSelectRight, msg.codeY - kSwapRolloverRightBackpack0,
                            msg.qualifier))
                        break;
                    if (rightMouse && OnHDBackpackRightClick(
                            kSwapSelectRight, msg.codeY - kSwapRolloverRightBackpack0))
                        break;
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
                            rightMouse, msg.qualifier);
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
                            rightMouse, msg.qualifier);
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
                            rightMouse, msg.qualifier);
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
                            rightMouse, msg.qualifier);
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
                        i32 level = m_heroes[0]->Level;
                        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_DETAILS_FORMAT],
                                level, hero::GetExperience(level + 1),
                                m_heroes[0]->experience);
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                    }
                    break;

                case kSwapRolloverSpellPointsLeft:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT],
                                m_heroes[0]->get_name(), m_heroes[0]->mana,
                                m_heroes[0]->GetMaxMana());
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                    }
                    break;

                case kSwapRolloverSpecialtyLeft:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        NormalDialog(
                            Era::specialtyNote(m_heroes[kSwapSelectLeft]),
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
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
                        i32 level = m_heroes[1]->Level;
                        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_DETAILS_FORMAT],
                                level, hero::GetExperience(level + 1),
                                m_heroes[1]->experience);
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                    }
                    break;

                case kSwapRolloverSpellPointsRight:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT],
                                m_heroes[1]->get_name(), m_heroes[1]->mana,
                                m_heroes[1]->GetMaxMana());
                        NormalDialog(
                            gText,
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                    }
                    break;

                case kSwapRolloverSpecialtyRight:
                    if (holding_artifact.type == eArtifactNone)
                    {
                        NormalDialog(
                            Era::specialtyNote(m_heroes[kSwapSelectRight]),
                            rightMouse
                                ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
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
                        NormalDialog(cHeroScreen[HERO_TEXT_SPLIT_HELP],
                                     NORMAL_DIALOG_POPUP);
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
            // On a larger screen the pointer can leave the window. No
            // widget answers there, and the pointer's own coordinates
            // would be taken for one.
            if (!m_parent->Contains(msg.mouseX, msg.mouseY))
                break;
            gpWindowManager->ConvertToHover(msg);
            if (msg.codeY == gpWindowManager->lastHover)
                return MESSAGE_DISPATCH_CONSUME;
            gpWindowManager->lastHover = msg.codeY;
            SetRolloverText(msg.codeY, msg.qualifier);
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

i32 swapManager::ExitSwapManager(message& msg)
{
    msg.id = MESSAGE_EXECUTIVE;
    msg.codeX = EXECUTIVE_COMMAND_RETURN_RESULT;
    return MESSAGE_DISPATCH_FORWARD;
}

// The status line and the chat editor occupy the same rectangle.
// Leave the line alone while the player types a message.
void swapManager::SetRolloverText(i32 codeY, i32 qualifier)
{
    i32 index;
    if (m_parent->m_chatEdit->focus)
        return;

    switch (codeY)
    {
    case kSwapRolloverPrimaryIcon0: case kSwapRolloverPrimaryIcon1:
    case kSwapRolloverPrimaryIcon2: case kSwapRolloverPrimaryIcon3:
        sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
                gStatNames[codeY - kSwapRolloverPrimaryIcon0]);
        break;

    case kSwapRolloverLeftPrimary0: case kSwapRolloverLeftPrimary1:
    case kSwapRolloverLeftPrimary2: case kSwapRolloverLeftPrimary3:
        sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
                gStatNames[codeY - kSwapRolloverLeftPrimary0]);
        break;

    case kSwapRolloverRightPrimary0: case kSwapRolloverRightPrimary1:
    case kSwapRolloverRightPrimary2: case kSwapRolloverRightPrimary3:
        sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
                gStatNames[codeY - kSwapRolloverRightPrimary0]);
        break;

    case kSwapRolloverHeroLeft: case kSwapRolloverHeroRight:
        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                m_heroes[codeY - kSwapRolloverHeroLeft]->get_name(),
                m_heroes[codeY - kSwapRolloverHeroLeft]->get_class_name());
        break;

    case kSwapRolloverMoraleLeft: case kSwapRolloverMoraleRight:
        if (m_heroes[codeY - kSwapRolloverMoraleLeft]->GetMorale(NULL, false, true) > 0)
            strcpy(gText, cHeroScreen[HERO_TEXT_GOOD_MORALE]);
        else if (m_heroes[codeY - kSwapRolloverMoraleLeft]->GetMorale(NULL, false, true) == 0)
            strcpy(gText, cHeroScreen[HERO_TEXT_NEUTRAL_MORALE]);
        else
            strcpy(gText, cHeroScreen[HERO_TEXT_BAD_MORALE]);
        break;

    case kSwapRolloverLuckLeft: case kSwapRolloverLuckRight:
        if (m_heroes[codeY - kSwapRolloverLuckLeft]->GetLuck(NULL, false, true) > 0)
            strcpy(gText, cHeroScreen[HERO_TEXT_GOOD_LUCK]);
        else if (m_heroes[codeY - kSwapRolloverLuckLeft]->GetLuck(NULL, false, true) == 0)
            strcpy(gText, cHeroScreen[HERO_TEXT_NEUTRAL_LUCK]);
        else
            strcpy(gText, cHeroScreen[HERO_TEXT_BAD_LUCK]);
        break;

    case kSwapRolloverSpecialtyLeft: case kSwapRolloverSpecialtyRight:
        strcpy(gText, cHeroScreen[HERO_TEXT_SPECIALTY]);
        break;

    case kSwapRolloverExperienceLeft: case kSwapRolloverExperienceRight:
        strcpy(gText, cHeroScreen[HERO_TEXT_EXPERIENCE]);
        break;

    case kSwapRolloverSpellPointsLeft: case kSwapRolloverSpellPointsRight:
        strcpy(gText, cHeroScreen[HERO_TEXT_MANA]);
        break;

    case kSwapSplitLeft: case kSwapSplitRight:
        sprintf(gText, cHeroScreen[HERO_TEXT_SPLIT_FORMAT],
                (*GameText)[GENERAL_TEXT_GENERIC_CREATURE_PLURAL]);
        break;

    case kSwapLeftQuestLog: case kSwapRightQuestLog:
        strcpy(gText, cHeroScreen[HERO_TEXT_QUEST_LOG]);
        break;

    case kSwapRolloverLeftArmy0: case kSwapRolloverLeftArmy1:
    case kSwapRolloverLeftArmy2: case kSwapRolloverLeftArmy3:
    case kSwapRolloverLeftArmy4: case kSwapRolloverLeftArmy5:
    case kSwapRolloverLeftArmy6:
        if (m_heroes[0]->heroArmy.armies[codeY - kSwapRolloverLeftArmy0] == eCreatureNone)
            strcpy(gText, "");
        else
            sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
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
            sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
                    GetArmyName(m_heroes[1]->heroArmy.armies[
                                    codeY - kSwapRolloverRightArmy0]));
        break;

    case kSwapRolloverLeftSkill0: case kSwapRolloverLeftSkill1:
    case kSwapRolloverLeftSkill2: case kSwapRolloverLeftSkill3:
    case kSwapRolloverLeftSkill4: case kSwapRolloverLeftSkill5:
    case kSwapRolloverLeftSkill6: case kSwapRolloverLeftSkill7:
        index = codeY - kSwapRolloverLeftSkill0;
        if (m_skills[kSwapSelectLeft][index].current(m_heroes[kSwapSelectLeft])) {
            const Era::SkillCard& card = m_skills[kSwapSelectLeft][index];
            sprintf(gText, cHeroScreen[HERO_TEXT_SECONDARY_SKILL_FORMAT],
                    card.rankText(), card.name());
        }
        break;

    case kSwapRolloverRightSkill0: case kSwapRolloverRightSkill1:
    case kSwapRolloverRightSkill2: case kSwapRolloverRightSkill3:
    case kSwapRolloverRightSkill4: case kSwapRolloverRightSkill5:
    case kSwapRolloverRightSkill6: case kSwapRolloverRightSkill7:
        index = codeY - kSwapRolloverRightSkill0;
        if (m_skills[kSwapSelectRight][index].current(m_heroes[kSwapSelectRight])) {
            const Era::SkillCard& card = m_skills[kSwapSelectRight][index];
            sprintf(gText, cHeroScreen[HERO_TEXT_SECONDARY_SKILL_FORMAT],
                    card.rankText(), card.name());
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
        i32 slot = codeY - kSwapRolloverLeftBackpack0;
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
        i32 slot = codeY - kSwapRolloverRightBackpack0;
        m_heroes[1]->get_backpack(slot).get_rollover_text(gText);
        break;
    }

    default: {
        const char* hdText = TSwapWindow::HasHDControls()
            ? GetHDRolloverText(codeY, qualifier) : NULL;
        strcpy(gText, hdText ? hdText : "");
        break;
    }
    }
    ShowRolloverText(gText);
}

void swapManager::ShowRolloverText(const char* text)
{
    m_parent->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                             kSwapStatusText, reinterpret_cast<intptr_t>(text));
    m_parent->DrawWindow(false, kSwapStatusBar, kSwapStatusText);
    widget* bar = m_parent->GetWidget(kSwapStatusBar);
    gpWindowManager->UpdateScreen(m_parent->x + bar->x, m_parent->y + bar->y,
                                  bar->width, bar->height);
}

void swapManager::ViewMon()
{
    gpGame->ViewArmy(m_heroes[m_sourceHeroIndex]->heroArmy, m_destinationArmySlot, m_heroes[m_sourceHeroIndex],
                     NULL, VIEW_ARMY_X, VIEW_ARMY_Y,
                     Era::mayGiveAll() || m_heroes[m_sourceHeroIndex]->heroArmy.GetNumArmies() > 1, false);
}

void swapManager::SwapMons()
{
    armyGroup* source = &m_heroes[m_sourceHeroIndex]->heroArmy;
    armyGroup* destination = &m_heroes[m_destinationHeroIndex]->heroArmy;

    // The HD edition lets a hero's only stack go to the other hero,
    // except one creature: into an empty slot or onto the same creature.
    const TCreatureType there = destination->armies[m_destinationArmySlot];
    if (TSwapWindow::HasHDControls() && !Era::mayGiveAll() && source != destination
        && source->GetNumArmies() == 1 && source->numTroops[m_sourceArmySlot] > 1
        && (there == eCreatureNone || there == source->armies[m_sourceArmySlot])) {
        source->MoveAllButOne(m_sourceArmySlot, *destination, m_destinationArmySlot);
        return;
    }

    // M2MSwap of the WoG engine
    Era::EmissaryMove move(*source, m_sourceArmySlot, *destination, m_destinationArmySlot);
    if (!move.allowed())
        return;
    if (destination->armies[m_destinationArmySlot] == source->armies[m_sourceArmySlot]) {
        if (!Era::mayGiveAll() && source->GetNumArmies() == 1)
            return;
        if (!source->Combine(m_sourceArmySlot, *destination, m_destinationArmySlot))
            return;
        move.done();
        return;
    }

    if (source != destination) {
        if (!Era::mayGiveAll() && source->GetNumArmies() == 1
            && destination->armies[m_destinationArmySlot] == eCreatureNone)
            return;
        if (!CanModHero(m_destinationHeroIndex)
            && destination->armies[m_destinationArmySlot] != eCreatureNone)
            return;
    }
    source->Swap(m_sourceArmySlot, destination, m_destinationArmySlot);
    move.done();
}

void swapManager::Update()
{
    i32 i;
    i32 side;
    message msg;
    msg.id = MESSAGE_WIDGET;

    for (side = 0; side < 2; ++side)
    {
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.extra = reinterpret_cast<intptr_t>(gText);
        for (i = 0; i < kNumPrimarySkills; ++i)
        {
            // ID 7 separates the two groups of four values.
            msg.codeY = kSwapRolloverLeftPrimary0 + side * 5 + i;
            sprintf(gText,
                    "%d",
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
                msg.extra = m_heroes[side]->heroArmy.armies[i]
                    + CREATURE_PORTRAIT_FIRST_FRAME;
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
                Era::countText(gText, m_heroes[side]->heroArmy.numTroops[i]);
                msg.extra = reinterpret_cast<intptr_t>(gText);
            }
            m_parent->BroadcastMessage(msg);
        }
    }

    update_all_slots();
}

void swapManager::OnChatUpdate()
{
    DrawSwapWin();
    Update();
}

// Apply the new hero data immediately. A popup delays the redraw.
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

void swapManager::OnWidgetDeselect(message& msg, i32& exitFlag)
{
    if (TSwapWindow::HasHDControls()
        && OnHDButton(msg.codeY, msg.qualifier, exitFlag))
        return;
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
        // What was received cannot be given back from this window.
        if (TSwapWindow::HasHDControls()) {
            m_parent->EnableGiveButtons(kSwapSelectLeft, false);
            m_parent->EnableGiveButtons(kSwapSelectRight, false);
        }
        break;

    case kSwapTradeRequestDone:
        if (gbRemoteOn
            && gpCurPlayer->IsLocalHuman()
            && m_humanPlayerTrade)
        {
            SendTradeRequestDone();
        }
        exitFlag = 1;
        break;
    }
}

bool swapManager::IsLeftHero()
{
    if (m_heroes[0]->playerOwner == gpGame->GetLocalPlayerGamePos())
        return true;
    return false;
}

bool swapManager::IsRightHero()
{
    if (m_heroes[1]->playerOwner == gpGame->GetLocalPlayerGamePos())
        return true;
    return false;
}

hero* swapManager::GetOtherHero()
{
    if (IsLeftHero())
        return m_heroes[1];
    return m_heroes[0];
}

// Never called.
// The trade messages address the other hero's owner.
hero* swapManager::GetOurHero()
{
    if (IsLeftHero())
        return m_heroes[0];
    return m_heroes[1];
}

bool swapManager::CanModHero(i32 hero)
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

void swapManager::OnReceiveFromAlly()
{
    m_givingToAlly = false;
    m_parent->UpdateArrows();
    DrawSwapWin();

    i32 otherPlayer = GetOtherHero()->playerOwner;
    CGiveMeStuffMsg request;
    TransmitRemoteData(&request, otherPlayer, false, true);
}

void swapManager::OnGiveMeStuffMsg()
{
    m_givingToAlly = true;
    m_parent->UpdateArrows();
    DrawSwapWin();
}
