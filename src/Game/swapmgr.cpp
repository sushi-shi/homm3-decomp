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
#include "era_inventory.h"
#include "era_fate.h"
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
#if HOMM3_FIX_BUGS && !defined(_CPPLIB_VER)
        m_leftHero.drop_biography();
        m_rightHero.drop_biography();
#endif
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

// Each hero has a panel. The center holds their shared primary skill
// icons, the direction of trade and the chat transcript.
TSwapWindow::TSwapWindow(hero* heroes[])
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                 BACKDROP)
{
    Widgets.reserve(125);

    const char* backgroundName =
        (gpGame->iGameType == GAME_TYPE_SOD || Era::expandedEquipment()) ? "trade2.pcx" : "trade.pcx";
    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, backgroundName, widget::BITMAP_BORDER));

    m_chatText = new textWidget(
        325, 250, 148, 306, NULL, "smalfont.fnt",
        font::CHAT, kSwapChatText, font::BOTTOM_JUSTIFIED);
    m_chatEdit = new CSwapManagerChatEdit(
        4, 578, 724, 18, CHAT_LINE_LIMIT, "", "smalfont.fnt",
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
            "trrecb.def");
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
        384, 17, SMALL_PRIMARY_ICON_SIZE, SMALL_PRIMARY_ICON_SIZE,
        kSwapRolloverPrimaryIcon0, "pskil32.def", ePriSkillAttack));
    Widgets.push_back(new iconWidget(
        384, 53, SMALL_PRIMARY_ICON_SIZE, SMALL_PRIMARY_ICON_SIZE,
        kSwapRolloverPrimaryIcon1, "pskil32.def", ePriSkillDefense));
    Widgets.push_back(new iconWidget(
        384, 89, SMALL_PRIMARY_ICON_SIZE, SMALL_PRIMARY_ICON_SIZE,
        kSwapRolloverPrimaryIcon2, "pskil32.def", ePriSkillPower));
    Widgets.push_back(new iconWidget(
        384, 125, SMALL_PRIMARY_ICON_SIZE, SMALL_PRIMARY_ICON_SIZE,
        kSwapRolloverPrimaryIcon3, "pskil32.def", ePriSkillKnowledge));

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
    Widgets.push_back(new button(
        10, 132, 48, 30, kSwapSplitLeft,
        "tsbtns.def"));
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
    Widgets.push_back(new button(
        740, 132, 48, 30, kSwapSplitRight,
        "tsbtns.def"));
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
        Widgets.push_back(Era::machineLabel(229 + 432 * side, 180, side, 0));
        Widgets.push_back(Era::machineLabel(275 + 432 * side, 180, side, 1));
        Widgets.push_back(Era::machineLabel(275 + 432 * side, 226, side, 2));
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
        4, 578, 724, 18, kSwapStatusBar, "TStatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        4, 578, 724, 18, NULL, "smalfont.fnt",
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
            // Retail bug: the base handler normally deletes this message.
            // The common cleanup below then deletes it again. If a popup
            // defers a host change, cleanup frees the pending message.
#if HOMM3_FIX_BUGS
            return CNetMsgHandler::HandleNetMsg(pNetMsg);
#else
            CNetMsgHandler::HandleNetMsg(pNetMsg);
            break;
#endif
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
    meeting->UpdateBackpack(0);
    meeting->UpdateBackpack(1);
    meeting->updateSkillCards(0);
    meeting->updateSkillCards(1);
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
    Era::sideSkills(m_heroes[side], side, m_skills[side]);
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

        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_NAME_LEVEL_CLASS_FORMAT],
                m_heroes[hero]->name, m_heroes[hero]->Level,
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
    if (Era::plugins()) {
        // "wog native dialogs.era" (0x5AED58): Escape closes the window too.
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
    // Never read.
    // Only the stored copies go unused. The drawing code uses each
    // coordinate and the slot width as immediate constants.
    const i16 kLeftArmyX = 0x43;
    const i16 kRightArmyX = 0x1e5;
    const i16 kArmyY = 0x83;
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

void swapManager::update_artifact_widget(i32 id, TArtifact artifact)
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
// empty slots first. When an item fits, draw the old contents
// underneath the highlight.
void swapManager::UpdateSlot(i32 iHero, TArtifactSlot slot)
{
    TArtifact artifact = m_heroes[iHero]->get_artifact(slot).type;
    if (artifact == eArtifactNone)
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
                    artifact = TArtifact(ARTIFACT_LOCKED_FRAME);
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
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = artifact.type;
        m_parent->BroadcastMessage(msg);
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

void swapManager::HandleMonster(i32 iHero, i32 iMonster, i32 bRightMouse, bool bShift)
{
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
    bool exchange = false;
    if (Era::artifactClick(ourHero, id, false, right_click, gpInputManager->GetCurrQuals(), side, &exchange)) {
        if (exchange)
            Reset();
        return;
    }

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type != eArtifactNone) {
            if (right_click) {
                if (old_artifact.type == eArtifactSpellbook) {
                    NormalDialog((*GameText)[GENERAL_TEXT_ITEM_CANNOT_BE_TRADED],
                                 NORMAL_DIALOG_POPUP, DIALOG_CENTER, hero::HERO_SCREEN_DIALOG_Y);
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
            gpMouseManager->SetPointer(
                holding_artifact.type,
                mouseManager::ARTIFACT_SET);
            Reset();
        }
    }
}

void swapManager::handle_backpack_click(i32 side, i32 id, bool right_click)
{
    hero* our_hero = m_heroes[side];
    type_artifact old_artifact = our_hero->get_backpack(id);
    if (Era::artifactClick(our_hero, id, true, right_click, gpInputManager->GetCurrQuals(), side)) {
        Reset();
        // Main updates worn items and paints the window after a left click.
        if (!right_click)
            UpdateBackpack(side);
        return;
    }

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
    const bool second = msg.id==MESSAGE_WIDGET && (msg.codeY==84 || msg.codeY==kSwapRolloverSpellPointsRight ||
        u32(msg.codeY - kSwapRolloverRightArtifact0) < kNumArtifactSlots);
    if (Era::screenInput(Era::MeetingScreen, msg, m_heroes[second]))
        return MESSAGE_DISPATCH_CONSUME;
    if (m_parent && Era::pickerClick(msg)) {
        const widget* receive = m_parent->GetWidget(kSwapReceiveFromAlly);
        const i32 item = m_parent->findWidget(msg.mouseX, msg.mouseY);
        const i32 side = item >= kSwapRolloverRightArtifact0;
        const i32 slot = item - (side ? kSwapRolloverRightArtifact0 : kSwapRolloverLeftArtifact0);
        if (m_humanPlayerTrade ? receive && !(receive->status & widget::WIDGET_DISABLED) : m_givingToAlly) {
            const Era::PickerAnswer answer = Era::pickArtifact(*m_parent, item, m_heroes[side], slot);
            if (answer == Era::PickerChanged) {
                update_all_slots();
                UpdateBackpack(0);
                UpdateBackpack(1);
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
    bool shift;
    if (msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS)
        shift = true;
    else
        shift = false;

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
                        if (Era::skillClick(m_heroes[skillHero], m_skills[skillHero][skillIndex], skillIndex,
                                            0, msg.qualifier, rightMouse, skillHero))
                            break;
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
                        updateSkillCards(0);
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
                        updateSkillCards(1);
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
                                m_heroes[0]->name, m_heroes[0]->mana,
                                m_heroes[0]->GetMaxMana());
                        Era::manaHint(m_heroes[0]);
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
                            Era::specialtyNote(m_heroes[0]),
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
                                m_heroes[1]->name, m_heroes[1]->mana,
                                m_heroes[1]->GetMaxMana());
                        Era::manaHint(m_heroes[1]);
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
                            Era::specialtyNote(m_heroes[1]),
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

i32 swapManager::ExitSwapManager(message& msg)
{
    msg.id = MESSAGE_EXECUTIVE;
    msg.codeX = EXECUTIVE_COMMAND_RETURN_RESULT;
    return MESSAGE_DISPATCH_FORWARD;
}

// The status line and the chat editor occupy the same rectangle.
// Leave the line alone while the player types a message.
void swapManager::SetRolloverText(i32 codeY)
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
                m_heroes[codeY - kSwapRolloverHeroLeft]->name,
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
        if (m_skills[0][index].current(m_heroes[0])) {
            const Era::SkillCard& card = m_skills[0][index];
            sprintf(gText, cHeroScreen[HERO_TEXT_SECONDARY_SKILL_FORMAT],
                    card.rankText(), card.name());
        }
        break;

    case kSwapRolloverRightSkill0: case kSwapRolloverRightSkill1:
    case kSwapRolloverRightSkill2: case kSwapRolloverRightSkill3:
    case kSwapRolloverRightSkill4: case kSwapRolloverRightSkill5:
    case kSwapRolloverRightSkill6: case kSwapRolloverRightSkill7:
        index = codeY - kSwapRolloverRightSkill0;
        if (m_skills[1][index].current(m_heroes[1])) {
            const Era::SkillCard& card = m_skills[1][index];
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

    default:
        strcpy(gText, "");
        break;
    }

    m_parent->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                             kSwapStatusText, reinterpret_cast<intptr_t>(gText));
    m_parent->DrawWindow(false, kSwapStatusBar, kSwapStatusText);
    gpWindowManager->UpdateScreen(4, 578, 724, 18);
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
#if HOMM3_FIX_BUGS && !defined(_CPPLIB_VER)
    gpGame->heroPool[update->m_leftHero.id].receive(update->m_leftHero);
    gpGame->heroPool[update->m_rightHero.id].receive(update->m_rightHero);
#else
    gpGame->heroPool[update->m_leftHero.id] = update->m_leftHero;
    gpGame->heroPool[update->m_rightHero.id] = update->m_rightHero;
#endif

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
