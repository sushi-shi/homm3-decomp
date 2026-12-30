#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "era.h"
#include "era_battle_memory.h"
#include "era_store.h"
#include "era_calendar.h"
#include "era_troops.h"

#include <map>
#include <stdio.h>
#include <string>
#include <string.h>
#include <vector>

// The saved numbers of the rules, see era_store.h.
//
//   names:   "treasury.refill" -> 7          one id per field name
//   values:  (7, hero, 12) -> 43             one number per field and owner
//
// A value of zero is stored as absence, so a field costs nothing until a
// rule writes to it.
namespace Era {
namespace Store {
namespace {

// The second format adds how the numbers of troops are shared.
enum { Signature = 0x53415245, SharingSignature = 0x54415245, MaxNames = 65536, MaxValues = 1048576, MaxName = 96 };

struct Key {
    unsigned field;   // name id * ScopeSpan + scope
    int owner;
};

bool operator<(const Key& a, const Key& b)
{
    return a.field != b.field ? a.field < b.field : a.owner < b.owner;
}

typedef std::map<std::string, unsigned> Names;
typedef std::map<Key, int> Values;
Names s_names;
Values s_values;
SharedFields s_shared;
Names s_keptNames;
Values s_keptValues;
unsigned s_revision = 1;
SharedFields s_keptShared;

// Drops the numbers one owner has in a scope.
void drop(Scope scope, int owner)
{
    ++s_revision;
    for (Values::iterator it = s_values.begin(); it != s_values.end();)
        if (it->first.field % ScopeSpan == unsigned(scope) && it->first.owner == owner)
            s_values.erase(it++);
        else
            ++it;
}

// Gives an owner in one scope the same numbers as in another one.
void copy(Scope from, Scope to, int owner)
{
    drop(to, owner);
    std::vector<Key> found;
    for (Values::const_iterator it = s_values.begin(); it != s_values.end(); ++it)
        if (it->first.field % ScopeSpan == unsigned(from) && it->first.owner == owner)
            found.push_back(it->first);
    for (size_t i = 0; i < found.size(); ++i) {
        Key next = found[i];
        next.field += to - from;
        s_values[next] = s_values[found[i]];
    }
}

bool findField(const char* name, int scope, int owner, bool create, Key& key)
{
    if (!validName(name) || !validOwner(scope, owner))
        return false;
    Names::const_iterator it = s_names.find(name);
    unsigned id;
    if (it != s_names.end()) {
        id = it->second;
    } else {
        if (!create || s_names.size() >= MaxNames)
            return false;
        id = unsigned(s_names.size());
        s_names[name] = id;
    }
    key.field = id * ScopeSpan + unsigned(scope);
    key.owner = owner;
    return true;
}

bool writeWord(TAbstractFile* out, unsigned word)
{
    return out->write(&word, 4) == 4;
}

bool readWord(TAbstractFile* in, unsigned& word)
{
    return in->read(&word, 4) == 4;
}

bool writeName(TAbstractFile* out, const std::string& name)
{
    const unsigned length = unsigned(name.size());
    return writeWord(out, length) && out->write(name.data(), length) == length;
}

bool readName(TAbstractFile* in, std::string& name)
{
    unsigned length;
    char text[MaxName + 1];
    if (!readWord(in, length) || !length || length > MaxName || in->read(text, length) != length)
        return false;
    text[length] = 0;
    name = text;
    return name.size() == length && validName(text);
}

bool validShare(const Share& how)
{
    return unsigned(how.way) < SharingCount && how.limit >= 0 && unsigned(how.upgrade) <= 1000;
}

}

bool share(const char* name, const Share& how)
{
    if (!validName(name) || !validShare(how))
        return false;
    for (size_t i = 0; i < s_shared.size(); ++i) {
        const Share& known = s_shared[i].share;
        if (s_shared[i].name == name)
            return known.way == how.way && known.limit == how.limit && known.upgrade == how.upgrade;
    }
    SharedField field;
    field.name = name;
    field.share = how;
    s_shared.push_back(field);
    return true;
}

const SharedFields& sharedFields() { return s_shared; }

// Lowercase words separated by dots: the feature, then the field.
bool validName(const char* name)
{
    if (!name || !*name)
        return false;
    int length = 0;
    bool word = false;
    for (; name[length]; ++length) {
        const char c = name[length];
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (length >= MaxName || (!letter && (c != '.' || !word)))
            return false;
        word = letter;
    }
    return word;
}

// The game and the battle are one owner each.
enum { OnlyOwner = 0, SideNumbers = 2, SquareNumbers = 0x20000, RowNumbers = 1024 };

bool validOwner(int scope, int owner)
{
    switch (scope) {
    case ScopeGame: return owner == OnlyOwner;
    case ScopePlayer: return unsigned(owner) < kNumPlayers;
    case ScopeHero:
    case ScopeCareer: return unsigned(owner) < kNumHeroes;
    case ScopeTown: return gpGame && unsigned(owner) < gpGame->townPool.size();
    // A square is x + y * 256 + z * 65536.
    case ScopeSquare:
    case ScopeBand: return unsigned(owner) < SquareNumbers;
    case ScopeRow: return unsigned(owner) < RowNumbers;
    case ScopeTroop: return Troops::keeps(owner);
    case ScopeBattle: return BattleStorage::fields() && owner == OnlyOwner;
    case ScopeSide: return BattleStorage::fields() && unsigned(owner) < SideNumbers;
    case ScopeStack: return BattleStorage::fields() && owner > 0;
    default: return false;
    }
}

bool operator<(const BattleKey& a, const BattleKey& b)
{
    if (a.scope != b.scope)
        return a.scope < b.scope;
    return a.owner != b.owner ? a.owner < b.owner : a.name < b.name;
}

static BattleKey battleKey(const char* name, int scope, int owner)
{
    BattleKey key;
    key.name = name;
    key.scope = scope;
    key.owner = owner;
    return key;
}

int get(const char* name, int scope, int owner)
{
    if (scope >= ScopeBattle) {
        if (!validName(name) || !validOwner(scope, owner))
            return 0;
        const BattleValues& fields = *BattleStorage::fields();
        BattleValues::const_iterator found = fields.find(battleKey(name, scope, owner));
        return found != fields.end() ? found->second : 0;
    }
    Key key;
    if (!findField(name, scope, owner, false, key))
        return 0;
    Values::const_iterator it = s_values.find(key);
    return it != s_values.end() ? it->second : 0;
}

bool set(const char* name, int scope, int owner, int value)
{
    if (scope >= ScopeBattle) {
        if (!validName(name) || !validOwner(scope, owner))
            return false;
        BattleValues& fields = *BattleStorage::fields();
        const BattleKey at = battleKey(name, scope, owner);
        if (value)
            fields[at] = value;
        else
            fields.erase(at);
        return true;
    }
    ++s_revision;
    Key key;
    if (!findField(name, scope, owner, value != 0, key))
        return value == 0 && validName(name) && validOwner(scope, owner);
    if (!value) {
        s_values.erase(key);
        return true;
    }
    Values::iterator it = s_values.find(key);
    if (it != s_values.end()) {
        it->second = value;
        return true;
    }
    if (s_values.size() >= MaxValues)
        return false;
    s_values[key] = value;
    return true;
}

unsigned revision() { return s_revision; }

void clear()
{
    ++s_revision;
    s_names.clear();
    s_values.clear();
    s_shared.clear();
    s_keptShared.clear();
    s_keptNames.clear();
    s_keptValues.clear();
}

void clearMap()
{
    ++s_revision;
    for (Values::iterator it = s_values.begin(); it != s_values.end();)
        if (it->first.field % ScopeSpan == ScopeLuggage)
            ++it;
        else
            s_values.erase(it++);
    s_keptNames.clear();
    s_keptValues.clear();
}

void depart(int hero) { copy(ScopeCareer, ScopeLuggage, hero); }
void arrive(int hero) { copy(ScopeLuggage, ScopeCareer, hero); }

void follow(int from, int to)
{
    ++s_revision;
    if (from == to)
        return;
    drop(ScopeBand, to);
    if (validOwner(ScopeBand, to))
        for (Values::iterator it = s_values.begin(); it != s_values.end(); ++it)
            if (it->first.field % ScopeSpan == ScopeBand && it->first.owner == from) {
                Key key = it->first;
                key.owner = to;
                s_values[key] = it->second;
            }
    drop(ScopeBand, from);
}

void expire(int hero)
{
    drop(ScopeHero, hero);
    drop(ScopeCareer, hero);
}

void keep(bool restore)
{
    if (restore) {
        ++s_revision;
        s_names = s_keptNames;
        s_values = s_keptValues;
        s_shared = s_keptShared;
    } else {
        s_keptNames = s_names;
        s_keptValues = s_values;
        s_keptShared = s_shared;
    }
}

// Little-endian words. Names in id order, then the values in key order and
// the shared fields as they were declared, so equal states give equal files.
bool write(TAbstractFile* out)
{
    std::vector<const std::string*> ordered(s_names.size());
    for (Names::const_iterator it = s_names.begin(); it != s_names.end(); ++it)
        ordered[it->second] = &it->first;
    if (!writeWord(out, SharingSignature) || !writeWord(out, unsigned(ordered.size())) ||
        !writeWord(out, unsigned(s_values.size())))
        return false;
    size_t i;
    for (i = 0; i < ordered.size(); ++i)
        if (!writeName(out, *ordered[i]))
            return false;
    for (Values::const_iterator value = s_values.begin(); value != s_values.end(); ++value)
        if (!writeWord(out, value->first.field) || !writeWord(out, unsigned(value->first.owner)) ||
            !writeWord(out, unsigned(value->second)))
            return false;
    if (!writeWord(out, unsigned(s_shared.size())))
        return false;
    for (i = 0; i < s_shared.size(); ++i) {
        const Share& how = s_shared[i].share;
        if (!writeName(out, s_shared[i].name) || !writeWord(out, unsigned(how.way)) ||
            !writeWord(out, unsigned(how.limit)) || !writeWord(out, unsigned(how.upgrade)))
            return false;
    }
    return true;
}

bool read(TAbstractFile* in)
{
    ++s_revision;
    unsigned signature, names, values;
    if (!readWord(in, signature) || (signature != Signature && signature != SharingSignature) || !readWord(in, names) || names > MaxNames ||
        !readWord(in, values) || values > MaxValues)
        return false;
    Names nextNames;
    Values nextValues;
    unsigned i;
    for (i = 0; i < names; ++i) {
        std::string name;
        if (!readName(in, name) || nextNames.count(name))
            return false;
        nextNames[name] = i;
    }
    for (i = 0; i < values; ++i) {
        unsigned field, owner, value;
        if (!readWord(in, field) || !readWord(in, owner) || !readWord(in, value) || !value ||
            field / ScopeSpan >= names || field % ScopeSpan >= ScopeCount)
            return false;
        Key key = { field, int(owner) };
        if (!nextValues.insert(Values::value_type(key, int(value))).second)
            return false;
    }
    SharedFields nextShared;
    unsigned shared = 0;
    if (signature == SharingSignature && (!readWord(in, shared) || shared > MaxNames))
        return false;
    for (i = 0; i < shared; ++i) {
        SharedField field;
        unsigned way, limit, upgrade;
        if (!readName(in, field.name) || !readWord(in, way) || !readWord(in, limit) || !readWord(in, upgrade))
            return false;
        const Share how = {int(way), int(limit), int(upgrade)};
        if (!validShare(how))
            return false;
        field.share = how;
        nextShared.push_back(field);
    }
    s_names.swap(nextNames);
    s_values.swap(nextValues);
    s_shared.swap(nextShared);
    return true;
}

Record::Record(const Run* runs, int count)
{
    for (int i = 0; i < count; ++i) {
        const Run& run = runs[i];
        if (m_names.size() < size_t(run.first + run.count))
            m_names.resize(run.first + run.count);
        for (int j = 0; j < run.count; ++j) {
            char index[16] = "";
            if (run.count > 1)
                sprintf(index, ".%d", j);
            m_names[run.first + j] = std::string(run.name) + index;
        }
    }
}

int Record::get(int scope, int hero, int place) const
{
    return unsigned(place) < m_names.size() && !m_names[place].empty() ?
        Store::get(m_names[place].c_str(), scope, hero) : 0;
}

void Record::set(int scope, int hero, int place, int value) const
{
    if (unsigned(place) < m_names.size() && !m_names[place].empty())
        Store::set(m_names[place].c_str(), scope, hero, value);
}

}
}
