// The resources page of the timed event sheet: it has a
// TResourceQuantitiesDlg as a panel over its frame and forwards to it.
#ifndef HOMM3_EDITOR_EDITTIMEDEVENTRESOURCESPAGE_H
#define HOMM3_EDITOR_EDITTIMEDEVENTRESOURCESPAGE_H

#include <memory>

#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TResourceQuantities;
class TResourceQuantitiesDlg;
class TTimedEvent;

class TEditTimedEventResourcesPage : public dialogs::Page {
public:
    explicit TEditTimedEventResourcesPage(const TTimedEvent& event);
    ~TEditTimedEventResourcesPage() override;

    const TResourceQuantities& getResourceQuantities() const;
    bool wasModified() const;

    enum { IDD = IDD_EDIT_TIMED_EVENT_RESOURCES };

    void onInit() override;
    void onOK() override;

private:
    std::unique_ptr<TResourceQuantitiesDlg> _m_pResourceQuantitiesDlg;
};

#endif
