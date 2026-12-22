#include "text.h"
#include "includes.h"

#include <algorithm>
#include <stdio.h>
#include <string>
#include <vector>

#include "backpackwindow.h"

#include "advmgr_popup.h"
#include "armygrp.h"
#include "border.h"
#include "button.h"
#include "dialogbox.h"
#include "game.h"
#include "hdtext.h"
#include "hero.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "message.h"
#include "misc.h"
#include "screengeometry.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

namespace {

enum EBackpackWidgetId {
    BACKPACK_TITLE_ID = 1,
    BACKPACK_GRID_ID = 2,
    BACKPACK_STATUS_ID = 777,
    BACKPACK_PLACE_0_ID = 1000,
    BACKPACK_ITEM_0_ID = 2000,
    BACKPACK_FRAME_ID = 3000
};

// The grid's cells are 46 pixels apart, the picker's 47.
const int kBackpackColumns = 8;
const int kBackpackPitch = 46;
const int kPickerPitch = 47;
const int kPickerMargin = 18;

void AddToWindow(heroWindow& window, widget* added)
{
    window.Widgets.push_back(added);
    window.AddWidget(added, APPEND_PRIORITY);
}

// "Name" or, for a scroll, "Name. {Spell.}".
std::string GetItemName(const type_artifact& item)
{
    if (item.type == eArtifactSpellScroll)
        return format_string("%s. {%s.}", akArtifactTraits[item.type].m_name,
                             akSpellTraits[item.spell].m_name);
    return akArtifactTraits[item.type].m_name;
}

// The window closes with this result when the pointer clicks outside
// any of its widgets.
bool IsClickOutside(const message& msg)
{
    return msg.id == MESSAGE_LEFT_BUTTON_DOWN || msg.id == MESSAGE_RIGHT_BUTTON_DOWN;
}

//   +---------------------------------+
//   |            Backpack             |
//   |  +--+--+--+--+--+--+--+--+      |  64 places of 46 pixels,
//   |  |  |  |  |  |  |  |  |  |      |  row by row
//   |  ...                            |
//   |  status line                    |
//   +---------------------------------+
class TBackpackWindow : public CAdvPopup {
public:
    TBackpackWindow(int x, int y, hero& owner, bool dropShadow, bool anyTurn);
    virtual ~TBackpackWindow();

    virtual int WindowHandler(message& msg);
    int Result() const { return m_result; }

private:
    int EndWith(message& msg, int result);
    virtual textWidget* GetRolloverWidget();

    hero& m_owner;
    bool m_anyTurn;
    int m_result;
    textWidget* m_status;
};

TBackpackWindow::TBackpackWindow(int x, int y, hero& owner, bool dropShadow,
                                 bool anyTurn)
    : CAdvPopup(x, y, BACKPACK_WINDOW_WIDTH, BACKPACK_WINDOW_HEIGHT,
                SAVEBACK | (dropShadow ? DROP_SHADOW : 0)),
      m_owner(owner), m_anyTurn(anyTurn), m_result(BACKPACK_WINDOW_CLOSED)
{
    Widgets.reserve(2 * HERO_BACKPACK_CAPACITY + 40);
    AddDialogBoxFrame(*this, BACKPACK_FRAME_ID, gpGame->GetLocalPlayerGamePos());
    AddToWindow(*this, new textWidget(
        0, 18, width, 30, HDText("Backpack", "Backpack"), "bigfont.fnt",
        font::PRIMARY, BACKPACK_TITLE_ID, font::CENTER_JUSTIFIED));
    AddToWindow(*this, new bitmapBorder(
        18, 50, kBackpackColumns * kBackpackPitch + 1,
        kBackpackColumns * kBackpackPitch + 1, BACKPACK_GRID_ID, "BkPack.pcx",
        widget::BITMAP_BORDER));
    for (int place = 0; place < HERO_BACKPACK_CAPACITY; ++place) {
        const int column = place % kBackpackColumns;
        const int row = place / kBackpackColumns;
        AddToWindow(*this, new bitmapBorder(
            18 + column * kBackpackPitch, 50 + row * kBackpackPitch, 47, 47,
            BACKPACK_PLACE_0_ID + place, NULL, widget::BITMAP_BORDER));
        const type_artifact& item = owner.get_backpack(place);
        if (item.type == eArtifactNone)
            continue;
        iconWidget* icon = new iconWidget(
            20 + column * kBackpackPitch, 51 + row * kBackpackPitch, 44, 44,
            BACKPACK_ITEM_0_ID + place, "artifact.def", item.type);
        icon->set_help_text(GetItemName(item).c_str(), NULL, true);
        AddToWindow(*this, icon);
    }
    m_status = AddStatusLine(*this, 8, 433, 389, BACKPACK_STATUS_ID);
}

TBackpackWindow::~TBackpackWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

textWidget* TBackpackWindow::GetRolloverWidget()
{
    return m_status;
}

int TBackpackWindow::EndWith(message& msg, int result)
{
    m_result = result;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_END_DIALOG;
    msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

int TBackpackWindow::WindowHandler(message& msg)
{
    if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_RIGHT_SELECT
        && msg.codeY >= BACKPACK_ITEM_0_ID
        && msg.codeY < BACKPACK_ITEM_0_ID + HERO_BACKPACK_CAPACITY) {
        if (BackpackRightClick(m_owner, msg.codeY - BACKPACK_ITEM_0_ID))
            return EndWith(msg, BACKPACK_WINDOW_CHANGED);
        return MESSAGE_DISPATCH_CONSUME;
    }
    const int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    if (msg.id == MESSAGE_KEY_UP && msg.codeX == KEYCODE_ESCAPE)
        return EndWith(msg, BACKPACK_WINDOW_CLOSED);
    if (IsClickOutside(msg))
        return EndWith(msg, BACKPACK_WINDOW_CLOSED);
    if (msg.id != MESSAGE_WIDGET || msg.codeX != widget::WIDGET_SELECT)
        return 0;
    int place = -1;
    if (msg.codeY >= BACKPACK_PLACE_0_ID
        && msg.codeY < BACKPACK_PLACE_0_ID + HERO_BACKPACK_CAPACITY)
        place = msg.codeY - BACKPACK_PLACE_0_ID;
    else if (msg.codeY >= BACKPACK_ITEM_0_ID
             && msg.codeY < BACKPACK_ITEM_0_ID + HERO_BACKPACK_CAPACITY)
        place = msg.codeY - BACKPACK_ITEM_0_ID;
    if (place == -1)
        return EndWith(msg, BACKPACK_WINDOW_CLOSED);
    if (gpGame->GetLocalPlayer() != gpCurPlayer && !m_anyTurn)
        return MESSAGE_DISPATCH_CONSUME;
    return EndWith(msg, place);
}

// The picker: a box of cells, the items worth most first, the scrolls on
// rows of their own.
//
//   +--------------------------+
//   |  [art][art][art][art]    |   up to 8 cells of 47 pixels a row,
//   |  [scr][scr]              |   18 pixels of frame round them
//   +--------------------------+
struct TPickerItem {
    int place;
    type_artifact item;
};

bool ComesFirst(const TPickerItem& a, const TPickerItem& b)
{
    const bool aScroll = a.item.type == eArtifactSpellScroll;
    const bool bScroll = b.item.type == eArtifactSpellScroll;
    if (aScroll != bScroll)
        return !aScroll;
    if (!aScroll)
        return akArtifactTraits[a.item.type].m_cost > akArtifactTraits[b.item.type].m_cost;
    if (akSpellTraits[a.item.spell].m_level != akSpellTraits[b.item.spell].m_level)
        return akSpellTraits[a.item.spell].m_level > akSpellTraits[b.item.spell].m_level;
    return a.item.spell > b.item.spell;
}

class TArtifactPicker : public CAdvPopup {
public:
    TArtifactPicker(int x, int y, int width, int height, hero& owner,
                    const std::vector<TPickerItem>& items, int ordinaryCount);
    virtual ~TArtifactPicker();

    virtual int WindowHandler(message& msg);
    // The backpack place chosen, or -1.
    int Chosen() const { return m_chosen; }

private:
    int EndWith(message& msg);

    hero& m_owner;
    const std::vector<TPickerItem>& m_items;
    int m_chosen;
};

TArtifactPicker::TArtifactPicker(int x, int y, int width, int height, hero& owner,
                                 const std::vector<TPickerItem>& items,
                                 int ordinaryCount)
    : CAdvPopup(x, y, width, height, SAVEBACK | DROP_SHADOW),
      m_owner(owner), m_items(items), m_chosen(-1)
{
    Widgets.reserve(2 * items.size() + 40);
    AddDialogBoxFrame(*this, BACKPACK_FRAME_ID, gpGame->GetLocalPlayerGamePos());
    const int ordinaryRows = (ordinaryCount + kBackpackColumns - 1) / kBackpackColumns;
    for (int i = 0; i < int(items.size()); ++i) {
        const bool scroll = i >= ordinaryCount;
        const int cell = scroll ? i - ordinaryCount : i;
        const int column = cell % kBackpackColumns;
        const int row = cell / kBackpackColumns + (scroll ? ordinaryRows : 0);
        AddToWindow(*this, new bitmapBorder(
            kPickerMargin + column * kPickerPitch, kPickerMargin + row * kPickerPitch,
            kPickerPitch, kPickerPitch, BACKPACK_PLACE_0_ID + i, "artslot.pcx",
            widget::BITMAP_BORDER));
        AddToWindow(*this, new iconWidget(
            kPickerMargin + 2 + column * kPickerPitch,
            kPickerMargin + 1 + row * kPickerPitch, 44, 44, BACKPACK_ITEM_0_ID + i,
            "artifact.def", items[i].item.type));
    }
}

TArtifactPicker::~TArtifactPicker()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

int TArtifactPicker::EndWith(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_END_DIALOG;
    msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

int TArtifactPicker::WindowHandler(message& msg)
{
    if (msg.id == MESSAGE_WIDGET
        && (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT)) {
        int item = -1;
        if (msg.codeY >= BACKPACK_ITEM_0_ID
            && msg.codeY < BACKPACK_ITEM_0_ID + int(m_items.size()))
            item = msg.codeY - BACKPACK_ITEM_0_ID;
        if (item == -1)
            return EndWith(msg);
        if (msg.codeX == widget::WIDGET_RIGHT_SELECT
            || (msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
            m_owner.ViewArtifact(m_items[item].item, true);
            return MESSAGE_DISPATCH_CONSUME;
        }
        m_chosen = m_items[item].place;
        return EndWith(msg);
    }
    const int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    if (IsClickOutside(msg) || (msg.id == MESSAGE_KEY_UP && msg.codeX == KEYCODE_ESCAPE))
        return EndWith(msg);
    return 0;
}

} // namespace

int ShowBackpackWindow(int x, int y, hero& owner, bool dropShadow, bool anyTurn)
{
    TBackpackWindow window(x, y, owner, dropShadow, anyTurn);
    window.DoModal(false);
    return window.Result();
}

bool PickArtifactForSlot(int x, int y, hero& owner, TArtifactSlot slot)
{
    std::vector<TPickerItem> items;
    int place;
    for (place = 0; place < HERO_BACKPACK_CAPACITY; ++place) {
        const type_artifact& item = owner.get_backpack(place);
        if (item.type != eArtifactNone
            && owner.canReplaceArtifactInSlot(item.type, slot)) {
            TPickerItem entry;
            entry.place = place;
            entry.item = item;
            items.push_back(entry);
        }
    }
    std::stable_sort(items.begin(), items.end(), ComesFirst);
    button::PlayClickSound();
    if (items.empty())
        return false;

    int ordinary = 0;
    while (ordinary < int(items.size()) && items[ordinary].item.type != eArtifactSpellScroll)
        ++ordinary;
    const int scrolls = int(items.size()) - ordinary;
    const int rows = (ordinary + kBackpackColumns - 1) / kBackpackColumns
        + (scrolls + kBackpackColumns - 1) / kBackpackColumns;
    const int width = min(max(ordinary, scrolls), kBackpackColumns) * kPickerPitch
        + 2 * kPickerMargin;
    const int height = rows * kPickerPitch + 2 * kPickerMargin;
    // On the screen, 8 pixels from its bottom edge; a box moved up steps
    // aside, so that it does not hide the slot.
    x = max(x, 0);
    y = max(y, 0);
    if (y + height > gScreen.height - 8) {
        y = max(gScreen.height - 8 - height, 0);
        x += kPickerPitch;
    }
    if (x + width > gScreen.width)
        x = max(gScreen.width - width, 0);

    TArtifactPicker picker(x, y, width, height, owner, items, ordinary);
    picker.DoModal(false);
    place = picker.Chosen();
    if (place < 0)
        return false;
    const type_artifact chosen = owner.get_backpack(place);
    const type_artifact old = owner.get_artifact(slot);
    if (old.type != eArtifactNone)
        owner.remove_artifact(slot);
    owner.equip_artifact(chosen, slot);
    owner.remove_backpack_artifact(static_cast<short>(place));
    if (old.type != eArtifactNone)
        owner.add_to_backpack(old, place);
    button::PlayClickSound();
    return true;
}

bool BackpackRightClick(hero& owner, int index)
{
    const type_artifact item = owner.get_backpack(index);
    if (item.type == eArtifactNone)
        return false;
    if (owner.CanAssembleInBackpack(index)) {
        if (owner.showAssembleArtifactDialog(item.type) != DIALOG_RETURN_ACCEPT)
            return false;
        owner.AssembleInBackpack(index);
        return true;
    }
    if (owner.CanDisassembleInBackpack(index)) {
        if (owner.showDisassembleArtifactDialog(item.type) != DIALOG_RETURN_ACCEPT)
            return false;
        owner.DisassembleInBackpack(index);
        return true;
    }
    owner.ViewArtifact(item, true);
    return false;
}
