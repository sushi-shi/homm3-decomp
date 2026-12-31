#ifndef HOMM3_SWAPMGR_H
#define HOMM3_SWAPMGR_H

#include "fixed_ints.h"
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
    i32 m_field60;  // The last four bytes are unused. Their type is unknown.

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
    void EnableGiveButtons(i32 side, bool enable);
    // The faces of the move and artifact buttons follow the modifiers; to
    // be called for every key.
    void ShowModifierFaces(i32 qualifier);

private:
    void ArrangeHDLayout(hero* heroes[], bool tall);
    void SetHDButtonEnabled(i32 id, bool enable);
    void ShowButtonFace(i32 id, i32 face);
};

enum {
    kSwapTallRaise = 13,
    kSwapTallExtraHeight = 26
};

enum ESwapSelectSide {
    kSwapSelectNone = -1,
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
    // The background and the trade arrows, which nothing looks up.
    kSwapDecoration = 0,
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

class swapManager final : public baseManager {
public:
    TSwapWindow* m_parent;
    Bitmap816* m_border;
    hero* m_heroes[2];
    Era::SkillCard m_skills[2][kNumSecSkillsPerHero];

    // Reset clears all four indices to -1.
    i32 m_sourceHeroIndex;
    i32 m_destinationHeroIndex;
    i32 m_sourceArmySlot;
    i32 m_destinationArmySlot;
    // -1 for no selection, 0 for an army slot. In Heroes II the same field
    // held the kind of the selected item, and 1 meant an artifact.
    i32 m_armySelectionPending;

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
    virtual i32 Open(i32 newPriority);
    virtual void Close();
    virtual i32 Main(message& msg);
    i32 DrawSwapWin();
    static void RefreshMeeting(const heroWindow* top);
    bool IsLeftHero();
    bool IsRightHero();
    hero* GetOtherHero();
    hero* GetOurHero();
    void DrawSelector();
    void SendHeroUpdate();
    i32 ExitSwapManager(message& msg);
    void OnChatUpdate();
private:
    void SendTradeRequestDone();
    void update_artifact_widget(i32 id, const type_artifact& artifact);
    void UpdateSlot(i32 iHero, TArtifactSlot slot);
    void update_all_slots();
    void updateSkillCards(i32 side);
    void UpdateBackpackItem(i32 iHero, i32 i);
    void UpdateBackpack(i32 iHero);
    void HandleMonster(i32 iHero, i32 iMonster, i32 bRightMouse,
                       i32 qualifier);
    // The quick army management (armyshortcuts.h) on slot of a hero.
    bool DoArmyShortcut(i32 iHero, i32 slot, i32 qualifier);
    // Redraw both heroes after a change and send them to the other
    // player; the selection is gone.
    void Refresh();
    // The HD edition's buttons and modifier clicks on the dolls and
    // backpacks; each returns whether it took the message.
    bool OnHDButton(i32 id, i32 qualifier, i32& exitFlag);
    bool OnHDArtifactClick(i32 side, i32 slot, i32 qualifier);
    bool OnHDBackpackClick(i32 side, i32 index, i32 qualifier);
    // The backpack window and the artifact picker of one hero; the wheel
    // over a hero's half turns that backpack; a middle click on a doll
    // slot opens the picker.
    void OpenBackpackWindow(i32 side);
    void OpenArtifactPicker(i32 side, i32 slot);
    bool OnHDWheel(const message& msg);
    // A right click on a backpack place of a hero the player may change.
    bool OnHDBackpackRightClick(i32 side, i32 index);
    bool OnHDMiddleRelease(const message& msg);
    // The status line follows the modifiers over an HD button.
    void UpdateHDRolloverText(i32 qualifier);
    // The status line text of an HD button, NULL for other widgets and for
    // the button under an empty slot.
    const char* GetHDRolloverText(i32 codeY, i32 qualifier) const;
    void GiveArmy(i32 from);
    void MoveStackButton(i32 from, i32 slot, i32 qualifier);
    void GiveArtifacts(i32 from, i32 qualifier);
    void ExchangeArtifacts(i32 qualifier);
    bool CanModBoth();
    void handle_artifact_click(i32 side, i32 id, bool right_click);
    void handle_backpack_click(i32 side, i32 id, bool right_click);

public:
    void SwapMons();
    void ViewMon();
private:
    void SetRolloverText(i32 codeY, i32 qualifier);
    void ShowRolloverText(const char* text);
public:
    void Update();
    void HandleHeroUpdateMsg(CNetMsg* pNetMsg);
    void OnWidgetDeselect(message& msg, i32& exitFlag);
    void OnReceiveFromAlly();
    void OnGiveMeStuffMsg();
    bool CanModHero(i32 hero);
};

#endif
