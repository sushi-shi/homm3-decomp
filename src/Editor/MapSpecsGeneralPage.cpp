// The general page of the map specifications sheet. Applying the sheet
// without the underground level asks before deleting it. A map's version
// can only rise, and only to versions the installed game supports. A new
// underground level is painted rock. A hero level limit of 0 means none.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <stdio.h>
#include <string>

#include "gamecontext.h"
#include "terrainplacement.h"
#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/FormattedString.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapSpecsGeneralPage.h"

namespace {
// One layer of the map as the terrain placement's map.
class TTerrainPlacementMapAdapter : public TTerrainPlacementOp::TAbstractMap {
public:
    TTerrainPlacementMapAdapter(TGameMap* pMap, bool bSecondLayer) : _m_pMap(pMap), _m_bSecondLayer(bSecondLayer) {}

    virtual void setTileInfo(const TTilePoint& loc, const TTileInfo& tile);
    virtual void setTileNum(const TTilePoint& loc, u32 frame);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileInfo(const TTilePoint& loc) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& loc) const;
    virtual u32 getTileNum(const TTilePoint& loc) const;

private:
    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
};

void TTerrainPlacementMapAdapter::setTileInfo(const TTilePoint& loc, const TTileInfo& tile)
{
    TGameMap* pMap = _m_pMap;
    TGameMap::TLayer* pLayer = pMap->getPLayer(_m_bSecondLayer);
    TGameMap::TLayer::TCell* pCell = pLayer->getPCell(loc.x(), loc.y());
    pCell->setTerrainType(tile.m_terrain);
    pCell->setTileNum(tile.m_frame);
    pCell->setBHFlipped(tile.m_flipX);
    pCell->setBVFlipped(tile.m_flipY);
}

void TTerrainPlacementMapAdapter::setTileNum(const TTilePoint& loc, u32 frame)
{
    TGameMap* pMap = _m_pMap;
    TGameMap::TLayer* pLayer = pMap->getPLayer(_m_bSecondLayer);
    pLayer->getPCell(loc.x(), loc.y())->setTileNum(frame);
}

TTilePoint TTerrainPlacementMapAdapter::getDimensions() const
{
    return TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
}

TTerrainPlacementOp::TAbstractMap::TTileInfo TTerrainPlacementMapAdapter::getTileInfo(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    const TGameMap::TLayer::TCell& cell = layer.getCell(loc.x(), loc.y());
    return TTileInfo(cell.getTerrainType(), cell.getTileNum(),
                     cell.getBHFlipped(), cell.getBVFlipped());
}

TTerrainType TTerrainPlacementMapAdapter::getTileTerrainType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTerrainType();
}

u32 TTerrainPlacementMapAdapter::getTileNum(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTileNum();
}
}

TMapSpecsGeneralPage::TMapSpecsGeneralPage(const TGameMap& oldMap, TGameMap& newMap, i32 specialTileFrequency)
    : CPropertyPage(TMapSpecsGeneralPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_specialTileFrequency(specialTileFrequency),
      _m_bModified(false)
{
    _m_difficulty = -1;
    _m_description = _T("");
    _m_name = _T("");
    _m_bTwoLevel = FALSE;
    _m_version = -1;
    m_psp.pszTitle = m_strCaption = kGeneralPageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

TMapSpecsGeneralPage::~TMapSpecsGeneralPage()
{
}

void TMapSpecsGeneralPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_VERSION_ROE_RADIO, _m_roeRadio);
    DDX_Control(pDX, IDC_HERO_LEVEL_SPIN, _m_heroLevelSpin);
    DDX_Control(pDX, IDC_HERO_LEVEL_EDIT, _m_heroLevelEdit);
    DDX_Control(pDX, IDC_LIMIT_HERO_LEVEL_CHECK, _m_limitHeroLevelCheck);
    DDX_Control(pDX, IDC_MAP_DESCRIPTION_EDIT, _m_descriptionEdit);
    DDX_Control(pDX, IDC_MAP_NAME_EDIT, _m_nameEdit);
    DDX_Radio(pDX, IDC_DIFFICULTY_EASY_RADIO, _m_difficulty);
    DDX_Text(pDX, IDC_MAP_DESCRIPTION_EDIT, _m_description);
    DDX_Text(pDX, IDC_MAP_NAME_EDIT, _m_name);
    DDX_Check(pDX, IDC_TWO_LEVEL_MAP_CHECK, _m_bTwoLevel);
    DDX_Radio(pDX, IDC_VERSION_ROE_RADIO, _m_version);
    DDX_Control(pDX, IDC_VERSION_AB_RADIO, _m_abRadio);
}

BEGIN_MESSAGE_MAP(TMapSpecsGeneralPage, CPropertyPage)
    ON_EN_KILLFOCUS(IDC_HERO_LEVEL_EDIT, OnKillFocusHeroLevelEdit)
    ON_BN_CLICKED(IDC_LIMIT_HERO_LEVEL_CHECK, OnLimitHeroLevelCheck)
END_MESSAGE_MAP()

// Show the map's settings. A version radio below the map's version is
// disabled, as is the Armageddon's Blade radio when the installed game
// lacks it; before Armageddon's Blade the hero level cannot be limited.
BOOL TMapSpecsGeneralPage::OnInitDialog()
{
    GetDlgItem(IDC_DIFFICULTY_STATIC)->SetWindowText(SMapSpecsGeneralPageText::kDifficultyStaticStr);
    GetDlgItem(IDC_DIFFICULTY_EASY_RADIO)->SetWindowText(SMapSpecsGeneralPageText::kEasyRadioStr);
    GetDlgItem(IDC_DIFFICULTY_NORMAL_RADIO)->SetWindowText(SMapSpecsGeneralPageText::kNormalRadioStr);
    GetDlgItem(IDC_DIFFICULTY_TOUGH_RADIO)->SetWindowText(SMapSpecsGeneralPageText::kToughRadioStr);
    GetDlgItem(IDC_DIFFICULTY_EXPERT_RADIO)->SetWindowText(SMapSpecsGeneralPageText::kExpertRadioStr);
    GetDlgItem(IDC_DIFFICULTY_IMPOSSIBLE_RADIO)->SetWindowText(SMapSpecsGeneralPageText::kImpossibleRadioStr);
    GetDlgItem(IDC_TWO_LEVEL_MAP_CHECK)->SetWindowText(SMapSpecsGeneralPageText::kTwoLevelMapCheckStr);
    GetDlgItem(IDC_LIMIT_HERO_LEVEL_CHECK)->SetWindowText(SMapSpecsGeneralPageText::kLimitHeroLevelCheckStr);
    GetDlgItem(IDC_MAP_NAME_STATIC)->SetWindowText(SMapSpecsGeneralPageText::kMapNameStaticStr);
    GetDlgItem(IDC_MAP_DESCRIPTION_STATIC)->SetWindowText(SMapSpecsGeneralPageText::kDescriptionStaticStr);
    GetDlgItem(IDC_VERSION_STATIC)->SetWindowText(SMapSpecsGeneralPageText::kMapVersionStaticStr);
    GetDlgItem(IDC_VERSION_ROE_RADIO)->SetWindowText(SMapSpecsGeneralPageText::kRoERadioStr);
    GetDlgItem(IDC_VERSION_AB_RADIO)->SetWindowText(SMapSpecsGeneralPageText::kABRadioStr);
    GetDlgItem(IDC_VERSION_SOD_RADIO)->SetWindowText(SMapSpecsGeneralPageText::kSoDRadioStr);
    _m_bModified = false;
    _m_version = _m_newMap.getVersion();
    _m_difficulty = _m_newMap.getDifficulty();
    _m_bTwoLevel = _m_newMap.isTwoLayer();
    _m_name = _m_newMap.getName().c_str();
    _m_description = _m_newMap.getDesc().c_str();
    _m_description.Replace("\n", "\r\n");
    CPropertyPage::OnInitDialog();
    if (_m_version > GAME_VERSION_ROE)
        _m_roeRadio.EnableWindow(FALSE);
    else if (!g_gameContextFeatures[g_installedGameContext].test(GAME_VERSION_AB))
        _m_abRadio.EnableWindow(FALSE);
    if (_m_version > GAME_VERSION_AB)
        _m_abRadio.EnableWindow(FALSE);
    _m_nameEdit.LimitText(s_kMaxNameLen);
    _m_descriptionEdit.LimitText(s_kMaxDescLen);
    _m_heroLevelEdit.LimitText(TDigits<s_kMaxHeroLevel>::getDigits());
    _m_heroLevelSpin.SetRange(1, s_kMaxHeroLevel);
    if (_m_newMap.getMaxHeroLevel() == MAP_NO_HERO_LEVEL_LIMIT) {
        _m_limitHeroLevelCheck.SetCheck(BST_UNCHECKED);
        _m_heroLevelEdit.EnableWindow(FALSE);
        _m_heroLevelSpin.EnableWindow(FALSE);
        _m_heroLevelEdit.SetWindowText("");
    } else {
        _m_limitHeroLevelCheck.SetCheck(BST_CHECKED);
        _m_heroLevelEdit.SetWindowText(TFormattedString("%d", _m_newMap.getMaxHeroLevel()));
    }
    if (_m_newMap.getVersion() < GAME_VERSION_AB)
        _m_limitHeroLevelCheck.EnableWindow(FALSE);
    return TRUE;
}

// Write the page into the map being edited. A new underground level covers
// the whole map with rock, its special tiles at the sheet's frequency.
//
// Retail bug: the underground is deleted before the pages behind this one
// store what they copied from the map when they were opened. A player who had
// everything underground stays a player. A main town, or a town, hero or
// monster of a victory or loss condition, is still named, and saving the map
// reads the object after it was freed.
void TMapSpecsGeneralPage::OnOK()
{
    CPropertyPage::OnOK();
    _m_description.Replace("\r\n", "\n");
    if (_m_version > _m_newMap.getVersion())
        _m_newMap.setVersion(EGameVersion(_m_version));
    _m_newMap.setDifficulty(TGameMap::TDifficulty(_m_difficulty));
    _m_newMap.setName(string(_m_name));
    _m_newMap.setDesc(string(_m_description));
    if (_m_limitHeroLevelCheck.GetCheck()) {
        i32 level = 0;
        CString text;
        _m_heroLevelEdit.GetWindowText(text);
        sscanf(text, "%d", &level);
        _m_newMap.setMaxHeroLevel(::clamp(1, level, i32(s_kMaxHeroLevel)));
    } else {
        _m_newMap.setMaxHeroLevel(MAP_NO_HERO_LEVEL_LIMIT);
    }
    if (_m_newMap.isTwoLayer()) {
#if !HOMM3_FIX_BUGS
        if (!_m_bTwoLevel)
            _m_newMap.removeSecondLayer();
#endif
    } else if (_m_bTwoLevel) {
        _m_newMap.addSecondLayer();
        TTerrainPlacementMapAdapter map(&_m_newMap, true);
        TTerrainPlacementOp op(&map, eTerrainRock, _m_specialTileFrequency);
        op(0, 0, _m_newMap.getWidth(), _m_newMap.getHeight());
    }
    _m_bModified = _m_bModified || _m_newMap.getVersion() != _m_oldMap.getVersion()
                   || _m_newMap.getName() != _m_oldMap.getName()
                   || _m_newMap.getDesc() != _m_oldMap.getDesc()
                   || _m_newMap.getDifficulty() != _m_oldMap.getDifficulty()
                   || _m_newMap.getMaxHeroLevel() != _m_oldMap.getMaxHeroLevel()
#if HOMM3_FIX_BUGS
                   || isTwoLevel() != _m_oldMap.isTwoLayer();
#else
                   || _m_newMap.isTwoLayer() != _m_oldMap.isTwoLayer();
#endif
}

// Ask before an unchecked underground level is deleted; No keeps the sheet
// open.
BOOL TMapSpecsGeneralPage::OnApply()
{
    if (_m_newMap.isTwoLayer() && !_m_bTwoLevel
        && MessageBox(kContinuingWillDeleteUndergroundLayerStr, kWarningStr, MB_YESNO | MB_ICONQUESTION) == IDNO)
        return FALSE;
    return CPropertyPage::OnApply();
}

// Leaving a level out of range writes the nearest one back, 1 for text
// that is not a number.
void TMapSpecsGeneralPage::OnKillFocusHeroLevelEdit()
{
    i32 level = 0;
    CString text;
    _m_heroLevelEdit.GetWindowText(text);
    sscanf(text, "%d", &level);
    if (level < 1 || level > s_kMaxHeroLevel) {
        level = ::clamp(1, level, i32(s_kMaxHeroLevel));
        text.Format("%d", level);
        _m_heroLevelEdit.SetWindowText(text);
    }
}

// Limiting starts the level at 1; no limit clears and disables the edit.
void TMapSpecsGeneralPage::OnLimitHeroLevelCheck()
{
    if (_m_limitHeroLevelCheck.GetCheck()) {
        _m_heroLevelEdit.EnableWindow(TRUE);
        _m_heroLevelSpin.EnableWindow(TRUE);
        _m_heroLevelEdit.SetWindowText("1");
    } else {
        _m_heroLevelEdit.SetWindowText("");
        _m_heroLevelEdit.EnableWindow(FALSE);
        _m_heroLevelSpin.EnableWindow(FALSE);
    }
}
