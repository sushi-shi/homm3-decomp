// The sign properties dialog: it edits the sign's message.
#ifndef HOMM3_EDITOR_SIGNPROPSDLG_H
#define HOMM3_EDITOR_SIGNPROPSDLG_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TSign;

class TSignPropsDlg : public dialogs::Dialog {
public:
    explicit TSignPropsDlg(TSign* pSign);

    i32 run() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SIGN_PROPS };
    dialogs::Edit& _m_messageEdit = get<dialogs::Edit>(IDC_SIGN_MESSAGE_EDIT);
    utf8::Text _m_text;

protected:
    void onInit() override;
    void onOK() override;

private:
    TSign* _m_pSign;
    bool _m_bModified;
};

#endif
