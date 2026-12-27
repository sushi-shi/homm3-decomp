// The hero property sheets. Each sheet's caption names its object type.
#include "Editor/common.h"

#include <assert.h>

#include "adventureobjecttype.h"
#include "objnames.h"
#include "Editor/FormattedStdString.h"
#include "Editor/HeroPropsArtifactsPage.h"
#include "Editor/HeroPropsBiographyPage.h"
#include "Editor/HeroPropsPriSkillsPage.h"
#include "Editor/HeroPropsSecSkillsPage.h"
#include "Editor/HeroPropsSheet.h"
#include "Editor/HeroPropsSpellsPage.h"
#include "Editor/MapEditorText.h"
#include "Editor/Town.h"

THeroPropsSheet::THeroPropsSheet(const std::string& caption, const TGameMap& oldMap, bool bSecondLayer, u32 objID)
    : Sheet(caption),
      _m_map(oldMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldHero(_getOldHero()),
      _m_pNewMap(NULL),
      _m_pNewHero(NULL),
      _m_disableOKCtr(0)
{
    assert(_m_pOldHero != NULL);
}

THeroPropsSheet::~THeroPropsSheet() = default;

const THero* THeroPropsSheet::_getOldHero() const
{
    const TGameMap::TLayer& layer = _m_map.getLayer(_m_bSecondLayer);
    const TGameObject* pObject = layer.getPObject(_m_objectID);
    const THero* pHero = dynamic_cast<const THero*>(pObject);
    if (pHero == NULL)
        pHero = dynamic_cast<const TTown*>(pObject)->getPVisitingHero();
    return pHero;
}

void THeroPropsSheet::_setNewMap(TGameMap* pNewMap)
{
    _m_pNewMap = pNewMap;
    TGameMap::TLayer* pLayer = pNewMap->getPLayer(_m_bSecondLayer);
    TGameObject* pObject = pLayer->getPObject(_m_objectID);
    _m_pNewHero = dynamic_cast<THero*>(pObject);
    if (_m_pNewHero == NULL)
        _m_pNewHero = dynamic_cast<TTown*>(pObject)->getPVisitingHero();
    assert(_m_pNewHero != NULL);
}

// The creatures page offers random creatures to a random hero only.
void THeroPropsSheet::_addPages(bool bRandomHero)
{
    EGameVersion mapVersion = _m_pNewMap->getVersion();
    _m_pCreaturesPage.reset(new THeroPropsCreaturesPage(this, _m_pOldHero, _m_pNewHero, mapVersion, bRandomHero));
    addPage(*_m_pCreaturesPage);
    _m_pPriSkillsPage = std::make_unique<THeroPropsPriSkillsPage>(_m_pOldHero, _m_pNewHero, mapVersion);
    addPage(*_m_pPriSkillsPage);
    _m_pSecSkillsPage = std::make_unique<THeroPropsSecSkillsPage>(_m_pOldHero, _m_pNewHero);
    addPage(*_m_pSecSkillsPage);
    _m_pArtifactsPage = std::make_unique<THeroPropsArtifactsPage>(_m_pOldHero, _m_pNewHero, mapVersion);
    addPage(*_m_pArtifactsPage);
    _m_pSpellsPage = std::make_unique<THeroPropsSpellsPage>(_m_pOldHero, _m_pNewHero, mapVersion);
    addPage(*_m_pSpellsPage);
}

bool THeroPropsSheet::wasModified() const
{
    return _m_pCreaturesPage->wasModified() || _m_pPriSkillsPage->wasModified() || _m_pSecSkillsPage->wasModified()
           || _m_pArtifactsPage->wasModified() || _m_pSpellsPage->wasModified();
}

// A page lets OK go; the last one to do so enables it.
//
// Retail bug: a page that opens with an invalid entry, a custom army without
// a creature or a blank custom name, does not hold OK off. A valid entry then
// takes the count below zero, and OK stays enabled when the entry becomes
// invalid again.
void THeroPropsSheet::onEnableOK()
{
    if (--_m_disableOKCtr == 0)
        control(IDOK).enable();
}

// A page holds OK off; the first one to do so disables it.
void THeroPropsSheet::onDisableOK()
{
    if (_m_disableOKCtr++ == 0)
        control(IDOK).enable(false);
}

// Show every page once, the last first, so all of them exist before the
// sheet hands them defaults; a derived sheet then shows its own pages the
// same way, ending on the first.
void THeroPropsSheet::onInit()
{
    Sheet::onInit();
    setActivePage(*_m_pSpellsPage);
    setActivePage(*_m_pArtifactsPage);
    setActivePage(*_m_pSecSkillsPage);
    setActivePage(*_m_pPriSkillsPage);
    setActivePage(*_m_pCreaturesPage);
}

TRandomHeroPropsSheet::TRandomHeroPropsSheet(TGameMap* pMap, bool bSecondLayer, u32 objID, bool bAnyAvailableOwner)
    : THeroPropsSheet(TFormattedStdString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[RANDOM_HERO].m_name),
                      *pMap, bSecondLayer, objID),
      _m_pMap(pMap),
      _m_bSecondLayer(bSecondLayer)
{
    _m_pNewMap = std::make_unique<TGameMap>(*_m_pMap);
    _setNewMap(_m_pNewMap.get());
    _m_pGeneralPage = std::make_unique<TRandomHeroPropsGeneralPage>(*_m_pMap, *_m_pNewMap, _m_bSecondLayer, objID,
                                                                    bAnyAvailableOwner);
    addPage(*_m_pGeneralPage);
    _addPages(true);
}

TRandomHeroPropsSheet::~TRandomHeroPropsSheet() = default;

bool TRandomHeroPropsSheet::wasModified() const
{
    return THeroPropsSheet::wasModified() || _m_pGeneralPage->wasModified();
}

i32 TRandomHeroPropsSheet::run()
{
    i32 result = Sheet::run();
    if (result == IDOK && wasModified())
        *_m_pMap = *_m_pNewMap;
    return result;
}

void TRandomHeroPropsSheet::onInit()
{
    THeroPropsSheet::onInit();
    setActivePage(*_m_pGeneralPage);
}

TNonRandomHeroPropsSheet::TNonRandomHeroPropsSheet(TGameMap* pMap, bool bSecondLayer, u32 objID,
                                                   bool bAnyAvailableOwner)
    : THeroPropsSheet(TFormattedStdString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[HERO].m_name),
                      *pMap, bSecondLayer, objID),
      _m_pMap(pMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldHero(NULL),
      _m_pNewHero(NULL)
{
    _m_pNewMap = std::make_unique<TGameMap>(*_m_pMap);
    const TGameMap& oldMap = *_m_pMap;
    const TGameMap::TLayer& oldLayer = oldMap.getLayer(_m_bSecondLayer);
    const TGameObject* pOldObject = oldLayer.getPObject(_m_objectID);
    _m_pOldHero = dynamic_cast<const TNonRandomHero*>(pOldObject);
    if (_m_pOldHero == NULL)
        _m_pOldHero = dynamic_cast<const TTown*>(pOldObject)->getPVisitingHero();
    TGameMap::TLayer* pNewLayer = _m_pNewMap->getPLayer(_m_bSecondLayer);
    TGameObject* pNewObject = pNewLayer->getPObject(_m_objectID);
    _m_pNewHero = dynamic_cast<TNonRandomHero*>(pNewObject);
    if (_m_pNewHero == NULL)
        _m_pNewHero = dynamic_cast<TTown*>(pNewObject)->getPVisitingHero();
    assert(_m_pOldHero != NULL && _m_pNewHero != NULL);
    _setNewMap(_m_pNewMap.get());
    _m_pGeneralPage.reset(new TNonRandomHeroPropsGeneralPage(this, *_m_pMap, *_m_pNewMap, _m_bSecondLayer, objID,
                                                             bAnyAvailableOwner));
    _m_pBiographyPage = std::make_unique<THeroPropsBiographyPage>(_m_pOldHero, _m_pNewHero, _m_pNewMap->getVersion());
    addPage(*_m_pGeneralPage);
    addPage(*_m_pBiographyPage);
    _addPages(false);
}

void TNonRandomHeroPropsSheet::onEnableOK()
{
    THeroPropsSheet::onEnableOK();
}

void TNonRandomHeroPropsSheet::onDisableOK()
{
    THeroPropsSheet::onDisableOK();
}

TNonRandomHeroPropsSheet::~TNonRandomHeroPropsSheet() = default;

bool TNonRandomHeroPropsSheet::wasModified() const
{
    return THeroPropsSheet::wasModified() || _m_pGeneralPage->wasModified() || _m_pBiographyPage->wasModified();
}

i32 TNonRandomHeroPropsSheet::run()
{
    i32 result = Sheet::run();
    if (result == IDOK && wasModified())
        *_m_pMap = *_m_pNewMap;
    return result;
}

TPrisonPropsSheet::TPrisonPropsSheet(TGameMap* pMap, bool bSecondLayer, u32 objID)
    : THeroPropsSheet(TFormattedStdString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[PRISON].m_name),
                      *pMap, bSecondLayer, objID),
      _m_pMap(pMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldPrison(NULL),
      _m_pNewPrison(NULL)
{
    _m_pNewMap = std::make_unique<TGameMap>(*_m_pMap);
    const TGameMap& oldMap = *_m_pMap;
    const TGameMap::TLayer& oldLayer = oldMap.getLayer(_m_bSecondLayer);
    _m_pOldPrison = dynamic_cast<const TPrison*>(oldLayer.getPObject(_m_objectID));
    TGameMap::TLayer* pNewLayer = _m_pNewMap->getPLayer(_m_bSecondLayer);
    _m_pNewPrison = dynamic_cast<TPrison*>(pNewLayer->getPObject(_m_objectID));
    assert(_m_pOldPrison != NULL && _m_pNewPrison != NULL);
    _setNewMap(_m_pNewMap.get());
    _m_pGeneralPage.reset(new TPrisonPropsGeneralPage(this, *_m_pMap, *_m_pNewMap, _m_bSecondLayer, objID));
    _m_pBiographyPage =
        std::make_unique<THeroPropsBiographyPage>(_m_pOldPrison, _m_pNewPrison, _m_pNewMap->getVersion());
    addPage(*_m_pGeneralPage);
    addPage(*_m_pBiographyPage);
    _addPages(false);
}

TPrisonPropsSheet::~TPrisonPropsSheet() = default;

// Give the pages the hero identity's biography, skills, artifacts and
// spells to show while uncustomized.
void TNonRandomHeroPropsSheet::onInit()
{
    THeroPropsSheet::onInit();
    setActivePage(*_m_pBiographyPage);
    setActivePage(*_m_pGeneralPage);
    const THeroPrototype& prototype = _m_pNewMap->getHeroPrototype(_m_pNewHero->getHeroID());
    _m_pBiographyPage->setDefaultBiography(prototype.getBiography());
    getPPriSkillsPage()->setDefaultPrimarySkills(prototype.getPrimarySkills());
    getPSecSkillsPage()->setDefaultSecondarySkills(prototype.getSecondarySkills());
    getPArtifactsPage()->setDefaultArtifacts(prototype.getArtifacts());
    getPSpellsPage()->setDefaultSpells(prototype.getSpells());
}

// The general page picked another identity: give the pages its defaults.
void TNonRandomHeroPropsSheet::onSetHeroID(THeroID heroID)
{
    const THeroPrototype& prototype = _m_pNewMap->getHeroPrototype(heroID);
    _m_pBiographyPage->setDefaultBiography(prototype.getBiography());
    getPPriSkillsPage()->setDefaultPrimarySkills(prototype.getPrimarySkills());
    getPSecSkillsPage()->setDefaultSecondarySkills(prototype.getSecondarySkills());
    getPArtifactsPage()->setDefaultArtifacts(prototype.getArtifacts());
    getPSpellsPage()->setDefaultSpells(prototype.getSpells());
}

void TPrisonPropsSheet::onEnableOK()
{
    THeroPropsSheet::onEnableOK();
}

void TPrisonPropsSheet::onDisableOK()
{
    THeroPropsSheet::onDisableOK();
}

bool TPrisonPropsSheet::wasModified() const
{
    return THeroPropsSheet::wasModified() || _m_pGeneralPage->wasModified() || _m_pBiographyPage->wasModified();
}

i32 TPrisonPropsSheet::run()
{
    i32 result = Sheet::run();
    if (result == IDOK && wasModified())
        *_m_pMap = *_m_pNewMap;
    return result;
}

void TPrisonPropsSheet::onInit()
{
    THeroPropsSheet::onInit();
    setActivePage(*_m_pBiographyPage);
    setActivePage(*_m_pGeneralPage);
    const THeroPrototype& prototype = _m_pNewMap->getHeroPrototype(_m_pNewPrison->getHeroID());
    _m_pBiographyPage->setDefaultBiography(prototype.getBiography());
    getPPriSkillsPage()->setDefaultPrimarySkills(prototype.getPrimarySkills());
    getPSecSkillsPage()->setDefaultSecondarySkills(prototype.getSecondarySkills());
    getPArtifactsPage()->setDefaultArtifacts(prototype.getArtifacts());
    getPSpellsPage()->setDefaultSpells(prototype.getSpells());
}

void TPrisonPropsSheet::onSetHeroID(THeroID heroID)
{
    const THeroPrototype& prototype = _m_pNewMap->getHeroPrototype(heroID);
    _m_pBiographyPage->setDefaultBiography(prototype.getBiography());
    getPPriSkillsPage()->setDefaultPrimarySkills(prototype.getPrimarySkills());
    getPSecSkillsPage()->setDefaultSecondarySkills(prototype.getSecondarySkills());
    getPArtifactsPage()->setDefaultArtifacts(prototype.getArtifacts());
    getPSpellsPage()->setDefaultSpells(prototype.getSpells());
}
