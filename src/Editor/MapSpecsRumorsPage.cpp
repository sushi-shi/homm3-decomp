// The rumors page of the map specifications sheet. A map holds at most 30
// rumors; the Delete key removes the selected one. The list is sorted by
// name, and each item's data is its rumor's index in the page's rumors.
#include "Editor/common.h"

#include "Editor/EditRumorDlg.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapSpecsRumorsPage.h"

TMapSpecsRumorsPage::TMapSpecsRumorsPage(const TGameMap& oldMap, TGameMap& newMap)
    : Page(TMapSpecsRumorsPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bModified(false)
{
    setText(kRumorsPageCaptionStr);
    onClick(IDC_RUMORS_ADD_BUTTON, &TMapSpecsRumorsPage::OnAddRumorButton);
    onClick(IDC_RUMORS_EDIT_BUTTON, &TMapSpecsRumorsPage::OnEditRumorButton);
    onClick(IDC_RUMORS_REMOVE_BUTTON, &TMapSpecsRumorsPage::OnRemoveRumorButton);
    onClick(IDC_RUMORS_REMOVE_ALL_BUTTON, &TMapSpecsRumorsPage::OnRemoveAllRumorButton);
    onSelect(IDC_RUMORS_LIST, &TMapSpecsRumorsPage::OnSelChangeRumorListbox);
    onDoubleClick(IDC_RUMORS_LIST, &TMapSpecsRumorsPage::OnDblclkRumorListbox);
    onKey(IDC_RUMORS_LIST, &TMapSpecsRumorsPage::OnVKeyToItem);
}

void TMapSpecsRumorsPage::onOK()
{
    Page::onOK();
    _m_newMap.setRumors(_m_rumors);
    _m_bModified = _m_bModified || _m_newMap.getRumors() != _m_oldMap.getRumors();
}

void TMapSpecsRumorsPage::onInit()
{
    control(IDC_RUMORS_STATIC).setText(SMapSpecsRumorsPageText::kRumorsStaticStr);
    control(IDC_RUMORS_ADD_BUTTON).setText(SMapSpecsRumorsPageText::kAddButtonStr);
    control(IDC_RUMORS_EDIT_BUTTON).setText(SMapSpecsRumorsPageText::kEditButtonStr);
    control(IDC_RUMORS_REMOVE_BUTTON).setText(SMapSpecsRumorsPageText::kRemoveButtonStr);
    control(IDC_RUMORS_REMOVE_ALL_BUTTON).setText(SMapSpecsRumorsPageText::kRemoveAllButtonStr);
    _m_bModified = false;
    _m_rumors = _m_newMap.getRumors();
    Page::onInit();
    for (u32 i = 0; i < _m_rumors.size(); i++) {
        i32 index = _m_rumorsList.add(_m_rumors[i].getName());
        _m_rumorsList.setItemData(index, i);
    }
    _m_rumorsList.select(-1);
    _m_addButton.enable(_m_rumorsList.count() < s_kMaxNumRumors);
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(_m_rumorsList.count() > 0);
}

// List the new rumor and select it.
// Retail bug: the Edit and Remove buttons do not hear of this selection. If
// they were off they stay off until the player clicks on a rumor.
void TMapSpecsRumorsPage::OnAddRumorButton()
{
    TEditRumorDlg dlg{ TRumor() };
    if (dlg.run() == IDOK) {
        u32 newRumorNum = _m_rumors.size();
        _m_rumors.push_back(dlg.getRumor());
        i32 index = _m_rumorsList.add(_m_rumors.back().getName());
        _m_rumorsList.setItemData(index, newRumorNum);
        _m_rumorsList.select(index);
#if HOMM3_FIX_BUGS
        OnSelChangeRumorListbox();
#endif
        if (_m_rumorsList.count() >= s_kMaxNumRumors)
            _m_addButton.enable(false);
        _m_removeAllButton.enable();
    }
}

// Edit the selected rumor and list it again under its new name.
void TMapSpecsRumorsPage::OnEditRumorButton()
{
    i32 curSel = _m_rumorsList.selected();
    u32 rumorNum = _m_rumorsList.itemData(curSel);
    TEditRumorDlg dlg(_m_rumors[rumorNum]);
    if (dlg.run() == IDOK) {
        _m_rumors[rumorNum] = dlg.getRumor();
        _m_rumorsList.removeItem(curSel);
        i32 index = _m_rumorsList.add(_m_rumors[rumorNum].getName());
        _m_rumorsList.setItemData(index, rumorNum);
        _m_rumorsList.select(index);
    }
}

// Remove the selected rumor, renumber the items of the rumors after it and
// select the item now at its place (or the last one). Removing the last
// rumor leaves only the add button enabled.
void TMapSpecsRumorsPage::OnRemoveRumorButton()
{
    i32 curSel = _m_rumorsList.selected();
    u32 rumorNum = _m_rumorsList.itemData(curSel);
    _m_rumors.erase(_m_rumors.begin() + rumorNum);
    _m_rumorsList.removeItem(curSel);
    i32 count = _m_rumorsList.count();
    if (count > 0) {
        if (count < s_kMaxNumRumors)
            _m_addButton.enable();
        for (i32 i = 0; i < count; i++) {
            u32 itemRumorNum = _m_rumorsList.itemData(i);
            if (itemRumorNum > rumorNum)
                _m_rumorsList.setItemData(i, itemRumorNum - 1);
        }
        _m_rumorsList.select(curSel < count ? curSel : count - 1);
    } else {
        _m_addButton.enable();
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
        _m_removeAllButton.enable(false);
        _m_addButton.focus();
    }
}

// Remove the rumors one at a time, starting from the selected one (or the
// first).
void TMapSpecsRumorsPage::OnRemoveAllRumorButton()
{
    if (_m_rumorsList.selected() == -1)
        _m_rumorsList.select(0);
    for (i32 count = _m_rumorsList.count(); count > 0; count--)
        OnRemoveRumorButton();
}

void TMapSpecsRumorsPage::OnSelChangeRumorListbox()
{
    _m_editButton.enable();
    _m_removeButton.enable();
}

void TMapSpecsRumorsPage::OnDblclkRumorListbox()
{
    OnEditRumorButton();
}

// Delete removes the selected rumor; true tells the list the key was handled.
bool TMapSpecsRumorsPage::OnVKeyToItem(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_rumorsList.selected() == -1)
        return false;
    OnRemoveRumorButton();
    return true;
}
