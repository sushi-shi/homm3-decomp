// The rumor editor of the map specifications' rumors page. The dialog
// edits a copy of one TRumor through two bound strings, its name and text;
// OK stays disabled while either is blank.
#ifndef HOMM3_EDITOR_EDITRUMORDLG_H
#define HOMM3_EDITOR_EDITRUMORDLG_H

#include "Platform/Utf8.h"

#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/resource.h"

class TEditRumorDlg : public dialogs::Dialog {
public:
    explicit TEditRumorDlg(const TRumor& rumor);

    const TRumor& getRumor() const { return _m_rumor; }

    enum { IDD = IDD_EDIT_RUMOR };
    dialogs::Edit& _m_rumorTextEdit = get<dialogs::Edit>(IDC_RUMOR_TEXT_EDIT);
    dialogs::Button& _m_okButton = get<dialogs::Button>(IDOK);
    utf8::Text _m_rumorName;
    utf8::Text _m_rumorText;

protected:
    void onOK() override;
    void onInit() override;
    void OnChangeRumorNameEdit();
    void OnChangeRumorTextEdit();

private:
    void _checkStrings();

    TRumor _m_rumor;
};

#endif
