#ifndef HOMM3_ERA_BATTLE_PANEL_H
#define HOMM3_ERA_BATTLE_PANEL_H

#include "spell_type.h"

#include <string>
#include <vector>

class army;
class hero;
class textWidget;
class widget;

namespace Era {

// What "Interface_EnhancedCreatureInformation.era" adds to a panel beside the battlefield.
// The panel owns its widgets; the parts only remember which are theirs.
struct PanelParts;

struct PanelNumbers {
    enum Line { HealthLeft, Dead, State, Retaliations, Shots, Casts, LineCount };
    std::string text[LineCount];

    explicit PanelNumbers(const army& stack);
};

// The panel and the creature window take the spells in opposite orders.
// The window has one column and a button for the full list if it overflows.
struct StackSpells {
    enum View { Panel, Window };
    enum { PanelSlots = 12, ColumnSlots = 6 };
    int count;
    SpellID spells[kNumSpellsAndCreatureEffects];

    StackSpells(const army& stack, View view);
    int inColumn() const { return count > ColumnSlots ? ColumnSlots - 1 : count; }
};

// The place of the panel, before it is made. The one with numbers grows up and down.
int panelTop(int y, bool numbers);
int panelHeight(int height, bool numbers);
// Adds the parts to the widgets of a new panel. NULL if the panel stays as the game has it.
PanelParts* extendPanel(std::vector<widget*>& widgets, bool numbers);
void releasePanel(PanelParts* parts);
void fillPanel(PanelParts* parts, const army& stack, const hero* owner);
// The panel has just made all its widgets visible.
void showPanel(PanelParts* parts);

// Gives an item the hint and the text of a spell that works on the stack. The result is the
// number of its rounds, "" for a spell that lasts until something happens.
std::string describeSpell(widget& item, const army& stack, int spell);
// The duration takes its hint from the icon. An empty label must not capture the mouse.
void setSpellRounds(textWidget& label, const widget& icon, const std::string& rounds);

}

#endif
