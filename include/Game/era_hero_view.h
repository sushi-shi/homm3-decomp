#ifndef HOMM3_ERA_HERO_VIEW_H
#define HOMM3_ERA_HERO_VIEW_H

#include "era_choices.h"

class hero;
namespace Era {
struct HeroSheet;
struct HeroSheetResult;
struct HeroDetail;
struct DetailNote;
struct HeroCommand;
struct ButtonOwner;
class HeroAuthority;
hero* selectedHero(const HeroAuthority& authority, const HeroCommand& command);

enum SheetView {
    SheetHero = HeroViewHero, SheetPreview = HeroViewPreview, SheetMeeting = HeroViewMeeting,
    SheetOverview = HeroViewOverview, SheetLevel = HeroViewLevel, SheetCareer = HeroViewCareer,
    SheetDetails = HeroViewDetails, SheetOfficer = HeroViewOfficer
};
enum HeroTopic {
    TopicSpecialty = HeroDetailTopicSpecialty, TopicLuck = HeroDetailTopicLuck, TopicMana = HeroDetailTopicMana,
    TopicDiplomacy = HeroDetailTopicDiplomacy, TopicGathered = HeroDetailTopicGathered,
    TopicArtifact = HeroDetailTopicArtifact, TopicBlessing = HeroDetailTopicBlessing,
    TopicCurses = HeroDetailTopicCurses, TopicFate = HeroDetailTopicFate
};
enum HeroControl {
    ControlSkill = HeroCommandControlSkill, ControlButton = HeroCommandControlButton,
    ControlCareer = HeroCommandControlCareer,
    ControlArtifact = HeroCommandControlArtifact, ControlOfficer = HeroCommandControlOfficer
};
enum CommandStep {
    CommandStart = HeroCommandPhaseStart, CommandAccept = HeroCommandPhaseAccept,
    CommandInput = HeroCommandPhaseInput
};
// In the order of the actions of HeroCommand in schema.py.
enum CommandAction {
    CommandPass = HeroActionPass, CommandConsume = HeroActionConsume, CommandNotice = HeroActionNotice,
    CommandConfirm = HeroActionConfirm, CommandPreference = HeroActionPreference, CommandChoose = HeroActionChoose,
    CommandAdvance = HeroActionAdvance, CommandAssignment = HeroActionAssignment, CommandConsumeItem = HeroActionConsumeItem,
    CommandStudy = HeroActionStudy
};
void snapshotHeroSheet(HeroSheet& e, const hero& who, int view, int places);
bool projectHeroSheet(const HeroSheet& e, HeroSheetResult& result, int learned);
bool heroDetail(const hero& h, const HeroDetail& input, DetailNote& note);

// Lives with the window. A level offer carries the proposed rank, while
// ordinary slots keep the learned rank that was displayed for the click.
struct SkillCard {
    int skill, rank;
    char label[64], grade[36];
    const char* name() const;
    const char* rankText() const;
    int picture() const;
    bool current(const hero* who) const;
};

int heroSkills(hero* who, int requested, SkillCard* cards, int& pages, bool preview = false);
bool changeSkillPage(int delta);
void sideSkills(hero* who, int side, SkillCard* cards);
bool heroCommand(hero* who, HeroCommand& e, bool* exchange = NULL);
bool artifactClick(hero* who, int slot, bool packed, bool right, int modifiers, int side = -1,
                   bool* exchange = NULL);
bool skillClick(hero* who, const SkillCard& card, int slot, int part, int modifiers, bool right, int side = -1);
bool heroButton(hero* who, const ButtonOwner& button, bool down, bool right, int modifiers);
void levelSkills(hero* who, int primary, const int* offers, int places, SkillCard* cards, HeroSheetResult& words);
}

#endif
