// The player page of the map specifications sheet. The player combo lists
// the present players; switching players stores the controls into the
// edited player and loads the next. A map keeps at least one human-playable
// player: unchecking the last one re-checks it, or makes the first present
// player human-playable. Before Armageddon's Blade a hero is always
// generated at the main town, and a town with a visiting hero cannot be the
// main town.
#include "Editor/common.h"

#include <assert.h>
#include <algorithm>
#include <iterator>

#include "gamecontext.h"
#include "videogamestate.h"
#include "Editor/GameObject.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapObjectCombo.h"
#include "Editor/MapObjectName.h"
#include "Editor/MapSpecsPlayerSpecsPage.h"
#include "Editor/Town.h"

// The check of each town type, in town type order.
static const i32 g_townTypeCheckIds[kNumTownTypes] = { IDC_CASTLE_CHECK, IDC_RAMPART_CHECK, IDC_TOWER_CHECK, IDC_INFERNO_CHECK, IDC_NECROPOLIS_CHECK, IDC_DUNGEON_CHECK, IDC_STRONGHOLD_CHECK, IDC_FORTRESS_CHECK, IDC_CONFLUX_CHECK };

namespace {
// The name of a computer behaviour, as the behaviour combo lists it.
const char* getBehaviorTypeName(TPlayerInfo::TBehaviorType behaviorType)
{
    assert(behaviorType >= 0 && behaviorType < TPlayerInfo::s_kNumBehaviorTypes);
    static const char* const akBehaviorTypeName[TPlayerInfo::s_kNumBehaviorTypes] = {
        kRandomStr, kWarriorStr, kBuilderStr, kExplorerStr
    };
    return akBehaviorTypeName[behaviorType];
}
}  // namespace

TMapSpecsPlayerSpecsPage::TMapSpecsPlayerSpecsPage(TParentSheet* pParentSheet, const TGameMap& oldMap,
                                                   TGameMap& newMap)
    : Page(TMapSpecsPlayerSpecsPage::IDD),
      _m_pParentSheet(pParentSheet),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bModified(false)
{
    setText(kPlayerSpecsPageCaptionStr);
    onSelect(IDC_PLAYER_COMBO, &TMapSpecsPlayerSpecsPage::OnSelChangePlayerCombo);
    onClick(IDC_GENERATE_HERO_CHECK, &TMapSpecsPlayerSpecsPage::OnGenerateHeroCheck);
    onClick(IDC_HUMAN_PLAYABLE_CHECK, &TMapSpecsPlayerSpecsPage::OnHumanPlayableCheck);
    onClick(IDC_COMPUTER_PLAYABLE_CHECK, &TMapSpecsPlayerSpecsPage::OnComputerPlayableCheck);
    onClick(IDC_HAS_MAIN_TOWN_CHECK, &TMapSpecsPlayerSpecsPage::OnHasMainTownCheck);
    onSelect(IDC_MAIN_TOWN_COMBO, &TMapSpecsPlayerSpecsPage::OnSelChangeMainTownCombo);
    onClick(IDC_CUSTOMIZE_CHECK, &TMapSpecsPlayerSpecsPage::OnCustomizeCheck);
    onClick(IDC_RANDOM_TOWN_CHECK, &TMapSpecsPlayerSpecsPage::OnRandomTownCheck);
    for (u32 townType = 0; townType < kNumTownTypes; townType++)
        on(dialogs::Event::Click, g_townTypeCheckIds[townType], [this, townType](i32, i32) {
            _onTownTypeCheck(townType);
            return true;
        });
}

dialogs::Button& TMapSpecsPlayerSpecsPage::_townTypeCheck(u32 townType)
{
    return get<dialogs::Button>(g_townTypeCheckIds[townType]);
}

// Load the current player into the controls. The main town combo lists the
// player's towns as "town type at (x, y)" (before Armageddon's Blade only
// those without a visiting hero); its item data is the index in the town
// list. Generating a hero is offered when the player may generate one and
// the main town has no visiting hero, and before Armageddon's Blade only
// shown. The computer-playable check always shows grayed: it is a plain
// three-state button the page never sets otherwise. Customizing the town
// types needs a Shadow of Death map.
void TMapSpecsPlayerSpecsPage::_setPlayerInfo()
{
    assert(_m_curPlayer != ePlayerNone);
    assert(_m_intPlayers[_m_curPlayer].getBPresent());
    _m_mainTownCombo.clear();
    _m_aTownRef.clear();
    const set<TMapObjectRef>& townRefs = _m_newMap.getPlayerTownRefs(_m_curPlayer);
    _m_aTownRef.reserve(townRefs.size());
    copy(townRefs.begin(), townRefs.end(), back_inserter(_m_aTownRef));
    EGameVersion version = _m_newMap.getVersion();
    for (u32 i = 0; i < _m_aTownRef.size(); i++) {
        const TMapObjectRef& ref = _m_aTownRef[i];
        const TTown* pTown = dynamic_cast<const TTown*>(&_m_newMap.getLayer(ref.getBSecondLayer()).getObject(ref.getObjectID()));
        if (pTown->getPVisitingHero() == NULL || version >= GAME_VERSION_AB) {
            i32 index = _m_mainTownCombo.add(createTownStr(_m_newMap, ref));
            _m_mainTownCombo.setItemData(index, i);
        }
    }

    const TMapObjectRef& mainTownRef = _m_intPlayers[_m_curPlayer].getMainTownRef();
    if (_m_intPlayers[_m_curPlayer].getBHasMainTown()) {
        _m_hasMainTownCheck.enable();
        _m_hasMainTownCheck.setCheck(1);
        _m_mainTownCombo.enable();
        selectObject(_m_mainTownCombo, _m_aTownRef, mainTownRef);
        const TTown* pMainTown = dynamic_cast<const TTown*>(
            &_m_newMap.getLayer(mainTownRef.getBSecondLayer()).getObject(mainTownRef.getObjectID()));
        if (_m_abCanGenerateHero[_m_curPlayer] && pMainTown->getPVisitingHero() == NULL) {
            _m_generateHeroCheck.enable();
            _m_generateHeroCheck.setCheck(_m_intPlayers[_m_curPlayer].getBGenerateHero());
            if (version < GAME_VERSION_AB)
                _m_generateHeroCheck.enable(false);
        } else {
            _m_generateHeroCheck.enable(false);
            _m_generateHeroCheck.setCheck(0);
        }
    } else {
        _m_hasMainTownCheck.enable(_m_mainTownCombo.count() > 0);
        _m_hasMainTownCheck.setCheck(0);
        _m_mainTownCombo.select(-1);
        _m_mainTownCombo.enable(false);
        _m_generateHeroCheck.enable(false);
        _m_generateHeroCheck.setCheck(0);
    }

    _m_humanPlayableCheck.setCheck(_m_intPlayers[_m_curPlayer].getBHumanPlayable());
    _m_computerPlayableCheck.setCheck(2);
    _m_behaviorStatic.enable();
    _m_behaviorCombo.enable();
    _m_behaviorCombo.select(_m_behaviorCombo.itemWith(_m_intPlayers[_m_curPlayer].getBehaviorType()));

    _m_customTownTypes = _m_intPlayers[_m_curPlayer].getTownTypes();
    _m_defaultTownTypes = _m_newMap.getDefaultTownTypes(_m_curPlayer);
    _m_customizeCheck.setCheck(_m_intPlayers[_m_curPlayer].getBCustomTownTypes());
    _enableCustomTownTypes(_m_intPlayers[_m_curPlayer].getBCustomTownTypes());
    if (version < GAME_VERSION_SOD)
        _m_customizeCheck.enable(false);
}

// Store the controls into the current player. The behaviour is kept only
// for a player the map lets the computer play (a flag the page never
// changes), and the custom town types only while customized. A behaviour or a
// main town that the page does not offer, in the map of another program, stays.
void TMapSpecsPlayerSpecsPage::_retrievePlayerInfo()
{
    assert(_m_curPlayer != ePlayerNone);
    assert(_m_intPlayers[_m_curPlayer].getBPresent());
    TPlayerInfo& playerInfo = _m_intPlayers[_m_curPlayer];
    playerInfo.setBHumanPlayable(_m_humanPlayableCheck.check() != 0);
    if (playerInfo.getBComputerPlayable())
        playerInfo.setBehaviorType(TPlayerInfo::TBehaviorType(_m_behaviorCombo.selectedData(playerInfo.getBehaviorType())));
    else
        playerInfo.setBehaviorType(TPlayerInfo::eBehaviorRandom);
    if (_m_hasMainTownCheck.check()) {
        if (_m_mainTownCombo.selected() != -1)
            playerInfo.setMainTown(_m_aTownRef[_m_mainTownCombo.itemData(_m_mainTownCombo.selected())]);
        playerInfo.setBGenerateHero(_m_generateHeroCheck.check() != 0);
    } else if (playerInfo.getBHasMainTown()) {
        playerInfo.clearMainTown();
    }
    playerInfo.setBCustomTownTypes(_m_bCustomTownTypes);
    if (_m_bCustomTownTypes)
        _m_customTownTypes = _m_townTypes;
    playerInfo.setTownTypes(_m_customTownTypes);
}

// Follow a town type check in the shown types and their count; the sheet's
// OK button is disabled while no type is checked.
void TMapSpecsPlayerSpecsPage::_onTownTypeCheck(u32 townType)
{
    if (_townTypeCheck(townType).check()) {
        if (!_m_townTypes.m_mask[townType]) {
            if (_m_numTownTypes++ == 0)
                _m_pParentSheet->onEnableOK();
            _m_townTypes.m_mask.set(townType, true);
        }
    } else {
        if (_m_townTypes.m_mask[townType]) {
            if (--_m_numTownTypes == 0)
                _m_pParentSheet->onDisableOK();
            _m_townTypes.m_mask.set(townType, false);
        }
    }
}

// Show the player's custom town types, editable, or the map's default ones,
// read only. A random town checks every type and locks the type checks.
void TMapSpecsPlayerSpecsPage::_enableCustomTownTypes(bool bCustom)
{
    _m_bCustomTownTypes = bCustom;
    _m_townTypes = bCustom ? _m_customTownTypes : _m_defaultTownTypes;
    _m_randomTownCheck.enable(bCustom);
    i32 townType;
    for (townType = 0; townType < kNumTownTypes; townType++)
        _townTypeCheck(townType).enable(_m_bCustomTownTypes);
    if (_m_townTypes.m_bRandom) {
        _m_randomTownCheck.setCheck(1);
        for (townType = 0; townType < kNumTownTypes; townType++) {
            _m_townTypes.m_mask.set(townType, true);
            _townTypeCheck(townType).setCheck(1);
            if (_m_bCustomTownTypes)
                _townTypeCheck(townType).enable(false);
        }
    } else {
        _m_randomTownCheck.setCheck(0);
        for (townType = 0; townType < kNumTownTypes; townType++)
            _townTypeCheck(townType).setCheck(_m_townTypes.m_mask[townType]);
    }
    _m_numTownTypes = _m_townTypes.m_mask.count();
}

// Name the controls (the Conflux check is hidden unless the installed game
// is the Complete edition), copy the map's players and count the
// human-playable ones. A player that already
// generates a hero may keep doing so. On a map without players the combo
// says so and every control is disabled.
void TMapSpecsPlayerSpecsPage::onInit()
{
    control(IDC_PLAYER_STATIC).setText(SMapSpecsPlayerSpecsPageText::kPlayerStaticStr);
    control(IDC_HAS_MAIN_TOWN_CHECK).setText(SMapSpecsPlayerSpecsPageText::kHasMainTownCheckStr);
    control(IDC_GENERATE_HERO_CHECK).setText(SMapSpecsPlayerSpecsPageText::kGenerateHeroCheckStr);
    control(IDC_PLAYABILITY_STATIC).setText(SMapSpecsPlayerSpecsPageText::kPlayabilityStaticStr);
    control(IDC_HUMAN_PLAYABLE_CHECK).setText(SMapSpecsPlayerSpecsPageText::kHumanPlayableCheckStr);
    control(IDC_COMPUTER_PLAYABLE_CHECK).setText(SMapSpecsPlayerSpecsPageText::kComputerPlayableCheckStr);
    control(IDC_BEHAVIOR_STATIC).setText(SMapSpecsPlayerSpecsPageText::kBehaviorStaticStr);
    control(IDC_ALLOWED_ALIGNMENTS_STATIC).setText(SMapSpecsPlayerSpecsPageText::kAllowedAlignmentsStaticStr);
    control(IDC_CUSTOMIZE_CHECK).setText(SMapSpecsPlayerSpecsPageText::kCustomizeCheckStr);
    control(IDC_RANDOM_TOWN_CHECK).setText(SMapSpecsPlayerSpecsPageText::kRandomTownCheckStr);
    control(IDC_CASTLE_CHECK).setText(SMapSpecsPlayerSpecsPageText::kCastleCheckStr);
    control(IDC_RAMPART_CHECK).setText(SMapSpecsPlayerSpecsPageText::kRampartCheckStr);
    control(IDC_TOWER_CHECK).setText(SMapSpecsPlayerSpecsPageText::kTowerCheckStr);
    control(IDC_INFERNO_CHECK).setText(SMapSpecsPlayerSpecsPageText::kInfernoCheckStr);
    control(IDC_NECROPOLIS_CHECK).setText(SMapSpecsPlayerSpecsPageText::kNecropolisCheckStr);
    control(IDC_DUNGEON_CHECK).setText(SMapSpecsPlayerSpecsPageText::kDungeonCheckStr);
    control(IDC_STRONGHOLD_CHECK).setText(SMapSpecsPlayerSpecsPageText::kStrongholdCheckStr);
    control(IDC_FORTRESS_CHECK).setText(SMapSpecsPlayerSpecsPageText::kFortressCheckStr);
    control(IDC_CONFLUX_CHECK).setText(SMapSpecsPlayerSpecsPageText::kConfluxCheckStr);
    if (g_installedGameContext != GAME_CONTEXT_COMPLETE)
        control(IDC_CONFLUX_CHECK).show(false);

    _m_bModified = false;
    _m_intPlayers = _m_newMap.getPlayers();
    u32 player = 0;
    while (player < kNumPlayers && !_m_intPlayers[player].getBPresent())
        player++;
    if (player < kNumPlayers) {
        _m_curPlayer = TPlayer(player);
        _m_numHumanPlayable = 0;
        _m_abCanGenerateHero = _m_newMap.getAvailableHeroOwnersMask();
        for (player = 0; player < kNumPlayers; player++) {
            if (_m_intPlayers[player].getBHumanPlayable())
                _m_numHumanPlayable++;
            if (_m_intPlayers[player].getBGenerateHero())
                _m_abCanGenerateHero.set(player, true);
        }
    } else
        _m_curPlayer = ePlayerNone;

    Page::onInit();

    if (_m_curPlayer != ePlayerNone) {
        for (player = 0; player < kNumPlayers; player++) {
            if (_m_intPlayers[player].getBPresent()) {
                i32 index = _m_playerCombo.add(akPlayerTraits[player].m_pName);
                _m_playerCombo.setItemData(index, player);
            }
        }
        _m_playerCombo.select(_m_playerCombo.itemWith(_m_curPlayer));
        for (u32 behaviorType = 0; behaviorType < TPlayerInfo::s_kNumBehaviorTypes; behaviorType++) {
            i32 index = _m_behaviorCombo.add(getBehaviorTypeName(TPlayerInfo::TBehaviorType(behaviorType)));
            _m_behaviorCombo.setItemData(index, behaviorType);
        }
        _setPlayerInfo();
    } else {
        _m_playerCombo.select(_m_playerCombo.add(kNoPlayersOnMapStr));
        for (dialogs::Control* pControl : children())
            pControl->enable(false);
    }
}

// Write the players into the map being edited. The general page may just have
// deleted the underground there. A main town that was in it goes too, which the
// original forgot: it read freed memory when it saved the map.
// Retail bug: a player who had all towns and heroes in the deleted underground
// stays a player of the map.
void TMapSpecsPlayerSpecsPage::onOK()
{
    Page::onOK();
    if (_m_curPlayer != ePlayerNone) {
        _retrievePlayerInfo();
        if (!_m_newMap.isTwoLayer()) {
            for (TPlayerInfo& playerInfo : _m_intPlayers) {
                if (playerInfo.getBHasMainTown() && playerInfo.getMainTownRef().getBSecondLayer())
                    playerInfo.clearMainTown();
            }
        }
        _m_newMap.setPlayers(_m_intPlayers);
    }
    _m_bModified = _m_bModified || !(_m_newMap.getPlayers() == _m_oldMap.getPlayers());
}

void TMapSpecsPlayerSpecsPage::OnSelChangePlayerCombo()
{
    _retrievePlayerInfo();
    _m_curPlayer = TPlayer(_m_playerCombo.itemData(_m_playerCombo.selected()));
    _setPlayerInfo();
}

void TMapSpecsPlayerSpecsPage::OnGenerateHeroCheck()
{
    assert(_m_curPlayer != ePlayerNone);
    assert(_m_abCanGenerateHero[_m_curPlayer]);
}

// A main town selects the first listed town; before Armageddon's Blade it
// always generates a hero.
void TMapSpecsPlayerSpecsPage::OnHasMainTownCheck()
{
    if (_m_hasMainTownCheck.check()) {
        _m_mainTownCombo.enable();
        _m_mainTownCombo.select(0);
        OnSelChangeMainTownCombo();
        if (_m_newMap.getVersion() < GAME_VERSION_AB)
            _m_generateHeroCheck.setCheck(1);
    } else {
        if (_m_abCanGenerateHero[_m_curPlayer]) {
            _m_generateHeroCheck.setCheck(0);
            _m_generateHeroCheck.enable(false);
        }
        _m_mainTownCombo.select(-1);
        _m_mainTownCombo.enable(false);
    }
}

// From Armageddon's Blade on, a main town with a visiting hero cannot
// generate one.
void TMapSpecsPlayerSpecsPage::OnSelChangeMainTownCombo()
{
    if (_m_newMap.getVersion() >= GAME_VERSION_AB && _m_abCanGenerateHero[_m_curPlayer]) {
        const TMapObjectRef& ref = _m_aTownRef[_m_mainTownCombo.itemData(_m_mainTownCombo.selected())];
        const TTown* pTown = dynamic_cast<const TTown*>(&_m_newMap.getLayer(ref.getBSecondLayer()).getObject(ref.getObjectID()));
        if (pTown->getPVisitingHero() != NULL) {
            _m_generateHeroCheck.setCheck(0);
            _m_generateHeroCheck.enable(false);
        } else
            _m_generateHeroCheck.enable();
    }
}

// Keep at least one human-playable player, and a player playable by
// someone.
void TMapSpecsPlayerSpecsPage::OnHumanPlayableCheck()
{
    if (!_m_humanPlayableCheck.check()) {
        if (--_m_numHumanPlayable == 0) {
            u32 player = 0;
            while (!_m_intPlayers[player].getBPresent())
                player++;
            if (player == _m_curPlayer)
                _m_humanPlayableCheck.setCheck(1);
            else
                _m_intPlayers[player].setBHumanPlayable(true);
            _m_numHumanPlayable++;
        }
        if (!_m_humanPlayableCheck.check() && !_m_computerPlayableCheck.check()) {
            _m_computerPlayableCheck.setCheck(1);
            OnComputerPlayableCheck();
        }
    } else
        _m_numHumanPlayable++;
}

// The behaviour applies only to a computer-playable player; turning it on
// selects the behaviour whose item data is 0, random.
// Retail bug: the check is always gray and a click does not change it, but the
// click still sets the behaviour to random.
void TMapSpecsPlayerSpecsPage::OnComputerPlayableCheck()
{
#if HOMM3_FIX_BUGS
    // The check stays gray whatever the click.
    if (_m_computerPlayableCheck.check() == 2)
        return;
#endif
    if (!_m_computerPlayableCheck.check()) {
        if (!_m_humanPlayableCheck.check()) {
            _m_humanPlayableCheck.setCheck(1);
            OnHumanPlayableCheck();
        }
        _m_behaviorStatic.enable(false);
        _m_behaviorCombo.select(-1);
        _m_behaviorCombo.enable(false);
    } else {
        _m_behaviorStatic.enable();
        _m_behaviorCombo.enable();
        _m_behaviorCombo.select(_m_behaviorCombo.itemWith(0));
    }
}

void TMapSpecsPlayerSpecsPage::OnCustomizeCheck()
{
    if (_m_customizeCheck.check()) {
        if (!_m_bCustomTownTypes) {
            _enableCustomTownTypes(true);
            if (_m_numTownTypes == 0)
                _m_pParentSheet->onDisableOK();
        }
    } else if (_m_bCustomTownTypes) {
        if (_m_numTownTypes == 0)
            _m_pParentSheet->onEnableOK();
        _enableCustomTownTypes(false);
    }
}

// A random town allows every type and locks the type checks; clearing it
// unlocks them with every type still checked.
void TMapSpecsPlayerSpecsPage::OnRandomTownCheck()
{
    i32 townType;
    if (_m_randomTownCheck.check()) {
        if (!_m_townTypes.m_bRandom) {
            if (_m_numTownTypes == 0)
                _m_pParentSheet->onEnableOK();
            for (townType = 0; townType < kNumTownTypes; townType++) {
                _m_townTypes.m_mask.set(townType, true);
                _townTypeCheck(townType).setCheck(1);
                _townTypeCheck(townType).enable(false);
            }
            _m_numTownTypes = kNumTownTypes;
            _m_townTypes.m_bRandom = true;
        }
    } else if (_m_townTypes.m_bRandom) {
        for (townType = 0; townType < kNumTownTypes; townType++)
            _townTypeCheck(townType).enable();
        _m_townTypes.m_bRandom = false;
    }
}
