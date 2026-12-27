// The special loss condition page of the map specifications sheet. The page
// has a panel per condition type in its frame and shows the chosen type's:
// none, losing a town or a hero (each listed as "name at (x, y)") or a time
// limit.
#include "Editor/common.h"

#include "Editor/MapEditorText.h"
#include "Editor/MapObjectCombo.h"
#include "Editor/MapObjectName.h"
#include "Editor/MapSpecsLossCondPage.h"

// The time limits in days: 2..6 days, 1..7 weeks, 2..12 four-week months.
static const u32 akTimeLimitEntryInfo[] = {
    2, 3, 4, 5, 6, 7, 14, 21, 28, 35, 42, 49, 56, 84, 112, 140, 168, 196, 224, 252, 280, 308, 336
};

namespace {
enum { kNumTimeLimitEntries = sizeof(akTimeLimitEntryInfo) / sizeof(akTimeLimitEntryInfo[0]) };

// The name of a time limit entry.
const char* getTimeLimitEntryName(u32 i)
{
    const char* const akName[kNumTimeLimitEntries] = {
        k2DaysStr, k3DaysStr, k4DaysStr, k5DaysStr, k6DaysStr, k1WeekStr, k2WeeksStr, k3WeeksStr,
        k4WeeksStr, k5WeeksStr, k6WeeksStr, k7WeeksStr, k2MonthsStr, k3MonthsStr, k4MonthsStr,
        k5MonthsStr, k6MonthsStr, k7MonthsStr, k8MonthsStr, k9MonthsStr, k10MonthsStr, k11MonthsStr,
        k12MonthsStr
    };
    return akName[i];
}

// No loss condition: an empty panel.
class TNullLossConditionDlg : public TLossConditionDlg {
public:
    TNullLossConditionDlg() : TLossConditionDlg(dialogs::kEmptyPanel) {}

    std::auto_ptr<TLossCondition> getLossCondition() const override { return std::auto_ptr<TLossCondition>(); }
};

// Losing a town: a combo of the map's towns.
class TLoseTownDlg : public TLossConditionDlg {
public:
    TLoseTownDlg(const TGameMap& map, const std::vector<TMapObjectRef>& townsOnMap)
        : TLossConditionDlg(IDD_LOSE_TOWN), _m_map(map), _m_aTownsOnMap(townsOnMap) {}

    void onOK() override;
    std::auto_ptr<TLossCondition> getLossCondition() const override;
    void setLossCondition(const TLCLoseTown& lc);

protected:
    void onInit() override;

private:
    const TGameMap& _m_map;
    const std::vector<TMapObjectRef>& _m_aTownsOnMap;
    dialogs::Combo& _m_townCombo = get<dialogs::Combo>(IDC_TOWN_COMBO);
    TMapObjectRef _m_townRef;
};

// Losing a hero: a combo of the map's heroes, those in towns included.
class TLoseHeroDlg : public TLossConditionDlg {
public:
    TLoseHeroDlg(const TGameMap& map, const std::vector<TMapObjectRef>& heroesOnMap)
        : TLossConditionDlg(IDD_LOSE_HERO), _m_map(map), _m_aHeroesOnMap(heroesOnMap) {}

    void onOK() override;
    std::auto_ptr<TLossCondition> getLossCondition() const override;
    void setLossCondition(const TLCLoseHero& lc);

protected:
    void onInit() override;

private:
    const TGameMap& _m_map;
    const std::vector<TMapObjectRef>& _m_aHeroesOnMap;
    dialogs::Combo& _m_heroCombo = get<dialogs::Combo>(IDC_HERO_COMBO);
    TMapObjectRef _m_heroRef;
};

// A time limit: a combo of the limits.
class TTimeExpiresDlg : public TLossConditionDlg {
public:
    TTimeExpiresDlg() : TLossConditionDlg(IDD_TIME_EXPIRES) {}

    void onOK() override;
    std::auto_ptr<TLossCondition> getLossCondition() const override;
    void setLossCondition(const TLCTimeExpires& lc);

protected:
    void onInit() override;

private:
    dialogs::Combo& _m_timeLimitCombo = get<dialogs::Combo>(IDC_TIME_LIMIT_COMBO);
    u32 _m_numDays = 0;
};
}

void TLoseTownDlg::onInit()
{
    control(IDC_TOWN_STATIC).setText(SMapSpecsLossCondPageText::kTownStaticStr);
    TLossConditionDlg::onInit();
    fillObjectCombo(_m_townCombo, _m_map, _m_aTownsOnMap, createTownStr);
    _m_townCombo.select(0);
}

void TLoseTownDlg::setLossCondition(const TLCLoseTown& lc)
{
    selectObject(_m_townCombo, _m_aTownsOnMap, lc.getTownRef());
}

void TLoseTownDlg::onOK()
{
    TLossConditionDlg::onOK();
    _m_townRef = getSelectedObject(_m_townCombo, _m_aTownsOnMap);
}

std::auto_ptr<TLossCondition> TLoseTownDlg::getLossCondition() const
{
    return std::auto_ptr<TLossCondition>(new TLCLoseTown(_m_townRef));
}

void TLoseHeroDlg::onInit()
{
    control(IDC_HERO_STATIC).setText(SMapSpecsLossCondPageText::kHeroStaticStr);
    TLossConditionDlg::onInit();
    fillObjectCombo(_m_heroCombo, _m_map, _m_aHeroesOnMap, createHeroStr);
    _m_heroCombo.select(0);
}

void TLoseHeroDlg::setLossCondition(const TLCLoseHero& lc)
{
    selectObject(_m_heroCombo, _m_aHeroesOnMap, lc.getHeroRef());
}

void TLoseHeroDlg::onOK()
{
    TLossConditionDlg::onOK();
    _m_heroRef = getSelectedObject(_m_heroCombo, _m_aHeroesOnMap);
}

std::auto_ptr<TLossCondition> TLoseHeroDlg::getLossCondition() const
{
    return std::auto_ptr<TLossCondition>(new TLCLoseHero(_m_heroRef));
}

void TTimeExpiresDlg::onInit()
{
    control(IDC_TIME_LIMIT_STATIC).setText(SMapSpecsLossCondPageText::kTimeLimitStaticStr);
    TLossConditionDlg::onInit();
    for (u32 i = 0; i < kNumTimeLimitEntries; i++) {
        i32 index = _m_timeLimitCombo.add(getTimeLimitEntryName(i));
        _m_timeLimitCombo.setItemData(index, akTimeLimitEntryInfo[i]);
    }
    _m_numDays = akTimeLimitEntryInfo[0];
    _m_timeLimitCombo.select(0);
}

// A map of another program can have a limit that the combo does not offer.
// It stays unless the player chooses one; the original stopped responding.
void TTimeExpiresDlg::setLossCondition(const TLCTimeExpires& lc)
{
    _m_numDays = lc.getNumDays();
    _m_timeLimitCombo.select(_m_timeLimitCombo.itemWith(_m_numDays));
}

void TTimeExpiresDlg::onOK()
{
    TLossConditionDlg::onOK();
    if (_m_timeLimitCombo.selected() != -1)
        _m_numDays = _m_timeLimitCombo.itemData(_m_timeLimitCombo.selected());
}

std::auto_ptr<TLossCondition> TTimeExpiresDlg::getLossCondition() const
{
    return std::auto_ptr<TLossCondition>(new TLCTimeExpires(_m_numDays));
}

// The page's panels, one per condition type.
struct TMapSpecsLossCondPage::_TDialogs {
    _TDialogs(const TGameMap& map, const std::vector<TMapObjectRef>& townsOnMap,
              const std::vector<TMapObjectRef>& heroesOnMap)
        : m_loseTownDlg(map, townsOnMap), m_loseHeroDlg(map, heroesOnMap) {}

    TNullLossConditionDlg m_nullDlg;
    TLoseTownDlg m_loseTownDlg;
    TLoseHeroDlg m_loseHeroDlg;
    TTimeExpiresDlg m_timeExpiresDlg;
};

TMapSpecsLossCondPage::TMapSpecsLossCondPage(const TGameMap& oldMap, TGameMap& newMap,
                                             const std::vector<TMapObjectRef>& townsOnMap,
                                             const std::vector<TMapObjectRef>& heroesOnMap)
    : Page(TMapSpecsLossCondPage::IDD),
      _m_lossConditionType(_s_kNone),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bTownsOnMap(townsOnMap.size() > 0),
      _m_bHeroesOnMap(heroesOnMap.size() > 0),
      _m_bModified(false),
      _m_pDialogs(new _TDialogs(newMap, townsOnMap, heroesOnMap))
{
    setText(kSpecialLossConditionPageCaptionStr);
    _m_apDialog[_s_kNone] = &_m_pDialogs->m_nullDlg;
    _m_apDialog[_s_kLoseTown] = &_m_pDialogs->m_loseTownDlg;
    _m_apDialog[_s_kLoseHero] = &_m_pDialogs->m_loseHeroDlg;
    _m_apDialog[_s_kTimeExpires] = &_m_pDialogs->m_timeExpiresDlg;
    bindRadio(IDC_NONE_RADIO, _m_lossConditionType);
    for (dialogs::Button* pRadio : get<dialogs::Button>(IDC_NONE_RADIO).group())
        onClick(pRadio->id(), &TMapSpecsLossCondPage::OnLossConditionRadio);
}

TMapSpecsLossCondPage::~TMapSpecsLossCondPage() = default;

void TMapSpecsLossCondPage::visit(const TLCLoseTown& lc)
{
    _setLossConditionType(_s_kLoseTown);
    _m_pDialogs->m_loseTownDlg.setLossCondition(lc);
}

void TMapSpecsLossCondPage::visit(const TLCLoseHero& lc)
{
    _setLossConditionType(_s_kLoseHero);
    _m_pDialogs->m_loseHeroDlg.setLossCondition(lc);
}

void TMapSpecsLossCondPage::visit(const TLCTimeExpires& lc)
{
    _setLossConditionType(_s_kTimeExpires);
    _m_pDialogs->m_timeExpiresDlg.setLossCondition(lc);
}

void TMapSpecsLossCondPage::_setLossConditionType(i32 lossConditionType)
{
    _m_apDialog[_m_lossConditionType]->show(false);
    _m_lossConditionType = lossConditionType;
    showValues();
    _m_apDialog[_m_lossConditionType]->show();
}

void TMapSpecsLossCondPage::OnLossConditionRadio()
{
    _m_apDialog[_m_lossConditionType]->show(false);
    takeValues();
    _m_apDialog[_m_lossConditionType]->show();
}

// Name the controls, disable the town and hero radios on a map without towns
// or heroes, then put every panel where the frame is, in the order of the
// types, and remove the frame. The map's condition, if any, selects its type
// and fills its panel.
void TMapSpecsLossCondPage::onInit()
{
    control(IDC_SELECT_LOSS_CONDITION_STATIC).setText(SMapSpecsLossCondPageText::kSelectLossConditionStaticStr);
    control(IDC_NONE_RADIO).setText(SMapSpecsLossCondPageText::kNoneRadioStr);
    control(IDC_LOSE_TOWN_RADIO).setText(SMapSpecsLossCondPageText::kLoseTownRadioStr);
    control(IDC_LOSE_HERO_RADIO).setText(SMapSpecsLossCondPageText::kLoseHeroRadioStr);
    control(IDC_TIME_EXPIRES_RADIO).setText(SMapSpecsLossCondPageText::kTimeExpiresRadioStr);
    _m_bModified = false;
    _m_lossConditionType = _s_kNone;
    Page::onInit();
    if (!_m_bTownsOnMap)
        control(IDC_LOSE_TOWN_RADIO).enable(false);
    if (!_m_bHeroesOnMap)
        control(IDC_LOSE_HERO_RADIO).enable(false);
    dialogs::Control& frame = control(IDC_FRAME);
    for (i32 type = _s_kNumLossConditionTypes - 1; type >= 0; type--) {
        _m_apDialog[type]->create(*this);
        _m_apDialog[type]->placeAt(frame);
    }
    frame.remove();
    _m_apDialog[_s_kNone]->show();
    const TLossCondition* pLossCondition = _m_newMap.getPLossCondition();
    if (pLossCondition != NULL)
        pLossCondition->accept(this);
}

// Give the map the chosen panel's condition. The page is modified when the
// map gained or lost a condition, or its condition changed.
void TMapSpecsLossCondPage::onOK()
{
    Page::onOK();
    _m_apDialog[_m_lossConditionType]->onOK();
    _m_newMap.setLossCondition(_m_apDialog[_m_lossConditionType]->getLossCondition());
    _m_bModified = _m_bModified
                   || (_m_newMap.getPLossCondition() != NULL) != (_m_oldMap.getPLossCondition() != NULL)
                   || (_m_newMap.getPLossCondition() != NULL
                       && !TLossCondition::equivalent(*_m_newMap.getPLossCondition(), *_m_oldMap.getPLossCondition()));
}
