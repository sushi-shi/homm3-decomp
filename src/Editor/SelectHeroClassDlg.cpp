// The hero class picker. Before Armageddon's Blade the Conflux classes are
// not offered; OK needs a selection. The chosen class starts as the random
// class.
#include "Editor/common.h"

#include <assert.h>

#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/SelectHeroClassDlg.h"

TSelectHeroClassDlg::TSelectHeroClassDlg(const THeroClassMask& mask, EGameVersion mapVersion)
    : Dialog(TSelectHeroClassDlg::IDD),
      _m_mask(mask),
      _m_mapVersion(mapVersion),
      _m_heroClass(THeroClass(kNumHeroClasses))
{
    onSelect(IDC_HERO_CLASS_LIST, &TSelectHeroClassDlg::OnSelChangeHeroClassList);
    onDoubleClick(IDC_HERO_CLASS_LIST, &TSelectHeroClassDlg::OnDblClkHeroClassList);
}

void TSelectHeroClassDlg::onInit()
{
    setText(kSelectHeroClassCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    Dialog::onInit();
    u32 numHeroClasses = _m_mapVersion >= GAME_VERSION_AB ? kNumHeroClasses : eClassPlaneswalker;
    for (u32 heroClass = 0; heroClass < numHeroClasses; heroClass++) {
        if (_m_mask[heroClass]) {
            i32 index = _m_heroClassListBox.add(THero::s_akClassTraits[heroClass].m_name);
            _m_heroClassListBox.setItemData(index, heroClass);
        }
    }
    if (_m_mask[kNumHeroClasses]) {
        i32 index = _m_heroClassListBox.add(THero::s_akClassTraits[kNumHeroClasses].m_name);
        _m_heroClassListBox.setItemData(index, kNumHeroClasses);
    }
    _m_heroClassListBox.select(-1);
    _m_okButton.enable(false);
}

void TSelectHeroClassDlg::onOK()
{
    assert(_m_heroClassListBox.selected() != -1);
    Dialog::onOK();
    _m_heroClass = THeroClass(_m_heroClassListBox.itemData(_m_heroClassListBox.selected()));
}

void TSelectHeroClassDlg::OnSelChangeHeroClassList()
{
    _m_okButton.enable(_m_heroClassListBox.selected() != -1);
}

void TSelectHeroClassDlg::OnDblClkHeroClassList()
{
    if (_m_heroClassListBox.selected() != -1)
        onOK();
}
