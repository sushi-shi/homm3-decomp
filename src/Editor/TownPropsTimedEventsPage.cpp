// The timed events page of the town property sheet. It works as the map
// specifications' events page does, with the town event sheet: the events
// are listed by first day, then by index; only neighbours on the same day
// can be reordered, and the Delete key removes the selected event.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>

#include "va.h"
#include "Editor/EditTownEventSheet.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/TownPropsTimedEventsPage.h"

TTownPropsTimedEventsPage::TTownPropsTimedEventsPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, unsigned int objID)
    : CPropertyPage(TTownPropsTimedEventsPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldTown(_getOldTown()),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = kTimedEventsPageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
    for (unsigned int player = 0; player < kNumPlayers; player++)
        _m_playersPresent[player] = _m_newMap.isPlayerPresent(TPlayer(player));
}

TTownPropsTimedEventsPage::~TTownPropsTimedEventsPage()
{
}

// List an event by its first day (counted from 1) and name, after every
// event that comes first on an earlier day, or on the same day with a lower
// index; returns its item.
int TTownPropsTimedEventsPage::_addToEventListBox(unsigned int eventNum)
{
    const TTown::TTimedEvent& event = _m_events[eventNum];
    unsigned int firstOccurence = event.getFirstOccurence();
    int pos;
    for (pos = _m_eventList.GetCount(); pos > 0; pos--) {
        unsigned int prevEventNum = _m_eventList.GetItemData(pos - 1);
        unsigned int prevFirstOccurence = _m_events[prevEventNum].getFirstOccurence();
        if (firstOccurence > prevFirstOccurence
            || (firstOccurence == prevFirstOccurence && eventNum > prevEventNum))
            break;
    }
    CString name;
    name.Format(kTimedEventNameFmtStr, firstOccurence + 1, event.getName().c_str());
    int index = _m_eventList.InsertString(pos, name);
    _m_eventList.SetItemData(index, eventNum);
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

void TTownPropsTimedEventsPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_EVENTS_MOVE_DOWN_BUTTON, _m_moveDownButton);
    DDX_Control(pDX, IDC_EVENTS_MOVE_UP_BUTTON, _m_moveUpButton);
    DDX_Control(pDX, IDC_EVENTS_REMOVE_ALL_BUTTON, _m_removeAllButton);
    DDX_Control(pDX, IDC_EVENTS_REMOVE_BUTTON, _m_removeButton);
    DDX_Control(pDX, IDC_EVENTS_EDIT_BUTTON, _m_editButton);
    DDX_Control(pDX, IDC_EVENTS_ADD_BUTTON, _m_addButton);
    DDX_Control(pDX, IDC_TOWN_EVENTS_LIST, _m_eventList);
}

BEGIN_MESSAGE_MAP(TTownPropsTimedEventsPage, CPropertyPage)
    ON_BN_CLICKED(IDC_EVENTS_ADD_BUTTON, OnAddEventButton)
    ON_BN_CLICKED(IDC_EVENTS_EDIT_BUTTON, OnEditEventButton)
    ON_BN_CLICKED(IDC_EVENTS_REMOVE_BUTTON, OnRemoveEventButton)
    ON_BN_CLICKED(IDC_EVENTS_REMOVE_ALL_BUTTON, OnRemoveAllEventButton)
    ON_LBN_SELCHANGE(IDC_TOWN_EVENTS_LIST, OnSelChangeEventList)
    ON_LBN_SELCANCEL(IDC_TOWN_EVENTS_LIST, OnSelCancelEventList)
    ON_LBN_DBLCLK(IDC_TOWN_EVENTS_LIST, OnDblClkEventList)
    ON_WM_VKEYTOITEM()
    ON_BN_CLICKED(IDC_EVENTS_MOVE_UP_BUTTON, OnMoveUpButton)
    ON_BN_CLICKED(IDC_EVENTS_MOVE_DOWN_BUTTON, OnMoveDownButton)
END_MESSAGE_MAP()

BOOL TTownPropsTimedEventsPage::OnInitDialog()
{
    GetDlgItem(IDC_EVENTS_STATIC)->SetWindowText(STownPropsTimedEventsPageText::kEventsStaticStr);
    GetDlgItem(IDC_EVENTS_ADD_BUTTON)->SetWindowText(STownPropsTimedEventsPageText::kAddButtonStr);
    GetDlgItem(IDC_EVENTS_EDIT_BUTTON)->SetWindowText(STownPropsTimedEventsPageText::kEditButtonStr);
    GetDlgItem(IDC_EVENTS_REMOVE_BUTTON)->SetWindowText(STownPropsTimedEventsPageText::kRemoveButtonStr);
    GetDlgItem(IDC_EVENTS_REMOVE_ALL_BUTTON)->SetWindowText(STownPropsTimedEventsPageText::kRemoveAllButtonStr);
    GetDlgItem(IDC_EVENTS_MOVE_UP_BUTTON)->SetWindowText(STownPropsTimedEventsPageText::kMoveUpButtonStr);
    GetDlgItem(IDC_EVENTS_MOVE_DOWN_BUTTON)->SetWindowText(STownPropsTimedEventsPageText::kMoveDownButtonStr);
    _m_bModified = false;
    const TTown* pNewTown = _getNewTown();
    _m_events = pNewTown->getTimedEvents();
    CPropertyPage::OnInitDialog();
    for (unsigned int i = 0; i < _m_events.size(); i++)
        _addToEventListBox(i);
    _m_addButton.EnableWindow(_m_events.size() < TTown::s_kMaxTimedEvents);
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
    _m_removeAllButton.EnableWindow(_m_events.size() > 0);
    _m_moveUpButton.EnableWindow(FALSE);
    _m_moveDownButton.EnableWindow(FALSE);
    return TRUE;
}

void TTownPropsTimedEventsPage::OnOK()
{
    CPropertyPage::OnOK();
    TTown* pNewTown = _getNewTown();
    pNewTown->setTimedEvents(_m_events);
    _m_bModified = _m_bModified || pNewTown->getTimedEvents() != _m_pOldTown->getTimedEvents();
}

void TTownPropsTimedEventsPage::OnAddEventButton()
{
    assert(_m_events.size() < TTown::s_kMaxTimedEvents);
    assert(static_cast<unsigned int>(_m_eventList.GetCount()) == _m_events.size());
    TEditTownEventSheet sheet(this, _m_playersPresent, _getNewTown()->getTownType(), _m_newMap.getVersion(),
                              TTown::TTimedEvent());
    if (sheet.DoModal() == IDOK) {
        unsigned int newEventNum = _m_events.size();
        _m_events.push_back(sheet.getEvent());
        _m_eventList.SetCurSel(_addToEventListBox(newEventNum));
        OnSelChangeEventList();
        if (_m_eventList.GetCount() >= TTown::s_kMaxTimedEvents)
            _m_addButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(TRUE);
    }
}

void TTownPropsTimedEventsPage::OnEditEventButton()
{
    assert(static_cast<unsigned int>(_m_eventList.GetCount()) == _m_events.size());
    int curSel = _m_eventList.GetCurSel();
    unsigned int eventNum = _m_eventList.GetItemData(curSel);
    TEditTownEventSheet sheet(this, _m_playersPresent, _getNewTown()->getTownType(), _m_newMap.getVersion(),
                              _m_events[eventNum]);
    if (sheet.DoModal() == IDOK) {
        _m_events[eventNum] = sheet.getEvent();
        _m_eventList.DeleteString(curSel);
        _m_eventList.SetCurSel(_addToEventListBox(eventNum));
        OnSelChangeEventList();
    }
}

void TTownPropsTimedEventsPage::OnRemoveEventButton()
{
    assert(static_cast<unsigned int>(_m_eventList.GetCount()) == _m_events.size());
    int curSel = _m_eventList.GetCurSel();
    unsigned int eventNum = _m_eventList.GetItemData(curSel);
    _m_events.erase(_m_events.begin() + eventNum);
    _m_eventList.DeleteString(curSel);
    int count = _m_eventList.GetCount();
    if (count > 0) {
        if (count < TTown::s_kMaxTimedEvents)
            _m_addButton.EnableWindow(TRUE);
        for (int i = 0; i < count; i++) {
            unsigned int itemEventNum = _m_eventList.GetItemData(i);
            if (itemEventNum > eventNum)
                _m_eventList.SetItemData(i, itemEventNum - 1);
        }
        _m_eventList.SetCurSel(curSel < count ? curSel : count - 1);
        OnSelChangeEventList();
    } else {
        _m_addButton.EnableWindow(TRUE);
        _m_editButton.EnableWindow(FALSE);
        _m_removeButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(FALSE);
        _m_moveUpButton.EnableWindow(FALSE);
        _m_moveDownButton.EnableWindow(FALSE);
        GotoDlgCtrl(&_m_addButton);
    }
}

void TTownPropsTimedEventsPage::OnRemoveAllEventButton()
{
    assert(_m_events.size() > 0);
    int count = _m_eventList.GetCount();
    if (_m_eventList.GetCurSel() == LB_ERR)
        _m_eventList.SetCurSel(0);
    for (; count > 0; count--)
        OnRemoveEventButton();
}

void TTownPropsTimedEventsPage::OnSelChangeEventList()
{
    _m_editButton.EnableWindow(TRUE);
    _m_removeButton.EnableWindow(TRUE);
    int count = _m_eventList.GetCount();
    int curSel = _m_eventList.GetCurSel();
    unsigned int eventNum = _m_eventList.GetItemData(curSel);
    if (curSel > 0)
        _m_moveUpButton.EnableWindow(_m_events[_m_eventList.GetItemData(curSel - 1)].getFirstOccurence()
                                     == _m_events[eventNum].getFirstOccurence());
    else
        _m_moveUpButton.EnableWindow(FALSE);
    if (curSel < count - 1)
        _m_moveDownButton.EnableWindow(_m_events[_m_eventList.GetItemData(curSel + 1)].getFirstOccurence()
                                       == _m_events[eventNum].getFirstOccurence());
    else
        _m_moveDownButton.EnableWindow(FALSE);
}

void TTownPropsTimedEventsPage::OnSelCancelEventList()
{
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
    _m_moveUpButton.EnableWindow(FALSE);
    _m_moveDownButton.EnableWindow(FALSE);
}

void TTownPropsTimedEventsPage::OnDblClkEventList()
{
    OnEditEventButton();
}

// Delete removes the selected event; -2 tells the list the key was handled.
int TTownPropsTimedEventsPage::OnVKeyToItem(UINT nKey, CListBox* pListBox, UINT nIndex)
{
    if (nKey == VK_DELETE && _m_eventList.GetCurSel() != LB_ERR) {
        OnRemoveEventButton();
        return -2;
    }
    return CPropertyPage::OnVKeyToItem(nKey, pListBox, nIndex);
}

void TTownPropsTimedEventsPage::OnMoveUpButton()
{
    int curSel = _m_eventList.GetCurSel();
    unsigned int eventNum = _m_eventList.GetItemData(curSel);
    unsigned int prevEventNum = _m_eventList.GetItemData(curSel - 1);
    swap(_m_events[eventNum], _m_events[prevEventNum]);
    _m_eventList.SetItemData(curSel - 1, eventNum);
    _m_eventList.DeleteString(curSel);
    _m_eventList.SetCurSel(_addToEventListBox(prevEventNum));
    OnSelChangeEventList();
}

void TTownPropsTimedEventsPage::OnMoveDownButton()
{
    int count = _m_eventList.GetCount();
    int curSel = _m_eventList.GetCurSel();
    unsigned int eventNum = _m_eventList.GetItemData(curSel);
    unsigned int nextEventNum = _m_eventList.GetItemData(curSel + 1);
    swap(_m_events[eventNum], _m_events[nextEventNum]);
    _m_eventList.SetItemData(curSel + 1, eventNum);
    _m_eventList.DeleteString(curSel);
    _m_eventList.SetCurSel(_addToEventListBox(nextEventNum));
    OnSelChangeEventList();
}
