// The starting options page of the scenario properties sheet. Each option
// type has a panel in the page's frame: a list of up to three bonuses for
// one player, of up to three crossover choices, or of up to three starting
// hero choices, each edited in a dialog of its own. The page writes the
// shown panel's options into the scenario when it is left.
#include "CampaignEditor/common.h"

#include <vector>

#include "armygrp.h"
#include "herospec.h"
#include "artifact.h"
#include "artifact_type.h"
#include "sskilltraits.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameResource.h"
#include "CampaignEditor/Hero.h"
#include "Editor/Player.h"
#include "CampaignEditor/Town.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/EditCrossoverScenarioOptionDlg.h"
#include "CampaignEditor/EditStartingBonusDlg.h"
#include "CampaignEditor/EditStartingHeroOptionDlg.h"
#include "CampaignEditor/ScenarioPropsStartingOptionsPage.h"

namespace {
// A bonus's line in the bonus list: what it gives and to which hero.
class TGetScenarioStartingBonusNameFunc : private TScenarioStartingBonus::TVisitor {
public:
    TGetScenarioStartingBonusNameFunc(const TScenario& scenario, i32 player);

    string operator()(const TScenarioStartingBonus& bonus);

private:
    void visit(const TScenarioBonusSpell& bonus) override;
    void visit(const TScenarioBonusCreature& bonus) override;
    void visit(const TScenarioBonusBuilding& bonus) override;
    void visit(const TScenarioBonusArtifact& bonus) override;
    void visit(const TScenarioBonusSpellScroll& bonus) override;
    void visit(const TScenarioBonusPrimarySkill& bonus) override;
    void visit(const TScenarioBonusSecondarySkill& bonus) override;
    void visit(const TScenarioBonusResource& bonus) override;

    string _getHeroName(const TScenarioHeroBonus& bonus) const;
    // The player whose bonuses these are (hero names, main town buildings).
    const TCampaignScenarioMap::TPlayerInfo& _getPlayer() const { return _m_scenario.getMap()->getPlayer(_m_player); }

    const TScenario& _m_scenario;
    i32 _m_player;
    string _m_name;
};

// One option type's controls: a panel of the page.
class TScenarioStartingOptionsTypeDlg : public dialogs::Dialog {
public:
    using Dialog::Dialog;

    // The page comes to the front: offer what the scenario's map allows.
    virtual void prepare() = 0;
    // The page is left: forget the options and the map.
    virtual void clear() = 0;
    // Another type takes the frame: forget the options.
    virtual void hide() { show(false); }
    virtual std::auto_ptr<TScenarioStartingOptions> getOptions() const = 0;
    // Whether the scenario can have options of the type.
    virtual bool isAvailable() const { return true; }
};

// Bonuses one player chooses from.
class TScenarioOptionsBonusDlg : public TScenarioStartingOptionsTypeDlg {
public:
    TScenarioOptionsBonusDlg(const TScenario& scenario, i32 campaignVersion);

    void setOptions(const TScenarioOptionsBonus& options);

    void prepare() override;
    void clear() override;
    void hide() override;
    std::auto_ptr<TScenarioStartingOptions> getOptions() const override;

    enum { IDD = IDD_STARTING_OPTIONS_BONUS };

protected:
    void onInit() override;
    void onEnable(bool bEnable) override;
    void OnAddButton();
    void OnEditButton();
    void OnRemoveButton();
    void OnSelChangePlayerCombo();
    void OnSelChangeBonusList();
    void OnDblClkBonusList();
    bool OnListKey(dialogs::KeyPress press);

private:
    void _addBonus(std::auto_ptr<TScenarioStartingBonus> pBonus);
    void _insertBonus(i32 index, std::auto_ptr<TScenarioStartingBonus> pBonus);
    void _removeBonus(i32 index);

    const TScenario& _m_scenario;
    i32 _m_campaignVersion;
    i32 _m_player;
    std::vector<TStartingBonusPtr> _m_bonuses;
    dialogs::Combo& _m_playerCombo = get<dialogs::Combo>(IDC_PLAYER_COMBO);
    dialogs::List& _m_bonusList = get<dialogs::List>(IDC_BONUS_LIST);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_ADD_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_EDIT_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_DELETE_BUTTON);
};

// Earlier scenarios a player's heroes come from.
class TScenarioOptionsCrossoverScenarioDlg : public TScenarioStartingOptionsTypeDlg {
public:
    TScenarioOptionsCrossoverScenarioDlg(const TCampaign& campaign, i32 scenario);

    void setOptions(const TScenarioOptionsCrossoverScenario& options);

    void prepare() override;
    void clear() override;
    void hide() override;
    std::auto_ptr<TScenarioStartingOptions> getOptions() const override;
    bool isAvailable() const override;

    enum { IDD = IDD_STARTING_OPTIONS_CROSSOVER_SCENARIO };

protected:
    void onInit() override;
    void OnAddButton();
    void OnEditButton();
    void OnRemoveButton();
    void OnSelChangeChoiceList();
    void OnDblClkChoiceList();
    bool OnListKey(dialogs::KeyPress press);

private:
    void _insertChoice(i32 index, const TScenarioOptionsCrossoverScenario::TChoice& choice);
    void _removeChoice(i32 index);
    // The players the scenario's map lets a human play.
    TPlayerMask _getPlayers() const;

    i32 _getScenarioIndex() const { return _m_scenario; }

    const TCampaign& _m_campaign;
    i32 _m_scenario;
    // The prerequisite scenarios with a map no choice names yet.
    std::vector<bool> _m_abScenarioAvailable;
    u32 _m_numScenariosAvailable;
    std::vector<TScenarioOptionsCrossoverScenario::TChoice> _m_choices;
    dialogs::List& _m_choiceList = get<dialogs::List>(IDC_CROSSOVER_SCENARIO_LIST);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_ADD_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_EDIT_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_DELETE_BUTTON);
};

// Heroes a player starts with.
class TScenarioOptionsStartingHeroDlg : public TScenarioStartingOptionsTypeDlg {
public:
    explicit TScenarioOptionsStartingHeroDlg(const TScenario& scenario);

    void setOptions(const TScenarioOptionsStartingHero& options);

    void prepare() override;
    void clear() override;
    void hide() override;
    std::auto_ptr<TScenarioStartingOptions> getOptions() const override;
    bool isAvailable() const override;

    enum { IDD = IDD_STARTING_OPTIONS_STARTING_HERO };

protected:
    void onInit() override;
    void onEnable(bool bEnable) override;
    void OnAddButton();
    void OnEditButton();
    void OnRemoveButton();
    void OnSelChangeChoiceList();
    void OnDblClkChoiceList();
    bool OnListKey(dialogs::KeyPress press);

private:
    void _insertChoice(i32 index, const TScenarioOptionsStartingHero::TChoice& choice);
    void _removeChoice(i32 index);

    const TScenario& _m_scenario;
    std::vector<TScenarioOptionsStartingHero::TChoice> _m_choices;
    // The map's heroes no choice names yet, and whether the random hero is
    // still free.
    TEditStartingHeroOptionDlg::THeroMask _m_heroesAvailable;
    bool _m_bRandomHeroAvailable;
    dialogs::List& _m_choiceList = get<dialogs::List>(IDC_STARTING_HERO_LIST);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_ADD_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_EDIT_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_DELETE_BUTTON);
};
}

// The panels, in radio order.
struct TScenarioPropsStartingOptionsPage::_TTypeDlgs {
    _TTypeDlgs(const TCampaign& campaign, i32 scenario, i32 campaignVersion);

    TScenarioOptionsBonusDlg m_bonusDlg;
    TScenarioOptionsCrossoverScenarioDlg m_crossoverScenarioDlg;
    TScenarioOptionsStartingHeroDlg m_startingHeroDlg;
    TScenarioStartingOptionsTypeDlg* m_apDlg[kNumTypes];
};

static const i32 akTypeRadioIDs[TScenarioPropsStartingOptionsPage::kNumTypes] = {
    IDC_BONUS_OPTIONS_RADIO, IDC_CROSSOVER_OPTIONS_RADIO, IDC_STARTING_HERO_OPTIONS_RADIO
};

TGetScenarioStartingBonusNameFunc::TGetScenarioStartingBonusNameFunc(const TScenario& scenario, i32 player)
    : _m_scenario(scenario), _m_player(player)
{
}

string TGetScenarioStartingBonusNameFunc::operator()(const TScenarioStartingBonus& bonus)
{
    bonus.accept(*this);
    return _m_name;
}

string TGetScenarioStartingBonusNameFunc::_getHeroName(const TScenarioHeroBonus& bonus) const
{
    i32 hero = bonus.getHero();
    if (hero == kMostPowerfulHero)
        return kMostPowerfulHeroStr;
    if (hero == kGeneratedHero)
        return kGeneratedHeroStr;
    // A hero whom the player does not have can only be in a file of another
    // program.
    const map<i32, string>::const_iterator it = _getPlayer().getHeroes().find(hero);
    return it != _getPlayer().getHeroes().end() ? it->second : _m_scenario.getMap()->getHeroName(hero);
}

void TGetScenarioStartingBonusNameFunc::visit(const TScenarioBonusSpell& bonus)
{
    _m_name = TFormattedStdString(kGiveBonusToFormatStr,
                                  TFormattedStdString(kBonusSpellFmtStr, akSpellTraits[bonus.getSpell()].m_name).c_str(),
                                  _getHeroName(bonus).c_str());
}

void TGetScenarioStartingBonusNameFunc::visit(const TScenarioBonusCreature& bonus)
{
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[bonus.getStack().getCreatureType()];
    u32 quantity = bonus.getStack().getQuantity();
    _m_name = TFormattedStdString(kGiveBonusToFormatStr,
                                  TFormattedStdString("%d %s", quantity,
                                                      quantity == 1 ? traits.m_name : traits.m_plural_name).c_str(),
                                  _getHeroName(bonus).c_str());
}

void TGetScenarioStartingBonusNameFunc::visit(const TScenarioBonusBuilding& bonus)
{
    // Only in a file of another program can the town lack the building.
    i32 townType = _getPlayer().getMainTownType();
    const char* pName = townType != eTownNeutral
        ? akTownTypeTraits[townType].m_akBuildingTraits[bonus.getBuilding()].m_pName : NULL;
    _m_name = TFormattedStdString(kBuildingBonusFmtStr, pName != NULL ? pName : "");
}

void TGetScenarioStartingBonusNameFunc::visit(const TScenarioBonusArtifact& bonus)
{
    _m_name = TFormattedStdString(kGiveBonusToFormatStr, akArtifactTraits[bonus.getArtifact()].m_name,
                                  _getHeroName(bonus).c_str());
}

void TGetScenarioStartingBonusNameFunc::visit(const TScenarioBonusSpellScroll& bonus)
{
    _m_name = TFormattedStdString(kGiveBonusToFormatStr,
                                  TFormattedStdString("%s %s", akSpellTraits[bonus.getSpell()].m_name,
                                                      akArtifactTraits[eArtifactSpellScroll].m_name).c_str(),
                                  _getHeroName(bonus).c_str());
}

// The skills the bonus raises: "+2 Attack, +1 Knowledge".
void TGetScenarioStartingBonusNameFunc::visit(const TScenarioBonusPrimarySkill& bonus)
{
    string skills;
    for (u32 skill = 0; skill < kNumPrimarySkills; ++skill) {
        const u32 quantity = bonus.getSkills()[skill];
        if (quantity > 0)
            skills += TFormattedStdString(skills.empty() ? "+%d %s" : ", +%d %s", quantity,
                                          akHeroPrimarySkillTraits[skill].m_name);
    }
    _m_name = TFormattedStdString(kGiveBonusToFormatStr, skills.c_str(), _getHeroName(bonus).c_str());
}

void TGetScenarioStartingBonusNameFunc::visit(const TScenarioBonusSecondarySkill& bonus)
{
    _m_name = TFormattedStdString(kGiveBonusToFormatStr,
                                  TFormattedStdString("%s %s",
                                                      akHeroSkillMasteryTraits[bonus.getLevel() - eMasteryBasic].m_name,
                                                      akSSkillTraits[bonus.getSkill()].m_name).c_str(),
                                  _getHeroName(bonus).c_str());
}

void TGetScenarioStartingBonusNameFunc::visit(const TScenarioBonusResource& bonus)
{
    string resource;
    if (bonus.getResource() == kWoodAndOre)
        resource = TFormattedStdString("%s %s %s", akGameResourceTypeTraits[eResourceWood].m_name, kAndStr,
                                       akGameResourceTypeTraits[eResourceOre].m_name);
    else if (bonus.getResource() == kRareResources)
        resource = TFormattedStdString("%s, %s, %s %s %s", akGameResourceTypeTraits[eResourceMercury].m_name,
                                       akGameResourceTypeTraits[eResourceSulfur].m_name,
                                       akGameResourceTypeTraits[eResourceCrystal].m_name, kAndStr,
                                       akGameResourceTypeTraits[eResourceGems].m_name);
    else
        resource = akGameResourceTypeTraits[bonus.getResource()].m_name;
    _m_name = TFormattedStdString(kRecipientBonusFmtStr, bonus.getAmount(), resource.c_str());
}

TScenarioOptionsBonusDlg::TScenarioOptionsBonusDlg(const TScenario& scenario, i32 campaignVersion)
    : TScenarioStartingOptionsTypeDlg(IDD), _m_scenario(scenario), _m_campaignVersion(campaignVersion)
{
    onClick(IDC_ADD_BUTTON, &TScenarioOptionsBonusDlg::OnAddButton);
    onClick(IDC_EDIT_BUTTON, &TScenarioOptionsBonusDlg::OnEditButton);
    onClick(IDC_DELETE_BUTTON, &TScenarioOptionsBonusDlg::OnRemoveButton);
    onSelect(IDC_PLAYER_COMBO, &TScenarioOptionsBonusDlg::OnSelChangePlayerCombo);
    onSelect(IDC_BONUS_LIST, &TScenarioOptionsBonusDlg::OnSelChangeBonusList);
    onDoubleClick(IDC_BONUS_LIST, &TScenarioOptionsBonusDlg::OnDblClkBonusList);
    onKey(IDC_BONUS_LIST, &TScenarioOptionsBonusDlg::OnListKey);
}

void TScenarioOptionsBonusDlg::setOptions(const TScenarioOptionsBonus& options)
{
    _m_player = options.getPlayer();
    _m_playerCombo.select(_m_playerCombo.itemWith(options.getPlayer()));
    for (u32 i = 0; i < options.getBonuses().size(); i++) {
        std::auto_ptr<TScenarioStartingBonus> pBonus = options.getBonuses()[i]->clone();
        _addBonus(pBonus);
    }
    if (_m_bonusList.count() >= kMaxStartingChoices)
        _m_addButton.enable(false);
}

void TScenarioOptionsBonusDlg::_addBonus(std::auto_ptr<TScenarioStartingBonus> pBonus)
{
    _insertBonus(_m_bonusList.count(), pBonus);
}

void TScenarioOptionsBonusDlg::prepare()
{
    const TCampaignScenarioMap* pMap = _m_scenario.getMap();
    if (pMap != NULL) {
        for (u32 player = 0; player < TCampaignScenarioMap::kNumPlayers; player++) {
            if (pMap->getPlayer(player).isHumanPlayable())
                _m_playerCombo.setItemData(_m_playerCombo.add(akPlayerTraits[player].m_pName), player);
        }
        _m_playerCombo.select(0);
        _m_player = _m_playerCombo.itemData(0);
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
    } else
        enable(false);
}

void TScenarioOptionsBonusDlg::clear()
{
    if (_m_scenario.getMap() != NULL) {
        _m_playerCombo.clear();
        _m_bonusList.clear();
        _m_bonuses.clear();
        _m_addButton.enable();
        _m_editButton.enable();
        _m_removeButton.enable();
    } else
        enable();
}

void TScenarioOptionsBonusDlg::hide()
{
    TScenarioStartingOptionsTypeDlg::hide();
    _m_playerCombo.select(0);
    i32 count = _m_bonusList.count();
    for (i32 i = 0; i < count; i++) {
        _m_bonusList.select(0);
        OnRemoveButton();
    }
}

std::auto_ptr<TScenarioStartingOptions> TScenarioOptionsBonusDlg::getOptions() const
{
    std::vector<TStartingBonusPtr> bonuses;
    bonuses.reserve(_m_bonuses.size());
    for (u32 i = 0; i < _m_bonuses.size(); i++) {
        std::auto_ptr<TScenarioStartingBonus> pBonus = _m_bonuses[i]->clone();
        bonuses.push_back(pBonus);
    }
    std::auto_ptr<TScenarioStartingOptions> pOptions(new TScenarioOptionsBonus(_m_player, bonuses));
    return pOptions;
}

void TScenarioOptionsBonusDlg::_insertBonus(i32 index, std::auto_ptr<TScenarioStartingBonus> pBonus)
{
    TGetScenarioStartingBonusNameFunc getName(_m_scenario, _m_player);
    _m_bonusList.insert(index, getName(*pBonus));
    _m_bonuses.insert(_m_bonuses.begin() + index, pBonus);
}

void TScenarioOptionsBonusDlg::_removeBonus(i32 index)
{
    _m_bonuses.erase(_m_bonuses.begin() + index);
    _m_bonusList.removeItem(index);
}

void TScenarioOptionsBonusDlg::onInit()
{
    control(IDC_PLAYER_STATIC).setText(SScenarioPropsStartingOptionsPageText::kHumanPlayerStaticStr);
    control(IDC_OPTIONS_STATIC).setText(SScenarioPropsStartingOptionsPageText::kBonusOptionsStaticStr);
    control(IDC_ADD_BUTTON).setText(SScenarioPropsStartingOptionsPageText::kAddButtonStr);
    control(IDC_EDIT_BUTTON).setText(SScenarioPropsStartingOptionsPageText::kEditButtonStr);
    control(IDC_DELETE_BUTTON).setText(SScenarioPropsStartingOptionsPageText::kRemoveButtonStr);
    Dialog::onInit();
}

void TScenarioOptionsBonusDlg::onEnable(bool bEnable)
{
    for (dialogs::Control* pChild : children())
        pChild->enable(bEnable);
    Dialog::onEnable(bEnable);
}

void TScenarioOptionsBonusDlg::OnAddButton()
{
    TEditStartingBonusDlg dlg(_m_scenario.getMap(), _m_player, _m_campaignVersion, NULL);
    if (dlg.run() == IDOK) {
        std::auto_ptr<TScenarioStartingBonus> pBonus = dlg.releaseBonus();
        _addBonus(pBonus);
        if (_m_bonusList.count() >= kMaxStartingChoices)
            _m_addButton.enable(false);
    }
}

void TScenarioOptionsBonusDlg::OnEditButton()
{
    i32 index = _m_bonusList.selected();
    TEditStartingBonusDlg dlg(_m_scenario.getMap(), _m_player, _m_campaignVersion,
                              _m_bonuses[index].get());
    if (dlg.run() == IDOK) {
        std::auto_ptr<TScenarioStartingBonus> pBonus = dlg.releaseBonus();
        _removeBonus(index);
        _insertBonus(index, pBonus);
        _m_bonusList.select(index);
    }
}

void TScenarioOptionsBonusDlg::OnRemoveButton()
{
    i32 index = _m_bonusList.selected();
    _removeBonus(index);
    _m_addButton.enable();
    i32 count = _m_bonusList.count();
    if (count > 0) {
        if (index >= count)
            index = count - 1;
        _m_bonusList.select(index);
    } else {
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
    }
}

// When the new player's main town is of another type, the building bonuses
// leave the list.
void TScenarioOptionsBonusDlg::OnSelChangePlayerCombo()
{
    i32 oldPlayer = _m_player;
    _m_player = _m_playerCombo.itemData(_m_playerCombo.selected());
    i32 oldTownType = _m_scenario.getMap()->getPlayer(oldPlayer).getMainTownType();
    dialogs::List& bonusList = _m_bonusList;
    if (oldTownType != eTownNeutral
            && _m_scenario.getMap()->getPlayer(_m_player).getMainTownType() != oldTownType) {
        i32 index = bonusList.count();
        while (index > 0) {
            index--;
            if (dynamic_cast<const TScenarioBonusBuilding*>(_m_bonuses[index].get()) != NULL) {
                if (index == bonusList.selected())
                    OnRemoveButton();
                else {
                    _removeBonus(index);
                    _m_addButton.enable();
                }
            }
        }
    }
}

void TScenarioOptionsBonusDlg::OnSelChangeBonusList()
{
    _m_editButton.enable();
    _m_removeButton.enable();
}

void TScenarioOptionsBonusDlg::OnDblClkBonusList()
{
    if (_m_bonusList.selected() != -1)
        OnEditButton();
}

bool TScenarioOptionsBonusDlg::OnListKey(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_bonusList.selected() == -1)
        return false;
    OnRemoveButton();
    return true;
}

TScenarioOptionsCrossoverScenarioDlg::TScenarioOptionsCrossoverScenarioDlg(const TCampaign& campaign, i32 scenario)
    : TScenarioStartingOptionsTypeDlg(IDD),
      _m_campaign(campaign),
      _m_scenario(scenario),
      _m_abScenarioAvailable(getNumRegions(campaign.getMapTraits()), false),
      _m_numScenariosAvailable(0)
{
    onClick(IDC_ADD_BUTTON, &TScenarioOptionsCrossoverScenarioDlg::OnAddButton);
    onClick(IDC_EDIT_BUTTON, &TScenarioOptionsCrossoverScenarioDlg::OnEditButton);
    onClick(IDC_DELETE_BUTTON, &TScenarioOptionsCrossoverScenarioDlg::OnRemoveButton);
    onSelect(IDC_CROSSOVER_SCENARIO_LIST, &TScenarioOptionsCrossoverScenarioDlg::OnSelChangeChoiceList);
    onDoubleClick(IDC_CROSSOVER_SCENARIO_LIST, &TScenarioOptionsCrossoverScenarioDlg::OnDblClkChoiceList);
    onKey(IDC_CROSSOVER_SCENARIO_LIST, &TScenarioOptionsCrossoverScenarioDlg::OnListKey);
}

void TScenarioOptionsCrossoverScenarioDlg::setOptions(const TScenarioOptionsCrossoverScenario& options)
{
    for (u32 i = 0; i < options.getChoices().size(); i++)
        _insertChoice(_m_choiceList.count(), options.getChoices()[i]);
    if (_m_choiceList.count() >= kMaxStartingChoices || _m_numScenariosAvailable == 0)
        _m_addButton.enable(false);
}

void TScenarioOptionsCrossoverScenarioDlg::prepare()
{
    if (_m_campaign.getScenario(_m_scenario).getMap() != NULL) {
        for (u32 scenario = 0; scenario < getNumRegions(_m_campaign.getMapTraits()); scenario++) {
            if (scenario != _m_scenario && _m_campaign.getScenario(scenario).getMap() != NULL
                && _m_campaign.getBPrerequisite(_getScenarioIndex(), scenario)) {
                _m_abScenarioAvailable[scenario] = true;
                _m_numScenariosAvailable++;
            }
        }
        _m_addButton.enable(_m_numScenariosAvailable > 0);
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
    } else
        enable(false);
}

void TScenarioOptionsCrossoverScenarioDlg::clear()
{
    if (_m_campaign.getScenario(_m_scenario).getMap() != NULL) {
        std::fill(_m_abScenarioAvailable.begin(), _m_abScenarioAvailable.end(), false);
        _m_numScenariosAvailable = 0;
        _m_choiceList.clear();
        _m_choices.clear();
        _m_addButton.enable();
        _m_editButton.enable();
        _m_removeButton.enable();
    } else
        enable();
}

void TScenarioOptionsCrossoverScenarioDlg::hide()
{
    TScenarioStartingOptionsTypeDlg::hide();
    i32 count = _m_choiceList.count();
    for (i32 i = 0; i < count; i++) {
        _m_choiceList.select(0);
        OnRemoveButton();
    }
}

// No choice: the scenario's first human player's bonus options, without
// bonuses.
std::auto_ptr<TScenarioStartingOptions> TScenarioOptionsCrossoverScenarioDlg::getOptions() const
{
    std::auto_ptr<TScenarioStartingOptions> pOptions;
    if (_m_choices.size() > 0)
        pOptions = std::auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsCrossoverScenario(_m_choices));
    else {
        const TScenario& scenario = _m_campaign.getScenario(_getScenarioIndex());
        const TCampaignScenarioMap* pMap = scenario.getMap();
        i32 player;
        for (player = 0; !pMap->getPlayer(player).isHumanPlayable(); player++)
            ;
        pOptions = std::auto_ptr<TScenarioStartingOptions>(
            new TScenarioOptionsBonus(player, std::vector<TStartingBonusPtr>()));
    }
    return pOptions;
}

bool TScenarioOptionsCrossoverScenarioDlg::isAvailable() const
{
    return _m_numScenariosAvailable > 0 || _m_choices.size() > 0;
}

void TScenarioOptionsCrossoverScenarioDlg::_insertChoice(i32 index,
                                                         const TScenarioOptionsCrossoverScenario::TChoice& choice)
{
    const TCampaignScenarioMap* pMap = _m_campaign.getScenario(choice.getScenario()).getMap();
    const TCampaignMapTraits::TRegionTraits& region = _m_campaign.getMapTraits().m_akRegionTraits[choice.getScenario()];
    _m_choiceList.insert(
        index, TFormattedStdString("%s - %s\t%s", pMap->m_name.c_str(),
                                region.m_name,
                                akPlayerTraits[choice.getPlayer()].m_pName));
    _m_choices.insert(_m_choices.begin() + index, choice);
    _m_abScenarioAvailable[choice.getScenario()] = false;
    _m_numScenariosAvailable--;
}

void TScenarioOptionsCrossoverScenarioDlg::_removeChoice(i32 index)
{
    _m_numScenariosAvailable++;
    _m_abScenarioAvailable[_m_choices[index].getScenario()] = true;
    _m_choices.erase(_m_choices.begin() + index);
    _m_choiceList.removeItem(index);
}

// The players the scenario's map lets a human play.
TPlayerMask TScenarioOptionsCrossoverScenarioDlg::_getPlayers() const
{
    const TCampaignScenarioMap* pMap = _m_campaign.getScenario(_getScenarioIndex()).getMap();
    TPlayerMask players;
    for (u32 player = 0; player < TCampaignScenarioMap::kNumPlayers; player++) {
        if (pMap->getPlayer(player).isHumanPlayable())
            players.set(player);
    }
    return players;
}

void TScenarioOptionsCrossoverScenarioDlg::onInit()
{
    control(IDC_SCENARIO_STATIC).setText(SScenarioPropsStartingOptionsPageText::kSourceScenarioStr);
    control(IDC_PLAYER_STATIC).setText(SScenarioPropsStartingOptionsPageText::kHumanPlayerStaticStr);
    control(IDC_ADD_BUTTON).setText(SScenarioPropsStartingOptionsPageText::kAddButtonStr);
    control(IDC_EDIT_BUTTON).setText(SScenarioPropsStartingOptionsPageText::kEditButtonStr);
    control(IDC_DELETE_BUTTON).setText(SScenarioPropsStartingOptionsPageText::kRemoveButtonStr);
    Dialog::onInit();
    _m_choiceList.setTabStops({ 146 });
}

void TScenarioOptionsCrossoverScenarioDlg::OnAddButton()
{
    TPlayerMask players = _getPlayers();
    TEditCrossoverScenarioOptionDlg dlg(&_m_campaign, _m_abScenarioAvailable, players);
    if (dlg.run() == IDOK) {
        TScenarioOptionsCrossoverScenario::TChoice choice;
        choice.m_scenario = dlg.getScenario();
        choice.m_player = dlg.getPlayer();
        _insertChoice(_m_choiceList.count(), choice);
        if (_m_choiceList.count() >= kMaxStartingChoices || _m_numScenariosAvailable == 0)
            _m_addButton.enable(false);
    }
}

void TScenarioOptionsCrossoverScenarioDlg::OnEditButton()
{
    i32 index = _m_choiceList.selected();
    TPlayerMask players = _getPlayers();
    TEditCrossoverScenarioOptionDlg dlg(&_m_campaign, _m_abScenarioAvailable, players,
                                        _m_choices[index]);
    if (dlg.run() == IDOK) {
        TScenarioOptionsCrossoverScenario::TChoice choice;
        choice.m_scenario = dlg.getScenario();
        choice.m_player = dlg.getPlayer();
        if (!(choice == _m_choices[index])) {
            _removeChoice(index);
            _insertChoice(index, choice);
            _m_choiceList.select(index);
        }
    }
}

void TScenarioOptionsCrossoverScenarioDlg::OnRemoveButton()
{
    i32 index = _m_choiceList.selected();
    _removeChoice(index);
    _m_addButton.enable();
    i32 count = _m_choiceList.count();
    if (count > 0) {
        if (index >= count)
            index = count - 1;
        _m_choiceList.select(index);
    } else {
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
    }
}

void TScenarioOptionsCrossoverScenarioDlg::OnSelChangeChoiceList()
{
    _m_editButton.enable();
    _m_removeButton.enable();
}

void TScenarioOptionsCrossoverScenarioDlg::OnDblClkChoiceList()
{
    if (_m_choiceList.selected() != -1)
        OnEditButton();
}

bool TScenarioOptionsCrossoverScenarioDlg::OnListKey(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_choiceList.selected() == -1)
        return false;
    OnRemoveButton();
    return true;
}

TScenarioOptionsStartingHeroDlg::TScenarioOptionsStartingHeroDlg(const TScenario& scenario)
    : TScenarioStartingOptionsTypeDlg(IDD), _m_scenario(scenario)
{
    onClick(IDC_ADD_BUTTON, &TScenarioOptionsStartingHeroDlg::OnAddButton);
    onClick(IDC_EDIT_BUTTON, &TScenarioOptionsStartingHeroDlg::OnEditButton);
    onClick(IDC_DELETE_BUTTON, &TScenarioOptionsStartingHeroDlg::OnRemoveButton);
    onSelect(IDC_STARTING_HERO_LIST, &TScenarioOptionsStartingHeroDlg::OnSelChangeChoiceList);
    onDoubleClick(IDC_STARTING_HERO_LIST, &TScenarioOptionsStartingHeroDlg::OnDblClkChoiceList);
    onKey(IDC_STARTING_HERO_LIST, &TScenarioOptionsStartingHeroDlg::OnListKey);
}

void TScenarioOptionsStartingHeroDlg::setOptions(const TScenarioOptionsStartingHero& options)
{
    for (u32 i = 0; i < options.getChoices().size(); i++)
        _insertChoice(_m_choiceList.count(), options.getChoices()[i]);
    if (_m_choiceList.count() >= kMaxStartingChoices || (_m_heroesAvailable.none() && !_m_bRandomHeroAvailable))
        _m_addButton.enable(false);
}

void TScenarioOptionsStartingHeroDlg::prepare()
{
    if (_m_scenario.getMap() != NULL) {
        _m_heroesAvailable = _m_scenario.getMap()->getHeroes();
        _m_bRandomHeroAvailable = true;
        _m_addButton.enable();
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
    } else
        enable(false);
}

void TScenarioOptionsStartingHeroDlg::clear()
{
    if (_m_scenario.getMap() != NULL) {
        _m_choiceList.clear();
        _m_choices.clear();
        _m_addButton.enable();
        _m_editButton.enable();
        _m_removeButton.enable();
    } else
        enable();
}

void TScenarioOptionsStartingHeroDlg::hide()
{
    TScenarioStartingOptionsTypeDlg::hide();
    i32 count = _m_choiceList.count();
    for (i32 i = 0; i < count; i++) {
        _m_choiceList.select(0);
        OnRemoveButton();
    }
}

// No choice: the scenario's first human player's bonus options, without
// bonuses.
std::auto_ptr<TScenarioStartingOptions> TScenarioOptionsStartingHeroDlg::getOptions() const
{
    std::auto_ptr<TScenarioStartingOptions> pOptions;
    if (_m_choices.size() > 0)
        pOptions = std::auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsStartingHero(_m_choices));
    else {
        const TScenario& scenario = _m_scenario;
        const TCampaignScenarioMap* pMap = scenario.getMap();
        i32 player;
        for (player = 0; !pMap->getPlayer(player).isHumanPlayable(); player++)
            ;
        pOptions = std::auto_ptr<TScenarioStartingOptions>(
            new TScenarioOptionsBonus(player, std::vector<TStartingBonusPtr>()));
    }
    return pOptions;
}

// A hero is left to choose, and a human player can start with one.
bool TScenarioOptionsStartingHeroDlg::isAvailable() const
{
    if (_m_heroesAvailable.any() || _m_bRandomHeroAvailable) {
        for (u32 player = 0; player < TCampaignScenarioMap::kNumPlayers; player++) {
            const TCampaignScenarioMap::TPlayerInfo& info = _m_scenario.getMap()->getPlayer(player);
            if (info.isHumanPlayable() && (info.getBGenerateHeroAtMainTown() || info.getBHasRandomHero()))
                return true;
        }
    }
    return false;
}

// Add a choice to the list as "hero<TAB>player" and mark its hero taken.
void TScenarioOptionsStartingHeroDlg::_insertChoice(i32 index, const TScenarioOptionsStartingHero::TChoice& choice)
{
    _m_choiceList.insert(
        index, TFormattedStdString("%s\t%s",
                                choice.getHero() == TScenarioOptionsStartingHero::kRandomHero
                                    ? kRandomHeroStr
                                    : _m_scenario.getMap()->getHeroName(choice.getHero()).c_str(),
                                akPlayerTraits[choice.getPlayer()].m_pName));
    _m_choices.insert(_m_choices.begin() + index, choice);
    if (choice.getHero() == TScenarioOptionsStartingHero::kRandomHero)
        _m_bRandomHeroAvailable = false;
    else
        _m_heroesAvailable[choice.getHero()] = false;
}

void TScenarioOptionsStartingHeroDlg::_removeChoice(i32 index)
{
    const TScenarioOptionsStartingHero::TChoice& choice = _m_choices[index];
    if (choice.getHero() == TScenarioOptionsStartingHero::kRandomHero)
        _m_bRandomHeroAvailable = true;
    else
        _m_heroesAvailable.set(choice.getHero());
    _m_choices.erase(_m_choices.begin() + index);
    _m_choiceList.removeItem(index);
}

void TScenarioOptionsStartingHeroDlg::onInit()
{
    control(IDC_HERO_COLUMN_STATIC).setText(SScenarioPropsStartingOptionsPageText::kHeroColumnStr);
    control(IDC_PLAYER_STATIC).setText(SScenarioPropsStartingOptionsPageText::kHumanPlayerStaticStr);
    control(IDC_ADD_BUTTON).setText(SScenarioPropsStartingOptionsPageText::kAddButtonStr);
    control(IDC_EDIT_BUTTON).setText(SScenarioPropsStartingOptionsPageText::kEditButtonStr);
    control(IDC_DELETE_BUTTON).setText(SScenarioPropsStartingOptionsPageText::kRemoveButtonStr);
    Dialog::onInit();
    _m_choiceList.setTabStops({ 146 });
}

void TScenarioOptionsStartingHeroDlg::onEnable(bool bEnable)
{
    for (dialogs::Control* pChild : children())
        pChild->enable(bEnable);
    Dialog::onEnable(bEnable);
}

void TScenarioOptionsStartingHeroDlg::OnAddButton()
{
    TEditStartingHeroOptionDlg dlg(&_m_scenario, _m_heroesAvailable, _m_bRandomHeroAvailable);
    if (dlg.run() == IDOK) {
        TScenarioOptionsStartingHero::TChoice choice;
        choice.m_hero = dlg.getHero();
        choice.m_player = dlg.getPlayer();
        _insertChoice(_m_choiceList.count(), choice);
        if (_m_choiceList.count() >= kMaxStartingChoices || (_m_heroesAvailable.none() && !_m_bRandomHeroAvailable))
            _m_addButton.enable(false);
    }
}

void TScenarioOptionsStartingHeroDlg::OnEditButton()
{
    i32 index = _m_choiceList.selected();
    TEditStartingHeroOptionDlg dlg(&_m_scenario, _m_heroesAvailable, _m_bRandomHeroAvailable,
                                   _m_choices[index]);
    if (dlg.run() == IDOK) {
        TScenarioOptionsStartingHero::TChoice choice;
        choice.m_hero = dlg.getHero();
        choice.m_player = dlg.getPlayer();
        if (!(choice == _m_choices[index])) {
            _removeChoice(index);
            _insertChoice(index, choice);
            _m_choiceList.select(index);
        }
    }
}

void TScenarioOptionsStartingHeroDlg::OnRemoveButton()
{
    i32 index = _m_choiceList.selected();
    _removeChoice(index);
    _m_addButton.enable();
    i32 count = _m_choiceList.count();
    if (count > 0) {
        if (index >= count)
            index = count - 1;
        _m_choiceList.select(index);
    } else {
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
    }
}

void TScenarioOptionsStartingHeroDlg::OnSelChangeChoiceList()
{
    _m_editButton.enable();
    _m_removeButton.enable();
}

void TScenarioOptionsStartingHeroDlg::OnDblClkChoiceList()
{
    if (_m_choiceList.selected() != -1)
        OnEditButton();
}

bool TScenarioOptionsStartingHeroDlg::OnListKey(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_choiceList.selected() == -1)
        return false;
    OnRemoveButton();
    return true;
}

TScenarioPropsStartingOptionsPage::_TTypeDlgs::_TTypeDlgs(const TCampaign& campaign, i32 scenario,
                                                          i32 campaignVersion)
    : m_bonusDlg(campaign.getScenario(scenario), campaignVersion),
      m_crossoverScenarioDlg(campaign, scenario),
      m_startingHeroDlg(campaign.getScenario(scenario))
{
    m_apDlg[eTypeBonus] = &m_bonusDlg;
    m_apDlg[eTypeCrossoverScenario] = &m_crossoverScenarioDlg;
    m_apDlg[eTypeStartingHero] = &m_startingHeroDlg;
}

TScenarioPropsStartingOptionsPage::TScenarioPropsStartingOptionsPage(const TCampaign& oldCampaign,
                                                                     TCampaign& newCampaign, i32 scenario,
                                                                     i32 campaignVersion)
    : Page(TScenarioPropsStartingOptionsPage::IDD),
      _m_type(-1),
      _m_oldCampaign(oldCampaign),
      _m_newCampaign(newCampaign),
      _m_scenario(scenario),
      _m_bModified(false),
      _m_pTypeDlgs(new _TTypeDlgs(_m_newCampaign, _m_scenario, campaignVersion))
{
    setText(SScenarioPropsStartingOptionsPageText::kCaptionStr);
    bindRadio(IDC_BONUS_OPTIONS_RADIO, _m_type);
    for (i32 id : akTypeRadioIDs)
        onClick(id, &TScenarioPropsStartingOptionsPage::OnTypeRadio);
}

TScenarioPropsStartingOptionsPage::~TScenarioPropsStartingOptionsPage()
{
}

void TScenarioPropsStartingOptionsPage::update()
{
}

void TScenarioPropsStartingOptionsPage::_enableControls(bool bEnable)
{
    for (dialogs::Control* pChild : children()) {
        if (pChild == _m_pTypeDlgs->m_apDlg[eTypeBonus])
            break;
        pChild->enable(bEnable);
    }
    enable(bEnable);
}

void TScenarioPropsStartingOptionsPage::_setType(i32 type)
{
    if (type != _m_type) {
        _m_pTypeDlgs->m_apDlg[_m_type]->hide();
        _m_type = type;
        showValues();
        _m_pTypeDlgs->m_apDlg[_m_type]->show();
    }
}

void TScenarioPropsStartingOptionsPage::visit(const TScenarioOptionsBonus& options)
{
    _m_pTypeDlgs->m_bonusDlg.setOptions(options);
    _setType(eTypeBonus);
}

void TScenarioPropsStartingOptionsPage::visit(const TScenarioOptionsCrossoverScenario& options)
{
    _m_pTypeDlgs->m_crossoverScenarioDlg.setOptions(options);
    _setType(eTypeCrossoverScenario);
}

void TScenarioPropsStartingOptionsPage::visit(const TScenarioOptionsStartingHero& options)
{
    _m_pTypeDlgs->m_startingHeroDlg.setOptions(options);
    _setType(eTypeStartingHero);
}

// The panels take the frame's place.
void TScenarioPropsStartingOptionsPage::onInit()
{
    control(IDC_OPTIONS_TYPE_STATIC).setText(SScenarioPropsStartingOptionsPageText::kTypeStaticStr);
    control(IDC_BONUS_OPTIONS_RADIO).setText(SScenarioPropsStartingOptionsPageText::kBonusRadioStr);
    control(IDC_CROSSOVER_OPTIONS_RADIO).setText(SScenarioPropsStartingOptionsPageText::kCrossoverRadioStr);
    control(IDC_STARTING_HERO_OPTIONS_RADIO).setText(SScenarioPropsStartingOptionsPageText::kStartingHeroRadioStr);
    _m_bModified = false;
    Page::onInit();
    // Each panel goes right behind the frame, so the first one comes last.
    for (u32 type = kNumTypes; type > 0;) {
        TScenarioStartingOptionsTypeDlg* pDlg = _m_pTypeDlgs->m_apDlg[--type];
        pDlg->create(*this);
        pDlg->placeAt(control(IDC_BONUS_FRAME));
    }
    control(IDC_BONUS_FRAME).remove();
}

void TScenarioPropsStartingOptionsPage::onOK()
{
    Page::onOK();
    const TScenario& oldScenario = _m_oldCampaign.getScenario(_m_scenario);
    const TScenario& newScenario = _m_newCampaign.getScenario(_getScenarioIndex());
    _m_bModified = _m_bModified || (newScenario.getMap() != NULL) != (oldScenario.getMap() != NULL)
                   || (newScenario.getMap() != NULL
                       && !(*newScenario.getStartingOptions() == *oldScenario.getStartingOptions()));
}

void TScenarioPropsStartingOptionsPage::onShow()
{
    Page::onShow();
    u32 type;
    for (type = 0; type < kNumTypes; type++)
        _m_pTypeDlgs->m_apDlg[type]->prepare();
    _m_type = eTypeBonus;
    showValues();
    _m_pTypeDlgs->m_bonusDlg.show();
    const TScenario& scenario = _m_newCampaign.getScenario(_getScenarioIndex());
    if (scenario.getMap() != NULL) {
        for (type = 0; type < kNumTypes; type++)
            control(akTypeRadioIDs[type]).enable(_m_pTypeDlgs->m_apDlg[type]->isAvailable());
        scenario.getStartingOptions()->accept(*this);
    } else
        _enableControls(false);
}

void TScenarioPropsStartingOptionsPage::onHide()
{
    Page::onHide();
    if (_m_newCampaign.getScenario(_m_scenario).getMap() != NULL) {
        std::auto_ptr<TScenarioStartingOptions> pOptions = _m_pTypeDlgs->m_apDlg[_m_type]->getOptions();
        _m_newCampaign.setScenarioStartingOptions(_m_scenario, pOptions);
    } else
        _enableControls(true);
    _m_pTypeDlgs->m_apDlg[_m_type]->hide();
    _m_type = -1;
    for (u32 type = 0; type < kNumTypes; type++)
        _m_pTypeDlgs->m_apDlg[type]->clear();
}

void TScenarioPropsStartingOptionsPage::OnTypeRadio()
{
    _m_pTypeDlgs->m_apDlg[_m_type]->hide();
    takeValues();
    _m_pTypeDlgs->m_apDlg[_m_type]->show();
}
