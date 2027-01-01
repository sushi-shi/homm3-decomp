#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "artifact.h"
#include "kb.h"
#include "misc.h"
#include "swapmgr.h"
#include "winmgr.h"
#include "era_rules.h"
#include "era.h"
#include "era_frame.h"
#include "era_picker.h"
#include "era_repairs.h"

#include <vector>

// Interface_ArtifactsQuickSwitching.era of the Game Enhancement Mod: the middle
// mouse button, or Shift with the left one, on a slot of the hero window or the
// exchange window shows what fits it in the backpack.
namespace Era {
// Highest price first, then scrolls by level and their untrained AI value.
// Equal values retain backpack order.
static bool stands_before(const type_artifact& a, const type_artifact& b)
{
    const bool scroll = a.type == eArtifactSpellScroll;
    if (scroll != (b.type == eArtifactSpellScroll))
        return !scroll;
    if (!scroll)
        return akArtifactTraits[a.type].m_cost > akArtifactTraits[b.type].m_cost;
    if (akSpellTraits[a.spell].m_level != akSpellTraits[b.spell].m_level)
        return akSpellTraits[a.spell].m_level > akSpellTraits[b.spell].m_level;
    return akSpellTraits[a.spell].m_AI_value[eMasteryNone] > akSpellTraits[b.spell].m_AI_value[eMasteryNone];
}

int pickerItems(hero& who, int slot, std::vector<type_artifact>& items)
{
    items.clear();
    int scrolls = 0;
    int i;
    for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
        const type_artifact one = who.get_backpack(i);
        if (one.type == eArtifactSpellScroll && unsigned(one.spell) >= kNumSpells)
            continue;
        if (one.type == eArtifactNone || !who.canReplaceArtifactInSlot(one.type, slot))
            continue;
        scrolls += one.type == eArtifactSpellScroll;
        std::vector<type_artifact>::iterator at = items.end();
        while (at != items.begin() && stands_before(one, at[-1]))
            --at;
        items.insert(at, one);
    }
    return scrolls;
}

// Up to eight pictures in a row. The scrolls start a row of their own.
//
//   slot of the hero
//     +--------------------+
//     | [a] [a] [a] ... [a]|  38 + 46 for each column
//     | [a] [a]            |  38 + 46 for each row
//     | [s] [s] [s]        |
//     +--------------------+
class PickerWindow : public FrameWindow {
    enum { Columns = 8, Step = 46, Margin = 38, First = 20, First_item = 1 };
    hero& m_who;
    TArtifactSlot m_slot;
    const std::vector<type_artifact>& m_items;
    bool m_changed;

    static int columns(int plain, int scrolls) { return min(int(Columns), max(plain, scrolls)); }
    static int rows(int count) { return (count + Columns - 1) / Columns; }

    // Puts the artifact on. What was in the slot takes its place in the backpack.
    bool wear(const type_artifact& chosen)
    {
        int at;
        for (at = 0; at < HERO_BACKPACK_CAPACITY; ++at)
            if (m_who.get_backpack(at).type == chosen.type && m_who.get_backpack(at).spell == chosen.spell)
                break;
        if (at == HERO_BACKPACK_CAPACITY || !m_who.canReplaceArtifactInSlot(chosen.type, m_slot))
            return false;
        const type_artifact item = chosen;
        const type_artifact old = m_who.get_artifact(m_slot);
        if (old.type != eArtifactNone)
            m_who.remove_artifact(m_slot);
        if (!m_who.equip_artifact(item, m_slot)) {
            if (old.type != eArtifactNone)
                m_who.equip_artifact(old, m_slot);
            return false;
        }
        m_who.remove_backpack_artifact(short(at));
        if (old.type != eArtifactNone && !m_who.add_to_backpack(old, at)) {
            m_who.remove_artifact(m_slot);
            m_who.equip_artifact(old, m_slot);
            m_who.add_to_backpack(item, at);
            return false;
        }
        clickSound();
        return true;
    }

public:
    PickerWindow(hero& who, TArtifactSlot slot, const std::vector<type_artifact>& items, int scrolls,
                 int left, int top)
        : FrameWindow(left, top, Margin + Step * columns(items.size() - scrolls, scrolls),
                      Margin + Step * (rows(items.size() - scrolls) + rows(scrolls))),
          m_who(who), m_slot(slot), m_items(items), m_changed(false)
    {
        x = min(x, SCREEN_WIDTH - width - 5);
        y = min(y, SCREEN_HEIGHT - height - 5);
        frame(gpGame->GetLocalPlayerGamePos(), false);
        havePicture("artifact picker", "artslot.pcx", false);
        const int plain = items.size() - scrolls;
        for (int i = 0; i < int(items.size()); ++i) {
            const int place = i < plain ? i : i - plain;
            const int line = place / Columns + (i < plain ? 0 : rows(plain));
            const int itemX = First + place % Columns * Step, itemY = First + line * Step;
            append(new bitmapBorder(itemX - 2, itemY - 2, 47, 47, First_item + i, "artslot.pcx",
                                    widget::BITMAP_BORDER));
            append(new iconWidget(itemX, itemY, 44, 44, First_item + i, "artifact.def", items[i].type));
        }
    }

    virtual int handle_message(message& msg)
    {
        const int item = msg.codeY - First_item;
        if (msg.id == MESSAGE_LEFT_BUTTON_DOWN || msg.id == MESSAGE_RIGHT_BUTTON_DOWN ||
            (msg.id == MESSAGE_MIDDLE_BUTTON && msg.codeX == WM_MBUTTONDOWN))
            return finish(msg, DIALOG_RETURN_CANCEL);
        if (msg.id != MESSAGE_WIDGET ||
            (msg.codeX != widget::WIDGET_SELECT && msg.codeX != widget::WIDGET_RIGHT_SELECT))
            return MESSAGE_DISPATCH_CONSUME;
        if (unsigned(item) >= m_items.size())
            return finish(msg, DIALOG_RETURN_CANCEL);
        const type_artifact& picked = m_items[item];
        if (msg.codeX == widget::WIDGET_SELECT) {
            m_changed = wear(picked);
            return m_changed ? finish(msg, DIALOG_RETURN_OK) : MESSAGE_DISPATCH_CONSUME;
        }
        const bool scroll = picked.type == eArtifactSpellScroll;
        NormalDialog(picked.get_description(&m_who).c_str(), NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER,
                     scroll ? RES_SPELL : RES_ARTIFACT, scroll ? int(picked.spell) : int(picked.type));
        return MESSAGE_DISPATCH_CONSUME;
    }

    // Whether the hero wears something else now.
    bool pick()
    {
        show();
        return m_changed;
    }
};

bool pickerOn()
{
    return setting(World::SettingArtifactPicker) != 0;
}

bool pickerClick(const message& msg)
{
    if (!pickerOn())
        return false;
    return (msg.id == MESSAGE_MIDDLE_BUTTON && msg.codeX == WM_MBUTTONUP) ||
        (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_SELECT && msg.qualifier == MESSAGE_MODIFIER_SHIFT);
}

PickerAnswer pickArtifact(heroWindow& window, int item, hero* who, int slot)
{
    if (!who || unsigned(slot) >= kNumArtifactSlots || who->playerOwner != gpGame->GetLocalPlayerGamePos())
        return PickerNotAsked;
    // Both calls (0x100026AA and 0x10001366) use the button sample
    // selected in the player's system options, at the volume of a button.
    clickSound();
    std::vector<type_artifact> items;
    const int scrolls = pickerItems(*who, slot, items);
    const widget* place = window.GetWidget(item);
    if (items.empty() || !place)
        return PickerSame;
    PickerWindow picker(*who, TArtifactSlot(slot), items, scrolls,
                        window.x + place->x - 22, window.y + place->y + 30);
    return picker.pick() ? PickerChanged : PickerSame;
}
}
