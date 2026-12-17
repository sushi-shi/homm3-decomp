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
struct message;
class Bitmap16Bit;

// gCombatWindowHelp (text.h) holds eleven interleaved rollover/right-click
// rows at retail 0x6a6968. The combat-window right-click handler consumes
// the same table as the combat sub-window constructors.

// Retail vtable 0x63d528 and Close independently prove the heroWindow base;
// combatManager::Open allocates the complete 0x8c-byte object. Close deletes
// the polymorphic combat-control subwindow at +0x70 before delegating to
// heroWindow::Close. DrawCreatureAndHeroSubwindows independently proves the
// two hero panels and four creature panels that fill the remaining tail.
class TCombatWindow : public heroWindow {
public:
    // The control bar's ids. combatManager's WIDGET_DESELECT arms give the
    // command buttons their roles; Dreamcast names none of them.
    enum EWidgetIds {
        // The battlefield border and the combat log text drawn over it
        // (the constructor's ids 0 and 1): a click on either is a click on
        // the battlefield.
        COMBAT_FIELD_ID = 0,
        COMBAT_LOG_ID = 1,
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
        COMBAT_PLACEMENT_NEXT_ID = 0x8fc,
        COMBAT_END_PLACEMENT_ID = 0x7802
    };

    // Project-inferred owner boundary for the complete data block. DC type
    // 0x43dc is only a forward declaration, so it supplies no access levels.
    // Keep the retail field order; callers borrow panels through the public
    // interface while the window owns chat, message history and panel lifetime.
    // combat_message and handle_widget_hover both follow this pointer to
    // textEntryWidget::bHasFocus at +0x6d. The constructor initially nulls
    // it; the concrete object is the combat chat editor.

    textEntryWidget* m_chatEdit;

    // DrawChatText and DrawFrame both load the same pointer at retail +0x50;
    // its DC counterpart is likewise the combat chat text widget.
    textWidget* m_chatWidget;
    // The four-word VC6 vector begins at +0x54; its pointer triplet at
    // +0x58/+0x5c/+0x60 is byte-proven by combat_message, scroll_rollover,
    // and the destructor.
    std::vector<std::string*> m_combatMessages;
    // Lines posted recently (each message adds 1 or 2, capped at 2),
    // shown at the log's foot until ClearCombatMessages drops them after
    // three seconds; hover text waits while any remain. The log's size
    // is m_combatMessages.size().
    int m_recentMessageLines;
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
private:
    void show_messages(long start);
public:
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
SIZE(TCombatWindow, 0x8c);

#endif  /* HOMM3_COMBATWINDOW_H */
