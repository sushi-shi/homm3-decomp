#ifndef HOMM3_ERA_STORE_H
#define HOMM3_ERA_STORE_H

class TAbstractFile;

namespace Era {
// Saved numbers of the rules. A field has a name such as "treasury.refill"
// and holds one number for each owner of its scope: the game, a player, a
// hero, a town, a map square or a row of one of the game's tables. The
// engine gives the names no meaning, except those it keeps itself for the
// changed tables. A missing number is zero.
namespace Store {
// A career belongs to a hero as well and follows to the next map of a
// campaign. Luggage holds the careers between two maps. No rule names it.
// Saved with each field. Append new scopes and keep the span.
enum Scope { ScopeGame, ScopePlayer, ScopeHero, ScopeTown, ScopeSquare, ScopeRow, ScopeCareer, ScopeLuggage,
             ScopeCount, ScopeSpan = 16 };
bool validName(const char* name);
bool validOwner(int scope, int owner);
int get(const char* name, int scope, int owner);
// False when the saved game cannot hold another number.
bool set(const char* name, int scope, int owner, int value);
void clear();
// Before the next map of a campaign: everything but the luggage.
void clearMap();
// A hero leaves for the next map of a campaign, or takes a place there.
void depart(int hero);
void arrive(int hero);
// Another hero takes over this number and starts without a history.
void expire(int hero);
// Before a battle that may be fought again, and back to that moment.
void keep(bool restore);
bool write(TAbstractFile* out);
bool read(TAbstractFile* in);
}
}

#endif
