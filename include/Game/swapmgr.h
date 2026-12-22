#ifndef HOMM3_SWAPMGR_H
#define HOMM3_SWAPMGR_H

#include "basemgr.h"
#include "hero.h"
#include "window.h"

class Bitmap816;
class bitmapBorder;
class button;
class CNetMsg;
class CNetMsgHandler;
class CSwapManagerChatEdit;
struct message;

class TSwapWindow : public heroWindow {
public:
    textWidget* m_chatText;
    CSwapManagerChatEdit* m_chatEdit;

    // The trade arrow points from the giver to the receiver.
    bitmapBorder* m_leftArrow;
    bitmapBorder* m_rightArrow;
    button* m_receiveButton;
    int m_field60;  // The last four bytes are unused. Their type is unknown.

    TSwapWindow(hero* heroes[]);
    virtual ~TSwapWindow();
    void UpdateArrows();
    // The HD edition's controls are shown (HD data folder present).
    static bool HasHDControls();
    // The HD edition's taller window (800 x 626, 13 pixels above the
    // canvas) on screens at least 664 rows high with the high-resolution
    // layout.
    static bool HasTallLayout();
    // Enable the HD give buttons of the side the local player gives from.
    void EnableGiveButtons(int side, bool enable);
    // The faces of the move and artifact buttons follow the modifiers.
    bool ShowModifierFaces(int qualifier);

private:
    void ArrangeHDLayout(hero* heroes[], bool tall);
    void SetHDButtonEnabled(int id, bool enable);
};

enum {
    kSwapTallRaise = 13,
    kSwapTallExtraHeight = 26
};

enum ESwapSelectSide {
    kSwapSelectLeft = 0,
    kSwapSelectRight = 1,
};

// HandleMonster waits for a source stack, then a destination.
enum ESwapArmySelection {
    kSwapArmyAwaitingSource = -1,
    kSwapArmySourceSelected = 0,
};

// Equipment slots have a second icon underneath the clickable one.
// UpdateSlot uses both layers to highlight a legal drop target.
enum ESwapWidgetId {
    kSwapLeftExperience = 0x51,
    kSwapRightExperience,
    kSwapLeftSpellPoints,
    kSwapRightSpellPoints,
    kSwapLeftQuestLog = 0x55,
    kSwapRightQuestLog = 0x56,
    kSwapLeftHeroName,
    kSwapRightHeroName,
    kSwapLeftBackpackLeft = 0x63,
    kSwapRightBackpackLeft = 0x64,
    kSwapLeftBackpackRight = 0x65,
    kSwapRightBackpackRight = 0x66,
    kSwapSplitLeft = 0x67,
    kSwapSplitRight = 0x68,
    kSwapStatusBar = 0x7a,
    kSwapStatusText = 0x7b,
    kSwapLeftArtifactUnderlay0 = 0x96,
    kSwapRightArtifactUnderlay0 = kSwapLeftArtifactUnderlay0 + kNumArtifactSlots,
    kSwapChatEdit = 0x12c,
    kSwapChatText,
    kSwapReceiveFromAlly = 0x12e,
    kSwapTradeRequestDone = 0x7800,
};

// The HD edition's buttons. The move buttons sit under each army slot;
// the whole-army and artifact buttons between the two heroes.
enum ESwapHDWidgetId {
    kSwapGiveArmyRight = 400,
    kSwapExchangeArmies = 401,
    kSwapGiveArmyLeft = 402,
    kSwapMoveLeftStack0 = 430,
    kSwapMoveRightStack0 = 440,
    kSwapGiveArtifactsRight = 450,
    kSwapExchangeArtifacts = 451,
    kSwapGiveArtifactsLeft = 452,
    kSwapCloseSelectRight = 500,
    kSwapCloseSelectLeft = 501,
    kSwapLeftBackpackButton = 8000,
    kSwapRightBackpackButton = 8001
};

// The four primary skill icons sit between the two columns of values.
// Both columns of army icons also have a separate row of troop counts.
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
    kSwapRolloverSpecialtyLeft = 105,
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
};

// The eighth scenario of the Armageddon's Blade campaign.
enum EArmageddonsBladeCampaignGuard {
    ARMAGEDDONS_BLADE_MAP = 7
};

class swapManager HOMM3_FINAL : public baseManager {
public:
    TSwapWindow* m_parent;
    Bitmap816* m_border;
    hero* m_heroes[2];

    // Reset clears all four indices to -1.
    int m_sourceHeroIndex;
    int m_destinationHeroIndex;
    int m_sourceArmySlot;
    int m_destinationArmySlot;
    int m_armySelectionPending;

    // In a network trade between two humans, the giver sends updates.
    // The left hero gives first. Requesting items reverses the roles.
    bool m_humanPlayerTrade;
    bool m_givingToAlly;
    // Close and select the right hero (HD edition).
    bool m_selectRightHero;

    // Restore the previous handler when the trade window closes.
    CNetMsgHandler* m_previousNetMsgHandler;
    CNetMsgHandler* m_netMsgHandler;

    swapManager(hero* leftHero, hero* rightHero);
    void Reset();
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);
    int DrawSwapWin();
    bool IsLeftHero();
    bool IsRightHero();
    hero* GetOtherHero();
    hero* GetOurHero();
    void DrawSelector();
    void SendHeroUpdate();
    int ExitSwapManager(message& msg);
    void OnChatUpdate();
private:
    void SendTradeRequestDone();
    void update_artifact_widget(long id, TArtifact artifact);
    void UpdateSlot(int iHero, TArtifactSlot slot);
    void update_all_slots();
    void UpdateBackpackItem(int iHero, int i);
    void UpdateBackpack(int iHero);
    void HandleMonster(int iHero, int iMonster, int bRightMouse,
                       int qualifier);
    // The quick army management (armyshortcuts.h) on slot of a hero.
    bool DoArmyShortcut(int iHero, int slot, int qualifier);
    // Redraw both heroes after a change and send them to the other
    // player; the selection is gone.
    void Refresh();
    // The HD edition's buttons and modifier clicks on the dolls and
    // backpacks; each returns whether it took the message.
    bool OnHDButton(int id, int qualifier, int& exitFlag);
    bool OnHDArtifactClick(int side, int slot, int qualifier);
    bool OnHDBackpackClick(int side, int index, int qualifier);
    // The backpack window and the artifact picker of one hero; the wheel
    // over a hero's half turns that backpack; a middle click on a doll
    // slot opens the picker.
    void OpenBackpackWindow(int side);
    void OpenArtifactPicker(int side, int slot);
    bool OnHDWheel(const message& msg);
    // A right click on a backpack place of a hero the player may change.
    bool OnHDBackpackRightClick(int side, int index);
    bool OnHDMiddleRelease(const message& msg);
    // The status line text of an HD button, NULL for other widgets.
    const char* GetHDRolloverText(int codeY, int qualifier) const;
    void GiveArmy(int from);
    void MoveStackButton(int from, int slot, int qualifier);
    void GiveArtifacts(int from, int qualifier);
    void ExchangeArtifacts(int qualifier);
    bool CanModBoth();
    void handle_artifact_click(long side, long id, bool right_click);
    void handle_backpack_click(long side, long id, bool right_click);

public:
    void SwapMons();
    void ViewMon();
private:
    void SetRolloverText(int codeY, int qualifier);
public:
    void Update();
    void HandleHeroUpdateMsg(CNetMsg* pNetMsg);
    void OnWidgetDeselect(message& msg, int& exitFlag);
    void OnReceiveFromAlly();
    void OnGiveMeStuffMsg();
    bool CanModHero(int hero);
};

#endif
