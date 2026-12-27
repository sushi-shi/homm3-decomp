// The properties dialogs of the random dwellings. The owner, level and
// alignment panels each edit their part of the copy; a dwelling of
// random alignment either draws from the checked town types (at least one
// stays checked) or takes the type of a random town, listed nearest first
// from the dwelling's entrance, its own level's towns before the other's.
#include "Editor/common.h"

#include <math.h>
#include <stdio.h>

#include <algorithm>
#include <bitset>
#include <memory>
#include <vector>

#include "original_sort.h"
#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameMap.h"
#include "Editor/Generator.h"
#include "Editor/MapEditorText.h"
#include "Editor/Player.h"
#include "Editor/RandomGeneratorPropsDlg.h"
#include "Editor/Town.h"

namespace {
// The dwelling's owner.
class TRandomGeneratorOwnerDlg : public dialogs::Dialog {
public:
    TRandomGeneratorOwnerDlg(const TFlaggableObject* pOldObject, TFlaggableObject* pNewObject);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_RANDOM_GENERATOR_OWNER };

    void onOK() override;

protected:
    void onInit() override;

private:
    const TFlaggableObject* _m_pOldObject;
    TFlaggableObject* _m_pNewObject;
    bool _m_bModified;
    dialogs::Combo& _m_ownerCombo = get<dialogs::Combo>(IDC_OWNER_COMBO);
};

// The lowest and highest level the dwelling may take, shown from 1.
class TRandomGeneratorLevelDlg : public dialogs::Dialog {
public:
    TRandomGeneratorLevelDlg(const TAbstractRandomlyLeveledGenerator* pOldGenerator,
                             TAbstractRandomlyLeveledGenerator* pNewGenerator);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_RANDOM_GENERATOR_LEVEL };

    void onOK() override;

protected:
    void onInit() override;
    void OnKillFocusMinLevelEdit();
    void OnKillFocusMaxLevelEdit();

private:
    const TAbstractRandomlyLeveledGenerator* _m_pOldGenerator;
    TAbstractRandomlyLeveledGenerator* _m_pNewGenerator;
    bool _m_bModified;
    dialogs::Edit& _m_minLevelEdit = get<dialogs::Edit>(IDC_MIN_LEVEL_EDIT);
    dialogs::Spin& _m_minLevelSpin = get<dialogs::Spin>(IDC_MIN_LEVEL_SPIN);
    dialogs::Edit& _m_maxLevelEdit = get<dialogs::Edit>(IDC_MAX_LEVEL_EDIT);
    dialogs::Spin& _m_maxLevelSpin = get<dialogs::Spin>(IDC_MAX_LEVEL_SPIN);
};

// Orders town references by their distance from a location, the towns on
// the location's level first.
class TTownDistanceLess {
public:
    TTownDistanceLess(const TGameMap* pMap, const TTilePoint& loc, bool bSecondLayer)
        : _m_pMap(pMap), _m_loc(loc), _m_bSecondLayer(bSecondLayer) {}

    bool operator()(const TMapObjectRef& lhs, const TMapObjectRef& rhs) const;

private:
    const TGameMap* _m_pMap;
    TTilePoint _m_loc;
    bool _m_bSecondLayer;
};

// The town types the dwelling's alignment is drawn from, or the random
// town whose type it takes.
class TRandomGeneratorAlignmentDlg : public dialogs::Dialog {
public:
    TRandomGeneratorAlignmentDlg(const TGameMap* pOldMap, TGameMap* pNewMap, bool bSecondLayer, u32 objID);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_RANDOM_GENERATOR_ALIGNMENT };

    void onOK() override;

protected:
    void onInit() override;
    void OnCastleCheck();
    void OnRampartCheck();
    void OnTowerCheck();
    void OnInfernoCheck();
    void OnNecropolisCheck();
    void OnDungeonCheck();
    void OnStrongholdCheck();
    void OnFortressCheck();
    void OnConfluxCheck();
    void OnAlignmentRadio();

private:
    dialogs::Button& _alignmentCheck(i32 townType);
    void _onAlignmentCheck(i32 townType);
    const TGameMap& _getNewMap() const { return *_m_pNewMap; }
    const TAbstractRandomlyAlignedGenerator* _getOldGenerator() const;
    TAbstractRandomlyAlignedGenerator* _getNewGenerator();

    const TGameMap* _m_pOldMap;
    TGameMap* _m_pNewMap;
    bool _m_bSecondLayer;
    TMapLayerObjectID _m_objectID;
    const TAbstractRandomlyAlignedGenerator* _m_pOldGenerator;
    TAbstractRandomlyAlignedGenerator* _m_pNewGenerator;
    bool _m_bModified;
    std::vector<TMapObjectRef> _m_aTownRef;
    i32 _m_sameAsTown;
    std::bitset<kNumTownTypes> _m_alignments;
    dialogs::Button& _m_sameAsTownRadio = get<dialogs::Button>(IDC_SAME_AS_TOWN_RADIO);
    dialogs::List& _m_townList = get<dialogs::List>(IDC_TOWN_LIST);
};
}

TRandomGeneratorOwnerDlg::TRandomGeneratorOwnerDlg(const TFlaggableObject* pOldObject, TFlaggableObject* pNewObject)
    : Dialog(TRandomGeneratorOwnerDlg::IDD),
      _m_pOldObject(pOldObject),
      _m_pNewObject(pNewObject),
      _m_bModified(false)
{
}

// List "none" and the players, each item's data its player, and select the
// dwelling's owner.
void TRandomGeneratorOwnerDlg::onInit()
{
    control(IDC_OWNER_COMBO_STATIC).setText(SRandomGeneratorPropsDlgText::kOwnerStaticStr);
    _m_bModified = false;
    Dialog::onInit();
    _m_ownerCombo.setItemData(_m_ownerCombo.add(kSelNoneStr), ePlayerNone);
    for (u32 player = 0; player < kNumPlayers; player++)
        _m_ownerCombo.setItemData(_m_ownerCombo.add(akPlayerTraits[player].m_pName), player);
    TPlayer owner = _m_pNewObject->getOwner();
    i32 index = 0;
    while (TPlayer(_m_ownerCombo.itemData(index)) != owner)
        index++;
    _m_ownerCombo.select(index);
}

void TRandomGeneratorOwnerDlg::onOK()
{
    Dialog::onOK();
    _m_pNewObject->setOwner(TPlayer(_m_ownerCombo.itemData(_m_ownerCombo.selected())));
    _m_bModified = _m_bModified || _m_pNewObject->getOwner() != _m_pOldObject->getOwner();
}

TRandomGeneratorLevelDlg::TRandomGeneratorLevelDlg(const TAbstractRandomlyLeveledGenerator* pOldGenerator,
                                                   TAbstractRandomlyLeveledGenerator* pNewGenerator)
    : Dialog(TRandomGeneratorLevelDlg::IDD),
      _m_pOldGenerator(pOldGenerator),
      _m_pNewGenerator(pNewGenerator),
      _m_bModified(false)
{
    onFocusLost(IDC_MIN_LEVEL_EDIT, &TRandomGeneratorLevelDlg::OnKillFocusMinLevelEdit);
    onFocusLost(IDC_MAX_LEVEL_EDIT, &TRandomGeneratorLevelDlg::OnKillFocusMaxLevelEdit);
}

// Show the levels from 1. Each spin is bounded by the other level, so the
// lowest level cannot pass the highest.
void TRandomGeneratorLevelDlg::onInit()
{
    control(IDC_CREATURE_LEVEL_STATIC).setText(SRandomGeneratorPropsDlgText::kCreatureLevelStaticStr);
    control(IDC_MIN_LEVEL_STATIC).setText(SRandomGeneratorPropsDlgText::kMinimumStaticStr);
    control(IDC_MAX_LEVEL_STATIC).setText(SRandomGeneratorPropsDlgText::kMaximumStaticStr);
    _m_bModified = false;
    Dialog::onInit();
    _m_minLevelEdit.setLimit(TDigits<TAbstractRandomlyLeveledGenerator::s_kNumLevels>::getDigits());
    _m_minLevelSpin.setRange(1, _m_pNewGenerator->getMaxLevel() + 1);
    _m_minLevelEdit.setText(to_string(_m_pNewGenerator->getMinLevel() + 1));
    _m_maxLevelEdit.setLimit(TDigits<TAbstractRandomlyLeveledGenerator::s_kNumLevels>::getDigits());
    _m_maxLevelSpin.setRange(_m_pNewGenerator->getMinLevel() + 1, TAbstractRandomlyLeveledGenerator::s_kNumLevels);
    _m_maxLevelEdit.setText(to_string(_m_pNewGenerator->getMaxLevel() + 1));
}

// Take the levels, the lowest clamped to the level range and the highest to
// the lowest up to the last level.
void TRandomGeneratorLevelDlg::onOK()
{
    Dialog::onOK();
    i32 minLevel = 0;
    sscanf(_m_minLevelEdit.text().c_str(), "%d", &minLevel);
    minLevel--;
    minLevel = ::clamp<i32>(0, minLevel, TAbstractRandomlyLeveledGenerator::s_kNumLevels - 1);
    i32 maxLevel = 0;
    sscanf(_m_maxLevelEdit.text().c_str(), "%d", &maxLevel);
    maxLevel--;
    maxLevel = ::clamp<i32>(minLevel, maxLevel, TAbstractRandomlyLeveledGenerator::s_kNumLevels - 1);
    _m_pNewGenerator->setMinLevel(minLevel);
    _m_pNewGenerator->setMaxLevel(maxLevel);
    _m_bModified = _m_bModified || _m_pNewGenerator->getMinLevel() != _m_pOldGenerator->getMinLevel()
                   || _m_pNewGenerator->getMaxLevel() != _m_pOldGenerator->getMaxLevel();
}

// Clamp the lowest level to 1..the highest, and let the highest level's
// spin start there.
void TRandomGeneratorLevelDlg::OnKillFocusMinLevelEdit()
{
    i32 maxLevel = 0;
    sscanf(_m_maxLevelEdit.text().c_str(), "%d", &maxLevel);
    maxLevel--;
    i32 minLevel = 0;
    sscanf(_m_minLevelEdit.text().c_str(), "%d", &minLevel);
    minLevel--;
    if (minLevel < 0 || minLevel > maxLevel) {
        minLevel = ::clamp(0, minLevel, maxLevel);
        _m_minLevelEdit.setText(to_string(minLevel + 1));
    }
    _m_maxLevelSpin.setRange(minLevel + 1, TAbstractRandomlyLeveledGenerator::s_kNumLevels);
}

// Clamp the highest level to the lowest..the last level, and let the lowest
// level's spin end there.
void TRandomGeneratorLevelDlg::OnKillFocusMaxLevelEdit()
{
    i32 minLevel = 0;
    sscanf(_m_minLevelEdit.text().c_str(), "%d", &minLevel);
    minLevel--;
    i32 maxLevel = 0;
    sscanf(_m_maxLevelEdit.text().c_str(), "%d", &maxLevel);
    maxLevel--;
    if (maxLevel < minLevel || maxLevel >= TAbstractRandomlyLeveledGenerator::s_kNumLevels) {
        maxLevel = ::clamp<i32>(minLevel, maxLevel, TAbstractRandomlyLeveledGenerator::s_kNumLevels - 1);
        _m_maxLevelEdit.setText(to_string(maxLevel + 1));
    }
    _m_minLevelSpin.setRange(1, maxLevel + 1);
}

// Whether town lhs comes before town rhs: a town on the dwelling's level
// comes first, then the nearer one. A town's distance is from its entrance
// to the dwelling's, rounded to the nearest tile. Both towns of a pair that
// reaches the distances are on the same level, so lhs's layer serves both.
//
//     (dx, dy) = town entrance - dwelling entrance
//     distance = round(sqrt(dx * dx + dy * dy))
bool TTownDistanceLess::operator()(const TMapObjectRef& lhs, const TMapObjectRef& rhs) const
{
    bool bLhsOnLevel = lhs.getBSecondLayer() == _m_bSecondLayer;
    bool bRhsOnLevel = rhs.getBSecondLayer() == _m_bSecondLayer;
    if (bLhsOnLevel != bRhsOnLevel)
        return bLhsOnLevel;
    const TGameMap::TLayer& layer = _m_pMap->getLayer(lhs.getBSecondLayer());
    TPoint<i32> delta;
    const TGameObject& lhsObj = layer.getObject(lhs.getObjectID());
    delta = layer.getObjectLoc(lhs.getObjectID()) - lhsObj.getTriggerLoc();
    delta -= _m_loc;
    u32 lhsDistance = u32(sqrt(double(delta.x() * delta.x() + delta.y() * delta.y())) + 0.5);
    const TGameObject& rhsObj = layer.getObject(rhs.getObjectID());
    delta = layer.getObjectLoc(rhs.getObjectID()) - rhsObj.getTriggerLoc();
    delta -= _m_loc;
    u32 rhsDistance = u32(sqrt(double(delta.x() * delta.x() + delta.y() * delta.y())) + 0.5);
    return lhsDistance < rhsDistance;
}

void TRandomGeneratorAlignmentDlg::OnCastleCheck()
{
    _onAlignmentCheck(eTownCastle);
}

void TRandomGeneratorAlignmentDlg::OnRampartCheck()
{
    _onAlignmentCheck(eTownRampart);
}

void TRandomGeneratorAlignmentDlg::OnTowerCheck()
{
    _onAlignmentCheck(eTownTower);
}

void TRandomGeneratorAlignmentDlg::OnInfernoCheck()
{
    _onAlignmentCheck(eTownInferno);
}

void TRandomGeneratorAlignmentDlg::OnNecropolisCheck()
{
    _onAlignmentCheck(eTownNecropolis);
}

void TRandomGeneratorAlignmentDlg::OnDungeonCheck()
{
    _onAlignmentCheck(eTownDungeon);
}

void TRandomGeneratorAlignmentDlg::OnStrongholdCheck()
{
    _onAlignmentCheck(eTownStronghold);
}

void TRandomGeneratorAlignmentDlg::OnFortressCheck()
{
    _onAlignmentCheck(eTownFortress);
}

void TRandomGeneratorAlignmentDlg::OnConfluxCheck()
{
    _onAlignmentCheck(eTownConflux);
}

static const i32 g_alignmentCheckIds[kNumTownTypes] = {
    IDC_ALIGNMENT_CASTLE_CHECK,     IDC_ALIGNMENT_RAMPART_CHECK, IDC_ALIGNMENT_TOWER_CHECK,
    IDC_ALIGNMENT_INFERNO_CHECK,    IDC_ALIGNMENT_NECROPOLIS_CHECK, IDC_ALIGNMENT_DUNGEON_CHECK,
    IDC_ALIGNMENT_STRONGHOLD_CHECK, IDC_ALIGNMENT_FORTRESS_CHECK, IDC_ALIGNMENT_CONFLUX_CHECK
};

// Collect the map's random towns, nearest the dwelling's entrance first.
// The radio data is 0 for "one of" the checked types and 1 for "same as"
// the chosen town.
TRandomGeneratorAlignmentDlg::TRandomGeneratorAlignmentDlg(const TGameMap* pOldMap, TGameMap* pNewMap,
                                                           bool bSecondLayer, u32 objID)
    : Dialog(TRandomGeneratorAlignmentDlg::IDD),
      _m_pOldMap(pOldMap),
      _m_pNewMap(pNewMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldGenerator(_getOldGenerator()),
      _m_pNewGenerator(_getNewGenerator()),
      _m_bModified(false),
      _m_sameAsTown(0)
{
    bindRadio(IDC_ANY_ALIGNMENT_RADIO, _m_sameAsTown);
    onClick(IDC_ANY_ALIGNMENT_RADIO, &TRandomGeneratorAlignmentDlg::OnAlignmentRadio);
    onClick(IDC_SAME_AS_TOWN_RADIO, &TRandomGeneratorAlignmentDlg::OnAlignmentRadio);
    onClick(IDC_ALIGNMENT_CASTLE_CHECK, &TRandomGeneratorAlignmentDlg::OnCastleCheck);
    onClick(IDC_ALIGNMENT_RAMPART_CHECK, &TRandomGeneratorAlignmentDlg::OnRampartCheck);
    onClick(IDC_ALIGNMENT_TOWER_CHECK, &TRandomGeneratorAlignmentDlg::OnTowerCheck);
    onClick(IDC_ALIGNMENT_INFERNO_CHECK, &TRandomGeneratorAlignmentDlg::OnInfernoCheck);
    onClick(IDC_ALIGNMENT_NECROPOLIS_CHECK, &TRandomGeneratorAlignmentDlg::OnNecropolisCheck);
    onClick(IDC_ALIGNMENT_DUNGEON_CHECK, &TRandomGeneratorAlignmentDlg::OnDungeonCheck);
    onClick(IDC_ALIGNMENT_STRONGHOLD_CHECK, &TRandomGeneratorAlignmentDlg::OnStrongholdCheck);
    onClick(IDC_ALIGNMENT_FORTRESS_CHECK, &TRandomGeneratorAlignmentDlg::OnFortressCheck);
    onClick(IDC_ALIGNMENT_CONFLUX_CHECK, &TRandomGeneratorAlignmentDlg::OnConfluxCheck);
    u32 numLayers = _getNewMap().isTwoLayer() ? 2 : 1;
    for (u32 layerNum = 0; layerNum < numLayers; layerNum++) {
        const TGameMap::TLayer* pLayer = _getNewMap().getPLayer(layerNum);
        for (TGameMap::TLayer::TObjectIDIter iter = pLayer->objectIDBegin(); iter != pLayer->objectIDEnd(); ++iter) {
            const TTown* pTown = dynamic_cast<const TTown*>(pLayer->getPObject(*iter));
            if (pTown != NULL && pTown->getType() == RANDOM_TOWN)
                _m_aTownRef.push_back(TMapObjectRef(layerNum != 0, *iter));
        }
    }
    TTilePoint loc = _getNewMap().getLayer(_m_bSecondLayer).getObjectLoc(objID)
                     - _m_pNewGenerator->getTriggerLoc();
    originalSort(_m_aTownRef.begin(), _m_aTownRef.end(), TTownDistanceLess(_m_pNewMap, loc, _m_bSecondLayer));
}

dialogs::Button& TRandomGeneratorAlignmentDlg::_alignmentCheck(i32 townType)
{
    return get<dialogs::Button>(g_alignmentCheckIds[townType]);
}

// Follow a town type check; clearing the last checked type checks the next
// type instead, wrapping round.
void TRandomGeneratorAlignmentDlg::_onAlignmentCheck(i32 townType)
{
    _m_alignments[townType] = _alignmentCheck(townType).check() != 0;
    if (_m_alignments.count() == 0) {
        townType = (townType + 1) % kNumTownTypes;
        _alignmentCheck(townType).setCheck(1);
        _onAlignmentCheck(townType);
    }
}

const TAbstractRandomlyAlignedGenerator* TRandomGeneratorAlignmentDlg::_getOldGenerator() const
{
    return dynamic_cast<const TAbstractRandomlyAlignedGenerator*>(
        _m_pOldMap->getLayer(_m_bSecondLayer).getPObject(_m_objectID));
}

TAbstractRandomlyAlignedGenerator* TRandomGeneratorAlignmentDlg::_getNewGenerator()
{
    return dynamic_cast<TAbstractRandomlyAlignedGenerator*>(_m_pNewMap->getPLayer(_m_bSecondLayer)->getPObject(_m_objectID));
}

// Name the controls, check the dwelling's town types and list the random
// towns as "town type at (x, y)". A dwelling linked to a town selects it and
// locks the type checks; otherwise the list is disabled, and so is the
// "same as" radio on a map without random towns.
//
//     +- alignment ------------------------+
//     | (o) one of:                        |
//     |     [x] castle       [x] dungeon   |
//     |     [x] rampart      [ ] stronghold|
//     |     [ ] tower        [ ] fortress  |
//     |     [ ] inferno      [ ] conflux   |
//     |     [x] necropolis                 |
//     | ---------------------------------- |
//     | ( ) same as:                       |
//     |     +----------------------------+ |
//     |     | random towns, nearest first| |
//     |     +----------------------------+ |
//     +------------------------------------+
void TRandomGeneratorAlignmentDlg::onInit()
{
    control(IDC_ALIGNMENT_STATIC).setText(SRandomGeneratorPropsDlgText::kAlignmentStaticStr);
    control(IDC_ANY_ALIGNMENT_RADIO).setText(SRandomGeneratorPropsDlgText::kSelectOneOfRadioStr);
    control(IDC_SAME_AS_TOWN_RADIO).setText(SRandomGeneratorPropsDlgText::kSameAsRadioStr);
    control(IDC_ALIGNMENT_CASTLE_CHECK).setText(SRandomGeneratorPropsDlgText::kCastleCheckStr);
    control(IDC_ALIGNMENT_RAMPART_CHECK).setText(SRandomGeneratorPropsDlgText::kRampartCheckStr);
    control(IDC_ALIGNMENT_TOWER_CHECK).setText(SRandomGeneratorPropsDlgText::kTowerCheckStr);
    control(IDC_ALIGNMENT_INFERNO_CHECK).setText(SRandomGeneratorPropsDlgText::kInfernoCheckStr);
    control(IDC_ALIGNMENT_NECROPOLIS_CHECK).setText(SRandomGeneratorPropsDlgText::kNecropolisCheckStr);
    control(IDC_ALIGNMENT_DUNGEON_CHECK).setText(SRandomGeneratorPropsDlgText::kDungeonCheckStr);
    control(IDC_ALIGNMENT_STRONGHOLD_CHECK).setText(SRandomGeneratorPropsDlgText::kStrongholdCheckStr);
    control(IDC_ALIGNMENT_FORTRESS_CHECK).setText(SRandomGeneratorPropsDlgText::kFortressCheckStr);
    control(IDC_ALIGNMENT_CONFLUX_CHECK).setText(SRandomGeneratorPropsDlgText::kConfluxCheckStr);
    _m_bModified = false;
    _m_sameAsTown = _m_pNewGenerator->getTownLinkID() != TLinkableObject::s_kNoLinkID;
    _m_alignments = _m_pNewGenerator->getAlignments();
    Dialog::onInit();
    for (i32 townType = 0; townType < kNumTownTypes; townType++)
        _alignmentCheck(townType).setCheck(_m_alignments[townType]);
    for (u32 i = 0; i < _m_aTownRef.size(); i++) {
        const TMapObjectRef& ref = _m_aTownRef[i];
        const TGameMap::TLayer& layer = _getNewMap().getLayer(ref.getBSecondLayer());
        const TTown* pTown = dynamic_cast<const TTown*>(layer.getPObject(ref.getObjectID()));
        TTilePoint loc = layer.getObjectLoc(ref.getObjectID()) - pTown->getTriggerLoc();
        TFormattedStdString name(kObjectAtLocationFmtStr, pTown->getTownTypeTraits().m_pName, loc.x(), loc.y(),
                                 ref.getBSecondLayer());
        _m_townList.setItemData(_m_townList.add(name), i);
    }
    if (_m_sameAsTown) {
        for (i32 townType = 0; townType < kNumTownTypes; townType++)
            _alignmentCheck(townType).enable(false);
        i32 index;
        for (index = 0;; index++) {
            u32 townIndex = _m_townList.itemData(index);
            const TMapObjectRef& ref = _m_aTownRef[townIndex];
            const TGameMap::TLayer& layer = _getNewMap().getLayer(ref.getBSecondLayer());
            const TTown* pTown = dynamic_cast<const TTown*>(layer.getPObject(ref.getObjectID()));
            if (pTown->getLinkID() == _m_pNewGenerator->getTownLinkID())
                break;
        }
        _m_townList.select(index);
    } else {
        _m_townList.enable(false);
        if (_m_aTownRef.empty())
            _m_sameAsTownRadio.enable(false);
    }
}

// Link the dwelling to the chosen town, relink it to another or unlink it,
// and store the town types.
void TRandomGeneratorAlignmentDlg::onOK()
{
    Dialog::onOK();
    if (_m_sameAsTown) {
        const TMapObjectRef& townRef = _m_aTownRef[_m_townList.itemData(_m_townList.selected())];
        if (_m_pNewGenerator->getTownLinkID() == TLinkableObject::s_kNoLinkID) {
            _m_pNewMap->linkGeneratorToTown(TMapObjectRef(_m_bSecondLayer, _m_objectID), townRef);
        } else if (_m_pNewMap->getLinkableObjectRef(_m_pNewGenerator->getTownLinkID()) != townRef) {
            _m_pNewMap->unlinkGenerator(TMapObjectRef(_m_bSecondLayer, _m_objectID));
            _m_pNewMap->linkGeneratorToTown(TMapObjectRef(_m_bSecondLayer, _m_objectID), townRef);
        }
    } else if (_m_pNewGenerator->getTownLinkID() != TLinkableObject::s_kNoLinkID) {
        _m_pNewMap->unlinkGenerator(TMapObjectRef(_m_bSecondLayer, _m_objectID));
    }
    _m_pNewGenerator->setAlignments(_m_alignments);
    _m_bModified = _m_bModified || _m_pNewGenerator->getTownLinkID() != _m_pOldGenerator->getTownLinkID()
                   || _m_pNewGenerator->getAlignments() != _m_pOldGenerator->getAlignments();
}

// "Same as" checks and locks every town type and selects the nearest town;
// "one of" clears the selection and unlocks the checks.
void TRandomGeneratorAlignmentDlg::OnAlignmentRadio()
{
    bool bWasSameAsTown = _m_sameAsTown != 0;
    takeValues();
    if (_m_sameAsTown) {
        if (!bWasSameAsTown) {
            for (i32 townType = 0; townType < kNumTownTypes; townType++) {
                if (!_alignmentCheck(townType).check()) {
                    _alignmentCheck(townType).setCheck(1);
                    _m_alignments.set(townType);
                }
                _alignmentCheck(townType).enable(false);
            }
            _m_townList.enable();
            _m_townList.select(0);
        }
    } else if (bWasSameAsTown) {
        _m_townList.select(-1);
        _m_townList.enable(false);
        for (i32 townType = 0; townType < kNumTownTypes; townType++)
            _alignmentCheck(townType).enable();
    }
}

// Puts a panel at the top left of a frame, after it in the tab order, and
// removes the frame.
//
//     +-------------------------------+
//     | owner      (IDC_FRAME)        |
//     | level      (IDC_SECOND_FRAME) |
//     | alignment  (IDC_THIRD_FRAME)  |
//     |                               |
//     | [  OK  ] [Cancel] [ Help ]    |
//     +-------------------------------+
//
// The other two dialogs have two frames.
static void placePanel(dialogs::Dialog& panel, dialogs::Control& frame)
{
    panel.placeAt(frame);
    frame.remove();
}

// The random dwelling's panels.
struct TRandomGeneratorPropsDlg::_TDialogs {
    TRandomGeneratorOwnerDlg m_ownerDlg;
    TRandomGeneratorLevelDlg m_levelDlg;
    TRandomGeneratorAlignmentDlg m_alignmentDlg;
};

TRandomGeneratorPropsDlg::TRandomGeneratorPropsDlg(TGameMap* pMap, bool bSecondLayer, u32 objID)
    : Dialog(TRandomGeneratorPropsDlg::IDD),
      _m_pMap(pMap),
      _m_newMap(*pMap),
      _m_pOldGenerator(NULL),
      _m_bModified(false)
{
    const TGameMap* pOldMap = _m_pMap;
    _m_pOldGenerator = dynamic_cast<const TRandomGenerator*>(
        pOldMap->getLayer(bSecondLayer).getPObject(objID));
    TRandomGenerator* pNewGenerator = dynamic_cast<TRandomGenerator*>(
        _m_newMap.getPLayer(bSecondLayer)->getPObject(objID));
    _m_pDialogs.reset(new _TDialogs { { _m_pOldGenerator, pNewGenerator },
                                      { _m_pOldGenerator, pNewGenerator },
                                      { _m_pMap, &_m_newMap, bSecondLayer, objID } });
}

TRandomGeneratorPropsDlg::~TRandomGeneratorPropsDlg() = default;

i32 TRandomGeneratorPropsDlg::run()
{
    i32 result = Dialog::run();
    if (_m_bModified)
        *_m_pMap = _m_newMap;
    return result;
}

void TRandomGeneratorPropsDlg::onInit()
{
    _m_pDialogs->m_ownerDlg.create(*this);
    _m_pDialogs->m_levelDlg.create(*this);
    _m_pDialogs->m_alignmentDlg.create(*this);
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pOldGenerator->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    _m_bModified = false;
    Dialog::onInit();
    placePanel(_m_pDialogs->m_ownerDlg, control(IDC_FRAME));
    placePanel(_m_pDialogs->m_levelDlg, control(IDC_SECOND_FRAME));
    placePanel(_m_pDialogs->m_alignmentDlg, control(IDC_THIRD_FRAME));
}

void TRandomGeneratorPropsDlg::onOK()
{
    Dialog::onOK();
    _m_pDialogs->m_ownerDlg.onOK();
    _m_pDialogs->m_levelDlg.onOK();
    _m_pDialogs->m_alignmentDlg.onOK();
    _m_bModified = _m_bModified || _m_pDialogs->m_ownerDlg.wasModified() || _m_pDialogs->m_levelDlg.wasModified()
                   || _m_pDialogs->m_alignmentDlg.wasModified();
}

// The randomly aligned dwelling's panels.
struct TRandomlyAlignedGeneratorPropsDlg::_TDialogs {
    TRandomGeneratorOwnerDlg m_ownerDlg;
    TRandomGeneratorAlignmentDlg m_alignmentDlg;
};

TRandomlyAlignedGeneratorPropsDlg::TRandomlyAlignedGeneratorPropsDlg(TGameMap* pMap, bool bSecondLayer, u32 objID)
    : Dialog(TRandomlyAlignedGeneratorPropsDlg::IDD),
      _m_pMap(pMap),
      _m_newMap(*pMap),
      _m_pOldGenerator(NULL),
      _m_bModified(false)
{
    const TGameMap* pOldMap = _m_pMap;
    _m_pOldGenerator = dynamic_cast<const TRandomlyAlignedGenerator*>(
        pOldMap->getLayer(bSecondLayer).getPObject(objID));
    TRandomlyAlignedGenerator* pNewGenerator = dynamic_cast<TRandomlyAlignedGenerator*>(
        _m_newMap.getPLayer(bSecondLayer)->getPObject(objID));
    _m_pDialogs.reset(new _TDialogs { { _m_pOldGenerator, pNewGenerator },
                                      { _m_pMap, &_m_newMap, bSecondLayer, objID } });
}

TRandomlyAlignedGeneratorPropsDlg::~TRandomlyAlignedGeneratorPropsDlg() = default;

i32 TRandomlyAlignedGeneratorPropsDlg::run()
{
    i32 result = Dialog::run();
    if (_m_bModified)
        *_m_pMap = _m_newMap;
    return result;
}

void TRandomlyAlignedGeneratorPropsDlg::onInit()
{
    _m_pDialogs->m_ownerDlg.create(*this);
    _m_pDialogs->m_alignmentDlg.create(*this);
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pOldGenerator->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    _m_bModified = false;
    Dialog::onInit();
    placePanel(_m_pDialogs->m_ownerDlg, control(IDC_FRAME));
    placePanel(_m_pDialogs->m_alignmentDlg, control(IDC_SECOND_FRAME));
}

void TRandomlyAlignedGeneratorPropsDlg::onOK()
{
    Dialog::onOK();
    _m_pDialogs->m_ownerDlg.onOK();
    _m_pDialogs->m_alignmentDlg.onOK();
    _m_bModified = _m_bModified || _m_pDialogs->m_ownerDlg.wasModified()
                   || _m_pDialogs->m_alignmentDlg.wasModified();
}

// The randomly leveled dwelling's panels.
struct TRandomlyLeveledGeneratorPropsDlg::_TDialogs {
    TRandomGeneratorOwnerDlg m_ownerDlg;
    TRandomGeneratorLevelDlg m_levelDlg;
};

TRandomlyLeveledGeneratorPropsDlg::TRandomlyLeveledGeneratorPropsDlg(TRandomlyLeveledGenerator* pGenerator)
    : Dialog(TRandomlyLeveledGeneratorPropsDlg::IDD),
      _m_pGenerator(pGenerator),
      _m_pNewGenerator(dynamic_cast<TRandomlyLeveledGenerator*>(pGenerator->clone().release())),
      _m_bModified(false),
      _m_pDialogs(new _TDialogs { { pGenerator, _m_pNewGenerator.get() }, { pGenerator, _m_pNewGenerator.get() } })
{
}

TRandomlyLeveledGeneratorPropsDlg::~TRandomlyLeveledGeneratorPropsDlg() = default;

i32 TRandomlyLeveledGeneratorPropsDlg::run()
{
    i32 result = Dialog::run();
    if (_m_bModified)
        *_m_pGenerator = *_m_pNewGenerator;
    return result;
}

void TRandomlyLeveledGeneratorPropsDlg::onInit()
{
    _m_pDialogs->m_ownerDlg.create(*this);
    _m_pDialogs->m_levelDlg.create(*this);
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pGenerator->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    _m_bModified = false;
    Dialog::onInit();
    placePanel(_m_pDialogs->m_ownerDlg, control(IDC_FRAME));
    placePanel(_m_pDialogs->m_levelDlg, control(IDC_SECOND_FRAME));
}

void TRandomlyLeveledGeneratorPropsDlg::onOK()
{
    Dialog::onOK();
    _m_pDialogs->m_ownerDlg.onOK();
    _m_pDialogs->m_levelDlg.onOK();
    _m_bModified = _m_bModified || _m_pDialogs->m_ownerDlg.wasModified() || _m_pDialogs->m_levelDlg.wasModified();
}
