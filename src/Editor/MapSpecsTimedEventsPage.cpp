// The timed events page of the map specifications sheet. Only neighbours
// that occur on the same day can be reordered; the Delete key removes the
// selected event.
#include "Editor/common.h"

#include <algorithm>

#include "Editor/EditTimedEventSheet.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapSpecsTimedEventsPage.h"

namespace {
// The players present on the map, the ones an event can be given to.
TPlayerMask getPlayerPresentMask(const TGameMap& gameMap)
{
    TPlayerMask mask;
    for (u32 player = 0; player < kNumPlayers; player++)
        mask[player] = gameMap.isPlayerPresent(TPlayer(player));
    return mask;
}
}

TMapSpecsTimedEventsPage::TMapSpecsTimedEventsPage(const TGameMap& oldMap, TGameMap& newMap)
    : Page(TMapSpecsTimedEventsPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bModified(false)
{
    setText(kTimedEventsPageCaptionStr);
    onClick(IDC_EVENTS_ADD_BUTTON, &TMapSpecsTimedEventsPage::OnAddEventButton);
    onClick(IDC_EVENTS_EDIT_BUTTON, &TMapSpecsTimedEventsPage::OnEditEventButton);
    onClick(IDC_EVENTS_REMOVE_BUTTON, &TMapSpecsTimedEventsPage::OnRemoveEventButton);
    onClick(IDC_EVENTS_REMOVE_ALL_BUTTON, &TMapSpecsTimedEventsPage::OnRemoveAllEventButton);
    onSelect(IDC_EVENTS_LIST, &TMapSpecsTimedEventsPage::OnSelChangeEventsListbox);
    onDoubleClick(IDC_EVENTS_LIST, &TMapSpecsTimedEventsPage::OnDblClkEventsListbox);
    onKey(IDC_EVENTS_LIST, &TMapSpecsTimedEventsPage::OnVKeyToItem);
    onClick(IDC_EVENTS_MOVE_UP_BUTTON, &TMapSpecsTimedEventsPage::OnMoveUpButton);
    onClick(IDC_EVENTS_MOVE_DOWN_BUTTON, &TMapSpecsTimedEventsPage::OnMoveDownButton);
}

// List an event by its first day (counted from 1) and name, after every
// event that comes first on an earlier day, or on the same day with a lower
// index; returns its item.
i32 TMapSpecsTimedEventsPage::_addToEventListBox(u32 eventNum)
{
    const TTimedEvent& event = _m_events[eventNum];
    u32 firstOccurence = event.getFirstOccurence();
    i32 pos;
    for (pos = _m_eventsList.count(); pos > 0; pos--) {
        u32 prevEventNum = _m_eventsList.itemData(pos - 1);
        u32 prevFirstOccurence = _m_events[prevEventNum].getFirstOccurence();
        if (firstOccurence > prevFirstOccurence
            || (firstOccurence == prevFirstOccurence && eventNum > prevEventNum))
            break;
    }
    i32 index = _m_eventsList.insert(
        pos, TFormattedStdString(kTimedEventNameFmtStr, firstOccurence + 1, event.getName().c_str()));
    _m_eventsList.setItemData(index, eventNum);
    return index;
}

void TMapSpecsTimedEventsPage::onInit()
{
    control(IDC_EVENTS_STATIC).setText(SMapSpecsTimedEventsPageText::kEventsStaticStr);
    control(IDC_EVENTS_ADD_BUTTON).setText(SMapSpecsTimedEventsPageText::kAddButtonStr);
    control(IDC_EVENTS_EDIT_BUTTON).setText(SMapSpecsTimedEventsPageText::kEditButtonStr);
    control(IDC_EVENTS_REMOVE_BUTTON).setText(SMapSpecsTimedEventsPageText::kRemoveButtonStr);
    control(IDC_EVENTS_REMOVE_ALL_BUTTON).setText(SMapSpecsTimedEventsPageText::kRemoveAllButtonStr);
    control(IDC_EVENTS_MOVE_UP_BUTTON).setText(SMapSpecsTimedEventsPageText::kMoveUpButtonStr);
    control(IDC_EVENTS_MOVE_DOWN_BUTTON).setText(SMapSpecsTimedEventsPageText::kMoveDownButtonStr);
    _m_bModified = false;
    _m_events = _m_newMap.getTimedEvents();
    Page::onInit();
    for (u32 i = 0; i < _m_events.size(); i++)
        _addToEventListBox(i);
    _m_eventsList.select(-1);
    _m_addButton.enable(_m_eventsList.count() < TGameMap::s_kMaxTimedEvents);
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(_m_eventsList.count() > 0);
    _m_moveUpButton.enable(false);
    _m_moveDownButton.enable(false);
}

void TMapSpecsTimedEventsPage::onOK()
{
    Page::onOK();
    _m_newMap.setTimedEvents(_m_events);
    _m_bModified = _m_bModified || _m_newMap.getTimedEvents() != _m_oldMap.getTimedEvents();
}

void TMapSpecsTimedEventsPage::OnAddEventButton()
{
    TEditTimedEventSheet sheet(getPlayerPresentMask(_m_newMap), _m_newMap.getVersion(), TTimedEvent());
    if (sheet.run() == IDOK) {
        u32 newEventNum = _m_events.size();
        _m_events.push_back(sheet.getEvent());
        _m_eventsList.select(_addToEventListBox(newEventNum));
        OnSelChangeEventsListbox();
        if (_m_eventsList.count() >= TGameMap::s_kMaxTimedEvents)
            _m_addButton.enable(false);
        _m_removeAllButton.enable();
    }
}

void TMapSpecsTimedEventsPage::OnEditEventButton()
{
    i32 curSel = _m_eventsList.selected();
    u32 eventNum = _m_eventsList.itemData(curSel);
    TEditTimedEventSheet sheet(getPlayerPresentMask(_m_newMap), _m_newMap.getVersion(), _m_events[eventNum]);
    if (sheet.run() == IDOK) {
        _m_events[eventNum] = sheet.getEvent();
        _m_eventsList.removeItem(curSel);
        _m_eventsList.select(_addToEventListBox(eventNum));
        OnSelChangeEventsListbox();
    }
}

// Remove the selected event, renumber the items of the events after it and
// select the item now at its place (or the last one).
void TMapSpecsTimedEventsPage::OnRemoveEventButton()
{
    i32 curSel = _m_eventsList.selected();
    u32 eventNum = _m_eventsList.itemData(curSel);
    _m_events.erase(_m_events.begin() + eventNum);
    _m_eventsList.removeItem(curSel);
    i32 count = _m_eventsList.count();
    if (count > 0) {
        if (count < TGameMap::s_kMaxTimedEvents)
            _m_addButton.enable();
        for (i32 i = 0; i < count; i++) {
            u32 itemEventNum = _m_eventsList.itemData(i);
            if (itemEventNum > eventNum)
                _m_eventsList.setItemData(i, itemEventNum - 1);
        }
        _m_eventsList.select(curSel < count ? curSel : count - 1);
        OnSelChangeEventsListbox();
    } else {
        _m_addButton.enable();
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
        _m_removeAllButton.enable(false);
        _m_moveUpButton.enable(false);
        _m_moveDownButton.enable(false);
        _m_addButton.focus();
    }
}

void TMapSpecsTimedEventsPage::OnRemoveAllEventButton()
{
    if (_m_eventsList.selected() == -1)
        _m_eventsList.select(0);
    for (i32 count = _m_eventsList.count(); count > 0; count--)
        OnRemoveEventButton();
}

// The selected event can move up or down past a neighbour of the same first
// day.
void TMapSpecsTimedEventsPage::OnSelChangeEventsListbox()
{
    _m_editButton.enable();
    _m_removeButton.enable();
    i32 count = _m_eventsList.count();
    i32 curSel = _m_eventsList.selected();
    u32 eventNum = _m_eventsList.itemData(curSel);
    if (curSel > 0)
        _m_moveUpButton.enable(_m_events[_m_eventsList.itemData(curSel - 1)].getFirstOccurence()
                                     == _m_events[eventNum].getFirstOccurence());
    else
        _m_moveUpButton.enable(false);
    if (curSel < count - 1)
        _m_moveDownButton.enable(_m_events[_m_eventsList.itemData(curSel + 1)].getFirstOccurence()
                                       == _m_events[eventNum].getFirstOccurence());
    else
        _m_moveDownButton.enable(false);
}

void TMapSpecsTimedEventsPage::OnDblClkEventsListbox()
{
    OnEditEventButton();
}

// Delete removes the selected event; true tells the list the key was handled.
bool TMapSpecsTimedEventsPage::OnVKeyToItem(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_eventsList.selected() == -1)
        return false;
    OnRemoveEventButton();
    return true;
}

// Swap the selected event with the one above it in the map's list, which
// sets the order of events on the same day, and relist it.
void TMapSpecsTimedEventsPage::OnMoveUpButton()
{
    i32 curSel = _m_eventsList.selected();
    u32 eventNum = _m_eventsList.itemData(curSel);
    u32 prevEventNum = _m_eventsList.itemData(curSel - 1);
    swap(_m_events[eventNum], _m_events[prevEventNum]);
    _m_eventsList.setItemData(curSel - 1, eventNum);
    _m_eventsList.removeItem(curSel);
    _m_eventsList.select(_addToEventListBox(prevEventNum));
    OnSelChangeEventsListbox();
}

void TMapSpecsTimedEventsPage::OnMoveDownButton()
{
    i32 curSel = _m_eventsList.selected();
    u32 eventNum = _m_eventsList.itemData(curSel);
    u32 nextEventNum = _m_eventsList.itemData(curSel + 1);
    swap(_m_events[eventNum], _m_events[nextEventNum]);
    _m_eventsList.setItemData(curSel + 1, eventNum);
    _m_eventsList.removeItem(curSel);
    _m_eventsList.select(_addToEventListBox(nextEventNum));
    OnSelChangeEventsListbox();
}
