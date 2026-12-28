// The timed events page of the map specifications sheet. The list shows the
// events by first day, then by index; each item keeps its event's index.
#ifndef HOMM3_EDITOR_MAPSPECSTIMEDEVENTSPAGE_H
#define HOMM3_EDITOR_MAPSPECSTIMEDEVENTSPAGE_H

#include <vector>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"
#include "Editor/TimedEvent.h"

class TGameMap;

class TMapSpecsTimedEventsPage : public dialogs::Page {
public:
    TMapSpecsTimedEventsPage(const TGameMap& oldMap, TGameMap& newMap);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MAP_SPECS_TIMED_EVENTS };
    dialogs::Button& _m_moveDownButton = get<dialogs::Button>(IDC_EVENTS_MOVE_DOWN_BUTTON);
    dialogs::Button& _m_moveUpButton = get<dialogs::Button>(IDC_EVENTS_MOVE_UP_BUTTON);
    dialogs::Button& _m_removeAllButton = get<dialogs::Button>(IDC_EVENTS_REMOVE_ALL_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_EVENTS_REMOVE_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_EVENTS_EDIT_BUTTON);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_EVENTS_ADD_BUTTON);
    dialogs::List& _m_eventsList = get<dialogs::List>(IDC_EVENTS_LIST);

    void onInit() override;
    void onOK() override;

protected:
    void OnAddEventButton();
    void OnEditEventButton();
    void OnRemoveEventButton();
    void OnRemoveAllEventButton();
    void OnSelChangeEventsListbox();
    void OnDblClkEventsListbox();
    bool OnVKeyToItem(dialogs::KeyPress press);
    void OnMoveUpButton();
    void OnMoveDownButton();

private:
    i32 _addToEventListBox(u32 eventNum);

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bModified;
    std::vector<TTimedEvent> _m_events;
};

#endif
