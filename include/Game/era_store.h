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
// Saved with each field. Append new scopes and keep the span.
enum Scope { ScopeGame, ScopePlayer, ScopeHero, ScopeTown, ScopeSquare, ScopeRow, ScopeCount, ScopeSpan = 16 };
bool validName(const char* name);
bool validOwner(int scope, int owner);
int get(const char* name, int scope, int owner);
// False when the saved game cannot hold another number.
bool set(const char* name, int scope, int owner, int value);
void clear();
bool write(TAbstractFile* out);
bool read(TAbstractFile* in);
}
}

#endif
