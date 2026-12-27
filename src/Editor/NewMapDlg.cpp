// The new map dialog. The generate check grows the window to show the random
// map settings below it; the player and team combo boxes offer only the
// counts that still fit beside the human players chosen. OK resolves every
// random setting before it hands them to the map document.
#include "Editor/NewMapDlg.h"
#include "terrain.h"

#include <string>

#include "gamecontext.h"
#include "Platform/Random.h"
#include "Editor/MapEditorText.h"
#include "Editor/Player.h"

// The dialog in dialog units without and with the random map
// settings. The collapsed one ends just below the generate check.
//
//     +------------------------------+-------------------------+
//     | version         [ OK     ]   |                         |
//     | map size        [ Cancel ]   |                         |
//     |                              |                         |
//     | [ ] two-level map            |                         |
//     | [ ] generate random map      |                         |
//     +------------------------------+ collapsed, 226 x 134    |
//     | players  human or computer [v]  computer only [v]      |
//     | teams    human or computer [v]  computer only [v]      |
//     | water    (o) random ( ) none ( ) normal ( ) islands    |
//     | monsters (o) random ( ) weak ( ) normal ( ) strong     |
//     +--------------------------------------------------------+
static const dialogs::Rect kCollapsedDialog{ 0, 0, 226, 134 };
static const dialogs::Rect kExpandedDialog{ 0, 0, 311, 272 };

namespace {
i32 getChosenCount(const dialogs::Combo& combo)
{
    return static_cast<i32>(combo.itemData(combo.selected()));
}

i32 addCount(dialogs::Combo& combo, const std::string& text, i32 count)
{
    const i32 index = combo.add(text);
    combo.setItemData(index, count);
    return index;
}

// Trim or extend a combo so that its last count is the given one. If the
// selected count goes, the last one is selected.
void limitCounts(dialogs::Combo& combo, i32 maxCount)
{
    while (combo.itemData(combo.count() - 1) > maxCount)
        combo.removeItem(combo.count() - 1);
    if (combo.selected() == -1)
        combo.select(combo.count() - 1);
    for (i32 count = static_cast<i32>(combo.itemData(combo.count() - 1)) + 1; count <= maxCount; ++count)
        addCount(combo, std::to_string(count), count);
}
}

TNewMapDlg::TNewMapDlg(const TMapDoc::TNewMapParams& params)
    : Dialog(TNewMapDlg::IDD),
      _m_size(params.m_size),
      _m_bTwoLevel(params.m_bTwoLayer),
      _m_version(params.m_version),
      _m_waterContent(0),
      _m_monsterStrength(0),
      _m_params(params)
{
    bindRadio(IDC_SIZE_36X36_RADIO, _m_size);
    bindCheck(IDC_TWO_LEVEL_MAP_CHECK, _m_bTwoLevel);
    bindRadio(IDC_VERSION_ROE_RADIO, _m_version);
    bindRadio(IDC_WATER_RANDOM_RADIO, _m_waterContent);
    bindRadio(IDC_MONSTER_RANDOM_RADIO, _m_monsterStrength);
    onSelect(IDC_HUMAN_PLAYERS_COMBO, &TNewMapDlg::OnSelchangeHumanPlayersCombo);
    onSelect(IDC_COMPUTER_PLAYERS_COMBO, &TNewMapDlg::OnSelchangeComputerPlayersCombo);
    onClick(IDC_GENERATE_RANDOM_MAP_CHECK, &TNewMapDlg::OnGenerateRandomMapCheck);
}

// Take the version, size and levels. For a random map, resolve each random
// choice: 1..8 human players, 1..that many human teams, 0..the free slots of
// computer players and 1..that many computer teams; no teams, or more teams
// than players, means a team per player. The water radios after random are
// the water kinds in order; the monster strength radios after random give
// -1, 0 and 1, and random picks one of them.
void TNewMapDlg::onOK()
{
    Dialog::onOK();
    _m_params.m_version = EGameVersion(_m_version);
    _m_params.m_size = TGameMap::TSize(_m_size);
    _m_params.m_bTwoLayer = _m_bTwoLevel != 0;
    if (!_m_randomMapCheck.check())
        return;
    i32 humanPlayerCount = getChosenCount(_m_humanPlayersCombo);
    i32 humanTeamCount = getChosenCount(_m_humanTeamsCombo);
    i32 computerPlayerCount = getChosenCount(_m_computerPlayersCombo);
    i32 computerTeamCount = getChosenCount(_m_computerTeamsCombo);
    if (humanPlayerCount == RMG_RANDOM_COUNT)
        humanPlayerCount = platform::msvcRand() % kNumPlayers + 1;
    if (humanTeamCount == RMG_RANDOM_COUNT)
        humanTeamCount = platform::msvcRand() % humanPlayerCount + 1;
    else if (humanTeamCount == RMG_NO_TEAMS || humanTeamCount > humanPlayerCount)
        humanTeamCount = humanPlayerCount;
    if (humanPlayerCount >= kNumPlayers) {
        computerTeamCount = 0;
        computerPlayerCount = 0;
    } else {
        if (computerPlayerCount == RMG_RANDOM_COUNT)
            computerPlayerCount = platform::msvcRand() % (kNumPlayers - humanPlayerCount + 1);
        else if (computerPlayerCount > kNumPlayers - humanPlayerCount)
            computerPlayerCount = kNumPlayers - humanPlayerCount;
        if (computerPlayerCount != 0) {
            if (computerTeamCount == RMG_RANDOM_COUNT)
                computerTeamCount = platform::msvcRand() % computerPlayerCount + 1;
            else if (computerTeamCount == RMG_NO_TEAMS || computerTeamCount > computerPlayerCount)
                computerTeamCount = computerPlayerCount;
        } else
            computerTeamCount = 0;
    }
    std::auto_ptr<TMapDoc::TRandomMapParams> pRandomMapParams(new TMapDoc::TRandomMapParams);
    pRandomMapParams->m_humanPlayerCount = humanPlayerCount;
    pRandomMapParams->m_humanTeamCount = humanTeamCount;
    pRandomMapParams->m_computerPlayerCount = computerPlayerCount;
    pRandomMapParams->m_computerTeamCount = computerTeamCount;
    pRandomMapParams->m_waterContent = _m_waterContent == 0 ? RMG_WATER_RANDOM : type_map_water(_m_waterContent - 1);
    pRandomMapParams->m_monsterStrength =
        _m_monsterStrength == 0 ? platform::msvcRand() % RMG_MONSTER_STRENGTH_COUNT - 1 : _m_monsterStrength - 2;
    _m_params.m_pRandomMapParams = pRandomMapParams;
}

// Without Armageddon's Blade installed, its version radio is disabled and
// the generate check hidden. Each count combo starts with "random" (item
// data -1): human players 1..8, computer players 0..7, and the team combos
// "none" (0, selected) and 1..7 for humans, 1..6 for computers.
void TNewMapDlg::onInit()
{
    const std::pair<i32, const char*> texts[] = {
        { IDOK, kOKStr },
        { IDCANCEL, kCancelStr },
        { IDC_VERSION_STATIC, SNewMapDlgText::kMapVersionStaticStr },
        { IDC_VERSION_ROE_RADIO, SNewMapDlgText::kRoERadioStr },
        { IDC_VERSION_AB_RADIO, SNewMapDlgText::kABRadioStr },
        { IDC_VERSION_SOD_RADIO, SNewMapDlgText::kSoDRadioStr },
        { IDC_MAP_SIZE_STATIC, SNewMapDlgText::kMapSizeStaticStr },
        { IDC_SIZE_36X36_RADIO, SNewMapDlgText::k36x36RadioStr },
        { IDC_SIZE_72X72_RADIO, SNewMapDlgText::k72x72RadioStr },
        { IDC_SIZE_108X108_RADIO, SNewMapDlgText::k108x108RadioStr },
        { IDC_SIZE_144X144_RADIO, SNewMapDlgText::k144x144RadioStr },
        { IDC_TWO_LEVEL_MAP_CHECK, SNewMapDlgText::kTwoLevelMapCheckStr },
        { IDC_GENERATE_RANDOM_MAP_CHECK, SNewMapDlgText::kGenerateRandomMapCheckStr },
        { IDC_NUMBER_OF_PLAYERS_STATIC, SNewMapDlgText::kNumberOfPlayersStaticStr },
        { IDC_HUMAN_PLAYERS_STATIC, SNewMapDlgText::kHumanOrComputerStaticStr },
        { IDC_COMPUTER_PLAYERS_STATIC, SNewMapDlgText::kComputerOnlyStaticStr },
        { IDC_NUM_TEAMS_STATIC, SNewMapDlgText::kNumberOfTeamsStaticStr },
        { IDC_HUMAN_TEAMS_STATIC, SNewMapDlgText::kHumanOrComputerStaticStr },
        { IDC_COMPUTER_TEAMS_STATIC, SNewMapDlgText::kComputerOnlyStaticStr },
        { IDC_WATER_CONTENT_STATIC, SNewMapDlgText::kWaterContentStaticStr },
        { IDC_WATER_RANDOM_RADIO, SNewMapDlgText::kWaterRandomRadioStr },
        { IDC_WATER_NONE_RADIO, SNewMapDlgText::kWaterNoneRadioStr },
        { IDC_WATER_NORMAL_RADIO, SNewMapDlgText::kWaterNormalRadioStr },
        { IDC_WATER_ISLANDS_RADIO, SNewMapDlgText::kWaterIslandsRadioStr },
        { IDC_MONSTER_STRENGTH_STATIC, SNewMapDlgText::kMonsterStrengthStaticStr },
        { IDC_MONSTER_RANDOM_RADIO, SNewMapDlgText::kMonsterRandomRadioStr },
        { IDC_MONSTER_WEAK_RADIO, SNewMapDlgText::kMonsterWeakRadioStr },
        { IDC_MONSTER_NORMAL_RADIO, SNewMapDlgText::kMonsterNormalRadioStr },
        { IDC_MONSTER_STRONG_RADIO, SNewMapDlgText::kMonsterStrongRadioStr },
    };
    setText(kNewMapCaptionStr);
    setRect(dialogs::toPixels(kCollapsedDialog));
    for (const auto& [id, text] : texts)
        control(id).setText(text);
    control(ID_HELP).remove();
    Dialog::onInit();
    if (!g_gameContextFeatures[g_installedGameContext].test(GAME_VERSION_AB)) {
        control(IDC_VERSION_AB_RADIO).enable(false);
        _m_randomMapCheck.show(false);
    }
    _m_humanPlayersCombo.select(addCount(_m_humanPlayersCombo, kRandomStr, RMG_RANDOM_COUNT));
    for (i32 count = 1; count <= kNumPlayers; ++count)
        addCount(_m_humanPlayersCombo, std::to_string(count), count);
    _m_computerPlayersCombo.select(addCount(_m_computerPlayersCombo, kRandomStr, RMG_RANDOM_COUNT));
    for (i32 count = 0; count <= kNumPlayers - 1; ++count)
        addCount(_m_computerPlayersCombo, std::to_string(count), count);
    addCount(_m_humanTeamsCombo, kRandomStr, RMG_RANDOM_COUNT);
    _m_humanTeamsCombo.select(addCount(_m_humanTeamsCombo, kSelNoneStr, RMG_NO_TEAMS));
    limitCounts(_m_humanTeamsCombo, kNumPlayers - 1);
    addCount(_m_computerTeamsCombo, kRandomStr, RMG_RANDOM_COUNT);
    _m_computerTeamsCombo.select(addCount(_m_computerTeamsCombo, kSelNoneStr, RMG_NO_TEAMS));
    limitCounts(_m_computerTeamsCombo, kNumPlayers - 2);
}

// Show or hide every control after the generate check up to the OK button,
// and resize the window.
void TNewMapDlg::OnGenerateRandomMapCheck()
{
    const bool bShow = _m_randomMapCheck.check() != 0;
    for (dialogs::Control* pControl = _m_randomMapCheck.next(); pControl->id() != IDOK; pControl = pControl->next())
        pControl->show(bShow);
    setRect(dialogs::toPixels(bShow ? kExpandedDialog : kCollapsedDialog));
}

// The players that are left beside the human ones. A random count allows the
// most.
i32 TNewMapDlg::_getMaxComputerPlayerCount() const
{
    const i32 humanPlayerCount = getChosenCount(_m_humanPlayersCombo);
    return humanPlayerCount != RMG_RANDOM_COUNT ? kNumPlayers - humanPlayerCount : kNumPlayers - 1;
}

// Trim or extend the other combos to the counts that fit: fewer human teams
// than human players, computer players up to the free slots, and fewer
// computer teams than computer players.
void TNewMapDlg::OnSelchangeHumanPlayersCombo()
{
    const i32 humanPlayerCount = getChosenCount(_m_humanPlayersCombo);
    limitCounts(_m_humanTeamsCombo, humanPlayerCount != RMG_RANDOM_COUNT ? humanPlayerCount - 1 : kNumPlayers - 1);
    limitCounts(_m_computerPlayersCombo, _getMaxComputerPlayerCount());
    OnSelchangeComputerPlayersCombo();
}

// Trim or extend the computer teams combo to fewer teams than computer
// players.
void TNewMapDlg::OnSelchangeComputerPlayersCombo()
{
    i32 computerPlayerCount = getChosenCount(_m_computerPlayersCombo);
    if (computerPlayerCount == RMG_RANDOM_COUNT)
        computerPlayerCount = _getMaxComputerPlayerCount();
    limitCounts(_m_computerTeamsCombo, computerPlayerCount > 0 ? computerPlayerCount - 1 : 0);
}
