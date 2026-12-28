// The resource quantities dialog: an edit, a spin button and a give/take
// radio pair per resource edit a copy of the caller's quantities. The timed
// event and town event pages host it as a panel.
#ifndef HOMM3_EDITOR_RESOURCEQUANTITIESDLG_H
#define HOMM3_EDITOR_RESOURCEQUANTITIESDLG_H

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"
#include "Editor/ResourceQuantities.h"

class TResourceQuantitiesDlg : public dialogs::Dialog {
public:
    explicit TResourceQuantitiesDlg(const TResourceQuantities& resourceQuantities);

    const TResourceQuantities& getResourceQuantities() const { return _m_resourceQuantities; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_RESOURCE_QUANTITIES };

    void onInit() override;
    void onOK() override;

private:
    // One resource's controls; the radio index is 1 when it is taken.
    struct _TControls {
        dialogs::Edit* m_pEdit;
        dialogs::Spin* m_pSpin;
        i32 m_take;
    };

    const TResourceQuantities& _m_originalQuantities;
    bool _m_bModified;
    _TControls _m_aControls[kNumGameResourceTypes];
    TResourceQuantities _m_resourceQuantities;
};

#endif
