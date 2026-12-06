#ifndef HOMM3_COMBATWINDOW_H
#define HOMM3_COMBATWINDOW_H

#include <string>

#include "window.h"

class TSubWindow;
class TCombatCreatureSubWindow;
class TCombatHeroSubWindow;
class textWidget;
class textEntryWidget;
class type_combat_sub_window;
class message;
class Bitmap16Bit;

// gCombatWindowHelp (text.h) holds eleven interleaved rollover/right-click
// rows. The combat-window right-click handler consumes the same table as
// the combat sub-window constructors.

class TCombatWindow : public heroWindow {
public:
    enum EWidgetIds {
        COMBAT_LEFT_COMMAND_0_ID = 0x7d1,
        COMBAT_LEFT_COMMAND_1_ID = 0x7d2,
        COMBAT_LEFT_COMMAND_2_ID = 0x7d3,
        COMBAT_LEFT_COMMAND_3_ID = 0x7d4,
        COMBAT_ROLLOVER_ID = 0x7d5,
        COMBAT_LOG_SCROLL_UP_ID = 0x7d6,
        COMBAT_LOG_SCROLL_DOWN_ID = 0x7d7,
        COMBAT_RIGHT_COMMAND_0_ID = 0x7d8,
        COMBAT_RIGHT_COMMAND_1_ID = 0x7d9,
        COMBAT_RIGHT_COMMAND_2_ID = 0x7da,
        COMBAT_PLACEMENT_COMMAND_0_ID = 0x8fc,
        COMBAT_PLACEMENT_COMMAND_1_ID = 0x7802
    };

    textEntryWidget* m_chatEdit;

    textWidget* m_chatWidget;
    std::vector<std::string*> m_combatMessages;
    int m_combatMessageCount;
    int m_combatMessageStart;
    unsigned long m_combatMessageTime;

    type_combat_sub_window* m_controlSubWindow;
    TCombatHeroSubWindow* m_heroSubWindows[2];
    TCombatCreatureSubWindow* m_creatureSubWindows[4];

public:
    virtual ~TCombatWindow();
    virtual void Close(bool update);
    virtual void handle_widget_hover(widget* current_widget);
    virtual void DrawWindow(bool update, int low, int high);
    void ClearCombatMessages();
    static int convertID2HelpID(int id);
    bool ProcessRightSelect(const message& msg);
    void set_rollover(const char* new_text);
    void show_messages(long start);
    void scroll_rollover(long delta);
    static int scroll_up(message& msg);
    static int scroll_down(message& msg);
    TCombatWindow(bool do_placement);
    void EndPlacementPhase();
    void combat_message(const char* new_text, bool keep,
                        bool priority);
    void DrawChatText(bool update);
    void DrawChatEdit(bool update);
    void OnChatActivate(bool active);
};

#endif
