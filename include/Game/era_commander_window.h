#ifndef HOMM3_ERA_COMMANDER_WINDOW_H
#define HOMM3_ERA_COMMANDER_WINDOW_H
#include <string>
class hero;
class TSpreadsheetResource;
namespace Era {
struct Commander;
struct CommanderStatsResult;
struct GearProgress;

// The fifteen extra skills follow the six basic ones in a list of choices.
enum { CommanderSkills = 6, CommanderExtras = 15 };

// What the window shows. With "leveled" the player picks one of the choices.
struct CommanderView {
    hero* who;                          // a bank guard has no hero
    const Commander* npc;
    const CommanderStatsResult* stats;
    bool enhanced;                      // WoG 51
    bool commands;                      // may dismiss it and take its artifacts
    bool leveled;
    bool many;                          // more than three levels are waiting
    int choices[CommanderSkills];
    int count;
    int modifiedPrimary(int skill) const;
    void identity(std::string& name, std::string& biography, const std::string& classText) const;
};

enum CommanderReply {
    CommanderClosed,     // "number" is the taken choice, or -1
    CommanderDismissed,
    CommanderGives,      // "number" is the place of an artifact for the hero
    CommanderSkips       // the computer takes this choice and the next ones
};
CommanderReply showCommander(const CommanderView& view, int& number);

// Window texts follow the active class and enhanced variants. Adventure
// notices always use the expansion archive. The trainer uses its live table.
class CommanderTexts {
    TSpreadsheetResource* m_sheet;
    bool m_shared;
    CommanderTexts(const CommanderTexts&);
    CommanderTexts& operator=(const CommanderTexts&);
    const char* cell(int row, int column = 1) const;
    std::string required(int row) const;

public:
    enum Source { Expansion, Trainer };
    explicit CommanderTexts(Source source);
    explicit CommanderTexts(bool enhanced);
    ~CommanderTexts();

    enum Notice {
        WonOver = 172, BruteSpoils = 175, PanelHelp = 180, NotHired = 181, Disabled = 182,
        WrongArtifact = 210, SlotsFull = 212, BackpackFull = 214, AlreadyEquipped = 243, Blocked = 250
    };
    static std::string notice(Notice which);
    std::string guildRequirement(int level) const;
    void stone(int kind, std::string& title, std::string& hint) const;
    static std::string personalName(int heroId, std::string* biography = NULL);

    enum Hint { Portrait = 215, Artifact = 225, Class = 242 };
    enum ExtraHint { Standard, Available };
    std::string hint(Hint which) const;
    std::string className(int faction) const;
    std::string classStory(int faction) const;
    const char* classAbility(int faction, int index) const;
    std::string classAbilityHint(int faction, int index) const;
    std::string levelTitle(const std::string& name, int level) const;
    void basic(int skill, int rank, bool ring, std::string& hint, std::string& text) const;
    void extra(int index, ExtraHint state, std::string& hint, std::string& text) const;
    std::string abbreviations(int abilities) const;
    std::string battleHint(int faction, int level, int abilities, int casts, const CommanderStatsResult& stats) const;
    std::string gear(int artifact, const GearProgress& progress) const;
};

// WoG 51 has its own pictures for the skills that it changes.
void skillPictures(bool enhanced);
}
#endif
