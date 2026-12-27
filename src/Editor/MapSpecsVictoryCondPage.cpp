// The special victory condition page of the map specifications sheet. The
// page has a panel per condition type in its frame and shows the chosen
// type's; the panels list the map's towns, heroes and monsters as "name at
// (x, y)", the artifacts and creatures of the map's version, or the
// resources. Each condition's panel holds a general panel with the "normal
// victory too" and "computer players too" checks the condition supports.
//
// A map of another program can have a condition whose artifact, creature or
// resource the panels do not offer. The panel then shows none, and OK keeps it
// unless the player chooses one; the original stopped responding. A condition
// whose town, hero or monster is not on the map goes with OK.
#include "Editor/common.h"

#include <stdio.h>

#include "artifact.h"
#include "Editor/Clamp.h"
#include "Editor/CreatureCombo.h"
#include "Editor/Digits.h"
#include "Editor/GameResource.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapObjectCombo.h"
#include "Editor/MapObjectName.h"
#include "Editor/MapSpecsVictoryCondPage.h"

namespace {
enum {
    kMaxCreatureQuantity = 99999,
    kMaxResourceQuantity = 9999999,
    // The arrows of a quantity go no further, as those of Windows did not.
    kMaxSpinQuantity = 0x7fff
};

// The "normal victory too" and "computer players too" checks; a
// condition shows the ones it supports.
//
//     [ ] normal victory too       removed when not shown; the
//     [ ] computer players too     computer check then moves up
class TVictoryConditionGeneralDlg : public dialogs::Dialog {
public:
    enum { IDD = IDD_VICTORY_CONDITION_GENERAL };

    TVictoryConditionGeneralDlg(bool bShowAllowNormalVictory, bool bShowAppliesToComputer);

    void setVictoryCondition(const TVictoryCondition& vc);

private:
    bool _m_bShowAllowNormalVictory;
    bool _m_bShowAppliesToComputer;

public:
    i32 _m_allowNormalVictory;
    i32 _m_appliesToComputer;

protected:
    void onInit() override;
};
}

// A panel of the victory condition page, with its general panel in its
// frame.
class TVictoryConditionDlg : public dialogs::Dialog {
public:
    // Without the general panel, for a condition that supports neither check.
    explicit TVictoryConditionDlg(i32 id) : Dialog(id) {}
    explicit TVictoryConditionDlg(const dialogs::DialogTemplate& shape) : Dialog(shape) {}
    TVictoryConditionDlg(i32 id, bool bShowAllowNormalVictory, bool bShowAppliesToComputer)
        : Dialog(id),
          _m_pGeneralDlg(new TVictoryConditionGeneralDlg(bShowAllowNormalVictory, bShowAppliesToComputer)) {}

    void onOK() override;
    virtual std::auto_ptr<TVictoryCondition> getVictoryCondition() const = 0;
    void setVictoryCondition(const TVictoryCondition& vc)
    {
        if (_m_pGeneralDlg != NULL)
            _m_pGeneralDlg->setVictoryCondition(vc);
    }

protected:
    void onInit() override;

    std::unique_ptr<TVictoryConditionGeneralDlg> _m_pGeneralDlg;
};

namespace {
// No victory condition: an empty panel.
class TNullVictoryConditionDlg : public TVictoryConditionDlg {
public:
    TNullVictoryConditionDlg() : TVictoryConditionDlg(dialogs::kEmptyPanel) {}

    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override { return std::auto_ptr<TVictoryCondition>(); }
};

// Acquiring an artifact: a combo of the version's artifacts.
class TAquireArtifactDlg : public TVictoryConditionDlg {
public:
    enum { IDD = IDD_AQUIRE_ARTIFACT };

    TAquireArtifactDlg(EGameVersion mapVersion);

    void onOK() override;
    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override;
    void setVictoryCondition(const TVCAquireArtifact& vc);

protected:
    void onInit() override;

private:
    EGameVersion _m_mapVersion;
    dialogs::Combo& _m_artifactCombo = get<dialogs::Combo>(IDC_ARTIFACT_COMBO);
    TArtifact _m_artifact = eArtifactHolyGrail;
};

// Accumulating creatures: a combo of the version's creatures and a
// quantity.
class TAccumulateCreatureDlg : public TVictoryConditionDlg {
public:
    enum { IDD = IDD_ACCUMULATE_CREATURES };

    TAccumulateCreatureDlg(EGameVersion mapVersion);

    void onOK() override;
    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override;
    void setVictoryCondition(const TVCAccumulateCreature& vc);

protected:
    void onInit() override;
    void OnKillFocusQuantityEdit();

private:
    EGameVersion _m_mapVersion;
    dialogs::Combo& _m_creatureCombo = get<dialogs::Combo>(IDC_CREATURE_COMBO);
    dialogs::Edit& _m_quantityEdit = get<dialogs::Edit>(IDC_QUANTITY_EDIT);
    dialogs::Spin& _m_quantitySpin = get<dialogs::Spin>(IDC_QUANTITY_SPIN);
    TCreatureType _m_creatureType = TCreatureType(0);
    u32 _m_quantity = 0;
};

// Accumulating a resource: a combo of the resources and a quantity.
class TAccumulateResourceDlg : public TVictoryConditionDlg {
public:
    enum { IDD = IDD_ACCUMULATE_RESOURCES };

    TAccumulateResourceDlg();

    void onOK() override;
    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override;
    void setVictoryCondition(const TVCAccumulateResource& vc);

protected:
    void onInit() override;
    void OnKillFocusQuantityEdit();

private:
    dialogs::Combo& _m_resourceCombo = get<dialogs::Combo>(IDC_RESOURCE_COMBO);
    dialogs::Edit& _m_quantityEdit = get<dialogs::Edit>(IDC_QUANTITY_EDIT);
    dialogs::Spin& _m_quantitySpin = get<dialogs::Spin>(IDC_QUANTITY_SPIN);
    TGameResourceType _m_resourceType = eResourceGold;
    u32 _m_quantity = 0;
};

// Upgrading a town: a combo of the map's towns and the hall and castle
// levels.
class TUpgradeTownDlg : public TVictoryConditionDlg {
public:
    enum { IDD = IDD_UPGRADE_TOWN };

    TUpgradeTownDlg(const TGameMap& gameMap, const std::vector<TMapObjectRef>& townsOnMap);

    void onOK() override;
    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override;
    void setVictoryCondition(const TVCUpgradeTown& vc);

protected:
    void onInit() override;

private:
    const TGameMap& _m_map;
    const std::vector<TMapObjectRef>& _m_aTownsOnMap;
    dialogs::Combo& _m_townCombo = get<dialogs::Combo>(IDC_TOWN_COMBO);
    TMapObjectRef _m_townRef;
    i32 _m_hallLevel;
    i32 _m_castleLevel;
};

// Building the grail structure: in any town, or one of the map's.
class TBuildHolyGrailStructDlg : public TVictoryConditionDlg {
public:
    enum { IDD = IDD_BUILD_GRAIL };

    TBuildHolyGrailStructDlg(const TGameMap& gameMap, const std::vector<TMapObjectRef>& townsOnMap)
        : TVictoryConditionDlg(IDD), _m_map(gameMap), _m_aTownsOnMap(townsOnMap) {}

    void onOK() override;
    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override;
    void setVictoryCondition(const TVCBuildHolyGrailStruct& vc);

protected:
    void onInit() override;

private:
    const TGameMap& _m_map;
    const std::vector<TMapObjectRef>& _m_aTownsOnMap;
    dialogs::Combo& _m_townCombo = get<dialogs::Combo>(IDC_TOWN_COMBO);
    TMapObjectRef _m_townRef;
};

// Defeating a hero: a combo of the map's heroes, those in towns included.
class TDefeatHeroDlg : public TVictoryConditionDlg {
public:
    enum { IDD = IDD_DEFEAT_HERO };

    TDefeatHeroDlg(const TGameMap& gameMap, const std::vector<TMapObjectRef>& heroesOnMap)
        : TVictoryConditionDlg(IDD), _m_map(gameMap), _m_aHeroesOnMap(heroesOnMap) {}

    void onOK() override;
    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override;
    void setVictoryCondition(const TVCDefeatHero& vc);

protected:
    void onInit() override;

private:
    const TGameMap& _m_map;
    const std::vector<TMapObjectRef>& _m_aHeroesOnMap;
    dialogs::Combo& _m_heroCombo = get<dialogs::Combo>(IDC_HERO_COMBO);
    TMapObjectRef _m_heroRef;
};

// Capturing a town: a combo of the map's towns.
class TCaptureTownDlg : public TVictoryConditionDlg {
public:
    enum { IDD = IDD_CAPTURE_TOWN };

    TCaptureTownDlg(const TGameMap& gameMap, const std::vector<TMapObjectRef>& townsOnMap)
        : TVictoryConditionDlg(IDD, true, true), _m_map(gameMap), _m_aTownsOnMap(townsOnMap) {}

    void onOK() override;
    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override;
    void setVictoryCondition(const TVCCaptureTown& vc);

protected:
    void onInit() override;

private:
    const TGameMap& _m_map;
    const std::vector<TMapObjectRef>& _m_aTownsOnMap;
    dialogs::Combo& _m_townCombo = get<dialogs::Combo>(IDC_TOWN_COMBO);
    TMapObjectRef _m_townRef;
};

// Defeating a monster: a combo of the map's monsters.
class TDefeatMonsterDlg : public TVictoryConditionDlg {
public:
    enum { IDD = IDD_DEFEAT_MONSTER };

    TDefeatMonsterDlg(const TGameMap& gameMap, const std::vector<TMapObjectRef>& monstersOnMap)
        : TVictoryConditionDlg(IDD, true, false), _m_map(gameMap), _m_aMonstersOnMap(monstersOnMap) {}

    void onOK() override;
    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override;
    void setVictoryCondition(const TVCDefeatMonster& vc);

protected:
    void onInit() override;

private:
    const TGameMap& _m_map;
    const std::vector<TMapObjectRef>& _m_aMonstersOnMap;
    dialogs::Combo& _m_monsterCombo = get<dialogs::Combo>(IDC_MONSTER_COMBO);
    TMapObjectRef _m_monsterRef;
};

// Flagging all creature generators: the general checks only.
class TFlagAllCreatureGeneratorsDlg : public TVictoryConditionDlg {
public:
    enum { IDD = IDD_FLAG_ALL };

    TFlagAllCreatureGeneratorsDlg() : TVictoryConditionDlg(IDD, true, true) {}

    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override;
};

// Flagging all mines: the general checks only.
class TFlagAllMinesDlg : public TVictoryConditionDlg {
public:
    enum { IDD = IDD_FLAG_ALL };

    TFlagAllMinesDlg() : TVictoryConditionDlg(IDD, true, true) {}

    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override;
};

// Transporting an artifact to a town: combos of the version's artifacts
// and of the map's towns.
class TTransportArtifactDlg : public TVictoryConditionDlg {
public:
    enum { IDD = IDD_TRANSPORT_ARTIFACT };

    TTransportArtifactDlg(const TGameMap& gameMap, const std::vector<TMapObjectRef>& townsOnMap, EGameVersion mapVersion);

    void onOK() override;
    std::auto_ptr<TVictoryCondition> getVictoryCondition() const override;
    void setVictoryCondition(const TVCTransportArtifact& vc);

protected:
    void onInit() override;

private:
    const TGameMap& _m_map;
    const std::vector<TMapObjectRef>& _m_aTownsOnMap;
    EGameVersion _m_mapVersion;
    dialogs::Combo& _m_artifactCombo = get<dialogs::Combo>(IDC_ARTIFACT_COMBO);
    dialogs::Combo& _m_townCombo = get<dialogs::Combo>(IDC_TOWN_COMBO);
    TArtifact _m_artifact = eArtifactHolyGrail;
    TMapObjectRef _m_townRef;
};

// List the grail, then the version's artifacts that are enabled and not
// special, and select the grail.
void fillArtifactCombo(dialogs::Combo& combo, EGameVersion mapVersion)
{
    i32 index = combo.add(akArtifactTraits[eArtifactHolyGrail].m_name);
    combo.setItemData(index, eArtifactHolyGrail);
    i32 numArtifacts = mapVersion >= GAME_VERSION_SOD ? kNumArtifacts
                       : (mapVersion >= GAME_VERSION_AB ? kNumABArtifacts : kNumRoEArtifacts);
    for (i32 artifact = 0; artifact < numArtifacts; artifact++) {
        if (!akArtifactTraits[artifact].m_disabled && !(akArtifactTraits[artifact].m_class & ArtifactClassSpecial)) {
            index = combo.add(akArtifactTraits[artifact].m_name);
            combo.setItemData(index, artifact);
        }
    }
    combo.select(combo.itemWith(eArtifactHolyGrail));
}

TVictoryConditionGeneralDlg::TVictoryConditionGeneralDlg(bool bShowAllowNormalVictory, bool bShowAppliesToComputer)
    : Dialog(TVictoryConditionGeneralDlg::IDD),
      _m_bShowAllowNormalVictory(bShowAllowNormalVictory),
      _m_bShowAppliesToComputer(bShowAppliesToComputer),
      _m_allowNormalVictory(0),
      _m_appliesToComputer(0)
{
    if (_m_bShowAllowNormalVictory)
        bindCheck(IDC_ALLOW_NORMAL_VICTORY_CHECK, _m_allowNormalVictory);
    if (_m_bShowAppliesToComputer)
        bindCheck(IDC_APPLIES_TO_COMPUTER_CHECK, _m_appliesToComputer);
}

void TVictoryConditionGeneralDlg::setVictoryCondition(const TVictoryCondition& vc)
{
    _m_allowNormalVictory = vc.getBAllowNormalVictory();
    _m_appliesToComputer = vc.getBAppliesToComputer();
    showValues();
}

// Remove the checks the condition does not support. Without the normal
// victory check, the computer check takes its place.
void TVictoryConditionGeneralDlg::onInit()
{
    dialogs::Control& allowNormalVictoryCheck = control(IDC_ALLOW_NORMAL_VICTORY_CHECK);
    dialogs::Control& appliesToComputerCheck = control(IDC_APPLIES_TO_COMPUTER_CHECK);
    allowNormalVictoryCheck.setText(SMapSpecsVictoryCondPageText::kNormalVictoryCheckStr);
    appliesToComputerCheck.setText(SMapSpecsVictoryCondPageText::kComputerAlsoCheckStr);
    Dialog::onInit();
    if (!_m_bShowAllowNormalVictory) {
        const dialogs::Rect& place = allowNormalVictoryCheck.rect();
        const dialogs::Rect& size = appliesToComputerCheck.rect();
        appliesToComputerCheck.setRect({ place.x, place.y, size.width, size.height });
        allowNormalVictoryCheck.remove();
    }
    if (!_m_bShowAppliesToComputer)
        appliesToComputerCheck.remove();
}
}

void TVictoryConditionDlg::onOK()
{
    if (_m_pGeneralDlg != NULL)
        _m_pGeneralDlg->onOK();
    Dialog::onOK();
}

// Fit the general panel into the frame and remove the frame.
void TVictoryConditionDlg::onInit()
{
    Dialog::onInit();
    if (_m_pGeneralDlg != NULL) {
        dialogs::Control& frame = control(IDC_FRAME);
        _m_pGeneralDlg->create(*this);
        _m_pGeneralDlg->placeAt(frame);
        _m_pGeneralDlg->setRect(frame.rect());
        _m_pGeneralDlg->show();
        frame.remove();
    }
}

TAquireArtifactDlg::TAquireArtifactDlg(EGameVersion mapVersion)
    : TVictoryConditionDlg(IDD, false, true), _m_mapVersion(mapVersion)
{
}

void TAquireArtifactDlg::setVictoryCondition(const TVCAquireArtifact& vc)
{
    TVictoryConditionDlg::setVictoryCondition(vc);
    _m_artifact = vc.getArtifact();
    _m_artifactCombo.select(_m_artifactCombo.itemWith(_m_artifact));
}

std::auto_ptr<TVictoryCondition> TAquireArtifactDlg::getVictoryCondition() const
{
    return std::auto_ptr<TVictoryCondition>(
        new TVCAquireArtifact(_m_pGeneralDlg->_m_appliesToComputer != 0, _m_artifact));
}

void TAquireArtifactDlg::onInit()
{
    control(IDC_ARTIFACT_STATIC).setText(SMapSpecsVictoryCondPageText::kArtifactStaticStr);
    TVictoryConditionDlg::onInit();
    fillArtifactCombo(_m_artifactCombo, _m_mapVersion);
}

void TAquireArtifactDlg::onOK()
{
    TVictoryConditionDlg::onOK();
    if (_m_artifactCombo.selected() != -1)
        _m_artifact = TArtifact(_m_artifactCombo.itemData(_m_artifactCombo.selected()));
}

TAccumulateCreatureDlg::TAccumulateCreatureDlg(EGameVersion mapVersion)
    : TVictoryConditionDlg(IDD, true, true), _m_mapVersion(mapVersion)
{
    onFocusLost(IDC_QUANTITY_EDIT, &TAccumulateCreatureDlg::OnKillFocusQuantityEdit);
}

void TAccumulateCreatureDlg::setVictoryCondition(const TVCAccumulateCreature& vc)
{
    TVictoryConditionDlg::setVictoryCondition(vc);
    _m_creatureType = vc.getCreatureType();
    _m_creatureCombo.select(_m_creatureCombo.itemWith(_m_creatureType));
    _m_quantityEdit.setText(to_string(vc.getQuantity()));
}

std::auto_ptr<TVictoryCondition> TAccumulateCreatureDlg::getVictoryCondition() const
{
    return std::auto_ptr<TVictoryCondition>(
        new TVCAccumulateCreature(_m_pGeneralDlg->_m_allowNormalVictory != 0,
                                  _m_pGeneralDlg->_m_appliesToComputer != 0, _m_creatureType, _m_quantity));
}

// List the version's creatures that have a level, in the lists' order, and
// select creature 0; the quantity starts at 1.
void TAccumulateCreatureDlg::onInit()
{
    control(IDC_CREATURE_TYPE_STATIC).setText(SMapSpecsVictoryCondPageText::kCreatureTypeStaticStr);
    control(IDC_QUANTITY_STATIC).setText(SMapSpecsVictoryCondPageText::kQuantityStaticStr);
    TVictoryConditionDlg::onInit();
    u32 numCreatures = _m_mapVersion >= GAME_VERSION_AB ? kNumCreatureTypes : kNumRoECreatureTypes;
    for (u32 creature = 0; creature < numCreatures; creature++) {
        if (akCreatureTypeTraits[creature].level >= 0)
            insertCreature(_m_creatureCombo, TCreatureType(creature));
    }
    _m_creatureCombo.select(_m_creatureCombo.itemWith(0));
    _m_quantityEdit.setText("1");
    _m_quantityEdit.setLimit(TDigits<kMaxCreatureQuantity>::getDigits());
    _m_quantitySpin.setRange(1, kMaxSpinQuantity);
}

// Take the creature and its quantity, clamped to 1..99999.
void TAccumulateCreatureDlg::onOK()
{
    TVictoryConditionDlg::onOK();
    if (_m_creatureCombo.selected() != -1)
        _m_creatureType = TCreatureType(_m_creatureCombo.itemData(_m_creatureCombo.selected()));
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    _m_quantity = ::clamp<i32>(1, quantity, kMaxCreatureQuantity);
}

// Clamp the typed quantity when the edit loses the focus.
void TAccumulateCreatureDlg::OnKillFocusQuantityEdit()
{
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    if (quantity < 1 || quantity > kMaxCreatureQuantity) {
        quantity = ::clamp<i32>(1, quantity, kMaxCreatureQuantity);
        _m_quantityEdit.setText(to_string(quantity));
    }
}

TAccumulateResourceDlg::TAccumulateResourceDlg() : TVictoryConditionDlg(IDD, true, true)
{
    onFocusLost(IDC_QUANTITY_EDIT, &TAccumulateResourceDlg::OnKillFocusQuantityEdit);
}

void TAccumulateResourceDlg::setVictoryCondition(const TVCAccumulateResource& vc)
{
    TVictoryConditionDlg::setVictoryCondition(vc);
    _m_resourceType = vc.getResourceType();
    _m_resourceCombo.select(_m_resourceCombo.itemWith(_m_resourceType));
    _m_quantityEdit.setText(to_string(vc.getQuantity()));
}

std::auto_ptr<TVictoryCondition> TAccumulateResourceDlg::getVictoryCondition() const
{
    return std::auto_ptr<TVictoryCondition>(
        new TVCAccumulateResource(_m_pGeneralDlg->_m_allowNormalVictory != 0,
                                  _m_pGeneralDlg->_m_appliesToComputer != 0, _m_resourceType, _m_quantity));
}

// List the resources and select gold; the quantity starts at 1.
void TAccumulateResourceDlg::onInit()
{
    control(IDC_RESOURCE_TYPE_STATIC).setText(SMapSpecsVictoryCondPageText::kResourceTypeStaticStr);
    control(IDC_QUANTITY_STATIC).setText(SMapSpecsVictoryCondPageText::kQuantityStaticStr);
    TVictoryConditionDlg::onInit();
    for (u32 resourceType = 0; resourceType < kNumGameResourceTypes; resourceType++) {
        i32 index = _m_resourceCombo.add(akGameResourceTypeTraits[resourceType].m_name);
        _m_resourceCombo.setItemData(index, resourceType);
    }
    _m_resourceCombo.select(_m_resourceCombo.itemWith(eResourceGold));
    _m_quantityEdit.setText("1");
    _m_quantityEdit.setLimit(TDigits<kMaxResourceQuantity>::getDigits());
    _m_quantitySpin.setRange(1, kMaxSpinQuantity);
}

// Take the resource and its quantity, clamped to 1..9999999.
void TAccumulateResourceDlg::onOK()
{
    TVictoryConditionDlg::onOK();
    if (_m_resourceCombo.selected() != -1)
        _m_resourceType = TGameResourceType(_m_resourceCombo.itemData(_m_resourceCombo.selected()));
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    _m_quantity = ::clamp<i32>(1, quantity, kMaxResourceQuantity);
}

void TAccumulateResourceDlg::OnKillFocusQuantityEdit()
{
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    if (quantity < 1 || quantity > kMaxResourceQuantity) {
        quantity = ::clamp<i32>(1, quantity, kMaxResourceQuantity);
        _m_quantityEdit.setText(to_string(quantity));
    }
}

TUpgradeTownDlg::TUpgradeTownDlg(const TGameMap& gameMap, const std::vector<TMapObjectRef>& townsOnMap)
    : TVictoryConditionDlg(IDD, true, false),
      _m_map(gameMap),
      _m_aTownsOnMap(townsOnMap),
      _m_hallLevel(VICTORY_HALL_TOWN),
      _m_castleLevel(VICTORY_CASTLE_FORT)
{
    bindRadio(IDC_TOWN_HALL_RADIO, _m_hallLevel);
    bindRadio(IDC_FORT_RADIO, _m_castleLevel);
}

void TUpgradeTownDlg::setVictoryCondition(const TVCUpgradeTown& vc)
{
    TVictoryConditionDlg::setVictoryCondition(vc);
    selectObject(_m_townCombo, _m_aTownsOnMap, vc.getTownRef());
    _m_hallLevel = vc.getHallLevel();
    _m_castleLevel = vc.getCastleLevel();
    showValues();
}

std::auto_ptr<TVictoryCondition> TUpgradeTownDlg::getVictoryCondition() const
{
    return std::auto_ptr<TVictoryCondition>(
        new TVCUpgradeTown(_m_pGeneralDlg->_m_allowNormalVictory != 0, _m_townRef,
                           TVCUpgradeTown::THallLevel(_m_hallLevel), TVCUpgradeTown::TCastleLevel(_m_castleLevel)));
}

void TUpgradeTownDlg::onInit()
{
    control(IDC_TOWN_STATIC).setText(SMapSpecsVictoryCondPageText::kTownStaticStr);
    control(IDC_HALL_LEVEL_STATIC).setText(SMapSpecsVictoryCondPageText::kHallLevelStaticStr);
    control(IDC_TOWN_HALL_RADIO).setText(SMapSpecsVictoryCondPageText::kTownHallRadioStr);
    control(IDC_CITY_HALL_RADIO).setText(SMapSpecsVictoryCondPageText::kCityHallRadioStr);
    control(IDC_CAPITOL_RADIO).setText(SMapSpecsVictoryCondPageText::kCapitolHallRadioStr);
    control(IDC_CASTLE_LEVEL_STATIC).setText(SMapSpecsVictoryCondPageText::kCastleLevelStaticStr);
    control(IDC_FORT_RADIO).setText(SMapSpecsVictoryCondPageText::kFortCastleRadioStr);
    control(IDC_CITADEL_RADIO).setText(SMapSpecsVictoryCondPageText::kCitadelCastleRadioStr);
    control(IDC_CASTLE_RADIO).setText(SMapSpecsVictoryCondPageText::kCastleCastleRadioStr);
    TVictoryConditionDlg::onInit();
    fillObjectCombo(_m_townCombo, _m_map, _m_aTownsOnMap, createTownStr);
    _m_townCombo.select(0);
}

void TUpgradeTownDlg::onOK()
{
    TVictoryConditionDlg::onOK();
    _m_townRef = getSelectedObject(_m_townCombo, _m_aTownsOnMap);
}

// Select the condition's town. No town has the place after the last one, as
// "any town" has.
void TBuildHolyGrailStructDlg::setVictoryCondition(const TVCBuildHolyGrailStruct& vc)
{
    TVictoryConditionDlg::setVictoryCondition(vc);
    selectObject(_m_townCombo, _m_aTownsOnMap, vc.getTownRef());
}

std::auto_ptr<TVictoryCondition> TBuildHolyGrailStructDlg::getVictoryCondition() const
{
    return std::auto_ptr<TVictoryCondition>(new TVCBuildHolyGrailStruct(_m_townRef));
}

// List "any town" first, its item data one past the town list, then the
// map's towns, and select "any town".
void TBuildHolyGrailStructDlg::onInit()
{
    control(IDC_TOWN_STATIC).setText(SMapSpecsVictoryCondPageText::kTownStaticStr);
    TVictoryConditionDlg::onInit();
    if (_m_aTownsOnMap.size() > 0) {
        i32 index = _m_townCombo.add(kAnyTownStr);
        _m_townCombo.setItemData(index, _m_aTownsOnMap.size());
        fillObjectCombo(_m_townCombo, _m_map, _m_aTownsOnMap, createTownStr);
        _m_townCombo.select(index);
    }
}

void TBuildHolyGrailStructDlg::onOK()
{
    TVictoryConditionDlg::onOK();
    _m_townRef = getSelectedObject(_m_townCombo, _m_aTownsOnMap);
}

void TDefeatHeroDlg::setVictoryCondition(const TVCDefeatHero& vc)
{
    TVictoryConditionDlg::setVictoryCondition(vc);
    selectObject(_m_heroCombo, _m_aHeroesOnMap, vc.getHeroRef());
}

std::auto_ptr<TVictoryCondition> TDefeatHeroDlg::getVictoryCondition() const
{
    return std::auto_ptr<TVictoryCondition>(new TVCDefeatHero(_m_heroRef));
}

void TDefeatHeroDlg::onInit()
{
    control(IDC_HERO_STATIC).setText(SMapSpecsVictoryCondPageText::kHeroStaticStr);
    TVictoryConditionDlg::onInit();
    fillObjectCombo(_m_heroCombo, _m_map, _m_aHeroesOnMap, createHeroStr);
    _m_heroCombo.select(0);
}

void TDefeatHeroDlg::onOK()
{
    TVictoryConditionDlg::onOK();
    _m_heroRef = getSelectedObject(_m_heroCombo, _m_aHeroesOnMap);
}

void TCaptureTownDlg::setVictoryCondition(const TVCCaptureTown& vc)
{
    TVictoryConditionDlg::setVictoryCondition(vc);
    selectObject(_m_townCombo, _m_aTownsOnMap, vc.getTownRef());
}

std::auto_ptr<TVictoryCondition> TCaptureTownDlg::getVictoryCondition() const
{
    return std::auto_ptr<TVictoryCondition>(
        new TVCCaptureTown(_m_pGeneralDlg->_m_allowNormalVictory != 0, _m_pGeneralDlg->_m_appliesToComputer != 0,
                           _m_townRef));
}

void TCaptureTownDlg::onInit()
{
    control(IDC_TOWN_STATIC).setText(SMapSpecsVictoryCondPageText::kTownStaticStr);
    TVictoryConditionDlg::onInit();
    fillObjectCombo(_m_townCombo, _m_map, _m_aTownsOnMap, createTownStr);
    _m_townCombo.select(0);
}

void TCaptureTownDlg::onOK()
{
    TVictoryConditionDlg::onOK();
    _m_townRef = getSelectedObject(_m_townCombo, _m_aTownsOnMap);
}

void TDefeatMonsterDlg::setVictoryCondition(const TVCDefeatMonster& vc)
{
    TVictoryConditionDlg::setVictoryCondition(vc);
    selectObject(_m_monsterCombo, _m_aMonstersOnMap, vc.getMonsterRef());
}

std::auto_ptr<TVictoryCondition> TDefeatMonsterDlg::getVictoryCondition() const
{
    return std::auto_ptr<TVictoryCondition>(
        new TVCDefeatMonster(_m_pGeneralDlg->_m_allowNormalVictory != 0, _m_monsterRef));
}

void TDefeatMonsterDlg::onInit()
{
    control(IDC_MONSTER_STATIC).setText(SMapSpecsVictoryCondPageText::kMonsterStaticStr);
    TVictoryConditionDlg::onInit();
    fillObjectCombo(_m_monsterCombo, _m_map, _m_aMonstersOnMap, createMonsterStr);
    _m_monsterCombo.select(0);
}

void TDefeatMonsterDlg::onOK()
{
    TVictoryConditionDlg::onOK();
    _m_monsterRef = getSelectedObject(_m_monsterCombo, _m_aMonstersOnMap);
}

std::auto_ptr<TVictoryCondition> TFlagAllCreatureGeneratorsDlg::getVictoryCondition() const
{
    return std::auto_ptr<TVictoryCondition>(new TVCFlagAllCreatureGenerators(
        _m_pGeneralDlg->_m_allowNormalVictory != 0, _m_pGeneralDlg->_m_appliesToComputer != 0));
}

std::auto_ptr<TVictoryCondition> TFlagAllMinesDlg::getVictoryCondition() const
{
    return std::auto_ptr<TVictoryCondition>(
        new TVCFlagAllMines(_m_pGeneralDlg->_m_allowNormalVictory != 0, _m_pGeneralDlg->_m_appliesToComputer != 0));
}

TTransportArtifactDlg::TTransportArtifactDlg(const TGameMap& gameMap, const std::vector<TMapObjectRef>& townsOnMap,
                                             EGameVersion mapVersion)
    : TVictoryConditionDlg(IDD, false, true), _m_map(gameMap), _m_aTownsOnMap(townsOnMap), _m_mapVersion(mapVersion)
{
}

void TTransportArtifactDlg::setVictoryCondition(const TVCTransportArtifact& vc)
{
    TVictoryConditionDlg::setVictoryCondition(vc);
    _m_artifact = vc.getArtifact();
    _m_artifactCombo.select(_m_artifactCombo.itemWith(_m_artifact));
    selectObject(_m_townCombo, _m_aTownsOnMap, vc.getTownRef());
}

std::auto_ptr<TVictoryCondition> TTransportArtifactDlg::getVictoryCondition() const
{
    return std::auto_ptr<TVictoryCondition>(
        new TVCTransportArtifact(_m_pGeneralDlg->_m_appliesToComputer != 0, _m_artifact, _m_townRef));
}

// Both combos stay empty on a map without towns.
void TTransportArtifactDlg::onInit()
{
    control(IDC_ARTIFACT_STATIC).setText(SMapSpecsVictoryCondPageText::kArtifactStaticStr);
    control(IDC_DESTINATION_STATIC).setText(SMapSpecsVictoryCondPageText::kDestinationStaticStr);
    TVictoryConditionDlg::onInit();
    if (_m_aTownsOnMap.size() > 0) {
        fillArtifactCombo(_m_artifactCombo, _m_mapVersion);
        fillObjectCombo(_m_townCombo, _m_map, _m_aTownsOnMap, createTownStr);
        _m_townCombo.select(0);
    }
}

void TTransportArtifactDlg::onOK()
{
    TVictoryConditionDlg::onOK();
    if (_m_artifactCombo.selected() != -1)
        _m_artifact = TArtifact(_m_artifactCombo.itemData(_m_artifactCombo.selected()));
    _m_townRef = getSelectedObject(_m_townCombo, _m_aTownsOnMap);
}

// The page's panels, one per condition type.
struct TMapSpecsVictoryCondPage::_TDialogs {
    _TDialogs(const TGameMap& gameMap, const std::vector<TMapObjectRef>& townsOnMap,
              const std::vector<TMapObjectRef>& heroesOnMap, const std::vector<TMapObjectRef>& monstersOnMap)
        : m_aquireArtifactDlg(gameMap.getVersion()),
          m_accumulateCreatureDlg(gameMap.getVersion()),
          m_upgradeTownDlg(gameMap, townsOnMap),
          m_buildHolyGrailStructDlg(gameMap, townsOnMap),
          m_defeatHeroDlg(gameMap, heroesOnMap),
          m_captureTownDlg(gameMap, townsOnMap),
          m_defeatMonsterDlg(gameMap, monstersOnMap),
          m_transportArtifactDlg(gameMap, townsOnMap, gameMap.getVersion()) {}

    TNullVictoryConditionDlg m_nullDlg;
    TAquireArtifactDlg m_aquireArtifactDlg;
    TAccumulateCreatureDlg m_accumulateCreatureDlg;
    TAccumulateResourceDlg m_accumulateResourceDlg;
    TUpgradeTownDlg m_upgradeTownDlg;
    TBuildHolyGrailStructDlg m_buildHolyGrailStructDlg;
    TDefeatHeroDlg m_defeatHeroDlg;
    TCaptureTownDlg m_captureTownDlg;
    TDefeatMonsterDlg m_defeatMonsterDlg;
    TFlagAllCreatureGeneratorsDlg m_flagAllCreatureGeneratorsDlg;
    TFlagAllMinesDlg m_flagAllMinesDlg;
    TTransportArtifactDlg m_transportArtifactDlg;
};

TMapSpecsVictoryCondPage::TMapSpecsVictoryCondPage(const TGameMap& oldMap, TGameMap& newMap,
                                                   const std::vector<TMapObjectRef>& townsOnMap,
                                                   const std::vector<TMapObjectRef>& heroesOnMap,
                                                   const std::vector<TMapObjectRef>& monstersOnMap)
    : Page(TMapSpecsVictoryCondPage::IDD),
      _m_victoryConditionType(eVCNone + 1),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bTownsOnMap(townsOnMap.size() > 0),
      _m_bHeroesOnMap(heroesOnMap.size() > 0),
      _m_bMonstersOnMap(monstersOnMap.size() > 0),
      _m_bModified(false),
      _m_pDialogs(new _TDialogs(newMap, townsOnMap, heroesOnMap, monstersOnMap))
{
    setText(kSpecialVictoryConditionPageCaptionStr);
    // Radio buttons and panels share an index. The first button
    // selects "none", stored as -1 on the map.
    //
    //                  none   artifact   creatures
    //   map condition    -1       0          1
    //   radio / panel     0       1          2
    _m_apDialog[eVCNone + 1] = &_m_pDialogs->m_nullDlg;
    _m_apDialog[eVCAquireArtifact + 1] = &_m_pDialogs->m_aquireArtifactDlg;
    _m_apDialog[eVCAccumulateCreature + 1] = &_m_pDialogs->m_accumulateCreatureDlg;
    _m_apDialog[eVCAccumulateResource + 1] = &_m_pDialogs->m_accumulateResourceDlg;
    _m_apDialog[eVCUpgradeTown + 1] = &_m_pDialogs->m_upgradeTownDlg;
    _m_apDialog[eVCBuildHolyGrailStruct + 1] = &_m_pDialogs->m_buildHolyGrailStructDlg;
    _m_apDialog[eVCDefeatHero + 1] = &_m_pDialogs->m_defeatHeroDlg;
    _m_apDialog[eVCCaptureTown + 1] = &_m_pDialogs->m_captureTownDlg;
    _m_apDialog[eVCDefeatMonster + 1] = &_m_pDialogs->m_defeatMonsterDlg;
    _m_apDialog[eVCFlagAllCreatureGenerators + 1] = &_m_pDialogs->m_flagAllCreatureGeneratorsDlg;
    _m_apDialog[eVCFlagAllMines + 1] = &_m_pDialogs->m_flagAllMinesDlg;
    _m_apDialog[eVCTransportArtifact + 1] = &_m_pDialogs->m_transportArtifactDlg;
    bindRadio(IDC_NONE_RADIO, _m_victoryConditionType);
    for (dialogs::Button* pRadio : get<dialogs::Button>(IDC_NONE_RADIO).group())
        onClick(pRadio->id(), &TMapSpecsVictoryCondPage::OnVictoryConditionRadio);
}

TMapSpecsVictoryCondPage::~TMapSpecsVictoryCondPage() = default;

void TMapSpecsVictoryCondPage::_setVictoryConditionType(i32 victoryConditionType)
{
    _m_apDialog[_m_victoryConditionType]->show(false);
    _m_victoryConditionType = victoryConditionType;
    showValues();
    _m_apDialog[_m_victoryConditionType]->show();
}

void TMapSpecsVictoryCondPage::visit(const TVCAquireArtifact& vc)
{
    _setVictoryConditionType(eVCAquireArtifact + 1);
    _m_pDialogs->m_aquireArtifactDlg.setVictoryCondition(vc);
}

void TMapSpecsVictoryCondPage::visit(const TVCAccumulateCreature& vc)
{
    _setVictoryConditionType(eVCAccumulateCreature + 1);
    _m_pDialogs->m_accumulateCreatureDlg.setVictoryCondition(vc);
}

void TMapSpecsVictoryCondPage::visit(const TVCAccumulateResource& vc)
{
    _setVictoryConditionType(eVCAccumulateResource + 1);
    _m_pDialogs->m_accumulateResourceDlg.setVictoryCondition(vc);
}

void TMapSpecsVictoryCondPage::visit(const TVCUpgradeTown& vc)
{
    _setVictoryConditionType(eVCUpgradeTown + 1);
    _m_pDialogs->m_upgradeTownDlg.setVictoryCondition(vc);
}

void TMapSpecsVictoryCondPage::visit(const TVCBuildHolyGrailStruct& vc)
{
    _setVictoryConditionType(eVCBuildHolyGrailStruct + 1);
    _m_pDialogs->m_buildHolyGrailStructDlg.setVictoryCondition(vc);
}

void TMapSpecsVictoryCondPage::visit(const TVCDefeatHero& vc)
{
    _setVictoryConditionType(eVCDefeatHero + 1);
    _m_pDialogs->m_defeatHeroDlg.setVictoryCondition(vc);
}

void TMapSpecsVictoryCondPage::visit(const TVCCaptureTown& vc)
{
    _setVictoryConditionType(eVCCaptureTown + 1);
    _m_pDialogs->m_captureTownDlg.setVictoryCondition(vc);
}

void TMapSpecsVictoryCondPage::visit(const TVCDefeatMonster& vc)
{
    _setVictoryConditionType(eVCDefeatMonster + 1);
    _m_pDialogs->m_defeatMonsterDlg.setVictoryCondition(vc);
}

void TMapSpecsVictoryCondPage::visit(const TVCFlagAllCreatureGenerators& vc)
{
    _setVictoryConditionType(eVCFlagAllCreatureGenerators + 1);
    _m_pDialogs->m_flagAllCreatureGeneratorsDlg.setVictoryCondition(vc);
}

void TMapSpecsVictoryCondPage::visit(const TVCFlagAllMines& vc)
{
    _setVictoryConditionType(eVCFlagAllMines + 1);
    _m_pDialogs->m_flagAllMinesDlg.setVictoryCondition(vc);
}

void TMapSpecsVictoryCondPage::visit(const TVCTransportArtifact& vc)
{
    _setVictoryConditionType(eVCTransportArtifact + 1);
    _m_pDialogs->m_transportArtifactDlg.setVictoryCondition(vc);
}

// Name the controls, disable the conditions the map has no towns, heroes or
// monsters for, then put every panel where the frame is, in the order of the
// types, and remove the frame. The map's condition, if any, selects its type
// and fills its panel.
void TMapSpecsVictoryCondPage::onInit()
{
    control(IDC_SELECT_VICTORY_CONDITION_STATIC).setText(SMapSpecsVictoryCondPageText::kSelectVictoryConditionStaticStr);
    control(IDC_NONE_RADIO).setText(SMapSpecsVictoryCondPageText::kNoneRadioStr);
    control(IDC_AQUIRE_ARTIFACT_RADIO).setText(SMapSpecsVictoryCondPageText::kAquireArtifactRadioStr);
    control(IDC_ACCUMULATE_CREATURES_RADIO).setText(SMapSpecsVictoryCondPageText::kAccumCreaturesRadioStr);
    control(IDC_ACCUMULATE_RESOURCES_RADIO).setText(SMapSpecsVictoryCondPageText::kAccumResourcesRadioStr);
    control(IDC_UPGRADE_TOWN_RADIO).setText(SMapSpecsVictoryCondPageText::kUpgradeTownRadioStr);
    control(IDC_BUILD_GRAIL_RADIO).setText(SMapSpecsVictoryCondPageText::kBuildGrailRadioStr);
    control(IDC_DEFEAT_HERO_RADIO).setText(SMapSpecsVictoryCondPageText::kDefeatHeroRadioStr);
    control(IDC_CAPTURE_TOWN_RADIO).setText(SMapSpecsVictoryCondPageText::kCaptureTownRadioStr);
    control(IDC_DEFEAT_MONSTER_RADIO).setText(SMapSpecsVictoryCondPageText::kDefeatMonsterRadioStr);
    control(IDC_FLAG_GENERATORS_RADIO).setText(SMapSpecsVictoryCondPageText::kFlagGeneratorsRadioStr);
    control(IDC_FLAG_MINES_RADIO).setText(SMapSpecsVictoryCondPageText::kFlagMinesRadioStr);
    control(IDC_TRANSPORT_ARTIFACT_RADIO).setText(SMapSpecsVictoryCondPageText::kTransportArtifactRadioStr);
    _m_bModified = false;
    _m_victoryConditionType = eVCNone + 1;
    Page::onInit();
    if (!_m_bTownsOnMap) {
        control(IDC_UPGRADE_TOWN_RADIO).enable(false);
        control(IDC_BUILD_GRAIL_RADIO).enable(false);
        control(IDC_CAPTURE_TOWN_RADIO).enable(false);
        control(IDC_TRANSPORT_ARTIFACT_RADIO).enable(false);
    }
    if (!_m_bHeroesOnMap)
        control(IDC_DEFEAT_HERO_RADIO).enable(false);
    if (!_m_bMonstersOnMap)
        control(IDC_DEFEAT_MONSTER_RADIO).enable(false);
    dialogs::Control& frame = control(IDC_FRAME);
    for (i32 type = _s_kNumVictoryConditionTypes - 1; type >= 0; type--) {
        _m_apDialog[type]->create(*this);
        _m_apDialog[type]->placeAt(frame);
    }
    frame.remove();
    _m_apDialog[eVCNone + 1]->show();
    const TVictoryCondition* pVictoryCondition = _m_newMap.getPVictoryCondition();
    if (pVictoryCondition != NULL)
        pVictoryCondition->accept(this);
}

// Give the map the chosen panel's condition. The page is modified when the
// map gained or lost a condition, or its condition changed.
void TMapSpecsVictoryCondPage::onOK()
{
    Page::onOK();
    _m_apDialog[_m_victoryConditionType]->onOK();
    _m_newMap.setVictoryCondition(_m_apDialog[_m_victoryConditionType]->getVictoryCondition());
    _m_bModified = _m_bModified
                   || (_m_newMap.getPVictoryCondition() != NULL) != (_m_oldMap.getPVictoryCondition() != NULL)
                   || (_m_newMap.getPVictoryCondition() != NULL
                       && !TVictoryCondition::equivalent(*_m_newMap.getPVictoryCondition(),
                                                         *_m_oldMap.getPVictoryCondition()));
}

void TMapSpecsVictoryCondPage::OnVictoryConditionRadio()
{
    _m_apDialog[_m_victoryConditionType]->show(false);
    takeValues();
    _m_apDialog[_m_victoryConditionType]->show();
}
