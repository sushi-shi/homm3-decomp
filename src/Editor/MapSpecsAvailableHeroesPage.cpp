// The heroes page of the map specifications sheet. The heroes are listed
// class by class in four columns, each row's item data its hero; before
// Armageddon's Blade the list is read-only. A hero placed on the map stays
// available: unchecking it is undone.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <string>

#include "Editor/HeroPrototypePropsSheet.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapSpecsAvailableHeroesPage.h"

TMapSpecsAvailableHeroesPage::TMapSpecsAvailableHeroesPage(const TGameMap& oldMap, TGameMap& newMap)
    : CPropertyPage(TMapSpecsAvailableHeroesPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = kHeroesStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

TMapSpecsAvailableHeroesPage::~TMapSpecsAvailableHeroesPage()
{
}

void TMapSpecsAvailableHeroesPage::DoDataExchange(CDataExchange* pDX)
{
    CPropertyPage::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_PROPERTIES_BUTTON, _m_propertiesButton);
    DDX_Control(pDX, IDC_HERO_LIST, _m_heroList);
}

BEGIN_MESSAGE_MAP(TMapSpecsAvailableHeroesPage, CPropertyPage)
    ON_LBN_SELCHANGE(IDC_HERO_LIST, OnSelChangeHeroList)
    ON_LBN_SELCANCEL(IDC_HERO_LIST, OnSelCancelHeroList)
    ON_BN_CLICKED(IDC_PROPERTIES_BUTTON, OnPropertiesButton)
    ON_LBN_DBLCLK(IDC_HERO_LIST, OnDblClkHeroList)
    ON_CLBN_CHKCHANGE(IDC_HERO_LIST, OnCheckChangeHeroList)
END_MESSAGE_MAP()

BOOL TMapSpecsAvailableHeroesPage::OnInitDialog()
{
    GetDlgItem(IDC_AVAILABLE_HEROES_STATIC)->SetWindowText(SMapSpecsAvailableHeroesPageText::kAvailableHeroesStaticStr);
    GetDlgItem(IDC_PROPERTIES_BUTTON)->SetWindowText(SMapSpecsAvailableHeroesPageText::kPropertiesButtonStr);
    _m_bModified = false;
    const std::bitset<kNumHeroes>& disabledHeroes = _m_newMap.getDisabledHeroes();
    CPropertyPage::OnInitDialog();
    CRect rect;
    _m_heroList.GetClientRect(&rect);
    _m_heroList.SetColumnWidth(rect.Width() / 4);
    for (i32 heroClass = 0; heroClass < kNumHeroClasses; heroClass++) {
        const THero::TClassTraits& classTraits = THero::s_akClassTraits[heroClass];
        for (std::set<THeroID>::const_iterator it = classTraits.m_heroes.begin(); it != classTraits.m_heroes.end(); ++it) {
            const std::bitset<kNumGameVersions>& gameVersions = THero::s_akTraits[*it].m_gameVersions;
            if (gameVersions.test(_m_newMap.getVersion())) {
                i32 index = _m_heroList.AddString(_m_newMap.getHeroPrototype(*it).getName().c_str());
                _m_heroList.SetItemData(index, *it);
                _m_heroList.SetCheck(index, !disabledHeroes.test(*it));
            }
        }
    }
    if (_m_newMap.getVersion() < GAME_VERSION_AB) {
        i32 count = _m_heroList.GetCount();
        for (i32 i = 0; i < count; i++)
            _m_heroList.Enable(i, FALSE);
    }
    _m_propertiesButton.EnableWindow(FALSE);
    return TRUE;
}

// Take the checks for the map's mask of disabled heroes.
//
// Retail bug: the heroes who are not listed, because the map's version does
// not have them, are no longer disabled. In the maps of the expansions Lord
// Haart, the Knight of the first game, becomes available that way. If the
// general page has just raised a map of the first game, the heroes of the
// campaigns do too.
void TMapSpecsAvailableHeroesPage::OnOK()
{
    CPropertyPage::OnOK();
#if HOMM3_FIX_BUGS
    std::bitset<kNumHeroes> disabledHeroes = _m_newMap.getDisabledHeroes();
#else
    std::bitset<kNumHeroes> disabledHeroes;
#endif
    i32 count = _m_heroList.GetCount();
    for (i32 i = 0; i < count; i++) {
        THeroID heroID = THeroID(_m_heroList.GetItemData(i));
#if HOMM3_FIX_BUGS
        // The general page may just have raised the version of the map.
        if (!THero::s_akTraits[heroID].m_gameVersions.test(_m_newMap.getVersion()))
            continue;
#endif
        disabledHeroes[heroID] = !_m_heroList.GetCheck(i);
    }
    _m_newMap.setDisabledHeroes(disabledHeroes);
    _m_bModified = _m_bModified || _m_newMap.getDisabledHeroes() != _m_oldMap.getDisabledHeroes();
}

// The properties button follows the selection on Shadow of Death maps.
void TMapSpecsAvailableHeroesPage::OnSelChangeHeroList()
{
    if (_m_newMap.getVersion() >= GAME_VERSION_SOD)
        _m_propertiesButton.EnableWindow(TRUE);
}

void TMapSpecsAvailableHeroesPage::OnSelCancelHeroList()
{
    if (_m_newMap.getVersion() >= GAME_VERSION_SOD)
        _m_propertiesButton.EnableWindow(FALSE);
}

// Edit the selected hero's definition in the map being edited. A renamed
// hero's row is put back under its new name with its check and enabled
// state.
void TMapSpecsAvailableHeroesPage::OnPropertiesButton()
{
    i32 index = _m_heroList.GetCurSel();
    THeroID heroID = THeroID(_m_heroList.GetItemData(index));
    THeroPrototypePropsSheet sheet(this, _m_newMap, heroID);
    // DoModal is tested only for nonzero, which a cancel gives too; only the
    // sheet's wasModified, set by its pages' OnOK, tells a cancel apart.
    if (sheet.DoModal() && sheet.wasModified()) {
        _m_bModified = true;
        const THeroPrototype& prototype = _m_newMap.getHeroPrototype(heroID);
        CString name;
        _m_heroList.GetText(index, name);
        if (static_cast<LPCTSTR>(name) != prototype.getName()) {
            i32 check = _m_heroList.GetCheck(index);
            BOOL bEnabled = _m_heroList.IsEnabled(index);
            _m_heroList.DeleteString(index);
            _m_heroList.InsertString(index, prototype.getName().c_str());
            _m_heroList.SetItemData(index, heroID);
            _m_heroList.Enable(index, bEnabled);
            _m_heroList.SetCheck(index, check);
            _m_heroList.SetCurSel(index);
        }
    }
}

void TMapSpecsAvailableHeroesPage::OnDblClkHeroList()
{
    if (_m_newMap.getVersion() >= GAME_VERSION_SOD && _m_heroList.GetCurSel() != LB_ERR)
        OnPropertiesButton();
}

void TMapSpecsAvailableHeroesPage::OnCheckChangeHeroList()
{
    i32 index = _m_heroList.GetCurSel();
    if (!_m_heroList.GetCheck(index)) {
        THeroID heroID = THeroID(_m_heroList.GetItemData(index));
        if (_m_newMap.getHeroesOnMap()[heroID])
            _m_heroList.SetCheck(index, BST_CHECKED);
    }
}
