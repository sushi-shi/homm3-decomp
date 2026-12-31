#include "text.h"
#include "includes.h"

#include <algorithm>
#include <stdio.h>
#include <string>
#include <vector>

#include "backpackwindow.h"

#include "advmgr_popup.h"
#include "armygrp.h"
#include "artifactpicture.h"
#include "border.h"
#include "button.h"
#include "dialogbox.h"
#include "era.h"
#include "era_repairs.h"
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

// The corner of the backpack window's grid, and where an item stands in its
// cell, here and in the picker: inside the rim of the slot's picture.
enum EBackpackLayout {
    GRID_X = 18,
    GRID_Y = 50,
    ICON_INSET_X = 2,
    ICON_INSET_Y = 1
};

// The grid's cells are 46 pixels apart, the picker's 47.
const i32 kBackpackColumns = 8;
const i32 kBackpackPitch = 46;
const i32 kPickerPitch = ARTIFACT_SLOT_SIZE;
// The room left under the picker, where its shadow falls.
const i32 kPickerBottomMargin = heroWindow::DropShadowYOffset;

// No place of the backpack, and no item of the picker.
enum {
    NO_PLACE = -1,
    NO_ITEM = -1
};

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
    TBackpackWindow(i32 x, i32 y, hero& owner, bool dropShadow, bool anyTurn);
    virtual ~TBackpackWindow();

    virtual i32 WindowHandler(message& msg);
    i32 Result() const { return m_result; }

private:
    i32 EndWith(message& msg, i32 result);
    virtual textWidget* GetRolloverWidget();

    hero& m_owner;
    bool m_anyTurn;
    i32 m_result;
    textWidget* m_status;
};

TBackpackWindow::TBackpackWindow(i32 x, i32 y, hero& owner, bool dropShadow,
                                 bool anyTurn)
    : CAdvPopup(x, y, BACKPACK_WINDOW_WIDTH, BACKPACK_WINDOW_HEIGHT,
                SAVEBACK | (dropShadow ? DROP_SHADOW : NORMAL)),
      m_owner(owner), m_anyTurn(anyTurn), m_result(BACKPACK_WINDOW_CLOSED)
{
    Widgets.reserve(2 * HERO_BACKPACK_CAPACITY + 40);
    AddDialogBoxFrame(*this, BACKPACK_FRAME_ID, gpGame->GetLocalPlayerGamePos(),
                      true);
    AddToWindow(*this, new textWidget(
        0, 18, width, 30, HDText("Backpack", "Backpack"), "bigfont.fnt",
        font::PRIMARY, BACKPACK_TITLE_ID, font::CENTER_JUSTIFIED));
    // One more line of the picture closes the last cells.
    AddToWindow(*this, new bitmapBorder(
        GRID_X, GRID_Y, kBackpackColumns * kBackpackPitch + 1,
        kBackpackColumns * kBackpackPitch + 1, BACKPACK_GRID_ID, "BkPack.pcx",
        widget::BITMAP_BORDER));
    for (i32 place = 0; place < HERO_BACKPACK_CAPACITY; ++place) {
        const i32 column = place % kBackpackColumns;
        const i32 row = place / kBackpackColumns;
        AddToWindow(*this, new bitmapBorder(
            GRID_X + column * kBackpackPitch, GRID_Y + row * kBackpackPitch,
            ARTIFACT_SLOT_SIZE, ARTIFACT_SLOT_SIZE, BACKPACK_PLACE_0_ID + place, NULL,
            widget::BITMAP_BORDER));
        const type_artifact& item = owner.get_backpack(place);
        if (item.type == eArtifactNone)
            continue;
        const TArtifactPicture picture = GetArtifactPicture(item);
        iconWidget* icon = new iconWidget(
            GRID_X + ICON_INSET_X + column * kBackpackPitch,
            GRID_Y + ICON_INSET_Y + row * kBackpackPitch,
            ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE, BACKPACK_ITEM_0_ID + place,
            picture.m_sprite, picture.m_frame);
        icon->set_help_text(GetItemName(item).c_str(), NULL, true);
        AddToWindow(*this, icon);
    }
    m_status = AddStatusLine(*this, 8, 433, 389, BACKPACK_STATUS_ID);
}

TBackpackWindow::~TBackpackWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

textWidget* TBackpackWindow::GetRolloverWidget()
{
    return m_status;
}

i32 TBackpackWindow::EndWith(message& msg, i32 result)
{
    m_result = result;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_END_DIALOG;
    msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

i32 TBackpackWindow::WindowHandler(message& msg)
{
    if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_RIGHT_SELECT
        && msg.codeY >= BACKPACK_ITEM_0_ID
        && msg.codeY < BACKPACK_ITEM_0_ID + HERO_BACKPACK_CAPACITY) {
        if (BackpackRightClick(m_owner, msg.codeY - BACKPACK_ITEM_0_ID, !m_anyTurn))
            return EndWith(msg, BACKPACK_WINDOW_CHANGED);
        return MESSAGE_DISPATCH_CONSUME;
    }
    const i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    if (msg.id == MESSAGE_KEY_UP && msg.codeX == KEYCODE_ESCAPE)
        return EndWith(msg, BACKPACK_WINDOW_CLOSED);
    if (IsClickOutside(msg))
        return EndWith(msg, BACKPACK_WINDOW_CLOSED);
    if (msg.id != MESSAGE_WIDGET || msg.codeX != widget::WIDGET_SELECT)
        return 0;
    i32 place = NO_PLACE;
    if (msg.codeY >= BACKPACK_PLACE_0_ID
        && msg.codeY < BACKPACK_PLACE_0_ID + HERO_BACKPACK_CAPACITY)
        place = msg.codeY - BACKPACK_PLACE_0_ID;
    else if (msg.codeY >= BACKPACK_ITEM_0_ID
             && msg.codeY < BACKPACK_ITEM_0_ID + HERO_BACKPACK_CAPACITY)
        place = msg.codeY - BACKPACK_ITEM_0_ID;
    if (place == NO_PLACE)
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
    i32 place;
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
    TArtifactPicker(i32 x, i32 y, i32 width, i32 height, hero& owner,
                    const std::vector<TPickerItem>& items, i32 ordinaryCount);
    virtual ~TArtifactPicker();

    virtual i32 WindowHandler(message& msg);
    // The backpack place chosen, or NO_PLACE.
    i32 Chosen() const { return m_chosen; }

private:
    i32 EndWith(message& msg);

    hero& m_owner;
    const std::vector<TPickerItem>& m_items;
    i32 m_chosen;
};

TArtifactPicker::TArtifactPicker(i32 x, i32 y, i32 width, i32 height, hero& owner,
                                 const std::vector<TPickerItem>& items,
                                 i32 ordinaryCount)
    : CAdvPopup(x, y, width, height, SAVEBACK | DROP_SHADOW),
      m_owner(owner), m_items(items), m_chosen(NO_PLACE)
{
    Widgets.reserve(2 * items.size() + 40);
    AddDialogBoxFrame(*this, BACKPACK_FRAME_ID, gpGame->GetLocalPlayerGamePos());
    const i32 ordinaryRows = (ordinaryCount + kBackpackColumns - 1) / kBackpackColumns;
    for (i32 i = 0; i < i32(items.size()); ++i) {
        const bool scroll = i >= ordinaryCount;
        const i32 cell = scroll ? i - ordinaryCount : i;
        const i32 column = cell % kBackpackColumns;
        const i32 row = cell / kBackpackColumns + (scroll ? ordinaryRows : 0);
        AddToWindow(*this, new bitmapBorder(
            ARTIFACT_PICKER_MARGIN + column * kPickerPitch,
            ARTIFACT_PICKER_MARGIN + row * kPickerPitch,
            kPickerPitch, kPickerPitch, BACKPACK_PLACE_0_ID + i, "artslot.pcx",
            widget::BITMAP_BORDER));
        const TArtifactPicture picture = GetArtifactPicture(items[i].item);
        AddToWindow(*this, new iconWidget(
            ARTIFACT_PICKER_MARGIN + ICON_INSET_X + column * kPickerPitch,
            ARTIFACT_PICKER_MARGIN + ICON_INSET_Y + row * kPickerPitch, ARTIFACT_ICON_SIZE,
            ARTIFACT_ICON_SIZE, BACKPACK_ITEM_0_ID + i, picture.m_sprite,
            picture.m_frame));
    }
}

TArtifactPicker::~TArtifactPicker()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

i32 TArtifactPicker::EndWith(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_END_DIALOG;
    msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

i32 TArtifactPicker::WindowHandler(message& msg)
{
    if (msg.id == MESSAGE_WIDGET
        && (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT)) {
        i32 item = NO_ITEM;
        if (msg.codeY >= BACKPACK_ITEM_0_ID
            && msg.codeY < BACKPACK_ITEM_0_ID + i32(m_items.size()))
            item = msg.codeY - BACKPACK_ITEM_0_ID;
        if (item == NO_ITEM)
            return EndWith(msg);
        if (msg.codeX == widget::WIDGET_RIGHT_SELECT
            || (msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
            m_owner.ViewArtifact(m_items[item].item, true);
            return MESSAGE_DISPATCH_CONSUME;
        }
        m_chosen = m_items[item].place;
        return EndWith(msg);
    }
    const i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    if (IsClickOutside(msg) || (msg.id == MESSAGE_KEY_UP && msg.codeX == KEYCODE_ESCAPE))
        return EndWith(msg);
    return 0;
}

} // namespace

i32 ShowBackpackWindow(i32 x, i32 y, hero& owner, bool dropShadow, bool anyTurn)
{
    TBackpackWindow window(x, y, owner, dropShadow, anyTurn);
    window.DoModal(false);
    return window.Result();
}

bool PickArtifactForSlot(i32 x, i32 y, hero& owner, TArtifactSlot slot)
{
    std::vector<TPickerItem> items;
    i32 place;
    for (place = 0; place < HERO_BACKPACK_CAPACITY; ++place) {
        const type_artifact& item = owner.get_backpack(place);
        if (item.type == eArtifactSpellScroll && u32(item.spell) >= kNumSpells)
            continue;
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

    i32 ordinary = 0;
    while (ordinary < i32(items.size()) && items[ordinary].item.type != eArtifactSpellScroll)
        ++ordinary;
    const i32 scrolls = i32(items.size()) - ordinary;
    const i32 rows = (ordinary + kBackpackColumns - 1) / kBackpackColumns
        + (scrolls + kBackpackColumns - 1) / kBackpackColumns;
    const i32 width = min(max(ordinary, scrolls), kBackpackColumns) * kPickerPitch
        + 2 * ARTIFACT_PICKER_MARGIN;
    const i32 height = rows * kPickerPitch + 2 * ARTIFACT_PICKER_MARGIN;
    // On the screen, with room for its shadow at the bottom; a box moved up
    // steps aside, so that it does not hide the slot.
    x = max(x, 0);
    y = max(y, 0);
    if (y + height > gScreen.height - kPickerBottomMargin) {
        y = max(gScreen.height - kPickerBottomMargin - height, 0);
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
    if (!owner.equip_artifact(chosen, slot)) {
        if (old.type != eArtifactNone)
            owner.equip_artifact(old, slot);
        return false;
    }
    owner.remove_backpack_artifact(static_cast<i16>(place));
    if (old.type != eArtifactNone)
        owner.add_to_backpack(old, place);
    button::PlayClickSound();
    return true;
}

bool BackpackRightClick(hero& owner, i32 index, bool ownScreen)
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
    // At a meeting a rule also puts together what is partly on the doll.
    if (!ownScreen && Era::workArtifact(owner, index, true, true))
        return true;
    owner.inspectArtifact(item, true, ownScreen);
    return false;
}
