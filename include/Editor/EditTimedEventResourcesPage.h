// EditTimedEventResourcesPage.h - the resources page of the timed event
// sheet: it creates a TResourceQuantitiesDlg as a child over its frame
// and forwards to it.
#ifndef HOMM3_EDITOR_EDITTIMEDEVENTRESOURCESPAGE_H
#define HOMM3_EDITOR_EDITTIMEDEVENTRESOURCESPAGE_H

#include "Editor/resource.h"

class TResourceQuantities;
class TResourceQuantitiesDlg;
class TTimedEvent;

class TEditTimedEventResourcesPage : public CPropertyPage {
public:
    TEditTimedEventResourcesPage(const TTimedEvent& event);
    virtual ~TEditTimedEventResourcesPage();

    const TResourceQuantities& getResourceQuantities() const;
    bool wasModified() const;

    enum { IDD = IDD_EDIT_TIMED_EVENT_RESOURCES };

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnDestroy();
    DECLARE_MESSAGE_MAP()

private:
    TResourceQuantitiesDlg* _m_pResourceQuantitiesDlg;
};

#endif
