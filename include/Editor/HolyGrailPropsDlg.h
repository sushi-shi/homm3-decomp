// The grail's placement radius dialog: an edit and its spin for the radius,
// 0..THolyGrail::s_kMaxRadius.
#ifndef HOMM3_EDITOR_HOLYGRAILPROPSDLG_H
#define HOMM3_EDITOR_HOLYGRAILPROPSDLG_H

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class THolyGrail;

class THolyGrailPropsDlg : public dialogs::Dialog {
public:
    explicit THolyGrailPropsDlg(THolyGrail* pHolyGrail);

    i32 run() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HOLY_GRAIL_PROPS };
    dialogs::Spin& _m_radiusSpin = get<dialogs::Spin>(IDC_RADIUS_SPIN);
    dialogs::Edit& _m_radiusEdit = get<dialogs::Edit>(IDC_RADIUS_EDIT);

protected:
    void onInit() override;
    void onOK() override;
    void OnKillFocusRadiusEdit();

private:
    THolyGrail* _m_pHolyGrail;
    u32 _m_radius;
    bool _m_bModified;
};

#endif
