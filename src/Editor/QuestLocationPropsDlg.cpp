// The properties dialog a Seer's Hut and a Quest Guard share. The quest's
// description and its default messages are visitors of the quest: the
// description names the target and its location, the messages fill
// seerhut.txt's texts of the quest's kind. The deadline and customized
// messages need an Armageddon's Blade map.
#include "Editor/common.h"

#include <stdio.h>

#include <string>

#include "adventureobjecttype.h"
#include "artifact.h"
#include "questtype.h"
#include "objnames.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "retailobjecttype.h"
#include "textresource.h"
#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/EditQuestDlg.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameMap.h"
#include "Editor/GameResource.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/TimedEvent.h"
#include "Editor/MapObjectRef.h"
#include "Editor/Monster.h"
#include "Editor/Player.h"
#include "Editor/Quest.h"
#include "Editor/QuestLocationPropsDlg.h"
#include "Editor/StringUtil.h"
#include "Editor/Town.h"
#include "Editor/WorldDirections.h"

// seerhut.txt's texts: two heading rows, then five rows per quest kind,
// the proposal, progress and completion messages first; one column per
// quest location kind.
//
//     row      texts
//     0..1     headings
//     2..6     experience level: proposal, progress, completion, ...
//     7..11    primary skill level
//     ...      five rows for each kind below, in order
//     42..46   belong to a specific player
//
//     row = kFirstQuestTextRow + kind * kNumQuestTextRows + message
enum TQuestTexts {
    kExperienceLevelQuestTexts,
    kPrimarySkillLevelQuestTexts,
    kDefeatHeroQuestTexts,
    kDefeatMonsterQuestTexts,
    kBringArtifactsQuestTexts,
    kBringCreaturesQuestTexts,
    kBringResourcesQuestTexts,
    kBeASpecificHeroQuestTexts,
    kBelongToASpecificPlayerQuestTexts
};

namespace {
// One line of the description: what the quest asks for.
class TGetQuestDescFunc : private TQuest::TVisitor {
public:
    TGetQuestDescFunc(const TGameMap* pMap) : _m_pMap(pMap) {}

    std::string operator()(const TQuest* pQuest);

    void visit(const TQuestAchieveExperienceLevel& quest) override;
    void visit(const TQuestAchievePrimarySkillLevel& quest) override;
    void visit(const TQuestDefeatHero& quest) override;
    void visit(const TQuestDefeatMonster& quest) override;
    void visit(const TQuestBringArtifacts& quest) override;
    void visit(const TQuestBringCreatures& quest) override;
    void visit(const TQuestBringResources& quest) override;
    void visit(const TQuestBeASpecificHero& quest) override;
    void visit(const TQuestBelongToASpecificPlayer& quest) override;

private:
    const TGameMap* _m_pMap;
    std::string _m_desc;
};

// A message of the quest as the game words it when not customized.
class TGetDefaultQuestMessageFunc : private TQuest::TVisitor {
public:
    TGetDefaultQuestMessageFunc() : _m_pMap(nullptr) {}

    std::string operator()(const TQuest& quest, const TGameMap* pMap, u32 message, i32 column);

    void visit(const TQuestAchieveExperienceLevel& quest) override;
    void visit(const TQuestAchievePrimarySkillLevel& quest) override;
    void visit(const TQuestDefeatHero& quest) override;
    void visit(const TQuestDefeatMonster& quest) override;
    void visit(const TQuestBringArtifacts& quest) override;
    void visit(const TQuestBringCreatures& quest) override;
    void visit(const TQuestBringResources& quest) override;
    void visit(const TQuestBeASpecificHero& quest) override;
    void visit(const TQuestBelongToASpecificPlayer& quest) override;

private:
    const TGameMap* _m_pMap;
    u32 _m_message;
    i32 _m_column;
    std::string _m_text;
};

const char* getQuestText(TQuestTexts texts, u32 message, i32 column);
}

std::string TGetQuestDescFunc::operator()(const TQuest* pQuest)
{
    if (pQuest != NULL)
        pQuest->accept(*this);
    else
        _m_desc = kNoQuestStr;
    return _m_desc;
}

void TGetQuestDescFunc::visit(const TQuestAchieveExperienceLevel& quest)
{
    _m_desc = TFormattedStdString(kQuestExperienceLevelFmtStr, quest.getLevel());
}

// A single skill reads as one sentence; several are listed on their own
// indented lines under "the following". The other lists do the same.
void TGetQuestDescFunc::visit(const TQuestAchievePrimarySkillLevel& quest)
{
    const TArray<i32, kNumPrimarySkills>& aLevel = quest.getLevels();
    u32 numSkills = 0;
    u32 skill;
    for (skill = 0; skill < kNumPrimarySkills; skill++) {
        if (aLevel[skill] > 0)
            numSkills++;
    }
    if (numSkills == 1) {
        for (skill = 0; aLevel[skill] <= 0; skill++)
            ;
        TFormattedStdString level(kQuestPrimarySkillLevelFmtStr, THero::s_akPrimarySkillTraits[skill].m_name,
                                  aLevel[skill]);
        _m_desc = TFormattedStdString(kQuestAchieveFmtStr, level.c_str());
    } else {
        _m_desc = kQuestAchieveTheFollowingStr;
        for (skill = 0; skill < kNumPrimarySkills; skill++) {
            if (aLevel[skill] > 0) {
                TFormattedStdString line(kQuestPrimarySkillLevelFmtStr, THero::s_akPrimarySkillTraits[skill].m_name,
                                         aLevel[skill]);
                _m_desc += "\r\n\t";
                _m_desc += line;
            }
        }
    }
}

// Name the hero (a town stands for its visiting hero) as "name at (x, y)",
// the location being its entrance.
void TGetQuestDescFunc::visit(const TQuestDefeatHero& quest)
{
    TMapObjectRef heroRef = _m_pMap->getLinkableObjectRef(quest.getHeroLinkID());
    const TGameMap::TLayer& layer = _m_pMap->getLayer(heroRef.getBSecondLayer());
    const TGameObject* pObject = layer.getPObject(heroRef.getObjectID());
    TTilePoint loc = layer.getObjectLoc(heroRef.getObjectID());
    const THero* pHero = dynamic_cast<const THero*>(pObject);
    if (pHero == NULL) {
        const TTown* pTown = dynamic_cast<const TTown*>(pObject);
        pHero = pTown->getPVisitingHero();
        loc -= pTown->getTriggerLoc();
    } else
        loc -= pHero->getTriggerLoc();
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
    TFormattedStdString location(kObjectAtLocationFmtStr, heroName.c_str(), loc.x(), loc.y(),
                                 heroRef.getBSecondLayer());
    _m_desc = TFormattedStdString(kQuestDefeatHeroFmtStr, location.c_str());
}

void TGetQuestDescFunc::visit(const TQuestDefeatMonster& quest)
{
    TMapObjectRef monsterRef = _m_pMap->getLinkableObjectRef(quest.getMonsterLinkID());
    const TGameMap::TLayer& layer = _m_pMap->getLayer(monsterRef.getBSecondLayer());
    const TMonster* pMonster = dynamic_cast<const TMonster*>(layer.getPObject(monsterRef.getObjectID()));
    TTilePoint loc = layer.getObjectLoc(monsterRef.getObjectID()) - pMonster->getTriggerLoc();
    const char* monsterName;
    if (pMonster->getType() == MONSTER)
        monsterName = GetArmyName(pMonster->getCreatureType(), pMonster->getQuantity());
    else
        monsterName = pMonster->getQuantity() == 1 ? kRandomMonsterStr : kRandomMonstersStr;
    TFormattedStdString location(kObjectAtLocationFmtStr, monsterName, loc.x(), loc.y(), monsterRef.getBSecondLayer());
    _m_desc = TFormattedStdString(kQuestDefeatMonsterFmtStr, location.c_str());
}

void TGetQuestDescFunc::visit(const TQuestBringArtifacts& quest)
{
    const std::multiset<TArtifact>& artifacts = quest.getArtifacts();
    if (artifacts.size() == 1)
        _m_desc = TFormattedStdString(kQuestReturnWithArtifactFmtStr, akArtifactTraits[*artifacts.begin()].m_name);
    else {
        _m_desc = kQuestReturnWithTheFollowingStr;
        for (std::multiset<TArtifact>::const_iterator pArtifact = artifacts.begin(); pArtifact != artifacts.end();
             ++pArtifact) {
            _m_desc += "\r\n\t";
            _m_desc += akArtifactTraits[*pArtifact].m_name;
        }
    }
}

void TGetQuestDescFunc::visit(const TQuestBringCreatures& quest)
{
    const TQuestBringCreatures::TCreatures& creatures = quest.getCreatures();
    if (creatures.size() == 1) {
        TFormattedStdString creature("%d %s", creatures.begin()->second,
                                     GetArmyName(creatures.begin()->first, creatures.begin()->second));
        _m_desc = TFormattedStdString(kQuestReturnWithCreaturesFmtStr, creature.c_str());
    } else {
        _m_desc = kQuestReturnWithTheFollowingStr;
        for (TQuestBringCreatures::TCreatures::const_iterator pCreature = creatures.begin();
             pCreature != creatures.end(); ++pCreature) {
            TFormattedStdString line("%d %s", pCreature->second, GetArmyName(pCreature->first, pCreature->second));
            _m_desc += "\r\n\t";
            _m_desc += line;
        }
    }
}

void TGetQuestDescFunc::visit(const TQuestBringResources& quest)
{
    const TArray<u32, kNumGameResourceTypes>& aQuantity = quest.getQuantities();
    u32 numTypes = 0;
    u32 type;
    for (type = 0; type < kNumGameResourceTypes; type++) {
        if (aQuantity[type] > 0)
            numTypes++;
    }
    if (numTypes == 1) {
        for (type = 0; aQuantity[type] <= 0; type++)
            ;
        TFormattedStdString resource("%d %s", aQuantity[type], akGameResourceTypeTraits[type].m_name);
        _m_desc = TFormattedStdString(kQuestReturnWithResourcesFmtStr, resource.c_str());
    } else {
        _m_desc = kQuestReturnWithTheFollowingStr;
        for (type = 0; type < kNumGameResourceTypes; type++) {
            if (aQuantity[type] > 0) {
                TFormattedStdString line("%d %s", aQuantity[type], akGameResourceTypeTraits[type].m_name);
                _m_desc += "\r\n\t";
                _m_desc += line;
            }
        }
    }
}

void TGetQuestDescFunc::visit(const TQuestBeASpecificHero& quest)
{
    THeroID heroID = THeroID(quest.getHeroID());
    THeroClass heroClass = THero::s_akTraits[heroID].m_class;
    const char* className = THero::s_akClassTraits[heroClass].m_name;
    TFormattedStdString hero(kSpecificHeroAndClassFmtStr, _m_pMap->getHeroPrototype(heroID).getName().c_str(),
                             className);
    _m_desc = TFormattedStdString(SSeersHutPropsDlgText::kBeHeroFmtStr, hero.c_str());
}

void TGetQuestDescFunc::visit(const TQuestBelongToASpecificPlayer& quest)
{
    _m_desc = TFormattedStdString(SSeersHutPropsDlgText::kBelongToPlayerFmtStr,
                                  akPlayerTraits[quest.getPlayer()].m_pName);
}

namespace {
// A text of seerhut.txt, loaded on first use and kept.
const char* getQuestText(TQuestTexts texts, u32 message, i32 column)
{
    static TResourcePtr<TSpreadsheetResource> pQuestTexts;
    if (pQuestTexts.get() == NULL) {
        pQuestTexts = TResourcePtr<TSpreadsheetResource>(ResourceManager::GetSpreadsheet("SeerHut.txt"));
        if (pQuestTexts.get() == NULL)
            throw TRuntimeError();
    }
    return pQuestTexts->GetSpreadsheet(kFirstQuestTextRow + texts * kNumQuestTextRows + message, column);
}
}

std::string TGetDefaultQuestMessageFunc::operator()(const TQuest& quest, const TGameMap* pMap, u32 message,
                                                    i32 column)
{
    _m_pMap = pMap;
    _m_message = message;
    _m_column = column;
    quest.accept(*this);
    return _m_text;
}

void TGetDefaultQuestMessageFunc::visit(const TQuestAchieveExperienceLevel& quest)
{
    _m_text = TFormattedStdString(getQuestText(kExperienceLevelQuestTexts, _m_message, _m_column), quest.getLevel());
}

// The required skills as "a 1, b 2 and c 3"; the artifact, creature and
// resource lists are joined the same way.
void TGetDefaultQuestMessageFunc::visit(const TQuestAchievePrimarySkillLevel& quest)
{
    u32 numSkills = 0;
    u32 skill;
    for (skill = 0; skill < kNumPrimarySkills; skill++) {
        if (quest.getLevel(TPrimarySkill(skill)) > 0)
            numSkills++;
    }
    std::string skills;
    skill = 0;
    while (quest.getLevel(TPrimarySkill(skill)) <= 0)
        skill++;
    for (;;) {
        skills += TFormattedStdString("%s %d", THero::s_akPrimarySkillTraits[skill].m_name,
                                      quest.getLevel(TPrimarySkill(skill)));
        if (--numSkills == 0)
            break;
        if (numSkills == 1) {
            skills += ' ';
            skills += kAndStr;
            skills += ' ';
        } else
            skills += ", ";
        while (quest.getLevel(TPrimarySkill(++skill)) <= 0)
            ;
    }
    _m_text = TFormattedStdString(getQuestText(kPrimarySkillLevelQuestTexts, _m_message, _m_column), skills.c_str());
}

void TGetDefaultQuestMessageFunc::visit(const TQuestDefeatHero& quest)
{
    std::string heroName;
    const TGameObject* pObject = _m_pMap->getPLinkableObject(quest.getHeroLinkID());
    if (dynamic_cast<const TRandomHero*>(pObject) != NULL)
        heroName = akAdvObjectTypeTraits[RANDOM_HERO].m_name;
    else {
        const TIdentifiedHero* pHero = dynamic_cast<const TIdentifiedHero*>(pObject);
        heroName = pHero->getBCustomName() ? pHero->getName().c_str()
                                           : _m_pMap->getHeroPrototype(pHero->getHeroID()).getName().c_str();
    }
    _m_text = TFormattedStdString(getQuestText(kDefeatHeroQuestTexts, _m_message, _m_column), heroName.c_str());
}

// The monster's creature (or random monster kind) and the part of the world
// it stands in, with "underground" on the second level.
void TGetDefaultQuestMessageFunc::visit(const TQuestDefeatMonster& quest)
{
    TMapObjectRef monsterRef = _m_pMap->getLinkableObjectRef(quest.getMonsterLinkID());
    const TGameMap::TLayer& layer = _m_pMap->getLayer(monsterRef.getBSecondLayer());
    std::string monsterName;
    const TMonster* pMonster = dynamic_cast<const TMonster*>(layer.getPObject(monsterRef.getObjectID()));
    if (pMonster->getType() == MONSTER)
        monsterName = GetArmyName(pMonster->getCreatureType(), 0);
    else
        monsterName = akAdvObjectTypeTraits[pMonster->getType()].m_name;
    TTilePoint loc = layer.getObjectLoc(monsterRef.getObjectID());
    std::string location(
        akWorldDirectionNames[getWorldDirection(loc, TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight()))]);
    if (monsterRef.getBSecondLayer()) {
        location += ' ';
        location += kUndergroundStr;
    }
    _m_text = TFormattedStdString(getQuestText(kDefeatMonsterQuestTexts, _m_message, _m_column), monsterName.c_str(),
                                  location.c_str());
}

void TGetDefaultQuestMessageFunc::visit(const TQuestBringArtifacts& quest)
{
    std::multiset<TArtifact>::const_iterator pArtifact = quest.getArtifacts().begin();
    std::string artifacts(akArtifactTraits[*pArtifact++].m_name);
    while (pArtifact != quest.getArtifacts().end()) {
        TArtifact artifact = *pArtifact;
        if (++pArtifact == quest.getArtifacts().end()) {
            artifacts += ' ';
            artifacts += kAndStr;
            artifacts += ' ';
        } else
            artifacts += ", ";
        artifacts += akArtifactTraits[artifact].m_name;
    }
    _m_text = TFormattedStdString(getQuestText(kBringArtifactsQuestTexts, _m_message, _m_column), artifacts.c_str());
}

void TGetDefaultQuestMessageFunc::visit(const TQuestBringCreatures& quest)
{
    TQuestBringCreatures::TCreatures::const_iterator pCreature = quest.getCreatures().begin();
    std::string creatures =
        TFormattedStdString("%d %s", pCreature->second, GetArmyName(pCreature->first, pCreature->second));
    ++pCreature;
    while (pCreature != quest.getCreatures().end()) {
        TCreatureType type = pCreature->first;
        i32 quantity = pCreature->second;
        if (++pCreature == quest.getCreatures().end()) {
            creatures += ' ';
            creatures += kAndStr;
            creatures += ' ';
        } else
            creatures += ", ";
        creatures += TFormattedStdString("%d %s", quantity, GetArmyName(type, quantity));
    }
    _m_text = TFormattedStdString(getQuestText(kBringCreaturesQuestTexts, _m_message, _m_column), creatures.c_str());
}

void TGetDefaultQuestMessageFunc::visit(const TQuestBringResources& quest)
{
    const TArray<u32, kNumGameResourceTypes>& aQuantity = quest.getQuantities();
    u32 numTypes = 0;
    u32 type;
    for (type = 0; type < kNumGameResourceTypes; type++) {
        if (aQuantity[type] > 0)
            numTypes++;
    }
    std::string resources;
    type = 0;
    while (aQuantity[type] <= 0)
        type++;
    for (;;) {
        resources += TFormattedStdString("%d %s", aQuantity[type], akGameResourceTypeTraits[type].m_name);
        if (--numTypes == 0)
            break;
        if (numTypes == 1) {
            resources += ' ';
            resources += kAndStr;
            resources += ' ';
        } else
            resources += ", ";
        while (aQuantity[++type] <= 0)
            ;
    }
    _m_text = TFormattedStdString(getQuestText(kBringResourcesQuestTexts, _m_message, _m_column), resources.c_str());
}

void TGetDefaultQuestMessageFunc::visit(const TQuestBeASpecificHero& quest)
{
    _m_text = TFormattedStdString(getQuestText(kBeASpecificHeroQuestTexts, _m_message, _m_column),
                                  _m_pMap->getHeroPrototype(THeroID(quest.getHeroID())).getName().c_str());
}

void TGetDefaultQuestMessageFunc::visit(const TQuestBelongToASpecificPlayer& quest)
{
    _m_text = TFormattedStdString(getQuestText(kBelongToASpecificPlayerQuestTexts, _m_message, _m_column),
                                  akPlayerTraits[quest.getPlayer()].m_pColorName);
}

TQuestLocationPropsDlg::TQuestLocationPropsDlg(i32 id, TGameMap* pMap, bool bSecondLayer, u32 objID,
                                               i32 textColumn)
    : Dialog(id),
      _m_pMap(pMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objID(objID),
      _m_textColumn(textColumn),
      _m_bModified(false),
      _m_pOldLocation(_getOldLocation()),
      _m_pNewMap(NULL),
      _m_pNewLocation(NULL)
{
    onClick(IDC_EDIT_QUEST_BUTTON, &TQuestLocationPropsDlg::OnEditQuestButton);
    onClick(IDC_DEADLINE_CHECK, &TQuestLocationPropsDlg::OnDeadlineCheck);
    onFocusLost(IDC_MONTH_EDIT, &TQuestLocationPropsDlg::OnKillFocusMonthEdit);
    onFocusLost(IDC_WEEK_EDIT, &TQuestLocationPropsDlg::OnKillFocusWeekEdit);
    onFocusLost(IDC_DAY_EDIT, &TQuestLocationPropsDlg::OnKillFocusDayEdit);
    onSelect(IDC_MESSAGE_TAB, &TQuestLocationPropsDlg::OnSelChangeMessageTab);
    onClick(IDC_CUSTOMIZE_MESSAGE_CHECK, &TQuestLocationPropsDlg::OnCustomizeMessageCheck);
    onChange(IDC_MESSAGE_EDIT, &TQuestLocationPropsDlg::OnChangeMessageEdit);
}

TQuestLocationPropsDlg::~TQuestLocationPropsDlg() = default;

const TQuestLocation* TQuestLocationPropsDlg::_getOldLocation() const
{
    const TGameMap* pMap = _m_pMap;
    return dynamic_cast<const TQuestLocation*>(pMap->getLayer(_m_bSecondLayer).getPObject(_m_objID));
}

void TQuestLocationPropsDlg::_setNewMap(TGameMap* pNewMap)
{
    _m_pNewMap = pNewMap;
    _m_pNewLocation = dynamic_cast<TQuestLocation*>(pNewMap->getPLayer(_m_bSecondLayer)->getPObject(_m_objID));
}

// Removing the quest clears and disables the deadline and the messages.
// Changing it refreshes the messages that are not customized. Adding one
// fills the default messages and enables the deadline, the tabs and the
// customize check (the deadline and customizing on Armageddon's Blade maps
// only).
void TQuestLocationPropsDlg::_onQuestChanged(const TQuest* pNewQuest)
{
    if (pNewQuest == NULL) {
        if (_m_deadlineCheck.check()) {
            _m_deadlineCheck.setCheck(0);
            OnDeadlineCheck();
        }
        _m_deadlineCheck.enable(false);
        for (u32 i = 0; i < TQuestLocation::s_kNumMessages; i++) {
            _TMessage& message = _m_aMessage[i];
            if (message.m_bCustomized && message.m_bBlank)
                _removeBlankMessage();
            message.m_text.clear();
            message.m_bCustomized = false;
            message.m_bBlank = false;
        }
        _m_messageTab.select(0);
        _m_curMessage = _m_messageTab.tabData(0);
        _m_messageTab.enable(false);
        _m_customizeMessageCheck.setCheck(0);
        _m_customizeMessageCheck.enable(false);
        _m_messageEdit.setText("");
        _m_messageEdit.enable(false);
    } else if (_m_pQuest.get() != NULL) {
        for (u32 i = 0; i < TQuestLocation::s_kNumMessages; i++) {
            if (!_m_aMessage[i].m_bCustomized)
                _m_aMessage[i].m_text = _getDefaultMessage(pNewQuest, i);
        }
        if (!_m_aMessage[_m_curMessage].m_bCustomized)
            _m_messageEdit.setText(_m_aMessage[_m_curMessage].m_text);
    } else {
        if (_m_pNewMap->getVersion() >= GAME_VERSION_AB)
            _m_deadlineCheck.enable();
        for (u32 i = 0; i < TQuestLocation::s_kNumMessages; i++)
            _m_aMessage[i].m_text = _getDefaultMessage(pNewQuest, i);
        _m_messageTab.enable();
        if (_m_pNewMap->getVersion() >= GAME_VERSION_AB)
            _m_customizeMessageCheck.enable();
        _m_messageEdit.setText(_m_aMessage[_m_curMessage].m_text);
    }
}

// Count the customized messages left blank; OK is disabled while any is.
void TQuestLocationPropsDlg::_addBlankMessage()
{
    if (_m_numBlankMessages++ == 0)
        _m_okButton.enable(false);
}

void TQuestLocationPropsDlg::_removeBlankMessage()
{
    if (--_m_numBlankMessages == 0)
        _m_okButton.enable();
}

std::string TQuestLocationPropsDlg::_getDefaultMessage(const TQuest* pQuest, u32 message) const
{
    return TGetDefaultQuestMessageFunc()(*pQuest, _m_pNewMap, message, _m_textColumn);
}

// Name the controls and copy the quest. A message the location stores is
// customized; an empty one shows the quest's default. The deadline, a day
// count from 0, shows as month, week and day, each from 1:
//
//     deadline = (month - 1) * 28 + (week - 1) * 7 + (day - 1)
//
// The message tabs carry their message number as item data.
//
// Retail bug: a stored message of white space alone does not count as blank, so
// it leaves OK enabled until it is edited.
void TQuestLocationPropsDlg::onInit()
{
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pNewLocation->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_QUEST_GROUP).setText(SSeersHutPropsDlgText::kQuestStaticStr);
    control(IDC_EDIT_QUEST_BUTTON).setText(SSeersHutPropsDlgText::kEditQuestButtonStr);
    control(IDC_DEADLINE_CHECK).setText(SSeersHutPropsDlgText::kHasDeadlineCheckStr);
    control(IDC_MONTH_STATIC).setText(SSeersHutPropsDlgText::kMonthStaticStr);
    control(IDC_WEEK_STATIC).setText(SSeersHutPropsDlgText::kWeekStaticStr);
    control(IDC_DAY_STATIC).setText(SSeersHutPropsDlgText::kDayStaticStr);
    control(IDC_CUSTOMIZE_MESSAGE_CHECK).setText(SSeersHutPropsDlgText::kCustomizeCheckStr);
    _m_bModified = false;
    _m_numBlankMessages = 0;
    if (_m_pNewLocation->getPQuest() != NULL)
        _m_pQuest = _m_pNewLocation->getPQuest()->clone();
    u32 i;
    for (i = 0; i < TQuestLocation::s_kNumMessages; i++) {
        if (_m_pQuest.get() != NULL) {
            const std::string& message = _m_pNewLocation->getMessage(i);
            if (message.empty()) {
                _m_aMessage[i].m_text = _getDefaultMessage(_m_pQuest.get(), i);
                _m_aMessage[i].m_bCustomized = false;
            } else {
                _m_aMessage[i].m_text = message;
                replaceAll(_m_aMessage[i].m_text, "\n", "\r\n");
                _m_aMessage[i].m_bCustomized = true;
            }
        } else
            _m_aMessage[i].m_bCustomized = false;
        _m_aMessage[i].m_bBlank = false;
    }
    Dialog::onInit();
    _m_questEdit.setText(TGetQuestDescFunc(_m_pNewMap)(_m_pQuest.get()));
    _m_monthEdit.setLimit(TDigits<_s_kMaxDeadlineMonths>::getDigits());
    _m_monthSpin.setRange(1, _s_kMaxDeadlineMonths);
    _m_weekEdit.setLimit(TDigits<kNumWeeksPerMonth>::getDigits());
    _m_weekSpin.setRange(1, kNumWeeksPerMonth);
    _m_dayEdit.setLimit(TDigits<kNumDaysPerWeek>::getDigits());
    _m_daySpin.setRange(1, kNumDaysPerWeek);
    u32 deadline = _m_pNewLocation->getDeadline();
    if (deadline != QUEST_NO_DEADLINE) {
        _m_deadlineCheck.setCheck(1);
        u32 day = deadline % kNumDaysPerWeek + 1;
        u32 week = deadline / kNumDaysPerWeek % kNumWeeksPerMonth + 1;
        u32 month = deadline / kNumDaysPerMonth + 1;
        _m_monthEdit.setText(std::to_string(month));
        _m_weekEdit.setText(std::to_string(week));
        _m_dayEdit.setText(std::to_string(day));
    } else {
        if (_m_pQuest.get() == NULL || _m_pNewMap->getVersion() < GAME_VERSION_AB)
            _m_deadlineCheck.enable(false);
        _m_monthStatic.enable(false);
        _m_monthEdit.enable(false);
        _m_monthSpin.enable(false);
        _m_weekStatic.enable(false);
        _m_weekEdit.enable(false);
        _m_weekSpin.enable(false);
        _m_dayStatic.enable(false);
        _m_dayEdit.enable(false);
        _m_daySpin.enable(false);
    }
    const char* const aMessageName[TQuestLocation::s_kNumMessages] = {
        kProposalMessageStr,
        kProgressMessageStr,
        kCompletionMessageStr
    };
    for (i = 0; i < TQuestLocation::s_kNumMessages; i++)
        _m_messageTab.add(aMessageName[i], i);
    _m_messageTab.select(0);
    _m_curMessage = _m_messageTab.tabData(0);
    if (_m_pQuest.get() != NULL) {
        if (_m_pNewMap->getVersion() >= GAME_VERSION_AB) {
            _m_customizeMessageCheck.setCheck(_m_aMessage[_m_curMessage].m_bCustomized);
            _m_messageEdit.enable(_m_aMessage[_m_curMessage].m_bCustomized);
        } else {
            _m_customizeMessageCheck.enable(false);
            _m_messageEdit.enable(false);
        }
        _m_messageEdit.setText(_m_aMessage[_m_curMessage].m_text);
    } else {
        _m_messageTab.enable(false);
        _m_customizeMessageCheck.enable(false);
        _m_messageEdit.enable(false);
    }
}

// Store the quest, its deadline (clamped) and the customized messages (an
// empty message means the default), or clear the quest. The dialog is
// modified when the quest, the deadline or a message differs from the
// location's.
void TQuestLocationPropsDlg::onOK()
{
    Dialog::onOK();
    if (_m_pQuest.get() != NULL) {
        _m_pNewMap->setQuest(TMapObjectRef(_m_bSecondLayer, _m_objID), _m_pQuest);
        if (_m_deadlineCheck.check()) {
            i32 month = 0;
            sscanf(_m_monthEdit.text().c_str(), "%d", &month);
            month = ::clamp(1, month, i32(_s_kMaxDeadlineMonths));
            i32 week = 0;
            sscanf(_m_weekEdit.text().c_str(), "%d", &week);
            week = ::clamp(1, week, i32(kNumWeeksPerMonth));
            i32 day = 0;
            sscanf(_m_dayEdit.text().c_str(), "%d", &day);
            day = ::clamp(1, day, i32(kNumDaysPerWeek));
            _m_pNewLocation->setDeadline((month - 1) * kNumDaysPerMonth + (week - 1) * kNumDaysPerWeek + day - 1);
        } else
            _m_pNewLocation->setDeadline(QUEST_NO_DEADLINE);
        for (u32 i = 0; i < TQuestLocation::s_kNumMessages; i++) {
            if (_m_aMessage[i].m_bCustomized) {
                replaceAll(_m_aMessage[i].m_text, "\r\n", "\n");
                _m_pNewLocation->setMessage(i, _m_aMessage[i].m_text);
            } else
                _m_pNewLocation->setMessage(i, std::string());
        }
    } else if (_m_pNewLocation->getPQuest() != NULL)
        _m_pNewMap->clearQuest(TMapObjectRef(_m_bSecondLayer, _m_objID));
    _m_bModified = _m_bModified
                   || (_m_pNewLocation->getPQuest() != NULL) != (_m_pOldLocation->getPQuest() != NULL)
                   || (_m_pNewLocation->getPQuest() != NULL
                       && !TQuest::equivalent(*_m_pNewLocation->getPQuest(), *_m_pOldLocation->getPQuest()))
                   || _m_pNewLocation->getDeadline() != _m_pOldLocation->getDeadline();
    if (!_m_bModified) {
        for (i32 i = 0; i < TQuestLocation::s_kNumMessages; i++) {
            if (_m_pNewLocation->getMessage(i) != _m_pOldLocation->getMessage(i)) {
                _m_bModified = true;
                break;
            }
        }
    }
}

// Edit the quest in its own dialog; a different quest updates the deadline,
// the messages and the description.
void TQuestLocationPropsDlg::OnEditQuestButton()
{
    TEditQuestDlg dlg(_m_pQuest.get(), _m_pNewMap);
    if (dlg.run() == IDOK) {
        std::auto_ptr<TQuest> pNewQuest = dlg.getQuest();
        if ((pNewQuest.get() != NULL) != (_m_pQuest.get() != NULL)
            || (pNewQuest.get() != NULL && !TQuest::equivalent(*pNewQuest, *_m_pQuest))) {
            _onQuestChanged(pNewQuest.get());
            _m_pQuest = pNewQuest;
            _m_questEdit.setText(TGetQuestDescFunc(_m_pNewMap)(_m_pQuest.get()));
        }
    }
}

// A new deadline starts at month 1, week 1, day 1; removing it empties the
// edits.
void TQuestLocationPropsDlg::OnDeadlineCheck()
{
    if (_m_deadlineCheck.check()) {
        _m_monthStatic.enable();
        _m_monthEdit.enable();
        _m_monthSpin.enable();
        _m_weekStatic.enable();
        _m_weekEdit.enable();
        _m_weekSpin.enable();
        _m_dayStatic.enable();
        _m_dayEdit.enable();
        _m_daySpin.enable();
        _m_monthEdit.setText("1");
        _m_weekEdit.setText("1");
        _m_dayEdit.setText("1");
    } else {
        _m_monthEdit.setText("");
        _m_weekEdit.setText("");
        _m_dayEdit.setText("");
        _m_monthStatic.enable(false);
        _m_monthEdit.enable(false);
        _m_monthSpin.enable(false);
        _m_weekStatic.enable(false);
        _m_weekEdit.enable(false);
        _m_weekSpin.enable(false);
        _m_dayStatic.enable(false);
        _m_dayEdit.enable(false);
        _m_daySpin.enable(false);
    }
}

void TQuestLocationPropsDlg::OnKillFocusMonthEdit()
{
    i32 month = 0;
    sscanf(_m_monthEdit.text().c_str(), "%d", &month);
    if (month < 1 || month > u32(_s_kMaxDeadlineMonths)) {
        month = ::clamp(1, month, i32(_s_kMaxDeadlineMonths));
        _m_monthEdit.setText(std::to_string(month));
    }
}

void TQuestLocationPropsDlg::OnKillFocusWeekEdit()
{
    i32 week = 0;
    sscanf(_m_weekEdit.text().c_str(), "%d", &week);
    if (week < 1 || week > kNumWeeksPerMonth) {
        week = ::clamp(1, week, i32(kNumWeeksPerMonth));
        _m_weekEdit.setText(std::to_string(week));
    }
}

void TQuestLocationPropsDlg::OnKillFocusDayEdit()
{
    i32 day = 0;
    sscanf(_m_dayEdit.text().c_str(), "%d", &day);
    if (day < 1 || day > kNumDaysPerWeek) {
        day = ::clamp(1, day, i32(kNumDaysPerWeek));
        _m_dayEdit.setText(std::to_string(day));
    }
}

void TQuestLocationPropsDlg::OnSelChangeMessageTab()
{
    _m_curMessage = _m_messageTab.tabData(_m_messageTab.selected());
    const _TMessage& message = _m_aMessage[_m_curMessage];
    if (_m_pNewMap->getVersion() >= GAME_VERSION_AB) {
        _m_customizeMessageCheck.setCheck(message.m_bCustomized);
        _m_messageEdit.enable(message.m_bCustomized);
    } else {
        _m_customizeMessageCheck.enable(false);
        _m_messageEdit.enable(false);
    }
    _m_messageEdit.setText(message.m_text);
}

// Customizing lets the message be edited; clearing the check returns it to
// the quest's default text.
void TQuestLocationPropsDlg::OnCustomizeMessageCheck()
{
    _TMessage& message = _m_aMessage[_m_curMessage];
    if (_m_customizeMessageCheck.check()) {
        if (!message.m_bCustomized) {
            message.m_bCustomized = true;
            _m_messageEdit.enable();
        }
    } else if (message.m_bCustomized) {
        message.m_bCustomized = false;
        if (message.m_bBlank)
            _removeBlankMessage();
        message.m_text = _getDefaultMessage(_m_pQuest.get(), _m_curMessage);
        message.m_bBlank = false;
        _m_messageEdit.setText(message.m_text);
        _m_messageEdit.enable(false);
    }
}

// Keep the shown message's text and whether it is blank.
void TQuestLocationPropsDlg::OnChangeMessageEdit()
{
    _TMessage& message = _m_aMessage[_m_curMessage];
    message.m_text = _m_messageEdit.text();
    if (_isspace(message.m_text)) {
        if (!message.m_bBlank) {
            message.m_bBlank = true;
            _addBlankMessage();
        }
    } else if (message.m_bBlank) {
        message.m_bBlank = false;
        _removeBlankMessage();
    }
}
