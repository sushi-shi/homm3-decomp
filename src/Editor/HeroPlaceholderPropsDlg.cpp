// The hero placeholder's properties dialog. A specific hero comes from the
// heroes the map still offers in its class (the placeholder's own hero
// included); the power rating runs 1..8. The owner is one of the players
// the map lets own a hero, or the placeholder's own.
#include "Editor/common.h"

#include <stdio.h>

#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/FormattedStdString.h"
#include "Editor/HeroPlaceholderPropsDlg.h"
#include "Editor/MapEditorText.h"
#include "Editor/Player.h"

// Copy the map and find the placeholder in the copy.
THeroPlaceholderPropsDlg::THeroPlaceholderPropsDlg(TGameMap* pMap, bool bSecondLayer, u32 objID)
    : Dialog(THeroPlaceholderPropsDlg::IDD),
      _m_pMap(pMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldPlaceholder(_getOldPlaceholder()),
      _m_pNewPlaceholder(NULL),
      _m_bModified(false)
{
    _m_heroChoice = -1;
    _m_pNewMap = std::make_unique<TGameMap>(*_m_pMap);
    TGameMap::TLayer* pLayer = _m_pNewMap->getPLayer(_m_bSecondLayer);
    _m_pNewPlaceholder = dynamic_cast<THeroPlaceholder*>(pLayer->getPObject(_m_objectID));
    bindRadio(IDC_ANY_HERO_RADIO, _m_heroChoice);
    onClick(IDC_ANY_HERO_RADIO, &THeroPlaceholderPropsDlg::OnHeroRadio);
    onFocusLost(IDC_POWER_RATING_EDIT, &THeroPlaceholderPropsDlg::OnKillFocusPowerRatingEdit);
    onClick(IDC_SPECIFIC_HERO_RADIO, &THeroPlaceholderPropsDlg::OnHeroRadio);
    onSelect(IDC_CLASS_COMBO, &THeroPlaceholderPropsDlg::OnSelChangeClassCombo);
}

const THeroPlaceholder* THeroPlaceholderPropsDlg::_getOldPlaceholder() const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    const TGameObject* pObject = layer.getPObject(_m_objectID);
    return dynamic_cast<const THeroPlaceholder*>(pObject);
}

i32 THeroPlaceholderPropsDlg::run()
{
    i32 result = Dialog::run();
    if (result == IDOK && _m_bModified)
        *_m_pMap = *_m_pNewMap;
    return result;
}

// Fill the owner and class combos and show the placeholder: its hero's
// class and hero with the power rating disabled, or its power rating with
// the class and hero disabled. Only classes with heroes left are listed;
// with none, the specific hero radio is disabled too.
void THeroPlaceholderPropsDlg::onInit()
{
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pNewPlaceholder->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_OWNER_COMBO_STATIC).setText(SHeroPlaceholderPropsDlgText::kOwnerStaticStr);
    control(IDC_PLACEHOLDER_IDENTITY_STATIC).setText(SHeroPlaceholderPropsDlgText::kIdentityStaticStr);
    control(IDC_ANY_HERO_RADIO).setText(SHeroPlaceholderPropsDlgText::kAnyHeroRadioStr);
    control(IDC_SPECIFIC_HERO_RADIO).setText(SHeroPlaceholderPropsDlgText::kSpecificHeroRadioStr);
    control(IDC_POWER_RATING_STATIC).setText(SHeroPlaceholderPropsDlgText::kPowerRatingStaticStr);
    control(IDC_PLACEHOLDER_CLASS_STATIC).setText(SHeroPlaceholderPropsDlgText::kClassStaticStr);
    control(IDC_HERO_IDENTITY_STATIC).setText(SHeroPlaceholderPropsDlgText::kHeroIdentityStaticStr);
    _m_bModified = false;
    _m_heroChoice = _m_pNewPlaceholder->hasHeroID();
    u32 heroClass;
    for (heroClass = 0; heroClass < kNumHeroClasses; heroClass++)
        _m_aHeroesInClass[heroClass] = _m_pNewMap->getAvailableHeroesInClass(THeroClass(heroClass));
    if (_m_pNewPlaceholder->hasHeroID()) {
        THeroID heroID = _m_pNewPlaceholder->getHeroID();
        THeroClass heroClass = THero::s_akTraits[heroID].m_class;
        _m_aHeroesInClass[heroClass].insert(heroID);
    }
    Dialog::onInit();
    TPlayerMask owners = _m_pNewMap->getAvailableHeroOwnersMask();
    owners.set(_m_pNewPlaceholder->getOwner(), true);
    i32 index;
    u32 player;
    for (player = 0; player < kNumPlayers; player++) {
        if (owners[player])
            _m_ownerCombo.setItemData(_m_ownerCombo.add(akPlayerTraits[player].m_pName), player);
    }
    index = 0;
    while (_m_ownerCombo.itemData(index) != _m_pNewPlaceholder->getOwner())
        index++;
    _m_ownerCombo.select(index);
    _m_powerRatingEdit.setLimit(TDigits<THeroPlaceholder::s_kMaxPowerRank>::getDigits());
    _m_powerRatingSpin.setRange(THeroPlaceholder::s_kMinPowerRank, THeroPlaceholder::s_kMaxPowerRank);
    for (heroClass = 0; heroClass < kNumHeroClasses; heroClass++) {
        if (_m_aHeroesInClass[heroClass].size() > 0)
            _m_classCombo.setItemData(_m_classCombo.add(THero::s_akClassTraits[heroClass].m_name), heroClass);
    }
    if (_m_heroChoice) {
        _m_powerRatingStatic.enable(false);
        _m_powerRatingEdit.enable(false);
        _m_powerRatingSpin.enable(false);
        THeroID heroID = _m_pNewPlaceholder->getHeroID();
        THeroClass heroIDClass = THero::s_akTraits[heroID].m_class;
        index = 0;
        while (_m_classCombo.itemData(index) != heroIDClass)
            index++;
        _m_classCombo.select(index);
        for (std::set<THeroID>::const_iterator it = _m_aHeroesInClass[heroIDClass].begin();
             it != _m_aHeroesInClass[heroIDClass].end(); ++it)
            _m_heroCombo.setItemData(_m_heroCombo.add(_m_pNewMap->getHeroPrototype(*it).getName()), *it);
        index = 0;
        while (_m_heroCombo.itemData(index) != heroID)
            index++;
        _m_heroCombo.select(index);
    } else {
        _m_classStatic.enable(false);
        _m_classCombo.enable(false);
        _m_heroStatic.enable(false);
        _m_heroCombo.enable(false);
        if (_m_classCombo.count() == 0)
            _m_specificHeroRadio.enable(false);
        _m_powerRatingEdit.setText(std::to_string(_m_pNewPlaceholder->getPowerRank()));
    }
}

// Write the choice into the map copy. A specific hero sets the power rating
// back to its minimum; a power rating is pulled into 1..8.
void THeroPlaceholderPropsDlg::onOK()
{
    Dialog::onOK();
    TPlayer owner = TPlayer(_m_ownerCombo.itemData(_m_ownerCombo.selected()));
    if (_m_pNewPlaceholder->getOwner() != owner)
        _m_pNewMap->setPlaceholderOwner(_m_bSecondLayer, _m_objectID, owner);
    if (_m_heroChoice) {
        THeroID heroID = THeroID(_m_heroCombo.itemData(_m_heroCombo.selected()));
        if (!_m_pNewPlaceholder->hasHeroID() || _m_pNewPlaceholder->getHeroID() != heroID)
            _m_pNewMap->setPlaceholderHeroID(_m_bSecondLayer, _m_objectID,
                                             heroID);
        _m_pNewPlaceholder->setPowerRank(THeroPlaceholder::s_kMinPowerRank);
    } else {
        if (_m_pNewPlaceholder->hasHeroID())
            _m_pNewMap->clearPlaceholderHeroID(_m_bSecondLayer, _m_objectID);
        i32 powerRank = 0;
        std::string text = _m_powerRatingEdit.text();
        sscanf(text.c_str(), "%d", &powerRank);
        powerRank = ::clamp(i32(THeroPlaceholder::s_kMinPowerRank), powerRank, i32(THeroPlaceholder::s_kMaxPowerRank));
        _m_pNewPlaceholder->setPowerRank(powerRank);
    }
    _m_bModified = _m_bModified || _m_pNewPlaceholder->getOwner() != _m_pOldPlaceholder->getOwner()
                   || _m_pNewPlaceholder->hasHeroID() != _m_pOldPlaceholder->hasHeroID();
    if (!_m_bModified) {
        if (_m_pNewPlaceholder->hasHeroID())
            _m_bModified = _m_pNewPlaceholder->getHeroID() != _m_pOldPlaceholder->getHeroID();
        else
            _m_bModified = _m_pNewPlaceholder->getPowerRank() != _m_pOldPlaceholder->getPowerRank();
    }
}

// Switching to a specific hero clears the power rating and offers the first
// class's heroes; switching back empties the hero combo and shows the
// lowest power rating.
void THeroPlaceholderPropsDlg::OnHeroRadio()
{
    bool bHadHero = _m_heroChoice != 0;
    takeValues();
    bool bHasHero = _m_heroChoice != 0;
    if (bHasHero) {
        if (!bHadHero) {
            _m_powerRatingEdit.setText("");
            _m_powerRatingStatic.enable(false);
            _m_powerRatingEdit.enable(false);
            _m_powerRatingSpin.enable(false);
            _m_classStatic.enable();
            _m_classCombo.enable();
            _m_heroStatic.enable();
            _m_heroCombo.enable();
            _m_classCombo.select(0);
            THeroClass heroClass = THeroClass(_m_classCombo.itemData(0));
            for (std::set<THeroID>::const_iterator it = _m_aHeroesInClass[heroClass].begin();
                 it != _m_aHeroesInClass[heroClass].end(); ++it)
                _m_heroCombo.setItemData(_m_heroCombo.add(_m_pNewMap->getHeroPrototype(*it).getName()), *it);
            _m_heroCombo.select(0);
        }
    } else if (bHadHero) {
        _m_heroCombo.clear();
        _m_heroStatic.enable(false);
        _m_heroCombo.enable(false);
        _m_classCombo.select(-1);
        _m_classStatic.enable(false);
        _m_classCombo.enable(false);
        _m_powerRatingStatic.enable();
        _m_powerRatingEdit.enable();
        _m_powerRatingSpin.enable();
        _m_powerRatingEdit.setText(std::to_string(THeroPlaceholder::s_kMinPowerRank));
    }
}

// Leaving a power rating out of range writes the nearest one back, 1 for
// text that is not a number.
void THeroPlaceholderPropsDlg::OnKillFocusPowerRatingEdit()
{
    i32 powerRank = 0;
    std::string text = _m_powerRatingEdit.text();
    sscanf(text.c_str(), "%d", &powerRank);
    if (powerRank < THeroPlaceholder::s_kMinPowerRank || powerRank > THeroPlaceholder::s_kMaxPowerRank) {
        powerRank = ::clamp(i32(THeroPlaceholder::s_kMinPowerRank), powerRank, i32(THeroPlaceholder::s_kMaxPowerRank));
        _m_powerRatingEdit.setText(std::to_string(powerRank));
    }
}

// List the chosen class's heroes and select the first.
void THeroPlaceholderPropsDlg::OnSelChangeClassCombo()
{
    _m_heroCombo.clear();
    THeroClass heroClass = THeroClass(_m_classCombo.itemData(_m_classCombo.selected()));
    for (std::set<THeroID>::const_iterator it = _m_aHeroesInClass[heroClass].begin();
         it != _m_aHeroesInClass[heroClass].end(); ++it)
        _m_heroCombo.setItemData(_m_heroCombo.add(_m_pNewMap->getHeroPrototype(*it).getName()), *it);
    _m_heroCombo.select(0);
}
