// The timed events page of the town property sheet: the town's events by
// first day, edited with the town event sheet.
#ifndef HOMM3_EDITOR_TOWNPROPSTIMEDEVENTSPAGE_H
#define HOMM3_EDITOR_TOWNPROPSTIMEDEVENTSPAGE_H

#include <vector>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/Player.h"
#include "Editor/resource.h"
#include "Editor/Town.h"

class TGameMap;

class TTownPropsTimedEventsPage : public dialogs::Page {
public:
    TTownPropsTimedEventsPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_TOWN_PROPS_TIMED_EVENTS };
    dialogs::Button& _m_moveDownButton = get<dialogs::Button>(IDC_EVENTS_MOVE_DOWN_BUTTON);
    dialogs::Button& _m_moveUpButton = get<dialogs::Button>(IDC_EVENTS_MOVE_UP_BUTTON);
    dialogs::Button& _m_removeAllButton = get<dialogs::Button>(IDC_EVENTS_REMOVE_ALL_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_EVENTS_REMOVE_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_EVENTS_EDIT_BUTTON);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_EVENTS_ADD_BUTTON);
    dialogs::List& _m_eventList = get<dialogs::List>(IDC_TOWN_EVENTS_LIST);

    void onInit() override;
    void onOK() override;

protected:
    void OnAddEventButton();
    void OnEditEventButton();
    void OnRemoveEventButton();
    void OnRemoveAllEventButton();
    void OnSelChangeEventList();
    void OnDblClkEventList();
    bool OnVKeyToItem(dialogs::KeyPress press);
    void OnMoveUpButton();
    void OnMoveDownButton();

private:
    i32 _addToEventListBox(u32 eventNum);
    const TTown* _getOldTown() const;
    TTown* _getNewTown();

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bSecondLayer;
    u32 _m_objectID;
    const TTown* _m_pOldTown;
    bool _m_bModified;
    TPlayerMask _m_playersPresent;
    std::vector<TTown::TTimedEvent> _m_events;
};

#endif
