// The Edit > Find dialog: a list of what to find, each entry a pattern
// matching objects by type (and subtype). The map view searches with the
// chosen entry's index (Find Next and Find Previous) and seeds the dialog
// from the selected object.
#ifndef HOMM3_EDITOR_FINDDLG_H
#define HOMM3_EDITOR_FINDDLG_H

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TGameObject;

class TFindDlg : public dialogs::Dialog {
public:
    explicit TFindDlg(i32 findType);

    enum { s_kNoFindType = -1 };

    // The first entry that finds the object, or s_kNoFindType.
    static i32 findType(const TGameObject& object);
    static bool matches(const TGameObject& object, i32 findType);

    i32 getFindType() const { return _m_findType; }
    bool getBSearchBackwards() const { return _m_bSearchBackwards; }

    enum { IDD = IDD_FIND };

protected:
    void onInit() override;
    void onOK() override;

private:
    void OnFindNextButton();
    void OnFindPrevButton();
    void OnDblClkFindWhatList();
    void OnSelChangeFindWhatList();

    dialogs::Button& _m_findPrevButton = get<dialogs::Button>(IDC_FIND_PREV_BUTTON);
    dialogs::Button& _m_findNextButton = get<dialogs::Button>(IDC_FIND_NEXT_BUTTON);
    dialogs::List& _m_findWhatList = get<dialogs::List>(IDC_FIND_WHAT_LIST);
    i32 _m_findType;
    bool _m_bSearchBackwards;
};

#endif
