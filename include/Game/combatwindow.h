#ifndef HOMM3_COMBATWINDOW_H
#define HOMM3_COMBATWINDOW_H

#include <string>

#include "fixed_ints.h"
#include "combatcontrolsubwindow.h"
#include "window.h"

class army;
class TSubWindow;
class TCombatCreatureSubWindow;
class TCombatHeroSubWindow;
class bitmapBackedTextWidget;
class border;
class textWidget;
class textEntryWidget;
class type_combat_sub_window;
struct message;
class Bitmap16Bit;

// The combat window owns the chat controls, a two-line battle log and
// separate information panels for the two sides.
class TCombatWindow : public heroWindow {
public:
    // Clicks on either the battlefield or the overlaid chat text go to
    // combatManager::ProcessCombatMsg.
    enum EWidgetIds {
        COMBAT_FIELD_ID = 0,
        COMBAT_CHAT_TEXT_ID = 1,
        COMBAT_CONTROL_BACKGROUND_ID = 0x7d0,
        COMBAT_SURRENDER_ID = 0x7d1,
        COMBAT_RETREAT_ID = 0x7d2,
        COMBAT_OPTIONS_ID = 0x7d3,
        COMBAT_AUTO_COMBAT_ID = 0x7d4,
        COMBAT_ROLLOVER_ID = 0x7d5,
        COMBAT_LOG_SCROLL_UP_ID = 0x7d6,
        COMBAT_LOG_SCROLL_DOWN_ID = 0x7d7,
        COMBAT_CAST_SPELL_ID = 0x7d8,
        COMBAT_WAIT_ID = 0x7d9,
        COMBAT_DEFEND_ID = 0x7da,
        COMBAT_ATTACK_CHOICE_ID = 0x7e4,
        COMBAT_PLACEMENT_NEXT_ID = 0x8fc,
        // The status line of a battle window taller than 600 pixels.
        COMBAT_STATUS_LINE_ID = 7000,
        COMBAT_END_PLACEMENT_ID = 0x7802
    };

    textEntryWidget* m_chatEdit;
    textWidget* m_chatWidget;
    std::vector<std::string*> m_combatMessages;
    // New messages occupy up to two lines for three seconds. The scroll
    // buttons still have access to the full combat history.
    i32 m_recentMessageLines;
    i32 m_combatMessageStart;
    u32 m_combatMessageTime;

    type_combat_sub_window* m_controlSubWindow;
    TCombatHeroSubWindow* m_heroSubWindows[2];
    // Verbose panels show stats and spells. Compact panels show just spells.
    enum ECreaturePanel {
        VERBOSE_LEFT = 0,
        VERBOSE_RIGHT = 1,
        COMPACT_LEFT = 2,
        COMPACT_RIGHT = 3,
        CREATURE_PANEL_COUNT = 4
    };
    TCombatCreatureSubWindow* m_creatureSubWindows[CREATURE_PANEL_COUNT];

    virtual ~TCombatWindow();
    virtual void Close(bool update);
    virtual void handle_widget_hover(widget* current_widget);
    virtual void DrawWindow(bool update, i32 low = MIN_WIDGET_ID,
                            i32 high = MAX_WIDGET_ID);
    void ClearCombatMessages();
    static i32 convertID2HelpID(i32 id);
    bool ProcessRightSelect(const message& msg);
    void set_rollover(const char* new_text);
private:
    void show_messages(i32 start);
    void PlaceChatEdit();
    void createCreaturePanels();
public:
    void scroll_rollover(i32 delta);
    static i32 scroll_up(message& msg);
    static i32 scroll_down(message& msg);
    TCombatWindow(bool do_placement);
    void EndPlacementPhase();

    // The layout of the panel (combatcontrolsubwindow.h) and the window's
    // height with it. The HD edition on a screen at least 664 pixels high
    // chooses between the status line and the battle queue by the
    // UI.Battle.Queue setting; on a lower screen it has only its tidier
    // bars.
    static ECombatPanelLayout ChooseLayout();
    static i32 WindowHeight(ECombatPanelLayout layout);
    static void PlaceBattleWindow(ECombatPanelLayout layout);
    ECombatPanelLayout m_layout;
    // The battle had a tactics phase: its first round is turn 1, not 0.
    bool m_hadPlacement;

    // The battle queue follows the turns: called after each action, when
    // placement ends and when the queue is switched on.
    void UpdateBattleQueue();
    // The queue's place in the HD layouts is switched with Z and in the
    // combat options; the setting is kept.
    bool CanShowBattleQueue() const;
    void SetBattleQueueShown(bool shown);
    // Hover and right click on the queue, seen before the battle's own
    // handling, on every player's turn. True when the message is used.
    bool HandleQueueMessage(message& msg);
    // The stack of the queue cell at a point of the window, or NULL.
    army* QueueStackAt(i32 windowX, i32 windowY) const;

    // The HD edition on a screen at least 956 pixels wide puts the hero
    // and creature panels beside the battle window, and can keep both
    // heroes' panels up all battle (UI.Battle.ShowAlwaysHeroInfo, I).
    static bool HeroPanelsBeside();
    bool HeroPanelsAlways() const;
    // Show or refresh the heroes' panels while they stay up.
    void ShowHeroPanels();
    void SetHeroPanelsAlways(bool always);
    // A queue cell is under the pointer: the stack it shows stays
    // highlighted on the battlefield.
    bool m_queueHovered;

    // The status line of the taller panels: help for what the pointer is
    // on and, with the queue, the latest message (combat_message without
    // keep, handle_widget_hover). NULL in the 44-pixel panels.
    bitmapBackedTextWidget* m_statusLine;
    // Each logged message of the battle as one line, for the log window.
    std::vector<std::string> m_combatLog;
    void SetStatusText(const char* text);
    // The combat log window: H, the log button of the queue layout, or a
    // click on the message area. The HD edition has it on every screen.
    bool HasCombatLog() const;
    void ShowCombatLog();
    // On a screen too low for the taller panels the mouse wheel moves the
    // panel's two message lines.
    bool WheelScrollsMessages() const;
    // The message area, the panel's or the status line with the queue,
    // as a button that opens the log (COMBAT_LOG_AREA_ID).
    border* m_messageArea;
private:
    void PlaceStatusLine();
public:
    // Make the creature panels anew, for other contents (Era::panelExtended).
    void resetCreaturePanels();
    void combat_message(const char* new_text, bool keep,
                        bool priority);
    void DrawChatText(bool update);
    void DrawChatEdit(bool update);
    void OnChatActivate(bool active);
};

#endif
