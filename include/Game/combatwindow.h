#ifndef HOMM3_COMBATWINDOW_H
#define HOMM3_COMBATWINDOW_H

#include <string>

#include "fixed_ints.h"
#include "window.h"

class TSubWindow;
class TCombatCreatureSubWindow;
class TCombatHeroSubWindow;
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
    void createCreaturePanels(i32 left, i32 right);
public:
    void scroll_rollover(i32 delta);
    static i32 scroll_up(message& msg);
    static i32 scroll_down(message& msg);
    TCombatWindow(bool do_placement);
    void EndPlacementPhase();
    void resetCreaturePanels();
    void combat_message(const char* new_text, bool keep,
                        bool priority);
    void DrawChatText(bool update);
    void DrawChatEdit(bool update);
    void OnChatActivate(bool active);
};

#endif
