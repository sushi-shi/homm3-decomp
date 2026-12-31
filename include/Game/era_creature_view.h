#ifndef HOMM3_ERA_CREATURE_VIEW_H
#define HOMM3_ERA_CREATURE_VIEW_H

#include <string>
#include <vector>

#include "era_troop_view.h"

class army;
class button;
class hero;
class heroWindow;
class textWidget;
class widget;
struct message;

namespace Era {

// Who shows the window of a creature. Each has its own switch in the settings.
enum ViewPlace { BattleView, ArmyView, KindView };

// The F1 catalogue can open the recruitment window before a map starts.
bool nativeCreatureDialogs(ViewPlace place);

// Whether the window is the larger one of "Interface_EnhancedCreatureInformation.era".
bool viewEnlarged(ViewPlace place);

// Owned by the creature window. The enlarged view lays out the text with its skill icons.
textWidget* abilityText(const char* ability, ViewPlace place);

// The window with the settings of this plugin.
void creatureInfoOptions();

// The place for a creature's description and the pictures above it.
struct CreatureDescription {
    int left, top, width, height, alignment;
    CreatureDescription();
    // Size of the badges of a stack. Zero leaves their letters in the text.
    int badgeSize(int count, int& columns) const;
};

// The larger window. It takes the widgets that the game has made and gives them other places and
// pictures; those that it adds belong to the window as well.
class CreatureView {
    class Picture;
    struct ScrolledItem {
        widget* item;
        int offset;
        ScrolledItem(widget* part, int y) : item(part), offset(y) {}
    };
    class Scroller;
    friend class Scroller;

    heroWindow& m_window;
    const CreatureSubject m_subject;
    hero* const m_owner;
    const int m_creature;
    std::vector<Picture*> m_pictures;   // of the abilities
    textWidget* m_description;          // the full text when there are no ability pictures
    std::vector<textWidget*> m_lines;   // one widget for each line beneath the pictures
    std::vector<ScrolledItem> m_scrolled;
    Scroller* m_scroller;
    bool m_said;                        // whether its own window has a place for that
    bool m_closes;                      // with a button, a popup has none
    CreatureDescription m_area;
    std::vector<int> m_stops;           // a line of pictures or of text each
    bool m_ready;                       // the window has its widgets

    bool figure() const;
    void add(widget* item);
    void arrange(int player);
    void addBadges();
    void addDetails();
    void addSpells();
    void describe();
    void scrollTo(int position);

    CreatureView(const CreatureView&);
    void operator=(const CreatureView&);

public:
    // Before the widgets are added to the window. "owner" has the creature or is NULL.
    CreatureView(ViewPlace place, heroWindow& window, const CreatureSubject& subject, int creature, hero* owner);
    // A visible spell icon or duration identifies the stack for the full list.
    const army* effectTarget(int id) const;
    // True if the window handled the message.
    bool answer(message& msg);
};

}

#endif
