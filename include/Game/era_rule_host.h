#ifndef HOMM3_ERA_RULE_HOST_H
#define HOMM3_ERA_RULE_HOST_H

#include "rule_api.h"
#include <limits.h>
#include <string>
#include <vector>

class TAbstractFile;
class armyGroup;
namespace Era {
// The tables that the features of the running game define, see "Content" in
// AUTHORING.md. A cell as text, "" for a group of rows, NULL for nothing.
const char* content(const std::string& path);
const char* contentRow(const char* table, int id);
// The same for the features chosen in the menu, before a game runs.
const char* menuContent(const std::string& path);
std::vector<std::string> menuContentNames(const std::string& path);

namespace Rules {

const Api* active();
const Api* catalogue();  // menu selection between maps, authoritative selection during play
unsigned generation();
void retainRuntime();
void releaseRuntime();
bool available(Source source);
int measure(const char* feature, Metric stat, const Amount& amount, int base, int rank = 0, int level = 0,
            int low = 0, int high = INT_MAX);
bool writeState(TAbstractFile* out);
bool readState(TAbstractFile* in);
void loadRosterValues();
void resetRosterValues();
bool modified(const armyGroup* party);

// A local quote may span a confirmation dialog. Keep the DLL resident while
// it owns the returned forecast, even if a nested command closes the map.
class Decision {
    unsigned m_generation;
    Quote m_quote;
    void (__cdecl *m_discard)(Quote*);
    Decision(const Decision&);
    void operator=(const Decision&);
public:
    Decision();
    ~Decision();
    bool current() const;
    bool prepare(const std::vector<Call>& calls, int low = 0, int high = 0);
    bool project(unsigned branch, const std::vector<Call>& calls, int low, int high, int& value) const;
    const Branch* accept(const std::vector<Call>& calls, int low = 0, int high = 0);
    unsigned count() const { return m_quote.count; }
    const Branch& branch(unsigned i) const { return m_quote.branches[i]; }
};

}
}
#endif
