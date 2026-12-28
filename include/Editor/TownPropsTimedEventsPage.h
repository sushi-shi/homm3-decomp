// The timed events page of the town property sheet: the town's events by
// first day, edited with the town event sheet.
#ifndef HOMM3_EDITOR_TOWNPROPSTIMEDEVENTSPAGE_H
#define HOMM3_EDITOR_TOWNPROPSTIMEDEVENTSPAGE_H

#include <vector>

#include "fixed_ints.h"
#include "Editor/MapObjectRef.h"
#include "Editor/Player.h"
#include "Editor/resource.h"
#include "Editor/Town.h"

class TGameMap;

class TTownPropsTimedEventsPage : public CPropertyPage {
public:
    TTownPropsTimedEventsPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID);
    virtual ~TTownPropsTimedEventsPage();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_TOWN_PROPS_TIMED_EVENTS };
    CButton _m_moveDownButton;
    CButton _m_moveUpButton;
    CButton _m_removeAllButton;
    CButton _m_removeButton;
    CButton _m_editButton;
    CButton _m_addButton;
    CListBox _m_eventList;

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    afx_msg void OnAddEventButton();
    afx_msg void OnEditEventButton();
    afx_msg void OnRemoveEventButton();
    afx_msg void OnRemoveAllEventButton();
    afx_msg void OnSelChangeEventList();
    afx_msg void OnSelCancelEventList();
    afx_msg void OnDblClkEventList();
    afx_msg int OnVKeyToItem(UINT nKey, CListBox* pListBox, UINT nIndex);
    afx_msg void OnMoveUpButton();
    afx_msg void OnMoveDownButton();
    DECLARE_MESSAGE_MAP()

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
