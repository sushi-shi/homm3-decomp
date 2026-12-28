// The player page of the map specifications sheet. The player combo lists
// the present players; switching players stores the controls into the
// edited player and loads the next. A map keeps at least one human-playable
// player: unchecking the last one re-checks it, or makes the first present
// player human-playable. Before Armageddon's Blade a hero is always
// generated at the main town, and a town with a visiting hero cannot be the
// main town.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>
#include <iterator>

#include "gamecontext.h"
#include "videogamestate.h"
#include "Editor/GameObject.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapSpecsPlayerSpecsPage.h"
#include "Editor/Town.h"

void TMapSpecsPlayerSpecsPage::OnCastleCheck()
{
    _onTownTypeCheck(eTownCastle);
}

void TMapSpecsPlayerSpecsPage::OnRampartCheck()
{
    _onTownTypeCheck(eTownRampart);
}

void TMapSpecsPlayerSpecsPage::OnTowerCheck()
{
    _onTownTypeCheck(eTownTower);
}

void TMapSpecsPlayerSpecsPage::OnInfernoCheck()
{
    _onTownTypeCheck(eTownInferno);
}

void TMapSpecsPlayerSpecsPage::OnNecropolisCheck()
{
    _onTownTypeCheck(eTownNecropolis);
}

void TMapSpecsPlayerSpecsPage::OnDungeonCheck()
{
    _onTownTypeCheck(eTownDungeon);
}

void TMapSpecsPlayerSpecsPage::OnStrongholdCheck()
{
    _onTownTypeCheck(eTownStronghold);
}

void TMapSpecsPlayerSpecsPage::OnFortressCheck()
{
    _onTownTypeCheck(eTownFortress);
}

void TMapSpecsPlayerSpecsPage::OnConfluxCheck()
{
    _onTownTypeCheck(eTownConflux);
}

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
    : CPropertyPage(TMapSpecsPlayerSpecsPage::IDD),
      _m_pParentSheet(pParentSheet),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = kPlayerSpecsPageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

TMapSpecsPlayerSpecsPage::~TMapSpecsPlayerSpecsPage()
{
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
    _m_mainTownCombo.ResetContent();
    _m_aTownRef.clear();
    const set<TMapObjectRef>& townRefs = _m_newMap.getPlayerTownRefs(_m_curPlayer);
    _m_aTownRef.reserve(townRefs.size());
    copy(townRefs.begin(), townRefs.end(), back_inserter(_m_aTownRef));
    EGameVersion version = _m_newMap.getVersion();
    for (u32 i = 0; i < _m_aTownRef.size(); i++) {
        const TMapObjectRef& ref = _m_aTownRef[i];
        const TTown* pTown = dynamic_cast<const TTown*>(&_m_newMap.getLayer(ref.getBSecondLayer()).getObject(ref.getObjectID()));
        if (pTown->getPVisitingHero() == NULL || version >= GAME_VERSION_AB) {
            TTilePoint loc = _m_newMap.getLayer(ref.getBSecondLayer()).getObjectLoc(ref.getObjectID())
                             - pTown->getTriggerLoc();
            CString name;
            name.Format(kObjectAtLocationFmtStr, pTown->getTownTypeTraits().m_pName, loc.x(), loc.y(),
                        ref.getBSecondLayer());
            i32 index = _m_mainTownCombo.AddString(name);
            _m_mainTownCombo.SetItemData(index, i);
        }
    }

    const TMapObjectRef& mainTownRef = _m_intPlayers[_m_curPlayer].getMainTownRef();
    if (_m_intPlayers[_m_curPlayer].getBHasMainTown()) {
        _m_hasMainTownCheck.EnableWindow(TRUE);
        _m_hasMainTownCheck.SetCheck(BST_CHECKED);
        _m_mainTownCombo.EnableWindow(TRUE);
        i32 index;
        for (index = 0; _m_aTownRef[_m_mainTownCombo.GetItemData(index)] != mainTownRef; index++)
            ;
        _m_mainTownCombo.SetCurSel(index);
        const TTown* pMainTown = dynamic_cast<const TTown*>(
            &_m_newMap.getLayer(mainTownRef.getBSecondLayer()).getObject(mainTownRef.getObjectID()));
        if (_m_abCanGenerateHero[_m_curPlayer] && pMainTown->getPVisitingHero() == NULL) {
            _m_generateHeroCheck.EnableWindow(TRUE);
            _m_generateHeroCheck.SetCheck(_m_intPlayers[_m_curPlayer].getBGenerateHero());
            if (version < GAME_VERSION_AB)
                _m_generateHeroCheck.EnableWindow(FALSE);
        } else {
            _m_generateHeroCheck.EnableWindow(FALSE);
            _m_generateHeroCheck.SetCheck(BST_UNCHECKED);
        }
    } else {
        _m_hasMainTownCheck.EnableWindow(_m_mainTownCombo.GetCount() > 0);
        _m_hasMainTownCheck.SetCheck(BST_UNCHECKED);
        _m_mainTownCombo.SetCurSel(-1);
        _m_mainTownCombo.EnableWindow(FALSE);
        _m_generateHeroCheck.EnableWindow(FALSE);
        _m_generateHeroCheck.SetCheck(BST_UNCHECKED);
    }

    _m_humanPlayableCheck.SetCheck(_m_intPlayers[_m_curPlayer].getBHumanPlayable());
    _m_computerPlayableCheck.SetCheck(BST_INDETERMINATE);
    _m_behaviorStatic.EnableWindow(TRUE);
    _m_behaviorCombo.EnableWindow(TRUE);
    i32 index;
    for (index = 0; _m_behaviorCombo.GetItemData(index) != _m_intPlayers[_m_curPlayer].getBehaviorType(); index++)
        ;
    _m_behaviorCombo.SetCurSel(index);

    _m_customTownTypes = _m_intPlayers[_m_curPlayer].getTownTypes();
    _m_defaultTownTypes = _m_newMap.getDefaultTownTypes(_m_curPlayer);
    _m_customizeCheck.SetCheck(_m_intPlayers[_m_curPlayer].getBCustomTownTypes());
    _enableCustomTownTypes(_m_intPlayers[_m_curPlayer].getBCustomTownTypes());
    if (version < GAME_VERSION_SOD)
        _m_customizeCheck.EnableWindow(FALSE);
}

// Store the controls into the current player. The behaviour is kept only
// for a player the map lets the computer play (a flag the page never
// changes), and the custom town types only while customized.
void TMapSpecsPlayerSpecsPage::_retrievePlayerInfo()
{
    assert(_m_curPlayer != ePlayerNone);
    assert(_m_intPlayers[_m_curPlayer].getBPresent());
    TPlayerInfo& playerInfo = _m_intPlayers[_m_curPlayer];
    playerInfo.setBHumanPlayable(_m_humanPlayableCheck.GetCheck() != 0);
    if (playerInfo.getBComputerPlayable())
        playerInfo.setBehaviorType(TPlayerInfo::TBehaviorType(_m_behaviorCombo.GetItemData(_m_behaviorCombo.GetCurSel())));
    else
        playerInfo.setBehaviorType(TPlayerInfo::eBehaviorRandom);
    if (_m_hasMainTownCheck.GetCheck()) {
        playerInfo.setMainTown(_m_aTownRef[_m_mainTownCombo.GetItemData(_m_mainTownCombo.GetCurSel())]);
        playerInfo.setBGenerateHero(_m_generateHeroCheck.GetCheck() != 0);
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
    if (_m_aTownTypeChecks[townType].GetCheck()) {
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
    _m_randomTownCheck.EnableWindow(bCustom);
    i32 townType;
    for (townType = 0; townType < kNumTownTypes; townType++)
        _m_aTownTypeChecks[townType].EnableWindow(_m_bCustomTownTypes);
    if (_m_townTypes.m_bRandom) {
        _m_randomTownCheck.SetCheck(BST_CHECKED);
        for (townType = 0; townType < kNumTownTypes; townType++) {
            _m_townTypes.m_mask.set(townType, true);
            _m_aTownTypeChecks[townType].SetCheck(BST_CHECKED);
            if (_m_bCustomTownTypes)
                _m_aTownTypeChecks[townType].EnableWindow(FALSE);
        }
    } else {
        _m_randomTownCheck.SetCheck(BST_UNCHECKED);
        for (townType = 0; townType < kNumTownTypes; townType++)
            _m_aTownTypeChecks[townType].SetCheck(_m_townTypes.m_mask[townType]);
    }
    _m_numTownTypes = _m_townTypes.m_mask.count();
}

void TMapSpecsPlayerSpecsPage::DoDataExchange(CDataExchange* pDX)
{
    CPropertyPage::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_CUSTOMIZE_CHECK, _m_customizeCheck);
    DDX_Control(pDX, IDC_RANDOM_TOWN_CHECK, _m_randomTownCheck);
    DDX_Control(pDX, IDC_HAS_MAIN_TOWN_CHECK, _m_hasMainTownCheck);
    DDX_Control(pDX, IDC_BEHAVIOR_COMBO, _m_behaviorCombo);
    DDX_Control(pDX, IDC_BEHAVIOR_STATIC, _m_behaviorStatic);
    DDX_Control(pDX, IDC_COMPUTER_PLAYABLE_CHECK, _m_computerPlayableCheck);
    DDX_Control(pDX, IDC_HUMAN_PLAYABLE_CHECK, _m_humanPlayableCheck);
    DDX_Control(pDX, IDC_MAIN_TOWN_COMBO, _m_mainTownCombo);
    DDX_Control(pDX, IDC_GENERATE_HERO_CHECK, _m_generateHeroCheck);
    DDX_Control(pDX, IDC_PLAYER_COMBO, _m_playerCombo);
    for (i32 townType = 0; townType < kNumTownTypes; townType++)
        DDX_Control(pDX, g_townTypeCheckIds[townType], _m_aTownTypeChecks[townType]);
}

BEGIN_MESSAGE_MAP(TMapSpecsPlayerSpecsPage, CPropertyPage)
    ON_CBN_SELCHANGE(IDC_PLAYER_COMBO, OnSelChangePlayerCombo)
    ON_BN_CLICKED(IDC_GENERATE_HERO_CHECK, OnGenerateHeroCheck)
    ON_BN_CLICKED(IDC_HUMAN_PLAYABLE_CHECK, OnHumanPlayableCheck)
    ON_BN_CLICKED(IDC_COMPUTER_PLAYABLE_CHECK, OnComputerPlayableCheck)
    ON_BN_CLICKED(IDC_HAS_MAIN_TOWN_CHECK, OnHasMainTownCheck)
    ON_CBN_SELCHANGE(IDC_MAIN_TOWN_COMBO, OnSelChangeMainTownCombo)
    ON_BN_CLICKED(IDC_CUSTOMIZE_CHECK, OnCustomizeCheck)
    ON_BN_CLICKED(IDC_RANDOM_TOWN_CHECK, OnRandomTownCheck)
    ON_BN_CLICKED(IDC_CASTLE_CHECK, OnCastleCheck)
    ON_BN_CLICKED(IDC_RAMPART_CHECK, OnRampartCheck)
    ON_BN_CLICKED(IDC_TOWER_CHECK, OnTowerCheck)
    ON_BN_CLICKED(IDC_INFERNO_CHECK, OnInfernoCheck)
    ON_BN_CLICKED(IDC_NECROPOLIS_CHECK, OnNecropolisCheck)
    ON_BN_CLICKED(IDC_DUNGEON_CHECK, OnDungeonCheck)
    ON_BN_CLICKED(IDC_STRONGHOLD_CHECK, OnStrongholdCheck)
    ON_BN_CLICKED(IDC_FORTRESS_CHECK, OnFortressCheck)
    ON_BN_CLICKED(IDC_CONFLUX_CHECK, OnConfluxCheck)
END_MESSAGE_MAP()

// Name the controls (the Conflux check is hidden unless the installed game
// is the Complete edition), copy the map's players and count the
// human-playable ones. A player that already
// generates a hero may keep doing so. On a map without players the combo
// says so and every control is disabled.
BOOL TMapSpecsPlayerSpecsPage::OnInitDialog()
{
    GetDlgItem(IDC_PLAYER_STATIC)->SetWindowText(SMapSpecsPlayerSpecsPageText::kPlayerStaticStr);
    GetDlgItem(IDC_HAS_MAIN_TOWN_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kHasMainTownCheckStr);
    GetDlgItem(IDC_GENERATE_HERO_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kGenerateHeroCheckStr);
    GetDlgItem(IDC_PLAYABILITY_STATIC)->SetWindowText(SMapSpecsPlayerSpecsPageText::kPlayabilityStaticStr);
    GetDlgItem(IDC_HUMAN_PLAYABLE_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kHumanPlayableCheckStr);
    GetDlgItem(IDC_COMPUTER_PLAYABLE_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kComputerPlayableCheckStr);
    GetDlgItem(IDC_BEHAVIOR_STATIC)->SetWindowText(SMapSpecsPlayerSpecsPageText::kBehaviorStaticStr);
    GetDlgItem(IDC_ALLOWED_ALIGNMENTS_STATIC)->SetWindowText(SMapSpecsPlayerSpecsPageText::kAllowedAlignmentsStaticStr);
    GetDlgItem(IDC_CUSTOMIZE_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kCustomizeCheckStr);
    GetDlgItem(IDC_RANDOM_TOWN_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kRandomTownCheckStr);
    GetDlgItem(IDC_CASTLE_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kCastleCheckStr);
    GetDlgItem(IDC_RAMPART_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kRampartCheckStr);
    GetDlgItem(IDC_TOWER_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kTowerCheckStr);
    GetDlgItem(IDC_INFERNO_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kInfernoCheckStr);
    GetDlgItem(IDC_NECROPOLIS_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kNecropolisCheckStr);
    GetDlgItem(IDC_DUNGEON_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kDungeonCheckStr);
    GetDlgItem(IDC_STRONGHOLD_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kStrongholdCheckStr);
    GetDlgItem(IDC_FORTRESS_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kFortressCheckStr);
    GetDlgItem(IDC_CONFLUX_CHECK)->SetWindowText(SMapSpecsPlayerSpecsPageText::kConfluxCheckStr);
    if (g_installedGameContext != GAME_CONTEXT_COMPLETE)
        GetDlgItem(IDC_CONFLUX_CHECK)->ShowWindow(SW_HIDE);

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

    CPropertyPage::OnInitDialog();

    if (_m_curPlayer != ePlayerNone) {
        for (player = 0; player < kNumPlayers; player++) {
            if (_m_intPlayers[player].getBPresent()) {
                i32 index = _m_playerCombo.AddString(akPlayerTraits[player].m_pName);
                _m_playerCombo.SetItemData(index, player);
            }
        }
        i32 index;
        for (index = 0; _m_playerCombo.GetItemData(index) != _m_curPlayer; index++)
            ;
        _m_playerCombo.SetCurSel(index);
        for (u32 behaviorType = 0; behaviorType < TPlayerInfo::s_kNumBehaviorTypes; behaviorType++) {
            index = _m_behaviorCombo.AddString(getBehaviorTypeName(TPlayerInfo::TBehaviorType(behaviorType)));
            _m_behaviorCombo.SetItemData(index, behaviorType);
        }
        _setPlayerInfo();
    } else {
        _m_playerCombo.SetCurSel(_m_playerCombo.AddString(kNoPlayersOnMapStr));
        for (CWnd* pWnd = GetWindow(GW_CHILD); pWnd != NULL; pWnd = pWnd->GetWindow(GW_HWNDNEXT))
            pWnd->EnableWindow(FALSE);
    }
    return TRUE;
}

// Store the players in the map being edited.
//
// Retail bug: they may name main towns of an underground that the general page
// has just deleted (TMapSpecsGeneralPage::OnOK).
void TMapSpecsPlayerSpecsPage::OnOK()
{
    CPropertyPage::OnOK();
    if (_m_curPlayer != ePlayerNone) {
        _retrievePlayerInfo();
        _m_newMap.setPlayers(_m_intPlayers);
    }
    _m_bModified = _m_bModified || !(_m_newMap.getPlayers() == _m_oldMap.getPlayers());
}

void TMapSpecsPlayerSpecsPage::OnSelChangePlayerCombo()
{
    _retrievePlayerInfo();
    _m_curPlayer = TPlayer(_m_playerCombo.GetItemData(_m_playerCombo.GetCurSel()));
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
    if (_m_hasMainTownCheck.GetCheck()) {
        _m_mainTownCombo.EnableWindow(TRUE);
        _m_mainTownCombo.SetCurSel(0);
        OnSelChangeMainTownCombo();
        if (_m_newMap.getVersion() < GAME_VERSION_AB)
            _m_generateHeroCheck.SetCheck(BST_CHECKED);
    } else {
        if (_m_abCanGenerateHero[_m_curPlayer]) {
            _m_generateHeroCheck.SetCheck(BST_UNCHECKED);
            _m_generateHeroCheck.EnableWindow(FALSE);
        }
        _m_mainTownCombo.SetCurSel(-1);
        _m_mainTownCombo.EnableWindow(FALSE);
    }
}

// From Armageddon's Blade on, a main town with a visiting hero cannot
// generate one.
void TMapSpecsPlayerSpecsPage::OnSelChangeMainTownCombo()
{
    if (_m_newMap.getVersion() >= GAME_VERSION_AB && _m_abCanGenerateHero[_m_curPlayer]) {
        const TMapObjectRef& ref = _m_aTownRef[_m_mainTownCombo.GetItemData(_m_mainTownCombo.GetCurSel())];
        const TTown* pTown = dynamic_cast<const TTown*>(&_m_newMap.getLayer(ref.getBSecondLayer()).getObject(ref.getObjectID()));
        if (pTown->getPVisitingHero() != NULL) {
            _m_generateHeroCheck.SetCheck(BST_UNCHECKED);
            _m_generateHeroCheck.EnableWindow(FALSE);
        } else
            _m_generateHeroCheck.EnableWindow(TRUE);
    }
}

// Keep at least one human-playable player, and a player playable by
// someone.
void TMapSpecsPlayerSpecsPage::OnHumanPlayableCheck()
{
    if (!_m_humanPlayableCheck.GetCheck()) {
        if (--_m_numHumanPlayable == 0) {
            u32 player = 0;
            while (!_m_intPlayers[player].getBPresent())
                player++;
            if (player == _m_curPlayer)
                _m_humanPlayableCheck.SetCheck(BST_CHECKED);
            else
                _m_intPlayers[player].setBHumanPlayable(true);
            _m_numHumanPlayable++;
        }
        if (!_m_humanPlayableCheck.GetCheck() && !_m_computerPlayableCheck.GetCheck()) {
            _m_computerPlayableCheck.SetCheck(BST_CHECKED);
            OnComputerPlayableCheck();
        }
    } else
        _m_numHumanPlayable++;
}

// The behaviour applies only to a computer-playable player; turning it on
// selects the behaviour whose item data is 0, random.
//
// Retail bug: the check is always gray and a click does not change it, but
// the click still sets the behaviour to random.
void TMapSpecsPlayerSpecsPage::OnComputerPlayableCheck()
{
#if HOMM3_FIX_BUGS
    // The check stays gray whatever the click.
    if (_m_computerPlayableCheck.GetCheck() == BST_INDETERMINATE)
        return;
#endif
    if (!_m_computerPlayableCheck.GetCheck()) {
        if (!_m_humanPlayableCheck.GetCheck()) {
            _m_humanPlayableCheck.SetCheck(BST_CHECKED);
            OnHumanPlayableCheck();
        }
        _m_behaviorStatic.EnableWindow(FALSE);
        _m_behaviorCombo.SetCurSel(-1);
        _m_behaviorCombo.EnableWindow(FALSE);
    } else {
        _m_behaviorStatic.EnableWindow(TRUE);
        _m_behaviorCombo.EnableWindow(TRUE);
        i32 index;
        for (index = 0; _m_behaviorCombo.GetItemData(index) != 0; index++)
            ;
        _m_behaviorCombo.SetCurSel(index);
    }
}

void TMapSpecsPlayerSpecsPage::OnCustomizeCheck()
{
    if (_m_customizeCheck.GetCheck()) {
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
    if (_m_randomTownCheck.GetCheck()) {
        if (!_m_townTypes.m_bRandom) {
            if (_m_numTownTypes == 0)
                _m_pParentSheet->onEnableOK();
            for (townType = 0; townType < kNumTownTypes; townType++) {
                _m_townTypes.m_mask.set(townType, true);
                _m_aTownTypeChecks[townType].SetCheck(BST_CHECKED);
                _m_aTownTypeChecks[townType].EnableWindow(FALSE);
            }
            _m_numTownTypes = kNumTownTypes;
            _m_townTypes.m_bRandom = true;
        }
    } else if (_m_townTypes.m_bRandom) {
        for (townType = 0; townType < kNumTownTypes; townType++)
            _m_aTownTypeChecks[townType].EnableWindow(TRUE);
        _m_townTypes.m_bRandom = false;
    }
}
