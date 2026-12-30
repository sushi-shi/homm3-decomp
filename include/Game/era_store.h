#ifndef HOMM3_ERA_STORE_H
#define HOMM3_ERA_STORE_H

#include <map>
#include <string>
#include <vector>

class TAbstractFile;

namespace Era {
// Saved numbers of the rules. A field has a name such as "treasury.refill"
// and holds one number for each owner of its scope: the game, a player, a
// hero, a town, a map square or a row of one of the game's tables. The
// engine gives the names no meaning, except those it keeps itself for the
// changed tables. A missing number is zero.
// A career belongs to a hero as well and follows to the next map of a
// campaign. Luggage holds the careers between two maps. No rule names it.
// The numbers of a band are named by its square. They go along when it
// wanders and are forgotten when it is gone.
//
// Three more scopes belong to the current battle: the battle itself, a side
// and a stack. They are forgotten when the battle ends and never saved. When
// a battle is fought again, the saved numbers go back to what they were before
// it, and those of the battle and its sides stay. The stacks are new ones.
//
// A number of an army place belongs to the troops there and goes where they
// go. era_troops.cpp reads and moves those numbers. The store only keeps
// them, together with how each of these fields is shared.
namespace Store {
// Saved with each field. Append new scopes and keep the span.
enum Scope { ScopeGame, ScopePlayer, ScopeHero, ScopeTown, ScopeSquare, ScopeRow, ScopeCareer, ScopeLuggage,
             ScopeBand, ScopeTroop, ScopeCount, ScopeSpan = 16,
             // Those of a battle come after all that are saved.
             ScopeBattle = ScopeSpan, ScopeSide, ScopeStack };
inline bool battleScope(int scope) { return scope >= ScopeBattle; }
struct BattleKey {
    std::string name;
    int scope, owner;
};
bool operator<(const BattleKey& a, const BattleKey& b);
typedef std::map<BattleKey, int> BattleValues;
// What becomes of a troop's number when stacks join and part:
//
//                20 with 300, 30 with 100    of 40 with 80, 10 leave
//    average     50 with 180                 30 with 80, 10 with 80
//    divide      50 with 400                 30 with 60, 10 with 20
//    total       50 with 400                 30 with 80, 10 with 0
//    first       50 with 300                 30 with 80, 10 with 0
//
// The troops named first receive the others. Where a whole army joins or a
// player drops one stack on another, the arriving number counts as the first.
// `limit` is the most that a stack can hold of a number that adds up, 0 for
// any. `upgrade` is the percentage that is left when the troops become a
// better kind.
enum Sharing { ShareAverage, ShareDivide, ShareTotal, ShareFirst, SharingCount };
struct Share {
    int way, limit, upgrade;
};
struct SharedField {
    std::string name;
    Share share;
};
typedef std::vector<SharedField> SharedFields;
// False if the field was declared in another way before.
bool share(const char* name, const Share& how);
const SharedFields& sharedFields();
bool validName(const char* name);
bool validOwner(int scope, int owner);
int get(const char* name, int scope, int owner);
// False when the saved game cannot hold another number.
bool set(const char* name, int scope, int owner, int value);
// Another number after every change of a saved field.
unsigned revision();
void clear();
// Before the next map of a campaign: everything but the luggage.
void clearMap();
// A hero leaves for the next map of a campaign, or takes a place there.
void depart(int hero);
void arrive(int hero);
// A band moves to another square, or is gone with -1.
void follow(int from, int to);
// Another hero takes over this number and starts without a history.
void expire(int hero);
// Before a battle that may be fought again, and back to that moment.
void keep(bool restore);
bool write(TAbstractFile* out);
bool read(TAbstractFile* in);

// A hero's record that C++ reads as well as the rules. C++ finds a number
// by its place, the rules by its name. A run of more than one number adds
// its index: "careers.machine.0", "careers.machine.1".
struct Run {
    int first, count;
    const char* name;
};
class Record {
    std::vector<std::string> m_names;
public:
    Record(const Run* runs, int count);
    // A place without a name reads as zero and keeps nothing.
    int get(int scope, int hero, int place) const;
    void set(int scope, int hero, int place, int value) const;
};
}
}

#endif
