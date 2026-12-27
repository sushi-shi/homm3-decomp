// The rumors page of the map specifications sheet: the rumors by name, each
// list item keeping its rumor's index, edited through TEditRumorDlg.
#ifndef HOMM3_EDITOR_MAPSPECSRUMORSPAGE_H
#define HOMM3_EDITOR_MAPSPECSRUMORSPAGE_H

#include <vector>

#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/resource.h"

class TMapSpecsRumorsPage : public dialogs::Page {
public:
    enum { s_kMaxNumRumors = 30 };

    TMapSpecsRumorsPage(const TGameMap& oldMap, TGameMap& newMap);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MAP_SPECS_RUMORS };
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_RUMORS_ADD_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_RUMORS_EDIT_BUTTON);
    dialogs::Button& _m_removeAllButton = get<dialogs::Button>(IDC_RUMORS_REMOVE_ALL_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_RUMORS_REMOVE_BUTTON);
    dialogs::List& _m_rumorsList = get<dialogs::List>(IDC_RUMORS_LIST);

    void onOK() override;
    void onInit() override;

protected:
    void OnAddRumorButton();
    void OnEditRumorButton();
    void OnRemoveRumorButton();
    void OnRemoveAllRumorButton();
    void OnSelChangeRumorListbox();
    void OnDblclkRumorListbox();
    bool OnVKeyToItem(dialogs::KeyPress press);

private:
    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bModified;
    std::vector<TRumor> _m_rumors;
};

#endif
