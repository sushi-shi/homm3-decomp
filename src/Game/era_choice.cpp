#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "abstractfile.h"
#include "advmgr.h"
#include "era.h"
#include "era_choice.h"
#include "era_options.h"
#include "era_profile.h"
#include "kb.h"
#include "mapformat.h"
#include "mousemgr.h"
#include "state.h"
#include "text.h"
#include "winmgr.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace Era {

const OptionRow optionRows[] = {
#include "era_option_rows.h"
};
const int optionRowCount = sizeof(optionRows) / sizeof(optionRows[0]);

namespace {

ScriptChoice runningChoice;
const unsigned HeadSize = 2048;     // as the VM reads it
const char OptionLine[] = "#option ";

bool integer(const std::string& word, int& result)
{
    char* rest;
    errno = 0;
    const long value = strtol(word.c_str(), &rest, 10);
    if (errno == ERANGE || *rest || rest == word.c_str() || value < INT_MIN || value > INT_MAX)
        return false;
    result = int(value);
    return true;
}

bool validName(const std::string& name)
{
    return !name.empty() && name.size() <= 64 &&
           name.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789") == std::string::npos;
}

// "134&1", "6[7]=1", "736=setting", "~149", "(49)"
bool readTerm(std::string word, OptionTerm& term)
{
    term.brought = term.leaning = false;
    if (word[0] == '~') {
        term.brought = true;
        word.erase(0, 1);
    } else if (word[0] == '(' && word[word.size() - 1] == ')') {
        term.leaning = true;
        word = word.substr(1, word.size() - 2);
    }
    char* rest;
    term.option = strtol(word.c_str(), &rest, 10);
    if (rest == word.c_str() || term.option < 0 || term.option >= OptionCount)
        return false;
    term.kind = OptionTerm::Whole;
    term.match = 0;
    term.value = 1;
    if (*rest == '&') {
        term.kind = OptionTerm::Bits;
        term.match = strtol(rest + 1, &rest, 10);
    } else if (*rest == '[') {
        term.kind = OptionTerm::Free;
        term.match = strtol(rest + 1, &rest, 10);
        if (*rest++ != ']')
            return false;
    }
    if (*rest == '=') {
        if (!strcmp(rest, "=setting")) {
            term.kind = OptionTerm::Setting;
            return true;
        }
        if (term.kind == OptionTerm::Free)
            term.kind = OptionTerm::Exactly;
        term.value = strtol(rest + 1, &rest, 10);
    }
    return !*rest;
}

std::vector<std::string> split(const std::string& text)
{
    std::vector<std::string> words;
    std::string::size_type at = 0;
    while ((at = text.find_first_not_of(" \t\r", at)) != std::string::npos) {
        std::string::size_type end = text.find_first_of(" \t\r", at);
        if (end == std::string::npos)
            end = text.size();
        words.push_back(text.substr(at, end - at));
        at = end;
    }
    return words;
}

void readHead(const std::string& source, ScriptHead& head)
{
    std::string::size_type at = 0, end;
    // The last line may be cut.
    while ((end = source.find('\n', at)) != std::string::npos) {
        const std::vector<std::string> words = split(source.substr(at, end - at));
        at = end + 1;
        if (words.size() < 2)
            continue;
        if (words[0] == "--@script")
            head.number = atoi(words[1].c_str());
        if (words[0] == "--@disables")
            head.disables.insert(head.disables.end(), words.begin() + 1, words.end());
        const bool with = words[0] == "--@option";
        if (!with && words[0] != "--@without")
            continue;
        for (unsigned i = 1; i < words.size(); ++i) {
            const std::string& word = words[i];
            OptionTerm term;
            // "always:M" shares the script with M. After "everywhere" stand the scripts
            // that turn this one off.
            if (word.substr(0, 6) == "always")
                head.presence = ScriptHead::ByMod;
            else if (word == "everywhere")
                head.presence = ScriptHead::AtEveryStart;
            else if (word[0] == '-' || word == "?")
                continue;
            else if (readTerm(word, term))
                (with ? head.with : head.without).push_back(term);
            else
                report(("era.pack: " + head.name + " has the unknown option entry " + word).c_str());
        }
    }
}

bool rulePack;

bool readHeads(const char* path, std::vector<ScriptHead>& heads)
{
    FILE* pack = fopen(path, "rb");
    if (!pack)
        return false;
    char line[200];
    bool whole = fgets(line, sizeof(line), pack) != NULL;
    rulePack = whole && !strncmp(line, "ERA-LUAU-2 ", 11);
    while (whole && fgets(line, sizeof(line), pack)) {
        char kind[8], name[80];
        ScriptHead head;
        int size;
        whole = sscanf(line, "%7s %79s %d %d", kind, name, &head.setting, &size) == 4 && size > 0;
        whole = whole && validName(name) && (!strcmp(kind, "mod") || !strcmp(kind, "lib"));
        if (!whole)
            break;
        const long at = ftell(pack);
        if (at < 0 || size > LONG_MAX - at) {
            whole = false;
            break;
        }
        const i32 next = at + size;
        if (!strcmp(kind, "mod")) {
            char source[HeadSize];
            const unsigned length = min(size, int(HeadSize));
            whole = fread(source, 1, length, pack) == length;
            if (!whole)
                break;
            head.name = name;
            head.number = 0;
            head.presence = ScriptHead::ByOption;
            if (!rulePack)
                readHead(std::string(source, length), head);
            else {
                const std::string header(source, length);
                const std::string prefix = "--!strict\n--@feature ";
                const std::string::size_type stop = header.find('\n', prefix.size());
                if (header.substr(0, prefix.size()) == prefix && stop != std::string::npos)
                    head.feature = header.substr(prefix.size(), stop - prefix.size());
            }
            heads.push_back(head);
        }
        whole = whole && fseek(pack, next, SEEK_SET) == 0;
    }
    whole = whole && !ferror(pack) && !heads.empty();
    fclose(pack);
    return whole;
}

std::string beside(const char* config, const char* name)
{
    std::string path = config;
    const std::string::size_type slash = path.rfind('\\');
    return path.substr(0, slash == std::string::npos ? 0 : slash + 1) + name;
}

const char OptionsFile[] = "options.dat";
const unsigned LongestChoice = 64 * 1024;   // of era.cfg too
bool g_refused;

// h3era.exe 0x7771e0. The game addresses the controls by page, group
// and position. Their option numbers in zsetup01.txt are stable across
// translations. Commanders and leaving troops store 0 when enabled.
struct Dependency {
    int parent, child;
};
const Dependency links[] = {
    { 2, 10 },
    { 3, 6 }, { 3, 186 }, { 3, 51 }, { 3, 76 }, { 3, 66 }, { 3, 196 },
    { 131, 144 },
    { 20, 134 }, { 20, 135 }, { 20, 136 }, { 20, 200 }
};
const unsigned linkCount = sizeof(links) / sizeof(links[0]);

int controllingOption(int number)
{
    for (unsigned i = 0; i < linkCount; ++i)
        if (links[i].child == number)
            return links[i].parent;
    return -1;
}

int requested(int option, int value)
{
    // ES_773_Initialization selects land mode with 2. A setup exported
    // in that state still requests Navigation on the next map.
    if (option == 773 && value == 2)
        return 1;
    // Disabled checkboxes have a separate on-disk value. In particular
    // inactive Power Stones must not add the wog_world module by themselves.
    if (value == 2 && controllingOption(option) >= 0)
        return option == 196 ? 1 : 0;
    return value;
}

// Setup files and saved games use the same 1000 slots. Leave private
// slots alone, but don't let a malformed choice enter the game's controls.
bool validOptions(const int* values)
{
    int rows[OptionCount] = {0};
    int i;
    for (i = 0; i < optionRowCount; ++i)
        ++rows[optionRows[i].option];
    for (i = 0; i < OptionCount; ++i) {
        // Double guard strength (38) and land navigation (773) also use 2.
        const int maximum = i == 38 || i == 773 || controllingOption(i) >= 0 ? 2 : max(1, rows[i] - 1);
        if (rows[i] && (values[i] < 0 || values[i] > maximum))
            return false;
    }
    return true;
}
}

const std::vector<ScriptHead>& scriptHeads()
{
    static std::vector<ScriptHead> heads;
    static bool read;
    char folder[MAX_PATH], config[MAX_PATH];
    if (!read && findProfile(folder, config)) {
        read = true;
        if (!readHeads((std::string(folder) + "era.pack").c_str(), heads)) {
            heads.clear();
            report("era.pack cannot be read to its end");
        }
        if (!rulePack && !ScriptChoice::known())
            report("The scripts of era.pack do not say which options they stand for (--@option)");
    }
    return heads;
}

// ---- a script and its options ----

bool ScriptHead::names(int option) const
{
    for (unsigned i = 0; i < with.size(); ++i)
        if (with[i].option == option)
            return true;
    return false;
}

// 80 wog - disable options.erm and ERA Scripts 733 line 48. A disabled
// module loses its own checkbox. A replacement that uses the same option
// keeps it (Enhanced Henchmen, 49), as does a setting shared with another
// module (the six Commander slots, 253).
void ScriptHead::suppress(int* values) const
{
    const std::vector<ScriptHead>& heads = scriptHeads();
    for (unsigned i = 0; i < disables.size(); ++i)
        for (unsigned j = 0; j < heads.size(); ++j) {
            const ScriptHead& replaced = heads[j];
            if (replaced.name != disables[i])
                continue;
            for (unsigned k = 0; k < replaced.with.size(); ++k) {
                const OptionTerm& term = replaced.with[k];
                if (term.kind == OptionTerm::Whole && !term.brought && !names(term.option))
                    values[term.option] = replaced.missing(term.option);
            }
            break;
        }
}

// The option of a scenario without the script.
int ScriptHead::missing(int option) const
{
    for (unsigned i = 0; i < without.size(); ++i)
        if (without[i].option == option)
            return without[i].value;
    return 0;
}

// What the script with this setting says about an option.
bool ScriptHead::value(int option, int chosen, int& result) const
{
    bool said = false;
    for (unsigned i = 0; i < with.size(); ++i) {
        const OptionTerm& term = with[i];
        if (term.option != option)
            continue;
        if (term.kind == OptionTerm::Bits && (chosen & term.match) != term.match)
            continue;
        if (term.kind == OptionTerm::Exactly && chosen != term.match)
            continue;
        said = true;
        result = term.kind == OptionTerm::Setting ? chosen : term.value;
    }
    return said;
}

bool ScriptHead::gives(int option, int result) const
{
    for (unsigned i = 0; i < with.size(); ++i)
        if (with[i].option == option && (with[i].value == result || with[i].kind == OptionTerm::Setting))
            return true;
    return false;
}

void ScriptHead::show(int chosen, int* values) const
{
    for (unsigned i = 0; i < with.size(); ++i) {
        const int option = with[i].option;
        if (!with[i].leaning || !values[option])
            value(option, chosen, values[option]);
    }
}

void ScriptHead::hide(int* values) const
{
    for (unsigned i = 0; i < without.size(); ++i)
        values[without[i].option] = without[i].value;
}

bool ScriptHead::agrees(int candidate, const int* values) const
{
    for (unsigned i = 0; i < with.size(); ++i) {
        int result = 0;
        if (with[i].kind != OptionTerm::Exactly)
            continue;
        value(with[i].option, candidate, result);
        if (result != values[with[i].option])
            return false;
    }
    return true;
}

bool ScriptHead::asked(const int* values, const int* chosen, int& result) const
{
    result = chosen ? *chosen : setting;
    if (presence == AtEveryStart || with.empty())
        return chosen != NULL;
    unsigned i, j;
    bool needed = false, touched = false;
    for (i = 0; i < with.size(); ++i) {
        const OptionTerm& term = with[i];
        // ERA supplies the WoGification policy. Keep all four rows in the file
        // without changing the engine's independent "every map" bit.
        if (term.option == WogifyOption) {
            if (chosen && ((*chosen ^ setting) & term.match))
                touched = true;
            continue;
        }
        const int present = requested(term.option, values[term.option]);
        touched = touched || present != missing(term.option);
        // An option with further entries for some settings is no condition.
        bool alone = term.kind == OptionTerm::Whole && !term.brought;
        for (j = 0; j < with.size(); ++j)
            alone = alone && (with[j].option != term.option || j == i);
        if (!alone)
            continue;
        needed = true;
        if (term.leaning ? !present || !chosen : present != term.value)
            return false;
    }
    for (i = 0; i < without.size(); ++i)
        if (without[i].option != WogifyOption && values[without[i].option] == without[i].value &&
            !gives(without[i].option, without[i].value))
            return false;
    if (!needed && !touched && (presence == ByOption || !chosen))
        return false;

    for (i = 0; i < with.size(); ++i) {
        const int option = with[i].option, present = requested(option, values[option]);
        if (option == WogifyOption)
            continue;
        if (with[i].kind == OptionTerm::Setting)
            result = present;
        else if (with[i].kind == OptionTerm::Free && !chosen)
            result = with[i].match;
        if (with[i].kind != OptionTerm::Bits)
            continue;
        int shown = 0;
        value(option, result, shown);
        if (shown == present)
            continue;
        int all = 0, match = 0;
        for (j = 0; j < with.size(); ++j)
            if (with[j].option == option && with[j].kind == OptionTerm::Bits) {
                all |= with[j].match;
                if (with[j].value == present)
                    match = with[j].match;
            }
        result = (result & ~all) | match;
    }
    if (agrees(result, values))
        return true;
    if (agrees(setting, values)) {
        result = setting;
        return true;
    }
    for (i = 0; i < with.size(); ++i)
        if (with[i].kind == OptionTerm::Exactly && agrees(with[i].match, values)) {
            result = with[i].match;
            return true;
        }
    return true;
}

// ---- the choice ----

ScriptChoice::ScriptChoice()
{
    memset(m_options, 0, sizeof(m_options));
    m_options[WogifyOption] = 3;
    memset(m_opened, 0, sizeof(m_opened));
}

bool ScriptChoice::importOptions(const std::string& data)
{
    int values[OptionCount];
    if (data.size() != sizeof(values))
        return false;
    memcpy(values, data.data(), sizeof(values));
    if (!validOptions(values))
        return false;
    memcpy(m_options, values, sizeof(m_options));
    return true;
}

void ScriptChoice::restoreDefaults()
{
    std::vector<int> rows(OptionCount, 0), seen(OptionCount, 0);
    int i;
    for (i = 0; i < optionRowCount; ++i)
        ++rows[optionRows[i].option];
    for (i = 0; i < optionRowCount; ++i) {
        const OptionRow& row = optionRows[i];
        if (!row.editable())
            continue;
        const int option = row.option;
        if (rows[option] == 1)
            m_options[option] = option >= 1 && option <= 4 ? !row.on : row.on;
        else if (row.on)
            m_options[option] = seen[option];
        ++seen[option];
    }
    updateControls();
}

bool ScriptChoice::disabled(int number) const
{
    if (number == 229)
        return !m_options[900];
    // 0x778deb copies each checkbox's raw value into the table. The
    // window (0x100143c4-0x100143fd) uses frame 4 for state 2 even
    // when the script uses it for tough battles or land navigation.
    if (number == 38 || number == 773)
        return m_options[number] == 2;
    const int parent = controllingOption(number);
    if (parent < 0)
        return false;
    return parent == 2 || parent == 3 ? m_options[parent] != 0 : m_options[parent] == 0;
}

void ScriptChoice::setOption(int number, int value)
{
    // 0x7772b8. While the radio group is disabled the first mark has
    // state 3, all others 2. Turning it back on keeps only the low bit.
    // Closing it disabled leaves the old number alone (0x7790ac).
    if (number == 900 && !m_options[900] && value)
        m_options[229] = 0;
    m_options[number] = value;
}

void ScriptChoice::updateControls(int changed)
{
    // 0x778eb8 calls 0x7771e0 even if the player never opens the page.
    // Closing the window writes back state 2 for a disabled checkbox
    // (0x779043), including option 144 in a fresh installation.
    for (unsigned i = 0; i < linkCount; ++i) {
        const int child = links[i].child;
        m_options[child] = disabled(child) ? 2 : m_options[child] & 1;
    }

    // Wandering or stationary monsters. Without an individual click
    // the first choice wins (Check All, Restore, or opening a file).
    if (m_options[135] == 1 && m_options[136] == 1)
        m_options[changed == 136 ? 135 : 136] = 0;
    // Enable the balance on a fresh selection. The player can still
    // hide it later without disabling random piles or deliveries.
    if ((changed == 36 || changed == 170 || changed == 171) && m_options[changed])
        m_options[149] = 1;
    if (changed == 149 && !m_options[149])
        m_options[36] = 0;

    // Only the window makes the three War Machines choices exclusive.
    // A launcher profile can still deliberately run more than one.
    const int machines[] = {54, 55, 73};
    int selected = -1;
    for (int j = 0; j < 3; ++j)
        if (m_options[machines[j]] && (selected < 0 || changed == machines[j]))
            selected = machines[j];
    for (int k = 0; k < 3; ++k)
        m_options[machines[k]] = selected == machines[k];
}

bool ScriptChoice::known()
{
    const std::vector<ScriptHead>& heads = scriptHeads();
    for (unsigned i = 0; i < heads.size(); ++i)
        if (!heads[i].with.empty())
            return true;
    return false;
}

int ScriptChoice::find(const std::vector<Line>& lines, const std::string& script)
{
    for (unsigned i = 0; i < lines.size(); ++i)
        if (lines[i].script == script)
            return i;
    return -1;
}

bool ScriptChoice::readLines(const std::string& text, Origin origin, bool kept)
{
    if (text.size() > LongestChoice || text.find('\0') != std::string::npos)
        return false;
    const std::vector<ScriptHead>& heads = scriptHeads();
    m_lines.clear();
    bool embedded = false;
    std::vector<bool> seen(OptionCount, false);
    int scripts = 0;
    std::string::size_type at = 0;
    while (at < text.size()) {
        std::string::size_type end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        Line line;
        line.text = text.substr(at, end - at);
        at = end + 1;
        if (!line.text.empty() && line.text[line.text.size() - 1] == '\r')
            line.text.erase(line.text.size() - 1);
        if (origin == SavedMap && line.text.substr(0, 7) == "#option") {
            const std::vector<std::string> fields = split(line.text);
            int option, value;
            if (fields.size() != 3 || fields[0] != "#option" || !integer(fields[1], option) ||
                !integer(fields[2], value) || option < 0 || option >= OptionCount || seen[option])
                return false;
            m_options[option] = value;
            seen[option] = embedded = true;
            continue;
        }
        const std::vector<std::string> words = split(line.text.substr(0, line.text.find('#')));
        line.setting = 1;
        line.number = 0;
        if (!words.empty()) {
            line.script = words[0];
            if (!validName(line.script) || ++scripts > 512 || find(m_lines, line.script) >= 0)
                return false;
            for (unsigned i = 0; i < heads.size(); ++i)
                if (heads[i].name == words[0]) {
                    line.setting = heads[i].setting;
                    line.number = heads[i].number;
                    break;
                }
            if (words.size() > 2 || (words.size() > 1 && !integer(words[1], line.setting)))
                return false;
        }
        m_lines.push_back(line);
    }
    // A save already has a consistent pair. In particular it can contain settings
    // made in a map's start dialogs, independently of the options on disk.
    if (!embedded)
        reconcile(kept, origin);
    if (!validOptions(m_options))
        return false;
    memcpy(m_opened, m_options, sizeof(m_opened));
    return true;
}

// The options are kept in a file of their own, because different ones can ask for the same
// scripts. What does not fit the scripts, because the launcher has changed those since, is
// taken from the scripts.
void ScriptChoice::reconcile(bool kept, Origin origin)
{
    const std::vector<ScriptHead>& heads = scriptHeads();
    std::vector<const int*> chosen;
    int derived[OptionCount];
    unsigned i, j;
    memset(derived, 0, sizeof(derived));
    for (i = 0; i < heads.size(); ++i) {
        const int at = find(m_lines, heads[i].name);
        chosen.push_back(at < 0 ? NULL : &m_lines[at].setting);
        if (at < 0)
            heads[i].hide(derived);
    }
    for (i = 0; i < heads.size(); ++i)
        if (chosen[i] && heads[i].presence != ScriptHead::AtEveryStart)
            heads[i].show(*chosen[i], derived);
    std::vector<bool> stale(OptionCount, !kept);
    for (i = 0; kept && i < heads.size(); ++i) {
        int setting;
        const bool asked = heads[i].asked(m_options, chosen[i], setting);
        if (asked == (chosen[i] != NULL) && (!asked || setting == *chosen[i]))
            continue;
        for (j = 0; j < heads[i].with.size(); ++j)
            stale[heads[i].with[j].option] = true;
        for (j = 0; j < heads[i].without.size(); ++j)
            stale[heads[i].without[j].option] = true;
    }
    for (i = 0; i < OptionCount; ++i)
        if (stale[i] && i != WogifyOption)
            m_options[i] = derived[i];
    // 9000 wog - stdlib.erm, lines 11-20. The script sets these slots
    // when a map starts. Opening the window and exporting the 1000 slots
    // before then preserves their file values, zero in a fresh profile.
    if (origin != Window)
        for (i = 0; i < heads.size(); ++i)
            if (chosen[i] && heads[i].presence == ScriptHead::AtEveryStart)
                heads[i].show(*chosen[i], m_options);
}

bool ScriptChoice::load(std::string& error, bool forMap, std::string* profile)
{
    char folder[MAX_PATH], config[MAX_PATH];
    std::string text, data;
    if (!findProfile(folder, config)) {
        error = "There is no era.cfg";
        return false;
    }
    if (!readFile(config, text)) {
        error = std::string("Cannot read ") + config;
        return false;
    }
    memset(m_options, 0, sizeof(m_options));
    m_options[WogifyOption] = 3;        // the row that is on by default
    const std::string path = beside(config, OptionsFile);
    bool kept = false;
    scriptHeads();
    if (!rulePack && readFile(path.c_str(), data)) {
        kept = importOptions(data);
        if (!kept)
            report((path + " is not a valid WoG options file and is not used").c_str());
    }
    if (!readLines(text, forMap ? NewMap : Window, kept)) {
        error = std::string("Invalid list of scripts in ") + config;
        return false;
    }
    if (profile)
        profile->swap(text);
    return true;
}

std::string ScriptChoice::launchText() const
{
    ScriptChoice next = *this;
    next.reconcile(true, NewMap);
    memcpy(next.m_opened, next.m_options, sizeof(next.m_opened));
    return next.text();
}

std::vector<ScriptChoice::Line> ScriptChoice::scripts() const
{
    if (!memcmp(m_opened, m_options, sizeof(m_options)))
        return m_lines;
    const std::vector<ScriptHead>& heads = scriptHeads();
    std::vector<Line> lines = m_lines;
    for (unsigned i = 0; i < heads.size(); ++i) {
        const ScriptHead& head = heads[i];
        const int at = find(lines, head.name);
        const int before = at < 0 ? 0 : lines[at].setting;
        const int* chosen = at < 0 ? NULL : &before;
        int was, now;
        const bool had = head.asked(m_opened, chosen, was), has = head.asked(m_options, chosen, now);
        if (had == has && (!has || was == now))
            continue;
        if (!has) {
            if (at >= 0)
                lines.erase(lines.begin() + at);
            continue;
        }
        char number[20];
        sprintf(number, " %d", now);
        Line line;
        line.script = head.name;
        line.setting = now;
        line.number = head.number;
        line.text = head.name + number;
        if (at >= 0) {
            const std::string::size_type remark = lines[at].text.find('#');
            if (remark != std::string::npos)
                line.text += " " + lines[at].text.substr(remark);
            lines[at] = line;
            continue;
        }
        // Before the first script that the original runs after it.
        unsigned place = lines.size();
        for (unsigned j = 0; j < lines.size(); ++j)
            if (!lines[j].script.empty() && lines[j].number < head.number) {
                place = j;
                break;
            }
        lines.insert(lines.begin() + place, line);
    }
    return lines;
}

bool ScriptChoice::save(std::string& error)
{
    char folder[MAX_PATH], config[MAX_PATH];
    if (!findProfile(folder, config)) {
        error = "There is no era.cfg";
        return false;
    }
    const std::vector<Line> lines = scripts();
    std::string text, before, data;
    unsigned i;
    for (i = 0; i < lines.size(); ++i)
        text += lines[i].text + "\n";
    for (i = 0; i < m_lines.size(); ++i)
        before += m_lines[i].text + "\n";
    std::string original;
    if (text != before && (text.size() > LongestChoice || !readFile(config, original) || !replaceFile(config, text))) {
        error = std::string("Cannot write ") + config;
        return false;
    }
    const std::string path = beside(config, OptionsFile);
    const std::string kept(reinterpret_cast<const char*>(m_options), sizeof(m_options));
    if ((!readFile(path.c_str(), data) || data != kept) && !replaceFile(path.c_str(), kept)) {
        error = "Cannot write " + path;
        if (text != before && !replaceFile(config, original))
            error += std::string("\nCannot restore ") + config;
        return false;
    }
    m_lines = lines;
    memcpy(m_opened, m_options, sizeof(m_opened));
    closeMenu();
    return true;
}

bool ScriptChoice::parse(const std::string& text)
{
    memset(m_options, 0, sizeof(m_options));
    m_options[WogifyOption] = 3;
    return readLines(text, SavedMap, false);
}

bool ScriptChoice::loadCurrent()
{
    if (!running() || !parse(presentChoice()))
        return false;
    // Erm.pas 2975 and 6219-6229. ERA has loaded the global scripts
    // for the map whatever the fourth radio button said in the menu.
    m_options[WogifyOption] = WogifyAllMaps;
    // 14 wog, lines 15-16. Neutral Town disables Reduced Conflux Growth.
    if (m_options[67])
        m_options[189] = 0;
    // 53 wog, lines 391-396 and 425-429. With no Commanders or no
    // stack experience the corresponding artifacts are always banned.
    if (m_options[3])
        m_options[238] = 1;
    if (!m_options[900])
        m_options[234] = 1;
    // 35 wog, lines 35-50. With no obelisk or no adventure spell
    // available, the script disables itself. Use the actual assignments
    // so inspecting the choice never has to draw another spell.
    if (moduleSetting("obelisk_runes") >= 0) {
        int i = 0;
        while (i < MAX_OBELISKS_ON_MAP && !read(RuneSpell, i))
            ++i;
        if (i == MAX_OBELISKS_ON_MAP)
            m_options[43] = 0;
    }
    if (moduleSetting("es_tyrant") >= 0 && !read(TyrantPlayer, 0))
        m_options[770] = 0;
    // 724 line 35 and 1000 es - stdlib.erm lines 45-61.
    if (moduleSetting("es_leprechaun_bank") >= 0)
        m_options[105] = 0;
    if (moduleSetting("es_balanced_army") >= 0)
        m_options[generatedMap() ? 199 : 764] = 0;
    // Match the actual Kingdom Overview preference, including old saves.
    if (moduleSetting("wog_mithril") >= 0 && m_options[36])
        m_options[149] = 1;
    // 1000 es - stdlib.erm, lines 74-112 and 134-138.
    if (moduleSetting("es_land_navigation") >= 0 && landMap()) {
        m_options[773] = 2;
        m_options[172] = m_options[164] = m_options[157] = 1;
        m_options[152] = m_options[153] = m_options[221] = 1;
    }
    if (moduleSetting("es_enhanced_resistance") >= 0)
        m_options[210] = 0;
    if (moduleSetting("es_critical_sorcery") >= 0)
        m_options[213] = 0;
    const std::vector<ScriptHead>& heads = scriptHeads();
    for (unsigned i = 0; i < heads.size(); ++i)
        if (!heads[i].disables.empty() && moduleSetting(heads[i].name.c_str()) >= 0)
            heads[i].suppress(m_options);
    // 80 wog, lines 26 and 59-62. Rebalanced Hero Abilities is
    // only one flag of the module that also supplies starting armies.
    if (moduleSetting("advanced_classes") >= 0) {
        m_options[198] = 0;
        if (m_options[773] == 2)
            m_options[773] = 1;
    }
    // era - secondary skills scrolling.erm, line 11.
    if (moduleSetting("secondary_skills_scrolling") >= 0)
        m_options[182] = 0;
    memcpy(m_opened, m_options, sizeof(m_opened));
    return true;
}

std::string ScriptChoice::text(bool live) const
{
    const std::vector<Line> lines = scripts();
    std::string result;
    char row[40];
    unsigned i;
    for (i = 0; i < lines.size(); ++i) {
        if (lines[i].script.empty())
            continue;
        // The V2 profile contains enabled feature names. Game options
        // live in their own save fields or in the player's preferences.
        const int value = rulePack ? 1 : live ? moduleSetting(lines[i].script.c_str()) : -1;
        sprintf(row, " %d\n", value == -1 ? lines[i].setting : value);
        result += lines[i].script + row;
    }
    for (i = 0; i < OptionCount; ++i)
        // Even a profile with no active scripts and every option zero needs its own
        // nonempty record so that loading never switches to the profile on disk.
        if (m_options[i] || i == WogifyOption) {
            sprintf(row, "%s%d %d\n", OptionLine, i, m_options[i]);
            result += row;
        }
    return result;
}

std::vector<std::string> ScriptChoice::removeUnknown()
{
    const std::vector<ScriptHead>& heads = scriptHeads();
    std::vector<std::string> result;
    for (unsigned i = 0; i < m_lines.size();) {
        bool found = m_lines[i].script.empty();
        for (unsigned j = 0; j < heads.size() && !found; ++j)
            found = heads[j].name == m_lines[i].script;
        if (found) {
            ++i;
        } else {
            result.push_back(m_lines[i].script);
            m_lines.erase(m_lines.begin() + i);
        }
    }
    return result;
}

// Windows at the start of a map change settings for this map alone.
std::string presentChoice()
{
    return running() ? runningChoice.text(true) : std::string();
}

int scenarioOption(int number)
{
    return running() && unsigned(number) < OptionCount ? runningChoice.option(number) : 0;
}

// ---- the choice in a saved game ----

bool saveChoice(TAbstractFile* out)
{
    const std::string text = presentChoice();
    const unsigned size = text.size();
    if (size > LongestChoice) {
        report("The choice of the scripts is too long for a saved game");
        return false;
    }
    return out->write(&size, sizeof(size)) == sizeof(size) && (!size || out->write(text.data(), size) == size);
}

bool loadChoice(TAbstractFile* in, std::string& saved)
{
    saved = "";
    g_refused = false;
    unsigned size;
    if (in->read(&size, sizeof(size)) != sizeof(size) || size > LongestChoice) {
        report("The choice of the scripts in this saved game is damaged");
        return false;
    }
    if (!size)
        return true;
    std::vector<char> text(size);
    if (in->read(&text[0], size) != size) {
        report("The choice of the scripts in this saved game ends too early");
        return false;
    }
    if (memchr(&text[0], 0, size)) {
        report("The script list contains a zero byte");
        return false;
    }
    if (network()) {
        report("The scripts of this saved game do not run in a network game.");
        return true;
    }
    char folder[MAX_PATH], config[MAX_PATH];
    if (!findProfile(folder, config)) {
        report("This saved game has scripts, and there are none here");
        return false;
    }
    ScriptChoice choice;
    if (!choice.parse(std::string(&text[0], size))) {
        report("The choice of the scripts in this saved game is damaged");
        return false;
    }
    const std::vector<std::string> unknown = choice.removeUnknown();
    if (!unknown.empty()) {
        std::string names, shown;
        for (unsigned i = 0; i < unknown.size(); ++i) {
            names += (i ? ", " : "") + unknown[i];
            if (i < 8)
                shown = names;
        }
        report(("Scripts of this saved game are missing here: " + names).c_str());
        if (unknown.size() > 8)
            shown += "... (see era.log for the full list)";
        const std::string question = "This game was saved with scripts that are not installed here:\n\n{" + shown +
                                     "}\n\nDo you want to load it without them?";
        if (gpMouseManager)
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        NormalDialog(question.c_str(), NORMAL_DIALOG_YESNO);
        g_refused = gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT;
        if (gpMouseManager)
            gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
        if (g_refused)
            return false;
    }
    saved = choice.text();
    return true;
}

bool loadRefused()
{
    const bool refused = g_refused;
    g_refused = false;
    return refused;
}

bool beginChoice(const std::string& saved)
{
    std::string error;
    if (saved.empty() ? runningChoice.load(error, true) : runningChoice.parse(saved))
        return true;
    report(saved.empty() ? error.c_str() : "Invalid script choices in the saved game");
    return false;
}

}
