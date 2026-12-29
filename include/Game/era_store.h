#ifndef HOMM3_ERA_STORE_H
#define HOMM3_ERA_STORE_H

class TAbstractFile;

namespace Era {
// Saved numbers of the rules. A field has a name such as "treasury.refill"
// and holds one number for each owner of its scope: the game, a player, a
// hero, a town or a map square. The engine gives the names no meaning.
// A missing number is zero.
namespace Store {
enum Scope { ScopeGame, ScopePlayer, ScopeHero, ScopeTown, ScopeSquare, ScopeCount };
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
