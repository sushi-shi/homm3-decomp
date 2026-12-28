// The general pages of the hero property sheets. The specific hero's page
// shows one of the 163 portraits; a Restoration of Erathia map shows two
// other portraits in place of 128 and 129. Each derived page keeps its own
// references to the maps and its own view of the hero, and its modified
// flag adds to its base's.
#include "Editor/common.h"

#include <assert.h>
#include <stdio.h>

#include <set>
#include <string>

#include "herotraits.h"
#include "mapformat.h"
#include "Editor/Digits.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameMap.h"
#include "Editor/HeroPortrait.h"
#include "Editor/HeroPropsGeneralPage.h"
#include "Editor/MapEditorText.h"
#include "Editor/Player.h"
#include "Editor/StringUtil.h"
#include "Editor/Town.h"

// The patrol choices: no patrol, standing still and radii of one to ten
// squares.
struct TPatrolRadiusTraits {
    const char* m_name;
    i32 m_radius;
};

// The experience of each of the first twelve levels, the combo's choices.
static const i32 g_levelExperience[] = { 0, 1000, 2000, 3200, 4500, 6000, 7700, 9000, 11000, 13200, 15500, 18500 };

THeroPropsGeneralPage::THeroPropsGeneralPage(i32 nIDTemplate, const TGameMap& oldMap, TGameMap& newMap,
                                             bool bSecondLayer, u32 objID)
    : Page(nIDTemplate),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldHero(_getOldHero()),
      _m_pNewHero(_getNewHero()),
      _m_bModified(false)
{
    setText(kGeneralPageCaptionStr);
    onClick(IDC_CUSTOMIZE_EXPERIENCE_CHECK, &THeroPropsGeneralPage::OnCustomizeExperienceCheck);
}

// An uncustomized experience shows the hero identity's default.
void THeroPropsGeneralPage::_setDefaultExperience(THeroID heroID)
{
#if HOMM3_FIX_BUGS
    _m_shownHeroID = heroID;
#endif
    if (!_m_bCustomExperience)
        _m_experienceCombo.setText(std::to_string(_m_newMap.getHeroPrototype(heroID).getExperience()));
}

// The hero object at the page's layer and id, or the hero visiting the
// town there.
const THero* THeroPropsGeneralPage::_getOldHero() const
{
    const TGameMap::TLayer& layer = _m_oldMap.getLayer(_m_bSecondLayer);
    const TGameObject* pObject = layer.getPObject(_m_objectID);
    const THero* pHero = dynamic_cast<const THero*>(pObject);
    if (pHero == NULL)
        pHero = dynamic_cast<const TTown*>(pObject)->getPVisitingHero();
    return pHero;
}

THero* THeroPropsGeneralPage::_getNewHero()
{
    TGameMap::TLayer* pLayer = _m_newMap.getPLayer(_m_bSecondLayer);
    TGameObject* pObject = pLayer->getPObject(_m_objectID);
    THero* pHero = dynamic_cast<THero*>(pObject);
    if (pHero == NULL)
        pHero = dynamic_cast<TTown*>(pObject)->getPVisitingHero();
    return pHero;
}

// The experience combo offers the first twelve levels' experience and
// takes digits only; an uncustomized experience shows the identity's
// default (0 for a random hero), disabled. The patrol combo selects the
// hero's radius.
void THeroPropsGeneralPage::onInit()
{
    control(IDC_EXPERIENCE_STATIC).setText(SHeroPropsGeneralPageText::kExperienceStaticStr);
    control(IDC_PATROL_STATIC).setText(SHeroPropsGeneralPageText::kPatrolStaticStr);
    control(IDC_CUSTOMIZE_EXPERIENCE_CHECK).setText(SHeroPropsGeneralPageText::kCustomizeGenderCheckStr);
    _m_bModified = false;
    _m_bCustomExperience = _m_pNewHero->getBCustomExperience();
    _m_experience = _m_bCustomExperience ? _m_pNewHero->getExperience() : 0;
#if HOMM3_FIX_BUGS
    _m_shownHeroID = _m_pNewHero->hasHeroID() ? _m_pNewHero->getHeroID() : eHeroNone;
#endif
    Page::onInit();
    for (const i32* pExperience = g_levelExperience;
         pExperience < g_levelExperience + sizeof(g_levelExperience) / sizeof(g_levelExperience[0]);
         pExperience++)
        _m_experienceCombo.add(std::to_string(*pExperience));
    _m_experienceCombo.setDigitsOnly(true);
    _m_experienceCombo.setLimit(TDigits<s_kMaxExperience>::getDigits());
    if (_m_bCustomExperience) {
        _m_experienceCombo.setText(std::to_string(_m_experience));
        _m_customizeExperienceCheck.setCheck(1);
    } else {
        _m_experienceCombo.setText(std::to_string(
            _m_pNewHero->hasHeroID() ? _m_newMap.getHeroPrototype(_m_pNewHero->getHeroID()).getExperience() : 0));
        _m_experienceCombo.enable(false);
        _m_customizeExperienceCheck.setCheck(0);
    }
    static const TPatrolRadiusTraits akPatrolRadii[] = {
        { kSelNoneStr, MAP_HERO_NO_PATROL },
        { kStandStillStr, 0 },
        { kRadiusOneSquareStr, 1 },
        { kRadiusTwoSquaresStr, 2 },
        { kRadiusThreeSquaresStr, 3 },
        { kRadiusFourSquaresStr, 4 },
        { kRadiusFiveSquaresStr, 5 },
        { kRadiusSixSquaresStr, 6 },
        { kRadiusSevenSquaresStr, 7 },
        { kRadiusEightSquaresStr, 8 },
        { kRadiusNineSquaresStr, 9 },
        { kRadiusTenSquaresStr, 10 }
    };
    for (u32 radiusIndex = 0; radiusIndex < sizeof(akPatrolRadii) / sizeof(akPatrolRadii[0]); radiusIndex++)
        _m_patrolCombo.setItemData(_m_patrolCombo.add(akPatrolRadii[radiusIndex].m_name),
                                   akPatrolRadii[radiusIndex].m_radius);
    _m_patrolCombo.select(_m_patrolCombo.itemWith(_m_pNewHero->getPatrol()));
}

void THeroPropsGeneralPage::onOK()
{
    _m_experience = 0;
    if (_m_bCustomExperience) {
        std::string text = _m_experienceCombo.text();
        sscanf(text.c_str(), "%d", &_m_experience);
    }
    i32 patrolRadius = _m_patrolCombo.selectedData(_m_pNewHero->getPatrol());
    _m_pNewHero->setBCustomExperience(_m_bCustomExperience);
    _m_pNewHero->setExperience(_m_experience);
    _m_pNewHero->setPatrol(patrolRadius);
    _m_bModified = _m_bModified || _m_pOldHero->getBCustomExperience() != _m_pNewHero->getBCustomExperience()
                   || _m_pNewHero->getExperience() != _m_pOldHero->getExperience()
                   || _m_pNewHero->getPatrol() != _m_pOldHero->getPatrol();
}

// Customizing shows the custom experience kept so far; uncustomizing drops
// it and shows the default, disabled.
//
// Retail bug: that default is the one of the hero that the page opened with.
// If another hero was picked since, the page shows the wrong hero's
// experience until the identity changes again.
void THeroPropsGeneralPage::OnCustomizeExperienceCheck()
{
    if (_m_customizeExperienceCheck.check()) {
        if (!_m_bCustomExperience) {
            _m_experienceCombo.enable();
            _m_experienceCombo.setText(std::to_string(_m_experience));
            _m_bCustomExperience = true;
        }
    } else if (_m_bCustomExperience) {
#if HOMM3_FIX_BUGS
        _m_experienceCombo.setText(std::to_string(
            _m_shownHeroID != eHeroNone ? _m_newMap.getHeroPrototype(_m_shownHeroID).getExperience() : 0));
#else
        _m_experienceCombo.setText(std::to_string(
            _m_pNewHero->hasHeroID() ? _m_newMap.getHeroPrototype(_m_pNewHero->getHeroID()).getExperience() : 0));
#endif
        _m_experienceCombo.enable(false);
        _m_experience = 0;
        _m_bCustomExperience = false;
    }
}

TRandomHeroPropsGeneralPage::TRandomHeroPropsGeneralPage(const TGameMap& oldMap, TGameMap& newMap,
                                                         bool bSecondLayer, u32 objID, bool bAnyAvailableOwner)
    : THeroPropsGeneralPage(TRandomHeroPropsGeneralPage::IDD, oldMap, newMap, bSecondLayer, objID),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_bAnyAvailableOwner(bAnyAvailableOwner),
      _m_pOldHero(_getOldHero()),
      _m_pNewHero(_getNewHero()),
      _m_bModified(false)
{
}

const TRandomHero* TRandomHeroPropsGeneralPage::_getOldHero() const
{
    const TGameMap::TLayer& layer = _m_oldMap.getLayer(_m_bSecondLayer);
    const TGameObject* pObject = layer.getPObject(_m_objectID);
    const TRandomHero* pHero = dynamic_cast<const TRandomHero*>(pObject);
    if (pHero == NULL)
        pHero = dynamic_cast<const TRandomHero*>(dynamic_cast<const TTown*>(pObject)->getPVisitingHero());
    return pHero;
}

TRandomHero* TRandomHeroPropsGeneralPage::_getNewHero()
{
    TGameMap::TLayer* pLayer = _m_newMap.getPLayer(_m_bSecondLayer);
    TGameObject* pObject = pLayer->getPObject(_m_objectID);
    TRandomHero* pHero = dynamic_cast<TRandomHero*>(pObject);
    if (pHero == NULL)
        pHero = dynamic_cast<TRandomHero*>(dynamic_cast<TTown*>(pObject)->getPVisitingHero());
    return pHero;
}

// The owner combo offers the hero's owner and, when the sheet allows it,
// every player the map lets own a hero.
void TRandomHeroPropsGeneralPage::onInit()
{
    control(IDC_PLAYER_STATIC).setText(SHeroPropsGeneralPageText::kPlayerStaticStr);
    _m_bModified = false;
    THeroPropsGeneralPage::onInit();
    TPlayerMask availableOwners;
    if (_m_bAnyAvailableOwner)
        availableOwners = _m_newMap.getAvailableHeroOwnersMask();
    availableOwners[_m_pNewHero->getOwner()] = true;
    for (u32 player = 0; player < kNumPlayers; player++) {
        if (availableOwners[player])
            _m_ownerCombo.setItemData(_m_ownerCombo.add(akPlayerTraits[player].m_pName), player);
    }
    i32 index;
    for (index = 0; TPlayer(_m_ownerCombo.itemData(index)) != _m_pNewHero->getOwner(); index++)
        ;
    _m_ownerCombo.select(index);
}

void TRandomHeroPropsGeneralPage::onOK()
{
    THeroPropsGeneralPage::onOK();
    TPlayer owner = TPlayer(_m_ownerCombo.itemData(_m_ownerCombo.selected()));
    if (owner != _m_pNewHero->getOwner())
        _m_newMap.setHeroOwner(_m_bSecondLayer, _m_objectID, owner);
    _m_bModified = THeroPropsGeneralPage::wasModified() || _m_bModified
                   || _m_pNewHero->getOwner() != _m_pOldHero->getOwner();
}

TIdentifiedHeroPropsGeneralPage::TIdentifiedHeroPropsGeneralPage(
    i32 nIDTemplate, TIdentifiedHeroPropsGeneralPageParentSheet* pParentSheet, const TGameMap& oldMap,
    TGameMap& newMap, bool bSecondLayer, u32 objID)
    : THeroPropsGeneralPage(nIDTemplate, oldMap, newMap, bSecondLayer, objID),
      _m_pParentSheet(pParentSheet),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldHero(_getOldHero()),
      _m_pNewHero(_getNewHero()),
      _m_bModified(false)
{
    assert(_m_pParentSheet != NULL);
    onSelect(IDC_IDENTITY_COMBO, &TIdentifiedHeroPropsGeneralPage::OnSelChangeIdentityCombo);
    onStep(IDC_PORTRAIT_SPIN, &TIdentifiedHeroPropsGeneralPage::OnDeltaposPortraitSpin);
    onChange(IDC_NAME_EDIT, &TIdentifiedHeroPropsGeneralPage::OnChangeNameEdit);
    onClick(IDC_CUSTOMIZE_NAME_CHECK, &TIdentifiedHeroPropsGeneralPage::OnCustomizeNameCheck);
    onClick(IDC_CUSTOMIZE_PORTRAIT_CHECK, &TIdentifiedHeroPropsGeneralPage::OnCustomizePortraitCheck);
    bindRadio(IDC_DEFAULT_GENDER_RADIO, _m_gender);
}

// A hero of another class refills the identity combo with that class's
// available heroes, the edited hero's own identity included when it is of
// that class.
void TIdentifiedHeroPropsGeneralPage::setHeroID(THeroID heroID)
{
    THeroClass heroClass = THero::s_akTraits[heroID].m_class;
    THeroClass oldHeroClass = THero::s_akTraits[_m_heroID].m_class;
    _m_heroID = heroID;
    if (heroClass != oldHeroClass) {
        _m_identityCombo.clear();
        std::set<THeroID> heroes = _m_newMap.getAvailableHeroesInClass(heroClass);
        if (heroClass == _m_pNewHero->getHeroClass())
            heroes.insert(_m_pNewHero->getHeroID());
        for (std::set<THeroID>::const_iterator it = heroes.begin(); it != heroes.end(); ++it)
            _m_identityCombo.setItemData(_m_identityCombo.add(_m_newMap.getHeroPrototype(*it).getName()), *it);
    }
    i32 index;
    for (index = 0; THeroID(_m_identityCombo.itemData(index)) != _m_heroID; index++)
        ;
    _m_identityCombo.select(index);
    _onSetHeroID();
}

const TIdentifiedHero* TIdentifiedHeroPropsGeneralPage::_getOldHero() const
{
    const TGameMap::TLayer& layer = _m_oldMap.getLayer(_m_bSecondLayer);
    const TGameObject* pObject = layer.getPObject(_m_objectID);
    const TIdentifiedHero* pHero = dynamic_cast<const TIdentifiedHero*>(pObject);
    if (pHero == NULL)
        pHero = dynamic_cast<const TIdentifiedHero*>(dynamic_cast<const TTown*>(pObject)->getPVisitingHero());
    return pHero;
}

TIdentifiedHero* TIdentifiedHeroPropsGeneralPage::_getNewHero()
{
    TGameMap::TLayer* pLayer = _m_newMap.getPLayer(_m_bSecondLayer);
    TGameObject* pObject = pLayer->getPObject(_m_objectID);
    TIdentifiedHero* pHero = dynamic_cast<TIdentifiedHero*>(pObject);
    if (pHero == NULL)
        pHero = dynamic_cast<TIdentifiedHero*>(dynamic_cast<TTown*>(pObject)->getPVisitingHero());
    return pHero;
}

// Show the new identity's defaults where they are not customized: the
// experience, name and portrait, and the default gender's label. Then
// tell the sheet, which passes the identity to its other pages.
void TIdentifiedHeroPropsGeneralPage::_onSetHeroID()
{
    _setDefaultExperience(_m_heroID);
    const THeroPrototype& prototype = _m_newMap.getHeroPrototype(_m_heroID);
    if (!_m_customizeNameCheck.check())
        _m_nameEdit.setText(prototype.getName());
    if (!_m_customizePortraitCheck.check())
        _setPortrait(prototype.getPortrait());
    _m_defaultGenderRadio.setText(
        TFormattedStdString(SHeroPropsGeneralPageText::kDefaultGenderRadioFmtStr,
                            prototype.getSex() == eSexMale ? SHeroPropsGeneralPageText::kMaleStr
                                                          : SHeroPropsGeneralPageText::kFemaleStr));
    _m_pParentSheet->onSetHeroID(_m_heroID);
}

inline void TIdentifiedHeroPropsGeneralPage::_adjustPortrait(i32& portrait)
{
    if (portrait == ROE_CATHERINE_ID)
        portrait = eHeroCatherine;
    else if (portrait == ROE_SECOND_SPECIAL_ID)
        portrait = GENERAL_KENDAL_PORTRAIT;
}

// Show a portrait, or none for a number that is no portrait's.
void TIdentifiedHeroPropsGeneralPage::_setPortrait(i32 portrait)
{
    if (_m_newMap.getVersion() == GAME_VERSION_ROE)
        _adjustPortrait(portrait);
    if (portrait >= 0 && portrait < kNumHeroPortraits)
        _m_portraitStatic.setImage(heroPortrait(portrait));
    else
        _m_portraitStatic.setImage(dialogs::Image());
}

// Fill the identity combo with the class's available heroes and the
// hero's own, and show the name, portrait and gender. The portrait spin
// counts the version's portraits one at a time; before Armageddon's Blade
// only the default gender can be chosen.
void TIdentifiedHeroPropsGeneralPage::onInit()
{
    control(IDC_IDENTITY_STATIC).setText(SHeroPropsGeneralPageText::kIdentityStaticStr);
    control(IDC_NAME_STATIC).setText(SHeroPropsGeneralPageText::kNameStaticStr);
    control(IDC_PORTRAIT_STATIC).setText(SHeroPropsGeneralPageText::kPortraitStaticStr);
    control(IDC_CUSTOMIZE_NAME_CHECK).setText(SHeroPropsGeneralPageText::kCustomizeNameCheckStr);
    control(IDC_CUSTOMIZE_PORTRAIT_CHECK).setText(SHeroPropsGeneralPageText::kCustomizePortraitCheckStr);
    control(IDC_GENDER_STATIC).setText(SHeroPropsGeneralPageText::kGenderStaticStr);
    control(IDC_MALE_RADIO).setText(SHeroPropsGeneralPageText::kMaleRadioStr);
    control(IDC_FEMALE_RADIO).setText(SHeroPropsGeneralPageText::kFemaleRadioStr);
    _m_bModified = false;
    _m_heroID = _m_pNewHero->getHeroID();
    _m_name = _m_pNewHero->getName();
    _m_portrait = _m_pNewHero->getPortrait();
    _m_gender = _m_pNewHero->getSex() + 1;
    EGameVersion version = _m_newMap.getVersion();
    THeroPropsGeneralPage::onInit();
    const THero::TTraits& traits = THero::s_akTraits[_m_heroID];
    const THeroPrototype& prototype = _m_newMap.getHeroPrototype(_m_heroID);
    std::set<THeroID> heroes = _m_newMap.getAvailableHeroesInClass(traits.m_class);
    assert(heroes.count(_m_heroID) == 0);
    heroes.insert(_m_heroID);
    for (std::set<THeroID>::const_iterator it = heroes.begin(); it != heroes.end(); ++it)
        _m_identityCombo.setItemData(_m_identityCombo.add(_m_newMap.getHeroPrototype(*it).getName()), *it);
    i32 index;
    for (index = 0; THeroID(_m_identityCombo.itemData(index)) != _m_heroID; index++)
        ;
    _m_identityCombo.select(index);
    bool bCustomName = _m_pNewHero->getBCustomName();
    _m_bNameIsSpace = _isspace(_m_name);
    _m_customizeNameCheck.setCheck(bCustomName);
    _m_nameEdit.setLimit(THeroPrototype::s_kMaxNameLen);
    _m_nameEdit.enable(bCustomName);
    _m_nameEdit.setText(bCustomName ? _m_name : prototype.getName());
    widenPortrait(_m_portraitStatic, _m_portraitSpin);
    _setPortrait(_m_pNewHero->getBCustomPortrait() ? _m_portrait : prototype.getPortrait());
    _m_customizePortraitCheck.setCheck(_m_pNewHero->getBCustomPortrait());
    _m_portraitSpin.setRange(0, _getNumPortraits(version) - 1);
    _m_portraitSpin.setLongestStep(1);
    _m_portraitSpin.enable(_m_pNewHero->getBCustomPortrait());
    if (_m_pNewHero->getBCustomPortrait())
        _m_portraitSpin.setPosition(_m_portrait);
    _m_defaultGenderRadio.setText(
        TFormattedStdString(SHeroPropsGeneralPageText::kDefaultGenderRadioFmtStr,
                            prototype.getSex() == eSexMale ? SHeroPropsGeneralPageText::kMaleStr
                                                          : SHeroPropsGeneralPageText::kFemaleStr));
    if (version < GAME_VERSION_AB) {
        _m_maleRadio.enable(false);
        _m_femaleRadio.enable(false);
    }
#if HOMM3_FIX_BUGS
    if (bCustomName && _m_bNameIsSpace)
        _m_pParentSheet->onDisableOK();
#endif
}

// Write the page into the hero: a new identity through the map, the custom
// name or none, the custom portrait (moved for a Restoration of Erathia
// map) and the gender. The gender radios are default, male and female, the
// hero's sex plus one.
void TIdentifiedHeroPropsGeneralPage::onOK()
{
    THeroPropsGeneralPage::onOK();
    if (_m_heroID != _m_pNewHero->getHeroID())
        _m_newMap.setHeroID(_m_bSecondLayer, _m_objectID, _m_heroID);
    bool bCustom = _m_customizeNameCheck.check() != 0;
    assert(!bCustom || !_m_bNameIsSpace);
    _m_pNewHero->setBCustomName(bCustom);
    if (bCustom) {
        _m_name = _m_nameEdit.text();
        _m_pNewHero->setName(_m_name);
    } else
        _m_pNewHero->setName(std::string());
    bCustom = _m_customizePortraitCheck.check() != 0;
    _m_pNewHero->setBCustomPortrait(bCustom);
    if (bCustom) {
        if (_m_newMap.getVersion() == GAME_VERSION_ROE)
            _adjustPortrait(_m_portrait);
        _m_pNewHero->setPortrait(_m_portrait);
    }
    _m_pNewHero->setSex(_m_gender - 1);
    _m_bModified = THeroPropsGeneralPage::wasModified() || _m_bModified
                   || _m_pNewHero->getHeroID() != _m_pOldHero->getHeroID()
                   || _m_pOldHero->getBCustomName() != _m_pNewHero->getBCustomName()
                   || _m_pNewHero->getName() != _m_pOldHero->getName()
                   || _m_pOldHero->getBCustomPortrait() != _m_pNewHero->getBCustomPortrait()
                   || _m_pNewHero->getPortrait() != _m_pOldHero->getPortrait()
                   || _m_pNewHero->getSex() != _m_pOldHero->getSex();
}

void TIdentifiedHeroPropsGeneralPage::OnSelChangeIdentityCombo()
{
    THeroID heroID = THeroID(_m_identityCombo.itemData(_m_identityCombo.selected()));
    if (heroID != _m_heroID) {
        _m_heroID = heroID;
        _onSetHeroID();
    }
}

// Show the portrait the spin moves to; a step out of the version's range is
// refused.
bool TIdentifiedHeroPropsGeneralPage::OnDeltaposPortraitSpin(i32 position, i32 step)
{
    i32 portrait = position + step;
    i32 numPortraits = _getNumPortraits(_m_newMap.getVersion());
    if (portrait < 0 || portrait >= numPortraits)
        return false;
    _setPortrait(portrait);
    _m_portrait = portrait;
    return true;
}

// Tell the sheet when a custom name turns blank or stops being blank.
void TIdentifiedHeroPropsGeneralPage::OnChangeNameEdit()
{
    if (_m_nameEdit.isEnabled()) {
        _m_name = _m_nameEdit.text();
        if (!_isspace(_m_name)) {
            if (_m_bNameIsSpace) {
                _m_pParentSheet->onEnableOK();
                _m_bNameIsSpace = false;
            }
        } else if (!_m_bNameIsSpace) {
            _m_pParentSheet->onDisableOK();
            _m_bNameIsSpace = true;
        }
    }
}

// Customizing shows the custom name kept so far, and a blank one holds OK
// off; uncustomizing shows the identity's name and releases OK.
void TIdentifiedHeroPropsGeneralPage::OnCustomizeNameCheck()
{
    if (_m_customizeNameCheck.check()) {
        _m_nameEdit.setText(_m_name);
        _m_nameEdit.enable();
        if (_m_bNameIsSpace)
            _m_pParentSheet->onDisableOK();
        _m_nameEdit.focus();
    } else {
        _m_nameEdit.enable(false);
        _m_nameEdit.setText(_m_newMap.getHeroPrototype(_m_heroID).getName());
        if (_m_bNameIsSpace)
            _m_pParentSheet->onEnableOK();
    }
}

void TIdentifiedHeroPropsGeneralPage::OnCustomizePortraitCheck()
{
    if (_m_customizePortraitCheck.check()) {
        _setPortrait(_m_portrait);
        _m_portraitSpin.enable();
        _m_portraitSpin.setPosition(_m_portrait);
    } else {
        _setPortrait(_m_newMap.getHeroPrototype(_m_heroID).getPortrait());
        _m_portraitSpin.enable(false);
    }
}

TNonRandomHeroPropsGeneralPage::TNonRandomHeroPropsGeneralPage(TIdentifiedHeroPropsGeneralPageParentSheet* pParentSheet,
                                                               const TGameMap& oldMap, TGameMap& newMap,
                                                               bool bSecondLayer, u32 objID, bool bAnyAvailableOwner)
    : TIdentifiedHeroPropsGeneralPage(TNonRandomHeroPropsGeneralPage::IDD, pParentSheet, oldMap, newMap, bSecondLayer, objID),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_bAnyAvailableOwner(bAnyAvailableOwner),
      _m_pOldHero(_getOldHero()),
      _m_pNewHero(_getNewHero()),
      _m_bModified(false)
{
    assert(_m_pOldHero != NULL && _m_pNewHero != NULL);
    bindText(IDC_CLASS_NAME_STATIC, _m_className);
}

const TNonRandomHero* TNonRandomHeroPropsGeneralPage::_getOldHero() const
{
    const TGameMap::TLayer& layer = _m_oldMap.getLayer(_m_bSecondLayer);
    const TGameObject* pObject = layer.getPObject(_m_objectID);
    const TNonRandomHero* pHero = dynamic_cast<const TNonRandomHero*>(pObject);
    if (pHero == NULL)
        pHero = dynamic_cast<const TNonRandomHero*>(dynamic_cast<const TTown*>(pObject)->getPVisitingHero());
    return pHero;
}

TNonRandomHero* TNonRandomHeroPropsGeneralPage::_getNewHero()
{
    TGameMap::TLayer* pLayer = _m_newMap.getPLayer(_m_bSecondLayer);
    TGameObject* pObject = pLayer->getPObject(_m_objectID);
    TNonRandomHero* pHero = dynamic_cast<TNonRandomHero*>(pObject);
    if (pHero == NULL)
        pHero = dynamic_cast<TNonRandomHero*>(dynamic_cast<TTown*>(pObject)->getPVisitingHero());
    return pHero;
}

void TNonRandomHeroPropsGeneralPage::onInit()
{
    control(IDC_CLASS_STATIC).setText(SHeroPropsGeneralPageText::kClassStaticStr);
    control(IDC_PLAYER_STATIC).setText(SHeroPropsGeneralPageText::kPlayerStaticStr);
    _m_bModified = false;
    _m_className = _m_pNewHero->getClassTraits().m_name;
    TIdentifiedHeroPropsGeneralPage::onInit();
    TPlayerMask availableOwners;
    if (_m_bAnyAvailableOwner)
        availableOwners = _m_newMap.getAvailableHeroOwnersMask();
    availableOwners[_m_pNewHero->getOwner()] = true;
    for (u32 player = 0; player < kNumPlayers; player++) {
        if (availableOwners[player])
            _m_ownerCombo.setItemData(_m_ownerCombo.add(akPlayerTraits[player].m_pName), player);
    }
    i32 index;
    for (index = 0; TPlayer(_m_ownerCombo.itemData(index)) != _m_pNewHero->getOwner(); index++)
        ;
    _m_ownerCombo.select(index);
}

void TNonRandomHeroPropsGeneralPage::onOK()
{
    TIdentifiedHeroPropsGeneralPage::onOK();
    TPlayer owner = TPlayer(_m_ownerCombo.itemData(_m_ownerCombo.selected()));
    if (owner != _m_pNewHero->getOwner())
        _m_newMap.setHeroOwner(_m_bSecondLayer, _m_objectID, owner);
    _m_bModified = TIdentifiedHeroPropsGeneralPage::wasModified() || _m_bModified
                   || _m_pNewHero->getOwner() != _m_pOldHero->getOwner();
}

TPrisonPropsGeneralPage::TPrisonPropsGeneralPage(TIdentifiedHeroPropsGeneralPageParentSheet* pParentSheet,
                                                 const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID)
    : TIdentifiedHeroPropsGeneralPage(TPrisonPropsGeneralPage::IDD, pParentSheet, oldMap, newMap, bSecondLayer, objID),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldPrison(_getOldPrison()),
      _m_pNewPrison(_getNewPrison()),
      _m_bModified(false)
{
    assert(_m_pOldPrison != NULL && _m_pNewPrison != NULL);
    onSelect(IDC_CLASS_COMBO, &TPrisonPropsGeneralPage::OnSelChangeClassCombo);
}

const TPrison* TPrisonPropsGeneralPage::_getOldPrison() const
{
    const TGameMap::TLayer& layer = _m_oldMap.getLayer(_m_bSecondLayer);
    return dynamic_cast<const TPrison*>(layer.getPObject(_m_objectID));
}

TPrison* TPrisonPropsGeneralPage::_getNewPrison()
{
    TGameMap::TLayer* pLayer = _m_newMap.getPLayer(_m_bSecondLayer);
    return dynamic_cast<TPrison*>(pLayer->getPObject(_m_objectID));
}

// The class combo offers the classes with heroes still available and the
// prisoner's own.
void TPrisonPropsGeneralPage::onInit()
{
    control(IDC_CLASS_STATIC).setText(SHeroPropsGeneralPageText::kClassStaticStr);
    _m_bModified = false;
    const THero::TTraits& traits = THero::s_akTraits[_m_pNewPrison->getHeroID()];
    _m_heroClass = traits.m_class;
    TIdentifiedHeroPropsGeneralPage::onInit();
    std::set<THeroClass> heroClasses;
    for (THeroClass heroClass = THeroClass(0); heroClass < kNumHeroClasses; heroClass = THeroClass(heroClass + 1)) {
        if (_m_newMap.getAvailableHeroesInClass(heroClass).size() > 0)
            heroClasses.insert(heroClass);
    }
    heroClasses.insert(_m_heroClass);
    for (std::set<THeroClass>::const_iterator it = heroClasses.begin(); it != heroClasses.end(); ++it)
        _m_classCombo.setItemData(_m_classCombo.add(THero::s_akClassTraits[*it].m_name), *it);
    i32 index;
    for (index = 0; THeroClass(_m_classCombo.itemData(index)) != _m_heroClass; index++)
        ;
    _m_classCombo.select(index);
}

void TPrisonPropsGeneralPage::onOK()
{
    TIdentifiedHeroPropsGeneralPage::onOK();
    _m_bModified = TIdentifiedHeroPropsGeneralPage::wasModified() || _m_bModified;
}

// Another class picks its lowest-numbered available hero, the prisoner's
// own identity counting when the class is its own.
void TPrisonPropsGeneralPage::OnSelChangeClassCombo()
{
    THeroClass heroClass = THeroClass(_m_classCombo.itemData(_m_classCombo.selected()));
    if (heroClass != _m_heroClass) {
        _m_heroClass = heroClass;
        std::set<THeroID> heroes = _m_newMap.getAvailableHeroesInClass(heroClass);
        if (_m_heroClass == _m_pNewPrison->getHeroClass())
            heroes.insert(_m_pNewPrison->getHeroID());
        setHeroID(*heroes.begin());
    }
}
