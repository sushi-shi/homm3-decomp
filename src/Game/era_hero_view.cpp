// The skills of a hero as the hero, meeting and kingdom screens show them.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "sskilltraits.h"
#include "era.h"
#include "era_career.h"
#include "era_hero_view.h"
#include "era_hooks.h"
#include "era_options.h"
#include "era_repairs.h"
#include "era_skills.h"
#include "era_ten_skills.h"
#include "bridge.h"

#include <string.h>

namespace Era {
const char* SkillCard::name() const
{
    return label[0] ? label : skill >= 0 ? akSSkillTraits[skill].m_name : "";
}

const char* SkillCard::rankText() const
{
    return rankName(rank);
}

int SkillCard::picture() const
{
    return skill < 0 ? -1 : skillOffer(skill, rank);
}

bool SkillCard::current(const hero* who) const
{
    return skill >= 0 && rank > 0 && skillRank(who, skill) == rank;
}

bool pagedSkills()
{
    return skillPages() > 1;
}

// The learned skills by their places. Those of an older save that have none
// follow by number. One skill stands for the joined machine skills.
static int listSkills(const hero& who, int* skills)
{
    const int icon = warfareIcon(&who);
    int count = 0;
    for (int place = 1; place <= kNumSecSkills + 1; ++place)
        for (int id = 0; id < kNumSecSkills; ++id) {
            const int own = who.SSOrder[id] && who.SSOrder[id] <= kNumSecSkills ? who.SSOrder[id] : kNumSecSkills + 1;
            if (own == place && who.SSLevel[id] && (!icon || !warfareMember(id) || id == icon))
                skills[count++] = id;
        }
    return count;
}

static void showSkills(const hero& who, int first, SkillCard* cards, int count)
{
    int skills[kNumSecSkills];
    const int learned = listSkills(who, skills);
    memset(cards, 0, sizeof(*cards) * count);
    for (int i = 0; i < count; ++i) {
        SkillCard& card = cards[i];
        card.skill = first + i < learned ? skills[first + i] : -1;
        if (card.skill < 0)
            continue;
        card.rank = skillRank(&who, card.skill);
        skillLabel(who, card.skill, card.label, sizeof(card.label));
    }
}

int heroSkills(hero* who, int requested, SkillCard* cards, int& pages)
{
    const int size = shownSkills();
    int skills[kNumSecSkills];
    pages = min(max(1, skillPages()), max(1, (listSkills(*who, skills) + size - 1) / size));
    const int page = (requested % pages + pages) % pages;
    showSkills(*who, page * size, cards, size);
    return page;
}

void sideSkills(hero* who, SkillCard* cards)
{
    showSkills(*who, 0, cards, kNumSecSkillsPerHero);
}

// What a level offers, by the frames of skillOffer. A frame below zero is none.
void offerCards(const int* offers, int count, SkillCard* cards)
{
    memset(cards, 0, sizeof(*cards) * count);
    for (int i = 0; i < count; ++i) {
        cards[i].skill = offers[i] < 0 ? -1 : offeredSkill(offers[i]);
        cards[i].rank = offers[i] < 0 ? 0 : offeredRank(offers[i]);
    }
}

// Displaced skills in older saves may have no place.
void recountSkills(hero& who)
{
    if (!pagedSkills())
        return;
    int skills[kNumSecSkills];
    who.numSSs = min(listSkills(who, skills), maxSkills());
    memset(who.SSOrder, 0, sizeof(who.SSOrder));
    for (int place = 0; place < who.numSSs; ++place)
        who.SSOrder[skills[place]] = (unsigned char)(place + 1);
}

// OW:H includes garrisons. Recount all heroes of the selected player.
void countSkills(int player)
{
    if (!pagedSkills() || unsigned(player) >= kNumPlayers)
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero& who = *gpGame->GetHero(THeroID(i));
        if (who.playerOwner == player)
            recountSkills(who);
    }
}

// Browsing a second page only changes this window, including in previews.
bool changeSkillPage(int delta)
{
    if (!heroWin || !pagedSkills() || holding_artifact.type != eArtifactNone || !delta)
        return false;
    heroWin->m_skillPage += delta;
    heroWin->SetupHeroView();
    heroWin->DrawWindow(true, 0, 32767);
    return true;
}
}
