#ifndef HOMM3_ERA_CHOICE_H
#define HOMM3_ERA_CHOICE_H
#include <string>
#include <vector>

class TAbstractFile;

// The scripts of a scenario, as era.cfg names them, and the options of WoG that they stand
// for. The options have the values of the original's array: 1 to 4 are on when they are 0.
namespace Era {

enum { OptionCount = 1000 };        // in a file of the original

// ERA loads the selected scripts on all maps. Slot 5 in a setup file
// still keeps WoG's four legacy values so older tools can read it.
enum { WogifyOption = 5, WogifyAllMaps = 2 };

struct OptionRow {
    signed char page, group;
    short option;
    signed char on;

    bool editable() const { return option != WogifyOption; }
    bool listed(int choice) const { return editable() || choice == WogifyAllMaps; }
};

extern const OptionRow optionRows[];
extern const int optionRowCount;

// One entry of a script's "--@option" lines, era/options.py. Of several entries for one
// option the last that agrees with the setting counts.
struct OptionTerm {
    enum Kind {
        Whole,          // 20, 3=0       the option has this value when the script is there
        Bits,           // 134&1         when the setting has these bits
        Exactly,        // 6[7]=1        when the setting is this number
        Free,           // 195[100]      with any setting. The option brings this number
        Setting         // 736=setting   the option is the setting
    };
    Kind kind;
    int option, match, value;
    bool brought;       // ~149    the script turns the option on, and runs without it as well
    bool leaning;       // (49) the script goes with the option, but does not come with it
};

struct ScriptHead {
    enum Presence {
        ByOption,
        ByMod,              // "always": runs as soon as its mod is there
        AtEveryStart        // "everywhere": the original turns its options on by itself
    };
    std::string name;
    std::string feature;     // descriptive metadata, parsed when displaying the current language
    int setting;            // the one of a line without a number
    int number;             // of the original's script. ERA runs the highest first
    Presence presence;
    std::vector<OptionTerm> with, without;
    std::vector<std::string> disables;

    bool names(int option) const;
    // Apply the option exclusions of a replacement script to the map view.
    void suppress(int* values) const;
    // Writes the options of a scenario that has the script, or has it not.
    void show(int chosen, int* values) const;
    void hide(int* values) const;
    // Whether these options ask for the script, and with which setting. "chosen" is the
    // present one, NULL without the script.
    bool asked(const int* values, const int* chosen, int& result) const;
private:
    int missing(int option) const;
    bool value(int option, int chosen, int& result) const;
    bool gives(int option, int result) const;
    bool agrees(int candidate, const int* values) const;
};

// The scripts of era.pack that can be chosen. Read once.
const std::vector<ScriptHead>& scriptHeads();

class ScriptChoice {
public:
    ScriptChoice();
    // The choice for the next scenario. False with the reason if a file cannot be read.
    bool load(std::string& error, bool forMap = false, std::string* profile = 0);
    // Apply startup-only option defaults to the current menu selection.
    std::string launchText() const;
    // The read-only window in a running map shows the options left by
    // startup scripts. The profile and saved selection stay independent.
    bool loadCurrent();
    // Writes what changed. Lines of era.cfg that no changed option concerns stay.
    bool save(std::string& error);

    // The choice of a running scenario or a saved game: the lines of era.cfg, and
    // "#option 101 5" for each nonzero option, plus option 5.
    bool parse(const std::string& text);
    std::string text(bool live = false) const;

    // The setup file and Reset button of WoG's window.
    bool importOptions(const std::string& data);
    void restoreDefaults();

    // Whether the scripts of this installation say what they stand for.
    static bool known();
    const int* options() const { return m_options; }
    int option(int number) const { return m_options[number]; }
    void setOption(int number, int value);
    // The original updates dependent controls when the window opens and after
    // an edit. A profile loaded without opening the window keeps the raw values.
    bool disabled(int number) const;
    void updateControls(int changed = -1);

    struct Line {
        std::string text;       // the whole line
        std::string script;     // empty for a remark
        int setting;
        int number;             // ordering key of the installed script
    };
    // The scripts in their order, after the options have been brought into effect.
    std::vector<Line> scripts() const;
    // Takes the scripts out that era.pack does not have, and names them.
    std::vector<std::string> removeUnknown();

private:
    std::vector<Line> m_lines;
    int m_options[OptionCount];
    int m_opened[OptionCount];      // as they were read. A script follows only what differs

    enum Origin { Window, NewMap, SavedMap };
    bool readLines(const std::string& text, Origin origin, bool kept);
    void reconcile(bool kept, Origin origin);
    static int find(const std::vector<Line>& lines, const std::string& script);
};

// The choice of the running scenario with the settings that scripts have changed since.
std::string presentChoice();
// Some options share a script and cannot be inferred from its setting.
int scenarioOption(int number);

// The choice in a saved game: 4 bytes with the length, then the text of presentChoice().
// As in the original a loaded game has the options with which it was saved, and the next
// scenario of a campaign those of the window.
bool saveChoice(TAbstractFile* out);
// Only version 43 and later have this field. Older games take the scripts of era.cfg.
bool loadChoice(TAbstractFile* in, std::string& choice);
// Whether the player refused to go on without the scripts that are missing here. Asked once.
bool loadRefused();
// Keep a snapshot for the running map. An empty saved choice uses the launcher's profile.
bool beginChoice(const std::string& saved);

}
#endif
