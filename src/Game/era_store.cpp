#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "era.h"
#include "era_battle_memory.h"
#include "era_store.h"
#include "era_calendar.h"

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

enum { Signature = 0x53415245, MaxNames = 65536, MaxValues = 1048576, MaxName = 96 };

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
Names s_keptNames;
Values s_keptValues;

// Drops the numbers one owner has in a scope.
void drop(Scope scope, int owner)
{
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

}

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

bool validOwner(int scope, int owner)
{
    switch (scope) {
    case ScopeGame: return owner == 0;
    case ScopePlayer: return unsigned(owner) < kNumPlayers;
    case ScopeHero:
    case ScopeCareer: return unsigned(owner) < kNumHeroes;
    case ScopeTown: return gpGame && unsigned(owner) < gpGame->townPool.size();
    // A square is x + y * 256 + z * 65536.
    case ScopeSquare: return unsigned(owner) < 0x20000;
    case ScopeBand: return unsigned(owner) < Wanderers;
    case ScopeRow: return unsigned(owner) < 1024;
    case ScopeBattle: return BattleStorage::fields() && owner == 0;
    case ScopeSide: return BattleStorage::fields() && unsigned(owner) < 2;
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

void clear()
{
    s_names.clear();
    s_values.clear();
    s_keptNames.clear();
    s_keptValues.clear();
}

void clearMap()
{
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

void disband(int band) { drop(ScopeBand, band); }

void expire(int hero)
{
    drop(ScopeHero, hero);
    drop(ScopeCareer, hero);
}

void keep(bool restore)
{
    if (restore) {
        s_names = s_keptNames;
        s_values = s_keptValues;
    } else {
        s_keptNames = s_names;
        s_keptValues = s_values;
    }
}

// Little-endian words. Names in id order, then the values in key order,
// so equal states give equal files.
bool write(TAbstractFile* out)
{
    std::vector<const std::string*> ordered(s_names.size());
    for (Names::const_iterator it = s_names.begin(); it != s_names.end(); ++it)
        ordered[it->second] = &it->first;
    if (!writeWord(out, Signature) || !writeWord(out, unsigned(ordered.size())) ||
        !writeWord(out, unsigned(s_values.size())))
        return false;
    for (size_t i = 0; i < ordered.size(); ++i) {
        const unsigned length = unsigned(ordered[i]->size());
        if (!writeWord(out, length) || out->write(ordered[i]->data(), length) != length)
            return false;
    }
    for (Values::const_iterator value = s_values.begin(); value != s_values.end(); ++value)
        if (!writeWord(out, value->first.field) || !writeWord(out, unsigned(value->first.owner)) ||
            !writeWord(out, unsigned(value->second)))
            return false;
    return true;
}

bool read(TAbstractFile* in)
{
    unsigned signature, names, values;
    if (!readWord(in, signature) || signature != Signature || !readWord(in, names) || names > MaxNames ||
        !readWord(in, values) || values > MaxValues)
        return false;
    Names nextNames;
    Values nextValues;
    unsigned i;
    for (i = 0; i < names; ++i) {
        unsigned length;
        char text[MaxName + 1];
        if (!readWord(in, length) || !length || length > MaxName || in->read(text, length) != length)
            return false;
        text[length] = 0;
        if (strlen(text) != length || !validName(text) || nextNames.count(text))
            return false;
        nextNames[text] = i;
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
    s_names.swap(nextNames);
    s_values.swap(nextValues);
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
