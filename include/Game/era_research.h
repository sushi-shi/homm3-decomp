#ifndef ERA_RESEARCH_H
#define ERA_RESEARCH_H

#include "fixed_ints.h"
class town;
class hero;
struct TownExtra;
namespace Era {
bool guildClick(town& city, int modifiers);
bool learnScroll(hero& student, int spell, i32& gold, int price);
void startResearch();
void startResearch(town& city,const TownExtra* setup=0);
void researchLibrary(town& city);
bool researchPrepared(const town& city);
bool researchEnabled(const town& city);
bool pendingResearch(const town& city,int row,int column);
struct GuildShelf;
struct GuildTerms;
bool researchSpell(town& city,int row,int column,int choice,bool finish,
                   const GuildShelf* shown=0,const GuildTerms* quote=0);
// Opens the guild with the research. False without it: the game shows its own.
bool researchGuild(town& city);
}
#endif
