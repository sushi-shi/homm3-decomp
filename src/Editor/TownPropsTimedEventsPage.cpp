// The timed events page of the town property sheet. It works as the map
// specifications' events page does, with the town event sheet: the events
// are listed by first day, then by index; only neighbours on the same day
// can be reordered, and the Delete key removes the selected event.
#include "Editor/common.h"

#include <assert.h>
#include <algorithm>

#include "Editor/EditTownEventSheet.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/TownPropsTimedEventsPage.h"

TTownPropsTimedEventsPage::TTownPropsTimedEventsPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID)
    : Page(TTownPropsTimedEventsPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldTown(_getOldTown()),
      _m_bModified(false)
{
    setText(kTimedEventsPageCaptionStr);
    for (u32 player = 0; player < kNumPlayers; player++)
        _m_playersPresent[player] = _m_newMap.isPlayerPresent(TPlayer(player));
    onClick(IDC_EVENTS_ADD_BUTTON, &TTownPropsTimedEventsPage::OnAddEventButton);
    onClick(IDC_EVENTS_EDIT_BUTTON, &TTownPropsTimedEventsPage::OnEditEventButton);
    onClick(IDC_EVENTS_REMOVE_BUTTON, &TTownPropsTimedEventsPage::OnRemoveEventButton);
    onClick(IDC_EVENTS_REMOVE_ALL_BUTTON, &TTownPropsTimedEventsPage::OnRemoveAllEventButton);
    onSelect(IDC_TOWN_EVENTS_LIST, &TTownPropsTimedEventsPage::OnSelChangeEventList);
    onDoubleClick(IDC_TOWN_EVENTS_LIST, &TTownPropsTimedEventsPage::OnDblClkEventList);
    onKey(IDC_TOWN_EVENTS_LIST, &TTownPropsTimedEventsPage::OnVKeyToItem);
    onClick(IDC_EVENTS_MOVE_UP_BUTTON, &TTownPropsTimedEventsPage::OnMoveUpButton);
    onClick(IDC_EVENTS_MOVE_DOWN_BUTTON, &TTownPropsTimedEventsPage::OnMoveDownButton);
}

// List an event by its first day (counted from 1) and name, after every
// event that comes first on an earlier day, or on the same day with a lower
// index; returns its item.
i32 TTownPropsTimedEventsPage::_addToEventListBox(u32 eventNum)
{
    const TTown::TTimedEvent& event = _m_events[eventNum];
    u32 firstOccurence = event.getFirstOccurence();
    i32 pos;
    for (pos = _m_eventList.count(); pos > 0; pos--) {
        u32 prevEventNum = _m_eventList.itemData(pos - 1);
        u32 prevFirstOccurence = _m_events[prevEventNum].getFirstOccurence();
        if (firstOccurence > prevFirstOccurence
            || (firstOccurence == prevFirstOccurence && eventNum > prevEventNum))
            break;
    }
    i32 index = _m_eventList.insert(
        pos, TFormattedStdString(kTimedEventNameFmtStr, firstOccurence + 1, event.getName().c_str()));
    _m_eventList.setItemData(index, eventNum);
    return index;
}

const TTown* TTownPropsTimedEventsPage::_getOldTown() const
{
    const TGameMap::TLayer& layer = _m_oldMap.getLayer(_m_bSecondLayer);
    return dynamic_cast<const TTown*>(layer.getPObject(_m_objectID));
}

TTown* TTownPropsTimedEventsPage::_getNewTown()
{
    TGameMap::TLayer* pLayer = _m_newMap.getPLayer(_m_bSecondLayer);
    return dynamic_cast<TTown*>(pLayer->getPObject(_m_objectID));
}

void TTownPropsTimedEventsPage::onInit()
{
    control(IDC_EVENTS_STATIC).setText(STownPropsTimedEventsPageText::kEventsStaticStr);
    control(IDC_EVENTS_ADD_BUTTON).setText(STownPropsTimedEventsPageText::kAddButtonStr);
    control(IDC_EVENTS_EDIT_BUTTON).setText(STownPropsTimedEventsPageText::kEditButtonStr);
    control(IDC_EVENTS_REMOVE_BUTTON).setText(STownPropsTimedEventsPageText::kRemoveButtonStr);
    control(IDC_EVENTS_REMOVE_ALL_BUTTON).setText(STownPropsTimedEventsPageText::kRemoveAllButtonStr);
    control(IDC_EVENTS_MOVE_UP_BUTTON).setText(STownPropsTimedEventsPageText::kMoveUpButtonStr);
    control(IDC_EVENTS_MOVE_DOWN_BUTTON).setText(STownPropsTimedEventsPageText::kMoveDownButtonStr);
    _m_bModified = false;
    const TTown* pNewTown = _getNewTown();
    _m_events = pNewTown->getTimedEvents();
    Page::onInit();
    for (u32 i = 0; i < _m_events.size(); i++)
        _addToEventListBox(i);
    _m_addButton.enable(_m_events.size() < TTown::s_kMaxTimedEvents);
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(_m_events.size() > 0);
    _m_moveUpButton.enable(false);
    _m_moveDownButton.enable(false);
}

void TTownPropsTimedEventsPage::onOK()
{
    Page::onOK();
    TTown* pNewTown = _getNewTown();
    pNewTown->setTimedEvents(_m_events);
    _m_bModified = _m_bModified || pNewTown->getTimedEvents() != _m_pOldTown->getTimedEvents();
}

void TTownPropsTimedEventsPage::OnAddEventButton()
{
    assert(_m_events.size() < TTown::s_kMaxTimedEvents);
    assert(static_cast<u32>(_m_eventList.count()) == _m_events.size());
    TEditTownEventSheet sheet(_m_playersPresent, _getNewTown()->getTownType(), _m_newMap.getVersion(),
                              TTown::TTimedEvent());
    if (sheet.run() == IDOK) {
        u32 newEventNum = _m_events.size();
        _m_events.push_back(sheet.getEvent());
        _m_eventList.select(_addToEventListBox(newEventNum));
        OnSelChangeEventList();
        if (_m_eventList.count() >= TTown::s_kMaxTimedEvents)
            _m_addButton.enable(false);
        _m_removeAllButton.enable();
    }
}

void TTownPropsTimedEventsPage::OnEditEventButton()
{
    assert(static_cast<u32>(_m_eventList.count()) == _m_events.size());
    i32 curSel = _m_eventList.selected();
    u32 eventNum = _m_eventList.itemData(curSel);
    TEditTownEventSheet sheet(_m_playersPresent, _getNewTown()->getTownType(), _m_newMap.getVersion(),
                              _m_events[eventNum]);
    if (sheet.run() == IDOK) {
        _m_events[eventNum] = sheet.getEvent();
        _m_eventList.removeItem(curSel);
        _m_eventList.select(_addToEventListBox(eventNum));
        OnSelChangeEventList();
    }
}

void TTownPropsTimedEventsPage::OnRemoveEventButton()
{
    assert(static_cast<u32>(_m_eventList.count()) == _m_events.size());
    i32 curSel = _m_eventList.selected();
    u32 eventNum = _m_eventList.itemData(curSel);
    _m_events.erase(_m_events.begin() + eventNum);
    _m_eventList.removeItem(curSel);
    i32 count = _m_eventList.count();
    if (count > 0) {
        if (count < TTown::s_kMaxTimedEvents)
            _m_addButton.enable();
        for (i32 i = 0; i < count; i++) {
            u32 itemEventNum = _m_eventList.itemData(i);
            if (itemEventNum > eventNum)
                _m_eventList.setItemData(i, itemEventNum - 1);
        }
        _m_eventList.select(curSel < count ? curSel : count - 1);
        OnSelChangeEventList();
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

void TTownPropsTimedEventsPage::OnRemoveAllEventButton()
{
    assert(_m_events.size() > 0);
    i32 count = _m_eventList.count();
    if (_m_eventList.selected() == -1)
        _m_eventList.select(0);
    for (; count > 0; count--)
        OnRemoveEventButton();
}

void TTownPropsTimedEventsPage::OnSelChangeEventList()
{
    _m_editButton.enable();
    _m_removeButton.enable();
    i32 count = _m_eventList.count();
    i32 curSel = _m_eventList.selected();
    u32 eventNum = _m_eventList.itemData(curSel);
    if (curSel > 0)
        _m_moveUpButton.enable(_m_events[_m_eventList.itemData(curSel - 1)].getFirstOccurence()
                               == _m_events[eventNum].getFirstOccurence());
    else
        _m_moveUpButton.enable(false);
    if (curSel < count - 1)
        _m_moveDownButton.enable(_m_events[_m_eventList.itemData(curSel + 1)].getFirstOccurence()
                                 == _m_events[eventNum].getFirstOccurence());
    else
        _m_moveDownButton.enable(false);
}

void TTownPropsTimedEventsPage::OnDblClkEventList()
{
    OnEditEventButton();
}

// Delete removes the selected event; true tells the list the key was handled.
bool TTownPropsTimedEventsPage::OnVKeyToItem(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_eventList.selected() == -1)
        return false;
    OnRemoveEventButton();
    return true;
}

void TTownPropsTimedEventsPage::OnMoveUpButton()
{
    i32 curSel = _m_eventList.selected();
    u32 eventNum = _m_eventList.itemData(curSel);
    u32 prevEventNum = _m_eventList.itemData(curSel - 1);
    swap(_m_events[eventNum], _m_events[prevEventNum]);
    _m_eventList.setItemData(curSel - 1, eventNum);
    _m_eventList.removeItem(curSel);
    _m_eventList.select(_addToEventListBox(prevEventNum));
    OnSelChangeEventList();
}

void TTownPropsTimedEventsPage::OnMoveDownButton()
{
    i32 curSel = _m_eventList.selected();
    u32 eventNum = _m_eventList.itemData(curSel);
    u32 nextEventNum = _m_eventList.itemData(curSel + 1);
    swap(_m_events[eventNum], _m_events[nextEventNum]);
    _m_eventList.setItemData(curSel + 1, eventNum);
    _m_eventList.removeItem(curSel);
    _m_eventList.select(_addToEventListBox(nextEventNum));
    OnSelChangeEventList();
}
