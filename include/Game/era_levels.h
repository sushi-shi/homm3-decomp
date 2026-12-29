#ifndef HOMM3_ERA_LEVELS_H
#define HOMM3_ERA_LEVELS_H
#include "fixed_ints.h"
#include "border.h"

class hero;
class TLevelUpWindow;
struct message;

// "wog native dialogs.era": when a hero gets more than three levels at once, the
// window of a level has a button that leaves all remaining ones to the computer.
namespace Era {
// The levels a hero gets at once, for as long as this lives.
class LevelBatch {
    const LevelBatch* m_outer;
    const hero* m_who;
    bool m_many;
    enum { Ask, FirstAutomatic, Silent } m_choice;
    LevelBatch(const LevelBatch&);
    LevelBatch& operator=(const LevelBatch&);

public:
    LevelBatch(const hero* who, int levels);
    ~LevelBatch();
    static bool many(const hero* who);
    static bool beginLevel(const hero* who);
    static void skip();
};

// The button, and what else the plugin adds to the game's window. The message is
// answered when the result is not zero.
void openLevel(TLevelUpWindow& window, const hero* who);
bool levelAutoConfirm(const message& msg);
class LevelClicks {
    int m_hero, m_picked;
    u32 m_clicked;
public:
    explicit LevelClicks(const hero* who);
    int input(int selected, message& msg);
};

// The place of the button, black with one line around it. Also in the window of a commander.
class SkipFrame : public coloredBorderFrame {
    enum { Line = 0xAC68 };

public:
    SkipFrame(int x, int y, int w, int h)
        : coloredBorderFrame(x, y, w, h, NO_WIDGET_ID, Line, widget::COLORED_BORDER) {}
    virtual void Draw() const;
};

// The same words in the window of a commander.
const char* skipHint();
}
#endif
