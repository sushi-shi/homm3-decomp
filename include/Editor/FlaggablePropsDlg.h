// The owner dialog of flaggable objects: a radio group of "none" and the
// eight players. The radio index is the owner plus one, so "none" is the
// owner -1.
#ifndef HOMM3_EDITOR_FLAGGABLEPROPSDLG_H
#define HOMM3_EDITOR_FLAGGABLEPROPSDLG_H

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TFlaggableObject;

class TFlaggablePropsDlg : public dialogs::Dialog {
public:
    explicit TFlaggablePropsDlg(TFlaggableObject* pFlaggable);

    i32 run() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_FLAGGABLE_PROPS };
    i32 _m_owner;

protected:
    void onInit() override;
    void onOK() override;
    void OnDoubleClickedOwnerRadio();

private:
    TFlaggableObject* _m_pFlaggable;
    bool _m_bModified;
};

#endif
