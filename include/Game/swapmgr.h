#ifndef HOMM3_SWAPMGR_H
#define HOMM3_SWAPMGR_H

#include "basemgr.h"
#include "hero.h"
#include "netmsg.h"
#include "remote.h"
#include "window.h"

class Bitmap816;
class bitmapBorder;
class button;
class message;

class CSwapManagerChatEdit : public CGameChatEdit {
public:
    CSwapManagerChatEdit(int textWidgetX, int textWidgetY, int w, int h, int textSize,
                         char* text, char* fontName, font::TColor color,
                         font::EJustify justification, char* backgroundIcon,
                         int backgroundFrame, int textWidgetId, int textWidgetStyle,
                         int readType, int insetX, int insetY);
    virtual void SendChat(const char* text, int toWho);
};

class TSwapWindow : public heroWindow {
public:
    textWidget* m_chatText;  // chat transcript consumed by CChatManager
    CSwapManagerChatEdit* m_chatEdit;  // rollover suppressed while focused
    bitmapBorder* m_leftArrow;  // left-army count arrow
    bitmapBorder* m_rightArrow;  // right-army count arrow
    button* m_receiveButton;        // transfer control
    int m_field60;

    TSwapWindow(hero** heroes);
    virtual ~TSwapWindow();
    void UpdateArrows();
};

enum ESwapSelectSide {
    kSwapSelectLeft = 0,
    kSwapSelectRight = 1,
};

enum ESwapWidgetId {
    kSwapLeftQuestLog = 0x55,
    kSwapRightQuestLog = 0x56,
    kSwapLeftBackpackLeft = 0x63,
    kSwapRightBackpackLeft = 0x64,
    kSwapLeftBackpackRight = 0x65,
    kSwapRightBackpackRight = 0x66,
    kSwapSplitLeft = 0x67,
    kSwapSplitRight = 0x68,
    kSwapLeftArtifactUnderlay0 = 0x96,
    kSwapReceiveFromAlly = 0x12e,
    kSwapTradeRequestDone = 0x7800,
};

// SetRolloverText's complete dispatch domain. The ordinal
// kSwapRolloverStat145 keeps its number: no constructor widget carries it.
enum ESwapRolloverWidgetId {
    kSwapRolloverHeroLeft = 1,
    kSwapRolloverHeroRight,
    kSwapRolloverLeftPrimary0,
    kSwapRolloverLeftPrimary1,
    kSwapRolloverLeftPrimary2,
    kSwapRolloverLeftPrimary3,
    kSwapRolloverRightPrimary0 = 8,
    kSwapRolloverRightPrimary1,
    kSwapRolloverRightPrimary2,
    kSwapRolloverRightPrimary3,
    kSwapRolloverLeftArmy0 = 13,
    kSwapRolloverLeftArmy1,
    kSwapRolloverLeftArmy2,
    kSwapRolloverLeftArmy3,
    kSwapRolloverLeftArmy4,
    kSwapRolloverLeftArmy5,
    kSwapRolloverLeftArmy6,
    kSwapRolloverRightArmy0,
    kSwapRolloverRightArmy1,
    kSwapRolloverRightArmy2,
    kSwapRolloverRightArmy3,
    kSwapRolloverRightArmy4,
    kSwapRolloverRightArmy5,
    kSwapRolloverRightArmy6,
    kSwapRolloverLeftArtifact0,
    kSwapRolloverLeftArtifact1,
    kSwapRolloverLeftArtifact2,
    kSwapRolloverLeftArtifact3,
    kSwapRolloverLeftArtifact4,
    kSwapRolloverLeftArtifact5,
    kSwapRolloverLeftArtifact6,
    kSwapRolloverLeftArtifact7,
    kSwapRolloverLeftArtifact8,
    kSwapRolloverLeftArtifact9,
    kSwapRolloverLeftArtifact10,
    kSwapRolloverLeftArtifact11,
    kSwapRolloverLeftArtifact12,
    kSwapRolloverLeftArtifact13,
    kSwapRolloverLeftArtifact14,
    kSwapRolloverLeftArtifact15,
    kSwapRolloverLeftArtifact16,
    kSwapRolloverLeftArtifact17,
    kSwapRolloverLeftArtifact18,
    kSwapRolloverRightArtifact0,
    kSwapRolloverRightArtifact1,
    kSwapRolloverRightArtifact2,
    kSwapRolloverRightArtifact3,
    kSwapRolloverRightArtifact4,
    kSwapRolloverRightArtifact5,
    kSwapRolloverRightArtifact6,
    kSwapRolloverRightArtifact7,
    kSwapRolloverRightArtifact8,
    kSwapRolloverRightArtifact9,
    kSwapRolloverRightArtifact10,
    kSwapRolloverRightArtifact11,
    kSwapRolloverRightArtifact12,
    kSwapRolloverRightArtifact13,
    kSwapRolloverRightArtifact14,
    kSwapRolloverRightArtifact15,
    kSwapRolloverRightArtifact16,
    kSwapRolloverRightArtifact17,
    kSwapRolloverRightArtifact18,
    kSwapRolloverLeftArmyCount0 = 65,
    kSwapRolloverLeftArmyCount1,
    kSwapRolloverLeftArmyCount2,
    kSwapRolloverLeftArmyCount3,
    kSwapRolloverLeftArmyCount4,
    kSwapRolloverLeftArmyCount5,
    kSwapRolloverLeftArmyCount6,
    kSwapRolloverRightArmyCount0,
    kSwapRolloverRightArmyCount1,
    kSwapRolloverRightArmyCount2,
    kSwapRolloverRightArmyCount3,
    kSwapRolloverRightArmyCount4,
    kSwapRolloverRightArmyCount5,
    kSwapRolloverRightArmyCount6,
    kSwapRolloverQuestLogLeft = 85,
    kSwapRolloverQuestLogRight,
    kSwapRolloverLeftBackpack0 = 89,
    kSwapRolloverLeftBackpack1,
    kSwapRolloverLeftBackpack2,
    kSwapRolloverLeftBackpack3,
    kSwapRolloverLeftBackpack4,
    kSwapRolloverRightBackpack0,
    kSwapRolloverRightBackpack1,
    kSwapRolloverRightBackpack2,
    kSwapRolloverRightBackpack3,
    kSwapRolloverRightBackpack4,
    kSwapRolloverSplitLeft = 103,
    kSwapRolloverSplitRight,
    kSwapRolloverSpecialtyLeft,
    kSwapRolloverSpecialtyRight,
    kSwapRolloverMoraleLeft,
    kSwapRolloverMoraleRight,
    kSwapRolloverLuckLeft,
    kSwapRolloverLuckRight,
    kSwapRolloverExperienceLeft,
    kSwapRolloverExperienceRight,
    kSwapRolloverSpellPointsLeft,
    kSwapRolloverSpellPointsRight,
    kSwapRolloverPrimaryIcon0,
    kSwapRolloverPrimaryIcon1,
    kSwapRolloverPrimaryIcon2,
    kSwapRolloverPrimaryIcon3,
    kSwapRolloverStat145 = 145,
    kSwapRolloverLeftSkill0 = 200,
    kSwapRolloverLeftSkill1,
    kSwapRolloverLeftSkill2,
    kSwapRolloverLeftSkill3,
    kSwapRolloverLeftSkill4,
    kSwapRolloverLeftSkill5,
    kSwapRolloverLeftSkill6,
    kSwapRolloverLeftSkill7,
    kSwapRolloverRightSkill0,
    kSwapRolloverRightSkill1,
    kSwapRolloverRightSkill2,
    kSwapRolloverRightSkill3,
    kSwapRolloverRightSkill4,
    kSwapRolloverRightSkill5,
    kSwapRolloverRightSkill6,
    kSwapRolloverRightSkill7,
    kSwapNoRefreshWidget = 300,
};

// Complete's campaign-only guard in handle_artifact_click: in the
// Armageddon's Blade campaign (CAMPAIGN_AB) only Gelu (eHeroGelu) may take
// the blade off in this map, the campaign's eighth.
enum EArmageddonsBladeCampaignGuard {
    ARMAGEDDONS_BLADE_MAP = 7
};

class CTradeRequestDoneMsg : public CNetMsg {
public:
    CTradeRequestDoneMsg();
};

class CGiveMeStuffMsg : public CNetMsg {
public:
    CGiveMeStuffMsg();
};

class CHeroUpdateMsg : public CNetMsg {
public:
    hero m_leftHero;
    hero m_rightHero;

    CHeroUpdateMsg(hero* left, hero* right);
};

class swapManager : public baseManager {
public:
    TSwapWindow* m_parent;
    Bitmap816* m_border;

    hero* m_heroes[2];

public:
    // Two-stage army selection.
    int m_sourceHeroIndex;            // selection state (all -1 at construction)
    int m_destinationHeroIndex;
    int m_sourceArmySlot;
    int m_destinationArmySlot;
    // HandleMonster tests it, clears it when the source is selected, and
    // then accepts the destination. DrawSelector paints the selected
    // stack only when this word is zero.
    int m_armySelectionPending;
    bool m_humanPlayerTrade;  // two-human cross-owner network trade
    // UpdateArrows points away from our hero while set; CanModHero prevents editing during the receiving
    // phase.
    bool m_givingToAlly;  // default 1; giver/receiver phase in a human trade
    CNetMsgHandler* m_previousNetMsgHandler;
    CNetMsgHandler* m_netMsgHandler;

    swapManager(hero* leftHero, hero* rightHero);
public:
    void Reset();
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);
    int DrawSwapWin();
    inline bool IsLeftHero();
    inline bool IsRightHero();
    inline hero* GetOtherHero();
    hero* GetOurHero();
    void DrawSelector();
    void SendHeroUpdate();
    int ExitSwapManager(message& msg);
    void swap_side();
    void OnChatUpdate();
    void update_artifact_widget(long id, TArtifact artifact);
    void UpdateSlot(int iHero, TArtifactSlot slot);
    void update_all_slots();
    void UpdateBackpackItem(int iHero, int i);
    void UpdateBackpack(int iHero);
private:
    void HandleMonster(int iHero, int iMonster, int bRightMouse, bool bShift);
    void handle_artifact_click(long side, long id, bool right_click);
    void handle_backpack_click(long side, long id, bool right_click);

public:
    void SwapMons();
    void ViewMon();
    void SetRolloverText(int codeY);
    void Update();
    void HandleHeroUpdateMsg(CNetMsg* pNetMsg);
    void OnWidgetDeselect(message& msg, int& exitFlag);
    void OnReceiveFromAlly();
    void OnGiveMeStuffMsg();
    bool CanModHero(int hero);
};

#endif
