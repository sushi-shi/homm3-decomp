// The heroes page of the map specifications sheet. The heroes are listed
// class by class in four columns, each row's item data its hero; before
// Armageddon's Blade the list is read-only. A hero placed on the map stays
// available: unchecking it is undone.
#include "Editor/common.h"

#include <string>

#include "Editor/HeroPrototypePropsSheet.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapSpecsAvailableHeroesPage.h"

TMapSpecsAvailableHeroesPage::TMapSpecsAvailableHeroesPage(const TGameMap& oldMap, TGameMap& newMap)
    : Page(TMapSpecsAvailableHeroesPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bModified(false)
{
    setText(kHeroesStr);
    onSelect(IDC_HERO_LIST, &TMapSpecsAvailableHeroesPage::OnSelChangeHeroList);
    onClick(IDC_PROPERTIES_BUTTON, &TMapSpecsAvailableHeroesPage::OnPropertiesButton);
    onDoubleClick(IDC_HERO_LIST, &TMapSpecsAvailableHeroesPage::OnDblClkHeroList);
    onCheck(IDC_HERO_LIST, &TMapSpecsAvailableHeroesPage::OnCheckChangeHeroList);
}

void TMapSpecsAvailableHeroesPage::onInit()
{
    control(IDC_AVAILABLE_HEROES_STATIC).setText(SMapSpecsAvailableHeroesPageText::kAvailableHeroesStaticStr);
    control(IDC_PROPERTIES_BUTTON).setText(SMapSpecsAvailableHeroesPageText::kPropertiesButtonStr);
    _m_bModified = false;
    const std::bitset<kNumHeroes>& disabledHeroes = _m_newMap.getDisabledHeroes();
    Page::onInit();
    _m_heroList.setColumnWidth(_m_heroList.innerWidth() / 4);
    for (i32 heroClass = 0; heroClass < kNumHeroClasses; heroClass++) {
        const THero::TClassTraits& classTraits = THero::s_akClassTraits[heroClass];
        for (std::set<THeroID>::const_iterator it = classTraits.m_heroes.begin(); it != classTraits.m_heroes.end(); ++it) {
            const std::bitset<kNumGameVersions>& gameVersions = THero::s_akTraits[*it].m_gameVersions;
            if (gameVersions.test(_m_newMap.getVersion())) {
                i32 index = _m_heroList.add(_m_newMap.getHeroPrototype(*it).getName());
                _m_heroList.setItemData(index, *it);
                _m_heroList.setCheck(index, !disabledHeroes.test(*it));
            }
        }
    }
    if (_m_newMap.getVersion() < GAME_VERSION_AB) {
        i32 count = _m_heroList.count();
        for (i32 i = 0; i < count; i++)
            _m_heroList.enableItem(i, false);
    }
    _m_propertiesButton.enable(false);
}

// Take the checks for the map's mask of disabled heroes.
// Retail bug: the heroes who are not listed, because the map's version does not
// have them, are no longer disabled. In the maps of the expansions Lord Haart,
// the Knight of the first game, becomes available that way.
void TMapSpecsAvailableHeroesPage::onOK()
{
    Page::onOK();
#if HOMM3_FIX_BUGS
    std::bitset<kNumHeroes> disabledHeroes = _m_newMap.getDisabledHeroes();
#else
    std::bitset<kNumHeroes> disabledHeroes;
#endif
    i32 count = _m_heroList.count();
    for (i32 i = 0; i < count; i++) {
        THeroID heroID = THeroID(_m_heroList.itemData(i));
#if HOMM3_FIX_BUGS
        // The general page may just have raised the version of the map.
        if (!THero::s_akTraits[heroID].m_gameVersions.test(_m_newMap.getVersion()))
            continue;
#endif
        disabledHeroes[heroID] = !_m_heroList.check(i);
    }
    _m_newMap.setDisabledHeroes(disabledHeroes);
    _m_bModified = _m_bModified || _m_newMap.getDisabledHeroes() != _m_oldMap.getDisabledHeroes();
}

// The properties button follows the selection on Shadow of Death maps.
void TMapSpecsAvailableHeroesPage::OnSelChangeHeroList()
{
    if (_m_newMap.getVersion() >= GAME_VERSION_SOD)
        _m_propertiesButton.enable();
}

// Edit the selected hero's definition in the map being edited. A renamed
// hero's row is put back under its new name with its check and enabled
// state.
void TMapSpecsAvailableHeroesPage::OnPropertiesButton()
{
    i32 index = _m_heroList.selected();
    THeroID heroID = THeroID(_m_heroList.itemData(index));
    THeroPrototypePropsSheet sheet(_m_newMap, heroID);
    // run() is tested only for nonzero, which a cancel gives too; only the
    // sheet's wasModified, set by its pages' onOK, tells a cancel apart.
    if (sheet.run() && sheet.wasModified()) {
        _m_bModified = true;
        const THeroPrototype& prototype = _m_newMap.getHeroPrototype(heroID);
        if (_m_heroList.itemText(index) != prototype.getName()) {
            i32 check = _m_heroList.check(index);
            bool bEnabled = _m_heroList.isItemEnabled(index);
            _m_heroList.removeItem(index);
            _m_heroList.insert(index, prototype.getName());
            _m_heroList.setItemData(index, heroID);
            _m_heroList.enableItem(index, bEnabled);
            _m_heroList.setCheck(index, check);
            _m_heroList.select(index);
        }
    }
}

void TMapSpecsAvailableHeroesPage::OnDblClkHeroList()
{
    if (_m_newMap.getVersion() >= GAME_VERSION_SOD && _m_heroList.selected() != -1)
        OnPropertiesButton();
}

void TMapSpecsAvailableHeroesPage::OnCheckChangeHeroList()
{
    i32 index = _m_heroList.selected();
    if (!_m_heroList.check(index)) {
        THeroID heroID = THeroID(_m_heroList.itemData(index));
        if (_m_newMap.getHeroesOnMap()[heroID])
            _m_heroList.setCheck(index, 1);
    }
}
