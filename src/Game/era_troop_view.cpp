#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "army.h"
#include "armygrp.h"
#include "creaturetype.h"
#include "cmbtmgr.h"
#include "message.h"
#include "resourcemanager.h"
#include "widget.h"
#include "window.h"
#include "era.h"
#include "era_none.h"
#include "era_battle_hooks.h"
#include "era_changes.h"
#include "era_creatures.h"
#include "era_hooks.h"
#include "era_input.h"
#include "era_settings.h"
#include "era_troop_view.h"
#include "era_world_impl.h"
#include "bridge.h"

#include <stdio.h>
#include <string.h>

namespace Era {

// The creature, how many there are, and the handles of the troop or the stack.
static bool identify(const CreatureSubject& subject, int& creature, int& count, int& troop, int& stack)
{
    creature = subject.unit;
    count = 1;
    troop = stack = CatalogIdNone;
    if (subject.fighter) {
        creature = subject.fighter->armyType;
        count = subject.fighter->numTroops;
        if (battleOpen())
            stack = stackHandle(subject.fighter);
    } else if (subject.group) {
        if (unsigned(subject.slot) >= armyGroup::ARMY_GROUP_SLOT_COUNT)
            return false;
        creature = subject.group->armies[subject.slot];
        count = subject.group->numTroops[subject.slot];
        troop = Troops::place(*subject.group, subject.slot);
    }
    return running() && unitAvailable(creature) && count >= 0;
}

bool creatureShown(const CreatureSubject& subject, std::vector<ViewPicture>& pictures)
{
    CreatureShown e = {0};
    if (!handles(onCreatureShown) || !identify(subject, e.creature, e.count, e.troop, e.stack))
        return false;
    CreatureShownResult r;
    memset(&r, 0, sizeof(r));
    if (!emit(e, r))
        return false;
    // CreateCreatureSkillsList (0x1000A120). Recruitment shows also what only
    // veterans can do.
    const bool all = settings().inactiveCreatureSkills || (!subject.group && !subject.fighter);
    for (int i = 0; settings().creatureSkills && i < sizeof(r.pictures) / sizeof(r.pictures[0]); ++i) {
        const CreaturePicture& one = r.pictures[i];
        if (!one.file[0] || (one.idle && !all) || !ResourceManager::PointToSpriteResource(one.file))
            continue;
        ViewPicture picture;
        picture.file = one.file;
        picture.frame = one.frame;
        picture.text = one.text;
        picture.hint = one.hint;
        pictures.push_back(picture);
    }
    return r.details != 0;
}

// ExpDetailedInfo (0x007645BB) of WoG's engine.
bool inspecting(const CreatureSubject& subject, bool popup)
{
    Inspecting e = {0};
    InspectingResult r = {0};
    if (!identify(subject, e.creature, e.count, e.troop, e.stack))
        return false;
    // CrExpBon::ShowInfo falls through at 0x724B49 for the figure of a hero
    // that nobody leads.
    if (!subject.fighter && figureUnit(e.creature))
        return true;
    if (!handles(onInspecting) || (subject.fighter && e.stack <= 0))
        return false;
    e.popup = popup;
    const bool answered = emit(e, r);
    World::settle();
    return answered && r.handled;
}

const char* abilities(const army& stack, const char* usual)
{
    static char text[1400];
    if (!battleOpen() || !combatManager::ValidHex(stack.gridIndex))
        return usual;
    memset(text, 0, sizeof(text));
    if (usual)
        strncpy(text, usual, sizeof(text) - 1);
    ScreenPlace at(BattleScreen, TargetField, stack.gridIndex);
    at.id = stack.armyType;
    at.amount = stack.numTroops;
    at.who = unsigned(stack.group) < combatManager::NUM_SIDES ? gpCombatManager->Heroes[stack.group] : NULL;
    return describing(at, true, text, sizeof(text)) ? text : usual;
}

// Exp2String (crexpo.cpp:53) ends even an empty line with LF. ShowNumberMid
// raises the label by 16, but Verd10B has 17 rows. The number therefore sits
// one pixel below an unmarked one, for every stack size.
static void putMarks(heroWindow& window, int label, const std::string& marks, char* text)
{
    enum { LineHeight = 16, OneLine = 24 };
    widget* at = window.GetWidget(label);
    if (!at)
        return;
    const bool tall = at->height > OneLine;
    if (tall == marks.empty()) {
        at->y += tall ? LineHeight : -LineHeight;
        at->height += tall ? -LineHeight : LineHeight;
    }
    if (!marks.empty())
        strcpy(text, (marks + "\n" + text).c_str());
}

static std::string marksOf(const CreatureSubject& subject)
{
    CountShown e = {0};
    CountShownResult r;
    memset(&r, 0, sizeof(r));
    if (!identify(subject, e.creature, e.count, e.troop, e.stack) || !emit(e, r))
        return "";
    return r.marks;
}

void showCount(heroWindow& window, int label, const armyGroup& group, int slot, char* text)
{
    if (!handles(onCountShown))
        return;
    CreatureSubject subject;
    subject.group = const_cast<armyGroup*>(&group);
    subject.slot = slot;
    putMarks(window, label, Troops::place(group, slot) < 0 ? std::string() : marksOf(subject), text);
}

void showCount(heroWindow& window, int label, const CreatureSubject& subject)
{
    if (!handles(onCountShown) || !window.GetWidget(label))
        return;
    const std::string marks = marksOf(subject);
    if (marks.empty())
        return;
    char text[256];
    sprintf(text, "%d", subject.fighter ? int(subject.fighter->numTroops)
                        : subject.group ? int(subject.group->numTroops[subject.slot]) : 1);
    putMarks(window, label, marks, text);
    window.BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, label, reinterpret_cast<int>(text));
}

bool dismissing(const armyGroup& group, int slot)
{
    const int place = Troops::place(group, slot);
    if (place < 0 || !handles(onDismissing))
        return true;
    Dismissing e = {0};
    DismissingResult r = {0};
    e.troop = place;
    return !emit(e, r) || !r.refused;
}

StackSelection::StackSelection(const armyGroup* group, int slot)
    : m_group(group), m_slot(slot), m_place(CatalogIdNone), m_owner(NO_PLAYER), m_generation(0),
      m_unit(eCreatureNone), m_count(0)
{
    if (!group || unsigned(slot) >= armyGroup::ARMY_GROUP_SLOT_COUNT || !plugins())
        return;
    TroopSlot troops[armyGroup::ARMY_GROUP_SLOT_COUNT];
    if (!snapshotArmy(troops, *group)) {
        m_generation = NotSet;
        return;
    }
    m_place = Troops::place(*group, slot);
    m_owner = troops[slot].owner;
    m_generation = troops[slot].generation;
    m_unit = group->armies[slot];
    m_count = group->numTroops[slot];
}

// Look again at an empty destination too. A hero can change hands or a stack
// be replaced with identical troops while the dialog is open.
bool StackSelection::current(const armyGroup* group, int slot) const
{
    if (!plugins())
        return true;
    if (!group || group != m_group || slot != m_slot || m_generation < 0)
        return false;
    const StackSelection live(group, slot);
    return m_place == live.m_place && m_owner == live.m_owner && m_generation == live.m_generation &&
           m_unit == live.m_unit && m_count == live.m_count;
}

static const Troops::Load* s_parts;
const Troops::Load* splitParts() { return s_parts; }

SplitHint::SplitHint(const armyGroup& source, int from, const armyGroup& target, int to)
    : m_left(&source, from), m_right(&target, to), m_from(Troops::look(source, from)), m_to(Troops::look(target, to))
{
}

bool SplitHint::confirm(armyGroup& source, int from, armyGroup& target, int to, int right) const
{
    if (!plugins())
        return true;
    return m_left.current(&source, from) && m_right.current(&target, to) &&
           m_from.values == Troops::look(source, from).values && m_to.values == Troops::look(target, to).values &&
           Troops::transfer(source, from, target, to, right);
}

void SplitHint::show(heroWindow& window, int label, int left, int right) const
{
    if (!plugins())
        return;
    SplittingResult r;
    memset(&r, 0, sizeof(r));
    Troops::Load parts[Troops::Ends];
    if (handles(onSplitting) && m_left.place() >= 0 &&
        Troops::split(m_from, m_to, left, right, m_left.unit(), false, parts)) {
        Splitting e = {0};
        e.source = m_left.place();
        e.left = left;
        e.right = right;
        const Troops::Load* const outer = s_parts;
        s_parts = parts;
        emit(e, r);
        s_parts = outer;
    }
    window.BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, label, reinterpret_cast<int>(r.text));
}
}
