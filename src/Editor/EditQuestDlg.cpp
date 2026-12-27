// The quest editor: a radio per quest kind and the kind's page. A page
// reports when its quest becomes valid; the editor enables OK with the
// shown page's validity. The defeat quests list the heroes and monsters on
// the map, the bring quests their artifacts, creature stacks (one stack per
// type) and resources, a hero quest the version's heroes of a class. A
// radio is disabled when the map's version has no quest of its kind.
//
//     +----------------------------------------------+
//     | Select the quest type                        |
//     | ( ) None                ( ) Bring artifacts  |
//     | ( ) Experience level    ( ) Bring creatures  |
//     | ( ) Primary skills      ( ) Bring resources  |
//     | ( ) Defeat hero         ( ) Be a hero        |
//     | ( ) Defeat monster      ( ) Belong to player |
//     | -------------------------------------------- |
//     | +------------------------------------------+ |
//     | | IDC_FRAME: every page lies here, the     | |
//     | | checked kind's page shown                | |
//     | +------------------------------------------+ |
//     | -------------------------------------------- |
//     |          [  OK  ] [Cancel] [ Help ]          |
//     +----------------------------------------------+
#include "Editor/common.h"

#include <stdio.h>

#include <bitset>
#include <map>
#include <memory>
#include <set>
#include <vector>

#include "adventureobjecttype.h"
#include "artifact.h"
#include "objnames.h"
#include "retailobjecttype.h"
#include "Editor/Army.h"
#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/EditCreatureStackDlg.h"
#include "Editor/EditQuestDlg.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameMap.h"
#include "Editor/GameResource.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/Player.h"
#include "Editor/SelectArtifactDlg.h"
#include "Editor/Town.h"

// The highest number that the arrows of an edit reach, that of Windows' own; a
// higher one can be typed.
static const i32 kMaxSpinQuantity = 0x7fff;

namespace {
// The controls of a number.
struct TSpinEdit {
    dialogs::Edit& m_edit;
    dialogs::Spin& m_spin;
};

// No quest: an empty page.
class TQuestNoneDlg : public TQuestTypeDlg {
public:
    explicit TQuestNoneDlg(TClient* pClient) : TQuestTypeDlg(dialogs::kEmptyPanel, pClient, true) {}

    std::auto_ptr<TQuest> getQuest() const override { return std::auto_ptr<TQuest>(); }
};

// Reach an experience level, 1..s_kMaxLevel.
class TQuestAchieveExperienceLevelDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_EXPERIENCE_LEVEL, s_kMaxLevel = 99 };
    TQuestAchieveExperienceLevelDlg(TClient* pClient, EGameVersion mapVersion);

    void onOK() override;
    bool isAvailable() const override { return _m_mapVersion >= GAME_VERSION_AB; }
    std::auto_ptr<TQuest> getQuest() const override;
    void setQuest(const TQuestAchieveExperienceLevel& quest);

protected:
    void onInit() override;
    void OnChangeLevelEdit();
    void OnKillFocusLevelEdit();

private:
    EGameVersion _m_mapVersion;
    i32 _m_level;
    dialogs::Edit& _m_levelEdit = get<dialogs::Edit>(IDC_EXPERIENCE_LEVEL_EDIT);
    dialogs::Spin& _m_levelSpin = get<dialogs::Spin>(IDC_EXPERIENCE_LEVEL_SPIN);
};

// Reach a level in some primary skills, each 0..s_kMaxLevel; valid while
// one skill is above 0.
class TQuestAchievePrimarySkillLevelDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_PRIMARY_SKILL_LEVEL, s_kMaxLevel = kMaxPrimarySkillLevel };
    TQuestAchievePrimarySkillLevelDlg(TClient* pClient, EGameVersion mapVersion);

    void onOK() override;
    bool isAvailable() const override { return _m_mapVersion >= GAME_VERSION_AB; }
    std::auto_ptr<TQuest> getQuest() const override;
    void setQuest(const TQuestAchievePrimarySkillLevel& quest);

protected:
    void onInit() override;
    void OnChangeAttackEdit();
    void OnChangeDefenseEdit();
    void OnChangeSpellPowerEdit();
    void OnChangeKnowledgeEdit();

private:
    void _onLevelChange(i32 skill);

    EGameVersion _m_mapVersion;
    u32 _m_numSkills;
    TArray<i32, kNumPrimarySkills> _m_aLevel;
    std::vector<TSpinEdit> _m_aSkillControls;
};

// Defeat a hero on the map, a placed hero or one visiting a town; there
// must be one.
class TQuestDefeatHeroDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_DEFEAT_HERO };
    TQuestDefeatHeroDlg(TClient* pClient, const TGameMap* pMap)
        : TQuestTypeDlg(TQuestDefeatHeroDlg::IDD, pClient, false), _m_pMap(pMap)
    {
    }

    void onOK() override;
    bool isAvailable() const override;
    std::auto_ptr<TQuest> getQuest() const override;
    void setQuest(const TQuestDefeatHero& quest);

protected:
    void onInit() override;

private:
    void _addHero(const THero* pHero, bool bSecondLayer, const TTilePoint& loc);

    const TGameMap* _m_pMap;
    u32 _m_heroLinkID;
    dialogs::Combo& _m_heroCombo = get<dialogs::Combo>(IDC_HERO_COMBO);
};

// Defeat a monster on the map; there must be one.
class TQuestDefeatMonsterDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_DEFEAT_MONSTER };
    TQuestDefeatMonsterDlg(TClient* pClient, const TGameMap* pMap)
        : TQuestTypeDlg(TQuestDefeatMonsterDlg::IDD, pClient, false), _m_pMap(pMap)
    {
    }

    void onOK() override;
    bool isAvailable() const override;
    std::auto_ptr<TQuest> getQuest() const override;
    void setQuest(const TQuestDefeatMonster& quest);

protected:
    void onInit() override;

private:
    void _addMonster(const TMonster* pMonster, bool bSecondLayer, const TTilePoint& loc);

    const TGameMap* _m_pMap;
    u32 _m_monsterLinkID;
    dialogs::Combo& _m_monsterCombo = get<dialogs::Combo>(IDC_MONSTER_COMBO);
};

// Bring artifacts, at most _getMaxArtifacts().
class TQuestBringArtifactsDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_BRING_ARTIFACTS };
    TQuestBringArtifactsDlg(TClient* pClient, EGameVersion mapVersion);

    void onOK() override;
    std::auto_ptr<TQuest> getQuest() const override;
    void setQuest(const TQuestBringArtifacts& quest);

protected:
    void onInit() override;
    void OnAddButton();
    void OnEditButton();
    void OnRemoveButton();
    void OnRemoveAllButton();
    void OnSelChangeList();
    void OnDblclkList();
    bool OnVKeyToItem(dialogs::KeyPress press);

private:
    // Restoration of Erathia quests ask for one artifact.
    u32 _getMaxArtifacts() const { return _m_mapVersion < GAME_VERSION_AB ? 1 : 8; }

    EGameVersion _m_mapVersion;
    std::multiset<TArtifact> _m_artifacts;
    dialogs::List& _m_list = get<dialogs::List>(IDC_ARTIFACT_LIST);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_QUEST_ADD_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_QUEST_EDIT_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_QUEST_REMOVE_BUTTON);
    dialogs::Button& _m_removeAllButton = get<dialogs::Button>(IDC_QUEST_REMOVE_ALL_BUTTON);
};

// Bring creature stacks, at most s_kMaxStacks, one per creature type.
class TQuestBringCreaturesDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_BRING_CREATURES, s_kMaxStacks = kNumArmyStacks };

    TQuestBringCreaturesDlg(TClient* pClient, EGameVersion mapVersion);

    void onOK() override;
    bool isAvailable() const override { return _m_mapVersion >= GAME_VERSION_AB; }
    std::auto_ptr<TQuest> getQuest() const override;
    void setQuest(const TQuestBringCreatures& quest);

protected:
    void onInit() override;
    void OnAddButton();
    void OnEditButton();
    void OnRemoveButton();
    void OnRemoveAllButton();
    void OnSelChangeList();
    void OnDblclkList();
    bool OnVKeyToItem(dialogs::KeyPress press);

private:
    EGameVersion _m_mapVersion;
    TQuestBringCreatures::TCreatures _m_creatures;
    std::bitset<kNumCreatureTypes> _m_abAvailableCreature;
    dialogs::List& _m_list = get<dialogs::List>(IDC_QUEST_CREATURE_LIST);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_QUEST_ADD_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_QUEST_EDIT_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_QUEST_REMOVE_BUTTON);
    dialogs::Button& _m_removeAllButton = get<dialogs::Button>(IDC_QUEST_REMOVE_ALL_BUTTON);
};

// Bring resources, five digits of each; valid while one is above 0.
class TQuestBringResourcesDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_BRING_RESOURCES };
    TQuestBringResourcesDlg(TClient* pClient, EGameVersion mapVersion);

    void onOK() override;
    bool isAvailable() const override { return _m_mapVersion >= GAME_VERSION_AB; }
    std::auto_ptr<TQuest> getQuest() const override;
    void setQuest(const TQuestBringResources& quest);

protected:
    void onInit() override;
    void OnChangeRes1Edit();
    void OnChangeRes2Edit();
    void OnChangeRes3Edit();
    void OnChangeRes4Edit();
    void OnChangeRes5Edit();
    void OnChangeRes6Edit();
    void OnChangeRes7Edit();

private:
    void _onQuantityChange(i32 type);

    EGameVersion _m_mapVersion;
    u32 _m_numTypes;
    TArray<u32, kNumGameResourceTypes> _m_aQuantity;
    std::vector<TSpinEdit> _m_aResourceControls;
};

// Be a hero: a class, then one of the version's heroes of the class. The
// page is offered on Shadow of Death maps only, though its class list
// would stop before the planeswalker on a map before Armageddon's Blade.
class TQuestBeASpecificHeroDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_BE_A_SPECIFIC_HERO };
    TQuestBeASpecificHeroDlg(TClient* pClient, const TGameMap* pMap)
        : TQuestTypeDlg(TQuestBeASpecificHeroDlg::IDD, pClient, true), _m_pMap(pMap)
    {
        onSelect(IDC_CLASS_COMBO, &TQuestBeASpecificHeroDlg::OnSelChangeClassCombo);
    }

    void onOK() override;
    bool isAvailable() const override { return _m_pMap->getVersion() >= GAME_VERSION_SOD; }
    std::auto_ptr<TQuest> getQuest() const override;
    void setQuest(const TQuestBeASpecificHero& quest);

protected:
    void onInit() override;
    void OnSelChangeClassCombo();

private:
    const TGameMap* _m_pMap;
    THeroID _m_heroID;
    dialogs::Combo& _m_classCombo = get<dialogs::Combo>(IDC_CLASS_COMBO);
    dialogs::Combo& _m_identityCombo = get<dialogs::Combo>(IDC_IDENTITY_COMBO);
};

// Belong to a player.
class TQuestBelongToASpecificPlayerDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_BELONG_TO_A_SPECIFIC_PLAYER };
    TQuestBelongToASpecificPlayerDlg(TClient* pClient, EGameVersion mapVersion)
        : TQuestTypeDlg(TQuestBelongToASpecificPlayerDlg::IDD, pClient, true), _m_mapVersion(mapVersion)
    {
    }

    void onOK() override;
    bool isAvailable() const override { return _m_mapVersion >= GAME_VERSION_SOD; }
    std::auto_ptr<TQuest> getQuest() const override;
    void setQuest(const TQuestBelongToASpecificPlayer& quest);

protected:
    void onInit() override;

private:
    EGameVersion _m_mapVersion;
    TPlayer _m_player;
    dialogs::Combo& _m_playerCombo = get<dialogs::Combo>(IDC_PLAYER_COMBO);
};
}

// The editor's pages, allocated together, one per quest kind in radio
// order.
struct TEditQuestDlg::_TPages {
    _TPages(TQuestTypeDlg::TClient* pClient, const TGameMap* pMap);

    TQuestNoneDlg m_noneDlg;
    TQuestAchieveExperienceLevelDlg m_experienceLevelDlg;
    TQuestAchievePrimarySkillLevelDlg m_primarySkillLevelDlg;
    TQuestDefeatHeroDlg m_defeatHeroDlg;
    TQuestDefeatMonsterDlg m_defeatMonsterDlg;
    TQuestBringArtifactsDlg m_bringArtifactsDlg;
    TQuestBringCreaturesDlg m_bringCreaturesDlg;
    TQuestBringResourcesDlg m_bringResourcesDlg;
    TQuestBeASpecificHeroDlg m_beASpecificHeroDlg;
    TQuestBelongToASpecificPlayerDlg m_belongToASpecificPlayerDlg;
    TQuestTypeDlg* m_apDlg[s_kNumQuestTypes];
};

// Tell the client only when the validity changes.
void TQuestTypeDlg::_setValid(bool bValid)
{
    if (bValid != _m_bValid) {
        _m_bValid = bValid;
        _m_pClient->onValidityChanged(this, bValid);
    }
}

TQuestAchieveExperienceLevelDlg::TQuestAchieveExperienceLevelDlg(TClient* pClient, EGameVersion mapVersion)
    : TQuestTypeDlg(TQuestAchieveExperienceLevelDlg::IDD, pClient, false), _m_mapVersion(mapVersion)
{
    onChange(IDC_EXPERIENCE_LEVEL_EDIT, &TQuestAchieveExperienceLevelDlg::OnChangeLevelEdit);
    onFocusLost(IDC_EXPERIENCE_LEVEL_EDIT, &TQuestAchieveExperienceLevelDlg::OnKillFocusLevelEdit);
}

void TQuestAchieveExperienceLevelDlg::setQuest(const TQuestAchieveExperienceLevel& quest)
{
    _m_level = quest.getLevel();
    _m_levelEdit.setText(std::to_string(_m_level));
}

std::auto_ptr<TQuest> TQuestAchieveExperienceLevelDlg::getQuest() const
{
    return std::auto_ptr<TQuest>(new TQuestAchieveExperienceLevel(_m_level));
}

void TQuestAchieveExperienceLevelDlg::onInit()
{
    control(IDC_EXPERIENCE_LEVEL_STATIC).setText(SEditQuestDlgText::kExperienceLevelStaticStr);
    _m_level = 1;
    _setValid(true);
    Dialog::onInit();
    _m_levelEdit.setLimit(TDigits<s_kMaxLevel>::getDigits());
    _m_levelSpin.setRange(1, s_kMaxLevel);
    _m_levelEdit.setText("1");
}

void TQuestAchieveExperienceLevelDlg::onOK()
{
    Dialog::onOK();
    sscanf(_m_levelEdit.text().c_str(), "%d", &_m_level);
    _m_level = ::clamp(1, _m_level, i32(s_kMaxLevel));
}

// The quest is valid while the edit reads a level in range.
void TQuestAchieveExperienceLevelDlg::OnChangeLevelEdit()
{
    i32 level = 0;
    sscanf(_m_levelEdit.text().c_str(), "%d", &level);
    _setValid(level >= 1 && level <= s_kMaxLevel);
}

// Leaving a level out of range writes the nearest one back, 1 for text
// that is not a number, and the quest is valid again.
void TQuestAchieveExperienceLevelDlg::OnKillFocusLevelEdit()
{
    i32 level = 0;
    sscanf(_m_levelEdit.text().c_str(), "%d", &level);
    if (level < 1 || level > s_kMaxLevel) {
        level = ::clamp(1, level, i32(s_kMaxLevel));
        _m_levelEdit.setText(std::to_string(level));
        _setValid(true);
    }
}

void TQuestAchievePrimarySkillLevelDlg::OnChangeAttackEdit()
{
    _onLevelChange(ePriSkillAttack);
}

void TQuestAchievePrimarySkillLevelDlg::OnChangeDefenseEdit()
{
    _onLevelChange(ePriSkillDefense);
}

void TQuestAchievePrimarySkillLevelDlg::OnChangeSpellPowerEdit()
{
    _onLevelChange(ePriSkillPower);
}

void TQuestAchievePrimarySkillLevelDlg::OnChangeKnowledgeEdit()
{
    _onLevelChange(ePriSkillKnowledge);
}

// Each primary skill's edit and spin.
static const i32 g_questSkillControlIds[kNumPrimarySkills][2] = {
    { IDC_ATTACK_EDIT, IDC_ATTACK_SPIN },
    { IDC_DEFENSE_EDIT, IDC_DEFENSE_SPIN },
    { IDC_SPELL_POWER_EDIT, IDC_SPELL_POWER_SPIN },
    { IDC_KNOWLEDGE_EDIT, IDC_KNOWLEDGE_SPIN }
};

TQuestAchievePrimarySkillLevelDlg::TQuestAchievePrimarySkillLevelDlg(TClient* pClient, EGameVersion mapVersion)
    : TQuestTypeDlg(TQuestAchievePrimarySkillLevelDlg::IDD, pClient, false), _m_mapVersion(mapVersion)
{
    for (const auto& ids : g_questSkillControlIds)
        _m_aSkillControls.push_back({ get<dialogs::Edit>(ids[0]), get<dialogs::Spin>(ids[1]) });
    onChange(IDC_ATTACK_EDIT, &TQuestAchievePrimarySkillLevelDlg::OnChangeAttackEdit);
    onChange(IDC_DEFENSE_EDIT, &TQuestAchievePrimarySkillLevelDlg::OnChangeDefenseEdit);
    onChange(IDC_SPELL_POWER_EDIT, &TQuestAchievePrimarySkillLevelDlg::OnChangeSpellPowerEdit);
    onChange(IDC_KNOWLEDGE_EDIT, &TQuestAchievePrimarySkillLevelDlg::OnChangeKnowledgeEdit);
}

void TQuestAchievePrimarySkillLevelDlg::setQuest(const TQuestAchievePrimarySkillLevel& quest)
{
    _m_aLevel = quest.getLevels();
    _m_numSkills = 0;
    for (i32 skill = 0; skill < kNumPrimarySkills; skill++) {
        if (_m_aLevel[skill] > 0)
            _m_numSkills++;
        _m_aSkillControls[skill].m_edit.setText(std::to_string(_m_aLevel[skill]));
    }
    _setValid(_m_numSkills > 0);
}

std::auto_ptr<TQuest> TQuestAchievePrimarySkillLevelDlg::getQuest() const
{
    return std::auto_ptr<TQuest>(new TQuestAchievePrimarySkillLevel(_m_aLevel));
}

void TQuestAchievePrimarySkillLevelDlg::onInit()
{
    control(IDC_ATTACK_STATIC).setText(SEditQuestDlgText::kAttackSkillStaticStr);
    control(IDC_DEFENSE_STATIC).setText(SEditQuestDlgText::kDefenseSkillStaticStr);
    control(IDC_SPELL_POWER_STATIC).setText(SEditQuestDlgText::kSpellPowerStaticStr);
    control(IDC_KNOWLEDGE_STATIC).setText(SEditQuestDlgText::kKnowledgeStaticStr);
    i32 skill;
    for (skill = 0; skill < kNumPrimarySkills; skill++)
        _m_aLevel[skill] = 0;
    _m_numSkills = 0;
    _setValid(false);
    Dialog::onInit();
    for (skill = 0; skill < kNumPrimarySkills; skill++) {
        _m_aSkillControls[skill].m_edit.setLimit(TDigits<s_kMaxLevel>::getDigits());
        _m_aSkillControls[skill].m_edit.setText("0");
        _m_aSkillControls[skill].m_spin.setRange(0, s_kMaxLevel);
    }
}

// The levels are kept current as the edits change.
void TQuestAchievePrimarySkillLevelDlg::onOK()
{
}

// Keep a skill's level and the count of skills above 0; the quest becomes
// valid when the count leaves 0 and invalid when it returns to 0.
void TQuestAchievePrimarySkillLevelDlg::_onLevelChange(i32 skill)
{
    i32 level = 0;
    sscanf(_m_aSkillControls[skill].m_edit.text().c_str(), "%d", &level);
    i32 oldLevel = _m_aLevel[skill];
    _m_aLevel[skill] = level;
    if (level == 0) {
        if (oldLevel != 0 && --_m_numSkills == 0)
            _setValid(false);
    } else if (oldLevel == 0 && _m_numSkills++ == 0)
        _setValid(true);
}

bool TQuestDefeatHeroDlg::isAvailable() const
{
    return _m_pMap->getVersion() >= GAME_VERSION_AB && _m_heroCombo.count() > 0;
}

void TQuestDefeatHeroDlg::setQuest(const TQuestDefeatHero& quest)
{
    _m_heroLinkID = quest.getHeroLinkID();
    _m_heroCombo.select(_m_heroCombo.itemWith(_m_heroLinkID));
}

std::auto_ptr<TQuest> TQuestDefeatHeroDlg::getQuest() const
{
    return std::auto_ptr<TQuest>(new TQuestDefeatHero(_m_heroLinkID));
}

// List a hero by name and class with its cell and layer, its item data the
// hero's link id. A random hero shows its custom name, if any, with the
// random hero's type name in place of a class.
void TQuestDefeatHeroDlg::_addHero(const THero* pHero, bool bSecondLayer, const TTilePoint& loc)
{
    std::string heroName;
    const TIdentifiedHero* pIdentifiedHero = dynamic_cast<const TIdentifiedHero*>(pHero);
    if (pIdentifiedHero != NULL) {
        const std::string& name = pIdentifiedHero->getBCustomName()
                                      ? pIdentifiedHero->getName()
                                      : _m_pMap->getHeroPrototype(pIdentifiedHero->getHeroID()).getName();
        heroName = TFormattedStdString(kSpecificHeroAndClassFmtStr, name.c_str(),
                                       pIdentifiedHero->getClassTraits().m_name);
    } else if (pHero->getBCustomName())
        heroName = TFormattedStdString(kSpecificHeroAndClassFmtStr, pHero->getName().c_str(),
                                       akAdvObjectTypeTraits[RANDOM_HERO].m_name);
    else
        heroName = akAdvObjectTypeTraits[RANDOM_HERO].m_name;
    TFormattedStdString item(kObjectAtLocationFmtStr, heroName.c_str(), loc.x(), loc.y(), bSecondLayer);
    i32 index = _m_heroCombo.add(item);
    _m_heroCombo.setItemData(index, pHero->getLinkID());
}

// List the heroes of both layers, each at the cell it is entered from: the
// object's location less its trigger offset (the town's, for a visiting
// hero). The quest is valid when there is one.
void TQuestDefeatHeroDlg::onInit()
{
    control(IDC_QUEST_HERO_STATIC).setText(SEditQuestDlgText::kHeroStaticStr);
    Dialog::onInit();
    u32 numLayers = _m_pMap->isTwoLayer() ? 2 : 1;
    for (u32 layerNum = 0; layerNum < numLayers; layerNum++) {
        const TGameMap::TLayer& layer = _m_pMap->getLayer(layerNum);
        for (TGameMap::TLayer::TObjectIDIter it = layer.objectIDBegin(); it != layer.objectIDEnd(); ++it) {
            const TGameObject* pObject = layer.getPObject(*it);
            const THero* pHero = dynamic_cast<const THero*>(pObject);
            if (pHero != NULL)
                _addHero(pHero, layerNum != 0, layer.getObjectLoc(*it) - pHero->getTriggerLoc());
            else {
                const TTown* pTown = dynamic_cast<const TTown*>(pObject);
                if (pTown != NULL && pTown->getPVisitingHero() != NULL)
                    _addHero(pTown->getPVisitingHero(), layerNum != 0,
                             layer.getObjectLoc(*it) - pTown->getTriggerLoc());
            }
        }
    }
    if (_m_heroCombo.count() > 0) {
        _m_heroCombo.select(0);
        _setValid(true);
    }
}

void TQuestDefeatHeroDlg::onOK()
{
    Dialog::onOK();
    _m_heroLinkID = _m_heroCombo.itemData(_m_heroCombo.selected());
}

bool TQuestDefeatMonsterDlg::isAvailable() const
{
    return _m_pMap->getVersion() >= GAME_VERSION_AB && _m_monsterCombo.count() > 0;
}

void TQuestDefeatMonsterDlg::setQuest(const TQuestDefeatMonster& quest)
{
    _m_monsterLinkID = quest.getMonsterLinkID();
    _m_monsterCombo.select(_m_monsterCombo.itemWith(_m_monsterLinkID));
}

std::auto_ptr<TQuest> TQuestDefeatMonsterDlg::getQuest() const
{
    return std::auto_ptr<TQuest>(new TQuestDefeatMonster(_m_monsterLinkID));
}

// List a monster by its army name, or as a random monster, at its cell.
void TQuestDefeatMonsterDlg::_addMonster(const TMonster* pMonster, bool bSecondLayer, const TTilePoint& loc)
{
    const char* monsterName;
    if (pMonster->getType() == MONSTER)
        monsterName = GetArmyName(pMonster->getCreatureType(), pMonster->getQuantity());
    else
        monsterName = pMonster->getQuantity() == 1 ? kRandomMonsterStr : kRandomMonstersStr;
    TFormattedStdString item(kObjectAtLocationFmtStr, monsterName, loc.x(), loc.y(), bSecondLayer);
    i32 index = _m_monsterCombo.add(item);
    _m_monsterCombo.setItemData(index, pMonster->getLinkID());
}

void TQuestDefeatMonsterDlg::onInit()
{
    control(IDC_QUEST_MONSTER_STATIC).setText(SEditQuestDlgText::kMonsterStaticStr);
    Dialog::onInit();
    u32 numLayers = _m_pMap->isTwoLayer() ? 2 : 1;
    for (u32 layerNum = 0; layerNum < numLayers; layerNum++) {
        const TGameMap::TLayer& layer = _m_pMap->getLayer(layerNum);
        for (TGameMap::TLayer::TObjectIDIter it = layer.objectIDBegin(); it != layer.objectIDEnd(); ++it) {
            const TMonster* pMonster = dynamic_cast<const TMonster*>(layer.getPObject(*it));
            if (pMonster != NULL)
                _addMonster(pMonster, layerNum != 0, layer.getObjectLoc(*it) - pMonster->getTriggerLoc());
        }
    }
    if (_m_monsterCombo.count() > 0) {
        _m_monsterCombo.select(0);
        _setValid(true);
    }
}

void TQuestDefeatMonsterDlg::onOK()
{
    Dialog::onOK();
    _m_monsterLinkID = _m_monsterCombo.itemData(_m_monsterCombo.selected());
}

TQuestBringArtifactsDlg::TQuestBringArtifactsDlg(TClient* pClient, EGameVersion mapVersion)
    : TQuestTypeDlg(TQuestBringArtifactsDlg::IDD, pClient, false), _m_mapVersion(mapVersion)
{
    onClick(IDC_QUEST_ADD_BUTTON, &TQuestBringArtifactsDlg::OnAddButton);
    onClick(IDC_QUEST_EDIT_BUTTON, &TQuestBringArtifactsDlg::OnEditButton);
    onClick(IDC_QUEST_REMOVE_BUTTON, &TQuestBringArtifactsDlg::OnRemoveButton);
    onClick(IDC_QUEST_REMOVE_ALL_BUTTON, &TQuestBringArtifactsDlg::OnRemoveAllButton);
    onSelect(IDC_ARTIFACT_LIST, &TQuestBringArtifactsDlg::OnSelChangeList);
    onDoubleClick(IDC_ARTIFACT_LIST, &TQuestBringArtifactsDlg::OnDblclkList);
    onKey(IDC_ARTIFACT_LIST, &TQuestBringArtifactsDlg::OnVKeyToItem);
}

// List the quest's artifacts in two columns; the quest is valid with one.
void TQuestBringArtifactsDlg::setQuest(const TQuestBringArtifacts& quest)
{
    _m_list.clear();
    _m_artifacts = quest.getArtifacts();
    for (std::multiset<TArtifact>::const_iterator it = _m_artifacts.begin(); it != _m_artifacts.end(); ++it)
        _m_list.setItemData(_m_list.add(akArtifactTraits[*it].m_name), *it);
    i32 count = _m_list.count();
    _m_addButton.enable(u32(count) < _getMaxArtifacts());
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(count > 0);
    _setValid(count > 0);
}

std::auto_ptr<TQuest> TQuestBringArtifactsDlg::getQuest() const
{
    return std::auto_ptr<TQuest>(new TQuestBringArtifacts(_m_artifacts));
}

void TQuestBringArtifactsDlg::onInit()
{
    control(IDC_QUEST_ARTIFACTS_STATIC).setText(SEditQuestDlgText::kArtifactsStaticStr);
    control(IDC_QUEST_ADD_BUTTON).setText(SEditQuestDlgText::kAddButtonStr);
    control(IDC_QUEST_EDIT_BUTTON).setText(SEditQuestDlgText::kEditButtonStr);
    control(IDC_QUEST_REMOVE_BUTTON).setText(SEditQuestDlgText::kRemoveButtonStr);
    control(IDC_QUEST_REMOVE_ALL_BUTTON).setText(SEditQuestDlgText::kRemoveAllButtonStr);
    _setValid(false);
    Dialog::onInit();
    _m_list.setColumnWidth(_m_list.innerWidth() / 2);
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(false);
}

void TQuestBringArtifactsDlg::onOK()
{
    Dialog::onOK();
    _m_artifacts.clear();
    i32 count = _m_list.count();
    for (i32 index = 0; index < count; index++)
        _m_artifacts.insert(TArtifact(_m_list.itemData(index)));
}

void TQuestBringArtifactsDlg::OnAddButton()
{
    TSelectArtifactDlg dlg(_m_mapVersion, eArtifactNone);
    if (dlg.run() == IDOK) {
        TArtifact artifact = TArtifact(dlg.getArtifact());
        _m_list.setItemData(_m_list.add(akArtifactTraits[artifact].m_name), artifact);
        _m_addButton.enable(u32(_m_list.count()) < _getMaxArtifacts());
        _m_removeAllButton.enable();
        _setValid(true);
    }
}

void TQuestBringArtifactsDlg::OnEditButton()
{
    i32 index = _m_list.selected();
    TArtifact artifact = TArtifact(_m_list.itemData(index));
    TSelectArtifactDlg dlg(_m_mapVersion, artifact);
    if (dlg.run() == IDOK) {
        TArtifact newArtifact = TArtifact(dlg.getArtifact());
        if (newArtifact != artifact) {
            _m_list.removeItem(index);
            _m_list.insert(index, akArtifactTraits[newArtifact].m_name);
            _m_list.setItemData(index, newArtifact);
            _m_list.select(index);
        }
    }
}

// Remove the selected artifact and select the one that takes its place,
// or the new last one; an emptied list makes the quest invalid.
void TQuestBringArtifactsDlg::OnRemoveButton()
{
    i32 index = _m_list.selected();
    _m_list.removeItem(index);
    _m_addButton.enable();
    i32 count = _m_list.count();
    if (count > 0)
        _m_list.select(index < count ? index : count - 1);
    else {
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
        _m_removeAllButton.enable(false);
        _setValid(false);
    }
}

void TQuestBringArtifactsDlg::OnRemoveAllButton()
{
    i32 count = _m_list.count();
    if (_m_list.selected() == -1)
        _m_list.select(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TQuestBringArtifactsDlg::OnSelChangeList()
{
    _m_editButton.enable();
    _m_removeButton.enable();
}

void TQuestBringArtifactsDlg::OnDblclkList()
{
    if (_m_list.selected() != -1)
        OnEditButton();
}

// Delete removes the selected entry.
bool TQuestBringArtifactsDlg::OnVKeyToItem(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_list.selected() == -1)
        return false;
    OnRemoveButton();
    return true;
}

TQuestBringCreaturesDlg::TQuestBringCreaturesDlg(TClient* pClient, EGameVersion mapVersion)
    : TQuestTypeDlg(TQuestBringCreaturesDlg::IDD, pClient, false),
      _m_mapVersion(mapVersion),
      _m_abAvailableCreature(~std::bitset<kNumCreatureTypes>())
{
    onClick(IDC_QUEST_ADD_BUTTON, &TQuestBringCreaturesDlg::OnAddButton);
    onClick(IDC_QUEST_EDIT_BUTTON, &TQuestBringCreaturesDlg::OnEditButton);
    onClick(IDC_QUEST_REMOVE_BUTTON, &TQuestBringCreaturesDlg::OnRemoveButton);
    onClick(IDC_QUEST_REMOVE_ALL_BUTTON, &TQuestBringCreaturesDlg::OnRemoveAllButton);
    onSelect(IDC_QUEST_CREATURE_LIST, &TQuestBringCreaturesDlg::OnSelChangeList);
    onDoubleClick(IDC_QUEST_CREATURE_LIST, &TQuestBringCreaturesDlg::OnDblclkList);
    onKey(IDC_QUEST_CREATURE_LIST, &TQuestBringCreaturesDlg::OnVKeyToItem);
}

// A stack as the number of its row: the creature in the low word, the
// quantity in the high word.
static u32 packStack(const TCreatureStack& stack)
{
    return u32(stack.getCreatureType()) | u32(stack.getQuantity()) << 16;
}

static TCreatureStack unpackStack(u32 data)
{
    return TCreatureStack(TCreatureType(data & 0xffff), data >> 16);
}

static std::string describeStack(const TCreatureStack& stack)
{
    return TFormattedStdString("%s\t%d", akCreatureTypeTraits[stack.getCreatureType()].m_name, stack.getQuantity());
}

// List the quest's stacks; a listed creature is no longer available.
//
// Retail bug: the buttons are not updated. Opening a bring-creatures quest
// that already asks for seven stacks leaves Add enabled, so an eighth
// stack can be added, and Remove All stays disabled until a stack is
// added.
void TQuestBringCreaturesDlg::setQuest(const TQuestBringCreatures& quest)
{
    _m_creatures = quest.getCreatures();
    _m_abAvailableCreature = ~std::bitset<kNumCreatureTypes>();
    for (TQuestBringCreatures::TCreatures::const_iterator it = _m_creatures.begin(); it != _m_creatures.end();
         ++it) {
        TCreatureStack stack(it->first, it->second);
        _m_list.setItemData(_m_list.add(describeStack(stack)), packStack(stack));
        _m_abAvailableCreature.set(stack.getCreatureType(), false);
    }
    _setValid(true);
}

std::auto_ptr<TQuest> TQuestBringCreaturesDlg::getQuest() const
{
    return std::auto_ptr<TQuest>(new TQuestBringCreatures(_m_creatures));
}

void TQuestBringCreaturesDlg::onInit()
{
    control(IDC_QUEST_CREATURE_TYPE_STATIC).setText(SEditQuestDlgText::kCreatureTypeStaticStr);
    control(IDC_QUEST_QUANTITY_STATIC).setText(SEditQuestDlgText::kQuantityStaticStr);
    control(IDC_QUEST_ADD_BUTTON).setText(SEditQuestDlgText::kAddButtonStr);
    control(IDC_QUEST_EDIT_BUTTON).setText(SEditQuestDlgText::kEditButtonStr);
    control(IDC_QUEST_REMOVE_BUTTON).setText(SEditQuestDlgText::kRemoveButtonStr);
    control(IDC_QUEST_REMOVE_ALL_BUTTON).setText(SEditQuestDlgText::kRemoveAllButtonStr);
    _setValid(false);
    Dialog::onInit();
    _m_list.setTabStops({ 171 });
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(false);
}

void TQuestBringCreaturesDlg::onOK()
{
    Dialog::onOK();
    _m_creatures.clear();
    i32 count = _m_list.count();
    for (i32 index = 0; index < count; index++) {
        TCreatureStack stack = unpackStack(_m_list.itemData(index));
        _m_creatures[stack.getCreatureType()] = stack.getQuantity();
    }
}

void TQuestBringCreaturesDlg::OnAddButton()
{
    TEditCreatureStackDlg dlg(_m_mapVersion, _m_abAvailableCreature);
    if (dlg.run() == IDOK) {
        TCreatureStack stack = dlg.getStack();
        _m_list.setItemData(_m_list.add(describeStack(stack)), packStack(stack));
        _m_abAvailableCreature.set(stack.getCreatureType(), false);
        _m_addButton.enable(_m_list.count() < s_kMaxStacks);
        _m_removeAllButton.enable();
        _setValid(true);
    }
}

// A stack edited to another creature frees the old creature and takes the
// new one.
void TQuestBringCreaturesDlg::OnEditButton()
{
    i32 index = _m_list.selected();
    TCreatureStack oldStack = unpackStack(_m_list.itemData(index));
    TEditCreatureStackDlg dlg(oldStack, _m_mapVersion, _m_abAvailableCreature);
    if (dlg.run() == IDOK) {
        TCreatureStack stack = dlg.getStack();
        if (!(stack == oldStack)) {
            _m_abAvailableCreature.set(oldStack.getCreatureType(), true);
            _m_list.removeItem(index);
            _m_list.insert(index, describeStack(stack));
            _m_list.setItemData(index, packStack(stack));
            _m_list.select(index);
            _m_abAvailableCreature.set(stack.getCreatureType(), false);
        }
    }
}

void TQuestBringCreaturesDlg::OnRemoveButton()
{
    i32 index = _m_list.selected();
    _m_abAvailableCreature.set(unpackStack(_m_list.itemData(index)).getCreatureType(), true);
    _m_list.removeItem(index);
    _m_addButton.enable();
    i32 count = _m_list.count();
    if (count > 0) {
        if (index >= count)
            index = count - 1;
        _m_list.select(index);
    } else {
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
        _m_removeAllButton.enable(false);
        _setValid(false);
    }
}

void TQuestBringCreaturesDlg::OnRemoveAllButton()
{
    i32 count = _m_list.count();
    if (_m_list.selected() == -1)
        _m_list.select(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TQuestBringCreaturesDlg::OnSelChangeList()
{
    _m_editButton.enable();
    _m_removeButton.enable();
}

void TQuestBringCreaturesDlg::OnDblclkList()
{
    if (_m_list.selected() != -1)
        OnEditButton();
}

bool TQuestBringCreaturesDlg::OnVKeyToItem(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_list.selected() == -1)
        return false;
    OnRemoveButton();
    return true;
}

void TQuestBringResourcesDlg::OnChangeRes1Edit()
{
    _onQuantityChange(eResourceWood);
}

void TQuestBringResourcesDlg::OnChangeRes2Edit()
{
    _onQuantityChange(eResourceMercury);
}

void TQuestBringResourcesDlg::OnChangeRes3Edit()
{
    _onQuantityChange(eResourceOre);
}

void TQuestBringResourcesDlg::OnChangeRes4Edit()
{
    _onQuantityChange(eResourceSulfur);
}

void TQuestBringResourcesDlg::OnChangeRes5Edit()
{
    _onQuantityChange(eResourceCrystal);
}

void TQuestBringResourcesDlg::OnChangeRes6Edit()
{
    _onQuantityChange(eResourceGems);
}

void TQuestBringResourcesDlg::OnChangeRes7Edit()
{
    _onQuantityChange(eResourceGold);
}

// Each resource's edit and spin.
static const i32 g_questResourceControlIds[kNumGameResourceTypes][2] = {
    { IDC_RESOURCE1_EDIT, IDC_RESOURCE1_SPIN },
    { IDC_RESOURCE2_EDIT, IDC_RESOURCE2_SPIN },
    { IDC_RESOURCE3_EDIT, IDC_RESOURCE3_SPIN },
    { IDC_RESOURCE4_EDIT, IDC_RESOURCE4_SPIN },
    { IDC_RESOURCE5_EDIT, IDC_RESOURCE5_SPIN },
    { IDC_RESOURCE6_EDIT, IDC_RESOURCE6_SPIN },
    { IDC_RESOURCE7_EDIT, IDC_RESOURCE7_SPIN }
};

TQuestBringResourcesDlg::TQuestBringResourcesDlg(TClient* pClient, EGameVersion mapVersion)
    : TQuestTypeDlg(TQuestBringResourcesDlg::IDD, pClient, false), _m_mapVersion(mapVersion)
{
    for (const auto& ids : g_questResourceControlIds)
        _m_aResourceControls.push_back({ get<dialogs::Edit>(ids[0]), get<dialogs::Spin>(ids[1]) });
    onChange(IDC_RESOURCE1_EDIT, &TQuestBringResourcesDlg::OnChangeRes1Edit);
    onChange(IDC_RESOURCE2_EDIT, &TQuestBringResourcesDlg::OnChangeRes2Edit);
    onChange(IDC_RESOURCE3_EDIT, &TQuestBringResourcesDlg::OnChangeRes3Edit);
    onChange(IDC_RESOURCE4_EDIT, &TQuestBringResourcesDlg::OnChangeRes4Edit);
    onChange(IDC_RESOURCE5_EDIT, &TQuestBringResourcesDlg::OnChangeRes5Edit);
    onChange(IDC_RESOURCE6_EDIT, &TQuestBringResourcesDlg::OnChangeRes6Edit);
    onChange(IDC_RESOURCE7_EDIT, &TQuestBringResourcesDlg::OnChangeRes7Edit);
}

void TQuestBringResourcesDlg::setQuest(const TQuestBringResources& quest)
{
    _m_aQuantity = quest.getQuantities();
    _m_numTypes = 0;
    for (i32 type = 0; type < kNumGameResourceTypes; type++) {
        if (_m_aQuantity[type] > 0)
            _m_numTypes++;
        _m_aResourceControls[type].m_edit.setText(std::to_string(i32(_m_aQuantity[type])));
    }
    _setValid(_m_numTypes > 0);
}

std::auto_ptr<TQuest> TQuestBringResourcesDlg::getQuest() const
{
    return std::auto_ptr<TQuest>(new TQuestBringResources(_m_aQuantity));
}

void TQuestBringResourcesDlg::onInit()
{
    control(IDC_QUEST_RES1_STATIC).setText(SEditQuestDlgText::kRes0StaticStr);
    control(IDC_QUEST_RES2_STATIC).setText(SEditQuestDlgText::kRes1StaticStr);
    control(IDC_QUEST_RES3_STATIC).setText(SEditQuestDlgText::kRes2StaticStr);
    control(IDC_QUEST_RES4_STATIC).setText(SEditQuestDlgText::kRes3StaticStr);
    control(IDC_QUEST_RES5_STATIC).setText(SEditQuestDlgText::kRes4StaticStr);
    control(IDC_QUEST_RES6_STATIC).setText(SEditQuestDlgText::kRes5StaticStr);
    control(IDC_QUEST_RES7_STATIC).setText(SEditQuestDlgText::kRes6StaticStr);
    i32 type;
    for (type = 0; type < kNumGameResourceTypes; type++)
        _m_aQuantity[type] = 0;
    _m_numTypes = 0;
    _setValid(false);
    Dialog::onInit();
    for (type = 0; type < kNumGameResourceTypes; type++) {
        _m_aResourceControls[type].m_edit.setLimit(TDigits<kMaxSpinQuantity>::getDigits());
        _m_aResourceControls[type].m_edit.setText("0");
        _m_aResourceControls[type].m_spin.setRange(0, kMaxSpinQuantity);
    }
}

// The quantities are kept current as the edits change.
void TQuestBringResourcesDlg::onOK()
{
}

// Keep a resource's quantity and the count of resources above 0, as
// _onLevelChange does for the skills.
void TQuestBringResourcesDlg::_onQuantityChange(i32 type)
{
    i32 quantity = 0;
    sscanf(_m_aResourceControls[type].m_edit.text().c_str(), "%d", &quantity);
    i32 oldQuantity = _m_aQuantity[type];
    _m_aQuantity[type] = quantity;
    if (quantity == 0) {
        if (oldQuantity != 0 && --_m_numTypes == 0)
            _setValid(false);
    } else if (oldQuantity == 0 && _m_numTypes++ == 0)
        _setValid(true);
}

// Select the hero's class, refilling the hero combo when it changes, then
// the hero. A hero that the map's version lacks, which another program can ask
// for, is not in the list; it stays unless the user picks another. The original
// never stopped looking for it.
void TQuestBeASpecificHeroDlg::setQuest(const TQuestBeASpecificHero& quest)
{
    _m_heroID = THeroID(quest.getHeroID());
    THeroClass heroClass = THero::s_akTraits[_m_heroID].m_class;
    i32 index = _m_classCombo.itemWith(heroClass);
    if (_m_classCombo.selected() != index) {
        _m_classCombo.select(index);
        OnSelChangeClassCombo();
    }
    _m_identityCombo.select(_m_identityCombo.itemWith(_m_heroID));
}

std::auto_ptr<TQuest> TQuestBeASpecificHeroDlg::getQuest() const
{
    return std::auto_ptr<TQuest>(new TQuestBeASpecificHero(_m_heroID));
}

void TQuestBeASpecificHeroDlg::onInit()
{
    control(IDC_PLACEHOLDER_CLASS_STATIC).setText(SEditQuestDlgText::kClassStaticStr);
    control(IDC_HERO_IDENTITY_STATIC).setText(SEditQuestDlgText::kIdentityStaticStr);
    Dialog::onInit();
    EGameVersion mapVersion = _m_pMap->getVersion();
    i32 numClasses = mapVersion >= GAME_VERSION_AB ? kNumHeroClasses : eClassPlaneswalker;
    for (i32 heroClass = 0; heroClass < numClasses; heroClass++)
        _m_classCombo.setItemData(_m_classCombo.add(THero::s_akClassTraits[heroClass].m_name), heroClass);
    _m_classCombo.select(0);
    const THero::TClassTraits& classTraits = THero::s_akClassTraits[_m_classCombo.itemData(0)];
    for (std::set<THeroID>::const_iterator it = classTraits.m_heroes.begin(); it != classTraits.m_heroes.end(); ++it) {
        if (THero::s_akTraits[*it].m_gameVersions.test(mapVersion))
            _m_identityCombo.setItemData(
                _m_identityCombo.add(_m_pMap->getHeroPrototype(*it).getName()), *it);
    }
    _m_identityCombo.select(0);
    _m_heroID = THeroID(_m_identityCombo.itemData(0));
}

void TQuestBeASpecificHeroDlg::onOK()
{
    Dialog::onOK();
    _m_heroID = THeroID(_m_identityCombo.selectedData(_m_heroID));
}

// List the class's heroes that the map's version has and select the
// first.
void TQuestBeASpecificHeroDlg::OnSelChangeClassCombo()
{
    i32 heroClass = _m_classCombo.itemData(_m_classCombo.selected());
    _m_identityCombo.clear();
    EGameVersion mapVersion = _m_pMap->getVersion();
    const THero::TClassTraits& classTraits = THero::s_akClassTraits[heroClass];
    for (std::set<THeroID>::const_iterator it = classTraits.m_heroes.begin(); it != classTraits.m_heroes.end(); ++it) {
        if (THero::s_akTraits[*it].m_gameVersions.test(mapVersion))
            _m_identityCombo.setItemData(
                _m_identityCombo.add(_m_pMap->getHeroPrototype(*it).getName()), *it);
    }
    _m_identityCombo.select(0);
}

void TQuestBelongToASpecificPlayerDlg::setQuest(const TQuestBelongToASpecificPlayer& quest)
{
    _m_player = quest.getPlayer();
    _m_playerCombo.select(_m_playerCombo.itemWith(_m_player));
}

std::auto_ptr<TQuest> TQuestBelongToASpecificPlayerDlg::getQuest() const
{
    return std::auto_ptr<TQuest>(new TQuestBelongToASpecificPlayer(_m_player));
}

void TQuestBelongToASpecificPlayerDlg::onInit()
{
    control(IDC_QUEST_PLAYER_STATIC).setText(SEditQuestDlgText::kPlayerStaticStr);
    Dialog::onInit();
    for (i32 player = 0; player < kNumPlayers; player++)
        _m_playerCombo.setItemData(_m_playerCombo.add(akPlayerTraits[player].m_pName), player);
    _m_playerCombo.select(0);
    _m_player = TPlayer(_m_playerCombo.itemData(0));
}

void TQuestBelongToASpecificPlayerDlg::onOK()
{
    Dialog::onOK();
    _m_player = TPlayer(_m_playerCombo.itemData(_m_playerCombo.selected()));
}

TEditQuestDlg::_TPages::_TPages(TQuestTypeDlg::TClient* pClient, const TGameMap* pMap)
    : m_noneDlg(pClient),
      m_experienceLevelDlg(pClient, pMap->getVersion()),
      m_primarySkillLevelDlg(pClient, pMap->getVersion()),
      m_defeatHeroDlg(pClient, pMap),
      m_defeatMonsterDlg(pClient, pMap),
      m_bringArtifactsDlg(pClient, pMap->getVersion()),
      m_bringCreaturesDlg(pClient, pMap->getVersion()),
      m_bringResourcesDlg(pClient, pMap->getVersion()),
      m_beASpecificHeroDlg(pClient, pMap),
      m_belongToASpecificPlayerDlg(pClient, pMap->getVersion())
{
    m_apDlg[eQuestNone] = &m_noneDlg;
    m_apDlg[eQuestAchieveExperienceLevel] = &m_experienceLevelDlg;
    m_apDlg[eQuestAchievePrimarySkillLevel] = &m_primarySkillLevelDlg;
    m_apDlg[eQuestDefeatHero] = &m_defeatHeroDlg;
    m_apDlg[eQuestDefeatMonster] = &m_defeatMonsterDlg;
    m_apDlg[eQuestBringArtifacts] = &m_bringArtifactsDlg;
    m_apDlg[eQuestBringCreatures] = &m_bringCreaturesDlg;
    m_apDlg[eQuestBringResources] = &m_bringResourcesDlg;
    m_apDlg[eQuestBeASpecificHero] = &m_beASpecificHeroDlg;
    m_apDlg[eQuestBelongToASpecificPlayer] = &m_belongToASpecificPlayerDlg;
}

// Each quest kind's radio.
static const i32 g_questTypeRadioIds[TEditQuestDlg::s_kNumQuestTypes] = {
    IDC_NONE_RADIO,
    IDC_EXPERIENCE_LEVEL_RADIO,
    IDC_PRIMARY_SKILL_LEVEL_RADIO,
    IDC_DEFEAT_HERO_RADIO,
    IDC_DEFEAT_MONSTER_RADIO,
    IDC_BRING_ARTIFACTS_RADIO,
    IDC_BRING_CREATURES_RADIO,
    IDC_BRING_RESOURCES_RADIO,
    IDC_BE_A_SPECIFIC_HERO_RADIO,
    IDC_BELONG_TO_A_SPECIFIC_PLAYER_RADIO
};

// The dialog edits a copy of the quest.
TEditQuestDlg::TEditQuestDlg(const TQuest* pQuest, const TGameMap* pMap)
    : Dialog(TEditQuestDlg::IDD), _m_pPages(new _TPages(this, pMap)), _m_bInactive(true)
{
    _m_questType = -1;
    if (pQuest != NULL)
        _m_pQuest = pQuest->clone();
    bindRadio(IDC_NONE_RADIO, _m_questType);
    for (i32 id : g_questTypeRadioIds)
        onClick(id, &TEditQuestDlg::OnQuestTypeRadio);
}

TEditQuestDlg::~TEditQuestDlg() = default;

std::auto_ptr<TQuest> TEditQuestDlg::getQuest()
{
    std::auto_ptr<TQuest> pQuest(_m_pQuest);
    _m_pQuest = std::auto_ptr<TQuest>();
    return pQuest;
}

// Show a quest kind's page, check its radio and enable OK with its
// validity.
void TEditQuestDlg::_showPage(i32 questType)
{
    _m_pPages->m_apDlg[_m_questType]->show(false);
    _m_questType = questType;
    showValues();
    TQuestTypeDlg* pDlg = _m_pPages->m_apDlg[_m_questType];
    pDlg->show();
    _m_okButton.enable(pDlg->isValid());
}

void TEditQuestDlg::visit(const TQuestAchieveExperienceLevel& quest)
{
    _m_pPages->m_experienceLevelDlg.setQuest(quest);
    _showPage(eQuestAchieveExperienceLevel);
}

void TEditQuestDlg::visit(const TQuestAchievePrimarySkillLevel& quest)
{
    _m_pPages->m_primarySkillLevelDlg.setQuest(quest);
    _showPage(eQuestAchievePrimarySkillLevel);
}

void TEditQuestDlg::visit(const TQuestDefeatHero& quest)
{
    _m_pPages->m_defeatHeroDlg.setQuest(quest);
    _showPage(eQuestDefeatHero);
}

void TEditQuestDlg::visit(const TQuestDefeatMonster& quest)
{
    _m_pPages->m_defeatMonsterDlg.setQuest(quest);
    _showPage(eQuestDefeatMonster);
}

void TEditQuestDlg::visit(const TQuestBringArtifacts& quest)
{
    _m_pPages->m_bringArtifactsDlg.setQuest(quest);
    _showPage(eQuestBringArtifacts);
}

void TEditQuestDlg::visit(const TQuestBringCreatures& quest)
{
    _m_pPages->m_bringCreaturesDlg.setQuest(quest);
    _showPage(eQuestBringCreatures);
}

void TEditQuestDlg::visit(const TQuestBringResources& quest)
{
    _m_pPages->m_bringResourcesDlg.setQuest(quest);
    _showPage(eQuestBringResources);
}

void TEditQuestDlg::visit(const TQuestBeASpecificHero& quest)
{
    _m_pPages->m_beASpecificHeroDlg.setQuest(quest);
    _showPage(eQuestBeASpecificHero);
}

void TEditQuestDlg::visit(const TQuestBelongToASpecificPlayer& quest)
{
    _m_pPages->m_belongToASpecificPlayerDlg.setQuest(quest);
    _showPage(eQuestBelongToASpecificPlayer);
}

// Make every page and put it where the frame is, disable the kinds the map's
// version lacks, and show the page of the quest being edited.
void TEditQuestDlg::onInit()
{
    setText(SEditQuestDlgText::kCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_SELECT_QUEST_TYPE_STATIC).setText(SEditQuestDlgText::kSelectQuestTypeStaticStr);
    control(IDC_NONE_RADIO).setText(SEditQuestDlgText::kNoneRadioStr);
    control(IDC_EXPERIENCE_LEVEL_RADIO).setText(SEditQuestDlgText::kExperienceLevelRadioStr);
    control(IDC_PRIMARY_SKILL_LEVEL_RADIO).setText(SEditQuestDlgText::kPrimarySkillLevelRadioStr);
    control(IDC_DEFEAT_HERO_RADIO).setText(SEditQuestDlgText::kDefeatHeroRadioStr);
    control(IDC_DEFEAT_MONSTER_RADIO).setText(SEditQuestDlgText::kDefeatMonsterRadioStr);
    control(IDC_BRING_ARTIFACTS_RADIO).setText(SEditQuestDlgText::kArtifactsRadioStr);
    control(IDC_BRING_CREATURES_RADIO).setText(SEditQuestDlgText::kCreaturesRadioStr);
    control(IDC_BRING_RESOURCES_RADIO).setText(SEditQuestDlgText::kResourcesRadioStr);
    control(IDC_BE_A_SPECIFIC_HERO_RADIO).setText(SEditQuestDlgText::kBeHeroRadioStr);
    control(IDC_BELONG_TO_A_SPECIFIC_PLAYER_RADIO).setText(SEditQuestDlgText::kBelongToPlayerRadioStr);
    _m_questType = eQuestNone;
    Dialog::onInit();
    dialogs::Control& frame = control(IDC_FRAME);
    // Each page goes right behind the frame, so the first one comes last.
    for (u32 questType = s_kNumQuestTypes; questType > 0;) {
        TQuestTypeDlg* pDlg = _m_pPages->m_apDlg[--questType];
        pDlg->create(*this);
        pDlg->placeAt(frame);
        control(g_questTypeRadioIds[questType]).enable(pDlg->isAvailable());
    }
    frame.remove();
    _m_pPages->m_apDlg[eQuestNone]->show();
    if (_m_pQuest.get() != NULL)
        _m_pQuest->accept(*this);
    _m_bInactive = false;
}

// Take the shown page's quest; the none page gives no quest.
void TEditQuestDlg::onOK()
{
    Dialog::onOK();
    TQuestTypeDlg* pDlg = _m_pPages->m_apDlg[_m_questType];
    pDlg->onOK();
    _m_pQuest = pDlg->getQuest();
}

void TEditQuestDlg::OnQuestTypeRadio()
{
    _m_pPages->m_apDlg[_m_questType]->show(false);
    takeValues();
    TQuestTypeDlg* pDlg = _m_pPages->m_apDlg[_m_questType];
    pDlg->show();
    _m_okButton.enable(pDlg->isValid());
}

// Only the shown page changes once the dialog is up, so the page is not
// checked.
void TEditQuestDlg::onValidityChanged(TQuestTypeDlg* pDlg, bool bValid)
{
    if (!_m_bInactive)
        _m_okButton.enable(bValid);
}
