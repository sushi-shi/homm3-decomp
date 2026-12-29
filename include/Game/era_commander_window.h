#ifndef HOMM3_ERA_COMMANDER_WINDOW_H
#define HOMM3_ERA_COMMANDER_WINDOW_H
#include <string>
class hero;
class TSpreadsheetResource;
namespace Era {
struct Commander;
struct CommanderStatsResult;
struct CommanderGearText;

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

// The texts of the commanders, znpc00.txt, as the game has them with these options.
class CommanderTexts {
    TSpreadsheetResource* m_sheet;
    bool m_shared;
    CommanderTexts(const CommanderTexts&);
    CommanderTexts& operator=(const CommanderTexts&);

public:
    explicit CommanderTexts(bool enhanced);
    ~CommanderTexts();
    const char* raw(int row, int column = 1) const;
    std::string abbreviations(int abilities) const;
    std::string gear(const CommanderGearText& caption) const;
};

// WoG 51 has its own pictures for the skills that it changes.
void skillPictures(bool enhanced);
}
#endif
