// The general page of the town property sheet. The visiting hero is added
// to, edited in and removed from the map's copy directly; a town whose owner
// cannot keep a hero loses its visitor once the user agrees. A random town
// takes its alignment from the Shadow of Death map format on.
#include "Editor/common.h"

#include <assert.h>
#include <memory>
#include <string>

#include "Editor/FormattedStdString.h"
#include "Editor/GameMap.h"
#include "Editor/Hero.h"
#include "Editor/HeroPropsSheet.h"
#include "Editor/MapEditorText.h"
#include "Editor/Player.h"
#include "Editor/SelectHeroClassDlg.h"
#include "Editor/StringUtil.h"
#include "Editor/Town.h"
#include "Editor/TownPropsGeneralPage.h"

TTownPropsGeneralPage::TTownPropsGeneralPage(TTownPropsGeneralPageParentSheet* pParentSheet, const TGameMap& oldMap,
                                             TGameMap& newMap, bool bSecondLayer, u32 objID)
    : Page(TTownPropsGeneralPage::IDD),
      _m_pParentSheet(pParentSheet),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldTown(_getOldTown()),
      _m_bIsMainTown(false),
      _m_bNameIsSpace(false),
      _m_bModified(false),
      _m_bVisitingHeroModified(false)
{
    assert(_m_pOldTown != NULL);
    _m_bCustomName = 0;
    if (_m_pOldTown->getOwner() != ePlayerNone) {
        // The town is the main town when its owner's main town is this one and
        // the owner generates a hero there.
        const TPlayerInfo& ownerInfo = _m_oldMap.getPlayers()[_m_pOldTown->getOwner()];
        _m_bIsMainTown = ownerInfo.getMainTownRef() == TMapObjectRef(_m_bSecondLayer, _m_objectID)
                         && ownerInfo.getBGenerateHero();
    }
    setText(kGeneralPageCaptionStr);
    bindText(IDC_TYPE_STATIC, _m_townType);
    bindText(IDC_VISITING_HERO_CLASS_STATIC, _m_visitingHeroClass);
    bindText(IDC_VISITING_HERO_NAME_STATIC, _m_visitingHeroName);
    bindCheck(IDC_CUSTOMIZE_CHECK, _m_bCustomName);
    bindText(IDC_NAME_EDIT, _m_name);
    onClick(IDC_ADD_HERO_BUTTON, &TTownPropsGeneralPage::OnVisitingAddButton);
    onClick(IDC_EDIT_HERO_BUTTON, &TTownPropsGeneralPage::OnVisitingEditButton);
    onClick(IDC_REMOVE_HERO_BUTTON, &TTownPropsGeneralPage::OnVisitingRemoveButton);
    onChange(IDC_NAME_EDIT, &TTownPropsGeneralPage::OnChangeNameEdit);
    onClick(IDC_CUSTOMIZE_CHECK, &TTownPropsGeneralPage::OnCustomizeCheck);
    onSelect(IDC_PLAYER_COMBO, &TTownPropsGeneralPage::OnSelChangePlayerCombo);
}

// Offer the hero classes (and the random class) the map can still create
// for the town's owner; with none left, say so.
std::unique_ptr<THero> TTownPropsGeneralPage::_createHero()
{
    TTown* pNewTown = _getNewTown();
    THeroClassMask availableClasses(0);
    for (u32 heroClass = 0; heroClass < kNumHeroClasses + 1; heroClass++)
        availableClasses[heroClass] =
            _m_newMap.canCreate(THero::s_akClassTraits[heroClass].m_objType, pNewTown->getOwner());
    if (availableClasses.none()) {
        dialogs::messageBox(kNoMoreHeroesStr, kAppTitleStr);
        return nullptr;
    }
    TSelectHeroClassDlg selectHeroClassDlg(availableClasses, _m_newMap.getVersion());
    if (selectHeroClassDlg.run() != IDOK)
        return nullptr;
    std::auto_ptr<TGameObject> pObject = _m_newMap.createObject(
        THero::s_akClassTraits[selectHeroClassDlg.getHeroClass()].m_objType, pNewTown->getOwner());
    return std::unique_ptr<THero>(dynamic_cast<THero*>(pObject.release()));
}

const TTown* TTownPropsGeneralPage::_getOldTown() const
{
    const TGameMap::TLayer& layer = _m_oldMap.getLayer(_m_bSecondLayer);
    return dynamic_cast<const TTown*>(layer.getPObject(_m_objectID));
}

TTown* TTownPropsGeneralPage::_getNewTown()
{
    TGameMap::TLayer* pLayer = _m_newMap.getPLayer(_m_bSecondLayer);
    return dynamic_cast<TTown*>(pLayer->getPObject(_m_objectID));
}

// Name the controls and load the town: its type, its name ("unknown" unless
// customized) and its visiting hero's class and name. The name is limited to
// 12 characters before Armageddon's Blade. A hero can be added to a town of
// an owner that may have more heroes, unless it is the main town. A random
// town lists its alignment: as its owner's or random, or as a player's town.
void TTownPropsGeneralPage::onInit()
{
    control(IDC_TOWN_TYPE_STATIC).setText(STownPropsGeneralPageText::kTownTypeStaticStr);
    control(IDC_PLAYER_STATIC).setText(STownPropsGeneralPageText::kPlayerStaticStr);
    control(IDC_TOWN_NAME_STATIC).setText(STownPropsGeneralPageText::kTownNameStaticStr);
    control(IDC_CUSTOMIZE_CHECK).setText(STownPropsGeneralPageText::kCustomizeCheckStr);
    control(IDC_VISITING_HERO_STATIC).setText(STownPropsGeneralPageText::kVisitingHeroStaticStr);
    control(IDC_HERO_NAME_STATIC).setText(STownPropsGeneralPageText::kHeroNameStaticStr);
    control(IDC_HERO_CLASS_STATIC).setText(STownPropsGeneralPageText::kHeroClassStaticStr);
    control(IDC_ADD_HERO_BUTTON).setText(STownPropsGeneralPageText::kAddButtonStr);
    control(IDC_EDIT_HERO_BUTTON).setText(STownPropsGeneralPageText::kEditButtonStr);
    control(IDC_REMOVE_HERO_BUTTON).setText(STownPropsGeneralPageText::kRemoveButtonStr);
    control(IDC_ALIGNMENT_STATIC).setText(STownPropsGeneralPageText::kAlignmentStaticStr);
    _m_bModified = false;
    _m_bVisitingHeroModified = false;
    TTown* pNewTown = _getNewTown();
    _m_townType = TTown::s_akTypeTraits[pNewTown->getTownType()].m_pName;
    _m_bCustomName = pNewTown->getBCustomName();
    _m_customName = pNewTown->getName();
    _m_name = _m_bCustomName ? _m_customName : std::string(kUnknownStr);
    const THero* pVisitingHero = pNewTown->getPVisitingHero();
    if (pVisitingHero) {
        const TNonRandomHero* pHero = dynamic_cast<const TNonRandomHero*>(pVisitingHero);
        if (pHero) {
            _m_visitingHeroClass = pHero->getClassTraits().m_name;
            if (pHero->getBCustomName())
                _m_visitingHeroName = pHero->getName();
            else
                _m_visitingHeroName = _m_newMap.getHeroPrototype(pHero->getHeroID()).getName();
        } else {
            _m_visitingHeroClass = kRandomStr;
            _m_visitingHeroName = pVisitingHero->getBCustomName() ? pVisitingHero->getName().c_str() : kUnknownStr;
        }
    } else {
        _m_visitingHeroClass = "";
        _m_visitingHeroName = "";
    }
    Page::onInit();
    _m_playerCombo.setItemData(_m_playerCombo.add(kSelNoneStr), ePlayerNone);
    for (u32 player = 0; player < kNumPlayers; player++)
        _m_playerCombo.setItemData(_m_playerCombo.add(akPlayerTraits[player].m_pName), player);
    TPlayer owner = pNewTown->getOwner();
    i32 index;
    for (index = 0; TPlayer(_m_playerCombo.itemData(index)) != owner; index++)
        ;
    _m_playerCombo.select(index);
    _m_nameEdit.enable(_m_bCustomName);
    _m_nameEdit.setLimit(_m_newMap.getVersion() >= GAME_VERSION_AB ? i32(TTown::s_kMaxNameLen) : 12);
    _m_bNameIsSpace = _isspace(_m_customName);
    if (_m_bCustomName && _m_bNameIsSpace)
        _m_pParentSheet->onDisableOK();
    _m_addHeroButton.enable(!_m_bIsMainTown && pVisitingHero == NULL && owner != ePlayerNone
                            && _m_newMap.getAvailableHeroOwnersMask()[owner]);
    _m_editHeroButton.enable(pVisitingHero != NULL);
    _m_removeHeroButton.enable(pVisitingHero != NULL);
    if (pNewTown->getTownType() >= kNumTownTypes) {
        _m_alignmentCombo.setItemData(_m_alignmentCombo.add(STownPropsGeneralPageText::kSameAsOwnerOrRandomStr),
                                      ePlayerNone);
        for (i32 player = 0; player < kNumPlayers; player++) {
            index = _m_alignmentCombo.add(
                TFormattedStdString(STownPropsGeneralPageText::kSameAsTownFmtStr, akPlayerTraits[player].m_pName));
            _m_alignmentCombo.setItemData(index, player);
        }
        _m_alignmentCombo.select(_m_alignmentCombo.itemWith(pNewTown->getAlignment()));
        if (_m_newMap.getVersion() < GAME_VERSION_SOD) {
            _m_alignmentStatic.enable(false);
            _m_alignmentCombo.enable(false);
        }
    } else {
        _m_alignmentStatic.show(false);
        _m_alignmentCombo.show(false);
    }
}

// Store the name and, for a random town, the alignment; the owner and the
// visiting hero were changed in the map's copy as they were edited.
void TTownPropsGeneralPage::onOK()
{
    assert(!_m_bCustomName || !_m_bNameIsSpace);
    Page::onOK();
    TTown* pNewTown = _getNewTown();
    pNewTown->setBCustomName(_m_bCustomName != 0);
    pNewTown->setName(_m_customName);
    if (pNewTown->getTownType() >= kNumTownTypes)
        pNewTown->setAlignment(TPlayer(_m_alignmentCombo.selectedData(pNewTown->getAlignment())));
    _m_bModified = _m_bModified || _m_bVisitingHeroModified || pNewTown->getOwner() != _m_pOldTown->getOwner()
                   || _m_pOldTown->getBCustomName() != pNewTown->getBCustomName()
                   || pNewTown->getName() != _m_pOldTown->getName()
                   || pNewTown->getAlignment() != _m_pOldTown->getAlignment();
}

void TTownPropsGeneralPage::OnVisitingAddButton()
{
    TTown* pNewTown = _getNewTown();
    std::unique_ptr<THero> pHero = _createHero();
    if (pHero) {
        _m_bVisitingHeroModified = true;
        _m_newMap.setVisitingHero(pHero.get(), _m_bSecondLayer, _m_objectID);
        const THero* pVisitingHero = pNewTown->getPVisitingHero();
        const TNonRandomHero* pNonRandomHero = dynamic_cast<const TNonRandomHero*>(pVisitingHero);
        if (pNonRandomHero) {
            _m_visitingHeroClass = pNonRandomHero->getClassTraits().m_name;
            if (pNonRandomHero->getBCustomName())
                _m_visitingHeroName = pNonRandomHero->getName();
            else
                _m_visitingHeroName = _m_newMap.getHeroPrototype(pNonRandomHero->getHeroID()).getName();
        } else {
            _m_visitingHeroClass = kRandomStr;
            _m_visitingHeroName = pVisitingHero->getBCustomName() ? pVisitingHero->getName().c_str() : kUnknownStr;
        }
        showValues();
        _m_addHeroButton.enable(false);
        _m_editHeroButton.enable();
        _m_removeHeroButton.enable();
    }
}

// Edit the visiting hero in its own property sheet and show its name again.
void TTownPropsGeneralPage::OnVisitingEditButton()
{
    const THero* pVisitingHero = _getNewTown()->getPVisitingHero();
    const THero* pHero = dynamic_cast<const TNonRandomHero*>(pVisitingHero);
    if (pHero) {
        TNonRandomHeroPropsSheet sheet(&_m_newMap, _m_bSecondLayer, _m_objectID, false);
        sheet.run();
        if (sheet.wasModified()) {
            _m_bVisitingHeroModified = true;
            pHero = _getNewTown()->getPVisitingHero();
        }
        if (pHero->getBCustomName())
            _m_visitingHeroName = pHero->getName();
        else
            _m_visitingHeroName = _m_newMap.getHeroPrototype(pHero->getHeroID()).getName();
    } else {
        pHero = pVisitingHero;
        TRandomHeroPropsSheet sheet(&_m_newMap, _m_bSecondLayer, _m_objectID, false);
        sheet.run();
        if (sheet.wasModified()) {
            _m_bVisitingHeroModified = true;
            pHero = _getNewTown()->getPVisitingHero();
        }
        _m_visitingHeroName = pHero->getBCustomName() ? pHero->getName().c_str() : kUnknownStr;
    }
    showValues();
}

void TTownPropsGeneralPage::OnVisitingRemoveButton()
{
    _m_bVisitingHeroModified = true;
    _m_newMap.removeVisitingHero(_m_bSecondLayer, _m_objectID);
    _m_visitingHeroClass = "";
    _m_visitingHeroName = "";
    showValues();
    _m_addHeroButton.enable();
    _m_editHeroButton.enable(false);
    _m_removeHeroButton.enable(false);
}

// Keep the typed name; the sheet's OK is held off while it is blank.
void TTownPropsGeneralPage::OnChangeNameEdit()
{
    assert(_m_bCustomName);
    takeValues();
    _m_customName = _m_name;
    if (_isspace(_m_customName)) {
        if (!_m_bNameIsSpace) {
            _m_bNameIsSpace = true;
            _m_pParentSheet->onDisableOK();
        }
    } else if (_m_bNameIsSpace) {
        _m_bNameIsSpace = false;
        _m_pParentSheet->onEnableOK();
    }
}

void TTownPropsGeneralPage::OnCustomizeCheck()
{
    takeValues();
    if (_m_bCustomName) {
        _m_nameEdit.enable();
        _m_name = _m_customName;
        showValues();
        if (_m_bNameIsSpace)
            _m_pParentSheet->onDisableOK();
        _m_nameEdit.focus();
    } else {
        if (_m_bNameIsSpace)
            _m_pParentSheet->onEnableOK();
        _m_name = kUnknownStr;
        showValues();
        _m_nameEdit.enable(false);
    }
}

// Give the town its new owner. An owner that cannot have the visiting hero
// (none, or one with the most heroes) removes the hero once the user agrees;
// otherwise the old owner is selected again.
//
// Retail bug: for the new owner the town is taken off the map and put back
// (setTownOwner). That unlinks the random dwellings that are of this random
// town's type, clears the quests against its visiting hero, and the old owner
// loses the main town. The copy is changed at once, so all of it is lost, too,
// when the old owner is chosen again and OK confirms another change.
//
// Retail bug: the page takes a main town for one after it changed its owner,
// and offers no visiting hero until the sheet is opened again.
void TTownPropsGeneralPage::OnSelChangePlayerCombo()
{
    TPlayer newOwner = TPlayer(_m_playerCombo.itemData(_m_playerCombo.selected()));
    TTown* pNewTown = _getNewTown();
    if (newOwner == pNewTown->getOwner())
        return;
    if (pNewTown->getPVisitingHero()
        && (newOwner == ePlayerNone || !_m_newMap.getAvailableHeroOwnersMask()[newOwner])) {
        const char* const reason = newOwner == ePlayerNone ? kHeroesNeedOwnerStr : kPlayerHasMaxHeroesStr;
        if (dialogs::messageBox(TFormattedStdString(kContinuingWillDeleteHeroFmtStr, reason), kWarningStr,
                                dialogs::Buttons::YesNo, dialogs::Sign::Question) == IDNO) {
            i32 index;
            for (index = 0; TPlayer(_m_playerCombo.itemData(index)) != pNewTown->getOwner(); index++)
                ;
            _m_playerCombo.select(index);
            return;
        }
        OnVisitingRemoveButton();
    }
    _m_newMap.setTownOwner(newOwner, _m_bSecondLayer, _m_objectID);
#if HOMM3_FIX_BUGS
    // The old owner is back and gets the main town, settings and team again.
    if (newOwner == _m_pOldTown->getOwner()) {
        _m_newMap.setPlayers(_m_oldMap.getPlayers());
        _m_newMap.setTeamInfo(_m_oldMap.getTeamInfo());
    }
#endif
    if (newOwner != ePlayerNone && _m_newMap.getAvailableHeroOwnersMask()[newOwner]) {
        if (pNewTown->getPVisitingHero())
            _m_bVisitingHeroModified = true;
        else if (!_m_bIsMainTown)
            _m_addHeroButton.enable();
    } else
        _m_addHeroButton.enable(false);
}
